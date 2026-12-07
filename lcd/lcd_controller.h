
#ifndef LCD_CONTROLLER_H
#define LCD_CONTROLLER_H

#include <stdbool.h>

/* mock_mode:
 * false = 실제 LCD 출력
 * true  = 이미지 파일 출력
 */
int lcd_init(bool mock_mode);

void lcd_close(void);

/* 시스템 상태 화면 */
void lcd_show_normal(void);
void lcd_show_warning(void);
void lcd_show_alert(void);

/* 수학 퀴즈 화면 */
void lcd_show_math(const char *problem);
void lcd_show_input(const char *input);

/* 음성 퀴즈 화면 */
void lcd_show_word(const char *sentence);
void lcd_show_listening(void);
void lcd_show_processing(void);

/* 결과 화면 */
void lcd_show_result(bool correct);

/* 일반 메시지 */
void lcd_show_message(const char *message);

/* 화면 초기화 */
void lcd_clear(void);

#endif
