/*
 * Opening something: outlines fly from its icon to where its window will
 * be, then the window appears. The desktop says where from when it opens
 * something; the Window Manager calls zoom_shown() just before a window is
 * first drawn, whichever program made it. Original code.
 */
#include "ui/zoom.h"
#include "toolbox/windows.h"
#include "toolbox/eventmgr.h"
#include "timer.h"
#include "heap.h"

#define STEPS    14
#define TRAIL    4                      /* outlines on the screen at once */
#define STEP_US  16000
#define STALE_US 6000000                /* a program that took longer just appears */

static rect_t from;
static uint64_t armed;                  /* since then; 0: not */

void zoom_from(rect_t r) { from = r; armed = timer_us(); }
void zoom_cancel(void) { armed = 0; }

void zoom_from_pointer(void)
{
    if (armed && timer_us() - armed < STALE_US)
        return;
    Point p = em_mouse();
    zoom_from((rect_t){ p.h - 16, p.v - 16, 32, 32 });
}

/* Dots of an outline, one after another: black and white by turns, so that
 * they show on any picture. What was there goes to `was`, or comes back. */
static void outline(rect_t r, uint32_t *was, bool back)
{
    int n = 2 * (r.w + r.h);
    for (int k = 0; k < n; k++) {
        int i = back ? n - 1 - k : k;           /* the corners come twice */
        int x = i < r.w ? r.x + i : i < 2 * r.w ? r.x + i - r.w : i < 2 * r.w + r.h ? r.x : r.x + r.w - 1;
        int y = i < r.w ? r.y : i < 2 * r.w ? r.y + r.h - 1 : r.y + (i - 2 * r.w) % r.h;
        if (x < 0 || y < 0 || x >= screen.w || y >= screen.h)
            continue;
        uint32_t *p = &screen.px[y * screen.stride + x];
        if (back) {
            *p = was[i];
        } else {
            was[i] = *p;
            *p = (x + y) & 2 ? 0 : __builtin_bswap32(0xffffff);
        }
    }
    gfx_mark_dirty((rect_t){ r.x, r.y, r.w, 1 });
    gfx_mark_dirty((rect_t){ r.x, r.y + r.h - 1, r.w, 1 });
    gfx_mark_dirty((rect_t){ r.x, r.y, 1, r.h });
    gfx_mark_dirty((rect_t){ r.x + r.w - 1, r.y, 1, r.h });
}

static int between(int a, int b, int i)     /* starts slowly, as if it had weight */
{
    int t = i * (i + STEPS / 2), whole = STEPS * (STEPS + STEPS / 2);
    return a + (b - a) * t / whole;
}

static rect_t step(rect_t a, rect_t b, int i)
{
    int x = between(a.x, b.x, i), y = between(a.y, b.y, i);
    int r = between(a.x + a.w, b.x + b.w, i), d = between(a.y + a.h, b.y + b.h, i);
    return (rect_t){ x, y, MAX(r - x, 2), MAX(d - y, 2) };
}

static void zoom_shown(const Rect *f)
{
    if (!armed)
        return;
    bool late = timer_us() - armed > STALE_US;
    armed = 0;
    rect_t to = { f->left, f->top, f->right - f->left, f->bottom - f->top };
    if (late || to.w < 2 || to.h < 2 || to.w > 4 * screen.w || to.h > 4 * screen.h)
        return;
    int room = 2 * (MAX(from.w, to.w) + MAX(from.h, to.h)) + 8;
    uint32_t *was = kmalloc((size_t)room * TRAIL * sizeof *was);
    if (!was)
        return;
    uint64_t t = timer_us();
    /* All of them are taken away, last first, and drawn again for every
     * step: they cross, and each one kept what it found. */
    for (int i = 0; i < STEPS + TRAIL; i++) {
        int first = MAX(i - TRAIL + 1, 0), last = MIN(i, STEPS);
        for (int k = first; k <= last; k++)
            outline(step(from, to, k), was + (k - first) * room, false);
        gfx_present();
        t += STEP_US;
        uint64_t now = timer_us();
        if (now < t)
            delay_us(t - now);
        for (int k = last; k >= first; k--)
            outline(step(from, to, k), was + (k - first) * room, true);
    }
    gfx_present();
    kfree(was);
}

void zoom_init(void) { wm_hooks.showing = zoom_shown; }
