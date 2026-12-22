/* .zip archives: see zip.h. Original code. */
#include "media/zip.h"
#include "media/inflate.h"
#include "kprintf.h"

static uint32_t u16(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8; }
static uint32_t u32(const uint8_t *p) { return u16(p) | u16(p + 2) << 16; }

int zip_open(const uint8_t *d, uint32_t len, uint32_t *list)
{
    if (len < 22)
        return -1;
    for (uint32_t back = 22; back <= MIN(len, 65557u); back++) {    /* the end record, before a comment */
        const uint8_t *p = d + len - back;
        if (u32(p) != 0x06054b50 || u16(p + 20) > back - 22)
            continue;
        uint32_t n = u16(p + 10), size = u32(p + 12), at = u32(p + 16);
        if (n == 0xffff || at == 0xffffffff || at > len - back || size > len - back - at)
            return -1;
        *list = at;
        return (int)n;
    }
    return -1;
}

/* Code page 437's upper half, as old archivers wrote names */
static const uint16_t cp437[128] = {
    0xc7, 0xfc, 0xe9, 0xe2, 0xe4, 0xe0, 0xe5, 0xe7, 0xea, 0xeb, 0xe8, 0xef, 0xee, 0xec, 0xc4, 0xc5,
    0xc9, 0xe6, 0xc6, 0xf4, 0xf6, 0xf2, 0xfb, 0xf9, 0xff, 0xd6, 0xdc, 0xa2, 0xa3, 0xa5, 0x20a7, 0x192,
    0xe1, 0xed, 0xf3, 0xfa, 0xf1, 0xd1, 0xaa, 0xba, 0xbf, 0x2310, 0xac, 0xbd, 0xbc, 0xa1, 0xab, 0xbb,
    0x2591, 0x2592, 0x2593, 0x2502, 0x2524, 0x2561, 0x2562, 0x2556, 0x2555, 0x2563, 0x2551, 0x2557, 0x255d, 0x255c, 0x255b, 0x2510,
    0x2514, 0x2534, 0x252c, 0x251c, 0x2500, 0x253c, 0x255e, 0x255f, 0x255a, 0x2554, 0x2569, 0x2566, 0x2560, 0x2550, 0x256c, 0x2567,
    0x2568, 0x2564, 0x2565, 0x2559, 0x2558, 0x2552, 0x2553, 0x256b, 0x256a, 0x2518, 0x250c, 0x2588, 0x2584, 0x258c, 0x2590, 0x2580,
    0x3b1, 0xdf, 0x393, 0x3c0, 0x3a3, 0x3c3, 0xb5, 0x3c4, 0x3a6, 0x398, 0x3a9, 0x3b4, 0x221e, 0x3c6, 0x3b5, 0x2229,
    0x2261, 0xb1, 0x2265, 0x2264, 0x2320, 0x2321, 0xf7, 0x2248, 0xb0, 0x2219, 0xb7, 0x221a, 0x207f, 0xb2, 0x25a0, 0xa0,
};

static bool good_utf8(const uint8_t *s, uint32_t n)
{
    for (uint32_t i = 0; i < n;) {
        int more = s[i] < 0x80 ? 0 : s[i] >= 0xc2 && s[i] < 0xe0 ? 1 : (s[i] & 0xf0) == 0xe0 ? 2 : s[i] >= 0xf0 && s[i] < 0xf5 ? 3 : -1;
        if (more < 0 || i + (uint32_t)more >= n)
            return false;
        for (i++; more; more--, i++)
            if ((s[i] & 0xc0) != 0x80)
                return false;
    }
    return true;
}

static bool starts(const char *s, const char *with)
{
    while (*with)
        if (*s++ != *with++)
            return false;
    return true;
}

/* The archive's name for it, made safe: no "..", no empty parts, nothing
 * FAT can't have. A Mac's resource fork ("__MACOSX/a/._b") goes beside
 * its file ("a/._b"). */
