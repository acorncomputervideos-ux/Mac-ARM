/* Volume table and path resolution on top of the FAT32 and HFS drivers. */
#include "vfs.h"
#include "macfile.h"
#include "partition.h"
#include "heap.h"
#include "kprintf.h"

static struct vfs_volume vols[VFS_MAX_VOLUMES];
static int nvols;
static uint32_t generation;
/* Mounting appends to the table (from the storage threads too);
 * unmounting (the desktop) takes entries out. */
static mutex_t table_lock = MUTEX_INIT("vfs-volumes");

uint32_t vfs_generation(void) { return generation; }

/* Counts what may have given a program other resources (its icon), so that
 * the desktop database knows when to read them again. */
static uint32_t programs_changed;
uint32_t vfs_programs_generation(void) { return programs_changed; }

static bool ieq_n(const char *a, const char *b, int n)
{
    for (int i = 0; i < n; i++) {
        char x = a[i], y = b[i];
        if (x >= 'a' && x <= 'z') x = (char)(x - 32);
        if (y >= 'a' && y <= 'z') y = (char)(y - 32);
        if (x != y || !x)
            return false;
    }
    return b[n] == 0;
}

static bool name_taken(const char *n)
{
    int len = (int)strlen(n);
    for (int i = 0; i < nvols; i++)
        if (ieq_n(n, vols[i].name, len))
            return true;
    return ieq_n(n, "boot", len);
}

/* A unique volume name from a label: no '/', not "boot", " 2" etc. if taken. */
static void set_name(struct vfs_volume *v, const char *label, const char *fallback)
{
    char base[24];
    int n = 0;
    for (const char *s = label[0] ? label : fallback; *s && n < (int)sizeof base - 1; s++)
        base[n++] = *s == '/' ? ':' : *s;
    while (n && ((unsigned char)base[n - 1] & 0xc0) == 0x80)   /* don't end inside a UTF-8 character */
        n--;
    if (n && (unsigned char)base[n - 1] >= 0xc0)
        n--;
    base[n] = 0;
    ksnprintf(v->name, sizeof v->name, "%s", base);
    for (int k = 2; name_taken(v->name) && k < 100; k++)
        ksnprintf(v->name, sizeof v->name, "%s %d", base, k);
}

int vfs_mount_fat(struct blockdev *dev)
{
    if (nvols >= VFS_MAX_VOLUMES)
        return E_NOSPC;
    struct fat_vol *fv;
    int r = fat_mount(dev, &fv);
    if (r)
        return r;
    struct fat_dirent d;
    bool rw = fat_stat(fv, "ninefold/allow-writes", &d) == 0 && !(d.attr & FAT_ATTR_DIR);
    bool wp = rw && blockdev_root(dev)->removable && !blockdev_root(dev)->writable;
    if (wp)
        rw = false;                             /* the disk's write-protect switch is on */
    fat_set_writable(fv, rw);
    int64_t fb = fat_free_bytes(fv);
    mutex_lock(&table_lock);
    if (nvols >= VFS_MAX_VOLUMES) {
        mutex_unlock(&table_lock);
        fat_unmount(fv);
        return E_NOSPC;
    }
    struct vfs_volume *v = &vols[nvols];
    memset(v, 0, sizeof *v);
    set_name(v, fat_label(fv), dev->name);
    v->kind = VFS_FAT;
    v->fat = fv;
    v->dev = dev;
    v->writable = rw;
    kprintf("vfs: /%s on %s: FAT32, %lu MB, %ld MB free, %u-byte clusters, %s\n", v->name,
            dev->name, fat_total_bytes(fv) >> 20, fb < 0 ? -1L : (long)(fb >> 20),
            fat_cluster_bytes(fv),
            rw ? "read-write (ninefold/allow-writes found)" : wp ? "read-only (write-protected)" : "read-only");
    __atomic_thread_fence(__ATOMIC_RELEASE);    /* the entry before the count */
    int idx = nvols++;
    generation++;
    mutex_unlock(&table_lock);
    return idx;
}

int vfs_mount_hfs(struct blockdev *dev, const char *image)
{
    if (nvols >= VFS_MAX_VOLUMES)
        return E_NOSPC;
    struct hfs_vol *hv;
    int r = hfs_mount(dev, &hv);
    if (r)
        return r;
    mutex_lock(&table_lock);
    if (nvols >= VFS_MAX_VOLUMES) {
        mutex_unlock(&table_lock);
        hfs_unmount(hv);
        return E_NOSPC;
    }
    struct vfs_volume *v = &vols[nvols];
    memset(v, 0, sizeof *v);
    set_name(v, hfs_label(hv), dev->name);
    v->kind = VFS_HFS;
    v->hfs = hv;
    v->dev = dev;
    ksnprintf(v->image, sizeof v->image, "%s", image ? image : "");
    kprintf("vfs: /%s on %s: %s, %lu MB, %lu MB free, read-only%s%s\n", v->name, dev->name,
            vfs_format_name(v), hfs_total_bytes(hv) >> 20, hfs_free_bytes(hv) >> 20,
            image ? ", image " : "", image ? image : "");
    __atomic_thread_fence(__ATOMIC_RELEASE);
    int idx = nvols++;
    generation++;
    mutex_unlock(&table_lock);
    return idx;
}

int vfs_volume_count(void) { return nvols; }
struct vfs_volume *vfs_volume(int i) { return i >= 0 && i < nvols ? &vols[i] : NULL; }

const char *vfs_format_name(struct vfs_volume *v)
{
    return v->kind == VFS_FAT ? "FAT32" : hfs_is_plus(v->hfs) ? "HFS+" : "HFS";
}

uint64_t vfs_total_bytes(struct vfs_volume *v)
{
    return v->kind == VFS_FAT ? fat_total_bytes(v->fat) : hfs_total_bytes(v->hfs);
}

int64_t vfs_free_bytes(struct vfs_volume *v)
{
    return v->kind == VFS_FAT ? fat_free_bytes(v->fat) : (int64_t)hfs_free_bytes(v->hfs);
}

int vfs_resolve(const char *path, struct vfs_volume **vol, const char **rel)
{
    while (*path == '/')
        path++;
    int n = 0;
    while (path[n] && path[n] != '/')
        n++;
    struct vfs_volume *v = NULL;
    if (nvols && ieq_n(path, "boot", n))
        v = &vols[0];
    for (int i = 0; !v && i < nvols; i++)
        if (ieq_n(path, vols[i].name, n))
            v = &vols[i];
    if (!v)
        return E_NOENT;
    *vol = v;
    *rel = path + n;
    return 0;
}

/* ---- entries ---- */
static void fat_to_vfs(const struct fat_dirent *d, struct vfs_dirent *e)
{
    memset(e, 0, sizeof *e);
    ksnprintf(e->name, sizeof e->name, "%s", d->name);
    e->dir = d->attr & FAT_ATTR_DIR;
    e->hidden = d->attr & (FAT_ATTR_HIDDEN | FAT_ATTR_SYSTEM);
    e->size = d->size;
    if (d->wdate) {
        e->year = (uint16_t)((d->wdate >> 9) + 1980);
        e->month = (uint8_t)((d->wdate >> 5) & 15);
        e->day = (uint8_t)(d->wdate & 31);
    }
}

/* What the Raspberry Pi needs to start and to use its Wi-Fi: its firmware
 * looks for these at the top of the card, so they can't live in a folder.
 * They are no business of the Finder's, and are marked hidden there. By
 * name, not by the FAT attribute, so that a file copied onto the card
 * later is hidden too, and other computers still show them all. */
