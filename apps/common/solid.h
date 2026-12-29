#pragma once
/*
 * Solid shapes in whole numbers (first in Paper Wings, 0.92; original): sines
 * and roots, the eye, and triangles with a depth buffer of 1/z, or listed for
 * the 3D chip. The program says first how big a picture may be (FL_MAXW,
 * FL_MAXH) and gives fl_chip_draw. Lengths are 1/256 of a unit; angles are
 * 65536 to the turn, sines 16384 to the one. x is east, y up, z north; a
 * heading of 0 is north and grows clockwise.
 */
#define U(n) ((n) * 256)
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
