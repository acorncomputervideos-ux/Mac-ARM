/* Host unit test for src/kernel/hfs.c.
 *
 *   test_hfs DIR
 *
 * DIR holds the images made by tests/host/mk_hfs_tests.py (see there):
 * HFS Plus and HFSX images made by tools/mkhfsplus.py and checked with
 * fsck.hfsplus, a classic HFS image made by hfsutils, and an HFS Plus
 * volume in an HFS wrapper made by mkfs.hfsplus. The test reads them all,
 * then mounts and walks damaged copies, which must fail cleanly. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "hfs.h"
#include "macroman.h"

/* ---- shims for the kernel services hfs.c uses ---- */
static uint8_t *img;
static size_t img_len;
int blk_read(struct blockdev *d, uint64_t lba, uint32_t count, void *buf)
{
    if (lba + count > d->nblocks || (lba + count) * 512 > img_len) return E_RANGE;
    memcpy(buf, img + lba * 512, (size_t)count * 512);
    return 0;
}
void mutex_lock(mutex_t *m) { if (m->locked) { puts("FAIL: recursive lock"); exit(1); } m->locked = true; }
void mutex_unlock(mutex_t *m) { m->locked = false; }
void *kmalloc(size_t n) { return malloc(n); }
void *kzalloc(size_t n) { return calloc(1, n); }
void kfree(void *p) { free(p); }
static bool quiet;
int kprintf(const char *fmt, ...)
{
    if (quiet) return 0;
    va_list ap;
    va_start(ap, fmt);
    int r = vprintf(fmt, ap);
    va_end(ap);
    return r;
}
extern int hfs_overflow_lookups;

static int fails;
#define CHECK(c) do { if (!(c)) { printf("  FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

static struct blockdev dev;

static bool load(const char *dir, const char *name)
{
    char p[512];
    snprintf(p, sizeof p, "%s/%s", dir, name);
    FILE *f = fopen(p, "rb");
    if (!f) { printf("  (%s missing: skipped)\n", name); return false; }
    fseek(f, 0, SEEK_END);
    img_len = (size_t)ftell(f);
    fseek(f, 0, SEEK_SET);
    free(img);
    img = malloc(img_len);
    if (fread(img, 1, img_len, f) != img_len) { fclose(f); return false; }
    fclose(f);
    dev.nblocks = img_len / 512;
    printf("%s:\n", name);
    return true;
}

static uint8_t pat(uint32_t i, int seed) { return (uint8_t)(i * 7 + i / 251 + (uint32_t)seed); }

/* Read a whole fork in odd-sized pieces and compare it with pattern(seed). */
static bool fork_is(struct hfs_vol *v, const char *path, enum hfs_fork fk, uint32_t n, int seed)
{
    int err;
    struct hfs_file *f = hfs_open(v, path, fk, &err);
    if (!f) { printf("  open %s: %d\n", path, err); return false; }
    bool ok = hfs_size(f) == n;
    uint8_t buf[4099];
    uint32_t pos = 0;
    while (ok) {
        int r = hfs_read(f, buf, sizeof buf);
        if (r < 0) { ok = false; break; }
        if (r == 0) break;
        for (int i = 0; i < r; i++)
            if (buf[i] != pat(pos + (uint32_t)i, seed)) ok = false;
        pos += (uint32_t)r;
    }
    ok = ok && pos == n;
    /* random access */
    for (uint32_t k = 0; ok && n && k < 50; k++) {
        uint32_t at = (k * 2654435761u) % n;
        uint8_t b;
        ok = hfs_seek(f, at) == 0 && hfs_read(f, &b, 1) == 1 && b == pat(at, seed);
    }
    hfs_close(f);
    return ok;
}

static bool text_is(struct hfs_vol *v, const char *path, const char *want)
{
    int err;
    struct hfs_file *f = hfs_open(v, path, HFS_DATA, &err);
    if (!f) return false;
    char buf[256];
    int r = hfs_read(f, buf, sizeof buf - 1);
    hfs_close(f);
    if (r < 0) return false;
    buf[r] = 0;
    return strcmp(buf, want) == 0;
}

struct names { char n[64][HFS_MAX_NAME]; int count; bool dir[64]; };
static int collect(void *ctx, const struct hfs_dirent *e)
{
    struct names *c = ctx;
    if (c->count < 64) {
        strcpy(c->n[c->count], e->name);
        c->dir[c->count] = e->dir;
    }
    c->count++;
    return 0;
}
static bool has(const struct names *c, const char *n)
{
    for (int i = 0; i < c->count && i < 64; i++)
        if (!strcmp(c->n[i], n)) return true;
    return false;
}

