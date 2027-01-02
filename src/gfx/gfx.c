/* Software 2D rendering on the firmware framebuffer. Deliberately simple:
 * this is the seed of the future QuickDraw-compatible renderer. */
#include "gfx/gfx.h"
#include "kprintf.h"
#include "gfx/font7x13b.h"
#include "fb.h"
#include "heap.h"
#include "percpu.h"
#include "timer.h"

struct surface screen;

static inline uint32_t swap_rb(uint32_t c)
{
    return ((c & 0xff) << 16) | (c & 0xff00) | ((c >> 16) & 0xff);
}

/* What has been drawn since the last time the display was brought up to
 * date: a few separate boxes (0.90), so that two small changes in opposite
 * corners don't cost the whole screen between them. */
#define BOXES 6
struct box { int x0, y0, x1, y1; };             /* inclusive-exclusive */
static struct box boxes[BOXES];
static int nboxes;

static inline int box_area(const struct box *b) { return (b->x1 - b->x0) * (b->y1 - b->y0); }
static inline struct box box_both(const struct box *a, const struct box *b)
{
    return (struct box){ MIN(a->x0, b->x0), MIN(a->y0, b->y0), MAX(a->x1, b->x1), MAX(a->y1, b->y1) };
}

static void box_add(struct box n)
{
    int best = -1, least = 0;
    for (int i = 0; i < nboxes; i++) {
        struct box u = box_both(&boxes[i], &n);
        int more = box_area(&u) - box_area(&boxes[i]) - box_area(&n);      /* copied for nothing */
        if (best < 0 || more < least) {
            best = i;
            least = more;
        }
    }
    if (best >= 0 && (least <= 2048 || nboxes == BOXES))
        boxes[best] = box_both(&boxes[best], &n);
    else
        boxes[nboxes++] = n;
}

static inline void dirty(int x0, int y0, int x1, int y1)
{
    for (int i = nboxes - 1; i >= 0; i--)
        if (x0 >= boxes[i].x0 && y0 >= boxes[i].y0 && x1 <= boxes[i].x1 && y1 <= boxes[i].y1)
            return;
    box_add((struct box){ x0, y0, x1, y1 });
}

static bool clip_to(rect_t *r, int x0, int y0, int x1, int y1)
{
    int l = MAX(r->x, x0), t = MAX(r->y, y0), rr = MIN(r->x + r->w, x1), b = MIN(r->y + r->h, y1);
    *r = R(l, t, rr - l, b - t);
    return r->w > 0 && r->h > 0;
}

static void dirty_reset(void) { nboxes = 0; }
int gfx_changed(void)
{
    int n = 0;
    for (int i = 0; i < nboxes; i++)
        n += box_area(&boxes[i]);
    return n;
}

bool gfx_init_screen(void *buf)
{
    screen.w = (int)fb.width;
    screen.h = (int)fb.height;
    screen.stride = (int)fb.width;
    screen.swap_rb = fb.rgb;
    screen.mac_order = true;
    screen.px = buf ? buf : kzalloc((size_t)screen.w * (size_t)screen.h * 4);
    if (!screen.px) {
        /* No memory for a back buffer: draw straight to the display. */
        screen.px = fb.pixels;
        screen.stride = (int)(fb.pitch / 4);
        screen.mac_order = false;
        return false;
    }
    dirty_reset();
    return true;
}

/* The pointer is an overlay: it is drawn into the framebuffer when the
 * frame is presented and never into the back buffer, so everything that
 * draws (QuickDraw included) can ignore it. */
#define CUR_MAX 32
static uint32_t cur_px[CUR_MAX * CUR_MAX];     /* 0xffRRGGBB opaque, 0 transparent */
static int cur_w, cur_h, cur_hx, cur_hy, cur_x, cur_y;
static bool cur_on, cur_changed;
static rect_t cur_drawn;                        /* where it is on the display */
static bool cur_lent;                           /* gfx_cursor_borrow */
static struct { uint32_t px[CUR_MAX * CUR_MAX]; int w, h, hx, hy; } cur_kept;
static struct { uint32_t px[CUR_MAX * CUR_MAX]; int w, h, hx, hy; bool on; } busy;      /* gfx_cursor_busy */

/* One thread at a time puts pixels on the display. (Not for ever: a
 * message about a crash must still get there.) */
#ifndef PRESENT_TRIES
#define PRESENT_TRIES 20000000
#endif
static int presenting;
static bool cur_late;                           /* moved while the display was being written: once more */
static bool present_lock(void)
{
    for (int i = 0; i < PRESENT_TRIES; i++) {
        if (!__atomic_exchange_n(&presenting, 1, __ATOMIC_ACQUIRE))
            return true;
        __asm__ volatile("yield");
    }
    return false;
}
static void present_unlock(bool had)
{
    if (had)
        __atomic_store_n(&presenting, 0, __ATOMIC_SEQ_CST);
}

