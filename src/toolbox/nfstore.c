/*
 * Large files piece by piece, on a thread: see nfstore.h. Original code.
 * One thread does the requests of every store in the order they came. It
 * moves 64 KB at a time, so that nobody else who wants the card waits long.
 */
#include "toolbox/nfstore.h"
#include "toolbox/process.h"
#include "errors.h"
#include "heap.h"
#include "kprintf.h"
#include "sched.h"
#include "sha1.h"
#include "vfs.h"

enum { STORES = 12, FILES = 4000, OPEN = 4, CHUNK = 64 << 10, WAITING = 64 << 20 };

struct item {
    struct item *next;
    int store, op;
    int64_t at;
    int32_t len;
    bool make, checked;
    uint8_t sha[20];
    uint8_t *data;
    NFStoreResult r;
};
struct sfile { char *path; int64_t at; uint32_t size; bool wanted; };
static struct store {
    uint32_t owner;                     /* 0: free */
    bool closing;
    int nfiles, cap, waiting;
    int64_t size;
    struct sfile *files;
    struct { struct vfs_file *f; int file; uint32_t used; } open[OPEN];
    struct item *done, *last;
} stores[STORES];
static struct item *queue, *tail;
static spinlock_t lock = SPINLOCK_INIT("store");
static int32_t held;                    /* bytes in the queue */
#ifndef HOST_TEST
static bool running;
#endif
static uint32_t turn;

/* ---- the thread's side ---- */
static void shut(struct store *s, int k)
{
    if (s->open[k].f)
        vfs_close(s->open[k].f);
    s->open[k].f = NULL;
}

static int folders_for(char *path)      /* those above the last part of it */
{
    char *p = path + 1;
    while (*p && *p != '/')             /* the volume's own name */
        p++;
    for (; *p; p++)
        if (*p == '/' && p[1]) {
            char *q = p + 1;
            while (*q && *q != '/')
                q++;
            if (!*q)
                break;
            *q = 0;
            struct vfs_dirent d;
            int r = vfs_stat(path, &d) ? vfs_mkdir(path) : d.dir ? 0 : E_NOTDIR;
            *q = '/';
            if (r && r != E_EXIST)
                return r;
            p = q - 1;
        }
    return 0;
}

static int file_of(struct store *s, int i, bool make, struct vfs_file **f)
{
    int old = 0;
    for (int k = 0; k < OPEN; k++) {
        if (s->open[k].f && s->open[k].file == i) {
            s->open[k].used = ++turn;
            *f = s->open[k].f;
            return 0;
        }
        if (!s->open[k].f || (s->open[old].f && s->open[k].used < s->open[old].used))
            old = k;
    }
    shut(s, old);
    int r = make ? folders_for(s->files[i].path) : 0;
    if (!r)
        s->open[old].f = vfs_open_random(s->files[i].path, s->files[i].size, make, &r);
    s->open[old].file = i;
    s->open[old].used = ++turn;
    *f = s->open[old].f;
    return r;
}

/* Every part of [at, at + len) in its file. */
static int across(struct store *s, bool wr, int64_t at, uint8_t *b, int32_t len)
{
    int lo = 0, hi = s->nfiles;
    while (hi - lo > 1) {
        int mid = (lo + hi) / 2;
        if (s->files[mid].at <= at)
            lo = mid;
        else
            hi = mid;
    }
    for (int i = lo; len > 0; i++) {
        if (i >= s->nfiles)
            return E_RANGE;
        int64_t off = at - s->files[i].at;
        if (off >= s->files[i].size)
            continue;                   /* an empty file */
        int32_t n = (int32_t)MIN((int64_t)MIN(len, CHUNK), s->files[i].size - off);
        if (s->files[i].wanted) {
            struct vfs_file *f;
            int r = file_of(s, i, false, &f);
            if (!r)
                r = vfs_seek(f, (uint64_t)off);
            if (!r)
                r = wr ? vfs_write(f, b, (uint32_t)n) : vfs_read(f, b, (uint32_t)n);
            if (r != n)
                return r < 0 ? r : E_IO;
        } else if (!wr && !s->files[i].path) {
            memset(b, 0, (size_t)n);
        } else if (!wr) {
            return E_NOENT;
        }
        at += n;
        b += n;
        len -= n;
        i--;                            /* there may be more of the same one */
    }
    return 0;
}

