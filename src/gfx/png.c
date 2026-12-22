/* PNG pictures: see png.h. Reads are bounded; damaged files are refused. */
#include "gfx/png.h"
#include "errors.h"
#include "heap.h"
#include "kprintf.h"
#include "media/inflate.h"

#define MAX_DIM 8192
#define MAX_PIXELS (40u * 1024 * 1024)

static const uint8_t sig[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n' };
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static void wbe32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }

bool png_is_png(const uint8_t *d, uint32_t len) { return len >= 8 && !memcmp(d, sig, 8); }

static int paeth(int a, int b, int c)
{
    int p = a + b - c, pa = ABS(p - a), pb = ABS(p - b), pc = ABS(p - c);
    return pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
}

static uint32_t over_white(uint32_t r, uint32_t g, uint32_t b, uint32_t a)
{
    uint32_t clear = 255 - a;
    if (a != 255) {
        r = (r * a + 255 * (255 - a) + 127) / 255;
        g = (g * a + 255 * (255 - a) + 127) / 255;
        b = (b * a + 255 * (255 - a) + 127) / 255;
    }
    return clear << 24 | r << 16 | g << 8 | b;
}

struct png {
    int w, h, depth, type, chan;
    uint32_t pal[256];                          /* 0xAARRGGBB */
    bool key;                                   /* one colour is clear */
    int kr, kg, kb;
};

static int sample(const uint8_t *row, int i, int depth)     /* the i-th sample, as it is stored */
{
    if (depth == 8)
        return row[i];
    if (depth == 16)
        return row[i * 2] << 8 | row[i * 2 + 1];
    int per = 8 / depth;
    return row[i / per] >> (8 - depth - (i % per) * depth) & ((1 << depth) - 1);
}

static uint32_t pixel(const struct png *p, const uint8_t *row, int x)
{
    int i = x * p->chan, s = sample(row, i, p->depth);
    if (p->type == 3)
        return over_white(p->pal[s] >> 16 & 255, p->pal[s] >> 8 & 255, p->pal[s] & 255, p->pal[s] >> 24);
    int max = (1 << p->depth) - 1;
    if (p->type == 0 || p->type == 4) {
        uint32_t v = p->depth == 16 ? (uint32_t)s >> 8 : (uint32_t)(s * 255 / max);
        uint32_t a = p->type == 4 ? (uint32_t)(p->depth == 16 ? row[i * 2 + 2] : row[i + 1])
                                  : p->key && s == p->kr ? 0 : 255;
        return over_white(v, v, v, a);
    }
    int g = sample(row, i + 1, p->depth), b = sample(row, i + 2, p->depth);
    uint32_t a = p->type == 6 ? (uint32_t)sample(row, i + 3, p->depth)
                              : p->key && s == p->kr && g == p->kg && b == p->kb ? 0 : (uint32_t)max;
    int sh = p->depth == 16 ? 8 : 0;
    return over_white((uint32_t)s >> sh, (uint32_t)g >> sh, (uint32_t)b >> sh, a >> sh);
}

/* One pass (the whole picture, or one of the seven of an interlaced one). */
static uint8_t *pass(const struct png *p, uint8_t *d, uint8_t *end, uint32_t *px, int x0, int y0, int dx, int dy)
{
    int w = (p->w - x0 + dx - 1) / dx, h = (p->h - y0 + dy - 1) / dy;
    if (w <= 0 || h <= 0)
        return d;
    size_t row = ((size_t)w * (size_t)(p->chan * p->depth) + 7) / 8;
    int bpp = MAX(1, p->chan * p->depth / 8);
    if ((size_t)(end - d) / (row + 1) < (size_t)h)
        return NULL;
    uint8_t *up = NULL;
    for (int y = 0; y < h; y++) {
        int f = *d++;
        for (size_t i = 0; i < row; i++) {
            int a = i >= (size_t)bpp ? d[i - (size_t)bpp] : 0, b = up ? up[i] : 0;
            int c = up && i >= (size_t)bpp ? up[i - (size_t)bpp] : 0;
            int v = f == 0 ? 0 : f == 1 ? a : f == 2 ? b : f == 3 ? (a + b) / 2 : f == 4 ? paeth(a, b, c) : -1;
            if (v < 0)
                return NULL;
            d[i] = (uint8_t)(d[i] + v);
        }
        for (int x = 0; x < w; x++)
            px[(size_t)(y0 + y * dy) * (size_t)p->w + (size_t)(x0 + x * dx)] = pixel(p, d, x);
        up = d;
        d += row;
    }
    return d;
}

