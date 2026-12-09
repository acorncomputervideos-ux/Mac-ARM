#pragma once
#include <stdbool.h>

/* A boot-time check that the PowerPC interpreter runs here (src/ppc/selftest.c). */
bool ppc_selftest(void);
