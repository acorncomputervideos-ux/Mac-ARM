/*
 * The wire to the Bluetooth chip (docs/BLUETOOTH.md). Register layout: ARM
 * PL011 Technical Reference Manual, BCM2711 ARM Peripherals. Which pins, and
 * which line of the firmware's GPIO expander turns the chip on, are facts
 * from Raspberry Pi's device trees (bcm2711-rpi-400.dts and its includes).
 *
 * Whole bytes wait in two rings; the interrupt moves them. When nobody
 * empties the ring for arrivals, the UART's own RTS line holds the chip.
 */
#include "btuart.h"
#include "board.h"
#include "irq.h"
#include "kprintf.h"
#include "mbox.h"
#include "mmio.h"
#include "sched.h"
#include "spinlock.h"
#include "timer.h"
#include "uart.h"

#define GPFSEL3   0x20000C
#define GPIO_PUP1 0x2000E8              /* the pulls of GPIO 16 to 31 */
#define GPIO_PUP2 0x2000EC              /* and of 32 to 47 */
#define U(r)      (0x201000 + (r))
enum { DR = 0x00, FR = 0x18, IBRD = 0x24, FBRD = 0x28, LCRH = 0x2C, CR = 0x30, IFLS = 0x34, IMSC = 0x38, ICR = 0x44 };
enum { FR_BUSY = 1 << 3, FR_RXFE = 1 << 4, FR_TXFF = 1 << 5 };
enum { INT_RX = 1 << 4, INT_TX = 1 << 5, INT_RT = 1 << 6 };
enum { CR_ON = 1 << 0 | 1 << 8 | 1 << 9 | 1 << 14 | 1 << 15 };  /* on, both ways, RTS and CTS by itself */
#define TAG_SET_GPIO_STATE 0x00038041
#define EXPGPIO_BT_ON      128

enum { RING = 16384 };
static uint8_t rx[RING], tx[RING];
static volatile uint32_t rx_in, rx_out, tx_in, tx_out;
static uint32_t mask;
static spinlock_t bt_lock = SPINLOCK_INIT("btuart");

static void pump(void)                  /* with the lock */
{
    uint32_t was = mask;
    while (tx_out != tx_in && !(mmio_read(U(FR)) & FR_TXFF))
        mmio_write(U(DR), tx[tx_out++ % RING]);
    while (rx_in - rx_out < RING && !(mmio_read(U(FR)) & FR_RXFE))
        rx[rx_in++ % RING] = (uint8_t)mmio_read(U(DR));
    mask = (tx_out != tx_in ? INT_TX : 0) | (rx_in - rx_out < RING ? INT_RX | INT_RT : 0);
    if (mask != was)
        mmio_write(U(IMSC), mask);
}

static void bt_irq(void *arg)
{
    (void)arg;
    spin_lock(&bt_lock);
    mmio_write(U(ICR), INT_RX | INT_RT);        /* (first: a byte that comes meanwhile asks again) */
    pump();
    spin_unlock(&bt_lock);
}

static bool bt_on(bool on)
{
    uint32_t gpio = EXPGPIO_BT_ON, state = on;
    return mbox_tag(TAG_SET_GPIO_STATE, &gpio, &state, 2);
}

void btuart_speed(uint32_t baud)
{
    uint64_t end = timer_us() + 100000;
    while ((tx_out != tx_in || mmio_read(U(FR)) & FR_BUSY) && timer_us() < end)
        ;
    uint32_t d = (4 * 48000000u + baud / 2) / baud;
    spin_lock(&bt_lock);
    mmio_write(U(CR), 0);
    mmio_write(U(IBRD), d >> 6);
    mmio_write(U(FBRD), d & 63);
    mmio_write(U(LCRH), 3 << 5 | 1 << 4);       /* 8 bits, FIFOs; and the speed takes effect */
    mmio_write(U(CR), CR_ON);
    spin_unlock(&bt_lock);
}

/* (On a BCM2837 only in the emulator, for the tests: see bthost.c.) */
bool btuart_start(void)
{
    uart_leave_uart0();
    if (!bt_on(false))
        kprintf("bt: cannot set BT_ON (firmware GPIO expander)\n");
    thread_sleep_ms(20);
    uint32_t f = mmio_read(GPFSEL3);            /* 30 CTS, 31 RTS, 32 TXD, 33 RXD: all ALT3 */
    f = (f & ~0xfffu) | 0xfffu;
    mmio_write(GPFSEL3, f);
    if (board.soc == SOC_BCM2711) {
        mmio_write(GPIO_PUP1, (mmio_read(GPIO_PUP1) & ~(15u << 28)) | 1u << 28);    /* pulled up: CTS and RXD */
        mmio_write(GPIO_PUP2, (mmio_read(GPIO_PUP2) & ~15u) | 1u << 2);
    }
    rx_in = rx_out = tx_in = tx_out = 0;
    mask = INT_RX | INT_RT;
    btuart_speed(115200);
    mmio_write(U(IFLS), 2 << 3 | 1);            /* asks at half full, or a quarter left to go */
    mmio_write(U(ICR), 0x7ff);
    irq_register(IRQ_UART0, bt_irq, NULL);
    mmio_write(U(IMSC), mask);
    irq_enable(IRQ_UART0);
    bt_on(true);
    thread_sleep_ms(120);
    spin_lock(&bt_lock);
    rx_out = rx_in;                             /* whatever the pins said while it woke */
    spin_unlock(&bt_lock);
    return true;
}

void btuart_stop(void)
{
    spin_lock(&bt_lock);
    mask = 0;
    mmio_write(U(IMSC), 0);
    mmio_write(U(CR), 0);
    spin_unlock(&bt_lock);
    bt_on(false);
}

void btuart_send(const uint8_t *p, size_t n)
{
    uint64_t end = timer_us() + 500000;
    while (n) {
        spin_lock(&bt_lock);
        while (n && tx_in - tx_out < RING)
            tx[tx_in++ % RING] = *p++, n--;
        pump();
        spin_unlock(&bt_lock);
        if (n) {
            if (timer_us() > end)               /* it holds us: it is not well */
                return;
            thread_sleep_ms(1);
        }
    }
}

size_t btuart_receive(uint8_t *p, size_t cap)
{
    size_t n = 0;
    spin_lock(&bt_lock);
    while (n < cap && rx_out != rx_in)
        p[n++] = rx[rx_out++ % RING];
    pump();
    spin_unlock(&bt_lock);
    return n;
}
