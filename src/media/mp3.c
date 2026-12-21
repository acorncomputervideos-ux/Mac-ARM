/*
 * MP3 decoding in integers (see mp3.h). Original code from ISO/IEC
 * 11172-3 (MPEG-1 audio) section 2.4.3.4 and annex B, and 13818-3
 * (MPEG-2: lower sample rates) for layer III.
 *
 * Numbers: spectral values and samples are Q26 (1.0 is 1 << 26, full
 * scale for the output); the tables are Q30. Products are taken in 64
 * bits and shifted back.
 */
#include "media/mp3.h"
#include "media/mp3tab.h"

#ifndef MP3_NO_STRING
#include <string.h>
#endif

#define Q 26
/* Every value is kept within +-8 (full scale is 1), so that no sum of
 * products of them with the Q30 tables can overflow 64 bits, whatever a
 * damaged frame says. Real sound stays far inside. */
#define LIM ((1 << 28) - 1)
static int32_t sat32(int64_t v)
{
    return v > LIM ? LIM : v < -LIM ? -LIM : (int32_t)v;
}

#define MUL30(a, b) ((int32_t)(((int64_t)(a) * (b) + (1 << 29)) >> 30))

/* ---- header ---- */

static const uint8_t br_mpeg1[15] = { 0, 16, 20, 24, 28, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160 };   /* /2 kbit/s */
static const uint8_t br_mpeg2[15] = { 0, 4, 8, 12, 16, 20, 24, 28, 32, 40, 48, 56, 64, 72, 80 };
static const uint16_t rates[3] = { 44100, 48000, 32000 };

bool mp3_header(const uint8_t *h, struct mp3_header *o)
{
    if (h[0] != 0xFF || (h[1] & 0xE0) != 0xE0)
        return false;
    int ver = (h[1] >> 3) & 3;              /* 0 MPEG-2.5, 1 reserved, 2 MPEG-2, 3 MPEG-1 */
    int layer = (h[1] >> 1) & 3;            /* 1: layer III */
    int bri = h[2] >> 4, sri = (h[2] >> 2) & 3;
    if (ver == 1 || layer != 1 || bri == 0 || bri == 15 || sri == 3)
        return false;
    o->mpeg1 = ver == 3;
    o->mpeg25 = ver == 0;
    o->bitrate = 2 * (o->mpeg1 ? br_mpeg1 : br_mpeg2)[bri];
    o->rate = rates[sri] >> (o->mpeg1 ? 0 : o->mpeg25 ? 2 : 1);
    o->mode = h[3] >> 6;
    o->mode_ext = (h[3] >> 4) & 3;
    o->channels = o->mode == 3 ? 1 : 2;
    o->crc = !(h[1] & 1);
    int pad = (h[2] >> 1) & 1;
    o->samples = o->mpeg1 ? 1152 : 576;
    o->bytes = (o->mpeg1 ? 144 : 72) * o->bitrate * 1000 / o->rate + pad;
    return o->bytes >= 21;
}

static bool same_stream(const struct mp3_header *a, const struct mp3_header *b)
{
    return a->mpeg1 == b->mpeg1 && a->mpeg25 == b->mpeg25 && a->rate == b->rate &&
           (a->mode == 3) == (b->mode == 3);
}

int mp3_find(const uint8_t *buf, int len, struct mp3_header *hdr)
{
    for (int i = 0; i + 4 <= len; i++) {
        if (buf[i] != 0xFF)
            continue;
        struct mp3_header h;
        if (!mp3_header(buf + i, &h))
            continue;
        if (i + h.bytes + 4 <= len) {       /* the next frame is here: it must agree */
            struct mp3_header n;
            if (!mp3_header(buf + i + h.bytes, &n) || !same_stream(&h, &n))
                continue;
        }
        *hdr = h;
        return i;
    }
    return -1;
}

/* ---- bits ---- */

struct bits {
    const uint8_t *p;
    uint32_t pos, end;                      /* in bits */
};

static uint32_t get1(struct bits *b)
{
    if (b->pos >= b->end) {
        b->pos++;
        return 0;
    }
    uint32_t v = (b->p[b->pos >> 3] >> (7 - (b->pos & 7))) & 1;
    b->pos++;
    return v;
}

