/* Software Update: see update.h. Original code. */
#include "update.h"
#include "crypto.h"
#include "errors.h"
#include "fat.h"
#include "heap.h"
#include "kprintf.h"
#include "media/zip.h"
#include "mutex.h"
#include "sched.h"
#include "version.h"
#include "vfs.h"

#define LIST_NAME "Ninefold Update.txt"         /* in the update */
#define STAGE     "ninefold/Update"
#define KEPT      "ninefold/Previous System"
#define GOING     "ninefold/Update in progress.txt"
#define KERNEL    "kernel8.img"
#define MAX_FILES 1000
#define CHUNK     (64u * 1024)

struct item {
    char path[200];
    uint8_t sum[32], old[32];           /* as it is to be; as it was */
    uint32_t size;
    bool had, changed, got;
};

static mutex_t lk = MUTEX_INIT("update");
static struct update_status st;
static char found[400];                 /* the update file */

/* ---- words and numbers ---- */
static bool starts(const char *s, const char *with)
{
    while (*with)
        if (*s++ != *with++)
            return false;
    return true;
}

static char low(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }

static bool holds(const char *s, const char *word)      /* whatever the case; word in lower case */
{
    for (; *s; s++) {
        int i = 0;
        while (word[i] && low(s[i]) == word[i])
            i++;
        if (!word[i])
            return true;
    }
    return false;
}

int update_compare(const char *a, const char *b)
{
    while (*a || *b) {
        uint32_t x = 0, y = 0;
        for (; *a >= '0' && *a <= '9'; a++)
            x = x * 10 + (uint32_t)(*a - '0');
        for (; *b >= '0' && *b <= '9'; b++)
            y = y * 10 + (uint32_t)(*b - '0');
        if (x != y)
            return x < y ? -1 : 1;
        while (*a && (*a < '0' || *a > '9'))
            a++;
        while (*b && (*b < '0' || *b > '9'))
            b++;
    }
    return 0;
}

