#pragma once
/*
 * Software Update (0.997; docs/UPDATE.md): a new Ninefold from a file, made
 * by tools/mkupdate.py, on the start-up disk or a USB disk.
 *
 * Preparing unpacks what is different into ninefold/Update, checks it
 * against the SHA-256 the update's list gives and reads it back from the
 * card; nothing in use is touched. Installing, as the computer restarts,
 * exchanges each file with the one it replaces (fat_exchange), the kernel
 * last, so that the card can be started from at every moment. An
 * installation that was cut off is finished by the next start-up. What was
 * replaced stays in "ninefold/Previous System", to go back to.
 */
#include "types.h"

enum update_state {
    UPDATE_IDLE,
    UPDATE_LOOKING,
    UPDATE_NONE,                        /* no update file anywhere */
    UPDATE_FOUND,                       /* one, of `version`, at `where` */
    UPDATE_PREPARING,
    UPDATE_READY,                       /* restart to install it */
};
struct update_status {
    enum update_state state;
    char version[16];                   /* the update's */
    char where[200];                    /* "Documents on NINEBOOT" */
    char notes[1200];                   /* what is new: lines */
    char error[160];                    /* why the last thing asked for wasn't done, or "" */
    char previous[16];                  /* the version kept on the card, or "" */
    uint32_t done, total;               /* preparing: KB */
    uint32_t changed;                   /* files that will be replaced or added */
};
void update_get_status(struct update_status *s);
void update_look(void);                 /* on a thread of its own */
void update_prepare(void);              /* the same, for the one found */

/* As versions go: 0.99, 0.991, 0.997, 1.0. */
int update_compare(const char *a, const char *b);

/* Nothing else may be running. `version`: what is installed when it is
 * done. 0, or an error: then everything is as it was. */
enum update_what { UPDATE_INSTALL, UPDATE_SWITCH /* to the previous version, or back from it */ };
int update_apply(enum update_what what, char *version, size_t cap, void (*progress)(int done, int total));
/* A program ("Applications/...") this version does without: kept with the
 * version before, so that going back brings it back. False: it wasn't. */
bool update_keep_gone(const char *path);
/* At start-up: finish what was cut off. True if there was something, and
 * the computer should start again (*r: how it went). */
bool update_finish(char *version, size_t cap, int *r);
