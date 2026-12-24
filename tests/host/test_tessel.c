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
#define ksnprintf snprintf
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
static void try_board(void);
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
#if BOOK == 1
    if (!nohero() && card_here() >= 0 && can_save()) {      /* the cards and the cat would take a press meant for something else */
        const struct card *c = &cards[card_here()];
        play_click(c->x + 2, c->y + 2, false, false);
        CHECK(card_here() < 0, "the card in %s cannot be taken", str(R.name));
    }
#endif
    Cat.here = false;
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
    if (!credits_seen && (dice(6) == 0 || loose(0) >= 0 || loose(1) >= 0))
        try_board();
}
/* The board: every card that is up joined to every other, by two clicks or by pulling the string. */
static int joins, refused, boards;
static void middle(int n, int *x, int *y)
{
    CHECK(card_at(n, x, y), "no card %d", n);
    *x += CARD_W / 2, *y += CARD_H / 2;
    CHECK(card_under(*x, *y) == n, "card %d is covered", n);
}
static void try_board(void)
{
    if (!can_save() || P.mode != M_ROOM)
        return;
    boards++;
    P.verb = P.held = -1;
    play_click(296, 188, false, false);
    CHECK(P.mode == M_BOARD, "the board does not open");
    for (int side = 0; side < 1 + has_second(); side++) {
        if (P.board != side)
            play_click(20, 192, false, false);
        CHECK(P.board == side, "the other board");
        int hint = loose(side), before = tied();
        if (hint >= 0) {
            play_click(250, 192, false, false), play_draw(), play_click(250, 192, false, false), play_draw();
            CHECK(P.hint == 2, "no hint");
        }
        for (int a = 0; a < r16(t_notes); a++)
            for (int b = 0; b < r16(t_notes); b++) {
                int x, y, u, v, k = tied();
                if (a == b || !card_at(a, &x, &y) || !card_at(b, &x, &y) || (k == before && hint < 0 && dice(30)))
                    continue;
                middle(a, &x, &y), middle(b, &u, &v);
                play_click(x, y, false, false);
                CHECK(P.pick == a, "not taken up");
                if (dice(2))
                    play_release(u, v);
                else
                    play_release(x, y), play_click(u, v, false, false);
                CHECK(P.wait == W_SAY && P.pick < 0, "nothing said");
                tied() > k ? joins++ : refused++;
                for (int q = 0; P.wait == W_SAY; q++) {
                    CHECK(q < 2000, "he does not stop");
                    if (dice(60) == 0)
                        play_draw();
                    if (dice(9) == 0)
                        play_click(5, 5, false, false);
                    play_tick();
                }
                CHECK(P.wait == W_IDLE && P.mode == M_BOARD, "left the board");
            }
        CHECK(loose(side) < 0, "two that go together were not joined");
        play_draw();
    }
    play_click(295, 192, false, false);
    CHECK(P.mode == M_ROOM && P.wait == W_IDLE, "the board does not close");
}
static int ends_seen(void)
{
    int n = 0;
    for (int i = 0; i < r16(t_ends); i++)
        n += flag(r16(t_ends + 2 + i * 2));
    return n;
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
static int ways_out(void)
{
    int n = 0;
    for (int i = 0; i < R.nhot; i++)
        n += (R.hot[i].verb & 15) == V_WALK && holds(R.hot[i].cond);
    return n;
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
            printf("flags:");
            for (int i = 0; i < 256; i++)
                if (flag(i))
                    printf(" %d", i);
            printf("\n");
            for (int i = 0; i < gm.nitems; i++)
                printf("in the pocket: %s\n", item_name(gm.items[i]));
            for (int i = 0; i < r16(t_rooms); i++)
                printf("%s: %d times\n", str(r16(t_rooms + 2 + r16(t_rooms) * 4 + r32(t_rooms + 2 + i * 4))), visits[i]);
            CHECK(false, "no end in sight, in %s", str(R.name));
        }
        visits[gm.room]++;
        if (seen[gm.room] != (int)(mark() | 1)) {
            int here = gm.room;
            search_room();
            if (gm.room == here)        /* (or he was taken somewhere else in the middle of it) */
                seen[here] = (int)(mark() | 1);
            else if (!credits_seen) {   /* a look round elsewhere first: there may be more to find before the end */
                if (ways_out())
                    leave();
                continue;
            }
        }
        if (credits_seen)
            break;
        if (!ways_out()) {              /* there is something to be done here first */
            seen[gm.room] = 0;
            continue;
        }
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
static void watch_the_titles(void)
{
    play_titles();
    CHECK(P.mode == M_TITLES && !can_save(), "no titles");
    int n = 0, was = -1;
    for (; P.mode == M_TITLES; n++) {
        CHECK(n < 3000, "they do not end");
        const struct scene *s = &scenes[P.scene];
        if (P.scene != was && s->room != -2 && s->room != -3) {
            int w = s->room < 0 ? 270 : 146;
            was = P.scene;
            CHECK(deco(0, 0, s->name, false) <= w, "%s is %d wide", s->name, deco(0, 0, s->name, false));
            for (const char *c = s->name; *c; c++)
                CHECK(*c == ' ' || deco_letter(*c), "no letter %c", *c);
            CHECK((!s->over || text_w(s->over, 99) <= w) && text_w(s->before, 99) <= w && text_w(s->after, 99) <= w, "words too wide with %s", s->name);
            for (int v = 0; s->room >= 0 && P.scene > 2 && v < 1; v++) {    /* somebody or something is there */
                bool there = P.scene >= SCENES - 5;
                for (int i = 0; i < R.nwho; i++)
                    there |= shown(&R.who[i]) && iabs(R.who[i].x - s->x) < 8 && iabs(R.who[i].y - 38 - s->y) < 14;
                CHECK(there, "nobody in the picture with %s", s->name);
            }
        }
        play_draw();
        play_tick();
    }
    CHECK(P.mode == M_TITLE && was > 10, "what follows is not the title");
    play_draw();
    for (int i = 0; i < 40; i++) {          /* gone from at any moment, and a case begun or gone on with */
        play_titles();
        for (int k = dice(n - 20); k && P.mode == M_TITLES; k--)
            play_tick();
        play_draw();
        dice(2) ? play_click(dice(SW), dice(SH), false, false) : play_key(dice(128));
        CHECK(P.mode == M_TITLE && !P.want, "not at the title");
        play_new();
        settle();
        CHECK(gm.room == 0 && !P.want, "a case begins somewhere else");
    }
    printf("titles: %d seconds\n", n / 20);
}
static void go_mad(void)                /* anything pressed at any time */
{
    for (int g = 0; g < 6; g++) {
        play_new();
        for (int i = 0; i < 256; i++)
            if (dice(3) == 0 && g)
                put_flag(i, true);
        for (int i = 0; g && i < r16(t_notes); i++)
            if (dice(2))
                gm.notes[gm.nnotes++] = (uint8_t)i;
        gm.nitems = 0;
        for (int i = 0; i < r16(t_items); i++)
            if (flag(i))
                gm.items[gm.nitems++] = (uint8_t)i;
        if (g)
            enter_room(dice(r16(t_rooms)), NONE16, 0, 0), P.wait = W_IDLE;
        for (int i = 0; i < 6000; i++) {
            if (dice(3) == 0)
                play_click(dice(SW + 40) - 20, dice(SH + 40) - 20, dice(4) == 0, dice(6) == 0);
            else if (dice(5) == 0)
                play_release(dice(SW + 40) - 20, dice(SH + 40) - 20);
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
#if BOOK == 1
/* ---- Midnight at Marrow Hall ---- */
static void deals(void)                 /* every deal is fair, and can be solved */
{
    for (int i = 0; i < QSUS; i++)
        for (int k = 0; k < i; k++)
            CHECK(memcmp(q_trait[i], q_trait[k], 4), "%d and %d are the same", i, k);
    int who[QSUS] = { 0 };
    for (int g = 0; g < 4000; g++) {
        int level = g & 1;
        q_deal(level, (uint32_t)g * 2654435761u + 77);
        who[MH.culprit]++;
        int lies = 0, spoken[QSUS] = { 0 };
        for (int w = 0; w < 6; w++) {
            CHECK(bits16(MH.clears[w]) == 3, "a witness speaks for %d", bits16(MH.clears[w]));
            lies += MH.clears[w] >> MH.culprit & 1;
            for (int s = 0; s < QSUS; s++)
                spoken[s] += MH.clears[w] >> s & 1;
        }
        CHECK(lies == level, "%d lies", lies);
        for (int s = 0; s < QSUS; s++)
            CHECK(s == MH.culprit || spoken[s], "nobody speaks for %d", s);
        CHECK(q_left(0x3ff) == 1 << MH.culprit, "everything known, and %x are left", q_left(0x3ff));
        for (int k = 0; k < 20; k++)    /* no clue ever crosses out the murderer */
            CHECK(q_left((uint16_t)dice(1024)) >> MH.culprit & 1, "the murderer was cleared");
        for (int i = 0; i < 6; i++)
            CHECK(q_room_at(q_clock[i][0], q_clock[i][1]) < 0, "a clock in a room");
        for (int r = 0; r < QROOMS; r++) {
            q_ways(1000 + r);
            for (int k = 0; k < QROOMS; k++)
                CHECK(k == r || J.dist[q_index(1000 + k)] > 0, "no way from %d to %d", r, k);
        }
    }
    for (int s = 0; s < QSUS; s++)
        CHECK(who[s] > 230 && who[s] < 440, "%d did it %d times", s, who[s]);
}
/* A player who takes notes, and names somebody when no more than `nerve` are left. */
static void a_turn_of_mine(int nerve)
{
    play_tick();
    CHECK(J.phase != QP_SAY || length(J.line) > 3, "nothing said");
    if (dice(80) == 0)
        play_draw();
    if (J.phase == QP_CLUE || (J.phase == QP_VERDICT && dice(3) == 0)) {
        play_draw(), play_click(100, 100, false, false);
    } else if (J.phase == QP_MEET) {
        play_draw(), play_click(dice(4) ? 30 : 120, 100, false, false);
    } else if (J.phase == QP_WHO) {
        play_draw(), play_click(60, 60 + dice(3) * 18, false, false);
    } else if (J.phase == QP_NAME) {
        uint16_t v = q_left(MH.know[0]);
        if (bits16(v) > nerve) {
            play_click(120, 100, false, false);
            return;
        }
        for (int s = 0; s < QSUS; s++)
            if (v >> s & 1) {
                play_click(10 + s * 26, 180, false, false);
                break;
            }
        CHECK(J.accused >= 0, "nobody was named");
        play_draw(), play_click(30, 100, false, false);
    } else if (J.phase == QP_WHERE) {
        for (int r = 0; r < 10; r++)
            if (!(MH.know[0] >> r & 1) && MH.at[0] != 1000 + r) {
                play_click(q_rect[r][0] * Q + 12, q_rect[r][1] * Q + 12, false, false);
                return;
            }
        play_click(100, 80, false, false);
    } else if (J.phase == QP_CARDS) {
        play_click(60, 50, false, false);
    } else if (J.phase == QP_TURN && !MH.turn) {
        if (MH.at[0] == 1000 + QDRAW && bits16(q_left(MH.know[0])) <= nerve) {
            for (int y = 60; y < 158 && J.phase == QP_TURN; y++)
                if (q_button_at(250, y) == 3)
                    play_click(250, y, false, false);
            CHECK(J.phase == QP_NAME, "no button to name with");
        } else if (MH.cards[0] && !J.used && MH.round > 1 && MH.card[0][0] != QC_LIFT) {
            J.phase = QP_CARDS;
        } else {
            play_key('r');
        }
    } else if (J.phase == QP_MOVE) {
        int best = -1, cost = 9999;
        bool done = bits16(q_left(MH.know[0])) <= nerve;
        for (int r = 0; r < 11; r++)
            if (done ? r == QDRAW : r < 10 && !(MH.know[0] >> r & 1) && MH.at[0] != 1000 + r)
                if (J.dist[q_index(1000 + r)] < cost)
                    cost = J.dist[q_index(1000 + r)], best = 1000 + r;
        if (best < 0)
            best = 1000 + QDRAW;
        while (best >= 0 && J.dist[q_index(best)] > J.steps)
            best = J.from[q_index(best)];
        play_draw();
        if (best >= 1000)
            play_click(q_rect[best - 1000][0] * Q + 10, q_rect[best - 1000][1] * Q + 10, false, false);
        else
            play_click(best % QW * Q + 3, best / QW * Q + 3, false, false);
        CHECK(J.phase == QP_WALK, "could not walk to %d", best);
    }
}
static void parlour_games(int first, int games)
{
    for (int level = 0; level < 2; level++) {
        int won[10] = { 0 }, rounds = 0;
        long t = 0;
        for (int g = 0; g < games; g++) {
            q_deal(level, (uint32_t)(first + g) * 7919u + 5 + (uint32_t)level), q_turn();
            P.mode = M_PARLOUR;
            int n = 0;
            for (; J.phase != QP_END && n < 60000; n++)
                a_turn_of_mine(level ? 1 : 1);
            CHECK(J.phase == QP_END, "game %d of level %d does not end (phase %d, turn %d)", g, level, J.phase, MH.turn);
            play_draw();
            won[MH.winner]++, rounds += MH.round, t += n;
            CHECK(!MH.over || MH.winner == 9 || J.accused == MH.culprit, "won with the wrong name");
            CHECK(parlour_good(&MH_kept), "the game that was kept is not good");
        }
        printf("parlour, %s: you %d, Freddie %d, Grubb %d, Mrs. Lawes %d, midnight %d of %d; %d rounds, %ld seconds of the others and walking\n", level ? "proper" : "gentle", won[0], won[1], won[2], won[3], won[9], games, rounds / games, t / games / 20);
        CHECK(won[0] * 8 > games, "a careful player hardly ever wins (%d of %d)", won[0], games);
        CHECK(won[1] + won[2] + won[3] > games / 6, "the others hardly ever win");
    }
}
static void parlour_box(void)           /* out of the box and in again; and anything pressed at any time */
{
    play_new();
    settle();
    struct game before = gm;
    int music = P.music;
    parlour_open();
    CHECK(P.mode == M_PARLOUR && !can_save(), "not open");
    play_draw();
    play_click(200, 105, false, false);
    CHECK(J.phase == QP_TURN && MH.level == 1 && parlour_waits(), "a proper game does not begin");
    for (int i = 0; i < 900; i++)
        a_turn_of_mine(1);
    play_key(27);
    if (J.phase == QP_NOTES || J.phase != QP_MENU)
        play_key(27);
    CHECK(J.phase == QP_MENU, "Escape");
    struct parlour k = MH_kept;
    play_click(60, 125, false, false);
    CHECK(MH.over || (J.phase == QP_TURN && !memcmp(&k.know, &MH.know, sizeof k.know) && k.round == MH.round), "does not go on");
    J.phase = QP_MENU;
    play_key(27);
    CHECK(P.mode == M_ROOM && P.music == music && !memcmp(&before, &gm, sizeof gm), "the case is not as it was");
    CHECK(parlour_good(&k), "a kept game");
    for (int i = 8; i < (int)sizeof k; i++) {       /* damaged in any place */
        struct parlour b = k;
        ((uint8_t *)&b)[i] ^= 0x40;
        CHECK(!parlour_good(&b), "a damaged game was taken (%d)", i);
        b.sum = q_sum(&b);
        if (parlour_good(&b)) {
            MH_kept = b, MH = b, P.mode = M_PARLOUR, q_turn();
            for (int n = 0; n < 60; n++)
                a_turn_of_mine(2);
        }
    }
    MH_kept = k;
    P.mode = M_TITLE;
    for (int i = 0; i < 20000; i++) {
        if (P.mode == M_TITLE)
            parlour_open();
        if (dice(3) == 0)
            play_click(dice(SW + 40) - 20, dice(SH + 40) - 20, dice(4) == 0, dice(6) == 0);
        else if (dice(12) == 0)
            play_key(dice(128));
        P.mx = dice(SW + 40) - 20, P.my = dice(SH + 40) - 20;
        for (int n = dice(12); n; n--)
            play_tick();
        if (dice(30) == 0)
            play_draw();
    }
    to_title();
}
/* ---- the third edition: the short cases, the album, what has been said, and the cat ---- */
static void short_cases(void)
{
    to_title();
    memset(&AL, 0, sizeof AL);
    short_open();
    for (int k = 0; k < SHORTS; k++) {
        const struct small_case *c = &shorts[k];
        CHECK(c->liar < 4 && c->breaks < 4 && c->room < r16(t_rooms), "case %d", k);
        CHECK(text_w(c->name, 99) < 100, "%s is too long", c->name);
        for (int i = 0; i < 4; i++) {
            int at[24], len[24];
            CHECK(text_w(c->fact[i], 99) < 300, "too long: %s", c->fact[i]);
            CHECK(wrap(c->who[i].say, 250, at, len, 24) <= 4 && c->who[i].sp > 0 && c->who[i].sp < 30, "too long: %s", c->who[i].say);
            for (int j = 0; j < i; j++)
                CHECK(c->who[i].sp != c->who[j].sp, "twice in %s", c->name);
        }
        int at[24], len[24];
        CHECK(wrap(c->intro, 262, at, len, 24) <= 8 && wrap(c->truth, 262, at, len, 24) <= 8, "%s: %d, %d lines", c->name, wrap(c->intro, 262, at, len, 24), wrap(c->truth, 262, at, len, 24));
        for (int tries = 0; tries < 2; tries++) {       /* first every wrong answer, and then the right one at once */
            CHECK(X.phase == SH_LIST && P.mode == M_SHORT, "not at the list");
            play_draw(), play_click(30 + k / 6 * 136, 62 + k % 6 * 17, false, false);
            CHECK(X.phase == SH_INTRO && X.no == k, "case %d does not open", k);
            play_draw(), play_click(100, 100, false, false);
            play_click(20, 150, false, false);
            CHECK(X.phase == SH_ROOM && !X.wrong, "a fact without a face");
            for (int w = 0; w < 4 && !tries; w++)
                for (int f = 0; f < 4; f++) {
                    if (w == c->liar && f == c->breaks)
                        continue;
                    play_click(short_x(w), 110, false, false), play_tick(), play_draw();
                    play_click(20, 150 + f * 10, false, false);
                    CHECK(X.phase == SH_ROOM, "%s has two answers", c->name);
                    play_draw();
                }
            play_key('1' + c->liar), play_click(20, 150 + c->breaks * 10, false, false);
            CHECK(X.phase == SH_END && AL.stars[k] == (tries ? 3 : 1) && album_good(&AL), "%s is not solved", c->name);
            play_draw(), play_click(5, 5, false, false);
        }
    }
    for (int i = 0; i < 5000; i++)
        play_tick();
    CHECK(AL.cuttings >> 14 == 7, "no cuttings for the casebook (%x)", AL.cuttings);
    play_key(27);
    CHECK(P.mode == M_TITLE, "not back at the title");
}
static void the_album(void)
{
    static struct game was;
    int strokes = 0;
    play_new();
    settle();
    memset(&AL, 0, sizeof AL);
    for (int i = 0; i < CARDS; i++) {
        const struct card *c = &cards[i];
        CHECK(c->x >= 2 && c->x < SW - 8 && c->y >= 2 && c->y < RH - 9 && c->cx + 32 <= SW && c->cy + 40 <= RH, "card %d", i);
        CHECK(para(0, 0, 178, c->back, 0, false) <= 60 && text_w(c->name, 40) < 178, "too much on the back of %s", c->name);
        for (int j = 0; j < i; j++)
            CHECK(cards[j].room != c->room, "two cards in a room");
        enter_room(c->room, NONE16, 0, 0), P.wait = W_IDLE, Cat.here = false;
        CHECK(!nohero(), "a card on the map");
        play_draw();
        P.verb = P.held = -1;
        play_click(c->x + 3, c->y + 3, false, false);
        CHECK(AL.cards >> i & 1 && P.wait == W_IDLE && !P.walking && bits32(AL.cards) == i + 1, "card %d cannot be taken", i);
        play_click(c->x + 3, c->y + 3, false, false);
        settle();
        P.mode = M_ROOM;
        play_new(), settle();
    }
    was = gm;
    album_open();
    CHECK(!can_save(), "saved from the album");
    for (int i = 0; i < CARDS; i++) {
        P.mx = 12 + i % 8 * 38, P.my = 32 + i / 8 * 47;
        play_draw(), play_click(P.mx, P.my, false, false), play_draw();
        CHECK(X.big == i, "card %d does not open", i);
        play_click(0, 0, false, false);
    }
    play_click(100, 12, false, false), play_draw();
    CHECK(X.tab == 1, "no cuttings");
    for (int i = 0; i < CUTTINGS; i++)
        CHECK(text_w(cuttings[i].head, 60) < 144 && text_w(cuttings[i].how, 60) < 144, "too long: %s / %s", cuttings[i].head, cuttings[i].how);
    play_click(180, 12, false, false);
    for (int i = 1; i <= 10; i++) {
        play_draw(), play_click(200, 35 + (i - 1) * 15, false, false), play_draw();
        CHECK(music_now == i, "record %d plays %d", i, music_now);
    }
    play_click(290, 12, false, false);
    CHECK(P.mode == M_ROOM && !memcmp(was.flags, gm.flags, sizeof gm.flags) && gm.room == was.room && music_now == R.music, "the case is not as it was");
    for (int i = 0; i < 3000; i++)
        play_tick();
    CHECK(AL.cuttings >> 11 == (7u | 1u << 8), "cuttings for the cards and the records: %x", AL.cuttings);
    for (int i = 0; i < (int)sizeof AL; i++) {
        struct album b = AL;
        ((uint8_t *)&b)[i] ^= 0x20;
        CHECK(!album_good(&b), "a damaged album (%d)", i);
    }
    int seen = 0;                       /* he comes now and then, stays on the floor, and goes away again */
    for (int r = 0; r < r16(t_rooms) * 12; r++) {
        gm.ticks += 131;
        enter_room(r % r16(t_rooms), NONE16, 0, 0), P.wait = W_IDLE, cat_enter();
        CHECK(!Cat.here || !nohero(), "a cat on the map");
        seen += Cat.here;
        for (int t = 0; Cat.here; t++) {
            CHECK(t < 6000, "he never goes");
            CHECK(Cat.x > 0 && Cat.x < SW && Cat.y > 60 && Cat.y < RH + 2, "the cat is at %d,%d in %s", Cat.x, Cat.y, str(R.name));
            play_tick();
            if (t % 400 == 90) {
                play_draw();
                if (on_cat(Cat.x, Cat.y - 5) && !on_card(Cat.x, Cat.y - 5)) {
                    play_click(Cat.x, Cat.y - 5, false, false);
                    CHECK(P.wait == W_SAY, "he is not stroked");
                    settle(), strokes++;
                    CHECK(AL.strokes == strokes, "strokes");
                }
            }
        }
    }
    CHECK(seen > 20 && strokes > 20, "he is hardly ever there (%d, %d)", seen, strokes);
    printf("album: the cat came %d times and was stroked %d\n", seen, strokes);
    play_key('r'), play_draw();
    CHECK(P.mode == M_LOG && said_n > 0, "nothing was said");
    for (int i = 0; i < 40; i++)
        play_key(30), play_draw();
    play_key(27);
    CHECK(P.mode == M_ROOM, "not back");
    for (int i = 1; i < 31; i++) {
        CHECK(who_lines[i], "nobody knows speaker %d", i);
        gm.once[(MET + i) >> 3] |= (uint8_t)(1 << (i & 7));
    }
    play_key('n');
    for (int i = 0; i < 12; i++)
        play_draw(), play_key(29);
    play_key(27);
    CHECK(P.mode == M_ROOM, "the notebook does not shut");
}
static void extras_mad(void)            /* anything pressed at any time in the new places */
{
    for (int i = 0; i < 20000; i++) {
        if (i % 200 == 0)
            P.mode = M_ROOM, play_new(), settle(), dice(3) == 0 ? log_open() : dice(2) ? album_open() : short_open();
        if (P.mode == M_TITLES || P.mode == M_PARLOUR)
            to_title();
        if (dice(3))
            play_click(dice(SW + 40) - 20, dice(SH + 40) - 20, dice(4) == 0, dice(6) == 0);
        else
            play_key(dice(128));
        P.mx = dice(SW + 40) - 20, P.my = dice(SH + 40) - 20;
        for (int n = dice(12); n; n--)
            play_tick();
        if (dice(20) == 0)
            play_draw();
        P.want = WANT_NONE;
    }
    AL.magic || (album_seal(), 1);
    CHECK(album_good(&AL), "the album is spoilt");
}
#else
static void cat_and_book(void)          /* the cat, what has been said, and who is who, of the second case */
{
    int seen = 0, stroked = 0;
    play_new(), settle();
    for (int r = 0; r < r16(t_rooms) * 12; r++) {
        gm.ticks += 131;
        enter_room(r % r16(t_rooms), NONE16, 0, 0), P.wait = W_IDLE, cat_enter();
        seen += Cat.here;
        for (int t = 0; Cat.here; t++) {
            CHECK(t < 6000, "he never goes");
            CHECK(Cat.x > 0 && Cat.x < SW && Cat.y > 60 && Cat.y < RH + 2, "the cat is at %d,%d in %s", Cat.x, Cat.y, str(R.name));
            play_tick();
            if (t % 400 == 90) {
                play_draw();
                if (on_cat(Cat.x, Cat.y - 5)) {
                    play_click(Cat.x, Cat.y - 5, false, false);
                    CHECK(P.wait == W_SAY, "he is not stroked");
                    settle(), stroked++;
                }
            }
        }
    }
    CHECK(seen > 9 && stroked > 20, "he is hardly ever there (%d, %d)", seen, stroked);
    printf("the cat came %d times and was stroked %d\n", seen, stroked);
    play_key('r'), play_draw();
    CHECK(P.mode == M_LOG && said_n > 0, "nothing was said");
    for (int i = 0; i < 40; i++)
        play_key(30), play_draw();
    play_key(27);
    CHECK(P.mode == M_ROOM, "not back");
    for (int i = 1; i < n_figs - 2 - 2; i++) {
        CHECK(who_lines[i], "nobody knows speaker %d", i);
        gm.once[(MET + i) >> 3] |= (uint8_t)(1 << (i & 7));
    }
    play_key('n');
    for (int i = 0; i < 12; i++)
        play_draw(), play_key(29);
    play_key(27);
    CHECK(P.mode == M_ROOM, "the notebook does not shut");
}
#endif
int main(int argc, char **argv)
{
    uint32_t sl, al;
    CHECK(argc > 3, "arguments");
    uint8_t *s = load(argv[1], &sl), *a = load(argv[2], &al);
    CHECK(play_init(s, sl, a), "init");
#if BOOK == 1
    if (!atoi(argv[3])) {                           /* the parlour game alone */
        deals();
        parlour_games(argc > 4 ? atoi(argv[4]) : 0, 120);
        parlour_box();
        short_cases();
        the_album();
        extras_mad();
        puts("parlour: all checks passed");
        return 0;
    }
#endif
    play_draw();
    look_at_all();
    watch_the_titles();
    int games = atoi(argv[3]);
    int first = argc > 4 ? atoi(argv[4]) : 0;       /* so that several can run beside each other */
    for (int g = first; g < first + games; g++) {
        int c = clicks, t = one_game((unsigned)(g * 7919 + 11));
        printf("game %d: %d journeys, %d things done, %d minutes, %d strings, %d wrong ends\n", g + 1, t, clicks - c, gm.ticks / 1200, tied(), ends_seen());
        for (int i = 0; i < r16(t_links); i++)
            if (!flag(r16(link(i) + 4)))
                printf("not tied: %s (%d, %d)\n", str(r16(link(i) + 6)), noted(r16(link(i))), noted(r16(link(i) + 2)));
        CHECK(tied() == r16(t_links), "not every string was tied");
        CHECK(ends_seen() == r16(t_ends), "not every end was come to");
        for (P.credits = 0; P.credits < 2000; P.credits += 97)
            play_draw();
        while (P.mode == M_CREDITS)
            play_tick();
        play_draw();
    }
    printf("%d boards, %d joined, %d refused; %d saves, %d ticks, %d sounds\n", boards, joins, refused, saves, ticks, sounds);
    struct game g;
    play_new();
    settle();
    game_seal(&g);
#if BOOK == 1
    struct game old = g;                /* a case that was saved by 1.0 goes on */
    memset(old.once, 0xff, sizeof old.once), memset(old.alts, 0xff, sizeof old.alts);
    old.story = OLD_STORY, old.sum = game_sum(&old);
    CHECK(game_good(&old), "an old case refused");
    play_resume(&old);
    settle();
    CHECK(gm.once[0] == 0 && gm.alts[3] == 0 && !memcmp(gm.flags, g.flags, sizeof g.flags), "an old case went wrong");
#endif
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
#if BOOK == 2
    cat_and_book();
#endif
    go_mad();
    printf("%s: ok\n", BOOK == 1 ? "Death Keeps Time" : "Death Takes the Sleeper");
    free(s), free(a);
    return 0;
}
