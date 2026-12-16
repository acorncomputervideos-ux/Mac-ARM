/*
 * Lists.h, for 68k programs built with Retro68 that were written for
 * Apple's interfaces. Original: the Multiversal Interfaces (which Retro68
 * uses) declare the List Manager; this only gives the header its Apple
 * name.
 */
#pragma once
#include <MacTypes.h>

/* Since 0.72. LLastClick gives a Cell (Inside Macintosh: More Macintosh
 * Toolbox, ch. 4); Multiverse.h declares it as returning a LONGINT, the
 * same four bytes on the stack, v in the high word. This gives the Cell. */
static __inline__ Cell Ninefold_LLastClick(ListHandle list)
{
    LONGINT r = LLastClick(list);
    Cell c;
    c.v = (short)(r >> 16);
    c.h = (short)r;
    return c;
}
#define LLastClick(l) Ninefold_LLastClick(l)
