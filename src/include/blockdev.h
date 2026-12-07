#pragma once
#include "types.h"
#include "mutex.h"

#define BLOCK_SIZE 512
#define MAX_BLOCKDEVS 8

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
};

/* Errors: negative return values. */
#define E_IO      (-5)
#define E_RANGE   (-34)
#define E_TIMEOUT (-110)
#define E_NOMEDIUM (-123)
#define E_RDONLY  (-30)

int  blockdev_register(struct blockdev *d);
struct blockdev *blockdev_get(int i);
int  blockdev_count(void);

/* Cached access. Single blocks go through a 256-entry LRU cache
 * (write-through); larger requests go straight to the device. */
int blk_read(struct blockdev *d, uint64_t lba, uint32_t count, void *buf);
int blk_write(struct blockdev *d, uint64_t lba, uint32_t count, const void *buf);

/* Create a partition device covering [first, first+count) of `disk`. */
struct blockdev *blockdev_partition(struct blockdev *disk, const char *name,
                                    uint64_t first, uint64_t count);

void bcache_stats(uint64_t *hits, uint64_t *misses);
