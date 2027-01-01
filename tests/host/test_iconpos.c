/* Host test of the icon position store (src/ui/iconpos.c), original code.
 * It saves to and reads back from ninefold/positions.txt on the FAT32
 * volume mk_mac_tests.py makes, through the real VFS.
 *
 *     test_iconpos DIR        (DIR/fat.img)
 */
#include "vfs_shims.h"
#include "ui/iconpos.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("  FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

static bool at(const char *path, int h, int v)
{
    int16_t x, y;
    return iconpos_get(path, &x, &y) && x == h && y == v;
}

int main(int argc, char **argv)
{
    if (argc != 2) { fprintf(stderr, "usage: test_iconpos DIR\n"); return 2; }
    char p[512];
    snprintf(p, sizeof p, "%s/fat.img", argv[1]);
    if (!load_image(p)) { printf("iconpos: no %s (mkfs.fat or mtools missing): skipped\n", p); return 0; }
    mem_dev.nblocks = img_len / 512;
    int16_t h, v;
    CHECK(!iconpos_get("/MACFILES/x", &h, &v) && iconpos_count() == 0);   /* no volume yet */
    CHECK(vfs_mount_fat(&mem_dev) == 0);

    /* no file yet: nothing known */
    CHECK(iconpos_count() == 0 && !iconpos_get("/MACFILES/Read Me", &h, &v));
    CHECK(iconpos_save() == 0);                                     /* nothing to write */
    iconpos_set("/MACFILES/F", 1, 2), iconpos_set("/MACFILES/F/in", 3, 4), iconpos_drop("/MACFILES/F"), iconpos_drop("/MACFILES/none");
    CHECK(!iconpos_get("/MACFILES/F", &h, &v) && iconpos_get("/MACFILES/F/in", &h, &v) && h == 3);
    iconpos_drop("/MACFILES/F/in");
    CHECK(iconpos_count() == 0);
    CHECK(vfs_stat(ICONPOS_FILE, &(struct vfs_dirent){ 0 }) == E_NOENT);

    iconpos_set("/MACFILES/Read Me", 10, 20);
    iconpos_set("/MACFILES/Folder", -5, 300);
    iconpos_set("/MACFILES/Folder/Inside", 7, 8);
    iconpos_set("/MACFILES/Folder/Deeper/x", 1, 2);
    iconpos_set("/MACFILES/Folder2", 3, 4);                           /* not inside "Folder" */
    iconpos_set("/Ninefold HD/Read Me", 100, 200);                    /* any volume, read-only ones too */
    iconpos_set("/MACFILES/Read Me", 11, 21);                         /* replaced */
    iconpos_set("/MACFILES/bad\nname", 1, 1);                         /* refused */
    iconpos_set("relative", 1, 1);                                    /* refused */
    CHECK(iconpos_count() == 6);
    CHECK(at("/MACFILES/Read Me", 11, 21) && at("/MACFILES/Folder", -5, 300));

    /* saved, then read back from the file */
    CHECK(iconpos_save() == 0);
    iconpos_reset();
    CHECK(iconpos_count() == 6);
    CHECK(at("/MACFILES/Read Me", 11, 21) && at("/MACFILES/Folder", -5, 300) && at("/MACFILES/Folder/Inside", 7, 8) &&
          at("/Ninefold HD/Read Me", 100, 200) && at("/MACFILES/Folder2", 3, 4));

    /* a move: what is inside keeps its place under the new path; the item
     * itself is placed afresh in its new folder */
    iconpos_moved("/MACFILES/Folder", "/MACFILES/Images/Moved");
    CHECK(!iconpos_get("/MACFILES/Folder", &h, &v) && !iconpos_get("/MACFILES/Images/Moved", &h, &v));
    CHECK(at("/MACFILES/Images/Moved/Inside", 7, 8) && at("/MACFILES/Images/Moved/Deeper/x", 1, 2));
    CHECK(at("/MACFILES/Folder2", 3, 4));
    /* a delete: it and what is inside it */
    iconpos_forget("/MACFILES/Images/Moved");
    CHECK(!iconpos_get("/MACFILES/Images/Moved/Inside", &h, &v) && iconpos_count() == 3);
    CHECK(iconpos_save() == 0);
    iconpos_reset();
    CHECK(iconpos_count() == 3 && at("/MACFILES/Folder2", 3, 4));

    /* a damaged file: bad lines are skipped */
    const char *junk = "# comment\n12 x /a\n5 6 /good path\n7 8\n9 10 relative\n\n-3 -4 /negative\n99999 1 /too big\n";
    CHECK(vfs_write_file(ICONPOS_FILE, junk, (uint32_t)strlen(junk)) == 0);
    iconpos_reset();
    CHECK(iconpos_count() == 2 && at("/good path", 5, 6) && at("/negative", -3, -4));

    /* the limit: the oldest go */
    for (int i = 0; i < ICONPOS_MAX + 10; i++) {
        snprintf(p, sizeof p, "/MACFILES/many/item %d", i);
        iconpos_set(p, (int16_t)i, 0);
    }
    CHECK(iconpos_count() == ICONPOS_MAX && at("/MACFILES/many/item 4105", 4105, 0));
    CHECK(iconpos_save() == 0);
    iconpos_reset();
    CHECK(iconpos_count() == ICONPOS_MAX);
    iconpos_reset();

    if (fails) { printf("iconpos: %d check(s) FAILED\n", fails); return 1; }
    printf("iconpos: all checks passed\n");
    return 0;
}
