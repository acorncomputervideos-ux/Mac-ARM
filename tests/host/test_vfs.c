/* Host test of the VFS (original code): Mac files on FAT32 (AppleDouble,
 * MacBinary) and disk images, on the volume mk_mac_tests.py makes.
 *
 *     test_vfs DIR        (DIR/fat.img)
 *
 * Links the real vfs.c, fat.c, hfs.c, partition.c, macfile.c and
 * macroman.c; the block layer and kernel services are shims. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "vfs.h"
#include "macfile.h"
#include "fat.h"

/* ---- shims ---- */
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
struct blockdev *blockdev_partition(struct blockdev *disk, const char *name, uint64_t first, uint64_t count)
{
    struct blockdev *p = calloc(1, sizeof *p);
    snprintf(p->name, sizeof p->name, "%s", name);
    p->nblocks = count;
    p->parent = disk;
    p->offset = first;
    return p;
}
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

static int fails;
#define CHECK(c) do { if (!(c)) { printf("  FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
#define FOURCC(s) ((uint32_t)(s)[0] << 24 | (uint32_t)(s)[1] << 16 | (uint32_t)(s)[2] << 8 | (uint32_t)(s)[3])

static uint8_t pat(int i, int seed) { return (uint8_t)((i * 7 + i / 251 + seed) & 0xff); }
static bool is_pattern(const uint8_t *b, int n, int seed)
{
    for (int i = 0; i < n; i++)
        if (b[i] != pat(i, seed)) return false;
    return true;
}

/* ---- listing ---- */
#define MAXE 64
static struct vfs_dirent ents[MAXE];
static int nents;
static int collect(void *ctx, const struct vfs_dirent *e)
{
    (void)ctx;
    if (nents < MAXE) ents[nents++] = *e;
    return 0;
}
static struct vfs_dirent *find(const char *name)
{
    for (int i = 0; i < nents; i++)
        if (!strcmp(ents[i].name, name)) return &ents[i];
    return NULL;
}

/* Read a whole fork; returns its length or a negative error. */
static int read_fork(const char *path, enum vfs_fork fork, uint8_t *buf, int cap)
{
    int err;
    struct vfs_file *f = vfs_open(path, fork, &err);
    if (!f) return err;
    int n = vfs_read(f, buf, (uint32_t)cap);
    int extra = vfs_read(f, buf + (n > 0 ? n : 0), 1);     /* nothing after the end */
    if ((uint64_t)n != vfs_size(f) || extra != 0) n = -999;
    vfs_close(f);
    return n;
}

