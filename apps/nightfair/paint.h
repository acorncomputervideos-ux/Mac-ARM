#pragma once
/* Night Fair's pictures (2.0; original): the table that never moves, then what does. Places are the table's, halved. */
#include "apps/nightfair/pix.h"
#include "apps/nightfair/table.h"

enum { PW_ = TB_W / 2, SIDE_ = LW - PW_ };      /* the table, and the panel beside it */
struct show {                           /* what the program tells the picture */
    int age, wheel, pull, place;
    uint32_t shown, best[5];
    const char *say;                    /* what has just happened, or NULL */
    bool new_words, demo;
};

static int co(int a, int r) { return (int)((ph_cos(a) * (int64_t)r + 8192) >> 14); }     /* a: 65536 is once round */
static int si(int a, int r) { return (int)((ph_sin(a) * (int64_t)r + 8192) >> 14); }
static uint32_t px_seed;
static int chance(int n) { px_seed = px_seed * 1103515245u + 12345u; return (int)((px_seed >> 16) % (uint32_t)n); }

static uint16_t blend(uint16_t a, uint16_t b, int t, int n, int y)      /* of 4,096 colours, with alternate lines between steps */
{
    uint16_t o = 0;
    for (int s = 0; s < 12; s += 4) {
        int p = a >> s & 15, q = b >> s & 15;
        o |= (uint16_t)(((p * (n - t) + q * t) * 2 + (y & 1 ? n + n / 2 : n / 2)) / (2 * n) << s);
    }
    return o;
}
static void copper(const struct show *w)
{
    static const struct { int y; uint16_t c; } stop[] = { { 0, 0x003 }, { 70, 0x116 }, { 130, 0x418 }, { 175, 0x827 }, { 205, 0xd54 }, { 222, 0xfa5 }, { LH, 0xfa5 } };
    for (int y = 0, i = 0; y < LH; y++) {
        while (y >= stop[i + 1].y)
            i++;
        px_copper[y] = blend(stop[i].c, stop[i + 1].c, y - stop[i].y, stop[i + 1].y - stop[i].y, y);
        if (tb_flash && tb_ballno) {                    /* bars of light roll down the sky */
            static const uint16_t bars[] = { 0xf33, 0xf93, 0xfe4, 0x4d5, 0x4bf, 0x85f, 0xe5c };
            int k = (y + LH - w->age * 3 % 112 + 112) % 112, in = k % 16, d = in < 8 ? in : 15 - in;
            px_copper[y] = blend(px_copper[y], bars[k / 16], d, 9, y);
        }
    }
}

