#pragma once
#include "gfx/gfx.h"
/*
 * Bramble, the desktop hedgehog (0.80; docs/DESKTOP.md). It trots along
 * the tops of windows and the bottom of the screen, jumps between them,
 * chases the pointer now and then, rolls up when the pointer bowls into
 * it, and naps on the Bin. Drawn over the windows, never in them, and
 * clicks go through it. "desktop.pet = off" sends it home.
 */
bool pet_on(void);
void pet_set_on(bool on);
void pet_idle(rect_t bin);              /* call often, from the Finder; bin: the Bin's icon */
void pet_hide(void);                    /* until the next pet_idle */