void gfx_cursor_set(const uint32_t *px, int w, int h, int hotx, int hoty)
{
    if (cur_lent) {                             /* for later */
        cur_kept.w = MIN(w, CUR_MAX);
        cur_kept.h = MIN(h, CUR_MAX);
        for (int y = 0; y < cur_kept.h; y++)
            for (int x = 0; x < cur_kept.w; x++)
                cur_kept.px[y * CUR_MAX + x] = px[y * w + x];
        cur_kept.hx = hotx;
        cur_kept.hy = hoty;
        return;
    }
    cur_w = MIN(w, CUR_MAX);
    cur_h = MIN(h, CUR_MAX);
    for (int y = 0; y < cur_h; y++)
        for (int x = 0; x < cur_w; x++)
            cur_px[y * CUR_MAX + x] = px[y * w + x];
    cur_hx = hotx;
    cur_hy = hoty;
    cur_changed = true;
}

void gfx_cursor_borrow(const uint32_t *px, int w, int h, int hotx, int hoty)
{
    if (cur_lent)
        return;
    memcpy(cur_kept.px, cur_px, sizeof cur_px);
    cur_kept.w = cur_w;
    cur_kept.h = cur_h;
    cur_kept.hx = cur_hx;
    cur_kept.hy = cur_hy;
    gfx_cursor_set(px, w, h, hotx, hoty);
    cur_lent = true;
}

void gfx_cursor_return(void)
{
    if (!cur_lent)
        return;
    cur_lent = false;
    memcpy(cur_px, cur_kept.px, sizeof cur_px);
    cur_w = cur_kept.w;
    cur_h = cur_kept.h;
    cur_hx = cur_kept.hx;
    cur_hy = cur_kept.hy;
    cur_changed = true;
}

void gfx_cursor_move(int x, int y)
{
    if (x != cur_x || y != cur_y) {
        cur_x = x;
        cur_y = y;
        cur_changed = true;
    }
}

void gfx_cursor_show(bool on)
{
    if (on != cur_on) {
        cur_on = on;
        cur_changed = true;
    }
}

static rect_t cursor_rect(void) { return busy.on ? R(cur_x - busy.hx, cur_y - busy.hy, busy.w, busy.h) : R(cur_x - cur_hx, cur_y - cur_hy, cur_w, cur_h); }

/* Overlays above the windows and under the pointer: like the pointer,
 * never in the back buffer. In drawing order: what is flying about (1.8:
 * src/ui/zoom.c keeps its pixels), the desktop pet (0.80), what it says (1.8.3), an
 * open menu (0.994; its pixels are kept by src/ui/menulayer.c), then help
 * balloons (0.72), a trophy (2.0: src/ui/toast.c), and the switcher (2.3: src/ui/switcher.c). */
enum { OV_FLY, OV_PET, OV_SAY, OV_MENU, OV_BALLOON, OV_TOAST, OV_SWITCH, NOV };
#define OV_MAXW 420
#define OV_MAXH 220
#define PET_MAXW 80
#define PET_MAXH 72
static uint32_t ov_px[OV_MAXW * OV_MAXH];      /* 0xffRRGGBB opaque, 0 transparent */
static uint32_t pet_px[PET_MAXW * PET_MAXH];
static struct overlay { uint32_t *px; int maxw, maxh; rect_t r, drawn; bool changed; } overlays[NOV] = {
    { NULL, 0, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, false },
    { pet_px, PET_MAXW, PET_MAXH, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, false },
    { NULL, 0, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, false },
    { NULL, 0, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, false },
    { ov_px, OV_MAXW, OV_MAXH, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, false },
    { NULL, 0, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, false },
    { NULL, 0, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, false },
};

static void overlay_set(struct overlay *o, const uint32_t *px, int w, int h, int x, int y)
{
    if (!px || w <= 0 || h <= 0) {
        if (o->r.w)
            o->changed = true;
        o->r = R(0, 0, 0, 0);
        return;
    }
    int cw = MIN(w, o->maxw), ch = MIN(h, o->maxh);
    for (int j = 0; j < ch; j++)
        for (int i = 0; i < cw; i++)
            o->px[j * o->maxw + i] = px[j * w + i];
    o->r = R(x, y, cw, ch);
    o->changed = true;
}

