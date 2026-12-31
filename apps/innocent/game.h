#pragma once
/* It Was Like That: from the title to four o'clock, and what is kept (original). */
#include "apps/innocent/draw.h"

enum { ROOMS_ = 5 };
enum { S_TITLE, S_HOW, S_PLAN, S_PLAY, S_TALLY };
enum { MK_LEFT = 1, MK_RIGHT = 2, MK_YES = 4, MK_NO = 8, MK_HOW = 16, MK_PAUSE = 32 };
static struct kept { uint32_t magic; int32_t best[ROOMS_], broken; uint8_t done[ROOMS_], no_music, no_sound, room, plain; } K;
static struct {
    int screen, t, room, shown;                 /* shown: the room that is loaded */
    bool paused, first, better;
    struct night g;
    struct place place;
} Q;
static const char *const room_name[ROOMS_] = { "The Sitting Room", "The Kitchen", "The Bathroom", "The Study", "The Tree" };
static bool room_get(int room);                 /* the program's: fills sh_.room and Q.place */

static int ones(int v) { int n = 0; for (; v; v >>= 1) n += v & 1; return n; }
static bool may(int room) { return room == 0 || ones(K.done[room - 1]) >= 2; }
static void fresh(uint32_t seed)
{
    begin_night(&Q.g, &Q.place, seed);
    memset(sh_.had, 0, sizeof sh_.had), memset(speck, 0, sizeof speck);
    house_lit(&Q.g, true);
}
static bool to_title(uint32_t seed)
{
    if (!room_get(Q.room)) return false;
    fresh(seed), Q.g.x = 320 * 256, Q.g.cat.t = 0;
    Q.screen = S_TITLE, Q.t = 0, Q.paused = false;
    return true;
}
static bool begin(uint32_t seed)
{
    if (!room_get(Q.room)) return false;
    fresh(seed), Q.g.cat.t = 0, Q.screen = S_PLAN, Q.t = 0, Q.paused = false, K.room = (uint8_t)Q.room;
    return true;
}
static void finish(void)
{
    int m = 0;
    for (int i = 0; i < NTASK; i++) m |= Q.g.done[i] << i;
    Q.better = Q.g.score > K.best[Q.room];
    if (Q.better) K.best[Q.room] = Q.g.score;
    if (ones(m) > ones(K.done[Q.room])) K.done[Q.room] = (uint8_t)m;
    K.broken += Q.g.broken;
    Q.screen = S_TALLY, Q.t = 0, Q.g.cat.t = Q.g.man.t = 0;
}
/* one step: in is what is held (IN_), press what has just been pressed (MK_) */
static void game_step(int in, int press, uint32_t seed)
{
    Q.t++, sh_.age++;
    Q.g.nev = 0;
    switch (Q.screen) {
    case S_TITLE:
        if (press & (MK_LEFT | MK_RIGHT)) { Q.room = (Q.room + (press & MK_LEFT ? ROOMS_ - 1 : 1)) % ROOMS_; to_title(seed); return; }
        if (press & MK_HOW) { Q.screen = S_HOW, Q.t = 0; return; }
        if (press & MK_YES) { if (may(Q.room)) { if (begin(seed)) Q.g.ev[0] = EV_MEOW, Q.g.nev = 1; } else Q.g.ev[0] = EV_CREAK, Q.g.nev = 1; return; }
        Q.g.t = 1, Q.g.hx = 0, night_step(&Q.g, Q.t % 900 > 500 ? IN_DOWN : 0), Q.g.nev = 0, Q.g.man.t = 0;
        break;
    case S_HOW: if (press & (MK_YES | MK_NO | MK_HOW)) Q.screen = S_TITLE, Q.t = 0; break;
    case S_PLAN: if (Q.t > 10 && press & MK_YES) Q.screen = S_PLAY, Q.t = 0, cat_says(&Q.g, "Three o'clock. Time to begin."); else if (press & MK_NO) to_title(seed); break;
    case S_PLAY:
        if (Q.paused) {
            if (press & (MK_PAUSE | MK_YES)) Q.paused = false; else if (press & MK_NO) to_title(seed);
            return;
        }
        if (press & (MK_PAUSE | MK_NO)) { Q.paused = true; return; }
        night_step(&Q.g, in), watch_events(&Q.g);
        if (Q.g.over) { int e = Q.g.over == 1 ? EV_BELL : EV_CREAK; finish(), Q.g.ev[0] = (uint8_t)e, Q.g.nev = 1; }
        break;
    case S_TALLY:
        if (Q.t < 50) break;
        if (press & MK_YES) { if (ones(K.done[Q.room]) >= 2 && Q.room + 1 < ROOMS_ && paws(&Q.g) >= 3) Q.room++, to_title(seed); else begin(seed); }
        else if (press & MK_NO) to_title(seed);
        break;
    }
    specks_step();
}

