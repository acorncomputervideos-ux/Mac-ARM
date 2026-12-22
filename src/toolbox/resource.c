/*
 * Resource Manager - original implementation.
 *
 * Resource fork layout ("Inside Macintosh: More Macintosh Toolbox" 1-121):
 *   header: data offset, map offset, data length, map length (4 bytes each)
 *   data:   per resource, a 4-byte length then the bytes
 *   map:    16-byte header copy, next map handle (4), file ref (2),
 *           attributes (2), type list offset (2), name list offset (2),
 *           type list: count-1 (2), entries {type, count-1, ref list offset}
 *           reference lists: entries {id, name offset, attrs (1) + data
 *           offset (3), handle (4)} - 12 bytes each
 *           name list: Pascal strings
 */
#include "toolbox/resource.h"
#include "kprintf.h"

#define MAX_FILES 128                   /* open resource files: each running program keeps its own open (0.79: was 16) */
#define M_FILEREF    20
#define M_ATTRS      22
#define M_TYPELIST   24
#define M_NAMELIST   26
#define REF_SIZE     12

struct rfile {
    bool open;
    uint32_t seq;               /* open order: higher = nearer the top of the chain */
    struct res_io io;
    Handle map;
    uint32_t data_off, data_len;
    char name[32];
    char path[256];             /* where it came from (OpenResFilePath), or "" */
    THz zone;                   /* where its resources load: the zone current when it was opened */
};

static struct rfile files[MAX_FILES];
static uint32_t next_seq = 1;
static int16_t cur_ref, sys_ref;
static OSErr res_err;
static bool res_load = true;

OSErr ResError(void) { return res_err; }
void rm_set_error(OSErr e) { res_err = e; }

void rm_set_path(int16_t ref, const char *path)
{
    if (ref >= 1 && ref <= MAX_FILES && files[ref - 1].open) {
        size_t n = strlen(path);
        if (n >= sizeof files[ref - 1].path)
            n = 0;                      /* too long to remember: not found again */
        memcpy(files[ref - 1].path, path, n);
        files[ref - 1].path[n] = 0;
    }
}

void rm_set_zone(int16_t ref, THz z)
{
    if (ref >= 1 && ref <= MAX_FILES && files[ref - 1].open)
        files[ref - 1].zone = z;
}

void rm_close_zone(THz z)
{
    for (int i = 0; i < MAX_FILES; i++)
        if (files[i].open && files[i].zone == z)
            CloseResFile((int16_t)(i + 1));
}

int16_t rm_find_path(const char *path)
{
    for (int i = 0; i < MAX_FILES; i++)
        if (files[i].open && files[i].path[0] && !strcmp(files[i].path, path))
            return (int16_t)(i + 1);
    return -1;
}
void SetResLoad(bool load) { res_load = load; }
int16_t CurResFile(void) { return cur_ref; }

static struct rfile *file(int16_t ref)
{
    return ref >= 1 && ref <= MAX_FILES && files[ref - 1].open ? &files[ref - 1] : NULL;
}

void UseResFile(int16_t ref)
{
    if (ref == 0)
        ref = sys_ref;              /* 0 means the system file */
    if (!file(ref)) {
        res_err = resFNotFound;
        return;
    }
    cur_ref = ref;
    res_err = noErr;
}

/* The next file down the chain from `ref` (older), or 0. */
static int16_t below(int16_t ref)
{
    uint32_t seq = files[ref - 1].seq, best = 0;
    int16_t r = 0;
    for (int i = 0; i < MAX_FILES; i++)
        if (files[i].open && files[i].seq < seq && files[i].seq > best) {
            best = files[i].seq;
            r = (int16_t)(i + 1);
        }
    return r;
}

/* ---- map access (offsets are relative to the start of the map) ---- */
static uint32_t map_base(struct rfile *f) { return deref(f->map); }
static uint32_t tl_off(struct rfile *f) { return rd16(map_base(f) + M_TYPELIST); }
static int ntypes(struct rfile *f) { return (int16_t)rd16(map_base(f) + tl_off(f)) + 1; }
static uint32_t type_entry(struct rfile *f, int i) { return tl_off(f) + 2 + 8 * (uint32_t)i; }
static ResType entry_type(struct rfile *f, int i) { return rd32(map_base(f) + type_entry(f, i)); }
static int entry_count(struct rfile *f, int i) { return (int16_t)rd16(map_base(f) + type_entry(f, i) + 4) + 1; }
static uint32_t ref_entry(struct rfile *f, int i, int j)
{
    return tl_off(f) + rd16(map_base(f) + type_entry(f, i) + 6) + REF_SIZE * (uint32_t)j;
}

