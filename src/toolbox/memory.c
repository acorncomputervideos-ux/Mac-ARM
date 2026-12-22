/*
 * Memory Manager - original implementation. See memory.h for the zone and
 * block layouts (from "Inside Macintosh: Memory", 32-bit zones).
 *
 * Allocation is first-fit. When a request does not fit, the zone is
 * compacted (unlocked relocatable blocks slide down towards the start,
 * their master pointers are updated), then purgeable blocks are purged and
 * the zone compacted again. Locked and nonrelocatable blocks never move.
 */
#include "toolbox/memory.h"
#include "kprintf.h"

uint8_t *guest_mem;
uint32_t guest_size;
uint32_t guest_faults, guest_fault_addr;

void guest_fault(uint32_t a)
{
    guest_faults++;
    guest_fault_addr = a;
#if defined(__aarch64__) && !__STDC_HOSTED__
    /* who did it, for the log: this function's callers, by their frames */
    static uint32_t told;
    if (told >= 12)
        return;
    told++;
    kprintf("memory: no such address $%08x, used at", (unsigned)a);
    const uintptr_t *fp = __builtin_frame_address(0);
    for (int i = 0; i < 9 && fp && !((uintptr_t)fp & 15); i++) {
        kprintf(" %lx", (unsigned long)fp[1] - 4);
        const uintptr_t *up = (const uintptr_t *)fp[0];
        if (up <= fp || (uintptr_t)up - (uintptr_t)fp > 65536)
            break;
        fp = up;
    }
    kprintf("\n");
#endif
}

/* zone header fields */
#define Z_BKLIM      0
#define Z_HFSTFREE   8
#define Z_ZCBFREE   12
#define Z_GZPROC    16
#define Z_MOREMAST  20
#define Z_CNTHANDLES 34
#define Z_PURGEPROC 40
#define Z_ALLOCPTR  48
#define Z_HEAPDATA  52

/* block header fields */
#define B_TAG     0
#define B_FLAGS   1
#define B_SIZECOR 3
#define B_SIZE    4
#define B_REL     8
#define HDR      12
#define MIN_BLOCK 16

#define MASTERS    0x01                         /* B_FLAGS of a block of master pointers */
#define TAG_FREE   0x00
#define TAG_NONREL 0x40
#define TAG_REL    0x80

#define MAX_ZONES 80                    /* the system's, one for each program, and those programs make (24 until 0.83) */
static THz zones[MAX_ZONES];
static int nzones;
static THz cur_zone, sys_zone, appl_zone;
static OSErr mem_err;
uint32_t mm_bad_calls, mm_bad_addr, mm_bad_total;

OSErr MemError(void) { return mem_err; }
THz GetZone(void) { return cur_zone; }
void SetZone(THz z) { cur_zone = z; }
THz SystemZone(void) { return sys_zone; }
THz ApplicationZone(void) { return appl_zone ? appl_zone : cur_zone; }
void mm_set_appl_zone(THz z) { appl_zone = z; }

void guest_init(void *mem, uint32_t size)
{
    guest_mem = mem;
    guest_size = size;
    nzones = 0;
    cur_zone = sys_zone = appl_zone = 0;
    guest_faults = guest_fault_addr = mm_bad_calls = mm_bad_addr = 0;
}

/* ---- block helpers ---- */
static inline uint32_t bsize(uint32_t b) { return rd32(b + B_SIZE); }
static inline uint8_t btag(uint32_t b) { return rd8(b + B_TAG) & 0xc0; }
static inline uint32_t bklim(THz z) { return rd32(z + Z_BKLIM); }
static inline uint32_t phys_for(Size n) { uint32_t p = HDR + (((uint32_t)n + 3) & ~3u); return p < MIN_BLOCK ? MIN_BLOCK : p; }
static inline Size logical(uint32_t b) { return (Size)(bsize(b) - HDR - rd8(b + B_SIZECOR)); }

