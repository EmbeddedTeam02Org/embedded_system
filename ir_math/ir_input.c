
#define _POSIX_C_SOURCE 200809L

#include "ir_input.h"

#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <time.h>
#include <linux/input.h>



/* ========================================
 * 리모컨 버튼 정의
 * ======================================== */

typedef enum {
    IR_KEY_UNKNOWN = -1,

    IR_KEY_0 = 0,
    IR_KEY_1,
    IR_KEY_2,
    IR_KEY_3,
    IR_KEY_4,
    IR_KEY_5,
    IR_KEY_6,
    IR_KEY_7,
    IR_KEY_8,
    IR_KEY_9,

    IR_KEY_OK,
    IR_KEY_STAR,
    IR_KEY_HASH,
    IR_KEY_LEFT,
    IR_KEY_RIGHT,
    IR_KEY_UP,
    IR_KEY_DOWN

} IRKey;


/* ========================================
 * 내부 유틸리티 함수
 * ======================================== */

static int64_t get_time_ms(void)
{
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);

    return (int64_t)ts.tv_sec * 1000
           + ts.tv_nsec / 1000000;
}


static IRKey decode_key(uint32_t scancode)
{
    switch (scancode) {
        case 0x52: return IR_KEY_0;
        case 0x16: return IR_KEY_1;
        case 0x19: return IR_KEY_2;
        case 0x0D: return IR_KEY_3;
        case 0x0C: return IR_KEY_4;
        case 0x18: return IR_KEY_5;
        case 0x5E: return IR_KEY_6;
        case 0x08: return IR_KEY_7;
        case 0x1C: return IR_KEY_8;
        case 0x5A: return IR_KEY_9;

        case 0x40: return IR_KEY_OK;
        case 0x42: return IR_KEY_STAR;
        case 0x4A: return IR_KEY_HASH;

        case 0x44: return IR_KEY_LEFT;
        case 0x43: return IR_KEY_RIGHT;
        case 0x46: return IR_KEY_UP;
        case 0x15: return IR_KEY_DOWN;

        default: return IR_KEY_UNKNOWN;
    }
}


/* 반복 입력 확인 */
static bool is_repeated(IRInput *ir, IRKey key)
{
    int64_t now = get_time_ms();

    bool repeated =
        ir->last_key == (int)key &&
        now - ir->last_time < IR_REPEAT_MS;

    ir->last_key = key;
    ir->last_time = now;

    return repeated;
}


/* ========================================
 * 숫자 입력 관리
 * ======================================== */

static void clear_input(IRInput *ir)
{
    ir->length = 0;
    ir->input[0] = '\0';
}


static bool append_digit(IRInput *ir, int digit)
{
    if (ir->length >= IR_MAX_INPUT)
        return false;

    ir->input[ir->length++] = '0' + digit;
    ir->input[ir->length] = '\0';

    return true;
}


static bool delete_digit(IRInput *ir)
{
    if (ir->length == 0)
        return false;

    ir->input[--ir->length] = '\0';

    return true;
}


/* ========================================
 * 입력 상태 처리
 * ======================================== */

static IREvent process_key(IRInput *ir, IRKey key)
{
    /* 제출한 숫자가 아직 소비되지 않은 경우 */
    if (ir->submitted)
        return IR_NO_EVENT;

    /* OK 버튼 처리 */
    if (key == IR_KEY_OK) {

        /* 입력 시작 */
        if (ir->state == IR_WAITING) {

            clear_input(ir);

            ir->state = IR_INPUTTING;

            return IR_STARTED;
        }

        /* 빈 입력은 제출하지 않음 */
        if (ir->length == 0)
            return IR_NO_EVENT;

        /* 입력 확정 */
        ir->number = (int)strtol(ir->input, NULL, 10);
        ir->submitted = true;
        ir->state = IR_WAITING;

        return IR_SUBMITTED;
    }

    /* 입력 대기 상태에서는 숫자 입력 무시 */
    if (ir->state != IR_INPUTTING)
        return IR_NO_EVENT;

    /* 숫자 입력 */
    if (key >= IR_KEY_0 && key <= IR_KEY_9) {

        if (append_digit(ir, (int)key))
            return IR_CHANGED;

        return IR_NO_EVENT;
    }

    /* 마지막 숫자 삭제 */
    if (key == IR_KEY_STAR || key == IR_KEY_LEFT) {

        if (delete_digit(ir))
            return IR_CHANGED;

        return IR_NO_EVENT;
    }

    /* 입력 전체 초기화 */
    if (key == IR_KEY_HASH) {

        clear_input(ir);

        return IR_CHANGED;
    }

    return IR_NO_EVENT;
}


/* ========================================
 * 외부 공개 함수
 * ======================================== */

int ir_init(IRInput *ir, const char *device_path)
{
    memset(ir, 0, sizeof(*ir));

    ir->fd = open(device_path, O_RDONLY | O_NONBLOCK);

    if (ir->fd < 0)
        return -1;

    ir->state = IR_WAITING;
    ir->last_key = IR_KEY_UNKNOWN;

    return 0;
}


void ir_close(IRInput *ir)
{
    if (ir->fd >= 0) {

        close(ir->fd);

        ir->fd = -1;
    }
}


IREvent ir_update(IRInput *ir)
{
    struct input_event event;

    /*
     * 한 번 호출할 때 최대 32개 이벤트 처리.
     * 입력 처리에 지나치게 오래 머무는 것을 방지.
     */
    for (int i = 0; i < 32; i++) {

        ssize_t size = read(
            ir->fd,
            &event,
            sizeof(event)
        );

        if (size < 0) {

            if (errno == EINTR)
                continue;

            if (errno == EAGAIN ||
                errno == EWOULDBLOCK)
                return IR_NO_EVENT;

            return IR_ERROR;
        }

        if (size != sizeof(event))
            return IR_ERROR;

        /* 스캔 코드 이외의 이벤트 무시 */
        if (event.type != EV_MSC ||
            event.code != MSC_SCAN)
            continue;

        IRKey key = decode_key(
            (uint32_t)event.value
        );

        if (key == IR_KEY_UNKNOWN)
            continue;

        /* 반복 입력 무시 */
        if (is_repeated(ir, key))
            continue;

        IREvent result = process_key(ir, key);

        if (result != IR_NO_EVENT)
            return result;
    }

    return IR_NO_EVENT;
}


const char *ir_get_input(const IRInput *ir)
{
    return ir->input;
}


IRState ir_get_state(const IRInput *ir)
{
    return ir->state;
}


bool ir_get_number(IRInput *ir, int *number)
{
    if (!ir->submitted)
        return false;

    *number = ir->number;

    ir->submitted = false;

    clear_input(ir);

    return true;
}


void ir_reset(IRInput *ir)
{
    ir->state = IR_WAITING;
    ir->submitted = false;
    ir->number = 0;

    clear_input(ir);
}
