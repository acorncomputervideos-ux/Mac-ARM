/*
 * The screen saver and Sleep (0.72; docs/DESKTOP.md). Original code: a
 * field of stars flying out from the middle of the screen, and the time,
 * drawn large, drifting slowly and bouncing off the edges. Sleep is the
 * same with nothing drawn.
 *
 * Settings: "desktop.saver" = minutes without input before the saver
 * starts (default 10; 0 or "off": never).
 */
#include "ui/saver.h"
#include "ui/pet.h"
#include "gfx/gfx.h"
#include "toolbox/eventmgr.h"
#include "toolbox/utils.h"
#include "clock.h"
#include "heap.h"
#include "kprintf.h"
#include "sched.h"
#include "settings.h"
#include "timer.h"

#define NSTARS 180
#define SCALE 4                         /* the clock's pixels */

static uint32_t rng = 0x9E3779B9u;
static int rnd(int n)                   /* 0..n-1 */
{
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return (int)(rng % (uint32_t)n);
}

struct star { int32_t x, y, vx, vy; int px, py; };    /* 1/256 pixel, from the middle */

static void star_new(struct star *s, bool anywhere)
{
    do {
        s->vx = rnd(513) - 256;
        s->vy = rnd(513) - 256;
    } while (s->vx * s->vx + s->vy * s->vy < 40 * 40);
    s->x = s->y = 0;
    int steps = anywhere ? rnd(60) : 0;     /* at the start: spread out already */
    for (int i = 0; i < steps; i++) {
        s->x += s->vx;
        s->y += s->vy;
        s->vx += s->vx / 24;
        s->vy += s->vy / 24;
    }
    s->px = s->py = -1;
}

static color_t grey(int v) { v = v < 0 ? 0 : v > 255 ? 255 : v; return (color_t)(v << 16 | v << 8 | v); }

static void clock_string(char *buf, int n)
{
    DateTimeRec d;
    SecondsToDate(clock_now(), &d);
    if (clock_24h())
        ksnprintf(buf, (size_t)n, "%d:%02d", d.hour, d.minute);
    else
        ksnprintf(buf, (size_t)n, "%d:%02d", (d.hour + 11) % 12 + 1, d.minute);
}

/* The time, SCALE times its size, with (x, y) its top left. Returns its size. */
static rect_t draw_big_time(int x, int y)
{
    static uint32_t px[200 * 24];
    char t[16];
    clock_string(t, sizeof t);
    int w = gfx_text_width(t) + 2, h = gfx_font_height();
    if (w > 200) w = 200;
    if (h > 24) h = 24;
    rect_t scratch = R(0, 0, w, h);             /* drawn small in the corner, read back, then cleared */
    gfx_fill(scratch, 0);
    gfx_text(1, 0, t, 0xffffff);
    gfx_save(scratch, px);
    gfx_fill(scratch, 0);
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            int v = (int)(px[j * w + i] & 0xff);
            color_t c = (color_t)((v * 0x90 / 255) << 16 | (v * 0xB8 / 255) << 8 | v);
            gfx_fill(R(x + i * SCALE, y + j * SCALE, SCALE, SCALE), c);
        }
    return R(x, y, w * SCALE, h * SCALE);
}

static void run(bool sleep)
{
    int W = screen.w, H = screen.h;
    size_t bytes = (size_t)W * (size_t)H * 4;
    uint32_t *saved = kmalloc(bytes);
    if (!saved) {
        kprintf("saver: no memory to keep the screen\n");
        return;
    }
    for (int j = 0; j < H; j++)
        memcpy(saved + (size_t)j * W, screen.px + (size_t)j * screen.stride, (size_t)W * 4);
    pet_hide();
    gfx_cursor_show(false);
    gfx_clip_reset();
    gfx_fill(R(0, 0, W, H), 0);
    static struct star st[NSTARS];
    rng ^= (uint32_t)timer_us();
    for (int i = 0; i < NSTARS; i++)
        star_new(&st[i], true);
    int cx = W / 3, cy = H / 3, dx = 1, dy = 1;
    rect_t was = R(0, 0, 0, 0);
    uint64_t moved_at = 0;
    uint32_t seen = em_input_count();
    EventRecord e;
    for (;;) {
        EventAvail(everyEvent, &e);             /* collects input (and shows what was drawn) */
        if (em_input_count() != seen)
            break;
        if (!sleep) {
            for (int i = 0; i < NSTARS; i++) {
                struct star *s = &st[i];
                if (s->px >= 0)
                    gfx_fill(R(s->px, s->py, 2, 2), 0);
                s->x += s->vx;
                s->y += s->vy;
                s->vx += s->vx / 24;
                s->vy += s->vy / 24;
                int x = W / 2 + s->x / 256, y = H / 2 + s->y / 256;
                if (x < 0 || y < 0 || x >= W - 1 || y >= H - 1) {
                    star_new(s, false);
                    continue;
                }
                int sp = (s->vx < 0 ? -s->vx : s->vx) + (s->vy < 0 ? -s->vy : s->vy);
                gfx_fill(R(x, y, sp > 1500 ? 2 : 1, sp > 1500 ? 2 : 1), grey(60 + sp / 12));
                s->px = x;
                s->py = y;
            }
            if (timer_us() - moved_at > 100000) {   /* the clock drifts ten pixels a second */
                moved_at = timer_us();
                cx += dx;
                cy += dy;
                if (cx < 0 || cx + was.w >= W) dx = -dx;
                if (cy < 0 || cy + was.h >= H) dy = -dy;
            }
            if (was.w)
                gfx_fill(was, 0);
            was = draw_big_time(cx, cy);
        }
        thread_sleep_ms(sleep ? 100 : 33);
    }
    while (Button())                            /* the click that woke it is not a click */
        EventAvail(everyEvent, &e);
    FlushEvents(everyEvent, 0);
    for (int j = 0; j < H; j++)
        memcpy(screen.px + (size_t)j * screen.stride, saved + (size_t)j * W, (size_t)W * 4);
    kfree(saved);
    gfx_mark_dirty(R(0, 0, W, H));
    gfx_cursor_show(true);
    gfx_present();
}

void saver_run(bool sleep)
{
    kprintf("saver: %s\n", sleep ? "sleep" : "screen saver");
    run(sleep);
    kprintf("saver: woken\n");
}

static int saver_minutes(void)
{
    const char *v = settings_get("desktop.saver", "10");
    int n = 0;
    for (; *v >= '0' && *v <= '9'; v++)
        n = n * 10 + (*v - '0');
    return n;                                   /* "off": 0 */
}

void saver_idle(void)
{
    static uint32_t seen;
    static uint64_t since;
    uint32_t c = em_input_count();
    uint64_t now = timer_us();
    if (c != seen || !since) {
        seen = c;
        since = now;
        return;
    }
    int m = saver_minutes();
    if (m > 0 && now - since >= (uint64_t)m * 60 * 1000000 && !Button()) {
        saver_run(false);
        seen = em_input_count();
        since = timer_us();
    }
}
