/*
 * HDMI audio on the BCM2711 (Pi 4, Pi 400), HDMI 0: 44.1 kHz 16-bit
 * stereo from the Sound Manager's mixer, through a DMA channel into the
 * HDMI block's MAI audio FIFO. NOT YET TESTED ON HARDWARE: QEMU has no
 * model of the BCM2711's HDMI or DMA.
 *
 * The register offsets, bits and steps follow what the GPL Linux drivers
 * do (no code copied), read from v6.6: drivers/gpu/drm/vc4/vc4_hdmi.c
 * (vc4_hdmi_audio_startup, _prepare, _set_mai_clock, _set_n_cts,
 * _write_infoframe), vc4_hdmi_regs.h (vc5_hdmi_hdmi0_fields), vc4_regs.h,
 * vc4_hdmi_phy.c (vc5_hdmi_phy_rng_enable), drivers/clk/bcm/
 * clk-bcm2711-dvp.c, drivers/dma/bcm2835-dma.c, and the addresses from
 * arch/arm/boot/dts/broadcom/bcm2711.dtsi. The audio infoframe is the
 * one of CEA-861 ("refer to stream header", two channels).
 *
 * What it relies on: the firmware has the display up on HDMI 0 in HDMI
 * (not DVI) mode, which it does when the screen says it takes audio (or
 * with hdmi_drive=2 in config.txt); and DMA channel 4 is free (the
 * firmware's device tree gives Linux channels 0, 2 and 4-10).
 */
#include "bthost.h"
#include "drivers/hdmi_audio.h"
#include "drivers/iec958.h"
#include "dma.h"
#include "fb.h"
#include "kprintf.h"
#include "mbox.h"
#include "sched.h"
#include "timer.h"
#include "toolbox/sound.h"

/* bus 0x7exxxxxx = ARM 0xFExxxxxx */
#define DVP      0xFEF00000ul          /* clock gates and resets */
#define HDMI     0xFEF00700ul          /* "hdmi" */
#define PHY      0xFEF00F00ul          /* "phy" */
#define PACKET   0xFEF01B00ul          /* "packet": the infoframe RAM */
#define HD       0xFEF20000ul          /* "hd": the MAI */
#define HD_BUS   0x7EF20000u
#define DMA_BASE 0xFE007000ul
#define DMA_CH   4
#define DREQ_HDMI0 10

#define DVP_MISC_CONFIG   0x08         /* bit 3: HDMI 0's 108 MHz clock gate (set: off) */
#define PHY_POWERDOWN_CTL 0x004
#define  RNDGEN_PWRDN     (1u << 4)
#define MAI_CTL   0x10
#define  MAI_RESET   (1u << 0)
#define  MAI_ERRORF  (1u << 1)
#define  MAI_ERRORE  (1u << 2)
#define  MAI_ENABLE  (1u << 3)
#define  MAI_CHNUM(n) ((uint32_t)(n) << 4)
#define  MAI_FLUSH   (1u << 9)
#define  MAI_WHOLSMP (1u << 12)
#define  MAI_CHALIGN (1u << 13)
#define  MAI_EMPTY   (1u << 10)
#define  MAI_FULL    (1u << 11)
#define  MAI_DLATE   (1u << 15)
#define MAI_THR   0x14
#define MAI_FMT   0x18
#define MAI_DATA  0x1c
#define MAI_SMP   0x20
#define HDMI_MAI_CHANNEL_MAP 0x09c
#define HDMI_MAI_CONFIG      0x0a0
#define  MAI_BIT_REVERSE     (1u << 26)
#define  MAI_FORMAT_REVERSE  (1u << 27)
#define HDMI_AUDIO_PACKET_CONFIG 0x0b8
#define HDMI_RAM_PACKET_CONFIG   0x0bc
#define  RAM_PACKET_ENABLE       (1u << 16)
#define HDMI_RAM_PACKET_STATUS   0x0c4
#define HDMI_CRP_CFG  0x0c8
#define  CRP_EXTERNAL_CTS_EN (1u << 24)
#define HDMI_CTS_0    0x0cc
#define HDMI_CTS_1    0x0d0
#define HDMI_SCHEDULER_CONTROL 0x0e0
#define  SCHED_MODE_HDMI    (1u << 0)      /* else DVI: no audio */
#define  SCHED_HDMI_ACTIVE  (1u << 1)
#define PACKET_STRIDE 0x24
#define AUDIO_PACKET_ID 4              /* infoframe type 0x84 - 0x80 */

