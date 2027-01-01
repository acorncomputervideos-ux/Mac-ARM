#pragma once
/*
 * The Sunday Run's road, and how it looks (original code; docs/SUNDAYRUN.md).
 * A road is a row of short pieces, each with a bend and a height; what one
 * sees is worked out a line of the picture at a time, from the nearest
 * outward, with the ground's own texture on every line.
 */
enum { SEG = 250, AHEAD = 300, FOCAL = 240, HALF = 1700, EYE = 1000, NEARZ = 1480, CARZ = 1760 };
enum { G_GRASS, G_SAND, G_SEA, G_CITY, G_MOOR, G_SNOW };

/* ---- the hour ---- */
struct hour {
    uint32_t top, mid, low, light, haze, cloud, sun;    /* light: 0x80 is noon white */
    int16_t sun_x, sun_y, sun_r, dark, wet, rain, stars, mist;
};
static uint32_t chans(uint32_t a, uint32_t b, int t) { return mixed(a, b, t); }
static struct hour between(const struct hour *a, const struct hour *b, int t)   /* t of 256 */
{
    struct hour h;
#define C_(f) h.f = chans(a->f, b->f, t)
#define I_(f) h.f = (int16_t)(a->f + (b->f - a->f) * t / 256)
    C_(top), C_(mid), C_(low), C_(light), C_(haze), C_(cloud), C_(sun);
    I_(sun_x), I_(sun_y), I_(sun_r), I_(dark), I_(wet), I_(rain), I_(stars), I_(mist);
#undef C_
#undef I_
    return h;
}

/* ---- the road ---- */
/* bend: 16ths of a unit; mid: how far over the road is; twin: how far from it the other one is, where there are two */
struct seg { int16_t bend; int32_t y; uint8_t left, right; int32_t mid, twin; };
struct thing { int32_t at; int16_t x, pic; uint8_t flip, lamp, solid, other; }; /* other: by the other road;  at: which piece; x: 256 is the road's edge */
struct car { int32_t pos; int16_t x, pic, v; uint8_t lane, kind, near, other; };        /* somebody else's; pos in units */
enum { MOST_SEG = 9000, MOST_THING = 14000 };
static struct seg road[MOST_SEG];
static struct thing things[MOST_THING];
static int32_t first_thing[MOST_SEG + 1];
static int segs, nthings;

struct line { int32_t z; int32_t cx, hw, tw; int32_t seg; };        /* of the picture: how far, the road's middle and half width (16ths) */
static struct line lines[SH];
struct proj { int32_t x, y, hw, z, tw; int16_t clip; };              /* x, hw in 16ths of a dot */
static struct proj proj[AHEAD + 2];

struct view {
    int32_t pos; int x, rx, y;          /* rx: from the middle of the road it is on */ /* where the eye is: x in units from the middle, y above the sea */
    int hor, tick, drift;               /* the horizon; the clock; how far round the far hills have gone */
    struct hour h;
    int far1, far2, clouds;             /* the ribbons */
    bool beams;
};

static void sky(const struct view *v)
{
    const struct hour *h = &v->h;
    int hor = MIN(v->hor + 40, SH);
    for (int y = 0; y < hor; y++) {
        int t = y * 512 / MAX(v->hor, 1);
        uint32_t a = t < 256 ? h->top : h->mid, b = t < 256 ? h->mid : h->low;
        t = MIN(t < 256 ? t : t - 256, 256);
        uint32_t c[4];                          /* in steps, and the step between two is a pattern */
        for (int k = 0; k < 4; k++)
            c[k] = mixed(a, b, MIN(256, (t + bayer[y & 3][k] * 3 / 2) / 20 * 20));
        for (int x = 0; x < SW; x++)
            scr[y][x] = c[x & 3];
    }
    if (h->stars)
        for (int i = 0; i < 150; i++) {
            uint32_t r = hash2((uint32_t)i, 77);
            int x = (int)(((r % 960) + 9600 - (uint32_t)(v->drift >> 3)) % 960), y = (int)(r >> 10 & 127);
            if (x < SW && y < v->hor - 10)
                scr[y][x] = added(scr[y][x], 0xdfe6ff, h->stars * (int)(90 + (hash2(r, (uint32_t)v->tick >> 4) & 127)) >> 8);
        }
    int sx = h->sun_x - (v->drift >> 4) % 960, sy = v->hor - h->sun_y, r = h->sun_r;
    if (sx < -200)
        sx += 960;
    if (r > 2) {
        glow(sx, sy, r * 7, r * 5, h->sun, 120, hor);
        glow(sx, sy, r * 3, r * 3, h->sun, 130, hor);
        for (int y = MAX(sy - r, 0); y < MIN(sy + r, hor); y++) {
            int half = 0;
            while (half < r && (half + 1) * (half + 1) + (y - sy) * (y - sy) < r * r)
                half++;
            for (int x = MAX(sx - half, 0); x <= MIN(sx + half, SW - 1); x++)
                scr[y][x] = mixed(0xfffbe6, h->sun, MAX(0, (y - sy + r) * 200 / (2 * r)));
        }
    }
}