static void light(int x, int y, int r, const struct ramp *c, bool on)   /* a lamp under its lens */
{
    if (on) {
        round_veil(x, y, r + 3, c->c[2]);
        round_veil(x, y, r + 2, c->c[3]);
    }
    round_flat(x, y, r + 1, X_INK);
    if (on)
        globe(x, y, r, c, 95);
    else
        for (int j = -r; j <= r; j++)
            for (int i = -r; i <= r; i++)
                if (i * i + j * j <= r * r + r / 2)
                    dot(x + i, y + j, i + j > r / 2 ? c->c[1] : c->c[0]);
    if (r > 2)
        dot(x - r / 2, y - r / 2, on ? X_WHITE : c->c[2]);
}
static void rail(const struct tb_seg *s, int pass)
{
    int x0 = s->x0 / 2, y0 = s->y0 / 2, x1 = s->x1 / 2, y1 = s->y1 / 2;
    bool rub = s->kind != K_WALL;
    if (pass == 0)
        line(x0 + 2, y0 + 3, x1 + 2, y1 + 3, X_INK, 3);
    else if (pass == 1)
        line(x0, y0, x1, y1, X_INK, 5);
    else if (pass == 2)
        line(x0, y0, x1, y1, rub ? s->kind == K_SLING ? X_RED2 : X_GO1 : X_ST1, 3);
    else if (pass == 3)
        line(x0, y0, x1, y1, rub ? s->kind == K_SLING ? X_RED3 : X_GO3 : X_ST3, 1);
    else if (rub) {                                     /* a post at each end */
        round_flat(x0, y0, 3, X_INK), globe(x0, y0, 2, &R_STEEL, 60);
        round_flat(x1, y1, 3, X_INK), globe(x1, y1, 2, &R_STEEL, 60);
    }
}
static void tent(int x, int y, int w, int h, const struct ramp *a, const struct ramp *b)
{
    enum { N = 7 };
    int foot = y + h * 3 / 4;
    bar(x - w * 3 / 8 - 1, y, w * 3 / 4 + 2, foot - y + 1, X_INK);
    for (int i = 0; i < N; i++) {                       /* the walls, darker to the right */
        int l = x - w * 3 / 8 + w * 3 / 4 * i / N, r = x - w * 3 / 8 + w * 3 / 4 * (i + 1) / N;
        slope(l, y, r - l, foot - y, i & 1 ? b : a, 120 - i * 8, 20);
    }
    int door[] = { x, y + 4, x + w / 11, foot - 1, x - w / 11, foot - 1 };
    shape(door, 3, &R_GOLD, 250, 120);
    for (int e = 1; e >= 0; e--)                        /* its edge, then the roof's stripes */
        for (int i = 0; i < N; i++) {
            int p[] = { x, y - h - e, x - w / 2 + w * i / N - e, y + e, x - w / 2 + w * (i + 1) / N + e, y + e };
            static const struct ramp ink = { 1, { X_INK } };
            shape(p, 3, e ? &ink : i & 1 ? b : a, 215 - i * 12, 120 - i * 10);
        }
    for (int i = 0; i < N; i++) {                       /* scallops along the eaves */
        int m = x - w / 2 + w * (2 * i + 1) / (2 * N), q = w / (2 * N);
        for (int j = 0; j <= q; j++)
            for (int k = -q; k <= q; k++)
                if (k * k + j * j <= q * q)
                    dot(m + k, y + j, j * j + k * k > (q - 1) * (q - 1) ? X_INK : shade(i & 1 ? b : a, 170 - i * 12, m + k, y + j));
    }
    bar(x, y - h - 8, 1, 9, X_ST3);
    int flag[] = { x + 1, y - h - 8, x + 7, y - h - 6, x + 1, y - h - 4 };
    shape(flag, 3, &R_GOLD, 240, 150);
}
static void lamplight(int x, int y) { dot(x, y, chance(3) ? X_GO3 : X_BL3); }
static void town(void)                  /* the far side of the fair, against the last of the light */
{
    static const int8_t rise[] = { 9, 9, 10, 12, 15, 19, 23, 26, 28, 28, 27, 24, 20, 15, 11, 8, 7, 8, 11, 14, 16, 17, 16, 14, 11, 9, 8, 8 };
    for (int x = 104; x < 211; x++) {                   /* the railway of thrills, on its trestles */
        int i = (x - 104) / 4, y = 212 - (rise[i] * (4 - (x - 104) % 4) + rise[i < 27 ? i + 1 : 27] * ((x - 104) % 4)) / 4;
        for (int j = y; j < 214; j++)
            if (j < y + 2 || (x - 104) % 6 == 0 || (x + j) % 12 == 0)
                dot(x, j, X_PU0);
        if (x % 9 == 0)
            lamplight(x, y - 1);
    }
    int tower[] = { 24, 172, 31, 172, 37, 214, 18, 214 };       /* the helter-skelter */
    shape(tower, 4, &R_PINK, 0, 60);
    for (int i = 0; i < 5; i++)
        line(23 - i, 178 + i * 7, 33 + i, 182 + i * 7, i & 1 ? X_PU2 : X_GO2, 1);
    int cone[] = { 27, 162, 34, 172, 21, 172 };
    shape(cone, 3, &R_RED, 190, 70);
    lamplight(27, 161);
    for (int i = 0; i < 14; i++) {                      /* stalls and roofs */
        int x = 38 + i * 12 + chance(5), h = 5 + chance(6), w = 9 + chance(5);
        bar(x, 214 - h, w, h, X_PU0);
        for (int k = 0; k < 3; k++)
            lamplight(x + 1 + chance(w - 2), 214 - 1 - chance(h - 2));
    }
}
static void star(int x, int y, int r, const struct ramp *c)
{
    for (int e = 1; e >= 0; e--)
        for (int k = 0; k < 5; k++) {
            int a = k * 13107 - 16384, p[] = { x, y, x + co(a - 6553, r * 2 / 5 + e), y + si(a - 6553, r * 2 / 5 + e), x + co(a, r + 2 * e), y + si(a, r + 2 * e), x + co(a + 6553, r * 2 / 5 + e), y + si(a + 6553, r * 2 / 5 + e) };
            static const struct ramp ink = { 1, { X_INK } };
            shape(p, 4, e ? &ink : c, 240, 130);
        }
}
static bool in_arch(int x, int y)       /* inside the cabinet's top? */
{
    int64_t dx = x - 110, dy = y - 90;
    return y >= 90 ? x >= 9 && x <= 211 : dx * dx * 79 * 79 + dy * dy * 100 * 100 <= 100ll * 100 * 79 * 79;
}