static void set_free(uint32_t b, uint32_t size)
{
    wr8(b + B_TAG, TAG_FREE);
    wr8(b + B_FLAGS, 0);
    wr8(b + 2, 0);
    wr8(b + B_SIZECOR, 0);
    wr32(b + B_SIZE, size);
    wr32(b + B_REL, 0);
}

static void add_free(THz z, int32_t delta) { wr32(z + Z_ZCBFREE, rd32(z + Z_ZCBFREE) + (uint32_t)delta); }

/* Merge the free blocks that follow free block b into it. */
static uint32_t coalesce(THz z, uint32_t b)
{
    uint32_t lim = bklim(z), size = bsize(b);
    while (b + size < lim && btag(b + size) == TAG_FREE)
        size += bsize(b + size);
    wr32(b + B_SIZE, size);
    return size;
}

/* Turn free block b into an allocated block of `phys` bytes for `n` logical
 * bytes, splitting off the rest if it is big enough to be a block. */
static void take(THz z, uint32_t b, uint32_t phys, Size n, uint8_t tag)
{
    uint32_t size = bsize(b);
    if (size - phys >= MIN_BLOCK)
        set_free(b + phys, size - phys);
    else
        phys = size;
    wr8(b + B_TAG, tag);
    wr8(b + B_FLAGS, 0);
    wr8(b + 2, 0);
    wr8(b + B_SIZECOR, (uint8_t)(phys - HDR - (uint32_t)n));
    wr32(b + B_SIZE, phys);
    wr32(b + B_REL, 0);
    add_free(z, -(int32_t)phys);
}

static void free_block(THz z, uint32_t b)
{
    uint32_t size = bsize(b);
    set_free(b, size);
    add_free(z, (int32_t)size);
}

static uint32_t find_free(THz z, uint32_t phys)
{
    uint32_t lim = bklim(z);
    for (uint32_t b = z + Z_HEAPDATA; b < lim; b += bsize(b))
        if (btag(b) == TAG_FREE && coalesce(z, b) >= phys)
            return b;
    return 0;
}

static bool fixed(uint32_t b)
{
    uint8_t t = btag(b);
    return t == TAG_NONREL || (t == TAG_REL && (rd8(b + B_FLAGS) & kHandleLockedMask));
}

/* Slide unlocked relocatable blocks down over free space. Returns the
 * physical size of the largest free block afterwards. */
static uint32_t compact(THz z)
{
    uint32_t lim = bklim(z), dest = 0, largest = 0;
    for (uint32_t b = z + Z_HEAPDATA; b < lim;) {
        uint32_t size = bsize(b);
        if (btag(b) == TAG_FREE) {
            if (!dest)
                dest = b;
        } else if (!fixed(b)) {
            if (dest) {
                memmove(G(dest), G(b), size);
                wr32(z + rd32(dest + B_REL), dest + HDR);   /* update master pointer */
                dest += size;
            }
        } else if (dest) {
            set_free(dest, b - dest);
            largest = MAX(largest, b - dest);
            dest = 0;
        }
        b += size;
    }
    if (dest) {
        set_free(dest, lim - dest);
        largest = MAX(largest, lim - dest);
    }
    for (uint32_t b = z + Z_HEAPDATA; b < lim; b += bsize(b))
        if (btag(b) == TAG_FREE)
            largest = MAX(largest, coalesce(z, b));
    return largest;
}

static void purge(THz z)
{
    uint32_t lim = bklim(z);
    for (uint32_t b = z + Z_HEAPDATA; b < lim; b += bsize(b)) {
        if (btag(b) != TAG_REL)
            continue;
        uint8_t f = rd8(b + B_FLAGS);
        if ((f & kHandlePurgeableMask) && !(f & kHandleLockedMask)) {
            wr32(z + rd32(b + B_REL), 0);       /* the handle becomes empty */
            free_block(z, b);
        }
    }
}

