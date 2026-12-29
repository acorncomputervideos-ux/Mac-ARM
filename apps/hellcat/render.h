#pragma once
/*
 * Hellcat's picture (original; docs/HELLCAT.md): flat surfaces, each with a
 * texture and its own coloured light, drawn exactly in perspective whichever
 * way one looks, nearest first, over a depth buffer; pictures that stand in
 * the room; specks; haze. Whole numbers only.
 *
 * What a surface looks like in its light is worked out once and kept (the
 * "shelf" below); a passing light has it done again. The program gives the
 * memory: rd_shelf.
 */
#include "apps/hellcat/level.h"
#include "apps/common/sines.h"

enum { RD_MAXW = 512, RD_MAXH = 400, EU = 4096 };      /* EU: the eye's units to the metre */
static uint32_t *rd_px;                 /* where to draw: bytes 0 R G B, as Mac pixels are */
static int rd_w, rd_h, rd_stride, rd_f; /* rd_f: dots across one metre, one metre away */
static uint32_t rd_z[RD_MAXW * RD_MAXH];                /* 2^38 over the distance */
static struct { int32_t x, y, z; int yaw, pitch, roll; int m[3][3]; } cam;    /* right, up, ahead */
static int rd_surfs, rd_builds;         /* of this picture, for the curious */

/* ---- textures: a byte a dot, each with colours of its own ---- */
struct texture { uint8_t dot[TEX * TEX], glow[256]; uint32_t pal[256]; int32_t flags; };        /* as the forge writes them */
static struct texture *rd_tex;
static uint8_t rd_small[TEXTURES][3][(TEX / 2) * (TEX / 2)][3];          /* the same, smaller, for far away: r g b */
static uint8_t rd_smallglow[TEXTURES][3][(TEX / 2) * (TEX / 2)];
static void tex_shrink(int n)
{
    for (int i = 0; i < n; i++) {
        const struct texture *t = &rd_tex[i];
        for (int m = 1; m <= 3; m++) {
            int s = TEX >> m, k = 1 << m;
            for (int y = 0; y < s; y++)
                for (int x = 0; x < s; x++) {
                    int c[3] = { 0, 0, 0 }, g = 0;
                    for (int b = 0; b < k; b++)
                        for (int a = 0; a < k; a++) {
                            int d = t->dot[(y * k + b) * TEX + x * k + a];
                            uint32_t p = t->pal[d];
                            c[0] += (int)(p >> 16 & 255), c[1] += (int)(p >> 8 & 255), c[2] += (int)(p & 255), g += t->glow[d];
                        }
                    for (int j = 0; j < 3; j++)
                        rd_small[i][m - 1][y * s + x][j] = (uint8_t)(c[j] >> (2 * m));
                    rd_smallglow[i][m - 1][y * s + x] = (uint8_t)(g * 2 >= k * k);
                }
        }
    }
}

/* ---- lights that come and go ---- */
struct glow { int32_t x, y, z; int r; int c[3]; };      /* r: how far it reaches, 1/256 m; c: 128 for once */
enum { GLOWS = 24 };
static struct glow glows[GLOWS];
static int nglow;
static void light_add(int32_t x, int32_t y, int32_t z, int r, int cr, int cg, int cb)
{
    if (nglow < GLOWS)
        glows[nglow++] = (struct glow){ x, y, z, r, { cr, cg, cb } };
}

/* ---- the surfaces, and the shelf ---- */
struct drawn {                          /* what is known of a surface besides what is in the file */
    struct surf s;
    int32_t d;                          /* n . corner, in 1/256 m */
    int32_t c[3], r;                    /* a ball round it */
    int32_t dy;                         /* how far it has been moved up */
    int mover;                          /* -1, or whose it is */
    uint8_t flat[3];                    /* a mover's light: one colour */
    uint8_t mip, lit;                   /* as kept: how small; lit by a passing light */
    uint32_t at;                        /* where on the shelf, + 1; 0: not there */
    uint32_t stamp;                     /* when last built */
};
static struct drawn rd_s[SURFS + MOVERS * 6];
static int rd_n;
static const uint8_t *rd_lux;
static uint32_t *rd_shelf;
static uint32_t rd_shelf_n, rd_shelf_at;                /* dots; it goes round and round */
static struct { int s; uint32_t at, n; } rd_held[4096]; /* what is where, oldest first, in a ring */
static uint32_t rd_h0, rd_h1;

static uint32_t shelf_take(int s, uint32_t n)
{
    if (rd_shelf_at + n > rd_shelf_n) {
        while (rd_h0 != rd_h1 && rd_held[rd_h0 & 4095].at >= rd_shelf_at) {     /* the end of it is left empty */
            struct drawn *o = &rd_s[rd_held[rd_h0 & 4095].s];
            if (o->at == rd_held[rd_h0 & 4095].at + 1)
                o->at = 0;
            rd_h0++;
        }
        rd_shelf_at = 0;
    }
    while (rd_h0 != rd_h1) {
        uint32_t a = rd_held[rd_h0 & 4095].at, e = a + rd_held[rd_h0 & 4095].n;
        if ((a >= rd_shelf_at + n || e <= rd_shelf_at) && rd_h1 - rd_h0 < 4000)
            break;
        struct drawn *o = &rd_s[rd_held[rd_h0 & 4095].s];
        if (o->at == a + 1)
            o->at = 0;
        rd_h0++;
    }
    rd_held[rd_h1 & 4095].s = s, rd_held[rd_h1 & 4095].at = rd_shelf_at, rd_held[rd_h1 & 4095].n = n;
    rd_h1++;
    uint32_t at = rd_shelf_at;
    rd_shelf_at += n;
    return at;
}
static void shelf_clear(void)
{
    rd_h0 = rd_h1 = rd_shelf_at = 0;
    for (int i = 0; i < rd_n; i++)
        rd_s[i].at = 0, rd_s[i].lit = 0;
}

