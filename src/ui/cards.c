/* The widgets on the desktop: see cards.h. Original code and drawing. */
#include "ui/cards.h"
#include "ui/pet.h"
#include "ui/widget.h"
#include "ui/wm.h"
#include "toolbox/agenda.h"
#include "toolbox/nfsys.h"
#include "toolbox/theme.h"
#include "clock.h"
#include "heap.h"
#include "settings.h"
#include "timer.h"
#include "vfs.h"
#include "kprintf.h"

enum { W = WIDGET_W, MOST = WIDGET_H, GAP = 10, LINE = 16 };
static const struct { const char *id, *name; int h; } kind[CARDS] = {
    { "diary", "Next in the Diary", 92 }, { "playing", "What's Playing", 74 }, { "edwin", "How Hungry Edwin Is", 92 }, { "notes", "Notes", 146 },
};
static struct { bool on; int x, y; bool stale, tell; } it[CARDS];
static uint32_t px[CARDS][W * MOST];
static bool loaded;
static int over = -1;
static uint32_t made_look;

static void spoil(int k) { it[k].stale = it[k].tell = true; }    /* make it anew, and ask for it to be shown */
static bool same(const char *a, const char *b, int n)
{
    for (int i = 0; i < n; i++)
        if (a[i] != b[i])
            return false;
    return !b[n];
}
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
    if (loaded)
        return;
    loaded = true;
    for (const char *p = settings_get("desktop.widgets", "diary playing edwin notes"); *p;) {
        int n = 0;
        while (p[n] && p[n] != ' ')
            n++;
        for (int k = 0; k < CARDS; k++)
            if (same(p, kind[k].id, n))
                it[k].on = true;
        p += n + (p[n] == ' ');
    }
    for (int k = 0; k < CARDS; k++) {
        char key[40];
        ksnprintf(key, sizeof key, "desktop.widget.%s", kind[k].id);
        const char *p = settings_get(key, "");
        it[k].x = number(&p), it[k].y = number(&p);
        spoil(k);
    }
}
void cards_save(void)
{
    char v[64] = "", key[40];
    int n = 0;
    for (int k = 0; k < CARDS; k++) {
        if (it[k].on)
            n += ksnprintf(v + n, sizeof v - (size_t)n, "%s%s", n ? " " : "", kind[k].id);
        if (it[k].y < 0)
            continue;
        char at[32];
        ksnprintf(key, sizeof key, "desktop.widget.%s", kind[k].id);
        ksnprintf(at, sizeof at, "%d %d", it[k].x, it[k].y);
        settings_set(key, at);
    }
    settings_set("desktop.widgets", n ? v : "none");
    settings_save();
}
bool card_on(int k) { load(); return it[k].on; }
const char *card_name(int k) { return kind[k].name; }

/* ---- where they are ---- */
static bool meets(rect_t a, rect_t b) { return b.w && a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h; }
rect_t card_rect(int k)
{
    load();
    if (!it[k].on)
        return R(0, 0, 0, 0);
    rect_t r = R(it[k].x, it[k].y, W, kind[k].h);
    if (r.x < 0 || r.y < 0) {                   /* never dragged: under the clock, and one under another */
        r.x = screen.w - 130 - W, r.y = MENU_H + 16;
        for (int go = 0, hit = 1; hit && go < 40; go++) {
            hit = 0;
            for (int j = -1; j < CARDS && !hit; j++) {
                if (j == k || (j > k && (!it[j].on || it[j].x < 0 || it[j].y < 0)))
                    continue;
                rect_t o = j < 0 ? widget_rect() : card_rect(j);
                if (meets(r, o))
                    r.y = o.y + o.h + GAP, hit = 1;
            }
            if (r.y + r.h > screen.h - 50 && r.x > W)
                r.x -= W + GAP, r.y = MENU_H + 16, hit = 1;
        }
    }
    return R(MAX(MIN(r.x, screen.w - W), 0), MAX(MIN(r.y, screen.h - r.h), MENU_H + 1), W, r.h);
}
static void stay(void)                          /* they stop making room for each other */
{
    rect_t r[CARDS];
    for (int k = 0; k < CARDS; k++)
        r[k] = card_rect(k);
    for (int k = 0; k < CARDS; k++)
        if (r[k].w)
            it[k].x = r[k].x, it[k].y = r[k].y;
}
void card_move(int k, int x, int y)
{
    stay();
    it[k].x = MAX(MIN(x, screen.w - W), 0);
    it[k].y = MAX(MIN(y, screen.h - kind[k].h), MENU_H + 1);
}
void card_set_on(int k, bool on)
{
    stay();
    it[k].on = on;
    spoil(k);
    if (!on)
        it[k].x = it[k].y = -1;                 /* next time, wherever there is room */
    cards_save();
    if (!on) {
        char key[40];
        ksnprintf(key, sizeof key, "desktop.widget.%s", kind[k].id);
        settings_set(key, "");
        settings_save();
    }
}
int cards_at(int x, int y)
{
    for (int k = CARDS - 1; k >= 0; k--)
        if (rect_contains(card_rect(k), x, y))
            return k;
    return -1;
}
bool card_cross(int k, int x, int y)
{
    rect_t r = card_rect(k);
    return r.w && rect_contains(R(r.x + W - 24, r.y, 24, 24), x, y);
}