int png_decode_clear(const uint8_t *d, uint32_t len, uint32_t **out, int *ow, int *oh)
{
    if (!png_is_png(d, len) || len < 33 || be32(d + 8) != 13 || memcmp(d + 12, "IHDR", 4))
        return E_INVAL;
    struct png *p = kzalloc(sizeof *p);
    if (!p)
        return E_NOMEM;
    int r = E_INVAL;
    uint8_t *idat = NULL, *raw = NULL;
    uint32_t *px = NULL;
    uint32_t w = be32(d + 16), h = be32(d + 20);
    int inter = d[28];
    p->depth = d[24];
    p->type = d[25];
    p->chan = p->type == 2 ? 3 : p->type == 4 ? 2 : p->type == 6 ? 4 : 1;
    int dep = p->depth;
    bool ok = p->type == 0 ? dep == 1 || dep == 2 || dep == 4 || dep == 8 || dep == 16
            : p->type == 3 ? dep == 1 || dep == 2 || dep == 4 || dep == 8
            : p->type == 2 || p->type == 4 || p->type == 6 ? dep == 8 || dep == 16 : false;
    if (!ok || !w || !h || w > MAX_DIM || h > MAX_DIM || w * h > MAX_PIXELS || d[26] || d[27] || inter > 1)
        goto out;
    p->w = (int)w;
    p->h = (int)h;
    for (int i = 0; i < 256; i++)
        p->pal[i] = 0xff000000u;
    r = E_NOMEM;
    if (!(idat = kmalloc(len)))
        goto out;
    r = E_INVAL;
    size_t n = 0;
    bool pal = false;
    for (uint32_t at = 33; len - at >= 12;) {
        uint32_t cl = be32(d + at);
        const uint8_t *c = d + at + 8;
        if (cl > len - at - 12)
            break;                              /* cut short: what there is may still do */
        if (!memcmp(d + at + 4, "IDAT", 4)) {
            memcpy(idat + n, c, cl);
            n += cl;
        } else if (!memcmp(d + at + 4, "PLTE", 4)) {
            for (uint32_t i = 0; i < cl / 3 && i < 256; i++)
                p->pal[i] = 0xff000000u | (uint32_t)c[i * 3] << 16 | (uint32_t)c[i * 3 + 1] << 8 | c[i * 3 + 2];
            pal = true;
        } else if (!memcmp(d + at + 4, "tRNS", 4)) {
            if (p->type == 3)
                for (uint32_t i = 0; i < cl && i < 256; i++)
                    p->pal[i] = (p->pal[i] & 0xffffff) | (uint32_t)c[i] << 24;
            else if ((p->type == 0 && cl >= 2) || (p->type == 2 && cl >= 6)) {
                p->key = true;
                p->kr = c[0] << 8 | c[1];
                if (p->type == 2) {
                    p->kg = c[2] << 8 | c[3];
                    p->kb = c[4] << 8 | c[5];
                }
            }
        } else if (!memcmp(d + at + 4, "IEND", 4)) {
            break;
        }
        at += cl + 12;
    }
    if (!n || (p->type == 3 && !pal))
        goto out;
    /* an interlaced picture's rows: at most one more byte or two for each */
    size_t cap = (((size_t)w * (size_t)(p->chan * p->depth) + 7) / 8 + 1) * h;
    if (inter)
        cap += (size_t)h * 8 + 64;
    r = E_NOMEM;
    raw = kmalloc(cap);
    px = kmalloc((size_t)w * h * 4);
    if (!raw || !px)
        goto out;
    r = E_INVAL;
    int64_t got = inflate_zlib(idat, n, raw, cap);
    if (got < 0)
        goto out;
    uint8_t *q = raw, *end = raw + got;
    if (!inter) {
        q = pass(p, q, end, px, 0, 0, 1, 1);
    } else {
        static const uint8_t a[7][4] = { { 0, 0, 8, 8 }, { 4, 0, 8, 8 }, { 0, 4, 4, 8 }, { 2, 0, 4, 4 },
                                         { 0, 2, 2, 4 }, { 1, 0, 2, 2 }, { 0, 1, 1, 2 } };
        for (int i = 0; i < 7 && q; i++)
            q = pass(p, q, end, px, a[i][0], a[i][1], a[i][2], a[i][3]);
    }
    if (!q)
        goto out;
    *out = px;
    *ow = p->w;
    *oh = p->h;
    px = NULL;
    r = 0;
out:
    kfree(px);
    kfree(raw);
    kfree(idat);
    kfree(p);
    return r;
}

