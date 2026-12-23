#pragma once
/*
 * Driver for the Wi-Fi chips of the Raspberry Pi 4 (CYW43455) and
 * Pi 400 (CYW43456), over SDIO (src/drivers/cyw43.c).
 *
 * The chip runs its own firmware (Broadcom/Cypress/Infineon binaries,
 * downloaded by scripts/fetch-firmware.sh, never part of this
 * repository). The driver loads it, then speaks the firmware's host
 * protocol: SDPCM framing on the bus, BCDC control messages ("ioctls"
 * and named "iovars"), asynchronous events, and Ethernet frames. The
 * firmware does the 802.11 work itself, the WPA2 key exchange too when
 * it can; when it can't, src/net/wpa.c does that.
 *
 * Single-threaded: everything but cyw43_netif()'s transmit must be
 * called from one thread (the kernel's net thread). Transmit only
 * queues; cyw43_poll() sends.
 *
 * On a Pi 400 the chip starts and finds networks (0.993); joining one is
 * still to be confirmed. The host test runs it against a simulated chip
 * (tests/host/test_wifi.c).
 */
#include "types.h"
#include "sdio.h"

struct netif;

struct cyw43_platform {
    uint64_t (*now_us)(void);
    void (*delay_us)(uint32_t us);
    /* Read a firmware file (e.g. "brcmfmac43456-sdio.bin") into a new
     * kmalloc'd buffer. 0 or an E_ code. */
    int (*load)(const char *name, uint8_t **data, size_t *len);
    void (*lock)(void);             /* guards the transmit queue */
    void (*unlock)(void);
    /* Received Ethernet frames (the stack's net_input). */
    void (*input)(const void *frame, size_t len);
};

enum wifi_security { WIFI_OPEN, WIFI_WEP, WIFI_WPA, WIFI_WPA2, WIFI_WPA3 };

struct wifi_bss {
    char ssid[33];
    uint8_t bssid[6];
    int16_t rssi;                   /* dBm */
    uint8_t channel;
    uint8_t security;               /* enum wifi_security */
    uint8_t group;                  /* WPA2: the group cipher (4 AES, 2 TKIP) */
};

enum wifi_state {
    WIFI_DOWN,                      /* no chip, or it did not start */
    WIFI_IDLE,                      /* up, not joined */
    WIFI_JOINING,
    WIFI_CONNECTED,
    WIFI_FAILED,                    /* the last join failed: cyw43_failure() */
};

#define WIFI_MAX_BSS 32

int cyw43_init(struct sdio_bus *bus, const struct cyw43_platform *p);
const char *cyw43_step(void);                   /* where cyw43_init got to (or failed) */
void cyw43_poll(void);                          /* receive, events, send queued */
const char *cyw43_chip_name(void);              /* "CYW43456 rev 9" */
const char *cyw43_fw_version(void);
const uint8_t *cyw43_mac(void);

int cyw43_scan_start(void);
bool cyw43_scanning(void);
int cyw43_scan_results(struct wifi_bss *out, int max);  /* strongest first */

/* Join a network: an empty password for an open one. Returns at once;
 * watch cyw43_state(). */
int cyw43_join(const char *ssid, const char *password);
void cyw43_leave(void);
enum wifi_state cyw43_state(void);
const char *cyw43_failure(void);
int cyw43_rssi(void);                           /* of the joined network */
const char *cyw43_ssid(void);

struct netif *cyw43_netif(void);

/* Exposed for the host test: parse firmware NVRAM text into the form
 * the chip takes (NUL-separated, padded, with the length token).
 * Returns the length written, or 0 if `cap` is too small. */
size_t cyw43_nvram_pack(const char *text, size_t len, uint8_t *out, size_t cap);
