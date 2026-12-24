/* Snow, fairy lights: see christmas.h. Original code and artwork. */
#include "ui/christmas.h"
#include "ui/wm.h"
#include "toolbox/menus.h"
#include "toolbox/windows.h"
#include "clock.h"
#include "heap.h"
#include "kprintf.h"
#include "settings.h"
#include "timer.h"

/* ---- when ---- */
int christmas_winter(uint32_t secs)
{
    uint32_t days = secs / 86400;               /* from 1 January 1904 */
    int y = 1904;
    for (;;) {
        uint32_t n = y % 4 == 0 && (y % 100 || y % 400 == 0) ? 366 : 365;
        if (days < n)
            return days >= n - 31 ? y : days < 6 ? y - 1 : 0;
        days -= n;
        y++;
    }
}

static int winter(void) { return clock_state() == CLOCK_GUESS ? 0 : christmas_winter(clock_now()); }

bool christmas_on(void)
{
    const char *s = settings_get("desktop.christmas", "auto");
    if (!strcmp(s, "on"))
        return true;
    int y = winter();
    char off[16];
    ksnprintf(off, sizeof off, "off %d", y);
    return y && strcmp(s, off);
}

void christmas_set_on(bool v)
{
    char s[16] = "auto";
    int y = winter();
    if (v && !y)
        ksnprintf(s, sizeof s, "on");
    else if (!v && y)
        ksnprintf(s, sizeof s, "off %d", y);
    settings_set("desktop.christmas", s);
    settings_save();
}

/* ---- the snow on things: a depth for every pixel along the top of each window, 1/8 pixels ---- */
enum { PILES = 24, WIDE = 2048, DEEP = 13, DROOP = 5, LIGHTS = 27, FLAKES = 30 };
static struct pile { WindowPtr of; rect_t r; bool seen; uint8_t deep[WIDE]; } *piles;      /* the first: the ground */
static struct { WindowPtr w; rect_t r; int pile; } win[PILES];          /* from the front */
static int nwin;
static struct flake { int x, y, v, sway; } fl[FLAKES];                  /* 1/16 pixels */
static struct { uint32_t *px; int16_t *lo, *hi; } maps[2];
static int mw, mh, shown_map;
static bool up;                                 /* on the screen */
static uint32_t rng = 0x5ca1ab1e;

static int rnd(int n)
{
    rng ^= rng << 13, rng ^= rng >> 17, rng ^= rng << 5;
    return (int)(rng % (uint32_t)MAX(n, 1));
}

static int bumps(int x, int k)                  /* 0..255, smooth along x */
{
    int v = 0;
    for (int o = 0; o < 2; o++) {
        int per = o ? 11 : 37, i = x / per, f = (x % per) * 256 / per;
        uint32_t a = (uint32_t)(i * 7919 + k * 104729 + o * 31) * 2654435761u >> 24, b = (uint32_t)((i + 1) * 7919 + k * 104729 + o * 31) * 2654435761u >> 24;
        f = f * f * (768 - 2 * f) >> 16;
        v += (int)(a * (uint32_t)(256 - f) + b * (uint32_t)f) >> 8;
    }
    return v / 2;
}

static int most(const struct pile *p, int x)    /* how deep it can get there */
{
    int edge = MIN(x, p->r.w - 1 - x), k = (int)(p->of >> 4) & 63, deep = 26 + bumps(x, k) * 70 / 255;
    return edge < 0 ? 0 : edge < 12 && p->of ? deep * (edge + 2) / 14 : deep;
}

static void settle(struct pile *p, int x, int r, int more)
{
    for (int i = MAX(x - r, 0); i <= MIN(x + r, MIN(p->r.w, WIDE) - 1); i++) {
        int m = most(p, i), d = p->deep[i] + more * (r + 1 - ABS(i - x)) / (r + 1);
        if (p->deep[i] < m)
            p->deep[i] = (uint8_t)MIN(d, m);
    }
}

