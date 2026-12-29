/* One program at a time: see package.h. Part of update.c, whose files and
 * lists it shares. Original code. */
#include "package.h"

#define PK_LIST  "Ninefold Application.txt"     /* in the package */
#define PK_STAGE "ninefold/Installing"
#define PK_KEPT  "ninefold/Installed"

static struct { bool busy; uint32_t done, total, changes; int result; char why[160], from[400]; package_running_fn running; } pk;

/* A name that can be a file's, and an update could not be meant by. */
static bool good_name(const char *s)
{
    if (!*s || *s == '.' || *s == ' ')
        return false;
    for (; *s; s++)
        if ((uint8_t)*s < ' ' || *s == '/' || *s == ':' || *s == '\\' || *s == '*' || *s == '?' || *s == '"' || *s == '<' || *s == '>' || *s == '|')
            return false;
    return true;
}

/* The programs' folders only: never the kernel or the System file. */
static bool may_bring(const char *p) { return (starts(p, "Applications/") || starts(p, "ninefold/")) && may_replace(p) && strcmp(p, "ninefold/System.rsrc") && !starts(p, "ninefold/Dictionary"); }

/* The list:
 *   Ninefold Application 1
 *   name Death Keeps Time
 *   version 2.0
 *   by Indigo Computers
 *   needs 1.0
 *   * what is new, a line for each
 *   file SHA-256 size path                                             */
static bool pk_read(const char *t, struct package_info *in, struct item *it, int *n)
{
    char line[400];
    size_t nn = 0;
    int k = 0;
    memset(in, 0, sizeof *in);
    if (!next_line(&t, line, sizeof line) || strcmp(line, "Ninefold Application 1"))
        return false;
    uint64_t bytes = 0;
    while (next_line(&t, line, sizeof line)) {
        if (starts(line, "name ")) {
            ksnprintf(in->name, sizeof in->name, "%s", line + 5);
        } else if (starts(line, "version ")) {
            ksnprintf(in->version, sizeof in->version, "%s", line + 8);
        } else if (starts(line, "by ")) {
            ksnprintf(in->by, sizeof in->by, "%s", line + 3);
        } else if (starts(line, "needs ")) {
            ksnprintf(in->needs, sizeof in->needs, "%s", line + 6);
        } else if (starts(line, "* ") && nn + strlen(line) < sizeof in->notes) {
            ksnprintf(in->notes + nn, sizeof in->notes - nn, "%s\n", line + 2);
            nn += strlen(in->notes + nn);
        } else if (starts(line, "file ")) {
            struct item one, *i = it ? &it[k] : &one;
            const char *p = line + 5;
            if (k == MAX_FILES || !get_sum(&p, i->sum))
                return false;
            uint32_t size = 0;
            for (; *p >= '0' && *p <= '9'; p++)
                size = size * 10 + (uint32_t)(*p - '0');
            if (*p++ != ' ' || strlen(p) >= sizeof i->path || !may_bring(p))
                return false;
            i->size = size;
            bytes += size;
            ksnprintf(i->path, sizeof i->path, "%s", p);
            const char *leaf = p;
            for (const char *q = p; *q; q++)
                if (*q == '/')
                    leaf = q + 1;
            if (!in->opens[0] && !(leaf[0] == '.' && leaf[1] == '_'))
                ksnprintf(in->opens, sizeof in->opens, "%s", p);        /* the first is the program */
            in->files += !(leaf[0] == '.' && leaf[1] == '_');
            k++;
        }
    }
    in->kb = (uint32_t)((bytes + 1023) >> 10);
    if (n)
        *n = k;
    return good_name(in->name) && in->version[0] && k;
}

static void receipt(char *out, size_t cap, const char *name) { ksnprintf(out, cap, PK_KEPT "/%s.txt", name); }

static void pk_have(struct fat_vol *v, struct package_info *in)
{
    char p[120];
    uint32_t n;
    receipt(p, sizeof p, in->name);
    char *t = v ? get_file(v, p, &n, 1024 * 1024) : NULL;
    struct package_info *old = t ? kmalloc(sizeof *old) : NULL;
    if (old && pk_read(t, old, NULL, NULL))
        ksnprintf(in->have, sizeof in->have, "%s", old->version);
    kfree(old);
    kfree(t);
}

/* The package whole and its list; NULL: *r and why say. */
static uint8_t *pk_open(const char *path, uint32_t *len, char **list, int *r, char *why)
{
    uint8_t *d = open_zip(path, PK_LIST, len, list, r);
    if (!d)
        ksnprintf(why, 160, *r == E_BADFS ? "It isn't a Ninefold application, or the file is damaged. Fetch it again." :
                  "It can't be read: %s.", vfs_strerror(*r));
    return d;
}

