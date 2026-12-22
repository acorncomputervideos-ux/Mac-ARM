/* Control lists for the V3D 4.2 core (original; docs/3D.md). The meaning of
 * the packets, and the order they must come in, are known from the open
 * Mesa driver's packet description (MIT licence); no code is taken from it.
 *
 * The chip works in two passes. The bin pass runs a small "coordinate"
 * shader on each corner and notes which 32 x 32 tiles every triangle
 * touches. The render pass then draws tile by tile in its own fast memory
 * (colour and depth, four samples a pixel) and stores the averaged pixels. */
#include "v3dlist.h"
#include "kprintf.h"

/* ---- shaders ----
 * Machine words for the chip's processors (QPUs), compiled from the two
 * small GLSL programs in tools/v3d/capture.c by Mesa's compiler (that file
 * says how to make them again). */
static const uint64_t frag_code[] = {   /* colour in, colour out */
    0x3d103186bb800000, 0x3d107186bb800000, 0x3d1090c6bbf40000, 0x3d30d106bbf40000, 0x3c201146bbf40000,
    0x3c001186bbf40000, 0x3c2031873583e0c4, 0x3c0031873583e146, 0x3c003186bb800000,
};
static const uint64_t vert_code[] = {   /* perspective, and the colour passed on */
    0x3c403186bb800000, 0x3c402183bc805000, 0x3c402184bc805000, 0x3c402185bc805000, 0x3d907180fc8060c0, 0x3d90a186bc801000,
    0x3d90e187bc802000, 0x3d912188bc803000, 0x3d82e189bc804000, 0x5583200afce0614b, 0x3d837181fc806100, 0x5583a040f8e7218c,
    0x5583e090baa2e280, 0x54402040f8e731cf, 0x54003006bbf8028d, 0x54002100f8e74210, 0x5400308305eb0390, 0x54403040f6ac2000,
    0x54003102f6c44400, 0x3c003183f5838000, 0x3c402180f8835240, 0x3d907180f583a000, 0x3c4031820582c000, 0x3c002180f8819000,
    0x3c402180f8805000, 0x3c402180f8815000, 0x3c002180f8835400, 0x3c003186bb816000, 0x3c203186bb800000, 0x3c003186bb800000,
    0x3c003186bb800000,
};
static const uint64_t coord_code[] = {  /* the same for binning: where, without the colour */
    0x3c403186bb800000, 0x3d812183bc805000, 0x3d902185bc806100, 0x3d90a186bc800000, 0x3d913181fc8060c0, 0x55903043fc846140,
    0x55822007fc0c6180, 0x558260c0f8f8d1c8, 0x5591204aba46e1c0, 0x54402080f8806100, 0x5400310305e7324a, 0x54402000f8c9d280,
    0x3c003181f6804000, 0x3c402180f88351c0, 0x3c003183f5839000, 0x3c003182f6800000, 0x3c402180f881d000, 0x3c003184f583a000,
    0x3c002180f8825000, 0x3c003186bb816000, 0x3c203186bb800000, 0x3c003186bb800000, 0x3c003186bb800000,
};
enum { FRAG = V3D_CODE + 0x000, VERT = V3D_CODE + 0x100, COORD = V3D_CODE + 0x300, DEFAULTS = V3D_CODE + 0x500 };   /* room after each: the chip reads ahead */

void v3d_put_code(uint8_t *mem)
{
    memset(mem + V3D_CODE, 0, 0x1000);
    memcpy(mem + FRAG, frag_code, sizeof frag_code);
    memcpy(mem + VERT, vert_code, sizeof vert_code);
    memcpy(mem + COORD, coord_code, sizeof coord_code);
    for (int i = 0; i < 16; i++)        /* what a vertex lacks: 0, 0, 0, 1 */
        ((uint32_t *)(void *)(mem + DEFAULTS))[i * 4 + 3] = 0x3f800000;
}

/* ---- numbers ---- */
uint32_t v3d_float(int64_t num, int64_t den)
{
    uint32_t sign = 0;
    if (num < 0)
        num = -num, sign ^= 1u << 31;
    if (den < 0)
        den = -den, sign ^= 1u << 31;
    if (!num || !den)
        return sign;
    uint64_t n = (uint64_t)num, d = (uint64_t)den;
    int e = 0;
    while (n >> 62) n >>= 1, e++;
    while (!(n >> 61)) n <<= 1, e--;                    /* n / d has 25 bits or more ... */
    while (d >> 36) d >>= 1, e--;
    uint64_t q = n / d;
    bool rest = n % d != 0;
    while (q >> 25) rest |= q & 1, q >>= 1, e++;        /* ... and now exactly 25, the last to round by */
    if ((q & 1) && (rest || (q & 2)))
        q += 2;
    q >>= 1, e++;
    if (q >> 24)
        q >>= 1, e++;
    return sign | (uint32_t)(e + 23 + 127) << 23 | ((uint32_t)q & 0x7fffff);
}

/* ---- packets: a code, then fields from the lowest bit up ---- */
struct out { uint8_t *p, *end; bool full; };
static void pk(struct out *o, unsigned code, int bytes, uint64_t lo, uint32_t hi)
{
    if (o->end - o->p < bytes + 1) {
        o->full = true;
        return;
    }
    *o->p++ = (uint8_t)code;
    for (int i = 0; i < bytes; i++)
        *o->p++ = (uint8_t)(i < 8 ? lo >> (i * 8) : hi >> ((i - 8) * 8));
}
#define PAIR(a, b) ((uint64_t)(uint32_t)(a) | (uint64_t)(uint32_t)(b) << 32)

enum {
    P_FLUSH = 4, P_START_BINNING = 6, P_END_RENDERING = 13, P_RETURN = 18, P_CLEAR_VERTEX_CACHE = 19, P_TILE_LIST = 20,
    P_TILE_BRANCH = 21, P_SUPERTILE = 23, P_CLEAR = 25, P_END_LOADS = 26, P_END_TILE = 27, P_STORE = 29, P_DRAW = 36,
    P_INSTANCE = 54, P_LIST_FORMAT = 56, P_SHADER = 64, P_VERTEX_CACHE = 71, P_FEEDBACK = 74, P_BLEND_ON = 83,
    P_BLEND = 84, P_BLEND_COLOUR = 86, P_COLOUR_MASK = 87, P_NO_CENTROID = 88, P_SAMPLES = 91, P_COUNTER = 92,
    P_CONFIG = 96, P_FLAT = 98, P_NO_LINEAR = 99, P_POINT_SIZE = 104, P_LINE_WIDTH = 105, P_CLIP = 107,
    P_VIEW_OFFSET = 108, P_CLIP_Z = 109, P_VIEW_XY = 110, P_VIEW_Z = 111, P_LAYERS = 119, P_BIN_MODE = 120,
    P_RENDER_MODE = 121, P_SUPERTILES = 122, P_TILE_LISTS = 123, P_TILE_AT = 124, P_TILE_HERE = 125, P_FIRST_BLOCK = 126
};
#define ONE 0x3f800000u
#define HALF 0x3f000000u
enum { TILE = 32 };                     /* pixels, with four samples and one colour buffer */

uint32_t v3d_stride(uint32_t w) { return (w * 4 + 63) & ~63u; }

static uint32_t config(bool solid)
{
    return 3 |                          /* triangles facing either way */
           1 << 6 |                     /* four samples */
           1 << 12 |                    /* nearer than what is there */
           (uint32_t)solid << 15 |      /* and remember how near */
           1 << 16 | 1 << 17 |          /* early depth test */
           1 << 19;                     /* blending */
}

