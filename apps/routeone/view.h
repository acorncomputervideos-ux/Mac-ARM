#pragma once
/*
 * Route One's picture of the match (original): the ground with its crowd, the
 * men by how near they stand, the nets, the weather, and what is written over
 * it all. A screen of up to 480 x 270 dots; vw and vh say how much is seen.
 */
#define SMALL_W 480
#define SMALL_H 270
#include "apps/common/small.h"
#include "apps/routeone/teams.gen.h"
#include "apps/routeone/soccer.h"

enum { SUN, RAIN, SNOW, WEATHERS };
static int vw = 426, vh = 240;
static const uint8_t *men_data, *ground_data;
static uint32_t ground_pal[256];
static int weather, noise_, clock_;             /* how loud they are, 0 to 256; pictures shown */
static uint8_t sides_team[2];
static uint32_t man_pal[MEN + 2][2 + MATS * SHADES], shirt_of[2];

/* ---- colours: eight steps of each, as it was ---- */
static uint32_t nine(int r, int g, int b)
{
    int v[3] = { r, g, b };
    uint32_t o = 0;
    for (int i = 0; i < 3; i++) o = o << 8 | (uint32_t)(((so_clip(v[i], 0, 255) * 7 + 127) / 255) * 255 / 7);
    return o;
}
static int part(uint32_t c, int s) { return (int)(c >> s & 255); }
static void ramp(uint32_t *to, uint32_t c)
{
    int r = part(c, 16), g = part(c, 8), b = part(c, 0);
    bool lit = so_max(r, so_max(g, b)) > 90;
    to[0] = nine(r * 42 / 100, g * 42 / 100, b * 42 / 100), to[1] = nine(r * 68 / 100, g * 68 / 100, b * 68 / 100), to[2] = to[3] = nine(r, g, b);
    to[4] = lit ? nine(255 - (255 - r) * 45 / 100, 255 - (255 - g) * 45 / 100, 255 - (255 - b) * 45 / 100) : nine(r + 50, g + 50, b + 50);
}
struct kit { uint32_t shirt, two, sleeve, shorts, trim, sock, turn; uint8_t how; };
static struct kit kit_of(int t) { const struct team *k = &teams[t]; return (struct kit){ k->kit[0], k->kit[1], k->kit[2], k->kit[3], k->kit[4], k->kit[5], k->kit[6], k->how }; }
static int unlike(uint32_t a, uint32_t b) { return so_abs(part(a, 16) - part(b, 16)) * 3 + so_abs(part(a, 8) - part(b, 8)) * 4 + so_abs(part(a, 0) - part(b, 0)) * 2; }
static uint32_t middle(struct kit k) { return k.how ? mixed(k.shirt, k.two, 128) : k.shirt; }
static int apart(struct kit k, uint32_t c) { return k.how ? so_min(unlike(k.shirt, c), unlike(k.two, c)) : unlike(k.shirt, c); }
static void dress(int i, struct kit k, uint32_t skin, uint32_t hair)
{
    uint32_t m[MATS];
    m[MAT_SKIN] = skin, m[MAT_HAIR] = hair, m[MAT_TAIL] = hair, m[MAT_SHIRT] = k.shirt, m[MAT_SHIRT_U] = k.how & 1 ? k.two : k.shirt, m[MAT_SHIRT_V] = k.how & 2 ? k.two : k.shirt;
    m[MAT_SHIRT_UV] = k.how == 1 || k.how == 2 ? k.two : k.shirt, m[MAT_SLEEVE] = k.sleeve, m[MAT_SHORTS] = k.shorts, m[MAT_TRIM] = k.trim, m[MAT_SOCK] = k.sock, m[MAT_TURN] = k.turn;
    m[MAT_BOOT] = 0x242228, m[MAT_GLOVE] = 0xf0f0f0;
    man_pal[i][0] = man_pal[i][1] = 0;
    for (int j = 0; j < MATS; j++) ramp(&man_pal[i][2 + j * SHADES], m[j]);
    if ((hair >> 16 & 255) > 120 || i % 5) ramp(&man_pal[i][2 + MAT_TAIL * SHADES], skin);      /* most have it short at the back */
}
static void dress_all(int home, int away)
{
    static const uint32_t skins[3] = { 0xeca654, 0xa86432, 0x6e4020 }, hairs[6] = { 0x24140a, 0x24140a, 0x5a3418, 0xd8a848, 0xa84c18, 0x24140a };
    struct kit k[2] = { kit_of(home), kit_of(away) };
    if (apart(k[0], k[1].shirt) < 420 || (k[1].how && apart(k[0], k[1].two) < 200) || unlike(middle(k[0]), middle(k[1])) < 420) {      /* somebody has to change */
        static const uint32_t spare[5] = { 0xf0f0f4, 0x244ebe, 0xe8c020, 0xcc242a, 0x1f8a3a };
        struct kit *a = &k[1];
        int best = 0;
        for (int i = 1; i < 5; i++) if (so_min(apart(k[0], spare[i]), 700) > so_min(apart(k[0], spare[best]), 700)) best = i;
        a->shirt = a->sleeve = a->sock = spare[best], a->how = 0, a->two = a->trim = a->shorts = a->turn = best % 2 ? 0xf0f0f4 : 0x1c2860;
    }
    sides_team[0] = (uint8_t)home, sides_team[1] = (uint8_t)away;
    for (int i = 0; i < MEN; i++) {
        int s = i >= 11, n = i % 11, t = s ? away : home, how = teams[t].skins;
        uint32_t h = (uint32_t)(t * 31 + n * 17) * 2654435761u >> 24;
        int skin = how == 2 ? 2 : how == 1 ? (int)(h % 3) : h % 9 == 0;
        struct kit w = k[s];
        if (!n) w.shirt = w.two = w.sleeve = w.sock = teams[t].kit[7], w.how = 0, w.shorts = 0x242428, w.trim = w.turn = 0xf0f0f4;
        dress(i, w, skins[skin], skin ? 0x181008 : hairs[h / 9 % 6]);
    }
    struct kit ref = { 0x202026, 0xf0f0f4, 0x202026, 0x202026, 0xf0f0f4, 0x202026, 0xf0f0f4, 0 };
    dress(MEN, ref, skins[0], 0x909090);
    for (int s = 0; s < 2; s++) shirt_of[s] = nine(part(middle(k[s]), 16), part(middle(k[s]), 8), part(middle(k[s]), 0));
    if (unlike(shirt_of[0], 0) < 200) shirt_of[0] = 0x6d6d6d;
    for (int c = 0; c < 2 + MATS * SHADES; c++) man_pal[MEN + 1][c] = c > 1 && (c - 2) % SHADES > 2 ? 0x494949 : 0;       /* the cat is black */
    ramp(&man_pal[MEN + 1][2 + MAT_GLOVE * SHADES], 0xf0f0f0);
}

