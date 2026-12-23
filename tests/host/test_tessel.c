/*
 * Death Keeps Time played to its end by a patient fool, who tries every
 * verb and every thing on everything, in a different order each time; saved
 * and gone on with now and then; everything drawn; damaged games; and
 * things pressed at random. Every room, person and answer is looked at.
 *   test_tessel story.bin art.bin GAMES [FIRST]
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "apps/tessel/voice.h"
static void play_voice(int who, const char *line, int n);
#include "apps/tessel/play.h"

static int sounds, music_now;
static void play_sound(int id) { sounds++; if (id < 0 || id > 11) abort(); }
static void play_music(int id) { music_now = id; if (id < 0 || id > 10) abort(); }

#define CHECK(c, ...) do { if (!(c)) { printf("FAILED %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); exit(1); } } while (0)
/* Every line that is said is spoken: loud enough, not too loud, of a sensible length. */
static int spoken, spoke_by[64];
static void play_voice(int who, const char *line, int n)
{
    static uint8_t out[VOICE_MAX];
    CHECK(who >= 0 && who < (int)(sizeof voices / sizeof voices[0]), "speaker %d has no voice", who);
    CHECK(n > 0 && n <= (int)strlen(line), "a line of %d", n);
    if (spoke_by[who]++ >= 40 && spoken % 50)   /* (a sample of what is said often) */
        { spoken++; return; }
    spoken++;
    int k = voice_say(who, line, n, out, VOICE_MAX), letters = 0;
    int64_t e = 0;
    for (int i = 0; i < n; i++)
        letters += (line[i] | 32) >= 'a' && (line[i] | 32) <= 'z';
    for (int i = 0; i < k; i++)
        e += (out[i] - 128) * (out[i] - 128);
    CHECK(k <= VOICE_MAX, "too long");
    if (letters > 8) {
        CHECK(k > letters * 150, "%d letters in %d samples: %.*s", letters, k, n, line);
        CHECK(e / k > 100 && e / k < 5000, "loudness %d of %d: %.*s", (int)(e / k), who, n, line);
        CHECK(out[k - 1] > 120 && out[k - 1] < 136, "a click at the end");
        for (int i = 1; i < k; i++)
            CHECK(abs(out[i] - out[i - 1]) < 90, "a click at %d of %d, speaker %d", i, k, who);
    }
}
static uint8_t *load(const char *path, uint32_t *n)
{
    FILE *f = fopen(path, "rb");
    CHECK(f, "%s", path);
    fseek(f, 0, SEEK_END);
    *n = (uint32_t)ftell(f);
    rewind(f);
    uint8_t *b = malloc(*n);
    CHECK(fread(b, 1, *n, f) == *n, "read");
    fclose(f);
    return b;
}
static unsigned seed = 1;
static int dice(int n) { seed = seed * 1103515245u + 12345u; return (int)((seed >> 16) % (unsigned)n); }

static uint16_t chosen[70000];          /* times each answer was given */
static int ticks, clicks, saves;
static bool credits_seen;

