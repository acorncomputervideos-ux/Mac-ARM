/*
 * The screen savers and Sleep (0.72, 0.82; docs/DESKTOP.md). Original
 * code: stars flying out from the middle of the screen, with the time
 * drifting past; a fish tank; and the desktop itself melting. Sleep is
 * the same with nothing drawn.
 *
 * Settings: "desktop.saver" = minutes without input before the saver
 * starts (default 10; 0 or "off": never); "desktop.saverkind" = stars,
 * fish, melt or any.
 */
#include "ui/saver.h"
#include "ui/pet.h"
#include "gfx/gfx.h"
#include "toolbox/eventmgr.h"
#include "toolbox/utils.h"
#include "clock.h"
#include "heap.h"
#include "kprintf.h"
#include "sched.h"
#include "settings.h"
#include "timer.h"

#define NSTARS 180
#define SCALE 4                         /* the clock's pixels */

static uint32_t rng = 0x9E3779B9u;
static int rnd(int n)                   /* 0..n-1 */
{
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return (int)(rng % (uint32_t)n);
}

struct star { int32_t x, y, vx, vy; int px, py; };    /* 1/256 pixel, from the middle */

static void star_new(struct star *s, bool anywhere)
{
    do {
        s->vx = rnd(513) - 256;
        s->vy = rnd(513) - 256;
    } while (s->vx * s->vx + s->vy * s->vy < 40 * 40);
    s->x = s->y = 0;
    int steps = anywhere ? rnd(60) : 0;     /* at the start: spread out already */
    for (int i = 0; i < steps; i++) {
        s->x += s->vx;
        s->y += s->vy;
        s->vx += s->vx / 24;
        s->vy += s->vy / 24;
    }
    s->px = s->py = -1;
}

static color_t grey(int v) { v = v < 0 ? 0 : v > 255 ? 255 : v; return (color_t)(v << 16 | v << 8 | v); }

static void clock_string(char *buf, int n)
{
    DateTimeRec d;
    SecondsToDate(clock_now(), &d);
    if (clock_24h())
        ksnprintf(buf, (size_t)n, "%d:%02d", d.hour, d.minute);
    else
        ksnprintf(buf, (size_t)n, "%d:%02d", (d.hour + 11) % 12 + 1, d.minute);
}

/* The time, SCALE times its size, with (x, y) its top left. Returns its size. */
static rect_t draw_big_time(int x, int y)
{
    static uint32_t px[200 * 24];
    char t[16];
    clock_string(t, sizeof t);
    int w = gfx_text_width(t) + 2, h = gfx_font_height();
    if (w > 200) w = 200;
    if (h > 24) h = 24;
    rect_t scratch = R(0, 0, w, h);             /* drawn small in the corner, read back, then cleared */
    gfx_fill(scratch, 0);
    gfx_text(1, 0, t, 0xffffff);
    gfx_save(scratch, px);
    gfx_fill(scratch, 0);
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            int v = (int)(px[j * w + i] & 0xff);
            color_t c = (color_t)((v * 0x90 / 255) << 16 | (v * 0xB8 / 255) << 8 | v);
            gfx_fill(R(x + i * SCALE, y + j * SCALE, SCALE, SCALE), c);
        }
    return R(x, y, w * SCALE, h * SCALE);
}

/* ---- stars ---- */
static struct star st[NSTARS];
static int clock_x, clock_y, clock_dx, clock_dy;
static rect_t clock_was;
static uint64_t clock_moved;

static void stars_start(void)
{
    gfx_fill(R(0, 0, screen.w, screen.h), 0);
    for (int i = 0; i < NSTARS; i++)
        star_new(&st[i], true);
    clock_x = screen.w / 3;
    clock_y = screen.h / 3;
    clock_dx = clock_dy = 1;
    clock_was = R(0, 0, 0, 0);
}

