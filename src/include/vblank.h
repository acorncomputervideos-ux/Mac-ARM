#pragma once
/*
 * When the display begins each picture (2.2.2; docs/GRAPHICS.md). The
 * firmware says so, if it is asked and can: that is measured at start-up
 * and only believed if it agrees with the display's own timing. From then
 * on a tick is one picture, as on a Macintosh, and large changes go to the
 * display between two pictures. Otherwise nothing is different.
 */
#include "types.h"

/* `wait` returns when the next picture begins (false: it can't); a picture
 * is `pixels` long, blanks and all, at `khz`. True: it is to be believed. */
bool vblank_learn(uint32_t pixels, uint32_t khz, bool (*wait)(void), uint64_t (*now)(void));
/* One more, measured: when a picture seemed to begin. */
void vblank_seen(uint64_t at_us);
bool vblank_on(void);
uint64_t vblank_next(uint64_t now_us);          /* the first that begins at that time or after it */
uint64_t vblank_last(uint64_t now_us);          /* and the one before that, or at it */
bool vblank_ticks(void);                        /* the display's rate is such that a tick can be a picture */
uint32_t vblank_tick(uint64_t us);              /* TickCount then; without vblank_ticks, by the clock */
uint64_t vblank_tick_at(uint64_t tick);         /* when that tick begins */
