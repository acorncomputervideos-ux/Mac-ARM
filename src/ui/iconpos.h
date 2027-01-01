#pragma once
/*
 * Where the user put icons: a path's icon position in its folder's
 * window, kept in memory and saved as text in ninefold/positions.txt on
 * the boot volume, one "h v path" line each. It works for every volume,
 * read-only HFS images included, without writing to them, and leaves no
 * files in the folders themselves. Original code.
 *
 * (A Mac keeps positions in each file's Finder info. Ninefold reads those
 * (vfs_dirent loc_v, loc_h) but does not write Finder info yet; a
 * position set here wins over one read from the disk.)
 */
#include "types.h"

#define ICONPOS_FILE "/boot/ninefold/positions.txt"
#define ICONPOS_MAX 4096

bool iconpos_get(const char *path, int16_t *h, int16_t *v);
void iconpos_set(const char *path, int16_t h, int16_t v);
/* `path` was deleted: forget it and everything inside it. */
void iconpos_forget(const char *path);
/* Its own place only, not those inside it: it was asked to fall in line. */
void iconpos_drop(const char *path);
/* `from` was moved to `to`: what is inside it keeps its place; it gets a
 * new one in its new folder. */
void iconpos_moved(const char *from, const char *to);
/* Write the file if anything changed. 0 or a vfs error. */
int iconpos_save(void);
/* Forget everything; the file is read again when next needed. */
void iconpos_reset(void);
int iconpos_count(void);