/* ---- what they know ---- */
static struct { char title[64], by[64]; int owner; } song = { .owner = -1 };
static struct { struct agenda_event e; int32_t day; } next[2];
static int nnext;
static char note[700];
static uint32_t cal_sum, note_sum;
static uint64_t look_at;
static int32_t made_minute = -1;

int32_t card_day(void) { return nnext ? next[0].day : 0; }
int card_player(void) { return nf_playing()->title[0] ? nf_playing()->owner : -1; }

static uint32_t sum(const uint8_t *d, uint32_t n)
{
    uint32_t h = 2166136261u ^ n;
    for (uint32_t i = 0; i < n; i++)
        h = (h ^ d[i]) * 16777619u;
    return h;
}
static struct agenda_event *all;
static int nall;
static void read_diary(void)
{
    uint8_t *d = NULL;
    uint32_t n = 0;
    if (vfs_read_file("/boot/ninefold/Preferences/Calendar", (void **)&d, &n, 256 * 1024))
        d = NULL, n = 0;
    uint32_t s = d ? sum(d, n) : 1;
    if (s != cal_sum) {
        cal_sum = s;
        made_minute = -1;
        kfree(all);
        int lines = 1;
        for (uint32_t i = 0; i < n; i++)
            lines += d[i] == '\n' || d[i] == '\r';
        all = d ? kmalloc((size_t)lines * sizeof *all) : NULL;
        nall = all ? ag_read((const char *)d, n, all, lines) : 0;
    }
    kfree(d);
}
static void find_next(uint32_t now)
{
    int32_t today = (int32_t)(now / 86400);
    int minute = (int)(now % 86400 / 60);
    nnext = 0;
    for (int32_t day = today; day < today + 400 && nnext < 2; day++) {
        int done = -2, di = -1;                 /* those of a day, in order */
        while (nnext < 2) {
            int best = -1;
            for (int i = 0; i < nall; i++) {
                const struct agenda_event *e = &all[i];
                if (e->minute < done || (e->minute == done && i <= di) || (best >= 0 && e->minute >= all[best].minute) || !ag_on(e, day))
                    continue;
                best = i;
            }
            if (best < 0)
                break;
            done = all[best].minute, di = best;
            if (day == today && done >= 0 && done + MAX(all[best].length, 1) <= minute)
                continue;
            next[nnext].e = all[best];
            next[nnext++].day = day;
        }
    }
}
static void read_note(void)
{
    uint8_t *d = NULL;
    uint32_t n = 0;
    if (vfs_read_file("/boot/ninefold/Preferences/Note Pad File", (void **)&d, &n, 64 * 1024))
        d = NULL, n = 0;
    uint32_t s = d ? sum(d, n) : 1;
    if (s != note_sum) {
        note_sum = s;
        spoil(CARD_NOTES);
        note[0] = 0;
        if (n >= 6 && !memcmp(d, "NPAD", 4)) {  /* apps/da/notepad.c: the page, then each one's length and words */
            int page = d[4] << 8 | d[5];
            uint32_t at = 6;
            for (int i = 0; at + 2 <= n; i++) {
                uint32_t l = (uint32_t)(d[at] << 8 | d[at + 1]);
                at += 2;
                if (at + l > n)
                    break;
                if (i == page) {
                    l = MIN(l, (uint32_t)sizeof note - 1);
                    memcpy(note, d + at, l);
                    note[l] = 0;
                    break;
                }
                at += l;
            }
        }
    }
    kfree(d);
}
/* How long since Edwin ate, in minutes; a very long time, if never. */
static int unfed(void)
{
    uint32_t t = pet_fed(), now = clock_now();
    return !t || t > now ? 1 << 20 : (int)((now - t) / 60);
}
static int hunger(void)                         /* of 100 */
{
    int m = unfed();
    return m < 3 ? 2 : m < 60 ? 2 + m * 2 / 3 : MIN(42 + (m - 60) / 5, 100);
}
static const char *says(void)
{
    int m = unfed();
    return !pet_on() ? "Out. Click, and he will come for a fish." : m >= 1 << 20 ? "Has never been fed. Not once. Ask him." : m < 3 ? "Full. For now." : m < 20 ? "Could manage a little something." :
           m < 60 ? "Peckish. Look at his face." : m < 180 ? "Hungry. Is sitting by the bowl." : m < 720 ? "Starving, he says." : "Wasting away. Has told the neighbours.";
}

