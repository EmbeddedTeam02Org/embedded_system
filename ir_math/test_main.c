#include "../lcd/lcd_controller.h"

#include <stdio.h>
#include <stdlib.h>
#include <poll.h>
#include <errno.h>
#include <signal.h>

#include "math_controller.h"
#include "display.h"

#define UPDATE_INTERVAL_MS 10

static volatile sig_atomic_t running = 1;


/* Ctrl+C 종료 처리 */
static void handle_signal(int sig)
{
    (void)sig;

    running = 0;
}


int main(int argc, char *argv[])
{
    if (argc != 2) {

        fprintf(stderr,
                "Usage: %s /dev/input/eventX\n",
                argv[0]);

        return EXIT_FAILURE;
    }

    signal(SIGINT, handle_signal);
    signal(SIGTERM, handle_signal);

    /* 모듈 초기화 */
    if (math_controller_init(argv[1]) < 0) {

        perror("Math controller init failed");

        return EXIT_FAILURE;
    }

    if (lcd_init(true) < 0) {
        math_controller_close();
        return EXIT_FAILURE;
    }

    display_init();

    /* 수학 퀴즈 시작 */
    math_controller_start();

    int exit_code = EXIT_SUCCESS;

    while (running) {

        /* 수학 퀴즈 상태 갱신 */
        if (math_controller_update() < 0) {

            fprintf(stderr, "Math controller error.\n");

            exit_code = EXIT_FAILURE;

            break;
        }

        /* 정답 성공 이벤트 확인 */
        if (math_controller_take_success()) {

            printf("\n[MAIN] Math quiz completed!\n");

            break;
        }

        /* 추후 다른 모듈 실행 위치 */

        /*
         * ipc_update();
         * buzzer_update();
         * word_controller_update();
         * speaker_update();
         */

        /* CPU 과다 사용 방지 */
        if (poll(NULL, 0, UPDATE_INTERVAL_MS) < 0 &&
            errno != EINTR) {

            perror("poll");

            exit_code = EXIT_FAILURE;

            break;
        }
    }

    /* 자원 해제 */

    math_controller_close();
    display_close();
    lcd_close();

    return exit_code;
}