static void surf_know(struct drawn *d)
{
    const struct surf *s = &d->s;
    const int16_t *n = face_n[s->face];
    d->d = (n[0] * s->v[0][0] + n[1] * s->v[0][1] + n[2] * s->v[0][2]) >> 14;
    int lo[3] = { 1 << 20, 1 << 20, 1 << 20 }, hi[3] = { -(1 << 20), -(1 << 20), -(1 << 20) };
    for (int i = 0; i < s->n; i++)
        for (int k = 0; k < 3; k++)
            lo[k] = MIN(lo[k], s->v[i][k]), hi[k] = MAX(hi[k], s->v[i][k]);
    int64_t q = 0;
    for (int k = 0; k < 3; k++)
        d->c[k] = (lo[k] + hi[k]) / 2, q += (int64_t)(hi[k] - lo[k]) * (hi[k] - lo[k]);
    d->r = fsqrt(q) / 2 + 2;
}
static const uint8_t *air_at(const struct place *p, int32_t x, int32_t y, int32_t z)    /* the light there */
{
    static const uint8_t none[3] = { 40, 40, 40 };
    int a = x >> 8, b = y >> 9, c = z >> 8;
    return a < 0 || b < 0 || c < 0 || a >= MX || b >= MY / 4 || c >= MZ ? none : p->air[(b * MZ + c) * MX + a];
}
/* Everything there is to draw of a place: what is in the file, and the six sides of each thing that moves. */
static void place_use(const struct place *p, const uint8_t *lux)
{
    rd_lux = lux, rd_n = p->nsurf;
    for (int i = 0; i < rd_n; i++) {
        rd_s[i] = (struct drawn){ .s = p->surf[i], .mover = -1 };
        surf_know(&rd_s[i]);
    }
    for (int m = 0; m < p->nmover; m++) {
        const struct mover *q = &p->mover[m];
        const int lo[3] = { q->x0, q->y0, q->z0 }, hi[3] = { q->x1, q->y1, q->z1 };
        for (int f = 0; f < 6; f++) {
            struct drawn *d = &rd_s[rd_n++];
            *d = (struct drawn){ .mover = m };
            struct surf *s = &d->s;
            int size[2] = { 0, 0 };
            s->n = 4, s->face = (uint8_t)f, s->tex = q->tex, s->lw = s->lh = 2;
            for (int k = 0; k < 3; k++) {
                int u = face_u[f][k], v = face_v[f][k], n = face_n[f][k], len = hi[k] - lo[k];
                int a = n ? (n > 0 ? hi[k] : lo[k]) : (u + v > 0 ? lo[k] : hi[k]);
                for (int c = 0; c < 4; c++)
                    s->v[c][k] = (int16_t)(a + (u && (c == 1 || c == 2) ? (u > 0 ? len : -len) : 0) + (v && c >= 2 ? (v > 0 ? len : -len) : 0));
                if (u) size[0] = len;
                if (v) size[1] = len;
            }
            s->w = (int16_t)(size[0] / 8), s->h = (int16_t)(size[1] / 8);
            s->lw = (uint8_t)((s->w + 15) / 16 + 1), s->lh = (uint8_t)((s->h + 15) / 16 + 1);
            if (q->kind == MV_SECRET) {         /* as the wall beside it, or it gives itself away */
                int uu = f == F_E ? s->v[0][2] : f == F_W ? -s->v[0][2] : f == F_N ? -s->v[0][0] : s->v[0][0];
                s->tu = (uint8_t)((uu / 8) & 63), s->tv = (uint8_t)((-s->v[0][1] / 8) & 63);
            }
            surf_know(d);
            const uint8_t *l = air_at(p, d->c[0] + face_n[f][0] / 64, d->c[1] + face_n[f][1] / 100, d->c[2] + face_n[f][2] / 64);
            for (int k = 0; k < 3; k++) d->flat[k] = l[k];
        }
    }
    shelf_clear();
}

