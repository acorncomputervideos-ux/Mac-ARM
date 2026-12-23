/*
 * Wi-Fi: the CYW43455 (Raspberry Pi 4) and CYW43456 (Pi 400) over SDIO.
 *
 * A clean-room driver. The register addresses, bit values, structure
 * layouts and start-up order below are hardware and firmware-interface
 * facts, taken from reading Linux's brcmfmac driver (drivers/net/
 * wireless/broadcom/brcm80211, ISC licence) and the Raspberry Pi device
 * trees; no code was copied. The chip's firmware, NVRAM and CLM files
 * are Broadcom/Cypress binaries fetched by scripts/fetch-firmware.sh.
 *
 *  1. Bus: function 1 reaches the chip's internal "backplane" through a
 *     32 KiB window; function 2 carries frames.
 *  2. Chip: read the chip id, walk the enumeration ROM for the cores
 *     (ChipCommon, SDIO device, ARM Cortex-R4, 802.11), hold the ARM in
 *     reset, copy the firmware to its RAM and the NVRAM to the end of it,
 *     write the reset vector and let the ARM run.
 *  3. Protocol: SDPCM frames (a 4-byte length/check word, an 8-byte
 *     header with sequence number, channel and credit) carry BCDC
 *     control messages (channel 0), events (1) and Ethernet frames (2).
 *  4. Wi-Fi: scans ("escan"), joins with the firmware's own WPA2
 *     supplicant ("sup_wpa"; the key is PBKDF2 of the passphrase).
 *
 * NOT TESTED ON HARDWARE. tests/host/test_wifi.c runs it against a
 * simulated chip, which checks the protocol as understood here, not the
 * real chip.
 */
#include "cyw43.h"
#include "errors.h"
#include "heap.h"
#include "kprintf.h"
#include "net.h"
#include "sha1.h"
#include "wpa.h"

/* ---- function 1 registers (SBSDIO_*) -------------------------------- */
#define F1_WATERMARK        0x10008
#define F1_DEVICE_CTL       0x10009
#define  DEVCTL_F2WM_ENAB   0x10
#define F1_SBADDRLOW        0x1000A
#define F1_FRAMECTRL        0x1000D
#define  FRAMECTRL_RF_TERM  0x01
#define F1_CHIPCLKCSR       0x1000E
#define  CLK_FORCE_ALP      0x01
#define  CLK_FORCE_HT       0x02
#define  CLK_ALP_AVAIL_REQ  0x08
#define  CLK_HT_AVAIL_REQ   0x10
#define  CLK_FORCE_HW_OFF   0x20
#define  CLK_ALP_AVAIL      0x40
#define  CLK_HT_AVAIL       0x80
#define F1_SDIOPULLUP       0x1000F
#define F1_RFRAMEBCLO       0x1001B
#define F1_RFRAMEBCHI       0x1001C
#define F1_MESBUSYCTRL      0x1001D
#define F1_WAKEUPCTRL       0x1001E
#define F1_SLEEPCSR         0x1001F

#define SB_ADDR_MASK        0x7FFF
#define SB_ACCESS_4B        0x8000
#define SB_WINDOW_MASK      0xFFFF8000u

/* Broadcom CCCR extensions */
#define CCCR_BRCM_CARDCAP   0xF0
#define CCCR_BRCM_CARDCTRL  0xF1
#define  CARDCTRL_WLANRESET 0x02

#define F1_BLKSZ            64
#define F2_BLKSZ            512

/* ---- backplane ------------------------------------------------------ */
#define ENUM_BASE           0x18000000u     /* ChipCommon */
#define CC_CHIPID           0x000
#define CC_CAPS             0x004
#define CC_CAPS_EXT         0x0AC
#define CC_CAP_PMU          0x10000000u
#define CC_CAP_EXT_AOB      0x00000040u     /* a separate PMU core ("always on bus") */
#define CC_EROMPTR          0x0FC
#define CC_PMUCONTROL       0x600
#define CC_PMUCAPS          0x604
#define CC_CHIPCTL_ADDR     0x650
#define CC_CHIPCTL_DATA     0x654

#define WRAP_IOCTL          0x408
#define  IOCTL_CLK          0x0001
#define  IOCTL_FGC          0x0002
#define  IOCTL_CPUHALT      0x0020          /* ARM Cortex-R4 */
#define  IOCTL_PHYCLOCKEN   0x0004          /* 802.11 core */
#define  IOCTL_PHYRESET     0x0008
#define WRAP_RESET_CTL      0x800
#define  RESET_CTL_RESET    0x0001

#define CORE_CHIPCOMMON     0x800
#define CORE_80211          0x812
#define CORE_PMU            0x827
#define CORE_SDIO_DEV       0x829
#define CORE_ARM_CR4        0x83E

#define CR4_CAP             0x04
#define CR4_BANKIDX         0x40
#define CR4_BANKINFO        0x44

/* SDIO device core registers */
#define SD_INTSTATUS        0x20
#define SD_HOSTINTMASK      0x24
#define SD_TOSBMAILBOX      0x40
#define SD_TOSBMAILBOXDATA  0x48
#define SD_TOHOSTMAILBOXDATA 0x4C
#define  I_HMB_SW_MASK      0x000000F0u
#define  I_HMB_FC_CHANGE    (1u << 5)
#define  I_HMB_FRAME_IND    (1u << 6)
#define  I_HMB_HOST_INT     (1u << 7)
#define  I_CHIPACTIVE       (1u << 29)
#define  SMB_INT_ACK        (1u << 1)
#define  HMB_DATA_FWHALT    0x0010
#define SDPCM_PROT_VERSION  4

/* EROM descriptors */
#define DESC_TYPE_MASK      0x0F
#define DESC_VALID          0x01
#define DESC_COMPONENT      0x01
#define DESC_MASTER_PORT    0x03
#define DESC_ADDRESS        0x05
#define DESC_ADDRSIZE_GT32  0x08
#define DESC_EOT            0x0F

/* ---- SDPCM / BCDC --------------------------------------------------- */
#define SDPCM_HDRLEN        12
#define CHAN_CONTROL        0
#define CHAN_EVENT          1
#define CHAN_DATA           2
#define CHAN_GLOM           3
#define FIRSTREAD           64

#define BCDC_DCMD_ERROR     0x01
#define BCDC_DCMD_SET       0x02
#define BCDC_PROTO_VER      2

#define C_UP                2
#define C_SET_INFRA         20
#define C_SET_AUTH          22
#define C_SET_SSID          26
#define C_DISASSOC          52
#define C_SCB_AUTHORIZE     121
#define C_SET_WSEC          134
#define C_SET_WPA_AUTH      165
#define C_SET_PM            86
#define C_GET_RSSI          127
#define C_GET_VAR           262
#define C_SET_VAR           263
#define C_SET_WSEC_PMK      268

#define E_SET_SSID          0
#define E_DEAUTH            5
#define E_DEAUTH_IND        6
#define E_DISASSOC          11
#define E_DISASSOC_IND      12
#define E_LINK              16
#define E_PSK_SUP           46
#define E_ESCAN_RESULT      69
#define EVENT_MASK_LEN      18
#define STATUS_SUCCESS      0
#define STATUS_NO_NETWORKS  3
#define STATUS_PARTIAL      8
#define FWSUP_COMPLETED     6
#define FWSUP_TIMEOUT       7

#define AES_ENABLED         0x0004
#define TKIP_ENABLED        0x0002
#define WPA_AUTH_PSK        0x0004
#define WPA2_AUTH_PSK       0x0080

#define ETHERTYPE_BRCM      0x886C

/* ---- state ---------------------------------------------------------- */
struct core { uint16_t id; uint8_t rev; uint32_t base, wrap; };

static const struct cyw43_platform *plat;
static struct sdio_bus *bus;
static struct core cores[24];
static int ncores;
static uint32_t sbwad = ~0u;
static uint16_t chip_id;
static uint8_t chip_rev, pmu_rev;
static uint32_t ram_base, ram_size;
static char chip_name[24], fw_ver[64];
static uint8_t mac[6];
static uint8_t tx_seq = 255, tx_max;
static uint16_t reqid;
static enum wifi_state state = WIFI_DOWN;
static const char *failure = "";
static bool chip_dead;
static int fw_err;                              /* the firmware's own number for the last refusal */
static char why_buf[80];

