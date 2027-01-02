/* Block device registry, partition devices and the block cache. */
#include "blockdev.h"
#include "heap.h"
#include "kprintf.h"

static struct blockdev *devs[MAX_BLOCKDEVS];
static int ndevs;
static spinlock_t reg_lock = SPINLOCK_INIT("blockdev");

int blockdev_register(struct blockdev *d)
{
    spin_lock(&reg_lock);
    int r = -1;
    if (ndevs < MAX_BLOCKDEVS) {
        devs[ndevs] = d;
        r = ndevs++;
    }
    spin_unlock(&reg_lock);
    return r;
}

void blockdev_unregister(struct blockdev *d)
{
    spin_lock(&reg_lock);
    for (int i = 0; i < ndevs; i++)
        if (devs[i] == d) {
            for (int k = i; k + 1 < ndevs; k++)
                devs[k] = devs[k + 1];
            devs[--ndevs] = NULL;
            break;
        }
    spin_unlock(&reg_lock);
}

struct blockdev *blockdev_root(struct blockdev *d)
{
    while (d->parent)
        d = d->parent;
    return d;
}

struct blockdev *blockdev_get(int i) { return (i >= 0 && i < ndevs) ? devs[i] : NULL; }
int blockdev_count(void) { return ndevs; }

static uint64_t asked, moved;           /* requests, and blocks, of all disks */
void blk_work(uint64_t *requests, uint64_t *blocks) { *requests = asked, *blocks = moved; }

/* ---- Raw access, resolving partitions to their disk ---- */
static int raw_io(struct blockdev *d, uint64_t lba, uint32_t count, void *buf, bool wr)
{
    if (lba + count > d->nblocks || lba + count < lba)
        return E_RANGE;
    while (d->parent) {
        lba += d->offset;
        if (wr && !d->writable)
            return E_RDONLY;
        d = d->parent;
    }
    if (wr && !d->writable)
        return E_RDONLY;
    if (d->gone)
        return E_NODEV;
    mutex_lock(&d->lock);
    asked++, moved += count;
    int r = wr ? d->write(d, lba, count, buf) : d->read(d, lba, count, buf);
    mutex_unlock(&d->lock);
    return r;
}

/* ---- Cache ----
 * Blocks are kept in lines of eight, as they lie on the disk: what is read
 * one block at a time (the FAT, folders) is nearly always wanted together,
 * and eight cost a card hardly more than one (2.3). Each line has one of
 * WAYS places, by its number. */
#define LINE  8
#define WAYS  4
#define SETS  128                       /* 2 MB in all */
struct line {
    struct blockdev *dev;               /* always the whole disk */
    uint64_t at;                        /* its first block */
    uint64_t stamp;
    bool valid;
    uint8_t n;                          /* blocks: fewer at the disk's very end */
};
static struct line (*cache)[WAYS];
static uint8_t *kept;                   /* their blocks */
static uint64_t clock_stamp, hits, misses;
static uint32_t written;                /* writes finished */
static int writing;                     /* and those going on */
static mutex_t cache_lock = MUTEX_INIT("bcache");

static uint8_t *data_of(const struct line *e) { return kept + (size_t)(e - &cache[0][0]) * LINE * BLOCK_SIZE; }

static struct blockdev *disk_of(struct blockdev *d, uint64_t *lba)
{
    while (d->parent) {
        *lba += d->offset;
        d = d->parent;
    }
    return d;
}

static struct line *lookup(struct blockdev *disk, uint64_t lba)
{
    struct line *s = cache[lba / LINE % SETS];
    for (int i = 0; i < WAYS; i++)
        if (s[i].valid && s[i].dev == disk && s[i].at == lba / LINE * LINE && lba - s[i].at < s[i].n)
            return &s[i];
    return NULL;
}

static struct line *victim(uint64_t lba)
{
    struct line *s = cache[lba / LINE % SETS], *v = s;
    for (int i = 0; i < WAYS; i++) {
        if (!s[i].valid)
            return &s[i];
        if (s[i].stamp < v->stamp)
            v = &s[i];
    }
    return v;
}

