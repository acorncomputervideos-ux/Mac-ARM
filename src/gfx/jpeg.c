/*
 * JPEG decoder for desktop pictures and the picture viewer (original code,
 * written from ITU-T T.81 | ISO/IEC 10918-1 and the JFIF 1.02 note).
 *
 * Baseline and extended sequential (SOF0, SOF1) and progressive (SOF2)
 * frames with Huffman coding and 8-bit samples; one component (greyscale),
 * three (YCbCr, or RGB when an Adobe APP14 segment says so) or four (0.96:
 * CMYK, or YCCK; with an Adobe segment the four are upside down, as
 * Adobe's programs write them); any sampling factors from 1 to 4; restart
 * intervals. Lossless, hierarchical and arithmetic-coded files and 12-bit
 * samples are refused.
 *
 * Every scan's coefficients are kept until the end of the file (a
 * progressive file refines them scan by scan), then each block goes
 * through an integer inverse DCT (the kernel does no floating point), and
 * the colour components are upsampled bilinearly, from sample centres as
 * JFIF places them, and converted to RGB. Every length, index and table
 * is checked before use: a damaged file is refused or decodes to
 * something, but never reads or writes outside its buffers.
 */
#include "gfx/jpeg.h"
#include "errors.h"
#include "heap.h"

#define MAX_DIM    8192
#define MAX_PIXELS (24u << 20)

/* the order in which a block's 64 coefficients are sent (T.81 figure A.6) */
static const uint8_t zigzag[64] = {
    0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,
    12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6,  7,  14, 21, 28,
    35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51,
    58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63,
};

/* C(u)/2 cos((2x+1)u pi/16) in units of 2^-13, C(0) = 1/sqrt(2) (T.81 A.3.3) */
static const int16_t idct_cos[8][8] = {
    { 2896, 4017, 3784, 3406, 2896, 2276, 1567, 799 },
    { 2896, 3406, 1567, -799, -2896, -4017, -3784, -2276 },
    { 2896, 2276, -1567, -4017, -2896, 799, 3784, 3406 },
    { 2896, 799, -3784, -2276, 2896, 3406, -1567, -4017 },
    { 2896, -799, -3784, 2276, 2896, -3406, -1567, 4017 },
    { 2896, -2276, -1567, 4017, -2896, -799, 3784, -3406 },
    { 2896, -3406, 1567, 799, -2896, 4017, -3784, 2276 },
    { 2896, -4017, 3784, -3406, 2896, -2276, 1567, -799 },
};

struct huff {
    bool defined;
    uint8_t vals[256];
    int32_t maxcode[17];        /* the largest code of each length, -1 for none */
    int32_t mincode[17];
    int valptr[17];
};

struct comp {
    int id, h, v, tq;
    int cw, ch;                 /* its size in samples */
    int bw, bh;                 /* blocks kept: whole MCUs' worth */
    int16_t *coef;              /* bw * bh blocks of 64, natural order */
    uint8_t *plane;             /* bw*8 x bh*8 samples, after the IDCT */
    int pred;                   /* the DC prediction */
    int td, ta;                 /* its tables in the current scan */
};

struct jd {
    const uint8_t *d;
    uint32_t len, pos;
    uint32_t bits;              /* left-aligned */
    int nbits;
    bool at_marker;             /* the entropy-coded data has ended */
    struct huff dc[4], ac[4];
    uint16_t q[4][64];          /* natural order */
    bool qdef[4];
    struct comp c[4];
    int nc, w, h, hmax, vmax, mcux, mcuy;
    bool frame, progressive, rgb, ycck, adobe, scanned;
    int restart;                /* MCUs between restart markers, 0 for none */
    int eobrun;
    bool bad;                   /* a code that isn't in its table */
};

/* ---- the entropy-coded data ---- */
static void fill(struct jd *j)
{
    while (j->nbits <= 24) {
        uint32_t b = 0;
        if (!j->at_marker && j->pos < j->len) {
            b = j->d[j->pos];
            if (b == 0xFF) {
                uint8_t n = j->pos + 1 < j->len ? j->d[j->pos + 1] : 0xD9;
                if (n == 0x00) {
                    j->pos += 2;            /* a stuffed 0xFF */
                } else {
                    j->at_marker = true;    /* a marker: zeros from here */
                    b = 0;
                }
            } else {
                j->pos++;
            }
        }
        j->bits |= b << (24 - j->nbits);
        j->nbits += 8;
    }
}

