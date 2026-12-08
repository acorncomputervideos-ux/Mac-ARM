/* Host test for the File Manager (src/toolbox/filemgr.c), on a sample SD
 * card from tools/mksdimg.py: a writable FAT32 volume with Mac files
 * (AppleDouble and MacBinary) and an HFS Plus disk image on it.
 *
 *     test_filemgr SD.img
 *
 * Parameter blocks are built in guest memory, as a 68k program builds
 * them, and passed to fm_call. */
#include "vfs_shims.h"
#include "toolbox/filemgr.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

void guest_init(void *mem, uint32_t size);

enum { PB = 0x1000, NAME = 0x1100, NAME2 = 0x1200, SPEC = 0x1300, SPEC2 = 0x1380, FINFO = 0x1400, BUF = 0x10000 };
static struct fm_proc P;

static void setname(uint32_t a, const char *s)
{
    wr8(a, (uint8_t)strlen(s));
    memcpy(G(a + 1), s, strlen(s));
}
static bool name_is(uint32_t a, const char *s) { return rd8(a) == strlen(s) && !memcmp(G(a + 1), s, strlen(s)); }
static char *cname(uint32_t a)
{
    static char b[256];
    memcpy(b, G(a + 1), rd8(a));
    b[rd8(a)] = 0;
    return b;
}
static void pb(int16_t vref, const char *name)
{
    memset(G(PB), 0, 128);
    wr16(PB + 22, (uint16_t)vref);
    if (name) {
        setname(NAME, name);
        wr32(PB + 18, NAME);
    }
}
static OSErr call(uint16_t trap) { return fm_call(&P, trap, PB, 0); }
static OSErr hfs(uint16_t sel) { return fm_call(&P, 0xA260, PB, sel); }

static OSErr fopen_(int16_t vref, uint32_t dir, const char *name, int8_t perm, bool rsrc, int16_t *ref)
{
    pb(vref, name);
    wr8(PB + 27, (uint8_t)perm);
    wr32(PB + 48, dir);
    OSErr e = call(rsrc ? 0xA20A : 0xA200);
    *ref = (int16_t)rd16(PB + 24);
    return e;
}
static OSErr rw(int16_t ref, bool write, uint32_t buf, uint32_t n, uint16_t mode, int32_t off, uint32_t *act)
{
    pb(0, NULL);
    wr16(PB + 24, (uint16_t)ref);
    wr32(PB + 32, buf);
    wr32(PB + 36, n);
    wr16(PB + 44, mode);
    wr32(PB + 46, (uint32_t)off);
    OSErr e = call(write ? 0xA003 : 0xA002);
    *act = rd32(PB + 40);
    return e;
}
static OSErr fclose_(int16_t ref)
{
    pb(0, NULL);
    wr16(PB + 24, (uint16_t)ref);
    return call(0xA001);
}
static OSErr cat(int16_t vref, uint32_t dir, const char *name, int16_t idx)
{
    pb(vref, name);
    if (!name) {
        wr32(PB + 18, NAME);
        wr8(NAME, 0);
    }
    wr16(PB + 28, (uint16_t)idx);
    wr32(PB + 48, dir);
    return hfs(9);
}
static uint32_t read_volume(const char *path, enum vfs_fork fork, uint8_t *out, uint32_t cap)
{
    int e;
    struct vfs_file *f = vfs_open(path, fork, &e);
    if (!f)
        return 0xffffffff;
    int n = vfs_read(f, out, cap);
    vfs_close(f);
    return (uint32_t)n;
}

