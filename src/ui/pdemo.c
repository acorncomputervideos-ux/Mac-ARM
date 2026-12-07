/* Parallel Mandelbrot renderer - an SMP smoke test you can see.
 * Fixed-point (Q8.24) integer arithmetic: the kernel is built without
 * FP/SIMD so thread switches don't need to save FP registers. */
#include "ui/pdemo.h"
#include "events.h"
#include "sched.h"
#include "timer.h"

#define FRAC   24
#define ONE    (1ll << FRAC)
#define MAXIT  1024

static uint32_t *g_buf;
static int next_row, rows_done, active;
static uint64_t t_start, t_end;
static uint32_t g_tag;
static volatile bool running;

static uint32_t color(int it)
{
    if (it >= MAXIT)
        return 0x101018;
    /* Cyclic palette: deep blue -> violet -> gold -> back, 48 steps. */
    static const uint32_t stops[4] = { 0x10207a, 0x8a3ab9, 0xf2c14e, 0xfff4d6 };
    int p = it % 48, seg = p / 12, f = p % 12;
    uint32_t a = stops[seg], b = stops[(seg + 1) % 4], c = 0;
    for (int sh = 0; sh <= 16; sh += 8) {
        int ca = (a >> sh) & 0xff, cb = (b >> sh) & 0xff;
        c |= (uint32_t)(ca + (cb - ca) * f / 12) << sh;
    }
    return c;
}

static int iterate(int64_t cr, int64_t ci)
{
    int64_t zr = 0, zi = 0;
    int it = 0;
    for (; it < MAXIT; it++) {
        int64_t zr2 = (zr * zr) >> FRAC, zi2 = (zi * zi) >> FRAC;
        if (zr2 + zi2 > 4 * ONE)
            break;
        zi = ((zr * zi) >> (FRAC - 1)) + ci;
        zr = zr2 - zi2 + cr;
    }
    return it;
}

/* 3x3 supersampling: 9 orbits per pixel, colours averaged. */
static void render_row(int y)
{
    /* Spiral in "seahorse valley": real -0.7486 .. -0.7386,
     * imag 0.12805 .. 0.13555 (Q8.24 constants). */
    const int64_t step = ONE / 40000;
    int64_t ci = 2148323 + (int64_t)y * step;
    for (int x = 0; x < PDEMO_W; x++) {
        int64_t cr = -12559424 + (int64_t)x * step;
        uint32_t r = 0, g = 0, b = 0;
        for (int sy = 0; sy < 3; sy++)
            for (int sx = 0; sx < 3; sx++) {
                uint32_t c = color(iterate(cr + sx * step / 3, ci + sy * step / 3));
                r += c >> 16;
                g += (c >> 8) & 0xff;
                b += c & 0xff;
            }
        g_buf[y * PDEMO_W + x] = ((r / 9) << 16) | ((g / 9) << 8) | (b / 9);
    }
}

static void worker(void *arg)
{
    (void)arg;
    for (;;) {
        int y = __atomic_fetch_add(&next_row, 1, __ATOMIC_RELAXED);
        if (y >= PDEMO_H)
            break;
        render_row(y);
        __atomic_fetch_add(&rows_done, 1, __ATOMIC_RELEASE);
    }
    if (__atomic_sub_fetch(&active, 1, __ATOMIC_ACQ_REL) == 0) {
        t_end = timer_us();
        running = false;
        event_post(EV_APP, g_tag);
    }
}

bool pdemo_start(int nthreads, uint32_t *buf, uint32_t tag)
{
    if (running)
        return false;
    g_buf = buf;
    g_tag = tag;
    next_row = 0;
    rows_done = 0;
    active = nthreads;
    running = true;
    t_start = timer_us();
    for (int i = 0; i < nthreads; i++)
        if (!thread_create("fractal", worker, NULL, -1)) {
            /* account for the worker that will never run */
            if (__atomic_sub_fetch(&active, 1, __ATOMIC_ACQ_REL) == 0) {
                running = false;
                return false;
            }
        }
    return true;
}

int pdemo_rows_done(void) { return __atomic_load_n(&rows_done, __ATOMIC_ACQUIRE); }
bool pdemo_running(void) { return running; }
uint64_t pdemo_elapsed_us(void) { return (running ? timer_us() : t_end) - t_start; }
