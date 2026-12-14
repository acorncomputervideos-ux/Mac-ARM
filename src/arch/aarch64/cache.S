/*
 * Cache and MMU primitives (AArch64, EL1).
 *
 * Note for Cortex-A72: CPUECTLR_EL1.SMPEN must be set before caches are
 * enabled. The Raspberry Pi armstub sets it at EL3 for all cores; EL1
 * cannot write it.
 */
    .section .text

/* Common prologue: x2 = D-cache line size, x0 aligned down, x1 = end. */
    .macro DCACHE_RANGE op
    mrs     x3, ctr_el0
    ubfx    x3, x3, #16, #4          /* DminLine: log2(words) */
    mov     x2, #4
    lsl     x2, x2, x3               /* line size in bytes */
    add     x1, x0, x1
    sub     x3, x2, #1
    bic     x0, x0, x3
1:  dc      \op, x0
    add     x0, x0, x2
    cmp     x0, x1
    b.lo    1b
    dsb     sy
    ret
    .endm

/* void dcache_clean_range(uintptr_t start, size_t size) */
    .global dcache_clean_range
dcache_clean_range:
    DCACHE_RANGE cvac

/* void dcache_invalidate_range(uintptr_t start, size_t size) */
    .global dcache_invalidate_range
dcache_invalidate_range:
    DCACHE_RANGE ivac

/* void dcache_clean_invalidate_range(uintptr_t start, size_t size) */
    .global dcache_clean_invalidate_range
dcache_clean_invalidate_range:
    DCACHE_RANGE civac

/*
 * void dcache_invalidate_all(void)
 * Invalidate all data/unified caches up to the Level of Coherency by
 * set/way. Only valid while the D-cache is off (before mmu_enable).
 */
    .global dcache_invalidate_all
dcache_invalidate_all:
    mrs     x0, clidr_el1
    and     w3, w0, #0x07000000
    lsr     w3, w3, #23              /* w3 = LoC * 2 */
    cbz     w3, 5f
    mov     w10, #0                  /* w10 = level * 2 (CSSELR format) */
1:  add     w2, w10, w10, lsr #1     /* level * 3 */
    lsr     w1, w0, w2
    and     w1, w1, #7               /* cache type at this level */
    cmp     w1, #2
    b.lt    4f                       /* no data cache here */
    msr     csselr_el1, x10
    isb
    mrs     x1, ccsidr_el1
    and     w2, w1, #7
    add     w2, w2, #4               /* w2 = log2(line bytes) */
    ubfx    w4, w1, #3, #10          /* w4 = max way index */
    clz     w5, w4                   /* w5 = way field shift */
    ubfx    w6, w1, #13, #15         /* w6 = max set index */
    mov     w9, w4
2:  mov     w7, w6
3:  lsl     w11, w9, w5
    orr     w11, w10, w11
    lsl     w12, w7, w2
    orr     w11, w11, w12
    dc      isw, x11
    subs    w7, w7, #1
    b.ge    3b
    subs    w9, w9, #1
    b.ge    2b
4:  add     w10, w10, #2
    cmp     w3, w10
    b.gt    1b
5:  mov     x10, #0
    msr     csselr_el1, x10
    dsb     sy
    isb
    ret

/* void mmu_enable(uint64_t ttbr0, uint64_t tcr, uint64_t mair) */
    .global mmu_enable
mmu_enable:
    msr     mair_el1, x2
    msr     tcr_el1, x1
    msr     ttbr0_el1, x0
    isb
    tlbi    vmalle1
    ic      iallu
    dsb     ish
    isb
    mrs     x0, sctlr_el1
    orr     x0, x0, #(1 << 0)        /* M: MMU          */
    orr     x0, x0, #(1 << 2)        /* C: data cache   */
    orr     x0, x0, #(1 << 12)       /* I: instr. cache */
    bic     x0, x0, #(1 << 1)        /* A: no alignment checking */
    bic     x0, x0, #(1 << 19)       /* WXN off (JIT later needs W+X control) */
    msr     sctlr_el1, x0
    isb
    ret

/* void tlb_invalidate_all(void) */
    .global tlb_invalidate_all
tlb_invalidate_all:
    dsb     ishst
    tlbi    vmalle1is                   /* all cores share these tables */
    dsb     ish
    isb
    ret

/* void icache_sync_range(uintptr_t start, size_t size) */
    .global icache_sync_range
icache_sync_range:
    add     x1, x0, x1               /* end */
    mrs     x3, ctr_el0
    ubfx    x4, x3, #16, #4          /* DminLine */
    mov     x2, #4
    lsl     x2, x2, x4
    sub     x4, x2, #1
    bic     x5, x0, x4
1:  dc      cvau, x5
    add     x5, x5, x2
    cmp     x5, x1
    b.lo    1b
    dsb     ish
    and     x4, x3, #0xf             /* IminLine */
    mov     x2, #4
    lsl     x2, x2, x4
    sub     x4, x2, #1
    bic     x5, x0, x4
2:  ic      ivau, x5
    add     x5, x5, x2
    cmp     x5, x1
    b.lo    2b
    dsb     ish
    isb
    ret