static uint32_t getn(struct bits *b, int n)
{
    uint32_t v = 0;
    while (n >= 8 && (b->pos & 7) == 0 && b->pos + 8 <= b->end) {
        v = v << 8 | b->p[b->pos >> 3];
        b->pos += 8;
        n -= 8;
    }
    while (n-- > 0)
        v = v << 1 | get1(b);
    return v;
}

/* ---- side information ---- */

struct granule {
    int part23, big_values, global_gain, sfc;
    int block_type;                         /* 0 normal, 1 start, 2 short, 3 stop */
    bool mixed;
    int table[3], subblock_gain[3];
    int region0, region1;                   /* counts, as sent */
    bool preflag;
    int sf_scale, count1_table;
    /* worked out */
    const uint8_t *widths;                  /* band widths of this granule's layout, 0-terminated */
    int n_long, n_short;                    /* entries of widths[] that are long bands / short (band, window) */
};

struct side {
    int main_begin;
    int scfsi[2];
    struct granule gr[2][2];                /* [granule][channel] */
};

static bool read_side(struct bits *b, const struct mp3_header *h, struct side *s)
{
    int nch = h->channels, ngr = h->mpeg1 ? 2 : 1;
    int row = h->mpeg1 ? 5 + (h->rate == 48000) + 2 * (h->rate == 32000)
                       : h->mpeg25 ? (h->rate == 8000 ? 1 : 0)
                                   : 2 + (h->rate == 24000) + 2 * (h->rate == 16000);
    if (h->mpeg1) {
        s->main_begin = (int)getn(b, 9);
        getn(b, nch == 1 ? 5 : 3);
        for (int c = 0; c < nch; c++)
            s->scfsi[c] = (int)getn(b, 4);
    } else {
        s->main_begin = (int)getn(b, 8);
        getn(b, nch == 1 ? 1 : 2);
        s->scfsi[0] = s->scfsi[1] = 0;
    }
    for (int g = 0; g < ngr; g++)
        for (int c = 0; c < nch; c++) {
            struct granule *gr = &s->gr[g][c];
            gr->part23 = (int)getn(b, 12);
            gr->big_values = (int)getn(b, 9);
            gr->global_gain = (int)getn(b, 8);
            gr->sfc = (int)getn(b, h->mpeg1 ? 4 : 9);
            gr->widths = mp3_scf_long + 23 * row;
            gr->n_long = 22;
            gr->n_short = 0;
            if (gr->big_values > 288)
                return false;
            if (getn(b, 1)) {               /* window switching */
                gr->block_type = (int)getn(b, 2);
                gr->mixed = getn(b, 1);
                if (gr->block_type == 0)
                    return false;
                for (int i = 0; i < 2; i++)
                    gr->table[i] = (int)getn(b, 5);
                gr->table[2] = 0;
                for (int i = 0; i < 3; i++)
                    gr->subblock_gain[i] = (int)getn(b, 3);
                gr->region0 = 7;
                gr->region1 = 255;
                if (gr->block_type == 2) {
                    if (gr->mixed) {
                        gr->widths = mp3_scf_mixed + 40 * row;
                        gr->n_long = h->mpeg1 ? 8 : 6;
                        gr->n_short = 30;
                    } else {
                        gr->widths = mp3_scf_short + 40 * row;
                        gr->n_long = 0;
                        gr->n_short = 39;
                        gr->region0 = 8;
                    }
                }
            } else {
                gr->block_type = 0;
                gr->mixed = false;
                for (int i = 0; i < 3; i++)
                    gr->table[i] = (int)getn(b, 5);
                gr->subblock_gain[0] = gr->subblock_gain[1] = gr->subblock_gain[2] = 0;
                gr->region0 = (int)getn(b, 4);
                gr->region1 = (int)getn(b, 3);
            }
            gr->preflag = h->mpeg1 ? getn(b, 1) : false;
            gr->sf_scale = (int)getn(b, 1);
            gr->count1_table = (int)getn(b, 1);
        }
    return b->pos <= b->end;
}

/* ---- scale factors ---- */

