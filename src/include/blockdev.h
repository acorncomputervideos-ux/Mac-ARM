#pragma once
#include "types.h"
#include "mutex.h"
#include "errors.h"

#define BLOCK_SIZE 512
#define MAX_BLOCKDEVS 16

struct blockdev {
    char name[16];
    uint64_t nblocks;                    /* 512-byte blocks */
    bool writable;
    int (*read)(struct blockdev *d, uint64_t lba, uint32_t count, void *buf);
    int (*write)(struct blockdev *d, uint64_t lba, uint32_t count, const void *buf);
    void *priv;
    struct blockdev *parent;             /* partitions: the whole disk */
    uint64_t offset;                     /* partitions: first LBA on parent */
    mutex_t lock;
    /* Removable disks (USB): */
    bool removable;
    volatile bool gone;                  /* unplugged: all I/O fails with E_NODEV */
    bool ejected;                        /* put away by the user; still plugged in */
    volatile int mounting;               /* a thread is mounting its volumes */
    void (*eject)(struct blockdev *d);   /* flush and stop, before it is pulled out */
    void (*release)(struct blockdev *d); /* free it: unplugged and nothing uses it */
};


int  blockdev_register(struct blockdev *d);
void blockdev_unregister(struct blockdev *d);
/* The whole disk a device is on (itself if it is not a partition). */
struct blockdev *blockdev_root(struct blockdev *d);
struct blockdev *blockdev_get(int i);
int  blockdev_count(void);

/* Cached access. Single blocks go through a 2 MB cache
 * (write-through, eight blocks read at a time); larger requests go straight to the device. */
int blk_read(struct blockdev *d, uint64_t lba, uint32_t count, void *buf);
int blk_write(struct blockdev *d, uint64_t lba, uint32_t count, const void *buf);

/* Create a partition device covering [first, first+count) of `disk`. */
struct blockdev *blockdev_partition(struct blockdev *disk, const char *name,
                                    uint64_t first, uint64_t count);

/* Since the start: requests to the disks, and the blocks they moved. */
void blk_work(uint64_t *requests, uint64_t *blocks);
void bcache_stats(uint64_t *hits, uint64_t *misses);
/* Drop a whole disk's cached blocks (before freeing the device). */
void bcache_forget(struct blockdev *disk);