static void stars_step(void)
{
    int W = screen.w, H = screen.h;
    for (int i = 0; i < NSTARS; i++) {
        struct star *s = &st[i];
        if (s->px >= 0)
            gfx_fill(R(s->px, s->py, 2, 2), 0);
        s->x += s->vx;
        s->y += s->vy;
        s->vx += s->vx / 24;
        s->vy += s->vy / 24;
        int x = W / 2 + s->x / 256, y = H / 2 + s->y / 256;
        if (x < 0 || y < 0 || x >= W - 1 || y >= H - 1) {
            star_new(s, false);
            continue;
        }
        int sp = (s->vx < 0 ? -s->vx : s->vx) + (s->vy < 0 ? -s->vy : s->vy);
        gfx_fill(R(x, y, sp > 1500 ? 2 : 1, sp > 1500 ? 2 : 1), grey(60 + sp / 12));
        s->px = x;
        s->py = y;
    }
    if (timer_us() - clock_moved > 100000) {    /* the clock drifts ten pixels a second */
        clock_moved = timer_us();
        clock_x += clock_dx;
        clock_y += clock_dy;
        if (clock_x < 0 || clock_x + clock_was.w >= W) clock_dx = -clock_dx;
        if (clock_y < 0 || clock_y + clock_was.h >= H) clock_dy = -clock_dy;
    }
    if (clock_was.w)
        gfx_fill(clock_was, 0);
    clock_was = draw_big_time(clock_x, clock_y);
}

/* ---- the fish tank ---- */
/* About a sine: a full turn is 256, one is 4096. */
static int wave(int a)
{
    int h = a & 127, v = h * (128 - h);
    return (a & 128) ? -v : v;
}
static color_t mix(color_t a, color_t b, int t)         /* t 0..256 */
{
    int r = (int)(a >> 16 & 255) + ((int)(b >> 16 & 255) - (int)(a >> 16 & 255)) * t / 256;
    int g = (int)(a >> 8 & 255) + ((int)(b >> 8 & 255) - (int)(a >> 8 & 255)) * t / 256;
    int u = (int)(a & 255) + ((int)(b & 255) - (int)(a & 255)) * t / 256;
    return (color_t)(r << 16 | g << 8 | u);
}
static void dot(int x, int y, color_t c)
{
    if (x >= 0 && y >= 0 && x < screen.w && y < screen.h)
        screen.px[(size_t)y * screen.stride + x] = gfx_native_color(c);
}
static int root(int v)
{
    int r = 0;
    for (int b = 1 << 14; b; b >>= 1)
        if ((r + b) * (r + b) <= v)
            r += b;
    return r;
}

static uint32_t *tank;                  /* the water, the sand and what stands on it: a whole screen */
enum { NFISH = 14, NBUBBLES = 40, NWEEDS = 16 };
static struct fish { int x, y, v, len, kind, phase, home; } fish[NFISH];        /* x, y: 1/16 px */
static struct { int x, y, r, phase; } bubble[NBUBBLES];
static struct { int x, h, phase; color_t c; } weed[NWEEDS];
static uint32_t tank_t;
static const struct { color_t back, belly, band; uint8_t stripes, tall; } breeds[] = {
    { 0xf07820, 0xffc060, 0xffffff, 3, 46 }, { 0x2860d8, 0x70b0ff, 0xffe060, 1, 40 }, { 0xf0c820, 0xfff0a0, 0x303048, 2, 62 },
    { 0xc03068, 0xff90b0, 0xc03068, 0, 36 }, { 0x208878, 0x80e8c0, 0x105048, 4, 34 }, { 0x8850c8, 0xd8b0ff, 0xf8a030, 1, 54 },
};

static void ball(int cx, int cy, int rx, int ry, color_t top, color_t low)
{
    for (int y = -ry; y <= ry; y++) {
        int w = rx * root((ry * ry - y * y) * 256 / MAX(ry * ry, 1)) / 16;
        color_t c = mix(top, low, (y + ry) * 256 / (2 * ry + 1));
        for (int x = -w; x <= w; x++)
            dot(cx + x, cy + y, c);
    }
}

