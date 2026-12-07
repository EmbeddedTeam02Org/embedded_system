#include "menu.h"
#include "process.h"
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <stdlib.h>
#include <poll.h>
static volatile sig_atomic_t run = 1;
static void stop(int sig)
{
    (void)sig;
    run = 0;
}
static int execute(char *const args[])
{
    Child child = NO_CHILD;
    if (!run || launch(&child, args, 0)) {
        return 1;
    }
    int status = 0;
    while (run && !(status = reap(&child))) {
        usleep(20000);
    }
    finish(&child);
    return status != 1;
}
static int beep(char *device)
{
    char *args[] = {"aplay", "-q", "-D", device, "build/warn.wav", NULL};
    return execute(args);
}
static void wait_ok(int fd)
{
    while (run) {
        struct pollfd p = {fd, POLLIN, 0};
        if (poll(&p, 1, 300) > 0 && remote_key(fd) == OK) {
            break;
        }
    }
}
int main(int argc, char **argv)
{
    if (argc != 2) {
        return 2;
    }
    signal(SIGTERM, stop);
    signal(SIGINT, stop);
    board_open();
    if (!strcmp(argv[1], "led")) {
        const char *names[] = {"초록", "노랑", "빨강"};
        for (int n = 0; n < 3 && run; n++) {
            leds(1 << n);
            screen("LED", names[n], "", "", -1);
            sleep(4);
        }
    } else if (!strcmp(argv[1], "audio")) {
        int fd = remote_open();
        screen("Audio check", "OK   Start", "Listen + say APPLE", "", -1);
        wait_ok(fd);
        if (run) {
            screen("Speaker A", "1 beep", "AB13X", "", -1);
            if (beep("plughw:CARD=Audio,DEV=0")) {
                return 1;
            }
            sleep(2);
            screen("Speaker B", "2 beeps", "GeneralPlus", "", -1);
            if (beep("plughw:CARD=Device,DEV=0")) {
                return 1;
            }
            usleep(200000);
            if (beep("plughw:CARD=Device,DEV=0")) {
                return 1;
            }
            screen("Mic check", "OK   Record", "Say APPLE", "", -1);
            wait_ok(fd);
            if (!run) {
                return 0;
            }
            screen("Mic check", "Say APPLE", "5 seconds", "", -1);
            char *args[] = {"python3", "tools/mic_check.py", NULL};
            int result = execute(args);
            close(fd);
            screen("Audio check", "Done", "", "", -1);
            sleep(2);
            return result != 0;
        }
        close(fd);
    } else if (!strcmp(argv[1], "keys")) {
        int fd = remote_open(), choice = 0, settings = 0, voice = 0;
        menu_screen(settings, choice, voice);
        while (run) {
            struct pollfd p = {fd, POLLIN, 0};
            if (poll(&p, 1, 300) <= 0) {
                continue;
            }
            int key = remote_key(fd);
            if (key < 0) {
                continue;
            }
            fprintf(stderr, "key=%d\n", key);
            if (key == UP || key == DOWN) {
                choice = !choice;
                menu_screen(settings, choice, voice);
            } else if (key == OK && settings) {
                voice = choice;
                settings = choice = 0;
                menu_screen(0, 0, voice);
            } else if (key == OK && choice) {
                settings = 1;
                choice = voice;
                menu_screen(1, choice, voice);
            } else if (key == LEFT) {
                settings = choice = 0;
                menu_screen(0, 0, voice);
            } else {
                char name[32];
                snprintf(name, sizeof name, "Key   %s", key == RIGHT ? "RIGHT" : key == OK ? "OK" : "");
                if (key <= 9) {
                    snprintf(name, sizeof name, "Key   %d", key);
                }
                screen("IR", name, "", "←  홈", -1);
            }
        }
        close(fd);
    } else {
        return 2;
    }
    return 0;
}
