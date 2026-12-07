
#include "graphics.h"

#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>

#include <ft2build.h>
#include FT_FREETYPE_H

static uint16_t framebuffer[LCD_HEIGHT][LCD_WIDTH];

static FT_Library ft_library;
static FT_Face ft_face;

static bool font_ready = false;


/* ========================================
 * 초기화
 * ======================================== */

int gfx_init(const char *font_path)
{
    if (font_ready)
        return 0;

    if (!font_path)
        return -1;

    if (FT_Init_FreeType(&ft_library))
        return -1;

    if (FT_New_Face(
            ft_library,
            font_path,
            0,
            &ft_face)) {

        FT_Done_FreeType(ft_library);
        return -1;
    }

    font_ready = true;

    gfx_clear(LCD_BLACK);

    return 0;
}


void gfx_close(void)
{
    if (!font_ready)
        return;

    FT_Done_Face(ft_face);
    FT_Done_FreeType(ft_library);

    font_ready = false;
}


/* ========================================
 * 기본 그래픽
 * ======================================== */

void gfx_clear(uint16_t color)
{
    for (int y = 0; y < LCD_HEIGHT; y++) {
        for (int x = 0; x < LCD_WIDTH; x++) {
            framebuffer[y][x] = color;
        }
    }
}


void gfx_pixel(
    int x, int y,
    uint16_t color
)
{
    if (x < 0 || x >= LCD_WIDTH ||
        y < 0 || y >= LCD_HEIGHT)
        return;

    framebuffer[y][x] = color;
}


void gfx_rect(
    int x, int y,
    int width, int height,
    uint16_t color
)
{
    if (width <= 0 || height <= 0)
        return;

    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;

    int x1 = x + width;
    int y1 = y + height;

    if (x1 > LCD_WIDTH)
        x1 = LCD_WIDTH;

    if (y1 > LCD_HEIGHT)
        y1 = LCD_HEIGHT;

    for (int py = y0; py < y1; py++) {
        for (int px = x0; px < x1; px++) {
            framebuffer[py][px] = color;
        }
    }
}


void gfx_border(
    int x, int y,
    int width, int height,
    int thickness,
    uint16_t color
)
{
    gfx_rect(x, y, width, thickness, color);

    gfx_rect(
        x, y + height - thickness,
        width, thickness, color
    );

    gfx_rect(x, y, thickness, height, color);

    gfx_rect(
        x + width - thickness, y,
        thickness, height, color
    );
}


void gfx_circle(
    int cx, int cy,
    int radius,
    uint16_t color
)
{
    for (int y = -radius; y <= radius; y++) {
        for (int x = -radius; x <= radius; x++) {

            if (x * x + y * y <= radius * radius) {
                gfx_pixel(cx + x, cy + y, color);
            }
        }
    }
}


/* ========================================
 * UTF-8 디코딩
 * ======================================== */

static uint32_t utf8_next(const char **text)
{
    const unsigned char *p =
        (const unsigned char *)*text;

    uint32_t code;

    if (*p == 0)
        return 0;

    if (p[0] < 0x80) {

        code = p[0];
        p++;

    } else if (
        (p[0] & 0xE0) == 0xC0 &&
        (p[1] & 0xC0) == 0x80
    ) {

        code = ((p[0] & 0x1F) << 6) |
                (p[1] & 0x3F);

        p += 2;

    } else if (
        (p[0] & 0xF0) == 0xE0 &&
        (p[1] & 0xC0) == 0x80 &&
        (p[2] & 0xC0) == 0x80
    ) {

        code = ((p[0] & 0x0F) << 12) |
               ((p[1] & 0x3F) << 6) |
                (p[2] & 0x3F);

        p += 3;

    } else if (
        (p[0] & 0xF8) == 0xF0 &&
        (p[1] & 0xC0) == 0x80 &&
        (p[2] & 0xC0) == 0x80 &&
        (p[3] & 0xC0) == 0x80
    ) {

        code = ((p[0] & 0x07) << 18) |
               ((p[1] & 0x3F) << 12) |
               ((p[2] & 0x3F) << 6) |
                (p[3] & 0x3F);

        p += 4;

    } else {

        code = 0xFFFD;
        p++;
    }

    *text = (const char *)p;

    return code;
}


/* ========================================
 * 안티앨리어싱
 * ======================================== */

