/* The clock on the desktop: see widget.h. Original code and drawing. */
#include "ui/widget.h"
#include "ui/sky.h"
#include "ui/weather.h"
#include "ui/wm.h"
#include "toolbox/theme.h"
#include "toolbox/quickdraw.h"
#include "toolbox/utils.h"
#include "clock.h"
#include "timezone.h"
#include "settings.h"
#include "timer.h"
#include "kprintf.h"

enum { W = WIDGET_W, FACE = 78, SMALL = 46, TOP = 102, ROW = 88, H = TOP + ROW };
_Static_assert(H == WIDGET_H, "widget.h");
static int on = -1, px_x = -1, px_y = -1;
static int city[WIDGET_CITIES], ncity;
static uint32_t base[W * H], card[W * H];       /* without the second hand, and with it */
static int64_t made_minute = -1, made_second = -1;
static uint32_t made_look;
static char made_weather[128];

static int number(const char **s)
{
    int n = 0;
    while (**s == ' ')
        (*s)++;
    if (**s < '0' || **s > '9')
        return -1;
    while (**s >= '0' && **s <= '9' && n < 100000)
        n = n * 10 + *(*s)++ - '0';
    return n;
}

static void load(void)
{
    if (on >= 0)
        return;
    on = strcmp(settings_get("desktop.clock", "on"), "off") != 0;
    const char *p = settings_get("desktop.clock.at", "");
    px_x = number(&p);
    px_y = number(&p);
    p = settings_get("desktop.clock.cities", "newyork delhi sydney");
    while (*p && ncity < WIDGET_CITIES) {
        char id[24];
        int n = 0;
        for (; *p && *p != ' '; p++)
            if (n < (int)sizeof id - 1)
                id[n++] = *p;
        id[n] = 0;
        while (*p == ' ')
            p++;
        int z = zone_find(id);
        if (z >= 0 && !widget_city(z))
            city[ncity++] = z;
    }
}

bool widget_on(void) { load(); return on; }
static int height(void) { return ncity ? H : TOP; }

void widget_save(void)
{
    char v[96] = "";
    int n = 0;
    settings_set("desktop.clock", on ? "on" : "off");
    for (int i = 0; i < ncity; i++)
        n += ksnprintf(v + n, sizeof v - (size_t)n, "%s%s", i ? " " : "", zone_id(city[i]));
    settings_set("desktop.clock.cities", ncity ? v : "none");
    if (px_x >= 0) {
        ksnprintf(v, sizeof v, "%d %d", px_x, px_y);
        settings_set("desktop.clock.at", v);
    }
    settings_save();
}

void widget_set_on(bool v) { load(); on = v; widget_save(); }

rect_t widget_rect(void)
{
    if (!widget_on())
        return R(0, 0, 0, 0);
    int h = height(), x = px_x >= 0 ? px_x : screen.w - 130 - W, y = px_x >= 0 ? px_y : MENU_H + 16;
    return R(MAX(MIN(x, screen.w - W), 0), MAX(MIN(y, screen.h - h), MENU_H + 1), W, h);
}

void widget_move(int x, int y)
{
    px_x = MAX(MIN(x, screen.w - W), 0);
    px_y = MAX(MIN(y, screen.h - height()), MENU_H + 1);
}

bool widget_city(int z)
{
    for (int i = 0; i < ncity; i++)
        if (city[i] == z)
            return true;
    return false;
}

void widget_toggle_city(int z)
{
    load();
    int k = 0;
    while (k < ncity && city[k] != z)
        k++;
    bool had = k < ncity;
    if (had || ncity == WIDGET_CITIES) {                /* that one goes, or the oldest */
        for (int i = had ? k : 0; i < ncity - 1; i++)
            city[i] = city[i + 1];
        ncity--;
    }
    if (!had)
        city[ncity++] = z;
    made_minute = -1;
    widget_save();
}

void widget_city_name(int z, char *out, int cap)        /* (in Mac Roman, as all that gfx_text draws) */
{
    int n = 0;
    for (const char *s = zone_name(z); *s && *s != ',' && n < cap - 1; s++)
        out[n++] = *s;
    out[n] = 0;
}

