#pragma once
/*
 * The desktop database: which applications are on the mounted volumes,
 * and the icons their bundles give their documents.
 *
 * Modelled on the Desktop Manager ("Inside Macintosh: Files", chapter 9):
 * dt_get_appl answers what PBDTGetAPPL does (where is the application with
 * this creator?), dt_get_icon what PBDTGetIcon does (the icon a creator
 * gives a file type). These are Ninefold's own calls, not that API, and
 * the database is Ninefold's own: it is built by scanning the volumes, in
 * memory, and does not read or write the Finder's "Desktop DB" and
 * "Desktop DF" files, whose format Apple did not publish. Original code.
 *
 * The scan runs a few folders at a time (dt_step), between events. Every
 * mounted volume is scanned once, the volumes mounted later as well.
 * Kernel only: it uses the VFS and OpenResFilePath.
 */
#include "toolbox/icons.h"
#include "vfs.h"

#define DT_MAX_APPS 256                   /* applications remembered */
#define DT_MAX_FOLDERS 8192               /* folders scanned per volume */
#define DT_MAX_DEPTH 24                   /* folder levels below a volume's root */

/* Forget everything (and stop scanning). */
void dt_reset(void);

/* Scan up to `folders` folders. Returns the number scanned: 0 when there
 * is nothing left to do. Notices newly mounted volumes by itself. */
int dt_step(int folders);
bool dt_some(void);             /* a little of it: one folder read, or one thing in it looked at; false: there is no more */
bool dt_scanning(void);

/* Changes each time the database learns an application, so a window can
 * tell when its documents' icons may have changed. */
uint32_t dt_generation(void);

/* Record the application at `path` (its directory entry `d`): reads its
 * bundle. Done by the scan, and by a Finder window that comes across an
 * application first. Returns its signature, or 0 if it has no bundle. */
uint32_t dt_add_appl(const char *path, const struct vfs_dirent *d);

/* The application's own icon (or the custom one it was given), kept since
 * it was recorded, so that a window full of programs opens at once. It is
 * recorded first if it must be. *ic: NULL if it has none; good until the
 * next call. False: it could not be recorded (no signature, or too many). */
bool dt_appl_icon(const char *path, const struct vfs_dirent *d, const struct icon32 **ic);

/* The application with signature `creator`: its path, preferring one on
 * the volume `prefer` (a vfs volume index; -1 for any). An application no
 * longer where it was recorded is forgotten. */
bool dt_get_appl(uint32_t creator, int prefer, char *path, int cap);

/* The icon the application `creator` gives files of `type`: false if
 * there is no such application, or its bundle has no icon for the type. */
bool dt_get_icon(uint32_t creator, uint32_t type, int prefer, struct icon32 *out);

/* What it knows, for Get Info. */
struct dt_stats {
    int apps;                 /* applications */
    int folders;              /* folders scanned */
    int volumes;              /* volumes finished */
    int pending;              /* folders waiting */
    int skipped;              /* folders left out (limits) */
};
void dt_stats(struct dt_stats *s);
