#pragma once
/*
 * Must Be This Tall: what it all looks like (original; docs/TALL.md). A
 * picture of 640 by 360 dots of 256 colours, seen from the corner, as in
 * Bedpan Alley: every dot of a ride knows how near it is, so the rails can
 * go through the legs of the wheel and nobody has to sort anything. When it
 * gets dark the whole picture is put through a darker set of colours, a dot
 * at a time, except for the lamps and round about them.
 */
#include "pics.gen.h"
enum { VW = 640, VH = 360, BAR = 42, NEAR0 = 64 };
static uint8_t scr[VW * VH];
static uint16_t zb[VW * VH];
static const uint8_t *pics;                                     /* P_BYTES of them, unpacked */
static uint8_t darker[256], plain[256], dye[256];
static void night_init(void);
static int cam_x, cam_y, view_h = VH - BAR, tick_;              /* the dot of the whole picture that is top left */

static int b16(const uint8_t *p) { return p[0] << 8 | p[1]; }
static const uint8_t *pic_at(int n) { const uint8_t *p = pics + 4 + 4 * n; uint32_t at = (uint32_t)b16(p) << 16 | (uint32_t)b16(p + 2); return at ? pics + at : 0; }
static void view_init(const uint8_t *data)
{
    pics = data;
    for (int i = 0; i < 256; i++)
        plain[i] = (uint8_t)i, darker[i] = (uint8_t)(i && i < K_COUNT && (i - 1) % 6 ? i - 1 : i);
    night_init();
}
/* z: how near it stands, or -1: on top of everything. deep: its own depths added */
static void blit(int n, int x, int y, int z, bool mirror, const uint8_t *map)
{
    const uint8_t *p = n >= 0 && n < P_COUNT ? pic_at(n) : 0;
    if (!p)
        return;
    int w = b16(p), h = b16(p + 2), ox = (int16_t)b16(p + 4), oy = (int16_t)b16(p + 6), deep = b16(p + 8);
    const uint8_t *c = p + 10, *d = c + w * h;
    int left = mirror ? x + ox - w : x - ox, top = y - oy, bottom = z < 0 ? VH : view_h;
    int a = MAX(0, -left), b = MIN(w, VW - left), t = MAX(0, -top), e = MIN(h, bottom - top);
    for (int j = t; j < e; j++) {
        uint8_t *s = scr + (top + j) * VW + left;
        uint16_t *q = zb + (top + j) * VW + left;
        for (int i = a; i < b; i++) {
            int k = j * w + (mirror ? w - 1 - i : i);
            if (!c[k])
                continue;
            if (z < 0) {
                s[i] = map[c[k]];
                continue;
            }
            int near = z + (deep ? d[k] - 32 : 0);
            if (near >= q[i])
                s[i] = map[c[k]], q[i] = (uint16_t)near;
        }
    }
}
static void rect(int x, int y, int w, int h, int c)
{
    int x1 = MIN(VW, x + w), y1 = MIN(VH, y + h);
    x = MAX(0, x), y = MAX(0, y);
    for (; y < y1; y++)
        if (x1 > x)
            memset(scr + y * VW + x, c, (size_t)(x1 - x));
}
static void shade(int x, int y)
{
    if (x >= 0 && y >= 0 && x < VW && y < view_h && !zb[y * VW + x])
        scr[y * VW + x] = darker[scr[y * VW + x]];
}
static int letter_w(int c) { const uint8_t *p = pic_at(P_FONT + (c < 32 || c > 126 ? '?' : c) - 32); return p ? b16(p) : 0; }
static int text_w(const char *s)
{
    int w = 0;
    for (; *s; s++)
        w += letter_w(*s);
    return w;
}
static int text(int x, int y, const char *s, int col)
{
    uint8_t m[2] = { 0, (uint8_t)col };
    for (; *s; s++)
        blit(P_FONT + (*s < 32 || *s > 126 ? '?' : *s) - 32, x, y, -1, false, m), x += letter_w(*s);
    return x;
}
static void text_mid(int x, int w, int y, const char *s, int col) { text(x + (w - text_w(s)) / 2, y, s, col); }
static void text_on_wall(int x, int y, int z, const char *s, int col)       /* down to the right, a dot in two */
{
    for (; *s; s++) {
        const uint8_t *p = pic_at(P_FONT + *s - 32);
        int w = p ? b16(p) : 0, h = p ? b16(p + 2) : 0;
        for (int i = 0; i < w; i++, x++)
            for (int j = 0; j < h; j++) {
                int yy = y + j + (x >> 1);
                if (p[10 + j * w + i] && x >= 0 && x < VW && yy >= 0 && yy < view_h && zb[yy * VW + x] <= z)
                    scr[yy * VW + x] = (uint8_t)col, zb[yy * VW + x] = (uint16_t)z;
            }
    }
}

