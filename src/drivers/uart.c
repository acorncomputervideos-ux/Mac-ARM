/* PL011 UART0 on GPIO14 (TXD0) / GPIO15 (RXD0), 115200 8N1. */
#include "uart.h"
#include "board.h"
#include "mbox.h"
#include "mmio.h"
#include "timer.h"
#include "irq.h"
#include "events.h"
#include "kprintf.h"

#define GPIO_BASE   0x200000
#define GPFSEL1     (GPIO_BASE + 0x04)
#define GPPUD       (GPIO_BASE + 0x94)     /* BCM2837 pull control      */
#define GPPUDCLK0   (GPIO_BASE + 0x98)
#define GPIO_PUP0   (GPIO_BASE + 0xE4)     /* BCM2711 GPIO_PUP_PDN_CNTRL */

#define UART0       0x201000
#define UART_DR     (UART0 + 0x00)
#define UART_FR     (UART0 + 0x18)
#define UART_IBRD   (UART0 + 0x24)
#define UART_FBRD   (UART0 + 0x28)
#define UART_LCRH   (UART0 + 0x2C)
#define UART_CR     (UART0 + 0x30)
#define UART_IFLS   (UART0 + 0x34)
#define UART_IMSC   (UART0 + 0x38)
#define UART_MIS    (UART0 + 0x40)
#define UART_ICR    (UART0 + 0x44)

#define FR_TXFF (1 << 5)
#define FR_RXFE (1 << 4)
#define FR_BUSY (1 << 3)

void uart_init(void)
{
    uint32_t a, b;

    /* Disable UART and wait for any transmission in progress. */
    mmio_write(UART_CR, 0);
    while (mmio_read(UART_FR) & FR_BUSY)
        ;

    /* Pin the UART reference clock to 48 MHz so the divisors are known. */
    a = CLOCK_UART;
    b = 48000000;
    mbox[0] = 9 * 4; mbox[1] = MBOX_REQUEST;
    mbox[2] = TAG_SET_CLOCK_RATE; mbox[3] = 12; mbox[4] = 0;
    mbox[5] = a; mbox[6] = b; mbox[7] = 0;    /* skip turbo = 0 */
    mbox[8] = MBOX_TAG_LAST;
    mbox_call(MBOX_CH_PROP);

    /* GPIO14/15 -> ALT0 (PL011 TXD0/RXD0). */
    uint32_t sel = mmio_read(GPFSEL1);
    sel &= ~((7u << 12) | (7u << 15));
    sel |= (4u << 12) | (4u << 15);
    mmio_write(GPFSEL1, sel);

    /* No pull-up/down on 14/15. */
    if (board.soc == SOC_BCM2711) {
        uint32_t pup = mmio_read(GPIO_PUP0);
        pup &= ~((3u << 28) | (3u << 30));
        mmio_write(GPIO_PUP0, pup);
    } else {
        mmio_write(GPPUD, 0);
        delay_us(5);
        mmio_write(GPPUDCLK0, (1u << 14) | (1u << 15));
        delay_us(5);
        mmio_write(GPPUDCLK0, 0);
    }

    mmio_write(UART_ICR, 0x7FF);
    /* 48 MHz / (16 * 115200) = 26.0417 -> IBRD 26, FBRD round(0.0417*64) = 3 */
    mmio_write(UART_IBRD, 26);
    mmio_write(UART_FBRD, 3);
    mmio_write(UART_LCRH, (3 << 5) | (1 << 4));    /* 8 bits, FIFO on */
    mmio_write(UART_IMSC, 0);
    mmio_write(UART_CR, (1 << 0) | (1 << 8) | (1 << 9));  /* EN, TXE, RXE */
}

/* The mini UART (BCM2711 ARM Peripherals, chapter 2): the console moves to
 * it, on the same two pins, when Bluetooth needs UART0. */
#define AUX_ENABLES 0x215004
#define MU_IO       0x215040
#define MU_IER      0x215044
#define MU_IIR      0x215048
#define MU_LCR      0x21504C
#define MU_MCR      0x215050
#define MU_LSR      0x215054
#define MU_CNTL     0x215060
#define MU_BAUD     0x215068
static volatile bool mini;

