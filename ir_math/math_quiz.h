#ifndef MATH_QUIZ_H
#define MATH_QUIZ_H

#include <stdbool.h>

/* 수학 문제 자료구조 */
typedef struct {
    int operand1;
    int operand2;
    char quiz_operator;
    int answer;
} MathProblem;

/* 난수 생성 초기화 */
void math_init(void);

/* 랜덤 문제 생성 */
MathProblem math_generate(void);

/* 정답 검증 */
bool math_check(
    const MathProblem *problem,
    int user_answer
);

#endif
