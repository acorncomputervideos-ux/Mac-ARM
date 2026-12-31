/*
 * Kernel side of the network: one thread that brings up the Pi 4 / Pi 400
 * Ethernet (GENET) and Wi-Fi (CYW43455/43456 over SDIO), feeds received
 * frames to the stack and runs its timers. The stack has one interface at
 * a time: Ethernet while a cable is in, else Wi-Fi once it has joined a
 * network. The Pi 3 (and QEMU raspi3b) has its Ethernet on USB, for which
 * there is no driver, and its Wi-Fi on the controller the SD card uses
 * there.
 *
 * Settings (settings.txt): net.ip = dhcp | a.b.c.d, net.mask, net.router,
 * net.dns; wifi.ssid and wifi.password (in plain text) for the network
 * to join at start.
 *
 * The Wi-Fi firmware is read from the card: /boot/brcm/ (see
 * scripts/fetch-firmware.sh). Wi-Fi is NOT TESTED ON HARDWARE.
 */
#include "nethost.h"
#include "board.h"
#include "cyw43.h"
#include "errors.h"
#include "heap.h"
#include "kprintf.h"
#include "mutex.h"
#include "net.h"
#include "sched.h"
#include "sdio.h"
#include "settings.h"
#include "storage.h"
#include "timer.h"
#include "vfs.h"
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

/* ---- Wi-Fi: requests from the desktop, a snapshot for it --------------- */
static mutex_t wifi_mutex = MUTEX_INIT("wifi");
static struct wifi_status wifi_snap = { .note = "starting" };
static enum { REQ_NONE, REQ_SCAN, REQ_JOIN, REQ_LEAVE } wifi_req;
static char req_ssid[33], req_pass[64];
static bool wifi_up;                    /* the chip is running */
static bool wifi_auto;                  /* rejoin wifi.ssid when it drops */
static uint64_t wifi_retry;

void wifi_get_status(struct wifi_status *s)
{
    mutex_lock(&wifi_mutex);
    *s = wifi_snap;
    mutex_unlock(&wifi_mutex);
}

static void request(int what, const char *ssid, const char *pass)
{
    mutex_lock(&wifi_mutex);
    wifi_req = what;
    if (ssid) ksnprintf(req_ssid, sizeof req_ssid, "%s", ssid);
    if (pass) ksnprintf(req_pass, sizeof req_pass, "%s", pass);
    mutex_unlock(&wifi_mutex);
}

void wifi_request_scan(void) { request(REQ_SCAN, NULL, NULL); }
void wifi_request_join(const char *ssid, const char *password) { request(REQ_JOIN, ssid, password); }
void wifi_request_leave(void) { request(REQ_LEAVE, NULL, NULL); }

static void set_note(const char *s)
{
    mutex_lock(&wifi_mutex);
    ksnprintf(wifi_snap.note, sizeof wifi_snap.note, "%s", s);
    mutex_unlock(&wifi_mutex);
}

static volatile unsigned news;
unsigned wifi_news(void) { return news; }

static void snapshot(bool using_wifi)
{
    static enum wifi_state was = WIFI_DOWN;
    if (wifi_up && cyw43_state() != was) {
        was = cyw43_state();
        if (was == WIFI_CONNECTED || was == WIFI_FAILED)
            news++;
    }
    struct wifi_bss b[WIFI_MAX_BSS];
    int n = wifi_up ? cyw43_scan_results(b, WIFI_MAX_BSS) : 0;
    mutex_lock(&wifi_mutex);
    wifi_snap.present = wifi_up;
    wifi_snap.state = wifi_up ? cyw43_state() : WIFI_DOWN;
    wifi_snap.scanning = wifi_up && cyw43_scanning();
    wifi_snap.rssi = wifi_up ? cyw43_rssi() : 0;
    wifi_snap.using_wifi = using_wifi;
    if (wifi_up) {
        ksnprintf(wifi_snap.chip, sizeof wifi_snap.chip, "%s", cyw43_chip_name());
        ksnprintf(wifi_snap.ssid, sizeof wifi_snap.ssid, "%s", cyw43_ssid());
        ksnprintf(wifi_snap.failure, sizeof wifi_snap.failure, "%s", cyw43_failure());
        memcpy(wifi_snap.mac, cyw43_mac(), 6);
    }
    wifi_snap.nbss = n;
    memcpy(wifi_snap.bss, b, sizeof(struct wifi_bss) * (size_t)n);
    mutex_unlock(&wifi_mutex);
}

static int load_fw(const char *name, uint8_t **data, size_t *len)
{
    char path[80];
    ksnprintf(path, sizeof path, "/boot/brcm/%s", name);
    void *buf;
    uint32_t n;
    int r = vfs_read_file(path, &buf, &n, 2 * 1024 * 1024);
    if (r)
        return r;
    *data = buf;
    *len = n;
    return 0;
}

static void wifi_delay(uint32_t us) { delay_us(us); }
static void wifi_lock(void) { mutex_lock(&wifi_mutex); }
static void wifi_unlock(void) { mutex_unlock(&wifi_mutex); }

static const struct cyw43_platform wifi_plat = {
    .now_us = timer_us,
    .delay_us = wifi_delay,
    .load = load_fw,
    .lock = wifi_lock,
    .unlock = wifi_unlock,
    .input = net_input,
};

static const char *wifi_fail_step;     /* where the last attempt stopped (the hardware report) */
static int wifi_fail_code;