int package_look(const char *path, struct package_info *in, char *why)
{
    uint32_t len;
    char *list;
    int r;
    why[0] = 0;
    uint8_t *d = pk_open(path, &len, &list, &r, why);
    if (!d)
        return r;
    if (!pk_read(list, in, NULL, NULL)) {
        ksnprintf(why, 160, "Its list can't be read. It may have been made for a newer Ninefold.");
        r = E_BADFS;
    } else {
        pk_have(disk(), in);
    }
    kfree(list);
    kfree(d);
    return r;
}

struct nth { int want, i; char name[80]; };
static int pick(void *ctx, const struct vfs_dirent *d)
{
    struct nth *w = ctx;
    size_t k = strlen(d->name);
    if (d->dir || d->name[0] == '.' || k < 5 || k >= sizeof w->name || strcmp(d->name + k - 4, ".txt") || w->i++ != w->want)
        return 0;
    ksnprintf(w->name, sizeof w->name, "%s", d->name);
    return 1;
}

int package_installed(int i, struct package_info *in)
{
    struct fat_vol *v = disk();
    struct nth w = { i, 0, "" };
    char p[120];
    uint32_t n;
    vfs_list("/boot/" PK_KEPT, pick, &w);
    if (!w.name[0] || !v)
        return E_NOENT;
    ksnprintf(p, sizeof p, PK_KEPT "/%s", w.name);
    char *t = get_file(v, p, &n, 1024 * 1024);
    bool ok = t && pk_read(t, in, NULL, NULL);
    kfree(t);
    if (!ok) {                          /* still one, or those after it would not be seen */
        memset(in, 0, sizeof *in);
        w.name[strlen(w.name) - 4] = 0;
        ksnprintf(in->name, sizeof in->name, "%s", w.name);
    }
    ksnprintf(in->have, sizeof in->have, "%s", in->version);
    return 0;
}

/* ---- the second half, that can be done again from its beginning ---- */
/* Is there a list, to its last line? One cut off while it got its name is empty. */
static bool ready(struct fat_vol *v)
{
    uint32_t n = 0;
    char *t = get_file(v, PK_STAGE "/list.txt", &n, MAX_FILES * 360u + 200);
    bool ok = t && n > 5 && !strcmp(t + n - 5, "\nend\n");
    kfree(t);
    return ok;
}

/* What the version before had and this one hasn't. */
static void drop_leftovers(struct fat_vol *v, const char *new)
{
    char line[400];
    uint32_t n;
    char *old = get_file(v, PK_STAGE "/was.txt", &n, 1024 * 1024);
    const char *q = old;
    while (q && next_line(&q, line, sizeof line)) {
        uint8_t sum[32];
        const char *f = line + 5;
        if (!starts(line, "file ") || !get_sum(&f, sum))
            continue;
        while (*f >= '0' && *f <= '9')
            f++;
        if (*f++ != ' ' || !may_bring(f))
            continue;
        bool still = false;
        char other[400];
        for (const char *r = new; !still && next_line(&r, other, sizeof other);) {
            size_t a = strlen(other), b = strlen(f);
            still = starts(other, "file ") && a > b + 1 && other[a - b - 1] == ' ' && !strcmp(other + a - b, f);
        }
        if (!still)
            fat_unlink(v, f);
    }
    kfree(old);
}

static void take_back(struct fat_vol *v)        /* files that were new go again */
{
    char line[500], other[16];
    uint32_t n;
    change_places(v, PK_STAGE, true, other, sizeof other, NULL);
    char *t = get_file(v, PK_STAGE "/list.txt", &n, MAX_FILES * 360u + 200);
    for (const char *p = t; p && next_line(&p, line, sizeof line);)
        if (starts(line, "file - ")) {
            const char *q = line + 7;
            uint8_t sum[32];
            if (!get_sum(&q, sum))
                continue;
            while (*q && *q != ' ')
                q++;
            if (*q++ == ' ' && may_bring(q))              /* whole or half made */
                fat_unlink(v, q);
        }
    kfree(t);
}

static int pk_change(struct fat_vol *v)
{
    char version[16], p[120];
    uint32_t n;
    struct package_info *in = kmalloc(sizeof *in);
    char *t = get_file(v, PK_STAGE "/receipt.txt", &n, 1024 * 1024);
    int r = !in ? E_NOMEM : !t || !pk_read(t, in, NULL, NULL) ? E_BADFS : 0;
    if (!r)
        r = change_places(v, PK_STAGE, false, version, sizeof version, NULL);
    if (!r) {
        receipt(p, sizeof p, in->name);
        if (!(r = make_folders(v, p)))
            r = put_file(v, p, t, n);
        if (r) {                        /* the receipt that was, again */
            char *was = get_file(v, PK_STAGE "/was.txt", &n, 1024 * 1024);
            fat_unlink(v, p);
            if (was)
                put_file(v, p, was, n);
            kfree(was);
        } else {
            drop_leftovers(v, t);
        }
    }
    if (r && t)
        take_back(v);
    kfree(t);
    kfree(in);
    int u = fat_unlink(v, PK_STAGE "/list.txt");        /* done, or as it was: not again */
    if (!u)
        vfs_delete("/boot/" PK_STAGE);
    pk.changes++;
    return r;
}

