#pragma once
/*
 * The Fleapit itself: a small cinema that has seen better days (original
 * drawing, made here by arithmetic; docs/FLEAPIT.md). Red curtains, gold
 * paint, two rows of seats, and Edwin in the front one.
 */
enum { FOLDS = 1024, TONES = 64 };
static uint8_t fold[FOLDS];             /* how light the cloth is, across half of the curtains */
static uint32_t cloth[TONES];
static void house_new(void)
{
    for (int i = 0; i < FOLDS; i++) {
        int a = i * 13 / 2 + cv_sin(i / 5) / 250, v = 30 + cv_sin(a) * 17 / 4096 + cv_sin(a * 2 + 40) * 7 / 4096 + cv_sin(i * 3) * 5 / 4096;
        fold[i] = (uint8_t)MAX(0, MIN(TONES - 1, v));
    }
    for (int i = 0; i < TONES; i++)
        cloth[i] = i < 32 ? cv_mix(0x2a0510, 0x9c1428, i * 8) : cv_mix(0x9c1428, 0xe2464a, (i - 32) * 8);
}
/* Both curtains over a part of the canvas, parted by `open` of 256. */
static void curtains(int x0, int y0, int w, int h, int open)
{
    int half = (w + 1) / 2, fringe = MAX(h / 30, 9);
    for (int y = MAX(0, -y0); y < h && y0 + y < cv->h; y++) {
        /* they go up at the bottom a little later than at the top */
        int a = y * 640 / h, sag = cv_sin(a >> 4) * (16 - (a & 15)) + cv_sin((a >> 4) + 1) * (a & 15);       /* of 65536 */
        int o = open >= 256 || !open ? open * 256 : MAX(0, open * 256 - sag / 12);      /* of 65536 */
        int v = (int)((int64_t)half * (65536 - o) / 65536);
        if (v < 2)
            continue;
        uint32_t ink[TONES];
        int light = y < 30 ? 120 + y * 4 : 250 - y * 70 / h;
        bool gold = y >= h - fringe;
        for (int i = 0; i < TONES; i++) {
            uint32_t c = gold ? cv_mix(0x5a3408, 0xf6c860, MIN(255, i * 5)) : cloth[i];
            ink[i] = __builtin_bswap32(cv_mix(0, c, MIN(256, light)));
        }
        if (y == h - fringe || y == h - fringe + 1)
            for (int i = 0; i < TONES; i++)
                ink[i] = __builtin_bswap32(cv_mix(0x3a1c04, 0xc08a30, i * 4));
        uint32_t step = (uint32_t)(FOLDS << 16) / (uint32_t)v, u = 0;
        uint32_t *l = &cv_px[(y0 + y) * cv->w + x0], *r = l + w - 1;
        bool tassel = gold && y > h - fringe + 2;
        for (int i = 0; i < v; i++, u += step) {
            uint32_t c = ink[tassel && (i & 3) == 3 ? fold[u >> 16] / 3 : fold[u >> 16]];
            l[i] = c, r[-i] = c;
        }
    }
}
static void seat(int x, int y, int w, int h, uint32_t lit, uint32_t dark)
{
    cv_box(x, y, w, h, w / 4, lit, dark);
    cv_box(x + w / 9, y + w / 9, w - w / 9 * 2, h, w / 6, cv_mix(lit, 0xffffff, 16), cv_mix(dark, 0, 60));
}
/* From behind, sitting up to see: k is his size in sixteenths; look: -1 left, 1 right, 2 at you */
static void edwin(int x, int y, int k, int look, int tail, bool blink)
{
    uint32_t c = 0x0c0c12, rim = 0x34304a;
#define P(v) ((v) * k)
    int cx = x * 16, by = y * 16;
    cv_begin();                         /* his tail, over the arm */
    int t = cv_sin(tail) * 5 / 4096;
    cv_pt(cx + P(18), by);
    cv_curve(cx + P(34), by + P(2), cx + P(36 + t), by - P(20), cx + P(28 + t), by - P(28));
    cv_curve(cx + P(32 + t), by - P(18), cx + P(28), by - P(6), cx + P(16), by - P(8));
    cv_close();
    cv_fill(rim, c);
    cv_begin();
    cv_ellipse(cx, by - P(6), P(20), P(26));
    cv_fill(rim, c);
    int hx = cx + (look == 2 || !look ? 0 : P(look * 2)), hy = by - P(38);
    cv_begin();
    cv_ellipse(hx, hy, P(15), P(13));
    cv_pt(hx - P(14), hy - P(4)), cv_pt(hx - P(13), hy - P(21)), cv_pt(hx - P(3), hy - P(11)), cv_close();
    cv_pt(hx + P(3), hy - P(11)), cv_pt(hx + P(13), hy - P(21)), cv_pt(hx + P(14), hy - P(4)), cv_close();
    cv_fill(rim, c);
    if (look == 2) {                    /* he has turned round: you are talking */
        cv_begin();
        cv_ellipse(hx, hy + P(14), P(4), P(4));
        cv_fill(0xffffff, 0xd8d8e4);
        for (int s = -1; s <= 1; s += 2) {
            cv_begin();
            cv_ellipse(hx + P(s * 6), hy, P(4), blink ? P(1) / 2 : P(4));
            cv_fill(0xe8f070, 0x98b828);
            if (!blink) {
                cv_begin();
                cv_ellipse(hx + P(s * 6), hy, P(1), P(3));
                cv_fill(0x101008, 0x101008);
            }
        }
        cv_begin();
        cv_pt(hx - P(2), hy + P(5)), cv_pt(hx + P(2), hy + P(5)), cv_pt(hx, hy + P(7)), cv_close();
        cv_fill(0xd08090, 0xd08090);
    }
#undef P
}
static const char *const sign = "THE FLEAPIT";
/* Everything but the curtains, the cat and the bulbs, which move. st: where the stage is. */
static void house(int w, int h, const Rect *st)
{
    for (int y = 0; y < h; y++) {
        uint32_t c = y < st->bottom ? cv_mix(0x3c1430, 0x260a22, y * 256 / h) : cv_mix(0x200818, 0x0e040c, (y - st->bottom) * 256 / MAX(1, h - st->bottom));
        cv_rect(0, y, w, 1, c);
    }
    for (int s = 0; s < 2; s++)         /* the walls: panels, and a lamp on each */
        for (int i = 0, x = s ? st->right + 24 : 10; i < 1 && st->left > 50; i++) {
            int pw = st->left - 34, top = st->top + 10, ph = st->bottom - st->top - 30, lx = x + pw / 2, ly = top + ph / 3;
            cv_box(x, top, pw, ph, 6, 0x6e4a20, 0x4a2e12);
            cv_box(x + 2, top + 2, pw - 4, ph - 4, 5, 0x4a1a38, 0x321028);
            for (int r = MIN(70, pw); r > 6; r -= 6) {
                cv_begin();
                cv_ellipse(lx * 16, (ly - 10) * 16, MIN(r, pw / 2 - 3) * 16, r * 16);
                cv_fill_at(0xffb860, 0xffb860, 12, 0, 0);
            }
            cv_begin();
            cv_pt((lx - 9) * 16, (ly - 14) * 16), cv_pt((lx + 9) * 16, (ly - 14) * 16), cv_pt((lx + 5) * 16, (ly + 2) * 16), cv_pt((lx - 5) * 16, (ly + 2) * 16), cv_close();
            cv_fill(0xfff2c8, 0xf0b048);
            cv_rect(lx - 1, ly + 2, 3, 9, 0xa87828);
        }
    int g = 12;                         /* the frame */
    cv_box(st->left - g - 2, st->top - g - 2, st->right - st->left + g * 2 + 4, st->bottom - st->top + g + 8, 8, 0x1a0810, 0x1a0810);
    cv_box(st->left - g, st->top - g, st->right - st->left + g * 2, st->bottom - st->top + g + 4, 7, 0xf2cc78, 0x8a5a1c);
    cv_box(st->left - g + 3, st->top - g + 3, st->right - st->left + g * 2 - 6, st->bottom - st->top + g, 5, 0xa8762c, 0xd8a850);
    cv_box(st->left - 4, st->top - 4, st->right - st->left + 8, st->bottom - st->top + 8, 2, 0x4a2c0c, 0x6a4416);
    cv_rect(st->left, st->top, st->right - st->left, st->bottom - st->top, 0);
    cv_box(st->left - g - 14, st->bottom + 2, st->right - st->left + g * 2 + 28, 13, 3, 0xb08038, 0x5a3610);
    cv_box(st->left - g - 12, st->bottom + 3, st->right - st->left + g * 2 + 24, 3, 1, 0xf6d898, 0xe0b060);
}
static void marquee(int w, int top, int turn)   /* the sign, with its bulbs running round */
{
    cv_font(kFontSans, 24, 1);
    int tw = cv_width(sign) + 90, x = (w - tw) / 2, h = top - 24, y = 5;
    cv_box(x - 3, y - 1, tw + 6, h + 4, 9, 0x140610, 0x140610);
    cv_box(x, y, tw, h, 8, 0xf0c060, 0x9a6418);
    cv_box(x + 9, y + 9, tw - 18, h - 18, 3, 0xfffbec, 0xf4e6c0);
    cv_centre(w / 2, y + h / 2 + 9, sign, 0x7c1020);
    int per = (tw - 10) / 12, side = 2, n = per * 2 + side * 2;
    for (int i = 0; i < n; i++) {
        int bx = i < per ? x + 11 + i * 12 : i < per + side ? x + tw - 5 : i < per * 2 + side ? x + tw - 12 - (i - per - side) * 12 : x + 5;
        int by = i < per ? y + 5 : i < per + side ? y + 5 + (i - per + 1) * h / (side + 1) : i < per * 2 + side ? y + h - 5 : y + h - 5 - (i - per * 2 - side + 1) * h / (side + 1);
        bool lit = (i + turn) % 3 != 0;
        if (lit)
            cv_begin(), cv_ellipse(bx * 16, by * 16, 80, 80), cv_fill_at(0xfff0a0, 0xfff0a0, 70, 0, 0);
        cv_disc(bx, by, 2, lit ? 0xffffff : 0x9a7030, lit ? 0xffe890 : 0x7a5018);
    }
}
static void stalls(int w, int h, int top, int look, int tail, bool blink)
{
    int room = h - top, sw = MAX(54, room / 2 + 8), n = w / sw + 2, mid = w / 2;
    int y1 = top + room * 30 / 100, cat = (n + 1) / 2 + 2;
    for (int i = -1; i <= n; i++) {
        int x = mid - n * sw / 2 + i * sw;
        seat(x + 2, y1, sw - 4, room, 0x8a2036, 0x46101e);
        if (i == cat)
            edwin(x + sw / 2, y1 + 5, MAX(12, sw / 5), look, tail, blink);
    }
    int s2 = sw * 5 / 4, m = w / s2 + 2, y2 = top + room * 62 / 100;
    for (int i = -1; i <= m; i++)
        seat(mid - m * s2 / 2 + i * s2 + 3 + s2 / 3, y2, s2 - 6, room, 0x5c1426, 0x2a0812);
}
