/* Frosted glass: see glass.h. The picture is made small (the mean of each
 * step x step), smoothed there, and read back between its dots. Original code. */
#include "ui/glass.h"
#include "heap.h"
#include "kprintf.h"

static uint32_t at(const uint16_t *s, int sw, int sh, int x, int y, int c)
{
    return s[(MIN(MAX(y, 0), sh - 1) * sw + MIN(MAX(x, 0), sw - 1)) * 3 + c];
}

bool glass_make(uint32_t *out, const uint32_t *src, int stride, int w, int h, int step, uint32_t tint, int k)
{
    int sw = (w + step - 1) / step, sh = (h + step - 1) / step;
    size_t n = (size_t)sw * (size_t)sh * 3 * sizeof(uint16_t);
    uint16_t *a = kmalloc(n), *b = kmalloc(n);
    if (!a || !b) {
        kfree(a), kfree(b);
        return false;
    }
    for (int y = 0; y < sh; y++)
        for (int x = 0; x < sw; x++) {
            uint32_t v[3] = { 0, 0, 0 }, m = 0;
            for (int j = y * step; j < MIN((y + 1) * step, h); j += 2)
                for (int i = x * step; i < MIN((x + 1) * step, w); i += 2) {
                    uint32_t p = src[j * stride + i];
                    v[0] += p >> 16 & 255, v[1] += p >> 8 & 255, v[2] += p & 255, m++;
                }
            for (int c = 0; c < 3; c++)
                a[(y * sw + x) * 3 + c] = (uint16_t)(v[c] * 16 / m);
        }
    for (int pass = 0; pass < 6; pass++) {              /* across and down, three times */
        for (int y = 0; y < sh; y++)
            for (int x = 0; x < sw; x++)
                for (int c = 0; c < 3; c++) {
                    uint32_t v = 0;
                    for (int d = -2; d <= 2; d++)
                        v += pass & 1 ? at(a, sw, sh, x, y + d, c) : at(a, sw, sh, x + d, y, c);
                    b[(y * sw + x) * 3 + c] = (uint16_t)(v / 5);
                }
        uint16_t *t = a;
        a = b, b = t;
    }
    uint32_t own[3] = { (tint >> 16 & 255) * (uint32_t)k, (tint >> 8 & 255) * (uint32_t)k, (tint & 255) * (uint32_t)k };
    for (int y = 0; y < h; y++) {
        int v = y * 2 + 1 - step, y0 = v < 0 ? 0 : v / (2 * step), y1 = MIN(y0 + 1, sh - 1), fy = v < 0 ? 0 : v % (2 * step);
        for (int x = 0; x < w; x++) {
            int u = x * 2 + 1 - step, x0 = u < 0 ? 0 : u / (2 * step), x1 = MIN(x0 + 1, sw - 1), fx = u < 0 ? 0 : u % (2 * step);
            uint32_t p = 0;
            /* a little uneven from dot to dot, so that no steps show in it */
            uint32_t grain = (uint32_t)((x * 5 + y * 3) & 7) * 8192;
            for (int c = 0; c < 3; c++) {
                int top = a[(y0 * sw + x0) * 3 + c] * (2 * step - fx) + a[(y0 * sw + x1) * 3 + c] * fx;
                int foot = a[(y1 * sw + x0) * 3 + c] * (2 * step - fx) + a[(y1 * sw + x1) * 3 + c] * fx;
                uint32_t m = (uint32_t)((int64_t)(top * (int64_t)(2 * step - fy) + foot * (int64_t)fy) * 16 / (4 * step * step));   /* times 256 */
                p = p << 8 | MIN((m * (uint32_t)(256 - k) + own[c] * 256 + grain) >> 16, 255u);
            }
            out[y * w + x] = p;
        }
    }
    kfree(a), kfree(b);
    return true;
}
