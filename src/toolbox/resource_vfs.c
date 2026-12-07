/* Resource files on the kernel's VFS (FAT32 for now). Kernel only: the
 * host tests supply their own struct res_io. */
#include "toolbox/resource.h"
#include "vfs.h"
#include "heap.h"

struct vfs_res { struct fat_file *f; };

static int vread(void *ctx, uint32_t off, void *buf, uint32_t n)
{
    struct vfs_res *v = ctx;
    if (fat_seek(v->f, off) < 0)
        return -1;
    return fat_read(v->f, buf, n) == (int)n ? 0 : -1;
}

static void vclose(void *ctx)
{
    struct vfs_res *v = ctx;
    fat_close(v->f);
    kfree(v);
}

int16_t OpenResFilePath(const char *path)
{
    struct vfs_volume *vol;
    const char *rel;
    int err;
    if (vfs_resolve(path, &vol, &rel))
        return -1;
    struct fat_file *f = fat_open(vol->fat, rel, FAT_O_READ, &err);
    if (!f)
        return -1;
    struct vfs_res *v = kmalloc(sizeof *v);
    if (!v) {
        fat_close(f);
        return -1;
    }
    v->f = f;
    struct res_io io = { vread, vclose, v, fat_size(f) };
    const char *name = path;
    for (const char *p = path; *p; p++)
        if (*p == '/')
            name = p + 1;
    int16_t ref = OpenResFileWith(&io, name);
    if (ref < 0)
        vclose(v);                              /* not a resource file */
    return ref;
}
