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

bool icon_decode(const uint8_t *icn, Size icn_len, const uint8_t *icl4, Size icl4_len,
                 const uint8_t *icl8, Size icl8_len, struct icon32 *out)
{
    if (!icn || icn_len < 256)
        return false;                       /* no mask */
    const uint8_t *mask = icn + 128;
    for (int y = 0; y < ICON_SIZE; y++)
        for (int x = 0; x < ICON_SIZE; x++) {
            int i = y * ICON_SIZE + x, bit = 0x80 >> (x & 7), byte = y * 4 + (x >> 3);
            uint32_t c;
            if (!(mask[byte] & bit))
                c = ICON_CLEAR;
            else if (icl8 && icl8_len >= 1024)
                c = icon_clut8(icl8[i]);
            else if (icl4 && icl4_len >= 512)
                c = icon_clut4((uint8_t)(icl4[i >> 1] >> ((i & 1) ? 0 : 4)));
            else
                c = (icn[byte] & bit) ? 0x000000 : 0xffffff;
            out->px[i] = c;
        }
    return true;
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

bool icon_get_family(int16_t id, bool one_deep, struct icon32 *out)
{
    /* Look all three up first, then read them: a resource load can move
     * memory, so pointers are fetched again afterwards. */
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
            ic->px[i] = (c >> 1) & 0x7f7f7f;
    }
}
