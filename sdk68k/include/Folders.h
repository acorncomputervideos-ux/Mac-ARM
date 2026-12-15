/*
 * The Folder Manager's constants, for programs built with Retro68 to run
 * on Ninefold. Original; Retro68's Multiversal Interfaces declare
 * FindFolder (_AliasDispatch, selector 0) and the folder types, and these
 * add the names "Inside Macintosh: Files" gives for its other parameters.
 */
#ifndef __FOLDERS__
#define __FOLDERS__
#include <MacTypes.h>

enum { kOnSystemDisk = -32768 };              /* $8000: the start-up volume */
enum { kCreateFolder = true, kDontCreateFolder = false };

#endif
