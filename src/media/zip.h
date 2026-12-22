#pragma once
/* What is in a .zip archive (original code, from PKWARE's APPNOTE). The
 * whole file is in memory. */
#include "types.h"

struct zip_entry {
    char path[256];                     /* UTF-8, parts joined by "/", each safe on FAT; "" for one to leave out */
    bool dir;
    uint32_t method, crc;
    uint32_t packed, size;
    uint32_t at;                        /* its data in the file */
    bool locked;                        /* encrypted */
};
/* The number of entries and where their list starts; -1: not an archive,
 * or damaged, or larger than 4 GB (Zip64). */
int zip_open(const uint8_t *d, uint32_t len, uint32_t *list);
/* The entry at *list, which moves on to the next. False: damaged. */
bool zip_next(const uint8_t *d, uint32_t len, uint32_t *list, struct zip_entry *e);
/* Its bytes into out (e->size long): 0, or why not. */
enum { ZIP_OK, ZIP_LOCKED, ZIP_METHOD, ZIP_DAMAGED };
int zip_unpack(const uint8_t *d, uint32_t len, const struct zip_entry *e, uint8_t *out);
