#pragma once
/*
 * One program at a time (1.0; docs/INSTALLER.md): a package, NAME.nfapp,
 * made by tools/mkpackage.py, is a .zip of files at their places on the
 * card with a list of their SHA-256s, as an update is (update.h), but it
 * is installed at once, without restarting.
 *
 * Everything is unpacked into ninefold/Installing and read back before a
 * file in use is touched; then the files change places. An installation
 * that was cut off is finished by the next start-up. What a package
 * brought is written down in ninefold/Installed, so that it can go again.
 */
#include "types.h"

struct package_info {
    char name[64], version[16], by[64];
    char needs[16];                     /* the oldest Ninefold it runs on, or "" */
    char have[16];                      /* the version of it that is installed, or "" */
    char opens[200];                    /* its program: a path from the top of the card, or "" */
    char notes[1200];                   /* what is new: lines */
    uint32_t kb;
    int files;
};
/* 0, or an error; why[160] then says it in words. */
int package_look(const char *path, struct package_info *info, char *why);
/* The same for the i'th installed, or E_NOENT. */
int package_installed(int i, struct package_info *info);
/* Says whether the program at this path is running: nothing that is can be replaced. */
typedef bool (*package_running_fn)(const char *path);

/* On a thread of its own. false: something is being installed already. */
bool package_install(const char *path, package_running_fn running);
bool package_busy(uint32_t *done, uint32_t *total);     /* KB */
int package_result(char *why);          /* of the last one, when it is over */

int package_remove(const char *name, package_running_fn running, char *why);
void package_retired(void);             /* after an update: what Ninefold no longer has goes from the card */
bool package_finish(void);              /* at start-up: true if there was something to finish */
uint32_t package_changes(void);         /* goes up whenever files came or went */
