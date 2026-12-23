/* Packages, for the Installer: see nfsys.h; the work is in
 * src/kernel/package.inc. Original code. */
#include "toolbox/nfsys.h"
#include "toolbox/process.h"
#include "errors.h"
#include "heap.h"
#include "kprintf.h"
#include "package.h"
#include "vfs.h"

static OSErr err_of(int r)
{
    return r == 0 ? noErr : r == E_NOENT ? fnfErr : r == E_BUSY ? fBsyErr : r == E_NOSPC ? dskFulErr : r == E_NOMEM ? memFullErr :
           r == E_RDONLY ? wPrErr : ioErr;
}

/* The same file? A disk has more than one name (/boot is one of them). */
static bool same(const char *a, const char *b)
{
    struct vfs_volume *va, *vb;
    const char *ra, *rb;
    if (vfs_resolve(a, &va, &ra) || vfs_resolve(b, &vb, &rb) || va != vb)
        return false;
    while (*ra && (*ra | (*ra >= 'A' && *ra <= 'Z') << 5) == (*rb | (*rb >= 'A' && *rb <= 'Z') << 5))
        ra++, rb++;
    return !*ra && !*rb;
}
static bool open_now(const char *path)
{
    for (int p = 1; p < MAX_PROCESSES; p++) {
        const char *q = proc_path(p);
        if (q && *q && same(q, path))
            return true;
    }
    return false;
}

static void give(NFPackageInfo *o, const struct package_info *i)
{
    memset(o, 0, sizeof *o);
    ksnprintf(o->name, sizeof o->name, "%s", i->name);
    ksnprintf(o->version, sizeof o->version, "%s", i->version);
    ksnprintf(o->by, sizeof o->by, "%s", i->by);
    ksnprintf(o->needs, sizeof o->needs, "%s", i->needs);
    ksnprintf(o->have, sizeof o->have, "%s", i->have);
    ksnprintf(o->opens, sizeof o->opens, "%s", i->opens);
    ksnprintf(o->notes, sizeof o->notes, "%s", i->notes);
    o->kb = (int32_t)i->kb;
    o->files = i->files;
}

OSErr NFPackageLook(const FSSpec *spec, NFPackageInfo *info, char *note)
{
    char path[300];
    note[0] = 0;
    OSErr e = NFSpecToPath(spec, path, sizeof path);
    struct package_info *in = e ? NULL : kmalloc(sizeof *in);
    if (!in)
        return e ? e : memFullErr;
    int r = package_look(path, in, note);
    if (!r)
        give(info, in);
    kfree(in);
    return err_of(r);
}

OSErr NFPackageInstalled(int16_t index, NFPackageInfo *info)
{
    struct package_info *in = kmalloc(sizeof *in);
    if (!in)
        return memFullErr;
    int r = index < 0 ? E_NOENT : package_installed(index, in);
    if (!r)
        give(info, in);
    kfree(in);
    return err_of(r);
}

OSErr NFPackageInstall(const FSSpec *spec)
{
    char path[300];
    OSErr e = NFSpecToPath(spec, path, sizeof path);
    return e ? e : package_install(path, open_now) ? noErr : fBsyErr;
}

bool NFPackageStatus(int32_t *done, int32_t *total, OSErr *result, char *note)
{
    uint32_t d, t;
    bool busy = package_busy(&d, &t);
    *done = (int32_t)d, *total = (int32_t)t;
    *result = err_of(package_result(note));
    if (busy)
        note[0] = 0;
    return busy;
}

OSErr NFPackageRemove(const char *name, char *note) { return err_of(package_remove(name, open_now, note)); }

OSErr NFOpenInFinder(const FSSpec *spec)
{
    char path[256];
    OSErr e = NFSpecToPath(spec, path, sizeof path);
    if (!e)
        proc_request_open(path);
    return e;
}