static void find_windows(void)
{
    nwin = 0;
    for (int i = 1; i < PILES; i++)
        piles[i].seen = false;
    for (WindowPtr w = wm_first_window(); w && nwin < PILES - 1; w = wm_next_window(w)) {
        if (!wm_is_visible(w))
            continue;
        Rect f;
        if (!wm_frame(w, &f))
            GetRegionBounds(wm_structure(w), &f);
        rect_t r = R(f.left, f.top, f.right - f.left, f.bottom - f.top);
        int at = 0;
        for (int i = 1; i < PILES && !at; i++)
            if (piles[i].of == w)
                at = i;
        for (int i = 1; i < PILES && !at; i++)
            if (!piles[i].of) {
                at = i;
                memset(piles[i].deep, 0, WIDE);
                piles[i].of = w;
                piles[i].r = r;
            }
        struct pile *p = &piles[at];
        if (at) {
            if (r.w != p->r.w)                          /* made another size: what is past the end is gone */
                for (int i = MAX(r.w, 0); i < WIDE; i++)
                    p->deep[i] = 0;
            if (ABS(r.x - p->r.x) + ABS(r.y - p->r.y) > 40)     /* a jolt: half of it comes off */
                for (int i = 0; i < WIDE; i++)
                    p->deep[i] = (uint8_t)(p->deep[i] * (90 + bumps(i, 3) / 2) >> 8);
            p->seen = true;
            p->r = r;
        }
        win[nwin].w = w, win[nwin].r = r, win[nwin++].pile = at;
    }
    for (int i = 1; i < PILES; i++)
        if (!piles[i].seen)
            piles[i].of = 0;
}

/* ---- the picture of it, laid over the screen ---- */
static uint32_t *px;
static int16_t *lo, *hi;
static void put(int x, int y, uint32_t c)
{
    if (x < 0 || y < MENU_H || x >= mw || y >= mh)
        return;
    px[y * mw + x] = c;
    lo[y] = (int16_t)MIN(lo[y], x);
    hi[y] = (int16_t)MAX(hi[y], x + 1);
}

static void hole(rect_t r)
{
    for (int y = MAX(r.y, MENU_H); y < MIN(r.y + r.h, mh); y++) {
        int a = MAX(r.x, lo[y]), b = MIN(r.x + r.w, hi[y]);
        if (a < b)
            memset(&px[y * mw + a], 0, (size_t)(b - a) * 4);
    }
}

static const uint32_t bulb_on[5] = { 0xff4a4a, 0xffc83c, 0x4be06a, 0x4aa8ff, 0xf06ae8 }, bulb_off[5] = { 0x8c2626, 0x8a6a22, 0x22703a, 0x245a90, 0x7c3678 };
static int hang(int x)                          /* the wire: loops of 112 */
{
    int d = x % 112 - 56;
    return MENU_H + 9 - d * d * 9 / (56 * 56);
}
static void lights(int beat)
{
    for (int x = 0; x < mw; x++) {
        int y = hang(x), z = hang(x + 1);
        for (int j = MIN(y, z); j <= MAX(y, z); j++)
            put(x, j, 0xff1f3a28), put(x, j + 1, 0x90122418);
    }
    for (int i = 0, x = 14; x < mw; i++, x += 28) {
        int y = hang(x) + 2, c = i % 5;
        bool on = beat % 8 < 4 ? (i + beat) % 2 : beat % 8 < 6 ? (i / 2 + beat) % 2 : true;
        if (on)                                         /* its glow */
            for (int j = -8; j <= 8; j++)
                for (int k = -8; k <= 8; k++) {
                    int d = j * j + k * k;
                    if (d < 64)
                        put(x + k, y + 6 + j, (uint32_t)(100 - d * 100 / 64) << 24 | bulb_on[c]);
                }
        static const char *const shape[11] = { ".sss.", ".sss.", ".ccc.", "ccccc", "chccc", "chccc", "ccccc", "ccccc", ".ccc.", ".ccc.", "..c.." };
        for (int j = 0; j < 11; j++)
            for (int k = 0; k < 5; k++) {
                char s = shape[j][k];
                if (s != '.')
                    put(x - 2 + k, y + j, 0xff000000 | (s == 's' ? 0x2c5a3c : s == 'h' ? (on ? 0xffffff : 0xb8b0b8) : on ? bulb_on[c] : bulb_off[c]));
            }
    }
}