static uint32_t alloc(THz z, Size n, uint8_t tag)
{
    if (n < 0 || (uint32_t)n > guest_size)
        return 0;
    uint32_t phys = phys_for(n), b;
    if ((b = find_free(z, phys)) || (compact(z) >= phys && (b = find_free(z, phys))))
        goto ok;
    purge(z);
    if (compact(z) >= phys && (b = find_free(z, phys)))
        goto ok;
    return 0;
ok:
    take(z, b, phys, n, tag);
    return b;
}

/* ---- zones ---- */
static THz zone_of_addr(uint32_t a)
{
    for (int i = nzones - 1; i >= 0; i--)       /* innermost first: a zone may sit in another's block */
        if (a >= zones[i] && a < bklim(zones[i]))
            return zones[i];
    return 0;
}

THz HandleZone(Handle h)
{
    THz z = zone_of_addr(h);
    mem_err = z ? noErr : memAdrErr;
    return z;
}

THz PtrZone(Ptr p)
{
    THz z = zone_of_addr(p);
    mem_err = z ? noErr : memAdrErr;
    return z;
}

static bool more_masters(THz z)
{
    int n = (int16_t)rd16(z + Z_MOREMAST);
    if (n <= 0)
        n = 32;
    uint32_t b = alloc(z, n * 4, TAG_NONREL);
    if (!b)
        return false;
    wr32(b + B_REL, z);
    wr8(b + B_FLAGS, MASTERS);                  /* not a pointer anyone may dispose of */
    uint32_t first = b + HDR, head = rd32(z + Z_HFSTFREE);
    for (int i = n - 1; i >= 0; i--) {
        wr32(first + 4 * (uint32_t)i, head);
        head = first + 4 * (uint32_t)i;
    }
    wr32(z + Z_HFSTFREE, head);
    return true;
}

void zone_forget(THz z)
{
    for (int i = 0; i < nzones; i++)
        if (zones[i] == z) {
            for (int j = i + 1; j < nzones; j++)
                zones[j - 1] = zones[j];
            nzones--;
            break;
        }
    if (cur_zone == z)
        cur_zone = sys_zone;
    if (appl_zone == z)
        appl_zone = 0;
}

bool zone_is(THz z)
{
    for (int i = 0; i < nzones; i++)
        if (zones[i] == z)
            return true;
    return false;
}

Size zone_used(THz z)
{
    return (Size)(bklim(z) - (z + Z_HEAPDATA) - rd32(z + Z_ZCBFREE));
}

void MoreMasters(void)
{
    mem_err = more_masters(cur_zone) ? noErr : memFullErr;
}

THz InitZone(uint32_t start, uint32_t limit, int16_t cMoreMasters)
{
    start = (start + 3) & ~3u;
    limit &= ~3u;
    if (nzones == MAX_ZONES || limit < start + Z_HEAPDATA + HDR + 256) {
        mem_err = memFullErr;
        return 0;
    }
    THz z = start;
    memset(G(z), 0, Z_HEAPDATA);
    uint32_t lim = limit - HDR;                  /* trailer block */
    wr32(z + Z_BKLIM, lim);
    wr16(z + Z_MOREMAST, (uint16_t)cMoreMasters);
    wr32(z + Z_ALLOCPTR, z + Z_HEAPDATA);
    set_free(z + Z_HEAPDATA, lim - (z + Z_HEAPDATA));
    wr32(z + Z_ZCBFREE, lim - (z + Z_HEAPDATA));
    wr8(lim + B_TAG, TAG_NONREL);                /* trailer: header only */
    wr32(lim + B_SIZE, HDR);
    wr32(lim + B_REL, z);
    zones[nzones++] = z;
    if (!sys_zone)
        sys_zone = z;
    if (!cur_zone)
        cur_zone = z;
    more_masters(z);
    mem_err = noErr;
    return z;
}

/* ---- handles ---- */
/* ---- checking what callers pass (R3) ----
 * A program can hand the Memory Manager anything: a handle it already
 * disposed of, a pointer into the middle of a block, a random number.
 * On a Mac that corrupted the heap; here every handle and pointer is
 * checked against the block it names before anything is changed, and a
 * bad one is refused (memWZErr, or nilHandleErr for nil) and counted in
 * mm_bad_calls. */