/* legacy DMA channel registers */
#define DMA_CS        0x00
#define  DMA_ACTIVE   (1u << 0)
#define  DMA_END      (1u << 1)
#define  DMA_INT      (1u << 2)
#define  DMA_ERR      (1u << 8)
#define  DMA_PRIORITY(x) ((uint32_t)(x) << 16)
#define  DMA_PANIC_PRIORITY(x) ((uint32_t)(x) << 20)
#define  DMA_WAIT_WRITES (1u << 28)
#define  DMA_RESET    (1u << 31)
#define DMA_CONBLK_AD 0x04
#define DMA_DEBUG     0x20
#define TI_WAIT_RESP  (1u << 3)
#define TI_D_DREQ     (1u << 6)
#define TI_S_INC      (1u << 8)
#define TI_PER_MAP(x) ((uint32_t)(x) << 16)
#define TI_NO_WIDE_BURSTS (1u << 26)

#define NBUF   4
#define FRAMES 512                     /* per buffer: 11.6 ms */

struct cb { uint32_t ti, src, dst, len, stride, next, pad[2]; };

static inline uint32_t rd(uintptr_t a) { return *(volatile uint32_t *)a; }
static inline void wr(uintptr_t a, uint32_t v) { *(volatile uint32_t *)a = v; }
static uintptr_t dch(uint32_t r) { return DMA_BASE + DMA_CH * 0x100 + r; }
/* the legacy DMA sees the first gigabyte of RAM at 0xC0000000 */
static uint32_t bus(void *p) { return 0xC0000000u | (uint32_t)dma_addr(p); }

static struct cb *cbs;
static uint32_t *bufs[NBUF];
static struct iec958 iec;
static int16_t mixbuf[2 * FRAMES];

static uint32_t pixel_khz(void)
{
    /* measured, then set, pixel clock (firmware clock 9) */
    uint32_t id = 9, rate = 0;
    if (mbox_tag(0x00030047, &id, &rate, 1) && rate > 20000000 && rate < 700000000)
        return rate / 1000;
    id = 9;
    rate = 0;
    if (mbox_tag(TAG_GET_CLOCK_RATE, &id, &rate, 1) && rate > 20000000 && rate < 700000000)
        return rate / 1000;
    /* the CEA-861 / DMT timing for the screen's size at 60 Hz */
    static const struct { uint16_t w, h; uint32_t khz; } modes[] = {
        { 640, 480, 25175 }, { 800, 600, 40000 }, { 1024, 768, 65000 }, { 1280, 720, 74250 },
        { 1280, 1024, 108000 }, { 1440, 900, 106500 }, { 1680, 1050, 146250 },
        { 1920, 1080, 148500 }, { 1920, 1200, 154000 }, { 2560, 1440, 241500 },
    };
    for (unsigned i = 0; i < sizeof modes / sizeof modes[0]; i++)
        if (modes[i].w == fb.width && modes[i].h == fb.height)
            return modes[i].khz;
    return 148500;
}