static void settle(void)                /* until it is our turn */
{
    for (int i = 0; ; i++) {
        CHECK(i < 60000, "stuck in %s, waiting %d at %d", str(R.name), P.wait, P.pc);
        if (P.mode == M_CREDITS) {
            credits_seen = true;
            return;
        }
        if (P.wait == W_IDLE && !P.walking)
            return;
        if (P.wait == W_ASK) {          /* the answer least given so far */
            int best = 0;
            for (int k = 1; k < P.nopt; k++)
                if (chosen[option(P.opt[k], 3)] < chosen[option(P.opt[best], 3)])
                    best = k;
            chosen[option(P.opt[best], 3)]++;
            if (dice(40) == 0)
                play_draw();
            /* by the pointer: every answer can be pressed */
            bool hit = false;
            for (int y = 0; y < SH && !hit; y++)
                if (ask_at(100, y) == best)
                    play_click(100, y, false, false), hit = true;
            CHECK(hit, "an answer off the screen in %s", str(R.name));
            continue;
        }
        if (P.wait == W_SAY) {
            int f, n;
            CHECK(page_of(P.line, P.say_page, &f, &n), "an empty page: %s", P.line);
            if (dice(200) == 0)
                play_draw();
            play_skip();
        } else if (P.wait == W_CARD || P.wait == W_WAIT) {
            play_skip();
        }
        play_tick();
        ticks++;
        if (!nohero() && !P.walking) {
            int x, y;
            place(gm.x, gm.y, &x, &y);
            CHECK(x == gm.x && y == gm.y, "off the floor in %s: %d,%d", str(R.name), gm.x, gm.y);
        }
    }
}
static bool point_at(int obj, int *px, int *py)
{
    int c = 0;
    for (int y = dice(3); y < RH; y += 3)       /* one point of all where it shows, evenly */
        for (int x = dice(3); x < SW; x += 3)
            if (target_at(x, y).obj == obj && dice(++c) == 0)
                *px = x, *py = y;
    return c >= 1;
}
static void save_and_go_on(void)
{
    struct game g, h;
    game_seal(&g);
    CHECK(game_good(&g), "a good game refused");
    memset(&gm, 0x5a, sizeof gm);
    play_resume(&g);
    settle();
    game_seal(&h);
    h.ticks = g.ticks, h.sum = game_sum(&h);
    CHECK(!memcmp(&g, &h, sizeof g), "a game changed by being saved, in %s", str(R.name));
    saves++;
}
static void do_verb(int v, int obj)
{
    int x, y;
    if (!point_at(obj, &x, &y))
        return;
    P.verb = P.held = -1;
    if (v >= 0) {
        play_click(4 + v % 2 * 46, 160 + v / 2 * 14, false, false);
        CHECK(P.verb == v, "verb %d", v);
    }
    play_click(x, y, false, false);
    clicks++;
    settle();
}
static bool give(int item, int obj)
{
    int x, y;
    if (!flag(item) || !point_at(obj, &x, &y))
        return false;
    int s = 0;
    while (s < gm.nitems && gm.items[s] != item)
        s++;
    CHECK(s < gm.nitems, "a thing in the flags and not in the pockets");
    P.scroll = s / 8 * 8;
    s -= P.scroll;
    P.verb = P.held = -1;
    play_click(INV_X + s * SLOT_W + 8, INV_Y + 8, false, false);
    CHECK(P.held == item, "not held");
    play_click(x, y, false, false);
    clicks++;
    settle();
    return true;
}
static uint32_t mark(void)
{
    uint32_t h = 7;
    for (int i = 0; i < 32; i++)
        h = h * 31 + gm.flags[i];
    return h;
}
static int visits[64];
static void shuffle(int *a, int n)
{
    for (int i = n - 1; i > 0; i--) {
        int j = dice(i + 1), t = a[i];
        a[i] = a[j], a[j] = t;
    }
}
static void search_room(void)           /* all there is to do in here */
{
    int room = gm.room, objs[60], n = 0;
    for (int pass = 0; pass < 2 && !credits_seen; pass++) {
        uint32_t was = mark();
        n = 0;
        for (int i = 0; i < R.nhot; i++)
            if ((R.hot[i].verb & 15) != V_WALK && holds(R.hot[i].cond))
                objs[n++] = R.hot[i].obj;
        for (int i = 0; i < R.nwho; i++)
            if (shown(&R.who[i]))
                objs[n++] = R.who[i].obj;
        shuffle(objs, n);
        for (int k = 0; k < n && gm.room == room && !credits_seen; k++) {
            int order[5] = { V_LOOK, V_TALK, V_TAKE, V_OPEN, V_USE };
            shuffle(order, 5);
            for (int v = 0; v < 5 && gm.room == room && !credits_seen; v++)
                for (int r = 0; r < (is_person(objs[k]) && order[v] == V_TALK ? 3 : 1) && gm.room == room && !credits_seen; r++)
                    do_verb(order[v], objs[k]);
            for (int it = 0; it < r16(t_items) && gm.room == room && !credits_seen; it++)
                give(it, objs[k]);
        }
        for (int a = 0; a < r16(t_items) && gm.room == room && !credits_seen; a++)
            for (int b = 0; b < r16(t_items) && gm.room == room && !credits_seen; b++)
                if (flag(a) && flag(b)) {
                    int pc = a == b ? find(V_USE, a, NONE16) : find(V_WITH, a, b);
                    if (pc >= 0)
                        run(pc), settle();
                }
        if (mark() == was)
            break;
    }
    if (!credits_seen && can_save() && dice(3) == 0)
        save_and_go_on();
}
static uint16_t taken[64][40];
static void leave(void)                 /* by the way out least taken: so everywhere is come to again */
{
    int best = -1, n = 0;
    for (int i = 0; i < R.nhot; i++)
        if ((R.hot[i].verb & 15) == V_WALK && holds(R.hot[i].cond)) {
            if (best < 0 || taken[gm.room][i] < taken[gm.room][best])
                best = i, n = 1;
            else if (taken[gm.room][i] == taken[gm.room][best] && dice(++n) == 0)
                best = i;
        }
    CHECK(best >= 0, "no way out of %s", str(R.name));
    int x, y;
    CHECK(point_at(R.hot[best].obj, &x, &y), "%s in %s cannot be pressed", str(R.hot[best].name), str(R.name));
    taken[gm.room][best]++;
    P.verb = P.held = -1;
    play_click(x, y, false, false);
    settle();
}
static int one_game(unsigned s)
{
    int seen[64] = { 0 }, trips = 0;
    memset(taken, 0, sizeof taken);
    seed = s;
    credits_seen = false;
    play_new();
    settle();
    for (; !credits_seen; trips++) {
        if (trips > 900) {
            for (int i = 0; i < r16(t_goals); i++)
                if (holds(r16(t_goals + 4 + i * 6)))
                    printf("to be done: %s\n", str(r16(t_goals + 2 + i * 6)));
            for (int i = 0; i < gm.nitems; i++)
                printf("in the pocket: %s\n", item_name(gm.items[i]));
            for (int i = 0; i < r16(t_rooms); i++)
                printf("%s: %d times\n", str(r16(t_rooms + 2 + r16(t_rooms) * 4 + r32(t_rooms + 2 + i * 4))), visits[i]);
            CHECK(false, "no end in sight, in %s", str(R.name));
        }
        visits[gm.room]++;
        if (seen[gm.room] != (int)(mark() | 1)) {
            search_room();
            seen[gm.room] = (int)(mark() | 1);
        }
        if (credits_seen)
            break;
        leave();
    }
    return trips;
}