/* ---- where things are: in 256ths of a square ---- */
static int at_x(int x, int y) { return ((x - y) >> 4) - cam_x; }
static int at_y(int x, int y) { return ((x + y) >> 5) - cam_y; }
static int up_of(int z) { return z * 20 / ONE; }                /* dots, for a height */
static int near_of(int x, int y) { return NEAR0 + ((x + y) >> 4); }
static bool seen(int sx, int sy, int m) { return sx > -m && sx < VW + m && sy > -20 && sy < view_h + m; }
static void look_at(int x, int y)                               /* a square in the middle of the picture */
{
    cam_x = (x - y) * 16 - VW / 2, cam_y = (x + y) * 8 - view_h / 2;
}
static void cam_keep(void)
{
    cam_x = lim(cam_x, -GH * 16 - 60, GW * 16 + 60 - VW), cam_y = lim(cam_y, -90, (GW + GH) * 8 + 90 - view_h);
}
static bool square_at(int sx, int sy, int *x, int *y)           /* which one is under a dot */
{
    int a = sx + cam_x, b = (sy + cam_y) * 2;
    int u = b + a, v = b - a;
    *x = u >= 0 ? u / 32 : -1, *y = v >= 0 ? v / 32 : -1;
    return inside(*x, *y);
}


/* ---- the ground ---- */
enum { TI_GRASS, TI_SAND, TI_WATER, TI_PATH, TI_QUEUE, TI_ROAD, TI_OUT };
enum { D_TREE, D_FIR, D_BUSH, D_ROCK = 5, D_BUS, D_STATION, D_FRONT, D_BOOTH, D_HAND };
static int ground_of(int x, int y)
{
    if (inside(x, y))
        return W.ground[AT(x, y)];
    return y >= GH - 2 && y < GH ? G_ROAD : G_OUT;
}
static bool in_park(int x, int y) { int g = ground_of(x, y); return g != G_OUT && g != G_ROAD; }
static bool gate_gap(int x) { struct spot g = gate(); return x == g.x || x == g.x - 1; }
/* every square in the picture, and some above and below it: the grass goes on for ever. p is x + y, q is x - y */
#define IN_SIGHT(above, below) \
    for (int p = (cam_y >> 3) - (above), p1_ = ((cam_y + VH) >> 3) + (below); p <= p1_; p++) \
        for (int q = (cam_x >> 4) - 2, q1_ = ((cam_x + VW) >> 4) + 2; q <= q1_; q++) \
            if (!((p + q) & 1))
static void lip(int sx, int sy, int k, int rows, int col)       /* along one of the far edges of a square */
{
    for (int i = 0; i < 16; i++)
        for (int j = 0; j < rows; j++) {
            int x = k ? sx - 1 - i : sx + i, y = sy + i / 2 + j;
            if (x >= 0 && y >= 0 && x < VW && y < view_h && !zb[y * VW + x])
                scr[y * VW + x] = (uint8_t)(col + (j == 0));
        }
}
static void draw_ground(int x, int y)
{
    int sx = at_x(x * ONE, y * ONE), sy = at_y(x * ONE, y * ONE), g = ground_of(x, y), h = hash2(x, y), kind, v = h % 31 == 0 ? 3 : h % 3;
    if (!seen(sx, sy, 40))
        return;
    int pa = inside(x, y) ? W.path[AT(x, y)] : 0;
    kind = pa == PA_QUEUE ? TI_QUEUE : pa ? TI_PATH : g == G_SAND ? TI_SAND : g == G_WATER ? TI_WATER : g == G_ROAD ? TI_ROAD : g == G_OUT ? TI_OUT : TI_GRASS;
    if (kind == TI_WATER)
        v = (tick_ / 9 + x + y) & 3;
    if (kind == TI_ROAD)
        v = y == GH - 1 ? 1 : 0;
    if (kind == TI_PATH || kind == TI_QUEUE)
        v = h & 3;
    blit(P_TILE + kind * 4 + v, sx, sy, 0, false, plain);
    for (int k = 0; k < 2; k++) {
        int gx = x - k, gy = y - !k, o = ground_of(gx, gy), op = inside(gx, gy) ? W.path[AT(gx, gy)] : 0;
        if (kind == TI_WATER && o != G_WATER && o != G_OUT)
            lip(sx, sy, k, 4, K_SAND + 1);
        else if (kind == TI_WATER && o == G_OUT)
            lip(sx, sy, k, 4, K_WOOD + 1);
        else if (pa && !op && o != G_ROAD)
            lip(sx, sy, k, 1, K_STONE + 1);
        else if (!pa && op)
            lip(sx, sy, k, 1, K_STONE + 1);
    }
}
static void fence(int sort, int x, int y, int k)                /* along the far edge of a square: k 0 the top one, 1 the left */
{
    int sx = at_x(x * ONE, y * ONE), sy = at_y(x * ONE, y * ONE);
    if (seen(sx, sy, 40))
        blit(P_FENCE + sort, sx, sy, near_of(x * ONE, y * ONE), k, plain);
}
static void draw_fences(int x, int y)
{
    bool here = in_park(x, y);
    if (here != in_park(x, y - 1) && !(y > GH / 2 && gate_gap(x)))
        fence(0, x, y, 0);
    if (here != in_park(x - 1, y))
        fence(0, x, y, 1);
    if (!inside(x, y) || W.path[AT(x, y)] != PA_QUEUE)
        return;
    int c = AT(x, y), s = q_whose[c] - 1;
    for (int k = 0; k < 4; k++) {
        if (can[c] >> k & 1)
            continue;
        if (s >= 0 && !q_nth[c] && k == (W.thing[W.shop[s].thing].face ? W_ : N_))
            continue;                                           /* this is where one gets on */
        fence(1, x + (k == E_), y + (k == S_), k & 1);
    }
}

