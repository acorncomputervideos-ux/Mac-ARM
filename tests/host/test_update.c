/* Software Update (src/kernel/update.c) on a card in memory: found,
 * prepared, then installed with the power cut after every write in turn.
 * Each "start-up" is a process of its own, so that nothing is remembered
 * but what is on the card.   test_update FOLDER (from mk_update_tests.py) */
#include <setjmp.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#define mem_write plain_write
#include "vfs_shims.h"
#undef mem_write
#include "sched.h"
#include "update.h"
#include "version.h"

static int left = -1, once = -1;        /* writes until the power goes; the write that fails, alone */
static int *writes, *fails;             /* shared by the processes */
static int cut_write(struct blockdev *d, uint64_t lba, uint32_t count, const void *buf)
{
    if (left == 0)
        return E_IO;
    left -= left > 0;
    ++*writes;
    if (once >= 0 && once-- == 0)
        return E_IO;
    return plain_write(d, lba, count, buf);
}
static jmp_buf ended;
struct thread *thread_create(const char *name, void (*fn)(void *), void *arg, int core)
{
    (void)name, (void)core;
    if (!setjmp(ended))
        fn(arg);
    return (struct thread *)1;
}
void thread_exit(void) { longjmp(ended, 1); }
void thread_yield(void) { }

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "  FAIL line %d: %s\n", __LINE__, #c); ++*fails; } } while (0)
static const char *dir;

static uint8_t *host_file(const char *which, const char *name, size_t *n)
{
    char p[500];
    snprintf(p, sizeof p, "%s/%s/%s", dir, which, name);
    FILE *f = fopen(p, "rb");
    if (!f)
        return NULL;
    uint8_t *b = malloc(1 << 20);
    *n = fread(b, 1, 1 << 20, f);
    fclose(f);
    return b;
}

static const char *const all[] = { "kernel8.img", "ninefold/System.rsrc", "Applications/One", "Applications/._One", "Applications/Test Programs/Two",
    "Applications/Small", "ninefold/Desktop Pictures/Hill.jpg", "ninefold/Dictionary", "Applications/New Folder/Added with the update" };
static struct fat_vol *vol(void)
{
    struct vfs_volume *v;
    const char *rel;
    CHECK(!vfs_resolve("/boot", &v, &rel));
    return v->fat;
}

static bool same(const char *name, const char *which)
{
    size_t n = 0;
    uint8_t *want = host_file(which, name, &n), *got = malloc(1 << 20);
    int err, k = -1;
    struct fat_file *f = fat_open(vol(), name, FAT_O_READ, &err);
    if (f) {
        k = fat_read(f, got, 1 << 20);
        fat_close(f);
    }
    bool ok = want ? f && k == (int)n : !f;
    if (ok && want && strstr(name, "/._One") && !strcmp(which, "new")) {        /* the label and the place are the user's */
        ok = got[50 + 9] == (5 << 1) && got[50 + 8] == 1 && got[50 + 11] == 40 && got[50 + 13] == 70 && !memcmp(got + n - 3, "new", 3);
    } else if (ok && want) {
        ok = !memcmp(got, want, n);
    }
    free(want);
    free(got);
    return ok;
}

static bool everything(const char *which)
{
    bool ok = true;
    for (size_t i = 0; i < sizeof all / sizeof *all; i++) {
        if (i == 8 && !strcmp(which, "old"))
            continue;                   /* what came with the update may stay */
        ok &= same(all[i], which);
    }
    return ok;
}

/* No cluster belongs to two files. */
static uint8_t *owned;
static char where[600];
static uint32_t *fat_table;
static uint32_t per;
struct sub { char name[64][VFS_MAX_NAME]; uint32_t clus[64], size[64]; bool dir[64]; int n; };
static int note(void *ctx, const struct fat_dirent *d)
{
    struct sub *s = ctx;
    snprintf(s->name[s->n], VFS_MAX_NAME, "%s", d->name);
    s->clus[s->n] = d->cluster, s->size[s->n] = d->size, s->dir[s->n++] = d->attr & FAT_ATTR_DIR;
    return s->n == 64;
}
static void walk(struct fat_vol *v)
{
    struct sub *s = calloc(1, sizeof *s);
    CHECK(!fat_list(v, where, note, s));
    size_t k = strlen(where);
    for (int i = 0; i < s->n; i++) {
        uint32_t n = 0;
        for (uint32_t c = s->clus[i]; c >= 2 && c < 0x0ffffff8; c = fat_table[c] & 0x0fffffff, n++) {
            if (owned[c]++) {
                fprintf(stderr, "  %s/%s shares cluster %u\n", where, s->name[i], c);
                ++*fails;
                break;
            }
        }
        CHECK(s->dir[i] || n == (s->size[i] + per - 1) / per);
        if (s->dir[i]) {
            snprintf(where + k, sizeof where - k, "/%s", s->name[i]);
            walk(v);
            where[k] = 0;
        }
    }
    free(s);
}
static void sound(void)
{
    uint32_t first;
    memcpy(&first, img + 446 + 8, 4);
    uint8_t *b = img + (size_t)first * 512;
    per = b[13] * 512u;
    fat_table = (uint32_t *)(b + (b[14] | b[15] << 8) * 512);
    owned = calloc(1, 1 << 24);
    where[0] = 0;
    walk(vol());
    free(owned);
}