/* ---- drawing ---- */
static void words(int x, int y, const char *s, int most, uint32_t c)    /* one line, cut short with dots */
{
    char t[100];
    ksnprintf(t, sizeof t, "%s", s);
    size_t n = strlen(t);
    while (n > 1 && gfx_text_width(t) > most) {
        t[--n] = 0;
        t[n - 1] = '\xC9';
    }
    gfx_text(x, y, t, c);
}
/* In lines; how many. The last that fits ends with dots if there is more. */
static int lines(int x, int y, const char *s, int most, int max, uint32_t c)
{
    int n = 0;
    while (*s && n < max) {
        char t[100];
        int k = 0, cut = 0;
        while (s[k] && s[k] != '\r' && s[k] != '\n' && k < (int)sizeof t - 1) {
            t[k] = s[k], t[k + 1] = 0;
            if (gfx_text_width(t) > most)
                break;
            k++;
            if (s[k - 1] == ' ' || s[k - 1] == '-')
                cut = k;
        }
        bool full = s[k] && s[k] != '\r' && s[k] != '\n';
        if (full && n == max - 1) {
            words(x, y + n * LINE, s, most, c);
            return n + 1;
        }
        if (full)
            k = cut ? cut : MAX(k, 1);
        t[k] = 0;
        gfx_text(x, y + n++ * LINE, t, c);
        s += k;
        if (!full && *s)
            s++;
    }
    return n;
}
static void time_of_day(int m, char *t, size_t cap)
{
    if (clock_24h())
        ksnprintf(t, cap, "%d:%02d", m / 60, m % 60);
    else
        ksnprintf(t, cap, "%d:%02d %s", (m / 60 + 11) % 12 + 1, m % 60, m < 720 ? "AM" : "PM");
}
static void day_and_time(int i, char *t, size_t cap)
{
    static const char *const week[7] = { "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday" };
    static const char *const months[12] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
    uint32_t now = clock_now();
    int32_t away = next[i].day - (int32_t)(now / 86400);
    int m = next[i].e.minute, y, mo, d;
    char at[24] = "", day[32];
    ag_date(next[i].day, &y, &mo, &d);
    if (away > 6)
        ksnprintf(day, sizeof day, "%d %s", d, months[mo - 1]);
    else
        ksnprintf(day, sizeof day, "%s", !away ? "Today" : away == 1 ? "Tomorrow" : week[ag_weekday(next[i].day)]);
    if (m < 0) {
        ksnprintf(t, cap, "%s", day);
        return;
    }
    if (!away && (int)(now % 86400 / 60) >= m) {
        time_of_day((m + next[i].e.length) % 1440, at, sizeof at);
        ksnprintf(t, cap, "Now, until %s", at);
        return;
    }
    time_of_day(m, at, sizeof at);
    ksnprintf(t, cap, "%s, %s", day, at);
}