/* Work out where everything is. */
static void project(const struct view *v)
{
    int base = v->pos / SEG, frac = v->pos % SEG;
    int64_t x = 0, dx = -(int64_t)road[base % segs].bend * frac / SEG;
    int top = SH;
    for (int n = 0; n <= AHEAD; n++) {
        const struct seg *s = &road[(base + n) % segs];
        struct proj *p = &proj[n];
        int z = n * SEG - frac + NEARZ - 200;
        p->z = z;
        p->x = (SW / 2 << 4) + (int)((x / 16 + s->mid - v->x) * FOCAL * 16 / z);
        p->tw = (int)((int64_t)s->twin * FOCAL * 16 / z);
        p->y = (v->hor << 4) + (int)((int64_t)(v->y - s->y) * FOCAL * 16 / z);
        p->hw = HALF * FOCAL * 16 / z;
        x += dx, dx += s->bend;
    }
    for (int y = 0; y < SH; y++)
        lines[y].z = 0;
    for (int n = 0; n < AHEAD; n++) {
        struct proj *a = &proj[n], *b = &proj[n + 1];
        a->clip = (int16_t)top;
        int y0 = MIN((a->y + 15) >> 4, top), y1 = MAX((b->y + 15) >> 4, 0);
        if (y1 >= y0 || b->y >= a->y)
            continue;
        int span = a->y - b->y;
        int64_t ia = (1 << 30) / a->z, ib = (1 << 30) / b->z;
        for (int y = y1; y < y0; y++) {
            int t = MAX(0, a->y - (y << 4));                     /* of span, toward b */
            struct line *l = &lines[y];
            l->cx = a->x + (int)((int64_t)(b->x - a->x) * t / span), l->hw = a->hw + (int)((int64_t)(b->hw - a->hw) * t / span);
            l->tw = a->tw || b->tw ? a->tw + (int)((int64_t)(b->tw - a->tw) * t / span) : 0;
            l->z = (int32_t)((1 << 30) / (ia + (ib - ia) * t / span));
            l->seg = n;
        }
        top = y1;
    }
    proj[AHEAD].clip = (int16_t)top;
}

static int haze_at(const struct hour *h, int z)                 /* of 256 */
{
    int d = z - 9000;
    return d < 0 ? h->mist / 4 : MIN(236, h->mist / 4 + d * (64 + h->mist) / 26000 * 3 / 4);
}
static inline int beam_at(int off, int z)                      /* the headlamps: off, how far to the side, in units */
{
    int reach = 500 + z / 3, d = off < 0 ? -off : off;
    if (z > 24000 || d > reach)
        return 0;
    int a = 256 - d * d / (reach * reach / 256 + 1), b = z < 9000 ? 256 : 256 - (z - 9000) * 256 / 15000;
    return a * b >> 8;
}

static const uint8_t *tex_px[8];
static uint32_t tex_pal[8][32];
enum { TEX = 128 };                     /* each texture is this square, and four smaller copies */
static void tex_open(int first, int n)
{
    for (int i = 0; i < n && i < 8; i++) {
        struct pic p = pic_of(first + i);
        tex_px[i] = p.px;
        for (int c = 0; c < 32; c++)
            tex_pal[i][c] = c < p.n ? sr32(p.pal + 4 * c) : 0;
    }
}
static const uint8_t *tex_level(int t, int m)
{
    const uint8_t *p = tex_px[t];
    for (int s = TEX; m > 0; m--, s /= 2)
        p += s * s;
    return p;
}

