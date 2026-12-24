/*
 * Appearance themes (original; see theme.h). The colours are Ninefold's
 * own choices.
 */
#include "toolbox/theme.h"
#include "kprintf.h"

/* The dressed themes (1.2) */
static const struct dress deco = {
    CLOTH_FANS, { 0x232127, 0x0d0c0f }, 0x8a6c2e, 0xf4d88e, 0x151418, 0x000000, 0xc9a24a, { 0x2b2930, 0x121115 }, 0xf4d88e,
    { 0x1f6f67, 0x0e4540 }, { 0xfbf5e4, 0xdccda4 }, { 0xecd084, 0xb88e36 }, 0x000000, { 0xe4c670, 0xa8822e }, { 0xecd084, 0xa8822e }, 0x2a1e08, 0, false, { 0x103a3a, 0x061a1c } };
static const struct dress neon = {
    CLOTH_SCAN, { 0x2c1460, 0xb02c92 }, 0xff6ec8, 0xffffff, THEME_NONE, 0x1a0c38, 0x36dcf0, { 0x1a0e34, 0x331a60 }, 0xf6dcff,
    { 0xd03aa8, 0x7a1c9c }, { 0xffffff, 0xd6cbee }, { 0xff8ad4, 0xd03aa8 }, 0x2a0830, { 0xff7acc, 0xb02c92 }, { 0x7af0fa, 0x1ca6c4 }, 0x0c2440, 6, false, { 0x24104e, 0xf0508c } };
static const struct dress walnut = {
    CLOTH_GRAIN, { 0x94643a, 0x5c361a }, 0x3c200c, 0xfff0d2, THEME_NONE, 0x2c1608, 0xd8b45c, { 0x7a4e2c, 0x4a2a14 }, 0xfae6c2,
    { 0x9a5c2c, 0x64340f }, { 0xfffaf0, 0xdccdb4 }, { 0xf0d490, 0xc09a48 }, 0x000000, { 0xecd08a, 0xb08a3a }, { 0xf4dc9c, 0xb08a3a }, 0x3c2408, 4, false, { 0x6e4422, 0x2c1608 } };
static const struct dress terrace = {
    CLOTH_BARS, { 0xffffff, 0xe8e8ea }, 0x141418, 0x000000, 0xffffff, 0x000000, 0x2f9444, { 0xffffff, 0xe2e3e6 }, 0x000000,
    { 0x3a3a42, 0x101014 }, { 0xffffff, 0xd6d8dc }, { 0x5cc070, 0x2b8a40 }, 0x000000, { 0x4a4a52, 0x16161a }, { 0xffffff, 0xd6d8dc }, 0x000000, 0, false, { 0x0c1a30, 0x2f8a3c } };
static const struct dress blossom = {
    CLOTH_PETALS, { 0xfde0e8, 0xf4b4c8 }, 0xffffff, 0x5c1c36, 0xfbd6e1, 0xb4748a, 0xffffff, { 0xfff8fa, 0xf9dbe5 }, 0x4a1a2c,
    { 0xe06a92, 0xb83a66 }, { 0xffffff, 0xfadce6 }, { 0xf9a4c0, 0xe06a92 }, 0x3c0c20, { 0xf9b0c8, 0xe07a9e }, { 0xffffff, 0xf9c4d4 }, 0x9c3458, 7, false, { 0xd4ecf8, 0xf8c8d8 } };
static const struct dress edwin = {
    CLOTH_STARS, { 0x3a3a48, 0x17171d }, 0xf8f8d0, 0xf8f8f4, THEME_NONE, 0x0c0c10, 0xf8f8f4, { 0x33333f, 0x17171d }, 0xf8f8f4,
    { 0x50506a, 0x2b2b3a }, { 0xffffff, 0xdadae2 }, { 0xf0f07c, 0xc4c43c }, 0x000000, { 0x5a5a72, 0x24242e }, { 0xf0f07c, 0xb4b434 }, 0x101014, 5, true, { 0x141a38, 0x4a5888 } };
