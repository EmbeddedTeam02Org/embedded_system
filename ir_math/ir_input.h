
#ifndef IR_INPUT_H
#define IR_INPUT_H

#include <stdint.h>
#include <stdbool.h>

#define IR_MAX_INPUT 8
#define IR_REPEAT_MS 200

/* 입력 상태 */
typedef enum {
    IR_WAITING,
    IR_INPUTTING
} IRState;

/* 입력 처리 결과 */
typedef enum {
    IR_ERROR = -1,
    IR_NO_EVENT = 0,
    IR_STARTED,
    IR_CHANGED,
    IR_SUBMITTED
} IREvent;

/* IR 장치 및 입력 데이터 */
typedef struct {
    int fd;

    int last_key;
    int64_t last_time;

    IRState state;

    char input[IR_MAX_INPUT + 1];
    int length;

    int number;
    bool submitted;

} IRInput;

/* 초기화 및 종료 */
int ir_init(IRInput *ir, const char *device_path);
void ir_close(IRInput *ir);

/* IR 입력 갱신 (Non-blocking) */
IREvent ir_update(IRInput *ir);

/* 입력 데이터 조회 */
const char *ir_get_input(const IRInput *ir);
IRState ir_get_state(const IRInput *ir);

/* 확정된 숫자 가져오기 */
bool ir_get_number(IRInput *ir, int *number);

/* 입력 상태 초기화 */
void ir_reset(IRInput *ir);

#endif
