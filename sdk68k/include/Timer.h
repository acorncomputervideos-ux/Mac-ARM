/*
 * Timer.h, for 68k programs built with Retro68 that were written for
 * Apple's interfaces. Original: everything is the Multiversal Interfaces'
 * (which Retro68 uses), plus TimerUPP: on the 68k a Time Manager task's
 * routine is a plain procedure pointer (Inside Macintosh: Processes,
 * chapter 3).
 */
#ifndef __TIMER__
#define __TIMER__
#include "Multiverse.h"

typedef ProcPtr TimerUPP;

#endif
