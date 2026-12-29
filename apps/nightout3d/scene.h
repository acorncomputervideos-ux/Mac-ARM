#pragma once
/*
 * Edwin's Night Out 3D: what it looks like (original). The town is turned
 * into four-cornered faces once, when a level is opened, with the lamplight
 * already on them; Edwin and everyone he meets are put together from balls
 * and sticks for each picture. Triangles go through apps/common/solid.h, to
 * the processor or to the Pi's 3D chip.
 */
#include "apps/nightout3d/world.h"

enum { ST_FLAT, ST_SLATE, ST_CHIMNEY, ST_PLANK, ST_AWNING, ST_STONE, ST_SNOW, ST_BARGE, ST_COG, ST_CRUMB, ST_CRATE, ST_IVY, ST_LINE, ST_GROUND, ST_PIER, ST_MUSHROOM, ST_CLOCK, ST_HOUSE, ST_BRASS, ST_BED };
enum { PR_LAMP, PR_POTS, PR_TREE, PR_SNOWMAN, PR_VANE, PR_BIN, PR_FACE, PR_BUNTING, PR_PLANT, PR_BARREL, PR_BOAT, PR_BENCH };
typedef struct v3 V;
#define VV(a, b, c) ((V){ (int32_t)(a), (int32_t)(b), (int32_t)(c) })

/* ---- the light of each part of town ---- */
static const struct air {
    uint32_t top, mid, low, fog, below, far_town;       /* the sky, the haze, the dark at the bottom, the skyline */
    uint32_t sun, shade;                                /* what light adds (0x80: all of a colour) */
    int az, el, near, far;
    uint32_t flat[2], slate[2], wall[4], trim, stone[2];
} airs[5] = {
    { 0x17164c, 0x55388c, 0xf08a86, 0x7c5490, 0x2a2058, 0x3c2c6c, 0x4c4438, 0x605c78, 9000, 6200, 40, 170, { 0x9a7f8e, 0x8d7284 }, { 0x5e6fa0, 0x546494 }, { 0xb8685c, 0xa85a64, 0xc08a68, 0x8c5a78 }, 0xe0c8b8, { 0xa8a0b0, 0x9a92a6 } },
    { 0x122a5c, 0x3c62a0, 0xffb070, 0x6a6c98, 0x1c2850, 0x2c3c70, 0x544834, 0x5c6074, 52000, 5600, 44, 180, { 0xa89078, 0x9a826e }, { 0xb8604c, 0xaa5546 }, { 0xc09a70, 0xa87860, 0xb8685c, 0xc8a880 }, 0xf0dcb8, { 0xa89c90, 0x9a8e84 } },
    { 0x16384c, 0x3c7480, 0xb8dcc0, 0x7ca8a4, 0x1c4650, 0x4c8088, 0x4c5040, 0x586c6c, 14000, 7000, 26, 130, { 0x9c8c78, 0x90806e }, { 0x4c7a80, 0x447076 }, { 0x9c7460, 0x88705c, 0xa08468, 0x7c8478 }, 0xd8d8c0, { 0x9cA49c, 0x8e968e } },
    { 0x1c3070, 0x5c84c8, 0xe8ecfc, 0xa0bce0, 0x3c5890, 0x7094c4, 0x50483c, 0x5c6c84, 40000, 6000, 34, 160, { 0xdce4f4, 0xced8ec }, { 0xdce4f4, 0xccd8ee }, { 0xa8685c, 0x98605c, 0xb08468, 0x886878 }, 0xffffff, { 0xb4bccc, 0xa6aec0 } },
    { 0x0c0c34, 0x34246c, 0xa05aa0, 0x54387c, 0x181440, 0x241c50, 0x505058, 0x5c5474, 60000, 7600, 44, 190, { 0x8c84a0, 0x807894 }, { 0x58548c, 0x4e4a80 }, { 0x7c5a78, 0x6c5474, 0x8c6c70, 0x645880 }, 0xd8c088, { 0x9c94b0, 0x8c84a4 } },
};
static const struct air *air = airs;
static int moonv[3];
static struct { int32_t x, y, z; uint32_t c; int r; } lampl[24];
static int nlampl;

static uint32_t mix(uint32_t a, uint32_t b, int t) { return rgb_mix(a, b, MAX(0, MIN(256, t))); }
/* What a face with this normal, at this place, is multiplied by. */
static uint32_t light_on(int64_t nx, int64_t ny, int64_t nz, V at, bool lamps)
{
    while (ABS(nx) > 1 << 24 || ABS(ny) > 1 << 24 || ABS(nz) > 1 << 24)
        nx /= 16, ny /= 16, nz /= 16;
    int len = MAX(fsqrt(nx * nx + ny * ny + nz * nz), 1);
    int d = (int)MAX((nx * moonv[0] + ny * moonv[1] + nz * moonv[2]) / len, 0) >> 6, up = 208 + (int)(ny * 48 / len);
    int c[3];
    for (int k = 0; k < 3; k++)
        c[k] = (int)(((air->shade >> (16 - 8 * k) & 255) * (uint32_t)up + (air->sun >> (16 - 8 * k) & 255) * (uint32_t)d) >> 8);
    for (int i = 0; lamps && i < nlampl; i++) {
        int64_t lx = lampl[i].x - at.x, ly = lampl[i].y - at.y, lz = lampl[i].z - at.z, q = lx * lx + ly * ly + lz * lz, r = lampl[i].r;
        if (q >= r * r)
            continue;
        int dist = MAX(fsqrt(q), 1), f = (int)(256 - (int64_t)dist * 256 / r);
        int face = (int)((nx * lx + ny * ly + nz * lz) * 256 / len / dist);
        f = f * f / 256 * MAX(face + 60, 0) / 316;
        for (int k = 0; k < 3; k++)
            c[k] += (int)(lampl[i].c >> (16 - 8 * k) & 255) * f >> 8;
    }
    return (uint32_t)MIN(c[0], 255) << 16 | (uint32_t)MIN(c[1], 255) << 8 | (uint32_t)MIN(c[2], 255);
}
static int haze_at(int32_t z) { int t = (z / 256 - air->near) * 256 / (air->far - air->near); return t <= 0 ? 0 : t >= 256 ? 256 : t * (384 - t / 2) >> 8; }

/* ---- faces that stay put ---- */
struct quad { V p[4]; int16_t nx, ny, nz; bool tri; uint32_t col; };
struct part { int first, n; V mid; int32_t r; int16_t box, spin; };
enum { QUADS = 26000, PARTS = MAX_BOX + MAX_PROP };
static struct quad qd[QUADS];
static struct part pt[PARTS];
static int nqd, npt;
static V heart;                                 /* faces look away from it */
static bool glowing;
static int32_t fade_from;                       /* walls go into the dark below this */
static struct { V at; int phase; } smoke[40];
static int nsmoke;

