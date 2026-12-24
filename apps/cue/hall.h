#pragma once
/*
 * The hall in three dimensions (original): the room, the table and the balls
 * from any eye, dot by dot and without help from a 3D chip. The table is
 * mostly level planes, and along a row of dots a level plane is equally far
 * away, which makes it quick; the rest is flat shapes drawn from the back to
 * the front. Lengths here are sixteenths of a mm.
 */
#include "apps/cue/play.h"
#include "apps/cue/stick.h"

#define UN(v) ((int32_t)((v) / 4096))           /* the table's lengths in ours */
enum { M16 = 16, NEAR16 = 70 * 16, NOSE_UP = 36 * 16, TOP_UP = 40 * 16, SKIRT = -230 * 16, FLOOR = -860 * 16, PAD = 52 * 16, WOOD = 150 * 16 };
struct p3 { int32_t x, y, z; };
static struct {
    struct p3 at;
    int32_t yaw, pitch;                 /* pitch: how far down it looks */
    int32_t r[3], u[3], f[3];           /* of 1 << 14 */
    int focal, cx, cy;                  /* dots */
} eye;

static void eye_turn(int32_t yaw, int32_t pitch)
{
    int32_t sy_ = q_sin(yaw) >> 16, cy_ = q_cos(yaw) >> 16, sp = q_sin(pitch) >> 16, cp = q_cos(pitch) >> 16;
    eye.yaw = yaw, eye.pitch = pitch;
    eye.r[0] = sy_, eye.r[1] = -cy_, eye.r[2] = 0;
    eye.f[0] = cy_ * cp >> 14, eye.f[1] = sy_ * cp >> 14, eye.f[2] = -sp;
    eye.u[0] = cy_ * sp >> 14, eye.u[1] = sy_ * sp >> 14, eye.u[2] = cp;
}
static struct p3 seen(struct p3 p)      /* right, up, ahead of the eye */
{
    int64_t x = p.x - eye.at.x, y = p.y - eye.at.y, z = p.z - eye.at.z;
    return (struct p3){ (int32_t)((x * eye.r[0] + y * eye.r[1] + z * eye.r[2]) >> 14), (int32_t)((x * eye.u[0] + y * eye.u[1] + z * eye.u[2]) >> 14),
                        (int32_t)((x * eye.f[0] + y * eye.f[1] + z * eye.f[2]) >> 14) };
}
static int flat_x(struct p3 s) { return (int)MAX(-(1 << 19), MIN(1 << 19, eye.cx * 16 + (int64_t)s.x * eye.focal * 16 / s.z)); }
static int flat_y(struct p3 s) { return (int)MAX(-(1 << 19), MIN(1 << 19, eye.cy * 16 - (int64_t)s.y * eye.focal * 16 / s.z)); }

/* A flat shape, cut off where it comes too near; c0 at its top on the picture, c1 at its foot. */
static void shape(const struct p3 *p, int n, uint32_t c0, uint32_t c1, int alpha)
{
    struct p3 last = seen(p[n - 1]);
    int out = 0;
    cv_begin();
    for (int i = 0; i < n; i++) {
        struct p3 s = seen(p[i]);
        if ((s.z >= NEAR16) != (last.z >= NEAR16)) {
            int64_t t = NEAR16 - last.z, d = s.z - last.z;
            struct p3 m = { (int32_t)(last.x + (s.x - last.x) * t / d), (int32_t)(last.y + (s.y - last.y) * t / d), NEAR16 };
            cv_pt(flat_x(m), flat_y(m));
            out++;
        }
        if (s.z >= NEAR16) {
            cv_pt(flat_x(s), flat_y(s));
            out++;
        }
        last = s;
    }
    if (out < 3)
        return;
    cv_close();
    cv_fill_at(c0, c1, alpha, 0, 0);
}
static void quad3(struct p3 a, struct p3 b, struct p3 c, struct p3 d, uint32_t c0, uint32_t c1, int alpha) { shape((struct p3[]){ a, b, c, d }, 4, c0, c1, alpha); }
static void disc3(int64_t x, int64_t y, int32_t z, int64_t r, uint32_t c, int alpha)
{
    struct p3 p[24];
    for (int i = 0; i < 24; i++)
        p[i] = (struct p3){ (int32_t)(x + (r * q_cos(i * (FULL / 24)) >> 30)), (int32_t)(y + (r * q_sin(i * (FULL / 24)) >> 30)), z };
    shape(p, 24, c, c, alpha);
}
static void strip3(int64_t x0, int64_t y0, int64_t x1, int64_t y1, int wide, uint32_t c, int alpha)     /* a line on the cloth */
{
    int64_t dx = x1 - x0, dy = y1 - y0, l = MAX(q_len(dx, dy), 1), nx = -dy * wide / 2 / l, ny = dx * wide / 2 / l;
    quad3((struct p3){ (int32_t)(x0 + nx), (int32_t)(y0 + ny), 0 }, (struct p3){ (int32_t)(x1 + nx), (int32_t)(y1 + ny), 0 }, (struct p3){ (int32_t)(x1 - nx), (int32_t)(y1 - ny), 0 },
          (struct p3){ (int32_t)(x0 - nx), (int32_t)(y0 - ny), 0 }, c, c, alpha);
}

