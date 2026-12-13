#pragma once
#include "types.h"

/* BCM2711 RNG200 hardware source. Returns 0 only after filling the buffer. */
void rng200_init(void);
int rng200_read(void *out, size_t len);