static void panel_back(void)
{
    slope(PW_, 0, SIDE_, LH, &(struct ramp){ 4, { X_NAVY, X_PU0, X_BL0, X_PU1 } }, 215, 0);
    for (int y = 0; y < LH; y++) {                      /* a barley-sugar pole between them */
        static const uint8_t pole[] = { X_GO4, X_GO3, X_GO2, X_GO1 }, red[] = { X_RED3, X_RED2, X_RED2, X_RED1 };
        for (int x = 0; x < 4; x++)
            dot(PW_ + x, y, (x + y) % 12 < 6 ? red[x] : pole[x]);
        dot(PW_ - 1, y, X_INK), dot(PW_ + 4, y, X_INK);
    }
    int x = PW_ + 8, w = SIDE_ - 11;                    /* the display's frame */
    bar(x - 1, 5, w + 2, 80, X_INK);
    slope(x, 6, w, 78, &R_STEEL, 230, 60);
    frame(x, 6, w, 78, X_WHITE, X_ST0);
    bar(x + 4, 13, w - 8, 64, X_INK);
    frame(x + 3, 12, w - 6, 66, X_ST0, X_WHITE);
    for (int i = 0; i < 4; i++)
        dot(x + (i & 1 ? w - 3 : 2), i & 2 ? 81 : 8, X_INK);
    static const struct { int y, h; const char *t; } box[] = { { 90, 52, "" }, { 147, 78, "BEST AT THE FAIR" }, { 230, 110, "KEYS" } };
    for (int i = 0; i < 3; i++) {
        bar(x - 1, box[i].y - 1, w + 2, box[i].h + 2, X_INK);
        slope(x, box[i].y, w, box[i].h, &(struct ramp){ 3, { X_NAVY, X_BLUE0, X_PU0 } }, 0, 255);
        frame(x, box[i].y, w, box[i].h, X_PU2, X_PU1);
        if (*box[i].t) {
            slope(x + 1, box[i].y + 1, w - 2, 12, &R_RED, 150, 70);
            bar(x + 1, box[i].y + 13, w - 2, 1, X_INK);
            words(x + w / 2 - wide(box[i].t, 16, 1) / 2, box[i].y + 4, box[i].t, 16, 1, 1, X_GO4, X_RED0);
        }
    }
    static const char *const keys[][2] = { { "Z /<", "LEFT FLIPPER" }, { "/ />", "RIGHT FLIPPER" }, { "SPACE", "PULL, LET GO" }, { "X C .", "NUDGE" }, { "P", "PAUSE" } };
    for (int i = 0; i < 5; i++) {
        int kw = wide(keys[i][0], 9, 1);
        if (i < 2) {                                    /* two caps, a letter's and an arrow's */
            for (int k = 0; k < 2; k++) {
                bar(x + 5 + k * 15, 246 + i * 21, 13, 11, X_INK), slope(x + 6 + k * 15, 247 + i * 21, 11, 9, &R_STEEL, 255, 150);
                char c[2] = { k ? i ? '>' : '<' : i ? '/' : 'Z', 0 };
                middle(x + 12 + k * 15, 248 + i * 21, c, X_INK);
            }
            words(x + 5, 258 + i * 21, keys[i][1], 14, 1, 1, X_BL3, 0);
        } else {
            int y = 289 + (i - 2) * 16;
            bar(x + 5, y - 2, kw + 6, 11, X_INK), slope(x + 6, y - 1, kw + 4, 9, &R_STEEL, 255, 150);
            words(x + 8, y, keys[i][0], 9, 1, 1, X_INK, 0);
            if (i > 2)
                words(x + 12 + kw + 4, y, keys[i][1], 14, 1, 1, X_BL3, 0);
            else
                words(x + 12 + kw + 2, y, "PULL", 4, 1, 1, X_BL3, 0);
        }
    }
}

