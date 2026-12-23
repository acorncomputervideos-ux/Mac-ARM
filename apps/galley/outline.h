#pragma once
/*
 * Galley's shapes and letters (0.96; original code; docs/GALLEY.md):
 * filling paths with smooth edges, and reading the outlines in TrueType,
 * Type 1 and CFF fonts (from Apple's TrueType Reference Manual, Adobe's Type 1
 * Font Format, and Adobe Technical Notes 5176 and 5177). Integer arithmetic only. Nothing
 * here knows of the Toolbox; the program gives og_alloc and og_free.
 *
 * Every offset read from a font is checked: a damaged one draws nothing.
 */
typedef int64_t fx;                     /* a number with 20 bits of fraction */
#define FX1 ((fx)1 << 20)
#define FXI(n) ((fx)(n) * FX1)
static void *og_alloc(size_t n);        /* cleared; NULL: no memory */
static void og_free(void *p);

static inline fx fx_clamp(__int128 v) { return v > ((__int128)1 << 50) ? (fx)1 << 50 : v < -((__int128)1 << 50) ? -((fx)1 << 50) : (fx)v; }
static inline fx fx_mul(fx a, fx b) { return fx_clamp((__int128)a * b >> 20); }
static fx fx_div(fx a, fx b)            /* 32 bits of quotient and more, without __divti3 */
{
    if (!b)
        return a < 0 ? -((fx)1 << 50) : (fx)1 << 50;
    bool neg = (a < 0) != (b < 0);
    uint64_t x = (uint64_t)(a < 0 ? -a : a), y = (uint64_t)(b < 0 ? -b : b), q, r;
    if (x < (uint64_t)1 << 43) {
        q = (x << 20) / y;
        return neg ? -(fx)q : (fx)q;
    }
    q = x / y, r = x % y;
    for (int i = 0; i < 20; i++) {
        q = q > (uint64_t)1 << 50 ? q : q << 1;
        r <<= 1;
        if (r >= y)
            r -= y, q |= 1;
    }
    q = q > (uint64_t)1 << 50 ? (uint64_t)1 << 50 : q;
    return neg ? -(fx)q : (fx)q;
}
static fx fx_sqrt(fx v)                 /* v up to 2^50 */
{
    if (v <= 0)
        return 0;
    uint64_t n = (uint64_t)v, r = 0, bit = (uint64_t)1 << 62;
    int more = 0;
    while (n < (uint64_t)1 << 60 && more < 10)
        n <<= 2, more++;
    while (bit > n)
        bit >>= 2;
    for (uint64_t x = n; bit; bit >>= 2) {
        if (x >= r + bit)
            x -= r + bit, r = (r >> 1) + bit;
        else
            r >>= 1;
    }
    /* r = sqrt(v << 2 more) = sqrt(v) << more; the answer is sqrt(v) << 10 */
    return more >= 10 ? (fx)(r >> (more - 10)) : (fx)(r << (10 - more));
}
struct mat { fx a, b, c, d, e, f; };    /* x' = ax + cy + e, y' = bx + dy + f */
static struct mat mat_mul(struct mat m, struct mat n)   /* first m, then n */
{
    return (struct mat){ fx_mul(m.a, n.a) + fx_mul(m.b, n.c), fx_mul(m.a, n.b) + fx_mul(m.b, n.d), fx_mul(m.c, n.a) + fx_mul(m.d, n.c),
        fx_mul(m.c, n.b) + fx_mul(m.d, n.d), fx_clamp((__int128)fx_mul(m.e, n.a) + fx_mul(m.f, n.c) + n.e), fx_clamp((__int128)fx_mul(m.e, n.b) + fx_mul(m.f, n.d) + n.f) };
}
static void mat_at(const struct mat *m, fx x, fx y, fx *ox, fx *oy)
{
    fx tx = fx_mul(x, m->a) + fx_mul(y, m->c) + m->e;
    *oy = fx_mul(x, m->b) + fx_mul(y, m->d) + m->f;
    *ox = tx;
}
static bool mat_inv(struct mat m, struct mat *o)
{
    fx det = fx_mul(m.a, m.d) - fx_mul(m.b, m.c);
    if (!det)
        return false;
    o->a = fx_div(m.d, det), o->b = fx_div(-m.b, det), o->c = fx_div(-m.c, det), o->d = fx_div(m.a, det);
    o->e = -(fx_mul(m.e, o->a) + fx_mul(m.f, o->c));
    o->f = -(fx_mul(m.e, o->b) + fx_mul(m.f, o->d));
    return true;
}

/* ---- paths, in 1/256 of a pixel ---- */
enum { OG_EDGES = 120000, OG_WIDE = 4096, OG_CROSS = 2048 };
struct og_edge { int32_t x0, y0, x1, y1, next; };       /* y0 < y1; the way it went is in dir */
static struct og_edge og_e[OG_EDGES];
static int8_t og_dir[OG_EDGES];
static int og_n;
static int32_t og_x, og_y, og_sx, og_sy;                /* the pen, and where the part began */
static bool og_open;

static int32_t og_px(fx v) { v >>= 12; return v > 1 << 22 ? 1 << 22 : v < -(1 << 22) ? -(1 << 22) : (int32_t)v; }       /* pixels to 1/256 */
static void og_begin(void) { og_n = 0; og_open = false; }
static void og_edge_add(int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
    if (y0 == y1 || og_n >= OG_EDGES)
        return;
    og_dir[og_n] = y0 < y1 ? 1 : -1;
    og_e[og_n++] = y0 < y1 ? (struct og_edge){ x0, y0, x1, y1, -1 } : (struct og_edge){ x1, y1, x0, y0, -1 };
}
static void og_shut(void)
{
    if (og_open)
        og_edge_add(og_x, og_y, og_sx, og_sy);
    og_x = og_sx, og_y = og_sy;
    og_open = false;
}
static void og_move(int32_t x, int32_t y) { og_shut(); og_x = og_sx = x, og_y = og_sy = y; }
static void og_line(int32_t x, int32_t y)
{
    og_edge_add(og_x, og_y, x, y);
    og_x = x, og_y = y;
    og_open = true;
}
static int og_steps(int32_t d) { return d < 128 ? 2 : d < 1024 ? 4 : d < 4096 ? 8 : d < 20000 ? 14 : 24; }      /* pieces for a curve that wanders this far */
static void og_curve(int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t x3, int32_t y3)
{
    int64_t x0 = og_x, y0 = og_y;
    int32_t far = MAX(MAX(ABS(x1 - og_x), ABS(y1 - og_y)), MAX(MAX(ABS(x2 - x1), ABS(y2 - y1)), MAX(ABS(x3 - x2), ABS(y3 - y2))));
    int n = og_steps(far);
    int64_t k = (int64_t)n * n * n;
    for (int t = 1; t < n; t++) {
        int64_t u = n - t, a = u * u * u, b = 3 * u * u * t, c = 3 * u * t * t, d = (int64_t)t * t * t;
        og_line((int32_t)((x0 * a + x1 * b + x2 * c + x3 * d) / k), (int32_t)((y0 * a + y1 * b + y2 * c + y3 * d) / k));
    }
    og_line(x3, y3);
}

/* The part of the drawing that can be painted: x0,y0 to x1,y1, and if there is a
 * mask (as wide as the drawing), as much as it says of each pixel. */
struct og_mask { int refs, w, h; uint8_t m[]; };
struct og_clip { int x0, y0, x1, y1; struct og_mask *mask; };
typedef void og_span(void *ctx, int y, int x0, int x1, const uint8_t *cover);  /* cover[x] of 255 */

