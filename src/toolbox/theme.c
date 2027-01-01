/*
 * Appearance themes (original; see theme.h). The colours are Ninefold's
 * own choices.
 */
#include "toolbox/theme.h"
#include "toolbox/quickdraw.h"
#include "kprintf.h"

/* The dressed themes (1.2; tailored again in 1.3: quiet materials, smooth
 * edges, and a title that is easy to read before anything else) */
static const struct dress deco = {
    CLOTH_DECO, { 0x34323a, 0x121115 }, 0xd8b25a, 0xf6e2a8, 0x08080a, 0xb8923e, { 0x2c2a31, 0x141317 }, 0xf4e0a8,
    { 0x24786f, 0x14544d }, 0xd0a63c, 0xd8ae48, false };
static const struct dress neon = {
    CLOTH_NEON, { 0x36206e, 0x170c36 }, 0xe0409c, 0xffffff, 0x0e0722, 0x3ce0f4, { 0x2a1a56, 0x160c30 }, 0xf2e6ff,
    { 0xc63aa6, 0x8a2492 }, 0xe0409c, 0x34c8e0, false };
static const struct dress walnut = {
    CLOTH_GRAIN, { 0x8a5a34, 0x5a3519 }, 0x3a1e0a, 0xfff2d8, 0x25130a, 0xc9a452, { 0x7c5130, 0x553219 }, 0xfceed0,
    { 0x94592c, 0x6a3a16 }, 0xc8923a, 0xd2a04c, false };
static const struct dress terrace = {
    CLOTH_STRIPES, { 0xffffff, 0xdfe1e6 }, 0x17171c, 0x101014, 0x26262c, 0x8a8c94, { 0xffffff, 0xe6e7ea }, 0x101014,
    { 0x3e3e47, 0x1e1e24 }, 0x2f9a48, 0xb8bcc6, false };
static const struct dress blossom = {
    CLOTH_PETALS, { 0xfff1f5, 0xf7cad8 }, 0xffffff, 0x5c1c36, 0xb06a84, 0xe49ab2, { 0xfffafc, 0xfbe4ec }, 0x4a1a2c,
    { 0xce5480, 0xb23c66 }, 0xe8709a, 0xec7ea4, false };
static const struct dress edwin = {
    CLOTH_SATIN, { 0x3c3c46, 0x1b1b21 }, 0xffffff, 0xf8f8f4, 0x08080b, 0x5a5a68, { 0x32323b, 0x1c1c22 }, 0xf8f8f4,
    { 0x54546a, 0x38384a }, 0xe0b83c, 0xe0b83c, true };
static const struct dress frost = {
    CLOTH_SATIN, { 0xffffff, 0xe6ebf3 }, 0xffffff, 0x2a3142, 0x8a94a8, 0xc6cedc, { 0xffffff, 0xf0f3f8 }, 0x1c2230,
    { 0x3f7ce4, 0x2a62cc }, 0x4a90f8, 0xa8b8d0, false };
static const struct dress yule = {
    CLOTH_RIBBON, { 0xb8283a, 0x86121f }, 0xffffff, 0xfff4e0, 0x3c0810, 0xd6b25c, { 0x1c6c40, 0x0f4628 }, 0xfff6e0,
    { 0xc03040, 0x94182a }, 0x2c9450, 0xd8ac50, false };

