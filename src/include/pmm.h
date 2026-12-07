#pragma once
#include "memmap.h"

void     pmm_init(void);
uint64_t pmm_alloc(size_t pages);          /* physical address, 0 on failure */
uint64_t pmm_alloc_below(size_t pages, uint64_t limit);
void     pmm_free(uint64_t phys, size_t pages);
void     pmm_reserve(uint64_t base, uint64_t size);
size_t   pmm_free_pages(void);
size_t   pmm_total_pages(void);
