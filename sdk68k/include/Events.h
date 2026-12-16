/*
 * Events.h, for 68k programs built with Retro68 that were written for
 * Apple's interfaces. Original: everything is the Multiversal Interfaces'
 * (which Retro68 uses), plus KeyMap, the 128-bit map of the keys that
 * GetKeys fills in (Inside Macintosh: Macintosh Toolbox Essentials,
 * chapter 2), as 16 bytes, which is what the Multiversal GetKeys takes.
 */
#ifndef __EVENTS__
#define __EVENTS__
#include <MacTypes.h>   /* Ninefold's, which brings in Multiverse.h */

typedef unsigned char KeyMap[16];

#endif