/* ---- drawing, with smooth edges, in sixteenths of a pixel ---- */
static int root(int64_t v)
{
    int64_t r = 0;
    for (int64_t b = 1 << 14; b; b >>= 1)
        if ((r + b) * (r + b) <= v)
            r += b;
    return (int)r;
}

static void dab(int x, int y, uint32_t c, int cover)    /* cover: sixteenths */
{
    if (x >= 0 && y >= 0 && x < W && y < H && cover > 0)
        base[y * W + x] = theme_mix(base[y * W + x], c, MIN(cover, 16) * 16);
}

/* A line with round ends, r thick on either side; a dot, if it is short. */
static void stroke(uint32_t *to, int x0, int y0, int x1, int y1, int r, uint32_t c)
{
    int64_t dx = x1 - x0, dy = y1 - y0, len = dx * dx + dy * dy;
    int l = (MIN(x0, x1) - r) / 16 - 1, t = (MIN(y0, y1) - r) / 16 - 1;
    int rr = (MAX(x0, x1) + r) / 16 + 1, b = (MAX(y0, y1) + r) / 16 + 1;
    for (int y = MAX(t, 0); y <= MIN(b, H - 1); y++)
        for (int x = MAX(l, 0); x <= MIN(rr, W - 1); x++) {
            int64_t px = x * 16 + 8 - x0, py = y * 16 + 8 - y0, k = len ? px * dx + py * dy : 0;
            k = k < 0 ? 0 : k > len ? len : k;
            int64_t ex = len ? px - dx * k / len : px, ey = len ? py - dy * k / len : py;
            int in = r + 8 - root(ex * ex + ey * ey);
            if (in > 0)
                to[y * W + x] = theme_mix(to[y * W + x], c, MIN(in, 16) * 16);
        }
}
void widget_stroke(uint32_t *to, int x0, int y0, int x1, int y1, int r, uint32_t c) { stroke(to, x0, y0, x1, y1, r, c); }
static void disc(int x, int y, int r, uint32_t c) { stroke(base, x, y, x, y, r, c); }

static int turn(int k)                                  /* the sine of k sixtieths of a turn, times 4096 */
{
    static const int16_t q[16] = { 0, 428, 852, 1266, 1666, 2048, 2408, 2741, 3044, 3314, 3547, 3742, 3896, 4006, 4074, 4096 };
    k = (k % 60 + 60) % 60;
    return k <= 15 ? q[k] : k <= 30 ? q[30 - k] : k <= 45 ? -q[k - 30] : -q[60 - k];
}
static void hand(uint32_t *to, int cx, int cy, int at, int back, int len, int r, uint32_t c)
{
    int s = turn(at), o = turn(at + 15);
    stroke(to, cx - s * back / 4096, cy + o * back / 4096, cx + s * len / 4096, cy - o * len / 4096, r, c);
}

/* A clock's face at x, y, d pixels across; by night a small one is dark. */
static void face(int x, int y, int d, int hour, int minute, bool dark)
{
    int cx = x * 16 + d * 8, cy = y * 16 + d * 8, r = d * 8;
    uint32_t paper = dark ? 0x27304e : 0xfbfbf6, ink = dark ? 0xe8ecff : 0x23283a;
    disc(cx, cy + 16, r + 4, 0x0c1020);
    disc(cx, cy, r, dark ? 0x8a94c0 : 0xc4c8d4);
    disc(cx, cy, r - 20, paper);
    bool big = d > 60;
    for (int i = 0; i < 60; i += big ? 1 : 5) {
        int s = turn(i), o = turn(i + 15), out = r - 40, in = out - (i % 15 == 0 ? r / 6 : i % 5 == 0 ? r / 9 : 8);
        if (!big && i % 15)
            continue;
        stroke(base, cx + s * in / 4096, cy - o * in / 4096, cx + s * out / 4096, cy - o * out / 4096, i % 5 ? 4 : big ? 12 : 9,
               i % 5 ? theme_mix(paper, ink, 110) : ink);
    }
    hand(base, cx, cy, hour % 12 * 5 + minute / 12, r / 9, r * 9 / 20, big ? 34 : 22, ink);
    hand(base, cx, cy, minute, r / 9, r * 7 / 10, big ? 24 : 16, ink);
    disc(cx, cy, big ? 48 : 28, ink);
}