bool vfs_startup_name(const char *rel)
{
    static const char *const names[] = {
        "config.txt", "cmdline.txt", "kernel8.img", "bootcode.bin", "LICENCE.broadcom",
        "brcm", "overlays",
        "start4.elf", "start4cd.elf", "start4x.elf", "start4db.elf",
        "fixup4.dat", "fixup4cd.dat", "fixup4x.dat", "fixup4db.dat",
        "bcm2711-rpi-400.dtb", "bcm2711-rpi-4-b.dtb", "bcm2711-rpi-cm4.dtb",
    };
    while (*rel == '/')
        rel++;
    int n = (int)strlen(rel);
    for (int i = 0; i < (int)(sizeof names / sizeof *names); i++)
        if ((int)strlen(names[i]) == n && ieq_n(rel, names[i], n))
            return true;
    return false;
}

static bool startup_file(const struct vfs_volume *v, const char *rel) { return v == &vols[0] && vfs_startup_name(rel); }

int vfs_allow_writes(int i)
{
    static const char say[] = "Ninefold may write to this disk.\n";
    struct vfs_volume *v = vfs_volume(i);
    if (!v || v->kind != VFS_FAT)
        return E_NODEV;
    if (v->writable)
        return 0;
    if (!blockdev_root(v->dev)->writable)
        return E_RDONLY;                        /* the disk's own switch */
    fat_set_writable(v->fat, true);
    int r = fat_mkdir(v->fat, "ninefold");
    struct fat_file *f = r && r != E_EXIST ? NULL : fat_open(v->fat, "ninefold/allow-writes", FAT_O_WRITE | FAT_O_CREATE | FAT_O_TRUNC, &r);
    if (f) {
        r = fat_write(f, say, sizeof say - 1);
        r = r < 0 ? r : 0;
        fat_close(f);
    }
    if (r)
        fat_set_writable(v->fat, false);
    v->writable = !r;
    generation++;
    return r;
}

/* Mac dates count seconds from 1 January 1904. */
static void mac_date(uint32_t secs, struct vfs_dirent *e)
{
    if (!secs)
        return;
    int64_t z = (int64_t)(secs / 86400) - 24107 + 719468;     /* days from 1970, shifted to 0000-03-01 */
    int64_t era = z / 146097, doe = z - era * 146097;
    int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    int64_t d = doy - (153 * mp + 2) / 5 + 1, m = mp < 10 ? mp + 3 : mp - 9;
    e->year = (uint16_t)(yoe + era * 400 + (m <= 2));
    e->month = (uint8_t)m;
    e->day = (uint8_t)d;
}

static void hfs_to_vfs(const struct hfs_dirent *d, struct vfs_dirent *e)
{
    memset(e, 0, sizeof *e);
    ksnprintf(e->name, sizeof e->name, "%s", d->name);
    e->dir = d->dir;
    e->hidden = d->finder_flags & 0x4000;                 /* kIsInvisible */
    e->finder_flags = d->finder_flags;
    e->loc_v = d->loc_v;
    e->loc_h = d->loc_h;
    e->size = d->data_size;
    e->rsrc_size = d->rsrc_size;
    e->type = d->type;
    e->creator = d->creator;
    mac_date(d->modified, e);
}

/* ---- Mac files on FAT: AppleDouble "._" files and MacBinary ---- */
static bool ends_with_ci(const char *name, const char *ext)
{
    int n = (int)strlen(name), k = (int)strlen(ext);
    return n > k && ieq_n(name + n - k, ext, k);
}

/* A one-file Mac format by its name: MacBinary (".bin", ".macbin"),
 * since 0.75 AppleSingle (".as", ".applesingle"), since 0.76 BinHex
 * (".hqx"); VFS_PLAIN if none. */
static enum vfs_wrap onefile_kind(const char *name)
{
    if (ends_with_ci(name, ".bin") || ends_with_ci(name, ".macbin"))
        return VFS_MACBINARY;
    if (ends_with_ci(name, ".as") || ends_with_ci(name, ".applesingle"))
        return VFS_APPLESINGLE;
    if (ends_with_ci(name, ".hqx"))
        return VFS_BINHEX;
    return VFS_PLAIN;
}

/* A one-file Mac format's extension (".bin", ".macbin", ".as",
 * ".applesingle", ".hqx") is part of the name on the card, not of the
 * Mac file: its length, which the Finder leaves off, or 0. */
int vfs_wrap_ext_len(const struct vfs_dirent *d)
{
    static const struct { enum vfs_wrap w; const char *ext; } x[] = {
        { VFS_MACBINARY, ".bin" }, { VFS_MACBINARY, ".macbin" }, { VFS_APPLESINGLE, ".as" },
        { VFS_APPLESINGLE, ".applesingle" }, { VFS_BINHEX, ".hqx" },
    };
    int n = (int)strlen(d->name);
    for (unsigned i = 0; i < sizeof x / sizeof x[0]; i++) {
        int k = (int)strlen(x[i].ext);
        if (d->wrap == x[i].w && n > k) {
            bool same = true;
            for (int j = 0; j < k && same; j++) {
                char c = d->name[n - k + j];
                same = (c >= 'A' && c <= 'Z' ? c + 32 : c) == x[i].ext[j];
            }
            if (same)
                return k;
        }
    }
    return 0;
}

static const char *base_name(const char *rel)
{
    const char *b = rel;
    for (const char *s = rel; *s; s++)
        if (*s == '/')
            b = s + 1;
    return b;
}

/* "a/b/name" -> "a/b/._name"; false if it does not fit or is a "._" file. */
static bool sidecar_path(const char *rel, char *out, int cap)
{
    const char *b = base_name(rel);
    if (!*b || (b[0] == '.' && b[1] == '_'))
        return false;
    int dir = (int)(b - rel);
    if (dir + 2 + (int)strlen(b) + 1 > cap)
        return false;
    memcpy(out, rel, (size_t)dir);
    out[dir] = '.';
    out[dir + 1] = '_';
    memcpy(out + dir + 2, b, strlen(b) + 1);
    return true;
}

static int fat_rd(void *ctx, uint64_t off, void *buf, uint32_t n)
{
    struct fat_file *f = ctx;
    if (off + n > fat_size(f) || fat_seek(f, (uint32_t)off) < 0)
        return E_IO;
    return fat_read(f, buf, n) == (int)n ? 0 : E_IO;
}

/* Open a FAT file and parse it as AppleDouble (sidecar), MacBinary or
 * AppleSingle.
 * On success the file stays open in *fp. */
static int fat_mac_open(struct fat_vol *fv, const char *rel, enum vfs_wrap kind,
                        struct mac_info *mi, struct fat_file **fp)
{
    char sc[300];
    const char *p = rel;
    if (kind == VFS_APPLEDOUBLE) {
        if (!sidecar_path(rel, sc, sizeof sc))
            return E_NOENT;
        p = sc;
    }
    int r;
    struct fat_file *f = fat_open(fv, p, FAT_O_READ, &r);
    if (!f)
        return r;
    r = kind == VFS_MACBINARY ? mf_macbinary(fat_rd, f, fat_size(f), mi)
        : kind == VFS_BINHEX  ? mf_binhex(fat_rd, f, fat_size(f), mi)
                              : mf_apple_double(fat_rd, f, fat_size(f), mi);
    /* a "._" file must be AppleDouble, not AppleSingle, and the other way round */
    if (!r && (kind == VFS_APPLEDOUBLE || kind == VFS_APPLESINGLE) && (kind == VFS_APPLEDOUBLE) == mi->single)
        r = E_BADFS;
    if (r) {
        fat_close(f);
        return r;
    }
    *fp = f;
    return 0;
}

