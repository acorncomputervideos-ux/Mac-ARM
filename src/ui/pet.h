#pragma once
#include "gfx/gfx.h"
/*
 * Edwin, the desktop cat (0.94; docs/DESKTOP.md): black, with a white spot
 * under his neck. He walks along the tops of windows and the bottom of the
 * screen, jumps between them, washes, stretches, runs after the pointer now
 * and then, purrs when it strokes him, flops over when it bowls into him,
 * and naps on the Bin. Drawn over the windows, never in them, and clicks go
 * through him. "desktop.pet = off" sends him home. tools/edwin.py draws him.
 */
bool pet_on(void);
void pet_set_on(bool on);
void pet_feed(void);                    /* a fish: he comes for it from anywhere */
void pet_idle(rect_t bin);              /* call often, from the Finder; bin: the Bin's icon */
void pet_hide(void);                    /* until the next pet_idle */
