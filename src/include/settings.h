#pragma once
#include "types.h"

/* User settings in /boot/ninefold/settings.txt: "key = value" lines,
 * '#' comments. Unknown lines and comments are kept when saving. */
#define SETTINGS_PATH "/boot/ninefold/settings.txt"

int settings_load(void);                 /* 0, or an error (defaults used) */
const char *settings_get(const char *key, const char *def);
uint32_t settings_get_hex(const char *key, uint32_t def);
void settings_set(const char *key, const char *value);
int settings_save(void);                 /* 0, or an error such as E_RDONLY */