static void panel(int x, int y, int w, int h)
{
    box(x, y, w, h, 0x181228, 226), box(x, y, w, 1, 0xffc84c, 256), box(x, y + h - 1, w, 1, 0xffc84c, 256), box(x, y, 1, h, 0xffc84c, 256), box(x + w - 1, y, 1, h, 0xffc84c, 256);
}
static void game_draw(int v0, int v1, int top)  /* into fb, for eyes that see v0 to v1 and from top down */
{
    int mid = (v0 + v1) / 2;
    char t[60];
    house_lit(&Q.g, false);
    scene_draw(&Q.g, v0, v1, top, Q.screen == S_PLAY);
    switch (Q.screen) {
    case S_TITLE: {
        blit(P_LOGO, mid - pic_of(P_LOGO).w / 2, ROOM_Y + 12, false, false, 0), blit(P_OWNER, mid - pic_of(P_OWNER).w / 2, ROOM_Y + RH - 16, false, false, 0);
        int y = ROOM_Y + 88;
        panel(mid - 118, y, 236, 66);
        say_mid(mid, y + 7, room_name[Q.room], 0xffffff);
        say(mid - 108 - (Q.t / 20 & 1), y + 7, "<", 0xffc84c), say(mid + 100 + (Q.t / 20 & 1), y + 7, ">", 0xffc84c);
        if (may(Q.room)) {
            for (int i = 0; i < NTASK; i++) blit(P_PAWMARK + (K.done[Q.room] >> i & 1), mid - 104 + i * 18, y + 26, false, false, 0);
            join(t, "Best ", K.best[Q.room], ""), say(mid + 104 - wide(t), y + 28, t, 0xffe070);
            say_mid(mid, y + 47, "Space to begin    H for how", Q.t / 30 & 1 ? 0xffc84c : 0xfff0c0);
        } else {
            say_mid(mid, y + 28, "Two paws next door will open this.", 0xb0a8c8), say_mid(mid, y + 47, "H for how", 0xb0a8c8);
        }
        if (K.broken) { join(t, "", K.broken, K.broken == 1 ? " thing broken so far" : " things broken so far"); say_mid(mid, ROOM_Y + 162, t, 0xa8a0c0); }
        break; }
    case S_HOW: {
        static const char *const how[] = { "It is three in the morning and you are Edwin.", "",
            "Arrows    walk, and Space to jump (hold it to jump high)", "X    a paw: things on shelves slide, and then they fall", "Down    sit there and look innocent",
            "M    demand food. It is never a bad time", "Z    zoomies, when the bar is full", "C    a hairball, for a slipper to find", "",
            "Too much noise wakes the human. When the light comes", "on, do not be moving, and do not be beside the mess.", "A box or a cushion is best. Boxes are too small. Good." };
        panel(mid - 196, ROOM_Y + 30, 392, 188);
        for (int i = 0; i < 12; i++) say(mid - 184, ROOM_Y + 38 + i * 14, how[i], i && i < 9 ? 0xffe8a0 : 0xf0ecf8);
        break; }
    case S_PLAN:
        panel(mid - 130, ROOM_Y + 52, 260, 146);
        say_mid(mid, ROOM_Y + 60, Q.place.name, 0xffffff), say_mid(mid, ROOM_Y + 75, "Tonight, before four:", 0xb0a8c8);
        plan(&Q.place, Q.g.done, mid - 116, ROOM_Y + 94, 17);
        say_mid(mid, ROOM_Y + 181, "Space", Q.t / 24 & 1 ? 0xffc84c : 0xfff0c0);
        break;
    case S_PLAY:
        if (Q.paused) panel(mid - 130, ROOM_Y + 60, 260, 132), say_mid(mid, ROOM_Y + 68, "Stopped for a wash.", 0xffffff), plan(&Q.place, Q.g.done, mid - 116, ROOM_Y + 87, 17), say_mid(mid, ROOM_Y + 175, "Space to go on   Esc to stop", 0xb0a8c8);
        break;
    case S_TALLY: {
        static const char *const rank[] = { "Good boy. Suspiciously good.", "A bit of a handful", "A menace", "A holy terror", "Legend of the small hours", "Perfectly innocent" };
        const struct night *g = &Q.g;
        int y = ROOM_Y + 34, n = Q.t / 12;
        panel(mid - 140, y, 280, 186);
        say_mid(mid, y + 8, g->over == 2 ? "Shut in the kitchen. With the food." : "Four o'clock. Time for a nap.", 0xffffff);
        const struct { const char *s; int v; } row[] = { { "Things broken", g->broken }, { "Most in a row", g->best_chain }, { "Looked innocent", g->innocent }, { "Times fed (never)", g->fed }, { "Told off", g->strikes } };
        for (int i = 0; i < 5 && i < n; i++) say(mid - 120, y + 30 + i * 15, row[i].s, 0xc8c0dc), num(t, row[i].v), say(mid + 120 - wide(t), y + 30 + i * 15, t, 0xffe8a0);
        if (n > 5) for (int i = 0; i < NTASK; i++) blit(P_PAWMARK + (i < paws(g)), mid - 46 + i * 19, y + 108, false, false, 0);
        if (n > 6) say_mid(mid, y + 128, rank[paws(g)], 0xffc84c);
        if (n > 7) join(t, Q.better ? "A new best: " : "Score ", g->score, ""), say_mid(mid, y + 146, t, 0xffe070);
        if (n > 8) say_mid(mid, y + 166, "Space to go on   Esc for the title", 0xb0a8c8);
        break; }
    }
}
