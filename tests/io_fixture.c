// Test-only I/O endpoints for running the real controller event loop on a pipe.
#include "../hw.h"
#include <stdio.h>
#include <unistd.h>
void board_open(void) {}
int remote_open(void) { return dup(STDIN_FILENO); }
int remote_key(int fd) {
    unsigned char key;
    return read(fd,&key,1)==1 ? key : -1;
}
void leds(int mask) { fprintf(stderr,"fixture led=%d\n",mask); }
void menu_screen(int settings,int choice,int voice) { (void)settings;(void)choice;(void)voice; }
void countdown_screen(const char *word, int seconds, const char *notice) {
    (void)notice;
    fprintf(stderr,"fixture countdown=%s %d\n",word,seconds);
}
void screen(const char *title,const char *first,const char *second,const char *footer,enum Theme theme) {
    (void)title;(void)second;(void)footer;(void)theme;
    fprintf(stderr,"fixture display=%s\n",first);
}
