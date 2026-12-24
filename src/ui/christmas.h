#pragma once
#include "gfx/gfx.h"
/*
 * Christmas (1.5; docs/DESKTOP.md): fairy lights under the menu bar, snow
 * that falls behind the windows and settles on the tops of them, and a hat
 * for Edwin. By itself from the 1st of December to the 6th of January, once
 * the computer knows the date; Special > Snow and Lights has it at any time.
 * "desktop.christmas": auto, on, or "off 2026": not that winter.
 * Drawn over the screen by gfx.c, never in it, and clicks go through it.
 */
bool christmas_on(void);
void christmas_set_on(bool on);
void christmas_idle(void);              /* call often, from the Finder */
void christmas_tread(int x, int y);     /* Edwin's feet are there */
int christmas_winter(uint32_t mac_secs);        /* the year its December is in, or 0: not that time of year */
