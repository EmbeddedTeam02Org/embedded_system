
#include "display.h"

#include <stdio.h>
#include <stdbool.h>

#include "../lcd/lcd_controller.h"

static bool wrong_answer = false;


/*
 * LCD 초기화 및 종료는
 * 상위 main에서 담당한다.
 */
void display_init(void)
{
    wrong_answer = false;
}


void display_close(void)
{
    wrong_answer = false;
}


void display_clear(void)
{
    lcd_clear();
}


void display_problem(const MathProblem *problem)
{
    char text[64];

    snprintf(
        text,
        sizeof(text),
        "%d %c %d = ?",
        problem->operand1,
        problem->quiz_operator,
        problem->operand2
    );

    printf("Problem: %s\n", text);

    lcd_show_math(text);
}


void display_wait(void)
{
    if (wrong_answer)
        printf("Wrong! Try again.\n");

    printf("Press OK to start.\n");
}


void display_input_start(void)
{
    wrong_answer = false;

    lcd_show_input("");
}


void display_input(const char *input)
{
    lcd_show_input(input);
}


void display_submitted(int answer)
{
    printf("Submitted: %d\n", answer);
}


void display_result(bool correct)
{
    wrong_answer = !correct;

    lcd_show_result(correct);
}
