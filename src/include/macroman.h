#pragma once
#include "types.h"

/* Mac OS Roman: bytes 0x80-0xFF as Unicode code points. */
extern const uint16_t mac_roman_hi[128];

/* UTF-8 to Mac Roman, for drawing with the Mac's fonts: a letter followed
 * by a combining accent becomes the precomposed letter where Mac Roman has
 * it; other characters it lacks become '?'. Returns the length written
 * (out always ends with a NUL). */
int utf8_to_macroman(const char *s, char *out, int cap);
