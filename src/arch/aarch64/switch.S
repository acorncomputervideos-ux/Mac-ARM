/*
 * Kernel thread context switch.
 *
 * void context_switch(struct context *old, struct context *new)
 *   Saves callee-saved registers + sp into *old, loads them from *new and
 *   returns into the new context. Caller-saved registers are, by the AAPCS,
 *   already preserved by the caller. The kernel is built without FP/SIMD
 *   (-mgeneral-regs-only), so there is no FP state to switch.
 *
 * struct context { x19..x28, x29 (fp), x30 (lr), sp }   (13 x 8 bytes)
 */
    .section .text
    .global context_switch
context_switch:
    stp     x19, x20, [x0, #(0  * 8)]
    stp     x21, x22, [x0, #(2  * 8)]
    stp     x23, x24, [x0, #(4  * 8)]
    stp     x25, x26, [x0, #(6  * 8)]
    stp     x27, x28, [x0, #(8  * 8)]
    stp     x29, x30, [x0, #(10 * 8)]
    mov     x2, sp
    str     x2,       [x0, #(12 * 8)]

    ldp     x19, x20, [x1, #(0  * 8)]
    ldp     x21, x22, [x1, #(2  * 8)]
    ldp     x23, x24, [x1, #(4  * 8)]
    ldp     x25, x26, [x1, #(6  * 8)]
    ldp     x27, x28, [x1, #(8  * 8)]
    ldp     x29, x30, [x1, #(10 * 8)]
    ldr     x2,       [x1, #(12 * 8)]
    mov     sp, x2
    ret

/* First return of a new thread lands here: x19 = fn, x20 = arg. */
    .global thread_trampoline
thread_trampoline:
    mov     x0, x19
    mov     x1, x20
    bl      thread_entry
1:  wfe
    b       1b

/* First run of an application process (toolbox/process.c): x19 = its
 * number. proc_main never returns. */
    .global proc_trampoline
proc_trampoline:
    mov     x0, x19
    bl      proc_main
1:  wfe
    b       1b