static int find_type(struct rfile *f, ResType type)
{
    for (int i = 0; i < ntypes(f); i++)
        if (entry_type(f, i) == type)
            return i;
    return -1;
}

static bool ref_name_is(struct rfile *f, uint32_t ref, const uint8_t *name)
{
    uint16_t no = rd16(map_base(f) + ref + 2);
    if (no == 0xffff)
        return false;
    return pstr_equal(G(map_base(f) + rd16(map_base(f) + M_NAMELIST) + no), name);
}

/* Find a resource by id (name == NULL) or name in one file: map offset of
 * its reference entry, or 0. */
static uint32_t find_ref(struct rfile *f, ResType type, int16_t id, const uint8_t *name)
{
    int t = find_type(f, type);
    if (t < 0)
        return 0;
    for (int j = 0; j < entry_count(f, t); j++) {
        uint32_t r = ref_entry(f, t, j);
        if (name ? ref_name_is(f, r, name) : (int16_t)rd16(map_base(f) + r) == id)
            return r;
    }
    return 0;
}

/* Load (or reload) the resource at reference entry `ref`. */
static Handle load_ref(struct rfile *f, int16_t fref, uint32_t ref)
{
    Handle h = rd32(map_base(f) + ref + 8);
    uint8_t attrs = rd8(map_base(f) + ref + 4);
    if (h && (deref(h) || (attrs & resChanged))) {  /* a changed one has no bytes on disk to reload */
        res_err = noErr;
        return h;
    }
    uint32_t doff = rd32(map_base(f) + ref + 4) & 0xffffff;
    THz saved = GetZone();
    if ((attrs & resSysHeap) || fref == sys_ref || !f->zone)
        SetZone(SystemZone());
    else
        SetZone(f->zone);
    if (!h) {
        h = NewEmptyHandle();
        if (!h) {
            SetZone(saved);
            res_err = memFullErr;
            return 0;
        }
        wr32(map_base(f) + ref + 8, h);         /* (the map may have moved) */
    }
    if (!res_load) {
        SetZone(saved);
        HSetRBit(h);                            /* no-op on an empty handle */
        res_err = noErr;
        return h;
    }
    uint8_t lb[4];
    uint32_t len = 0;
    int e = doff + 4 <= f->data_len ? f->io.read(f->io.ctx, f->data_off + doff, lb, 4) : -1;
    if (!e) {
        len = be32(lb);
        if (doff + 4 + len > f->data_len)
            e = -1;
    }
    if (e) {
        SetZone(saved);
        res_err = mapReadErr;
        return 0;
    }
    ReallocateHandle(h, (Size)len);
    SetZone(saved);
    if (MemError()) {
        res_err = memFullErr;
        return 0;
    }
    if (len && f->io.read(f->io.ctx, f->data_off + doff + 4, G(deref(h)), len)) {
        EmptyHandle(h);
        res_err = ioErr;
        return 0;
    }
    HSetRBit(h);
    if (attrs & resPurgeable)
        HPurge(h);
    if (attrs & resLocked)
        HLock(h);
    res_err = noErr;
    return h;
}

static Handle get(ResType type, int16_t id, const uint8_t *name, bool one)
{
    for (int16_t r = cur_ref; r; r = one ? 0 : below(r)) {
        struct rfile *f = file(r);
        uint32_t ref = find_ref(f, type, id, name);
        if (ref)
            return load_ref(f, r, ref);
    }
    res_err = resNotFound;
    return 0;
}

Handle GetResource(ResType type, int16_t id) { return get(type, id, NULL, false); }
Handle Get1Resource(ResType type, int16_t id) { return get(type, id, NULL, true); }
Handle GetNamedResource(ResType type, const uint8_t *name) { return get(type, 0, name, false); }
Handle Get1NamedResource(ResType type, const uint8_t *name) { return get(type, 0, name, true); }

