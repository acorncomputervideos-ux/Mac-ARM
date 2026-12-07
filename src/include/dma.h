#pragma once
#include "types.h"

/* Memory for devices that read/write RAM themselves (USB controller).
 * The pool is mapped Normal non-cacheable, so no cache maintenance is
 * needed, and lies below 1 GB (the BCM2711's PCIe can reach 0..3 GB).
 * Allocations are permanent for now (bump allocator). */
void *dma_alloc(size_t size, size_t align);          /* zeroed; NULL if full */
static inline uint64_t dma_addr(const volatile void *p) { return (uint64_t)(uintptr_t)p; }
void dma_init(void);                                 /* kernel: before SMP */
size_t dma_used(void);