#define CARD_GONE 0x1000000u                     /* nothing there */
#define AT16(v) ((v) * 16)
static void make(int k)
{
    uint32_t *p = px[k];
    int h = kind[k].h;
    bool paper = k == CARD_NOTES;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < W; x++)
            p[y * W + x] = paper ? theme_mix(0xfff3ae, 0xf7df86, y * 256 / h) : theme_mix(0x303a60, 0x151a30, y * 256 / h);
    const uint32_t dim = 0xb8c4ec, white = 0xffffff;
    static const uint32_t colours[6] = { 0x7a82f0, 0xe8646a, 0x4cc080, 0xf0a83c, 0xc074e0, 0x4cb4d8 };
    char t[100];
    if (k == CARD_DIARY) {
        if (nnext)
            widget_stroke(p, AT16(13), AT16(16), AT16(13), AT16(h - 17), 36, colours[next[0].e.colour % 6]);
        gfx_offscreen_begin(p, W, h);
        if (nnext) {
            day_and_time(0, t, sizeof t);
            words(24, 10, t, W - 50, dim);
            int n = lines(24, 27, next[0].e.text[0] ? next[0].e.text : "New event", W - 34, nnext > 1 ? 2 : 3, white);
            if (nnext > 1 && n < 3) {
                char u[140];
                day_and_time(1, t, sizeof t);
                ksnprintf(u, sizeof u, "%s: %s", t, next[1].e.text);
                words(24, h - 27, u, W - 34, 0x8c98c4);
            }
        } else {
            words(14, 10, "Your diary", W - 50, dim);
            lines(14, 30, "Nothing at all coming up. Lovely. Click to add something.", W - 26, 3, white);
        }
        gfx_offscreen_end();
    } else if (k == CARD_PLAYING) {
        /* a little record */
        widget_stroke(p, AT16(37), AT16(37), AT16(37), AT16(37), AT16(25), 0x0c0e18);
        widget_stroke(p, AT16(37), AT16(37), AT16(37), AT16(37), AT16(23), 0x23273a);
        widget_stroke(p, AT16(37), AT16(37), AT16(37), AT16(37), AT16(17), 0x1a1d2c);
        widget_stroke(p, AT16(37), AT16(37), AT16(37), AT16(37), AT16(9), song.title[0] ? 0xf0a03c : 0x6c7698);
        widget_stroke(p, AT16(37), AT16(37), AT16(37), AT16(37), AT16(2), 0xf4f4f8);
        gfx_offscreen_begin(p, W, h);
        if (song.title[0]) {
            int n = lines(74, song.by[0] ? 13 : 20, song.title, W - 84, 2, white);
            words(74, (song.by[0] ? 15 : 22) + n * LINE, song.by, W - 84, dim);
        } else {
            words(74, 20, "Nothing playing", W - 84, white);
            words(74, 38, "Click for some music", W - 84, dim);
        }
        gfx_offscreen_end();
    } else if (k == CARD_EDWIN) {
        static uint32_t cat[PET_W * PET_H];
        int full = hunger(), fish;
        pet_picture(pet_on() && pet_today(&fish) == 2 ? PET_NAP : PET_SIT, 0, false, cat);
        widget_stroke(p, AT16(40), AT16(42), AT16(40), AT16(42), AT16(31), 0x53609a);
        for (int y = 0; y < PET_H; y++)
            for (int x = 0; x < PET_W; x++)
                if (cat[y * PET_W + x] && pet_on())
                    p[(y + 22) * W + x + 8] = cat[y * PET_W + x] & 0xffffff;
        /* his bowl, and what there is in it */
        if (full < 30)
            widget_stroke(p, AT16(32), AT16(69), AT16(48), AT16(69), 60, 0xc88a50);
        widget_stroke(p, AT16(28), AT16(74), AT16(52), AT16(74), 64, 0xd8484e);
        widget_stroke(p, AT16(27), AT16(71), AT16(53), AT16(71), 18, 0xf08a8e);
        widget_stroke(p, AT16(90), AT16(35), AT16(W - 18), AT16(35), 84, 0x0c1020);
        uint32_t c = full < 50 ? theme_mix(0x58c878, 0xf0b040, full * 256 / 50) : theme_mix(0xf0b040, 0xe8484c, (full - 50) * 256 / 50);
        widget_stroke(p, AT16(90), AT16(35), AT16(90 + (W - 108) * full / 100), AT16(35), 60, c);
        gfx_offscreen_begin(p, W, h);
        words(84, 10, "Edwin's hunger", W - 110, dim);
        lines(84, 46, says(), W - 92, 2, white);
        gfx_offscreen_end();
    } else {
        for (int y = 30; y < h - 12; y += LINE)
            for (int x = 12; x < W - 12; x++)
                p[y * W + x] = theme_mix(p[y * W + x], 0x8a6a20, 36);
        gfx_offscreen_begin(p, W, h);
        if (note[0])
            lines(14, 15, note, W - 30, 7, 0x3a2f14);
        else
            lines(14, 15, "An empty page. Click to write on it.", W - 30, 3, 0x8a7434);
        gfx_offscreen_end();
        for (int y = 0; y < 18; y++)            /* the corner that is folded over */
            for (int x = 0; x < 18; x++)
                if (x + y >= 17)
                    p[(h - 18 + y) * W + W - 18 + x] = CARD_GONE;
                else
                    p[(h - 18 + y) * W + W - 18 + x] = theme_mix(0xe2c25c, 0xfff0a8, (x + y) * 15);
    }
}

