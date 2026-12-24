#pragma once
/*
 * Soft shadows (1.3). Under every window that has a shadow, and an open
 * menu, the screen is darkened as it is put together (gfx.c); nothing of
 * them is ever in the back buffer. Original code.
 */
#include "types.h"
#include "toolbox/mactypes.h"

#define SHADOW_REACH 18                 /* how far one goes */

/* How strong (0..255) the shadow of a box is at x, y, both counted from the
 * box's top left; front: the active window's, deeper. */
int shadow_at(int x, int y, int w, int h, bool front);
/* A map of the w x h screen: how much each pixel is darkened, by the windows
 * there are now. lo, hi: in each row, from where to where any is. */
void shadow_map(uint8_t *map, int16_t *lo, int16_t *hi, int w, int h, int top);
void shadows_init(void);                /* from now on windows have soft shadows */
