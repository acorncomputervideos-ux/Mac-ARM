/*
 * Kernel side of the network: one thread that brings up the Pi 4 / Pi 400
 * Ethernet (GENET), watches the link, feeds received frames to the stack
 * and runs its timers. The Pi 3 (and QEMU raspi3b) has its Ethernet on
 * USB (LAN9514 behind the DWC2 controller), for which there is no driver.
 *
 * Settings (settings.txt): net.ip = dhcp | a.b.c.d, net.mask, net.router,
 * net.dns.
 */
#include "nethost.h"
#include "board.h"
#include "kprintf.h"
#include "mutex.h"
#include "net.h"
#include "sched.h"
#include "settings.h"
#include "timer.h"
#include "drivers/genet.h"

const char *net_status = "starting";
static mutex_t net_mutex = MUTEX_INIT("net");
static struct genet_link link_now;

static void lock(void) { mutex_lock(&net_mutex); }
static void unlock(void) { mutex_unlock(&net_mutex); }

bool net_link(int *speed, bool *full)
{
    if (speed) *speed = link_now.speed;
    if (full) *full = link_now.full_duplex;
    return link_now.up;
}

static void apply_settings(void)
{
    const char *ip = settings_get("net.ip", "dhcp");
    uint32_t a, m, g = 0, d = 0;
    if (strcmp(ip, "dhcp") && net_parse_ip(ip, &a)) {
        if (!net_parse_ip(settings_get("net.mask", "255.255.255.0"), &m))
            m = 0xffffff00;
        net_parse_ip(settings_get("net.router", ""), &g);
        net_parse_ip(settings_get("net.dns", ""), &d);
        net_set_static(a, m, g, d);
        kprintf("net: fixed address %s (settings.txt)\n", ip);
    }
}

static void net_thread(void *arg)
{
    (void)arg;
    net_platform.now_us = timer_us;
    net_platform.lock = lock;
    net_platform.unlock = unlock;
    if (board.soc != SOC_BCM2711) {
        kprintf("net: this board's Ethernet is on USB (Pi 3), which has no driver\n");
        net_status = "no Ethernet driver for this board";
        thread_exit();
    }
    struct netif *nif = genet_init();
    if (!nif) {
        net_status = "Ethernet did not start";
        thread_exit();
    }
    net_status = "no cable";
    bool attached = false, applied = false;
    uint64_t next_link = 0;
    for (;;) {
        uint64_t now = timer_us();
        if (now >= next_link) {
            next_link = now + 500000;
            if (!applied && settings_get("net.ip", NULL)) {
                applied = true;                     /* the card has been read */
                apply_settings();
            }
            if (genet_check_link(&link_now)) {
                if (link_now.up && !attached) {
                    net_attach(nif);
                    attached = true;
                } else if (!link_now.up && attached) {
                    net_detach();
                    attached = false;
                }
            }
            net_status = !link_now.up ? "no cable" : net_ready() ? "connected" : "getting an address";
        }
        int n = genet_poll();
        net_poll();
        if (!n)
            thread_sleep_ms(2);
    }
}

void net_start(void)
{
    if (!thread_create("net", net_thread, NULL, -1))
        kprintf("net: cannot create thread\n");
}
