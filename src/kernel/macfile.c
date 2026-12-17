/* AppleDouble, AppleSingle and MacBinary (see macfile.h). Original code. */
#include "macfile.h"
#include "macroman.h"
#include "errors.h"

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static uint16_t be16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }

uint16_t mf_crc16(const uint8_t *p, int n)
{
    uint16_t crc = 0;
    for (int i = 0; i < n; i++) {
        crc ^= (uint16_t)(p[i] << 8);
        for (int b = 0; b < 8; b++)
            crc = (crc & 0x8000) ? (uint16_t)(crc << 1 ^ 0x1021) : (uint16_t)(crc << 1);
    }
    return crc;
}

static void clear(struct mac_info *m)
{
    uint8_t *p = (uint8_t *)m;
    for (unsigned i = 0; i < sizeof *m; i++)
        p[i] = 0;
}

/* ---- AppleSingle / AppleDouble --------------------------------------------
 * Header: magic (4), version (4), filler (16; "home file system" in
 * version 1), number of entries (2), then entries of id, offset, length
 * (4 each). Entry 1 is the data fork, 2 the resource fork, 9 the Finder
 * info (FInfo: type, creator, flags...). macOS's "._" files make the
 * Finder info entry 3810 bytes long, with extended attributes after the
 * 32 bytes of Finder info; only the first 16 matter here. */
#define AD_DATA   1
#define AD_RSRC   2
#define AD_FINFO  9
#define AD_MAX_ENTRIES 64

static void put32(uint8_t *p, uint32_t x)
{
    p[0] = (uint8_t)(x >> 24);
    p[1] = (uint8_t)(x >> 16);
    p[2] = (uint8_t)(x >> 8);
    p[3] = (uint8_t)x;
}

void mf_appledouble_header(uint8_t out[MF_AD_HEADER], uint32_t type, uint32_t creator, uint16_t flags,
                           int16_t loc_v, int16_t loc_h, uint32_t rsrc_len)
{
    for (int i = 0; i < MF_AD_HEADER; i++)
        out[i] = 0;
    put32(out, MF_APPLEDOUBLE);
    put32(out + 4, 0x00020000);
    out[25] = 2;                                /* entries */
    put32(out + 26, AD_FINFO);
    put32(out + 30, 50);
    put32(out + 34, 32);
    put32(out + 38, AD_RSRC);
    put32(out + 42, MF_AD_HEADER);
    put32(out + 46, rsrc_len);
    uint8_t *fi = out + 50;                     /* FInfo (DInfo for a folder: the same offsets for these) */
    put32(fi, type);
    put32(fi + 4, creator);
    fi[8] = (uint8_t)(flags >> 8);
    fi[9] = (uint8_t)flags;
    fi[10] = (uint8_t)((uint16_t)loc_v >> 8);
    fi[11] = (uint8_t)loc_v;
    fi[12] = (uint8_t)((uint16_t)loc_h >> 8);
    fi[13] = (uint8_t)loc_h;
}

