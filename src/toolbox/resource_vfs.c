/* Resource files on the kernel's VFS. On HFS a file's resources are in its
 * resource fork; on FAT32 they are in its resource fork (an AppleDouble
 * "._" file) or, failing that, the whole data fork is read as a resource
 * fork, as the ROM and System files are stored. Kernel only: the host
 * tests supply their own struct res_io.
 *
 * A file opened writable is written back to its resource fork
 * (vfs_write_fork), which is then opened again. Resources read from a
 * data fork are always read-only: a write there would replace a
 * document's own bytes. */
#include "toolbox/resource.h"
#include "vfs.h"
#include "heap.h"
#include "kprintf.h"

struct vres {
    struct vfs_file *f;
    enum vfs_fork fork;
    char path[512];
};

static int vread(void *ctx, uint32_t off, void *buf, uint32_t n)
{
    struct vres *v = ctx;
    if (!v->f || vfs_seek(v->f, off) < 0)
        return -1;
    return vfs_read(v->f, buf, n) == (int)n ? 0 : -1;
}

static void vclose(void *ctx)
{
    struct vres *v = ctx;
    if (v->f)
        vfs_close(v->f);
    kfree(v);
}

static OSErr vwrite(void *ctx, const void *buf, uint32_t n)
{
    struct vres *v = ctx;
    if (v->f)
        vfs_close(v->f);
    int r = vfs_write_fork(v->path, v->fork, buf, n);
    int err;
    v->f = vfs_open(v->path, v->fork, &err);   /* the new bytes (or the old, if that failed) */
    if (r == E_RDONLY)
        return wrPermErr;
    if (r == E_NOSPC)
        return dskFulErr;
    if (r || !v->f)
        return ioErr;
    return noErr;
}

int16_t OpenResFilePathPerm(const char *path, bool writable)
{
    size_t plen = strlen(path);
    if (plen >= sizeof ((struct vres *)0)->path)
        return -1;
    struct vres *v = kmalloc(sizeof *v);
    if (!v)
        return -1;
    memcpy(v->path, path, plen + 1);
    int err;
    v->fork = VFS_RSRC;
    v->f = vfs_open(path, VFS_RSRC, &err);
    if (v->f && vfs_size(v->f) == 0) {
        vfs_close(v->f);
        v->f = NULL;
    }
    if (!v->f) {
        v->fork = VFS_DATA;
        v->f = vfs_open(path, VFS_DATA, &err);
        writable = false;
    }
    if (!v->f) {
        kfree(v);
        return -1;
    }
    uint64_t size = vfs_size(v->f);
    if (size > 0xffffffffu) {
        vclose(v);
        return -1;
    }
    struct res_io io = { vread, vclose, v, (uint32_t)size, writable ? vwrite : NULL };
    const char *name = path;
    for (const char *p = path; *p; p++)
        if (*p == '/')
            name = p + 1;
    int16_t ref = OpenResFileWith(&io, name);
    if (ref < 0)
        vclose(v);                              /* not a resource file */
    else
        rm_set_path(ref, path);
    return ref;
}

int16_t OpenResFilePath(const char *path) { return OpenResFilePathPerm(path, false); }