static void sea_line(const struct view *v, int y, int x0, int x1, int z)
{
    const struct hour *h = &v->h;
    int up = MAX(0, 2 * v->hor - y), haze = haze_at(h, z), sx = h->sun_x - (v->drift >> 4) % 960;
    uint32_t t = (uint32_t)v->tick;
    if (sx < -200)
        sx += 960;
    for (int x = x0; x < x1; x++) {
        /* the sky, upside down, broken up by the waves, which are wider nearer */
        int wx = (int)((int64_t)(x - SW / 2) * z / FOCAL + v->x);
        int a = (wx >> 7) + (int)(t >> 2), b = ((z + v->pos) >> 7) + (int)(t >> 3);
        uint32_t n = hash2((uint32_t)(a >> 1), (uint32_t)b), n2 = hash2((uint32_t)((wx >> 9) - (int)(t >> 4)), (uint32_t)((z + v->pos) >> 9));
        int r = MAX(0, MIN(v->hor - 2, up - (int)(n & 15) - (int)(n2 & 15)));
        uint32_t c = mixed(mixed(h->top, h->mid, MIN(256, r * 256 / MAX(1, v->hor))), 0x06283c, 84);
        if (z < 30000 && (n & 7) == 0)
            c = added(c, h->low, 60);
        int d = x - sx, wide = h->sun_r + (y - v->hor) / 2;     /* and the sun lies on it in pieces */
        if (h->sun_r > 2 && d > -wide && d < wide && (int)(n >> 8 & 255) > d * d * 200 / (wide * wide) + 50)
            c = mixed(c, h->sun, 190);
        scr[y][x] = mixed(times(c, mixed(h->light, 0x808080, 150)), h->haze, haze / 2);
    }
}

struct strip { int y, m, z, along, over; const uint8_t *tex; const uint32_t *pal, *lit; int me, far; };
/* One line of a road, its middle at cx (16ths): where another runs into it, no lines are painted */
static void road_line(const struct view *v, uint32_t *row, int cx, int hw, const struct strip *s)
{
    const struct hour *h = &v->h;
    int xl = MAX(0, MIN(SW, (cx - hw * 9 / 8) >> 4)), xr = MAX(0, MIN(SW, (cx + hw * 9 / 8) >> 4)), m = s->m, mask = (TEX >> m) - 1;
    int lo = SW, hi = 0, wstep = (int)((int64_t)s->z * 256 / FOCAL), w = (int)(-(int64_t)cx * s->z * 16 / FOCAL) + xl * wstep;
    int ustep = (int)(((int64_t)TEX << 20) / (hw * 9 / 4)), u = (int)((((int64_t)xl << 4) - (cx - hw * 9 / 8)) * ustep >> 4);
    if (s->over) {                              /* the other's edges, and so where the two are one */
        int a = MAX(cx, cx + s->over) - hw * 9 / 8, b = MIN(cx, cx + s->over) + hw * 9 / 8;
        if (a < b)
            lo = (a >> 4) - 1, hi = (b >> 4) + 1;
    }
    int mirror = MAX(0, MIN(v->hor - 1, 2 * v->hor - s->y)), plain = s->tex[(TEX * 3 / 10) >> m] & 31;
    for (int x = xl; x < xr; x++, u += ustep, w += wstep) {
        int c = x >= lo && x < hi ? plain : s->tex[MIN((u >> 16) >> m, mask)] & 31;
        uint32_t q = s->pal[c];
        if (s->lit)
            q = mixed(q, s->lit[c], beam_at((w >> 8) - s->me, s->far));
        if (h->wet) {                           /* puddles have the sky in them */
            int pud = (int)(hash2((uint32_t)(w >> 17), (uint32_t)(s->along >> 9)) & 127);
            q = mixed(q, scr[mirror][x], MIN(220, h->wet * (110 + pud / 3) / 256));
        }
        row[x] = q;
    }
}

