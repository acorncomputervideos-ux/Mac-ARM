#pragma once
#include "types.h"

/* Base of the ARM-visible peripheral window, detected in board_init():
 *   BCM2711 (Pi 4 / Pi 400, "low peripheral" mode): 0xFE000000
 *   BCM2837 (Pi 3, used by QEMU raspi3b):            0x3F000000          */
extern uintptr_t mmio_base;

static inline void dmb(void) { __asm__ volatile("dmb sy" ::: "memory"); }
static inline void dsb(void) { __asm__ volatile("dsb sy" ::: "memory"); }

static inline void mmio_write(uintptr_t off, uint32_t v)
{
    *(volatile uint32_t *)(mmio_base + off) = v;
}

static inline uint32_t mmio_read(uintptr_t off)
{
    return *(volatile uint32_t *)(mmio_base + off);
}

#define READ_SYSREG(r) ({ uint64_t _v; __asm__ volatile("mrs %0, " #r : "=r"(_v)); _v; })
