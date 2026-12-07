/* Software 2D rendering on the firmware framebuffer. Deliberately simple:
 * this is the seed of the future QuickDraw-compatible renderer. */
#include "gfx/gfx.h"
#include "gfx/font7x13b.h"
#include "fb.h"
#include "heap.h"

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

void gfx_present(void)
{
    if (!screen.mac_order || dx0 >= dx1 || dy0 >= dy1) {
        dirty_reset();
        return;
    }
    int fstride = (int)(fb.pitch / 4);
    int n = dx1 - dx0;
    for (int y = dy0; y < dy1; y++) {
        const uint32_t *s = &screen.px[y * screen.stride + dx0];
        volatile uint32_t *d = &fb.pixels[y * fstride + dx0];
        if (screen.swap_rb)
            for (int i = 0; i < n; i++)
                d[i] = swap_rb(__builtin_bswap32(s[i]) & 0xffffff);
        else
            for (int i = 0; i < n; i++)
                d[i] = __builtin_bswap32(s[i]) & 0xffffff;  /* bytes x R G B -> 0x00RRGGBB */
    }
    __asm__ volatile("dsb sy" ::: "memory");
    dirty_reset();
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

static bool clip(rect_t *r)
{
    if (r->x < 0) { r->w += r->x; r->x = 0; }
    if (r->y < 0) { r->h += r->y; r->y = 0; }
    if (r->x + r->w > screen.w) r->w = screen.w - r->x;
    if (r->y + r->h > screen.h) r->h = screen.h - r->y;
    return r->w > 0 && r->h > 0;
}

void gfx_pixel(int x, int y, color_t c)
{
    if ((unsigned)x < (unsigned)screen.w && (unsigned)y < (unsigned)screen.h) {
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
    if (clip(&r))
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
