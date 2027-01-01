/* Icons and bundles (see icons.h). Original code. */
#include "toolbox/icons.h"

static uint32_t rgb(uint32_t r, uint32_t g, uint32_t b) { return r << 16 | g << 8 | b; }

/* The 8-bit table: entries 0-214 are the 6x6x6 cube from white
 * (FF, CC, 99, 66, 33, 00 for each of red, green, blue; black left out),
 * then ramps of red, green, blue and grey without the cube's values (EE,
 * DD, BB, AA, 88, 77, 55, 44, 22, 11), then black. */
uint32_t icon_clut8(uint8_t i)
{
    static const uint8_t ramp[10] = { 0xee, 0xdd, 0xbb, 0xaa, 0x88, 0x77, 0x55, 0x44, 0x22, 0x11 };
    if (i < 215) {
        uint32_t r = 0xff - 0x33 * (i / 36), g = 0xff - 0x33 * (i / 6 % 6), b = 0xff - 0x33 * (i % 6);
        return rgb(r, g, b);
    }
    if (i == 255)
        return 0;
    int k = (i - 215) % 10, which = (i - 215) / 10;
    uint32_t v = ramp[k];
    return which == 0 ? rgb(v, 0, 0) : which == 1 ? rgb(0, v, 0) : which == 2 ? rgb(0, 0, v) : rgb(v, v, v);
}

uint32_t icon_clut4(uint8_t i)
{
    static const uint32_t t[16] = {
        0xffffff, 0xfcf305, 0xff6402, 0xdd0806, 0xf20884, 0x4600a5, 0x0000d4, 0x02abea,
        0x1fb714, 0x006411, 0x562c05, 0x90713a, 0xc0c0c0, 0x808080, 0x404040, 0x000000,
    };
    return t[i & 15];
}

/* A family's image of `size` pixels square from its 1-bit image and mask
 * (`icn`, the mask after it), with 4- or 8-bit colours if given. */
static bool decode_n(int size, const uint8_t *icn, Size icn_len, const uint8_t *c4, Size c4_len,
                     const uint8_t *c8, Size c8_len, uint32_t *out)
{
    int row = size / 8, n = size * size;
    if (!icn || icn_len < 2 * row * size)
        return false;                       /* no mask */
    const uint8_t *mask = icn + row * size;
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            int i = y * size + x, bit = 0x80 >> (x & 7), byte = y * row + (x >> 3);
            uint32_t c;
            if (!(mask[byte] & bit))
                c = ICON_CLEAR;
            else if (c8 && c8_len >= n)
                c = icon_clut8(c8[i]);
            else if (c4 && c4_len >= n / 2)
                c = icon_clut4((uint8_t)(c4[i >> 1] >> ((i & 1) ? 0 : 4)));
            else
                c = (icn[byte] & bit) ? 0x000000 : 0xffffff;
            out[i] = c;
        }
    return true;
}

bool icon_decode(const uint8_t *icn, Size icn_len, const uint8_t *icl4, Size icl4_len,
                 const uint8_t *icl8, Size icl8_len, struct icon32 *out)
{
    out->has_sm = false;
    return decode_n(ICON_SIZE, icn, icn_len, icl4, icl4_len, icl8, icl8_len, out->px);
}

bool icon_decode_small(const uint8_t *ics, Size ics_len, const uint8_t *ics4, Size ics4_len,
                       const uint8_t *ics8, Size ics8_len, uint32_t *out)
{
    return decode_n(16, ics, ics_len, ics4, ics4_len, ics8, ics8_len, out);
}

/* One plane of 'il32': a byte n < 0x80 is followed by n + 1 literal
 * bytes, n >= 0x80 by one byte repeated n - 125 times. Returns the bytes
 * used, 0 if the data runs out. */
static Size unpack_plane(const uint8_t *d, Size len, uint8_t *out, int n)
{
    Size i = 0;
    int k = 0;
    while (k < n) {
        if (i >= len)
            return 0;
        int b = d[i++];
        if (b >= 0x80) {
            int run = b - 125;
            if (i >= len || k + run > n)
                return 0;
            for (int j = 0; j < run; j++)
                out[k++] = d[i];
            i++;
        } else {
            int run = b + 1;
            if (i + (Size)run > len || k + run > n)
                return 0;
            for (int j = 0; j < run; j++)
                out[k++] = d[i++];
        }
    }
    return i;
}

