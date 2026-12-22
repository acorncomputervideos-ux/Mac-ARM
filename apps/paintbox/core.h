#pragma once
/*
 * Paintbox: painting on a grid of pixels (0.88; original code;
 * docs/PAINTBOX.md). Nothing here draws on the screen, so
 * tests/host/test_paintbox.c runs it too.
 *
 * A piece of work (a stroke, a shape, a fill) goes: work_begin keeps the
 * picture as it was; its shape is gathered in `mask`, 0 to 255 for each
 * pixel, where overlapping parts count once; work_show lays the ink
 * through the mask over the picture as it was; work_end puts what changed
 * on the undo list.
 */
enum { MAXW = 1280, MAXH = 1024, MAXPX = MAXW * MAXH, POOL = 5 * 1024 * 1024, MAXUNDO = 60 };
struct box { int x0, y0, x1, y1; };     /* x1 and y1 are outside it */

static uint32_t *doc, *was;             /* 0xRRGGBB; the picture, and as it was */
static uint8_t *mask;
static int dw, dh;
static struct box touched;              /* by this piece of work */
static bool working;

static bool box_none(struct box b) { return b.x0 >= b.x1 || b.y0 >= b.y1; }
static struct box box_in(struct box b)          /* the part of it in the picture */
{
    b = (struct box){ MAX(b.x0, 0), MAX(b.y0, 0), MIN(b.x1, dw), MIN(b.y1, dh) };
    return box_none(b) ? (struct box){ 0, 0, 0, 0 } : b;
}
static struct box box_both(struct box a, struct box b)
{
    if (box_none(a))
        return b;
    if (box_none(b))
        return a;
    return (struct box){ MIN(a.x0, b.x0), MIN(a.y0, b.y0), MAX(a.x1, b.x1), MAX(a.y1, b.y1) };
}
static struct box all_of_it(void) { return (struct box){ 0, 0, dw, dh }; }

static uint32_t mix(uint32_t a, uint32_t b, int t)      /* t of 256 */
{
    uint32_t rb = ((a & 0xff00ff) * (uint32_t)(256 - t) + (b & 0xff00ff) * (uint32_t)t) >> 8 & 0xff00ff;
    return rb | (((a & 0xff00) * (uint32_t)(256 - t) + (b & 0xff00) * (uint32_t)t) >> 8 & 0xff00);
}

/* ---- the undo list ----
 * Each step keeps the pixels that were in a box (or the whole picture,
 * when its size changed); undoing swaps them with what is there now, so
 * the same step does it again. */
struct step { int at, room, w, h; struct box b; bool whole; char name[20]; };
static uint32_t *pool;
static struct step steps[MAXUNDO];
static int nsteps, done;                /* steps[0 .. done - 1] can be undone, the rest done again */

static void forget_first(void)
{
    int room = steps[0].room, end = steps[nsteps - 1].at + steps[nsteps - 1].room;
    memmove(pool, pool + room, (size_t)(end - room) * 4);
    for (int i = 1; i < nsteps; i++) {
        steps[i - 1] = steps[i];
        steps[i - 1].at -= room;
    }
    nsteps--;
    done--;
}

/* old: the pixels before, ow x oh (its box b, unless whole); room for `most`. */
static void keep_step(const uint32_t *old, int ow, int oh, struct box b, bool whole, int most, const char *name)
{
    nsteps = done;
    while (nsteps && (nsteps == MAXUNDO || steps[nsteps - 1].at + steps[nsteps - 1].room + most > POOL))
        forget_first();
    if (most > POOL)
        return;
    struct step *s = &steps[nsteps];
    *s = (struct step){ nsteps ? s[-1].at + s[-1].room : 0, most, ow, oh, b, whole, "" };
    for (int i = 0; name[i] && i < 19; i++) {
        s->name[i] = name[i];
        s->name[i + 1] = 0;
    }
    if (whole)
        memcpy(pool + s->at, old, (size_t)(ow * oh) * 4);
    else
        for (int y = b.y0; y < b.y1; y++)
            memcpy(pool + s->at + (y - b.y0) * (b.x1 - b.x0), old + y * ow + b.x0, (size_t)(b.x1 - b.x0) * 4);
    done = ++nsteps;
}

