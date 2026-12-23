/*
 * The Jukebox's top bar: its buttons, volume control, display and search
 * field, drawn pixel by pixel with smooth edges (each pixel is the mean
 * of 16 points) into one picture that is only made again when something
 * in it changes. Whole numbers only: places are in eighths of a pixel.
 * Pixels are 0x00RRGGBB. Original drawing.
 */
#include <stdint.h>
#include <stdbool.h>

#define CH_MAXW 1920
#define CH_H 70
#define CH_FOOT 26
enum { CH_NONE, CH_PREV, CH_PLAY, CH_NEXT, CH_VOL, CH_VIS };

struct chrome {
    int w;                              /* the bar's width */
    bool playing, vis_on, focus;
    int volume;                         /* 0 to 256 */
    int down;                           /* the button held, CH_ */
};
struct ch_box { int x0, y0, x1, y1; };  /* pixels */

static uint32_t *ch_px;
static int ch_stride, ch_w;

static uint32_t ch_mix(uint32_t a, uint32_t b, int t /* 0 to 256 */)
{
    uint32_t rb = ((a & 0xff00ff) * (uint32_t)(256 - t) + (b & 0xff00ff) * (uint32_t)t) >> 8;
    uint32_t g = ((a & 0x00ff00) * (uint32_t)(256 - t) + (b & 0x00ff00) * (uint32_t)t) >> 8;
    return (rb & 0xff00ff) | (g & 0x00ff00);
}

/* Is a point in the shape? a: the shape's own numbers. */
typedef bool (*ch_shape)(int x, int y, const int *a);

static bool ch_disc(int x, int y, const int *a)          /* centre, radius */
{
    int dx = x - a[0], dy = y - a[1];
    return dx * dx + dy * dy <= a[2] * a[2];
}

static bool ch_ring(int x, int y, const int *a)          /* centre, outer and inner radius */
{
    int dx = x - a[0], dy = y - a[1], d = dx * dx + dy * dy;
    return d <= a[2] * a[2] && d >= a[3] * a[3];
}

static bool ch_round(int x, int y, const int *a)         /* left, top, right, bottom, corner radius */
{
    if (x < a[0] || x > a[2] || y < a[1] || y > a[3])
        return false;
    int r = a[4], dx = x < a[0] + r ? a[0] + r - x : x > a[2] - r ? x - (a[2] - r) : 0;
    int dy = y < a[1] + r ? a[1] + r - y : y > a[3] - r ? y - (a[3] - r) : 0;
    return dx * dx + dy * dy <= r * r;
}

static bool ch_tri(int x, int y, const int *a)           /* base x, middle y, point x, half the base */
{
    int len = a[2] - a[0], t = x - a[0];
    if (len < 0) {
        len = -len;
        t = -t;
    }
    int dy = y < a[1] ? a[1] - y : y - a[1];
    return t >= 0 && t <= len && dy * len <= (len - t) * a[3];
}

static bool ch_waves(int x, int y, const int *a)         /* centre, inner radius, thickness; to the right, 90 degrees */
{
    int dx = x - a[0], dy = y - a[1], d = dx * dx + dy * dy;
    return dx > 0 && (dy < 0 ? -dy : dy) <= dx && d >= a[2] * a[2] && d <= (a[2] + a[3]) * (a[2] + a[3]);
}

static bool ch_handle(int x, int y, const int *a)        /* a slanted stroke down to the right: start, length, half width */
{
    int u = (x - a[0]) + (y - a[1]), v = (x - a[0]) - (y - a[1]);
    return u >= 0 && u <= a[2] && (v < 0 ? -v : v) <= a[3];
}

/* Fill the shape inside box b, with a colour that goes from c0 at the
 * box's top to c1 at its bottom; alpha 0 to 256. */
static void ch_fill(struct ch_box b, ch_shape in, const int *a, uint32_t c0, uint32_t c1, int alpha)
{
    int h = b.y1 - b.y0;
    for (int y = b.y0 < 0 ? 0 : b.y0; y < b.y1 && y < CH_H; y++) {
        uint32_t c = ch_mix(c0, c1, h > 1 ? (y - b.y0) * 256 / (h - 1) : 0);
        uint32_t *row = ch_px + y * ch_stride;
        for (int x = b.x0 < 0 ? 0 : b.x0; x < b.x1 && x < ch_w; x++) {
            int n = 0;
            for (int s = 0; s < 16; s++)
                n += in(x * 8 + (s & 3) * 2 + 1, y * 8 + (s >> 2) * 2 + 1, a);
            if (n)
                row[x] = ch_mix(row[x], c, n * alpha / 16);
        }
    }
}

