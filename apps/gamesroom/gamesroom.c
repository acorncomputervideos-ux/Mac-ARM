/*
 * The Games Room - every game on one big shelf, to be worked from the sofa
 * (2.0; original; docs/GAMESROOM.md). The covers are the games' own
 * pictures; the trophies and best scores come from the file the system
 * keeps (src/include/trophies.h); what was played when is this program's.
 */
#include "apps/common/app.h"
#include "apps/common/trophies.h"
#include "apps/common/when.h"

enum { M_FILE = 129, I_PLAY = 1, I_TROPHIES, I_QUIT = 4 };
enum { CW = 576, CH = 360 };
enum { SND_SLIP = 200, SND_INTO, SND_BACK };
enum { SHELF, CABINET };
enum { GR_MAGIC = 0x47527231, KEPT = 48 };
static struct { uint32_t magic, turn; struct { uint32_t last; uint16_t times, pad; uint32_t secs; } g[KEPT]; } prefs;
static const char *const tab_name[] = { "Everything", "For Two", "A Quick Go", "A Long Evening" };
enum { TABS = ARRAY_SIZE(tab_name) };

static uint32_t *cover[TGAMES];         /* 00 RR GG BB in memory, as the canvas */
static uint32_t glow[TGAMES][4];        /* its corners, dark: what the room is lit by */
static bool here[TGAMES];               /* it is on the card */
static int list[TGAMES], nlist, sel, tab, screen;
static int32_t pos;                     /* where the shelf has got to, in 256ths of a cover */
static int32_t light[4][3];            /* the light in the corners now, 16.16 */
static bool ready, up, moving = true, small;
static int out = -1;                    /* the game that is being played */
static uint32_t out_at, out_seen, minute;
static struct { uint32_t won; uint32_t when[TROPHIES_EACH]; int32_t best[5]; int nbest; } tally[TGAMES];
static int all_won, all_of;

/* ---- letters to be read from the sofa: 'GRfn', see resources.py ---- */
enum { F_BIG, F_MID, F_TEXT, F_SMALL };
static const uint8_t *fonts[8];
static const uint8_t *font_of(int f) { return fonts[f + small * 4]; }
static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static const uint8_t *glyph(const uint8_t *f, int c)
{
    c &= 255;
    int i = c >= 32 && c < 127 ? c - 32 : c == 0xc9 ? 95 : c == 0xa9 ? 96 : c == 0xd5 ? '\'' - 32 : '?' - 32;
    return f + 4 + i * 12;
}
static int wide(int font, const char *s)
{
    const uint8_t *f = font_of(font);
    int w = 0;
    for (; *s; s++) {
        const uint8_t *g = glyph(f, *s);
        w += g[4] | g[5] << 8;
    }
    return (w + 32) >> 6;
}
static int high(int font) { return font_of(font)[2]; }
static int text(int x, int y, int font, const char *s, uint32_t c)      /* y: the baseline */
{
    const uint8_t *f = font_of(font), *bits = f + 4 + 97 * 12;
    int at = x << 6;
    for (; *s; s++) {
        const uint8_t *g = glyph(f, *s), *a = bits + le32(g + 8);
        int x0 = ((at + 32) >> 6) + (int8_t)g[2], y0 = y + (int8_t)g[3];
        for (int j = 0; j < g[1]; j++)
            for (int i = 0; i < g[0]; i++, a++) {
                int px = x0 + i, py = y0 + j;
                if (*a && px >= 0 && py >= 0 && px < cv->w && py < cv->h)
                    cv_set(px, py, *a == 255 ? c : cv_mix(cv_get(px, py), c, *a + (*a >> 7)));
            }
        at += g[4] | g[5] << 8;
    }
    return (at + 32) >> 6;
}
static void middle(int x, int y, int font, const char *s, uint32_t c) { text(x - wide(font, s) / 2, y, font, s, c); }