/* Which file and reference entry does a resource handle belong to? */
static bool locate(Handle h, int16_t *fref, uint32_t *ref)
{
    if (!h)
        return false;
    for (int i = 0; i < MAX_FILES; i++) {
        struct rfile *f = &files[i];
        if (!f->open)
            continue;
        for (int t = 0; t < ntypes(f); t++)
            for (int j = 0; j < entry_count(f, t); j++) {
                uint32_t r = ref_entry(f, t, j);
                if (rd32(map_base(f) + r + 8) == h) {
                    *fref = (int16_t)(i + 1);
                    *ref = r;
                    return true;
                }
            }
    }
    return false;
}

void LoadResource(Handle h)
{
    int16_t fr;
    uint32_t ref;
    if (!locate(h, &fr, &ref)) {
        res_err = resNotFound;
        return;
    }
    bool saved = res_load;
    res_load = true;
    load_ref(file(fr), fr, ref);
    res_load = saved;
}

void ReleaseResource(Handle h)
{
    int16_t fr;
    uint32_t ref;
    if (!locate(h, &fr, &ref)) {
        res_err = resNotFound;
        return;
    }
    if (rd8(map_base(file(fr)) + ref + 4) & resChanged) {
        res_err = resAttrErr;                   /* its changes are not written yet */
        return;
    }
    wr32(map_base(file(fr)) + ref + 8, 0);
    DisposeHandle(h);
    res_err = noErr;
}

void DetachResource(Handle h)
{
    int16_t fr;
    uint32_t ref;
    if (!locate(h, &fr, &ref)) {
        res_err = resNotFound;
        return;
    }
    if (rd8(map_base(file(fr)) + ref + 4) & resChanged) {
        res_err = resAttrErr;                   /* its changes are not written yet */
        return;
    }
    wr32(map_base(file(fr)) + ref + 8, 0);
    HClrRBit(h);
    res_err = noErr;
}

int16_t HomeResFile(Handle h)
{
    int16_t fr;
    uint32_t ref;
    if (!locate(h, &fr, &ref)) {
        res_err = resNotFound;
        return -1;
    }
    res_err = noErr;
    return fr;
}

void GetResInfo(Handle h, int16_t *id, ResType *type, uint8_t *name)
{
    int16_t fr;
    uint32_t ref;
    if (!locate(h, &fr, &ref)) {
        res_err = resNotFound;
        return;
    }
    struct rfile *f = file(fr);
    uint32_t m = map_base(f);
    if (id)
        *id = (int16_t)rd16(m + ref);
    if (type)                                   /* the type entry that owns this ref list */
        for (int t = 0; t < ntypes(f); t++)
            if (ref >= ref_entry(f, t, 0) && ref < ref_entry(f, t, entry_count(f, t)))
                *type = entry_type(f, t);
    if (name) {
        uint16_t no = rd16(m + ref + 2);
        if (no == 0xffff)
            name[0] = 0;
        else {
            uint32_t s = m + rd16(m + M_NAMELIST) + no;
            memcpy(name, G(s), (size_t)rd8(s) + 1);
        }
    }
    res_err = noErr;
}

int16_t GetResAttrs(Handle h)
{
    int16_t fr;
    uint32_t ref;
    if (!locate(h, &fr, &ref)) {
        res_err = resNotFound;
        return 0;
    }
    res_err = noErr;
    return rd8(map_base(file(fr)) + ref + 4);
}

int32_t GetResourceSizeOnDisk(Handle h)
{
    int16_t fr;
    uint32_t ref;
    if (!locate(h, &fr, &ref)) {
        res_err = resNotFound;
        return -1;
    }
    struct rfile *f = file(fr);
    if (rd8(map_base(f) + ref + 4) & resChanged) {
        res_err = noErr;
        return GetHandleSize(h);                /* its bytes are in memory */
    }
    uint8_t lb[4];
    uint32_t doff = rd32(map_base(f) + ref + 4) & 0xffffff;
    if (f->io.read(f->io.ctx, f->data_off + doff, lb, 4)) {
        res_err = ioErr;
        return -1;
    }
    res_err = noErr;
    return (int32_t)be32(lb);
}

/* ---- counting and indexing ---- */
static int count(ResType type, bool one)
{
    int n = 0;
    for (int16_t r = cur_ref; r; r = one ? 0 : below(r)) {
        struct rfile *f = file(r);
        int t = find_type(f, type);
        if (t >= 0)
            n += entry_count(f, t);
    }
    return n;
}

int16_t CountResources(ResType type) { res_err = noErr; return (int16_t)count(type, false); }
int16_t Count1Resources(ResType type) { res_err = noErr; return (int16_t)count(type, true); }