/* ---- level planes, a row at a time ---- */
enum { LX = 512, LY = 256, LM = 7 * 16 };       /* the light on the cloth: a dot to each 7 mm, and its nap */
static uint8_t light[LX * LY], nap[64 * 64];
static uint32_t cloth_ramp[256], floor_ramp[256];
static int lit_for = -1, lit_kind = -1;
static void light_hall(void)
{
    uint32_t c = cloth();
    int w = UN(tb.w), h = UN(tb.h);
    for (int y = 0; y < LY; y++)
        for (int x = 0; x < LX; x++) {
            int l = 0;
            for (int n = 0; n < LAMPS; n++) {
                int dx = (x * LM - w * (2 * n + 1) / 6) / 16, dy = (y * LM - 60 * 16 - h / 2) / 16;
                dx += 60;
                l += (int)(168000000 / (dx * dx + dy * dy * 5 / 4 + 620000));
            }
            light[y * LX + x] = (uint8_t)MIN(l * 7 / 16 + 34, 236);
        }
    for (int i = 0; i < 64 * 64; i++)
        nap[i] = (uint8_t)(q_rand(12));
    for (int i = 0; i < 256; i++) {
        cloth_ramp[i] = __builtin_bswap32(i > 160 ? cv_mix(c, 0xffffff, (i - 160) / 2) : cv_mix(0x02100a, c, 40 + i * 216 / 160));
        floor_ramp[i] = __builtin_bswap32(cv_mix(0x0a0608, 0x7a3a34, i));
    }
    lit_for = prefs.cloth, lit_kind = g.kind;
}
/* Where the row y of dots meets the level z: its left end in the world and the step to the next dot, of 65536. */
static bool row_on(int y, int32_t z, int64_t *x, int64_t *yy, int64_t *dx, int64_t *dy)
{
    int64_t up = eye.cy - y, down = -((int64_t)eye.f[2] * eye.focal + eye.u[2] * up);  /* how fast it falls, going one focal length ahead */
    if (down <= 1 << 14)
        return false;
    int64_t t = ((int64_t)(eye.at.z - z) << 20) / down;        /* of 1 << 20, times 1 / (1 << 14) */
    if (t <= 0 || t > 400ll * 16 * 100000)
        return false;
    int64_t ax = (int64_t)eye.f[0] * eye.focal + eye.u[0] * up - (int64_t)eye.r[0] * eye.cx, ay = (int64_t)eye.f[1] * eye.focal + eye.u[1] * up - (int64_t)eye.r[1] * eye.cx;
    *x = (int64_t)eye.at.x * 65536 + (ax * t >> 4), *yy = (int64_t)eye.at.y * 65536 + (ay * t >> 4);
    *dx = eye.r[0] * t >> 4, *dy = eye.r[1] * t >> 4;
    return true;
}
/* The part of that row that is the bed of the table. */
static void bed_part(int64_t x, int64_t y, int64_t dx, int64_t dy, int64_t *from, int64_t *to)
{
    *from = 0, *to = cv->w;
    for (int k = 0; k < 2; k++) {
        int64_t a = k ? y : x, d = k ? dy : dx, lo = -60ll * 16 * 65536, hi = (int64_t)(UN(k ? tb.h : tb.w) + 60 * 16) << 16;
        if (q_abs(d) < 4) {
            if (a < lo || a > hi)
                *to = 0;
            continue;
        }
        int64_t t0 = (lo - a) / d, t1 = (hi - a) / d;
        *from = MAX(*from, MIN(t0, t1) + 1), *to = MIN(*to, MAX(t0, t1));
    }
}
static void draw_floor(void)
{
    int mx = UN(tb.w) / 2, my = UN(tb.h) / 2;
    for (int y = 0; y < cv->h; y++) {
        int64_t x, yy, dx, dy;
        if (!row_on(y, FLOOR, &x, &yy, &dx, &dy)) {
            cv_rect(0, y, cv->w, 1, 0x0a0810);
            continue;
        }
        uint32_t *p = &cv_px[y * cv->w];
        int64_t bx, by, bdx, bdy, from = 0, to = 0;     /* what the cloth will cover */
        if (row_on(y, 0, &bx, &by, &bdx, &bdy))
            bed_part(bx, by, bdx, bdy, &from, &to);
        for (int i = 0; i + 1 < cv->w; i += 2, x += 2 * dx, yy += 2 * dy) {
            if (i >= from && i + 2 <= to) {
                int skip = (int)(to - i) / 2 * 2;
                x += skip * dx, yy += skip * dy, i += skip;
                if (i + 1 >= cv->w)
                    break;
            }
            int wx = (int)((x >> 16) - mx) >> 4, wy = (int)((yy >> 16) - my) >> 4;     /* mm from the middle */
            int64_t dd = (int64_t)wx * wx + (int64_t)wy * wy * 3 / 2;
            int l = (int)(560000000 / (dd + 3200000)), u = (wx + wy) & 511, v = (wx - wy) & 511;
            if (u < 26 || v < 26)
                l = l * 3 / 4;
            else if (ABS(u - 268) + ABS(v - 268) < 70)
                l = l * 5 / 4;
            p[i] = p[i + 1] = floor_ramp[MIN(l, 255)];
        }
    }
}
static void draw_bed(void)
{
    for (int y = 0; y < cv->h; y++) {
        int64_t x, yy, dx, dy;
        if (!row_on(y, 0, &x, &yy, &dx, &dy))
            continue;
        uint32_t *p = &cv_px[y * cv->w];
        int64_t from, to;
        bed_part(x, yy, dx, dy, &from, &to);
        x += dx * from + (60ll * 16 << 16), yy += dy * from + (60ll * 16 << 16);
        uint64_t u = (uint64_t)x, v = (uint64_t)yy;
        for (int64_t i = from; i < to;) {       /* four dots to each look at the light; 236 + 11 is as bright as it gets */
            int l = light[MIN((uint32_t)(v >> 16) / LM, LY - 1u) * LX + MIN((uint32_t)(u >> 16) / LM, LX - 1u)];
            for (int64_t end = MIN(i + 4, to); i < end; i++, u += (uint64_t)dx, v += (uint64_t)dy)
                p[i] = cloth_ramp[l + nap[(v >> 14 & 63 * 64) + (u >> 20 & 63)]];
        }
    }
}

