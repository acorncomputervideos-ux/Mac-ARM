#pragma once
/*
 * Sines, angles and roots in whole numbers (first in Paper Wings, 0.92;
 * original). Angles are 65536 to the turn, sines 16384 to the one.
 */
/* ---- numbers ---- */
static uint32_t fl_seed = 1;
static int fl_rand(int n)
{
    fl_seed = fl_seed * 1664525u + 1013904223u;
    return (int)(((uint64_t)(fl_seed >> 4) * (uint32_t)n) >> 28);
}
static int fsin(int a)
{
    a &= 65535;
    int neg = a & 32768, t = a & 32767;
    if (t > 16384)
        t = 32768 - t;
    int64_t z = t * 2, q = z * z >> 15;                                 /* 0 to 32768 */
    int64_t s = z * (51466 - (q * (21077 - (q * 2383 >> 15)) >> 15)) >> 16;
    int r = (int)MIN(s, 16384);
    return neg ? -r : r;
}
static int fcos(int a) { return fsin(a + 16384); }
static int fatan(int64_t y, int64_t x)          /* the angle of (x, y), from x towards y */
{
    int64_t ax = ABS(x), ay = ABS(y), hi = MAX(ax, ay), lo = MIN(ax, ay);
    if (!hi)
        return 0;
    int64_t r = (lo << 15) / hi;
    int a = (int)(r * (8192 + (2847 * (32768 - r) >> 15)) >> 15);
    if (ay > ax)
        a = 16384 - a;
    if (x < 0)
        a = 32768 - a;
    return (y < 0 ? -a : a) & 65535;
}
static int fsqrt(int64_t v)
{
    if (v <= 0)
        return 0;
    int64_t r = (int64_t)1 << ((64 - __builtin_clzll((unsigned long long)v) + 1) / 2);
    for (;;) {
        int64_t n = (r + v / r) >> 1;
        if (n >= r)
            return (int)r;
        r = n;
    }
}
static int turn_to(int from, int to) { return (int16_t)(uint16_t)(to - from); }      /* the short way round */
static uint32_t hash2(int x, int y, int s)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)s * 1442695041u;
    h = (h ^ h >> 13) * 1274126177u;
    return h ^ h >> 16;
}
