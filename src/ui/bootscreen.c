/*
 * The start-up screen (original code). The artwork is the project's own
 * (art/brand), turned into palette + run-length data by tools/bootart.py;
 * the icons of the start-up row are drawn by tools/icons.py.
 *
 *                 [ Ninefold OS lockup ]       fades in on a soft gradient
 *               (=========              )      a rounded bar in the brand's colours
 *                 Reading the SD card...       in the System font once it is loaded
 *
 *   [cpu][sound][usb]...     [ Indigo Computers ]              Version x.y
 *   what has started, left to right
 */
#include "gfx/gfx.h"
#include "kprintf.h"
#include "sched.h"
#include "storage.h"
#include "timer.h"
#include "version.h"
#include "ui/boot_art.h"
#include "ui/bootscreen.h"
#include "ui/uidraw.h"

#define BOOT_SOFT   0x5d5666        /* status text */
#define BOOT_FAINT  0x8a8394        /* the version */

#define BAR_W 296
#define BAR_H 10
#define TEXT_H 18

#define ICON 32
#define ICON_GAP 10

#define MIN_SHOWN_US  1200000       /* long enough to be seen on a fast start */
#define STORAGE_WAIT_US 8000000     /* then the desktop starts anyway */

static int bar_x, bar_y, text_y, pct = -1;
static int logo_x, logo_y;
static uint64_t shown_at;
static bool active, fonts_ready, shown_storage;
static int nparts;
static char status[64];

/* ---- The background: a vertical gradient with a soft light behind the logo ---- */

static int blend(int a, int b, int t, int one) { return a + (b - a) * t / one; }

static uint32_t mix(uint32_t a, uint32_t b, int t, int one)
{
    return (uint32_t)blend(a >> 16 & 255, b >> 16 & 255, t, one) << 16 |
           (uint32_t)blend(a >> 8 & 255, b >> 8 & 255, t, one) << 8 | (uint32_t)blend(a & 255, b & 255, t, one);
}

#define BG_TOP    0xf6f4f9
#define BG_BOTTOM 0xe2dcea
#define BG_LIGHT  0xfdfcff

static int glow_cx, glow_cy, glow_r2;

static uint32_t bg_at(int x, int y)
{
    uint32_t c = mix(BG_TOP, BG_BOTTOM, y, screen.h > 1 ? screen.h - 1 : 1);
    int dx = x - glow_cx, dy = (y - glow_cy) * 3 / 2;
    int d2 = dx * dx + dy * dy;
    if (d2 < glow_r2) {
        int t = 256 - d2 * 256 / glow_r2;            /* 256 at the centre, 0 at the edge */
        c = mix(c, BG_LIGHT, t * t / 256, 256 * 10 / 7);
    }
    return c;
}

static void paint_bg(rect_t r)
{
    static uint32_t row[2048];
    if (r.x < 0) { r.w += r.x; r.x = 0; }
    if (r.y < 0) { r.h += r.y; r.y = 0; }
    if (r.x + r.w > screen.w) r.w = screen.w - r.x;
    if (r.y + r.h > screen.h) r.h = screen.h - r.y;
    if (r.w <= 0 || r.h <= 0 || r.w > 2048)
        return;
    for (int y = r.y; y < r.y + r.h; y++) {
        for (int i = 0; i < r.w; i++)
            row[i] = bg_at(r.x + i, y);
        gfx_blit(r.x, y, r.w, 1, row, r.w);
    }
}

/* ---- Images ---- */

/* One run-length coded stream (see tools/bootart.py). */
struct rle_reader { const uint8_t *p; int run, lit; uint8_t v; };

static uint8_t rle_next(struct rle_reader *r)
{
    for (;;) {
        if (r->run) {
            r->run--;
            return r->v;
        }
        if (r->lit) {
            r->lit--;
            return *r->p++;
        }
        uint8_t c = *r->p++;
        if (c < 128) {
            r->lit = c + 1;
        } else {
            r->run = c - 125;
            r->v = *r->p++;
        }
    }
}