static void paint_table(void)
{
    px = px_back, px_seed = 77;
    for (int y = 0; y < LH; y++)
        for (int x = 0; x < LW; x++)
            px[y][x] = 0;
    for (int i = 0; i < 90; i++) {                      /* stars, a few with points */
        int x = 10 + chance(200), y = 12 + chance(130), c = i % 3 ? X_ST1 : i % 2 ? X_BL3 : X_ST3;
        dot(x, y, c);
        if (i % 15 == 0)
            dot(x - 1, y, X_ST0), dot(x + 1, y, X_ST0), dot(x, y - 1, X_ST0), dot(x, y + 1, X_ST0), dot(x, y, X_WHITE);
    }
    round_veil(48, 66, 18, X_PU1);                      /* the moon in its haze */
    globe(48, 66, 14, &(struct ramp){ 4, { X_WD1, X_GO3, X_GO4, X_WHITE } }, 50);
    static const int8_t hole[][3] = { { -5, -3, 3 }, { 4, 3, 4 }, { -4, 7, 2 }, { 6, -6, 2 }, { 0, -9, 1 } };
    for (int i = 0; i < 5; i++)
        round_veil(48 + hole[i][0], 66 + hole[i][1], hole[i][2], X_WD1);
    town();
    /* the grass, and the light thrown up from between the flippers */
    for (int y = 214; y < LH; y++)
        for (int x = 0; x < PW_; x++) {
            int dy = 380 - y, dx = x - 102, ray = 0;
            for (int k = -7; k <= 7; k++)
                ray += dx * 1024 > dy * k * (150 + (k < 0 ? -k : k) * 14);
            int v = y < 232 ? 230 - (y - 214) * 9 : 90 + (y - 232);
            static const struct ramp grass = { 4, { X_GR0, X_GR0, X_GR1, X_GR1 } }, dark = { 3, { X_NAVY, X_BLUE0, X_BL0 } }, plum = { 4, { X_NAVY, X_PU0, X_PU1, X_PU1 } };
            dot(x, y, y < 230 + ((x * 7 ^ x >> 2) & 3) ? shade(&grass, v, x, y) : shade(ray & 1 ? &plum : &dark, v, x, y));
        }
    tent(52, 220, 50, 22, &R_RED, &R_CREAM);
    tent(154, 219, 42, 19, &R_BLUE, &R_CREAM);
    tent(102, 244, 66, 27, &R_GOLD, &R_RED);
    static const int people[] = { 30, 60, 74, 82, 128, 137, 143, 172 };         /* somebody is always about */
    for (int i = 0; i < 8; i++) {
        int x = people[i], y = 238 + i * 5 % 4;
        bar(x, y - 5, 3, 5, i & 1 ? X_BL1 : X_RED1), bar(x, y, 1, 3, X_INK), bar(x + 2, y, 1, 3, X_INK), bar(x, y - 8, 3, 3, X_WD1), bar(x, y - 9, 3, 1, i % 3 ? X_WD0 : X_GO2);
    }
    /* the ring of lights that means another go, and the name */
    star(102, 281, 12, &R_BLUE);
    round_flat(102, 281, 6, X_INK);
    int left = 102 - (wide("NIGHT", 5, 2) + 8 + wide("FAIR", 4, 2)) / 2;
    bar(28, 318, 148, 21, X_INK);
    slope(29, 319, 146, 19, &(struct ramp){ 3, { X_NAVY, X_PU0, X_PU1 } }, 0, 200);
    frame(29, 319, 146, 19, X_GO3, X_GO1);
    words(left, 321, "NIGHT", 5, 2, 2, 33, X_INK);
    words(left + wide("NIGHT", 5, 2) + 8, 321, "FAIR", 4, 2, 2, 33, X_INK);
    /* the plastics over the kickers */
    for (int k = 0; k < 2; k++) {
        int p[] = { k ? 160 : 45, 231, k ? 160 : 45, 259, k ? 143 : 62, 270 };
        shape(p, 3, &R_PINK, 250, 60);
        star(k ? 154 : 50, 253, 4, &R_GOLD);
    }
    /* outside the arch: painted wood, lined with gold */
    for (int y = 0; y < LH; y++)
        for (int x = 0; x < PW_ - 1; x++)
            if (!in_arch(x, y) || (x > 195 && y > 328)) {
                bool d = (((x + y) / 2 + 100) % 12 < 6) != (((x - y) / 2 + 300) % 12 < 6);
                dot(x, y, shade(&(struct ramp){ 4, { X_PU0, X_RED0, X_RED1, X_RED2 } }, (d ? 150 : 60) + (90 - (y < 90 ? y : 90)), x, y));
            }
    for (int i = 0; i < 2; i++)
        star(i ? 205 : 14, 14, 9, &R_GOLD);
    for (int pass = 0; pass < 5; pass++)
        for (int i = 0; i < TB_NWALLS + TB_NARCH; i++)
            if (tb_seg[i].kind != K_TARGET && tb_seg[i].kind != K_BELL && tb_seg[i].kind != K_GATE)
                rail(&tb_seg[i], pass);
    /* arrows on the wood: up the lanes, and to the cup */
    for (int i = 0; i < 3; i++) {
        int x = 85 + i * 18, p[] = { x, 72, x + 4, 77, x - 4, 77 };
        shape(p, 3, &R_BLUE, 200, 90);
    }
    panel_back();
    px = px_scr;
}