/* ---- the first half ---- */
static bool in_use(const char *path)
{
    char p[300];
    boot_path(p, sizeof p, path);
    return pk.running && pk.running(p);
}

static int pk_prepare(char *why)
{
    static char path[400], a[65], b[65];
    struct fat_vol *v = disk();
    struct item *it = kzalloc(MAX_FILES * sizeof *it);
    struct zip_entry *e = kmalloc(sizeof *e);
    struct package_info *in = kmalloc(sizeof *in);
    uint32_t len = 0, at;
    uint8_t *d = NULL;
    char *list = NULL, *out = NULL;
    int r = 0, n = 0;
    if (!it || !e || !in) {
        r = E_NOMEM;
        goto out;
    }
    if (!v || !fat_writable(v)) {
        r = E_RDONLY;
        goto out;
    }
    if (!(d = pk_open(pk.from, &len, &list, &r, why)))
        goto out;
    if (!pk_read(list, in, it, &n)) {
        r = E_BADFS;
        goto out;
    }
    if (in->needs[0] && update_compare(in->needs, NINEFOLD_VERSION) > 0) {
        ksnprintf(why, 160, "It needs Ninefold %s, and this is %s. Update Ninefold first.", in->needs, NINEFOLD_VERSION);
        r = E_INVAL;
        goto out;
    }
    pk.total = in->kb * 2 + 1;
    boot_path(path, sizeof path, PK_STAGE);
    if (there(v, PK_STAGE) && (r = vfs_delete(path)))
        goto out;
    /* everything in it is whole, before anything is written; then it is */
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
            if (i == n)
                continue;
            uint8_t sum[32], *u = e->size == it[i].size ? kmalloc((size_t)e->size + 1) : NULL;
            if (!u) {
                r = e->size == it[i].size ? E_NOMEM : E_BADFS;
                break;
            }
            if (zip_unpack(d, len, e, u)) {
                r = E_BADFS;
            } else if (!pass) {
                sha2(256, u, e->size, sum);
                if (memcmp(sum, it[i].sum, 32))
                    r = E_BADFS;
                got += !it[i].got;
                it[i].got = true;
                it[i].had = !sum_file(v, it[i].path, it[i].old, NULL);
                need += e->size + fat_cluster_bytes(v);
                if (!r && in_use(it[i].path)) {
                    ksnprintf(why, 160, "\"%s\" is open. Quit it, then install again.", in->name);
                    r = E_BUSY;
                }
            } else {
                keep_place(v, it[i].path, u, e->size);
                sha2(256, u, e->size, it[i].sum);
                ksnprintf(path, sizeof path, PK_STAGE "/%04d", i);
                r = put_file(v, path, u, e->size);
                if (!r && !is_sum(v, path, it[i].sum)) {
                    ksnprintf(why, 160, "What was written to the disk can't be read back. The card may be failing.");
                    r = E_IO;
                }
            }
            kfree(u);
            pk.done += it[i].size >> 10;
            thread_yield();
        }
        if (r || pass)
            break;
        if (got != n) {
            r = E_BADFS;
            break;
        }
        int64_t room = fat_free_bytes(v);
        if (room >= 0 && (uint64_t)room < need + (1u << 20)) {
            ksnprintf(why, 160, "The disk is too full: %u MB more is needed.", (uint32_t)((need + (1u << 20) - (uint64_t)room) >> 20) + 1);
            r = E_NOSPC;
            break;
        }
        r = fat_mkdir(v, PK_STAGE);
    }
    if (r)
        goto out;
    size_t cap = (size_t)n * 360u + 200, k = 0;
    if (!(out = kmalloc(cap))) {
        r = E_NOMEM;
        goto out;
    }
    k = (size_t)ksnprintf(out, cap, "Files that change with \"%s\" (docs/INSTALLER.md)\nfrom -\nto %s\n", in->name, in->version);
    for (int i = 0; i < n; i++) {
        put_sum(a, it[i].old);
        put_sum(b, it[i].sum);
        k += (size_t)ksnprintf(out + k, cap - k, "file %s %s %04d %s\n", it[i].had ? a : "-", b, i, it[i].path);
    }
    k += (size_t)ksnprintf(out + k, cap - k, "end\n");
    r = put_file(v, PK_STAGE "/receipt.txt", list, (uint32_t)strlen(list));
    receipt(path, sizeof path, in->name);
    uint32_t wn;
    char *was = get_file(v, path, &wn, 1024 * 1024);
    if (!r && was)
        r = put_file(v, PK_STAGE "/was.txt", was, wn);
    kfree(was);
    if (!r)
        r = put_file(v, PK_STAGE "/new.txt", out, (uint32_t)k);
    if (!r)                             /* with this, all is ready */
        r = fat_rename(v, PK_STAGE "/new.txt", PK_STAGE "/list.txt");
    if (!r && (r = pk_change(v)) != 0)
        ksnprintf(why, 160, "It couldn't be installed: %s. Everything is as it was.", vfs_strerror(r));
