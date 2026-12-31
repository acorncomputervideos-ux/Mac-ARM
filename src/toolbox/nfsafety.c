/* Safety Net, for its program: see nfsys.h; the work is in
 * src/kernel/backup.c. Original code. */
#include "toolbox/nfsys.h"
#include "backup.h"
#include "errors.h"
#include "heap.h"
#include "kprintf.h"
#include "macroman.h"
#include "settings.h"
#include "toolbox/nffiles.h"
#include "toolbox/utils.h"
#include "vfs.h"

static OSErr err_of(int r)
{
    return r == 0 ? noErr : r == E_NOENT ? fnfErr : r == E_BUSY ? fBsyErr : r == E_NOSPC ? dskFulErr : r == E_NOMEM ? memFullErr :
           r == E_RDONLY ? wPrErr : r == E_NODEV ? nsvErr : ioErr;
}
static bool on(const char *key, const char *def) { return !strcmp(settings_get(key, def), "on"); }
void nfsafety_load(void)               /* the desktop, when the settings are read */
{
    backup_options(on("safety.auto", "on"), on("safety.applications", "off"));
}

void NFSafetyStatus(NFSafetyInfo *o)
{
    struct backup_status s;
    backup_get_status(&s);
    memset(o, 0, sizeof *o);
    o->state = (int16_t)s.state;
    o->automatic = on("safety.auto", "on"), o->applications = on("safety.applications", "off");
    o->restart = s.restart;
    utf8_to_macroman(s.stick, o->stick, sizeof o->stick);
    o->doneKB = (int32_t)s.done_kb, o->totalKB = (int32_t)s.total_kb;
    o->files = (int32_t)s.files, o->kept = (int32_t)s.kept;
    o->last = s.last, o->next = (int32_t)s.next_s, o->serial = (int32_t)s.serial;
    ksnprintf(o->note, sizeof o->note, "%s", s.note);
}
void NFSafetySet(bool automatic, bool applications)
{
    settings_set("safety.auto", automatic ? "on" : "off");
    settings_set("safety.applications", applications ? "on" : "off");
    settings_save();
    nfsafety_load();
}
static int disk(int16_t index)          /* a volume, or -1 (safety.any: for trying it without a stick) */
{
    for (int i = 1; i < vfs_volume_count(); i++) {
        struct vfs_volume *v = vfs_volume(i);
        if (v && v->kind == VFS_FAT && !v->image[0] && (vfs_volume_disk(v)->removable || on("safety.any", "off")) && !index--)
            return i;
    }
    return -1;
}
OSErr NFSafetyDisk(int16_t index, char name[32], int32_t *free_mb, int32_t *total_mb, bool *used)
{
    int i = index < 0 ? -1 : disk(index);
    if (i < 0)
        return nsvErr;
    struct vfs_volume *v = vfs_volume(i);
    int64_t room = vfs_free_bytes(v);
    utf8_to_macroman(v->name, name, 32);
    *free_mb = room < 0 ? -1 : (int32_t)(room >> 20);
    *total_mb = (int32_t)(vfs_total_bytes(v) >> 20);
    *used = backup_is_stick(i);
    return noErr;
}
OSErr NFSafetyUse(const char *name)
{
    char n[32];
    int32_t a, b;
    bool used;
    for (int16_t i = 0; !NFSafetyDisk(i, n, &a, &b, &used); i++)
        if (!strcmp(n, name))
            return err_of(backup_use(disk(i)));
    return nsvErr;
}
void NFSafetyNow(void) { backup_now(); }
void NFSafetyStop(void) { backup_stop(); }

int32_t NFSafetyDays(NFSafetyDay *days, int32_t max)
{
    struct backup_run *r = max > 0 ? kmalloc((size_t)max * sizeof *r) : NULL;
    int n = r ? backup_runs(r, max) : E_NOMEM;
    for (int i = 0; i < n; i++) {
        NFSafetyDay *d = &days[i];
        ksnprintf(d->name, sizeof d->name, "%s", r[i].name);
        d->when = r[i].when, d->added = (int32_t)r[i].added, d->changed = (int32_t)r[i].changed, d->removed = (int32_t)r[i].removed;
    }
    kfree(r);
    return n == E_BUSY ? -1 : n < 0 ? -2 : n;
}
static char *utf8(const char *s)
{
    size_t cap = strlen(s) * 3 + 1;
    char *o = kmalloc(cap);
    if (o)
        macroman_to_utf8((const uint8_t *)s, (int)strlen(s), o, (int)cap);
    return o;
}
int32_t NFSafetyList(const char *day, const char *folder, NFSafetyItem *items, int32_t max)
{
    struct backup_item *r = max > 0 ? kmalloc((size_t)max * sizeof *r) : NULL;
    char *f = utf8(folder);
    int total, n = r && f ? backup_list(day, f, r, max, &total) : E_NOMEM;
    for (int i = 0; i < n; i++) {
        NFSafetyItem *o = &items[i];
        utf8_to_macroman(r[i].name, o->name, sizeof o->name);
        o->folder = r[i].dir, o->size = r[i].size;
        DateTimeRec d = { .year = (int16_t)((r[i].date >> 9) + 1980), .month = r[i].date >> 5 & 15, .day = r[i].date & 31,
                          .hour = (int16_t)(r[i].time >> 11), .minute = r[i].time >> 5 & 63, .second = (int16_t)((r[i].time & 31) * 2) };
        o->modified = r[i].date ? DateToSeconds(&d) : 0;
    }
    kfree(f);
    kfree(r);
    return n == E_BUSY ? -1 : n < 0 ? -2 : n;
}
OSErr NFSafetyWhere(const char *day, const char *path, FSSpec *spec)
{
    char *p = utf8(path), *w = kmalloc(1000);
    OSErr e = p && w ? err_of(backup_where(day, p, w, 1000)) : memFullErr;
    if (!e)
        e = NFPathToSpec(w, spec);
    kfree(p);
    kfree(w);
    return e;
}
OSErr NFSafetyPutBack(const char *day, const char *path)
{
    char *p = utf8(path);
    OSErr e = p ? err_of(backup_put_back(day, p)) : memFullErr;
    kfree(p);
    return e;
}