static void og_fill(bool evenodd, const struct og_clip *clip, og_span *span, void *ctx)
{
    static int32_t head[8192], live[OG_EDGES];
    static uint16_t sum[OG_WIDE + 2];
    static uint8_t cover[OG_WIDE + 2];
    int top = 1 << 30, bot = -(1 << 30), nlive = 0;
    og_shut();
    for (int i = 0; i < og_n; i++)
        top = MIN(top, og_e[i].y0), bot = MAX(bot, og_e[i].y1);
    if (!og_n)
        return;
    int y0 = MAX(top >> 8, clip->y0), y1 = MIN((bot + 255) >> 8, clip->y1), X0 = clip->x0, X1 = MIN(clip->x1, OG_WIDE);
    if (y1 <= y0 || X1 <= X0 || y1 - y0 > 8192)
        return;
    int sub = y1 - y0 > 100 ? 4 : 8, step = 256 / sub, full = 65280 / sub;      /* lines looked at in each row of pixels */
    for (int i = 0; i < y1 - y0; i++)
        head[i] = -1;
    for (int i = 0; i < og_n; i++) {
        int r = MAX(og_e[i].y0 >> 8, y0);
        if (r >= y1 || og_e[i].y1 <= y0 * 256)
            continue;
        og_e[i].next = head[r - y0];
        head[r - y0] = i;
    }
    for (int y = y0; y < y1; y++) {
        for (int i = head[y - y0]; i >= 0; i = og_e[i].next)
            live[nlive++] = i;
        int lo = X1, hi = X0 - 1;
        for (int s = 0; s < sub; s++) {
            int32_t sy = y * 256 + step / 2 + s * step;
            static int32_t cx[OG_CROSS];
            static int8_t cd[OG_CROSS];
            int nx = 0;
            for (int q = 0; q < nlive; q++) {
                const struct og_edge *e = &og_e[live[q]];
                if (e->y1 <= sy) {
                    live[q--] = live[--nlive];
                    continue;
                }
                if (e->y0 > sy || nx >= OG_CROSS)
                    continue;
                int32_t x = e->x0 + (int32_t)((int64_t)(e->x1 - e->x0) * (sy - e->y0) / (e->y1 - e->y0));
                int at = nx++;
                while (at && cx[at - 1] > x)
                    cx[at] = cx[at - 1], cd[at] = cd[at - 1], at--;
                cx[at] = x, cd[at] = og_dir[live[q]];
            }
            int wind = 0;
            for (int i = 0; i + 1 < nx; i++) {
                wind += cd[i];
                if (evenodd ? !((i + 1) & 1) : !wind)
                    continue;
                int a = MAX(cx[i], X0 * 256), b = MIN(cx[i + 1], X1 * 256);
                if (b <= a)
                    continue;
                int pa = a >> 8, pb = (b - 1) >> 8;
                lo = MIN(lo, pa), hi = MAX(hi, pb);
                if (pa == pb) {
                    sum[pa] = (uint16_t)(sum[pa] + (b - a) * full / 256);
                } else {
                    sum[pa] = (uint16_t)(sum[pa] + (256 - (a & 255)) * full / 256);
                    for (int p = pa + 1; p < pb; p++)
                        sum[p] = (uint16_t)(sum[p] + full);
                    sum[pb] = (uint16_t)(sum[pb] + (b - pb * 256) * full / 256);
                }
            }
        }
        if (hi < lo)
            continue;
        const uint8_t *m = clip->mask ? clip->mask->m + (size_t)y * (size_t)clip->mask->w : NULL;
        for (int x = lo; x <= hi; x++) {
            int c = MIN((sum[x] + 128) >> 8, 255);
            sum[x] = 0;
            cover[x] = (uint8_t)(m ? c * m[x] / 255 : c);
        }
        span(ctx, y, lo, hi + 1, cover);
    }
}

/* ---- fonts ---- */
enum { OF_NONE, OF_TRUETYPE, OF_CFF, OF_TYPE1 };
struct slice { const uint8_t *p; uint32_t n; };
struct ofont {
    int kind;
    struct slice d;                     /* the file; type 1: the decrypted part */
    int upem, nglyphs;
    struct slice glyf, loca, cmap, hmtx, post;          /* TrueType */
    int longloca, nhm;
    struct slice chars, gsubr, lsubr, charset, strings, fdselect, fdarray;     /* CFF: INDEXes whole */
    int cset, enc;
    bool cid;
    uint32_t (*t1g)[2], (*t1s)[2];      /* type 1: where each glyph's name and each subroutine's code are */
    uint16_t *t1len, *t1slen;
    uint8_t *t1name;                    /* a name's length */
    int nsub, leniv;
    int16_t t1enc[256];                 /* its own encoding: glyphs, -1 */
    uint8_t *own;                       /* memory to give back */
};
static uint32_t os_16(struct slice s, uint32_t o) { return o + 2 <= s.n && o + 2 > o ? (uint32_t)(s.p[o] << 8 | s.p[o + 1]) : 0; }
static int os_s16(struct slice s, uint32_t o) { return (int16_t)os_16(s, o); }
static uint32_t os_32(struct slice s, uint32_t o) { return os_16(s, o) << 16 | os_16(s, o + 2); }
static int os_8(struct slice s, uint32_t o) { return o < s.n ? s.p[o] : 0; }
static struct slice os_sub(struct slice s, uint32_t o, uint32_t n)
{
    return o > s.n ? (struct slice){ s.p, 0 } : (struct slice){ s.p + o, MIN(n, s.n - o) };
}

/* Where a glyph goes: units of the font to the page. */
struct og_place { struct mat m; int upem; };
static void og_at(const struct og_place *g, int64_t x, int64_t y, int32_t *ox, int32_t *oy)     /* x, y in 1/65536 units */
{
    __int128 px = (__int128)x * g->m.a + (__int128)y * g->m.c, py = (__int128)x * g->m.b + (__int128)y * g->m.d;
    *ox = og_px((fx_clamp(px >> 16)) / g->upem + g->m.e);
    *oy = og_px((fx_clamp(py >> 16)) / g->upem + g->m.f);
}
static void og_gmove(const struct og_place *g, int64_t x, int64_t y) { int32_t a, b; og_at(g, x, y, &a, &b); og_move(a, b); }
static void og_gline(const struct og_place *g, int64_t x, int64_t y) { int32_t a, b; og_at(g, x, y, &a, &b); og_line(a, b); }
static void og_gcurve(const struct og_place *g, int64_t x1, int64_t y1, int64_t x2, int64_t y2, int64_t x3, int64_t y3)
{
    int32_t a, b, c, d, e, f;
    og_at(g, x1, y1, &a, &b), og_at(g, x2, y2, &c, &d), og_at(g, x3, y3, &e, &f);
    og_curve(a, b, c, d, e, f);
}

