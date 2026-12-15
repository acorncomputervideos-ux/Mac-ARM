/*
 * Toolbox routines that Apple's interface libraries supplied as glue
 * rather than as traps, for 68k programs built with Retro68 to run on
 * Ninefold (Retro68's Multiversal Interfaces declare them but have no
 * code for them). Original. Ninefold keeps the low-memory globals they
 * read (src/mac68k/dispatch.c).
 */
#include <MacTypes.h>

/* the double-click interval and the caret's blink time, in ticks: the
 * globals DoubleTime ($2F0) and CaretTime ($2F4) ("Inside Macintosh:
 * Macintosh Toolbox Essentials", chapter 2) */
pascal LONGINT GetDblTime(void) { return *(volatile LONGINT *)0x2F0; }
pascal LONGINT GetCaretTime(void) { return *(volatile LONGINT *)0x2F4; }
