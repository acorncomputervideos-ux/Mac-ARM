/* Fatal exception reporting (serial + on-screen alert). */
#include "kprintf.h"
#include "fb.h"
#include "gfx/gfx.h"
#include "ui/desktop.h"
#include "panic.h"
#include "mmio.h"
#include "toolbox/process.h"

struct trap_frame {
    uint64_t x[31];
    uint64_t elr, spsr, pad;
};

static const char *const kinds[16] = {
    "Sync (EL1t)", "IRQ (EL1t)", "FIQ (EL1t)", "SError (EL1t)",
    "Sync (EL1h)", "IRQ (EL1h)", "FIQ (EL1h)", "SError (EL1h)",
    "Sync (EL0/64)", "IRQ (EL0/64)", "FIQ (EL0/64)", "SError (EL0/64)",
    "Sync (EL0/32)", "IRQ (EL0/32)", "FIQ (EL0/32)", "SError (EL0/32)",
};

static const char *ec_name(uint32_t ec)
{
    switch (ec) {
    case 0x00: return "unknown reason";
    case 0x07: return "FP/SIMD access trapped";
    case 0x0e: return "illegal execution state";
    case 0x15: return "SVC";
    case 0x18: return "MSR/MRS trapped";
    case 0x20: case 0x21: return "instruction abort";
    case 0x22: return "PC alignment fault";
    case 0x24: case 0x25: return "data abort";
    case 0x26: return "SP alignment fault";
    case 0x3c: return "BRK instruction";
    default:   return "other";
    }
}

void exception_fatal(uint64_t kind, uint64_t esr, uint64_t elr, uint64_t far,
                     struct trap_frame *tf)
{
    uint32_t ec = (uint32_t)(esr >> 26) & 0x3f;
    if ((kind & 15) == 4)                   /* synchronous, from the kernel's own threads */
        proc_fault(esr, elr, far);          /* returns unless it was an application's */
    kprintf_unlocked = true;

    kprintf("\n*** FATAL EXCEPTION on core %d: %s ***\n", (int)(READ_SYSREG(mpidr_el1) & 0xff), kinds[kind & 15]);
    kprintf("ESR_EL1 %016lx (EC %02x: %s)\n", esr, ec, ec_name(ec));
    kprintf("ELR_EL1 %016lx  FAR_EL1 %016lx\n", elr, far);
    for (int i = 0; i < 31; i += 2) {
        if (i < 30)
            kprintf("x%02d %016lx  x%02d %016lx\n", i, tf->x[i], i + 1, tf->x[i + 1]);
        else
            kprintf("x30 %016lx\n", tf->x[30]);
    }

    if (screen.px) {
        char l1[64], l2[64];
        ksnprintf(l1, sizeof l1, "%s: %s", kinds[kind & 15], ec_name(ec));
        ksnprintf(l2, sizeof l2, "PC %016lx  FAR %016lx", elr, far);
        desktop_system_error(l1, l2);
    }
}

void panic(const char *fmt, ...)
{
    char msg[128];
    va_list ap;
    va_start(ap, fmt);
    kvsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    __asm__ volatile("msr daifset, #0xf");
    kprintf_unlocked = true;
    kprintf("\n*** KERNEL PANIC: %s ***\n", msg);
    if (screen.px)
        desktop_system_error("Kernel panic:", msg);
    for (;;)
        __asm__ volatile("wfe");
}