static const struct theme themes[] = {
    /*  name        plat      light     dark      track     pressed   hilite    fill      text      picture */
    { "Platinum", 0xdddddd, 0xeeeeee, 0x999999, 0xbbbbbb, 0x666666, 0x3355cc, 0x5577cc, 0xccccff, "Ninefold", LOOK_PLATINUM },
    { "Porcelain", 0xf5f5fb, 0xfbfbfe, 0xc6c8dc, 0xe6e7f1, 0x4536b8, 0x5b4be0, 0x6657e6, 0xd8d3ff, "Porcelain", LOOK_PORCELAIN },
    { "Nocturne",  0xf5f5fb, 0xfbfbfe, 0xc6c8dc, 0xe6e7f1, 0x6a2fd0, 0x7a3fe8, 0x8a50f0, 0xd6c4ff, "Nocturne", LOOK_PORCELAIN, NULL, true },
    { "Glass",    0xf0f1f3, 0xf9fafb, 0xa9adb6, 0xe4e6ea, 0x2a66c4, THEME_GLASS_BLUE, 0x3b8cf2, 0xb5d5ff, "Blue Current", LOOK_GLASS },
    { "Graphite", 0xeff0f2, 0xf8f9fa, 0xa8acb4, 0xe3e5e9, 0x56616f, 0x66738a, 0x8293ab, 0xd2dae6, "Silver Current", LOOK_GLASS },
    { "Sage",     0xeef2ec, 0xf8faf7, 0xa4b0a0, 0xe0e7dd, 0x3a6e44, 0x3c7d4c, 0x58ae6c, 0xcfe6d2, "Autumn Woodland", LOOK_GLASS },
    { "Sand",     0xf4f0e8, 0xfbf9f4, 0xb4aa98, 0xe9e2d5, 0x8e5220, 0xac5e28, 0xe08a3c, 0xf5dcc0, "Desert Light", LOOK_GLASS },
    { "Lavender", 0xf1eff6, 0xf9f8fc, 0xaca6bc, 0xe4e0ee, 0x5a3e9c, 0x6c4cb8, 0x9670e8, 0xddd2f5, "Lavender Flow", LOOK_GLASS },
    { "Ocean",    0xedf2f5, 0xf7fafb, 0xa0aeb8, 0xdde6ec, 0x1c6680, 0x1f7a98, 0x34aacc, 0xc8e4ee, "Glass Tides", LOOK_GLASS },
    { "Dusk",     0xf3eff4, 0xfaf8fb, 0xb0a6b4, 0xe8e0ea, 0x7c4674, 0x95558c, 0xcc72ba, 0xeed4ea, "Coastal Dusk", LOOK_GLASS },
    { "Mist",     0xeff0f6, 0xf8f9fc, 0xa6a9bc, 0xe0e3ee, 0x44549c, 0x4f64c0, 0x7088ea, 0xd3d9f5, "Mountain Mist", LOOK_GLASS },
    { "Aurora",   0xecf2f0, 0xf7faf9, 0x9eb0ab, 0xdce7e4, 0x146e5c, 0x168068, 0x2cb890, 0xc6ece2, "Aurora Night", LOOK_GLASS },
    { "Midnight", 0xeceff4, 0xf7f8fb, 0x9ca4b2, 0xdde2ea, 0x1c3870, 0x24498c, 0x4674cc, 0xc7d3ea, "Midnight Water", LOOK_GLASS },
    { "Seven",         0xffffff, 0xeeeeee, 0xaaaaaa, 0xdddddd, 0x000000, 0x000000, 0x444444, 0xccccff, "#a9a9b4", LOOK_SEVEN },
    { "Black & White", 0xffffff, 0xffffff, 0x000000, 0xffffff, 0x000000, 0x000000, 0x000000, 0xc8c8c8, "#aaaaaa", LOOK_MONO },
    { "Slab",          0xaeb2ba, 0xc4c8ce, 0x5c6068, 0x868a92, 0x70757e, 0x22242a, 0x3a4664, 0xccd2de, "=4a5670", LOOK_SLAB },
    { "Deco",      0xece6d8, 0xf7f2e7, 0xa39a84, 0xd3cab5, 0x3a3428, 0x17564f, 0xc09a3c, 0xf2dfae, "Deco Sunburst", LOOK_DRESS, &deco },
    { "Neon",      0xe6e0f2, 0xf3effb, 0x9488b4, 0xcbc2e2, 0x5a2a8c, 0x9c2898, 0xe0409c, 0xf7c6ea, "Neon Sunset", LOOK_DRESS, &neon },
    { "Walnut",    0xe8dfd0, 0xf4eee3, 0xa3937a, 0xcdbfa8, 0x5c4326, 0x80481c, 0xc09040, 0xf2d9b0, "Walnut Boards", LOOK_DRESS, &walnut },
    { "Terrace",   0xe0e1e4, 0xf0f1f3, 0x94969c, 0xc2c4c9, 0x3a3a42, 0x202026, 0x2f9444, 0xc4e8cc, "Saturday Night", LOOK_DRESS, &terrace },
    { "Blossom",   0xf9ebef, 0xfef6f8, 0xc99cab, 0xf0d5dd, 0xb8486c, 0xc2406c, 0xe87ca0, 0xfbd0dd, "Cherry Blossom", LOOK_DRESS, &blossom },
    { "Edwin",     0xe4e4ea, 0xf2f2f6, 0x9696a4, 0xc6c6d0, 0x3a3a4a, 0x3c3c54, 0x6a6a8c, 0xeeeeb4, "Edwin's Rooftop", LOOK_DRESS, &edwin },
    { "Frost",     0xf1f3f7, 0xfafbfd, 0xc0c7d4, 0xe3e7ee, 0x2f6cdc, 0x2f6cdc, 0x4a90f8, 0xcbe0ff, "First Light", LOOK_DRESS, &frost },
    { "Christmas", 0xf0eae2, 0xf9f5ef, 0xaa9f90, 0xd8cec0, 0x7a1620, 0xa81826, 0x238048, 0xf6d2c8, "Christmas Eve", LOOK_DRESS, &yule },
};
#define N_THEMES (int)(sizeof themes / sizeof themes[0])

