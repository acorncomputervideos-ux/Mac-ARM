#pragma once
/* What the second case has instead of the first one's parlour game, cards,
 * short cases and album: the cat, what has been said, and nothing else. */
static int strokes;
static bool cat_may(void) { return gm.room >= 4 && gm.room <= 17 && (gm.room < 5 || gm.room > 8) && gm.room != 10 && gm.room != 11 && gm.room != 16; }
#include "apps/tessel/cat.h"
static void stroke_cat(void)
{
    static const char *const s[] = { "Edwin! But you live in London. ...So do I. Here we both are.", "He is very black against the snow. He seems to have thought of that.", "He has a berth somewhere on this train. I have not seen his ticket, and I shall not ask.",
        "He purrs in time with the stove. Or it is the other way about.", "He has looked at everybody, and he has made up his mind. I wish that he would tell me.", "There is something about the squeaking that interests him very much.",
        "No haddock, Edwin. There is a chef. Speak to him in French.", "He puts out one paw to the snow, and he takes it back. We are of one opinion." };
    if (Cat.t < 40)
        Cat.t = 40;
    say_own(0, s[strokes++ & 7]);
}
static void extras_tick(void) { if (P.mode == M_ROOM) cat_tick(); }
static void extras_key(int c)
{
    if (c == 30 || c == 28)
        log_move(1);
    else if (c == 31 || c == 29)
        log_move(-1);
    else if (c == 11 || c == 12)
        log_move(c == 11 ? 6 : -6);
    else
        P.mode = M_ROOM;
}
static void draw_lying_card(void) {}
static void draw_toast(void) {}
static bool on_card(int x, int y) { (void)x, (void)y; return false; }
static void take_card(void) {}
static bool cat_here(int *y) { *y = Cat.y; return Cat.here; }