/* MPEG-1 slen1, slen2 for each scalefac_compress (ISO 11172-3 2.4.2.7) */
static const uint8_t slen_mpeg1[16][2] = {
    {0,0},{0,1},{0,2},{0,3},{3,0},{1,1},{1,2},{1,3},{2,1},{2,2},{2,3},{3,1},{3,2},{3,3},{4,2},{4,3}
};
/* pretab: added to the long bands' scale factors when preflag is set */
static const uint8_t pretab[22] = { 0,0,0,0,0,0,0,0,0,0,0,1,1,1,1,2,2,3,3,3,2,0 };

/* Read one granule's scale factors into scf[] (one per entry of widths[]);
 * ist[] gets the intensity positions (255: not a legal one). */
static void read_scf(struct bits *b, const struct mp3_header *h, const struct granule *gr, int gi, int ch,
                     int scfsi, uint8_t *prev, uint8_t *scf, uint8_t *ist)
{
    int kind = gr->n_short ? (gr->n_long ? 1 : 2) : 0;
    uint8_t size[4];
    const uint8_t *count;
    bool is_right = h->mode == 1 && (h->mode_ext & 1) && ch == 1;
    if (h->mpeg1) {
        size[0] = size[1] = slen_mpeg1[gr->sfc][0];
        size[2] = size[3] = slen_mpeg1[gr->sfc][1];
        count = mp3_partitions + 28 * kind;           /* the first four: MPEG-1's groups */
    } else {
        int s = gr->sfc, group;
        if (!is_right) {
            if (s < 400) {
                size[0] = (uint8_t)((s >> 4) / 5); size[1] = (uint8_t)((s >> 4) % 5);
                size[2] = (uint8_t)((s & 15) >> 2); size[3] = (uint8_t)(s & 3); group = 0;
            } else if (s < 500) {
                s -= 400;
                size[0] = (uint8_t)((s >> 2) / 5); size[1] = (uint8_t)((s >> 2) % 5);
                size[2] = (uint8_t)(s & 3); size[3] = 0; group = 1;
            } else {
                s -= 500;
                size[0] = (uint8_t)(s / 3); size[1] = (uint8_t)(s % 3); size[2] = size[3] = 0; group = 2;
            }
        } else {
            s >>= 1;
            if (s < 180) {
                size[0] = (uint8_t)(s / 36); size[1] = (uint8_t)((s % 36) / 6);
                size[2] = (uint8_t)(s % 6); size[3] = 0; group = 3;
            } else if (s < 244) {
                s -= 180;
                size[0] = (uint8_t)((s & 63) >> 4); size[1] = (uint8_t)((s & 15) >> 2);
                size[2] = (uint8_t)(s & 3); size[3] = 0; group = 4;
            } else {
                s -= 244;
                size[0] = (uint8_t)(s / 3); size[1] = (uint8_t)(s % 3); size[2] = size[3] = 0; group = 5;
            }
        }
        count = mp3_partitions + 28 * kind + 4 + 4 * group;
    }
    int n = 0;
    for (int i = 0; i < 4; i++) {
        int cnt = count[i];
        if (n + cnt > 39)
            cnt = 39 - n;
        bool reuse = h->mpeg1 && gi == 1 && (scfsi & (8 >> i)) && kind == 0;
        for (int k = 0; k < cnt; k++, n++) {
            if (reuse) {
                scf[n] = prev[n];
            } else {
                int v = size[i] ? (int)getn(b, size[i]) : 0;
                scf[n] = (uint8_t)v;
                ist[n] = !h->mpeg1 && is_right && size[i] && v == (1 << size[i]) - 1 ? 255 : (uint8_t)v;
            }
            if (reuse)
                ist[n] = scf[n];
        }
    }
    for (; n < 40; n++)
        scf[n] = ist[n] = 0;
    if (h->mpeg1 && gi == 0)
        memcpy(prev, scf, 40);
}

/* ---- Huffman decoding of the spectrum ---- */

static int huff(struct bits *b, int root)
{
    int n = root;
    for (int depth = 0; depth < 20; depth++) {
        int c = mp3_tree[2 * n + (int)get1(b)];
        if (c < 0)
            return -c - 1;
        n = c;
    }
    return 0;
}