struct theme ui_theme = {
    "Platinum", 0xdddddd, 0xeeeeee, 0x999999, 0xbbbbbb, 0x666666, 0x3355cc, 0x5577cc, 0xccccff, "Ninefold", LOOK_PLATINUM,
};
static int current;

int theme_count(void) { return N_THEMES; }
const struct theme *theme_at(int i) { return i >= 0 && i < N_THEMES ? &themes[i] : NULL; }
int theme_index(void) { return current; }

static bool same(const char *a, const char *b)
{
    for (; *a && *b; a++, b++) {
        char x = *a >= 'A' && *a <= 'Z' ? (char)(*a + 32) : *a;
        char y = *b >= 'A' && *b <= 'Z' ? (char)(*b + 32) : *b;
        if (x != y)
            return false;
    }
    return *a == *b;
}

bool theme_choose(const char *name)
{
    if (same(name, "Jelly"))                /* what it was until 1.3 */
        name = "Glass";
    for (int i = 0; i < N_THEMES; i++)
        if (same(themes[i].name, name)) {
            current = i;
            ui_theme = themes[i];
            qd_paper = ROUNDED ? C_PLAT : ~0u;
            qd_lined = ROUNDED && !PORCELAIN;
            qd_night = NIGHT;
            return true;
        }
    return false;
}

uint32_t theme_bar(int y, int h)
{
    if (LOOK == LOOK_DRESS)
        return theme_shade(DRESS->bar, y, h);
    if (PORCELAIN)
        return theme_mix(0xffffff, 0xf1f1f9, y * 256 / h);
    return LOOK == LOOK_GLASS ? theme_mix(0xffffff, theme_mix(C_PLAT, y & 2 ? 0x000000 : 0xffffff, y & 2 ? 10 : 60), 110 + y * 146 / h) : C_PLAT;
}

static uint32_t speck(int a, int b)         /* the same for the same place, always */
{
    uint32_t n = (uint32_t)a * 374761393u + (uint32_t)b * 668265263u;
    n = (n ^ n >> 13) * 1274126177u;
    return n ^ n >> 16;
}

/* smooth noise 0..255: wide is how far along x one lump goes */
static int drift(int x, int y, int wide, int seed)
{
    int c = x / wide, t = x % wide * 256 / wide;
    t = t * t / 256 * (768 - 2 * t) / 256;
    int a = (int)(speck(c + seed * 97, y) & 255), b = (int)(speck(c + 1 + seed * 97, y) & 255);
    return a + (b - a) * t / 256;
}

/* A title bar w wide and h high whose words stand between tl and tr. All
 * of them are shaded the same way: a fine light line along the top, then
 * from the top colour to the foot's. */
