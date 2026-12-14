#pragma once
/*
 * Loader for native application images (original code; the format is the
 * System V ELF specification with its AArch64 supplement, "ELF for the
 * Arm 64-bit Architecture").
 *
 * An application is a position-independent executable (ET_DYN, EM_AARCH64,
 * little-endian, 64-bit) linked by sdk/app.mk: its segments are copied
 * into one block of memory, its bss is zeroed, and its R_AARCH64_RELATIVE
 * relocations (the only kind such an image has) are applied. Anything
 * else (other relocations, symbols to resolve, an interpreter) is refused.
 * Plain C with no kernel dependencies, so the host tests use it as it is.
 */
#include "types.h"

struct elf_image {
    void *mem;                  /* what alloc returned: free this */
    uint8_t *base;              /* the image's address 0 (page aligned) */
    size_t size;                /* bytes from base */
    uintptr_t entry;            /* address of the entry point */
    int relocs;                 /* relocations applied */
};

#define ELF_MAX_IMAGE (16u << 20)

/* 0, or -1 with a reason in `why` (a phrase: "not an AArch64 program"). */
int elf_load(const uint8_t *file, size_t len, void *(*alloc)(size_t), struct elf_image *out,
             char *why, int why_cap);
