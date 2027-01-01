/*
 * The Fleapit - a cinema for the films on the card and on USB sticks (2.2;
 * original code and drawing; docs/FLEAPIT.md). player.h shows a film,
 * with the help of the computer's other cores (hands.h); house.h is the
 * cinema; this is the programme, the controls and the usherette.
 */
#include "apps/common/app.h"
#include "apps/common/playing.h"
#define MP3_NO_STRING
#include "media/mp3.c"
#include "apps/fleapit/player.h"
#include "apps/fleapit/house.h"
#include "apps/fleapit/subs.h"

enum { W = 960, H = 600 };
enum { M_FILE = 129, M_EDIT, M_FILM };
enum { I_OPEN = 1, I_FOYER, I_LOOK, I_QUIT = 5 };
enum { I_PLAY = 1, I_TOP, I_BACK = 4, I_ON, I_LOUDER = 7, I_QUIETER, I_SUBS = 10, I_BIG };
enum { SHOW_W = 96, SHOW_H = 54, STUBS = 40 };
enum { S_FOYER, S_DIM, S_FILM, S_END };                 /* S_DIM: the stage grows to fill the window, and the curtains open; S_END: they close */

static int scene, scene_t;              /* ticks since it began */
static uint32_t scene_at;
static struct canvas room;              /* the house, drawn once for the size of the window */
static bool room_ok;

/* ---- what is remembered ---- */
static struct { uint32_t magic; int32_t loud; bool subs, big; } prefs = { 0x464c5031, 80, true, false };
struct stub { uint32_t key; int32_t at, len; uint32_t when; uint16_t pic[SHOW_W * SHOW_H]; };   /* of a film that was seen: where, and how it looked there */
static struct stub stubs[STUBS];
static uint32_t key_of(const char *name, int64_t size)
{
    uint32_t h = 2166136261u ^ (uint32_t)size;
    while (*name)
        h = (h ^ (uint8_t)*name++) * 16777619u;
    return h ? h : 1;
}
static struct stub *stub_of(uint32_t key, bool make)
{
    struct stub *old = &stubs[0];
    for (int i = 0; i < STUBS; i++) {
        if (stubs[i].key == key)
            return &stubs[i];
        if (stubs[i].when < old->when)
            old = &stubs[i];
    }
    if (!make)
        return NULL;
    memset(old, 0, sizeof *old);
    old->key = key;
    return old;
}