/* ---- every line of the art and the story ---- */
static void look_at_all(void)
{
    int x, y;
    for (int r = 0; r < r16(t_rooms); r++) {
        load_room(r);
        CHECK(R.pic < n_pics && R.nwalk <= 16 && (R.nwalk || nohero()), "room %d", r);
        picture(R.pic);
        CHECK(text_w(str(R.name), 99) < 300, "%s", str(R.name));
        if (nohero())
            continue;
        place(R.sx, R.sy, &x, &y);
        CHECK(x == R.sx && y == R.sy, "%s starts off its floor: %d,%d (floor %d,%d)", str(R.name), R.sx, R.sy, x, y);
        for (int i = 0; i < R.nhot; i++) {
            place(R.hot[i].ax, R.hot[i].ay, &x, &y);
            CHECK(x == R.hot[i].ax && y == R.hot[i].ay, "%s in %s is stood at off the floor: %d,%d (floor %d,%d)", str(R.hot[i].name), str(R.name), R.hot[i].ax, R.hot[i].ay, x, y);
        }
        for (int i = 0; i < R.nwho; i++) {
            place(R.who[i].ax, R.who[i].ay, &x, &y);
            CHECK(x == R.who[i].ax && y == R.who[i].ay, "%s in %s is stood at off the floor: %d,%d (floor %d,%d)", speaker_name(R.who[i].sp), str(R.name), R.who[i].ax, R.who[i].ay, x, y);
        }
    }
    for (int i = 0; i < n_strings; i++) {
        int at[24], len[24], n = wrap(str(i), 250, at, len, 24);
        for (int k = 0; k < n; k++)
            CHECK(text_w(str(i) + at[k], len[k]) <= 250, "too wide: %s", str(i));
    }
    /* the longest sentence there can be fits above the panel */
    int most = 0;
    for (int i = 0; i < r16(t_items); i++)
        most = lim(text_w(item_name(i), 99), most, 999);
    CHECK(2 * most + text_w("Show  with ", 99) < 316, "sentences too long: %d", most);
}
static void go_mad(void)                /* anything pressed at any time */
{
    for (int g = 0; g < 6; g++) {
        play_new();
        for (int i = 0; i < 256; i++)
            if (dice(3) == 0 && g)
                put_flag(i, true);
        gm.nitems = 0;
        for (int i = 0; i < r16(t_items); i++)
            if (flag(i))
                gm.items[gm.nitems++] = (uint8_t)i;
        if (g)
            enter_room(dice(r16(t_rooms)), NONE16, 0, 0), P.wait = W_IDLE;
        for (int i = 0; i < 6000; i++) {
            if (dice(3) == 0)
                play_click(dice(SW + 40) - 20, dice(SH + 40) - 20, dice(4) == 0, dice(6) == 0);
            else if (dice(6) == 0)
                play_key(dice(128));
            P.mx = dice(SW + 40) - 20, P.my = dice(SH + 40) - 20;
            for (int k = dice(20); k; k--)
                play_tick();
            if (dice(12) == 0)
                play_draw();
            if (P.mode == M_TITLE)
                play_new();
        }
    }
}
int main(int argc, char **argv)
{
    uint32_t sl, al;
    CHECK(argc > 3, "arguments");
    uint8_t *s = load(argv[1], &sl), *a = load(argv[2], &al);
    CHECK(play_init(s, sl, a), "init");
    play_draw();
    look_at_all();
    int games = atoi(argv[3]);
    int first = argc > 4 ? atoi(argv[4]) : 0;       /* so that several can run beside each other */
    for (int g = first; g < first + games; g++) {
        int c = clicks, t = one_game((unsigned)(g * 7919 + 11));
        printf("game %d: %d journeys, %d things done, %d minutes\n", g + 1, t, clicks - c, gm.ticks / 1200);
        while (P.mode == M_CREDITS)
            play_tick();
        play_draw();
    }
    printf("%d saves, %d ticks, %d sounds\n", saves, ticks, sounds);
    struct game g;
    play_new();
    settle();
    game_seal(&g);
    for (int i = 0; i < 20000; i++) {   /* a damaged game is refused, or at least does no harm */
        struct game h = g;
        for (int k = 1 + dice(4); k; k--)
            ((uint8_t *)&h)[dice((int)sizeof h)] ^= (uint8_t)(1 + dice(255));
        if (dice(4) == 0)
            h.magic = GAME_MAGIC, h.story = story_sum(), h.sum = game_sum(&h);
        if (game_good(&h)) {
            play_resume(&h);
            for (int k = 0; k < 20; k++)
                play_tick();
            if (dice(30) == 0)
                play_draw(), P.mode = M_BOOK, play_draw();
        }
    }
    go_mad();
    printf("Death Keeps Time: ok\n");
    free(s), free(a);
    return 0;
}
