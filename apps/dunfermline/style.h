#pragma once
/*
 * The furniture of Dunfermline Manager's pages (4; docs/DUNFERMLINE.md):
 * a small picture for each page, a coloured tag for where a man plays, a tile
 * for how good he is, shirts with numbers, grass with its lines, the ground
 * seen from the gantry, and the evening paper with its photograph.
 */
/* ---- the pages' own pictures, 11 by 10: k ink, w white, g grey, y gold, r red, b blue, n green, o brown, s skin, d dark ---- */
static const char *const page_icon[15][10] = {
    { "...........", "wwwwwwwww..", "wkkkkkkkww.", "wwwwwwwwwg.", "wkkkwdddwg.", "wwwwwdddwg.", "wkkkwdddwg.", "wwwwwwwwwg.", ".gggggggg..", "..........." },   /* news */
    { "nnnnnnnnnnn", "nwwwwwwwwwn", "nwn.www.nwn", "nwnnnwnnnwn", "nwnnwwwnnwn", "nwnnwwwnnwn", "nwnnnwnnnwn", "nwn.www.nwn", "nwwwwwwwwwn", "nnnnnnnnnnn" },   /* team */
    { "...........", ".wkw...wkw.", "wwkwkwkwkww", "wwkwkwkwkww", "ggkwkwkwkgg", "..kwkwkwk..", "..kwkwkwk..", "..kwkwkwk..", "..kwkwkwk..", "..........." },   /* squad */
    { "...........", "....y......", "...yyy.....", "...yyy...w.", "..yyyyy.wkw", "..wwwww..w.", ".yyyyyyy...", ".yyyyyyy...", "ooooooooo..", "..........." },   /* training */
    { "..k.....k..", "rrkrrrrrkrr", "rrkrrrrrkrr", "wwwwwwwwwww", "wkwkwkwkwkw", "wwwwwwwwwww", "wkwkwrwkwkw", "wwwwwwwwwww", "wkwkwkwwwww", "ggggggggggg" },   /* games */
    { "...........", ".....yy....", ".....yy....", "..www.yy...", "..ww.yyy...", "..ww.yyyooo", "..ww.yyyoo.", "..ww.yyyoo.", "gggggggggg.", "..........." },   /* tables */
    { "..yyyyyyy..", "yyyywyyyyyy", "y.yywyyyy.y", "y.yywyyyy.y", ".yyywyyyyy.", "...yyyyy...", "....yyy....", ".....y.....", "....yyy....", "...ooooo..." },   /* cups */
    { "...........", "w.......r..", "w......r...", "w.r...r....", "wr.r.r.....", "w...r......", "w..........", "w..........", "wwwwwwwwww.", "..........." },   /* statistics */
    { "...........", "...n...n...", "..nn...nn..", ".nnnnnnnnn.", "..nn...nn..", "...n...n...", ".yyyyyyyyy.", ".ykkykkyky.", ".yyyyyyyyy.", "..........." },   /* market */
    { "...........", "..ss...ss..", "..ss...ss..", "...........", ".bbbb.rrrr.", ".bbbb.rrrr.", ".bbwb.rrwr.", ".bbbb.rrrr.", ".bbbb.rrrr.", "..........." },   /* staff */
    { "...........", "......yyyy.", ".....yoooy.", "......yyyy.", ".yyyy.yyyy.", "yoooy.yyyy.", ".yyyy.yyyy.", ".yyyy.yyyy.", ".yyyy.yyyy.", "..........." },   /* money */
    { "yy.......yy", "yy.......yy", ".g.ggggg.g.", ".ggwbwbwgg.", ".gbwbwbwbg.", ".wbwbwbwbw.", ".nnnnnnnnn.", "nnnnnwnnnnn", "nnnnnnnnnnn", "..........." },   /* ground */
    { "...........", ".rr.....bb.", "rrrr...bbbb", "rrrr...bbbb", ".rr.....bb.", "...yy.nn...", "..yyyynnnn.", "..yyyynnnn.", "...yy..nn..", "..........." },   /* clubs */
    { "....ooo....", "...ooooo...", "...osssk...", "....sss....", "..kkwrwkk..", ".kkkwrwkkk.", ".kkkkrkkkk.", ".kkkkrkkkk.", ".kkkkkkkkk.", "..........." },   /* manager */
    { "...........", "....rrrr...", "..rrrrrrrr.", "..rr.gg.rr.", "....rrrr...", "...rrwwrr..", "...rwkkwr..", "...rrwwrr..", "...rrrrrr..", "..........." },   /* office */
};
static void picture_at(int x, int y, const char *const *d, int n, bool dim)     /* in dots; each of its own is two across */
{
    static const char key[11] = "kwgyrbnosd";
    static const uint32_t with[10] = { 0x0a0a10, 0xf2f4f8, 0x8c98ac, 0xf4c830, 0xe04038, 0x5c8cf0, 0x3cb054, 0x8a5a30, 0xf0c49c, 0x5c6880 };
    for (int j = 0; j < n; j++)
        for (int i = 0; d[j][i]; i++)
            for (int k = 0; k < 10 && d[j][i] != '.'; k++)
                if (key[k] == d[j][i]) {
                    uint32_t v = dim ? mix(with[k], 0x101a30, 40) : with[k];
                    fade(x + 2 * i, y + 2 * j, 2, 2, v, v);
                }
}