static void bank(const struct pile *p)
{
    for (int i = MAX(0, -p->r.x); i < MIN(p->r.w, WIDE); i++) {
        int d = p->deep[i], x = p->r.x + i;
        if (d < 2)
            continue;
        int n = d >> 3, droop = p->of ? MIN(DROOP, d * bumps(i, 9) / 4200 + (d > 12)) : 0;
        put(x, p->r.y - n - 1, (uint32_t)(90 + (d & 7) * 20) << 24 | 0xa4b8da);     /* an edge, to show on something pale */
        for (int j = -n; j < droop; j++)
            put(x, p->r.y + j, j == droop - 1 && n ? 0xff9fb6d6 : j >= 0 ? 0xffc9d8ee : j >= -2 ? 0xffe2ebf7 : 0xffffffff);
    }
}

static void paint(int beat)
{
    int k = !shown_map;
    px = maps[k].px, lo = maps[k].lo, hi = maps[k].hi;
    for (int y = 0; y < mh; y++) {
        if (hi[y] > lo[y])
            memset(&px[y * mw + lo[y]], 0, (size_t)(hi[y] - lo[y]) * 4);
        lo[y] = (int16_t)mw, hi[y] = 0;
    }
    lights(beat);
    bank(&piles[0]);
    for (int i = nwin - 1; i >= 0; i--) {               /* from the back */
        hole(win[i].r);
        if (win[i].pile && win[i].r.y > MENU_H + 6)
            bank(&piles[win[i].pile]);
    }
    gfx_frost_set(px, lo, hi);
    shown_map = k;
}

static void spoil(rect_t r) { gfx_mark_dirty(R(r.x, r.y - DEEP, r.w, DEEP + DROOP)); }

/* ---- the snow that falls ---- */
static const int8_t sway[16] = { 0, 3, 6, 7, 8, 7, 6, 3, 0, -3, -6, -7, -8, -7, -6, -3 };
static void new_flake(struct flake *f, bool anywhere)
{
    f->x = rnd(mw) * 16;
    f->y = (anywhere ? MENU_H + rnd(mh - MENU_H) : MENU_H - rnd(30)) * 16;
    f->v = 18 + rnd(30);
    f->sway = rnd(256);
}

static bool inside(rect_t r, int x, int y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }

static void fall(void)
{
    static struct gfx_flake out[FLAKES];
    int n = 0;
    for (int i = 0; i < FLAKES; i++) {
        struct flake *f = &fl[i];
        int was = f->y / 16;
        f->y += f->v;
        f->sway += 3;
        f->x += sway[f->sway / 8 & 15] / 2;
        int x = f->x / 16, y = f->y / 16;
        for (int k = 0; k < nwin; k++)
            if (inside(win[k].r, x, y)) {               /* the one it meets first is the one in front */
                if (was <= win[k].r.y && win[k].pile)
                    settle(&piles[win[k].pile], x - win[k].r.x, 7, 9);
                new_flake(f, false);
                break;
            }
        if (f->y / 16 >= mh - 3) {
            settle(&piles[0], x, 9, 9);
            new_flake(f, false);
        }
        x = f->x / 16, y = f->y / 16;
        if (y > MENU_H + 2)
            out[n++] = (struct gfx_flake){ (int16_t)x, (int16_t)y, (uint8_t)(f->v > 40 ? 2 : f->v > 28 ? 1 : 0) };
    }
    gfx_flakes_set(out, n);
}