static void wheel(int cx, int cy, int r, int at)        /* the big wheel behind everything, turning */
{
    static const struct ramp *const car[] = { &R_RED, &R_GOLD, &R_GREEN, &R_BLUE, &R_PINK, &R_GOLD, &R_BLUE, &R_PINK };
    line(cx, cy, cx - r * 2 / 3, cy + r + 11, X_INK, 4), line(cx, cy, cx + r * 2 / 3, cy + r + 11, X_INK, 4);
    line(cx, cy, cx - r * 2 / 3, cy + r + 11, X_ST0, 2), line(cx, cy, cx + r * 2 / 3, cy + r + 11, X_ST1, 2);
    for (int i = 0; i < 16; i++) {
        int a = at * 16 + i * 4096;
        line(cx, cy, cx + co(a, r), cy + si(a, r), i & 1 ? X_ST0 : X_ST1, 1);
        for (int k = 0; k < 2; k++)
            line(cx + co(a, r - k * 8), cy + si(a, r - k * 8), cx + co(a + 4096, r - k * 8), cy + si(a + 4096, r - k * 8), k ? X_ST1 : X_ST2, 1);
        dot(cx + co(a, r - 4), cy + si(a, r - 4), (i + at / 90) & 1 ? X_GO4 : X_RED3);
    }
    for (int i = 0; i < 8; i++) {
        int a = at * 16 + i * 8192, x = cx + co(a, r), y = cy + si(a, r);
        bar(x - 4, y, 9, 7, X_INK);
        slope(x - 3, y + 3, 7, 3, car[i], 170, 70);
        bar(x - 3, y + 1, 7, 1, car[i]->c[2]);
        dot(x - 1, y + 2, X_WD1), dot(x + 1, y + 2, X_WD1);
        dot(x, y - 1, X_ST2);
    }
    round_flat(cx, cy, 4, X_INK), globe(cx, cy, 3, &R_GOLD, 40);
}

static void draw_ball(int x, int y)     /* polished steel: the sky in the top of it, the table in the bottom */
{
    static const char look[10][11] = { "...1111...", ".11888811.", ".18998771.", "1899987661", "1889887651", "1788776541", "1455443331", ".14433341.", ".11556611.", "...1111..." };
    for (int j = 1; j < 11; j++)                        /* its shadow */
        for (int i = 0; i < 10; i++)
            if (look[j - 1][i] != '.' && ((x + i + y + j) & 1))
                dot(x + i - 2, y + j - 2, X_INK);
    for (int j = 0; j < 10; j++)
        for (int i = 0; i < 10; i++)
            if (look[j][i] != '.')
                dot(x + i - 5, y + j - 5, look[j][i] - '0');
}

