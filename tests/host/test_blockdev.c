/* Host test for src/kernel/blockdev.c: the block cache against a plain
 * model, a FAT volume's life on a card of an odd size with the cache in
 * between, and disks that fail or are pulled out. */
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "blockdev.h"
#include "fat.h"

#define CHECK(c) do { if (!(c)) { printf("blockdev: line %d: %s\n", __LINE__, #c); exit(1); } } while (0)
enum { N = 80003 };
static uint8_t *disk, *model;
static int fail_at = -1, asked;
static pthread_mutex_t big[4];

void *kmalloc(size_t n) { return malloc(n); }
void *kzalloc(size_t n) { return calloc(1, n); }
void kfree(void *p) { free(p); }
void spin_lock(spinlock_t *l) { (void)l; }
void spin_unlock(spinlock_t *l) { (void)l; }
int ksnprintf(char *b, size_t n, const char *f, ...) { va_list a; va_start(a, f); int r = vsnprintf(b, n, f, a); va_end(a); return r; }
static pthread_mutex_t *real(mutex_t *m)        /* each lock a true one, found by its address */
{
    static mutex_t *who[4];
    static pthread_mutex_t find = PTHREAD_MUTEX_INITIALIZER;
    pthread_mutex_lock(&find);
    int i = 0;
    while (who[i] && who[i] != m)
        CHECK(++i < 4);
    who[i] = m;
    pthread_mutex_unlock(&find);
    return &big[i];
}
void mutex_lock(mutex_t *m) { pthread_mutex_lock(real(m)); }
void mutex_unlock(mutex_t *m) { pthread_mutex_unlock(real(m)); }

static int d_read(struct blockdev *d, uint64_t lba, uint32_t n, void *b)
{
    (void)d;
    asked++;
    CHECK(lba + n <= N);
    if (fail_at >= (int)lba && fail_at < (int)(lba + n))
        return E_IO;
    memcpy(b, disk + lba * 512, n * 512ul);
    return 0;
}
static int d_write(struct blockdev *d, uint64_t lba, uint32_t n, const void *b)
{
    (void)d;
    CHECK(lba + n <= N);
    for (uint32_t i = 0; i < n; i++) {
        if (fail_at == (int)(lba + i))
            return E_IO;                /* what came before it is written */
        memcpy(disk + (lba + i) * 512, (const uint8_t *)b + i * 512ul, 512);
    }
    return 0;
}
static struct blockdev sd = { .name = "sd0", .nblocks = N, .writable = true, .read = d_read, .write = d_write };

static void *writer(void *arg)          /* each block whole of one number, which only grows */
{
    (void)arg;
    static uint8_t b[512 * 3];
    for (int k = 1; k < 250; k++)
        for (uint32_t l = 60000; l < 60100; l += 3) {
            memset(b, k, sizeof b);
            CHECK(!blk_write(&sd, l, 3, b));
        }
    return NULL;
}