out:
    if (r && !why[0])
        ksnprintf(why, 160, r == E_BADFS ? "The file is damaged. Fetch it again." : r == E_RDONLY ? "The start-up disk is locked, so nothing can be installed on it." :
                  "It couldn't be installed: %s.", vfs_strerror(r));
    kprintf("package: %s: %s\n", pk.from, r ? why : "installed");
    if (r && v && there(v, PK_STAGE) && !ready(v))
        vfs_delete("/boot/" PK_STAGE);
    kfree(out);
    kfree(list);
    kfree(d);
    kfree(in);
    kfree(e);
    kfree(it);
    return r;
}

static void installer(void *arg)
{
    (void)arg;
    pk.result = pk_prepare(pk.why);
    pk.busy = false;
    thread_exit();
}

bool package_install(const char *path, package_running_fn running)
{
    if (pk.busy || st.state == UPDATE_PREPARING)
        return false;
    pk.busy = true;
    pk.done = pk.total = 0;
    pk.result = 0;
    pk.why[0] = 0;
    pk.running = running;
    ksnprintf(pk.from, sizeof pk.from, "%s", path);
    if (!thread_create("installer", installer, NULL, -1)) {
        pk.busy = false;
        return false;
    }
    return true;
}

bool package_busy(uint32_t *done, uint32_t *total)
{
    *done = pk.done, *total = pk.total;
    return pk.busy;
}

int package_result(char *why)
{
    ksnprintf(why, 160, "%s", pk.why);
    return pk.result;
}

uint32_t package_changes(void) { return pk.changes; }

/* Its files, then what says that they are its. */
int package_remove(const char *name, package_running_fn running, char *why)
{
    struct fat_vol *v = disk();
    char p[120], line[400];
    uint32_t n;
    int r = 0;
    why[0] = 0;
    if (!v || !good_name(name) || pk.busy)
        return E_BUSY;
    receipt(p, sizeof p, name);
    char *t = get_file(v, p, &n, 1024 * 1024);
    if (!t)
        return E_NOENT;
    pk.running = running;
    for (int pass = 0; pass < 2 && !r; pass++)
        for (const char *q = t; !r && next_line(&q, line, sizeof line);) {
            uint8_t sum[32];
            const char *f = line + 5;
            if (!starts(line, "file ") || !get_sum(&f, sum))
                continue;
            while (*f >= '0' && *f <= '9')
                f++;
            if (*f++ != ' ' || !may_bring(f))
                continue;
            if (!pass && in_use(f)) {
                ksnprintf(why, 160, "\"%s\" is open. Quit it first.", name);
                r = E_BUSY;
            } else if (pass && there(v, f)) {
                r = fat_unlink(v, f);
            }
        }
    if (!r)
        r = fat_unlink(v, p);
    kfree(t);
    pk.changes++;
    if (r && !why[0])
        ksnprintf(why, 160, "It couldn't all be removed: %s.", vfs_strerror(r));
    kprintf("package: %s: %s\n", name, r ? why : "removed");
    return r;
}

/* Programs that came with Ninefold or from the shop once, and were withdrawn. */
void package_retired(void)
{
    static const char *const gone[] = { "Hellcat" };
    struct fat_vol *v = disk();
    char why[160], p[120];
    for (size_t i = 0; v && i < sizeof gone / sizeof *gone; i++) {
        package_remove(gone[i], NULL, why);
        for (int side = 0; side < 3; side++) {      /* it, its other half, and what it remembered */
            ksnprintf(p, sizeof p, "%s%s", side == 2 ? "ninefold/Preferences/" : side ? "Applications/._" : "Applications/", gone[i]);
            if (there(v, p)) {
                int r = fat_unlink(v, p);
                kprintf("package: %s is withdrawn: %s\n", p, r ? vfs_strerror(r) : "removed");
            }
        }
    }
}

bool package_finish(void)
{
    struct fat_vol *v = disk();
    if (!v || !there(v, PK_STAGE))
        return false;
    if (!ready(v)) {                    /* it wasn't ready: nothing was touched */
        vfs_delete("/boot/" PK_STAGE);
        return false;
    }
    int r = pk_change(v);
    kprintf("package: an installation was cut off: %s\n", r ? vfs_strerror(r) : "finished");
    return true;
}