static void draw_flipper(int i)
{
    const struct tb_flip *f = &tb_flip[i];
    int c = (int)(ph_cos(f->a) * (i ? -1 : 1)), s = (int)ph_sin(f->a), fx = f->x / 2, fy = f->y / 2;
    for (int pass = 0; pass < 4; pass++)                /* shadow, edge, rubber, top */
        for (int y = fy - 34; y < fy + 34; y++)
            for (int x = fx - 34; x < fx + 34; x++) {
                int dx = x - fx - (pass ? 0 : 2), dy = y - fy - (pass ? 0 : 4);
                int along = (dx * c + dy * s) >> 10, off = (dy * c - dx * s) >> 10;     /* sixteenths of a dot */
                int t = along < 0 ? 0 : along > 27 * 16 ? 27 * 16 : along, e = along - t;
                int r = (pass == 0 ? 76 : pass == 1 ? 84 : pass == 2 ? 68 : 40) - t * (pass == 3 ? 26 : 34) / (27 * 16);
                if (e * e + off * off > r * r || (pass == 0 && ((x + y) & 1)))
                    continue;
                dot(x, y, pass < 2 ? X_INK : shade(pass == 2 ? &R_RED : &R_CREAM, pass == 2 ? 150 - dy * 14 : 200 - dy * 16, x, y));
            }
    round_flat(fx, fy, 2, X_INK), globe(fx, fy, 1, &R_STEEL, 80);
}

static void bumper(int i, bool on)
{
    static const struct ramp *const cap[] = { &R_RED, &R_BLUE, &R_GOLD };
    int x = tb_bumper[i].x / 2, y = tb_bumper[i].y / 2, r = tb_bumper[i].r / 2;
    round_veil(x + 3, y + 5, r, X_INK);
    if (on)
        round_veil(x, y, r + 4, cap[i]->c[3]);
    round_flat(x, y, r + 1, X_INK);
    globe(x, y, r, &R_STEEL, 60);                       /* the ring, then the striped top */
    int q = r - (tb_bump[i] > TB_HZ / 12 ? 0 : 2);
    round_flat(x, y, q, X_INK);
    for (int k = -q; k <= q; k++)
        for (int j = -q; j <= q; j++)
            if (j * j + k * k <= (q - 1) * (q - 1) + (q - 1) / 2) {
                int up = (j < 0) ^ (k < 0), a = j < 0 ? -j : j, b = k < 0 ? -k : k;     /* eight slices */
                bool white = (up ^ (a > b)) && a * a + b * b > 9;
                dot(x + j, y + k, shade(white ? &R_CREAM : cap[i], (on ? 220 : 140) - (j + k) * 9 + (white ? 30 : 0), x + j, y + k));
            }
    round_flat(x, y, 2, X_INK), globe(x, y, 1, &R_GOLD, on ? 120 : 40);
}

