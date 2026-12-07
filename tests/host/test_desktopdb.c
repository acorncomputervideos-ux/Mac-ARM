/* Host test of the desktop database (src/toolbox/desktopdb.c), original
 * code. It scans the FAT32 volume mk_mac_tests.py makes (its Desktop/
 * folder: applications and documents in different folders) and the HFS
 * disk images on it, through the real VFS and Resource Manager.
 *
 *     test_desktopdb DIR        (DIR/fat.img)
 */
#include "vfs_shims.h"
#include "toolbox/desktopdb.h"

uint64_t timer_us(void) { return 0; }

static int fails;
#define CHECK(c) do { if (!(c)) { printf("  FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
#define T(s) FOUR_CC((s)[0], (s)[1], (s)[2], (s)[3])

/* The colour in the middle of an icon (the fixtures are solid squares). */
static uint32_t middle(uint32_t creator, const char *type)
{
    struct icon32 ic;
    if (!dt_get_icon(creator, T(type), -1, &ic))
        return 0xdeadbeef;
    return ic.px[16 * ICON_SIZE + 16];
}

static bool appl_is(const char *creator, const char *want)
{
    char path[512];
    if (!dt_get_appl(T(creator), 0, path, sizeof path))
        return want == NULL;
    if (!want || strcmp(path, want)) {
        printf("  %s is at %s\n", creator, path);
        return false;
    }
    return true;
}

static int scan_all(void)
{
    int steps = 0, n;
    while ((n = dt_step(3)) > 0)
        steps += n;
    return steps;
}

