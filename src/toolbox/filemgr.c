/*
 * File Manager (see filemgr.h). Original code, from Inside Macintosh:
 * Files (parameter blocks and their offsets, result codes, the meaning
 * of each call); the implementation is Ninefold's own, on its VFS.
 */
#include "toolbox/filemgr.h"
#include "vfs.h"
#include "macroman.h"
#include "heap.h"
#include "kprintf.h"
#include "errors.h"

#define FM_PATH   512
#define MAX_DIRS  4096
#define MAX_WDS   64
#define MAX_FCBS  128                   /* refnums up to 2 + 94 * 127, well inside 16 bits (0.79: was 48) */
#define WD_BASE   (-32000)
#define FCB_FIRST 2
#define FCB_STEP  94                    /* an HFS FCB's length: refnums look like the Mac's */

enum { fsCurPerm, fsRdPerm, fsWrPerm, fsRdWrPerm, fsRdWrShPerm };
enum { fsAtMark, fsFromStart, fsFromLEOF, fsFromMark };

static uint32_t gen = 1;                /* changes whenever a volume does */
void fm_changed(void) { gen++; }

/* ---- small helpers ---- */
static bool ok(uint32_t a, uint32_t n) { return a && a <= guest_size && n <= guest_size - a; }

/* A Pascal string in guest memory, if it is all there. */
static const uint8_t *pstr(uint32_t a)
{
    if (!a || !ok(a, 1) || !ok(a, 1u + rd8(a)))
        return NULL;
    return G(a);
}

static void put_pstr(uint32_t a, const uint8_t *s)
{
    if (a && ok(a, 1u + s[0]))
        memcpy(G(a), s, (size_t)s[0] + 1);
}

static bool starts(const char *s, const char *pre)
{
    size_t n = strlen(pre);
    return !memcmp(s, pre, n) && (s[n] == 0 || s[n] == '/');
}

static const char *leaf(const char *path)
{
    const char *l = path;
    for (const char *c = path; *c; c++)
        if (*c == '/')
            l = c + 1;
    return l;
}

static void cut_last(char *path)
{
    char *l = (char *)leaf(path);
    if (l > path)
        l[-1] = 0;
}

static uint32_t hash(const char *s)
{
    uint32_t h = 2166136261u;
    while (*s)
        h = (h ^ (uint8_t)*s++) * 16777619u;
    return h;
}

static uint8_t fold(uint8_t c) { return c >= 'a' && c <= 'z' ? (uint8_t)(c - 32) : c; }

static bool mac_eq(const uint8_t *a, const uint8_t *b)
{
    if (a[0] != b[0])
        return false;
    for (int i = 1; i <= a[0]; i++)
        if (fold(a[i]) != fold(b[i]))
            return false;
    return true;
}

static int mac_cmp(const uint8_t *a, const uint8_t *b)
{
    int n = a[0] < b[0] ? a[0] : b[0];
    for (int i = 1; i <= n; i++)
        if (fold(a[i]) != fold(b[i]))
            return fold(a[i]) - fold(b[i]);
    return a[0] - b[0];
}

static OSErr oserr(int e)
{
    switch (e) {
    case 0:          return noErr;
    case E_NOENT:    return fnfErr;
    case E_EXIST:    return dupFNErr;
    case E_NOSPC:    return dskFulErr;
    case E_RDONLY:   return wPrErr;
    case E_NOTEMPTY: return fBsyErr;
    case E_NOMEM:
    case E_RANGE:    return fm_memFullErr;
    case E_INVAL:    return bdNamErr;
    case E_XDEV:     return badMovErr;
    case E_ISDIR:    return notAFileErr;
    case E_NOTDIR:   return dirNFErr;
    }
    return ioErr;
}