/* ---- where things are ---- */
static struct { int x, y; bool set; } cam;      /* the picture's top left corner, in sixteenths of a dot */
static int big_x(int x, int y) { return sm16(ground_data + 4) + (int)(((int64_t)(x + y) * ACROSS) >> 22); }
static int big_y(int x, int y) { return sm16(ground_data + 6) + (int)(((int64_t)(y - x) * DOWN) >> 22); }
static int up_by(int z) { return (int)(((int64_t)z * UPWARD) >> 22); }
static int see_x(int x, int y) { return big_x(x, y) - (cam.x >> 4); }
static int see_y(int x, int y) { return big_y(x, y) - (cam.y >> 4); }
static void look_at(int x, int y, bool now)
{
    int tx = (big_x(x, y) - vw / 2) * 16, ty = (big_y(x, y) - vh / 2 - 8) * 16;
    tx = so_clip(tx, 0, (GROUND_W - vw) * 16), ty = so_clip(ty, 0, (GROUND_H - vh) * 16);
    if (now || !cam.set) { cam.x = tx, cam.y = ty, cam.set = true; return; }
    int dx = tx - cam.x, dy = ty - cam.y;
    cam.x += dx / 14 + (dx > 0) - (dx < 0), cam.y += dy / 14 + (dy > 0) - (dy < 0);
}
static void follow(bool now)
{
    if (so.phase == PH_GOAL && so.wait < 290 && so.scorer >= 0) { look_at(so.m[so.scorer].x, so.m[so.scorer].y, now); return; }     /* whoever is running about */
    look_at(so.b.x + so.b.vx * 22, so.b.y + so.b.vy * 22, now);
}