static void test_fat_mac(void)
{
    printf("Mac files on FAT32:\n");
    nents = 0;
    CHECK(vfs_list("/MACFILES", collect, NULL) == 0);
    struct vfs_dirent *e;

    for (int i = 0; i < nents; i++)            /* every "._" file is hidden */
        if (ents[i].name[0] == '.' && ents[i].name[1] == '_')
            CHECK(ents[i].hidden);

    e = find("Read Me");                       /* AppleDouble, macOS layout */
    CHECK(e && e->wrap == VFS_APPLEDOUBLE && e->type == FOURCC("TEXT") && e->creator == FOURCC("ttxt") &&
          e->size == 30 && e->rsrc_size == 4000 && !e->hidden);
    e = find("Plain App");                     /* plain layout */
    CHECK(e && e->wrap == VFS_APPLEDOUBLE && e->type == FOURCC("APPL") && e->rsrc_size == 5000 && e->size == 100);
    e = find("Hidden File");
    CHECK(e && e->hidden && e->wrap == VFS_APPLEDOUBLE);
    e = find("Packed.bin");                    /* MacBinary II */
    CHECK(e && e->wrap == VFS_MACBINARY && e->type == FOURCC("PACK") && e->creator == FOURCC("MBII") &&
          e->size == 250 && e->rsrc_size == 308);
    e = find("Three.bin");                     /* III */
    CHECK(e && e->wrap == VFS_MACBINARY && e->type == FOURCC("THRE") && e->size == 300 && e->rsrc_size == 20);
    e = find("One.bin");                       /* I */
    CHECK(e && e->wrap == VFS_MACBINARY && e->type == FOURCC("ONE ") && e->size == 129 && e->rsrc_size == 1);
    e = find("Classic.bin");                   /* written by hfsutils */
    if (e) CHECK(e->wrap == VFS_MACBINARY && e->type == FOURCC("APPL") && e->creator == FOURCC("CLAP") &&
                 e->size == 300 && e->rsrc_size == 3000);
    else printf("  (no Classic.bin: hfsutils was missing)\n");
    e = find("Unar Note");                     /* AppleDouble written by unar */
    if (e) CHECK(e->wrap == VFS_APPLEDOUBLE && e->type == FOURCC("TEXT") && e->creator == FOURCC("ttxt") &&
                 e->rsrc_size == 1024);
    else printf("  (no Unar Note: unar was missing)\n");
    e = find("firmware.bin");
    CHECK(e && e->wrap == VFS_PLAIN && e->size == 5000 && !e->type);
    e = find("Broken");
    CHECK(e && e->wrap == VFS_PLAIN && e->size == 7);
    e = find("Lonely");
    CHECK(e && e->wrap == VFS_PLAIN && !e->rsrc_size);
    e = find("Folder");
    CHECK(e && e->dir && e->wrap == VFS_PLAIN);

    /* stat agrees with the listing */
    struct vfs_dirent s;
    CHECK(vfs_stat("/MACFILES/read me", &s) == 0 && s.wrap == VFS_APPLEDOUBLE && s.rsrc_size == 4000);
    CHECK(vfs_stat("/MACFILES/Packed.bin", &s) == 0 && s.wrap == VFS_MACBINARY && s.size == 250);
    CHECK(vfs_stat("/MACFILES/firmware.bin", &s) == 0 && s.wrap == VFS_PLAIN && s.size == 5000);
    CHECK(vfs_stat("/MACFILES/Folder/Inside", &s) == 0 && s.wrap == VFS_PLAIN);

    /* forks */
    static uint8_t b[8192];
    CHECK(read_fork("/MACFILES/Read Me", VFS_RSRC, b, sizeof b) == 4000 && is_pattern(b, 4000, 11));
    CHECK(read_fork("/MACFILES/Read Me", VFS_DATA, b, sizeof b) == 30 && !memcmp(b, "Hello", 5));
    CHECK(read_fork("/MACFILES/Plain App", VFS_RSRC, b, sizeof b) == 5000 && is_pattern(b, 5000, 13));
    CHECK(read_fork("/MACFILES/Packed.bin", VFS_DATA, b, sizeof b) == 250 && is_pattern(b, 250, 14));
    CHECK(read_fork("/MACFILES/Packed.bin", VFS_RSRC, b, sizeof b) == 308 && is_pattern(b, 308, 15));
    CHECK(read_fork("/MACFILES/One.bin", VFS_RSRC, b, sizeof b) == 1 && b[0] == pat(0, 19));
    CHECK(read_fork("/MACFILES/Hidden File", VFS_RSRC, b, sizeof b) == 0);
    CHECK(read_fork("/MACFILES/Lonely", VFS_RSRC, b, sizeof b) == E_NOENT);
    CHECK(read_fork("/MACFILES/firmware.bin", VFS_RSRC, b, sizeof b) == E_NOENT);
    CHECK(read_fork("/MACFILES/firmware.bin", VFS_DATA, b, sizeof b) == 5000 && b[0] == 0 && b[1] == 5);
    if (find("Classic.bin")) {
        CHECK(read_fork("/MACFILES/Classic.bin", VFS_DATA, b, sizeof b) == 300 && is_pattern(b, 300, 4));
        CHECK(read_fork("/MACFILES/Classic.bin", VFS_RSRC, b, sizeof b) == 3000 && is_pattern(b, 3000, 5));
    }
    if (find("Unar Note")) {
        CHECK(read_fork("/MACFILES/Unar Note", VFS_RSRC, b, sizeof b) == 1024);
        int ok = 1;
        for (int i = 0; i < 1024; i++) ok &= b[i] == pat(i, 6);
        CHECK(ok);
    }

    /* seeking inside a fork */
    int err;
    struct vfs_file *f = vfs_open("/MACFILES/Plain App", VFS_RSRC, &err);
    CHECK(f && vfs_size(f) == 5000);
    if (f) {
        CHECK(vfs_seek(f, 4990) == 0 && vfs_read(f, b, 100) == 10 && b[0] == pat(4990, 13));
        CHECK(vfs_seek(f, 5000) == 0 && vfs_read(f, b, 1) == 0);
        CHECK(vfs_seek(f, 5001) == E_INVAL);
        vfs_close(f);
    }

    /* whole-file reads see the data fork */
    void *buf;
    uint32_t len;
    CHECK(vfs_read_file("/MACFILES/Three.bin", &buf, &len, 1 << 20) == 0 && len == 300 && is_pattern(buf, 300, 16));
    free(buf);

    /* deleting a file deletes its AppleDouble file */
    CHECK(vfs_unlink("/MACFILES/Plain App") == 0);
    CHECK(vfs_stat("/MACFILES/Plain App", &s) == E_NOENT);
    CHECK(vfs_stat("/MACFILES/._Plain App", &s) == E_NOENT);
    CHECK(vfs_stat("/MACFILES/._Read Me", &s) == 0);
}