static void bad(uint32_t a)
{
    mm_bad_calls++;
    mm_bad_total++;
    mm_bad_addr = a;
}

static bool on_free_list(THz z, Handle h)
{
    uint32_t n = 0;
    for (uint32_t m = rd32(z + Z_HFSTFREE); m; m = rd32(m)) {
        if (m == h)
            return true;
        if (++n > (1u << 20) || zone_of_addr(m) != z)
            break;
    }
    return false;
}

/* Is h in one of z's blocks of master pointers? (Walks the zone: only
 * for empty handles, which have no block to check against.) */
static bool in_masters(THz z, uint32_t h)
{
    uint32_t lim = bklim(z);
    for (uint32_t b = z + Z_HEAPDATA; b < lim;) {
        uint32_t n = bsize(b);
        if (n < MIN_BLOCK || b + n > lim)
            return false;
        if (h < b + n)
            return h >= b + HDR && btag(b) == TAG_NONREL && rd8(b + B_FLAGS) == MASTERS;
        b += n;
    }
    return false;
}

/* Is h a handle (a master pointer in use)? Its zone and its block (0 if
 * it is empty). */
static bool hvalid(Handle h, THz *zp, uint32_t *bp)
{
    *bp = 0;
    if (!h || (h & 3) || h >= guest_size - 4)
        return false;
    THz z = zone_of_addr(h);
    if (!z || h < z + Z_HEAPDATA)
        return false;
    if (zp)
        *zp = z;
    uint32_t p = rd32(h);
    if (!p)
        return in_masters(z, h) && !on_free_list(z, h);
    uint32_t b = p - HDR;
    if ((p & 3) || p < z + Z_HEAPDATA + HDR || p >= bklim(z) || btag(b) != TAG_REL ||
        z + rd32(b + B_REL) != h || bsize(b) < MIN_BLOCK || b + bsize(b) > bklim(z))
        return false;
    *bp = b;
    return true;
}

/* The block of a handle that is not empty, or 0 (mem_err set). */
static uint32_t hblock(Handle h)
{
    uint32_t b;
    if (!hvalid(h, NULL, &b)) {
        if (h)
            bad(h);
        return 0;
    }
    return b;
}

/* Does block b hold a zone (a heap inside it)? Such a block is the
 * Process Manager's to free, never a program's. */
static bool holds_zone(uint32_t b)
{
    for (int i = 0; i < nzones; i++)
        if (zones[i] >= b && zones[i] < b + bsize(b))
            return true;
    return false;
}

/* Is p a nonrelocatable block a program may resize or dispose of? Its
 * zone and block. */
static bool pvalid(Ptr p, THz *zp, uint32_t *bp)
{
    if (!p || (p & 3) || p < HDR || p >= guest_size)
        return false;
    uint32_t b = p - HDR;
    THz z = zone_of_addr(b);
    if (!z || b < z + Z_HEAPDATA || btag(b) != TAG_NONREL || rd32(b + B_REL) != z ||
        rd8(b + B_FLAGS) == MASTERS || bsize(b) < MIN_BLOCK || b + bsize(b) > bklim(z) || holds_zone(b))
        return false;
    *zp = z;
    *bp = b;
    return true;
}

static Handle new_handle(Size n, bool clear)
{
    THz z = cur_zone;
    if (!rd32(z + Z_HFSTFREE) && !more_masters(z)) {
        mem_err = memFullErr;
        return 0;
    }
    Handle h = rd32(z + Z_HFSTFREE);
    wr32(z + Z_HFSTFREE, rd32(h));
    wr32(h, 0);
    uint32_t b = alloc(z, n, TAG_REL);
    if (!b) {
        wr32(h, rd32(z + Z_HFSTFREE));
        wr32(z + Z_HFSTFREE, h);
        mem_err = memFullErr;
        return 0;
    }
    wr32(b + B_REL, h - z);
    wr32(h, b + HDR);
    if (clear)
        memset(G(b + HDR), 0, (size_t)n);
    wr16(z + Z_CNTHANDLES, (uint16_t)(rd16(z + Z_CNTHANDLES) + 1));
    mem_err = noErr;
    return h;
}