/* Fill in the Mac parts of a FAT entry. `sidecar`: 1 there is a "._"
 * file, 0 there is none, -1 unknown (look). */
static void fat_mac_info(struct fat_vol *fv, const char *rel, int sidecar, struct vfs_dirent *e)
{
    if (e->name[0] == '.' && e->name[1] == '_')
        return;
    struct mac_info *mi = kmalloc(sizeof *mi);
    if (!mi)
        return;
    struct fat_file *f;
    if (sidecar != 0 && !fat_mac_open(fv, rel, VFS_APPLEDOUBLE, mi, &f)) {
        if (e->dir) {                               /* a folder has flags (its label) and a place, no forks */
            mi->type = mi->creator = 0;
        } else {
            e->wrap = VFS_APPLEDOUBLE;
            e->rsrc_size = mi->rsrc_len;
        }
    } else if (!e->dir && onefile_kind(e->name) && !fat_mac_open(fv, rel, onefile_kind(e->name), mi, &f)) {
        e->wrap = onefile_kind(e->name);
        e->size = mi->data_len;
        e->rsrc_size = mi->rsrc_len;
    } else {
        kfree(mi);
        return;
    }
    fat_close(f);
    e->type = mi->type;
    e->creator = mi->creator;
    e->finder_flags = mi->finder_flags;
    e->loc_v = mi->loc_v;
    e->loc_h = mi->loc_h;
    if (mi->finder_flags & 0x4000)                  /* kIsInvisible */
        e->hidden = true;
    kfree(mi);
}

int vfs_stat(const char *path, struct vfs_dirent *out)
{
    struct vfs_volume *v;
    const char *rel;
    int r = vfs_resolve(path, &v, &rel);
    if (r)
        return r;
    if (v->kind == VFS_FAT) {
        struct fat_dirent d;
        r = fat_stat(v->fat, rel, &d);
        if (!r) {
            fat_to_vfs(&d, out);
            fat_mac_info(v->fat, rel, -1, out);
            if (startup_file(v, rel))
                out->hidden = true;
        }
    } else {
        struct hfs_dirent d;
        r = hfs_stat(v->hfs, rel, &d);
        if (!r)
            hfs_to_vfs(&d, out);
    }
    return r;
}

struct list_ctx { int (*cb)(void *, const struct vfs_dirent *); void *ctx; struct vfs_dirent e; };

/* FAT entries are gathered first: their "._" files are read after the
 * listing, and the callback then runs with the volume unlocked. */
struct fat_buf { struct vfs_dirent *e; int n, cap, err; };

static int fat_item(void *ctx, const struct fat_dirent *d)
{
    struct fat_buf *b = ctx;
    if (b->n == b->cap) {
        int cap = b->cap ? b->cap * 2 : 64;
        struct vfs_dirent *e = kmalloc(sizeof *e * (size_t)cap);
        if (!e) {
            b->err = E_NOMEM;
            return 1;
        }
        if (b->n)
            memcpy(e, b->e, sizeof *e * (size_t)b->n);
        kfree(b->e);
        b->e = e;
        b->cap = cap;
    }
    fat_to_vfs(d, &b->e[b->n++]);
    return 0;
}

static int fat_list_mac(struct vfs_volume *v, const char *rel,
                        int (*cb)(void *ctx, const struct vfs_dirent *e), void *ctx)
{
    struct fat_buf b = { 0 };
    int r = fat_list(v->fat, rel, fat_item, &b);
    if (!r)
        r = b.err;
    char *p = kmalloc(600);
    if (!r && !p)
        r = E_NOMEM;
    for (int i = 0; !r && i < b.n; i++) {
        struct vfs_dirent *e = &b.e[i];
        if (e->name[0] == '.' && e->name[1] == '_')
            e->hidden = true;                       /* AppleDouble: part of another item */
        if (e->hidden)
            continue;
        int sidecar = 0;
        for (int j = 0; j < b.n && !sidecar; j++)
            if (b.e[j].name[0] == '.' && b.e[j].name[1] == '_' && !b.e[j].dir &&
                ieq_n(b.e[j].name + 2, e->name, (int)strlen(b.e[j].name + 2)))
                sidecar = 1;
        if (!sidecar && (e->dir || !onefile_kind(e->name)))
            continue;
        ksnprintf(p, 600, "%s/%s", rel, e->name);
        fat_mac_info(v->fat, p, sidecar, e);
    }
    while (*rel == '/')
        rel++;
    for (int i = 0; !r && !*rel && i < b.n; i++)    /* the top of a card */
        if (startup_file(v, b.e[i].name))
            b.e[i].hidden = true;
    for (int i = 0; !r && i < b.n; i++)
        if (cb(ctx, &b.e[i]))
            break;
    kfree(p);
    kfree(b.e);
    return r;
}

static int hfs_item(void *ctx, const struct hfs_dirent *d)
{
    struct list_ctx *c = ctx;
    hfs_to_vfs(d, &c->e);
    return c->cb(c->ctx, &c->e);
}

int vfs_list(const char *path, int (*cb)(void *ctx, const struct vfs_dirent *e), void *ctx)
{
    struct vfs_volume *v;
    const char *rel;
    int r = vfs_resolve(path, &v, &rel);
    if (r)
        return r;
    if (v->kind == VFS_FAT)
        return fat_list_mac(v, rel, cb, ctx);
    struct list_ctx *c = kmalloc(sizeof *c);        /* big: keep it off the stack */
    if (!c)
        return E_NOMEM;
    c->cb = cb;
    c->ctx = ctx;
    r = hfs_list(v->hfs, rel, hfs_item, c);
    kfree(c);
    return r > 0 ? 0 : r;
}

int vfs_mkdir(const char *path)
{
    struct vfs_volume *v;
    const char *rel;
    int r = vfs_resolve(path, &v, &rel);
    return r ? r : v->kind != VFS_FAT ? E_RDONLY : fat_mkdir(v->fat, rel);
}

int vfs_rename(const char *from, const char *to)
{
    struct vfs_volume *v, *w;
    const char *rel, *rel2;
    int r = vfs_resolve(from, &v, &rel);
    if (!r)
        r = vfs_resolve(to, &w, &rel2);
    if (r)
        return r;
    if (v != w)
        return E_XDEV;
    if (v->kind != VFS_FAT)
        return E_RDONLY;
    if (!*rel || !*rel2)
        return E_INVAL;                             /* a volume's root */
    if ((r = fat_rename(v->fat, rel, rel2)))
        return r;
    /* Its AppleDouble file goes with it. One already at the new name
     * belongs to no file (the name was free): it is replaced. */
    char sc[300], sc2[300];
    struct fat_dirent d;
    if (sidecar_path(rel, sc, sizeof sc) && sidecar_path(rel2, sc2, sizeof sc2) && !fat_stat(v->fat, sc, &d)) {
        int s = fat_rename(v->fat, sc, sc2);
        programs_changed++;
        if (s == E_EXIST && !fat_unlink(v->fat, sc2))
            s = fat_rename(v->fat, sc, sc2);
        if (s)
            kprintf("vfs: moved %s but not its AppleDouble file: %s\n", from, vfs_strerror(s));
    }
    return 0;
}

int vfs_unlink(const char *path)
{
    programs_changed++;
    struct vfs_volume *v;
    const char *rel;
    int r = vfs_resolve(path, &v, &rel);
    if (r)
        return r;
    if (v->kind != VFS_FAT)
        return E_RDONLY;
    r = fat_unlink(v->fat, rel);
    char sc[300];
    if (!r && sidecar_path(rel, sc, sizeof sc))
        fat_unlink(v->fat, sc);                     /* its AppleDouble file, if any */
    return r;
}

