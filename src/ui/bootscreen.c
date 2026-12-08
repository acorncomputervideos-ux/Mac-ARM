/*
 * The start-up screen (original code). The artwork is the project's own
 * (art/brand), turned into palette + run-length data by tools/bootart.py.
 *
 *            [ Ninefold OS lockup ]
 *          [=======          ]          progress bar
 *            Reading the SD card…
 *
 *            [ Indigo Computers ]               Version 0.20
 */
#include "gfx/gfx.h"
#include "kprintf.h"
#include "sched.h"
#include "storage.h"
#include "timer.h"
#include "version.h"
#include "ui/boot_art.h"
#include "ui/bootscreen.h"

#define BOOT_BG     BOOT_ART_BG
#define BOOT_INK    0x18141d        /* the brand's near-black */
#define BOOT_SOFT   0x6b6472        /* secondary text */
#define BOOT_INDIGO 0x662397
#define BOOT_DEEP   0x431870

#define BAR_W 300
#define BAR_H 12

#define MIN_SHOWN_US  1200000       /* long enough to be seen on a fast start */
#define STORAGE_WAIT_US 8000000     /* then the desktop starts anyway */

static int bar_x, bar_y, text_y, pct = -1;
static uint64_t shown_at;
static bool active;

/* Draws a run-length coded image (see tools/bootart.py) with its top-left at x, y. */
static void draw_image(int x, int y, const struct boot_image *im)
{
    static uint32_t row[1024];
    if (im->w > 1024)
        return;
    const uint8_t *p = im->rle;
    int n = 0, line = 0;
    int run = 0, lit = 0;
    uint8_t runv = 0;
    while (line < im->h) {
        uint8_t v;
        if (run) {
            v = runv;
            run--;
        } else if (lit) {
            v = *p++;
            lit--;
        } else {
            uint8_t c = *p++;
            if (c < 128) {
                lit = c + 1;
            } else {
                run = c - 125;
                runv = *p++;
            }
            continue;
        }
        row[n++] = im->palette[v];
        if (n == im->w) {
            gfx_blit(x, y + line, im->w, 1, row, im->w);
            n = 0;
            line++;
        }
    }
}

static void draw_bar(void)
{
    rect_t r = R(bar_x, bar_y, BAR_W, BAR_H);
    gfx_frame(r, BOOT_INK);
    rect_t in = R(r.x + 1, r.y + 1, r.w - 2, r.h - 2);
    int done = in.w * pct / 100;
    gfx_fill(R(in.x + done, in.y, in.w - done, in.h), 0xffffff);
    if (done > 0) {
        gfx_fill(R(in.x, in.y, done, in.h), BOOT_INDIGO);
        gfx_hline(in.x, in.y, done, 0x8a4fc0);                   /* a lit top edge */
        gfx_hline(in.x, in.y + in.h - 1, done, BOOT_DEEP);
    }
}

static void draw_text(const char *what)
{
    gfx_fill(R(0, text_y, screen.w, 16), BOOT_BG);
    gfx_text((screen.w - gfx_text_width(what)) / 2, text_y, what, BOOT_SOFT);
}

void bootscreen_begin(void)
{
    int w = screen.w, h = screen.h;
    gfx_fill(R(0, 0, w, h), BOOT_BG);

    const struct boot_image *lk = &boot_lockup, *mk = &boot_maker;
    int block_h = lk->h + 24 + BAR_H + 12 + 13;                  /* lockup, gap, bar, gap, text */
    int top = (h - block_h) / 2 - 30;
    if (top < 10)
        top = 10;
    draw_image((w - lk->w) / 2, top, lk);
    bar_x = (w - BAR_W) / 2;
    bar_y = top + lk->h + 24;
    text_y = bar_y + BAR_H + 12;

    if (h - mk->h - 28 > text_y + 30)
        draw_image((w - mk->w) / 2, h - mk->h - 28, mk);
    const char *ver = "Version " NINEFOLD_VERSION;
    gfx_text(w - gfx_text_width(ver) - 16, h - 13 - 14, ver, BOOT_SOFT);

    active = true;
    shown_at = timer_us();
    pct = 0;
    bootscreen_step(5, "Starting up...");
}

void bootscreen_step(int percent, const char *what)
{
    if (!active)
        return;
    if (percent > 100)
        percent = 100;
    if (percent > pct)
        pct = percent;
    draw_bar();
    if (what)
        draw_text(what);
    gfx_present();
}

void bootscreen_wait_for_storage(void)
{
    if (!active)
        return;
    bootscreen_step(pct, "Reading the SD card...");
    uint64_t t0 = timer_us();
    int start = pct;
    while (storage.state == STORAGE_PROBING && timer_us() - t0 < STORAGE_WAIT_US) {
        /* creep towards 85%: the card's time is not known in advance */
        uint64_t ms = (timer_us() - t0) / 1000;
        int p = 85 - (int)((85 - start) * 1000 / (1000 + ms));
        if (p > pct)
            bootscreen_step(p, NULL);
        thread_sleep_ms(40);
    }
    if (storage.state == STORAGE_PROBING)
        kprintf("boot: the SD card is taking long; starting the desktop anyway\n");
    bootscreen_step(90, storage.state == STORAGE_NO_CARD ? "No SD card: starting without it..."
                                                         : "Starting the desktop...");
    while (timer_us() - shown_at < MIN_SHOWN_US) {
        int p = 90 + (int)((timer_us() - shown_at) * 10 / MIN_SHOWN_US);
        bootscreen_step(p, NULL);
        thread_sleep_ms(40);
    }
    bootscreen_step(100, NULL);
    active = false;
}