static Handle ind(ResType type, int16_t index, bool one)
{
    int k = index - 1;
    for (int16_t r = cur_ref; r && k >= 0; r = one ? 0 : below(r)) {
        struct rfile *f = file(r);
        int t = find_type(f, type);
        if (t < 0)
            continue;
        if (k < entry_count(f, t))
            return load_ref(f, r, ref_entry(f, t, k));
        k -= entry_count(f, t);
    }
    res_err = resNotFound;
    return 0;
}

Handle GetIndResource(ResType type, int16_t index) { return ind(type, index, false); }
Handle Get1IndResource(ResType type, int16_t index) { return ind(type, index, true); }

/* Unique types along the chain, in chain order; returns the count and
 * stores the index'th (1-based) in *out. */
static int types(int index, ResType *out, bool one)
{
    int n = 0;
    for (int16_t r = cur_ref; r; r = one ? 0 : below(r)) {
        struct rfile *f = file(r);
        for (int t = 0; t < ntypes(f); t++) {
            ResType ty = entry_type(f, t);
            bool dup = false;
            for (int16_t q = cur_ref; q != r && !dup; q = below(q))
                dup = find_type(file(q), ty) >= 0;
            if (dup)
                continue;
            if (++n == index && out)
                *out = ty;
        }
    }
    return n;
}

int16_t CountTypes(void) { res_err = noErr; return (int16_t)types(0, NULL, false); }
int16_t Count1Types(void) { res_err = noErr; return (int16_t)types(0, NULL, true); }

void GetIndType(ResType *type, int16_t index)
{
    *type = 0;
    types(index, type, false);
    res_err = *type ? noErr : resNotFound;
}

void Get1IndType(ResType *type, int16_t index)
{
    *type = 0;
    types(index, type, true);
    res_err = *type ? noErr : resNotFound;
}

/* ---- opening and closing ---- */
static bool map_ok(struct rfile *f, uint32_t mlen)
{
    uint32_t m = map_base(f), tl = rd16(m + M_TYPELIST), nl = rd16(m + M_NAMELIST);
    if (tl + 2 > mlen || nl > mlen)
        return false;
    int nt = ntypes(f);
    if (nt < 0 || tl + 2 + 8 * (uint32_t)nt > mlen)
        return false;
    for (int t = 0; t < nt; t++) {
        int nr = entry_count(f, t);
        if (nr < 0 || ref_entry(f, t, nr) > mlen)
            return false;
        for (int j = 0; j < nr; j++) {
            uint32_t r = ref_entry(f, t, j);
            uint16_t no = rd16(m + r + 2);
            if (no != 0xffff && (nl + no >= mlen || nl + no + 1 + rd8(m + nl + no) > mlen))
                return false;
            if ((rd32(m + r + 4) & 0xffffff) + 4 > f->data_len)
                return false;
            wr32(m + r + 8, 0);                 /* no handles loaded yet */
        }
    }
    return true;
}

int16_t OpenResFileWith(const struct res_io *io, const char *name)
{
    int slot = -1;
    for (int i = 0; i < MAX_FILES && slot < 0; i++)
        if (!files[i].open)
            slot = i;
    if (slot < 0) {
        res_err = memFullErr;
        return -1;
    }
    uint8_t hdr[16];
    if (io->size < 16 || io->read(io->ctx, 0, hdr, 16)) {
        res_err = eofErr;
        return -1;
    }
    uint32_t doff = be32(hdr), moff = be32(hdr + 4), dlen = be32(hdr + 8), mlen = be32(hdr + 12);
    if (doff + dlen > io->size || moff + mlen > io->size || mlen < 30 || mlen > 0x1000000) {
        res_err = mapReadErr;
        return -1;
    }
    struct rfile *f = &files[slot];
    memset(f, 0, sizeof *f);
    f->io = *io;
    f->data_off = doff;
    f->data_len = dlen;
    THz saved = GetZone();
    f->zone = saved;
    SetZone(SystemZone());                      /* maps live in the system heap */
    f->map = NewHandle((Size)mlen);
    SetZone(saved);
    if (!f->map) {
        res_err = memFullErr;
        return -1;
    }
    if (io->read(io->ctx, moff, G(deref(f->map)), mlen) || !map_ok(f, mlen)) {
        DisposeHandle(f->map);
        res_err = mapReadErr;
        return -1;
    }
    int16_t ref = (int16_t)(slot + 1);
    wr16(deref(f->map) + M_FILEREF, (uint16_t)ref);
    uint16_t fa = rd16(deref(f->map) + M_ATTRS) & ~mapChanged;
    if (!io->write)
        fa |= mapReadOnly;
    wr16(deref(f->map) + M_ATTRS, fa);
    f->open = true;
    f->seq = next_seq++;
    for (size_t i = 0; name && name[i] && i < sizeof f->name - 1; i++)
        f->name[i] = name[i];
    if (!sys_ref)
        sys_ref = ref;
    cur_ref = ref;
    res_err = noErr;
    return ref;
}