static void ground(const struct view *v)
{
    const struct hour *h = &v->h;
    int base = v->pos / SEG;
    for (int y = MAX(0, v->hor - 60); y < SH; y++) {
        const struct line *l = &lines[y];
        if (!l->z)
            continue;
        int z = l->z - (NEARZ - 200), seg = (base + l->seg) % segs;
        const struct seg *s = &road[seg];
        int along = v->pos + z, haze = haze_at(h, z), band = (along / SEG / 4) & 1;
        int m = l->z < 2600 ? 0 : l->z < 5200 ? 1 : l->z < 10400 ? 2 : l->z < 20000 ? 3 : 4;
        struct tint t = { h->light, h->haze, haze };
        uint32_t pal[3][32], lit[3][32];
        int kind[3] = { s->left, s->right, 6 };
        bool beams = v->beams && h->dark > 20 && l->z < 24000;
        for (int k = 0; k < 3; k++) {
            if (kind[k] == G_SEA)
                continue;
            for (int c = 0; c < 32; c++) {
                uint32_t q = tex_pal[kind[k]][c];
                if (band)
                    q = mixed(q, 0, k == 2 ? 10 : 20);
                pal[k][c] = tinted(q, &t);
                if (beams)
                    lit[k][c] = tinted(q, &(struct tint){ mixed(h->light, 0x8c8470, MIN(256, h->dark)), h->haze, haze / 2 });
            }
        }
        int cx = l->cx, hw = MAX(l->hw, 1);
        int shore = hw * 5 / 4 + hw * (int)(40 + cv_wave(along / 40)) / 400;    /* where the sea begins */
        /* left ground, road, right ground */
        int cl = MIN(cx, cx + l->tw), cr = MAX(cx, cx + l->tw), half = (cl + cr) >> 5;     /* two roads, where it forks */
        int xl = MAX(0, MIN(SW, l->tw ? half : (cx - hw * 9 / 8) >> 4)), xr = MAX(0, MIN(SW, l->tw ? half : (cx + hw * 9 / 8) >> 4)), sl = MAX(0, MIN(xl, (cl - shore) >> 4)), sr = MAX(xr, MIN(SW, (cr + shore) >> 4));
        int from = 0, to = SW;
        if (s->left == G_SEA)
            sea_line(v, y, 0, sl, l->z), from = sl;
        if (s->right == G_SEA)
            sea_line(v, y, sr, SW, l->z), to = sr;
        uint32_t *row = scr[y];
        int mask = (TEX >> m) - 1;
        const uint8_t *road_t = tex_level(6, m) + ((along >> 4 >> m) & mask) * (mask + 1);
        int wstep = (int)((int64_t)l->z * 256 / FOCAL), w0 = (int)(((int64_t)(0 << 4) - cx) * l->z * 16 / FOCAL);     /* units, in 256ths, from the middle */
        for (int side = 0; side < 2; side++) {
            int a = side ? xr : from, b = side ? to : xl, kd = kind[side] == G_SEA ? G_SAND : kind[side];
            if (kind[side] == G_SEA)
                for (int c = 0; c < 32; c++)
                    pal[side][c] = tinted(tex_pal[G_SAND][c], &t), lit[side][c] = pal[side][c];
            const uint8_t *tx = tex_level(kd, m) + ((along >> 5 >> m) & mask) * (mask + 1);
            int w = w0 + a * wstep, over = s->mid * 256;
            for (int x = a; x < b; x++, w += wstep) {
                int c = tx[((w + over) >> 13 >> m) & mask] & 31;
                row[x] = beams ? mixed(pal[side][c], lit[side][c], beam_at((w >> 8) - v->rx, z)) : pal[side][c];
            }
        }
        for (int two = l->tw ? 1 : 0; two >= 0; two--)
            road_line(v, row, cx + (two ? l->tw : 0), hw, &(struct strip){ y, m, l->z, along, two ? 0 : l->tw, road_t, pal[2], beams ? lit[2] : NULL, v->rx - (two ? road[seg].twin : 0), z });
    }
}
