
#include "display.h"

#include <stdio.h>


/* ========================================
 * 출력 장치 관리
 * ======================================== */

void display_init(void)
{
    printf("=== IR Math Quiz ===\n");
    fflush(stdout);
}


void display_close(void)
{
    printf("\nDisplay closed.\n");
    fflush(stdout);
}


void display_clear(void)
{
    printf("\033[2J\033[H");
    fflush(stdout);
}


/* ========================================
 * 문제 출력
 * ======================================== */

void display_problem(const MathProblem *problem)
{
    printf("\n------------------------\n");

    printf("Problem: %d %c %d = ?\n",
           problem->operand1,
           problem->quiz_operator,
           problem->operand2);

    fflush(stdout);
}


/* ========================================
 * 입력 상태 출력
 * ======================================== */

void display_wait(void)
{
    printf("Press OK to start.\n");
    fflush(stdout);
}


void display_input_start(void)
{
    printf("Input started.\n");

    display_input("");
}


void display_input(const char *input)
{
    printf("\rAnswer: %-10s", input);
    fflush(stdout);
}


/* ========================================
 * 결과 출력
 * ======================================== */

void display_submitted(int answer)
{
    printf("\nSubmitted: %d\n", answer);
    fflush(stdout);
}


void display_result(bool correct)
{
    if (correct)
        printf("Correct!\n");
    else
        printf("Wrong! Try again.\n");

    fflush(stdout);
}
