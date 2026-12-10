#pragma once
#include <stdint.h>
void board_open(void);
void board_close(void);
void leds(int mask);
enum Theme { NEUTRAL=-1, CALM, CAUTION, ALERT };
void present(uint16_t frame[240][320]);
void menu_screen(int settings, int choice, int voice);
void countdown_screen(const char *word, int seconds, const char *notice);
void screen(const char *title, const char *first, const char *second, const char *footer, enum Theme theme);
int remote_open(void);
int remote_key(int fd); /* digits 0..9, then OK, left, right, up, down */
enum { OK = 10, LEFT, RIGHT, UP, DOWN };