/* ---- what there is ---- */
static uint32_t *pixels(int w, int h)
{
    Ptr p = NewPtr(w * h * 4);
    return p ? Gn(p, (uint32_t)(w * h * 4)) : 0;
}
static bool load_cover(int g)
{
    if (cover[g])
        return true;
    Handle h = GetResource(FOUR_CC('G', 'R', 'c', 'v'), (int16_t)(128 + g));
    if (!h)
        return false;
    HLock(h);
    uint32_t n = (uint32_t)GetHandleSize(h);
    NFPictureInfo info;
    int32_t ref = NFOpenPictureData(Gn(rd32(h), n), (int32_t)n, &info);
    uint32_t *px = ref > 0 ? pixels(CW, CH) : 0;
    bool ok = px && NFCopyPicture(ref, 0, 0, 0, 0, info.width, info.height, px, CW, CW, CH) == noErr;
    if (ref > 0)
        NFClosePicture(ref);
    HUnlock(h), ReleaseResource(h);
    if (!ok)
        return false;
    cover[g] = px;
    for (int k = 0; k < 4; k++) {       /* each quarter's colour, made the light of a dark room */
        uint32_t r = 0, gr = 0, b = 0, m = 0;
        for (int y = k / 2 * (CH / 2); y < k / 2 * (CH / 2) + CH / 2; y += 6)
            for (int x = k % 2 * (CW / 2); x < k % 2 * (CW / 2) + CW / 2; x += 6, m++) {
                uint32_t c = __builtin_bswap32(px[y * CW + x]);
                r += c >> 16 & 255, gr += c >> 8 & 255, b += c & 255;
            }
        r /= m, gr /= m, b /= m;
        uint32_t least = MIN(MIN(r, gr), b) * 3 / 4;    /* more of a colour than an average is */
        r -= least, gr -= least, b -= least;
        uint32_t most = MAX(MAX(r, gr), MAX(b, 12u)), to = k < 2 ? 104 : 60;
        glow[g][k] = r * to / most << 16 | gr * to / most << 8 | b * to / most;
    }
    return true;
}
static bool spec_of(int g, FSSpec *s)
{
    char path[96];
    FInfo fi;
    ksnprintf(path, sizeof path, "/boot/Applications/%s", tg_games[g].name);
    return !NFPathToSpec(path, s) && FSpGetFInfo(s, &fi) == noErr;
}
static void fill_shelf(bool keep)       /* those of this tab, the last one played first */
{
    int was = nlist ? list[sel] : -1;
    nlist = 0;
    for (int g = 0; g < TGAMES; g++) {
        if (!here[g] || (tab && !(tg_games[g].sorts >> (tab - 1) & 1)))
            continue;
        int i = nlist++;
        for (; i && prefs.g[list[i - 1]].last < prefs.g[g].last; i--)
            list[i] = list[i - 1];
        list[i] = g;
    }
    sel = 0;
    for (int i = 0; keep && i < nlist; i++)
        if (list[i] == was)
            sel = i;
    pos = sel * 256;
    moving = true;
}
/* The system's file: lines of words with tabs between. */
static const char *word(const char **p, const char *e, int *n)
{
    const char *s = *p, *q = s;
    while (q < e && *q != '\t')
        q++;
    *n = (int)(q - s);
    *p = q < e ? q + 1 : e;
    return s;
}
static uint32_t value(const char *s, int n, bool *minus)
{
    uint32_t v = 0;
    *minus = n && *s == '-';
    for (int i = *minus; i < n && s[i] >= '0' && s[i] <= '9'; i++)
        v = v * 10 + (uint32_t)(s[i] - '0');
    return v;
}
static void read_tally(void)
{
    enum { ROOM = 65536 };
    static char *buf;
    memset(tally, 0, sizeof tally);
    all_won = all_of = 0;
    for (int g = 0; g < TGAMES; g++)
        all_of += here[g] ? tg_count(g) : 0;
    if (!buf)
        buf = (char *)pixels(ROOM / 4, 1);
    int32_t n = buf ? app_load("Trophies", buf, ROOM) : 0;
    for (const char *p = buf, *end = buf + MAX(n, 0); p < end;) {
        const char *e = p;
        while (e < end && *e != '\n')
            e++;
        int kn, gn, vn, wn, g = 0;
        bool minus, no;
        const char *k = word(&p, e, &kn), *name = word(&p, e, &gn), *v = word(&p, e, &vn), *w = word(&p, e, &wn);
        uint32_t val = value(v, vn, &minus), when = value(w, wn, &no);
        p = e + 1;
        while (g < TGAMES && !((int)strlen(tg_games[g].name) == gn && !memcmp(name, tg_games[g].name, (size_t)gn)))
            g++;
        if (g == TGAMES)
            continue;
        if (kn == 6 && !memcmp(k, "trophy", 6)) {
            for (int i = 0; i < tg_count(g); i++)
                if (tg_games[g].t[i].n == val && !(tally[g].won >> i & 1))
                    tally[g].won |= 1u << i, tally[g].when[i] = when, all_won += here[g];
        } else if (kn == 5 && !memcmp(k, "score", 5) && tally[g].nbest < 5) {
            tally[g].best[tally[g].nbest++] = minus ? -(int32_t)val : (int32_t)val;
        }
    }
}
static int won_of(int g) { int n = 0; for (uint32_t v = tally[g].won; v; v >>= 1) n += v & 1; return n; }
static void commas(char *s, size_t n, int32_t v)
{
    if (v >= 1000000)
        ksnprintf(s, n, "%d,%03d,%03d", v / 1000000, v / 1000 % 1000, v % 1000);
    else if (v >= 1000)
        ksnprintf(s, n, "%d,%03d", v / 1000, v % 1000);
    else
        ksnprintf(s, n, "%d", v);
}
static void score_text(int g, int32_t v, char *s, size_t n)
{
    switch (tg_games[g].unit) {
    case TU_TIME: ksnprintf(s, n, "%d:%02d", v / 60, v % 60); break;
    case TU_STROKES: ksnprintf(s, n, "%d strokes", v); break;
    case TU_BREAK: ksnprintf(s, n, "a break of %d", v); break;
    case TU_PEOPLE: commas(s, n, v), ksnprintf(s + strlen(s), n - strlen(s), " people"); break;
    default: commas(s, n, v), ksnprintf(s + strlen(s), n - strlen(s), " points"); break;
    }
}

