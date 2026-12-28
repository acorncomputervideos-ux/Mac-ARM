/* The Living Desktop: see living.h. Original code. */
#include "ui/living.h"
#include "ui/sky.h"
#include "ui/weather.h"
#include "ui/btfirm.h"
#include "clock.h"
#include "timezone.h"
#include "heap.h"
#include "kprintf.h"
#include "settings.h"
#include "timer.h"

static struct sky *sky;
static uint32_t *shown, *next;
static int kind;
static bool painting;
static uint64_t due;
static uint32_t rng = 0x2545f491;

/* on the glass: the first RUNS run down it, the rest hang there */
enum { DROPS = 60, RUNS = 4 };
static struct drop { int x, y, r, v, wait; } drops[DROPS];     /* x, y: 1/16 pixels; r: pixels */

static int rnd(int n)
{
    rng ^= rng << 13, rng ^= rng >> 17, rng ^= rng << 5;
    return (int)(rng % (uint32_t)n);
}

/* "desktop.living" = "1290 5": a minute and a SKY_ to hold it at, for pictures of it and tests */
void living_now(struct sky_when *t)
{
    int64_t utc = clock_utc();
    int la = 540, lo = 0, k = weather_kind(), z = clock_zone();
    bool place = weather_place(&la, &lo);
    uint32_t local = clock_now();
    int day = (int)(utc / 86400 % 1461);                /* of four years; near enough for the sun */
    memset(t, 0, sizeof *t);
    t->yday = day % 365;
    t->minute = place ? (int)(((utc / 60 + lo * 4 / 10) % 1440 + 1440) % 1440)
                      : (int)((local / 60 + 1440 - (zone_summer(z, utc) ? 60 : 0)) % 1440);
    t->lat = la / 10;
    t->drift = (uint32_t)utc;
    /* no weather to go by: mostly fine, some days cloudier */
    static const uint8_t made_up[] = { SKY_FAIR, SKY_CLEAR, SKY_FAIR, SKY_FAIR, SKY_CLOUDY, SKY_FAIR, SKY_CLEAR };
    t->kind = k >= 0 ? k : made_up[utc / 43200 * 5 % 7];
    const char *s = settings_get("desktop.living", "");
    if (*s >= '0' && *s <= '9') {
        int v[2] = { 0, 0 };
        for (int i = 0; *s && i < 2; s++)
            if (*s == ' ')
                i++;
            else
                v[i] = v[i] * 10 + *s - '0';
        t->minute = v[0] % 1440, t->kind = v[1] % SKY_KINDS;
    }
}

const uint32_t *living_pixels(void)
{
    if (shown)
        return shown;
    size_t n = (size_t)screen.w * (size_t)screen.h * 4;
    sky = sky_new(screen.w, screen.h);
    shown = kmalloc(n);
    next = kmalloc(n);
    if (!sky || !shown || !next) {
        living_stop();
        return NULL;
    }
    struct sky_when t;
    living_now(&t);
    uint64_t t0 = timer_us();
    sky_begin(sky, &t);
    while (!sky_more(sky, shown, 64))
        ;
    kind = t.kind;
    kprintf("living desktop: minute %d, sky %d, painted in %lu ms\n", t.minute, t.kind, (timer_us() - t0) / 1000);
    due = timer_us() + 60000000;
    painting = false;
    return shown;
}

void living_stop(void)
{
    sky_free(sky);
    kfree(shown);
    kfree(next);
    sky = NULL;
    shown = next = NULL;
    painting = false;
}

/* ---- on the glass ---- */
static bool wet(void) { return kind == SKY_RAIN || kind == SKY_THUNDER; }
static int runs(void) { return wet() ? RUNS : kind == SKY_SNOW ? RUNS : 0; }
static rect_t drop_rect(const struct drop *d)
{
    int h = wet() ? d->r * 3 : d->r * 2;
    return R(d->x / 16 - d->r, d->y / 16 - h / 2, d->r * 2, h);
}

static void drop_new(struct drop *d, bool runner, bool anywhere)
{
    d->r = runner ? wet() ? 5 + rnd(3) : 3 + rnd(3) : 2 + rnd(4);
    d->x = (d->r + rnd(screen.w - 2 * d->r)) * 16;
    d->y = (anywhere ? 30 + rnd(screen.h - 40) : 20) * 16;
    d->v = wet() ? 0 : 10 + rnd(14);
    d->wait = anywhere ? rnd(60) : 10 + rnd(150);
}

