/*
 * Safety Net: see backup.h. Original code.
 *
 * One thread does it all. The card and the copy are walked side by side,
 * folder by folder: a file is the same if its size and time are, so there
 * is no list to go wrong. A new version is written to a file of its own,
 * the old one is moved aside, and only then does the new one take its
 * place, so that whenever the power goes or the stick is pulled out, each
 * file is whole somewhere. A file of the stick's is held open all along:
 * then its volume stays valid (and only gives errors) if it is pulled.
 */
#include "backup.h"
#include "clock.h"
#include "errors.h"
#include "fat.h"
#include "heap.h"
#include "kprintf.h"
#include "mutex.h"
#include "sched.h"
#include "settings.h"
#include "timer.h"
#include "vfs.h"

#define TOP     "Safety Net"
#define MARK    TOP "/About Safety Net.txt"
#define LATEST  TOP "/Latest"
#define DAYS    TOP "/Days"
#define COPYING TOP "/Copying"
#define PATH_CAP 800
#define DEPTH 24
#define CHUNK (128u << 10)
#define ROOM (24u << 20)                /* left free on the stick */
#define MAX_RUNS 400
#define HOUR 3600u
#define DAY 86400u

static mutex_t lk = MUTEX_INIT("backup");       /* st, and the requests */
static mutex_t work = MUTEX_INIT("backup-work");        /* the stick's folders */
static struct backup_status st;
static bool automatic = true, with_apps, ask_now, ask_stop;
static char *want_run, *want_path;      /* to put back */
static uint64_t since_ms, due_ms;       /* the clock of backup_poll */
static uint32_t looked;

static struct fat_vol *card, *stick;
static struct vfs_file *hold;
static char *buf;                       /* CHUNK */
static char rel[PATH_CAP], p1[PATH_CAP + 80], p2[PATH_CAP + 80];

