#define _GNU_SOURCE
#include "hw.h"
#include "process.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

typedef enum { HOME, SETTINGS, WATCH, MATH, VOICE, RECORD, RECOGNIZE, SUCCESS } State;
static State state = HOME;
static int choice, voice_mode, level = -2, epoch, mission, attempt, a, b, last_led = -1, seq;
static char digits[3], notice[48], setting[600];
static const char *word;
static bool dirty = true, sim = false;
static long last_frame, deadline, last_warn = -10000, alarm_at, notice_until, fresh;
static long first_done, first_seq;
static volatile sig_atomic_t running = 1;
static Child vision = NO_CHILD, speech = NO_CHILD, player = NO_CHILD;
static int ir = -1;
static long now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_BOOTTIME, &t);
    return t.tv_sec * 1000 + t.tv_nsec / 1000000;
}
static void logmsg(const char *fmt, ...)
{
    char line[512];
    va_list args;
    va_start(args, fmt);
    vsnprintf(line, sizeof line, fmt, args);
    va_end(args);
    fprintf(stderr, "%ld %s\n", now(), line);
}
static void stop(int sig)
{
    (void)sig;
    running = 0;
}
static void cleanup(void)
{
    finish(&player);
    finish(&speech);
    finish(&vision);
    if (ir >= 0) {
        close(ir);
    }
}
static void set_state(State s)
{
    state = s;
    dirty = true;
    notice[0] = 0;
    logmsg("state=%d epoch=%d mission=%d attempt=%d", s, epoch, mission, attempt);
}
static void message(const char *s)
{
    snprintf(notice, sizeof notice, "%s", s);
    notice_until = now() + 1700;
    dirty = true;
}
static void settings_init(void)
{
    const char *dir = getenv("STATE_DIRECTORY");
    char fallback[512];
    if (!dir) {
        const char *home = getenv("HOME");
        if (!home) {
            exit(1);
        }
        snprintf(fallback, sizeof fallback, "%s/.pi-drowsiness%s", home, sim ? "-sim" : "");
        dir = fallback;
    }
    if (mkdir(dir, 0700) < 0 && errno != EEXIST) {
        perror(dir);
        exit(1);
    }
    if (snprintf(setting, sizeof setting, "%s/mission", dir) >= (int)sizeof setting) {
        exit(1);
    }
    FILE *f = fopen(setting, "r");
    if (f) {
        char line[32];
        voice_mode = fgets(line, sizeof line, f) && !strcmp(line, "voice\n");
        fclose(f);
    }
}
static bool save_mode(int v)
{
    char tmp[640];
    snprintf(tmp, sizeof tmp, "%s.XXXXXX", setting);
    int fd = mkstemp(tmp);
    if (fd < 0) {
        return false;
    }
    const char *s = v ? "voice\n" : "math\n";
    size_t n = strlen(s);
    bool ok = write(fd, s, n) == (ssize_t)n && fsync(fd) == 0;
    if (close(fd) < 0) {
        ok = false;
    }
    if (ok && rename(tmp, setting) == 0) {
        voice_mode = v;
        logmsg("saved=%s", v ? "voice" : "math");
        return true;
    }
    unlink(tmp);
    return false;
}
static void play(bool alarm)
{
    finish(&player);
    logmsg("play_request=%s", alarm ? "danger" : "warn");
    if (!sim) {
        char *args[] = {"aplay", "-q", "-D", getenv("SPEAKER"), alarm ? "build/alarm.wav" : "build/warn.wav", NULL};
        if (launch(&player, args, 0) < 0) {
            message("Speaker error");
        }
    }
    alarm_at = now() + 760;
}
static void watch(void)
{
    finish(&vision);
    seq = 0;
    last_frame = first_done = first_seq = 0;
    level = -2;
    epoch++;
    last_warn = -10000;
    set_state(WATCH);
    char *args[] = {getenv("VISION_PY"), "workers/vision.py", NULL};
    if (!sim && launch(&vision, args, 1) < 0) {
        message("Camera error");
    }
}
static void solved(void)
{
    finish(&player);
    set_state(SUCCESS);
    deadline = now() + 1000;
    logmsg("mission_solved=%d", mission);
}
static void danger(void)
{
    mission++;
    attempt = 0;
    digits[0] = 0;
    a = 1 + rand() % 9;
    b = 1 + rand() % 9;
    static const char *words[] = {"apple", "hello", "yellow", "water"};
    word = words[rand() % 4];
    set_state(voice_mode ? VOICE : MATH);
    if (voice_mode) {
        logmsg("voice word=%s", word);
    } else {
        logmsg("math %d x %d", a, b);
    }
    play(true);
}
static void observation(const char *line)
{
    int n, lv, valid, closed;
    long stamp, done;
    if (state != WATCH || sscanf(line, "%d %ld %ld %d %d %d", &n, &stamp, &done, &lv, &valid, &closed) != 6) {
        return;
    }
    long t = now();
    if (n <= seq || stamp <= last_frame || done < stamp || stamp > t || t - stamp > fresh) {
        return;
    }
    seq = n;
    last_frame = stamp;
    if (!first_done) {
        first_done = done;
        first_seq = n;
    }
    if (n % 50 == 0 && done > first_done) {
        logmsg("fps=%.2f frame=%d level=%d valid_ms=%d closed_ms=%d", 1000.*(n - first_seq) / (done - first_done), n, lv, valid, closed);
    }
    if (level == lv) {
        return;
    }
    level = lv;
    dirty = true;
    logmsg("level=%d frame_ms=%ld inference_ms=%ld c_ms=%ld valid_ms=%d closed_ms=%d", lv, stamp, done, t, valid, closed);
    if (lv == 2) {
        danger();
    }
    if (lv == 1 && t - last_warn >= 5000) {
        last_warn = t;
        play(false);
    }
}
static void retry_voice(const char *why)
{
    set_state(VOICE);
    message(why);
    alarm_at = 0;
}
static void transcript(const char *s)
{
    if (state == RECORD && !strcmp(s, "recorded")) {
        set_state(RECOGNIZE);
        deadline = now() + 16000;
        play(true);
    } else if (state == RECOGNIZE && !strncmp(s, "result ", 7)) {
        logmsg("transcript=%s", s + 7);
        if (!strcmp(s + 7, word)) {
            solved();
        } else {
            retry_voice("다시 시도");
        }
    }
}
static void key(int k)
{
    if (k < 0) {
        return;
    }
    logmsg("key=%d", k);
    if (state == HOME || state == SETTINGS) {
        if (k == UP || k == DOWN) {
            choice = !choice;
            dirty = true;
        } else if (k == LEFT) {
            choice = 0;
            set_state(HOME);
        } else if (k == OK && state == SETTINGS) {
            if (save_mode(choice)) {
                choice = 0;
                set_state(HOME);
            } else {
                message("Save error");
            }
        } else if (k == OK && choice) {
            choice = voice_mode;
            set_state(SETTINGS);
        } else if (k == OK) {
            watch();
        }
    } else if (state == WATCH && k == LEFT) {
        finish(&vision);
        finish(&player);
        choice = 0;
        set_state(HOME);
    } else if (state == MATH) {
        size_t len = strlen(digits);
        if (k <= 9 && len < 2) {
            digits[len] = '0' + k;
            digits[len + 1] = 0;
            notice[0] = 0;
        }
        if (k == LEFT && len) {
            digits[len - 1] = 0;
        }
        if (k == OK) {
            logmsg("math_submit=%s", digits);
            if (len && atoi(digits) == a * b) {
                solved();
            } else {
                digits[0] = 0;
                message("다시 시도");
                logmsg("wrong math");
            }
        }
        dirty = true;
    } else if (state == VOICE && k == OK) {
        finish(&speech);
        finish(&player);
        attempt++;
        set_state(RECORD);
        deadline = now() + 4500;
        char *args[] = {"/usr/bin/python3", "workers/voice.py", NULL};
        if (!sim && launch(&speech, args, 1) < 0) {
            retry_voice("Mic error");
        }
    }
}
static void draw(void)
{
    dirty = false;
    if (sim) {
        return;
    }
    char first[80] = "", second[80] = "";
    const char *title = "", *foot = notice;
    enum Theme theme = NEUTRAL;
    switch (state) {
    case HOME:
    case SETTINGS:
        if (!notice[0]) {
            menu_screen(state == SETTINGS, choice, voice_mode);
            return;
        }
        title = "설정";
        break;
    case WATCH:
        title = voice_mode ? "감시   /   음성" : "감시   /   수학";
        snprintf(first, sizeof first, "%s", !vision.pid ? "Camera error" : !last_frame ? "Camera ..." : level == -2 ? "얼굴 없음" : level == -1 ? "관측 중" : level == 0 ? "정상" : "주의");
        theme = level == 0 ? CALM : level == 1 ? CAUTION : NEUTRAL;
        if (!*foot) {
            foot = "←  홈";
        }
        break;
    case MATH:
        theme = ALERT;
        title = "수학 미션";
        snprintf(first, sizeof first, "%d  ×  %d  =  ?", a, b);
        snprintf(second, sizeof second, "답    %s", digits[0] ? digits : "_");
        if (!*foot) {
            foot = "←  지움       OK  제출";
        }
        break;
    case VOICE:
    case RECORD:
    case RECOGNIZE:
        theme = ALERT;
        title = "음성 미션";
        snprintf(first, sizeof first, "%s", word);
        snprintf(second, sizeof second, "%s", state == VOICE ? "OK   녹음 시작" : state == RECORD ? "녹음 중" : "음성 인식 중");
        break;
    case SUCCESS:
        theme = CALM;
        title = "정답";
        snprintf(first, sizeof first, "감시 시작");
        break;
    }
    screen(title, first, second, foot, theme);
}
static void tick(void)
{
    long t = now();
    int s = reap(&player);
    if (s < 0) {
        message("Speaker error");
    }
    if (state == WATCH && last_frame && t - last_frame > fresh && level != -2) {
        level = -2;
        dirty = true;
        logmsg("stale");
    }
    if (notice[0] && t >= notice_until) {
        notice[0] = 0;
        dirty = true;
    }
    if ((state == RECORD || state == RECOGNIZE) && t >= deadline) {
        finish(&speech);
        retry_voice("Timeout");
    }
    if (state == SUCCESS && t >= deadline) {
        watch();
    }
    bool alarm = state >= MATH && state <= RECOGNIZE;
    if (alarm && state != RECORD && !player.pid && t >= alarm_at) {
        play(true);
    }
    int lights = 0;
    if (alarm) {
        lights = (t / 125) % 2 ? 4 : 0;
    } else if (state == WATCH && level == 0) {
        lights = 1;
    } else if (state == WATCH && level == 1) {
        lights = (t / 500) % 2 ? 2 : 0;
    }
    if (lights != last_led) {
        if (!sim) {
            leds(lights);
        }
        last_led = lights;
    }
    if (dirty) {
        draw();
    }
}
static void simulation(const char *line)
{
    int k, lv;
    if (sscanf(line, "key %d", &k) == 1) {
        key(k);
    } else if (sscanf(line, "level %d", &lv) == 1) {
        char buf[100];
        long t = now();
        snprintf(buf, sizeof buf, "%d %ld %ld %d 10000 6000", seq + 1, t, t, lv);
        observation(buf);
    } else if (!strcmp(line, "answer") && state == MATH) {
        snprintf(digits, sizeof digits, "%d", a * b);
        key(OK);
    } else if (!strcmp(line, "correct") && state == RECOGNIZE) {
        char buf[80];
        snprintf(buf, sizeof buf, "result %s", word);
        transcript(buf);
    } else if (!strcmp(line, "quit")) {
        running = 0;
    } else {
        transcript(line);
    }
}
int main(int argc, char **argv)
{
    sim = argc == 2 && !strcmp(argv[1], "--simulate");
    if (argc > 1 && !sim) {
        return 2;
    }
    signal(SIGINT, stop);
    signal(SIGTERM, stop);
    signal(SIGPIPE, SIG_IGN);
    settings_init();
    srand((unsigned)(now()^getpid()));
    fresh = atoi(getenv("FRESH_MS"));
    if (!sim) {
        if (!getenv("MIC") || !getenv("SPEAKER")) {
            fprintf(stderr, "Set MIC and SPEAKER in settings.env\n");
            return 1;
        }
        board_open();
        ir = remote_open();
    }
    atexit(cleanup);
    Child input = NO_CHILD;
    if (sim) {
        input.fd = STDIN_FILENO;
        fcntl(0, F_SETFL, O_NONBLOCK);
    }
    logmsg("home mode=%s", voice_mode ? "voice" : "math");
    while (running) {
        tick();
        struct pollfd fds[] = {{sim ? 0 : ir, POLLIN, 0}, {vision.fd, POLLIN, 0}, {speech.fd, POLLIN, 0}};
        if (poll(fds, 3, 20) < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("poll");
            return 1;
        }
        if (fds[0].revents) {
            if (sim) {
                if (read_lines(&input, simulation)) {
                    running = 0;
                }
            } else if (fds[0].revents & (POLLERR | POLLHUP | POLLNVAL)) {
                fprintf(stderr, "IR disconnected\n");
                return 1;
            } else {
                key(remote_key(ir));
            }
        }
        if (vision.fd >= 0 && fds[1].fd == vision.fd && fds[1].revents && read_lines(&vision, observation)) {
            finish(&vision);
            level = -2;
            dirty = true;
            logmsg("vision exited");
        }
        if (speech.fd >= 0 && fds[2].fd == speech.fd && fds[2].revents && read_lines(&speech, transcript)) {
            finish(&speech);
            if (state == RECORD || state == RECOGNIZE) {
                retry_voice("Mic / STT error");
            }
        }
    }
    return 0;
}
