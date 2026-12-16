/*
 * Retrace.h, for 68k programs built with Retro68 that were written for
 * Apple's interfaces. Original: the Multiversal Interfaces (which Retro68
 * uses) declare all of it; this only gives the header its Apple name.
 */
#pragma once
#include <MacTypes.h>   /* Ninefold's, which brings in Multiverse.h */

/* Since 0.72. The type of a VBL task's routine by its Apple name
 * (Inside Macintosh: Processes, ch. 4). The routine gets its task in A0;
 * Multiverse.h types vblAddr as a plain ProcPtr. */
typedef ProcPtr VBLProcPtr;