static void test_images(void)
{
    printf("disk images:\n");
    struct vfs_dirent s;
    if (vfs_stat("/MACFILES/Images/HFSPlus.img", &s)) {
        printf("  (no images: skipped)\n");
        return;
    }
    int a = vfs_mount_image("/MACFILES/Images/HFSPlus.img");
    int b = vfs_mount_image("/MACFILES/Images/Classic.image");
    int c = vfs_mount_image("/MACFILES/Images/Partitioned.img");
    CHECK(a > 0 && b > 0 && c > 0 && a != b && b != c);
    CHECK(vfs_mount_image("/MACFILES/Images/HFSPlus.img") == a);          /* not twice */
    CHECK(vfs_mount_image("/MACFILES/Read Me") == E_BADFS);
    if (a > 0) CHECK(!strcmp(vfs_volume(a)->name, "Ninefold HD") && vfs_volume(a)->kind == VFS_HFS);
    if (b > 0) CHECK(!strcmp(vfs_volume(b)->name, "Classic Disk") && !strcmp(vfs_format_name(vfs_volume(b)), "HFS"));
    if (c > 0) CHECK(!strcmp(vfs_volume(c)->name, "Case Sensitive"));

    /* forks on an HFS volume inside an image on FAT */
    static uint8_t buf[20000];
    CHECK(read_fork("/Ninefold HD/Apps/Tiny App", VFS_RSRC, buf, sizeof buf) == 20000 && is_pattern(buf, 20000, 3));
    CHECK(vfs_stat("/Classic Disk/Stuff/Classic App", &s) == 0 && s.type == FOURCC("APPL") && s.rsrc_size == 3000);
    CHECK(read_fork("/Classic Disk/Stuff/Classic App", VFS_RSRC, buf, sizeof buf) == 3000 && is_pattern(buf, 3000, 5));
    CHECK(vfs_stat("/Case Sensitive/README", &s) == 0 && vfs_stat("/Case Sensitive/Readme", &s) == E_NOENT);
    nents = 0;
    CHECK(vfs_list("/Ninefold HD/Many", collect, NULL) == 0 && nents == MAXE);   /* stopping is not an error */
    CHECK(vfs_mkdir("/Ninefold HD/New") == E_RDONLY && vfs_unlink("/Ninefold HD/Read Me") == E_RDONLY);
}

/* ---- the parsers on damaged input: never outside the file ---- */
struct membuf { const uint8_t *p; uint64_t n; };
static int mem_rd(void *ctx, uint64_t off, void *buf, uint32_t n)
{
    struct membuf *m = ctx;
    if (off > m->n || n > m->n - off) return E_IO;
    memcpy(buf, m->p + off, n);
    return 0;
}

static void fuzz_one(const char *path, bool ad, int rounds)
{
    void *orig;
    uint32_t len;
    if (vfs_read_file(path, &orig, &len, 1 << 20)) { CHECK(0); return; }
    /* the raw file: MacBinary files are read whole, not unpacked */
    struct vfs_volume *v;
    const char *rel;
    vfs_resolve(path, &v, &rel);
    uint8_t *b = malloc(len + 1);
    int accepted = 0;
    srand(7);
    for (int r = 0; r < rounds; r++) {
        memcpy(b, orig, len);
        int hits = 1 + rand() % 4;
        for (int k = 0; k < hits; k++) {
            uint32_t at = (uint32_t)(rand() % (len < 200 ? len : 200));      /* the headers */
            b[at] = (uint8_t)(rand() % 3 == 0 ? 0xff : rand());
        }
        uint64_t size = r % 7 == 0 ? (uint64_t)(rand() % (len + 1)) : len;   /* sometimes truncated */
        struct membuf m = { b, size };
        struct mac_info mi;
        int e = ad ? mf_apple_double(mem_rd, &m, size, &mi) : mf_macbinary(mem_rd, &m, size, &mi);
        if (e == 0) {
            accepted++;
            CHECK(mi.rsrc_off + mi.rsrc_len <= size);
            CHECK(!mi.has_data || mi.data_off + mi.data_len <= size);
            CHECK(memchr(mi.name, 0, sizeof mi.name) != NULL);
        } else {
            CHECK(e == E_BADFS);
        }
    }
    printf("  %s: %d damaged copies, %d still accepted, all within the file\n", path, rounds, accepted);
    free(b);
    free(orig);
}