/* ---- rails ---- */
static void rail_dot(int x, int y, int z, int col)
{
    if (x < 0 || y < 0 || x >= VW || y >= view_h || zb[y * VW + x] > z)
        return;
    scr[y * VW + x] = (uint8_t)col, zb[y * VW + x] = (uint16_t)z;
}
static void rail_line(const int *a, const int *b, int col)      /* each is x, y and how near */
{
    int n = MAX(MAX(ABS(b[0] - a[0]), ABS(b[1] - a[1])), 1);
    for (int i = 0; i <= n; i++) {
        int x = a[0] + (b[0] - a[0]) * i / n, y = a[1] + (b[1] - a[1]) * i / n, z = a[2] + (b[2] - a[2]) * i / n;
        rail_dot(x, y, z, col);
    }
}
static const uint8_t rail_col[CARS] = { K_ORANGE, K_RED, K_BLUE };
static void rail_at(const struct smp *s, int side, int *o)
{
    int cx = -sine(s->yaw) * side / 4096, cy = sine(s->yaw + 64) * side / 4096, x = s->x + cx, y = s->y + cy;
    o[0] = at_x(x, y), o[1] = at_y(x, y) - up_of(s->z), o[2] = near_of(x, y) + 2;
}
static void draw_track(int id)
{
    const struct track *t = &W.track[id];
    struct rails *r = &rails[id];
    int col = rail_col[t->car % CARS], last = -9999, was[3][3], now[3];
    if (!r->n)
        track_lay(id);
    for (int i = 0; i < r->n; i++) {
        const struct smp *s = &r->s[i];
        bool vis = seen(at_x(s->x, s->y), at_y(s->x, s->y) - up_of(s->z), 60) || seen(at_x(s->x, s->y), at_y(s->x, s->y), 60);
        if (!vis) {
            last = -9999;
            continue;
        }
        if (s->kind != 2)
            for (int k = -2; k <= 2; k++) {                     /* its shadow */
                int a = s->x - sine(s->yaw) * k * 24 / 4096, b = s->y + sine(s->yaw + 64) * k * 24 / 4096;
                shade(at_x(a, b), at_y(a, b));
            }
        int deep = s->kind == 2 ? 0 : up_of(28);
        for (int k = 0; k < 3; k++) {
            rail_at(s, k == 2 ? 0 : k ? 30 : -30, now);
            if (k == 2)
                now[1] += deep, now[2] -= 2;
            if (last == i - 1 && (k != 2 || deep)) {
                rail_line(was[k], now, k == 2 ? col + 1 : col + 3 + (k == 1));
                if (k == 2) {
                    int a[3] = { was[k][0], was[k][1] + 1, was[k][2] }, b[3] = { now[0], now[1] + 1, now[2] };
                    rail_line(a, b, col);
                }
            }
            memcpy(was[k], now, sizeof now);
        }
        if (i % 4 == 0) {                                       /* a sleeper, and what holds it to the spine */
            int a[3], b[3], c[3];
            rail_at(s, -38, a), rail_at(s, 38, b), a[2]--, b[2]--;
            rail_line(a, b, s->kind & 1 ? K_INK + 2 : K_STEEL + 3);
            rail_at(s, 0, c), b[0] = c[0], b[1] = c[1] + deep, b[2] = c[2] - 1, c[2]--;
            rail_line(c, b, col + 1);
        }
        last = i;
    }
    int next = 400;                                             /* legs */
    for (int i = 0; i < r->n; i++) {
        const struct smp *s = &r->s[i];
        if (r->at[i] < next || s->kind == 2)
            continue;
        int x = s->x, y = s->y, cx = x / ONE, cy = y / ONE, c = AT(cx, cy);
        if (!inside(cx, cy) || (s->kind == 4 && (s->pitch > 3 && s->pitch < 13)))
            continue;
        if (W.path[c] || taken[c]) {
            next = r->at[i] + 90;
            continue;
        }
        bool blocked = false;                                   /* not down through the piece below */
        for (int j = 0; j < r->n && !blocked; j += 3)
            blocked = r->s[j].z < s->z - 90 && ABS(r->s[j].x - x) < 60 && ABS(r->s[j].y - y) < 60;
        next = r->at[i] + (blocked ? 90 : 420);
        int sx = at_x(x, y), sy = at_y(x, y), h = up_of(s->z - 28), z = near_of(x, y) - 1;
        if (blocked || !seen(sx, sy, 60) || h < 3)
            continue;
        for (int j = 0; j < h; j++)
            rail_dot(sx - 1, sy - j, z, K_WHITE + 3), rail_dot(sx, sy - j, z, K_WHITE + 1);
        rail_dot(sx - 2, sy, z, K_STONE + 2), rail_dot(sx + 1, sy, z, K_STONE + 1), rail_dot(sx - 2, sy + 1, z, K_STONE + 1), rail_dot(sx - 1, sy + 1, z, K_STONE + 1), rail_dot(sx, sy + 1, z, K_STONE), rail_dot(sx + 1, sy + 1, z, K_STONE);
    }
}
static bool halfway;
static void draw_train(int s, int id)                           /* four cars, as far apart as they are long */
{
    const struct shop *o = &W.shop[s];
    const struct track *t = &W.track[id];
    const struct rails *r = &rails[id];
    if (!r->n || !t->done)
        return;
    for (int k = 0; k < 4; k++) {
        int at = o->t * (o->busy != 0) + 900 - k * 176, lo = 0, hi = r->n - 1;
        if (halfway && o->busy && o->t > 60) {
            int a = at >= r->all ? at - r->all : at, l = 0, h = r->n - 1;
            while (l < h) {
                int m = (l + h) / 2;
                if (r->at[m] < a) l = m + 1; else h = m;
            }
            at -= r->v[l] / 2;
        }
        if (at >= r->all)
            at -= r->all;
        while (lo < hi) {
            int m = (lo + hi) / 2;
            if (r->at[m] < at) lo = m + 1; else hi = m;
        }
        lo = MAX(lo, 1);
        const struct smp *b = &r->s[lo], *a = b - 1;
        int all = MAX(r->at[lo] - r->at[lo - 1], 1), f = lim(at - r->at[lo - 1], 0, all);
        int x = a->x + (b->x - a->x) * f / all, y = a->y + (b->y - a->y) * f / all, z = a->z + (b->z - a->z) * f / all;
        int sx = at_x(x, y), sy = at_y(x, y) - up_of(z), people = o->nin > k * 2, n;
        if (!seen(sx, sy, 50))
            continue;
        if (b->kind == 4)
            n = P_LOOPER + ((t->car % CARS * 2 + people) * 4 + (b->yaw >> 6)) * 16 + (b->pitch & 15);
        else
            n = P_CAR + ((t->car % CARS * 2 + people) * 16 + ((b->yaw + 8) >> 4 & 15)) * 5 + lim(b->pitch > 7 ? b->pitch - 16 : b->pitch, -2, 2) + 2;
        static uint8_t other[256];                              /* not all of them in the same jersey */
        memcpy(other, plain, sizeof other);
        static const uint8_t mix[4][2] = { { K_RED, K_RED }, { K_BLUE, K_PURPLE }, { K_GREEN, K_ORANGE }, { K_ORANGE, K_AQUA } };
        if (people && t->car != 1)
            for (int q = 0; q < 6; q++)
                other[mix[k][0] + q] = (uint8_t)(t->car == 0 && mix[k][0] == K_GREEN ? K_GREEN + q : mix[k][1] + q);
        blit(n, sx, sy, near_of(x, y) + 5, false, other);
    }
}