int main(int argc, char **argv)
{
    if (argc != 2) { fprintf(stderr, "usage: test_desktopdb DIR\n"); return 2; }
    char p[512];
    snprintf(p, sizeof p, "%s/fat.img", argv[1]);
    if (!load_image(p)) { printf("desktopdb: no %s (mkfs.fat or mtools missing): skipped\n", p); return 0; }
    mem_dev.nblocks = img_len / 512;
    uint32_t size = 4u << 20;
    guest_init(calloc(1, size), size);
    InitZone(0x1000, size, 64);
    CHECK(vfs_mount_fat(&mem_dev) == 0);

    /* the card alone */
    CHECK(dt_scanning() && appl_is("WRTR", NULL));                 /* nothing known yet */
    uint32_t g0 = dt_generation();
    int folders = scan_all();
    struct dt_stats st;
    dt_stats(&st);
    printf("desktopdb: /MACFILES: %d folders scanned, %d applications, %d left out\n", folders, st.apps, st.skipped);
    CHECK(!dt_scanning() && st.volumes == 1 && st.pending == 0 && st.folders == folders);
    CHECK(folders > 40 && folders < 100);
    CHECK(dt_generation() != g0);

    /* where the applications are: the shallower copy of Writer is found first */
    CHECK(appl_is("WRTR", "/MACFILES/Desktop/Spare/Writer 2"));
    CHECK(appl_is("PNTR", "/MACFILES/Desktop/Painter.bin"));          /* MacBinary */
    CHECK(appl_is("NOBN", "/MACFILES/Desktop/No Bundle App"));         /* no bundle: still an application */
    CHECK(appl_is("BLNK", "/MACFILES/Desktop/Blank Creator App"));     /* blank creator: the bundle's owner */
    CHECK(appl_is("BRKN", "/MACFILES/Desktop/Broken App"));            /* a damaged resource fork */
    CHECK(appl_is("PLAN", "/MACFILES/Plain App"));
    CHECK(appl_is("SECR", NULL));                                      /* in a folder named ".hidden" */
    CHECK(appl_is("DEEP", NULL));                                      /* deeper than DT_MAX_DEPTH */
    CHECK(appl_is("NONE", NULL));
    CHECK(st.skipped >= 1);

    /* icons the bundles give documents */
    CHECK(middle(T("WRTR"), "WDOC") == 0x0000ff);                      /* Writer 2's */
    CHECK(middle(T("WRTR"), "WOLD") == 0xdeadbeef);                    /* a type with no icon */
    CHECK(middle(T("WRTR"), "APPL") == 0xff0000);
    CHECK(middle(T("PNTR"), "WPIC") == 0x0000ff && middle(T("PNTR"), "APPL") == 0xffff00);
    CHECK(middle(T("BLNK"), "BDOC") == 0x00ff00);
    CHECK(middle(T("NOBN"), "APPL") == 0xdeadbeef && middle(T("BRKN"), "APPL") == 0xdeadbeef);
    CHECK(middle(T("WRTR"), "WDOC") == 0x0000ff);                      /* again, from the cache */
    CHECK(middle(0, "WDOC") == 0xdeadbeef && middle(T("WRTR"), "\0\0\0\0") == 0xdeadbeef);

    /* adding what it knows changes nothing; a document is not an application */
    struct vfs_dirent d;
    uint32_t g1 = dt_generation();
    CHECK(vfs_stat("/MACFILES/Desktop/Spare/Writer 2", &d) == 0 &&
          dt_add_appl("/MACFILES/Desktop/Spare/Writer 2", &d) == T("WRTR") && dt_generation() == g1);
    CHECK(vfs_stat("/MACFILES/Desktop/Documents/Letter", &d) == 0 &&
          dt_add_appl("/MACFILES/Desktop/Documents/Letter", &d) == 0 && dt_generation() == g1);

    /* an application that goes away is forgotten; the other copy takes over */
    CHECK(vfs_unlink("/MACFILES/Desktop/Spare/Writer 2") == 0);
    CHECK(appl_is("WRTR", "/MACFILES/Desktop/Apps/Deep/Nested/Writer"));
    CHECK(dt_generation() != g1);
    CHECK(middle(T("WRTR"), "WDOC") == 0x00ff00);                      /* not the cached blue */
    dt_stats(&st);
    int apps_before = st.apps;

    /* volumes mounted later are scanned too */
    int a = vfs_mount_image("/MACFILES/Images/HFSPlus.img");
    int b = vfs_mount_image("/MACFILES/Images/Classic.image");
    int c = vfs_mount_image("/MACFILES/Images/Partitioned.img");
    CHECK(a > 0 && c > a);                                          /* Classic.image needs hfsutils */
    CHECK(dt_scanning());
    folders = scan_all();
    dt_stats(&st);
    printf("desktopdb: then %d folders on %d disk images, %d applications in all\n", folders, vfs_volume_count() - 1,
           st.apps);
    CHECK(st.volumes == vfs_volume_count() && !dt_scanning());
    CHECK(appl_is("TINY", "/Ninefold HD/Apps/Tiny App"));             /* on another volume */
    CHECK(middle(T("TINY"), "APPL") == 0xdeadbeef);                    /* its fork is not a resource file */
    if (b > 0) {                         /* made by hfsutils, when installed; the card has a MacBinary copy */
        char at[512];
        CHECK(appl_is("CLAP", "/MACFILES/Classic.bin"));
        CHECK(dt_get_appl(T("CLAP"), b, at, sizeof at) && !strcmp(at, "/Classic Disk/Stuff/Classic App"));
    }
    CHECK(st.apps == apps_before + 1 + (b > 0));

    /* preferring a volume: Writer on the card, asked for from the image */
    char path[512];
    CHECK(dt_get_appl(T("WRTR"), a, path, sizeof path) && !strcmp(path, "/MACFILES/Desktop/Apps/Deep/Nested/Writer"));
    CHECK(dt_get_appl(T("TINY"), 0, path, sizeof path) && !strcmp(path, "/Ninefold HD/Apps/Tiny App"));
    CHECK(!dt_get_appl(T("TINY"), 0, path, 1) || path[0] == 0);        /* a short buffer stays a string */

    dt_reset();
    dt_stats(&st);
    CHECK(st.apps == 0 && st.folders == 0 && dt_scanning());           /* starts again */
    CHECK(scan_all() > 0 && appl_is("TINY", "/Ninefold HD/Apps/Tiny App"));
    dt_reset();
    while (dt_step(100) > 0) { }
    dt_reset();
    (void)dt_scanning();

    if (fails) { printf("desktopdb: %d check(s) FAILED\n", fails); return 1; }
    printf("desktopdb: all checks passed\n");
    return 0;
}