static void test_fuzz(void)
{
    printf("fuzz:\n");
    fuzz_one("/MACFILES/._Read Me", true, 3000);
    fuzz_one("/MACFILES/._Hidden File", true, 3000);
    /* MacBinary: read the raw bytes through the image-free FAT path */
    static const char *const mb[] = { "/MACFILES/Packed.bin", "/MACFILES/One.bin", "/MACFILES/Three.bin" };
    for (int i = 0; i < 3; i++) {
        struct vfs_volume *v;
        const char *rel;
        vfs_resolve(mb[i], &v, &rel);
        int err;
        struct fat_file *f = fat_open(v->fat, rel, FAT_O_READ, &err);
        if (!f) { CHECK(0); continue; }
        uint32_t n = fat_size(f);
        uint8_t *raw = malloc(n), *b = malloc(n);
        CHECK(fat_read(f, raw, n) == (int)n);
        fat_close(f);
        int accepted = 0;
        srand(11 + i);
        for (int r = 0; r < 3000; r++) {
            memcpy(b, raw, n);
            for (int k = 0; k < 1 + rand() % 3; k++)
                b[rand() % 128] = (uint8_t)rand();
            uint64_t size = r % 5 == 0 ? (uint64_t)(rand() % (n + 1)) : n;
            struct membuf m = { b, size };
            struct mac_info mi;
            int e = mf_macbinary(mem_rd, &m, size, &mi);
            if (!e) {
                accepted++;
                CHECK(mi.data_off + mi.data_len <= size && mi.rsrc_off + mi.rsrc_len <= size);
                CHECK(mi.version >= 1 && mi.version <= 3);
            } else {
                CHECK(e == E_BADFS);
            }
        }
        printf("  %s: 3000 damaged copies, %d still accepted, all within the file\n", mb[i], accepted);
        free(raw);
        free(b);
    }
    /* MacBinary I is accepted only with its exact layout: plain files are not */
    for (int r = 0; r < 2000; r++) {
        uint8_t b[1024];
        for (int k = 0; k < (int)sizeof b; k++) b[k] = (uint8_t)rand();
        b[0] = 0;                                       /* even when it looks a little like one */
        b[1] = (uint8_t)(1 + rand() % 63);
        b[74] = b[82] = 0;
        struct membuf m = { b, sizeof b };
        struct mac_info mi;
        CHECK(mf_macbinary(mem_rd, &m, sizeof b, &mi) == E_BADFS);
    }
}

int main(int argc, char **argv)
{
    if (argc != 2) { fprintf(stderr, "usage: test_vfs DIR\n"); return 2; }
    char p[512];
    snprintf(p, sizeof p, "%s/fat.img", argv[1]);
    FILE *fp = fopen(p, "rb");
    if (!fp) { printf("vfs: no %s (mkfs.fat or mtools missing): skipped\n", p); return 0; }
    fseek(fp, 0, SEEK_END);
    img_len = (size_t)ftell(fp);
    fseek(fp, 0, SEEK_SET);
    img = malloc(img_len);
    if (fread(img, 1, img_len, fp) != img_len) return 1;
    fclose(fp);
    static struct blockdev dev = { .name = "mem", .read = mem_read, .write = mem_write, .writable = true };
    dev.nblocks = img_len / 512;
    CHECK(vfs_mount_fat(&dev) == 0);
    CHECK(vfs_volume(0)->writable);
    test_fat_mac();
    test_images();
    test_fuzz();
    if (fails) { printf("vfs: %d check(s) FAILED\n", fails); return 1; }
    printf("vfs: all checks passed\n");
    return 0;
}
