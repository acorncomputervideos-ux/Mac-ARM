#pragma once
#include "types.h"
/* A QR code (ISO/IEC 18004), version 2, level L: up to 32 characters, 25
 * squares a side. Original code. */
#define QR_SIDE 25
bool qr_make(const char *text, uint8_t m[QR_SIDE][QR_SIDE]);    /* 1: dark; false: too long */
