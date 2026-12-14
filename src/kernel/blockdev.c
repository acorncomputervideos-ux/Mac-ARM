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
    int r = wr ? d->write(d, lba, count, buf) : d->read(d, lba, count, buf);
    mutex_unlock(&d->lock);
    return r;
}

/* ---- Cache ---- */
#define NCACHE 256
struct centry {
    struct blockdev *dev;   /* always the whole disk */
    uint64_t lba;
    uint64_t stamp;
    bool valid;
    uint8_t data[BLOCK_SIZE];
};
static struct centry *cache;
static uint64_t clock_stamp, hits, misses;
static mutex_t cache_lock = MUTEX_INIT("bcache");

static struct blockdev *disk_of(struct blockdev *d, uint64_t *lba)
{
    while (d->parent) {
        *lba += d->offset;
        d = d->parent;
    }
    return d;
}

static struct centry *lookup(struct blockdev *disk, uint64_t lba)
{
    for (int i = 0; i < NCACHE; i++)
        if (cache[i].valid && cache[i].dev == disk && cache[i].lba == lba)
            return &cache[i];
    return NULL;
}

static struct centry *victim(void)
{
    struct centry *v = &cache[0];
    for (int i = 0; i < NCACHE; i++) {
        if (!cache[i].valid)
            return &cache[i];
        if (cache[i].stamp < v->stamp)
            v = &cache[i];
    }
    return v;
}

int blk_read(struct blockdev *d, uint64_t lba, uint32_t count, void *buf)
{
    if (count != 1)
        return raw_io(d, lba, count, buf, false);
    if (lba >= d->nblocks)
        return E_RANGE;

    mutex_lock(&cache_lock);
    if (!cache)
        cache = kzalloc(sizeof(struct centry) * NCACHE);
    uint64_t dlba = lba;
    struct blockdev *disk = disk_of(d, &dlba);
    struct centry *e = cache ? lookup(disk, dlba) : NULL;
    int r = 0;
    if (e) {
        hits++;
    } else {
        misses++;
        /* Not under the cache lock: a device can itself read through the
         * cache (a disk image is a file on another volume). */
        mutex_unlock(&cache_lock);
        r = raw_io(d, lba, 1, buf, false);
        mutex_lock(&cache_lock);
        if (r == 0 && cache && !(e = lookup(disk, dlba))) {
            e = victim();
            e->dev = disk;
            e->lba = dlba;
            e->valid = true;
            memcpy(e->data, buf, BLOCK_SIZE);
        }
    }
    if (e) {
        e->stamp = ++clock_stamp;
        memcpy(buf, e->data, BLOCK_SIZE);
    }
    mutex_unlock(&cache_lock);
    return r;
}

void bcache_forget(struct blockdev *disk)
{
    mutex_lock(&cache_lock);
    for (int i = 0; cache && i < NCACHE; i++)
        if (cache[i].dev == disk)
            cache[i].valid = false;
    mutex_unlock(&cache_lock);
}

int blk_write(struct blockdev *d, uint64_t lba, uint32_t count, const void *buf)
{
    int r = raw_io(d, lba, count, (void *)buf, true);
    if (r != 0 || !cache)
        return r;
    /* Write-through: refresh any cached copies. */
    mutex_lock(&cache_lock);
    uint64_t dlba = lba;
    struct blockdev *disk = disk_of(d, &dlba);
    for (uint32_t i = 0; i < count; i++) {
        struct centry *e = lookup(disk, dlba + i);
        if (e)
            memcpy(e->data, (const uint8_t *)buf + i * BLOCK_SIZE, BLOCK_SIZE);
    }
    mutex_unlock(&cache_lock);
    return 0;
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
