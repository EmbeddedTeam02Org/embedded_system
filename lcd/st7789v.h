
#ifndef ST7789V_H
#define ST7789V_H

#include <stdint.h>
#include <stdbool.h>

/* 하드웨어 설정 */
#define LCD_GPIO_CHIP  "/dev/gpiochip0"
#define LCD_SPI_DEVICE "/dev/spidev0.0"

#define LCD_WIDTH      240
#define LCD_HEIGHT     320

#define LCD_PIN_RST    27
#define LCD_PIN_DC     25
#define LCD_PIN_BL     24

#define LCD_SPI_SPEED  10000000

/* RGB565 색상 정의 */
#define LCD_BLACK      0x0000
#define LCD_WHITE      0xFFFF
#define LCD_RED        0xF800
#define LCD_GREEN      0x07E0
#define LCD_BLUE       0x001F
#define LCD_YELLOW     0xFFE0
#define LCD_CYAN       0x07FF
#define LCD_MAGENTA    0xF81F

/* 초기화 및 종료 */
int st7789v_init(void);
void st7789v_close(void);

/* 백라이트 제어 */
int st7789v_backlight(bool on);

/* 화면 출력 */
int st7789v_fill(uint16_t color);

/* RGB888 -> RGB565 변환 */
uint16_t st7789v_rgb(
    uint8_t red,
    uint8_t green,
    uint8_t blue
);

int st7789v_blit(const uint16_t *pixels);

#endif
