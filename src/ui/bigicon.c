/* See bigicon.h. Original code. */
#include "ui/bigicon.h"
#include "heap.h"
#include "kprintf.h"
#include "media/inflate.h"
#include "toolbox/theme.h"

enum { B = 48, ALL = B * B };
extern const uint8_t icon_pack_start[], icon_pack_end[];

static uint32_t *pictures;
static const uint8_t *index;
static uint32_t nicons, npictures;

static uint32_t le32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

static bool pack(void)
{
    static bool tried;
    if (tried)
        return pictures != NULL;
    tried = true;
    const uint8_t *p = icon_pack_start;
    size_t len = (size_t)(icon_pack_end - icon_pack_start);
    if (len < 16 || le32(p) != 0x5049664e)              /* "NfIP" */
        return false;
    nicons = le32(p + 4), npictures = le32(p + 8);
    uint32_t z = le32(p + 12);
    size_t size = (size_t)npictures * ALL * 4;
    if (16 + (size_t)nicons * 8 + z > len || !(pictures = kmalloc(size)))
        return false;
    index = p + 16;
    if (inflate_zlib(index + nicons * 8, z, (uint8_t *)pictures, size) != (int64_t)size) {
        kfree(pictures);
        pictures = NULL;
        kprintf("icons: the large ones are damaged\n");
    }
    return pictures != NULL;
}

static const uint32_t *picture(uint32_t hash)
{
    for (uint32_t i = 0; i < nicons; i++) {
        const uint8_t *e = index + i * 8;
        uint32_t k = (uint32_t)(NIGHT ? e[6] | e[7] << 8 : e[4] | e[5] << 8);
        if (le32(e) == hash && k < npictures)
            return pictures + k * ALL;
    }
    return NULL;
}

int icon_side(void) { return PORCELAIN && pack() ? B : ICON_SIZE; }

/* Pixel c (with its transparency) laid on d. */
static uint32_t lay(uint32_t c, uint32_t d)
{
    uint32_t a = 255 - (c >> 24), b = (255 - (d >> 24)) * (255 - a) / 255, all = a + b;
    if (!all)
        return ICON_CLEAR;
    return (255 - all) << 24 | (theme_mix(d & 0xffffff, c & 0xffffff, (int)(a * 256 / all)) & 0xffffff);
}

/* The arrow of an alias, on a small white tile in the corner */
static void badge(uint32_t *px)
{
    static const uint16_t arrow[] = { 0x000, 0x000, 0x03e, 0x01e, 0x01e, 0x036, 0x062, 0x0c0, 0x180, 0x100, 0x000 };
    for (int y = 0; y < 17; y++)
        for (int x = 0; x < 17; x++) {
            int in = theme_cover(x - 1, y - 1, 15, 15, 4), out = theme_cover(x, y, 17, 17, 5);
            uint32_t c = y > 2 && y < 14 && x > 2 && x < 14 && arrow[y - 3] >> (13 - x) & 1 ? C_HILITE : theme_mix(0x9a9cc0, 0xffffff, in);
            uint32_t *p = &px[(B - 18 + y) * B + 1 + x];
            *p = lay((uint32_t)(255 - MIN(out, 255)) << 24 | (c & 0xffffff), *p);
        }
}

const uint32_t *icon_face(const struct icon32 *ic, bool chosen)
{
    static uint32_t px[ALL];
    if (icon_side() != B) {
        for (int i = 0; i < ICON_SIZE * ICON_SIZE; i++)
            px[i] = chosen && ic->px[i] != ICON_CLEAR ? (ic->px[i] & 0xff000000u) | ((ic->px[i] >> 1) & 0x7f7f7f) : ic->px[i];
        return px;
    }
    const uint32_t *p = picture(ic->hash);
    if (p) {
        memcpy(px, p, sizeof px);
    } else if (ic->app && (p = picture(1))) {
        memcpy(px, p, sizeof px);
        for (int y = 0; y < ICON_SIZE; y++)
            for (int x = 0; x < ICON_SIZE; x++)
                px[(y + 7) * B + x + 8] = lay(ic->px[y * ICON_SIZE + x], px[(y + 7) * B + x + 8]);
    } else {                                    /* half as large again, its pixels softened into one another */
        for (int y = 0; y < B; y++)
            for (int x = 0; x < B; x++) {
                int u = MAX(x * 4 - 1, 0), v = MAX(y * 4 - 1, 0);       /* sixths of a pixel */
                int x0 = MIN(u / 6, 31), y0 = MIN(v / 6, 31), fx = u % 6, fy = v % 6;
                uint32_t a = 0, s[3] = { 0, 0, 0 };
                for (int k = 0; k < 4; k++) {
                    uint32_t c = ic->px[MIN(y0 + (k >> 1), 31) * ICON_SIZE + MIN(x0 + (k & 1), 31)];
                    uint32_t w = (uint32_t)((k & 1 ? fx : 6 - fx) * (k >> 1 ? fy : 6 - fy)) * (255 - (c >> 24));
                    a += w, s[0] += (c >> 16 & 255) * w, s[1] += (c >> 8 & 255) * w, s[2] += (c & 255) * w;
                }
                px[y * B + x] = !a ? ICON_CLEAR : (255 - a / 36) << 24 | s[0] / a << 16 | s[1] / a << 8 | s[2] / a;
            }
    }
    if (ic->label && picture(ic->hash))         /* (the rest have it already) */
        icon_dye(px, ALL, ic->label & 0xffffff, ic->label >> 24 == 1);
    if (ic->alias && picture(ic->hash))
        badge(px);
    for (int i = 0; chosen && i < ALL; i++)
        if (px[i] != ICON_CLEAR)
            px[i] = (px[i] & 0xff000000u) | (theme_mix(px[i] & 0xffffff, 0x140c40, 110) & 0xffffff);
    return px;
}

void icon_little(const struct icon32 *ic, uint32_t out[16 * 16], bool chosen)
{
    if (icon_side() != B) {
        icon_half(ic, out, chosen);
        return;
    }
    icon_sized(ic, out, 16);                            /* on a coloured row it stays itself */
}

void icon_sized(const struct icon32 *ic, uint32_t *out, int n)
{
    int side = icon_side();
    const uint32_t *px = icon_face(ic, false);
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++) {           /* each pixel is a square of side/n, its edge pixels in part */
            uint32_t a = 0, all = 0, s[3] = { 0, 0, 0 };
            for (int v = y * side / n; v * n < (y + 1) * side; v++)
                for (int u = x * side / n; u * n < (x + 1) * side; u++) {
                    int w = MIN((u + 1) * n, (x + 1) * side) - MAX(u * n, x * side), h = MIN((v + 1) * n, (y + 1) * side) - MAX(v * n, y * side);
                    uint32_t c = px[v * side + u], k = (uint32_t)(w * h), t = (255 - (c >> 24)) * k;
                    all += k, a += t;
                    s[0] += (c >> 16 & 255) * (t >> 4), s[1] += (c >> 8 & 255) * (t >> 4), s[2] += (c & 255) * (t >> 4);
                }
            uint32_t d = MAX(a >> 4, 1);
            out[y * n + x] = a < 16 ? ICON_CLEAR : (255 - a / all) << 24 | MIN(s[0] / d, 255) << 16 | MIN(s[1] / d, 255) << 8 | MIN(s[2] / d, 255);
        }
}