int blk_read(struct blockdev *d, uint64_t lba, uint32_t count, void *buf)
{
    if (count != 1)
        return raw_io(d, lba, count, buf, false);
    if (lba >= d->nblocks)
        return E_RANGE;

    uint64_t dlba = lba;
    struct blockdev *disk = disk_of(d, &dlba);
    mutex_lock(&cache_lock);
    if (!cache) {
        kept = kmalloc(SETS * WAYS * LINE * BLOCK_SIZE);
        cache = kept ? kzalloc(sizeof *cache * SETS) : NULL;
    }
    struct line *e = cache ? lookup(disk, dlba) : NULL;
    if (e) {
        hits++;
        e->stamp = ++clock_stamp;
        memcpy(buf, data_of(e) + (dlba - e->at) * BLOCK_SIZE, BLOCK_SIZE);
        mutex_unlock(&cache_lock);
        return 0;
    }
    misses++;
    bool can = cache != NULL, quiet = !writing;
    uint32_t w = written;
    /* Not under the cache lock: a device can itself read through the
     * cache (a disk image is a file on another volume). */
    mutex_unlock(&cache_lock);
    uint64_t at = dlba / LINE * LINE;
    uint32_t n = (uint32_t)MIN((uint64_t)LINE, disk->nblocks - at);
    uint8_t *eight = can ? kmalloc(LINE * BLOCK_SIZE) : NULL;
    if (!eight || raw_io(disk, at, n, eight, false)) {
        kfree(eight);                   /* a bad block may be another than the one asked for */
        return raw_io(d, lba, 1, buf, false);
    }
    memcpy(buf, eight + (dlba - at) * BLOCK_SIZE, BLOCK_SIZE);
    mutex_lock(&cache_lock);
    if (quiet && !writing && w == written && !disk->gone && !lookup(disk, dlba)) {       /* (something written meanwhile may be newer) */
        e = victim(dlba);
        *e = (struct line){ .dev = disk, .at = at, .n = (uint8_t)n, .valid = true, .stamp = ++clock_stamp };
        memcpy(data_of(e), eight, n * BLOCK_SIZE);
    }
    mutex_unlock(&cache_lock);
    kfree(eight);
    return 0;
}

void bcache_forget(struct blockdev *disk)
{
    mutex_lock(&cache_lock);
    for (int s = 0; cache && s < SETS; s++)
        for (int i = 0; i < WAYS; i++)
            if (cache[s][i].dev == disk)
                cache[s][i].valid = false;
    mutex_unlock(&cache_lock);
}

int blk_write(struct blockdev *d, uint64_t lba, uint32_t count, const void *buf)
{
    mutex_lock(&cache_lock);
    writing++;
    mutex_unlock(&cache_lock);
    int r = raw_io(d, lba, count, (void *)buf, true);
    mutex_lock(&cache_lock);
    writing--;
    written++;
    /* Write-through: refresh any cached copies. */
    uint64_t dlba = lba;
    struct blockdev *disk = disk_of(d, &dlba);
    for (uint32_t i = 0, n; cache && i < count; i += n) {
        n = MIN(count - i, (uint32_t)(LINE - (dlba + i) % LINE));
        struct line *e = lookup(disk, dlba + i);
        if (e && r)
            e->valid = false;           /* who knows how far it got */
        else if (e)
            memcpy(data_of(e) + (dlba + i - e->at) * BLOCK_SIZE, (const uint8_t *)buf + (size_t)i * BLOCK_SIZE, n * BLOCK_SIZE);
    }
    mutex_unlock(&cache_lock);
    return r;
}

void bcache_stats(uint64_t *h, uint64_t *m)
{
    *h = hits;
    *m = misses;
}

struct blockdev *blockdev_partition(struct blockdev *disk, const char *name,
                                    uint64_t first, uint64_t count)
{
    if (first + count > disk->nblocks)
        return NULL;
    struct blockdev *p = kzalloc(sizeof *p);
    if (!p)
        return NULL;
    int k = 0;
    for (; name[k] && k < (int)sizeof p->name - 1; k++)
        p->name[k] = name[k];
    p->nblocks = count;
    p->parent = disk;
    p->offset = first;
    p->writable = false;        /* partitions are read-only unless opted in */
    p->lock = (mutex_t)MUTEX_INIT("part");
    blockdev_register(p);
    return p;
}