static void set_path(struct zip_entry *e, const uint8_t *s, uint32_t n, bool utf8)
{
    char *o = e->path;
    uint32_t k = 0, part = 0;
    utf8 = utf8 || good_utf8(s, n);
    e->dir = n && (s[n - 1] == '/' || s[n - 1] == '\\');
    for (uint32_t i = 0; i <= n; i++) {
        uint8_t c = i < n ? s[i] : '/';
        if (c == '/' || c == '\\') {
            while (k > part && (o[k - 1] == ' ' || o[k - 1] == '.'))
                k--;                                    /* FAT has none at the end; this also undoes "." and ".." */
            if (k > part) {
                o[k++] = '/';
                part = k;
            }
        } else if (c < 32 || c == 127 || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') {
            o[k++] = '-';
        } else if (c < 128 || utf8) {
            o[k++] = (char)c;
        } else {
            uint32_t u = cp437[c - 128];
            if (u >= 0x800)
                o[k++] = (char)(0xe0 | u >> 12);
            o[k++] = (char)(u >= 0x800 ? 0x80 | (u >> 6 & 63) : 0xc0 | u >> 6);
            o[k++] = (char)(0x80 | (u & 63));
        }
        if (k > sizeof e->path - 5) {                   /* too long a path */
            k = 0;
            break;
        }
    }
    if (k)
        k--;                                            /* the last "/" */
    o[k] = 0;
    if (starts(o, "__MACOSX")) {
        if (o[8] == '/' && !e->dir)
            memmove(o, o + 9, k - 8);
        else
            o[0] = 0;
    }
    uint32_t name = 0;
    for (uint32_t i = 0; o[i]; i++)
        if (o[i] == '/')
            name = i + 1;
    const char *skip[] = { ".DS_Store", "._.DS_Store", "Thumbs.db", "desktop.ini" };
    for (unsigned i = 0; i < ARRAY_SIZE(skip); i++)
        if (!strcmp(o + name, skip[i]))
            o[0] = 0;
}

bool zip_next(const uint8_t *d, uint32_t len, uint32_t *list, struct zip_entry *e)
{
    uint32_t p = *list;
    if (p > len || len - p < 46 || u32(d + p) != 0x02014b50)
        return false;
    uint32_t n = u16(d + p + 28), extra = u16(d + p + 30) + u16(d + p + 32), local = u32(d + p + 42);
    if (len - p - 46 < n + extra)
        return false;
    uint32_t flags = u16(d + p + 8);
    e->locked = flags & 1;
    e->method = u16(d + p + 10);
    e->crc = u32(d + p + 16);
    e->packed = u32(d + p + 20);
    e->size = u32(d + p + 24);
    set_path(e, d + p + 46, n, flags & 0x800);
    if ((u32(d + p + 38) & 0x10) && !e->size)           /* a folder by its DOS attributes */
        e->dir = true;
    *list = p + 46 + n + extra;
    if (local > len || len - local < 30 || u32(d + local) != 0x04034b50)
        return false;
    uint32_t skip = 30 + u16(d + local + 26) + u16(d + local + 28);
    if (len - local < skip || len - local - skip < e->packed)
        return false;
    e->at = local + skip;
    return true;
}

int zip_unpack(const uint8_t *d, uint32_t len, const struct zip_entry *e, uint8_t *out)
{
    (void)len;
    if (e->locked)
        return ZIP_LOCKED;
    if (e->method == 0) {
        if (e->packed != e->size)
            return ZIP_DAMAGED;
        memcpy(out, d + e->at, e->size);
    } else if (e->method == 8) {
        if (inflate_raw(d + e->at, e->packed, out, e->size, NULL) != (int64_t)e->size)
            return ZIP_DAMAGED;
    } else {
        return ZIP_METHOD;
    }
    return crc32_of(0, out, e->size) == e->crc ? ZIP_OK : ZIP_DAMAGED;
}