static bool fish_start(void)
{
    int W = screen.w, H = screen.h, floor = H - 90;
    tank = kmalloc((size_t)W * (size_t)H * 4);
    if (!tank)
        return false;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int sand = floor + wave(x / 3) / 400 + wave(x / 7 + 60) / 300;
            color_t c;
            if (y < sand) {
                c = mix(0x48b8e0, 0x082858, y * 256 / floor);
                int ray = wave((x + y / 2) / 3) + wave((x + y / 2) / 5 + 90);   /* light from above */
                if (ray > 3000)
                    c = mix(c, 0xd0f4ff, (ray - 3000) * (floor - y) / floor / 70);
            } else {
                c = mix(0xd8c090, 0x806040, MIN((y - sand) * 256 / 90, 256));
                if (!rnd(9))
                    c = mix(c, rnd(2) ? 0xfff0d0 : 0x604020, 90);
            }
            dot(x, y, c);
        }
    for (int i = 0; i < 9; i++) {           /* pebbles */
        int r = 7 + rnd(16), g = 90 + rnd(70);
        ball(rnd(W), floor + 26 + rnd(40), r * 3 / 2, r, grey(g + 40), grey(g - 40));
    }
    for (int k = 0; k < 2; k++) {           /* a sunken arch: two pillars and a lintel, a little askew */
        int x = W * 2 / 3 + k * 90;
        for (int y = floor - 100 + k * 8; y < floor + 24; y++)
            for (int u = 0; u < 24; u++)
                dot(x + u + (y - floor) / 24, y, mix(0xc8c8b8, 0x505860, u * 10 + (u % 6 == 0 ? 50 : 0) > 256 ? 256 : u * 10 + (u % 6 == 0 ? 16 : 0)));
    }
    for (int y = 0; y < 20; y++)
        for (int x = -14; x < 132; x++)
            dot(W * 2 / 3 + x - 4, floor - 118 + y + x / 16, mix(0xd0d0c0, 0x606868, y * 12));
    for (int y = 0; y < H; y++)
        memcpy(tank + (size_t)y * W, screen.px + (size_t)y * screen.stride, (size_t)W * 4);
    for (int i = 0; i < NFISH; i++) {
        fish[i].x = rnd(W) * 16;
        fish[i].len = 34 + rnd(i < 3 ? 120 : 50);
        fish[i].home = 70 + rnd(floor - 170);
        fish[i].v = (10 + rnd(26)) * (rnd(2) ? 1 : -1);
        fish[i].kind = i % (int)ARRAY_SIZE(breeds);
        fish[i].phase = rnd(256);
    }
    for (int i = 0; i < NBUBBLES; i++) {
        bubble[i].x = rnd(W);
        bubble[i].y = rnd(floor);
        bubble[i].r = 2 + rnd(5);
        bubble[i].phase = rnd(256);
    }
    for (int i = 0; i < NWEEDS; i++) {
        weed[i].x = (i < NWEEDS / 2 ? 40 : W * 4 / 5) + rnd(W / 7);
        weed[i].h = 90 + rnd(190);
        weed[i].phase = rnd(256);
        weed[i].c = mix(0x208040, 0x80b030, rnd(256));
    }
    return true;
}

static void draw_fish(const struct fish *f)
{
    int L = f->len, tall = L * breeds[f->kind].tall / 100 / 2, dir = f->v > 0 ? 1 : -1;
    int beat = (int)tank_t * (8 + (f->v > 0 ? f->v : -f->v) / 4) + f->phase;
    int cx = f->x / 16, cy = f->y / 16;
    color_t back = breeds[f->kind].back, belly = breeds[f->kind].belly, band = breeds[f->kind].band;
    /* u: 0 at the nose, 256 at the end of the body, 340 at the tail's tip */
    for (int i = 0; i < L * 340 / 256; i++) {
        int u = i * 256 / L, half, x = cx + dir * (L / 2 - i);
        int bend = wave(beat - u / 2) * u / 256 * L / 90000;            /* the tail end swings */
        if (u < 256) {
            half = tall * root(65536 - (u - 110) * (u - 110) * 65536 / (u < 110 ? 110 * 110 + 1 : 150 * 150)) / 256;
        } else {
            half = tall * (24 + (u - 250) * 2) / 256 + 1;
        }
        int fin = u > 90 && u < 200 ? tall * wave((u - 90) * 128 / 110) / 4096 / 3 : 0;
        for (int y = -half - fin; y <= half; y++) {
            color_t c = mix(back, belly, (y + half) * 256 / (2 * half + 1));
            if (y < -half || u >= 256)
                c = mix(back, 0x000000, (i % 3) * 30);
            else if (breeds[f->kind].stripes && u > 60 && (u - 60) * breeds[f->kind].stripes / 196 != (u - 60 + 34) * breeds[f->kind].stripes / 196)
                c = mix(band, 0x000000, (y + half) * 60 / (2 * half + 1));
            if (y == -half || y == half)
                c = mix(c, 0x102030, 110);
            dot(x, cy + y + bend, c);
        }
    }
    int ex = cx + dir * (L / 2 - L * 40 / 256), ey = cy - tall / 4, r = MAX(L / 22, 2);
    ball(ex, ey, r, r, 0xffffff, 0xe0e8f0);
    ball(ex + dir * r / 3, ey, MAX(r / 2, 1), MAX(r / 2, 1), 0x101018, 0x101018);
}

