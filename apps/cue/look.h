#pragma once
/*
 * What a ball looks like (original): a sphere shaded dot by dot, with the
 * cloth's colour from below, the lamps over the table mirrored in it, and
 * its number or stripe where it has rolled to.
 */
#include "apps/cue/rules.h"

struct axes { int32_t r[3], u[3], f[3]; };      /* right, up and into the picture, of 4096 */
static const struct axes from_above = { { 4096, 0, 0 }, { 0, 4096, 0 }, { 0, 0, -4096 } };

static const uint32_t snooker_ink[7] = { 0xc4141c, 0, 0, 0, 0, 0, 0 }, colour_ink[6] = { 0xf2c61c, 0x0f7a44, 0x7c4420, 0x1c50c0, 0xf28aa4, 0x16161a };
static const uint32_t pool_ink[9] = { 0xf4eed8, 0xf0bc1c, 0x1c44b4, 0xd4241c, 0x5c2a86, 0xee6a1c, 0x107048, 0x86201c, 0x18181c };
static uint32_t ball_ink(int i)
{
    if (!i)
        return 0xf6f0de;
    if (snooker())
        return i < YELLOW ? snooker_ink[0] : colour_ink[i - YELLOW];
    return pool_ink[i > 8 ? i - 8 : i];
}

/* ---- which way up each is ---- */
static int32_t lie[BALLS][3][3];        /* a ball's own three axes in the world, of 1 << 24 */
static void lie_square(int i)
{
    for (int k = 0; k < 2; k++) {       /* make them long enough, and at right angles again */
        int32_t *a = lie[i][k];
        if (k) {
            const int32_t *b = lie[i][0];
            int64_t d = ((int64_t)a[0] * b[0] + (int64_t)a[1] * b[1] + (int64_t)a[2] * b[2]) >> 24;
            for (int c = 0; c < 3; c++)
                a[c] -= (int32_t)(b[c] * d >> 24);
        }
        int64_t n = q_root((uint64_t)((int64_t)a[0] * a[0] + (int64_t)a[1] * a[1] + (int64_t)a[2] * a[2]));
        for (int c = 0; c < 3; c++)
            a[c] = (int32_t)(((int64_t)a[c] * (1 << 24)) / MAX(n, 1));
    }
    const int32_t *a = lie[i][0], *b = lie[i][1];
    for (int c = 0; c < 3; c++)
        lie[i][2][c] = (int32_t)(((int64_t)a[(c + 1) % 3] * b[(c + 2) % 3] - (int64_t)a[(c + 2) % 3] * b[(c + 1) % 3]) >> 24);
}
static void lie_anyhow(void)
{
    for (int i = 0; i < BALLS; i++) {
        for (int k = 0; k < 2; k++)
            for (int c = 0; c < 3; c++)
                lie[i][k][c] = (q_rand(4001) - 2000) * 4096;
        lie[i][0][i % 3] += 1 << 23;
        lie[i][1][(i + 1) % 3] += 1 << 23;
        lie_square(i);
    }
}
static void lie_roll(const struct rack *k)      /* one step's turning */
{
    for (int i = 0; i < k->n; i++) {
        const struct ball *b = &k->b[i];
        if (!b->on || !(b->sx || b->sy || b->sz))
            continue;
        int64_t w[3] = { -((int64_t)b->sy * (1 << 24)) / tb.r, ((int64_t)b->sx * (1 << 24)) / tb.r, ((int64_t)b->sz * (1 << 24)) / tb.r };
        for (int n = 0; n < 2; n++) {
            int32_t *a = lie[i][n];
            int64_t d[3], e[3];
            for (int c = 0; c < 3; c++)
                d[c] = (w[(c + 1) % 3] * a[(c + 2) % 3] - w[(c + 2) % 3] * a[(c + 1) % 3]) >> 24;
            for (int c = 0; c < 3; c++)
                e[c] = (w[(c + 1) % 3] * d[(c + 2) % 3] - w[(c + 2) % 3] * d[(c + 1) % 3]) >> 25;
            for (int c = 0; c < 3; c++)
                a[c] += (int32_t)(d[c] + e[c]);
        }
        lie_square(i);
    }
}