static int hex(char c)
{
    c = low(c);
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

static bool get_sum(const char **p, uint8_t sum[32])
{
    for (int i = 0; i < 32; i++) {
        int h = hex((*p)[0]), l = h < 0 ? -1 : hex((*p)[1]);
        if (l < 0)
            return false;
        sum[i] = (uint8_t)(h << 4 | l);
        *p += 2;
    }
    return *(*p)++ == ' ';
}

static void put_sum(char *out, const uint8_t sum[32])
{
    for (int i = 0; i < 64; i++)
        out[i] = "0123456789abcdef"[sum[i / 2] >> (i & 1 ? 0 : 4) & 15];
    out[64] = 0;
}

/* The next line of a text into `line`; false at its end. */
static bool next_line(const char **p, char *line, size_t cap)
{
    if (!**p)
        return false;
    size_t n = 0;
    for (; **p && **p != '\n'; (*p)++)
        if (**p != '\r' && n + 1 < cap)
            line[n++] = **p;
    line[n] = 0;
    *p += **p == '\n';
    return true;
}

/* What an update may replace: Ninefold itself and the programs that come
 * with it, and nothing else, whatever its list says. */
static bool may_replace(const char *p)
{
    if (!strcmp(p, KERNEL) || !strcmp(p, "ninefold/System.rsrc") || !strcmp(p, "ninefold/Dictionary") ||
        !strcmp(p, "ninefold/Dictionary Copyright.txt"))
        return true;
    if (!starts(p, "Applications/") && !starts(p, "ninefold/Apple Menu Items/") && !starts(p, "ninefold/Indigo Menu Items/") && !starts(p, "ninefold/Desktop Pictures/"))
        return false;
    for (const char *q = p; *q; q++)
        if (*q == '\\' || *q == ':' || (uint8_t)*q < ' ' || (*q == '/' && (q[1] == '/' || !q[1] || (q[1] == '.' && q[2] != '_'))))
            return false;
    return true;
}

/* ---- files on the start-up disk, as they are on the card: no Mac parts taken apart ---- */
static struct fat_vol *disk(void)
{
    struct vfs_volume *v;
    const char *rel;
    return vfs_resolve("/boot", &v, &rel) || v->kind != VFS_FAT ? NULL : v->fat;
}

static bool there(struct fat_vol *v, const char *path)
{
    struct fat_dirent d;
    return !fat_stat(v, path, &d);
}

static int sum_file(struct fat_vol *v, const char *path, uint8_t sum[32], uint32_t *size)
{
    int r;
    struct fat_file *f = fat_open(v, path, FAT_O_READ, &r);
    if (!f)
        return r;
    uint8_t *b = kmalloc(CHUNK);
    struct sha2 h;
    uint32_t n = 0;
    sha2_init(&h, 256);
    r = b ? 0 : E_NOMEM;
    while (!r) {
        int k = fat_read(f, b, CHUNK);
        if (k <= 0) {
            r = k;
            break;
        }
        sha2_add(&h, b, (size_t)k);
        n += (uint32_t)k;
        thread_yield();
    }
    sha2_end(&h, sum);
    if (size)
        *size = n;
    kfree(b);
    fat_close(f);
    return r;
}

static bool is_sum(struct fat_vol *v, const char *path, const uint8_t sum[32])
{
    uint8_t s[32];
    return !sum_file(v, path, s, NULL) && !memcmp(s, sum, 32);
}

static int put_file(struct fat_vol *v, const char *path, const void *b, uint32_t n)
{
    int r;
    struct fat_file *f = fat_open(v, path, FAT_O_WRITE | FAT_O_CREATE | FAT_O_TRUNC, &r);
    if (!f)
        return r;
    r = 0;
    for (uint32_t at = 0; at < n && !r;) {
        uint32_t k = MIN(n - at, CHUNK);
        int w = fat_write(f, (const uint8_t *)b + at, k);
        if (w != (int)k)
            r = w < 0 ? w : E_NOSPC;
        at += k;
        thread_yield();
    }
    fat_close(f);
    return r;
}

static void *get_file(struct fat_vol *v, const char *path, uint32_t *n, uint32_t max)    /* and a NUL after it */
{
    int r;
    struct fat_file *f = fat_open(v, path, FAT_O_READ, &r);
    if (!f)
        return NULL;
    uint8_t *b = NULL;
    *n = fat_size(f);
    if (*n <= max && (b = kmalloc((size_t)*n + 1)) != NULL) {
        b[*n] = 0;
        if (fat_read(f, b, *n) != (int)*n) {
            kfree(b);
            b = NULL;
        }
    }
    fat_close(f);
    return b;
}

static int make_folders(struct fat_vol *v, const char *path)    /* those it is in */
{
    char p[256];
    ksnprintf(p, sizeof p, "%s", path);
    for (char *q = p; *q; q++)
        if (*q == '/') {
            *q = 0;
            int r = there(v, p) ? 0 : fat_mkdir(v, p);
            *q = '/';
            if (r)
                return r;
        }
    return 0;
}

static void boot_path(char *out, size_t cap, const char *rel) { ksnprintf(out, cap, "/boot/%s", rel); }

/* ---- the update's own list ----
 *   Ninefold Update 1
 *   version 0.997
 *   * what is new, a line for each
 *   file SHA-256 size path                                             */
static bool read_list(const char *t, char *version, size_t vcap, char *notes, size_t ncap, struct item *it, int *n)
{
    char line[400];
    size_t nn = 0;
    int k = 0;
    if (!next_line(&t, line, sizeof line) || strcmp(line, "Ninefold Update 1"))
        return false;
    version[0] = 0;
    if (notes)
        notes[0] = 0;
    while (next_line(&t, line, sizeof line)) {
        if (starts(line, "version ")) {
            ksnprintf(version, vcap, "%s", line + 8);
        } else if (starts(line, "* ") && notes && nn + strlen(line) < ncap) {
            ksnprintf(notes + nn, ncap - nn, "%s\n", line + 2);
            nn += strlen(notes + nn);
        } else if (starts(line, "file ") && it) {
            const char *p = line + 5;
            if (k == MAX_FILES || !get_sum(&p, it[k].sum))
                return false;
            uint32_t size = 0;
            for (; *p >= '0' && *p <= '9'; p++)
                size = size * 10 + (uint32_t)(*p - '0');
            if (*p++ != ' ' || strlen(p) >= sizeof it[k].path || !may_replace(p))
                return false;
            it[k].size = size;
            ksnprintf(it[k++].path, sizeof it[k].path, "%s", p);
        }
    }
    if (n)
        *n = k;
    return version[0] && (!it || k);
}

/* The update file whole, and its list. NULL: it isn't one, or is damaged. */
static uint8_t *open_zip(const char *path, const char *list_name, uint32_t *len, char **list, int *why)
{
    uint8_t *d = NULL;
    struct zip_entry *e = kmalloc(sizeof *e);
    *list = NULL;
    *why = e ? vfs_read_file(path, (void **)&d, len, 256u * 1024 * 1024) : E_NOMEM;
    uint32_t at;
    int n = *why ? 0 : zip_open(d, *len, &at);
    while (n-- > 0 && !*list && zip_next(d, *len, &at, e))
        if (!strcmp(e->path, list_name) && e->size < 1024 * 1024 && (*list = kmalloc((size_t)e->size + 1)) != NULL) {
            (*list)[e->size] = 0;
            if (zip_unpack(d, *len, e, (uint8_t *)*list)) {
                kfree(*list);
                *list = NULL;
                break;
            }
        }
    kfree(e);
    if (!*list) {
        kfree(d);
        d = NULL;
        *why = *why ? *why : E_BADFS;
    }
    return d;
}

static uint8_t *open_update(const char *path, uint32_t *len, char **list, int *why) { return open_zip(path, LIST_NAME, len, list, why); }

/* ---- looking ---- */
struct names { char (*name)[VFS_MAX_NAME]; int n; };
#define MAX_NAMES 16

static int collect(void *ctx, const struct vfs_dirent *d)
{
    struct names *w = ctx;
    size_t k = strlen(d->name);
    if (!d->dir && k > 4 && holds(d->name + k - 4, ".zip") && holds(d->name, "ninefold") && holds(d->name, "update") && d->name[0] != '.')
        ksnprintf(w->name[w->n++], VFS_MAX_NAME, "%s", d->name);
    return w->n == MAX_NAMES;
}

/* What is kept on the card, in that folder: its two versions. */
static bool read_kept(struct fat_vol *v, const char *folder, char *from, char *to)
{
    char p[80], line[80];
    uint32_t n;
    ksnprintf(p, sizeof p, "%s/list.txt", folder);
    char *t = get_file(v, p, &n, 1024 * 1024);
    const char *q = t;
    from[0] = to[0] = 0;
    while (q && next_line(&q, line, sizeof line)) {
        if (starts(line, "from "))
            ksnprintf(from, 16, "%s", line + 5);
        if (starts(line, "to "))
            ksnprintf(to, 16, "%s", line + 3);
    }
    kfree(t);
    return from[0] && to[0];
}

static void look(void)
{
    static const char *const places[] = { "", "/Documents", "/Desktop Folder", "/Downloads", "/Applications", "/Music" };
    static char path[400], from[16], to[16];
    struct update_status *s = kzalloc(sizeof *s);
    struct names w = { kmalloc(MAX_NAMES * VFS_MAX_NAME), 0 };
    char best[400] = "";
    if (!s || !w.name) {
        kfree(s);
        kfree(w.name);
        st.state = UPDATE_NONE;
        return;
    }
    s->state = UPDATE_NONE;
    for (int i = 0; i < vfs_volume_count(); i++)
        for (size_t p = 0; p < sizeof places / sizeof *places; p++) {
            struct vfs_volume *v = vfs_volume(i);
            if (!v)
                continue;
            ksnprintf(path, sizeof path, "/%s%s", v->name, places[p]);
            w.n = 0;
            if (vfs_list(path, collect, &w))
                continue;
            for (int k = 0; k < w.n; k++) {
                ksnprintf(path, sizeof path, "/%s%s/%s", v->name, places[p], w.name[k]);
                uint32_t len;
                char *list, version[16];
                static char notes[sizeof s->notes];
                int why;
                uint8_t *d = open_update(path, &len, &list, &why);
                bool good = d && read_list(list, version, sizeof version, notes, sizeof notes, NULL, NULL);
                kprintf("update: %s: %s\n", path, good ? version : d ? "its list can't be read" : vfs_strerror(why));
                if (good && (!best[0] || update_compare(version, s->version) > 0)) {
                    ksnprintf(best, sizeof best, "%s", path);
                    s->state = UPDATE_FOUND;
                    ksnprintf(s->version, sizeof s->version, "%s", version);
                    memcpy(s->notes, notes, sizeof notes);
                    if (places[p][0])
                        ksnprintf(s->where, sizeof s->where, "%s on %s", places[p] + 1, v->name);
                    else
                        ksnprintf(s->where, sizeof s->where, "%s", v->name);
                } else if (!good && !best[0]) {
                    ksnprintf(s->error, sizeof s->error, "\"%s\" is damaged, or isn't an update.", w.name[k]);
                }
                kfree(list);
                kfree(d);
            }
        }
    struct fat_vol *v = disk();
    if (v && read_kept(v, KEPT, from, to))
        ksnprintf(s->previous, sizeof s->previous, "%s", !strcmp(from, NINEFOLD_VERSION) ? to : from);
    if (best[0])
        s->error[0] = 0;
    mutex_lock(&lk);
    memcpy(found, best, sizeof found);
    st = *s;
    mutex_unlock(&lk);
    kfree(w.name);
    kfree(s);
}

/* ---- preparing ---- */
/* The item's own place among its neighbours and its label are the user's:
 * a program's new "._" file takes them from the one it replaces. */
static uint8_t *finder_info(uint8_t *d, uint32_t n)
{
    if (n < 26 || d[0] || d[1] != 5 || d[2] != 0x16 || d[3] != 7)
        return NULL;
    for (uint32_t i = 0, k = (uint32_t)d[24] << 8 | d[25]; i < k && 26 + (i + 1) * 12 <= n; i++) {
        const uint8_t *e = d + 26 + i * 12;
        uint32_t at = (uint32_t)e[4] << 24 | e[5] << 16 | e[6] << 8 | e[7];
        if (!e[0] && !e[1] && !e[2] && e[3] == 9 && at <= n && n - at >= 16)
            return d + at;
    }
    return NULL;
}

static void keep_place(struct fat_vol *v, const char *path, uint8_t *d, uint32_t n)
{
    const char *leaf = path;
    for (const char *p = path; *p; p++)
        if (*p == '/')
            leaf = p + 1;
    uint32_t on;
    uint8_t *old = leaf[0] == '.' && leaf[1] == '_' ? get_file(v, path, &on, 16u * 1024 * 1024) : NULL;
    uint8_t *a = old ? finder_info(old, on) : NULL, *b = a ? finder_info(d, n) : NULL;
    if (b) {
        b[8] = (uint8_t)((b[8] & ~1) | (a[8] & 1));             /* it has a place */
        b[9] = (uint8_t)((b[9] & ~14) | (a[9] & 14));           /* its label */
        memcpy(b + 10, a + 10, 4);
    }
    kfree(old);
}

static int prepare(char *err, size_t ecap)
{
    static char path[400], text[500], a[65], b[65];
    struct fat_vol *v = disk();
    struct item *it = kzalloc(MAX_FILES * sizeof *it);
    struct zip_entry *e = kmalloc(sizeof *e);
    uint32_t len = 0, at;
    uint8_t *d = NULL;
    char *list = NULL, version[16] = "";
    int r = 0, n = 0;
    if (!it || !e) {
        r = E_NOMEM;
        goto out;
    }
    if (!v || !fat_writable(v)) {
        r = E_RDONLY;
        goto out;
    }
    d = open_update(found, &len, &list, &r);
    if (!d) {
        ksnprintf(err, ecap, r == E_BADFS ? "The update file is damaged. Fetch it again." : "The update file can't be read. Is its disk still there?");
        goto out;
    }
    if (!read_list(list, version, sizeof version, NULL, 0, it, &n)) {
        ksnprintf(err, ecap, "The update's list can't be read. Fetch it again.");
        r = E_BADFS;
        goto out;
    }
    uint32_t total = 0;
    for (int i = 0; i < n; i++)
        total += it[i].size >> 10;
    st.total = total * 2 + 1;
    /* everything in it is whole, before anything is written */
    int entries = zip_open(d, len, &at), got = 0;
    uint32_t start = at;
    uint64_t need = 0;
    for (int pass = 0; pass < 2 && !r; pass++) {
        at = start;
        for (int k = 0; k < entries && !r; k++) {
            if (!zip_next(d, len, &at, e)) {
                r = E_BADFS;
                break;
            }
            int i = 0;
            while (i < n && strcmp(it[i].path, e->path))
                i++;
            if (i == n || (pass && !it[i].changed))
                continue;
            uint8_t sum[32], *u = kmalloc((size_t)e->size + 1);
            if (!u) {
                r = E_NOMEM;
                break;
            }
            if (e->size != it[i].size || zip_unpack(d, len, e, u) || (sha2(256, u, e->size, sum), memcmp(sum, it[i].sum, 32))) {
                r = E_BADFS;
            } else if (!pass) {
                got += !it[i].got;
                it[i].got = true;
                keep_place(v, it[i].path, u, e->size);
                sha2(256, u, e->size, sum);
                it[i].had = !sum_file(v, it[i].path, it[i].old, NULL);
                it[i].changed = !it[i].had || memcmp(sum, it[i].old, 32);
                if (it[i].changed)
                    need += e->size + fat_cluster_bytes(v);
            } else {
                keep_place(v, it[i].path, u, e->size);
                sha2(256, u, e->size, it[i].sum);
                if (!strcmp(it[i].path, KERNEL))
                    ksnprintf(path, sizeof path, STAGE "/" KERNEL);
                else
                    ksnprintf(path, sizeof path, STAGE "/%04d", i);
                r = put_file(v, path, u, e->size);
                if (!r && !is_sum(v, path, it[i].sum)) {
                    ksnprintf(err, ecap, "What was written to the disk can't be read back. The card may be failing.");
                    r = E_IO;
                }
            }
            kfree(u);
            st.done += it[i].size >> 10;
            thread_yield();
        }
        if (r || pass)
            break;
        if (got != n) {
            r = E_BADFS;
            break;
        }
        for (int i = 0; i < n; i++) {
            st.changed += it[i].changed;
            st.total -= it[i].changed ? 0 : it[i].size >> 10;
        }
        if (!st.changed) {
            ksnprintf(err, ecap, "Everything in it is installed already.");
            r = E_EXIST;
            break;
        }
        /* room for it: if need be, without what was kept from last time */
        boot_path(path, sizeof path, STAGE);
        if (there(v, STAGE) && (r = vfs_delete(path)))
            break;
        int64_t room = fat_free_bytes(v);
        if (room >= 0 && (uint64_t)room < need + (2u << 20) && there(v, KEPT)) {
            boot_path(path, sizeof path, KEPT);
            if ((r = vfs_delete(path)))
                break;
            st.previous[0] = 0;
            room = fat_free_bytes(v);
        }
        if (room >= 0 && (uint64_t)room < need + (2u << 20)) {
            ksnprintf(err, ecap, "The disk is too full: %u MB more is needed.", (uint32_t)((need + (2u << 20) - (uint64_t)room) >> 20) + 1);
            r = E_NOSPC;
            break;
        }
        r = fat_mkdir(v, STAGE);
    }
    if (r == E_BADFS && !err[0])
        ksnprintf(err, ecap, "The update file is damaged. Fetch it again.");
    /* the list of what is to change places, the kernel last; with it, all is ready */
    if (!r) {
        char *out = kmalloc(MAX_FILES * 360u);
        size_t k = 0;
        if (!out) {
            r = E_NOMEM;
            goto out;
        }
        k += (size_t)ksnprintf(out, 200, "Ninefold's files that changed with an update (docs/UPDATE.md)\nfrom %s\nto %s\n", NINEFOLD_VERSION, version);
        for (int last = 0; last < 2; last++)
            for (int i = 0; i < n; i++) {
                bool kernel = !strcmp(it[i].path, KERNEL);
                if (!it[i].changed || kernel != (last == 1))
                    continue;
                put_sum(a, it[i].old);
                put_sum(b, it[i].sum);
                char name[16];
                if (kernel)
                    ksnprintf(name, sizeof name, KERNEL);
                else
                    ksnprintf(name, sizeof name, "%04d", i);
                ksnprintf(text, sizeof text, "file %s %s %s %s\n", it[i].had ? a : "-", b, name, it[i].path);
                memcpy(out + k, text, strlen(text));
                k += strlen(text);
            }
        if (there(v, KEPT)) {                   /* only one is kept, and the new one is whole */
            boot_path(path, sizeof path, KEPT);
            r = vfs_delete(path);
            st.previous[0] = 0;
        }
        if (!r)
            r = put_file(v, STAGE "/list.txt", out, (uint32_t)k);
        kfree(out);
    }
out:
    if (r && !err[0])
        ksnprintf(err, ecap, r == E_RDONLY ? "The start-up disk is locked, so nothing can be installed on it." :
                  "It couldn't be prepared: %s.", vfs_strerror(r));
    kprintf("update: %s: %s, %u files differ\n", found, r ? err : "ready", st.changed);
    if (r && v && there(v, STAGE)) {
        boot_path(path, sizeof path, STAGE);
        vfs_delete(path);
    }
    kfree(list);
    kfree(d);
    kfree(e);
    kfree(it);
    return r;
}

/* ---- the threads ---- */
static void looker(void *arg)
{
    (void)arg;
    look();
    thread_exit();
}

static void preparer(void *arg)
{
    (void)arg;
    static char err[160];
    err[0] = 0;
    int r = prepare(err, sizeof err);
    mutex_lock(&lk);
    memcpy(st.error, err, sizeof err);
    st.state = r ? UPDATE_FOUND : UPDATE_READY;
    mutex_unlock(&lk);
    thread_exit();
}

static bool begin(enum update_state now)
{
    mutex_lock(&lk);
    bool ok = now == UPDATE_PREPARING ? st.state == UPDATE_FOUND : st.state == UPDATE_IDLE || st.state == UPDATE_NONE || st.state == UPDATE_FOUND;
    if (ok) {
        st.state = now;
        st.error[0] = 0;
        st.done = st.total = st.changed = 0;
    }
    mutex_unlock(&lk);
    return ok;
}

void update_look(void)
{
    if (begin(UPDATE_LOOKING) && !thread_create("update", looker, NULL, -1))
        st.state = UPDATE_NONE;
}

void update_prepare(void)
{
    if (begin(UPDATE_PREPARING) && !thread_create("update", preparer, NULL, -1))
        st.state = UPDATE_FOUND;
}

void update_get_status(struct update_status *s)
{
    mutex_lock(&lk);
    *s = st;
    mutex_unlock(&lk);
}

/* ---- installing ---- */
/* Every file in the folder's list gets the new contents (or, going back,
 * the old), unless it has them already: so this can be done again from the
 * beginning after being cut off anywhere. The kernel, last in the list,
 * waits until all the others went well. */
static int change_places(struct fat_vol *v, const char *folder, bool back, char *version, size_t cap, void (*progress)(int, int))
{
    static char line[500], kept[300];
    uint32_t n;
    int bad = 0, total = 0, done = 0;
    ksnprintf(line, sizeof line, "%s/list.txt", folder);
    char *t = get_file(v, line, &n, MAX_FILES * 360u + 200);
    if (!t)
        return E_NOENT;
    for (const char *p = t; next_line(&p, line, sizeof line);)
        total += starts(line, "file ");
    for (const char *p = t; next_line(&p, line, sizeof line);) {
        if (starts(line, back ? "from " : "to "))
            ksnprintf(version, cap, "%s", line + (back ? 5 : 3));
        if (!starts(line, "file "))
            continue;
        const char *q = line + 5;
        uint8_t old[32], new[32];
        bool had = *q != '-';
        if (had ? !get_sum(&q, old) : (q += 2, false)) {
            bad++;
            continue;
        }
        if (!get_sum(&q, new)) {
            bad++;
            continue;
        }
        char name[16];
        size_t k = 0;
        while (*q && *q != ' ' && k + 1 < sizeof name)
            name[k++] = *q++;
        name[k] = 0;
        if (*q++ != ' ' || !may_replace(q)) {
            bad++;
            continue;
        }
        if (progress)
            progress(done, total);
        done++;
        if (back && !had)
            continue;                           /* new with the update: it does no harm */
        if (bad && !strcmp(q, KERNEL))
            continue;
        const uint8_t *want = back ? old : new;
        ksnprintf(kept, sizeof kept, "%s/%s", folder, name);
        int r = 0;
        if (is_sum(v, q, want)) {
            if (there(v, kept))
                r = fat_exchange(v, q, kept, true);
        } else if (!is_sum(v, kept, want)) {
            r = E_BADFS;
            if (there(v, q) && there(v, kept))
                fat_exchange(v, q, kept, true);     /* at least they are two files */
        } else if (there(v, q)) {
            r = fat_exchange(v, q, kept, false);
        } else if (!(r = make_folders(v, q))) {
            r = fat_rename(v, kept, q);
        }
        if (r) {
            kprintf("update: %s: %s\n", q, vfs_strerror(r));
            bad++;
        }
    }
    kfree(t);
    return bad ? E_IO : 0;
}

static int install(struct fat_vol *v, const char *how, char *version, size_t cap, void (*progress)(int, int))
{
    bool fresh = !strcmp(how, "new"), back = !strcmp(how, "back");
    const char *folder = fresh ? STAGE : KEPT;
    int r = 0;
    if (!fresh || there(v, STAGE "/list.txt")) {
        r = change_places(v, folder, back, version, cap, progress);
        if (r) {                                /* all as it was */
            char other[16];
            int u = change_places(v, folder, !back, other, sizeof other, NULL);
            kprintf("update: undone: %s\n", u ? vfs_strerror(u) : "all as it was");
        } else if (fresh && fat_rename(v, STAGE, KEPT) && fat_rename(v, STAGE, KEPT)) {
            kprintf("update: installed; the rest is for the next start\n");
            return 0;
        }
    }
    fat_unlink(v, GOING);
    kprintf("update: %s: %s\n", how, r ? vfs_strerror(r) : "installed");
    return r;
}

int update_apply(enum update_what what, char *version, size_t cap, void (*progress)(int, int))
{
    struct fat_vol *v = disk();
    char from[16], to[16];
    const char *how = "new";
    version[0] = 0;
    if (!v)
        return E_NOENT;
    if (what == UPDATE_SWITCH) {
        if (!read_kept(v, KEPT, from, to))
            return E_NOENT;
        how = !strcmp(from, NINEFOLD_VERSION) ? "again" : "back";
    }
    int r = put_file(v, GOING, how, (uint32_t)strlen(how));
    if (r) {
        fat_unlink(v, GOING);
        return r;
    }
    r = install(v, how, version, cap, progress);
    st.state = UPDATE_IDLE;
    return r;
}

/* A program the new version does without is put with what the update
 * replaced, so that going back a version brings it back too (and going
 * forward again leaves it alone: its old and new contents are the same).
 * False if nothing is kept from before this version. */
static void clear_twin(struct fat_vol *v, const char *a, const char *b)   /* `b`, which a power cut may have left naming `a`'s contents too */
{
    if (there(v, b)) {
        if (there(v, a))
            fat_exchange(v, a, b, true);
        fat_unlink(v, b);
    }
}

bool update_keep_gone(const char *path)
{
    static const char list[] = KEPT "/list.txt", next[] = KEPT "/list.new";
    struct fat_vol *v = disk();
    char from[16], to[16], name[16], line[400], a[65], p[80];
    uint8_t sum[32];
    uint32_t size, n;
    if (!v || !there(v, path) || !may_replace(path) || !read_kept(v, KEPT, from, to) || strcmp(to, NINEFOLD_VERSION) || sum_file(v, path, sum, &size))
        return false;
    clear_twin(v, list, next);
    char *t = get_file(v, list, &n, MAX_FILES * 360u), *out = t ? kmalloc(n + 500) : NULL;
    size_t k = 0;
    int gone = 0;
    bool put = false, ok = false;
    do {                                        /* a name for it that is not in use */
        ksnprintf(name, sizeof name, "gone%d", gone);
        ksnprintf(p, sizeof p, KEPT "/%s", name);
    } while (there(v, p) && ++gone < 100);
    for (const char *q = t; out && next_line(&q, line, sizeof line);) {
        const char *w = line;
        for (int i = 0; i < 4 && *w; w++) {
            if (i == 3) {
                size_t m = 0;
                while (w[m] && w[m] != ' ' && m + 1 < sizeof name)
                    from[m] = w[m], m++;
                from[m] = 0;
            }
            while (*w && *w != ' ')
                w++;
            i++;
            if (!*w)
                break;
        }
        if (starts(line, "file ") && !strcmp(w, path)) {
            if (starts(from, "gone")) {         /* begun before, and cut off: its name again */
                ksnprintf(name, sizeof name, "%s", from);
                ksnprintf(p, sizeof p, KEPT "/%s", name);
                clear_twin(v, path, p);
            }
            continue;
        }
        k += (size_t)ksnprintf(out + k, sizeof line + 1, "%s\n", line);
    }
    /* before the other files: the kernel stays last */
    if (out) {
        put_sum(a, sum);
        int m = ksnprintf(line, sizeof line, "file %s %s %s %s\n", a, a, name, path);
        char *at = out;
        out[k] = 0;
        while (*at && !starts(at, "file ")) {
            while (*at && *at++ != '\n')
                ;
        }
        if (*at) {
            memmove(at + m, at, k - (size_t)(at - out));
            memcpy(at, line, (size_t)m);
            k += (size_t)m;
            put = true;
        }
    }
    if (put && !there(v, p) && !put_file(v, next, out, (uint32_t)k) && !fat_exchange(v, list, next, false)) {
        fat_unlink(v, next);
        ok = !fat_rename(v, path, p);
    }
    kfree(t);
    kfree(out);
    kprintf("update: %s: %s\n", path, ok ? "kept with the version before" : "not kept");
    return ok;
}

bool update_finish(char *version, size_t cap, int *r)
{
    struct fat_vol *v = disk();
    uint32_t n;
    char *how = v ? get_file(v, GOING, &n, 16) : NULL;
    version[0] = 0;
    *r = 0;
    if (!how || !how[0]) {                      /* nothing was begun; what was prepared is prepared again */
        if (how)
            fat_unlink(v, GOING);
        if (v && there(v, STAGE))
            vfs_delete("/boot/" STAGE);
        kfree(how);
        return false;
    }
    kprintf("update: an installation was cut off (%s): finishing it\n", how);
    *r = install(v, strcmp(how, "back") && strcmp(how, "again") ? "new" : how, version, cap, NULL);
    kfree(how);
    return !there(v, GOING);
}

#include "package.inc"