/* ---- what is on ---- */
struct showing { char path[400], name[64], where[40]; int32_t mb; uint32_t key; };
enum { MOST_FILMS = 300, MOST_ROOMS = 500 };
static struct showing films[MOST_FILMS];
static char rooms[MOST_ROOMS][260], home[260];   /* home: the card it all started from */
static int nfilms, nrooms, next_room, scroll, hover = -1;
static bool looking;
static uint32_t volumes_sum, volumes_at;
static char lower(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static bool same(const char *a, const char *b)
{
    while (*a && lower(*a) == lower(*b))
        a++, b++;
    return !*a && !*b;
}
static int before(const char *a, const char *b)
{
    while (*a && lower(*a) == lower(*b))
        a++, b++;
    return (uint8_t)lower(*a) - (uint8_t)lower(*b);
}
static bool is_film(const char *name)
{
    const char *dot = NULL;
    for (const char *s = name; *s; s++)
        if (*s == '.')
            dot = s;
    return dot && dot != name && (same(dot, ".mp4") || same(dot, ".m4v") || same(dot, ".mov") || same(dot, ".mkv"));
}
static void name_of(const uint8_t *p, char *out, bool bare)     /* bare: without the ending */
{
    int n = MIN(p[0], 63);
    memcpy(out, p + 1, (size_t)n);
    out[n] = 0;
    for (int i = n - 1; bare && i > 0; i--)
        if (out[i] == '.') {
            out[i] = 0;
            break;
        }
}
static uint32_t volumes(bool add)
{
    uint32_t sum = 0;
    for (int v = 0; v < 12; v++) {
        FSSpec s;
        char p[260];
        if (FSMakeFSSpec((int16_t)(-1 - v), 2, (const uint8_t *)"\0", &s) != noErr || NFSpecToPath(&s, p, sizeof p) != noErr)
            break;
        if (!v)
            memcpy(home, p, sizeof home);
        sum = (sum ^ key_of(p, v)) * 31 + 1;
        if (add && nrooms < MOST_ROOMS)
            memcpy(rooms[nrooms++], p, sizeof p);
    }
    return sum;
}
static void look_again(void)
{
    nfilms = nrooms = next_room = 0;
    volumes_sum = volumes(true);
    looking = true;
    hover = -1;
    app_dirty = true;
}
static void look_in(const char *path)   /* one folder */
{
    FSSpec here;
    NFCatItem it;
    int deep = 0;
    for (const char *s = path; *s; s++)
        deep += *s == '/';
    if (NFPathToSpec(path, &here) != noErr)
        return;
    for (int i = 1; i < 1000 && NFGetIndItem(&here, (int16_t)i, &it) == noErr; i++) {
        char nm[64];
        name_of(it.spec.name, nm, false);
        if (nm[0] == '.')
            continue;
        if (it.isFolder) {
            bool ours = !strcmp(path, home) && (same(nm, "ninefold") || same(nm, "Applications"));
            if (!ours && deep < 6 && nrooms < MOST_ROOMS && NFSpecToPath(&it.spec, rooms[nrooms], sizeof rooms[0]) == noErr)
                nrooms++;
            continue;
        }
        if (!is_film(nm) || nfilms >= MOST_FILMS)
            continue;
        struct showing s;
        if (NFSpecToPath(&it.spec, s.path, sizeof s.path) != noErr)
            continue;
        int64_t size = NFFileSize(s.path);
        s.mb = (int32_t)((size + (1 << 19)) >> 20);
        name_of(it.spec.name, s.name, true);
        s.key = key_of(s.name, size);
        int n = 0;
        for (const char *q = path + 1; *q && *q != '/' && n < 39; q++)
            s.where[n++] = *q;
        s.where[n] = 0;
        if (!strcmp(s.where, home + 1))
            s.where[0] = 0;
        int at = nfilms++;
        while (at > 0 && before(films[at - 1].name, s.name) > 0)
            films[at] = films[at - 1], at--;
        films[at] = s;
    }
}
static void search_on(void)
{
    if (!looking) {
        if (TickCount() - volumes_at > 120) {
            volumes_at = TickCount();
            if (volumes(false) != volumes_sum)
                look_again();           /* a stick has come or gone */
        }
        return;
    }
    int64_t t0 = NFMicros();
    while (next_room < nrooms && NFMicros() - t0 < 12000)
        look_in(rooms[next_room++]);
    if (next_room >= nrooms)
        looking = false;
    app_dirty = true;
}

/* ---- words ---- */
static void clock_text(char *o, int cap, int s)
{
    s = MAX(s, 0);
    if (s >= 3600)
        ksnprintf(o, (size_t)cap, "%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60);
    else
        ksnprintf(o, (size_t)cap, "%d:%02d", s / 60, s % 60);
}
static void fit_text(char *o, int cap, const char *s, int w)
{
    ksnprintf(o, (size_t)cap, "%s", s);
    int n = (int)strlen(o);
    while (n > 3 && cv_width(o) > w)
        n--, memcpy(o + n - 3, "...", 4);
}

/* ---- the programme, on a card in front of the curtains ---- */
enum { ROW = 62, CARD_W = 540 };
static Rect stage(void)
{
    int side = app->w >= 860 ? 104 : 30;
    return (Rect){ 92, (int16_t)side, (int16_t)(app->h - MAX(96, app->h * 21 / 100)), (int16_t)(app->w - side) };
}
static Rect card(void)
{
    Rect s = stage();
    int w = MIN(CARD_W, s.right - s.left - 40), x = (app->w - w) / 2;
    return (Rect){ (int16_t)(s.top + 16), (int16_t)x, (int16_t)(s.bottom - 26), (int16_t)(x + w) };
}
static int card_rows(void) { Rect c = card(); return MAX(1, (c.bottom - c.top - 50 - 46) / ROW); }
static void little_picture(int x, int y, const struct stub *s)
{
    cv_rect(x - 1, y - 1, SHOW_W * 3 / 4 + 2, SHOW_H * 3 / 4 + 2, 0x3a2a1c);
    for (int j = 0; j < SHOW_H * 3 / 4; j++)
        for (int i = 0; i < SHOW_W * 3 / 4; i++) {
            int px = i * 4 / 3, py = j * 4 / 3;
            if (s) {
                uint32_t a = s->pic[py * SHOW_W + px], b = s->pic[MIN(py + 1, SHOW_H - 1) * SHOW_W + MIN(px + 1, SHOW_W - 1)];
#define WIDEN(v) (((v) >> 11 & 31) * 255 / 31 << 16 | ((v) >> 5 & 63) * 255 / 63 << 8 | ((v) & 31) * 255 / 31)
                cv_set(x + i, y + j, cv_mix(WIDEN(a), WIDEN(b), 90));
            } else {                    /* a strip of film that nobody has looked at yet */
                int hole = i < 9 || i >= SHOW_W * 3 / 4 - 9;
                bool gap = hole && j % 8 > 2 && j % 8 < 7 && (i < 9 ? i > 2 && i < 7 : i < SHOW_W * 3 / 4 - 2 && i >= SHOW_W * 3 / 4 - 6);
                cv_set(x + i, y + j, gap ? 0xe8dcc0 : hole ? 0x241c20 : cv_mix(0x54405c, 0x2c2034, j * 6));
            }
        }
    if (!s) {
        cv_begin();
        int mx = x + SHOW_W * 3 / 8, my = y + SHOW_H * 3 / 8;
        cv_pt((mx - 6) * 16, (my - 8) * 16), cv_pt((mx + 9) * 16, my * 16), cv_pt((mx - 6) * 16, (my + 8) * 16), cv_close();
        cv_fill(0xe8dcc0, 0xc8b894);
    }
}
static void draw_card(void)
{
    Rect c = card();
    int x = c.left, y = c.top, w = c.right - x, h = c.bottom - y, rows = card_rows();
    char t[200];
    for (int i = 5; i; i--) {
        cv_begin();
        cv_round((x - i) * 16, (y - i + 4) * 16, (w + i * 2) * 16, (h + i * 2) * 16, 10 * 16);
        cv_fill_at(0, 0, 24, 0, 0);
    }
    cv_box(x, y, w, h, 7, 0xfff9ea, 0xefe2c4);
    cv_box(x + 5, y + 5, w - 10, h - 10, 4, 0xa8823c, 0xa8823c);
    cv_box(x + 6, y + 6, w - 12, h - 12, 3, 0xfff9ea, 0xefe2c4);
    cv_font(kFontSans, 18, 1);
    cv_centre(app->w / 2, y + 33, nfilms || looking ? "Tonight's Programme" : "No Films Tonight", 0x7c1020);
    for (int s = -1; s <= 1; s += 2) {
        int sx = app->w / 2 + s * 122;
        cv_stroke(sx, y + 27, sx + s * 60, y + 27, 20, 0xb89048);
        cv_disc(sx, y + 27, 2, 0x7c1020, 0x7c1020);
    }
    scroll = MAX(0, MIN(scroll, nfilms - rows));
    for (int i = 0; i < rows && scroll + i < nfilms; i++) {
        const struct showing *s = &films[scroll + i];
        int ry = y + 46 + i * ROW;
        if (hover == scroll + i)
            cv_box(x + 12, ry, w - 24, ROW - 4, 5, 0xf8e2a8, 0xf0d28c);
        else if (i)
            cv_rect(x + 20, ry - 2, w - 40, 1, 0xe0d0a8);
        struct stub *st = stub_of(s->key, false);
        little_picture(x + 22, ry + 8, st);
        cv_font(kFontSans, 14, 1);
        fit_text(t, sizeof t, s->name, w - 150);
        cv_text(x + 108, ry + 24, t, 0x2a1810);
        cv_font(kFontSans, 11, 0);
        char size[24], rest[60] = "";
        if (s->mb >= 1000)
            ksnprintf(size, sizeof size, "%d.%d GB", s->mb / 1024, s->mb % 1024 * 10 / 1024);
        else
            ksnprintf(size, sizeof size, "%d MB", MAX(s->mb, 1));
        if (st && st->len)
            ksnprintf(rest, sizeof rest, st->at ? ", %d min to go" : ", you've seen it (%d min)", (st->len - st->at + 59) / 60);
        ksnprintf(t, sizeof t, "%s%s%s%s", s->where[0] ? "On " : "", s->where[0] ? s->where : "On this computer", ", ", size);
        ksnprintf(t + strlen(t), sizeof t - strlen(t), "%s", rest);
        cv_text(x + 108, ry + 41, t, 0x7a6248);
        if (st && st->at && st->len) {
            cv_box(x + 108, ry + 47, w - 160, 4, 2, 0xdccaa0, 0xdccaa0);
            cv_box(x + 108, ry + 47, MAX(4, (w - 160) * (st->at / 4) / MAX(1, st->len / 4)), 4, 2, 0xb82038, 0x8c1428);
        }
    }
    if (nfilms > rows) {
        int th = rows * ROW - 8, k = MAX(24, th * rows / nfilms);
        cv_box(x + w - 14, y + 48, 4, th, 2, 0xe0d0a8, 0xe0d0a8);
        cv_box(x + w - 14, y + 48 + (th - k) * scroll / (nfilms - rows), 4, k, 2, 0xa8823c, 0xa8823c);
    }
    if (!nfilms) {
        cv_font(kFontSans, 13, 0);
        int m = y + 46 + (h - 96) / 2;
        if (looking) {
            cv_centre(app->w / 2, m, "The usherette is looking for films...", 0x7a6248);
        } else {
            cv_centre(app->w / 2, m - 22, "Put a film on a USB stick, and the stick in this computer.", 0x4a3828);
            cv_centre(app->w / 2, m, "Or drop one in the card's Movies folder.", 0x4a3828);
            cv_centre(app->w / 2, m + 26, "MP4, MOV and MKV, with H.264 pictures: what phones and cameras make.", 0x8a7458);
        }
    }
    app_put(1, app->w / 2 - 70, c.bottom - 38);
    app_draw_buttons();
}

/* ---- the film ---- */
static int bar_until;                   /* ticks: the controls are to be seen until then */
static bool pointer_away, dragging;
static int drag_to;                     /* 0 to 1000 along the film */
static char title[64], notice[160];
static uint32_t notice_until;
static int edwin_look, edwin_until, blink_at;
static void tell(const char *s) { ksnprintf(notice, sizeof notice, "%s", s), notice_until = TickCount() + 90, app_dirty = true; }
static void show_bar(void) { bar_until = (int)TickCount() + 150, app_dirty = true; }
static Rect picture_at(void)
{
    int w = app->w, h = app->h, pw = MAX(f.pw, 1), ph = MAX(f.ph, 1);
    int nw = w, nh = (int)((int64_t)w * ph / pw);
    if ((nh > h) != prefs.big)
        nh = h, nw = (int)((int64_t)h * pw / ph);
    nw = MAX(nw & ~1, 2), nh = MAX(nh, 2);
    if (ABS(nw - w) < 6)
        nw = w;
    if (ABS(nh - h) < 6)
        nh = h;
    int x = (w - nw) / 2, y = (h - nh) / 2;
    return (Rect){ (int16_t)y, (int16_t)x, (int16_t)(y + nh), (int16_t)(x + nw) };
}
static void draw_picture(void)
{
    Rect r = picture_at();
    int x0 = MAX(r.left, 0), x1 = MIN(r.right, app->w), y0 = MAX(r.top, 0), y1 = MIN(r.bottom, app->h);
    if (f.shown < 0 || f.h.ow != r.right - r.left || f.h.oh != r.bottom - r.top) {
        cv_rect(0, 0, app->w, app->h, 0);
        return;
    }
    cv_rect(0, 0, app->w, y0, 0), cv_rect(0, y1, app->w, app->h - y1, 0);
    cv_rect(0, y0, x0, y1 - y0, 0), cv_rect(x1, y0, app->w - x1, y1 - y0, 0);
    const uint32_t *p = f.h.easel[f.shown].px;
    for (int y = y0; y < y1; y++)
        memcpy(&cv_px[y * cv->w + x0], &p[(y - r.top) * f.h.ow + x0 - r.left], (size_t)(x1 - x0) * 4);
}
static void shade(int x, int y, int w, int h, int r, int alpha)
{
    cv_begin();
    cv_round(x * 16, y * 16, w * 16, h * 16, r * 16);
    cv_fill_at(0x0c0812, 0x0c0812, alpha, 0, 0);
}
static void draw_subs(bool bar)
{
    const char *s = prefs.subs && ncues ? subs_at((int)(f.now / 1000)) : NULL;
    if (!s)
        return;
    char line[6][160];
    int n = 0, k = 0, size = MAX(16, MIN(36, app->h / 24));
    size = size >= 30 ? 36 : size >= 21 ? 24 : 18;
    cv_font(kFontSans, size, 1);
    for (line[0][0] = 0; *s && n < 6; s++) {
        if (*s != '\n') {
            if (k < 158)
                line[n][k++] = *s, line[n][k] = 0;
            if (cv_width(line[n]) <= app->w - 80)
                continue;
            int back = k;               /* too long: on to the next line, from the last space */
            while (back > 1 && line[n][back - 1] != ' ')
                back--;
            if (n == 5 || back <= 1)
                break;
            memcpy(line[n + 1], line[n] + back, (size_t)(k - back + 1));
            line[n][back - 1] = 0;
            n++, k -= back;
        } else if (n < 5) {
            line[++n][0] = 0, k = 0;
        } else {
            break;
        }
    }
    int lh = size + 8, y = app->h - (bar ? 118 : app_hint && app_filling ? 84 : app->h / 18 + 8) - n * lh;
    for (int i = 0; i <= n; i++, y += lh) {
        int w = cv_width(line[i]);
        if (!w)
            continue;
        shade((app->w - w) / 2 - 10, y - size, w + 20, lh, 4, 150);
        cv_centre(app->w / 2, y, line[i], 0xffffff);
    }
}
enum { C_NONE, C_PLAY, C_BACK, C_ON, C_LINE, C_LOUD, C_SUBS, C_FULL, C_FOYER };
static Rect bar_at(void)
{
    int w = MIN(app->w - 32, 760), x = (app->w - w) / 2;
    return (Rect){ (int16_t)(app->h - 92), (int16_t)x, (int16_t)(app->h - 18), (int16_t)(x + w) };
}
static int control_at(int x, int y, int *along)
{
    Rect b = bar_at();
    if (x < b.left || x >= b.right || y < b.top - 4 || y >= b.bottom)
        return C_NONE;
    int w = b.right - b.left, mid = b.left + w / 2;
    if (y < b.top + 32) {
        int l = b.left + 70, r = b.right - 70;
        *along = MAX(0, MIN(1000, (x - l) * 1000 / (r - l)));
        return x > l - 8 && x < r + 8 ? C_LINE : C_NONE;
    }
    if (ABS(x - mid) < 22)
        return C_PLAY;
    if (ABS(x - (mid - 52)) < 20)
        return C_BACK;
    if (ABS(x - (mid + 52)) < 20)
        return C_ON;
    if (x < b.left + 44)
        return C_FOYER;
    if (x >= b.left + 52 && x < b.left + 168) {
        *along = MAX(0, MIN(100, (x - b.left - 78) * 100 / 80));
        return C_LOUD;
    }
    if (x >= b.right - 48)
        return C_FULL;
    if (x >= b.right - 92)
        return C_SUBS;
    return C_NONE;
}
static void tri(int x, int y, int s, uint32_t c)        /* a triangle that points right (s above 0) or left */
{
    cv_begin();
    cv_pt((x - s / 2) * 16, (y - ABS(s)) * 16), cv_pt((x + s) * 16, y * 16), cv_pt((x - s / 2) * 16, (y + ABS(s)) * 16), cv_close();
    cv_fill(c, c);
}
static int over_what;
static uint32_t ink_for(int what) { return over_what == what ? 0xffd070 : 0xf4eefc; }
static void draw_bar(void)
{
    Rect b = bar_at();
    int x = b.left, y = b.top, w = b.right - x, h = b.bottom - y, mid = x + w / 2, cy = y + 50;
    char t[40];
    shade(x, y, w, h, 12, 190);
    int s = (int)(f.now / 1000000), len = (int)(f.length / 1000000), l = x + 70, r = x + w - 70;
    int k = dragging ? drag_to : f.length ? (int)(f.now / 1000 * 1000 / MAX(f.length / 1000, 1)) : 0;
    if (dragging)
        s = (int)((int64_t)len * drag_to / 1000);
    cv_font(kFontSans, 12, 1);
    clock_text(t, sizeof t, s);
    cv_text(x + 60 - cv_width(t), y + 23, t, 0xf4eefc);
    clock_text(t + 1, sizeof t - 1, len - s);
    t[0] = '-';
    cv_text(r + 10, y + 23, t, 0xb8b0c8);
    cv_box(l, y + 16, r - l, 5, 2, 0x4c4458, 0x4c4458);
    if (k * (r - l) / 1000 > 4)
        cv_box(l, y + 16, k * (r - l) / 1000, 5, 2, 0xe83850, 0xb81c38);
    cv_disc(l + k * (r - l) / 1000, y + 18, over_what == C_LINE || dragging ? 8 : 6, 0xffffff, 0xd8d0e4);
    cv_disc(mid, cy, 17, over_what == C_PLAY ? 0xffd070 : 0xf4eefc, over_what == C_PLAY ? 0xf0b040 : 0xd0c8dc);
    if (f.playing && !f.over)
        cv_rect(mid - 6, cy - 7, 4, 14, 0x1a1020), cv_rect(mid + 2, cy - 7, 4, 14, 0x1a1020);
    else
        tri(mid - 1, cy, 8, 0x1a1020);
    tri(mid - 46, cy, -7, ink_for(C_BACK)), tri(mid - 56, cy, -7, ink_for(C_BACK));
    tri(mid + 46, cy, 7, ink_for(C_ON)), tri(mid + 56, cy, 7, ink_for(C_ON));
    cv_font(kFontSans, 10, 1);
    uint32_t c = ink_for(C_FOYER);      /* out to the foyer: a door */
    cv_rect(x + 18, cy - 9, 12, 18, c), cv_rect(x + 20, cy - 7, 8, 16, 0x241830), tri(x + 32, cy, -5, c);
    c = ink_for(C_LOUD);                /* a loudspeaker, and how loud */
    cv_rect(x + 56, cy - 3, 5, 6, c), tri(x + 62, cy, -7, c);
    cv_box(x + 78, cy - 2, 80, 4, 2, 0x4c4458, 0x4c4458);
    if (loudness > 4)
        cv_box(x + 78, cy - 2, loudness * 80 / 100, 4, 2, c, c);
    cv_disc(x + 78 + loudness * 80 / 100, cy, 5, 0xffffff, 0xd8d0e4);
    c = !ncues ? 0x6a6274 : prefs.subs ? ink_for(C_SUBS) : 0x9a90a8;    /* subtitles */
    cv_box(x + w - 86, cy - 8, 26, 17, 3, c, c);
    cv_rect(x + w - 82, cy, 7, 2, 0x241830), cv_rect(x + w - 73, cy, 9, 2, 0x241830), cv_rect(x + w - 82, cy + 4, 12, 2, 0x241830);
    if (ncues && !prefs.subs)
        cv_stroke(x + w - 88, cy + 10, x + w - 58, cy - 10, 24, 0xe83850);
    c = ink_for(C_FULL);                /* the whole screen */
    for (int i = 0; i < 4; i++) {
        int fx = x + w - 38 + (i & 1) * 20, fy = cy - 9 + (i >> 1) * 16, dx = i & 1 ? -5 : 0, dy = i >> 1 ? -5 : 0;
        cv_rect(fx + dx, fy, 7, 2, c), cv_rect(fx + (i & 1 ? 0 : 0), fy + dy, 2, 7, c);
    }
    edwin(x + w - 130, y + 3, 9, edwin_look, (int)TickCount() * 2, (int)TickCount() - blink_at < 8);      /* he likes to sit there */
    cv_font(kFontSans, 13, 1);
    char nm[70];
    fit_text(nm, sizeof nm, title, app->w - 60);
    int tw = cv_width(nm);
    shade((app->w - tw) / 2 - 14, 14, tw + 28, 28, 8, 170);
    cv_centre(app->w / 2, 33, nm, 0xf4eefc);
}
static void draw(void)
{
    Rect st = stage();
    int w = app->w, h = app->h, tick = (int)TickCount();
    if (scene == S_FILM || (scene == S_DIM && scene_t >= 30) || (scene == S_END && scene_t < 50)) {
        bool bar = scene == S_FILM && (dragging || !f.playing || f.over || (int)(bar_until - TickCount()) > 0);
        draw_picture();
        draw_subs(bar);
        if (scene == S_DIM)
            curtains(0, 0, w, h, MAX(0, MIN(256, (scene_t - 36) * 256 / 80)));
        else if (scene == S_END)
            curtains(0, 0, w, h, MAX(0, 256 - scene_t * 256 / 50));
        else if (bar)
            draw_bar();
        if (notice[0]) {
            cv_font(kFontSans, 13, 1);
            int tw = cv_width(notice);
            shade((w - tw) / 2 - 14, 52, tw + 28, 28, 8, 190);
            cv_centre(w / 2, 71, notice, 0xffe0a0);
        }
        return;
    }
    if (!room_ok || room.w != w || room.h != h) {
        if (room.gw)
            NFDisposeGWorld(room.gw);
        room.gw = 0;
        if ((room_ok = cv_new(&room, w, h)))
            house(w, h, &st);
        cv_use(&app_canvas);
    }
    if (room_ok)
        memcpy(cv_px, Gn(rd32(rd32(GetGWorldPixMap(room.gw))), (uint32_t)(w * h * 4)), (size_t)(w * h * 4));
    else
        house(w, h, &st);
    marquee(w, 76, tick / 16);
    curtains(st.left, st.top, st.right - st.left, st.bottom - st.top, 0);
    stalls(w, h, st.bottom + 14, edwin_look, tick * 2, tick - blink_at < 8);
    if (scene == S_FOYER) {
        draw_card();
        return;
    }
    /* the stage comes up to meet you */
    int k = scene == S_DIM ? MIN(scene_t, 30) : MAX(0, 80 - scene_t);
    k = k * k * (90 - 2 * k) / 27;      /* of 1000, gently */
    int x0 = st.left * (1000 - k) / 1000, y0 = st.top * (1000 - k) / 1000, x1 = st.right + (w - st.right) * k / 1000, y1 = st.bottom + (h - st.bottom) * k / 1000;
    curtains(x0, y0, x1 - x0, y1 - y0, 0);
}

/* ---- going in and coming out ---- */
static void go(int s) { scene = s, scene_at = TickCount(), scene_t = 0, app_dirty = true; }
static bool to_path(FSSpec *s, const char *path, const char *end)
{
    char p[520];
    int n = (int)strlen(path), dot = n;
    for (int i = n - 1; i > 0 && path[i] != '/'; i--)
        if (path[i] == '.') {
            dot = i;
            break;
        }
    if (dot + 12 >= (int)sizeof p)
        return false;
    memcpy(p, path, (size_t)dot);
    ksnprintf(p + dot, sizeof p - (size_t)dot, "%s", end);
    return NFPathToSpec(p, s) == noErr;
}
static void find_subs(const char *path)
{
    static const char *const ends[] = { ".srt", ".en.srt", ".eng.srt", ".SRT" };
    FSSpec s;
    int16_t ref;
    ncues = 0;
    for (unsigned i = 0; i < ARRAY_SIZE(ends); i++) {
        if (!to_path(&s, path, ends[i]) || FSpOpenDF(&s, fsRdPerm, &ref) != noErr)
            continue;
        int32_t n = 0;
        GetEOF(ref, &n);
        n = MIN(n, 2 << 20);
        char *d = n > 0 ? NFBorrow(n + 1) : NULL;
        if (d) {
            FSRead(ref, &n, d);
            subs_read(d, n);
            NFGiveBack(d);
        }
        FSClose(ref);
        if (ncues)
            return;
    }
}
static uint32_t now_key(void) { return key_of(title, f.size); }
static void keep_stub(void)             /* the torn half of the ticket */
{
    if (f.state != F_READY || !f.h.first || f.length <= 0)
        return;
    struct stub *s = stub_of(now_key(), true);
    s->len = (int32_t)(f.length / 1000000);
    s->at = f.over || f.now > f.length - MAX(f.length / 50, 2000000) ? 0 : (int32_t)(f.now / 1000000);
    s->when = NFClockNow();
    if (f.shown >= 0 && f.h.ow > SHOW_W && f.h.oh > 20 && !(f.over && s->pic[500])) {
        const uint32_t *p = f.h.easel[f.shown].px;
        int ow = f.h.ow, oh = f.h.oh, k = MAX(ow * 256 / SHOW_W, 1), th = MIN(SHOW_H, oh * 256 / k), top = (SHOW_H - th) / 2;
        memset(s->pic, 0, sizeof s->pic);
        for (int y = 0; y < th; y++)
            for (int x = 0; x < SHOW_W; x++) {
                uint32_t r = 0, g = 0, b = 0;
                for (int q = 0; q < 16; q++) {          /* sixteen of the dots that go into it */
                    uint32_t v = p[MIN((y * 64 + (q >> 2) * 16 + 8) * k / 16384, oh - 1) * ow + MIN((x * 64 + (q & 3) * 16 + 8) * k / 16384, ow - 1)];
                    r += v >> 8 & 255, g += v >> 16 & 255, b += v >> 24;
                }
                s->pic[(top + y) * SHOW_W + x] = (uint16_t)((r >> 7) << 11 | (g >> 6) << 5 | b >> 7);
            }
    }
    app_save("Fleapit Stubs", stubs, sizeof stubs);
}
static void sized(void)
{
    if (f.state == F_READY && f.pw) {
        Rect r = picture_at();
        if (!film_size(r.right - r.left, r.bottom - r.top)) {
            f.state = F_FAILED;
            f.why = "There isn't enough memory for pictures of this size.";
        }
    }
}
static void pointer(bool there)
{
    if (there == !pointer_away)
        return;
    pointer_away = !there;
    if (there)
        ShowCursor();
    else
        HideCursor();
}
static void leave_film(bool at_once)
{
    pointer(true);
    keep_stub();
    film_play(false);
    playing_say("", "");
    dragging = false;
    if (at_once) {
        film_close();
        go(S_FOYER);
    } else {
        go(S_END);
    }
    DisableItem(GetMenuHandle(M_FILE), I_FOYER);
}
static void complain(const char *why)
{
    uint8_t a[256], b[256];
    ParamText(nf_pstr(a, why ? why : "This film can't be shown."), nf_pstr(b, ""), nf_pstr(b, ""), nf_pstr(b, ""));
    pointer(true);
    StopAlert(200, 0);
    app_dirty = true;
}
static void show(const char *path, const char *name)
{
    if (scene != S_FOYER)
        leave_film(true);
    ksnprintf(title, sizeof title, "%s", name);
    struct stub *s = stub_of(key_of(title, NFFileSize(path)), false);
    bool ok = film_open(path, s ? (int64_t)s->at * 1000000 : 0);
    if (!ok) {
        char why[256];
        ksnprintf(why, sizeof why, "%s", f.why);
        film_close();
        complain(why);
        return;
    }
    notice[0] = 0;
    find_subs(path);
    if (f.reel.sound == SOUND_OTHER) {
        char t[120];
        ksnprintf(t, sizeof t, "Its sound is %s, which the Fleapit hasn't got: a silent film, then", f.reel.a_name[0] ? f.reel.a_name : "of a kind");
        tell(t), notice_until += 240;
    } else if (s && s->at) {
        tell("Carrying on from where you left");
        notice_until += 120;
    }
    go(S_DIM);
}
static void show_spec(const FSSpec *spec)
{
    char p[400], n[64];
    if (NFSpecToPath(spec, p, sizeof p) != noErr)
        return;
    name_of(spec->name, n, true);
    show(p, n);
}
static void choose(void)
{
    StandardFileReply r;
    StandardGetFile(0, -1, 0, &r);
    app_dirty = true;
    if (r.sfGood)
        show_spec(&r.sfFile);
}
static void play_or_pause(void)
{
    if (f.state != F_READY || scene != S_FILM)
        return;
    if (f.over) {
        film_seek(0);
        film_play(true);
    } else {
        film_play(!f.playing);
    }
    show_bar();
}
static void jump(int secs)
{
    if (scene != S_FILM)
        return;
    film_seek(f.now + (int64_t)secs * 1000000);
    show_bar();
}
static void louder(int d)
{
    char t[32];
    set_loudness(loudness + d);
    prefs.loud = loudness;
    ksnprintf(t, sizeof t, "Loudness %d", loudness);
    if (scene != S_FOYER)
        tell(t);
}
static void toggle_subs(void)
{
    if (!ncues) {
        tell("No subtitles: they go beside the film, in a file with its name that ends in .srt");
        return;
    }
    prefs.subs = !prefs.subs;
    tell(prefs.subs ? "Subtitles on" : "Subtitles off");
}

/* ---- the program ---- */
static void tick(void)
{
    uint32_t now = TickCount();
    static uint32_t drawn, stirred;
    int was = scene_t;
    scene_t = (int)(now - scene_at);
    if ((int)now > edwin_until) {       /* he watches the screen, more or less */
        edwin_look = scene == S_FOYER && cv_rand(3) == 0 ? 2 : cv_rand(4) ? 0 : cv_rand(2) * 2 - 1;
        edwin_until = (int)now + 90 + cv_rand(300);
    }
    if ((int)now - blink_at > 200 + cv_rand(400))
        blink_at = (int)now;
    if (notice[0] && (int)(now - notice_until) > 0)
        notice[0] = 0, app_dirty = true;
    if (scene == S_FOYER) {
        search_on();
        Point p;
        app_get_mouse(&p);
        Rect c = card();
        int old = hover, i = (p.v - c.top - 46) / ROW;
        hover = app_win == FrontWindow() && p.h > c.left + 10 && p.h < c.right - 10 && p.v >= c.top + 46 && i < card_rows() && scroll + i < nfilms ? scroll + i : -1;
        if (hover != old || now - drawn >= 5)
            drawn = now, app_dirty = true;
        return;
    }
    bool fresh = film_tick();
    if (f.pw && !f.h.ow)
        sized();
    if (f.state == F_FAILED) {
        char why[256];
        ksnprintf(why, sizeof why, "%s", f.why ? f.why : "This film can't be shown.");
        leave_film(true);
        complain(why);
        return;
    }
    if (scene == S_DIM) {
        app_dirty = true;
        if (scene_t >= 40 && !f.h.first)
            scene_at = now - 40, scene_t = 40;          /* not before there is something to see */
        if (scene_t >= 60 && was < 60)
            film_play(true);
        if (scene_t > 120) {
            go(S_FILM);
            f.playing = true;
            EnableItem(GetMenuHandle(M_FILE), I_FOYER);
        }
        return;
    }
    if (scene == S_END) {
        app_dirty = true;
        if (scene_t > 80) {
            film_close();
            go(S_FOYER);
        }
        return;
    }
    if (fresh)
        app_dirty = true;
    Point p;
    static Point last;
    app_get_mouse(&p);
    bool front = app_win == FrontWindow();
    if (front && (ABS(p.h - last.h) > 1 || ABS(p.v - last.v) > 1)) {
        last = p;
        show_bar();
    }
    int a = 0, o = control_at(p.h, p.v, &a);
    if (o != over_what)
        over_what = o, app_dirty = true;
    if (o != C_NONE && front)
        bar_until = MAX(bar_until, (int)now + 30);
    bool bar = dragging || !f.playing || f.over || bar_until - (int)now > 0;
    static bool had_bar;
    if (bar != had_bar || (bar && now - drawn >= 6))
        had_bar = bar, drawn = now, app_dirty = true;
    pointer(bar || !front);
    if (f.playing && !f.over && now - stirred > 300)
        stirred = now, NFStir();
    playing_say(f.playing && !f.over ? title : "", "The Fleapit");
    if (f.over)
        leave_film(false);
}
static void press(int x, int y, int clicks, int mods)
{
    (void)mods;
    if (scene == S_FOYER) {
        Rect c = card();
        int i = (y - c.top - 46) / ROW;
        if (x > c.left + 10 && x < c.right - 10 && y >= c.top + 46 && i < card_rows() && scroll + i < nfilms) {
            struct showing s = films[scroll + i];
            show(s.path, s.name);
        } else {                        /* somebody is stroking the cat */
            edwin_look = 2, edwin_until = (int)TickCount() + 200;
        }
        return;
    }
    if (scene != S_FILM)
        return;
    int along = 0, c = control_at(x, y, &along);
    show_bar();
    switch (c) {
    case C_PLAY: play_or_pause(); break;
    case C_BACK: jump(-10); break;
    case C_ON: jump(10); break;
    case C_LINE: dragging = true, drag_to = along; break;
    case C_LOUD: set_loudness(along), prefs.loud = loudness, dragging = false, over_what = C_LOUD; break;
    case C_SUBS: toggle_subs(); break;
    case C_FULL: app_fill_screen(!app_filling); break;
    case C_FOYER: leave_film(false); break;
    default:
        if (clicks == 2)
            app_fill_screen(!app_filling), film_play(true);
        else if (clicks == 1)
            play_or_pause();
    }
}
static void drag(int x, int y)
{
    int along = 0;
    if (scene != S_FILM)
        return;
    Rect b = bar_at();
    if (dragging)
        control_at(MAX(b.left + 63, MIN(b.right - 63, x)), b.top + 10, &along), drag_to = along, app_dirty = true;
    else if (over_what == C_LOUD)
        control_at(MAX(b.left + 53, MIN(b.left + 167, x)), b.top + 50, &along), set_loudness(along), prefs.loud = loudness, app_dirty = true;
    (void)y;
}
static void release(int x, int y)
{
    (void)x, (void)y;
    if (dragging)
        film_seek(f.length / 1000 * drag_to);
    dragging = false;
}
static void key(int ch, int vk, int mods)
{
    (void)vk, (void)mods;
    if (scene == S_FOYER) {
        if (ch == 30)
            scroll--;
        else if (ch == 31)
            scroll++;
        else if ((ch == 13 || ch == ' ') && nfilms)
            show(films[hover >= 0 ? hover : scroll].path, films[hover >= 0 ? hover : scroll].name);
        app_dirty = true;
        return;
    }
    if (ch == 27) {
        if (app_filling)
            app_fill_screen(false);
        else
            leave_film(false);
        return;
    }
    switch (ch) {
    case ' ': case 13: play_or_pause(); break;
    case 28: jump(-10); break;
    case 29: jump(10); break;
    case 30: louder(5); break;
    case 31: louder(-5); break;
    case 'f': case 'F': app_fill_screen(!app_filling); break;
    case 's': case 'S': toggle_subs(); break;
    }
}
static void wheel(int x, int y, int n)
{
    (void)x, (void)y;
    if (scene == S_FOYER)
        scroll -= n, app_dirty = true;
    else
        louder(n * 3);
}
static void menus(void)
{
    MenuHandle fm = GetMenuHandle(M_FILM), fi = GetMenuHandle(M_FILE);
    bool on = scene == S_FILM;
    static const int8_t items[] = { I_PLAY, I_TOP, I_BACK, I_ON, I_SUBS };
    for (unsigned i = 0; i < ARRAY_SIZE(items); i++)
        on ? EnableItem(fm, items[i]) : DisableItem(fm, items[i]);
    on ? EnableItem(fi, I_FOYER) : DisableItem(fi, I_FOYER);
    scene == S_FOYER ? EnableItem(fi, I_LOOK) : DisableItem(fi, I_LOOK);
    SetMenuItemText(fm, I_PLAY, nf_pstr((Str255){ 0 }, on && f.playing ? "Pause" : "Play"));
    CheckItem(fm, I_SUBS, prefs.subs);
    CheckItem(fm, I_BIG, prefs.big);
}
static void command(int menu, int item)
{
    if (menu == M_FILE && item == I_OPEN)
        choose();
    else if (menu == M_FILE && item == I_FOYER && scene == S_FILM)
        leave_film(false);
    else if (menu == M_FILE && item == I_LOOK)
        look_again();
    else if (menu == M_FILE && item == I_QUIT)
        app_quit = true;
    else if (menu == M_FILM && item == I_PLAY)
        play_or_pause();
    else if (menu == M_FILM && item == I_TOP && scene == S_FILM)
        film_seek(0), film_play(true);
    else if (menu == M_FILM && (item == I_BACK || item == I_ON))
        jump(item == I_BACK ? -10 : 10);
    else if (menu == M_FILM && (item == I_LOUDER || item == I_QUIETER))
        louder(item == I_LOUDER ? 5 : -5);
    else if (menu == M_FILM && item == I_SUBS)
        toggle_subs();
    else if (menu == M_FILM && item == I_BIG)
        prefs.big = !prefs.big, sized(), app_dirty = true;
}
static void button(int id)
{
    if (id == 1 && scene == S_FOYER)
        choose();
}
static bool event(const EventRecord *e) /* the card's button is only there when the card is */
{
    if (e->what == mouseDown)
        app_button(1)->off = scene != S_FOYER;
    return false;
}
static bool closing(void)
{
    if (scene != S_FOYER)
        leave_film(true);
    film_close();
    app_save("Fleapit", &prefs, sizeof prefs);
    return true;
}
static void resized(void)
{
    room_ok = false;
    sized();
    if (app_filling)
        show_bar();
}
static void start(void)
{
    __typeof__(prefs) was;
    if (app_load("Fleapit", &was, sizeof was) == (int32_t)sizeof was && was.magic == prefs.magic)
        prefs = was;
    if (app_load("Fleapit Stubs", stubs, sizeof stubs) != (int32_t)sizeof stubs)
        memset(stubs, 0, sizeof stubs);
    loudness = MAX(0, MIN(100, prefs.loud));
    cv_seed ^= (NFClockNow() + TickCount()) * 2654435761u | 1;
    house_new();
    app_add_button(1, B_PUSH, 0, 0, 140, 24, "Open a Film...");
    look_again();
}
int main(void)
{
    static struct app a = {
        .name = "Fleapit", .creator = FOUR_CC('N', 'f', 'F', 'p'), .w = W, .h = H, .period = 1, .background = true, .fit = FIT_FLOW, .minw = 640, .minh = 440,
        .start = start, .tick = tick, .draw = draw, .press = press, .drag = drag, .release = release, .key = key, .menus = menus, .command = command,
        .button = button, .event = event, .close = closing, .resized = resized, .wheel = wheel, .open = show_spec,
    };
    return app_run(&a);
}