/* the key exchange, when this chip's firmware leaves it to us */
static struct wpa_sup sup;
static bool host_keys;
static uint8_t eapol_in[4][14 + 512];
static uint16_t eapol_n[4];
static unsigned eapol_head, eapol_tail;

static uint8_t rxbuf[16384] __attribute__((aligned(8)));
static uint8_t txbuf[2048 + 512] __attribute__((aligned(8)));
static uint8_t bounce[2048 + 64] __attribute__((aligned(8)));

/* the control message being waited for */
static uint8_t ctl_resp[2048 + 16];
static size_t ctl_len;
static bool ctl_ready;

/* scan */
static struct wifi_bss bss[WIFI_MAX_BSS];
static int nbss;
static bool scanning;
static uint64_t scan_deadline;
static uint16_t scan_sync = 0x4E46;

/* join */
static char join_ssid[33];
static bool link_up, keyed, secured;
static uint64_t join_deadline, next_rssi;
static int rssi_now;

/* transmit queue, filled by any thread */
#define TXQ 32
static struct { uint16_t len; uint8_t data[1536]; } txq[TXQ];
static unsigned txq_head, txq_tail;
static uint32_t tx_dropped;

static struct netif wifi_if;

static inline uint16_t get16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static inline uint32_t get32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static inline uint16_t get16be(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }
static inline uint32_t get32be(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static inline void put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static inline void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

/* ---- bus access ----------------------------------------------------- */
static int f0_rb(uint32_t reg, uint8_t *v) { return bus->cmd52(bus, 0, reg, false, 0, v); }
static int f0_wb(uint32_t reg, uint8_t v) { return bus->cmd52(bus, 0, reg, true, v, NULL); }
static int f1_rb(uint32_t reg, uint8_t *v) { return bus->cmd52(bus, 1, reg, false, 0, v); }
static int f1_wb(uint32_t reg, uint8_t v) { return bus->cmd52(bus, 1, reg, true, v, NULL); }

static int set_window(uint32_t addr)
{
    uint32_t bar = addr & SB_WINDOW_MASK;
    if (bar == sbwad)
        return 0;
    for (int i = 0; i < 3; i++) {
        int r = f1_wb(F1_SBADDRLOW + i, (uint8_t)(bar >> (8 * (i + 1))));
        if (r) {
            sbwad = ~0u;
            return r;
        }
    }
    sbwad = bar;
    return 0;
}

static int bp_read32(uint32_t addr, uint32_t *v)
{
    int r = set_window(addr);
    if (r)
        return r;
    r = bus->cmd53(bus, 1, (addr & SB_ADDR_MASK) | SB_ACCESS_4B, false, true, bounce, 4, F1_BLKSZ);
    *v = get32(bounce);
    return r;
}

static int bp_write32(uint32_t addr, uint32_t v)
{
    int r = set_window(addr);
    if (r)
        return r;
    put32(bounce, v);
    return bus->cmd53(bus, 1, (addr & SB_ADDR_MASK) | SB_ACCESS_4B, true, true, bounce, 4, F1_BLKSZ);
}

static uint32_t rd32(uint32_t addr)
{
    uint32_t v = 0;
    bp_read32(addr, &v);
    return v;
}

/* Copy to or from chip memory, in pieces that stay inside one window. */
static int bp_rw(bool write, uint32_t addr, uint8_t *data, size_t len)
{
    while (len) {
        uint32_t off = addr & SB_ADDR_MASK;
        size_t n = MIN(len, (size_t)2048);
        n = MIN(n, (size_t)(0x8000 - off));
        size_t padded = (n + 3) & ~(size_t)3;
        int r = set_window(addr);
        if (r)
            return r;
        if (write) {
            memset(bounce, 0, padded);
            memcpy(bounce, data, n);
        }
        r = bus->cmd53(bus, 1, off | SB_ACCESS_4B, write, true, bounce, padded, F1_BLKSZ);
        if (r)
            return r;
        if (!write)
            memcpy(data, bounce, n);
        addr += (uint32_t)n; data += n; len -= n;
    }
    return 0;
}

static void sleep_us(uint32_t us) { plat->delay_us(us); }

/* ---- cores ---------------------------------------------------------- */
static struct core *find_core(uint16_t id)
{
    for (int i = 0; i < ncores; i++)
        if (cores[i].id == id)
            return &cores[i];
    return NULL;
}

static uint32_t erom_next(uint32_t *a) { uint32_t v = rd32(*a); *a += 4; return v; }

/* The register and wrapper addresses of the component whose descriptors
 * start at *a: the first 4 KiB/8 KiB slave region and the first wrapper. */
static bool erom_regions(uint32_t *a, uint32_t *base, uint32_t *wrap)
{
    *base = *wrap = 0;
    uint32_t v = erom_next(a);
    int wraptype;
    if ((v & DESC_TYPE_MASK) == DESC_MASTER_PORT)
        wraptype = 3;                           /* master wrapper */
    else if ((v & DESC_TYPE_MASK & ~DESC_ADDRSIZE_GT32) == DESC_ADDRESS) {
        *a -= 4;
        wraptype = 2;                           /* slave wrapper */
    } else {
        *a -= 4;
        return false;
    }
    for (int guard = 0; guard < 64 && (!*base || !*wrap); guard++) {
        do {
            v = erom_next(a);
            if ((v & DESC_TYPE_MASK) == DESC_EOT) {
                *a -= 4;
                return false;
            }
        } while ((v & DESC_TYPE_MASK & ~DESC_ADDRSIZE_GT32) != DESC_ADDRESS &&
                 (v & DESC_TYPE_MASK) != DESC_COMPONENT);
        if ((v & DESC_TYPE_MASK) == DESC_COMPONENT) {
            *a -= 4;                            /* the next component */
            return true;
        }
        if (v & DESC_ADDRSIZE_GT32)
            erom_next(a);                       /* upper address word */
        int sztype = (v >> 4) & 3;
        if (sztype == 3) {                      /* a size descriptor follows */
            uint32_t sz = erom_next(a);
            if (sz & DESC_ADDRSIZE_GT32)
                erom_next(a);
        }
        if (sztype != 0 && sztype != 1)         /* only 4 KiB and 8 KiB */
            continue;
        int stype = (v >> 6) & 3;
        if (!*base && stype == 0)
            *base = v & 0xFFFFF000u;
        if (!*wrap && stype == wraptype)
            *wrap = v & 0xFFFFF000u;
    }
    return true;
}

static int erom_scan(void)
{
    uint32_t a = rd32(ENUM_BASE + CC_EROMPTR);
    ncores = 0;
    for (int guard = 0; guard < 512; guard++) {
        uint32_t v = erom_next(&a);
        uint32_t type = v & DESC_TYPE_MASK;
        if (type == DESC_EOT)
            break;
        if (!(v & DESC_VALID) || type != DESC_COMPONENT)
            continue;
        uint16_t id = (uint16_t)((v >> 8) & 0xFFF);
        uint32_t v2 = erom_next(&a);
        if ((v2 & DESC_TYPE_MASK) != DESC_COMPONENT)
            return E_IO;
        int nmw = (v2 >> 14) & 0x1F, nsw = (v2 >> 19) & 0x1F;
        uint8_t rev = (uint8_t)(v2 >> 24);
        if (nmw + nsw == 0 && id != CORE_PMU)
            continue;
        uint32_t base, wrap;
        if (!erom_regions(&a, &base, &wrap))
            continue;
        if (ncores < (int)ARRAY_SIZE(cores))
            cores[ncores++] = (struct core){ id, rev, base, wrap };
    }
    return ncores ? 0 : E_IO;
}

static void core_disable(struct core *c, uint32_t prereset, uint32_t reset)
{
    if (!(rd32(c->wrap + WRAP_RESET_CTL) & RESET_CTL_RESET)) {
        bp_write32(c->wrap + WRAP_IOCTL, prereset | IOCTL_FGC | IOCTL_CLK);
        rd32(c->wrap + WRAP_IOCTL);
        bp_write32(c->wrap + WRAP_RESET_CTL, RESET_CTL_RESET);
        sleep_us(20);
        for (int i = 0; i < 300 && rd32(c->wrap + WRAP_RESET_CTL) != RESET_CTL_RESET; i++)
            sleep_us(1);
    }
    bp_write32(c->wrap + WRAP_IOCTL, reset | IOCTL_FGC | IOCTL_CLK);
    rd32(c->wrap + WRAP_IOCTL);
}

static void core_reset(struct core *c, uint32_t prereset, uint32_t reset, uint32_t postreset)
{
    core_disable(c, prereset, reset);
    for (int i = 0; i < 50 && (rd32(c->wrap + WRAP_RESET_CTL) & RESET_CTL_RESET); i++) {
        bp_write32(c->wrap + WRAP_RESET_CTL, 0);
        sleep_us(50);
    }
    bp_write32(c->wrap + WRAP_IOCTL, postreset | IOCTL_CLK);
    rd32(c->wrap + WRAP_IOCTL);
}

static bool wait_clk(uint8_t bits, uint32_t us)
{
    uint64_t end = plat->now_us() + us;
    for (;;) {
        uint8_t v = 0;
        if (f1_rb(F1_CHIPCLKCSR, &v) == 0 && (v & bits) == bits)
            return true;
        if (plat->now_us() > end)
            return false;
        sleep_us(100);
    }
}

static bool wait_ready(uint8_t fnbit, uint32_t us)
{
    uint64_t end = plat->now_us() + us;
    for (;;) {
        uint8_t v = 0;
        if (f0_rb(SDIO_CCCR_IORX, &v) == 0 && (v & fnbit))
            return true;
        if (plat->now_us() > end)
            return false;
        sleep_us(1000);
    }
}

static int set_blksz(int fn, uint16_t sz)
{
    uint32_t reg = fn ? SDIO_FBR_BLKSIZE(fn) : SDIO_CCCR_BLKSIZE;
    int r = f0_wb(reg, (uint8_t)sz);
    return r ? r : f0_wb(reg + 1, (uint8_t)(sz >> 8));
}

/* ---- NVRAM ---------------------------------------------------------- */
size_t cyw43_nvram_pack(const char *text, size_t len, uint8_t *out, size_t cap)
{
    size_t o = 0;
    bool boardrev = false;
    size_t i = 0;
    while (i < len) {
        size_t s = i;
        while (i < len && text[i] != '\n')
            i++;
        size_t e = i;
        i++;                                    /* past the newline */
        while (s < e && (text[s] == ' ' || text[s] == '\t'))
            s++;
        while (e > s && (text[e - 1] == '\r' || text[e - 1] == ' ' || text[e - 1] == '\t'))
            e--;
        if (s == e || text[s] == '#')
            continue;
        bool has_eq = false;
        for (size_t k = s; k < e; k++)
            if (text[k] == '=') { has_eq = true; break; }
        if (!has_eq)
            continue;
        if (e - s >= 9 && !memcmp(text + s, "boardrev=", 9))
            boardrev = true;
        if (o + (e - s) + 1 > cap)
            return 0;
        memcpy(out + o, text + s, e - s);
        o += e - s;
        out[o++] = 0;
    }
    if (!boardrev) {
        static const char def[] = "boardrev=0xff";
        if (o + sizeof def > cap)
            return 0;
        memcpy(out + o, def, sizeof def);
        o += sizeof def;
    }
    size_t padded = (o + 1 + 3) & ~(size_t)3;   /* at least one more NUL */
    if (padded + 4 > cap)
        return 0;
    while (o < padded)
        out[o++] = 0;
    uint32_t words = (uint32_t)(padded / 4);
    put32(out + o, (~words << 16) | (words & 0xFFFF));
    return o + 4;
}

/* ---- SDPCM ---------------------------------------------------------- */
static bool credit_ok(void)
{
    uint8_t d = (uint8_t)(tx_max - tx_seq);
    return d != 0 && !(d & 0x80);
}

static int send_frame(int chan, const void *payload, size_t n)
{
    size_t len = SDPCM_HDRLEN + n;
    if (len > sizeof txbuf - F2_BLKSZ)
        return E_INVAL;
    put16(txbuf, (uint16_t)len);
    put16(txbuf + 2, (uint16_t)~len);
    put32(txbuf + 4, tx_seq | (uint32_t)chan << 8 | (uint32_t)SDPCM_HDRLEN << 24);
    put32(txbuf + 8, 0);
    memcpy(txbuf + SDPCM_HDRLEN, payload, n);
    size_t padded = len > F2_BLKSZ ? (len + F2_BLKSZ - 1) / F2_BLKSZ * F2_BLKSZ : (len + 3) & ~(size_t)3;
    memset(txbuf + len, 0, padded - len);
    int r = bus->cmd53(bus, 2, SB_ACCESS_4B, true, true, txbuf, padded, F2_BLKSZ);
    if (r == 0)
        tx_seq++;
    return r;
}

static void rx_abort(void)
{
    f0_wb(SDIO_CCCR_ABORT, 2);                  /* abort function 2 */
    f1_wb(F1_FRAMECTRL, FRAMECTRL_RF_TERM);
    for (int i = 0; i < 16; i++) {
        uint8_t hi = 0, lo = 0;
        f1_rb(F1_RFRAMEBCHI, &hi);
        f1_rb(F1_RFRAMEBCLO, &lo);
        if (!hi && !lo)
            break;
    }
}

static void handle_event(const uint8_t *p, size_t n);

/* Ethernet frame from the firmware: an event, or data for the stack. */
static void handle_ether(const uint8_t *p, size_t n, bool data_chan)
{
    if (n >= 14 + 10 + 48 && get16be(p + 12) == ETHERTYPE_BRCM &&
        p[19] == 0x00 && p[20] == 0x10 && p[21] == 0x18 && get16be(p + 22) == 1) {
        handle_event(p + 24, n - 24);
        return;
    }
    if (n >= 14 && get16be(p + 12) == ETHERTYPE_EAPOL) {        /* for later: this may be inside a control message */
        if (secured && n <= sizeof eapol_in[0] && eapol_head - eapol_tail < 4) {
            memcpy(eapol_in[eapol_head % 4], p, n);
            eapol_n[eapol_head++ % 4] = (uint16_t)n;
        }
        return;
    }
    if (data_chan && n >= 14 && plat->input)
        plat->input(p, n);
}

/* Read one frame. 1: handled one; 0: none waiting; <0: error. */
static int read_frame(void)
{
    int r = bus->cmd53(bus, 2, SB_ACCESS_4B, false, false, rxbuf, FIRSTREAD, F2_BLKSZ);
    if (r)
        return r;
    uint16_t len = get16(rxbuf), chk = get16(rxbuf + 2);
    if (!(len | chk))
        return 0;
    if ((uint16_t)(len ^ chk) != 0xFFFF || len < SDPCM_HDRLEN || len > sizeof rxbuf) {
        rx_abort();
        return E_IO;
    }
    if (len > FIRSTREAD) {
        size_t rest = ((size_t)len - FIRSTREAD + 3) & ~(size_t)3;
        r = bus->cmd53(bus, 2, SB_ACCESS_4B, false, false, rxbuf + FIRSTREAD, rest, F2_BLKSZ);
        if (r) {
            rx_abort();
            return r;
        }
    }
    uint32_t sw = get32(rxbuf + 4), sw2 = get32(rxbuf + 8);
    int chan = (sw >> 8) & 0xF;
    uint8_t doff = (uint8_t)(sw >> 24);
    uint8_t window = (uint8_t)(sw2 >> 8);
    if ((uint8_t)(window - tx_seq) > 0x40)
        window = (uint8_t)(tx_seq + 2);         /* not believable */
    tx_max = window;
    if (doff < SDPCM_HDRLEN || doff > len)
        return 1;
    const uint8_t *pl = rxbuf + doff;
    size_t pn = len - doff;
    switch (chan) {
    case CHAN_CONTROL:
        if (pn >= 16 && pn <= sizeof ctl_resp) {
            memcpy(ctl_resp, pl, pn);
            ctl_len = pn;
            ctl_ready = true;
        }
        break;
    case CHAN_EVENT:
    case CHAN_DATA:
        if (pn >= 4) {
            size_t skip = 4 + (size_t)pl[3] * 4;
            if (skip <= pn)
                handle_ether(pl + skip, pn - skip, chan == CHAN_DATA);
        }
        break;
    case CHAN_GLOM:
        kprintf("wifi: unexpected glommed frame (dropped)\n");
        break;
    }
    return 1;
}

/* Interrupt status, mailbox, then frames. */
static void service(void)
{
    struct core *sd = find_core(CORE_SDIO_DEV);
    if (!sd)
        return;
    uint32_t st = 0;
    if (bp_read32(sd->base + SD_INTSTATUS, &st))
        return;
    st &= I_HMB_SW_MASK | I_CHIPACTIVE;
    if (st)
        bp_write32(sd->base + SD_INTSTATUS, st);
    if (st & I_HMB_HOST_INT) {
        uint32_t d = 0;
        bp_read32(sd->base + SD_TOHOSTMAILBOXDATA, &d);
        bp_write32(sd->base + SD_TOSBMAILBOX, SMB_INT_ACK);
        if ((d & HMB_DATA_FWHALT) && !chip_dead) {
            chip_dead = true;
            kprintf("wifi: the chip's firmware stopped\n");
            state = WIFI_FAILED;
            failure = "the Wi-Fi chip's firmware stopped";
        }
    }
    if (st & I_HMB_FRAME_IND)
        for (int i = 0; i < 64; i++)
            if (read_frame() <= 0)
                break;
}

/* ---- control messages ----------------------------------------------- */
static uint8_t ctl_out[16 + 2048];

static int dcmd(uint32_t cmd, bool set, void *buf, size_t len, size_t *got)
{
    if (len > sizeof ctl_out - 16 || chip_dead)
        return E_INVAL;
    uint16_t id = ++reqid;
    fw_err = 0;
    put32(ctl_out, cmd);
    put32(ctl_out + 4, (uint32_t)len);
    put32(ctl_out + 8, (uint32_t)id << 16 | (set ? BCDC_DCMD_SET : 0));
    put32(ctl_out + 12, 0);
    if (buf)
        memcpy(ctl_out + 16, buf, len);
    else
        memset(ctl_out + 16, 0, len);
    uint64_t end = plat->now_us() + 1000000;
    while (!credit_ok()) {
        if (plat->now_us() > end)
            return E_TIMEOUT;
        service();
        if (!credit_ok())
            sleep_us(1000);
    }
    ctl_ready = false;
    int r = send_frame(CHAN_CONTROL, ctl_out, 16 + len);
    if (r)
        return r;
    end = plat->now_us() + 2500000;
    for (;;) {
        service();
        if (ctl_ready) {
            ctl_ready = false;
            uint32_t flags = get32(ctl_resp + 8);
            if ((flags >> 16) == id) {
                if (flags & BCDC_DCMD_ERROR) {
                    fw_err = (int)get32(ctl_resp + 12);
                    return E_IO;
                }
                size_t n = MIN(len, ctl_len - 16);
                if (!set && buf)
                    memcpy(buf, ctl_resp + 16, n);
                if (got)
                    *got = n;
                return 0;
            }
        }
        if (plat->now_us() > end)
            return E_TIMEOUT;
        sleep_us(500);
    }
}

static int ioctl_set_int(uint32_t cmd, uint32_t v)
{
    uint8_t b[4];
    put32(b, v);
    return dcmd(cmd, true, b, 4, NULL);
}

static int iovar_set(const char *name, const void *data, size_t n)
{
    static uint8_t b[2048];
    size_t nl = strlen(name) + 1;
    if (nl + n > sizeof b)
        return E_INVAL;
    memcpy(b, name, nl);
    memcpy(b + nl, data, n);
    return dcmd(C_SET_VAR, true, b, nl + n, NULL);
}

static int iovar_set_int(const char *name, uint32_t v)
{
    uint8_t b[4];
    put32(b, v);
    return iovar_set(name, b, 4);
}

static int iovar_get(const char *name, void *out, size_t n)
{
    static uint8_t b[512];
    size_t nl = strlen(name) + 1;
    size_t len = MAX(nl, n);
    if (len > sizeof b)
        return E_INVAL;
    memset(b, 0, len);
    memcpy(b, name, nl);
    int r = dcmd(C_GET_VAR, false, b, len, NULL);
    if (r == 0)
        memcpy(out, b, n);
    return r;
}

/* ---- events --------------------------------------------------------- */
static void add_bss(const uint8_t *b, size_t n)
{
    if (n < 128)
        return;
    struct wifi_bss x;
    memset(&x, 0, sizeof x);
    uint8_t sl = b[18];
    if (sl == 0 || sl > 32)
        return;                                 /* hidden network */
    memcpy(x.ssid, b + 19, sl);
    memcpy(x.bssid, b + 8, 6);
    x.rssi = (int16_t)get16(b + 78);
    x.channel = b[88] ? b[88] : (uint8_t)(get16(b + 72) & 0xFF);
    uint16_t cap = get16(b + 16);
    uint16_t ie_off = get16(b + 116);
    uint32_t ie_len = get32(b + 120);
    bool rsn = false, wpa = false, psk = false, sae = false;
    if (ie_off >= 128 && ie_off <= n && ie_len <= n - ie_off) {
        const uint8_t *ie = b + ie_off, *end = ie + ie_len;
        while (ie + 2 <= end && ie + 2 + ie[1] <= end) {
            const uint8_t *d = ie + 2;
            uint8_t l = ie[1];
            if (ie[0] == 48 && l >= 8) {        /* RSN */
                rsn = true;
                x.group = d[5];
                size_t o = 2 + 4;
                if (o + 2 <= l) {
                    o += 2 + 4 * (size_t)get16(d + o);
                    if (o + 2 <= l) {
                        uint16_t na = get16(d + o);
                        o += 2;
                        for (int k = 0; k < na && o + 4 <= l; k++, o += 4)
                            if (d[o] == 0x00 && d[o + 1] == 0x0F && d[o + 2] == 0xAC) {
                                if (d[o + 3] == 2 || d[o + 3] == 6) psk = true;
                                if (d[o + 3] == 8) sae = true;
                            }
                    }
                }
            } else if (ie[0] == 221 && l >= 4 && d[0] == 0x00 && d[1] == 0x50 && d[2] == 0xF2 && d[3] == 1) {
                wpa = true;
            }
            ie += 2 + l;
        }
    }
    x.security = rsn ? (psk || !sae ? WIFI_WPA2 : WIFI_WPA3) : wpa ? WIFI_WPA :
                 (cap & 0x0010) ? WIFI_WEP : WIFI_OPEN;
    for (int i = 0; i < nbss; i++)
        if (!strcmp(bss[i].ssid, x.ssid)) {
            if (x.rssi > bss[i].rssi)
                bss[i] = x;
            return;
        }
    if (nbss < WIFI_MAX_BSS) {
        bss[nbss++] = x;
        return;
    }
    int weakest = 0;
    for (int i = 1; i < nbss; i++)
        if (bss[i].rssi < bss[weakest].rssi)
            weakest = i;
    if (x.rssi > bss[weakest].rssi)
        bss[weakest] = x;
}

static void join_failed(const char *why)
{
    state = WIFI_FAILED;
    failure = why;
    kprintf("wifi: could not join \"%s\": %s\n", join_ssid, why);
}

static void handle_event(const uint8_t *m, size_t n)
{
    if (n < 48)
        return;
    uint16_t flags = get16be(m + 2);
    uint32_t type = get32be(m + 4), status = get32be(m + 8), reason = get32be(m + 12);
    uint32_t dlen = get32be(m + 20);
    const uint8_t *data = m + 48;
    if (dlen > n - 48)
        dlen = (uint32_t)(n - 48);

    switch (type) {
    case E_ESCAN_RESULT:
        if (!scanning)
            break;
        if (status == STATUS_PARTIAL && dlen >= 12) {
            uint16_t count = get16(data + 10);
            const uint8_t *b = data + 12;
            size_t left = dlen - 12;
            for (int i = 0; i < count && left >= 8; i++) {
                uint32_t l = get32(b + 4);
                if (l < 8 || l > left)
                    break;
                add_bss(b, l);
                b += l; left -= l;
            }
        } else if (status != STATUS_PARTIAL) {
            scanning = false;
            kprintf("wifi: scan done, %d networks\n", nbss);
        }
        break;
    case E_SET_SSID:
        if (state == WIFI_JOINING && status != STATUS_SUCCESS)
            join_failed(status == STATUS_NO_NETWORKS ? "network not found" : "the network did not accept the connection");
        break;
    case E_LINK:
        if (flags & 1) {
            link_up = true;
            if (state == WIFI_JOINING && (!secured || keyed)) {
                state = WIFI_CONNECTED;
                kprintf("wifi: joined \"%s\"\n", join_ssid);
            }
        } else {
            link_up = false;
            if (state == WIFI_CONNECTED) {
                state = WIFI_IDLE;
                failure = "the network went away";
                kprintf("wifi: link lost (reason %u)\n", (unsigned)reason);
            } else if (state == WIFI_JOINING && reason) {
                join_failed("the network did not accept the connection");
            }
        }
        break;
    case E_PSK_SUP:
        if (status == FWSUP_COMPLETED) {
            keyed = true;
            if (state == WIFI_JOINING && link_up) {
                state = WIFI_CONNECTED;
                kprintf("wifi: joined \"%s\" (WPA keys set)\n", join_ssid);
            }
        } else if (status == FWSUP_TIMEOUT && state == WIFI_JOINING) {
            join_failed("no answer to the key exchange: is the password right?");
        }
        break;
    case E_DEAUTH:
    case E_DEAUTH_IND:
    case E_DISASSOC:
    case E_DISASSOC_IND:
        kprintf("wifi: %s (reason %u)\n", type == E_DEAUTH || type == E_DISASSOC ? "we left" : "the network let us go", (unsigned)reason);
        if (state == WIFI_JOINING && !link_up && (type == E_DEAUTH || type == E_DISASSOC))
            break;                              /* the last network's, late */
        if (state == WIFI_JOINING) {
            if (secured && (reason == 15 || reason == 14 || reason == 2 || (sup.m1 && !sup.m3)))
                join_failed("the network refused: is the password right?");
            else {
                ksnprintf(why_buf, sizeof why_buf, "the network refused (its reason: %u)", (unsigned)reason);
                join_failed(why_buf);
            }
        }
        else if (state == WIFI_CONNECTED) {
            state = WIFI_IDLE;
            failure = "disconnected by the network";
            link_up = false;
        }
        break;
    }
}

/* ---- the netif ------------------------------------------------------ */
static int wifi_transmit(struct netif *nif, const void *frame, size_t len)
{
    (void)nif;
    if (len > sizeof txq[0].data || state != WIFI_CONNECTED)
        return E_INVAL;
    plat->lock();
    unsigned next = (txq_head + 1) % TXQ;
    if (next == txq_tail) {
        tx_dropped++;
        plat->unlock();
        return E_AGAIN;
    }
    memcpy(txq[txq_head].data, frame, len);
    txq[txq_head].len = (uint16_t)len;
    txq_head = next;
    plat->unlock();
    return 0;
}

static bool wifi_link_up(struct netif *nif)
{
    (void)nif;
    return state == WIFI_CONNECTED;
}

/* Data keeps two credits back, so control messages are never starved. */
static bool data_credit_ok(void)
{
    uint8_t d = (uint8_t)(tx_max - tx_seq);
    return d > 2 && !(d & 0x80);
}

static void drain_tx(void)
{
    static uint8_t frame[4 + 1536];
    if (state != WIFI_CONNECTED) {              /* nowhere to send them */
        plat->lock();
        txq_tail = txq_head;
        plat->unlock();
        return;
    }
    while (data_credit_ok()) {
        plat->lock();
        if (txq_tail == txq_head) {
            plat->unlock();
            return;
        }
        size_t n = txq[txq_tail].len;
        memcpy(frame + 4, txq[txq_tail].data, n);
        txq_tail = (txq_tail + 1) % TXQ;
        plat->unlock();
        frame[0] = BCDC_PROTO_VER << 4;
        frame[1] = 0;                           /* priority */
        frame[2] = 0;                           /* interface 0 */
        frame[3] = 0;                           /* no extra offset */
        send_frame(CHAN_DATA, frame, 4 + n);
    }
}

/* ---- the key exchange ----------------------------------------------- */
/* 'wsec_key': index, length, 32 bytes of key, 72 unused, algorithm (2
 * TKIP, 4 AES-CCM), flags (2: the primary, group, key), 12 unused, a
 * receive counter given?, 4 unused, the counter (high 32, low 16), 8
 * unused, the peer's address. */
static int set_key(const uint8_t *key, size_t n, int index, const uint8_t *peer, const uint8_t *rsc)
{
    uint8_t k[164];
    memset(k, 0, sizeof k);
    put32(k, (uint32_t)index);
    put32(k + 4, (uint32_t)n);
    memcpy(k + 8, key, n);
    if (n == 32) {                              /* TKIP: the firmware has the two MIC keys the other way round */
        memcpy(k + 8 + 16, key + 24, 8);
        memcpy(k + 8 + 24, key + 16, 8);
    }
    put32(k + 112, n == 32 ? 2 : 4);
    if (rsc) {
        put32(k + 132, 1);
        put32(k + 140, get32(rsc + 2));
        put16(k + 144, get16(rsc));
    }
    if (peer)
        memcpy(k + 156, peer, 6);
    else
        put32(k + 116, 2);
    int r = iovar_set("wsec_key", k, sizeof k);
    memset(k, 0, sizeof k);
    return r;
}

static void key_exchange(void)
{
    static uint8_t in[14 + 512], out[4 + 14 + 160];
    while (eapol_tail != eapol_head) {
        size_t n = eapol_n[eapol_tail % 4], rn;
        memcpy(in, eapol_in[eapol_tail++ % 4], n);
        if (state != WIFI_JOINING && state != WIFI_CONNECTED)
            continue;
        int was1 = sup.m1, was3 = sup.m3;
        int what = wpa_input(&sup, in + 14, n - 14, in + 6, out + 18, &rn);
        if (sup.m1 != was1 || sup.m3 != was3 || !what)
            kprintf("wifi: key exchange: %s\n", sup.m3 != was3 ? "message 3, the password is right" : sup.m1 != was1 ? "message 1"
                                               : "a message we cannot use");
        if (!what)
            continue;
        out[0] = BCDC_PROTO_VER << 4;
        out[1] = out[2] = out[3] = 0;
        memcpy(out + 4, in + 6, 6);
        memcpy(out + 10, mac, 6);
        out[16] = ETHERTYPE_EAPOL >> 8;
        out[17] = ETHERTYPE_EAPOL & 0xFF;
        uint64_t end = plat->now_us() + 500000;
        while (!credit_ok() && plat->now_us() < end) {
            service();
            sleep_us(500);
        }
        int r = send_frame(CHAN_DATA, out, 18 + rn);
        if (r)
            kprintf("wifi: key exchange: the answer was not sent (%d)\n", r);
        if (what & WPA_SET_PAIR) {
            sleep_us(20000);                    /* the answer goes out before the key takes effect */
            if ((r = set_key(sup.tk, 16, 0, sup.ap, NULL))) {
                ksnprintf(why_buf, sizeof why_buf, "the chip refused the session key (error %d)", fw_err ? fw_err : r);
                join_failed(why_buf);
                continue;
            }
        }
        if ((what & WPA_SET_GROUP) && (r = set_key(sup.gtk, sup.gtk_len, sup.gtk_id, NULL, sup.gtk_rsc)))
            kprintf("wifi: the chip refused the group key (error %d)\n", fw_err ? fw_err : r);
        if (what & WPA_OPEN) {
            if ((r = dcmd(C_SCB_AUTHORIZE, true, sup.ap, 6, NULL)))
                kprintf("wifi: authorizing the access point: error %d\n", fw_err ? fw_err : r);
            if (state == WIFI_JOINING) {
                keyed = link_up = true;
                state = WIFI_CONNECTED;
                kprintf("wifi: joined \"%s\" (WPA2 keys set by Ninefold)\n", join_ssid);
            }
        }
    }
}

/* ---- start-up ------------------------------------------------------- */
static int load_firmware(const char *base)
{
    char name[48];
    uint8_t *code = NULL, *nvtext = NULL;
    size_t code_len = 0, nv_len = 0;
    ksnprintf(name, sizeof name, "%s.bin", base);
    int r = plat->load(name, &code, &code_len);
    if (r) {
        kprintf("wifi: no %s (run scripts/fetch-firmware.sh)\n", name);
        return r;
    }
    ksnprintf(name, sizeof name, "%s.txt", base);
    r = plat->load(name, &nvtext, &nv_len);
    if (r) {
        kprintf("wifi: no %s\n", name);
        kfree(code);
        return r;
    }
    uint8_t *nv = kmalloc(nv_len + 64);
    size_t nvn = nv ? cyw43_nvram_pack((const char *)nvtext, nv_len, nv, nv_len + 64) : 0;
    kfree(nvtext);
    if (!nvn || code_len < 4 || code_len + nvn > ram_size) {
        kfree(code);
        kfree(nv);
        return E_INVAL;
    }

    /* ALP clock for the download, as on start-up. */
    f1_wb(F1_CHIPCLKCSR, CLK_ALP_AVAIL_REQ);
    wait_clk(CLK_ALP_AVAIL, 1000000);

    uint32_t rstvec = get32(code);
    r = bp_rw(true, ram_base, code, code_len);
    if (r == 0) {                               /* check the first 4 KiB */
        static uint8_t check[4096];
        size_t n = MIN(code_len, sizeof check);
        r = bp_rw(false, ram_base, check, n);
        if (r == 0 && memcmp(check, code, n))
            r = E_IO;
    }
    if (r == 0)
        r = bp_rw(true, ram_base + ram_size - (uint32_t)nvn, nv, nvn);
    kprintf("wifi: firmware %u bytes, NVRAM %u bytes: %s\n", (unsigned)code_len, (unsigned)nvn, r ? "failed" : "loaded");
    kfree(code);
    kfree(nv);
    if (r)
        return r;

    /* Let the ARM run from the reset vector. */
    struct core *sd = find_core(CORE_SDIO_DEV), *arm = find_core(CORE_ARM_CR4);
    bp_write32(sd->base + SD_INTSTATUS, 0xFFFFFFFF);
    uint8_t v[4];
    put32(v, rstvec);
    bp_rw(true, 0, v, 4);
    core_reset(arm, IOCTL_CPUHALT, 0, 0);
    f1_wb(F1_CHIPCLKCSR, 0);
    return 0;
}

static int load_clm(const char *base)
{
    char name[48];
    uint8_t *clm = NULL;
    size_t len = 0;
    ksnprintf(name, sizeof name, "%s.clm_blob", base);
    if (plat->load(name, &clm, &len)) {
        kprintf("wifi: no %s; using the firmware's built-in regulatory data\n", name);
        return 0;
    }
    static uint8_t chunk[12 + 1400];
    uint16_t flag = 1 << 12 | 0x0002;           /* handler version 1, begin */
    size_t off = 0;
    int r = 0;
    while (off < len) {
        size_t n = MIN(len - off, (size_t)1400);
        if (off + n == len)
            flag |= 0x0004;                     /* end */
        put16(chunk, flag);
        put16(chunk + 2, 2);                    /* type: CLM */
        put32(chunk + 4, (uint32_t)n);
        put32(chunk + 8, 0);
        memcpy(chunk + 12, clm + off, n);
        if ((r = iovar_set("clmload", chunk, 12 + n)))
            break;
        flag &= ~0x0002;
        off += n;
    }
    kfree(clm);
    kprintf("wifi: regulatory data (CLM) %s\n", r ? "rejected" : "loaded");
    return r;
}

/* The start-up step under way, for the log and the Network panel when one
 * fails. */
static const char *step = "";
const char *cyw43_step(void) { return step; }

static int init_chip(struct sdio_bus *b, const struct cyw43_platform *p)
{
    bus = b;
    plat = p;
    state = WIFI_DOWN;
    sbwad = ~0u;
    tx_seq = 255;
    tx_max = 0;
    chip_dead = false;
    int r;

    step = "setting block sizes";
    if ((r = set_blksz(0, F1_BLKSZ)) || (r = set_blksz(1, F1_BLKSZ)) || (r = set_blksz(2, F2_BLKSZ)))
        return r;
    step = "enabling function 1";
    if ((r = f0_wb(SDIO_CCCR_IOEX, 0x02)))
        return r;
    if (!wait_ready(0x02, 1000000))
        return E_TIMEOUT;

    /* ALP clock, so the backplane can be reached. */
    step = "starting the backplane clock";
    f1_wb(F1_CHIPCLKCSR, CLK_FORCE_HW_OFF | CLK_ALP_AVAIL_REQ);
    uint8_t v = 0;
    f1_rb(F1_CHIPCLKCSR, &v);
    if ((v & ~(CLK_ALP_AVAIL | CLK_HT_AVAIL)) != (CLK_FORCE_HW_OFF | CLK_ALP_AVAIL_REQ))
        return E_IO;
    if (!wait_clk(CLK_ALP_AVAIL, 1000000))
        return E_TIMEOUT;
    f1_wb(F1_CHIPCLKCSR, CLK_FORCE_HW_OFF | CLK_FORCE_ALP);
    sleep_us(65);
    f1_wb(F1_SDIOPULLUP, 0);

    step = "reading the chip ID";
    uint32_t id = rd32(ENUM_BASE + CC_CHIPID);
    chip_id = (uint16_t)(id & 0xFFFF);
    chip_rev = (uint8_t)((id >> 16) & 0xF);
    if (chip_id != 0x4345) {
        kprintf("wifi: chip %x rev %u is not a CYW43455/43456\n", chip_id, chip_rev);
        return E_NODEV;
    }
    bool is_43456 = chip_rev == 9;
    ksnprintf(chip_name, sizeof chip_name, "CYW%s rev %u", is_43456 ? "43456" : "43455", chip_rev);
    step = "finding the chip's cores";
    if ((r = erom_scan()))
        return r;
    struct core *cc = find_core(CORE_CHIPCOMMON), *sd = find_core(CORE_SDIO_DEV),
                *arm = find_core(CORE_ARM_CR4), *d11 = find_core(CORE_80211);
    if (!cc || !sd || !arm)
        return E_NODEV;
    /* The PMU's registers are in ChipCommon, unless the chip says it has a
     * separate PMU core (newer ChipCommon with the "always on bus"). */
    uint32_t caps = rd32(cc->base + CC_CAPS), caps_ext = rd32(cc->base + CC_CAPS_EXT);
    struct core *pmu = (cc->rev >= 35 && (caps_ext & CC_CAP_EXT_AOB)) ? find_core(CORE_PMU) : NULL;
    uint32_t pmu_base = pmu && pmu->base ? pmu->base : cc->base;
    pmu_rev = (caps & CC_CAP_PMU) ? (uint8_t)(rd32(pmu_base + CC_PMUCAPS) & 0xFF) : 0;

    /* Hold the ARM (keeping only its halt bit), and the radio, in reset. */
    step = "holding the chip's processor";
    uint32_t halt = rd32(arm->wrap + WRAP_IOCTL) & IOCTL_CPUHALT;
    core_reset(arm, halt, IOCTL_CPUHALT, IOCTL_CPUHALT);
    if (d11)
        core_disable(d11, IOCTL_PHYRESET | IOCTL_PHYCLOCKEN, IOCTL_PHYCLOCKEN);

    /* RAM: banks of the Cortex-R4's tightly coupled memory. */
    uint32_t capr = rd32(arm->base + CR4_CAP);
    uint32_t nb = (capr & 0xF) + ((capr >> 4) & 0xF);
    ram_size = 0;
    for (uint32_t i = 0; i < nb; i++) {
        bp_write32(arm->base + CR4_BANKIDX, i);
        uint32_t info = rd32(arm->base + CR4_BANKINFO);
        uint32_t blk = (info & 0x200) ? 1024 : 8192;
        ram_size += ((info & 0x7F) + 1) * blk;
    }
    ram_base = 0x198000;
    kprintf("wifi: %s, %d cores, RAM %u KiB at %x, ChipCommon rev %u, PMU rev %u (%s)\n", chip_name,
            ncores, (unsigned)(ram_size / 1024), (unsigned)ram_base, cc->rev, pmu_rev,
            pmu ? "own core" : "in ChipCommon");
    if (!ram_size || ram_size > 4 * 1024 * 1024)
        return E_IO;

    if (sd->rev >= 12) {                        /* keep the SDIO core awake */
        f1_rb(F1_SLEEPCSR, &v);
        if (!(v & 1))
            f1_wb(F1_SLEEPCSR, v | 1);
    }
    f0_rb(CCCR_BRCM_CARDCTRL, &v);
    f0_wb(CCCR_BRCM_CARDCTRL, v | CARDCTRL_WLANRESET);
    bp_write32(pmu_base + CC_PMUCONTROL, rd32(pmu_base + CC_PMUCONTROL) | (2u << 13));

    const char *fw = is_43456 ? "brcmfmac43456-sdio" : "brcmfmac43455-sdio";
    step = "loading the firmware";
    if ((r = load_firmware(fw)))
        return r;

    /* HT clock, then function 2 (frames). */
    step = "waiting for the firmware to start";
    f1_wb(F1_CHIPCLKCSR, CLK_HT_AVAIL_REQ);
    if (!wait_clk(CLK_HT_AVAIL, 1000000)) {
        kprintf("wifi: the chip's clock did not start (firmware not running?)\n");
        return E_TIMEOUT;
    }
    uint8_t saveclk = 0;
    f1_rb(F1_CHIPCLKCSR, &saveclk);
    f1_wb(F1_CHIPCLKCSR, saveclk | CLK_FORCE_HT);
    bp_write32(sd->base + SD_TOSBMAILBOXDATA, SDPCM_PROT_VERSION << 16);
    step = "enabling function 2";
    f0_wb(SDIO_CCCR_IOEX, 0x06);
    if (!wait_ready(0x04, 3000000)) {
        kprintf("wifi: function 2 not ready\n");
        return E_TIMEOUT;
    }
    bp_write32(sd->base + SD_HOSTINTMASK, I_HMB_SW_MASK | I_CHIPACTIVE);
    f1_wb(F1_WATERMARK, 0x60);
    f1_rb(F1_DEVICE_CTL, &v);
    f1_wb(F1_DEVICE_CTL, v | DEVCTL_F2WM_ENAB);
    f1_wb(F1_MESBUSYCTRL, 0x50 | 0x80);

    /* Save/restore capable chips keep HT forced; others get the request
     * back as it was. */
    bool sr = false;
    if (pmu_rev >= 17) {
        bp_write32(pmu_base + CC_CHIPCTL_ADDR, 3);
        sr = (rd32(pmu_base + CC_CHIPCTL_DATA) & (1u << 2)) != 0;
    }
    if (sr) {
        f1_rb(F1_WAKEUPCTRL, &v);
        f1_wb(F1_WAKEUPCTRL, v | 0x02);         /* wait for HT on wake */
        f0_wb(CCCR_BRCM_CARDCAP, 0x06);         /* CMD14 support */
        f1_wb(F1_CHIPCLKCSR, CLK_FORCE_HT);
    } else {
        f1_wb(F1_CHIPCLKCSR, saveclk);
    }

    /* The firmware is up: set it to work. */
    state = WIFI_IDLE;
    step = "talking to the firmware";
    if ((r = iovar_get("cur_etheraddr", mac, 6))) {
        kprintf("wifi: no answer from the firmware (%d)\n", r);
        state = WIFI_DOWN;
        return r;
    }
    iovar_set_int("bus:txglom", 0);
    load_clm(fw);
    char ver[64] = {0};
    if (iovar_get("ver", ver, sizeof ver - 1) == 0) {
        for (size_t i = 0; i < sizeof ver && ver[i]; i++)
            if (ver[i] == '\n' || ver[i] == '\r') ver[i] = 0;
        memcpy(fw_ver, ver, sizeof fw_ver);
        fw_ver[sizeof fw_ver - 1] = 0;
    }
    uint8_t mask[EVENT_MASK_LEN] = {0};
    static const uint8_t wanted[] = { E_SET_SSID, E_DEAUTH, E_DEAUTH_IND, E_DISASSOC, E_DISASSOC_IND,
                                      E_LINK, E_PSK_SUP, E_ESCAN_RESULT };
    for (size_t i = 0; i < sizeof wanted; i++)
        mask[wanted[i] / 8] |= (uint8_t)(1 << (wanted[i] % 8));
    iovar_set("event_msgs", mask, sizeof mask);
    ioctl_set_int(C_SET_PM, 0);                 /* no power saving: snappier */
    ioctl_set_int(C_SET_INFRA, 1);
    step = "turning the radio on";
    if ((r = ioctl_set_int(C_UP, 0))) {
        state = WIFI_DOWN;
        return r;
    }
    kprintf("wifi: up, %02x:%02x:%02x:%02x:%02x:%02x, firmware %s\n",
            mac[0], mac[1], mac[2], mac[3], mac[4], mac[5], fw_ver[0] ? fw_ver : "?");

    wifi_if.name = "wl0";
    memcpy(wifi_if.mac, mac, 6);
    wifi_if.mtu = 1500;
    wifi_if.transmit = wifi_transmit;
    wifi_if.link_up = wifi_link_up;
    return 0;
}

/* When the chip doesn't start, the log says where it stood: the SDIO
 * functions enabled and ready (CCCR IOEx, IORx), and the chip's clock
 * request and status (ChipClkCSR: bit 6 ALP available, bit 7 HT
 * available). A register that can't be read shows as "--" with the
 * error, which itself says the bus has stopped answering. */
static void log_state(int r)
{
    uint8_t ioe = 0, ior = 0, clk = 0;
    int e1 = f0_rb(SDIO_CCCR_IOEX, &ioe), e2 = f0_rb(SDIO_CCCR_IORX, &ior), e3 = f1_rb(F1_CHIPCLKCSR, &clk);
    char a[8], b2[8], c[8];
    ksnprintf(a, sizeof a, e1 ? "--(%d)" : "%02x", e1 ? e1 : ioe);
    ksnprintf(b2, sizeof b2, e2 ? "--(%d)" : "%02x", e2 ? e2 : ior);
    ksnprintf(c, sizeof c, e3 ? "--(%d)" : "%02x", e3 ? e3 : clk);
    kprintf("wifi: failed (%d) while %s: functions enabled %s, ready %s, clock %s; chip %x rev %u, %d cores\n",
            r, step, a, b2, c, chip_id, chip_rev, ncores);
}

int cyw43_init(struct sdio_bus *b, const struct cyw43_platform *p)
{
    chip_id = 0;
    chip_rev = 0;
    ncores = 0;
    int r = init_chip(b, p);
    if (r && r != E_NOENT)
        log_state(r);
    return r;
}

/* ---- the rest of the API -------------------------------------------- */
void cyw43_poll(void)
{
    if (state == WIFI_DOWN || chip_dead)
        return;
    service();
    key_exchange();
    drain_tx();
    uint64_t now = plat->now_us();
    if (scanning && now > scan_deadline) {
        scanning = false;
        kprintf("wifi: scan timed out\n");
    }
    if (state == WIFI_JOINING && now > join_deadline)
        join_failed(!link_up ? "the network did not answer in time"
                    : secured && host_keys && !sup.m1 ? "the network never began the password check"
                    : secured ? "the password check was not finished: is the password right?" : "timed out");
    if (state == WIFI_CONNECTED && now > next_rssi) {
        next_rssi = now + 5000000;
        uint8_t b[4] = {0};
        if (dcmd(C_GET_RSSI, false, b, 4, NULL) == 0)
            rssi_now = (int32_t)get32(b);
    }
}

const char *cyw43_chip_name(void) { return chip_name; }
const char *cyw43_fw_version(void) { return fw_ver; }
const uint8_t *cyw43_mac(void) { return mac; }
enum wifi_state cyw43_state(void) { return state; }
const char *cyw43_failure(void) { return failure; }
int cyw43_rssi(void) { return rssi_now; }
const char *cyw43_ssid(void) { return join_ssid; }
bool cyw43_scanning(void) { return scanning; }
struct netif *cyw43_netif(void) { return state == WIFI_DOWN ? NULL : &wifi_if; }

int cyw43_scan_start(void)
{
    if (state == WIFI_DOWN)
        return E_NODEV;
    uint8_t p[76];
    memset(p, 0, sizeof p);
    put32(p, 1);                                /* version */
    put16(p + 4, 1);                            /* action: start */
    put16(p + 6, ++scan_sync);
    memset(p + 44, 0xFF, 6);                    /* any BSSID */
    p[50] = 2;                                  /* any BSS type */
    p[51] = 0;                                  /* active */
    put32(p + 52, 0xFFFFFFFF);                  /* probes: default */
    put32(p + 56, 0xFFFFFFFF);                  /* active dwell */
    put32(p + 60, 0xFFFFFFFF);                  /* passive dwell */
    put32(p + 64, 0xFFFFFFFF);                  /* home time */
    put32(p + 68, 0);                           /* all channels */
    nbss = 0;
    scanning = true;
    scan_deadline = plat->now_us() + 15000000;
    int r = iovar_set("escan", p, sizeof p);
    if (r)
        scanning = false;
    return r;
}

int cyw43_scan_results(struct wifi_bss *out, int max)
{
    int n = MIN(nbss, max);
    struct wifi_bss tmp[WIFI_MAX_BSS];
    memcpy(tmp, bss, sizeof(struct wifi_bss) * (size_t)nbss);
    for (int i = 0; i < n; i++) {               /* strongest first */
        int best = i;
        for (int j = i + 1; j < nbss; j++)
            if (tmp[j].rssi > tmp[best].rssi)
                best = j;
        struct wifi_bss t = tmp[i]; tmp[i] = tmp[best]; tmp[best] = t;
        out[i] = tmp[i];
    }
    return n;
}

void cyw43_leave(void)
{
    if (state == WIFI_DOWN)
        return;
    if (state == WIFI_CONNECTED || state == WIFI_JOINING)
        ioctl_set_int(C_DISASSOC, 0);
    state = WIFI_IDLE;
    failure = "";
    link_up = keyed = false;
}

/* One of the security settings: by name, or by the older command. */
static int security(const char *name, uint32_t cmd, uint32_t v)
{
    int r = iovar_set_int(name, v);
    if (r) {
        kprintf("wifi: %s = %x refused (error %d); trying command %u\n", name, (unsigned)v, fw_err ? fw_err : r, (unsigned)cmd);
        if ((r = ioctl_set_int(cmd, v))) {
            ksnprintf(why_buf, sizeof why_buf, "the chip refused the setting %s (error %d)", name, fw_err ? fw_err : r);
            kprintf("wifi: %s\n", why_buf);
        }
    }
    return r;
}

int cyw43_join(const char *ssid, const char *password)
{
    if (state == WIFI_DOWN)
        return E_NODEV;
    size_t sl = strlen(ssid);
    if (!sl || sl > 32)
        return E_INVAL;
    uint64_t end = plat->now_us() + 5000000;    /* a scan would get in the way: let it end */
    while (scanning && !chip_dead && plat->now_us() < end) {
        service();
        sleep_us(2000);
    }
    int sec = password[0] ? WIFI_WPA2 : WIFI_OPEN, group = 4;
    for (int i = 0; i < nbss; i++)
        if (!strcmp(bss[i].ssid, ssid)) {
            sec = bss[i].security;
            group = bss[i].group;
        }
    if (state == WIFI_CONNECTED || state == WIFI_JOINING)
        cyw43_leave();
    memcpy(join_ssid, ssid, sl + 1);
    if (sec == WIFI_WEP) {
        join_failed("WEP networks are not supported");
        return E_INVAL;
    }
    if (sec == WIFI_WPA3) {
        join_failed("WPA3-only networks are not supported");
        return E_INVAL;
    }
    secured = sec != WIFI_OPEN;
    uint8_t pmk[32] = {0};
    if (secured && !wpa_psk(password, (const uint8_t *)ssid, sl, pmk)) {
        join_failed("the password must be 8 to 63 characters");
        return E_INVAL;
    }
    int r;
    uint32_t wsec = !secured ? 0 : sec == WIFI_WPA || group == 2 ? (AES_ENABLED | TKIP_ENABLED) : AES_ENABLED;
    uint32_t wauth = !secured ? 0 : sec == WIFI_WPA ? WPA_AUTH_PSK : WPA2_AUTH_PSK;
    wpa_begin(&sup, pmk, mac, group);
    eapol_tail = eapol_head;
    if (secured && sec != WIFI_WPA && (r = iovar_set("wpaie", sup.ie, sup.ie_len)))
        kprintf("wifi: wpaie refused (error %d)\n", fw_err ? fw_err : r);
    if ((r = security("wpa_auth", C_SET_WPA_AUTH, wauth)) || (r = security("auth", C_SET_AUTH, 0)) ||
        (r = security("wsec", C_SET_WSEC, wsec))) {
        join_failed(why_buf);
        return r;
    }
    /* Who does the key exchange: the chip's firmware, if it can, or we. */
    r = iovar_set_int("sup_wpa", secured ? 1 : 0);
    host_keys = secured && r;
    if (host_keys)
        kprintf("wifi: this firmware leaves the key exchange to us (sup_wpa: error %d)\n", fw_err ? fw_err : r);
    if (secured && !host_keys) {
        uint8_t k[132];
        memset(k, 0, sizeof k);
        put16(k, 32);                           /* a 32-byte key, not a passphrase */
        put16(k + 2, 0);
        memcpy(k + 4, pmk, 32);
        if ((r = dcmd(C_SET_WSEC_PMK, true, k, sizeof k, NULL))) {
            kprintf("wifi: the chip refused the key (error %d); doing the key exchange ourselves\n", fw_err ? fw_err : r);
            iovar_set_int("sup_wpa", 0);
            host_keys = true;
        }
        memset(k, 0, sizeof k);
    }
    memset(pmk, 0, sizeof pmk);
    if (host_keys && sec == WIFI_WPA) {
        join_failed("this network uses the old WPA; it needs WPA2");
        return E_INVAL;
    }
    uint8_t s[36];
    memset(s, 0, sizeof s);
    put32(s, (uint32_t)sl);
    memcpy(s + 4, ssid, sl);
    link_up = keyed = false;
    state = WIFI_JOINING;
    failure = "";
    join_deadline = plat->now_us() + 20000000;
    kprintf("wifi: joining \"%s\" (%s)\n", ssid, secured ? (sec == WIFI_WPA ? "WPA" : "WPA2") : "open");
    if ((r = dcmd(C_SET_SSID, true, s, sizeof s, NULL))) {
        ksnprintf(why_buf, sizeof why_buf, "the chip refused to join (error %d)", fw_err ? fw_err : r);
        join_failed(why_buf);
        return r;
    }
    return 0;
}
