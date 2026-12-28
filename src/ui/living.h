#pragma once
#include "gfx/gfx.h"
/*
 * The Living Desktop (1.4; docs/DESKTOP.md): the colours of sky.h for now,
 * painted again a little at a time and changed once a minute, with drops
 * on the glass when it rains and flakes when it snows.
 */
const uint32_t *living_pixels(void);            /* screen.w x screen.h; NULL: no memory. The first call paints it all */
struct sky_when;
void living_now(struct sky_when *t);            /* what it is painted for */
void living_stop(void);                         /* gives the memory back */
void living_drops(rect_t r);                    /* over what appearance_draw has drawn there */
/* Call often while it shows. repaint: a part of the desktop that changed. */
void living_idle(void (*repaint)(rect_t r));
