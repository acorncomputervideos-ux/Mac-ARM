#pragma once
/*
 * Bedpan Alley: what it all looks like (original; docs/BEDPAN.md). A
 * picture of 640 by 360 dots of 256 colours, seen from the corner. Every
 * dot of a wall or a thing knows how near it is (art/bedpan/kit.py), so
 * that nothing has to be put in order and people go behind desks.
 */
#include "pics.gen.h"
enum { VW = 640, VH = 360, BAR = 42, NEAR0 = 64 };
static uint8_t scr[VW * VH];
static uint16_t zb[VW * VH];
static const uint8_t *pics;                                     /* P_BYTES of them, unpacked */
static uint8_t darker[256], plain[256], dye[256];
static int cam_x, cam_y, view_h = VH - BAR, tick_;              /* the dot of the whole picture that is top left */
static bool walls_low;

static int b16(const uint8_t *p) { return p[0] << 8 | p[1]; }
static const uint8_t *pic_at(int n) { const uint8_t *p = pics + 4 + 4 * n; uint32_t at = (uint32_t)b16(p) << 16 | (uint32_t)b16(p + 2); return at ? pics + at : 0; }
static void view_init(const uint8_t *data)
{
    pics = data;
    for (int i = 0; i < 256; i++)
        plain[i] = (uint8_t)i, darker[i] = (uint8_t)(i && i < K_COUNT && (i - 1) % 6 ? i - 1 : i);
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

/* ---- the building ---- */
enum { WHITE_LINO, WHITE_TILES, BOARDS, MINT_TILES, CARPET, BLUE_TILES, PAVING, GRASS };
static const uint8_t floor_of[KINDS] = { [R_LOOK] = BOARDS, [R_PROD] = MINT_TILES, [R_XRAY] = BLUE_TILES, [R_EAR] = CARPET, [R_POTION] = MINT_TILES, [R_WARD] = BOARDS, [R_THEATRE] = WHITE_TILES, [R_DESCALE] = WHITE_TILES,
    [R_POND] = BLUE_TILES, [R_MAGNET] = WHITE_TILES, [R_MARBLE] = CARPET, [R_TOAST] = BOARDS, [R_WEATHER] = BLUE_TILES, [R_GULL] = BOARDS, [R_HIVE] = MINT_TILES, [R_TICKLE] = CARPET, [R_JUMP] = WHITE_TILES,
    [R_KETTLE] = CARPET, [R_LOO] = WHITE_TILES, [R_SHED] = BOARDS };
/* hall, sky tiles, study, mint tiles, rose, sea, straw, violet */
static const uint8_t wall_of[KINDS] = { [R_LOOK] = 2, [R_PROD] = 3, [R_XRAY] = 5, [R_EAR] = 7, [R_POTION] = 3, [R_WARD] = 1, [R_THEATRE] = 1, [R_DESCALE] = 5, [R_POND] = 5, [R_MAGNET] = 1, [R_MARBLE] = 7, [R_TOAST] = 6, [R_WEATHER] = 5,
    [R_GULL] = 1, [R_HIVE] = 6, [R_TICKLE] = 4, [R_JUMP] = 1, [R_KETTLE] = 4, [R_LOO] = 5, [R_SHED] = 6 };
static int hash2(int x, int y) { uint32_t h = (uint32_t)(x * 374761 + y * 668265 + 9176); h ^= h >> 13, h *= 1274126177u; return (int)(h >> 16 & 0x7fff); }
static int ground_at(int x, int y) { return inside(x, y) && W.ground[AT(x, y)]; }
static int room_at(int x, int y) { return inside(x, y) ? W.in[AT(x, y)] : 0; }
static bool on_path(int x, int y)
{
    struct spot g = gate();
    return !ground_at(x, y) && ((y > g.y && (x == g.x || x == g.x + 1)) || (y >= GH - 1 && y <= GH + 1));
}
static void draw_floor(int x, int y)
{
    int sx = at_x(x * ONE, y * ONE), sy = at_y(x * ONE, y * ONE), kind, v = 0;
    if (!seen(sx, sy, 40))
        return;
    if (ground_at(x, y)) {
        int r = room_at(x, y);
        kind = r ? floor_of[W.room[r - 1].kind] : WHITE_LINO;
        v = kind == BOARDS ? x & 3 : (x + y) & 1;
    } else
        kind = on_path(x, y) ? PAVING : GRASS, v = hash2(x, y) % 31 == 0 ? 3 : hash2(x, y) % 3;
    blit(P_TILE + kind * 4 + v, sx, sy, 0, false, plain);
    if (ground_at(x, y))                                        /* it is darker along the foot of a wall */
        for (int k = 0; k < 2; k++)
            if (wall_at(x, y, k ? W_ : N_) || (k ? x : y) == 0)
                for (int i = 0; i < 16; i++)
                    for (int j = 0; j < 3; j++)
                        shade(k ? sx - 1 - i : sx + i, sy + i / 2 + j);
}
static int wall_piece(int x, int y, int way, int room, int high)
{
    int h = hash2(x * 3 + way, y), sort = 0;
    if (!high && !room)
        sort = (way == N_ ? x : y) % 3 == 1 ? 1 : 0;            /* windows */
    else if (!high)
        sort = (way == N_ ? x : y) % 2 ? 1 : 0;
    else if (h % 4 == 0 && !(inside(x, y) && W.on[AT(x, y)]))
        sort = 2;
    return P_WALL + ((wall_of[room ? W.room[room - 1].kind : 0] * 2 + high) * 3 + sort) * 2 + (way == W_);
}
static void draw_walls(int x, int y)
{
    int sx = at_x(x * ONE, y * ONE), sy = at_y(x * ONE, y * ONE), z = near_of(x * ONE, y * ONE);
    if (!seen(sx, sy, 70))
        return;
    for (int k = 0; k < 2; k++) {                               /* what is behind it: up the grid, or to its left */
        int way = k ? W_ : N_, bx = x - k, by = y - !k;
        int here = ground_at(x, y), there_ = ground_at(bx, by), a = room_at(x, y), b = room_at(bx, by);
        if ((!here && !there_) || (here && there_ && a == b))
            continue;
        int door = 0;
        if (here && there_ && !wall_at(x, y, way))
            door = 1;
        if (!here && is_gate(bx, by, k ? E_ : S_))
            continue;
        if (door) {
            int r = a ? a : b;
            const struct room *o = &W.room[r - 1];
            bool open = false;
            EACH(i) {                                           /* somebody is at it */
                const struct folk *p = &W.folk[i];
                int dx = p->x - (o->dx * ONE + ONE / 2 + way_x[o->dway] * ONE / 2), dy = p->y - (o->dy * ONE + ONE / 2 + way_y[o->dway] * ONE / 2);
                if (ABS(dx) + ABS(dy) < ONE)
                    open = true;
            }
            blit(P_DOOR + k * 3 + (open ? 2 : 0), sx, sy, z, false, plain);
        } else if (!here || (!a && b) || (a && b) || walls_low)
            blit(P_LOW + k, sx, sy, z, false, plain);
        else
            blit(wall_piece(x, y, way, a, there_ ? 1 : 0), sx, sy, z, false, plain);
    }
}
static void draw_thing(int i)
{
    const struct thing *t = &W.thing[i];
    int x = t->x * ONE, y = t->y * ONE, sx = at_x(x, y), sy = at_y(x, y), w, h;
    if (!seen(sx, sy, 110))
        return;
    size_of(t->kind, t->face, &w, &h);
    for (int r = -2; r < (w + h) * 8 + 1; r++)                  /* what it stands in front of is darker */
        for (int c = -h * 16 - 1; c <= w * 16 + 1; c++)
            if (c <= 2 * r + 3 && -c <= 2 * r + 3 && w * 16 - c >= 2 * r - w * 16 - 3 + 0 && c - -h * 16 >= 2 * r - h * 16 - 3 && thing_kind[t->kind].w * thing_kind[t->kind].d > 1)
                shade(sx + c, sy + r);
    bool on = t->busy || t->kind == T_TEA || t->kind == T_KETTLE || t->kind == T_WIRELESS;
    int n = P_THING + (t->kind * 2 + t->face) * 5 + (on ? 1 + (tick_ / 6 & 3) : 0);
    if (!pic_at(n))
        n -= (n - P_THING) % 5;
    if (t->kind == T_PLANT && t->water < 25)
        n = P_WILTED;
    blit(n, sx, sy, near_of(x, y), false, plain);
    if (t->cond < 35 && (thing_kind[t->kind].flags & F_MACHINE)) {
        int q = tick_ / 4 % 12;
        blit(P_BUBBLE, sx, sy - 46, 4000, false, plain), blit(P_ICON + B_BROKEN, sx - 3, sy - 58 - (q > 9), 4000, false, plain);
    }
}

/* ---- people ---- */
enum { A_STAND, A_WALK = 2, A_SIT = 10, A_WORK = 12, A_HELD = 16, A_HAPPY = 18, A_LIE = 22, A_SWEEP = 23 };
/* where the patient is while it is being done, in sixteenths of a square from the thing's corner; up: dots off the floor */
struct pose { int8_t u, v, up, pose, way; };
static const struct pose seen_at[THINGS_] = {
    [T_DESK] = { 16, 38, 0, A_STAND, N_ }, [T_LOOK] = { 16, 38, 0, A_STAND, N_ }, [T_COUNTER] = { 14, 38, 0, A_STAND, N_ }, [T_COUCH] = { 17, 8, 12, A_LIE, E_ }, [T_TABLE] = { 18, 8, 15, A_LIE, E_ },
    [T_XRAY] = { 7, 11, 0, A_STAND, S_ }, [T_EAR] = { 9, 24, 0, A_STAND, N_ }, [T_DESCALE] = { 8, 21, 0, A_SIT, S_ }, [T_POND] = { 12, 37, 0, A_STAND, N_ }, [T_MAGNET] = { 9, 15, 1, A_STAND, S_ },
    [T_MARBLE] = { 8, 22, 0, A_STAND, N_ }, [T_TOAST] = { 9, 11, 16, A_STAND, S_ }, [T_WEATHER] = { 9, 25, 0, A_STAND, S_ }, [T_GULL] = { 7, 20, 0, A_STAND, S_ }, [T_HIVE] = { 12, 37, 0, A_STAND, N_ },
    [T_TICKLE] = { 8, 13, 2, A_SIT, S_ }, [T_JUMP] = { 7, 9, 6, A_STAND, S_ }, [T_BED] = { 8, 17, 10, A_LIE, S_ },
};
static const uint8_t skins[4] = { K_SKIN, K_SKIN1, K_SKIN2, K_SKIN3 }, hairs[8] = { K_HAIR, K_BLOND, K_GINGER, K_INK, K_GREY, K_WOOD, K_DARK, K_BLOND },
    shirts[12] = { K_SHIRT, K_RED, K_YELLOW, K_MINT, K_PURPLE, K_ORANGE, K_PINK, K_AQUA, K_CREAM, K_GREEN, K_ROSE, K_WOOD }, trews[6] = { K_LEGS, K_WOOD, K_DARK, K_BLUE, K_MOSS, K_GREY };
static void dye_zone(int zone, int to)
{
    for (int i = 0; i < 6; i++)
        dye[zone + i] = (uint8_t)(to + i);
}
static const uint8_t *dyed(const struct folk *p)
{
    memcpy(dye, plain, sizeof dye);
    int l = p->look * 37 + p->first * 11 + p->last * 5;
    dye_zone(K_SKIN, skins[(l >> 1) % 7 < 2 ? 0 : (l >> 1) % 7 < 4 ? 1 : (l >> 1) % 7 == 4 ? 2 : (l >> 1) % 7 == 5 ? 3 : 1]);
    dye_zone(K_HAIR, hairs[(l >> 2) % 8]), dye_zone(K_SHIRT, shirts[l % 12]), dye_zone(K_LEGS, trews[(l >> 3) % 6]);
    if ((l >> 1) % 7 == 4 || (l >> 1) % 7 == 5)
        dye_zone(K_HAIR, K_INK);
    return dye;
}
static bool lady(const struct folk *p) { return !(p->first == 2 || p->first == 4 || p->first == 6 || p->first == 8 || p->first == 9 || p->first == 11 || p->first == 13 || p->first == 15 || p->first == 17 || p->first == 19 || p->first == 21 || p->first == 25 || p->first == 27 || p->first == 29 || p->first == 31); }
static int16_t was_x[FOLK], was_y[FOLK];                         /* where they were a step ago, for the picture between two */
static bool halfway;
static int held_x, held_y;                                      /* where the pointer is, for whoever it has hold of */
static void draw_folk(int i)
{
    const struct folk *p = &W.folk[i];
    int x = p->x, y = p->y, up = 0, way = p->way & 3, pose = A_STAND + ((tick_ / 20 + i) % 5 == 0), bias = 6;
    if (halfway && ABS(was_x[i] - x) < ONE && ABS(was_y[i] - y) < ONE)
        x = (x + was_x[i]) / 2, y = (y + was_y[i]) / 2;
    bool sit = p->seat >= 0 && p->thing >= 0 && !p->walking;
    const struct thing *t = p->thing >= 0 && p->thing < THINGS ? &W.thing[p->thing] : 0;
    if (p->state == ST_HELD) {
        int base = p->what == DOCTOR ? 0 : p->what == NURSE ? 1 : p->what == PORTER ? 2 : 3;
        blit(P_STAFF + base * 2 * P_SHAPE + A_HELD + (tick_ / 5 & 1), held_x, held_y + 34, -1, false, dyed(p));
        return;
    }
    if (p->what == PATIENT && p->state == ST_SEEN && p->room >= 0 && W.room[p->room].main >= 0) {
        const struct thing *m = &W.thing[W.room[p->room].main];
        const struct pose *q = &seen_at[m->kind];
        x = m->x * ONE + (m->face ? q->v : q->u) * 16, y = m->y * ONE + (m->face ? q->u : q->v) * 16;
        up = q->up, pose = q->pose, way = m->face ? 3 - q->way : q->way;
        if (pose == A_STAND)
            pose += tick_ / 9 & 1;
        bias = pose == A_LIE ? 20 : up || pose >= A_SIT ? 14 : 8;
    } else if (sit && t) {
        struct spot s = seat_cell(t, p->seat);
        x = s.x * ONE + 128, y = s.y * ONE + 128, way = t->face ? E_ : S_, bias = 12, pose = A_SIT + ((tick_ / 40 + i) % 3 == 0);
        if (t->kind == T_BED)
            pose = A_LIE, up = 10, bias = 20, x = t->x * ONE + (t->face ? 272 : 128), y = t->y * ONE + (t->face ? 128 : 272);
        if (t->kind == T_LOO)
            up = 1;
    } else if (p->state == ST_WORK && p->room >= 0 && !p->walking) {
        const struct room *o = &W.room[p->room];
        int kind = o->main >= 0 ? W.thing[o->main].kind : T_NONE, face = o->main >= 0 ? W.thing[o->main].face : 0;
        bool busy = o->in >= 0 && W.folk[o->in].state == ST_SEEN;
        if (kind == T_DESK || kind == T_LOOK) {
            way = face ? E_ : S_, pose = busy ? A_WORK + (tick_ / 7 & 3) : A_SIT, bias = 4;
            if (!busy)
                x += face ? 0 : 0, up = 2;
        } else if (kind != T_BED)
            way = kind == T_COUNTER ? (face ? E_ : S_) : (face ? W_ : N_), pose = busy || kind == T_BENCHTOP ? A_WORK + (tick_ / 7 & 3) : pose;
    } else if (p->walking)
        pose = A_WALK + (p->step / 3 + 0) % 8;
    else if (p->state == ST_DOING)
        pose = A_SWEEP + (tick_ / 6 & 3);
    else if (p->what == PATIENT && p->bubble == B_HAPPY && p->cured)
        pose = A_HAPPY + (tick_ / 4 & 3);
    int sx = at_x(x, y), sy = at_y(x, y), z = near_of(x, y) + bias, high = 40;
    if (!seen(sx, sy, 50))
        return;
    bool back = way == N_ || way == W_, mirror = way == E_ || way == W_;
    for (int r = -3; r <= 3; r++)                               /* a shadow */
        for (int c = -8; c <= 8; c++)
            if (c * c + r * r * 6 < 56 && !up)
                shade(sx + c, sy + r);
    if (p->what == GOOSE)
        blit(P_GOOSE + back * 8 + (p->bubble ? 4 : 0) + (p->walking ? tick_ / 4 & 3 : 0), sx, sy, z, mirror, plain), high = 24;
    else if (p->what == CAT)
        blit(P_CAT + back * 8 + (p->walking ? tick_ / 4 % 6 : 6 + (tick_ / 30 & 1)), sx, sy - (t && sit ? 10 : 0), z + (t && sit ? 8 : 0), mirror, plain), high = 16;
    else if (p->what == PATIENT) {
        int ill = p->cured ? 18 : p->ill < 18 ? p->ill : 18;
        if (ill != 18 && pose >= A_WORK && pose != A_LIE)
            pose = A_STAND;
        blit((lady(p) ? P_WOMAN : P_MAN) + (ill * 2 + back) * P_SHAPE + pose, sx, sy - up, z, mirror, dyed(p));
    } else {
        int base = p->what == DOCTOR ? 0 : p->what == NURSE ? 1 : p->what == PORTER ? 2 : p->what == CLERK ? 3 : 4;
        if (base != 2 && pose >= A_SWEEP)
            pose = A_WORK + (tick_ / 7 & 3);
        blit(P_STAFF + (base * 2 + back) * P_SHAPE + pose, sx, sy - up, z, mirror, dyed(p));
    }
    if (t && sit && t->kind == T_BED)
        blit(P_BLANKET + t->face, at_x(t->x * ONE, t->y * ONE), at_y(t->x * ONE, t->y * ONE), z + 2, false, plain);
    if (pose == A_LIE)
        high = 26;
    else if (pose == A_SIT || pose == A_SIT + 1)
        high = 34;
    if (p->bubble && p->bt) {
        int by = sy - up - high - (p->bt > 250 ? 0 : 0);
        blit(P_BUBBLE, sx, by, 4000 + z, false, plain), blit(P_ICON + p->bubble, sx - 3, by - 12, 4000 + z, false, plain);
    }
}
static void draw_decor(void)
{
    struct spot g = gate();
    for (int y = -14; y < GH + 14; y++)
        for (int x = -14; x < GW + 14; x++) {
            int h = hash2(x + 77, y + 31), k = -1;
            if (ground_at(x, y) || on_path(x, y) || on_path(x + 1, y) || on_path(x, y + 1) || on_path(x - 1, y) || on_path(x, y - 1))
                continue;
            bool behind = true;                                 /* nothing tall in front of the building */
            for (int i = 1; i < 6 && behind; i++)
                if (ground_at(x - i, y - i) || ground_at(x - i, y) || ground_at(x, y - i) || ground_at(x - i, y - i + 1) || ground_at(x - i + 1, y - i))
                    behind = false;
            if (ground_at(x + 1, y) || ground_at(x, y + 1) || ground_at(x + 1, y + 1))
                continue;
            if (h % 17 == 0 && behind)
                k = h / 17 % 3 != 0;
            else if (h % 41 == 1)
                k = 2 + h / 41 % 3;
            if (k >= 0)
                blit(P_DECOR + k, at_x(x * ONE + 128, y * ONE + 128), at_y(x * ONE + 128, y * ONE + 128), near_of(x * ONE + 128, y * ONE + 128), false, plain);
        }
    for (int y = g.y + 3; y < GH; y += 4)
        for (int k = 0; k < 2; k++) {
            int x = (g.x + (k ? 2 : 0)) * ONE + (k ? 60 : -60);
            blit(P_DECOR + 5, at_x(x, y * ONE), at_y(x, y * ONE), near_of(x, y * ONE), false, plain);
        }
    int ax = (g.x + 4) * ONE, ay = (GH - 1) * ONE + 100;
    blit(P_DECOR + 6, at_x(ax, ay), at_y(ax, ay), near_of(ax, ay), false, plain);
}
static void draw_world(void)
{
    memset(zb, 0, sizeof zb);
    int x0, y0, x1, y1, x2, y2, x3, y3;                         /* only the squares that can be in the picture */
    square_at(0, 0, &x0, &y0), square_at(VW, 0, &x1, &y1), square_at(0, view_h + 60, &x2, &y2), square_at(VW, view_h + 60, &x3, &y3);
    (void)x1, (void)y2, (void)x2, (void)y1, (void)x0, (void)y0, (void)x3, (void)y3;
    for (int y = -16; y < GH + 16; y++)
        for (int x = -16; x < GW + 16; x++)
            draw_floor(x, y);
    for (int y = 0; y <= GH; y++)
        for (int x = 0; x <= GW; x++) {
            draw_walls(x, y);
            if (inside(x, y) && W.ground[AT(x, y)] && W.mess[AT(x, y)])
                blit(P_LITTER + MIN(2, W.mess[AT(x, y)] - 1), at_x(x * ONE, y * ONE), at_y(x * ONE, y * ONE), near_of(x * ONE, y * ONE), false, plain);
        }
    for (int i = 0; i < THINGS; i++)
        if (W.thing[i].kind)
            draw_thing(i);
    draw_decor();
    struct spot g = gate();
    int gx = g.x * ONE, gy = (g.y + 1) * ONE;
    blit(P_FRONT, at_x(gx, gy), at_y(gx, gy), near_of(gx, gy), false, plain);
    int wx = at_x(gx - 282, gy + 64), wy = at_y(gx - 282, gy + 64) - 50;
    text_on_wall(wx + 5, wy - ((wx + 5) >> 1) + 2, near_of(gx, gy) + 70, "HOSPITAL", K_RED + 1);
    EACH(i)
        if (W.folk[i].state != ST_HELD)
            draw_folk(i);
}
