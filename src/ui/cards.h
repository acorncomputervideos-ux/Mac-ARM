#pragma once
#include "gfx/gfx.h"
/*
 * The other widgets on the desktop, beside the clock (2.2; docs/DESKTOP.md):
 * the page of Note Pad that is open, the next things in Daybook, what is
 * playing, and how hungry Edwin is. Each can be dragged about; a click does
 * the useful thing; the little cross, while the pointer is over one, puts it
 * away. desktop.widgets = those shown; desktop.widget.NAME = "x y".
 */
enum card { CARD_DIARY, CARD_PLAYING, CARD_EDWIN, CARD_NOTES, CARDS };
bool card_on(int k);
void card_set_on(int k, bool on);
const char *card_name(int k);                   /* for the menu */
rect_t card_rect(int k);                        /* empty when it is off */
void card_move(int k, int x, int y);            /* kept on the screen; not saved */
void cards_save(void);
int  cards_at(int x, int y);                    /* -1: none */
bool card_cross(int k, int x, int y);           /* the cross is there */
void cards_hover(int k);                        /* the pointer is over that one, or -1 */
void cards_draw(void);                          /* straight to the screen, within the clip */
bool cards_idle(rect_t *again);                 /* true: draw that part again */
int32_t card_day(void);                         /* the day of what the diary shows, since 1904; 0: nothing */
int  card_player(void);                         /* the program that is playing, or -1 */