/* The dots of a surface in its light. */
static void surf_build(int i, int mip, bool lit)
{
    struct drawn *d = &rd_s[i];
    const struct surf *s = &d->s;
    const struct texture *t = &rd_tex[s->tex];
    int w = MAX((s->w + (1 << mip) - 1) >> mip, 1), h = MAX((s->h + (1 << mip) - 1) >> mip, 1);
    static int grid[24 * 24][3];
    int lw = s->lw, lh = s->lh;
    const uint8_t *lx = rd_lux + s->lux;
    rd_builds++;
    for (int k = 0; k < lw * lh; k++)
        for (int c = 0; c < 3; c++)
            grid[k][c] = d->mover >= 0 ? d->flat[c] : lx[k * 3 + c];
    if (lit)
        for (int g = 0; g < nglow; g++) {
            const struct glow *q = &glows[g];
            const int16_t *n = face_n[s->face], *u = face_u[s->face], *v = face_v[s->face];
            int dx = q->x - s->v[0][0], dy = q->y - s->v[0][1] - d->dy, dz = q->z - s->v[0][2];
            int away = (int)(((int64_t)dx * n[0] + (int64_t)dy * n[1] + (int64_t)dz * n[2]) >> 14);
            if (away <= 0 || away >= q->r)
                continue;
            int gu = (int)(((int64_t)dx * u[0] + (int64_t)dy * u[1] + (int64_t)dz * u[2]) >> 14), gv = (int)(((int64_t)dx * v[0] + (int64_t)dy * v[1] + (int64_t)dz * v[2]) >> 14);
            int64_t rr = (int64_t)q->r * q->r;
            for (int y = 0; y < lh; y++)
                for (int x = 0; x < lw; x++) {
                    int64_t a = x * HALF - gu, b = y * HALF - gv, dd = a * a + b * b + (int64_t)away * away;
                    if (dd >= rr)
                        continue;
                    int f = (int)((rr - dd) * 256 / rr);
                    f = f * f >> 8;
                    for (int c = 0; c < 3; c++)
                        grid[y * lw + x][c] += q->c[c] * f >> 8;
                }
        }
    uint32_t at = shelf_take(i, (uint32_t)(w * h));
    d->at = at + 1, d->mip = (uint8_t)mip, d->lit = lit;
    int step = 16 >> mip, sh = 4 - mip, mask = (TEX >> mip) - 1, tu = s->tu >> mip, tv = s->tv >> mip;
    const uint8_t (*sm)[3] = mip ? (const uint8_t (*)[3])rd_small[s->tex][mip - 1] : 0;
    const uint8_t *sg = mip ? rd_smallglow[s->tex][mip - 1] : 0;
    for (int y = 0; y < h; y++) {
        uint32_t *o = rd_shelf + at + y * w;
        int gy = MIN(y >> sh, lh - 2), fy = y - (gy << sh), ty = (y + tv) & mask;
        gy = MAX(gy, 0);
        for (int bx = 0, gx = 0; bx < w; bx += step, gx++) {
            int a[3], da[3], g0 = MIN(gx, MAX(lw - 2, 0)), over = (gx - g0) * step;
            for (int c = 0; c < 3; c++) {
                const int *p = &grid[gy * lw + g0][c], *q = lw > 1 ? p + 3 : p, *r = lh > 1 ? p + 3 * lw : p, *e = r + (q - p);
                int l = *p * step + (*r - *p) * fy, k = *q * step + (*e - *q) * fy;     /* at the left and the right of this block */
                da[c] = (k - l) * 256 / (step * step);
                a[c] = l * 256 / step + over * da[c];
            }
            int n = MIN(step, w - bx);
            uint32_t *to = o + bx;
            if (!mip) {
                const uint8_t *row = t->dot + ty * TEX;
                for (int k = 0; k < n; k++) {
                    int c = row[(bx + k + tu) & mask];
                    uint32_t p = t->pal[c];
                    if (!t->glow[c]) {
                        uint32_t r = (p >> 16 & 255) * (uint32_t)a[0] >> 15, g = (p >> 8 & 255) * (uint32_t)a[1] >> 15, b = (p & 255) * (uint32_t)a[2] >> 15;
                        p = MIN(r, 255u) << 16 | MIN(g, 255u) << 8 | MIN(b, 255u);
                    }
                    to[k] = __builtin_bswap32(p);
                    a[0] += da[0], a[1] += da[1], a[2] += da[2];
                }
            } else {
                int s0 = ty * (mask + 1);
                for (int k = 0; k < n; k++) {
                    const uint8_t *q = sm[s0 + ((bx + k + tu) & mask)];
                    uint32_t r = q[0], g = q[1], b = q[2];
                    if (!sg[s0 + ((bx + k + tu) & mask)])
                        r = MIN(r * (uint32_t)a[0] >> 15, 255u), g = MIN(g * (uint32_t)a[1] >> 15, 255u), b = MIN(b * (uint32_t)a[2] >> 15, 255u);
                    to[k] = __builtin_bswap32(r << 16 | g << 8 | b);
                    a[0] += da[0], a[1] += da[1], a[2] += da[2];
                }
            }
        }
    }
}

/* ---- the eye ---- */
static void cam_set(int32_t x, int32_t y, int32_t z, int yaw, int pitch, int roll)
{
    int sy = fsin(yaw), cy = fcos(yaw), sp = fsin(pitch), cp = fcos(pitch), sr = fsin(roll), cr = fcos(roll);
    int f[3] = { sy * cp >> 14, sp, cy * cp >> 14 }, r[3] = { cy, 0, -sy }, u[3] = { -(sy * sp >> 14), cp, -(cy * sp >> 14) };
    cam.x = x, cam.y = y, cam.z = z, cam.yaw = yaw, cam.pitch = pitch, cam.roll = roll;
    for (int i = 0; i < 3; i++) {
        cam.m[0][i] = (r[i] * cr - u[i] * sr) >> 14;
        cam.m[1][i] = (u[i] * cr + r[i] * sr) >> 14;
        cam.m[2][i] = f[i];
    }
}
struct ev { int32_t x, y, z; };
static struct ev cam_see(int32_t x, int32_t y, int32_t z)       /* from 1/256 m to the eye's units */
{
    int64_t dx = x - cam.x, dy = y - cam.y, dz = z - cam.z;
    return (struct ev){ (int32_t)((dx * cam.m[0][0] + dy * cam.m[0][1] + dz * cam.m[0][2]) >> 10),
                        (int32_t)((dx * cam.m[1][0] + dy * cam.m[1][1] + dz * cam.m[1][2]) >> 10),
                        (int32_t)((dx * cam.m[2][0] + dy * cam.m[2][1] + dz * cam.m[2][2]) >> 10) };
}

