#pragma once
/*
 * What VECTOR's worlds look like (original): the light, the sky, the ground,
 * the machines and everything that stands about; and the eye that follows him.
 */
#include "apps/vector/gfx.h"

static const uint16_t *skies;                   /* SKW x SKH, four of them */
static bool art_split(const uint8_t *p, uint32_t len)           /* big-endian in the file, and turned round where it lies */
{
    uint32_t n = (uint32_t)(X_COUNT * TEX * TEX + 4 * SKW * SKH) * 2;
    if (len < 4 + n || sm32(p) != n || !art_open(p + 4 + n, len - 4 - n))
        return false;
    uint8_t *q = (uint8_t *)(uintptr_t)(p + 4);
    for (uint32_t i = 0; i < n; i += 2) {
        uint8_t a = q[i];
        q[i] = q[i + 1], q[i + 1] = a;
    }
    textures = (const uint16_t *)(const void *)q, skies = textures + (size_t)X_COUNT * TEX * TEX;
    return true;
}

/* ---- the light ---- */
struct air { int amb[3], sun[3], dir[3]; uint32_t fog; int from, to, below; };
static const struct air airs[4] = {
    { { 150, 168, 196 }, { 176, 150, 96 }, { 8200, 12600, -6600 }, 0xb8dce4, 34, 112, X_CLOUD },
    { { 156, 134, 146 }, { 196, 152, 104 }, { -9000, 10600, -8600 }, 0x70302c, 34, 104, X_SMOG },
    { { 116, 158, 166 }, { 116, 134, 116 }, { 4600, 14900, 5000 }, 0x24848c, 20, 84, X_WATER },
    { { 124, 116, 172 }, { 110, 124, 176 }, { -5600, 12900, -8400 }, 0x301464, 28, 104, X_RIFT },
};
/* how each level stands in it: what the light and the sky are times, of 64 */
static const uint8_t moods[22][6] = {
    { 64, 64, 64, 64, 64, 64 },
    { 66, 64, 58, 66, 62, 58 }, { 64, 64, 64, 64, 64, 64 }, { 60, 62, 66, 56, 60, 62 }, { 72, 58, 44, 74, 52, 38 }, { 30, 36, 60, 20, 24, 44 },
    { 64, 64, 64, 64, 64, 64 }, { 66, 58, 50, 60, 54, 50 }, { 70, 50, 40, 66, 44, 36 }, { 62, 54, 58, 54, 44, 50 }, { 38, 40, 58, 28, 26, 44 },
    { 66, 66, 62, 66, 66, 62 }, { 62, 64, 60, 56, 60, 54 }, { 40, 48, 56, 34, 42, 48 }, { 50, 50, 58, 44, 44, 54 }, { 54, 64, 50, 46, 62, 48 },
    { 64, 64, 64, 64, 64, 64 }, { 54, 64, 68, 44, 60, 68 }, { 66, 52, 60, 64, 44, 56 }, { 62, 48, 62, 52, 34, 52 }, { 70, 70, 66, 74, 70, 64 },
    { 72, 60, 46, 76, 56, 40 },
};
static const struct air *air = &airs[0];
static int mood, sunlight[3], ambient[3];
static int mood_of(int k) { return moods[mood][k]; }
static struct lamp { V at; int r, c[3]; } lamps[14];
static int nlamp, lampk = 256;
static void lamp_add(int32_t x, int32_t y, int32_t z, int r, uint32_t c, int much)
{
    V e = to_eye(x, y, z);
    if (nlamp >= (int)ARRAY_SIZE(lamps) || e.z < -r || e.z > U(70) || ABS(e.x) > e.z + 2 * r)
        return;
    lamps[nlamp++] = (struct lamp){ VV(x, y, z), r, { (int)(c >> 16 & 255) * much / 256 * lampk >> 8, (int)(c >> 8 & 255) * much / 256 * lampk >> 8, (int)(c & 255) * much / 256 * lampk >> 8 } };
}
static void lamps_on(V p, int *c)
{
    for (int i = 0; i < nlamp; i++) {
        const struct lamp *l = &lamps[i];
        int32_t dx = p.x - l->at.x, dy = p.y - l->at.y, dz = p.z - l->at.z;
        if (ABS(dx) > l->r || ABS(dy) > l->r || ABS(dz) > l->r)
            continue;
        int64_t d = (int64_t)dx * dx + (int64_t)dy * dy + (int64_t)dz * dz, q = (int64_t)l->r * l->r;
        if (d >= q)
            continue;
        int k = (int)(256 - d * 256 / q);
        for (int j = 0; j < 3; j++) c[j] += l->c[j] * k >> 8;
    }
}
static void light_of(int nx, int ny, int nz, int *c)            /* a normal, 16384 long */
{
    int d = (nx * (air->dir[0] >> 4) + ny * (air->dir[1] >> 4) + nz * (air->dir[2] >> 4)) >> 10;       /* 16384 for one */
    d = MAX(d, 0);
    int up = 192 + (ny >> 8);                   /* the sky lights what looks at it */
    for (int j = 0; j < 3; j++) c[j] = (ambient[j] * up >> 8) + (sunlight[j] * d >> 14);
}

/* ---- the ground ---- */
static struct vtx eyed(V p, int32_t u, int32_t v, const int *c)
{
    V e = to_eye(p.x, p.y, p.z);
    return (struct vtx){ e.x, e.y, e.z, u, v, c[0], c[1], c[2] };
}
static uint32_t now;                            /* steps, for what moves by itself */
static int32_t sea_top = -(1 << 30);            /* what is under this has the light of the water on it */
static int lerp4(int32_t a, int32_t b, int32_t c, int32_t d, int i, int n, int j, int m)        /* a at 0,0; b at i = n; c at both; d at j = m */
{
    return (int)((((int64_t)a * (n - i) + (int64_t)b * i) * (m - j) + ((int64_t)d * (n - i) + (int64_t)c * i) * j) / (n * m));
}
/* Four corners, cut in n x m; u, v at each; lit: light on it. glow: it makes its own. */
static void patch(const V *q, const int32_t *u, const int32_t *v, int n, int m, int tex, int mode, const int *lit, bool own)
{
    enum { MOST = 16 };
    static struct vtx g[MOST + 1][MOST + 1];
    n = MAX(1, MIN(n, MOST)), m = MAX(1, MIN(m, MOST));
    for (int j = 0; j <= m; j++)
        for (int i = 0; i <= n; i++) {
            V p = VV(lerp4(q[0].x, q[1].x, q[2].x, q[3].x, i, n, j, m), lerp4(q[0].y, q[1].y, q[2].y, q[3].y, i, n, j, m), lerp4(q[0].z, q[1].z, q[2].z, q[3].z, i, n, j, m));
            int c[3] = { lit[0], lit[1], lit[2] };
            if (!own) {
                lamps_on(p, c);
                if (p.y < sea_top) {            /* light through the water, never still */
                    int k = (fsin((int)(now * 260 + (uint32_t)p.x * 21 + (uint32_t)p.z * 9)) + fsin((int)(now * 190 - (uint32_t)p.x * 11 + (uint32_t)p.z * 25))) >> 9;
                    c[0] += k, c[1] += k * 3 / 2, c[2] += k * 5 / 4;
                }
            }
            g[j][i] = eyed(p, lerp4(u[0], u[1], u[2], u[3], i, n, j, m), lerp4(v[0], v[1], v[2], v[3], i, n, j, m), c);
        }
    for (int j = 0; j < m; j++)
        for (int i = 0; i < n; i++) {
            struct vtx *a = &g[j][i], *b = &g[j][i + 1], *c = &g[j + 1][i + 1], *d = &g[j + 1][i];
            if (a->z > fog.to && b->z > fog.to && c->z > fog.to && d->z > fog.to)
                continue;
            if ((i + j) & 1) tri(a, b, d, tex, mode), tri(b, c, d, tex, mode);
            else tri(a, b, c, tex, mode), tri(a, c, d, tex, mode);
        }
}
struct look { uint8_t top, side, fit, own, under; };            /* fit: one picture to a face; own: it shines; under: what hangs from it, + 1 */
static const struct look looks[30] = {
    { 0, 0, 0, 0, 0 }, { X_GRASS, X_BANK, 0, 0, X_ROCK + 1 }, { X_ROCK, X_ROCK, 0, 0, X_ROCK + 1 }, { X_FLAGS, X_WALL, 0, 0, X_ROCK + 1 }, { X_PLANK, X_PLANK, 0, 0, 0 }, { X_CRATE, X_CRATE, 1, 0, 0 },
    { X_CRACK, X_ROCK, 1, 0, 0 }, { X_LEAF, X_BARK, 1, 0, 0 }, { X_SLAB, X_WALL, 1, 0, 0 }, { X_FLOOR, X_GIRDER, 0, 0, X_GIRDER + 1 }, { X_BELT, X_GIRDER, 0, 0, 0 }, { X_COG, X_COG, 1, 0, 0 },
    { X_GRATE, X_GIRDER, 0, 0, 0 }, { X_LAVA, X_LAVA, 0, 1, 0 }, { X_PRESS, X_PRESS, 1, 0, 0 }, { X_GATE, X_GATE, 1, 0, 0 }, { X_GLASS, X_GLASS, 0, 1, 0 }, { X_BLOCK, X_BLOCK, 1, 0, 0 },
    { X_TILES, X_CARVED, 0, 0, X_ROCK + 1 }, { X_SAND, X_ROCK, 0, 0, 0 }, { X_SHELL, X_SHELL, 1, 0, 0 }, { X_MARBLE, X_FRIEZE, 0, 0, X_ROCK + 1 }, { X_GOLD, X_GOLD, 1, 0, 0 }, { X_WATER, X_WATER, 0, 0, 0 },
    { X_CIRCUIT, X_CORESIDE, 0, 0, X_CORESIDE + 1 }, { X_DARK, X_DARK, 0, 0, X_DARK + 1 }, { X_LIGHT, X_LIGHT, 0, 1, 0 }, { X_PANEL, X_PANEL, 0, 0, X_ROCK + 1 }, { X_PLANK, X_BARK, 0, 0, 0 }, { X_BARK, X_BARK, 0, 0, 0 },
};
static bool seen(V c, int32_t r)                /* a ball of r round it: is any of that on the screen */
{
    V e = to_eye(c.x, c.y, c.z);
    return e.z > -r && e.z - r < fog.to && ABS(e.x) < (e.z > 0 ? e.z : 0) * 5 / 8 + r * 5 / 4 && ABS(e.y) < (e.z > 0 ? e.z : 0) * 2 / 5 + r * 5 / 4;
}
static int cuts(int32_t len, int32_t each) { return (int)((len + each - 1) / each); }

static V eyes_on;                              /* whom the eye is following */
static bool between(int32_t x0, int32_t x1, int32_t y0, int32_t y1, int32_t z0, int32_t z1)
{
    for (int k = 0; k <= 8; k++) {
        int32_t x = eye.x + (eyes_on.x - eye.x) * k / 8, y = eye.y + (eyes_on.y - eye.y) * k / 8, z = eye.z + (eyes_on.z - eye.z) * k / 8;
        if (x > x0 - 200 && x < x1 + 200 && y > y0 - 200 && y < y1 + 200 && z > z0 - 200 && z < z1 + 200) return true;
    }
    return false;
}
static void hanging(int32_t x, int32_t z, int32_t hx, int32_t hz, int32_t y, int tex, int id, int slim)          /* what holds an island up, or doesn't */
{
    static const int8_t ring[8][2] = { { -1, -1 }, { 0, -1 }, { 1, -1 }, { 1, 0 }, { 1, 1 }, { 0, 1 }, { -1, 1 }, { -1, 0 } };
    int32_t s = MAX(U(2), MIN(MIN(hx, hz) * slim / 8, U(13)));
    if (between(x - hx, x + hx, y - s * 5 / 4, y, z - hz, z + hz)) return;
    V p[4][8];
    for (int k = 0; k < 4; k++)
        for (int i = 0; i < 8; i++) {
            uint32_t h = hash2(id * 4 + k, i, 77);
            int32_t w = k == 0 ? 1000 : k == 1 ? 800 + (int)(h % 120) : k == 2 ? 430 + (int)(h % 170) : 60, d = k == 0 ? 0 : k == 1 ? 260 : k == 2 ? 640 : 1100;
            int32_t cut = ring[i][0] && ring[i][1] && k ? 850 : 1000;
            p[k][i] = VV(x + (int32_t)((int64_t)hx * ring[i][0] * w / 1000 * cut / 1000), y - (int32_t)((int64_t)s * (d + (k ? (int)(h >> 8) % 190 : 0)) / 1000), z + (int32_t)((int64_t)hz * ring[i][1] * w / 1000 * cut / 1000));
        }
    for (int i = 0; i < 8; i++) {
        int j = (i + 1) & 7, nx = ring[i][0] + ring[j][0], nz = ring[i][1] + ring[j][1], c[3];
        light_of(nx * 6400, -5200, nz * 6400, c);
        for (int k = 0; k < 3; k++) {
            int dim = 236 - k * 48, e[3] = { c[0] * dim >> 8, c[1] * dim >> 8, c[2] * dim >> 8 };
            int32_t along = MAX(ABS(p[k][i].x - p[k][j].x), ABS(p[k][i].z - p[k][j].z)), u0 = i * 700 & 1023;
            struct vtx a = eyed(p[k][i], u0, k * 900, c), b = eyed(p[k][j], u0 + MIN(along, 4096), k * 900, c), q = eyed(p[k + 1][j], u0 + MIN(along, 4096) * 3 / 4, k * 900 + 900, e), r = eyed(p[k + 1][i], u0 + 200, k * 900 + 900, e);
            quad(&a, &b, &q, &r, tex, DRAW_SOLID);
        }
    }
}
static void draw_box(const struct level *l, const struct world *w, int i, bool clear)
{
    const struct box *b = &l->box[i];
    const struct look *k = &looks[b->style < 30 ? b->style : 0];
    bool show = b->flags & F_SHOW, ghost = b->flags & F_BRIDGE && !w->since[b->chan];
    if (!b->style || (b->style == 16) != clear || (b->flags & (F_BREAK | F_CRACK) && broken(w, i)))
        return;
    struct at m = box_at(w, b, w->time);
    int32_t x = (b->x + m.x) >> 4, z = (b->z + m.z) >> 4, hx = b->hx >> 4, hz = b->hz >> 4, top = (b->top + m.y) >> 4, bot = (b->bot + m.y) >> 4, rise = b->rise >> 4;
    if (b->flags & F_CRUMB) {
        int t = crumb_of(w, i);
        if (t > CRUMB_HOLDS) {
            int d = t - CRUMB_HOLDS;
            if (d > 60) {                       /* and it grows again, at the last */
                if (t < CRUMB_BACK - 24) return;
                hx = hx * (t - CRUMB_BACK + 24) / 24, hz = hz * (t - CRUMB_BACK + 24) / 24;
                if (hx < 8 || hz < 8) return;
            } else top -= d * d * 3 / 2, bot -= d * d * 3 / 2;
        } else if (t) x += (int)(t * 7 % 11) - 5, top += (int)(t * 5 % 9) - 4, z += (int)(t * 3 % 11) - 5;
    }
    V mid = VV(x, (top + bot) / 2, z);
    int32_t reach = hx + hz + (top - bot) + ABS(rise);
    if (!seen(mid, reach + (k->under ? U(9) : 0)))
        return;
    if (show && between(x - hx, x + hx, bot, top, z - hz, z + hz)) return;
    int32_t dist = MAX(0, to_eye(mid.x, mid.y, mid.z).z - reach), each = b->style == 19 ? U(16) : dist < U(26) ? U(6) : U(14);
    int mode = clear ? ghost ? DRAW_ADD : DRAW_HALF : DRAW_SOLID;
    int lit[6][3], full[3] = { 256, 256, 256 };
    if (k->own) {
        int g = clear ? ghost ? 26 + (fsin((int)(now * 700)) >> 11) : 330 : 280 + (fsin((int)(now * 500)) >> 10);
        full[0] = full[1] = full[2] = g;
    }
    static const int nm[6][3] = { { 0, 16384, 0 }, { 0, -16384, 0 }, { 16384, 0, 0 }, { -16384, 0, 0 }, { 0, 0, 16384 }, { 0, 0, -16384 } };
    for (int f = 0; f < 6; f++) {
        if (k->own) { __builtin_memcpy(lit[f], full, sizeof full); continue; }
        light_of(nm[f][0], nm[f][1], nm[f][2], lit[f]);
        if (show) for (int j = 0; j < 3; j++) lit[f][j] = lit[f][j] * 210 >> 8;
    }
    int run = 0, ru = 0, rv = 0;                /* what moves along it */
    if (b->flags & F_CONV) run = (int)(now * (uint32_t)(ABS(b->mx) + ABS(b->mz)) / 60 / 16 & 1023);
    if (b->style == 13) ru = (int)(now * 2) & 1023, rv = (int)now & 1023;
    if (b->flags & F_ROUND) {                   /* a wheel, a flower, a shell */
        int n = 14, sway = b->style == 11 ? (int)(now * 90) : 0, c[3], swell = b->flags & F_BOUNCE ? fsin((int)(now * 900 + (uint32_t)i * 9000)) >> 10 : 0;
        int32_t puff = b->flags & F_BOUNCE ? 26 + swell : 0;
        int rings = k->fit ? 1 : MAX(2, cuts(hx, U(4)));
        n = k->fit ? 14 : 24;
        static struct vtx g0[2][25];
        for (int r = 0; r <= rings; r++)
            for (int s = 0; s <= n; s++) {
                int a = s * 65536 / n + sway, e = a - sway;
                int32_t px = (int32_t)((int64_t)hx * r / rings * fsin(a) >> 14), pz = (int32_t)((int64_t)hx * r / rings * fcos(a) >> 14);
                V p = VV(x + px, top + (r ? 0 : puff), z + pz);
                __builtin_memcpy(c, lit[0], sizeof c), lamps_on(p, c);
                g0[r & 1][s] = k->fit ? eyed(p, 512 + r * (fsin(e) * 500 >> 14), 512 - r * (fcos(e) * 500 >> 14), c) : eyed(p, px + U(64), U(64) - pz, c);
                if (r && s) quad(&g0[~r & 1][s - 1], &g0[~r & 1][s], &g0[r & 1][s], &g0[r & 1][s - 1], k->top, mode);
            }
        for (int s = 0; s < n; s++) {
            int a0 = s * 65536 / n + sway, a1 = (s + 1) * 65536 / n + sway;
            V p = VV(x + (int32_t)((int64_t)hx * fsin(a0) >> 14), top, z + (int32_t)((int64_t)hx * fcos(a0) >> 14)), q = VV(x + (int32_t)((int64_t)hx * fsin(a1) >> 14), top, z + (int32_t)((int64_t)hx * fcos(a1) >> 14));
            struct vtx a = eyed(p, 0, 0, c), e = eyed(q, 0, 0, c);
            int sc[3];
            light_of(fsin((a0 + a1) / 2), 0, fcos((a0 + a1) / 2), sc);
            int32_t in = b->style == 7 ? 800 : 1000;
            V p2 = VV(x + (p.x - x) * in / 1000, bot, z + (p.z - z) * in / 1000), q2 = VV(x + (q.x - x) * in / 1000, bot, z + (q.z - z) * in / 1000);
            int32_t each_u = k->fit ? 300 : MAX(256, (hx * 6 / n + 128) / 256 * 256);
            struct vtx f = eyed(p2, s * each_u, top - bot, sc), g = eyed(q2, s * each_u + each_u, top - bot, sc);
            __builtin_memcpy(&a.r, sc, sizeof sc), __builtin_memcpy(&e.r, sc, sizeof sc), a.u = s * each_u, a.v = 0, e.u = a.u + each_u, e.v = 0;
            quad(&a, &e, &g, &f, b->style == 11 ? X_GOLD : k->side, mode);
        }
        if (b->style == 7) {                    /* its stalk */
            int sc[3];
            light_of(0, 0, 0, sc);
            for (int s = 0; s < 4; s++) {
                int a0 = s * 16384, a1 = a0 + 16384;
                V p = VV(x + (fsin(a0) * 60 >> 14), bot, z + (fcos(a0) * 60 >> 14)), q = VV(x + (fsin(a1) * 60 >> 14), bot, z + (fcos(a1) * 60 >> 14));
                struct vtx a = eyed(p, 0, 0, sc), e = eyed(q, 200, 0, sc), f = eyed(VV(p.x, bot - U(9), p.z), 0, 4000, sc), g = eyed(VV(q.x, bot - U(9), q.z), 200, 4000, sc);
                quad(&a, &e, &g, &f, X_BARK, DRAW_SOLID);
            }
        }
        if (k->under) hanging(x, z, hx * 3 / 4, hx * 3 / 4, bot, l->zone == 1 ? X_GIRDER : l->zone == 3 && k->under == X_ROCK + 1 ? X_CORESIDE : k->under - 1, i, 8);
        return;
    }
    /* how high the four corners are */
    int32_t yn = top, ys = top, ye = 0, yw = 0;
    if (b->flags & F_RAMP_N) yn = top + rise;
    if (b->flags & F_RAMP_E) ye = rise, yw = 0;
    V c[4] = { VV(x - hx, yn + yw, z + hz), VV(x + hx, yn + ye, z + hz), VV(x + hx, ys + ye, z - hz), VV(x - hx, ys + yw, z - hz) };         /* north-west, and round */
    int nx = cuts(2 * hx, each), nz = cuts(2 * hz, each);
#define EDGE(a) ((a) & ~1023)
    if (eye.y > MIN(MIN(c[0].y, c[1].y), MIN(c[2].y, c[3].y)) || clear) {
        int32_t u[4], v[4];
        for (int j = 0; j < 4; j++) {
            if (k->fit) u[j] = (j == 1 || j == 2) * 1023, v[j] = (j >= 2) * 1023;
            else u[j] = c[j].x - EDGE(x - hx) + ru, v[j] = -(c[j].z) + EDGE(z + hz) + 1024 + rv;
            if (b->flags & F_CONV) {            /* the arrows go the way it goes */
                int32_t s = c[j].x - x + hx, t = c[j].z - z + hz;
                if (ABS(b->mz) >= ABS(b->mx)) u[j] = s * 1023 / (2 * hx), v[j] = b->mz > 0 ? 2 * hz - t + run : t + run;
                else u[j] = t * 1023 / (2 * hz), v[j] = b->mx > 0 ? 2 * hx - s + run : s + run;
            }
        }
        patch(c, u, v, nx, nz, k->top, mode, lit[0], k->own);
    }
    if (clear) return;
    if (eye.y < bot && !k->under) {
        V q[4] = { VV(x - hx, bot, z + hz), VV(x + hx, bot, z + hz), VV(x + hx, bot, z - hz), VV(x - hx, bot, z - hz) };
        int32_t u[4] = { 0, 2 * hx, 2 * hx, 0 }, v[4] = { 0, 0, 2 * hz, 2 * hz };
        if (k->fit) u[1] = u[2] = v[2] = v[3] = 1023;
        patch(q, u, v, nx, nz, k->side, mode, lit[1], k->own);
    }
    for (int f = 0; f < 4; f++) {
        static const uint8_t ends[4][2] = { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 } };
        static const uint8_t face[4] = { 4, 2, 5, 3 };
        if ((f == 0 && eye.z < z + hz) || (f == 1 && eye.x < x + hx) || (f == 2 && eye.z > z - hz) || (f == 3 && eye.x > x - hx))
            continue;
        V a = c[ends[f][1]], e = c[ends[f][0]];                 /* left and right, seen from outside */
        int32_t wide = f & 1 ? 2 * hz : 2 * hx, base = f & 1 ? a.z : a.x, high = MAX(a.y, e.y) - bot;
        int32_t cut = k->side == X_BANK && high > U(4) ? U(7) / 2 : high;
        base = EDGE(base) - base;
        int32_t from = 0;
        for (int part = 0; part < 2 && from < high; part++) {
            int32_t to = part ? high : cut;
            V q[4] = { VV(a.x, a.y - from, a.z), VV(e.x, e.y - from, e.z), VV(e.x, to == high ? bot : e.y - to, e.z), VV(a.x, to == high ? bot : a.y - to, a.z) };
            int32_t u[4] = { -base, -base + wide, -base + wide, -base }, v[4] = { from, from, from + e.y - bot, from + a.y - bot };
            if (to != high) v[2] = v[3] = to;
            if (part) v[0] = v[1] = 0, v[2] = v[3] = to - from;
            if (k->fit) u[0] = u[3] = 0, u[1] = u[2] = 1023, v[0] = v[1] = 0, v[2] = v[3] = b->style == 5 || b->style == 14 || b->style == 15 || b->style == 17 ? 1023 : MIN(high, 1023);
            if (k->fit && high < 400 && b->style != 5) v[2] = v[3] = high;
            patch(q, u, v, cuts(wide, each), MIN(4, cuts(to - from, each)), part ? X_ROCK : k->side, mode, lit[face[f]], k->own);
            from = to;
        }
    }
