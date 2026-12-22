#pragma once
#include "types.h"
/* Pictures of the screen (0.80; docs/DESKTOP.md): Command-Shift-3 takes
 * the whole screen, Command-Shift-4 an area dragged out with the pointer.
 * eventsrc.c offers each key and click here first, so they work in every
 * program, menus down and all. */
void shot_screen(void);                         /* the whole screen, now */
void shot_area_begin(void);                     /* the pointer becomes a cross */
bool shot_choosing(void);                       /* an area is being chosen: input is ours */
void shot_button(bool down);                    /* while choosing */
void shot_cancel(void);
void shot_present(void);                        /* gfx_present, with the area's outline */
bool shot_take_error(char *buf, int cap);       /* one that couldn't be saved */