static void draw_table(const struct show *w)
{
    int age = w->age;
    bool blink = age / 10 % 2, party = tb_flash && age / 3 % 2;
    wheel(102, 184, 30, w->wheel);
    for (int i = 0; i < 24; i++) {                      /* bulbs along the arch, running */
        int a = 32768 + i * 32768 / 23, on = tb_flash ? (i + age / 3) % 2 : (i + age / 9) % 4 == 0;
        light(110 + co(a, 106), 90 + si(a, 84), 2, i % 3 == 0 ? &R_GOLD : i % 3 == 1 ? &R_RED : &R_BLUE, on);
    }
    for (int i = 0; i < 3; i++)                         /* the lanes */
        light(85 + i * 18, 64, 4, &R_GOLD, tb_lane[i] || party || (tb_skill == i && blink));
    for (int i = 0; i < 4; i++) {                       /* F, A, I and R */
        int y = 153 + i * 17;
        char s[2] = { "FAIR"[i], 0 };
        if (!tb_target[i]) {
            bar(11, y - 8, 6, 16, X_INK), slope(12, y - 7, 4, 14, &R_CREAM, 230, 130);
            bar(12, y - 3, 4, 6, X_RED2), bar(12, y - 3, 1, 6, X_RED3);
        }
        light(25, y, 6, &R_GOLD, tb_target[i] || party);
        middle(25 + (i == 2), y - 3, s, tb_target[i] || party ? X_RED0 : X_GO3);
    }
    light(151, 165, 3, &R_GREEN, tb_wheel_lit ? blink : tb_multi ? age / 5 % 2 : party);        /* before the cup */
    light(145, 175, 3, &R_GREEN, tb_wheel_lit ? !blink : tb_multi ? age / 5 % 2 : party);
    round_flat(TB_CUPX / 2, TB_CUPY / 2, 8, X_INK), globe(TB_CUPX / 2, TB_CUPY / 2, 7, &R_STEEL, 0), round_flat(TB_CUPX / 2, TB_CUPY / 2, 5, X_INK);
    int h = tb_spin_left ? 1 + age * 3 % 9 / 2 : 2;     /* the spinner */
    bar(176, 134, 18, 1, X_ST2), bar(177, 134 - h, 16, 2 * h + 1, X_INK), slope(178, 135 - h, 14, 2 * h - 1, &R_GOLD, 240, 110);
    for (int i = 0; i < 7; i++)                         /* the high striker: a column of lights beside its bell */
        light(187 - i, 223 - i * 7, 2, i > 4 ? &R_RED : &R_GOLD, tb_bell && tb_bell_high >= (i + 1) * 13 && (tb_bell_high < 90 || blink));
    bar(189, 189, 6, 17, X_INK), slope(190, 190, 4, 15, &R_GOLD, 255, 90);
    for (int i = 0; i < 3; i++)
        bumper(i, tb_bump[i] > 0 || (tb_frenzy && blink));
    for (int i = 0; i < 2; i++)                         /* the kickers' rubber jumps out */
        if (tb_sling[i]) {
            int x0 = i ? 161 : 44, x1 = i ? 141 : 64, m = (x0 + x1) / 2 + (i ? -5 : 5);
            line(x0, 227, m, 248, X_WHITE, 2), line(m, 248, x1, 272, X_WHITE, 2);
        }
    light(102, 281, 4, &R_RED, tb_ballno && tb_save > 0 && !tb_tilt && (tb_save > 3 * TB_HZ || blink));       /* another go */
    line(195, 75, 210, 64, X_INK, 3), line(195, 75, 210, 64, X_GO3, 1);
    int back = w->pull * 11 / 100;                      /* the plunger, and its spring */
    bar(200, 328 + back, 6, LH - 328 - back, X_INK);
    for (int y = 331 + back; y < LH; y++)
        bar(201, y, 4, 1, (y - back) * 11 / (12 - back / 2) % 3 ? X_ST2 : X_ST0);
    bar(198, 327 + back, 10, 4, X_INK), bar(199, 328 + back, 8, 2, X_ST3), bar(199, 329 + back, 8, 1, X_ST1);
    for (int i = 0; i < TB_BALLS; i++)
        if (tb_ball[i].live && tb_ballno) {
            int x = tb_ball[i].x >> 17, y = tb_ball[i].y >> 17;
            draw_ball(x, tb_ball[i].lane && tb_ball[i].y > TB_PX(640) ? y + back : y);
        }
    draw_flipper(0);
    draw_flipper(1);
}

