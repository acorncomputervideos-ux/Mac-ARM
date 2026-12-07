#include "timer.h"
#include "mmio.h"
#include "irq.h"
#include "sched.h"

uint64_t timer_ticks(void) { __asm__ volatile("isb"); return READ_SYSREG(cntpct_el0); }
uint64_t timer_freq(void)  { return READ_SYSREG(cntfrq_el0); }

uint64_t timer_us(void)
{
    uint64_t f = timer_freq();
    return f ? timer_ticks() * 1000000ull / f : 0;
}

void delay_us(uint64_t us)
{
    uint64_t f = timer_freq();
    if (!f)
        f = 54000000;     /* BCM2711 crystal */
    uint64_t end = timer_ticks() + us * f / 1000000ull;
    while (timer_ticks() < end)
        ;
}

static void tick_handler(void *arg)
{
    (void)arg;
    uint64_t f = timer_freq();
    __asm__ volatile("msr cntp_tval_el0, %0" :: "r"(f / HZ));
    sched_tick();
}

void timer_irq_init(void)
{
    irq_register(IRQ_TIMER, tick_handler, NULL);
}

void timer_tick_start(void)
{
    uint64_t f = timer_freq();
    __asm__ volatile("msr cntp_tval_el0, %0" :: "r"(f / HZ));
    __asm__ volatile("msr cntp_ctl_el0, %0" :: "r"(1ull));   /* enable, unmasked */
}
