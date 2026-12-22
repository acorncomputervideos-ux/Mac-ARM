#pragma once
/*
 * Ninefold's playing cards (0.80; original artwork, drawn by code): 52
 * faces and five backs, painted once into a sheet and copied from there.
 */
#include "apps/common/canvas.h"

enum { CW = 84, CH = 118, NBACKS = 5, KEY = 0xff00ff };
static struct canvas sheet;             /* 13 across; four rows of faces, one of backs */
static const char *const back_names[NBACKS] = { "Nines", "Cats", "Tide", "Night Sky", "Tartan" };

/* A suit's shape, k sixteenths of a pixel to a tenth of its height, its
 * middle at (x, y) sixteenths; turned upside down if flip. */
static void suit_path(int suit, int x, int y, int k, bool flip)
{
    int s = flip ? -k : k;
    cv_begin();
    switch (suit) {
    case 0:                                             /* spade */
        cv_pt(x, y - 5 * s);
        cv_curve(x + 1 * k, y - 3 * s, x + 5 * k, y - 1 * s, x + 5 * k, y + 1 * s + s / 2);
        cv_curve(x + 5 * k, y + 4 * s, x + 1 * k, y + 4 * s, x, y + 2 * s);
        cv_curve(x - 1 * k, y + 4 * s, x - 5 * k, y + 4 * s, x - 5 * k, y + 1 * s + s / 2);
        cv_curve(x - 5 * k, y - 1 * s, x - 1 * k, y - 3 * s, x, y - 5 * s);
        cv_close();
        cv_pt(x, y + s);
        cv_curve(x, y + 4 * s, x + 1 * k, y + 5 * s, x + 2 * k, y + 5 * s);
        cv_pt(x - 2 * k, y + 5 * s);
        cv_curve(x - 1 * k, y + 5 * s, x, y + 4 * s, x, y + s);
        cv_close();
        break;
    case 1:                                             /* heart */
        cv_pt(x, y + 5 * s);
        cv_curve(x - 1 * k, y + 3 * s, x - 5 * k, y + 1 * s, x - 5 * k, y - 2 * s);
        cv_curve(x - 5 * k, y - 5 * s, x - 1 * k, y - 5 * s, x, y - 2 * s);
        cv_curve(x + 1 * k, y - 5 * s, x + 5 * k, y - 5 * s, x + 5 * k, y - 2 * s);
        cv_curve(x + 5 * k, y + 1 * s, x + 1 * k, y + 3 * s, x, y + 5 * s);
        cv_close();
        break;
    case 2:                                             /* diamond */
        cv_pt(x, y - 5 * s);
        cv_curve(x + k, y - 3 * s, x + 3 * k, y - s, x + 4 * k, y);
        cv_curve(x + 3 * k, y + s, x + k, y + 3 * s, x, y + 5 * s);
        cv_curve(x - k, y + 3 * s, x - 3 * k, y + s, x - 4 * k, y);
        cv_curve(x - 3 * k, y - s, x - k, y - 3 * s, x, y - 5 * s);
        cv_close();
        break;
    default:                                            /* club */
        cv_ellipse(x, y - 5 * s / 2, 5 * k / 2, 5 * k / 2);
        cv_ellipse(x - 5 * k / 2, y + s, 5 * k / 2, 5 * k / 2);
        cv_ellipse(x + 5 * k / 2, y + s, 5 * k / 2, 5 * k / 2);
        cv_pt(x, y - s);
        cv_curve(x, y + 4 * s, x + 1 * k, y + 5 * s, x + 2 * k, y + 5 * s);
        cv_pt(x - 2 * k, y + 5 * s);
        cv_curve(x - 1 * k, y + 5 * s, x, y + 4 * s, x, y - s);
        cv_close();
    }
}

static void suit_at(int suit, int x, int y, int k, bool flip)      /* pixels; k as above */
{
    bool red = suit == 1 || suit == 2;
    suit_path(suit, x * 16, y * 16, k, flip);
    if (red)
        cv_fill(flip ? 0xb01020 : 0xe0303a, flip ? 0xe0303a : 0xb01020);
    else
        cv_fill(flip ? 0x101018 : 0x3a3a4a, flip ? 0x3a3a4a : 0x101018);
}

