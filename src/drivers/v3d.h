#pragma once
#include "types.h"
#include "gfx/v3dlist.h"

/* The Pi 4 / Pi 400's 3D core (V3D 4.2; docs/3D.md). */
extern const char *v3d_status;          /* a line for the log and the user */

void v3d_clock_on(void);                /* early, while one processor runs: asks the firmware */
bool v3d_start(void);                   /* power, memory, and a test picture; false: v3d_status says why */
bool v3d_ready(void);
/* Draws, and waits for it: the picture's first pixel (bytes R G B A,
 * multiplied by A, v3d_stride(w) bytes a row), good until the next call;
 * NULL if the chip did not finish (it is put right, or given up on). */
const uint32_t *v3d_draw(const struct v3d_scene *s, const struct v3d_vertex *v, uint32_t nv);
uint32_t v3d_last_us(void);             /* how long the last picture took */
