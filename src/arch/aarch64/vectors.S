/*
 * EL1 exception vector table. For now every exception is fatal: we save
 * the interrupted register file and hand it to exception_fatal() in C,
 * which prints ESR/ELR/FAR to the UART and draws an error screen.
 * IRQ handling arrives with the GIC-400 driver (milestone 2).
 */
    .macro VENTRY kind
    .balign 0x80
    sub     sp, sp, #(34 * 8)
    stp     x0,  x1,  [sp, #(0  * 8)]
    stp     x2,  x3,  [sp, #(2  * 8)]
    stp     x4,  x5,  [sp, #(4  * 8)]
    stp     x6,  x7,  [sp, #(6  * 8)]
    stp     x8,  x9,  [sp, #(8  * 8)]
    stp     x10, x11, [sp, #(10 * 8)]
    stp     x12, x13, [sp, #(12 * 8)]
    stp     x14, x15, [sp, #(14 * 8)]
    mov     x0, #\kind
    b       exception_common
    .endm

    .section .text
    .balign 0x800
    .global exception_vectors
exception_vectors:
    /* current EL, SP_EL0 */
    VENTRY 0
    VENTRY 1
    VENTRY 2
    VENTRY 3
    /* current EL, SP_ELx */
    VENTRY 4
    VENTRY 5
    VENTRY 6
    VENTRY 7
    /* lower EL, AArch64 */
    VENTRY 8
    VENTRY 9
    VENTRY 10
    VENTRY 11
    /* lower EL, AArch32 */
    VENTRY 12
    VENTRY 13
    VENTRY 14
    VENTRY 15

exception_common:
    stp     x16, x17, [sp, #(16 * 8)]
    stp     x18, x19, [sp, #(18 * 8)]
    stp     x20, x21, [sp, #(20 * 8)]
    stp     x22, x23, [sp, #(22 * 8)]
    stp     x24, x25, [sp, #(24 * 8)]
    stp     x26, x27, [sp, #(26 * 8)]
    stp     x28, x29, [sp, #(28 * 8)]
    str     x30,      [sp, #(30 * 8)]
    mrs     x1, esr_el1
    mrs     x2, elr_el1
    mrs     x3, far_el1
    mov     x4, sp                      /* struct trap_frame * */
    bl      exception_fatal
1:  wfe
    b       1b