/* ---- the ground ---- */
static void ground_open(void)
{
    int n = sm16(ground_data + 8);
    (void)n;
    for (int i = 0; i < CROWD; i++) ground_pal[i] = sm32(ground_data + 10 + 4 * i);
}
static void ground_colours(void)                /* the crowd gets up and sits down */
{
    static const uint32_t cloth[16] = { 0, 0x494949, 0xffb649, 0x6d4924, 0, 0x924900, 0, 0, 0, 0, 0xdb2400, 0x009292, 0x9249db, 0xffdb49, 0x929292, 0xb6b6b6 };
    const uint8_t *trio = ground_data + 10 + 4 * CROWD;
    int n = sm16(ground_data + 8), pace = noise_ > 190 ? 9 : noise_ > 90 ? 14 : 26;
    uint32_t c[16];
    memcpy(c, cloth, sizeof c);
    c[6] = shirt_of[0], c[7] = mixed(shirt_of[0], 0, 110), c[8] = shirt_of[1], c[9] = mixed(shirt_of[1], 0, 110);
    for (int i = 0; i < n; i++, trio += 3) {
        int beat = (clock_ / pace + trio[2] * 2) % 6;
        bool upright = noise_ > 190 ? beat < 3 : noise_ > 90 ? beat < 2 && (clock_ / 200 + trio[2]) % 2 : beat < 1 && (clock_ / 300 + trio[2]) % 3 == 0;
        ground_pal[CROWD + i] = c[trio[upright] & 15];
    }
}
static void draw_ground(void)
{
    uint32_t pal[256];
    ground_colours();
    memcpy(pal, ground_pal, sizeof pal);
    if (weather == SNOW) {                      /* it has been declared playable */
        static const uint32_t g[4] = { 0xb6b6db, 0xdbdbff, 0xdbdbdb, 0xffffff }, l[6] = { 0xb6b6db, 0x9292db, 0x6d6ddb, 0x4949b6, 0x2424b6, 0x2424b6 }, m[6] = { 0xdbdbdb, 0xb6b692, 0xb6926d, 0xb6926d, 0x926d49, 0x6d4924 };
        for (int i = 0; i < 4; i++) pal[i] = g[i];
        for (int i = 0; i < 6; i++) pal[10 + i] = l[i], pal[16 + i] = m[i];
        pal[24] = 0xdbdbdb, pal[25] = 0xb6b6b6, pal[26] = 0xffffff;
    } else if (weather == RAIN)
        for (int i = 0; i < 27; i++) pal[i] = nine(part(pal[i], 16) * 74 / 100, part(pal[i], 8) * 82 / 100, part(pal[i], 0) * 9 / 10 + 20);
    int x = cam.x >> 4, y = cam.y >> 4;
    const uint8_t *px = ground_data + 1024;
    for (int r = 0; r < vh; r++) {
        const uint8_t *from = px + (y + r) * GROUND_W + x;
        uint32_t *to = scr[r];
        for (int c = 0; c < vw; c++) to[c] = pal[from[c]];
    }
}

/* ---- the men ---- */
static void sprite_man(int frame, int side, int x, int y, const uint32_t *pal)
{
    const uint8_t *e = men_data + 8 + 8 * (frame * 16 + side), *px = men_data + sm32(men_data + 4) + sm32(e);
    int w = e[4], h = e[5];
    x += (int8_t)e[6], y += (int8_t)e[7];
    for (int r = so_max(0, -y); r < h && y + r < vh; r++) {
        const uint8_t *from = px + r * w;
        uint32_t *to = scr[y + r];
        for (int c = so_max(0, -x); c < w && x + c < vw; c++)
            if (from[c]) to[x + c] = pal[from[c]];
    }
}
static int frame_of(const struct man *m, int i)
{
    int v = so_far(m->vx, m->vy), t = m->t;
    bool k = i < MEN && is_keeper(i);
    switch (m->act) {
    case A_MOVE:
        if (v < 24) return (k ? F_KSTAND : F_STAND) + (((clock_ + i * 23) / 44) & 1);
        if (v > 122) return (k ? F_KRUN : F_RUN) + (m->legs >> 9 & 7);
        return k ? F_KRUN + (m->legs >> 9 & 7) : F_JOG + ((m->legs & 2047) * 6 >> 11);
    case A_KICK: return F_KICK + (t < 3 ? 0 : t < 5 ? 1 : t < 7 ? 2 : t < 13 ? 3 : 4);
    case A_SLIDE: return F_SLIDE + (t < 5 ? 0 : t < 34 ? 1 : 2);
    case A_HEAD: return t > 10 && !m->z ? F_STAND : F_HEAD + (t < 4 ? 0 : t < 13 ? 1 : 2);
    case A_THROW: return F_THROW + (t < 7 ? 0 : t < 12 ? 1 : 2);
    case A_FALL: return F_FALL + (t < 7 ? 0 : t < 18 ? 1 : t < 46 ? 2 : 3);
    case A_HURT: return F_HURT + (t / 22 & 1);
    case A_CHEER: { static const uint8_t f[4] = { 0, 2, 1, 2 }; return F_CHEER + f[(t + i * 5) / 9 & 3]; }
    case A_KNEES: return F_CHEER + 3;
    case A_PLANE: return F_PLANE + (t / 10 & 1);
    case A_SAD: return F_SAD;
    case A_OVER: return F_OVERHEAD + (t < 8 ? 0 : t < 18 ? 1 : t < 28 ? 2 : 3);
    case A_CARD: return F_CARD;
    case A_DIVE_L: return F_KLEFT + (t < 5 ? 0 : t < 28 ? 1 : 2);
    case A_DIVE_R: return F_KRIGHT + (t < 5 ? 0 : t < 28 ? 1 : 2);
    case A_HOLD: return F_KHOLD;
    case A_LOW: return F_KLOW;
    case A_UP: return F_KUP;
    case A_BOWL: return F_KTHROW + (t > 13);
    case A_WOBBLE: return k ? F_KWOB + (t / 5 & 3) : F_STAND;
    }
    return F_STAND;
}
static int side_of(int face) { return ((face + 8) >> 4) & 15; }
static void shade(int x, int y, int rx, int ry)                 /* every other dot: nobody had any other kind */
{
    for (int j = -ry; j <= ry; j++)
        for (int i = -rx; i <= rx; i++)
            if (!((i + j) & 1) && i * i * ry * ry + j * j * rx * rx <= rx * rx * ry * ry + 2) dot(x + i, y + j, 0);
}
static void man_shadow(const struct man *m)
{
    int x = see_x(m->x, m->y), y = see_y(m->x, m->y);
    if (x < -20 || x > vw + 20 || y < -10 || y > vh + 10) return;
    bool flat = m->act == A_SLIDE || m->act == A_HURT || (m->act == A_FALL && m->t > 10 && m->t < 46) || ((m->act == A_DIVE_L || m->act == A_DIVE_R) && m->t > 4);
    shade(x + (flat ? 0 : 3), y, flat ? 13 : 9, 2);
}

