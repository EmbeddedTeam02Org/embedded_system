
#include "math_controller.h"

#include "ir_input.h"
#include "math_quiz.h"
#include "display.h"


/* ========================================
 * 컨트롤러 내부 상태
 * ======================================== */

typedef struct {
    IRInput ir;
    MathProblem problem;

    bool initialized;
    bool active;
    bool success;

} MathController;


/* 외부에서 직접 접근할 수 없는 내부 변수 */
static MathController controller = {0};


/* ========================================
 * 초기화
 * ======================================== */

int math_controller_init(const char *device_path)
{
    if (controller.initialized)
        return 0;

    if (ir_init(&controller.ir, device_path) < 0)
        return -1;

    math_init();

    controller.initialized = true;
    controller.active = false;
    controller.success = false;

    return 0;
}


/* ========================================
 * 퀴즈 시작
 * ======================================== */

void math_controller_start(void)
{
    if (!controller.initialized)
        return;

    /* 이미 진행 중이라면 다시 시작하지 않음 */
    if (controller.active)
        return;

    ir_reset(&controller.ir);

    controller.problem = math_generate();

    controller.active = true;
    controller.success = false;

    display_problem(&controller.problem);
    display_wait();
}


/* ========================================
 * 퀴즈 강제 종료
 * ======================================== */

void math_controller_stop(void)
{
    if (!controller.initialized)
        return;

    controller.active = false;
    controller.success = false;

    ir_reset(&controller.ir);
}


/* ========================================
 * 정답 처리
 * ======================================== */

static void process_answer(void)
{
    int user_answer;

    if (!ir_get_number(&controller.ir, &user_answer))
        return;

    display_submitted(user_answer);

    bool correct = math_check(
        &controller.problem,
        user_answer
    );

    display_result(correct);

    if (correct) {

        /* 정답 성공 이벤트 저장 */
        controller.success = true;

        /* 퀴즈 종료 */
        controller.active = false;

        ir_reset(&controller.ir);
    }
    else {

        /* 오답이면 동일한 문제 유지 */
        display_problem(&controller.problem);
        display_wait();
    }
}


/* ========================================
 * 퀴즈 상태 갱신
 * ======================================== */

int math_controller_update(void)
{
    if (!controller.initialized)
        return -1;

    IREvent event = ir_update(&controller.ir);

    /* IR 장치 오류 */
    if (event == IR_ERROR) {
        math_controller_stop();
        return -1;
    }

    /*
     * 비활성 상태에서도 IR 이벤트를 읽어
     * 이전 입력이 버퍼에 쌓이는 것을 방지한다.
     */
    if (!controller.active) {

        ir_reset(&controller.ir);

        return 0;
    }

    switch (event) {

        case IR_STARTED:

            display_input_start();

            break;


        case IR_CHANGED:

            display_input(
                ir_get_input(&controller.ir)
            );

            break;


        case IR_SUBMITTED:

            process_answer();

            break;


        case IR_NO_EVENT:
        default:

            break;
    }

    return 0;
}


/* ========================================
 * 퀴즈 상태 조회
 * ======================================== */

bool math_controller_is_active(void)
{
    return controller.active;
}


/* ========================================
 * 정답 성공 이벤트 반환
 * ======================================== */

bool math_controller_take_success(void)
{
    if (!controller.success)
        return false;

    controller.success = false;

    return true;
}


/* ========================================
 * 종료 및 자원 해제
 * ======================================== */

void math_controller_close(void)
{
    if (!controller.initialized)
        return;

    math_controller_stop();

    ir_close(&controller.ir);

    controller.initialized = false;
}
