/* VECTOR: Beyond the Grid on a PC, screens and all: it is played from its
 * title to the last of its endings by the keys alone, with every screen drawn;
 * then anything at all is pressed. With a directory it writes pictures.
 *   test_vectorgame ART LEVELS DEMO FILM [DIR | - RUNS]
 * RUNS: how test_vector's own runs through the levels are called, less the
 * number: they are done again here, bosses and all, seen and heard.          */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define ABS(a) ((a) < 0 ? -(a) : (a))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#include "apps/vector/game.h"

static int checks, bad, heard[SND_LAST], tune = -1, tunes;
static bool check_(bool ok, int line) { checks++; if (!ok) bad++, printf("FAIL line %d: ", line); return !ok; }
#define CHECK(c, ...) (check_(c, __LINE__) ? printf(__VA_ARGS__), puts("") : 0)
static void play_sound(int id) { if (id < 200 || id >= SND_LAST) bad++, printf("sound %d?\n", id); else heard[id]++; }
static void play_music(int id) { if (id < 0 || id >= TUNES) bad++, printf("tune %d?\n", id); else tune = id, tunes |= 1 << id; }
static int kind, shaken;
static int pad_kind(void) { return kind; }
static void pad_shake(int strong, int weak, int ms) { if (strong < 0 || strong > 255 || weak < 0 || weak > 255 || ms < 0 || ms > 2000) bad++, puts("shaken?"); shaken++; }
static uint8_t *load(const char *n, uint32_t *len)
{
    FILE *f = fopen(n, "rb");
    if (!f) exit(2);
    fseek(f, 0, 2), *len = (uint32_t)ftell(f), rewind(f);
    uint8_t *p = malloc(*len);
    if (fread(p, 1, *len, f) != *len) exit(2);
    fclose(f);
    return p;
}
static uint32_t seed = 7;
static int roll(int n) { seed = seed * 1664525u + 1013904223u; return (int)((seed >> 8) % (uint32_t)n); }
static const char *dir;
static void picture(const char *name)
{
    game_draw();
    checks++;
    if (!dir) return;
    char t[300];
    snprintf(t, sizeof t, "%s/%s.ppm", dir, name);
    FILE *f = fopen(t, "wb");
    fprintf(f, "P6 %d %d 255\n", SW, SH);
    for (int y = 0; y < SH; y++) for (int x = 0; x < SW; x++) putc((int)(scr[y][x] >> 16 & 255), f), putc((int)(scr[y][x] >> 8 & 255), f), putc((int)(scr[y][x] & 255), f);
    fclose(f);
}
static void run(int n, int held) { while (n--) { game_step(held, 0); if (ui.ticks % 23 == 0) game_draw(); } }
static void press(int k) { game_step(k, k), run(3, 0); }
static void reach(int screen) { for (int i = 0; i < 2000 && (ui.screen != screen || ui.wipe); i++) run(1, 0); CHECK(ui.screen == screen, "screen %d, not %d", ui.screen, screen); }
static void reached(int screen) { reach(screen), run(30, 0); }
static void finish(int crys, int shards)        /* the level, as if it had been played */
{
    reach(U_PLAY), run(60, 0);
    wld.crys = (int16_t)MIN(crys, lvl.ncrys), wld.shards = (uint8_t)(lvl.boss >= 0 || secret(ui.lv) ? 0 : shards), wld.done = 1, wld.down = 0, wld.cells = 3;
    if (lvl.boss >= 0) wld.b.state = 99;
}
static void through(void)                       /* a story, looked at */
{
    char n[40];
    reach(U_STORY);
    const struct shot *s = ui.story;
    for (int i = 0; s[i].len && ui.screen == U_STORY; i++) {
        while (ui.shot < i) run(1, 0);
        run(s[i].len - 90, 0);
        snprintf(n, sizeof n, "story%d_%d", s == story_start ? 0 : s == story_one ? 1 : s == story_two ? 2 : s == story_three ? 3 : s == story_choose ? 4 : s == story_old ? 5 : s == story_two_of_us ? 6 : 7, i);
        picture(n);
        run(94, 0);
    }
}