static uint32_t get_bits(struct jd *j, int n)
{
    if (!n)
        return 0;
    fill(j);
    uint32_t v = j->bits >> (32 - n);
    j->bits <<= n;
    j->nbits -= n;
    return v;
}

static int get_bit(struct jd *j) { return (int)get_bits(j, 1); }

/* a value of s bits as T.81 F.2.2.1's EXTEND gives it */
static int receive_extend(struct jd *j, int s)
{
    if (!s)
        return 0;
    if (s > 16) {
        j->bad = true;
        return 0;
    }
    int v = (int)get_bits(j, s);
    return v < (1 << (s - 1)) ? v - (1 << s) + 1 : v;
}

static int decode(struct jd *j, const struct huff *t)
{
    if (!t->defined) {
        j->bad = true;
        return 0;
    }
    fill(j);
    int32_t code = 0;
    for (int l = 1; l <= 16; l++) {
        code = code << 1 | get_bit(j);
        if (t->maxcode[l] >= 0 && code <= t->maxcode[l])
            return t->vals[t->valptr[l] + code - t->mincode[l]];
    }
    j->bad = true;
    return 0;
}

/* ---- marker segments ---- */
static int be16(const struct jd *j, uint32_t at) { return j->d[at] << 8 | j->d[at + 1]; }

static int define_huffman(struct jd *j, uint32_t at, uint32_t end)
{
    while (at < end) {
        if (end - at < 17)
            return E_INVAL;
        int tc = j->d[at] >> 4, th = j->d[at] & 15;
        if (tc > 1 || th > 3)
            return E_INVAL;
        const uint8_t *counts = j->d + at + 1;
        int total = 0;
        for (int l = 0; l < 16; l++)
            total += counts[l];
        at += 17;
        if (total > 256 || end - at < (uint32_t)total)
            return E_INVAL;
        struct huff *t = tc ? &j->ac[th] : &j->dc[th];
        for (int i = 0; i < total; i++)
            t->vals[i] = j->d[at + (uint32_t)i];
        /* the codes of each length (T.81 C.2, F.2.2.3) */
        int32_t code = 0;
        int k = 0;
        for (int l = 1; l <= 16; l++) {
            int n = counts[l - 1];
            t->valptr[l] = k;
            t->mincode[l] = code;
            code += n;
            k += n;
            if (code > (1 << l))
                return E_INVAL;     /* more codes than this length has */
            t->maxcode[l] = n ? code - 1 : -1;
            code <<= 1;
        }
        t->defined = true;
        at += (uint32_t)total;
    }
    return 0;
}

static int define_quant(struct jd *j, uint32_t at, uint32_t end)
{
    while (at < end) {
        int pq = j->d[at] >> 4, tq = j->d[at] & 15;
        if (pq > 1 || tq > 3 || end - at < 1u + 64u * (pq ? 2u : 1u))
            return E_INVAL;
        at++;
        for (int i = 0; i < 64; i++) {
            uint16_t v = pq ? (uint16_t)be16(j, at + 2u * (uint32_t)i) : j->d[at + (uint32_t)i];
            j->q[tq][zigzag[i]] = v;
        }
        j->qdef[tq] = true;
        at += 64u * (pq ? 2u : 1u);
    }
    return 0;
}

static int start_frame(struct jd *j, uint32_t at, uint32_t end, bool progressive)
{
    if (j->frame || end - at < 6)
        return E_INVAL;
    int p = j->d[at], h = be16(j, at + 1), w = be16(j, at + 3), nc = j->d[at + 5];
    if (p != 8 || !w || !h || w > MAX_DIM || h > MAX_DIM || (uint32_t)w * (uint32_t)h > MAX_PIXELS)
        return E_INVAL;             /* 12-bit samples, a height given later (DNL), too big */
    if ((nc != 1 && nc != 3 && nc != 4) || end - at < 6u + 3u * (uint32_t)nc)
        return E_INVAL;
    j->w = w;
    j->h = h;
    j->nc = nc;
    j->progressive = progressive;
    j->hmax = j->vmax = 1;
    for (int i = 0; i < nc; i++) {
        struct comp *c = &j->c[i];
        c->id = j->d[at + 6 + 3 * i];
        c->h = j->d[at + 7 + 3 * i] >> 4;
        c->v = j->d[at + 7 + 3 * i] & 15;
        c->tq = j->d[at + 8 + 3 * i];
        if (c->h < 1 || c->h > 4 || c->v < 1 || c->v > 4 || c->tq > 3)
            return E_INVAL;
        for (int k = 0; k < i; k++)
            if (j->c[k].id == c->id)
                return E_INVAL;
        j->hmax = MAX(j->hmax, c->h);
        j->vmax = MAX(j->vmax, c->v);
    }
    j->mcux = (w + 8 * j->hmax - 1) / (8 * j->hmax);
    j->mcuy = (h + 8 * j->vmax - 1) / (8 * j->vmax);
    for (int i = 0; i < nc; i++) {
        struct comp *c = &j->c[i];
        c->cw = (w * c->h + j->hmax - 1) / j->hmax;
        c->ch = (h * c->v + j->vmax - 1) / j->vmax;
        c->bw = j->mcux * c->h;
        c->bh = j->mcuy * c->v;
        size_t n = (size_t)c->bw * (size_t)c->bh * 64;
        c->coef = kzalloc(n * sizeof(int16_t));
        if (!c->coef)
            return E_NOMEM;
    }
    j->frame = true;
    return 0;
}