static bool leap(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

uint32_t fm_mac_date(int y, int m, int d)
{
    static const uint16_t before[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
    if (y < 1904 || y > 2040 || m < 1 || m > 12 || d < 1 || d > 31)
        return 0;
    uint32_t days = 0;
    for (int yy = 1904; yy < y; yy++)
        days += leap(yy) ? 366 : 365;
    days += before[m - 1] + (m > 2 && leap(y)) + (uint32_t)d - 1;
    return days * 86400u;
}

static uint32_t date_of(const struct vfs_dirent *d) { return fm_mac_date(d->year, d->month, d->day); }

/* ---- names ---- */
void fm_mac_name(const char *v, uint8_t out[32])
{
    char m[300];
    int n = utf8_to_macroman(v, m, sizeof m);
    for (int i = 0; i < n; i++)
        if (m[i] == ':')
            m[i] = '/';                 /* a colon separates Mac path names */
    if (n <= 31) {
        out[0] = (uint8_t)n;
        memcpy(out + 1, m, (size_t)n);
        return;
    }
    char tag[8];
    ksnprintf(tag, sizeof tag, "#%05X", (unsigned)(hash(v) & 0xfffff));
    memcpy(out + 1, m, 25);
    memcpy(out + 26, tag, 6);
    out[0] = 31;
}

static bool bad_fat_char(uint8_t c)
{
    static const char bad[] = "\\:*?\"<>|";
    if (c < 0x20)
        return true;
    for (const char *b = bad; *b; b++)
        if (c == (uint8_t)*b)
            return true;
    return false;
}

static bool ends_ci(const char *s, const char *ext)
{
    size_t n = strlen(s), k = strlen(ext);
    if (n <= k)
        return false;
    for (size_t i = 0; i < k; i++)
        if (fold((uint8_t)s[n - k + i]) != fold((uint8_t)ext[i]))
            return false;
    return true;
}

/* An entry's Mac name: a MacBinary file is shown without its ".bin", an
 * AppleSingle one without its ".as", a BinHex one without its ".hqx". */
static void ent_name(const struct vfs_dirent *d, uint8_t out[32])
{
    if (d->wrap == VFS_APPLESINGLE && (ends_ci(d->name, ".as") || ends_ci(d->name, ".applesingle"))) {
        char b[256];
        ksnprintf(b, sizeof b, "%s", d->name);
        b[strlen(b) - (ends_ci(b, ".as") ? 3 : 12)] = 0;
        fm_mac_name(b, out);
        return;
    }
    if (d->wrap == VFS_BINHEX && ends_ci(d->name, ".hqx")) {
        char b[256];
        ksnprintf(b, sizeof b, "%s", d->name);
        b[strlen(b) - 4] = 0;
        fm_mac_name(b, out);
        return;
    }
    if (d->wrap == VFS_MACBINARY && (ends_ci(d->name, ".bin") || ends_ci(d->name, ".macbin"))) {
        char b[256];
        ksnprintf(b, sizeof b, "%s", d->name);
        b[strlen(b) - (ends_ci(b, ".bin") ? 4 : 7)] = 0;
        fm_mac_name(b, out);
        return;
    }
    fm_mac_name(d->name, out);
}

static bool sidecar_name(const char *n) { return n[0] == '.' && n[1] == '_'; }

/* A Mac name as the VFS spells it on volume `vol`. */
static void vfs_name(int vol, const uint8_t *m, int n, char *out, int cap)
{
    uint8_t t[64];
    if (n > 63)
        n = 63;
    for (int i = 0; i < n; i++)
        t[i] = m[i] == '/' ? ':' : m[i];
    macroman_to_utf8(t, n, out, cap);
    bool fat = vfs_volume(vol)->kind == VFS_FAT;
    for (char *c = out; *c; c++)
        if (*c == '/' || (fat && bad_fat_char((uint8_t)*c)))
            *c = '_';
}

/* ---- volumes ---- */
static int nvol(void) { return vfs_volume_count(); }
static int16_t vref_of(int vol) { return (int16_t)(-1 - vol); }

static void root_path(int vol, char *out, int cap) { ksnprintf(out, (size_t)cap, "/%s", vfs_volume(vol)->name); }

static bool is_root(int vol, const char *path)
{
    char r[48];
    root_path(vol, r, sizeof r);
    return !strcmp(r, path);
}

static bool writable(int vol)
{
    struct vfs_volume *v = vfs_volume(vol);
    return v->kind == VFS_FAT && v->writable;
}

static void vol_name(int vol, uint8_t out[32]) { fm_mac_name(vfs_volume(vol)->name, out); }

static int vol_named(const uint8_t *s, int n)
{
    uint8_t want[64], have[32];
    if (n > 63)
        return -1;
    want[0] = (uint8_t)n;
    memcpy(want + 1, s, (size_t)n);
    for (int i = 0; i < nvol(); i++) {
        vol_name(i, have);
        if (mac_eq(have, want))
            return i;
    }
    return -1;
}

/* A VFS path in the form the File Manager keeps: "/VOLUME/a/b". */
static int canon(const char *path, char *out, int cap)
{
    struct vfs_volume *v;
    const char *rel;
    if (vfs_resolve(path, &v, &rel))
        return -1;
    for (int i = 0; i < nvol(); i++)
        if (vfs_volume(i) == v) {
            ksnprintf(out, (size_t)cap, "/%s%s", v->name, rel);
            size_t n = strlen(out);
            while (n > 1 && out[n - 1] == '/')
                out[--n] = 0;
            return i;
        }
    return -1;
}

/* ---- directory IDs ---- */
static struct { uint8_t vol; uint32_t id; char *path; } dirs[MAX_DIRS];
static int ndirs;
static uint32_t next_id = 16;

static uint32_t dir_id(int vol, const char *path)
{
    if (is_root(vol, path))
        return 2;
    for (int i = 0; i < ndirs; i++)
        if (dirs[i].vol == vol && !strcmp(dirs[i].path, path))
            return dirs[i].id;
    if (ndirs == MAX_DIRS)
        return 0;
    size_t n = strlen(path) + 1;
    char *c = kmalloc(n);
    if (!c)
        return 0;
    memcpy(c, path, n);
    dirs[ndirs].vol = (uint8_t)vol;
    dirs[ndirs].id = next_id;
    dirs[ndirs++].path = c;
    return next_id++;
}

static bool dir_path(int vol, uint32_t id, char *out, int cap)
{
    if (id == 2) {
        root_path(vol, out, cap);
        return true;
    }
    for (int i = 0; i < ndirs; i++)
        if (dirs[i].id == id && dirs[i].vol == vol) {
            ksnprintf(out, (size_t)cap, "%s", dirs[i].path);
            return true;
        }
    return false;
}

/* ---- working directories ---- */
static struct { bool used; int owner; uint8_t vol; uint32_t dir, procid; } wds[MAX_WDS];

static int wd_index(int16_t r)
{
    int i = r - WD_BASE;
    return i >= 0 && i < MAX_WDS && wds[i].used ? i : -1;
}

static int16_t open_wd(int owner, int vol, uint32_t dir, uint32_t procid)
{
    int free = -1;
    for (int i = 0; i < MAX_WDS; i++) {
        if (wds[i].used && wds[i].owner == owner && wds[i].vol == vol && wds[i].dir == dir &&
            wds[i].procid == procid)
            return (int16_t)(WD_BASE + i);
        if (!wds[i].used && free < 0)
            free = i;
    }
    if (free < 0)
        return 0;
    wds[free].used = true;
    wds[free].owner = owner;
    wds[free].vol = (uint8_t)vol;
    wds[free].dir = dir;
    wds[free].procid = procid;
    return (int16_t)(WD_BASE + free);
}

/* ---- open files ---- */
static struct fcb {
    bool used, write, dirty, rsrc;
    int owner;
    uint8_t vol;
    int8_t perm;
    char *path;
    uint32_t parid, mark, eof, cap;
    uint8_t name[32];
    uint8_t *buf;                       /* opened for writing: the whole fork */
    struct vfs_file *f;                 /* read only: the fork on the volume (NULL: empty) */
} fcbs[MAX_FCBS];

static int16_t ref_of(int i) { return (int16_t)(FCB_FIRST + FCB_STEP * i); }

static struct fcb *fcb_of(int16_t ref)
{
    if (ref < FCB_FIRST || (ref - FCB_FIRST) % FCB_STEP)
        return NULL;
    int i = (ref - FCB_FIRST) / FCB_STEP;
    return i < MAX_FCBS && fcbs[i].used ? &fcbs[i] : NULL;
}

static bool any_open(const char *path)
{
    for (int i = 0; i < MAX_FCBS; i++)
        if (fcbs[i].used && starts(fcbs[i].path, path))
            return true;
    return false;
}

static bool writer_open(const char *path)
{
    for (int i = 0; i < MAX_FCBS; i++)
        if (fcbs[i].used && fcbs[i].write && !strcmp(fcbs[i].path, path))
            return true;
    return false;
}

/* After a fork was written: files open read-only on it see the new one. */
static void refresh(const char *path, bool rsrc)
{
    for (int i = 0; i < MAX_FCBS; i++) {
        struct fcb *f = &fcbs[i];
        if (!f->used || f->write || f->rsrc != rsrc || strcmp(f->path, path))
            continue;
        if (f->f)
            vfs_close(f->f);
        int e;
        f->f = vfs_open(path, rsrc ? VFS_RSRC : VFS_DATA, &e);
        f->eof = f->f ? (uint32_t)vfs_size(f->f) : 0;
        if (f->mark > f->eof)
            f->mark = f->eof;
    }
}

static OSErr flush_fcb(struct fcb *f)
{
    if (!f->dirty)
        return noErr;
    int r = vfs_write_fork(f->path, f->rsrc ? VFS_RSRC : VFS_DATA, f->buf, f->eof);
    if (r)
        return oserr(r);
    f->dirty = false;
    gen++;
    refresh(f->path, f->rsrc);
    return noErr;
}

static OSErr close_fcb(struct fcb *f)
{
    OSErr e = flush_fcb(f);
    if (f->f)
        vfs_close(f->f);
    kfree(f->buf);
    kfree(f->path);
    memset(f, 0, sizeof *f);
    return e;
}

/* Paths of open files and known directories follow a rename or move. */
static void moved(int vol, const char *from, const char *to)
{
    size_t n = strlen(from);
    char np[FM_PATH];
    for (int i = 0; i < ndirs; i++)
        if (dirs[i].vol == vol && starts(dirs[i].path, from)) {
            ksnprintf(np, sizeof np, "%s%s", to, dirs[i].path + n);
            char *c = kmalloc(strlen(np) + 1);
            if (c) {
                memcpy(c, np, strlen(np) + 1);
                kfree(dirs[i].path);
                dirs[i].path = c;
            }
        }
    for (int i = 0; i < MAX_FCBS; i++)
        if (fcbs[i].used && fcbs[i].vol == vol && starts(fcbs[i].path, from)) {
            ksnprintf(np, sizeof np, "%s%s", to, fcbs[i].path + n);
            char *c = kmalloc(strlen(np) + 1);
            if (c) {
                memcpy(c, np, strlen(np) + 1);
                kfree(fcbs[i].path);
                fcbs[i].path = c;
                fm_mac_name(leaf(c), fcbs[i].name);
            }
        }
}

/* ---- directory listings, sorted as the Mac's catalog is ---- */
struct lst {
    int vol;
    uint32_t dir, gen;
    int n, cap;
    struct vfs_dirent *e;
    uint8_t (*mn)[32];                  /* the Mac names */
    int *ord;
};
static struct lst cache = { .vol = -1 };

/* ---- volumes coming and going (R4) ----
 * Volumes are numbered by their place in the VFS table, and unmounting one
 * moves those after it down. The names of the volumes as last seen map the
 * old numbers to the new; what was on a volume that is gone is forgotten
 * (its working directories and directory IDs), and its open files are
 * closed, so later calls on them fail with rfNumErr. */
static char known[VFS_MAX_VOLUMES][32];
static int nknown;
static uint32_t known_gen = ~0u;

static void sync_vols(void)
{
    uint32_t g = vfs_generation();
    if (g == known_gen)
        return;
    int map[VFS_MAX_VOLUMES];
    bool moved = false;
    for (int i = 0; i < nknown; i++) {
        map[i] = -1;
        for (int k = 0; k < vfs_volume_count(); k++)
            if (!strcmp(vfs_volume(k)->name, known[i]))
                map[i] = k;
        moved |= map[i] != i;
    }
    if (moved) {
        for (int i = 0; i < ndirs; i++)
            if (dirs[i].vol < nknown)
                dirs[i].vol = map[dirs[i].vol] < 0 ? 0xff : (uint8_t)map[dirs[i].vol];
        for (int i = 0; i < MAX_WDS; i++)
            if (wds[i].used && wds[i].vol < nknown) {
                if (map[wds[i].vol] < 0)
                    wds[i].used = false;
                else
                    wds[i].vol = (uint8_t)map[wds[i].vol];
            }
        for (int i = 0; i < MAX_FCBS; i++)
            if (fcbs[i].used && fcbs[i].vol < nknown) {
                if (map[fcbs[i].vol] >= 0) {
                    fcbs[i].vol = (uint8_t)map[fcbs[i].vol];
                    continue;
                }
                kprintf("fm: file \"%s\" closed: its volume is gone\n", fcbs[i].path ? fcbs[i].path : "?");
                if (fcbs[i].f)
                    vfs_close(fcbs[i].f);
                kfree(fcbs[i].buf);
                kfree(fcbs[i].path);
                memset(&fcbs[i], 0, sizeof fcbs[i]);
            }
        cache.vol = -1;
        gen++;
    }
    nknown = vfs_volume_count();
    for (int i = 0; i < nknown; i++)
        ksnprintf(known[i], sizeof known[i], "%s", vfs_volume(i)->name);
    known_gen = g;
}

static int add_ent(void *ctx, const struct vfs_dirent *e)
{
    struct lst *l = ctx;
    if (sidecar_name(e->name))
        return 0;                       /* part of another file */
    if (l->n == l->cap) {
        int cap = l->cap ? l->cap * 2 : 64;
        struct vfs_dirent *ne = kmalloc(sizeof *ne * (size_t)cap);
        uint8_t (*nm)[32] = kmalloc(32 * (size_t)cap);
        int *no = kmalloc(sizeof *no * (size_t)cap);
        if (!ne || !nm || !no) {
            kfree(ne);
            kfree(nm);
            kfree(no);
            return 1;                   /* the listing so far */
        }
        if (l->n) {
            memcpy(ne, l->e, sizeof *ne * (size_t)l->n);
            memcpy(nm, l->mn, 32 * (size_t)l->n);
        }
        kfree(l->e);
        kfree(l->mn);
        kfree(l->ord);
        l->e = ne;
        l->mn = nm;
        l->ord = no;
        l->cap = cap;
    }
    l->e[l->n] = *e;
    ent_name(e, l->mn[l->n]);
    l->n++;
    return 0;
}

static struct lst *list_dir(int vol, uint32_t dir, const char *path)
{
    if (cache.vol == vol && cache.dir == dir && cache.gen == gen)
        return &cache;
    cache.vol = -1;
    cache.n = 0;
    if (vfs_list(path, add_ent, &cache) < 0)
        return NULL;
    for (int i = 0; i < cache.n; i++)
        cache.ord[i] = i;
    for (int gap = cache.n / 2; gap > 0; gap /= 2)        /* Shell sort by Mac name */
        for (int i = gap; i < cache.n; i++) {
            int t = cache.ord[i], j = i;
            for (; j >= gap && mac_cmp(cache.mn[cache.ord[j - gap]], cache.mn[t]) > 0; j -= gap)
                cache.ord[j] = cache.ord[j - gap];
            cache.ord[j] = t;
        }
    cache.vol = vol;
    cache.dir = dir;
    cache.gen = gen;
    return &cache;
}

static int count_cb(void *ctx, const struct vfs_dirent *e)
{
    if (!sidecar_name(e->name))
        (*(int *)ctx)++;
    return 0;
}

static int count_files_cb(void *ctx, const struct vfs_dirent *e)
{
    if (!e->dir && !sidecar_name(e->name))
        (*(int *)ctx)++;
    return 0;
}

static int count(const char *path, bool files)
{
    int n = 0;
    vfs_list(path, files ? count_files_cb : count_cb, &n);
    return n;
}

/* ---- finding things ---- */
struct where {
    int vol;
    bool exists, root;
    struct vfs_dirent d;                /* if it exists */
    uint32_t parid;                     /* its folder (1 for a volume's root) */
    uint8_t name[64];                   /* its Mac name, or the one asked for */
    char path[FM_PATH];
};

/* Where (vref, dirid) start: a volume and directory. */
static OSErr base(struct fm_proc *p, int16_t vref, uint32_t dirid, int *vol, uint32_t *dir)
{
    if (!nvol())
        return nsvErr;
    uint32_t d = 2;
    if (vref == 0) {
        vref = p ? p->def_vref : 0;
        if (p && vref < 0 && wd_index(vref) < 0 && p->def_dir)
            d = p->def_dir;
        if (vref == 0)
            vref = vref_of(0);
    }
    int w = wd_index(vref);
    if (w >= 0) {
        *vol = wds[w].vol;
        d = wds[w].dir;
    } else if (vref < 0 && -vref - 1 < nvol()) {
        *vol = -vref - 1;
    } else if (vref > 0 && vref <= nvol()) {      /* a drive number */
        *vol = vref - 1;
    } else {
        return nsvErr;
    }
    *dir = dirid ? dirid : d;
    return noErr;
}

/* The file or folder that (vref, dirid, name) names: a name with a colon
 * inside is a full path ("Disk:Folder:File"), one starting with a colon
 * is relative (":Folder:File", "::" is the folder above). */
static OSErr locate(struct fm_proc *p, int16_t vref, uint32_t dirid, const uint8_t *name, struct where *w)
{
    memset(w, 0, sizeof *w);
    int n = name ? name[0] : 0;
    const uint8_t *s = name ? name + 1 : NULL;
    int vol;
    uint32_t dir;
    int colon = -1;
    for (int i = 0; i < n && colon < 0; i++)
        if (s[i] == ':')
            colon = i;
    if (colon > 0) {
        if ((vol = vol_named(s, colon)) < 0)
            return nsvErr;
        dir = 2;
        s += colon + 1;
        n -= colon + 1;
    } else {
        OSErr e = base(p, vref, dirid, &vol, &dir);
        if (e)
            return e;
        if (n && s[0] == ':') {
            s++;
            n--;
        }
    }
    if (dir == 1) {                     /* above the roots: the name starts with a volume's */
        int k = 0;
        while (k < n && s[k] != ':')
            k++;
        if (!k || (vol = vol_named(s, k)) < 0)
            return k ? nsvErr : bdNamErr;
        dir = 2;
        s += k;
        n -= k;
        if (n && s[0] == ':') {
            s++;
            n--;
        }
    }
    if (!dir_path(vol, dir, w->path, sizeof w->path))
        return dirNFErr;
    w->vol = vol;
    bool exists = true, isdir = true;
    int segs = 0;
    while (n > 0) {
        if (s[0] == ':') {              /* "::": up one */
            if (!exists || is_root(vol, w->path))
                return dirNFErr;
            cut_last(w->path);
            s++;
            n--;
            segs = 0;
            continue;
        }
        if (!exists || !isdir)
            return dirNFErr;
        int k = 0;
        while (k < n && s[k] != ':')
            k++;
        if (k > 63)
            return bdNamErr;
        uint8_t seg[64];
        seg[0] = (uint8_t)k;
        memcpy(seg + 1, s, (size_t)k);
        memcpy(w->name, seg, (size_t)k + 1);
        char vn[256], parent[FM_PATH];
        vfs_name(vol, seg + 1, k, vn, sizeof vn);
        if (vn[0] == '.' && vn[1] == '_')
            return bdNamErr;            /* those are the VFS's own */
        ksnprintf(parent, sizeof parent, "%s", w->path);
        if (strlen(parent) + strlen(vn) + 2 > sizeof w->path)
            return bdNamErr;
        ksnprintf(w->path, sizeof w->path, "%s/%s", parent, vn);
        struct vfs_dirent d;
        exists = false;
        if (!vfs_stat(w->path, &d)) {
            exists = true;
        } else {                        /* a shortened or changed name: look through the folder */
            struct lst *l = list_dir(vol, dir_id(vol, parent), parent);
            for (int i = 0; l && i < l->n && !exists; i++)
                if (mac_eq(l->mn[i], seg)) {
                    d = l->e[i];
                    exists = true;
                }
        }
        if (exists) {
            ksnprintf(w->path, sizeof w->path, "%s/%s", parent, d.name);     /* as the volume spells it */
            w->d = d;
            isdir = d.dir;
        }
        segs++;
        s += k;
        n -= k;
        if (n && s[0] == ':') {
            s++;
            n--;
            if (exists && !isdir)
                return dirNFErr;
        }
    }
    w->exists = exists;
    w->root = is_root(vol, w->path);
    if (w->root) {
        w->parid = 1;
        vol_name(vol, w->name);
        memset(&w->d, 0, sizeof w->d);
        w->d.dir = true;
        return noErr;
    }
    if (!segs) {                        /* a folder by its ID: is it still there? */
        if (vfs_stat(w->path, &w->d) || !w->d.dir)
            return dirNFErr;
    }
    char parent[FM_PATH];
    ksnprintf(parent, sizeof parent, "%s", w->path);
    cut_last(parent);
    w->parid = dir_id(vol, parent);
    if (exists)
        ent_name(&w->d, w->name);
    return noErr;
}

static OSErr spec_where(struct fm_proc *p, uint32_t spec, struct where *w)
{
    if (!ok(spec, 70) || rd8(spec + 6) > 63)
        return fm_paramErr;
    return locate(p, (int16_t)rd16(spec), rd32(spec + 2), G(spec + 6), w);
}

/* ---- the calls ---- */
static OSErr open_file(struct fm_proc *p, struct where *w, bool rsrc, int8_t perm, int16_t *ref)
{
    if (!w->exists)
        return fnfErr;
    if (w->d.dir)
        return notAFileErr;
    bool can = writable(w->vol) && w->d.wrap != VFS_MACBINARY && w->d.wrap != VFS_APPLESINGLE && w->d.wrap != VFS_BINHEX;
    bool want = perm == fsWrPerm || perm == fsRdWrPerm || perm == fsRdWrShPerm;
    if (want && !can)
        return wPrErr;
    if (perm == fsCurPerm)
        want = can;
    if (want)
        for (int i = 0; i < MAX_FCBS; i++)
            if (fcbs[i].used && fcbs[i].write && fcbs[i].rsrc == rsrc && !strcmp(fcbs[i].path, w->path)) {
                *ref = ref_of(i);
                return opWrErr;
            }
    int i = 0;
    while (i < MAX_FCBS && fcbs[i].used)
        i++;
    if (i == MAX_FCBS)
        return tmfoErr;
    uint64_t size = rsrc ? w->d.rsrc_size : w->d.size;
    if (size > 0xffffffffull || (want && size > FM_MAX_WRITE))
        return fm_memFullErr;
    struct fcb *f = &fcbs[i];
    memset(f, 0, sizeof *f);
    size_t pl = strlen(w->path) + 1;
    f->path = kmalloc(pl);
    if (!f->path)
        return fm_memFullErr;
    memcpy(f->path, w->path, pl);
    int e = 0;
    if (want) {
        f->cap = size > 256 ? (uint32_t)size : 256;
        f->buf = kmalloc(f->cap);
        if (!f->buf) {
            kfree(f->path);
            return fm_memFullErr;
        }
        if (size) {
            struct vfs_file *vf = vfs_open(w->path, rsrc ? VFS_RSRC : VFS_DATA, &e);
            bool got = vf && vfs_read(vf, f->buf, (uint32_t)size) == (int)size;
            if (vf)
                vfs_close(vf);
            if (!got) {
                kfree(f->buf);
                kfree(f->path);
                return ioErr;
            }
        }
    } else if (size) {
        f->f = vfs_open(w->path, rsrc ? VFS_RSRC : VFS_DATA, &e);
        if (!f->f) {
            kfree(f->path);
            return ioErr;
        }
    }
    f->used = true;
    f->write = want;
    f->rsrc = rsrc;
    f->perm = perm;
    f->vol = (uint8_t)w->vol;
    f->owner = p ? p->owner : 0;
    f->eof = (uint32_t)size;
    f->parid = w->parid;
    memcpy(f->name, w->name, (size_t)(w->name[0] > 31 ? 31 : w->name[0]) + 1);
    f->name[0] = w->name[0] > 31 ? 31 : w->name[0];
    *ref = ref_of(i);
    return noErr;
}

static bool position(struct fcb *f, uint16_t mode, int32_t off, uint32_t *pos)
{
    int64_t p;
    switch (mode & 3) {
    case fsFromStart: p = off; break;
    case fsFromLEOF:  p = (int64_t)f->eof + off; break;
    case fsFromMark:  p = (int64_t)f->mark + off; break;
    default:          p = f->mark; break;
    }
    if (p < 0 || p > 0xffffffffll)
        return false;
    *pos = (uint32_t)p;
    return true;
}

static OSErr fcb_read(struct fcb *f, uint32_t buf, uint32_t want, uint16_t mode, int32_t off, uint32_t *act)
{
    uint32_t pos;
    *act = 0;
    if (!position(f, mode, off, &pos))
        return posErr;
    if (pos > f->eof) {
        f->mark = f->eof;
        return eofErr;
    }
    OSErr e = noErr;
    uint32_t n = want;
    if (n > f->eof - pos) {
        n = f->eof - pos;
        e = eofErr;
    }
    if (n && !ok(buf, n))
        return fm_paramErr;
    if (n) {
        if (f->buf) {
            memcpy(G(buf), f->buf + pos, n);
        } else {
            int got = vfs_seek(f->f, pos) ? -1 : vfs_read(f->f, G(buf), n);
            if (got != (int)n) {
                n = got > 0 ? (uint32_t)got : 0;
                e = ioErr;
            }
        }
    }
    if (mode & 0x80) {                  /* newline mode: stop after the newline character */
        uint8_t nl = (uint8_t)(mode >> 8);
        for (uint32_t i = 0; i < n; i++)
            if (rd8(buf + i) == nl) {
                n = i + 1;
                e = noErr;
                break;
            }
    }
    f->mark = pos + n;
    *act = n;
    return e;
}

static bool grow(struct fcb *f, uint32_t need)
{
    if (need <= f->cap)
        return true;
    if (need > FM_MAX_WRITE)
        return false;
    uint32_t cap = f->cap * 2 > need ? f->cap * 2 : need;
    if (cap > FM_MAX_WRITE)
        cap = FM_MAX_WRITE;
    uint8_t *b = kmalloc(cap);
    if (!b)
        return false;
    memcpy(b, f->buf, f->eof);
    kfree(f->buf);
    f->buf = b;
    f->cap = cap;
    return true;
}

static OSErr fcb_write(struct fcb *f, uint32_t buf, uint32_t n, uint16_t mode, int32_t off, uint32_t *act)
{
    uint32_t pos;
    *act = 0;
    if (!f->write)
        return wrPermErr;
    if (!position(f, mode, off, &pos))
        return posErr;
    if (n && !ok(buf, n))
        return fm_paramErr;
    if ((uint64_t)pos + n > FM_MAX_WRITE || !grow(f, pos + n))
        return dskFulErr;
    if (pos > f->eof)
        memset(f->buf + f->eof, 0, pos - f->eof);
    memcpy(f->buf + pos, G(buf), n);
    if (pos + n > f->eof)
        f->eof = pos + n;
    f->mark = pos + n;
    f->dirty = true;
    *act = n;
    return noErr;
}

static OSErr set_eof(struct fcb *f, uint32_t eof)
{
    if (!f->write)
        return wrPermErr;
    if (!grow(f, eof))
        return dskFulErr;
    if (eof > f->eof)
        memset(f->buf + f->eof, 0, eof - f->eof);
    f->eof = eof;
    if (f->mark > eof)
        f->mark = eof;
    f->dirty = true;
    return noErr;
}

static OSErr create_at(struct where *w, bool folder)
{
    if (w->exists)
        return dupFNErr;
    if (!w->name[0] || w->name[0] > 31)
        return bdNamErr;
    if (!writable(w->vol))
        return wPrErr;
    int r = folder ? vfs_mkdir(w->path) : vfs_write_file(w->path, NULL, 0);
    gen++;
    if (!r) {
        w->exists = true;
        vfs_stat(w->path, &w->d);
    }
    return oserr(r);
}

static OSErr delete_at(struct where *w)
{
    if (!w->exists)
        return fnfErr;
    if (w->root || any_open(w->path))
        return fBsyErr;
    if (!writable(w->vol))
        return wPrErr;
    if (w->d.dir && count(w->path, false))
        return fBsyErr;
    int r = vfs_unlink(w->path);
    gen++;
    return oserr(r);
}

static bool good_name(const uint8_t *n)
{
    if (!n || !n[0] || n[0] > 31)
        return false;
    for (int i = 1; i <= n[0]; i++)
        if (n[i] == ':')
            return false;
    return true;
}

static OSErr rename_at(struct where *w, const uint8_t *nn)
{
    if (!w->exists)
        return fnfErr;
    if (!good_name(nn))
        return bdNamErr;
    if (w->root || !writable(w->vol))
        return wPrErr;
    char vn[256], to[FM_PATH], parent[FM_PATH];
    ksnprintf(parent, sizeof parent, "%s", w->path);
    cut_last(parent);
    vfs_name(w->vol, nn + 1, nn[0], vn, sizeof vn);
    ksnprintf(to, sizeof to, "%s/%s", parent, vn);
    if (!strcmp(to, w->path))
        return noErr;
    struct vfs_dirent d;
    uint8_t now[32];
    ent_name(&w->d, now);
    if (!vfs_stat(to, &d) && !mac_eq(now, nn))         /* taken (a change of case is fine) */
        return dupFNErr;
    int r = vfs_rename(w->path, to);
    gen++;
    if (!r)
        moved(w->vol, w->path, to);
    return oserr(r);
}

static OSErr move_at(struct where *w, struct where *dest)
{
    if (!w->exists || !dest->exists)
        return w->exists ? dirNFErr : fnfErr;
    if (!dest->d.dir && !dest->root)
        return dirNFErr;
    if (w->vol != dest->vol || w->root || starts(dest->path, w->path))
        return badMovErr;
    if (!writable(w->vol))
        return wPrErr;
    char to[FM_PATH];
    if (strlen(dest->path) + strlen(w->d.name) + 2 > sizeof to)
        return bdNamErr;
    ksnprintf(to, sizeof to, "%s/%s", dest->path, w->d.name);
    if (!strcmp(to, w->path))
        return noErr;
    struct vfs_dirent d;
    if (!vfs_stat(to, &d))
        return dupFNErr;
    int r = vfs_rename(w->path, to);
    gen++;
    if (!r)
        moved(w->vol, w->path, to);
    return oserr(r);
}

static int read_all(const char *path, bool rsrc, uint64_t size, uint8_t **out)
{
    *out = NULL;
    if (!size)
        return 0;
    if (size > FM_MAX_WRITE)
        return E_NOMEM;
    *out = kmalloc((size_t)size);
    if (!*out)
        return E_NOMEM;
    int e;
    struct vfs_file *f = vfs_open(path, rsrc ? VFS_RSRC : VFS_DATA, &e);
    if (!f)
        return e;
    e = vfs_read(f, *out, (uint32_t)size) == (int)size ? 0 : E_IO;
    vfs_close(f);
    return e;
}

/* The two files' contents change places (both forks); the names, and
 * where they are, stay. The safe way to save a document. */
static OSErr exchange_at(struct where *a, struct where *b)
{
    if (!a->exists || !b->exists)
        return fnfErr;
    if (a->d.dir || b->d.dir)
        return notAFileErr;
    if (a->vol != b->vol)
        return wrgVolTypErr;
    if (!writable(a->vol))
        return wPrErr;
    if (writer_open(a->path) || writer_open(b->path))
        return fBsyErr;
    uint8_t *ad, *ar, *bd, *br;
    int r = read_all(a->path, false, a->d.size, &ad);
    int r2 = read_all(a->path, true, a->d.rsrc_size, &ar);
    int r3 = read_all(b->path, false, b->d.size, &bd);
    int r4 = read_all(b->path, true, b->d.rsrc_size, &br);
    r = r ? r : r2 ? r2 : r3 ? r3 : r4;
    if (!r)
        r = vfs_write_fork(a->path, VFS_DATA, bd, (uint32_t)b->d.size);
    if (!r)
        r = vfs_write_fork(a->path, VFS_RSRC, br, (uint32_t)b->d.rsrc_size);
    if (!r)
        r = vfs_write_fork(b->path, VFS_DATA, ad, (uint32_t)a->d.size);
    if (!r)
        r = vfs_write_fork(b->path, VFS_RSRC, ar, (uint32_t)a->d.rsrc_size);
    kfree(ad);
    kfree(ar);
    kfree(bd);
    kfree(br);
    gen++;
    refresh(a->path, false);
    refresh(a->path, true);
    refresh(b->path, false);
    refresh(b->path, true);
    return oserr(r);
}

/* ---- what the calls report ---- */
static uint32_t file_id(const char *path) { return 0x10000u + hash(path) % 0x7ffe0000u; }
static uint32_t phys(uint32_t n) { return (n + 511u) & ~511u; }
static uint32_t len32(uint64_t n) { return n > 0xffffffffull ? 0xffffffffu : (uint32_t)n; }

static void put_finfo(uint32_t a, const struct vfs_dirent *d)
{
    wr32(a, d->type);
    wr32(a + 4, d->creator);
    wr16(a + 8, (uint16_t)(d->finder_flags | (d->hidden ? 0x4000 : 0)));
    wr16(a + 10, (uint16_t)d->loc_v);
    wr16(a + 12, (uint16_t)d->loc_h);
    wr16(a + 14, 0);
}

/* FileParam (PBGetFInfo) or HFileInfo (PBGetCatInfo) for a file. */
static void fill_file(uint32_t pb, const struct where *w, bool cat)
{
    uint8_t attr = 0;
    uint32_t dl = len32(w->d.size), rl = len32(w->d.rsrc_size);
    for (int i = 0; i < MAX_FCBS; i++)
        if (fcbs[i].used && !strcmp(fcbs[i].path, w->path)) {
            attr |= (uint8_t)(0x80 | (fcbs[i].rsrc ? 0x04 : 0x08));
            if (fcbs[i].write)
                *(fcbs[i].rsrc ? &rl : &dl) = fcbs[i].eof;
        }
    uint32_t date = date_of(&w->d);
    wr16(pb + 24, 0);
    wr8(pb + 30, attr);
    wr8(pb + 31, 0);
    put_finfo(pb + 32, &w->d);
    wr32(pb + 48, file_id(w->path));
    wr16(pb + 52, 0);
    wr32(pb + 54, dl);
    wr32(pb + 58, phys(dl));
    wr16(pb + 62, 0);
    wr32(pb + 64, rl);
    wr32(pb + 68, phys(rl));
    wr32(pb + 72, date);
    wr32(pb + 76, date);
    if (cat) {
        wr32(pb + 80, 0);
        memset(G(pb + 84), 0, 16);
        wr32(pb + 100, w->parid);
        wr32(pb + 104, 0);
    }
}

/* DirInfo (PBGetCatInfo) for a folder. */
static void fill_dir(uint32_t pb, const struct where *w)
{
    uint32_t date = date_of(&w->d);
    wr16(pb + 24, 0);
    wr8(pb + 30, 0x10);
    wr8(pb + 31, 0);
    memset(G(pb + 32), 0, 16);
    wr16(pb + 40, w->d.hidden ? 0x4000 : 0);
    wr32(pb + 48, dir_id(w->vol, w->path));
    wr16(pb + 52, (uint16_t)count(w->path, false));
    memset(G(pb + 54), 0, 18);
    wr32(pb + 72, date);
    wr32(pb + 76, date);
    wr32(pb + 80, 0);
    memset(G(pb + 84), 0, 16);
    wr32(pb + 100, w->parid);
}

/* The n-th entry (from 1) of a folder; only files if `files`. */
static OSErr nth(struct where *dirw, int n, bool files, struct where *out)
{
    if (!dirw->exists || !dirw->d.dir)
        return dirNFErr;
    uint32_t did = dir_id(dirw->vol, dirw->path);
    struct lst *l = list_dir(dirw->vol, did, dirw->path);
    if (!l)
        return dirNFErr;
    for (int i = 0; i < l->n; i++) {
        const struct vfs_dirent *e = &l->e[l->ord[i]];
        if (files && e->dir)
            continue;
        if (--n)
            continue;
        memset(out, 0, sizeof *out);
        out->vol = dirw->vol;
        out->exists = true;
        out->d = *e;
        out->parid = did;
        memcpy(out->name, l->mn[l->ord[i]], 32);
        ksnprintf(out->path, sizeof out->path, "%s/%s", dirw->path, e->name);
        return noErr;
    }
    return fnfErr;
}

static OSErr get_cat_info(struct fm_proc *p, uint32_t pb)
{
    if (!ok(pb, 108))
        return fm_paramErr;
    int16_t vref = (int16_t)rd16(pb + 22), idx = (int16_t)rd16(pb + 28);
    uint32_t np = rd32(pb + 18), dirid = rd32(pb + 48);
    struct where w, d;
    OSErr e;
    if (idx > 0) {
        if ((e = locate(p, vref, dirid, NULL, &d)) || (e = nth(&d, idx, false, &w)))
            return e;
        put_pstr(np, w.name);
    } else if (idx < 0) {
        if ((e = locate(p, vref, dirid, NULL, &w)))
            return e;
        put_pstr(np, w.name);
    } else {
        const uint8_t *name = np ? pstr(np) : NULL;
        if (np && !name)
            return fm_paramErr;
        if ((e = locate(p, vref, dirid, name, &w)))
            return e;
        if (!w.exists)
            return fnfErr;
    }
    if (w.d.dir || w.root)
        fill_dir(pb, &w);
    else
        fill_file(pb, &w, true);
    return noErr;
}

static OSErr get_vol_info(struct fm_proc *p, uint32_t pb, bool h)
{
    if (!ok(pb, h ? 122 : 64))
        return fm_paramErr;
    int16_t idx = (int16_t)rd16(pb + 28);
    uint32_t np = rd32(pb + 18);
    int vol = -1;
    uint32_t dir;
    if (idx > 0) {
        if (idx > nvol())
            return nsvErr;
        vol = idx - 1;
    } else {
        const uint8_t *name = idx == 0 && np ? pstr(np) : NULL;
        int colon = -1;
        for (int i = 0; name && i < name[0] && colon < 0; i++)
            if (name[i + 1] == ':')
                colon = i;
        if (colon > 0) {
            if ((vol = vol_named(name + 1, colon)) < 0)
                return nsvErr;
        } else {
            OSErr e = base(p, (int16_t)rd16(pb + 22), 0, &vol, &dir);
            if (e)
                return e;
        }
    }
    struct vfs_volume *v = vfs_volume(vol);
    uint8_t vn[32];
    vol_name(vol, vn);
    put_pstr(np, vn);
    uint64_t total = vfs_total_bytes(v);
    int64_t fr = vfs_free_bytes(v);
    uint64_t freeb = fr < 0 ? 0 : (uint64_t)fr;
    if (total > 0x7fff0000ull)                  /* what a 1990s Mac could show: 2 GB */
        total = 0x7fff0000ull;
    if (freeb > total)
        freeb = total;
    uint32_t ab = 512;
    while (total / ab > 65535)
        ab *= 2;
    char root[48];
    root_path(vol, root, sizeof root);
    wr16(pb + 22, (uint16_t)vref_of(vol));
    wr32(pb + 30, 0);
    wr32(pb + 34, 0);
    wr16(pb + 38, (uint16_t)(writable(vol) ? 0 : v->kind == VFS_HFS ? 0x8080 : 0x8000));
    wr16(pb + 40, (uint16_t)count(root, true));
    wr16(pb + 42, 0);
    wr16(pb + 44, 0);
    wr16(pb + 46, (uint16_t)(total / ab));
    wr32(pb + 48, ab);
    wr32(pb + 52, ab);
    wr16(pb + 56, 0);
    wr32(pb + 58, next_id);
    wr16(pb + 62, (uint16_t)(freeb / ab));
    if (h) {
        wr16(pb + 64, 0x4244);                  /* 'BD': as HFS */
        wr16(pb + 66, (uint16_t)(vol + 1));     /* drive number */
        wr16(pb + 68, (uint16_t)(-33 - vol));   /* driver */
        wr16(pb + 70, 0);
        wr32(pb + 72, 0);
        wr16(pb + 76, 0);
        wr32(pb + 78, 0);
        wr32(pb + 82, 0);
        wr32(pb + 86, 0);
        memset(G(pb + 90), 0, 32);
    }
    return noErr;
}

static int16_t default_ref(struct fm_proc *p, int *vol, uint32_t *dir)
{
    if (base(p, 0, 0, vol, dir))
        return 0;
    int16_t r = p ? p->def_vref : 0;
    if (!r || (wd_index(r) < 0 && *dir != 2))
        r = *dir == 2 ? vref_of(*vol) : open_wd(p ? p->owner : 0, *vol, *dir, 0);
    return r;
}

static OSErr set_vol(struct fm_proc *p, uint32_t pb, bool h)
{
    if (!p)
        return fm_paramErr;
    int16_t vref = (int16_t)rd16(pb + 22);
    uint32_t dirid = h ? rd32(pb + 48) : 0;
    uint32_t np = rd32(pb + 18);
    const uint8_t *name = np ? pstr(np) : NULL;
    struct where w;
    OSErr e = locate(p, vref, dirid, name, &w);
    if (e)
        return e;
    if (!w.exists || !(w.d.dir || w.root))
        return w.exists ? dirNFErr : nsvErr;
    if (wd_index(vref) >= 0 && !dirid && !(name && name[0])) {
        p->def_vref = vref;
        p->def_dir = 0;
    } else {
        p->def_vref = vref_of(w.vol);
        p->def_dir = dir_id(w.vol, w.path);
    }
    return noErr;
}

static OSErr wd_info(struct fm_proc *p, uint32_t pb)
{
    int16_t idx = (int16_t)rd16(pb + 26);
    int vol;
    uint32_t dir, procid = 0;
    if (idx > 0) {
        int i = 0;
        for (; i < MAX_WDS; i++)
            if (wds[i].used && !--idx)
                break;
        if (i == MAX_WDS)
            return nsvErr;
        vol = wds[i].vol;
        dir = wds[i].dir;
        procid = wds[i].procid;
        wr16(pb + 22, (uint16_t)(WD_BASE + i));
    } else {
        int16_t vref = (int16_t)rd16(pb + 22);
        int w = wd_index(vref);
        if (w >= 0) {
            vol = wds[w].vol;
            dir = wds[w].dir;
            procid = wds[w].procid;
        } else {
            OSErr e = base(p, vref, 0, &vol, &dir);
            if (e)
                return e;
        }
    }
    wr32(pb + 28, procid);
    wr16(pb + 32, (uint16_t)vref_of(vol));
    wr32(pb + 48, dir);
    uint8_t vn[32];
    vol_name(vol, vn);
    put_pstr(rd32(pb + 18), vn);
    return noErr;
}

static OSErr fcb_info(struct fm_proc *p, uint32_t pb)
{
    if (!ok(pb, 62))
        return fm_paramErr;
    int16_t idx = (int16_t)rd16(pb + 28);
    struct fcb *f = NULL;
    if (idx > 0) {
        int16_t vref = (int16_t)rd16(pb + 22);
        int vol = -1;
        uint32_t dir;
        if (vref && base(p, vref, 0, &vol, &dir))
            return nsvErr;
        for (int i = 0; i < MAX_FCBS && !f; i++)
            if (fcbs[i].used && (vol < 0 || fcbs[i].vol == vol) && !--idx) {
                f = &fcbs[i];
                wr16(pb + 24, (uint16_t)ref_of(i));
            }
        if (!f)
            return fnOpnErr;
    } else if (!(f = fcb_of((int16_t)rd16(pb + 24)))) {
        return rfNumErr;
    }
    put_pstr(rd32(pb + 18), f->name);
    wr32(pb + 32, file_id(f->path));
    wr16(pb + 36, (uint16_t)((f->write ? 0x0100 : 0) | (f->rsrc ? 0x0200 : 0) | (f->dirty ? 0x8000 : 0)));
    wr16(pb + 38, 0);
    wr32(pb + 40, f->eof);
    wr32(pb + 44, phys(f->eof));
    wr32(pb + 48, f->mark);
    wr16(pb + 52, (uint16_t)vref_of(f->vol));
    wr32(pb + 54, 0);
    wr32(pb + 58, f->parid);
    return noErr;
}

static OSErr set_finfo_at(struct where *w, uint32_t finfo)
{
    if (!w->exists)
        return fnfErr;
    if (w->d.dir || w->root)
        return noErr;                   /* folders' Finder info isn't kept */
    if (!writable(w->vol))
        return wPrErr;
    int r = vfs_set_finder_info(w->path, rd32(finfo), rd32(finfo + 4), rd16(finfo + 8) & (uint16_t)~0x0100);
    gen++;
    return oserr(r);
}

/* ---- parameter-block calls ---- */
bool fm_is_call(uint16_t trap)
{
    switch (trap & 0xff) {
    case 0x00: case 0x01: case 0x02: case 0x03: case 0x07: case 0x08: case 0x09: case 0x0A:
    case 0x0B: case 0x0C: case 0x0D: case 0x10: case 0x11: case 0x12: case 0x13: case 0x14:
    case 0x15: case 0x17: case 0x18: case 0x41: case 0x42: case 0x44: case 0x45: case 0x60:
        return true;
    }
    return false;
}

static OSErr pb_where(struct fm_proc *p, uint32_t pb, uint32_t dirid, struct where *w)
{
    uint32_t np = rd32(pb + 18);
    const uint8_t *name = np ? pstr(np) : NULL;
    if (np && !name)
        return fm_paramErr;
    return locate(p, (int16_t)rd16(pb + 22), dirid, name, w);
}

static OSErr pb_open(struct fm_proc *p, uint32_t pb, uint32_t dirid, bool rsrc, int8_t perm)
{
    struct where w;
    int16_t ref = 0;
    OSErr e = pb_where(p, pb, dirid, &w);
    if (!e)
        e = open_file(p, &w, rsrc, perm, &ref);
    wr16(pb + 24, (uint16_t)ref);
    return e;
}

static OSErr hfs_dispatch(struct fm_proc *p, uint32_t pb, uint16_t sel)
{
    struct where w, d;
    OSErr e;
    switch (sel) {
    case 0x01: {                        /* PBOpenWD */
        if ((e = pb_where(p, pb, rd32(pb + 48), &w)))
            return e;
        if (!w.exists || !(w.d.dir || w.root))
            return w.exists ? dirNFErr : fnfErr;
        int16_t r = open_wd(p ? p->owner : 0, w.vol, dir_id(w.vol, w.path), rd32(pb + 28));
        if (!r)
            return tmwdoErr;
        wr16(pb + 22, (uint16_t)r);
        return noErr;
    }
    case 0x02: {                        /* PBCloseWD */
        int i = wd_index((int16_t)rd16(pb + 22));
        if (i >= 0)
            wds[i].used = false;
        return noErr;
    }
    case 0x05:                          /* PBCatMove */
        if ((e = pb_where(p, pb, rd32(pb + 48), &w)))
            return e;
        if ((e = locate(p, (int16_t)rd16(pb + 22), rd32(pb + 36), rd32(pb + 28) ? pstr(rd32(pb + 28)) : NULL, &d)))
            return e;
        return move_at(&w, &d);
    case 0x06:                          /* PBDirCreate */
        if ((e = pb_where(p, pb, rd32(pb + 48), &w)) || (e = create_at(&w, true)))
            return e;
        wr32(pb + 48, dir_id(w.vol, w.path));
        return noErr;
    case 0x07:                          /* PBGetWDInfo */
        return wd_info(p, pb);
    case 0x08:                          /* PBGetFCBInfo */
        return fcb_info(p, pb);
    case 0x09:                          /* PBGetCatInfo */
        return get_cat_info(p, pb);
    case 0x0A:                          /* PBSetCatInfo */
        if ((e = pb_where(p, pb, rd32(pb + 48), &w)))
            return e;
        return set_finfo_at(&w, pb + 32);
    case 0x0B:                          /* PBSetVInfo: names and dates stay as they are */
        return noErr;
    case 0x10: case 0x11:               /* PBLockRange, PBUnlockRange */
        return fcb_of((int16_t)rd16(pb + 24)) ? noErr : rfNumErr;
    case 0x17: {                        /* PBExchangeFiles */
        if ((e = pb_where(p, pb, rd32(pb + 48), &w)))
            return e;
        uint32_t dn = rd32(pb + 36);
        if ((e = locate(p, (int16_t)rd16(pb + 22), rd32(pb + 40), dn ? pstr(dn) : NULL, &d)))
            return e;
        return exchange_at(&w, &d);
    }
    case 0x1A:                          /* PBHOpenDF */
        return pb_open(p, pb, rd32(pb + 48), false, (int8_t)rd8(pb + 27));
    case 0x1B:                          /* PBMakeFSSpec */
        return fm_make_spec(p, (int16_t)rd16(pb + 22), (int32_t)rd32(pb + 48), rd32(pb + 18), rd32(pb + 28));
    case 0x30: {                        /* PBHGetVolParms: version 1, no special abilities */
        uint32_t buf = rd32(pb + 32), want = rd32(pb + 36);
        uint8_t info[14] = { 0, 1 };
        uint32_t n = want < sizeof info ? want : sizeof info;
        if (n && !ok(buf, n))
            return fm_paramErr;
        memcpy(G(buf), info, n);
        wr32(pb + 40, n);
        return noErr;
    }
    case 0x38: case 0x39:               /* PBHOpenDeny, PBHOpenRFDeny: the access wanted, sharing ignored */
        return pb_open(p, pb, rd32(pb + 48), sel == 0x39, (int8_t)(rd16(pb + 26) & 3));
    }
    return fm_paramErr;
}

OSErr fm_call(struct fm_proc *p, uint16_t trap, uint32_t pb, uint16_t sel)
{
    if (!ok(pb, 50))
        return fm_paramErr;
    sync_vols();
    bool h = trap & 0x200;
    uint32_t hdir = h ? rd32(pb + 48) : 0;
    struct where w;
    struct fcb *f;
    uint32_t act;
    OSErr e;
    switch (trap & 0xff) {
    case 0x00: e = pb_open(p, pb, hdir, false, (int8_t)rd8(pb + 27)); break;          /* PBOpen */
    case 0x0A: e = pb_open(p, pb, hdir, true, (int8_t)rd8(pb + 27)); break;           /* PBOpenRF */
    case 0x01:                                                                          /* PBClose */
        e = (f = fcb_of((int16_t)rd16(pb + 24))) ? close_fcb(f) : rfNumErr;
        break;
    case 0x02: case 0x03:                                                               /* PBRead, PBWrite */
        if (!(f = fcb_of((int16_t)rd16(pb + 24)))) {
            e = rfNumErr;
            break;
        }
        if ((trap & 0xff) == 0x02)
            e = fcb_read(f, rd32(pb + 32), rd32(pb + 36), rd16(pb + 44), (int32_t)rd32(pb + 46), &act);
        else
            e = fcb_write(f, rd32(pb + 32), rd32(pb + 36), rd16(pb + 44), (int32_t)rd32(pb + 46), &act);
        wr32(pb + 40, act);
        wr32(pb + 46, f->mark);
        break;
    case 0x07: e = get_vol_info(p, pb, h); break;                                      /* PBGetVInfo */
    case 0x08:                                                                          /* PBCreate */
        e = pb_where(p, pb, hdir, &w);
        if (!e)
            e = create_at(&w, false);
        break;
    case 0x09:                                                                          /* PBDelete */
        e = pb_where(p, pb, hdir, &w);
        if (!e)
            e = delete_at(&w);
        break;
    case 0x0B:                                                                          /* PBRename */
        e = pb_where(p, pb, hdir, &w);
        if (!e)
            e = rename_at(&w, rd32(pb + 28) ? pstr(rd32(pb + 28)) : NULL);
        break;
    case 0x0C: {                                                                        /* PBGetFInfo */
        if (!ok(pb, 80)) {
            e = fm_paramErr;
            break;
        }
        int16_t idx = (int16_t)rd16(pb + 28);
        if (idx > 0) {
            struct where d;
            e = locate(p, (int16_t)rd16(pb + 22), hdir, NULL, &d);
            if (!e)
                e = nth(&d, idx, true, &w);
            if (!e)
                put_pstr(rd32(pb + 18), w.name);
        } else {
            e = pb_where(p, pb, hdir, &w);
            if (!e && (!w.exists || w.d.dir || w.root))
                e = fnfErr;
        }
        if (!e)
            fill_file(pb, &w, false);
        break;
    }
    case 0x0D:                                                                          /* PBSetFInfo */
        e = pb_where(p, pb, hdir, &w);
        if (!e)
            e = (w.exists && (w.d.dir || w.root)) ? fnfErr : set_finfo_at(&w, pb + 32);
        break;
    case 0x10:                                                                          /* PBAllocate */
        e = (f = fcb_of((int16_t)rd16(pb + 24))) ? noErr : rfNumErr;
        if (!e)
            wr32(pb + 40, rd32(pb + 36));
        break;
    case 0x11:                                                                          /* PBGetEOF */
        e = (f = fcb_of((int16_t)rd16(pb + 24))) ? noErr : rfNumErr;
        if (!e)
            wr32(pb + 28, f->eof);
        break;
    case 0x12:                                                                          /* PBSetEOF */
        e = (f = fcb_of((int16_t)rd16(pb + 24))) ? set_eof(f, rd32(pb + 28)) : rfNumErr;
        break;
    case 0x13:                                                                          /* PBFlushVol */
        e = noErr;
        for (int i = 0; i < MAX_FCBS; i++)
            if (fcbs[i].used && fcbs[i].dirty) {
                OSErr e2 = flush_fcb(&fcbs[i]);
                if (!e)
                    e = e2;
            }
        break;
    case 0x14: {                                                                        /* PBGetVol, PBHGetVol */
        int vol;
        uint32_t dir;
        int16_t r = default_ref(p, &vol, &dir);
        if (!r) {
            e = nsvErr;
            break;
        }
        uint8_t vn[32];
        vol_name(vol, vn);
        put_pstr(rd32(pb + 18), vn);
        wr16(pb + 22, (uint16_t)r);
        if (h) {
            int wi = wd_index(r);
            wr32(pb + 28, wi >= 0 ? wds[wi].procid : 0);
            wr16(pb + 32, (uint16_t)vref_of(vol));
            wr32(pb + 48, dir);
        }
        e = noErr;
        break;
    }
    case 0x15: e = set_vol(p, pb, h); break;                                           /* PBSetVol, PBHSetVol */
    case 0x17: e = noErr; break;                                                        /* PBEject: nothing to eject */
    case 0x18:                                                                          /* PBGetFPos */
        e = (f = fcb_of((int16_t)rd16(pb + 24))) ? noErr : rfNumErr;
        if (!e) {
            wr32(pb + 36, 0);
            wr32(pb + 40, 0);
            wr16(pb + 44, 0);
            wr32(pb + 46, f->mark);
        }
        break;
    case 0x44: {                                                                        /* PBSetFPos */
        uint32_t pos;
        if (!(f = fcb_of((int16_t)rd16(pb + 24))))
            e = rfNumErr;
        else if (!position(f, rd16(pb + 44), (int32_t)rd32(pb + 46), &pos))
            e = posErr;
        else if (pos > f->eof) {
            f->mark = f->eof;
            e = eofErr;
        } else {
            f->mark = pos;
            e = noErr;
        }
        if (f)
            wr32(pb + 46, f->mark);
        break;
    }
    case 0x45:                                                                          /* PBFlushFile */
        e = (f = fcb_of((int16_t)rd16(pb + 24))) ? flush_fcb(f) : rfNumErr;
        break;
    case 0x41: case 0x42:                                                               /* PBSetFLock, PBRstFLock */
        e = pb_where(p, pb, hdir, &w);
        if (!e && !w.exists)
            e = fnfErr;
        break;
    case 0x60:                                                                          /* _HFSDispatch */
        e = hfs_dispatch(p, pb, sel);
        break;
    default:
        e = fm_paramErr;
    }
    wr16(pb + 16, (uint16_t)e);
    return e;
}

/* ---- FSSpecs ---- */
OSErr fm_make_spec(struct fm_proc *p, int16_t vref, int32_t dir, uint32_t name, uint32_t spec)
{
    if (!ok(spec, 70))
        return fm_paramErr;
    const uint8_t *n = name ? pstr(name) : NULL;
    if (name && !n)
        return fm_paramErr;
    struct where w;
    OSErr e = locate(p, vref, (uint32_t)dir, n, &w);
    if (e)
        return e;
    wr16(spec, (uint16_t)vref_of(w.vol));
    wr32(spec + 2, w.parid);
    memset(G(spec + 6), 0, 64);
    memcpy(G(spec + 6), w.name, (size_t)w.name[0] + 1);
    return w.exists ? noErr : fnfErr;
}

OSErr fm_spec_open(struct fm_proc *p, uint32_t spec, bool rsrc, int8_t perm, int16_t *ref)
{
    struct where w;
    *ref = 0;
    OSErr e = spec_where(p, spec, &w);
    return e ? e : open_file(p, &w, rsrc, perm, ref);
}

OSErr fm_spec_create(struct fm_proc *p, uint32_t spec, OSType creator, OSType type)
{
    struct where w;
    OSErr e = spec_where(p, spec, &w);
    if (!e)
        e = create_at(&w, false);
    if (!e && (type || creator))
        e = oserr(vfs_set_finder_info(w.path, type, creator, 0));
    return e;
}

OSErr fm_spec_dir_create(struct fm_proc *p, uint32_t spec, int32_t *dir)
{
    struct where w;
    OSErr e = spec_where(p, spec, &w);
    if (!e)
        e = create_at(&w, true);
    *dir = e ? 0 : (int32_t)dir_id(w.vol, w.path);
    return e;
}

OSErr fm_spec_delete(struct fm_proc *p, uint32_t spec)
{
    struct where w;
    OSErr e = spec_where(p, spec, &w);
    return e ? e : delete_at(&w);
}

OSErr fm_spec_get_finfo(struct fm_proc *p, uint32_t spec, uint32_t finfo)
{
    struct where w;
    OSErr e = spec_where(p, spec, &w);
    if (e)
        return e;
    if (!w.exists || w.d.dir || w.root)
        return fnfErr;
    if (!ok(finfo, 16))
        return fm_paramErr;
    put_finfo(finfo, &w.d);
    return noErr;
}

OSErr fm_spec_set_finfo(struct fm_proc *p, uint32_t spec, uint32_t finfo)
{
    struct where w;
    OSErr e = spec_where(p, spec, &w);
    if (e)
        return e;
    if (!ok(finfo, 16))
        return fm_paramErr;
    if (w.exists && (w.d.dir || w.root))
        return fnfErr;
    return set_finfo_at(&w, finfo);
}

OSErr fm_spec_rename(struct fm_proc *p, uint32_t spec, uint32_t name)
{
    struct where w;
    OSErr e = spec_where(p, spec, &w);
    return e ? e : rename_at(&w, name ? pstr(name) : NULL);
}

OSErr fm_spec_move(struct fm_proc *p, uint32_t spec, uint32_t dest)
{
    struct where w, d;
    OSErr e = spec_where(p, spec, &w);
    if (!e)
        e = spec_where(p, dest, &d);
    return e ? e : move_at(&w, &d);
}

OSErr fm_spec_exchange(struct fm_proc *p, uint32_t a, uint32_t b)
{
    struct where w, d;
    OSErr e = spec_where(p, a, &w);
    if (!e)
        e = spec_where(p, b, &d);
    return e ? e : exchange_at(&w, &d);
}

/* ---- for the rest of Ninefold ---- */
OSErr fm_path(struct fm_proc *p, int16_t vref, int32_t dir, const uint8_t *name, char *path, int cap)
{
    struct where w;
    OSErr e = locate(p, vref, (uint32_t)dir, name, &w);
    if (e)
        return e;
    ksnprintf(path, (size_t)cap, "%s", w.path);
    return w.exists ? noErr : fnfErr;
}

OSErr fm_spec_path(struct fm_proc *p, uint32_t spec, char *path, int cap)
{
    struct where w;
    OSErr e = spec_where(p, spec, &w);
    if (e)
        return e;
    ksnprintf(path, (size_t)cap, "%s", w.path);
    return w.exists ? noErr : fnfErr;
}

OSErr fm_path_spec(const char *path, int16_t *vref, int32_t *parent, uint8_t name[64])
{
    char c[FM_PATH], par[FM_PATH];
    int vol = canon(path, c, sizeof c);
    if (vol < 0)
        return nsvErr;
    *vref = vref_of(vol);
    memset(name, 0, 64);
    if (is_root(vol, c)) {
        *parent = 1;
        vol_name(vol, name);
        return noErr;
    }
    ksnprintf(par, sizeof par, "%s", c);
    cut_last(par);
    *parent = (int32_t)dir_id(vol, par);
    struct vfs_dirent d;
    if (vfs_stat(c, &d)) {
        fm_mac_name(leaf(c), name);
        return fnfErr;
    }
    ent_name(&d, name);
    return noErr;
}

int32_t fm_dir_id(const char *path)
{
    sync_vols();
    char c[FM_PATH];
    int vol = canon(path, c, sizeof c);
    return vol < 0 ? 0 : (int32_t)dir_id(vol, c);
}

int16_t fm_open_wd(struct fm_proc *p, int16_t vref, int32_t dir)
{
    int vol;
    uint32_t d;
    sync_vols();
    if (base(p, vref, (uint32_t)dir, &vol, &d))
        return 0;
    return d == 2 ? vref_of(vol) : open_wd(p ? p->owner : 0, vol, d, 0);
}

int fm_list(const char *path, struct fm_item **out)
{
    *out = NULL;
    sync_vols();
    char c[FM_PATH];
    int vol = canon(path, c, sizeof c);
    if (vol < 0)
        return -1;
    struct lst *l = list_dir(vol, dir_id(vol, c), c);
    if (!l)
        return -1;
    struct fm_item *it = kmalloc(sizeof *it * (size_t)(l->n ? l->n : 1));
    if (!it)
        return -1;
    int n = 0;
    for (int i = 0; i < l->n; i++) {
        const struct vfs_dirent *e = &l->e[l->ord[i]];
        if (e->hidden || (e->finder_flags & 0x4000))         /* kIsInvisible */
            continue;
        memcpy(it[n].name, l->mn[l->ord[i]], 32);
        it[n].d = *e;
        n++;
    }
    *out = it;
    return n;
}

OSErr fm_create_resource_fork(const char *path, OSType creator, OSType type)
{
    /* an empty resource file: the header, the 240 bytes for the system
     * and application, then a map with no types (Inside Macintosh: More
     * Macintosh Toolbox, "Resource File Format") */
    static uint8_t empty[286];
    static const uint8_t hdr[16] = { 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 30 };
    memcpy(empty, hdr, 16);
    memcpy(empty + 256, hdr, 16);
    empty[256 + 24] = 0, empty[256 + 25] = 28;          /* type list offset */
    empty[256 + 26] = 0, empty[256 + 27] = 30;          /* name list offset */
    empty[256 + 28] = 0xff, empty[256 + 29] = 0xff;     /* number of types - 1 */
    char c[FM_PATH];
    int vol = canon(path, c, sizeof c);
    if (vol < 0)
        return nsvErr;
    if (!writable(vol))
        return wPrErr;
    struct vfs_dirent d;
    int r = 0;
    if (vfs_stat(c, &d)) {
        if ((r = vfs_write_file(c, NULL, 0)) || ((type || creator) && (r = vfs_set_finder_info(c, type, creator, 0))))
            return oserr(r);
    } else if (d.dir) {
        return notAFileErr;
    } else if (d.rsrc_size) {
        return dupFNErr;
    }
    r = vfs_write_fork(c, VFS_RSRC, empty, sizeof empty);
    gen++;
    return oserr(r);
}

OSErr fm_cat_info_path(const char *path, uint32_t pb)
{
    if (!ok(pb, 108))
        return fm_paramErr;
    char c[FM_PATH];
    int vol = canon(path, c, sizeof c);
    if (vol < 0)
        return nsvErr;
    int16_t vref;
    int32_t par;
    uint8_t nm[64];
    OSErr e = fm_path_spec(c, &vref, &par, nm);
    if (e)
        return e;
    struct where w;
    if ((e = locate(NULL, vref, (uint32_t)par, nm, &w)))
        return e;
    if (!w.exists)
        return fnfErr;
    wr16(pb + 22, (uint16_t)vref);
    if (w.d.dir || w.root)
        fill_dir(pb, &w);
    else
        fill_file(pb, &w, true);
    return noErr;
}

void fm_proc_init(struct fm_proc *p, const char *home)
{
    static int owners;
    memset(p, 0, sizeof *p);
    p->owner = ++owners;
    char c[FM_PATH];
    int vol = home ? canon(home, c, sizeof c) : -1;
    if (vol >= 0) {
        p->def_vref = vref_of(vol);
        uint32_t d = dir_id(vol, c);
        p->def_dir = d == 2 ? 0 : d;
    }
}

void fm_proc_end(struct fm_proc *p)
{
    for (int i = 0; i < MAX_FCBS; i++)
        if (fcbs[i].used && fcbs[i].owner == p->owner)
            close_fcb(&fcbs[i]);
    for (int i = 0; i < MAX_WDS; i++)
        if (wds[i].used && wds[i].owner == p->owner)
            wds[i].used = false;
}
