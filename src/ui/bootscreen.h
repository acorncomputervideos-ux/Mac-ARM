#pragma once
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
/* The ROM's fonts are loaded: the status line and the version are drawn
 * with them from now on (until then, only the bar shows). */
void bootscreen_fonts_ready(void);
/* From a thread: keeps the bar moving until the SD card has been read
 * (or found missing), up to a few seconds; the desktop comes next. */
void bootscreen_wait_for_storage(void);
