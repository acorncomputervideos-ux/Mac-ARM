/* The desktop database (see desktopdb.h). Original code. */
#include "toolbox/desktopdb.h"
#include "heap.h"
#include "kprintf.h"

#define APPL FOUR_CC('A', 'P', 'P', 'L')
#define DT_MAX_TYPES 32                   /* file types remembered per application */
#define DT_MAX_ENTRIES 4096               /* items looked at per folder */
#define DT_PATH 512

/* An application: where it is and what its bundle says. */
struct appl {
    char *path;
    uint32_t sig;
    int vol;
    int ntypes;
    uint32_t types[DT_MAX_TYPES];
    int16_t ids[DT_MAX_TYPES];
    struct icon32 *own;                   /* its icon; NULL: none */
    uint64_t size, rsrc_size;             /* what it was like when it was read */
    uint32_t day, programs;
    uint16_t flags;
};

static struct appl apps[DT_MAX_APPS];
static int napps;
static uint32_t generation;

/* Folders waiting to be scanned, oldest first. */
struct folder {
    struct folder *next;
    int vol, depth;
    char path[];
};
static struct folder *qhead, *qtail;
static int queued_vols;                   /* volumes whose root has been queued */
static int folders_done[VFS_MAX_VOLUMES], waiting[VFS_MAX_VOLUMES];
static int pending, skipped, volumes_done;

/* Decoded icons, most recently used last. */
#define CACHE 24
static struct { uint32_t sig, type; uint32_t gen; bool used; struct icon32 ic; } cache[CACHE];
static int cache_next;

static char *dup_str(const char *s)
{
    size_t n = strlen(s) + 1;
    char *d = kmalloc(n);
    if (d)
        memcpy(d, s, n);
    return d;
}

static void forget(int i)
{
    kfree(apps[i].path);
    kfree(apps[i].own);
    apps[i] = apps[--napps];
    generation++;
}

static void forget_list(void);
void dt_reset(void)
{
    forget_list();
    while (napps)
        forget(napps - 1);
    while (qhead) {
        struct folder *f = qhead;
        qhead = f->next;
        kfree(f);
    }
    qtail = NULL;
    queued_vols = pending = skipped = volumes_done = 0;
    memset(folders_done, 0, sizeof folders_done);
    memset(waiting, 0, sizeof waiting);
    for (int i = 0; i < CACHE; i++)
        cache[i].used = false;
    generation++;
}

static int vol_of(const char *path)
{
    struct vfs_volume *v;
    const char *rel;
    if (vfs_resolve(path, &v, &rel) < 0)
        return -1;
    for (int i = 0; i < vfs_volume_count(); i++)
        if (vfs_volume(i) == v)
            return i;
    return -1;
}

static struct appl *known(const char *path)
{
    for (int i = 0; i < napps; i++)
        if (!strcmp(apps[i].path, path))
            return &apps[i];
    return NULL;
}

/* Is it as it was when it was read? */
static bool same_still(const struct appl *a, const struct appl *b)
{
    return a->size == b->size && a->rsrc_size == b->rsrc_size && a->day == b->day && a->flags == b->flags &&
           a->programs == b->programs;
}