Handle NewHandle(Size n) { return new_handle(n, false); }
Handle NewHandleClear(Size n) { return new_handle(n, true); }

Handle NewEmptyHandle(void)
{
    THz z = cur_zone;
    if (!rd32(z + Z_HFSTFREE) && !more_masters(z)) {
        mem_err = memFullErr;
        return 0;
    }
    Handle h = rd32(z + Z_HFSTFREE);
    wr32(z + Z_HFSTFREE, rd32(h));
    wr32(h, 0);
    mem_err = noErr;
    return h;
}

void DisposeHandle(Handle h)
{
    THz z;
    uint32_t b;
    if (!hvalid(h, &z, &b)) {
        if (h)
            bad(h);
        mem_err = h ? memWZErr : nilHandleErr;
        return;
    }
    if (b) {
        free_block(z, b);
        wr16(z + Z_CNTHANDLES, (uint16_t)(rd16(z + Z_CNTHANDLES) - 1));
    }
    wr32(h, rd32(z + Z_HFSTFREE));
    wr32(z + Z_HFSTFREE, h);
    mem_err = noErr;
}

Size GetHandleSize(Handle h)
{
    uint32_t b = hblock(h);
    if (!b) {
        mem_err = nilHandleErr;
        return 0;
    }
    mem_err = noErr;
    return logical(b);
}

/* Resize block b in place if possible. */
static bool resize_in_place(THz z, uint32_t b, Size n)
{
    uint32_t phys = bsize(b), need = phys_for(n);
    if (need <= phys) {
        if (phys - need >= MIN_BLOCK) {
            set_free(b + need, phys - need);
            add_free(z, (int32_t)(phys - need));
            if (b + phys < bklim(z) && btag(b + phys) == TAG_FREE)
                coalesce(z, b + need);
            phys = need;
            wr32(b + B_SIZE, phys);
        }
        wr8(b + B_SIZECOR, (uint8_t)(phys - HDR - (uint32_t)n));
        return true;
    }
    uint32_t next = b + phys;
    if (next >= bklim(z) || btag(next) != TAG_FREE)
        return false;
    uint32_t avail = phys + coalesce(z, next);
    if (avail < need)
        return false;
    uint32_t nsize = bsize(next);
    add_free(z, -(int32_t)nsize);
    if (avail - need >= MIN_BLOCK) {
        set_free(b + need, avail - need);
        add_free(z, (int32_t)(avail - need));
    } else {
        need = avail;
    }
    wr32(b + B_SIZE, need);
    wr8(b + B_SIZECOR, (uint8_t)(need - HDR - (uint32_t)n));
    return true;
}

void SetHandleSize(Handle h, Size n)
{
    THz z = 0;
    uint32_t b = 0;
    bool ok = hvalid(h, &z, &b);
    if (!ok && h)
        bad(h);
    if (!b || n < 0) {
        mem_err = !ok && h ? memWZErr : !b ? nilHandleErr : memAdrErr;
        return;
    }
    mem_err = noErr;
    if (resize_in_place(z, b, n))
        return;
    uint8_t flags = rd8(b + B_FLAGS);
    if (flags & kHandleLockedMask) {
        mem_err = memFullErr;
        return;
    }
    /* Move it: lock it while allocating so compaction leaves it alone. */
    for (int attempt = 0; attempt < 2; attempt++) {
        b = hblock(h);
        wr8(b + B_FLAGS, flags | kHandleLockedMask);
        uint32_t nb = alloc(z, n, TAG_REL);
        b = hblock(h);
        wr8(b + B_FLAGS, flags);
        if (nb) {
            memmove(G(nb + HDR), G(b + HDR), (size_t)logical(b));
            wr8(nb + B_FLAGS, flags);
            wr32(nb + B_REL, rd32(b + B_REL));
            free_block(z, b);
            wr32(h, nb + HDR);
            return;
        }
        /* Unlocked, compaction may free the space just after it. */
        compact(z);
        if (resize_in_place(z, hblock(h), n))
            return;
    }
    mem_err = memFullErr;
}

