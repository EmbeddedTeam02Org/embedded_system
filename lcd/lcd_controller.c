
#include "lcd_controller.h"

#include "graphics.h"
#include "st7789v.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DEFAULT_FONT \
    "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc"

#define COLOR_BG       0x0862
#define COLOR_PANEL    0x18C6
#define COLOR_MUTED    0xBDF7

#define COLOR_NORMAL   0x46D1
#define COLOR_WARNING  0xFE49
#define COLOR_ALERT    0xF986
#define COLOR_MATH     0x65DF
#define COLOR_VOICE    0xB51F

static bool initialized = false;
static bool mock = false;

static unsigned int frame_number = 0;

static char current_problem[128];
static char current_sentence[256];


/* ========================================
 * 최종 화면 출력
 * ======================================== */

static void present(void)
{
    if (!initialized)
        return;

    if (mock) {

        char filename[64];

        snprintf(
            filename,
            sizeof(filename),
            "lcd_%04u.ppm",
            frame_number++
        );

        if (gfx_save_ppm(filename) < 0) {
            perror("LCD preview");
            return;
        }

        printf("[LCD MOCK] %s\n", filename);

    } else {

        if (gfx_present() < 0)
            fprintf(stderr, "LCD output failed.\n");
    }
}


/* ========================================
 * 초기화 및 종료
 * ======================================== */

int lcd_init(bool mock_mode)
{
    if (initialized)
        return 0;

    mock = mock_mode;

    const char *font = getenv("LCD_FONT");

    if (!font)
        font = DEFAULT_FONT;

    if (gfx_init(font) < 0) {

        fprintf(
            stderr,
            "Font initialization failed: %s\n",
            font
        );

        return -1;
    }

    if (!mock && st7789v_init() < 0) {

        gfx_close();

        return -1;
    }

    initialized = true;

    return 0;
}


void lcd_close(void)
{
    if (!initialized)
        return;

    if (!mock)
        st7789v_close();

    gfx_close();

    initialized = false;
}


/* ========================================
 * 공통 UI 구성
 * ======================================== */

static void draw_header(
    const char *title,
    uint16_t color
)
{
    gfx_clear(COLOR_BG);

    gfx_rect(
        0, 0,
        LCD_WIDTH, 38,
        COLOR_PANEL
    );

    gfx_rect(
        0, 36,
        LCD_WIDTH, 2,
        color
    );

    gfx_text(
        12, 7,
        title,
        15,
        color
    );
}


static void draw_footer(
    const char *text,
    uint16_t color
)
{
    gfx_rect(
        12, 280,
        LCD_WIDTH - 24, 28,
        COLOR_PANEL
    );

    gfx_text_center(
        282,
        text,
        14,
        color
    );
}


static void draw_status(
    const char *header,
    const char *symbol,
    const char *title,
    const char *description,
    const char *footer,
    uint16_t color
)
{
    draw_header(header, color);

    gfx_circle(120, 113, 45, color);
    gfx_circle(120, 113, 41, COLOR_BG);

    gfx_text_center(
        88, symbol, 34, color
    );

    gfx_text_center(
        174, title, 27, LCD_WHITE
    );

    gfx_text_center(
        218, description, 16, COLOR_MUTED
    );

    draw_footer(footer, color);

    present();
}


/* ========================================
 * 시스템 상태 화면
 * ======================================== */

void lcd_show_normal(void)
{
    draw_status(
        "SYSTEM MONITOR",
        "OK",
        "정상 상태",
        "졸음 감지 중",
        "MONITORING",
        COLOR_NORMAL
    );
}


void lcd_show_warning(void)
{
    draw_status(
        "WARNING LEVEL 1",
        "!",
        "졸음 주의",
        "집중해 주세요",
        "BUZZER ACTIVE",
        COLOR_WARNING
    );
}


void lcd_show_alert(void)
{
    draw_status(
        "WARNING LEVEL 2",
        "!",
        "위험 경고",
        "각성 미션을 시작하세요",
        "WAKE UP",
        COLOR_ALERT
    );
}


/* ========================================
 * 수학 퀴즈 화면
 * ======================================== */

static void draw_math(
    const char *input,
    const char *guide
)
{
    draw_header(
        "MATH QUIZ",
        COLOR_MATH
    );

    gfx_text_center(
        69,
        "정답을 입력하세요",
        17,
        COLOR_MUTED
    );

    gfx_text_center(
        117,
        current_problem,
        34,
        LCD_WHITE
    );

    gfx_rect(
        16, 178,
        208, 68,
        COLOR_PANEL
    );

    gfx_border(
        16, 178,
        208, 68,
        2,
        COLOR_MATH
    );

    gfx_text_center(
        187,
        input && input[0] ? input : "_",
        36,
        COLOR_MATH
    );

    draw_footer(guide, COLOR_MATH);

    present();
}


void lcd_show_math(const char *problem)
{
    snprintf(
        current_problem,
        sizeof(current_problem),
        "%s",
        problem ? problem : ""
    );

    draw_math("", "PRESS OK TO START");
}


void lcd_show_input(const char *input)
{
    draw_math(input, "PRESS OK TO SUBMIT");
}


/* ========================================
 * 음성 퀴즈 화면
 * ======================================== */

static void draw_voice(
    const char *status,
    const char *footer
)
{
    draw_header(
        "VOICE QUIZ",
        COLOR_VOICE
    );

    gfx_text_center(
        65,
        "문장을 따라 말하세요",
        17,
        COLOR_MUTED
    );

    gfx_text_center(
        120,
        current_sentence,
        24,
        LCD_WHITE
    );

    gfx_rect(
        16, 178,
        208, 68,
        COLOR_PANEL
    );

    gfx_border(
        16, 178,
        208, 68,
        2,
        COLOR_VOICE
    );

    gfx_text_center(
        197,
        status,
        22,
        COLOR_VOICE
    );

    draw_footer(
        footer,
        COLOR_VOICE
    );

    present();
}


void lcd_show_word(const char *sentence)
{
    snprintf(
        current_sentence,
        sizeof(current_sentence),
        "%s",
        sentence ? sentence : ""
    );

    draw_voice(
        "READY",
        "REPEAT AFTER ME"
    );
}


void lcd_show_listening(void)
{
    draw_voice(
        "LISTENING...",
        "VOICE INPUT"
    );
}


void lcd_show_processing(void)
{
    draw_voice(
        "PROCESSING...",
        "WHISPER AI"
    );
}


/* ========================================
 * 결과 화면
 * ======================================== */

void lcd_show_result(bool correct)
{
    if (correct) {

        draw_status(
            "MISSION RESULT",
            "OK",
            "정답입니다!",
            "미션 성공",
            "PASS",
            COLOR_NORMAL
        );

    } else {

        draw_status(
            "MISSION RESULT",
            "X",
            "오답입니다!",
            "다시 시도하세요",
            "TRY AGAIN",
            COLOR_ALERT
        );
    }
}


/* ========================================
 * 일반 화면
 * ======================================== */

void lcd_show_message(const char *message)
{
    draw_header(
        "SYSTEM MESSAGE",
        COLOR_MATH
    );

    gfx_text_center(
        135,
        message,
        22,
        LCD_WHITE
    );

    present();
}


void lcd_clear(void)
{
    gfx_clear(LCD_BLACK);

    present();
}