#undef EDGE
    if (k->under && !b->period && !(b->flags & (F_GATE | F_BRIDGE)) && b->bot + 4 * P > l->floor && dist < U(70)) {
        if (l->zone == 1) {         /* legs, going down into it all */
            for (int s = 0; s < 4; s++) {
                int32_t lx = x + (s & 1 ? 1 : -1) * (hx - 90), lz = z + (s & 2 ? 1 : -1) * (hz - 90), y1 = bot - U(26);
                for (int f = 0; f < 4; f++) {
                    int32_t ax = f == 0 || f == 3 ? -70 : 70, az = f < 2 ? 70 : -70, bx = f < 2 ? 70 : -70, bz = f == 0 || f == 3 ? 70 : -70;
                    int dark[3] = { 40, 30, 30 }, *g = lit[f == 0 ? 4 : f == 1 ? 2 : f == 2 ? 5 : 3];
                    struct vtx p0 = eyed(VV(lx + ax, bot, lz + az), 0, 0, g), p1 = eyed(VV(lx + bx, bot, lz + bz), 512, 0, g), p2 = eyed(VV(lx + bx, y1, lz + bz), 512, U(26), dark), p3 = eyed(VV(lx + ax, y1, lz + az), 0, U(26), dark);
                    quad(&p0, &p1, &p2, &p3, X_GIRDER, DRAW_SOLID);
                }
            }
        } else hanging(x, z, hx, hz, bot, l->zone == 3 && k->under == X_ROCK + 1 ? X_CORESIDE : k->under - 1, i, l->zone == 0 ? 12 : l->zone == 2 ? 5 : 9);
    }
}

/* ---- shapes to make things of ---- */
struct pose { V at; int m[3][3], size; };       /* size: 256 as it is */
static uint32_t paint = 0xffffff;               /* the colour of what is made next, */
static int skin = X_WHITE, shine, own;          /* its picture, how much it gleams, whether it is its own light (256 for as painted) */
static int blend = DRAW_SOLID;
static int fine = 8;                            /* how round */
static struct pose pose_at(int32_t x, int32_t y, int32_t z, int yaw, int pitch, int roll, int size)
{
    struct pose p = { VV(x, y, z), { { 0 } }, size };
    int sy = fsin(yaw), cy = fcos(yaw), sp = fsin(pitch), cp = fcos(pitch), sr = fsin(roll), cr = fcos(roll);
    int a[3][3] = { { cr, sr, 0 }, { -cp * sr >> 14, cp * cr >> 14, sp }, { sp * sr >> 14, -sp * cr >> 14, cp } };       /* pitch after roll */
    for (int j = 0; j < 3; j++)
        p.m[0][j] = (cy * a[0][j] + sy * a[2][j]) >> 14, p.m[1][j] = a[1][j], p.m[2][j] = (-sy * a[0][j] + cy * a[2][j]) >> 14;
    return p;
}
static V turned(const struct pose *p, int32_t x, int32_t y, int32_t z)
{
    return VV((int32_t)(((int64_t)x * p->m[0][0] + (int64_t)y * p->m[0][1] + (int64_t)z * p->m[0][2]) >> 14), (int32_t)(((int64_t)x * p->m[1][0] + (int64_t)y * p->m[1][1] + (int64_t)z * p->m[1][2]) >> 14),
              (int32_t)(((int64_t)x * p->m[2][0] + (int64_t)y * p->m[2][1] + (int64_t)z * p->m[2][2]) >> 14));
}
static V placed(const struct pose *p, int32_t x, int32_t y, int32_t z)
{
    V v = turned(p, x, y, z);
    return VV(p->at.x + v.x * p->size / 256, p->at.y + v.y * p->size / 256, p->at.z + v.z * p->size / 256);
}
static struct pose pose_in(const struct pose *o, int32_t x, int32_t y, int32_t z, int yaw, int pitch, int roll)
{
    struct pose q = pose_at(0, 0, 0, yaw, pitch, roll, o->size), r = q;
    r.at = placed(o, x, y, z);
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            r.m[i][j] = (o->m[i][0] * q.m[0][j] + o->m[i][1] * q.m[1][j] + o->m[i][2] * q.m[2][j]) >> 14;
    return r;
}
static struct pose upon(const struct pose *o, int32_t x, int32_t y, int32_t z) { struct pose r = *o; r.at = placed(o, x, y, z); return r; }
static int here[3];                             /* the lamps, where this thing is */
static void stand(V p) { here[0] = here[1] = here[2] = 0; lamps_on(p, here); }
static struct vtx shaped(const struct pose *p, V at, V n, int32_t u, int32_t v)  /* n in the shape's own directions */
{
    int c[3];
    if (own) {
        c[0] = c[1] = c[2] = own;
    } else {
        V w = turned(p, n.x, n.y, n.z);
        light_of(w.x, w.y, w.z, c);
        for (int j = 0; j < 3; j++) c[j] += here[j];
        if (shine) {                            /* the sun in it, about halfway to the eye */
            int h = ((w.x >> 2) * ((air->dir[0] - eye.m[2][0]) >> 2) + (w.y >> 2) * ((air->dir[1] - eye.m[2][1]) >> 2) + (w.z >> 2) * ((air->dir[2] - eye.m[2][2]) >> 2)) >> 10;
            h = MAX(0, h - 17000);
            for (int j = 0; j < 3; j++) c[j] += h * shine >> 12;
        }
    }
    struct vtx o = eyed(placed(p, at.x, at.y, at.z), u, v, c);
    o.r = o.r * (int)(paint >> 16 & 255) >> 8, o.g = o.g * (int)(paint >> 8 & 255) >> 8, o.b = o.b * (int)(paint & 255) >> 8;
    return o;
}
/* A ball, or the part of it between two latitudes (-16384 the foot, 16384 the crown). */
static void globe(const struct pose *p, int32_t x, int32_t y, int32_t z, int32_t rx, int32_t ry, int32_t rz, int from, int to)
{
    int n = MIN(12, fine), m = MAX(1, (to - from) * (fine / 2) / 32768 + ((to - from) * (fine / 2) % 32768 > 8000));
    struct vtx g[2][13];
    for (int j = 0; j <= m; j++) {
        int la = from + (to - from) * j / m, cl = fcos(la), sl = fsin(la);
        for (int i = 0; i <= n; i++) {
            int a = i * 65536 / n, nx = fsin(a) * cl >> 14, nz = fcos(a) * cl >> 14;
            g[j & 1][i] = shaped(p, VV(x + (rx * nx >> 14), y + (ry * sl >> 14), z + (rz * nz >> 14)), VV(nx, sl, nz), i * 2048 / n, (16384 - la) / 32);
        }
        if (j)
            for (int i = 0; i < n; i++) quad(&g[~j & 1][i], &g[~j & 1][i + 1], &g[j & 1][i + 1], &g[j & 1][i], skin, blend);
    }
}
static void ball(const struct pose *p, int32_t x, int32_t y, int32_t z, int32_t r) { globe(p, x, y, z, r, r, r, -16384, 16384); }
static void egg(const struct pose *p, int32_t x, int32_t y, int32_t z, int32_t rx, int32_t ry, int32_t rz) { globe(p, x, y, z, rx, ry, rz, -16384, 16384); }
/* From one place to another, round, as thick as ra and then rb; ends: 1 the first closed, 2 the second. */
static void tube(const struct pose *p, V a, V b, int32_t ra, int32_t rb, int ends)
{
    int n = MIN(12, fine);
    int64_t dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
    int d = MAX(1, fsqrt(dx * dx + dy * dy + dz * dz)), ax = (int)(dx * 16384 / d), ay = (int)(dy * 16384 / d), az = (int)(dz * 16384 / d);
    int ux, uy, uz;                             /* across it, twice */
    if (ABS(ay) > 14000) ux = 16384, uy = 0, uz = 0; else ux = 0, uy = 16384, uz = 0;
    int dot = (ux * ax + uy * ay + uz * az) >> 14;
    ux -= dot * ax >> 14, uy -= dot * ay >> 14, uz -= dot * az >> 14;
    int q = MAX(1, fsqrt((int64_t)ux * ux + (int64_t)uy * uy + (int64_t)uz * uz));
    ux = ux * 16384 / q, uy = uy * 16384 / q, uz = uz * 16384 / q;
    int vx = (ay * uz - az * uy) >> 14, vy = (az * ux - ax * uz) >> 14, vz = (ax * uy - ay * ux) >> 14;
    struct vtx s[2][13], e;
    V na = VV(-ax, -ay, -az), nb = VV(ax, ay, az);
    for (int i = 0; i <= n; i++) {
        int k = i * 65536 / n, c = fcos(k), t = fsin(k), nx = (ux * c + vx * t) >> 14, ny = (uy * c + vy * t) >> 14, nz = (uz * c + vz * t) >> 14;
        V no = VV(nx, ny, nz);
        s[0][i] = shaped(p, VV(a.x + (ra * nx >> 14), a.y + (ra * ny >> 14), a.z + (ra * nz >> 14)), no, i * 1024 / n, 0);
        s[1][i] = shaped(p, VV(b.x + (rb * nx >> 14), b.y + (rb * ny >> 14), b.z + (rb * nz >> 14)), no, i * 1024 / n, MIN(d * 2, 2048));
        if (i) quad(&s[0][i - 1], &s[0][i], &s[1][i], &s[1][i - 1], skin, blend);
    }
    for (int k = 0; k < 2; k++) {
        if (!(ends >> k & 1) || !(k ? rb : ra)) continue;
        V mid = k ? b : a, no = k ? nb : na;
        int32_t r = k ? rb : ra;
        e = shaped(p, mid, no, 512, 512);
        struct vtx f[13];
        for (int i = 0; i <= n; i++) {
            int g = i * 65536 / n, c = fcos(g), t = fsin(g);
            f[i] = shaped(p, VV(mid.x + (r * ((ux * c + vx * t) >> 14) >> 14), mid.y + (r * ((uy * c + vy * t) >> 14) >> 14), mid.z + (r * ((uz * c + vz * t) >> 14) >> 14)), no, 512 + (c * 500 >> 14), 512 + (t * 500 >> 14));
            if (i) tri(&e, &f[i - 1], &f[i], skin, blend);
        }
    }
}
/* A box round (x, y, z), half as big as hx, hy, hz, its top tx and tz of 256 as wide. */
static void brick(const struct pose *p, int32_t x, int32_t y, int32_t z, int32_t hx, int32_t hy, int32_t hz, int tx, int tz)
{
    V c[8];
    for (int i = 0; i < 8; i++) {
        int up = i >> 2;
        c[i] = VV(x + ((i & 3) == 0 || (i & 3) == 3 ? -1 : 1) * hx * (up ? tx : 256) / 256, y + (up ? hy : -hy), z + ((i & 3) < 2 ? 1 : -1) * hz * (up ? tz : 256) / 256);
    }
    static const uint8_t f[6][4] = { { 4, 5, 6, 7 }, { 3, 2, 1, 0 }, { 5, 4, 0, 1 }, { 7, 6, 2, 3 }, { 6, 5, 1, 2 }, { 4, 7, 3, 0 } };
    static const int16_t n[6][3] = { { 0, 16384, 0 }, { 0, -16384, 0 }, { 0, 0, 16384 }, { 0, 0, -16384 }, { 16384, 0, 0 }, { -16384, 0, 0 } };
    for (int i = 0; i < 6; i++) {
        struct vtx v[4];
        for (int j = 0; j < 4; j++) v[j] = shaped(p, c[f[i][j]], VV(n[i][0], n[i][1], n[i][2]), (j == 1 || j == 2) * 1023, (j >= 2) * 1023);
        quad(&v[0], &v[1], &v[2], &v[3], skin, blend);
    }
}
/* A flat piece: a, b, c, d its corners in order. */
static void sheet(const struct pose *p, V a, V b, V c, V d, V n, int32_t u0, int32_t v0, int32_t u1, int32_t v1)
{
    struct vtx q[4] = { shaped(p, a, n, u0, v0), shaped(p, b, n, u1, v0), shaped(p, c, n, u1, v1), shaped(p, d, n, u0, v1) };
    quad(&q[0], &q[1], &q[2], &q[3], skin, blend);
}
/* Two pictures across each other, standing up. */
static void bush(const struct pose *p, int32_t w, int32_t h, int32_t sway)
{
    for (int k = 0; k < 2; k++) {
        int32_t a = k ? 0 : w, b = k ? w : 0;
        sheet(p, VV(-a + sway, h, -b), VV(a + sway, h, b), VV(a, 0, b), VV(-a, 0, -b), VV(0, 16384, 0), 0, 0, 1023, 1020);
    }
}
/* Part of a ball, its middle straight ahead: an iris, a lamp. */
static void cap(const struct pose *p, int32_t r, int wide)
{
    struct pose q = pose_in(p, 0, 0, 0, 0, -16384, 0);
    int was = fine;
    fine = 12;
    int n = 12, m = 2;
    struct vtx g[2][13];
    for (int j = 0; j <= m; j++) {
        int la = 16384 - wide * j / m, cl = fcos(la), sl = fsin(la);
        for (int i = 0; i <= n; i++) {
            int a = i * 65536 / n, nx = fsin(a) * cl >> 14, nz = fcos(a) * cl >> 14;
            g[j & 1][i] = shaped(&q, VV(r * nx >> 14, r * sl >> 14, r * nz >> 14), VV(nx, sl, nz), 512 + (nx * 500 >> 14), 512 + (nz * 500 >> 14));
        }
        if (j) for (int i = 0; i < n; i++) quad(&g[~j & 1][i], &g[~j & 1][i + 1], &g[j & 1][i + 1], &g[j & 1][i], skin, blend);
    }
    fine = was;
}
static void plain(uint32_t c) { paint = c, skin = X_WHITE, own = 0, shine = 0, blend = DRAW_SOLID; }
static void plated(uint32_t c, int tex, int gleam) { paint = c, skin = tex, own = 0, shine = gleam, blend = DRAW_SOLID; }
static void lit_up(uint32_t c, int much) { paint = c, skin = X_WHITE, own = much, shine = 0, blend = DRAW_SOLID; }
/* An eye. up, down: how far the lids are shut, of 256 (more than 256: tilted wide open); tilt: a frown. */
static void eyeball(const struct pose *p, int32_t r, uint32_t white, int tex, uint32_t rim, uint32_t iris, uint32_t core, int wide, int pupil, int lx, int ly, uint32_t lid, int up, int down, int tilt)
{
    plated(white, tex, 90), globe(p, 0, 0, 0, r, r, r, -16384, 16384);
    struct pose q = pose_in(p, 0, 0, 0, lx, ly, 0);
    lit_up(rim, 256), cap(&q, r * 101 / 100, wide);
    lit_up(iris, 290), cap(&q, r * 103 / 100, wide * 13 / 16);
    lit_up(core, 320), cap(&q, r * 105 / 100, wide * 9 / 16);
    lit_up(0x080c18, 256), cap(&q, r * 107 / 100, MIN(wide * 3 / 4, wide * pupil / 256));
    struct pose g = pose_in(&q, 0, 0, 0, -wide * 3 / 8, wide * 3 / 8, 0);       /* the window, in it */
    lit_up(0xffffff, 256), cap(&g, r * 108 / 100, wide / 6);
    plated(lid, X_WHITE, 60);
    for (int k = 0; k < 2; k++) {
        int shut = k ? down : up;
        if (shut < 60) continue;
        struct pose t = pose_in(p, 0, 0, 0, 0, k ? 32768 + 8192 - shut * 40 : 9000 - shut * 60 + 0, k ? 0 : tilt);
        globe(&t, 0, 0, 0, r * 115 / 100, r * 115 / 100, r * 115 / 100, 0, 16384);
    }
}

