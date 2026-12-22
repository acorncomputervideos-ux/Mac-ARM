#pragma once
#include "types.h"

/*
 * Control lists for the VideoCore VI 3D core, V3D 4.2, of the Pi 4 and
 * Pi 400 (original; docs/3D.md). Plain C without hardware, so that
 * tests/host/test_v3d.c can read back what is written.
 *
 * One kind of picture: flat-coloured triangles in perspective, with a
 * depth buffer, four samples a pixel, over a clear background.
 */
struct v3d_vertex {                     /* 16 bytes, as the chip fetches them */
    int32_t x, y, z;                    /* seen from the eye: right, up, ahead */
    uint8_t r, g, b, a;                 /* already multiplied by a */
};
struct v3d_batch {
    uint32_t first, count;              /* vertices, three to a triangle */
    uint32_t solid;                     /* 1: hides what is behind it; 0: seen through */
};
struct v3d_scene {
    uint32_t w, h;                      /* pixels */
    uint32_t focal;                     /* how many pixels wide one unit is, one unit away */
    uint32_t near, far;                 /* z outside these is cut off */
    const struct v3d_batch *batches;
    uint32_t nbatches;
};

enum { V3D_MAXW = 1920, V3D_MAXH = 1088, V3D_MAX_BATCHES = 256, V3D_MAX_VERTICES = 120000 };

/* Where things are in the driver's block of memory. */
enum {
    V3D_CODE    = 0x0,                  /* shaders and constants */
    V3D_LISTS   = 0x1000,
    V3D_LISTS_END = 0x8000,
    V3D_STATE   = 0x8000,               /* the binner's: 256 bytes a tile */
    V3D_TILES   = V3D_STATE + 0x80000,  /* the tiles' own lists: what the binner writes */
    V3D_TILES_SIZE = 0xb0000,
    V3D_MORE    = V3D_TILES + V3D_TILES_SIZE,       /* and more, if it asks */
    V3D_MORE_SIZE = 0x100000,
    V3D_VERTS   = V3D_MORE + V3D_MORE_SIZE,
    V3D_PIXELS  = V3D_VERTS + 0x1d8000, /* the picture: bytes R G B A, rows from the top */
    V3D_BLOCK   = V3D_PIXELS + V3D_MAXW * V3D_MAXH * 4
};

struct v3d_job {                        /* addresses as the chip sees them */
    uint32_t bin, bin_end, render, render_end;
    uint32_t tiles, tiles_size, state;
};

uint32_t v3d_stride(uint32_t w);        /* bytes from one row to the next */
void v3d_put_code(uint8_t *mem);        /* once */
/* The lists for a scene whose vertices are at V3D_VERTS. mem is where the
 * processor sees the block, gpu where the chip does. */
bool v3d_put_lists(uint8_t *mem, uint32_t gpu, const struct v3d_scene *s, struct v3d_job *job);

uint32_t v3d_float(int64_t num, int64_t den);           /* the bits of num / den in single precision */
