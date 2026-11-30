
#include <stdio.h>
#include <stdlib.h>
#include <poll.h>
#include <errno.h>

#include "ir_input.h"
#include "math_quiz.h"

#define POLL_TIMEOUT_MS 10


/* 임시 문제 출력 함수 */
static void show_problem(const MathProblem *problem)
{
    printf("\n------------------------\n");

    printf("Problem: %d %c %d = ?\n",
           problem->operand1,
           problem->quiz_operator,
           problem->operand2);

    printf("Press OK to start.\n");

    fflush(stdout);
}


int main(int argc, char *argv[])
{
    if (argc != 2) {

        fprintf(stderr,
                "Usage: %s /dev/input/eventX\n",
                argv[0]);

        return EXIT_FAILURE;
    }

    /* IR 모듈 초기화 */
    IRInput ir;

    if (ir_init(&ir, argv[1]) < 0) {
        perror("IR initialization failed");
        return EXIT_FAILURE;
    }

    /* 수학 문제 모듈 초기화 */
    math_init();

    MathProblem problem = math_generate();

    struct pollfd pfd = {
        .fd = ir.fd,
        .events = POLLIN
    };

    printf("=== IR Math Quiz ===\n");

    show_problem(&problem);

    /* 메인 이벤트 루프 */
    while (1) {

        int ready = poll(&pfd, 1, POLL_TIMEOUT_MS);

        if (ready < 0) {

            if (errno == EINTR)
                continue;

            perror("poll");
            break;
        }

        if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL)) {

            fprintf(stderr, "IR device disconnected.\n");
            break;
        }

        if (ready > 0 && (pfd.revents & POLLIN)) {

            IREvent event = ir_update(&ir);

            switch (event) {

                case IR_STARTED:

                    printf("Input started.\n");
                    printf("\rAnswer: ");
                    fflush(stdout);

                    break;


                case IR_CHANGED:

                    printf("\rAnswer: %-10s",
                           ir_get_input(&ir));

                    fflush(stdout);

                    break;


                case IR_SUBMITTED: {

                    int user_answer;

                    if (!ir_get_number(&ir, &user_answer))
                        break;

                    printf("\nSubmitted: %d\n",
                           user_answer);

                    /* 정답 검증 */
                    if (math_check(&problem, user_answer)) {

                        printf("Correct!\n");

                        /* 새로운 문제 생성 */
                        problem = math_generate();
                    }
                    else {

                        printf("Wrong! Try again.\n");
                    }

                    show_problem(&problem);

                    break;
                }


                case IR_ERROR:

                    fprintf(stderr, "IR read error.\n");

                    ir_close(&ir);

                    return EXIT_FAILURE;


                case IR_NO_EVENT:
                default:
                    break;
            }
        }

        /*
         * 추후 다른 작업 처리
         *
         * check_message();
         * update_alarm();
         * update_lcd();
         */
    }

    ir_close(&ir);

    return EXIT_FAILURE;
}
