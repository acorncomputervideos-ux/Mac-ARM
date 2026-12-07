#pragma once
#include "types.h"
void dcache_clean_range(uintptr_t start, size_t size);
void dcache_invalidate_range(uintptr_t start, size_t size);
void dcache_clean_invalidate_range(uintptr_t start, size_t size);
void dcache_invalidate_all(void);
void tlb_invalidate_all(void);
void mmu_enable(uint64_t ttbr0, uint64_t tcr, uint64_t mair);
