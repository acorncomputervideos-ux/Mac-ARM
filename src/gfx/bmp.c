/* BMP decoder for desktop pictures (format per the published
 * BITMAPINFOHEADER layout). Compressed (RLE/JPEG/PNG) BMPs are refused. */
#include "gfx/bmp.h"
#include "fat.h"
#include "heap.h"

#define MAX_DIM 4096
#ifndef MAX_PIXELS
#define MAX_PIXELS (16u << 20)
#endif

static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }

int bmp_decode(const uint8_t *d, uint32_t len, uint32_t **out, int *ow, int *oh)
{
    if (len < 54 || d[0] != 'B' || d[1] != 'M')
        return E_INVAL;
    uint32_t off = le32(d + 10), hsz = le32(d + 14);
    if (hsz < 40)
        return E_INVAL;                  /* OS/2 1.x headers not supported */
    int32_t w = (int32_t)le32(d + 18), h = (int32_t)le32(d + 22);
    uint16_t bpp = le16(d + 28);
    uint32_t comp = le32(d + 30), ncol = le32(d + 46);
    bool topdown = h < 0;
    if (topdown)
        h = -h;
    if (w <= 0 || h <= 0 || w > MAX_DIM || h > MAX_DIM)
        return E_INVAL;
    if ((uint64_t)(uint32_t)w * (uint32_t)h > MAX_PIXELS)
        return E_INVAL;
    if (!(comp == 0 || (comp == 3 && bpp == 32)))
        return E_INVAL;                  /* BI_RGB, or BI_BITFIELDS 32-bit */
    if (bpp != 1 && bpp != 4 && bpp != 8 && bpp != 24 && bpp != 32)
        return E_INVAL;
    uint32_t stride = ((uint32_t)w * bpp + 31) / 32 * 4;
    if (off > len || (uint64_t)stride * (uint32_t)h > len - off)
        return E_INVAL;

    uint32_t pal[256] = { 0 };
    if (bpp <= 8) {
        if (!ncol || ncol > (1u << bpp))
            ncol = 1u << bpp;
        const uint8_t *p = d + 14 + hsz;
        if (p + ncol * 4 > d + len)
            return E_INVAL;
        for (uint32_t i = 0; i < ncol; i++)
            pal[i] = (uint32_t)p[i * 4 + 2] << 16 | p[i * 4 + 1] << 8 | p[i * 4];
    }
    /* BI_BITFIELDS: masks follow the 40-byte header; accept the usual
     * 8-bit-per-channel layouts by computing shifts. */
    int rs = 16, gs = 8, bs = 0;
    if (comp == 3) {
        uint32_t m[3] = { le32(d + 54), le32(d + 58), le32(d + 62) };
        int *sh[3] = { &rs, &gs, &bs };
        for (int k = 0; k < 3; k++) {
            if (!m[k])
                return E_INVAL;
            int s = 0;
            while (!(m[k] >> s & 1))
                s++;
            *sh[k] = s;
        }
    }

    uint32_t *px = kmalloc((size_t)w * (size_t)h * 4);
    if (!px)
        return E_NOMEM;
    for (int y = 0; y < h; y++) {
        const uint8_t *row = d + off + (uint64_t)stride * (uint32_t)(topdown ? y : h - 1 - y);
        uint32_t *o = px + (size_t)y * (size_t)w;
        for (int x = 0; x < w; x++) {
            switch (bpp) {
            case 1:  o[x] = pal[row[x >> 3] >> (7 - (x & 7)) & 1]; break;
            case 4:  o[x] = pal[row[x >> 1] >> ((x & 1) ? 0 : 4) & 15]; break;
            case 8:  o[x] = pal[row[x]]; break;
            case 24: o[x] = (uint32_t)row[x * 3 + 2] << 16 | row[x * 3 + 1] << 8 | row[x * 3]; break;
            case 32: {
                uint32_t v = le32(row + x * 4);
                o[x] = (v >> rs & 0xff) << 16 | (v >> gs & 0xff) << 8 | (v >> bs & 0xff);
                break;
            }
            }
        }
    }
    *out = px;
    *ow = w;
    *oh = h;
    return 0;
}