/* TrueType: a glyph, its points through the 2x2 t (1/16384) and moved */
static void tt_glyph(const struct ofont *f, const struct og_place *g, int id, const int32_t t[6], int depth, int *budget)
{
    uint32_t a, b;
    if (id < 0 || id >= f->nglyphs || depth > 6 || --*budget < 0)
        return;
    if (f->longloca)
        a = os_32(f->loca, (uint32_t)id * 4), b = os_32(f->loca, (uint32_t)id * 4 + 4);
    else
        a = os_16(f->loca, (uint32_t)id * 2) * 2, b = os_16(f->loca, (uint32_t)id * 2 + 2) * 2;
    if (b <= a || b > f->glyf.n)
        return;
    struct slice s = os_sub(f->glyf, a, b - a);
    int nc = os_s16(s, 0);
    uint32_t o = 10;
    if (nc < 0) {                       /* made of others */
        int flags;
        do {
            flags = (int)os_16(s, o);
            int sub = (int)os_16(s, o + 2);
            int32_t dx, dy, m[4] = { 16384, 0, 0, 16384 };
            o += 4;
            if (flags & 1)
                dx = os_s16(s, o), dy = os_s16(s, o + 2), o += 4;
            else
                dx = (int8_t)os_8(s, o), dy = (int8_t)os_8(s, o + 1), o += 2;
            if (!(flags & 2))
                dx = dy = 0;            /* by matching points: rare */
            if (flags & 8)
                m[0] = m[3] = os_s16(s, o), o += 2;
            else if (flags & 0x40)
                m[0] = os_s16(s, o), m[3] = os_s16(s, o + 2), o += 4;
            else if (flags & 0x80)
                for (int i = 0; i < 4; i++, o += 2)
                    m[i] = os_s16(s, o);
            int32_t n[6] = { (int32_t)(((int64_t)m[0] * t[0] + (int64_t)m[1] * t[2]) >> 14), (int32_t)(((int64_t)m[0] * t[1] + (int64_t)m[1] * t[3]) >> 14),
                             (int32_t)(((int64_t)m[2] * t[0] + (int64_t)m[3] * t[2]) >> 14), (int32_t)(((int64_t)m[2] * t[1] + (int64_t)m[3] * t[3]) >> 14),
                             (int32_t)((((int64_t)dx * t[0] + (int64_t)dy * t[2]) >> 14) + t[4]), (int32_t)((((int64_t)dx * t[1] + (int64_t)dy * t[3]) >> 14) + t[5]) };
            tt_glyph(f, g, sub, n, depth + 1, budget);
        } while ((flags & 0x20) && o < s.n);
        return;
    }
    int np = nc ? (int)os_16(s, 10 + (uint32_t)(nc - 1) * 2) + 1 : 0;
    static uint8_t fl[4096];
    static int32_t px[4096], py[4096];
    if (np <= 0 || np > 4096)
        return;
    o += (uint32_t)nc * 2;
    o += 2 + os_16(s, o);
    for (int i = 0; i < np;) {
        int k = os_8(s, o++), r = k & 8 ? os_8(s, o++) + 1 : 1;
        while (r-- && i < np)
            fl[i++] = (uint8_t)k;
        if (o > s.n)
            return;
    }
    for (int axis = 0, v = 0; axis < 2; axis++, v = 0)
        for (int i = 0; i < np; i++) {
            int sh = axis ? 4 : 2, sm = axis ? 32 : 16;
            if (fl[i] & sh)
                v += fl[i] & sm ? os_8(s, o) : -os_8(s, o), o++;
            else if (!(fl[i] & sm))
                v += os_s16(s, o), o += 2;
            (axis ? py : px)[i] = v;
        }
    for (int c = 0, from = 0; c < nc; c++) {
        int to = (int)os_16(s, 10 + (uint32_t)c * 2), n = to - from + 1;
        if (to >= np || n < 1)
            return;
        /* each point through t; between two off the curve is one on it */
#define TT_X(i) (((int64_t)px[from + (i) % n] * t[0] + (int64_t)py[from + (i) % n] * t[2]) * 4 + (int64_t)t[4] * 65536)
#define TT_Y(i) (((int64_t)px[from + (i) % n] * t[1] + (int64_t)py[from + (i) % n] * t[3]) * 4 + (int64_t)t[5] * 65536)
        int first = 0;
        while (first < n && !(fl[from + first] & 1))
            first++;
        int64_t cx, cy;                 /* the pen */
        if (first == n)
            first = 0, cx = (TT_X(0) + TT_X(n - 1)) / 2, cy = (TT_Y(0) + TT_Y(n - 1)) / 2;
        else
            cx = TT_X(first), cy = TT_Y(first), first++;
        int64_t sx = cx, sy = cy;
        og_gmove(g, cx, cy);
        for (int i = 0; i < n; i++) {
            int k = first + i;
            if (fl[from + k % n] & 1) {
                cx = TT_X(k), cy = TT_Y(k);
                og_gline(g, cx, cy);
                continue;
            }
            int64_t qx = TT_X(k), qy = TT_Y(k), ex, ey;
            if (i == n - 1)
                ex = sx, ey = sy;
            else if (fl[from + (k + 1) % n] & 1)
                ex = TT_X(k + 1), ey = TT_Y(k + 1), i++;
            else
                ex = (qx + TT_X(k + 1)) / 2, ey = (qy + TT_Y(k + 1)) / 2;
            og_gcurve(g, cx + (qx - cx) * 2 / 3, cy + (qy - cy) * 2 / 3, ex + (qx - ex) * 2 / 3, ey + (qy - ey) * 2 / 3, ex, ey);
            cx = ex, cy = ey;
        }
        og_shut();
        from = to + 1;
    }
}

/* A character in the cmap subtable at o; 0: not there */
static int tt_sub(struct slice s, uint32_t c)
{
    switch (os_16(s, 0)) {
    case 0: return c < 256 ? os_8(s, 6 + c) : 0;
    case 4: {
        uint32_t n = os_16(s, 6) / 2, a = 0, b = n;
        while (a < b) {
            uint32_t m = (a + b) / 2;
            if (os_16(s, 14 + m * 2) < c)
                a = m + 1;
            else
                b = m;
        }
        uint32_t st = os_16(s, 16 + n * 2 + a * 2), delta = os_16(s, 16 + n * 4 + a * 2), ro = 16 + n * 6 + a * 2, r = os_16(s, ro);
        if (a >= n || c > 0xffff || st > c)
            return 0;
        if (!r)
            return (int)((c + delta) & 0xffff);
        uint32_t gl = os_16(s, ro + r + (c - st) * 2);
        return gl ? (int)((gl + delta) & 0xffff) : 0;
    }
    case 6: return c >= os_16(s, 6) && c < os_16(s, 6) + os_16(s, 8) ? (int)os_16(s, 10 + (c - os_16(s, 6)) * 2) : 0;
    case 12:
        for (uint32_t i = 0, n = MIN(os_32(s, 12), s.n / 12); i < n; i++)
            if (c >= os_32(s, 16 + i * 12) && c <= os_32(s, 20 + i * 12))
                return (int)(os_32(s, 24 + i * 12) + c - os_32(s, 16 + i * 12));
        return 0;
    default: return 0;
    }
}
static int tt_cmap(const struct ofont *f, int plat, int enc, uint32_t c)       /* enc -1: any */
{
    for (uint32_t i = 0, n = os_16(f->cmap, 2); i < n && i < 64; i++) {
        uint32_t o = 4 + i * 8;
        if ((int)os_16(f->cmap, o) != plat || (enc >= 0 && (int)os_16(f->cmap, o + 2) != enc))
            continue;
        int g = tt_sub(os_sub(f->cmap, os_32(f->cmap, o + 4), 0xffffffff), c);
        if (g > 0)
            return g;
    }
    return 0;
}
static bool tt_has(const struct ofont *f, int plat, int enc)
{
    for (uint32_t i = 0, n = os_16(f->cmap, 2); i < n && i < 64; i++)
        if ((int)os_16(f->cmap, 4 + i * 8) == plat && (int)os_16(f->cmap, 6 + i * 8) == enc)
            return true;
    return false;
}

