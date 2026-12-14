#pragma once
#include "types.h"

/* A picture file, BMP or JPEG by its contents, as kmalloc'd 0xRRGGBB
 * pixels, top row first (gfx/bmp.h, gfx/jpeg.h). */
int image_decode(const uint8_t *data, uint32_t len, uint32_t **px, int *w, int *h);
