#pragma once
/*
 * The drawing of VECTOR (original): triangles with pictures on them, right in
 * perspective, with light at the corners, fog, a depth buffer, and the last
 * three bits of every colour left to a pattern of dots, as in 1998. Whole
 * numbers only. Lengths are 1/256 of a unit; x east, y up, z north; angles
 * 65536 a turn. It paints on small.h's screen.
 */
#define U(n) ((n) * 256)
struct v3 { int32_t x, y, z; };
typedef struct v3 V;
#define VV(a, b, c) ((V){ (a), (b), (c) })
struct vtx { int32_t x, y, z, u, v, r, g, b; }; /* in front of the eye; u, v 1/16 of a dot; light 256 as painted, to 511 */
enum { TEX = 64, FOCUS = 330, NEAR = 160, GUARD = 1800 };
enum { DRAW_SOLID, DRAW_HALF, DRAW_ADD, DRAW_DARK };
static uint32_t zbuf[SW * SH];
static struct { int32_t x, y, z; int m[3][3]; } eye;            /* right, up, ahead */
static struct { int r, g, b; int32_t from, to; } fog;
/* What stands between the eye and him is thinned out to dots round him, and so is what the eye is nearly touching. */
static struct { bool on, test, not; int x, y, r, foot; uint32_t d; } veil;       /* where he is on the screen; d: nearer than this (as in the depth buffer) is in front of him */
enum { TOUCH = (int)(((uint64_t)1 << 39) / 620 >> 20) };         /* from here on it thins, in 2^20ths */
static int veiled(int x, int y, uint32_t d)     /* 0 to 8: how many of eight dots are left out */
{
    int k = (int)(d >> 20) - TOUCH, n = k > 0 ? MIN(8, 1 + k * 9 / TOUCH) : 0;
    if (veil.on && y < veil.foot && d > veil.d) {
        int dx = x - veil.x, dy = (y - veil.y) * 4 / 5, q = dx * dx + dy * dy, r = veil.r * veil.r;
        if (q < r) n = MAX(n, MIN(7, (r - q) * 14 / r + 1));
    }
    return n;
}
static const uint16_t *textures;                /* TEX x TEX each; 1555, the top bit a hole */
static const uint16_t *tex_of(int i) { return textures + (size_t)i * TEX * TEX; }

static void eye_look(int yaw, int pitch, int roll)
{
    int sy = fsin(yaw), cy = fcos(yaw), sp = fsin(pitch), cp = fcos(pitch), sr = fsin(roll), cr = fcos(roll);
    int f[3] = { sy * cp >> 14, sp, cy * cp >> 14 }, r[3] = { cy, 0, -sy };
    int u[3] = { (f[1] * r[2] - f[2] * r[1]) >> 14, (f[2] * r[0] - f[0] * r[2]) >> 14, (f[0] * r[1] - f[1] * r[0]) >> 14 };
    for (int i = 0; i < 3; i++) {
        eye.m[0][i] = (r[i] * cr - u[i] * sr) >> 14;
        eye.m[1][i] = (u[i] * cr + r[i] * sr) >> 14;
        eye.m[2][i] = f[i];
    }
}
static V to_eye(int32_t x, int32_t y, int32_t z)
{
    int64_t dx = x - eye.x, dy = y - eye.y, dz = z - eye.z;
    return VV((int32_t)((dx * eye.m[0][0] + dy * eye.m[0][1] + dz * eye.m[0][2]) >> 14),
              (int32_t)((dx * eye.m[1][0] + dy * eye.m[1][1] + dz * eye.m[1][2]) >> 14),
              (int32_t)((dx * eye.m[2][0] + dy * eye.m[2][1] + dz * eye.m[2][2]) >> 14));
}

struct sv { int32_t x, y; int64_t w, uw, vw; int32_t c[4]; };   /* on the screen, in sixteenths; w: 2^39 / z; r, g, b and fog */
static const uint8_t bayer[4][4] = { { 0, 4, 1, 5 }, { 6, 2, 7, 3 }, { 1, 5, 0, 4 }, { 7, 3, 6, 2 } };
#define LANES(r, g, b) ((uint64_t)(int64_t)(r) * ((uint64_t)1 << 42) + (uint64_t)(int64_t)(g) * (1u << 21) + (uint64_t)(int64_t)(b))