static void ch_circle(int cx, int cy, int r, uint32_t c0, uint32_t c1, int alpha)       /* eighths */
{
    int a[3] = { cx, cy, r };
    ch_fill((struct ch_box){ (cx - r) / 8, (cy - r) / 8, (cx + r) / 8 + 1, (cy + r) / 8 + 1 }, ch_disc, a, c0, c1, alpha);
}

static void ch_rrect(int x0, int y0, int x1, int y1, int r, uint32_t c0, uint32_t c1, int alpha)
{
    int a[5] = { x0, y0, x1, y1, r };
    ch_fill((struct ch_box){ x0 / 8, y0 / 8, (x1 + 7) / 8, (y1 + 7) / 8 }, ch_round, a, c0, c1, alpha);
}

/* A round glass button of radius r pixels in the middle of (cx, cy). */
static void ch_button(int cx, int cy, int r, bool down, bool lit)
{
    cx *= 8, cy *= 8, r *= 8;
    ch_circle(cx, cy + 12, r + 4, 0x70747f, 0x70747f, 40);              /* its shadow, soft */
    ch_circle(cx, cy + 7, r + 2, 0x70747f, 0x70747f, 60);
    ch_circle(cx, cy + 9, r, 0xffffff, 0xffffff, 150);                  /* the light on the bar's edge under it */
    ch_circle(cx, cy, r, 0x8d919d, 0x5f636f, 256);                      /* the rim */
    if (down) {
        ch_circle(cx, cy, r - 9, 0x9ea4b2, 0xd4d8e2, 256);
        ch_circle(cx, cy + 5, r - 14, 0xb4bac8, 0xe0e4ec, 256);
        return;
    }
    ch_circle(cx, cy, r - 9, 0xffffff, lit ? 0x9fc0f4 : 0xc3c7d2, 256); /* the glass */
    ch_circle(cx, cy + 3, r - 17, lit ? 0xd3e3fc : 0xe9ebf1, lit ? 0xb4d0fa : 0xd9dce4, 256);
    /* the shine on its upper half, brightest at the top */
    int a[3] = { cx, cy - r / 8, r - 20 };
    ch_fill((struct ch_box){ (cx - r) / 8, (cy - r) / 8 + 2, (cx + r) / 8 + 1, cy / 8 }, ch_disc, a, 0xffffff,
            lit ? 0xdfeafd : 0xf1f3f7, 220);
}

/* The sign on a button, with a light edge below as if cut into it. */
static void ch_sign(int what, int cx, int cy, bool playing, uint32_t ink0, uint32_t ink1, int off, int alpha)
{
    cx *= 8;
    cy = cy * 8 + off;
    struct ch_box b = { cx / 8 - 12, (cy - 72) / 8, cx / 8 + 13, (cy + 72) / 8 + 1 };
#define TRI(x0, x1, h) do { int a[4] = { cx + (x0), cy, cx + (x1), h }; ch_fill(b, ch_tri, a, ink0, ink1, alpha); } while (0)
#define BAR(x0, x1, y0, y1, r) do { int a[5] = { cx + (x0), cy + (y0), cx + (x1), cy + (y1), r }; ch_fill(b, ch_round, a, ink0, ink1, alpha); } while (0)
    if (what == CH_PLAY && playing) {
        BAR(-50, -14, -62, 62, 8);
        BAR(14, 50, -62, 62, 8);
    } else if (what == CH_PLAY) {
        TRI(-42, 74, 68);
    } else if (what == CH_PREV) {
        BAR(-70, -54, -42, 42, 4);
        TRI(4, -54, 44);
        TRI(60, 2, 44);
    } else if (what == CH_NEXT) {
        BAR(54, 70, -42, 42, 4);
        TRI(-4, 54, 44);
        TRI(-60, -2, 44);
    } else {                                    /* bars that dance */
        static const int8_t tall[5] = { 34, 74, 52, 92, 42 };
        for (int i = 0; i < 5; i++)
            BAR(-60 + i * 25, -42 + i * 25, 46 - tall[i], 46, 5);
    }
#undef TRI
#undef BAR
}

