/* Host unit test for src/kernel/fat.c.
 *
 *   test_fat volume.img
 *
 * volume.img is a bare FAT32 volume (no partition table), such as one made
 * with tools/mksdimg.py --sample and cut out with dd. The test reads the
 * sample files, then writes, appends, truncates, creates folders and
 * deletes - the Makefile afterwards runs fsck.fat and mtools on the
 * result to check that other systems agree with what we wrote. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "fat.h"

/* ---- shims for the kernel services fat.c uses ---- */
static FILE *img;
static int nwrites;
int blk_read(struct blockdev *d, uint64_t lba, uint32_t count, void *buf)
{
    if (lba + count > d->nblocks) return E_RANGE;
    fseek(img, (long)(lba * 512), SEEK_SET);
    return fread(buf, 512, count, img) == count ? 0 : E_IO;
}
int blk_write(struct blockdev *d, uint64_t lba, uint32_t count, const void *buf)
{
    if (!d->writable) return E_RDONLY;
    nwrites++;
    if (lba + count > d->nblocks) return E_RANGE;
    fseek(img, (long)(lba * 512), SEEK_SET);
    return fwrite(buf, 512, count, img) == count ? 0 : E_IO;
}
void mutex_lock(mutex_t *m) { if (m->locked) { puts("FAIL: recursive lock"); exit(1); } m->locked = true; }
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

static int print_ent(void *ctx, const struct fat_dirent *e)
{
    int *n = ctx;
    (*n)++;
    printf("    %-12s %c %7u  %s\n", e->short_name, (e->attr & FAT_ATTR_DIR) ? 'd' : '-', e->size, e->name);
    return 0;
}

static int list(struct fat_vol *v, const char *path)
{
    int n = 0;
    printf("  %s:\n", path);
    int r = fat_list(v, path, print_ent, &n);
    return r ? r : n;
}

static char *slurp(struct fat_vol *v, const char *path, uint32_t *len)
{
    int err;
    struct fat_file *f = fat_open(v, path, FAT_O_READ, &err);
    if (!f) return NULL;
    uint32_t n = fat_size(f);
    char *b = malloc(n + 1);
    int r = fat_read(f, b, n);
    fat_close(f);
    if (r != (int)n) { free(b); return NULL; }
    b[n] = 0;
    if (len) *len = n;
    return b;
}