static void wifi_start(void)
{
    struct sdio_bus *bus;
    set_note("starting the Wi-Fi chip");
    int r = 0;
    for (int attempt = 0; attempt < 3; attempt++) {
        if (attempt) {
            kprintf("wifi: trying again, more gently (attempt %d of 3)\n", attempt + 1);
            set_note("starting the Wi-Fi chip (trying again)");
        }
        r = sdio_host_init(&bus, attempt);
        if (r == E_NODEV)
            break;
        if (r) {
            kprintf("wifi: no SDIO card (%d) on attempt %d\n", r, attempt + 1);
            wifi_fail_step = "finding the chip on the SDIO bus";
            continue;
        }
        r = cyw43_init(bus, &wifi_plat);
        if (r == 0 || r == E_NOENT)
            break;
        wifi_fail_step = cyw43_step();
        kprintf("wifi: did not start (%d) while %s, attempt %d\n", r, cyw43_step(), attempt + 1);
    }
    wifi_fail_code = r;
    if (r == E_NODEV && !wifi_fail_step) {
        set_note("no Wi-Fi chip on this board");
        return;
    }
    if (r == E_NOENT) {
        set_note("no firmware: put brcm/ from scripts/fetch-firmware.sh on the card");
        return;
    }
    if (r) {
        char note[120];
        ksnprintf(note, sizeof note, "the Wi-Fi chip did not start (%d, %s)", r,
                  wifi_fail_step ? wifi_fail_step : "?");
        set_note(note);
        return;
    }
    wifi_up = true;
    set_note("");
    const char *ssid = settings_get("wifi.ssid", "");
    if (ssid[0]) {
        wifi_auto = true;
        cyw43_join(ssid, settings_get("wifi.password", ""));
    }
}

/* Requests from the desktop, and rejoining a network that dropped. */
static void wifi_service(void)
{
    mutex_lock(&wifi_mutex);
    int req = wifi_req;
    char ssid[33], pass[64];
    memcpy(ssid, req_ssid, sizeof ssid);
    memcpy(pass, req_pass, sizeof pass);
    wifi_req = REQ_NONE;
    memset(req_pass, 0, sizeof req_pass);
    mutex_unlock(&wifi_mutex);

    switch (req) {
    case REQ_SCAN:
        cyw43_scan_start();
        break;
    case REQ_JOIN:
        wifi_auto = true;
        wifi_retry = timer_us() + 30000000;
        cyw43_join(ssid, pass);
        break;
    case REQ_LEAVE:
        wifi_auto = false;
        cyw43_leave();
        break;
    }
    memset(pass, 0, sizeof pass);

    enum wifi_state s = cyw43_state();
    if (wifi_auto && (s == WIFI_IDLE || s == WIFI_FAILED) && timer_us() > wifi_retry) {
        wifi_retry = timer_us() + 30000000;
        const char *auto_ssid = settings_get("wifi.ssid", "");
        if (auto_ssid[0]) {
            kprintf("wifi: trying \"%s\" again\n", auto_ssid);
            cyw43_join(auto_ssid, settings_get("wifi.password", ""));
        }
    }
}

#ifdef NET_SERIAL
#include "tests/pretend/netserial.h"
#endif

static void net_thread(void *arg)
{
    (void)arg;
    net_platform.now_us = timer_us;
    net_platform.lock = lock;
    net_platform.unlock = unlock;
#ifdef NET_SERIAL
    for (ns_start();; net_poll()) {
        static uint64_t next;
        int n = ns_poll();
        net_status = net_ready() ? "connected" : "getting an address";
        if (timer_us() >= next)
            next = timer_us() + 200000, snapshot(false);
        if (!n)
            thread_sleep_ms(1);
    }
#endif
    if (board.soc != SOC_BCM2711) {
        kprintf("net: this board's Ethernet is on USB (Pi 3), which has no driver\n");
        net_status = "Ethernet is not supported on this board";
        set_note("Wi-Fi is not supported on this board");
        thread_exit();
    }
    struct netif *eth = genet_init();
    net_status = eth ? "no cable" : "Ethernet did not start";

    enum { USE_NONE, USE_ETH, USE_WIFI };
    int using = USE_NONE;
    bool applied = false, wifi_tried = false;
    uint64_t next_link = 0, next_snap = 0;
    for (;;) {
        uint64_t now = timer_us();
        if (!wifi_tried && storage.state != STORAGE_PROBING) {
            wifi_tried = true;              /* the card is read: firmware can be loaded */
            wifi_start();
            snapshot(false);

        }
        if (now >= next_link) {
            next_link = now + 500000;
            if (!applied && settings_get("net.ip", NULL)) {
                applied = true;
                apply_settings();
            }
            if (eth)
                genet_check_link(&link_now);
            bool wifi_ok = wifi_up && cyw43_state() == WIFI_CONNECTED;
            int want = eth && link_now.up ? USE_ETH : wifi_ok ? USE_WIFI : USE_NONE;
            if (want != using) {
                if (using != USE_NONE)
                    net_detach();
                if (want == USE_ETH)
                    net_attach(eth);
                else if (want == USE_WIFI)
                    net_attach(cyw43_netif());
                if (want != USE_NONE || using != USE_NONE)
                    kprintf("net: using %s\n", want == USE_ETH ? "Ethernet" : want == USE_WIFI ? "Wi-Fi" : "nothing");
                using = want;
            }
            if (eth)
                net_status = !link_now.up ? (using == USE_WIFI ? "no cable (using Wi-Fi)" : "no cable")
                           : net_ready() ? "connected" : "getting an address";
        }
        int n = eth ? genet_poll() : 0;
        if (wifi_up) {
            wifi_service();
            cyw43_poll();
        }
        net_poll();
        if (now >= next_snap) {
            next_snap = now + 200000;
            snapshot(using == USE_WIFI);
        }
        if (!n)
            thread_sleep_ms(2);
    }
}

void net_start(void)
{
    if (!thread_create("net", net_thread, NULL, -1))
        kprintf("net: cannot create thread\n");
}