static bool write_audio_infoframe(void)
{
    /* CEA-861 audio infoframe: type 0x84, version 1, length 10; data byte
     * 1: coding type 0 (refer to stream header), 2 channels (count - 1) */
    uint8_t f[4 + 10] = { 0x84, 0x01, 0x0a, 0, 0x01 };
    uint8_t sum = 0;
    for (unsigned i = 0; i < sizeof f; i++)
        sum = (uint8_t)(sum + f[i]);
    f[3] = (uint8_t)(0x100 - sum);

    wr(HDMI + HDMI_RAM_PACKET_CONFIG, rd(HDMI + HDMI_RAM_PACKET_CONFIG) | RAM_PACKET_ENABLE);
    wr(HDMI + HDMI_RAM_PACKET_CONFIG, rd(HDMI + HDMI_RAM_PACKET_CONFIG) & ~(1u << AUDIO_PACKET_ID));
    uint64_t end = timer_us() + 100000;
    while (rd(HDMI + HDMI_RAM_PACKET_STATUS) & (1u << AUDIO_PACKET_ID))
        if (timer_us() > end)
            return false;
    uintptr_t p = PACKET + PACKET_STRIDE * AUDIO_PACKET_ID, next = p + PACKET_STRIDE;
    uint8_t b[14 + 7] = { 0 };
    memcpy(b, f, sizeof f);
    for (unsigned i = 0; i < sizeof f; i += 7) {
        wr(p, (uint32_t)b[i] | (uint32_t)b[i + 1] << 8 | (uint32_t)b[i + 2] << 16);
        p += 4;
        wr(p, (uint32_t)b[i + 3] | (uint32_t)b[i + 4] << 8 | (uint32_t)b[i + 5] << 16 | (uint32_t)b[i + 6] << 24);
        p += 4;
    }
    for (; p < next; p += 4)
        wr(p, 0);
    wr(HDMI + HDMI_RAM_PACKET_CONFIG, rd(HDMI + HDMI_RAM_PACKET_CONFIG) | (1u << AUDIO_PACKET_ID));
    end = timer_us() + 100000;
    while (!(rd(HDMI + HDMI_RAM_PACKET_STATUS) & (1u << AUDIO_PACKET_ID)))
        if (timer_us() > end)
            return false;
    return true;
}

static void fill(int i)
{
    if (bluetooth_plays())              /* the headset has the sound, and mixes it */
        memset(mixbuf, 0, sizeof mixbuf);
    else
        snd_mix(mixbuf, FRAMES);
    iec958_pack(&iec, mixbuf, bufs[i], FRAMES);
}

