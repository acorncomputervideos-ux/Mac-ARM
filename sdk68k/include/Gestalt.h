/*
 * Gestalt.h, for 68k programs built with Retro68 that were written for
 * Apple's interfaces. Original: everything is the Multiversal Interfaces'
 * (which Retro68 uses), plus two of Apple's names: the sound attribute bit
 * for SndPlayDoubleBuffer (Inside Macintosh: Sound, "Gestalt Selector and
 * Response Bits") and gestaltMacSE030, Apple's name for the machine type
 * the Multiversal Interfaces call gestaltMacSE30.
 */
#ifndef __GESTALT__
#define __GESTALT__
#include <MacTypes.h>   /* Ninefold's, which brings in Multiverse.h */

enum { gestaltSndPlayDoubleBuffer = 10, gestaltMacSE030 = gestaltMacSE30 };

#endif