/* The upper half of a court card: a head and shoulders in a frame. */
static void court(int ox, int oy, int rank, int suit)
{
    bool red = suit == 1 || suit == 2;
    uint32_t coat = suit == 0 ? 0x2f5fb8 : suit == 1 ? 0xc8323c : suit == 2 ? 0xd9862a : 0x2f8f5a;
    uint32_t dark = cv_mix(coat, 0, 90), light = cv_mix(coat, 0xffffff, 90), gold = 0xf0b92e, line = 0x3a2a30;
    uint32_t hair = rank == 11 ? (red ? 0xc9782c : 0x5a3a22) : rank == 12 ? (red ? 0xe0b04a : 0x33262a) : (red ? 0xb9b4b0 : 0x8a5a32);
    int cx = ox + CW / 2, base = oy + CH / 2;           /* the card's middle line */
#define P(x, y) (cx + (x)) * 16, (base + (y)) * 16
#define ELL(x, y, a, b) cv_begin(); cv_ellipse(P(x, y), (a) * 4, (b) * 4)
    /* the coat, with a stripe and a collar */
    cv_begin();
    cv_pt(P(-24, 0));
    cv_curve(P(-24, -12), P(-14, -13), P(-6, -15));
    cv_pt(P(6, -15));
    cv_curve(P(14, -13), P(24, -12), P(24, 0));
    cv_close();
    cv_fill(light, dark);
    cv_begin();
    cv_pt(P(-5, -14)); cv_pt(P(5, -14)); cv_pt(P(4, 0)); cv_pt(P(-4, 0));
    cv_close();
    cv_fill(gold, 0xc98a12);
    for (int i = 0; i < 2; i++) {
        ELL(0, -10 + i * 7, 5, 5);
        cv_fill(dark, dark);
    }
    cv_begin();                                         /* epaulettes */
    cv_line(P(-20, -6), P(-10, -10), 40);
    cv_line(P(20, -6), P(10, -10), 40);
    cv_fill(gold, gold);
    /* hair behind */
    if (rank == 12) {
        cv_begin();
        cv_pt(P(-13, -14));
        cv_curve(P(-17, -30), P(-10, -40), P(0, -40));
        cv_curve(P(10, -40), P(17, -30), P(13, -14));
        cv_close();
        cv_fill(cv_mix(hair, 0xffffff, 40), hair);
    } else {
        ELL(0, -28, 46, 46);
        cv_fill(hair, cv_mix(hair, 0, 60));
    }
    cv_begin();                                         /* neck, face */
    cv_round((cx - 4) * 16, (base - 20) * 16, 8 * 16, 8 * 16, 32);
    cv_fill(0xe0b08c, 0xe0b08c);
    ELL(0, -26, 36, 42);
    cv_fill(0xfadcc0, 0xeab896);
    cv_begin();                                         /* fringe */
    cv_pt(P(-9, -28));
    cv_curve(P(-9, -37), P(9, -37), P(9, -28));
    cv_curve(P(5, -33), P(-3, -34), P(-9, -28));
    cv_close();
    cv_fill(hair, hair);
    for (int s = -1; s <= 1; s += 2) {                  /* eyes, brows, cheeks */
        ELL(s * 4, -26, 5, 6);
        cv_fill(line, line);
        cv_begin();
        cv_line((cx + s * 2) * 16, (base - 29) * 16, (cx + s * 6) * 16, (base - 29) * 16 - 8, 14);
        cv_fill(hair == 0xb9b4b0 ? 0x8a8480 : cv_mix(hair, 0, 80), hair);
        ELL(s * 6, -22, 7, 5);
        cv_fill_at(0xf08878, 0xf08878, 110, 0, 0);
    }
    cv_begin();
    cv_line(P(0, -25), (cx) * 16 + 14, (base - 22) * 16, 12);
    cv_fill(0xc88a68, 0xc88a68);
    cv_begin();
    cv_line((cx - 3) * 16, (base - 19) * 16, (cx + 3) * 16, (base - 19) * 16, rank == 12 ? 24 : 16);
    cv_fill(0xb8383c, 0xb8383c);
    if (rank == 13) {                                   /* the king's beard and moustache */
        cv_begin();
        cv_pt(P(-9, -23));
        cv_curve(P(-9, -10), P(-3, -10), P(0, -9));
        cv_curve(P(3, -10), P(9, -10), P(9, -23));
        cv_curve(P(6, -17), P(3, -20), P(0, -21));
        cv_curve(P(-3, -20), P(-6, -17), P(-9, -23));
        cv_close();
        cv_fill(hair, cv_mix(hair, 0, 50));
        cv_begin();
        cv_line((cx - 2) * 16, (base - 17) * 16, (cx + 2) * 16, (base - 17) * 16, 14);
        cv_fill(0xb8383c, 0xb8383c);
    }
    if (rank == 13 || rank == 12) {                     /* crowns */
        int h = rank == 13 ? 11 : 8, w = rank == 13 ? 11 : 10;
        cv_begin();
        cv_pt(P(-w, -34));
        cv_pt(P(-w - 1, -34 - h));
        cv_pt(P(-w / 2, -38));
        cv_pt(P(0, -35 - h - 1));
        cv_pt(P(w / 2, -38));
        cv_pt(P(w + 1, -34 - h));
        cv_pt(P(w, -34));
        cv_close();
        cv_fill(0xffe07a, 0xd99a18);
        for (int i = -1; i <= 1; i++) {
            ELL(i * (w + (i ? 1 : 0)), -35 - h, 7, 7);
            cv_fill(coat, coat);
        }
        cv_begin();
        cv_line(P(-w, -34), P(w, -34), 34);
        cv_fill(coat, dark);
    } else {                                            /* the jack's cap and feather */
        cv_begin();
        cv_pt(P(-12, -33));
        cv_curve(P(-13, -45), P(10, -45), P(12, -33));
        cv_close();
        cv_fill(light, coat);
        cv_begin();
        cv_line(P(-13, -33), P(13, -33), 44);
        cv_fill(gold, 0xc98a12);
        cv_begin();
        cv_pt(P(6, -35));
        cv_curve(P(12, -46), P(20, -46), P(23, -38));
        cv_curve(P(18, -41), P(14, -38), P(6, -35));
        cv_close();
        cv_fill(0xffffff, 0xc8d4e8);
    }
#undef P
#undef ELL
}

