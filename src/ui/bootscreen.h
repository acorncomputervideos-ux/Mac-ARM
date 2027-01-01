#pragma once
#include "types.h"
/*
 * The start-up screen: the Ninefold OS logo, a progress bar and a line
 * saying what is happening, from the moment the framebuffer is up until
 * the desktop draws over it.
 */

/* Draws the screen. Call once the back buffer is ready. */
void bootscreen_begin(void);
/* Moves the bar to `percent` (it never goes back) and shows `what`. */
void bootscreen_step(int percent, const char *what);
/* Adds a part's icon to the row along the bottom: it has started. The
 * order is boot_icons[] in boot_art.h (tools/bootart.py BOOT_ICONS). */
enum boot_part { BOOT_PART_CPU, BOOT_PART_SOUND, BOOT_PART_USB, BOOT_PART_STORAGE, BOOT_PART_NETWORK, BOOT_NPARTS };
void bootscreen_part(enum boot_part part);
/* About This Computer's logo (the lockup, 150 wide): its size, and drawn
 * with its top-left at x, y over a solid colour, with ui_blit. */
void bootscreen_about_logo_size(int *w, int *h);
void bootscreen_about_logo(int x, int y, uint32_t bg);
enum { BOOT_LOGO_W = 440, BOOT_LOGO_H = 310 };
void bootscreen_logo(uint32_t *px);                     /* the large one, 0xAARRGGBB, for the welcome (1.9) */
/* The same for the maker's wordmark, at the foot of it. */
void bootscreen_maker_size(int *w, int *h);
void bootscreen_maker(int x, int y, uint32_t bg);
/* The ROM's fonts are loaded: the status line and the version are drawn
 * with them from now on (until then, only the bar shows). */
void bootscreen_fonts_ready(void);
/* From a thread: keeps the bar moving until the SD card has been read
 * (or found missing), up to a few seconds; the desktop comes next. */
void bootscreen_wait_for_storage(void);

/* Restart and Shut Down (0.75): the logo with "Restarting..." (returns
 * after a moment), or the shutting-down screens and then, for a few
 * seconds, "It is now safe to switch off your computer." with the happy
 * computer asleep under a night sky, and the power off (never returns). */
void bootscreen_restarting(void);
void bootscreen_installing(int done, int total);      /* total 0: the screen, before the first */
void bootscreen_goodbye(void) __attribute__((noreturn));
