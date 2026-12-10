#include "detection.h"
#include <math.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>

static bool read_integer(const char *name, int *out)
{
    const char *text = getenv(name);
    if (!text || !*text) {
        return false;
    }
    char *end;
    errno = 0;
    long value = strtol(text, &end, 10);
    if (errno || *end || value < 0 || value > INT_MAX) {
        return false;
    }
    *out = (int)value;
    return true;
}

bool detection_config_from_env(DetectionConfig *c)
{
    const char *blink = getenv("BLINK");
    if (!blink || !*blink) {
        return false;
    }
    char *end;
    errno = 0;
    c->blink = strtod(blink, &end);
    return !errno && !*end && read_integer("WINDOW_MS", &c->window_ms) &&
           read_integer("MIN_VALID_MS", &c->min_valid_ms) && read_integer("FRESH_MS", &c->max_gap_ms) &&
           read_integer("WARN_PERCENT", &c->warn_percent) && read_integer("DANGER_PERCENT", &c->danger_percent);
}

bool detection_init(Detection *d, DetectionConfig c)
{
    if (c.window_ms < 1 || c.min_valid_ms < 1 || c.min_valid_ms > c.window_ms ||
            c.max_gap_ms < 1 || !isfinite(c.blink) || c.blink < 0 || c.blink > 1 ||
            c.warn_percent < 0 || c.danger_percent > 100 || c.warn_percent >= c.danger_percent) {
        return false;
    }
    // Integer timestamps increase by at least 1 ms per accepted interval.
    *d = (Detection) {
        .config = c, .capacity = (size_t)c.window_ms + 1
    };
    d->intervals = calloc(d->capacity, sizeof * d->intervals);
    detection_reset(d);
    return d->intervals != NULL;
}

void detection_reset(Detection *d)
{
    d->head = d->count = 0;
    d->seq = d->stamp = 0;
    d->previous = -1;
    d->level = -2;
    d->closed_ms = d->valid_ms = 0;
}

void detection_destroy(Detection *d)
{
    free(d->intervals);
    d->intervals = NULL;
}

static void trim(Detection *d, long start)
{
    while (d->count) {
        EyeInterval *i = &d->intervals[d->head];
        if (i->start >= start) {
            break;
        }
        long cutoff = start < i->end ? start : i->end;
        int expired = (int)(cutoff - i->start);
        d->valid_ms -= expired;
        if (i->closed) {
            d->closed_ms -= expired;
        }
        i->start = cutoff;
        if (cutoff < i->end) {
            break;
        }
        d->head = (d->head + 1) % d->capacity;
        d->count--;
    }
}

bool detection_update(Detection *d, Frame f, long received)
{
    DetectionConfig c = d->config;
    if (f.seq <= d->seq || f.stamp <= d->stamp || f.done < f.stamp ||
            received < f.done || received - f.stamp > c.max_gap_ms ||
            (f.face != 0 && f.face != 1) || !isfinite(f.left) || !isfinite(f.right) ||
            f.left < 0 || f.left > 1 || f.right < 0 || f.right > 1) {
        return false;
    }
    long cutoff = f.stamp - c.window_ms;
    trim(d, cutoff);
    if (f.face && d->previous >= 0 && f.stamp - d->stamp <= c.max_gap_ms) {
        long start = d->stamp > cutoff ? d->stamp : cutoff;
        int dt = (int)(f.stamp - start);
        size_t tail = (d->head + d->count) % d->capacity;
        d->intervals[tail] = (EyeInterval) {
            start, f.stamp, d->previous
        };
        d->count++;
        d->valid_ms += dt;
        if (d->previous) {
            d->closed_ms += dt;
        }
    }
    d->seq = f.seq;
    d->stamp = f.stamp;
    d->previous = f.face ? (f.left >= c.blink && f.right >= c.blink) : -1;
    long long shut = 100LL * d->closed_ms;
    if (!f.face) {
        d->level = -2;
    } else if (d->valid_ms < c.min_valid_ms) {
        d->level = -1;
    } else if (shut >= (long long)d->valid_ms * c.danger_percent) {
        d->level = 2;
    } else if (shut >= (long long)d->valid_ms * c.warn_percent) {
        d->level = 1;
    } else {
        d->level = 0;
    }
    return true;
}
