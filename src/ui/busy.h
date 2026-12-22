#pragma once
/*
 * The busy pointer (0.84; original code and artwork): an hourglass. It
 * shows by itself when the program that is running has not asked for
 * events for half a second, and for as long as something asks for it.
 */
#include "types.h"

void busy_init(void);                   /* starts the thread that turns it */
/* The desktop's thread comes to wait for input (true), or has something
 * to do again (false). */
void busy_rest(bool rest);
void busy_watch(bool on);               /* a program set the system's watch pointer, or another */
void busy_hold(bool on);                /* a long job of the Finder's own begins, ends (they nest) */
