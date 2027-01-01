#pragma once
/*
 * A network for the emulator's pretend Pi 3, which has none: frames go over
 * its second serial port, each with its length before it, to
 * tests/pretend/netserial.py. Only in a build with -DNET_SERIAL (never a
 * release): make BUILD=build-alt/net EXTRA=-DNET_SERIAL build-alt/net/kernel8.img
 */
#include "mmio.h"
#include "rng.h"
#define NS(r) mmio_read(0x215000 + (r))
static uint8_t ns_buf[1600];
static uint32_t ns_have;
static void ns_put(uint8_t c)
{
    while (!(NS(0x54) & 0x20))
        ;
    mmio_write(0x215040, c);
}
static int ns_transmit(struct netif *n, const void *frame, size_t len)
{
    const uint8_t *p = frame;
    (void)n;
    ns_put((uint8_t)(len >> 8)), ns_put((uint8_t)len);
    for (size_t i = 0; i < len; i++)
        ns_put(p[i]);
    return 0;
}
static struct netif ns_if = { .name = "serial", .mac = { 0x52, 0x54, 0, 0x4e, 0x46, 9 }, .mtu = 1500, .transmit = ns_transmit };
static void ns_start(void)
{
    rng_bytes(ns_if.mac + 4, 2);        /* two machines on one network must not be the same */
    mmio_write(0x215004, mmio_read(0x215004) | 1);
    mmio_write(0x21504c, 3), mmio_write(0x215048, 6), mmio_write(0x215060, 3);
    net_attach(&ns_if);
}
static int ns_poll(void)
{
    int n = 0;
    while ((NS(0x54) & 1) && n < 20000) {
        ns_buf[ns_have++] = (uint8_t)NS(0x40);
        n++;
        uint32_t len = ns_have >= 2 ? (uint32_t)ns_buf[0] << 8 | ns_buf[1] : 1598;
        if (len > 1598)
            ns_have = 0;
        else if (ns_have == len + 2)
            net_input(ns_buf + 2, len), ns_have = 0;
    }
    return n;
}