/* ---- tags and tiles ---- */
static const uint32_t line_colour[4] = { 0xd8a820, 0x3468c8, 0x289048, 0xc03838 };      /* in goal, at the back, in the middle, up front */
static void tag(int x, int y, const char *s, uint32_t v)        /* 15 by 9, in a row of ten */
{
    fade(2 * x, 2 * y + 1, 30, 17, v, v), fade(2 * x, 2 * y + 1, 30, 2, mix(v, 0xffffff, 80), mix(v, 0xffffff, 80)), fade(2 * x, 2 * y + 16, 30, 2, mix(v, 0, 110), mix(v, 0, 110));
    int at = 2 * x + 15 - broad(s, 0) / 2;
    glyphs(at + 1, 2 * y + 15, s, mix(v, 0, 170), 0, 0), glyphs(at, 2 * y + 14, s, 0xffffff, 0, 0);
}
static void role_tag(int x, int y, int role) { tag(x, y, f_role[role], line_colour[f_line(role)]); }
static uint32_t good_tile(int v) { return v >= 80 ? 0xb88410 : v >= 65 ? 0x1c7c38 : v >= 50 ? 0x1c5c6c : v >= 35 ? 0x283c64 : 0x1c2338; }
static void tile(int x, int y, int w, const char *s, int v)     /* how good, on the colour of it: gold, green, teal, blue, dark */
{
    uint32_t c = good_tile(v);
    fade(2 * x, 2 * y + 1, 2 * w, 17, c, c), fade(2 * x, 2 * y + 1, 2 * w, 1, mix(c, 0xffffff, 60), mix(c, 0xffffff, 60));
    int at = 2 * x + w - broad(s, 0) / 2;
    glyphs(at + 1, 2 * y + 15, s, mix(c, 0, 170), 0, 0), glyphs(at, 2 * y + 14, s, v >= 35 ? 0xffffff : 0x8c98ac, 0, 0);
}

/* ---- a shirt to look at: 25 by 23, with a number or without ---- */
static void outlined(int x, int base, const char *s, uint32_t v, int f) /* in dots; x: the middle */
{
    x -= broad(s, f) / 2;
    for (int j = -2; j <= 2; j++)
        for (int i = -2; i <= 2; i++)
            if ((i || j) && ABS(i) + ABS(j) < 4)
                glyphs(x + i, base + j, s, 0x05070c, f, 0);
    glyphs(x, base, s, v, f, 0);
}
static void great_shirt(int x, int y, struct kit k, int number)
{
    static const char *const cut[23] = { "........ooooooooo........", ".....oooccnnnnnccooo.....", "...oo####ccnnncc####oo...", "..oss#####ccccc#####sso..", ".osss#######c#######ssso.", ".ossss#############sssso.", "osssso#############osssso",
                                         "osssso#############osssso", "otttto#############otttto", ".ooooo#############ooooo.", ".....o#############o.....", ".....o#############o.....", ".....o#############o.....", ".....o#############o.....", ".....o#############o.....",
                                         ".....o#############o.....", ".....o#############o.....", ".....o#############o.....", ".....o#############o.....", ".....o#############o.....", ".....o#############o.....", ".....obbbbbbbbbbbbbo.....", ".....ooooooooooooooo....." };
    uint8_t d[23 * 25];
    for (int j = 0; j < 23; j++)
        for (int i = 0; i < 25; i++) {
            int c = cut[j][i], v = CLEAR, at = i - 6;
            if (c == 'o' || c == 'n')
                v = c == 'o' ? INK : kit(k.c1, 0);
            else if (c == 's')          /* the sleeves of a striped shirt are striped */
                v = kit(k.pattern == 1 ? (i < 12 ? (i & 1 ? k.c2 : k.c1) : (i & 1 ? k.c1 : k.c2)) : cloth(k, at, j - 2, 13, true), i < 12 ? 1 : 0);
            else if (c == 't' || c == 'c')
                v = kit(k.c2, i < 12 ? 1 : 0);
            else if (c != '.')
                v = kit(cloth(k, lim(at, 0, 12), j - 2, 13, false), c == 'b' ? 0 : at < 2 ? 2 : at > 10 || (at > 7 && j - at == 7) || (at < 4 && j + at == 18) ? 0 : 1);
            d[j * 25 + i] = (uint8_t)v;
        }
    smooth(d, 25, 23, 2 * x, 2 * y);
    if (number)
        outlined(2 * x + 25, 2 * y + 36, num(number), 0xffffff, 1);
}