struct seq { int count; bool ordered; char prev[HFS_MAX_NAME]; };
static int in_order(void *ctx, const struct hfs_dirent *e)
{
    struct seq *s = ctx;
    char want[32];
    snprintf(want, sizeof want, "file%04d", s->count);
    if (strcmp(e->name, want)) s->ordered = false;
    s->count++;
    return 0;
}

static void test_plus(const char *dir)
{
    if (!load(dir, "hfsplus.img")) return;
    struct hfs_vol *v;
    int r = hfs_mount(&dev, &v);
    CHECK(r == 0);
    if (r) return;
    CHECK(hfs_is_plus(v));
    CHECK(!strcmp(hfs_label(v), "Ninefold HD"));
    CHECK(hfs_block_size(v) == 4096);
    CHECK(hfs_total_bytes(v) == 16u << 20);
    CHECK(hfs_free_bytes(v) > 0 && hfs_free_bytes(v) < hfs_total_bytes(v));

    struct names root = { 0 };
    CHECK(hfs_list(v, "", collect, &root) == 0);
    CHECK(root.count == 7);
    CHECK(has(&root, "Read Me") && has(&root, "Cafe\xcc\x81 Menu") && has(&root, "Either:Or"));
    CHECK(has(&root, "Apps") && has(&root, "Big") && has(&root, "Many") && has(&root, "Empty Folder"));

    struct hfs_dirent e;
    CHECK(hfs_stat(v, "/", &e) == 0 && e.dir && e.cnid == 2 && e.valence == 7);
    CHECK(hfs_stat(v, "Read Me", &e) == 0 && !e.dir && e.data_size == 21 && e.rsrc_size == 0);
    CHECK(e.type == 0x54455854 && e.creator == 0x74747874);          /* TEXT, ttxt */
    CHECK(text_is(v, "Read Me", "Hello from HFS Plus.\n"));
    CHECK(text_is(v, "/READ ME", "Hello from HFS Plus.\n"));           /* case-insensitive */
    CHECK(text_is(v, "Cafe\xcc\x81 Menu", "croissant\n"));
    CHECK(text_is(v, "cAFE\xcc\x81 menu", "croissant\n"));
    CHECK(text_is(v, "Either:Or", "slash\n"));
    CHECK(hfs_stat(v, "Apps/Tiny App", &e) == 0 && e.type == 0x4150504c && e.creator == 0x54494e59);
    CHECK(e.data_size == 0 && e.rsrc_size == 20000);
    CHECK(fork_is(v, "Apps/Tiny App", HFS_RSRC, 20000, 3));
    CHECK(fork_is(v, "Apps/Tiny App", HFS_DATA, 0, 0));

    hfs_overflow_lookups = 0;
    CHECK(fork_is(v, "Big/fragmented.bin", HFS_DATA, 200000, 1));
    printf("  fragmented.bin: %d extents overflow lookups\n", hfs_overflow_lookups);
    CHECK(hfs_overflow_lookups > 0);
    CHECK(fork_is(v, "Big/fragmented.bin", HFS_RSRC, 5000, 2));

    CHECK(hfs_stat(v, "Many", &e) == 0 && e.dir && e.valence == 2000);
    struct seq s = { 0, true, "" };
    CHECK(hfs_list(v, "Many", in_order, &s) == 0);
    CHECK(s.count == 2000 && s.ordered);
    for (int i = 0; i < 2000; i += 100) {
        char p[40];
        snprintf(p, sizeof p, "Many/file%04d", i);
        CHECK(fork_is(v, p, HFS_DATA, 100 + (uint32_t)i, i & 0xff));
    }
    CHECK(hfs_stat(v, "many/FILE1999", &e) == 0 && e.data_size == 0);
    struct names empty = { 0 };
    CHECK(hfs_list(v, "Empty Folder", collect, &empty) == 0 && empty.count == 0);

    int err;
    CHECK(hfs_stat(v, "Nope", &e) == E_NOENT);
    CHECK(hfs_stat(v, "Many/file2000", &e) == E_NOENT);
    CHECK(hfs_stat(v, "Read Me/x", &e) == E_NOTDIR);
    CHECK(hfs_list(v, "Read Me", collect, &empty) == E_NOTDIR);
    CHECK(!hfs_open(v, "Many", HFS_DATA, &err) && err == E_ISDIR);
    hfs_unmount(v);
}