static void fish_step(void)
{
    int W = screen.w, H = screen.h, floor = H - 90;
    tank_t++;
    for (int y = 0; y < H; y++)
        memcpy(screen.px + (size_t)y * screen.stride, tank + (size_t)y * W, (size_t)W * 4);
    for (int i = 0; i < NWEEDS; i++)
        for (int y = 0; y < weed[i].h; y++) {
            int x = weed[i].x + wave((int)tank_t + weed[i].phase + y / 2) * y / 60000, w = 1 + (weed[i].h - y) / 30 + (y / 9 % 2) * 2;
            color_t c = mix(mix(weed[i].c, 0x083020, 120), weed[i].c, y * 256 / weed[i].h);
            for (int k = -w; k <= w; k++)
                dot(x + k, floor + 30 + i % 4 * 6 - y, k == 0 ? mix(c, 0xffffff, 40) : c);
        }
    for (int i = 0; i < NFISH; i++) {
        struct fish *f = &fish[i];
        f->x += f->v;
        f->y = (f->home + wave((int)tank_t / 2 + f->phase) / 200) * 16;
        int edge = f->len * 16;
        if ((f->v > 0 && f->x > W * 16 + edge) || (f->v < 0 && f->x < -edge)) {
            f->v = -f->v;                       /* back the other way, somewhere else */
            f->home = 70 + rnd(floor - 170);
        } else if (!rnd(1500) && f->x > edge && f->x < W * 16 - edge) {
            f->v = -f->v;
        }
        draw_fish(f);
    }
    for (int i = 0; i < NBUBBLES; i++) {
        bubble[i].y -= 1 + bubble[i].r / 3;
        if (bubble[i].y < 4) {
            bubble[i].y = floor - rnd(20);
            bubble[i].x = i % 3 ? W * 2 / 3 + 60 + rnd(12) : rnd(W);    /* most come up under the arch */
        }
        int r = bubble[i].r, x = bubble[i].x + wave((int)tank_t * 3 + bubble[i].phase) / 1000, y = bubble[i].y;
        for (int v = -r; v <= r; v++)
            for (int u = -r; u <= r; u++) {
                int d = u * u + v * v;
                if (d <= r * r && d > (r - 1) * (r - 1))
                    dot(x + u, y + v, 0xc8f0ff);
            }
        dot(x - r / 2, y - r / 2, 0xffffff);
    }
    gfx_mark_dirty(R(0, 0, W, H));
}

/* ---- melting: strips of the screen slip down, further and further ---- */
static int melt_t;
static void melt_step(const uint32_t *whole)
{
    int W = screen.w, H = screen.h, S = screen.stride;
    if (++melt_t > 1500) {                      /* most of a minute: it wells up again from the bottom */
        int rows = (melt_t - 1500) * 12;
        for (int y = MAX(H - rows, 0); y < MIN(H - rows + 12, H); y++)
            memcpy(screen.px + (size_t)y * S, whole + (size_t)y * W, (size_t)W * 4);
        if (rows > H + 600)
            melt_t = 0;
        gfx_mark_dirty(R(0, 0, W, H));
        return;
    }
    for (int k = 0; k < 24 + melt_t / 20; k++) {
        int w = 6 + rnd(40), x = rnd(W + w) - w, y = rnd(H), h = 30 + rnd(H / 2), by = 1 + rnd(3 + melt_t / 300);
        int x1 = MAX(x, 0), x2 = MIN(x + w, W), y2 = MIN(y + h, H - 1);
        for (int j = y2; j - by >= y; j--)
            memcpy(screen.px + (size_t)j * S + x1, screen.px + (size_t)(j - by) * S + x1, (size_t)(x2 - x1) * 4);
    }
    gfx_mark_dirty(R(0, 0, W, H));
}

static const char *const kinds[SAVER_KINDS] = { "stars", "fish", "melt", "edwin", "any" };
static const char *const names[SAVER_KINDS] = { "Stars", "Fish Tank", "Melting Desktop", "Edwin on the Rooftops",
                                                "A Different One Each Time" };