uint32_t dt_add_appl(const char *path, const struct vfs_dirent *d)
{
    if (d->dir || d->type != APPL)
        return 0;
    struct appl a = { 0 }, *was = known(path);
    a.size = d->size;
    a.rsrc_size = d->rsrc_size;
    a.day = (uint32_t)d->year << 16 | (uint32_t)d->month << 8 | d->day;
    a.flags = d->finder_flags & kHasCustomIcon;
    a.programs = vfs_programs_generation();
    if (was && same_still(was, &a) && (!d->creator || d->creator == was->sig))
        return was->sig;
    int16_t saved = CurResFile(), ref = d->rsrc_size ? OpenResFilePath(path) : -1;
    uint32_t bundle_sig = 0;
    if (ref >= 0) {
        a.ntypes = icon_bundle_map(&bundle_sig, a.types, a.ids, DT_MAX_TYPES);
        int16_t id = a.flags ? kCustomIconResource : icon_bundle_id(APPL, NULL);
        a.own = id ? kmalloc(sizeof *a.own) : NULL;
        if (a.own && icon_get_family(id, true, a.own)) {
            a.own->app = true;
        } else {
            kfree(a.own);
            a.own = NULL;
        }
        CloseResFile(ref);
    }
    UseResFile(saved);
    /* The Finder knows an application by its creator; the bundle's owner
     * should be the same, and stands in when the creator is blank. */
    a.sig = d->creator ? d->creator : bundle_sig;
    if (!a.sig) {
        kfree(a.own);
        return 0;
    }
    a.vol = vol_of(path);
    if (was) {                                      /* known: refresh it */
        a.path = was->path;
        bool same = was->sig == a.sig && was->ntypes == a.ntypes &&
                    !memcmp(was->types, a.types, sizeof a.types) && !memcmp(was->ids, a.ids, sizeof a.ids);
        kfree(was->own);
        *was = a;
        if (!same)
            generation++;
        return a.sig;
    }
    if (napps >= DT_MAX_APPS || !(a.path = dup_str(path))) {
        kfree(a.own);
        return a.sig;
    }
    apps[napps++] = a;
    generation++;
    return a.sig;
}

bool dt_appl_icon(const char *path, const struct vfs_dirent *d, const struct icon32 **ic)
{
    dt_add_appl(path, d);
    const struct appl *a = known(path);
    *ic = a ? a->own : NULL;
    return a != NULL;
}

/* Is the application still there? */
static bool still_there(const struct appl *a)
{
    struct vfs_dirent d;
    return vfs_stat(a->path, &d) == 0 && !d.dir && d.type == APPL && (d.creator == a->sig || !d.creator);
}

static int16_t icon_id(const struct appl *a, uint32_t type)
{
    for (int i = 0; i < a->ntypes; i++)
        if (a->types[i] == type)
            return a->ids[i];
    return 0;
}

/* The application for `creator` (with an icon for `type`, if type is not
 * 0), preferring volume `prefer`; checks it is still where it was,
 * forgetting those that are not. */
static struct appl *find(uint32_t creator, uint32_t type, int prefer)
{
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < napps;) {
            struct appl *a = &apps[i];
            if (a->sig != creator || (pass == 0 && a->vol != prefer) || (type && !icon_id(a, type))) {
                i++;
                continue;
            }
            if (still_there(a))
                return a;
            forget(i);                                  /* the last one moved here: look again */
        }
    return NULL;
}

bool dt_get_appl(uint32_t creator, int prefer, char *path, int cap)
{
    struct appl *a = creator ? find(creator, 0, prefer) : NULL;
    if (!a)
        return false;
    ksnprintf(path, (size_t)cap, "%s", a->path);
    return true;
}

bool dt_get_icon(uint32_t creator, uint32_t type, int prefer, struct icon32 *out)
{
    if (!creator)
        return false;
    for (int i = 0; i < CACHE; i++)
        if (cache[i].used && cache[i].gen == generation && cache[i].sig == creator && cache[i].type == type) {
            *out = cache[i].ic;
            return true;
        }
    struct appl *a = type ? find(creator, type, prefer) : NULL;
    if (!a)
        return false;
    int16_t id = icon_id(a, type);
    int16_t saved = CurResFile(), ref = OpenResFilePath(a->path);
    bool ok = ref >= 0 && icon_get_family(id, true, out);
    if (ref >= 0)
        CloseResFile(ref);
    UseResFile(saved);
    if (ok) {
        int c = cache_next++ % CACHE;
        cache[c].used = true;
        cache[c].gen = generation;
        cache[c].sig = creator;
        cache[c].type = type;
        cache[c].ic = *out;
    }
    return ok;
}

/* ---- the scan ---- */