static const struct dress frost = {
    CLOTH_PLAIN, { 0xffffff, 0xe4e9f2 }, 0xffffff, 0x2a3142, THEME_NONE, 0x98a2b6, 0xcdd5e2, { 0xffffff, 0xeef1f7 }, 0x1c2230,
    { 0x5a9aff, 0x2f6cdc }, { 0xffffff, 0xeaeef5 }, { 0x7cb2ff, 0x3f82ee }, 0x04122c, { 0xc2cbda, 0xa4b0c4 }, { 0xffffff, 0xd8e0ec }, 0x44506a, 8, false, { 0xc4d8f8, 0xf4d4e4 } };
static const struct dress yule = {
    CLOTH_CANE, { 0xd4303e, 0xa81826 }, 0xfbf6f0, 0xffffff, 0x145a32, 0x2a0a0c, 0xd8b04c, { 0x1f7a46, 0x0f4a28 }, 0xfff6e0,
    { 0xd4303e, 0x98141f }, { 0xffffff, 0xe6dccd }, { 0x5cbc7c, 0x238048 }, 0x000000, { 0xe04a56, 0xa01624 }, { 0xf4dc94, 0xc09434 }, 0x3a2408, 5, false, { 0x10204a, 0xdce6f4 } };

static const struct theme themes[] = {
    /*  name        plat      light     dark      track     pressed   hilite    fill      text      picture */
    { "Platinum", 0xdddddd, 0xeeeeee, 0x999999, 0xbbbbbb, 0x666666, 0x3355cc, 0x5577cc, 0xccccff, "Ninefold", LOOK_PLATINUM },
    { "Graphite", 0xdadbdd, 0xecedef, 0x95989e, 0xb8bbc1, 0x60646b, 0x56606e, 0x7a8494, 0xd2d7df, "Blue Horizons", LOOK_PLATINUM },
    { "Sage",     0xd8dfd4, 0xe9eee6, 0x919c8d, 0xb4beb0, 0x5d6a59, 0x3c7649, 0x5a9a68, 0xcfe6d2, "Autumn Woodland", LOOK_PLATINUM },
    { "Sand",     0xe1dbcd, 0xefeadf, 0xa19886, 0xc3bba8, 0x6f6655, 0x9c5426, 0xc07840, 0xf2d8bf, "Desert Light", LOOK_PLATINUM },
    { "Lavender", 0xdedae7, 0xedeaf3, 0x9893a6, 0xbab5c9, 0x645e75, 0x6446ac, 0x8a6cd0, 0xddd2f5, "Lavender Flow", LOOK_PLATINUM },
    { "Ocean",    0xd6dde3, 0xe8edf1, 0x8e99a3, 0xb0bcc6, 0x56636e, 0x1f6f8b, 0x3f93ad, 0xc8e4ee, "Glass Tides", LOOK_PLATINUM },
    { "Dusk",     0xdfdae3, 0xeeebf1, 0x9a93a2, 0xbcb5c4, 0x665e6f, 0x86507f, 0xa8709f, 0xead2e6, "Coastal Dusk", LOOK_PLATINUM },
    { "Mist",     0xd9dbe6, 0xebecf3, 0x9395a6, 0xb6b9c9, 0x5f6275, 0x4a5cb0, 0x6c7ed0, 0xd3d9f5, "Mountain Mist", LOOK_PLATINUM },
    { "Aurora",   0xd5dedc, 0xe7eeec, 0x8b9a97, 0xaebdba, 0x55645f, 0x16806a, 0x36a88c, 0xc6ece2, "Aurora Night", LOOK_PLATINUM },
    { "Midnight", 0xd3d7de, 0xe6e9ee, 0x8a909c, 0xadb3bf, 0x525967, 0x1d3f7a, 0x3d62a6, 0xc7d3ea, "Midnight Water", LOOK_PLATINUM },
    { "Seven",         0xffffff, 0xeeeeee, 0xaaaaaa, 0xdddddd, 0x000000, 0x000000, 0x444444, 0xccccff, "#a9a9b4", LOOK_SEVEN },
    { "Black & White", 0xffffff, 0xffffff, 0x000000, 0xffffff, 0x000000, 0x000000, 0x000000, 0xc8c8c8, "#aaaaaa", LOOK_MONO },
    { "Jelly",         0xeeeef2, 0xf6f6f9, 0xb4b6c2, 0xe2e4ea, 0x2f7cdc, 0x2f74dc, 0x3d8cf0, 0xb5d5ff, "Mountain Mist", LOOK_JELLY },
    { "Slab",          0xaeb2ba, 0xc4c8ce, 0x5c6068, 0x868a92, 0x70757e, 0x22242a, 0x3a4664, 0xccd2de, "=4a5670", LOOK_SLAB },
    { "Deco",      0xece6d8, 0xf7f2e7, 0xa39a84, 0xd3cab5, 0x3a3428, 0x17564f, 0xc09a3c, 0xf2dfae, "Deco Sunburst", LOOK_DRESS, &deco },
    { "Neon",      0xe6e0f2, 0xf3effb, 0x9488b4, 0xcbc2e2, 0x5a2a8c, 0x9c2898, 0xe0409c, 0xf7c6ea, "Neon Sunset", LOOK_DRESS, &neon },
    { "Walnut",    0xe8dfd0, 0xf4eee3, 0xa3937a, 0xcdbfa8, 0x5c4326, 0x80481c, 0xc09040, 0xf2d9b0, "Walnut Boards", LOOK_DRESS, &walnut },
    { "Terrace",   0xe0e1e4, 0xf0f1f3, 0x94969c, 0xc2c4c9, 0x3a3a42, 0x202026, 0x2f9444, 0xc4e8cc, "Saturday Night", LOOK_DRESS, &terrace },
    { "Blossom",   0xf9ebef, 0xfef6f8, 0xc99cab, 0xf0d5dd, 0xb8486c, 0xc2406c, 0xe87ca0, 0xfbd0dd, "Cherry Blossom", LOOK_DRESS, &blossom },
    { "Edwin",     0xe4e4ea, 0xf2f2f6, 0x9696a4, 0xc6c6d0, 0x3a3a4a, 0x3c3c54, 0x6a6a8c, 0xeeeeb4, "Edwin's Rooftop", LOOK_DRESS, &edwin },
    { "Frost",     0xf1f3f7, 0xfafbfd, 0xc0c7d4, 0xe3e7ee, 0x2f6cdc, 0x2f6cdc, 0x4a90f8, 0xcbe0ff, "First Light", LOOK_DRESS, &frost },
    { "Christmas", 0xf0eae2, 0xf9f5ef, 0xaa9f90, 0xd8cec0, 0x7a1620, 0xa81826, 0x238048, 0xf6d2c8, "Christmas Eve", LOOK_DRESS, &yule },
};
#define N_THEMES (int)(sizeof themes / sizeof themes[0])