int mf_apple_double(mf_reader rd, void *ctx, uint64_t size, struct mac_info *out)
{
    clear(out);
    uint8_t h[26];
    if (size < sizeof h || rd(ctx, 0, h, sizeof h))
        return E_BADFS;
    uint32_t magic = be32(h), ver = be32(h + 4);
    int n = be16(h + 24);
    if ((magic != MF_APPLEDOUBLE && magic != MF_APPLESINGLE) ||
        (ver != 0x00010000 && ver != 0x00020000) || n > AD_MAX_ENTRIES || 26 + 12u * n > size)
        return E_BADFS;
    out->version = (int)(ver >> 16);
    out->single = magic == MF_APPLESINGLE;
    bool seen_rsrc = false, seen_data = false;
    for (int i = 0; i < n; i++) {
        uint8_t e[12];
        if (rd(ctx, 26 + 12u * i, e, sizeof e))
            return E_BADFS;
        uint32_t id = be32(e), off = be32(e + 4), len = be32(e + 8);
        if ((uint64_t)off + len > size)
            return E_BADFS;
        if (id == AD_RSRC && !seen_rsrc) {
            out->rsrc_off = off;
            out->rsrc_len = len;
            seen_rsrc = true;
        } else if (id == AD_DATA && !seen_data && magic == MF_APPLESINGLE) {
            out->data_off = off;
            out->data_len = len;
            out->has_data = seen_data = true;
        } else if (id == AD_FINFO && len >= 16 && !out->type && !out->creator) {
            uint8_t fi[16];
            if (rd(ctx, off, fi, sizeof fi))
                return E_BADFS;
            out->type = be32(fi);
            out->creator = be32(fi + 4);
            out->finder_flags = be16(fi + 8);
            out->loc_v = (int16_t)be16(fi + 10);
            out->loc_h = (int16_t)be16(fi + 12);
        }
    }
    return 0;
}

/* ---- MacBinary ---------------------------------------------------------------
 * The 128-byte header: 0 old version (0), 1 name length (1-63), 2 name,
 * 65 type, 69 creator, 73 Finder flags (high byte), 74 zero, 75 location,
 * 81 protected, 82 zero, 83 data fork length, 87 resource fork length,
 * 91 created, 95 modified (II: 99 comment length, 101 Finder flags low
 * byte, III: 102 'mBIN', 120 secondary header length, 122 version, 123
 * minimum version, 124 CRC of bytes 0-123). Then the secondary header,
 * the data fork and the resource fork, each padded to 128 bytes. */
static uint64_t pad128(uint64_t n) { return (n + 127) & ~(uint64_t)127; }

int mf_macbinary(mf_reader rd, void *ctx, uint64_t size, struct mac_info *out)
{
    clear(out);
    uint8_t h[128];
    if (size < sizeof h || rd(ctx, 0, h, sizeof h))
        return E_BADFS;
    int nl = h[1];
    if (h[0] != 0 || h[74] != 0 || h[82] != 0 || nl < 1 || nl > 63)
        return E_BADFS;
    uint32_t dlen = be32(h + 83), rlen = be32(h + 87);
    bool crc_ok = be16(h + 124) == mf_crc16(h, 124);
    int version;
    if (crc_ok && be32(h + 102) == 0x6d42494e)            /* 'mBIN' */
        version = 3;
    else if (crc_ok)
        version = 2;
    else
        version = 1;
    uint32_t sec = version >= 2 ? be16(h + 120) : 0;
    uint64_t data_off = 128 + pad128(sec), rsrc_off = data_off + pad128(dlen);
    if (rsrc_off + rlen > size)
        return E_BADFS;
    if (version == 1) {
        /* No CRC to go by: insist on the rest of the layout, so that an
         * ordinary file is not taken for a Mac one. MacBinary I files end
         * after the padded resource fork (some writers leave out the last
         * padding). */
        if (size > pad128(rsrc_off + rlen))
            return E_BADFS;
        for (int i = 2; i < 2 + nl; i++)
            if (h[i] < 0x20 || h[i] == ':')
                return E_BADFS;
        for (int i = 101; i < 128; i++)                    /* MacBinary I leaves these zero */
            if (h[i])
                return E_BADFS;
    }
    out->version = version;
    out->type = be32(h + 65);
    out->creator = be32(h + 69);
    out->finder_flags = (uint16_t)(h[73] << 8 | (version >= 2 ? h[101] : 0));
    out->loc_v = (int16_t)be16(h + 75);
    out->loc_h = (int16_t)be16(h + 77);
    out->has_data = true;
    out->data_off = data_off;
    out->data_len = dlen;
    out->rsrc_off = rsrc_off;
    out->rsrc_len = rlen;
    macroman_to_utf8(h + 2, nl, out->name, sizeof out->name);
    return 0;
}