/* What is above the card's middle line, turned round below it. */
static void turn_half(int ox, int oy)
{
    for (int y = 0; y < CH / 2; y++)
        for (int x = 0; x < CW; x++)
            cv_px[(oy + CH - 1 - y) * cv->w + ox + CW - 1 - x] = cv_px[(oy + y) * cv->w + ox + x];
}

static void blank(int ox, int oy, uint32_t c0, uint32_t c1)
{
    cv_rect(ox, oy, CW, CH, KEY);
    for (int y = 0; y < CH; y++)                        /* hard corners, so the key colour leaves no fringe */
        for (int x = 0; x < CW; x++) {
            int dx = MAX(MAX(7 - x, x - (CW - 8)), 0), dy = MAX(MAX(7 - y, y - (CH - 8)), 0);
            int d = dx * dx + dy * dy;
            if (d <= 52)
                cv_set(ox + x, oy + y, d > 36 || !x || !y || x == CW - 1 || y == CH - 1 ? 0x7c7c86 : cv_mix(c0, c1, y * 256 / CH));
        }
}

static const char *const rank_name[13] = { "A", "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K" };

static void face(int suit, int rank)                    /* rank 1 to 13 */
{
    int ox = (rank - 1) * CW, oy = suit * CH;
    bool red = suit == 1 || suit == 2;
    blank(ox, oy, 0xffffff, 0xf4f1ea);
    /* where the pips of 2 to 10 go: column (0-2), height (of 12), in the upper half or on the middle */
    static const uint8_t pips[11][5][2] = {
        { { 0 } }, { { 0 } }, { { 1, 0 } }, { { 1, 0 }, { 1, 6 } }, { { 0, 0 }, { 2, 0 } }, { { 0, 0 }, { 2, 0 }, { 1, 6 } },
        { { 0, 0 }, { 2, 0 }, { 0, 6 }, { 2, 6 } }, { { 0, 0 }, { 2, 0 }, { 0, 6 }, { 2, 6 }, { 1, 3 } },
        { { 0, 0 }, { 2, 0 }, { 0, 6 }, { 2, 6 }, { 1, 3 } }, { { 0, 0 }, { 2, 0 }, { 0, 4 }, { 2, 4 }, { 1, 6 } },
        { { 0, 0 }, { 2, 0 }, { 0, 4 }, { 2, 4 }, { 1, 2 } },
    };
    static const uint8_t npips[11] = { 0, 0, 1, 2, 2, 3, 4, 5, 5, 5, 5 };
    if (rank == 1) {
        suit_at(suit, ox + CW / 2, oy + CH / 2, suit ? 72 : 88, false);
    } else if (rank <= 10) {
        for (int i = 0; i < npips[rank]; i++) {
            int x = ox + 27 + pips[rank][i][0] * 15, h = pips[rank][i][1], y = oy + 23 + h * 72 / 12;
            suit_at(suit, x, y, 25, false);
            if (h != 6 && !(rank == 7 && h == 3))
                suit_at(suit, x, oy + CH - (y - oy), 25, true);
        }
    } else {
        cv_begin();                                     /* a frame */
        cv_round((ox + 15) * 16, (oy + 9) * 16, (CW - 30) * 16, (CH - 18) * 16, 80);
        cv_fill(0xfdf6e0, 0xfdf6e0);
        court(ox, oy, rank, suit);
        turn_half(ox, oy);
        cv_begin();
        cv_round((ox + 14) * 16, (oy + 8) * 16, (CW - 28) * 16, (CH - 16) * 16, 96);
        cv_round((ox + 15) * 16, (oy + 9) * 16, (CW - 30) * 16, (CH - 18) * 16, 80);
        cv_hole();
        cv_begin();
        cv_line((ox + 15) * 16, (oy + CH / 2) * 16, (ox + CW - 15) * 16, (oy + CH / 2) * 16, 18);
        cv_fill(0xd9a63a, 0xd9a63a);
        suit_at(suit, ox + 22, oy + 18, 13, false);
        suit_at(suit, ox + CW - 22, oy + CH - 18, 13, true);
    }
    /* the corner, then turned round for the other */
    uint32_t ink = red ? 0xc01c28 : 0x18181f;
    static uint32_t corner[34][15];
    cv_font(kFontSans, 14, bold);
    cv_centre(ox + 9 + (rank == 10), oy + 16, rank_name[rank - 1], ink);
    suit_at(suit, ox + 9, oy + 25, 15, false);
    for (int y = 0; y < 34; y++)
        for (int x = 0; x < 15; x++)
            corner[y][x] = cv_get(ox + 1 + x, oy + 1 + y);
    for (int y = 0; y < 34; y++)
        for (int x = 0; x < 15; x++) {
            int tx = ox + CW - 2 - x, ty = oy + CH - 2 - y;
            if (x + y > 5 && corner[y][x] != 0xffffff && cv_get(ox + 1 + x, oy + 1 + y) != KEY && x > 1)
                if (((corner[y][x] >> 8 & 255) < 225))
                    cv_set(tx, ty, corner[y][x]);
        }
}