static void test_volumes(void)
{
    /* the default directory: the application's folder, as a working directory */
    pb(0, NULL);
    wr32(PB + 18, NAME);
    CHECK(call(0xA014) == noErr && name_is(NAME, "NINEBOOT"), "GetVol: %s", cname(NAME));
    int16_t wd = (int16_t)rd16(PB + 22);
    CHECK(wd <= -32000, "GetVol gives a working directory (%d)", wd);
    pb(wd, NULL);
    CHECK(hfs(7) == noErr && (int16_t)rd16(PB + 32) == -1 && rd32(PB + 48) > 2, "GetWDInfo: vol %d dir %u",
          (int16_t)rd16(PB + 32), rd32(PB + 48));
    uint32_t home = rd32(PB + 48);
    pb(0, NULL);
    CHECK(call(0xA214) == noErr && rd32(PB + 48) == home && (int16_t)rd16(PB + 32) == -1, "HGetVol");
    CHECK(cat(0, 0, NULL, -1) == noErr && name_is(NAME, "Mac Files") && rd32(PB + 48) == home &&
          rd32(PB + 100) == 2 && rd8(PB + 30) == 0x10, "the default folder: %s, parent %u", cname(NAME), rd32(PB + 100));

    /* volumes by index: the card, the disk image */
    pb(0, NULL);
    wr32(PB + 18, NAME);
    wr16(PB + 28, 1);
    CHECK(call(0xA207) == noErr && name_is(NAME, "NINEBOOT") && (int16_t)rd16(PB + 22) == -1 &&
          rd16(PB + 38) == 0 && rd32(PB + 48) * rd16(PB + 46) > 40u << 20, "HGetVInfo 1: %s, %u x %u",
          cname(NAME), rd16(PB + 46), rd32(PB + 48));
    wr16(PB + 28, 2);
    CHECK(call(0xA207) == noErr && name_is(NAME, "Sample Disk") && (rd16(PB + 38) & 0x8000), "HGetVInfo 2: %s",
          cname(NAME));
    wr16(PB + 28, 9);
    CHECK(call(0xA207) == nsvErr, "no volume 9");
    pb(0, "Sample Disk:");
    CHECK(call(0xA007) == noErr && (int16_t)rd16(PB + 22) == -2, "GetVInfo by name");
}

static void test_files(void)
{
    static uint8_t data[5000], back[8000];
    for (int i = 0; i < 5000; i++)
        data[i] = (uint8_t)(i * 7 + i / 300);
    int16_t ref, ref2;
    uint32_t act;

    pb(0, "Test File");
    CHECK(call(0xA008) == noErr, "Create");
    CHECK(call(0xA008) == dupFNErr, "Create again: dupFNErr");
    CHECK(fopen_(0, 0, "Test File", 3, false, &ref) == noErr && ref > 0, "Open read/write");
    CHECK(fopen_(0, 0, "Test File", 3, false, &ref2) == opWrErr && ref2 == ref, "a second writer: opWrErr, its refnum");
    memcpy(G(BUF), data, 5000);
    CHECK(rw(ref, true, BUF, 5000, 1, 0, &act) == noErr && act == 5000, "Write");
    pb(0, NULL);
    wr16(PB + 24, (uint16_t)ref);
    CHECK(call(0xA011) == noErr && rd32(PB + 28) == 5000, "GetEOF");
    memset(G(BUF), 0, 100);
    CHECK(rw(ref, false, BUF, 10, 1, 100, &act) == noErr && act == 10 && !memcmp(G(BUF), data + 100, 10), "Read at 100");
    CHECK(rw(ref, false, BUF, 10, 0, 0, &act) == noErr && !memcmp(G(BUF), data + 110, 10), "Read at the mark");
    CHECK(rw(ref, false, BUF, 100, 2, -20, &act) == eofErr && act == 20, "Read past the end: eofErr, 20 bytes");
    /* newline mode: up to the first byte that is data[130] */
    uint8_t nl = data[130];
    int at = 120;
    while (data[at] != nl)
        at++;
    CHECK(rw(ref, false, BUF, 1000, (uint16_t)(nl << 8 | 0x80 | 1), 120, &act) == noErr && act == (uint32_t)(at - 120 + 1),
          "newline mode: %u bytes, want %d", act, at - 120 + 1);
    pb(0, NULL);
    wr16(PB + 24, (uint16_t)ref);
    CHECK(call(0xA018) == noErr && rd32(PB + 46) == (uint32_t)at + 1, "GetFPos");
    CHECK(fclose_(ref) == noErr, "Close");
    CHECK(fclose_(ref) == rfNumErr, "Close twice: rfNumErr");
    CHECK(read_volume("/NINEBOOT/Mac Files/Test File", VFS_DATA, back, sizeof back) == 5000 && !memcmp(back, data, 5000),
          "on the volume after Close");

    /* read-only, SetEOF refused; Finder info; the resource fork */
    CHECK(fopen_(0, 0, "Test File", 1, false, &ref) == noErr, "Open read-only");
    CHECK(rw(ref, true, BUF, 1, 1, 0, &act) == wrPermErr, "Write to it: wrPermErr");
    CHECK(rw(ref, false, BUF, 5000, 1, 0, &act) == noErr && act == 5000 && !memcmp(G(BUF), data, 5000), "Read it all");
    fclose_(ref);
    pb(0, "Test File");
    CHECK(call(0xA00C) == noErr && rd32(PB + 54) == 5000 && rd32(PB + 64) == 0, "GetFInfo: sizes");
    wr32(PB + 32, 0x54455854);                  /* TEXT */
    wr32(PB + 36, 0x4E664A74);                  /* NfJt */
    CHECK(call(0xA00D) == noErr, "SetFInfo");
    struct vfs_dirent d;
    CHECK(!vfs_stat("/NINEBOOT/Mac Files/Test File", &d) && d.type == 0x54455854 && d.creator == 0x4E664A74,
          "type and creator in its \"._\" file");
    CHECK(fopen_(0, 0, "Test File", 3, true, &ref) == noErr, "OpenRF");
    CHECK(rw(ref, true, BUF + 1000, 300, 1, 0, &act) == noErr, "write the resource fork");
    pb(0, NULL);
    wr16(PB + 24, (uint16_t)ref);
    wr32(PB + 28, 256);
    CHECK(call(0xA012) == noErr, "SetEOF 256");
    fclose_(ref);
    CHECK(!vfs_stat("/NINEBOOT/Mac Files/Test File", &d) && d.rsrc_size == 256 && d.type == 0x54455854 && d.size == 5000,
          "resource fork %llu bytes, type kept, data fork kept", (unsigned long long)d.rsrc_size);
    CHECK(read_volume("/NINEBOOT/Mac Files/Test File", VFS_RSRC, back, sizeof back) == 256 &&
          !memcmp(back, data + 1000, 256), "the resource fork's bytes");

    /* a file that came as MacBinary can be read, not written */
    CHECK(fopen_(0, 0, "Mac Note", 0, false, &ref) == noErr, "Open a MacBinary file (fsCurPerm)");
    pb(0, NULL);
    wr16(PB + 24, (uint16_t)ref);
    wr32(PB + 18, NAME);
    CHECK(hfs(8) == noErr && !(rd16(PB + 36) & 0x0100) && name_is(NAME, "Mac Note"), "GetFCBInfo: read-only, %s",
          cname(NAME));
    fclose_(ref);
    CHECK(fopen_(0, 0, "Mac Note", 3, false, &ref) == wPrErr, "MacBinary for writing: wPrErr");
    CHECK(fopen_(0, 0, "Sample App", 1, true, &ref) == noErr, "the AppleDouble resource fork");
    pb(0, NULL);
    wr16(PB + 24, (uint16_t)ref);
    CHECK(call(0xA011) == noErr && rd32(PB + 28) > 1000, "its size: %u", rd32(PB + 28));
    fclose_(ref);
}

