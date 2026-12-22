#pragma once
/*
 * Shoebox's own pictures (original drawings), made of canvas.h's smooth
 * shapes so that they look right at any size. Each is drawn on a square of
 * 100 by 100 stretched over (x, y, w, h).
 */
#include "apps/common/canvas.h"

static int ar_x, ar_y, ar_w, ar_h;
static int ax(int v) { return ar_x * 16 + v * ar_w * 16 / 100; }
static int ay(int v) { return ar_y * 16 + v * ar_h * 16 / 100; }
static int as(int v) { return MAX(v * MIN(ar_w, ar_h) * 16 / 1000, 12); }      /* a width, in tenths */
static void a_oval(int cx, int cy, int rx, int ry, uint32_t a, uint32_t b)
{
    cv_begin();
    cv_ellipse(ax(cx), ay(cy), rx * ar_w * 16 / 100, ry * ar_h * 16 / 100);
    cv_fill(a, b);
}
static void a_poly(const int8_t *p, int n, uint32_t a, uint32_t b)
{
    cv_begin();
    for (int i = 0; i < n; i++)
        cv_pt(ax(p[2 * i]), ay(p[2 * i + 1]));
    cv_close();
    cv_fill(a, b);
}
#define A_POLY(a, b, ...) do { static const int8_t p_[] = { __VA_ARGS__ }; a_poly(p_, (int)sizeof p_ / 2, a, b); } while (0)
static void a_line(int x0, int y0, int x1, int y1, int w, uint32_t c)
{
    cv_begin();
    cv_line(ax(x0), ay(y0), ax(x1), ay(y1), as(w));
    cv_fill(c, c);
}
static void a_box(int x, int y, int w, int h, uint32_t a, uint32_t b)
{
    int8_t p[] = { (int8_t)x, (int8_t)y, (int8_t)(x + w), (int8_t)y, (int8_t)(x + w), (int8_t)(y + h), (int8_t)x, (int8_t)(y + h) };
    a_poly(p, 4, a, b);
}