/* A 32-bit image of `npx` pixels ('il32' or 'is32') and its 8-bit mask. */
static bool decode32_n(int npx, const uint8_t *d32, Size d32_len, const uint8_t *mk, Size mk_len, uint32_t *out)
{
    static uint8_t plane[3][ICON_SIZE * ICON_SIZE];
    if (!d32 || !mk || mk_len < npx)
        return false;
    Size pos = 0;
    if (d32_len == 4 * npx)                     /* uncompressed ARGB, as some tools write it */
        for (int i = 0; i < npx; i++)
            for (int c = 0; c < 3; c++)
                plane[c][i] = d32[4 * i + 1 + c];
    else
        for (int c = 0; c < 3; c++) {
            Size used = unpack_plane(d32 + pos, d32_len - pos, plane[c], npx);
            if (!used)
                return false;
            pos += used;
        }
    for (int i = 0; i < npx; i++) {
        uint32_t a = mk[i];
        out[i] = a ? (255 - a) << 24 | (uint32_t)plane[0][i] << 16 | (uint32_t)plane[1][i] << 8 | plane[2][i]
                   : ICON_CLEAR;
    }
    return true;
}

bool icon_decode32(const uint8_t *il32, Size il32_len, const uint8_t *l8mk, Size l8mk_len, struct icon32 *out)
{
    out->has_sm = false;
    return decode32_n(ICON_SIZE * ICON_SIZE, il32, il32_len, l8mk, l8mk_len, out->px);
}

bool icon_decode32_small(const uint8_t *is32, Size is32_len, const uint8_t *s8mk, Size s8mk_len, uint32_t *out)
{
    return decode32_n(16 * 16, is32, is32_len, s8mk, s8mk_len, out);
}

void icon_half(const struct icon32 *ic, uint32_t out[16 * 16], bool darken)
{
    if (ic->has_sm) {
        for (int i = 0; i < 16 * 16; i++) {
            uint32_t c = ic->sm[i];
            out[i] = darken && c != ICON_CLEAR ? (c & 0xff000000u) | ((c >> 1) & 0x7f7f7f) : c;
        }
        return;
    }
    for (int sy = 0; sy < 16; sy++)
        for (int sx = 0; sx < 16; sx++) {
            uint32_t r = 0, g = 0, b = 0, a = 0;
            for (int k = 0; k < 4; k++) {
                uint32_t c = ic->px[(sy * 2 + (k >> 1)) * ICON_SIZE + sx * 2 + (k & 1)];
                uint32_t w = 255 - (c >> 24);
                r += (c >> 16 & 0xff) * w, g += (c >> 8 & 0xff) * w, b += (c & 0xff) * w, a += w;
            }
            if (!a) {
                out[sy * 16 + sx] = ICON_CLEAR;
                continue;
            }
            r /= a, g /= a, b /= a;
            if (darken)
                r >>= 1, g >>= 1, b >>= 1;
            out[sy * 16 + sx] = (255 - (a + 2) / 4) << 24 | r << 16 | g << 8 | b;
        }
}

static const uint8_t *res(ResType t, int16_t id, bool one_deep, Size *len)
{
    Handle h = one_deep ? Get1Resource(t, id) : GetResource(t, id);
    if (!h)
        return NULL;
    *len = GetHandleSize(h);
    return HandleBytes(h);
}

#define RT(a, b, c, d) ((ResType)(a) << 24 | (ResType)(b) << 16 | (ResType)(c) << 8 | (ResType)(d))

/* The family's small image into out->sm, if it has one. */
static void get_small(int16_t id, bool one_deep, struct icon32 *out)
{
    Size n32 = 0, nm = 0;
    out->has_sm = false;
    if (res(RT('i', 's', '3', '2'), id, one_deep, &n32) && res(RT('s', '8', 'm', 'k'), id, one_deep, &nm)) {
        const uint8_t *d = res(RT('i', 's', '3', '2'), id, one_deep, &n32);
        const uint8_t *m = res(RT('s', '8', 'm', 'k'), id, one_deep, &nm);
        if ((out->has_sm = icon_decode32_small(d, n32, m, nm, out->sm)))
            return;
    }
    Size n1 = 0, n4 = 0, n8 = 0;
    if (!res(RT('i', 'c', 's', '#'), id, one_deep, &n1))
        return;
    bool has4 = res(RT('i', 'c', 's', '4'), id, one_deep, &n4) != NULL;
    bool has8 = res(RT('i', 'c', 's', '8'), id, one_deep, &n8) != NULL;
    const uint8_t *ics = res(RT('i', 'c', 's', '#'), id, one_deep, &n1);
    const uint8_t *s4 = has4 ? res(RT('i', 'c', 's', '4'), id, one_deep, &n4) : NULL;
    const uint8_t *s8 = has8 ? res(RT('i', 'c', 's', '8'), id, one_deep, &n8) : NULL;
    out->has_sm = icon_decode_small(ics, n1, s4, n4, s8, n8, out->sm);
}