void CloseResFile(int16_t ref)
{
    struct rfile *f = file(ref);
    if (!f) {
        res_err = resFNotFound;
        return;
    }
    UpdateResFile(ref);                         /* as on the Mac: changes are written first */
    OSErr upd = res_err;
    f = file(ref);
    for (int t = 0; t < ntypes(f); t++)
        for (int j = 0; j < entry_count(f, t); j++) {
            uint32_t r = ref_entry(f, t, j);
            Handle h = rd32(map_base(f) + r + 8);
            if (h)
                DisposeHandle(h);
        }
    if (cur_ref == ref)
        cur_ref = below(ref);
    DisposeHandle(f->map);
    if (f->io.close)
        f->io.close(f->io.ctx);
    f->open = false;
    if (sys_ref == ref)
        sys_ref = 0;
    res_err = upd;
}

/* ---- changing resources ----
 *
 * The map stays in its on-disk layout in memory. A change that adds or
 * removes an entry, or a name, builds a new map handle from the old one
 * (rebuild); attributes and ids are changed in place. Changed and added
 * resources carry resChanged: their bytes are in their handles (made
 * unpurgeable) until UpdateResFile writes the fork again. */

struct edit {
    uint32_t drop;                  /* reference entry to remove, or 0 */
    uint32_t rename;                /* reference entry to give new_id and new_name, or 0 */
    int16_t new_id;
    const uint8_t *new_name;        /* NULL keeps the name; empty: no name */
    bool add;                       /* add an entry: */
    ResType type;
    int16_t id;
    const uint8_t *name;            /* NULL or empty: no name */
    uint8_t attrs;
    Handle h;
};

static uint32_t plen(const uint8_t *p) { return p && p[0] ? (uint32_t)p[0] + 1 : 0; }

/* Bytes the name of reference entry r takes in the new map. */
static uint32_t name_len(struct rfile *f, uint32_t r, const struct edit *e)
{
    if (r == e->rename && e->new_name)
        return plen(e->new_name);
    uint32_t m = map_base(f);
    uint16_t no = rd16(m + r + 2);
    return no == 0xffff ? 0 : (uint32_t)rd8(m + rd16(m + M_NAMELIST) + no) + 1;
}

/* Put a name into the new map's name list; returns its offset (0xffff: none). */
static uint16_t put_name(uint32_t nm, uint32_t nl, uint32_t *np, const uint8_t *src, uint32_t n)
{
    if (!n)
        return 0xffff;
    memmove(G(nm + nl + *np), src, n);
    uint16_t off = (uint16_t)*np;
    *np += n;
    return off;
}

static void put_added(uint32_t dst, uint32_t nm, uint32_t nl, uint32_t *np, const struct edit *e)
{
    wr16(dst, (uint16_t)e->id);
    wr16(dst + 2, put_name(nm, nl, np, e->name, plen(e->name)));
    wr32(dst + 4, (uint32_t)e->attrs << 24);    /* no bytes on disk yet */
    wr32(dst + 8, e->h);
}