/* ---- small things ---- */
static char low(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static int cmp(const char *a, const char *b)            /* as FAT compares names */
{
    while (*a && low(*a) == low(*b))
        a++, b++;
    return (int)(uint8_t)low(*a) - (int)(uint8_t)low(*b);
}
static bool starts(const char *s, const char *with)
{
    while (*with)
        if (low(*s++) != low(*with++))
            return false;
    return true;
}
static char *dup(const char *s)
{
    size_t n = strlen(s) + 1;
    char *d = kmalloc(n);
    if (d)
        memcpy(d, s, n);
    return d;
}
static bool push(const char *name)      /* rel goes down one */
{
    size_t n = strlen(rel), k = strlen(name);
    if (n + k + 2 > PATH_CAP)
        return false;
    if (n)
        rel[n++] = '/';
    memcpy(rel + n, name, k + 1);
    return true;
}
static void pop(size_t n) { rel[n] = 0; }

static void set_state(enum backup_state s) { mutex_lock(&lk); st.state = s; mutex_unlock(&lk); }
static void say(const char *s) { mutex_lock(&lk); ksnprintf(st.note, sizeof st.note, "%s", s); mutex_unlock(&lk); }
static bool stopping(void) { return __atomic_load_n(&ask_stop, __ATOMIC_RELAXED); }

/* ---- dates: a run's name and seconds since 1904 ---- */
static uint32_t days_to(uint32_t y, uint32_t m, uint32_t d)     /* 1 March 0000 is day 0 */
{
    if (m < 3)
        y--, m += 12;
    return y * 365 + y / 4 - y / 100 + y / 400 + (153 * (m - 3) + 2) / 5 + d - 1;
}
#define EPOCH 695361u                   /* days_to(1904, 1, 1) */
static void name_of(uint32_t t, char out[24])
{
    uint32_t z = t / DAY + EPOCH, s = t % DAY, era = z / 146097, doe = z - era * 146097;
    uint32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    uint32_t mp = (5 * doy + 2) / 153, d = doy - (153 * mp + 2) / 5 + 1, m = mp < 10 ? mp + 3 : mp - 9;
    ksnprintf(out, 24, "%04u-%02u-%02u %02u.%02u.%02u", yoe + era * 400 + (m < 3), m, d, s / 3600, s / 60 % 60, s % 60);
}
static uint32_t time_of(const char *n)  /* 0: not a run's name */
{
    static const char like[] = "0000-00-00 00.00.00";
    uint32_t v[6] = { 0 };
    int k = 0;
    for (int i = 0; i < 19; i++) {
        if (like[i] != '0') {
            if (n[i] != like[i])
                return 0;
            k++;
        } else if (n[i] < '0' || n[i] > '9') {
            return 0;
        } else {
            v[k] = v[k] * 10 + (uint32_t)(n[i] - '0');
        }
    }
    if (n[19] || v[0] < 1904 || v[0] > 2039 || !v[1] || v[1] > 12 || !v[2] || v[2] > 31 || v[3] > 23 || v[4] > 59 || v[5] > 59)
        return 0;
    return (days_to(v[0], v[1], v[2]) - EPOCH) * DAY + v[3] * 3600 + v[4] * 60 + v[5];
}

/* ---- a folder's entries, in order of name ---- */
struct ent { char *name; uint32_t size; uint16_t date, time; bool dir, seen; int from; };
struct list { struct ent *e; int n, cap; bool nomem; };
static void list_free(struct list *l)
{
    for (int i = 0; i < l->n; i++)
        kfree(l->e[i].name);
    kfree(l->e);
    memset(l, 0, sizeof *l);
}
static struct ent *list_add(struct list *l, const char *name)
{
    if (l->n == l->cap) {
        int cap = l->cap ? l->cap * 2 : 32;
        struct ent *e = kmalloc((size_t)cap * sizeof *e);
        if (!e) {
            l->nomem = true;
            return NULL;
        }
        if (l->n)
            memcpy(e, l->e, (size_t)l->n * sizeof *e);
        kfree(l->e);
        l->e = e, l->cap = cap;
    }
    struct ent *e = &l->e[l->n];
    memset(e, 0, sizeof *e);
    if (!(e->name = dup(name))) {
        l->nomem = true;
        return NULL;
    }
    l->n++;
    return e;
}
static int list_item(void *ctx, const struct fat_dirent *d)
{
    struct list *l = ctx;
    struct ent *e = list_add(l, d->name);
    if (!e)
        return 1;
    e->size = d->size, e->date = d->wdate, e->time = d->wtime, e->dir = d->attr & FAT_ATTR_DIR;
    return 0;
}
static void list_sort(struct list *l)
{
    for (int gap = l->n / 2; gap; gap /= 2)
        for (int i = gap; i < l->n; i++) {
            struct ent t = l->e[i];
            int k = i;
            for (; k >= gap && cmp(l->e[k - gap].name, t.name) > 0; k -= gap)
                l->e[k] = l->e[k - gap];
            l->e[k] = t;
        }
}
static struct ent *list_find(struct list *l, const char *name)
{
    int a = 0, b = l->n;
    while (a < b) {
        int m = (a + b) / 2, c = cmp(name, l->e[m].name);
        if (!c)
            return &l->e[m];
        if (c < 0)
            b = m;
        else
            a = m + 1;
    }
    return NULL;
}
static int list_read(struct fat_vol *v, const char *path, struct list *l)       /* a folder that isn't there is empty */
{
    memset(l, 0, sizeof *l);
    int r = fat_list(v, path, list_item, l);
    if (l->nomem)
        r = E_NOMEM;
    if (r == E_NOENT || r == E_NOTDIR)
        r = 0;
    if (r < 0)
        list_free(l);
    else
        list_sort(l);
    return r < 0 ? r : 0;
}

/* ---- the stick's folders ---- */
static int need_dirs(struct fat_vol *v, char *path)     /* those the file `path` is in */
{
    struct fat_dirent *d = kmalloc(sizeof *d);
    int r = d ? 0 : E_NOMEM;
    size_t n = strlen(path);
    while (n && path[n] != '/')
        n--;
    if (!r && n) {
        path[n] = 0;
        r = fat_stat(v, path, d);
        if (r == E_NOENT)
            r = 1;
        path[n] = '/';
    }
    for (size_t i = 1; r == 1 && path[i]; i++) {
        if (path[i] != '/')
            continue;
        path[i] = 0;
        int m = fat_mkdir(v, path);
        path[i] = '/';
        if (m && m != E_EXIST)
            r = m;
        if (i == n)
            break;
    }
    kfree(d);
    return r < 0 ? r : 0;
}
/* A file, or a folder and all in it. `path` is a buffer with room for more. */
static int del_tree(struct fat_vol *v, char *path, int cap, int depth)
{
    int r = fat_unlink(v, path);
    if (r != E_NOTEMPTY)
        return r == E_NOENT || r == E_NOTDIR ? 0 : r;
    struct list l;
    if (depth > DEPTH)
        return E_RANGE;
    if ((r = list_read(v, path, &l)))
        return r;
    size_t n = strlen(path);
    for (int i = 0; i < l.n && !r; i++) {
        if (n + strlen(l.e[i].name) + 2 > (size_t)cap) {
            r = E_RANGE;
            break;
        }
        path[n] = '/';
        memcpy(path + n + 1, l.e[i].name, strlen(l.e[i].name) + 1);
        r = del_tree(v, path, cap, depth + 1);
        path[n] = 0;
    }
    list_free(&l);
    return r ? r : fat_unlink(v, path);
}

/* ---- text that grows ---- */
struct text { char *s; uint32_t n, cap; };
static bool put(struct text *t, const char *a, const char *b, const char *c)
{
    uint32_t la = (uint32_t)strlen(a), lb = (uint32_t)strlen(b), lc = (uint32_t)strlen(c), need = t->n + la + lb + lc + 1;
    if (need > t->cap) {
        uint32_t cap = MAX(need, t->cap * 2 + 1024);
        char *s = kmalloc(cap);
        if (!s)
            return false;
        if (t->n)
            memcpy(s, t->s, t->n);
        kfree(t->s);
        t->s = s, t->cap = cap;
    }
    memcpy(t->s + t->n, a, la);
    memcpy(t->s + t->n + la, b, lb);
    memcpy(t->s + t->n + la + lb, c, lc + 1);
    t->n += la + lb + lc;
    return true;
}
static int save_text(const char *path, const char *a, const char *b)
{
    int r;
    struct fat_file *f = fat_open(stick, path, FAT_O_WRITE | FAT_O_CREATE | FAT_O_TRUNC, &r);
    if (!f)
        return r;
    r = fat_write(f, a, (uint32_t)strlen(a));
    if (r >= 0 && b && *b)
        r = fat_write(f, b, (uint32_t)strlen(b));
    fat_close(f);
    return r < 0 ? r : 0;
}
static char *load_text(const char *path)        /* NULL: there is none */
{
    int r;
    struct fat_file *f = fat_open(stick, path, FAT_O_READ, &r);
    if (!f)
        return NULL;
    uint32_t n = MIN(fat_size(f), 16u << 20);
    char *s = kmalloc(n + 1);
    if (s && n && fat_read(f, s, n) != (int)n) {
        kfree(s);
        s = NULL;
    }
    if (s)
        s[n] = 0;
    fat_close(f);
    return s;
}

/* ---- the runs ---- */
struct runs { uint32_t *t; int n; };    /* the newest first */
static int runs_read(struct runs *o)
{
    struct list l;
    o->t = NULL, o->n = 0;
    int r = list_read(stick, DAYS, &l);
    if (r)
        return r;
    if (l.n && !(o->t = kmalloc((size_t)l.n * sizeof *o->t)))
        r = E_NOMEM;
    for (int i = l.n - 1; i >= 0 && !r; i--) {
        uint32_t t = l.e[i].dir ? time_of(l.e[i].name) : 0;
        if (t)
            o->t[o->n++] = t;
    }
    list_free(&l);
    return r;
}
static void run_path(char *out, uint32_t t, const char *a, const char *b)
{
    char n[24];
    name_of(t, n);
    ksnprintf(out, PATH_CAP + 80, DAYS "/%s%s%s%s", n, a, b && *b ? "/" : "", b ? b : "");
}
static uint32_t number(const char **s)
{
    uint32_t v = 0;
    while (**s && **s != '\n' && (**s < '0' || **s > '9'))
        ++*s;
    while (**s >= '0' && **s <= '9')
        v = v * 10 + (uint32_t)(*(*s)++ - '0');
    return v;
}

/* The run under way. Its folder is made when there is something to put in it. */
static uint32_t now_run;
static bool first_run, made_run;
static struct text notes;
static uint32_t n_add, n_change, n_remove;
static bool put_note(const char *mark, const char *path, const char *end) { return put(&notes, mark, path, end); }
static int write_notes(uint32_t run, const struct text *t, uint32_t a, uint32_t c, uint32_t d)
{
    char head[80];
    ksnprintf(head, sizeof head, "%u added, %u changed, %u removed\n", a, c, d);
    run_path(p2, run, "/Changes.txt", NULL);
    int r = need_dirs(stick, p2);
    return r ? r : save_text(p2, head, t->s);
}

static int prune(void);
static int make_room(uint32_t bytes)
{
    for (;;) {
        int64_t room = fat_free_bytes(stick);
        if (room < 0)
            return (int)room;
        if (room >= (int64_t)bytes + ROOM)
            return 0;
        int r = prune();
        if (r)
            return r;
    }
}

/* What is at rel in Latest goes to this run's Files. */
static int archive(bool dir, bool gone)
{
    ksnprintf(p1, sizeof p1, LATEST "/%s", rel);
    run_path(p2, now_run, "/Files", rel);
    int r = need_dirs(stick, p2);
    if (!r)
        r = fat_rename(stick, p1, p2);
    if (r == E_EXIST)                   /* something of that name went before it, in this run */
        r = del_tree(stick, p1, sizeof p1, 0);
    made_run = true;
    if (!r)
        r = put_note(gone ? "-" : "*", rel, dir ? "/\n" : "\n") ? 0 : E_NOMEM;
    if (gone)
        n_remove++;
    else
        n_change++;
    return r;
}

static int same_bytes(struct fat_vol *va, const char *a, struct fat_vol *vb, const char *b)     /* 1: yes */
{
    int r = 0, r2;
    struct fat_file *fa = fat_open(va, a, FAT_O_READ, &r), *fb = fat_open(vb, b, FAT_O_READ, &r2);
    if (fa && fb) {
        uint32_t left = fat_size(fa), half = CHUNK / 2;
        r = left == fat_size(fb);
        while (left && r == 1) {
            uint32_t k = MIN(left, half);
            if (fat_read(fa, buf, k) != (int)k || fat_read(fb, buf + half, k) != (int)k || memcmp(buf, buf + half, k))
                r = 0;
            left -= k;
            thread_yield();
        }
    } else {
        r = 0;
    }
    if (fa)
        fat_close(fa);
    if (fb)
        fat_close(fb);
    return r;
}

/* The whole of a file, to a new one. from_error: it could not be read. */
static int copy_file(struct fat_vol *from, const char *a, struct fat_vol *to, const char *b, bool *from_error)
{
    int r;
    *from_error = false;
    struct fat_file *in = fat_open(from, a, FAT_O_READ, &r);
    if (!in) {
        *from_error = true;
        return r;
    }
    struct fat_file *out = fat_open(to, b, FAT_O_WRITE | FAT_O_CREATE | FAT_O_TRUNC, &r);
    if (out) {
        uint32_t left = fat_size(in);
        r = 0;
        while (left && !r) {
            uint32_t k = MIN(left, CHUNK);
            if (stopping()) {
                r = E_CANCELED;
            } else if (fat_read(in, buf, k) != (int)k) {
                r = E_IO;
                *from_error = true;
            } else {
                int w = fat_write(out, buf, k);
                r = w < 0 ? w : w != (int)k ? E_NOSPC : 0;
            }
            left -= k;
            mutex_lock(&lk);
            st.done_kb += (k + 1023) / 1024;
            mutex_unlock(&lk);
            thread_sleep_ms(1);         /* somebody else may be waiting for the card */
        }
        fat_close(out);
    }
    fat_close(in);
    return r;
}

/* ---- what is kept ---- */
static bool skipped(const char *name)   /* the item `name` of the folder rel */
{
    if (!rel[0])
        return name[0] == '.' || vfs_startup_name(name) || !cmp(name, TOP) || !cmp(name, "System Volume Information") ||
               (!with_apps && !cmp(name, "Applications"));
    if (cmp(rel, "ninefold"))
        return false;
    /* An update brings these, or they are only of use while it runs. */
    static const char *const not[] = { "allow-writes", "System.rsrc", "Dictionary", "Dictionary Copyright.txt", "log.txt", "Update",
                                       "Previous System", "Update in progress.txt", "Installing", "Installed" };
    if (name[0] == '.' && name[1] == '_')
        name += 2;
    for (size_t i = 0; i < sizeof not / sizeof not[0]; i++)
        if (!cmp(name, not[i]))
            return true;
    return false;
}
/* These change by themselves all day: alone they are no reason for a
 * version to be kept, but the latest of them is. */
static bool quiet(void) { return !cmp(rel, "ninefold/settings.txt") || !cmp(rel, "ninefold/positions.txt") || starts(rel, "ninefold/Recent Items"); }

enum { COUNT, COPY, QUIET };            /* what a walk does */
static int unread;                      /* files of the card's that can't be read */
static int walk(int mode, int depth)
{
    struct list a, b;
    if (depth > DEPTH)
        return 0;
    int r = list_read(card, rel[0] ? rel : "/", &a);
    if (r)
        return r;
    ksnprintf(p1, sizeof p1, LATEST "/%s", rel);
    if ((r = list_read(stick, p1, &b))) {
        list_free(&a);
        return r;
    }
    size_t n = strlen(rel);
    for (int i = 0; i < b.n && !r && mode == COPY; i++) {
        struct ent *s = list_find(&a, b.e[i].name);
        if ((s && s->dir == b.e[i].dir && !skipped(s->name)) || !push(b.e[i].name))
            continue;
        r = archive(b.e[i].dir, !s || skipped(s->name));
        b.e[i].seen = true;             /* gone from there */
        pop(n);
    }
    for (int i = 0; i < a.n && !r; i++) {
        struct ent *s = &a.e[i], *d = list_find(&b, s->name);
        if (d && d->seen)
            d = NULL;
        if (skipped(s->name) || !push(s->name))
            continue;
        thread_yield();
        if (stopping()) {
            r = E_CANCELED;
        } else if (s->dir) {
            if (!d && mode == COPY) {
                ksnprintf(p1, sizeof p1, LATEST "/%s", rel);
                r = fat_mkdir(stick, p1);
                r = r == E_EXIST ? 0 : r;
                if (!r && !first_run && !put_note("+", rel, "/\n"))
                    r = E_NOMEM;
            }
            if (!r)
                r = walk(mode, depth + 1);
        } else if (!d || d->dir || d->size != s->size || d->date != s->date || d->time != s->time) {
            bool from_error = false, q = quiet();
            if (mode == COUNT) {
                mutex_lock(&lk);
                st.total_kb += (s->size + 1023) / 1024;
                mutex_unlock(&lk);
            } else if (q == (mode == QUIET)) {
                ksnprintf(p1, sizeof p1, LATEST "/%s", rel);
                if (d && !d->dir && d->size == s->size && same_bytes(card, rel, stick, p1)) {
                    r = fat_touch(stick, p1, s->date, s->time);
                    mutex_lock(&lk);
                    st.done_kb += (s->size + 1023) / 1024;
                    mutex_unlock(&lk);
                } else if (!(r = make_room(s->size)) && !(r = copy_file(card, rel, stick, COPYING, &from_error))) {
                    if (d && q && !made_run)
                        r = fat_unlink(stick, p1);
                    else if (d)
                        r = archive(false, false);
                    ksnprintf(p1, sizeof p1, LATEST "/%s", rel);
                    if (!r)
                        r = fat_rename(stick, COPYING, p1);
                    if (!r)
                        r = fat_touch(stick, p1, s->date, s->time);
                    if (!r && !d) {
                        n_add += !q;
                        if (!first_run && !put_note("+", rel, "\n"))
                            r = E_NOMEM;
                    }
                    mutex_lock(&lk);
                    st.files++;
                    mutex_unlock(&lk);
                }
                if (r && from_error) {  /* the rest can still be saved */
                    unread++;
                    r = 0;
                }
            }
        }
        pop(n);
    }
    list_free(&a);
    list_free(&b);
    return r;
}

/* ---- fewer of the old ones ---- */
/* What `from` holds goes into `to`, and wins. Both are buffers of p1's size. */
static int pour(char *from, char *to, int depth)
{
    struct list a, b;
    if (depth > DEPTH)
        return E_RANGE;
    int r = list_read(stick, from, &a);
    if (r)
        return r;
    if ((r = list_read(stick, to, &b))) {
        list_free(&a);
        return r;
    }
    size_t n = strlen(from), m = strlen(to), cap = PATH_CAP + 80;
    for (int i = 0; i < a.n && !r; i++) {
        const char *s = a.e[i].name;
        size_t k = strlen(s);
        struct ent *d = list_find(&b, s);
        if (n + k + 2 > cap || m + k + 2 > cap)
            continue;
        from[n] = to[m] = '/';
        memcpy(from + n + 1, s, k + 1);
        memcpy(to + m + 1, s, k + 1);
        if (d && d->dir && a.e[i].dir)
            r = pour(from, to, depth + 1);
        else if (!d || !(r = del_tree(stick, to, (int)cap, 0)))
            r = fat_rename(stick, from, to);
        from[n] = to[m] = 0;
    }
    list_free(&a);
    list_free(&b);
    return r;
}
/* The run `a` is forgotten, and `b`, the next one after it, goes back over
 * both: what `a` set aside is the older, so it is the one to keep; what `a`
 * brought was not there before, so what `b` set aside of that can go. */
static int merge(uint32_t a, uint32_t b)
{
    char *q1 = kmalloc(PATH_CAP + 80), *q2 = kmalloc(PATH_CAP + 80);
    int r = q1 && q2 ? 0 : E_NOMEM;
    struct text t = { 0 };
    char *ta = NULL, *tb = NULL;
    if (!r) {
        run_path(q1, a, "/Changes.txt", NULL);
        run_path(q2, b, "/Changes.txt", NULL);
        ta = load_text(q1);
        tb = load_text(q2);
        const char *hb = tb ? tb : "";
        uint32_t na = number(&hb), nc = number(&hb), nd = number(&hb);
        for (int side = 0; side < 2 && !r; side++)
            for (char *s = side ? tb : ta; s && *s && !r;) {
                char *e = s;
                while (*e && *e != '\n')
                    e++;
                bool more = *e;
                *e = 0;
                if (*s == '+') {
                    if (!side) {
                        size_t k = strlen(s);
                        bool dir = s[k - 1] == '/';
                        if (dir)
                            s[k - 1] = 0;
                        run_path(q2, b, "/Files", s + 1);
                        r = del_tree(stick, q2, PATH_CAP + 80, 0);
                        if (dir)
                            s[k - 1] = '/';
                    }
                    if (!r && !put(&t, s, "\n", ""))
                        r = E_NOMEM;
                } else if (side && (*s == '*' || *s == '-') && !put(&t, s, "\n", "")) {
                    r = E_NOMEM;
                }
                s = more ? e + 1 : e;
            }
        if (!r)
            r = write_notes(b, &t, na, nc, nd);
    }
    if (!r) {
        run_path(q1, a, "/Files", NULL);
        run_path(q2, b, "/Files", NULL);
        size_t n = strlen(q2);
        memcpy(q2 + n, "/x", 3);
        r = need_dirs(stick, q2);
        q2[n] = 0;
        if (!r)
            r = pour(q1, q2, 0);
    }
    if (!r) {
        run_path(q1, a, "", NULL);
        r = del_tree(stick, q1, PATH_CAP + 80, 0);
    }
    kfree(ta);
    kfree(tb);
    kfree(t.s);
    kfree(q1);
    kfree(q2);
    mutex_lock(&lk);
    st.serial++;
    mutex_unlock(&lk);
    return r;
}
/* The stick is full: the oldest goes. The one after it is then the oldest,
 * and what it set aside is of no use. */
static int prune(void)
{
    struct runs v;
    int r = runs_read(&v);
    if (!r && (v.n < 2 || v.t[v.n - 2] >= now_run))
        r = E_NOSPC;
    char *q = r ? NULL : kmalloc(PATH_CAP + 80);
    if (!r && !q)
        r = E_NOMEM;
    if (!r) {
        kprintf("backup: the stick is full: the oldest backup goes\n");
        run_path(q, v.t[v.n - 1], "", NULL);
        r = del_tree(stick, q, PATH_CAP + 80, 0);
        run_path(q, v.t[v.n - 2], "/Files", NULL);
        if (!r)
            r = del_tree(stick, q, PATH_CAP + 80, 0);
    }
    kfree(q);
    kfree(v.t);
    mutex_lock(&lk);
    st.serial++;
    mutex_unlock(&lk);
    return r;
}
/* Every backup of the last day is kept, then one of each day for two
 * months, then one a month. */
static int thin(void)
{
    struct runs v;
    int r = runs_read(&v);
    uint32_t now = now_run;
    for (int i = v.n - 1; i > 0 && !r && !stopping(); i--) {
        uint32_t a = v.t[i], b = v.t[i - 1], age = now > b ? now - b : 0;
        if (age < DAY && v.n <= MAX_RUNS - 40)
            break;
        if (age < 60 * DAY ? a / DAY == b / DAY : a / (30 * DAY) == b / (30 * DAY))
            r = merge(a, b);
    }
    kfree(v.t);
    return r;
}

/* ---- the stick ---- */
bool backup_is_stick(int i)
{
    struct vfs_volume *v = i > 0 ? vfs_volume(i) : NULL;
    if (!v || v->kind != VFS_FAT)
        return false;
    struct vfs_dirent *d = kmalloc(sizeof *d);
    char p[80];
    ksnprintf(p, sizeof p, "/%s/" MARK, v->name);
    bool yes = d && !vfs_stat(p, d) && !d->dir;
    kfree(d);
    return yes;
}
static bool take(void)                  /* find it and hold it */
{
    int i = 1, r;
    while (i < vfs_volume_count() && !backup_is_stick(i))
        i++;
    struct vfs_volume *v = vfs_volume(i);
    char name[32] = "", p[80];
    if (v) {
        ksnprintf(name, sizeof name, "%s", v->name);
        ksnprintf(p, sizeof p, "/%s/" MARK, name);
        const char *rest;
        hold = vfs_open(p, VFS_DATA, &r);
        if (!hold || vfs_resolve(p, &v, &rest)) {
            if (hold)
                vfs_close(hold);
            hold = NULL;
            name[0] = 0;
        } else {
            stick = v->fat;
        }
    }
    mutex_lock(&lk);
    if (cmp(st.stick, name)) {
        ksnprintf(st.stick, sizeof st.stick, "%s", name);
        st.last = 0;
        st.serial++;
    }
    mutex_unlock(&lk);
    card = vfs_volume_count() && vfs_volume(0)->kind == VFS_FAT ? vfs_volume(0)->fat : NULL;
    if (hold && !card) {
        vfs_close(hold);
        hold = NULL;
    }
    return hold != NULL;
}
static void let_go(void)
{
    if (hold)
        vfs_close(hold);
    hold = NULL;
    stick = NULL;
}
static void read_last(void)
{
    char *s = load_text(TOP "/Last Backup.txt");
    uint32_t t = s ? time_of(s) : 0;
    kfree(s);
    mutex_lock(&lk);
    st.last = t;
    mutex_unlock(&lk);
}

int backup_use(int i)
{
    static const char about[] =
        "This is a Safety Net: a copy of the files of a computer with Ninefold on it.\r\n\r\n"
        "\"Latest\" holds them as they are now, as plain files: any computer can read them.\r\n"
        "\"Days\" holds what they were like before. Let Safety Net look after that folder:\r\n"
        "open it on Ninefold to choose a day and put things back.\r\n\r\n"
        "Settings, saved passwords and letters are here too, so keep this somewhere safe.\r\n";
    struct vfs_volume *v = i > 0 ? vfs_volume(i) : NULL;
    if (!v || v->kind != VFS_FAT)
        return E_NODEV;
    int r = vfs_allow_writes(i);
    char p[80];
    if (!r) {
        ksnprintf(p, sizeof p, "/%s/" TOP, v->name);
        r = vfs_mkdir(p);
        r = r == E_EXIST ? 0 : r;
    }
    if (!r) {
        ksnprintf(p, sizeof p, "/%s/" MARK, v->name);
        r = vfs_write_file(p, about, sizeof about - 1);
    }
    if (!r)
        backup_now();
    return r;
}

static const char *in_words(int r)
{
    return r == E_NOSPC ? "The disk is full." : r == E_RDONLY ? "The disk can't be written to." : r == E_NOMEM ? "There isn't enough memory." :
           r == E_CANCELED ? "It was stopped." : "The disk was taken out, or can't be read.";
}

static void run(void)
{
    struct runs v = { 0 };
    int r = E_NOMEM;
    mutex_lock(&lk);
    st.state = BACKUP_LOOKING;
    st.done_kb = st.total_kb = st.files = st.kept = 0;
    st.note[0] = 0;
    mutex_unlock(&lk);
    n_add = n_change = n_remove = 0;
    unread = 0;
    made_run = false;
    notes.n = 0;
    rel[0] = 0;
    now_run = clock_now();
    if ((buf = kmalloc(CHUNK)) && !(r = runs_read(&v))) {
        if (v.n && now_run <= v.t[0])
            now_run = v.t[0] + 1;       /* the clock was wrong, then or now */
        first_run = !v.n;
        fat_unlink(stick, COPYING);
        fat_mkdir(stick, LATEST);
        fat_mkdir(stick, DAYS);
        r = walk(COUNT, 0);
        rel[0] = 0;
        if (!r) {
            set_state(BACKUP_COPYING);
            r = walk(COPY, 0);
        }
        rel[0] = 0;
        bool any = n_add || n_change || n_remove || notes.n;
        made_run |= any;
        if (!r)
            r = walk(QUIET, 0);
        rel[0] = 0;
        fat_unlink(stick, COPYING);
        if (any || (first_run && !r)) {
            int e = write_notes(now_run, &notes, n_add, n_change, n_remove);
            r = r ? r : e;
        }
        if (!r) {
            set_state(BACKUP_TIDYING);
            r = thin();
        }
        if (!r) {
            char t[28], n[24];
            uint32_t now = clock_now();
            name_of(now, n);
            ksnprintf(t, sizeof t, "%s", n);
            r = save_text(TOP "/Last Backup.txt", t, "");
            mutex_lock(&lk);
            st.last = now;
            mutex_unlock(&lk);
        }
    }
    kfree(v.t);
    kfree(buf);
    kfree(notes.s);
    memset(&notes, 0, sizeof notes);
    buf = NULL;
    kprintf("backup: %u added, %u changed, %u removed: %s\n", n_add, n_change, n_remove, r ? vfs_strerror(r) : "ok");
    mutex_lock(&lk);
    st.serial++;
    st.state = BACKUP_IDLE;
    if (r)
        ksnprintf(st.note, sizeof st.note, "%s", in_words(r));
    else if (unread)
        ksnprintf(st.note, sizeof st.note, "%d %s couldn't be read, and %s not in the backup.", unread, unread == 1 ? "file" : "files",
                  unread == 1 ? "is" : "are");
    mutex_unlock(&lk);
}

/* ---- as it was then ---- */
/* The runs after the one looked at, with what they added. */
static struct { uint32_t at; uint32_t serial; int n; uint32_t *t; char **added; } past;
static void past_free(void)
{
    for (int i = 0; i < past.n; i++)
        kfree(past.added[i]);
    kfree(past.added);
    kfree(past.t);
    memset(&past, 0, sizeof past);
}
static int past_load(uint32_t at)
{
    if (past.at == at && past.serial == st.serial && at)
        return 0;
    past_free();
    struct runs v;
    int r = runs_read(&v), n = 0;
    while (!r && n < v.n && v.t[n] > at)
        n++;
    if (!r && (n >= v.n || v.t[n] != at))
        r = E_NOENT;
    if (!r && n && !(past.added = kzalloc((size_t)n * sizeof *past.added)))
        r = E_NOMEM;
    for (int i = 0; i < n && !r; i++) {
        run_path(p1, v.t[i], "/Changes.txt", NULL);
        past.added[i] = load_text(p1);
        past.n = i + 1;
    }
    past.t = v.t;
    if (r) {
        past_free();
        return r;
    }
    past.at = at, past.serial = st.serial;
    return 0;
}
static int then(const char *folder, struct list *o)     /* the folder as it was; from says where each is */
{
    ksnprintf(p1, sizeof p1, LATEST "/%s", folder);
    int r = list_read(stick, p1, o);
    size_t k = strlen(folder);
    for (int i = 0; i < past.n && !r; i++) {
        for (const char *s = past.added[i]; s && *s;) {
            const char *e = s;
            while (*e && *e != '\n')
                e++;
            size_t n = (size_t)(e - s) - 1;
            const char *q = s + 1;
            bool here = *s == '+' && n > k;
            for (size_t j = 0; j < k && here; j++)
                here = low(q[j]) == low(folder[j]);
            if (here && k)
                here = q[k] == '/';
            if (here) {
                q += k ? k + 1 : 0, n -= k ? k + 1 : 0;
                if (n && q[n - 1] == '/')
                    n--;
                for (size_t j = 0; j < n && here; j++)
                    here = q[j] != '/';
                if (here && n && n < 256) {
                    char *name = kmalloc(n + 1);
                    if (name) {
                        memcpy(name, q, n);
                        name[n] = 0;
                        struct ent *x = list_find(o, name);
                        if (x) {
                            kfree(x->name);
                            o->n--;
                            memmove(x, x + 1, (size_t)(o->e + o->n - x) * sizeof *x);
                        }
                        kfree(name);
                    }
                }
            }
            s = *e ? e + 1 : e;
        }
        struct list f;
        run_path(p1, past.t[i], "/Files", folder);
        if ((r = list_read(stick, p1, &f)))
            break;
        bool more = false;
        for (int j = 0; j < f.n; j++) {
            struct ent *x = more ? NULL : list_find(o, f.e[j].name);
            for (int m = 0; more && m < o->n && !x; m++)
                x = cmp(o->e[m].name, f.e[j].name) ? NULL : &o->e[m];
            if (!x) {
                x = list_add(o, f.e[j].name);
                more = true;
            } else if (x->dir && f.e[j].dir) {
                continue;               /* only a part of it was set aside */
            }
            if (x)
                x->size = f.e[j].size, x->date = f.e[j].date, x->time = f.e[j].time, x->dir = f.e[j].dir, x->from = i + 1;
        }
        if (o->nomem)
            r = E_NOMEM;
        if (more)
            list_sort(o);
        list_free(&f);
    }
    if (r)
        list_free(o);
    return r;
}
static void where_is(char *out, const char *path, int from)
{
    if (from)
        run_path(out, past.t[from - 1], "/Files", path);
    else
        ksnprintf(out, PATH_CAP + 80, LATEST "/%s", path);
}

static bool begin_read(int *r)          /* the app asks; the thread must be idle */
{
    mutex_lock(&lk);
    bool idle = st.state == BACKUP_IDLE && !ask_now && !want_run;
    mutex_unlock(&lk);
    *r = E_BUSY;
    if (!idle)
        return false;
    mutex_lock(&work);
    *r = E_NODEV;
    if (take())
        return true;
    mutex_unlock(&work);
    return false;
}
static void end_read(void)
{
    let_go();
    mutex_unlock(&work);
}

int backup_runs(struct backup_run *out, int max)
{
    int r, n = 0;
    if (!begin_read(&r))
        return r;
    struct runs v;
    r = runs_read(&v);
    for (; n < v.n && n < max && !r; n++) {
        struct backup_run *o = &out[n];
        memset(o, 0, sizeof *o);
        o->when = v.t[n];
        name_of(v.t[n], o->name);
        run_path(p1, v.t[n], "/Changes.txt", NULL);
        int e;
        struct fat_file *f = fat_open(stick, p1, FAT_O_READ, &e);
        if (f) {
            char h[81];
            int k = fat_read(f, h, 80);
            h[MAX(k, 0)] = 0;
            const char *s = h;
            o->added = number(&s), o->changed = number(&s), o->removed = number(&s);
            fat_close(f);
        }
    }
    kfree(v.t);
    end_read();
    return r ? r : n;
}

int backup_list(const char *run_name, const char *folder, struct backup_item *out, int max, int *total)
{
    int r, n = 0;
    *total = 0;
    if (strlen(folder) >= PATH_CAP)
        return E_RANGE;
    if (!begin_read(&r))
        return r;
    struct list l;
    if (!(r = past_load(time_of(run_name))) && !(r = then(folder, &l))) {
        for (int i = 0; i < l.n; i++) {
            const struct ent *e = &l.e[i];
            if (e->name[0] == '.' && e->name[1] == '_')
                continue;               /* a part of the file of that name */
            if (n < max) {
                struct backup_item *o = &out[n++];
                memset(o, 0, sizeof *o);
                ksnprintf(o->name, sizeof o->name, "%s", e->name);
                o->dir = e->dir, o->size = e->size, o->date = e->date, o->time = e->time, o->from = e->from;
            }
            ++*total;
        }
        list_free(&l);
    }
    end_read();
    return r ? r : n;
}

/* One item of a folder as it was then. */
static int find_then(const char *path, struct ent *out)
{
    char *q = dup(path);
    if (!q)
        return E_NOMEM;
    size_t n = strlen(q);
    while (n && q[n] != '/')
        n--;
    const char *leaf = n ? q + n + 1 : q;
    if (n)
        q[n] = 0;
    struct list l;
    int r = then(n ? q : "", &l);
    if (!r) {
        struct ent *e = list_find(&l, leaf);
        if (e)
            *out = *e;
        out->name = NULL;
        r = e ? 0 : E_NOENT;
        list_free(&l);
    }
    kfree(q);
    return r;
}

int backup_where(const char *run_name, const char *path, char *out, int cap)
{
    int r;
    struct ent e;
    if (strlen(path) >= PATH_CAP)
        return E_RANGE;
    if (!begin_read(&r))
        return r;
    if (!(r = past_load(time_of(run_name))) && !(r = find_then(path, &e))) {
        where_is(p1, path, e.from);
        ksnprintf(out, (size_t)cap, "/%s/%s", st.stick, p1);
    }
    end_read();
    return r;
}

/* ---- putting back ---- */
static int step_aside(void)             /* the file at rel gets another name */
{
    char *a = kmalloc(PATH_CAP + 80), *b = kmalloc(PATH_CAP + 80);
    int r = a && b ? E_EXIST : E_NOMEM;
    size_t n = strlen(rel), dot = n;
    for (size_t i = n; i-- > 0 && rel[i] != '/';)
        if (rel[i] == '.' && n - i <= 5 && i && rel[i - 1] != '/') {
            dot = i;
            break;
        }
    for (int k = 1; k < 100 && r == E_EXIST; k++) {
        ksnprintf(a, PATH_CAP + 80, "/boot/%s", rel);
        ksnprintf(b, PATH_CAP + 80, "/boot/%s", rel);
        if (k == 1)
            ksnprintf(b + 6 + dot, PATH_CAP + 74 - dot, " (replaced)%s", rel + dot);
        else
            ksnprintf(b + 6 + dot, PATH_CAP + 74 - dot, " (replaced %d)%s", k, rel + dot);
        r = vfs_rename(a, b);
    }
    kfree(a);
    kfree(b);
    mutex_lock(&lk);
    st.kept += !r;
    mutex_unlock(&lk);
    return r;
}
static int put_file(const struct ent *e, bool part)
{
    struct fat_dirent *d = kmalloc(sizeof *d);
    if (!d)
        return E_NOMEM;
    int r = fat_stat(card, rel, d);
    bool there = !r, differs = !there || d->attr & FAT_ATTR_DIR || d->size != e->size || d->wdate != e->date || d->wtime != e->time;
    r = r == E_NOENT ? 0 : r;
    where_is(p1, rel, e->from);
    if (!r && there && differs && d->size == e->size && !(d->attr & FAT_ATTR_DIR) && same_bytes(stick, p1, card, rel))
        differs = false;
    if (!r && differs) {
        int64_t room = fat_free_bytes(card);
        if (room >= 0 && room < (int64_t)e->size + (4 << 20))
            r = E_NOSPC;
        ksnprintf(p2, sizeof p2, "ninefold/Putting back");
        bool from_error;
        if (!r)
            r = copy_file(stick, p1, card, p2, &from_error);
        if (!r && there) {
            if (part || starts(rel, "ninefold/"))
                r = fat_unlink(card, rel);
            else
                r = step_aside();
        }
        if (!r)
            r = need_dirs(card, rel);
        if (!r)
            r = fat_rename(card, p2, rel);
        if (!r)
            r = fat_touch(card, rel, e->date, e->time);
        if (r)
            fat_unlink(card, p2);
        mutex_lock(&lk);
        st.files += !r && !part;
        st.restart |= !r && starts(rel, "ninefold/");
        mutex_unlock(&lk);
        if (!r && !cmp(rel, "ninefold/settings.txt"))
            settings_hold();            /* what is in memory must not replace it */
    }
    kfree(d);
    return r;
}
static int put_folder(int depth)
{
    struct list l;
    if (depth > DEPTH)
        return 0;
    int r = then(rel, &l);
    if (r)
        return r;
    if (rel[0]) {
        ksnprintf(p1, sizeof p1, "%s/x", rel);
        r = need_dirs(card, p1);
    }
    size_t n = strlen(rel);
    /* A file's Mac parts ("._") after it: they go with it if it is renamed. */
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < l.n && !r; i++) {
            bool part = l.e[i].name[0] == '.' && l.e[i].name[1] == '_';
            if (part != (pass == 1) || skipped(l.e[i].name) || !push(l.e[i].name))
                continue;
            r = stopping() ? E_CANCELED : l.e[i].dir ? put_folder(depth + 1) : put_file(&l.e[i], part);
            pop(n);
        }
    list_free(&l);
    return r;
}
static void restore(const char *run_name, const char *path)
{
    mutex_lock(&lk);
    st.state = BACKUP_RESTORING;
    st.done_kb = st.total_kb = st.files = st.kept = 0;
    st.note[0] = 0;
    mutex_unlock(&lk);
    bool apps = with_apps;
    with_apps = true;                   /* they come back if they were kept */
    int r = (buf = kmalloc(CHUNK)) ? past_load(time_of(run_name)) : E_NOMEM;
    ksnprintf(rel, sizeof rel, "%s", path);
    if (!r && !path[0]) {
        r = put_folder(0);
    } else if (!r) {
        struct ent e, s;
        r = find_then(rel, &e);
        if (!r && e.dir)
            r = put_folder(0);
        else if (!r && !(r = put_file(&e, false))) {
            size_t n = strlen(rel), i = n;
            while (i && rel[i - 1] != '/')
                i--;
            if (n + 3 < PATH_CAP) {
                memmove(rel + i + 2, rel + i, n - i + 1);
                rel[i] = '.', rel[i + 1] = '_';
                if (!find_then(rel, &s) && !s.dir)
                    r = put_file(&s, true);
            }
        }
    }
    with_apps = apps;
    kfree(buf);
    buf = NULL;
    kprintf("backup: put back \"%s\" from %s: %s\n", path, run_name, r ? vfs_strerror(r) : "ok");
    mutex_lock(&lk);
    st.state = BACKUP_IDLE;
    if (r)
        ksnprintf(st.note, sizeof st.note, "%s", r == E_NOENT ? "It isn't in that backup." : in_words(r));
    mutex_unlock(&lk);
}