static void test_hfsx(const char *dir)
{
    if (!load(dir, "hfsx.img")) return;
    struct hfs_vol *v;
    CHECK(hfs_mount(&dev, &v) == 0);
    if (fails) return;
    CHECK(hfs_is_plus(v) && !strcmp(hfs_label(v), "Case Sensitive"));
    CHECK(text_is(v, "README", "upper\n"));
    CHECK(text_is(v, "readme", "lower\n"));
    struct hfs_dirent e;
    CHECK(hfs_stat(v, "ReadMe", &e) == E_NOENT);                       /* binary compare */
    CHECK(text_is(v, "U\xcc\x88nico\xcc\x88" "de \xe6\x97\xa5\xe6\x9c\xac", "unicode\n"));
    CHECK(text_is(v, "Smile \xf0\x9f\x98\x80", "emoji\n"));
    hfs_unmount(v);
}

static void test_hfs(const char *dir)
{
    if (!load(dir, "hfs.img")) return;
    struct hfs_vol *v;
    int r = hfs_mount(&dev, &v);
    CHECK(r == 0);
    if (r) return;
    CHECK(!hfs_is_plus(v) && !strcmp(hfs_label(v), "Classic Disk"));
    CHECK(text_is(v, "Hello", "Hello from HFS.\n"));
    CHECK(text_is(v, "Caf\xc3\xa9", "Hello from HFS.\n"));             /* Mac Roman 0x8e */
    CHECK(text_is(v, "CAF\xc3\x89", "Hello from HFS.\n"));
    struct hfs_dirent e;
    CHECK(hfs_stat(v, "Stuff/Classic App", &e) == 0 && e.type == 0x4150504c && e.creator == 0x434c4150);
    CHECK(fork_is(v, "Stuff/Classic App", HFS_DATA, 300, 4));
    CHECK(fork_is(v, "Stuff/Classic App", HFS_RSRC, 3000, 5));
    CHECK(hfs_stat(v, "Stuff/Lots", &e) == 0 && e.valence == 75);
    struct names lots = { 0 };
    CHECK(hfs_list(v, "Stuff/Lots", collect, &lots) == 0 && lots.count == 75);
    for (int i = 1; i < 150; i += 2) {
        char p[40];
        snprintf(p, sizeof p, "Stuff/Lots/f%03d", i);
        CHECK(fork_is(v, p, HFS_DATA, 600, i));
    }
    hfs_overflow_lookups = 0;
    CHECK(fork_is(v, "Spread", HFS_DATA, 40000, 9));
    printf("  Spread: %d extents overflow lookups\n", hfs_overflow_lookups);
    CHECK(hfs_overflow_lookups > 0);
    CHECK(hfs_stat(v, "Stuff/Lots/f000", &e) == E_NOENT);              /* deleted */
    hfs_unmount(v);
}

static void test_wrapped(const char *dir)
{
    if (!load(dir, "wrapped.img")) return;
    struct hfs_vol *v;
    int r = hfs_mount(&dev, &v);
    CHECK(r == 0);
    if (r) return;
    CHECK(hfs_is_plus(v) && !strcmp(hfs_label(v), "Wrapped"));
    struct names root = { 0 };
    CHECK(hfs_list(v, "", collect, &root) == 0);
    printf("  %d item(s) in the root\n", root.count);
    hfs_unmount(v);
}

/* Walk everything, reading every fork. Callbacks must not call back into
 * the volume, so each folder's names are collected first. */
static struct hfs_vol *walk_vol;
static int walk_items;
struct kids { char (*n)[HFS_MAX_NAME]; bool *dir; int count, cap; };
static int kid_cb(void *ctx, const struct hfs_dirent *e)
{
    struct kids *k = ctx;
    if (k->count == k->cap) return 1;
    strcpy(k->n[k->count], e->name);
    k->dir[k->count++] = e->dir;
    return 0;
}
static void walk(const char *path, int depth)
{
    struct kids k = { malloc(64 * HFS_MAX_NAME), malloc(64), 0, 64 };
    hfs_list(walk_vol, path, kid_cb, &k);
    for (int i = 0; i < k.count && walk_items < 3000; i++, walk_items++) {
        char p[2048];
        snprintf(p, sizeof p, "%s/%s", path, k.n[i]);
        if (k.dir[i]) {
            if (depth < 8) walk(p, depth + 1);
            continue;
        }
        for (int f2 = 0; f2 < 2; f2++) {
            int err;
            struct hfs_file *f = hfs_open(walk_vol, p, f2 ? HFS_RSRC : HFS_DATA, &err);
            if (f) {
                uint8_t b[8192];
                for (int n = 0; n < 32 && hfs_read(f, b, sizeof b) > 0; n++) {}
                hfs_close(f);
            }
        }
    }
    free(k.n);
    free(k.dir);
}