static bool get_large(int16_t id, bool one_deep, struct icon32 *out)
{
    /* The 32-bit image if there is one. Look resources up first, then
     * read them: a resource load can move memory, so pointers are fetched
     * again afterwards. */
    Size n32 = 0, nm = 0;
    if (res(RT('i', 'l', '3', '2'), id, one_deep, &n32) && res(RT('l', '8', 'm', 'k'), id, one_deep, &nm)) {
        const uint8_t *d = res(RT('i', 'l', '3', '2'), id, one_deep, &n32);
        const uint8_t *m = res(RT('l', '8', 'm', 'k'), id, one_deep, &nm);
        if (icon_decode32(d, n32, m, nm, out))
            return true;
    }
    Size n1 = 0, n4 = 0, n8 = 0;
    if (!res(RT('I', 'C', 'N', '#'), id, one_deep, &n1))
        return false;
    bool has4 = res(RT('i', 'c', 'l', '4'), id, one_deep, &n4) != NULL;
    bool has8 = res(RT('i', 'c', 'l', '8'), id, one_deep, &n8) != NULL;
    const uint8_t *icn = res(RT('I', 'C', 'N', '#'), id, one_deep, &n1);
    const uint8_t *l4 = has4 ? res(RT('i', 'c', 'l', '4'), id, one_deep, &n4) : NULL;
    const uint8_t *l8 = has8 ? res(RT('i', 'c', 'l', '8'), id, one_deep, &n8) : NULL;
    return icon_decode(icn, n1, l4, n4, l8, n8, out);
}

bool icon_get_family(int16_t id, bool one_deep, struct icon32 *out)
{
    if (!get_large(id, one_deep, out))
        return false;
    out->hash = 2166136261u;
    for (int i = 0; i < ICON_SIZE * ICON_SIZE; i++)
        out->hash = (out->hash ^ out->px[i]) * 16777619u;
    out->label = 0;
    out->app = out->alias = false;
    get_small(id, one_deep, out);
    return true;
}

static int16_t be16s(const uint8_t *p) { return (int16_t)be16(p); }

/* In a 'BNDL', the (local ID, resource ID) pairs for resource type t.
 * Layout: owner signature (4), signature resource ID (2), number of types
 * minus one (2); per type: type (4), number of IDs minus one (2), then the
 * pairs (2 + 2). Returns the pair list and its count, or NULL. */
static const uint8_t *bndl_map(const uint8_t *b, Size len, ResType t, int *count)
{
    if (len < 8)
        return NULL;
    int ntypes = be16s(b + 6) + 1;
    Size off = 8;
    for (int i = 0; i < ntypes && ntypes > 0; i++) {
        if (off + 6 > len)
            return NULL;
        ResType rt = be32(b + off);
        int n = be16s(b + off + 4) + 1;
        if (n < 0 || off + 6 + (Size)n * 4 > len)
            return NULL;
        if (rt == t) {
            *count = n;
            return b + off + 6;
        }
        off += 6 + (Size)n * 4;
    }
    return NULL;
}

