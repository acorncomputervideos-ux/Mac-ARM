#pragma once
#include "types.h"
void dcache_clean_range(uintptr_t start, size_t size);
void dcache_invalidate_range(uintptr_t start, size_t size);
void dcache_clean_invalidate_range(uintptr_t start, size_t size);
void dcache_invalidate_all(void);
/* Code written as data (a loaded program): clean the D-cache to the point
 * of unification and invalidate the I-cache over the range. */
void icache_sync_range(uintptr_t start, size_t size);
void tlb_invalidate_all(void);
void mmu_enable(uint64_t ttbr0, uint64_t tcr, uint64_t mair);
