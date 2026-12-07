#pragma once
#include "types.h"

/* Mac files on file systems without forks: the formats Macs use to keep
 * a resource fork and Finder info on FAT, on servers and in archives.
 *
 *  AppleDouble  the data fork is the file itself; "._name" beside it holds
 *               the resource fork and the Finder info. macOS writes these
 *               whenever it copies a Mac file to a FAT32 card.
 *  AppleSingle  one file holding both forks and the Finder info.
 *  MacBinary    one file: a 128-byte header (name, type, creator, fork
 *               lengths), the data fork, then the resource fork, each
 *               padded to 128 bytes. Versions I, II (with a CRC) and III.
 *
 * Original code from the published formats: "AppleSingle/AppleDouble
 * Formats for Foreign Files Developer's Note" (Apple, 1990; RFC 1740),
 * and the MacBinary I, II and III format descriptions. Parsing only reads
 * through a callback, so it runs on any volume and in host tests. */

struct mac_info {
    uint32_t type, creator;         /* Finder info; 0 if none */
    uint16_t finder_flags;
    int16_t loc_v, loc_h;           /* the icon's place in its window */
    uint64_t data_off, data_len;    /* AppleSingle / MacBinary: where the data fork is */
    uint64_t rsrc_off, rsrc_len;    /* where the resource fork is (len 0: none) */
    bool has_data;                  /* the data fork is inside this file */
    char name[192];                 /* the Mac name (MacBinary), UTF-8; "" if none */
    int version;                    /* MacBinary 1, 2 or 3; AppleSingle/Double 1 or 2 */
};

/* Read exactly n bytes at off; return 0, or a negative error. */
typedef int (*mf_reader)(void *ctx, uint64_t off, void *buf, uint32_t n);

/* An AppleDouble or AppleSingle file of `size` bytes. 0 or E_BADFS. */
int mf_apple_double(mf_reader rd, void *ctx, uint64_t size, struct mac_info *out);
/* A MacBinary file of `size` bytes. 0 or E_BADFS. */
int mf_macbinary(mf_reader rd, void *ctx, uint64_t size, struct mac_info *out);

/* CRC-16/XMODEM (polynomial 0x1021, start 0), as MacBinary II uses. */
uint16_t mf_crc16(const uint8_t *p, int n);

#define MF_APPLESINGLE 0x00051600u
#define MF_APPLEDOUBLE 0x00051607u
