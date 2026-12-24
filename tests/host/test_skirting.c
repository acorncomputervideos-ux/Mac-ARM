/*
 * Skirting Board Grand Prix, driven by a machine: every track, at every
 * speed, with nobody left behind; the way round is all there; and what a
 * parcel, a puddle, a paw or the edge of the table does to a car.
 *
 *     test_skirting DIR FIRST LAST     DIR has track1.bin to track8.bin
 *     test_skirting DIR ART.bin [OUT]  every screen drawn (OUT: and kept)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "apps/skirting/game.h"
#include "src/media/inflate.c"

static int checks, failed;
#define CHECK(c, ...) do { checks++; if (!(c)) { failed++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static struct track T;
static uint8_t *file, *both;
static uint32_t len;

static void load(const char *dir, int n)
{
    char name[300];
    snprintf(name, sizeof name, "%s/track%d.bin", dir, n);
    FILE *f = fopen(name, "rb");
    file = malloc(1 << 21), len = (uint32_t)fread(file, 1, 1 << 21, f);
    fclose(f);
    uint32_t packed = 0;
    CHECK(!track_open(&T, file, 500, &packed) && !track_open(&T, file, len - 1, &packed), "a file cut short is refused");
    const uint8_t *z = track_open(&T, file, len, &packed);
    CHECK(z, "%s opens", name);
    size_t want = (size_t)(T.w * T.h * 2);
    both = malloc(want);
    CHECK(inflate_zlib(z, packed, both, want) == (int64_t)want, "and unpacks");
    T.px = both, T.surf = both + T.w * T.h;
}
static void nearest(struct car *c)
{
    int best = 1 << 30;
    for (int k = 0; k < T.n; k++) {
        int dx = T.way[k].x - (c->x >> 8), dy = T.way[k].y - (c->y >> 8);
        if (dx * dx + dy * dy < best)
            best = dx * dx + dy * dy, c->at = (int16_t)k;
    }
}
static struct car *alone(struct race *r, int at)                /* one car, a person's, on the road at `at` */
{
    int who[1] = { 6 };
    race_begin(r, &T, who, 1, 1, LAPS, 1, 9);
    r->time = 0;
    car_put(r, &r->car[0], at, 0);
    r->car[0].went = r->car[0].at;
    return &r->car[0];
}