/* Draws an image with its top-left at x, y over the background, its
 * opacity scaled by fade/256. */
static void draw_image(int x, int y, const struct boot_image *im, int fade)
{
    static uint32_t row[1024];
    if (im->w > 1024)
        return;
    struct rle_reader c = { im->rle, 0, 0, 0 }, a = { im->alpha, 0, 0, 0 };
    for (int line = 0; line < im->h; line++) {
        for (int i = 0; i < im->w; i++) {
            uint32_t col = im->palette[rle_next(&c)];
            int al = rle_next(&a) * fade / 256;
            row[i] = al ? mix(bg_at(x + i, y + line), col, al, 255) : bg_at(x + i, y + line);
        }
        gfx_blit(x, y + line, im->w, 1, row, im->w);
    }
}

void bootscreen_about_logo_size(int *w, int *h)
{
    *w = about_lockup.w;
    *h = about_lockup.h;
}

void bootscreen_about_logo(int x, int y, uint32_t bg)
{
    static uint32_t row[256];
    const struct boot_image *im = &about_lockup;
    struct rle_reader c = { im->rle, 0, 0, 0 }, a = { im->alpha, 0, 0, 0 };
    for (int line = 0; line < im->h; line++) {
        for (int i = 0; i < im->w; i++) {
            uint32_t col = im->palette[rle_next(&c)];
            int al = rle_next(&a);
            row[i] = al ? mix(bg, col, al, 255) : bg;
        }
        ui_blit(x, y + line, im->w, 1, row, im->w);
    }
}

static void draw_icon(int x, int y, const uint32_t *px)
{
    uint32_t row[ICON];
    for (int j = 0; j < ICON; j++) {
        for (int i = 0; i < ICON; i++) {
            uint32_t p = px[j * ICON + i];
            row[i] = mix(bg_at(x + i, y + j), p & 0xffffff, (int)(p >> 24), 255);
        }
        gfx_blit(x, y + j, ICON, 1, row, ICON);
    }
}

/* ---- The bar: a capsule, its track sunk a little, filled with the brand's
 * indigo-to-amber sweep (the colours of the bar under the wordmark) ---- */

static const uint32_t sweep[] = { 0x5b2391, 0x7a2fa6, 0xb13f8f, 0xe8606b, 0xf7924a, 0xfbbf45 };

static uint32_t sweep_at(int x, int w)
{
    int n = (int)(sizeof sweep / sizeof sweep[0]) - 1;
    int t = x * n * 256 / (w > 1 ? w - 1 : 1);
    int k = t / 256;
    if (k >= n)
        return sweep[n];
    return mix(sweep[k], sweep[k + 1], t % 256, 256);
}

/* Coverage (0-256) of pixel (px, py) by a horizontal capsule from x0 to x1
 * (pixel edges), BAR_H tall, at bar_y: four samples a side. */
static int capsule(int px, int py, int x0, int x1)
{
    int r4 = BAR_H * 2;                                 /* radius, in quarter pixels */
    int cy4 = bar_y * 4 + BAR_H * 2;
    int a = x0 * 4 + r4, b = x1 * 4 - r4;
    if (b < a)
        b = a;
    int n = 0;
    for (int j = 0; j < 4; j++)
        for (int i = 0; i < 4; i++) {
            int sx = px * 4 + i, sy = py * 4 + j;
            int dx = sx < a ? a - sx : sx > b ? sx - b : 0, dy = sy - cy4;
            if (dx * dx + dy * dy < r4 * r4)
                n++;
        }
    return n * 16;
}