/* ---- grass from above, with its lines: what the team stands on ---- */
static void ring_(int x, int y, int r, int y0, int y1, uint32_t v)      /* a circle, two dots thick, as much as is between y0 and y1; in dots */
{
    for (int j = MAX(y - r, y0); j <= MIN(y + r, y1); j++)
        for (int i = x - r; i <= x + r; i++) {
            int d = (i - x) * (i - x) + (j - y) * (j - y);
            if (d <= r * r && d > (r - 2) * (r - 2))
                fade(i, j, 1, 1, v, v);
        }
}
static void line_box(int x, int y, int w, int h, uint32_t v) { fade(x, y, w, 2, v, v), fade(x, y + h - 2, w, 2, v, v), fade(x, y, 2, h, v, v), fade(x + w - 2, y, 2, h, v, v); }
static void lawn(int x, int y, int w, int h)    /* in dots */
{
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            unsigned p = speck(i / 2, j / 2 + 40);
            uint32_t v = (j * 12 / h & 1) ? 0x1c6a34 : 0x267f40;
            v = mix(v, 0x0c3018, (unsigned)(ABS(i - w / 2) * 80 / w));
            if (p % 7 == 0)
                v = mix(v, p & 256 ? 0x7cc060 : 0x0a2c14, 46);
            scr[y + j][x + i] = v;
        }
    uint32_t c = 0xa8d0a8;
    int m = 10, cx = x + w / 2, bw = w * 26 / 100, gw = w * 13 / 100;
    line_box(x + m, y + m, w - 2 * m, h - 2 * m, c), fade(x + m, y + h / 2 - 1, w - 2 * m, 2, c, c);
    ring_(cx, y + h / 2, 44, 0, PH, c), fade(cx - 2, y + h / 2 - 2, 5, 5, c, c);
    for (int e = 0; e < 2; e++) {
        int in = h * 17 / 100, six = h * 6 / 100, top = e ? y + h - m - in : y + m;
        line_box(cx - bw, top, 2 * bw, in, c), line_box(cx - gw, e ? y + h - m - six : y + m, 2 * gw, six, c);
        int spot = e ? y + h - m - in * 2 / 3 : y + m + in * 2 / 3;
        fade(cx - 1, spot - 1, 4, 4, c, c);
        ring_(cx, spot, 40, e ? 0 : top + in, e ? top : PH, c);
        for (int k = 0; k < 2; k++)     /* the corners */
            ring_(k ? x + w - m - 1 : x + m, e ? y + h - m - 1 : y + m, 9, e ? 0 : y + m, e ? y + h - m : PH, c);
    }
    line_box(x, y, w, h, 0x06180c);
}