bool v3d_put_lists(uint8_t *mem, uint32_t gpu, const struct v3d_scene *s, struct v3d_job *job)
{
    if (!s->w || !s->h || s->w > V3D_MAXW || s->h > V3D_MAXH || !s->focal || !s->near || s->far <= s->near ||
        s->nbatches > V3D_MAX_BATCHES)
        return false;
    uint32_t w = s->w, h = s->h, tw = (w + TILE - 1) / TILE, th = (h + TILE - 1) / TILE;
    uint8_t *lists = mem + V3D_LISTS, *top = mem + V3D_LISTS_END;
#define AT(p) (gpu + (uint32_t)((p) - mem))
    memset(lists, 0, V3D_LISTS_END - V3D_LISTS);

    /* What the shaders read, in the order they ask (the ldunif column when
     * tools/v3d/capture.c lists them). x * kx / z runs from -1 to 1 across. */
    uint32_t kx = v3d_float(2 * (int64_t)s->focal, w), ky = v3d_float(-2 * (int64_t)s->focal, h);       /* rows run down */
    int64_t n = s->near, f = s->far;
    uint32_t kz = v3d_float(f + n, f - n), kw = v3d_float(-2 * f * n, f - n);
    uint32_t vx = v3d_float((int64_t)w * 128, 1), vy = v3d_float((int64_t)h * 128, 1);
    const uint32_t uni[] = {
        0, 1, 2, vx, 3, 4, 5, 6, kx, ky, kz, kw, vy, HALF, 7, HALF, 0, 1, 2, 3,         /* vertex shader */
        0, 1, 2, vx, kx, ky, kz, kw, vy, 2, 3, 4, 5,                                    /* coordinate shader */
    };
    uint8_t *u = lists;
    memcpy(u, uni, sizeof uni);

    /* The shader record: which programs, and where vertices come from. */
    uint8_t *rec = lists + 0xa0;
    uint32_t verts = gpu + V3D_VERTS;
    const uint32_t record[] = {
        1u << 1 | 1u << 18 | 4u << 24,                  /* clip; no point or line extras; four values to a pixel */
        0x01010101,                                     /* one segment in and out, for both */
        gpu + DEFAULTS,
        (gpu + FRAG) | 1 | 4, AT(u),                    /* 1: four threads, 2: ends in its last part, 4: NaNs pass */
        (gpu + VERT) | 1 | 2 | 4, AT(u),
        (gpu + COORD) | 1 | 2 | 4, AT(u) + 0x50,
        /* three integers: the place, for both; every 16 bytes */
        verts, 3 | 6 << 2 | 1 << 5 | 1 << 7 | 3 << 8 | 3 << 12, 16, 0xffffff,
        /* four bytes, 0 to 1: the colour, for the vertex shader only */
        verts + 12, 0 | 4 << 2 | 1 << 6 | 4 << 12, 16, 0xffffff,
    };
    memcpy(rec, record, sizeof record);

    /* What is done for every tile. */
    struct out o = { rec + sizeof record, top, false };
    uint8_t *tile = o.p;
    pk(&o, P_TILE_HERE, 0, 0, 0);
    pk(&o, P_END_LOADS, 0, 0, 0);
    pk(&o, P_LIST_FORMAT, 1, 2, 0);                     /* triangles */
    pk(&o, P_INSTANCE, 4, 0, 0);
    pk(&o, P_TILE_BRANCH, 1, 0, 0);                     /* draw what the binner put in its list */
    /* colour buffer 0, as rows; the four samples averaged (1 << 10); R G B A bytes (27 << 12) */
    pk(&o, P_STORE, 12, 1 << 10 | 27 << 12 | (uint64_t)v3d_stride(w) << 28, gpu + V3D_PIXELS);
    pk(&o, P_CLEAR, 1, 3, 0);
    pk(&o, P_END_TILE, 0, 0, 0);
    pk(&o, P_RETURN, 0, 0, 0);
    uint8_t *tile_end = o.p;

    /* The bin list. */
    o.p += 256 + (-(uintptr_t)o.p & 63);                /* the chip reads ahead */
    job->bin = AT(o.p);
    pk(&o, P_LAYERS, 1, 0, 0);
    pk(&o, P_BIN_MODE, 8, 1 << 14 | (uint64_t)(w - 1) << 32 | (uint64_t)(h - 1) << 48, 0);
    pk(&o, P_CLEAR_VERTEX_CACHE, 0, 0, 0);
    pk(&o, P_COUNTER, 4, 0, 0);
    pk(&o, P_START_BINNING, 0, 0, 0);
    pk(&o, P_CLIP, 8, PAIR(0, w | h << 16), 0);
    pk(&o, P_CONFIG, 3, config(true), 0);
    pk(&o, P_POINT_SIZE, 4, ONE, 0);
    pk(&o, P_LINE_WIDTH, 4, ONE, 0);
    pk(&o, P_VIEW_XY, 8, PAIR(vx, vy), 0);
    pk(&o, P_VIEW_Z, 8, PAIR(HALF, HALF), 0);
    pk(&o, P_CLIP_Z, 8, PAIR(0, ONE), 0);
    pk(&o, P_VIEW_OFFSET, 8, PAIR(w * 128, h * 128), 0);
    pk(&o, P_BLEND_ON, 1, 15, 0);
    pk(&o, P_BLEND, 4, 1 << 4 | 7 << 8 | 1 << 16 | 7 << 20 | 15 << 24, 0);      /* new + old * (1 - new's alpha) */
    pk(&o, P_COLOUR_MASK, 4, 0, 0);
    pk(&o, P_BLEND_COLOUR, 8, 0, 0);
    pk(&o, P_FLAT, 4, 1 << 6 | 15 << 8, 0);             /* one colour to a triangle */
    pk(&o, P_NO_LINEAR, 0, 0, 0);
    pk(&o, P_NO_CENTROID, 0, 0, 0);
    pk(&o, P_FEEDBACK, 1, 0, 0);
    pk(&o, P_COUNTER, 4, 0, 0);
    pk(&o, P_SAMPLES, 4, 15 | (uint64_t)(ONE >> 16) << 16, 0);
    pk(&o, P_VERTEX_CACHE, 1, 4 | 4 << 4, 0);
    pk(&o, P_SHADER, 4, AT(rec) | 2, 0);                /* two things to fetch for a vertex */
    bool solid = true;
    for (uint32_t i = 0; i < s->nbatches; i++) {
        const struct v3d_batch *b = &s->batches[i];
        if (b->first > V3D_MAX_VERTICES || b->count > V3D_MAX_VERTICES - b->first)
            return false;
        if (b->count < 3)
            continue;
        if ((b->solid != 0) != solid) {
            solid = !solid;
            pk(&o, P_CONFIG, 3, config(solid), 0);
        }
        pk(&o, P_DRAW, 9, 4 | (uint64_t)(b->count - b->count % 3) << 8 | (uint64_t)b->first << 40, 0);
    }
    pk(&o, P_FLUSH, 0, 0, 0);
    job->bin_end = AT(o.p);

    /* The render list. */
    o.p += 256 + (-(uintptr_t)o.p & 63);
    job->render = AT(o.p);
    pk(&o, P_RENDER_MODE, 8, (uint64_t)w << 8 | (uint64_t)h << 24 | 1ull << 42 | 1ull << 47, 0);        /* four samples; 24-bit depth */
    pk(&o, P_RENDER_MODE, 8, 3, 0);                     /* the clear colour: nothing */
    pk(&o, P_RENDER_MODE, 8, 1 | 2 << 6, 0);            /* a byte to a colour */
    pk(&o, P_RENDER_MODE, 8, 2 | (uint64_t)ONE << 16, 0);       /* clear depth: far */
    pk(&o, P_FIRST_BLOCK, 1, 1 << 2, 0);
    pk(&o, P_TILE_LISTS, 4, gpu + V3D_TILES, 0);
    uint32_t sw = 1, sh = 1, fw, fh;                    /* tiles go in groups: under 256 of them */
    for (;; sw < sh ? sw++ : sh++) {
        fw = (tw + sw - 1) / sw, fh = (th + sh - 1) / sh;
        if (fw < 256 && fh < 256 && fw * fh <= 256)
            break;
    }
    pk(&o, P_SUPERTILES, 8, PAIR((sw - 1) | (sh - 1) << 8 | fw << 16 | fh << 24, tw | th << 12), 0);
    for (int i = 0; i < 2; i++) {                       /* two empty stores: the core needs them after a change of colour format */
        pk(&o, P_TILE_AT, 3, 0, 0);
        pk(&o, P_END_LOADS, 0, 0, 0);
        pk(&o, P_STORE, 12, 8, 0);
        if (!i)
            pk(&o, P_CLEAR, 1, 3, 0);
        pk(&o, P_END_TILE, 0, 0, 0);
    }
    pk(&o, P_CLEAR_VERTEX_CACHE, 0, 0, 0);
    pk(&o, P_TILE_LIST, 8, PAIR(AT(tile), AT(tile_end)), 0);
    for (uint32_t y = 0; y < fh; y++)
        for (uint32_t x = 0; x < fw; x++)
            pk(&o, P_SUPERTILE, 2, x | y << 8, 0);
    pk(&o, P_END_RENDERING, 0, 0, 0);
    job->render_end = AT(o.p);
#undef AT
    job->tiles = gpu + V3D_TILES;
    job->tiles_size = V3D_TILES_SIZE;
    job->state = gpu + V3D_STATE;
    return !o.full && top - o.p >= 256;
}