static uint16_t blend(
    uint16_t fg,
    uint16_t bg,
    uint8_t alpha
)
{
    int fr = (fg >> 11) & 31;
    int fg_green = (fg >> 5) & 63;
    int fb = fg & 31;

    int br = (bg >> 11) & 31;
    int bg_green = (bg >> 5) & 63;
    int bb = bg & 31;

    int r = (fr * alpha +
             br * (255 - alpha)) / 255;

    int g = (fg_green * alpha +
             bg_green * (255 - alpha)) / 255;

    int b = (fb * alpha +
             bb * (255 - alpha)) / 255;

    return (uint16_t)((r << 11) | (g << 5) | b);
}


/* ========================================
 * 문자열 크기 계산
 * ======================================== */

static int text_width(
    const char *text,
    int size
)
{
    if (!font_ready || !text || size <= 0)
        return 0;

    if (FT_Set_Pixel_Sizes(ft_face, 0, size))
        return 0;

    int width = 0;

    while (*text) {

        uint32_t code = utf8_next(&text);

        if (!FT_Load_Char(
                ft_face,
                code,
                FT_LOAD_DEFAULT)) {

            width += ft_face->glyph->advance.x >> 6;
        }
    }

    return width;
}


/* ========================================
 * 문자열 출력
 * ======================================== */

void gfx_text(
    int x, int y,
    const char *text,
    int size,
    uint16_t color
)
{
    if (!font_ready || !text || size <= 0)
        return;

    if (FT_Set_Pixel_Sizes(ft_face, 0, size))
        return;

    int pen_x = x;

    int baseline =
        y + (ft_face->size->metrics.ascender >> 6);

    while (*text) {

        uint32_t code = utf8_next(&text);

        if (FT_Load_Char(
                ft_face,
                code,
                FT_LOAD_RENDER))
            continue;

        FT_GlyphSlot glyph = ft_face->glyph;
        FT_Bitmap *bitmap = &glyph->bitmap;

        int gx = pen_x + glyph->bitmap_left;
        int gy = baseline - glyph->bitmap_top;

        if (bitmap->pixel_mode ==
            FT_PIXEL_MODE_GRAY) {

            for (unsigned int row = 0;
                 row < bitmap->rows;
                 row++) {

                const unsigned char *src;

                if (bitmap->pitch >= 0) {
                    src = bitmap->buffer +
                          row * bitmap->pitch;
                } else {
                    src = bitmap->buffer +
                          (bitmap->rows - 1 - row) *
                          (-bitmap->pitch);
                }

                for (unsigned int col = 0;
                     col < bitmap->width;
                     col++) {

                    int px = gx + (int)col;
                    int py = gy + (int)row;

                    if (px < 0 || px >= LCD_WIDTH ||
                        py < 0 || py >= LCD_HEIGHT)
                        continue;

                    framebuffer[py][px] = blend(
                        color,
                        framebuffer[py][px],
                        src[col]
                    );
                }
            }
        }

        pen_x += glyph->advance.x >> 6;
    }
}


void gfx_text_center(
    int y,
    const char *text,
    int size,
    uint16_t color
)
{
    if (!text)
        return;

    int width = text_width(text, size);

    /* 화면보다 긴 문자열은 폰트 크기 축소 */
    while (width > LCD_WIDTH - 16 && size > 10) {

        size--;

        width = text_width(text, size);
    }

    int x = (LCD_WIDTH - width) / 2;

    gfx_text(x, y, text, size, color);
}


/* ========================================
 * 실제 LCD 출력
 * ======================================== */

int gfx_present(void)
{
    return st7789v_blit(&framebuffer[0][0]);
}


/* ========================================
 * 가상 LCD 이미지 저장
 * ======================================== */

int gfx_save_ppm(const char *path)
{
    FILE *fp = fopen(path, "wb");

    if (!fp)
        return -1;

    if (fprintf(
            fp,
            "P6\n%d %d\n255\n",
            LCD_WIDTH,
            LCD_HEIGHT) < 0) {

        fclose(fp);
        return -1;
    }

    for (int y = 0; y < LCD_HEIGHT; y++) {

        for (int x = 0; x < LCD_WIDTH; x++) {

            uint16_t color = framebuffer[y][x];

            unsigned char rgb[3] = {
                ((color >> 11) & 31) * 255 / 31,
                ((color >> 5) & 63) * 255 / 63,
                (color & 31) * 255 / 31
            };

            if (fwrite(rgb, 1, 3, fp) != 3) {

                fclose(fp);
                return -1;
            }
        }
    }

    return fclose(fp) == 0 ? 0 : -1;
}