/* ---- a flat shape, cut to the picture, and its rows ---- */
enum { RD_NEAR = EU / 24, RD_PTS = 12 };
static int32_t row_a[RD_MAXH], row_b[RD_MAXH];
static int64_t plane_of(const struct ev *p, int k)      /* above 0: inside */
{
    switch (k) {
    case 0: return p->z - RD_NEAR;
    case 1: return (int64_t)p->z * rd_w + (int64_t)p->x * 2 * rd_f;
    case 2: return (int64_t)p->z * rd_w - (int64_t)p->x * 2 * rd_f;
    case 3: return (int64_t)p->z * rd_h + (int64_t)p->y * 2 * rd_f;
    default: return (int64_t)p->z * rd_h - (int64_t)p->y * 2 * rd_f;
    }
}
static int cut(struct ev *p, int n)
{
    struct ev o[RD_PTS];
    for (int k = 0; k < 5; k++) {
        int64_t e[RD_PTS];
        int out = 0, m = 0;
        for (int i = 0; i < n; i++)
            e[i] = plane_of(&p[i], k), out += e[i] < 0;
        if (out == n)
            return 0;
        if (!out)
            continue;
        for (int i = 0; i < n && m < RD_PTS - 1; i++) {
            int j = i + 1 == n ? 0 : i + 1;
            if (e[i] >= 0)
                o[m++] = p[i];
            if ((e[i] >= 0) != (e[j] >= 0)) {
                const struct ev *a = e[i] >= 0 ? &p[i] : &p[j], *b = e[i] >= 0 ? &p[j] : &p[i];         /* the same from both sides */
                int64_t ea = MAX(e[i], e[j]), eb = -MIN(e[i], e[j]);
                while (ea + eb > (int64_t)1 << 40)
                    ea >>= 1, eb >>= 1;
                int64_t t = ea + eb ? ea * 1048576 / (ea + eb) : 0;
                o[m++] = (struct ev){ (int32_t)(a->x + ((b->x - (int64_t)a->x) * t >> 20)), (int32_t)(a->y + ((b->y - (int64_t)a->y) * t >> 20)), (int32_t)(a->z + ((b->z - (int64_t)a->z) * t >> 20)) };
            }
        }
        n = m;
        for (int i = 0; i < n; i++)
            p[i] = o[i];
        if (n < 3)
            return 0;
    }
    return n;
}
/* The rows from *top to *end; each from row_a up to row_b. */
static bool rows_of(const struct ev *p, int n, int *top, int *end)
{
    int64_t sx[RD_PTS], sy[RD_PTS], lo = INT64_MAX, hi = INT64_MIN;
    for (int i = 0; i < n; i++) {
        int32_t z = MAX(p[i].z, 1);
        sx[i] = (int64_t)rd_w * 32768 + (int64_t)p[i].x * rd_f * 65536 / z;
        sy[i] = (int64_t)rd_h * 32768 - (int64_t)p[i].y * rd_f * 65536 / z;
        lo = MIN(lo, sy[i]), hi = MAX(hi, sy[i]);
    }
    int y0 = (int)MAX((lo + 32767) >> 16, (int64_t)0), y1 = (int)MIN((hi + 32767) >> 16, (int64_t)rd_h);
    if (y0 >= y1)
        return false;
    for (int y = y0; y < y1; y++)
        row_a[y] = rd_w, row_b[y] = 0;
    for (int i = 0; i < n; i++) {
        int j = i + 1 == n ? 0 : i + 1, a = sy[i] < sy[j] || (sy[i] == sy[j] && sx[i] < sx[j]) ? i : j, b = a == i ? j : i;
        int ya = (int)MAX((sy[a] + 32767) >> 16, (int64_t)y0), yb = (int)MIN((sy[b] + 32767) >> 16, (int64_t)y1);
        if (ya >= yb)
            continue;
        int64_t dy = sy[b] - sy[a], st = (sx[b] - sx[a]) * 65536 / dy, x = sx[a] + (((int64_t)ya * 65536 + 32768 - sy[a]) * st >> 16);
        for (int y = ya; y < yb; y++, x += st) {
            int v = (int)MIN(MAX((x + 32767) >> 16, (int64_t)0), (int64_t)rd_w);
            row_a[y] = MIN(row_a[y], v), row_b[y] = MAX(row_b[y], v);
        }
    }
    *top = y0, *end = y1;
    return true;
}

static uint32_t rd_now;                 /* ticks: for what flows */
static const uint32_t *rd_sky;          /* 512 x 256 dots, all the way round, as Mac pixels */
enum { SKYW = 512, SKYH = 256 };
static void sky_rows(int y0, int y1)
{
    for (int y = y0; y < y1; y++) {
        int up = cam.pitch + fatan((rd_h / 2 - y), rd_f), v;
        up = (int16_t)(uint16_t)up;
        v = MIN(MAX(SKYH - 40 - up / 64, 0), SKYH - 1);
        const uint32_t *row = rd_sky + v * SKYW;
        uint32_t *px = rd_px + y * rd_stride, *z = rd_z + y * rd_w;
        for (int x = row_a[y]; x < row_b[y];) {
            int e = MIN((x | 15) + 1, row_b[y]);
            int a0 = cam.yaw + (int16_t)(uint16_t)fatan(x - rd_w / 2, rd_f), a1 = cam.yaw + (int16_t)(uint16_t)fatan(e - rd_w / 2, rd_f);
            int u = a0 * 2, du = (a1 - a0) * 2 / (e - x);       /* 512 dots to the turn, in 1/256 */
            for (; x < e; x++, u += du)
                if (z[x] < 2)
                    z[x] = 1, px[x] = row[(u >> 8) & (SKYW - 1)];
        }
    }
}

