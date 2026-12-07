/*
 * EL1 exception vector table.
 *
 * IRQs from EL1 (the kernel and its threads) go to irq_entry, which saves
 * the full register file on the current thread's stack, calls irq_handle()
 * and returns with eret. irq_handle() may switch threads (preemption); the
 * frame stays on the preempted thread's stack until it is resumed, possibly
 * on another core.
 *
 * Everything else is still fatal and goes to exception_fatal().
 */
#define FRAME_SIZE (36 * 8)             /* x0-x30, elr, spsr, pad -> 16-aligned */

    .macro SAVE_REGS
    sub     sp, sp, #FRAME_SIZE
    stp     x0,  x1,  [sp, #(0  * 8)]
    stp     x2,  x3,  [sp, #(2  * 8)]
    stp     x4,  x5,  [sp, #(4  * 8)]
    stp     x6,  x7,  [sp, #(6  * 8)]
    stp     x8,  x9,  [sp, #(8  * 8)]
    stp     x10, x11, [sp, #(10 * 8)]
    stp     x12, x13, [sp, #(12 * 8)]
    stp     x14, x15, [sp, #(14 * 8)]
    stp     x16, x17, [sp, #(16 * 8)]
    stp     x18, x19, [sp, #(18 * 8)]
    stp     x20, x21, [sp, #(20 * 8)]
    stp     x22, x23, [sp, #(22 * 8)]
    stp     x24, x25, [sp, #(24 * 8)]
    stp     x26, x27, [sp, #(26 * 8)]
    stp     x28, x29, [sp, #(28 * 8)]
    mrs     x21, elr_el1
    mrs     x22, spsr_el1
    stp     x30, x21, [sp, #(30 * 8)]
    str     x22,      [sp, #(32 * 8)]
    .endm

    .macro FATAL kind
    .balign 0x80
    SAVE_REGS
    mov     x0, #\kind
    b       fatal_common
    .endm

    .macro IRQ_VEC
    .balign 0x80
    SAVE_REGS
    b       irq_common
    .endm

    .section .text
    .balign 0x800
    .global exception_vectors
exception_vectors:
    /* current EL, SP_EL0 */
    FATAL 0
    FATAL 1
    FATAL 2
    FATAL 3
    /* current EL, SP_ELx (the kernel) */
    FATAL 4
    IRQ_VEC
    FATAL 6
    FATAL 7
    /* lower EL, AArch64 */
    FATAL 8
    FATAL 9
    FATAL 10
    FATAL 11
    /* lower EL, AArch32 */
    FATAL 12
    FATAL 13
    FATAL 14
    FATAL 15

fatal_common:
    mrs     x1, esr_el1
    mrs     x2, elr_el1
    mrs     x3, far_el1
    mov     x4, sp                      /* struct trap_frame * */
    bl      exception_fatal
1:  wfe
    b       1b

irq_common:
    mov     x0, sp
    bl      irq_handle
    ldp     x30, x21, [sp, #(30 * 8)]
    ldr     x22,      [sp, #(32 * 8)]
    msr     elr_el1, x21
    msr     spsr_el1, x22
    ldp     x0,  x1,  [sp, #(0  * 8)]
    ldp     x2,  x3,  [sp, #(2  * 8)]
    ldp     x4,  x5,  [sp, #(4  * 8)]
    ldp     x6,  x7,  [sp, #(6  * 8)]
    ldp     x8,  x9,  [sp, #(8  * 8)]
    ldp     x10, x11, [sp, #(10 * 8)]
    ldp     x12, x13, [sp, #(12 * 8)]
    ldp     x14, x15, [sp, #(14 * 8)]
    ldp     x16, x17, [sp, #(16 * 8)]
    ldp     x18, x19, [sp, #(18 * 8)]
    ldp     x20, x21, [sp, #(20 * 8)]
    ldp     x22, x23, [sp, #(22 * 8)]
    ldp     x24, x25, [sp, #(24 * 8)]
    ldp     x26, x27, [sp, #(26 * 8)]
    ldp     x28, x29, [sp, #(28 * 8)]
    add     sp, sp, #FRAME_SIZE
    eret