/* ---- the room ---- */
static void wall(struct p3 a, struct p3 b)      /* panelled to a rail, papered above */
{
    int64_t dx = b.x - a.x, dy = b.y - a.y;
    if ((a.x - (int64_t)eye.at.x) * dy - (a.y - (int64_t)eye.at.y) * dx <= 0)
        return;                         /* seen from behind */
    enum { RAILZ = 250 * 16, UPZ = 2300 * 16 };
#define ON(t, z_) ((struct p3){ (int32_t)(a.x + dx * (t) / 1000), (int32_t)(a.y + dy * (t) / 1000), z_ })
    quad3(ON(0, RAILZ), ON(1000, RAILZ), ON(1000, UPZ), ON(0, UPZ), 0x181220, 0x5a3246, 255);
    for (int i = 0; i < 40; i += 2)
        quad3(ON(i * 25, RAILZ), ON(i * 25 + 25, RAILZ), ON(i * 25 + 25, UPZ), ON(i * 25, UPZ), 0x1e1626, 0x683a50, 255);
    quad3(ON(0, FLOOR), ON(1000, FLOOR), ON(1000, RAILZ), ON(0, RAILZ), 0x4a2614, 0x1c0e08, 255);
    for (int i = 0; i < 12; i++) {
        int t = i * 1000 / 12;
        quad3(ON(t + 10, FLOOR + 200 * 16), ON(t + 73, FLOOR + 200 * 16), ON(t + 73, RAILZ - 130 * 16), ON(t + 10, RAILZ - 130 * 16), 0x2c1408, 0x140a06, 255);
        quad3(ON(t + 13, FLOOR + 230 * 16), ON(t + 70, FLOOR + 230 * 16), ON(t + 70, RAILZ - 160 * 16), ON(t + 13, RAILZ - 160 * 16), 0x5a3018, 0x2a140a, 255);
    }
    quad3(ON(0, RAILZ - 40 * 16), ON(1000, RAILZ - 40 * 16), ON(1000, RAILZ + 40 * 16), ON(0, RAILZ + 40 * 16), 0x8a5228, 0x3a1c0c, 255);
    static const uint32_t art[4][2] = { { 0x50708c, 0x2c5030 }, { 0x8c6848, 0x4c3424 }, { 0x44588c, 0x20283c }, { 0x7c3c44, 0x2c1a20 } };
    for (int i = 0; i < 4; i++) {       /* pictures of the champions, too dark to make out */
        int t = 90 + i * 230;
        quad3(ON(t, 620 * 16), ON(t + 120, 620 * 16), ON(t + 120, 1420 * 16), ON(t, 1420 * 16), 0xa8803c, 0x5a3c14, 255);
        quad3(ON(t + 8, 670 * 16), ON(t + 112, 670 * 16), ON(t + 112, 1370 * 16), ON(t + 8, 1370 * 16), art[i][0], art[i][1], 255);
        struct p3 him[16];
        static const int8_t coat[10][2] = { { -34, 0 }, { 34, 0 }, { 31, 22 }, { 22, 33 }, { 8, 38 }, { -8, 38 }, { -22, 33 }, { -31, 22 } };      /* thousandths of the wall; hundredths of a metre */
        for (int k = 0; k < 8; k++)
            him[k] = ON(t + 60 + coat[k][0], (670 + coat[k][1] * 10) * 16);
        shape(him, 8, 0x24222c, 0x121018, 255);
        shape((struct p3[]){ ON(t + 52, 1048 * 16), ON(t + 68, 1048 * 16), ON(t + 60, 880 * 16) }, 3, 0xe8e4dc, 0xb0a8a0, 255);
        for (int k = 0; k < 16; k++)
            him[k] = ON(t + 60 + (q_cos(k * (FULL / 16)) >> 20) * (11 + i % 2) / 1024, (1150 + (int32_t)((q_sin(k * (FULL / 16)) >> 20) * 118 / 1024)) * 16);
        shape(him, 16, i == 2 ? 0x50301c : i == 1 ? 0xb8b4ac : 0x30241c, 0x8a6448, 255);
        for (int k = 0; k < 16; k++)
            him[k] = ON(t + 60 + (q_cos(k * (FULL / 16)) >> 20) * 10 / 1024, (1122 + (int32_t)((q_sin(k * (FULL / 16)) >> 20) * 90 / 1024)) * 16);
        shape(him, 16, 0xd0a888, 0x96705a, 255);
    }
#undef ON
}
static void draw_room(void)
{
    draw_floor();
    int x0 = -3400 * 16, y0 = -3000 * 16, x1 = UN(tb.w) - x0, y1 = UN(tb.h) - y0;
    struct p3 a = { x0, y0, 0 }, b = { x1, y0, 0 }, c = { x1, y1, 0 }, d = { x0, y1, 0 };
    wall(a, b), wall(b, c), wall(c, d), wall(d, a);
}
static void draw_lamps(void)            /* the long shade over the table, seen from below */
{
    if (eye.at.z > (LAMP_UP - 60) * 16)
        return;
    int w = UN(tb.w), h = UN(tb.h), lo = LAMP_UP * 16, hi = lo + 230 * 16, order = eye.f[0] > 0;
    for (int k = 0; k < LAMPS; k++) {
        int n = order ? LAMPS - 1 - k : k, x = w * (2 * n + 1) / 6, y = h / 2, a = 430 * 16, b = 300 * 16, c = 330 * 16, d = 120 * 16;
        struct p3 l[4] = { { x - a, y - b, lo }, { x + a, y - b, lo }, { x + a, y + b, lo }, { x - a, y + b, lo } };
        struct p3 t[4] = { { x - c, y - d, hi }, { x + c, y - d, hi }, { x + c, y + d, hi }, { x - c, y + d, hi } };
        quad3((struct p3){ x - 6 * 16, y, hi }, (struct p3){ x + 6 * 16, y, hi }, (struct p3){ x + 6 * 16, y, 2300 * 16 }, (struct p3){ x - 6 * 16, y, 2300 * 16 }, 0x18141c, 0x302830, 255);
        shape(l, 4, 0xfff4c4, 0xffe8a0, 255);
        for (int i = 0; i < 4; i++) {   /* the sides that face this way */
            int j = (i + 1) % 4;
            if ((l[i].x - (int64_t)eye.at.x) * (l[j].y - l[i].y) - (l[i].y - (int64_t)eye.at.y) * (l[j].x - l[i].x) > 0)
                quad3(l[i], l[j], t[j], t[i], i & 1 ? 0x145038 : 0x1c6a48, i & 1 ? 0x0c3424 : 0x124a32, 255);
        }
    }
}