/* ---- who paints it ----
 * Triangles are put in a list, and painted from it in bands across the
 * screen, each band by one core at a time and in the list's order, while
 * the rest are still being worked out: the picture is the same, dot for
 * dot, as when one does it all (1.6). crew_step is what a helper does;
 * with none, paint_all does everything. */
enum { JOBS = 6000, BAND = 16, BANDS = (SH + BAND - 1) / BAND };
struct job { struct sv p, q, r; const uint16_t *tex; int16_t y0, y1; uint8_t mode, not; };
static struct job jobs[JOBS];
static int njob, drawn[BANDS];                  /* in the list; of those, looked at by each band */
static bool taken[BANDS];
static struct { void (*go)(int); int done; uint64_t state; } chore;              /* anything else that comes in pieces: how many << 32, and the next */
static int crew;                                /* helpers there are */
static int (*crew_count)(void);
static void raster(const struct job *j, int top, int end);
static bool band_work(int b)                    /* false: nothing to do there, or somebody is at it */
{
    if (__atomic_load_n(&drawn[b], __ATOMIC_RELAXED) >= __atomic_load_n(&njob, __ATOMIC_ACQUIRE) || __atomic_exchange_n(&taken[b], true, __ATOMIC_ACQUIRE))
        return false;
    int k = __atomic_load_n(&drawn[b], __ATOMIC_RELAXED), n = __atomic_load_n(&njob, __ATOMIC_ACQUIRE), top = b * BAND, end = MIN(top + BAND, SH);
    for (; k < n; k++)
        if (jobs[k].y0 < end && jobs[k].y1 > top) raster(&jobs[k], top, end);
    __atomic_store_n(&drawn[b], n, __ATOMIC_RELEASE);
    __atomic_store_n(&taken[b], false, __ATOMIC_RELEASE);
    return true;
}
static bool chore_work(void)
{
    uint64_t s = __atomic_load_n(&chore.state, __ATOMIC_ACQUIRE);
    if ((uint32_t)s >= s >> 32) return false;
    s = __atomic_fetch_add(&chore.state, 1, __ATOMIC_ACQ_REL);
    if ((uint32_t)s >= s >> 32) return false;
    chore.go((int)(uint32_t)s);
    __atomic_add_fetch(&chore.done, 1, __ATOMIC_RELEASE);
    return true;
}
static bool crew_open;                          /* a picture is being made */
static bool crew_step(void *about, int16_t me)
{
    (void)about;
    if (!__atomic_load_n(&crew_open, __ATOMIC_ACQUIRE)) return false;
    if (chore_work()) return true;
    for (int i = 0; i < BANDS; i++)
        if (band_work((i + me * BANDS / 3) % BANDS)) return true;
    for (int i = 0; i < 200; i++) __atomic_signal_fence(__ATOMIC_SEQ_CST);
    return true;
}
/* One that never comes back from a band has come to grief: the band is taken from it, and from then on there are no helpers. */
static bool given_up(uint32_t *spun)
{
    if (++*spun % 4000000) return false;
    if (crew_count && crew_count() >= crew && *spun < 400000000u) return false;
    crew = 0;
    return true;
}
static void paint_all(void)                     /* until all that is in the list is on the screen */
{
    uint32_t spun = 0;
    for (;;) {
        bool all = true;
        for (int b = 0; b < BANDS; b++) {
            while (band_work(b)) ;
            if (__atomic_load_n(&drawn[b], __ATOMIC_ACQUIRE) < njob) all = false;
        }
        if (all) break;
        if (given_up(&spun)) __builtin_memset(taken, 0, sizeof taken);
    }
    __atomic_store_n(&njob, 0, __ATOMIC_RELEASE);
    for (int b = 0; b < BANDS; b++) {           /* (a helper may be just looking: it has seen the old list, or the empty one) */
        while (__atomic_exchange_n(&taken[b], true, __ATOMIC_ACQUIRE))
            if (given_up(&spun)) break;
        __atomic_store_n(&drawn[b], 0, __ATOMIC_RELEASE);
        __atomic_store_n(&taken[b], false, __ATOMIC_RELEASE);
    }
}
static void in_pieces(int n, void (*go)(int))   /* go(0) to go(n - 1), in any order */
{
    uint32_t spun = 0;
    chore.go = go, chore.done = 0;
    __atomic_store_n(&chore.state, (uint64_t)n << 32, __ATOMIC_RELEASE);
    while (chore_work()) ;
    while (__atomic_load_n(&chore.done, __ATOMIC_ACQUIRE) < n)
        if (given_up(&spun)) { for (int k = 0; k < n; k++) go(k); break; }
}
static void list_tri(const struct sv *p, const struct sv *q, const struct sv *r, const uint16_t *tex, int mode)
{
    int32_t lo = MIN(MIN(p->y, q->y), r->y), hi = MAX(MAX(p->y, q->y), r->y);
    if (hi <= 0 || lo >= SH * 16 || MAX(MAX(p->x, q->x), r->x) <= 0 || MIN(MIN(p->x, q->x), r->x) >= SW * 16) return;
    int y0 = MAX((lo + 7) >> 4, 0), y1 = MIN((hi + 7) >> 4, SH);
    if (y0 >= y1) return;
    if (njob == JOBS) paint_all();
    jobs[njob] = (struct job){ *p, *q, *r, tex, (int16_t)y0, (int16_t)y1, (uint8_t)mode, veil.not };
    __atomic_store_n(&njob, njob + 1, __ATOMIC_RELEASE);
}
static void raster(const struct job *j, int top, int end)
{
    const struct sv *p = &j->p, *q = &j->q, *r = &j->r, *s;
    const uint16_t *tex = j->tex;
    int mode = j->mode;
    bool not = j->not;
    if (q->y < p->y) s = p, p = q, q = s;
    if (r->y < p->y) s = p, p = r, r = s;
    if (r->y < q->y) s = q, q = r, r = s;
    int64_t ax = q->x - p->x, ay = q->y - p->y, bx = r->x - p->x, by = r->y - p->y, area = ax * by - bx * ay;
    if (!area)
        return;
    int y0 = MAX(j->y0, top), y1 = MIN(j->y1, end);
    if (y0 >= y1)
        return;
#define GRADX(f, k) (((q->f - p->f) * by - (r->f - p->f) * ay) * (k) / area)
#define GRADY(f, k) (((r->f - p->f) * ax - (q->f - p->f) * bx) * (k) / area)
    int64_t wx = GRADX(w, 16), wy = GRADY(w, 1), ux = GRADX(uw, 16), uy = GRADY(uw, 1), vx = GRADX(vw, 16), vy = GRADY(vw, 1);
    int64_t cx[4], cy[4];
    for (int i = 0; i < 4; i++)
        cx[i] = GRADX(c[i], (int64_t)16 * 1024), cy[i] = GRADY(c[i], (int64_t)1024);
#undef GRADX
#undef GRADY
    uint64_t colx = LANES(cx[0], cx[1], cx[2]);
    int64_t ls = bx * 65536 / by, lx = (int64_t)p->x * 65536 + (y0 * 16 + 8 - p->y) * ls;       /* the long side */
    int64_t s1 = ay ? ax * 65536 / ay : 0, s2 = r->y > q->y ? (int64_t)(r->x - q->x) * 65536 / (r->y - q->y) : 0;
    bool right = area < 0;                      /* the long side is on the right */
    for (int y = y0; y < y1; y++, lx += ls * 16) {
        int yc = y * 16 + 8;
        int64_t sx = yc < q->y ? (int64_t)p->x * 65536 + (yc - p->y) * s1 : (int64_t)q->x * 65536 + (yc - q->y) * s2;
        int64_t a = right ? sx : lx, b = right ? lx : sx;
        int x0 = (int)MAX((a + (8 << 16) - 1) >> 20, (int64_t)0), x1 = (int)MIN((b + (8 << 16) - 1) >> 20, (int64_t)SW);
        if (x0 >= x1)
            continue;
        int64_t ox = x0 * 16 + 8 - p->x, oy = yc - p->y;
        int64_t w = p->w + ox * wx / 16 + oy * wy, uw = p->uw + ox * ux / 16 + oy * uy, vw = p->vw + ox * vx / 16 + oy * vy;
        int64_t c[4];
        for (int i = 0; i < 4; i++) {
            c[i] = (int64_t)p->c[i] * 1024 + ox * cx[i] / 16 + oy * cy[i];
            c[i] = MAX(c[i], (int64_t)1024);
        }
        uint64_t col = LANES(c[0], c[1], c[2]);
        int64_t f = c[3];
        uint32_t *px = scr[y] + x0, *z = zbuf + y * SW + x0;
        const uint8_t *dots = bayer[y & 3];
        int n = x1 - x0, x = x0;
        if (w < 256) w = 256;
        int32_t u = (int32_t)(uw * 4096 / w), v = (int32_t)(vw * 4096 / w);
        while (n > 0) {                         /* sixteen dots at a time are near enough straight */
            int m = MIN(n, 16);
            int64_t we = w + wx * m, ue = uw + ux * m, ve = vw + vx * m;
            if (we < 256) we = 256;
            int32_t u1 = (int32_t)(ue * 4096 / we), v1 = (int32_t)(ve * 4096 / we), du = (u1 - u) / m, dv = (v1 - v) / m;
            int fg = (int)(f >> 10);
            fg = MAX(0, MIN(256, fg));
            uint32_t fr = (uint32_t)(fog.r * fg) >> 8, fgr = (uint32_t)(fog.g * fg) >> 8, fb = (uint32_t)(fog.b * fg) >> 8;
            if (mode == DRAW_ADD) fr = fgr = fb = 0;       /* light fades; it doesn't turn grey */
            int64_t wk = w;
            bool thin = !not && ((MAX(w, we) >> 20) > TOUCH || (veil.on && y < veil.foot && MAX(w, we) > veil.d && ABS(y - veil.y) * 4 / 5 < veil.r && x < veil.x + veil.r && x + m > veil.x - veil.r));
            for (int i = 0; i < m; i++, wk += wx, u += du, v += dv, col += colx) {
                uint32_t d = (uint32_t)wk;
                if (d <= z[i])
                    continue;
                uint32_t t = tex[(v >> 8 & 63) << 6 | (u >> 8 & 63)];
                if (t & 0x8000)
                    continue;
                uint32_t e = dots[(x + i) & 3];
                if (thin && (int)e < veiled(x + i, y, d)) continue;
                uint32_t cr = ((t >> 10) * ((uint32_t)(col >> 52) & 511) >> 5) + fr, cg = ((t >> 5 & 31) * ((uint32_t)(col >> 31) & 511) >> 5) + fgr, cb = ((t & 31) * ((uint32_t)col >> 10 & 511) >> 5) + fb;
                if (mode == DRAW_SOLID) {
                    z[i] = d;
                } else {
                    uint32_t o = px[i], r0 = o >> 16 & 255, g0 = o >> 8 & 255, b0 = o & 255;
                    if (mode == DRAW_HALF) cr = (cr + r0) >> 1, cg = (cg + g0) >> 1, cb = (cb + b0) >> 1;
                    else if (mode == DRAW_ADD) cr += r0, cg += g0, cb += b0;
                    else cr = r0 * cr >> 8, cg = g0 * cg >> 8, cb = b0 * cb >> 8;
                }
                cr += e, cg += e, cb += e;
                cr = cr > 255 ? 255 : cr, cg = cg > 255 ? 255 : cg, cb = cb > 255 ? 255 : cb;
                px[i] = (cr & 0xf8) << 16 | (cg & 0xf8) << 8 | (cb & 0xf8);
            }
            px += m, z += m, x += m, n -= m;
            w += wx * m, uw = ue, vw = ve, f += cx[3] * m, u = u1, v = v1;
            if (w < 256) w = 256;
        }
    }
}
static struct sv project(const struct vtx *a, bool foggy)
{
    struct sv s;
    s.x = (int32_t)(SW * 8 + (int64_t)a->x * FOCUS * 16 / a->z), s.y = (int32_t)(SH * 8 - (int64_t)a->y * FOCUS * 16 / a->z);
    s.w = ((int64_t)1 << 39) / a->z;
    s.uw = a->u * (s.w >> 8), s.vw = a->v * (s.w >> 8);
    int f = foggy ? a->z <= fog.from ? 0 : a->z >= fog.to ? 256 : (int)((int64_t)(a->z - fog.from) * 256 / (fog.to - fog.from)) : 0;
    s.c[0] = MAX(2, MIN(508, a->r)) * (256 - f) >> 8, s.c[1] = MAX(2, MIN(508, a->g)) * (256 - f) >> 8, s.c[2] = MAX(2, MIN(508, a->b)) * (256 - f) >> 8, s.c[3] = f;
    return s;
}
static bool foggy = true;
/* One triangle; cut where it comes too near, or goes too far to a side for the numbers. */
static void tri(const struct vtx *a, const struct vtx *b, const struct vtx *c, int tex, int mode)
{
    const struct vtx *in[3] = { a, b, c };
    int out = 0, all = 31;
    for (int i = 0; i < 3; i++) {
        const struct vtx *p = in[i];
        int64_t x = (int64_t)p->x * FOCUS, y = (int64_t)p->y * FOCUS, z = (int64_t)p->z * GUARD, zs = (int64_t)p->z * (SW / 2), zt = (int64_t)p->z * (SH / 2);
        int o = p->z < NEAR ? 1 : (x > z ? 2 : 0) | (x < -z ? 4 : 0) | (y > z ? 8 : 0) | (y < -z ? 16 : 0);
        int k = p->z < NEAR ? 1 : (x > zs ? 2 : 0) | (x < -zs ? 4 : 0) | (y > zt ? 8 : 0) | (y < -zt ? 16 : 0);
        out |= o, all &= k;
    }
    if (all)
        return;
    const uint16_t *t = tex_of(tex);
    if (!out) {
        struct sv p = project(a, foggy), q = project(b, foggy), r = project(c, foggy);
        list_tri(&p, &q, &r, t, mode);
        return;
    }
    struct vtx buf[2][10];
    int n = 3, at = 0;
    buf[0][0] = *a, buf[0][1] = *b, buf[0][2] = *c;
    for (int k = 0; k < 5 && n; k++) {
        if (k && !(out >> k & 1) && !(out & 1))
            continue;
        const struct vtx *from = buf[at];
        struct vtx *to = buf[at ^ 1];
        int m = 0;
#define SIDE(p) (k == 0 ? (int64_t)(p)->z - NEAR : k == 1 ? (int64_t)(p)->z * GUARD - (int64_t)(p)->x * FOCUS : k == 2 ? (int64_t)(p)->z * GUARD + (int64_t)(p)->x * FOCUS : k == 3 ? (int64_t)(p)->z * GUARD - (int64_t)(p)->y * FOCUS : (int64_t)(p)->z * GUARD + (int64_t)(p)->y * FOCUS)
        for (int i = 0; i < n; i++) {
            const struct vtx *p = &from[i], *q = &from[(i + 1) % n];
            int64_t dp = SIDE(p), dq = SIDE(q);
            if (dp >= 0)
                to[m++] = *p;
            if ((dp >= 0) != (dq >= 0)) {
                while (ABS(dp) > 1 << 28 || ABS(dq) > 1 << 28) dp /= 2, dq /= 2;
                int64_t d = dp - dq;
                if (!d) d = 1;
#define CUT(f) (int32_t)(p->f + (q->f - (int64_t)p->f) * dp / d)
                to[m++] = (struct vtx){ CUT(x), CUT(y), MAX(CUT(z), NEAR), CUT(u), CUT(v), CUT(r), CUT(g), CUT(b) };
#undef CUT
            }
        }
#undef SIDE
        n = m, at ^= 1;
    }
    if (n < 3)
        return;
    struct sv s[10];
    for (int i = 0; i < n; i++)
        s[i] = project(&buf[at][i], foggy);
    for (int i = 2; i < n; i++)
        list_tri(&s[0], &s[i - 1], &s[i], t, mode);
}
static void quad(const struct vtx *a, const struct vtx *b, const struct vtx *c, const struct vtx *d, int tex, int mode) { tri(a, b, c, tex, mode), tri(a, c, d, tex, mode); }

/* A picture that always faces the eye: u0.. in dots, half as wide and high as hw and hh, its middle at (x, y, z). */
static void sprite(int32_t x, int32_t y, int32_t z, int32_t hw, int32_t hh, int turn, int tex, int u0, int v0, int u1, int v1, uint32_t light, int mode)
{
    V c = to_eye(x, y, z);
    if (c.z < NEAR)
        return;
    int s = fsin(turn), k = fcos(turn), r = (int)(light >> 16 & 511), g = (int)(light >> 8 & 255), b = (int)(light & 255);
    r = (r & 255) * 2, g *= 2, b *= 2;
    struct vtx v[4];
    for (int i = 0; i < 4; i++) {
        int32_t dx = i == 0 || i == 3 ? -hw : hw, dy = i < 2 ? hh : -hh;
        v[i] = (struct vtx){ c.x + (int32_t)(((int64_t)dx * k - (int64_t)dy * s) >> 14), c.y + (int32_t)(((int64_t)dx * s + (int64_t)dy * k) >> 14), c.z, (i == 0 || i == 3 ? u0 : u1) * 16, (i < 2 ? v0 : v1) * 16, r, g, b };
    }
    quad(&v[0], &v[1], &v[2], &v[3], tex, mode);
}