static void art_duck(void)
{
    A_POLY(0xf2b81e, 0xe09a12, 8, 48, 26, 58, 22, 74);                         /* tail */
    a_oval(46, 68, 36, 22, 0xffdc4a, 0xf0b020);
    a_oval(68, 34, 19, 20, 0xffe056, 0xf8c632);
    A_POLY(0xffd840, 0xf6bf2a, 54, 44, 82, 46, 80, 66, 52, 66);
    A_POLY(0xf28a2a, 0xdc6a14, 83, 28, 99, 36, 84, 42);
    a_oval(72, 29, 4, 5, 0x20202a, 0x20202a);
    a_oval(73, 28, 1, 2, 0xffffff, 0xffffff);
    a_oval(42, 66, 19, 11, 0xf0ae1c, 0xe39a14);
    a_oval(41, 63, 17, 9, 0xffdf5a, 0xf6c436);
}
static void art_house(void)
{
    a_box(68, 14, 10, 24, 0xa05a44, 0x7e4434);
    a_box(16, 44, 68, 48, 0xfbeccb, 0xe9cf9e);
    A_POLY(0xc8503c, 0xa03a2c, 50, 10, 94, 48, 6, 48);
    a_box(42, 62, 17, 30, 0x5a7fa8, 0x3f5f88);
    a_oval(55, 78, 2, 2, 0xffe08a, 0xffe08a);
    a_box(22, 56, 14, 14, 0xffffff, 0xffffff);
    a_box(24, 58, 10, 10, 0xaadcf6, 0x7fbfe6);
    a_box(65, 56, 14, 14, 0xffffff, 0xffffff);
    a_box(67, 58, 10, 10, 0xaadcf6, 0x7fbfe6);
}
static void art_tree(void)
{
    A_POLY(0x9a6a3e, 0x744a28, 44, 56, 56, 56, 60, 96, 40, 96);
    a_oval(32, 48, 22, 20, 0x4faa52, 0x2f7f3e);
    a_oval(68, 48, 22, 20, 0x4faa52, 0x2f7f3e);
    a_oval(50, 28, 27, 25, 0x74c763, 0x3f9449);
    a_oval(50, 52, 24, 18, 0x5cb657, 0x378a42);
    a_oval(40, 32, 4, 4, 0xe44a3c, 0xc02c28);
    a_oval(62, 42, 4, 4, 0xe44a3c, 0xc02c28);
    a_oval(30, 52, 4, 4, 0xe44a3c, 0xc02c28);
}
static void art_sun(void)
{
    for (int i = 0; i < 12; i++) {
        int a = i * 256 / 12;
        a_line(50 + 33 * cv_cos(a) / 4096, 50 + 33 * cv_sin(a) / 4096, 50 + 46 * cv_cos(a) / 4096, 50 + 46 * cv_sin(a) / 4096, 60, 0xf7b32b);
    }
    a_oval(50, 50, 28, 28, 0xffe46a, 0xf9bb2d);
    a_oval(41, 46, 3, 4, 0x6a4310, 0x6a4310);
    a_oval(59, 46, 3, 4, 0x6a4310, 0x6a4310);
    cv_begin();
    cv_arc(ax(50), ay(53), 13 * ar_w * 16 / 100, 11 * ar_h * 16 / 100, 6, 122);
    cv_arc(ax(50), ay(53), 0, 0, 0, 0);
    cv_close();
    cv_fill(0x6a4310, 0x6a4310);
}
static void art_moon(void)
{
    cv_begin();
    cv_arc(ax(50), ay(50), 42 * ar_w * 16 / 100, 42 * ar_h * 16 / 100, 40, 216);
    cv_curve(ax(44), ay(30), ax(48), ay(66), ax(73), ay(85));
    cv_close();
    cv_fill(0xfdf3c0, 0xe8d27c);
    a_oval(24, 44, 5, 5, 0xe9d68e, 0xe9d68e);
    a_oval(32, 66, 4, 4, 0xe2cc7e, 0xe2cc7e);
}
static void art_cloud(void)
{
    a_oval(28, 60, 24, 20, 0xffffff, 0xd3deec);
    a_oval(72, 62, 24, 18, 0xffffff, 0xd0dbea);
    a_oval(48, 44, 26, 26, 0xffffff, 0xdce6f2);
    a_oval(50, 66, 36, 15, 0xf2f6fb, 0xc8d5e6);
}
static void art_boat(void)
{
    a_box(48, 8, 4, 62, 0x8a5a34, 0x6e4526);
    A_POLY(0xffffff, 0xdfe6f0, 55, 12, 90, 62, 55, 62);
    A_POLY(0xe8574a, 0xc23a34, 45, 20, 45, 62, 16, 62);
    A_POLY(0xb87440, 0x8a5028, 6, 68, 95, 68, 80, 90, 20, 90);
    a_line(10, 72, 90, 72, 30, 0xe8c08a);
}
static void art_lighthouse(void)
{
    A_POLY(0x7d8794, 0x565f6c, 10, 98, 26, 82, 74, 82, 92, 98);
    A_POLY(0xffffff, 0xe2e6ee, 38, 30, 62, 30, 70, 86, 30, 86);
    A_POLY(0xd8433a, 0xb92f2c, 37, 42, 64, 42, 66, 54, 35, 54);
    A_POLY(0xd8433a, 0xb92f2c, 33, 66, 67, 66, 69, 79, 31, 79);
    a_box(40, 16, 20, 14, 0xfff2a0, 0xffd23c);
    a_box(34, 28, 32, 4, 0x3a4250, 0x3a4250);
    A_POLY(0xc8382f, 0x9a2826, 50, 4, 64, 17, 36, 17);
    A_POLY(0xfff6b8, 0xffe98a, 62, 18, 98, 6, 98, 34, 62, 27);
}
static void art_door(void)
{
    a_box(18, 4, 64, 94, 0x6b4426, 0x53331b);
    a_box(24, 10, 52, 88, 0xb0713c, 0x8d5529);
    a_box(30, 18, 17, 30, 0x9a5f30, 0x7f4c24);
    a_box(53, 18, 17, 30, 0x9a5f30, 0x7f4c24);
    a_box(30, 56, 17, 34, 0x9a5f30, 0x7f4c24);
    a_box(53, 56, 17, 34, 0x9a5f30, 0x7f4c24);
    a_oval(70, 53, 4, 4, 0xffe28a, 0xd9a02c);
}
static void art_key(void)
{
    cv_begin();
    cv_ellipse(ax(26), ay(50), 20 * ar_w * 16 / 100, 20 * ar_h * 16 / 100);
    cv_ellipse(ax(26), ay(50), 9 * ar_w * 16 / 100, 9 * ar_h * 16 / 100);
    for (int i = cv_n / 2; i < cv_n; i++)
        cv_way[i] = (int8_t)-cv_way[i];
    cv_fill(0xffdc6a, 0xd99f22);
    a_box(44, 45, 50, 10, 0xf6c848, 0xd99f22);
    a_box(74, 54, 7, 14, 0xe7b030, 0xd0951c);
    a_box(86, 54, 7, 18, 0xe7b030, 0xd0951c);
}
static void art_cat(void)
{
    A_POLY(0x6d6a78, 0x565362, 16, 10, 42, 26, 18, 48);
    A_POLY(0x6d6a78, 0x565362, 84, 10, 58, 26, 82, 48);
    A_POLY(0xf0a8b4, 0xe08c9c, 22, 20, 36, 28, 24, 40);
    A_POLY(0xf0a8b4, 0xe08c9c, 78, 20, 64, 28, 76, 40);
    a_oval(50, 56, 38, 35, 0x7a7786, 0x545160);
    a_oval(34, 50, 9, 10, 0xd8f07a, 0xa9cf3a);
    a_oval(66, 50, 9, 10, 0xd8f07a, 0xa9cf3a);
    a_oval(34, 50, 3, 8, 0x16161e, 0x16161e);
    a_oval(66, 50, 3, 8, 0x16161e, 0x16161e);
    a_oval(41, 72, 11, 9, 0xe9e7ee, 0xd3d0da);
    a_oval(59, 72, 11, 9, 0xe9e7ee, 0xd3d0da);
    A_POLY(0xf08ca0, 0xe0708a, 44, 62, 56, 62, 50, 69);
    for (int i = 0; i < 3; i++) {
        a_line(32, 70 + i * 3, 6, 64 + i * 8, 8, 0xf4f4f8);
        a_line(68, 70 + i * 3, 94, 64 + i * 8, 8, 0xf4f4f8);
    }
}
static void art_fish(void)
{
    A_POLY(0xf07a2c, 0xd2581a, 70, 50, 96, 24, 90, 50, 96, 76);
    A_POLY(0xf07a2c, 0xd2581a, 34, 28, 50, 10, 62, 32);
    a_oval(44, 50, 36, 25, 0xffa94a, 0xe8701f);
    A_POLY(0xffffff, 0xf1e7de, 38, 26, 47, 26, 50, 50, 47, 74, 38, 74, 42, 50);
    a_oval(22, 44, 6, 7, 0xffffff, 0xffffff);
    a_oval(21, 45, 3, 4, 0x1c1c28, 0x1c1c28);
    a_line(10, 58, 18, 60, 18, 0x9a3f10);
}
static void art_flower(void)
{
    a_line(50, 46, 50, 96, 45, 0x3f8f48);
    a_oval(34, 78, 15, 6, 0x5cb65a, 0x3a8a44);
    a_oval(66, 70, 15, 6, 0x5cb65a, 0x3a8a44);
    for (int i = 0; i < 7; i++) {
        int a = i * 256 / 7 - 64;
        a_oval(50 + 19 * cv_cos(a) / 4096, 32 + 19 * cv_sin(a) / 4096, 12, 12, 0xf58ab8, 0xdd5a96);
    }
    a_oval(50, 32, 12, 12, 0xffe06a, 0xf2ae28);
}
static void art_book(void)
{
    A_POLY(0x8a3a4a, 0x6a2838, 4, 20, 50, 28, 96, 20, 96, 84, 50, 92, 4, 84);
    A_POLY(0xffffff, 0xeee9da, 9, 14, 50, 23, 50, 86, 9, 78);
    A_POLY(0xfbf8ee, 0xe4dfce, 91, 14, 50, 23, 50, 86, 91, 78);
    for (int i = 0; i < 5; i++) {
        a_line(16, 28 + i * 9, 43, 34 + i * 9, 12, 0xa8a4b4);
        a_line(84, 28 + i * 9, 57, 34 + i * 9, 12, 0xa8a4b4);
    }
}
static void art_chest(void)
{
    cv_begin();
    cv_arc(ax(50), ay(46), 42 * ar_w * 16 / 100, 32 * ar_h * 16 / 100, 128, 256);
    cv_close();
    cv_fill(0xb87236, 0x8e5122);
    a_box(8, 46, 84, 42, 0xa8642c, 0x7c4519);
    a_box(8, 44, 84, 6, 0xf2c64e, 0xcf9524);
    a_box(18, 22, 7, 66, 0xf2c64e, 0xcf9524);
    a_box(75, 22, 7, 66, 0xf2c64e, 0xcf9524);
    a_box(42, 40, 16, 20, 0xffe07a, 0xdaa42e);
    a_oval(50, 48, 3, 3, 0x3a2412, 0x3a2412);
    A_POLY(0x3a2412, 0x3a2412, 49, 48, 51, 48, 53, 56, 47, 56);
}
static void art_left(void)  { A_POLY(0x5f9ff0, 0x2f63c0, 8, 50, 50, 12, 50, 34, 92, 34, 92, 66, 50, 66, 50, 88); }
static void art_right(void) { A_POLY(0x5f9ff0, 0x2f63c0, 92, 50, 50, 12, 50, 34, 8, 34, 8, 66, 50, 66, 50, 88); }