/* ---- CFF ---- */
static uint32_t cff_end(struct slice s, uint32_t o)     /* past the INDEX at o */
{
    uint32_t n = os_16(s, o), z = (uint32_t)os_8(s, o + 2), last = 0;
    if (!n)
        return o + 2;
    for (uint32_t i = 0; i < z && i < 4; i++)
        last = last << 8 | (uint32_t)os_8(s, o + 3 + n * z + i);
    return o + 2 + (n + 1) * z + last > o ? o + 2 + (n + 1) * z + last : s.n;
}
static struct slice cff_item(struct slice ix, uint32_t i)
{
    uint32_t n = os_16(ix, 0), z = (uint32_t)os_8(ix, 2), a = 0, b = 0;
    if (i >= n || z < 1 || z > 4)
        return (struct slice){ ix.p, 0 };
    for (uint32_t k = 0; k < z; k++)
        a = a << 8 | (uint32_t)os_8(ix, 3 + i * z + k), b = b << 8 | (uint32_t)os_8(ix, 3 + (i + 1) * z + k);
    return b > a && a ? os_sub(ix, 2 + (n + 1) * z + a, b - a) : (struct slice){ ix.p, 0 };
}
/* A DICT's operator `op` (12 x as 0xc00 | x): its operands; how many, or -1 */
static int cff_dict(struct slice d, int op, int32_t *v, int most)
{
    int32_t st[48];
    int n = 0;
    for (uint32_t i = 0; i < d.n;) {
        int b = d.p[i++];
        if (b <= 21) {
            int k = b == 12 ? 0xc00 | os_8(d, i++) : b;
            if (k == op) {
                for (int j = 0; j < n && j < most; j++)
                    v[j] = st[j];
                return n;
            }
            n = 0;
            continue;
        }
        int32_t x = 0;
        if (b == 28)
            x = os_s16(d, i), i += 2;
        else if (b == 29)
            x = (int32_t)os_32(d, i), i += 4;
        else if (b == 30) {             /* a real: kept as millionths */
            int64_t m = 0;
            int e = 0, dot = 0, mode = 0, ex = 0, neg = 0;
            for (bool go = true; go && i < d.n; i++)
                for (int h = 4; h >= 0 && go; h -= 4) {
                    int c = d.p[i] >> h & 15;
                    if (c < 10) {
                        if (mode)
                            ex = MIN(ex * 10 + c, 99);
                        else if (m < 100000000000LL)
                            m = m * 10 + c, e -= dot;
                    } else if (c == 10) dot = 1;
                    else if (c == 11) mode = 1;
                    else if (c == 12) mode = -1;
                    else if (c == 14) neg = 1;
                    else if (c == 15) go = false;
                }
            e += mode * ex + 6;
            while (e > 0 && m < 1000000000000LL)
                m *= 10, e--;
            while (e < 0 && m)
                m /= 10, e++;
            x = (int32_t)(neg ? -m : m);
        } else if (b >= 32 && b <= 246)
            x = b - 139;
        else if (b >= 247 && b <= 250)
            x = (b - 247) * 256 + os_8(d, i++) + 108;
        else if (b >= 251 && b <= 254)
            x = -(b - 251) * 256 - os_8(d, i++) - 108;
        if (n < 48)
            st[n++] = x;
    }
    return -1;
}
static struct slice cff_subrs(struct slice d, struct slice dict)        /* a DICT's Private's Subrs */
{
    int32_t v[2] = { 0, 0 }, o = 0;
    if (cff_dict(dict, 18, v, 2) < 2 || v[0] < 0 || v[1] < 0)
        return (struct slice){ d.p, 0 };
    struct slice pr = os_sub(d, (uint32_t)v[1], (uint32_t)v[0]);
    return cff_dict(pr, 19, &o, 1) > 0 && o > 0 ? os_sub(d, (uint32_t)v[1] + (uint32_t)o, 0xffffffff) : (struct slice){ d.p, 0 };
}
static int cff_sid(const struct ofont *f, int g)        /* a glyph's name (or CID) */
{
    struct slice c = f->charset;
    if (g <= 0)
        return 0;
    if (f->cset <= 2)
        return f->cset == 0 && g < 229 ? g : 0; /* ISOAdobe; the expert sets are not for reading */
    int fmt = os_8(c, 0);
    if (!fmt)
        return (int)os_16(c, 1 + (uint32_t)(g - 1) * 2);
    for (uint32_t o = 1, at = 1; o < c.n;) {
        uint32_t first = os_16(c, o), left = fmt == 1 ? (uint32_t)os_8(c, o + 2) : os_16(c, o + 2);
        if ((uint32_t)g <= at + left)
            return (int)(first + (uint32_t)g - at);
        at += left + 1;
        o += fmt == 1 ? 3 : 4;
    }
    return 0;
}
static int cff_by_cid(const struct ofont *f, int cid)
{
    if (!f->cid || !cid)
        return cid;
    struct slice c = f->charset;
    int fmt = os_8(c, 0);
    if (f->cset <= 2)
        return cid;
    if (!fmt) {
        for (int g = 1; g < f->nglyphs; g++)
            if ((int)os_16(c, 1 + (uint32_t)(g - 1) * 2) == cid)
                return g;
        return 0;
    }
    for (uint32_t o = 1, at = 1; o < c.n && at < (uint32_t)f->nglyphs;) {
        int first = (int)os_16(c, o), left = fmt == 1 ? os_8(c, o + 2) : (int)os_16(c, o + 2);
        if (cid >= first && cid <= first + left)
            return (int)at + cid - first;
        at += (uint32_t)left + 1;
        o += fmt == 1 ? 3 : 4;
    }
    return 0;
}

/* ---- charstrings, both kinds ---- */
struct cs {
    const struct ofont *f;
    const struct og_place *g;
    int64_t st[64], x, y, ps[8], fx[16], ax, ay;        /* 1/65536 units; ps: PostScript's stack; fx: a flex's points; ax: an accent's place */
    int64_t tr[32];
    int n, nps, nfx, hints, budget;
    bool open, width, done, flex;
    struct slice lsubr;
};
static void cs_go(struct cs *c, int64_t dx, int64_t dy) { c->x += dx, c->y += dy; }
static void cs_move(struct cs *c, int64_t dx, int64_t dy)
{
    cs_go(c, dx, dy);
    og_gmove(c->g, c->x + c->ax, c->y + c->ay);
}
static void cs_line(struct cs *c, int64_t dx, int64_t dy)
{
    cs_go(c, dx, dy);
    og_gline(c->g, c->x + c->ax, c->y + c->ay);
}
static void cs_curve(struct cs *c, int64_t a, int64_t b, int64_t p, int64_t q, int64_t r, int64_t s)
{
    int64_t x1 = c->x + a, y1 = c->y + b, x2 = x1 + p, y2 = y1 + q;
    c->x = x2 + r, c->y = y2 + s;
    og_gcurve(c->g, x1 + c->ax, y1 + c->ay, x2 + c->ax, y2 + c->ay, c->x + c->ax, c->y + c->ay);
}
static int of_standard(int code);       /* the unicode of StandardEncoding's code */
static int of_by_unicode(const struct ofont *f, uint32_t u);