static uint32_t dimmed(uint32_t c, int t) { return mixed(0, c, MAX(0, MIN(256, t))); }
/* ---- VECTOR ---- */
enum { ACT_NONE, ACT_SLEEP, ACT_LOOK, ACT_GIVE, ACT_DOZE };
enum { NOD = 2050 };                            /* how long he can stand about before he sits down */
enum { MOOD_CALM, MOOD_HAPPY, MOOD_WIDE, MOOD_HURT, MOOD_CROSS, MOOD_SLEEPY, MOOD_SAD, MOOD_SHUT };
static struct { int32_t x, y, z, tx, ty, tz; int yaw, pitch, hand, shake, dist, flat, ax, az, rate, rise, tip, in, pull, free, base, nod; bool set; } cam;       /* x..: where it is; t..: what it follows */
static int32_t sunk;                            /* how far down the Foreman still is */
static bool lurking;                            /* it has not come yet */
static struct { bool on, only; int32_t x, y, z, r; int yaw, pitch, broken, shut; } guest;            /* the Null, when a scene wants it */
enum { FLIES = 22 };                         /* how long a crystal takes to go and be counted */
static struct { bool away; int act, step, steps, idle, mood, moodt, wave, lean, tilt, squash, squashv, gold, blink, dim, skid, teeter, shake, dizzy, about, facing, ride, rock, rocked, rolled, trail, trailt, counted, fly[6]; int32_t lx, ly; } him;         /* how he is going; gold, big: what has been unlocked */
static void leg(const struct pose *b, int side, int swing, int bend, uint32_t shell, uint32_t trim)
{
    struct pose h = pose_in(b, side * 40, -34, 0, 0, swing, 0);
    plated(0x4c5468, X_WHITE, 80), tube(&h, VV(0, 0, 0), VV(0, -44, 0), 15, 13, 0);
    struct pose k = pose_in(&h, 0, -44, 0, 0, -bend, 0);
    plated(trim, X_WHITE, 60), ball(&k, 0, 0, 0, 18);
    plated(0x4c5468, X_WHITE, 80), tube(&k, VV(0, 0, 0), VV(0, -34, 0), 12, 14, 0);
    struct pose f = pose_in(&k, 0, -44, 0, 0, bend - swing / 2, 0);
    plated(shell, X_PLATE, 60), globe(&f, 0, -12, 14, 34, 30, 50, -1500, 16384);
    plated(trim, X_WHITE, 40), tube(&f, VV(0, -18, 14), VV(0, -10, 14), 40, 38, 3);
}
static void arm(const struct pose *b, int side, int swing, int out, int bend, uint32_t shell, uint32_t trim)
{
    struct pose h = pose_in(b, side * 74, 30, 0, 0, swing, -side * out);
    plated(trim, X_WHITE, 60), ball(&h, 0, 0, 0, 22);
    plated(0x4c5468, X_WHITE, 80), tube(&h, VV(0, 0, 0), VV(0, -52, 0), 11, 11, 0);
    struct pose e = pose_in(&h, 0, -52, 0, 0, bend, 0);
    plated(shell, X_PLATE, 60), tube(&e, VV(0, 6, 0), VV(0, -40, 0), 17, 26, 1);
    plated(trim, X_WHITE, 60), egg(&e, 0, -56, 0, 27, 24, 27);
    plated(0x4c5468, X_WHITE, 60);
    for (int i = -1; i <= 1; i += 2) tube(&e, VV(i * 12, -68, 6), VV(i * 15, -92, 14), 9, 6, 2);
    tube(&e, VV(0, -66, -10), VV(0, -86, -16), 9, 6, 2);
}
static void draw_vector(int32_t x, int32_t y, int32_t z, int yaw, const struct world *w, int size)
{
    uint32_t shell = him.gold ? 0xffd860 : 0xfff6e6, trim = him.gold ? 0xf0f4ff : 0xff8c2c, blue = 0x48ccff;
    int age = (int)now, speed = fsqrt(((int64_t)w->vx * w->vx + (int64_t)w->vz * w->vz)), run = MIN(256, speed * 256 / RUN);
    int swing = fsin(him.step) * run >> 8, bob = ABS(fcos(him.step)) * run >> 8, breath = fsin(age * 500);
    int al = -swing * 3 / 4, ar = swing * 3 / 4, ol = 2600 + (breath >> 5), or = ol, bl = 2600 + run * 14, br = bl, stride = fcos(him.step) * run >> 8, ll = swing * 6 / 8, lr = -swing * 6 / 8, kl = MAX(0, stride) * 9 / 8 + 700, kr = MAX(0, -stride) * 9 / 8 + 700;     /* the foot that comes forward is off the ground */
    int pitch = -run * 10 - him.tilt, roll = him.lean, up = 0, tall = 256 + (breath >> 11), hp = 0, hy = him.lx, hr = 0;
    bool spinning = w->spin > 14;
    if (him.act == ACT_DOZE) {                  /* sat down, and nodding */
        int in = MIN(256, (him.idle - NOD) * 9), nod = fsin(age * 170);
        up = -84 * in / 256, ll = lr = 15200 * in / 256, kl = kr = 700, pitch = 900 * in / 256, al = ar = 3600 * in / 256, ol = or = 3200, bl = br = 5600 * in / 256, hp = -(3600 + (nod >> 3)) * in / 256, tall = 250 + (nod >> 11);
    } else if (him.act == ACT_SLEEP) hp = -5200, al = ar = 400, ol = or = 1500, tall = 236, bl = br = 900;
    else if (him.act == ACT_GIVE) al = ar = -17000, ol = or = 1200, bl = br = 3500, hp = -1500 + (fsin(age * 200) >> 5);
    else if (him.act == ACT_LOOK) hp = 2600, hy += fsin(age * 170) >> 2;
    else if (w->done) {                              /* he has done it, and he dances */
        int k = age * 1500;
        up = ABS(fsin(k)) >> 9, al = ar = -26000, ol = 3000 + (fsin(k) >> 3), or = 3000 - (fsin(k) >> 3), ll = lr = 0, kl = kr = 900, yaw += fsin(k / 2) >> 2, hr = fsin(k) >> 4, pitch = 0;
    } else if (him.ride) {                      /* sat in it, and holding on; or not */
        int hang = MIN(256, him.ride - 1), b = fsin(age * 2700) >> 5;
        run = 0, swing = bob = 0, up = 40 + hang * 90 / 256, ll = lr = 11000 - hang * 26, kl = kr = 3000, pitch = 700 + him.rock * 3, roll = him.lean / 2;
        al = -9500 - hang * 70 + b * hang / 64, ar = -9500 - hang * 70 - b * hang / 64, ol = or = 2400 + hang * 14, bl = br = 3400 - hang * 12, hp = -900 + hang * 6 - him.rock * 2, hr = -him.lean / 3;
    } else if (w->stun && w->ground == 0) {
        al = ar = -20000, ol = or = 7000, pitch = 3600, ll = 5000, lr = 3000, hp = 1500;
    } else if (w->pound) {
        pitch = w->pound < 12 ? -w->pound * 65536 / 12 : 0, ll = lr = 9000, kl = kr = 14000, al = ar = 4000, ol = or = 9000;
    } else if (w->dash) {
        pitch = -8200, al = ar = 11000, ol = or = 2500, ll = -9000, lr = -7000, hp = 6400;
    } else if (w->wet && !w->ground) {          /* he was not built for this, and does it anyway */
        int k = age * 700, kick = fsin(age * 1900) >> 2;
        pitch = -3000 - run * 26, hp = -pitch * 3 / 4, al = ar = -12000 + (fsin(k) >> 1), ol = or = 5000 + (fcos(k) >> 1), ll = kick, lr = -kick, kl = kr = 1800, bl = br = 1500;
    } else if (w->ground && him.skid) {         /* heels down, arms out */
        int k = MIN(256, him.skid * 40), back = him.skid > 100 ? 1 : 0;
        if (back) k = MIN(256, (him.skid - 100) * 40);
        pitch = (back ? 5200 : -4600) * k / 256, ll = 9000 * k / 256, lr = (back ? 6200 : -9500) * k / 256, kl = kr = 1500, al = (back ? 5000 : -7000) * k / 256, ar = -al, ol = or = 9500 * k / 256, hp = (back ? -2600 : 2400) * k / 256, roll = 1800 * k / 256;
    } else if (w->ground && him.teeter) {       /* there is nothing there */
        int k = MIN(256, him.teeter * 12), a = age * 4600;
        al = a, ar = a + 32768, ol = or = 6800, bl = br = 1200, pitch = (fsin(age * 900) >> 3) * k / 256 + 700, roll = (fcos(age * 760) >> 4) * k / 256, ll = 2600, lr = -2600, kl = 1500 + (fsin(age * 1900) >> 4), kr = 900, hp = -2400;
    } else if (!w->ground) {
        if (w->vy > 0) al = ar = -9000 - run * 10, ol = or = 5200, ll = 6000, kl = 9000, lr = -2500, kr = 5000, hp = 900;
        else {                                  /* arms up, feet reaching for the ground; a long way down, he flaps */
            int far = w->vy < -2700 ? fsin(age * 7000) >> 2 : 0, down = MIN(256, -w->vy / 8);
            al = ar = -9000 - down * 46 + far / 2, ol = or = 5200 + down * 12 + far, ll = 4200, lr = -1200, kl = 5200 - down * 12, kr = 4600 - down * 12, hp = -down * 9, pitch = -run * 6 - down * 8;
        }
        if (w->jumps && w->vy > 0) pitch += (LEAP2 - w->vy) * 65536 / LEAP2;
    } else if (!run) {                          /* he can't just stand there */
        int k = him.idle % NOD, q, face = MAX(-13000, MIN(13000, turn_to(yaw + him.facing * him.about / 256, cam.yaw + 32768)));
        hr = fsin(age * 260) >> 5;
#define FOR(a, b) (k > (a) && k < (b) && (q = MIN(256, MIN(k - (a), (b) - k) * 14)) > 0)
        if FOR(260, 420) hy += fsin((k - 260) * 410) >> 1;
        if FOR(520, 700) hy += face * q / 256, ar = -25000 * q / 256, or = 3500 + (fsin(k * 3400) >> 3), br = 3000, hr = 1500 * q / 256;                   /* you, there: hello */
        if FOR(820, 1040) {                     /* and what is keeping you? */
            int tap = MAX(0, fsin(k * 2300)) >> 3;
            hy += face * q / 256, ll = 900 + tap, kl = 500, hp = -1200 * q / 256, al = ar = 1200, ol = or = 7800 * q / 256 + 2600, bl = br = 13500 * q / 256 + 1000, roll = 1000 * q / 256;
        }
        if FOR(1130, 1290) al = ar = -29500 * q / 256, ol = or = 2600 + 2600 * q / 256, bl = br = 900, hp = 4200 * q / 256, pitch += 1500 * q / 256, tall += q / 10;   /* a stretch */
        if FOR(1380, 1560) ar = -19000 * q / 256 + (fsin(k * 2600) >> 3) * q / 256, or = 1200 - 3400 * q / 256, br = 7600 * q / 256 + (fcos(k * 2600) >> 4), hp = 1300 * q / 256, hy += fsin(k * 1300) >> 5;       /* he does his window */
        if FOR(1640, 1960) {                    /* nobody is looking */
            int b = fsin(k * 1092);             /* two beats to the second */
            al = (-9000 + b) * q / 256, ar = (-9000 - b) * q / 256, ol = or = 5200, bl = br = 7000 * q / 256, up = ABS(b) >> 11, ll = MAX(0, b) >> 2, kl = MAX(0, b) >> 1, lr = MAX(0, -b) >> 2, kr = MAX(0, -b) >> 1, roll = (b >> 3) * q / 256, hr = -(b >> 3) * q / 256, yaw += (fsin((k - 1640) * 205) >> 1) * q / 256;
        }
#undef FOR
        if (w->cells == 1 && !him.away) hp -= 2600, al = ar = -900, ol = or = 1500, pitch -= 1500;                     /* he is not at his best */
    }
    yaw += him.facing * him.about / 256;        /* nobody waves with his back to you */
    if (him.shake) yaw += (fsin(him.shake * 9000) >> 2) * him.shake / 40, hr += (fcos(him.shake * 9000) >> 3) * him.shake / 40, ol = or = 6000;       /* like a dog */
    if (him.dizzy) hy += (fsin(age * 1500) >> 3) * him.dizzy / 60, hr += (fcos(age * 1500) >> 3) * him.dizzy / 60;
    if (spinning) yaw += (SPIN + 14 - w->spin) * 65536 * 2 / SPIN, al = ar = 0, ol = or = 13500, bl = br = 0;
    int sq = MAX(-60, MIN(110, him.squash / 16)), sink = sq;            /* down on his knees with it, or drawn out by the speed */
    if (sq) tall = tall * (256 - sq * 3 / 4) / 256;
    if (sq > 0 && w->ground) ll += sq * 56, lr += sq * 56, kl += sq * 112, kr += sq * 112, al += sq * 30, ar += sq * 30, ol += sq * 40, or += sq * 40, pitch -= sq * 14, hp += sq * 16;
    else sink = 0;
    struct pose r = pose_at(x, y, z, yaw, 0, 0, size);
    stand(VV(x, y + 200, z));
    fine = 8;
    struct pose b = pose_in(&r, 0, (146 + (bob >> 10)) * (256 + (breath >> 11)) / 256 - sink * 2 / 5 + up, 0, 0, pitch, roll);
    leg(&b, -1, ll, kl, shell, trim), leg(&b, 1, lr, kr, shell, trim);
    plated(shell, X_PLATE, 70), globe(&b, 0, 14, 0, 74, 66 * tall / 256, 62 * (256 + sq / 2) / 256, -9000, 16384);
    plated(trim, X_WHITE, 60), tube(&b, VV(0, -40, 0), VV(0, -22, 0), 52, 66, 1);
    struct pose c = pose_in(&b, 0, 18, 8, 0, 1200, 0);          /* the heart of him */
    int beat = 256 + (fsin(age * 900) >> 8);                    /* him.dim: how far it has gone out */
    plated(0x4c5468, X_WHITE, 80), cap(&c, 60, 6200);
    lit_up(blue, MAX(60, beat - him.dim)), cap(&c, 62, 4700), lit_up(0xe8fcff, MAX(60, beat - him.dim)), cap(&c, 64, 2400);
    arm(&b, -1, al, ol, bl, shell, trim), arm(&b, 1, ar, or, br, shell, trim);
    plated(0x4c5468, X_WHITE, 60), tube(&b, VV(0, 70, 0), VV(0, 96, 0), 26, 26, 0);
    plated(0x5c6880, X_PANEL, 70), brick(&b, 0, 20, -66, 44, 40, 20, 210, 200);
    for (int s = -1; s <= 1; s += 2) lit_up(blue, MAX(60, beat - him.dim)), brick(&b, s * 20, 22, -88, 8, 22, 4, 256, 256);
    struct pose h = pose_in(&b, 0, 92, 0, hy, hp - pitch * (w->pound || w->jumps ? 0 : 3) / 4, hr - roll / 2);
    fine = 10;
    plated(shell, X_PLATE, 80), globe(&h, 0, 92, -14, 112, 98, 98, -16384, 16384);
    plated(trim, X_WHITE, 60), egg(&h, 0, 94, -16, 24, 100, 101);
    for (int s = -1; s <= 1; s += 2) tube(&h, VV(s * 96, 92, -14), VV(s * 126, 92, -14), 40, 34, 2);
    fine = 6;
    plated(0x4c5468, X_WHITE, 60), tube(&h, VV(50, 176, -30), VV(66 + (fsin(him.step * 2 + age * 300) >> 10), 244, -44), 6, 4, 0);
    lit_up(age / 34 % 2 ? 0xff6040 : 0xffc0a0, 256), ball(&h, 66 + (fsin(him.step * 2 + age * 300) >> 10), 252, -44, 14);
    fine = 12;
    struct pose e = upon(&h, 0, 92, 32);
    plated(0x303a50, X_WHITE, 90), tube(&e, VV(0, 0, -30), VV(0, 0, 40), 96, 92, 0), tube(&e, VV(0, 0, 40), VV(0, 0, 50), 92, 76, 0);
    int m = him.moodt ? him.mood : w->stun ? MOOD_HURT : !w->ground && w->vy < -1500 ? MOOD_WIDE : MOOD_CALM;
    if (w->done) m = MOOD_HAPPY;
    int lup = 34, ldn = 0, pup = 118, tilt = 0, wide = 9200, ly = him.ly, lx = him.lx / 3;
    if (m == MOOD_HAPPY) lup = 40, ldn = 200, pup = 140;
    if (m == MOOD_WIDE) lup = 0, pup = 66;
    if (m == MOOD_HURT) lup = 210, ldn = 190, tilt = 1800;
    if (m == MOOD_CROSS) lup = 130, tilt = 3000, pup = 96;
    if (m == MOOD_SLEEPY) lup = 190, ly = -1200;
    if (m == MOOD_SAD) lup = 120, tilt = -2600, ly = -1600, pup = 140;
    if (m == MOOD_SHUT || him.blink < 7) lup = 260, ldn = 160;
    int glow = MAX(24, 256 - him.dim);
    if (him.dim) eyeball(&e, 74, 0x10203c, X_WHITE, dimmed(0x1c60c0, glow), dimmed(0x38b0ff, glow), dimmed(0x9cf0ff, glow), wide, pup, lx, ly, 0x8494b4, lup, ldn, tilt);
    else eyeball(&e, 74, 0x10203c, X_WHITE, 0x1c60c0, 0x38b0ff, 0x9cf0ff, wide, pup, lx, ly, 0x8494b4, lup, ldn, tilt);
    fine = 8;
}