static struct box swap_step(struct step *s)
{
    uint32_t *p = pool + s->at;
    if (s->whole) {
        int w = dw, h = dh;
        memcpy(was, doc, (size_t)(w * h) * 4);
        dw = s->w;
        dh = s->h;
        memcpy(doc, p, (size_t)(dw * dh) * 4);
        memcpy(p, was, (size_t)(w * h) * 4);
        s->w = w;
        s->h = h;
        return all_of_it();
    }
    for (int y = s->b.y0; y < s->b.y1; y++)
        for (int x = s->b.x0; x < s->b.x1; x++, p++) {
            uint32_t t = doc[y * dw + x];
            doc[y * dw + x] = *p;
            *p = t;
        }
    return s->b;
}
static struct box undo(void) { return done ? swap_step(&steps[--done]) : (struct box){ 0, 0, 0, 0 }; }
static struct box redo(void) { return done < nsteps ? swap_step(&steps[done++]) : (struct box){ 0, 0, 0, 0 }; }

/* ---- a piece of work ---- */
static void work_begin(void)
{
    memcpy(was, doc, (size_t)(dw * dh) * 4);
    touched = (struct box){ 0, 0, 0, 0 };
    working = true;
}
static void touch(struct box b) { touched = box_both(touched, box_in(b)); }
static void clear_mask(struct box b)
{
    b = box_in(b);
    for (int y = b.y0; y < b.y1 && b.x0 < b.x1; y++)
        memset(mask + y * dw + b.x0, 0, (size_t)(b.x1 - b.x0));
}
static struct box work_again(void)      /* nothing done yet; where something had been */
{
    struct box b = touched;
    for (int y = b.y0; y < b.y1; y++)
        memcpy(doc + y * dw + b.x0, was + y * dw + b.x0, (size_t)(b.x1 - b.x0) * 4);
    clear_mask(b);
    touched = (struct box){ 0, 0, 0, 0 };
    return b;
}
static void work_end(const char *name)
{
    working = false;
    clear_mask(touched);
    if (!box_none(touched))
        keep_step(was, dw, dh, touched, false, (touched.x1 - touched.x0) * (touched.y1 - touched.y0), name);
}

/* ---- ink: a colour, or two in a pattern ---- */
enum { SOLID = 0, FADE_DOWN = 21, FADE_ACROSS, RAINBOW, NPATTERNS };
static const uint8_t patterns[FADE_DOWN][8] = {
    { 255, 255, 255, 255, 255, 255, 255, 255 },
    { 0xaa, 0x55, 0xaa, 0x55, 0xaa, 0x55, 0xaa, 0x55 }, { 0x88, 0x22, 0x88, 0x22, 0x88, 0x22, 0x88, 0x22 },
    { 0x80, 0, 0x08, 0, 0x80, 0, 0x08, 0 }, { 0x77, 0xdd, 0x77, 0xdd, 0x77, 0xdd, 0x77, 0xdd },
    { 0xff, 0, 0, 0, 0xff, 0, 0, 0 }, { 0x88, 0x88, 0x88, 0x88, 0x88, 0x88, 0x88, 0x88 },       /* lines */
    { 0x11, 0x22, 0x44, 0x88, 0x11, 0x22, 0x44, 0x88 }, { 0x88, 0x44, 0x22, 0x11, 0x88, 0x44, 0x22, 0x11 },
    { 0x83, 0x07, 0x0e, 0x1c, 0x38, 0x70, 0xe0, 0xc1 },                                         /* a broad stripe */
    { 0xff, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80 }, { 0x81, 0x42, 0x24, 0x18, 0x18, 0x24, 0x42, 0x81 },
    { 0xff, 0x80, 0x80, 0x80, 0xff, 0x08, 0x08, 0x08 },                                         /* bricks */
    { 0xf0, 0xf0, 0xf0, 0xf0, 0x0f, 0x0f, 0x0f, 0x0f }, { 0, 0x3c, 0x7e, 0x7e, 0x7e, 0x7e, 0x3c, 0 },
    { 0x18, 0x24, 0x42, 0x81, 0, 0, 0, 0 }, { 0x81, 0x81, 0x42, 0x3c, 0x18, 0x18, 0x24, 0xc3 }, /* waves, scales */
    { 0xf8, 0x74, 0x22, 0x47, 0x8f, 0x17, 0x22, 0x71 }, { 0x10, 0x10, 0xfe, 0x10, 0x10, 0, 0, 0 },
    { 0, 0x6c, 0xfe, 0xfe, 0x7c, 0x38, 0x10, 0 }, { 0x08, 0x08, 0x1c, 0xff, 0x3e, 0x1c, 0x36, 0x22 },    /* hearts, stars */
};

