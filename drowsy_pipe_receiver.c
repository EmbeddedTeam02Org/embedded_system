#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <time.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <pthread.h>
#include <lgpio.h>

#define DATA_PIPE_PATH "/tmp/drowsy_pipe"
#define CTRL_PIPE_PATH "/tmp/control_pipe"

#define DROWSY_NO_FACE  -1
#define DROWSY_AWAKE     0
#define DROWSY_LEVEL_1   1
#define DROWSY_LEVEL_2   2

#define BUZZER_PIN       18   // GPIO 18 (물리 핀 12번)

// Python struct("<iffI")와 100% 일치하는 16바이트 패킷
typedef struct __attribute__((packed)) {
    int32_t  drowsy_level;   // -1: 미인식, 0: 정상, 1: 1단계, 2: 2단계
    float    closed_sec;     // 연속 눈 감김 시간(초)
    float    perclos;        // 최근 30초 눈 감김 비율 (0.0 ~ 1.0)
    uint32_t frame_seq;      // 프레임 시퀀스 번호
} DrowsyPacket;

// =====================================================================
// [추가] 부저 연주 전용 함수 (베토벤 바이러스)
// =====================================================================
static int gpio_handle = -1;
static volatile bool buzzer_active = false;

static void *buzzer_loop(void *arg) {
    (void)arg;
    // 베토벤 바이러스 메인 테마 {주파수(Hz), 길이(ms)}
    // 왕벌의 비행 (Flight of the Bumblebee) 메인 테마 {주파수(Hz), 길이(ms)}
    const int melody[][2] = {
        // 1마디: 높은 미(E6)에서 반음계 하행
        {1319, 75}, {1245, 75}, {1175, 75}, {1109, 75},
        {1047, 75}, {988,  75}, {932,  75}, {880,  75},
        {932,  75}, {880,  75}, {831,  75}, {784,  75},
        {740,  75}, {698,  75}, {659,  75}, {622,  75},

        // 2마디: 낮은 미(E5)에서 다시 반음계 하행 후 상행
        {659,  75}, {622,  75}, {587,  75}, {554,  75},
        {523,  75}, {494,  75}, {466,  75}, {440,  75},
        {466,  75}, {494,  75}, {523,  75}, {554,  75},
        {587,  75}, {622,  75}, {659,  75}, {622,  75},

        // 3마디: 반복 변주 (긴장감 고조)
        {659,  75}, {622,  75}, {587,  75}, {554,  75},
        {523,  75}, {494,  75}, {466,  75}, {440,  75},
        {466,  75}, {440,  75}, {415,  75}, {392,  75},
        {370,  75}, {349,  75}, {330,  75}, {311,  75},

        // 4마디: 아래에서부터 위로 빠르게 치고 올라가는 마무리 구간
        {330,  75}, {349,  75}, {370,  75}, {392,  75},
        {415,  75}, {440,  75}, {466,  75}, {494,  75},
        {523,  75}, {554,  75}, {587,  75}, {622,  75},
        {659,  150}, {0,   75}
    };
    const int len = sizeof(melody) / sizeof(melody[0]);

    while (1) {
        if (!buzzer_active) {
            lgTxPwm(gpio_handle, BUZZER_PIN, 0, 0, 0, 0);
            usleep(20000);
            continue;
        }
        for (int i = 0; i < len && buzzer_active; i++) {
            int freq = melody[i][0];
            int dur  = melody[i][1];
            lgTxPwm(gpio_handle, BUZZER_PIN, (float)freq, (freq > 0 ? 50.0f : 0.0f), 0, 0);
            usleep(dur * 1000);
            lgTxPwm(gpio_handle, BUZZER_PIN, 0, 0, 0, 0);
            usleep(15000);
        }
    }
    return NULL;
}

bool init_buzzer(void) {
    gpio_handle = lgGpiochipOpen(4);
    if (gpio_handle < 0) gpio_handle = lgGpiochipOpen(0);
    if (gpio_handle < 0) {
        perror("GPIO 칩 열기 실패");
        return false;
    }
    lgGpioClaimOutput(gpio_handle, 0, BUZZER_PIN, 0);

    pthread_t tid;
    pthread_create(&tid, NULL, buzzer_loop, NULL);
    pthread_detach(tid);
    return true;
}

void set_buzzer(bool on) {
    buzzer_active = on;
}

void close_buzzer(void) {
    buzzer_active = false;
    if (gpio_handle >= 0) {
        lgTxPwm(gpio_handle, BUZZER_PIN, 0, 0, 0, 0);
        lgGpiochipClose(gpio_handle);
    }
}
// =====================================================================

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

    // [추가] 부저 초기화
    if (!init_buzzer()) return 1;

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
                set_buzzer(false); // 부저 끄기
                printf("\r[미인식] 카메라 정면을 바라보세요. (Seq:%u)              ", pkt.frame_seq);
                fflush(stdout);
                break;

            case DROWSY_AWAKE:
                set_buzzer(false); // 부저 끄기
                printf("\r[0단계: 정상] 지속:%.1fs | PERCLOS:%2.0f%% (Seq:%u)         ",
                       pkt.closed_sec, pkt.perclos * 100.0f, pkt.frame_seq);
                fflush(stdout);
                break;

            case DROWSY_LEVEL_1:
                set_buzzer(true);  // 1단계 부저 울림 (베토벤 바이러스)
                printf("\r[1단계: 주의] 부저 울림! 지속:%.1fs | PERCLOS:%2.0f%%      ",
                       pkt.closed_sec, pkt.perclos * 100.0f);
                fflush(stdout);
                break;

            case DROWSY_LEVEL_2:
                set_buzzer(false); // 부저 끄고, 2단계 노래 재생 시작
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
    close_buzzer(); // [추가] 부저 정리
    close(data_fd);
    close(ctrl_fd);
    return 0;
}