/* Volume table and path resolution on top of the FAT32 driver. */
#include "vfs.h"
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

int vfs_mount_fat(struct blockdev *dev)
{
    if (nvols >= VFS_MAX_VOLUMES)
        return E_NOSPC;
    struct fat_vol *fv;
    int r = fat_mount(dev, &fv);
    if (r)
        return r;
    struct vfs_volume *v = &vols[nvols];
    const char *label = fat_label(fv);
    ksnprintf(v->name, sizeof v->name, "%s", label[0] ? label : dev->name);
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

int vfs_volume_count(void) { return nvols; }
struct vfs_volume *vfs_volume(int i) { return i >= 0 && i < nvols ? &vols[i] : NULL; }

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

int vfs_stat(const char *path, struct fat_dirent *out)
{
    struct vfs_volume *v;
    const char *rel;
    int r = vfs_resolve(path, &v, &rel);
    return r ? r : fat_stat(v->fat, rel, out);
}

int vfs_list(const char *path, int (*cb)(void *ctx, const struct fat_dirent *e), void *ctx)
{
    struct vfs_volume *v;
    const char *rel;
    int r = vfs_resolve(path, &v, &rel);
    return r ? r : fat_list(v->fat, rel, cb, ctx);
}

int vfs_mkdir(const char *path)
{
    struct vfs_volume *v;
    const char *rel;
    int r = vfs_resolve(path, &v, &rel);
    return r ? r : fat_mkdir(v->fat, rel);
}

int vfs_unlink(const char *path)
{
    struct vfs_volume *v;
    const char *rel;
    int r = vfs_resolve(path, &v, &rel);
    return r ? r : fat_unlink(v->fat, rel);
}

int vfs_read_file(const char *path, void **buf, uint32_t *len, uint32_t max)
{
    struct vfs_volume *v;
    const char *rel;
    int r = vfs_resolve(path, &v, &rel);
    if (r)
        return r;
    struct fat_file *f = fat_open(v->fat, rel, FAT_O_READ, &r);
    if (!f)
        return r;
    uint32_t n = MIN(fat_size(f), max);
    uint8_t *b = kmalloc(n + 1);
    if (!b) {
        fat_close(f);
        return E_NOMEM;
    }
    r = n ? fat_read(f, b, n) : 0;
    fat_close(f);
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
    struct fat_file *f = fat_open(v->fat, rel, FAT_O_WRITE | FAT_O_CREATE | FAT_O_TRUNC, &r);
    if (!f)
        return r;
    r = len ? fat_write(f, buf, len) : 0;
    fat_close(f);
    return r == (int)len ? 0 : (r < 0 ? r : E_NOSPC);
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
    case E_BADFS:    return "not a FAT32 volume";
    case E_TIMEOUT:  return "timed out";
    case E_NOMEDIUM: return "no card";
    default:         return "error";
    }
}