/* ---- asking ---- */
void backup_get_status(struct backup_status *s)
{
    mutex_lock(&lk);
    *s = st;
    s->next_s = automatic && st.stick[0] && due_ms > since_ms ? (uint32_t)((due_ms - since_ms) / 1000) : 0;
    mutex_unlock(&lk);
}
void backup_options(bool a, bool apps)
{
    mutex_lock(&lk);
    automatic = a, with_apps = apps;
    mutex_unlock(&lk);
}
void backup_now(void) { mutex_lock(&lk); ask_now = true; mutex_unlock(&lk); }
void backup_stop(void)
{
    mutex_lock(&lk);
    if (st.state != BACKUP_IDLE)
        ask_stop = true;
    mutex_unlock(&lk);
}
int backup_put_back(const char *run_name, const char *path)
{
    if (!time_of(run_name) || strlen(path) >= PATH_CAP)
        return E_INVAL;
    char *a = dup(run_name), *b = dup(path);
    int r = a && b ? 0 : E_NOMEM;
    mutex_lock(&lk);
    if (!r && (st.state != BACKUP_IDLE || want_run || ask_now))
        r = E_BUSY;
    if (!r)
        want_run = a, want_path = b, st.state = BACKUP_RESTORING;
    mutex_unlock(&lk);
    if (r) {
        kfree(a);
        kfree(b);
    }
    return r;
}