/* ---- decoding blocks ---- */
static void block_sequential(struct jd *j, struct comp *c, int16_t *b)
{
    int t = decode(j, &j->dc[c->td]);
    c->pred = (int16_t)(c->pred + receive_extend(j, t));     /* a damaged file can't overflow it */
    b[0] = (int16_t)c->pred;
    for (int k = 1; k < 64;) {
        int rs = decode(j, &j->ac[c->ta]), r = rs >> 4, s = rs & 15;
        if (s) {
            k += r;
            if (k > 63) {
                j->bad = true;
                return;
            }
            b[zigzag[k++]] = (int16_t)receive_extend(j, s);
        } else if (r == 15) {
            k += 16;
        } else {
            break;
        }
    }
}

static void block_dc_first(struct jd *j, struct comp *c, int16_t *b, int al)
{
    int t = decode(j, &j->dc[c->td]);
    c->pred = (int16_t)(c->pred + receive_extend(j, t));
    b[0] = (int16_t)(c->pred * (1 << al));
}

static void block_dc_refine(struct jd *j, int16_t *b, int al)
{
    if (get_bit(j))
        b[0] = (int16_t)(b[0] | (1 << al));
}

static void block_ac_first(struct jd *j, struct comp *c, int16_t *b, int ss, int se, int al)
{
    if (j->eobrun) {
        j->eobrun--;
        return;
    }
    for (int k = ss; k <= se;) {
        int rs = decode(j, &j->ac[c->ta]), r = rs >> 4, s = rs & 15;
        if (s) {
            k += r;
            if (k > se) {
                j->bad = true;
                return;
            }
            b[zigzag[k++]] = (int16_t)(receive_extend(j, s) * (1 << al));
        } else if (r == 15) {
            k += 16;
        } else {
            /* an end-of-band run: this block and 2^r - 1 + more after it */
            j->eobrun = (1 << r) - 1;
            if (r)
                j->eobrun += (int)get_bits(j, r);
            return;
        }
    }
}

/* a coefficient already non-zero gets its next bit (T.81 G.1.2.3) */
static void refine(struct jd *j, int16_t *v, int p1)
{
    if (get_bit(j) && !(*v & p1))
        *v = (int16_t)(*v >= 0 ? *v + p1 : *v - p1);
}

static void block_ac_refine(struct jd *j, struct comp *c, int16_t *b, int ss, int se, int al)
{
    int p1 = 1 << al;
    int k = ss;
    if (!j->eobrun) {
        for (; k <= se; k++) {
            int rs = decode(j, &j->ac[c->ta]), r = rs >> 4, s = rs & 15, val = 0;
            if (s) {
                if (s != 1) {
                    j->bad = true;
                    return;
                }
                val = get_bit(j) ? p1 : -p1;
            } else if (r != 15) {
                j->eobrun = 1 << r;
                if (r)
                    j->eobrun += (int)get_bits(j, r);
                break;
            }
            /* skip r zero coefficients, refining the non-zero ones passed */
            for (; k <= se; k++) {
                int16_t *v = &b[zigzag[k]];
                if (*v)
                    refine(j, v, p1);
                else if (r-- == 0)
                    break;
            }
            if (val && k <= se)
                b[zigzag[k]] = (int16_t)val;
        }
    }
    if (j->eobrun) {
        for (; k <= se; k++) {
            int16_t *v = &b[zigzag[k]];
            if (*v)
                refine(j, v, p1);
        }
        j->eobrun--;
    }
}

