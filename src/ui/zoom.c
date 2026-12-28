/*
 * Opening something: outlines fly from its icon to where its window will
 * be, then the window appears. The desktop says where from when it opens
 * something; the Window Manager calls zoom_shown() just before a window is
 * first drawn, whichever program made it.
 *
 * Since 1.8 the smooth looks have a pane of the window's own colours in
 * place of the outlines, a window that is closed shrinks back to where it
 * came from as it fades, and one that is rolled up slides under its title.
 * These lie over the windows (gfx_fly_set) and go by the clock: a slow
 * picture has fewer steps and does not take longer. Original code.
 */
#include "ui/zoom.h"
#include "toolbox/windows.h"
#include "toolbox/eventmgr.h"
#include "timer.h"
#include "kprintf.h"
#include "toolbox/menus.h"
#include "toolbox/theme.h"
#include "settings.h"
#include "heap.h"

#define OPEN_US  190000
#define CLOSE_US 150000
#define FOLD_US  150000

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

/* ---- the smooth ones (1.8) ---- */
static int moving = -1;
bool zoom_smooth(void)
{
    if (moving < 0) {                   /* (slow: to look at them, a dozen times as long) */
        const char *v = settings_get("desktop.animate", "on");
        moving = !strcmp(v, "slow") ? 12 : strcmp(v, "off") != 0;
    }
    return moving > 0;
}
int zoom_slow(void) { return zoom_smooth() ? moving : 1; }
void zoom_set_smooth(bool on)
{
    moving = on;
    settings_set("desktop.animate", on ? "on" : "off");
}

static uint32_t *fly;                   /* the pane as it is shown */
static int fly_room;
static uint64_t began;

static bool fly_begin(int pixels)
{
    fly = kmalloc((size_t)pixels * 4);
    fly_room = pixels;
    began = timer_us();
    return fly != NULL;
}

/* How far it is, of 256: quick at first, and it settles gently. -1: there. */
static int fly_at(uint64_t whole)
{
    uint64_t t = timer_us() - began;
    whole *= (uint64_t)zoom_slow();
    if (t >= whole)
        return -1;
    int left = 256 - (int)(t * 256 / whole);
    return 256 - left * left / 256 * left / 256;
}

static void fly_show(rect_t r)
{
    uint64_t t = timer_us();
    gfx_fly_set(fly, r);
    gfx_present();
    uint64_t took = timer_us() - t;
    if (took < 12000)
        delay_us(12000 - took);
}

static void fly_end(void)               /* (what is under it shows with the next picture) */
{
    gfx_fly_set(NULL, (rect_t){ 0, 0, 0, 0 });
    kfree(fly);
    fly = NULL;
}

static int part(int a, int b, int k) { return a + (b - a) * k / 256; }
static rect_t part_rect(rect_t a, rect_t b, int k)
{
    return (rect_t){ part(a.x, b.x, k), part(a.y, b.y, k), MAX(part(a.w, b.w, k), 4), MAX(part(a.h, b.h, k), 4) };
}
static rect_t on_screen(rect_t r)
{
    int x0 = MAX(r.x, 0), y0 = MAX(r.y, 0), x1 = MIN(r.x + r.w, screen.w), y1 = MIN(r.y + r.h, screen.h);
    return (rect_t){ x0, y0, MAX(x1 - x0, 0), MAX(y1 - y0, 0) };
}

/* An empty window, r of the screen, as solid as `solid` of 255. */
static bool pane(rect_t r, int solid)
{
    rect_t v = on_screen(r);
    if (!v.w || !v.h || v.w * v.h > fly_room)
        return false;
    int round = ROUNDED ? 8 : 0, bar = MIN(20, r.h / 3);
    uint32_t edge = theme_mix(C_PLAT_DK, 0x000000, 90), *p = fly;
    for (int y = v.y - r.y; y < v.y - r.y + v.h; y++) {
        uint32_t in = y < bar ? theme_mix(C_PLAT_LT, C_PLAT, bar > 1 ? y * 256 / bar : 0) : theme_mix(0xffffff, C_PLAT, 40);
        if (y == bar)
            in = C_PLAT_DK;
        bool corner = round && (y < round || y >= r.h - round);
        for (int x = v.x - r.x; x < v.x - r.x + v.w; x++) {
            uint32_t c = !x || !y || x == r.w - 1 || y == r.h - 1 ? edge : in;
            int a = corner && (x < round || x >= r.w - round) ? solid * theme_cover(x, y, r.w, r.h, round) / 256 : solid;
            *p++ = (uint32_t)a << 24 | c;
        }
    }
    gfx_fly_set(fly, v);
    return true;
}

static struct { WindowPtr w; rect_t r; } home[32];      /* where a window was opened from */
static int nhome;
static void remember(WindowPtr w, const rect_t *r)     /* NULL: it is not known */
{
    int i = 0;
    while (i < nhome && home[i].w != w)
        i++;
    if (i < nhome && !r) {
        home[i] = home[--nhome];
    } else if (r) {
        if (i == 32)
            i = (int)(timer_us() % 32);
        home[i].w = w;
        home[i].r = *r;
        nhome = MAX(nhome, i + 1);
    }
}

