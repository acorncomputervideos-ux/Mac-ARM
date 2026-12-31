/* Host test of Safety Net (src/kernel/backup.c; original code): a card and
 * a stick in memory, with the real FAT and VFS code. The card is changed at
 * random and backed up, hours, days and months apart; each backup that is
 * still kept must then show the card exactly as it was, whatever the later
 * ones, the thinning out and a full stick did.
 *
 *     test_backup CARD.img STICK.img [SEED] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "backup.h"
#include "vfs.h"
#include "vfs_shims.h"

static int fails, checks;
#define CHECK(c) do { checks++; if (!(c)) { printf("  FAIL line %d: %s\n", __LINE__, #c); if (++fails > 20) exit(1); } } while (0)

static uint32_t now = 3850000000u;      /* 2025 */
uint32_t clock_now(void) { return now; }
uint64_t timer_us(void) { return 0; }
void thread_yield(void) { }
static int stop_after = -1;             /* chunks until backup_stop, or the stick is pulled */
static bool pull;
static uint8_t *stick_img;
static size_t stick_len;
static bool pulled;
void thread_sleep_ms(uint64_t ms)
{
    (void)ms;
    if (stop_after > 0 && !--stop_after) {
        if (pull)
            pulled = true;
        else
            backup_stop();
    }
}
static bool held;
void settings_hold(void) { held = true; }

static int st_read(struct blockdev *d, uint64_t lba, uint32_t n, void *b)
{
    (void)d;
    if (pulled || (lba + n) * 512 > stick_len) return E_IO;
    memcpy(b, stick_img + lba * 512, (size_t)n * 512);
    return 0;
}
static int st_write(struct blockdev *d, uint64_t lba, uint32_t n, const void *b)
{
    (void)d;
    if (pulled || (lba + n) * 512 > stick_len) return E_IO;
    memcpy(stick_img + lba * 512, b, (size_t)n * 512);
    return 0;
}
static struct blockdev stick_dev = { .name = "stick", .read = st_read, .write = st_write, .writable = true, .removable = true };

