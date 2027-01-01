/* Picture files by their contents: JPEG, PNG, GIF, WebP, SVG or BMP (original code). */
#include "gfx/image.h"
#include "gfx/bmp.h"
#include "gfx/gif.h"
#include "gfx/jpeg.h"
#include "gfx/png.h"
#include "gfx/svg.h"
#include "gfx/webp.h"
#include "errors.h"
#include "heap.h"
#include "kprintf.h"

int image_decode(const uint8_t *data, uint32_t len, uint32_t **px, int *w, int *h)
{
    if (jpeg_is_jpeg(data, len))
        return jpeg_decode(data, len, px, w, h);
    if (png_is_png(data, len))
        return png_decode(data, len, px, w, h);
    if (gif_is_gif(data, len)) {                /* the first frame */
        struct gif *g = gif_open(data, len);
        int n;
        if (!g)
            return E_INVAL;
        gif_size(g, w, h, &n);
        size_t size = (size_t)*w * (size_t)*h * 4;
        *px = kmalloc(size);
        if (*px) {
            const uint32_t *f = gif_frame(g, 0);
            for (size_t i = 0; i < size / 4; i++)
                (*px)[i] = f[i] & 0xffffff;
        }
        gif_close(g);
        return *px ? 0 : E_NOMEM;
    }
    if (webp_is_webp(data, len)) {
        struct webp *p = webp_open(data, len);
        const uint32_t *f = p ? webp_frame(p, 0) : NULL;
        int n;
        *px = NULL;
        if (f) {
            webp_size(p, w, h, &n);
            size_t all = (size_t)*w * (size_t)*h;
            *px = kmalloc(all * 4);
            for (size_t i = 0; *px && i < all; i++)
                (*px)[i] = f[i] & 0xffffff;
        }
        webp_close(p);
        return *px ? 0 : f ? E_NOMEM : E_INVAL;
    }
    if (svg_is_svg(data, len)) {
        svg_size(data, len, w, h);
        size_t all = (size_t)*w * (size_t)*h;
        *px = kmalloc(all * 4);
        if (!*px || !svg_draw(data, len, *w, *h, *px)) {
            kfree(*px);
            return E_NOMEM;
        }
        for (size_t i = 0; i < all; i++)
            (*px)[i] &= 0xffffff;
        return 0;
    }
    return bmp_decode(data, len, px, w, h);
}
