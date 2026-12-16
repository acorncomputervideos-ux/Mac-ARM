/*
 * Sound.h, for 68k programs built with Retro68 that were written for
 * Apple's interfaces. Original: everything is the Multiversal Interfaces'
 * (which Retro68 uses), plus the channel initialization options, values
 * from Inside Macintosh: Sound (chapter 2).
 */
#ifndef __SOUND__
#define __SOUND__
#include <MacTypes.h>   /* Ninefold's, which brings in Multiverse.h */

enum { initChanLeft = 0x02, initChanRight = 0x03, initNoInterp = 0x04, initNoDrop = 0x08,
       initMono = 0x80, initStereo = 0xC0 };

/* Since 0.72. Sample rates as Fixed (Inside Macintosh: Sound, ch. 2:
 * 22254.54545 and 11127.27273 Hz, the Macintosh's own, and the standard
 * ones), and middle C's MIDI note number for a sound's baseFrequency. */
enum { rate44khz = (long)0xAC440000, rate48khz = (long)0xBB800000, rate22050hz = 0x56220000,
       rate22khz = 0x56EE8BA3, rate11khz = 0x2B7745D1, rate11025hz = 0x2B110000,
       rate16khz = 0x3E800000, rate8khz = 0x1F400000 };
enum { kMiddleC = 60 };

#endif
