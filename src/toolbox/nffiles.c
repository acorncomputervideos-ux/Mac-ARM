/*
 * The File Manager and Standard File for native applications (see
 * nffiles.h). Original code.
 *
 * The File Manager core works on guest memory, as 68k applications pass
 * it: an FSSpec is a 70-byte record, a call a parameter block. These
 * calls copy the application's structures into a short-lived guest block,
 * make the call, and copy the answer back; data read or written passes
 * through a guest buffer of at most CHUNK bytes at a time.
 */
#include "toolbox/nffiles.h"
#include "toolbox/filemgr.h"
#include "toolbox/stdfile.h"
#include "toolbox/memory.h"
#include "kprintf.h"
#include "heap.h"

#define FM_PATH_MAX 512

#define CHUNK (64 * 1024)

/* Mac record layouts (Inside Macintosh: Files) */
enum { SPEC_SIZE = 70, FINFO_SIZE = 16, PB_SIZE = 80 };
enum {
    pbResult = 16, pbRefNum = 24, pbMisc = 28, pbBuffer = 32, pbReqCount = 36, pbActCount = 40,
    pbPosMode = 44, pbPosOffset = 46,
};
enum { tClose = 0xA001, tRead = 0xA002, tWrite = 0xA003, tGetEOF = 0xA011, tSetEOF = 0xA012,
       tGetFPos = 0xA018, tSetFPos = 0xA044 };

static Ptr scratch(Size n)
{
    Ptr p = NewPtrClear(n);
    return p;
}

static void spec_out(const FSSpec *s, Ptr g)
{
    wr16(g, (uint16_t)s->vRefNum);
    wr32(g + 2, (uint32_t)s->parID);
    memcpy(G(g + 6), s->name, 64);
}

static void spec_in(Ptr g, FSSpec *s)
{
    s->vRefNum = (int16_t)rd16(g);
    s->parID = (int32_t)rd32(g + 2);
    memcpy(s->name, G(g + 6), 64);
}

/* A guest copy of *spec (and room after it), or 0. */
static Ptr spec_block(const FSSpec *spec, Size extra)
{
    Ptr g = scratch(SPEC_SIZE + extra);
    if (g && spec)
        spec_out(spec, g);
    return g;
}

OSErr FSMakeFSSpec(int16_t vRefNum, int32_t dirID, const uint8_t *fileName, FSSpec *spec)
{
    Ptr g = scratch(SPEC_SIZE + 256);
    if (!g)
        return fm_memFullErr;
    uint32_t name = 0;
    if (fileName) {
        name = g + SPEC_SIZE;
        memcpy(G(name), fileName, 1u + fileName[0]);
    }
    OSErr e = fm_make_spec(proc_fm(), vRefNum, dirID, name, g);
    if (e == noErr || e == fnfErr)
        spec_in(g, spec);
    DisposePtr(g);
    return e;
}

static OSErr open_fork(const FSSpec *spec, bool rsrc, int8_t perm, int16_t *ref)
{
    Ptr g = spec_block(spec, 0);
    if (!g)
        return fm_memFullErr;
    OSErr e = fm_spec_open(proc_fm(), g, rsrc, perm, ref);
    DisposePtr(g);
    return e;
}

OSErr FSpOpenDF(const FSSpec *spec, int8_t permission, int16_t *refNum) { return open_fork(spec, false, permission, refNum); }
OSErr FSpOpenRF(const FSSpec *spec, int8_t permission, int16_t *refNum) { return open_fork(spec, true, permission, refNum); }

OSErr FSpCreate(const FSSpec *spec, OSType creator, OSType fileType, int16_t scriptTag)
{
    (void)scriptTag;
    Ptr g = spec_block(spec, 0);
    if (!g)
        return fm_memFullErr;
    OSErr e = fm_spec_create(proc_fm(), g, creator, fileType);
    DisposePtr(g);
    return e;
}

OSErr FSpDelete(const FSSpec *spec)
{
    Ptr g = spec_block(spec, 0);
    if (!g)
        return fm_memFullErr;
    OSErr e = fm_spec_delete(proc_fm(), g);
    DisposePtr(g);
    return e;
}

OSErr FSpRename(const FSSpec *spec, const uint8_t *newName)
{
    Ptr g = spec_block(spec, 256);
    if (!g)
        return fm_memFullErr;
    memcpy(G(g + SPEC_SIZE), newName, 1u + newName[0]);
    OSErr e = fm_spec_rename(proc_fm(), g, g + SPEC_SIZE);
    DisposePtr(g);
    return e;
}