static void test_catalog(void)
{
    /* the folder, entry by entry, in the catalog's order */
    char seen[16][40];
    int n = 0;
    for (int i = 1; n < 16 && cat(0, 0, NULL, (int16_t)i) == noErr; i++)
        snprintf(seen[n++], 40, "%s", cname(NAME));
    CHECK(n == 5, "%d entries in Mac Files", n);
    CHECK(n == 5 && !strcmp(seen[0], "Custom Icon") && !strcmp(seen[1], "Mac Note") && !strcmp(seen[2], "Sample App") &&
          !strcmp(seen[4], "Test File"), "sorted: %s, %s, %s, %s, %s", seen[0], seen[1], seen[2], seen[3], seen[4]);
    CHECK(cat(0, 0, "Sample App", 0) == noErr && rd32(PB + 32) == 0x4150504C && rd32(PB + 36) == 0x4E465341 &&
          (int16_t)rd16(PB + 42) == 100 && rd32(PB + 64) > 1000, "GetCatInfo: APPL NFSA at (100, 300)");
    uint32_t home = rd32(PB + 100);
    CHECK(cat(0, 0, "Nothing", 0) == fnfErr, "fnfErr");
    CHECK(cat(-1, 0, "Mac Files:Sample App", 0) == nsvErr, "a name with a colon inside is a full path");
    CHECK(cat(0, 0, "NINEBOOT:Mac Files:Sample App", 0) == noErr, "a full path");
    CHECK(cat(-1, 2, ":Mac Files:Sample App", 0) == noErr && rd32(PB + 100) == home, "a partial path");
    CHECK(cat(0, 0, "::Mac Documents:Recipe", 0) == noErr, "'::' goes up");
    CHECK(cat(0, 0, ":Sample App:x", 0) == dirNFErr, "a file is not a folder");

    /* folders: create, move into, rename, make specs */
    pb(0, "Sub");
    CHECK(hfs(6) == noErr, "DirCreate");
    uint32_t sub = rd32(PB + 48);
    CHECK(sub > 2 && cat(0, 0, "Sub", 0) == noErr && rd32(PB + 48) == sub && rd16(PB + 52) == 0, "its ID %u, empty", sub);
    pb(0, "Test File");
    wr32(PB + 36, sub);
    CHECK(hfs(5) == noErr, "CatMove into Sub");
    CHECK(cat(0, 0, ":Sub:Test File", 0) == noErr && rd32(PB + 100) == sub, "moved");
    pb(0, ":Sub:Test File");
    setname(NAME2, "Renamed");
    wr32(PB + 28, NAME2);
    CHECK(call(0xA00B) == noErr, "Rename");
    CHECK(fm_make_spec(&P, 0, (int32_t)sub, (setname(NAME, "Renamed"), NAME), SPEC) == noErr &&
          (int16_t)rd16(SPEC) == -1 && rd32(SPEC + 2) == sub && name_is(SPEC + 6, "Renamed"), "FSMakeFSSpec");
    CHECK(fm_make_spec(&P, 0, 0, (setname(NAME, ":Sub:New"), NAME), SPEC2) == fnfErr && rd32(SPEC2 + 2) == sub &&
          name_is(SPEC2 + 6, "New"), "FSMakeFSSpec for a file not there yet: fnfErr, filled in");
    CHECK(fm_make_spec(&P, 0, 0, (setname(NAME, ":Nowhere:New"), NAME), SPEC2) == dirNFErr, "dirNFErr");
    CHECK(fm_make_spec(&P, 0, 0, (setname(NAME, ":Sub:New"), NAME), SPEC2) == fnfErr &&
          fm_spec_create(&P, SPEC2, 0x4E664A74, 0x54455854) == noErr, "FSpCreate");
    int16_t ref;
    uint32_t act;
    CHECK(fm_spec_open(&P, SPEC2, false, 3, &ref) == noErr, "FSpOpenDF");
    memcpy(G(BUF), "new contents", 12);
    rw(ref, true, BUF, 12, 1, 0, &act);
    fclose_(ref);
    CHECK(fm_spec_get_finfo(&P, SPEC2, FINFO) == noErr && rd32(FINFO) == 0x54455854, "FSpGetFInfo");
    CHECK(fm_spec_exchange(&P, SPEC, SPEC2) == noErr, "FSpExchangeFiles");
    static uint8_t back[8000];
    CHECK(read_volume("/NINEBOOT/Mac Files/Sub/Renamed", VFS_DATA, back, sizeof back) == 12 && !memcmp(back, "new contents", 12),
          "the contents changed places");
    CHECK(read_volume("/NINEBOOT/Mac Files/Sub/New", VFS_DATA, back, sizeof back) == 5000, "both ways");
    CHECK(fm_spec_delete(&P, SPEC2) == noErr && fm_spec_get_finfo(&P, SPEC2, FINFO) == fnfErr, "FSpDelete");
    pb(0, "Sub");
    CHECK(call(0xA009) == fBsyErr, "a folder with something in it: fBsyErr");
    CHECK(fm_spec_open(&P, SPEC, false, 1, &ref) == noErr && fm_spec_delete(&P, SPEC) == fBsyErr, "an open file: fBsyErr");
    fclose_(ref);
    pb(0, "Sub");
    CHECK(fm_spec_delete(&P, SPEC) == noErr && call(0xA009) == noErr, "delete the file, then the folder");

    /* a name longer than 31 characters: shortened, and it still opens */
    vfs_write_file("/NINEBOOT/Mac Files/A file with a name much longer than HFS allows", "x", 1);
    fm_changed();
    bool found = false;
    for (int i = 1; cat(0, 0, NULL, (int16_t)i) == noErr; i++)
        if (rd8(NAME) == 31 && rd8(NAME + 26) == '#') {
            found = true;
            char nm[64];
            snprintf(nm, sizeof nm, "%s", cname(NAME));
            CHECK(fopen_(0, 0, nm, 1, false, &ref) == noErr, "open \"%s\"", nm);
            fclose_(ref);
        }
    CHECK(found, "the long name, shortened");

    /* the HFS Plus disk: read, not write */
    CHECK(cat(0, 0, "Sample Disk:Goodies:Notes", 0) == noErr && rd32(PB + 64) > 0 && rd32(PB + 32) == 0x54455854,
          "a file on the HFS Plus image");
    CHECK(fopen_(0, 0, "Sample Disk:Read Me", 3, false, &ref) == wPrErr, "HFS: write permission refused");
    CHECK(fopen_(0, 0, "Sample Disk:Read Me", 0, false, &ref) == noErr, "HFS: fsCurPerm reads");
    CHECK(rw(ref, false, BUF, 200, 1, 0, &act) == eofErr && act > 20 && !memcmp(G(BUF), "This is a Mac disk image", 24),
          "its text");
    fclose_(ref);
    pb(0, "Sample Disk:New");
    CHECK(call(0xA008) == wPrErr, "HFS: Create refused");

    /* working directories and SetVol */
    pb(-1, "Mac Documents");
    wr32(PB + 28, 0x4E696E65);
    CHECK(hfs(1) == noErr, "OpenWD");
    int16_t wd = (int16_t)rd16(PB + 22);
    CHECK(cat(wd, 0, "Recipe", 0) == noErr, "a file by working directory");
    pb(wd, NULL);
    CHECK(call(0xA015) == noErr, "SetVol to it");
    CHECK(cat(0, 0, "Shopping List", 0) == noErr, "the new default");
    pb(0, NULL);
    CHECK(call(0xA014) == noErr && (int16_t)rd16(PB + 22) == wd, "GetVol");
    pb(-1, "Mac Files");
    CHECK(call(0xA215) == noErr && cat(0, 0, "Sample App", 0) == noErr, "HSetVol by name");
}

