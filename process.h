#pragma once
#include <sys/types.h>
typedef struct {
    pid_t pid;
    int fd;
    size_t used;
    char buf[2048];
} Child;
#define NO_CHILD {.fd=-1}
int launch(Child *child, char *const argv[], int capture);
void finish(Child *child);
int reap(Child *child);
int read_lines(Child *child, void (*accept)(const char *));
