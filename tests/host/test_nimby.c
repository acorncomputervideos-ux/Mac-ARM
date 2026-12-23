/*
 * Nimby's city on a PC: a mayor who follows simple rules builds towns on
 * every sort of land, which must grow and pay their way; careless ones do
 * worse; a mayor who clicks at random does no harm; files there and back.
 *   test_nimby [-v | YEARS] [SAVE.nim]
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define ABS(a) ((a) < 0 ? -(a) : (a))
#pragma GCC diagnostic ignored "-Wunused-function"
#include "apps/nimby/city.h"

static int checks, bad;
#define CHECK(c, ...) do { checks++; if (!(c)) { if (bad++ < 30) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); puts(""); } } } while (0)
static struct city c, d;
static uint8_t file[C_FILE], file2[C_FILE];

static void sound(const struct city *t, const char *when)       /* every square makes sense */
{
    for (int y = 0; y < CN; y++)
        for (int x = 0; x < CN; x++) {
            int k = t->kind[y][x], l = t->lvl[y][x], p = t->part[y][x], ax = x - (p & 3), ay = y - (p >> 2);
            CHECK(k < KINDS && c_in(ax, ay) && t->kind[ay][ax] == k && t->lvl[ay][ax] == l && !t->part[ay][ax], "%s: %d %d: kind %d part %d", when, x, y, k, p);
            CHECK((p & 3) < c_size(k, l) && (p >> 2) < c_size(k, l), "%s: %d %d inside", when, x, y);
            CHECK(l <= (c_zone(k) ? 4 : k == K_FLAME ? 20 : 0), "%s: level %d of %d", when, l, k);
            for (int j = 0; !p && j < c_size(k, l); j++)
                for (int i = 0; i < c_size(k, l); i++)
                    CHECK(c_in(x + i, y + j) && t->kind[y + j][x + i] == k && t->part[y + j][x + i] == i + 4 * j, "%s: whole", when);
        }
}
static bool dry(int x, int y, int w, int h)
{
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            if (!c_in(x + i, y + j) || c.kind[y + j][x + i] == K_WATER)
                return false;
    return true;
}
static void spare(int tool, int near_x, int near_y)             /* a big building at the edge of what there is */
{
    int bx = -1, by = -1, best = 1 << 20, why, n = c_size(c_tools[tool].kind, 0);
    for (int y = 0; y < CN; y++)
        for (int x = 0; x < CN; x++) {
            int far_ = ABS(x - near_x) + ABS(y - near_y);
            c_price(&c, tool, x, y, &why);
            bool by_road = false, joined = false;
            for (int i = -1; !why && i <= n; i++)
                for (int j = -1; j <= n; j++)
                    if (c_in(x + i, y + j))
                        by_road |= c_road(c.kind[y + j][x + i]), joined |= (i == -1 || i == n) != (j == -1 || j == n) && c_wired(c.kind[y + j][x + i]);
            if (!why && by_road && joined && far_ < best)
                best = far_, bx = x, by = y;
        }
    if (bx >= 0)
        c_build(&c, tool, bx, by);
}
/* Blocks of 7 by 7: a road round, homes, shops or works inside, a line of power through. */
static bool mix;                        /* blocks of all sorts, for the town that comes with it */
static int block(int bx, int by, int tool)
{
    if (!dry(bx, by, 8, 8))
        return -1;
    if (c.count[K_HOME] && c.kind[by + 4][bx] != K_ROADWIRE && c.kind[by + 4][bx + 7] != K_ROADWIRE && c.kind[by][bx + 4] != K_ROADWIRE && c.kind[by + 7][bx + 4] != K_ROADWIRE)
        return -1;                      /* nothing to join it to */
    for (int i = 0; i < 8; i++)
        c_build(&c, T_ROAD, bx + i, by), c_build(&c, T_ROAD, bx + i, by + 7), c_build(&c, T_ROAD, bx, by + i), c_build(&c, T_ROAD, bx + 7, by + i);
    for (int y = 1; y < 7; y++)
        for (int x = 1; x < 7; x++)
            if (mix && (c.kind[by + y][bx + x] == K_TREES ? (x * 5 + y * 3 + bx) % 4 : (x * 7 + y * 3 + by) % 13 == 0) && x != 4 && y != 4)
                continue;
            else if (mix && (x * 3 + y * 5 + bx + by) % 17 == 0)
                c_build(&c, T_PARK, bx + x, by + y);
            else if (mix && tool == T_HOME && y == 6)
                c_build(&c, T_SHOP, bx + x, by + y);
            else if (mix && tool == T_SHOP && y < 3)
                c_build(&c, T_HOME, bx + x, by + y);
            else if (tool == T_HOME && x == 3 && y == 3)
                c_build(&c, T_PARK, bx + x, by + y);
            else
                c_build(&c, tool, bx + x, by + y);
    for (int i = 0; i < 8; i += 7)
        c_build(&c, T_WIRE, bx + i, by + 4), c_build(&c, T_WIRE, bx + 4, by + i);
    return 0;
}
static void mayor(int years, int land, uint32_t seed, int hard, int careless, bool talk)
{
    static const int8_t plan[] = { T_WORK, T_HOME, T_SHOP, T_HOME, T_HOME, T_WORK, T_SHOP, T_HOME, T_WORK, T_HOME, T_SHOP, T_HOME };
    c_new(&c, seed, land, hard);
    int sx = 0, sy = 0, best = -1;
    for (int y = 0; y < CN - 16; y += 1)        /* the dry middle */
        for (int x = 0; x < CN - 16; x += 1) {
            int n = 0;
            for (int j = -3; j < 4; j++)
                for (int i = -3; i < 4; i++)
                    n += dry(x + i * 7, y + j * 7, 8, 8);
            if (dry(x, y, 11, 8) && n * 100 - ABS(x - 28) - ABS(y - 28) > best)
                best = n * 100 - ABS(x - 28) - ABS(y - 28), sx = x, sy = y;
        }
    int16_t had[200][3];
    int blocks = 0, turn = 0, x = 0, y = 0, dx = 1, dy = 0, leg = 1, gone = 0;
    for (int m = 0; m < years * 12; m++) {
        if (m == 0) {
            c_build(&c, T_COAL, sx + 8, sy + 2);
            block(sx, sy, T_HOME);
            c_build(&c, T_WIRE, sx + 7, sy + 3);
        }
        int cap = c.supply * 4 / 5;
        if (c.money > 3300 && c.need > cap && !careless)
            spare(T_COAL, 0, 0);
        else if (c.money > 1500 && c.people > 500 && c.count[K_FIRE] < 1 + c.people / 5000)
            spare(T_FIRE, sx + 4, sy + 4);
        else if (c.money > 1500 && c.mean_crime > 25 && !careless && c.count[K_POLICE] < 1 + c.people / 2500)
            spare(T_POLICE, sx + 4, sy + 4);
        else if (c.money > 1700 && c.people > 800 && c.count[K_SCHOOL] < 1 + c.people / 4000)
            spare(T_SCHOOL, sx + 4, sy + 4);
        else if (c.money > 4500 && c.people > 8000 && !c.count[K_STADIUM])
            spare(T_STADIUM, 60, 60);
        else if (c.gifts & 1 && !c.count[K_HALL])
            spare(T_HALL, sx + 4, sy + 4);
        else if (c.money > 1500 && m % 2 == 0 && turn < 200) {          /* another block, going round in a square spiral */
            int want = plan[blocks % (int)sizeof plan];
            x += dx, y += dy;
            if (++gone == leg) {
                int t = dx;
                dx = -dy, dy = t, gone = 0;
                leg += dy == 0;
            }
            turn++;
            int top = 0;
            for (int i = 1; i < 3; i++)
                top = c.demand[i] > c.demand[top] ? i : top;
            if (c.demand[top] > 20) {
                want = T_HOME + top;
                if (!block(sx + x * 7, sy + y * 7, want) && blocks < 200)
                    had[blocks][0] = (int16_t)(sx + x * 7), had[blocks][1] = (int16_t)(sy + y * 7), had[blocks++][2] = (int16_t)want;
            }
        }
        for (int i = 0; i < blocks && m % 6 == 5 && c.money > 1000 && !careless; i++)    /* mending */
            block(had[i][0], had[i][1], had[i][2]);
        if (careless)
            c.tax = 16;
        for (int i = 0; i < 16; i++)
            c_step(&c);
        for (int i = 0; i < 10; i++)
            c_act(&c);
        if (talk && m % 60 == 59)
            printf("  %d: %d people, %d+%d jobs, money %d, a year %d-%d, demand %d %d %d, power %d/%d dark %d, smoke %d crime %d value %d jams %d happy %d: %s\n", 1950 + m / 12 + 1, c.people,
                   c.shop_jobs, c.work_jobs, c.money, c.income, c.income - c_year(&c), c.demand[0], c.demand[1], c.demand[2], c.need, c.supply, c.dark,
                   c.mean_smoke, c.mean_crime, c.mean_value, c.jams, c.happy, c_news[c.news[0]]);
    }
}
int main(int argc, char **argv)
{
    bool talk = argc > 1 && !strcmp(argv[1], "-v");
    if (argc > 1 && argv[argc - 1][0] != '-') {
        mix = true;
        mayor(argc > 2 && atoi(argv[1]) ? atoi(argv[1]) : 19, L_COAST, 12, 0, 0, talk);
        strcpy(c.name, "Edwinton");
        c.money = MAX(c.money, 9000);
        c.act.kind = 0;
        FILE *f = fopen(argv[argc - 1], "wb");
        fwrite(file, 1, (size_t)c_save(&c, file), f), fclose(f);
        return 0;
    }
    for (int land = 0; land < LANDS; land++) {
        int dry_n = 0, trees = 0;
        for (uint32_t seed = 1; seed < 40; seed++) {
            c_new(&c, seed * 77, land, 0);
            for (int i = 0; i < CN * CN; i++)
                dry_n += c.kind[i / CN][i % CN] != K_WATER, trees += c.kind[i / CN][i % CN] == K_TREES;
            sound(&c, "new land");
        }
        dry_n = dry_n * 100 / (39 * CN * CN), trees = trees * 100 / (39 * CN * CN);
        CHECK(dry_n > 40 && dry_n < 96 && trees > 5 && trees < 45, "%s: %d%% dry, %d%% trees", c_lands[land], dry_n, trees);
        for (int hard = 0; hard < 3; hard++) {
            if (talk)
                printf("%s, %d\n", c_lands[land], hard);
            mayor(40, land, 5 + (uint32_t)land * 31, hard, 0, talk);
            sound(&c, "a town");
            CHECK(c.people > 2500, "%s %d: %d people after 40 years", c_lands[land], hard, c.people);
            CHECK(c.money > -2000, "%s %d: money %d", c_lands[land], hard, c.money);
        }
    }
    mayor(40, L_COAST, 12, 0, 0, false);
    int good = c.people, happy = c.happy;
    mayor(40, L_COAST, 12, 0, 1, talk);
    CHECK(c.people * 3 < good * 2 && c.happy < happy, "with high rates and no police: %d people, not %d; %d happy, not %d", c.people, good, c.happy, happy);
    /* nobody comes without power, or without a road */
    for (int without = 0; without < 3; without++) {
        c_new(&c, 9, L_RIVER, 0);
        memset(c.kind, K_GRASS, sizeof c.kind);
        if (without != 1)
            c_build(&c, T_COAL, 10, 10);
        for (int i = 0; i < 12; i++) {
            c_build(&c, T_HOME, 13 + i, 12), c_build(&c, T_WORK, 13 + i, 11);
            if (without != 2)
                c_build(&c, T_ROAD, 13 + i, 13);
        }
        for (int i = 0; i < 16 * 36; i++)
            c_step(&c);
        CHECK(without ? c.people == 0 : c.people > 40, "without %s: %d people", without == 1 ? "power" : without ? "a road" : "nothing", c.people);
    }
    /* a power station feeds only so many */
    c_new(&c, 9, L_RIVER, 0);
    memset(c.kind, K_GRASS, sizeof c.kind), c.money = 1000000;
    c_build(&c, T_WIND, 0, 0);
    for (int i = 1; i < 60; i++)
        c_put(&c, K_HOME, i, 0, 3);
    c_electricity(&c);
    int lit = 0;
    for (int i = 1; i < 60; i++)
        lit += c.power[0][i];
    CHECK(lit == WIND_POWER / c_uses[3] && c.power[0][1] && !c.power[0][59] && c.dark == 59 - lit, "a windmill lights %d", lit);
    /* fire: with a station near, less is lost */
    int lost[2] = { 0, 0 };
    for (int with = 0; with < 2; with++)
        for (uint32_t s = 1; s < 30; s++) {
            c_new(&c, s, L_RIVER, 0);
            memset(c.kind, K_GRASS, sizeof c.kind), c.money = 100000;
            for (int y = 20; y < 40; y++)
                for (int x = 20; x < 40; x++)
                    c_put(&c, K_HOME, x, y, 1);
            if (with)
                c_build(&c, T_FIRE, 41, 30), c_build(&c, T_WIND, 43, 30), c_build(&c, T_ROAD, 41, 32), c_roads(&c), c_electricity(&c);
            c_cover(&c);
            c_wreck(&c, 30, 30, K_FLAME);
            for (int i = 0; i < 200; i++)
                c_burn(&c);
            CHECK(!c.flames, "it goes out");
            for (int y = 20; y < 40; y++)
                for (int x = 20; x < 40; x++)
                    lost[with] += c.kind[y][x] != K_HOME;
        }
    CHECK(lost[0] > 5 * 29 && lost[1] * 2 < lost[0], "houses lost: %d, or %d with a fire station", lost[0] / 29, lost[1] / 29);
    /* the visitors */
    for (int kind = 1; kind < 3; kind++) {
        mayor(20, L_COAST, 12, 0, 0, false);
        c.act.kind = 0;
        d = c;
        c_let_loose(&c, kind);
        int n = 0, hurt = 0;
        while (c.act.kind && n < 5000) {
            c_act(&c), n++;
            CHECK(!c.act.kind || (c.act.x >= 0 && c.act.x < CN * 256 && c.act.y >= 0 && c.act.y < CN * 256), "on the map");
        }
        for (int i = 0; i < CN * CN; i++)
            hurt += d.kind[i / CN][i % CN] != c.kind[i / CN][i % CN];
        CHECK(n < 3000 && hurt > 3 && hurt < 400, "visitor %d: %d squares in %d ticks", kind, hurt, n);
        sound(&c, "after a visit");
    }
    /* anybody clicking anywhere */
    srand(3);
    for (int round = 0; round < 12; round++) {
        c_new(&c, (uint32_t)rand(), round % LANDS, round % 3);
        c.money = 5000000, c.gifts = 3;
        for (int i = 0; i < 9000; i++) {
            int why, tool = rand() % (TOOLS - 1) + 1, x = rand() % (CN + 4) - 2, y = rand() % (CN + 4) - 2;
            if (rand() % 3)
                tool = T_ROAD + rand() % 6;
            int32_t was = c.money;
            int cost = c_price(&c, tool, x, y, &why), did = c_build(&c, tool, x, y);
            CHECK(did == why && was - c.money == (did ? 0 : cost), "tool %d: said %d for %d, did %d for %d", tool, why, cost, did, was - c.money);
            if (rand() % 6 == 0)
                c_step(&c);
            if (rand() % 900 == 0)
                c_let_loose(&c, 1 + rand() % 2);
            c_act(&c);
        }
        sound(&c, "after anybody");
        /* there and back */
        CHECK(c_save(&c, file) == C_FILE && c_load(&d, file, C_FILE), "a file");
        CHECK(!memcmp(c.kind, d.kind, sizeof c.kind + sizeof c.lvl + sizeof c.var + sizeof c.part) && c.money == d.money && c.month == d.month && !memcmp(c.past, d.past, sizeof c.past), "the same");
        CHECK(c_save(&d, file2) == C_FILE && !memcmp(file, file2, C_FILE), "and again");
        for (int i = 0; i < 60; i++) {
            memcpy(file2, file, C_FILE);
            for (int j = 0; j < 1 + i * 20; j++)
                file2[8 + rand() % (C_FILE - 8)] = (uint8_t)rand();
            CHECK(c_load(&d, file2, C_FILE), "damaged");
            sound(&d, "damaged");
            for (int j = 0; j < 40; j++)
                c_step(&d);
            sound(&d, "damaged, lived in");
        }
        CHECK(!c_load(&d, file, C_FILE - 1) && !c_load(&d, file + 1, C_FILE), "not a city");
    }
    printf("nimby: %d checks, %d failed\n", checks, bad);
    return bad != 0;
}
