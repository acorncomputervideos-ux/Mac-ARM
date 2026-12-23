#pragma once
/* The Apple menu's items: the programs in ninefold/Apple Menu Items
 * (applemenu.c; docs/DESKTOP.md). */
#include "toolbox/menus.h"

int ami_count(void);
/* The path of the item called `name` (case ignored), if there is one */
bool ami_path(const char *name, char *path, int cap);
/* Lists the items at the end of an Apple menu, after a line (once) */
void ami_extend(MenuHandle m);
/* The memory from lo to hi goes, with any menus that were in it */
void ami_forget(uint32_t lo, uint32_t hi);
/* A MenuSelect result that is one of them: asks the Finder to open it
 * and is true (the program never sees it) */
bool ami_choose(int32_t result);
