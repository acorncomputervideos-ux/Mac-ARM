#pragma once
/*
 * Helpers: a program's own work on the other cores (Ninefold 2.2; its own
 * calls; docs/NATIVE.md). A program runs on core 0 with the desktop and
 * everybody else. One that has a great deal to work out (a film) can have
 * up to three helpers, one on each of the other cores.
 *
 * A helper calls `step` again and again: a small piece of work, a few
 * thousandths of a second at most, and true if there was any to do; after
 * false it rests for a moment. It may use floating point and NEON. It may
 * not call the Toolbox, or anything else in this list: only its own code,
 * memory the program has, and memset, memcpy, memmove, memcmp and strlen.
 * It has a stack of 64 KB.
 */
#include "toolbox/mactypes.h"

/* How many there now are (0: none to be had). One program at a time. */
int16_t NFHelpersStart(bool (*step)(void *about, int16_t which), void *about, int16_t most);
void NFHelpersStop(void);               /* when this returns, none is in `step` */
int16_t NFHelpers(void);                /* fewer than there were: one came to grief, and is gone */
/* Memory outside the program's heap, for what would not fit there; NULL:
 * there isn't as much. Let go when the program ends, if not before. */
void *NFBorrow(int32_t bytes);
void NFGiveBack(void *p);

/* For what goes by the clock, such as a film. */
int64_t NFMicros(void);                 /* millionths of a second since it was switched on */
void NFRest(int32_t micros);            /* do nothing for so long, while the disk gets on with it */
void NFStir(void);                      /* as if a key had been pressed: the screen saver and sleep wait. Every few seconds, while somebody is watching */
int64_t NFFileSize(const char *path);   /* bytes, for a file of over 2 GB too; -1: it isn't there */

/* ---- native ---- */
void nfhelp_owner_ended(int process);
bool nfhelp_fault(void);                /* from the exception handler: it was a helper's (then it doesn't return) */