static void ch_key(int what, int cx, int cy, int r, const struct chrome *c, bool lit)
{
    bool down = c->down == what;
    int by = down ? 5 : 0;
    ch_button(cx, cy, r, down, lit);
    ch_sign(what, cx, cy, c->playing, 0xffffff, 0xffffff, 8 + by, 170);
    ch_sign(what, cx, cy, c->playing, down || lit ? 0x2d56a8 : 0x4a4f5c, down || lit ? 0x17336e : 0x1d2028, by, 256);
}

/* The whole bar, into px (0x00RRGGBB, stride pixels a row). */
static void chrome_draw(uint32_t *px, int stride, const struct chrome *c)
{
    ch_px = px;
    ch_stride = stride;
    ch_w = c->w;
    for (int y = 0; y < CH_H; y++) {
        uint32_t v = y == 0 ? 0xffffff : y == CH_H - 1 ? 0x7f828d : y == CH_H - 2 ? 0xb9bbc4 : ch_mix(0xf6f6f8, 0xc6c8d1, y * 256 / CH_H);
        for (int x = 0; x < c->w; x++)
            px[y * stride + x] = v;
    }
    ch_key(CH_PREV, 30, 35, 15, c, false);
    ch_key(CH_NEXT, 116, 35, 15, c, false);
    ch_key(CH_PLAY, 73, 35, 20, c, false);
    ch_key(CH_VIS, c->w - 31, 35, 15, c, c->vis_on);

    /* the volume: a speaker, a groove and a knob */
    for (int pass = 0; pass < 2; pass++) {      /* the light edge, then the ink */
        int o = pass ? 0 : 8, al = pass ? 256 : 170;
        uint32_t k0 = pass ? 0x565b68 : 0xffffff, k1 = pass ? 0x2b2e38 : 0xffffff;
        ch_rrect(139 * 8 + 2, 32 * 8 + o, 143 * 8, 38 * 8 + o, 6, k0, k1, al);
        int t[4] = { 147 * 8, 35 * 8 + o, 139 * 8, 46 };
        ch_fill((struct ch_box){ 141, 28, 148, 43 }, ch_tri, t, k0, k1, al);
        for (int i = 0; i < 2; i++)
            if (c->volume > (i ? 128 : 0)) {
                int w[4] = { 146 * 8, 35 * 8 + o, 22 + i * 24, 9 };
                ch_fill((struct ch_box){ 147, 26, 155, 45 }, ch_waves, w, k0, k1, al);
            }
    }
    int l = 158, r = 236, kx = (l + 4) * 8 + (r - l - 8) * 8 * c->volume / 256;
    ch_rrect(l * 8, 33 * 8, r * 8, 39 * 8, 24, 0xffffff, 0xffffff, 150);
    ch_rrect(l * 8, 32 * 8, r * 8, 38 * 8, 24, 0x7d818d, 0xa9adb8, 256);
    ch_rrect(l * 8 + 7, 32 * 8 + 8, r * 8 - 7, 38 * 8 - 6, 17, 0xa4a8b4, 0xc9ccd5, 256);
    if (c->volume > 6)
        ch_rrect(l * 8 + 7, 32 * 8 + 8, kx, 38 * 8 - 6, 17, 0x3f6fce, 0x86b0f2, 256);
    ch_circle(kx, 35 * 8 + 12, 62, 0x60646f, 0x60646f, 70);
    ch_circle(kx, 35 * 8, 60, 0x868a96, 0x595d69, 256);
    ch_circle(kx, 35 * 8, 52, 0xffffff, c->down == CH_VOL ? 0x9fc0f4 : 0xbfc3ce, 256);
    ch_circle(kx, 35 * 8 + 3, 34, 0xe3e6ec, 0xf8f9fb, 256);

    /* the display: a pane of pale glass let into the bar */
    int x0 = 254 * 8, x1 = (c->w - 236) * 8, y0 = 8 * 8, y1 = 62 * 8;
    if (x1 > x0 + 200) {
        ch_rrect(x0, y0 + 10, x1, y1 + 10, 66, 0xffffff, 0xffffff, 190);
        ch_rrect(x0, y0, x1, y1, 66, 0x5f6456, 0x9a9f8c, 256);
        ch_rrect(x0 + 8, y0 + 8, x1 - 8, y1 - 8, 58, 0xc3c9b0, 0xe6ebd3, 256);          /* a shadow at its top edge */
        ch_rrect(x0 + 8, y0 + 18, x1 - 8, y1 - 8, 58, 0xdfe4cd, 0xe6ebd3, 256);
        ch_rrect(x0 + 8, y0 + 30, x1 - 8, y1 - 8, 58, 0xf2f5e6, 0xdde3c8, 256);
    }

    /* the search field */
    int sx0 = (c->w - 222) * 8, sx1 = (c->w - 58) * 8;
    if (c->focus) {
        ch_rrect(sx0 - 22, 25 * 8 - 22, sx1 + 22, 45 * 8 + 22, 102, 0x6f9bea, 0x6f9bea, 90);
        ch_rrect(sx0 - 12, 25 * 8 - 12, sx1 + 12, 45 * 8 + 12, 92, 0x5b8ae4, 0x5b8ae4, 190);
    } else {
        ch_rrect(sx0, 25 * 8 + 9, sx1, 45 * 8 + 9, 80, 0xffffff, 0xffffff, 190);
    }
    ch_rrect(sx0, 25 * 8, sx1, 45 * 8, 80, 0x71757f, 0xa6aab4, 256);
    ch_rrect(sx0 + 8, 25 * 8 + 8, sx1 - 8, 45 * 8 - 8, 72, 0xdcdfe6, 0xffffff, 256);
    ch_rrect(sx0 + 8, 25 * 8 + 18, sx1 - 8, 45 * 8 - 8, 66, 0xffffff, 0xffffff, 256);
    int ring[4] = { sx0 + 100, 34 * 8, 34, 23 }, hd[4] = { sx0 + 122, 34 * 8 + 22, 62, 9 };
    ch_fill((struct ch_box){ sx0 / 8 + 7, 28, sx0 / 8 + 18, 40 }, ch_ring, ring, 0x6d727e, 0x6d727e, 256);
    ch_fill((struct ch_box){ sx0 / 8 + 14, 35, sx0 / 8 + 21, 42 }, ch_handle, hd, 0x6d727e, 0x6d727e, 256);
}