/* ---- drawing one ---- */
static const uint8_t digit[10][7] = { { 14, 17, 17, 17, 17, 17, 14 }, { 4, 12, 4, 4, 4, 4, 14 }, { 14, 17, 1, 6, 8, 16, 31 }, { 14, 17, 1, 6, 1, 17, 14 }, { 2, 6, 10, 18, 31, 2, 2 },
    { 31, 16, 30, 1, 1, 17, 14 }, { 6, 8, 16, 30, 17, 17, 14 }, { 31, 1, 2, 4, 4, 8, 8 }, { 14, 17, 17, 14, 17, 17, 14 }, { 14, 17, 17, 15, 1, 2, 12 } };
static bool inked(int n, int x, int y)          /* is the number n there? x, y: of 4096 from its middle, y up */
{
    int wide = n > 9 ? 11 : 5, c = (x + wide * 120) / 240, r = (7 * 150 - y) / 300;
    if (x < -wide * 120 || c >= wide || y > 7 * 150 || r > 6 || r < 0 || c == 5)
        return false;
    int d = n > 9 ? (c < 5 ? n / 10 : n % 10) : n;
    return digit[d][r] >> (4 - c % 6) & 1;
}
static uint32_t shade_of(uint32_t c, int l, int glint, uint32_t cloth, int up)         /* l: of 256; up: how much light comes off the cloth */
{
    int r = (int)(c >> 16) * l >> 8, g_ = (int)(c >> 8 & 255) * l >> 8, b = (int)(c & 255) * l >> 8;
    r += (int)(cloth >> 16) * up >> 8, g_ += (int)(cloth >> 8 & 255) * up >> 8, b += (int)(cloth & 255) * up >> 8;
    r += (255 - MIN(r, 255)) * glint >> 8, g_ += (255 - MIN(g_, 255)) * glint >> 8, b += (255 - MIN(b, 255)) * glint >> 8;
    return (uint32_t)MIN(r, 255) << 16 | (uint32_t)MIN(g_, 255) << 8 | (uint32_t)MIN(b, 255);
}
enum { LAMPS = 3, LAMP_UP = 950 };      /* mm over the cloth */
static int lamp_x(int n) { return (int)(tb.w / MM) * (2 * n + 1) / 6; }

static bool facing;                     /* draw them all with the number to the front */
/* The colour at (p0, p1, p2) of the ball itself. big: a larger number, on a small ball. */
static uint32_t skin(int who, uint32_t ink, int p0, int p1, int p2, bool big)
{
    if (!who)
        return q_abs(p0) > 4010 || q_abs(p1) > 4010 || q_abs(p2) > 4010 ? 0xc83030 : ink;
    if (q_abs(p2) > (facing ? 3380 : big ? 3010 : 3560)) {
        int x = p2 > 0 ? p0 : -p0;
        return big ? inked(who, x * (who > 9 ? 9 : 7) / 14, p1 * 8 / 14) ? 0x101014 : 0xfcf8ec : inked(who, x * 5 / 6, p1 * 5 / 6) ? 0x202024 : 0xf8f4e6;
    }
    return who > 8 && q_abs(p1) > (facing ? 2100 : big ? 2700 : 2350) ? 0xf6f0de : ink;
}

