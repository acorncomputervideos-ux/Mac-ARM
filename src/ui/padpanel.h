#pragma once
/* The Controllers control panel, and what each control does in each program
 * (docs/CONTROLLERS.md). Kept in /boot/ninefold/controllers.txt. */
#include "gfx/gfx.h"
void padpanel_draw(rect_t r);
bool padpanel_click(rect_t r, int x, int y);         /* true: redraw */
bool padpanel_key(uint8_t ch, uint8_t vk);           /* true: redraw */
bool padpanel_changed(void);                         /* what it shows changed */
void padpanel_shut(void);                            /* its window is away */
void padpanel_idle(void);                            /* often, open or not: the map of the program in front */
/* Its pop-up menus: how many items (NULL: a line), where, which is ticked; 0: none there. Then what was chosen, from 0. */
int padpanel_popup(rect_t r, int x, int y, const char *items[24], rect_t *box, int *now);
void padpanel_chose(int item);
