#pragma once
#include "gfx/gfx.h"
#include "toolbox/theme.h"

/*
 * The Control Strip (0.72; docs/DESKTOP.md): a row of small buttons at
 * the bottom left of the desktop, under the windows. The desktop draws
 * it (ctlstrip_draw, inside its own clip) and passes clicks on it here;
 * what a button does is up to the desktop (enum strip_tile).
 */
enum strip_tile { STRIP_NONE = -1, STRIP_TAB, STRIP_PROGRAMS, STRIP_SOUND, STRIP_NETWORK, STRIP_SHARING, STRIP_DISK,
                  STRIP_ACTIVITY, STRIP_THEME, STRIP_PICTURE, STRIP_KEYBOARD, STRIP_CAMERA, STRIP_CAT, STRIP_SLEEP, STRIP_NTILES };

/* On the desktop itself: a round-cornered box, a of 256 solid (1.3) */
void desk_box(rect_t r, int radius, struct shade s, int a);
bool ctlstrip_shown(void);              /* "desktop.controlstrip" is not "off" */
rect_t ctlstrip_rect(void);             /* all of it, as drawn now (collapsed or not) */
int ctlstrip_room(void);                /* pixels at the left it needs when open (0: hidden) */
rect_t ctlstrip_tile_rect(int tile);
void ctlstrip_draw(void);
int ctlstrip_hit(int x, int y);         /* enum strip_tile */
void ctlstrip_toggle(void);             /* collapse or open */
void ctlstrip_press(int tile, bool down);
bool ctlstrip_changed(void);            /* call every 2 s: a light or the activity graph changed */