void EmptyHandle(Handle h)
{
    THz z;
    uint32_t b;
    if (!hvalid(h, &z, &b)) {
        if (h)
            bad(h);
        mem_err = h ? memWZErr : nilHandleErr;
        return;
    }
    if (b) {
        if (rd8(b + B_FLAGS) & kHandleLockedMask) {
            mem_err = memPurErr;
            return;
        }
        free_block(z, b);
        wr16(z + Z_CNTHANDLES, (uint16_t)(rd16(z + Z_CNTHANDLES) - 1));
        wr32(h, 0);
    }
    mem_err = noErr;
}

void ReallocateHandle(Handle h, Size n)
{
    THz z;
    uint32_t b;
    if (!hvalid(h, &z, &b) || n < 0) {
        if (h && n >= 0)
            bad(h);
        mem_err = h ? memWZErr : nilHandleErr;
        return;
    }
    if (b && (rd8(b + B_FLAGS) & kHandleLockedMask)) {
        mem_err = memLockedErr;
        return;
    }
    EmptyHandle(h);
    THz saved = cur_zone;
    cur_zone = z;
    b = alloc(z, n, TAG_REL);
    cur_zone = saved;
    if (!b) {
        mem_err = memFullErr;
        return;
    }
    wr32(b + B_REL, h - z);
    wr32(h, b + HDR);
    wr16(z + Z_CNTHANDLES, (uint16_t)(rd16(z + Z_CNTHANDLES) + 1));
    mem_err = noErr;
}

Handle RecoverHandle(Ptr p)
{
    uint32_t b = p - HDR, x;
    THz z = p >= HDR ? zone_of_addr(b) : 0;
    Handle h = z && btag(b) == TAG_REL ? z + rd32(b + B_REL) : 0;
    if (!h || !hvalid(h, NULL, &x) || x != b) {
        mem_err = memAdrErr;
        return 0;
    }
    mem_err = noErr;
    return h;
}

static void set_flag(Handle h, uint8_t set, uint8_t clr)
{
    uint32_t b = hblock(h);
    if (!b) {
        mem_err = nilHandleErr;
        return;
    }
    wr8(b + B_FLAGS, (uint8_t)((rd8(b + B_FLAGS) & ~clr) | set));
    mem_err = noErr;
}

void HLock(Handle h)    { set_flag(h, kHandleLockedMask, 0); }
void HUnlock(Handle h)  { set_flag(h, 0, kHandleLockedMask); }
void HPurge(Handle h)   { set_flag(h, kHandlePurgeableMask, 0); }
void HNoPurge(Handle h) { set_flag(h, 0, kHandlePurgeableMask); }
void HSetRBit(Handle h) { set_flag(h, kHandleIsResourceMask, 0); }
void HClrRBit(Handle h) { set_flag(h, 0, kHandleIsResourceMask); }
void HSetState(Handle h, uint8_t f) { set_flag(h, f & 0xe0, 0xe0); }

uint8_t HGetState(Handle h)
{
    uint32_t b = hblock(h);
    mem_err = b ? noErr : nilHandleErr;
    return b ? rd8(b + B_FLAGS) & 0xe0 : 0;
}

