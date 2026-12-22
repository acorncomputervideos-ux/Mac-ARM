#pragma once
#include "types.h"
/* PNG pictures (original code, from the PNG specification, W3C/ISO 15948). */
bool png_is_png(const uint8_t *d, uint32_t len);
/* As image_decode: kmalloc'd 0x00RRGGBB pixels. Transparency is blended
 * onto white. Every colour type, depth and interlacing. */
int png_decode(const uint8_t *d, uint32_t len, uint32_t **px, int *w, int *h);
/* The same, with how clear each pixel is (0 solid - 255 clear) in its top
 * byte: over another colour it is colour - clear + other * clear / 255. */
int png_decode_clear(const uint8_t *d, uint32_t len, uint32_t **px, int *w, int *h);
/* 24-bit PNG of w x h 0xRRGGBB pixels, into a kmalloc'd buffer. */
int png_encode(const uint32_t *px, int w, int h, int stride, uint8_t **out, uint32_t *len);