static void fuzz(const char *dir, const char *name, int rounds)
{
    if (!load(dir, name)) return;
    uint8_t *orig = malloc(img_len);
    memcpy(orig, img, img_len);
    quiet = true;
    uint32_t seed = 12345;
    int mounted = 0;
    for (int i = 0; i < rounds; i++) {
        memcpy(img, orig, img_len);
        int nflip = 1 + i % 16;
        for (int k = 0; k < nflip; k++) {
            seed = seed * 1103515245u + 12345u;
            /* most damage in the first 1.5 MB: headers, B-trees */
            size_t at = (seed >> 8) % (img_len < 0x180000 ? img_len : 0x180000);
            img[at] ^= (uint8_t)(1u << (seed >> 28 & 7));
        }
        struct hfs_vol *v;
        if (hfs_mount(&dev, &v) == 0) {
            mounted++;
            walk_vol = v;
            walk_items = 0;
            walk("", 0);
            hfs_unmount(v);
        }
    }
    quiet = false;
    printf("  %d damaged copies, %d still mounted, all walked without a crash\n", rounds, mounted);
    memcpy(img, orig, img_len);
    free(orig);
}

/* UTF-8 to Mac Roman for drawing (macroman.c). */
static void test_macroman(void)
{
    char m[64];
    CHECK(utf8_to_macroman("Cafe\xcc\x81 Menu", m, sizeof m) == 9 && !strcmp(m, "Caf\x8e Menu"));   /* composed */
    CHECK(utf8_to_macroman("Caf\xc3\xa9", m, sizeof m) == 4 && !strcmp(m, "Caf\x8e"));             /* precomposed */
    CHECK(utf8_to_macroman("\xc3\x9cnico\xcc\x88" "de", m, sizeof m) == 7 && !strcmp(m, "\x86nic\x9a" "de"));
    CHECK(utf8_to_macroman("x\xe6\x97\xa5\xf0\x9f\x98\x80\xcc\x81", m, sizeof m) == 3 && !strcmp(m, "x??"));
    CHECK(utf8_to_macroman("\xe2\x82\xac\xef\xa3\xbf", m, sizeof m) == 2 && !strcmp(m, "\xdb\xf0"));  /* euro, Apple logo */
    CHECK(utf8_to_macroman("abcdef", m, 4) == 3 && !strcmp(m, "abc"));
    CHECK(utf8_to_macroman("\xa9\xc3", m, sizeof m) == 2);                                 /* broken UTF-8 */
}

int main(int argc, char **argv)
{
    if (argc != 2) { fprintf(stderr, "usage: test_hfs DIR\n"); return 2; }
    test_plus(argv[1]);
    test_hfsx(argv[1]);
    test_hfs(argv[1]);
    test_wrapped(argv[1]);

    /* not a volume */
    img_len = 1 << 20;
    free(img);
    img = calloc(1, img_len);
    dev.nblocks = img_len / 512;
    struct hfs_vol *v;
    CHECK(hfs_mount(&dev, &v) == E_BADFS);
    printf("probe:\n");
    uint8_t s[512] = { 0x48, 0x2b };
    CHECK(hfs_probe(s) == 2);
    s[0] = 0x42; s[1] = 0x44;
    CHECK(hfs_probe(s) == 1);
    s[124] = 0x48; s[125] = 0x2b;
    CHECK(hfs_probe(s) == 2);

    printf("fuzz:\n");
    fuzz(argv[1], "hfsplus.img", 300);
    fuzz(argv[1], "hfs.img", 300);

    if (fails) { printf("hfs: %d check(s) FAILED\n", fails); return 1; }
    test_macroman();
    if (fails)
        return 1;
    printf("hfs: all checks passed\n");
    return 0;
}
