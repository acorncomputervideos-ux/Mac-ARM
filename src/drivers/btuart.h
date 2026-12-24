#pragma once
/* The wire to the Bluetooth half of the Pi 4's and Pi 400's radio chip:
 * UART0 on GPIO 30 to 33, with both sides able to say "wait". */
#include "types.h"
bool btuart_start(void);                /* takes UART0 from the console, and turns the chip on */
void btuart_stop(void);                 /* turns the chip off */
void btuart_speed(uint32_t baud);
void btuart_send(const uint8_t *p, size_t n);
size_t btuart_receive(uint8_t *p, size_t cap);