static void test_end(void)
{
    /* written but not closed: fm_proc_end writes it back */
    int16_t ref;
    uint32_t act;
    pb(0, "Unclosed");
    call(0xA008);
    CHECK(fopen_(0, 0, "Unclosed", 3, false, &ref) == noErr, "open");
    memcpy(G(BUF), "kept", 4);
    rw(ref, true, BUF, 4, 1, 0, &act);
    fm_proc_end(&P);
    uint8_t back[8];
    CHECK(read_volume("/NINEBOOT/Mac Files/Unclosed", VFS_DATA, back, sizeof back) == 4 && !memcmp(back, "kept", 4),
          "written back when the application ended");
    CHECK(fclose_(ref) == rfNumErr, "and closed");
}

int main(int argc, char **argv)
{
    if (argc != 2) { fprintf(stderr, "usage: test_filemgr SD.img\n"); return 2; }
    if (!load_image(argv[1])) { printf("filemgr: no %s\n", argv[1]); return 1; }
    mem_dev.nblocks = img_len / 512;
    uint32_t first = img[0x1be + 8] | img[0x1be + 9] << 8 | img[0x1be + 10] << 16 | (uint32_t)img[0x1be + 11] << 24;
    uint32_t count = img[0x1be + 12] | img[0x1be + 13] << 8 | img[0x1be + 14] << 16 | (uint32_t)img[0x1be + 15] << 24;
    CHECK(vfs_mount_fat(blockdev_partition(&mem_dev, "sd0p1", first, count)) == 0, "mount the card");
    CHECK(vfs_mount_image("/NINEBOOT/Mac Disk.img") >= 0, "mount the disk image");
    guest_init(calloc(1, 1 << 20), 1 << 20);
    fm_proc_init(&P, "/NINEBOOT/Mac Files");
    test_volumes();
    test_files();
    test_catalog();
    test_end();
    /* the FAT volume as the tests left it, for fsck.fat */
    char out[512];
    snprintf(out, sizeof out, "%s.p1", argv[1]);
    FILE *f = fopen(out, "wb");
    CHECK(f && fwrite(img + (size_t)first * 512, 512, count, f) == count, "write %s", out);
    if (f)
        fclose(f);
    if (fails) { printf("filemgr: %d check(s) FAILED\n", fails); return 1; }
    printf("filemgr: all checks passed\n");
    return 0;
}
