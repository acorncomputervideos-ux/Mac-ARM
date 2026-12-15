/*
 * Sound.h, for 68k programs built with Retro68 that were written for
 * Apple's interfaces. Original: everything is the Multiversal Interfaces'
 * (which Retro68 uses), plus the channel initialization options, values
 * from Inside Macintosh: Sound (chapter 2).
 */
#ifndef __SOUND__
#define __SOUND__
#include "Multiverse.h"

enum { initChanLeft = 0x02, initChanRight = 0x03, initNoInterp = 0x04, initNoDrop = 0x08,
       initMono = 0x80, initStereo = 0xC0 };

#endif