static void t2_run(struct cs *c, struct slice s, int depth);
static void cs_accented(struct cs *c, int64_t dx, int64_t dy, int base, int accent, int depth)
{
    int part[2] = { of_by_unicode(c->f, (uint32_t)of_standard(base)), of_by_unicode(c->f, (uint32_t)of_standard(accent)) };
    for (int i = 0; i < 2 && depth < 8; i++) {
        struct cs k = { .f = c->f, .g = c->g, .budget = c->budget, .lsubr = c->lsubr, .ax = i ? dx : 0, .ay = i ? dy : 0 };
        if (c->f->kind == OF_CFF && part[i] > 0)
            t2_run(&k, cff_item(c->f->chars, (uint32_t)part[i]), 8);
        og_shut();
    }
}
static void t2_run(struct cs *c, struct slice s, int depth)
{
    int64_t *v = c->st;
    if (depth > 18)
        return;
    for (uint32_t i = 0; i < s.n && !c->done;) {
        int b = s.p[i++], n = c->n, k = 0;
        if (--c->budget < 0) {
            c->done = true;
            return;
        }
        if (b >= 32 || b == 28) {
            int64_t x;
            if (b == 28)
                x = (int64_t)os_s16(s, i) * 65536, i += 2;
            else if (b <= 246)
                x = (int64_t)(b - 139) * 65536;
            else if (b <= 250)
                x = (int64_t)((b - 247) * 256 + os_8(s, i++) + 108) * 65536;
            else if (b <= 254)
                x = (int64_t)(-(b - 251) * 256 - os_8(s, i++) - 108) * 65536;
            else
                x = (int32_t)os_32(s, i), i += 4;
            if (n < 64)
                v[c->n++] = x;
            continue;
        }
        /* the first of these may have the width before its own numbers */
#define T2_WIDTH(own) do { if (!c->width) { c->width = true; if (own) { memmove(v, v + 1, sizeof *v * (size_t)(n - 1)); n--; } } } while (0)
        switch (b) {
        case 1: case 3: case 18: case 23:
            T2_WIDTH(n & 1);
            c->hints += n / 2;
            break;
        case 19: case 20:
            T2_WIDTH(n & 1);
            c->hints += n / 2;
            i += (uint32_t)(c->hints + 7) / 8;
            break;
        case 21:
            T2_WIDTH(n > 2);
            if (n >= 2)
                cs_move(c, v[n - 2], v[n - 1]);
            break;
        case 22: case 4:
            T2_WIDTH(n > 1);
            if (n >= 1)
                cs_move(c, b == 22 ? v[n - 1] : 0, b == 4 ? v[n - 1] : 0);
            break;
        case 5:
            for (; k + 1 < n; k += 2)
                cs_line(c, v[k], v[k + 1]);
            break;
        case 6: case 7:
            for (bool h = b == 6; k < n; k++, h = !h)
                cs_line(c, h ? v[k] : 0, h ? 0 : v[k]);
            break;
        case 8: case 24:
            for (; k + 5 < n; k += 6)
                cs_curve(c, v[k], v[k + 1], v[k + 2], v[k + 3], v[k + 4], v[k + 5]);
            if (b == 24 && k + 1 < n)
                cs_line(c, v[k], v[k + 1]);
            break;
        case 25:
            for (; k + 7 < n; k += 2)
                cs_line(c, v[k], v[k + 1]);
            if (k + 5 < n)
                cs_curve(c, v[k], v[k + 1], v[k + 2], v[k + 3], v[k + 4], v[k + 5]);
            break;
        case 26: case 27: {
            int64_t extra = n & 1 ? v[k++] : 0;
            for (; k + 3 < n; k += 4, extra = 0)
                if (b == 26)
                    cs_curve(c, extra, v[k], v[k + 1], v[k + 2], 0, v[k + 3]);
                else
                    cs_curve(c, v[k], extra, v[k + 1], v[k + 2], v[k + 3], 0);
            break;
        }
        case 30: case 31:
            for (bool h = b == 31; k + 3 < n; k += 4, h = !h) {
                int64_t last = n - k == 5 ? v[k + 4] : 0;
                if (h)
                    cs_curve(c, v[k], 0, v[k + 1], v[k + 2], last, v[k + 3]);
                else
                    cs_curve(c, 0, v[k], v[k + 1], v[k + 2], v[k + 3], last);
            }
            break;
        case 10: case 29: {
            struct slice ix = b == 29 ? c->f->gsubr : c->lsubr;
            int count = (int)os_16(ix, 0), bias = count < 1240 ? 107 : count < 33900 ? 1131 : 32768;
            if (!n)
                break;
            int at = (int)(v[--c->n] >> 16) + bias;
            if (at >= 0)
                t2_run(c, cff_item(ix, (uint32_t)at), depth + 1);
            continue;
        }
        case 11: return;
        case 14:
            T2_WIDTH(n == 1 || n == 5);
            if (n >= 4)
                cs_accented(c, v[0], v[1], (int)(v[2] >> 16), (int)(v[3] >> 16), depth);
            c->done = true;
            break;
        case 12: {
            int op = os_8(s, i++);
            if (op == 35 && n >= 12) {
                cs_curve(c, v[0], v[1], v[2], v[3], v[4], v[5]);
                cs_curve(c, v[6], v[7], v[8], v[9], v[10], v[11]);
            } else if (op == 34 && n >= 7) {
                cs_curve(c, v[0], 0, v[1], v[2], v[3], 0);
                cs_curve(c, v[4], 0, v[5], -v[2], v[6], 0);
            } else if (op == 36 && n >= 9) {
                cs_curve(c, v[0], v[1], v[2], v[3], v[4], 0);
                cs_curve(c, v[5], 0, v[6], v[7], v[8], -(v[1] + v[3] + v[7]));
            } else if (op == 37 && n >= 11) {
                int64_t dx = v[0] + v[2] + v[4] + v[6] + v[8], dy = v[1] + v[3] + v[5] + v[7] + v[9];
                bool h = ABS(dx) > ABS(dy);
                cs_curve(c, v[0], v[1], v[2], v[3], v[4], v[5]);
                cs_curve(c, v[6], v[7], v[8], v[9], h ? v[10] : -dx, h ? -dy : v[10]);
            } else {                    /* arithmetic, which few fonts have */
                int64_t p = n > 1 ? v[n - 2] : 0, q = n > 0 ? v[n - 1] : 0, r = 0;
                int used = op == 9 || op == 14 || op == 18 || op == 26 || op == 27 ? 1 : 2, made = 1;
                if (n < used && op != 23)
                    break;
                switch (op) {
                case 9: r = q < 0 ? -q : q; break;
                case 10: r = p + q; break;
                case 11: r = p - q; break;
                case 12: r = q ? p * 65536 / q : 0; break;
                case 14: r = -q; break;
                case 24: r = (p >> 8) * (q >> 8); break;
                case 18: made = 0; break;
                case 27: used = 0, r = q; break;
                case 28: v[n - 2] = q, v[n - 1] = p, used = made = 0; break;
                case 20: if (q >= 0 && q >> 16 < 32) c->tr[q >> 16] = p; made = 0; break;
                case 21: used = 1, r = q >= 0 && q >> 16 < 32 ? c->tr[q >> 16] : 0; break;
                case 23: used = 0, r = 32768; break;
                default: made = used = 0; c->n = 0; continue;
                }
                c->n = n - used;
                if (made && c->n < 64)
                    v[c->n++] = r;
                continue;
            }
            break;
        }
        default: break;
        }
        c->n = 0;
    }
}