static int prepare(struct store *s, struct item *q)
{
    for (int k = 0; k < OPEN; k++)
        shut(s, k);
    for (int i = 0; i < s->nfiles; i++) {
        if (!s->files[i].wanted)
            continue;
        struct vfs_dirent d;
        bool was = !vfs_stat(s->files[i].path, &d);
        if (was && d.dir)
            return E_ISDIR;
        struct vfs_file *f;
        int r = file_of(s, i, q->make, &f);
        if (r)
            return r;
        q->r.there += was;
    }
    return 0;
}

static void work(struct store *s, struct item *q)
{
    NFStoreResult *r = &q->r;
    r->op = q->op;
    r->at = q->at;
    switch (q->op) {
    case kStorePrepare:
        r->error = prepare(s, q);
        break;
    case kStoreWrite:
        if (q->checked) {
            sha1(q->data, (size_t)q->len, r->sha1);
            if (memcmp(r->sha1, q->sha, 20)) {
                r->error = E_BADFS;
                break;
            }
        }
        r->error = across(s, true, q->at, q->data, q->len);
        break;
    case kStoreRead:
        q->data = kmalloc((size_t)q->len);
        r->error = q->data ? across(s, false, q->at, q->data, q->len) : E_NOMEM;
        r->len = r->error ? 0 : q->len;
        break;
    case kStoreHash: {
        uint8_t *b = kmalloc(CHUNK);
        struct sha1 h;
        sha1_init(&h);
        r->error = b ? 0 : E_NOMEM;
        for (int32_t k = 0; k < q->len && !r->error && !s->closing; k += CHUNK) {
            int32_t n = MIN(CHUNK, q->len - k);
            r->error = across(s, false, q->at + k, b, n);
            sha1_update(&h, b, (size_t)n);
        }
        sha1_final(&h, r->sha1);
        kfree(b);
        break;
    }
    }
    if (q->op == kStoreWrite || r->error) {
        kfree(q->data);
        q->data = NULL;
    }
}

static void drop(struct store *s)       /* closed, and nothing more to do for it */
{
    for (int k = 0; k < OPEN; k++)
        shut(s, k);
    for (struct item *q = s->done, *n; q; q = n) {
        n = q->next;
        kfree(q->data);
        kfree(q);
    }
    for (int i = 0; i < s->nfiles; i++)
        kfree(s->files[i].path);
    kfree(s->files);
    memset(s, 0, sizeof *s);
}

static bool one(void)                   /* do the next request; false: there is none */
{
    spin_lock(&lock);
    struct item *q = queue;
    if (q) {
        queue = q->next;
        if (!queue)
            tail = NULL;
    }
    spin_unlock(&lock);
    if (!q)
        return false;
    struct store *s = &stores[q->store];
    int32_t n = q->op == kStoreWrite ? q->len : 0;
    if (!s->closing || q->op == kStoreWrite)
        work(s, q);
    spin_lock(&lock);
    held -= n;
    q->next = NULL;
    if (s->last)
        s->last->next = q;
    else
        s->done = q;
    s->last = q;
    bool over = --s->waiting == 0 && s->closing;
    spin_unlock(&lock);
    if (over)
        drop(s);
    return true;
}

#ifndef HOST_TEST
static void worker(void *arg)
{
    (void)arg;
    for (;;) {
        while (one()) { }
        spin_lock(&lock);
        if (!queue)
            sleep_on(&queue, &lock, 0);
        spin_unlock(&lock);
    }
}
#endif

/* ---- the program's side ---- */
static struct store *mine(int h)
{
    return h >= 0 && h < STORES && stores[h].owner == (uint32_t)proc_current() + 1 && !stores[h].closing ? &stores[h] : NULL;
}

int NFStoreNew(void)
{
#ifndef HOST_TEST
    if (!running && !(running = thread_create("store", worker, NULL, -1) != NULL))
        return E_NOMEM;
#endif
    for (int i = 0; i < STORES; i++)
        if (!stores[i].owner) {
            memset(&stores[i], 0, sizeof stores[i]);
            stores[i].owner = (uint32_t)proc_current() + 1;
            return i;
        }
    return E_BUSY;
}

