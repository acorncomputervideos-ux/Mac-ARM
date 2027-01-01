#pragma once
/*
 * Where the run goes (original code): twelve places, each a row of letters for
 * its bends and hills, who stands beside it, and its hours. They hang together
 * as a tree, and where the road parts one chooses.
 */
struct place {
    const char *name, *sub, *way;       /* way: its road, a letter a piece (see `travel`) */
    uint8_t left, right;
    const struct hour *from, *to;
    int16_t far;
    const struct crowd *who;
    uint8_t n, kind, cars;              /* kind: 1 by the sea, 2 a town, 3 a bridge, 4 snow */
};
#define WHO_(c) c, (uint8_t)ARRAY_SIZE(c)
enum { PLACES = 12, LEGS = 5 };
static const struct place places[PLACES] = {
    { "THE BACK ROAD", "Out of Dunfermline, and not a soul looking", "-v-rs-l^-R-l^j-rv-Lw-", G_GRASS, G_GRASS, &AFTERNOON, &GOLDEN, P_HILLS2, WHO_(lanes), 0, 12 },
    { "THE EAST NEUK", "Mind the gulls", "-vr^L-rj-^R-v-L^rw-lR-", G_GRASS, G_SEA, &GOLDEN, &SUNSET, P_HILLS, WHO_(shore), 1, 14 },
    { "THE LOMOND HILLS", "Up, then up again", "-^r^-Lj-sR^-w-L-^jR-s-", G_GRASS, G_GRASS, &GOLDEN, &SUNSET, P_HILLS, WHO_(autumn), 0, 13 },
    { "HARBOUR LIGHTS", "Fish suppers, and the tide coming in", "-vl-Rs-vL-r^-v-R-sl-v-", G_GRASS, G_SEA, &SUNSET, &DUSK, P_HILLS, WHO_(shore), 1, 16 },
    { "TENTSMUIR FOREST", "Very dark, for trees", "-s-R-L-sw-R-j-Ls-rR-L-", G_MOOR, G_MOOR, &SUNSET, &DUSK, P_HILLS, WHO_(forest), 0, 13 },
    { "THE STORM PASS", "You might have brought a roof", "-^R-L^-s-jR-^-Lw-Rj-L-", G_MOOR, G_MOOR, &STORM, &STORM, P_HILLS, WHO_(moor), 0, 12 },
    { "THE RED BRIDGE", "Eight thousand feet, and no stopping", "-r-l--w-R--l-s--L-w-r-", G_SEA, G_SEA, &DUSK, &NIGHT, P_BRIDGE, NULL, 0, 3, 18 },
    { "MIDNIGHT LINKS", "Fore!", "-s-Rw-L-^j-rR-sw-L-jl-", G_GRASS, G_SAND, &NIGHT, &NIGHT, P_HILLS, WHO_(lanes), 0, 14 },
    { "THE HIGH SNOW", "Edwin would like it noted that he is a cat", "-^r-R^-L-jw-^sL-R-j-l-", G_SNOW, G_SNOW, &SNOW, &FROST, P_HILLS, WHO_(snowy), 4, 11 },
    { "NEON MILE", "All the lights, all at once", "-r-L-sR-j-l-Rw-Ls-R-l-", G_CITY, G_CITY, &NEON, &NEON, P_SKYLINE, WHO_(town), 2, 20 },
    { "LIGHTHOUSE POINT", "And there's the sun", "-^-l-R-vj-L-s^-R-wl-L-", G_GRASS, G_SEA, &NIGHT, &DAWN, P_HILLS, WHO_(shore), 1, 15 },
    { "THE ICE ROAD", "Stars above, stars below", "-R-^-Ls-j-R-w^-L-jr-R-", G_SNOW, G_SNOW, &FROST, &FROST, P_HILLS, WHO_(snowy), 4, 12 },
};
static const uint8_t after[PLACES][2] = { { 1, 2 }, { 3, 4 }, { 4, 5 }, { 6, 7 }, { 6, 8 }, { 7, 8 }, { 9, 10 }, { 9, 10 }, { 10, 11 }, { 0, 0 }, { 0, 0 }, { 0, 0 } };

