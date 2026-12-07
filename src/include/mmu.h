#pragma once
#include "types.h"
void mmu_init(void);                       /* build tables, enable MMU+caches */
bool mmu_enabled(void);
void mmu_map_noncacheable(uint64_t base, uint64_t size);
const char *mmu_attr_name(uint64_t addr);  /* for diagnostics */
