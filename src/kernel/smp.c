/*
 * Secondary core bring-up via the firmware spin table.
 *
 * The Raspberry Pi armstub (and QEMU's raspi boot stub) parks cores 1-3 in
 * a WFE loop polling a release address: 0xE0, 0xE8, 0xF0 for cores 1, 2, 3
 * (core 0's 0xD8 is unused). Writing an entry address there and issuing SEV
 * starts the core at that address, at EL2, with MMU and caches off.
 */
#include "smp.h"
#include "cache.h"
#include "heap.h"
#include "irq.h"
#include "kprintf.h"
#include "percpu.h"
#include "sched.h"
#include "timer.h"

/* Read by secondary_entry with caches off: keep layout in sync with start.S. */
struct smp_boot_params {
    uint64_t ttbr0, tcr, mair;
    uint64_t stack[MAX_CPUS];
} __attribute__((aligned(64)));

struct smp_boot_params smp_boot;

extern void secondary_entry(void);
void secondary_main(uint64_t id);

void secondary_main(uint64_t id)
{
    percpu_init((int)id);
    irq_init_cpu();
    timer_tick_start();
    __atomic_store_n(&cpus[id].online, true, __ATOMIC_RELEASE);
    scheduler();
}

int smp_start(void)
{
    smp_boot.ttbr0 = READ_SYSREG(ttbr0_el1);
    smp_boot.tcr = READ_SYSREG(tcr_el1);
    smp_boot.mair = READ_SYSREG(mair_el1);
    for (int i = 1; i < MAX_CPUS; i++) {
        void *s = kmalloc(16 * 1024);
        smp_boot.stack[i] = s ? ((uintptr_t)s + 16 * 1024) & ~15ul : 0;
    }
    dcache_clean_range((uintptr_t)&smp_boot, sizeof smp_boot);

    for (int i = 1; i < MAX_CPUS; i++) {
        if (!smp_boot.stack[i])
            continue;
        volatile uint64_t *release = (volatile uint64_t *)(uintptr_t)(0xD8 + 8 * i);
        *release = (uintptr_t)secondary_entry;
        dcache_clean_invalidate_range((uintptr_t)release, 8);
        __asm__ volatile("dsb sy; sev" ::: "memory");

        uint64_t until = timer_us() + 100000;
        while (!__atomic_load_n(&cpus[i].online, __ATOMIC_ACQUIRE) && timer_us() < until)
            ;
        kprintf("smp: core %d %s\n", i, cpus[i].online ? "online" : "did not respond");
    }
    return cpus_online();
}
