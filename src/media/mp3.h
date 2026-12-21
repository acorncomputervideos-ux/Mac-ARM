#pragma once
/*
 * MP3 (MPEG-1, MPEG-2 and MPEG-2.5 audio, layer III) decoding, in
 * integers only (Ninefold's native programs have no floating point).
 *
 * Original code from the descriptions of the format in ISO/IEC 11172-3
 * and 13818-3; the tables it needs are made by tools/mp3tables.py (see
 * there for where their facts come from). `make test` decodes files made
 * by LAME (through ffmpeg) at every sample rate, mono and stereo, joint
 * and not, and compares the sound with ffmpeg's own decoding of them;
 * and decodes thousands of damaged copies under the address sanitizer.
 *
 * Use: mp3_find() to find a frame in a buffer, then mp3_decode() on each
 * whole frame in turn. Layers I and II and free-format streams are not
 * decoded (mp3_find skips them).
 */
#include "types.h"

#define MP3_MAX_FRAME 2881            /* bytes: MPEG-1 layer III 320 kbit/s at 32 kHz with padding, and more */
#define MP3_MAX_SAMPLES 1152          /* per channel, per frame */

struct mp3_header {
    bool mpeg1;                       /* else MPEG-2 or 2.5 (half or quarter the rates, one granule) */
    bool mpeg25;
    int bitrate;                      /* kbit/s */
    int rate;                         /* Hz */
    int channels;                     /* 1 or 2 */
    int mode;                         /* 0 stereo, 1 joint stereo, 2 dual channel, 3 mono */
    int mode_ext;
    bool crc;
    int bytes;                        /* the whole frame */
    int samples;                      /* per channel: 1152 (MPEG-1) or 576 */
};

/* Read a frame's 4-byte header; false if it is not a layer III one we decode. */
bool mp3_header(const uint8_t *h, struct mp3_header *out);

/* The first frame in buf[0..len): its offset, or -1. A frame counts when
 * its header is good and, if the buffer holds the next one too, that one
 * agrees with it (so stray 0xFF bytes in tags and pictures are passed
 * over). *hdr is set to the frame's header. */
int mp3_find(const uint8_t *buf, int len, struct mp3_header *hdr);

struct mp3_decoder {
    uint8_t res[4096];                /* the bit reservoir: main data of past frames, then this one */
    int res_len;
    int32_t overlap[2][576];          /* each subband's IMDCT tail, kept for the next granule */
    int32_t v[2][1024];               /* the synthesis filter's history */
    int v_off[2];
    uint8_t scf_prev[2][40];          /* granule 0's scale factors (MPEG-1 scfsi) */
    int32_t xr[2][576];               /* this granule's spectrum (Q26) */
    int32_t tmp[576];
    int frames;                       /* decoded so far */
};

void mp3_init(struct mp3_decoder *d);

/* Decode one whole frame (f[0..len), len >= its header's bytes) into
 * pcm: interleaved stereo 16-bit (mono is copied to both sides), room
 * for MP3_MAX_SAMPLES * 2. Returns the samples per channel made (the
 * header's samples; silence for a frame whose reservoir data came before
 * we started), or -1 if the frame is not one we can decode. A frame
 * that is an encoder's information frame (Xing, Info: no sound) gives 0. */
int mp3_decode(struct mp3_decoder *d, const uint8_t *f, int len, int16_t *pcm, struct mp3_header *hdr);

/* The Xing/Info frame LAME writes first: frame count, and the encoder
 * delay and padding (samples to drop at the start and the end), if it is
 * one. Returns true when f is such a frame. */
struct mp3_info {
    uint32_t frames;                  /* 0: not known */
    uint32_t bytes;
    int delay, padding;               /* -1: not known */
};
bool mp3_xing(const uint8_t *f, int len, struct mp3_info *info);