void living_drops(rect_t r)
{
    rect_t clip = gfx_get_clip();
    if (!shown || kind < SKY_RAIN)
        return;
    for (int i = 0; i < (wet() ? DROPS : RUNS); i++) {
        const struct drop *d = &drops[i];
        rect_t b = drop_rect(d);
        if (!d->r || b.x < 0 || b.y < r.y || b.x + b.w > screen.w || b.y + b.h > screen.h || b.x >= clip.x + clip.w || b.y >= clip.y + clip.h ||
            b.x + b.w <= clip.x || b.y + b.h <= clip.y)
            continue;
        uint32_t px[16 * 24];
        for (int y = 0; y < b.h; y++)
            for (int x = 0; x < b.w; x++) {
                uint32_t v = shown[(b.y + y) * screen.w + b.x + x];
                /* 0 in the middle to 256 at its edge */
                int dx = (2 * x + 1 - b.w) * 256 / b.w, dy = (2 * y + 1 - b.h) * 256 / b.h, e = (dx * dx + dy * dy) >> 8;
                int cover = MIN(MAX((288 - e) * 4, 0), 256);
                if (cover) {
                    int light;
                    uint32_t u = v;
                    if (wet()) {                /* the world upside down in it, light above, dark below */
                        int sy = MIN(MAX(b.y + b.h / 2 - dy * 90 / 256, 0), screen.h - 1), sx = MIN(MAX(b.x + b.w / 2 - dx * 60 / 256, 0), screen.w - 1);
                        u = shown[sy * screen.w + sx];
                        light = dy * 70 / 256 + (e > 190 ? -34 : 0) + (dx < -40 && dx > -150 && dy < -70 && dy > -190 ? 120 : 0) + 14;
                    } else {
                        light = 190;
                        cover = MIN(cover, MAX(256 - e, 0)) * 220 / 256;
                    }
                    uint32_t o = 0;
                    for (int s = 0; s < 24; s += 8) {
                        int c = MIN(MAX((int)(u >> s & 255) + light, 0), 255), w = (int)(v >> s & 255);
                        o |= (uint32_t)(w + (c - w) * cover / 256) << s;
                    }
                    v = o;
                }
                px[y * b.w + x] = v;
            }
        gfx_blit(b.x, b.y, b.w, b.h, px, b.w);
    }
}

static void drops_step(void (*repaint)(rect_t))
{
    static int last = -1;
    if (last != kind) {                         /* another weather: other drops */
        last = kind;
        for (int i = 0; i < DROPS; i++)
            drop_new(&drops[i], i < RUNS, true);
        if (kind >= SKY_RAIN)
            repaint(R(0, 0, screen.w, screen.h));
        return;
    }
    static int turn;
    for (int i = 0; i < runs(); i++) {
        struct drop *d = &drops[i];
        if (d->wait > 0) {
            d->wait--;
            continue;
        }
        rect_t a = drop_rect(d);
        if (wet()) {                            /* it hesitates, then slips on */
            if (rnd(26) == 0)
                d->wait = 5 + rnd(50), d->v = 0;
            d->v = MIN(d->v + 8, 150);
            d->y += d->v;
            d->x += rnd(7) * 4 - 12;
            for (int k = RUNS; k < DROPS; k++)  /* and takes others with it */
                if (ABS(drops[k].x - d->x) < (drops[k].r + d->r) * 16 && drops[k].y > a.y * 16 && drops[k].y < d->y + d->r * 16) {
                    rect_t g = drop_rect(&drops[k]);
                    drops[k].r = 0;
                    d->r = MIN(d->r + 1, 8);
                    repaint(g);
                }
        } else {
            d->y += d->v;
            d->x += rnd(9) * 2 - 8;
        }
        d->x = MIN(MAX(d->x, d->r * 16), (screen.w - d->r) * 16);
        bool gone = d->y > screen.h * 16;
        if (gone)
            drop_new(d, true, false);
        rect_t b = gone ? a : drop_rect(d);
        int x0 = MIN(a.x, b.x), y0 = MIN(a.y, b.y), x1 = MAX(a.x + a.w, b.x + b.w), y1 = MAX(a.y + a.h, b.y + b.h);
        repaint(R(x0, y0, x1 - x0, y1 - y0));
    }
    if (wet() && ++turn % 12 == 0) {            /* a new one hangs there */
        struct drop *d = &drops[RUNS + rnd(DROPS - RUNS)];
        if (!d->r) {
            drop_new(d, false, true);
            repaint(drop_rect(d));
        }
    }
}

void living_idle(void (*repaint)(rect_t r))
{
    static uint64_t tick;
    uint64_t t = timer_us();
    btfirm_idle();
    if (!shown || t < tick)
        return;
    tick = t + 45000;
    weather_idle();
    static char was[32];                        /* the setting changed */
    const char *s = settings_get("desktop.living", "");
    if (strcmp(s, was)) {
        ksnprintf(was, sizeof was, "%s", s);
        due = 0;
    }
    if (weather_changed())
        due = 0;
    if (!painting && t >= due) {
        struct sky_when w;
        living_now(&w);
        sky_begin(sky, &w);
        painting = true;
        due = t + 60000000;
    }
    if (painting) {
        bool done = false;
        while (!done && timer_us() - t < 3000)
            done = sky_more(sky, next, 2);
        if (done) {
            uint32_t *p = shown;
            shown = next, next = p;
            painting = false;
            struct sky_when w;
            living_now(&w);
            kind = w.kind;
            repaint(R(0, 0, screen.w, screen.h));
        }
        return;
    }
    if (kind >= SKY_RAIN)
        drops_step(repaint);
}