struct theme ui_theme = {
    "Platinum", 0xdddddd, 0xeeeeee, 0x999999, 0xbbbbbb, 0x666666, 0x3355cc, 0x5577cc, 0xccccff, "Ninefold", LOOK_PLATINUM,
};
static int current;

int theme_count(void) { return N_THEMES; }
const struct theme *theme_at(int i) { return i >= 0 && i < N_THEMES ? &themes[i] : NULL; }
int theme_index(void) { return current; }

static bool same(const char *a, const char *b)
{
    for (; *a && *b; a++, b++) {
        char x = *a >= 'A' && *a <= 'Z' ? (char)(*a + 32) : *a;
        char y = *b >= 'A' && *b <= 'Z' ? (char)(*b + 32) : *b;
        if (x != y)
            return false;
    }
    return *a == *b;
}

bool theme_choose(const char *name)
{
    for (int i = 0; i < N_THEMES; i++)
        if (same(themes[i].name, name)) {
            current = i;
            ui_theme = themes[i];
            return true;
        }
    return false;
}

uint32_t theme_bar(int y, int h)
{
    if (LOOK == LOOK_DRESS)
        return theme_shade(DRESS->bar, y, h);
    return LOOK == LOOK_JELLY ? theme_mix(0xffffff, 0xdfe2ea, y * 256 / h) : C_PLAT;
}

