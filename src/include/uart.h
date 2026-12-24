#pragma once
#include "types.h"
void uart_init(void);
void uart_putc(char c);
void uart_puts(const char *s);
int  uart_getc_nonblock(void);   /* -1 if no byte waiting */
void uart_irq_init(void);
void uart_set_baud(uint32_t baud);    /* PL011 at 48 MHz: up to 3 Mbaud */
void uart_flush(void);                /* wait until the transmitter is idle */        /* RX interrupts -> EV_KEY_DOWN events */
/* Give UART0 up (to Bluetooth): the console goes on over the mini UART. */
void uart_leave_uart0(void);
