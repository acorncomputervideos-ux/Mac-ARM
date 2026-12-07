#pragma once
#include "types.h"
void uart_init(void);
void uart_putc(char c);
void uart_puts(const char *s);
int  uart_getc_nonblock(void);   /* -1 if no byte waiting */
void uart_irq_init(void);        /* RX interrupts -> EV_KEY_DOWN events */
