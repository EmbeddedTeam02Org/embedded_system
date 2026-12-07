#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "process.h"
extern char **environ;
int launch(Child *child, char *const argv[], int capture)
{
    if (child->pid) {
        errno = EBUSY;
        return -1;
    }
    int pipefd[2] = {-1, -1};
    if (capture && pipe2(pipefd, O_CLOEXEC) < 0) {
        return -1;
    }
    posix_spawn_file_actions_t files;
    posix_spawn_file_actions_init(&files);
    if (capture) {
        posix_spawn_file_actions_adddup2(&files, pipefd[1], STDOUT_FILENO);
    }
    posix_spawnattr_t attr;
    posix_spawnattr_init(&attr);
    posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETPGROUP);
    posix_spawnattr_setpgroup(&attr, 0);
    pid_t pid;
    int err = posix_spawnp(&pid, argv[0], &files, &attr, argv, environ);
    posix_spawnattr_destroy(&attr);
    posix_spawn_file_actions_destroy(&files);
    if (capture) {
        close(pipefd[1]);
    }
    if (err) {
        if (capture) {
            close(pipefd[0]);
        }
        errno = err;
        perror(argv[0]);
        return -1;
    }
    if (capture) {
        fcntl(pipefd[0], F_SETFL, O_NONBLOCK);
    }
    *child = (Child) {
        .pid = pid, .fd = pipefd[0]
    };
    return 0;
}
static void clear(Child *c)
{
    if (c->fd >= 0) {
        close(c->fd);
    }
    *c = (Child)NO_CHILD;
}
int reap(Child *c)
{
    if (!c->pid) {
        return 0;
    }
    int st = 0;
    if (waitpid(c->pid, &st, WNOHANG) != c->pid) {
        return 0;
    }
    kill(-c->pid, SIGKILL);
    clear(c);
    return WIFEXITED(st) && WEXITSTATUS(st) == 0 ? 1 : -1;
}
void finish(Child *c)
{
    if (!c->pid) {
        return;
    }
    kill(-c->pid, SIGTERM);
    for (int n = 0; n < 20; n++) {
        if (reap(c)) {
            return;
        }
        usleep(5000);
    }
    kill(-c->pid, SIGKILL);
    while (waitpid(c->pid, NULL, 0) < 0 && errno == EINTR) {}
    clear(c);
}
int read_lines(Child *c, void (*accept)(const char *))
{
    if (c->fd < 0) {
        return 0;
    }
    for (;;) {
        ssize_t n = read(c->fd, c->buf + c->used, sizeof(c->buf) - 1 - c->used);
        if (n < 0 && errno == EINTR) {
            continue;
        }
        if (n < 0 && errno == EAGAIN) {
            return 0;
        }
        if (n <= 0) {
            return n < 0 ? -1 : 1;
        }
        c->used += n;
        c->buf[c->used] = 0;
        char *start = c->buf, *end;
        while ((end = strchr(start, '\n'))) {
            *end = 0;
            accept(start);
            start = end + 1;
        }
        size_t rest = c->used - (size_t)(start - c->buf);
        memmove(c->buf, start, rest);
        c->used = rest;
        if (rest == sizeof(c->buf) - 1) {
            return -1;
        }
    }
}