struct slope { int64_t z, zx, zy, u, ux, uy, v, vx, vy; };      /* of 1/z, u/z and v/z, over the picture */
static void draw_rows(const struct slope *g, int y0, int y1, const uint32_t *dots, int w, int h, int mip)
{
    int um = (w << 16) - 1, vm = (h << 16) - 1;
    for (int y = y0; y < y1; y++) {
        int x = row_a[y], e = row_b[y];
        if (x >= e)
            continue;
        int64_t zi = g->z + y * g->zy + x * g->zx, uz = g->u + y * g->uy + x * g->ux, vz = g->v + y * g->vy + x * g->vx;
        uint32_t *px = rd_px + y * rd_stride + x, *zb = rd_z + y * rd_w + x;
        int64_t zz = ((int64_t)1 << 62) / MAX(zi, (int64_t)1 << 20);
        int u = (int)MIN(MAX(((int64_t)((__int128)uz * zz >> 39)) >> mip, (int64_t)0), (int64_t)um), v = (int)MIN(MAX(((int64_t)((__int128)vz * zz >> 39)) >> mip, (int64_t)0), (int64_t)vm);
        while (x < e) {
            int n = MIN(16, e - x);
            int64_t z2 = zi + n * g->zx;
            uz += n * g->ux, vz += n * g->vx;
            /* hidden all along? then nothing is worked out but the depths */
            zz = ((int64_t)1 << 62) / MAX(z2, (int64_t)1 << 20);
            int u2 = (int)MIN(MAX(((int64_t)((__int128)uz * zz >> 39)) >> mip, (int64_t)0), (int64_t)um), v2 = (int)MIN(MAX(((int64_t)((__int128)vz * zz >> 39)) >> mip, (int64_t)0), (int64_t)vm);
            int du = (u2 - u) / n, dv = (v2 - v) / n;
            for (int k = 0; k < n; k++, zi += g->zx) {
                uint32_t d = (uint32_t)(zi >> 6);
                if (d > zb[k]) {
                    zb[k] = d;
                    px[k] = dots[(v >> 16) * w + (u >> 16)];
                }
                u += du, v += dv;
            }
            x += n, px += n, zb += n, zi = z2, u = u2, v = v2;
        }
    }
}
static void draw_flowing(const struct slope *g, int y0, int y1, const struct texture *t, int tu, int tv, bool thick)
{
    static uint32_t dots[256];
    for (int i = 0; i < 256; i++)
        dots[i] = __builtin_bswap32(t->pal[i]);
    int sway = (int)rd_now * (thick ? 160 : 420);
    for (int y = y0; y < y1; y++) {
        int x = row_a[y], e = row_b[y];
        int64_t zi = g->z + y * g->zy + x * g->zx, uz = g->u + y * g->uy + x * g->ux, vz = g->v + y * g->vy + x * g->vx;
        uint32_t *px = rd_px + y * rd_stride + x, *zb = rd_z + y * rd_w + x;
        while (x < e) {
            int n = MIN(16, e - x);
            int64_t zz = ((int64_t)1 << 62) / MAX(zi, (int64_t)1 << 20), z2 = zi + n * g->zx;
            int u = (int)((int64_t)((__int128)uz * zz >> 39)), v = (int)((int64_t)((__int128)vz * zz >> 39));
            uz += n * g->ux, vz += n * g->vx;
            zz = ((int64_t)1 << 62) / MAX(z2, (int64_t)1 << 20);
            int u2 = (int)((int64_t)((__int128)uz * zz >> 39)), v2 = (int)((int64_t)((__int128)vz * zz >> 39));
            u += (tu << 16) + fsin((v >> 7) + sway) * 12, v += (tv << 16) + fsin((u >> 7) + sway + 9000) * 12;
            u2 += (tu << 16) + fsin((v2 >> 7) + sway) * 12, v2 += (tv << 16) + fsin((u2 >> 7) + sway + 9000) * 12;
            int du = (u2 - u) / n, dv = (v2 - v) / n;
            for (int k = 0; k < n; k++, zi += g->zx) {
                uint32_t d = (uint32_t)(zi >> 6);
                if (d > zb[k]) {
                    zb[k] = d;
                    px[k] = dots[t->dot[((v >> 16) & 63) * TEX + ((u >> 16) & 63)]];
                }
                u += du, v += dv;
            }
            x += n, px += n, zb += n, zi = z2;
        }
    }
}
static bool rows_seen(const struct slope *g, int y0, int y1)            /* is any of it in front? */
{
    for (int y = y0; y < y1; y++) {
        const uint32_t *zb = rd_z + y * rd_w;
        int64_t zi = g->z + y * g->zy + row_a[y] * g->zx;
        for (int x = row_a[y]; x < row_b[y]; x++, zi += g->zx)
            if ((uint32_t)(zi >> 6) > zb[x])
                return true;
    }
    return false;
}