uint32_t theme_cloth_at(const struct dress *d, int x, int y, int w, int h, int tl, int tr)
{
    uint32_t c = theme_shade(d->title, y, h);
    int away = x < tl ? tl - x : x > tr ? x - tr : 0;       /* from the words */
    switch (d->cloth) {
    case CLOTH_SATIN:
        break;
    case CLOTH_DECO:                        /* two gold lines each side, fading away from the title */
        if (away > 0 && (y == h / 2 - 2 || y == h / 2 + 1)) {
            int room = (x < tl ? tl - 70 : w - tr) - 12, a = room > 0 ? 200 - away * 200 / room : 0;
            if (a > 0)
                c = theme_mix(c, d->motif, a);
        }
        break;
    case CLOTH_NEON:                        /* violet to magenta along it, a glow above the foot */
        c = theme_mix(c, d->motif, x * 90 / MAX(w, 1));
        if (y >= h - 4)
            c = theme_mix(c, d->trim, (y - h + 5) * (y - h + 5) * 4);
        break;
    case CLOTH_GRAIN: {                     /* long fine lines, and broad ones under them */
        int k = drift(x, y, 90, 1) * 5 / 8 + drift(x + 31, y / 2, 170, 2) * 3 / 8;
        c = theme_mix(c, d->motif, k * k / 256 * 100 / 256);
        break;
    }
    case CLOTH_STRIPES: {                   /* broad stripes, shaded; plain behind the words */
        int k = (x < tl ? x - 72 + 240 : w - 14 - x + 240) % 24, a = k < 11 ? 256 : k == 11 || k == 23 ? 128 : 0;
        if (away < 12 || x < 72 || x > w - 14)          /* and round the window's buttons */
            a = 0;
        c = theme_mix(c, theme_mix(theme_mix(d->motif, 0xffffff, 40), d->motif, y * 256 / h), a);
        break;
    }
    case CLOTH_PETALS: {                    /* a few soft lights, as of blossom out of focus */
        for (int cell = x / 46 - 1; cell <= x / 46 + 1; cell++) {
            uint32_t r = speck(cell, 11);
            int cx = cell * 46 + (int)(r % 40), cy = (int)(r >> 8) % h, q = 5 + (int)(r >> 16) % 6;
            int dd = (x - cx) * (x - cx) + (y - cy) * (y - cy), a = (q * q - dd) * 6;
            if (a > 0)
                c = theme_mix(c, d->motif, MIN(a, 74));
        }
        break;
    }
    case CLOTH_RIBBON: {                    /* tone on tone, on the slant, as wrapping paper has it */
        int k = (x + y) % 20, a = k > 0 && k < 9 ? 20 : k == 0 || k == 9 ? 10 : 0;
        c = theme_mix(c, d->motif, a);
        break;
    }
    }
    if (!y)
        c = theme_mix(c, 0xffffff, theme_dark(d->title.top) ? 46 : 170);
    return c;
}

/* ---- smooth shapes (1.3) ----
 * Every edge is worked out in sixteenths of a pixel and blended into what
 * is there. */
static int root(int n)
{
    int r = 0;
    for (int b = 1 << 14; b; b >>= 1)
        if ((r + b) * (r + b) <= n)
            r += b;
    return r;
}

/* how much of pixel x, y a round-cornered w x h box covers, 0..256 */
int theme_cover(int x, int y, int w, int h, int r)
{
    if (x < 0 || y < 0 || x >= w || y >= h)
        return 0;
    r = MIN(r, MIN(w, h) / 2);
    int px = x * 16 + 8, py = y * 16 + 8, k = r * 16;
    int dx = MAX(MAX(k - px, px - (w * 16 - k)), 0), dy = MAX(MAX(k - py, py - (h * 16 - k)), 0);
    if (!dx || !dy)
        return 256;
    int a = k + 8 - root(dx * dx + dy * dy);
    return a <= 0 ? 0 : a >= 16 ? 256 : a * 16;
}

#define TILE_W 256
#define TILE_H 32
static uint32_t tile[TILE_W * TILE_H];

/* pixel(): 0xTTRRGGBB with TT how clear it is, as qd_blit_native has it */
#define PAINT(l, t, r, b, expr) do { \
    for (int ty_ = (t); ty_ < (b); ty_ += TILE_H) \
        for (int tx_ = (l); tx_ < (r); tx_ += TILE_W) { \
            int tw_ = MIN(TILE_W, (r) - tx_), th_ = MIN(TILE_H, (b) - ty_); \
            for (int j_ = 0; j_ < th_; j_++) \
                for (int i_ = 0; i_ < tw_; i_++) { \
                    int x = tx_ + i_ - (l), y = ty_ + j_ - (t); \
                    tile[j_ * tw_ + i_] = (expr); \
                } \
            qd_blit_native(tile, tw_, th_, tw_, (int16_t)tx_, (int16_t)ty_, true); \
        } \
} while (0)

static uint32_t clear_by(uint32_t rgb, int a) { return (uint32_t)(255 - MIN(a, 255)) << 24 | (rgb & 0xffffff); }

struct boxed { int w, h, r; struct shade s; uint32_t line; int gloss; bool lifted; };

/* Pixel x, y of a round piece of coloured glass, w x h, lit from above: deep
 * at the top and the rim, light gathering at the foot, and the lamp's
 * reflection lying over the upper half. */
