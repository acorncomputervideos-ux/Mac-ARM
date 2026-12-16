#pragma once
/*
 * Basic Toolbox types (original; names follow Apple's published API in
 * "Inside Macintosh" so that a later 68k/PPC trap layer maps 1:1).
 *
 * Classic applications all share one 32-bit, big-endian address space: the
 * "guest" memory. Toolbox data that applications can see (heap zones,
 * handles, resource maps, fonts, later GrafPorts and window records) lives
 * there in the exact Mac layout. Native ARM code reaches it through the
 * accessors below; it never casts guest memory to native structs.
 *
 *   Ptr, Handle      32-bit guest addresses (0 = nil)
 *   G(a)             native pointer to guest address a
 *   rd16/rd32 ...    big-endian loads/stores at a guest address
 */
#include "types.h"

typedef uint32_t Ptr;          /* guest address */
typedef uint32_t Handle;       /* guest address of a master pointer */
typedef int32_t  Size;
typedef int16_t  OSErr;
typedef uint32_t ResType;      /* four characters, 'FONT' */
typedef uint32_t OSType;
typedef uint8_t  Str255[256];  /* Pascal string: length byte + chars */

/* Error codes (Inside Macintosh values). */
enum {
    noErr        = 0,
    memFullErr   = -108,       /* not enough room in heap zone */
    nilHandleErr = -109,       /* master pointer was nil */
    memWZErr     = -111,       /* operation on a free block */
    memPurErr    = -112,       /* tried to purge a locked block */
    memAZErr     = -113,       /* address in zone check failed */
    memAdrErr    = -110,       /* address was odd or out of range */
    memLockedErr = -117,       /* block is locked */
    inputOutOfBounds = -190,   /* ReadPartialResource: offset or count outside the resource */
    resNotFound  = -192,
    resFNotFound = -193,       /* resource file not found */
    addResFailed = -194,       /* AddResource failed */
    rmvResFailed = -196,       /* RemoveResource failed */
    resAttrErr   = -198,       /* attribute inconsistent with operation */
    mapReadErr   = -199,       /* map inconsistent with operation */
    dskFulErr    = -34,        /* disk full */
    wrPermErr    = -61,        /* write permission error */
    eofErr       = -39,
    ioErr        = -36,
    fnfErr       = -43,
    paramErr     = -50,
};

#define FOUR_CC(a, b, c, d) ((uint32_t)(a) << 24 | (uint32_t)(b) << 16 | (uint32_t)(c) << 8 | (uint32_t)(d))

/* ---- guest memory ---- */
extern uint8_t *guest_mem;     /* native address of guest address 0 */
extern uint32_t guest_size;

/* Every access is confined to guest memory (R3): an address outside it,
 * which only a broken or hostile program can give, is counted in
 * guest_faults, remembered in guest_fault_addr and redirected to guest
 * address 0, so native code never reads or writes outside the guest's
 * memory. The kernel ends the program that caused it. */
extern uint32_t guest_faults, guest_fault_addr;
void guest_fault(uint32_t a);
static inline uint32_t gx(uint32_t a, uint32_t n)
{
    if (__builtin_expect(a < guest_size && n <= guest_size - a, 1))
        return a;
    guest_fault(a);
    return 0;
}
static inline void *G(uint32_t a) { return guest_mem + gx(a, 1); }
static inline uint32_t GA(const void *p) { return (uint32_t)((const uint8_t *)p - guest_mem); }
/* G for a range of n bytes: the whole range must be in guest memory. */
static inline void *Gn(uint32_t a, uint32_t n) { return guest_mem + gx(a, n); }

static inline uint8_t  rd8(uint32_t a)  { return guest_mem[gx(a, 1)]; }
static inline void     wr8(uint32_t a, uint8_t v) { guest_mem[gx(a, 1)] = v; }
static inline uint16_t rd16(uint32_t a)
{
    const uint8_t *p = guest_mem + gx(a, 2);
    return (uint16_t)(p[0] << 8 | p[1]);
}
static inline uint32_t rd32(uint32_t a)
{
    const uint8_t *p = guest_mem + gx(a, 4);
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}
static inline void wr16(uint32_t a, uint16_t v)
{
    uint8_t *p = guest_mem + gx(a, 2);
    p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v;
}
static inline void wr32(uint32_t a, uint32_t v)
{
    uint8_t *p = guest_mem + gx(a, 4);
    p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}

/* Big-endian reads from native byte buffers (files, resources). */
static inline uint16_t be16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }
static inline uint32_t be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

/* Pascal strings */
void c2pstr_copy(uint8_t *dst, const char *src);           /* dst: Str255 */
void p2cstr_copy(char *dst, size_t n, const uint8_t *src);
bool pstr_equal(const uint8_t *a, const uint8_t *b);       /* ASCII case-insensitive */
