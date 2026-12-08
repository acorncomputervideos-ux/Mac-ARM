/* Resource files on the kernel's VFS. On HFS a file's resources are in its
 * resource fork; on FAT32 (no forks yet) the whole file is read as a
 * resource map, as the ROM and System files are stored. Kernel only: the
 * host tests supply their own struct res_io. */
#include "toolbox/resource.h"
#include "vfs.h"
#include "heap.h"

static int vread(void *ctx, uint32_t off, void *buf, uint32_t n)
{
    struct vfs_file *f = ctx;
    if (vfs_seek(f, off) < 0)
        return -1;
    return vfs_read(f, buf, n) == (int)n ? 0 : -1;
}

static void vclose(void *ctx)
{
    vfs_close(ctx);
}

int16_t OpenResFilePath(const char *path)
{
    int err;
    struct vfs_file *f = vfs_open(path, VFS_RSRC, &err);
    if (f && vfs_size(f) == 0) {
        vfs_close(f);
        f = NULL;
    }
    if (!f)
        f = vfs_open(path, VFS_DATA, &err);
    if (!f)
        return -1;
    uint64_t size = vfs_size(f);
    if (size > 0xffffffffu) {
        vfs_close(f);
        return -1;
    }
    struct res_io io = { vread, vclose, f, (uint32_t)size };
    const char *name = path;
    for (const char *p = path; *p; p++)
        if (*p == '/')
            name = p + 1;
    int16_t ref = OpenResFileWith(&io, name);
    if (ref < 0)
        vclose(f);                              /* not a resource file */
    else
        rm_set_path(ref, path);
    return ref;
}
