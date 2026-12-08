/*
 * Scrap Manager - original implementation (see scrap.h).
 */
#include "toolbox/scrap.h"
#include "toolbox/memory.h"

static Handle desk;                     /* the scrap's data, in the system zone */
static Ptr name;                        /* "Clipboard File", as scrapName points to */

static void sync_info(void)
{
    wr32(SCRAP_INFO, desk ? (uint32_t)GetHandleSize(desk) : 0);
    wr32(SCRAP_INFO + 4, desk);
    /* scrapCount (+8) changes only in ZeroScrap */
    wr16(SCRAP_INFO + 10, desk ? 1 : 0xffff);   /* scrapState: in memory, or not yet set up */
    wr32(SCRAP_INFO + 12, name);
}

static bool ready(void)
{
    if (desk)
        return true;
    THz z = GetZone();
    SetZone(SystemZone());
    desk = NewHandle(0);
    static const uint8_t n[] = "\x0e" "Clipboard File";
    name = NewPtr(sizeof n - 1);
    if (name)
        for (unsigned i = 0; i < sizeof n - 1; i++)
            wr8(name + i, n[i]);
    SetZone(z);
    sync_info();
    return desk != 0;
}

int32_t ZeroScrap(void)
{
    if (!ready())
        return memFullErr;
    SetHandleSize(desk, 0);
    wr16(SCRAP_INFO + 8, (uint16_t)(rd16(SCRAP_INFO + 8) + 1));
    sync_info();
    return noErr;
}

int32_t PutScrap(int32_t length, OSType type, Ptr source)
{
    if (!desk)
        return noScrapErr;              /* ZeroScrap hasn't been called */
    if (length < 0 || (uint32_t)length > guest_size || source > guest_size - (uint32_t)length)
        return paramErr;                /* not all of it in guest memory */
    Size old = GetHandleSize(desk), padded = (length + 1) & ~1;
    SetHandleSize(desk, old + 8 + padded);
    if (MemError()) {
        sync_info();
        return memFullErr;
    }
    Ptr p = deref(desk) + (uint32_t)old;
    wr32(p, type);
    wr32(p + 4, (uint32_t)length);
    BlockMove(source, p + 8, length);
    if (padded != length)
        wr8(p + 8 + (uint32_t)length, 0);
    sync_info();
    return noErr;
}

/* The entry of a type: its data's offset in the scrap, and its length; false if none. */
static bool find(OSType type, uint32_t *off, int32_t *len)
{
    if (!desk)
        return false;
    uint32_t size = (uint32_t)GetHandleSize(desk), at = 0;
    Ptr base = deref(desk);
    while (at + 8 <= size) {
        OSType t = rd32(base + at);
        uint32_t n = rd32(base + at + 4);
        if (n > size - at - 8)
            return false;               /* damaged */
        if (t == type) {
            *off = at + 8;
            *len = (int32_t)n;
            return true;
        }
        at += 8 + ((n + 1) & ~1u);
    }
    return false;
}

int32_t GetScrap(Handle dest, OSType type, uint32_t *offset)
{
    if (!desk)
        return noScrapErr;
    uint32_t off;
    int32_t len;
    if (!find(type, &off, &len))
        return noTypeErr;
    if (dest) {
        SetHandleSize(dest, len);
        if (MemError())
            return memFullErr;
        BlockMove(deref(desk) + off, deref(dest), len);
    }
    if (offset)
        *offset = off;
    return len;
}

int32_t LoadScrap(void) { ready(); return noErr; }
int32_t UnloadScrap(void) { ready(); return noErr; }
Ptr InfoScrap(void) { ready(); return SCRAP_INFO; }

int32_t scrap_put_text(const void *text, int32_t len)
{
    int32_t e = ZeroScrap();
    if (e)
        return e;
    THz z = GetZone();
    SetZone(SystemZone());
    Handle h = NewHandleFrom(text, len);
    SetZone(z);
    if (!h)
        return memFullErr;
    HLock(h);
    e = PutScrap(len, FOUR_CC('T', 'E', 'X', 'T'), deref(h));
    DisposeHandle(h);
    return e;
}

int32_t scrap_text_length(void)
{
    uint32_t off;
    int32_t len;
    return find(FOUR_CC('T', 'E', 'X', 'T'), &off, &len) ? len : -1;
}
