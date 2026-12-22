#pragma once
/* Whole-number mathematics for games' physics (0.82; original code):
 * nothing of the Toolbox's, so that host tests can use it. */
#include <stdbool.h>
#include <stdint.h>

/* The whole part of the square root of v, which is under 2^48. */
static int32_t ph_root(int64_t v)
{
    int64_t r = 0;
    for (int64_t b = 1ll << 46; b; b >>= 2) {           /* two bits at a time from the top */
        if (v >= r + b) {
            v -= r + b;
            r = (r >> 1) + b;
        } else {
            r >>= 1;
        }
    }
    return (int32_t)r;
}
/* 65536 a turn; 1 is 16384. A polynomial, within 0.1%. */
static int32_t ph_sin(int32_t a)
{
    a &= 65535;
    bool neg = a >= 32768;
    a &= 32767;
    if (a > 16384)
        a = 32768 - a;
    int64_t x = a, x2 = x * x >> 14;                    /* x: 0..1 of a quarter, 14 bits */
    int64_t s = x * (25736 - (x2 * (10583 - (x2 * 1231 >> 14)) >> 14)) >> 14;
    return (int32_t)(neg ? -s : s);
}
static inline int32_t ph_cos(int32_t a) { return ph_sin(a + 16384); }
