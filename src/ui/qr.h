#pragma once
#include "types.h"
/* A QR code (ISO/IEC 18004), level L. Version 2: up to 32 characters, 25
 * squares a side; or version 3, for a program that says so before this:
 * 53, and 29. Original code. */
#ifndef QR_VERSION
#define QR_VERSION 2
#endif
#define QR_SIDE (17 + 4 * QR_VERSION)
#define QR_MOST (QR_VERSION == 3 ? 53 : 32)
bool qr_make(const char *text, uint8_t m[QR_SIDE][QR_SIDE]);    /* 1: dark; false: too long */
