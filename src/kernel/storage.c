/*
 * Storage bring-up, run in its own kernel thread so the desktop appears
 * immediately: probe the SD card, read its partition map, create
 * partition devices, run read self-tests and a benchmark, then post a
 * disk event (EV_DISK, like the classic diskEvt) to the desktop.
 *
 * SAFETY: the raw write self-test only runs on an MBR partition of type
 * 0xDA ("non-FS data"), which only our test images create. FAT32 volumes
 * are mounted read-only unless they contain "ninefold/allow-writes"
 * (see vfs.h). A normal SD card is never written.
 */
#include "storage.h"
#include "events.h"
#include "heap.h"
#include "kprintf.h"
#include "sched.h"
#include "sdhci.h"
#include "timer.h"
#include "vfs.h"
#include "cardgrow.h"
#include "settings.h"
#include "usb.h"
#include "clock.h"
#include "fat.h"

struct storage_status storage;

static int disk_reader(void *ctx, uint64_t lba, uint32_t count, void *buf)
{
    return blk_read(ctx, lba, count, buf);
}

static const char *test_reads(struct blockdev *d)
{
    /* Single-block (cached) reads must match a multi-block uncached read. */
    enum { N = 16 };
    uint8_t *multi = kmalloc(N * BLOCK_SIZE), *one = kmalloc(BLOCK_SIZE);
    const char *msg = NULL;
    if (!multi || !one) {
        msg = "out of memory";
        goto out;
    }
    uint64_t lba = d->nblocks > 4096 ? 2048 : 0;
    if (blk_read(d, lba, N, multi) != 0) {
        msg = "multi-block read failed";
        goto out;
    }
    for (int i = 0; i < N; i++) {
        if (blk_read(d, lba + i, 1, one) != 0) { msg = "single-block read failed"; goto out; }
        if (memcmp(one, multi + i * BLOCK_SIZE, BLOCK_SIZE)) { msg = "single/multi mismatch"; goto out; }
    }
    /* And a cache hit must return the same data again. */
    if (blk_read(d, lba, 1, one) != 0 || memcmp(one, multi, BLOCK_SIZE))
        msg = "cache returned wrong data";
out:
    kfree(multi);
    kfree(one);
    return msg;
}

static const char *test_scratch(struct blockdev *p)
{
    enum { N = 8 };
    uint8_t *w = kmalloc(N * BLOCK_SIZE), *r = kmalloc(N * BLOCK_SIZE);
    const char *msg = NULL;
    if (!w || !r) { msg = "out of memory"; goto out; }
    uint32_t stamp = (uint32_t)timer_us();
    for (int i = 0; i < N * BLOCK_SIZE; i++)
        w[i] = (uint8_t)(i * 7 + stamp + (i >> 9));
    p->writable = true;
    if (blk_write(p, 0, N, w) != 0)       { msg = "multi-block write failed"; goto out; }
    if (blk_write(p, N, 1, w) != 0)       { msg = "single-block write failed"; goto out; }
    if (blk_read(p, 0, N, r) != 0)        { msg = "read-back failed"; goto out; }
    if (memcmp(w, r, N * BLOCK_SIZE))     { msg = "multi-block read-back mismatch"; goto out; }
    if (blk_read(p, N, 1, r) != 0 || memcmp(w, r, BLOCK_SIZE))
        msg = "single-block read-back mismatch";
out:
    p->writable = false;
    kfree(w);
    kfree(r);
    return msg;
}

static uint32_t benchmark(struct blockdev *d)
{
    const uint32_t chunk = 64, total = 2048;     /* 32 KiB x 32 = 1 MiB */
    uint8_t *buf = kmalloc(chunk * BLOCK_SIZE);
    if (!buf || d->nblocks < total)
        return 0;
    uint64_t t0 = timer_us();
    for (uint32_t b = 0; b < total; b += chunk)
        if (blk_read(d, b, chunk, buf) != 0)
            break;
    uint64_t us = timer_us() - t0;
    kfree(buf);
    /* KB/s = bytes / 1024 / seconds */
    return us ? (uint32_t)((uint64_t)total * BLOCK_SIZE * 1000000 / 1024 / us) : 0;
}

