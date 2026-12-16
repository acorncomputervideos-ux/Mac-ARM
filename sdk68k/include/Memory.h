/*
 * Memory.h, for 68k programs built with Retro68 that were written for
 * Apple's interfaces. Original: everything is the Multiversal Interfaces'
 * (which Retro68 uses), plus the addressing modes for SwapMMUMode, false32b
 * and true32b (Inside Macintosh: Memory, chapter 4).
 */
#ifndef __MEMORY__
#define __MEMORY__
#include <MacTypes.h>   /* Ninefold's, which brings in Multiverse.h */

enum { false32b = 0, true32b = 1 };

#endif
