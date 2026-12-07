#define _GNU_SOURCE
#include "hw.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <linux/gpio.h>
#include <linux/lirc.h>
#include <linux/spi/spidev.h>
#include <locale.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <wchar.h>
#include "build/glyphs.h"

static int lines = -1, spi = -1;
static uint16_t pixels[240][320];
static void fail(const char *what)
{
    perror(what);
    exit(1);
}
static void pins(unsigned mask, unsigned bits)
{
    struct gpio_v2_line_values v = {.bits = bits, .mask = mask};
    if (ioctl(lines, GPIO_V2_LINE_SET_VALUES_IOCTL, &v) < 0) {
        fail("GPIO write");
    }
}
void leds(int mask)
{
    pins(7, mask);
}
static void send_bytes(const void *data, size_t n)
{
    const unsigned char *p = data;
    while (n) {
        size_t part = n > 4096 ? 4096 : n;
        ssize_t sent = write(spi, p, part);
        if (sent < 0 && errno == EINTR) {
            continue;
        }
        if (sent <= 0) {
            fail("LCD SPI transfer");
        }
        p += sent;
        n -= sent;
    }
}
static void command(uint8_t cmd, const uint8_t *data, int len)
{
    pins(16, 0);
    send_bytes(&cmd, 1);
    pins(16, 16);
    if (len) {
        send_bytes(data, len);
    }
}
void board_close(void)
{
    if (lines >= 0) {
        struct gpio_v2_line_values off = {.mask = 63};
        ioctl(lines, GPIO_V2_LINE_SET_VALUES_IOCTL, &off);
        close(lines);
        lines = -1;
    }
    if (spi >= 0) {
        close(spi);
        spi = -1;
    }
}
void board_open(void)
{
    glob_t paths = {0};
    glob("/dev/gpiochip*", 0, NULL, &paths);
    struct gpio_v2_line_request rq = {.offsets = {17, 27, 26, 22, 25, 24}, .num_lines = 6, .consumer = "drowsiness"};
    rq.config.flags = GPIO_V2_LINE_FLAG_OUTPUT;
    for (size_t i = 0; i < paths.gl_pathc; i++) {
        int chip = open(paths.gl_pathv[i], O_RDONLY | O_CLOEXEC);
        if (chip < 0) {
            continue;
        }
        struct gpiochip_info info;
        if (!ioctl(chip, GPIO_GET_CHIPINFO_IOCTL, &info) && !strcmp(info.label, "pinctrl-rp1")) {
            if (ioctl(chip, GPIO_V2_GET_LINE_IOCTL, &rq) < 0) {
                fail("RP1 GPIO request");
            }
            lines = rq.fd;
            close(chip);
            break;
        }
        close(chip);
    }
    globfree(&paths);
    if (lines < 0) {
        fail("RP1 gpiochip");
    }
    atexit(board_close);
    spi = open("/dev/spidev0.0", O_RDWR | O_CLOEXEC);
    uint32_t speed = 16000000;
    uint8_t mode = 0;
    if (spi < 0 || ioctl(spi, SPI_IOC_WR_MODE, &mode) < 0 || ioctl(spi, SPI_IOC_WR_MAX_SPEED_HZ, &speed) < 0) {
        fail("SPI0 CE0");
    }
    usleep(100000);
    pins(8, 8);
    usleep(120000);
    // Seengreat 2-inch ST7789V register sequence, landscape RGB565.
    const uint8_t init[][16] = {{0x36, 1, 0x60}, {0x3a, 1, 0x05}, {0x21, 0},
        {0xb2, 5, 12, 12, 0, 0x33, 0x33}, {0xb7, 1, 0x35}, {0xbb, 1, 0x1f}, {0xc0, 1, 0x2c},
        {0xc2, 1, 1}, {0xc3, 1, 0x12}, {0xc4, 1, 0x20}, {0xc6, 1, 15}, {0xd0, 2, 0xa4, 0xa1},
        {0xe0, 14, 0xd0, 8, 0x11, 8, 12, 0x15, 0x39, 0x33, 0x50, 0x36, 0x13, 0x14, 0x29, 0x2d},
        {0xe1, 14, 0xd0, 8, 0x10, 8, 6, 6, 0x39, 0x44, 0x51, 11, 0x16, 0x14, 0x2f, 0x31}, {0x11, 0}
    };
    for (size_t i = 0; i < sizeof(init) / sizeof(*init); i++) {
        command(init[i][0], init[i] + 2, init[i][1]);
    }
    usleep(120000);
    command(0x29, NULL, 0);
    setlocale(LC_CTYPE, "C.UTF-8");
}
static void rect(int x, int y, int w, int h, uint16_t c)
{
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++) {
            pixels[j][i] = htons(c);
        }
}
static void label(const char *s, int y, uint16_t color)
{
    int x = 16;
    mbstate_t st = {0};
    while (*s && x < 310) {
        wchar_t c;
        size_t n = mbrtowc(&c, s, MB_CUR_MAX, &st);
        if (n == (size_t) -1 || n == (size_t) -2) {
            break;
        }
        s += n;
        for (size_t k = 0; k < sizeof(glyphs) / sizeof(*glyphs); k++) {
            const struct glyph *g = &glyphs[k];
            if (g->code != (unsigned)c) {
                continue;
            }
            for (int j = 0; j < 32; j++)
                for (int i = 0; i < 32 && x + i < 320; i++)
                    if (g->rows[j] & (1u << i)) {
                        pixels[y + j][x + i] = htons(color);
                    }
            x += g->width;
            break;
        }
    }
}
void screen(const char *title, const char *first, const char *second, const char *footer, int selected)
{
    memset(pixels, 0, sizeof pixels);
    rect(0, 0, 320, 49, 0x1249);
    label(title, 9, 0xffff);
    if (selected == 0 || selected == 1) {
        rect(0, 61 + selected * 59, 320, 50, 0x036c);
    }
    label(first, 71, 0xffff);
    label(second, 130, 0xffff);
    label(footer, 199, 0x9dfb);
    const uint8_t col[] = {0, 0, 1, 63}, row[] = {0, 0, 0, 239};
    command(0x2a, col, 4);
    command(0x2b, row, 4);
    command(0x2c, NULL, 0);
    send_bytes(pixels, sizeof pixels);
    pins(32, 32);
}
int remote_open(void)
{
    glob_t paths = {0};
    glob("/sys/class/rc/rc*/lirc*", 0, NULL, &paths);
    for (size_t i = 0; i < paths.gl_pathc; i++) {
        char path[256], line[100];
        snprintf(path, sizeof(path), "%s", paths.gl_pathv[i]);
        char *base = strrchr(path, '/');
        char node[80];
        snprintf(node, sizeof(node), "/dev/%.65s", base + 1);
        strcpy(base, "/uevent");
        FILE *f = fopen(path, "r");
        if (!f) {
            continue;
        }
        int match = 0;
        while (fgets(line, sizeof(line), f))
            if (!strcmp(line, "DRV_NAME=gpio_ir_recv\n")) {
                match = 1;
            }
        fclose(f);
        if (!match) {
            continue;
        }
        int fd = open(node, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        unsigned mode = LIRC_MODE_SCANCODE;
        if (fd < 0 || ioctl(fd, LIRC_SET_REC_MODE, &mode) < 0) {
            fail("GPIO23 LIRC scancode");
        }
        globfree(&paths);
        return fd;
    }
    globfree(&paths);
    errno = ENODEV;
    fail("gpio_ir_recv");
    return -1;
}
int remote_key(int fd)
{
    static const unsigned codes[] = {0x52, 0x16, 0x19, 0x0d, 0x0c, 0x18, 0x5e, 8, 0x1c, 0x5a, 0x40, 0x44, 0x43, 0x46, 0x15};
    struct lirc_scancode e;
    if (read(fd, &e, sizeof(e)) != sizeof(e)) {
        return -1;
    }
    if ((e.flags & LIRC_SCANCODE_FLAG_REPEAT) || e.rc_proto != RC_PROTO_NEC) {
        return -2;
    }
    for (unsigned i = 0; i < sizeof(codes) / sizeof(*codes); i++)
        if (e.scancode == codes[i]) {
            return i;
        }
    return -2;
}