/* ---- drawing ---- */
/* The room: dark, lit in its four corners by the colours of the chosen
 * game's picture, with a pattern too fine to see that keeps the ramps smooth. */
static void draw_room(void)
{
    static const uint8_t grain[4][4] = { { 0, 128, 32, 160 }, { 192, 64, 224, 96 }, { 48, 176, 16, 144 }, { 240, 112, 208, 80 } };
    int w = cv->w, h = cv->h;
    for (int y = 0; y < h; y++) {
        int32_t v[3], d[3];
        for (int k = 0; k < 3; k++) {
            int32_t l = light[0][k] + (int32_t)((int64_t)(light[2][k] - light[0][k]) * y / h), r = light[1][k] + (int32_t)((int64_t)(light[3][k] - light[1][k]) * y / h);
            v[k] = l, d[k] = (r - l) / w;
        }
        uint32_t *to = cv_px + y * w;
        const uint8_t *gr = grain[y & 3];
        for (int x = 0; x < w; x++) {
            int32_t g = gr[x & 3] << 8;
            to[x] = __builtin_bswap32((uint32_t)((v[0] + g) >> 16) << 16 | (uint32_t)((v[1] + g) >> 16) << 8 | (uint32_t)((v[2] + g) >> 16));
            v[0] += d[0], v[1] += d[1], v[2] += d[2];
        }
    }
}
static uint32_t halfway(uint32_t a, uint32_t b, uint32_t t)     /* two colours in memory order, t of 256 */
{
    uint32_t odd = ((a >> 8 & 0xff00ff) * (256 - t) + (b >> 8 & 0xff00ff) * t) & 0xff00ff00, even = ((a & 0xff00ff) * (256 - t) + (b & 0xff00ff) * t) >> 8 & 0xff00ff;
    return odd | even;
}
/* A cover w wide with its middle there, as bright as `bright` of 256, and under it its reflection. */
static void draw_cover(int g, int cx, int cy, int w, int bright, bool mirror)
{
    const uint32_t *px = cover[g];
    int h = w * CH / CW, x0 = cx - w / 2, y0 = cy - h / 2, r = MAX(w / 42, 6), deep = mirror ? h / 5 : 0;
    if (!px || w < 8 || x0 >= cv->w || x0 + w <= 0)
        return;
    uint32_t sx = ((CW - 1) << 16) / (uint32_t)w, sy = ((CH - 1) << 16) / (uint32_t)h;
    for (int y = 0; y < h + deep; y++) {
        int row = y < h ? y : 2 * h - 1 - y, at = y0 + y + (y >= h ? 3 : 0), pale = y < h ? 256 : 96 - 96 * (y - h) / MAX(deep, 1);
        if (at < 0 || at >= cv->h)
            continue;
        uint32_t v = (uint32_t)row * sy, fy = v >> 8 & 255;
        const uint32_t *a = px + (v >> 16) * CW, *b = a + CW;
        uint32_t *to = cv_px + at * cv->w;
        int from = MAX(0, -x0), end = MIN(w, cv->w - x0);
        for (int x = from; x < end; x++) {
            uint32_t u = (uint32_t)x * sx, i = u >> 16, fx = u >> 8 & 255;
            uint32_t c = halfway(halfway(a[i], a[i + 1], fx), halfway(b[i], b[i + 1], fx), fy);
            int k = pale;
            int ex = x < r ? r - x : x >= w - r ? x - (w - r) + 1 : 0, ey = row < r ? r - row : row >= h - r ? row - (h - r) + 1 : 0;
            if (ex && ey) {             /* a round corner */
                int far = cv_sqrt((int64_t)(ex * ex + ey * ey) * 256) - r * 16;
                k = far >= 16 ? 0 : far <= 0 ? k : k * (16 - far) / 16;
            }
            if (bright < 256)
                c = halfway(0, c, (uint32_t)bright);
            to[x0 + x] = k >= 256 ? c : halfway(to[x0 + x], c, (uint32_t)k);
        }
    }
}
static void draw_cup(int x, int y, int s, bool won)     /* its middle; s: how high */
{
    uint32_t a = won ? 0xffe890 : 0x8a84a8, b = won ? 0xd08a14 : 0x5c5680, dark = won ? 0x8a5a08 : 0x3c3658;
    int al = won ? 255 : 120;
#define C(v) ((v) * s * 16 / 100)
#define AT(px, py) x * 16 + C(px), y * 16 + C(py)
    for (int k = -1; k <= 1; k += 2) {
        cv_begin(), cv_ellipse(AT(k * 32, -24), C(17), C(15)), cv_arc(AT(k * 32, -24), C(10), C(9), 0, 252), cv_hole();
        cv_fill_at(a, b, al, 0, 0);
    }
    cv_begin(), cv_pt(AT(-33, -44)), cv_pt(AT(33, -44)), cv_curve(AT(32, -6), AT(14, 8), AT(6, 12)), cv_pt(AT(5, 28)), cv_pt(AT(20, 36)), cv_pt(AT(20, 48)), cv_pt(AT(-20, 48)), cv_pt(AT(-20, 36)), cv_pt(AT(-5, 28)), cv_pt(AT(-6, 12)),
        cv_curve(AT(-14, 8), AT(-32, -6), AT(-33, -44)), cv_close();
    cv_fill_at(a, b, al, 0, 0);
    cv_begin(), cv_ellipse(AT(0, -43), C(33), C(7)), cv_fill_at(dark, dark, al, 0, 0);
#undef AT
#undef C
}
static int pill(int x, int y, const char *s, bool on)   /* y: its baseline; where it ends */
{
    int w = wide(F_SMALL, s), h = high(F_SMALL);
    if (on)
        cv_box(x - h * 3 / 4, y - h * 5 / 4 + h / 6, w + h * 3 / 2, h * 8 / 5, h * 4 / 5, 0xffffff, 0xe4dcff);
    text(x, y, F_SMALL, s, on ? 0x2c1c66 : 0xc8c0e4);
    return x + w;
}
/* What to press: on a controller its own buttons, else the keys' names. */
static int hint(int x, int y, int button, const char *key, const char *what)
{
    int how = NFLastInput(), r = high(F_SMALL) * 3 / 4, mid = y - high(F_SMALL) * 2 / 5 + 1;
    if (how) {
        static const uint32_t col[3] = { 0x58b868, 0xd85058, 0x4880d8 };
        cv_disc(x + r, mid, r, how == 2 ? 0x30284c : cv_mix(col[button], 0xffffff, 40), how == 2 ? 0x1c1630 : col[button]);
        if (how == 2) {                 /* a cross, a circle, a square */
            int q = r * 9 / 20, cx = (x + r) * 16, cy = mid * 16;
            static const uint32_t sign[3] = { 0x9cb4f0, 0xf08c94, 0xf0a0dc };
            if (button == 0)
                cv_stroke(cx - q * 16, cy - q * 16, cx + q * 16, cy + q * 16, 36, sign[0]), cv_stroke(cx + q * 16, cy - q * 16, cx - q * 16, cy + q * 16, 36, sign[0]);
            else if (button == 1)
                cv_begin(), cv_ellipse(cx, cy, q * 19, q * 19), cv_arc(cx, cy, q * 19 - 34, q * 19 - 34, 0, 252), cv_hole(), cv_fill(sign[1], sign[1]);
            else
                for (int k = 0; k < 4; k++)
                    cv_stroke(cx + (k == 1 || k == 2 ? q : -q) * 16, cy + (k >= 2 ? q : -q) * 16, cx + (k < 2 ? q : -q) * 16, cy + (k == 1 || k == 2 ? q : -q) * 16, 36, sign[2]);
        } else {
            char l[2] = { "ABX"[button], 0 };
            middle(x + r, y, F_SMALL, l, 0xffffff);
        }
        x += 2 * r;
    } else {
        int w = wide(F_SMALL, key), h = high(F_SMALL);
        cv_box(x, y - h * 9 / 10, w + h, h * 13 / 10, h / 4, 0x6c62a0, 0x4a4078);
        text(x + h / 2, y, F_SMALL, key, 0xffffff);
        x += w + h;
    }
    return text(x + high(F_SMALL) * 2 / 5, y, F_SMALL, what, 0xc8c0e4) + high(F_SMALL) * 3 / 2;
}
static int edge(void) { return cv->w / 24; }
static int cover_wide(void) { return MIN(cv->w * 52 / 100, cv->h * 48 / 100 * CW / CH); }
static int shelf_mid(void) { return cv->h * 39 / 100; }
static void place_of(int i, int *cx, int *w, int *bright)       /* the i'th cover, with the shelf where it is */
{
    int o = i * 256 - pos, a = ABS(o), big = cover_wide(), less = big * 62 / 100, gap = big / 14, near = (big + less) / 2 + gap;
    int x = a <= 256 ? near * a / 256 : near + (less + gap) * (a - 256) / 256;
    *cx = cv->w / 2 + (o < 0 ? -x : x);
    *w = a >= 256 ? less : big - (big - less) * a / 256;
    *bright = a >= 256 ? 150 : 256 - 106 * a / 256;
}
static void played_text(int g, char *s, size_t n)
{
    uint32_t t = prefs.g[g].times, m = prefs.g[g].secs / 60;
    if (!t)
        ksnprintf(s, n, "Not played from here yet");
    else if (m >= 60)
        ksnprintf(s, n, "Played %u time%s, %u h %u min", t, t == 1 ? "" : "s", m / 60, m % 60);
    else
        ksnprintf(s, n, m ? "Played %u time%s, %u min" : "Played %u time%s", t, t == 1 ? "" : "s", m);
}
static void draw_top(void)
{
    int m = edge(), y = m + high(F_MID) / 3;
    char s[48];
    struct when t = when_of(NFClockNow());
    int x = text(m, y, F_MID, "Games Room", 0xffffff) + high(F_MID);
    if (screen == SHELF)
        for (int i = 0; i < TABS; i++)
            x = pill(x, y - 1, tab_name[i], i == tab) + high(F_SMALL) * 3 / 2;
    ksnprintf(s, sizeof s, "%d:%02d", t.hour, t.minute);
    x = cv->w - m - wide(F_MID, s);
    text(x, y, F_MID, s, 0xffffff);
    ksnprintf(s, sizeof s, "%d of %d", all_won, all_of);
    x -= wide(F_SMALL, s) + high(F_MID);
    text(x, y - 1, F_SMALL, s, 0xe0d8f8);
    draw_cup(x - high(F_MID) / 2, y - high(F_MID) / 3, high(F_MID) * 3 / 4, all_won > 0);
}
static void draw_shelf(void)
{
    char s[96];
    int mid = cv->w / 2, m = edge();
    if (!nlist) {
        middle(mid, cv->h / 2, F_MID, "There is nothing on this shelf yet.", 0xffffff);
        middle(mid, cv->h / 2 + high(F_TEXT) * 3 / 2, F_TEXT, "Corner Shop has plenty.", 0xc8c0e4);
    } else {
        for (int far = nlist; far >= 0; far--)          /* the chosen one last, over the others */
            for (int k = -1; k <= 1; k += 2) {
                int i = (pos + 128) / 256 + k * far, cx, w, b;
                if (i < 0 || i >= nlist || (!far && k > 0))
                    continue;
                place_of(i, &cx, &w, &b);
                if (cx + w / 2 > 0 && cx - w / 2 < cv->w && load_cover(list[i]))
                    draw_cover(list[i], cx, shelf_mid(), w, b, true);
            }
        int g = list[sel], big = cover_wide(), y = shelf_mid() + big * CH / CW / 2 + big * CH / CW / 5 + high(F_BIG) * 3 / 5;
        middle(mid, y, F_BIG, tg_games[g].name, 0xffffff);
        y += high(F_TEXT) * 5 / 4;
        middle(mid, y, F_TEXT, out == g ? "Starting\xc9" : tg_games[g].line, 0xd8d0f0);
        y += high(F_TEXT) * 9 / 5;
        int n = tg_count(g), step = high(F_TEXT) * 5 / 4;
        played_text(g, s, sizeof s);
        if (tally[g].nbest)
            ksnprintf(s + strlen(s), sizeof s - strlen(s), ".  Best: "), score_text(g, tally[g].best[0], s + strlen(s), sizeof s - strlen(s));
        int w = n * step + (n ? step / 2 : 0) + wide(F_SMALL, s), x = mid - w / 2;
        for (int i = 0; i < n; i++, x += step)
            draw_cup(x + step / 2, y - high(F_SMALL) / 3, high(F_TEXT), tally[g].won >> i & 1);
        text(x + (n ? step / 2 : 0), y, F_SMALL, s, 0xa8a0cc);
    }
    int y = cv->h - m, x = hint(m, y, 0, "Return", "Play");
    x = hint(x, y, 2, "T", "Trophies");
    hint(x, y, 1, "Esc", "Leave");
    const char *bumpers = NFLastInput() ? "The bumpers change shelves" : "Comma and full stop change shelves";
    text(cv->w - m - wide(F_SMALL, bumpers), y, F_SMALL, bumpers, 0x9890bc);
}
static void draw_cabinet(void)
{
    int m = edge(), g = list[sel], w = MIN(cv->w * 32 / 100, cv->h * 36 / 100 * CW / CH), h = w * CH / CW, top = m * 2 + high(F_MID);
    char s[96];
    load_cover(g);
    draw_cover(g, m + w / 2, top + h / 2, w, 256, false);
    int y = top + h + high(F_MID) * 5 / 4;
    text(m, y, F_MID, tg_games[g].name, 0xffffff);
    played_text(g, s, sizeof s);
    text(m, y += high(F_SMALL) * 3 / 2, F_SMALL, s, 0xa8a0cc);
    if (tg_games[g].unit) {
        text(m, y += high(F_TEXT) * 2, F_TEXT, "Best scores", 0xffe890);
        for (int i = 0; i < 5; i++) {
            ksnprintf(s, sizeof s, "%d.  ", i + 1);
            if (i < tally[g].nbest)
                score_text(g, tally[g].best[i], s + 4, sizeof s - 4);
            text(m, y += high(F_SMALL) * 7 / 5, F_SMALL, s, i < tally[g].nbest ? 0xffffff : 0x8078a8);
        }
    }
    int x = m + w + m, n = tg_count(g), row = MIN((cv->h - top - m * 2 - high(F_SMALL)) / MAX(n, 1), high(F_TEXT) * 10 / 3), rw = cv->w - m - x;
    if (!n)
        text(x, top + high(F_TEXT), F_TEXT, "This one came without trophies.", 0xd8d0f0);
    for (int i = 0; i < n; i++) {
        bool won = tally[g].won >> i & 1;
        int ry = top + i * row, rh = row * 9 / 10;
        cv_begin(), cv_round(x * 16, ry * 16, rw * 16, rh * 16, rh * 4);
        cv_fill_at(won ? 0xfff0c0 : 0xffffff, won ? 0xffd070 : 0xffffff, won ? 44 : 14, 0, 0);
        draw_cup(x + rh / 2 + 4, ry + rh / 2, rh * 6 / 10, won);
        text(x + rh + 12, ry + rh / 2 - 2, F_TEXT, tg_games[g].t[i].title, won ? 0xffffff : 0xb0a8d0);
        text(x + rh + 12, ry + rh / 2 + high(F_SMALL) - 2, F_SMALL, tg_games[g].t[i].how, won ? 0xe8dcc0 : 0x8c84b0);
        if (won) {
            struct when t = when_of(tally[g].when[i]);
            ksnprintf(s, sizeof s, "%d %s %d", t.day, when_months[t.month], t.year);
            text(x + rw - rh / 3 - wide(F_SMALL, s), ry + rh / 2 + high(F_SMALL) / 3, F_SMALL, s, 0xffe8a8);
        }
    }
    y = cv->h - m, x = hint(m, y, 0, "Return", "Play");
    hint(x, y, 1, "Esc", "Back to the shelf");
}
static void paint(void)
{
    cv_use(&app_full);
    draw_room();
    draw_top();
    if (screen == CABINET && nlist)
        draw_cabinet();
    else
        draw_shelf();
    app_show_full();
}