static bool rebuild(struct rfile *f, const struct edit *e)
{
    int ont = ntypes(f);
    int add_t = e->add ? find_type(f, e->type) : -1;
    bool new_type = e->add && add_t < 0;
    uint32_t nt = new_type, nr = e->add, names = e->add ? plen(e->name) : 0;
    for (int t = 0; t < ont; t++) {
        uint32_t k = t == add_t;
        for (int j = 0; j < entry_count(f, t); j++) {
            uint32_t r = ref_entry(f, t, j);
            if (r == e->drop)
                continue;
            k++;
            names += name_len(f, r, e);
        }
        nt += k > 0;
        nr += k;
    }
    uint32_t nl = M_NAMELIST + 2 + 2 + 8 * nt + REF_SIZE * nr;   /* the type list starts at 28 */
    if (nl - 28 > 0xffff || names > 0xffff) {
        res_err = addResFailed;                 /* past what the map's 16-bit offsets reach */
        return false;
    }
    THz saved = GetZone();
    SetZone(SystemZone());
    Handle nh = NewHandle((Size)(nl + names));
    SetZone(saved);
    if (!nh) {
        res_err = memFullErr;
        return false;
    }
    uint32_t om = map_base(f), nm = deref(nh);   /* (after the allocation: the old map may have moved) */
    memmove(G(nm), G(om), 28);                  /* header copy, next map, file ref, attributes */
    wr16(nm + M_ATTRS, rd16(nm + M_ATTRS) | mapChanged);
    wr16(nm + M_TYPELIST, 28);
    wr16(nm + M_NAMELIST, (uint16_t)nl);
    wr16(nm + 28, (uint16_t)(nt - 1));
    uint32_t te = 30, rl = 2 + 8 * nt, np = 0;  /* rl: offset of the next ref entry from the type list */
    for (int t = 0; t < ont; t++) {
        uint32_t first = rl;
        for (int j = 0; j < entry_count(f, t); j++) {
            uint32_t r = ref_entry(f, t, j);
            if (r == e->drop)
                continue;
            uint32_t dst = nm + 28 + rl;
            memmove(G(dst), G(om + r), REF_SIZE);
            if (r == e->rename)
                wr16(dst, (uint16_t)e->new_id);
            uint16_t no = rd16(om + r + 2);
            if (r == e->rename && e->new_name)
                wr16(dst + 2, put_name(nm, nl, &np, e->new_name, plen(e->new_name)));
            else if (no != 0xffff) {
                uint32_t s = om + rd16(om + M_NAMELIST) + no;
                wr16(dst + 2, put_name(nm, nl, &np, G(s), (uint32_t)rd8(s) + 1));
            }
            rl += REF_SIZE;
        }
        if (t == add_t) {
            put_added(nm + 28 + rl, nm, nl, &np, e);
            rl += REF_SIZE;
        }
        if (rl == first)
            continue;                           /* its last resource went */
        wr32(nm + te, entry_type(f, t));
        wr16(nm + te + 4, (uint16_t)((rl - first) / REF_SIZE - 1));
        wr16(nm + te + 6, (uint16_t)first);
        te += 8;
    }
    if (new_type) {
        put_added(nm + 28 + rl, nm, nl, &np, e);
        wr32(nm + te, e->type);
        wr16(nm + te + 4, 0);
        wr16(nm + te + 6, (uint16_t)rl);
    }
    DisposeHandle(f->map);
    f->map = nh;
    return true;
}

static void mark_map(struct rfile *f) { wr16(map_base(f) + M_ATTRS, rd16(map_base(f) + M_ATTRS) | mapChanged); }

/* A Pascal string copied out of memory that may move (NULL stays NULL). */
static const uint8_t *keep_name(uint8_t *buf, const uint8_t *name)
{
    if (!name)
        return NULL;
    memcpy(buf, name, (size_t)name[0] + 1);
    return buf;
}

void AddResource(Handle h, ResType type, int16_t id, const uint8_t *name)
{
    struct rfile *f = file(cur_ref);
    int16_t fr;
    uint32_t ref;
    if (!f || !h || locate(h, &fr, &ref)) {     /* nil, or already a resource */
        res_err = addResFailed;
        return;
    }
    uint8_t nb[256];
    struct edit e = { .add = true, .type = type, .id = id, .name = keep_name(nb, name), .attrs = resChanged, .h = h };
    if (!rebuild(f, &e))
        return;
    HSetRBit(h);
    HNoPurge(h);
    res_err = noErr;
}

void ChangedResource(Handle h)
{
    int16_t fr;
    uint32_t ref;
    if (!locate(h, &fr, &ref)) {
        res_err = resNotFound;
        return;
    }
    struct rfile *f = file(fr);
    uint32_t a = map_base(f) + ref + 4;
    if (rd8(a) & resProtected) {
        res_err = resAttrErr;
        return;
    }
    wr8(a, rd8(a) | resChanged);
    mark_map(f);
    HNoPurge(h);
    res_err = noErr;
}

