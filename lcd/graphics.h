
#ifndef GRAPHICS_H
#define GRAPHICS_H

#include <stdint.h>
#include <stdbool.h>

#include "st7789v.h"

int gfx_init(const char *font_path);
void gfx_close(void);

void gfx_clear(uint16_t color);

void gfx_pixel(
    int x, int y,
    uint16_t color
);

void gfx_rect(
    int x, int y,
    int width, int height,
    uint16_t color
);

void gfx_border(
    int x, int y,
    int width, int height,
    int thickness,
    uint16_t color
);

void gfx_circle(
    int cx, int cy,
    int radius,
    uint16_t color
);

void gfx_text(
    int x, int y,
    const char *text,
    int size,
    uint16_t color
);

void gfx_text_center(
    int y,
    const char *text,
    int size,
    uint16_t color
);

int gfx_present(void);

int gfx_save_ppm(const char *path);

#endif
