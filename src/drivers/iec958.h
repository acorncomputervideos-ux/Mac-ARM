#pragma once
/* IEC 958 (S/PDIF) subframes for the HDMI audio unit, and the HDMI audio
 * clock numbers. Pure functions (host-tested in tests/host/test_sound.c). */
#include "types.h"

struct iec958 {
    uint32_t frame;                    /* 0..191: position in the channel-status block */
    uint8_t status[24];                /* channel status, bit k of the block = byte k/8, bit k%8 */
};
/* Consumer channel status for 16-bit linear PCM at `rate` Hz. */
void iec958_init(struct iec958 *s, uint32_t rate);
/* n stereo frames of 16-bit samples to 2n subframes. */
void iec958_pack(struct iec958 *s, const int16_t *in, uint32_t *out, uint32_t n);
/* HDMI audio clock regeneration: N = 128 fs / 1000, CTS = f_pixel N / (128 fs). */
uint32_t hdmi_audio_n(uint32_t rate);
uint32_t hdmi_audio_cts(uint32_t pixel_khz, uint32_t rate);
/* The best n/m (m <= 256, n < 2^24) for clock / rate (the MAI sample clock). */
void hdmi_mai_ratio(uint32_t clock, uint32_t rate, uint32_t *n, uint32_t *m);