static uint32_t hue(int h)              /* 0 to 1535: once round the colour wheel */
{
    int k = h >> 8, t = h & 255;
    static const uint32_t at[7] = { 0xff0000, 0xffff00, 0x00ff00, 0x00ffff, 0x0000ff, 0xff00ff, 0xff0000 };
    return mix(at[k % 6], at[k % 6 + 1], t);
}

static uint32_t ink_at(int x, int y, int pattern, uint32_t fore, uint32_t back, struct box in)
{
    int w = MAX(in.x1 - in.x0, 1), h = MAX(in.y1 - in.y0, 1);
    switch (pattern) {
    case SOLID: return fore;
    case FADE_DOWN: return mix(fore, back, MAX(0, MIN((y - in.y0) * 256 / h, 256)));
    case FADE_ACROSS: return mix(fore, back, MAX(0, MIN((x - in.x0) * 256 / w, 256)));
    case RAINBOW: return hue((((x - in.x0) + (y - in.y0) / 3) * 1536 / (w + h / 3 + 1) + 1536) % 1536);
    default: return patterns[pattern][y & 7] >> (7 - (x & 7)) & 1 ? fore : back;
    }
}

/* Lay ink through the mask in b: over the picture as it was, or (over) as
 * it is now. alpha: of 256. */
static void work_show(struct box b, int alpha, int pattern, uint32_t fore, uint32_t back, struct box in, bool over)
{
    b = box_in(b);
    for (int y = b.y0; y < b.y1; y++)
        for (int x = b.x0; x < b.x1; x++) {
            int m = mask[y * dw + x], i = y * dw + x;
            if (m) {
                int a = (m + (m >> 7)) * alpha >> 8;
                uint32_t under = over ? doc[i] : was[i];
                doc[i] = a >= 256 ? ink_at(x, y, pattern, fore, back, in) : mix(under, ink_at(x, y, pattern, fore, back, in), a);
            }
        }
}

/* ---- brushes ---- */
enum { ROUND, SQUARE, NIB, SOFT, CHALK, MARKER, NBRUSHES };
static uint32_t noise_at(int x, int y)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ h >> 13) * 1274126177u;
    return (h ^ h >> 16) & 255;
}
static int root(int64_t v)
{
    int64_t r = 0, bit = 1LL << 40;
    while (bit > v)
        bit >>= 2;
    for (; bit; bit >>= 2)
        if (v >= r + bit) {
            v -= r + bit;
            r = (r >> 1) + bit;
        } else {
            r >>= 1;
        }
    return (int)r;
}
static int64_t seg_d2(int px, int py, int x0, int y0, int x1, int y1)
{
    int64_t ex = x1 - x0, ey = y1 - y0, l = ex * ex + ey * ey, k = (px - x0) * ex + (py - y0) * ey;
    k = k < 0 ? 0 : k > l ? l : k;
    int64_t dx = x0 - px + (l ? ex * k / l : 0), dy = y0 - py + (l ? ey * k / l : 0);
    return dx * dx + dy * dy;
}

/* A brush `size` pixels across, moved from one place to another (in
 * 16ths of a pixel): into the mask. Returns where. */