/* Fill is[576] with the quantized values; returns how many lines may be nonzero. */
static int read_spectrum(struct bits *b, const struct granule *gr, uint32_t end, int32_t *is)
{
    int r0 = 0, r1, k, i;
    const uint8_t *w = gr->widths;
    for (k = 0; k <= gr->region0 && w[k]; k++)
        r0 += w[k];
    r1 = r0;
    for (int j = 0; j <= gr->region1 && w[k]; j++, k++)
        r1 += w[k];
    int big = gr->big_values * 2;
    if (r0 > big) r0 = big;
    if (r1 > big) r1 = big;
    for (i = 0; i < big; i += 2) {
        int t = gr->table[i < r0 ? 0 : i < r1 ? 1 : 2];
        int root = mp3_root[t];
        if (root < 0) {
            is[i] = is[i + 1] = 0;
            continue;
        }
        int v = huff(b, root), lin = mp3_linbits[t];
        int x = v >> 4, y = v & 15;
        if (lin && x == 15)
            x += (int)getn(b, lin);
        if (x && get1(b))
            x = -x;
        if (lin && y == 15)
            y += (int)getn(b, lin);
        if (y && get1(b))
            y = -y;
        is[i] = x;
        is[i + 1] = y;
    }
    /* count1: quadruples until the granule's bits are used up */
    int root = gr->count1_table ? MP3_COUNT1_B : MP3_COUNT1_A;
    while (i + 4 <= 576 && b->pos < end) {
        uint32_t at = b->pos;
        int v = huff(b, root), q[4];
        for (int j = 0; j < 4; j++) {
            q[j] = (v >> (3 - j)) & 1;
            if (q[j] && get1(b))
                q[j] = -q[j];
        }
        if (b->pos > end) {                 /* it ran past the end: not a real quadruple */
            b->pos = at;
            break;
        }
        is[i] = q[0]; is[i + 1] = q[1]; is[i + 2] = q[2]; is[i + 3] = q[3];
        i += 4;
    }
    int nz = i;
    for (; i < 576; i++)
        is[i] = 0;
    return nz;
}

/* ---- requantization: xr = sign(is) |is|^(4/3) 2^(e/4) ---- */

static int32_t requant(int32_t v, int e)
{
    if (!v)
        return 0;
    int32_t a = v < 0 ? -v : v;
    if (a >= 8207)
        a = 8206;
    /* pow43 is Q13; the result is Q26: times 2^(13 + e/4) */
    int t = e + 4 * 13;
    int sh = t >> 2, f = t & 3;             /* sh may be negative (arithmetic shift) */
    int64_t m = (int64_t)mp3_pow43[a] * mp3_frac[f];   /* Q30 more */
    int r = 30 - sh;
    int64_t x;
    if (r >= 63)
        x = 0;
    else if (r >= 0)
        x = (m + ((int64_t)1 << r >> 1)) >> r;
    else if (r > -20 && m < ((int64_t)1 << (62 + r)))
        x = m << -r;
    else
        x = LIM;
    if (x > LIM)
        x = LIM;
    return v < 0 ? (int32_t)-x : (int32_t)x;
}

static void dequantize(const struct granule *gr, const uint8_t *scf, const int32_t *is, int32_t *xr)
{
    int base = gr->global_gain - 210;
    int mult = 2 * (1 + gr->sf_scale);
    int line = 0;
    for (int k = 0; gr->widths[k] && line < 576; k++) {
        int e;
        if (k < gr->n_long) {
            int sf = scf[k] + (gr->preflag && k < 22 ? pretab[k] : 0);
            e = base - mult * sf;
        } else {
            int win = (k - gr->n_long) % 3;
            e = base - 8 * gr->subblock_gain[win] - mult * scf[k];
        }
        int w = gr->widths[k];
        for (int j = 0; j < w && line < 576; j++, line++)
            xr[line] = requant(is[line], e);
    }
    for (; line < 576; line++)
        xr[line] = 0;
}

/* ---- stereo ---- */

