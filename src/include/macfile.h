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
    bool single;                    /* an AppleSingle file (both forks inside), not AppleDouble */
    bool binhex;                    /* a BinHex file: the offsets are in its decoded bytes */
    char name[192];                 /* the Mac name (MacBinary), UTF-8; "" if none */
    int version;                    /* MacBinary 1, 2 or 3; AppleSingle/Double 1 or 2; BinHex 4 */
};

/* Read exactly n bytes at off; return 0, or a negative error. */
typedef int (*mf_reader)(void *ctx, uint64_t off, void *buf, uint32_t n);

/* An AppleDouble or AppleSingle file of `size` bytes. 0 or E_BADFS. */
int mf_apple_double(mf_reader rd, void *ctx, uint64_t size, struct mac_info *out);
/* A MacBinary file of `size` bytes. 0 or E_BADFS. */
int mf_macbinary(mf_reader rd, void *ctx, uint64_t size, struct mac_info *out);

/* A BinHex 4.0 file of `size` bytes: the header only (name, Finder
 * info, fork lengths), its CRC checked. 0 or E_BADFS. The forks are
 * encoded, so data_off and rsrc_off are places in the decoded bytes,
 * not in the file: read a fork with mf_binhex_fork. */
int mf_binhex(mf_reader rd, void *ctx, uint64_t size, struct mac_info *out);
/* Decode one fork of a BinHex file into out (cap bytes), checking every
 * CRC up to its end. The fork's length, or E_BADFS. */
int mf_binhex_fork(mf_reader rd, void *ctx, uint64_t size, bool rsrc, uint8_t *out, uint32_t cap);
/* Both forks at once, every CRC checked. 0 or E_BADFS. */
int mf_binhex_forks(mf_reader rd, void *ctx, uint64_t size, uint8_t *data, uint32_t dcap, uint8_t *rsrc, uint32_t rcap);
#define MF_BINHEX_MAX (64u << 20)       /* the most a fork may hold */

/* The header of an AppleDouble ("._") file: Finder info (type, creator,
 * flags, the icon's place; the rest zero) and a resource fork of
 * `rsrc_len` bytes, which follows the header in the file. A plain
 * version 2 file as RFC 1740 describes it, with two entries. */
#define MF_AD_HEADER 82
void mf_appledouble_header(uint8_t out[MF_AD_HEADER], uint32_t type, uint32_t creator, uint16_t flags,
                           int16_t loc_v, int16_t loc_h, uint32_t rsrc_len);

/* CRC-16/XMODEM (polynomial 0x1021, start 0), as MacBinary II uses. */
uint16_t mf_crc16(const uint8_t *p, int n);

#define MF_APPLESINGLE 0x00051600u
#define MF_APPLEDOUBLE 0x00051607u
