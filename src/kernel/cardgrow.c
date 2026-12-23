/*
 * A volume that fills its card: see cardgrow.h. Original code.
 *
 * Nothing is moved. The image's FATs were made long enough for a large
 * card, so growing is a matter of saying so in four places: the partition
 * map, the copy of the boot sector, FSInfo and the boot sector. The boot
 * sector counts, and is one sector, so losing the power at any moment
 * leaves a good volume of the old size or the new.
 */
#include "cardgrow.h"
#include "heap.h"
#include "kprintf.h"

static uint32_t rd16(const uint8_t *p) { return (uint32_t)(p[0] | p[1] << 8); }
static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static void wr32(uint8_t *p, uint32_t x)
{
    for (int i = 0; i < 4; i++)
        p[i] = (uint8_t)(x >> 8 * i);
}

/* What was never written should be nought; if a card writer skipped it,
 * see to it. A look at every 512th sector tells. */
static int clear(struct blockdev *d, uint64_t from, uint32_t n)
{
    enum { MANY = 128 };
    uint8_t *b = kzalloc(MANY * BLOCK_SIZE);
    if (!b)
        return E_NOMEM;
    int r = 0;
    bool dirty = false;
    for (uint32_t i = 0; i < n && !r && !dirty; i += i + 512 < n || i == n - 1 ? 512 : n - 1 - i) {
        r = blk_read(d, from + i, 1, b);
        for (int k = 0; k < BLOCK_SIZE; k++)
            dirty |= b[k] != 0;
    }
    memset(b, 0, MANY * BLOCK_SIZE);
    for (uint32_t i = 0; dirty && i < n && !r; i += MANY)
        r = blk_write(d, from + i, MIN(n - i, (uint32_t)MANY), b);
    kfree(b);
    return r;
}

static int grow(struct blockdev *d, uint8_t *mbr, uint8_t *b, uint8_t *info)
{
    int r = blk_read(d, 0, 1, mbr), at = -1;
    if (r)
        return r;
    if (mbr[510] != 0x55 || mbr[511] != 0xAA)
        return 0;
    uint64_t first = 0, old = 0;
    for (int i = 0; i < 4 && at < 0; i++) {
        uint8_t *e = mbr + 446 + 16 * i;
        if (e[4] != 0x0C && e[4] != 0x0B)
            continue;
        first = rd32(e + 8), old = rd32(e + 12);
        if (first < 64 || first + old > d->nblocks)
            return 0;
        if ((r = blk_read(d, first + 8, 1, b)))
            return r;
        if (!memcmp(b, "NINEFOLD GROWS", 15))
            at = i;
    }
    if (at < 0)
        return 0;
    for (int i = 0; i < 4; i++) {           /* does anything lie after it? */
        const uint8_t *e = mbr + 446 + 16 * i;
        if (i != at && e[4] && (uint64_t)rd32(e + 8) + rd32(e + 12) > first)
            return 0;
    }
    if ((r = blk_read(d, first, 1, b)))
        return r;
    uint32_t spc = b[13], res = rd16(b + 14), nfats = b[16], fatsz = rd32(b + 36), tot = rd32(b + 32), fsinfo = rd16(b + 48),
             copy = rd16(b + 50);
    if (b[510] != 0x55 || b[511] != 0xAA || rd16(b + 11) != BLOCK_SIZE || !spc || nfats != 2 || !fatsz || rd16(b + 22) ||
        fsinfo != 1 || copy != 6 || res < 16)
        return 0;
    uint32_t data = res + nfats * fatsz;
    uint64_t want = d->nblocks - first;
    want = MIN(want, (uint64_t)data + (uint64_t)(fatsz * 128 - 2) * spc);
    want = MIN(want, 0xFFFFFFFFull - first);
    want &= ~(uint64_t)2047;
    if (tot <= data || want < (uint64_t)tot + 2048)
        return 0;                           /* it fills the card already */
    uint32_t had = (tot - data) / spc, has = ((uint32_t)want - data) / spc, used = (had + 2 + 127) / 128;

    for (uint32_t k = 0; k < nfats && !r; k++)
        r = clear(d, first + res + k * fatsz + used, fatsz - used);
    wr32(mbr + 446 + 16 * at + 12, (uint32_t)want);
    if (!r && want > old)
        r = blk_write(d, 0, 1, mbr);
    wr32(b + 32, (uint32_t)want);
    if (!r)
        r = blk_write(d, first + copy, 1, b);
    if (!r)
        r = blk_read(d, first + fsinfo, 1, info);
    bool good = !r && rd32(info) == 0x41615252 && rd32(info + 484) == 0x61417272;
    uint32_t left = good ? rd32(info + 488) : 0xFFFFFFFF;
    if (good) {                             /* not known, for as long as the two might not agree */
        wr32(info + 488, 0xFFFFFFFF);
        r = blk_write(d, first + fsinfo, 1, info);
    }
    if (!r)
        r = blk_write(d, first, 1, b);
    if (!r && good && left <= had) {
        wr32(info + 488, left + (has - had));
        r = blk_write(d, first + fsinfo, 1, info);
        if (!r)
            r = blk_write(d, first + copy + 1, 1, info);
    }
    return r ? r : (int)((want - tot) >> 11);
}

int card_grow(struct blockdev *d)
{
    uint8_t *b = kmalloc(3 * BLOCK_SIZE);
    if (!b)
        return E_NOMEM;
    bool was = d->writable;
    d->writable = true;
    int r = grow(d, b, b + BLOCK_SIZE, b + 2 * BLOCK_SIZE);
    d->writable = was;
    kfree(b);
    return r;
}
