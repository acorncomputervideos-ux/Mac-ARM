#pragma once
/* Toolbox start-up (kernel side). */
#include "toolbox/fonts.h"

#define GUEST_MEMORY_MB 32
#define SYSTEM_ZONE_START 0x10000   /* below: reserved for low-memory globals */

void toolbox_init(void);            /* kernel_main: guest memory + system zone */
/* Open the system resource file (fonts...) once a volume is mounted. Call
 * from the Toolbox thread (the desktop). Returns true when it is open. */
bool toolbox_open_system(void);