/* ---- the table's woodwork and cushions ---- */
static struct p3 rim(const struct nose *s, int64_t along, int64_t out, int32_t z)      /* along the cushion, and so far out from its nose */
{
    int32_t q = UN(s->at) + (int32_t)(s->side * out);
    return s->along ? (struct p3){ q, (int32_t)along, z } : (struct p3){ (int32_t)along, q, z };
}
static bool beyond(const struct nose *s, int32_t in)    /* is the eye out past this side? */
{
    int64_t p = s->along ? eye.at.x : eye.at.y;
    return (p - UN(s->at)) * s->side > in;
}
static void draw_side(int side_at)      /* 0 1: the long sides, y = 0 and y = h; 2 3: the ends */
{
    const struct nose *first = &tb.nose[side_at < 2 ? side_at * 2 : side_at + 2];
    int parts = side_at < 2 ? 2 : 1;
    int64_t end = UN(first->along ? tb.h : tb.w), out = PAD + WOOD;
    uint32_t c = cloth(), wood0 = side_at < 2 ? 0x9a5228 : 0x86441f, wood1 = side_at < 2 ? 0x7c3e1c : 0x6e3518;
    struct p3 a = rim(first, -out, out, TOP_UP), b = rim(first, end + out, out, TOP_UP);
    if (beyond(first, (int32_t)out)) {  /* its outside */
        struct p3 a1 = a, b1 = b, a2 = a, b2 = b;
        a1.z = b1.z = SKIRT, a2.z = b2.z = SKIRT + 60 * 16;
        quad3(a1, b1, b, a, 0x7a3c1c, 0x3a1a0c, 255);
        quad3(a1, b1, b2, a2, 0x4a2210, 0x2a1208, 255);
        for (int i = 0; i < 2; i++)
            for (int k = 0; k < 2 * parts; k++) {       /* panels */
                int64_t t0 = -out + (end + 2 * out) * (2 * k + 0) / (4 * parts) + 120 * 16, t1 = -out + (end + 2 * out) * (2 * k + 2) / (4 * parts) - 120 * 16;
                int e = i * 14 * 16;
                quad3(rim(first, t0 + e, out, SKIRT + 100 * 16 + e), rim(first, t1 - e, out, SKIRT + 100 * 16 + e), rim(first, t1 - e, out, -20 * 16 - e), rim(first, t0 + e, out, -20 * 16 - e),
                      i ? 0x8a4822 : 0x30140a, i ? 0x4a2210 : 0x200c06, 255);
            }
    }
    quad3(rim(first, -PAD + 10 * 16, PAD - 10 * 16, TOP_UP), rim(first, end + PAD - 10 * 16, PAD - 10 * 16, TOP_UP), b, a, wood0, wood1, 255);
    int64_t lip = out - 14 * 16;
    quad3(rim(first, -lip, lip, TOP_UP), rim(first, end + lip, lip, TOP_UP), b, a, 0xc07840, 0xa86434, 255);
    for (int i = 0; i < parts; i++) {
        const struct nose *s = &first[i];
        int32_t from = UN(s->from), to = UN(s->to), jr = UN(tb.jr);
        struct p3 top[20], low[20];
        int n = 0;
        for (int k = 0; k <= 7; k++, n++) {     /* the nose, from jaw to jaw */
            int32_t t = (7 - k) * (FULL / 28);
            int64_t o = jr - ((int64_t)jr * q_cos(t) >> 30), l = from - ((int64_t)jr * q_sin(t) >> 30);
            top[n] = rim(s, l, o, NOSE_UP), low[n] = rim(s, l + 8 * 16, o + 14 * 16, 0);
        }
        for (int k = 0; k <= 7; k++, n++) {
            int32_t t = k * (FULL / 28);
            int64_t o = jr - ((int64_t)jr * q_cos(t) >> 30), l = to + ((int64_t)jr * q_sin(t) >> 30);
            top[n] = rim(s, l, o, NOSE_UP), low[n] = rim(s, l - 8 * 16, o + 14 * 16, 0);
        }
        struct p3 all[24];
        memcpy(all, top, sizeof(struct p3) * (size_t)n);
        all[n] = rim(s, to + jr + 4 * 16, MAX(PAD, jr), TOP_UP), all[n + 1] = rim(s, from - jr - 4 * 16, MAX(PAD, jr), TOP_UP);
        if (!beyond(s, 0)) {            /* its face, darker, with its shadow on the cloth */
            for (int k = 0; k + 1 < n; k++) {
                struct p3 g0 = low[k], g1 = low[k + 1], h0 = rim(s, 0, -22 * 16, 0);
                if (k == 7) {
                    struct p3 s0 = g0, s1 = g1;
                    if (s->along)
                        s0.x = s1.x = h0.x;
                    else
                        s0.y = s1.y = h0.y;
                    quad3(g0, g1, s1, s0, 0x000000, 0x000000, 70);
                }
                uint32_t e = k == 7 ? cv_mix(c, 0, 118) : cv_mix(c, 0, 150);
                quad3(top[k], top[k + 1], g1, g0, e, cv_mix(e, 0, 90), 255);
            }
        }
        shape(all, n + 2, cv_mix(c, 0xffffff, 22), cv_mix(c, 0, 30), 255);
        quad3(top[7], top[8], rim(s, to, 7 * 16, NOSE_UP), rim(s, from, 7 * 16, NOSE_UP), cv_mix(c, 0xffffff, 80), cv_mix(c, 0xffffff, 64), 255);
        quad3(rim(s, from - 20 * 16, PAD - 6 * 16, TOP_UP), rim(s, to + 20 * 16, PAD - 6 * 16, TOP_UP), rim(s, to + 20 * 16, PAD + 5 * 16, TOP_UP), rim(s, from - 20 * 16, PAD + 5 * 16, TOP_UP), 0x40200e, 0x40200e, 255);
    }
}
/* The mouth of a pocket: the line between its two jaws, and which way is in. */
static void mouth(int i, struct p3 *a, struct p3 *b)
{
    int32_t c = UN(tb.corner), jr = UN(tb.jr) * 6 / 10, w = UN(tb.w), h = UN(tb.h), y = i < 3 ? h : 0, up = i < 3 ? 1 : -1;
    if (i % 3 == 1) {
        *a = (struct p3){ w / 2 - UN(tb.middle) + UN(tb.jr), y + up * UN(tb.jr), TOP_UP }, *b = (struct p3){ w / 2 + UN(tb.middle) - UN(tb.jr), y + up * UN(tb.jr), TOP_UP };
        return;
    }
    int32_t x = i % 3 ? w : 0, in = i % 3 ? -1 : 1;
    *a = (struct p3){ x + in * (c - jr), y + up * jr, TOP_UP }, *b = (struct p3){ x - in * jr, y - up * (c - jr), TOP_UP };
}
static bool pocket_near(int i)          /* is the eye on its far side from the bed? */
{
    struct p3 a, b;
    mouth(i, &a, &b);
    int64_t mx = UN(tb.w) / 2, my = UN(tb.h) / 2, dx = b.x - a.x, dy = b.y - a.y;
    int64_t bed = (mx - a.x) * dy - (my - a.y) * dx, me = (eye.at.x - (int64_t)a.x) * dy - (eye.at.y - (int64_t)a.y) * dx;
    return (bed > 0) != (me > 0);
}
static void draw_pocket(int i, int32_t foot)          /* the hole in the woodwork, with leather round it; foot: how low its open side is seen */
{
    struct p3 a, b, p[40];
    mouth(i, &a, &b);
    int64_t cx = UN(tb.pocket[i].x), cy = UN(tb.pocket[i].y), r = UN(tb.pocket[i].r) + 8 * 16;
    int32_t from = q_angle(a.y - cy, a.x - cx), to = q_angle(b.y - cy, b.x - cx), way = ((to - from) & (FULL - 1));
    int64_t ox = cx - UN(tb.w) / 2, oy = cy - UN(tb.h) / 2;
    int32_t half = from + way / 2;      /* go round the outside */
    if ((q_cos(half) >> 15) * ox + (q_sin(half) >> 15) * oy < 0)
        way -= FULL;
    for (int pass = 0; pass < 3; pass++) {
        int64_t rr = r + (2 - pass) * 9 * 16;
        int n = 0;
        for (int k = 0; k <= 24; k++, n++) {
            int32_t t = from + (int32_t)((int64_t)way * k / 24);
            p[n] = (struct p3){ (int32_t)(cx + (rr * q_cos(t) >> 30)), (int32_t)(cy + (rr * q_sin(t) >> 30)), TOP_UP + 2 * 16 };
        }
        if (pass == 2) {                /* down to the cloth between the jaws */
            struct p3 low[2] = { b, a };
            for (int k = 0; k < 2; k++, n++)
                p[n] = (struct p3){ (int32_t)(cx + (low[k].x - cx) * 9 / 10), (int32_t)(cy + (low[k].y - cy) * 9 / 10), foot };
        }
        shape(p, n, pass == 0 ? 0x2c1a10 : pass == 1 ? 0x9a7244 : 0x0c0808, pass == 0 ? 0x201008 : pass == 1 ? 0x6a4a28 : 0x000000, 255);
    }
}
static void draw_legs(void)
{
    int w = UN(tb.w), h = UN(tb.h), t = 75 * 16;
    quad3((struct p3){ -400 * 16, -400 * 16, FLOOR }, (struct p3){ w + 400 * 16, -400 * 16, FLOOR }, (struct p3){ w + 400 * 16, h + 400 * 16, FLOOR }, (struct p3){ -400 * 16, h + 400 * 16, FLOOR }, 0, 0, 150);
    for (int i = 0; i < 6; i++) {
        int x = i % 3 * w / 2, y = i < 3 ? 60 * 16 : h - 60 * 16;
        struct p3 c[4] = { { x - t, y - t, 0 }, { x + t, y - t, 0 }, { x + t, y + t, 0 }, { x - t, y + t, 0 } };
        for (int k = 0; k < 4; k++) {
            struct p3 a = c[k], b = c[(k + 1) % 4], d = a, e = b;
            if ((a.x - (int64_t)eye.at.x) * (b.y - a.y) - (a.y - (int64_t)eye.at.y) * (b.x - a.x) <= 0)
                continue;
            a.z = b.z = FLOOR, d.z = e.z = SKIRT;
            quad3(a, b, e, d, k & 1 ? 0x5a2c14 : 0x74381a, k & 1 ? 0x241008 : 0x30160a, 255);
        }
    }
}
static void draw_marks(void)
{
    uint32_t c = 0xe8f0e0;
    int32_t x = UN(line_at()), h = UN(tb.h), w = snooker() ? 3 * 16 : 2 * 16;
    for (int i = 0; i < 6; i++) {       /* where the cloth falls away */
        disc3(UN(tb.pocket[i].x), UN(tb.pocket[i].y), 0, UN(tb.pocket[i].r) + 12 * 16, cv_mix(cloth(), 0, 170), 255);
        disc3(UN(tb.pocket[i].x), UN(tb.pocket[i].y), 0, UN(tb.pocket[i].r) + 6 * 16, 0x040404, 255);
    }
    strip3(x, 0, x, h, w, c, snooker() ? 200 : 110);
    if (snooker()) {
        int64_t r = UN(dee());
        for (int i = 0; i < 24; i++) {
            int32_t a = FULL / 4 + i * (FULL / 48), b = a + FULL / 48;
            strip3(x + (r * q_cos(a) >> 30), h / 2 + (r * q_sin(a) >> 30), x + (r * q_cos(b) >> 30), h / 2 + (r * q_sin(b) >> 30), w, c, 200);
        }
    }
    for (int i = snooker() ? YELLOW : BLACK + 1; i <= (snooker() ? BLACK : BLACK + 1); i++) {
        int32_t sx, sy;
        spot_of(i, &sx, &sy);
        disc3(UN(sx), UN(sy), 0, 6 * 16, 0xf0f0e4, 180);
    }
}