/* ---- the Null ---- */
static void draw_null(int32_t x, int32_t y, int32_t z, int yaw, int pitch, int32_t r, int broken_up, int shut, int age)      /* r: how big its eye is; broken_up: how far its pieces are thrown, of 256 */
{
    struct pose p = pose_at(x, y, z, yaw, pitch, fsin(age * 200) >> 5, 256);
    stand(p.at);
    fine = 12, here[0] += 60, here[1] += 50, here[2] += 80;
    eyeball(&p, r, 0xf0e8ff, X_NULLSKIN, 0x601858, 0xff3c9c, 0xffb0dc, 8200, 70 + (fsin(age * 340) >> 10), fsin(age * 230) >> 5, fsin(age * 170) >> 6, 0x2c2444, shut, shut / 2, 900);
    fine = 5;
    for (int i = 0; i < 14; i++) {              /* what it wears: pieces of what it broke */
        int a = i * 65536 / 14 + age * (i & 1 ? 90 : -70), up = fsin(i * 23000 + age * 60) / 3;
        int32_t d = r * (300 + (int)(hash2(i, 1, 3) % 130)) / 256 + r * broken_up / 100;
        struct pose q = pose_in(&p, d * fsin(a) >> 14, d * fcos(a) >> 14, (d * up >> 14) - r / 4, age * 130 + i * 7000, i * 5000 + age * 50, 0);
        plated(0x6c5c90, X_DARK, 120);
        int32_t s = r * (60 + (int)(hash2(i, 2, 3) % 70)) / 256;
        tube(&q, VV(0, -s * 2, 0), VV(0, 0, 0), 0, s * 2 / 3, 0), tube(&q, VV(0, 0, 0), VV(0, s * 3, 0), s * 2 / 3, 0, 0);
    }
    fine = 8;
}
static void bad_eye(const struct pose *p, int32_t x, int32_t y, int32_t z, int32_t r, bool stunned)            /* they all have one: it looks out of them */
{
    struct pose e = pose_in(p, x, y, z, 0, 0, 0);
    int was = fine;
    plated(0x241c34, X_WHITE, 60), ball(&e, 0, 0, 0, r);
    lit_up(stunned ? 0x3c4058 : 0xff3c9c, 290), cap(&e, r * 104 / 100, 9000);
    lit_up(stunned ? 0x20243c : 0xffd8f0, 300), cap(&e, r * 108 / 100, 3800);
    fine = was;
}

/* ---- what flies about ---- */
enum { B_GLOW, B_STAR, B_PUFF, B_CHUNK, B_RING };
static struct bit { V at, v; int32_t r, dr; uint32_t c; int16_t life, full, fall; uint8_t kind, tex; } bits[260];
static int bit_at;
static void bit_add(int kind, V at, V v, int32_t r, int32_t dr, uint32_t c, int life, int fall, int tex)
{
    bits[bit_at] = (struct bit){ at, v, r, dr, c, (int16_t)life, (int16_t)life, (int16_t)fall, (uint8_t)kind, (uint8_t)tex };
    bit_at = (bit_at + 1) % (int)ARRAY_SIZE(bits);
}
static void burst(int kind, V at, int n, int fast, int32_t r, uint32_t c, int life, int fall, int tex)
{
    for (int i = 0; i < n; i++) {
        int a = fl_rand(65536), v = fast / 2 + fl_rand(fast + 1);
        bit_add(kind, at, VV(v * fsin(a) >> 14, fl_rand(fast + 1), v * fcos(a) >> 14), r / 2 + fl_rand(r + 1), kind == B_PUFF ? 3 : 0, c, life / 2 + fl_rand(life), fall, tex);
    }
}
static void bits_step(void)
{
    for (int i = 0; i < (int)ARRAY_SIZE(bits); i++) {
        struct bit *b = &bits[i];
        if (b->life <= 0) continue;
        b->life--, b->at.x += b->v.x, b->at.y += b->v.y, b->at.z += b->v.z, b->v.y -= b->fall, b->r += b->dr;
    }
}
static void bits_draw(void)
{
    for (int i = 0; i < (int)ARRAY_SIZE(bits); i++) {
        const struct bit *b = &bits[i];
        if (b->life <= 0 || b->r <= 0) continue;
        int t = b->life * 256 / MAX(1, b->full);
        if (b->kind == B_CHUNK) {
            struct pose p = pose_at(b->at.x, b->at.y, b->at.z, i * 9000 + b->life * 1300, b->life * 1700, 0, 256);
            stand(b->at), plated(b->c, b->tex, 0), brick(&p, 0, 0, 0, b->r, b->r / 3, b->r * 2 / 3, 256, 256);
        } else if (b->kind == B_PUFF) sprite(b->at.x, b->at.y, b->at.z, b->r, b->r, i * 7000 + b->life * 60, X_PUFF, 0, 0, 64, 64, dimmed(b->c, 128), t < 120 && (i & 1) ? DRAW_HALF : DRAW_HALF);
        else if (b->kind == B_RING) {
            struct vtx v[4];
            int c[3] = { (int)(b->c >> 16 & 255) * t >> 8, (int)(b->c >> 8 & 255) * t >> 8, (int)(b->c & 255) * t >> 8 };
            for (int k = 0; k < 4; k++) v[k] = eyed(VV(b->at.x + (k == 0 || k == 3 ? -b->r : b->r), b->at.y, b->at.z + (k < 2 ? b->r : -b->r)), (k == 1 || k == 2) * 1023, (k >= 2) * 1023, c);
            quad(&v[0], &v[1], &v[2], &v[3], X_HALO, DRAW_ADD);
        } else sprite(b->at.x, b->at.y, b->at.z, b->r, b->r, b->kind == B_STAR ? b->life * 400 : 0, b->kind == B_STAR ? X_STAR : X_GLOW, 0, 0, 64, 64, dimmed(b->c, t * 3 / 4), DRAW_ADD);
    }
}
static void halo(int32_t x, int32_t y, int32_t z, int32_t r, uint32_t c, int much) { sprite(x, y, z, r, r, 0, X_GLOW, 0, 0, 64, 64, dimmed(c, much / 2), DRAW_ADD); }

/* ---- the machines ---- */
#define RUST 0xf0e4d4
static void draw_foe(const struct foedef *d, const struct foe *f, int age)
{
    int32_t x = f->x >> 4, y = f->y >> 4, z = f->z >> 4;
    int yaw = (uint16_t)f->yaw, tum = 0, roll = 0;
    bool out = f->stun > 0;
    if (f->state) {
        if (f->t > 80) return;
        tum = f->t * 4200;
        if (!f->vx && !f->vz && f->t < 40) tum = 0;             /* stamped flat */
    }
    if (out) roll = fsin(f->stun * 2600) >> 6, y -= 8;
    struct pose p = pose_at(x, y, z, yaw, tum, roll, 256);
    if (f->state && !tum) {                     /* flat at once, and springs a little */
        int h = f->t < 3 ? 40 : f->t < 14 ? 40 + (fsin((f->t - 3) * 32768 / 11) * 60 >> 14) : 40;
        if (f->t > 40) return;
        for (int k = 0; k < 3; k++) p.m[1][k] = p.m[1][k] * h / 256, p.m[0][k] = p.m[0][k] * 330 / 256, p.m[2][k] = p.m[2][k] * 330 / 256;
    }
    stand(VV(x, y + 200, z));
    fine = 8;
    /* feet go as far as the ground does: by where it is, not by the clock */
    int gone = (int)(((int64_t)(f->x - d->x) * fsin(yaw) + (int64_t)(f->z - d->z) * fcos(yaw)) >> 18), step = d->a || d->b ? gone * 210 : age * 700;
    switch (d->kind) {
    case C_CRAB:
        p.at.y += (ABS(fsin(step)) >> 10) - 8;
        for (int s = -1; s <= 1; s += 2)
            for (int k = 0; k < 3; k++) {
                int a = fsin(step + k * 21845 + (s > 0 ? 32768 : 0)), lift = MAX(0, a) >> 9, sw = fcos(step + k * 21845 + (s > 0 ? 32768 : 0)) >> 9;
                V knee = VV(s * 190, 150 + lift, (k - 1) * 100 + sw), foot = VV(s * 240, lift, (k - 1) * 130 + sw * 2);
                plated(0x8c90a0, X_WHITE, 70), tube(&p, VV(s * 100, 110, (k - 1) * 70), knee, 20, 16, 0), tube(&p, knee, foot, 18, 7, 0);
            }
        plated(0xff9058, X_RUST, 90), globe(&p, 0, 104, 0, 168, 118, 140, -4000, 16384);
        plated(0x5c6074, X_WHITE, 60), tube(&p, VV(0, 76, 0), VV(0, 104, 0), 120, 160, 1);
        for (int s = -1; s <= 1; s += 2) {      /* and it snaps */
            int open = 1200 + (ABS(fsin(age * 1500 + s * 6000)) >> 3);
            plated(0x8c90a0, X_WHITE, 60), tube(&p, VV(s * 110, 110, 90), VV(s * 150, 130, 190), 20, 20, 0);
            struct pose c = pose_in(&p, s * 150, 130, 190, 0, 0, 0), a = pose_in(&c, 0, 0, 0, -open, 0, 0), b = pose_in(&c, 0, 0, 0, open, 0, 0);
            plated(0xff7040, X_RUST, 90), egg(&a, 0, 0, 50, 26, 24, 66), egg(&b, 0, 0, 50, 26, 24, 66);
        }
        plated(0x5c6074, X_WHITE, 60), tube(&p, VV(0, 200, 40), VV(0, 262, 60), 20, 16, 0);
        bad_eye(&p, 0, 290, 66, 56, out);
        break;
    case C_HOP: {
        int k0 = f->vz & 65535, up = (f->y - d->y) >> 4, sq;     /* on a spring: long in the air, short when it lands, and gathered to go */
        if (k0 >= 31500) sq = MAX(-40, 70 - up);
        else if (k0 < 5000) sq = 70 + k0 * 60 / 5000;
        else if (k0 < 11000) sq = 130 - (k0 - 5000) * 60 / 6000;
        else sq = k0 < 26000 ? 70 + (k0 - 11000) * 60 / 15000 : 130 - (k0 - 26000) * 90 / 5500;
        if (f->state) sq = 40;
        plated(0x5c6074, X_WHITE, 70), tube(&p, VV(0, 0, 0), VV(0, 26, 0), 100, 84, 3);
        for (int k = 0; k < 7; k++) {
            int a0 = k * 24000, a1 = a0 + 24000, h0 = 26 + k * (26 - sq / 10), h1 = h0 + 26 - sq / 10;
            plated(0xc8d0e0, X_WHITE, 160), tube(&p, VV(56 * fsin(a0) >> 14, h0, 56 * fcos(a0) >> 14), VV(56 * fsin(a1) >> 14, h1, 56 * fcos(a1) >> 14), 12, 12, 0);
        }
        int h = 26 + 7 * (26 - sq / 10) + 90;
        plated(0x78d0a0, X_RUST, 90), egg(&p, 0, h, 0, 128, 118 - sq / 5, 122);
        plated(0x5c6074, X_WHITE, 60), tube(&p, VV(0, h - 22, 0), VV(0, h + 4, 0), 134, 134, 0);
        for (int s = -1; s <= 1; s += 2) plated(0xf0c840, X_WHITE, 90), tube(&p, VV(s * 60, h + 90, 0), VV(s * 100, h + 170, -20), 22, 3, 0);
        bad_eye(&p, 0, h + 22, 88, 58, out);
        break;
    }
    case C_DRONE: {
        plated(0x70b0e8, X_RUST, 100), egg(&p, 0, 150, 0, 120, 96, 120);
        plated(0x5c6074, X_WHITE, 60), tube(&p, VV(0, 138, 0), VV(0, 162, 0), 128, 128, 0), tube(&p, VV(0, 230, 0), VV(0, 290, 0), 14, 14, 0);
        bad_eye(&p, 0, 140, 84, 56, out);
        struct pose r = pose_in(&p, 0, 292, 0, out ? age * 200 : age * 9000, 0, 0);
        for (int k = 0; k < 2; k++) plated(0xe8ecf8, X_WHITE, 100), brick(&r, 0, 0, 0, k ? 24 : 220, 5, k ? 220 : 24, 256, 256);
        for (int s = -1; s <= 1; s += 2) plated(0x8c90a0, X_WHITE, 60), tube(&p, VV(s * 60, 70, 20), VV(s * 80, 10, 50), 14, 8, 0), tube(&p, VV(s * 80, 10, 50), VV(s * 40, -40, 70), 10, 4, 0);
        break;
    }
    case C_TURRET: {
        plated(0x5c6074, X_WHITE, 60);
        for (int k = 0; k < 3; k++) tube(&p, VV(0, 170, 0), VV(130 * fsin(k * 21845) >> 14, 0, 130 * fcos(k * 21845) >> 14), 22, 14, 0);
        plated(0xb878e8, X_RUST, 90), egg(&p, 0, 230, 0, 112, 100, 116);
        int back = f->t % d->c < 14 ? 14 - f->t % d->c : 0;
        plated(0x5c6074, X_WHITE, 100), tube(&p, VV(0, 210, 90 - back * 5), VV(0, 210, 230 - back * 5), 34, 42, 2);
        if (f->t % d->c > d->c - 30 && !out) lit_up(0xff80c0, 256), ball(&p, 0, 210, 230, 12 + (30 - d->c + f->t % d->c));
        bad_eye(&p, 0, 300, 50, 50, out);
        break;
    }
    case C_CHARGER: {
        int roll2 = gone * 145;                 /* its wheels turn as far as it goes */
        int fast = (int)(((int64_t)f->vx * fsin(yaw) + (int64_t)f->vz * fcos(yaw)) >> 14);
        if (!f->state) p = pose_at(x, y + (fast > 200 ? age % 4 : 0), z, yaw, -fast * 2, roll, 256);
        for (int k = 0; k < 4; k++) {
            struct pose q = pose_in(&p, k & 1 ? 120 : -120, 70, k & 2 ? 90 : -110, 0, -roll2, 0);
            plated(0x3c4050, X_WHITE, 40), tube(&q, VV(k & 1 ? 0 : -46, 0, 0), VV(k & 1 ? 46 : 0, 0, 0), 72, 72, 3);
            plated(0xf0c840, X_COG, 40), tube(&q, VV(k & 1 ? 44 : -44, 0, 0), VV(k & 1 ? 50 : -50, 0, 0), 48, 48, 3);
        }
        plated(0xf05848, X_RUST, 90), brick(&p, 0, 180, -20, 126, 84, 170, 200, 180);
        plated(0xf4c838, X_PRESS, 60), brick(&p, 0, 130, 180, 150, 86, 28, 256, 160);          /* what it does it with */
        for (int s = -1; s <= 1; s += 2) plated(0xf0ece0, X_WHITE, 90), tube(&p, VV(s * 100, 220, 130), VV(s * 170, 290, 210), 28, 4, 0);
        plated(0x5c6074, X_WHITE, 60), tube(&p, VV(60, 240, -110), VV(60, 340, -130), 22, 26, 2);
        bad_eye(&p, 0, 262, 90, 62, out);
        break;
    }
    case C_SHELL:
        if (!f->state) {                        /* its weight goes from side to side */
            int beat = d->a || d->b ? age * 1300 : age * 300, far = fsin(beat);
            p = pose_at(x, y + (ABS(fcos(beat)) >> 10), z, yaw, ABS(fcos(beat)) >> 5, roll + (far >> 4), 256), step = beat;
        }
        for (int k = 0; k < 4; k++) {
            int b2 = step + ((k ^ k >> 1) & 1) * 32768, sw = fsin(b2) >> 8, lift = MAX(0, fcos(b2)) >> 8;
            plated(0x70c078, X_RUST, 60), tube(&p, VV(k & 1 ? 130 : -130, 90, k & 2 ? 110 : -110), VV(k & 1 ? 160 : -160, lift, (k & 2 ? 130 : -130) + sw), 40, 46, 2);
        }
        plated(0x90a8d0, X_COG, 150), globe(&p, 0, 90, 0, 226, 210, 220, 0, 16384);
        plated(0x5c6074, X_WHITE, 70), tube(&p, VV(0, 66, 0), VV(0, 100, 0), 210, 234, 1);
        for (int k = 0; k < 6; k++) {
            int a = k * 10923;
            plated(0xf0ece0, X_WHITE, 100), tube(&p, VV(190 * fsin(a) >> 14, 190, 190 * fcos(a) >> 14), VV(270 * fsin(a) >> 14, 240, 270 * fcos(a) >> 14), 30, 2, 0);
        }
        plated(0x70c078, X_RUST, 60), egg(&p, 0, 120, 250, 70, 62, 74);
        bad_eye(&p, 0, 146, 288, 46, out);
        break;
    case C_EEL:
        for (int k = 9; k >= 0; k--) {
            int s = fsin(age * 1300 - k * 7000) * (30 + k * 6) >> 14;
            int32_t r = 78 - k * 6;
            plated(k & 1 ? 0x48d0c0 : 0xf4e060, X_RUST, 100), egg(&p, s, 100, -k * 92, r, r * 6 / 5, 58);
            if (!out && (age / 3 + k) % 5 == 0) lit_up(0xe0ffff, 330), tube(&p, VV(s, 100 + r, -k * 92), VV(s + fl_rand(80) - 40, 100 + r + 60, -k * 92 + 40), 5, 0, 0);
        }
        plated(0x48d0c0, X_RUST, 90), egg(&p, fsin(age * 1300) * 30 >> 14, 100, 60, 90, 90, 90);
        bad_eye(&p, 0, 124, 116, 48, out);
        break;
    case C_BAR: {
        plated(0xb0b8c8, X_WHITE, 90), tube(&p, VV(0, 0, 0), VV(0, 260, 0), 80, 46, 2);
        plated(0xf4c020, X_PRESS, 40), tube(&p, VV(0, 40, 0), VV(0, 130, 0), 86, 84, 0);
        bad_eye(&p, 0, 280, 0, 62, false);
        int32_t n = d->a >> 4;
        struct pose q = pose_in(&p, 0, 84, 0, 0, 0, 0);
        fine = 5;
        lit_up(0xff4090, 330), tube(&q, VV(0, 0, -n), VV(0, 0, n), 20, 20, 3);
        blend = DRAW_ADD, own = 90, tube(&q, VV(0, 0, -n), VV(0, 0, n), 52 + (age % 4) * 3, 52, 3), blend = DRAW_SOLID;
        fine = 8;
        break;
    }
    case C_JET: {
        int a = (int)((uint32_t)age % (uint32_t)d->c * 65536 / (uint32_t)d->c);
        plated(0x8890a0, X_GIRDER, 70), tube(&p, VV(0, 0, 0), VV(0, 50, 0), 190, 150, 0), plated(0x282830, X_GRATE, 0), tube(&p, VV(0, 46, 0), VV(0, 48, 0), 150, 140, 2);
        if (a > 24000 && a < 32768) lit_up(0xffa040, 300), tube(&p, VV(0, 50, 0), VV(0, 54, 0), 90, 90, 2);
        break;
    }
    case C_SAW: {
        struct pose q = pose_in(&p, 0, 100, 0, 0, age * 3400, 0);
        plated(0xe0e8f8, X_WHITE, 200), tube(&q, VV(-12, 0, 0), VV(12, 0, 0), 190, 190, 3);
        for (int k = 0; k < 12; k++) {
            int a = k * 5461, b2 = a + 2200;
            sheet(&q, VV(0, 186 * fcos(a) >> 14, 186 * fsin(a) >> 14), VV(0, 250 * fcos(b2) >> 14, 250 * fsin(b2) >> 14), VV(0, 188 * fcos(a + 4600) >> 14, 188 * fsin(a + 4600) >> 14), VV(0, 180 * fcos(a) >> 14, 180 * fsin(a) >> 14), VV(16384, 0, 0), 0, 0, 100, 100);
        }
        plated(0xff4838, X_WHITE, 80), tube(&q, VV(-26, 0, 0), VV(26, 0, 0), 60, 60, 3);
        break;
    }
    }
    fine = 8;
}

