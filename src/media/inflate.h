#pragma once
/* Inflate and deflate (RFC 1951), and zlib's wrapper (RFC 1950).
 * Original code, for PNG pictures and .zip archives. */
#include "types.h"

/* Unpack raw deflate data. `*used` (may be NULL) gets the input bytes read.
 * Returns the bytes made, or -1: damaged, or more than `cap`. */
int64_t inflate_raw(const uint8_t *in, size_t len, uint8_t *out, size_t cap, size_t *used);
/* The same inside a zlib wrapper, whose checksum must match. */
int64_t inflate_zlib(const uint8_t *in, size_t len, uint8_t *out, size_t cap);

/* Pack into a zlib stream (fixed codes, matches found with a hash).
 * `work`: DEFLATE_WORK bytes. Returns the length, or 0 if `cap` is too
 * small (DEFLATE_BOUND(len) always does). */
#define DEFLATE_WORK (32768 * 4 * 2)
#define DEFLATE_BOUND(n) ((n) + (n) / 8 + 64)
size_t deflate_zlib(const uint8_t *in, size_t len, uint8_t *out, size_t cap, void *work);

uint32_t crc32_of(uint32_t crc, const uint8_t *p, size_t n);   /* start with 0 */
