#pragma once
#include "types.h"

/* User settings in /boot/ninefold/settings.txt: "key = value" lines,
 * '#' comments. Unknown lines and comments are kept when saving. */
#define SETTINGS_PATH "/boot/ninefold/settings.txt"

int settings_load(void);                 /* 0, or an error (defaults used) */
const char *settings_get(const char *key, const char *def);
uint32_t settings_get_hex(const char *key, uint32_t def);
void settings_set(const char *key, const char *value);
void settings_only(const char *const *starts, int n);      /* forget the others */
void settings_hold(void);                /* never save again: the file has been put back from a backup, and counts after a restart */
int settings_save(void);                 /* 0, or an error such as E_RDONLY */
