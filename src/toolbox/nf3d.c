/* The calls for 3D (original; docs/3D.md): a program's scene to the chip,
 * and the chip's picture over the program's. */
#include "toolbox/nf3d.h"
#include "drivers/v3d.h"

_Static_assert(sizeof(NF3DVertex) == sizeof(struct v3d_vertex) && sizeof(NF3DBatch) == sizeof(struct v3d_batch), "the driver reads them as they are");
_Static_assert((int)kNF3DMaxVertices == V3D_MAX_VERTICES && (int)kNF3DMaxBatches == V3D_MAX_BATCHES && (int)kNF3DMaxWidth == V3D_MAXW && (int)kNF3DMaxHeight == V3D_MAXH, "limits");

bool NF3DAvailable(void) { return v3d_ready(); }
const char *NF3DStatus(void) { return v3d_status; }

bool NF3DDraw(const NF3DScene *s, uint32_t *pixels, int32_t row)
{
    if (!v3d_ready() || !s || !pixels || s->width <= 0 || s->height <= 0 || row < s->width || s->focal <= 0 || s->near <= 0 || s->far <= s->near ||
        s->vertexCount < 0 || s->batchCount < 0)
        return false;
    struct v3d_scene v = { (uint32_t)s->width, (uint32_t)s->height, (uint32_t)s->focal, (uint32_t)s->near, (uint32_t)s->far,
                           (const struct v3d_batch *)(const void *)s->batches, (uint32_t)s->batchCount };
    const uint32_t *px = v3d_draw(&v, (const struct v3d_vertex *)(const void *)s->vertices, (uint32_t)s->vertexCount);
    if (!px)
        return false;
    uint32_t stride = v3d_stride(v.w) / 4;
    for (int y = 0; y < s->height; y++, px += stride, pixels += row)
        for (int x = 0; x < s->width; x++) {
            uint32_t c = px[x], a = c >> 24;            /* A B G R, seen as one number */
            if (a == 255)
                pixels[x] = c << 8;                     /* B G R 0: bytes 0 R G B */
            else if (a) {                               /* an edge, or something seen through */
                uint32_t b = pixels[x] >> 8, k = 256 - a - (a >> 7);
                uint32_t rb = ((b & 0xff00ff) * k >> 8 & 0xff00ff) + (c & 0xff00ff), g = ((b & 0xff00) * k >> 8 & 0xff00) + (c & 0xff00);
                rb |= (rb >> 8 & 0x10001) * 255, g |= (g >> 8 & 0x100) * 255;           /* no more than full */
                pixels[x] = ((rb & 0xff00ff) | (g & 0xff00)) << 8;
            }
        }
    return true;
}