static void stereo(const struct mp3_header *h, const struct granule *gr, int32_t xr[2][576], uint8_t *ist,
                   int scalefac_compress_right)
{
    bool ms = h->mode == 1 && (h->mode_ext & 2);
    bool in = h->mode == 1 && (h->mode_ext & 1);
    const uint8_t *w = gr->widths;
    int nent = 0;
    while (w[nent])
        nent++;
    int max_band[3] = { -1, -1, -1 };      /* the last band (per window) where the right side has sound */
    if (in) {
        int line = 0;
        for (int k = 0; k < nent; k++) {
            for (int j = 0; j < w[k]; j++)
                if (xr[1][line + j]) {
                    max_band[k < gr->n_long ? 0 : (k - gr->n_long) % 3] = k;
                    break;
                }
            line += w[k];
        }
        if (gr->n_long) {
            int m = max_band[0];
            if (max_band[1] > m) m = max_band[1];
            if (max_band[2] > m) m = max_band[2];
            max_band[0] = max_band[1] = max_band[2] = m;
        }
        /* the top band(s) have no position of their own: take the one below,
         * unless that one is still in the right side's sound */
        int blocks = gr->n_short ? 3 : 1;
        for (int i = 0; i < blocks; i++) {
            int top = nent - blocks + i, prev = top - blocks;
            if (prev >= 0)
                ist[top] = max_band[gr->n_short ? i : 0] >= prev ? (h->mpeg1 ? 3 : 0) : ist[prev];
        }
    }
    int line = 0;
    for (int k = 0; k < nent; k++) {
        int win = k < gr->n_long ? 0 : (k - gr->n_long) % 3;
        if (gr->n_long && !gr->n_short)
            win = 0;
        int pos = ist[k];
        bool band_is = in && k > max_band[gr->n_short && k >= gr->n_long ? win : 0] &&
                       pos < (h->mpeg1 ? 7 : 64);
        int32_t *l = xr[0] + line, *r = xr[1] + line;
        int n = w[k];
        if (line + n > 576)
            n = 576 - line;
        if (band_is) {
            int32_t kl, kr;
            if (h->mpeg1) {
                kl = mp3_is1[2 * pos];
                kr = mp3_is1[2 * pos + 1];
            } else {
                int32_t f = mp3_is2[33 * (scalefac_compress_right & 1) + ((pos + 1) >> 1)];
                kl = 1 << 30;
                kr = f;
                if (pos & 1) {
                    kl = f;
                    kr = 1 << 30;
                }
            }
            for (int j = 0; j < n; j++) {
                int32_t v = l[j];
                l[j] = MUL30(v, kl);
                r[j] = MUL30(v, kr);
            }
        } else if (ms) {
            for (int j = 0; j < n; j++) {
                int32_t m = l[j], s = r[j];
                l[j] = sat32(((int64_t)m + s) * 759250125 >> 30);      /* 1/sqrt(2), Q30 */
                r[j] = sat32(((int64_t)m - s) * 759250125 >> 30);
            }
        }
        line += w[k];
    }
}

/* ---- short block reordering, antialiasing ---- */

static void reorder(const struct granule *gr, int32_t *xr, int32_t *tmp)
{
    if (!gr->n_short)
        return;
    const uint8_t *w = gr->widths;
    int line = 0, k;
    for (k = 0; k < gr->n_long; k++)
        line += w[k];
    int start = line, out = 0;
    for (; w[k] && w[k + 1] && w[k + 2]; k += 3) {
        int len = w[k];
        if (line + 3 * len > 576)
            break;
        for (int j = 0; j < len; j++) {
            tmp[out++] = xr[line + j];
            tmp[out++] = xr[line + len + j];
            tmp[out++] = xr[line + 2 * len + j];
        }
        line += 3 * len;
    }
    memcpy(xr + start, tmp, (size_t)out * sizeof *xr);
}

static void antialias(const struct granule *gr, int32_t *xr)
{
    int sbs = 32;
    if (gr->block_type == 2)
        sbs = gr->mixed ? 2 : 0;
    for (int sb = 1; sb < sbs; sb++)
        for (int i = 0; i < 8; i++) {
            int32_t bu = xr[18 * sb - 1 - i], bd = xr[18 * sb + i];
            xr[18 * sb - 1 - i] = sat32((int64_t)MUL30(bu, mp3_cs[i]) - MUL30(bd, mp3_ca[i]));
            xr[18 * sb + i] = sat32((int64_t)MUL30(bd, mp3_cs[i]) + MUL30(bu, mp3_ca[i]));
        }
}

/* ---- IMDCT and overlap: xr becomes 18 time samples per subband ---- */

