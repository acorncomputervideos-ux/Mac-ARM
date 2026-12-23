#pragma once
/*
 * How far the pointer goes for a movement of the mouse (0.996): slow ones
 * one to one, quick ones up to three times as far. By the hand's speed
 * (counts a millisecond), not by the size of one report, so it is the same
 * however often the mouse is read; the speed is smoothed, and what is less
 * than a pixel is kept for the next time.
 */
#include <stdbool.h>
#include <stdint.h>

struct accel {
    uint64_t at;                /* the last report, microseconds */
    int v;                      /* the speed, 1/256 count a millisecond */
    int rx, ry;                 /* 1/256 pixels left over */
};

#define ACCEL_SLOW 77           /* 0.3 counts/ms: up to here 1:1 */
#define ACCEL_FAST 358          /* 1.4 counts/ms: from here 3:1 */

static inline void accel_move(struct accel *a, uint64_t now_us, int dx, int dy, int *px, int *py)
{
    uint64_t dt = now_us - a->at;
    bool fresh = dt > 60000;                    /* it was at rest */
    a->at = now_us;
    dt = fresh ? 10000 : dt < 1000 ? 1000 : dt;
    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    int d = ax > ay ? ax + ay * 3 / 8 : ay + ax * 3 / 8;        /* about the distance */
    int v = (int)((uint64_t)d * 256000 / dt);
    a->v = fresh ? v : (a->v * 3 + v) / 4;
    int over = a->v <= ACCEL_SLOW ? 0 : a->v >= ACCEL_FAST ? ACCEL_FAST - ACCEL_SLOW : a->v - ACCEL_SLOW;
    int gain = 256 + over * 512 / (ACCEL_FAST - ACCEL_SLOW);
    int tx = dx * gain + a->rx, ty = dy * gain + a->ry;
    *px = tx / 256;
    *py = ty / 256;
    a->rx = tx - *px * 256;
    a->ry = ty - *py * 256;
}