void gfx_overlay_set(const uint32_t *px, int w, int h, int x, int y) { overlay_set(&overlays[OV_BALLOON], px, w, h, x, y); }
void gfx_pet_set(const uint32_t *px, int w, int h, int x, int y) { overlay_set(&overlays[OV_PET], px, w, h, x, y); }
static void borrowed_set(struct overlay *o, uint32_t *px, rect_t r)
{
    if (!px) {
        overlay_set(o, NULL, 0, 0, 0, 0);
        return;
    }
    o->px = px, o->maxw = r.w, o->maxh = r.h, o->r = r;
    o->changed = true;
}
void gfx_menu_set(uint32_t *px, rect_t r) { borrowed_set(&overlays[OV_MENU], px, r); }
void gfx_say_set(uint32_t *px, rect_t r) { borrowed_set(&overlays[OV_SAY], px, r); }
void gfx_toast_set(uint32_t *px, rect_t r) { borrowed_set(&overlays[OV_TOAST], px, r); }
void gfx_switch_set(uint32_t *px, rect_t r) { borrowed_set(&overlays[OV_SWITCH], px, r); }
void gfx_fly_set(uint32_t *px, rect_t r) { borrowed_set(&overlays[OV_FLY], px, r); }

/* ---- soft shadows and see-through pixels (1.3) ---- */
static const uint8_t *sh_map;
static const int16_t *sh_lo, *sh_hi;
static bool sh_off;
void gfx_shadows_set(const uint8_t *map, const int16_t *lo, const int16_t *hi)
{
    bool irq = irq_is_on();                     /* (the pointer's thread) */
    irq_off();
    sh_map = map;
    sh_lo = lo;
    sh_hi = hi;
    if (irq)
        irq_on();
}

/* ---- snow and lights (1.5) ---- */
static const uint32_t *fr_map;
static const int16_t *fr_lo, *fr_hi;
#define FLAKES 48
static struct gfx_flake flakes[FLAKES];
static rect_t flakes_spoilt[2 * FLAKES];
static int nflakes, nspoilt;
void gfx_frost_set(const uint32_t *map, const int16_t *lo, const int16_t *hi)
{
    bool irq = irq_is_on();                     /* (the pointer's thread) */
    irq_off();
    fr_map = map;
    fr_lo = lo;
    fr_hi = hi;
    if (irq)
        irq_on();
}

static rect_t flake_rect(const struct gfx_flake *f) { return R(f->x - 2, f->y - 2, 5, 5); }
void gfx_flakes_set(const struct gfx_flake *f, int n)
{
    n = MIN(n, FLAKES);
    bool irq = irq_is_on();
    irq_off();
    if (nspoilt + nflakes + n > 2 * FLAKES) {           /* not shown since the last time: they are where they were then */
        for (int i = 0; i < nspoilt; i++)
            gfx_mark_dirty(flakes_spoilt[i]);
        nspoilt = 0;
    }
    for (int i = 0; i < nflakes; i++)
        flakes_spoilt[nspoilt++] = flake_rect(&flakes[i]);
    for (int i = 0; i < n; i++) {
        flakes[i] = f[i];
        if (nspoilt < 2 * FLAKES)
            flakes_spoilt[nspoilt++] = flake_rect(&f[i]);
    }
    nflakes = n;
    if (irq)
        irq_on();
}

static const uint8_t flake_px[3][5][5] = {
    { { 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0 }, { 0, 0, 220, 140, 0 }, { 0, 0, 140, 90, 0 }, { 0, 0, 0, 0, 0 } },
    { { 0, 0, 0, 0, 0 }, { 0, 110, 210, 110, 0 }, { 0, 210, 255, 210, 0 }, { 0, 110, 210, 110, 0 }, { 0, 0, 0, 0, 0 } },
    { { 0, 90, 170, 90, 0 }, { 90, 235, 255, 235, 90 }, { 170, 255, 255, 255, 170 }, { 90, 235, 255, 235, 90 }, { 0, 90, 170, 90, 0 } },
};

void gfx_shadows_show(bool on)
{
    if (sh_off == on) {
        sh_off = !on;
        gfx_mark_dirty(R(0, 0, screen.w, screen.h));
    }
}

/* three colours at once; a: 0..255 */
static inline uint32_t darker(uint32_t v, uint32_t a)
{
    a = 256 - a;
    return ((v & 0xff00ff) * a >> 8 & 0xff00ff) | ((v & 0xff00) * a >> 8 & 0xff00);
}

static inline uint32_t over_by(uint32_t under, uint32_t v)      /* v's top byte: how solid it is */
{
    uint32_t a = v >> 24;
    if (a == 255)
        return v & 0xffffff;
    uint32_t rest = darker(under, a);
    return rest + (((v & 0xff00ff) * a >> 8 & 0xff00ff) | ((v & 0xff00) * a >> 8 & 0xff00));
}

static uint32_t flake_at(int x, int y, uint32_t v)      /* v with the flakes there over it */
{
    for (int i = 0; i < nflakes; i++) {
        int k = x - flakes[i].x + 2, j = y - flakes[i].y + 2;
        if (k >= 0 && j >= 0 && k < 5 && j < 5 && flake_px[flakes[i].size][j][k])
            v = over_by(v, (uint32_t)flake_px[flakes[i].size][j][k] << 24 | 0xfcfcfc);
    }
    return v;
}

