#pragma once
/* Toolbox start-up (kernel side). */
#include "toolbox/fonts.h"

/* 0.79: 96 MB for the system heap (programs' partitions live in it), up
 * from 32 MB: with a dozen and more programs open, the last ones no
 * longer fitted. Every Pi this runs on has 1 GB or more. */
#define GUEST_MEMORY_MB   112
#define SYSTEM_ZONE_START 0x00010000   /* below: reserved for low-memory globals */
#define SYSTEM_ZONE_END   0x06000000   /* 96 MB system heap */
#define SCREEN_BUFFER     0x06000000   /* up to 16 MB: the screen's pixels (Mac xRGB) */

void toolbox_init(void);            /* kernel_main: guest memory + system zone */
/* Native pointer to the screen back buffer in guest memory (NULL if
 * `bytes` does not fit). The screen PixMap's baseAddr is SCREEN_BUFFER. */
void *toolbox_screen_buffer(uint32_t bytes);
/* Open the system resource file (fonts...) once a volume is mounted. Call
 * from the Toolbox thread (the desktop). Returns true when it is open. */
bool toolbox_open_system(void);
/* The built-in resources in the kernel image (menus, window templates):
 * the bottom of the resource chain, like a Mac's ROM resources. */
bool toolbox_open_rom(void);
/* QuickDraw on the screen back buffer: the screen PixMap and the QDGlobals
 * (InitGraf). Returns false if the screen is not in guest memory. */
bool toolbox_init_quickdraw(int w, int h, int rowbytes);