static void quad4(V a, V b, V c, V d, uint32_t col, bool three)
{
    if (nqd == QUADS)
        return;
    int64_t ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z, vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z;
    int64_t nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
    V m = { (a.x + c.x) / 2, (a.y + c.y) / 2, (a.z + c.z) / 2 };
    if (nx * (m.x - heart.x) + ny * (m.y - heart.y) + nz * (m.z - heart.z) < 0)
        nx = -nx, ny = -ny, nz = -nz;
    while (ABS(nx) > 16000 || ABS(ny) > 16000 || ABS(nz) > 16000)
        nx /= 2, ny /= 2, nz /= 2;
    if (!glowing)
        col = rgb_mul(col, light_on(nx, ny, nz, m, true));
    if (m.y < fade_from)
        col = mix(col, air->below, (int)((fade_from - m.y) / 26));
    qd[nqd++] = (struct quad){ { a, b, c, d }, (int16_t)nx, (int16_t)ny, (int16_t)nz, three, col };
}
static void q4(V a, V b, V c, V d, uint32_t col) { quad4(a, b, c, d, col, false); }
static void t3(V a, V b, V c, uint32_t col) { quad4(a, b, c, c, col, true); }
/* A plain block; which: 1 the top, 2 the sides, 4 the bottom. */
static void slab(int32_t x0, int32_t y0, int32_t z0, int32_t x1, int32_t y1, int32_t z1, uint32_t col, int which)
{
    heart = VV((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2);
    if (which & 1) q4(VV(x0, y1, z0), VV(x1, y1, z0), VV(x1, y1, z1), VV(x0, y1, z1), col);
    if (which & 4) q4(VV(x0, y0, z0), VV(x1, y0, z0), VV(x1, y0, z1), VV(x0, y0, z1), col);
    if (which & 2) {
        q4(VV(x0, y0, z0), VV(x1, y0, z0), VV(x1, y1, z0), VV(x0, y1, z0), col);
        q4(VV(x0, y0, z1), VV(x1, y0, z1), VV(x1, y1, z1), VV(x0, y1, z1), col);
        q4(VV(x0, y0, z0), VV(x0, y0, z1), VV(x0, y1, z1), VV(x0, y1, z0), col);
        q4(VV(x1, y0, z0), VV(x1, y0, z1), VV(x1, y1, z1), VV(x1, y1, z0), col);
    }
}
static void drum(int32_t x, int32_t y0, int32_t z, int32_t y1, int r0, int r1, int n, uint32_t col, uint32_t top)
{
    heart = VV(x, (y0 + y1) / 2, z);
    for (int i = 0; i < n; i++) {
        int a = i * 65536 / n, b = (i + 1) * 65536 / n;
        V p = VV(x + (r0 * fsin(a) >> 14), y0, z + (r0 * fcos(a) >> 14)), q = VV(x + (r0 * fsin(b) >> 14), y0, z + (r0 * fcos(b) >> 14));
        V s = VV(x + (r1 * fsin(a) >> 14), y1, z + (r1 * fcos(a) >> 14)), t = VV(x + (r1 * fsin(b) >> 14), y1, z + (r1 * fcos(b) >> 14));
        if (r1) q4(p, q, t, s, col), t3(s, t, VV(x, y1, z), top);
        else t3(p, q, s, col);
    }
}
static void ball_at(int32_t x, int32_t y, int32_t z, int r, uint32_t col)
{
    heart = VV(x, y, z);
    for (int j = 0; j < 4; j++)
        for (int i = 0; i < 7; i++) {
            V p[4];
            for (int k = 0; k < 4; k++) {
                int a = (i + (k == 1 || k == 2)) * 65536 / 7, e = (j + (k >= 2)) * 8192 - 16384, c = r * fcos(e) >> 14;
                p[k] = VV(x + (c * fsin(a) >> 14), y + (r * fsin(e) >> 14), z + (c * fcos(a) >> 14));
            }
            if (!j) t3(p[0], p[2], p[3], col);
            else if (j == 3) t3(p[0], p[1], p[2], col);
            else q4(p[0], p[1], p[2], p[3], col);
        }
}

/* One wall of a house, looking out along (ox, oz), with windows if it has any. */
static void wall(int32_t x0, int32_t z0, int32_t x1, int32_t z1, int32_t top, int32_t bot, int ox, int oz, uint32_t col, int kind, int seed)
{
    int32_t len = ABS(x1 - x0) + ABS(z1 - z0), low = MAX(bot, top - U(30));
    int nx = MAX(len / U(6), 1);
    heart = VV((x0 + x1) / 2 - ox * 4096, 0, (z0 + z1) / 2 - oz * 4096);
#define ALONG(t, y, o) VV(x0 + (int64_t)(x1 - x0) * (t) / len + ox * (o), y, z0 + (int64_t)(z1 - z0) * (t) / len + oz * (o))
    for (int32_t y = top, k = 0; y > low; y -= U(5), k++) {
        int32_t y2 = MAX(y - U(5), low);
        heart.y = (y + y2) / 2;
        for (int i = 0; i < nx; i++)
            q4(ALONG(len * i / nx, y, 0), ALONG(len * (i + 1) / nx, y, 0), ALONG(len * (i + 1) / nx, y2, 0), ALONG(len * i / nx, y2, 0), col);
        if (kind == 1 && y - y2 == U(5) && len > U(4)) {                    /* windows */
            int n = MAX((len - U(1)) / U(4), 1), gap = len / n;
            for (int i = 0; i < n; i++) {
                int32_t c = gap * i + gap / 2, a = c - 190, b = c + 190, wt = y - U(1) - 40, wb = wt - 620;
                uint32_t h = hash2(i + seed * 31, k, seed);
                bool on = h % 5 < 2;
                q4(ALONG(a - 50, wt + 50, 9), ALONG(b + 50, wt + 50, 9), ALONG(b + 50, wb - 60, 9), ALONG(a - 50, wb - 60, 9), air->trim);
                glowing = on;
                uint32_t g = on ? (h >> 8 & 1 ? 0xffd870 : 0xffb850) : 0x30385c;
                q4(ALONG(a, wt, 16), ALONG(c - 14, wt, 16), ALONG(c - 14, wb, 16), ALONG(a, wb, 16), g);
                q4(ALONG(c + 14, wt, 16), ALONG(b, wt, 16), ALONG(b, wb, 16), ALONG(c + 14, wb, 16), on ? mix(g, 0xffffff, 30) : 0x283050);
                glowing = false;
            }
        } else if (kind == 2) {                                     /* courses of stone or brick */
            for (int j = 0; j < 3; j++)
                for (int i = 0; i < MAX(len / U(3), 1); i++) {
                    uint32_t h = hash2(i, k * 3 + j, seed);
                    int32_t a = (int32_t)(h % (uint32_t)MAX(len - 400, 1)), t = y - j * 420 - 60 - (int32_t)(h >> 9 & 63);
                    if (len > 420 && t - 150 > y2)
                        q4(ALONG(a, t, 8), ALONG(a + 380, t, 8), ALONG(a + 380, t - 150, 8), ALONG(a, t - 150, 8), mix(col, h & 4096 ? 0xffffff : 0, 26));
                }
        } else if (kind == 3) {                                     /* ivy */
            for (int i = 0; i < len / 62; i++) {
                uint32_t h = hash2(i, k, seed);
                int32_t a = (int32_t)(h % (uint32_t)MAX(len - 260, 1)), t = y - (int32_t)(h >> 12 & 1023) % (y - y2);
                static const uint32_t leaf[4] = { 0x4c9c50, 0x3c8848, 0x66b45c, 0x2f7444 };
                int o = 12 + (int)(h >> 26);
                q4(ALONG(a, t - 90, o), ALONG(a + 130, t, o), ALONG(a + 260, t - 90, o), ALONG(a + 130, t - 270, o), leaf[h >> 24 & 3]);
            }
        }
    }
#undef ALONG
}
static void walls_of(int32_t x0, int32_t z0, int32_t x1, int32_t z1, int32_t top, int32_t bot, uint32_t col, int kind, int seed)
{
    wall(x0, z0, x1, z0, top, bot, 0, -1, col, kind, seed), wall(x0, z1, x1, z1, top, bot, 0, 1, col, kind, seed + 1);
    wall(x0, z0, x0, z1, top, bot, -1, 0, col, kind, seed + 2), wall(x1, z0, x1, z1, top, bot, 1, 0, col, kind, seed + 3);
}
/* The top, in squares of two colours. */
static void top_of(int32_t x0, int32_t z0, int32_t x1, int32_t z1, int32_t y, int cell, uint32_t a, uint32_t b, int seed)
{
    int nx = MAX((x1 - x0 + cell / 2) / cell, 1), nz = MAX((z1 - z0 + cell / 2) / cell, 1);
    heart = VV((x0 + x1) / 2, y - 4096, (z0 + z1) / 2);
    for (int j = 0; j < nz; j++)
        for (int i = 0; i < nx; i++) {
            int32_t xa = x0 + (x1 - x0) * i / nx, xb = x0 + (x1 - x0) * (i + 1) / nx, za = z0 + (z1 - z0) * j / nz, zb = z0 + (z1 - z0) * (j + 1) / nz;
            q4(VV(xa, y, za), VV(xb, y, za), VV(xb, y, zb), VV(xa, y, zb), mix((i + j) & 1 ? a : b, 0xffffff, (int)(hash2(i, j, seed) & 15)));
        }
}
static void rim(int32_t x0, int32_t z0, int32_t x1, int32_t z1, int32_t y, int out, int thick, uint32_t col)     /* a cornice */
{
    int in = 60;
    slab(x0 - out, y - thick, z0 - out, x1 + out, y + 10, z0 + in, col, 7), slab(x0 - out, y - thick, z1 - in, x1 + out, y + 10, z1 + out, col, 7);
    slab(x0 - out, y - thick, z0 + in, x0 + in, y + 10, z1 - in, col, 7), slab(x1 - in, y - thick, z0 + in, x1 + out, y + 10, z1 - in, col, 7);
}
static void gable(int32_t x0, int32_t z0, int32_t x1, int32_t z1, int32_t y, int32_t rise, bool ridge_x, uint32_t a, uint32_t b, uint32_t brick, int seed)
{
    int32_t mx = (x0 + x1) / 2, mz = (z0 + z1) / 2, half = ridge_x ? (z1 - z0) / 2 : (x1 - x0) / 2, len = ridge_x ? x1 - x0 : z1 - z0;
    int rows = MAX(half / 330, 2), cols = MAX(len / U(3), 1);
    for (int s = -1; s <= 1; s += 2)
        for (int r = 0; r < rows; r++)
            for (int c = 0; c < cols; c++) {
                int32_t o0 = half * r / rows, o1 = half * (r + 1) / rows, h0 = y + rise - rise * r / rows, h1 = y + rise - rise * (r + 1) / rows, l0 = len * c / cols - len / 2, l1 = len * (c + 1) / cols - len / 2;
                heart = VV(mx, y - 4096, mz);
                uint32_t col = mix(r & 1 ? a : b, 0xffffff, (int)(hash2(c, r, seed + s) % 26));
                if (ridge_x) q4(VV(mx + l0, h0, mz + s * o0), VV(mx + l1, h0, mz + s * o0), VV(mx + l1, h1, mz + s * o1), VV(mx + l0, h1, mz + s * o1), col);
                else q4(VV(mx + s * o0, h0, mz + l0), VV(mx + s * o0, h0, mz + l1), VV(mx + s * o1, h1, mz + l1), VV(mx + s * o1, h1, mz + l0), col);
            }
    heart = VV(mx, y, mz);
    for (int s = -1; s <= 1; s += 2) {
        if (ridge_x) t3(VV(mx + s * len / 2, y, z0), VV(mx + s * len / 2, y, z1), VV(mx + s * len / 2, y + rise, mz), brick);
        else t3(VV(x0, y, mz + s * len / 2), VV(x1, y, mz + s * len / 2), VV(mx, y + rise, mz + s * len / 2), brick);
    }
    if (ridge_x) slab(x0, y + rise - 40, mz - 50, x1, y + rise + 14, mz + 50, air->trim, 3);
    else slab(mx - 50, y + rise - 40, z0, mx + 50, y + rise + 14, z1, air->trim, 3);
}

static void build_box(const struct box *b, int id)
{
    int32_t x0 = (b->x - b->hx) >> 4, x1 = (b->x + b->hx) >> 4, z0 = (b->z - b->hz) >> 4, z1 = (b->z + b->hz) >> 4, y = b->top >> 4, bot = b->bot >> 4, mx = b->x >> 4, mz = b->z >> 4, r = b->hx >> 4;
    uint32_t brick = air->wall[hash2(id, 7, 3) & 3];
    bool deep = y - bot > U(6);
    fade_from = deep ? y - U(4) : -0x7fffffff;
    switch (b->style) {
    case ST_HOUSE:
        walls_of(x0, z0, x1, z1, y, bot, brick, 1, id * 4);
        gable(x0 - 60, z0 - 60, x1 + 60, z1 + 60, y, b->rise >> 4, b->flags & F_RIDGE_X, air->slate[0], air->slate[1], brick, id);
        if (id % 3 == 0)
            slab(mx + r / 2 - 200, y, mz - 150, mx + r / 2 + 200, y + (b->rise >> 4) + 300, mz + 150, brick, 3);
        break;
    case ST_SLATE:
    case ST_SNOW:
        walls_of(x0, z0, x1, z1, y, bot, b->style == ST_SNOW && !(b->flags & F_ICE) && !b->rise && !deep ? 0xc8d4ec : b->flags & F_ICE ? 0x78a8d8 : brick, deep, id * 4);
        if (b->rise) {
            gable(x0, z0, x1, z1, y, b->rise >> 4, b->flags & F_RIDGE_X, b->style == ST_SNOW ? 0xdce4f4 : air->slate[0], b->style == ST_SNOW ? 0xccd8ee : air->slate[1], brick, id);
        } else if (b->flags & F_ICE) {
            top_of(x0, z0, x1, z1, y, 640, 0x84c0e4, 0x74b2dc, id);
            rim(x0, z0, x1, z1, y, 30, 110, 0xe8f4ff);
        } else {
            top_of(x0, z0, x1, z1, y, 640, 0xdce4f4, 0xced8ec, id);
            rim(x0, z0, x1, z1, y, 50, 200, 0xffffff);
        }
        break;
    case ST_CHIMNEY:
        walls_of(x0, z0, x1, z1, y, bot, brick, 2, id * 4);
        top_of(x0, z0, x1, z1, y, 700, mix(brick, 0xffffff, 70), mix(brick, 0xffffff, 50), id);
        rim(x0, z0, x1, z1, y, 60, 190, mix(brick, 0xffffff, 40));
        break;
    case ST_PLANK:
        slab(x0, bot, z0, x1, y - 8, z1, 0x7c5434, 6);
        for (int i = 0; i < 5; i++) {
            heart = VV(mx, y - 999, mz);
            int32_t a = x0 + (x1 - x0) * i / 5, c = x0 + (x1 - x0) * (i + 1) / 5 - 24;
            q4(VV(a, y, z0), VV(c, y, z0), VV(c, y, z1), VV(a, y, z1), i & 1 ? 0xc89058 : 0xb88048);
        }
        for (int i = 0; i < 4; i++)
            drum(i & 1 ? x1 - 90 : x0 + 90, y, i & 2 ? z1 - 90 : z0 + 90, y + U(14), 14, 14, 3, 0xd8c8a0, 0xd8c8a0);
        break;
    case ST_AWNING:
    case ST_LINE: {
        static const uint32_t cloth[5] = { 0xf0f0f4, 0x7cb4e8, 0xf4a0b0, 0xf8d878, 0x90d0a0 };
        int n = b->style == ST_LINE ? 5 : 6;
        for (int i = 0; i < n; i++) {           /* it sags */
            int32_t a = x0 + (x1 - x0) * i / n, c = x0 + (x1 - x0) * (i + 1) / n - (b->style == ST_LINE ? 40 : 0);
            uint32_t col = b->style == ST_LINE ? cloth[(i + id) % 5] : i & 1 ? 0xf8f0e4 : id & 1 ? 0xe04848 : 0x3c78c8;
            for (int j = 0; j < 4; j++) {
                int32_t za = z0 + (z1 - z0) * j / 4, zb = z0 + (z1 - z0) * (j + 1) / 4, ya = y - (j == 0 ? 0 : j == 2 ? 100 : 70), yb = y - (j == 3 ? 0 : j == 1 ? 100 : 70);
                heart = VV((a + c) / 2, y - 4096, mz), q4(VV(a, ya, za), VV(c, ya, za), VV(c, yb, zb), VV(a, yb, zb), col);
                heart = VV((a + c) / 2, y + 4096, mz), q4(VV(a, ya - 6, za), VV(c, ya - 6, za), VV(c, yb - 6, zb), VV(a, yb - 6, zb), mix(col, 0, 70));
            }
            heart = VV(mx, y, mz);
            for (int s = 0; s < 2; s++)
                q4(VV(a, y, s ? z1 : z0), VV(c, y, s ? z1 : z0), VV(c, y - 180, s ? z1 + 20 : z0 - 20), VV(a, y - 180, s ? z1 + 20 : z0 - 20), col);
        }
        for (int i = 0; i < 4; i++)
            drum(i & 1 ? x1 : x0, bot - U(9), i & 2 ? z1 : z0, y + 40, 26, 26, 4, 0x806048, 0xa08060);
        break;
    }
    case ST_GROUND:
        walls_of(x0, z0, x1, z1, y, bot, air->stone[1], 2, id * 4);
        top_of(x0, z0, x1, z1, y, U(3), 0x9c8c88, 0x8f807e, id);
        rim(x0, z0, x1, z1, y, 40, 200, air->trim);
        break;
    case ST_CRATE:
        walls_of(x0, z0, x1, z1, y, bot, 0xb88450, deep ? 2 : 0, id * 4);
        top_of(x0, z0, x1, z1, y, 700, 0xd0a068, 0xc49258, id);
        rim(x0, z0, x1, z1, y, 20, 120, 0x906038);
        break;
    case ST_BARGE:
        slab(x0, bot, z0, x1, y - 90, z1, 0x40303c, 2), slab(x0 - 30, y - 330, z0 - 30, x1 + 30, y - 200, z1 + 30, 0xd84840, 7);
        top_of(x0, z0, x1, z1, y, 600, 0xb08a5c, 0xa47e52, id);
        rim(x0, z0, x1, z1, y, 40, 130, 0x3c8878);
        break;
    case ST_PIER:
        top_of(x0, z0, x1, z1, y, 560, 0xb08c68, 0xa4805c, id);
        rim(x0, z0, x1, z1, y, 40, 170, 0x7c5c44);
        slab(x0 + 60, y - 500, z0 + 60, x1 - 60, y - 100, z1 - 60, 0x5c4434, 6);
        for (int i = 0; i < 4; i++)
            drum(i & 1 ? x1 - 120 : x0 + 120, bot - 300, i & 2 ? z1 - 120 : z0 + 120, y - 100, 90, 80, 6, 0x6c5040, 0x6c5040);
        break;
    case ST_COG:
        fade_from = -0x7fffffff;
        drum(mx, bot, mz, y, r, r, 14, 0xb8883c, 0xe8b850);
        drum(mx, y, mz, y + 8, r * 3 / 5, r * 3 / 5, 10, 0xc89840, 0xc89840);
        for (int i = 0; i < 10; i++) {          /* teeth */
            int a = i * 6554, s = fsin(a), c = fcos(a), o = r + 170, w = 150;
            V p[4] = { VV(mx + (((r - 40) * s - w * c) >> 14), y - 60, mz + (((r - 40) * c + w * s) >> 14)), VV(mx + (((r - 40) * s + w * c) >> 14), y - 60, mz + (((r - 40) * c - w * s) >> 14)),
                       VV(mx + ((o * s + w * c) >> 14), y - 60, mz + ((o * c - w * s) >> 14)), VV(mx + ((o * s - w * c) >> 14), y - 60, mz + ((o * c + w * s) >> 14)) }, q[4];
            for (int k = 0; k < 4; k++) q[k] = p[k], q[k].y = bot + 60;
            heart = VV(mx + ((r + 40) * s >> 14), (y + bot) / 2, mz + ((r + 40) * c >> 14));
            q4(p[0], p[1], p[2], p[3], 0xd8a848), q4(q[0], q[1], q[2], q[3], 0x906828);
            for (int k = 1; k < 4; k++) q4(p[k], p[(k + 1) & 3], q[(k + 1) & 3], q[k], 0xb08038);
        }
        break;
    case ST_CRUMB:
        slab(x0, bot, z0, x1, y - 4, z1, 0x745c70, 6);
        top_of(x0, z0, x1, z1, y, 520, 0xd08870, 0xb87464, id);
        break;
    case ST_BRASS:
        slab(x0, bot, z0, x1, y - 4, z1, 0x8c6428, 6);
        top_of(x0, z0, x1, z1, y, 700, 0xf0c868, 0xdcb054, id);
        rim(x0, z0, x1, z1, y, 30, 110, 0xfce498);
        break;
    case ST_CLOCK:
        walls_of(x0, z0, x1, z1, y, bot, 0xa08468, 2, id * 4);
        gable(x0 - 100, z0 - 100, x1 + 100, z1 + 100, y, b->rise >> 4, false, air->slate[0], air->slate[1], 0xa08468, id);
        rim(x0, z0, x1, z1, y, 160, 300, air->trim);
        break;
    default: {                                  /* flat, stone, ivy */
        uint32_t wc = b->style == ST_STONE ? air->stone[1] : b->style == ST_IVY ? mix(brick, 0x406040, 90) : brick;
        const uint32_t *t = b->style == ST_STONE ? air->stone : air->flat;
        walls_of(x0, z0, x1, z1, y, bot, wc, b->style == ST_IVY ? 3 : b->style == ST_STONE ? 2 : 1, id * 4);
        if (!deep && bot > U(1)) {
            heart = VV(mx, y, mz), q4(VV(x0, bot, z0), VV(x1, bot, z0), VV(x1, bot, z1), VV(x0, bot, z1), wc);
        }
        top_of(x0, z0, x1, z1, y, 640, t[0], t[1], id);
        rim(x0, z0, x1, z1, y, 60, 180, air->trim);
    }
    }
}
static void build_prop(const struct prop *p, int id)
{
    int32_t x = p->x >> 4, y = p->y >> 4, z = p->z >> 4;
    fade_from = -0x7fffffff;
    switch (p->kind) {
    case PR_LAMP:
        drum(x, y, z, y + 120, 110, 70, 6, 0x384058, 0x485070), drum(x, y + 120, z, y + 1050, 34, 28, 5, 0x384058, 0x384058);
        glowing = true, drum(x, y + 1050, z, y + 1290, 70, 110, 6, 0xffe090, 0xfff4c0), glowing = false;
        drum(x, y + 1290, z, y + 1430, 140, 0, 6, 0x384058, 0);
        break;
    case PR_POTS:
        for (int i = 0; i < 2; i++)
            drum(x + (i ? 130 : -130), y, z, y + 330, 80, 95, 6, 0xd8784c, 0x382830);
        if (nsmoke < (int)ARRAY_SIZE(smoke))
            smoke[nsmoke].at = VV(x + 130, y + 340, z), smoke[nsmoke++].phase = id * 53;
        break;
    case PR_TREE:
        drum(x, y, z, y + 300, 90, 80, 5, 0x6c4c3c, 0);
        for (int i = 0; i < 3; i++)
            drum(x, y + 250 + i * 330, z, y + 850 + i * 330, 520 - i * 120, 0, 8, i & 1 ? 0x4c8c70 : 0x3c7c64, 0), drum(x, y + 560 + i * 330, z, y + 860 + i * 330, 270 - i * 60, 0, 8, 0xf4f8ff, 0);
        break;
    case PR_SNOWMAN:
        ball_at(x, y + 200, z, 260, 0xf8faff), ball_at(x, y + 560, z, 190, 0xffffff), ball_at(x, y + 830, z, 130, 0xffffff);
        drum(x, y + 930, z, y + 950, 170, 170, 8, 0x303048, 0x383858), drum(x, y + 950, z, y + 1150, 100, 100, 8, 0x303048, 0x383858);
        slab(x - 12, y + 810, z - 230, x + 12, y + 840, z - 120, 0xff8838, 7);
        ball_at(x - 45, y + 870, z - 118, 18, 0x202030), ball_at(x + 45, y + 870, z - 118, 18, 0x202030);
        break;
    case PR_VANE:
        drum(x, y, z, y + 900, 26, 20, 4, 0x606880, 0x606880);
        slab(x - 300, y + 780, z - 10, x + 300, y + 820, z + 10, 0xe8c050, 7), heart = VV(x, y, z), t3(VV(x + 300, y + 900, z), VV(x + 300, y + 700, z), VV(x + 460, y + 800, z), 0xe8c050);
        break;
    case PR_BIN:
        drum(x, y, z, y + 420, 170, 200, 8, 0x8890a8, 0x9ca4bc), drum(x, y + 420, z, y + 500, 215, 90, 8, 0xa8b0c8, 0xb8c0d4);
        break;
    case PR_PLANT:
        drum(x, y, z, y + 230, 110, 150, 7, 0xc86c44, 0x503428), ball_at(x, y + 420, z, 230, 0x5cac58), ball_at(x + 100, y + 560, z + 60, 120, 0xf0809c), ball_at(x - 120, y + 520, z - 30, 100, 0xf8d060);
        break;
    case PR_BARREL:
        drum(x, y, z, y + 260, 150, 190, 8, 0x9c6c40, 0), drum(x, y + 260, z, y + 520, 190, 150, 8, 0xa87848, 0xc09058);
        break;
    case PR_BOAT:
        slab(x - 500, y - 100, z - 1300, x + 500, y + 280, z + 1300, 0x70404c, 3), slab(x - 300, y + 280, z - 700, x + 300, y + 800, z + 100, 0xe0d8c0, 3), drum(x, y + 280, z + 600, y + 2200, 40, 30, 4, 0x806048, 0x806048);
        glowing = true, slab(x - 304, y + 480, z - 500, x + 304, y + 680, z - 100, 0xffd070, 2), glowing = false;
        break;
    case PR_BENCH:
        slab(x - 400, y + 180, z - 110, x + 400, y + 230, z + 110, 0x9c7048, 7), slab(x - 400, y + 260, z + 90, x + 400, y + 560, z + 130, 0x9c7048, 7);
        slab(x - 340, y, z - 80, x - 290, y + 180, z + 80, 0x404860, 2), slab(x + 290, y, z - 80, x + 340, y + 180, z + 80, 0x404860, 2);
        break;
    case PR_FACE: {                             /* the great clock's, at two minutes to twelve */
        static const int8_t d[4][2] = { { 0, 1 }, { 1, 0 }, { 0, -1 }, { -1, 0 } };
        int ox = d[p->arg >> 8 & 3][0], oz = d[p->arg >> 8 & 3][1], r = (p->arg & 255) * 64;
        heart = VV(x - ox * 4096, y, z - oz * 4096);
        glowing = true;
#define ON(rr, a, o) VV(x + oz * ((rr) * fsin(a) >> 14) + ox * (o), y + ((rr) * fcos(a) >> 14), z - ox * ((rr) * fsin(a) >> 14) + oz * (o))
        for (int i = 0; i < 24; i++) {
            int a = i * 65536 / 24, b = (i + 1) * 65536 / 24;
            t3(ON(r, a, 20), ON(r, b, 20), VV(x + ox * 20, y, z + oz * 20), i & 1 ? 0xfff0c8 : 0xffeabc);
            q4(ON(r, a, 40), ON(r, b, 40), ON(r * 9 / 8, b, 40), ON(r * 9 / 8, a, 40), 0xd8a848);
            if (!(i & 1))
                q4(ON(r * 7 / 8, a - 260, 40), ON(r * 7 / 8, a + 260, 40), ON(r * 3 / 4, a + 260, 40), ON(r * 3 / 4, a - 260, 40), 0x383050);
        }
        for (int h = 0; h < 2; h++) {
            int a = h ? -2184 : -400, l = h ? r * 13 / 16 : r / 2, w = h ? 1600 : 3200;
            t3(ON(l, a, 60), ON(r / 7, a + 16384 - w, 60), ON(r / 7, a - 16384 + w, 60), 0x282440);
        }
#undef ON
        glowing = false;
        break;
    }
    }
}
static void part_done(int first, int box, int spin)
{
    if (npt == PARTS || nqd == first)
        return;
    int32_t lo[3] = { 1 << 30, 1 << 30, 1 << 30 }, hi[3] = { -(1 << 30), -(1 << 30), -(1 << 30) };
    for (int i = first; i < nqd; i++)
        for (int k = 0; k < 4; k++) {
            int32_t v[3] = { qd[i].p[k].x, qd[i].p[k].y, qd[i].p[k].z };
            for (int a = 0; a < 3; a++) lo[a] = MIN(lo[a], v[a]), hi[a] = MAX(hi[a], v[a]);
        }
    V m = VV((lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, (lo[2] + hi[2]) / 2);
    int64_t dx = hi[0] - m.x, dy = hi[1] - m.y, dz = hi[2] - m.z;
    pt[npt++] = (struct part){ first, nqd - first, m, fsqrt(dx * dx + dy * dy + dz * dz), (int16_t)box, (int16_t)spin };
}
static void scene_load(const struct level *l)
{
    air = &airs[l->zone];
    int ce = fcos(air->el);
    moonv[0] = fsin(air->az) * ce >> 14, moonv[1] = fsin(air->el), moonv[2] = fcos(air->az) * ce >> 14;
    nqd = npt = nsmoke = nlampl = 0, glowing = false;
    for (int i = 0; i < l->nprop && nlampl < (int)ARRAY_SIZE(lampl); i++)
        if (l->prop[i].kind == PR_LAMP)
            lampl[nlampl].x = l->prop[i].x >> 4, lampl[nlampl].y = (l->prop[i].y >> 4) + 1150, lampl[nlampl].z = l->prop[i].z >> 4, lampl[nlampl].c = 0xe0a050, lampl[nlampl++].r = U(11);
    for (int i = 0; i < l->nthing && nlampl < (int)ARRAY_SIZE(lampl); i++)
        if (l->thing[i].kind == T_HOME)
            lampl[nlampl].x = l->thing[i].x >> 4, lampl[nlampl].y = (l->thing[i].y >> 4) + 200, lampl[nlampl].z = l->thing[i].z >> 4, lampl[nlampl].c = 0xffc060, lampl[nlampl++].r = U(9);
    for (int i = 0; i < l->nbox; i++) {
        int at = nqd;
        build_box(&l->box[i], i);
        part_done(at, i, l->box[i].style == ST_COG ? (i & 1 ? 60 : -60) : 0);
    }
    for (int i = 0; i < l->nprop; i++) {
        int at = nqd;
        build_prop(&l->prop[i], i);
        part_done(at, -1, 0);
    }
}

/* ---- the sky ---- */
static uint8_t heights[256];
static void draw_sky(int yaw, int pitch)
{
    int hor = fl_h / 2 + (int)((int64_t)fl_f * fsin(pitch) / MAX(fcos(pitch), 1));
    for (int y = 0; y < fl_h; y++) {
        int t = (hor - y) * 512 / fl_h;
        uint32_t c = t > 0 ? t < 150 ? mix(air->low, air->mid, t * 256 / 150) : mix(air->mid, air->top, (t - 150) * 256 / 330) : mix(air->fog, air->below, -t * 256 / 110);
        c = __builtin_bswap32(c);
        uint32_t *p = fl_px + y * fl_stride;
        for (int x = 0; x < fl_w; x++) p[x] = c;
    }
    struct { int32_t x, y, z; } was = { eye.x, eye.y, eye.z };
    eye.x = eye.y = eye.z = 0;
    for (int i = 0; i < 260; i++) {             /* stars */
        uint32_t h = hash2(i, 3, 9);
        int a = (int)(h & 65535), e = 2600 + (int)(h >> 16) % 12000, c = fcos(e);
        V v = to_eye(fsin(a) * c >> 10, fsin(e) * 16, fcos(a) * c >> 10);
        if (v.z < NEAR) continue;
        struct sv s = project(v);
        int x = s.x >> 4, y = s.y >> 4, n = i % 9 == 0 ? 2 : 1;
        for (int j = 0; j < n * n; j++)
            if (x + j % n >= 0 && x + j % n < fl_w && y + j / n >= 0 && y + j / n < fl_h) {
                uint32_t *p = &fl_px[(y + j / n) * fl_stride + x + j % n];
                *p = __builtin_bswap32(mix(__builtin_bswap32(*p), 0xffffff, 90 + (int)(h >> 5 & 127)));
            }
    }
    V m = to_eye(moonv[0] * 16, moonv[1] * 16, moonv[2] * 16);
    if (m.z > NEAR) {                           /* the moon, and the shine round it */
        struct sv s = project(m);
        int cx = s.x >> 4, cy = s.y >> 4, r = fl_f / 17, g = r * 3;
        for (int y = MAX(cy - g, 0); y < MIN(cy + g, fl_h); y++)
            for (int x = MAX(cx - g, 0); x < MIN(cx + g, fl_w); x++) {
                int d = (x - cx) * (x - cx) + (y - cy) * (y - cy), k;
                if (d >= g * g) continue;
                uint32_t *p = &fl_px[y * fl_stride + x], c = 0xfff8dc;
                if (d < r * r) {
                    k = 256;
                    for (int j = 0; j < 4; j++) {
                        static const int8_t sp[4][3] = { { -30, -20, 28 }, { 25, 20, 22 }, { 10, -45, 14 }, { -20, 40, 16 } };
                        int ax = x - cx - r * sp[j][0] / 100, ay = y - cy - r * sp[j][1] / 100, ar = r * sp[j][2] / 100;
                        if (ax * ax + ay * ay < ar * ar) c = 0xf0e4c0;
                    }
                } else {
                    k = 70 - fsqrt((int64_t)(d) * 4096) * 70 / (g * 64);
                }
                *p = __builtin_bswap32(mix(__builtin_bswap32(*p), c, k));
            }
    }
    eye.x = was.x, eye.y = was.y, eye.z = was.z;
    if (!heights[0])
        for (int i = 0; i < 256; i++) {         /* the town, far away */
            uint32_t h = hash2(i / 3, 1, 5);
            heights[i] = (uint8_t)(14 + h % 26 + (h % 11 == 0 ? 40 - ABS(i % 3 - 1) * 24 : 0));
        }
    uint32_t a = __builtin_bswap32(air->far_town), b = __builtin_bswap32(0xffd880);
    for (int x = 0; x < fl_w; x++) {
        int an = (yaw + fatan(x - fl_w / 2, fl_f)) & 65535, i = an >> 7;
        int h = heights[i >> 1 & 255] * fl_h / 760;
        for (int y = MAX(hor - h, 0); y < MIN(hor + 2, fl_h); y++) {
            bool win = (an & 127) > 40 && (an & 127) < 90 && (hor - y) * 760 / fl_h % 9 < 3 && hor - y < h - 6 && hash2(i, (hor - y) * 760 / fl_h / 9, 2) % 4 == 0;
            fl_px[y * fl_stride + x] = win ? b : a;
        }
    }
}

/* ---- things put together afresh ---- */
struct pose { int32_t x, y, z; int m[3][3]; int size; };        /* m: where its right, up and ahead point */
static struct pose pose_at(int32_t x, int32_t y, int32_t z, int yaw, int pitch, int roll, int size)
{
    int sy = fsin(yaw), cy = fcos(yaw), sp = fsin(pitch), cp = fcos(pitch), sr = fsin(roll), cr = fcos(roll);
    int f[3] = { sy * cp >> 14, sp, cy * cp >> 14 }, r[3] = { cy, 0, -sy }, u[3] = { (f[1] * r[2] - f[2] * r[1]) >> 14, (f[2] * r[0] - f[0] * r[2]) >> 14, (f[0] * r[1] - f[1] * r[0]) >> 14 };
    struct pose p = { x, y, z, { { 0 } }, size };
    for (int i = 0; i < 3; i++)
        p.m[0][i] = (r[i] * cr - u[i] * sr) >> 14, p.m[1][i] = (u[i] * cr + r[i] * sr) >> 14, p.m[2][i] = f[i];
    return p;
}
static V set(const struct pose *p, V v)
{
    int64_t x = (int64_t)v.x * p->size >> 8, y = (int64_t)v.y * p->size >> 8, z = (int64_t)v.z * p->size >> 8;
    return VV(p->x + ((x * p->m[0][0] + y * p->m[1][0] + z * p->m[2][0]) >> 14), p->y + ((x * p->m[0][1] + y * p->m[1][1] + z * p->m[2][1]) >> 14), p->z + ((x * p->m[0][2] + y * p->m[1][2] + z * p->m[2][2]) >> 14));
}
static bool shiny;                              /* gives its own light */
static void live(V a, V b, V c, V from, uint32_t col, int solid)
{
    int64_t ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z, vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z;
    int64_t nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
    if (nx * (a.x - from.x) + ny * (a.y - from.y) + nz * (a.z - from.z) < 0)
        nx = -nx, ny = -ny, nz = -nz;
    if (nx * (eye.x - a.x) + ny * (eye.y - a.y) + nz * (eye.z - a.z) <= 0)
        return;
    if (!shiny)
        col = rgb_mul(col, light_on(nx, ny, nz, a, false));
    V p = to_eye(a.x, a.y, a.z), q = to_eye(b.x, b.y, b.z), r = to_eye(c.x, c.y, c.z);
    int f = haze_at(p.z);
    tri(&p, &q, &r, f ? mix(col, air->fog, f) : col, solid);
}
static void egg(const struct pose *p, int cx, int cy, int cz, int rx, int ry, int rz, uint32_t col, int n, int m)
{
    V v[7][12], mid = set(p, VV(cx, cy, cz));
    for (int j = 0; j <= m; j++)
        for (int i = 0; i < n; i++) {
            int a = i * 65536 / n, e = j * 32768 / m - 16384, c = fcos(e);
            v[j][i] = set(p, VV(cx + ((int64_t)rx * (fsin(a) * c >> 14) >> 14), cy + (ry * fsin(e) >> 14), cz + ((int64_t)rz * (fcos(a) * c >> 14) >> 14)));
        }
    for (int j = 0; j < m; j++)
        for (int i = 0; i < n; i++) {
            int k = (i + 1) % n;
            if (j) live(v[j][i], v[j][k], v[j + 1][i], mid, col, 256);
            if (j < m - 1) live(v[j][k], v[j + 1][k], v[j + 1][i], mid, col, 256);
        }
}
static void ball(const struct pose *p, int cx, int cy, int cz, int r, uint32_t col) { egg(p, cx, cy, cz, r, r, r, col, 6, 4); }
/* A stick from a to b, thicker or thinner towards its end. */
static void stick(const struct pose *p, V a, V b, int ra, int rb, uint32_t col, int n)
{
    int64_t dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
    int len = MAX(fsqrt(dx * dx + dy * dy + dz * dz), 1);
    int fx = (int)(dx * 16384 / len), fy = (int)(dy * 16384 / len), fz = (int)(dz * 16384 / len);
    int sx, sy, sz;                             /* square to it */
    if (ABS(fx) < 9000) sx = 0, sy = fz, sz = -fy; else sx = -fy, sy = fx, sz = 0;
    int sl = MAX(fsqrt((int64_t)sx * sx + (int64_t)sy * sy + (int64_t)sz * sz), 1);
    sx = (int)((int64_t)sx * 16384 / sl), sy = (int)((int64_t)sy * 16384 / sl), sz = (int)((int64_t)sz * 16384 / sl);
    int tx = (fy * sz - fz * sy) >> 14, ty = (fz * sx - fx * sz) >> 14, tz = (fx * sy - fy * sx) >> 14;
    V v[2][12], ea = set(p, a), eb = set(p, b), mid = VV((ea.x + eb.x) / 2, (ea.y + eb.y) / 2, (ea.z + eb.z) / 2);
    for (int i = 0; i < n; i++) {
        int s = fsin(i * 65536 / n), c = fcos(i * 65536 / n), ox = (sx * c + tx * s) >> 14, oy = (sy * c + ty * s) >> 14, oz = (sz * c + tz * s) >> 14;
        v[0][i] = set(p, VV(a.x + (ra * ox >> 14), a.y + (ra * oy >> 14), a.z + (ra * oz >> 14)));
        v[1][i] = set(p, VV(b.x + (rb * ox >> 14), b.y + (rb * oy >> 14), b.z + (rb * oz >> 14)));
    }
    for (int i = 0; i < n; i++) {
        int k = (i + 1) % n;
        live(v[0][i], v[0][k], v[1][i], mid, col, 256);
        if (rb) live(v[0][k], v[1][k], v[1][i], mid, col, 256), live(v[1][i], v[1][k], eb, mid, col, 256);
        if (ra) live(v[0][i], v[0][k], ea, mid, col, 256);
    }
}
static void flat3(const struct pose *p, V a, V b, V c, uint32_t col, int solid)         /* seen from both sides */
{
    V q = set(p, a), r = set(p, b), s = set(p, c), to = VV(2 * q.x - eye.x, 2 * q.y - eye.y, 2 * q.z - eye.z);
    live(q, r, s, to, col, solid);
}

static bool santa;
/* Edwin: a black cat with a white spot under his neck. */
enum { CAT_STAND, CAT_RUN, CAT_AIR, CAT_POUNCE, CAT_CLIMB, CAT_SIT, CAT_DIZZY };
static void draw_edwin(int32_t x, int32_t y, int32_t z, int yaw, int how, int step, int age, bool bell)
{
    const uint32_t fur = 0x464258, dark = 0x383448, pink = 0xe890a0;
    int pitch = how == CAT_CLIMB ? 13500 : how == CAT_POUNCE ? 900 : how == CAT_SIT ? 5200 : how == CAT_AIR ? 2000 : 0, s = fsin(step), bob = how == CAT_RUN ? ABS(s) >> 9 : 0;
    struct pose p = pose_at(x, y + bob * 2 + (how == CAT_CLIMB ? 260 : how == CAT_SIT ? -30 : 0), z, yaw, pitch, how == CAT_DIZZY ? 16384 : how == CAT_RUN ? s >> 6 : 0, 282);
    egg(&p, 0, 225, -55, 92, 88, 150, fur, 8, 5), egg(&p, 0, 235, 85, 86, 92, 95, fur, 8, 5);
    for (int i = 0; i < 4; i++) {               /* legs */
        int side = i & 1 ? 58 : -58, front = i < 2, zz = front ? 105 : -125, a = step + (i == 0 || i == 3 ? 0 : 32768), sw, lift;
        if (how == CAT_RUN || how == CAT_CLIMB) sw = 95 * fsin(a) >> 14, lift = MAX(fcos(a), 0) * 60 >> 14;
        else if (how == CAT_AIR) sw = front ? 90 : -90, lift = 45;
        else if (how == CAT_POUNCE) sw = front ? 170 : -170, lift = 90;
        else if (how == CAT_SIT) sw = front ? -45 : 130, lift = front ? -100 : 110;
        else sw = lift = 0;
        V hip = VV(side, 190, zz), knee = VV(side, 105 + lift / 2, zz + sw / 2 + (front ? 12 : -22)), paw = VV(side, 22 + lift, zz + sw);
        stick(&p, hip, knee, 40, 31, dark, 5), stick(&p, knee, paw, 31, 26, dark, 5);
        egg(&p, paw.x, paw.y, paw.z + 16, 32, 22, 42, fur, 6, 3);
    }
    V t = VV(0, 255, -190);                     /* the tail has a mind of its own */
    for (int i = 0; i < 6; i++) {
        int w = fsin(age * 700 + i * 6500) * (how == CAT_SIT ? 55 : 24) >> 14, up = how == CAT_POUNCE ? 6 : how == CAT_RUN ? 24 + i * 5 : how == CAT_SIT ? -40 + i * 18 : 18 + i * 14;
        V n = VV(t.x + w, t.y + up, t.z - (how == CAT_POUNCE ? 62 : MAX(52 - i * 9, 6)));
        stick(&p, t, n, 32 - i * 2, 30 - i * 2, i == 5 ? fur : dark, 5);
        t = n;
    }
    /* the head looks ahead whatever the rest is doing */
    V nk = set(&p, VV(0, 330, 165));
    struct pose h = pose_at(nk.x, nk.y, nk.z, yaw + (how == CAT_SIT ? fsin(age * 90) / 6 : 0), how == CAT_CLIMB ? 6000 : how == CAT_POUNCE ? -800 : 0, how == CAT_DIZZY ? 16384 : how == CAT_STAND || how == CAT_SIT ? fsin(age * 150) >> 5 : 0, 296);
    egg(&p, 0, 268, 150, 50, 62, 46, 0xfafaff, 7, 5);                   /* the white spot */
    stick(&p, VV(0, 282, 112), VV(0, 310, 136), 80, 74, 0xe03c50, 8);   /* a collar, with nothing on it */
    if (bell) shiny = true, ball(&p, 0, 262, 208, 26, 0xffd850), shiny = false;
    egg(&h, 0, 50, 30, 108, 92, 96, fur, 9, 6);
    egg(&h, 0, 18, 108, 46, 32, 36, 0x5c5870, 7, 4), ball(&h, 0, 38, 142, 13, pink);
    bool blink = age % 210 < 7;
    for (int e = -1; e <= 1; e += 2) {
        V a = VV(e * 98, 100, 25), b = VV(e * 25, 128, 30), c = VV(e * 78, 220, 10);
        live(set(&h, a), set(&h, b), set(&h, c), set(&h, VV(e * 60, 90, -60)), fur, 256), live(set(&h, a), set(&h, b), set(&h, c), set(&h, VV(e * 60, 130, 140)), dark, 256);
        live(set(&h, VV(e * 86, 115, 32)), set(&h, VV(e * 40, 130, 35)), set(&h, VV(e * 74, 190, 18)), set(&h, VV(e * 60, 90, -60)), pink, 256);
        if (blink) {
            egg(&h, e * 46, 62, 106, 28, 5, 18, dark, 6, 3);
        } else {
            shiny = true;
            egg(&h, e * 46, 62, 104, 31, 33, 24, 0xffe04c, 8, 5), egg(&h, e * 45, 62, 122, 9, 26, 11, 0x101018, 6, 4), ball(&h, e * 45 + 11, 76, 128, 7, 0xffffff);
            shiny = false;
        }
        for (int k = -1; k <= 1; k++)           /* whiskers */
            flat3(&h, VV(e * 36, 20 + k * 6, 116), VV(e * 36, 26 + k * 6, 116), VV(e * 140, 20 + k * 26, 90), 0xc0c0d8, 200);
    }
    if (santa) {
        stick(&h, VV(0, 128, 20), VV(20, 260, -40), 82, 26, 0xe03844, 8), ball(&h, 28, 268, -52, 34, 0xffffff);
        stick(&h, VV(0, 112, 26), VV(0, 142, 14), 94, 92, 0xf8f8ff, 9);
    }
}
static void draw_bird(int32_t x, int32_t y, int32_t z, int yaw, int pitch, int flap, uint32_t body, uint32_t belly, uint32_t wing, int size, bool magpie)
{
    struct pose p = pose_at(x, y, z, yaw, pitch, 0, size);
    egg(&p, 0, 150, 0, 78, 74, 120, body, 7, 5), egg(&p, 0, 125, 40, 66, 62, 80, belly, 7, 4), egg(&p, 0, 250, 95, 56, 54, 58, body, 7, 4);
    stick(&p, VV(0, 245, 140), VV(0, 236, 215), 20, 0, magpie ? 0x303038 : 0xf0b050, 5);
    for (int e = -1; e <= 1; e += 2) {
        shiny = true, ball(&p, e * 40, 268, 120, 12, magpie ? 0xffffff : 0xff9040), shiny = false;
        stick(&p, VV(e * 30, 80, 0), VV(e * 30, 0, 10), 8, 8, magpie ? 0x303038 : 0xe08070, 3);
        if (flap) {
            int u = fsin(flap) * 210 >> 14;
            flat3(&p, VV(e * 60, 180, 70), VV(e * 60, 180, -80), VV(e * 330, 180 + u, -40), wing, 256), flat3(&p, VV(e * 60, 184, 50), VV(e * 60, 184, -10), VV(e * 260, 184 + u * 3 / 4, -10), belly, 256);
        } else {
            egg(&p, e * 70, 155, -20, 22, 55, 115, wing, 6, 4);
        }
    }
    flat3(&p, VV(-40, 160, -90), VV(40, 160, -90), VV(0, 170, magpie ? -400 : -240), magpie ? 0x3c6c90 : wing, 256);
    if (magpie) {                               /* and what he has in his beak */
        shiny = true;
        stick(&p, VV(0, 170, 220), VV(0, 232, 210), 40, 14, 0xffd850, 7), ball(&p, 0, 165, 220, 14, 0xc89030);
        shiny = false;
    }
}
static void draw_foe(const struct foedef *d, const struct foe *f, int age)
{
    int32_t x = f->x >> 4, y = f->y >> 4, z = f->z >> 4;
    int yaw = f->yaw;
    struct pose p;
    switch (d->kind) {
    case C_PIGEON: {
        int up = f->state ? 600 - f->t : 0;     /* off he goes */
        if (f->state && up > 200) break;
        draw_bird(x + up * 12, y + up * 14, z + up * 6, f->state ? 10000 : age / 90 * 9000 + (int)(d->x >> 9), !f->state && age % 90 < 20 ? -6000 : 0, f->state ? age * 9000 : 0, 0x9098b0, 0xb0b0c8, 0x747c98, 300, false);
        break;
    }
    case C_HOG:
        p = pose_at(x, y, z, yaw, 0, fsin(age * 2600) >> 6, 330);
        egg(&p, 0, 130, -20, 135, 125, 170, 0x7c5c48, 8, 5), egg(&p, 0, 90, 130, 62, 55, 80, 0xe0b890, 7, 4);
        shiny = true, ball(&p, 0, 105, 212, 18, 0x181820), ball(&p, -34, 128, 178, 11, 0x181820), ball(&p, 34, 128, 178, 11, 0x181820), shiny = false;
        for (int i = 0; i < 16; i++) {
            int a = (i % 6) * 65536 / 6 + (i / 6) * 5000, e = 3500 + (i / 6) * 4800, c = fcos(e), sx = fsin(a) * c >> 14, sy = fsin(e), sz = fcos(a) * c >> 14;
            if (sz > 9000) continue;
            stick(&p, VV(sx * 120 >> 14, 130 + (sy * 110 >> 14), -20 + (sz * 150 >> 14)), VV(sx * 205 >> 14, 130 + (sy * 195 >> 14), -20 + (sz * 240 >> 14)), 26, 0, 0xd8b890, 4);
        }
        break;
    case C_DOG: {
        bool out = f->state;
        int s = out ? 0 : fsin(age * 3200);
        p = pose_at(x, y + (out ? 120 : 0), z, yaw, 0, out ? 16384 : 0, 400);
        egg(&p, 0, 215, -40, 95, 90, 185, 0xc08850, 8, 5), egg(&p, 0, 230, 105, 88, 92, 80, 0xf0e0c8, 7, 4);
        for (int i = 0; i < 4; i++) {
            int e = i & 1 ? 60 : -60, zz = i < 2 ? 100 : -150, w = (i == 0 || i == 3 ? s : -s) * 70 >> 14;
            stick(&p, VV(e, 170, zz), VV(e, 20, zz + w), 34, 30, 0xf0e0c8, 5);
        }
        egg(&p, 0, 370, 190, 92, 86, 88, 0xc08850, 8, 5), egg(&p, 0, 340, 275, 56, 46, 66, 0xf0e0c8, 7, 4), ball(&p, 0, 365, 336, 22, 0x201820);
        for (int e = -1; e <= 1; e += 2) {
            shiny = true, ball(&p, e * 42, 400, 258, 16, out ? 0xffffff : 0x181820), shiny = false;
            egg(&p, e * 96, 350, 180, 24, 74, 44, 0x805030, 6, 4);
        }
        stick(&p, VV(0, 270, -200), VV(out ? 0 : fsin(age * 5000) >> 8, 400, -270), 24, 14, 0xc08850, 5);
        if (out) {
            shiny = true;
            struct pose q = pose_at(x, y + 420, z, age * 700, 0, 0, 256);
            for (int i = 0; i < 4; i++) ball(&q, fsin(i * 16384) * 260 >> 14, 0, fcos(i * 16384) * 260 >> 14, 44, 0xffe860);
            shiny = false;
        }
        break;
    }
    case C_OWL:
        if (f->state && f->t < 330) break;
        draw_bird(x, y + (f->state ? (400 - f->t) * -12 : fsin(age * 1500) >> 8), z, yaw, 0, 1 + age * 2600, 0xb88c60, 0xf0dcb8, 0x906840, 430, false);
        break;
    case C_MAGPIE:
        if (f->state == 3) break;
        draw_bird(x, y, z, yaw, f->state == 1 ? -2600 : f->state == 2 ? -7000 : 0, f->state == 2 ? 0 : 1 + age * (f->state ? 9000 : 3600), 0x2c2c44, 0xf4f4ff, 0x34486c, 620, true);
        if (f->state == 2) {
            struct pose q = pose_at(x, y + 700, z, age * 700, 0, 0, 256);
            shiny = true;
            for (int i = 0; i < 4; i++) ball(&q, fsin(i * 16384) * 300 >> 14, 0, fcos(i * 16384) * 300 >> 14, 48, 0xffe860);
            shiny = false;
        }
        break;
    }
}
static void draw_thing(const struct thing *t, int i, int age)
{
    int32_t x = t->x >> 4, y = (t->y >> 4) + (fsin(age * 900 + i * 7000) >> 9), z = t->z >> 4;
    struct pose p = pose_at(x, y, z, age * 500 + i * 5000, 0, 0, 256);
    switch (t->kind) {
    case T_FISH:
        p.size = 270;
        egg(&p, 0, 0, 20, 34, 62, 116, 0xffb040, 7, 5), flat3(&p, VV(0, 0, -80), VV(0, 80, -170), VV(0, -80, -170), 0xff8c30, 256), flat3(&p, VV(0, 50, 40), VV(0, 100, -30), VV(0, 40, -50), 0xff8c30, 256);
        ball(&p, -26, 18, 88, 15, 0xffffff), ball(&p, 26, 18, 88, 15, 0xffffff);
        break;
    case T_BELL:
        p.size = 460;
        shiny = true, ball(&p, 0, -92, 0, 34, 0xb07820), shiny = false;
        stick(&p, VV(0, -80, 0), VV(0, -50, 0), 130, 112, 0xffe070, 8), stick(&p, VV(0, -50, 0), VV(0, 60, 0), 100, 62, 0xffcc48, 8), stick(&p, VV(0, 60, 0), VV(0, 100, 0), 62, 20, 0xffe070, 8), ball(&p, 0, 112, 0, 24, 0xffcc48);
        break;
    case T_MILK:
        p.size = 330;
        stick(&p, VV(0, -130, 0), VV(0, 40, 0), 70, 70, 0xfafaff, 8), stick(&p, VV(0, 40, 0), VV(0, 110, 0), 70, 34, 0xf0f4ff, 8), stick(&p, VV(0, 110, 0), VV(0, 140, 0), 40, 40, 0x4c90e0, 8);
        break;
    case T_CATNIP:
        p.size = 330;
        for (int k = 0; k < 6; k++)
            egg(&p, fsin(k * 10923) * 70 >> 14, (k % 3) * 60 - 60, fcos(k * 10923) * 70 >> 14, 60, 26, 60, k & 1 ? 0x6cdc70 : 0x48b858, 6, 3);
        ball(&p, 0, 110, 0, 36, 0xc890f0);
        break;
    case T_HOME: {                              /* the way in, with the light on */
        y = (t->y >> 4) - 256;
        p = pose_at(x, y, z, fatan(eye.x - x, eye.z - z) * 0, 0, 0, 256);
        for (int e = -1; e <= 1; e += 2)
            stick(&p, VV(e * 360, 0, 0), VV(e * 360, 700, 0), 60, 60, 0xf0e8f0, 6), ball(&p, e * 360, 740, 0, 90, 0xffd850);
        for (int k = 0; k < 8; k++) {
            int a = k * 4096 - 16384, b = a + 4096;
            stick(&p, VV(360 * fsin(a) >> 14, 700 + (360 * fcos(a) >> 14), 0), VV(360 * fsin(b) >> 14, 700 + (360 * fcos(b) >> 14), 0), 56, 56, k & 1 ? 0xe03c50 : 0xf0e8f0, 6);
        }
        break;
    }
    }
}

/* ---- bits and pieces in the air ---- */
static struct bit { int32_t x, y, z; int16_t vx, vy, vz, life; uint32_t c; int16_t r, g; } bits[160];
static void add_bit(int32_t x, int32_t y, int32_t z, int vx, int vy, int vz, uint32_t c, int r, int g, int life)
{
    static int at;
    bits[at] = (struct bit){ x, y, z, (int16_t)vx, (int16_t)vy, (int16_t)vz, (int16_t)life, c, (int16_t)r, (int16_t)g };
    at = (at + 1) % (int)ARRAY_SIZE(bits);
}
static void burst(int32_t x, int32_t y, int32_t z, int n, int fast, uint32_t c, int r, int g, int life)
{
    for (int i = 0; i < n; i++) {
        int a = fl_rand(65536), v = fast / 2 + fl_rand(fast);
        add_bit(x, y, z, v * fsin(a) >> 14, fl_rand(fast), v * fcos(a) >> 14, c, r, g, life / 2 + fl_rand(life));
    }
}
static void bits_step(void)
{
    for (int i = 0; i < (int)ARRAY_SIZE(bits); i++)
        if (bits[i].life > 0) {
            struct bit *b = &bits[i];
            b->life--, b->x += b->vx, b->y += b->vy, b->z += b->vz, b->vy = (int16_t)(b->vy - b->g);
        }
}

/* ---- the eye ---- */
static struct {
    int32_t fx, fy, fz, dist;                   /* what it looks at, and from how far (1/256) */
    int yaw, hold, step, how, still, age;       /* and how Edwin is moving, for his legs */
    int32_t bx, by, bz; int byaw; bool bfly;
} cam;
static bool in_solid(const struct level *l, const struct world *w, int32_t x, int32_t y, int32_t z)
{
    for (int i = 0; i < l->nbox; i++) {
        const struct box *b = &l->box[i];
        if (b->style == ST_AWNING || b->style == ST_LINE || (b->top - b->bot < P * 3 / 2) || ABS(b->x - x) > b->hx + P * 16 || ABS(b->z - z) > b->hz + P * 16)
            continue;
        struct at m = box_at(b, w->time);
        int32_t dx = x - b->x - m.x, dz = z - b->z - m.z;
        if (over(b, dx, dz, P * 2 / 5) && y < surface(b, dx, dz) + m.y + P / 3 && y > b->bot + m.y - P / 3)
            return true;
    }
    return false;
}
static void bird_place(const struct level *l, const struct world *w, int32_t *x, int32_t *y, int32_t *z)
{
    const struct box *b = &l->box[l->path[w->bird]];
    struct at m = box_at(b, w->time);
    *x = (b->x + m.x + (b->flags & F_RIDGE_Z ? 0 : b->hx * 2 / 3)) >> 4, *z = (b->z + m.z + (b->flags & F_RIDGE_X ? 0 : b->hz * 2 / 3)) >> 4, *y = (b->top + b->rise + m.y) >> 4;
}
static void cam_start(const struct level *l, const struct world *w)
{
    __builtin_memset(&cam, 0, sizeof cam);
    __builtin_memset(bits, 0, sizeof bits);
    cam.fx = w->x >> 4, cam.fy = w->y >> 4, cam.fz = w->z >> 4, cam.yaw = w->yaw, cam.dist = U(10);
    bird_place(l, w, &cam.bx, &cam.by, &cam.bz);
}
static void cam_step(const struct level *l, const struct world *w, int turn, int go)
{
    cam.age++;
    cam.fx += ((w->x >> 4) - cam.fx) / 4, cam.fz += ((w->z >> 4) - cam.fz) / 4;
    int32_t y = w->y >> 4;
    cam.fy += (y - cam.fy) / (w->ground ? 9 : y < cam.fy ? 7 : 26);
    if (turn) {
        cam.yaw = (cam.yaw + turn * 620) & 65535, cam.hold = 150;
    } else if (cam.hold) {
        cam.hold -= go > 0;
    } else if (go) {                            /* it looks along the way, or where he is going */
        int to = w->yaw, slow = 70;
        const struct box *on = w->on >= 0 ? &l->box[w->on] : 0;
        if (l->path[w->at] == w->on || (w->on < 0 && !w->ivy)) {
            const struct box *a = &l->box[l->path[MIN(w->at + 1, l->npath - 1)]];
            if (w->at + 1 < l->npath && (!on || MAX(on->hx, on->hz) < P * 11))
                to = fatan(a->x - w->x, a->z - w->z), slow = 34;
        }
        int d = turn_to(cam.yaw, to);
        if (ABS(d) < 25000)
            cam.yaw = (cam.yaw + MAX(-460, MIN(460, d / slow))) & 65535;
    }
    /* nothing between it and him */
    int32_t want = U(21) / 2;
    for (int k = 3; k <= 14; k++) {
        int32_t d = U(21) / 2 * k / 14, h = 420 + d * 44 / 100;
        if (in_solid(l, w, (cam.fx - (int32_t)((int64_t)d * fsin(cam.yaw) >> 14)) * 16, (cam.fy + h) * 16, (cam.fz - (int32_t)((int64_t)d * fcos(cam.yaw) >> 14)) * 16)) {
            want = U(21) / 2 * (k - 1) / 14;
            break;
        }
    }
    cam.dist += want < cam.dist ? (want - cam.dist) / 3 : (want - cam.dist) / 24;
    /* his legs */
    int fast = fsqrt((int64_t)w->vx * w->vx + (int64_t)w->vz * w->vz);
    cam.still = w->ground && fast < 40 && !go ? cam.still + 1 : 0;
    cam.how = w->done ? CAT_SIT : w->stun ? CAT_DIZZY : w->ivy || w->climb ? CAT_CLIMB : w->pounce ? CAT_POUNCE : !w->ground ? CAT_AIR : fast >= 40 ? CAT_RUN : cam.still > 200 ? CAT_SIT : CAT_STAND;
    cam.step = (cam.step + (cam.how == CAT_CLIMB ? 2600 : fast * 5)) & 65535;
    /* and the magpie, hopping ahead */
    int32_t tx, ty, tz;
    bird_place(l, w, &tx, &ty, &tz);
    int32_t dx = tx - cam.bx, dz = tz - cam.bz;
    int far = fsqrt((int64_t)dx * dx + (int64_t)dz * dz), v = 110;
    cam.bfly = far > 200 || ABS(ty - cam.by) > 300;
    if (cam.bfly) {
        if (far > v) cam.bx += (int32_t)((int64_t)dx * v / far), cam.bz += (int32_t)((int64_t)dz * v / far), cam.byaw = fatan(dx, dz);
        else cam.bx = tx, cam.bz = tz;
        cam.by = toward(cam.by, ty + (far > U(5) ? U(5) : 0), 70);
    } else {
        cam.bx = tx, cam.by = ty, cam.bz = tz, cam.byaw = (cam.byaw + MAX(-600, MIN(600, turn_to(cam.byaw, fatan((w->x >> 4) - tx, (w->z >> 4) - tz))))) & 65535;
    }
    bits_step();
}

/* ---- it all ---- */
static void draw_quads(const struct level *l, const struct world *w)
{
    int wide = fl_w * 9 / 16, tall = fl_h * 9 / 16;
    for (int i = 0; i < npt; i++) {
        const struct part *t = &pt[i];
        struct at m = { 0, 0, 0 };
        if (t->box >= 0) {
            if (l->box[t->box].flags & F_CRUMB) {
                int c = crumb_of(w, t->box);
                if (c > CRUMB_HOLDS + 60) continue;
                if (c > CRUMB_HOLDS) m.y = -(c - CRUMB_HOLDS) * (c - CRUMB_HOLDS) * 80;
                else if (c) m.x = fsin(c * 9000) >> 6;
            }
            struct at b = box_at(&l->box[t->box], w->time);
            m.x = (m.x + b.x) >> 4, m.y = (m.y + b.y) >> 4, m.z = b.z >> 4;
        }
        V c = to_eye(t->mid.x + m.x, t->mid.y + m.y, t->mid.z + m.z);
        if (c.z + t->r < NEAR || c.z - t->r > U(air->far) || (int64_t)(ABS(c.x) - t->r * 5 / 4) * fl_f > (int64_t)MAX(c.z + t->r, 0) * wide || (int64_t)(ABS(c.y) - t->r * 5 / 4) * fl_f > (int64_t)MAX(c.z + t->r, 0) * tall)
            continue;
        int sp = t->spin ? (int)(w->time * (uint32_t)(t->spin + 65536) & 65535) : 0, s = fsin(sp), k = fcos(sp);
        int32_t ex = eye.x - m.x, ey = eye.y - m.y, ez = eye.z - m.z;
        for (int j = t->first; j < t->first + t->n; j++) {
            const struct quad *q = &qd[j];
            V p[4], v[4];
            for (int n = 0; n < 4 - q->tri; n++) {
                p[n] = q->p[n];
                if (sp) {
                    int32_t x = p[n].x - t->mid.x, z = p[n].z - t->mid.z;
                    p[n].x = t->mid.x + (int32_t)(((int64_t)x * k + (int64_t)z * s) >> 14), p[n].z = t->mid.z + (int32_t)(((int64_t)z * k - (int64_t)x * s) >> 14);
                }
            }
            int nx = q->nx, nz = q->nz;
            if (sp) nx = (q->nx * k + q->nz * s) >> 14, nz = (q->nz * k - q->nx * s) >> 14;
            if ((int64_t)nx * (ex - p[0].x) + (int64_t)q->ny * (ey - p[0].y) + (int64_t)nz * (ez - p[0].z) <= 0)
                continue;
            int32_t far = 0;
            for (int n = 0; n < 4 - q->tri; n++)
                v[n] = to_eye(p[n].x + m.x, p[n].y + m.y, p[n].z + m.z), far += v[n].z;
            int f = haze_at(far / (4 - q->tri));
            uint32_t col = f ? mix(q->col, air->fog, f) : q->col;
            tri(&v[0], &v[1], &v[2], col, 256);
            if (!q->tri) tri(&v[0], &v[2], &v[3], col, 256);
        }
    }
}
static void draw_water(const struct level *l, const struct world *w)
{
    int32_t y = l->floor >> 4, c = U(9);
    int32_t ox = eye.x / c * c, oz = eye.z / c * c;
    for (int j = -13; j < 13; j++)
        for (int i = -13; i < 13; i++) {
            int32_t x = ox + i * c, z = oz + j * c;
            V v[4] = { to_eye(x, y, z), to_eye(x + c, y, z), to_eye(x + c, y, z + c), to_eye(x, y, z + c) };
            if (v[0].z < NEAR && v[1].z < NEAR && v[2].z < NEAR && v[3].z < NEAR) continue;
            int s = fsin((int)(w->time * 260) + (int)(hash2(x / c, z / c, 1) & 65535)), f = haze_at((v[0].z + v[2].z) / 2);
            uint32_t col = mix(mix(0x2c6c7c, 0x4c98a0, 128 + (s >> 7)), air->fog, f);
            tri(&v[0], &v[1], &v[2], col, 256), tri(&v[0], &v[2], &v[3], col, 256);
        }
}
static void shade_under(const struct level *l, const struct world *w, int32_t x, int32_t y, int32_t z, int r, int dark)        /* on whatever is underneath */
{
    int32_t h;
    int b = under(l, w, x, y, z, &h);
    if (b < 0 || y - h > 14 * P)
        return;
    struct at m = box_at(&l->box[b], w->time);
    V v[10], c = VV(x >> 4, (h >> 4) + 22, z >> 4);
    for (int i = 0; i < 10; i++) {
        int32_t px = x + r * 16 * (fsin(i * 6554) >> 4) / 1024, pz = z + r * 16 * (fcos(i * 6554) >> 4) / 1024;
        V q = VV(px >> 4, ((surface(&l->box[b], px - l->box[b].x - m.x, pz - l->box[b].z - m.z) + m.y) >> 4) + 22, pz >> 4);
        v[i] = to_eye(q.x, q.y, q.z);
    }
    V k = to_eye(c.x, c.y, c.z);
    for (int i = 0; i < 10; i++)
        tri(&k, &v[i], &v[(i + 1) % 10], 0x100c24, dark);
}
static void draw_world(const struct level *l, const struct world *w)
{
    int age = (int)w->time;
    fl_seed = fl_seed * 5 + 1;
    if (l->zone == 2)
        draw_water(l, w);
    draw_quads(l, w);
    for (int i = 0; i < l->nthing; i++) {
        V c = to_eye(l->thing[i].x >> 4, l->thing[i].y >> 4, l->thing[i].z >> 4);
        if (!got(w, i) && c.z > -U(3) && c.z < U(l->thing[i].kind == T_FISH ? 75 : 130)) draw_thing(&l->thing[i], i, age);
    }
    for (int i = 0; i < l->nfoe; i++) {
        V c = to_eye(w->foe[i].x >> 4, w->foe[i].y >> 4, w->foe[i].z >> 4);
        if (c.z > -U(3) && c.z < U(110)) draw_foe(&l->foe[i], &w->foe[i], age);
    }
    bool boss = l->nfoe && l->foe[l->nfoe - 1].kind == C_MAGPIE;
    if (!w->done && !(boss && w->at >= l->npath - 2))
        draw_bird(cam.bx, cam.by + (cam.bfly ? 60 : 0), cam.bz, cam.byaw, 0, cam.bfly ? 1 + age * 5000 : 0, 0x2c2c44, 0xf4f4ff, 0x34486c, 420, true);
    if (!(w->safe % 8 > 4 && !w->down) && (!w->down || w->events & E_SPLASH || w->y > l->floor))
        draw_edwin(w->x >> 4, w->y >> 4, w->z >> 4, w->done ? cam.yaw + 32768 : w->yaw, cam.how, cam.step, cam.age, w->done && boss);
    /* and what can be seen through */
    shade_under(l, w, w->x, w->y + P / 8, w->z, 250, 130);
    for (int i = 0; i < l->nfoe; i++)
        if (!(l->foe[i].kind == C_PIGEON && w->foe[i].state) && ABS(w->foe[i].x - w->x) < 40 * P && ABS(w->foe[i].z - w->z) < 40 * P)
            shade_under(l, w, w->foe[i].x, w->foe[i].y + P / 8, w->foe[i].z, l->foe[i].kind == C_MAGPIE ? 330 : 220, 110);
    for (int i = 0; i < l->nthing; i++)
        if (l->thing[i].kind == T_HOME) {       /* light, straight up, to be seen from far off */
            int32_t x = l->thing[i].x >> 4, z = l->thing[i].z >> 4, y = l->thing[i].y >> 4;
            for (int k = 0; k < 2; k++) {
                int32_t r = k ? 330 : 200;
                V a = to_eye(x, y - 200, z), b = to_eye(x, y + U(40), z), p = a, q = a, s = b;
                p.x -= r, q.x += r;
                tri(&p, &q, &s, 0xffe090, 44);
            }
        }
    for (int i = 0; i < nsmoke; i++)
        for (int k = 0; k < 4; k++) {
            int t = (age + smoke[i].phase + k * 45) % 180;
            speck(smoke[i].at.x + t * 2 + (fsin(t * 500 + i * 9000) >> 8), smoke[i].at.y + t * 7, smoke[i].at.z, 60 + t, mix(0xe8e0f0, air->fog, 60), (180 - t) / 4);
        }
    for (int i = 0; i < (int)ARRAY_SIZE(bits); i++)
        if (bits[i].life > 0)
            speck(bits[i].x, bits[i].y, bits[i].z, bits[i].r, bits[i].c, MIN(256, 60 + bits[i].life * 10));
    if (l->zone == 3)                           /* it is snowing */
        for (int i = 0; i < 220; i++) {
            uint32_t h = hash2(i, 5, 5);
            int32_t s = U(36), x = (int32_t)(h % (uint32_t)s) + (fsin(age * 200 + i * 999) >> 7), y = (int32_t)((h >> 7) % (uint32_t)s) - age * (14 + i % 9), z = (int32_t)((h >> 13) % (uint32_t)s) + age * 5;
#define WRAP(v, e) ((e) - s / 2 + (((v) - (e)) % s + s) % s)
            int32_t sx = WRAP(x, eye.x), sy = WRAP(y, eye.y), sz = WRAP(z, eye.z);
            if (to_eye(sx, sy, sz).z > U(4)) speck(sx, sy, sz, 16 + i % 3 * 6, 0xffffff, 220);
#undef WRAP
        }
    if (w->mad)
        for (int k = 0; k < 6; k++)
            speck((w->x >> 4) + (fsin(age * 3000 + k * 10923) * 300 >> 14), (w->y >> 4) + 60 + (age * 9 + k * 70) % 420, (w->z >> 4) + (fcos(age * 3000 + k * 10923) * 300 >> 14), 26, k & 1 ? 0x80ff90 : 0xe0a0ff, 200);
}
/* One picture, with the eye where cam is. */
static void scene_draw(const struct level *l, const struct world *w, uint32_t *px, int wide, int high, int stride)
{
    fl_px = px, fl_w = MIN(wide, FL_MAXW), fl_h = MIN(high, FL_MAXH), fl_stride = stride, fl_f = MIN(fl_w * 5 / 6, fl_h * 5 / 4), fl_tris = 0;
    int32_t d = cam.dist;
    int pitch = -2500;
    eye.x = cam.fx - (int32_t)((int64_t)d * fsin(cam.yaw) >> 14), eye.z = cam.fz - (int32_t)((int64_t)d * fcos(cam.yaw) >> 14), eye.y = cam.fy + 420 + d * 44 / 100;
    eye_look(cam.yaw, pitch, 0);
    draw_sky(cam.yaw, pitch);
    if (fl_chip) {
        fl_nv = fl_nb = 0, fl_listing = true;
        draw_world(l, w);
        fl_listing = false;
        if (fl_chip_draw()) return;
    }
    __builtin_memset(fl_z, 0, sizeof fl_z[0] * (size_t)(fl_w * fl_h));
    draw_world(l, w);
}