/* ---- what is over their heads ---- */
static struct { int16_t x, y; uint8_t what; } over_head[256];   /* drawn when it is already dark, so as to be seen */
static int nover;
static void bubble_at(int x, int y, int what)
{
    if (nover < (int)ARRAY_SIZE(over_head))
        over_head[nover].x = (int16_t)x, over_head[nover].y = (int16_t)y, over_head[nover++].what = (uint8_t)what;
}
static void draw_bubbles(void)
{
    for (int i = 0; i < nover; i++)
        blit(P_BUBBLE, over_head[i].x, over_head[i].y, -1, false, plain), blit(P_ICON + over_head[i].what, over_head[i].x - 3, over_head[i].y - 12, -1, false, plain);
    nover = 0;
}

/* ---- rides, stalls and ornaments ---- */
static const uint8_t slow_of[] = { 0, 3, 2, 2, 5, 2, 2, 3, 2, 3, 2, 3, 3, 3 };      /* steps to a frame */
static void base_shade(const struct thing *t, int sx, int sy)   /* what it stands on is darker */
{
    int w, h;
    size_of(t->kind, t->face, &w, &h);
    for (int r = 1; r < (w + h) * 8 + 2; r++)
        for (int c = MAX(-2 * r, 2 * r - w * 32 - 0 - (h - w) * 0), e = MIN(2 * r, (w + h) * 16 - 2 * r + (w - h) * 16); c <= MAX(e, 0); c++)
            if (c >= -h * 16 - 1 && c <= w * 16 + 1 && 2 * r - c <= h * 32 + 3 && 2 * r + c <= w * 32 + 3 && 2 * r + c >= 0 && 2 * r - c >= 0)
                shade(sx + c, sy + r);
}
static int ride_frame(const struct shop *o, int k)
{
    return o && o->busy && o->shut != 2 ? 1 + o->t / slow_of[k] % ride_frames[k] : o && o->shut == 2 && o->nin ? 1 + o->t / slow_of[k] % ride_frames[k] : 0;
}
static void draw_thing(int i)
{
    const struct thing *t = &W.thing[i];
    const struct shop *o = t->shop >= 0 ? &W.shop[t->shop] : 0;
    int x = t->x * ONE, y = t->y * ONE, sx = at_x(x, y), sy = at_y(x, y), z = near_of(x, y), k = t->kind, w, h, n;
    if (!seen(sx, sy, 170))
        return;
    size_of(k, t->face, &w, &h);
    if (w * h > 1)
        base_shade(t, sx, sy);
    if (k == T_COASTER) {
        blit(P_DECOR + D_STATION, sx, sy, z, t->face, plain);
    } else if (k < T_COASTER) {
        n = ride_pic[k] + ride_frame(o, k);
        blit(n, sx, sy, z, t->face, plain);
    } else {
        n = P_STALL + (k - T_CHIPS) * 2 + (tick_ / 14 + i) % 2;
        blit(n, sx, sy, z, t->face, plain);
    }
    if (lines_up(k)) {
        struct spot d = door_of(t);
        int dx = d.x * ONE, dy = d.y * ONE;
        blit(P_DECOR + D_BOOTH, at_x(dx, dy), at_y(dx, dy), near_of(dx, dy), t->face, plain);
        if (thing_kind[k].tall)
            blit(P_DECOR + D_HAND, at_x(dx, dy), at_y(dx, dy) - (thing_kind[k].tall - 60) / 5, near_of(dx, dy) + 2, t->face, plain);
    }
    if (o && o->shut) {
        int by = sy + (w + h) * 4 - (k < T_COASTER ? 74 : 44), bx = sx + (w - h) * 8, q = tick_ / 4 % 12;
        bubble_at(bx, by - (q > 9), o->shut == 2 ? B_BROKEN : B_CROSS);
    }
}

