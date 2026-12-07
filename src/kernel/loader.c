#include "loader.h"
#include "kprintf.h"
#include "timer.h"
#include "uart.h"

#ifndef LOADER_WAIT_MS
#define LOADER_WAIT_MS 1000
#endif

#define LOADER_MAX  (16u << 20)            /* largest kernel accepted */
#define BUF_A       0x10000000ul           /* receive buffer (256 MB) */
#define BUF_B       0x18000000ul           /* used if the DTB sits in A */

extern char chainload_stub[], chainload_stub_end[];

uint32_t crc32_update(uint32_t crc, const void *data, size_t n)
{
    const uint8_t *p = data;
    crc = ~crc;
    while (n--) {
        crc ^= *p++;
        for (int k = 0; k < 8; k++)
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1)));
    }
    return ~crc;
}

/* Byte with timeout; -1 on timeout. */
static int getc_timeout(uint32_t ms)
{
    uint64_t end = timer_us() + (uint64_t)ms * 1000;
    int c;
    while ((c = uart_getc_nonblock()) < 0)
        if (timer_us() > end)
            return -1;
    return c;
}

static bool get_u32(uint32_t *v)
{
    uint32_t x = 0;
    for (int i = 0; i < 4; i++) {
        int c = getc_timeout(1000);
        if (c < 0)
            return false;
        x |= (uint32_t)c << (8 * i);
    }
    *v = x;
    return true;
}

void loader_run(uint64_t dtb)
{
    if (LOADER_WAIT_MS == 0)
        return;
    uart_puts("NINEFOLD-LOADER-READY\n");
    static const char magic[] = "NFLD";
    int matched = 0;
    uint64_t end = timer_us() + (uint64_t)LOADER_WAIT_MS * 1000;
    while (matched < 4 && timer_us() < end) {
        int c = uart_getc_nonblock();
        if (c < 0)
            continue;
        matched = c == magic[matched] ? matched + 1 : (c == 'N');
    }
    if (matched < 4)
        return;

    uint32_t size, crc, baud;
    if (!get_u32(&size) || !get_u32(&crc) || !get_u32(&baud)) {
        uart_puts("ERR header\n");
        return;
    }
    if (size == 0 || size > LOADER_MAX) {
        uart_puts("ERR size\n");
        return;
    }
    if (baud && (baud < 9600 || baud > 3000000)) {
        uart_puts("ERR baud\n");
        return;
    }
    uint8_t *buf = (uint8_t *)BUF_A;
    if (dtb >= BUF_A && dtb < BUF_A + LOADER_MAX + 0x100000)
        buf = (uint8_t *)BUF_B;
    uint8_t *stub = buf + LOADER_MAX;

    uart_puts("OK\n");
    if (baud)
        uart_set_baud(baud);

    uint32_t got = 0, c32 = 0;
    while (got < size) {
        int c = getc_timeout(3000);
        if (c < 0)
            break;
        buf[got++] = (uint8_t)c;
        uint8_t b = (uint8_t)c;
        c32 = crc32_update(c32, &b, 1);
    }
    if (got < size || c32 != crc) {
        if (baud)
            uart_set_baud(115200);
        for (int i = 0; i < 200000 && uart_getc_nonblock() >= 0; i++)
            ;   /* drain whatever is left */
        kprintf("ERR %s (got %u of %u bytes, crc %08x want %08x)\n",
                got < size ? "timeout" : "crc", got, size, c32, crc);
        return;
    }
    uart_puts("GO\n");
    uart_flush();
    if (baud)
        uart_set_baud(115200);      /* the new kernel expects 115200 */

    size_t sn = (size_t)(chainload_stub_end - chainload_stub);
    for (size_t i = 0; i < sn; i++)
        stub[i] = ((uint8_t *)chainload_stub)[i];
    __asm__ volatile("dsb sy; ic iallu; dsb sy; isb" ::: "memory");
    ((void (*)(uint64_t, uint64_t, uint64_t))(uintptr_t)stub)(dtb, (uint64_t)(uintptr_t)buf, size);
    __builtin_unreachable();
}
