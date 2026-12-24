#pragma once
#include "types.h"

/* Logical interrupt numbers, mapped to the SoC's controller:
 *   BCM2711: GIC-400 (PPI 30 timer, SGI 0 IPI, SPI 153 UART0, 125 the mini UART)
 *   BCM2837: ARM local controller + legacy VideoCore controller (QEMU) */
enum irq_line { IRQ_TIMER, IRQ_IPI, IRQ_UART0, IRQ_AUX, IRQ_COUNT };

typedef void (*irq_handler_t)(void *arg);

void irq_init(void);                 /* once, on core 0: distributor etc.   */
void irq_init_cpu(void);             /* every core: its banked/local setup  */
void irq_register(enum irq_line irq, irq_handler_t fn, void *arg);
void irq_enable(enum irq_line irq);  /* global (shared) lines -> core 0     */
void ipi_send(int cpu);
const char *irq_controller_name(void);

/* Called from vectors.S with the saved register frame. */
void irq_handle(void *frame);
