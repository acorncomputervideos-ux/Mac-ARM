#pragma once
#include "types.h"

/* Decode a JPEG (baseline or progressive, Huffman-coded, 8-bit, greyscale
 * or three components, any sampling) into a kmalloc'd array of 0xRRGGBB
 * pixels, top row first, as bmp_decode does. 0, E_INVAL for a file it
 * can't read (lossless, arithmetic-coded, CMYK, damaged), or E_NOMEM. */
int jpeg_decode(const uint8_t *data, uint32_t len, uint32_t **px, int *w, int *h);

/* Does data start like a JPEG (SOI then a marker)? */
bool jpeg_is_jpeg(const uint8_t *data, uint32_t len);