/* What is shown, when that is not what is being drawn in (1.9): a login screen, with the programs going on behind it. */
static const uint32_t *front;
static const uint32_t *shown_at(int x, int y) { const uint32_t *f = front; return (f ? f : screen.px) + y * screen.stride + x; }
void gfx_front(const uint32_t *px)
{
    bool had = present_lock();
    front = px;
    present_unlock(had);
    gfx_mark_dirty(R(0, 0, screen.w, screen.h));
}

void gfx_capture(rect_t r, uint32_t *out)
{
    for (int y = 0; y < r.h; y++)
        for (int x = 0; x < r.w; x++) {
            uint32_t v = __builtin_bswap32(*shown_at(r.x + x, r.y + y)) & 0xffffff;
            if (sh_map && !sh_off && r.x + x >= sh_lo[r.y + y] && r.x + x < sh_hi[r.y + y])
                v = darker(v, sh_map[(r.y + y) * screen.w + r.x + x]);
            if (!sh_off) {
                if (fr_map && r.x + x >= fr_lo[r.y + y] && r.x + x < fr_hi[r.y + y])
                    v = over_by(v, fr_map[(r.y + y) * screen.w + r.x + x]);
                v = flake_at(r.x + x, r.y + y, v);
            }
            for (int i = 0; i < NOV; i++) {
                const struct overlay *o = &overlays[i];
                int ox = r.x + x - o->r.x, oy = r.y + y - o->r.y;
                if (ox >= 0 && oy >= 0 && ox < o->r.w && oy < o->r.h && o->px[oy * o->maxw + ox] >> 24)
                    v = over_by(v, o->px[oy * o->maxw + ox]);
            }
            out[y * r.w + x] = v;
        }
}

/* Bringing the display up to date. Each line is put together here, with
 * what lies above the windows in its place, and only then written: the
 * display never shows a pointer or a pet rubbed out and drawn again
 * (0.90; before, it could be caught between the two). */
#define LINE_MAX 4096
static uint32_t line[LINE_MAX] __attribute__((aligned(8)));

typedef uint64_t __attribute__((may_alias)) two_px;     /* two at a time: boxes begin and end on even pixels (touch) */

static void line_from_back(const uint32_t *s, uint32_t *d, int n)      /* bytes x R G B -> what the display wants */
{
    const uint64_t rgb = 0x00ffffff00ffffffull;
    int i = 0;
    if (!((uintptr_t)s & 7))
        for (; i + 2 <= n; i += 2) {
            uint64_t v = *(const two_px *)(const void *)(s + i);
            if (screen.swap_rb) {
                v >>= 8;
            } else {
                v = __builtin_bswap64(v);
                v = v >> 32 | v << 32;
            }
            *(two_px *)(void *)(d + i) = v & rgb;
        }
    for (; i < n; i++) {
        uint32_t v = __builtin_bswap32(s[i]) & 0xffffff;
        d[i] = screen.swap_rb ? swap_rb(v) : v;
    }
}

static void line_over(const uint32_t *px, int stride, rect_t r, int x0, int x1, int y)
{
    if (y < r.y || y >= r.y + r.h)
        return;
    const uint32_t *from = px + (y - r.y) * stride;
    for (int x = MAX(x0, r.x); x < MIN(x1, r.x + r.w); x++) {
        uint32_t v = from[x - r.x];
        if (v >> 24) {
            uint32_t c = screen.swap_rb ? (v & 0xff000000u) | swap_rb(v & 0xffffff) : v;
            line[x - x0] = over_by(line[x - x0], c);
        }
    }
}

static void line_shadows(int x0, int x1, int y)
{
    if (!sh_map || sh_off)
        return;
    const uint8_t *m = sh_map + y * screen.w;
    for (int x = MAX(x0, sh_lo[y]), e = MIN(x1, sh_hi[y]); x < e; x++)
        if (m[x])
            line[x - x0] = darker(line[x - x0], m[x]);
}

static void line_frost(int x0, int x1, int y)
{
    if (sh_off)
        return;
    if (fr_map && fr_lo[y] < fr_hi[y])
        line_over(&fr_map[y * screen.w + fr_lo[y]], screen.w, R(fr_lo[y], y, fr_hi[y] - fr_lo[y], 1), x0, x1, y);
    for (int i = 0; i < nflakes; i++) {
        const struct gfx_flake *f = &flakes[i];
        if (y < f->y - 2 || y > f->y + 2 || f->x + 2 < x0 || f->x - 2 >= x1)
            continue;
        const uint8_t *a = flake_px[f->size][y - f->y + 2];
        for (int k = 0; k < 5; k++)
            if (a[k] && f->x - 2 + k >= x0 && f->x - 2 + k < x1)
                line[f->x - 2 + k - x0] = over_by(line[f->x - 2 + k - x0], (uint32_t)a[k] << 24 | 0xfcfcfc);    /* (the same either way round) */
    }
}