const char *saver_name(int kind) { return names[kind]; }
int saver_kind(void)
{
    const char *v = settings_get("desktop.saverkind", "stars");
    for (int i = 0; i < SAVER_KINDS; i++)
        if (!strcmp(v, kinds[i]))
            return i;
    return SAVER_STARS;
}
void saver_choose(int kind)
{
    if (kind >= 0 && kind < SAVER_KINDS) {
        settings_set("desktop.saverkind", kinds[kind]);
        settings_save();
    }
}

/* The saver has a picture of its own to draw in, and the screen's stays as
 * the programs have it: they go on meanwhile (music plays, files come,
 * people are heard), and draw there unseen (1.8.4). Before, all of them
 * stood still, and what was playing fell silent. */
static void run(bool sleep)
{
    int W = screen.w, H = screen.h;
    size_t bytes = (size_t)W * (size_t)H * 4;
    uint32_t *saved = kmalloc(bytes);
    if (!saved) {
        kprintf("saver: no memory to keep the screen\n");
        return;
    }
    for (int j = 0; j < H; j++)
        memcpy(saved + (size_t)j * W, screen.px + (size_t)j * screen.stride, (size_t)W * 4);
    uint32_t *theirs = screen.px, *ours = screen.mac_order ? kmalloc((size_t)screen.stride * (size_t)H * 4) : NULL;
    pet_hide();
    gfx_shadows_show(false);
    gfx_cursor_show(false);
    gfx_clip_reset();
    rng ^= (uint32_t)timer_us();
    if (!rng)
        rng = 1;
    int kind = saver_kind();
    if (kind == SAVER_ANY)
        kind = rnd(SAVER_ANY);
    if (ours) {
        memcpy(ours, theirs, (size_t)screen.stride * (size_t)H * 4);
        screen.px = ours;
    }
    melt_t = 0;
    if (sleep)
        gfx_fill(R(0, 0, W, H), 0);
    else if (kind == SAVER_FISH && !fish_start())
        kind = SAVER_STARS;
    if (!sleep && kind == SAVER_EDWIN) {
        tank = kmalloc(edwinsaver_size());
        if (tank)
            edwinsaver_start(tank, rng);
        else
            kind = SAVER_STARS;
    }
    if (!sleep && kind == SAVER_STARS)
        stars_start();
    uint32_t seen = em_input_count();
    int rest = 5;
    EventRecord e;
    em_deaf(true);
    for (;;) {
        gfx_present();
        if (ours) {
            uint64_t end = timer_us() + (sleep ? 100000 : rest * 1000);
            screen.px = theirs;
            gfx_hold(true);
            do {
                em_rest((uint32_t)MAX((int64_t)(end - timer_us()) / 1000, 1));
            } while (em_input_count() == seen && timer_us() < end);
            gfx_hold(false);
            screen.px = ours;
        } else {
            thread_sleep_ms(sleep ? 100 : (uint32_t)rest);
        }
        EventAvail(updateMask, &e);             /* collects input */
        if (em_input_count() != seen)
            break;
        uint64_t t = timer_us();
        if (sleep)
            ;
        else if (kind == SAVER_FISH)
            fish_step();
        else if (kind == SAVER_MELT)
            melt_step(saved);
        else if (kind == SAVER_EDWIN)
            edwinsaver_step();
        else
            stars_step();
        int took = (int)((timer_us() - t) / 1000);
        rest = MAX(33 - took, 5);
    }
    em_deaf(false);
    screen.px = theirs;
    while (Button())                            /* the click that woke it is not a click */
        EventAvail(everyEvent, &e);
    FlushEvents(everyEvent, 0);
    if (!ours)
        for (int j = 0; j < H; j++)
            memcpy(screen.px + (size_t)j * screen.stride, saved + (size_t)j * W, (size_t)W * 4);
    kfree(ours);
    kfree(saved);
    kfree(tank);
    tank = NULL;
    gfx_mark_dirty(R(0, 0, W, H));
    gfx_shadows_show(true);
    gfx_cursor_show(true);
    gfx_present();
}

void saver_run(bool sleep)
{
    kprintf("saver: %s\n", sleep ? "sleep" : "screen saver");
    run(sleep);
    kprintf("saver: woken\n");
}

int saver_minutes(void)
{
    const char *v = settings_get("desktop.saver", "10");
    int n = 0;
    for (; *v >= '0' && *v <= '9'; v++)
        n = n * 10 + (*v - '0');
    return n;                                   /* "off": 0 */
}

