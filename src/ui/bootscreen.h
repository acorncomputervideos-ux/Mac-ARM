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
/* From a thread: keeps the bar moving until the SD card has been read
 * (or found missing), up to a few seconds; the desktop comes next. */
void bootscreen_wait_for_storage(void);
