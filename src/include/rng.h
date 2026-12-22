#pragma once
#include "types.h"
/* Random bytes nobody can guess, from the chip's own noise (src/drivers/
 * rng.c). false: the hardware gave none, and out must not be used for a
 * secret. */
bool rng_bytes(void *out, size_t n);