static V beyond(const struct level *l, int n)  /* the far side of a boss's floor, n units off: the way on from the way in */
{
    const struct box *a = &l->box[l->path[l->npath - 2]], *b = &l->box[l->path[l->npath - 1]];
    int32_t dx = b->x - a->x, dz = b->z - a->z;
    return ABS(dx) > ABS(dz) ? VV(dx > 0 ? U(n) : -U(n), 0, 0) : VV(0, 0, dz > 0 ? U(n) : -U(n));
}
static void draw_boss(const struct level *l, const struct world *w, int age)
{
    const struct foedef *d = &l->foe[l->boss];
    const struct boss *b = &w->b;
    if (b->state == 99 || lurking) return;
    int32_t x = b->x >> 4, y = b->y >> 4, z = b->z >> 4;
    bool dying = b->state == 98, open = boss_open(d->kind, b), red = b->t < 50 && b->state && (b->t / 4 & 1) && (dying || (b->hits && !open && b->state != 1));
    if (dying) x += fl_rand(41) - 20, z += fl_rand(41) - 20, y -= b->t;
    int yaw = (uint16_t)b->yaw;
    struct pose p = pose_at(x, y, z, yaw, open ? fsin(b->t * 1500) >> 7 : 0, open ? fsin(b->t * 2100) >> 7 : 0, 256);
    if (d->kind == C_HARVESTER && !dying) {     /* back on its wheels to go; nose down when it hits */
        int nod = b->state == H_CHARGE ? MIN(0, b->t * 60 - 1500) : b->state == H_STUCK && b->t < 40 ? fsin(b->t * 1900) * (40 - b->t) / 260 : 0;
        p = pose_at(x, y + (b->state == H_CHARGE ? age * 7 % 13 : b->state == H_AIM ? age / 3 % 2 * 5 : 0), z, yaw, nod + (open ? fsin(b->t * 1500) >> 8 : 0), open ? fsin(b->t * 2100) >> 8 : 0, 256);
    }
    if (d->kind == C_FOREMAN && b->state != M_LIFT && b->state != M_DROP && b->t < 12) {   /* the fist gives as it lands */
        int h = 256 - (12 - b->t) * 7;
        for (int k = 0; k < 3; k++) p.m[1][k] = p.m[1][k] * h / 256, p.m[0][k] = p.m[0][k] * (512 - h) / 256, p.m[2][k] = p.m[2][k] * (512 - h) / 256;
    }
    stand(VV(x, y + 500, z));
    if (red) here[0] += 260, here[1] += 60, here[2] += 60;
    switch (d->kind) {
    case C_HARVESTER: {
        int run = b->state == H_CHARGE ? age * 5200 : b->state == H_AIM ? age * 900 : 0;
        fine = 10;
        for (int k = 0; k < 4; k++) {
            int s = k & 1 ? 1 : -1, big = k & 2 ? 230 : 170;
            struct pose q = pose_in(&p, s * 380, big, k & 2 ? -220 : 260, 0, -run, 0);
            plated(0x3c4050, X_WHITE, 40), tube(&q, VV(-70, 0, 0), VV(70, 0, 0), big, big, 3);
            plated(0xf4d040, X_COG, 60), tube(&q, VV(s * 66, 0, 0), VV(s * 78, 0, 0), big * 5 / 8, big * 5 / 8, 3);
        }
        plated(0xf05838, X_RUST, 90), brick(&p, 0, 480, -80, 330, 240, 400, 220, 210);
        plated(0xd84028, X_RUST, 90), brick(&p, 0, 800, -200, 200, 130, 200, 190, 190);
        plated(0x505870, X_GRATE, 40), brick(&p, 0, 420, 330, 260, 130, 20, 256, 256);
        plated(0x505870, X_WHITE, 60), tube(&p, VV(190, 760, -330), VV(190, 1120, -350), 52, 60, 2), tube(&p, VV(-190, 760, -330), VV(-190, 1040, -350), 52, 60, 2);
        fine = 12;
        struct pose e = pose_in(&p, 0, 850, 0, 0, 0, 0);
        eyeball(&e, 190, 0x34284c, X_WHITE, 0x701850, 0xff3c9c, 0xffd0ea, 9400, open ? 40 : 100, open ? fsin(b->t * 3000) >> 2 : 0, open ? fcos(b->t * 3000) >> 2 : 0, 0xf05838, open ? 0 : 120, 0, 2600);
        fine = 6;
        struct pose r = pose_in(&p, 0, 220, 560, 0, -(b->state == H_STUCK ? 0 : age * 2600), 0);        /* the reel */
        plated(0x8890a0, X_WHITE, 90), tube(&r, VV(-480, 0, 0), VV(480, 0, 0), 40, 40, 3);
        for (int k = 0; k < 6; k++) {
            int a = k * 10923, s = fsin(a), c = fcos(a);
            plated(0xf4d040, X_PRESS, 70);
            sheet(&r, VV(-470, 220 * c >> 14, 220 * s >> 14), VV(470, 220 * c >> 14, 220 * s >> 14), VV(470, 150 * c >> 14, 150 * s >> 14), VV(-470, 150 * c >> 14, 150 * s >> 14), VV(0, -s, c), 0, 0, 4095, 600);
            plated(0x8890a0, X_WHITE, 70);
            for (int q = -1; q <= 1; q++) tube(&r, VV(q * 440, 0, 0), VV(q * 440, 215 * c >> 14, 215 * s >> 14), 14, 14, 0);
        }
        for (int s = -1; s <= 1; s += 2) plated(0xf05838, X_RUST, 80), tube(&p, VV(s * 300, 400, 100), VV(s * 500, 220, 560), 46, 40, 2);
        break;
    }
    case C_FOREMAN: {
        int32_t dx = d->x >> 4, dy = (d->y >> 4) - sunk, dz = d->z >> 4;
        V far = beyond(l, 21), near = beyond(l, 19);
        fine = 8;
        plated(0x9098a8, X_PRESS, 90), brick(&p, 0, 330, 0, 330, 330, 330, 210, 210);           /* the fist */
        for (int k = 0; k < 4; k++) plated(0xf4b830, X_GIRDER, 90), brick(&p, -240 + k * 160, 200, 350, 70, 190, 60, 256, 200);
        plated(0xf4b830, X_GIRDER, 90), brick(&p, -350, 300, 160, 60, 90, 170, 256, 256);
        plated(0x5c6074, X_WHITE, 80), tube(&p, VV(0, 650, 0), VV(0, 760, 0), 150, 110, 0);
        V shoulder = VV(dx - x + near.x, dy - y + U(17), dz - z + near.z), hand = VV(0, 740, 0);
        struct pose q = pose_at(x, y, z, 0, 0, 0, 256);
        V elbow = VV((shoulder.x + hand.x) / 2 + 900, MAX(shoulder.y, hand.y) + 700, (shoulder.z + hand.z) / 2);
        plated(0xf4b830, X_GIRDER, 80), tube(&q, hand, elbow, 100, 130, 0), tube(&q, elbow, shoulder, 130, 160, 0);
        plated(0x5c6074, X_COG, 100), ball(&q, elbow.x, elbow.y, elbow.z, 210);
        struct pose h = pose_at(dx + far.x, dy + U(8) + (fsin(age * 300) >> 7), dz + far.z, fatan(w->x - d->x - far.x * 16, w->z - d->z - far.z * 16), -2600, open ? fsin(age * 1500) >> 5 : 0, 640);           /* and himself, behind it all */
        stand(h.at);
        if (red) here[0] += 260;
        fine = 12;
        plated(0x9098a8, X_RUST, 90), egg(&h, 0, 0, 0, 330, 300, 280);
        plated(0xf4c020, X_WHITE, 160), globe(&h, 0, 90, 0, 360, 270, 330, 0, 16384), tube(&h, VV(0, 86, 40), VV(0, 104, 40), 420, 410, 3);     /* hard hat */
        plated(0x5c6074, X_GRATE, 40), brick(&h, 0, -200, 210, 190, 60, 60, 256, 256);
        struct pose e = pose_in(&h, 0, 0, 190, 0, 0, 0);
        eyeball(&e, 140, 0x34284c, X_WHITE, 0x701850, 0xff3c9c, 0xffd0ea, 9400, open ? 40 : 100, open ? fsin(age * 3000) >> 2 : 0, 0, 0x9098a8, open ? 20 : 130, 0, 2600);
        break;
    }
    case C_WARDEN: {
        fine = 10;                              /* something with a lamp on its head, from where it is dark */
        plated(0x3c98a8, X_RUST, 110), egg(&p, 0, 420, -60, 330, 330, 430);
        plated(0xe8d8a8, X_WHITE, 90);
        int gape = open ? 5200 : 2600 + (fsin(age * 700) >> 4);
        struct pose j = pose_in(&p, 0, 330, 120, 0, -gape, 0);
        plated(0x2c7888, X_RUST, 90), globe(&j, 0, 0, 60, 320, 200, 330, -16384, 0);
        for (int k = -3; k <= 3; k++) {
            plated(0xf8f0d8, X_WHITE, 120), tube(&j, VV(k * 80, 0, 340 - k * k * 14), VV(k * 78, 110, 360 - k * k * 14), 26, 2, 0);
            tube(&p, VV(k * 80, 330, 350 - k * k * 14), VV(k * 78, 230, 370 - k * k * 14), 26, 2, 0);
        }
        for (int s = -1; s <= 1; s += 2) {      /* fins */
            struct pose f = pose_in(&p, s * 300, 400, -80, 0, 0, s * (fsin(age * 800) >> 2));
            plated(0xffb878, X_BARK, 60), sheet(&f, VV(0, 60, 120), VV(s * 330, 160, -60), VV(s * 300, -90, -220), VV(0, -60, -120), VV(0, 16384, 0), 512, 512, 1023, 1023);
            struct pose e = pose_in(&p, s * 170, 560, 230, s * 3000, 1200, 0);
            fine = 10;
            eyeball(&e, 96, 0x34284c, X_WHITE, 0x701850, open ? 0x606080 : 0xff3c9c, 0xffd0ea, 9400, open ? 40 : 110, 0, 0, 0x3c98a8, open ? 200 : 90, 0, s * 2600);
        }
        for (int k = 0; k < 5; k++) {           /* its tail */
            int s = fsin(age * 1000 - k * 9000) * (k * 26 + 10) >> 14;
            plated(k & 1 ? 0x3c98a8 : 0x2c7888, X_RUST, 90), egg(&p, s, 420, -420 - k * 120, 210 - k * 36, 220 - k * 40, 110);
        }
        plated(0xffb878, X_BARK, 60), sheet(&p, VV(0, 640, -900), VV(fsin(age * 1000 - 50000) * 160 >> 14, 700, -1260), VV(fsin(age * 1000 - 50000) * 160 >> 14, 160, -1260), VV(0, 220, -900), VV(16384, 0, 0), 512, 0, 1023, 1023);
        fine = 6;
        V a = VV(0, 740, 60), c = VV(0, 1080 + (fsin(age * 500) >> 9), 260), e = VV(0, 960 + (fsin(age * 500) >> 9), 560);
        plated(0x2c7888, X_WHITE, 60), tube(&p, a, c, 24, 18, 0), tube(&p, c, e, 18, 12, 0);
        lit_up(open ? 0x505868 : 0xfff0a0, 330), ball(&p, e.x, e.y, e.z, 70);
        break;
    }
    case C_NULL: {
        int hard = fatan(w->x - b->x, w->z - b->z), dive = open ? 0 : -3000;
        draw_null(x, y + 512, z, hard, dive, 420, dying ? b->t * 2 : open ? 60 : 20 + (fsin(age * 200) >> 10), open ? 0 : 74, age);
        break;
    }
    }
    fine = 8;
}

/* ---- things that are wanted, and things that are used ---- */
static void ring_of(const struct pose *p, int32_t r, int32_t thick, int n)               /* round the way it faces */
{
    int was = fine;
    fine = 6;
    for (int k = 0; k < n; k++) {
        int a = k * 65536 / n, b = a + 65536 / n;
        tube(p, VV(r * fsin(a) >> 14, r * fcos(a) >> 14, 0), VV(r * fsin(b) >> 14, r * fcos(b) >> 14, 0), thick, thick, 0);
    }
    fine = was;
}
static const uint32_t skill_paint[4] = { 0x60e878, 0xffa040, 0x50c8ff, 0xd070ff };
static void draw_thing(const struct level *l, const struct world *w, int i, int age)
{
    const struct thing *t = &l->thing[i];
    int32_t x = t->x >> 4, y = (t->y >> 4) + (fsin(age * 700 + i * 7000) >> 9), z = t->z >> 4;
    struct pose p = pose_at(x, y, z, age * 520 + i * 5000, 0, 0, 256);
    stand(p.at);
    fine = 5;
    switch (t->kind) {
    case T_CRYSTAL:
        fine = 4;
        paint = 0x60d0ff, skin = X_WHITE, own = 0, shine = 260, blend = DRAW_SOLID;
        here[0] += 60, here[1] += 90, here[2] += 110;
        tube(&p, VV(0, -92, 0), VV(0, 16, 0), 0, 50, 0), paint = 0xb0f0ff, tube(&p, VV(0, 16, 0), VV(0, 80, 0), 50, 0, 0);
        break;
    case T_CELL:
        fine = 8;
        plated(0x5c6880, X_WHITE, 120), tube(&p, VV(0, -100, 0), VV(0, -60, 0), 66, 66, 3), tube(&p, VV(0, 60, 0), VV(0, 90, 0), 66, 66, 3), tube(&p, VV(0, 90, 0), VV(0, 112, 0), 30, 30, 2);
        lit_up(0x58ff90, 270 + (fsin(age * 1200) >> 8)), tube(&p, VV(0, -60, 0), VV(0, 60, 0), 56, 56, 0);
        break;
    case T_SHARD:
        lit_up(0xff70d0, 300), fine = 4, tube(&p, VV(0, -130, 0), VV(0, 0, 0), 0, 76, 0), paint = 0xffd0f4, tube(&p, VV(0, 0, 0), VV(0, 130, 0), 76, 0, 0);
        for (int k = 0; k < 2; k++) {
            struct pose q = pose_in(&p, 0, 0, 0, age * 300, k ? 9000 : -9000, age * 700);
            lit_up(k ? 0xffe8a0 : 0xa0e8ff, 256), ring_of(&q, 170, 9, 12);
        }
        break;
    case T_SKILL: {
        fine = 10;
        plated(0x5c6880, X_PANEL, 100), tube(&p, VV(0, -330, 0), VV(0, -230, 0), 210, 170, 2), tube(&p, VV(0, 200, 0), VV(0, 260, 0), 170, 120, 3);
        lit_up(skill_paint[t->arg], 300), ball(&p, 0, 0, 0, 84);
        for (int k = 0; k < 3; k++) {
            struct pose q = pose_in(&p, 0, 0, 0, k * 11000, age * 900 + k * 21845, 0);
            lit_up(0xffffff, 256), ring_of(&q, 124, 7, 10);
        }
        break;
    }
    case T_CHECK: {
        bool on = w->check == i;
        struct pose q = pose_at(x, (t->y >> 4) - 256, z, 0, 0, 0, 256);
        fine = 8;
        plated(0x8c98b0, X_PANEL, 90), tube(&q, VV(0, 0, 0), VV(0, 40, 0), 190, 160, 2), tube(&q, VV(0, 40, 0), VV(0, 210, 0), 44, 34, 0);
        for (int k = 0; k < 3; k++) {
            int a = k * 21845 + (on ? age * 400 : 0), o = on ? 90 : 40;
            plated(0xf0f4ff, X_PLATE, 100), tube(&q, VV(o * fsin(a) >> 14, 220, o * fcos(a) >> 14), VV((o + 60) * fsin(a) >> 14, 350, (o + 60) * fcos(a) >> 14), 26, 6, 1);
        }
        lit_up(on ? 0x58e8ff : 0x506080, 300), ball(&q, 0, on ? 320 + (fsin(age * 700) >> 10) : 260, 0, 54);
        break;
    }
    case T_EXIT: {
        if (l->boss >= 0 && w->b.state != 99) break;
        struct pose q = pose_at(x, y, z, fatan(eye.x - x, eye.z - z), 0, 0, 256);
        plated(0xf0d068, X_GOLD, 140), ring_of(&q, 440, 60, 14);
        for (int k = 0; k < 3; k++) {
            struct pose r = pose_in(&q, 0, 0, 0, 0, 0, age * (k & 1 ? 700 : -500) + k * 9000);
            r.size = 256 - k * 60;
            lit_up(k == 1 ? 0xb8f8ff : 0x3890ff, 170), skin = X_HALO, blend = DRAW_ADD, sheet(&r, VV(-430, 430, k * 20), VV(430, 430, k * 20), VV(430, -430, k * 20), VV(-430, -430, k * 20), VV(0, 0, 16384), 0, 0, 1023, 1023);
            skin = X_CLOUD, own = 110, sheet(&r, VV(-290, 290, k * 20), VV(290, 290, k * 20), VV(290, -290, k * 20), VV(-290, -290, k * 20), VV(0, 0, 16384), age * 6, 0, age * 6 + 1023, 1023), blend = DRAW_SOLID;
        }
        for (int k = 0; k < 6; k++) {
            int a = k * 10923 + age * 300;
            lit_up(0xffffff, 300), ball(&q, 440 * fsin(a) >> 14, 440 * fcos(a) >> 14, 60, 26);
        }
        break;
    }
    case T_HINT: {
        struct pose q = pose_at(x, (t->y >> 4) - 256, z, fatan(eye.x - x, eye.z - z), 0, 0, 256);
        bool on = w->hint == t->arg;
        plated(0x8c98b0, X_WHITE, 90), tube(&q, VV(0, 0, 0), VV(0, 200, 0), 18, 14, 0), plated(0xffc040, X_PLATE, 60), brick(&q, 0, 280, 0, 130, 90, 20, 256, 256);
        lit_up(on ? 0x60e8ff : 0x2c5c80, 280), brick(&q, 0, 280, 20, 104, 66, 4, 256, 256);
        lit_up(0xffffff, 256);                  /* i, with its dot */
        brick(&q, 0, 262, 26, 12, 30, 3, 256, 256), brick(&q, 0, 318, 26, 12, 12, 3, 256, 256);
        break;
    }
    }
    fine = 8;
}
static void draw_dev(const struct level *l, const struct world *w, int i, int age)
{
    const struct dev *d = &l->dev[i];
    bool on = w->lit[i] != 0, soon = w->lit[i] > 0 && d->kind != D_GLYPH && w->lit[i] < 90 && age / 6 & 1;
    int32_t x = d->x >> 4, y = d->y >> 4, z = d->z >> 4;
    struct pose p = pose_at(x, y, z, 0, 0, 0, 256);
    stand(p.at);
    fine = 8;
    if (d->kind == D_PLATE) {
        plated(0x8c98b0, X_GIRDER, 80), tube(&p, VV(0, 0, 0), VV(0, 40, 0), 380, 360, 2);
        plated(on ? 0x60ff90 : 0xff6050, X_BLOCK, 80);
        if (on) own = 256;
        tube(&p, VV(0, 40, 0), VV(0, on ? 48 : 110, 0), 290, 270, 2);
    } else if (d->kind == D_NODE) {
        plated(0x8c98b0, X_PANEL, 80), tube(&p, VV(0, 0, 0), VV(0, 60, 0), 170, 130, 2), tube(&p, VV(0, 60, 0), VV(0, 230, 0), 50, 40, 0);
        for (int k = 0; k < 4; k++) tube(&p, VV(110 * fsin(k * 16384) >> 14, 220, 110 * fcos(k * 16384) >> 14), VV(130 * fsin(k * 16384) >> 14, 420, 130 * fcos(k * 16384) >> 14), 18, 8, 0);
        lit_up(on && !soon ? 0x60f0ff : 0x503868, 300), fine = 10, ball(&p, 0, 340, 0, on ? 100 + (fsin(age * 1600) >> 11) : 86);
    } else {
        plated(0x9cc0b8, X_CARVED, 50), brick(&p, 0, 260, 0, 170, 260, 100, 210, 220);
        struct pose q = pose_at(x, y + 300, z, fatan(eye.x - x, eye.z - z), 0, 0, 256);
        lit_up(on ? 0x60f0ff : 0xf0b060, on ? 320 : 200), skin = X_GLYPH;
        int g = d->arg & 3;
        for (int f = 0; f < 2; f++) {           /* on both its faces */
            int32_t s = f ? -122 : 122;
            sheet(&p, VV(-s, 440, s * 9 / 10), VV(s, 440, s * 9 / 10), VV(s, 180, s * 9 / 10), VV(-s, 180, s * 9 / 10), VV(0, 0, 16384), (g & 1) * 512, (g >> 1) * 512, (g & 1) * 512 + 511, (g >> 1) * 512 + 511);
        }
        (void)q;
    }
}