/* ---- files ---- */
/* On FAT a fork can be part of a file (MacBinary, AppleDouble): the
 * bytes [base, base + len) of it. */
struct vfs_file {
    enum vfs_kind kind;
    struct fat_file *fat;
    struct hfs_file *hfs;
    uint64_t base, len, pos;
    uint8_t *mem;               /* a fork decoded into memory (BinHex), or NULL */
    void *vol;                  /* the volume's fat_vol or hfs_vol */
    struct vfs_file *next, *prev;
};

/* Open files, so that a volume in use is not unmounted. */
static struct vfs_file *open_files;
static spinlock_t open_lock = SPINLOCK_INIT("vfs-open");

static void track(struct vfs_file *f, void *vol)
{
    f->vol = vol;
    spin_lock(&open_lock);
    f->next = open_files;
    f->prev = NULL;
    if (open_files)
        open_files->prev = f;
    open_files = f;
    spin_unlock(&open_lock);
}

static void untrack(struct vfs_file *f)
{
    spin_lock(&open_lock);
    if (f->prev)
        f->prev->next = f->next;
    else
        open_files = f->next;
    if (f->next)
        f->next->prev = f->prev;
    spin_unlock(&open_lock);
}

static bool vol_in_use(void *vol)
{
    bool used = false;
    spin_lock(&open_lock);
    for (struct vfs_file *f = open_files; f && !used; f = f->next)
        used = f->vol == vol;
    spin_unlock(&open_lock);
    return used;
}

/* BinHex forks are decoded whole into memory, their CRCs checked. The
 * last file decoded is kept, both forks, so that its icon, its launch and
 * the program's own reads decode it once: by its path, size and a
 * fingerprint of its first and last bytes, so a changed file is decoded
 * again. */
#define HQX_CACHE_MAX (24u << 20)
static struct {
    char path[300];
    uint64_t size;
    uint16_t print;
    uint8_t *data, *rsrc;
    uint32_t dlen, rlen;
} hqx_cache;
static mutex_t hqx_lock = MUTEX_INIT("vfs-binhex");

static uint16_t hqx_print(struct fat_file *ff, uint64_t size)
{
    uint8_t b[512];
    uint16_t p = 0;
    uint32_t n = (uint32_t)MIN(size, (uint64_t)sizeof b);
    if (!fat_rd(ff, 0, b, n))
        p = mf_crc16(b, (int)n);
    if (size > sizeof b && !fat_rd(ff, size - sizeof b, b, sizeof b))
        p ^= (uint16_t)(mf_crc16(b, sizeof b) * 31u);
    return p;
}

static int decode_fork(struct vfs_file *f, bool rsrc, const char *path, const struct mac_info *mi)
{
    uint64_t size = fat_size(f->fat);
    uint16_t print = hqx_print(f->fat, size);
    int r = 0;
    mutex_lock(&hqx_lock);
    bool hit = hqx_cache.data && hqx_cache.size == size && hqx_cache.print == print && !strcmp(hqx_cache.path, path) &&
               hqx_cache.dlen == mi->data_len && hqx_cache.rlen == mi->rsrc_len;
    if (!hit && mi->data_len + mi->rsrc_len <= HQX_CACHE_MAX && strlen(path) < sizeof hqx_cache.path) {
        kfree(hqx_cache.data);
        kfree(hqx_cache.rsrc);
        hqx_cache.data = kmalloc(mi->data_len ? (size_t)mi->data_len : 1);
        hqx_cache.rsrc = kmalloc(mi->rsrc_len ? (size_t)mi->rsrc_len : 1);
        r = hqx_cache.data && hqx_cache.rsrc ? mf_binhex_forks(fat_rd, f->fat, size, hqx_cache.data, (uint32_t)mi->data_len,
                                                               hqx_cache.rsrc, (uint32_t)mi->rsrc_len)
                                             : E_NOMEM;
        if (r) {
            kfree(hqx_cache.data);
            kfree(hqx_cache.rsrc);
            hqx_cache.data = hqx_cache.rsrc = NULL;
        } else {
            ksnprintf(hqx_cache.path, sizeof hqx_cache.path, "%s", path);
            hqx_cache.size = size;
            hqx_cache.print = print;
            hqx_cache.dlen = (uint32_t)mi->data_len;
            hqx_cache.rlen = (uint32_t)mi->rsrc_len;
            hit = true;
        }
    }
    f->mem = r ? NULL : kmalloc(f->len ? (size_t)f->len : 1);
    if (!r && !f->mem)
        r = E_NOMEM;
    if (!r && hit)
        memcpy(f->mem, rsrc ? hqx_cache.rsrc : hqx_cache.data, (size_t)f->len);
    mutex_unlock(&hqx_lock);
    if (!r && !hit) {                           /* too big to keep: just this fork */
        int got = mf_binhex_fork(fat_rd, f->fat, size, rsrc, f->mem, (uint32_t)f->len);
        r = got < 0 ? got : 0;
    }
    fat_close(f->fat);
    f->fat = NULL;
    f->base = 0;
    if (r) {
        kfree(f->mem);
        f->mem = NULL;
        return r == E_NOMEM ? r : E_BADFS;
    }
    return 0;
}

struct vfs_file *vfs_open(const char *path, enum vfs_fork fork, int *err)
{
    struct vfs_volume *v;
    const char *rel;
    int r = vfs_resolve(path, &v, &rel);
    struct vfs_file *f = NULL;
    if (!r) {
        f = kzalloc(sizeof *f);
        if (!f)
            r = E_NOMEM;
    }
    if (!r) {
        f->kind = v->kind;
        if (v->kind == VFS_FAT) {
            struct mac_info mi;
            memset(&mi, 0, sizeof mi);
            if (fork == VFS_RSRC) {
                /* the resource fork: from "._name", else from a MacBinary or AppleSingle file */
                r = fat_mac_open(v->fat, rel, VFS_APPLEDOUBLE, &mi, &f->fat);
                if (r && onefile_kind(rel))
                    r = fat_mac_open(v->fat, rel, onefile_kind(rel), &mi, &f->fat);
                if (r)
                    r = E_NOENT;
                f->base = mi.rsrc_off;
                f->len = mi.rsrc_len;
                if (!r && mi.binhex)
                    r = decode_fork(f, true, path, &mi);
            } else if (onefile_kind(rel) && !fat_mac_open(v->fat, rel, onefile_kind(rel), &mi, &f->fat)) {
                f->base = mi.data_off;
                f->len = mi.data_len;
                if (mi.binhex)
                    r = decode_fork(f, false, path, &mi);
            } else {
                f->fat = fat_open(v->fat, rel, FAT_O_READ, &r);
                if (f->fat)
                    f->len = fat_size(f->fat);
            }
        } else {
            f->hfs = hfs_open(v->hfs, rel, fork == VFS_RSRC ? HFS_RSRC : HFS_DATA, &r);
        }
        if (r) {
            if (f->fat)
                fat_close(f->fat);
            kfree(f->mem);
            kfree(f);
            f = NULL;
        } else {
            track(f, v->kind == VFS_FAT ? (void *)v->fat : (void *)v->hfs);
        }
    }
    if (err)
        *err = r;
    return f;
}