#define OUTLINES 512
static rect_t outlines[OUTLINES];
static int noutlines;
bool gfx_outline_set(const rect_t *r, int n)
{
    if (n > OUTLINES || !screen.mac_order)
        return false;
    for (int i = 0; i < noutlines; i++)
        gfx_mark_dirty(outlines[i]);
    bool had = present_lock();                  /* (the pointer's thread) */
    for (int i = 0; i < n; i++)
        outlines[i] = r[i];
    noutlines = n;
    present_unlock(had);
    for (int i = 0; i < n; i++)
        gfx_mark_dirty(r[i]);
    return true;
}

static void line_outlines(int x0, int x1, int y)
{
    for (int i = 0; i < noutlines; i++) {
        const rect_t *r = &outlines[i];
        if (y < r->y || y >= r->y + r->h)
            continue;
        for (int x = MAX(x0, r->x), e = MIN(x1, r->x + r->w); x < e; x++)
            if (!((x + y) & 1))
                line[x - x0] ^= 0xffffff;
    }
}

static void line_out(uint32_t *to, int n)
{
    int i = 0;
    if (!((uintptr_t)to & 7))
        for (; i + 2 <= n; i += 2)
            *(volatile two_px *)(void *)(to + i) = *(const two_px *)(const void *)(line + i);
    for (; i < n; i++)
        ((volatile uint32_t *)to)[i] = line[i];
}

/* Two places that nearly touch are done as one: a pointer that moves is
 * then gone from where it was and there where it is in one go. */
static int touch(struct box *t, int n, rect_t r)
{
    if (!clip_to(&r, 0, 0, screen.w, screen.h))
        return n;
    struct box b = { r.x & ~1, r.y, MIN((r.x + r.w + 1) & ~1, screen.w), r.y + r.h };
    for (int i = 0; i < n; i++) {
        struct box u = box_both(&t[i], &b);
        if (box_area(&u) <= box_area(&t[i]) + box_area(&b) + 1024) {
            t[i] = u;
            return n;
        }
    }
    t[n] = b;
    return n + 1;
}

/* The boxes, line by line. A move of the pointer that comes meanwhile
 * (cur_late: its thread found the display taken) is shown between two
 * lines and not at the end: a whole screen takes longer than a picture. */
static void present_pointer(void);
static rect_t boxes_out(const struct box *t, int n, const bool *over, rect_t cr, bool drawn)
{
    int fstride = (int)(fb.pitch / 4);
    for (int i = 0; i < n; i++) {
        int x0 = t[i].x0, x1 = MIN(t[i].x1, x0 + LINE_MAX);
        for (int y = t[i].y0; y < t[i].y1; y++) {
            if (drawn && __atomic_exchange_n(&cur_late, false, __ATOMIC_ACQUIRE)) {
                present_pointer();
                cr = cur_drawn;
            }
            line_from_back(shown_at(x0, y), line, x1 - x0);
            line_shadows(x0, x1, y);
            line_frost(x0, x1, y);
            for (int k = 0; k < NOV; k++)
                if (over[k])
                    line_over(overlays[k].px, overlays[k].maxw, overlays[k].r, x0, x1, y);
            line_outlines(x0, x1, y);
            if (cr.w)
                line_over(busy.on ? busy.px : cur_px, CUR_MAX, cr, x0, x1, y);
            line_out(&fb.pixels[y * fstride + x0], x1 - x0);
        }
    }
    return cr;
}

/* Where it is. Its thread is on another core: the mark is taken before the
 * place is read, so a move that comes just now is marked again and shown
 * next; without a mark it is where it was. */
static rect_t pointer_now(bool *changed)
{
    bool irq = irq_is_on();
    irq_off();
    *changed = __atomic_exchange_n(&cur_changed, false, __ATOMIC_SEQ_CST);
    rect_t cr = !*changed ? cur_drawn : cur_on ? cursor_rect() : R(0, 0, 0, 0);
    if (irq)
        irq_on();
    return cr;
}

static int pointer_boxes(struct box *t, rect_t cr, bool changed)
{
    int n = 0;
    if (changed && cur_drawn.w)
        n = touch(t, n, cur_drawn);
    if (cr.w && (changed || !cur_drawn.w))
        n = touch(t, n, cr);
    return n;
}

static void present_pointer(void)
{
    struct box t[2];
    bool over[NOV], changed;
    rect_t cr = pointer_now(&changed);
    int n = pointer_boxes(t, cr, changed);
    for (int i = 0; i < NOV; i++)
        over[i] = overlays[i].drawn.w && !overlays[i].changed;
    cur_drawn = boxes_out(t, n, over, cr, false);
    __asm__ volatile("dsb sy" ::: "memory");
}

