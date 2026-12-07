
#define _POSIX_C_SOURCE 200809L

#include "st7789v.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <time.h>

#include <sys/ioctl.h>
#include <linux/spi/spidev.h>

#include <gpiod.h>


/* ========================================
 * ST7789V 명령어 정의
 * ======================================== */

#define ST7789_SWRESET  0x01
#define ST7789_SLPOUT   0x11
#define ST7789_NORON    0x13
#define ST7789_INVON    0x21
#define ST7789_DISPOFF  0x28
#define ST7789_DISPON   0x29
#define ST7789_CASET    0x2A
#define ST7789_RASET    0x2B
#define ST7789_RAMWR    0x2C
#define ST7789_MADCTL   0x36
#define ST7789_COLMOD   0x3A

#define SPI_BUFFER_SIZE 4096


/* ========================================
 * 드라이버 내부 상태
 * ======================================== */

static int spi_fd = -1;

static struct gpiod_line_request *gpio_request = NULL;

static bool initialized = false;


/* ========================================
 * 시간 지연 함수
 * ======================================== */

static void delay_ms(unsigned int ms)
{
    struct timespec ts;

    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;

    while (nanosleep(&ts, &ts) < 0 &&
           errno == EINTR) {
    }
}


/* ========================================
 * GPIO 초기화
 * ======================================== */

static int gpio_init(void)
{
    struct gpiod_chip *chip = NULL;
    struct gpiod_line_settings *settings = NULL;
    struct gpiod_line_config *line_config = NULL;
    struct gpiod_request_config *request_config = NULL;

    int result = -1;

    unsigned int pins[] = {
        LCD_PIN_RST,
        LCD_PIN_DC,
        LCD_PIN_BL
    };

    chip = gpiod_chip_open(LCD_GPIO_CHIP);

    if (!chip)
        goto cleanup;

    settings = gpiod_line_settings_new();
    line_config = gpiod_line_config_new();
    request_config = gpiod_request_config_new();

    if (!settings || !line_config || !request_config)
        goto cleanup;

    if (gpiod_line_settings_set_direction(
            settings,
            GPIOD_LINE_DIRECTION_OUTPUT) < 0)
        goto cleanup;

    if (gpiod_line_settings_set_output_value(
            settings,
            GPIOD_LINE_VALUE_INACTIVE) < 0)
        goto cleanup;

    if (gpiod_line_config_add_line_settings(
            line_config,
            pins,
            3,
            settings) < 0)
        goto cleanup;

    gpiod_request_config_set_consumer(
        request_config,
        "st7789v"
    );

    gpio_request = gpiod_chip_request_lines(
        chip,
        request_config,
        line_config
    );

    if (!gpio_request)
        goto cleanup;

    result = 0;

cleanup:

    if (request_config)
        gpiod_request_config_free(request_config);

    if (line_config)
        gpiod_line_config_free(line_config);

    if (settings)
        gpiod_line_settings_free(settings);

    if (chip)
        gpiod_chip_close(chip);

    return result;
}


/* GPIO 출력값 설정 */
static int gpio_write(unsigned int pin, bool value)
{
    if (!gpio_request)
        return -1;

    return gpiod_line_request_set_value(
        gpio_request,
        pin,
        value
            ? GPIOD_LINE_VALUE_ACTIVE
            : GPIOD_LINE_VALUE_INACTIVE
    );
}


/* ========================================
 * SPI 초기화
 * ======================================== */

static int spi_init(void)
{
    uint8_t mode = SPI_MODE_0;
    uint8_t bits = 8;
    uint32_t speed = LCD_SPI_SPEED;

    spi_fd = open(
        LCD_SPI_DEVICE,
        O_RDWR
    );

    if (spi_fd < 0)
        return -1;

    if (ioctl(spi_fd, SPI_IOC_WR_MODE, &mode) < 0)
        return -1;

    if (ioctl(
            spi_fd,
            SPI_IOC_WR_BITS_PER_WORD,
            &bits) < 0)
        return -1;

    if (ioctl(
            spi_fd,
            SPI_IOC_WR_MAX_SPEED_HZ,
            &speed) < 0)
        return -1;

    return 0;
}