bool hdmi_audio_start(uint32_t rate)
{
    if (rate != 44100)
        return false;
    cbs = dma_alloc(sizeof(struct cb) * NBUF, 32);
    for (int i = 0; i < NBUF; i++)
        bufs[i] = dma_alloc(FRAMES * 8, 64);
    if (!cbs || !bufs[NBUF - 1]) {
        kprintf("hdmi audio: no DMA memory\n");
        return false;
    }

    /* For the log (0.69.1): HDMI or DVI, as the firmware set the display up. */
    uint32_t sched = rd(HDMI + HDMI_SCHEDULER_CONTROL);
    kprintf("hdmi audio: HDMI 0 in %s mode%s (scheduler %08x, DVP misc %08x, MAI_CTL %08x)\n",
            sched & SCHED_MODE_HDMI ? "HDMI" : "DVI (which carries no sound)",
            sched & SCHED_HDMI_ACTIVE ? ", active" : "", sched, rd(DVP + DVP_MISC_CONFIG), rd(HD + MAI_CTL));

    /* the HDMI block's 108 MHz audio clock on (the gate bit disables) */
    wr(DVP + DVP_MISC_CONFIG, rd(DVP + DVP_MISC_CONFIG) & ~(1u << 3));

    /* startup: reset and flush the MAI FIFO, then the PHY's random
     * number generator on (vc5_hdmi_phy_rng_enable) */
    wr(HD + MAI_CTL, MAI_RESET | MAI_FLUSH | MAI_DLATE | MAI_ERRORE | MAI_ERRORF);
    wr(PHY + PHY_POWERDOWN_CTL, rd(PHY + PHY_POWERDOWN_CTL) & ~RNDGEN_PWRDN);

    /* prepare: the MAI sample clock from 108 MHz */
    uint32_t n, m;
    hdmi_mai_ratio(108000000, rate, &n, &m);
    wr(HD + MAI_SMP, n << 8 | (m - 1));
    wr(HD + MAI_CTL, MAI_CHNUM(2) | MAI_WHOLSMP | MAI_CHALIGN | MAI_ENABLE);
    wr(HD + MAI_FMT, 8u << 8 | 2u << 16);          /* 44.1 kHz, PCM */
    wr(HD + MAI_THR, 8u << 24 | 8u << 16 | 6u << 8 | 8u);
    wr(HDMI + HDMI_MAI_CONFIG, MAI_BIT_REVERSE | MAI_FORMAT_REVERSE | 0x3);
    wr(HDMI + HDMI_MAI_CHANNEL_MAP, 0u << 0 | 1u << 4);
    wr(HDMI + HDMI_AUDIO_PACKET_CONFIG, (1u << 29) | (1u << 24) | 8u << 10 | 0x3);
    uint32_t khz = pixel_khz(), cts = hdmi_audio_cts(khz, rate);
    wr(HDMI + HDMI_CRP_CFG, CRP_EXTERNAL_CTS_EN | hdmi_audio_n(rate));
    wr(HDMI + HDMI_CTS_0, cts);
    wr(HDMI + HDMI_CTS_1, cts);
    if (!write_audio_infoframe())
        kprintf("hdmi audio: the audio infoframe did not start (is HDMI in DVI mode?)\n");

    /* DMA: a ring of control blocks, one per buffer, into MAI_DATA */
    iec958_init(&iec, rate);
    for (int i = 0; i < NBUF; i++) {
        fill(i);
        cbs[i] = (struct cb){
            .ti = TI_WAIT_RESP | TI_D_DREQ | TI_S_INC | TI_PER_MAP(DREQ_HDMI0) | TI_NO_WIDE_BURSTS,
            .src = bus(bufs[i]),
            .dst = HD_BUS + MAI_DATA,
            .len = FRAMES * 8,
            .next = bus(&cbs[(i + 1) % NBUF]),
        };
    }
    __asm__ volatile("dsb sy" ::: "memory");
    wr(dch(DMA_CS), DMA_RESET);
    delay_us(10);
    wr(dch(DMA_CS), DMA_INT | DMA_END);
    wr(dch(DMA_DEBUG), 7);                         /* clear the error flags */
    wr(dch(DMA_CONBLK_AD), bus(&cbs[0]));
    wr(dch(DMA_CS), DMA_ACTIVE | DMA_PRIORITY(8) | DMA_PANIC_PRIORITY(15) | DMA_WAIT_WRITES);

    /* is it moving? (the MAI takes data only when the HDMI audio is on) */
    uint32_t first = rd(dch(DMA_CONBLK_AD));
    uint64_t end = timer_us() + 100000;
    while (rd(dch(DMA_CONBLK_AD)) == first && timer_us() < end)
        ;
    if (rd(dch(DMA_CONBLK_AD)) == first || (rd(dch(DMA_CS)) & DMA_ERR)) {
        kprintf("hdmi audio: the DMA did not move (CS %08x, MAI_CTL %08x); no HDMI sound\n",
                rd(dch(DMA_CS)), rd(HD + MAI_CTL));
        wr(dch(DMA_CS), DMA_RESET);
        wr(HD + MAI_CTL, MAI_RESET | MAI_FLUSH);
        return false;
    }
    kprintf("hdmi audio: 44.1 kHz stereo, pixel clock %u kHz, N %u CTS %u, MAI %u/%u\n", khz,
            hdmi_audio_n(rate), cts, n, m);
    return true;
}

void hdmi_audio_run(void)
{
    int next = 0;
    unsigned filled = 0;
    uint64_t check = timer_us() + 5000000;
    for (;;) {
        if (check && timer_us() >= check) {     /* once, for the log: still flowing? */
            check = 0;
            uint32_t c = rd(HD + MAI_CTL);
            kprintf("hdmi audio: after 5 s, %u buffers played (expected about %u); MAI %s%s%s%s, DMA CS %08x\n",
                    filled, 5 * 44100 / FRAMES, c & MAI_ENABLE ? "on" : "off",
                    c & MAI_EMPTY ? ", FIFO empty" : "", c & MAI_DLATE ? ", data late" : "",
                    c & (MAI_ERRORE | MAI_ERRORF) ? ", FIFO errors" : "", rd(dch(DMA_CS)));
        }
        uint32_t at = rd(dch(DMA_CONBLK_AD));
        int cur = -1;
        for (int i = 0; i < NBUF; i++)
            if (at == bus(&cbs[i]))
                cur = i;
        if (cur >= 0)
            while (next != cur) {              /* every buffer the DMA has left behind */
                fill(next);
                filled++;
                next = (next + 1) % NBUF;
            }
        thread_sleep_ms(3);
    }
}
