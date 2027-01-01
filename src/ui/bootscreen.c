/*
 * The start-up screen (original code). First, for a moment, a happy
 * computer on a grey screen (hello(), below). The artwork is the project's own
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
#include "mmio.h"
#include "kprintf.h"
#include "sched.h"
#include "storage.h"
#include "timer.h"
#include "version.h"
#include "toolbox/quickdraw.h"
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

/* At night the window is dark glass: the picture goes on it clear, its
 * words (from the line `words` down) light where they were dark. */
static uint32_t night_word(uint32_t c)
{
    int r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255, hi = MAX(r, MAX(g, b)), lo = MIN(r, MIN(g, b));
    return hi - lo < 40 ? 0xf4f2ff - (uint32_t)lo / 2 * 0x10101 : hi < 190 ? mix(c, 0xffffff, 150, 255) : c;
}

static void image_over(const struct boot_image *im, int x, int y, uint32_t bg, int words)
{
    static uint32_t row[256];
    bool night = qd_is_night();
    struct rle_reader c = { im->rle, 0, 0, 0 }, a = { im->alpha, 0, 0, 0 };
    for (int line = 0; line < im->h; line++) {
        for (int i = 0; i < im->w; i++) {
            uint32_t col = im->palette[rle_next(&c)];
            int al = rle_next(&a);
            if (night)
                row[i] = (uint32_t)(255 - al) << 24 | ((line >= words ? night_word(col) : col) & 0xffffff);
            else
                row[i] = al ? mix(bg, col, al, 255) : bg;
        }
        (night ? ui_blit_keyed : ui_blit)(x, y + line, im->w, 1, row, im->w);
    }
}

void bootscreen_about_logo(int x, int y, uint32_t bg) { image_over(&about_lockup, x, y, bg, about_lockup.h * 66 / 100); }

void bootscreen_maker_size(int *w, int *h)
{
    *w = boot_maker.w;
    *h = boot_maker.h;
}

void bootscreen_maker(int x, int y, uint32_t bg) { image_over(&boot_maker, x, y, bg, 0); }