int png_decode(const uint8_t *d, uint32_t len, uint32_t **out, int *ow, int *oh)
{
    int r = png_decode_clear(d, len, out, ow, oh);
    for (size_t i = 0, n = r ? 0 : (size_t)*ow * (size_t)*oh; i < n; i++)
        (*out)[i] &= 0xffffff;
    return r;
}

static uint8_t *chunk(uint8_t *o, const char *type, const void *data, uint32_t n)
{
    wbe32(o, n);
    memcpy(o + 4, type, 4);
    if (data)
        memcpy(o + 8, data, n);
    wbe32(o + 8 + n, crc32_of(0, o + 4, n + 4));
    return o + 12 + n;
}

int png_encode(const uint32_t *px, int w, int h, int stride, uint8_t **out, uint32_t *len)
{
    if (w <= 0 || h <= 0 || w > MAX_DIM || h > MAX_DIM)
        return E_INVAL;
    size_t row = (size_t)w * 3, raw_n = (row + 1) * (size_t)h, cap = DEFLATE_BOUND(raw_n);
    uint8_t *raw = kmalloc(raw_n), *o = kmalloc(cap + 128);
    void *work = kmalloc(DEFLATE_WORK);
    int r = E_NOMEM;
    if (!raw || !o || !work)
        goto out;
    /* Rows as differences from the row above ("Up"): screens are full of
     * straight edges and flat areas, which become runs of zeros. */
    for (int y = 0; y < h; y++) {
        uint8_t *t = raw + (row + 1) * (size_t)y;
        const uint32_t *s = px + (size_t)y * (size_t)stride, *u = y ? s - stride : NULL;
        *t++ = u ? 2 : 0;
        for (int x = 0; x < w; x++, t += 3) {
            uint32_t c = s[x], v = u ? u[x] : 0;
            t[0] = (uint8_t)((c >> 16) - (v >> 16));
            t[1] = (uint8_t)((c >> 8) - (v >> 8));
            t[2] = (uint8_t)(c - v);
        }
    }
    memcpy(o, sig, 8);
    uint8_t head[13] = { 0 };
    wbe32(head, (uint32_t)w);
    wbe32(head + 4, (uint32_t)h);
    head[8] = 8;
    head[9] = 2;
    uint8_t *q = chunk(o + 8, "IHDR", head, 13);
    size_t n = deflate_zlib(raw, raw_n, q + 8, cap, work);
    r = E_INVAL;
    if (!n)
        goto out;
    q = chunk(q, "IDAT", NULL, (uint32_t)n);
    q = chunk(q, "IEND", NULL, 0);
    *len = (uint32_t)(q - o);
    *out = o;
    o = NULL;
    r = 0;
out:
    kfree(raw);
    kfree(o);
    kfree(work);
    return r;
}