static void travel(const struct place *p)
{
    int a;
    for (const char *w = p->way; *w; w++) {
        a = segs;
        switch (*w) {
        case '-': lay(90 + roll(50), 0, roll(3) * 300 - 300); break;
        case 'r': lay(170, 20, 500); break;
        case 'l': lay(170, -20, -500); break;
        case 'R': lay(170, 38, -700), sharp(a + 15, a + 150, 38); break;
        case 'L': lay(170, -38, 700), sharp(a + 15, a + 150, -38); break;
        case 's': lay(110, 26, 500), lay(110, -28, -500), lay(90, 20, 0); break;
        case '^': lay(120, 8, 2600), lay(150, -10, -2400); break;
        case 'j': lay(100, 0, 2600), lay(110, 0, -3000); break;
        case 'w': lay(50, 0, 700), lay(50, 0, -700), lay(50, 0, 900), lay(60, 0, -900); break;
        case 'v': lay(150, 0, 0), village(a + 6, 6); break;
        }
    }
}
static void tins(int from, int to)              /* in threes and fives, a little over from one another */
{
    for (int at = from; at < to; at += 170 + roll(120)) {
        int x = roll(3) * 130 - 130, n = 3 + roll(2) * 2, on = (roll(3) - 1) * 24;
        for (int k = 0; k < n; k++)
            put_thing(at + k * 9, MAX(-170, MIN(170, x + on * k)), P_TIN, false, 2, false);
    }
}
/* Lay one place at the end of what there is: `first` has the start line, `last` the end */
static int lay_place(int i, bool first, bool last, bool clock)
{
    const struct place *p = &places[i];
    int a = segs, mid = lay_mid;
    lay_left = p->left, lay_right = p->right;
    if (first)
        lay(120, 0, 0), put_thing(a + 36, 0, P_START, false, 0, false), row(a + 8, a + 110, 30, 345, P_WALL, false, 0, true);
    else
        lay(110, 0, 0), put_thing(a + 60, 0, P_CHECK, false, 1, false);
    int b = segs;
    travel(p);
    int e = segs;
    if (last) {
        lay(480, 0, 0), put_thing(segs - 340, 0, P_GOAL, false, 1, false);
    } else {                                    /* two roads */
        for (int n = 0; n < FORK; n++) {
            int t = n * 1024 / FORK, s = (int)((int64_t)PART * t * t / 1024 * (3072 - 2 * t) / (1024 * 1024));
            lay_mid = mid - s;
            lay(1, 0, 0);
            road[segs - 1].twin = 2 * s;
        }
        put_thing(e + 60, -330, P_SIGNPOST, true, 1, true), put_thing(e + 60, 330, P_SIGNPOST, false, 1, true);
    }
    if (p->who)
        people(b, last ? segs - 20 : segs, p->who, p->n);
    if (p->kind == 2 || p->kind == 3)
        row(a + 12, segs, 40, -320, P_LAMPPOST, true, 2, true), row(a + 32, segs, 40, 320, P_LAMPPOST, false, 2, true);
    if (p->kind == 3)
        row(a, segs, 11, -450, P_WALL, false, 1, true), row(a, segs, 11, 450, P_WALL, false, 1, true);
    if (p->kind == 1) {
        row(b, e, 34, -395, P_POLE, false, 0, true);
        put_thing(b + 700, -760, P_LIGHTHOUSE, false, 2, true), put_thing(e - 300, -720, P_LIGHTHOUSE, true, 2, true);
    }
    if (p->right == G_SEA)
        for (int at = a + 40; at < segs; at += 80 + roll(80))   /* boats, out on the water */
            put_thing(at, 900 + roll(1700), roll(2) ? P_BOAT : P_BOAT2, roll(2), 1, false);
    if (!clock)
        tins(b + 60, e);
    return e;
}
static void others(int from, int to, int n)
{
    static const int16_t pics[4] = { P_BLUE0, P_GREEN0, P_VAN0, P_BLUE0 };
    for (int i = 1; i <= n && i < MOST_CAR; i++) {
        struct car *c = &cars[i];
        *c = (struct car){ (from + i * (to - from) / n + roll(30)) * SEG, 0, pics[roll(4)], (int16_t)(120 + roll(70)), (uint8_t)roll(3), 0, 0, roll(2) != 0 };
        c->x = (int16_t)((c->lane - 1) * HALF * 2 / 3);
    }
    ncars = MIN(n + 1, MOST_CAR);
}