/* The pointer, and what has been drawn since the last time. */
static void present_all(void)
{
    struct box t[BOXES + 2 + 2 * NOV + 2 * FLAKES];
    bool over[NOV], changed;
    rect_t cr = pointer_now(&changed);
    int n = pointer_boxes(t, cr, changed);
    for (int i = 0; i < NOV; i++) {
        struct overlay *o = &overlays[i];
        if (o->changed && o->drawn.w)
            n = touch(t, n, o->drawn);
        if (o->r.w && (o->changed || !o->drawn.w))
            n = touch(t, n, o->r);
        over[i] = o->r.w;
        o->drawn = o->r;
        o->changed = false;
    }
    for (int i = 0; i < nboxes; i++)
        n = touch(t, n, R(boxes[i].x0, boxes[i].y0, boxes[i].x1 - boxes[i].x0, boxes[i].y1 - boxes[i].y0));
    for (int i = 0; i < nspoilt; i++)
        n = touch(t, n, flakes_spoilt[i]);
    nspoilt = 0;
    cur_drawn = cr;                             /* (or there soon) */
    cur_drawn = boxes_out(t, n, over, cr, true);
    __asm__ volatile("dsb sy" ::: "memory");
    dirty_reset();
}

/* Is the display's memory there, and does it keep what is written? The
 * four corners get four values each and are put back. Then how long the
 * whole screen takes (for ninefold/log.txt). */
void gfx_check(void)
{
    if (!screen.mac_order)
        return;
    static const uint32_t with[4] = { 0x00ffffff, 0x00000000, 0x005aa53c, 0x00a55ac3 };
    int fstride = (int)(fb.pitch / 4), bad = 0;
    bool had = present_lock();
    for (int c = 0; c < 4; c++) {
        volatile uint32_t *p = &fb.pixels[(c & 2 ? screen.h - 1 : 0) * fstride + (c & 1 ? screen.w - 1 : 0)];
        uint32_t was = *p;
        for (int i = 0; i < 4; i++) {
            *p = with[i];
            __asm__ volatile("dsb sy" ::: "memory");
            bad += (*p & 0xffffff) != with[i];
        }
        *p = was;
    }
    present_unlock(had);
    if (fb.pitch < fb.width * 4 || (uint64_t)fb.pitch * fb.height > fb.size)
        bad += 100;
    dirty(0, 0, screen.w, screen.h);
    uint64_t t0 = timer_us();
    gfx_present();
    uint64_t us = MAX(timer_us() - t0, (uint64_t)1);
    kprintf("display: %s, whole screen in %lu us (%lu MB/s)\n", bad ? "MEMORY CHECK FAILED" : "memory checked", us,
            (uint64_t)screen.w * (uint64_t)screen.h * 4 / us);
}

static bool held;
void gfx_hold(bool on) { held = on; }
void gfx_present(void)
{
    if (held)
        return;
    if (!screen.mac_order) {
        dirty_reset();
        return;
    }
    bool had = present_lock();
    cur_late = false;
    present_all();
    for (;;) {
        if (__atomic_exchange_n(&cur_late, false, __ATOMIC_ACQUIRE))
            present_pointer();
        present_unlock(had);
        /* one that came just now, too late for that and too early for its own thread */
        if (!__atomic_load_n(&cur_late, __ATOMIC_SEQ_CST) || __atomic_exchange_n(&presenting, 1, __ATOMIC_SEQ_CST))
            break;
        had = true;
    }
}

/* What is under the pointer comes from the back buffer, where the program
 * at work may be half way through drawing: that is a few pixels, and they
 * are put right when it is done. */
bool gfx_cursor_busy(const uint32_t *px, int w, int h, int hotx, int hoty)
{
    if (!screen.mac_order || held || (px && cur_lent))
        return true;
    bool irq = irq_is_on();
    irq_off();                              /* (nobody waits for this while it is not running) */
    bool had = !__atomic_exchange_n(&presenting, 1, __ATOMIC_ACQUIRE);
    if (had) {
        busy.on = px != NULL;
        if (px) {
            busy.w = MIN(w, CUR_MAX);
            busy.h = MIN(h, CUR_MAX);
            for (int y = 0; y < busy.h; y++)
                for (int x = 0; x < busy.w; x++)
                    busy.px[y * CUR_MAX + x] = px[y * w + x];
            busy.hx = hotx;
            busy.hy = hoty;
        }
        cur_changed = true;
        present_pointer();
        present_unlock(had);
    }
    if (irq)
        irq_on();
    return had;
}

