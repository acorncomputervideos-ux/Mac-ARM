/*
 * Toolbox start-up: reserve the guest address space classic code will
 * share, create the system heap zone in it, and open the system resource
 * file from the SD card.
 */
#include "toolbox/toolbox.h"
#include "toolbox/quickdraw.h"
#include "kprintf.h"
#include "panic.h"
#include "pmm.h"

#define SYSTEM_FILE "/boot/ninefold/System.rsrc"

static int16_t sys_file = -1;

/* ---- built-in resources (romrsrc.S) ---- */
extern const uint8_t rom_rsrc_start[], rom_rsrc_end[];

static int rom_read(void *ctx, uint32_t off, void *buf, uint32_t n)
{
    (void)ctx;
    if (off + n > (uint32_t)(rom_rsrc_end - rom_rsrc_start))
        return -1;
    memcpy(buf, rom_rsrc_start + off, n);
    return 0;
}

bool toolbox_open_rom(void)
{
    struct res_io r = { rom_read, NULL, NULL, (uint32_t)(rom_rsrc_end - rom_rsrc_start), NULL };
    int16_t ref = OpenResFileWith(&r, "ROM");
    kprintf("toolbox: built-in resources: %u bytes, %s\n", r.size, ref > 0 ? "open" : "FAILED");
    return ref > 0;
}

void toolbox_init(void)
{
    uint32_t size = GUEST_MEMORY_MB << 20;
    /* and 64 KB of slack after it, so that a copy that starts in guest
     * memory and runs a little past its end stays in this block (R3) */
    uint64_t pa = pmm_alloc((size + (64u << 10)) >> 12);
    if (!pa)
        panic("toolbox: no memory for the guest address space");
    guest_init((void *)(uintptr_t)pa, size);
    THz z = InitZone(SYSTEM_ZONE_START, SYSTEM_ZONE_END, 128);
    if (!z)
        panic("toolbox: cannot create the system zone");
    kprintf("toolbox: %u MB guest memory at 0x%lx, system zone 0x%x-0x%x (%d KB free), screen at 0x%x\n",
            GUEST_MEMORY_MB, pa, z, SYSTEM_ZONE_END, (int)(FreeMem() >> 10), SCREEN_BUFFER);
}

void *toolbox_screen_buffer(uint32_t bytes)
{
    if (!guest_mem || SCREEN_BUFFER + bytes > guest_size)
        return NULL;
    memset(G(SCREEN_BUFFER), 0, bytes);
    return G(SCREEN_BUFFER);
}

bool toolbox_open_system(void)
{
    if (sys_file > 0)
        return true;
    sys_file = OpenResFilePath(SYSTEM_FILE);
    if (sys_file < 0) {
        kprintf("toolbox: no %s (error %d) - using the built-in font\n", SYSTEM_FILE, ResError());
        return false;
    }
    fm_flush();
    int nf = CountResources(FOUR_CC('F', 'O', 'N', 'D'));
    kprintf("toolbox: opened %s: %d resource type(s), %d font famil%s\n", SYSTEM_FILE,
            CountTypes(), nf, nf == 1 ? "y" : "ies");
    for (int i = 1; i <= nf; i++) {
        Handle h = GetIndResource(FOUR_CC('F', 'O', 'N', 'D'), (int16_t)i);
        uint8_t name[256];
        char cname[64];
        int16_t id;
        GetResInfo(h, &id, NULL, name);
        p2cstr_copy(cname, sizeof cname, name);
        kprintf("  font family %d: %s\n", id, cname);
    }
    return true;
}

bool toolbox_init_quickdraw(int w, int h, int rowbytes)
{
    static Ptr globals;
    if (globals)
        return true;
    if (!guest_mem || SCREEN_BUFFER + (uint32_t)(h * rowbytes) > guest_size)
        return false;
    qd_init_screen(SCREEN_BUFFER, (int16_t)w, (int16_t)h, (int16_t)rowbytes);
    globals = NewPtrClear(256);             /* QDGlobals: thePort is at +200 */
    if (!globals || !qd_screen_pixmap())
        return false;
    InitGraf(globals + 200);
    kprintf("toolbox: QuickDraw on a %dx%d 32-bit screen, qd.thePort at 0x%x\n", w, h, globals + 200);
    return true;
}
