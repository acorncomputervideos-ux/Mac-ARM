/* Picture files by their contents: JPEG, PNG, GIF or BMP (original code). */
#include "gfx/image.h"
#include "gfx/bmp.h"
#include "gfx/gif.h"
#include "gfx/jpeg.h"
#include "gfx/png.h"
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
    return bmp_decode(data, len, px, w, h);
}
