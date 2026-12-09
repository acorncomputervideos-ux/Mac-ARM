/*
 * Fixed-point utilities and bit operations of the Toolbox Utilities
 * (12, for wider application compatibility). Original code; the
 * kernel has no floating point, so the trigonometry is CORDIC on 64-bit
 * integers, with a table of arctangents computed for this file.
 *
 *   Fixed  16.16 in a long        Fract  2.30 in a long
 */
#include "toolbox/utils.h"

#define FRACT_ONE (1LL << 30)
#define PI_F      0xC90FDAA2LL              /* pi in 2.30 (needs 64 bits) */

static const int32_t atan_tab[30] = {
    0x3243f6a9, 0x1dac6705, 0x0fadbafd, 0x07f56ea7, 0x03feab77, 0x01ffd55c, 0x00fffaab, 0x007fff55,
    0x003fffeb, 0x001ffffd, 0x00100000, 0x00080000, 0x00040000, 0x00020000, 0x00010000, 0x00008000,
    0x00004000, 0x00002000, 0x00001000, 0x00000800, 0x00000400, 0x00000200, 0x00000100, 0x00000080,
    0x00000040, 0x00000020, 0x00000010, 0x00000008, 0x00000004, 0x00000002,
};
#define CORDIC_K 0x26dd3b6aLL               /* 1 / the CORDIC gain, in 2.30 */

static int32_t sat(int64_t v)
{
    return v > 0x7fffffffLL ? 0x7fffffff : v < -0x80000000LL ? (int32_t)0x80000000 : (int32_t)v;
}

/* cos and sin of an angle in 2.30 radians, any size, in 2.30. */
static void cordic_rotate(int64_t a, int64_t *c, int64_t *s)
{
    int64_t two_pi = 2 * PI_F;
    a %= two_pi;
    if (a > PI_F) a -= two_pi;
    if (a < -PI_F) a += two_pi;
    int flip = 0;                           /* beyond +-pi/2: rotate by pi */
    if (a > PI_F / 2) { a -= PI_F; flip = 1; }
    else if (a < -PI_F / 2) { a += PI_F; flip = 1; }
    int64_t x = CORDIC_K, y = 0;
    for (int i = 0; i < 30; i++) {
        int64_t nx, ny;
        if (a >= 0) { nx = x - (y >> i); ny = y + (x >> i); a -= atan_tab[i]; }
        else        { nx = x + (y >> i); ny = y - (x >> i); a += atan_tab[i]; }
        x = nx; y = ny;
    }
    *c = flip ? -x : x;
    *s = flip ? -y : y;
}

/* atan2(y, x) in 2.30 radians, in (-pi, pi]. */
static int64_t cordic_atan2(int64_t y, int64_t x)
{
    if (!x && !y)
        return 0;
    while (x > (1LL << 40) || x < -(1LL << 40) || y > (1LL << 40) || y < -(1LL << 40)) {
        x /= 2;
        y /= 2;
    }
    x <<= 16;
    y <<= 16;
    int64_t base = 0;
    if (x < 0) {                            /* into the right half-plane */
        base = y >= 0 ? PI_F : -PI_F;
        x = -x;
        y = -y;
    }
    int64_t a = 0;
    for (int i = 0; i < 30; i++) {
        int64_t nx, ny;
        if (y > 0) { nx = x + (y >> i); ny = y - (x >> i); a += atan_tab[i]; }
        else       { nx = x - (y >> i); ny = y + (x >> i); a -= atan_tab[i]; }
        x = nx; y = ny;
    }
    a += base;
    if (a > PI_F) a -= 2 * PI_F;
    return a;
}

int32_t FracSin(int32_t x) { int64_t c, s; cordic_rotate((int64_t)x << 14, &c, &s); return sat(s); }
int32_t FracCos(int32_t x) { int64_t c, s; cordic_rotate((int64_t)x << 14, &c, &s); return sat(c); }
int32_t FixATan2(int32_t x, int32_t y) { return (int32_t)(cordic_atan2(y, x) >> 14); }

int32_t FracSqrt(int32_t x)
{
    uint64_t v = (uint64_t)(uint32_t)x << 30, r = 0, bit = 1ULL << 62;
    while (bit > v)
        bit >>= 2;
    while (bit) {
        if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; }
        else r >>= 1;
        bit >>= 2;
    }
    return (int32_t)(uint32_t)r;            /* the argument is unsigned (0 to 4) */
}

int32_t FixDiv(int32_t x, int32_t y)
{
    if (!y)
        return x < 0 ? (int32_t)0x80000000 : 0x7fffffff;
    return sat(((int64_t)x << 16) / y);
}

int32_t FracMul(int32_t x, int32_t y) { return sat(((int64_t)x * y + (1LL << 29)) >> 30); }

int32_t FracDiv(int32_t x, int32_t y)
{
    if (!y)
        return x < 0 ? (int32_t)0x80000000 : 0x7fffffff;
    return sat(((int64_t)x << 30) / y);
}

int32_t Long2Fix(int32_t x) { return sat((int64_t)x * 65536); }
int32_t Fix2Long(int32_t x) { return (int32_t)(((int64_t)x + 0x8000) >> 16); }
int32_t Fix2Frac(int32_t x) { return sat((int64_t)x * 16384); }
int32_t Frac2Fix(int32_t x) { return (int32_t)(((int64_t)x + 0x2000) >> 14); }

/* Bits are numbered from the high bit of the first byte. */
bool BitTst(const uint8_t *p, int32_t n) { return (p[n >> 3] & (0x80 >> (n & 7))) != 0; }
void BitSet(uint8_t *p, int32_t n) { p[n >> 3] |= (uint8_t)(0x80 >> (n & 7)); }
void BitClr(uint8_t *p, int32_t n) { p[n >> 3] &= (uint8_t)~(0x80 >> (n & 7)); }
int32_t BitAnd(int32_t a, int32_t b) { return a & b; }
int32_t BitOr(int32_t a, int32_t b) { return a | b; }
int32_t BitXor(int32_t a, int32_t b) { return a ^ b; }
int32_t BitNot(int32_t a) { return ~a; }

int32_t BitShift(int32_t a, int16_t n)
{
    uint32_t u = (uint32_t)a;
    int c = n & 31;                         /* left for n > 0, right (logical) for n < 0 */
    if (n < 0)
        c = (-n) & 31;
    return (int32_t)(n >= 0 ? u << c : u >> c);
}

void LongMul(int32_t a, int32_t b, int32_t *hi, uint32_t *lo)
{
    int64_t p = (int64_t)a * b;
    *hi = (int32_t)(p >> 32);
    *lo = (uint32_t)p;
}

/* QuickDraw's angles: degrees clockwise from 12 o'clock, scaled to the
 * rectangle so that its corners are at 45, 135, 225 and 315. */
int16_t PtToAngleOf(int16_t top, int16_t left, int16_t bottom, int16_t right, int16_t v, int16_t h)
{
    int64_t w = right - left, ht = bottom - top;
    if (w <= 0) w = 1;
    if (ht <= 0) ht = 1;
    int64_t dx = (int64_t)(2 * h - left - right) * ht;     /* right of the centre */
    int64_t dy = (int64_t)(top + bottom - 2 * v) * w;      /* above it */
    int64_t a = cordic_atan2(dx, dy);                      /* from 12 o'clock, clockwise */
    int32_t deg = (int32_t)((a * 180 + (a >= 0 ? PI_F / 2 : -PI_F / 2)) / PI_F);
    return (int16_t)((deg % 360 + 360) % 360);
}
