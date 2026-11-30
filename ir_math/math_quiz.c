
#include "math_quiz.h"

#include <stdlib.h>
#include <time.h>

#define ADD_MAX 30
#define SUB_MAX 30
#define MUL_MAX 9
#define DIV_MAX 9

/* ========================================
 * 내부 유틸리티
 * ======================================== */

static int random_range(int min, int max)
{
    return min + rand() % (max - min + 1);
}


/* ========================================
 * 연산별 문제 생성
 * ======================================== */

static MathProblem generate_addition(void)
{
    MathProblem problem;

    problem.operand1 = random_range(1, ADD_MAX);
    problem.operand2 = random_range(1, ADD_MAX);
    problem.quiz_operator = '+';

    problem.answer =
        problem.operand1 + problem.operand2;

    return problem;
}


static MathProblem generate_subtraction(void)
{
    MathProblem problem;

    problem.operand1 = random_range(1, SUB_MAX);

    /* 음수 정답 방지 */
    problem.operand2 =
        random_range(1, problem.operand1);

    problem.quiz_operator = '-';

    problem.answer =
        problem.operand1 - problem.operand2;

    return problem;
}


static MathProblem generate_multiplication(void)
{
    MathProblem problem;

    problem.operand1 = random_range(1, MUL_MAX);
    problem.operand2 = random_range(1, MUL_MAX);
    problem.quiz_operator = '*';

    problem.answer =
        problem.operand1 * problem.operand2;

    return problem;
}


static MathProblem generate_division(void)
{
    MathProblem problem;

    /*
     * 정답과 제수를 먼저 생성하여
     * 나머지가 없는 나눗셈 문제 생성
     */
    problem.answer = random_range(1, DIV_MAX);
    problem.operand2 = random_range(1, DIV_MAX);

    problem.operand1 =
        problem.answer * problem.operand2;

    problem.quiz_operator = '/';

    return problem;
}


/* ========================================
 * 외부 공개 함수
 * ======================================== */

void math_init(void)
{
    srand((unsigned int)time(NULL));
}


MathProblem math_generate(void)
{
    switch (random_range(0, 3)) {

        case 0:
            return generate_addition();

        case 1:
            return generate_subtraction();

        case 2:
            return generate_multiplication();

        default:
            return generate_division();
    }
}


bool math_check(
    const MathProblem *problem,
    int user_answer
)
{
    return problem->answer == user_answer;
}