static void dos_now(uint16_t *d, uint16_t *t)
{
    uint32_t days = now / 86400, s = now % 86400, y = 1904, m = 0;
    static const int len[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    for (;; y++) { uint32_t n = y % 4 ? 365 : 366; if (days < n) break; days -= n; }
    for (;; m++) { uint32_t n = (uint32_t)len[m] + (m == 1 && y % 4 == 0); if (days < n) break; days -= n; }
    *d = (uint16_t)((y - 1980) << 9 | (m + 1) << 5 | (days + 1));
    *t = (uint16_t)(s / 3600 << 11 | s / 60 % 60 << 5 | s % 60 / 2);
}

/* ---- what is on the card, in our own words ---- */
struct item { char path[600]; bool dir; uint32_t size, sum; };
struct snap { uint32_t when; char name[24]; int n; struct item *it; };
static struct snap snaps[600];
static int nsnaps;
static uint32_t sum_of(const uint8_t *p, uint32_t n) { uint32_t h = 2166136261u; while (n--) h = (h ^ *p++) * 16777619u; return h; }
static struct snap *cur;
static char where[600];
static int seen(void *ctx, const struct fat_dirent *e)
{
    struct item *it = &cur->it[cur->n++];
    (void)ctx;
    if (cur->n > 3000) exit(3);
    if (snprintf(it->path, sizeof it->path, "%s%s%s", where, where[0] ? "/" : "", e->name) >= (int)sizeof it->path) exit(3);
    it->dir = e->attr & FAT_ATTR_DIR;
    it->size = e->size;
    return 0;
}
static uint8_t big[2 << 20];
static uint32_t sum_file(struct fat_vol *v, const char *p, uint32_t size)
{
    int r;
    struct fat_file *f = fat_open(v, p, FAT_O_READ, &r);
    if (!f) return 0;
    CHECK(fat_size(f) == size && fat_read(f, big, size) == (int)size);
    fat_close(f);
    return sum_of(big, size);
}
static bool outside(const char *p) { return !strcmp(p, ".Bin") || !strcmp(p, "Applications") || !strcmp(p, "kernel8.img") || !strcmp(p, "ninefold/allow-writes") || !strcmp(p, "ninefold/log.txt"); }
static void look(struct snap *s, struct fat_vol *v)
{
    s->it = malloc(3000 * sizeof *s->it);
    s->n = 0;
    cur = s;
    where[0] = 0;
    fat_list(v, "/", seen, NULL);
    for (int i = 0; i < s->n; i++) {
        if (outside(s->it[i].path)) {
            s->it[i--] = s->it[--s->n];
            continue;
        }
        if (s->it[i].dir) {
            snprintf(where, sizeof where, "%s", s->it[i].path);
            fat_list(v, where, seen, NULL);
        } else {
            s->it[i].sum = sum_file(v, s->it[i].path, s->it[i].size);
        }
    }
}
static struct item *in(struct snap *s, const char *p)
{
    for (int i = 0; i < s->n; i++)
        if (!strcasecmp(s->it[i].path, p)) return &s->it[i];
    return NULL;
}

/* The backup `s->name`, walked through backup_list, is the snapshot. */
static int shown(struct snap *s, const char *folder)
{
    struct backup_item *o = malloc(400 * sizeof *o);
    int total, n = backup_list(s->name, folder, o, 400, &total), count = 0;
    CHECK(n >= 0 && n == total);
    for (int i = 0; i < n; i++) {
        char p[600], w[900];
        snprintf(p, sizeof p, "%s%s%s", folder, folder[0] ? "/" : "", o[i].name);
        struct item *it = in(s, p);
        if (!it || it->dir != o[i].dir) {
            printf("  %s shows %s%s\n", s->name, p, it ? " as another thing" : ", which was not there");
            CHECK(!"the same things");
            continue;
        }
        count++;
        if (o[i].dir) {
            count += shown(s, p);
        } else {
            CHECK(it->size == o[i].size);
            CHECK(!backup_where(s->name, p, w, sizeof w));
            struct vfs_volume *v;
            const char *rel;
            CHECK(!vfs_resolve(w, &v, &rel) && v == vfs_volume(1));
            CHECK(sum_file(v->fat, rel, o[i].size) == it->sum);
        }
    }
    free(o);
    return count;
}
static int parts(struct snap *s) { int n = 0; for (int i = 0; i < s->n; i++) n += strstr(s->it[i].path, "._") != NULL; return n; }

static struct fat_vol *card(void) { return vfs_volume(0)->fat; }
static void write_card(const char *p, uint32_t n)
{
    int r;
    struct fat_file *f = fat_open(card(), p, FAT_O_WRITE | FAT_O_CREATE | FAT_O_TRUNC, &r);
    if (!f) return;
    for (uint32_t i = 0; i < n; i++) big[i] = (uint8_t)rand();
    CHECK(fat_write(f, big, n) == (int)n || !n);
    fat_close(f);
}
static void random_path(char *p)
{
    static const char *const a[] = { "Documents", "Documents/Letters", "Music", "Documents/Letters/Old", "ninefold/Preferences", "Edwin" };
    static const char *const b[] = { "One.txt", "Two", "Three with a longer name.doc", "caf\xc3\xa9", "Old", "Letters", "._Two", "five" };
    snprintf(p, 200, "%s/%s", a[rand() % 6], b[rand() % 8]);
}
static void change(void)
{
    char p[200], q[200], x[300], y[300];
    now += 4 + (uint32_t)(rand() % 60);
    random_path(p);
    random_path(q);
    struct fat_dirent d;
    int k = rand() % 12, r = fat_stat(card(), p, &d);
    if (k < 6) {
        if (r || !(d.attr & FAT_ATTR_DIR))
            write_card(p, rand() % 4 ? (uint32_t)(rand() % 3000) : (uint32_t)(rand() % 150000));
    } else if (k < 8) {
        fat_mkdir(card(), p);
    } else if (k < 10) {
        snprintf(x, sizeof x, "/boot/%s", p);
        if (rand() % 3) fat_unlink(card(), p); else vfs_delete(x);
    } else {
        snprintf(x, sizeof x, "/boot/%s", p);
        snprintf(y, sizeof y, "/boot/%s", q);
        fat_rename(card(), p, q);
    }
}
static void idle(void)
{
    struct backup_status s;
    backup_get_status(&s);
    CHECK(s.state == BACKUP_IDLE);
}

int main(int argc, char **argv)
{
    if (argc < 3) return 2;
    srand(argc > 3 ? (unsigned)atoi(argv[3]) : 1);
    if (!load_image(argv[2])) return 2;
    stick_img = img, stick_len = img_len;
    if (!load_image(argv[1])) return 2;
    fat_set_clock(dos_now);
    mem_dev.nblocks = img_len / 512;
    stick_dev.nblocks = stick_len / 512;
    CHECK(vfs_mount_fat(&mem_dev) == 0);
    CHECK(vfs_mount_fat(&stick_dev) == 1);
    CHECK(vfs_volume(0)->writable && !vfs_volume(1)->writable && !backup_is_stick(1));
    static const char *const dirs[] = { "Documents", "Documents/Letters", "Documents/Letters/Old", "Music", "ninefold/Preferences", ".Bin", "Applications", "Edwin" };
    for (int i = 0; i < 8; i++) { int r = fat_mkdir(card(), dirs[i]); CHECK(!r || r == E_EXIST); }
    write_card("Applications/Big", 9000);
    write_card(".Bin/gone", 9000);
    write_card("kernel8.img", 9000);
    write_card("ninefold/log.txt", 9000);
    write_card("ninefold/settings.txt", 100);
    for (int i = 0; i < 40; i++) change();

    CHECK(backup_use(0) == E_NODEV && !backup_use(1) && backup_is_stick(1));
    int rounds = 170;
    struct backup_status s;
    for (int i = 0; i < rounds; i++) {
        struct snap *sn = &snaps[nsnaps];
        if (i)
            for (int k = rand() % 12 + 1; k--;) change();
        write_card("ninefold/settings.txt", 50 + (uint32_t)(rand() % 100));
        now += 4;
        bool cut = i % 17 == 16;
        if (cut) {                      /* stopped half-way: the next one goes on from there */
            write_card("Music/Long", 1500000);
            stop_after = 1 + rand() % 12;
            backup_now();
            backup_poll(1);
            stop_after = -1;
            now += 4;
        }
        look(sn, card());
        backup_now();
        backup_poll(1000);
        backup_get_status(&s);
        if (s.note[0]) printf("  round %d: %s\n", i, s.note);
        CHECK(!s.note[0] && s.last == now);
        idle();
        struct backup_run r;
        CHECK(backup_runs(&r, 1) == 1);
        snprintf(sn->name, sizeof sn->name, "%s", r.name);
        sn->when = r.when;
        if (nsnaps && !strcmp(snaps[nsnaps - 1].name, sn->name)) {      /* nothing had changed but the settings */
            free(snaps[nsnaps - 1].it);
            snaps[nsnaps - 1] = *sn;
        } else {
            nsnaps++;
        }
        now += i < 60 ? 3600 : i < 120 ? (uint32_t)(rand() % 100000) : (uint32_t)(rand() % 1500000);
    }
    static struct backup_run runs[500];
    int n = backup_runs(runs, 500), full = 0;
    printf("  %d backups made, %d kept\n", nsnaps, n);
    CHECK(n > 10 && n < nsnaps);
    for (int i = 0; i < n; i++) {
        struct snap *sn = NULL;
        for (int k = 0; k < nsnaps; k++)
            if (!strcmp(snaps[k].name, runs[i].name)) sn = &snaps[k];
        if (!sn) continue;              /* one that was cut short */
        full++;
        struct item *e = in(sn, "ninefold/settings.txt");
        if (e) {                        /* only its latest is kept when nothing else changed */
            char w[900];
            struct backup_item o[60];
            int t, m = backup_list(sn->name, "ninefold", o, 60, &t);
            for (int k = 0; k < m; k++)
                if (!strcmp(o[k].name, "settings.txt")) {
                    e->size = o[k].size;
                    struct vfs_volume *v;
                    const char *rel;
                    CHECK(!backup_where(sn->name, "ninefold/settings.txt", w, sizeof w) && !vfs_resolve(w, &v, &rel));
                    e->sum = sum_file(v->fat, rel, e->size);
                }
        }
        CHECK(shown(sn, "") == sn->n - parts(sn));
    }
    CHECK(full > 10);

    /* One file, as it was: what is there now is renamed. */
    now += 100;
    write_card("Documents/Mine.txt", 777);
    look(&snaps[500], card());
    uint32_t sum = in(&snaps[500], "Documents/Mine.txt")->sum;
    backup_now(); backup_poll(1);
    CHECK(backup_runs(runs, 1) == 1);
    now += 100;
    write_card("Documents/Mine.txt", 555);
    CHECK(!backup_put_back(runs[0].name, "Documents/Mine.txt"));
    CHECK(backup_put_back(runs[0].name, "x") == E_BUSY);
    backup_poll(1);
    backup_get_status(&s);
    CHECK(s.files == 1 && s.kept == 1 && !s.note[0] && !s.restart);
    CHECK(sum_file(card(), "Documents/Mine.txt", 777) == sum);
    CHECK(sum_file(card(), "Documents/Mine (replaced).txt", 555) != 0);
    CHECK(!backup_put_back(runs[0].name, "Documents/Not there"));
    backup_poll(1);
    backup_get_status(&s);
    CHECK(s.note[0]);

    /* Everything, on an empty card: as after a new one. */
    CHECK(fails || !held);
    for (int i = 0; i < 8; i++) { char x[100]; snprintf(x, sizeof x, "/boot/%s", dirs[i]); vfs_delete(x); }
    fat_unlink(card(), "ninefold/settings.txt");
    CHECK(!backup_put_back(runs[0].name, ""));
    backup_poll(1);
    backup_get_status(&s);
    CHECK(!s.note[0] && s.restart && held);
    struct snap after;
    look(&after, card());
    for (int i = 0; i < snaps[500].n; i++) {
        struct item *a = &snaps[500].it[i], *b = in(&after, a->path);
        if (!b || b->dir != a->dir || (!a->dir && (a->size != b->size || a->sum != b->sum))) printf("  %s came back wrong\n", a->path);
        CHECK(b && b->dir == a->dir && (a->dir || (a->size == b->size && a->sum == b->sum)));
    }
    CHECK(after.n == snaps[500].n);
    free(after.it);

    /* The stick is full: the oldest go, and the newest is right. */
    int before = backup_runs(runs, 500);
    for (int i = 0; i < 45; i++) {
        now += 90000;
        write_card("Music/Long", 1700000);
        backup_now(); backup_poll(1);
        backup_get_status(&s);
        CHECK(!s.note[0]);
    }
    n = backup_runs(runs, 500);
    printf("  a full stick: %d before, %d now, the oldest from %s\n", before, n, runs[n - 1].name);
    CHECK(n < before + 45);
    look(&snaps[501], card());
    snprintf(snaps[501].name, 24, "%s", runs[0].name);
    CHECK(shown(&snaps[501], "") == snaps[501].n - parts(&snaps[501]));

    /* Pulled out in the middle: nothing worse than a message. */
    FILE *f = fopen("/dev/null", "w");
    fclose(f);
    now += 90000;
    write_card("Music/Long", 1700000);
    pull = true, stop_after = 5;
    backup_now(); backup_poll(1);
    backup_get_status(&s);
    CHECK(s.note[0] && pulled);
    vfs_unmount_disk(&stick_dev, true);
    backup_poll(1);
    backup_get_status(&s);
    CHECK(!s.stick[0] && backup_runs(runs, 9) == E_NODEV);
    pulled = false, stop_after = -1;
    CHECK(vfs_mount_fat(&stick_dev) == 1 && vfs_volume(1)->writable);
    backup_poll(1);
    backup_get_status(&s);
    CHECK(s.stick[0] && s.last);
    now += 10;
    backup_poll(3700 * 1000);           /* by itself */
    backup_get_status(&s);
    CHECK(s.last == now && !s.note[0] && s.next_s);
    look(&snaps[502], card());
    CHECK(backup_runs(runs, 1) == 1);
    snprintf(snaps[502].name, 24, "%s", runs[0].name);
    CHECK(shown(&snaps[502], "") == snaps[502].n - parts(&snaps[502]));
    f = fopen(argv[2], "wb");
    CHECK(f && fwrite(stick_img, 1, stick_len, f) == stick_len && !fclose(f));
    f = fopen(argv[1], "wb");
    CHECK(f && fwrite(img, 1, img_len, f) == img_len && !fclose(f));
    printf("Safety Net: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
