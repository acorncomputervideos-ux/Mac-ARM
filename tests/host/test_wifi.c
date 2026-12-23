/* Host test for the Wi-Fi driver (src/drivers/cyw43.c) and SHA-1/PBKDF2
 * (src/net/sha1.c), built with AddressSanitizer and UBSan:
 *
 *   test_wifi
 *
 * The driver runs against a simulated CYW43456 behind a fake SDIO bus:
 * CCCR and function-1 registers, a backplane with ChipCommon, an
 * enumeration ROM describing four cores, core wrappers, the Cortex-R4's
 * RAM banks, the SDIO core's interrupt and mailbox registers, and a
 * scripted "firmware" that answers BCDC control messages and sends
 * events: a scan with three networks, a WPA2 join (checking the key the
 * driver derived), a wrong password, an unknown network, data both ways.
 * The simulation encodes this project's reading of the interface, so
 * it checks the driver's consistency, not the real chip.
 *
 * Hash vectors come from Python's hashlib; the PBKDF2 one is also the
 * IEEE 802.11i example ("password", "IEEE"). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "cyw43.h"
#include "sha1.h"
#include "errors.h"
#include "net.h"
#include "wpa.h"
#include "rng.h"
#include "wpa_vectors.h"

void *kmalloc(size_t n) { return malloc(n); }
void kfree(void *p) { free(p); }
static bool quiet;
static char last_log[256];
static bool bad_chip;                           /* the chip reports another ID */                      /* the last line logged, quiet or not */
int kprintf(const char *fmt, ...)
{
    va_list ap; va_start(ap, fmt);
    vsnprintf(last_log, sizeof last_log, fmt, ap);
    va_end(ap);
    if (quiet) return 0;
    va_start(ap, fmt);
    printf("    | ");
    int r = vprintf(fmt, ap);
    va_end(ap);
    return r;
}
int ksnprintf(char *buf, size_t n, const char *fmt, ...)
{
    va_list ap; va_start(ap, fmt);
    int r = vsnprintf(buf, n, fmt, ap);
    va_end(ap);
    return r;
}

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static void hex(const uint8_t *p, size_t n, char *out) { for (size_t i = 0; i < n; i++) sprintf(out + 2 * i, "%02x", p[i]); }

/* ================= the simulated chip ================= */
#define RAM_BASE 0x198000u
#define RAM_SIZE (5 * 20 * 8192u)               /* 5 banks of 160 KiB */
#define EROM     0x18100000u
#define CC_BASE  0x18000000u
#define SD_BASE  0x18002000u
#define ARM_BASE 0x18003000u
#define D11_BASE 0x18001000u
#define WRAP(b)  ((b) + 0x100000u)

static struct {
    uint8_t cccr[0x300];
    uint8_t f1[0x20];
    uint32_t window;
    uint32_t erom[64];
    int nerom;
    uint32_t wrap_ioctl[4], wrap_reset[4];
    uint32_t cr4_bankidx;
    uint32_t sd_intstatus, sd_hostintmask, sd_tosbmb, sd_tosbmbdata, sd_tohostmbdata;
    uint32_t pmucontrol, chipctl_addr;
    uint8_t *ram;
    uint32_t vec0;
    bool running, f2_ready;
    uint8_t seq_expect;
    bool seen_tx;
    int bad_tx_seq, bad_hdr;
    /* frames from the chip */
    uint8_t *outq[256];
    size_t outlen[256];
    int oq_head, oq_tail;
    uint8_t *cur; size_t cur_len, cur_pos;
    uint8_t rx_seq;
    /* firmware state */
    uint8_t mac[6];
    uint8_t event_mask[18];
    int clm_chunks; bool clm_begin, clm_end;
    uint32_t wpa_auth, wsec, sup_wpa, up;
    uint8_t pmk[32]; bool have_pmk;
    char joined[33];
    bool no_sup, names_only_old;                /* no key exchange in this firmware; settings only by command */
    uint8_t wpaie[64]; size_t nwpaie;
    uint8_t keys[4][164]; int nkeys, authorized, m2_ok, m4_ok, g2_ok;
    bool txglom_off;
    int ctl_count;
    /* data frames from the host */
    uint8_t last_data[1600]; size_t last_data_len; int data_frames;
} chip;

static const uint8_t AP_MAC[6] = { 0x02, 0xAA, 0xBB, 0xCC, 0xDD, 0x01 };
static const char GOOD_SSID[] = "Ninefold Test";
static const char *good_pmk_hex = "f27542c8e132e9329ee8956404b153d9e4e712ae2af7ef5d4ee5f0d5c73f8ef0";

