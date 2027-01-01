/*
 * WebP pictures: see webp.h. Original code, written from the specifications:
 * RFC 9649 (the container, the lossless format, transparency, moving
 * pictures) and RFC 6386 (VP8, whose key frames are the lossy format).
 *
 * In here: bits; the lossless format; VP8: reading numbers, predicting,
 * transforms, the smoothing of block edges, colours; transparency; and the
 * container with its frames.
 */
#include "gfx/webp.h"
#include "gfx/vp8tables.h"
#include "heap.h"
#include "kprintf.h"

#define MAX_PIXELS (40 << 20)
#define MAX_FRAMES 2000

static int clip(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
static uint32_t le(const uint8_t *p, int n)
{
    uint32_t v = 0;
    while (n--)
        v = v << 8 | p[n];
    return v;
}

/* ---- the lossless format ---- */
struct bits { const uint8_t *d; uint32_t n, at; uint64_t have; int count; bool over; };

static void fill(struct bits *b)
{
    while (b->count <= 56) {
        if (b->at < b->n)
            b->have |= (uint64_t)b->d[b->at] << b->count;
        else if (b->at > b->n + 16)
            b->over = true;
        b->at++;
        b->count += 8;
    }
}
static uint32_t take(struct bits *b, int n)
{
    if (b->count < n)
        fill(b);
    uint32_t v = (uint32_t)(b->have & ((1ull << n) - 1));
    b->have >>= n;
    b->count -= n;
    return v;
}

/* A prefix code: what the next FAST bits mean; longer codes go on in a
 * table of their own after it. An entry: value << 4 | length. */
#define FAST 8
struct code { uint32_t *t; };           /* in the group's memory */

/* Makes the table for n symbols of these lengths (0-15); its size, 0: not a
 * proper code. t NULL: only the size. */
static uint32_t make_code(uint32_t *t, const uint8_t *len, int n)
{
    int count[16] = { 0 }, next[16], used = 0, only = 0;
    for (int i = 0; i < n; i++)
        if (len[i])
            count[len[i]]++, used++, only = i;
    if (used <= 1) {                    /* one symbol takes no bits at all */
        for (int i = 0; i < 1 << FAST && t; i++)
            t[i] = (uint32_t)only << 4;
        return 1 << FAST;
    }
    int code = 0, left = 1;
    for (int k = 1; k < 16; k++) {
        code = (code + count[k - 1] * (k > 1)) << 1;
        next[k] = code;
        left = left * 2 - count[k];
        if (left < 0)
            return 0;
    }
    if (left)
        return 0;
    /* longer ones: each first FAST bits that begin some get room for the longest */
    uint32_t size = 1 << FAST;
    uint8_t deep[1 << FAST] = { 0 };
    for (int pass = 0; pass < 2; pass++) {
        int at[16];
        memcpy(at, next, sizeof at);
        for (int i = 0; i < n; i++) {
            int k = len[i];
            if (!k)
                continue;
            uint32_t c = (uint32_t)at[k]++, r = 0;
            for (int j = 0; j < k; j++)         /* (read from its first bit, which is the lowest) */
                r |= (c >> j & 1) << (k - 1 - j);
            if (!pass) {
                if (k > FAST && deep[r & 255] < k - FAST)
                    deep[r & 255] = (uint8_t)(k - FAST);
            } else if (k <= FAST) {
                for (uint32_t j = r; j < 1 << FAST; j += 1u << k)
                    t[j] = (uint32_t)i << 4 | (uint32_t)k;
            } else {
                uint32_t to = t[r & 255] >> 8;
                for (uint32_t j = r >> FAST; j < 1u << deep[r & 255]; j += 1u << (k - FAST))
                    t[to + j] = (uint32_t)i << 4 | (uint32_t)(k - FAST);
            }
        }
        if (!pass)
            for (int i = 0; i < 1 << FAST; i++)
                if (deep[i]) {
                    if (t)
                        t[i] = size << 8 | (uint32_t)deep[i] << 4 | 15;
                    size += 1u << deep[i];
                }
        if (!t)
            break;
    }
    return size;
}

static inline uint32_t symbol(struct bits *b, const uint32_t *t)
{
    if (b->count < 16)
        fill(b);
    uint32_t e = t[b->have & 255];
    if ((e & 15) == 15) {
        b->have >>= FAST;
        b->count -= FAST;
        e = t[(e >> 8) + (b->have & ((1u << (e >> 4 & 15)) - 1))];
    }
    b->have >>= e & 15;
    b->count -= (int)(e & 15);
    return e >> 4;
}

/* The lengths of one code's symbols, as they are written. */
static bool read_lengths(struct bits *b, uint8_t *len, int n)
{
    static const uint8_t order[19] = { 17, 18, 0, 1, 2, 3, 4, 5, 16, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
    memset(len, 0, (size_t)n);
    if (take(b, 1)) {
        int two = (int)take(b, 1), a = (int)take(b, take(b, 1) ? 8 : 1);
        if (a >= n)
            return false;
        len[a] = 1;
        if (two) {
            a = (int)take(b, 8);
            if (a >= n)
                return false;
            len[a] = 1;
        }
        return true;
    }
    uint8_t first[19] = { 0 };
    uint32_t t[1 << FAST];
    int k = 4 + (int)take(b, 4), most = n, before = 8;
    for (int i = 0; i < k; i++)
        first[order[i]] = (uint8_t)take(b, 3);
    if (make_code(t, first, 19) != 1 << FAST)
        return false;
    if (take(b, 1)) {
        int w = 2 + 2 * (int)take(b, 3);
        most = 2 + (int)take(b, w);
        if (most > n)
            return false;
    }
    for (int i = 0; i < n && most-- > 0;) {
        uint32_t s = symbol(b, t);
        if (b->over)
            return false;
        if (s < 16) {
            len[i++] = (uint8_t)s;
            before = s ? (int)s : before;
            continue;
        }
        int times = s == 16 ? 3 + (int)take(b, 2) : s == 17 ? 3 + (int)take(b, 3) : 11 + (int)take(b, 7);
        if (i + times > n)
            return false;
        while (times--)
            len[i++] = s == 16 ? (uint8_t)before : 0;
    }
    return true;
}

static const int8_t near_by[120][2] = {
    {0,1},{1,0},{1,1},{-1,1},{0,2},{2,0},{1,2},{-1,2},{2,1},{-2,1},{2,2},{-2,2},{0,3},{3,0},{1,3},{-1,3},{3,1},{-3,1},{2,3},{-2,3},{3,2},
    {-3,2},{0,4},{4,0},{1,4},{-1,4},{4,1},{-4,1},{3,3},{-3,3},{2,4},{-2,4},{4,2},{-4,2},{0,5},{3,4},{-3,4},{4,3},{-4,3},{5,0},{1,5},{-1,5},
    {5,1},{-5,1},{2,5},{-2,5},{5,2},{-5,2},{4,4},{-4,4},{3,5},{-3,5},{5,3},{-5,3},{0,6},{6,0},{1,6},{-1,6},{6,1},{-6,1},{2,6},{-2,6},{6,2},
    {-6,2},{4,5},{-4,5},{5,4},{-5,4},{3,6},{-3,6},{6,3},{-6,3},{0,7},{7,0},{1,7},{-1,7},{5,5},{-5,5},{7,1},{-7,1},{4,6},{-4,6},{6,4},{-6,4},
    {2,7},{-2,7},{7,2},{-7,2},{3,7},{-3,7},{7,3},{-7,3},{5,6},{-5,6},{6,5},{-6,5},{8,0},{4,7},{-4,7},{7,4},{-7,4},{8,1},{8,2},{6,6},{-6,6},
    {8,3},{5,7},{-5,7},{7,5},{-7,5},{8,4},{6,7},{-6,7},{7,6},{-7,6},{8,5},{7,7},{-7,7},{8,6},{8,7}
};

static uint32_t far(struct bits *b, uint32_t prefix)   /* a length or a distance */
{
    if (prefix < 4)
        return prefix + 1;
    int extra = (int)(prefix - 2) >> 1;
    return ((2 + (prefix & 1)) << extra) + take(b, extra) + 1;
}

/* One picture of the format: w x h pixels, kmalloc'd; NULL: damaged, or no
 * memory. main: the picture itself, which may use many sets of codes. */
static uint32_t *read_pixels(struct bits *b, int w, int h, bool main)
{
    int cache_bits = 0, block = 0, across = 0;
    uint32_t sets = 1;
    uint32_t *px = NULL, *which = NULL, *cache = NULL, *tables = NULL, *start = NULL;
    uint8_t *len = NULL;
    bool ok = false;
    if (take(b, 1)) {
        cache_bits = (int)take(b, 4);
        if (cache_bits < 1 || cache_bits > 11)
            return NULL;
    }
    if (main && take(b, 1)) {
        block = (int)take(b, 3) + 2;
        across = (w + (1 << block) - 1) >> block;
        int down = (h + (1 << block) - 1) >> block;
        which = read_pixels(b, across, down, false);
        if (!which)
            return NULL;
        for (int i = 0; i < across * down; i++) {
            which[i] = which[i] >> 8 & 0xffff;
            sets = which[i] >= sets ? which[i] + 1 : sets;
        }
    }
    int green = 256 + 24 + (cache_bits ? 1 << cache_bits : 0);
    uint32_t room = 0, used = 0;
    len = kmalloc((size_t)green);
    start = kmalloc((size_t)sets * 5 * sizeof *start);
    px = kmalloc((size_t)w * (size_t)h * 4);
    cache = kzalloc((size_t)4 << cache_bits);
    if (!len || !start || !px || !cache)
        goto out;
    for (uint32_t i = 0; i < sets * 5; i++) {
        int n = i % 5 == 0 ? green : i % 5 == 4 ? 40 : 256;
        uint32_t size;
        if (!read_lengths(b, len, n) || b->over || !(size = make_code(NULL, len, n)))
            goto out;
        if (used + size > room) {
            uint32_t more = (used + size) * 2;
            uint32_t *t = kmalloc((size_t)more * 4);
            if (!t)
                goto out;
            if (used)
                memcpy(t, tables, (size_t)used * 4);
            kfree(tables);
            tables = t;
            room = more;
        }
        make_code(tables + used, len, n);
        start[i] = used;
        used += size;
    }
    uint32_t n = (uint32_t)w * (uint32_t)h, kept = 0;
    const uint32_t *t[5];
    for (int k = 0; k < 5; k++)
        t[k] = tables + start[k];
    uint32_t mask = block ? (1u << block) - 1 : 0xffffffff;
    for (uint32_t i = 0, x = 0, y = 0; i < n;) {
        if (which && (!(x & mask) || !x)) {
            uint32_t set = which[(y >> block) * (uint32_t)across + (x >> block)];
            for (int k = 0; k < 5; k++)
                t[k] = tables + start[set * 5 + (uint32_t)k];
        }
        uint32_t s = symbol(b, t[0]);
        if (s < 256) {
            uint32_t r = symbol(b, t[1]), bl = symbol(b, t[2]), a = symbol(b, t[3]);
            px[i++] = a << 24 | r << 16 | s << 8 | bl;
            x++;
        } else if (s < 280) {
            uint32_t run = far(b, s - 256), code = far(b, symbol(b, t[4])), back;
            if (code > 120) {
                back = code - 120;
            } else {
                int64_t d = near_by[code - 1][0] + (int64_t)near_by[code - 1][1] * w;
                back = d < 1 ? 1 : (uint32_t)d;
            }
            if (back > i || run > n - i)
                goto out;
            for (uint32_t k = 0; k < run; k++, i++)
                px[i] = px[i - back];
            x += run;
        } else {
            for (; kept < i; kept++)            /* (those before it, put away when they are wanted) */
                cache[px[kept] * 0x1e35a7bdu >> (32 - cache_bits)] = px[kept];
            px[i++] = cache[s - 280];
            x++;
        }
        if (x >= (uint32_t)w) {
            y += x / (uint32_t)w;
            x %= (uint32_t)w;
            if (which && x & mask) {            /* a run ended inside a block */
                uint32_t set = y < (uint32_t)h ? which[(y >> block) * (uint32_t)across + (x >> block)] : 0;
                for (int k = 0; k < 5; k++)
                    t[k] = tables + start[set * 5 + (uint32_t)k];
            }
        } else if (which && s >= 256 && s < 280 && x & mask) {
            uint32_t set = which[(y >> block) * (uint32_t)across + (x >> block)];
            for (int k = 0; k < 5; k++)
                t[k] = tables + start[set * 5 + (uint32_t)k];
        }
        if (b->over)
            goto out;
    }
    ok = true;
out:
    kfree(which);
    kfree(len);
    kfree(start);
    kfree(cache);
    kfree(tables);
    if (!ok) {
        kfree(px);
        px = NULL;
    }
    return px;
}

static uint32_t mean2(uint32_t a, uint32_t b) { return (((a ^ b) & 0xfefefefe) >> 1) + (a & b); }
static uint32_t add4(uint32_t a, uint32_t b)
{
    return (((a & 0xff00ff00) + (b & 0xff00ff00)) & 0xff00ff00) | (((a & 0xff00ff) + (b & 0xff00ff)) & 0xff00ff);
}
static uint32_t guess(int mode, uint32_t l, uint32_t t, uint32_t tr, uint32_t tl)
{
    uint32_t out = 0, m;
    int pl = 0, pt = 0;
    switch (mode) {
    case 1: return l;
    case 2: return t;
    case 3: return tr;
    case 4: return tl;
    case 5: return mean2(mean2(l, tr), t);
    case 6: return mean2(l, tl);
    case 7: return mean2(l, t);
    case 8: return mean2(tl, t);
    case 9: return mean2(t, tr);
    case 10: return mean2(mean2(l, tl), mean2(t, tr));
    case 11:
        for (int s = 0; s < 32; s += 8) {
            int a = (int)(l >> s & 255), c = (int)(t >> s & 255), d = (int)(tl >> s & 255);
            pl += c > d ? c - d : d - c;
            pt += a > d ? a - d : d - a;
        }
        return pl < pt ? l : t;
    case 12:
        for (int s = 0; s < 32; s += 8)
            out |= (uint32_t)clip((int)(l >> s & 255) + (int)(t >> s & 255) - (int)(tl >> s & 255)) << s;
        return out;
    case 13:
        m = mean2(l, t);
        for (int s = 0; s < 32; s += 8) {
            int a = (int)(m >> s & 255);
            out |= (uint32_t)clip(a + (a - (int)(tl >> s & 255)) / 2) << s;
        }
        return out;
    }
    return 0xff000000;
}

/* A picture in the lossless format, after its header: 0xAARRGGBB. */
static uint32_t *lossless(struct bits *b, int w, int h)
{
    struct { int kind, bits, w; uint32_t *px; } tx[4];
    int n = 0, seen = 0, now = w;
    uint32_t *px = NULL;
    bool ok = false;
    while (take(b, 1)) {
        int kind = (int)take(b, 2), bits = 0;
        if (n == 4 || seen >> kind & 1)
            goto out;
        seen |= 1 << kind;
        tx[n].kind = kind;
        tx[n].w = now;
        tx[n].px = NULL;
        if (kind < 2) {
            bits = (int)take(b, 3) + 2;
            tx[n].px = read_pixels(b, (now + (1 << bits) - 1) >> bits, (h + (1 << bits) - 1) >> bits, false);
            if (!tx[n].px)
                goto out;
        } else if (kind == 3) {
            int colours = (int)take(b, 8) + 1;
            uint32_t *few = read_pixels(b, colours, 1, false);
            tx[n].px = few ? kzalloc(256 * 4) : NULL;
            for (int i = 0; i < colours && tx[n].px; i++)
                tx[n].px[i] = i ? add4(tx[n].px[i - 1], few[i]) : few[i];
            kfree(few);
            if (!tx[n].px)
                goto out;
            bits = colours <= 2 ? 3 : colours <= 4 ? 2 : colours <= 16 ? 1 : 0;
            now = (now + (1 << bits) - 1) >> bits;
        }
        tx[n++].bits = bits;
    }
    px = read_pixels(b, now, h, true);
    if (!px)
        goto out;
    for (int k = n - 1; k >= 0; k--) {
        int bits = tx[k].bits, wide = tx[k].w, across = (wide + (1 << bits) - 1) >> bits;
        const uint32_t *in = tx[k].px;
        if (tx[k].kind == 0) {
            for (int y = 0; y < h; y++) {
                uint32_t *p = px + (size_t)y * (size_t)wide, *up = p - wide;
                p[0] = add4(p[0], y ? up[0] : 0xff000000);
                if (!y) {
                    for (int x = 1; x < wide; x++)
                        p[x] = add4(p[x], p[x - 1]);
                    continue;
                }
                const uint32_t *m = in + (size_t)(y >> bits) * (size_t)across;
                for (int x = 1; x < wide; x++)  /* (up[wide] is this line's first) */
                    p[x] = add4(p[x], guess((int)(m[x >> bits] >> 8 & 15), p[x - 1], up[x], up[x + 1], up[x - 1]));
            }
        } else if (tx[k].kind == 1) {
            for (int y = 0; y < h; y++) {
                uint32_t *p = px + (size_t)y * (size_t)wide;
                const uint32_t *m = in + (size_t)(y >> bits) * (size_t)across;
                for (int x = 0; x < wide; x++) {
                    uint32_t c = p[x], e = m[x >> bits];
                    int g = (int8_t)(c >> 8), r = (int)(c >> 16 & 255), bl = (int)(c & 255);
                    r = (r + (((int8_t)e * g) >> 5)) & 255;
                    bl += ((int8_t)(e >> 8) * g) >> 5;
                    bl += ((int8_t)(e >> 16) * (int8_t)r) >> 5;
                    p[x] = (c & 0xff00ff00) | (uint32_t)r << 16 | (uint32_t)(bl & 255);
                }
            }
        } else if (tx[k].kind == 2) {
            for (size_t i = 0; i < (size_t)wide * (size_t)h; i++) {
                uint32_t g = px[i] >> 8 & 255;
                px[i] = (px[i] & 0xff00ff00) | (((px[i] & 0xff00ff) + (g << 16 | g)) & 0xff00ff);
            }
        } else if (!bits) {
            for (size_t i = 0; i < (size_t)wide * (size_t)h; i++)
                px[i] = in[px[i] >> 8 & 255];
        } else {
            uint32_t *all = kmalloc((size_t)wide * (size_t)h * 4);
            if (!all)
                goto out;
            int each = 8 >> bits;
            for (int y = 0; y < h; y++)
                for (int x = 0; x < wide; x++) {
                    uint32_t g = px[(size_t)y * (size_t)across + (size_t)(x >> bits)] >> 8 & 255;
                    all[(size_t)y * (size_t)wide + (size_t)x] = in[g >> ((x & ((1 << bits) - 1)) * each) & ((1u << each) - 1)];
                }
            kfree(px);
            px = all;
        }
    }
    ok = true;
out:
    for (int k = 0; k < n + 1 && k < 4; k++)
        if (k < n)
            kfree(tx[k].px);
    if (!ok) {
        kfree(px);
        px = NULL;
    }
    return px;
}

/* ---- VP8: numbers coded by how likely they are ---- */
struct arith { const uint8_t *d, *e; uint64_t v; int bits; uint32_t range; };  /* v: what is to be read, its top 8 + bits bits */

static void ar_begin(struct arith *a, const uint8_t *d, uint32_t n)
{
    a->d = d, a->e = d + n;
    a->v = 0;
    a->bits = -8;
    a->range = 255;
}
static inline int ar_bit(struct arith *a, int p)
{
    while (a->bits < 0) {
        a->v = a->v << 8 | (a->d < a->e ? *a->d++ : 0);
        a->bits += 8;
    }
    uint32_t split = 1 + (((a->range - 1) * (uint32_t)p) >> 8);
    uint64_t big = (uint64_t)split << a->bits;
    int bit = a->v >= big;
    if (bit)
        a->v -= big, a->range -= split;
    else
        a->range = split;
    if (a->range < 128) {
        int s = __builtin_clz(a->range) - 24;
        a->range <<= s;
        a->bits -= s;
    }
    return bit;
}
static int ar_num(struct arith *a, int n)
{
    int v = 0;
    while (n--)
        v = v * 2 + ar_bit(a, 128);
    return v;
}
static int ar_signed(struct arith *a, int n)    /* one that may be left out: 0 */
{
    if (!ar_bit(a, 128))
        return 0;
    int v = ar_num(a, n);
    return ar_bit(a, 128) ? -v : v;
}

enum { B_DC, B_TM, B_VE, B_HE, B_RD, B_VR, B_LD, B_VL, B_HD, B_HU };
enum { M_DC, M_TM, M_V, M_H, M_B };
struct step { int y1[2], y2[2], uv[2]; };       /* quantizer: first number, the others */
struct edge { uint8_t limit, inner, high; bool inside; };
struct vp8 {
    int w, h, mw, mh, ys, cs;           /* macroblocks; bytes in a line of y, of u and v */
    uint8_t *y, *u, *v;                 /* (16 and 8 more in front of each line, and a line above) */
    uint8_t *mem;
    uint8_t prob[4][8][3][11];
    struct step q[4];
    struct arith head, part[8];
    int parts;
    uint8_t *upmode, leftmode[4];       /* each small block's way of guessing, above and on the left */
    uint8_t (*upnz)[9], leftnz[9];      /* had they numbers? y 4, u 2, v 2, y2 */
    uint8_t *tops;                      /* the line above, unsmoothed: 16 y, 8 u, 8 v for each macroblock */
    struct edge *edges;
    int16_t c[25][16];
};

static void idct(const int16_t *in, uint8_t *to, int row)
{
    int t[16];
    for (int i = 0; i < 4; i++) {
        int a = in[i] + in[8 + i], b = in[i] - in[8 + i];
        int c = (in[4 + i] * 35468 >> 16) - (in[12 + i] + (in[12 + i] * 20091 >> 16));
        int d = (in[4 + i] + (in[4 + i] * 20091 >> 16)) + (in[12 + i] * 35468 >> 16);
        t[i] = a + d, t[12 + i] = a - d, t[4 + i] = b + c, t[8 + i] = b - c;
    }
    for (int i = 0; i < 4; i++, to += row) {
        const int *p = t + 4 * i;
        int a = p[0] + p[2] + 4, b = p[0] - p[2] + 4;
        int c = (p[1] * 35468 >> 16) - (p[3] + (p[3] * 20091 >> 16));
        int d = (p[1] + (p[1] * 20091 >> 16)) + (p[3] * 35468 >> 16);
        to[0] = (uint8_t)clip(to[0] + ((a + d) >> 3));
        to[3] = (uint8_t)clip(to[3] + ((a - d) >> 3));
        to[1] = (uint8_t)clip(to[1] + ((b + c) >> 3));
        to[2] = (uint8_t)clip(to[2] + ((b - c) >> 3));
    }
}

static void iwht(const int16_t *in, int16_t (*c)[16])   /* the 16 blocks' first numbers, from a block of their own */
{
    int t[16];
    for (int i = 0; i < 4; i++) {
        int a = in[i] + in[12 + i], b = in[4 + i] + in[8 + i], d = in[4 + i] - in[8 + i], e = in[i] - in[12 + i];
        t[i] = a + b, t[4 + i] = d + e, t[8 + i] = a - b, t[12 + i] = e - d;
    }
    for (int i = 0; i < 4; i++) {
        int a = t[4 * i] + t[4 * i + 3] + 3, b = t[4 * i + 1] + t[4 * i + 2], d = t[4 * i + 1] - t[4 * i + 2], e = t[4 * i] - t[4 * i + 3] + 3;
        c[4 * i][0] = (int16_t)((a + b) >> 3);
        c[4 * i + 1][0] = (int16_t)((d + e) >> 3);
        c[4 * i + 2][0] = (int16_t)((a - b) >> 3);
        c[4 * i + 3][0] = (int16_t)((e - d) >> 3);
    }
}

/* One block's numbers; had it any? */
static bool read_block(struct arith *a, uint8_t (*prob)[3][11], int ctx, int from, const int *q, int16_t *out)
{
    static const uint8_t zigzag[16] = { 0, 1, 4, 8, 5, 2, 3, 6, 9, 12, 13, 10, 7, 11, 14, 15 };
    static const uint8_t band[17] = { 0, 1, 2, 3, 6, 4, 5, 6, 6, 6, 6, 6, 6, 6, 6, 7, 0 };
    static const uint8_t cats[4][12] = { { 173, 148, 140 }, { 176, 155, 140, 135 }, { 180, 157, 141, 134, 130 },
                                         { 254, 254, 243, 230, 196, 177, 153, 140, 133, 130, 129 } };
    int n = from;
    const uint8_t *p = prob[band[n]][ctx];
    while (n < 16) {
        if (!ar_bit(a, p[0]))
            return n > from;
        while (!ar_bit(a, p[1])) {
            if (++n == 16)
                return true;
            p = prob[band[n]][0];
        }
        int v, next = 2;
        if (!ar_bit(a, p[2])) {
            v = 1, next = 1;
        } else if (!ar_bit(a, p[3])) {
            v = !ar_bit(a, p[4]) ? 2 : 3 + ar_bit(a, p[5]);
        } else if (!ar_bit(a, p[6])) {
            if (!ar_bit(a, p[7]))
                v = 5 + ar_bit(a, 159);
            else
                v = 7 + 2 * ar_bit(a, 165), v += ar_bit(a, 145);
        } else {
            int cat = 2 * ar_bit(a, p[8]);
            cat += ar_bit(a, p[9 + cat / 2]);
            v = 0;
            for (const uint8_t *k = cats[cat]; *k; k++)
                v = v * 2 + ar_bit(a, *k);
            v += 3 + (8 << cat);
        }
        if (ar_bit(a, 128))
            v = -v;
        out[zigzag[n]] = (int16_t)(v * q[n > 0]);
        n++;
        p = prob[band[n]][next];
    }
    return true;
}

/* Guesses a square of side n from what is above it and on its left. */
static void guess_square(uint8_t *p, int row, int n, int mode, int mx, int my)
{
    const uint8_t *up = p - row;
    int s = n == 16 ? 4 : 3;
    if (mode == M_DC) {
        int sum = 0, of = 0;
        for (int i = 0; i < n && my; i++)
            sum += up[i];
        for (int i = 0; i < n && mx; i++)
            sum += p[i * row - 1];
        of = !!my + !!mx;
        int v = !of ? 128 : of == 2 ? (sum + n) >> (s + 1) : (sum + n / 2) >> s;
        for (int y = 0; y < n; y++)
            memset(p + y * row, v, (size_t)n);
        return;
    }
    for (int y = 0; y < n; y++, p += row)
        for (int x = 0; x < n; x++)
            p[x] = mode == M_V ? up[x] : mode == M_H ? p[-1] : (uint8_t)clip(p[-1] + up[x] - up[-1]);
}

static void guess_small(uint8_t *p, int row, int mode, const uint8_t *tr)     /* 4 x 4; tr: above its right */
{
    /* e: round it, from the bottom left up, over the corner, to the far right */
    int e[13], v = 0;
    for (int i = 0; i < 4; i++)
        e[i] = p[(3 - i) * row - 1], e[5 + i] = p[i - row], e[9 + i] = tr[i];
    e[4] = p[-1 - row];
#define A3(i) ((e[(i) - 1] + 2 * e[i] + e[(i) + 1] + 2) >> 2)
#define A2(i) ((e[i] + e[(i) + 1] + 1) >> 1)
#define AT(x, y) p[(y) * row + (x)]
    switch (mode) {
    case B_DC:
        for (int i = 0; i < 4; i++)
            v += e[i] + e[5 + i];
        for (int y = 0; y < 4; y++)
            memset(p + y * row, (v + 4) >> 3, 4);
        break;
    case B_TM:
        for (int y = 0; y < 4; y++)
            for (int x = 0; x < 4; x++)
                AT(x, y) = (uint8_t)clip(e[3 - y] + e[5 + x] - e[4]);
        break;
    case B_VE:
        for (int x = 0; x < 4; x++)
            for (int y = 0; y < 4; y++)
                AT(x, y) = (uint8_t)A3(5 + x);
        break;
    case B_HE:
        for (int y = 0; y < 4; y++)
            memset(p + y * row, y < 3 ? A3(3 - y) : (e[1] + 3 * e[0] + 2) >> 2, 4);
        break;
    case B_LD:
        for (int y = 0; y < 4; y++)
            for (int x = 0; x < 4; x++)
                AT(x, y) = (uint8_t)(x + y < 6 ? A3(6 + x + y) : (e[11] + 3 * e[12] + 2) >> 2);
        break;
    case B_RD:
        for (int y = 0; y < 4; y++)
            for (int x = 0; x < 4; x++)
                AT(x, y) = (uint8_t)A3(4 + x - y);
        break;
    case B_VR:
        for (int x = 0; x < 4; x++) {
            AT(x, 0) = (uint8_t)A2(4 + x);
            AT(x, 1) = (uint8_t)A3(4 + x);
            if (x < 3)
                AT(x + 1, 2) = AT(x, 0), AT(x + 1, 3) = AT(x, 1);
        }
        AT(0, 2) = (uint8_t)A3(3);
        AT(0, 3) = (uint8_t)A3(2);
        break;
    case B_VL:
        for (int x = 0; x < 4; x++) {
            AT(x, 0) = (uint8_t)A2(5 + x);
            AT(x, 1) = (uint8_t)A3(6 + x);
            if (x)
                AT(x - 1, 2) = AT(x, 0), AT(x - 1, 3) = AT(x, 1);
        }
        AT(3, 2) = (uint8_t)A3(10);
        AT(3, 3) = (uint8_t)A3(11);
        break;
    case B_HD:
        for (int y = 0; y < 4; y++) {
            AT(0, y) = (uint8_t)A2(3 - y);
            AT(1, y) = (uint8_t)A3(4 - y);
        }
        AT(2, 0) = (uint8_t)A3(5), AT(3, 0) = (uint8_t)A3(6);
        for (int y = 1; y < 4; y++)
            AT(2, y) = AT(0, y - 1), AT(3, y) = AT(1, y - 1);
        break;
    case B_HU:
        for (int y = 0; y < 4; y++)
            for (int x = 0; x < 4; x++) {
                int k = x + 2 * y;              /* (going down the left side by halves) */
                AT(x, y) = (uint8_t)(k > 5 ? e[0] : k == 5 ? (e[1] + 3 * e[0] + 2) >> 2 : k & 1 ? A3(2 - k / 2) : A2(2 - k / 2));
            }
        break;
    }
#undef A3
#undef A2
#undef AT
}

/* ---- VP8: smoothing where blocks meet ---- */
static int s8(int v) { return v < -128 ? -128 : v > 127 ? 127 : v; }
static int apart(int a, int b) { return a > b ? a - b : b - a; }

static void soften(uint8_t *p, int d, bool outer)       /* p: just past the edge; d: one step across it */
{
    int p1 = p[-2 * d] - 128, p0 = p[-d] - 128, q0 = p[0] - 128, q1 = p[d] - 128;
    int a = s8((outer ? s8(p1 - q1) : 0) + 3 * (q0 - p0)), f = s8(a + 4) >> 3, g = s8(a + 3) >> 3;
    p[0] = (uint8_t)(s8(q0 - f) + 128);
    p[-d] = (uint8_t)(s8(p0 + g) + 128);
    if (!outer) {
        a = (f + 1) >> 1;
        p[d] = (uint8_t)(s8(q1 - a) + 128);
        p[-2 * d] = (uint8_t)(s8(p1 + a) + 128);
    }
}

/* n places along an edge. big: between macroblocks. */
static void smooth(uint8_t *p, int d, int along, int n, const struct edge *e, bool big, bool simple)
{
    int limit = (big ? 2 * (e->limit + 2) : 2 * e->limit) + e->inner, in = e->inner;
    for (; n--; p += along) {
        int p3, p2, p1 = p[-2 * d], p0 = p[-d], q0 = p[0], q1 = p[d], q2, q3;
        if (apart(p0, q0) * 2 + (apart(p1, q1) >> 1) > limit)
            continue;
        if (simple) {
            soften(p, d, true);
            continue;
        }
        p3 = p[-4 * d], p2 = p[-3 * d], q2 = p[2 * d], q3 = p[3 * d];
        if (apart(p3, p2) > in || apart(p2, p1) > in || apart(p1, p0) > in || apart(q3, q2) > in || apart(q2, q1) > in || apart(q1, q0) > in)
            continue;
        bool high = apart(p1, p0) > e->high || apart(q1, q0) > e->high;
        if (!big || high) {
            soften(p, d, high);
            continue;
        }
        int w = s8(s8(p1 - q1) + 3 * (q0 - p0));
        for (int k = 0; k < 3; k++) {
            int a = s8((27 - 9 * k) * w + 63 < 0 ? -((-(27 - 9 * k) * w - 63 + 127) >> 7) : ((27 - 9 * k) * w + 63) >> 7);
            p[k * d] = (uint8_t)(s8(p[k * d] - 128 - a) + 128);
            p[-(k + 1) * d] = (uint8_t)(s8(p[-(k + 1) * d] - 128 + a) + 128);
        }
    }
}

static void smooth_all(struct vp8 *c, bool simple)
{
    for (int my = 0; my < c->mh; my++)
        for (int mx = 0; mx < c->mw; mx++) {
            const struct edge *e = &c->edges[my * c->mw + mx];
            if (!e->limit)
                continue;
            uint8_t *y = c->y + my * 16 * c->ys + mx * 16, *uv[2] = { c->u + my * 8 * c->cs + mx * 8, c->v + my * 8 * c->cs + mx * 8 };
            for (int down = 0; down < 2; down++) {
                int ya = down ? c->ys : 1, yb = down ? 1 : c->ys, ca = down ? c->cs : 1, cb = down ? 1 : c->cs;
                if (down ? my : mx) {
                    smooth(y, ya, yb, 16, e, true, simple);
                    for (int k = 0; k < 2 && !simple; k++)
                        smooth(uv[k], ca, cb, 8, e, true, false);
                }
                if (!e->inside)
                    continue;
                for (int k = 4; k < 16; k += 4)
                    smooth(y + k * ya, ya, yb, 16, e, false, simple);
                for (int k = 0; k < 2 && !simple; k++)
                    smooth(uv[k] + 4 * ca, ca, cb, 8, e, false, false);
            }
        }
}

/* ---- VP8: the picture ---- */
static void vp8_free(struct vp8 *c)
{
    if (c)
        kfree(c->mem);
    kfree(c);
}

static struct vp8 *vp8_read(const uint8_t *d, uint32_t n)
{
    if (n < 10 || d[0] & 1 || d[3] != 0x9d || d[4] != 1 || d[5] != 0x2a)
        return NULL;
    uint32_t first = le(d, 3) >> 5;
    struct vp8 *c = kzalloc(sizeof *c);
    if (!c)
        return NULL;
    c->w = (int)(le(d + 6, 2) & 0x3fff), c->h = (int)(le(d + 8, 2) & 0x3fff);
    d += 10, n -= 10;
    if (!c->w || !c->h || first > n || (int64_t)c->w * c->h > MAX_PIXELS)
        return vp8_free(c), NULL;
    c->mw = (c->w + 15) / 16, c->mh = (c->h + 15) / 16;
    c->ys = c->mw * 16 + 16 + 16, c->cs = c->mw * 8 + 16;
    size_t ysize = (size_t)c->ys * (size_t)(c->mh * 16 + 1), csize = (size_t)c->cs * (size_t)(c->mh * 8 + 1), all = (size_t)c->mw * (size_t)c->mh;
    c->mem = kzalloc(ysize + 2 * csize + (size_t)c->mw * (4 + 9 + 32) + all * sizeof(struct edge));
    if (!c->mem)
        return vp8_free(c), NULL;
    uint8_t *m = c->mem;
    c->edges = (struct edge *)(void *)m, m += all * sizeof(struct edge);
    c->y = m + c->ys + 16, m += ysize;
    c->u = m + c->cs + 8, m += csize;
    c->v = m + c->cs + 8, m += csize;
    c->upmode = m, m += c->mw * 4;
    c->upnz = (void *)m, m += c->mw * 9;
    c->tops = m;

    struct arith *a = &c->head;
    ar_begin(a, d, first);
    ar_num(a, 2);                               /* colour space; are the numbers clipped: they always are here */
    bool segs = ar_bit(a, 128), map = false, whole = false;
    int segq[4] = { 0 }, segl[4] = { 0 }, segp[3] = { 255, 255, 255 };
    if (segs) {
        map = ar_bit(a, 128);
        if (ar_bit(a, 128)) {
            whole = ar_bit(a, 128);
            for (int i = 0; i < 4; i++)
                segq[i] = ar_signed(a, 7);
            for (int i = 0; i < 4; i++)
                segl[i] = ar_signed(a, 6);
        }
        for (int i = 0; i < 3 && map; i++)
            segp[i] = ar_bit(a, 128) ? ar_num(a, 8) : 255;
    }
    bool simple = ar_bit(a, 128);
    int level = ar_num(a, 6), sharp = ar_num(a, 3), more = 0, more_b = 0;
    if (ar_bit(a, 128) && ar_bit(a, 128))       /* changes by kind: of them, a still picture has two */
        for (int i = 0; i < 8; i++) {
            bool set = ar_bit(a, 128);
            int v = set ? ar_num(a, 6) : 0;
            v = set && ar_bit(a, 128) ? -v : v;
            if (!i)
                more = v;
            if (i == 4)
                more_b = v;
        }
    c->parts = 1 << ar_num(a, 2);
    d += first, n -= first;
    uint32_t sizes = 3 * (uint32_t)(c->parts - 1);
    if (n < sizes)
        return vp8_free(c), NULL;
    for (uint32_t i = 0, at = 0, left = n - sizes; i < (uint32_t)c->parts; i++) {
        uint32_t size = i < (uint32_t)c->parts - 1 ? le(d + 3 * i, 3) : left;
        size = size > left - at ? left - at : size;
        ar_begin(&c->part[i], d + sizes + at, size);
        at += size;
    }
    int qi = ar_num(a, 7), dq[5];
    for (int i = 0; i < 5; i++)
        dq[i] = ar_signed(a, 4);
    for (int i = 0; i < 4; i++) {
        int base = segs ? segq[i] + (whole ? 0 : qi) : qi;
#define Q(k) (base + (k) < 0 ? 0 : base + (k) > 127 ? 127 : base + (k))
        struct step *q = &c->q[i];
        q->y1[0] = vp8_dc[Q(dq[0])], q->y1[1] = vp8_ac[Q(0)];
        q->y2[0] = vp8_dc[Q(dq[1])] * 2, q->y2[1] = vp8_ac[Q(dq[2])] * 155 / 100;
        q->y2[1] = q->y2[1] < 8 ? 8 : q->y2[1];
        q->uv[0] = vp8_dc[Q(dq[3])], q->uv[1] = vp8_ac[Q(dq[4])];
        q->uv[0] = q->uv[0] > 132 ? 132 : q->uv[0];
#undef Q
    }
    ar_bit(a, 128);                             /* (only for what follows in a film) */
    memcpy(c->prob, vp8_start, sizeof c->prob);
    for (int i = 0; i < 4 * 8 * 3 * 11; i++)
        if (ar_bit(a, (&vp8_change[0][0][0][0])[i]))
            (&c->prob[0][0][0][0])[i] = (uint8_t)ar_num(a, 8);
    int pskip = ar_bit(a, 128) ? ar_num(a, 8) : -1;

    /* what is above and left of the picture, for guessing from */
    memset(c->y - c->ys - 1, 127, (size_t)c->mw * 16 + 5);
    memset(c->u - c->cs - 1, 127, (size_t)c->mw * 8 + 1);
    memset(c->v - c->cs - 1, 127, (size_t)c->mw * 8 + 1);
    for (int y = 0; y < c->mh * 16; y++)
        c->y[y * c->ys - 1] = 129;
    for (int y = 0; y < c->mh * 8; y++)
        c->u[y * c->cs - 1] = c->v[y * c->cs - 1] = 129;

    for (int my = 0; my < c->mh; my++) {
        struct arith *t = &c->part[my & (c->parts - 1)];
        memset(c->leftmode, B_DC, 4);
        memset(c->leftnz, 0, 9);
        for (int mx = 0; mx < c->mw; mx++) {
            int seg = map ? (ar_bit(a, segp[0]) ? 2 + ar_bit(a, segp[2]) : ar_bit(a, segp[1])) : 0;
            bool skip = pskip >= 0 && ar_bit(a, pskip);
            uint8_t *um = c->upmode + 4 * mx, modes[16];
            int mode = !ar_bit(a, 145) ? M_B : ar_bit(a, 156) ? (ar_bit(a, 128) ? M_TM : M_H) : ar_bit(a, 163) ? M_V : M_DC;
            if (mode == M_B) {
                for (int i = 0; i < 16; i++) {
                    const uint8_t *p = vp8_modes[um[i & 3]][c->leftmode[i >> 2]];
                    int m = !ar_bit(a, p[0]) ? B_DC : !ar_bit(a, p[1]) ? B_TM : !ar_bit(a, p[2]) ? B_VE :
                            !ar_bit(a, p[3]) ? (!ar_bit(a, p[4]) ? B_HE : !ar_bit(a, p[5]) ? B_RD : B_VR) :
                            !ar_bit(a, p[6]) ? B_LD : !ar_bit(a, p[7]) ? B_VL : !ar_bit(a, p[8]) ? B_HD : B_HU;
                    modes[i] = um[i & 3] = c->leftmode[i >> 2] = (uint8_t)m;
                }
            } else {
                static const uint8_t as[4] = { B_DC, B_TM, B_VE, B_HE };
                memset(um, as[mode], 4);
                memset(c->leftmode, as[mode], 4);
            }
            int cmode = !ar_bit(a, 142) ? M_DC : !ar_bit(a, 114) ? M_V : ar_bit(a, 183) ? M_TM : M_H;

            /* the numbers */
            uint8_t *un = c->upnz[mx], *ln = c->leftnz;
            uint32_t some = 0;
            if (skip) {
                uint8_t u2 = un[8], l2 = ln[8];
                memset(un, 0, 9);
                memset(ln, 0, 9);
                if (mode == M_B)
                    un[8] = u2, ln[8] = l2;
            } else {
                const struct step *q = &c->q[seg];
                memset(c->c, 0, sizeof c->c);
                int type = 3, from = 0;
                if (mode != M_B) {
                    un[8] = ln[8] = read_block(t, c->prob[1], un[8] + ln[8], 0, q->y2, c->c[24]);
                    if (un[8])
                        iwht(c->c[24], c->c), some = 1u << 24;
                    type = 0, from = 1;
                }
                for (int i = 0; i < 16; i++) {
                    int16_t dc = c->c[i][0];
                    un[i & 3] = ln[i >> 2] = read_block(t, c->prob[type], un[i & 3] + ln[i >> 2], from, q->y1, c->c[i]);
                    some |= (uint32_t)(un[i & 3] || dc) << i;
                }
                for (int i = 16; i < 24; i++) {
                    int k = 4 + (i - 16) / 4 * 2, x = k + (i & 1), y = k + (i >> 1 & 1);
                    un[x] = ln[y] = read_block(t, c->prob[2], un[x] + ln[y], 0, q->uv, c->c[i]);
                    some |= (uint32_t)un[x] << i;
                }
            }

            /* the pixels */
            uint8_t *y = c->y + my * 16 * c->ys + mx * 16;
            if (mx == 0) {                      /* (the corner: as the left side, but on the first line) */
                if (my)
                    y[-1 - c->ys] = 129, c->u[my * 8 * c->cs - 1 - c->cs] = c->v[my * 8 * c->cs - 1 - c->cs] = 129;
            }
            if (mode == M_B) {
                uint8_t tr[4];
                if (!my)
                    memset(tr, 127, 4);
                else if (mx == c->mw - 1)
                    memset(tr, y[15 - c->ys], 4);
                else
                    memcpy(tr, y + 16 - c->ys, 4);
                for (int i = 0; i < 16; i++) {
                    uint8_t *p = y + (i >> 2) * 4 * c->ys + (i & 3) * 4, side[4];
                    memcpy(side, (i & 3) == 3 ? tr : p + 4 - c->ys, 4);
                    guess_small(p, c->ys, modes[i], side);
                    if (some >> i & 1)
                        idct(c->c[i], p, c->ys);
                }
            } else {
                guess_square(y, c->ys, 16, mode, mx, my);
                for (int i = 0; i < 16; i++)
                    if (some >> i & 1)
                        idct(c->c[i], y + (i >> 2) * 4 * c->ys + (i & 3) * 4, c->ys);
            }
            for (int k = 0; k < 2; k++) {
                uint8_t *p = (k ? c->v : c->u) + my * 8 * c->cs + mx * 8;
                guess_square(p, c->cs, 8, cmode, mx, my);
                for (int i = 0; i < 4; i++)
                    if (some >> (16 + 4 * k + i) & 1)
                        idct(c->c[16 + 4 * k + i], p + (i >> 1) * 4 * c->cs + (i & 1) * 4, c->cs);
            }

            int v = (segs ? segl[seg] + (whole ? 0 : level) : level) + more + (mode == M_B ? more_b : 0);
            v = !level ? 0 : v < 0 ? 0 : v > 63 ? 63 : v;
            int in = sharp > 4 ? v >> 2 : sharp ? v >> 1 : v;
            in = sharp && in > 9 - sharp ? 9 - sharp : in;
            c->edges[my * c->mw + mx] = (struct edge){ (uint8_t)v, (uint8_t)(in < 1 ? 1 : in), v >= 40 ? 2 : v >= 15 ? 1 : 0, mode == M_B || some };
        }
    }
    if (level)
        smooth_all(c, simple);
    return c;
}

/* In colour: 0xffRRGGBB. Each colour sample belongs to four pixels; those
 * between are mixed from the nearest ones, 9, 3, 3 and 1 parts. */
static void vp8_colours(const struct vp8 *c, uint32_t *px)
{
    int cw = (c->w + 1) / 2, ch = (c->h + 1) / 2;
    for (int y = 0; y < c->h; y++) {
        int near = y / 2, off = y & 1 ? near + 1 : near - 1;
        off = off < 0 ? 0 : off >= ch ? ch - 1 : off;
        const uint8_t *py = c->y + y * c->ys, *u0 = c->u + near * c->cs, *u1 = c->u + off * c->cs, *v0 = c->v + near * c->cs, *v1 = c->v + off * c->cs;
        for (int x = 0; x < c->w; x++) {
            int a = x / 2, b = x & 1 ? a + 1 : a - 1;
            b = b < 0 ? 0 : b >= cw ? cw - 1 : b;
            int u = (9 * u0[a] + 3 * u0[b] + 3 * u1[a] + u1[b] + 8) >> 4, v = (9 * v0[a] + 3 * v0[b] + 3 * v1[a] + v1[b] + 8) >> 4;
            int l = py[x] * 19077 >> 8;
            int r = (l + (v * 26149 >> 8) - 14234) >> 6, g = (l - (u * 6419 >> 8) - (v * 13320 >> 8) + 8708) >> 6, bl = (l + (u * 33050 >> 8) - 17685) >> 6;
            *px++ = 0xff000000u | (uint32_t)clip(r) << 16 | (uint32_t)clip(g) << 8 | (uint32_t)clip(bl);
        }
    }
}

/* ---- transparency beside a lossy picture ---- */
static bool alpha(const uint8_t *d, uint32_t n, uint32_t *px, int w, int h)
{
    if (n < 1)
        return false;
    int how = d[0] & 3, filter = d[0] >> 2 & 3;
    size_t all = (size_t)w * (size_t)h;
    uint32_t *green = NULL;
    if (how == 1) {
        struct bits b = { .d = d + 1, .n = n - 1 };
        green = lossless(&b, w, h);
        if (!green)
            return false;
    } else if (how || n - 1 < all) {
        return false;
    }
    for (size_t i = 0; i < all; i++) {
        int v = green ? (int)(green[i] >> 8 & 255) : d[1 + i], x = (int)(i % (size_t)w), p = 0;
#define A(k) ((int)(px[i - (size_t)(k)] >> 24))
        bool top = i < (size_t)w;
        if (filter && i)
            p = x && (filter == 1 || top) ? A(1) : !x || filter == 2 ? A(w) : clip(A(1) + A(w) - A(w + 1));
#undef A
        px[i] = (px[i] & 0xffffff) | (uint32_t)((v + p) & 255) << 24;
    }
    kfree(green);
    return true;
}

/* ---- the file ---- */
struct part { uint32_t at, n, alpha, alpha_n; uint16_t delay; int x, y, w, h; bool lossless, blend, clear; };   /* at: its picture; alpha: 0 none */
struct webp {
    const uint8_t *d;
    int w, h, n, shown;
    uint32_t *px, *out;                 /* as it is now: 0xAARRGGBB; as it is handed out */
    struct part f[];
};

bool webp_is_webp(const uint8_t *d, uint32_t len) { return len > 20 && !memcmp(d, "RIFF", 4) && !memcmp(d + 8, "WEBPVP8", 7); }

/* The picture chunks in d[p..e): of one frame. */
static bool find_picture(const uint8_t *d, uint32_t p, uint32_t e, struct part *f)
{
    f->alpha = f->at = 0;
    while (e - p >= 8 && p < e) {
        uint32_t n = le(d + p + 4, 4), at = p + 8;
        if (n > e - at)
            n = e - at;
        if (!memcmp(d + p, "ALPH", 4))
            f->alpha = at, f->alpha_n = n;
        f->lossless = d[p + 3] == 'L';
        if (!memcmp(d + p, "VP8 ", 4) || !memcmp(d + p, "VP8L", 4)) {
            f->at = at, f->n = n;
            if (f->lossless) {
                if (n < 6 || d[at] != 0x2f)
                    return false;
                uint32_t v = le(d + at + 1, 4);
                f->w = (int)(v & 0x3fff) + 1, f->h = (int)(v >> 14 & 0x3fff) + 1;
                return !(v >> 29);
            }
            if (n < 10)
                return false;
            f->w = (int)(le(d + at + 6, 2) & 0x3fff), f->h = (int)(le(d + at + 8, 2) & 0x3fff);
            return f->w && f->h;
        }
        if (n + 1 > e - at)
            break;
        p = at + n + (n & 1);
    }
    return false;
}

static int find_frames(const uint8_t *d, uint32_t len, struct part *f, int *w, int *h)
{
    struct part one = { .delay = 0 };
    if (d[15] != 'X') {
        if (!find_picture(d, 12, len, &one))
            return 0;
        *w = one.w, *h = one.h;
        if (f)
            *f = one;
        return 1;
    }
    if (len < 30)
        return 0;
    *w = (int)le(d + 24, 3) + 1, *h = (int)le(d + 27, 3) + 1;
    if (!(d[20] & 2)) {
        if (!find_picture(d, 30, len, &one) || one.w != *w || one.h != *h)
            return 0;
        if (f)
            *f = one;
        return 1;
    }
    int k = 0;
    for (uint32_t p = 30; len - p >= 8 && p < len && k < MAX_FRAMES;) {
        uint32_t n = le(d + p + 4, 4), at = p + 8;
        if (n > len - at)
            break;
        if (!memcmp(d + p, "ANMF", 4) && n > 24) {
            one.x = (int)le(d + at, 3) * 2, one.y = (int)le(d + at + 3, 3) * 2;
            uint32_t ms = le(d + at + 12, 3);
            one.delay = (uint16_t)(ms < 20 ? 100 : ms > 60000 ? 60000 : ms);
            one.blend = !(d[at + 15] & 2), one.clear = d[at + 15] & 1;
            if (find_picture(d, at + 16, at + n, &one) && one.x + one.w <= *w && one.y + one.h <= *h) {
                if (f)
                    f[k] = one;
                k++;
            }
        }
        if (n + 1 > len - at)
            break;
        p = at + n + (n & 1);
    }
    return k;
}

struct webp *webp_open(const uint8_t *d, uint32_t len)
{
    int w, h, n = webp_is_webp(d, len) ? find_frames(d, len, NULL, &w, &h) : 0;
    if (!n || (int64_t)w * h > MAX_PIXELS)
        return NULL;
    struct webp *p = kzalloc(sizeof *p + (size_t)n * sizeof p->f[0]);
    if (!p)
        return NULL;
    p->d = d, p->w = w, p->h = h, p->n = n, p->shown = -1;
    find_frames(d, len, p->f, &w, &h);
    return p;
}

void webp_close(struct webp *p)
{
    if (!p)
        return;
    kfree(p->px);
    kfree(p->out);
    kfree(p);
}

void webp_size(const struct webp *p, int *w, int *h, int *frames) { *w = p->w, *h = p->h, *frames = p->n; }
int webp_delay(const struct webp *p, int frame) { return frame >= 0 && frame < p->n ? p->f[frame].delay : 0; }

static uint32_t *one_frame(const struct webp *p, const struct part *f)
{
    if (f->lossless) {
        struct bits b = { .d = p->d + f->at + 5, .n = f->n - 5 };
        uint32_t *px = lossless(&b, f->w, f->h);
        if (px && !(p->d[f->at + 4] >> 4 & 1))  /* it says it has nothing clear */
            for (size_t i = 0; i < (size_t)f->w * (size_t)f->h; i++)
                px[i] |= 0xff000000u;
        return px;
    }
    struct vp8 *c = vp8_read(p->d + f->at, f->n);
    uint32_t *px = c ? kmalloc((size_t)c->w * (size_t)c->h * 4) : NULL;
    if (px) {
        vp8_colours(c, px);
        if (f->alpha && !alpha(p->d + f->alpha, f->alpha_n, px, c->w, c->h))
            for (size_t i = 0; i < (size_t)c->w * (size_t)c->h; i++)
                px[i] |= 0xff000000u;
    }
    vp8_free(c);
    return px;
}

static uint32_t over(uint32_t s, uint32_t d)    /* neither has the other's colour in it */
{
    uint32_t a = s >> 24, b = d >> 24, out = 0;
    if (a == 255 || !b)
        return s;
    if (!a)
        return d;
    uint32_t left = b * (255 - a) / 255, sum = a + left;
    for (int k = 0; k < 24; k += 8)
        out |= ((s >> k & 255) * a + (d >> k & 255) * left + sum / 2) / sum << k;
    return sum << 24 | out;
}

const uint32_t *webp_frame(struct webp *p, int frame)
{
    size_t all = (size_t)p->w * (size_t)p->h;
    frame = frame < 0 ? 0 : frame >= p->n ? p->n - 1 : frame;
    if (p->out && p->shown == frame)
        return p->out;
    if (!p->px)
        p->px = kzalloc(all * 4), p->shown = -1;
    if (!p->out)
        p->out = kmalloc(all * 4);
    if (!p->px || !p->out)
        return NULL;
    if (frame < p->shown) {
        memset(p->px, 0, all * 4);
        p->shown = -1;
    }
    while (p->shown < frame) {
        const struct part *was = p->shown >= 0 ? &p->f[p->shown] : NULL, *f = &p->f[++p->shown];
        for (int y = 0; was && was->clear && y < was->h; y++)
            memset(p->px + (size_t)(was->y + y) * (size_t)p->w + was->x, 0, (size_t)was->w * 4);
        uint32_t *px = one_frame(p, f);
        if (!px && p->n == 1) {
            p->shown = -1;
            return NULL;
        }
        for (int y = 0; px && y < f->h; y++) {
            uint32_t *to = p->px + (size_t)(f->y + y) * (size_t)p->w + f->x;
            const uint32_t *s = px + (size_t)y * (size_t)f->w;
            for (int x = 0; x < f->w; x++)
                to[x] = f->blend ? over(s[x], to[x]) : s[x];
        }
        kfree(px);
    }
    for (size_t i = 0; i < all; i++) {
        uint32_t c = p->px[i], a = c >> 24, out = 0;
        if (a == 255) {
            p->out[i] = c & 0xffffff;
            continue;
        }
        for (int k = 0; k < 24; k += 8)
            out |= (((c >> k & 255) * a + 255 * (255 - a) + 127) / 255) << k;
        p->out[i] = (255 - a) << 24 | out;
    }
    return p->out;
}
