#pragma once
#include "types.h"
/* Kernel input for the Event Manager (see eventsrc.c). Call from the
 * Toolbox thread once the screen and QuickDraw are set up. */
void eventsrc_init(int screen_w, int screen_h);
/* Command-Option-Escape since the last call? */
bool eventsrc_take_anything(void);      /* Command-Space: Find Anything */
int eventsrc_take_force_quit(void);     /* events_force_keys, if they were pressed */
int eventsrc_take_special(void);         /* power, sleep, volume keys: HK_* (hidreport.h) or 0 */