int main(int argc, char **argv)
{
    if (argc < 2) { puts("usage: test_fat volume.img"); return 2; }
    img = fopen(argv[1], "r+b");
    if (!img) { perror(argv[1]); return 2; }
    fseek(img, 0, SEEK_END);
    struct blockdev dev = { .name = "img", .nblocks = (uint64_t)ftell(img) / 512 };

    struct fat_vol *v;
    int r = fat_mount(&dev, &v);
    CHECK(r == 0);
    if (r) return 1;
    printf("mounted '%s': %llu MB, %u-byte clusters, %lld KB free\n", fat_label(v),
           (unsigned long long)(fat_total_bytes(v) >> 20), fat_cluster_bytes(v),
           (long long)(fat_free_bytes(v) / 1024));
    CHECK(!strcmp(fat_label(v), "NINEBOOT"));

    /* ---- reading ---- */
    CHECK(list(v, "/") >= 3);
    CHECK(list(v, "Documents with a long name") == 3);
    uint32_t n;
    char *s = slurp(v, "/ninefold/settings.txt", &n);
    CHECK(s && strstr(s, "desktop.picture.mode = fill"));
    free(s);
    s = slurp(v, "/DOCUMENTS WITH A LONG NAME/read ME first.TXT", NULL);   /* case-insensitive */
    CHECK(s && !strcmp(s, "Long file names work in both directions.\n"));
    free(s);
    s = slurp(v, "/Documents with a long name/A rather long file name, to test LFN chains.txt", &n);
    CHECK(s && n == 5000 && s[0] == 'x' && s[4999] == 'x');
    free(s);
    s = slurp(v, "/DOCUME~1/README~1.TXT", NULL);                         /* 8.3 aliases */
    CHECK(s != NULL);
    free(s);
    struct fat_dirent d;
    CHECK(fat_stat(v, "/nope.txt", &d) == E_NOENT);
    CHECK(fat_stat(v, "/README.TXT/x", &d) == E_NOTDIR);
    CHECK(fat_stat(v, "/ninefold/desktop.bmp", &d) == 0 && d.size > 49000);
    CHECK(fat_stat(v, "/ninefold/Desktop Pictures/Ninefold.jpg", &d) == 0 && d.size > 50000);
    CHECK(list(v, "/ninefold/Desktop Pictures") == 24);   /* the collection, Porcelain, Nocturne, Flower Power and Ninefold */
    CHECK(fat_stat(v, "/Documents with a long name/Empty folder/..", &d) == 0 && (d.attr & FAT_ATTR_DIR));

    /* ---- read-only until enabled ---- */
    int err;
    CHECK(fat_open(v, "/new.txt", FAT_O_WRITE | FAT_O_CREATE, &err) == NULL && err == E_RDONLY);
    CHECK(fat_mkdir(v, "/x") == E_RDONLY);
    fat_set_writable(v, true);

    /* ---- writing ---- */
    int64_t free0 = fat_free_bytes(v);
    static char big[300000];
    for (int i = 0; i < (int)sizeof big; i++) big[i] = (char)('a' + i % 26);
    struct fat_file *f = fat_open(v, "/Written by Ninefold.txt", FAT_O_WRITE | FAT_O_CREATE, &err);
    CHECK(f != NULL);
    CHECK(fat_write(f, big, 1000) == 1000);               /* partial sectors */
    CHECK(fat_write(f, big + 1000, sizeof big - 1000) == (int)sizeof big - 1000);
    fat_close(f);
    s = slurp(v, "/written BY ninefold.TXT", &n);
    CHECK(s && n == sizeof big && !memcmp(s, big, n));
    free(s);
    CHECK(fat_free_bytes(v) < free0);

    f = fat_open(v, "/Written by Ninefold.txt", FAT_O_WRITE | FAT_O_APPEND, &err);
    CHECK(f && fat_write(f, "TAIL", 4) == 4);
    fat_close(f);
    s = slurp(v, "/Written by Ninefold.txt", &n);
    CHECK(s && n == sizeof big + 4 && !memcmp(s + sizeof big, "TAIL", 4));
    free(s);

    f = fat_open(v, "/ninefold/settings.txt", FAT_O_WRITE | FAT_O_TRUNC, &err);
    const char *ns = "desktop.color = 336699\n";
    CHECK(f && fat_write(f, ns, (uint32_t)strlen(ns)) == (int)strlen(ns));
    fat_close(f);
    s = slurp(v, "/ninefold/settings.txt", NULL);
    CHECK(s && !strcmp(s, ns));
    free(s);

    /* Overwrite in the middle */
    f = fat_open(v, "/README.TXT", FAT_O_WRITE, &err);
    CHECK(f && fat_seek(f, 3) == 0 && fat_write(f, "COME", 4) == 4);
    fat_close(f);
    s = slurp(v, "/README.TXT", NULL);
    CHECK(s && !strncmp(s, "WelCOME to", 10));
    free(s);

    /* Exact 8.3 names get no LFN; mixed case and long names get one, with
     * numeric tails kept unique. */
    f = fat_open(v, "/UPPER.TXT", FAT_O_WRITE | FAT_O_CREATE, &err); fat_close(f);
    CHECK(fat_stat(v, "/upper.txt", &d) == 0 && d.nlfn == 0);
    for (int i = 0; i < 12; i++) {
        char p[80];
        snprintf(p, sizeof p, "/Documents with a long name/Report number %d.txt", i);
        f = fat_open(v, p, FAT_O_WRITE | FAT_O_CREATE, &err);
        CHECK(f && fat_write(f, p, (uint32_t)strlen(p)) == (int)strlen(p));
        fat_close(f);
    }
    CHECK(fat_stat(v, "/Documents with a long name/Report number 11.txt", &d) == 0 && d.nlfn == 2);
    printf("    'Report number 11.txt' -> %s\n", d.short_name);
    CHECK(fat_open(v, "/bad:name", FAT_O_WRITE | FAT_O_CREATE, &err) == NULL && err == E_INVAL);

    /* Folders: create, fill past one cluster, delete. */
    CHECK(fat_mkdir(v, "/New Folder") == 0);
    CHECK(fat_mkdir(v, "/New Folder") == E_EXIST);
    CHECK(fat_mkdir(v, "/New Folder/Inner") == 0);
    for (int i = 0; i < 40; i++) {
        char p[80];
        snprintf(p, sizeof p, "/New Folder/Inner/File with long name %02d", i);
        f = fat_open(v, p, FAT_O_WRITE | FAT_O_CREATE, &err);
        CHECK(f != NULL);
        fat_close(f);
    }
    CHECK(list(v, "/New Folder/Inner") == 40);
    CHECK(fat_stat(v, "/New Folder/Inner/../Inner/File with long name 39", &d) == 0);
    CHECK(fat_unlink(v, "/New Folder") == E_NOTEMPTY);
    for (int i = 0; i < 40; i += 2) {
        char p[80];
        snprintf(p, sizeof p, "/New Folder/Inner/File with long name %02d", i);
        CHECK(fat_unlink(v, p) == 0);
    }
    CHECK(list(v, "/New Folder/Inner") == 20);
    CHECK(fat_mkdir(v, "/Doomed") == 0);
    f = fat_open(v, "/Doomed/data.bin", FAT_O_WRITE | FAT_O_CREATE, &err);
    CHECK(f && fat_write(f, big, 100000) == 100000);
    fat_close(f);
    int64_t before = fat_free_bytes(v);
    CHECK(fat_unlink(v, "/Doomed/data.bin") == 0);
    CHECK(fat_unlink(v, "/Doomed") == 0);
    CHECK(fat_free_bytes(v) > before);
    CHECK(fat_stat(v, "/Doomed", &d) == E_NOENT);
    CHECK(list(v, "/") >= 6);

    /* rename and move */
    printf("rename and move:\n");
    f = fat_open(v, "/Rename me.txt", FAT_O_WRITE | FAT_O_CREATE, &err);
    CHECK(f && fat_write(f, big, 3000) == 3000);
    fat_close(f);
    int64_t free1 = fat_free_bytes(v);
    CHECK(fat_rename(v, "/Rename me.txt", "/New Folder/Renamed, with a long name.txt") == 0);
    CHECK(fat_stat(v, "/Rename me.txt", &d) == E_NOENT);
    s = slurp(v, "/New Folder/Renamed, with a long name.txt", &n);
    CHECK(s && n == 3000 && !memcmp(s, big, 3000));
    free(s);
    CHECK(fat_free_bytes(v) == free1);                         /* nothing copied */
    for (int i = 0; i < 50; i++) {                             /* back and forth: entries reused */
        CHECK(fat_rename(v, "/New Folder/Renamed, with a long name.txt", "/New Folder/R2") == 0);
        CHECK(fat_rename(v, "/New Folder/R2", "/New Folder/Renamed, with a long name.txt") == 0);
    }
    s = slurp(v, "/New Folder/Renamed, with a long name.txt", &n);
    CHECK(s && n == 3000 && !memcmp(s, big, 3000));
    free(s);
    CHECK(list(v, "/New Folder") == 2);                        /* Inner and the file */

    /* a folder with 20 files moves to the root: its ".." follows */
    CHECK(fat_rename(v, "/New Folder/Inner", "/Moved Inner") == 0);
    CHECK(list(v, "/Moved Inner") == 20);
    CHECK(fat_stat(v, "/New Folder/Inner", &d) == E_NOENT);
    CHECK(fat_stat(v, "/Moved Inner/../README.TXT", &d) == 0);
    CHECK(fat_mkdir(v, "/Moved Inner/Sub") == 0);
    CHECK(fat_stat(v, "/Moved Inner/Sub/../../README.TXT", &d) == 0);
    /* into another folder, then back to the root */
    CHECK(fat_rename(v, "/Moved Inner", "/New Folder/Inner again") == 0);
    CHECK(fat_stat(v, "/New Folder/Inner again/../Renamed, with a long name.txt", &d) == 0);
    CHECK(fat_stat(v, "/New Folder/Inner again/Sub/../File with long name 39", &d) == 0);
    CHECK(fat_rename(v, "/New Folder/Inner again", "/Moved Inner") == 0);
    /* a change of case */
    CHECK(fat_rename(v, "/Moved Inner", "/moved inner") == 0);
    CHECK(fat_stat(v, "/moved inner", &d) == 0 && !strcmp(d.name, "moved inner") && (d.attr & FAT_ATTR_DIR));
    CHECK(list(v, "/moved inner") == 21);

    /* what it refuses */
    CHECK(fat_rename(v, "/moved inner", "/moved inner/x") == E_INVAL);          /* into itself */
    CHECK(fat_rename(v, "/moved inner", "/moved inner/Sub/x") == E_INVAL);      /* or deeper */
    CHECK(fat_rename(v, "/moved inner", "/README.TXT") == E_EXIST);
    CHECK(fat_rename(v, "/nope", "/nope2") == E_NOENT);
    CHECK(fat_rename(v, "/README.TXT", "/no such folder/x") == E_NOENT);
    CHECK(fat_rename(v, "/README.TXT", "/upper.txt/x") == E_NOTDIR);
    CHECK(fat_rename(v, "/", "/x") == E_INVAL);
    CHECK(fat_rename(v, "/README.TXT", "/bad:name") == E_INVAL);
    CHECK(fat_stat(v, "/README.TXT", &d) == 0);                /* still there after all that */
    printf("    ok\n");

    /* many names that share their first characters: each gets its own
     * numeric tail (BASE~N), the lowest free, past ~9 and ~99 */
    printf("numeric tails:\n");
    CHECK(fat_mkdir(v, "/Similar") == 0);
    char nm[64];
    for (int i = 0; i < 150; i++) {
        snprintf(nm, sizeof nm, "/Similar/Picture number %03d.jpeg", i);
        f = fat_open(v, nm, FAT_O_WRITE | FAT_O_CREATE, &err);
        CHECK(f != NULL);
        if (f) fat_close(f);
    }
    CHECK(fat_stat(v, "/Similar/Picture number 000.jpeg", &d) == 0 && !strcmp(d.short_name, "PICTUR~1.JPE"));
    CHECK(fat_stat(v, "/Similar/Picture number 009.jpeg", &d) == 0 && !strcmp(d.short_name, "PICTU~10.JPE"));
    CHECK(fat_stat(v, "/Similar/Picture number 149.jpeg", &d) == 0 && !strcmp(d.short_name, "PICT~150.JPE"));
    CHECK(fat_unlink(v, "/Similar/Picture number 004.jpeg") == 0);          /* ~5 is free again */
    f = fat_open(v, "/Similar/Picture again.jpeg", FAT_O_WRITE | FAT_O_CREATE, &err);
    if (f) fat_close(f);
    CHECK(fat_stat(v, "/Similar/Picture again.jpeg", &d) == 0 && !strcmp(d.short_name, "PICTUR~5.JPE"));
    CHECK(list(v, "/Similar") == 150);
    printf("    ok\n");

    /* room for a large file at once, among holes, then written in any order */
    printf("reserving:\n");
    uint32_t cb = fat_cluster_bytes(v);
    for (int i = 0; i < 60; i++) {      /* holes: every other file goes */
        snprintf(nm, sizeof nm, "/Similar/hole %d", i);
        f = fat_open(v, nm, FAT_O_WRITE | FAT_O_CREATE, &err);
        CHECK(f && fat_write(f, big, cb * (uint32_t)(1 + i % 3)) > 0);
        fat_close(f);
    }
    for (int i = 0; i < 60; i += 2) {
        snprintf(nm, sizeof nm, "/Similar/hole %d", i);
        CHECK(fat_unlink(v, nm) == 0);
    }
    int64_t room = fat_free_bytes(v);
    uint32_t want = 9000001;
    f = fat_open(v, "/Reserved.bin", FAT_O_READ | FAT_O_WRITE | FAT_O_CREATE, &err);
    CHECK(f && fat_write(f, big, 5000) == 5000);                /* what it held stays */
    nwrites = 0;
    CHECK(fat_reserve(f, want) == 0 && fat_size(f) == want);
    printf("    %u bytes in %d writes\n", want, nwrites);
    CHECK(nwrites < 700);                                      /* some 140 sectors of the FAT, each copy, and links between them */
    CHECK(fat_free_bytes(v) == room - (int64_t)((want + cb - 1) / cb) * cb);
    char *model = malloc(want);
    CHECK(fat_seek(f, 0) == 0 && fat_read(f, model, want) == (int)want && !memcmp(model, big, 5000));
    unsigned seed = 7;
    for (int i = 0; i < 3000; i++) {
        seed = seed * 1103515245 + 12345;
        uint32_t at = (uint32_t)((uint64_t)(seed >> 1) * want >> 31), k = (seed >> 7) % 40000;
        k = MIN(k, want - at);
        nwrites = 0;
        CHECK(fat_seek(f, at) == 0 && (k == 0 || fat_write(f, big + i, k) == (int)k));
        CHECK(nwrites <= (int)(k / cb) + 4);                    /* its data, and nothing else */
        memcpy(model + at, big + i, k);
    }
    CHECK(fat_seek(f, want - 10) == 0 && fat_write(f, big, 100) == 10 && fat_write(f, big, 1) == E_RANGE);
    memcpy(model + want - 10, big, 10);
    CHECK(fat_unlink(v, "/Reserved.bin") == E_BUSY);
    CHECK(!fat_open(v, "/Reserved.bin", FAT_O_WRITE | FAT_O_TRUNC, &err) && err == E_BUSY);
    CHECK(fat_rename(v, "/Reserved.bin", "/New Folder/Reserved too.bin") == 0);
    CHECK(fat_seek(f, 77777) == 0 && fat_write(f, "moved", 5) == 5);
    memcpy(model + 77777, "moved", 5);
    fat_close(f);
    s = slurp(v, "/New Folder/Reserved too.bin", &n);
    CHECK(s && n == want && !memcmp(s, model, want));
    free(s);
    free(model);
    f = fat_open(v, "/Too much.bin", FAT_O_WRITE | FAT_O_CREATE, &err);
    room = fat_free_bytes(v);
    CHECK(f && fat_reserve(f, (uint32_t)room + 1) == E_NOSPC && fat_free_bytes(v) == room);
    CHECK(fat_reserve(f, (uint32_t)room) == 0 && fat_free_bytes(v) == 0);
    fat_close(f);
    CHECK(fat_unlink(v, "/Too much.bin") == 0 && fat_free_bytes(v) == room);
    for (int i = 1; i < 60; i += 2) {
        snprintf(nm, sizeof nm, "/Similar/hole %d", i);
        CHECK(fat_unlink(v, nm) == 0);
    }
    printf("    ok\n");

    printf("%lld KB free at end\n", (long long)(fat_free_bytes(v) / 1024));
    fclose(img);
    if (fails) { printf("%d check(s) FAILED\n", fails); return 1; }
    puts("fat: all checks passed");
    return 0;
}
