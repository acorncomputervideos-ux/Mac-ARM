/* Volume table and path resolution on top of the FAT32 and HFS drivers. */
#include "vfs.h"
#include "partition.h"
#include "heap.h"
#include "kprintf.h"

static struct vfs_volume vols[VFS_MAX_VOLUMES];
static int nvols;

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
    struct vfs_volume *v = &vols[nvols];
    memset(v, 0, sizeof *v);
    set_name(v, fat_label(fv), dev->name);
    v->kind = VFS_FAT;
    v->fat = fv;
    v->dev = dev;
    struct fat_dirent d;
    v->writable = fat_stat(fv, "ninefold/allow-writes", &d) == 0 && !(d.attr & FAT_ATTR_DIR);
    fat_set_writable(fv, v->writable);
    int64_t fb = fat_free_bytes(fv);
    kprintf("vfs: /%s on %s: FAT32, %lu MB, %ld MB free, %u-byte clusters, %s\n", v->name,
            dev->name, fat_total_bytes(fv) >> 20, fb < 0 ? -1L : (long)(fb >> 20),
            fat_cluster_bytes(fv),
            v->writable ? "read-write (ninefold/allow-writes found)" : "read-only");
    return nvols++;
}

int vfs_mount_hfs(struct blockdev *dev, const char *image)
{
    if (nvols >= VFS_MAX_VOLUMES)
        return E_NOSPC;
    struct hfs_vol *hv;
    int r = hfs_mount(dev, &hv);
    if (r)
        return r;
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
    return nvols++;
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
    e->size = d->data_size;
    e->rsrc_size = d->rsrc_size;
    e->type = d->type;
    e->creator = d->creator;
    mac_date(d->modified, e);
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
        if (!r)
            fat_to_vfs(&d, out);
    } else {
        struct hfs_dirent d;
        r = hfs_stat(v->hfs, rel, &d);
        if (!r)
            hfs_to_vfs(&d, out);
    }
    return r;
}

struct list_ctx { int (*cb)(void *, const struct vfs_dirent *); void *ctx; struct vfs_dirent e; };

static int fat_item(void *ctx, const struct fat_dirent *d)
{
    struct list_ctx *c = ctx;
    fat_to_vfs(d, &c->e);
    return c->cb(c->ctx, &c->e);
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
    struct list_ctx *c = kmalloc(sizeof *c);        /* big: keep it off the stack */
    if (!c)
        return E_NOMEM;
    c->cb = cb;
    c->ctx = ctx;
    r = v->kind == VFS_FAT ? fat_list(v->fat, rel, fat_item, c) : hfs_list(v->hfs, rel, hfs_item, c);
    kfree(c);
    return r;
}

int vfs_mkdir(const char *path)
{
    struct vfs_volume *v;
    const char *rel;
    int r = vfs_resolve(path, &v, &rel);
    return r ? r : v->kind != VFS_FAT ? E_RDONLY : fat_mkdir(v->fat, rel);
}

int vfs_unlink(const char *path)
{
    struct vfs_volume *v;
    const char *rel;
    int r = vfs_resolve(path, &v, &rel);
    return r ? r : v->kind != VFS_FAT ? E_RDONLY : fat_unlink(v->fat, rel);
}

/* ---- files ---- */
struct vfs_file {
    enum vfs_kind kind;
    struct fat_file *fat;
    struct hfs_file *hfs;
};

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
            if (fork == VFS_RSRC)
                r = E_NOENT;            /* resource forks on FAT come with AppleDouble files (7b) */
            else
                f->fat = fat_open(v->fat, rel, FAT_O_READ, &r);
        } else {
            f->hfs = hfs_open(v->hfs, rel, fork == VFS_RSRC ? HFS_RSRC : HFS_DATA, &r);
        }
        if (r) {
            kfree(f);
            f = NULL;
        }
    }
    if (err)
        *err = r;
    return f;
}

int vfs_read(struct vfs_file *f, void *buf, uint32_t n)
{
    return f->kind == VFS_FAT ? fat_read(f->fat, buf, n) : hfs_read(f->hfs, buf, n);
}

int vfs_seek(struct vfs_file *f, uint64_t pos)
{
    if (f->kind == VFS_FAT)
        return pos > 0xffffffffu ? E_INVAL : fat_seek(f->fat, (uint32_t)pos);
    return hfs_seek(f->hfs, pos);
}

uint64_t vfs_size(struct vfs_file *f) { return f->kind == VFS_FAT ? fat_size(f->fat) : hfs_size(f->hfs); }

void vfs_close(struct vfs_file *f)
{
    if (f->kind == VFS_FAT)
        fat_close(f->fat);
    else
        hfs_close(f->hfs);
    kfree(f);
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
    if (first == E_BADFS) {
        struct part_table *t = kmalloc(sizeof *t);
        if (!t)
            return E_NOMEM;
        partition_scan(part_reader, &m->bd, m->bd.nblocks, t);
        for (int i = 0; i < t->n; i++) {
            if (t->p[i].fs != FS_HFS && t->p[i].fs != FS_HFSPLUS)
                continue;
            char name[16];
            ksnprintf(name, sizeof name, "img%dp%d", nvols, i + 1);
            struct blockdev *pd = blockdev_partition(&m->bd, name, t->p[i].first, t->p[i].count);
            int v = pd ? vfs_mount_hfs(pd, path) : E_NOMEM;
            if (v >= 0 && first < 0)
                first = v;
        }
        kfree(t);
    }
    if (first < 0)
        kprintf("vfs: %s: no HFS volume found (%s)\n", path, vfs_strerror(first));
    /* a failed image keeps its (small) device: partitions may point to it */
    return first;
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
    default:         return "error";
    }
}
