#pragma once
/* Icons as the look wants them (2.0): 32 pixels across as ever, or, in
 * Porcelain and Nocturne, 48, from art/icons/pack.bin (tools/iconpack.py).
 * One the pack doesn't know, a program's from elsewhere, gets a tile to
 * stand on. Original code. */
#include "toolbox/icons.h"

int icon_side(void);                                            /* 32 or 48 */
const uint32_t *icon_face(const struct icon32 *ic, bool chosen);  /* icon_side() squared, 0xTTRRGGBB; until the next call */
void icon_little(const struct icon32 *ic, uint32_t out[16 * 16], bool chosen);
void icon_sized(const struct icon32 *ic, uint32_t *out, int n);  /* n x n, n no more than icon_side() */