static uint32_t speck(int a, int b)         /* the same for the same place, always */
{
    uint32_t n = (uint32_t)a * 374761393u + (uint32_t)b * 668265263u;
    n = (n ^ n >> 13) * 1274126177u;
    return n ^ n >> 16;
}

uint32_t theme_cloth_at(const struct dress *d, int x, int y, int h)
{
    uint32_t c = theme_shade(d->title, y, h);
    switch (d->cloth) {
    case CLOTH_PLAIN:
        break;
    case CLOTH_FANS: {                      /* scallops of three arcs, each row half a fan along */
        for (int row = 2; row >= 0; row--) {
            int cy = h - 1 - row * 8 + 1, cx = (x + (row & 1 ? 9 : 0)) % 18 - 9;
            int q = cx * cx + (y - cy) * (y - cy);
            if (y > cy || q > 81)
                continue;
            c = theme_shade(d->title, y, h);                /* it covers the row behind it */
            if (q > 64 || (q > 20 && q <= 33))
                c = theme_mix(c, d->motif, q > 64 ? 210 : 120);
        }
        break;
    }
    case CLOTH_SCAN:                        /* lines of an old screen, a glow at the foot */
        if (y & 1)
            c = theme_mix(c, 0x000000, 44);
        if (y >= h - 2)
            c = theme_mix(c, d->motif, 150);
        break;
    case CLOTH_GRAIN: {                     /* long streaks that wander a little */
        int bend = (int)(speck(x / 64, 1) & 1) * (64 - x % 64) / 64 + (int)(speck(x / 64 + 1, 1) & 1) * (x % 64) / 64;
        uint32_t a = speck(y * 3 + bend, x / 48) % 100, b = speck(y * 3 + bend, x / 48 + 1) % 100;
        int k = (int)((a * (uint32_t)(48 - x % 48) + b * (uint32_t)(x % 48)) / 48);
        c = theme_mix(c, d->motif, k * 110 / 100);
        if (!y)
            c = theme_mix(c, 0xffffff, 70);
        break;
    }
    case CLOTH_BARS:
        if (x / 9 & 1)
            c = theme_mix(d->motif, 0x3a3a42, (h - 1 - y) * 256 / h);
        break;
    case CLOTH_PETALS: {                    /* five petals and a heart, here and there */
        static const char *const flower[7] = { "..pp...", ".pppp..", "pppppp.", "pphhppp", ".phhppp", ".pppppp", "..pp.p." };
        int cell = x / 22;
        uint32_t r = speck(cell, 7);
        int fx = x - cell * 22 - (int)(r % 14), fy = y - (int)(r >> 8) % MAX(h - 7, 1);
        if (fx >= 0 && fx < 7 && fy >= 0 && fy < 7 && flower[fy][fx] != '.')
            c = theme_mix(c, flower[fy][fx] == 'h' ? 0xe87ca0 : d->motif, 200);
        break;
    }
    case CLOTH_STARS: {
        uint32_t r = speck(x, y * 31 + 5);
        if (r % 71 == 0)
            c = theme_mix(c, d->motif, 60 + (int)(r >> 12) % 170);
        break;
    }
    case CLOTH_CANE: {
        int k = (x + y) % 22;
        if (k < 11)
            c = theme_mix(d->motif, 0xd8ccc4, y * 256 / h);
        if (k == 0 || k == 11)              /* a soft edge */
            c = theme_mix(theme_shade(d->title, y, h), d->motif, 128);
        break;
    }
    }
    return c;
}