/* ---- Type 1 ---- */
static void t1_run(struct cs *c, struct slice s, int depth)
{
    int64_t *v = c->st;
    uint32_t key = 4330;
    if (depth > 12)
        return;
    int skip = c->f->leniv;
    static uint8_t dec[13][65536 / 16];
    uint8_t *d = dec[depth];
    uint32_t dn = 0;
    if (skip < 0) {
        dn = MIN(s.n, (uint32_t)sizeof dec[0]);
        memcpy(d, s.p, dn);
    } else {
        for (uint32_t i = 0; i < s.n; i++) {
            uint8_t p = (uint8_t)(s.p[i] ^ key >> 8);
            key = ((s.p[i] + key) * 52845 + 22719) & 0xffff;
            if (skip > 0)
                skip--;
            else if (dn < sizeof dec[0])
                d[dn++] = p;
        }
    }
    struct slice t = { d, dn };
    for (uint32_t i = 0; i < dn && !c->done;) {
        int b = d[i++], n = c->n;
        if (--c->budget < 0) {
            c->done = true;
            return;
        }
        if (b >= 32) {
            int64_t x = b <= 246 ? b - 139 : b <= 250 ? (b - 247) * 256 + os_8(t, i++) + 108 : b <= 254 ? -(b - 251) * 256 - os_8(t, i++) - 108 : (int32_t)os_32(t, i);
            i += b == 255 ? 4 : 0;
            if (n < 64)
                v[c->n++] = x * 65536;
            continue;
        }
        switch (b) {
        case 13: if (n >= 2) c->x = v[0], c->y = 0; break;
        case 9: og_shut(); break;
        case 5: if (n >= 2) cs_line(c, v[0], v[1]); break;
        case 6: if (n >= 1) cs_line(c, v[0], 0); break;
        case 7: if (n >= 1) cs_line(c, 0, v[0]); break;
        case 8: if (n >= 6) cs_curve(c, v[0], v[1], v[2], v[3], v[4], v[5]); break;
        case 30: if (n >= 4) cs_curve(c, 0, v[0], v[1], v[2], v[3], 0); break;
        case 31: if (n >= 4) cs_curve(c, v[0], 0, v[1], v[2], 0, v[3]); break;
        case 21: case 22: case 4: {
            int64_t dx = b == 4 || n < 1 ? 0 : v[b == 21 && n >= 2 ? n - 2 : n - 1], dy = b == 22 || n < 1 ? 0 : v[n - 1];
            if (c->flex)
                cs_go(c, dx, dy);
            else
                cs_move(c, dx, dy);
            break;
        }
        case 10: {
            if (!n)
                break;
            int64_t at = v[--c->n] >> 16;
            if (at >= 0 && at < c->f->nsub)
                t1_run(c, os_sub(c->f->d, c->f->t1s[at][0], c->f->t1slen[at]), depth + 1);
            continue;
        }
        case 11: return;
        case 14: c->done = true; break;
        case 12: {
            int op = os_8(t, i++);
            if (op == 12 && n >= 2) {
                v[n - 2] = v[n - 1] ? v[n - 2] * 65536 / v[n - 1] : 0;
                c->n--;
                continue;
            } else if (op == 16) {      /* callothersubr */
                if (n < 2)
                    break;
                int which = (int)(v[n - 1] >> 16), args = (int)(v[n - 2] >> 16);
                c->n = n -= 2;
                args = MIN(MAX(args, 0), n);
                c->nps = 0;
                if (which == 1) {
                    c->flex = true, c->nfx = 0;
                } else if (which == 2) {
                    if (c->nfx + 1 < 16)
                        c->fx[c->nfx++] = c->x, c->fx[c->nfx++] = c->y;
                } else if (which == 0 && c->nfx >= 14) {        /* seven points: the first is only where they are measured from */
                    const int64_t *p = c->fx + 2;
                    int64_t ax = c->ax, ay = c->ay;
                    og_gcurve(c->g, p[0] + ax, p[1] + ay, p[2] + ax, p[3] + ay, p[4] + ax, p[5] + ay);
                    og_gcurve(c->g, p[6] + ax, p[7] + ay, p[8] + ax, p[9] + ay, p[10] + ax, p[11] + ay);
                    c->flex = false;
                    c->ps[c->nps++] = c->y, c->ps[c->nps++] = c->x;
                } else if (which == 3) {
                    c->ps[c->nps++] = 3 * 65536;
                } else {
                    for (int k = 0; k < args && c->nps < 8; k++)
                        c->ps[c->nps++] = v[n - 1 - k];
                }
                c->n = n - args;
                continue;
            } else if (op == 17) {      /* pop */
                if (n < 64)
                    v[c->n++] = c->nps ? c->ps[--c->nps] : 0;
                continue;
            } else if (op == 33 && n >= 2) {
                c->x = v[0], c->y = v[1];
            } else if (op == 7 && n >= 4) {
                c->x = v[0], c->y = v[1];
            } else if (op == 6 && n >= 5) {     /* an accented letter: asb adx ady base accent */
                int part[2] = { of_by_unicode(c->f, (uint32_t)of_standard((int)(v[3] >> 16))), of_by_unicode(c->f, (uint32_t)of_standard((int)(v[4] >> 16))) };
                int64_t dx = c->x - v[0] + v[1], dy = v[2];
                for (int k = 0; k < 2 && depth < 6; k++) {
                    struct cs m = { .f = c->f, .g = c->g, .budget = c->budget / 2, .ax = k ? dx : 0, .ay = k ? dy : 0 };
                    if (part[k] >= 0 && part[k] < c->f->nglyphs)
                        t1_run(&m, os_sub(c->f->d, c->f->t1g[part[k]][1], c->f->t1len[part[k]]), 7);
                    og_shut();
                }
                c->done = true;
            }
            break;
        }
        default: break;                 /* hints */
        }
        c->n = 0;
    }
}

static void of_glyph(const struct ofont *f, int id, const struct og_place *g)   /* added to the path */
{
    if (id < 0 || id >= f->nglyphs)
        return;
    if (f->kind == OF_TRUETYPE) {
        static const int32_t one[6] = { 16384, 0, 0, 16384, 0, 0 };
        int budget = 64;
        tt_glyph(f, g, id, one, 0, &budget);
        return;
    }
    static struct cs c;
    memset(&c, 0, sizeof c);
    c.f = f, c.g = g, c.budget = 60000, c.lsubr = f->lsubr;
    if (f->kind == OF_CFF) {
        if (f->fdarray.n) {
            int fmt = os_8(f->fdselect, 0), fd = 0;
            if (!fmt)
                fd = os_8(f->fdselect, 1 + (uint32_t)id);
            else
                for (uint32_t i = 0, n = os_16(f->fdselect, 1); i < n; i++)
                    if ((int)os_16(f->fdselect, 3 + i * 3) <= id && id < (int)os_16(f->fdselect, 6 + i * 3))
                        fd = os_8(f->fdselect, 5 + i * 3);
            c.lsubr = cff_subrs(f->d, cff_item(f->fdarray, (uint32_t)fd));
        }
        t2_run(&c, cff_item(f->chars, (uint32_t)id), 0);
    } else if (f->kind == OF_TYPE1) {
        t1_run(&c, os_sub(f->d, f->t1g[id][1], f->t1len[id]), 0);
    }
    og_shut();
}
static int of_advance(const struct ofont *f, int id)    /* TrueType: in units; -1: not known */
{
    if (f->kind != OF_TRUETYPE || !f->nhm || id < 0)
        return -1;
    return (int)os_16(f->hmtx, (uint32_t)MIN(id, f->nhm - 1) * 4);
}

/* ---- names ---- */
struct of_name { uint16_t u; const char *s; };
#include "apps/galley/names.h"
static bool of_same(const uint8_t *a, uint32_t n, const char *b)
{
    for (uint32_t i = 0; i < n; i++)
        if (!b[i] || a[i] != (uint8_t)b[i])
            return false;
    return !b[n];
}
static uint32_t of_unicode(const uint8_t *s, uint32_t n)        /* a glyph's name as a character; 0: not known */
{
    for (uint32_t i = 1; i < n; i++)
        if (s[i] == '.')                /* a.alt */
            n = i;
    if (n >= 7 && s[0] == 'u' && s[1] == 'n' && s[2] == 'i') {
        uint32_t v = 0;
        for (int i = 3; i < 7; i++) {
            int c = s[i];
            c = c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if (c < 0)
                return 0;
            v = v << 4 | (uint32_t)c;
        }
        return v;
    }
    for (unsigned i = 0; i < sizeof of_names / sizeof *of_names; i++)
        if (of_same(s, n, of_names[i].s))
            return of_names[i].u;
    return 0;
}
static int of_standard(int code) { return code >= 32 && code < 127 ? (code == 39 ? 0x2019 : code == 96 ? 0x2018 : code) : code >= 161 && code < 252 ? of_std[code - 161] : 0; }