static void grow(rect_t to)
{
    if (!fly_begin(screen.w * screen.h))
        return;
    for (int k; (k = fly_at(OPEN_US)) >= 0; ) {
        rect_t r = part_rect(from, to, k);
        if (!pane(r, 90 + 150 * k / 256))
            break;
        fly_show(on_screen(r));
    }
    fly_end();
}

/* What goes: a copy of it (0xffRRGGBB), at `was` on the screen. */
static uint32_t *copy;
static rect_t was;
static WindowPtr copied;
static uint64_t last_end;

static void copy_of(rect_t r)
{
    was = on_screen(r);
    if (was.w < 4 || was.h < 4)
        return;
    copy = kmalloc((size_t)was.w * (size_t)was.h * 4);
    if (copy)
        gfx_capture(was, copy);
}

static void shrink(rect_t to)
{
    if (!fly_begin(was.w * was.h))
        return;
    int round = ROUNDED ? 8 : 0;
    for (int k = 0; k >= 0; k = fly_at(CLOSE_US)) {
        rect_t r = part_rect(was, to, k), v = on_screen(r);
        if (!v.w || !v.h || v.w * v.h > fly_room)
            break;
        uint32_t *p = fly;
        int solid = 255 - 235 * k / 256, sx = (was.w << 16) / r.w, sy = (was.h << 16) / r.h;
        for (int y = v.y - r.y; y < v.y - r.y + v.h; y++) {
            const uint32_t *s = copy + (size_t)(y * (int64_t)sy >> 16) * (size_t)was.w;
            for (int x = v.x - r.x; x < v.x - r.x + v.w; x++) {
                int a = solid;
                if (y < round && (x < round || x >= r.w - round))
                    a = solid * theme_cover(x, y, r.w, 999, round) / 256;
                *p++ = (uint32_t)a << 24 | (s[x * (int64_t)sx >> 16] & 0xffffff);
            }
        }
        fly_show(v);
    }
    fly_end();
}

/* Rolled up: what was below the title slides up under it. Rolled down: what
 * lay below it is wiped away downwards. */
static void slide(bool up)
{
    if (!fly_begin(was.w * was.h))
        return;
    for (int k = 0; k >= 0; k = fly_at(FOLD_US)) {
        int h = was.h * (256 - k) / 256;
        if (h < 1)
            break;
        rect_t v = up ? (rect_t){ was.x, was.y, was.w, h } : (rect_t){ was.x, was.y + was.h - h, was.w, h };
        const uint32_t *s = copy + (size_t)(was.h - h) * (size_t)was.w;     /* its last h lines */
        for (int i = 0; i < was.w * h; i++)
            fly[i] = 0xff000000u | s[i];
        fly_show(v);
    }
    fly_end();
}

static rect_t frame_of(WindowPtr w)
{
    Rect f = { 0, 0, 0, 0 };
    wm_frame(w, &f);
    return (rect_t){ f.left, f.top, f.right - f.left, f.bottom - f.top };
}

static void going(WindowPtr w, enum wm_going what, bool after)
{
    static rect_t before;
    if (!after) {
        kfree(copy);
        copy = NULL;
        copied = 0;
        /* one that others cover would come through them; of a program's many, only the first */
        if (!zoom_smooth() || !theme_soft() || mm_bar_hidden() || !wm_doc_like(w) || wm_front_window() != w || timer_us() - last_end < 300000)
            return;
        before = frame_of(w);
        if (what == WM_HIDE) {
            copy_of(before);
        } else if (what == WM_FOLD) {
            Rect c;
            wm_content_rect(w, &c);
            copy_of((rect_t){ before.x, c.top, before.w, before.y + before.h - c.top });
        } else {
            rect_t full = before;           /* its whole height is known when it is down: enough for any */
            full.y += before.h;
            full.h = screen.h - full.y;
            copy_of(full);
        }
        copied = copy ? w : 0;
        return;
    }
    if (!copy || copied != w)
        return;
    if (what == WM_HIDE) {
        rect_t to = { was.x + was.w / 8, was.y + was.h / 8, was.w * 3 / 4, was.h * 3 / 4 };
        for (int i = 0; i < nhome; i++)
            if (home[i].w == w)
                to = home[i].r;
        shrink(to);
    } else {
        if (what == WM_UNFOLD) {
            rect_t now = frame_of(w);
            was.h = MIN(was.h, now.y + now.h - was.y);
        }
        if (was.h > 0)
            slide(what == WM_FOLD);
    }
    last_end = timer_us();
    kfree(copy);
    copy = NULL;
}

static void zoom_shown(WindowPtr w, const Rect *f)
{
    remember(w, NULL);
    if (!armed)
        return;
    bool late = timer_us() - armed > STALE_US;
    armed = 0;
    rect_t to = { f->left, f->top, f->right - f->left, f->bottom - f->top };
    if (late || to.w < 2 || to.h < 2 || to.w > 4 * screen.w || to.h > 4 * screen.h)
        return;
    remember(w, &from);
    if (theme_soft()) {
        if (zoom_smooth())
            grow(to);
        return;
    }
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

void zoom_init(void) { wm_hooks.showing = zoom_shown; wm_hooks.going = going; }