static void decode_block(struct jd *j, struct comp *c, int bx, int by, int ss, int se, int ah, int al)
{
    if (bx >= c->bw || by >= c->bh)
        return;
    int16_t *b = c->coef + ((size_t)by * (size_t)c->bw + (size_t)bx) * 64;
    if (!j->progressive)
        block_sequential(j, c, b);
    else if (ss == 0)
        ah ? block_dc_refine(j, b, al) : block_dc_first(j, c, b, al);
    else
        ah ? block_ac_refine(j, c, b, ss, se, al) : block_ac_first(j, c, b, ss, se, al);
}

/* after each restart interval: the RSTn marker, and the predictions start again */
static void restart(struct jd *j, struct comp **sc, int ns)
{
    j->bits = 0;
    j->nbits = 0;
    j->at_marker = false;
    /* the bits left before it are padding: on to the marker */
    while (j->pos + 1 < j->len && !(j->d[j->pos] == 0xFF && j->d[j->pos + 1] && j->d[j->pos + 1] != 0xFF))
        j->pos++;
    if (j->pos + 1 < j->len && (j->d[j->pos + 1] & 0xF8) == 0xD0)
        j->pos += 2;
    for (int i = 0; i < ns; i++)
        sc[i]->pred = 0;
    j->eobrun = 0;
}

static int scan(struct jd *j, uint32_t at, uint32_t end)
{
    if (!j->frame || end - at < 1)
        return E_INVAL;
    int ns = j->d[at];
    if (ns < 1 || ns > j->nc || end - at < 4u + 2u * (uint32_t)ns)
        return E_INVAL;
    struct comp *sc[4];
    for (int i = 0; i < ns; i++) {
        int id = j->d[at + 1 + 2 * i], t = j->d[at + 2 + 2 * i];
        sc[i] = NULL;
        for (int k = 0; k < j->nc; k++)
            if (j->c[k].id == id)
                sc[i] = &j->c[k];
        if (!sc[i] || (t >> 4) > 3 || (t & 15) > 3)
            return E_INVAL;
        sc[i]->td = t >> 4;
        sc[i]->ta = t & 15;
    }
    uint32_t p = at + 1 + 2u * (uint32_t)ns;
    int ss = j->d[p], se = j->d[p + 1], ah = j->d[p + 2] >> 4, al = j->d[p + 2] & 15;
    if (j->progressive) {
        if (ss > se || se > 63 || (ss == 0) != (se == 0) || (ss && ns != 1) || al > 13 || ah > 13)
            return E_INVAL;
    } else if (ss != 0 || se != 63 || ah || al) {
        return E_INVAL;
    }
    for (int i = 0; i < ns; i++)
        sc[i]->pred = 0;
    j->eobrun = 0;
    j->bits = 0;
    j->nbits = 0;
    j->at_marker = false;
    j->pos = end;

    int n = 0, interval = j->restart;
    if (ns == 1) {
        /* one component: its blocks in order, each its own MCU */
        struct comp *c = sc[0];
        int bx = (c->cw + 7) / 8, by = (c->ch + 7) / 8;
        for (int y = 0; y < by && !j->bad; y++)
            for (int x = 0; x < bx && !j->bad; x++) {
                if (interval && n && n % interval == 0)
                    restart(j, sc, ns);
                decode_block(j, c, x, y, ss, se, ah, al);
                n++;
            }
    } else {
        for (int my = 0; my < j->mcuy && !j->bad; my++)
            for (int mx = 0; mx < j->mcux && !j->bad; mx++) {
                if (interval && n && n % interval == 0)
                    restart(j, sc, ns);
                for (int i = 0; i < ns; i++)
                    for (int v = 0; v < sc[i]->v; v++)
                        for (int h = 0; h < sc[i]->h; h++)
                            decode_block(j, sc[i], mx * sc[i]->h + h, my * sc[i]->v + v, ss, se, ah, al);
                n++;
            }
    }
    j->scanned = true;
    /* on to the next marker */
    while (j->pos + 1 < j->len &&
           !(j->d[j->pos] == 0xFF && j->d[j->pos + 1] && j->d[j->pos + 1] != 0xFF &&
             (j->d[j->pos + 1] & 0xF8) != 0xD0))
        j->pos++;
    return j->bad ? E_INVAL : 0;
}

/* ---- pixels ---- */
static uint8_t clamp8(int32_t v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }

static void idct_block(const int16_t *b, const uint16_t *q, uint8_t *out, int stride)
{
    int32_t f[64], t[64];
    for (int i = 0; i < 64; i++) {
        int32_t v = (int32_t)b[i] * q[i];
        f[i] = v > (1 << 20) ? 1 << 20 : v < -(1 << 20) ? -(1 << 20) : v;   /* past any real image's */
    }
    /* rows: t[v][x] = sum over u of F[v][u] cos..., kept in units of 2^-4 */
    for (int v = 0; v < 8; v++) {
        const int32_t *row = f + 8 * v;
        bool ac = false;
        for (int u = 1; u < 8; u++)
            ac |= row[u] != 0;
        for (int x = 0; x < 8; x++) {
            int64_t s = (int64_t)row[0] * idct_cos[x][0];
            if (ac)
                for (int u = 1; u < 8; u++)
                    s += (int64_t)row[u] * idct_cos[x][u];
            t[8 * v + x] = (int32_t)((s + (1 << 8)) >> 9);
        }
    }
    /* columns */
    for (int x = 0; x < 8; x++)
        for (int y = 0; y < 8; y++) {
            int64_t s = 0;
            for (int v = 0; v < 8; v++)
                s += (int64_t)t[8 * v + x] * idct_cos[y][v];
            out[y * stride + x] = clamp8((int32_t)((s + (1 << 16)) >> 17) + 128);
        }
}

/* component c's sample at output pixel (x, y), upsampled bilinearly */
static int sample(const struct jd *j, const struct comp *c, int x, int y)
{
    int stride = c->bw * 8;
    if (c->h == j->hmax && c->v == j->vmax)
        return c->plane[(size_t)y * (size_t)stride + (size_t)x];
    /* the sample centres, in 1/256ths of a sample (JFIF: centred siting) */
    int fx = ((2 * x + 1) * c->h * 128) / j->hmax - 128;
    int fy = ((2 * y + 1) * c->v * 128) / j->vmax - 128;
    int x0 = fx >> 8, y0 = fy >> 8, ax = fx & 255, ay = fy & 255;
    int x1 = x0 + 1, y1 = y0 + 1;
    x0 = x0 < 0 ? 0 : x0 >= c->cw ? c->cw - 1 : x0;
    x1 = x1 < 0 ? 0 : x1 >= c->cw ? c->cw - 1 : x1;
    y0 = y0 < 0 ? 0 : y0 >= c->ch ? c->ch - 1 : y0;
    y1 = y1 < 0 ? 0 : y1 >= c->ch ? c->ch - 1 : y1;
    const uint8_t *p = c->plane;
    int a = p[(size_t)y0 * (size_t)stride + (size_t)x0] * (256 - ax) + p[(size_t)y0 * (size_t)stride + (size_t)x1] * ax;
    int b = p[(size_t)y1 * (size_t)stride + (size_t)x0] * (256 - ax) + p[(size_t)y1 * (size_t)stride + (size_t)x1] * ax;
    return (a * (256 - ay) + b * ay + (1 << 15)) >> 16;
}

static int finish(struct jd *j, uint32_t **out)
{
    for (int i = 0; i < j->nc; i++) {
        struct comp *c = &j->c[i];
        if (!j->qdef[c->tq])
            return E_INVAL;
        int stride = c->bw * 8;
        c->plane = kmalloc((size_t)stride * (size_t)c->bh * 8);
        if (!c->plane)
            return E_NOMEM;
        for (int by = 0; by < c->bh; by++)
            for (int bx = 0; bx < c->bw; bx++)
                idct_block(c->coef + ((size_t)by * (size_t)c->bw + (size_t)bx) * 64, j->q[c->tq],
                           c->plane + (size_t)by * 8 * (size_t)stride + (size_t)bx * 8, stride);
        kfree(c->coef);
        c->coef = NULL;
    }
    uint32_t *px = kmalloc((size_t)j->w * (size_t)j->h * 4);
    if (!px)
        return E_NOMEM;
    for (int y = 0; y < j->h; y++) {
        uint32_t *row = px + (size_t)y * (size_t)j->w;
        for (int x = 0; x < j->w; x++) {
            int yy = sample(j, &j->c[0], x, y);
            if (j->nc == 1) {
                row[x] = (uint32_t)yy * 0x010101u;
                continue;
            }
            int cb = sample(j, &j->c[1], x, y), cr = sample(j, &j->c[2], x, y);
            int r, g, b;
            if (j->nc == 4 ? !j->ycck : j->rgb) {
                r = yy;
                g = cb;
                b = cr;
            } else {
                /* JFIF's YCbCr to RGB, in units of 2^-16 */
                cb -= 128;
                cr -= 128;
                r = yy + ((91881 * cr + 32768) >> 16);
                g = yy + ((-22554 * cb - 46802 * cr + 32768) >> 16);
                b = yy + ((116130 * cb + 32768) >> 16);
            }
            if (j->nc == 4) {
                /* r, g and b are cyan, magenta and yellow (YCCK gives what they
                 * leave of red, green and blue); less ink, more light */
                int k = sample(j, &j->c[3], x, y);
                r = clamp8(r), g = clamp8(g), b = clamp8(b);
                if (j->ycck)
                    r = 255 - r, g = 255 - g, b = 255 - b;
                if (!j->adobe)
                    r = 255 - r, g = 255 - g, b = 255 - b, k = 255 - k;
                r = r * k / 255, g = g * k / 255, b = b * k / 255;
            }
            row[x] = (uint32_t)clamp8(r) << 16 | (uint32_t)clamp8(g) << 8 | clamp8(b);
        }
    }
    *out = px;
    return 0;
}