int main(int argc, char **argv)
{
    pthread_mutexattr_t rec;
    pthread_mutexattr_init(&rec);
    for (int i = 0; i < 4; i++)
        pthread_mutex_init(&big[i], &rec);
    disk = calloc(N, 512), model = calloc(N, 512);
    srand(5);
    for (int i = 0; i < N * 512; i++)
        disk[i] = model[i] = (uint8_t)rand();
    struct blockdev *p = blockdev_partition(&sd, "sd0p1", 1003, N - 1003);
    CHECK(p && !blockdev_partition(&sd, "x", 5, N));
    p->writable = true;
    static uint8_t b[512 * 40], c[512 * 40];
    /* the same places over and over, those in one another's way, and the disk's end */
    for (int k = 0; k < 400000; k++) {
        struct blockdev *d = rand() % 2 ? &sd : p;
        uint32_t n = rand() % 4 ? 1 : 1 + (uint32_t)rand() % 40, where = (uint32_t)rand() % 4;
        uint64_t l = where == 0 ? (uint64_t)(rand() % 300) : where == 1 ? (uint64_t)(rand() % 17) * 1024 + (uint64_t)(rand() % 9)
                   : where == 2 ? d->nblocks - 1 - (uint64_t)(rand() % 50) : (uint64_t)rand() % d->nblocks;
        uint64_t at = l + (d == p ? 1003 : 0);
        if (l + n > d->nblocks) {
            CHECK(blk_read(d, l, n, b) == E_RANGE && blk_write(d, l, n, b) == E_RANGE);
            continue;
        }
        if (rand() % 3) {
            CHECK(!blk_read(d, l, n, b) && !memcmp(b, model + at * 512, n * 512ul));
        } else if (rand() % 12) {
            for (uint32_t i = 0; i < n * 512; i += 64)
                b[i] = (uint8_t)rand();
            CHECK(!blk_write(d, l, n, b));
            memcpy(model + at * 512, b, n * 512ul);
        } else {                        /* it fails half way: what is then there is what is read */
            fail_at = (int)(at + (uint32_t)rand() % n);
            memset(c, k, n * 512ul);
            CHECK(blk_write(d, l, n, c) == E_IO);
            fail_at = -1;
            for (uint32_t i = 0; i < n; i++)
                memcpy(model + (at + i) * 512, disk + (at + i) * 512, 512);
        }
    }
    CHECK(!memcmp(model, disk, N * 512ul));
    CHECK(blk_read(&sd, N, 1, b) == E_RANGE && blk_read(&sd, N + 5ull, 1, b) == E_RANGE);
    /* eight for the price of one; a bad block spoils only itself */
    bcache_forget(&sd);
    asked = 0;
    for (int i = 0; i < 64; i++)
        CHECK(!blk_read(&sd, 2048 + (uint64_t)i, 1, b) && !memcmp(b, model + (2048 + i) * 512, 512));
    CHECK(asked == 8);
    fail_at = 4099;
    for (int i = 0; i < 8; i++)
        CHECK(blk_read(&sd, 4096 + (uint64_t)i, 1, b) == (i == 3 ? E_IO : 0) && (i == 3 || !memcmp(b, model + (4096 + i) * 512, 512)));
    fail_at = -1;
    sd.gone = true;
    bcache_forget(&sd);
    CHECK(blk_read(&sd, 2048, 1, b) == E_NODEV && blk_write(&sd, 2048, 1, b) == E_NODEV);
    sd.gone = false;
    p->writable = false;
    CHECK(blk_write(p, 0, 1, b) == E_RDONLY);
    /* one writes while another reads: never anything older than what was there before */
    memset(disk + 60000 * 512, 0, 102 * 512);
    bcache_forget(&sd);
    pthread_t t;
    pthread_create(&t, NULL, writer, NULL);
    static uint8_t seen[100];
    for (int k = 0; k < 60000; k++) {
        int i = rand() % 99;
        CHECK(!blk_read(&sd, 60000 + (uint64_t)i, 1, b));
        CHECK(b[0] >= seen[i] && b[0] == b[511]);
        seen[i] = b[0];
    }
    pthread_join(t, NULL);
    for (int i = 0; i < 99; i++)
        CHECK(!blk_read(&sd, 60000 + (uint64_t)i, 1, b) && b[0] == 249);

    /* a FAT volume through it, its files written and taken away at random;
     * the image is left for fsck.fat */
    if (argc > 1) {
        FILE *f = fopen(argv[1], "r+b");
        static uint8_t *v;
        CHECK(f);
        fseek(f, 0, SEEK_END);
        size_t len = (size_t)ftell(f);
        rewind(f);
        v = malloc(len);
        CHECK(fread(v, 1, len, f) == len);
        free(disk);
        CHECK(len <= N * 512ul * 2);
        disk = calloc(N, 512);
        uint32_t blocks = (uint32_t)MIN(len / 512, (size_t)N);
        CHECK(blocks == len / 512);
        memcpy(disk, v, len);
        bcache_forget(&sd);
        sd.nblocks = blocks;
        struct fat_vol *vol;
        CHECK(!fat_mount(&sd, &vol));
        fat_set_writable(vol, true);
        enum { FILES = 24, MOST = 300000 };
        static uint8_t *is[FILES];
        static uint32_t size[FILES];
        static bool there[FILES];
        int64_t before = fat_free_bytes(vol);
        static uint8_t w[MOST], r[MOST * 3];
        int err;
        char name[40];
        for (int k = 0; k < 3000; k++) {
            int i = rand() % FILES, what = rand() % 10;
            snprintf(name, sizeof name, "/A file of some length %d.bin", i);
            if (!is[i])
                is[i] = malloc(MOST * 3);
            if (what == 0) {
                CHECK(fat_unlink(vol, name) == (there[i] ? 0 : E_NOENT));
                size[i] = 0, there[i] = false;
                continue;
            }
            struct fat_file *h = fat_open(vol, name, FAT_O_WRITE | FAT_O_CREATE | (what == 1 ? FAT_O_TRUNC : 0), &err);
            CHECK(h);
            there[i] = true;
            if (what == 1)
                size[i] = 0;
            uint32_t at = rand() % 2 ? size[i] : (uint32_t)rand() % (size[i] + 1), n = (uint32_t)rand() % (rand() % 3 ? 3000 : MOST);
            n = MIN(n, MOST * 3 - at);
            for (uint32_t j = 0; j < n; j += 1 + n / 50)
                w[j] = (uint8_t)rand();
            CHECK(!fat_seek(h, at));
            int got = fat_write(h, w, n);
            CHECK(got == (int)n || got == E_NOSPC || (got >= 0 && fat_free_bytes(vol) < 1024));
            fat_close(h);
            if (got > 0) {
                memcpy(is[i] + at, w, (size_t)got);
                size[i] = MAX(size[i], at + (uint32_t)got);
            }
            i = rand() % FILES;
            if (is[i] && size[i]) {
                snprintf(name, sizeof name, "/A file of some length %d.bin", i);
                CHECK((h = fat_open(vol, name, FAT_O_READ, &err)) && fat_size(h) == size[i]);
                CHECK(fat_read(h, r, size[i]) == (int)size[i] && !memcmp(r, is[i], size[i]));
                fat_close(h);
            }
        }
        for (int i = 0; i < FILES; i += 2) {
            snprintf(name, sizeof name, "/A file of some length %d.bin", i);
            fat_unlink(vol, name);
        }
        CHECK(fat_free_bytes(vol) <= before);
        rewind(f);
        CHECK(fwrite(disk, 1, len, f) == len);
        fclose(f);
    }
    puts("blockdev: the cache agrees with the disk, whatever happens to it");
    return 0;
}
