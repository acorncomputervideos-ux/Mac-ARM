#pragma once
#include "types.h"
bool memtest_run(void);
bool memtest_run_smp(void);   /* needs the scheduler running */