struct vfs_file *vfs_open_random(const char *path, uint32_t size, bool make, int *err)
{
    struct vfs_volume *v;
    const char *rel;
    struct vfs_file *f = NULL;
    int r = vfs_resolve(path, &v, &rel);
    if (!r && v->kind != VFS_FAT)
        r = E_RDONLY;
    if (!r && !(f = kzalloc(sizeof *f)))
        r = E_NOMEM;
    if (!r) {
        f->kind = VFS_FAT;
        f->fat = fat_open(v->fat, rel, FAT_O_READ | FAT_O_WRITE | (make ? FAT_O_CREATE : 0), &r);
        if (f->fat && fat_size(f->fat) != size && (!make || fat_size(f->fat)))
            r = make ? E_EXIST : E_RANGE;       /* someone else's: it is left alone */
        if (f->fat && !r)
            r = fat_reserve(f->fat, size);
        f->len = size;
        if (r) {
            if (f->fat)
                fat_close(f->fat);
            kfree(f);
            f = NULL;
        } else {
            track(f, v->fat);
        }
    }
    if (err)
        *err = r;
    return f;
}

int vfs_write(struct vfs_file *f, const void *buf, uint32_t n)
{
    if (f->kind != VFS_FAT || f->mem || f->base)
        return E_RDONLY;
    int r = fat_seek(f->fat, (uint32_t)f->pos);
    if (r < 0)
        return r;
    r = fat_write(f->fat, buf, n);
    if (r > 0)
        f->pos += (uint32_t)r;
    return r;
}

int vfs_read(struct vfs_file *f, void *buf, uint32_t n)
{
    if (f->kind != VFS_FAT)
        return hfs_read(f->hfs, buf, n);
    if (f->pos >= f->len)
        return 0;
    n = (uint32_t)MIN((uint64_t)n, f->len - f->pos);
    if (f->mem) {
        memcpy(buf, f->mem + f->pos, n);
        f->pos += n;
        return (int)n;
    }
    int r = fat_seek(f->fat, (uint32_t)(f->base + f->pos));
    if (r < 0)
        return r;
    r = fat_read(f->fat, buf, n);
    if (r > 0)
        f->pos += (uint32_t)r;
    return r;
}

int vfs_seek(struct vfs_file *f, uint64_t pos)
{
    if (f->kind != VFS_FAT)
        return hfs_seek(f->hfs, pos);
    if (pos > f->len)
        return E_INVAL;
    f->pos = pos;
    return 0;
}

uint64_t vfs_size(struct vfs_file *f) { return f->kind == VFS_FAT ? f->len : hfs_size(f->hfs); }

static void drop_orphan(void *vol);

void vfs_close(struct vfs_file *f)
{
    untrack(f);
    if (f->kind != VFS_FAT)
        hfs_close(f->hfs);
    else if (f->fat)
        fat_close(f->fat);
    kfree(f->mem);
    void *vol = f->vol;
    kfree(f);
    drop_orphan(vol);
}

int vfs_read_file(const char *path, void **buf, uint32_t *len, uint32_t max)
{
    int r;
    struct vfs_file *f = vfs_open(path, VFS_DATA, &r);
    if (!f)
        return r;
    uint32_t n = (uint32_t)MIN(vfs_size(f), (uint64_t)max);
    uint8_t *b = kmalloc(n + 1);
    if (!b) {
        vfs_close(f);
        return E_NOMEM;
    }
    r = n ? vfs_read(f, b, n) : 0;
    vfs_close(f);
    if (r != (int)n) {
        kfree(b);
        return r < 0 ? r : E_IO;
    }
    b[n] = 0;
    *buf = b;
    if (len)
        *len = n;
    return 0;
}

int vfs_write_file(const char *path, const void *buf, uint32_t len)
{
    const char *name = path, *end = path;
    for (; *end; end++)
        if (*end == '/')
            name = end + 1;
    if ((name[0] == '.' && name[1] == '_') || (end - name > 4 && !strcmp(end - 4, ".bin")))
        programs_changed++;                         /* the Mac parts of a file, or a MacBinary one */
    struct vfs_volume *v;
    const char *rel;
    int r = vfs_resolve(path, &v, &rel);
    if (r)
        return r;
    if (v->kind != VFS_FAT)
        return E_RDONLY;
    struct fat_file *f = fat_open(v->fat, rel, FAT_O_WRITE | FAT_O_CREATE | FAT_O_TRUNC, &r);
    if (!f)
        return r;
    r = len ? fat_write(f, buf, len) : 0;
    fat_close(f);
    return r == (int)len ? 0 : (r < 0 ? r : E_NOSPC);
}

/* ---- Mac parts of FAT files, for the File Manager ---- */
/* Write `rel`'s "._" file: Finder info and a resource fork of `rlen`
 * bytes; with nothing to keep, remove it. */
static int put_sidecar(struct vfs_volume *v, const char *rel, uint32_t type, uint32_t creator, uint16_t flags,
                       int16_t loc_v, int16_t loc_h, const void *rsrc, uint32_t rlen)
{
    size_t n = strlen(rel) + 3;
    char *sc = kmalloc(n);
    if (!sc)
        return E_NOMEM;
    int r = E_INVAL;
    if (type == 0x4150504c)                         /* 'APPL' */
        programs_changed++;
    if (sidecar_path(rel, sc, (int)n)) {
        if (!type && !creator && !flags && !loc_v && !loc_h && !rlen) {
            struct fat_dirent fd;
            r = fat_stat(v->fat, sc, &fd) ? 0 : fat_unlink(v->fat, sc);
        } else {
            uint8_t h[MF_AD_HEADER];
            mf_appledouble_header(h, type, creator, flags, loc_v, loc_h, rlen);
            struct fat_file *f = fat_open(v->fat, sc, FAT_O_WRITE | FAT_O_CREATE | FAT_O_TRUNC, &r);
            if (f) {
                r = fat_write(f, h, sizeof h);
                r = r == (int)sizeof h ? 0 : (r < 0 ? r : E_NOSPC);
                if (!r && rlen) {
                    r = fat_write(f, rsrc, rlen);
                    r = r == (int)rlen ? 0 : (r < 0 ? r : E_NOSPC);
                }
                fat_close(f);
            }
        }
    }
    kfree(sc);
    return r;
}

/* A FAT file that can take new Mac parts: plain or with a "._" file. */
static int mac_writable(const char *path, struct vfs_volume **v, const char **rel, struct vfs_dirent *d)
{
    int r = vfs_resolve(path, v, rel);
    if (r)
        return r;
    if ((*v)->kind != VFS_FAT || !(*v)->writable)
        return E_RDONLY;
    if ((r = vfs_stat(path, d)))
        return r;
    if (d->dir)
        return E_ISDIR;
    return d->wrap == VFS_MACBINARY || d->wrap == VFS_APPLESINGLE || d->wrap == VFS_BINHEX ? E_RDONLY : 0;    /* would need repacking */
}

int vfs_write_fork(const char *path, enum vfs_fork fork, const void *buf, uint32_t len)
{
    struct vfs_volume *v;
    const char *rel;
    struct vfs_dirent d;
    int r = mac_writable(path, &v, &rel, &d);
    if (r)
        return r;
    if (fork == VFS_DATA)
        return vfs_write_file(path, buf, len);
    return put_sidecar(v, rel, d.type, d.creator, d.finder_flags, d.loc_v, d.loc_h, buf, len);
}

int vfs_set_finder_info(const char *path, uint32_t type, uint32_t creator, uint16_t flags)
{
    struct vfs_volume *v;
    const char *rel;
    struct vfs_dirent d;
    int r = mac_writable(path, &v, &rel, &d);
    if (r == E_ISDIR && *base_name(rel)) {          /* a folder keeps its flags in a "._" file too */
        type = creator = 0;
        r = 0;
    }
    if (r)
        return r;
    if (d.type == type && d.creator == creator && d.finder_flags == flags)
        return 0;
    void *rsrc = NULL;
    uint32_t rlen = 0;
    if (d.rsrc_size) {                              /* the resource fork stays */
        if (d.rsrc_size > 0x7fffffff)
            return E_RANGE;
        rlen = (uint32_t)d.rsrc_size;
        rsrc = kmalloc(rlen);
        if (!rsrc)
            return E_NOMEM;
        struct vfs_file *f = vfs_open(path, VFS_RSRC, &r);
        if (f) {
            r = vfs_read(f, rsrc, rlen) == (int)rlen ? 0 : E_IO;
            vfs_close(f);
        }
    }
    if (!r)
        r = put_sidecar(v, rel, type, creator, flags, d.loc_v, d.loc_h, rsrc, rlen);
    kfree(rsrc);
    return r;
}

