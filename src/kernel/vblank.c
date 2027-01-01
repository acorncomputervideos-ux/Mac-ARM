/* When the display begins each picture: see vblank.h. Original code. */
#include "vblank.h"

enum { LOOKS = 6, SLACK = 450, LOST = 6 };      /* looks at the start; microseconds; misses in a row */
static bool on, slaved;
static uint64_t origin, period, tick;           /* microseconds; the lengths in 2^20ths of one */
static uint64_t base;                           /* the tick that began at `origin` */
static int missed;

static uint64_t by_clock(uint64_t us) { return us * 60 / 1000000; }
bool vblank_on(void) { return on; }
bool vblank_ticks(void) { return on && slaved; }

static uint64_t begun(uint64_t k, uint64_t len) { return origin + ((k * len) >> 20); }
static uint64_t whole(uint64_t us, uint64_t len)        /* how many have begun */
{
    uint64_t k = us <= origin ? 0 : ((us - origin) << 20) / len;
    return begun(k + 1, len) <= us ? k + 1 : k;
}
uint64_t vblank_next(uint64_t us)
{
    if (!on || us <= origin)
        return on ? origin : us;
    uint64_t k = whole(us, period);
    return begun(k, period) == us ? us : begun(k + 1, period);
}
uint64_t vblank_last(uint64_t us)
{
    return !on || us <= origin ? us : begun(whole(us, period), period);
}
uint32_t vblank_tick(uint64_t us) { return (uint32_t)(vblank_ticks() && us >= origin ? base + whole(us, tick) : by_clock(us)); }
uint64_t vblank_tick_at(uint64_t n)
{
    return vblank_ticks() && n >= base ? begun(n - base, tick) : (n * 1000000 + 59) / 60;
}

bool vblank_learn(uint32_t pixels, uint32_t khz, bool (*wait)(void), uint64_t (*now)(void))
{
    uint64_t t[LOOKS];
    on = slaved = false, missed = 0;
    if (!pixels || !khz)
        return false;
    period = ((uint64_t)pixels * 1000 << 20) / khz;
    uint64_t us = period >> 20;
    if (us < 6000 || us > 45000)
        return false;
    for (int i = 0; i < LOOKS; i++) {
        if (!wait())
            return false;
        t[i] = now();
        if (i > 1 && (t[i] - t[i - 1] > us + SLACK || t[i] - t[i - 1] + SLACK < us))    /* (the first may have been half way) */
            return false;
    }
    /* whoever asks is told a little late, never early: the earliest is the best */
    origin = t[1];
    for (int i = 2; i < LOOKS; i++)
        origin = MIN(origin, t[i] - ((uint64_t)(i - 1) * period >> 20));
    /* a tick is one picture at 60 a second, two at 120, and half of one at 30 */
    tick = us < 12500 ? period * 2 : us > 25000 ? period / 2 : period;
    slaved = (tick >> 20) >= 16300 && (tick >> 20) <= 17050;
    base = by_clock(t[LOOKS - 1]) + 1 - whole(t[LOOKS - 1], tick);
    return on = true;
}

void vblank_seen(uint64_t at)
{
    if (!on)
        return;
    uint64_t next = vblank_next(at), before = next - (period >> 20);
    int64_t off = next - at < at - before ? -(int64_t)(next - at) : (int64_t)(at - before);
    if (off > 2500 || off < -2500) {
        on = ++missed < LOST;                   /* not what was learnt: back to the clock */
        return;
    }
    missed = 0;
    origin += (uint64_t)(off / 2);              /* (the pixel clock is only known to a thousandth) */
}