static rect_t bars(void) { rect_t r = card_rect(CARD_PLAYING); return R(r.x + W - 30, r.y + r.h - 22, 20, 14); }
void cards_draw(void)
{
    load();
    uint32_t look = (uint32_t)LOOK * 4 + clock_24h();
    for (int k = 0; k < CARDS; k++) {
        rect_t r = card_rect(k), clip = gfx_get_clip();
        if (look != made_look)
            it[k].stale = true;
        int x0 = MAX(r.x, clip.x), y0 = MAX(r.y, clip.y), x1 = MIN(r.x + r.w, clip.x + clip.w), y1 = MIN(r.y + r.h, clip.y + clip.h);
        if (x0 >= x1 || y0 >= y1)
            continue;
        if (it[k].stale)
            it[k].stale = false, make(k);
        bool paper = k == CARD_NOTES;
        int round = paper ? 3 : ROUNDED ? 14 : 10;
        for (int y = y0; y < y1; y++)
            for (int x = x0; x < x1; x++) {
                int i = x - r.x, j = y - r.y, a = theme_cover(i, j, r.w, r.h, round);
                uint32_t c = px[k][j * W + i];
                if (!a || c == CARD_GONE)
                    continue;
                uint32_t under = gfx_get_pixel(x, y);
                if (!paper && theme_cover(i - 1, j - 1, r.w - 2, r.h - 2, round - 1) < 256)
                    c = theme_mix(c, 0xffffff, 60);
                if (over == k) {                /* the cross */
                    int u = i - (W - 14), v = j - 13, d = u * u + v * v;
                    if (d <= 50)
                        c = theme_mix(c, paper ? 0x8a6a20 : 0xffffff, d > 42 ? 40 : 90);
                    if (ABS(ABS(u) - ABS(v)) < 1 && ABS(u) <= 3)
                        c = 0xffffff;
                }
                gfx_pixel(x, y, theme_mix(under, c, a * (paper ? 246 : 232) / 256));
            }
        if (k == CARD_PLAYING && song.title[0]) {
            rect_t b = bars();
            uint32_t beat = (uint32_t)(timer_us() / 220000);
            for (int i = 0; i < 4; i++) {
                int tall = 3 + (int)((beat * (uint32_t)(7 + i * 4) + (uint32_t)i * 5) % 11);
                gfx_fill(R(b.x + i * 5, b.y + b.h - tall, 3, tall), 0xf0a03c);
            }
        }
    }
    made_look = look;
}

void cards_hover(int k)
{
    if (k == over)
        return;
    if (over >= 0)
        spoil(over);
    if (k >= 0)
        spoil(k);
    over = k;
}

bool cards_idle(rect_t *again)
{
    load();
    uint64_t us = timer_us();
    if (us >= look_at) {
        look_at = us + 4000000;
        if (it[CARD_DIARY].on)
            read_diary();
        if (it[CARD_NOTES].on)
            read_note();
    }
    uint32_t now = clock_now();
    if (it[CARD_DIARY].on && made_minute != (int32_t)(now / 60)) {
        made_minute = (int32_t)(now / 60);
        find_next(now);
        spoil(CARD_DIARY);
    }
    const struct nf_playing *s = nf_playing();
    if (strcmp(s->title, song.title) || strcmp(s->by, song.by)) {
        ksnprintf(song.title, sizeof song.title, "%s", s->title);
        ksnprintf(song.by, sizeof song.by, "%s", s->by);
        spoil(CARD_PLAYING);
    }
    static int was;
    int fish, cat = pet_today(&fish) * 1024 + MIN(unfed(), 1000);
    if (cat != was) {
        was = cat;
        spoil(CARD_EDWIN);
    }
    for (int k = 0; k < CARDS; k++)
        if (it[k].on && it[k].tell) {
            it[k].tell = false;
            *again = card_rect(k);
            return true;
        }
    static uint64_t beat;
    if (it[CARD_PLAYING].on && song.title[0] && us / 220000 != beat) {
        beat = us / 220000;
        *again = bars();
        return true;
    }
    return false;
}