void MoveHHi(Handle h)
{
    THz z = HandleZone(h);
    uint32_t b = hblock(h);
    if (!b) {
        mem_err = nilHandleErr;
        return;
    }
    if (rd8(b + B_FLAGS) & kHandleLockedMask) {
        mem_err = memLockedErr;
        return;
    }
    uint32_t phys = bsize(b), best = 0, lim = bklim(z);
    for (uint32_t f = b + phys; f < lim; f += bsize(f))
        if (btag(f) == TAG_FREE && coalesce(z, f) >= phys)
            best = f;                           /* highest one that fits */
    mem_err = noErr;
    if (!best)
        return;
    uint32_t fsize = bsize(best), nb;
    if (fsize - phys >= MIN_BLOCK) {
        nb = best + fsize - phys;
        wr32(best + B_SIZE, fsize - phys);
    } else {
        nb = best;
        phys = fsize;
    }
    add_free(z, -(int32_t)phys);
    memmove(G(nb), G(b), bsize(b));
    if (phys != bsize(b)) {                     /* absorbed a small remainder */
        wr8(nb + B_SIZECOR, (uint8_t)(rd8(nb + B_SIZECOR) + phys - bsize(b)));
        wr32(nb + B_SIZE, phys);
    }
    free_block(z, b);
    wr32(h, nb + HDR);
}

void HLockHi(Handle h)
{
    MoveHHi(h);
    HLock(h);
}

/* ---- pointers ---- */
static Ptr new_ptr(Size n, bool clear)
{
    THz z = cur_zone;
    uint32_t b = alloc(z, n, TAG_NONREL);
    if (!b) {
        mem_err = memFullErr;
        return 0;
    }
    wr32(b + B_REL, z);
    if (clear)
        memset(G(b + HDR), 0, (size_t)n);
    mem_err = noErr;
    return b + HDR;
}

Ptr NewPtr(Size n) { return new_ptr(n, false); }
Ptr NewPtrClear(Size n) { return new_ptr(n, true); }

void DisposePtr(Ptr p)
{
    THz z;
    uint32_t b;
    if (!pvalid(p, &z, &b)) {
        if (p)
            bad(p);
        mem_err = memWZErr;
        return;
    }
    free_block(z, b);
    mem_err = noErr;
}

Size GetPtrSize(Ptr p)
{
    THz z;
    uint32_t b;
    if (!pvalid(p, &z, &b)) {
        if (p)
            bad(p);
        mem_err = memWZErr;
        return 0;
    }
    mem_err = noErr;
    return logical(b);
}

void SetPtrSize(Ptr p, Size n)
{
    THz z;
    uint32_t b;
    if (!pvalid(p, &z, &b) || n < 0) {
        if (p && n >= 0)
            bad(p);
        mem_err = memWZErr;
        return;
    }
    mem_err = resize_in_place(z, b, n) ? noErr : memFullErr;
}

/* ---- whole zone ---- */
Size FreeMem(void) { return (Size)rd32(cur_zone + Z_ZCBFREE); }

static Size usable(uint32_t phys) { return phys > HDR ? (Size)(phys - HDR) : 0; }

Size MaxBlock(void) { return usable(compact(cur_zone)); }
Size CompactMem(Size needed) { (void)needed; return usable(compact(cur_zone)); }
void PurgeMem(Size needed) { (void)needed; purge(cur_zone); mem_err = noErr; }

Size MaxMem(Size *grow)
{
    purge(cur_zone);
    if (grow)
        *grow = 0;
    return usable(compact(cur_zone));
}

/* ---- copying ---- */
void BlockMove(Ptr src, Ptr dst, Size n)
{
    if (n > 0)
        memmove(G(dst), G(src), (size_t)n);
}

OSErr HandToHand(Handle *h)
{
    Size n = GetHandleSize(*h);
    if (mem_err)
        return mem_err;
    Handle c = NewHandle(n);
    if (!c)
        return mem_err;
    memmove(G(deref(c)), G(deref(*h)), (size_t)n);
    *h = c;
    return noErr;
}

OSErr PtrToHand(Ptr src, Handle *dst, Size n)
{
    Handle c = NewHandle(n);
    if (!c)
        return mem_err;
    memmove(G(deref(c)), G(src), (size_t)n);
    *dst = c;
    return noErr;
}

OSErr PtrAndHand(Ptr p, Handle h, Size n)
{
    Size old = GetHandleSize(h);
    if (mem_err)
        return mem_err;
    SetHandleSize(h, old + n);
    if (mem_err)
        return mem_err;
    memmove(G(deref(h) + (uint32_t)old), G(p), (size_t)n);
    return noErr;
}

