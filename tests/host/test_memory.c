/* Host unit test for src/toolbox/memory.c (Memory Manager).
 *
 * Directed checks of documented behaviour, then a long random run against a
 * shadow model: every handle and pointer keeps a known byte pattern, the
 * zone headers are checked after every step and the contents regularly. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "toolbox/memory.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static void report(const char *msg, uint32_t a) { printf("zone check: %s at 0x%x\n", msg, a); }

static uint8_t pat(int k, int i) { return (uint8_t)(k * 31 + i * 7 + 1); }

static void fill(uint32_t p, int k, int from, int to)
{
    for (int i = from; i < to; i++)
        wr8(p + (uint32_t)i, pat(k, i));
}

static bool same(uint32_t p, int k, int n)
{
    for (int i = 0; i < n; i++)
        if (rd8(p + (uint32_t)i) != pat(k, i))
            return false;
    return true;
}

#define N 300
struct obj { uint32_t h; int size; bool ptr, locked, purgeable, alive; };
static struct obj o[N];

static void directed(THz z)
{
    Size f0 = FreeMem();
    Handle h = NewHandle(100);
    CHECK(h && MemError() == noErr, "NewHandle");
    CHECK(GetHandleSize(h) == 100, "size %d", GetHandleSize(h));
    CHECK(FreeMem() < f0, "FreeMem shrinks");
    CHECK(RecoverHandle(deref(h)) == h, "RecoverHandle");
    CHECK(HandleZone(h) == z, "HandleZone");
    fill(deref(h), 1, 0, 100);
    SetHandleSize(h, 5000);
    CHECK(MemError() == noErr && GetHandleSize(h) == 5000 && same(deref(h), 1, 100), "grow keeps data");
    SetHandleSize(h, 3);
    CHECK(GetHandleSize(h) == 3 && same(deref(h), 1, 3), "shrink");
    HLock(h);
    CHECK(HGetState(h) == kHandleLockedMask, "locked state");
    HPurge(h);
    EmptyHandle(h);
    CHECK(MemError() == memPurErr && deref(h), "cannot purge locked");
    HUnlock(h);
    PurgeMem(0);
    CHECK(deref(h) == 0, "purged handle is empty");
    CHECK(GetHandleSize(h) == 0 && MemError() == nilHandleErr, "size of empty handle");
    ReallocateHandle(h, 64);
    CHECK(deref(h) && GetHandleSize(h) == 64, "ReallocateHandle");
    HSetRBit(h);
    CHECK(HGetState(h) == kHandleIsResourceMask, "resource bit");
    DisposeHandle(h);

    Ptr p = NewPtrClear(40);
    CHECK(p && GetPtrSize(p) == 40 && rd32(p) == 0, "NewPtrClear");
    CHECK(PtrZone(p) == z, "PtrZone");
    DisposePtr(p);

    Handle a = NewHandleFrom("abc", 3), b = NewHandleFrom("de", 2);
    CHECK(HandAndHand(a, b) == noErr && GetHandleSize(b) == 5 && !memcmp(HandleBytes(b), "deabc", 5), "HandAndHand");
    Handle c = a;
    CHECK(HandToHand(&c) == noErr && c != a && !memcmp(HandleBytes(c), "abc", 3), "HandToHand");
    DisposeHandle(a); DisposeHandle(b); DisposeHandle(c);

    /* Compaction moves unlocked blocks but not locked ones. */
    Handle hs[20];
    for (int i = 0; i < 20; i++) { hs[i] = NewHandle(1000); fill(deref(hs[i]), 100 + i, 0, 1000); }
    HLock(hs[10]);
    uint32_t locked_at = deref(hs[10]);
    for (int i = 0; i < 20; i += 2) if (i != 10) DisposeHandle(hs[i]);
    CompactMem(0x7fffffff);
    CHECK(deref(hs[10]) == locked_at, "locked block did not move");
    for (int i = 1; i < 20; i += 2)
        CHECK(same(deref(hs[i]), 100 + i, 1000), "data survives compaction (%d)", i);
    MoveHHi(hs[11]);
    CHECK(same(deref(hs[11]), 111, 1000), "MoveHHi keeps data");
    for (int i = 1; i < 20; i += 2) DisposeHandle(hs[i]);
    DisposeHandle(hs[10]);
    CHECK(mm_check_zone(z, report) == 0, "zone ok after directed tests");

    /* Running out of memory fails cleanly. */
    Handle big = NewHandle(0x7000000);
    CHECK(!big && MemError() == memFullErr, "huge allocation fails with memFullErr");
}