/* ---- who stands in front of whom ---- */
enum { T_MAN, T_BALL, T_CAT, T_FLAG, T_BACK, T_TOP, T_WALL, T_BAR, T_POST, T_LINE };
static struct thing { int key; uint8_t what, a, b; } thing[160];
static int things;
static void put_in(int key, int what, int a, int b)
{
    if (things >= 160) return;
    int i = things++;
    for (; i && thing[i - 1].key > key; i--) thing[i] = thing[i - 1];
    thing[i] = (struct thing){ key, (uint8_t)what, (uint8_t)a, (uint8_t)b };
}
enum { SLICES = 8, TOP_D = 95 * Q, LOW_D = 190 * Q };
#define STRING 0xb6b6b6
static int deep(int z) { return LOW_D - (int)((int64_t)(LOW_D - TOP_D) * z / GOAL_H); }
static int bulge(int e, int y, int z)           /* where the ball went in */
{
    if (!so.net_t || (so.net_x > PL / 2) != e) return 0;
    int d = so_abs(y - so.net_y) + so_abs(z - so.net_z);
    int much = 90 * Q * so.net_t / 50;
    if (so.net_t < 34 && so.net_t / 5 & 1) much = much * 2 / 3;
    return d > 190 * Q ? 0 : much * (190 * Q - d) / (190 * Q);
}
static void string_at(int x, int y, int z, int a, int b)
{
    if ((a + b) % 4 && (a - b) % 4) return;
    dot(see_x(x, y), see_y(x, y) - up_by(z), weather == SNOW ? 0x6d6d92 : STRING);
}
static void goal_part(int what, int e, int k)
{
    int w = e ? 1 : -1, gx = e ? PL : 0;
    int y0 = MID - GOAL_W + 2 * GOAL_W * k / SLICES, y1 = MID - GOAL_W + 2 * GOAL_W * (k + 1) / SLICES, sx = see_x(gx, MID);
    if (sx < -120 || sx > vw + 120) return;
    enum { DOT = 126 };                         /* a dot across, in Q */
    if (what == T_BACK) {
        for (int y = y0; y < y1; y += DOT)
            for (int j = 0; j <= 41; j++) { int z = GOAL_H * j / 41; string_at(gx + w * (deep(z) + bulge(e, y, z)), y, z, (y - MID + GOAL_W) / DOT, j); }
    } else if (what == T_TOP) {
        for (int y = y0; y < y1; y += DOT)
            for (int j = 0; j < 12; j++) string_at(gx + w * TOP_D * j / 12, y, GOAL_H, (y - MID + GOAL_W) / DOT, j * 2);
    } else if (what == T_WALL) {                /* k: which side */
        int y = MID + (k ? GOAL_W : -GOAL_W);
        for (int i = 0; i * DOT < LOW_D; i++)
            for (int j = 0; j <= 41; j++) if (i * DOT < deep(GOAL_H * j / 41)) string_at(gx + w * i * DOT, y, GOAL_H * j / 41, i, j);
    } else if (what == T_BAR) {
        for (int y = y0; y < y1; y += DOT / 2) {
            int x = see_x(gx, y), v = see_y(gx, y) - up_by(GOAL_H);
            dot(x, v - 1, 0xffffff), dot(x, v, 0xffffff), dot(x, v + 1, 0x929292);
        }
    } else if (what == T_POST) {
        int y = MID + (k ? GOAL_W : -GOAL_W), x = see_x(gx, y), v = see_y(gx, y);
        box(x - 1, v - up_by(GOAL_H) - 1, 2, up_by(GOAL_H) + 2, 0xffffff, 256), box(x + 1, v - up_by(GOAL_H), 1, up_by(GOAL_H) + 1, 0x6d6d6d, 256);
        int bx = gx + w * TOP_D, lx = gx + w * LOW_D;       /* and what holds the net up */
        for (int i = 0; i <= 42; i++) dot(see_x(lx + (bx - lx) * i / 42, y), see_y(lx + (bx - lx) * i / 42, y) - up_by(GOAL_H * i / 42), 0x929292);
        for (int i = 0; i <= 14; i++) dot(see_x(gx + w * TOP_D * i / 14, y), see_y(gx + w * TOP_D * i / 14, y) - up_by(GOAL_H), 0x929292);
    }
}
static void corner_flag(int k)
{
    int x = see_x(k & 1 ? PL : 0, k & 2 ? PW : 0), y = see_y(k & 1 ? PL : 0, k & 2 ? PW : 0);
    shade(x + 5, y, 5, 1);
    box(x, y - 25, 1, 26, 0xffffff, 256);
    for (int i = 0; i < 9; i++) {
        int h = 6 - i * 2 / 3, dy = so_sin(clock_ * 5 + i * 22) / 2600;
        for (int j = 0; j < h; j++) dot(x + 1 + i, y - 25 + dy + i / 3 + j, j == h - 1 ? 0x922400 : 0xff2400);
    }
}
static struct { int x; uint16_t legs; int v; } linesman[2];
static void line_step(void)
{
    for (int k = 0; k < 2; k++) {
        int want = k ? so_min(so_min(so.b.x, last_line(0)), PL / 2) : so_max(so.b.x, PL / 2), v;
        if (!linesman[k].x) linesman[k].x = k ? PL / 4 : PL * 3 / 4;
        v = so_clip((want - linesman[k].x) / 200, -165, 165);
        if (so_abs(v) < 20) v = 0;
        linesman[k].v += so_clip(v - linesman[k].v, -8, 8);
        linesman[k].x += linesman[k].v, linesman[k].legs = (uint16_t)(linesman[k].legs + so_abs(linesman[k].v) * 3 / 4);
    }
}
static struct man line_man(int k)
{
    struct man m = { .x = linesman[k].x, .y = k ? PW + 130 * Q : -130 * Q, .vx = linesman[k].v, .legs = linesman[k].legs };
    m.face = (uint8_t)(linesman[k].v > 20 ? 0 : linesman[k].v < -20 ? 128 : k ? 192 : 64);
    return m;
}
static void ring(int x, int y, uint32_t c, bool dots)           /* round the feet of whoever it is */
{
    int px = 99, py = 0;
    for (int a = 0; a <= 64; a++) {
        int i = x + so_cos(a * 4) * 12 / 4096, j = y + so_sin(a * 4) * 5 / 4096;
        if (i == px && j == py) continue;
        px = i, py = j;
        if (dots && ((a + clock_ / 4) & 7) < 4) continue;
        dot(i, j + 1, 0), dot(i, j, c);
    }
}
static const uint32_t pad_colour[2] = { 0xffdb00, 0x49dbff };
static void draw_match(void)
{
    draw_ground();
    things = 0;
    for (int s = 0; s < 2; s++) if (human(s) && so.phase != PH_OVER) {
        struct man *m = &so.m[so.cur[s]];
        ring(see_x(m->x, m->y), see_y(m->x, m->y), pad_colour[s], false);
        if (so.target >= 0 && team_of(so.target) == s && so.target != so.cur[s]) ring(see_x(so.m[so.target].x, so.m[so.target].y), see_y(so.m[so.target].x, so.m[so.target].y), pad_colour[s], true);
    }
    for (int i = 0; i < MEN; i++) man_shadow(&so.m[i]), put_in(so.m[i].y - so.m[i].x, T_MAN, i, 0);
    man_shadow(&so.ref), put_in(so.ref.y - so.ref.x, T_MAN, MEN, 0);
    for (int k = 0; k < 2; k++) { struct man m = line_man(k); man_shadow(&m), put_in(m.y - m.x, T_LINE, k, 0); }
    int bx = see_x(so.b.x, so.b.y), by = see_y(so.b.x, so.b.y), bz = up_by(so.b.z);
    if (so.b.z > 260 * Q && so.b.owner < 0) {   /* where it will come down */
        int n = 0, z = so.b.z, v = so.b.vz;
        while (z > 0 && n < 240) z += v, v -= GRAVITY, n++;
        int lx = so.b.x + so.b.vx * n, ly = so.b.y + so.b.vy * n, x = see_x(lx, ly), y = see_y(lx, ly);
        for (int i = -4; i <= 4; i++) if (i) dot(x + i, y + i / 2, weather == SNOW ? 0xdb0000 : 0xffffff), dot(x + i, y - i / 2, weather == SNOW ? 0xdb0000 : 0xffffff);
    }
    shade(bx + 1, by + 1, 3 + so_min(bz / 40, 3), 1), dot(bx, by + 1, 0), dot(bx + 1, by + 1, 0);
    put_in(so.b.y - so.b.x + (so.b.owner >= 0 && so.b.keep == so.b.owner ? 60 * Q : 8 * Q), T_BALL, 0, 0);
    if (so.cat_t > 1) shade(see_x(so.cat_x, so.cat_y), see_y(so.cat_x, so.cat_y), 7, 1), put_in(so.cat_y - so.cat_x, T_CAT, 0, 0);
    for (int k = 0; k < 4; k++) put_in((k & 2 ? PW : 0) - (k & 1 ? PL : 0), T_FLAG, k, 0);
    for (int e = 0; e < 2; e++) {
        int w = e ? -1 : 1, gx = e ? PL : 0;
        for (int k = 0; k < SLICES; k++) {
            int y = MID - GOAL_W + 2 * GOAL_W * k / SLICES + GOAL_W / SLICES;
            put_in(y - gx + w * 185 * Q, T_BACK, e, k), put_in(y - gx + w * 60 * Q, T_TOP, e, k), put_in(y - gx, T_BAR, e, k);
        }
        for (int k = 0; k < 2; k++) put_in(MID + (k ? GOAL_W : -GOAL_W) - gx + w * 90 * Q + (k ? 20 : -20) * Q, T_WALL, e, k), put_in(MID + (k ? GOAL_W : -GOAL_W) - gx + 2, T_POST, e, k);
    }
    for (int n = 0; n < things; n++) {
        struct thing *t = &thing[n];
        if (t->what == T_MAN) {
            const struct man *m = t->a == MEN ? &so.ref : &so.m[t->a];
            int x = see_x(m->x, m->y), y = see_y(m->x, m->y) - up_by(m->z);
            if (x < -40 || x > vw + 40 || y < -14 || y > vh + 60) continue;
            sprite_man(frame_of(m, t->a), side_of(m->face), x, y, man_pal[t->a]);
            if (t->a == MEN && m->act == A_CARD && m->t > 6) box(x + 1, y - 46, 5, 7, 0, 256), box(x + 2, y - 45, 3, 5, m->plan == 2 ? 0xff0000 : 0xffff00, 256);
        } else if (t->what == T_LINE) {
            struct man m = line_man(t->a);
            int x = see_x(m.x, m.y), y = see_y(m.x, m.y);
            if (x < -40 || x > vw + 40 || y < -14 || y > vh + 60) continue;
            sprite_man(frame_of(&m, MEN), side_of(m.face), x, y, man_pal[MEN]);
            bool raised = so.phase == PH_FREE && so.offside_of == -1 && so.sinned < -1;
            box(x + 6, y - (raised ? 42 : 16), 1, 9, 0x926d00, 256), box(x + 7, y - (raised ? 42 : 16), 5, 4, 0xffdb00, 256);
        } else if (t->what == T_BALL) {
            int k = P_BALL + (so.b.roll >> 3 & 3);
            blit(k, bx - 4, by - 7 - bz, false, 0xff6d00, weather == SNOW ? 150 : 0);
        } else if (t->what == T_CAT) {
            int v = so_abs(so.cat_dx) + so_abs(so.cat_dy);
            sprite_man(F_CAT + (v > 10 ? 1 + (clock_ / 4) % 6 : 0), side_of(so_angle(so.cat_dx, so.cat_dy)), see_x(so.cat_x, so.cat_y), see_y(so.cat_x, so.cat_y), man_pal[MEN + 1]);
        } else if (t->what == T_FLAG) corner_flag(t->a);
        else goal_part(t->what, t->a, t->b);
    }
    for (int s = 0; s < 2; s++) if (human(s) && so.phase != PH_OVER) {          /* off the edge: which way */
        struct man *m = &so.m[so.cur[s]];
        int x = see_x(m->x, m->y), y = see_y(m->x, m->y);
        if (x >= 0 && x < vw && y >= 10 && y < vh + 20) continue;
        x = so_clip(x, 7, vw - 8), y = so_clip(y, 34, vh - 30);
        for (int i = -4; i <= 4; i++) for (int j = -4; j <= 4; j++) if (so_abs(i) + so_abs(j) < 5) dot(x + i, y + j, so_abs(i) + so_abs(j) == 4 ? 0 : pad_colour[s]);
    }
    if (weather == RAIN) for (int i = 0; i < 90; i++) {
        uint32_t h = (uint32_t)(i * 7919 + 13) * 2654435761u;
        int x = (int)((h >> 8) % 560) - clock_ * 3 % 560, y = (int)((h >> 20) % 300) + clock_ * 9;
        x = ((x % 560) + 560) % 560 - 40, y = y % 300 - 20;
        for (int j = 0; j < 6; j++) dot(x - j / 3, y + j, j < 2 ? 0x6d92b6 : 0xb6dbff);
    }
    if (weather == SNOW) for (int i = 0; i < 110; i++) {
        uint32_t h = (uint32_t)(i * 6151 + 7) * 2654435761u;
        int y = ((int)((h >> 20) % 300) + clock_ * (2 + (i & 1)) / 2) % 300 - 20, x = (int)((h >> 6) % 500) + so_sin(clock_ + i * 40) / 700 - 10;
        dot(x, y, 0xffffff), dot(x + 1, y, 0xffffff), dot(x, y + 1, 0x9292db);
    }
}

