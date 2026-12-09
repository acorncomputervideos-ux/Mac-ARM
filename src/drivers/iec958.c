/*
 * IEC 958 subframes (see iec958.h). The subframe layout is the one of
 * IEC 60958 as the HDMI audio unit takes it from memory, the same layout
 * ALSA's IEC958_SUBFRAME_LE format uses (documented in alsa-lib's
 * pcm_iec958.c): bits 0-3 preamble (block start 8, left 2, right 4),
 * 4-27 the sample (24 bits, most significant at 27), 28 validity (0:
 * valid), 29 user data, 30 channel status, 31 even parity over 4-30.
 * Channel status bytes: IEC 60958-3 consumer format.
 */
#include "drivers/iec958.h"
#include "kprintf.h"

void iec958_init(struct iec958 *s, uint32_t rate)
{
    memset(s, 0, sizeof *s);
    s->status[0] = 0x04;               /* consumer, linear PCM, copying permitted */
    s->status[1] = 0x00;               /* category: general */
    s->status[2] = 0x00;               /* source and channel numbers not given */
    switch (rate) {                    /* sampling frequency */
    case 44100: s->status[3] = 0x00; break;
    case 48000: s->status[3] = 0x02; break;
    case 32000: s->status[3] = 0x03; break;
    case 96000: s->status[3] = 0x0a; break;
    default:    s->status[3] = 0x01; break;   /* not indicated */
    }
    s->status[4] = 0x02;               /* maximum 20 bits, word length 16 bits */
}

static uint32_t subframe(struct iec958 *s, int16_t sample, int ch)
{
    uint32_t d = (uint32_t)(uint16_t)sample << 12;       /* bits 12-27 */
    if (s->status[s->frame >> 3] & (1u << (s->frame & 7)))
        d |= 1u << 30;
    uint32_t p = d >> 4;
    p ^= p >> 16; p ^= p >> 8; p ^= p >> 4; p ^= p >> 2; p ^= p >> 1;
    if (p & 1)
        d |= 1u << 31;
    d |= ch ? 0x4 : s->frame == 0 ? 0x8 : 0x2;
    return d;
}

void iec958_pack(struct iec958 *s, const int16_t *in, uint32_t *out, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) {
        out[2 * i] = subframe(s, in[2 * i], 0);
        out[2 * i + 1] = subframe(s, in[2 * i + 1], 1);
        if (++s->frame == 192)
            s->frame = 0;
    }
}

uint32_t hdmi_audio_n(uint32_t rate) { return 128 * rate / 1000; }

uint32_t hdmi_audio_cts(uint32_t pixel_khz, uint32_t rate)
{
    uint64_t n = hdmi_audio_n(rate);
    return (uint32_t)((uint64_t)pixel_khz * 1000 * n / (128ull * rate));
}

void hdmi_mai_ratio(uint32_t clock, uint32_t rate, uint32_t *n, uint32_t *m)
{
    uint64_t best_err = ~0ull;
    *n = 1;
    *m = 1;
    for (uint32_t mm = 1; mm <= 256; mm++) {
        uint64_t nn = ((uint64_t)clock * mm + rate / 2) / rate;
        if (!nn || nn >= (1u << 24))
            continue;
        /* error of nn/mm against clock/rate, scaled by rate*mm */
        int64_t e = (int64_t)(nn * rate) - (int64_t)((uint64_t)clock * mm);
        uint64_t err = (uint64_t)(e < 0 ? -e : e) * 256 / mm;
        if (err < best_err) {
            best_err = err;
            *n = (uint32_t)nn;
            *m = mm;
            if (!err)
                break;
        }
    }
}