static int of_by_name(const struct ofont *f, const uint8_t *s, uint32_t n)      /* a glyph; -1: none */
{
    if (f->kind == OF_TYPE1) {
        for (int i = 0; i < f->nglyphs; i++)
            if (f->t1name[i] == n && !memcmp(f->d.p + f->t1g[i][0], s, n))
                return i;
        return -1;
    }
    if (f->kind == OF_CFF && !f->cid) {
        int sid = -1;
        for (int i = 0; i < 391; i++)
            if (of_same(s, n, of_cffstd[i]))
                sid = i;
        for (uint32_t i = 0, c = os_16(f->strings, 0); sid < 0 && i < c; i++) {
            struct slice k = cff_item(f->strings, i);
            if (k.n == n && !memcmp(k.p, s, n))
                sid = (int)i + 391;
        }
        for (int g = 0; sid >= 0 && g < f->nglyphs; g++)
            if (cff_sid(f, g) == sid)
                return g;
        return -1;
    }
    if (f->kind == OF_TRUETYPE && os_32(f->post, 0) == 0x20000) {
        uint32_t c = os_16(f->post, 32), o = 34 + c * 2;
        for (uint32_t k = 258; o < f->post.n && k < 65536; k++) {
            uint32_t len = (uint32_t)os_8(f->post, o++);
            if (len == n && o + n <= f->post.n && !memcmp(f->post.p + o, s, n)) {
                for (uint32_t g = 0; g < c; g++)
                    if (os_16(f->post, 34 + g * 2) == k)
                        return (int)g;
            }
            o += len;
        }
    }
    return -1;
}
static int of_by_unicode(const struct ofont *f, uint32_t u)     /* -1: none */
{
    if (!u)
        return -1;
    if (f->kind == OF_TRUETYPE) {
        int g = tt_cmap(f, 3, 10, u);
        g = g ? g : tt_cmap(f, 3, 1, u);
        g = g ? g : tt_cmap(f, 0, -1, u);
        return g ? g : -1;
    }
    for (unsigned i = 0; i < sizeof of_names / sizeof *of_names; i++)
        if (of_names[i].u == u) {
            int g = of_by_name(f, (const uint8_t *)of_names[i].s, (uint32_t)strlen(of_names[i].s));
            if (g >= 0)
                return g;
        }
    return -1;
}
static int of_builtin(const struct ofont *f, int code)          /* by the font's own encoding; -1 */
{
    if (f->kind == OF_TYPE1)
        return f->t1enc[code & 255];
    if (f->kind != OF_CFF || f->cid)
        return -1;
    if (f->enc <= 1)
        return of_by_unicode(f, (uint32_t)of_standard(code));
    struct slice e = os_sub(f->d, (uint32_t)f->enc, 0xffffffff);
    int fmt = os_8(e, 0), n = os_8(e, 1);
    uint32_t o = 2;
    int found = -1;
    if (!(fmt & 127)) {
        for (int i = 0; i < n; i++)
            if (os_8(e, o + (uint32_t)i) == code)
                found = i + 1;
        o += (uint32_t)n;
    } else {
        for (int i = 0, g = 1; i < n; i++, o += 2) {
            int first = os_8(e, o), left = os_8(e, o + 1);
            if (code >= first && code <= first + left)
                found = g + code - first;
            g += left + 1;
        }
    }
    if (fmt & 128)
        for (int i = 0, k = os_8(e, o); i < k; i++)
            if (os_8(e, o + 1 + (uint32_t)i * 3) == code)
                for (int g = 0; g < f->nglyphs; g++)
                    if (cff_sid(f, g) == (int)os_16(e, o + 2 + (uint32_t)i * 3))
                        return g;
    return found;
}