int NFStoreAddFile(int h, const char *path, uint32_t size, bool wanted)
{
    struct store *s = mine(h);
    size_t n = path ? strlen(path) : 0;
    if (!s || s->waiting || (path && (n < 2 || n > 700 || path[0] != '/')) || s->nfiles >= FILES)
        return E_INVAL;
    if (s->nfiles == s->cap) {
        int cap = s->cap ? s->cap * 2 : 16;
        struct sfile *f = kmalloc(sizeof *f * (size_t)cap);
        if (!f)
            return E_NOMEM;
        if (s->nfiles)
            memcpy(f, s->files, sizeof *f * (size_t)s->nfiles);
        kfree(s->files);
        s->files = f;
        s->cap = cap;
    }
    char *p = path ? kmalloc(n + 1) : NULL;
    if (path && !p)
        return E_NOMEM;
    if (path)
        memcpy(p, path, n + 1);
    s->files[s->nfiles] = (struct sfile){ p, s->size, size, wanted && path };
    s->size += size;
    return s->nfiles++;
}

int NFStoreWantFile(int h, int file, bool wanted)
{
    struct store *s = mine(h);
    if (!s || file < 0 || file >= s->nfiles || !s->files[file].path)
        return E_INVAL;
    s->files[file].wanted = wanted;     /* one byte: the thread sees it before or after */
    return 0;
}

static int ask(int h, int op, int64_t at, const void *data, int32_t len, const uint8_t *sha, bool make, int32_t tag)
{
    struct store *s = mine(h);
    if (!s || at < 0 || len < 0 || len > kStoreMost || at + len > s->size || (op == kStoreWrite && !data))
        return E_INVAL;
    if (held + len > WAITING || s->waiting >= 64)
        return E_AGAIN;
    struct item *q = kzalloc(sizeof *q);
    if (q && data)
        q->data = kmalloc((size_t)len + 1);
    if (!q || (data && !q->data)) {
        kfree(q);
        return E_AGAIN;
    }
    if (data)
        memcpy(q->data, data, (size_t)len);
    if (sha) {
        memcpy(q->sha, sha, 20);
        q->checked = true;
    }
    q->store = h;
    q->op = op;
    q->at = at;
    q->len = len;
    q->make = make;
    q->r.tag = tag;
    spin_lock(&lock);
    held += op == kStoreWrite ? len : 0;
    s->waiting++;
    if (tail)
        tail->next = q;
    else
        queue = q;
    tail = q;
    spin_unlock(&lock);
#ifndef HOST_TEST
    wakeup(&queue);
#endif
    return 0;
}

int NFStorePrepare(int h, bool make, int32_t tag) { return ask(h, kStorePrepare, 0, NULL, 0, NULL, make, tag); }
int NFStoreWrite(int h, int64_t at, const void *d, int32_t n, const uint8_t *sha, int32_t tag) { return ask(h, kStoreWrite, at, d, n, sha, false, tag); }
int NFStoreRead(int h, int64_t at, int32_t n, int32_t tag) { return ask(h, kStoreRead, at, NULL, n, NULL, false, tag); }
int NFStoreHash(int h, int64_t at, int32_t n, int32_t tag) { return ask(h, kStoreHash, at, NULL, n, NULL, false, tag); }

bool NFStoreDone(int h, NFStoreResult *r, void *buf, int32_t cap)
{
    struct store *s = mine(h);
    if (!s || !r)
        return false;
#ifdef HOST_TEST
    if (!s->done)
        one();
#endif
    spin_lock(&lock);
    struct item *q = s->done;
    if (q) {
        s->done = q->next;
        if (!s->done)
            s->last = NULL;
    }
    spin_unlock(&lock);
    if (!q)
        return false;
    *r = q->r;
    if (q->data && buf && r->len > 0)
        memcpy(buf, q->data, (size_t)MIN(cap, r->len));
    kfree(q->data);
    kfree(q);
    return true;
}

int NFStoreWaiting(int h)
{
    struct store *s = mine(h);
    return s ? s->waiting : 0;
}

static void end(struct store *s)
{
    spin_lock(&lock);
    s->closing = true;
    bool over = !s->waiting;
    spin_unlock(&lock);
    if (over)
        drop(s);                        /* otherwise the thread does, after the last request */
}

void NFStoreClose(int h)
{
    struct store *s = mine(h);
    if (s)
        end(s);
}

void nfstore_owner_ended(uint32_t owner)
{
    for (int i = 0; i < STORES; i++)
        if (stores[i].owner == owner && !stores[i].closing)
            end(&stores[i]);
}

int64_t NFStoreRoom(const char *path)
{
    struct vfs_volume *v;
    const char *rel;
    return path && !vfs_resolve(path, &v, &rel) ? vfs_free_bytes(v) : -1;
}

void NFSHA1(const void *data, int32_t len, uint8_t out[20]) { sha1(data, (size_t)MAX(len, 0), out); }