static int32_t rd_far;                  /* 1/256 m: nothing is drawn beyond; the haze hides it */
static void draw_surf(int i)
{
    struct drawn *d = &rd_s[i];
    const struct surf *s = &d->s;
    struct ev p[RD_PTS];
    for (int k = 0; k < s->n; k++)
        p[k] = cam_see(s->v[k][0], s->v[k][1] + d->dy, s->v[k][2]);
    struct ev o = s->n == 3 ? cam_see(s->v[3][0], s->v[3][1] + d->dy, s->v[3][2]) : p[0];      /* where the picture begins */
    int near = 1 << 30, n = s->n;
    for (int k = 0; k < n; k++)
        near = MIN(near, p[k].z);
    int y0, y1;
    if (!(n = cut(p, n)) || !rows_of(p, n, &y0, &y1))
        return;
    rd_surfs++;
    const struct texture *t = &rd_tex[s->tex];
    if (t->flags & TF_SKY) {
        sky_rows(y0, y1);
        return;
    }
    const int16_t *fn = face_n[s->face], *fu = face_u[s->face], *fv = face_v[s->face];
    int64_t nn[3], uu[3], vv[3];
    for (int k = 0; k < 3; k++) {
        nn[k] = (fn[0] * (int64_t)cam.m[k][0] + fn[1] * (int64_t)cam.m[k][1] + fn[2] * (int64_t)cam.m[k][2]) >> 14;
        uu[k] = (fu[0] * (int64_t)cam.m[k][0] + fu[1] * (int64_t)cam.m[k][1] + fu[2] * (int64_t)cam.m[k][2]) >> 14;
        vv[k] = (fv[0] * (int64_t)cam.m[k][0] + fv[1] * (int64_t)cam.m[k][1] + fv[2] * (int64_t)cam.m[k][2]) >> 14;
    }
    int64_t dd = nn[0] * o.x + nn[1] * o.y + nn[2] * o.z;       /* below 0: we are in front of it */
    if (dd > -16384 * 12)
        return;
    /* 1/z = n.ray / d; scaled by 2^44 */
    struct slope g;
    int64_t den = dd * rd_f;
    g.zx = (nn[0] * ((int64_t)1 << 44)) / den, g.zy = -((nn[1] * ((int64_t)1 << 44)) / den);
    int64_t z0 = (nn[2] * ((int64_t)1 << 44)) / dd;                            /* in the middle */
    g.z = z0 - g.zx * (rd_w / 2) - g.zy * (rd_h / 2) + (g.zx + g.zy) / 2;
    int64_t au = -(uu[0] * o.x + uu[1] * o.y + uu[2] * o.z), av = -(vv[0] * o.x + vv[1] * o.y + vv[2] * o.z);
    int64_t ux = (uu[0] * ((int64_t)1 << 16)) / rd_f, uy = -((uu[1] * ((int64_t)1 << 16)) / rd_f), vx = (vv[0] * ((int64_t)1 << 16)) / rd_f, vy = -((vv[1] * ((int64_t)1 << 16)) / rd_f);
    g.ux = ux + (int64_t)((__int128)au * g.zx >> 28), g.uy = uy + (int64_t)((__int128)au * g.zy >> 28);
    g.vx = vx + (int64_t)((__int128)av * g.zx >> 28), g.vy = vy + (int64_t)((__int128)av * g.zy >> 28);
    g.u = (uu[2] * ((int64_t)1 << 16)) + (int64_t)((__int128)au * z0 >> 28) - g.ux * (rd_w / 2) - g.uy * (rd_h / 2) + (g.ux + g.uy) / 2;
    g.v = (vv[2] * ((int64_t)1 << 16)) + (int64_t)((__int128)av * z0 >> 28) - g.vx * (rd_w / 2) - g.vy * (rd_h / 2) + (g.vx + g.vy) / 2;
    if (!rows_seen(&g, y0, y1))
        return;
    if (t->flags & TF_LIQUID) {
        draw_flowing(&g, y0, y1, t, s->tu, s->tv, t->flags & TF_GLOW);
        return;
    }
    /* how small: when a dot of the texture is much less than one of the picture's */
    near = MAX(near, RD_NEAR);
    int per = near * 32 / (EU / 16) / MAX(rd_f, 1), mip = per > 88 ? 3 : per > 44 ? 2 : per > 22 ? 1 : 0;     /* sixteenths of a dot */
    bool lit = false;
    for (int k = 0; k < nglow && !lit; k++) {
        const struct glow *q = &glows[k];
        int64_t dx = q->x - d->c[0], dy = q->y - d->c[1] - d->dy, dz = q->z - d->c[2], r = q->r + d->r;
        int64_t away = ((q->x * (int64_t)fn[0] + (q->y - (int64_t)d->dy) * fn[1] + q->z * (int64_t)fn[2]) >> 14) - d->d;
        lit = away > 0 && away < q->r && dx * dx + dy * dy + dz * dz < r * r;
    }
    if (!d->at || d->mip != mip || lit || d->lit)
        surf_build(i, mip, lit);
    draw_rows(&g, y0, y1, rd_shelf + d->at - 1, MAX((s->w + (1 << mip) - 1) >> mip, 1), MAX((s->h + (1 << mip) - 1) >> mip, 1), mip);
}

