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
#include "vfs.h"
#include "macfile.h"
#include "fat.h"

#include "vfs_shims.h"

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

/* Runs.hqx's data fork, as mk_mac_tests.py's RUNS_DATA */
#define RUNS_DATA_LEN (300 + 5 + 4 + 768)
static void runs_data(uint8_t *p)
{
    memset(p, 0, 300);
    memset(p + 300, 0x90, 5);
    memcpy(p + 305, "A\x90" "B\x90", 4);
    for (int i = 0; i < 768; i++)
        p[309 + i] = (uint8_t)i;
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

/* A FAT file's bytes as they are on the card, past the VFS's Mac formats. */
static uint8_t *raw_file(const char *path, uint32_t *n)
{
    struct vfs_volume *v;
    const char *rel;
    int err;
    *n = 0;
    if (vfs_resolve(path, &v, &rel))
        return NULL;
    struct fat_file *f = fat_open(v->fat, rel, FAT_O_READ, &err);
    if (!f)
        return NULL;
    *n = fat_size(f);
    uint8_t *b = malloc(*n ? *n : 1);
    if (fat_read(f, b, *n) != (int)*n)
        *n = 0;
    fat_close(f);
    return b;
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
    e = find("Read Me");                       /* the icon's place */
    CHECK(e && e->loc_v == 40 && e->loc_h == 120);
    e = find("Three.bin");                     /* III */
    CHECK(e && e->loc_v == -7 && e->loc_h == 300);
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
    e = find("Single.as");                     /* AppleSingle (0.75) */
    CHECK(e && e->wrap == VFS_APPLESINGLE && e->type == FOURCC("SNGL") && e->creator == FOURCC("ASGL") &&
          e->size == 200 && e->rsrc_size == 600);
    e = find("Rsrc Only.as");
    CHECK(e && e->wrap == VFS_APPLESINGLE && e->type == FOURCC("APPL") && e->size == 0 && e->rsrc_size == 900);
    e = find("Double.as");                     /* AppleDouble's header is not taken for AppleSingle */
    CHECK(e && e->wrap == VFS_PLAIN && !e->type && !e->rsrc_size);
    e = find("Runs.hqx");                      /* BinHex (0.76), written by macutils */
    if (e) CHECK(e->wrap == VFS_BINHEX && e->type == FOURCC("RUNS") && e->creator == FOURCC("RNTS") &&
                 e->size == RUNS_DATA_LEN && e->rsrc_size == 1003);
    else printf("  (no Runs.hqx: macutils was missing)\n");
    e = find("Classic.hqx");                   /* written by hfsutils */
    if (e) CHECK(e->wrap == VFS_BINHEX && e->type == FOURCC("APPL") && e->creator == FOURCC("CLBH") &&
                 e->size == 300 && e->rsrc_size == 3000);
    e = find("Notes.hqx");
    CHECK(e && e->wrap == VFS_PLAIN && e->size == 31 && !e->type);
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
    CHECK(vfs_stat("/MACFILES/single.AS", &s) == 0 && s.wrap == VFS_APPLESINGLE && s.size == 200 && s.rsrc_size == 600);
    CHECK(vfs_stat("/MACFILES/firmware.bin", &s) == 0 && s.wrap == VFS_PLAIN && s.size == 5000);
    CHECK(vfs_wrap_ext_len(&s) == 0);           /* a plain ".bin" keeps its name */
    CHECK(vfs_stat("/MACFILES/single.AS", &s) == 0 && vfs_wrap_ext_len(&s) == 3);
    CHECK(vfs_stat("/MACFILES/Packed.bin", &s) == 0 && vfs_wrap_ext_len(&s) == 4);
    if (vfs_stat("/MACFILES/Runs.hqx", &s) == 0)
        CHECK(vfs_wrap_ext_len(&s) == 4);
    CHECK(vfs_stat("/MACFILES/Notes.hqx", &s) == 0 && vfs_wrap_ext_len(&s) == 0);
    CHECK(vfs_stat("/MACFILES/Folder/Inside", &s) == 0 && s.wrap == VFS_PLAIN);

    /* forks */
    static uint8_t b[8192];
    CHECK(read_fork("/MACFILES/Read Me", VFS_RSRC, b, sizeof b) == 4000 && is_pattern(b, 4000, 11));
    CHECK(read_fork("/MACFILES/Read Me", VFS_DATA, b, sizeof b) == 30 && !memcmp(b, "Hello", 5));
    CHECK(read_fork("/MACFILES/Plain App", VFS_RSRC, b, sizeof b) == 5000 && is_pattern(b, 5000, 13));
    CHECK(read_fork("/MACFILES/Packed.bin", VFS_DATA, b, sizeof b) == 250 && is_pattern(b, 250, 14));
    CHECK(read_fork("/MACFILES/Packed.bin", VFS_RSRC, b, sizeof b) == 308 && is_pattern(b, 308, 15));
    CHECK(read_fork("/MACFILES/One.bin", VFS_RSRC, b, sizeof b) == 1 && b[0] == pat(0, 19));
    CHECK(read_fork("/MACFILES/Single.as", VFS_DATA, b, sizeof b) == 200 && is_pattern(b, 200, 21));
    CHECK(read_fork("/MACFILES/Single.as", VFS_RSRC, b, sizeof b) == 600 && is_pattern(b, 600, 22));
    CHECK(read_fork("/MACFILES/Rsrc Only.as", VFS_DATA, b, sizeof b) == 0);
    CHECK(read_fork("/MACFILES/Rsrc Only.as", VFS_RSRC, b, sizeof b) == 900 && is_pattern(b, 900, 23));
    CHECK(read_fork("/MACFILES/Double.as", VFS_RSRC, b, sizeof b) == E_NOENT);
    if (find("Runs.hqx")) {                    /* BinHex: runs, 0x90s, mail headers, damage */
        uint8_t want[RUNS_DATA_LEN];
        runs_data(want);
        CHECK(read_fork("/MACFILES/Runs.hqx", VFS_DATA, b, sizeof b) == RUNS_DATA_LEN && !memcmp(b, want, RUNS_DATA_LEN));
        CHECK(read_fork("/MACFILES/Runs.hqx", VFS_RSRC, b, sizeof b) == 1003 && b[0] == 0xff && b[999] == 0xff &&
              !memcmp(b + 1000, "xyz", 3));
        CHECK(read_fork("/MACFILES/Mail.hqx", VFS_DATA, b, sizeof b) == RUNS_DATA_LEN && !memcmp(b, want, RUNS_DATA_LEN));
        CHECK(read_fork("/MACFILES/Mail.hqx", VFS_RSRC, b, sizeof b) == 1003);
        CHECK(vfs_stat("/MACFILES/Bad Data.hqx", &s) == 0 && s.wrap == VFS_BINHEX);   /* its header is good */
        CHECK(read_fork("/MACFILES/Bad Data.hqx", VFS_DATA, b, sizeof b) == E_BADFS);
        CHECK(read_fork("/MACFILES/Bad Data.hqx", VFS_RSRC, b, sizeof b) == E_BADFS);
    }
    if (find("Classic.hqx")) {
        CHECK(read_fork("/MACFILES/Classic.hqx", VFS_DATA, b, sizeof b) == 300 && is_pattern(b, 300, 4));
        CHECK(read_fork("/MACFILES/Classic.hqx", VFS_RSRC, b, sizeof b) == 3000 && is_pattern(b, 3000, 5));
    }
    if (find("Runs.hqx") && find("Classic.hqx")) {   /* the cache of the last file decoded: a changed file is decoded again */
        uint32_t rn, cn;                        /* the files' own text, not their decoded data fork */
        uint8_t *runs = raw_file("/MACFILES/Runs.hqx", &rn), *classic = raw_file("/MACFILES/Classic.hqx", &cn);
        CHECK(vfs_write_file("/MACFILES/Swap.hqx", runs, rn) == 0);
        CHECK(read_fork("/MACFILES/Swap.hqx", VFS_DATA, b, sizeof b) == RUNS_DATA_LEN);
        CHECK(vfs_write_file("/MACFILES/Swap.hqx", classic, cn) == 0);
        CHECK(read_fork("/MACFILES/Swap.hqx", VFS_DATA, b, sizeof b) == 300 && is_pattern(b, 300, 4));
        CHECK(read_fork("/MACFILES/Swap.hqx", VFS_RSRC, b, sizeof b) == 3000 && is_pattern(b, 3000, 5));
        CHECK(vfs_delete("/MACFILES/Swap.hqx") == 0);
        free(runs);
        free(classic);
    }
    CHECK(read_fork("/MACFILES/Notes.hqx", VFS_RSRC, b, sizeof b) == E_NOENT);
    CHECK(read_fork("/MACFILES/Notes.hqx", VFS_DATA, b, sizeof b) == 31);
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
    struct vfs_dirent rm;
    CHECK(vfs_stat("/Ninefold HD/Read Me", &rm) == 0 && rm.loc_v == 150 && rm.loc_h == 260);   /* HFS+ Finder info */
}

/* ---- putting disks away (R4): images here; USB disks use the same call ---- */
static void test_unmount(void)
{
    printf("unmounting:\n");
    struct vfs_dirent s;
    if (vfs_stat("/MACFILES/Images/HFSPlus.img", &s))
        return;
    int a = vfs_mount_image("/MACFILES/Images/HFSPlus.img");
    int c = vfs_mount_image("/MACFILES/Images/Partitioned.img");
    int n = vfs_volume_count(), parts = blockdev_count();
    uint32_t g = vfs_generation();
    CHECK(a > 0 && c > 0 && parts > 0);
    CHECK(vfs_unmount_disk(vfs_volume_disk(vfs_volume(0)), false) == E_BUSY);   /* never the boot volume */
    /* a file open on it: in use, unless forced */
    int r;
    struct vfs_file *f = vfs_open("/Ninefold HD/Read Me", VFS_DATA, &r);
    CHECK(f != NULL);
    CHECK(vfs_unmount_disk(vfs_volume_disk(vfs_volume(a)), false) == E_BUSY);
    CHECK(vfs_volume_count() == n && vfs_generation() == g);
    vfs_close(f);
    CHECK(vfs_unmount_disk(vfs_volume_disk(vfs_volume(a)), false) == 1);
    CHECK(vfs_volume_count() == n - 1 && vfs_generation() != g);
    CHECK(vfs_stat("/Ninefold HD/Read Me", &s) == E_NOENT);
    /* the volumes after it moved down; the partitioned image's go with their devices */
    int c2 = -1;
    for (int i = 0; i < vfs_volume_count(); i++)
        if (!strcmp(vfs_volume(i)->name, "Case Sensitive"))
            c2 = i;
    CHECK(c2 == c - 1);
    CHECK(vfs_stat("/Case Sensitive/README", &s) == 0);
    int before = blockdev_count();
    CHECK(c2 > 0 && vfs_unmount_disk(vfs_volume_disk(vfs_volume(c2)), false) >= 1);
    CHECK(blockdev_count() < before);
    CHECK(vfs_stat("/Case Sensitive/README", &s) == E_NOENT);
    /* the file systems under the images are still fine, and they mount again */
    a = vfs_mount_image("/MACFILES/Images/HFSPlus.img");
    CHECK(a > 0 && vfs_stat("/Ninefold HD/Read Me", &s) == 0);
    CHECK(vfs_mount_image("/MACFILES/Images/Partitioned.img") > 0);
    CHECK(vfs_stat("/Case Sensitive/README", &s) == 0);
    /* forced, as for a USB disk pulled out while a file is open: the file
     * stays safe to use (its reads fail) until it is closed */
    f = vfs_open("/Ninefold HD/Read Me", VFS_DATA, &r);
    CHECK(vfs_unmount_disk(vfs_volume_disk(vfs_volume(vfs_volume_count() - 1)), true) >= 1);
    CHECK(vfs_unmount_disk(vfs_volume_disk(vfs_volume(a)), true) == 1);
    if (f) {
        uint8_t b[16];
        vfs_read(f, b, sizeof b);              /* still safe to use, then close */
        vfs_close(f);
    }
    CHECK(vfs_volume_count() == n - 2);
    vfs_mount_image("/MACFILES/Images/HFSPlus.img");
    vfs_mount_image("/MACFILES/Images/Partitioned.img");
    CHECK(vfs_volume_count() == n);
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
    /* MacBinary and AppleSingle: read the raw bytes through the image-free FAT path */
    static const char *const mb[] = { "/MACFILES/Packed.bin", "/MACFILES/One.bin", "/MACFILES/Three.bin",
                                      "/MACFILES/Single.as", "/MACFILES/Rsrc Only.as" };
    for (int i = 0; i < 5; i++) {
        bool as = i >= 3;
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
            int e = as ? mf_apple_double(mem_rd, &m, size, &mi) : mf_macbinary(mem_rd, &m, size, &mi);
            if (!e) {
                accepted++;
                CHECK(mi.data_off + mi.data_len <= size && mi.rsrc_off + mi.rsrc_len <= size);
                CHECK(as ? mi.version >= 1 && mi.version <= 2 : mi.version >= 1 && mi.version <= 3);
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
    /* BinHex: damaged text, cut short, characters swapped for other good
     * ones or bad ones. Whatever is accepted must hold to its header's
     * lengths; ASan catches a write past them. */
    static const char *const hq[] = { "/MACFILES/Runs.hqx", "/MACFILES/Classic.hqx" };
    for (int i = 0; i < 2; i++) {
        struct vfs_volume *v;
        const char *rel;
        vfs_resolve(hq[i], &v, &rel);
        int err;
        struct fat_file *f = fat_open(v->fat, rel, FAT_O_READ, &err);
        if (!f)
            continue;                           /* its tool was missing */
        uint32_t n = fat_size(f);
        uint8_t *raw = malloc(n), *b = malloc(n);
        CHECK(fat_read(f, raw, n) == (int)n);
        fat_close(f);
        int headers = 0, forks = 0;
        srand(31 + i);
        for (int r = 0; r < 3000; r++) {
            memcpy(b, raw, n);
            for (int k = 0; k < 1 + rand() % 4; k++)
                b[rand() % n] = r % 2 ? (uint8_t)"!#%-08@AQZ[`ar:\n"[rand() % 16] : (uint8_t)rand();
            uint64_t size = r % 5 == 0 ? (uint64_t)(rand() % (n + 1)) : n;
            struct membuf m = { b, size };
            struct mac_info mi;
            if (mf_binhex(mem_rd, &m, size, &mi))
                continue;
            headers++;
            CHECK(mi.data_len <= MF_BINHEX_MAX && mi.rsrc_len <= MF_BINHEX_MAX);
            for (int rs = 0; rs < 2; rs++) {
                uint32_t len = (uint32_t)(rs ? mi.rsrc_len : mi.data_len);
                if (len > 1u << 20)
                    continue;
                uint8_t *out = malloc(len ? len : 1);
                int got = mf_binhex_fork(mem_rd, &m, size, rs, out, len);
                CHECK(got == E_BADFS || got == (int)len);
                forks += got >= 0;
                free(out);
            }
        }
        printf("  %s: 3000 damaged copies, %d headers and %d forks still read\n", hq[i], headers, forks);
        free(raw);
        free(b);
    }
}

static void test_rename(void)
{
    printf("Moving Mac files:\n");
    struct vfs_dirent d;
    /* an AppleDouble file into a folder: its "._" file follows */
    CHECK(vfs_rename("/MACFILES/Read Me", "/MACFILES/Folder/Read Me Too") == 0);
    CHECK(vfs_stat("/MACFILES/Folder/Read Me Too", &d) == 0 && d.wrap == VFS_APPLEDOUBLE &&
          d.type == FOURCC("TEXT") && d.rsrc_size == 4000);
    CHECK(vfs_stat("/MACFILES/Read Me", &d) == E_NOENT && vfs_stat("/MACFILES/._Read Me", &d) == E_NOENT);
    uint8_t buf[5000];
    CHECK(read_fork("/MACFILES/Folder/Read Me Too", VFS_RSRC, buf, sizeof buf) == 4000 && is_pattern(buf, 4000, 11));
    /* a stale "._" file at the new name is replaced */
    CHECK(vfs_rename("/MACFILES/Hidden File", "/MACFILES/Orphan") == 0);    /* "._Orphan" was there */
    CHECK(vfs_stat("/MACFILES/Orphan", &d) == 0 && d.hidden && d.wrap == VFS_APPLEDOUBLE);   /* its own, not the stale one */
    /* MacBinary: one file */
    CHECK(vfs_rename("/MACFILES/Packed.bin", "/MACFILES/Folder/Packed.bin") == 0);
    CHECK(vfs_stat("/MACFILES/Folder/Packed.bin", &d) == 0 && d.wrap == VFS_MACBINARY && d.type == FOURCC("PACK"));
    /* a folder with a "._" file */
    CHECK(vfs_rename("/MACFILES/Folder", "/MACFILES/Images/Folder") == 0);
    CHECK(vfs_stat("/MACFILES/Images/._Folder", &d) == 0 && vfs_stat("/MACFILES/Images/Folder/Inside", &d) == 0);
    /* a folder's label: kept, listed, taken along and taken off again */
    CHECK(vfs_mkdir("/MACFILES/Tinted.bin") == 0 && vfs_mkdir("/MACFILES/Tinted.bin/In") == 0);
    CHECK(vfs_set_finder_info("/MACFILES/Tinted.bin", 0, 0, 6) == 0);
    CHECK(vfs_stat("/MACFILES/Tinted.bin", &d) == 0 && d.dir && d.finder_flags == 6 && !d.rsrc_size && !d.type);
    CHECK(vfs_stat("/MACFILES/Tinted.bin/In", &d) == 0 && d.dir && !d.finder_flags);
    CHECK((nents = 0, vfs_list("/MACFILES", collect, NULL)) == 0 && find("Tinted.bin") && find("Tinted.bin")->finder_flags == 6 && !find("Tinted.bin")->hidden);
    CHECK(vfs_rename("/MACFILES/Tinted.bin", "/MACFILES/Images/Tinted") == 0);
    CHECK(vfs_stat("/MACFILES/._Tinted.bin", &d) == E_NOENT && vfs_stat("/MACFILES/Images/Tinted", &d) == 0 && d.finder_flags == 6);
    CHECK(vfs_copy("/MACFILES/Images/Tinted", "/MACFILES", NULL, NULL, 0, NULL, NULL) == 0);
    CHECK(vfs_stat("/MACFILES/Tinted", &d) == 0 && d.dir && d.finder_flags == 6);
    CHECK(vfs_set_finder_info("/MACFILES/Tinted", 0, 0, 0) == 0 && vfs_stat("/MACFILES/._Tinted", &d) == E_NOENT);
    CHECK(vfs_stat("/MACFILES/Tinted", &d) == 0 && !d.finder_flags);
    CHECK(vfs_delete("/MACFILES/Tinted") == 0 && vfs_delete("/MACFILES/Images/Tinted") == 0);
    CHECK(vfs_stat("/MACFILES/Images/._Tinted", &d) == E_NOENT);
    CHECK(vfs_set_finder_info("/MACFILES", 0, 0, 6) != 0);                  /* the disk itself has none */
    CHECK(vfs_write_fork("/MACFILES/Images", VFS_RSRC, "x", 1) == E_ISDIR);
    /* what it refuses */
    CHECK(vfs_rename("/MACFILES/Lonely", "/Ninefold HD/Lonely") == E_XDEV);
    CHECK(vfs_rename("/Ninefold HD/Read Me", "/Ninefold HD/Read Me 2") == E_RDONLY);
    CHECK(vfs_rename("/MACFILES", "/MACFILES/x") == E_INVAL);
    CHECK(vfs_rename("/MACFILES/Lonely", "/MACFILES/firmware.bin") == E_EXIST);
    CHECK(vfs_stat("/MACFILES/Lonely", &d) == 0 && d.wrap == VFS_PLAIN);
}

/* ---- copying between volumes ---- */
#define vfs_copy_(from, to, made, cap, prog, ctx) vfs_copy(from, to, NULL, made, cap, prog, ctx)
struct prog { uint64_t done, total; int calls; };
static bool prog_cb(void *ctx, uint64_t done, uint64_t total)
{
    struct prog *p = ctx;
    CHECK(done > p->done && done <= total);
    p->done = done;
    p->total = total;
    p->calls++;
    return true;
}
static bool stop_cb(void *ctx, uint64_t done, uint64_t total)   /* Stop, after the second chunk */
{
    (void)done, (void)total;
    return ++*(int *)ctx < 2;
}
static int counted;
static int count_cb(void *ctx, const struct vfs_dirent *e) { (void)ctx; (void)e; counted++; return 0; }
static int count(const char *path) { counted = 0; return vfs_list(path, count_cb, NULL) ? -1 : counted; }

static void test_copy(void)
{
    printf("Copying between volumes:\n");
    struct vfs_dirent d;
    if (vfs_stat("/Ninefold HD/Read Me", &d)) {
        printf("  (no images: skipped)\n");
        return;
    }
    static uint8_t buf[300000];
    char made[300];
    CHECK(vfs_mkdir("/MACFILES/Copies") == 0);
    /* a file with Finder info and an icon place */
    CHECK(vfs_copy_("/Ninefold HD/Read Me", "/MACFILES/Copies", made, sizeof made, NULL, NULL) == 0);
    CHECK(!strcmp(made, "/MACFILES/Copies/Read Me"));
    CHECK(vfs_stat(made, &d) == 0 && d.wrap == VFS_APPLEDOUBLE && d.type == FOURCC("TEXT") &&
          d.creator == FOURCC("ttxt") && d.loc_v == 150 && d.loc_h == 260 && d.rsrc_size == 0);
    CHECK(read_fork(made, VFS_DATA, buf, sizeof buf) == 21 && !memcmp(buf, "Hello from HFS Plus.\n", 21));
    /* a folder: a fragmented file with both forks, counted as it goes */
    struct prog pr = { 0 };
    CHECK(vfs_copy_("/Ninefold HD/Big", "/MACFILES/Copies", made, sizeof made, prog_cb, &pr) == 0);
    CHECK(pr.done == 205000 && pr.total == 205000 && pr.calls >= 4);
    /* stopped part way: E_CANCELED, and nothing of it left */
    int stops = 0;
    CHECK(vfs_copy("/Ninefold HD/Big", "/MACFILES/Copies", "Big stopped", made, sizeof made, stop_cb, &stops) == E_CANCELED);
    CHECK(stops == 2 && vfs_stat("/MACFILES/Copies/Big stopped", &d) == E_NOENT);
    CHECK(vfs_stat("/MACFILES/Copies/._Big stopped", &d) == E_NOENT);
    CHECK(read_fork("/MACFILES/Copies/Big/fragmented.bin", VFS_DATA, buf, sizeof buf) == 200000 && is_pattern(buf, 200000, 1));
    CHECK(read_fork("/MACFILES/Copies/Big/fragmented.bin", VFS_RSRC, buf, sizeof buf) == 5000 && is_pattern(buf, 5000, 2));
    /* an application, from HFS Plus and from classic HFS */
    CHECK(vfs_copy_("/Ninefold HD/Apps", "/MACFILES/Copies", made, sizeof made, NULL, NULL) == 0);
    CHECK(vfs_stat("/MACFILES/Copies/Apps/Tiny App", &d) == 0 && d.type == FOURCC("APPL") && d.creator == FOURCC("TINY"));
    CHECK(read_fork("/MACFILES/Copies/Apps/Tiny App", VFS_RSRC, buf, sizeof buf) == 20000 && is_pattern(buf, 20000, 3));
    CHECK(vfs_copy_("/Classic Disk/Stuff/Classic App", "/MACFILES/Copies/Apps", made, sizeof made, NULL, NULL) == 0);
    CHECK(read_fork("/MACFILES/Copies/Apps/Classic App", VFS_RSRC, buf, sizeof buf) == 3000 && is_pattern(buf, 3000, 5));
    /* a folder of many, and an empty one */
    CHECK(vfs_copy_("/Ninefold HD/Many", "/MACFILES/Copies", made, sizeof made, NULL, NULL) == 0);
    CHECK(count("/MACFILES/Copies/Many") == count("/Ninefold HD/Many") && counted > 100);
    CHECK(read_fork("/MACFILES/Copies/Many/file0100", VFS_DATA, buf, sizeof buf) == 200 && is_pattern(buf, 200, 100));
    CHECK(vfs_copy_("/Ninefold HD/Empty Folder", "/MACFILES/Copies", made, sizeof made, NULL, NULL) == 0);
    CHECK(vfs_stat(made, &d) == 0 && d.dir && count(made) == 0);
    /* names: what FAT cannot hold, and a plain file stays plain */
    CHECK(vfs_copy_("/Ninefold HD/Either:Or", "/MACFILES/Copies", made, sizeof made, NULL, NULL) == 0);
    CHECK(!strcmp(made, "/MACFILES/Copies/Either_Or") && vfs_stat(made, &d) == 0 && d.wrap == VFS_PLAIN && d.size == 6);
    CHECK(vfs_copy_("/Case Sensitive/README", "/MACFILES/Copies", made, sizeof made, NULL, NULL) == 0);
    CHECK(vfs_copy_("/Case Sensitive/readme", "/MACFILES/Copies", made, sizeof made, NULL, NULL) == E_EXIST);
    /* MacBinary is unpacked: "Packed.bin" becomes "Packed" with a "._" file */
    int n = read_fork("/MACFILES/Images/Folder/Packed.bin", VFS_DATA, buf, sizeof buf);
    CHECK(vfs_copy_("/MACFILES/Images/Folder/Packed.bin", "/MACFILES/Copies", made, sizeof made, NULL, NULL) == 0);
    CHECK(!strcmp(made, "/MACFILES/Copies/Packed") && vfs_stat(made, &d) == 0 && d.wrap == VFS_APPLEDOUBLE &&
          d.type == FOURCC("PACK") && (int)d.size == n);
    /* AppleSingle too (0.75): "Single.as" becomes "Single" with a "._" file */
    CHECK(vfs_copy_("/MACFILES/Single.as", "/MACFILES/Copies", made, sizeof made, NULL, NULL) == 0);
    CHECK(!strcmp(made, "/MACFILES/Copies/Single") && vfs_stat(made, &d) == 0 && d.wrap == VFS_APPLEDOUBLE &&
          d.type == FOURCC("SNGL") && d.creator == FOURCC("ASGL") && d.size == 200 && d.rsrc_size == 600);
    CHECK(read_fork(made, VFS_RSRC, buf, sizeof buf) == 600 && is_pattern(buf, 600, 22));
    /* what it refuses, leaving nothing behind */
    CHECK(vfs_copy_("/MACFILES/Lonely", "/Ninefold HD", made, sizeof made, NULL, NULL) == E_RDONLY);
    CHECK(vfs_copy_("/MACFILES/Copies", "/MACFILES/Copies/Big", made, sizeof made, NULL, NULL) == E_INVAL);
    CHECK(vfs_copy_("/MACFILES/Copies", "/MACFILES/Copies", made, sizeof made, NULL, NULL) == E_INVAL);
    CHECK(vfs_copy_("/Ninefold HD/Read Me", "/MACFILES/Copies", made, sizeof made, NULL, NULL) == E_EXIST);
    CHECK(vfs_copy_("/Ninefold HD/Read Me", "/MACFILES/Copies/Read Me", made, sizeof made, NULL, NULL) == E_NOTDIR);
    CHECK(vfs_copy_("/Ninefold HD/Nothing", "/MACFILES/Copies", made, sizeof made, NULL, NULL) == E_NOENT);
    CHECK(vfs_copy_("/Ninefold HD", "/MACFILES/Copies", made, sizeof made, NULL, NULL) == E_INVAL);
    /* copies of a 16 MB image until the volume is full: the last is
     * refused before it starts and takes no space */
    int r = 0, k;
    char dir[64];
    for (k = 0; k < 6 && !r; k++) {
        snprintf(dir, sizeof dir, "/MACFILES/Copies/Full %d", k);
        CHECK(vfs_mkdir(dir) == 0);
        int64_t before = vfs_free_bytes(vfs_volume(0));
        r = vfs_copy_("/MACFILES/Images/HFSPlus.img", dir, made, sizeof made, NULL, NULL);
        CHECK(r == 0 || (r == E_NOSPC && vfs_free_bytes(vfs_volume(0)) == before && count(dir) == 0));
    }
    CHECK(r == E_NOSPC && k >= 2);
    for (int i = 0; i < k; i++) {                  /* make room again */
        snprintf(dir, sizeof dir, "/MACFILES/Copies/Full %d/HFSPlus.img", i);
        vfs_unlink(dir);
        snprintf(dir, sizeof dir, "/MACFILES/Copies/Full %d", i);
        CHECK(vfs_unlink(dir) == 0);
    }
    /* Duplicate: a copy beside it under a new name */
    CHECK(vfs_copy("/MACFILES/Copies/Read Me", "/MACFILES/Copies", "Read Me copy", made, sizeof made, NULL, NULL) == 0);
    CHECK(!strcmp(made, "/MACFILES/Copies/Read Me copy") && vfs_stat(made, &d) == 0 && d.type == FOURCC("TEXT") &&
          d.loc_v == 150);
    CHECK(vfs_copy("/MACFILES/Copies/Read Me", "/MACFILES/Copies", "bad:name", made, sizeof made, NULL, NULL) == E_INVAL);
    /* deleting: a file with its "._" file, a folder of 2000; the space comes back */
    int64_t f0 = vfs_free_bytes(vfs_volume(0));
    CHECK(vfs_delete("/MACFILES/Copies/Read Me copy") == 0 && vfs_stat("/MACFILES/Copies/Read Me copy", &d) == E_NOENT);
    CHECK(vfs_free_bytes(vfs_volume(0)) == f0 + 2 * 512);       /* both files' clusters */
    f0 = vfs_free_bytes(vfs_volume(0));
    CHECK(vfs_copy("/MACFILES/Copies/Many", "/MACFILES/Copies", "Many again", made, sizeof made, NULL, NULL) == 0);
    CHECK(count("/MACFILES/Copies/Many again") > 100);
    CHECK(vfs_delete("/MACFILES/Copies/Many again") == 0 && vfs_stat("/MACFILES/Copies/Many again", &d) == E_NOENT);
    CHECK(vfs_free_bytes(vfs_volume(0)) >= f0 - 4096);         /* less at most the folder's own growth */
    CHECK(vfs_delete("/Ninefold HD/Read Me") == E_RDONLY);
    CHECK(vfs_delete("/MACFILES") == E_INVAL && vfs_delete("/MACFILES/") == E_INVAL);
    CHECK(vfs_delete("/MACFILES/Copies/Nothing") == E_NOENT);
    /* the copy within the volume: a folder next to itself is fine */
    CHECK(vfs_copy_("/MACFILES/Copies/Apps", "/MACFILES/Copies/Big", made, sizeof made, NULL, NULL) == 0);
    CHECK(read_fork("/MACFILES/Copies/Big/Apps/Classic App", VFS_RSRC, buf, sizeof buf) == 3000);
}

/* The Raspberry Pi's start-up files are hidden at the top of the card, and only there. */
static void test_startup_files(void)
{
    struct vfs_dirent d;
    static const char *const names[] = { "CONFIG.TXT", "kernel8.img", "start4.elf", "fixup4.dat",
                                         "bcm2711-rpi-400.dtb", "LICENCE.broadcom" };
    printf("start-up files:\n");
    for (int i = 0; i < 6; i++) {
        char p[80];
        snprintf(p, sizeof p, "/boot/%s", names[i]);
        CHECK(vfs_write_file(p, "x", 1) == 0 && vfs_stat(p, &d) == 0 && d.hidden);
    }
    CHECK(vfs_mkdir("/boot/brcm") == 0 && vfs_mkdir("/boot/Safe") == 0);
    CHECK(vfs_write_file("/boot/Safe/config.txt", "x", 1) == 0 && vfs_write_file("/boot/my config.txt", "x", 1) == 0);
    nents = 0;
    CHECK(vfs_list("/MACFILES", collect, NULL) == 0);
    for (int i = 0; i < 6; i++)
        CHECK(find(names[i]) && find(names[i])->hidden);
    CHECK(find("brcm") && find("brcm")->hidden);
    CHECK(find("Safe") && !find("Safe")->hidden && find("my config.txt") && !find("my config.txt")->hidden);
    nents = 0;
    CHECK(vfs_list("/boot/Safe", collect, NULL) == 0 && find("config.txt") && !find("config.txt")->hidden);
    CHECK(vfs_stat("/boot/Safe/config.txt", &d) == 0 && !d.hidden);
    uint8_t b[4];
    CHECK(read_fork("/boot/config.txt", VFS_DATA, b, sizeof b) == 1);      /* hidden, not locked away */
}

static void test_random(void)           /* files written anywhere, for downloads */
{
    int err = 0;
    char b[8] = "";
    struct vfs_file *f = vfs_open_random("/boot/Safe/big.bin", 300000, true, &err);
    CHECK(f && !err && vfs_size(f) == 300000);
    if (!f)
        return;
    CHECK(vfs_seek(f, 299996) == 0 && vfs_write(f, "tail", 4) == 4 && vfs_write(f, "x", 1) < 0);
    CHECK(vfs_seek(f, 70000) == 0 && vfs_write(f, "middle", 6) == 6);
    CHECK(vfs_seek(f, 70003) == 0 && vfs_read(f, b, 3) == 3 && !memcmp(b, "dle", 3));
    CHECK(vfs_delete("/boot/Safe/big.bin") == E_BUSY);
    vfs_close(f);
    CHECK(!vfs_open_random("/boot/Safe/big.bin", 300001, true, &err) && err == E_EXIST);
    CHECK(!vfs_open_random("/boot/Safe/big.bin", 300001, false, &err) && err == E_RANGE);
    CHECK(!vfs_open_random("/boot/Safe/none.bin", 5, false, &err) && err == E_NOENT);
    f = vfs_open_random("/boot/Safe/big.bin", 300000, false, &err);
    CHECK(f && vfs_seek(f, 299996) == 0 && vfs_read(f, b, 4) == 4 && !memcmp(b, "tail", 4));
    if (f)
        vfs_close(f);
    CHECK(vfs_delete("/boot/Safe/big.bin") == 0);
}

int main(int argc, char **argv)
{
    if (argc != 2) { fprintf(stderr, "usage: test_vfs DIR\n"); return 2; }
    char p[512];
    snprintf(p, sizeof p, "%s/fat.img", argv[1]);
    if (!load_image(p)) { printf("vfs: no %s (mkfs.fat or mtools missing): skipped\n", p); return 0; }
    mem_dev.nblocks = img_len / 512;
    CHECK(vfs_mount_fat(&mem_dev) == 0);
    CHECK(vfs_volume(0)->writable);
    test_fat_mac();
    test_images();
    test_unmount();
    test_fuzz();
    test_rename();
    test_copy();
    test_startup_files();
    test_random();
    /* the volume as the tests left it, for fsck.fat and mtools */
    snprintf(p, sizeof p, "%s/after.img", argv[1]);
    FILE *out = fopen(p, "wb");
    CHECK(out && fwrite(img, 1, img_len, out) == img_len);
    if (out) fclose(out);
    if (fails) { printf("vfs: %d check(s) FAILED\n", fails); return 1; }
    printf("vfs: all checks passed\n");
    return 0;
}
