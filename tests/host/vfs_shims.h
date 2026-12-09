/* Kernel services for host tests that link the real VFS (original code):
 * a block device in memory (img), the block layer, locks, the heap and
 * printing. Included by one file of each test. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "vfs.h"

static uint8_t *img;
static size_t img_len;

static int mem_read(struct blockdev *d, uint64_t lba, uint32_t count, void *buf)
{
    (void)d;
    if ((lba + count) * 512 > img_len) return E_RANGE;
    memcpy(buf, img + lba * 512, (size_t)count * 512);
    return 0;
}
static int mem_write(struct blockdev *d, uint64_t lba, uint32_t count, const void *buf)
{
    (void)d;
    if ((lba + count) * 512 > img_len) return E_RANGE;
    memcpy(img + lba * 512, buf, (size_t)count * 512);
    return 0;
}
int blk_read(struct blockdev *d, uint64_t lba, uint32_t count, void *buf)
{
    if (lba + count > d->nblocks) return E_RANGE;
    return d->parent ? blk_read(d->parent, d->offset + lba, count, buf) : d->read(d, lba, count, buf);
}
int blk_write(struct blockdev *d, uint64_t lba, uint32_t count, const void *buf)
{
    if (lba + count > d->nblocks) return E_RANGE;
    return d->parent ? blk_write(d->parent, d->offset + lba, count, buf) : d->write(d, lba, count, buf);
}
static struct blockdev *regd[MAX_BLOCKDEVS];
static int nregd;
int blockdev_count(void) { return nregd; }
struct blockdev *blockdev_get(int i) { return i >= 0 && i < nregd ? regd[i] : NULL; }
void blockdev_unregister(struct blockdev *d)
{
    for (int i = 0; i < nregd; i++)
        if (regd[i] == d) {
            memmove(regd + i, regd + i + 1, (size_t)(nregd - i - 1) * sizeof *regd);
            nregd--;
            return;
        }
}
struct blockdev *blockdev_root(struct blockdev *d)
{
    while (d->parent)
        d = d->parent;
    return d;
}
struct blockdev *blockdev_partition(struct blockdev *disk, const char *name, uint64_t first, uint64_t count)
{
    struct blockdev *p = calloc(1, sizeof *p);
    snprintf(p->name, sizeof p->name, "%s", name);
    p->nblocks = count;
    p->parent = disk;
    p->offset = first;
    if (nregd < MAX_BLOCKDEVS)
        regd[nregd++] = p;
    return p;
}
void spin_lock(spinlock_t *l) { (void)l; }
void spin_unlock(spinlock_t *l) { (void)l; }
void bcache_forget(struct blockdev *d) { (void)d; }
void mutex_lock(mutex_t *m) { if (m->locked) { puts("FAIL: recursive lock"); exit(1); } m->locked = true; }
void mutex_unlock(mutex_t *m) { m->locked = false; }
void *kmalloc(size_t n) { return malloc(n); }
void *kzalloc(size_t n) { return calloc(1, n); }
void kfree(void *p) { free(p); }
int kprintf(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int r = vprintf(fmt, ap);
    va_end(ap);
    return r;
}
int ksnprintf(char *buf, size_t n, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf(buf, n, fmt, ap);
    va_end(ap);
    return r;
}

/* Load an image file into img; false if it is not there. */
static bool load_image(const char *path)
{
    FILE *fp = fopen(path, "rb");
    if (!fp) return false;
    fseek(fp, 0, SEEK_END);
    img_len = (size_t)ftell(fp);
    fseek(fp, 0, SEEK_SET);
    img = malloc(img_len);
    bool ok = fread(img, 1, img_len, fp) == img_len;
    fclose(fp);
    return ok;
}
static struct blockdev mem_dev = { .name = "mem", .read = mem_read, .write = mem_write, .writable = true };