static void imdct(const struct granule *gr, int32_t *xr, int32_t *overlap)
{
    for (int sb = 0; sb < 32; sb++) {
        int32_t *in = xr + 18 * sb, *ov = overlap + 18 * sb;
        int bt = gr->block_type;
        if (gr->mixed && sb < 2)
            bt = 0;
        int64_t out[36];
        if (bt == 2) {
            for (int i = 0; i < 36; i++)
                out[i] = 0;
            for (int w = 0; w < 3; w++)
                for (int i = 0; i < 12; i++) {
                    int64_t s = 0;
                    for (int k = 0; k < 6; k++)
                        s += (int64_t)in[w + 3 * k] * mp3_imdct12[6 * i + k];
                    out[6 + 6 * w + i] += s;
                }
        } else {
            const int32_t *t = mp3_imdct36 + 36 * 18 * (bt == 0 ? 0 : bt == 1 ? 1 : 2);
            for (int i = 0; i < 36; i++) {
                int64_t s = 0;
                for (int k = 0; k < 18; k++)
                    s += (int64_t)in[k] * t[18 * i + k];
                out[i] = s;
            }
        }
        for (int i = 0; i < 18; i++) {
            in[i] = sat32(((out[i] + (1 << 29)) >> 30) + (int64_t)ov[i]);
            ov[i] = sat32((out[18 + i] + (1 << 29)) >> 30);
        }
        if (sb & 1)                         /* frequency inversion */
            for (int i = 1; i < 18; i += 2)
                in[i] = -in[i];
    }
}

/* ---- the polyphase synthesis filter bank (ISO 11172-3 2.4.3.2.2.2) ---- */

static int16_t clip16(int64_t q26)
{
    int64_t v = (q26 + (1 << (Q - 16))) >> (Q - 15);
    if (v > 32767) return 32767;
    if (v < -32768) return -32768;
    return (int16_t)v;
}

static void synth(struct mp3_decoder *d, int ch, const int32_t *xr, int16_t *pcm, int stride)
{
    int32_t *v = d->v[ch];
    for (int t = 0; t < 18; t++) {
        int off = d->v_off[ch] = (d->v_off[ch] - 64) & 1023;
        int32_t s[32];
        for (int k = 0; k < 32; k++)
            s[k] = xr[18 * k + t];
        for (int i = 0; i < 64; i++) {
            const int32_t *n = mp3_synth_n + 32 * i;
            int64_t acc = 0;
            for (int k = 0; k < 32; k++)
                acc += (int64_t)n[k] * s[k];
            v[(off + i) & 1023] = sat32((acc + (1 << 29)) >> 30);
        }
        for (int j = 0; j < 32; j++) {
            int64_t acc = 0;
            for (int i = 0; i < 8; i++) {
                acc += (int64_t)v[(off + 128 * i + j) & 1023] * mp3_synth_d[64 * i + j];
                acc += (int64_t)v[(off + 128 * i + 96 + j) & 1023] * mp3_synth_d[64 * i + 32 + j];
            }
            pcm[(32 * t + j) * stride] = clip16(acc >> 30);
        }
    }
}

/* ---- frames ---- */

void mp3_init(struct mp3_decoder *d)
{
    memset(d, 0, sizeof *d);
}

static int side_bytes(const struct mp3_header *h)
{
    return h->mpeg1 ? (h->channels == 1 ? 17 : 32) : (h->channels == 1 ? 9 : 17);
}

