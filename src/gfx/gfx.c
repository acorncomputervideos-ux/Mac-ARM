/* Software 2D rendering on the firmware framebuffer. Deliberately simple:
 * this is the seed of the future QuickDraw-compatible renderer. */
#include "gfx/gfx.h"
#include "kprintf.h"
#include "gfx/font7x13b.h"
#include "fb.h"
#include "heap.h"
#include "percpu.h"

struct surface screen;

static inline uint32_t swap_rb(uint32_t c)
{
    return ((c & 0xff) << 16) | (c & 0xff00) | ((c >> 16) & 0xff);
}

/* Dirty rectangle, as inclusive-exclusive bounds. */
static int dx0, dy0, dx1, dy1;

static inline void dirty(int x0, int y0, int x1, int y1)
{
    if (x0 < dx0) dx0 = x0;
    if (y0 < dy0) dy0 = y0;
    if (x1 > dx1) dx1 = x1;
    if (y1 > dy1) dy1 = y1;
}

static bool clip_to(rect_t *r, int x0, int y0, int x1, int y1)
{
    int l = MAX(r->x, x0), t = MAX(r->y, y0), rr = MIN(r->x + r->w, x1), b = MIN(r->y + r->h, y1);
    *r = R(l, t, rr - l, b - t);
    return r->w > 0 && r->h > 0;
}

