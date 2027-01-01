#pragma once
/*
 * What the small-screen games have in common when two Ninefolds play them
 * together (2.0; original code; docs/FENCE.md). together.h keeps the two in
 * step; here are the hands, the keys that mean more than a hand, and the
 * words over the picture. The game has `together` (-1, or which side is
 * this one), game_step, and the screen of small.h.
 */
#include "apps/common/together.h"
enum { SS_PAUSE = 1 << 14, SS_ESCAPE = 1 << 15 };       /* in a hand, above its eight: for both */
static uint16_t ss_more, ss_was[2];

static bool ss_begin(void)              /* in its start: is this one for two houses? */
{
    if (!tw_begin())
        return false;
    together = tw.side, ss_more = ss_was[0] = ss_was[1] = 0;
    return true;
}
static void ss_step_both(uint16_t a, uint16_t b, void (*pause)(void), void (*escape)(void))
{
    uint16_t up = (uint16_t)((a & ~ss_was[0]) | (b & ~ss_was[1]));
    ss_was[0] = a, ss_was[1] = b;
    if (up & SS_PAUSE) pause();
    if (up & SS_ESCAPE) escape();
    game_step(a & 255, b & 255);
}
/* in its tick, in place of its steps; true: the hand was used */
static bool ss_steps(int n, int hand, uint32_t (*sum)(void), void (*pause)(void), void (*escape)(void))
{
    uint16_t a, b;
    bool used = false;
    tw_idle();
    while (n-- > 0 && tw_step((uint16_t)((hand & 255) | ss_more), &a, &b, sum())) {
        ss_step_both(a, b, pause, escape);
        used = true, ss_more = 0;
    }
    return used;
}
/* Escape, Return or Space, before the game sees it. 0: go on; 1: it was for this; 2: and now the game is only ours again */
static int ss_key(int ch, bool at_door) /* at_door: where Escape leaves the game */
{
    if (together < 0)
        return 0;
    if (tw.state == TW_OVER ? ch == 27 || ch == 13 || ch == ' ' : ch == 27 && (at_door || tw.state == TW_WAITING)) {
        tw_leave();
        tw.state = TW_ALONE, together = -1;
        return 2;
    }
    if (ch == 27)
        ss_more |= SS_ESCAPE;
    return tw.state == TW_OVER || ch == 27;
}
static void ss_draw(const char *mine)   /* over the picture: what is the matter, or else which one I am */
{
    const char *s = together < 0 ? NULL : tw_words();
    if (!s && together >= 0 && tw.at < 480)
        s = mine;
    if (!s)
        return;
    int w = words_wide(s) + 24, h = tw.state == TW_OVER ? 34 : 20, y = SH / 2 - h / 2;
    if (s == mine)
        h = 15, y = SH - 16;
    clip(0, 0, SW, SH);
    w = MAX(w, tw.state == TW_OVER ? 150 : 0);
    box(SW / 2 - w / 2 + 2, y + 3, w, h, 0, 110), box(SW / 2 - w / 2, y, w, h, 0x181440, 236), box(SW / 2 - w / 2, y, w, 1, 0xffe060, 256), box(SW / 2 - w / 2, y + h - 1, w, 1, 0xffe060, 256);
    write_mid(SW / 2, y + (s == mine ? 2 : 5), s, 0xffffff);
    if (tw.state == TW_OVER)
        write_mid(SW / 2, y + 19, "Space to go on", 0xb8b0e8);
}