static void the_way(void)
{
    CHECK(T.n > 400 && T.parcels > 3 && T.moves > 0, "enough of everything");
    int seen[10] = { 0 };
    for (int i = 0; i < T.w * T.h; i++) {
        if (T.surf[i] > WALL) { CHECK(0, "what is %d?", T.surf[i]); break; }
        seen[T.surf[i]]++;
    }
    CHECK(seen[ROAD] > 100000 && seen[BOOST] > 500 && seen[JUMP] > 400 && seen[WALL] > 1000 && seen[JAM] > 300, "all kinds of ground");
    for (int i = 0; i < T.n; i++) {
        const struct way *p = way_at(&T, i), *q = way_at(&T, i + 1);
        int d = (p->x - q->x) * (p->x - q->x) + (p->y - q->y) * (p->y - q->y), l = p->u * p->u + p->v * p->v;
        CHECK(d > 25 && d < 130 && l > 64000 && l < 67000, "point %d: %d on, %d long", i, d, l);
        for (int s = -(T.half - 9); s <= T.half - 9; s += 3) {
            int u = under(&T, p->x - p->v * s / 256, p->y + p->u * s / 256);
            CHECK(u != VOID && u != WALL, "%s (%d, %d), %d across: %s", T.name, p->x, p->y, s, u == VOID ? "a hole" : "something in the way");
        }
    }
    for (int i = 0; i < T.parcels; i++) {
        int best = 1 << 30;
        for (int k = 0; k < T.n; k++) {
            int dx = T.way[k].x - T.parcel[i][0], dy = T.way[k].y - T.parcel[i][1];
            best = dx * dx + dy * dy < best ? dx * dx + dy * dy : best;
        }
        CHECK(best < (T.half - 4) * (T.half - 4), "%s: parcel %d is on the road (%d off)", T.name, i, root((uint32_t)best));
    }
}
static void races(void)
{
    printf("  ");
    for (int skill = 0; skill < 3; skill++)
        for (int seed = 0; seed < 5; seed++) {
            struct race r;
            int who[CARS], falls = 0, spins = 0, hops = 0, parcels = 0, uses = 0, first = 0, last = 0, fast = 1 << 30, orders = 0;
            for (int i = 0; i < CARS; i++)
                who[i] = (i + seed * 3) % DRIVERS;
            race_begin(&r, &T, who, CARS, 0, LAPS, skill, 77u + (uint32_t)seed * 991u);
            for (int k = 0; k < 60 * 240 && r.finished < CARS; k++) {
                race_step(&r, 0);
                int seen = 0;
                for (int i = 0; i < CARS; i++) {
                    struct car *c = &r.car[i];
                    seen |= 1 << c->place;
                    falls += !!(r.ev[i] & E_FALL), spins += !!(r.ev[i] & E_SPIN), hops += !!(r.ev[i] & E_HOP), parcels += !!(r.ev[i] & E_PARCEL), uses += !!(r.ev[i] & E_USE);
                    if (c->x < 0 || c->y < 0 || c->x >> 8 >= T.w || c->y >> 8 >= T.h) { CHECK(0, "off the world"); return; }
                }
                orders += seen != (1 << CARS) - 1;
            }
            CHECK(!orders, "always one in each place");
            CHECK(r.finished == CARS, "track, skill %d, seed %d: %d of %d finished", skill, seed, r.finished, CARS);
            for (int i = 0; i < CARS; i++) {
                struct car *c = &r.car[i];
                first = !first || c->done < first ? c->done : first, last = c->done > last ? c->done : last, fast = c->best && c->best < fast ? c->best : fast;
                CHECK(c->lap >= LAPS && c->went >= LAPS * T.n - 12, "all the way: car %d at %d (%d, %d), lap %d, on %d, stuck %d", i, c->at, c->x >> 8, c->y >> 8, c->lap, under(&T, c->x >> 8, c->y >> 8), c->stuck);
            }
            CHECK(last < first * 3 / 2, "nobody hopeless: %d and %d", first / 60, last / 60);
            CHECK(falls < 30 && parcels > 5 && uses > 3 && hops > 3, "%d falls, %d parcels, %d used, %d hops", falls, parcels, uses, hops);
            if (!seed)
                printf("skill %d: %d-%d s, lap %d.%d s, %d falls %d spins;  ", skill, first / 60, last / 60, fast / 60, fast % 60 / 6, falls, spins);
        }
    printf("\n");
}
static void things(void)
{
    struct race r;
    int go = IN_GO, none = 0;
    struct car *c = alone(&r, 10);
    for (int i = 0; i < 90; i++)
        race_step(&r, &none);
    CHECK(c->vx == 0 && c->vy == 0 && c->went == c->at, "nobody touches it, it stays");
    for (int i = 0; i < 45; i++)
        race_step(&r, &go);
    int f = root((uint32_t)(c->vx * c->vx + c->vy * c->vy));
    CHECK(f > 300 && f < 1100, "off it goes: %d", f);
    /* over the edge, and back again on the road */
    int hole = -1;
    for (int i = 0; i < T.w * T.h && hole < 0; i += 7)
        if (T.surf[i] == VOID)
            hole = i;
    if (T.place != BEDROOM)
        CHECK(hole >= 0, "somewhere to fall");
    if (hole >= 0) {
        c = alone(&r, 50);
        c->x = hole % T.w * 256, c->y = hole / T.w * 256;
        race_step(&r, &none);
        CHECK(r.ev[0] & E_FALL && c->lost, "down it goes");
        for (int i = 0; i < 61; i++)
            race_step(&r, &none);
        int u = under(&T, c->x >> 8, c->y >> 8);
        CHECK(!c->lost && u != VOID && u != WALL && c->blink, "and back");
    }
    /* every kind of ground does what it should */
    int seen[10] = { 0 };
    for (int i = 0; i < T.w * T.h; i++) {
        int s = T.surf[i];
        if (seen[s] || (s != BOOST && s != JUMP && s != JAM && s != SLICK && s != WET))
            continue;
        seen[s] = 1;
        c = alone(&r, 0);
        c->x = i % T.w * 256, c->y = i / T.w * 256;
        nearest(c), c->went = c->at;
        const struct way *p = way_at(&T, c->at);
        c->ang = (uint16_t)toward(p->u, p->v), c->vx = p->u * 2, c->vy = p->v * 2;
        race_step(&r, &go);
        CHECK(s != BOOST || (r.ev[0] & E_BOOST && c->boost), "an arrow is a push");
        CHECK(s != JUMP || (r.ev[0] & E_HOP && c->vz > 0), "a ramp is a jump");
        CHECK((s != JAM && s != SLICK && s != WET) || (r.ev[0] & E_SPLAT && c->wet), "splat");
        for (int k = 0; s == JUMP && k < 200 && c->z; k++)
            race_step(&r, &none);
        CHECK(!c->z, "down again");
    }
    /* parcels: each thing works */
    for (int k = T_SUGAR; k < THINGS; k++) {
        int who[2] = { 0, 1 }, in[2] = { IN_USE, 0 };
        race_begin(&r, &T, who, 2, 2, LAPS, 1, 5);
        r.time = 0;
        int at = 20;
        car_put(&r, &r.car[0], at, 0), car_put(&r, &r.car[1], k == T_BAND ? at + 6 : at - 6, 0);
        r.car[0].thing = (int16_t)k;
        race_step(&r, in);
        CHECK(!r.car[0].thing && r.ev[0] & E_USE, "used");
        CHECK(k != T_SUGAR || r.car[0].boost, "sugar");
        CHECK(k != T_SPRING || r.car[0].z, "spring");
        int hit = 0;
        in[0] = 0, in[1] = k == T_MARBLES ? IN_GO : 0;
        for (int i = 0; i < 90; i++) {
            race_step(&r, in);
            hit |= r.ev[1] & E_SPIN;
        }
        CHECK((k != T_BAND && k != T_MARBLES) || hit, "thing %d gets the other one", k);
    }
    /* whatever moves can be met, and does what it does */
    for (int k = 0; k < T.moves; k++) {
        c = alone(&r, 0);
        int met = 0;
        for (int i = 0; i < T.move[k].every + 200 && !met; i++) {
            struct where w = mover_at(&T.move[k], r.time + 1);
            c->lost = 0, c->z = 0, c->spin = 0, c->vx = c->vy = 0, c->x = w.x * 256 + 900, c->y = w.y * 256;
            if (w.x < 20 || w.y < 20 || w.x > T.w - 20 || w.y > T.h - 20 || under(&T, w.x, w.y) == VOID)
                c->x = T.way[0].x * 256, c->y = T.way[0].y * 256;
            nearest(c);
            race_step(&r, &none);
            met = !!(r.ev[0] & (E_SPIN | E_BUMP));
        }
        CHECK(met, "%s: mover %d (%d) hits", T.name, k, T.move[k].kind);
    }
    /* somebody leaning on the keyboard, with friends: nothing goes wrong */
    uint32_t seed = 3;
    int who[CARS] = { 0, 1, 2, 3, 4, 5 }, in[2] = { 0, 0 };
    race_begin(&r, &T, who, CARS, 2, LAPS, 2, 5);
    for (int i = 0; i < 60 * 120; i++) {
        if (i % 9 == 0)
            seed = seed * 1664525u + 1013904223u, in[0] = (int)(seed >> 20 & 31), in[1] = (int)(seed >> 11 & 31) | IN_GO;
        race_step(&r, in);
        for (int k = 0; k < CARS; k++)
            if (r.car[k].x < 0 || r.car[k].y < 0 || r.car[k].x >> 8 >= T.w || r.car[k].y >> 8 >= T.h || r.car[k].at < 0 || r.car[k].at >= T.n) { CHECK(0, "car %d is lost", k); return; }
    }
    CHECK(r.finished >= 4, "the others get home: %d", r.finished);
}
/* ---- the screens ---- */
static int sounds, kept, music, revs;
static const char *dir;
static void play_sound(int id) { sounds++; CHECK(id >= SO_BUMP && id <= SO_BACK, "sound %d", id); }
static void play_music(int id) { music = id; CHECK(id >= 0 && id <= MU_CUP, "music %d", id); }
static void engine(int p, int hz, int loud) { revs += loud > 0; CHECK(p >= 0 && p < 2 && hz >= 0 && hz < 500 && loud < 128, "engine %d %d %d", p, hz, loud); }
static void keep(void) { kept++; }
static bool track_load(int i)
{
    free(file), free(both);
    load(dir, i + 1);
    G2.t = T;
    return true;
}
static void picture(const char *out, const char *name)
{
    game_draw();
    CHECK(clip_x1 <= SW && clip_y1 <= SH, "inside the lines");
    if (!out)
        return;
    char f[300];
    snprintf(f, sizeof f, "%s/%s.ppm", out, name);
    FILE *h = fopen(f, "wb");
    fprintf(h, "P6 %d %d 255\n", SW, SH);
    for (int i = 0; i < SW * SH; i++)
        fputc((int)(scr[i / SW][i % SW] >> 16 & 255), h), fputc((int)(scr[i / SW][i % SW] >> 8 & 255), h), fputc((int)(scr[i / SW][i % SW] & 255), h);
    fclose(h);
}
static void wait(int n, int l, int r)                   /* and look every now and then */
{
    for (int i = 0; i < n; i++) {
        game_step(l, r);
        if (i % 6 == 0)
            game_draw();
    }
}
static void press(int l, int r) { wait(12, 0, 0), wait(1, l, r), wait(1, 0, 0); }
static void autopilot(int n, bool until)                /* a player who drives as the others do */
{
    for (int i = 0; i < n && !(until && G2.screen != S_RACE); i++) {
        int in[2] = { 0, 0 };
        for (int p = 0; p < G2.players; p++)
            if (G2.r.time > 0 && !G2.r.car[p].done)
                in[p] = drive(&G2.r, &G2.r.car[p], p);
        game_step(in[0], in[1]);
        if (i % 9 == 0)
            game_draw();
    }
}
static void screens(const char *art, const char *out)
{
    static uint8_t a[1 << 22];
    FILE *h = fopen(art, "rb");
    uint32_t n = (uint32_t)fread(a, 1, sizeof a, h);
    fclose(h);
    CHECK(art_open(a, n), "the pictures open");
    prefs.who[0] = 7, prefs.who[1] = 7, prefs.skill = 1;
    to_title(), wait(400, 0, 0);
    CHECK(G2.screen == S_TITLE && music == MU_TITLE, "the title"); picture(out, "0title");
    press(IN_BACK, 0), press(IN_BACK, 0), press(IN_BACK, 0);
    CHECK(G2.pick == M_TWO, "down to the last");
    press(IN_USE, 0);
    CHECK(G2.screen == S_WHO && G2.players == 2 && prefs.who[0] != prefs.who[1], "two of them, and not the same"); wait(20, 0, 0), picture(out, "1who2");
    press(IN_L, 0);
    CHECK(prefs.who[0] == 6, "one along");
    press(0, IN_USE);
    CHECK(G2.ready[1] && !G2.ready[0] && G2.screen == S_WHO, "only one is ready");
    press(32, 0);
    CHECK(G2.screen == S_WHERE, "both are");
    wait(20, 0, 0), press(IN_R, 0), picture(out, "2where");
    press(0, IN_USE);
    CHECK(G2.screen == S_CARD && G2.where == 1, "the second track"); wait(40, 0, 0), picture(out, "3card"), wait(90, 0, 0);
    CHECK(G2.screen == S_RACE, "and they're ready"); autopilot(900, true), picture(out, "4race2");
    game_escape();
    CHECK(G2.paused, "a break"); picture(out, "5break"), wait(9, 0, 0);
    int was = G2.r.time;
    wait(30, 0, 0);
    CHECK(G2.r.time == was, "nothing happens");
    press(0, IN_USE);
    CHECK(!G2.paused, "on again");
    autopilot(60 * 200, true);
    CHECK(G2.screen == S_RESULT && prefs.race[1] && prefs.lap[1], "home"); wait(90, 0, 0), picture(out, "6result");
    press(IN_USE, 0);
    CHECK(G2.screen == S_WHERE, "another?");
    /* a whole cup */
    to_title(), press(IN_USE, 0), wait(20, 0, 0), picture(out, "7who"), press(IN_USE, 0);
    CHECK(G2.mode == M_CUP && G2.screen == S_CARD && G2.where == 0, "the cup");
    for (int k = 0; k < TRACKS; k++) {
        char name[20];
        wait(110, 0, 0);
        CHECK(G2.screen == S_RACE && G2.where == k && music == MU_KITCHEN + k / 2, "race %d", k + 1);
        autopilot(330 + 170 * (k % 4), true), snprintf(name, sizeof name, "8cup%d", k + 1), picture(out, name);
        autopilot(60 * 200, true);
        CHECK(G2.screen == S_RESULT, "and over"); wait(60, 0, 0);
        if (k == 6)
            picture(out, "8result");
        press(IN_USE, 0);
    }
    int sum = 0;
    for (int i = 0; i < CARS; i++)
        sum += G2.points[i];
    CHECK(G2.screen == S_CUP && sum == 28 * TRACKS && music == MU_CUP, "%d points altogether", sum); wait(100, 0, 0), picture(out, "9cup");
    press(IN_USE, 0);
    CHECK(G2.screen == S_TITLE, "home again");
    /* against the clock: the ghost is there from the second lap */
    press(IN_BACK, 0), press(IN_BACK, 0), press(IN_USE, 0), press(IN_USE, 0);
    CHECK(G2.screen == S_WHERE && G2.mode == M_CLOCK, "the clock");
    press(IN_USE, 0), wait(110, 0, 0), autopilot(60 * 45, true);
    CHECK(G2.ghost_n > 200 && G2.r.cars == 1, "a ghost of %d", G2.ghost_n); picture(out, "9clock");
    game_escape(), game_escape();
    CHECK(G2.screen == S_RESULT, "enough"); wait(60, 0, 0), picture(out, "9times");
    CHECK(sounds > 50 && kept > 8 && revs > 1000, "%d sounds, %d kept, %d revs", sounds, kept, revs);
    /* and leaning on everything */
    uint32_t seed = 11;
    for (int i = 0; i < 60 * 120; i++) {
        seed = seed * 1664525u + 1013904223u;
        game_step(i % 5 ? 0 : (int)(seed >> 20 & 63), i % 7 ? 0 : (int)(seed >> 12 & 63));
        if (seed >> 22 == 5)
            game_escape();
        if (i % 11 == 0)
            game_draw();
    }
}
int main(int argc, char **argv)
{
    dir = argv[1];
    if (argc == 2 || strstr(argv[2], ".bin")) {
        screens(argv[2], argc > 3 ? argv[3] : 0);
        printf("skirting, drawn: %d checks, %d failed\n", checks, failed);
        return failed != 0;
    }
    for (int a = -32768; a < 32768; a += 97) {
        int16_t d = (int16_t)(toward(cosine(a) * 4, sine(a) * 4) - a);
        CHECK(d < 450 && d > -450, "angle %d is off by %d", a, d);
    }
    for (int n = atoi(argv[2]); n <= atoi(argv[3]); n++) {
        load(argv[1], n);
        printf("%d %s\n", n, T.name);
        the_way(), races(), things();
        free(file), free(both);
    }
    printf("skirting: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