bool jpeg_is_jpeg(const uint8_t *d, uint32_t len)
{
    return len >= 4 && d[0] == 0xFF && d[1] == 0xD8 && d[2] == 0xFF;
}

int jpeg_decode(const uint8_t *data, uint32_t len, uint32_t **out, int *ow, int *oh)
{
    if (!jpeg_is_jpeg(data, len))
        return E_INVAL;
    struct jd *j = kzalloc(sizeof *j);
    if (!j)
        return E_NOMEM;
    j->d = data;
    j->len = len;
    j->pos = 2;
    int r = 0;
    bool ended = false;
    while (!r && !ended) {
        /* the next marker, past any fill bytes */
        while (j->pos < len && j->d[j->pos] != 0xFF)
            j->pos++;
        while (j->pos < len && j->d[j->pos] == 0xFF)
            j->pos++;
        if (j->pos >= len)
            break;                          /* cut short: keep what came */
        uint8_t m = j->d[j->pos++];
        if (m == 0xD9) {                    /* EOI */
            ended = true;
            break;
        }
        if ((m & 0xF8) == 0xD0 || m == 0x01)
            continue;                       /* RSTn, TEM: no length */
        if (j->pos + 2 > len) {
            r = E_INVAL;
            break;
        }
        uint32_t seglen = (uint32_t)be16(j, j->pos);
        if (seglen < 2 || j->pos + seglen > len) {
            r = E_INVAL;
            break;
        }
        uint32_t at = j->pos + 2, end = j->pos + seglen;
        j->pos = end;
        switch (m) {
        case 0xC0:
        case 0xC1: r = start_frame(j, at, end, false); break;
        case 0xC2: r = start_frame(j, at, end, true); break;
        case 0xC4: r = define_huffman(j, at, end); break;
        case 0xDB: r = define_quant(j, at, end); break;
        case 0xDD: j->restart = end - at >= 2 ? be16(j, at) : 0; break;
        case 0xDA:
            r = scan(j, at, end);
            if (r == E_INVAL && j->scanned && j->progressive)
                r = 0, ended = true;        /* a damaged later scan: show what is there */
            break;
        case 0xEE:                          /* APP14: Adobe's colour transform */
            if (end - at >= 12 && j->d[at] == 'A' && j->d[at + 1] == 'd' && j->d[at + 2] == 'o' &&
                j->d[at + 3] == 'b' && j->d[at + 4] == 'e') {
                j->rgb = j->d[at + 11] == 0;
                j->ycck = j->d[at + 11] == 2;
                j->adobe = true;
            }
            break;
        default:
            if (m >= 0xC3 && m <= 0xCF && m != 0xC4 && m != 0xC8 && m != 0xCC)
                r = E_INVAL;                /* lossless, hierarchical, arithmetic */
            break;
        }
    }
    if (!r && !j->scanned)
        r = E_INVAL;
    /* no Adobe segment, components named R, G and B: RGB as it stands */
    if (!r && !j->adobe && j->nc == 3 && j->c[0].id == 'R' && j->c[1].id == 'G' && j->c[2].id == 'B')
        j->rgb = true;
    if (!r)
        r = finish(j, out);
    if (!r) {
        *ow = j->w;
        *oh = j->h;
    }
    for (int i = 0; i < 4; i++) {
        kfree(j->c[i].coef);
        kfree(j->c[i].plane);
    }
    kfree(j);
    return r;
}
