#pragma once
/*
 * Memory Manager: heap zones with relocatable blocks (handles) and
 * nonrelocatable blocks (pointers), in guest memory.
 *
 * Original implementation from the behaviour and the zone / block header
 * layouts documented in "Inside Macintosh: Memory" (32-bit zones). Not
 * thread-safe: the Toolbox runs on one thread, like Mac OS.
 *
 * Zone layout (guest memory, big-endian):
 *   zone header (52 bytes) | blocks ... | trailer block (at bkLim)
 * Block header (12 bytes):
 *   +0 tag: 0x00 free, 0x40 nonrelocatable, 0x80 relocatable
 *   +1 master pointer flags: 0x80 locked, 0x40 purgeable, 0x20 resource
 *   +3 size correction (unused bytes at the end)
 *   +4 physical size, header included
 *   +8 relocatable: master pointer offset from the zone start;
 *      nonrelocatable: the zone's address
 */
#include "mactypes.h"

typedef uint32_t THz;          /* guest address of a zone header */

/* State bits returned by HGetState / used by HSetState. */
enum { kHandleLockedMask = 0x80, kHandlePurgeableMask = 0x40, kHandleIsResourceMask = 0x20 };

/* Set up the guest address space (native buffer `mem`, `size` bytes). */
void guest_init(void *mem, uint32_t size);

/* Zones */
THz  InitZone(uint32_t startPtr, uint32_t limitPtr, int16_t cMoreMasters);
THz  GetZone(void);
void SetZone(THz z);
THz  SystemZone(void);
THz  ApplicationZone(void);
THz  HandleZone(Handle h);
THz  PtrZone(Ptr p);
OSErr MemError(void);
/* Ninefold: a zone stops being one (its memory is about to be freed:
 * every handle and pointer in it goes with it). The current zone, if it
 * was, becomes the system zone. */
void zone_forget(THz z);
/* Ninefold: bytes in use in a zone, block headers and master pointers included. */
Size zone_used(THz z);
/* Ninefold: is z a zone (InitZone made it, and it was not forgotten)? */
bool zone_is(THz z);
/* Ninefold: what ApplicationZone answers (the Process Manager sets the
 * running program's heap; 0: the current zone). */
void mm_set_appl_zone(THz z);
/* Ninefold (R3): calls refused because what they were given was not a
 * handle or pointer of a zone (a disposed handle, a pointer into a
 * block, a random number), and the last such address. */
extern uint32_t mm_bad_calls, mm_bad_addr;     /* the running program's (process.c keeps them apart) */
extern uint32_t mm_bad_total;                   /* everyone's, for the memory report */

/* Handles */
Handle NewHandle(Size n);
Handle NewHandleClear(Size n);
Handle NewEmptyHandle(void);
void   DisposeHandle(Handle h);
Size   GetHandleSize(Handle h);
void   SetHandleSize(Handle h, Size n);
void   EmptyHandle(Handle h);
void   ReallocateHandle(Handle h, Size n);
Handle RecoverHandle(Ptr p);
void   HLock(Handle h);
void   HUnlock(Handle h);
void   HPurge(Handle h);
void   HNoPurge(Handle h);
uint8_t HGetState(Handle h);
void   HSetState(Handle h, uint8_t flags);
void   HSetRBit(Handle h);
void   HClrRBit(Handle h);
void   MoveHHi(Handle h);
void   HLockHi(Handle h);
void   MoreMasters(void);
static inline Ptr deref(Handle h) { return rd32(h); }   /* *h */

/* Pointers */
Ptr  NewPtr(Size n);
Ptr  NewPtrClear(Size n);
void DisposePtr(Ptr p);
Size GetPtrSize(Ptr p);
void SetPtrSize(Ptr p, Size n);

/* Whole zone */
Size FreeMem(void);
Size MaxBlock(void);
Size MaxMem(Size *grow);
Size CompactMem(Size needed);
void PurgeMem(Size needed);

/* Copying */
void  BlockMove(Ptr src, Ptr dst, Size n);
OSErr HandToHand(Handle *h);
OSErr PtrToHand(Ptr src, Handle *dst, Size n);
OSErr PtrAndHand(Ptr p, Handle h, Size n);
OSErr HandAndHand(Handle a, Handle b);

/* Native helpers */
Handle NewHandleFrom(const void *data, Size n);     /* copy native bytes into a new handle */
uint8_t *HandleBytes(Handle h);                     /* native pointer to *h (valid until memory moves) */

/* Debugging: walk the zone and check every header; returns 0 or an error
 * code and prints the first problem through `report`. */
int  mm_check_zone(THz z, void (*report)(const char *msg, uint32_t addr));
void mm_zone_stats(THz z, int *nrel, int *nnonrel, int *nfree, Size *freebytes);