/* ---- doing ---- */
static void keep(void) { app_save("Games Room", &prefs, sizeof prefs); }
static void step_to(int i)
{
    i = MAX(0, MIN(i, nlist - 1));
    if (!nlist || i == sel)
        return;
    sel = i, moving = true;
    app_sound(SND_SLIP);
}
static void tab_to(int t)
{
    tab = (t + TABS) % TABS;
    fill_shelf(false);
    app_sound(SND_SLIP);
}
static void play(void)
{
    FSSpec s;
    if (!nlist || (out >= 0 && TickCount() - out_at < 120))
        return;
    int g = list[sel];
    if (!spec_of(g, &s)) {
        SysBeep(10);
        return;
    }
    app_sound(SND_INTO);
    prefs.g[g].last = ++prefs.turn, prefs.g[g].times = (uint16_t)MIN(prefs.g[g].times + 1, 65535);
    keep();
    out = g, out_at = out_seen = minute = TickCount();
    screen = SHELF, moving = true;
    paint();
    NFOpenInFinder(&s);
}
static void back(void)
{
    if (screen == CABINET)
        screen = SHELF, moving = true, app_sound(SND_BACK);
    else
        app_quit = true;
}
static void trophies(void)
{
    if (!nlist)
        return;
    screen = screen == CABINET ? SHELF : CABINET;
    moving = true;
    app_sound(screen == CABINET ? SND_SLIP : SND_BACK);
}
static bool running(int g)
{
    static NFTaskStats t[48];
    int n = NFGetTasks(t, ARRAY_SIZE(t));
    for (int i = 0; i < n; i++)
        if (t[i].application && !strcmp(t[i].name, tg_games[g].name))
            return true;
    return false;
}
static void enter(void)                 /* once its first window is there to be in front of */
{
    if (!app_go_full()) { SysBeep(10); app_quit = true; return; }
    ShowCursor(), ObscureCursor();
    small = app_full.h < 900;
    up = true;
    if (nlist && load_cover(list[0]))
        for (int k = 0; k < 4; k++)
            for (int c = 0; c < 3; c++)
                light[k][c] = (int32_t)(glow[list[0]][k] >> (16 - c * 8) & 255) << 16;
}
static void tick(void)
{
    static int input = -1;
    static uint32_t clock;
    bool front = app_fullwin && FrontWindow() == app_fullwin;
    if (ready && !up)
        enter();
    if (!up)
        return;
    uint32_t now = TickCount();
    if (out >= 0) {
        if (!front) {
            out_seen = now;
            if (now - minute >= 600 && running(out))    /* ten seconds more of it */
                prefs.g[out].secs += 10, minute = now;
            else if (now - minute >= 600)
                minute = now;
        } else if (out_seen != out_at || now - out_at > 900) {  /* it has been, and we are back; or it never came */
            out = -1;
            keep(), read_tally(), fill_shelf(true);
            ObscureCursor();
        }
    }
    if (!front)
        return;
    int32_t to = sel * 256;
    if (pos != to) {
        int32_t d = (to - pos) / 5;
        pos = ABS(to - pos) < 3 ? to : pos + (d ? d : to > pos ? 1 : -1);
        moving = true;
    }
    for (int k = 0; k < 4 && nlist; k++) {              /* the light goes over to the next picture's */
        if (!load_cover(list[sel]))
            break;
        for (int c = 0; c < 3; c++) {
            int32_t want = (int32_t)(glow[list[sel]][k] >> (16 - c * 8) & 255) << 16, d = want - light[k][c];
            if (d)
                light[k][c] += ABS(d) < 4096 ? d : d / 7, moving = true;
        }
    }
    if (NFLastInput() != input)
        input = NFLastInput(), moving = true;
    if (now / 60 / 20 != clock)                         /* the time, every so often */
        clock = now / 60 / 20, moving = true;
    if (moving)
        moving = false, paint();
}
static void key(int ch, int vk, int mods)
{
    (void)vk, (void)mods;
    ObscureCursor();
    if (ch == 27) back();
    else if (ch == 13 || ch == 3 || ch == ' ') play();
    else if (ch == 't' || ch == 'T') trophies();
    else if (ch == 28) step_to(sel - 1);
    else if (ch == 29) step_to(sel + 1);
    else if (ch == 31 && screen == SHELF) trophies();
    else if (ch == 30 && screen == CABINET) trophies();
    else if (ch == 1) step_to(0);
    else if (ch == 4) step_to(nlist - 1);
    else if (screen == SHELF && (ch == ',' || ch == '<')) tab_to(tab - 1);
    else if (screen == SHELF && (ch == '.' || ch == '>' || ch == 9)) tab_to(tab + 1);
}
static void clicked(Point p)
{
    Rect r;
    SetPort(app_fullwin), GetPortRect(&r);
    int x = p.h * app_full.w / MAX(r.right - r.left, 1), y = p.v * app_full.h / MAX(r.bottom - r.top, 1);
    cv_use(&app_full);
    if (screen == CABINET) {
        if (y > cv->h - edge() * 2) x < cv->w / 5 ? play() : back();
        return;
    }
    if (y < edge() * 2) {
        int t = edge() + wide(F_MID, "Games Room") + high(F_MID);
        for (int i = 0; i < TABS; i++) {
            int w = wide(F_SMALL, tab_name[i]);
            if (x >= t - 8 && x < t + w + 8) { tab_to(i); return; }
            t += w + high(F_SMALL) * 3 / 2;
        }
        return;
    }
    for (int k = 0; k < 4; k++) {       /* the chosen one, then its neighbours */
        static const int8_t by[4] = { 0, -1, 1, 2 };
        int i = sel + by[k], cx, w, b;
        if (i < 0 || i >= nlist) continue;
        place_of(i, &cx, &w, &b);
        int h = w * CH / CW;
        if (ABS(x - cx) * 2 < w && ABS(y - shelf_mid()) * 2 < h) {
            if (!by[k]) play();
            else step_to(i);
            return;
        }
    }
    if (y > cv->h - edge() * 2 && x < cv->w / 2) back();
    else if (y > shelf_mid() + cover_wide() * CH / CW / 2) trophies();
}
static void wheel(int x, int y, int n) { (void)x, (void)y; step_to(sel + (n > 0 ? 1 : -1)); }
static void command(int menu, int item)
{
    if (menu != M_FILE) return;
    if (item == I_PLAY) play();
    else if (item == I_TROPHIES) trophies();
    else if (item == I_QUIT) app_quit = true;
}
static bool event(const EventRecord *e)
{
    if (!app_fullwin) return false;
    if (e->what == updateEvt && (WindowPtr)e->message == app_fullwin) {
        BeginUpdate(app_fullwin);
        app_show_full();
        EndUpdate(app_fullwin);
        return true;
    }
    if (e->what == updateEvt && (WindowPtr)e->message == app_win) {     /* only there for the menus to belong to */
        BeginUpdate(app_win), EndUpdate(app_win);
        return true;
    }
    if (e->what == mouseDown) {
        WindowPtr w;
        int part = FindWindow(e->where, &w);
        if (part == inMenuBar && IsMenuBarVisible()) return false;
        if (w == app_fullwin && w != FrontWindow()) SelectWindow(w);
        else if (w == app_fullwin) clicked(e->where);
        return true;
    }
    return false;
}
static void draw(void) { cv_rect(0, 0, app->w, app->h, 0x18122e); }
static bool closing(void)
{
    keep();
    if (app_fullwin) app_end_full();
    return true;
}
static void start(void)
{
    if (app_load("Games Room", &prefs, sizeof prefs) != (int32_t)sizeof prefs || prefs.magic != GR_MAGIC)
        memset(&prefs, 0, sizeof prefs), prefs.magic = GR_MAGIC;
    for (int i = 0; i < 8; i++) {
        Handle h = GetResource(FOUR_CC('G', 'R', 'f', 'n'), (int16_t)(128 + i));
        if (!h) { SysBeep(10); app_quit = true; return; }
        HNoPurge(h), HLock(h), fonts[i] = Gn(rd32(h), (uint32_t)GetHandleSize(h));
    }
    for (int g = 0; g < TGAMES; g++) {
        FSSpec s;
        here[g] = spec_of(g, &s);
    }
    read_tally(), fill_shelf(false);
    MoveWindow(app_win, 40, -3000, false);      /* out of the way: the room has a window of its own */
    ready = true;
}
int main(void)
{
    static struct app a = { .name = "Games Room", .creator = FOUR_CC('N', 'f', 'G', 'R'), .w = 640, .h = 400, .period = 1, .background = true, .start = start, .tick = tick, .draw = draw,
                            .key = key, .command = command, .event = event, .close = closing, .wheel = wheel, .fit = FIT_FIXED };
    return app_run(&a);
}