static void start_up(void)
{
    mem_dev.write = cut_write;
    mem_dev.nblocks = img_len / 512;
    uint32_t first, count;
    memcpy(&first, img + 446 + 8, 4), memcpy(&count, img + 446 + 12, 4);
    CHECK(vfs_mount_fat(blockdev_partition(&mem_dev, "p1", first, count)) == 0);
}

/* A computer's life, from switching on to switching off; its answer. */
static int life(int (*fn)(int), int arg)
{
    fflush(NULL);
    pid_t p = fork();
    if (!p) {
        if (!getenv("SAY"))
            (void)!freopen("/dev/null", "w", stdout);
        *writes = 0;
        start_up();
        int r = fn(arg);
        fflush(NULL);
        _exit(r);
    }
    int st;
    waitpid(p, &st, 0);
    if (!WIFEXITED(st) || WEXITSTATUS(st) > 100) {
        fprintf(stderr, "  FAIL: it crashed (%x)\n", st);
        ++*fails;
        return -1;
    }
    return WEXITSTATUS(st);
}

static struct update_status st;
static int get_ready(int quiet)
{
    update_look();
    update_get_status(&st);
    if (quiet && st.state != UPDATE_FOUND)
        return 1;
    CHECK(st.state == UPDATE_FOUND && !strcmp(st.version, "9.75") && !st.error[0]);
    CHECK(!strcmp(st.notes, "First thing\nSecond thing\n") && strstr(st.where, "Documents on "));
    update_prepare();
    update_get_status(&st);
    CHECK(everything("old"));           /* nothing in use was touched, whatever came of it */
    if (quiet)
        return st.state != UPDATE_READY;
    CHECK(st.state == UPDATE_READY && st.changed == 9 && st.done <= st.total);
    if (st.error[0])
        fprintf(stderr, "  %s\n", st.error);
    sound();
    return 0;
}

static int installing(int n)            /* n: writes before the power goes; -1: it stays on; -2 - n: write n fails */
{
    char v[16];
    left = n >= 0 ? n : -1;
    once = n < -1 ? -2 - n : -1;
    int r = update_apply(UPDATE_INSTALL, v, sizeof v, NULL);
    if (n == -1)
        CHECK(!r && !strcmp(v, "9.75") && everything("new"));
    return r != 0;
}

static int next_start(int must)
{
    char v[16];
    int r = 0;
    CHECK(same("kernel8.img", "old") || same("kernel8.img", "new"));        /* it always starts */
    bool more = update_finish(v, sizeof v, &r);
    CHECK(!r);
    bool new = everything("new"), old = everything("old");
    CHECK(new || old);
    CHECK(!more || new);
    CHECK(must != 1 || new);
    CHECK(!update_finish(v, sizeof v, &r) && vfs_stat("/boot/ninefold/Update", &(struct vfs_dirent){ 0 }) == E_NOENT);
    sound();
    return new;
}

static int finishing(int n)             /* the next start is cut off too */
{
    char v[16];
    int r;
    left = n;
    update_finish(v, sizeof v, &r);
    return 0;
}

/* After an installation; the list then says that what runs is the newer. */
static int now_newer(int unused)
{
    (void)unused;
    void *b;
    uint32_t n;
    CHECK(!vfs_read_file("/boot/ninefold/Previous System/list.txt", &b, &n, 1 << 20));
    char *t = calloc(1, n + 100), *p = calloc(1, n + 1), *q;
    memcpy(p, b, n);
    CHECK((q = strstr(p, "file ")) != NULL);
    sprintf(t, "Test\nfrom 0.5\nto %s\n%s", NINEFOLD_VERSION, q);
    CHECK(!vfs_write_file("/boot/ninefold/Previous System/list.txt", t, (uint32_t)strlen(t)));
    update_look();
    update_get_status(&st);
    CHECK(!strcmp(st.previous, "0.5"));
    return 0;
}