void backup_poll(uint32_t ms)
{
    since_ms += ms;
    uint32_t g = vfs_generation();
    mutex_lock(&lk);
    bool now = ask_now, had = st.stick[0];
    char *a = want_run, *b = want_path;
    ask_stop = false;
    if (now && !a)
        st.state = BACKUP_LOOKING;
    ask_now = false;
    mutex_unlock(&lk);
    if (g != looked) {                  /* disks came or went */
        looked = g;
        mutex_lock(&work);
        if (take()) {
            read_last();
            if (!had)                   /* soon, but not in the middle of starting up */
                due_ms = since_ms + 20000;
        }
        let_go();
        mutex_unlock(&work);
    }
    bool due = automatic && st.stick[0] && since_ms >= due_ms;
    if (!now && !a && !due)
        return;
    mutex_lock(&work);
    if (!take())
        say("There is no Safety Net disk in the computer.");
    else if (a)
        restore(a, b);
    else
        run();
    let_go();
    mutex_unlock(&work);
    set_state(BACKUP_IDLE);
    if (a) {
        mutex_lock(&lk);
        want_run = want_path = NULL;
        mutex_unlock(&lk);
        kfree(a);
        kfree(b);
    } else {
        due_ms = since_ms + HOUR * 1000;
    }
}

#ifndef HOST_TEST
static void backup_thread(void *arg)
{
    (void)arg;
    uint64_t was = timer_us();
    for (;;) {
        thread_sleep_ms(500);
        uint64_t t = timer_us();
        backup_poll((uint32_t)((t - was) / 1000));
        was = t;
    }
}
void backup_start(void)
{
    if (!thread_create("safety net", backup_thread, NULL, -1))
        kprintf("backup: cannot create thread\n");
}
#endif