static void cat(int x, int y, int k, bool left)     /* a small one, sitting, its middle at (x, y), k px high */
{
    int d = left ? -1 : 1, u = k;                   /* u: 1/16 of its height, in 1/16 px */
    x *= 16, y *= 16;
    cv_begin();
    cv_line(x - d * u * 3, y + u * 7, x - d * u * 8, y + u * 6, u * 2);     /* the tail */
    cv_line(x - d * u * 8, y + u * 6, x - d * u * 9, y + u, u * 2);
    cv_ellipse(x - d * u, y + u * 4, u * 5, u * 4);
    cv_ellipse(x + d * u, y + u, u * 3, u * 6);
    cv_line(x + d * u * 3, y, x + d * u * 3, y + u * 7, u * 2);
    cv_ellipse(x + d * u * 2, y - u * 4, u * 4, u * 3);
    cv_fill(0x34343f, 0x14141a);
    for (int e = -1; e <= 1; e += 2) {
        cv_begin();
        cv_pt(x + d * u * 2 + e * u * 4, y - u * 5);
        cv_pt(x + d * u * 2 + e * u * 3, y - u * 9);
        cv_pt(x + d * u * 2 + e * u / 2, y - u * 6);
        cv_close();
        cv_fill(0x34343f, 0x24242c);
    }
    cv_begin();
    cv_ellipse(x + d * u * 5 / 2, y + u / 2, u * 3 / 2, u * 3 / 2);
    cv_fill(0xffffff, 0xffffff);
    cv_begin();
    cv_ellipse(x + d * u, y - u * 4, u * 3 / 4, u);
    cv_ellipse(x + d * u * 4, y - u * 4, u * 3 / 4, u);
    cv_fill(0xe8e050, 0xe8e050);
}

