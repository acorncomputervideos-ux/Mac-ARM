/*
 * Toolbox start-up: reserve the guest address space classic code will
 * share, create the system heap zone in it, and open the system resource
 * file from the SD card.
 */
#include "toolbox/toolbox.h"
#include "kprintf.h"
#include "panic.h"
#include "pmm.h"

#define SYSTEM_FILE "/boot/ninefold/System.rsrc"

static int16_t sys_file = -1;

void toolbox_init(void)
{
    uint32_t size = GUEST_MEMORY_MB << 20;
    uint64_t pa = pmm_alloc(size >> 12);
    if (!pa)
        panic("toolbox: no memory for the guest address space");
    guest_init((void *)(uintptr_t)pa, size);
    THz z = InitZone(SYSTEM_ZONE_START, size, 128);
    if (!z)
        panic("toolbox: cannot create the system zone");
    kprintf("toolbox: %u MB guest memory at 0x%lx, system zone 0x%x-0x%x, %d KB free\n",
            GUEST_MEMORY_MB, pa, z, size, (int)(FreeMem() >> 10));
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
