/* The volume that grows to fill its card (src/kernel/cardgrow.c), on a card
 * made by tools/mksdimg.py --grows-to-gb and made longer: the power is cut
 * after every write in turn, and there must be a good volume each time;
 * then it is done for good, for fsck.fat to look at.
 *   test_cardgrow card.img [volume 0/1: expect growth] */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cardgrow.h"
#include "fat.h"

static FILE *img;
static int left = -1;                   /* writes until the power goes; -1: it stays on */
static bool overlay = true;             /* writes are kept here, not in the image */
static struct { uint64_t lba; uint8_t b[512]; } over[4096];
static int nover;
int blk_read(struct blockdev *d, uint64_t lba, uint32_t count, void *buf)
{
    if (lba + count > d->nblocks)
        return E_RANGE;
    lba += d->offset;
    fseeko(img, (off_t)(lba * 512), SEEK_SET);
    if (fread(buf, 512, count, img) != count)
        return E_IO;
    for (int i = 0; i < nover; i++)
        if (over[i].lba >= lba && over[i].lba < lba + count)
            memcpy((uint8_t *)buf + (over[i].lba - lba) * 512, over[i].b, 512);
    return 0;
}
int blk_write(struct blockdev *d, uint64_t lba, uint32_t count, const void *buf)
{
    if (!d->writable)
        return E_RDONLY;
    if (lba + count > d->nblocks)
        return E_RANGE;
    if (left == 0)
        return E_IO;
    left -= left > 0;
    lba += d->offset;
    if (!overlay) {
        fseeko(img, (off_t)(lba * 512), SEEK_SET);
        return fwrite(buf, 512, count, img) == count ? 0 : E_IO;
    }
    for (uint32_t k = 0; k < count; k++) {
        int i = 0;
        while (i < nover && over[i].lba != lba + k)
            i++;
        if (i == nover && nover++ == 4096)
            exit(3);
        over[i].lba = lba + k;
        memcpy(over[i].b, (const uint8_t *)buf + k * 512, 512);
    }
    return 0;
}
void mutex_lock(mutex_t *m) { m->locked = true; }
void mutex_unlock(mutex_t *m) { m->locked = false; }
void *kmalloc(size_t n) { return malloc(n); }
void *kzalloc(size_t n) { return calloc(1, n); }
void kfree(void *p) { free(p); }
int ksnprintf(char *buf, size_t n, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf(buf, n, fmt, ap);
    va_end(ap);
    return r;
}

static int fails;
#define CHECK(c) do { if (!(c)) { printf("  FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

/* The size of the volume, in MB, if it is a good one with its files. */
static int look(struct blockdev *disk, int64_t *room)
{
    uint8_t b[512];
    CHECK(!blk_read(disk, 0, 1, b));
    uint32_t first, count;
    memcpy(&first, b + 446 + 8, 4), memcpy(&count, b + 446 + 12, 4);
    struct blockdev p = { .nblocks = count, .offset = first };
    CHECK(first + (uint64_t)count <= disk->nblocks);
    struct fat_vol *v;
    if (fat_mount(&p, &v)) {
        CHECK(!"it mounts");
        return 0;
    }
    int err;
    char s[64] = "";
    struct fat_file *f = fat_open(v, "/ninefold/settings.txt", FAT_O_READ, &err);
    CHECK(f && fat_read(f, s, 60) > 10);
    fat_close(f);
    *room = fat_free_bytes(v);
    int mb = (int)(fat_total_bytes(v) >> 20);
    fat_unmount(v);
    return mb;
}

int main(int argc, char **argv)
{
    if (argc < 3 || !(img = fopen(argv[1], "r+b")))
        return 2;
    fseeko(img, 0, SEEK_END);
    struct blockdev d = { .nblocks = (uint64_t)ftello(img) / 512 };
    bool grows = atoi(argv[2]);
    int64_t room0, room;
    if (!grows) {
        CHECK(card_grow(&d) == 0 && nover == 0);        /* and not one write */
        printf("cardgrow: %s left alone%s\n", argv[1], fails ? ": FAILED" : "");
        return fails != 0;
    }
    int mb0 = look(&d, &room0), full = 0, cuts = 0;
    for (int cut = 0; !full; cut++) {
        nover = 0;
        left = cut;
        int r = card_grow(&d);
        left = -1;
        int mb = look(&d, &room);
        CHECK(r < 0 ? mb == mb0 || mb > mb0 + 50 : mb == mb0 + r);
        CHECK(room >= room0 && room <= (int64_t)mb << 20);
        if (r < 0) {
            cuts++;
            card_grow(&d);                              /* the next start */
            CHECK(look(&d, &room) > mb0 + 50);
            CHECK(room >= room0);
        } else
            full = mb;
        CHECK(card_grow(&d) == 0);                      /* once is enough */
        if (cut > 100)
            return 1;
    }
    overlay = false;
    nover = 0;
    CHECK(card_grow(&d) == full - mb0);
    CHECK(look(&d, &room) == full && room == room0 + ((int64_t)(full - mb0) << 20));
    fclose(img);
    printf("cardgrow: %d MB became %d MB; the power cut at %d places%s\n", mb0, full, cuts, fails ? ": FAILED" : "");
    return fails != 0;
}