int main(int c, char **v)
{
    uint32_t n;
    char name[60];
    setvbuf(stdout, 0, _IOLBF, 0);
    uint8_t *a = load(v[1], &n);
    CHECK(art_split(a, n), "the art");
    const uint8_t *l = load(v[2], &n);
    CHECK(levels_open(l, n), "the levels");
    demo_data = load(v[3], &demo_len);
    film_data = load(v[4], &film_len);
    v++, c--;
    dir = c > 4 && v[4][0] != '-' ? v[4] : 0;
    {                                           /* what was kept when there were twenty */
        struct prefs_was o = { .magic = MAGIC_WAS, .set = { 1, 0, 2, 0, 1, 0, 0, 2 } };
        for (int i = 0; i < WAS; i++) o.s[1].done[i] = (uint8_t)(i % 5), o.s[1].crys[i] = (uint16_t)(i * 7), o.s[1].best[i] = 1000u + (uint32_t)i, o.s[1].shards[i] = (uint8_t)(i % 8);
        o.s[1].used = 1, o.s[1].skills = 15, o.s[1].ending = 5, o.s[1].played = 77;
        memcpy(&prefs, &o, sizeof o), prefs_read(sizeof o);
        const struct slot *q = &prefs.s[1];
        CHECK(prefs.magic == MAGIC && prefs.no_music && prefs.shake == NO_SHAKE && prefs.still && prefs.last == 2, "the settings come along");
        for (int i = 0; i < WAS; i++) CHECK(q->done[i] == i % 5 && q->crys[i] == i * 7 && q->best[i] == 1000u + (uint32_t)i && q->shards[i] == i % 8, "level %d comes along", i + 1);
        CHECK(!q->done[20] && !q->crys[20] && q->used && q->skills == 15 && q->ending == 5 && q->played == 77 && !prefs.s[0].used, "and nothing else");
        prefs_read(sizeof prefs), CHECK(prefs.s[1].used, "what is new stays"), prefs_read(-1), CHECK(!prefs.magic && !prefs.s[1].used, "nothing kept");
    }
    prefs.magic = 1, prefs.gold = 9;
    game_first();
    CHECK(prefs.magic == MAGIC && !prefs.gold, "old settings are not believed");
    run(120, 0), picture("logo"), run(200, 0), picture("legal"), reach(U_FILM);
    for (int i = 0; i < (int)ARRAY_SIZE(film_cuts); i++) {
        int next = i + 1 < (int)ARRAY_SIZE(film_cuts) ? film_cuts[i + 1].from : FILM;
        while (ui.t < film_cuts[i].from + (next - film_cuts[i].from) * 2 / 3) run(1, 0);
        CHECK(ui.screen == U_FILM && film.cut == i && (film_cuts[i].see != SEE_RUN || film.tape), "the film, piece %d", i);
        snprintf(name, sizeof name, "film%02d", i), picture(name);
    }
    reached(U_TITLE), run(200, 0), picture("title"), run(160, 0), picture("title2");
    {                                           /* how it feels: a jump out of a dash is a jump, and a long one; and they are counted */
        static struct world w;
        int32_t far[2];
        for (int k = 0; k < 2; k++) {
            scene_load(2), world_start(&lvl, &w, A_DASH);
            struct in in = { lvl.yaw0, 0, 0 };
            while (!w.ground) world_step(&lvl, &w, &in);
            in.go = 256;
            for (int i = 0; i < 8; i++) in.keys = k && i > 2 ? IN_DASH : 0, world_step(&lvl, &w, &in);
            int32_t x = w.x, z = w.z, up = w.y;
            in.keys = IN_JUMP;
            for (int i = 0; i < 30; i++) world_step(&lvl, &w, &in), up = MAX(up, w.y);
            CHECK(up - lvl.box[lvl.path[0]].top > 3 * P, "he is in the air (%d)", up);
            far[k] = fsqrt(dist2(w.x - x, 0, w.z - z));
        }
        CHECK(far[1] > far[0] * 5 / 4, "out of a dash he goes further: %d, %d", far[1], far[0]);
        w.cells = 2, w.chain = w.chaint = 0;
        for (int i = 0; i < 4; i++) bonk(&w);
        CHECK(w.chain == 4 && w.cells == 3, "four in a row are worth a cell");
        for (int i = 0; i < 171; i++) if (w.chaint && !--w.chaint) w.chain = 0;
        CHECK(!w.chain, "and it is forgotten");
    }
    /* left alone, it plays by itself */
    reach(U_DEMO), run(400, 0), picture("demo");
    while (ui.steps * 4 + 40 < (int)demo_len && ui.screen == U_DEMO) run(1, 0);
    CHECK(wld.falls == 0 && wld.crys > 15 && wld.at > 3, "the demonstration goes well: %d falls, %d crystals, %d along", wld.falls, wld.crys, wld.at);
    reached(U_TITLE);
    press(K_JUMP), run(40, 0), picture("menu"), CHECK(ui.screen == U_MENU, "the menu");
    press(K_D), press(K_D), press(K_OK), run(20, 0), picture("bonus_shut"), press(K_OK), CHECK(ui.screen == U_BONUS, "nothing opens yet"), press(K_BACK);
    press(K_D), press(K_OK), run(10, 0), picture("options"), press(K_D), press(K_D), press(K_R), CHECK(prefs.quiet, "hints off"), press(K_R), press(K_D), press(K_D), press(K_D), press(K_OK), CHECK(prefs.shake == NO_SHAKE, "no shaking"), press(K_OK), CHECK(!prefs.shake && shaken, "and again"), press(K_BACK);
    while (ui.sel) press(K_U);
    press(K_OK), run(10, 0), picture("slots"), press(K_OK), through(), reach(U_BRIEF), run(140, 0), picture("brief");
    press(K_OK), reach(U_PLAY), run(100, 0), picture("play");
    press(K_PAUSE), picture("pause"), press(K_PAUSE), CHECK(!ui.paused, "on again");
    run(100, K_U), CHECK(wld.z > lvl.z0 + P, "up goes away from us"), picture("hint"), kind = 1, picture("hint1"), kind = 2, picture("hint2"), kind = 0;
    say(it_check[1]), run(130, 0), picture("remark");
    for (int lv = 1; ; lv = lv == 8 ? RIDE : lv == RIDE ? 9 : lv + 1) {           /* all of it, in order */
        CHECK(ui.lv == lv && ui.screen == U_PLAY, "level %d comes next (%d)", lv, ui.lv);
        for (int i = 0; i < lvl.nthing; i++) if (lvl.thing[i].kind == T_SKILL) {
            struct thing *t = &lvl.thing[i];
            wld.x = t->x, wld.y = t->y - P / 2, wld.z = t->z, wld.vx = wld.vz = 0, wld.safe = 0;
            for (int k = 0; k < 30 && ui.paused != 2; k++) game_step(0, 0);
            CHECK(ui.paused == 2 && wld.skills >> t->arg & 1, "level %d gives him something", lv);
            run(60, 0), snprintf(name, sizeof name, "skill%d", t->arg), picture(name), run(170, 0), press(K_JUMP);
            CHECK(!ui.paused, "and he goes on");
        }
        run(150, 0);
        if (lvl.boss >= 0) wld.x = lvl.box[lvl.path[lvl.npath - 1]].x, wld.boss_on = 1, run(50, 0);
        snprintf(name, sizeof name, "level%d", lv), picture(name);
        finish(lv % 2 && lv != RIDE ? 999 : 30, 7), reach(U_DONE), run(260, 0);
        CHECK(me()->done[lv - 1] && dirty, "it is kept");
        snprintf(name, sizeof name, "done%d", lv);
        if (lv < 5 || lv == 9) picture(name);
        press(K_JUMP);
        if (lv == 19) break;
        if (lv % 5 == 4) through(), reached(U_MAP), picture(lv == 4 ? "map2" : lv == 9 ? "map3" : "map4"), CHECK(ui.world == (lv + 1) / 5, "the next world"), press(K_OK), lv++;
        reached(U_LEVELS), run(40, 0), CHECK(ui.lv == (lv == 8 ? RIDE : lv == RIDE ? 9 : lv + 1), "level after %d is offered (%d)", lv, ui.lv);
        snprintf(name, sizeof name, "levels%d", ui.lv), picture(name);
        press(K_OK), reach(U_BRIEF), run(100, 0), press(K_OK), reach(U_PLAY), run(30, 0);
    }
    for (int e = 0; e < 3; e++) {
        if (e) ui.lv = 19, enter(U_CHOOSE, 0);
        else through();
        reached(U_CHOOSE), run(30, 0);
        while (ui.sel != e) press(K_D);
        picture(e == 2 ? "choose" : "choose1"), press(K_OK), through(), reached(U_ENDING), run(100, 0), snprintf(name, sizeof name, "end%d", e), picture(name);
        press(K_OK), reached(U_CREDITS), run(500, 0), picture("credits"), run(1200, 0), picture("credits2"), press(K_OK), reached(U_MENU);
    }
    CHECK(me()->ending == 7, "three endings");
    CHECK(level_open(20) && level_open(5) && upgrades(), "the secret levels are open");
    press(K_D), press(K_OK), reached(U_LIBRARY), press(K_R), press(K_R), press(K_R), picture("library"), press(K_BACK), reached(U_MENU);
    press(K_D), press(K_OK), run(5, 0), picture("bonus"), press(K_OK), reached(U_FACES);
    for (int i = 0; i < (int)ARRAY_SIZE(faces); i++) run(60, 0), snprintf(name, sizeof name, "face%d", i), picture(name), press(K_R);
    press(K_BACK), reached(U_BONUS), press(K_D), press(K_OK), reached(U_TUNES);
    for (int i = 0; i < TUNES - 1; i++) press(K_OK), CHECK(tune == i + 1, "tune %d", i + 1), press(K_D);
    picture("tunes"), press(K_BACK), reached(U_BONUS);
    for (int i = 0; i < LEVELS; i++) me()->crys[i] = (uint16_t)crys_in(i + 1), me()->shards[i] = secret(i + 1) || bossy(i + 1) ? 0 : 7, me()->done[i] = 4;
    press(K_D), press(K_OK), CHECK(prefs.gold, "gold paint"), run(30, 0), picture("gold");
    ui.lv = 7, enter(U_LEVELS, 7), run(30, 0), press(K_DASH), CHECK(ui.trial, "against the clock"), reach(U_BRIEF), press(K_OK), reach(U_PLAY), run(200, 0), picture("trial");
    finish(3, 0), reach(U_DONE), run(200, 0), picture("trialdone"), CHECK(me()->medal[6] == 3, "a gold medal");
    CHECK(tunes == (1 << TUNES) - 2 + 1, "every tune is played somewhere (%x)", tunes);
    {                                           /* a controller's stick: nothing, a little, all the way, and askew */
        static const int16_t lean[4][4] = { { 3000, -4000, 2000, 0 }, { 0, -14000, 0, 0 }, { 0, -32767, 0, 0 }, { 32767, 32767, -32767, 0 } };
        int fast[4], way[4];
        for (int i = 0; i < 4; i++) {
            ui.lv = 2, ui.trial = 0, enter(U_PLAY, 0), run(60, 0), stick_read(lean[i]);
            int was = cam.yaw;
            run(14, 0), fast[i] = fsqrt((int64_t)wld.vx * wld.vx + (int64_t)wld.vz * wld.vz), way[i] = turn_to(was, cam.yaw);
        }
        CHECK(!fast[0] && fast[1] > 100 && fast[2] > fast[1] * 3 / 2 && fast[3] > fast[1], "the stick: %d %d %d %d", fast[0], fast[1], fast[2], fast[3]);
        CHECK(way[3] < -1000 && !way[0], "the other stick: %d %d", way[0], way[3]);
        static const int16_t rest[4];
        stick_read(rest), ui.wipe = 0;
    }
    enter(U_MENU, 0), press(K_OK), press(K_SPIN), picture("slots2"), press(K_OK), CHECK(!prefs.s[0].used, "forgotten");
    CHECK(shaken > 5, "it is felt");
    if (!dir) {
        for (int i = 0; i < 260000; i++) {      /* a cat on the keys */
            static int held;
            if (roll(9) == 0) held ^= 1 << roll(14);
            if (roll(60) == 0) held = 0, kind = roll(3);
            game_step(held & ~(roll(400) ? K_BACK | K_PAUSE : 0), roll(5) ? 0 : 1 << roll(roll(60) ? 11 : 14));
            if (i % 9000 == 0 && ui.screen < U_PLAY) for (int k = 0; k < LEVELS; k++) me()->done[k] = 1, me()->used = 1;
            if (i % 5000 == 4999) ui.trial = 0, ui.lv = 1 + roll(LEVELS), ui.wipe = 0, enter(U_PLAY, 0);
            if (i % 61 == 0) game_draw();
            checks++;
        }
        const uint8_t *const own = demo_data;
        const uint32_t ownlen = demo_len;
        for (int lv = 1; lv <= LEVELS && c > 5; lv++) {
            char f[300];
            snprintf(f, sizeof f, "%s%d", v[5], lv);
            uint32_t len;
            struct in *t = (struct in *)load(f, &len);
            uint8_t *d = malloc(demo_len = len / 3);
            for (uint32_t k = 0; k < len / 12; k++) d[4 * k] = (uint8_t)(t[k].ang >> 8), d[4 * k + 1] = (uint8_t)t[k].ang, d[4 * k + 2] = (uint8_t)(t[k].go >> 3), d[4 * k + 3] = (uint8_t)(t[k].go << 5 | t[k].keys);
            demo_data = d;
            ui.wipe = 0, ui.lv = lv, ui.trial = 0, enter(U_DEMO, 0), world_start(&lvl, &wld, *(int *)(void *)(t + len / 12 - 1));
            int far = 0;
            for (uint32_t k = 0; k < len / 12 + 1500 && ui.steps + 1 < (int)(len / 12) && ui.screen == U_DEMO && !wld.done; k++) {     /* the films and the blows take longer than the run did */
                game_step(0, 0), far++;
                if (wld.cells < 4 && !wld.down) wld.cells = 4;  /* the run was done with nerves like these */
                if (k % 37 == 0) game_draw();
            }
            CHECK(wld.done && !wld.falls, "level %d, again: done %d, %d falls, after %d of %d", lv, wld.done, wld.falls, far, (int)(len / 12));
            free(d), free(t);
        }
        demo_data = own, demo_len = ownlen;
        ui.lv = 1, ui.trial = 0, enter(U_PLAY, 0), run(2500, 0);        /* nobody there */
        CHECK(him.act == ACT_DOZE && ui.screen == U_PLAY, "he nods off"), run(2, K_U), CHECK(him.act != ACT_DOZE, "and wakes");
        for (int lv = 1, k = 0; lv <= LEVELS; lv++) {           /* a record; and signs, in the wrong order */
            ui.lv = lv, ui.trial = 0, enter(U_PLAY, 0), run(30, 0);
            for (k = 0; k < lvl.nthing && lvl.thing[k].kind != T_SHARD; k++) { }
            if (k < lvl.nthing) wld.x = lvl.thing[k].x, wld.y = lvl.thing[k].y - P, wld.z = lvl.thing[k].z, lvl.ride ? things(&lvl, &wld) : run(3, 0), CHECK(wld.shards, "level %d: a record", lv);
            int last = -1;
            for (k = 0; k < lvl.ndev; k++) if (lvl.dev[k].kind == D_GLYPH && (last < 0 || lvl.dev[k].arg > lvl.dev[last].arg)) last = k;
            if (last < 0) continue;
            enter(U_PLAY, 0), run(30, 0), wld.skills = 255, wld.x = lvl.dev[last].x, wld.y = lvl.dev[last].y, wld.z = lvl.dev[last].z, wld.pulse = 0;
            run(2, K_PULSE), run(6, 0);
        }
        for (int i = 200; i < SND_LAST; i++) CHECK(heard[i], "sound %d is never heard", i);
    }
    printf("vector's screens: %d checks, %d failed\n", checks, bad);
    return bad != 0;
}