/* ---- scenery ---- */
enum { G_TREE = 1, G_FERN, G_FLOWERS, G_REEDS, G_PILLAR, G_BROKEN, G_FALLS, G_LAMP, G_GEAR, G_PIPE, G_STACK, G_CRANE, G_DRUM, G_CORAL, G_KELP, G_STATUE, G_LANTERN, G_CLUSTER, G_PYLON, G_MAST, G_SHARDS, G_GLOW, G_ROBOT, G_ARCH, G_VENT, G_MILL, G_BANNER, G_FISH, G_BIRDS, G_BEAM };
static void cogwheel(const struct pose *p, int32_t r, int32_t thick, uint32_t c)
{
    fine = 12;
    plated(c, X_COG, 90), tube(p, VV(0, 0, -thick), VV(0, 0, thick), r, r, 3);
    plated(c, X_GOLD, 90);
    int n = 12;
    for (int k = 0; k < n; k++) {
        struct pose q = pose_in(p, 0, 0, 0, 0, 0, k * 65536 / n);
        brick(&q, 0, r + r / 12, 0, r / 9, r / 9, thick, 190, 256);
    }
    fine = 8;
}
static void draw_prop(const struct level *l, const struct prop *g, int i, int age, bool clear)
{
    int32_t x = g->x >> 4, y = g->y >> 4, z = g->z >> 4;
    int a = g->arg * 1021, near = to_eye(x, y, z).z;
    if ((g->kind == G_FALLS || g->kind == G_BEAM) != clear)
        return;
    bool small = g->kind == G_FERN || g->kind == G_FLOWERS || g->kind == G_REEDS || g->kind == G_CORAL || g->kind == G_KELP || g->kind == G_VENT || g->kind == G_PIPE || g->kind == G_SHARDS;
    if (small && near < U(3) && near > -U(3) && ABS(x - eye.x) + ABS(z - eye.z) < U(3))
        return;                                 /* not in his face */
    if (near > (small ? U(48) : fog.to) || !seen(VV(x, y + (small ? 200 : 800), z), small ? 500 : g->kind == G_FALLS || g->kind == G_STACK || g->kind == G_CRANE || g->kind == G_MAST ? U(14) : g->kind == G_GEAR ? U(6) : U(7)))
        return;
    struct pose p = pose_at(x, y, z, a, 0, 0, 220 + g->arg % 5 * 18);
    stand(VV(x, y + 200, z));
    fine = near > U(34) ? 5 : 8;
    int sway = fsin(age * 260 + x + z) >> 10;
    switch (g->kind) {
    case G_TREE: {
        plated(0xffffff, X_BARK, 0);
        tube(&p, VV(0, -20, 0), VV(20, 520, 0), 110, 74, 0), tube(&p, VV(20, 520, 0), VV(-10 + sway, 1040, 20), 74, 50, 0);
        for (int k = 0; k < 4; k++) tube(&p, VV(0, 90, 0), VV(210 * fsin(k * 16384 + 5000) >> 14, -20, 210 * fcos(k * 16384 + 5000) >> 14), 66, 18, 0);
        int tex = l->zone == 0 && g->arg % 4 == 0 ? X_BLOSSOM : X_LEAVES;
        uint32_t c = tex == X_BLOSSOM ? 0xffffff : g->arg % 4 == 1 ? 0xfff0b0 : 0xffffff;
        static const int16_t at[7][4] = { { 0, 1180, 0, 560 }, { 330, 1000, 80, 420 }, { -330, 1040, -60, 430 }, { 60, 1000, 350, 420 }, { -80, 980, -350, 410 }, { 150, 1420, 60, 380 }, { -170, 1370, -40, 390 } };
        int n = near > U(40) ? 3 : 7;
        for (int k = 0; k < n; k++) {
            V q = placed(&p, at[k][0] + sway * 2, at[k][1], at[k][2]);
            int lit[3];
            light_of(at[k][0] * 16, 9000 + (at[k][1] - 1100) * 10, at[k][2] * 16, lit);
            uint32_t s = (uint32_t)MIN(255, lit[0] / 2 * (int)(c >> 16 & 255) / 255) << 16 | (uint32_t)MIN(255, lit[1] / 2) << 8 | (uint32_t)MIN(255, lit[2] / 2 * (int)(c & 255) / 255);
            int32_t r = at[k][3] * p.size * (n == 3 ? 5 : 4) / 4 / 256;
            sprite(q.x, q.y, q.z, r, r, (fsin(age * 200 + k * 9000) >> 6) + (k & 1 ? 8000 : 0), tex, 0, 0, 64, 64, s, DRAW_SOLID);
        }
        break;
    }
    case G_FERN: plated(0xffffff, X_FERN, 0), bush(&p, 200, 330, sway * 2); break;
    case G_FLOWERS: plated(0xffffff, X_FLOWERS, 0), bush(&p, 170, 280, sway * 2); break;
    case G_REEDS: plated(0xffffff, X_REEDS, 0), bush(&p, 170, 470, sway * 3); break;
    case G_CORAL: plated(g->arg % 3 == 0 ? 0xffb0ff : g->arg % 3 == 1 ? 0xffffff : 0xfff080, X_CORAL, 0), bush(&p, 250, 440, sway); break;
    case G_KELP: plated(0xffffff, X_KELP, 0), bush(&p, 170, 900, sway * 8); break;
    case G_PILLAR: case G_BROKEN: {
        bool br = g->kind == G_BROKEN || (g->arg & 3) == 3;
        int32_t h = br ? 700 + g->arg % 7 * 60 : 1500;
        int side = l->zone == 2 ? X_FRIEZE : l->zone == 3 ? X_CORESIDE : X_WALL, top = l->zone == 2 ? X_MARBLE : l->zone == 3 ? X_CIRCUIT : X_FLAGS;
        p.size = 256;
        plated(0xffffff, top, 0), brick(&p, 0, 40, 0, 240, 60, 240, 230, 230);
        plated(0xffffff, side, 0), tube(&p, VV(0, 80, 0), VV(0, h, 0), 176, 156, br ? 2 : 0);
        if (!br) plated(0xffffff, top, 0), brick(&p, 0, h + 40, 0, 200, 50, 200, 280, 280);
        else plated(0xffffff, side, 0), brick(&p, 300, 60, 160, 110, 60, 90, 220, 200);
        break;
    }
    case G_FALLS: {                             /* over the edge, and into the clouds */
        int32_t hw = 420, tall = U(24);
        struct pose q = pose_at(x, y, z, 0, 0, 0, 256);
        const struct box *on = 0;               /* which edge */
        for (int k = 0; k < l->nbox && !on; k++)
            if (over(&l->box[k], g->x - l->box[k].x, g->z - l->box[k].z, P / 2) && ABS(l->box[k].top - g->y) < P) on = &l->box[k];
        int face = 0;
        if (on) {
            int32_t dx = g->x - on->x, dz = g->z - on->z;
            face = on->hx - ABS(dx) < on->hz - ABS(dz) ? dx > 0 ? 16384 : 49152 : dz > 0 ? 0 : 32768;
            int32_t ex = face == 16384 ? (on->x + on->hx) >> 4 : face == 49152 ? (on->x - on->hx) >> 4 : x, ez = face == 0 ? (on->z + on->hz) >> 4 : face == 32768 ? (on->z - on->hz) >> 4 : z;
            q = pose_at(ex, y, ez, face, 0, 0, 256);
        }
        int run = age * 26 & 1023;
        paint = 0xffffff, skin = X_FALLS, own = 0, shine = 0, blend = DRAW_HALF;
        sheet(&q, VV(-hw, 16, -700), VV(hw, 16, -700), VV(hw, 16, 40), VV(-hw, 16, 40), VV(0, 16384, 0), 0, 1024 - run, 1600, 2048 - run);
        static const int16_t out[6] = { 40, 130, 190, 220, 236, 244 };
        for (int k = 0; k < 5; k++) {
            int32_t y0 = 16 - tall * k * k / 25, y1 = 16 - tall * (k + 1) * (k + 1) / 25;
            sheet(&q, VV(-hw, y0, out[k]), VV(hw, y0, out[k]), VV(hw, y1, out[k + 1]), VV(-hw, y1, out[k + 1]), VV(0, 9000, 12000), 0, -y0 / 2 + 2048 - run, 1600, -y1 / 2 + 2048 - run);
        }
        blend = DRAW_SOLID;
        for (int k = 0; k < 3; k++) {
            V at = placed(&q, (k - 1) * 300, 10 + (fsin(age * 1500 + k * 20000) >> 9), 80);
            sprite(at.x, at.y, at.z, 170, 120, 0, X_GLOW, 0, 0, 64, 64, 0x283034, DRAW_ADD);
        }
        break;
    }
    case G_LAMP:
        p.size = 256;
        plated(0x5c6478, X_WHITE, 80), tube(&p, VV(0, 0, 0), VV(0, 60, 0), 100, 60, 0), tube(&p, VV(0, 60, 0), VV(0, 920, 0), 34, 26, 0), tube(&p, VV(0, 900, 0), VV(130, 980, 0), 24, 20, 0), tube(&p, VV(130, 1010, 0), VV(130, 950, 0), 30, 96, 0);
        lit_up(0xfff0b0, 300), ball(&p, 130, 940, 0, 62);
        break;
    case G_GEAR: {
        struct pose q = pose_at(x, y, z, l->zone == 0 ? 16384 : a & 0xc000, 0, 0, 256), r = pose_in(&q, 0, 0, 0, 0, 0, age * (i & 1 ? 110 : -110));
        cogwheel(&r, (g->arg ? MIN(g->arg, 44) : 24) * 26, 70, l->zone == 0 ? 0xc89860 : i & 1 ? 0xffffff : 0xb0b8d0);
        break;
    }
    case G_PIPE:
        plated(i & 1 ? 0xd08050 : 0x88a0a8, X_RUST, 60), tube(&p, VV(-200, 0, 0), VV(-200, 260, 0), 56, 56, 0), ball(&p, -200, 260, 0, 60), tube(&p, VV(-200, 260, 0), VV(200, 260, 0), 56, 56, 0), ball(&p, 200, 260, 0, 60), tube(&p, VV(200, 260, 0), VV(200, 0, 0), 56, 56, 0);
        plated(0xf04838, X_WHITE, 60), tube(&p, VV(0, 330, 0), VV(0, 350, 0), 90, 90, 3), plated(0x5c6478, X_WHITE, 60), tube(&p, VV(0, 260, 0), VV(0, 340, 0), 20, 20, 0);
        break;
    case G_VENT:
        plated(0xa0a8b8, X_GRATE, 40), brick(&p, 0, 60, 0, 170, 60, 170, 210, 210);
        if (near < U(24)) for (int k = 0; k < 2; k++) {
            int t = (age + i * 23 + k * 45) % 90;
            sprite(x, y + 130 + t * 7, z, 70 + t * 2, 70 + t * 2, i * 5000 + t * 100, X_PUFF, 0, 0, 64, 64, dimmed(0x909098, 256 - t * 2), DRAW_HALF);
        }
        break;
    case G_STACK: {
        p.size = 256;
        int32_t h = 2300;
        plated(0xc08070, X_WALL, 0), tube(&p, VV(0, 0, 0), VV(0, h, 0), 390, 250, 0);
        plated(0xf4c020, X_PRESS, 0), tube(&p, VV(0, h - 300, 0), VV(0, h - 60, 0), 278, 268, 0), plated(0x40404c, X_WHITE, 0), tube(&p, VV(0, h, 0), VV(0, h - 2, 0), 280, 200, 2);
        for (int k = 0; k < 4; k++) {
            int t = (age + i * 31 + k * 60) % 240;
            sprite(x + t * 3, y + h + 100 + t * 9, z, 220 + t * 4, 200 + t * 4, k * 9000 + t * 40, X_PUFF, 0, 0, 64, 64, dimmed(mixed(0x584048, air->fog, t), 200), DRAW_HALF);
        }
        break;
    }
    case G_CRANE: {
        p.size = 256;
        plated(0xf4b830, X_GIRDER, 40), brick(&p, 0, 1400, 0, 160, 1400, 160, 200, 200);
        struct pose q = pose_in(&p, 0, 2800, 0, fsin(age * 60 + i * 5000) / 2, 0, 0);
        brick(&q, 0, 80, 700, 120, 80, 1500, 256, 256), plated(0x5c6478, X_WALL, 0), brick(&q, 0, 40, -700, 200, 200, 200, 256, 256);
        plated(0x303440, X_WHITE, 0), tube(&q, VV(0, 40, 1800), VV(0, -900, 1800), 14, 14, 0), plated(0xffffff, X_CRATE, 0), brick(&q, 0, -1100, 1800, 200, 200, 200, 256, 256);
        break;
    }
    case G_DRUM:
        p.size = 256;
        plated(i & 1 ? 0x4c98d8 : 0xe85c3c, X_RUST, 90), tube(&p, VV(0, 0, 0), VV(0, 500, 0), 210, 210, 2), plated(0xf0ece0, X_WHITE, 60), tube(&p, VV(0, 170, 0), VV(0, 200, 0), 222, 222, 0), tube(&p, VV(0, 330, 0), VV(0, 360, 0), 222, 222, 0);
        break;
    case G_STATUE: {                            /* an Architect: long, kind, and mostly still here */
        p.size = 256;
        int st = l->zone == 2 ? X_MARBLE : X_FLAGS;
        p = pose_at(x, y, z, a & 0xc000, 0, 0, 256);
        plated(0xffffff, X_BLOCK, 0), brick(&p, 0, 110, 0, 330, 110, 330, 230, 230);
        plated(0xffffff, st, 30), tube(&p, VV(0, 220, 0), VV(0, 760, 0), 230, 120, 0), egg(&p, 0, 800, 0, 170, 120, 110), tube(&p, VV(0, 900, 0), VV(0, 960, 0), 46, 46, 0), egg(&p, 0, 1070, 0, 96, 140, 100);
        for (int s = -1; s <= 1; s += 2) tube(&p, VV(s * 160, 830, 0), VV(s * 170, 620, 110), 46, 38, 0), tube(&p, VV(s * 170, 620, 110), VV(s * 60, 600, 240), 38, 34, 0);
        lit_up(0x70e0ff, 230 + (fsin(age * 400) >> 9)), ball(&p, 0, 640, 280, 74);
        break;
    }
    case G_LANTERN:
        plated(0xf0d068, X_WHITE, 120), tube(&p, VV(0, 0, 0), VV(0, 500, 0), 26, 22, 0), tube(&p, VV(0, 500, 0), VV(0, 530, 0), 110, 120, 3), tube(&p, VV(0, 730, 0), VV(0, 800, 0), 120, 20, 1);
        lit_up(0xfff0a0, 300), tube(&p, VV(0, 530, 0), VV(0, 730, 0), 84, 84, 0);
        break;
    case G_CLUSTER: case G_SHARDS:
        for (int k = 0; k < (g->kind == G_SHARDS ? 4 : 7); k++) {
            uint32_t h = hash2(i, k, 9);
            int b = (int)(h % 65536), o = 60 + (int)(h >> 16) % 170, t = (g->kind == G_SHARDS ? 200 : 700) + (int)(h >> 8) % 300;
            struct pose q = pose_in(&p, o * fsin(b) >> 14, 0, o * fcos(b) >> 14, b, -2600, 0);
            fine = 4, plated(k % 3 == 0 ? 0xf080ff : 0x70a8ff, X_WHITE, 240), here[0] += 20, here[2] += 40;
            tube(&q, VV(0, 0, 0), VV(0, t * 3 / 4, 0), 56, 60, 0), tube(&q, VV(0, t * 3 / 4, 0), VV(0, t, 0), 60, 0, 0);
        }
        break;
    case G_PYLON: case G_MAST: {
        p.size = 256;
        int32_t h = g->kind == G_MAST ? 3000 : 1300;
        if (l->zone == 1) plated(0xb0b8c8, X_GIRDER, 40); else plated(0xffffff, X_CORESIDE, 60);
        brick(&p, 0, h / 2, 0, 190, h / 2, 190, 90, 90);
        for (int k = 1; k < 4; k++) lit_up(k & 1 ? 0x50e0ff : 0xf060ff, 200 + (fsin(age * 700 - k * 16000) >> 7)), brick(&p, 0, h * k / 4, 0, 196 - k * 26, 16, 196 - k * 26, 256, 256);
        lit_up(age / 40 & 1 ? 0xff5050 : 0x802020, 300), ball(&p, 0, h + 50, 0, 60);
        break;
    }
    case G_ROBOT: {                             /* one that didn't wake */
        plated(0xb0a898, X_RUST, 40), egg(&p, 0, 90, 0, 130, 110, 110);
        struct pose q = pose_in(&p, 60, 200, 60, 4000, -2600, 5200);
        plated(0xc0b8a8, X_RUST, 40), egg(&q, 0, 60, 0, 150, 130, 130), plated(0x202430, X_WHITE, 60), cap(&q, 150, 9000);
        plated(0x4c5468, X_WHITE, 40), tube(&p, VV(-120, 80, 20), VV(-240, 20, 150), 20, 16, 2), tube(&p, VV(110, 60, 60), VV(200, 20, 230), 24, 20, 2), tube(&p, VV(-40, 40, 90), VV(-60, 20, 300), 24, 20, 2);
        if (age % 300 < 8) lit_up(0xa0e8ff, 320), ball(&p, -150, 70, 60, 16);
        break;
    }
    case G_ARCH: {
        p = pose_at(x, y, z, 0, 0, 0, 256);
        int st = l->zone == 2 ? X_FRIEZE : l->zone == 3 ? X_CORESIDE : l->zone == 1 ? X_GIRDER : X_WALL;
        for (int s = -1; s <= 1; s += 2) plated(0xffffff, st, 0), brick(&p, s * 860, 620, 0, 130, 640, 130, 230, 230);
        for (int k = 0; k < 7; k++) {
            int b = -16384 + k * 32768 / 6;
            struct pose q = pose_in(&p, 860 * fsin(b) >> 14, 1240 + (520 * fcos(b) >> 14), 0, 0, 0, b);
            plated(k == 3 ? 0xffe890 : 0xffffff, k == 3 ? X_GOLD : st, 0), brick(&q, 0, 0, 0, 200, 110, 130, 256, 256);
        }
        break;
    }
    case G_BANNER:
        p = pose_at(x, y, z, 0, 0, 0, 256), plated(0xffffff, X_BANNER, 0);
        sheet(&p, VV(-240, 0, 0), VV(240, 0, 0), VV(240 + sway * 3, -900, 40), VV(-240 + sway * 3, -900, 40), VV(0, 6000, -14000), 0, 0, 1023, 1023);
        break;
    }
    fine = 8;
}

#include "apps/vector/ride.h"
/* ---- the eye ---- */
/* The way from here: to a place so far along the path, which slides round a
 * corner as he comes to it. (To the middle of the next piece, as it was, it
 * swung about whenever the piece changed.) */
