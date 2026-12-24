/*
 * Interrupt controllers.
 *
 * BCM2711 (Pi 4 / Pi 400): ARM GIC-400 (GICv2). The firmware's armstub has
 * already put every interrupt in Group 1 (non-secure), so from non-secure
 * EL1 we only program enables, priorities, targets and the CPU interface.
 *
 * BCM2837 (Pi 3, used for QEMU testing here): per-core ARM local
 * interrupt controller at 0x40000000 plus the legacy VideoCore controller
 * for peripheral IRQs, whose output is routed to core 0.
 */
#include "irq.h"
#include "board.h"
#include "mmio.h"
#include "percpu.h"
#include "sched.h"
#include "panic.h"
#include "toolbox/process.h"

static struct { irq_handler_t fn; void *arg; } handlers[IRQ_COUNT];

static inline void w32(uintptr_t a, uint32_t v) { *(volatile uint32_t *)a = v; }
static inline uint32_t r32(uintptr_t a) { return *(volatile uint32_t *)a; }

/* ---- GIC-400 ------------------------------------------------------- */
#define GICD 0xFF841000ul
#define GICC 0xFF842000ul
#define GICD_CTLR       (GICD + 0x000)
#define GICD_TYPER      (GICD + 0x004)
#define GICD_ISENABLER  (GICD + 0x100)
#define GICD_ICENABLER  (GICD + 0x180)
#define GICD_ICPENDR    (GICD + 0x280)
#define GICD_IPRIORITYR (GICD + 0x400)
#define GICD_ITARGETSR  (GICD + 0x800)
#define GICD_ICFGR      (GICD + 0xC00)
#define GICD_SGIR       (GICD + 0xF00)
#define GICC_CTLR       (GICC + 0x000)
#define GICC_PMR        (GICC + 0x004)
#define GICC_BPR        (GICC + 0x008)
#define GICC_IAR        (GICC + 0x00C)
#define GICC_EOIR       (GICC + 0x010)

#define GIC_SGI_RESCHED 0
#define GIC_PPI_CNTPNS  30
#define GIC_SPI_UART0   153    /* VideoCore IRQ 57 + 96 */
#define GIC_SPI_AUX     125    /* 29 + 96: the mini UART */

static int gic_id(enum irq_line l)
{
    switch (l) {
    case IRQ_TIMER: return GIC_PPI_CNTPNS;
    case IRQ_IPI:   return GIC_SGI_RESCHED;
    case IRQ_UART0: return GIC_SPI_UART0;
    case IRQ_AUX:   return GIC_SPI_AUX;
    default:        return -1;
    }
}

static void gic_set_priority(int id, uint8_t prio)
{
    uintptr_t a = GICD_IPRIORITYR + (id & ~3);
    uint32_t v = r32(a);
    v &= ~(0xffu << (8 * (id & 3)));
    v |= (uint32_t)prio << (8 * (id & 3));
    w32(a, v);
}

static void gic_set_target(int id, uint8_t cpumask)
{
    uintptr_t a = GICD_ITARGETSR + (id & ~3);
    uint32_t v = r32(a);
    v &= ~(0xffu << (8 * (id & 3)));
    v |= (uint32_t)cpumask << (8 * (id & 3));
    w32(a, v);
}

static void gic_init(void)
{
    uint32_t lines = ((r32(GICD_TYPER) & 0x1f) + 1) * 32;
    w32(GICD_CTLR, 0);
    for (uint32_t i = 32; i < lines; i += 32) {
        w32(GICD_ICENABLER + i / 8, 0xffffffff);
        w32(GICD_ICPENDR + i / 8, 0xffffffff);
    }
    for (uint32_t i = 32; i < lines; i++) {
        gic_set_priority((int)i, 0xa0);
        gic_set_target((int)i, 0x01);
    }
    for (uint32_t i = 32; i < lines; i += 16)
        w32(GICD_ICFGR + i / 4, 0);           /* level-triggered */
    w32(GICD_CTLR, 1);
}

static void gic_init_cpu(void)
{
    /* SGIs/PPIs (0-31) are banked per core. */
    w32(GICD_ICENABLER, 0xffff0000);
    for (int i = 0; i < 32; i++)
        gic_set_priority(i, 0xa0);
    w32(GICD_ISENABLER, (1u << GIC_SGI_RESCHED) | (1u << GIC_PPI_CNTPNS));
    w32(GICC_PMR, 0xf0);
    w32(GICC_BPR, 0);
    w32(GICC_CTLR, 1);
}