OSErr FSpGetFInfo(const FSSpec *spec, FInfo *fi)
{
    Ptr g = spec_block(spec, FINFO_SIZE);
    if (!g)
        return fm_memFullErr;
    uint32_t f = g + SPEC_SIZE;
    OSErr e = fm_spec_get_finfo(proc_fm(), g, f);
    if (e == noErr) {
        fi->fdType = rd32(f);
        fi->fdCreator = rd32(f + 4);
        fi->fdFlags = rd16(f + 8);
        fi->fdLocation.v = (int16_t)rd16(f + 10);
        fi->fdLocation.h = (int16_t)rd16(f + 12);
        fi->fdFldr = (int16_t)rd16(f + 14);
    }
    DisposePtr(g);
    return e;
}

OSErr FSpSetFInfo(const FSSpec *spec, const FInfo *fi)
{
    Ptr g = spec_block(spec, FINFO_SIZE);
    if (!g)
        return fm_memFullErr;
    uint32_t f = g + SPEC_SIZE;
    wr32(f, fi->fdType);
    wr32(f + 4, fi->fdCreator);
    wr16(f + 8, fi->fdFlags);
    wr16(f + 10, (uint16_t)fi->fdLocation.v);
    wr16(f + 12, (uint16_t)fi->fdLocation.h);
    wr16(f + 14, (uint16_t)fi->fdFldr);
    OSErr e = fm_spec_set_finfo(proc_fm(), g, f);
    DisposePtr(g);
    return e;
}

/* A parameter-block call on an open file. */
static OSErr pb_call(uint16_t trap, int16_t ref, void (*fill)(Ptr pb, void *ctx), void (*take)(Ptr pb, void *ctx),
                     void *ctx)
{
    Ptr pb = scratch(PB_SIZE);
    if (!pb)
        return fm_memFullErr;
    wr16(pb + pbRefNum, (uint16_t)ref);
    if (fill)
        fill(pb, ctx);
    OSErr e = fm_call(proc_fm(), trap, pb, 0);
    if (take)
        take(pb, ctx);
    DisposePtr(pb);
    return e;
}

/* FSRead and FSWrite: through a guest buffer, CHUNK bytes at a time. */
static OSErr transfer(bool write, int16_t ref, int32_t *count, uint8_t *buf)
{
    if (*count < 0)
        return fm_paramErr;
    int32_t want = *count, done = 0;
    Ptr pb = scratch(PB_SIZE);
    Ptr data = scratch(MIN(want, CHUNK) ? MIN(want, CHUNK) : 1);
    OSErr e = pb && data ? noErr : fm_memFullErr;
    while (e == noErr && done < want) {
        int32_t n = MIN(want - done, CHUNK);
        memset(G(pb), 0, PB_SIZE);
        wr16(pb + pbRefNum, (uint16_t)ref);
        wr32(pb + pbBuffer, data);
        wr32(pb + pbReqCount, (uint32_t)n);
        wr16(pb + pbPosMode, fsAtMark);
        if (write)
            memcpy(G(data), buf + done, (size_t)n);
        e = fm_call(proc_fm(), write ? tWrite : tRead, pb, 0);
        int32_t got = (int32_t)rd32(pb + pbActCount);
        if (!write && got > 0)
            memcpy(buf + done, G(data), (size_t)got);
        done += got;
        if (got < n)
            break;
    }
    if (pb)
        DisposePtr(pb);
    if (data)
        DisposePtr(data);
    *count = done;
    return e;
}

OSErr FSRead(int16_t refNum, int32_t *count, void *buffPtr) { return transfer(false, refNum, count, buffPtr); }
OSErr FSWrite(int16_t refNum, int32_t *count, const void *buffPtr)
{
    return transfer(true, refNum, count, (uint8_t *)(uintptr_t)buffPtr);
}

OSErr FSClose(int16_t refNum) { return pb_call(tClose, refNum, NULL, NULL, NULL); }

static void put_misc(Ptr pb, void *ctx) { wr32(pb + pbMisc, (uint32_t)*(int32_t *)ctx); }
static void get_misc(Ptr pb, void *ctx) { *(int32_t *)ctx = (int32_t)rd32(pb + pbMisc); }
static void get_pos(Ptr pb, void *ctx) { *(int32_t *)ctx = (int32_t)rd32(pb + pbPosOffset); }

OSErr GetEOF(int16_t refNum, int32_t *logEOF) { return pb_call(tGetEOF, refNum, NULL, get_misc, logEOF); }
OSErr SetEOF(int16_t refNum, int32_t logEOF) { return pb_call(tSetEOF, refNum, put_misc, NULL, &logEOF); }
OSErr GetFPos(int16_t refNum, int32_t *filePos) { return pb_call(tGetFPos, refNum, NULL, get_pos, filePos); }

struct setpos { int16_t mode; int32_t off; };
static void put_pos(Ptr pb, void *ctx)
{
    struct setpos *s = ctx;
    wr16(pb + pbPosMode, (uint16_t)s->mode);
    wr32(pb + pbPosOffset, (uint32_t)s->off);
}