/* ---- the balls and the cue ---- */
static void ball3(int32_t x, int32_t y, int32_t z, int who, int fade)  /* the table's lengths but for z */
{
    struct p3 p = { UN(x), UN(y), z }, s = seen(p);
    if (s.z < NEAR16)
        return;
    int64_t dx = p.x - eye.at.x, dy = p.y - eye.at.y, dz = p.z - eye.at.z, d = MAX(q_root((uint64_t)(dx * dx + dy * dy + dz * dz)), 1);
    struct axes v;
    v.f[0] = (int32_t)(dx * 4096 / d), v.f[1] = (int32_t)(dy * 4096 / d), v.f[2] = (int32_t)(dz * 4096 / d);
    int64_t flat = q_len(v.f[0], v.f[1]);
    if (flat < 60)
        v.r[0] = eye.r[0] >> 2, v.r[1] = eye.r[1] >> 2;
    else
        v.r[0] = (int32_t)(v.f[1] * 4096 / flat), v.r[1] = (int32_t)(-v.f[0] * 4096 / flat);
    v.r[2] = 0;
    for (int c = 0; c < 3; c++)
        v.u[c] = (v.r[(c + 1) % 3] * v.f[(c + 2) % 3] - v.r[(c + 2) % 3] * v.f[(c + 1) % 3]) >> 12;
    int r = (int)((int64_t)UN(tb.r) * eye.focal * 16 / s.z);
    int X = flat_x(s), Y = flat_y(s);
    if (X > -r - 16 && Y > -r - 16 && X < cv->w * 16 + r && Y < cv->h * 16 + r)
        ball_draw(X, Y, r, who, &v, cv_mix(cloth(), 0, 60), fade);
}
static void draw_shadows(void)
{
    for (int i = 0; i < g.k.n; i++) {
        const struct ball *b = &g.k.b[i];
        if (!b->on)
            continue;
        int64_t x = UN(b->x), y = UN(b->y), r = UN(tb.r);
        for (int n = 0; n < LAMPS; n++) {       /* one from each lamp, longer the farther away it is */
            int64_t dx = x - lamp_x(n) * 16, dy = y - UN(tb.h) / 2, far = MAX(q_len(dx, dy), 1);
            if (far > 1500 * 16)
                continue;
            disc3(x + dx * r / (LAMP_UP * 16) * 5 / 4, y + dy * r / (LAMP_UP * 16) * 5 / 4, 0, r * 98 / 100, 0, 62);
        }
        disc3(x, y, 0, r * 66 / 100, 0, 110);
    }
}
static void cue3(void)
{
    const struct ball *c = &g.k.b[0];
    int64_t dx = q_cos(aim.a) >> 16, dy = q_sin(aim.a) >> 16, rx = dy, ry = -dx;        /* of 1 << 14 */
    int64_t side = (int64_t)UN(tb.r) * aim.side / 256, up = (int64_t)UN(tb.r) * aim.up / 256;
    int64_t bx = UN(c->x) + (rx * side >> 14), by = UN(c->y) + (ry * side >> 14), bz = UN(tb.r) + up;
    for (int i = 1; i < (int)ARRAY_SIZE(stick); i++) {
        struct p3 e[2], s[2];
        int wide[2];
        for (int k = 0; k < 2; k++) {
            int64_t l = UN(tb.r) + (pull + stick[i - 1 + k].to) * 16;
            e[k] = (struct p3){ (int32_t)(bx - (dx * l >> 14)), (int32_t)(by - (dy * l >> 14)), (int32_t)(bz + l * 95 / 1000) };
            s[k] = seen(e[k]);
            wide[k] = stick[i - 1 + k].wide * 16 / 20;
        }
        for (int cut = 0; cut < 1; cut++) {
            if (s[0].z < NEAR16 && s[1].z < NEAR16)
                break;
            for (int k = 0; k < 2; k++)
                if (s[k].z < NEAR16) {
                    int o = !k;
                    int64_t t = NEAR16 - s[o].z, d = s[k].z - s[o].z;
                    s[k] = (struct p3){ (int32_t)(s[o].x + (s[k].x - s[o].x) * t / d), (int32_t)(s[o].y + (s[k].y - s[o].y) * t / d), NEAR16 };
                    wide[k] = (int)(wide[o] + (wide[k] - wide[o]) * t / d);
                }
            int x0 = flat_x(s[0]), y0 = flat_y(s[0]), x1 = flat_x(s[1]), y1 = flat_y(s[1]);
            int64_t w0 = (int64_t)wide[0] * eye.focal * 16 / s[0].z, w1 = (int64_t)wide[1] * eye.focal * 16 / s[1].z, l = MAX(q_len(x1 - x0, y1 - y0), 1);
            int64_t nx = -(int64_t)(y1 - y0), ny = x1 - x0;
            static const struct { int8_t a, b; uint8_t white, black; } band[] = { { -100, 100, 0, 90 }, { -72, 76, 0, 0 }, { -50, -6, 90, 0 } };     /* across it, of 100 */
            for (int n = 0; n < 3; n++) {
                cv_begin();
                cv_pt((int)(x0 + nx * w0 * band[n].a / 100 / l), (int)(y0 + ny * w0 * band[n].a / 100 / l));
                cv_pt((int)(x1 + nx * w1 * band[n].a / 100 / l), (int)(y1 + ny * w1 * band[n].a / 100 / l));
                cv_pt((int)(x1 + nx * w1 * band[n].b / 100 / l), (int)(y1 + ny * w1 * band[n].b / 100 / l));
                cv_pt((int)(x0 + nx * w0 * band[n].b / 100 / l), (int)(y0 + ny * w0 * band[n].b / 100 / l));
                cv_close();
                uint32_t k = cv_mix(cv_mix(stick[i].c, 0xffffff, band[n].white), 0, band[n].black);
                cv_fill(k, k);
            }
        }
    }
}
static void aim3(void)                  /* where it will go, on the cloth */
{
    const struct ball *c = &g.k.b[0];
    int what;
    int64_t d = way_ahead(aim.a, &what), nx = q_cos(aim.a), ny = q_sin(aim.a), gx = c->x + (nx * d >> 30), gy = c->y + (ny * d >> 30);
    bool bad = what && !ball_on(what) && !(g.opening && g.kind == G_EIGHT);
    int64_t s0 = tb.r * 2, s1 = d - tb.r;
    if (s1 > s0)
        strip3(UN(c->x + (nx * s0 >> 30)), UN(c->y + (ny * s0 >> 30)), UN(c->x + (nx * s1 >> 30)), UN(c->y + (ny * s1 >> 30)), 4 * 16, 0xffffff, 80);
    uint32_t col = bad ? 0xff5040 : 0xffffff;
    for (int i = 0; i < 20; i++) {
        int32_t a = i * (FULL / 20), b = a + FULL / 20;
        int64_t r = tb.r * 9ll / 10;
        strip3(UN(gx + (r * q_cos(a) >> 30)), UN(gy + (r * q_sin(a) >> 30)), UN(gx + (r * q_cos(b) >> 30)), UN(gy + (r * q_sin(b) >> 30)), 5 * 16, col, 170);
    }
    if (!what || bad)
        return;
    const struct ball *b = &g.k.b[what];
    int64_t ox = b->x - gx, oy = b->y - gy, n = MAX(q_len(ox, oy), 1), full = (ox * nx + oy * ny) / n, l = tb.r + 60 * MM + full * 260 / (1 << 30) * MM;
    strip3(UN(b->x + ox * tb.r / n), UN(b->y + oy * tb.r / n), UN(b->x + ox * l / n), UN(b->y + oy * l / n), 6 * 16, 0xffe080, 170);
}