static void storage_thread(void *arg)
{
    (void)arg;
    struct blockdev *sd = NULL;
    uint64_t t0 = timer_us();
    int r = sdhci_init(&sd);
    if (r) {
        storage.error = r;
        storage.state = r == E_NOMEDIUM ? STORAGE_NO_CARD : STORAGE_ERROR;
        kprintf("sd: %s (error %d)\n", r == E_NOMEDIUM ? "no card" : "init failed", r);
        event_post(EV_DISK, (uint32_t)r);
        return;
    }
    storage.disk = sd;
    kprintf("sd: %s, %s card '%s' MID 0x%02x, %lu MB, %d-bit @ %u kHz (base %u MHz) in %lu ms\n",
            sd_info.controller, sd_info.sdhc ? "SDHC/SDXC" : "SDSC", sd_info.product,
            sd_info.manufacturer, sd_info.blocks >> 11, sd_info.bus_width,
            sd_info.clock_hz / 1000, sd_info.base_clock_hz / 1000000, (timer_us() - t0) / 1000);

    partition_scan(disk_reader, sd, sd->nblocks, &storage.parts);
    int grown = card_grow(sd);              /* a new card: its volume takes up all of it */
    if (grown > 0) {
        kprintf("sd: the volume now fills the card: %d MB more\n", grown);
        partition_scan(disk_reader, sd, sd->nblocks, &storage.parts);
    } else if (grown < 0) {
        kprintf("sd: the volume couldn't be made larger (error %d)\n", grown);
    }
    kprintf("sd: partition map: %s, %d partition(s)\n",
            part_scheme_name(storage.parts.scheme), storage.parts.n);
    struct blockdev *scratch = NULL;
    for (int i = 0; i < storage.parts.n; i++) {
        struct part_info *p = &storage.parts.p[i];
        char name[16];
        ksnprintf(name, sizeof name, "sd0p%d", i + 1);
        struct blockdev *pd = blockdev_partition(sd, name, p->first, p->count);
        kprintf("  %s: %-20s %-8s %6lu MB  %s%s%s\n", name, p->type, fs_kind_name(p->fs),
                p->count >> 11, p->label[0] ? "\"" : "", p->label, p->label[0] ? "\"" : "");
        if (p->fs == FS_SCRATCH && pd)
            scratch = pd;
        if (p->fs == FS_FAT32 && pd) {
            int v = vfs_mount_fat(pd);
            if (v < 0)
                kprintf("vfs: %s: not mounted (%s)\n", name, vfs_strerror(v));
        }
    }
    /* HFS partitions after the FAT ones: volume 0 stays the boot volume */
    for (int i = 0; i < storage.parts.n; i++) {
        struct part_info *p = &storage.parts.p[i];
        if (p->fs != FS_HFS && p->fs != FS_HFSPLUS)
            continue;
        char name[16];
        ksnprintf(name, sizeof name, "sd0p%d", i + 1);
        struct blockdev *pd = blockdev_partition(sd, name, p->first, p->count);
        int v = pd ? vfs_mount_hfs(pd, NULL) : E_NOMEM;
        if (v < 0)
            kprintf("vfs: %s: not mounted (%s)\n", name, vfs_strerror(v));
    }

    const char *msg = test_reads(sd);
    if (!msg && scratch) {
        msg = test_scratch(scratch);
        storage.scratch_tested = true;
    }
    storage.selftest_ok = msg == NULL;
    storage.selftest_msg = msg ? msg : (scratch ? "read + scratch write OK" : "read OK (card not written)");
    kprintf("sd: self-test %s: %s\n", msg ? "FAILED" : "passed", storage.selftest_msg);

    storage.read_kbps = benchmark(sd);
    kprintf("sd: sequential read %u KB/s\n", storage.read_kbps);

    if (vfs_volume_count())
        settings_load();
    clock_load();
    storage.state = STORAGE_READY;
    event_post(EV_DISK, 0);
}

void storage_start(void)
{
    fat_set_clock(clock_dos);
    storage.state = STORAGE_PROBING;
    thread_create("storage", storage_thread, NULL, -1);
}

const char *storage_volume_name(void)
{
    if (storage.state != STORAGE_READY)
        return NULL;
    for (int i = 0; i < storage.parts.n; i++)
        if (storage.parts.p[i].label[0])
            return storage.parts.p[i].label;
    return NULL;
}