static struct box sweep(int kind, int size, int x0, int y0, int x1, int y1)
{
    struct box b;
    if (kind == SQUARE) {               /* whole pixels */
        int n = MAX(ABS(x1 - x0), ABS(y1 - y0)) / 16 + 1, off = (size - 1) / 2;
        b = (struct box){ (MIN(x0, x1) >> 4) - off, (MIN(y0, y1) >> 4) - off, (MAX(x0, x1) >> 4) + size - off + 1, (MAX(y0, y1) >> 4) + size - off + 1 };
        for (int i = 0; i <= n; i++) {
            int x = ((x0 * (n - i) + x1 * i) / n >> 4) - off, y = ((y0 * (n - i) + y1 * i) / n >> 4) - off;
            struct box s = box_in((struct box){ x, y, x + size, y + size });
            for (int j = s.y0; j < s.y1 && s.x0 < s.x1; j++)
                memset(mask + j * dw + s.x0, 255, (size_t)(s.x1 - s.x0));
        }
        b = box_in(b);
        touch(b);
        return b;
    }
    int r = size * 8, reach = r / 16 + 2, nx = 0, ny = 0;
    if (kind == NIB) {
        nx = r * 181 / 256;
        ny = -nx;
        r = MAX(8, r / 6);
    }
    b = box_in((struct box){ (MIN(x0, x1) >> 4) - reach, (MIN(y0, y1) >> 4) - reach, (MAX(x0, x1) >> 4) + reach + 1, (MAX(y0, y1) >> 4) + reach + 1 });
    int64_t in = r > 8 ? (int64_t)(r - 8) * (r - 8) : 0, out = (int64_t)(r + 8) * (r + 8), r2 = (int64_t)r * r;
    for (int y = b.y0; y < b.y1; y++)
        for (int x = b.x0; x < b.x1; x++) {
            uint8_t *m = &mask[y * dw + x];
            if (*m == 255)
                continue;
            int px = x * 16 + 8, py = y * 16 + 8, v;
            int64_t d;
            if (kind == NIB) {          /* the way a slanted edge sweeps: a leaning box */
                int qx[4] = { x0 - nx, x0 + nx, x1 + nx, x1 - nx }, qy[4] = { y0 - ny, y0 + ny, y1 + ny, y1 - ny };
                int plus = 0, minus = 0;
                d = 1ll << 50;
                for (int i = 0; i < 4; i++) {
                    int j = (i + 1) & 3;
                    int64_t c = (int64_t)(qx[j] - qx[i]) * (py - qy[i]) - (int64_t)(qy[j] - qy[i]) * (px - qx[i]);
                    plus += c > 0;
                    minus += c < 0;
                    int64_t e = seg_d2(px, py, qx[i], qy[i], qx[j], qy[j]);
                    d = e < d ? e : d;
                }
                if (plus == 4 || minus == 4)
                    d = 0;
            } else {
                d = seg_d2(px, py, x0, y0, x1, y1);
            }
            if (d >= out)
                continue;
            if (kind == SOFT && size > 2) {
                int t = d >= r2 ? 0 : (int)(256 - d * 256 / r2);
                v = t * t / 257;
            } else {
                v = d <= in ? 255 : MIN(255, (r + 8 - root(d)) * 16);
            }
            if (kind == CHALK) {
                int g = (int)noise_at(x, y), g2 = (int)noise_at(x >> 1, y >> 1);
                v = g + g2 < 230 ? v : g + g2 < 330 ? v / 3 : 0;
            }
            if (v > *m)
                *m = (uint8_t)v;
        }
    touch(b);
    return b;
}
static int brush_alpha(int kind) { return kind == MARKER ? 110 : kind == CHALK ? 220 : 256; }

/* Rub the paint along: `held` is what the finger has picked up, a square
 * of size x size pixels. */