/* ---- people ---- */
enum { A_STAND, A_WALK = 2, A_SIT = 10, A_JOY = 12, A_ILL = 16 };
static const uint8_t skins[4] = { K_SKIN, K_SKIN1, K_SKIN2, K_SKIN3 }, hairs[8] = { K_HAIR, K_BLOND, K_GINGER, K_INK, K_GREY, K_WOOD, K_DARK, K_BLOND },
    shirts[12] = { K_SHIRT, K_RED, K_YELLOW, K_LIME, K_PURPLE, K_ORANGE, K_PINK, K_AQUA, K_CREAM, K_GREEN, K_WHITE, K_WOOD }, trews[6] = { K_LEGS, K_WOOD, K_DARK, K_BLUE, K_MOSS, K_GREY };
static void dye_zone(int zone, int to)
{
    for (int i = 0; i < 6; i++)
        dye[zone + i] = (uint8_t)(to + i);
}
static const uint8_t *dyed(const struct folk *p)
{
    memcpy(dye, plain, sizeof dye);
    int l = p->look * 37 + p->first * 11 + p->last * 5, s = (l >> 1) % 7;
    dye_zone(K_SKIN, skins[s < 2 ? 0 : s == 4 ? 2 : s == 5 ? 3 : 1]);
    dye_zone(K_HAIR, s == 4 || s == 5 ? K_INK : hairs[(l >> 2) % 8]), dye_zone(K_SHIRT, shirts[l % 12]), dye_zone(K_LEGS, trews[(l >> 3) % 6]);
    return dye;
}
static int crowd_pic(int what, bool back, int pose)
{
    int k = what >= MAN && what <= GIRL ? what - MAN : what == FIXER ? 4 : what == SWEEPER ? 5 : what == INSPECTOR ? 6 : 7;
    return P_CROWD + (k * 2 + back) * P_SHAPE + pose;
}
static int16_t was_x[FOLK], was_y[FOLK];                        /* where they were a step ago, for the picture between two */
static int held_x, held_y;                                      /* where the pointer is, for whoever it has hold of */
static void carried(const struct folk *p, int sx, int sy, int z, bool back, bool mirror, bool wee)
{
    int h = p->hold & 7, hx = sx + (mirror != back ? -5 : 5), hy = sy - (wee ? 7 : 9), top = sy - (wee ? 16 : 20), zz = back ? MAX(z - 3, 1) : z + 3;
    if (h == HOLD_BALLOON)
        blit(P_HELD + 4 + (p->hue & 3), hx, hy, z + 1, false, plain);
    else if (h)
        blit(P_HELD + h - 1, hx, hy + (tick_ / 24 + p->look) % 2, zz, false, plain);
    if (p->hold & HOLD_HAT)
        blit(P_HELD + 8, sx, top + 1, z + 4, false, plain);
    if (p->hold & HOLD_BROLLY && W.sky > 0 && p->state != ST_RIDE)
        blit(P_HELD + 9 + p->hue % 3, sx + (mirror ? -2 : 2), top - 1, z + 6, false, plain);
}
static void draw_folk(int i)
{
    const struct folk *p = &W.folk[i];
    int x = p->x, y = p->y, way = p->way & 3, pose = A_STAND + ((tick_ / 20 + i) % 5 == 0), bias = 6, k = kind_of(p->shop);
    bool wee = p->what == BOY || p->what == GIRL;
    if (halfway && ABS(was_x[i] - x) < ONE && ABS(was_y[i] - y) < ONE)
        x = (x + was_x[i]) / 2, y = (y + was_y[i]) / 2;
    if (p->state == ST_HELD) {
        blit(crowd_pic(p->what, false, A_JOY + (tick_ / 5 & 3)), held_x, held_y + 26, -1, false, dyed(p));
        return;
    }
    if (p->state == ST_RIDE && k)
        return;
    if (p->state == ST_SIT && k == T_BENCH) {
        const struct thing *t = &W.thing[W.shop[p->shop].thing];
        int u = W.shop[p->shop].in[0] == i ? 74 : 182;
        x = t->x * ONE + (t->face ? 150 : u), y = t->y * ONE + (t->face ? u : 150), way = t->face ? E_ : S_, pose = A_SIT + ((tick_ / 40 + i) % 3 == 0), bias = 10;
    } else if (p->state == ST_SICK)
        pose = A_ILL + (tick_ / 8 & 1);
    else if (p->walking || (p->state == ST_QUEUE && (was_x[i] != p->x || was_y[i] != p->y)))
        pose = A_WALK + p->step / (wee ? 2 : 3) % 8;
    else if (p->state == ST_DOING && p->what != CAT)
        pose = A_JOY + (tick_ / 6 & 3);
    else if (is_guest(p) && p->bubble == B_HAPPY)
        pose = A_JOY + (tick_ / 4 & 3);
    int sx = at_x(x, y), sy = at_y(x, y), z = near_of(x, y) + bias, high = wee ? 20 : 25;
    if (!seen(sx, sy, 50))
        return;
    bool back = way == N_ || way == W_, mirror = way == E_ || way == W_;
    for (int r = -2; r <= 2; r++)                               /* a shadow */
        for (int c = -6; c <= 6; c++)
            if (c * c + r * r * 7 < 32)
                shade(sx + c, sy + r);
    if (p->what == GOOSE)
        blit(P_GOOSE + back * 8 + (p->bubble ? 4 : 0) + (p->walking ? tick_ / 4 & 3 : 0), sx, sy, z, mirror, plain), high = 21;
    else if (p->what == CAT)
        blit(P_CAT + back * 8 + (p->walking ? tick_ / 4 % 6 : 6 + (tick_ / 30 & 1)), sx, sy, z, mirror, plain), high = 14;
    else {
        if (!is_guest(p) && pose >= A_ILL)
            pose = A_STAND;
        if (p->what > SWEEPER && !is_guest(p) && p->what != GOOSEY && pose >= A_SIT)
            pose = A_STAND;
        blit(crowd_pic(p->what, back, pose), sx, sy, z, mirror, dyed(p));
        if (is_guest(p) && p->hold)
            carried(p, sx, sy, z, back, mirror, wee);
        if (p->what == GOOSEY)
            high = 32;
    }
    if (p->bubble && p->bt)
        bubble_at(sx, sy - high - (p->hold & HOLD_HAT ? 6 : 0), p->bubble);
}