void RemoveResource(Handle h)
{
    int16_t fr;
    uint32_t ref;
    if (!locate(h, &fr, &ref)) {
        res_err = rmvResFailed;
        return;
    }
    struct rfile *f = file(fr);
    if (rd8(map_base(f) + ref + 4) & resProtected) {
        res_err = rmvResFailed;
        return;
    }
    struct edit e = { .drop = ref };
    if (!rebuild(f, &e))
        return;
    HClrRBit(h);                                /* the handle is the caller's now */
    res_err = noErr;
}

void SetResInfo(Handle h, int16_t id, const uint8_t *name)
{
    int16_t fr;
    uint32_t ref;
    if (!locate(h, &fr, &ref)) {
        res_err = resNotFound;
        return;
    }
    struct rfile *f = file(fr);
    if (rd8(map_base(f) + ref + 4) & resProtected) {
        res_err = resAttrErr;
        return;
    }
    if (!name) {                                /* the id alone: in place */
        wr16(map_base(f) + ref, (uint16_t)id);
        mark_map(f);
        res_err = noErr;
        return;
    }
    uint8_t nb[256];
    struct edit e = { .rename = ref, .new_id = id, .new_name = keep_name(nb, name) };
    if (rebuild(f, &e))
        res_err = noErr;
}

void SetResAttrs(Handle h, int16_t attrs)
{
    int16_t fr;
    uint32_t ref;
    if (!locate(h, &fr, &ref)) {
        res_err = resNotFound;
        return;
    }
    struct rfile *f = file(fr);
    wr8(map_base(f) + ref + 4, (uint8_t)attrs);
    if (attrs & resChanged)
        HNoPurge(h);
    mark_map(f);
    res_err = noErr;
}

int16_t GetResFileAttrs(int16_t ref)
{
    struct rfile *f = file(ref == 0 ? sys_ref : ref);
    if (!f) {
        res_err = resFNotFound;
        return 0;
    }
    res_err = noErr;
    return (int16_t)rd16(map_base(f) + M_ATTRS);
}

void SetResFileAttrs(int16_t ref, int16_t attrs)
{
    struct rfile *f = file(ref == 0 ? sys_ref : ref);
    if (!f) {
        res_err = resFNotFound;
        return;
    }
    if (!f->io.write)
        attrs |= mapReadOnly;                   /* nowhere to write it */
    wr16(map_base(f) + M_ATTRS, (uint16_t)attrs);
    res_err = noErr;
}

static int16_t unique(ResType type, bool one)
{
    res_err = noErr;
    for (int id = 128; id <= 32767; id++) {
        bool used = false;
        for (int16_t r = cur_ref; r && !used; r = one ? 0 : below(r))
            used = find_ref(file(r), type, (int16_t)id, NULL) != 0;
        if (!used)
            return (int16_t)id;
    }
    return 0;
}

int16_t UniqueID(ResType type) { return unique(type, false); }

/* On the Mac, SetResPurge(true) has the Memory Manager write a changed
 * resource before purging it. Here changed resources are never purgeable
 * (ChangedResource and AddResource make them so), so there is nothing to
 * install. */
void SetResPurge(bool install) { (void)install; res_err = noErr; }
int16_t Unique1ID(ResType type) { return unique(type, true); }

/* The fork again: 256 bytes of header, every resource's length and bytes
 * (changed ones from their handles, the others from the old fork), then
 * the map with the new data offsets, no handles and no changed marks. */