static void back(int which)
{
    int ox = which * CW, oy = 4 * CH, cx = ox + CW / 2, cy = oy + CH / 2;
    static const uint32_t top[NBACKS] = { 0x7c4fd0, 0x9ccf8a, 0x6fc3e8, 0x1c2458, 0xb03038 };
    static const uint32_t bot[NBACKS] = { 0x4a2a94, 0x5fa05a, 0x2a6fb0, 0x4a3a80, 0x8a1c2c };
    blank(ox, oy, 0xffffff, 0xf4f1ea);
    int x0 = ox + 5, y0 = oy + 5, w = CW - 10, h = CH - 10;
    cv_box(x0, y0, w, h, 5, top[which], bot[which]);
    for (int y = y0; y < y0 + h; y++)                   /* what covers the whole panel, a pixel at a time */
        for (int x = x0; x < x0 + w; x++) {
            int dx = MAX(MAX(x0 + 5 - x, x - (x0 + w - 6)), 0), dy = MAX(MAX(y0 + 5 - y, y - (y0 + h - 6)), 0);
            if (dx * dx + dy * dy > 20)
                continue;
            uint32_t c = cv_get(x, y);
            int px = x - x0, py = y - y0;
            if (which == 0 && ((px + py) % 12 == 0 || (px - py + 240) % 12 == 0))
                c = cv_mix(c, 0xffffff, 46);
            if (which == 2) {
                int wave = (py * 16 + cv_sin(px * 7 + py / 14 * 40) * 3 / 256) / 16 % 14;
                c = wave < 2 ? 0xffffff : wave < 5 ? cv_mix(c, 0xffffff, 90) : c;
            }
            if (which == 4) {
                int a = px % 37, b = py % 37;
                if (a > 6 && a < 17) c = cv_mix(c, 0x123a2a, 130);
                if (b > 6 && b < 17) c = cv_mix(c, 0x123a2a, 130);
                if (a == 26 || a == 27) c = cv_mix(c, 0xf5d050, 170);
                if (b == 26 || b == 27) c = cv_mix(c, 0xf5d050, 170);
                if ((px + py) % 3 == 0) c = cv_mix(c, 0, 26);
            }
            cv_set(x, y, c);
        }
    if (which == 0) {
        cv_disc(cx, cy, 24, 0xfff4dc, 0xf0dcb8);
        cv_begin();                                     /* a big 9: a ring and a tail */
        cv_ellipse(cx * 16, (cy - 5) * 16, 11 * 16, 11 * 16);
        cv_line((cx + 7) * 16, (cy - 1) * 16, (cx - 2) * 16, (cy + 14) * 16, 90);
        cv_fill(0x7c4fd0, 0x4a2a94);
        cv_disc(cx, cy - 5, 5, 0xfff4dc, 0xf4e4c4);
    } else if (which == 1) {
        for (int i = 0; i < 5; i++)
            for (int j = 0; j < 2; j++)
                cat(ox + 25 + j * 34, oy + 20 + i * 20, 19, (i + j) % 2);
    } else if (which == 3) {
        cv_disc(ox + 56, oy + 30, 12, 0xfff6d8, 0xf0d890);
        cv_disc(ox + 51, oy + 27, 10, 0x232a60, 0x2a2e66);
        uint32_t keep = cv_seed;
        cv_seed = 77;
        for (int i = 0; i < 34; i++) {
            int x = x0 + 5 + cv_rand(w - 10), y = y0 + 4 + cv_rand(74);
            cv_set(x, y, 0xffffff);
            if (i % 5 == 0)
                for (int k = -1; k <= 1; k += 2) {
                    cv_set(x + k, y, 0xa8b0e0);
                    cv_set(x, y + k, 0xa8b0e0);
                }
        }
        cv_seed = keep;
        cv_begin();                                     /* hills with a lit window */
        cv_pt(x0 * 16, (y0 + h - 5) * 16);
        cv_pt(x0 * 16, (y0 + h - 24) * 16);
        cv_curve((x0 + 20) * 16, (y0 + h - 44) * 16, (x0 + 44) * 16, (y0 + h - 14) * 16, (x0 + w) * 16, (y0 + h - 34) * 16);
        cv_pt((x0 + w) * 16, (y0 + h - 5) * 16);
        cv_arc((x0 + w - 5) * 16, (y0 + h - 5) * 16, 80, 80, 0, 64);
        cv_arc((x0 + 5) * 16, (y0 + h - 5) * 16, 80, 80, 64, 128);
        cv_close();
        cv_fill(0x141a40, 0x0c1030);
        cv_rect(ox + 28, oy + CH - 24, 4, 5, 0xffd866);
    }
}

static bool cards_make(void)
{
    if (!cv_new(&sheet, 13 * CW, 5 * CH))
        return false;
    cv_rect(0, 0, sheet.w, sheet.h, KEY);
    for (int s = 0; s < 4; s++)
        for (int r = 1; r <= 13; r++)
            face(s, r);
    for (int b = 0; b < NBACKS; b++)
        back(b);
    return true;
}
