#pragma once
/* SVG drawings (original code, from the SVG 1.1 and 2 specifications):
 * shapes and paths with fills, strokes, gradients and clips; no words in
 * them, no filters, no movement. Drawn at the size they are wanted, so they
 * are always sharp. This file uses the floating-point unit: call it only
 * from the thread the programs run on. */
#include "types.h"

bool svg_is_svg(const uint8_t *d, uint32_t len);
void svg_size(const uint8_t *d, uint32_t len, int *w, int *h);     /* as big as it says it is */
/* w x h pixels as png_decode_clear gives them: on white, with how clear each
 * is in its top byte. false: no memory. */
bool svg_draw(const uint8_t *d, uint32_t len, int w, int h, uint32_t *px);