/* The logo for the welcome (1.9): BOOT_LOGO_W by BOOT_LOGO_H, 0xAARRGGBB. */
void bootscreen_logo(uint32_t *px)
{
    const struct boot_image *im = &boot_lockup;
    struct rle_reader c = { im->rle, 0, 0, 0 }, a = { im->alpha, 0, 0, 0 };
    for (int i = 0; i < im->w * im->h; i++) {
        uint32_t col = im->palette[rle_next(&c)] & 0xffffff;
        px[i] = (uint32_t)rle_next(&a) << 24 | col;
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

/* ---- Hello: a happy computer on a grey screen, before the logo (0.74) ----
 * In the spirit of the classic Mac's start-up face, but Ninefold's own
 * drawing (a monitor on a stand, with a keyboard and an antenna), made
 * for this project; no Apple artwork. # outline, . case, g shade,
 * w screen, o light, p cheeks. */
static const char *const hello_art[32] = {
    "                      ##        ",
    "                     #oo#       ",
    "                     #oo#       ",
    "                      ##        ",
    "                     #          ",
    "     ######################     ",
    "    #......................#    ",
    "   #.......................g#   ",
    "   #...##################..g#   ",
    "   #..#wwwwwwwwwwwwwwwwww#.g#   ",
    "   #..#wwwwwwwwwwwwwwwwww#.g#   ",
    "   #..#wwww##wwwwww##wwww#.g#   ",
    "   #..#wwww##wwwwww##wwww#.g#   ",
    "   #..#wwwwwwwwwwwwwwwwww#.g#   ",
    "   #..#wwpw#wwwwwwww#wpww#.g#   ",
    "   #..#wwwww#wwwwww#wwwww#.g#   ",
    "   #..#wwwwww######wwwwww#.g#   ",
    "   #..#wwwwwwwwwwwwwwwwww#.g#   ",
    "   #..#wwwwwwwwwwwwwwwwww#.g#   ",
    "   #...##################..g#   ",
    "   #....................o..g#   ",
    "    #gggggggggggggggggggggg#    ",
    "     ######################     ",
    "             #....#             ",
    "             #....#             ",
    "   ##########################   ",
    "  #..........................#  ",
    "  #.#.#.#.#.#.#.#.#.#.#.#.#..#  ",
    "  #..#.#.#.#.#.#.#.#.#.#.#...#  ",
    "  #.......gggggggggggg.......#  ",
    "   ##########################   ",
    "                                ",
};
#define HELLO_GREY 0xc9c9cf

/* The asleep palette (0.75), for the goodbye screen: moonlit and dim. */
static bool hello_night;
#define NIGHT_TOP    0x0c0f22
#define NIGHT_BOTTOM 0x262448

static uint32_t hello_colour(char c)
{
    if (hello_night)
        switch (c) {
        case '#': return 0x070914;
        case '.': return 0x7c81a6;
        case 'g': return 0x4e5379;
        case 'w': return 0x2b3160;        /* the screen, off */
        case 'o': return 0x5f6488;        /* its light, off */
        case 'p': return 0x8a6584;
        case 'l': return 0xaeb6e6;        /* closed eyes */
        default:  return 0;               /* not drawn */
        }
    switch (c) {
    case '#': return 0x000000;
    case '.': return 0xeeeeee;
    case 'g': return 0x999999;
    case 'w': return 0xffffff;
    case 'o': return 0x5ac86e;
    case 'p': return 0xf096aa;
    default:  return HELLO_GREY;
    }
}

/* Each art pixel as an s x s square; blink: the eyes as closed lids.
 * At night the background is left as it is. */
static void hello_draw(int x0, int y0, int s, bool blink)
{
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++) {
            char c = hello_art[y][x];
            bool eye = (x == 11 || x == 12 || x == 19 || x == 20) && (y == 11 || y == 12);
            if (eye && blink)
                c = y == 12 ? (hello_night ? 'l' : '#') : 'w';
            if (hello_night && c == ' ')
                continue;
            gfx_fill(R(x0 + x * s, y0 + y * s, s, s), hello_colour(c));
        }
}

static void hello_wait(uint64_t us)
{
    uint64_t t = timer_us();
    while (timer_us() - t < us)
        ;
}

static void hello(void)
{
    int w = screen.w, h = screen.h;
    int s = (w < h ? w : h) / 240;          /* 3 at 1024 x 768, 4 at 1080 lines */
    if (s < 2)
        s = 2;
    int x0 = (w - 32 * s) / 2, y0 = (h - 32 * s) / 2 - 16;
    gfx_fill(R(0, 0, w, h), HELLO_GREY);
    hello_draw(x0, y0, s, false);
    gfx_present();
    hello_wait(700000);
    hello_draw(x0, y0, s, true);            /* a wink of both eyes */
    gfx_present();
    hello_wait(140000);
    hello_draw(x0, y0, s, false);
    gfx_present();
    hello_wait(600000);
}

void bootscreen_begin(void)
{
    int w = screen.w, h = screen.h;
    hello();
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

/* ---- Goodbye (0.75): restarting and shutting down ----
 * The logo comes back on the start-up screen's gradient with what is
 * happening under it; to restart, that is all. To shut down, the logo
 * fades, the light goes to a night sky, and the happy computer from
 * start-up sleeps under the message, with Z's rising from it. */

static uint32_t night_at(int x, int y)
{
    (void)x;
    return mix(NIGHT_TOP, NIGHT_BOTTOM, y, screen.h > 1 ? screen.h - 1 : 1);
}

/* The whole screen at step k of n between the day and night backgrounds. */
static void dusk(int k, int n)
{
    static uint32_t row[2048];
    if (screen.w > 2048)
        return;
    for (int y = 0; y < screen.h; y++) {
        uint32_t n0 = night_at(0, y);
        for (int x = 0; x < screen.w; x++)
            row[x] = mix(bg_at(x, y), n0, k, n);
        gfx_blit(0, y, screen.w, 1, row, screen.w);
    }
}

/* A few stars, the same each time (a small LCG), away from the middle. */
static void stars(int avoid_y0, int avoid_y1)
{
    uint32_t seed = 0x9e3779b9u;
    int n = screen.w * screen.h / 9000;
    for (int i = 0; i < n; i++) {
        seed = seed * 1664525u + 1013904223u;
        int x = (int)(seed >> 8) % screen.w;
        seed = seed * 1664525u + 1013904223u;
        int y = (int)(seed >> 8) % screen.h;
        seed = seed * 1664525u + 1013904223u;
        int b = 90 + (int)(seed >> 24) % 150;
        if (y > avoid_y0 && y < avoid_y1 && x > screen.w / 4 && x < screen.w * 3 / 4)
            continue;
        uint32_t c = mix(night_at(x, y), 0xe8ecff, b, 255);
        gfx_fill(R(x, y, 1, 1), c);
        if (b > 210) {                                  /* the brightest twinkle */
            uint32_t h = mix(night_at(x, y), 0xe8ecff, b / 3, 255);
            gfx_fill(R(x - 1, y, 1, 1), h);
            gfx_fill(R(x + 1, y, 1, 1), h);
            gfx_fill(R(x, y - 1, 1, 1), h);
            gfx_fill(R(x, y + 1, 1, 1), h);
        }
    }
}

/* A crescent moon centred at cx, cy, radius r, with a soft halo: the
 * disc less a disc shifted to the lower left, edges smoothed by 4x4
 * samples. */
static void moon(int cx, int cy, int r)
{
    int ox = -r * 2 / 5, oy = r / 4, hr = r * 2;
    for (int y = cy - hr; y <= cy + hr; y++)
        for (int x = cx - hr; x <= cx + hr; x++) {
            int lit = 0;
            for (int k = 0; k < 16; k++) {
                int sx = (x - cx) * 4 + (k & 3) * 1 - 1, sy = (y - cy) * 4 + (k >> 2) - 1;
                int in = sx * sx + sy * sy <= 16 * r * r;
                int bx = sx - ox * 4, by = sy - oy * 4;
                int out = bx * bx + by * by <= 16 * r * r * 81 / 100;
                lit += in && !out;
            }
            int d2 = (x - cx) * (x - cx) + (y - cy) * (y - cy);
            uint32_t c = night_at(x, y);
            if (d2 < hr * hr)                           /* the halo */
                c = mix(c, 0x3a3f6e, (hr * hr - d2) * 64 / (hr * hr), 255);
            if (lit)
                c = mix(c, 0xf1ecd2, lit * 255 / 16, 255);
            gfx_fill(R(x, y, 1, 1), c);
        }
}

/* A "Z" of size z (pixels a side), stroke s, at x, y, faded by t/255. */
static void zed(int x, int y, int z, int s, int t)
{
    uint32_t c = mix(night_at(x, y), 0xc9cff5, t, 255);
    gfx_fill(R(x, y, z, s), c);
    gfx_fill(R(x, y + z - s, z, s), c);
    for (int i = s; i < z - s; i += s)
        gfx_fill(R(x + z - s - i, y + i, s, s), c);          /* the diagonal */
}

static void goodbye_logo(const char *what)
{
    const struct boot_image *lk = &boot_lockup;
    int top = (screen.h - lk->h - 60) / 2 - 24;
    logo_x = (screen.w - lk->w) / 2;
    logo_y = top < 10 ? 10 : top;
    glow_cx = screen.w / 2;
    glow_cy = logo_y + lk->h / 2;
    glow_r2 = (lk->w * 9 / 10) * (lk->w * 9 / 10);
    gfx_shadows_show(false);
    gfx_cursor_show(false);
    paint_bg(R(0, 0, screen.w, screen.h));
    for (int k = 1; k <= 8; k++) {
        uint64_t t = timer_us();
        draw_image(logo_x, logo_y, lk, k * 32);
        gfx_present();
        while (timer_us() - t < 22000)
            ;
    }
    gfx_text((screen.w - gfx_text_width(what)) / 2, logo_y + lk->h + 34, what, BOOT_SOFT);
    gfx_present();
}

void bootscreen_restarting(void)
{
    goodbye_logo("Restarting...");
    hello_wait(700000);
}

/* An update is being put in place: a bar under the logo. */
void bootscreen_installing(int done, int total)
{
    if (!total) {
        goodbye_logo("Installing the update. Please leave the computer on...");
        return;
    }
    int w = 240, x = (screen.w - w) / 2, y = logo_y + boot_lockup.h + 64;
    gfx_fill(R(x, y, w, 8), night_at(x, y));
    gfx_frame(R(x, y, w, 8), BOOT_SOFT);
    gfx_fill(R(x + 2, y + 2, (w - 4) * done / total, 4), BOOT_SOFT);
    gfx_present();
}

/* Off: a reset with the boot partition set to 63, which tells the
 * Raspberry Pi's firmware not to start again but to switch off (as Linux
 * does it). On a Raspberry Pi 400 its power key then starts it. */
static void power_off(void) __attribute__((noreturn));
static void power_off(void)
{
    const uint32_t PM = 0x100000, RSTC = PM + 0x1c, RSTS = PM + 0x20, WDOG = PM + 0x24, PASS = 0x5a000000;
    kprintf("Switching off.\n");
    thread_sleep_ms(50);
    mmio_write(RSTS, PASS | (mmio_read(RSTS) & 0xfffaaau) | 0x555);
    mmio_write(WDOG, PASS | 10);
    mmio_write(RSTC, PASS | (mmio_read(RSTC) & ~0x30u) | 0x20);
    for (;;)
        __asm__ volatile("wfe");
}

void bootscreen_goodbye(void)
{
    const struct boot_image *lk = &boot_lockup;
    goodbye_logo("Shutting down...");
    hello_wait(800000);
    for (int k = 7; k >= 0; k--) {                      /* the logo fades */
        uint64_t t = timer_us();
        paint_bg(R(0, logo_y + lk->h + 20, screen.w, 40));
        draw_image(logo_x, logo_y, lk, k * 32);
        gfx_present();
        while (timer_us() - t < 22000)
            ;
    }
    for (int k = 1; k <= 12; k++) {                     /* dusk */
        dusk(k, 12);
        gfx_present();
    }

    int w = screen.w, h = screen.h;
    int sc = (w < h ? w : h) / 240;
    if (sc < 2)
        sc = 2;
    int x0 = (w - 32 * sc) / 2, y0 = h / 2 - 32 * sc + 10;
    const char *msg = "It is now safe to switch off your computer.";
    const char *sub = "The power key starts it again: Fn and F10 on a Raspberry Pi 400.";
    int msg_y = y0 + 32 * sc + 34;
    stars(y0 - 80, msg_y + 50);
    moon(w * 4 / 5, h / 5, (w < h ? w : h) / 28);
    hello_night = true;
    hello_draw(x0, y0, sc, true);                       /* asleep */
    gfx_text((w - gfx_text_width(msg)) / 2, msg_y, msg, 0xdfe3fb);
    gfx_text((w - gfx_text_width(sub)) / 2, msg_y + 24, sub, 0x6f7398);
    gfx_present();
    kprintf("%s\n", msg);

    /* Z's rise from the corner of the screen, one after another, until
     * the power goes off. */
    int zx = x0 + 27 * sc, zy = y0 + 4 * sc;
    rect_t area = R(zx, zy - 22 * sc, 18 * sc, 24 * sc);
    for (uint32_t frame = 0; frame < 210; frame++) {        /* 7 seconds */
        uint64_t t = timer_us();
        for (int y = area.y; y < area.y + area.h; y++)
            gfx_fill(R(area.x, y, area.w, 1), night_at(0, y));
        hello_draw(x0, y0, sc, true);                   /* the antenna may be under the area */
        for (int i = 0; i < 3; i++) {
            int age = (int)((frame + (uint32_t)i * 40) % 120);       /* 0..119, about 4 s each */
            int z = sc * 3 + age * sc / 30;
            int x = zx + age * sc / 10, y = zy - age * sc / 6 - z;
            int fade = age < 20 ? age * 12 : age > 90 ? (119 - age) * 8 : 240;
            if (y > area.y && x + z < area.x + area.w)
                zed(x, y, z, sc > 2 ? sc / 2 + 1 : 1, fade);
        }
        gfx_present();
        while (timer_us() - t < 33000)
            ;
    }
    power_off();
}