/* ---- BCM2836-style local controller + legacy controller ------------ */
#define LOCAL_BASE        0x40000000ul
#define LOCAL_GPU_ROUTE   (LOCAL_BASE + 0x0C)
#define LOCAL_TIMER_CTL(c) (LOCAL_BASE + 0x40 + 4 * (c))
#define LOCAL_MBOX_CTL(c)  (LOCAL_BASE + 0x50 + 4 * (c))
#define LOCAL_IRQ_SRC(c)   (LOCAL_BASE + 0x60 + 4 * (c))
#define LOCAL_MBOX0_SET(c) (LOCAL_BASE + 0x80 + 16 * (c))
#define LOCAL_MBOX0_CLR(c) (LOCAL_BASE + 0xC0 + 16 * (c))
#define SRC_CNTPNS        (1u << 1)
#define SRC_MBOX0         (1u << 4)
#define SRC_GPU           (1u << 8)

#define LEGACY_PENDING2   0xB208
#define LEGACY_ENABLE2    0xB214
#define LEGACY_UART0_BIT  (1u << (57 - 32))
#define LEGACY_PENDING1   0xB204
#define LEGACY_ENABLE1    0xB210
#define LEGACY_AUX_BIT    (1u << 29)

static void local_init(void)
{
    w32(LOCAL_GPU_ROUTE, 0);    /* VideoCore IRQs -> core 0 */
}

static void local_init_cpu(void)
{
    int c = cpu_id();
    w32(LOCAL_TIMER_CTL(c), SRC_CNTPNS);    /* nCNTPNSIRQ -> IRQ */
    w32(LOCAL_MBOX_CTL(c), 1);              /* mailbox 0 -> IRQ */
}

/* ---- Common -------------------------------------------------------- */
static bool use_gic(void) { return board.soc == SOC_BCM2711; }

const char *irq_controller_name(void)
{
    return use_gic() ? "GIC-400" : "BCM2836 local + legacy";
}

void irq_init(void)
{
    if (use_gic())
        gic_init();
    else
        local_init();
}

void irq_init_cpu(void)
{
    if (use_gic())
        gic_init_cpu();
    else
        local_init_cpu();
}

void irq_register(enum irq_line irq, irq_handler_t fn, void *arg)
{
    handlers[irq].fn = fn;
    handlers[irq].arg = arg;
}

void irq_enable(enum irq_line irq)
{
    if (use_gic()) {
        int id = gic_id(irq);
        w32(GICD_ISENABLER + (id / 32) * 4, 1u << (id % 32));
    } else if (irq == IRQ_UART0) {
        *(volatile uint32_t *)(mmio_base + LEGACY_ENABLE2) = LEGACY_UART0_BIT;
    } else if (irq == IRQ_AUX) {
        *(volatile uint32_t *)(mmio_base + LEGACY_ENABLE1) = LEGACY_AUX_BIT;
    }
}

void ipi_send(int cpu)
{
    __asm__ volatile("dsb ishst" ::: "memory");
    if (use_gic())
        w32(GICD_SGIR, (1u << (16 + cpu)) | GIC_SGI_RESCHED);
    else
        w32(LOCAL_MBOX0_SET(cpu), 1);
}

static void dispatch(enum irq_line l)
{
    this_cpu()->irqs++;
    if (handlers[l].fn)
        handlers[l].fn(handlers[l].arg);
}

void irq_handle(void *frame)
{
    struct cpu *c = this_cpu();

    if (use_gic()) {
        for (;;) {
            uint32_t iar = r32(GICC_IAR);
            uint32_t id = iar & 0x3ff;
            if (id >= 1020)
                break;
            if (id == GIC_PPI_CNTPNS)       dispatch(IRQ_TIMER);
            else if (id == GIC_SGI_RESCHED) dispatch(IRQ_IPI);
            else if (id == GIC_SPI_UART0)   dispatch(IRQ_UART0);
            else if (id == GIC_SPI_AUX)     dispatch(IRQ_AUX);
            w32(GICC_EOIR, iar);
        }
    } else {
        uint32_t src = r32(LOCAL_IRQ_SRC(c->id));
        if (src & SRC_CNTPNS)
            dispatch(IRQ_TIMER);
        if (src & SRC_MBOX0) {
            w32(LOCAL_MBOX0_CLR(c->id), 0xffffffff);
            dispatch(IRQ_IPI);
        }
        if (src & SRC_GPU) {
            uint32_t p2 = *(volatile uint32_t *)(mmio_base + LEGACY_PENDING2);
            if (p2 & LEGACY_UART0_BIT)
                dispatch(IRQ_UART0);
            if (*(volatile uint32_t *)(mmio_base + LEGACY_PENDING1) & LEGACY_AUX_BIT)
                dispatch(IRQ_AUX);
        }
    }

    /* Every interrupt has been acknowledged/EOI'd on this core, so it is
     * safe to switch threads now. */
    if (c->id == 0)
        proc_tick(frame);
    if (c->need_resched) {
        c->need_resched = false;
        if (c->current)
            thread_yield();
    }
}