/* ---- written over it ---- */
static void plate(int x, int y, int w, int h, uint32_t c)       /* a slab with its edges lit, as on everything that year */
{
    box(x, y, w, h, 0, 256);
    box(x + 1, y + 1, w - 2, h - 2, c, 256);
    uint32_t light = nine(part(c, 16) + 74, part(c, 8) + 74, part(c, 0) + 74), dark = nine(part(c, 16) * 55 / 100, part(c, 8) * 55 / 100, part(c, 0) * 55 / 100);
    box(x + 1, y + 1, w - 2, 1, light, 256), box(x + 1, y + 1, 1, h - 2, light, 256);
    box(x + 1, y + h - 2, w - 2, 1, dark, 256), box(x + w - 2, y + 1, 1, h - 2, dark, 256);
}
static int big_glyph(char c)
{
    static const char more[] = "!-.':&";
    if (c >= 'a' && c <= 'z') c = (char)(c - 32);
    if (c >= 'A' && c <= 'Z') return P_BIG + c - 'A';
    if (c >= '0' && c <= '9') return P_BIG + 26 + c - '0';
    for (int i = 0; more[i]; i++) if (more[i] == c) return P_BIG + 36 + i;
    return -1;
}
static int big_wide(const char *s)
{
    int w = 0;
    for (; *s; s++) { int g = big_glyph(*s); w += g < 0 ? 7 : pic_of(g).w - 3; }
    return w + 3;
}
static void big_at(int x, int y, const char *s)
{
    for (; *s; s++) {
        int g = big_glyph(*s);
        if (g >= 0) blit(g, x, y, false, 0, 0);
        x += g < 0 ? 7 : pic_of(g).w - 3;
    }
}
static void big_mid(int x, int y, const char *s) { big_at(x - big_wide(s) / 2, y, s); }
static void plain(int x, int y, const char *s, uint32_t c)      /* letters with a shadow and nothing more */
{
    for (; *s; s++) if (*s >= 32 && *s < 127) {
        int g = P_FONT + *s - 32;
        blit(g, x + 1, y + 1, false, 0, 256), blit(g, x, y, false, c, 256);
        x += pic_of(g).w;
    }
}
static void plain_mid(int x, int y, const char *s, uint32_t c) { plain(x - words_wide(s) / 2, y, s, c); }
static void copy_to(char *t, const char *s, int room) { int n = 0; for (; s[n] && n < room - 1; n++) t[n] = s[n]; t[n] = 0; }
static void add_to(char *t, const char *s, int room) { int n = 0; while (t[n]) n++; copy_to(t + n, s, room - n); }
static void radar(void)
{
    enum { RW = 88 };
    int x0 = vw / 2 - RW / 2, y0 = vh - 34, total = PL + PW;
#define RX(x, y) (x0 + (int)((int64_t)((x) + (y)) * RW / total))
#define RY(x, y) (y0 + (int)((int64_t)(PL + (y) - (x)) * (RW * 36 / 100) / total))
    for (int j = 0; j <= 60; j++)               /* the field, see-through */
        for (int i = 0; i <= 90; i += 1) if ((i + j) & 1) { int x = PL / 90 * i, y = PW / 60 * j; dot(RX(x, y), RY(x, y), 0x002400); }
    static const int8_t line[7][4] = { { 0, 0, 2, 0 }, { 0, 2, 2, 2 }, { 0, 0, 0, 2 }, { 2, 0, 2, 2 }, { 1, 0, 1, 2 } };
    for (int k = 0; k < 5; k++)
        for (int i = 0; i <= RW; i++) {
            int x = PL / 2 * line[k][0] + (int)((int64_t)(PL / 2 * (line[k][2] - line[k][0])) * i / RW), y = PW / 2 * line[k][1] + (int)((int64_t)(PW / 2 * (line[k][3] - line[k][1])) * i / RW);
            dot(RX(x, y), RY(x, y), weather == SNOW ? 0x2424b6 : 0xdbdbdb);
        }
    for (int i = 0; i < MEN; i++) {
        if (so.m[i].off) continue;
        int s = team_of(i), x = RX(so.m[i].x, so.m[i].y), y = RY(so.m[i].x, so.m[i].y);
        uint32_t c = human(s) && so.cur[s] == i && clock_ / 8 & 1 ? 0xffffff : s ? 0x49b6ff : 0xff4924;
        box(x, y, 2, 2, c, 256);
    }
    box(RX(so.b.x, so.b.y), RY(so.b.x, so.b.y), 2, 2, 0xffff00, 256);
#undef RX
#undef RY
}
static void two(char *t, int v) { t[0] = (char)('0' + v / 10 % 10), t[1] = (char)('0' + v % 10), t[2] = 0; }
static void scoreboard(void)
{
    char t[24];
    int m = minute(), sec = so.half_len ? (int)((uint64_t)so.clock * (so.half < 2 ? 2700 : 900) / so.half_len % 60) : 0;
    bool extra = so.clock > so.half_len;
    plate(6, 6, 146, 20, 0x495a6d);
    blit(P_FLAG + sides_team[0], 10, 8, false, 0, 0), blit(P_FLAG + sides_team[1], 124, 8, false, 0, 0);
    plain(37, 9, teams[sides_team[0]].tla, 0xffffff), plain(122 - words_wide(teams[sides_team[1]].tla), 9, teams[sides_team[1]].tla, 0xffffff);
    box(65, 9, 28, 14, 0, 256);
    int n = number(t, so.s[0].score);
    t[n] = '-', number(t + n + 1, so.s[1].score);
    plain_mid(79, 9, t, 0xffdb00);
    if (so.phase == PH_SHOOTOUT || (so.phase == PH_OVER && so.s[0].pens)) {
        plate(6, 25, 146, 16, 0x495a6d);
        for (int s = 0; s < 2; s++) for (int k = 0; k < so_max(5, so_min(so.s[s].pens, 7)); k++) {
            int p = so.s[s].pens, x = s ? 88 + k * 9 : 12 + k * 9;
            uint32_t c = k >= p ? 0x242424 : p - 1 - k < 8 && so.s[s].penbits >> (p - 1 - k) & 1 ? 0x24db00 : 0xdb2400;
            box(x, 29, 7, 7, 0, 256), box(x + 1, 30, 5, 5, c, 256);
        }
        return;
    }
    plate(vw - 50, 6, 44, 20, 0x495a6d);
    box(vw - 46, 9, 36, 14, 0, 256);
    two(t, m / 1 % 100), t[2] = ':', two(t + 3, sec);
    if (m > 99) number(t, m), t[3] = ':', two(t + 4, sec);
    plain_mid(vw - 28, 9, t, extra ? 0xff4924 : 0xffdb00);
}
static void who_has_it(void)
{
    for (int s = 0; s < 2; s++) {
        int i = so.cur[s], o = so.b.owner >= 0 ? so.b.owner : so.b.last;
        bool pen = so.phase == PH_PEN || so.phase == PH_SHOOTOUT;
        if (pen && so.taker >= 0) i = s == so.taker_side ? so.taker : s * 11;        /* the one with the ball, and the one in the goal */
        else if (!human(s)) { if (o < 0 || team_of(o) != s) continue; i = o; }
        const char *name = teams[sides_team[s]].men[i % 11];
        char t[24];
        int n = number(t, i % 11 + 1);
        t[n] = ' ', copy_to(t + n + 1, name, (int)sizeof t - n - 1);
        int w = words_wide(t) + 12, x = s ? vw - 6 - w : 6;
        plate(x, vh - 22, w, 17, human(s) ? s ? 0x006d92 : 0x926d00 : 0x495a6d);
        plain(x + 6, vh - 21, t, 0xffffff);
        if (human(s) && so.charge[s]) {         /* how hard */
            int q = so.charge[s] * 60 / 100;
            plate(s ? vw - 72 : 6, vh - 33, 66, 9, 0x242424);
            for (int k = 0; k < q; k++) box((s ? vw - 69 : 9) + k, vh - 31, 1, 5, k < 24 ? 0x24b600 : k < 46 ? 0xffdb00 : 0xff2400, 256);
        }
    }
}