static void random_run(uint32_t size, unsigned seed)
{
    memset(o, 0, sizeof o);
    guest_init(calloc(1, size), size);
    THz z = InitZone(0x1000, size, 64);
    srand(seed);
    long ops = 0, full = 0, purged = 0, full_unlocked = 0;
    for (int step = 0; step < 200000; step++) {
        int k = rand() % N, op = rand() % 10;
        struct obj *x = &o[k];
        if (!x->alive) {
            int n = rand() % 4 == 0 ? rand() % 40000 : rand() % 600;
            if (op < 7) {
                x->h = NewHandle(n);
                x->ptr = false;
            } else {
                x->h = NewPtr(n);
                x->ptr = true;
            }
            if (!x->h) { CHECK(MemError() == memFullErr, "error code on failure"); full++; continue; }
            x->alive = true;
            x->size = n;
            x->locked = x->purgeable = false;
            fill(x->ptr ? x->h : deref(x->h), k, 0, n);
        } else if (!x->ptr && x->purgeable && !x->locked && deref(x->h) == 0) {
            purged++;                                   /* purged by the Memory Manager */
            DisposeHandle(x->h);
            x->alive = false;
        } else if (op == 0) {
            if (x->ptr) DisposePtr(x->h); else DisposeHandle(x->h);
            CHECK(MemError() == noErr, "dispose");
            x->alive = false;
        } else if (op <= 3 && !x->ptr) {
            int n = rand() % 3 == 0 ? rand() % 30000 : rand() % 800;
            SetHandleSize(x->h, n);
            if (MemError() == noErr) {
                CHECK(GetHandleSize(x->h) == n, "SetHandleSize result");
                CHECK(same(deref(x->h), k, MIN(n, x->size)), "SetHandleSize keeps data");
                fill(deref(x->h), k, MIN(n, x->size), n);
                x->size = n;
            } else {
                CHECK(MemError() == memFullErr, "SetHandleSize error");
                CHECK(GetHandleSize(x->h) == x->size, "failed SetHandleSize leaves size");
                if (!x->locked)
                    full_unlocked++;            /* fragmented by locked blocks and pointers */
                full++;
            }
        } else if (op == 4 && !x->ptr) {
            if (x->locked) HUnlock(x->h); else HLock(x->h);
            x->locked = !x->locked;
            CHECK(!!(HGetState(x->h) & kHandleLockedMask) == x->locked, "lock state");
        } else if (op == 5 && !x->ptr && x->size > 0) {
            if (x->purgeable) HNoPurge(x->h); else HPurge(x->h);
            x->purgeable = !x->purgeable;
        } else if (op == 6 && !x->ptr && !x->locked) {
            MoveHHi(x->h);
        } else if (op == 7 && x->ptr) {
            int n = rand() % 300;
            SetPtrSize(x->h, n);
            if (MemError() == noErr) {
                CHECK(GetPtrSize(x->h) == n, "SetPtrSize result");
                fill(x->h, k, MIN(n, x->size), n);
                x->size = n;
            }
        } else if (op == 8 && rand() % 50 == 0) {
            CompactMem(0x7fffffff);
        }
        ops++;
        if (mm_check_zone(z, report)) { fails++; printf("zone broken at step %d\n", step); break; }
        if (step % 500 == 0)
            for (int i = 0; i < N; i++) {
                struct obj *y = &o[i];
                if (!y->alive) continue;
                uint32_t p = y->ptr ? y->h : deref(y->h);
                if (!p) { CHECK(y->purgeable && !y->locked, "only purgeable handles may empty"); continue; }
                CHECK((y->ptr ? GetPtrSize(y->h) : GetHandleSize(y->h)) == y->size, "size of %d", i);
                if (!same(p, i, y->size)) { CHECK(0, "contents of %d (size %d) at step %d", i, y->size, step); break; }
            }
        if (fails > 5) break;
    }
    int nr, nn, nf; Size fb;
    mm_zone_stats(z, &nr, &nn, &nf, &fb);
    printf("memory: %ld operations, %ld out-of-memory (%ld unlocked), %ld purged; zone now %d handles, %d pointers, %d free blocks, %d KB free\n",
           ops, full, full_unlocked, purged, nr, nn, nf, (int)(fb >> 10));
    free(guest_mem);
}