static int digits(char *s, uint32_t v)
{
    char d[16];
    int n = 0, k = 0;
    do
        d[n++] = (char)('0' + v % 10);
    while (v /= 10);
    while (n) {
        s[k++] = d[--n];
        if (n && n % 3 == 0)
            s[k++] = ',';
    }
    s[k] = 0;
    return k;
}
static int say_wrapped(int cx, int y, int w, const char *s, int c)      /* two spaces begin a new line */
{
    int rows = 0;
    while (*s && rows < 3) {
        int n = 0, cut = 0;
        while (s[n] && !(s[n] == ' ' && s[n + 1] == ' ') && wide(s, n + 1, 1) <= w) {
            n++;
            if (s[n] == ' ' || !s[n])
                cut = n;
        }
        n = cut ? cut : n ? n : 1;
        words(cx - wide(s, n, 1) / 2, y + rows++ * 10, s, n, 1, 1, c, 0);
        s += n;
        while (*s == ' ')
            s++;
    }
    return rows;
}
static void draw_panel(const struct show *w)
{
    char s[24];
    int x = PW_ + 8, wd = SIDE_ - 11, cx = x + wd / 2, age = w->age, n;
    for (int y = 14; y < 76; y += 2)                    /* the display's dots, unlit */
        for (int i = x + 5; i < x + wd - 5; i += 2)
            dot(i, y, X_NAVY);
    n = digits(s, w->shown);
    int k = wide(s, n, 2) <= wd - 9 ? 2 : 1;
    words(cx - wide(s, n, k) / 2, 17, s, n, k, 2, 34, 0);
    if (!tb_ballno && age / 240 % 2) {
        middle(cx, 34, "@ 2026", X_BL3);
        middle(cx, 45, "INDIGO", X_BL3);
        middle(cx, 56, "COMPUTERS", X_BL3);
    } else if (!tb_ballno) {
        middle(cx, 38, "PRESS RETURN", age / 30 % 2 ? X_GO3 : X_GO1);
        middle(cx, 48, "TO PLAY", age / 30 % 2 ? X_GO3 : X_GO1);
    } else if (w->demo) {
        middle(cx, 38, "PRESS RETURN", X_GO3);
        middle(cx, 48, "PLAYING ITSELF", X_GO1);
    } else if (!w->say) {
        char t[] = "BALL 1 OF 3";
        t[5] = (char)('0' + tb_ballno);
        if (tb_end_at) {
            middle(cx, 40, "BONUS", X_GO3);
            digits(s, (uint32_t)(tb_bonus * 100 * tb_mult));
            middle(cx, 52, s, X_GO4);
        } else {
            middle(cx, 42, t, X_GO3);
            if (tb_extra)
                middle(cx, 54, "AND ONE MORE", X_GO2);
        }
    }
    if (w->say && tb_ballno && !w->demo)
        say_wrapped(cx, 39, wd - 10, w->say, age / 4 % 2 && w->new_words ? X_WHITE : X_GO3);
    if (tb_flash)                                       /* and the bottom row of them runs */
        for (int i = x + 6; i < x + wd - 5; i += 4)
            bar(i, 72, 2, 2, (i / 4 + age / 3) & 1 ? X_RED2 : X_GO3);
    /* the bonus's multiple, and what is on */
    for (int i = 0; i < 5; i++) {
        bool on = tb_ballno && i < tb_mult;
        char t[] = { 'X', (char)('1' + i), 0 };
        int lx = x + 5 + i * 16;
        bar(lx, 94, 15, 11, X_INK);
        slope(lx + 1, 95, 13, 9, &R_BLUE, on ? 230 : 40, on ? 130 : 0);
        middle(lx + 7, 96, t, on ? X_INK : X_BL1);
    }
    const struct { const char *say; bool on; const struct ramp *c; } what[] = {
        { "BIG WHEEL", tb_wheel_lit, &R_GREEN }, { "JACKPOT", tb_multi, &R_PINK }, { "DODGEMS X5", tb_frenzy > 0, &R_GOLD },
    };
    for (int i = 0; i < 3; i++) {
        bool on = what[i].on && tb_ballno;
        light(x + 9, 113 + i * 11, 3, what[i].c, on);
        words(x + 18, 110 + i * 11, what[i].say, 12, 1, 1, on ? X_WHITE : X_ST1, 0);
    }
    for (int i = 0; i < 5; i++) {
        int y = 165 + i * 12, c = i == w->place && age / 15 % 2 ? X_WHITE : i == 0 ? X_GO3 : i < 3 ? X_GO2 : X_GO1;
        char t[] = { (char)('1' + i), '.', 0 };
        n = digits(s, w->best[i]);
        words(x + 6, y, t, 2, 1, 1, X_BL2, 0);
        words(x + wd - 6 - (w->best[i] ? wide(s, n, 1) : 4), y, w->best[i] ? s : "-", 14, 1, 1, c, 0);
    }
}

static void paint(const struct show *w)
{
    for (int y = 0; y < LH; y++)
        for (int x = 0; x < LW; x += 8)
            *(uint64_t *)(void *)&px_scr[y][x] = *(const uint64_t *)(const void *)&px_back[y][x];
    px = px_scr;
    copper(w);
    draw_table(w);
    draw_panel(w);
}
static uint32_t px_rgb(int c, int y)    /* 0xRRGGBB */
{
    uint32_t v = c ? px_pal[c] : px_copper[y];
    return ((v >> 8 & 15) << 16 | (v >> 4 & 15) << 8 | (v & 15)) * 17;
}