static uint32_t glass_pixel(uint32_t base, int x, int y, int w, int h, int r)
{
    int t = h > 1 ? MIN(MAX(y, 0) * 256 / (h - 1), 256) : 0, up = t * t / 256;
    uint32_t c = theme_mix(theme_mix(base, 0x000000, 34), theme_mix(base, 0xffffff, 176), up);
    int in = theme_cover(x - 1, y - 1, w - 2, h - 2, r - 1), in2 = theme_cover(x - 2, y - 2, w - 4, h - 4, r - 2);
    c = theme_mix(c, theme_mix(base, 0x000000, 60), (512 - in - in2) * 52 / 256);
    int gh = MAX(h * 9 / 20, 3), side = MIN(r / 3 + 1, 4), gloss = theme_cover(x - side, y, w - 2 * side, gh, gh / 2 + 1);
    return theme_mix(c, 0xffffff, gloss * (222 - y * 120 / gh) / 256);
}

/* Porcelain: a quiet shade from top to foot, and a line of light along the
 * top of what is coloured. At night what is plain is clear: some of the
 * light behind it, nothing else. */
static bool dark_here;
static uint32_t porcelain_pixel(const struct boxed *q, int x, int y)
{
    int h = q->lifted ? q->h - 1 : q->h, r = MIN(q->r, 7), out = theme_cover(x, y, q->w, h, r);
    int under = q->lifted ? theme_cover(x, y - 1, q->w, h, r) * (dark_here ? 70 : 30) / 256 : 0;
    if (!out)
        return under ? clear_by(0x000000, under) : 0xff000000u;
    int in = theme_cover(x - 1, y - 1, q->w - 2, h - 2, r - 1);
    uint32_t b = q->s.top, c;
    int hi = MAX(b >> 16 & 255, MAX(b >> 8 & 255, b & 255)), lo = MIN(b >> 16 & 255, MIN(b >> 8 & 255, b & 255));
    if (hi - lo < 60) {
        if (dark_here) {
            bool on = lo > 200;
            return clear_by(0xffffff, (in * (on ? 74 - y * 40 / h : 22) + (out - in) * (on ? 110 : 50)) / 256);
        }
        c = theme_mix(b, theme_mix(b, 0xb4b6d2, 52), y * 256 / h);
    } else {
        c = theme_mix(theme_mix(b, 0xffffff, 52), theme_mix(b, 0x000000, 22), y * 256 / h);
        if (y == 1)
            c = theme_mix(c, 0xffffff, 80);
    }
    c = theme_mix(dark_here ? theme_mix(b, 0xffffff, 120) : q->line, c, in);
    return out >= 256 ? c : clear_by(c, MAX(out, under));
}

static uint32_t box_pixel(const struct boxed *q, int x, int y)
{
    if (PORCELAIN && q->gloss < 0)
        return porcelain_pixel(q, x, y);
    int h = q->lifted ? q->h - 1 : q->h, out = theme_cover(x, y, q->w, h, q->r);
    int under = q->lifted ? theme_cover(x, y - 1, q->w, h, q->r) * 36 / 256 : 0;        /* a hint of a shadow below */
    if (!out)
        return under ? clear_by(0x000000, under) : 0xff000000u;
    int in = theme_cover(x - 1, y - 1, q->w - 2, h - 2, q->r - 1);
    uint32_t c = q->gloss == GLASS ? glass_pixel(q->s.top, x - 1, y - 1, q->w - 2, h - 2, q->r - 1)
               : q->gloss == GLASS_ACROSS ? glass_pixel(q->s.top, y - 1, x - 1, h - 2, q->w - 2, q->r - 1) : theme_shade(q->s, y - 1, h - 2);
    if (q->gloss > 0 && y == 1)
        c = theme_mix(c, 0xffffff, q->gloss);
    c = theme_mix(q->line, c, in);
    return out >= 256 ? c : clear_by(c, MAX(out, under));
}

void theme_box(int l, int t, int r, int b, int radius, struct shade s, uint32_t line, int gloss, bool lifted)
{
    struct boxed q = { r - l, b - t, radius, s, line, gloss, lifted };
    dark_here = qd_is_night();
    if (dark_here && gloss >= 0)
        q.s = (struct shade){ qd_night_fill(s.top), qd_night_fill(s.foot) }, q.line = qd_night_fill(line), q.gloss = 0;
    if (q.w > 2 && q.h > 2)
        PAINT(l, t, r, b, box_pixel(&q, x, y));
}

