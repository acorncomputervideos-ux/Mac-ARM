/* The painter's fill (apps/common/canvas.h) takes plain rows at one go: it
 * must give the same dots as going one by one. The slow way is written out
 * here, from the shape's own points. */
#include "tests/pretend/cue/ninefold.h"
#include "apps/common/canvas.h"
static uint32_t seed = 5;
static int rnd(int n) { seed = seed * 1664525 + 1013904223; return (int)((seed >> 8) % (uint32_t)n); }
static void slow_fill(uint32_t *px, uint32_t c0, uint32_t c1, int alpha, int ox, int oy)
{
    int top = 1 << 30, bot = -(1 << 30);
    for (int i = 0; i < cv_from; i++)
        top = MIN(top, cv_y[i] + oy), bot = MAX(bot, cv_y[i] + oy);
    if (bot <= top)
        return;
    for (int y = MAX(top >> 4, 0); y <= bot >> 4 && y < cv->h; y++) {
        int cover[400] = { 0 };
        for (int k = 0; k < 4; k++) {
            int sy = y * 16 + 2 + k * 4, nx = 0, xs[64], ways[64];
            for (int i = 0; i < cv_from && nx < 64; i++) {
                int j = cv_next[i], y0 = cv_y[i] + oy, y1 = cv_y[j] + oy;
                if ((y0 <= sy) == (y1 <= sy))
                    continue;
                xs[nx] = cv_x[i] + ox + (int)((int64_t)(cv_x[j] - cv_x[i]) * (sy - y0) / (y1 - y0)), ways[nx++] = (y1 > y0 ? 1 : -1) * cv_way[i];
            }
            for (int s = 0; s < cv->w * 16; s++) {      /* sixteenth by sixteenth */
                int wind = 0;
                for (int i = 0; i < nx; i++)
                    if (xs[i] <= s)
                        wind += ways[i];
                cover[s >> 4] += wind != 0;
            }
        }
        uint32_t c = c0 == c1 ? c0 : cv_mix(c0, c1, MIN(MAX((y * 16 + 8 - top) * 256 / (bot - top), 0), 256));
        for (int x = 0; x < cv->w; x++) {
            int t = MIN(cover[x], 64) * (alpha + (alpha >> 7)) / 64;
            if (t > 0)
                px[y * cv->w + x] = t >= 256 ? __builtin_bswap32(c) : __builtin_bswap32(cv_mix(__builtin_bswap32(px[y * cv->w + x]) & 0xffffff, c, t));
        }
    }
}
int main(void)
{
    static struct canvas a;
    cv_new(&a, 160, 60);
    static uint32_t want[160 * 60];
    int bad = 0, n = 2400;
    for (int i = 0; i < n; i++) {
        for (int k = 0; k < 160 * 60; k++)
            cv_px[k] = want[k] = __builtin_bswap32((uint32_t)rnd(1 << 24));
        cv_begin();
        int kind = i % 5, x = (rnd(200) - 20) * 16 + rnd(16), y = (rnd(80) - 10) * 16 + rnd(16);
        if (kind == 0)
            cv_ellipse(x, y, rnd(1600) + 1, rnd(600) + 1);
        else if (kind == 1)
            cv_round(x, y, rnd(2400) + 16, rnd(800) + 16, rnd(8) * 16);
        else if (kind == 2)
            cv_ellipse(x, y, 1400, 500), cv_arc(x, y, rnd(1300) + 40, rnd(400) + 40, 0, 252), cv_hole();
        else {
            for (int k = kind + rnd(7); k > 0; k--)
                cv_pt((rnd(240) - 40) * 16 + rnd(16), (rnd(100) - 20) * 16 + rnd(16));
            cv_close();
        }
        uint32_t c0 = (uint32_t)rnd(1 << 24), c1 = rnd(2) ? c0 : (uint32_t)rnd(1 << 24);
        int alpha = rnd(2) ? 255 : rnd(256), ox = rnd(40) - 20, oy = rnd(40) - 20;
        slow_fill(want, c0, c1, alpha, ox, oy);
        cv_fill_at(c0, c1, alpha, ox, oy);
        bad += memcmp(want, cv_px, sizeof want) != 0;
    }
    printf("test_fill: %d shapes, %d wrong\n", n, bad);
    return bad != 0;
}