bool mp3_xing(const uint8_t *f, int len, struct mp3_info *info)
{
    struct mp3_header h;
    if (len < 4 || !mp3_header(f, &h) || len < h.bytes)
        return false;
    int at = 4 + (h.crc ? 2 : 0) + side_bytes(&h);
    if (at + 8 > len)
        return false;
    const uint8_t *x = f + at;
    if (memcmp(x, "Xing", 4) && memcmp(x, "Info", 4))
        return false;
    info->frames = info->bytes = 0;
    info->delay = info->padding = -1;
    uint32_t flags = (uint32_t)x[4] << 24 | (uint32_t)x[5] << 16 | x[6] << 8 | x[7];
    int p = 8;
    if (flags & 1) {
        if (at + p + 4 > len) return true;
        info->frames = (uint32_t)x[p] << 24 | (uint32_t)x[p + 1] << 16 | x[p + 2] << 8 | x[p + 3];
        p += 4;
    }
    if (flags & 2) {
        if (at + p + 4 > len) return true;
        info->bytes = (uint32_t)x[p] << 24 | (uint32_t)x[p + 1] << 16 | x[p + 2] << 8 | x[p + 3];
        p += 4;
    }
    if (flags & 4)
        p += 100;                           /* the table of contents */
    if (flags & 8)
        p += 4;                             /* quality */
    /* LAME's extension: 9 bytes of encoder name, then 12 more; then
     * 12 bits of delay and 12 of padding */
    if (at + p + 24 <= len && (!memcmp(x + p, "LAME", 4) || !memcmp(x + p, "Lavc", 4) || !memcmp(x + p, "Lavf", 4))) {
        const uint8_t *e = x + p + 21;
        info->delay = e[0] << 4 | e[1] >> 4;
        info->padding = (e[1] & 15) << 8 | e[2];
    }
    return true;
}

int mp3_decode(struct mp3_decoder *d, const uint8_t *f, int len, int16_t *pcm, struct mp3_header *hp)
{
    struct mp3_header h;
    if (len < 4 || !mp3_header(f, &h) || len < h.bytes)
        return -1;
    if (hp)
        *hp = h;
    struct mp3_info xi;
    if (d->frames == 0 && mp3_xing(f, len, &xi)) {
        d->frames++;
        return 0;
    }
    int at = 4 + (h.crc ? 2 : 0);
    int sb = side_bytes(&h);
    if (at + sb > h.bytes)
        return -1;
    struct side s;
    struct bits b = { f + at, 0, (uint32_t)sb * 8 };
    if (!read_side(&b, &h, &s))
        return -1;
    /* main data: main_begin bytes back in the reservoir, then this frame's */
    int data = h.bytes - at - sb;
    if (d->res_len + data > (int)sizeof d->res) {
        int keep = 1024;                    /* main_data_begin is at most 511 */
        if (keep > d->res_len)
            keep = d->res_len;
        memmove(d->res, d->res + d->res_len - keep, (size_t)keep);
        d->res_len = keep;
    }
    bool have = s.main_begin <= d->res_len;
    int start = d->res_len - s.main_begin;
    memcpy(d->res + d->res_len, f + at + sb, (size_t)data);
    d->res_len += data;
    d->frames++;
    int ngr = h.mpeg1 ? 2 : 1, nch = h.channels;
    if (!have) {
        memset(pcm, 0, (size_t)h.samples * 4);
        return h.samples;
    }
    struct bits m = { d->res, (uint32_t)start * 8, (uint32_t)d->res_len * 8 };
    int32_t is[576];
    uint8_t scf[2][40], ist[2][40];
    for (int g = 0; g < ngr; g++) {
        for (int c = 0; c < nch; c++) {
            struct granule *gr = &s.gr[g][c];
            uint32_t begin = m.pos, end = begin + (uint32_t)gr->part23;
            if (end > (uint32_t)d->res_len * 8)
                end = (uint32_t)d->res_len * 8;
            struct bits gb = { d->res, begin, end };
            read_scf(&gb, &h, gr, g, c, s.scfsi[c], d->scf_prev[c], scf[c], ist[c]);
            read_spectrum(&gb, gr, end, is);
            dequantize(gr, scf[c], is, d->xr[c]);
            m.pos = begin + (uint32_t)gr->part23;
        }
        if (nch == 2 && h.mode == 1)
            stereo(&h, &s.gr[g][0], d->xr, ist[1], s.gr[g][1].sfc);
        for (int c = 0; c < nch; c++) {
            const struct granule *gr = &s.gr[g][c];
            reorder(gr, d->xr[c], d->tmp);
            antialias(gr, d->xr[c]);
            imdct(gr, d->xr[c], d->overlap[c]);
            synth(d, c, d->xr[c], pcm + 576 * 2 * g + c, 2);
        }
        if (nch == 1)
            for (int i = 0; i < 576; i++)
                pcm[576 * 2 * g + 2 * i + 1] = pcm[576 * 2 * g + 2 * i];
    }
    return h.samples;
}