/* The small marks, as strokes between points in sixteenths of a pixel from
 * the middle of a 16 x 16 square; half: half the stroke's width. */
static const struct { int8_t n, half; int8_t p[8]; } marks[] = {
    [MARK_CLOSE]  = { 2, 13, { -44, -44, 44, 44, -44, 44, 44, -44 } },
    [MARK_LESS]   = { 1, 12, { -48, 0, 48, 0 } },
    [MARK_MORE]   = { 2, 12, { -48, 0, 48, 0, 0, -48, 0, 48 } },
    [MARK_UP]     = { 3, 14, { -56, 26, 0, -30, 56, 26 } },
    [MARK_DOWN]   = { 3, 14, { -56, -26, 0, 30, 56, -26 } },
    [MARK_LEFT]   = { 3, 14, { 26, -56, -30, 0, 26, 56 } },
    [MARK_RIGHT]  = { 3, 14, { -26, -56, 30, 0, -26, 56 } },
    [MARK_CHECK]  = { 3, 16, { -58, 2, -18, 42, 56, -46 } },
    [MARK_DOT]    = { 1, 40, { 0, 0, 0, 0 } },
};

static int stroke(int x, int y, int ax, int ay, int bx, int by, int half)
{
    int dx = bx - ax, dy = by - ay, len = dx * dx + dy * dy, t = len ? (x - ax) * dx + (y - ay) * dy : 0;
    t = t < 0 ? 0 : t > len ? len : t;
    int ex = x - ax - (len ? dx * t / len : 0), ey = y - ay - (len ? dy * t / len : 0);
    int a = half + 8 - root(ex * ex + ey * ey);
    return a <= 0 ? 0 : a >= 16 ? 256 : a * 16;
}

static int mark_cover(enum theme_mark m, int x, int y)
{
    int best = 0;
    const int8_t *p = marks[m].p;
    x = x * 16 - 120;
    y = y * 16 - 120;
    if (marks[m].n == 3)                    /* one line with a bend; the others are lines of their own */
        for (int i = 0; i < 2; i++) {
            int a = stroke(x, y, p[2 * i], p[2 * i + 1], p[2 * i + 2], p[2 * i + 3], marks[m].half);
            best = MAX(best, a);
        }
    else
        for (int i = 0; i < marks[m].n; i++) {
            int a = stroke(x, y, p[4 * i], p[4 * i + 1], p[4 * i + 2], p[4 * i + 3], marks[m].half);
            best = MAX(best, a);
        }
    return best;
}

/* a mark in a square of 15 pixels whose top left is x0, y0 */
void theme_mark(enum theme_mark m, int x0, int y0, uint32_t rgb)
{
    if (qd_is_night())
        rgb = qd_night_ink(rgb);
    PAINT(x0, y0, x0 + 15, y0 + 15, clear_by(rgb, mark_cover(m, x, y)));
}

/* a small ball of glazed china: lit from above, light gathering at its foot */
void theme_bead(int x0, int y0, uint32_t rgb, bool lit)
{
    bool night = qd_is_night();
    if (!lit)
        rgb = night ? 0x6e6696 : 0xe6e7f0;
    PAINT(x0, y0, x0 + 13, y0 + 13, ({
        int out = theme_cover(x, y, 13, 13, 7), in = theme_cover(x - 1, y - 1, 11, 11, 6), top = theme_cover(x - 3, y - 1, 7, 5, 3);
        uint32_t c = theme_mix(theme_mix(rgb, 0x000000, 16), theme_mix(rgb, 0xffffff, 110), y * y * 256 / 144);
        c = theme_mix(theme_mix(rgb, 0x000000, lit ? 74 : 44), c, in);
        clear_by(theme_mix(c, 0xffffff, top * (lit ? 190 - y * 30 : 120) / 256), out);
    }));
}

void theme_sheen(int l, int t, int r, int b, bool lit)
{
    int h = b - t;
    PAINT(l, t, r, b, clear_by(0xffffff, ((void)x, lit ? y * 2 < h ? 58 - y * 40 / h : 10 + y * 14 / h : 10)));
}

void theme_glass(int l, int t, int r, int b)
{
    const uint32_t *g = qd_glass;
    if (g)
        PAINT(l, t, r, b, g[(t + y) * qd_glass_w + l + x]);
}