/* Everything that stands still, nearest first. */
static void draw_place(void)
{
    static struct { int32_t z; int16_t i; } list[SURFS + MOVERS * 6], tmp[SURFS + MOVERS * 6];
    static int count[1025];
    int n = 0;
    memset(rd_z, 0, (size_t)(rd_w * rd_h) * 4);
    rd_surfs = rd_builds = 0;
    /* the four sides of what is seen, as directions */
    int64_t side[4][3];
    int len[4];
    for (int k = 0; k < 4; k++) {
        int half = k < 2 ? rd_w / 2 : rd_h / 2, sgn = k & 1 ? -1 : 1;
        const int *a = cam.m[k < 2 ? 0 : 1];
        for (int j = 0; j < 3; j++)
            side[k][j] = cam.m[2][j] * (int64_t)half + sgn * (int64_t)a[j] * rd_f;
        len[k] = fsqrt((int64_t)half * half + (int64_t)rd_f * rd_f) + 1;
    }
    for (int i = 0; i < rd_n; i++) {
        const struct drawn *d = &rd_s[i];
        const int16_t *fn = face_n[d->s.face];
        int64_t e = (((int64_t)cam.x * fn[0] + (int64_t)(cam.y - d->dy) * fn[1] + (int64_t)cam.z * fn[2]) >> 14) - d->d;
        if (e <= 0)
            continue;
        int64_t dx = d->c[0] - cam.x, dy = d->c[1] + d->dy - cam.y, dz = d->c[2] - cam.z;
        int64_t ahead = (dx * cam.m[2][0] + dy * cam.m[2][1] + dz * cam.m[2][2]) >> 14;
        if (ahead < -d->r || ahead - d->r > rd_far)
            continue;
        bool in = true;
        for (int k = 0; k < 4 && in; k++)
            in = ((dx * side[k][0] + dy * side[k][1] + dz * side[k][2]) >> 14) >= -(int64_t)d->r * len[k];
        if (!in)
            continue;
        int64_t q = MAX(e, (int64_t)fsqrt(dx * dx + dy * dy + dz * dz) - d->r * 3 / 4);
        list[n].z = (int32_t)q, list[n++].i = (int16_t)i;
    }
    memset(count, 0, sizeof count);
    for (int i = 0; i < n; i++)
        list[i].z = MIN(list[i].z >> 5, 1023), count[list[i].z + 1]++;
    for (int i = 0; i < 1024; i++)
        count[i + 1] += count[i];
    for (int i = 0; i < n; i++)
        tmp[count[list[i].z]++] = list[i];
    for (int i = 0; i < n; i++)
        draw_surf(tmp[i].i);
}

/* ---- pictures that stand in the room ---- */
static const uint8_t *rd_dots;          /* all the pictures' */
static const struct sprite *rd_sprites;
static uint32_t rd_ramp[256];           /* the colour of each byte */
static uint8_t rd_shine[32];            /* ramps that need no light */
/* light: 128 for once; size: of 256; solid: of 256 how much hides what is behind; tint: 0 or a colour it is half of */
static void draw_sprite(int id, int32_t x, int32_t y, int32_t z, bool flip, const int light[3], int size, int solid, uint32_t tint)
{
    const struct sprite *s = &rd_sprites[id];
    struct ev p = cam_see(x, y, z);
    if (p.z < EU / 5 || p.z > (int64_t)rd_far * 16 || !s->w)
        return;
    int64_t one = (int64_t)rd_f * EU * size * 256 / 48 / p.z;           /* one of its dots on the picture, in 1/65536: 48 to the metre */
    int64_t cx = (int64_t)rd_w * 32768 + (int64_t)p.x * rd_f * 65536 / p.z, cy = (int64_t)rd_h * 32768 - (int64_t)p.y * rd_f * 65536 / p.z;
    int64_t left = cx - (flip ? s->w - s->ox : s->ox) * one, top = cy - s->oy * one;
    int x0 = (int)MAX((left + 32767) >> 16, (int64_t)0), x1 = (int)MIN((left + s->w * one + 32767) >> 16, (int64_t)rd_w);
    int y0 = (int)MAX((top + 32767) >> 16, (int64_t)0), y1 = (int)MIN((top + s->h * one + 32767) >> 16, (int64_t)rd_h);
    if (x0 >= x1 || y0 >= y1 || one < 64)
        return;
    uint32_t pal[256];
    for (int c = 8; c < 256; c++) {
        uint32_t v = rd_ramp[c], r = v >> 16 & 255, g = v >> 8 & 255, b = v & 255;
        if (!rd_shine[c >> 3])
            r = r * (uint32_t)light[0] >> 7, g = g * (uint32_t)light[1] >> 7, b = b * (uint32_t)light[2] >> 7;
        if (tint)
            r = (r + (tint >> 16 & 255)) / 2, g = (g + (tint >> 8 & 255)) / 2, b = (b + (tint & 255)) / 2;
        pal[c] = __builtin_bswap32(MIN(r, 255u) << 16 | MIN(g, 255u) << 8 | MIN(b, 255u));
    }
    int64_t back = ((int64_t)1 << 32) / one;                    /* the picture's dots in one of ours, 16.16 */
    uint32_t d = (uint32_t)(((int64_t)1 << 38) / p.z);
    const uint8_t *dots = rd_dots + s->at;
    int64_t u0 = ((((int64_t)x0 << 16) + 32768 - left) * back) >> 16;
    for (int yy = y0; yy < y1; yy++) {
        int v = (int)((((((int64_t)yy << 16) + 32768 - top) * back) >> 16) >> 16);
        const uint8_t *row = dots + MIN(MAX(v, 0), s->h - 1) * s->w;
        uint32_t *px = rd_px + yy * rd_stride, *zb = rd_z + yy * rd_w;
        int64_t u = u0;
        for (int xx = x0; xx < x1; xx++, u += back) {
            int k = MIN((int)(u >> 16), s->w - 1), c = row[flip ? s->w - 1 - k : k];
            if (!c || d <= zb[xx])
                continue;
            if (solid >= 256) {
                px[xx] = pal[c], zb[xx] = d;
            } else {
                uint32_t a = px[xx] >> 8, b = pal[c] >> 8, t = (uint32_t)solid;
                px[xx] = ((((a & 0xff00ff) * (256 - t) + (b & 0xff00ff) * t) >> 8 & 0xff00ff) | (((a & 0xff00) * (256 - t) + (b & 0xff00) * t) >> 8 & 0xff00)) << 8;
            }
        }
    }
}
static void draw_shadow(int32_t x, int32_t y, int32_t z, int r) /* a dark round on the floor under somebody */
{
    struct ev p = cam_see(x, y, z);
    if (p.z < EU / 3 || p.z > EU * 24)
        return;
    int cx = rd_w / 2 + (int)((int64_t)p.x * rd_f / p.z), cy = rd_h / 2 - (int)((int64_t)p.y * rd_f / p.z);
    int rx = (int)((int64_t)r * 16 * rd_f / p.z), ry = (int)((int64_t)rx * MIN(ABS(p.y) + EU / 8, p.z) / p.z);
    if (rx < 1 || ry < 1)
        return;
    uint32_t d = (uint32_t)(((int64_t)1 << 38) / p.z), lo = d - d / 5, hi = d + d / 4;
    for (int yy = MAX(cy - ry, 0); yy <= MIN(cy + ry, rd_h - 1); yy++) {
        int64_t w2 = (int64_t)rx * rx - (int64_t)(yy - cy) * (yy - cy) * rx * rx / ((int64_t)ry * ry);
        int w = fsqrt(w2);
        uint32_t *px = rd_px + yy * rd_stride, *zb = rd_z + yy * rd_w;
        for (int xx = MAX(cx - w, 0); xx <= MIN(cx + w, rd_w - 1); xx++)
            if (zb[xx] > lo && zb[xx] < hi)
                px[xx] = (px[xx] >> 1) & 0x7f7f7f00;
    }
}
static void draw_speck(int32_t x, int32_t y, int32_t z, int size, uint32_t c, int solid)        /* size: 1/256 m */
{
    struct ev p = cam_see(x, y, z);
    if (p.z < EU / 6)
        return;
    int cx = rd_w / 2 + (int)((int64_t)p.x * rd_f / p.z), cy = rd_h / 2 - (int)((int64_t)p.y * rd_f / p.z), r = MAX((int)((int64_t)size * 16 * rd_f / p.z), 1);
    int x0 = MAX(cx - r / 2, 0), x1 = MIN(cx - r / 2 + r, rd_w), y0 = MAX(cy - r / 2, 0), y1 = MIN(cy - r / 2 + r, rd_h);
    uint32_t d = (uint32_t)(((int64_t)1 << 38) / p.z), b = c, t = (uint32_t)solid;
    for (int yy = y0; yy < y1; yy++)
        for (int xx = x0; xx < x1; xx++)
            if (d > rd_z[yy * rd_w + xx]) {
                uint32_t *q = rd_px + yy * rd_stride + xx, a = __builtin_bswap32(*q);
                *q = __builtin_bswap32(((((a & 0xff00ff) * (256 - t) + (b & 0xff00ff) * t) >> 8) & 0xff00ff) | ((((a & 0xff00) * (256 - t) + (b & 0xff00) * t) >> 8) & 0xff00));
            }
}
/* a straight glowing line, thicker near by */
static void draw_beam(const int32_t a[3], const int32_t b[3], int size, uint32_t c)
{
    int64_t dx = b[0] - a[0], dy = b[1] - a[1], dz = b[2] - a[2];
    int n = MIN(fsqrt(dx * dx + dy * dy + dz * dz) / 12, 700);
    for (int i = 1; i < n; i++)
        draw_speck((int32_t)(a[0] + dx * i * i / ((int64_t)n * n)), (int32_t)(a[1] + dy * i * i / ((int64_t)n * n)), (int32_t)(a[2] + dz * i * i / ((int64_t)n * n)), size, c, 150);
}

