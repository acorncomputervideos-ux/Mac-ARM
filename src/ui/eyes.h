#pragma once
#include "types.h"
/* A pair of eyes beside the clock that watch the pointer (0.80;
 * docs/DESKTOP.md). "desktop.eyes = off" shuts them for good. */
#define EYES_W 40                       /* the room they take in the menu bar */
bool eyes_on(void);
void eyes_set_on(bool on);
void eyes_draw(void);
void eyes_idle(void);                   /* call often */