static void hall_draw(bool cue, bool lines)
{
    if (lit_for != prefs.cloth || lit_kind != g.kind)
        light_hall();
    draw_room();
    draw_legs();
    bool out[4], hole[6];
    for (int i = 0; i < 4; i++)
        out[i] = beyond(&tb.nose[i < 2 ? i * 2 : i + 2], 0);
    draw_bed();
    draw_marks();
    if (lines)
        aim3();
    draw_shadows();
    for (int i = 0; i < 4; i++)
        if (!out[i])
            draw_side(i);
    for (int i = 0; i < 6; i++)
        if (!(hole[i] = pocket_near(i)))
            draw_pocket(i, 0);
    for (int i = 0; i < 6; i++)         /* those on their way down */
        if (sinking[i].t > 0) {
            const struct pocket *p = &tb.pocket[sinking[i].at];
            int t = 20 - sinking[i].t;
            ball3((int32_t)(sinking[i].x + (int64_t)(p->x - sinking[i].x) * t / 20), (int32_t)(sinking[i].y + (int64_t)(p->y - sinking[i].y) * t / 20), UN(tb.r) - t * t * 4, sinking[i].who, MIN(256, (20 - t) * 30));
        }
    int8_t order[BALLS];
    int32_t far[BALLS];
    int n = 0;
    for (int i = 0; i < g.k.n; i++) {
        if (!g.k.b[i].on)
            continue;
        int32_t z = seen((struct p3){ UN(g.k.b[i].x), UN(g.k.b[i].y), UN(tb.r) }).z;
        int at = n++;
        for (; at && far[at - 1] < z; at--)
            far[at] = far[at - 1], order[at] = order[at - 1];
        far[at] = z, order[at] = (int8_t)i;
    }
    bool behind = ((int64_t)eye.f[0] * (q_cos(aim.a) >> 16) + (int64_t)eye.f[1] * (q_sin(aim.a) >> 16)) > 0;
    cue = cue && g.k.b[0].on;
    for (int i = 0; i < n; i++) {
        const struct ball *b = &g.k.b[order[i]];
        if (cue && !behind && !order[i])
            cue3();
        ball3(b->x, b->y, UN(tb.r), order[i], 256);
    }
    for (int i = 0; i < 4; i++)
        if (out[i])
            draw_side(i);
    for (int i = 0; i < 6; i++)
        if (hole[i])
            draw_pocket(i, TOP_UP);
    if (cue && behind)
        cue3();
    draw_lamps();
}
