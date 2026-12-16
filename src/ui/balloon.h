#pragma once
#include "gfx/gfx.h"

/*
 * Help balloons (0.72; docs/DESKTOP.md). With Help > Show Balloons on,
 * the desktop says what is under the pointer in a balloon drawn as a gfx
 * overlay, so it never touches what windows have drawn.
 */
bool balloon_on(void);
void balloon_set_on(bool on);
/* Point at (x, y) with text (NULL or "": no balloon). Redrawn only when
 * the text or the place changes. */
void balloon_show(int x, int y, const char *text);
void balloon_hide(void);
