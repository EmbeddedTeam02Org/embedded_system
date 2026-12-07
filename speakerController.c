#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>

static pid_t audio_pid = -1;

// 오디오 파일 재생 시작 (loop가 true면 무한 반복 재생)
bool play_speaker(const char *file_path, bool loop) {
    // 이미 재생 중이면 기존 재생 먼저 중지
    if (audio_pid > 0) {
        kill(audio_pid, SIGTERM);
        waitpid(audio_pid, NULL, 0);
        audio_pid = -1;
    }

    // 파일 존재 여부 확인
    if (access(file_path, F_OK) != 0) {
        perror("[Speaker] 오디오 파일을 찾을 수 없음");
        return false;
    }

    pid_t pid = fork();
    if (pid < 0) {
        perror("[Speaker] fork 실패");
        return false;
    }

    if (pid == 0) {
        // [자식 프로세스] 터미널 로그를 어지럽히지 않도록 출력 숨김
        freopen("/dev/null", "w", stdout);
        freopen("/dev/null", "w", stderr);

        // 확장자가 .wav면 aplay, 그 외(.mp3 등)는 mpg123 실행
        const char *ext = strrchr(file_path, '.');
        if (ext && strcasecmp(ext, ".wav") == 0) {
            if (loop) {
                // aplay 무한 반복 실행
                execlp("sh", "sh", "-c", "while true; do aplay -q \"$1\"; done", "sh", file_path, (char *)NULL);
            } else {
                execlp("aplay", "aplay", "-q", file_path, (char *)NULL);
            }
        } else {
            if (loop) {
                execlp("mpg123", "mpg123", "-q", "--loop", "-1", file_path, (char *)NULL);
            } else {
                execlp("mpg123", "mpg123", "-q", file_path, (char *)NULL);
            }
        }
        _exit(1); // exec 실패 시 종료
    }

    // [부모 프로세스] 실행된 플레이어 PID 저장
    audio_pid = pid;
    return true;
}

// 재생 중인 스피커 오디오 즉시 중지
void stop_speaker(void) {
    if (audio_pid > 0) {
        kill(audio_pid, SIGTERM);
        waitpid(audio_pid, NULL, 0);
        audio_pid = -1;
    }
}

// =====================================================================
// 단독 테스트용 main 함수 (기존 프로젝트에 합칠 때는 이 main만 빼고 사용)
// =====================================================================
int main(int argc, char *argv[]) {
    const char *audio_file = (argc > 1) ? argv[1] : "alarm.mp3";

    printf("[테스트] '%s' 무한 반복 재생 시작! (5초 후 자동 정지)\n", audio_file);
    if (!play_speaker(audio_file, true)) {
        return 1;
    }

    for (int i = 5; i > 0; i--) {
        printf("재생 중... %d초 남음\n", i);
        sleep(1);
    }

    stop_speaker();
    printf("[테스트] 스피커 재생 중지 완료!\n");
    return 0;
}