static void enqueue(int vol, int depth, const char *path)
{
    size_t n = strlen(path) + 1;
    struct folder *f = kmalloc(sizeof *f + n);
    if (!f) {
        skipped++;
        return;
    }
    f->next = NULL;
    f->vol = vol;
    f->depth = depth;
    memcpy(f->path, path, n);
    if (qtail)
        qtail->next = f;
    else
        qhead = f;
    qtail = f;
    pending++;
    waiting[vol]++;
}

/* One folder's listing: its subfolders' names and its applications. */
struct listing {
    struct item { struct item *next; struct vfs_dirent d; } *items;
    int n;
};

static int collect(void *ctx, const struct vfs_dirent *d)
{
    struct listing *l = ctx;
    if (l->n >= DT_MAX_ENTRIES)
        return 1;
    l->n++;
    bool folder = d->dir && !d->hidden && d->name[0] != '.';
    if (!folder && (d->dir || d->type != APPL))
        return 0;
    struct item *it = kmalloc(sizeof *it);
    if (!it)
        return 1;
    it->d = *d;
    it->next = l->items;
    l->items = it;
    return 0;
}

/* A folder is read at once, and then what is in it looked at one by one
 * (2.3): there may be a hundred programs, and the Finder has other things
 * to do in between. */
static struct folder *at;               /* the one being looked at; NULL: none */
static struct listing list;

static void forget_list(void)
{
    while (list.items) {
        struct item *it = list.items;
        list.items = it->next;
        kfree(it);
    }
    kfree(at);
    at = NULL;
}

static void look(const struct vfs_dirent *d)
{
    char *path = kmalloc(DT_PATH);
    int n = path ? ksnprintf(path, DT_PATH, "%s/%s", at->path, d->name) : DT_PATH;
    if (n >= DT_PATH)
        skipped++;
    else if (!d->dir)
        dt_add_appl(path, d);
    else if (at->depth >= DT_MAX_DEPTH || folders_done[at->vol] + waiting[at->vol] >= DT_MAX_FOLDERS)
        skipped++;
    else
        enqueue(at->vol, at->depth + 1, path);
    kfree(path);
}

static void finished(int vol)
{
    volumes_done++;
    int n = 0;
    for (int i = 0; i < napps; i++)
        n += apps[i].vol == vol;
    kprintf("desktop: /%s: %d folder%s, %d application%s\n", vfs_volume(vol) ? vfs_volume(vol)->name : "?",
            folders_done[vol], folders_done[vol] == 1 ? "" : "s", n, n == 1 ? "" : "s");
}

bool dt_some(void)
{
    while (queued_vols < vfs_volume_count()) {
        char root[40];
        ksnprintf(root, sizeof root, "/%s", vfs_volume(queued_vols)->name);
        enqueue(queued_vols++, 0, root);
    }
    if (!at) {
        if (!(at = qhead))
            return false;
        qhead = at->next;
        if (!qhead)
            qtail = NULL;
        pending--;
        waiting[at->vol]--;
        list = (struct listing){ NULL, 0 };
        vfs_list(at->path, collect, &list);     /* an unreadable folder is skipped */
        if (list.n >= DT_MAX_ENTRIES)
            skipped++;
        folders_done[at->vol]++;
    } else if (list.items) {
        struct item *it = list.items;
        list.items = it->next;
        look(&it->d);
        kfree(it);
    }
    if (!list.items) {
        int vol = at->vol;
        kfree(at);
        at = NULL;
        if (!waiting[vol])                      /* that volume is finished */
            finished(vol);
    }
    return true;
}

int dt_step(int folders)
{
    int done = 0;
    while (done < folders && dt_some())
        done += !at;
    return done;
}

bool dt_scanning(void) { return at || qhead || queued_vols < vfs_volume_count(); }
uint32_t dt_generation(void) { return generation; }

void dt_stats(struct dt_stats *s)
{
    s->apps = napps;
    s->folders = 0;
    for (int i = 0; i < VFS_MAX_VOLUMES; i++)
        s->folders += folders_done[i];
    s->volumes = volumes_done;
    s->pending = pending;
    s->skipped = skipped;
}
