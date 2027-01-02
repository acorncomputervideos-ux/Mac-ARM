#pragma once
/* The keys of the switcher (2.3; src/ui/switcher.c): Command held and Tab,
 * as on a Mac, or Alt held and Tab, as on a PC; with Shift the other way
 * round. While the first is held they are nobody else's: the arrows
 * choose too, Q asks the chosen program to quit, Escape lets everything
 * be, and letting go goes there. Original code. */
#include "types.h"

enum tab_act { TAB_NONE, TAB_GO, TAB_CANCEL };
struct tab_news { int steps; bool quit; enum tab_act act; };

/* A key went down or up: its HID usage and the modifiers, in USB's order
 * (events.h). True: it was for the switcher. */
bool tab_key(uint8_t usage, uint32_t mods, bool down);
void tab_mods(uint32_t mods);           /* the modifiers are these now */
bool tab_held(void);
bool tab_fresh(void);                   /* something since the last tab_take */
/* What has happened since the last time. An act ends it. */
struct tab_news tab_take(void);
void tab_forget(void);
