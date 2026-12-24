#pragma once
/* The sound code every Bluetooth headset understands (SBC, from the A2DP
 * specification), the sending half. Original code, whole numbers only.
 * Always 44.1 kHz, joint stereo, 8 bands, 16 blocks, "loudness". */
#include "types.h"

#define SBC_SAMPLES 128                 /* a frame: so many samples of each side */
#define SBC_FRAME(bitpool) (13 + 2 * (bitpool))
#define SBC_FRAME_MAX SBC_FRAME(53)

struct sbc { int16_t x[2][80 + SBC_SAMPLES]; };
void sbc_start(struct sbc *s);
/* `pcm`: SBC_SAMPLES pairs. The frame's length, SBC_FRAME(bitpool). bitpool 2 to 53. */
int sbc_encode(struct sbc *s, const int16_t *pcm, int bitpool, uint8_t *out);