static void cloud(int x, int y, uint32_t c)             /* about 26 x 16 */
{
    disc(x + 6 * 16, y + 11 * 16, 5 * 16, c);
    disc(x + 12 * 16, y + 7 * 16, 7 * 16, c);
    disc(x + 20 * 16, y + 10 * 16, 6 * 16, c);
    stroke(base, x + 6 * 16, y + 13 * 16, x + 20 * 16, y + 13 * 16, 3 * 16, c);
}
static void sun(int x, int y, int r)
{
    for (int i = 0; i < 60; i += 5)
        stroke(base, x + turn(i) * (r + 48) / 4096, y - turn(i + 15) * (r + 48) / 4096, x + turn(i) * (r + 88) / 4096, y - turn(i + 15) * (r + 88) / 4096, 12, 0xffc83c);
    disc(x, y, r, 0xffc83c);
    disc(x - r / 5, y - r / 5, r * 2 / 3, 0xffdc6e);
}
static void outside(int kind, bool night, int px, int py)       /* 32 x 28 */
{
    int x = px * 16, y = py * 16;
    if (kind == SKY_CLEAR || kind == SKY_FAIR) {
        int cx = x + (kind == SKY_CLEAR ? 16 : 19) * 16, cy = y + (kind == SKY_CLEAR ? 14 : 10) * 16;
        if (night) {
            disc(cx, cy, 9 * 16, 0xf4ecc8);
            disc(cx - 40, cy + 20, 26, 0xdcd2a8);
            disc(cx + 50, cy - 40, 18, 0xdcd2a8);
        } else {
            sun(cx, cy, (kind == SKY_CLEAR ? 7 : 6) * 16);
        }
        if (kind == SKY_FAIR)
            cloud(x, y + 9 * 16, 0xf2f5ff);
        return;
    }
    if (kind == SKY_FOG) {
        for (int i = 0; i < 4; i++)
            stroke(base, x + (4 + i % 2 * 4) * 16, y + (6 + i * 6) * 16, x + (24 + i % 2 * 4) * 16, y + (6 + i * 6) * 16, 18, 0xc4ccdc);
        return;
    }
    cloud(x + 7 * 16, y, 0x9aa6c0);
    cloud(x + 16, y + 2 * 16, kind == SKY_CLOUDY ? 0xf2f5ff : 0xd4dcec);
    for (int i = 0; i < 3 && kind != SKY_CLOUDY; i++) {
        int dx = x + (7 + i * 7) * 16, dy = y + (22 + i % 2 * 2) * 16;
        if (kind == SKY_SNOW)
            disc(dx, dy, 26, 0xffffff);
        else if (kind == SKY_THUNDER && i == 1) {
            stroke(base, dx + 32, dy - 48, dx - 24, dy + 8, 18, 0xffd84a);
            stroke(base, dx - 24, dy + 8, dx + 32, dy + 8, 14, 0xffd84a);
            stroke(base, dx + 32, dy + 8, dx - 16, dy + 72, 18, 0xffd84a);
        } else
            stroke(base, dx + 12, dy - 24, dx - 12, dy + 40, 16, 0x6cb8ff);
    }
}

static void clipped(int x, int y, const char *s, int most, uint32_t c, bool middle)
{
    char t[64];
    ksnprintf(t, sizeof t, "%s", s);
    size_t n = strlen(t);
    while (n > 1 && gfx_text_width(t) > most) {
        t[--n] = 0;
    }
    gfx_text(middle ? x + (most - gfx_text_width(t)) / 2 : x, y, t, c);
}

