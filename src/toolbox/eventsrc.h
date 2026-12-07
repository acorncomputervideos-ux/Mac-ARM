#pragma once
/* Kernel input for the Event Manager (see eventsrc.c). Call from the
 * Toolbox thread once the screen and QuickDraw are set up. */
void eventsrc_init(int screen_w, int screen_h);
void eventsrc_set_tracking(int level);      /* mouse speed: 0 slow, 1 normal, 2 fast */
