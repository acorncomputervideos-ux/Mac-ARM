#pragma once
/* The Bluetooth chip's firmware, fetched from Raspberry Pi's own store
 * when the Bluetooth control panel is asked to (docs/BLUETOOTH.md). */
#include "types.h"
void btfirm_get(void);                  /* begin */
void btfirm_idle(void);                 /* often */
bool btfirm_busy(void);
const char *btfirm_text(void);          /* how far it is, or why it stopped; "" if never asked */
bool btfirm_failed(void);