static void le32(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
static void le16(uint8_t *p, uint16_t v) { p[0] = v; p[1] = v >> 8; }
static void be32(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static void be16(uint8_t *p, uint16_t v) { p[0] = v >> 8; p[1] = v; }
static uint32_t rle32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

static void erom_build(void)
{
    int n = 0;
    struct { uint16_t id; uint8_t rev; uint32_t base; bool master; } c[] = {
        { 0x800, 58, CC_BASE, false }, { 0x812, 60, D11_BASE, true },
        { 0x829, 21, SD_BASE, true },  { 0x83E, 7, ARM_BASE, true },
    };
    /* a component with no ports first: must be skipped */
    chip.erom[n++] = 0x4BF << 20 | 0x123 << 8 | 1;
    chip.erom[n++] = 1;
    for (size_t i = 0; i < 4; i++) {
        chip.erom[n++] = 0x4BF << 20 | (uint32_t)c[i].id << 8 | 1;
        chip.erom[n++] = (uint32_t)c[i].rev << 24 | (c[i].master ? 0 : 1u) << 19 | (c[i].master ? 1u : 0) << 14 | 1;
        if (c[i].master)
            chip.erom[n++] = 0x0003;                                /* master port */
        chip.erom[n++] = c[i].base | 0 << 6 | 0 << 4 | 5;           /* slave, 4 KiB */
        chip.erom[n++] = 0x20000000 | 3 << 4 | 5;                   /* a big region, size descriptor follows */
        chip.erom[n++] = 0x00100000;
        chip.erom[n++] = WRAP(c[i].base) | (c[i].master ? 3u : 2u) << 6 | 5;
    }
    chip.erom[n++] = 0xF;
    chip.nerom = n;
}

static int core_index(uint32_t base)
{
    switch (base) {
    case CC_BASE: return 0; case D11_BASE: return 1; case SD_BASE: return 2; case ARM_BASE: return 3;
    }
    return -1;
}

static void fire(void) { chip.sd_intstatus |= 1u << 6; }      /* frame indication */

static void push_frame(int chan, const uint8_t *payload, size_t n)
{
    size_t len = 12 + n;
    uint8_t *f = calloc(1, len + 64);
    le16(f, (uint16_t)len); le16(f + 2, (uint16_t)~len);
    le32(f + 4, chip.rx_seq++ | (uint32_t)chan << 8 | 12u << 24);
    le32(f + 8, (uint32_t)(uint8_t)(chip.seq_expect + 8) << 8);
    memcpy(f + 12, payload, n);
    chip.outq[chip.oq_head] = f; chip.outlen[chip.oq_head] = len;
    chip.oq_head = (chip.oq_head + 1) % 256;
    fire();
}

static void push_event(uint32_t type, uint32_t status, uint32_t reason, uint16_t flags,
                       const uint8_t *data, size_t dlen)
{
    if (!(chip.event_mask[type / 8] & (1 << (type % 8))))
        return;
    size_t n = 4 + 14 + 10 + 48 + dlen;
    uint8_t *p = calloc(1, n);
    p[0] = 0x20;                                /* BCDC */
    uint8_t *e = p + 4;
    memcpy(e, chip.mac, 6); memcpy(e + 6, AP_MAC, 6); be16(e + 12, 0x886C);
    uint8_t *h = e + 14;
    be16(h, 0x8001); be16(h + 2, (uint16_t)(48 + dlen)); h[4] = 0; h[5] = 0x00; h[6] = 0x10; h[7] = 0x18; be16(h + 8, 1);
    uint8_t *m = h + 10;
    be16(m, 2); be16(m + 2, flags); be32(m + 4, type); be32(m + 8, status); be32(m + 12, reason);
    be32(m + 16, 0); be32(m + 20, (uint32_t)dlen); memcpy(m + 24, AP_MAC, 6);
    if (dlen) memcpy(m + 48, data, dlen);
    push_frame(1, p, n);
    free(p);
}

static size_t make_bss(uint8_t *b, const char *ssid, const uint8_t *bssid, int16_t rssi, int ch, int sec)
{
    memset(b, 0, 200);
    uint8_t ie[64]; size_t il = 0;
    if (sec == WIFI_WPA2 || sec == WIFI_WPA3) {
        static const uint8_t rsn_psk[] = { 48, 20, 1, 0, 0x00, 0x0F, 0xAC, 4, 1, 0, 0x00, 0x0F, 0xAC, 4,
                                           1, 0, 0x00, 0x0F, 0xAC, 2, 0, 0 };
        memcpy(ie, rsn_psk, sizeof rsn_psk); il = sizeof rsn_psk;
        if (sec == WIFI_WPA3) ie[19] = 8;
    } else if (sec == WIFI_WPA) {
        static const uint8_t wpa[] = { 221, 6, 0x00, 0x50, 0xF2, 1, 1, 0 };
        memcpy(ie, wpa, sizeof wpa); il = sizeof wpa;
    }
    size_t len = 128 + il;
    le32(b, 109); le32(b + 4, (uint32_t)len);
    memcpy(b + 8, bssid, 6);
    le16(b + 16, sec != WIFI_OPEN ? 0x0011 : 0x0001);
    b[18] = (uint8_t)strlen(ssid); memcpy(b + 19, ssid, strlen(ssid));
    le16(b + 72, 0x1000 | ch);
    le16(b + 78, (uint16_t)rssi);
    b[88] = (uint8_t)ch;
    le16(b + 116, 128); le32(b + 120, (uint32_t)il);
    memcpy(b + 128, ie, il);
    return len;
}

static void escan_partial(uint16_t sync, const char *ssid, int idx, int16_t rssi, int ch, int sec)
{
    uint8_t d[12 + 256];
    uint8_t bssid[6] = { 0x02, 0, 0, 0, 0, (uint8_t)idx };
    size_t l = make_bss(d + 12, ssid, bssid, rssi, ch, sec);
    le32(d, (uint32_t)(12 + l)); le32(d + 4, 109); le16(d + 8, sync); le16(d + 10, 1);
    push_event(69, 8, 0, 0, d, 12 + l);
}

/* An Ethernet frame from the network, 802.1X. */
static void push_eapol(const uint8_t *e, size_t n)
{
    uint8_t f[4 + 14 + 512] = { 0x20, 0, 0, 0 };
    memcpy(f + 4, chip.mac, 6); memcpy(f + 10, AP_MAC, 6); be16(f + 16, 0x888E);
    memcpy(f + 18, e, n);
    push_frame(2, f, 18 + n);
}

static bool withhold;                           /* the access point does not like message 2 */
static void ap_eapol(const uint8_t *f, size_t n)
{
    n -= 14; f += 14;
    if (n == sizeof sta_m2 && !memcmp(f, sta_m2, n)) { chip.m2_ok++; if (!withhold) push_eapol(ap_m3, sizeof ap_m3); }
    else if (n == sizeof sta_m4 && !memcmp(f, sta_m4, 9)) { if (!memcmp(f, sta_m4, n)) chip.m4_ok++; }
    else if (n == sizeof sta_g2 && !memcmp(f, sta_g2, n)) chip.g2_ok++;
}

static void fw_control(const uint8_t *msg, size_t n)
{
    chip.ctl_count++;
    uint32_t cmd = rle32(msg), len = rle32(msg + 4), flags = rle32(msg + 8);
    const uint8_t *buf = msg + 16;
    bool set = flags & 2;
    uint8_t resp[16 + 2048];
    memset(resp, 0, sizeof resp);
    size_t rlen = len;
    bool err = false;
    if (n < 16 + len) err = true;
    memcpy(resp + 16, buf, len < 2048 ? len : 2048);
    const char *name = (const char *)buf;
    const uint8_t *val = buf + strlen(name) + 1;
    if (cmd == 262 && !set) {
        if (!strcmp(name, "cur_etheraddr")) memcpy(resp + 16, chip.mac, 6);
        else if (!strcmp(name, "ver")) { memset(resp + 16, 0, len); strcpy((char *)resp + 16, "wl0: simulated 7.45.fake\n"); }
        else err = true;
    } else if (cmd == 263 && set) {
        uint32_t v = rle32(val);
        if (!strcmp(name, "bus:txglom")) chip.txglom_off = v == 0;
        else if (!strcmp(name, "event_msgs")) memcpy(chip.event_mask, val, 18);
        else if (!strcmp(name, "clmload")) {
            uint16_t f = (uint16_t)(val[0] | val[1] << 8);
            if (chip.clm_chunks == 0) chip.clm_begin = (f & 2) && (f >> 12) == 1;
            if (f & 4) chip.clm_end = true;
            chip.clm_chunks++;
        }
        else if (chip.names_only_old && (!strcmp(name, "wpa_auth") || !strcmp(name, "wsec") || !strcmp(name, "auth"))) err = true;
        else if (!strcmp(name, "wpa_auth")) chip.wpa_auth = v;
        else if (!strcmp(name, "wpaie")) { chip.nwpaie = len - 6; memcpy(chip.wpaie, val, len - 6); }
        else if (!strcmp(name, "wsec_key")) {
            if (len != 9 + 164 || chip.nkeys == 4) err = true; else memcpy(chip.keys[chip.nkeys++], val, 164);
        }
        else if (!strcmp(name, "sup_wpa") && chip.no_sup) err = true;
        else if (!strcmp(name, "auth")) { if (v != 0) err = true; }
        else if (!strcmp(name, "wsec")) chip.wsec = v;
        else if (!strcmp(name, "sup_wpa")) chip.sup_wpa = v;
        else if (!strcmp(name, "escan")) {
            uint16_t sync = (uint16_t)(val[6] | val[7] << 8);
            if (rle32(val) != 1 || val[4] != 1 || val[50] != 2) err = true;
            else {
                escan_partial(sync, GOOD_SSID, 1, -48, 6, WIFI_WPA2);
                escan_partial(sync, "Cafe", 2, -71, 11, WIFI_OPEN);
                escan_partial(sync, GOOD_SSID, 3, -80, 36, WIFI_WPA2);    /* weaker duplicate */
                escan_partial(sync, "", 4, -40, 1, WIFI_WPA2);            /* hidden */
                escan_partial(sync, "Old Router", 5, -60, 1, WIFI_WEP);
                uint8_t d[12] = {0}; le32(d, 12); le32(d + 4, 109); le16(d + 8, sync);
                push_event(69, 0, 0, 0, d, 12);
            }
        }
        else err = true;
    } else if (cmd == 2 || cmd == 86 || cmd == 20) {
        if (cmd == 2) chip.up = 1;
    } else if (cmd == 134 && set) { chip.wsec = rle32(buf);
    } else if (cmd == 165 && set) { chip.wpa_auth = rle32(buf);
    } else if (cmd == 22 && set) {
    } else if (cmd == 121 && set) { if (len == 6 && !memcmp(buf, AP_MAC, 6)) chip.authorized++; else err = true;
    } else if (cmd == 268 && set) {
        uint16_t kl = (uint16_t)(buf[0] | buf[1] << 8), fl = (uint16_t)(buf[2] | buf[3] << 8);
        if (kl != 32 || fl != 0 || len < 36) err = true;
        else { memcpy(chip.pmk, buf + 4, 32); chip.have_pmk = true; }
    } else if (cmd == 26 && set) {
        uint32_t sl = rle32(buf);
        char ssid[33] = {0};
        if (sl > 32) err = true; else memcpy(ssid, buf + 4, sl);
        if (!err) {
            if (!strcmp(ssid, GOOD_SSID)) {
                char h[65]; hex(chip.pmk, 32, h);
                push_event(0, 0, 0, 0, NULL, 0);                  /* SET_SSID ok */
                push_event(16, 0, 0, 1, NULL, 0);                 /* LINK up */
                if (chip.no_sup) {
                    strcpy(chip.joined, ssid);
                    push_eapol(ap_m1, sizeof ap_m1);
                } else if (chip.sup_wpa && chip.have_pmk && !strcmp(h, good_pmk_hex) &&
                    chip.wpa_auth == 0x80 && chip.wsec == 4) {
                    push_event(46, 6, 0, 0, NULL, 0);             /* keyed */
                    strcpy(chip.joined, ssid);
                } else {
                    push_event(6, 0, 15, 0, NULL, 0);             /* DEAUTH_IND: 4-way handshake timeout */
                    push_event(16, 0, 15, 0, NULL, 0);
                }
            } else if (!strcmp(ssid, "Cafe")) {
                push_event(0, 0, 0, 0, NULL, 0);
                if (chip.wpa_auth == 0 && chip.wsec == 0 && chip.sup_wpa == 0) {
                    push_event(16, 0, 0, 1, NULL, 0);
                    strcpy(chip.joined, ssid);
                }
            } else {
                push_event(0, 3, 0, 0, NULL, 0);                  /* no networks */
            }
        }
    } else if (cmd == 52) {
        chip.joined[0] = 0;
    } else if (cmd == 127) {
        le32(resp + 16, (uint32_t)-55);
    } else {
        err = true;
    }
    le32(resp, cmd); le32(resp + 4, (uint32_t)rlen);
    le32(resp + 8, (flags & 0xFFFF0000u) | (set ? 2 : 0) | (err ? 1 : 0));
    le32(resp + 12, err ? (uint32_t)-23 : 0);
    push_frame(0, resp, 16 + rlen);
}

static void f2_write(const uint8_t *f, size_t n)
{
    uint16_t len = (uint16_t)(f[0] | f[1] << 8), chk = (uint16_t)(f[2] | f[3] << 8);
    if ((uint16_t)(len ^ chk) != 0xFFFF || len > n || len < 12) { chip.bad_hdr++; return; }
    if (len > 512 ? n % 512 : n % 4) chip.bad_hdr++;
    uint32_t sw = rle32(f + 4);
    uint8_t seq = (uint8_t)sw;
    if (chip.seen_tx && seq != chip.seq_expect) chip.bad_tx_seq++;
    chip.seen_tx = true;
    chip.seq_expect = seq + 1;
    int chan = (sw >> 8) & 0xF, doff = sw >> 24;
    const uint8_t *p = f + doff;
    size_t pn = len - doff;
    if (chan == 0)
        fw_control(p, pn);
    else if (chan == 2 && pn >= 4 && p[0] == 0x20) {
        if (pn >= 18 && p[16] == 0x88 && p[17] == 0x8E) { ap_eapol(p + 4, pn - 4); return; }
        chip.data_frames++;
        chip.last_data_len = pn - 4;
        memcpy(chip.last_data, p + 4, pn - 4 < sizeof chip.last_data ? pn - 4 : sizeof chip.last_data);
    }
}

static size_t f2_read(uint8_t *buf, size_t n)
{
    memset(buf, 0, n);
    if (!chip.cur) {
        if (chip.oq_tail == chip.oq_head) return n;
        chip.cur = chip.outq[chip.oq_tail]; chip.cur_len = chip.outlen[chip.oq_tail]; chip.cur_pos = 0;
        chip.oq_tail = (chip.oq_tail + 1) % 256;
    }
    size_t k = chip.cur_len - chip.cur_pos < n ? chip.cur_len - chip.cur_pos : n;
    memcpy(buf, chip.cur + chip.cur_pos, k);
    chip.cur_pos += k;
    if (chip.cur_pos >= chip.cur_len) { free(chip.cur); chip.cur = NULL; }
    if (chip.oq_tail != chip.oq_head || chip.cur) fire();
    return n;
}

static uint32_t bp_read(uint32_t a)
{
    if (a >= RAM_BASE && a < RAM_BASE + RAM_SIZE) return rle32(chip.ram + (a - RAM_BASE));
    if (a == 0) return chip.vec0;
    if (a >= EROM && a < EROM + 4 * 64) return chip.erom[(a - EROM) / 4];
    if (a == CC_BASE) return (bad_chip ? 0x4339u : 0x4345u) | 9u << 16 | 1u << 28;
    if (a == CC_BASE + 0xFC) return EROM;
    if (a == CC_BASE + 0x600) return chip.pmucontrol;
    if (a == CC_BASE + 0x604) return 28;
    if (a == CC_BASE + 0x654) return chip.chipctl_addr == 3 ? 4 : 0;
    if (a == SD_BASE + 0x20) return chip.sd_intstatus;
    if (a == SD_BASE + 0x24) return chip.sd_hostintmask;
    if (a == SD_BASE + 0x4C) return chip.sd_tohostmbdata;
    if (a == ARM_BASE + 0x04) return 3 | 2 << 4;
    if (a == ARM_BASE + 0x40) return chip.cr4_bankidx;
    if (a == ARM_BASE + 0x44) return 19;            /* 20 blocks of 8 KiB */
    int ci = (a & 0x100000u) ? core_index(a & ~0xFFFu & ~0x100000u) : -1;
    if (ci >= 0) {
        if ((a & 0xFFF) == 0x408) return chip.wrap_ioctl[ci];
        if ((a & 0xFFF) == 0x800) return chip.wrap_reset[ci];
    }
    return 0;
}

static void bp_write(uint32_t a, uint32_t v)
{
    if (a >= RAM_BASE && a < RAM_BASE + RAM_SIZE) { le32(chip.ram + (a - RAM_BASE), v); return; }
    if (a == 0) { chip.vec0 = v; return; }
    if (a == CC_BASE + 0x600) { chip.pmucontrol = v; return; }
    if (a == CC_BASE + 0x650) { chip.chipctl_addr = v; return; }
    if (a == SD_BASE + 0x20) { chip.sd_intstatus &= ~v; return; }
    if (a == SD_BASE + 0x24) { chip.sd_hostintmask = v; return; }
    if (a == SD_BASE + 0x40) { chip.sd_tosbmb = v; return; }
    if (a == SD_BASE + 0x48) { chip.sd_tosbmbdata = v; return; }
    if (a == ARM_BASE + 0x40) { chip.cr4_bankidx = v; return; }
    int ci = (a & 0x100000u) ? core_index(a & ~0xFFFu & ~0x100000u) : -1;
    if (ci >= 0) {
        if ((a & 0xFFF) == 0x408) chip.wrap_ioctl[ci] = v;
        if ((a & 0xFFF) == 0x800) chip.wrap_reset[ci] = v & 1;
        /* The ARM leaves reset with its halt bit clear: the firmware runs
         * if a valid image and NVRAM are in RAM. */
        if (ci == 3 && !chip.wrap_reset[3] && !(chip.wrap_ioctl[3] & 0x20) && (chip.wrap_ioctl[3] & 1)) {
            uint32_t tok = rle32(chip.ram + RAM_SIZE - 4);
            uint32_t words = tok & 0xFFFF;
            bool nv_ok = (tok >> 16) == (~words & 0xFFFF) && words * 4 + 4 <= RAM_SIZE;
            bool fw_ok = !memcmp(chip.ram + 4, "SIMFW", 5) && chip.vec0 == rle32(chip.ram);
            if (nv_ok) {
                const char *nv = (const char *)chip.ram + RAM_SIZE - 4 - words * 4;
                bool found = false;
                for (size_t i = 0; i + 10 < words * 4; i++)
                    if (!memcmp(nv + i, "xtalfreq=37400", 14)) found = true;
                nv_ok = found;
            }
            chip.running = fw_ok && nv_ok;
        }
    }
}

static int sim_cmd52(struct sdio_bus *b, int fn, uint32_t addr, bool write, uint8_t in, uint8_t *out)
{
    (void)b;
    uint8_t v = 0;
    if (fn == 0) {
        if (addr >= sizeof chip.cccr) return E_IO;
        if (write) {
            chip.cccr[addr] = in;
            if (addr == 0x02) {
                chip.cccr[0x03] = in & 0x02;
                if ((in & 0x04) && chip.running && (chip.sd_tosbmbdata >> 16) == 4) {
                    chip.f2_ready = true;
                    chip.cccr[0x03] |= 0x04;
                }
            }
        }
        v = chip.cccr[addr];
    } else if (fn == 1) {
        if (addr < 0x10000 || addr > 0x1001F) return E_IO;
        uint32_t r = addr - 0x10000;
        if (write) {
            chip.f1[r] = in;
            if (addr >= 0x1000A && addr <= 0x1000C) {
                int sh = 8 * (int)(addr - 0x1000A + 1);
                chip.window = (chip.window & ~(0xFFu << sh)) | (uint32_t)in << sh;
            }
            if (addr == 0x1000E) {
                uint8_t c = in & 0x3F;
                if (in & (0x08 | 0x01)) c |= 0x40;
                if ((in & (0x10 | 0x02)) && chip.running) c |= 0xC0;
                chip.f1[r] = c;
            }
            if (addr == 0x1000D && (in & 1) && chip.cur) {   /* terminate the frame being read */
                free(chip.cur); chip.cur = NULL;
            }
        }
        v = chip.f1[r];
    } else return E_IO;
    if (out) *out = v;
    return 0;
}

static int sim_cmd53(struct sdio_bus *b, int fn, uint32_t addr, bool write, bool incr,
                     void *buf, size_t len, uint16_t blksz)
{
    (void)b; (void)blksz;
    if (len & 3) return E_INVAL;
    uint8_t *p = buf;
    if (fn == 1) {
        if (!incr || !(addr & 0x8000)) return E_IO;
        uint32_t a = chip.window | (addr & 0x7FFF);
        if ((addr & 0x7FFF) + len > 0x8000) return E_IO;            /* crossed the window */
        for (size_t i = 0; i < len; i += 4) {
            if (write) bp_write(a + (uint32_t)i, rle32(p + i));
            else le32(p + i, bp_read(a + (uint32_t)i));
        }
        return 0;
    }
    if (fn == 2) {
        if (!chip.f2_ready) return E_IO;
        if (write) { if (!incr) return E_IO; f2_write(p, len); }
        else { if (incr) return E_IO; f2_read(p, len); }
        return 0;
    }
    return E_IO;
}

static struct sdio_bus simbus = { sim_cmd52, sim_cmd53, NULL };

/* ================= platform ================= */
static uint64_t now;
static uint64_t now_us(void) { return now += 50; }
static void delay(uint32_t us) { now += us; }
static int nlock;
static void lock(void) { nlock++; }
static void unlock(void) { nlock--; }
static uint8_t last_in[1600]; static size_t last_in_len; static int inputs;
static void input(const void *f, size_t n) { memcpy(last_in, f, n < sizeof last_in ? n : sizeof last_in); last_in_len = n; inputs++; }
static bool have_clm = true, have_fw = true;

static const char nvram_text[] =
    "# a comment\n"
    "NVRAMRev=$Rev: 498373 $\r\n"
    "\n"
    "   sromrev=11\n"
    "boardflags=0x00480201\n"
    "xtalfreq=37400\n"
    "not a setting\n"
    "macaddr=b8:27:eb:74:f2:6c";

static int load(const char *name, uint8_t **data, size_t *len)
{
    if (strstr(name, ".bin")) {
        if (!have_fw || strcmp(name, "brcmfmac43456-sdio.bin")) return E_NOENT;
        size_t n = 300001;                          /* odd length on purpose */
        uint8_t *p = malloc(n);
        for (size_t i = 0; i < n; i++) p[i] = (uint8_t)(i * 7 + 3);
        le32(p, 0xEA00002E);                        /* "reset vector" */
        memcpy(p + 4, "SIMFW", 5);
        *data = p; *len = n;
        return 0;
    }
    if (strstr(name, ".txt")) {
        *data = malloc(sizeof nvram_text); memcpy(*data, nvram_text, sizeof nvram_text - 1);
        *len = sizeof nvram_text - 1;
        return 0;
    }
    if (strstr(name, ".clm_blob") && have_clm) {
        size_t n = 3000;
        *data = malloc(n); memset(*data, 0x5A, n); *len = n;
        return 0;
    }
    return E_NOENT;
}

static struct cyw43_platform plat = { now_us, delay, load, lock, unlock, input };

static void reset_chip(void)
{
    for (int i = chip.oq_tail; i != chip.oq_head; i = (i + 1) % 256) free(chip.outq[i]);
    free(chip.cur); free(chip.ram);
    memset(&chip, 0, sizeof chip);
    chip.ram = calloc(1, RAM_SIZE);
    memcpy(chip.mac, (uint8_t[]){ 0xDC, 0xA6, 0x32, 0x01, 0x02, 0x03 }, 6);
    chip.wrap_reset[3] = 0;                     /* the ARM was running */
    chip.wrap_ioctl[3] = 1;
    erom_build();
}

static void run(int n) { for (int i = 0; i < n; i++) cyw43_poll(); }

/* ================= tests ================= */
static void test_hashes(void)
{
    uint8_t d[32]; char h[65];
    sha1("abc", 3, d); hex(d, 20, h);
    CHECK(!strcmp(h, "a9993e364706816aba3e25717850c26c9cd0d89d"), "sha1(abc) = %s", h);
    char *a = malloc(1000); memset(a, 'a', 1000);
    sha1(a, 1000, d); hex(d, 20, h); free(a);
    CHECK(!strcmp(h, "291e9a6c66994949b57ba5e650361e98fc36b1ba"), "sha1(a*1000) = %s", h);
    const char *m = "The quick brown fox jumps over the lazy dog";
    hmac_sha1("key", 3, m, strlen(m), d); hex(d, 20, h);
    CHECK(!strcmp(h, "de7c9b85b8b78aa6bc8a7a36f70a90701c9db4d9"), "hmac = %s", h);
    CHECK(wpa_psk("password", (const uint8_t *)"IEEE", 4, d), "psk");
    hex(d, 32, h);
    CHECK(!strcmp(h, "f42c6fc52df0ebef9ebb4b90b38a5f902e83fe1b135a70e23aed762e9710a12e"), "802.11i vector: %s", h);
    CHECK(!wpa_psk("short", (const uint8_t *)"x", 1, d), "7 characters refused");
    CHECK(wpa_psk(good_pmk_hex, (const uint8_t *)"x", 1, d), "64 hex digits taken");
    hex(d, 32, h);
    CHECK(!strcmp(h, good_pmk_hex), "hex key: %s", h);
    printf("ok   SHA-1, HMAC-SHA1, PBKDF2 (WPA2 passphrase)\n");
}

static void test_nvram(void)
{
    uint8_t out[512];
    size_t n = cyw43_nvram_pack(nvram_text, sizeof nvram_text - 1, out, sizeof out);
    static const char want[] = "NVRAMRev=$Rev: 498373 $\0sromrev=11\0boardflags=0x00480201\0xtalfreq=37400\0"
                               "macaddr=b8:27:eb:74:f2:6c\0boardrev=0xff";
    size_t wl = sizeof want;                    /* with its final NUL */
    CHECK(n % 4 == 0 && n >= wl + 4, "length %zu", n);
    CHECK(!memcmp(out, want, wl), "packed text differs");
    uint32_t tok = rle32(out + n - 4), words = (uint32_t)(n - 4) / 4;
    CHECK((tok & 0xFFFF) == words && (tok >> 16) == (~words & 0xFFFF), "token %08x for %u words", tok, words);
    for (size_t i = wl; i < n - 4; i++) CHECK(out[i] == 0, "padding at %zu", i);
    CHECK(cyw43_nvram_pack(nvram_text, sizeof nvram_text - 1, out, 20) == 0, "too small");
    printf("ok   NVRAM packing (comments, CR, blank lines, boardrev default, length token)\n");
}

static void test_bringup(void)
{
    reset_chip();
    int r = cyw43_init(&simbus, &plat);
    CHECK(r == 0, "init: %d", r);
    CHECK(chip.running, "firmware not started (image, vector or NVRAM wrong)");
    CHECK(chip.f2_ready, "function 2 not enabled");
    CHECK(chip.cccr[0x110] == 64 && chip.cccr[0x210] == 0 && chip.cccr[0x211] == 2, "block sizes");
    CHECK(!strcmp(cyw43_chip_name(), "CYW43456 rev 9"), "chip name %s", cyw43_chip_name());
    CHECK(!memcmp(cyw43_mac(), chip.mac, 6), "MAC");
    CHECK(!strcmp(cyw43_fw_version(), "wl0: simulated 7.45.fake"), "version '%s'", cyw43_fw_version());
    CHECK(chip.up == 1, "not up");
    CHECK(chip.txglom_off, "txglom left on");
    CHECK(chip.clm_chunks == 3 && chip.clm_begin && chip.clm_end, "CLM: %d chunks", chip.clm_chunks);
    CHECK(chip.event_mask[69 / 8] & (1 << (69 % 8)), "escan events not enabled");
    CHECK(chip.sd_hostintmask == 0x200000F0, "host interrupt mask %x", chip.sd_hostintmask);
    CHECK(chip.bad_tx_seq == 0 && chip.bad_hdr == 0, "framing: %d bad seq, %d bad headers", chip.bad_tx_seq, chip.bad_hdr);
    CHECK(chip.wrap_ioctl[1] & 0x4, "802.11 core not held with PHY clock");
    CHECK((chip.pmucontrol >> 13 & 3) == 2, "PMU resource reload");
    CHECK(cyw43_state() == WIFI_IDLE, "state %d", cyw43_state());
    CHECK(cyw43_netif() && !strcmp(cyw43_netif()->name, "wl0"), "netif");
    CHECK(nlock == 0, "lock balance");
    printf("ok   bring-up: cores from the ROM, firmware + NVRAM + CLM, function 2, %d control messages\n", chip.ctl_count);
}

static void test_scan(void)
{
    CHECK(cyw43_scan_start() == 0, "scan");
    run(10);
    CHECK(!cyw43_scanning(), "scan not finished");
    struct wifi_bss b[8];
    int n = cyw43_scan_results(b, 8);
    CHECK(n == 3, "%d networks", n);
    if (n == 3) {
        CHECK(!strcmp(b[0].ssid, GOOD_SSID) && b[0].rssi == -48 && b[0].channel == 6 && b[0].security == WIFI_WPA2,
              "first: %s %d ch%d sec%d", b[0].ssid, b[0].rssi, b[0].channel, b[0].security);
        CHECK(!strcmp(b[1].ssid, "Old Router") && b[1].security == WIFI_WEP, "second %s", b[1].ssid);
        CHECK(!strcmp(b[2].ssid, "Cafe") && b[2].security == WIFI_OPEN && b[2].channel == 11, "third %s", b[2].ssid);
    }
    printf("ok   scan: duplicates merged, hidden skipped, security from the IEs, strongest first\n");
}

static void test_join(void)
{
    /* wrong password */
    CHECK(cyw43_join(GOOD_SSID, "wrong password") == 0, "join");
    run(5);
    CHECK(cyw43_state() == WIFI_FAILED, "wrong password: state %d", cyw43_state());
    CHECK(strstr(cyw43_failure(), "password") != NULL, "failure '%s'", cyw43_failure());

    /* unknown network */
    CHECK(cyw43_join("Nowhere", "whatever123") == 0, "join");
    run(5);
    CHECK(cyw43_state() == WIFI_FAILED && !strcmp(cyw43_failure(), "network not found"), "unknown: %s", cyw43_failure());

    /* WEP, short password */
    CHECK(cyw43_join("Old Router", "12345678") != 0 && strstr(cyw43_failure(), "WEP"), "WEP");
    CHECK(cyw43_join(GOOD_SSID, "short") != 0 && strstr(cyw43_failure(), "8 to 63"), "short password");

    /* the right one */
    CHECK(cyw43_join(GOOD_SSID, "correct horse battery") == 0, "join");
    run(5);
    CHECK(cyw43_state() == WIFI_CONNECTED, "state %d (%s)", cyw43_state(), cyw43_failure());
    CHECK(!strcmp(chip.joined, GOOD_SSID), "chip joined '%s'", chip.joined);
    CHECK(cyw43_netif()->link_up(cyw43_netif()), "link");
    now += 6000000;
    run(2);
    CHECK(cyw43_rssi() == -55, "rssi %d", cyw43_rssi());
    printf("ok   join: WPA2 key derived and accepted; wrong password, unknown network, WEP and short passwords reported\n");

    /* data: host to network and back */
    struct netif *nif = cyw43_netif();
    uint8_t frame[100];
    memset(frame, 0x11, sizeof frame);
    memcpy(frame, AP_MAC, 6); memcpy(frame + 6, chip.mac, 6); frame[12] = 0x08; frame[13] = 0x00;
    CHECK(nif->transmit(nif, frame, sizeof frame) == 0, "transmit");
    CHECK(chip.data_frames == 0, "sent before poll");
    run(1);
    CHECK(chip.data_frames == 1 && chip.last_data_len == sizeof frame && !memcmp(chip.last_data, frame, sizeof frame), "data out");
    uint8_t big[1514];
    for (size_t i = 0; i < sizeof big; i++) big[i] = (uint8_t)i;
    memcpy(big, AP_MAC, 6);
    CHECK(nif->transmit(nif, big, sizeof big) == 0, "transmit big");
    run(1);
    CHECK(chip.data_frames == 2 && chip.last_data_len == sizeof big && !memcmp(chip.last_data, big, sizeof big), "big data out");
    uint8_t in[4 + 1514];
    memset(in, 0, 4); in[0] = 0x20; in[3] = 1;          /* one word of extra offset */
    memcpy(in + 4 + 4, big, sizeof big - 4);
    push_frame(2, in, sizeof in);
    run(1);
    CHECK(inputs == 1 && last_in_len == sizeof big - 4 && !memcmp(last_in, big, sizeof big - 4), "data in (%zu)", last_in_len);
    for (int i = 0; i < 40; i++) nif->transmit(nif, frame, sizeof frame);
    run(20);
    CHECK(chip.bad_tx_seq == 0 && chip.bad_hdr == 0, "framing: %d bad seq, %d bad headers", chip.bad_tx_seq, chip.bad_hdr);
    printf("ok   data: frames out (small and block-sized), in (with offset), queue overflow, %d sent\n", chip.data_frames);

    /* the network drops us */
    push_event(12, 0, 8, 0, NULL, 0);
    run(2);
    CHECK(cyw43_state() == WIFI_IDLE, "after disassoc: %d", cyw43_state());

    /* open network */
    CHECK(cyw43_join("Cafe", "") == 0, "join open");
    run(5);
    CHECK(cyw43_state() == WIFI_CONNECTED && !strcmp(chip.joined, "Cafe"), "open: %d", cyw43_state());
    cyw43_leave();
    run(2);
    CHECK(cyw43_state() == WIFI_IDLE && chip.joined[0] == 0, "leave");
    printf("ok   disconnect by the network, open network, leave\n");
}

/* What the tests count on: "random" that is always the same. */
bool rng_bytes(void *out, size_t n)
{
    for (size_t i = 0; i < n; i++) ((uint8_t *)out)[i] = (uint8_t)(i * 5 + 1);
    return true;
}

static void test_host_keys(void)
{
    uint8_t o[64]; char h[129];
    static const uint8_t k0b[20] = { 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11 };
    wpa_prf(k0b, 20, "prefix", (const uint8_t *)"Hi There", 8, o, 64); hex(o, 64, h);
    CHECK(!strcmp(h, "bcd4c650b30b9684951829e0d75f9d54b862175ed9f00606e17d8da35402ffee"
                     "75df78c3d31e0f889f012120c0862beb67753e7439ae242edb8373698356cf5a"), "802.11i PRF: %s", h);
    static const uint8_t kek[16] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
    static const uint8_t wr[24] = { 0x1F, 0xA6, 0x8B, 0x0A, 0x81, 0x12, 0xB4, 0x47, 0xAE, 0xF3, 0x4B, 0xD8, 0xFB, 0x5A, 0x7B, 0x82,
                                    0x9D, 0x3E, 0x86, 0x23, 0x71, 0xD2, 0xCF, 0xE5 };
    CHECK(wpa_unwrap(kek, wr, 24, o), "RFC 3394 unwrap"); hex(o, 16, h);
    CHECK(!strcmp(h, "00112233445566778899aabbccddeeff"), "RFC 3394: %s", h);
    uint8_t bad[24]; memcpy(bad, wr, 24); bad[9] ^= 1;
    CHECK(!wpa_unwrap(kek, bad, 24, o), "damaged data taken");

    for (int old = 0; old < 2; old++) {
        reset_chip();
        chip.no_sup = true;
        chip.names_only_old = old;
        quiet = true;
        CHECK(cyw43_init(&simbus, &plat) == 0, "init");
        CHECK(cyw43_scan_start() == 0, "scan");             /* still going when the join comes */
        CHECK(cyw43_join(GOOD_SSID, "correct horse battery") == 0, "join: %s", cyw43_failure());
        CHECK(!cyw43_scanning(), "joined in the middle of a scan");
        run(5);
        quiet = false;
        CHECK(cyw43_state() == WIFI_CONNECTED, "state %d (%s)", cyw43_state(), cyw43_failure());
        CHECK(chip.wpa_auth == 0x80 && chip.wsec == 4, "auth %x wsec %x", chip.wpa_auth, chip.wsec);
        CHECK(chip.nwpaie == 22 && !memcmp(chip.wpaie, sta_m2 + 99, 22), "RSN element: %zu bytes", chip.nwpaie);
        CHECK(chip.m2_ok == 1 && chip.m4_ok == 1 && chip.authorized == 1, "m2 %d m4 %d auth %d", chip.m2_ok, chip.m4_ok, chip.authorized);
        CHECK(chip.nkeys == 2, "%d keys", chip.nkeys);
        const uint8_t *p = chip.keys[0], *g = chip.keys[1];
        CHECK(rle32(p) == 0 && rle32(p + 4) == 16 && !memcmp(p + 8, want_tk, 16) && rle32(p + 112) == 4 && rle32(p + 116) == 0 &&
              !memcmp(p + 156, AP_MAC, 6), "pairwise key");
        CHECK(rle32(g) == 1 && rle32(g + 4) == 16 && !memcmp(g + 8, want_g1, 16) && rle32(g + 112) == 4 && rle32(g + 116) == 2 &&
              rle32(g + 132) == 1 && g[144] == 7 && !g[156], "group key");
    }
    /* message 3 again (our answer was lost): answered, but no key is set again */
    quiet = true;
    push_eapol(ap_m3_again, sizeof ap_m3_again); run(3);
    CHECK(chip.nkeys == 2 && cyw43_state() == WIFI_CONNECTED, "message 3 again: %d keys", chip.nkeys);
    push_eapol(ap_m3, sizeof ap_m3); run(3);                /* an old one, replayed */
    CHECK(chip.nkeys == 2 && chip.m4_ok == 1, "replay answered");
    push_eapol(ap_group, sizeof ap_group); run(3);
    CHECK(chip.nkeys == 3 && chip.g2_ok == 1 && !memcmp(chip.keys[2] + 8, want_g2, 16) && chip.keys[2][0] == 2, "new group key");
    for (size_t n = 0; n < sizeof ap_group; n += 7) push_eapol(ap_group, n), run(1);        /* cut short */
    uint8_t junk[300];
    for (int i = 0; i < 3000; i++) {
        size_t n = (size_t)(rand() % 300);
        memcpy(junk, i & 1 ? ap_m1 : ap_group, sizeof ap_m1);
        for (size_t k = i & 2 ? 5 : 97; k < n; k++) junk[k] = (uint8_t)rand();
        push_eapol(junk, n); run(1);
    }
    CHECK(cyw43_state() == WIFI_CONNECTED, "junk");
    /* a wrong password: message 2 is not believed */
    withhold = true;
    reset_chip(); chip.no_sup = true;
    cyw43_init(&simbus, &plat);
    cyw43_join(GOOD_SSID, "correct horse battery"); run(5);
    CHECK(cyw43_state() == WIFI_JOINING, "state %d", cyw43_state());
    push_event(6, 0, 15, 0, NULL, 0); run(3);
    quiet = false;
    CHECK(cyw43_state() == WIFI_FAILED && strstr(cyw43_failure(), "password"), "failure '%s'", cyw43_failure());
    withhold = false;
    printf("ok   key exchange done by Ninefold: both handshakes, lost answers, replays, junk, a wrong password\n");
}

static void test_missing_firmware(void)
{
    reset_chip();
    have_fw = false;
    quiet = true;
    int r = cyw43_init(&simbus, &plat);
    quiet = false;
    CHECK(r == E_NOENT && cyw43_state() == WIFI_DOWN && !cyw43_netif(), "no firmware: %d", r);
    CHECK(cyw43_scan_start() == E_NODEV && cyw43_join("x", "") == E_NODEV, "calls when down");
    have_fw = true;
    reset_chip();
    have_clm = false;
    quiet = true;
    r = cyw43_init(&simbus, &plat);
    quiet = false;
    CHECK(r == 0 && chip.clm_chunks == 0, "no CLM: %d", r);
    have_clm = true;
    reset_chip();
    bad_chip = true;
    quiet = true;
    r = cyw43_init(&simbus, &plat);
    quiet = false;
    bad_chip = false;
    CHECK(r == E_NODEV && cyw43_state() == WIFI_DOWN, "wrong chip: %d", r);
    CHECK(strstr(last_log, "wifi: failed") && strstr(last_log, "functions enabled")
          && strstr(last_log, "chip 4339"), "failure log: %s", last_log);
    printf("ok   missing firmware reported; missing CLM tolerated; a failed start logs the chip's state\n");
    printf("    | %s", last_log);
}

static uint32_t rng = 12345;
static uint32_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }

static void test_fuzz(void)
{
    quiet = true;
    reset_chip();
    CHECK(cyw43_init(&simbus, &plat) == 0, "init");
    cyw43_scan_start();
    for (int i = 0; i < 3000; i++) {
        uint8_t p[700];
        size_t n = rnd() % sizeof p;
        for (size_t k = 0; k < n; k++) p[k] = (uint8_t)rnd();
        if (n > 4 + 24 && (rnd() & 1)) {        /* make it look like an event */
            p[3] = 0; be16(p + 4 + 12, 0x886C); p[4 + 19] = 0; p[4 + 20] = 0x10; p[4 + 21] = 0x18;
            be16(p + 4 + 22, 1);
            if (n > 4 + 24 + 8) be32(p + 4 + 24 + 4, (rnd() & 1) ? 69 : rnd() % 80);
            if (n > 4 + 24 + 12 && (rnd() & 1)) be32(p + 4 + 24 + 8, 8);
        }
        push_frame(1 + (int)(rnd() % 3), p, n);
        if (rnd() % 7 == 0) {                   /* a corrupted header */
            uint8_t *f = chip.outq[(chip.oq_head + 255) % 256];
            f[rnd() % 12] ^= (uint8_t)(1 + rnd() % 255);
        }
        cyw43_poll();
    }
    run(50);
    quiet = false;
    CHECK(nlock == 0, "lock balance");
    printf("ok   fuzz: 3000 random and corrupted frames from the chip\n");
}

int main(void)
{
    test_hashes();
    test_nvram();
    test_bringup();
    test_scan();
    test_join();
    test_host_keys();
    test_missing_firmware();
    test_fuzz();
    reset_chip();
    free(chip.ram);
    if (fails) { printf("%d FAILED\n", fails); return 1; }
    printf("all Wi-Fi tests passed\n");
    return 0;
}
