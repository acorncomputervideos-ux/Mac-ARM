/*
 * Patches.h, for 68k programs built with Retro68 that were written for
 * Apple's interfaces. Original: the Multiversal Interfaces (which Retro68
 * uses) declare the Trap Manager's routines and TrapType's values
 * (kOSTrapType, kToolboxTrapType) and _Unimplemented; Inside Macintosh:
 * Operating System Utilities, chapter 8, names the two kinds OSTrap and
 * ToolTrap, which is what such programs use.
 */
#ifndef __PATCHES__
#define __PATCHES__
#include <MacTypes.h>   /* Ninefold's, which brings in Multiverse.h */

enum { OSTrap = kOSTrapType, ToolTrap = kToolboxTrapType };

#endif
