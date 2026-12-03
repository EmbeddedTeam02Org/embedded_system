
#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdbool.h>
#include "math_quiz.h"

/* 출력 장치 초기화 및 종료 */
void display_init(void);
void display_close(void);

/* 화면 초기화 */
void display_clear(void);

/* 수학 문제 출력 */
void display_problem(const MathProblem *problem);

/* 입력 대기 및 시작 */
void display_wait(void);
void display_input_start(void);

/* 현재 입력값 출력 */
void display_input(const char *input);

/* 제출한 정답 출력 */
void display_submitted(int answer);

/* 정답 여부 출력 */
void display_result(bool correct);

#endif
