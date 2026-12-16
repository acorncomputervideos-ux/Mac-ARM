#pragma once
#include "gfx/gfx.h"

/*
 * The Control Strip (0.72; docs/DESKTOP.md): a row of small buttons at
 * the bottom left of the desktop, under the windows. The desktop draws
 * it (ctlstrip_draw, inside its own clip) and passes clicks on it here;
 * what a button does is up to the desktop (enum strip_tile).
 */
enum strip_tile { STRIP_NONE = -1, STRIP_TAB, STRIP_SOUND, STRIP_NETWORK, STRIP_THEME, STRIP_SLEEP, STRIP_NTILES };

bool ctlstrip_shown(void);              /* "desktop.controlstrip" is not "off" */
rect_t ctlstrip_rect(void);             /* all of it, as drawn now (collapsed or not) */
rect_t ctlstrip_tile_rect(int tile);
void ctlstrip_draw(void);
int ctlstrip_hit(int x, int y);         /* enum strip_tile */
void ctlstrip_toggle(void);             /* collapse or open */
void ctlstrip_press(int tile, bool down);
bool ctlstrip_changed(void);            /* the network light changed since the last draw */
