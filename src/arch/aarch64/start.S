/*
 * Ninefold - AArch64 entry points for Raspberry Pi 4 / Pi 400 (BCM2711).
 *
 * _start            core 0, entered by the firmware at 0x80000 (x0 = DTB)
 * secondary_entry   cores 1-3, released from the firmware spin table by
 *                   smp_start() (see src/kernel/smp.c)
 *
 * The firmware enters at EL2 on the Pi; QEMU may use EL3 or EL2.
 */

#define SCTLR_EL1_RES1   0x30d00800      /* RES1 bits; MMU, D-cache off      */
#define SCTLR_M          (1 << 0)
#define SCTLR_C          (1 << 2)
#define SCTLR_I          (1 << 12)
#define HCR_EL2_RW       (1 << 31)       /* EL1 is AArch64                   */
#define SPSR_EL1H_MASKED 0x3c5           /* EL1h, D/A/I/F masked             */
#define SPSR_EL2H_MASKED 0x3c9           /* EL2h, D/A/I/F masked             */
#define SCR_EL3_VALUE    0x5b1           /* NS, res1, SMD, HCE, RW           */

/* Drop from EL3/EL2 to EL1h with interrupts masked. Clobbers x0, x2. */
    .macro DROP_TO_EL1
    mrs     x0, CurrentEL
    lsr     x0, x0, #2
    cmp     x0, #3
    b.ne    1f
    ldr     x2, =SCR_EL3_VALUE
    msr     scr_el3, x2
    ldr     x2, =SPSR_EL2H_MASKED
    msr     spsr_el3, x2
    adr     x2, 1f
    msr     elr_el3, x2
    eret
1:  mrs     x0, CurrentEL
    lsr     x0, x0, #2
    cmp     x0, #2
    b.ne    2f
    ldr     x2, =HCR_EL2_RW
    msr     hcr_el2, x2
    mov     x2, #3                      /* EL1 may use physical counter/timer */
    msr     cnthctl_el2, x2
    msr     cntvoff_el2, xzr
    ldr     x2, =0x33ff                 /* CPTR_EL2: do not trap FP/SIMD */
    msr     cptr_el2, x2
    msr     hstr_el2, xzr
    mrs     x2, midr_el1
    msr     vpidr_el2, x2
    mrs     x2, mpidr_el1
    msr     vmpidr_el2, x2
    ldr     x2, =SCTLR_EL1_RES1
    msr     sctlr_el1, x2
    ldr     x2, =SPSR_EL1H_MASKED
    msr     spsr_el2, x2
    adr     x2, 2f
    msr     elr_el2, x2
    eret
2:  mov     x2, #(3 << 20)              /* CPACR_EL1.FPEN: FP/SIMD allowed */
    msr     cpacr_el1, x2
    isb
    msr     fpcr, xzr                   /* round to nearest, no flush to zero, no default NaN:
                                           the PowerPC translator's FPU code relies on it */
    ldr     x2, =exception_vectors
    msr     vbar_el1, x2
    .endm

    .section .text.boot, "ax"
    .global _start
_start:
    mov     x19, x0                     /* keep DTB pointer from firmware */

    mrs     x1, mpidr_el1
    and     x1, x1, #0xff
    cbnz    x1, park                    /* only core 0 continues */

    mrs     x20, CurrentEL
    lsr     x20, x20, #2                /* x20 = EL we were booted in */

    DROP_TO_EL1

    ldr     x2, =__stack_top
    mov     sp, x2

    ldr     x1, =__bss_start
    ldr     x2, =__bss_end
3:  cmp     x1, x2
    b.hs    4f
    str     xzr, [x1], #8
    b       3b

4:  /* Instruction cache may be enabled with the MMU off. */
    ic      iallu
    dsb     sy
    mrs     x2, sctlr_el1
    orr     x2, x2, #SCTLR_I
    msr     sctlr_el1, x2
    isb

    mov     x0, x19                     /* arg0: DTB physical address */
    mov     x1, x20                     /* arg1: boot exception level */
    bl      kernel_main

park:
    wfe
    b       park

/*
 * Secondary cores. The MMU and caches are off until we load the page
 * tables prepared by core 0 from `smp_boot` (cleaned to memory by core 0).
 * No stack is used before the caches are on. Set/way cache invalidation is
 * deliberately NOT done here: it would discard core 0's dirty lines in the
 * shared L2. The per-core L1 is invalidated by hardware on reset.
 *
 * struct smp_boot { u64 ttbr0, tcr, mair; u64 stack[4]; }
 */
    .global secondary_entry
secondary_entry:
    DROP_TO_EL1

    ldr     x1, =smp_boot
    ldr     x2, [x1, #16]
    msr     mair_el1, x2
    ldr     x2, [x1, #8]
    msr     tcr_el1, x2
    ldr     x2, [x1, #0]
    msr     ttbr0_el1, x2
    isb
    tlbi    vmalle1
    ic      iallu
    dsb     ish
    isb
    mrs     x2, sctlr_el1
    orr     x2, x2, #SCTLR_M
    orr     x2, x2, #SCTLR_C
    orr     x2, x2, #SCTLR_I
    msr     sctlr_el1, x2
    isb

    mrs     x0, mpidr_el1
    and     x0, x0, #0xff               /* x0 = core number */
    add     x2, x1, #24
    ldr     x2, [x2, x0, lsl #3]
    mov     sp, x2
    bl      secondary_main
    b       park
