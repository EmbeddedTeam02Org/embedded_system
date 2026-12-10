#include "hw.h"
#include "build/glyphs.h"
#include <arpa/inet.h>
#include <stdlib.h>
#include <wchar.h>

#define RGB(r,g,b) (((r)>>3)<<11 | ((g)>>2)<<5 | ((b)>>3))
#define COUNT(arr) (sizeof(arr)/sizeof((arr)[0]))
static const uint16_t background = RGB(11, 23, 35), surface = RGB(24, 42, 57);
static const uint16_t white = RGB(245, 248, 249), muted = RGB(169, 190, 202);
static const uint16_t teal = RGB(108, 226, 201), ink = RGB(10, 42, 43);
static uint16_t frame[240][320];

static void box(int x, int y, int w, int h, uint16_t color)
{
    uint16_t pixel = htons(color);
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++) {
            frame[j][i] = pixel;
        }
}

// The same pass measures a string when x < 0, for right-aligned metadata.
static int text(const struct glyph *font, int x, int y, const char *s, uint16_t color)
{
    int width = 0;
    mbstate_t state = {0};
    while (*s) {
        wchar_t c;
        size_t n = mbrtowc(&c, s, MB_CUR_MAX, &state);
        if (n == (size_t) -1 || n == (size_t) -2) {
            break;
        }
        s += n;
        for (size_t k = 0; k < COUNT(body); k++) {
            const struct glyph *g = font + k;
            if (g->code != (unsigned)c) {
                continue;
            }
            if (x >= 0) {
                int left = x + width;
                for (int j = 0; j < 32 && y + j < 240; j++)
                    for (int i = 0; i < 32 && left + i < 320; i++)
                        if (g->rows[j] & (1u << i)) {
                            frame[y + j][left + i] = htons(color);
                        }
            }
            width += g->width;
            break;
        }
    }
    return width;
}
static void header(const char *title, const char *status, uint16_t accent)
{
    box(0, 0, 320, 240, background);
    text(body, 16, 12, title, white);
    int width = text(caption, -1, 0, status, muted);
    text(caption, 304 - width, 17, status, muted);
    box(16, 53, 288, 1, surface);
    box(16, 52, 36, 2, accent);
}
static void row(int y, const char *label, int selected)
{
    uint16_t fill = selected ? teal : surface;
    box(16, y + 3, 288, 48, fill);
    box(19, y, 282, 54, fill);
    text(body, 32, y + 10, label, selected ? ink : white);
    if (selected) {
        text(body, 267, y + 10, "›", ink);
    }
}
void menu_screen(int settings, int choice, int voice)
{
    const char *current = voice ? "현재 미션 · 음성" : "현재 미션 · 수학";
    header(settings ? "미션 설정" : "졸음 경보", current, teal);
    row(68, settings ? "수학" : "시작", choice == 0);
    row(133, settings ? "음성" : "설정", choice == 1);
    text(caption, 18, 204, settings ? "↑↓  이동       OK  저장" : "↑↓  이동       OK  선택", muted);
    present(frame);
}
void countdown_screen(const char *word, int seconds, const char *notice)
{
    box(0, 0, 320, 240, background);
    int label_width = text(caption, -1, 0, "말할 단어", muted);
    int word_width = text(headline, -1, 0, word, white);
    int left = (320 - label_width - 12 - word_width) / 2;
    text(caption, left, 18, "말할 단어", muted);
    text(headline, left + label_width + 12, 9, word, white);

    if (seconds >= 1 && seconds <= 3) {
        uint16_t color = htons(RGB(255, 210, 120));
        for (int y = 0; y < DIGIT_HEIGHT; y++) {
            const unsigned char *row = digits_bitmap[seconds - 1][y];
            for (int x = 0; x < DIGIT_WIDTH; x++) {
                if (row[x / 8] & (0x80 >> (x % 8))) {
                    frame[54 + y][(320 - DIGIT_WIDTH) / 2 + x] = color;
                }
            }
        }
    }
    const char *hint = *notice ? notice : "잠시 후 녹음";
    int width = text(caption, -1, 0, hint, muted);
    text(caption, (320 - width) / 2, 207, hint, muted);
    present(frame);
}
void screen(const char *title, const char *first, const char *second, const char *footer, enum Theme theme)
{
    uint16_t accent = teal;
    const char *status = "";
    switch (theme) {
    case ALERT:
        accent = RGB(255, 132, 116);
        status = "경보";
        break;
    case CAUTION:
        accent = RGB(255, 206, 96);
        break;
    case CALM:
        accent = RGB(134, 225, 160);
        break;
    default:
        break;
    }
    header(title, status, accent);
    box(16, 70, 288, 110, surface);
    box(16, 70, 4, 110, accent);
    text(headline, 32, *second ? 81 : 104, first, white);
    text(body, 32, 132, second, accent);
    text(caption, 18, 204, footer, muted);
    present(frame);
}