static void dirty_reset(void)
{
    dx0 = screen.w; dy0 = screen.h; dx1 = 0; dy1 = 0;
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

/* Convert part of the back buffer into the framebuffer. */
static void convert(int x0, int y0, int x1, int y1)
{
    int fstride = (int)(fb.pitch / 4);
    int n = x1 - x0;
    for (int y = y0; y < y1; y++) {
        const uint32_t *s = &screen.px[y * screen.stride + x0];
        volatile uint32_t *d = &fb.pixels[y * fstride + x0];
        if (screen.swap_rb)
            for (int i = 0; i < n; i++)
                d[i] = swap_rb(__builtin_bswap32(s[i]) & 0xffffff);
        else
            for (int i = 0; i < n; i++)
                d[i] = __builtin_bswap32(s[i]) & 0xffffff;  /* bytes x R G B -> 0x00RRGGBB */
    }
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
static int presenting;
static bool present_lock(void)
{
    for (int i = 0; i < 20000000; i++) {
        if (!__atomic_exchange_n(&presenting, 1, __ATOMIC_ACQUIRE))
            return true;
        __asm__ volatile("yield");
    }
    return false;
}
static void present_unlock(bool had)
{
    if (had)
        __atomic_store_n(&presenting, 0, __ATOMIC_RELEASE);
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

static void draw_cursor(rect_t r)
{
    int fstride = (int)(fb.pitch / 4);
    rect_t c = r;
    const uint32_t *from = busy.on ? busy.px : cur_px;
    if (!clip_to(&c, 0, 0, screen.w, screen.h))
        return;
    for (int y = c.y; y < c.y + c.h; y++)
        for (int x = c.x; x < c.x + c.w; x++) {
            uint32_t v = from[(y - r.y) * CUR_MAX + (x - r.x)];
            if (v >> 24)
                fb.pixels[y * fstride + x] = screen.swap_rb ? swap_rb(v & 0xffffff) : (v & 0xffffff);
        }
}

/* Overlays above the windows and under the pointer: like the pointer,
 * never in the back buffer. In drawing order: the desktop pet (0.80),
 * then help balloons (0.72). */
#define OV_MAXW 420
#define OV_MAXH 220
#define PET_MAXW 80
#define PET_MAXH 72
static uint32_t ov_px[OV_MAXW * OV_MAXH];      /* 0xffRRGGBB opaque, 0 transparent */
static uint32_t pet_px[PET_MAXW * PET_MAXH];
static struct overlay { uint32_t *px; int maxw, maxh; rect_t r, drawn; bool changed; } overlays[2] = {
    { pet_px, PET_MAXW, PET_MAXH, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, false },
    { ov_px, OV_MAXW, OV_MAXH, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, false },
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

void gfx_overlay_set(const uint32_t *px, int w, int h, int x, int y) { overlay_set(&overlays[1], px, w, h, x, y); }
void gfx_pet_set(const uint32_t *px, int w, int h, int x, int y) { overlay_set(&overlays[0], px, w, h, x, y); }

static void draw_overlay(const struct overlay *o)
{
    int fstride = (int)(fb.pitch / 4);
    rect_t c = o->r;
    if (!clip_to(&c, 0, 0, screen.w, screen.h))
        return;
    for (int y = c.y; y < c.y + c.h; y++)
        for (int x = c.x; x < c.x + c.w; x++) {
            uint32_t v = o->px[(y - o->r.y) * o->maxw + (x - o->r.x)];
            if (v >> 24)
                fb.pixels[y * fstride + x] = screen.swap_rb ? swap_rb(v & 0xffffff) : (v & 0xffffff);
        }
}

void gfx_capture(rect_t r, uint32_t *out)
{
    for (int y = 0; y < r.h; y++)
        for (int x = 0; x < r.w; x++) {
            uint32_t v = __builtin_bswap32(screen.px[(r.y + y) * screen.stride + r.x + x]) & 0xffffff;
            for (int i = 0; i < 2; i++) {
                const struct overlay *o = &overlays[i];
                int ox = r.x + x - o->r.x, oy = r.y + y - o->r.y;
                if (ox >= 0 && oy >= 0 && ox < o->r.w && oy < o->r.h && o->px[oy * o->maxw + ox] >> 24)
                    v = o->px[oy * o->maxw + ox] & 0xffffff;
            }
            out[y * r.w + x] = v;
        }
}

static bool overlaps(rect_t a, int x0, int y0, int x1, int y1)
{
    return a.w > 0 && a.x < x1 && x0 < a.x + a.w && a.y < y1 && y0 < a.y + a.h;
}

/* drawn: also what has been drawn since the last time, not just the pointer */
static void present(bool drawn)
{
    /* Everything put on the display goes in `touched`; what lies above any
     * of it is drawn again, from the bottom up. */
    rect_t touched[6];
    int n = 0;
    if (cur_changed && cur_drawn.w) {           /* take the old pointer away */
        touched[n++] = cur_drawn;
        cur_drawn = R(0, 0, 0, 0);
    }
    for (int i = 0; i < 2 && drawn; i++)
        if (overlays[i].changed && overlays[i].drawn.w) {
            touched[n++] = overlays[i].drawn;
            overlays[i].drawn = R(0, 0, 0, 0);
        }
    if (drawn && dx0 < dx1 && dy0 < dy1)
        touched[n++] = R(dx0, dy0, dx1 - dx0, dy1 - dy0);
    for (int i = 0; i < n; i++) {
        rect_t c = touched[i];
        if (clip_to(&c, 0, 0, screen.w, screen.h))
            convert(c.x, c.y, c.x + c.w, c.y + c.h);
    }
    for (int i = 0; i < 2; i++) {
        struct overlay *o = &overlays[i];
        bool again = drawn && (o->changed || !o->drawn.w);
        for (int k = 0; k < n && !again; k++)
            again = overlaps(o->r, touched[k].x, touched[k].y, touched[k].x + touched[k].w, touched[k].y + touched[k].h);
        if (o->r.w && again && (drawn || (o->drawn.w && !o->changed))) {
            draw_overlay(o);
            o->drawn = o->r;
            touched[n++] = o->r;
        }
        if (drawn)
            o->changed = false;
    }
    rect_t cr = cursor_rect();
    bool again = cur_changed || !cur_drawn.w;
    for (int k = 0; k < n && !again; k++)
        again = overlaps(cr, touched[k].x, touched[k].y, touched[k].x + touched[k].w, touched[k].y + touched[k].h);
    if (cur_on && cr.w && again) {
        draw_cursor(cr);
        cur_drawn = cr;
    }
    cur_changed = false;
    __asm__ volatile("dsb sy" ::: "memory");
    if (drawn)
        dirty_reset();
}

void gfx_present(void)
{
    if (!screen.mac_order) {
        dirty_reset();
        return;
    }
    bool had = present_lock();
    present(true);
    present_unlock(had);
}

/* What is under the pointer comes from the back buffer, where the program
 * at work may be half way through drawing: that is a few pixels, and they
 * are put right when it is done. */
bool gfx_cursor_busy(const uint32_t *px, int w, int h, int hotx, int hoty)
{
    if (!screen.mac_order || (px && cur_lent))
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
        present(false);
        present_unlock(had);
    }
    if (irq)
        irq_on();
    return had;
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
static int saved_d[4], saved_c[4];

void gfx_offscreen_begin(uint32_t *px, int w, int h)
{
    saved_screen = screen;
    saved_d[0] = dx0; saved_d[1] = dy0; saved_d[2] = dx1; saved_d[3] = dy1;
    saved_c[0] = cx0; saved_c[1] = cy0; saved_c[2] = cx1; saved_c[3] = cy1;
    screen = (struct surface){ px, w, h, w, false, false };
    gfx_clip_reset();
}

void gfx_offscreen_end(void)
{
    screen = saved_screen;
    dx0 = saved_d[0]; dy0 = saved_d[1]; dx1 = saved_d[2]; dy1 = saved_d[3];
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