/* ---- copying ---- */
#define COPY_CHUNK (64u * 1024)
#define COPY_DEPTH 32
#define FAT_MAX_FILE 0xffffffffull

struct copy {
    struct fat_vol *fv;
    uint8_t *buf;
    uint64_t done, total;
    vfs_progress progress;
    void *ctx;
};

/* `dir` + "/" + `name`, kmalloc'd. */
static char *join(const char *dir, const char *name)
{
    size_t a = strlen(dir), b = strlen(name);
    char *p = kmalloc(a + b + 2);
    if (p) {
        memcpy(p, dir, a);
        p[a] = '/';
        memcpy(p + a + 1, name, b + 1);
    }
    return p;
}

/* A name FAT can hold for item `d`: a MacBinary or AppleSingle file
 * loses its ".bin" or ".as" (it is unpacked), characters FAT refuses
 * become "_". */
static void fat_name_for(const struct vfs_dirent *d, char *out, int cap)
{
    int n = (int)strlen(d->name);
    if (d->wrap == VFS_MACBINARY && n > 4 && ieq_n(d->name + n - 4, ".bin", 4))
        n -= 4;
    if (d->wrap == VFS_APPLESINGLE && n > 3 && ieq_n(d->name + n - 3, ".as", 3))
        n -= 3;
    if (d->wrap == VFS_BINHEX && n > 4 && ieq_n(d->name + n - 4, ".hqx", 4))
        n -= 4;
    if (n > cap - 1)
        n = cap - 1;
    for (int i = 0; i < n; i++) {
        char c = d->name[i];
        bool bad = (unsigned char)c < 0x20;
        for (const char *b = "/\\:*?\"<>|"; *b; b++)
            bad |= c == *b;
        out[i] = bad ? '_' : c;
    }
    out[n] = 0;
    for (int i = n - 1; i >= 0 && (out[i] == '.' || out[i] == ' '); i--)
        out[i] = '_';                           /* Windows drops these */
    if (out[0] == '.' && out[1] == '_')
        out[0] = '_';                           /* it would be taken for a "._" file */
    if (!n) {
        out[0] = '_';
        out[1] = 0;
    }
}

/* Has the item Mac parts that need a "._" file? */
static bool needs_sidecar(const struct vfs_dirent *d)
{
    return d->finder_flags || d->loc_v || d->loc_h || (!d->dir && (d->rsrc_size || d->type || d->creator));
}

/* A folder's items, read before copying (vfs_list's callback must not
 * use the volume). */
struct kids { struct vfs_dirent *e; int n, cap, err; };

static int kids_add(void *ctx, const struct vfs_dirent *e)
{
    struct kids *k = ctx;
    if (k->n == k->cap) {
        int nc = k->cap ? k->cap * 2 : 16;
        struct vfs_dirent *t = kmalloc(sizeof *t * (size_t)nc);
        if (!t) {
            k->err = E_NOMEM;
            return 1;
        }
        if (k->n)
            memcpy(t, k->e, sizeof *t * (size_t)k->n);
        kfree(k->e);
        k->e = t;
        k->cap = nc;
    }
    k->e[k->n++] = *e;
    return 0;
}

static int list_kids(const char *path, struct kids *k)
{
    *k = (struct kids){ 0 };
    int r = vfs_list(path, kids_add, k);
    if (!r)
        r = k->err;
    if (r) {
        kfree(k->e);
        k->e = NULL;
    }
    return r;
}

/* What a copy of `path` needs on a volume with `clus`-byte clusters. */
static int measure(const char *path, const struct vfs_dirent *d, uint32_t clus, uint64_t *need, uint64_t *bytes,
                   int depth)
{
    if (depth > COPY_DEPTH)
        return E_RANGE;
    uint64_t side = needs_sidecar(d) ? MF_AD_HEADER + (d->dir ? 0 : d->rsrc_size) : 0;
    if (!d->dir && (d->size > FAT_MAX_FILE || side > FAT_MAX_FILE))
        return E_RANGE;
    *need += (d->dir ? clus : (d->size + clus - 1) / clus * clus) + (side + clus - 1) / clus * clus;
    if (!d->dir) {
        *bytes += d->size + d->rsrc_size;
        return 0;
    }
    struct kids k;
    int r = list_kids(path, &k);
    for (int i = 0; !r && i < k.n; i++) {
        char *p = join(path, k.e[i].name);
        r = p ? measure(p, &k.e[i], clus, need, bytes, depth + 1) : E_NOMEM;
        kfree(p);
    }
    kfree(k.e);
    return r;
}

static int copy_fork(struct copy *c, const char *src, enum vfs_fork fork, struct fat_file *dst)
{
    int r;
    struct vfs_file *f = vfs_open(src, fork, &r);
    if (!f)
        return r;
    for (;;) {
        int n = vfs_read(f, c->buf, COPY_CHUNK);
        if (n <= 0) {
            r = n;
            break;
        }
        int w = fat_write(dst, c->buf, (uint32_t)n);
        if (w != n) {
            r = w < 0 ? w : E_NOSPC;
            break;
        }
        c->done += (uint32_t)n;
        if (c->progress && !c->progress(c->ctx, c->done, c->total)) {
            r = E_CANCELED;
            break;
        }
    }
    vfs_close(f);
    return r;
}

/* `drel`'s "._" file: the Finder info and resource fork of `src`. */
static int write_sidecar(struct copy *c, const char *src, const struct vfs_dirent *d, const char *drel)
{
    size_t n = strlen(drel) + 3;
    char *sc = kmalloc(n);
    if (!sc)
        return E_NOMEM;
    int r = E_INVAL;
    if (sidecar_path(drel, sc, (int)n)) {
        uint8_t h[MF_AD_HEADER];
        uint32_t rl = d->dir ? 0 : (uint32_t)d->rsrc_size;
        mf_appledouble_header(h, d->dir ? 0 : d->type, d->dir ? 0 : d->creator, d->finder_flags, d->loc_v,
                              d->loc_h, rl);
        struct fat_file *f = fat_open(c->fv, sc, FAT_O_WRITE | FAT_O_CREATE | FAT_O_TRUNC, &r);
        if (f) {
            r = fat_write(f, h, sizeof h);
            r = r == (int)sizeof h ? 0 : (r < 0 ? r : E_NOSPC);
            if (!r && rl)
                r = copy_fork(c, src, VFS_RSRC, f);
            fat_close(f);
        }
    }
    kfree(sc);
    return r;
}

/* A free name in FAT folder `dir` for `name`: itself, else "name 2"... */
static char *free_name(struct fat_vol *fv, const char *dir, const char *name)
{
    struct fat_dirent fd;
    char alt[FAT_MAX_NAME];
    char *p = join(dir, name);
    for (int i = 2; p && !fat_stat(fv, p, &fd) && i < 1000; i++) {
        kfree(p);
        ksnprintf(alt, sizeof alt, "%s %d", name, i);
        p = join(dir, alt);
    }
    return p;
}

