#pragma once
#include "types.h"
/* ARM generic timer (CNTPCT_EL0) - identical on Pi 3, Pi 4 and QEMU. */
uint64_t timer_ticks(void);
uint64_t timer_freq(void);
uint64_t timer_us(void);
void     delay_us(uint64_t us);
