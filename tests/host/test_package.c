/* Packages (src/kernel/package.inc) on a card in memory: installed, replaced
 * by a newer one with the power cut after every write in turn and with every
 * write refused in turn, damaged, and removed. The card, the power and the
 * start-ups are test_update.c's.   test_package FOLDER (mk_package_tests.py) */
#define main update_main
#include "test_update.c"
#undef main
#include "package.h"

static const char *const files[] = { "Applications/Clockwork", "Applications/._Clockwork", "Applications/Clockwork Files/Old", "Applications/Clockwork Files/New/Deep" };
static bool is(const char *which)               /* all of that version, and nothing of the other */
{
    bool ok = same("Applications/Other", "base");
    for (size_t i = 0; i < 4; i++)
        ok &= same(files[i], which);
    return ok;
}
/* The newer, but the card wouldn't let go of a file only the older had. */
static bool nearly(void)
{
    bool ok = same(files[2], "one");
    for (size_t i = 0; i < 4; i++)
        ok &= i == 2 || same(files[i], "two");
    return ok;
}
static bool open_now;
static bool running(const char *p) { return open_now && !strcmp(p, "/boot/Applications/Clockwork"); }
static char why[160];
static int put_in(const char *path)
{
    package_install(path, running);
    uint32_t a, b;
    CHECK(!package_busy(&a, &b));
    return package_result(why);
}

static int first(int unused)
{
    (void)unused;
    struct package_info in;
    CHECK(!package_look("/boot/Documents/one.nfapp", &in, why) && !strcmp(in.name, "Clockwork") && !strcmp(in.version, "1.0") && !in.have[0]);
    CHECK(!strcmp(in.by, "Indigo Computers") && !strcmp(in.notes, "It ticks\nIt tocks\n") && !strcmp(in.opens, files[0]) && in.files == 2);
    CHECK(package_installed(0, &in) == E_NOENT && is("none"));
    CHECK(!put_in("/boot/Documents/one.nfapp") && is("one"));
    CHECK(!package_look("/boot/Documents/two.nfapp", &in, why) && !strcmp(in.have, "1.0"));
    CHECK(!package_installed(0, &in) && !strcmp(in.version, "1.0") && package_installed(1, &in) == E_NOENT);
    CHECK(put_in("/boot/Documents/later.nfapp") && strstr(why, "needs Ninefold 99.0") && is("one"));
    CHECK(put_in("/boot/Applications/Other") && why[0] && is("one"));
    open_now = true;
    CHECK(put_in("/boot/Documents/two.nfapp") == E_BUSY && strstr(why, "Quit it") && is("one"));
    CHECK(package_remove("Clockwork", running, why) == E_BUSY && is("one"));
    sound();
    return 0;
}
static int second(int n)                        /* as `installing` */
{
    left = n >= 0 ? n : -1;
    once = n < -1 ? -2 - n : -1;
    int r = put_in("/boot/Documents/two.nfapp");
    if (n == -1)
        CHECK(!r && is("two"));
    if (n < -1) {                               /* one write failed: it is all one or all the other */
        bool near = nearly();
        CHECK(r ? is("one") : is("two") || near);
        if (!is("one") && !is("two") && !near)
            fprintf(stderr, "  write %d failed: %d %s\n", -2 - n, r, why);
        left = once = -1;
        package_finish();
        CHECK(is("one") || is("two") || near);
        sound();
    }
    return 0;
}
static int after(int n)
{
    struct package_info in;
    left = n;
    package_finish();
    if (n >= 0)
        return 0;
    bool two = is("two");
    for (size_t i = 0; i < 4 && !two && !is("one"); i++)
        fprintf(stderr, "  %s: %s%s\n", files[i], same(files[i], "one") ? "old " : "", same(files[i], "two") ? "new" : "");
    CHECK(two || is("one"));
    CHECK(!package_installed(0, &in) && !strcmp(in.version, two ? "2.0" : "1.0") && package_installed(1, &in) == E_NOENT);
    CHECK(!package_finish() && vfs_stat("/boot/ninefold/Installing", &(struct vfs_dirent){ 0 }) == E_NOENT);
    sound();
    return two;
}
static int away(int unused)
{
    (void)unused;
    struct package_info in;
    CHECK(!package_remove("Clockwork", running, why) && is("none") && package_installed(0, &in) == E_NOENT);
    CHECK(package_remove("Clockwork", running, why) && package_remove("../kernel8", running, why));
    /* withdrawn ones go, and nothing else does */
    CHECK(!vfs_write_file("/boot/Applications/Hellcat", "x", 1) && !vfs_write_file("/boot/Applications/._Hellcat", "y", 1) && !vfs_write_file("/boot/Applications/Hellcat Notes", "z", 1));
    vfs_mkdir("/boot/ninefold/Preferences");
    CHECK(!vfs_write_file("/boot/ninefold/Preferences/Hellcat", "k", 1));
    for (int i = 0; i < 2; i++)
        package_retired();
    struct vfs_dirent d;
    CHECK(vfs_stat("/boot/Applications/Hellcat", &d) == E_NOENT && vfs_stat("/boot/Applications/._Hellcat", &d) == E_NOENT && vfs_stat("/boot/ninefold/Preferences/Hellcat", &d) == E_NOENT && !vfs_stat("/boot/Applications/Hellcat Notes", &d) && same("Applications/Other", "base"));
    sound();
    return 0;
}
static int damaged(int seed)
{
    void *b;
    uint32_t n;
    srand((unsigned)seed);
    CHECK(!vfs_read_file("/boot/Documents/two.nfapp", &b, &n, 1 << 24));
    if (seed % 3 == 0)
        n = (uint32_t)rand() % n;
    for (int k = seed % 3 ? 1 + rand() % 4 : 0; k; k--)
        ((uint8_t *)b)[(uint32_t)rand() % (seed % 3 == 1 ? n : 900)] ^= (uint8_t)(1 + rand() % 255);
    CHECK(!vfs_write_file("/boot/Documents/bad.nfapp", b, n));
    int r = put_in("/boot/Documents/bad.nfapp");
    CHECK(r ? is("one") && why[0] : is("two"));
    return r != 0;
}

