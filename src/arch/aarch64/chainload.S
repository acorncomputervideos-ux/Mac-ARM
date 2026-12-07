/*
 * Chainload stub for the serial kernel loader (src/kernel/loader.c).
 * loader.c copies these bytes well above the kernel and jumps to them, so
 * they can overwrite the running kernel at 0x80000 with the new image.
 * Position-independent, uses no stack or memory other than src/dst.
 * Runs with the MMU and D-cache off.
 *   x0 = DTB pointer (passed through), x1 = source, x2 = size in bytes
 */
    .section .text
    .global chainload_stub, chainload_stub_end
    .balign 16
chainload_stub:
    mov     x3, #0x80000
1:  ldrb    w4, [x1], #1
    strb    w4, [x3], #1
    subs    x2, x2, #1
    b.ne    1b
    dsb     sy
    ic      iallu                       /* drop stale instructions */
    dsb     sy
    isb
    mov     x4, #0x80000
    mov     x1, xzr
    mov     x2, xzr
    mov     x3, xzr
    br      x4
chainload_stub_end:
