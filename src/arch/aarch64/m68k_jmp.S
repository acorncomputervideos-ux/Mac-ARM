/*
 * setjmp/longjmp for the 68k interpreter (src/m68k/m68k.c), which ends an
 * instruction that hits a bus or address error by jumping back to the
 * top of m68k_step. The kernel has no C library, so here they are.
 *
 * int  m68k_setjmp(m68k_jmp b)    saves x19..x30 and sp; returns 0
 * void m68k_longjmp(m68k_jmp b)   back to that m68k_setjmp, which returns 1
 *
 * m68k_jmp is uint64_t[13]. Only callee-saved registers need keeping (the
 * AAPCS), and the kernel has no FP/SIMD state (-mgeneral-regs-only).
 */
    .section .text
    .global m68k_setjmp
m68k_setjmp:
    stp     x19, x20, [x0, #(0  * 8)]
    stp     x21, x22, [x0, #(2  * 8)]
    stp     x23, x24, [x0, #(4  * 8)]
    stp     x25, x26, [x0, #(6  * 8)]
    stp     x27, x28, [x0, #(8  * 8)]
    stp     x29, x30, [x0, #(10 * 8)]
    mov     x2, sp
    str     x2,       [x0, #(12 * 8)]
    mov     w0, #0
    ret

    .global m68k_longjmp
m68k_longjmp:
    ldp     x19, x20, [x0, #(0  * 8)]
    ldp     x21, x22, [x0, #(2  * 8)]
    ldp     x23, x24, [x0, #(4  * 8)]
    ldp     x25, x26, [x0, #(6  * 8)]
    ldp     x27, x28, [x0, #(8  * 8)]
    ldp     x29, x30, [x0, #(10 * 8)]
    ldr     x2,       [x0, #(12 * 8)]
    mov     sp, x2
    mov     w0, #1
    ret                                 /* to m68k_setjmp's caller, via the saved x30 */