/* ---- when it gets dark ---- */
static uint8_t night[5][256], glow[VW * VH];
static void night_init(void)
{
    static const uint8_t by[5][3] = { { 100, 100, 100 }, { 97, 90, 88 }, { 84, 74, 82 }, { 60, 52, 74 }, { 40, 42, 66 } };
    for (int i = 0; i < 256; i++) {
        for (int l = 0; l < 5; l++) {
            night[l][i] = (uint8_t)i;
            if (!l || !i || i >= K_COUNT || (i >= K_LAMP && i < K_LAMP + 6) || (i >= K_NEON && i < K_NEON + 6))
                continue;
            int r = (int)(pal_rgb[i] >> 16) * by[l][0] / 100, g = (int)(pal_rgb[i] >> 8 & 255) * by[l][1] / 100, b = (int)(pal_rgb[i] & 255) * by[l][2] / 100, best = 1 << 30;
            for (int c = 1; c < K_COUNT; c++) {
                int a = (int)(pal_rgb[c] >> 16) - r, d = (int)(pal_rgb[c] >> 8 & 255) - g, e = (int)(pal_rgb[c] & 255) - b, q = a * a * 2 + d * d * 4 + e * e * 3;
                if (q < best)
                    best = q, night[l][i] = (uint8_t)c;
            }
        }
    }
}
static void glow_at(int x, int y, int rx, int ry)               /* a pool of light, soft at the edge */
{
    static const uint8_t bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    for (int j = MAX(0, y - ry); j < MIN(view_h, y + ry); j++) {
        int dy = (j - y) * 256 / ry;
        uint8_t *g = glow + j * VW;
        for (int i = MAX(0, x - rx); i < MIN(VW, x + rx); i++) {
            int dx = (i - x) * 256 / rx, d = (dx * dx + dy * dy) >> 8;
            if (d >= 256)
                continue;
            int v = ((256 - d) * 5 * 16 / 256 + bayer[j & 3][i & 3]) >> 4;
            if (v > g[i])
                g[i] = (uint8_t)MIN(v, 4);
        }
    }
}
static void draw_dark(void)
{
    int l = light();
    if (!l && W.sky > 0)
        l = 1;
    if (!l)
        return;
    if (light() >= 2) {
        memset(glow, 0, (size_t)(VW * view_h));
        for (int i = 0; i < THINGS; i++) {
            const struct thing *t = &W.thing[i];
            int w, h, g = thing_kind[t->kind].group;
            if (!t->kind || (g == G_PRETTY && t->kind != T_LAMP && t->kind != T_FOUNTAIN) || t->kind == T_BENCH || t->kind == T_BIN)
                continue;
            size_of(t->kind, t->face, &w, &h);
            int x = t->x * ONE + w * 128, y = t->y * ONE + h * 128, sx = at_x(x, y), sy = at_y(x, y), r = t->kind == T_LAMP ? 74 : g == G_RIDE ? 50 + (w + h) * 9 : 46;
            if (sx > -r && sx < VW + r && sy > -r && sy < view_h + r)
                glow_at(sx, sy - (t->kind == T_LAMP ? 6 : 10), r, t->kind == T_LAMP ? 44 : r * 2 / 3);
        }
        struct spot g = gate();
        glow_at(at_x(g.x * ONE, (g.y + 1) * ONE), at_y(g.x * ONE, (g.y + 1) * ONE) - 14, 76, 50);
        for (int i = 0; i < VW * view_h; i++)
            scr[i] = night[l > glow[i] ? l - glow[i] : 0][scr[i]];
    } else
        for (int i = 0; i < VW * view_h; i++)
            scr[i] = night[l][scr[i]];
}
static void draw_rain(void)
{
    if (W.sky <= 0)
        return;
    int n = W.wet > 1 ? 420 : 200;
    for (int i = 0; i < n; i++) {
        int h = hash2(i, 77), fast = 11 + (h & 3), t = tick_ * 2 + halfway, y = (h * 7 + t * fast) % (view_h + 20) - 10, x = (h * 31 + i * 17 - y / 4 + 4000 - cam_x % VW) % VW;
        for (int k = 0; k < 6 + (h & 3); k++) {
            int a = x - k / 4, b = y + k;
            if (a >= 0 && a < VW && b >= 0 && b < view_h)
                scr[b * VW + a] = (uint8_t)(K_WATER + 3 + (k > 4));
        }
        if (i < n / 3) {                                        /* and where it lands */
            int a = (h * 13 + tick_ / 5 * 131) % VW, b = (h * 29 + tick_ / 5 * 71) % view_h;
            if (a > 1 && a < VW - 2)
                scr[b * VW + a - 1] = scr[b * VW + a + 1] = K_WATER + 4;
        }
    }
}
static void draw_gulls(void)
{
    int n = W.gulls > 0 ? 9 : 2;
    for (int i = 0; i < n; i++) {
        int h = hash2(i, 5), t = tick_ + h, x = (t * (W.gulls > 0 ? 3 : 1) + h * 3) % (VW + 300) - 150, y = 30 + h % (view_h - 130) + cv_wave((t * 2 + h) & 255) * 2, f = (t / 5 % 16) < 8 ? t / 5 & 3 : 1;
        blit(P_GULL + f, x, y, 5000, false, plain);
        if (!light())
            for (int k = -3; k <= 3; k++)
                if (x + k >= 0 && x + k < VW && y + 60 < view_h)
                    scr[(y + 60) * VW + x + k] = darker[scr[(y + 60) * VW + x + k]];
    }
}
static void draw_sights(void)                                   /* trees, rocks, and the world outside */
{
    struct spot g = gate();
    IN_SIGHT(3, 9) {
        int x = (p + q) >> 1, y = (p - q) >> 1, h = hash2(x + 77, y + 31), o = ground_of(x, y), k = -1;
        if (o == G_TREE)
            k = h % 3 == 0;
        else if (o == G_ROCK)
            k = D_ROCK;
        else if (o == G_OUT && ground_of(x, y - 1) != G_ROAD && ground_of(x, y + 1) != G_ROAD)
            k = y > GH ? (h % 7 == 0 ? D_BUSH + h / 7 % 3 : -1) : h % 3 == 0 ? h / 3 % 3 == 0 : h % 11 == 1 ? D_BUSH + h / 11 % 3 : -1;
        if (k < 0)
            continue;
        int a = x * ONE + (k == D_ROCK ? 0 : 128), b = y * ONE + (k == D_ROCK ? 0 : 128);
        if (o == G_OUT && inside(x, y) && in_park(x, y - 1))    /* nothing tall in front of the park */
            continue;
        blit(P_DECOR + k, at_x(a, b), at_y(a, b), near_of(a, b), false, plain);
    }
    int bx = (g.x + 3) * ONE, by = (GH - 2) * ONE + 40;
    blit(P_DECOR + D_BUS, at_x(bx, by), at_y(bx, by), near_of(bx, by), false, plain);
}
static void draw_world(void)
{
    struct spot g = gate();
    memset(zb, 0, sizeof zb);
    IN_SIGHT(2, 2) draw_ground((p + q) >> 1, (p - q) >> 1);
    for (int y = 0; y <= GH; y++)
        for (int x = 0; x <= GW; x++) {
            int sx = at_x(x * ONE, y * ONE), sy = at_y(x * ONE, y * ONE);
            if (!seen(sx, sy, 60))
                continue;
            draw_fences(x, y);
            if (inside(x, y) && W.mess[AT(x, y)])
                blit(P_LITTER + MIN(3, W.mess[AT(x, y)] - 1), sx, sy, near_of(x * ONE, y * ONE), false, plain);
        }
    for (int i = 0; i < THINGS; i++)
        if (W.thing[i].kind)
            draw_thing(i);
    for (int i = 0; i < TRACKS; i++)
        if (W.track[i].used)
            draw_track(i), draw_train(W.thing[W.track[i].thing].shop, i);
    draw_sights();
    int gx = (g.x - 1) * ONE, gy = (g.y + 1) * ONE;
    blit(P_DECOR + D_FRONT, at_x(gx, gy), at_y(gx, gy), near_of(gx, gy), false, plain);
    int wx = at_x(gx - 108, gy + 30), wy = at_y(gx - 108, gy + 30) - up_of(580);
    text_on_wall(wx + (46 - text_w("WAY IN")) / 2, wy - (wx >> 1), near_of(gx, gy) + 70, "WAY IN", K_RED + 1);
    EACH(i)
        if (W.folk[i].state != ST_HELD)
            draw_folk(i);
    draw_gulls(), draw_dark(), draw_bubbles(), draw_rain();
}