static struct box smudge(uint32_t *held, int size, int x0, int y0, int x1, int y1, bool first)
{
    int n = MAX(1, MAX(ABS(x1 - x0), ABS(y1 - y0)) / 16 / MAX(1, size / 8)), off = size / 2;
    struct box all = { 0, 0, 0, 0 };
    for (int i = first ? 0 : 1; i <= n; i++) {
        int cx = (x0 * (n - i) + x1 * i) / n / 16 - off, cy = (y0 * (n - i) + y1 * i) / n / 16 - off;
        for (int y = 0; y < size; y++)
            for (int x = 0; x < size; x++) {
                int px = cx + x, py = cy + y, dx = x * 2 + 1 - size, dy = y * 2 + 1 - size, r2 = size * size;
                int d = dx * dx + dy * dy;
                if (d >= r2)
                    continue;
                uint32_t *h = &held[y * size + x];
                bool out = px < 0 || py < 0 || px >= dw || py >= dh;
                if (first && !i) {
                    *h = out ? 0xffffff : doc[py * dw + px];
                    continue;
                }
                if (out)
                    continue;
                uint32_t *p = &doc[py * dw + px], c = *p;
                *p = mix(c, *h, MIN(200, (r2 - d) * 420 / r2));
                *h = mix(*h, c, 70);
            }
        all = box_both(all, box_in((struct box){ cx, cy, cx + size, cy + size }));
    }
    touch(all);
    return all;
}

/* The pixels joined to (x, y) and like it, by no more than `most` in red,
 * green or blue: into the mask. `todo` has room for a pixel's place each. */
static struct box flood(int x, int y, int most, int32_t *todo)
{
    struct box b = { x, y, x, y };
    if (x < 0 || y < 0 || x >= dw || y >= dh)
        return b;
    uint32_t c = doc[y * dw + x];
    int r = c >> 16 & 255, g = c >> 8 & 255, bl = c & 255, n = 0;
#define LIKE(i) (!mask[i] && ABS((int)(doc[i] >> 16 & 255) - r) <= most && ABS((int)(doc[i] >> 8 & 255) - g) <= most && ABS((int)(doc[i] & 255) - bl) <= most)
    mask[y * dw + x] = 255;
    todo[n++] = y * dw + x;
    while (n) {
        int i = todo[--n], px = i % dw, py = i / dw;
        b = (struct box){ MIN(b.x0, px), MIN(b.y0, py), MAX(b.x1, px + 1), MAX(b.y1, py + 1) };
        if (px > 0 && LIKE(i - 1)) mask[i - 1] = 255, todo[n++] = i - 1;
        if (px < dw - 1 && LIKE(i + 1)) mask[i + 1] = 255, todo[n++] = i + 1;
        if (py > 0 && LIKE(i - dw)) mask[i - dw] = 255, todo[n++] = i - dw;
        if (py < dh - 1 && LIKE(i + dw)) mask[i + dw] = 255, todo[n++] = i + dw;
    }
#undef LIKE
    /* Round it, the pixels of a smooth edge are part this colour and part
     * the next one: as much ink there as there is of this colour. */
    struct box o = box_in((struct box){ b.x0 - 1, b.y0 - 1, b.x1 + 1, b.y1 + 1 });
#define FAR(i) MAX(ABS((int)(doc[i] >> 16 & 255) - r), MAX(ABS((int)(doc[i] >> 8 & 255) - g), ABS((int)(doc[i] & 255) - bl)))
    for (int j = o.y0; j < o.y1 && most; j++)
        for (int i = o.x0; i < o.x1; i++) {
            int k = j * dw + i, far = 0, own;
            bool by = false;
            if (mask[k] == 255)
                continue;
            for (int v = MAX(j - 1, 0); v <= MIN(j + 1, dh - 1); v++)
                for (int u = MAX(i - 1, 0); u <= MIN(i + 1, dw - 1); u++) {
                    by |= mask[v * dw + u] == 255;
                    far = MAX(far, FAR(v * dw + u));
                }
            own = FAR(k);
            if (by && own < far)
                mask[k] = (uint8_t)(254 * (far - own) / far);
        }
#undef FAR
    touch(o);
    return o;
}

/* ---- changes to a block of pixels, w x h with `row` to a row ---- */
enum { FX_INVERT = 1, FX_LIGHTER, FX_DARKER, FX_CONTRAST, FX_GREYS, FX_SEPIA, FX_POSTER, FX_BLUR = 9, FX_SHARPEN, FX_MOSAIC, FX_EMBOSS };
#define R(c) ((int)((c) >> 16 & 255))
#define G(c) ((int)((c) >> 8 & 255))
#define B(c) ((int)((c) & 255))
static uint32_t rgb(int r, int g, int b) { return (uint32_t)(MAX(0, MIN(r, 255)) << 16 | MAX(0, MIN(g, 255)) << 8 | MAX(0, MIN(b, 255))); }