void UpdateResFile(int16_t ref)
{
    struct rfile *f = file(ref == 0 ? sys_ref : ref);
    if (!f) {
        res_err = resFNotFound;
        return;
    }
    res_err = noErr;
    uint16_t fa = rd16(map_base(f) + M_ATTRS);
    bool dirty = fa & mapChanged;
    for (int t = 0; t < ntypes(f) && !dirty; t++)
        for (int j = 0; j < entry_count(f, t) && !dirty; j++)
            dirty = rd8(map_base(f) + ref_entry(f, t, j) + 4) & resChanged;
    if (!dirty || (fa & mapReadOnly))
        return;                                 /* nothing to write, or not allowed to */
    if (!f->io.write) {
        res_err = wrPermErr;
        return;
    }
    /* sizes first */
    uint64_t dlen = 0;
    for (int t = 0; t < ntypes(f); t++)
        for (int j = 0; j < entry_count(f, t); j++) {
            uint32_t r = ref_entry(f, t, j), m = map_base(f);
            uint32_t len;
            if (rd8(m + r + 4) & resChanged) {
                Handle h = rd32(m + r + 8);
                len = h && deref(h) ? (uint32_t)GetHandleSize(h) : 0;
            } else {
                uint8_t lb[4];
                if (f->io.read(f->io.ctx, f->data_off + (rd32(m + r + 4) & 0xffffff), lb, 4)) {
                    res_err = ioErr;
                    return;
                }
                len = be32(lb);
            }
            dlen += 4 + (uint64_t)len;
        }
    uint32_t mlen = (uint32_t)GetHandleSize(f->map);
    if (dlen > 0xffffff) {
        res_err = dskFulErr;                    /* past the 24-bit data offsets */
        return;
    }
    uint32_t total = 256 + (uint32_t)dlen + mlen;
    THz saved = GetZone();
    SetZone(SystemZone());
    Ptr buf = NewPtr((Size)total);
    SetZone(saved);
    if (!buf) {
        res_err = memFullErr;
        return;
    }
    memset(G(buf), 0, 256);
    uint32_t moff = 256 + (uint32_t)dlen, bm = buf + moff;
    memmove(G(bm), G(map_base(f)), mlen);
    uint32_t hdr[4] = { 256, moff, (uint32_t)dlen, mlen };
    for (int i = 0; i < 4; i++) {
        wr32(buf + 4 * (uint32_t)i, hdr[i]);
        wr32(bm + 4 * (uint32_t)i, hdr[i]);    /* the map starts with a copy of the header */
    }
    wr32(bm + 16, 0);                           /* next map handle */
    wr16(bm + M_FILEREF, 0);
    wr16(bm + M_ATTRS, fa & ~mapChanged);
    uint32_t d = 0;
    OSErr err = noErr;
    for (int t = 0; t < ntypes(f) && !err; t++)
        for (int j = 0; j < entry_count(f, t) && !err; j++) {
            uint32_t r = ref_entry(f, t, j), m = map_base(f);
            uint8_t attrs = rd8(m + r + 4);
            uint32_t len, at = buf + 256 + d;
            if (attrs & resChanged) {
                Handle h = rd32(m + r + 8);
                len = h && deref(h) ? (uint32_t)GetHandleSize(h) : 0;
                if (len)
                    memmove(G(at + 4), G(deref(h)), len);
            } else {
                uint32_t od = f->data_off + (rd32(m + r + 4) & 0xffffff);
                uint8_t lb[4];
                err = f->io.read(f->io.ctx, od, lb, 4) ? ioErr : noErr;
                len = be32(lb);
                if (!err && len && f->io.read(f->io.ctx, od + 4, G(at + 4), len))
                    err = ioErr;
            }
            wr32(at, len);
            wr32(bm + r, rd32(m + r));         /* id, name offset */
            wr32(bm + r + 4, (uint32_t)(attrs & ~resChanged) << 24 | d);
            wr32(bm + r + 8, 0);
            d += 4 + len;
        }
    if (!err)
        err = f->io.write(f->io.ctx, G(buf), total);
    if (!err) {                                 /* the map in memory follows the new fork */
        uint32_t m = map_base(f);
        for (int t = 0; t < ntypes(f); t++)
            for (int j = 0; j < entry_count(f, t); j++) {
                uint32_t r = ref_entry(f, t, j);
                wr32(m + r + 4, rd32(bm + r + 4));
            }
        wr16(m + M_ATTRS, fa & ~mapChanged);
        f->data_off = 256;
        f->data_len = (uint32_t)dlen;
        f->io.size = total;
    }
    DisposePtr(buf);
    res_err = err;
}

/* WriteResource writes the whole file (the map with it), which leaves the
 * resource's bytes on disk as the Mac's does. */
void WriteResource(Handle h)
{
    int16_t fr;
    uint32_t ref;
    if (!locate(h, &fr, &ref)) {
        res_err = resNotFound;
        return;
    }
    if (!(rd8(map_base(file(fr)) + ref + 4) & resChanged)) {
        res_err = noErr;
        return;
    }
    UpdateResFile(fr);
}

const uint8_t *res_bytes(ResType type, int16_t id, Size *len)
{
    Handle h = GetResource(type, id);
    if (!h || !deref(h))
        return NULL;
    if (len)
        *len = GetHandleSize(h);
    return HandleBytes(h);
}
