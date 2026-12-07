#pragma once
#include "types.h"

#define PDEMO_W 400
#define PDEMO_H 300

/* Parallel fractal demo: renders a Mandelbrot set with `nthreads` kernel
 * threads pulling rows from a shared counter. Posts EV_APP(tag) when done. */
bool     pdemo_start(int nthreads, uint32_t *buf, uint32_t tag);
int      pdemo_rows_done(void);
bool     pdemo_running(void);
uint64_t pdemo_elapsed_us(void);