/* An application heap: a zone inside a system-zone block, its own
 * allocations, then forgotten and freed all at once. */
static void nested(void)
{
    uint32_t size = 4u << 20;
    guest_init(calloc(1, size), size);
    THz sys = InitZone(0x1000, size, 64);
    Size free0 = FreeMem();
    Ptr blk = NewPtr(256 * 1024);
    CHECK(blk, "block for the application zone");
    THz app = InitZone(blk, blk + 256 * 1024, 32);
    CHECK(app && GetZone() == sys && SystemZone() == sys, "InitZone of a second zone leaves the current one");
    SetZone(app);
    CHECK(ApplicationZone() == app, "ApplicationZone");
    Handle hs[50];
    Ptr ps[50];
    for (int i = 0; i < 50; i++) {
        hs[i] = NewHandle(1000 + i);
        ps[i] = NewPtr(200);
        CHECK(hs[i] && ps[i], "allocation %d in the application zone", i);
        CHECK(HandleZone(hs[i]) == app && PtrZone(ps[i]) == app, "innermost zone found (%d)", i);
        CHECK(hs[i] > blk && hs[i] < blk + 256 * 1024 && ps[i] > blk && ps[i] < blk + 256 * 1024,
              "inside its block (%d)", i);
    }
    for (int i = 0; i < 50; i += 2)
        DisposeHandle(hs[i]);
    CHECK(mm_check_zone(app, report) == 0, "application zone ok");
    CHECK(zone_used(app) > 25 * 1000, "zone_used counts what is left (%d)", (int)zone_used(app));
    SetZone(sys);
    Handle sh = NewHandle(100);
    CHECK(HandleZone(sh) == sys, "system allocations stay in the system zone");
    SetZone(app);
    zone_forget(app);
    CHECK(GetZone() == sys, "forgetting the current zone makes the system zone current");
    CHECK(PtrZone(ps[1]) == sys, "a forgotten zone's blocks are the system block's");
    DisposePtr(blk);
    CHECK(MemError() == noErr, "the application's block is freed");
    DisposeHandle(sh);
    CHECK(mm_check_zone(sys, report) == 0, "system zone ok after");
    CHECK(FreeMem() == free0, "all memory back (%d vs %d)", (int)FreeMem(), (int)free0);
    free(guest_mem);
}