int main(int argc, char **argv)
{
    char p[500];
    (void)argc, (void)update_main;
    dir = argv[1];
    snprintf(p, sizeof p, "%s/card.img", dir);
    if (!load_image(p))
        return 1;
    int *sh = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    writes = sh, fails = sh + 1;
    uint8_t *mem = mmap(NULL, img_len, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0), *had = malloc(img_len), *img0 = img;
    memcpy(mem, img, img_len);
    img = mem;
    life(first, 0);
    memcpy(had, img, img_len);
    life(second, -1);
    int n = *writes, news = 0, bad = 0;
    life(after, -1);
    for (int i = 0; i < n && !*fails; i++) {
        memcpy(img, had, img_len);
        life(second, i);
        if (i % 3 == 0)
            life(after, i % 17);        /* the next start is cut off too */
        news += life(after, -1) == 1;
        if (*fails)
            fprintf(stderr, "  with the power cut after write %d of %d\n", i, n);
    }
    CHECK(news > 0 && news < n);
    for (int i = 0; i < n && !*fails; i++) {
        memcpy(img, had, img_len);
        life(second, -2 - i);
    }
    for (int i = 0; i < 150 && !*fails; i++) {
        memcpy(img, had, img_len);
        bad += life(damaged, i) == 1;
    }
    memcpy(img, had, img_len);
    life(second, -1);
    life(away, 0);
    printf("packages: %d writes, each cut off and each refused; %d starts finished it; %d of 150 damaged ones refused; %s\n", n, news, bad, *fails ? "FAILED" : "all right");
    free(had), free(img0);
    return *fails != 0;
}