/* ---- removable disks (R4) ---------------------------------------------------------- */
/* Mount what is on a disk: its FAT32 partitions, then HFS ones; or, with
 * no partition map (most USB sticks have one, some floppy-style ones
 * don't), the whole disk. */
static int mount_volumes(struct blockdev *disk, const char *prefix)
{
    struct part_table *t = kmalloc(sizeof *t);
    if (!t)
        return 0;
    partition_scan(disk_reader, disk, disk->nblocks, t);
    kprintf("%s: partition map: %s, %d partition(s)\n", disk->name, part_scheme_name(t->scheme), t->n);
    int n = 0;
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < t->n; i++) {
            struct part_info *p = &t->p[i];
            bool fat = p->fs == FS_FAT32, hfs = p->fs == FS_HFS || p->fs == FS_HFSPLUS;
            if (pass == 0 ? !fat : !hfs)
                continue;
            char name[16];
            ksnprintf(name, sizeof name, "%s%sp%d", disk->name, prefix, i + 1);
            struct blockdev *pd = blockdev_partition(disk, name, p->first, p->count);
            int v = !pd ? E_NOMEM : fat ? vfs_mount_fat(pd) : vfs_mount_hfs(pd, NULL);
            if (v < 0)
                kprintf("vfs: %s: not mounted (%s)\n", name, vfs_strerror(v));
            else
                n++;
        }
    if (!n) {
        int v = vfs_mount_fat(disk);
        if (v == E_BADFS)
            v = vfs_mount_hfs(disk, NULL);
        if (v >= 0)
            n++;
        else
            kprintf("%s: no volume Ninefold can read (%s)\n", disk->name, vfs_strerror(v));
    }
    kfree(t);
    return n;
}

static void usb_mount_thread(void *arg)
{
    struct blockdev *disk = arg;
    /* The SD card first: its first volume is the boot volume, volume 0. */
    while (storage.state == STORAGE_PROBING)
        thread_sleep_ms(50);
    mount_volumes(disk, "");
    disk->mounting--;
    event_post(EV_DISK, 0);
}

/* From the USB thread, with the USB lock held: no I/O here. */
void storage_usb_attach(struct blockdev *disk)
{
    if (blockdev_register(disk) < 0) {
        kprintf("%s: too many disks\n", disk->name);
        return;
    }
    disk->mounting++;
    if (!thread_create("usbdisk", usb_mount_thread, disk, -1)) {
        disk->mounting--;
        kprintf("%s: cannot create a thread to mount it\n", disk->name);
    }
}

void storage_usb_detach(struct blockdev *disk)
{
    (void)disk;                         /* already marked gone; storage_reap does the rest */
    event_post(EV_DISK, 0);
}

static bool registered(struct blockdev *d)
{
    for (int i = 0; i < blockdev_count(); i++)
        if (blockdev_get(i) == d)
            return true;
    return false;
}

void storage_reap(void)
{
    for (int i = 0; i < blockdev_count(); i++) {
        struct blockdev *d = blockdev_get(i);
        if (!d || d->parent || !d->removable || !d->gone || d->mounting)
            continue;
        int n = vfs_unmount_disk(d, true);
        kprintf("%s: removed; %d volume(s) unmounted\n", d->name, n < 0 ? 0 : n);
        if (n >= 0) {
            blockdev_unregister(d);
            if (d->release)
                d->release(d);
            i = -1;                     /* the registry changed */
        }
    }
}

enum disk_kind storage_disk_kind(int vol)
{
    struct vfs_volume *v = vfs_volume(vol);
    if (!v)
        return DISK_SD;
    if (v->image[0])
        return DISK_IMAGE;
    return vfs_volume_disk(v)->removable ? DISK_USB : DISK_SD;
}

int storage_eject(int vol)
{
    struct vfs_volume *v = vfs_volume(vol);
    if (!v)
        return E_INVAL;
    struct blockdev *disk = vfs_volume_disk(v);
    enum disk_kind k = storage_disk_kind(vol);
    if (k == DISK_SD)
        return E_INVAL;
    if (disk->mounting)
        return E_BUSY;
    int n = vfs_unmount_disk(disk, false);
    if (n < 0)
        return n;
    if (k == DISK_USB && registered(disk)) {
        disk->ejected = true;
        if (disk->eject)
            disk->eject(disk);
        kprintf("%s: put away; it can be pulled out\n", disk->name);
    }
    return n;
}