static const struct { const char *name; void (*draw)(void); } art[] = {
    { "duck", art_duck }, { "cat", art_cat }, { "fish", art_fish }, { "flower", art_flower }, { "tree", art_tree }, { "house", art_house },
    { "lighthouse", art_lighthouse }, { "boat", art_boat }, { "sun", art_sun }, { "moon", art_moon }, { "cloud", art_cloud }, { "door", art_door },
    { "key", art_key }, { "chest", art_chest }, { "book", art_book }, { "arrow left", art_left }, { "arrow right", art_right },
};
static int art_find(const char *s)
{
    for (int i = 0; i < (int)ARRAY_SIZE(art); i++)
        if (!strcmp(s, art[i].name))
            return i;
    return -1;
}
static void art_draw(int i, int x, int y, int w, int h)
{
    ar_x = x;
    ar_y = y;
    ar_w = MAX(w, 1);
    ar_h = MAX(h, 1);
    art[i].draw();
}

static void draw_star(int x, int y, int w, int h, uint32_t a, uint32_t b)
{
    cv_begin();
    for (int i = 0; i < 10; i++) {
        int g = i * 256 / 10 - 64, r = i & 1 ? 420 : 1000;
        cv_pt(x * 16 + w * 8 + (int)((int64_t)w * 8 * r / 1000 * cv_cos(g) / 4096), y * 16 + h * 8 + (int)((int64_t)h * 8 * r / 1000 * cv_sin(g) / 4096));
    }
    cv_close();
    cv_fill(a, b);
}
static void draw_heart(int x, int y, int w, int h, uint32_t a, uint32_t b)
{
    ar_x = x, ar_y = y, ar_w = w, ar_h = h;
    cv_begin();
    cv_pt(ax(50), ay(98));
    cv_curve(ax(20), ay(74), ax(0), ay(56), ax(0), ay(30));
    cv_curve(ax(0), ay(-4), ax(42), ay(-6), ax(50), ay(24));
    cv_curve(ax(58), ay(-6), ax(100), ay(-4), ax(100), ay(30));
    cv_curve(ax(100), ay(56), ax(80), ay(74), ax(50), ay(98));
    cv_close();
    cv_fill(a, b);
}