/* ========================================
 * SPI 데이터 전송
 * ======================================== */

static int spi_write(
    const uint8_t *data,
    size_t length
)
{
    while (length > 0) {

        size_t chunk =
            length > SPI_BUFFER_SIZE
            ? SPI_BUFFER_SIZE
            : length;

        ssize_t written =
            write(spi_fd, data, chunk);

        if (written < 0 && errno == EINTR)
            continue;

        if (written <= 0)
            return -1;

        data += written;
        length -= (size_t)written;
    }

    return 0;
}


/* 명령어 전송 */
static int write_command(uint8_t command)
{
    if (gpio_write(LCD_PIN_DC, false) < 0)
        return -1;

    return spi_write(&command, 1);
}


/* 데이터 전송 */
static int write_data(
    const uint8_t *data,
    size_t length
)
{
    if (gpio_write(LCD_PIN_DC, true) < 0)
        return -1;

    return spi_write(data, length);
}


/* 명령어 + 데이터 전송 */
static int write_register(
    uint8_t command,
    const uint8_t *data,
    size_t length
)
{
    if (write_command(command) < 0)
        return -1;

    if (length > 0) {
        if (write_data(data, length) < 0)
            return -1;
    }

    return 0;
}


/* ========================================
 * LCD 하드웨어 리셋
 * ======================================== */

static int hardware_reset(void)
{
    if (gpio_write(LCD_PIN_RST, true) < 0)
        return -1;

    delay_ms(20);

    if (gpio_write(LCD_PIN_RST, false) < 0)
        return -1;

    delay_ms(20);

    if (gpio_write(LCD_PIN_RST, true) < 0)
        return -1;

    delay_ms(120);

    return 0;
}


/* ========================================
 * LCD 초기화 명령
 * ======================================== */

static int lcd_initialize_registers(void)
{
    /* 소프트웨어 리셋 */
    if (write_command(ST7789_SWRESET) < 0)
        return -1;

    delay_ms(150);

    /* 절전 모드 해제 */
    if (write_command(ST7789_SLPOUT) < 0)
        return -1;

    delay_ms(120);

    /* RGB565: 16bit pixel format */
    uint8_t color_mode = 0x55;

    if (write_register(
            ST7789_COLMOD,
            &color_mode,
            1) < 0)
        return -1;

    /* 화면 방향 설정 */
    uint8_t madctl = 0x00;

    if (write_register(
            ST7789_MADCTL,
            &madctl,
            1) < 0)
        return -1;

    /* IPS 패널 색상 반전 설정 */
    if (write_command(ST7789_INVON) < 0)
        return -1;

    /* 정상 표시 모드 */
    if (write_command(ST7789_NORON) < 0)
        return -1;

    delay_ms(10);

    /* 디스플레이 활성화 */
    if (write_command(ST7789_DISPON) < 0)
        return -1;

    delay_ms(120);

    return 0;
}


/* ========================================
 * 픽셀 출력 영역 설정
 * ======================================== */

static int set_window(
    uint16_t x0,
    uint16_t y0,
    uint16_t x1,
    uint16_t y1
)
{
    uint8_t column_data[] = {
        (uint8_t)(x0 >> 8),
        (uint8_t)(x0 & 0xFF),
        (uint8_t)(x1 >> 8),
        (uint8_t)(x1 & 0xFF)
    };

    uint8_t row_data[] = {
        (uint8_t)(y0 >> 8),
        (uint8_t)(y0 & 0xFF),
        (uint8_t)(y1 >> 8),
        (uint8_t)(y1 & 0xFF)
    };

    if (write_register(
            ST7789_CASET,
            column_data,
            4) < 0)
        return -1;

    if (write_register(
            ST7789_RASET,
            row_data,
            4) < 0)
        return -1;

    if (write_command(ST7789_RAMWR) < 0)
        return -1;

    return 0;
}


