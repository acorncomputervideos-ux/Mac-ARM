/*
 * The Toolbox calls of a native application (original; docs/NATIVE.md).
 *
 * One small function per entry of src/toolbox/nfapi.h, in order: it loads
 * the kernel's function from the table the application was started with
 * and jumps to it, arguments untouched (x16 is the AAPCS64 scratch
 * register for exactly this). The application calls NewWindow and the
 * linker finds NewWindow here.
 */
    .text
    .set    nf_index, 0

    .macro  stub name
    .global \name
    .type   \name, %function
    .p2align 2
\name:
    adrp    x16, __nf_table
    ldr     x16, [x16, :lo12:__nf_table]
    ldr     x16, [x16, #(nf_index * 8)]
    br      x16
    .set    nf_index, nf_index + 1
    .endm

#define NF_API(n) stub n
#include "toolbox/nfapi.h"

    .section .rodata
    .global __nf_count
    .p2align 2
__nf_count:
    .word   nf_index