/* ---- the ground, from high on the south side ---- */
static struct { int cx, top, f, up; } eye;      /* where the middle is, the horizon, how large, how high we are */
static void look_at(int x, int y, int z, int *a, int *b) { *a = eye.cx + x * eye.f / z, *b = eye.top + (eye.up - y) * eye.f / z; }
static void quad(const int *px, const int *py, uint32_t v)      /* four corners in order, filled; in dots */
{
    int y0 = MIN(MIN(py[0], py[1]), MIN(py[2], py[3])), y1 = MAX(MAX(py[0], py[1]), MAX(py[2], py[3]));
    for (int y = MAX(y0, cy0); y <= MIN(y1, cy1 - 1); y++) {
        int a = 1 << 20, b = -(1 << 20);
        for (int i = 0; i < 4; i++) {
            int k = (i + 1) & 3, ax = px[i], ay = py[i], bx = px[k], by = py[k];
            if ((y < ay && y < by) || (y > ay && y > by))
                continue;
            int x = ay == by ? ax : ax + (bx - ax) * (y - ay) / (by - ay), q = ay == by ? bx : x;
            a = MIN(a, MIN(x, q)), b = MAX(b, MAX(x, q));
        }
        if (a <= b)
            fade(a, y, b - a + 1, 1, v, v);
    }
}
static void flat_quad(int x0, int y0, int z0, int x1, int y1, int z1, uint32_t v)       /* from x0 at z0 to x1 at z1: along x if z0 == z1, else along z */
{
    int px[4], py[4];
    look_at(x0, y0, z0, &px[0], &py[0]), look_at(z0 == z1 ? x1 : x0, z0 == z1 ? y0 : y0, z0 == z1 ? z0 : z1, &px[1], &py[1]);
    look_at(x1, y1, z1, &px[2], &py[2]), look_at(z0 == z1 ? x0 : x1, y1, z0 == z1 ? z1 : z0, &px[3], &py[3]);
    quad(px, py, v);
}
static void terrace(int side, int rows, bool seats, bool roof, struct kit k, int full)  /* side: 0 far, -1 left, 1 right */
{
    static const uint32_t coat[6] = { 0x2c3450, 0x6a6e78, 0x64482c, 0x343c4c, 0x9498a0, 0x8c3438 };
    enum { NEAR = 560, FAR = 1130, STEP = 17, DEEP = 24 };
    int high = 26 + rows * STEP;
    for (int r = rows - 1; r >= 0; r--) {
        int y = 20 + r * STEP, out = 600 + r * DEEP, z = FAR + 50 + r * DEEP, long_ = side ? (FAR - NEAR) / 5 : 180;
        for (int i = long_ - 1; i >= 0; i--) {
            int a, b, zz = side ? NEAR + i * 5 : z, xx = side ? side * out : -540 + i * 6;
            look_at(xx, y, zz, &a, &b);
            int tall = MAX((STEP + 3) * eye.f / zz, 3), wide_ = MAX((side ? 5 * out / zz + 2 : 6) * eye.f / zz, 1) + 1;
            unsigned p = speck(i + side * 1000, r + 300);
            uint32_t v = !seats ? (r & 1 ? 0x8c887e : 0x7a766c) : pal_[kit(k.c1, 1 + (r & 1))];
            if (side)
                v = mix(v, 0x060a18, side < 0 ? 40 : 90);
            v = mix(v, 0x060a18, (unsigned)(roof ? 30 + r * 10 : 10));
            fade(a, b - tall, wide_, tall + 1, v, v);
            if ((int)(p % 100) >= full)
                continue;
            uint32_t c = (p >> 12) % 5 < 3 ? pal_[kit((p >> 15) & 1 ? k.c1 : k.c2, 1)] : coat[(p >> 16) % 6], s = (p >> 20) % 6 ? 0xe8b890 : 0x74503a;
            c = mix(c, 0x060a18, (unsigned)(roof ? 20 + r * 9 : 0)), s = mix(s, 0x060a18, (unsigned)(roof ? 20 + r * 9 : 0));
            int head = MAX(tall / 3, 1), body = MAX(wide_ - 1, 2);
            fade(a, b - tall + head, body, tall - head, c, c), fade(a, b - tall, MAX(body - 1, 1), head + 1, s, s);
        }
    }
    int back_ = 600 + rows * DEEP;
    if (side) {
        flat_quad(side * 575, 20, NEAR, side * 575, 0, FAR, 0xd8dce4);
        if (roof) {
            int px[4], py[4];
            look_at(side * 590, high + 46, NEAR - 10, &px[0], &py[0]), look_at(side * 590, high + 46, FAR, &px[1], &py[1]), look_at(side * (back_ + 10), high + 64, FAR, &px[2], &py[2]), look_at(side * (back_ + 10), high + 64, NEAR - 10, &px[3], &py[3]);
            quad(px, py, 0x46546c);
            look_at(side * 590, high + 34, FAR, &px[2], &py[2]), look_at(side * 590, high + 34, NEAR - 10, &px[3], &py[3]);
            quad(px, py, 0xc4ccd8);
            for (int z = NEAR + 20; z < FAR; z += 90) {
                int a, b, c, d;
                look_at(side * 592, high + 34, z, &a, &b), look_at(side * 592, 20, z, &c, &d), fade(a, b, 2, d - b, 0x9aa4b4, 0x5c6880);
            }
        }
    } else {
        int a, b, c, d;
        look_at(-560, 22, FAR + 30, &a, &b), look_at(560, 0, FAR + 30, &c, &d), fade(a, b, c - a, d - b + 1, 0xe4e6ec, 0xb8bcc8);
        for (int i = 0; i < 14; i++)
            fade(a + (c - a) * i / 14, b + 1, (c - a) / 14 - 1, MAX(d - b - 1, 1), (uint32_t[]){ 0x2c4ca0, 0xe8c030, 0xa82830, 0xe4e6ec }[i & 3], (uint32_t[]){ 0x2c4ca0, 0xe8c030, 0xa82830, 0xe4e6ec }[i & 3]);
        if (roof) {
            look_at(-575, high + 46, FAR + 50, &a, &b), look_at(575, high + 32, FAR + 50, &c, &d);
            fade(a, b - 7, c - a, 7, 0x5c6880, 0x46546c), fade(a, b, c - a, d - b, 0xe4e8f0, 0xb4bece);
            for (int i = 0; i <= 6; i++) {
                int e, g, m, n;
                look_at(-560 + i * 1120 / 6, high + 32, FAR + 50, &e, &g), look_at(-560 + i * 1120 / 6, 20, FAR + 50, &m, &n), fade(e, g, 2, n - g, 0x9aa4b4, 0x5c6880);
            }
        }
    }
}
static void ground_at(int x0, int y0, int w, int h, const struct stand *st, int holds, struct kit k, int full)
{
    clip(x0, y0, w, h);
    int x = 2 * x0, y = 2 * y0;
    w *= 2, h *= 2;
    eye.cx = x + w / 2, eye.f = w * 45 / 100, eye.up = 330, eye.top = y + h - eye.up * eye.f / 575 - h / 14;
    int hills = eye.top + 12;
    fade(x, y, w, MAX(hills - y - 40, 1), 0x101c48, 0x3c64a4), fade(x, MAX(hills - 40, y), w, 60, 0x3c64a4, 0xe0a878);
    for (int c = 0; c < 9; c++) {
        int cy = y + 8 + (int)(speck(c, 131) % (unsigned)MAX(hills - y - 20, 1)), cx = x + (int)(speck(c, 132) % (unsigned)w) - 80, cw = 120 + (int)(speck(c, 133) % 200);
        for (int j = 0; j < 8; j += 2) {
            int in = (j < 4 ? 4 - j : j - 4) * cw / 12 + (int)(speck(c, j + 140) % 20);
            uint32_t v = j < 4 ? 0x5878b0 : 0xd8a488;
            fade(cx + in, cy + j, MAX(cw - 2 * in, 2), 2, v, v);
        }
    }
    for (int i = 0; i < w; i += 2) {    /* hills, then roofs and the old abbey */
        int a = i * 3 / 4, hill = 26 + (f_sin[(a / 22) & 31] + f_sin[(a / 9 + 7) & 31] / 3) / 5;
        fade(x + i, hills - hill, 2, hill + 40, 0x4a5c84, 0x3a4a6c);
    }
    for (int i = 0; i < w; i += 2) {
        unsigned p = speck(i / 26, 51), q = speck(i / 26, 52);
        int in = i % 26, hh = 8 + (int)(p % 9) + (q % 3 ? (in < 13 ? in : 26 - in) / 2 : 0) + (in > 4 && in < 8 && q % 3 == 1 ? 7 : 0), ab = i - w * 13 / 100;
        if (ab > 0 && ab < 92)
            hh = ab < 22 ? 44 : ab < 72 ? 20 + MIN(ab - 22, 72 - ab) / 2 : 28;
        if (ab > 6 && ab < 16)
            hh += 16 - 4 * ABS(ab - 11);
        fade(x + i, hills - hh + 6, 2, hh + 30, 0x232c48, 0x232c48);
        if (hh < 26 && in == 10 && q % 5 < 3)
            fade(x + i, hills - hh + 14, 4, 4, 0xffd870, 0xffd870);
    }
    fade(x, hills + 12, w, h, 0x2e4030, 0x26342a);      /* trees and waste ground */
    for (int i = 0; i < 90; i++) {
        unsigned p = speck(i, 171);
        disc(x + (int)(p % (unsigned)w), hills + 12 + (int)((p >> 12) % 16), 5 + (int)((p >> 20) % 5), p & 1 ? 0x22402a : 0x2c5232);
    }
    int rows[4];
    for (int i = 0; i < 4; i++)
        rows[i] = lim(3 + (st ? st[i].holds : holds / 4) / 9, 3, 12);
    for (int s = -1; s < 2; s += 2) {   /* the lamps at the far corners */
        int a, b, c, d;
        look_at(s * 690, 0, 1330, &a, &b), look_at(s * 690, 470, 1330, &c, &d);
        tower(a, MAX(d, y + 20), b, 40);
    }
    terrace(0, rows[0], !st || st[0].seats, !st || st[0].roof, k, full);
    flat_quad(-575, 0, 1160, 575, 0, 520, 0x5c5048);
    for (int z = 1130; z > 540; z -= 3) {       /* the grass */
        int a, b, c, d;
        look_at(0, 0, z, &a, &b), look_at(0, 0, z - 3, &c, &d);
        for (int n = 0; n < 12; n++) {
            int l = eye.cx + (n - 6) * 92 * eye.f / z, r = eye.cx + (n - 5) * 92 * eye.f / z;
            uint32_t v = mix(n & 1 ? 0x2a7a3a : 0x3a9448, 0x0c3418, (unsigned)((z - 540) / 7));
            fade(l, b, r - l, MAX(d - b, 1), v, v);
        }
    }
    uint32_t white = 0xe8f0e8;
    {
        static const int16_t mark[][4] = { { -505, 565, 505, 565 }, { -505, 1115, 505, 1115 }, { -505, 565, -505, 1115 }, { 505, 565, 505, 1115 }, { 0, 565, 0, 1115 }, { -505, 700, -350, 700 }, { -505, 980, -350, 980 }, { -350, 700, -350, 980 },
                                           { 505, 700, 350, 700 }, { 505, 980, 350, 980 }, { 350, 700, 350, 980 }, { -505, 770, -450, 770 }, { -505, 910, -450, 910 }, { -450, 770, -450, 910 }, { 505, 770, 450, 770 }, { 505, 910, 450, 910 }, { 450, 770, 450, 910 } };
        for (unsigned i = 0; i < sizeof mark / sizeof *mark; i++) {
            int a, b, c, d;
            look_at(mark[i][0], 0, mark[i][1], &a, &b), look_at(mark[i][2], 0, mark[i][3], &c, &d);
            int n = MAX(ABS(c - a), ABS(d - b)) + 1;
            for (int t = 0; t <= n; t++)
                fade(a + (c - a) * t / n, b + (d - b) * t / n, 2, 1, white, white);
        }
        for (int t = 0; t < 32 * 8; t++) {
            int s = t / 8, f = t % 8, u = f_sin[s] * (8 - f) + f_sin[(s + 1) & 31] * f, v = f_sin[(s + 8) & 31] * (8 - f) + f_sin[(s + 9) & 31] * f, a, b;
            look_at(u * 92 / 512, 0, 840 + v * 78 / 512, &a, &b), fade(a, b, 2, 1, white, white);
        }
        for (int s = -1; s < 2; s += 2) {
            int a, b, c, d, e, g;
            look_at(s * 505, 0, 870, &a, &b), look_at(s * 505, 0, 810, &c, &d), look_at(s * 505, 30, 870, &e, &g);
            fade(a, g, 2, b - g, 0xffffff, 0xffffff), look_at(s * 505, 30, 810, &e, &g), fade(c, g, 2, d - g, 0xffffff, 0xffffff);
            int top = g, t;
            look_at(s * 505, 30, 870, &e, &t);
            for (int q = 0; q <= ABS(c - a) + ABS(top - t); q++)
                fade(a + (c - a) * q / MAX(ABS(c - a) + ABS(top - t), 1), t + (top - t) * q / MAX(ABS(c - a) + ABS(top - t), 1), 2, 2, 0xffffff, 0xffffff);
        }
    }
    terrace(-1, rows[3], !st || st[3].seats, !st || st[3].roof, k, full), terrace(1, rows[2], !st || st[2].seats, !st || st[2].roof, k, full);
    /* the south side, where we are: heads, and the edge of its roof if it has one */
    int by = y + h - h / 14, u = 4 + (rows[1] > 7);
    for (int r = 0; r < 2; r++)
        for (int i = -1; i < w / (4 * u) + 1; i++) {
            unsigned p = speck(i, r + 210);
            if ((int)(p % 100) >= full + 10)
                continue;
            uint32_t c = mix((p >> 9) & 1 ? pal_[kit((p >> 12) & 1 ? k.c1 : k.c2, 1)] : 0x2c3450, 0x060a18, 110), s = mix((p >> 17) % 3 ? 0x3a2818 : 0x141018, 0x060a18, 60);
            int a = x + (i * 4 + (r & 1) * 2) * u, b = by + r * 3 * u + (int)(p >> 22 & 3);
            fade(a, b + 2 * u, 3 * u, 4 * u, c, c), fade(a + u / 2, b, 2 * u, 2 * u + 1, s, s);
        }
    unclip();
}

/* ---- the paper ---- */
static void trophy(int x, int y, int u)         /* the cup, in dots of u; x: its middle */
{
    static const char *const d[16] = { "...yyyyyyyyy...", "..wyyyyyyyyyo..", "yyywyyyyyyyoyyy", "y..wyyyyyyyo..y", "y..wyyyyyyyo..y", "y..wyyyyyyyo..y", ".y.wyyyyyyyo.y.", "..ywyyyyyyyoy..", "...ywyyyyyo....", "....wyyyyo.....", ".....wyyo......", "......yo.......",
                                       "......yo.......", ".....wyyo......", "...kkkkkkkkk...", "...kkkkkkkkk..." };
    for (int j = 0; j < 16; j++)
        for (int i = 0; i < 15; i++) {
            uint32_t v = d[j][i] == 'y' ? 0xf4c830 : d[j][i] == 'w' ? 0xfff8d0 : d[j][i] == 'o' ? 0x9a6c10 : 0x201810;
            if (d[j][i] != '.')
                fade(x + (i * 2 - 15) * u / 2, y + j * u, u, u, v, v);
        }
}
static bool about_a_match(int kind) { return kind == N_WON || kind == N_DREW || kind == N_LOST || kind == N_CUP_OUT || kind == N_BETTER || kind == N_FRIENDLY || kind == N_DRAW || kind == N_RECORD; }
static bool about_a_cup(int kind) { return kind == N_CUP_WON || kind == N_CUP_WINNER || kind == N_CHAMPIONS || kind == N_MEDAL || kind == N_UP; }
static bool about_a_man(int kind)
{
    static const uint8_t of[] = { N_HURT, N_BANNED, N_BID, N_BOUGHT, N_SOLD, N_WORLD_BUY, N_CONTRACT, N_LEFT, N_RETIRED, N_YOUTH, N_SCOUTED, N_POTY, N_LOAN_BACK, N_UNHAPPY, N_FIT, N_LOANED, N_REFUSED, N_INTEREST, N_PRESS, N_PROMISE, N_LENT, N_FIRST_CAP, N_CALLED };
    for (unsigned i = 0; i < sizeof of; i++)
        if (of[i] == kind)
            return true;
    return false;
}
static void photograph(int x, int y, int w, int h, const struct news *n)        /* a scene, then as newsprint; in units */
{
    struct kit us = W.me != FREE ? kit_of(W.me) : (struct kit){ 0, 4, 5, 5, 0 }, them = n->club < CLUBS && n->club != W.me ? change_of(n->club, us) : (struct kit){ 0, 0, 5, 5, 0 };
    int X = 2 * x, Y = 2 * y, WD = 2 * w, HT = 2 * h;
    bool man = n->man < MEN && W.man[n->man].last && about_a_man(n->kind);
    if (!man && !about_a_match(n->kind) && !about_a_cup(n->kind)) {
        ground_at(x, y, w, h, W.me != FREE ? W.stands : 0, W.me != FREE ? W.club[W.me].holds : 100, us, 80);
    } else {
        clip(x, y, w, h);
        fade(X, Y, WD, HT * 3 / 5, 0x404a60, 0x2c3448);
        for (int r = 0; r < 5; r++)
            for (int i = 0; i < WD / 14 + 2; i++) {     /* a crowd, out of focus */
                unsigned p = speck(i, r + 400);
                disc(X + i * 14 + (r & 1) * 7, Y + 12 + r * 17, 6, p & 3 ? 0xb8a088 : 0x54483c), fade(X + i * 14 + (r & 1) * 7 - 7, Y + 18 + r * 17, 13, 12, p & 16 ? 0x8890a0 : 0x1c2230, p & 16 ? 0x8890a0 : 0x1c2230);
            }
        fade(X, Y + HT * 3 / 5, WD, HT, 0x7a9a70, 0x4c6a48);
        struct spot s = { .on = 1 };
        if (about_a_cup(n->kind)) {
            trophy(X + WD / 2, Y + 14, HT / 20);
        } else if (man) {
            s.dir = D_NEAR, s.pose = n->kind == N_HURT ? P_DOWN : n->kind == N_FIRST_CAP || n->kind == N_POTY || n->kind == N_BOUGHT ? P_UP : P_RUN;
            man_at((X + WD / 2) * 16, (Y + HT - 6) * 16, s.pose == P_DOWN ? 7 : HT / 19, &s, W.man[n->man].club < CLUBS ? kit_of(W.man[n->man].club) : us, SKIN1, (uint8_t[]){ BROWN2, INK, BROWN, GOLD2 }[W.man[n->man].first & 3], 0);
            if (s.pose != P_DOWN)       /* so near, he has eyes */
                for (int e = 5, u = HT / 19; e < 8; e += 2)
                    fade(X + WD / 2 - 6 * u - u / 2 + e * u + u / 4, Y + HT - 6 - 14 * u + u / 4, u / 2, u / 2, 0x101010, 0x101010);
        } else {
            s.dir = D_RIGHT, s.pose = P_KICK, s.step = 1, man_at((X + WD * 3 / 10) * 16, (Y + HT - 14) * 16, HT / 22, &s, us, SKIN1, BROWN2, 0);
            s.dir = D_LEFT, s.pose = P_RUN, s.step = 10, man_at((X + WD * 3 / 4) * 16, (Y + HT - 20) * 16, HT / 23, &s, them, SKIN1, GOLD2, 0);
            disc(X + WD / 2 + 4, Y + HT - 22, 9, 0x101010), disc(X + WD / 2 + 4, Y + HT - 22, 8, 0xf4f4f4), disc(X + WD / 2 + 4, Y + HT - 22, 3, 0x202020);
        }
        unclip();
    }
    for (int j = Y; j < Y + HT; j++)    /* five inks, in dots of two */
        for (int i = X; i < X + WD; i++) {
            static const uint8_t bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
            static const uint32_t ink[6] = { 0x1a1612, 0x4a4238, 0x7c7262, 0xaca08a, 0xd4c8ac, 0xf0e6cc };
            uint32_t v = scr[Y + ((j - Y) & ~1)][X + ((i - X) & ~1)];
            int l = (int)((v >> 16 & 255) * 5 + (v >> 8 & 255) * 9 + (v & 255) * 2) / 16;
            scr[j][i] = ink[lim((l * 5 + bayer[(j - Y) >> 1 & 3][(i - X) >> 1 & 3] * 16) / 256, 0, 5)];
        }
    line_box(X - 2, Y - 2, WD + 4, HT + 4, 0x1a1612);
}
static void sheet_of_paper(int x, int y, int w, int h)          /* in units */
{
    fade(2 * x + 4, 2 * y + 4, 2 * w - 4, 2 * h - 4, 0x04060c, 0x04060c);
    for (int j = 2 * y; j < 2 * (y + h) - 4; j++)
        for (int i = 2 * x; i < 2 * (x + w) - 4; i++) {
            unsigned p = speck(i / 2, j / 2 + 77);
            scr[j][i] = p % 13 == 0 ? 0xe4d8ba : p % 17 == 0 ? 0xf8f0dc : 0xefe5ca;
        }
}
