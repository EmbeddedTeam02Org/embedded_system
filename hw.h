#pragma once
void board_open(void);
void board_close(void);
void leds(int mask);
void screen(const char *title, const char *first, const char *second, const char *footer, int select);
int remote_open(void);
int remote_key(int fd); /* digits 0..9, then OK, left, right, up, down */
enum { OK = 10, LEFT, RIGHT, UP, DOWN };
