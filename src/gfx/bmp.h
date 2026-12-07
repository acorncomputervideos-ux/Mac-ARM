#pragma once
#include "types.h"

/* Decode an uncompressed Windows/OS2-style BMP (1, 4, 8, 24 or 32 bits per
 * pixel) into a kmalloc'd array of 0xRRGGBB pixels, top row first. */
int bmp_decode(const uint8_t *data, uint32_t len, uint32_t **px, int *w, int *h);
