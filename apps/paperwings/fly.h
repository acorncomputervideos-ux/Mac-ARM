#pragma once
/*
 * Paper Wings: the worlds, the flying and the 3D drawing (0.92; original
 * code and design). Knows nothing of the Toolbox: paperwings.c shows it,
 * and tests/host/test_fly.c flies it on a PC.
 *
 * Whole numbers throughout. Lengths are 1/256 of a unit (a plane is about
 * three units long); the plane's own place is 1/65536. Angles are 65536 to
 * the turn, sines 16384 to the one. x is east, y up, z north; a heading of
 * 0 is north and grows clockwise. The picture is flat-shaded triangles
 * with a depth buffer of 1/z.
 */
#define U(n) ((n) * 256)
enum { FL_MAXW = 1024, FL_MAXH = 768, GRID = 128, CELL = 16, FL_RINGS = 24, FL_STARS = 10, FL_THERMS = 4, FL_WORLDS = 4 };
enum { FE_RING = 1, FE_STAR, FE_MISS, FE_CRASH, FE_DONE, FE_PUFF, FE_THERMAL };       /* what happened (fl_event) */
static void fl_event(int what);

/* ---- numbers ---- */
static uint32_t fl_seed = 1;
static int fl_rand(int n)
{
    fl_seed = fl_seed * 1664525u + 1013904223u;
    return (int)(((uint64_t)(fl_seed >> 4) * (uint32_t)n) >> 28);
}
static int fsin(int a)
{
    a &= 65535;
    int neg = a & 32768, t = a & 32767;
    if (t > 16384)
        t = 32768 - t;
    int64_t z = t * 2, q = z * z >> 15;                                 /* 0 to 32768 */
    int64_t s = z * (51466 - (q * (21077 - (q * 2383 >> 15)) >> 15)) >> 16;
    int r = (int)MIN(s, 16384);
    return neg ? -r : r;
}
static int fcos(int a) { return fsin(a + 16384); }
static int fatan(int64_t y, int64_t x)          /* the angle of (x, y), from x towards y */
{
    int64_t ax = ABS(x), ay = ABS(y), hi = MAX(ax, ay), lo = MIN(ax, ay);
    if (!hi)
        return 0;
    int64_t r = (lo << 15) / hi;
    int a = (int)(r * (8192 + (2847 * (32768 - r) >> 15)) >> 15);
    if (ay > ax)
        a = 16384 - a;
    if (x < 0)
        a = 32768 - a;
    return (y < 0 ? -a : a) & 65535;
}
static int fsqrt(int64_t v)
{
    if (v <= 0)
        return 0;
    int64_t r = (int64_t)1 << ((64 - __builtin_clzll((unsigned long long)v) + 1) / 2);
    for (;;) {
        int64_t n = (r + v / r) >> 1;
        if (n >= r)
            return (int)r;
        r = n;
    }
}
static int turn_to(int from, int to) { return (int16_t)(uint16_t)(to - from); }      /* the short way round */
static uint32_t hash2(int x, int y, int s)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)s * 1442695041u;
    h = (h ^ h >> 13) * 1274126177u;
    return h ^ h >> 16;
}
static uint32_t rgb_mix(uint32_t a, uint32_t b, int t)          /* t of 256 */
{
    uint32_t rb = ((a & 0xff00ff) * (uint32_t)(256 - t) + (b & 0xff00ff) * (uint32_t)t) >> 8 & 0xff00ff;
    uint32_t g = ((a & 0x00ff00) * (uint32_t)(256 - t) + (b & 0x00ff00) * (uint32_t)t) >> 8 & 0x00ff00;
    return rb | g;
}
static uint32_t rgb_mul(uint32_t c, uint32_t by)                /* 0x80 leaves a channel as it is */
{
    uint32_t r = (c >> 16 & 255) * (by >> 16 & 255) >> 7, g = (c >> 8 & 255) * (by >> 8 & 255) >> 7, b = (c & 255) * (by & 255) >> 7;
    return MIN(r, 255u) << 16 | MIN(g, 255u) * 256 | MIN(b, 255u);
}

/* ---- the picture ---- */
static uint32_t *fl_px;                 /* bytes 0 R G B, as Mac pixels are */
static int fl_w, fl_h, fl_stride, fl_f; /* fl_f: how many pixels wide one unit is, one unit away */
static uint32_t fl_z[FL_MAXW * FL_MAXH];
static struct { int32_t x, y, z; int m[3][3]; } eye;            /* right, up, ahead */
static int fl_tris;                     /* drawn in this frame, for the curious */
struct v3 { int32_t x, y, z; };

/* With a 3D chip the triangles are only listed here, and fl_chip_draw,
 * which is the program's, has them drawn over the sky. */
struct fl_vert { int32_t x, y, z; uint8_t r, g, b, a; };        /* r, g, b already multiplied by a */
struct fl_batch { uint32_t first, count, solid; };
enum { FL_VERTS = 90000, FL_BATCHES = 256 };
static bool fl_chip;                    /* use it, if it will */
static bool fl_listing;
static struct fl_vert fl_v[FL_VERTS];
static struct fl_batch fl_b[FL_BATCHES];
static int fl_nv, fl_nb;
static bool fl_chip_draw(void);
static void list_tri(const struct v3 *a, const struct v3 *b, const struct v3 *c, uint32_t col, int solid)
{
    uint32_t s = solid >= 256;
    if (fl_nv + 3 > FL_VERTS)
        return;
    if (!fl_nb || fl_b[fl_nb - 1].solid != s) {
        if (fl_nb == FL_BATCHES)
            return;
        fl_b[fl_nb++] = (struct fl_batch){ (uint32_t)fl_nv, 0, s };
    }
    int k = MIN(solid, 255);
    struct fl_vert v = { 0, 0, 0, (uint8_t)((int)(col >> 16 & 255) * k / 255), (uint8_t)((int)(col >> 8 & 255) * k / 255), (uint8_t)((int)(col & 255) * k / 255), (uint8_t)k };
    const struct v3 *p[3] = { a, b, c };
    for (int i = 0; i < 3; i++) {
        v.x = p[i]->x, v.y = p[i]->y, v.z = p[i]->z;
        fl_v[fl_nv++] = v;
    }
    fl_b[fl_nb - 1].count += 3;
    fl_tris++;
}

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
static struct v3 to_eye(int32_t x, int32_t y, int32_t z)
{
    int64_t dx = x - eye.x, dy = y - eye.y, dz = z - eye.z;
    return (struct v3){ (int32_t)((dx * eye.m[0][0] + dy * eye.m[0][1] + dz * eye.m[0][2]) >> 14),
                        (int32_t)((dx * eye.m[1][0] + dy * eye.m[1][1] + dz * eye.m[1][2]) >> 14),
                        (int32_t)((dx * eye.m[2][0] + dy * eye.m[2][1] + dz * eye.m[2][2]) >> 14) };
}

struct sv { int32_t x, y, w; };         /* on the picture, in sixteenths; w: 2^31 / z */
enum { NEAR = 300 };
static struct sv project(struct v3 v)
{
    return (struct sv){ (int32_t)(fl_w * 8 + (int64_t)v.x * fl_f * 16 / v.z), (int32_t)(fl_h * 8 - (int64_t)v.y * fl_f * 16 / v.z),
                        (int32_t)(0x7fffffff / v.z) };
}

/* One triangle on the picture. solid: 256, or how much of 256 it covers (then it leaves the depths alone). */
static void raster(const struct sv *p, const struct sv *q, const struct sv *r, uint32_t c, int solid)
{
    const struct sv *s;
    if (q->y < p->y) s = p, p = q, q = s;
    if (r->y < p->y) s = p, p = r, r = s;
    if (r->y < q->y) s = q, q = r, r = s;
    if (r->y <= 0 || p->y >= fl_h * 16 || MAX(MAX(p->x, q->x), r->x) <= 0 || MIN(MIN(p->x, q->x), r->x) >= fl_w * 16)
        return;
    int64_t ax = q->x - p->x, ay = q->y - p->y, bx = r->x - p->x, by = r->y - p->y, area = ax * by - bx * ay;
    if (!area)
        return;
    int64_t aw = q->w - p->w, bw = r->w - p->w;
    int64_t dwx = (aw * by - bw * ay) * 1024 / area, dwy = (bw * ax - aw * bx) * 1024 / area;   /* a pixel's change, in 1/64 */
    int y0 = (int)MAX((p->y + 7) >> 4, 0), y1 = (int)MIN((r->y + 7) >> 4, fl_h);
    int64_t ls = (bx * 65536) / by, lx = ((int64_t)p->x * 65536) + (y0 * 16 + 8 - p->y) * ls;       /* the long side */
    int64_t s1 = ay ? (ax * 65536) / ay : 0, s2 = r->y > q->y ? ((int64_t)(r->x - q->x) * 65536) / (r->y - q->y) : 0;
    bool right = area < 0;              /* the long side is on the right */
    fl_tris++;
    uint32_t be = __builtin_bswap32(c);
    for (int y = y0; y < y1; y++, lx += ls * 16) {
        int yc = y * 16 + 8;
        int64_t sx = yc < q->y ? ((int64_t)p->x * 65536) + (yc - p->y) * s1 : ((int64_t)q->x * 65536) + (yc - q->y) * s2;
        int64_t a = right ? sx : lx, b = right ? lx : sx;
        int x0 = (int)MAX((a + (8 << 16) - 1) >> 20, (int64_t)0), x1 = (int)MIN((b + (8 << 16) - 1) >> 20, (int64_t)fl_w);
        if (x0 >= x1)
            continue;
        int64_t w = (int64_t)p->w * 64 + (((int64_t)x0 * 16 + 8 - p->x) * dwx + (yc - p->y) * dwy) / 16;
        uint32_t *px = fl_px + y * fl_stride + x0, *z = fl_z + y * fl_w + x0;
        if (solid >= 256) {
            for (int n = x1 - x0; n; n--, px++, z++, w += dwx) {
                uint32_t d = (uint32_t)(w >> 6);
                if (d > *z) {
                    *z = d;
                    *px = be;
                }
            }
        } else {
            for (int n = x1 - x0; n; n--, px++, z++, w += dwx)
                if ((uint32_t)(w >> 6) > *z)
                    *px = __builtin_bswap32(rgb_mix(__builtin_bswap32(*px), c, solid));
        }
    }
}