/* R3: what a broken program passes is refused, and the zone survives it. */
static void hardening(void)
{
    uint32_t size = 2u << 20;
    guest_init(calloc(1, size), size);
    THz sys = InitZone(0x1000, size, 64);
    Size free0 = FreeMem();
    Handle h = NewHandle(40), e = NewEmptyHandle();
    Ptr p = NewPtr(40);
    uint32_t bad0 = mm_bad_calls;

    DisposeHandle(h);
    DisposeHandle(h);                               /* twice */
    CHECK(MemError() == memWZErr, "a handle disposed of twice is refused (%d)", MemError());
    DisposeHandle(e);
    DisposeHandle(e);                               /* an empty one, twice: it is on the free list */
    CHECK(MemError() == memWZErr, "an empty handle disposed of twice is refused");
    CHECK(GetHandleSize(h) == 0 && MemError() != noErr, "GetHandleSize of a disposed handle");
    SetHandleSize(h, 100);
    CHECK(MemError() == memWZErr, "SetHandleSize of a disposed handle");
    HLock(p);                                       /* a pointer is not a handle */
    CHECK(MemError() != noErr, "HLock of a pointer");
    DisposeHandle(p + 8);
    CHECK(MemError() == memWZErr, "DisposeHandle of an address inside a block");
    DisposeHandle(0x12345679);
    CHECK(MemError() == memWZErr, "DisposeHandle of a random number");
    DisposeHandle(0);
    CHECK(MemError() == nilHandleErr, "DisposeHandle(nil) is nilHandleErr");

    Handle g = NewHandle(16);
    DisposePtr(g);                                  /* a handle is not a pointer */
    CHECK(MemError() == memWZErr, "DisposePtr of a handle");
    DisposePtr(deref(g));                           /* nor is a handle's block */
    CHECK(MemError() == memWZErr, "DisposePtr of a handle's block");
    DisposePtr(p + 4);
    CHECK(MemError() == memWZErr, "DisposePtr inside a block");
    CHECK(RecoverHandle(p) == 0 && RecoverHandle(deref(g) + 4) == 0, "RecoverHandle of what is not a block");
    CHECK(RecoverHandle(deref(g)) == g, "RecoverHandle of a real one");
    DisposePtr(p);
    DisposePtr(p);
    CHECK(MemError() == memWZErr, "a pointer disposed of twice is refused");
    DisposePtr(g & ~0x3fu);                         /* the master pointers' block, near enough */
    DisposePtr(0x7fffffff);
    CHECK(MemError() == memWZErr, "DisposePtr far outside memory");

    /* a heap inside a block: the block is not the program's to free */
    Ptr blk = NewPtr(64 * 1024);
    THz app = InitZone(blk, blk + 64 * 1024, 16);
    CHECK(app != 0, "nested zone");
    DisposePtr(blk);
    CHECK(MemError() == memWZErr && zone_is(app), "the block holding a zone is not freed");
    SetZone(app);
    mm_set_appl_zone(app);
    CHECK(ApplicationZone() == app && GetZone() == app, "the application zone");
    Handle a = NewHandle(100);
    CHECK(HandleZone(a) == app, "allocated in it");
    zone_forget(app);
    CHECK(!zone_is(app) && GetZone() == sys && ApplicationZone() == sys, "forgotten");
    DisposePtr(blk);
    CHECK(MemError() == noErr, "then the Process Manager frees it");
    DisposeHandle(a);
    CHECK(MemError() == memWZErr, "its handles are no longer handles");

    CHECK(mm_bad_calls - bad0 >= 15, "the refusals are counted (%u)", (unsigned)(mm_bad_calls - bad0));
    CHECK(mm_check_zone(sys, report) == 0, "the zone is intact after all that");
    DisposeHandle(g);
    CHECK(FreeMem() == free0, "everything back (%d vs %d)", (int)FreeMem(), (int)free0);

    /* outside guest memory: confined, counted */
    uint32_t f0 = guest_faults;
    wr32(size + 100, 0xdeadbeef);
    CHECK(guest_faults == f0 + 1 && guest_fault_addr == size + 100 && rd32(0) == 0xdeadbeef,
          "a write outside guest memory lands at 0, and is counted");
    CHECK(rd32(size - 2) == rd32(0) && guest_faults == f0 + 2, "a read across the end too");
    free(guest_mem);
}

int main(void)
{
    uint32_t size = 4u << 20;
    guest_init(calloc(1, size), size);
    THz z = InitZone(0x1000, size, 64);
    CHECK(z == 0x1000 && SystemZone() == z, "InitZone");
    CHECK(mm_check_zone(z, report) == 0, "fresh zone");
    directed(z);
    free(guest_mem);

    nested();
    hardening();
    random_run(4u << 20, 12345);        /* roomy: compaction, MoveHHi */
    random_run(1u << 20, 777);          /* tight: purging, out of memory */
    if (fails) { printf("memory: %d check(s) FAILED\n", fails); return 1; }
    printf("memory: all checks passed\n");
    return 0;
}