static void effect(int fx, uint32_t *p, int w, int h, int row, uint32_t *tmp)
{
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            tmp[y * w + x] = p[y * row + x];
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint32_t c = tmp[y * w + x], o = c;
            int l = (R(c) * 77 + G(c) * 150 + B(c) * 29) >> 8;
            switch (fx) {
            case FX_INVERT: o = c ^ 0xffffff; break;
            case FX_LIGHTER: o = mix(c, 0xffffff, 40); break;
            case FX_DARKER: o = mix(c, 0, 40); break;
            case FX_CONTRAST: o = rgb(128 + (R(c) - 128) * 5 / 4, 128 + (G(c) - 128) * 5 / 4, 128 + (B(c) - 128) * 5 / 4); break;
            case FX_GREYS: o = rgb(l, l, l); break;
            case FX_SEPIA: o = l < 128 ? mix(0x2a1608, 0xb08050, l * 2) : mix(0xb08050, 0xfff4dc, (l - 128) * 2 + 1); break;
            case FX_POSTER: o = rgb((R(c) + 25) / 51 * 51, (G(c) + 25) / 51 * 51, (B(c) + 25) / 51 * 51); break;
            case FX_MOSAIC: {
                int bx = x / 8 * 8, by = y / 8 * 8, r = 0, g = 0, b = 0, n = 0;
                if (x != bx || y != by) {
                    o = p[by * row + bx];
                    break;
                }
                for (int j = by; j < MIN(by + 8, h); j++)
                    for (int i = bx; i < MIN(bx + 8, w); i++, n++) {
                        uint32_t q = tmp[j * w + i];
                        r += R(q), g += G(q), b += B(q);
                    }
                o = rgb(r / n, g / n, b / n);
                break;
            }
            default: {
                int r = 0, g = 0, b = 0;
                for (int j = -1; j <= 1; j++)
                    for (int i = -1; i <= 1; i++) {
                        uint32_t q = tmp[MAX(0, MIN(y + j, h - 1)) * w + MAX(0, MIN(x + i, w - 1))];
                        int k = fx == FX_EMBOSS ? i + j : (2 - ABS(i)) * (2 - ABS(j));
                        r += R(q) * k, g += G(q) * k, b += B(q) * k;
                    }
                if (fx == FX_BLUR)
                    o = rgb((r + 8) / 16, (g + 8) / 16, (b + 8) / 16);
                else if (fx == FX_SHARPEN)
                    o = rgb(R(c) * 2 - r / 16, G(c) * 2 - g / 16, B(c) * 2 - b / 16);
                else
                    l = 128 + (r * 77 + g * 150 + b * 29) / 256 / 2, o = rgb(l, l, l);
            }
            }
            p[y * row + x] = o;
        }
}

enum { FLIP_ACROSS = 1, FLIP_DOWN, TURN_RIGHT, TURN_LEFT };
static void turn_pixels(int how, const uint32_t *from, uint32_t *to, int w, int h)      /* both without gaps between rows */
{
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint32_t c = from[y * w + x];
            if (how == FLIP_ACROSS) to[y * w + w - 1 - x] = c;
            else if (how == FLIP_DOWN) to[(h - 1 - y) * w + x] = c;
            else if (how == TURN_RIGHT) to[x * h + h - 1 - y] = c;
            else to[(w - 1 - x) * h + y] = c;
        }
}

/* The whole picture becomes another, already in `was`: w x h pixels. */
static void become(int w, int h, const char *name)
{
    keep_step(doc, dw, dh, all_of_it(), true, MAX(dw * dh, w * h), name);
    dw = w;
    dh = h;
    memcpy(doc, was, (size_t)(w * h) * 4);
}
static void resize_doc(int w, int h, int ox, int oy, uint32_t fill, const char *name)   /* the old picture goes at (ox, oy) */
{
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int sx = x - ox, sy = y - oy;
            was[y * w + x] = sx >= 0 && sy >= 0 && sx < dw && sy < dh ? doc[sy * dw + sx] : fill;
        }
    become(w, h, name);
}