int icon_bundle_map(uint32_t *signature, uint32_t *types, int16_t *ids, int max)
{
    if (signature)
        *signature = 0;
    if (Count1Resources(RT('B', 'N', 'D', 'L')) < 1)
        return 0;
    Handle bh = Get1IndResource(RT('B', 'N', 'D', 'L'), 1);
    if (!bh)
        return 0;
    HLock(bh);                               /* FREF loads below must not move it */
    const uint8_t *b = HandleBytes(bh);
    Size len = GetHandleSize(bh);
    if (len >= 8 && signature)
        *signature = be32(b);
    int nfref = 0, nicon = 0, n = 0;
    const uint8_t *fref = bndl_map(b, len, RT('F', 'R', 'E', 'F'), &nfref);
    const uint8_t *icon = bndl_map(b, len, RT('I', 'C', 'N', '#'), &nicon);
    for (int i = 0; fref && i < nfref && n < max; i++) {
        Size fl;
        const uint8_t *f = res(RT('F', 'R', 'E', 'F'), be16s(fref + 4 * i + 2), true, &fl);
        if (!f || fl < 6)
            continue;
        uint32_t t = be32(f);
        int16_t local = be16s(f + 4), id = 0;
        for (int k = 0; icon && k < nicon; k++)
            if (be16s(icon + 4 * k) == local) {
                id = be16s(icon + 4 * k + 2);
                break;
            }
        bool dup = false;                    /* the first 'FREF' for a type wins */
        for (int k = 0; k < n && !dup; k++)
            dup = types[k] == t;
        if (!dup) {
            types[n] = t;
            ids[n++] = id;
        }
    }
    HUnlock(bh);
    return n;
}

int16_t icon_bundle_id(uint32_t type, uint32_t *signature)
{
    uint32_t types[64];
    int16_t ids[64];
    int n = icon_bundle_map(signature, types, ids, 64);
    for (int i = 0; i < n; i++)
        if (types[i] == type)
            return ids[i];
    return 0;
}

void icon_darken(struct icon32 *ic)
{
    for (int i = 0; i < ICON_SIZE * ICON_SIZE; i++) {
        uint32_t c = ic->px[i];
        if (c != ICON_CLEAR)
            ic->px[i] = (c & 0xff000000u) | ((c >> 1) & 0x7f7f7f);
    }
    for (int i = 0; ic->has_sm && i < 16 * 16; i++) {
        uint32_t c = ic->sm[i];
        if (c != ICON_CLEAR)
            ic->sm[i] = (c & 0xff000000u) | ((c >> 1) & 0x7f7f7f);
    }
}

/* The whole icon in one colour, its lights and shades kept: for folders,
 * which are all of one colour already (a tint over blue is mud). */
static void colour_in(uint32_t *px, int n, uint32_t rgb)
{
    enum { MID = 160 };                         /* this bright is the colour itself */
    for (int i = 0; i < n; i++) {
        uint32_t c = px[i], out = 0;
        if (c == ICON_CLEAR || (c >> 24) >= 0x80)
            continue;
        uint32_t l = (((c >> 16) & 0xff) * 77 + ((c >> 8) & 0xff) * 150 + (c & 0xff) * 29) >> 8;
        for (int s = 16; s >= 0; s -= 8) {
            uint32_t v = (rgb >> s) & 0xff;
            v = l < MID ? v * l / MID : v + (255 - v) * (l - MID) / (255 - MID);
            out |= v << s;
        }
        px[i] = (c & 0xff000000u) | out;
    }
}
void icon_dye(uint32_t *px, int n, uint32_t rgb, bool all)
{
    uint32_t m[3] = { 96 + ((rgb >> 16) & 0xff) * 159 / 255, 96 + ((rgb >> 8) & 0xff) * 159 / 255,
                      96 + (rgb & 0xff) * 159 / 255 };
    if (all) {
        colour_in(px, n, rgb);
        return;
    }
    for (int i = 0; i < n; i++) {
        uint32_t c = px[i];
        if (c == ICON_CLEAR || (c >> 24) >= 0x80)
            continue;
        uint32_t r = ((c >> 16) & 0xff) * m[0] / 255, g = ((c >> 8) & 0xff) * m[1] / 255, b = (c & 0xff) * m[2] / 255;
        px[i] = (c & 0xff000000u) | r << 16 | g << 8 | b;
    }
}
void icon_colour(struct icon32 *ic, uint32_t rgb)
{
    ic->label = 1u << 24 | (rgb & 0xffffff);
    colour_in(ic->px, ICON_SIZE * ICON_SIZE, rgb);
    if (ic->has_sm)
        colour_in(ic->sm, 16 * 16, rgb);
}

void icon_tint(struct icon32 *ic, uint32_t rgb)
{
    ic->label = 2u << 24 | (rgb & 0xffffff);
    icon_dye(ic->px, ICON_SIZE * ICON_SIZE, rgb, false);
    if (ic->has_sm)
        icon_dye(ic->sm, 16 * 16, rgb, false);
}
