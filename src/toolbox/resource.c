/*
 * Resource Manager - original implementation (read-only for now).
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

#define MAX_FILES 16
#define M_FILEREF    20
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
    if (h && deref(h)) {
        res_err = noErr;
        return h;
    }
    uint8_t attrs = rd8(map_base(f) + ref + 4);
    uint32_t doff = rd32(map_base(f) + ref + 4) & 0xffffff;
    THz saved = GetZone();
    if ((attrs & resSysHeap) || fref == sys_ref)
        SetZone(SystemZone());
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
    res_err = noErr;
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