/* A program the newer version does without goes with the older, and comes back with it. */
static bool has_gone(void)
{
    void *b;
    uint32_t n;
    if (vfs_read_file("/boot/Applications/Gone", &b, &n, 100))
        return false;
    CHECK(n == 4 && !memcmp(b, "gone", 4));
    return true;
}
static int without(int cut)
{
    if (cut == -2)
        CHECK(!vfs_write_file("/boot/Applications/Gone", "gone", 4));
    left = cut;
    bool ok = update_keep_gone("Applications/Gone");
    if (cut >= 0)
        return 0;                               /* the power is gone: the next start sees to it */
    CHECK(ok && !has_gone());
    CHECK(everything("new") && !update_keep_gone("Applications/Never there") && !update_keep_gone("Documents/Mine"));
    sound();
    return 0;
}
static int add_gone(int unused)
{
    (void)unused;
    CHECK(!vfs_write_file("/boot/Applications/Gone", "gone", 4));
    return 0;
}
static int is_there(int unused) { (void)unused; return has_gone(); }
static int back_has_it(int unused)
{
    (void)unused;
    char v[16];
    sound();
    CHECK(!update_apply(UPDATE_SWITCH, v, sizeof v, NULL) && !strcmp(v, "0.5") && has_gone() && everything("old"));
    sound();
    return 0;
}
static int gone_is(int there)
{
    CHECK(has_gone() == there);
    return 0;
}

static int going_back(int n)
{
    char v[16];
    left = n;
    int r = update_apply(UPDATE_SWITCH, v, sizeof v, NULL);
    if (n < 0)
        CHECK(!r && !strcmp(v, "0.5") && everything("old"));
    return 0;
}

static int next_back(int unused)
{
    (void)unused;
    char v[16];
    int r = 0;
    CHECK(same("kernel8.img", "old") || same("kernel8.img", "new"));
    bool more = update_finish(v, sizeof v, &r), old = everything("old");
    CHECK(!r && (old || (!more && everything("new"))));
    sound();
    return old;
}

static int going_again(int unused)      /* from the older one that now runs, to the newer */
{
    (void)unused;
    void *b;
    uint32_t n;
    CHECK(!vfs_read_file("/boot/ninefold/Previous System/list.txt", &b, &n, 1 << 20));
    char *t = calloc(1, n + 100), *p = calloc(1, n + 1), v[16];
    memcpy(p, b, n);
    sprintf(t, "Test\nfrom %s\nto 9.75\n%s", NINEFOLD_VERSION, strstr(p, "file "));
    CHECK(!vfs_write_file("/boot/ninefold/Previous System/list.txt", t, (uint32_t)strlen(t)));
    CHECK(!update_apply(UPDATE_SWITCH, v, sizeof v, NULL) && !strcmp(v, "9.75") && everything("new"));
    sound();
    return 0;
}

static int throw_away(int unused)       /* what is kept can go without harm */
{
    (void)unused;
    CHECK(!vfs_delete("/boot/ninefold/Previous System"));
    CHECK(everything("new"));
    sound();
    return 0;
}

static int fill_up(int unused)
{
    (void)unused;
    int64_t room = vfs_free_bytes(vfs_volume(0));
    static uint8_t b[1 << 20];
    char p[64];
    for (int i = 0; room > (2 << 20) + 100000; i++, room = vfs_free_bytes(vfs_volume(0))) {
        snprintf(p, sizeof p, "/boot/fill%d", i);
        if (vfs_write_file(p, b, sizeof b))
            break;
    }
    update_look();
    update_prepare();
    update_get_status(&st);
    CHECK(st.state == UPDATE_FOUND && strstr(st.error, "too full"));
    CHECK(everything("old"));
    sound();
    return 0;
}