OSErr HandAndHand(Handle a, Handle b)
{
    Size na = GetHandleSize(a);
    if (mem_err)
        return mem_err;
    uint8_t s = HGetState(a);
    HLock(a);                                   /* b may grow into a's place */
    OSErr e = PtrAndHand(deref(a), b, na);
    HSetState(a, s);
    return e;
}

Handle NewHandleFrom(const void *data, Size n)
{
    Handle h = NewHandle(n);
    if (h)
        memcpy(G(deref(h)), data, (size_t)n);
    return h;
}

uint8_t *HandleBytes(Handle h)
{
    uint32_t p = h ? deref(h) : 0;
    return p ? G(p) : NULL;
}

/* ---- checking ---- */
int mm_check_zone(THz z, void (*report)(const char *msg, uint32_t addr))
{
    uint32_t lim = bklim(z), b, freebytes = 0;
    for (b = z + Z_HEAPDATA; b < lim; b += bsize(b)) {
        uint32_t size = bsize(b);
        if (size < MIN_BLOCK || (size & 3) || b + size > lim) {
            report("bad block size", b);
            return -1;
        }
        uint8_t t = rd8(b + B_TAG);
        if (t == TAG_FREE) {
            freebytes += size;
        } else if (t == TAG_REL) {
            uint32_t mp = z + rd32(b + B_REL);
            if (mp >= lim || rd32(mp) != b + HDR) {
                report("master pointer does not point back", b);
                return -1;
            }
        } else if (t == TAG_NONREL) {
            if (rd32(b + B_REL) != z) {
                report("nonrelocatable block without zone", b);
                return -1;
            }
        } else {
            report("bad tag", b);
            return -1;
        }
        if (t != TAG_FREE && rd8(b + B_SIZECOR) > size - HDR) {
            report("size correction too big", b);
            return -1;
        }
    }
    if (b != lim) {
        report("blocks overrun the zone", b);
        return -1;
    }
    if (freebytes != rd32(z + Z_ZCBFREE)) {
        report("zcbFree does not match the free blocks", freebytes);
        return -1;
    }
    int n = 0;
    for (uint32_t mp = rd32(z + Z_HFSTFREE); mp; mp = rd32(mp))
        if (mp < z || mp >= lim || ++n > 1000000) {
            report("free master pointer list is broken", mp);
            return -1;
        }
    return 0;
}

void mm_zone_stats(THz z, int *nrel, int *nnonrel, int *nfree, Size *freebytes)
{
    int r = 0, nr = 0, f = 0;
    for (uint32_t b = z + Z_HEAPDATA; b < bklim(z); b += bsize(b)) {
        uint8_t t = btag(b);
        if (t == TAG_REL) r++;
        else if (t == TAG_NONREL) nr++;
        else f++;
    }
    if (nrel) *nrel = r;
    if (nnonrel) *nnonrel = nr;
    if (nfree) *nfree = f;
    if (freebytes) *freebytes = (Size)rd32(z + Z_ZCBFREE);
}

/* ---- Pascal strings ---- */
void c2pstr_copy(uint8_t *dst, const char *src)
{
    size_t n = strlen(src);
    if (n > 255)
        n = 255;
    dst[0] = (uint8_t)n;
    memcpy(dst + 1, src, n);
}

void p2cstr_copy(char *dst, size_t n, const uint8_t *src)
{
    size_t len = MIN((size_t)src[0], n - 1);
    memcpy(dst, src + 1, len);
    dst[len] = 0;
}

static uint8_t lower(uint8_t c) { return c >= 'A' && c <= 'Z' ? (uint8_t)(c + 32) : c; }

bool pstr_equal(const uint8_t *a, const uint8_t *b)
{
    if (a[0] != b[0])
        return false;
    for (int i = 1; i <= a[0]; i++)
        if (lower(a[i]) != lower(b[i]))
            return false;
    return true;
}
