/* The display's pictures (src/kernel/vblank.c): a display that tells, one
 * that doesn't, one that lies; and ticks that only ever go forward. */
#include <stdio.h>
#include "vblank.h"
static int checks, bad;
#define CHECK(c, ...) (checks++, (c) ? 0 : (bad++, printf("FAIL line %d: ", __LINE__), printf(__VA_ARGS__), puts("")))
static uint64_t t_us, phase;
static double real_us;
static int mode, late, asked;
static uint64_t now(void) { return t_us; }
static bool wait(void)
{
    asked++;
    if (mode == 1)                              /* it answers at once */
        return t_us += 7, true;
    if (mode == 2)                              /* it doesn't know the question */
        return false;
    if (mode == 3)                              /* now and then */
        return t_us += 3000 + (uint64_t)asked * 5321 % 20000, true;
    uint64_t k = (uint64_t)((double)(t_us - phase) / real_us) + 1;
    t_us = phase + (uint64_t)((double)k * real_us) + (late = (late * 7 + 31) % 190);
    return true;
}
static void display(const char *name, uint32_t pixels, uint32_t khz, double really_hz, bool ticks)
{
    mode = 0, real_us = 1e6 / really_hz, t_us = 1234567, phase = 777;
    CHECK(vblank_learn(pixels, khz, wait, now) && vblank_on(), "%s: not learnt", name);
    CHECK(vblank_ticks() == ticks, "%s: ticks", name);
    /* an hour on, with a look every half minute, it still knows */
    double worst = 0;
    uint32_t tk = vblank_tick(t_us);
    for (uint64_t at = t_us, end = t_us + 3600000000ull; at < end; at += 30000000) {
        t_us = at, wait(), vblank_seen(t_us);
        uint64_t n = vblank_next(at + 11000000);
        double off = (double)(n - phase) / real_us, e = (off - (double)(uint64_t)(off + .5)) * real_us;
        worst = e > worst ? e : -e > worst ? -e : worst;
        uint32_t k = vblank_tick(t_us);
        CHECK(k + 1 >= tk, "%s: the ticks went back", name), tk = k;
    }
    CHECK(worst < 450, "%s: %.0f us out", name, worst);
    CHECK(vblank_on(), "%s: given up", name);
    for (uint64_t u = t_us, was = vblank_tick(u), i = 0; i < 200000; i++, u += 97) {
        uint64_t k = vblank_tick(u);
        CHECK(k == was || k == was + 1, "%s: a tick skipped", name), was = k;
        if (i % 50 == 0) {
            uint64_t a = vblank_tick_at(k), b = vblank_tick_at(k + 1);
            CHECK(a <= u && b > u && vblank_tick(a) == k && vblank_tick(b) == k + 1 && vblank_tick(b - 1) == k, "%s: tick %llu", name, (unsigned long long)k);
            uint64_t n = vblank_next(u);
            CHECK(n >= u && n < u + 45000 && vblank_next(n) == n, "%s: next", name);
            if (ticks && really_hz > 55 && really_hz < 65)
                CHECK(vblank_next(a) - a < 2, "%s: a tick isn't a picture", name);
        }
    }
}
int main(void)
{
    display("1080p60", 2200 * 1125, 148500, 60, true);
    display("1080p59.94", 2200 * 1125, 148352, 60000 / 1001., true);
    display("1280x1024", 1688 * 1066, 108000, 108e6 / (1688 * 1066), true);
    display("720p50", 1980 * 750, 74250, 50, false);
    display("1080p30", 2200 * 1125, 74250, 30, true);
    display("120", 2200 * 1125, 297000, 120, true);
    for (mode = 1; mode < 4; mode++) {
        CHECK(!vblank_learn(2200 * 1125, 148500, wait, now) && !vblank_on() && !vblank_ticks(), "believed %d", mode);
        CHECK(vblank_tick(1000000) == 60 && vblank_tick(999999) == 59 && vblank_tick_at(60) == 1000000 && vblank_next(5) == 5, "the clock");
    }
    CHECK(!vblank_learn(0, 148500, wait, now) && !vblank_learn(2200 * 1125, 0, wait, now), "no timing");
    mode = 0, real_us = 1e6 / 50, t_us = 5000;
    CHECK(!vblank_learn(2200 * 1125, 148500, wait, now), "the wrong rate");
    /* one that stops telling the truth is given up */
    real_us = 1e6 / 60, t_us = 5000, vblank_learn(2200 * 1125, 148500, wait, now);
    for (int i = 0; i < 20; i++)
        vblank_seen(vblank_next(t_us + (uint64_t)i * 1000000) + 7000);
    CHECK(!vblank_on(), "still believed");
    printf("vblank: %d checks, %d bad\n", checks, bad);
    return bad != 0;
}
