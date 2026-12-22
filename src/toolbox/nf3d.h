#pragma once
/*
 * Triangles drawn by the Pi's 3D chip (0.93; docs/3D.md). Ninefold's own
 * calls. A program must be able to draw without them: NF3DAvailable is
 * false on a machine without the chip's driver, and may become false.
 */
#include "toolbox/mactypes.h"

typedef struct NF3DVertex {
    int32_t x, y, z;                    /* seen from the eye: right, up, ahead, in any unit */
    uint8_t red, green, blue, alpha;    /* red, green and blue already multiplied by alpha / 255 */
} NF3DVertex;
typedef struct NF3DBatch {
    uint32_t first, count;              /* vertices, three to a triangle */
    uint32_t solid;                     /* 1: hides what is behind it; 0: is hidden, but does not hide */
} NF3DBatch;
enum { kNF3DMaxVertices = 120000, kNF3DMaxBatches = 256, kNF3DMaxWidth = 1920, kNF3DMaxHeight = 1088 };
typedef struct NF3DScene {
    int16_t width, height;              /* pixels */
    int32_t focal;                      /* how many pixels wide 1 is, seen from 1 away */
    int32_t near, far;                  /* what is nearer or farther than these is cut off */
    const NF3DVertex *vertices;
    const NF3DBatch *batches;           /* drawn in this order */
    int32_t vertexCount, batchCount;
} NF3DScene;

bool NF3DAvailable(void);
const char *NF3DStatus(void);           /* "by the 3D chip", or why not */
/* Draws the scene over nothing and lays it on pixels (32 bits, bytes 0 R G B,
 * rowPixels from one row to the next), so what is there already is the
 * background. false: nothing was changed; draw it yourself. */
bool NF3DDraw(const NF3DScene *scene, uint32_t *pixels, int32_t rowPixels);
