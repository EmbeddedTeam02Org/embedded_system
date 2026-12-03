
#ifndef MATH_CONTROLLER_H
#define MATH_CONTROLLER_H

#include <stdbool.h>

/* 컨트롤러 초기화 */
int math_controller_init(const char *device_path);

/* 퀴즈 시작 및 종료 */
void math_controller_start(void);
void math_controller_stop(void);

/* 퀴즈 상태 갱신 */
int math_controller_update(void);

/* 현재 퀴즈 진행 여부 */
bool math_controller_is_active(void);

/* 정답 성공 이벤트 확인 및 소비 */
bool math_controller_take_success(void);

/* 컨트롤러 자원 해제 */
void math_controller_close(void);

#endif