/* The grain of an old console: fifteen bits of colour, and a weave of dots to hide it. */
static void draw_grain(void)
{
    static const uint8_t weave[4][4] = { { 0, 4, 1, 5 }, { 6, 2, 7, 3 }, { 1, 5, 0, 4 }, { 7, 3, 6, 2 } };
    static uint8_t to[8][256];
    if (!to[0][255])
        for (int d = 0; d < 8; d++)
            for (int v = 0; v < 256; v++) {
                int q = MIN((v + d) >> 3, 31);
                to[d][v] = (uint8_t)(q << 3 | q >> 2);
            }
    for (int y = 0; y < rd_h; y++) {
        uint8_t *px = (uint8_t *)(rd_px + y * rd_stride);
        for (int x = 0; x < rd_w; x++, px += 4) {
            const uint8_t *t = to[weave[y & 3][x & 3]];
            px[1] = t[px[1]], px[2] = t[px[2]], px[3] = t[px[3]];
        }
    }
}

/* Haze: what is far takes on the colour of the air. */
static void draw_haze(uint32_t c, int metres)
{
    static uint16_t much[1024];
    static int made;
    if (metres <= 0)
        return;
    if (made != metres) {                                       /* by how near it is, in steps that suit 1/z */
        for (int i = 0; i < 1024; i++) {
            int64_t z = i ? ((int64_t)1 << 38) / ((int64_t)i << 14) : (int64_t)1 << 40, f = (int64_t)metres * EU;   /* the eye's units */
            int64_t t = z * 256 / f;
            much[i] = (uint16_t)MIN(t * t / (t + 200), (int64_t)232);
        }
        made = metres;
    }
    uint32_t cb = __builtin_bswap32(c) >> 8;
    for (int y = 0; y < rd_h; y++) {
        uint32_t *px = rd_px + y * rd_stride;
        const uint32_t *zb = rd_z + y * rd_w;
        for (int x = 0; x < rd_w; x++) {
            uint32_t k = zb[x] >> 14;
            if (zb[x] == 1 || k > 1023)
                continue;
            uint32_t t = much[k], a = px[x] >> 8;
            if (t)
                px[x] = ((((a & 0xff00ff) * (256 - t) + (cb & 0xff00ff) * t) >> 8 & 0xff00ff) | (((a & 0xff00) * (256 - t) + (cb & 0xff00) * t) >> 8 & 0xff00)) << 8;
        }
    }
}
