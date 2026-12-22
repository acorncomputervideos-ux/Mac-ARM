/* Unpacking a .zip archive on a thread of its own: see nfsys.h. Original code. */
#include "toolbox/nfsys.h"
#include "media/zip.h"
#include "errors.h"
#include "heap.h"
#include "kprintf.h"
#include "sched.h"
#include "vfs.h"

static struct {
    volatile bool busy, stop;
    char from[300], to[300];            /* the archive; the folder it is unpacked into */
    char made[80];                      /* what appears beside the archive */
    char note[120];
    volatile int32_t done, total, files, failed;       /* done, total: KB */
} job;

static bool there(const char *path)
{
    struct vfs_dirent d;
    return vfs_stat(path, &d) == 0;
}

/* dir/name, or "name 2", "name 3"... if that is taken */
static void unused_name(const char *dir, const char *name, char *path, size_t cap, char *got, size_t gcap)
{
    for (int i = 1; i < 1000; i++) {
        if (i == 1)
            ksnprintf(got, gcap, "%s", name);
        else
            ksnprintf(got, gcap, "%s %d", name, i);
        ksnprintf(path, cap, "%s/%s", dir, got);
        if (!there(path))
            return;
    }
}

static int make_folders(char *path, size_t root)       /* all but the last part of it, below `root` */
{
    for (char *p = path + root + 1; *p; p++)
        if (*p == '/') {
            *p = 0;
            int r = there(path) ? 0 : vfs_mkdir(path);
            *p = '/';
            if (r)
                return r;
        }
    return 0;
}

static int unpack(const uint8_t *d, uint32_t len)
{
    uint32_t start, list;
    int n = zip_open(d, len, &start), r = 0;
    struct zip_entry *e = kmalloc(sizeof *e);
    if (n < 0 || !e) {
        kfree(e);
        ksnprintf(job.note, sizeof job.note, n < 0 ? "It isn't a .zip archive, or it is damaged." : "There isn't enough memory.");
        return E_INVAL;
    }
    /* does everything lie in one folder, or is it one file? */
    char top[256] = "";
    bool one = true;
    uint64_t total = 0;
    list = start;
    for (int i = 0; i < n && zip_next(d, len, &list, e); i++) {
        if (!e->path[0])
            continue;
        total += e->size;
        size_t k = 0;
        while (e->path[k] && e->path[k] != '/')
            k++;
        bool fork = e->path[0] == '.' && e->path[1] == '_' && !e->path[k];
        if (!top[0] && !fork) {
            memcpy(top, e->path, k);
            top[k] = 0;
        }
        const char *name = fork ? e->path + 2 : e->path;
        size_t nk = fork ? k - 2 : k;
        if (top[0] && (strlen(top) != nk || memcmp(top, name, nk)))
            one = false;
    }
    job.total = (int32_t)(total >> 10) + 1;
    char dir[300];
    ksnprintf(dir, sizeof dir, "%s", job.from);
    char *slash = dir;
    for (char *p = dir; *p; p++)
        if (*p == '/')
            slash = p;
    char name[256];
    ksnprintf(name, sizeof name, "%s", slash + 1);
    *slash = 0;
    size_t nl = strlen(name);
    if (nl > 4)
        name[nl - 4] = 0;                               /* without its .zip */
    if (one && top[0])
        ksnprintf(name, sizeof name, "%s", top);
    static char path[600], got[256];
    unused_name(dir, name, path, sizeof path, got, sizeof got);
    ksnprintf(job.to, sizeof job.to, "%s", one ? dir : path);
    ksnprintf(job.made, sizeof job.made, "%s", got);
    size_t root = strlen(job.to), tl = strlen(top);
    if (!one && (r = vfs_mkdir(job.to)) != 0) {
        kfree(e);
        ksnprintf(job.note, sizeof job.note, "A folder for it couldn't be made: %s.", vfs_strerror(r));
        return r;
    }
    list = start;
    int why = 0, method = 0;
    for (int i = 0; i < n && !job.stop; i++) {
        if (!zip_next(d, len, &list, e)) {
            job.failed += n - i;
            why = ZIP_DAMAGED;
            break;
        }
        if (!e->path[0])
            continue;
        /* the single folder or file under the name that was free */
        bool fork = e->path[0] == '.' && e->path[1] == '_';
        if (one)
            ksnprintf(path, sizeof path, "%s/%s%s%s", job.to, fork ? "._" : "", got, e->path + tl + (fork ? 2 : 0));
        else
            ksnprintf(path, sizeof path, "%s/%s", job.to, e->path);
        int err = make_folders(path, root);
        if (!err && e->dir) {
            err = there(path) ? 0 : vfs_mkdir(path);
        } else if (!err) {
            uint8_t *out = kmalloc((size_t)e->size + 1);
            int z = out ? zip_unpack(d, len, e, out) : ZIP_OK;
            if (!out)
                err = E_NOMEM;
            else if (z) {
                why = z;
                method = (int)e->method;
                job.failed++;
            } else {
                err = vfs_write_file(path, out, e->size);
                job.files += !err && !fork;
            }
            kfree(out);
        }
        job.done += (int32_t)(e->size >> 10);
        if (err) {
            job.failed++;
            ksnprintf(job.note, sizeof job.note, "It stopped: %s.", vfs_strerror(err));
            kfree(e);
            return err;
        }
    }
    kfree(e);
    if (job.failed)
        ksnprintf(job.note, sizeof job.note, why == ZIP_LOCKED ? "%d of its files are locked with a password." :
                  why == ZIP_METHOD ? "%d of its files are packed in a way Ninefold can't unpack (method %d)." :
                  "%d of its files are damaged.", (int)job.failed, method);
    return 0;
}

static void worker(void *arg)
{
    (void)arg;
    uint8_t *d = NULL;
    uint32_t len = 0;
    int r = vfs_read_file(job.from, (void **)&d, &len, 512u * 1024 * 1024);
    if (r)
        ksnprintf(job.note, sizeof job.note, "It couldn't be read: %s.", vfs_strerror(r));
    else
        r = unpack(d, len);
    kfree(d);
    kprintf("unzip: %s: %d files, %d not unpacked%s%s\n", job.from, (int)job.files, (int)job.failed, job.note[0] ? ": " : "", job.note);
    job.busy = false;
    thread_exit();
}

OSErr NFUnzip(const FSSpec *spec)
{
    if (job.busy)
        return fBsyErr;
    memset(&job, 0, sizeof job);
    OSErr e = NFSpecToPath(spec, job.from, sizeof job.from);
    if (e)
        return e;
    job.busy = true;
    if (!thread_create("unzip", worker, NULL, -1)) {
        job.busy = false;
        return memFullErr;
    }
    return noErr;
}

void NFUnzipStop(void) { job.stop = true; }

bool NFUnzipStatus(NFUnzipInfo *i)
{
    i->doneKB = job.done;
    i->totalKB = job.total;
    i->files = job.files;
    i->failed = job.failed;
    ksnprintf(i->made, sizeof i->made, "%s", job.made);
    ksnprintf(i->note, sizeof i->note, "%s", job.busy ? "" : job.note);
    return job.busy;
}
