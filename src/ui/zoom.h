#pragma once
#include "gfx/gfx.h"

/* The outlines that grow out of what was opened into its window (0.992;
 * docs/DESKTOP.md). */
void zoom_init(void);
void zoom_from(rect_t r);       /* the next window shown grows out of `r` (screen) */
void zoom_from_pointer(void);   /* ...or, if nothing said so already, out of what is under the pointer */
void zoom_cancel(void);         /* nothing will open after all */
