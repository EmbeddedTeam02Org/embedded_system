#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <time.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>

#define DATA_PIPE_PATH "/tmp/drowsy_pipe"
#define CTRL_PIPE_PATH "/tmp/control_pipe"

#define DROWSY_NO_FACE  -1
#define DROWSY_AWAKE     0
#define DROWSY_LEVEL_1   1
#define DROWSY_LEVEL_2   2

// Python struct("<iffI")와 100% 일치하는 16바이트 패킷
typedef struct __attribute__((packed)) {
    int32_t  drowsy_level;   // -1: 미인식, 0: 정상, 1: 1단계, 2: 2단계
    float    closed_sec;     // 연속 눈 감김 시간(초)
    float    perclos;        // 최근 30초 눈 감김 비율 (0.0 ~ 1.0)
    uint32_t frame_seq;      // 프레임 시퀀스 번호
} DrowsyPacket;

// 2단계 해제용 테스트 문제 출제 함수
void run_wakeup_quiz(void) {
    int a = (rand() % 40) + 10; // 10 ~ 49
    int b = (rand() % 40) + 10; // 10 ~ 49
    int answer = a + b;
    int user_input = 0;

    printf("\n==================================================\n");
    printf(" [졸음 2단계 경보] 알람을 끄려면 아래 문제를 푸세요!\n");
    printf("==================================================\n");

    while (1) {
        printf(" 문제: %d + %d = ? >> ", a, b);
        if (scanf("%d", &user_input) != 1) {
            while (getchar() != '\n'); // 잘못된 입력 버퍼 비우기
            printf(" 숫자를 입력해 주세요.\n");
            continue;
        }

        if (user_input == answer) {
            printf(" >>> 정답입니다! <<<\n");
            break;
        } else {
            printf(" 오답입니다! 다시 계산하세요.\n");
        }
    }
}

int main(void) {
    srand((unsigned int)time(NULL));

    // 1. Named Pipe 생성 및 연결 (Python 오픈 순서와 대칭)
    mkfifo(DATA_PIPE_PATH, 0666);
    mkfifo(CTRL_PIPE_PATH, 0666);

    printf("파이썬 프로세스 연결 대기 중...\n");
    int data_fd = open(DATA_PIPE_PATH, O_RDONLY);
    if (data_fd < 0) {
        perror("DATA 파이프 열기 실패");
        return 1;
    }

    int ctrl_fd = open(CTRL_PIPE_PATH, O_WRONLY);
    if (ctrl_fd < 0) {
        perror("CTRL 파이프 열기 실패");
        close(data_fd);
        return 1;
    }
    printf("파이썬 양방향 파이프 연결 성공!\n");

    // 2. 메인 수신 및 제어 루프
    DrowsyPacket pkt;
    while (read(data_fd, &pkt, sizeof(DrowsyPacket)) == sizeof(DrowsyPacket)) {
        switch (pkt.drowsy_level) {
            case DROWSY_NO_FACE:
                // TODO: 부저 끄기
                printf("\r[미인식] 카메라 정면을 바라보세요. (Seq:%u)              ", pkt.frame_seq);
                fflush(stdout);
                break;

            case DROWSY_AWAKE:
                // TODO: 부저 끄기
                printf("\r[0단계: 정상] 지속:%.1fs | PERCLOS:%2.0f%% (Seq:%u)         ",
                       pkt.closed_sec, pkt.perclos * 100.0f, pkt.frame_seq);
                fflush(stdout);
                break;

            case DROWSY_LEVEL_1:
                // TODO: 1단계 부저 울림
                printf("\r[1단계: 주의] 부저 울림! 지속:%.1fs | PERCLOS:%2.0f%%      ",
                       pkt.closed_sec, pkt.perclos * 100.0f);
                fflush(stdout);
                break;

            case DROWSY_LEVEL_2:
                // TODO: 부저 끄고, 2단계 노래 재생 시작
                printf("\n[알람] ♪ ♫ 2단계 진입! 알람 노래 재생 시작! ♫ ♪\n");

                // 문제 풀 때까지 대기 (이 동안 Python은 PAUSED 상태 유지)
                run_wakeup_quiz();

                // TODO: 노래 중지
                printf("[알람] 알람 노래 중지!\n");

                // Python에 감지 재개 신호(1바이트) 전송
                uint8_t resume_sig = 1;
                if (write(ctrl_fd, &resume_sig, sizeof(resume_sig)) == sizeof(resume_sig)) {
                    printf("[IPC] 파이썬에 재개(RESUME) 신호 전송 완료!\n\n");
                } else {
                    perror("[IPC] 재개 신호 전송 실패");
                }
                break;
        }
    }

    printf("\n파이썬 프로세스가 종료되어 프로그램을 마칩니다.\n");
    close(data_fd);
    close(ctrl_fd);
    return 0;
}