static void make(void)
{
    static const char days[7][4] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
    static const char months[12][10] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
    DateTimeRec d;
    char t[64];
    SecondsToDate(clock_now(), &d);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
            base[y * W + x] = theme_mix(0x303a60, 0x151a30, y * 256 / H);
    face(12, 12, FACE, d.hour, d.minute, false);
    int kind = weather_kind();
    bool night = d.hour < 6 || d.hour >= 20;
    if (kind >= 0)
        outside(kind, night, 104, 56);
    if (ncity)
        for (int x = 12; x < W - 12; x++)
            dab(x, TOP - 1, 0xffffff, 3);
    int64_t utc = clock_utc();
    int mins[WIDGET_CITIES], cell = (W - 12) / MAX(ncity, 1);
    for (int i = 0; i < ncity; i++) {
        int64_t local = utc + zone_offset(city[i], utc);
        mins[i] = (int)(((local / 60) % 1440 + 1440) % 1440);
        int hr = mins[i] / 60;
        face(6 + i * cell + (cell - SMALL) / 2, TOP + 6, SMALL, hr, mins[i] % 60, hr < 7 || hr >= 19);
    }
    gfx_offscreen_begin(base, W, H);
    clock_text(clock_now(), t, sizeof t, false);
    gfx_text(104, 14, t, 0xffffff);
    ksnprintf(t, sizeof t, "%s %d %s", days[(d.dayOfWeek + 6) % 7], d.day, months[(d.month + 11) % 12]);
    clipped(104, 32, t, W - 114, 0xb8c4ec, false);
    if (kind >= 0) {
        int c10;
        const char *word = weather_now(&c10);
        ksnprintf(t, sizeof t, "%d\xA1", (c10 + (c10 < 0 ? -5 : 5)) / 10);
        gfx_text(142, 56, t, 0xffffff);
        clipped(142, 72, word, W - 150, 0xb8c4ec, false);
    } else {
        clipped(104, 56, weather_town()[0] ? "Asking for the" : "Click to choose", W - 114, 0x8c98c4, false);
        clipped(104, 72, weather_town()[0] ? "weather\xC9" : "a town\xC9", W - 114, 0x8c98c4, false);
    }
    for (int i = 0; i < ncity; i++) {
        char name[32];
        widget_city_name(city[i], name, sizeof name);
        clipped(6 + i * cell + 2, TOP + 6 + SMALL + 5, name, cell - 4, 0xffffff, true);
        bool h24 = clock_24h();
        int hr = mins[i] / 60, mn = mins[i] % 60;
        if (h24)
            ksnprintf(t, sizeof t, "%d:%02d", hr, mn);
        else
            ksnprintf(t, sizeof t, "%d:%02d %s", (hr + 11) % 12 + 1, mn, hr < 12 ? "AM" : "PM");
        clipped(6 + i * cell + 2, TOP + 6 + SMALL + 19, t, cell - 4, 0xb8c4ec, true);
    }
    gfx_offscreen_end();
}

static void bring_up_to_date(void)
{
    uint32_t now = clock_now(), look = (uint32_t)LOOK * 4 + clock_24h();
    if (made_minute != now / 60 || made_look != look || strcmp(made_weather, weather_text())) {
        made_minute = now / 60;
        made_look = look;
        ksnprintf(made_weather, sizeof made_weather, "%s", weather_text());
        made_second = -1;
        make();
    }
    if (made_second != now) {
        made_second = now;
        memcpy(card, base, sizeof card);
        int c = 12 * 16 + FACE * 8, s = (int)(now % 60);
        hand(card, c, c, s, FACE * 3 / 2, FACE * 13 / 2, 9, 0xe0402c);
        stroke(card, c, c, c, c, 34, 0xe0402c);
    }
}

void widget_draw(void)
{
    rect_t r = widget_rect(), clip = gfx_get_clip();
    int x0 = MAX(r.x, clip.x), y0 = MAX(r.y, clip.y), x1 = MIN(r.x + r.w, clip.x + clip.w), y1 = MIN(r.y + r.h, clip.y + clip.h);
    if (x0 >= x1 || y0 >= y1)
        return;
    bring_up_to_date();
    int round = ROUNDED ? 14 : 10;
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++) {
            int i = x - r.x, j = y - r.y, a = theme_cover(i, j, r.w, r.h, round);
            if (!a)
                continue;
            uint32_t c = card[j * W + i], under = gfx_get_pixel(x, y);
            if (theme_cover(i - 1, j - 1, r.w - 2, r.h - 2, round - 1) < 256)
                c = theme_mix(c, 0xffffff, 60);                 /* a thin light edge */
            gfx_pixel(x, y, theme_mix(under, c, a * 232 / 256));
        }
}

bool widget_idle(void)
{
    if (!widget_on())
        return false;
    weather_idle();
    return made_second != clock_now() || strcmp(made_weather, weather_text());
}
