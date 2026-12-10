// Each attempt has its own process group, anonymous WAV and stdout pipe.
// arecord and whisper inherit the group so controller deadlines cover descendants.
#define _GNU_SOURCE
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

enum { RATE = 16000, SAMPLES = RATE * 3, BLOCK = 320 };

static FILE *start_reader(char *const args[], pid_t *child)
{
    int fds[2];
    if (pipe2(fds, O_CLOEXEC) < 0) {
        return NULL;
    }
    *child = fork();
    if (*child == 0) {
        if (dup2(fds[1], STDOUT_FILENO) < 0) {
            _exit(126);
        }
        close(fds[0]);
        close(fds[1]);
        execvp(args[0], args);
        perror(args[0]);
        _exit(127);
    }
    close(fds[1]);
    if (*child < 0) {
        close(fds[0]);
        return NULL;
    }
    return fdopen(fds[0], "rb");
}

static int completed(FILE *stream, pid_t child)
{
    fclose(stream);
    int status;
    while (waitpid(child, &status, 0) < 0)
        if (errno != EINTR) {
            return 0;
        }
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static int capture(int16_t *samples)
{
    char *args[] = {"arecord", "-q", "-D", getenv("MIC"), "-t", "raw", "-f", "S16_LE", "-r", "16000",
                    "-c", "1", "--period-time=20000", "--buffer-time=80000", "-d", "3", NULL
                   };
    pid_t pid;
    FILE *stream = start_reader(args, &pid);
    if (!stream) {
        return 0;
    }
    size_t n = fread(samples, sizeof * samples, BLOCK, stream);
    if (n == BLOCK) {
        puts("recording"); // The first 20 ms of real input is already retained.
        n += fread(samples + n, sizeof * samples, SAMPLES - n, stream);
    }
    return completed(stream, pid) && n == SAMPLES;
}

static int has_speech(const int16_t *samples)
{
    double mean = 0;
    for (int i = 0; i < SAMPLES; i++) {
        mean += samples[i];
    }
    mean /= SAMPLES;
    int active = 0;
    for (int start = 0; start < SAMPLES; start += BLOCK) {
        double energy = 0;
        for (int i = start; i < start + BLOCK; i++) {
            double x = samples[i] - mean;
            energy += x * x;
        }
        if (energy > BLOCK * 140.*140.) {
            active++;
        }
    }
    return active >= 5;
}

static void little(unsigned char *dst, uint32_t x, int bytes)
{
    for (int i = 0; i < bytes; i++) {
        dst[i] = (unsigned char)(x >> (8 * i));
    }
}

static int transcribe(FILE *wav, const int16_t *samples)
{
    unsigned char header[44] = "RIFF";
    memcpy(header + 8, "WAVEfmt ", 8);
    memcpy(header + 36, "data", 4);
    little(header + 4, 36 + SAMPLES * 2, 4);
    little(header + 16, 16, 4);
    little(header + 20, 1, 2);
    little(header + 22, 1, 2);
    little(header + 24, RATE, 4);
    little(header + 28, RATE * 2, 4);
    little(header + 32, 2, 2);
    little(header + 34, 16, 2);
    little(header + 40, SAMPLES * 2, 4);
    if (fwrite(header, 1, sizeof header, wav) != sizeof header ||
            fwrite(samples, sizeof * samples, SAMPLES, wav) != SAMPLES || fflush(wav) != 0) {
        return 1;
    }
    rewind(wav);
    char path[64];
    snprintf(path, sizeof path, "/proc/self/fd/%d", fileno(wav));
    if (fcntl(fileno(wav), F_SETFD, 0) < 0) {
        return 1;
    }
    char *args[] = {getenv("WHISPER_CLI"), "-m", getenv("WHISPER_MODEL_PATH"), "-f", path, "-l", "en", "-nt", "-np", NULL};
    pid_t pid;
    FILE *stream = start_reader(args, &pid);
    if (!stream) {
        return 1;
    }
    char result[256];
    size_t n = fread(result, 1, sizeof(result) - 1, stream);
    int overflow = fgetc(stream) != EOF;
    if (!completed(stream, pid) || overflow) {
        return 1;
    }
    while (n && (isspace((unsigned char)result[n - 1]) || ispunct((unsigned char)result[n - 1]))) {
        n--;
    }
    size_t first = 0;
    while (first < n && (isspace((unsigned char)result[first]) || ispunct((unsigned char)result[first]))) {
        first++;
    }
    result[n] = 0;
    for (size_t i = first; i < n; i++) {
        if (!isalpha((unsigned char)result[i])) {
            puts("result unknown");
            return 0;
        }
        result[i] = (char)tolower((unsigned char)result[i]);
    }
    printf("result %s\n", first < n ? result + first : "unknown");
    return 0;
}

int main(void)
{
    if (!getenv("MIC") || !getenv("WHISPER_CLI") || !getenv("WHISPER_MODEL_PATH")) {
        return 2;
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    static int16_t samples[SAMPLES];
    if (!capture(samples)) {
        fprintf(stderr, "Microphone capture failed\n");
        return 1;
    }
    puts("recorded");
    if (!has_speech(samples)) {
        puts("result silence");
        return 0;
    }
    FILE *wav = tmpfile();
    if (!wav) {
        return 1;
    }
    int status = transcribe(wav, samples);
    fclose(wav);
    return status;
}
