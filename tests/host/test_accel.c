/* The pointer's speed-up (src/include/accel.h): a steady hand makes a
 * steady pointer, however the mouse is read. */
#include <stdio.h>
#include <stdlib.h>
#include "accel.h"
static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)

/* milli-counts a millisecond for 400 ms, read every `every` us with up to `jit` us of delay; the pixels gone */
static int hand(int speed, int every, int jit, int *lo, int *hi)
{
    struct accel a = { 0 };
    int sum = 0;
    int64_t said = 0;
    *lo = 1 << 30; *hi = 0;
    uint64_t t0 = 1000000, last = t0;
    for (uint64_t t = t0 + (uint64_t)every; t <= t0 + 400000; t += (uint64_t)every) {
        uint64_t seen = t + (jit ? (uint64_t)(rand() % jit) : 0);
        int64_t total = (int64_t)(t - t0) * speed / 1000000;
        int d = (int)(total - said), x, y;
        said = total;
        if (!d)
            continue;
        accel_move(&a, seen, d, 0, &x, &y);
        CHECK(y == 0 && x >= d && x <= 3 * d + 1, "%d counts went %d,%d", d, x, y);
        sum += x;
        if (t > t0 + 100000) {                  /* once it is under way: pixels a second */
            int pps = (int)((int64_t)x * 1000000 / (int64_t)(t - last));
            *lo = pps < *lo ? pps : *lo;
            *hi = pps > *hi ? pps : *hi;
        }
        last = t;
    }
    return sum;
}

int main(void)
{
    int lo, hi;
    CHECK(hand(200, 8000, 0, &lo, &hi) == 80, "slow: one to one");
    for (int s = 500; s <= 4000; s += 250) {    /* how often it is read makes little difference */
        int a = hand(s, 8000, 0, &lo, &hi), b = hand(s, 4000, 0, &lo, &hi), c = hand(s, 16000, 0, &lo, &hi);
        CHECK(abs(a - b) * 10 < a && abs(a - c) * 10 < a, "speed %d: %d, %d, %d pixels", s, a, b, c);
    }
    int before = 0;
    for (int s = 100; s <= 4000; s += 100) {    /* faster goes further: no steps back, no leaps */
        int a = hand(s, 8000, 0, &lo, &hi);
        CHECK(a >= before && (s < 500 || a < before * 3 / 2), "speed %d: %d after %d", s, a, before);
        before = a;
    }
    for (int s = 1000; s <= 4000; s += 500) {   /* a late reading is hardly seen */
        hand(s, 8000, 2000, &lo, &hi);
        CHECK(hi * 2 < lo * 3, "speed %d: from %d to %d pixels a second", s, lo, hi);
    }
    struct accel a = { 0 };                     /* there and back */
    int x, y, sx = 0, sy = 0;
    for (int i = 0; i < 200; i++) {
        accel_move(&a, 1000000 + (uint64_t)i * 8000, i < 100 ? 9 : -9, i < 100 ? -4 : 4, &x, &y);
        sx += x; sy += y;
    }
    CHECK(abs(sx) <= 24 && abs(sy) <= 12, "there and back ends at %d,%d", sx, sy);
    printf("accel: %s\n", bad ? "FAILED" : "ok");
    return bad != 0;
}