static void draw_bar(void)
{
    uint32_t row[BAR_W + 4];
    int done = BAR_W * pct / 100;
    int fill_end = bar_x + (done < BAR_H ? (done ? BAR_H : 0) : done);
    for (int y = bar_y - 1; y < bar_y + BAR_H + 1; y++) {
        for (int i = 0; i < BAR_W + 4; i++) {
            int x = bar_x - 2 + i;
            uint32_t c = bg_at(x, y);
            int edge = capsule(x, y, bar_x - 1, bar_x + BAR_W + 1);       /* a fine rim */
            if (edge)
                c = mix(c, 0xb8afc6, edge, 256);
            int track = capsule(x, y, bar_x, bar_x + BAR_W);
            if (track) {
                uint32_t t = mix(0xd9d3e2, 0xf3f0f7, y - bar_y, BAR_H);    /* sunk: darker at the top */
                c = mix(c, t, track, 256);
            }
            int f = fill_end > bar_x ? capsule(x, y, bar_x, fill_end) : 0;
            if (f) {
                uint32_t s = sweep_at(x - bar_x, BAR_W);
                int dy = y - bar_y;
                if (dy <= 2)                                               /* a lit top */
                    s = mix(s, 0xffffff, (3 - dy) * 30, 256);
                else if (dy >= BAR_H - 2)
                    s = mix(s, 0x2a0f45, 40, 256);
                c = mix(c, s, f, 256);
            }
            row[i] = c;
        }
        gfx_blit(bar_x - 2, y, BAR_W + 4, 1, row, BAR_W + 4);
    }
}

static void draw_text(void)
{
    paint_bg(R(0, text_y - 2, screen.w, TEXT_H + 4));
    if (!fonts_ready || !status[0])                     /* the built-in font would only flash */
        return;
    gfx_text((screen.w - gfx_text_width(status)) / 2, text_y, status, BOOT_SOFT);
}

static void draw_version(void)
{
    const char *ver = "Version " NINEFOLD_VERSION;
    int w = gfx_text_width(ver);
    paint_bg(R(screen.w - 240, screen.h - 40, 240, 24));
    if (fonts_ready)
        gfx_text(screen.w - w - 20, screen.h - 34, ver, BOOT_FAINT);
}

void bootscreen_begin(void)
{
    int w = screen.w, h = screen.h;
    const struct boot_image *lk = &boot_lockup, *mk = &boot_maker;
    int block_h = lk->h + 30 + BAR_H + 16 + TEXT_H;     /* lockup, gap, bar, gap, text */
    int top = (h - block_h) / 2 - 24;
    if (top < 10)
        top = 10;
    logo_x = (w - lk->w) / 2;
    logo_y = top;
    glow_cx = w / 2;
    glow_cy = top + lk->h / 2;
    glow_r2 = (lk->w * 9 / 10) * (lk->w * 9 / 10);
    bar_x = (w - BAR_W) / 2;
    bar_y = top + lk->h + 30;
    text_y = bar_y + BAR_H + 16;

    paint_bg(R(0, 0, w, h));
    gfx_present();
    for (int k = 1; k <= 8; k++) {                      /* the logo fades in */
        uint64_t t = timer_us();
        draw_image(logo_x, logo_y, lk, k * 32);
        gfx_present();
        while (timer_us() - t < 22000)
            ;
    }
    if (h - mk->h - 24 > text_y + 40)
        draw_image((w - mk->w) / 2, h - mk->h - 24, mk, 256);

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
    if (what) {
        int i = 0;
        for (; what[i] && i < (int)sizeof status - 1; i++)
            status[i] = what[i];
        status[i] = 0;
        draw_text();
    }
    gfx_present();
}

void bootscreen_part(enum boot_part part)
{
    if (!active || part < 0 || part >= BOOT_NPARTS)
        return;
    int x = 22 + nparts * (ICON + ICON_GAP), y = screen.h - ICON - 22;
    if (x + ICON > screen.w / 2 - boot_maker.w / 2 - 16)
        return;                                         /* no room left of the wordmark */
    nparts++;
    draw_icon(x, y, boot_icons[part]);
    gfx_present();
}

void bootscreen_fonts_ready(void)
{
    if (!active)
        return;
    fonts_ready = true;
    draw_text();
    draw_version();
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
    if (storage.state == STORAGE_READY && !shown_storage) {
        shown_storage = true;
        bootscreen_part(BOOT_PART_STORAGE);
    }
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