/* (Under the pointer, as above.) */
void gfx_cursor_live(int x, int y)
{
    bool irq = irq_is_on();
    irq_off();
    cur_x = x;
    cur_y = y;
    __atomic_store_n(&cur_changed, true, __ATOMIC_SEQ_CST);
    if (screen.mac_order) {
        bool mine = !__atomic_exchange_n(&presenting, 1, __ATOMIC_SEQ_CST);
        if (!mine) {                            /* whoever has it shows it (gfx_present) */
            __atomic_store_n(&cur_late, true, __ATOMIC_SEQ_CST);
            mine = !__atomic_exchange_n(&presenting, 1, __ATOMIC_SEQ_CST);      /* unless it was done before it was told */
        }
        if (mine) {
            present_pointer();
            present_unlock(true);
        }
    }
    if (irq)
        irq_on();
}

/* Pixel value stored in screen.px for colour c (0xRRGGBB). */
static inline uint32_t native(color_t c)
{
    if (screen.mac_order)
        return __builtin_bswap32(c & 0xffffff);         /* bytes: 00 RR GG BB */
    return screen.swap_rb ? swap_rb(c) : (c & 0xffffff);
}

static inline color_t from_native(uint32_t v)
{
    if (screen.mac_order)
        return __builtin_bswap32(v) & 0xffffff;
    return screen.swap_rb ? swap_rb(v) : (v & 0xffffff);
}

/* Drawing is limited to the clip rectangle (the whole screen by default). */
static int cx0, cy0, cx1 = 1 << 30, cy1 = 1 << 30;

void gfx_set_clip(rect_t r) { cx0 = r.x; cy0 = r.y; cx1 = r.x + r.w; cy1 = r.y + r.h; }
void gfx_clip_reset(void) { cx0 = cy0 = 0; cx1 = cy1 = 1 << 30; }

rect_t gfx_get_clip(void)
{
    int x0 = MAX(cx0, 0), y0 = MAX(cy0, 0), x1 = MIN(cx1, screen.w), y1 = MIN(cy1, screen.h);
    return R(x0, y0, MAX(0, x1 - x0), MAX(0, y1 - y0));
}


/* Drawing into a private 0x00RRGGBB buffer with the ordinary calls. */
static struct surface saved_screen;
static struct box saved_boxes[BOXES];
static int saved_n, saved_c[4];

void gfx_offscreen_begin(uint32_t *px, int w, int h)
{
    saved_screen = screen;
    memcpy(saved_boxes, boxes, sizeof boxes);
    saved_n = nboxes;
    saved_c[0] = cx0; saved_c[1] = cy0; saved_c[2] = cx1; saved_c[3] = cy1;
    screen = (struct surface){ px, w, h, w, false, false };
    gfx_clip_reset();
}

void gfx_offscreen_end(void)
{
    screen = saved_screen;
    memcpy(boxes, saved_boxes, sizeof boxes);
    nboxes = saved_n;
    cx0 = saved_c[0]; cy0 = saved_c[1]; cx1 = saved_c[2]; cy1 = saved_c[3];
}

static bool clip(rect_t *r)
{
    rect_t c = gfx_get_clip();
    return clip_to(r, c.x, c.y, c.x + c.w, c.y + c.h);
}

void gfx_pixel(int x, int y, color_t c)
{
    if ((unsigned)x < (unsigned)screen.w && (unsigned)y < (unsigned)screen.h &&
        x >= cx0 && x < cx1 && y >= cy0 && y < cy1) {
        screen.px[y * screen.stride + x] = native(c);
        dirty(x, y, x + 1, y + 1);
    }
}

color_t gfx_get_pixel(int x, int y)
{
    if ((unsigned)x < (unsigned)screen.w && (unsigned)y < (unsigned)screen.h)
        return from_native(screen.px[y * screen.stride + x]);
    return 0;
}

void gfx_fill(rect_t r, color_t c)
{
    if (!clip(&r))
        return;
    dirty(r.x, r.y, r.x + r.w, r.y + r.h);
    uint32_t v = native(c);
    for (int y = r.y; y < r.y + r.h; y++) {
        uint32_t *p = &screen.px[y * screen.stride + r.x];
        for (int x = 0; x < r.w; x++)
            p[x] = v;
    }
}

void gfx_hline(int x, int y, int w, color_t c) { gfx_fill(R(x, y, w, 1), c); }
void gfx_vline(int x, int y, int h, color_t c) { gfx_fill(R(x, y, 1, h), c); }

void gfx_frame(rect_t r, color_t c)
{
    gfx_hline(r.x, r.y, r.w, c);
    gfx_hline(r.x, r.y + r.h - 1, r.w, c);
    gfx_vline(r.x, r.y, r.h, c);
    gfx_vline(r.x + r.w - 1, r.y, r.h, c);
}