/* ---- opening ---- */
static bool cff_open(struct ofont *f, struct slice d)
{
    int32_t v[8];
    uint32_t o = (uint32_t)os_8(d, 2), names = o, tops = cff_end(d, names), strs = cff_end(d, tops), gs = cff_end(d, strs);
    struct slice top = cff_item(os_sub(d, tops, 0xffffffff), 0);
    f->kind = OF_CFF;
    f->d = d;
    f->strings = os_sub(d, strs, 0xffffffff);
    f->gsubr = os_sub(d, gs, 0xffffffff);
    f->upem = 1000;
    if (cff_dict(top, 17, v, 1) < 1 || v[0] <= 0)
        return false;
    f->chars = os_sub(d, (uint32_t)v[0], 0xffffffff);
    f->nglyphs = (int)os_16(f->chars, 0);
    if (cff_dict(top, 15, v, 1) > 0)
        f->cset = v[0];
    f->charset = os_sub(d, (uint32_t)f->cset, 0xffffffff);
    if (cff_dict(top, 16, v, 1) > 0)
        f->enc = v[0];
    f->lsubr = cff_subrs(d, top);
    if (cff_dict(top, 0xc07, v, 6) >= 6 && v[0] > 0)
        f->upem = MIN(MAX((1000000 + v[0] / 2) / v[0], 1), 32768);
    f->cid = cff_dict(top, 0xc1e, v, 3) >= 0;
    if (f->cid) {
        if (cff_dict(top, 0xc24, v, 1) > 0)
            f->fdarray = os_sub(d, (uint32_t)v[0], 0xffffffff);
        if (cff_dict(top, 0xc25, v, 1) > 0)
            f->fdselect = os_sub(d, (uint32_t)v[0], 0xffffffff);
        if (cff_dict(top, 0xc07, v, 6) < 6 && cff_dict(cff_item(f->fdarray, 0), 0xc07, v, 6) >= 6 && v[0] > 0)
            f->upem = MIN(MAX((1000000 + v[0] / 2) / v[0], 1), 32768);
    }
    return f->nglyphs > 0;
}
static bool tt_open(struct ofont *f, struct slice d)
{
    struct slice head = { d.p, 0 }, maxp = head, hhea = head, cff = head;
    uint32_t at = 0;
    if (os_32(d, 0) == 0x74746366)      /* ttcf */
        at = os_32(d, 12);
    f->d = d;
    for (uint32_t i = 0, n = os_16(d, at + 4); i < n && i < 64; i++) {
        uint32_t o = at + 12 + i * 16, tag = os_32(d, o);
        struct slice s = os_sub(d, os_32(d, o + 8), os_32(d, o + 12));
        switch (tag) {
        case 0x68656164: head = s; break;
        case 0x6d617870: maxp = s; break;
        case 0x68686561: hhea = s; break;
        case 0x676c7966: f->glyf = s; break;
        case 0x6c6f6361: f->loca = s; break;
        case 0x636d6170: f->cmap = s; break;
        case 0x686d7478: f->hmtx = s; break;
        case 0x706f7374: f->post = s; break;
        case 0x43464620: cff = s; break;
        default: break;
        }
    }
    if (cff.n)
        return cff_open(f, cff);
    f->kind = OF_TRUETYPE;
    f->upem = (int)os_16(head, 18);
    f->longloca = (int)os_16(head, 50);
    f->nglyphs = (int)os_16(maxp, 4);
    f->nhm = (int)os_16(hhea, 34);
    return f->upem > 0 && f->nglyphs > 0 && f->glyf.n && f->loca.n;
}
static uint32_t t1_find(struct slice s, uint32_t from, const char *w)   /* past w; 0: not there */
{
    uint32_t k = (uint32_t)strlen(w);
    for (uint32_t i = from; i + k <= s.n; i++)
        if (s.p[i] == (uint8_t)w[0] && !memcmp(s.p + i, w, k))
            return i + k;
    return 0;
}
static bool t1_ws(int c) { return c == ' ' || c == '\n' || c == '\r' || c == '\t' || c == 0; }
static int t1_int(struct slice s, uint32_t *o)
{
    int v = 0;
    while (*o < s.n && t1_ws(s.p[*o]))
        ++*o;
    bool neg = *o < s.n && s.p[*o] == '-';
    *o += neg;
    while (*o < s.n && s.p[*o] >= '0' && s.p[*o] <= '9')
        v = (v < 100000000 ? v * 10 : v) + s.p[(*o)++] - '0';
    return neg ? -v : v;
}
static bool t1_open(struct ofont *f, struct slice d)
{
    uint8_t *flat = NULL;
    if (d.n > 6 && d.p[0] == 0x80) {    /* a PFB: take its segments' headers away */
        uint32_t o = 0, k = 0;
        if (!(flat = og_alloc(d.n)))
            return false;
        while (o + 6 <= d.n && d.p[o] == 0x80 && (d.p[o + 1] == 1 || d.p[o + 1] == 2)) {
            uint32_t n = d.p[o + 2] | (uint32_t)d.p[o + 3] << 8 | (uint32_t)d.p[o + 4] << 16 | (uint32_t)d.p[o + 5] << 24;
            n = MIN(n, d.n - o - 6);
            memcpy(flat + k, d.p + o + 6, n);
            k += n, o += n + 6;
        }
        d = (struct slice){ flat, k };
    }
    uint32_t e = t1_find(d, 0, "eexec"), cap;
    if (!e) {
        og_free(flat);
        return false;
    }
    struct slice clear = { d.p, e };
    while (e < d.n && t1_ws(d.p[e]))
        e++;
    bool hex = d.n - e >= 4;
    for (uint32_t i = 0; i < 4 && hex; i++)
        hex = (d.p[e + i] >= '0' && d.p[e + i] <= '9') || ((d.p[e + i] | 32) >= 'a' && (d.p[e + i] | 32) <= 'f');
    enum { TG = 2048, TS = 8192 };
    cap = d.n - e + 1;
    f->own = og_alloc(cap + 16 + TG * 8 + TS * 8 + TG * 2 + TS * 2 + TG);
    if (!f->own) {
        og_free(flat);
        return false;
    }
    f->t1g = (void *)f->own, f->t1s = (void *)(f->own + TG * 8);
    f->t1len = (void *)(f->own + TG * 8 + TS * 8), f->t1slen = f->t1len + TG;
    f->t1name = (uint8_t *)(f->t1slen + TS);
    uint8_t *q = f->t1name + TG;
    uint32_t n = 0, key = 55665, k = 0;
    for (uint32_t i = e; i < d.n; i++) {
        int c = d.p[i];
        if (hex) {
            int a = c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1;
            if (a < 0)
                continue;
            if (!(k++ & 1)) {
                n = (uint32_t)a << 28 | (n & 0xfffffff);
                continue;
            }
            c = (int)(n >> 28) << 4 | a;
            n &= 0xfffffff;
        }
        q[n++] = (uint8_t)(c ^ (int)(key >> 8));
        key = (((uint32_t)c + key) * 52845 + 22719) & 0xffff;
    }
    n &= 0xfffffff;
    struct slice s = { q, n };
    f->kind = OF_TYPE1;
    f->d = s;
    f->upem = 1000;
    f->leniv = 4;
    uint32_t o = t1_find(s, 0, "/lenIV");
    if (o)
        f->leniv = t1_int(s, &o);
    o = t1_find(clear, 0, "/FontMatrix");
    while (o && o < clear.n && (t1_ws(clear.p[o]) || clear.p[o] == '['))
        o++;
    if (o && o < clear.n) {             /* 0.001 or 1e-3 or .00048828125 */
        int64_t m = 0, unit = 0;
        for (; o < clear.n && unit < 1000000000000LL; o++) {
            if (clear.p[o] == '.')
                unit = 1;
            else if (clear.p[o] >= '0' && clear.p[o] <= '9')
                m = m * 10 + clear.p[o] - '0', unit *= 10;
            else
                break;
        }
        if (m > 0 && unit > 1 && o < clear.n && clear.p[o] != 'e' && clear.p[o] != 'E')
            f->upem = (int)MIN(MAX((unit + m / 2) / m, 16), 32768);
    }
    uint32_t cs = t1_find(s, 0, "/CharStrings");
    o = t1_find(s, 0, "/Subrs");
    if (o && (!cs || o < cs)) {
        f->nsub = t1_int(s, &o);
        f->nsub = MIN(MAX(f->nsub, 0), TS);
        for (int i = 0; i < f->nsub; i++) {
            uint32_t p = t1_find(s, o, "dup");
            if (!p || (cs && p > cs))
                break;
            int at = t1_int(s, &p), len = t1_int(s, &p);
            while (p < s.n && t1_ws(s.p[p]))
                p++;
            while (p < s.n && !t1_ws(s.p[p]))
                p++;                    /* RD */
            p++;
            if (at < 0 || at >= f->nsub || len < 0 || len > 65535 || p + (uint32_t)len > s.n)
                break;
            f->t1s[at][0] = p, f->t1slen[at] = (uint16_t)len;
            o = p + (uint32_t)len;
        }
    }
    for (o = cs; o && o < s.n && f->nglyphs < TG;) {
        while (o < s.n && s.p[o] != '/' && !(s.p[o] == 'e' && o + 3 <= s.n && s.p[o + 1] == 'n' && s.p[o + 2] == 'd'))
            o++;
        if (o >= s.n || s.p[o] != '/')
            break;
        uint32_t nm = ++o;
        while (o < s.n && !t1_ws(s.p[o]))
            o++;
        uint32_t nl = o - nm;
        int len = t1_int(s, &o);
        while (o < s.n && t1_ws(s.p[o]))
            o++;
        while (o < s.n && !t1_ws(s.p[o]))
            o++;
        o++;
        if (len < 0 || len > 65535 || o + (uint32_t)len > s.n || nl > 255)
            break;
        f->t1g[f->nglyphs][0] = nm, f->t1g[f->nglyphs][1] = o;
        f->t1len[f->nglyphs] = (uint16_t)len;
        f->t1name[f->nglyphs++] = (uint8_t)nl;
        o += (uint32_t)len;
    }
    for (int i = 0; i < 256; i++)
        f->t1enc[i] = -1;
    o = t1_find(clear, 0, "/Encoding");
    uint32_t p = o;
    while (p && p < clear.n && t1_ws(clear.p[p]))
        p++;
    if (o && clear.n - p >= 16 && !memcmp(clear.p + p, "StandardEncoding", 16)) {
        for (int i = 0; i < 256; i++)
            f->t1enc[i] = (int16_t)of_by_unicode(f, (uint32_t)of_standard(i));
    } else {
        uint32_t stop = t1_find(clear, o, "readonly");
        while (o && (o = t1_find(clear, o, "dup")) != 0 && (!stop || o < stop)) {
            int c = t1_int(clear, &o);
            while (o < clear.n && t1_ws(clear.p[o]))
                o++;
            if (o >= clear.n || clear.p[o] != '/' || c < 0 || c > 255)
                continue;
            uint32_t a = ++o;
            while (o < clear.n && !t1_ws(clear.p[o]))
                o++;
            f->t1enc[c] = (int16_t)of_by_name(f, clear.p + a, o - a);
        }
    }
    og_free(flat);
    return f->nglyphs > 0;
}
static bool of_open(struct ofont *f, const uint8_t *p, uint32_t n)      /* p stays where it is while f is used */
{
    struct slice d = { p, n };
    uint32_t t = os_32(d, 0);
    memset(f, 0, sizeof *f);
    bool ok = t == 0x00010000 || t == 0x74727565 || t == 0x4f54544f || t == 0x74746366 ? tt_open(f, d) :
              n > 4 && p[0] == 1 && p[1] == 0 && p[2] < 16 ? cff_open(f, d) : t1_open(f, d);
    if (!ok) {
        og_free(f->own);
        memset(f, 0, sizeof *f);
    }
    return ok;
}
static void of_close(struct ofont *f)
{
    og_free(f->own);
    memset(f, 0, sizeof *f);
}