void uart_flush(void)
{
    if (mini)
        while (!(mmio_read(MU_LSR) & 0x40))
            ;
    else
        while (mmio_read(UART_FR) & FR_BUSY)
            ;
}

void uart_set_baud(uint32_t baud)
{
    /* divisor * 64 = 48 MHz * 4 / baud, rounded */
    uint32_t d = (4 * 48000000u + baud / 2) / baud;
    uart_flush();
    uint32_t cr = mmio_read(UART_CR);
    mmio_write(UART_CR, 0);
    mmio_write(UART_IBRD, d >> 6);
    mmio_write(UART_FBRD, d & 63);
    mmio_write(UART_LCRH, (3 << 5) | (1 << 4));    /* LCRH write latches the divisor */
    mmio_write(UART_CR, cr);
}

void uart_putc(char c)
{
    if (c == '\n')
        uart_putc('\r');
    if (mini) {
        while (!(mmio_read(MU_LSR) & 0x20))
            ;
        mmio_write(MU_IO, (uint32_t)(uint8_t)c);
        return;
    }
    while (mmio_read(UART_FR) & FR_TXFF)
        ;
    mmio_write(UART_DR, (uint32_t)(uint8_t)c);
}

void uart_puts(const char *s)
{
    while (*s)
        uart_putc(*s++);
}

int uart_getc_nonblock(void)
{
    if (mini)
        return mmio_read(MU_LSR) & 1 ? (int)(mmio_read(MU_IO) & 0xFF) : -1;
    if (mmio_read(UART_FR) & FR_RXFE)
        return -1;
    return (int)(mmio_read(UART_DR) & 0xFF);
}

#define INT_RX (1 << 4)
#define INT_RT (1 << 6)    /* receive timeout: FIFO not empty, line idle */

static void uart_irq(void *arg)
{
    (void)arg;
    /* Cleared first: a letter that comes while the others are read asks
     * again. Cleared last, it could be forgotten, and the port go deaf. */
    if (!mini)
        mmio_write(UART_ICR, INT_RX | INT_RT);
    int c;
    while ((c = uart_getc_nonblock()) >= 0)
        event_post(EV_KEY_DOWN, (uint32_t)c);
}

void uart_irq_init(void)
{
    irq_register(IRQ_UART0, uart_irq, NULL);
    mmio_write(UART_IFLS, 0);                 /* RX interrupt at 1/8 full */
    mmio_write(UART_ICR, 0x7FF);
    mmio_write(UART_IMSC, INT_RX | INT_RT);
    irq_enable(IRQ_UART0);
}

void uart_leave_uart0(void)
{
    if (mini)
        return;
    uint32_t id = CLOCK_CORE, hz = 0;
    if (!mbox_tag(TAG_GET_CLOCK_RATE, &id, &hz, 1) || !hz)
        hz = 500000000;
    kprintf("uart: the console moves to the mini UART (Bluetooth has UART0)\n");
    uart_flush();
    mmio_write(UART_IMSC, 0);
    mmio_write(AUX_ENABLES, mmio_read(AUX_ENABLES) | 1);
    mmio_write(MU_CNTL, 0);
    mmio_write(MU_IER, 0);
    mmio_write(MU_LCR, 3);                      /* 8 bits */
    mmio_write(MU_MCR, 0);
    mmio_write(MU_IIR, 0xC6);                   /* empty the FIFOs */
    mmio_write(MU_BAUD, (hz + 4 * 115200) / (8 * 115200) - 1);
    uint32_t sel = mmio_read(GPFSEL1);          /* GPIO14/15 -> ALT5 */
    sel &= ~((7u << 12) | (7u << 15));
    sel |= (2u << 12) | (2u << 15);
    mmio_write(GPFSEL1, sel);
    mmio_write(MU_CNTL, 3);
    mini = true;
    irq_register(IRQ_AUX, uart_irq, NULL);
    mmio_write(MU_IER, 0xD);                    /* when something has come (the manual's bits, as its errata have them) */
    irq_enable(IRQ_AUX);
}
