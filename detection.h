#pragma once
#include <stdbool.h>
#include <stddef.h>

typedef struct {
    int window_ms, min_valid_ms, max_gap_ms, warn_percent, danger_percent;
    double blink;
} DetectionConfig;

typedef struct {
    long seq, stamp, done;
    int face;
    double left, right;
} Frame;

typedef struct {
    long start, end;
    bool closed;
} EyeInterval;

typedef struct {
    DetectionConfig config;
    EyeInterval *intervals;
    size_t head, count, capacity;
    long seq, stamp;
    int previous, level, valid_ms, closed_ms;
} Detection;

bool detection_config_from_env(DetectionConfig *c);
bool detection_init(Detection *d, DetectionConfig config);
void detection_reset(Detection *d);
void detection_destroy(Detection *d);
bool detection_update(Detection *d, Frame frame, long received);
