#pragma once
#include "types.h"
/* A picture as it looks through frosted glass (2.0). Original code. */
/* out gets src (both w x h, 0xRRGGBB; out may be src), much blurred (step:
 * how much, 4 to 16), with k/256 of the glass's own colour over it. false: no memory. */
bool glass_make(uint32_t *out, const uint32_t *src, int stride, int w, int h, int step, uint32_t tint, int k);