static int copy_item(struct copy *c, const char *src, const struct vfs_dirent *d, const char *drel, int depth)
{
    int r;
    if (depth > COPY_DEPTH)
        return E_RANGE;
    if (d->dir) {
        if ((r = fat_mkdir(c->fv, drel)))
            return r;
        if (needs_sidecar(d) && (r = write_sidecar(c, src, d, drel)))
            return r;
        struct kids k;
        if ((r = list_kids(src, &k)))
            return r;
        char name[FAT_MAX_NAME];
        for (int i = 0; !r && i < k.n; i++) {
            fat_name_for(&k.e[i], name, sizeof name);
            char *s = join(src, k.e[i].name), *t = free_name(c->fv, drel, name);
            r = s && t ? copy_item(c, s, &k.e[i], t, depth + 1) : E_NOMEM;
            kfree(s);
            kfree(t);
        }
        kfree(k.e);
        return r;
    }
    struct fat_file *f = fat_open(c->fv, drel, FAT_O_WRITE | FAT_O_CREATE | FAT_O_TRUNC, &r);
    if (!f)
        return r;
    r = copy_fork(c, src, VFS_DATA, f);
    fat_close(f);
    if (!r && needs_sidecar(d))
        r = write_sidecar(c, src, d, drel);
    return r;
}

/* Remove a FAT file or folder and all inside it (a failed copy). */
static int names_add(void *ctx, const struct fat_dirent *e)
{
    struct kids *k = ctx;
    struct vfs_dirent v = { 0 };
    ksnprintf(v.name, sizeof v.name, "%s", e->name);
    return kids_add(k, &v);
}

static int remove_tree(struct fat_vol *fv, const char *rel, int depth)
{
    struct fat_dirent d;
    int r = fat_stat(fv, rel, &d);
    if (r)
        return r;
    if (depth > 64)
        return E_RANGE;
    int first = 0;
    if (d.attr & FAT_ATTR_DIR) {
        struct kids k = { 0 };
        first = fat_list(fv, rel, names_add, &k);
        if (!first)
            first = k.err;
        for (int i = 0; i < k.n; i++) {
            char *p = join(rel, k.e[i].name);
            r = p ? remove_tree(fv, p, depth + 1) : E_NOMEM;
            if (r && !first)
                first = r;
            kfree(p);
        }
        kfree(k.e);
    }
    r = fat_unlink(fv, rel);
    return first ? first : r;
}

int vfs_delete(const char *path)
{
    struct vfs_volume *v;
    const char *rel;
    int r = vfs_resolve(path, &v, &rel);
    if (r)
        return r;
    if (v->kind != VFS_FAT)
        return E_RDONLY;
    if (!*rel || (rel[0] == '/' && !rel[1]))
        return E_INVAL;                             /* the volume itself */
    struct fat_dirent d;
    if ((r = fat_stat(v->fat, rel, &d)))
        return r;
    r = remove_tree(v->fat, rel, 0);
    size_t n = strlen(rel) + 3;
    char *sc = kmalloc(n);
    if (sc && sidecar_path(rel, sc, (int)n))
        fat_unlink(v->fat, sc);                     /* its "._" file, if any */
    kfree(sc);
    return r;
}

int vfs_copy(const char *from, const char *to_dir, const char *as, char *made, int made_cap, vfs_progress progress,
             void *ctx)
{
    programs_changed++;
    struct vfs_volume *sv, *dv;
    const char *srel, *drel;
    int r = vfs_resolve(from, &sv, &srel);
    if (!r)
        r = vfs_resolve(to_dir, &dv, &drel);
    if (r)
        return r;
    if (dv->kind != VFS_FAT || !fat_writable(dv->fat))
        return E_RDONLY;
    if (!*srel)
        return E_INVAL;                             /* a whole volume */
    struct vfs_dirent d;
    struct fat_dirent dd;
    if ((r = vfs_stat(from, &d)) || (r = fat_stat(dv->fat, drel, &dd)))
        return r;
    if (!(dd.attr & FAT_ATTR_DIR))
        return E_NOTDIR;
    /* not into itself, or a folder inside it */
    size_t sl = strlen(srel);
    if (sv == dv && ieq_n(drel, srel, (int)sl) && (drel[sl] == 0 || drel[sl] == '/'))
        return E_INVAL;
    char name[FAT_MAX_NAME];
    if (as)
        ksnprintf(name, sizeof name, "%s", as);     /* FAT refuses a name it can't hold */
    else
        fat_name_for(&d, name, sizeof name);
    char *dst = join(drel, name);
    if (!dst)
        return E_NOMEM;
    struct copy c = { dv->fat, NULL, 0, 0, progress, ctx };
    uint64_t need = 0;
    if (!fat_stat(dv->fat, dst, &dd))
        r = E_EXIST;
    else if (!(r = measure(from, &d, fat_cluster_bytes(dv->fat), &need, &c.total, 0))) {
        int64_t free = fat_free_bytes(dv->fat);
        if (free >= 0 && need > (uint64_t)free)
            r = E_NOSPC;
        else if (!(c.buf = kmalloc(COPY_CHUNK)))
            r = E_NOMEM;
    }
    if (!r) {
        r = copy_item(&c, from, &d, dst, 0);
        if (r) {
            remove_tree(dv->fat, dst, 0);
            size_t n = strlen(dst) + 3;
            char *sc = kmalloc(n);
            if (sc && sidecar_path(dst, sc, (int)n))
                fat_unlink(dv->fat, sc);
            kfree(sc);
        }
    }
    kfree(c.buf);
    kfree(dst);
    if ((!r || r == E_EXIST) && made)      /* E_EXIST: the item in the way */
        ksnprintf(made, (size_t)made_cap, "%s/%s", to_dir, name);
    return r;
}

/* ---- disk images ---- */
struct image_dev {
    struct blockdev bd;
    struct vfs_file *f;
    uint64_t data_off;              /* DiskCopy 4.2: the data follows an 84-byte header */
};

static int image_read(struct blockdev *d, uint64_t lba, uint32_t count, void *buf)
{
    struct image_dev *m = d->priv;
    uint32_t n = count * BLOCK_SIZE;
    if (vfs_seek(m->f, m->data_off + lba * BLOCK_SIZE))
        return E_IO;
    return vfs_read(m->f, buf, n) == (int)n ? 0 : E_IO;
}

static int image_write(struct blockdev *d, uint64_t lba, uint32_t count, const void *buf)
{
    (void)d; (void)lba; (void)count; (void)buf;
    return E_RDONLY;
}

static int part_reader(void *ctx, uint64_t lba, uint32_t count, void *buf)
{
    return blk_read(ctx, lba, count, buf);
}

static uint32_t rd_be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