/* One triangle in front of the eye, cut where it comes too near. */
static void tri(const struct v3 *a, const struct v3 *b, const struct v3 *c, uint32_t col, int solid)
{
    if (fl_listing) {
        if (a->z >= NEAR || b->z >= NEAR || c->z >= NEAR)
            list_tri(a, b, c, col, solid);
        return;
    }
    if (a->z >= NEAR && b->z >= NEAR && c->z >= NEAR) {
        struct sv p = project(*a), q = project(*b), r = project(*c);
        raster(&p, &q, &r, col, solid);
        return;
    }
    if (a->z < NEAR && b->z < NEAR && c->z < NEAR)
        return;
    const struct v3 *in[3] = { a, b, c };
    struct sv out[4];
    int n = 0;
    for (int i = 0; i < 3; i++) {
        const struct v3 *p = in[i], *q = in[(i + 1) % 3];
        if (p->z >= NEAR)
            out[n++] = project(*p);
        if ((p->z >= NEAR) != (q->z >= NEAR)) {
            int64_t t = NEAR - p->z, d = q->z - p->z;
            struct v3 m = { (int32_t)(p->x + (q->x - (int64_t)p->x) * t / d), (int32_t)(p->y + (q->y - (int64_t)p->y) * t / d), NEAR };
            out[n++] = project(m);
        }
    }
    for (int i = 2; i < n; i++)
        raster(&out[0], &out[i - 1], &out[i], col, solid);
}

/* A little square speck, r sixteenths of a pixel at least, facing the eye. */
static void speck(int32_t x, int32_t y, int32_t z, int size, uint32_t c, int solid)
{
    struct v3 v = to_eye(x, y, z);
    if (v.z < NEAR)
        return;
    if (fl_listing) {
        int32_t r = (int32_t)MAX((int64_t)size, (int64_t)10 * v.z / (fl_f * 16));
        struct v3 a = { v.x - r, v.y + r, v.z }, b = { v.x + r, v.y + r, v.z }, d = { v.x + r, v.y - r, v.z }, e = { v.x - r, v.y - r, v.z };
        list_tri(&a, &b, &d, c, solid);
        list_tri(&a, &d, &e, c, solid);
        return;
    }
    struct sv p = project(v);
    int r = (int)MAX((int64_t)size * fl_f * 16 / v.z, (int64_t)10);
    struct sv a = { p.x - r, p.y - r, p.w }, b = { p.x + r, p.y - r, p.w }, d = { p.x + r, p.y + r, p.w }, e = { p.x - r, p.y + r, p.w };
    raster(&a, &b, &d, c, solid);
    raster(&a, &d, &e, c, solid);
}

/* ---- light and air ---- */
static const struct look {
    const char *name;
    uint32_t top, mid, low, fog, below;         /* the sky from overhead to the horizon, and under it */
    uint32_t sun, shade;                        /* what light adds (0x80: all of a colour) */
    int az, el;                                 /* where the sun is */
    uint32_t disc;
    uint32_t deep, shallow;                     /* water */
    int near, far;                              /* where haze begins, and is all there is (units) */
    int gold, silver, bronze;                   /* times to beat, in seconds */
} looks[FL_WORLDS] = {
    { "Paper Island", 0x3f8fe0, 0x86c4f4, 0xd8eefa, 0xcfe8f6, 0xa8d4ec, 0x504a3c, 0x465262, 8000, 8400, 0xfffbe0, 0x2a86c4, 0x5cc8d8, 260, 980, 97, 106, 130 },
    { "Red Canyon", 0x3a78c8, 0xf0b888, 0xfbdcae, 0xf4cfa4, 0xe0b088, 0x604c36, 0x443c50, 52000, 5200, 0xfff0c0, 0x2f8c94, 0x58b8a8, 240, 940, 94, 104, 128 },
    { "Snow Peaks", 0x6a8cc8, 0xb0c4e8, 0xf2dfe4, 0xe4dfec, 0xc8d0e4, 0x484038, 0x465070, 14000, 5000, 0xfff4e0, 0x38648c, 0x7cacc8, 200, 860, 96, 106, 130 },
    { "Night Harbour", 0x060a20, 0x101e48, 0x2c3f78, 0x22335f, 0x142248, 0x3c4a68, 0x2a3252, 60000, 6400, 0xf4f4e4, 0x0c1a3c, 0x1c3a5c, 260, 1000, 88, 98, 120 },
};
static const struct look *look = looks;
static int sunv[3];                     /* towards the sun */
static uint32_t skytab[256];

static uint32_t lit(int nx, int ny, int nz)     /* what a face with this normal (any length) is multiplied by */
{
    int len = fsqrt((int64_t)nx * nx + (int64_t)ny * ny + (int64_t)nz * nz);
    if (!len)
        return look->shade;
    int d = (int)(((int64_t)nx * sunv[0] + (int64_t)ny * sunv[1] + (int64_t)nz * sunv[2]) / len);
    int up = 208 + (int)((int64_t)ny * 48 / len);                      /* the sky lights what faces it */
    d = MAX(d, 0) >> 6;
    uint32_t s = 0;
    for (int k = 0; k < 24; k += 8)
        s |= MIN(((look->shade >> k & 255) * (uint32_t)up + (look->sun >> k & 255) * (uint32_t)d) >> 8, 255u) << k;
    return s;
}
static int haze(int32_t z)              /* of 256, at this distance */
{
    int t = (z / 256 - look->near) * 256 / (look->far - look->near);
    return t <= 0 ? 0 : t >= 256 ? 256 : t * (384 - t / 2) >> 8;
}

/* ---- things made of triangles ---- */
struct face { uint16_t a, b, c; uint8_t tint; uint32_t col; };  /* tint: col is only the light on it */
static struct v3 mv[3400];
static struct face mf[4200];
static int nmv, nmf;
struct mesh { int v0, nv, f0, nf; };
enum { M_FIR, M_ROUND, M_PALM, M_HOUSE, M_MILL, M_SAILS, M_BALLOON, M_CACTUS, M_ARCH, M_CABIN, M_TOWER, M_BLOCK, M_LIGHT,
       M_CLOUD, M_RING, M_STAR, M_BOAT, M_ROCK, M_COUNT };
static struct mesh meshes[M_COUNT];
static struct v3 heart;                 /* the middle of the part being made: faces look away from it */
static bool glow, tinted;

static int vtx(int x, int y, int z) { mv[nmv] = (struct v3){ x, y, z }; return nmv < (int)ARRAY_SIZE(mv) - 1 ? nmv++ : nmv; }
static void face(int a, int b, int c, uint32_t col)
{
    struct v3 p = mv[a], q = mv[b], r = mv[c];
    int64_t ux = q.x - p.x, uy = q.y - p.y, uz = q.z - p.z, vx = r.x - p.x, vy = r.y - p.y, vz = r.z - p.z;
    int64_t nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
    if (nx * ((int64_t)p.x + q.x + r.x - 3 * heart.x) + ny * ((int64_t)p.y + q.y + r.y - 3 * heart.y) + nz * ((int64_t)p.z + q.z + r.z - 3 * heart.z) < 0)
        nx = -nx, ny = -ny, nz = -nz;
    while (ABS(nx) > 1 << 24 || ABS(ny) > 1 << 24 || ABS(nz) > 1 << 24)
        nx /= 16, ny /= 16, nz /= 16;
    uint32_t l = glow ? 0x808080 : lit((int)nx, (int)ny, (int)nz);
    if (nmf < (int)ARRAY_SIZE(mf))
        mf[nmf++] = (struct face){ (uint16_t)a, (uint16_t)b, (uint16_t)c, tinted, tinted ? rgb_mix(l, 0x808080, 150) : rgb_mul(col, l) };
}
static void quad(int a, int b, int c, int d, uint32_t col) { face(a, b, c, col); face(a, c, d, col); }