void saver_set_minutes(int m)
{
    char v[12];
    ksnprintf(v, sizeof v, m > 0 ? "%d" : "off", m);
    settings_set("desktop.saver", v);
    settings_save();
}

/* ---- small pictures of them ---- */
void saver_picture(int kind, uint32_t *px, int w, int h)
{
    uint32_t keep = rng;
    rng = 0x51ed270b;
    if (kind == SAVER_ANY) {                    /* a quarter of the room for each */
        uint32_t *one = kmalloc((size_t)(w * h) * 4);
        for (int k = 0; one && k < SAVER_ANY; k++) {
            saver_picture(k, one, w, h);
            for (int y = 0; y < h / 2; y++)
                for (int x = 0; x < w / 2; x++)
                    px[(y + k / 2 * (h / 2)) * w + x + k % 2 * (w / 2)] = one[y * 2 * w + x * 2];
        }
        kfree(one);
    } else if (kind == SAVER_EDWIN) {
        void *m = kmalloc(edwinsaver_size());
        if (m)
            edwinsaver_picture(m, px, w, h);
        kfree(m);
    } else if (kind == SAVER_FISH) {
        static const uint8_t at[5][4] = { { 60, 40, 22, 1 }, { 150, 66, 30, 0 }, { 84, 92, 16, 2 }, { 40, 118, 12, 3 }, { 168, 116, 18, 1 } };
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                int sand = h - 18 + wave(x) / 1500;
                px[y * w + x] = y < sand ? mix(0x48b8e0, 0x082858, y * 256 / h) : mix(0xd8c090, 0x907048, (y - sand) * 10);
            }
        for (int x = 6; x < w; x += 5 + rnd(30))
            for (int y = 0, up = 20 + rnd(50); y < up; y++)
                px[(h - 12 - y) * w + MIN(MAX(x + wave(y * 4 + x) / 1400, 0), w - 1)] = 0x3c9040;
        for (int i = 0; i < 5; i++) {
            int L = at[i][2], dir = i & 1 ? -1 : 1, b = at[i][3];
            for (int u = -L; u < L * 3 / 2; u++) {
                int half = u < L ? L / 2 * root(65536 - u * u * 65536 / (L * L)) / 256 : (u - L) * 3 / 4 + 1;
                for (int v = -half; v <= half; v++) {
                    int x = at[i][0] * w / 208 - dir * u, y = at[i][1] * h / 156 + v;
                    if (x >= 0 && x < w && y >= 0 && y < h)
                        px[y * w + x] = u == -L / 2 && v == -L / 8 ? 0 : (u + L) % 12 > 8 && u < L ? breeds[b].band : mix(breeds[b].back, breeds[b].belly, (v + half) * 256 / (2 * half + 1));
                }
            }
        }
    } else if (kind == SAVER_MELT) {
        for (int x = 0, down = 0, n = 0; x < w; x++, n--) {
            if (!n)
                n = 4 + rnd(12), down = rnd(h / 2);
            for (int y = 0; y < h; y++) {
                int v = y > down ? y - down : y * 12 / (down + 1);
                bool win = x > w / 5 && x < w * 3 / 4 && v > h / 5 && v < h * 3 / 5;
                px[y * w + x] = v < 11 ? 0xe4e4e4 : v == 11 ? 0x222222 : win ? (v < h / 5 + 10 ? 0xb8b8c8 : 0xffffff) : mix(0xe8e4f4, 0x6a3ab0, v * 256 / h);
            }
        }
    } else {
        memset(px, 0, (size_t)(w * h) * 4);
        for (int i = 0; i < 120; i++) {
            int x = rnd(w - 1), y = rnd(h - 1), far = MAX(ABS(x - w / 2) * h / w, ABS(y - h / 2)) * 400 / h;
            px[y * w + x] = grey(70 + far);
            if (far > 130)
                px[y * w + x + 1] = px[(y + 1) * w + x] = px[(y + 1) * w + x + 1] = grey(70 + far);
        }
    }
    rng = keep;
}

bool saver_idle(void)
{
    static uint32_t seen;
    static uint64_t since;
    uint32_t c = em_input_count();
    uint64_t now = timer_us();
    if (c != seen || !since) {
        seen = c;
        since = now;
        return false;
    }
    int m = saver_minutes();
    if (m > 0 && now - since >= (uint64_t)m * 60 * 1000000 && !Button()) {
        saver_run(false);
        seen = em_input_count();
        since = timer_us();
        return true;
    }
    return false;
}