void christmas_tread(int x, int y)
{
    if (!up)
        return;
    for (int i = 0; i <= nwin; i++) {
        struct pile *p = i < nwin ? &piles[win[i].pile] : &piles[0];
        if (ABS(p->r.y - y) > 2 || x < p->r.x || x >= p->r.x + p->r.w)
            continue;
        for (int k = MAX(x - p->r.x - 12, 0); k < MIN(x - p->r.x + 12, MIN(p->r.w, WIDE)); k++)
            p->deep[k] = MIN(p->deep[k], 10);
        return;
    }
}

static void clear(void)
{
    if (!up)
        return;
    up = false;
    gfx_frost_set(NULL, NULL, NULL);
    gfx_flakes_set(NULL, 0);
    gfx_mark_dirty(R(0, 0, screen.w, screen.h));
}

static bool ready(void)
{
    if (!piles)
        piles = kzalloc(sizeof *piles * PILES);
    if (piles && mw == screen.w && mh == screen.h)
        return true;
    if (!piles || (mw && !up && !maps[0].px))
        return false;
    clear();
    mw = screen.w, mh = screen.h;
    for (int i = 0; i < 2; i++) {
        kfree(maps[i].px), kfree(maps[i].lo);
        maps[i].px = kzalloc((size_t)mw * (size_t)mh * 4);
        maps[i].lo = kzalloc(sizeof(int16_t) * 2 * (size_t)mh);
        maps[i].hi = maps[i].lo ? maps[i].lo + mh : NULL;
    }
    if (!maps[0].px || !maps[1].px || !maps[0].lo || !maps[1].lo) {
        for (int i = 0; i < 2; i++) {
            kfree(maps[i].px), kfree(maps[i].lo);
            maps[i].px = NULL, maps[i].lo = maps[i].hi = NULL;
        }
        kprintf("christmas: no memory for the snow\n");
        return false;
    }
    memset(piles, 0, sizeof *piles * PILES);
    piles[0].r = R(0, mh, mw, 1);
    for (int i = 0; i < FLAKES; i++)
        new_flake(&fl[i], true);
    return true;
}

void christmas_idle(void)
{
    static uint64_t next, deeper, looked;
    static uint32_t key;
    static bool on;
    static int beat;
    uint64_t t = timer_us();
    if (t < next)
        return;
    next = t + 50000;
    if (t >= looked) {                                  /* (the settings are a file's worth of words) */
        looked = t + 1000000;
        on = christmas_on();
    }
    if (!on || mm_bar_hidden() || !ready()) {
        clear();
        looked = MIN(looked, t + 1000000);
        return;
    }
    static struct { rect_t r; } old[PILES];
    int nold = nwin;
    for (int i = 0; i < nold; i++)
        old[i].r = win[i].r;
    find_windows();
    fall();
    uint32_t k = 2166136261u;
    for (int i = 0; i < nwin; i++) {
        const int v[5] = { win[i].r.x, win[i].r.y, win[i].r.w, win[i].r.h, win[i].pile };
        for (int q = 0; q < 5; q++)
            k = (k ^ (uint32_t)v[q]) * 16777619u;
    }
    bool moved = k != key || nold != nwin || !up, more = t >= deeper;
    int now = (int)(t / 700000);
    if (!moved && !more && now == beat)
        return;
    if (more) {
        deeper = t + 1200000;
        for (int i = 0; i < PILES; i++)
            if (!i || piles[i].of)
                for (int x = 0; x < MIN(piles[i].r.w, WIDE); x++)
                    if (piles[i].deep[x] < most(&piles[i], x))
                        piles[i].deep[x]++;
    }
    paint(now);
    if (moved || now != beat)
        gfx_mark_dirty(R(0, MENU_H, mw, LIGHTS));
    if (moved || more) {
        spoil(piles[0].r);
        for (int i = 0; i < nwin; i++)
            spoil(win[i].r);
        for (int i = 0; moved && i < nold; i++)
            spoil(old[i].r);
    }
    key = k, beat = now, up = true;
}