/* ========================================
 * 전체 화면 색상 채우기
 * ======================================== */

int st7789v_fill(uint16_t color)
{
    if (!initialized)
        return -1;

    if (set_window(
            0,
            0,
            LCD_WIDTH - 1,
            LCD_HEIGHT - 1) < 0)
        return -1;

    uint8_t buffer[SPI_BUFFER_SIZE];

    uint8_t high = (uint8_t)(color >> 8);
    uint8_t low = (uint8_t)(color & 0xFF);

    for (size_t i = 0;
         i < sizeof(buffer);
         i += 2) {

        buffer[i] = high;
        buffer[i + 1] = low;
    }

    size_t remaining =
        (size_t)LCD_WIDTH * LCD_HEIGHT * 2;

    while (remaining > 0) {

        size_t chunk =
            remaining > sizeof(buffer)
            ? sizeof(buffer)
            : remaining;

        if (write_data(buffer, chunk) < 0)
            return -1;

        remaining -= chunk;
    }

    return 0;
}


/* ========================================
 * 백라이트 제어
 * ======================================== */

int st7789v_backlight(bool on)
{
    return gpio_write(LCD_PIN_BL, on);
}


/* ========================================
 * RGB565 색상 변환
 * ======================================== */

uint16_t st7789v_rgb(
    uint8_t red,
    uint8_t green,
    uint8_t blue
)
{
    return (uint16_t)(
        ((red   & 0xF8) << 8) |
        ((green & 0xFC) << 3) |
        (blue >> 3)
    );
}


/* ========================================
 * 외부 초기화 함수
 * ======================================== */

int st7789v_init(void)
{
    if (initialized)
        return 0;

    if (gpio_init() < 0) {
        perror("GPIO initialization");
        goto error;
    }

    if (spi_init() < 0) {
        perror("SPI initialization");
        goto error;
    }

    if (hardware_reset() < 0) {
        perror("LCD hardware reset");
        goto error;
    }

    if (lcd_initialize_registers() < 0) {
        perror("LCD register initialization");
        goto error;
    }

    initialized = true;

    /* 초기 화면을 검은색으로 설정 */
    if (st7789v_fill(LCD_BLACK) < 0) {
        perror("LCD initial fill");
        goto error;
    }

    if (st7789v_backlight(true) < 0) {
        perror("LCD backlight");
        goto error;
    }

    return 0;

error:

    st7789v_close();

    return -1;
}


/* ========================================
 * 드라이버 종료
 * ======================================== */

void st7789v_close(void)
{
    if (gpio_request) {

        st7789v_backlight(false);

        if (initialized && spi_fd >= 0)
            write_command(ST7789_DISPOFF);

        gpiod_line_request_release(gpio_request);

        gpio_request = NULL;
    }

    if (spi_fd >= 0) {

        close(spi_fd);

        spi_fd = -1;
    }

    initialized = false;
}

int st7789v_blit(const uint16_t *pixels)
{
    if (!initialized || !pixels)
        return -1;

    if (set_window(
            0,
            0,
            LCD_WIDTH - 1,
            LCD_HEIGHT - 1) < 0)
        return -1;

    uint8_t buffer[SPI_BUFFER_SIZE];

    size_t total =
        (size_t)LCD_WIDTH * LCD_HEIGHT;

    size_t offset = 0;

    while (offset < total) {

        size_t count = total - offset;

        if (count > sizeof(buffer) / 2)
            count = sizeof(buffer) / 2;

        for (size_t i = 0; i < count; i++) {

            uint16_t color = pixels[offset + i];

            buffer[i * 2] =
                (uint8_t)(color >> 8);

            buffer[i * 2 + 1] =
                (uint8_t)(color & 0xFF);
        }

        if (write_data(buffer, count * 2) < 0)
            return -1;

        offset += count;
    }

    return 0;
}