/* A drum, a cone (r1 = 0) or a bucket standing at (x, z), from y0 to y1. */
static void drum(int x, int z, int y0, int y1, int r0, int r1, int n, uint32_t col)
{
    int at = nmv;
    heart = (struct v3){ x, (y0 + y1) / 2, z };
    for (int i = 0; i < n; i++) {
        int s = fsin(i * 65536 / n + 3000), c = fcos(i * 65536 / n + 3000);
        vtx(x + (r0 * s >> 14), y0, z + (r0 * c >> 14));
        vtx(x + (r1 * s >> 14), y1, z + (r1 * c >> 14));
    }
    int top = vtx(x, y1, z);
    for (int i = 0; i < n; i++) {
        int a = at + 2 * i, b = at + 2 * ((i + 1) % n);
        face(a, b, a + 1, col);
        if (r1) {
            face(b, b + 1, a + 1, col);
            face(a + 1, b + 1, top, col);
        }
    }
}
static void block(int x0, int y0, int z0, int x1, int y1, int z1, uint32_t col)
{
    int a = nmv;
    heart = (struct v3){ (x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2 };
    for (int i = 0; i < 8; i++)
        vtx(i & 1 ? x1 : x0, i & 2 ? y1 : y0, i & 4 ? z1 : z0);
    quad(a, a + 1, a + 3, a + 2, col);
    quad(a + 4, a + 5, a + 7, a + 6, col);
    quad(a, a + 2, a + 6, a + 4, col);
    quad(a + 1, a + 3, a + 7, a + 5, col);
    quad(a + 2, a + 3, a + 7, a + 6, col);
}
static void roof(int x0, int y0, int z0, int x1, int y1, int z1, uint32_t col, uint32_t end)    /* the ridge runs along z */
{
    int m = (x0 + x1) / 2, a = vtx(x0, y0, z0), b = vtx(x1, y0, z0), c = vtx(m, y1, z0), d = vtx(x0, y0, z1), e = vtx(x1, y0, z1), f = vtx(m, y1, z1);
    heart = (struct v3){ m, y0, (z0 + z1) / 2 };
    face(a, b, c, end);
    face(d, e, f, end);
    quad(a, c, f, d, col);
    quad(b, c, f, e, col);
}
static void ball(int x, int y, int z, int r, int ry, int n, int m, const uint32_t *cols, int nc, int wob)
{
    int at = nmv;
    heart = (struct v3){ x, y, z };
    for (int j = 1; j < m; j++)
        for (int i = 0; i < n; i++) {
            int a = i * 65536 / n + (j & 1) * 32768 / n, b = j * 32768 / m;
            int rr = r + (wob ? (int)(hash2(i, j, x + z) % (uint32_t)wob) - wob / 2 : 0), s = fsin(b) * rr >> 14;
            vtx(x + (s * fsin(a) >> 14), y + (ry * fcos(b) >> 14), z + (s * fcos(a) >> 14));
        }
    int top = vtx(x, y + ry, z), bot = vtx(x, y - ry, z);
    for (int i = 0; i < n; i++) {
        uint32_t c = cols[i % nc];
        int k = (i + 1) % n;
        face(top, at + i, at + k, c);
        for (int j = 0; j < m - 2; j++)
            quad(at + j * n + i, at + j * n + k, at + (j + 1) * n + k, at + (j + 1) * n + i, c);
        face(bot, at + (m - 2) * n + i, at + (m - 2) * n + k, c);
    }
}
static void torus(int R, int t, int n, int from, int to, uint32_t col)     /* standing up, facing z */
{
    int at = nmv;
    for (int i = 0; i <= n; i++) {
        int a = from + (int)((int64_t)(to - from) * i / n), s = fsin(a), c = fcos(a);
        for (int k = 0; k < 4; k++) {
            int rr = R + (k == 0 ? t : k == 2 ? -t : 0), zz = k == 1 ? t : k == 3 ? -t : 0;
            vtx(rr * s >> 14, rr * c >> 14, zz);
        }
    }
    for (int i = 0; i < n; i++) {
        int a = from + (int)((int64_t)(to - from) * (2 * i + 1) / (2 * n));
        heart = (struct v3){ R * fsin(a) >> 14, R * fcos(a) >> 14, 0 };
        for (int k = 0; k < 4; k++) {
            int p = at + i * 4 + k, q = at + i * 4 + (k + 1) % 4;
            quad(p, q, q + 4, p + 4, col);
        }
    }
}
static void windows(int x0, int y0, int z0, int x1, int y1, int z1, int n, uint32_t seed)      /* lit ones, on a tall house's four sides */
{
    static const uint32_t lamp[4] = { 0xffe08a, 0xffc860, 0xfff2c0, 0xb8dcff };
    glow = true;
    int e = 12, step = (y1 - y0) / n;
    for (int f = 0; f < n; f++)
        for (int k = 0; k < 8; k++) {
            uint32_t h = hash2(k, f, (int)seed);
            if (h % 5 < 2)
                continue;
            int y = y0 + f * step + step / 3, yy = y + step / 2, t0 = k & 1 ? 9 : 2, t1 = t0 + 5;
            int xa = x0 + (x1 - x0) * t0 / 16, xb = x0 + (x1 - x0) * t1 / 16, za = z0 + (z1 - z0) * t0 / 16, zb = z0 + (z1 - z0) * t1 / 16, a;
            switch (k >> 1) {
            case 0: a = vtx(xa, y, z0 - e), vtx(xb, y, z0 - e), vtx(xb, yy, z0 - e), vtx(xa, yy, z0 - e); break;
            case 1: a = vtx(xa, y, z1 + e), vtx(xb, y, z1 + e), vtx(xb, yy, z1 + e), vtx(xa, yy, z1 + e); break;
            case 2: a = vtx(x0 - e, y, za), vtx(x0 - e, y, zb), vtx(x0 - e, yy, zb), vtx(x0 - e, yy, za); break;
            default: a = vtx(x1 + e, y, za), vtx(x1 + e, y, zb), vtx(x1 + e, yy, zb), vtx(x1 + e, yy, za); break;
            }
            quad(a, a + 1, a + 2, a + 3, lamp[h >> 8 & 3]);
        }
    glow = false;
}

static void make_mesh(int id, int world)
{
    static const uint32_t leaf[3] = { 0x6cb84a, 0x5aa640, 0x7cc858 }, silk[4] = { 0xf0503c, 0xfff2d8, 0xf0503c, 0xffc23c };
    static const uint32_t puff[1] = { 0xffffff }, stone[2] = { 0x9a948c, 0x8a847c };
    bool snow = world == 2, night = world == 3;
    switch (id) {
    case M_FIR:
        drum(0, 0, 0, U(2), U(1) / 2, U(1) / 2, 5, 0x7a5434);
        drum(0, 0, U(3) / 2, U(6), U(3), 0, 7, 0x2f7a4c);
        drum(0, 0, U(4), U(9), U(9) / 4, 0, 7, snow ? 0xf4f6fc : 0x3a8c58);
        break;
    case M_ROUND:
        drum(0, 0, 0, U(3), U(1) / 2, U(1) / 3, 5, 0x86603c);
        ball(0, U(5), 0, U(3), U(3), 7, 4, leaf, 3, U(1));
        break;
    case M_PALM:
        drum(0, 0, 0, U(7), U(1) / 2, U(1) / 4, 5, 0xa07c50);
        for (int i = 0; i < 7; i++) {
            int s = fsin(i * 9362), c = fcos(i * 9362), a = vtx(0, U(7), 0), b = vtx((2 * s - c) >> 7, U(15) / 2, (2 * c + s) >> 7),
                d = vtx((2 * s + c) >> 7, U(15) / 2, (2 * c - s) >> 7), e = vtx(4 * s >> 6, U(11) / 2, 4 * c >> 6);
            heart = (struct v3){ 0, 0, 0 };
            quad(a, b, e, d, i & 1 ? 0x4c9c3c : 0x62b04a);
        }
        break;
    case M_HOUSE:
        block(-U(3), -U(2), -U(4), U(3), U(4), U(4), 0xf6ead2);
        roof(-U(7) / 2, U(4), -U(9) / 2, U(7) / 2, U(7), U(9) / 2, 0xd0583c, 0xf6ead2);
        block(U(1), U(5), U(1), U(2), U(8), U(2), 0xb07050);
        break;
    case M_MILL:
        drum(0, 0, -U(2), U(13), U(4), U(5) / 2, 8, 0xfaf4e8);
        drum(0, 0, U(13), U(17), U(3), 0, 8, 0xb84a3a);
        break;
    case M_SAILS:
        for (int i = 0; i < 4; i++) {
            int s = fsin(i * 16384), c = fcos(i * 16384), w = 300;
            heart = (struct v3){ 0, 0, U(5) };
            int a = vtx(200 * s >> 14, 200 * c >> 14, 0), b = vtx(U(9) * s >> 14, U(9) * c >> 14, 0),
                d = vtx((U(9) * s + w * c) >> 14, (U(9) * c - w * s) >> 14, 60), e = vtx((400 * s + w * c) >> 14, (400 * c - w * s) >> 14, 60);
            quad(a, b, d, e, 0xf4e8cc);
        }
        break;
    case M_BALLOON:
        ball(0, U(12), 0, U(6), U(7), 12, 7, silk, 4, 0);
        block(-U(1), 0, -U(1), U(1), U(3) / 2, U(1), 0x9c6c3c);
        break;
    case M_CACTUS:
        drum(0, 0, 0, U(7), 170, 150, 6, 0x4c8c50);
        block(-U(2), U(3), -110, 0, U(3) + 200, 110, 0x4c8c50);
        block(-U(2) - 110, U(3), -110, -U(2) + 110, U(11) / 2, 110, 0x559a58);
        block(0, U(2), -100, U(2), U(2) + 190, 100, 0x4c8c50);
        block(U(2) - 100, U(2), -100, U(2) + 100, U(5), 100, 0x559a58);
        break;
    case M_ARCH:
        torus(U(21), U(5), 14, -19000, 19000, 0xc8683c);
        break;
    case M_CABIN:
        block(-U(4), -U(2), -U(3), U(4), U(3), U(3), 0x8a5a38);
        roof(-U(5), U(3), -U(4), U(5), U(7), U(4), 0xf8faff, 0x8a5a38);
        glow = true;
        for (int k = 0; k < 2; k++) {
            int x = k ? U(1) : -U(5) / 2, a = vtx(x, U(1), -U(3) - 12);
            vtx(x + U(3) / 2, U(1), -U(3) - 12), vtx(x + U(3) / 2, U(2), -U(3) - 12), vtx(x, U(2), -U(3) - 12);
            quad(a, a + 1, a + 2, a + 3, 0xffd070);
        }
        glow = false;
        break;
    case M_TOWER:
        block(-U(5), -U(3), -U(5), U(5), U(34), U(5), 0x5a6484);
        block(-U(3), U(34), -U(3), U(3), U(37), U(3), 0x4c5674);
        windows(-U(5), U(1), -U(5), U(5), U(33), U(5), 9, 71);
        break;
    case M_BLOCK:
        block(-U(6), -U(3), -U(5), U(6), U(15), U(5), 0x6c5a6c);
        windows(-U(6), U(1), -U(5), U(6), U(14), U(5), 4, 13);
        break;
    case M_LIGHT:
        drum(0, 0, -U(6), U(8), U(4), U(7) / 2, 8, 0xf0f0f0);
        drum(0, 0, U(8), U(15), U(7) / 2, U(3), 8, 0xd84840);
        drum(0, 0, U(15), U(22), U(3), U(5) / 2, 8, 0xf0f0f0);
        glow = true;
        drum(0, 0, U(22), U(25), U(2), U(2), 8, night ? 0xfff4b0 : 0xe8f4ff);
        glow = false;
        drum(0, 0, U(25), U(28), U(3), 0, 8, 0xd84840);
        break;
    case M_CLOUD:
        ball(0, 0, 0, U(16), U(8), 8, 5, puff, 1, U(5));
        ball(U(16), -U(1), U(4), U(11), U(6), 7, 4, puff, 1, U(4));
        ball(-U(15), -U(2), -U(3), U(12), U(5), 7, 4, puff, 1, U(4));
        break;
    case M_RING:
        tinted = true;
        torus(U(9), 200, 24, 0, 65536, 0);
        tinted = false;
        break;
    case M_STAR:
        tinted = true;
        heart = (struct v3){ 0, 0, 0 };
        int f = vtx(0, 0, 160), b = vtx(0, 0, -160), at = nmv;
        for (int i = 0; i < 10; i++) {
            int r = i & 1 ? 230 : U(9) / 4;
            vtx(r * fsin(i * 6554) >> 14, r * fcos(i * 6554) >> 14, 0);
        }
        for (int i = 0; i < 10; i++) {
            face(f, at + i, at + (i + 1) % 10, 0);
            face(b, at + i, at + (i + 1) % 10, 0);
        }
        tinted = false;
        break;
    case M_BOAT: {
        heart = (struct v3){ 0, 0, 0 };
        int a0 = vtx(-U(2), U(1), -U(4)), a1 = vtx(U(2), U(1), -U(4)), a2 = vtx(U(2), U(1), U(2)), a3 = vtx(-U(2), U(1), U(2)), nose = vtx(0, U(3) / 2, U(6)),
            k0 = vtx(0, -U(1), -U(3)), k1 = vtx(0, -U(1), U(3));
        quad(a0, a3, k1, k0, 0xb04c3c), quad(a1, a2, k1, k0, 0xb04c3c), face(a0, a1, k0, 0xb04c3c), face(a3, nose, k1, 0xb04c3c), face(a2, nose, k1, 0xb04c3c);
        quad(a0, a1, a2, a3, 0xe0b880), face(a2, a3, nose, 0xe0b880);
        int m0 = vtx(0, U(3) / 2, U(2)), m1 = vtx(0, U(11), U(1)), m2 = vtx(U(1) / 2, U(2), -U(4)), j = vtx(-U(1) / 3, U(2), U(6));
        heart = (struct v3){ -U(9), 0, 0 };
        face(m0, m1, m2, 0xfffaf0), face(m0, m1, j, 0xf6e6d8);
        if (night)
            glow = true, block(-60, U(11), U(1) - 60, 60, U(11) + 120, U(1) + 60, 0xffd880), glow = false;
        break;
    }
    case M_ROCK:
        ball(0, 0, 0, U(5), U(6), 6, 4, stone, 2, U(3));
        break;
    }
}

/* Draw one, turned by yaw, size of 256. sails: turned about its own axis too. */
static void show_mesh(int id, int32_t x, int32_t y, int32_t z, int yaw, int spin, int size, uint32_t tint, int solid)
{
    struct mesh *m = &meshes[id];
    static struct v3 v[1200];
    struct v3 mid = to_eye(x, y, z);
    if (mid.z < -U(50) || mid.z > look->far * 256 + U(30) || (int64_t)(ABS(mid.x) - U(50)) * fl_f > (int64_t)MAX(mid.z, 0) * (fl_w / 2 + 20))
        return;
    int fog = haze(mid.z), s = fsin(yaw), c = fcos(yaw), ss = fsin(spin), sc = fcos(spin);
    for (int i = 0; i < m->nv && i < (int)ARRAY_SIZE(v); i++) {
        struct v3 p = mv[m->v0 + i];
        if (size != 256)
            p.x = p.x * size >> 8, p.y = p.y * size >> 8, p.z = p.z * size >> 8;
        if (spin) {
            int t = (int)(((int64_t)p.x * sc + (int64_t)p.y * ss) >> 14);
            p.y = (int)(((int64_t)p.y * sc - (int64_t)p.x * ss) >> 14);
            p.x = t;
        }
        v[i] = to_eye(x + (int32_t)(((int64_t)p.x * c + (int64_t)p.z * s) >> 14), y + p.y, z + (int32_t)(((int64_t)p.z * c - (int64_t)p.x * s) >> 14));
    }
    for (int i = 0; i < m->nf; i++) {
        const struct face *f = &mf[m->f0 + i];
        uint32_t col = f->tint ? rgb_mul(tint, f->col) : f->col;
        tri(&v[f->a - m->v0], &v[f->b - m->v0], &v[f->c - m->v0], fog ? rgb_mix(col, look->fog, fog) : col, solid);
    }
}

/* ---- a world ---- */
static int32_t ground[GRID + 1][GRID + 1];
static uint32_t paint[GRID][GRID][2];
struct thing { uint8_t mesh; int32_t x, y, z; int yaw, size, hit, high; };       /* hit: how near is too near, high: how tall */
static struct thing things[520];
static int nthings;
static struct { int32_t x, y, z; int yaw; bool passed, missed; } rings[FL_RINGS];
static struct { int32_t x, y, z; bool got; } stars[FL_STARS];
static struct { int32_t x, z; int top; } therms[FL_THERMS];
static int nrings, fl_world;

static int noise(int x, int y, int cell, int seed)      /* 0 to 65535 */
{
    int i = x >= 0 ? x / cell : -((cell - 1 - x) / cell), j = y >= 0 ? y / cell : -((cell - 1 - y) / cell);
    int64_t fx = (int64_t)(x - i * cell) * 1024 / cell, fy = (int64_t)(y - j * cell) * 1024 / cell;
    fx = fx * fx * (3072 - 2 * fx) >> 20;
    fy = fy * fy * (3072 - 2 * fy) >> 20;
    int64_t a = hash2(i, j, seed) & 65535, b = hash2(i + 1, j, seed) & 65535, c = hash2(i, j + 1, seed) & 65535, d = hash2(i + 1, j + 1, seed) & 65535;
    a += (b - a) * fx >> 10;
    c += (d - c) * fx >> 10;
    return (int)(a + ((c - a) * fy >> 10));
}
static int rough(int x, int y, int cell, int octaves, int seed)
{
    int64_t s = 0, amp = 32768, all = 0;
    for (int o = 0; o < octaves; o++, cell = cell * 10 / 21, amp /= 2) {
        s += noise(x, y, MAX(cell, 1), seed + o * 17) * amp;
        all += amp;
    }
    return (int)(s / all);
}

/* The way round: a bent loop about the middle. t: 65536 once round. */
static void way(int t, int32_t *x, int32_t *z)
{
    static const int shape[FL_WORLDS][5] = { { 600, 130, 9000, 60, 30000 }, { 560, 170, 40000, 90, 8000 }, { 570, 120, 25000, 110, 50000 }, { 540, 150, 52000, 70, 21000 } };
    const int *s = shape[fl_world];
    int r = s[0] + (s[1] * fsin(2 * t + s[2]) >> 14) + (s[3] * fsin(3 * t + s[4]) >> 14);
    *x = r * fsin(t) >> 6;
    *z = r * fcos(t) >> 6;
}
static int32_t height_at(int32_t x, int32_t z)          /* of the land, which may be under water */
{
    int32_t gx = x + U(GRID * CELL / 2), gz = z + U(GRID * CELL / 2);
    int i = gx >> 12, j = gz >> 12, fx = gx & 4095, fz = gz & 4095;
    if (i < 0 || j < 0 || i >= GRID || j >= GRID)
        return -U(20);
    int32_t a = ground[j][i], b = ground[j][i + 1], c = ground[j + 1][i], d = ground[j + 1][i + 1];
    if (fx + fz < 4096)
        return a + (int32_t)(((int64_t)(b - a) * fx + (int64_t)(c - a) * fz) >> 12);
    return d + (int32_t)(((int64_t)(c - d) * (4096 - fx) + (int64_t)(b - d) * (4096 - fz)) >> 12);
}
static int32_t floor_at(int32_t x, int32_t z) { return MAX(height_at(x, z), 0); }

static void put(int mesh, int32_t x, int32_t z, int yaw, int size, int hit, int high)
{
    if (nthings < (int)ARRAY_SIZE(things))
        things[nthings++] = (struct thing){ (uint8_t)mesh, x, mesh == M_BOAT ? 0 : height_at(x, z), z, yaw, size, hit * size >> 8, high * size >> 8 };
}
static bool clear_of_way(int32_t x, int32_t z, int units)
{
    for (int k = 0; k < 256; k++) {
        int32_t wx, wz;
        way(k * 256, &wx, &wz);
        if (ABS(wx - x) < U(units) && ABS(wz - z) < U(units))
            return false;
    }
    return true;
}

static void shape_land(void)
{
    static int32_t wx[256], wz[256];
    for (int k = 0; k < 256; k++)
        way(k * 256, &wx[k], &wz[k]);
    for (int j = 0; j <= GRID; j++)
        for (int i = 0; i <= GRID; i++) {
            int x = i - GRID / 2, z = j - GRID / 2, r2 = (x * x + z * z) * 16;                /* 65536 at the edge */
            int n = rough(i, j, 34, 5, 100 + fl_world * 50), h, near = 1 << 30;
            for (int k = 0; k < 256; k++) {
                int dx = (x * U(CELL) - wx[k]) >> 8, dz = (z * U(CELL) - wz[k]) >> 8;
                near = MIN(near, dx * dx + dz * dz);
            }
            near = fsqrt(near);                                                         /* units from the way */
            switch (fl_world) {
            case 0:
                h = (int)((int64_t)(n - 20000 - r2 / 2) * 190 / 65536 * 256);
                if (h > U(24))
                    h += (h - U(24)) * 3 / 4;
                h = h > 0 && h < U(5) ? h / 2 : h;
                break;
            case 1: {
                int mesa = (int)((int64_t)(n - 12000 - r2 / 4) * 200 / 65536), t = mesa / 17, f = mesa - t * 17;
                h = mesa <= 0 ? U(mesa) : U(t * 17 + (f < 11 ? f / 4 : 3 + (f - 11) * 14 / 5));       /* steps */
                int cut = -U(4) + MAX(near - 26, 0) * 3 * 256 + noise(i, j, 5, 7) / 24;
                h = MIN(h + U(24), MAX(cut, -U(5)));
                if (r2 > 50000)
                    h -= (r2 - 50000) / 2;
                break;
            }
            case 2: {
                int ridge = ABS(rough(i, j, 26, 5, 9) - 32768) * 2;
                ridge = 65535 - MIN(ridge * 2, 65535);
                h = (int)((int64_t)(ridge / 2 + n - 14000 - r2 / 3) * 230 / 65536 * 256);
                if (near < 90)
                    h = MIN(h, U(16) + near * near / 70 * 256 + noise(i, j, 6, 3) / 12);
                break;
            }
            default:
                h = (int)((int64_t)(n - 19000 - r2 / 2) * 130 / 65536 * 256);
                if (h > U(3))
                    h = U(3) + (h - U(3)) / 3;
                break;
            }
            ground[j][i] = MAX(h, -U(20));
        }
}

static void paint_land(void)
{
    static const uint32_t band[6] = { 0xc8683c, 0xe08c50, 0xb85434, 0xeaa868, 0xc46038, 0xd87c48 };
    for (int j = 0; j < GRID; j++)
        for (int i = 0; i < GRID; i++)
            for (int k = 0; k < 2; k++) {
                int32_t a = ground[j][i], b = ground[j][i + 1], c = ground[j + 1][i], d = ground[j + 1][i + 1];
                int nx = k ? c - d : a - b, nz = k ? b - d : a - c, ny = U(CELL);
                int32_t h = k ? (b + c + d) / 3 : (a + b + c) / 3;
                int steep = (int)((int64_t)fsqrt((int64_t)nx * nx + (int64_t)nz * nz) * 256 / ny), q = (int)(hash2(i, j, k) & 255);
                uint32_t col;
                switch (fl_world) {
                case 0:
                    col = h < U(3) ? 0xf2dfa6 : steep > 235 ? rgb_mix(0x9a8f80, 0xb4a898, q)
                          : h > U(58) ? rgb_mix(0x8fa468, 0xa8a878, q) : rgb_mix(0x5fae4a, 0x86c85c, q * 3 / 4 + noise(i, j, 9, 5) / 1024);
                    break;
                case 1:
                    col = steep < 90 && h > U(8) ? rgb_mix(0xeab070, 0xd89858, q) : h < U(3) ? rgb_mix(0xd8b078, 0xb8a868, q) : rgb_mix(band[(h / U(6)) % 6], band[(h / U(6) + 1) % 6], q / 3);
                    break;
                case 2:
                    col = steep > 270 ? rgb_mix(0x6c7488, 0x8a90a4, q) : h < U(6) && steep < 120 ? rgb_mix(0x9cb08c, 0xd0dcd8, q) : rgb_mix(0xeaeef8, 0xd8e0f0, q);
                    break;
                default:
                    col = h < U(2) ? rgb_mix(0x9c8c78, 0x80746c, q) : steep > 230 ? 0x6c6c78 : rgb_mix(0x4c7c5c, 0x5c8c60, q);
                    break;
                }
                paint[j][i][k] = rgb_mul(col, lit(nx, ny, nz));
            }
}

static void place_rings(void)
{
    static const int count[FL_WORLDS] = { 18, 20, 20, 20 }, clear[FL_WORLDS] = { 13, 15, 16, 17 }, wild[FL_WORLDS] = { 22, 14, 20, 26 };
    nrings = count[fl_world];
    for (int k = 0; k < nrings; k++) {
        int32_t x, z, x1, z1, x0, z0, top = 0;
        int t = k * 65536 / nrings;
        way(t, &x, &z);
        way(t + 300, &x1, &z1);
        way(t - 300, &x0, &z0);
        for (int dz = -20; dz <= 20; dz += 10)
            for (int dx = -20; dx <= 20; dx += 10)
                top = MAX(top, height_at(x + U(dx), z + U(dz)));
        rings[k].x = x;
        rings[k].z = z;
        rings[k].y = top + U(clear[fl_world]) + U((int)(hash2(k, 5, fl_world) % (uint32_t)wild[fl_world]));
        rings[k].yaw = fatan(x1 - x0, z1 - z0);
        rings[k].passed = rings[k].missed = false;
    }
    /* no climb between two that a paper plane couldn't make, and clear air on the way */
    for (int pass = 0; pass < 40; pass++)
        for (int k = 0; k < nrings; k++) {
            int n = (k + 1) % nrings;
            int64_t dx = rings[n].x - rings[k].x, dz = rings[n].z - rings[k].z;
            int far = fsqrt(dx * dx + dz * dz);
            if (rings[n].y - rings[k].y > far / 4)
                rings[k].y = rings[n].y - far / 4;
            if (rings[k].y - rings[n].y > far / 3)
                rings[n].y = rings[k].y - far / 3;
            for (int s = 1; s < 8; s++) {
                int32_t x, z;
                way((k * 8 + s) * 65536 / (nrings * 8), &x, &z);
                int32_t need = floor_at(x, z) + U(10) - (rings[k].y + (rings[n].y - rings[k].y) / 8 * s);
                if (need > 0)
                    rings[k].y += need / 2 + 64, rings[n].y += need / 2 + 64;
            }
        }
    for (int k = 0; k < FL_STARS; k++) {        /* between two rings, off to one side */
        int r = (k * nrings / FL_STARS + 1) % nrings, n = (r + 1) % nrings, off = (int)(hash2(k, 9, fl_world) % 70) - 35;
        int s = fsin(rings[r].yaw + 16384), c = fcos(rings[r].yaw + 16384);
        stars[k].x = (rings[r].x + rings[n].x) / 2 + off * s / 64;
        stars[k].z = (rings[r].z + rings[n].z) / 2 + off * c / 64;
        stars[k].y = MAX((rings[r].y + rings[n].y) / 2 + U((int)(hash2(k, 10, fl_world) % 24) - 12), floor_at(stars[k].x, stars[k].z) + U(9));
        stars[k].got = false;
    }
    for (int k = 0; k < FL_THERMS; k++) {
        int32_t x, z;
        way(k * 16384 + 6000, &x, &z);
        therms[k].x = x * 3 / 4;
        therms[k].z = z * 3 / 4;
        therms[k].top = U(150);
    }
}

static void place_things(void)
{
    nthings = 0;
    fl_seed = 77u + (uint32_t)fl_world * 991u;
    int trees = 0, homes = 0;
    for (int tries = 0; tries < 9000 && nthings < 470; tries++) {
        int32_t x = U(fl_rand(GRID * CELL - 64) - GRID * CELL / 2 + 32), z = U(fl_rand(GRID * CELL - 64) - GRID * CELL / 2 + 32), h = height_at(x, z);
        int slope = MAX(ABS(height_at(x + U(8), z) - h), ABS(height_at(x, z + U(8)) - h)), yaw = fl_rand(65536), size = 200 + fl_rand(140);
        int wood = noise((x >> 8) + 2000, (z >> 8) + 2000, 170, 31);
        if (h < -U(9) && tries % 40 == 0) {
            if (fl_world != 1 || clear_of_way(x, z, 60))
                put(M_BOAT, x, z, yaw, fl_world == 1 ? 160 : 256, U(3), U(11));
            continue;
        }
        if (h < U(2) || slope > U(fl_world == 1 ? 3 : 6))
            continue;
        switch (fl_world) {
        case 0:
            if (h < U(6) && trees < 330)
                put(M_PALM, x, z, yaw, size, U(1), U(8)), trees++;
            else if (h > U(7) && slope < U(1) && homes < 26 && clear_of_way(x, z, 30))
                put(M_HOUSE, x, z, yaw & 49152, 256, U(4), U(7)), homes++;
            else if (wood > 30000 && h > U(6) && trees < 330)
                put(h > U(40) ? M_FIR : M_ROUND, x, z, yaw, size, U(2), U(8)), trees++;
            break;
        case 1:
            if (trees < 190)
                put(fl_rand(4) ? M_CACTUS : M_ROCK, x, z, yaw, size, U(2), U(6)), trees++;
            break;
        case 2:
            if (slope < U(1) && homes < 16 && clear_of_way(x, z, 40))
                put(M_CABIN, x, z, yaw, 256, U(4), U(7)), homes++;
            else if (wood > 26000 && h < U(90) && trees < 400)
                put(M_FIR, x, z, yaw, size + 40, U(2), U(9)), trees++;
            break;
        default:
            if (homes < 170 && slope < U(4) && clear_of_way(x, z, 22) && !clear_of_way(x, z, 120)) {     /* the town is along the way */
                bool room = true;
                for (int i = 0; i < nthings && room; i++)
                    room = ABS(things[i].x - x) > U(17) || ABS(things[i].z - z) > U(17);
                if (room)
                    put(fl_rand(5) ? M_BLOCK : M_TOWER, x, z, yaw & 49152, 256, U(7), U(36)), homes++;
            } else if (wood > 34000 && trees < 200) {
                put(M_ROUND, x, z, yaw, size, U(2), U(8)), trees++;
            }
            break;
        }
    }
    if (fl_world == 0 || fl_world == 3)         /* the lighthouse: the land's far point, near the way */
        for (int r = 900; r > 100; r -= 10) {
            int a = fl_world ? 40000 : 9000;
            int32_t x = r * fsin(a) >> 6, z = r * fcos(a) >> 6;
            if (height_at(x, z) > U(2)) {
                put(M_LIGHT, x, z, 0, 330, U(4), U(28));
                break;
            }
        }
    if (fl_world == 0)
        for (int k = 0, done = 0; k < 4000 && done < 3; k++) {
            int32_t x = U(fl_rand(1400) - 700), z = U(fl_rand(1400) - 700);
            if (height_at(x, z) > U(14) && height_at(x, z) < U(50) && clear_of_way(x, z, 36))
                put(M_MILL, x, z, fl_rand(65536), 300, U(5), U(17)), done++;
        }
    if (fl_world == 1)
        for (int k = 0; k < 5; k++) {           /* arches over the river: two rings in between each */
            int32_t x, z;
            int t = (k * 4 + 2) * 65536 / nrings + 65536 / nrings / 2;
            way(t, &x, &z);
            put(M_ARCH, x, z, rings[k * 4 + 2].yaw, 420, 0, 0);
            things[nthings - 1].y = MAX(floor_at(x, z), 0) + U(4);
        }
    if (fl_world < 2)
        for (int k = 0; k < 9; k++) {
            int32_t x, z;
            way(k * 7282 + 2500, &x, &z);
            x = x * (k & 1 ? 21 : 11) / 16, z = z * (k & 1 ? 21 : 11) / 16;
            put(M_BALLOON, x, z, k * 5000, 256 + k * 12, 0, 0);
            things[nthings - 1].y = floor_at(x, z) + U(45 + k * 9 % 40);
        }
    if (fl_world < 3)
        for (int k = 0; k < 16; k++) {
            put(M_CLOUD, U(fl_rand(2400) - 1200), U(fl_rand(2400) - 1200), fl_rand(65536), 300 + fl_rand(260), 0, 0);
            things[nthings - 1].y = U(210 + fl_rand(70));
        }
}

static void fl_load(int world)
{
    fl_world = world;
    look = &looks[world];
    int c = fcos(look->el);
    sunv[0] = fsin(look->az) * c >> 14;
    sunv[1] = fsin(look->el);
    sunv[2] = fcos(look->az) * c >> 14;
    for (int i = 0; i < 256; i++) {             /* 64 is the horizon */
        int e = i - 64;
        skytab[i] = __builtin_bswap32(e < 0 ? rgb_mix(look->fog, look->below, MIN(-e * 8, 256))
                                      : e < 14 ? rgb_mix(look->fog, look->low, e * 256 / 14) : e < 60 ? rgb_mix(look->low, look->mid, (e - 14) * 256 / 46)
                                      : rgb_mix(look->mid, look->top, MIN((e - 60) * 256 / 110, 256)));
    }
    nmv = nmf = 0;
    for (int i = 0; i < M_COUNT; i++) {
        struct mesh *m = &meshes[i];
        m->v0 = nmv;
        m->f0 = nmf;
        make_mesh(i, world);
        m->nv = nmv - m->v0;
        m->nf = nmf - m->f0;
    }
    shape_land();
    paint_land();
    place_rings();
    place_things();
}

/* ---- the flying ---- */
enum { FL_READY, FL_FLYING, FL_FALLEN, FL_FINISHED };
static struct {
    int state, wait;                    /* wait: frames until something */
    int32_t x, y, z;                    /* 1/65536 */
    int yaw, pitch, roll;               /* 1/256 of an angle */
    int speed;                          /* units a second, in 1/256 */
    int turn, tilt;                     /* the stick: -256 to 256 */
    int next, got, missed, puffs, gust, lift;
    int ticks, penalty;                 /* sixtieths of a second */
    int since;                          /* frames since the last ring */
    bool auto_pilot, free;
} me;
static struct { int32_t x, y, z; int vx, vy, vz, life; uint32_t c; } bits[220];
static int nbits;
static struct { int32_t x, y, z; int yaw, pitch, roll; bool nose; } cam;
static unsigned fl_clock;

static void bit(int32_t x, int32_t y, int32_t z, int fast, uint32_t c, int life)
{
    int i = nbits < (int)ARRAY_SIZE(bits) ? nbits++ : fl_rand((int)ARRAY_SIZE(bits));
    bits[i].x = x, bits[i].y = y, bits[i].z = z;
    bits[i].vx = fl_rand(2 * fast + 1) - fast, bits[i].vy = fl_rand(2 * fast + 1) - fast / 2, bits[i].vz = fl_rand(2 * fast + 1) - fast;
    bits[i].c = c, bits[i].life = life;
}

/* On the way to ring n: behind it, facing it. */
static void put_plane(int n)
{
    int yaw = rings[n].yaw, back = 58;
    int32_t x = rings[n].x - back * fsin(yaw) / 64, z = rings[n].z - back * fcos(yaw) / 64;
    int32_t y = MAX(rings[n].y + U(4), floor_at(x, z) + U(12));
    for (int s = 0; s < 6; s++)
        y = MAX(y, floor_at(x + s * 10 * fsin(yaw) / 64, z + s * 10 * fcos(yaw) / 64) + U(9));
    me.x = x * 256, me.y = y * 256, me.z = z * 256;
    me.yaw = yaw * 256;
    me.pitch = me.roll = me.turn = me.tilt = me.gust = 0;
    me.speed = U(28);
    cam.x = (x - 14 * fsin(yaw) / 64) * 256, cam.z = (z - 14 * fcos(yaw) / 64) * 256, cam.y = (y + U(5)) * 256;
    cam.yaw = yaw * 256;
    cam.pitch = cam.roll = 0;
}
static void fl_begin(bool free)
{
    for (int k = 0; k < nrings; k++)
        rings[k].passed = rings[k].missed = false;
    for (int k = 0; k < FL_STARS; k++)
        stars[k].got = false;
    me.next = me.got = me.missed = me.ticks = me.penalty = 0;
    me.since = 1000;
    me.puffs = 3;
    me.free = free;
    me.state = FL_READY;
    me.wait = 150;
    nbits = 0;
    put_plane(0);
}
static void fl_puff(void)
{
    if (me.state == FL_FLYING && me.puffs > 0 && me.gust < 20) {
        me.puffs--;
        me.gust = 60;
        fl_event(FE_PUFF);
    }
}
static int fl_time(void) { return me.ticks + me.penalty; }

static void fall(void)
{
    me.state = FL_FALLEN;
    me.wait = 70;
    for (int i = 0; i < 46; i++)
        bit(me.x >> 8, (me.y >> 8) + 100, me.z >> 8, 60, i % 7 ? 0xffffff : 0xe04848, 60 + fl_rand(40));
    fl_event(FE_CRASH);
}

/* The machine's own flying: for the title page, and for the test. */
static void pilot(void)
{
    int n = me.next < nrings ? me.next : 0;
    int32_t px = me.x >> 8, py = me.y >> 8, pz = me.z >> 8, tx = rings[n].x, ty = rings[n].y, tz = rings[n].z;
    int s = fsin(rings[n].yaw), c = fcos(rings[n].yaw);
    int64_t ahead = ((int64_t)(tx - px) * s + (int64_t)(tz - pz) * c) >> 14;
    int64_t dx = tx - px, dz = tz - pz;
    int far = fsqrt(dx * dx + dz * dz);
    if (far > U(55) && ahead > 0) {             /* line up first */
        int back = MIN(far / 3, U(60));
        tx -= (int32_t)((int64_t)back * s >> 14), tz -= (int32_t)((int64_t)back * c >> 14);
        dx = tx - px, dz = tz - pz;
    }
    int off = turn_to(me.yaw >> 8, fatan(dx, dz));
    me.turn = MAX(-256, MIN(256, off / 14));
    int up = fatan(ty - py, MAX(far, U(10)));
    int want = turn_to(0, up);
    int sy = fsin(me.yaw >> 8), cy = fcos(me.yaw >> 8);
    for (int k = 1; k <= 6; k++) {              /* the ground ahead */
        int32_t d = U(12 * k), gap = floor_at(px + (int32_t)((int64_t)d * sy >> 14), pz + (int32_t)((int64_t)d * cy >> 14)) + U(6) - py;
        want = MAX(want, turn_to(0, fatan(gap, d)));
    }
    me.tilt = MAX(-256, MIN(256, want * 256 / 7300));
}

/* A sixtieth of a second. turn and tilt: -256 to 256, right and up. */
static void fl_step(int turn, int tilt)
{
    fl_clock++;
    for (int i = 0; i < nbits; i++) {
        bits[i].x += bits[i].vx, bits[i].y += bits[i].vy, bits[i].z += bits[i].vz;
        bits[i].vy -= 1;
        if (--bits[i].life <= 0)
            bits[i--] = bits[--nbits];
    }
    if (me.state == FL_READY) {
        if (--me.wait <= 0)
            me.state = FL_FLYING;
        return;
    }
    if (me.state == FL_FALLEN) {
        if (--me.wait <= 0) {
            put_plane(me.next < nrings ? me.next : 0);
            me.state = me.next < nrings || me.free ? FL_FLYING : FL_FINISHED;
        }
        me.ticks++;
        return;
    }
    if (me.state == FL_FLYING)
        me.ticks++;
    if (me.auto_pilot || me.state == FL_FINISHED) {
        pilot();
    } else {
        me.turn += (turn - me.turn) / 5 + (turn > me.turn) - (turn < me.turn);
        me.tilt += (tilt - me.tilt) / 5 + (tilt > me.tilt) - (tilt < me.tilt);
    }
    int32_t mx = me.x >> 16, mz = me.z >> 16;   /* units from the middle */
    if (mx * mx + mz * mz > 1180 * 1180) {      /* the wind turns it back */
        int off = turn_to(me.yaw >> 8, fatan(-mx, -mz));
        me.turn = MAX(-256, MIN(256, off / 20));
    }
    me.roll += (me.turn * 42 * 256 - me.roll) / 12;                             /* leans up to 59 degrees */
    int want = me.tilt * (me.tilt > 0 ? 29 : 34) * 256;                         /* up 41 degrees, down 48 */
    if (me.speed < U(15))
        want = MIN(want, (me.speed - U(13)) * 14 * 256);                        /* too slow: the nose drops */
    me.pitch += (want - me.pitch) / 16;
    me.yaw = (me.yaw + fsin(me.roll >> 8) * 256 / 72) & 0xffffff;
    int sp = fsin(me.pitch >> 8), cp = fcos(me.pitch >> 8), sy = fsin(me.yaw >> 8), cy = fcos(me.yaw >> 8);
    int fair = U(32) + (me.gust > 0 ? U(24) : 0);
    me.speed += (fair - me.speed) / (me.gust > 0 ? 24 : 90) - (sp * 110 >> 14);
    me.speed = MAX(U(9), MIN(U(72), me.speed));
    me.gust -= me.gust > 0;
    int32_t x0 = me.x >> 8, z0 = me.z >> 8;
    int v = me.speed * 256 / 60;                                                /* 1/65536 a frame */
    me.x += (int32_t)((int64_t)(v * (int64_t)sy >> 14) * cp >> 14);
    me.z += (int32_t)((int64_t)(v * (int64_t)cy >> 14) * cp >> 14);
    me.y += (int32_t)((int64_t)v * sp >> 14);
    int32_t x = me.x >> 8, z = me.z >> 8;
    int rise = 0;
    for (int k = 0; k < FL_THERMS; k++) {
        int64_t dx = x - therms[k].x, dz = z - therms[k].z;
        if (dx * dx + dz * dz < (int64_t)U(26) * U(26) && me.y >> 8 < therms[k].top)
            rise = 22;
    }
    if (rise && me.lift < 2)
        fl_event(FE_THERMAL);
    me.lift += (rise * 16 - me.lift) / 20 + (rise * 16 > me.lift);
    me.y += me.lift * 65536 / 16 / 60;
    if (me.y >> 8 > U(260))
        me.y = U(260) * 256;
    int32_t y = me.y >> 8;
    me.since++;
    if (me.state == FL_FINISHED) {              /* a lap of honour: nothing can go wrong */
        me.y = MAX(me.y, (floor_at(x, z) + U(12)) * 256);
        return;
    }
    if (y < floor_at(x, z) + 90) {
        me.y = MAX(me.y, (floor_at(x, z) + 90) * 256);
        fall();
        return;
    }
    for (int i = 0; i < nthings; i++) {
        const struct thing *t = &things[i];
        int64_t dx = x - t->x, dz = z - t->z;
        if (t->mesh == M_BALLOON) {
            int64_t dy = y - t->y - (U(12) * t->size >> 8);
            int r = U(7) * t->size >> 8;
            if (dx * dx + dy * dy + dz * dz < (int64_t)r * r) {
                fall();
                return;
            }
        } else if (t->hit && ABS(dx) < t->hit && ABS(dz) < t->hit && y < t->y + t->high) {
            fall();
            return;
        }
    }
    for (int k = 0; k < FL_STARS; k++) {
        int64_t dx = x - stars[k].x, dy = y - stars[k].y, dz = z - stars[k].z;
        if (!stars[k].got && dx * dx + dy * dy + dz * dz < (int64_t)U(6) * U(6)) {
            stars[k].got = true;
            me.got++;
            me.puffs = MIN(me.puffs + 1, 5);
            me.penalty -= 60;                   /* a second off */
            for (int i = 0; i < 24; i++)
                bit(stars[k].x, stars[k].y, stars[k].z, 70, i & 1 ? 0xffe060 : 0xffffff, 30 + fl_rand(25));
            fl_event(FE_STAR);
        }
    }
    if (me.next < nrings) {
        int k = me.next, s = fsin(rings[k].yaw), c = fcos(rings[k].yaw);
        int64_t was = (int64_t)(x0 - rings[k].x) * s + (int64_t)(z0 - rings[k].z) * c, is = (int64_t)(x - rings[k].x) * s + (int64_t)(z - rings[k].z) * c;
        int64_t side = ((int64_t)(x - rings[k].x) * c - (int64_t)(z - rings[k].z) * s) >> 14, dy = y - rings[k].y, off = side * side + dy * dy;
        bool through = (was < 0) != (is < 0) && off < (int64_t)U(9) * U(9);
        if (through || (was < 0 && is >= 0 && off < (int64_t)U(90) * U(90))) {
            rings[k].passed = true;
            rings[k].missed = !through;
            me.next++;
            me.since = 0;
            if (through) {
                me.gust = MAX(me.gust, 34);
                for (int i = 0; i < 40; i++) {
                    int a = i * 1638;
                    bit(rings[k].x + (int)((int64_t)(U(9) * fsin(a) >> 14) * c >> 14), rings[k].y + (U(9) * fcos(a) >> 14),
                        rings[k].z - (int)((int64_t)(U(9) * fsin(a) >> 14) * s >> 14), 40, 0xffd850, 26 + fl_rand(24));
                }
                fl_event(FE_RING);
            } else {
                me.missed++;
                me.penalty += 180;
                fl_event(FE_MISS);
            }
            if (me.next == nrings && !me.free) {
                me.state = FL_FINISHED;
                fl_event(FE_DONE);
            } else if (me.next == nrings) {     /* just flying: round again */
                me.next = 0;
                for (int i = 0; i < FL_STARS; i++)
                    stars[i].got = false;
                me.got = 0;
            }
        }
    }
    if (me.gust > 0 && fl_clock % 2 == 0)
        bit(x, y, z, 14, 0xffffff, 22);
}

/* The eye follows behind, a little late. */
static void fl_follow(int frames)
{
    for (; frames > 0; frames--) {
        int yaw = me.yaw >> 8, d = turn_to(cam.yaw >> 8, yaw);
        cam.yaw = (cam.yaw + d * 256 / 14) & 0xffffff;
        cam.pitch += (me.pitch * 5 / 8 - cam.pitch) / 14;
        cam.roll += (me.roll / 3 - cam.roll) / 14;
        int s = fsin(cam.yaw >> 8), c = fcos(cam.yaw >> 8), sp = fsin(cam.pitch >> 8), back = 11 + (me.speed - U(28)) / U(10);
        int32_t x = (me.x >> 8) - back * s / 64, z = (me.z >> 8) - back * c / 64, y = (me.y >> 8) + U(3) + 110 - back * sp / 64;
        y = MAX(y, floor_at(x, z) + U(2));
        cam.x += ((x * 256) - cam.x) / 3, cam.z += ((z * 256) - cam.z) / 3, cam.y += ((y * 256) - cam.y) / 5;
        cam.y = MAX(cam.y, (floor_at(cam.x >> 8, cam.z >> 8) + U(2)) * 256);
    }
}

/* ---- drawing it all ---- */
static void draw_sky(void)
{
    /* how high each dot looks: ahead plus right and up parts */
    int64_t k = (int64_t)191 * 65536 / fl_f;
    int dx = (int)(eye.m[0][1] * k >> 14), dy = (int)(eye.m[1][1] * k >> 14), mid = (int)(eye.m[2][1] * (191LL * 65536) >> 14) + (64 << 16);
    for (int y = 0; y < fl_h; y++) {
        uint32_t *px = fl_px + y * fl_stride;
        int e = mid + (fl_h / 2 - y) * dy - fl_w / 2 * dx;
        for (int x = 0; x < fl_w; x++, e += dx) {
            int i = e >> 16;
            px[x] = skytab[i < 0 ? 0 : i > 255 ? 255 : i];
        }
    }
    int32_t sx = eye.x + sunv[0] * 40, sy = eye.y + sunv[1] * 40, sz = eye.z + sunv[2] * 40;
    if (fl_world == 3)
        for (int i = 0; i < 260; i++) {
            int a = (int)(hash2(i, 1, 1) & 65535), el = 1200 + (int)(hash2(i, 2, 2) % 14000), c = fcos(el), b = 90 + (int)(hash2(i, 3, 3) % 150);
            struct v3 v = to_eye(eye.x + (fsin(a) * c >> 14) * 40, eye.y + fsin(el) * 40, eye.z + (fcos(a) * c >> 14) * 40);
            if (v.z < NEAR)
                continue;
            struct sv p = project(v);
            int x = p.x >> 4, y = p.y >> 4;
            if (x >= 0 && y >= 0 && x < fl_w - 1 && y < fl_h - 1) {
                uint32_t *q = fl_px + y * fl_stride + x;
                *q = __builtin_bswap32(rgb_mix(__builtin_bswap32(*q), 0xf0f4ff, b));
                if (i % 9 == 0)
                    q[1] = q[fl_stride] = q[fl_stride + 1] = *q;
            }
        }
    struct v3 v = to_eye(sx, sy, sz);
    if (v.z > NEAR) {                           /* the sun or the moon, and its glow */
        struct sv p = project(v);
        int cx = p.x >> 4, cy = p.y >> 4, r = fl_f / (fl_world == 3 ? 22 : 26), R = r * 5;
        for (int y = MAX(cy - R, 0); y < MIN(cy + R, fl_h); y++)
            for (int x = MAX(cx - R, 0); x < MIN(cx + R, fl_w); x++) {
                int d2 = (x - cx) * (x - cx) + (y - cy) * (y - cy);
                if (d2 >= R * R)
                    continue;
                uint32_t *q = fl_px + y * fl_stride + x;
                int t = 256 - (int)((int64_t)d2 * 256 / (R * R));
                t = d2 <= r * r ? 256 : d2 < (r + 1) * (r + 1) ? 190 : t * t >> 9;
                *q = __builtin_bswap32(rgb_mix(__builtin_bswap32(*q), look->disc, t));
            }
    }
}

static void draw_land(void)
{
    enum { E = 14, N = GRID + 1 + 2 * E };                 /* and the sea all round, as far as the haze */
    static struct v3 land[N][N], water[N][N];
    int32_t ox = -U(GRID * CELL / 2) - E * U(CELL);
    int rim = look->far * 256;
    for (int j = 0; j < N; j++) {
        struct v3 p = to_eye(ox, 0, ox + j * U(CELL));
        for (int i = 0; i < N; i++) {
            water[j][i] = (struct v3){ p.x + (eye.m[0][0] * i >> 2), p.y + (eye.m[1][0] * i >> 2), p.z + (eye.m[2][0] * i >> 2) };
            int gi = i - E, gj = j - E;
            int32_t h = gi < 0 || gj < 0 || gi > GRID || gj > GRID ? -U(20) : ground[gj][gi];
            land[j][i] = (struct v3){ water[j][i].x + (int32_t)((int64_t)h * eye.m[0][1] >> 14), water[j][i].y + (int32_t)((int64_t)h * eye.m[1][1] >> 14),
                                      water[j][i].z + (int32_t)((int64_t)h * eye.m[2][1] >> 14) };
        }
    }
    int wide = fl_w / 2 + 8;
    for (int j = 0; j < N - 1; j++)
        for (int i = 0; i < N - 1; i++) {
            const struct v3 *w = &water[j][i];
            if (w->z > rim + U(24) || w->z < -U(130) || (int64_t)(ABS(w->x) - U(CELL * 3 / 2 + 110)) * fl_f > (int64_t)MAX(w->z + U(CELL), 0) * wide)
                continue;
            int gi = i - E, gj = j - E;
            bool map = gi >= 0 && gj >= 0 && gi < GRID && gj < GRID;
            int32_t lo = -U(20), hi = -U(20);
            if (map) {
                int32_t a = ground[gj][gi], b = ground[gj][gi + 1], c = ground[gj + 1][gi], d = ground[gj + 1][gi + 1];
                lo = MIN(MIN(a, b), MIN(c, d)), hi = MAX(MAX(a, b), MAX(c, d));
            }
            if (hi > -U(1)) {
                const struct v3 *a = &land[j][i], *b = &land[j][i + 1], *c = &land[j + 1][i], *d = &land[j + 1][i + 1];
                int f = haze((a->z + b->z + c->z) / 3), g = haze((b->z + c->z + d->z) / 3);
                if (f < 256)
                    tri(a, b, c, rgb_mix(paint[gj][gi][0], look->fog, f), 256);
                if (g < 256)
                    tri(b, c, d, rgb_mix(paint[gj][gi][1], look->fog, g), 256);
            }
            if (lo < 0) {
                const struct v3 *b = &water[j][i + 1], *c = &water[j + 1][i], *d = &water[j + 1][i + 1];
                int near = MAX(0, MIN(256, (lo + U(14)) * 256 / U(14)));
                for (int k = 0; k < 2; k++) {
                    int f = haze(k ? d->z : w->z);
                    if (f >= 256)
                        continue;
                    int q = (int)(hash2(i, j, k) & 65535), sh = fsin(q + (int)fl_clock * 260) + fsin(q * 3 + (int)fl_clock * 170);        /* it glimmers */
                    uint32_t col = rgb_mix(rgb_mix(look->deep, look->shallow, near), 0xffffff, MAX(0, 14 + (sh >> 10) + (sh > 29000 ? 40 : 0)) >> (fl_world == 3));
                    tri(k ? b : w, k ? c : b, k ? d : c, rgb_mix(col, look->fog, f), 256);
                }
            }
        }
}

static void draw_plane(void)
{
    static const int16_t p[12][3] = { { 0, 0, 500 }, { -340, 70, -300 }, { -34, 40, -300 }, { 34, 40, -300 }, { 340, 70, -300 }, { 0, -140, -280 },
                                      { -258, 54, -108 }, { 258, 54, -108 }, { -240, 62, -300 }, { 240, 62, -300 }, { -194, 46, 44 }, { 194, 46, 44 } };
    static const struct { uint8_t a, b, c; uint32_t col; } f[] = {
        { 0, 10, 2, 0xfdfcf6 }, { 10, 8, 2, 0xfdfcf6 }, { 0, 3, 11, 0xfdfcf6 }, { 11, 3, 9, 0xfdfcf6 },
        { 10, 6, 8, 0xe04848 }, { 6, 1, 8, 0x3c64c8 }, { 11, 9, 7, 0xe04848 }, { 7, 9, 4, 0x3c64c8 },          /* airmail edges */
        { 0, 2, 5, 0xe8e6de }, { 0, 5, 3, 0xe8e6de } };
    int y = me.yaw >> 8, sy = fsin(y), cy = fcos(y), sp = fsin(me.pitch >> 8), cp = fcos(me.pitch >> 8), sr = fsin(me.roll >> 8), cr = fcos(me.roll >> 8);
    int flutter = fsin((int)fl_clock * 2100) >> 11;
    struct v3 w[12], v[12];
    int32_t px = me.x >> 8, py = me.y >> 8, pz = me.z >> 8;
    for (int i = 0; i < 12; i++) {
        int64_t x = p[i][0], h = p[i][1] + (ABS(p[i][0]) > 200 ? flutter : 0), z = p[i][2], t;
        t = (x * cr + h * sr) >> 14, h = (h * cr - x * sr) >> 14, x = t;        /* lean, then nose, then heading */
        t = (h * cp + z * sp) >> 14, z = (z * cp - h * sp) >> 14, h = t;
        w[i] = (struct v3){ px + (int32_t)((x * cy + z * sy) >> 14), py + (int32_t)h, pz + (int32_t)((z * cy - x * sy) >> 14) };
        v[i] = to_eye(w[i].x, w[i].y, w[i].z);
    }
    for (int i = 0; i < (int)ARRAY_SIZE(f); i++) {
        const struct v3 *a = &w[f[i].a], *b = &w[f[i].b], *c = &w[f[i].c];
        int ux = b->x - a->x, uy = b->y - a->y, uz = b->z - a->z, vx = c->x - a->x, vy = c->y - a->y, vz = c->z - a->z;
        int nx = (uy * vz - uz * vy) >> 6, ny = (uz * vx - ux * vz) >> 6, nz = (ux * vy - uy * vx) >> 6;
        if ((int64_t)nx * (eye.x - a->x) + (int64_t)ny * (eye.y - a->y) + (int64_t)nz * (eye.z - a->z) < 0)
            nx = -nx, ny = -ny, nz = -nz;       /* the side we see */
        uint32_t l = lit(nx, ny, nz);
        tri(&v[f[i].a], &v[f[i].b], &v[f[i].c], rgb_mul(f[i].col, fl_world == 3 ? rgb_mix(l, 0x808080, 130) : rgb_mix(l, 0x808080, 60)), 256);
    }
    struct v3 g[8], m;                          /* its shadow */
    int32_t fl = floor_at(px, pz), up = py - fl;
    int dark = 110 - (int)(up / U(1)) * 2;
    if (dark > 10) {
        m = to_eye(px, fl + 60, pz);
        for (int i = 0; i < 8; i++) {
            int32_t x = px + (U(3) / 2 * fsin(i * 8192) >> 14), z = pz + (U(3) / 2 * fcos(i * 8192) >> 14);
            g[i] = to_eye(x, floor_at(x, z) + 60, z);
        }
        for (int i = 0; i < 8; i++)
            tri(&m, &g[i], &g[(i + 1) % 8], 0x101828, dark);
    }
}

static void draw_world(void);
/* One frame, into fl_px. The eye is where cam is. */
static void fl_draw(uint32_t *px, int w, int h, int stride)
{
    fl_px = px;
    fl_w = MIN(w, FL_MAXW);
    fl_h = MIN(h, FL_MAXH);
    fl_stride = stride;
    fl_f = fl_w * 3 / 4;
    fl_tris = 0;
    if (cam.nose) {
        eye.x = me.x >> 8, eye.y = (me.y >> 8) + 80, eye.z = me.z >> 8;
        eye_look(me.yaw >> 8, me.pitch >> 8, me.roll >> 9);
    } else {
        eye.x = cam.x >> 8, eye.y = cam.y >> 8, eye.z = cam.z >> 8;
        eye_look(cam.yaw >> 8, (cam.pitch >> 8) - 1100, cam.roll >> 8);
    }
    draw_sky();
    if (fl_chip) {
        fl_listing = true, fl_nv = fl_nb = 0;
        draw_world();
        fl_listing = false;
        if (fl_chip_draw())
            return;
        fl_tris = 0;                    /* it would not: as without one */
    }
    memset(fl_z, 0, (size_t)fl_w * (size_t)fl_h * 4);
    draw_world();
}

static void draw_world(void)
{
    draw_land();
    for (int i = 0; i < nthings; i++) {
        const struct thing *t = &things[i];
        int32_t dx = (t->x - eye.x) >> 8, dz = (t->z - eye.z) >> 8, y = t->y;
        int reach = t->mesh <= M_PALM || t->mesh == M_CACTUS || t->mesh == M_ROCK ? 560 : look->far;
        if (dx * dx + dz * dz > reach * reach)
            continue;
        if (t->mesh == M_BOAT)
            y += fsin((int)fl_clock * 300 + i * 9000) >> 9;
        if (t->mesh == M_BALLOON)
            y += fsin((int)fl_clock * 90 + i * 9000) >> 5;
        show_mesh(t->mesh, t->x, y, t->z, t->yaw, 0, t->size, 0, 256);
        if (t->mesh == M_MILL)
            show_mesh(M_SAILS, t->x + (U(4) * fsin(t->yaw) >> 14), y + U(16), t->z + (U(4) * fcos(t->yaw) >> 14), t->yaw, (int)fl_clock * 230 | 1, t->size, 0, 256);
    }
    for (int k = me.next; k < nrings && k < me.next + 4; k++) {
        uint32_t gold = fsin((int)fl_clock * 900) > 0 ? 0xffd040 : 0xffc020;
        show_mesh(M_RING, rings[k].x, rings[k].y, rings[k].z, rings[k].yaw, 0, 256,
                  k == me.next ? (fl_world == 3 ? 0xfff0a0 : gold) : k == me.next + 1 ? 0xf49c50 : 0xd0d8e8, 256);
    }
    for (int k = 0; k < FL_STARS; k++)
        if (!stars[k].got)
            show_mesh(M_STAR, stars[k].x, stars[k].y, stars[k].z, (int)fl_clock * 700 + k * 5000, 0, 300, fl_world == 3 ? 0xfff8b0 : 0xffe040, 256);
    for (int k = 0; k < FL_THERMS; k++)         /* rising air: a loose spiral of specks */
        for (int i = 0; i < 46; i++) {
            int up = (int)((hash2(i, k, 4) + fl_clock * 70) % (uint32_t)therms[k].top), a = (int)(hash2(i, k, 5) & 65535) + (int)fl_clock * 240, r = 10 + i % 15;
            speck(therms[k].x + (r * fsin(a) >> 6), floor_at(therms[k].x, therms[k].z) + up, therms[k].z + (r * fcos(a) >> 6), 55, 0xffffff, 120);
        }
    if (fl_world == 2)
        for (int i = 0; i < 160; i++) {         /* snow, always about the eye */
            int32_t s = U(80), x = (int32_t)(hash2(i, 1, 6) % (uint32_t)s), z = (int32_t)(hash2(i, 2, 6) % (uint32_t)s), y = (int32_t)((hash2(i, 3, 6) - fl_clock * 34) % (uint32_t)s);
            x = eye.x - s / 2 + (int32_t)((uint32_t)(x - eye.x + (1 << 28) + (fsin((int)fl_clock * 200 + i * 900) >> 6)) % (uint32_t)s);
            z = eye.z - s / 2 + (int32_t)((uint32_t)(z - eye.z + (1 << 28)) % (uint32_t)s);
            y = eye.y - s / 2 + (int32_t)((uint32_t)(y - eye.y + (1 << 28)) % (uint32_t)s);
            speck(x, y, z, 26, 0xffffff, 210);
        }
    if (me.state != FL_FALLEN && !cam.nose)
        draw_plane();
    for (int i = 0; i < nbits; i++)
        speck(bits[i].x, bits[i].y, bits[i].z, 24, bits[i].c, MIN(bits[i].life * 12, 255));
    if (fl_world == 3)                          /* the lighthouse's beam, last: one sees through it */
        for (int i = 0; i < nthings; i++)
            if (things[i].mesh == M_LIGHT) {
                const struct thing *t = &things[i];
                int32_t y = t->y + (U(47) * t->size >> 9);
                for (int k = 0; k < 2; k++)
                    for (int e = 0; e < 3; e++) {
                        int a = (int)fl_clock * 110 + k * 32768;
                        struct v3 p = to_eye(t->x, y, t->z), q = to_eye(t->x + 5 * fsin(a - 500 - 260 * e), y - U(6), t->z + 5 * fcos(a - 500 - 260 * e)),
                                  r = to_eye(t->x + 5 * fsin(a + 500 + 260 * e), y + U(6), t->z + 5 * fcos(a + 500 + 260 * e));
                        tri(&p, &q, &r, 0xfff4c0, 26);
                    }
            }
}