int vfs_mount_image(const char *path)
{
    for (int i = 0; i < nvols; i++)
        if (vols[i].image[0] && ieq_n(path, vols[i].image, (int)strlen(path)))
            return i;
    int r;
    struct vfs_file *f = vfs_open(path, VFS_DATA, &r);
    if (!f)
        return r;
    struct image_dev *m = kzalloc(sizeof *m);
    uint8_t *hdr = kmalloc(1536);
    if (!m || !hdr) {
        kfree(m);
        kfree(hdr);
        vfs_close(f);
        return E_NOMEM;
    }
    uint64_t size = vfs_size(f);
    m->f = f;
    /* DiskCopy 4.2: name (Pascal string, 64 bytes), data size, tag size,
     * checksums, format bytes, then 0x0100; the data follows at 84. */
    r = vfs_read(f, hdr, (uint32_t)MIN(size, 1536u));
    uint64_t data = size;
    if (r >= 84 && hdr[0] < 64 && hdr[82] == 0x01 && hdr[83] == 0x00 &&
        84 + (uint64_t)rd_be32(hdr + 64) + rd_be32(hdr + 68) == size && rd_be32(hdr + 64) % BLOCK_SIZE == 0) {
        m->data_off = 84;
        data = rd_be32(hdr + 64);
    }
    kfree(hdr);
    ksnprintf(m->bd.name, sizeof m->bd.name, "img%d", nvols);
    m->bd.nblocks = data / BLOCK_SIZE;
    m->bd.read = image_read;
    m->bd.write = image_write;
    m->bd.priv = m;
    /* the whole image as a volume, else the HFS partitions of its map */
    int first = vfs_mount_hfs(&m->bd, path);
    bool parts = false;
    if (first < 0 && first != E_NOMEM && first != E_NOSPC) {
        first = E_BADFS;
        struct part_table *t = kmalloc(sizeof *t);
        if (!t) {
            vfs_close(f);
            kfree(m);
            return E_NOMEM;
        }
        partition_scan(part_reader, &m->bd, m->bd.nblocks, t);
        for (int i = 0; i < t->n; i++) {
            if (t->p[i].fs != FS_HFS && t->p[i].fs != FS_HFSPLUS)
                continue;
            char name[16];
            ksnprintf(name, sizeof name, "img%dp%d", nvols, i + 1);
            struct blockdev *pd = blockdev_partition(&m->bd, name, t->p[i].first, t->p[i].count);
            parts |= pd != NULL;
            int v = pd ? vfs_mount_hfs(pd, path) : E_NOMEM;
            if (v >= 0 && first < 0)
                first = v;
        }
        kfree(t);
    }
    if (first < 0) {
        kprintf("vfs: %s: no HFS volume found (%s)\n", path, vfs_strerror(first));
        if (!parts) {               /* else a registered partition device still points to it */
            bcache_forget(&m->bd);
            vfs_close(f);
            kfree(m);
        }
    }
    return first;
}

/* ---- unmounting ---- */
struct blockdev *vfs_volume_disk(struct vfs_volume *v) { return blockdev_root(v->dev); }

static void image_free(struct blockdev *disk)
{
    struct image_dev *m = disk->priv;
    vfs_close(m->f);
    kfree(m);
}

/* Volumes taken out of the table by a forced unmount while files were still
 * open on them: freed when the last of those files is closed. */
struct orphan { void *vol; enum vfs_kind kind; struct blockdev *dev; };
static struct orphan orphans[16];
static int norphans;

static bool disk_has_orphans(struct blockdev *disk)
{
    bool any = false;
    spin_lock(&open_lock);
    for (int i = 0; i < norphans && !any; i++)
        any = blockdev_root(orphans[i].dev) == disk;
    spin_unlock(&open_lock);
    return any;
}

static void drop_orphan(void *vol)
{
    struct orphan o;
    bool found = false;
    if (!vol)
        return;
    spin_lock(&open_lock);
    for (int i = 0; i < norphans; i++) {
        if (orphans[i].vol != vol)
            continue;
        bool used = false;
        for (struct vfs_file *f = open_files; f && !used; f = f->next)
            used = f->vol == vol;
        if (!used) {
            o = orphans[i];
            orphans[i] = orphans[--norphans];
            found = true;
        }
        break;
    }
    spin_unlock(&open_lock);
    if (!found)
        return;
    if (o.kind == VFS_FAT)
        fat_unmount(o.vol);
    else
        hfs_unmount(o.vol);
    struct blockdev *disk = blockdev_root(o.dev);
    if (o.dev != disk)
        kfree(o.dev);                           /* its partition device */
    if (disk->read == image_read && !disk_has_orphans(disk))
        image_free(disk);
}

int vfs_unmount_disk(struct blockdev *disk, bool force)
{
    if (nvols && vfs_volume_disk(&vols[0]) == disk)
        return E_BUSY;                          /* the boot volume stays */
    /* Disk images whose files are on this disk go first: they hold files
     * open on it. */
    for (int i = 0; i < nvols; i++) {
        struct vfs_volume *host;
        const char *rel;
        if (!vols[i].image[0] || vfs_resolve(vols[i].image, &host, &rel) || vfs_volume_disk(host) != disk)
            continue;
        int r = vfs_unmount_disk(vfs_volume_disk(&vols[i]), force);
        if (r < 0)
            return r;
        i = -1;                                 /* the table changed */
    }
    bool busy = false;
    for (int i = 0; i < nvols; i++)
        if (vfs_volume_disk(&vols[i]) == disk)
            busy |= vol_in_use(vols[i].kind == VFS_FAT ? (void *)vols[i].fat : (void *)vols[i].hfs);
    if (busy && !force)
        return E_BUSY;

    int n = 0;
    bool overflow = false;
    mutex_lock(&table_lock);
    for (int i = 0; i < nvols;) {
        struct vfs_volume *v = &vols[i];
        if (vfs_volume_disk(v) != disk) {
            i++;
            continue;
        }
        kprintf("vfs: /%s unmounted%s\n", v->name, busy ? " (files were still open on it)" : "");
        void *vol = v->kind == VFS_FAT ? (void *)v->fat : (void *)v->hfs;
        bool kept = false;
        if (busy && vol_in_use(vol)) {          /* the open files still point to it */
            spin_lock(&open_lock);
            if (norphans < (int)(sizeof orphans / sizeof orphans[0])) {
                orphans[norphans++] = (struct orphan){ vol, v->kind, v->dev };
                kept = true;
            }
            spin_unlock(&open_lock);
            if (!kept) {
                vol = NULL;                     /* no room to track it: left as it was */
                overflow = true;
            }
        }
        if (vol && !kept) {
            if (v->kind == VFS_FAT)
                fat_unmount(v->fat);
            else
                hfs_unmount(v->hfs);
        }
        for (int k = i; k + 1 < nvols; k++)
            vols[k] = vols[k + 1];
        nvols--;
        n++;
    }
    generation++;
    mutex_unlock(&table_lock);

    /* Its partition devices, unless open files still point to them. */
    for (int i = 0; i < blockdev_count();) {
        struct blockdev *p = blockdev_get(i);
        if (p && p->parent == disk) {
            blockdev_unregister(p);
            bool held = overflow;               /* untracked: leave it, as before */
            if (busy && !held) {                /* held only if an open file's volume is on it */
                spin_lock(&open_lock);
                for (int k = 0; k < norphans && !held; k++)
                    held = orphans[k].dev == p;
                spin_unlock(&open_lock);
            }
            if (!held)
                kfree(p);
        } else {
            i++;
        }
    }
    bcache_forget(disk);
    if (disk->read == image_read && !overflow && !disk_has_orphans(disk))
        image_free(disk);
    return n;
}

const char *vfs_strerror(int err)
{
    switch (err) {
    case 0:          return "no error";
    case E_NOENT:    return "not found";
    case E_IO:       return "I/O error";
    case E_RDONLY:   return "volume is read-only";
    case E_NOSPC:    return "disk full";
    case E_EXIST:    return "already exists";
    case E_NOTDIR:   return "not a folder";
    case E_ISDIR:    return "is a folder";
    case E_NOTEMPTY: return "folder not empty";
    case E_INVAL:    return "invalid name";
    case E_NOMEM:    return "out of memory";
    case E_BADFS:    return "not a volume Ninefold can read";
    case E_TIMEOUT:  return "timed out";
    case E_NOMEDIUM: return "no card";
    case E_RANGE:    return "too big for FAT32";
    case E_XDEV:     return "on another volume";
    case E_CANCELED: return "stopped";
    case E_BUSY:     return "in use";
    case E_NODEV:    return "disk removed";
    default:         return "error";
    }
}