enum { SEE = 10 * P };
static int way_yaw(const struct level *l, const struct world *w)
{
    int n = MIN(w->at + 1, l->npath - 1);
    int32_t x = w->x, z = w->z, left = SEE;
    for (; n < l->npath; n++) {
        const struct box *b = &l->box[l->path[n]];
        int32_t dx = b->x - x, dz = b->z - z, d = fsqrt((int64_t)dx * dx + (int64_t)dz * dz);
        if (d >= left) { x += (int32_t)((int64_t)dx * left / d), z += (int32_t)((int64_t)dz * left / d); break; }
        x = b->x, z = b->z, left -= d;
    }
    return near_to(x - w->x, 0, z - w->z, 3 * P) ? cam.yaw : fatan(x - w->x, z - w->z);
}
static void cam_ride(const struct level *l, const struct world *w, int turn, bool first);
static void cam_start(const struct level *l, const struct world *w)
{
    cam.ax = cam.az = cam.rate = cam.rise = cam.tip = cam.pull = cam.free = cam.nod = 0, cam.in = 256 << 4, cam.base = w->y >> 4;
    cam.set = true, cam.hand = cam.shake = 0, cam.dist = 1500, cam.pitch = -3200, cam.flat = 500;
    cam.tx = w->x >> 4, cam.ty = w->y >> 4, cam.tz = w->z >> 4, cam.yaw = w->cyaw;
    cam.yaw = way_yaw(l, w);
    cam.x = cam.tx - (int32_t)((int64_t)cam.dist * fsin(cam.yaw) >> 14), cam.z = cam.tz - (int32_t)((int64_t)cam.dist * fcos(cam.yaw) >> 14), cam.y = cam.ty + 900;
    if (l->ride) cam_ride(l, w, 0, true);
}
static bool blocked(const struct level *l, const struct world *w, int32_t x, int32_t y, int32_t z)
{
    x *= 16, y *= 16, z *= 16;
    for (int i = 0; i < l->nbox; i++) {
        const struct box *b = &l->box[i];
        if (b->flags & (F_SHOW | F_BREAK) || !b->style || b->style == 16 || far_off(b, x, z) || gone(l, w, i)) continue;
        struct at m = b->period || b->flags & F_GATE ? box_at(w, b, w->time) : (struct at){ 0, 0, 0 };
        if (over(b, x - b->x - m.x, z - b->z - m.z, P * 5 / 8) && y < b->top + m.y + P + MAX(b->rise, 0) && y > b->bot + m.y - P) return true;
    }
    return false;
}
/* Beside the cart and a little behind it, so that what is missing in front is to be seen. */
enum { RIDE_OFF = 8600 };
static void cam_ride(const struct level *l, const struct world *w, int turn, bool first)
{
    int to = (track_yaw(l, w->s + 5 * P) - RIDE_OFF) & 65535, d = turn_to(cam.yaw, to);
    if (first) cam.yaw = to, cam.hand = 0;
    if (turn) cam.hand = MAX(-7000, MIN(7000, cam.hand + turn));
    else cam.hand -= cam.hand / 16;
    cam.yaw = (cam.yaw + d / 26) & 65535;
    if (w->done) cam.yaw = (cam.yaw + 130) & 65535;
    int at = track_yaw(l, w->s + 3 * P), yaw = (cam.yaw + cam.hand) & 65535;
    int32_t ahead = w->done ? 0 : 420 + w->v / 5, high = w->y >> 4, tx = (w->x >> 4) + (int32_t)((int64_t)ahead * fsin(at) >> 14), tz = (w->z >> 4) + (int32_t)((int64_t)ahead * fcos(at) >> 14);
    if (w->down && !w->cells) high = cam.ty;
    int32_t dy = high - cam.ty, slack = w->ground ? 0 : 200;
    if (first) cam.tx = tx, cam.tz = tz, cam.ty = high;
    cam.tx += (tx - cam.tx) / 4, cam.tz += (tz - cam.tz) / 4;
    int32_t up = dy > slack ? (dy - slack) / 5 + MAX(0, dy - 500) / 5 : dy < 0 ? dy / (w->ground ? 5 : 11) + (dy < -260 ? (dy + 260) / 3 : 0) : 0;       /* over a drop it goes down with him */
    if (first) up = cam.rise = cam.nod = 0;
    cam.rise += MAX(-40, MIN(40, (up - cam.rise) / 2)), cam.ty += cam.rise;
    int32_t want = w->done ? 1700 : 2700 + MAX(0, w->v - CART) / 2, tall = w->done ? 700 : 1080;
    cam.dist = first ? want : cam.dist + (want - cam.dist) / 24;
    int32_t x = cam.tx - (int32_t)((int64_t)cam.dist * fsin(yaw) >> 14), z = cam.tz - (int32_t)((int64_t)cam.dist * fcos(yaw) >> 14), y = cam.ty + tall;
    cam.x = first ? x : cam.x + (x - cam.x) / 2, cam.y = first ? y : cam.y + (y - cam.y) / 4, cam.z = first ? z : cam.z + (z - cam.z) / 2;
    int32_t gx = cam.tx - cam.x, gz = cam.tz - cam.z;
    int pitch = turn_to(0, fatan(cam.ty + (w->done ? 360 : 340) - cam.y, MAX(1, fsqrt((int64_t)gx * gx + (int64_t)gz * gz))));
    if (first) cam.pitch = pitch;
    cam.nod += MAX(-60, MIN(60, ((pitch - cam.pitch) / 4 - cam.nod) / 2)), cam.pitch += cam.nod;
    if (cam.shake) cam.shake--;
}
/*
 * Behind him and well above, so that he can be seen to land. The place it looks
 * at goes ahead of him when he runs, but only so far; it goes up with a jump
 * only when the jump is a big one; and it turns as a head does, starting gently
 * and stopping gently.
 */
enum { LEAD = 430, KEEP_UP = 200, KEEP_DOWN = 0, TURN = 300, PULL = 20 };
static void cam_step(const struct level *l, const struct world *w, int turn, bool easy)          /* turn: -256 to 256 */
{
    if (!cam.set) cam_start(l, w);
    if (l->ride) { cam_ride(l, w, turn, false); return; }
    int32_t vx = w->x >> 4, vy = w->y >> 4, vz = w->z >> 4;
    bool lost = w->down && !w->cells, boss = l->boss >= 0 && w->boss_on, awake = l->boss >= 0 && w->b.state && w->b.state < 99, deep = w->wet;
    if (lost) vy = cam.ty;
    int quick = fsqrt((int64_t)w->vx * w->vx + (int64_t)w->vz * w->vz);          /* it looks where he is going, and stands back when he hurries */
    int32_t lx = (w->vx >> 4) * 8, lz = (w->vz >> 4) * 8, lead = fsqrt((int64_t)lx * lx + (int64_t)lz * lz);
    if (lead > LEAD) lx = (int32_t)((int64_t)lx * LEAD / lead), lz = (int32_t)((int64_t)lz * LEAD / lead);
    cam.ax += (lx - cam.ax) / 22, cam.az += (lz - cam.az) / 22;
    if (l->boss < 0) vx += cam.ax, vz += cam.az;
    int32_t ox = vx - cam.tx, oz = vz - cam.tz, off = fsqrt((int64_t)ox * ox + (int64_t)oz * oz), near = off / 5 + MAX(0, off - 600) / 2;       /* the further, the faster; no step in it */
    if (off) cam.tx += (int32_t)((int64_t)ox * near / off), cam.tz += (int32_t)((int64_t)oz * near / off);
    /* up and down: after the ground he left, not after every hop; with a speed of its own that never jumps */
    int32_t was = cam.base, room = 100 + (KEEP_UP * cam.in >> 12);
    if (w->ground || deep) cam.base = vy;
    else cam.base = MAX(vy - room, MIN(vy + KEEP_DOWN, cam.base));
    int32_t far = ABS(cam.base - cam.ty), pull_y = PULL + far * far / 8000;            /* gently; but he is not left behind */
    cam.rise += MAX(-pull_y, MIN(pull_y, ((cam.base - cam.ty) / 6 + MAX(-200, MIN(200, cam.base - was)) * 5 / 8 - cam.rise) / 3));
    if (ABS(cam.base - cam.ty) < 6 && ABS(cam.rise) < 6) cam.rise = cam.base - cam.ty;
    cam.ty += cam.rise;
    /* round */
    int want_rate = 0, force = 16;
    if (turn) want_rate = turn * 3, cam.hand = 110, force = 44;
    else if (cam.hand) cam.hand--, force = 60;
    else if (!easy) {
        int to = way_yaw(l, w), slow = 40, will = 256;
        if (awake) {
            V f = beyond(l, 40);
            slow = 24, to = l->foe[l->boss].kind == C_FOREMAN ? fatan(l->foe[l->boss].x + f.x * 16 - w->x, l->foe[l->boss].z + f.z * 16 - w->z) : fatan(w->b.x - w->x, w->b.z - w->z);
        } else if (quick > 0)                   /* it comes round when he goes that way, and leaves him alone when he does not */
            will = MAX(0, 128 + (int)(((int64_t)w->vx * fsin(to) + (int64_t)w->vz * fcos(to)) / quick * 128 >> 14)) * MIN(quick, 800) / 800;
        else will = 0;
        want_rate = MAX(-TURN, MIN(TURN, turn_to(cam.yaw, to) / slow)) * will / 256;
    }
    if (w->done) want_rate = 160;
    cam.rate += MAX(-force, MIN(force, want_rate - cam.rate));
    cam.yaw = (cam.yaw + cam.rate) & 65535;
    /* how far off, and how high; over what is lower than here, higher */
    int32_t want = boss ? 2600 : deep ? 1950 : 2150, high = boss ? 900 : deep ? 640 : 860, aim = boss ? 560 : 330, tip = 0;
    if (!boss && !w->done && l->npath > 1) {
        const struct box *b = &l->box[l->path[MIN(w->at + 1, l->npath - 1)]];
        int32_t up = MAX(-900, MIN(900, ((b->top + b->my) >> 4) - cam.ty));
        tip = up > 0 ? up / 5 : 0, high -= up < 0 ? up / 3 : 0;
    }
    if (w->done) want = 1300, high = 420;
    if (!boss && !w->done && quick > 1000) want += MIN(420, (quick - 1000) * 2 / 3);
    cam.tip += (tip - cam.tip) / 24;
    cam.dist += (want - cam.dist) / (want > cam.dist ? 12 : 24), cam.flat += (high - cam.flat) / 24;
    int s = fsin(cam.yaw), c = fcos(cam.yaw);
    int32_t back = cam.dist + MAX(0, (int32_t)(((int64_t)cam.ax * s + (int64_t)cam.az * c) >> 14)), clear = 256;       /* looking ahead of him, not creeping up on him */
    for (int k = 9; k <= 24; k++) {             /* not through a wall: in quickly, and out again slowly */
        int32_t q = back * k / 24;
        if (blocked(l, w, cam.tx - (int32_t)((int64_t)q * s >> 14), cam.ty + 200 + cam.flat * k / 24, cam.tz - (int32_t)((int64_t)q * c >> 14))) { clear = 256 * (k - 1) / 24; break; }
    }
    clear <<= 4;
    if (clear < cam.in) cam.free = 30; else if (cam.free) cam.free--;       /* not out at every gap between two things */
    int pull = clear < cam.in ? (clear - cam.in) / 6 : cam.free ? 0 : MIN(50, (clear - cam.in) / 12 + (clear > cam.in));
    cam.pull += MAX(-60, MIN(cam.pull < 0 ? 60 : 12, pull - cam.pull)), pull = cam.in, cam.in += cam.pull;
    if (pull >= clear ? cam.in < clear : cam.in > clear) cam.in = clear, cam.pull = 0;       /* there, and no further */
    cam.in = MAX(5 * 256, cam.in);
    int32_t d = back * cam.in >> 12;
    int32_t x = cam.tx - (int32_t)((int64_t)d * s >> 14), z = cam.tz - (int32_t)((int64_t)d * c >> 14), y = cam.ty + 200 + (cam.flat * cam.in >> 12) + (back - d) / 3;
    cam.x += (x - cam.x) / 2, cam.y += (y - cam.y) / 2, cam.z += (z - cam.z) / 2;
    int32_t gx = cam.tx - cam.x, gy = cam.ty + aim + cam.tip - cam.y, gz = cam.tz - cam.z;
    int pitch = turn_to(0, fatan(gy, MAX(1, fsqrt((int64_t)gx * gx + (int64_t)gz * gz))));
    cam.nod += MAX(-70, MIN(70, ((MAX(-9000, pitch) - cam.pitch) / 4 - cam.nod) / 2)), cam.pitch += cam.nod;
    if (cam.shake) cam.shake--;
}