void gfx_bevel(rect_t r, color_t light, color_t dark)
{
    gfx_hline(r.x, r.y, r.w - 1, light);
    gfx_vline(r.x, r.y, r.h - 1, light);
    gfx_hline(r.x + 1, r.y + r.h - 1, r.w - 1, dark);
    gfx_vline(r.x + r.w - 1, r.y + 1, r.h - 1, dark);
}

void gfx_pattern(rect_t r, const uint8_t pat[8], color_t fg, color_t bg)
{
    if (!clip(&r))
        return;
    dirty(r.x, r.y, r.x + r.w, r.y + r.h);
    uint32_t f = native(fg), b = native(bg);
    for (int y = r.y; y < r.y + r.h; y++) {
        uint8_t row = pat[y & 7];
        uint32_t *p = &screen.px[y * screen.stride];
        for (int x = r.x; x < r.x + r.w; x++)
            p[x] = (row & (0x80 >> (x & 7))) ? f : b;
    }
}

static const struct gfx_font_ops *faces[GFX_NFACES];
static enum gfx_face cur_face;

void gfx_set_face(enum gfx_face face, const struct gfx_font_ops *ops) { faces[face] = ops; }

enum gfx_face gfx_select_face(enum gfx_face face)
{
    enum gfx_face old = cur_face;
    cur_face = face;
    return old;
}

uint32_t gfx_native_color(color_t c) { return native(c); }

void gfx_mark_dirty(rect_t r)
{
    if (clip_to(&r, 0, 0, screen.w, screen.h))
        dirty(r.x, r.y, r.x + r.w, r.y + r.h);
}

int gfx_font_height(void) { return faces[cur_face] ? faces[cur_face]->height : FONT_H; }

int gfx_text_width(const char *s)
{
    const struct gfx_font_ops *f = faces[cur_face];
    if (f)
        return f->width(f->ctx, s);
    int n = 0;
    while (*s++)
        n++;
    return n * FONT_W;
}

int gfx_text(int x, int y, const char *s, color_t c)
{
    const struct gfx_font_ops *f = faces[cur_face];
    if (f) {
        int base = y + GFX_BASELINE;
        int w = f->draw(f->ctx, x, base, s, native(c));
        gfx_mark_dirty(R(x - 2, base - f->ascent, w + 4, f->ascent + f->descent));
        return w;
    }
    int x0 = x;
    for (; *s; s++, x += FONT_W) {
        unsigned ch = (unsigned char)*s;
        if (ch < FONT_FIRST || ch > FONT_LAST)
            ch = '?';
        const uint8_t *g = font_data[ch - FONT_FIRST];
        for (int row = 0; row < FONT_H; row++) {
            uint8_t bits = g[row];
            for (int col = 0; bits && col < 8; col++, bits <<= 1)
                if (bits & 0x80)
                    gfx_pixel(x + col, y + row, c);
        }
    }
    return x - x0;
}

static int hexval(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return 0;
}

/* rows[0] is the palette: "Kxxxxxx Wxxxxxx ..." (char + 6 hex digits,
 * space separated); the image rows follow. */
void gfx_pixmap(int x, int y, const struct pixmap *pm)
{
    char keys[16];
    color_t cols[16];
    int n = 0;
    for (const char *p = pm->rows[0]; *p && n < 16;) {
        keys[n] = p[0];
        color_t c = 0;
        for (int i = 1; i <= 6; i++)
            c = (c << 4) | (color_t)hexval(p[i]);
        cols[n++] = c;
        p += 7;
        while (*p == ' ')
            p++;
    }
    for (int j = 0; j < pm->h; j++) {
        const char *row = pm->rows[j + 1];
        for (int i = 0; i < pm->w && row[i]; i++) {
            for (int k = 0; k < n; k++) {
                if (row[i] == keys[k]) {
                    gfx_pixel(x + i, y + j, cols[k]);
                    break;
                }
            }
        }
    }
}

void gfx_save(rect_t r, uint32_t *buf)
{
    for (int j = 0; j < r.h; j++)
        for (int i = 0; i < r.w; i++)
            *buf++ = gfx_get_pixel(r.x + i, r.y + j);
}

void gfx_restore(rect_t r, const uint32_t *buf)
{
    for (int j = 0; j < r.h; j++)
        for (int i = 0; i < r.w; i++)
            gfx_pixel(r.x + i, r.y + j, *buf++);
}

void gfx_blit(int x, int y, int w, int h, const uint32_t *src, int stride)
{
    rect_t r = R(x, y, w, h);
    if (!clip(&r))
        return;
    dirty(r.x, r.y, r.x + r.w, r.y + r.h);
    for (int j = r.y; j < r.y + r.h; j++) {
        const uint32_t *s = &src[(j - y) * stride + (r.x - x)];
        uint32_t *d = &screen.px[j * screen.stride + r.x];
        for (int i = 0; i < r.w; i++)
            d[i] = native(s[i]);
    }
}