/* The bottom bar with its three small buttons (r_newpl and the others in
 * jukebox.c); what they say is written over it. */
static void chrome_foot(uint32_t *px, int stride, int w, bool shuffle, bool repeat)
{
    ch_px = px;
    ch_stride = stride;
    ch_w = w;
    for (int y = 0; y < CH_FOOT; y++) {
        uint32_t v = y == 0 ? 0x8a8c96 : y == 1 ? 0xf8f8fa : ch_mix(0xe8e9ee, 0xc4c6ce, y * 256 / CH_FOOT);
        for (int x = 0; x < w; x++)
            px[y * stride + x] = v;
    }
    static const int16_t at[3][2] = { { 8, 30 }, { 36, 96 }, { 102, 162 } };
    for (int i = 0; i < 3; i++) {
        bool on = i == 1 ? shuffle : i == 2 && repeat;
        int x0 = at[i][0] * 8, x1 = at[i][1] * 8, y0 = 4 * 8, y1 = 22 * 8;
        ch_rrect(x0, y0 + 9, x1, y1 + 9, 72, 0xffffff, 0xffffff, 170);
        ch_rrect(x0, y0, x1, y1, 72, on ? 0x2c4f98 : 0x8d919d, on ? 0x24437f : 0x6a6e7a, 256);
        ch_rrect(x0 + 8, y0 + 8, x1 - 8, y1 - 8, 64, on ? 0x4a78d2 : 0xffffff, on ? 0x86aef0 : 0xd6d9e1, 256);
        if (!on)
            ch_rrect(x0 + 10, y0 + 9, x1 - 10, y0 + 64, 52, 0xffffff, 0xf4f5f8, 200);
    }
}