/* ---- the whole picture ---- */
static void draw_sky(int zone, int yaw, int pitch, bool deep)
{
    const uint16_t *s = skies + (size_t)zone * SKW * SKH;
    const uint8_t *m = moods[mood];
    int32_t du = 65536 * 2 / 3, u0 = (int32_t)((int64_t)(yaw & 65535) * 3 * SKW) - SW / 2 * du;      /* three times round */
    for (int y = 0; y < SH; y++) {
        int32_t v = (int32_t)(92 * 65536 + (y - SH / 2 - (int)((int64_t)fsin(pitch) * FOCUS / MAX(1, fcos(pitch)))) * (int64_t)du);
        uint32_t *to = scr[y];
        if (deep) {
            uint32_t c = mixed((uint32_t)fog.r << 16 | (uint32_t)fog.g << 8 | (uint32_t)fog.b, 0x80f0e8, MAX(0, 90 - y / 2));
            for (int x = 0; x < SW; x++) to[x] = c;
            continue;
        }
        int32_t u = u0;
        for (int x = 0; x < SW; x++, u += du) {
            int32_t e = bayer[y & 3][x & 3] * 8192, a = (u + e) >> 16, b = (v + bayer[x & 3][y & 3] * 8192) >> 16;           /* a dither for a blur */
            b = b < 0 ? 0 : b >= SKH ? SKH - 1 : b;
            uint32_t t = s[b * SKW + ((a % SKW + SKW) % SKW)];
            to[x] = MIN((t >> 10 & 31) * m[3] / 8, 255u) << 16 | MIN((t >> 5 & 31) * m[4] / 8, 255u) << 8 | MIN((t & 31) * m[5] / 8, 255u);
        }
    }
}
static void draw_below(const struct level *l)   /* what is under everything */
{
    if (l->zone == 2) return;
    int32_t y = (l->floor >> 4) + U(3), step = U(24), ox = eye.x / step * step, oz = eye.z / step * step;
    int g[3] = { sunlight[0] / 2 + ambient[0], sunlight[1] / 2 + ambient[1], sunlight[2] / 2 + ambient[2] };
    if (l->zone == 1) g[0] = 190, g[1] = 160, g[2] = 160;
    int32_t to = fog.to, from = fog.from;
    fog.to = fog.to * 5 / 4, fog.from = fog.from * 5 / 4;
    int run = (int)now * 3;
    for (int k = 0; k < 2; k++)
        for (int j = -6; j <= 6; j++)
            for (int i = -6; i <= 6; i++) {
                int32_t x = ox + i * step, z = oz + j * step, h = y - k * 0 + (k ? U(5) : 0), sc = k ? 5 : 7;
                if (!seen(VV(x, h, z), step)) continue;
                int w[3] = { k ? g[0] * 3 / 4 : g[0], k ? g[1] * 3 / 4 : g[1], k ? g[2] * 3 / 4 : g[2] };
                struct vtx v[4];
                for (int c = 0; c < 4; c++) {
                    int32_t px = x + (c == 1 || c == 2 ? step : 0), pz = z + (c >= 2 ? step : 0);
                    v[c] = eyed(VV(px, h, pz), (px - ox) / sc + (ox / sc & 1023) + run * (k ? 2 : 1), (pz - oz) / sc + (oz / sc & 1023) + run / 2, w);
                }
                quad(&v[0], &v[1], &v[2], &v[3], air->below, k ? DRAW_HALF : DRAW_SOLID);
            }
    fog.to = to, fog.from = from;
}
static void shade_under(const struct level *l, const struct world *w, int32_t x, int32_t y, int32_t z, int32_t r)
{
    int32_t h;
    int b = under(l, w, x, y + P / 4, z, &h);
    if (b < 0 || y - h > 24 * P) return;
    r = r * (int32_t)(256 - MIN(160, (y - h) / 400)) / 256;
    const struct box *q = &l->box[b];
    struct at m = box_at(w, q, w->time);
    struct vtx v[4];
    int c[3] = { 256, 256, 256 };
    for (int k = 0; k < 4; k++) {
        int32_t px = (x >> 4) + (k == 1 || k == 2 ? r : -r), pz = (z >> 4) + (k < 2 ? r : -r);
        px = MAX((q->x + m.x - q->hx) >> 4, MIN((q->x + m.x + q->hx) >> 4, px)), pz = MAX((q->z + m.z - q->hz) >> 4, MIN((q->z + m.z + q->hz) >> 4, pz));       /* not over the edge */
        int32_t s = (surface(q, px * 16 - q->x - m.x, pz * 16 - q->z - m.z) + m.y) >> 4;
        v[k] = eyed(VV(px, s + 14, pz), 512 + (px - (x >> 4)) * 500 / r, 512 - (pz - (z >> 4)) * 500 / r, c);
    }
    foggy = false, quad(&v[0], &v[1], &v[2], &v[3], X_SHADE, DRAW_DARK), foggy = true;
}
static void draw_water(int32_t y)
{
    int32_t step = U(12), ox = eye.x / step * step, oz = eye.z / step * step;
    for (int j = -8; j <= 8; j++)
        for (int i = -8; i <= 8; i++) {
            int32_t x = ox + i * step, z = oz + j * step;
            if (!seen(VV(x + step / 2, y, z + step / 2), step)) continue;
            struct vtx v[4];
            for (int c = 0; c < 4; c++) {
                int32_t px = x + (c == 1 || c == 2 ? step : 0), pz = z + (c >= 2 ? step : 0), h = y + (fsin((int)(now * 300 + (uint32_t)px * 7)) + fsin((int)(now * 210 + (uint32_t)pz * 9))) / 700;
                int k = 200 + (fsin((int)(now * 280 + (uint32_t)(px + pz) * 11)) >> 9), g[3] = { k * mood_of(3) / 64, k * mood_of(4) / 64, k * mood_of(5) / 64 };
                v[c] = eyed(VV(px, h, pz), (px - ox) / 2 + (ox / 2 & 1023) + (int)now * 3, (pz - oz) / 2 + (oz / 2 & 1023) + (int)now * 2, g);
            }
            quad(&v[0], &v[1], &v[2], &v[3], X_WATER, DRAW_HALF);
        }
}
static void air_of(int zone, int lv, bool deep)
{
    air = &airs[zone & 3], mood = lv >= 0 && lv <= 21 ? lv : 0;
    const uint8_t *m = moods[mood];
    for (int j = 0; j < 3; j++) ambient[j] = air->amb[j] * (32 + m[j] / 2) / 64, sunlight[j] = air->sun[j] * m[j] / 64;
    fog.r = MIN(255, (int)(air->fog >> 16 & 255) * m[3] / 64), fog.g = MIN(255, (int)(air->fog >> 8 & 255) * m[4] / 64), fog.b = MIN(255, (int)(air->fog & 255) * m[5] / 64);
    fog.from = U(air->from), fog.to = U(air->to);
    if (deep) fog.r = fog.r * 5 / 8, fog.g = fog.g * 7 / 8, fog.from = U(8), fog.to = U(60);
}
static void motes(const struct level *l, bool deep)            /* there is always something in the air */
{
    int n = l->zone == 1 ? 70 : 60;
    for (int i = 0; i < n; i++) {
        uint32_t h = hash2(i, 5, 5);
        int32_t s = U(26), x = (int32_t)(h % (uint32_t)s), y = (int32_t)((h >> 7) % (uint32_t)s), z = (int32_t)((h >> 13) % (uint32_t)s), t = (int32_t)now;
        uint32_t c = 0xffffff;
        int32_t r = 14;
        int tex = X_GLOW;
        if (deep) y += t * (6 + i % 7), x += fsin(t * 500 + i * 999) >> 8, c = 0xa0f0f0, tex = X_HALO, r = 10 + i % 4 * 6;
        else if (l->zone == 0) y -= t * (3 + i % 4), x += t * 5 + (fsin(t * 300 + i * 999) >> 7), z += t * 2, c = i % 3 ? 0xffb8d8 : 0xfff8c0, r = 16;
        else if (l->zone == 1) y += t * (5 + i % 9), x += fsin(t * 400 + i * 999) >> 7, c = i % 4 ? 0xff9030 : 0xffe080, r = 14;
        else if (l->zone == 2) y -= t * 2, x += t * 3, c = 0xd0fff0, r = 10;
        else y += t * (4 + i % 12), c = i & 1 ? 0x60e0ff : 0xf070ff, r = 12, tex = i % 3 ? X_WHITE : X_GLOW;
#define WRAP(v, e) ((e) - s / 2 + (((v) - (e)) % s + s) % s)
        int32_t sx = WRAP(x, eye.x), sy = WRAP(y, eye.y), sz = WRAP(z, eye.z);
#undef WRAP
        if (to_eye(sx, sy, sz).z > U(3)) sprite(sx, sy, sz, r, tex == X_WHITE ? r * 2 : r, 0, tex, 0, 0, 64, 64, dimmed(c, tex == X_WHITE ? 70 : 128), DRAW_ADD);
    }
}
static void wobble(void)                        /* seen through water */
{
    static uint32_t row[SW];
    for (int y = 0; y < SH; y++) {
        int o = (fsin(y * 1400 + (int)now * 900) * 5 / 2) >> 14;
        if (!o) continue;
        for (int x = 0; x < SW; x++) row[x] = scr[y][MAX(0, MIN(SW - 1, x + o))];
        __builtin_memcpy(scr[y], row, sizeof row);
    }
}
static void scene_draw(const struct level *l, const struct world *w, int lv)
{
    now = w->time;
    __atomic_store_n(&crew_open, true, __ATOMIC_RELEASE);
    int age = (int)w->time;
    eye.x = cam.x, eye.y = cam.y, eye.z = cam.z;
    eyes_on = VV(w->x >> 4, (w->y >> 4) + 240, w->z >> 4);
    if (cam.shake) eye.y += (fsin(cam.shake * 17000) * cam.shake * 3) >> 14, eye.x += (fcos(cam.shake * 23000) * cam.shake * 2) >> 14;
    sea_top = -(1 << 30);
    for (int i = 0; i < l->nvol; i++) if (l->vol[i].kind == V_WATER) sea_top = MAX(sea_top, l->vol[i].top >> 4);
    bool deep = eye.y < sea_top;
    air_of(l->zone, lv, deep);
    eye_look(cam.yaw + (l->ride ? cam.hand : 0), cam.pitch, l->glitch && age % 600 >= 360 ? fsin((age % 600 - 360) * 273) >> 4 : 0);
    draw_sky(l->zone, cam.yaw + (l->ride ? cam.hand : 0), cam.pitch, deep);
    paint_all();
    __builtin_memset(zbuf, 0, sizeof zbuf);
    veil.on = false;
    V body = to_eye(w->x >> 4, (w->y >> 4) + 250, w->z >> 4);
    if ((!him.away || veil.test) && body.z > 900 && body.z < U(24)) {
        veil.on = true, veil.x = SW / 2 + body.x * FOCUS / body.z, veil.y = SH / 2 - body.y * FOCUS / body.z, veil.r = 430 * FOCUS / body.z, veil.foot = veil.y + 235 * FOCUS / body.z;
        veil.d = (uint32_t)(((uint64_t)1 << 39) / (uint32_t)(body.z - 420));
    }
    nlamp = 0, lampk = l->zone == 0 && mood_of(0) > 50 ? 90 : l->zone == 2 ? 180 : l->zone == 1 ? 165 : 240;
    if (w->pulse > PULSE_WAIT) lamp_add(w->x >> 4, (w->y >> 4) + 300, w->z >> 4, U(12), 0x6090ff, (w->pulse - PULSE_WAIT) * 12);
    if (!him.away) lamp_add(w->x >> 4, (w->y >> 4) + 340, w->z >> 4, U(5), 0x4090c0, moods[lv > 0 && lv <= 21 ? lv : 0][0] < 50 || deep ? 230 : 70);
    for (int i = 0; i < MAX_ORB; i++) if (w->orb[i].t) lamp_add(w->orb[i].x >> 4, w->orb[i].y >> 4, w->orb[i].z >> 4, U(4), w->orb[i].kind == 1 ? 0x000000 : 0xff50a0, 200);
    for (int i = 0; i < l->nprop; i++) {
        const struct prop *g = &l->prop[i];
        if (g->kind == G_LAMP || g->kind == G_LANTERN) lamp_add(g->x >> 4, (g->y >> 4) + 700, g->z >> 4, U(9), 0xffc060, 190);
        if (g->kind == G_STATUE) lamp_add(g->x >> 4, (g->y >> 4) + 640, g->z >> 4, U(5), 0x40a0e0, 150);
        if (g->kind == G_CLUSTER) lamp_add(g->x >> 4, (g->y >> 4) + 500, g->z >> 4, U(7), 0x8060ff, 180);
    }
    for (int i = 0; i < l->nthing; i++) {
        const struct thing *t = &l->thing[i];
        if (!got(w, i) && ((t->kind == T_EXIT && (l->boss < 0 || w->b.state == 99)) || t->kind == T_SKILL || t->kind == T_SHARD || (t->kind == T_CHECK && w->check == i))) lamp_add(t->x >> 4, t->y >> 4, t->z >> 4, U(6), t->kind == T_SHARD ? 0xff60c0 : 0x50b0ff, 170);
    }
    for (int i = 0; i < l->ndev; i++) if (w->lit[i]) lamp_add(l->dev[i].x >> 4, (l->dev[i].y >> 4) + 340, l->dev[i].z >> 4, U(6), 0x40d0e0, 170);
    for (int i = 0; i < l->nbox; i++) if (l->box[i].style == 13 && l->box[i].hx < 14 * P) lamp_add(l->box[i].x >> 4, (l->box[i].top >> 4) + 200, l->box[i].z >> 4, U(9), 0xff7020, 200);

    if (l->ride) {
        for (int i = 0; i < l->nbox; i++) {
            const struct box *b = &l->box[i];
            if (b->arg && b->arg < R_HIGH && b->chan == AIR_MINE && i % 2 == 0 && b->arg != R_GAP && !dropping(w, b)) lamp_add(b->x >> 4, (b->top >> 4) + 1900, b->z >> 4, U(10), 0xffb860, 170);
            if (b->arg && i + 1 < l->nbox && b->arg != R_GAP && l->box[i + 1].arg == R_GAP) lamp_add((b->x + b->mx) >> 4, (b->top + b->rise) >> 4, (b->z + b->mz) >> 4, U(4), 0xff3020, 190);
        }
        if (!him.away) lamp_add((w->x >> 4) + (fsin(w->yaw) * 900 >> 14), (w->y >> 4) + 300, (w->z >> 4) + (fcos(w->yaw) * 900 >> 14), U(7), 0xffe0a0, 200);
        for (int i = 0; i < l->nbox; i++) if (!l->box[i].style) draw_rail(l, w, i);
    }
    draw_below(l);
    for (int i = 0; i < l->nbox; i++) draw_box(l, w, i, false);
    for (int i = 0; i < l->nprop; i++) draw_prop(l, &l->prop[i], i, age, false);
    for (int i = 0; i < l->ndev; i++) if (seen(VV(l->dev[i].x >> 4, l->dev[i].y >> 4, l->dev[i].z >> 4), 700)) draw_dev(l, w, i, age);
    for (int i = 0; i < l->nthing; i++) {
        const struct thing *t = &l->thing[i];
        int32_t z = to_eye(t->x >> 4, t->y >> 4, t->z >> 4).z;
        if (!got(w, i) && z < (t->kind == T_CRYSTAL ? U(56) : fog.to) && (t->kind != T_CRYSTAL || l->ride || z > U(3)) && seen(VV(t->x >> 4, t->y >> 4, t->z >> 4), t->kind == T_CRYSTAL ? 160 : 700)) draw_thing(l, w, i, age);
    }
    for (int i = 0; i < l->nfoe; i++) {
        const struct foe *f = &w->foe[i];
        if (i != l->boss && seen(VV(f->x >> 4, f->y >> 4, f->z >> 4), l->foe[i].kind == C_BAR ? l->foe[i].a >> 4 : 1000)) l->ride ? ride_foe(l, w, i, age) : draw_foe(&l->foe[i], f, age);
    }
    if (guest.on) draw_null(guest.x, guest.y, guest.z, guest.yaw, guest.pitch, guest.r, guest.broken, guest.shut, age);
    if (l->boss >= 0 && !guest.only) draw_boss(l, w, age);
    else if (!guest.on && !him.away && age % 2600 > 1500 && age % 2600 < 2100) {           /* it looks in, from a long way off */
        int t = age % 2600 - 1500, up = MIN(t, 600 - t), a = way_yaw(l, w) + 5200;
        int32_t d = fog.to * 3 / 4;
        draw_null(eye.x + (int32_t)((int64_t)d * fsin(a) >> 14), eye.y + U(9) - MAX(0, 100 - up) * 90, eye.z + (int32_t)((int64_t)d * fcos(a) >> 14), a + 32768, -1500, 900, 20, MAX(0, 260 - up * 2), age);
    }
    for (int i = 0; i < MAX_ORB; i++) {
        const struct orb *o = &w->orb[i];
        if (!o->t) continue;
        struct pose p = pose_at(o->x >> 4, o->y >> 4, o->z >> 4, age * 2000, age * 1500, 0, 256);
        if (o->kind == 1) stand(p.at), plated(0xf4d878, X_BARK, 0), tube(&p, VV(-130, 0, 0), VV(130, 0, 0), 110, 110, 3);
        else lit_up(o->kind == 3 ? 0x70e8ff : o->kind == 2 ? 0xd070ff : 0xff60b0, 330), ball(&p, 0, 0, 0, o->kind == 2 ? 100 : 56);
    }
    veil.not = true;
    if (!him.away && (!(w->safe % 8 > 4 && !w->down && !w->done) || w->stun)) {
        if (!(w->down && w->y < l->floor)) {
            int k = w->down && !w->cells ? MAX(0, w->down - 10) * 256 / 60 : 256;
            if (l->ride) {
                struct pose c = pose_at(w->x >> 4, w->y >> 4, w->z >> 4, w->yaw, -cart_tilt(l, w) + him.rock, him.lean / 3, k);
                stand(VV(w->x >> 4, (w->y >> 4) + 200, w->z >> 4)), draw_cart(&c, 0xffffff, him.rolled, true, 0);
                V q = placed(&c, 0, 118, -20);
                draw_vector(q.x, q.y, q.z, w->yaw + (w->done ? turn_to(w->yaw, cam.yaw + 32768) : 0), w, k);
            } else if (k > 8) draw_vector(w->x >> 4, w->y >> 4, w->z >> 4, w->yaw + (w->done ? turn_to(w->yaw, cam.yaw + 32768) : 0), w, k);
        }
    }
    veil.not = false;
    /* and what can be seen through */
    if (!him.away) shade_under(l, w, w->x, w->y, w->z, 210);
    for (int i = 0; i < l->nfoe; i++)
        if (i != l->boss && l->foe[i].kind < C_BAR && !w->foe[i].state && near_to(w->foe[i].x - (eye.x * 16), 0, w->foe[i].z - (eye.z * 16), 40 * P)) shade_under(l, w, w->foe[i].x, w->foe[i].y, w->foe[i].z, 260);
    if (l->boss >= 0 && !guest.only && !lurking && w->b.state < 98) shade_under(l, w, w->b.x, w->b.y, w->b.z, 620);
    for (int i = 0; i < l->nthing; i++)
        if (l->thing[i].kind == T_CRYSTAL && !got(w, i) && near_to(l->thing[i].x - (eye.x * 16), 0, l->thing[i].z - (eye.z * 16), 18 * P)) shade_under(l, w, l->thing[i].x, l->thing[i].y, l->thing[i].z, 80);
    for (int i = 0; i < l->nbox; i++) draw_box(l, w, i, true);
    for (int i = 0; i < l->nprop; i++) draw_prop(l, &l->prop[i], i, age, true);
    if (sea_top > -(1 << 30)) draw_water(sea_top);
    for (int i = 0; i < l->nvol; i++) {         /* the air, where it is different */
        const struct vol *v = &l->vol[i];
        if (v->kind == V_WATER || !seen(VV(v->x >> 4, (v->top + v->bot) >> 5, v->z >> 4), (v->hx + v->hz + v->top - v->bot) >> 4)) continue;
        int32_t high = (v->top - v->bot) >> 4;
        for (int k = 0; k < 34; k++) {
            uint32_t h = hash2(i, k, 8);
            int32_t x = (v->x + (int32_t)((int64_t)v->hx * ((int)(h % 200) - 100) / 100)) >> 4, z = (v->z + (int32_t)((int64_t)v->hz * ((int)(h >> 8) % 200 - 100) / 100)) >> 4, y = (v->bot >> 4) + (int32_t)((h >> 3) % (uint32_t)high);
            if (v->kind == V_WIND) y = (v->bot >> 4) + (int32_t)(((h >> 3) + (uint32_t)age * 34) % (uint32_t)high), sprite(x, y, z, 7, 190, 0, X_GLOW, 0, 0, 64, 64, 0x607078, DRAW_ADD);
            else if (v->kind == V_LIGHT) y = (v->bot >> 4) + (int32_t)(((h >> 3) + (uint32_t)age * 5) % (uint32_t)high), sprite(x, y, z, 34, 34, age * 200, X_STAR, 0, 0, 64, 64, 0x7050a0, DRAW_ADD);
            else {
                int32_t sx = v->hx >> 3, sz = v->hz >> 3;
                x = (int32_t)(((h >> 5) + (uint32_t)(age * (v->mx / 960))) % (uint32_t)sx + (uint32_t)((v->x - v->hx) >> 4)), z = (int32_t)(((h >> 9) + (uint32_t)(age * (v->mz / 960))) % (uint32_t)sz + (uint32_t)((v->z - v->hz) >> 4));
                sprite(x, y, z, 24, 24, 0, X_HALO, 0, 0, 64, 64, 0x406868, DRAW_ADD);
            }
        }
    }
    for (int i = 0; i < l->nthing; i++) {
        const struct thing *t = &l->thing[i];
        int32_t x = t->x >> 4, y = t->y >> 4, z = t->z >> 4;
        if (got(w, i) || !near_to(t->x - (eye.x * 16), 0, t->z - (eye.z * 16), 90 * P)) continue;
        if (t->kind == T_CRYSTAL && (age + i * 13) % 90 < 16 && near_to(t->x - w->x, 0, t->z - w->z, 24 * P)) sprite(x + 20, y + 50, z, 90, 90, age * 300, X_STAR, 0, 0, 64, 64, 0x708080, DRAW_ADD);
        if (t->kind == T_SHARD) halo(x, y, z, 330, 0xff60d0, 120);
        if (t->kind == T_CELL) halo(x, y, z, 230, 0x40ff90, 90);
        if (t->kind == T_SKILL) halo(x, y, z, 420, skill_paint[t->arg], 130);
        if (t->kind == T_CHECK && w->check == i) halo(x, y + 80, z, 300, 0x50d0ff, 130);
        if (t->kind == T_EXIT && (l->boss < 0 || w->b.state == 99)) halo(x, y, z, 900, 0x60b8ff, 130), sprite(x, y + U(16), z, 150, U(18), 0, X_GLOW, 0, 0, 64, 64, 0x304858, DRAW_ADD);
    }
    for (int i = 0; i < l->nprop; i++) {
        const struct prop *g = &l->prop[i];
        if ((g->kind != G_LAMP && g->kind != G_LANTERN) || !near_to(g->x - (eye.x * 16), 0, g->z - (eye.z * 16), 70 * P)) continue;
        struct pose p = pose_at(g->x >> 4, g->y >> 4, g->z >> 4, g->arg * 1021, 0, 0, 256);
        V q = placed(&p, g->kind == G_LAMP ? 130 : 0, g->kind == G_LAMP ? 940 : 600, 0);
        halo(q.x, q.y, q.z, 340, 0xffc060, 130);
    }
    for (int i = 0; i < l->ndev; i++) if (w->lit[i] && l->dev[i].kind == D_NODE) halo(l->dev[i].x >> 4, (l->dev[i].y >> 4) + 340, l->dev[i].z >> 4, 360, 0x40e0ff, 140);
    for (int i = 0; i < MAX_ORB; i++) if (w->orb[i].t && w->orb[i].kind != 1) halo(w->orb[i].x >> 4, w->orb[i].y >> 4, w->orb[i].z >> 4, w->orb[i].kind ? 330 : 190, w->orb[i].kind == 3 ? 0x40c0ff : 0xff3090, 200);
    for (int i = 0; i < MAX_RING; i++) {
        const struct ring *r = &w->ring[i];
        if (!r->t) continue;
        struct pose p = pose_at(r->x >> 4, (r->y >> 4) + 10, r->z >> 4, 0, 0, 0, 256);
        int n = 20;
        int32_t a = r->r >> 4;
        paint = 0xff60b0, skin = X_WHITE, blend = DRAW_ADD, shine = 0, own = MAX(40, 230 - r->t * 2);
        for (int k = 0; k < n; k++) {
            int e = k * 65536 / n, g = e + 65536 / n;
            sheet(&p, VV(a * fsin(e) >> 14, 210, a * fcos(e) >> 14), VV(a * fsin(g) >> 14, 210, a * fcos(g) >> 14), VV((a + 90) * fsin(g) >> 14, 0, (a + 90) * fcos(g) >> 14), VV((a + 90) * fsin(e) >> 14, 0, (a + 90) * fcos(e) >> 14), VV(0, 16384, 0), 0, 0, 512, 512);
        }
        blend = DRAW_SOLID;
    }
    for (int i = 0; i < l->nfoe; i++) {         /* fire */
        const struct foedef *d = &l->foe[i];
        if (d->kind != C_JET || (int)((uint32_t)(age + i * 37) % (uint32_t)d->c * 65536 / (uint32_t)d->c) <= 32768) continue;
        int32_t h = d->a >> 4;
        for (int k = 0; k < 9; k++) {
            int32_t t = (age * 40 + k * h / 9) % h, r = 120 + t * 90 / h;
            sprite(d->x >> 4, (d->y >> 4) + 60 + t, d->z >> 4, r, r * 3 / 2, k * 9000 + age * 900, X_GLOW, 0, 0, 64, 64, dimmed(t < h / 2 ? 0xffc040 : 0xff5018, 128 - t * 80 / h), DRAW_ADD);
        }
    }
    if (w->spin > 14) {                         /* the air he goes round in */
        int32_t r = w->skills & A_WIDE ? 640 : 500;
        struct pose p = pose_at(w->x >> 4, (w->y >> 4) + 190, w->z >> 4, age * 6000, 0, 0, 256);
        lit_up(0x60c8ff, 130), skin = X_FALLS, blend = DRAW_ADD, fine = 10, tube(&p, VV(0, -70, 0), VV(0, 90, 0), r * 3 / 4, r, 0), fine = 8, blend = DRAW_SOLID;
    }
    if (w->pulse > PULSE_WAIT) {
        int t = PULSE + PULSE_WAIT - w->pulse + 2;
        int32_t r = t * (9 * 256 / PULSE);
        struct pose p = pose_at(w->x >> 4, (w->y >> 4) + 240, w->z >> 4, age * 900, 0, 0, 256);
        lit_up(0x70a8ff, MAX(16, 150 - t * 5)), skin = X_GLASS, blend = DRAW_ADD, fine = 10, globe(&p, 0, 0, 0, r, r, r, -9000, 16384), fine = 8, blend = DRAW_SOLID;
    }
    if (w->dash) for (int k = 1; k < 4; k++) halo((w->x >> 4) - (w->vx * k >> 3), (w->y >> 4) + 240, (w->z >> 4) - (w->vz * k >> 3), 260 - k * 40, 0x40a0ff, 150 - k * 34);
    bits_draw(), motes(l, deep);
    paint_all();
    if (deep) wobble();
}
