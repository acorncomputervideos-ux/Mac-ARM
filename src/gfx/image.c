/* Picture files by their contents: JPEG or BMP (original code). */
#include "gfx/image.h"
#include "gfx/bmp.h"
#include "gfx/jpeg.h"

int image_decode(const uint8_t *data, uint32_t len, uint32_t **px, int *w, int *h)
{
    if (jpeg_is_jpeg(data, len))
        return jpeg_decode(data, len, px, w, h);
    return bmp_decode(data, len, px, w, h);
}
