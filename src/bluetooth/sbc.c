#include "sbc.h"
#include "kprintf.h"
#include "sbc_tables.h"

enum { BANDS = 8, BLOCKS = 16, FRACTION = 8 };

void sbc_start(struct sbc *s) { memset(s, 0, sizeof *s); }

/* 128 samples of one side into 16 blocks of 8 bands, with 8 binary places */
static void analyse(const int16_t *x, int32_t out[BLOCKS][BANDS])
{
    for (int b = 0; b < BLOCKS; b++) {
        const int16_t *now = x + 80 + b * 8 + 7;        /* the newest of this block's */
        int64_t y[16];
        for (int i = 0; i < 16; i++) {
            y[i] = 0;
            for (int k = i; k < 80; k += 16)
                y[i] += (int64_t)window[k] * now[-k];
            y[i] >>= 4;                                 /* 2^16 */
        }
        for (int s = 0; s < BANDS; s++) {
            int64_t v = 0;
            for (int i = 0; i < 16; i++)
                v += cosine[s][i] * y[i];
            out[b][s] = (int32_t)((v + (1 << 27)) >> 28);   /* 2^36 to 2^8 */
        }
    }
}

static int scale_of(uint32_t most)      /* the least f with 2^(f+1) above it */
{
    int f = 0;
    while (f < 15 && most >= 2u << (f + FRACTION))
        f++;
    return f;
}

/* How the bits are shared out (appendix A of the specification): both
 * sides are given them from one pool. */
static void allocate(int scale[2][BANDS], int pool, int bits[2][BANDS])
{
    static const int8_t offset[BANDS] = { -4, 0, 0, 0, 0, 0, 1, 2 };    /* at 44.1 kHz */
    int need[2][BANDS], most = 0;
    for (int c = 0; c < 2; c++)
        for (int s = 0; s < BANDS; s++) {
            int n = scale[c][s] ? scale[c][s] - offset[s] : -5;
            if (n > 0)
                n /= 2;
            need[c][s] = n;
            most = MAX(most, n);
        }
    int count = 0, in = 0, slice = most + 1;
    do {
        slice--;
        count += in;
        in = 0;
        for (int c = 0; c < 2; c++)
            for (int s = 0; s < BANDS; s++)
                if (need[c][s] > slice + 1 && need[c][s] < slice + 16)
                    in++;
                else if (need[c][s] == slice + 1)
                    in += 2;
    } while (count + in < pool);
    if (count + in == pool) {
        count += in;
        slice--;
    }
    for (int c = 0; c < 2; c++)
        for (int s = 0; s < BANDS; s++)
            bits[c][s] = need[c][s] < slice + 2 ? 0 : MIN(need[c][s] - slice, 16);
    for (int s = 0; s < BANDS && count < pool; s++)
        for (int c = 0; c < 2 && count < pool; c++)
            if (bits[c][s] >= 2 && bits[c][s] < 16)
                bits[c][s]++, count++;
            else if (need[c][s] == slice + 1 && pool > count + 1)
                bits[c][s] = 2, count += 2;
    for (int s = 0; s < BANDS && count < pool; s++)
        for (int c = 0; c < 2 && count < pool; c++)
            if (bits[c][s] < 16)
                bits[c][s]++, count++;
}

struct bitline { uint8_t *p; uint32_t hold; int n; };
static void put(struct bitline *b, uint32_t v, int n)
{
    b->hold = b->hold << n | v;
    for (b->n += n; b->n >= 8; b->n -= 8)
        *b->p++ = (uint8_t)(b->hold >> (b->n - 8));
}

static uint8_t check(uint8_t crc, uint8_t v)
{
    crc ^= v;
    for (int i = 0; i < 8; i++)
        crc = (uint8_t)(crc << 1 ^ (crc & 0x80 ? 0x1d : 0));
    return crc;
}

int sbc_encode(struct sbc *st, const int16_t *pcm, int pool, uint8_t *out)
{
    int32_t band[2][BLOCKS][BANDS];
    uint32_t most[2][BANDS] = { { 0 } }, shared[2][BANDS] = { { 0 } };
    int scale[2][BANDS], bits[2][BANDS];
    for (int c = 0; c < 2; c++) {
        memmove(st->x[c], st->x[c] + SBC_SAMPLES, 80 * sizeof(int16_t));
        for (int i = 0; i < SBC_SAMPLES; i++)
            st->x[c][80 + i] = pcm[i * 2 + c];
        analyse(st->x[c], band[c]);
    }
    for (int b = 0; b < BLOCKS; b++)
        for (int s = 0; s < BANDS; s++) {
            int32_t l = band[0][b][s], r = band[1][b][s], m = (l + r) / 2, d = (l - r) / 2;
            most[0][s] = MAX(most[0][s], (uint32_t)ABS(l));
            most[1][s] = MAX(most[1][s], (uint32_t)ABS(r));
            shared[0][s] = MAX(shared[0][s], (uint32_t)ABS(m));
            shared[1][s] = MAX(shared[1][s], (uint32_t)ABS(d));
        }
    uint8_t joint = 0;
    for (int s = 0; s < BANDS; s++) {
        for (int c = 0; c < 2; c++)
            scale[c][s] = scale_of(most[c][s]);
        int m = scale_of(shared[0][s]), d = scale_of(shared[1][s]);
        if (s < BANDS - 1 && m + d < scale[0][s] + scale[1][s]) {  /* cheaper as sum and difference */
            joint |= (uint8_t)(0x80 >> s);
            scale[0][s] = m, scale[1][s] = d;
            for (int b = 0; b < BLOCKS; b++) {
                int32_t l = band[0][b][s], r = band[1][b][s];
                band[0][b][s] = (l + r) / 2, band[1][b][s] = (l - r) / 2;
            }
        }
    }
    allocate(scale, pool, bits);

    out[0] = 0x9c;
    out[1] = 2 << 6 | 3 << 4 | 3 << 2 | 0 << 1 | 1;     /* 44.1 kHz, 16 blocks, joint, loudness, 8 bands */
    out[2] = (uint8_t)pool;
    out[4] = joint;
    struct bitline w = { out + 5, 0, 0 };
    for (int c = 0; c < 2; c++)
        for (int s = 0; s < BANDS; s++)
            put(&w, (uint32_t)scale[c][s], 4);
    uint8_t crc = check(check(0x0f, out[1]), out[2]);
    for (int i = 4; i < 13; i++)
        crc = check(crc, out[i]);
    out[3] = crc;
    for (int b = 0; b < BLOCKS; b++)
        for (int c = 0; c < 2; c++)
            for (int s = 0; s < BANDS; s++)
                if (bits[c][s]) {
                    int f = scale[c][s] + 1 + FRACTION;
                    int32_t levels = (1 << bits[c][s]) - 1;
                    int64_t q = ((int64_t)(band[c][b][s] + (1 << f)) * levels) >> (f + 1);
                    put(&w, (uint32_t)MAX(0, MIN(q, levels)), bits[c][s]);
                }
    if (w.n)
        put(&w, 0, 8 - w.n);
    while (w.p < out + SBC_FRAME(pool))
        *w.p++ = 0;
    return SBC_FRAME(pool);
}