/* At (cx, cy), r across from its middle, all in sixteenths of a dot; seen along v->f. fade: of 256. */
static void ball_draw(int cx, int cy, int r, int who, const struct axes *v, uint32_t cloth, int fade)
{
    static uint16_t half[4097];         /* the height of a sphere */
    if (!half[0])
        for (int i = 0; i <= 4096; i++)
            half[i] = (uint16_t)q_root((uint64_t)(4096 - i) * 4096);
    if (r < 16)
        return;
    int x0 = MAX((cx - r) / 16 - 1, 0), x1 = MIN((cx + r) / 16 + 1, cv->w - 1), y0 = MAX((cy - r) / 16 - 1, 0), y1 = MIN((cy + r) / 16 + 1, cv->h - 1);
    int64_t out = (int64_t)(r + 8) * (r + 8);
    int32_t inv = (4096 << 12) / r;
    uint32_t ink = ball_ink(who);
    bool pool = !snooker();
    const struct ball *b = &g.k.b[who];
    int bx = b->x / MM, by = b->y / MM, mid = tb.h / MM / 2;
    int32_t m[3][3];
    for (int a = 0; a < 3; a++)
        for (int c = 0; c < 3; c++)
            m[a][c] = facing ? (a == c) * 4096 : lie[who][a][c] >> 12;
    for (int y = y0; y <= y1; y++) {
        int64_t dy = y * 16 + 8 - cy;
        uint32_t *px = &cv_px[y * cv->w];
        for (int x = x0; x <= x1; x++) {
            int64_t dx = x * 16 + 8 - cx, rr = dx * dx + dy * dy;
            if (rr >= out)
                continue;
            int cover = (int)MIN((out - rr) * 8 / r, 256);
            int nx = (int)(dx * inv >> 12), ny = (int)(-dy * inv >> 12), t = (nx * nx + ny * ny) >> 12, nz = half[MIN(t, 4096)];
            int w[3];
            for (int c = 0; c < 3; c++)
                w[c] = (nx * v->r[c] + ny * v->u[c] - nz * v->f[c]) >> 12;
            uint32_t c = ink;
            if (pool) {
                int p[3];
                for (int a = 0; a < 3; a++)
                    p[a] = (w[0] * m[a][0] + w[1] * m[a][1] + w[2] * m[a][2]) >> 12;
                if (r > 26 * 16) {
                    c = skin(who, ink, p[0], p[1], p[2], false);
                } else {                /* small: the mean of nine looks at it */
                    int step = 4096 * 16 / 3 / r, cr = 0, cg = 0, cb = 0;
                    for (int j = -1; j <= 1; j++)
                        for (int i = -1; i <= 1; i++) {
                            int q[3];
                            for (int a = 0; a < 3; a++)
                                q[a] = p[a] + ((i * (v->r[0] * m[a][0] + v->r[1] * m[a][1] + v->r[2] * m[a][2]) + j * (v->u[0] * m[a][0] + v->u[1] * m[a][1] + v->u[2] * m[a][2])) / 4096 * step >> 12);
                            uint32_t k = skin(who, ink, q[0], q[1], q[2], true);
                            cr += (int)(k >> 16), cg += (int)(k >> 8 & 255), cb += (int)(k & 255);
                        }
                    c = (uint32_t)(cr / 9) << 16 | (uint32_t)(cg / 9) << 8 | (uint32_t)(cb / 9);
                }
            }
            int l = 112 + (w[2] > 0 ? w[2] * 130 / 4096 : w[2] * 70 / 4096) + nz * 22 / 4096, up = w[2] < 900 ? (900 - w[2]) * 70 / 4996 : 0, glint = 0;
            int rz = v->f[2] + (2 * nz * w[2] >> 12);
            if (v == &from_above) {     /* small and flat: one soft gleam reads better than three lamps */
                int gx = nx + 1450, gy = ny - 1700, d = (gx * gx + gy * gy) >> 12;
                glint = d < 420 ? (420 - d) * 230 / 420 : 0;
            } else if (rz > 1100) {     /* the mirror: which lamp is over there? */
                int hx = bx + (v->f[0] + (2 * nz * w[0] >> 12)) * LAMP_UP / rz, hy = by + (v->f[1] + (2 * nz * w[1] >> 12)) * LAMP_UP / rz;
                int away = (int)q_abs(hy - mid) - 150;
                for (int n = 0; n < LAMPS; n++) {
                    int a = MAX(away, (int)q_abs(hx - lamp_x(n)) - 250);
                    if (a < 90)
                        glint = MAX(glint, a <= 0 ? 225 : (90 - a) * 225 / 90);
                }
            }
            c = shade_of(c, l, glint, cloth, up);
            cover = cover * fade >> 8;
            px[x] = __builtin_bswap32(cover >= 255 ? c : cv_mix(__builtin_bswap32(px[x]) & 0xffffff, c, cover));
        }
    }
}