int main(int argc, char **argv)
{
    char p[500];
    (void)argc;
    dir = argv[1];
    CHECK(true);
    snprintf(p, sizeof p, "%s/card.img", dir);
    if (!load_image(p))
        return 1;
    int *sh = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    writes = sh, fails = sh + 1;
    uint8_t *m = mmap(NULL, img_len, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0), *card = img, *ready = malloc(img_len);
    img = m;

    CHECK(update_compare("0.996", "0.997") < 0 && update_compare("0.99", "0.991") < 0 && update_compare("1.0", "0.997") > 0 &&
          update_compare("1.0.1", "1.0") > 0 && !update_compare("0.997", "0.997"));

    memcpy(img, card, img_len);
    life(get_ready, 0);
    memcpy(ready, img, img_len);
    life(installing, -1);
    int total = *writes, finished = 0;
    snprintf(p, sizeof p, "%s/after.img", dir);
    FILE *f = fopen(p, "wb");
    uint32_t first, count;
    memcpy(&first, img + 446 + 8, 4), memcpy(&count, img + 446 + 12, 4);
    fwrite(img + (size_t)first * 512, 512, count, f);
    fclose(f);
    life(next_start, 1);
    life(throw_away, 0);
    CHECK(total > 20);

    for (int n = 0; n < total && !*fails; n++) {
        memcpy(img, ready, img_len);
        life(installing, n);
        finished += life(next_start, 0) == 1;
        life(next_start, 0);                    /* and it is quiet from then on */
        if (*fails)
            fprintf(stderr, "  with the power cut after write %d of %d\n", n, total);
    }
    int undone = 0;
    for (int n = 0; n < total && !*fails; n++) {
        memcpy(img, ready, img_len);
        undone += life(installing, -2 - n) == 1;
        life(next_start, 0);
        if (*fails)
            fprintf(stderr, "  with write %d of %d refused\n", n, total);
    }
    /* cut off twice */
    for (int n = 1; n < total && !*fails; n += 3) {
        memcpy(img, ready, img_len);
        life(installing, n);
        life(finishing, n / 2);
        life(next_start, 0);
        if (*fails)
            fprintf(stderr, "  with the power cut after %d, and again after %d\n", n, n / 2);
    }
    /* back to the version before, and forward again */
    int backs = 0;
    memcpy(img, ready, img_len);
    life(installing, -1);
    life(now_newer, 0);
    uint8_t *kept_none = malloc(img_len);
    memcpy(kept_none, img, img_len);
    life(without, -2);
    int wtotal = *writes, wagain = 0;
    for (int n = 0; n < wtotal && !*fails; n++) {
        memcpy(img, kept_none, img_len);
        life(add_gone, 0);
        life(without, n);
        if (life(is_there, 0))
            life(without, -1), wagain++;
        life(back_has_it, 0);
        if (*fails)
            fprintf(stderr, "  with the power cut after write %d of %d of putting it away\n", n, wtotal);
    }
    CHECK(wagain > 5);
    memcpy(img, kept_none, img_len);
    free(kept_none);
    life(without, -2);
    uint8_t *newer = malloc(img_len);
    memcpy(newer, img, img_len);
    life(going_back, -1);
    int btotal = *writes;
    life(next_back, 0);
    life(gone_is, 1);
    life(going_again, 0);
    life(gone_is, 1);                           /* (the newer one puts it away again when it starts) */
    for (int n = 0; n < btotal && !*fails; n++) {
        memcpy(img, newer, img_len);
        life(going_back, n);
        backs += life(next_back, 0);
    }
    free(newer);
    memcpy(img, card, img_len);
    life(fill_up, 0);
    /* damaged updates: never ready with something wrong in it, never a crash */
    snprintf(p, sizeof p, "%s/update.zip", dir);
    size_t zn;
    uint8_t *z = host_file(".", "update.zip", &zn), *at = NULL;
    for (uint8_t *q = card; q + 512 < card + img_len; q += 512)
        if (!memcmp(q, z, 512))
            at = q;
    CHECK(at);
    int refused = 0, tries = 0;
    srand(5);
    for (; at && tries < 120 && !*fails; tries++) {
        memcpy(img, card, img_len);
        img[(size_t)(at - card) + (size_t)rand() % zn] ^= (uint8_t)(1 << rand() % 8);
        refused += life(get_ready, 1) == 1;
    }
    CHECK(refused > 100);
    fprintf(stderr, "update: %d writes; the power cut after each: %d finished by the next start, the others not begun; "
            "each refused: %d put back; going back, %d of %d; %d of %d damaged updates refused: %s\n", total, finished, undone, backs, btotal, refused, tries, *fails ? "FAILED" : "passed");
    free(card), free(ready), free(z);
    return *fails != 0;
}