OSErr SetFPos(int16_t refNum, int16_t posMode, int32_t posOff)
{
    struct setpos s = { posMode, posOff };
    return pb_call(tSetFPos, refNum, put_pos, NULL, &s);
}

/* ---- Standard File ---- */
static void reply_from(const struct sf_reply *out, StandardFileReply *reply)
{
    memset(reply, 0, sizeof *reply);
    reply->sfGood = out->good;
    reply->sfReplacing = out->replacing;
    reply->sfType = out->type;
    reply->sfFlags = (int16_t)out->flags;
    reply->sfScript = 0;                        /* Roman */
    if (!out->good)
        return;
    int16_t vref;
    int32_t par;
    uint8_t name[64];
    OSErr e = fm_path_spec(out->path, &vref, &par, name);
    if (e != noErr && e != fnfErr) {            /* fnfErr: Save, a file that isn't there yet */
        reply->sfGood = false;
        return;
    }
    reply->sfFile.vRefNum = vref;
    reply->sfFile.parID = par;
    memcpy(reply->sfFile.name, name, 64);
}

void StandardGetFile(void *fileFilter, int16_t numTypes, const OSType *typeList, StandardFileReply *reply)
{
    (void)fileFilter;
    static struct sf_reply out;                 /* big: not on the application's stack */
    struct sf_request rq = { 0 };
    rq.ntypes = numTypes < 0 || !typeList ? -1 : numTypes;
    rq.types = typeList;
    rq.documents = numTypes >= -1;              /* -2: programs too (to send one to another computer) */
    sf_run(proc_fm(), &rq, &out);
    reply_from(&out, reply);
}

void StandardPutFile(const uint8_t *prompt, const uint8_t *defaultName, StandardFileReply *reply)
{
    static struct sf_reply out;
    struct sf_request rq = { 0 };
    rq.put = true;
    rq.prompt = prompt;
    rq.name = defaultName;
    rq.documents = true;
    sf_run(proc_fm(), &rq, &out);
    reply_from(&out, reply);
}

/* ---- Ninefold: folders by index, paths ---- */

static struct {
    char path[FM_PATH_MAX];
    struct fm_item *items;
    int n;
} lst;

OSErr NFSpecToPath(const FSSpec *spec, char *path, int cap)
{
    Ptr g = spec_block(spec, 0);
    if (!g)
        return fm_memFullErr;
    OSErr e = fm_spec_path(proc_fm(), g, path, cap);
    DisposePtr(g);
    return e;
}

OSErr NFPathToSpec(const char *path, FSSpec *spec)
{
    int16_t vref;
    int32_t par;
    uint8_t name[64];
    OSErr e = fm_path_spec(path, &vref, &par, name);
    if (e != noErr && e != fnfErr)
        return e;
    spec->vRefNum = vref;
    spec->parID = par;
    memcpy(spec->name, name, 64);
    return e;
}

OSErr NFGetIndItem(const FSSpec *folder, int16_t index, NFCatItem *item)
{
    if (index < 1)
        return fm_paramErr;
    char path[FM_PATH_MAX];
    OSErr pe = NFSpecToPath(folder, path, sizeof path);
    if (pe != noErr)
        return pe;
    if (index == 1 || !lst.items || strcmp(path, lst.path)) {   /* another folder: read it */
        if (lst.items)
            kfree(lst.items);
        lst.items = NULL;
        lst.n = fm_list(path, &lst.items);
        if (lst.n < 0) {
            lst.n = 0;
            return dirNFErr;
        }
        memcpy(lst.path, path, sizeof lst.path);
    }
    if (index > lst.n)
        return fnfErr;
    const struct fm_item *it = &lst.items[index - 1];
    int len = (int)strlen(lst.path);
    char child[FM_PATH_MAX];
    if (len + 2 + (int)strlen(it->d.name) >= (int)sizeof child)
        return bdNamErr;
    memcpy(child, lst.path, (size_t)len);
    child[len] = '/';
    memcpy(child + len + 1, it->d.name, strlen(it->d.name) + 1);
    OSErr e = NFPathToSpec(child, &item->spec);
    if (e != noErr)
        return e;
    item->isFolder = it->d.dir;
    item->dataSize = it->d.size > 0x7FFFFFFF ? 0x7FFFFFFF : (int32_t)it->d.size;
    item->fdType = it->d.type;
    item->fdCreator = it->d.creator;
    return noErr;
}

OSErr FSpDirCreate(const FSSpec *spec, int16_t scriptTag, int32_t *createdDirID)
{
    (void)scriptTag;
    Ptr g = spec_block(spec, 0);
    if (!g)
        return fm_memFullErr;
    int32_t dir = 0;
    OSErr e = fm_spec_dir_create(proc_fm(), g, &dir);
    DisposePtr(g);
    if (createdDirID)
        *createdDirID = dir;
    return e;
}
