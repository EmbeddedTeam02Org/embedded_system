#include "../detection.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    Detection d;
    assert(detection_init(&d, (DetectionConfig) {
        10000, 5000, 500, 30, 60, .35
    }));
    Frame f;
    long arrival;
    while (scanf("%ld %ld %ld %ld %d %lf %lf", &f.seq, &f.stamp, &f.done, &arrival, &f.face, &f.left, &f.right) == 7) {
        bool accepted = detection_update(&d, f, arrival);
        printf("%d %d %d %d\n", accepted, d.level, d.valid_ms, d.closed_ms);
    }
    detection_reset(&d);
    assert(d.seq == 0 && d.count == 0 && d.valid_ms == 0 && d.closed_ms == 0 && d.previous == -1);
    detection_destroy(&d);
    return 0;
}
