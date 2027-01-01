/*
 * Lost Cluster - a mystery told in words, set inside an old computer
 * (0.82; original story, pictures and code; docs/NATIVE.md). The story is
 * story.h; this is the page it is written on, the little ink pictures of
 * its places, and the map.
 */
#define THIS_GAME TG_LOST
#include "apps/common/app.h"
#include "apps/lostcluster/story.h"

enum { M_STORY = 129, M_EDIT = 130 };
enum { I_NEW = 1, I_SAVE = 3, I_BACK = 4, I_HINT = 6, I_ALOUD = 7, I_QUIT = 9 };
enum { W = 760, H = 520, TX = 26, TW = 446, TOP = 16, BOTTOM = 478, LINE = 18, PX = 508, PW = 232, PH = 150, MAPY = 196 };
enum { SERIF = 20 };
enum { INK = 0x2a2230, PAPER = 0xf8f2e0, FAINT = 0xa89c88 };

static char text[60000];                /* everything said so far: paragraphs ended by \n; '*' heads, '>' typed */
static int ntext, scroll, tall;         /* scroll: pixels up from the end */
static char typed[80];
static struct app_field field = { typed, sizeof typed, 0 };
static char past[12][80];               /* what was typed before */
static int npast, recall;
static bool aloud, grabbed;
static struct canvas scene;             /* the picture of this place */
static int scene_of = -1, scene_was;
static struct { struct st_state now, kept; int32_t aloud; } file;
static char spoken[900];

static void st_say(const char *s)
{
    int n = (int)strlen(s);
    if (ntext + n + 2 > (int)sizeof text) {             /* let go of the oldest half */
        int cut = (int)sizeof text / 2;
        while (cut < ntext && text[cut] != '\n')
            cut++;
        memmove(text, text + cut + 1, (size_t)(ntext - cut - 1));
        ntext -= cut + 1;
    }
    memcpy(text + ntext, s, (size_t)n);
    ntext += n;
    text[ntext++] = '\n';
    text[ntext] = 0;
    int k = (int)strlen(spoken);
    if (*s != '>' && *s != '(' && k + n + 2 < (int)sizeof spoken)
        ksnprintf(spoken + k, sizeof spoken - (size_t)k, "%s. ", s + (*s == '*'));
}

/* ---- the pictures: drawn in greys, then turned to ink dots ---- */
static void poly(uint32_t c0, uint32_t c1, const int16_t *p, int n)
{
    cv_begin();
    for (int i = 0; i < n; i++)
        cv_pt(p[2 * i] * 16, p[2 * i + 1] * 16);
    cv_close();
    cv_fill(c0, c1);
}
#define POLY(c0, c1, ...) do { static const int16_t p_[] = { __VA_ARGS__ }; poly(c0, c1, p_, (int)ARRAY_SIZE(p_) / 2); } while (0)
static void oval(int x, int y, int rx, int ry, uint32_t c0, uint32_t c1)
{
    cv_begin();
    cv_ellipse(x * 16, y * 16, rx * 16, ry * 16);
    cv_fill(c0, c1);
}
static void rule(int x0, int y0, int x1, int y1, int w, uint32_t c) { cv_stroke(x0, y0, x1, y1, w, c); }
static void sky(uint32_t a, uint32_t b)
{
    for (int y = 0; y < PH; y++)
        cv_rect(0, y, PW, 1, cv_mix(a, b, y * 256 / PH));
}
static void head(int x, int y, int r, uint32_t c)       /* a face, two eyes */
{
    cv_disc(x, y, r, 0xffffff, c);
    cv_disc(x - r / 3, y - 1, 1, 0, 0);
    cv_disc(x + r / 3, y - 1, 1, 0, 0);
}

static void paint_scene(int r)
{
    static const uint8_t bayer[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
    uint32_t keep = cv_seed;
    cv_seed = 4321;
    cv_use(&scene);
    switch (r) {
    case R_DESKTOP:
        sky(0x707070, 0xffffff);
        for (int y = 0; y < 9; y++)
            for (int x = -14; x < 15; x++)
                oval(116 + x * (10 + y * 5), 72 + y * y, 1, 1, 0x505050, 0x505050);
        for (int i = 0; i < 4; i++) {
            int x = 40 + i * 44, y = 84 + (i * 37) % 34;
            cv_rect(x, y, 16, 20, 0x303030);
            cv_rect(x + 1, y + 1, 14, 18, 0xf0f0f0);
            cv_rect(x - 3, y + 23, 22, 4, 0x505050);
        }
        rule(196, 0, 184, 108, 24, 0x202020);           /* the ladder */
        rule(212, 0, 204, 108, 24, 0x202020);
        for (int y = 6; y < 106; y += 10)
            rule(196 - y / 9, y, 212 - y / 13, y, 20, 0x202020);
        cv_rect(0, 0, PW, 9, 0xffffff);
        cv_rect(0, 9, PW, 1, 0);
        break;
    case R_BIN:
        sky(0x101010, 0x404040);
        for (int i = 0; i < 9; i++)
            rule(20 + i * 24, 150, 70 + i * 12, 34, 30, i % 2 ? 0x505050 : 0x282828);
        oval(116, 26, 62, 18, 0xffffff, 0xd8d8d8);
        for (int i = 0; i < 46; i++) {
            int x = cv_rand(PW), y = 112 + cv_rand(36) - cv_sin(x) / 500, d = cv_rand(8) - 4;
            cv_begin();
            cv_pt(x * 16, y * 16), cv_pt((x + 15) * 16, (y + d) * 16), cv_pt((x + 13 - d) * 16, (y + 17) * 16), cv_pt((x - 3) * 16, (y + 14) * 16);
            cv_close();
            cv_fill(0xffffff, 0x909090);
        }
        break;
    case R_MENUBAR:
        sky(0x909090, 0xffffff);
        POLY(0xffffff, 0xe0e0e0, 0, 96, 232, 80, 232, 104, 0, 128);
        POLY(0x606060, 0x303030, 0, 128, 232, 104, 232, 109, 0, 135);
        for (int i = 0; i < 4; i++)
            cv_rect(18 + i * 34, 108 - i * 3, 24 - i * 3, 5, 0x202020);
        cv_box(166, 32, 48, 56, 8, 0xc0c0c0, 0x505050);
        cv_disc(190, 58, 20, 0xffffff, 0xf0f0f0);
        rule(190, 58, 200, 60, 30, 0);
        rule(190, 58, 195, 43, 20, 0);
        for (int a = 0; a < 256; a += 21)
            cv_disc(190 + cv_cos(a) * 17 / 4096, 58 + cv_sin(a) * 17 / 4096, 1, 0x303030, 0x303030);
        break;
    case R_HALL:
        sky(0x303030, 0x707070);
        for (int y = 0; y < 6; y++)
            for (int x = 0; x < 9; x++) {
                cv_rect(x * 26, y * 19, 25, 18, 0x787878);
                cv_rect(x * 26 + 2, y * 19 + 2, 21, 14, 0x484848);
                cv_rect(x * 26 + 8, y * 19 + 6, 9, 4, x == 5 && y == 2 ? 0x101010 : 0xe8e8e8);
            }
        for (int y = 40; y < 110; y++)                  /* lamplight */
            for (int x = 116 - y / 2; x < 116 + y / 2; x++)
                cv_set(x, y, cv_mix(cv_get(x, y), 0xffffff, 110));
        cv_rect(46, 110, 140, 8, 0xb0b0b0);
        cv_rect(54, 118, 124, 32, 0x202020);
        POLY(0x606060, 0x202020, 98, 42, 134, 42, 146, 58, 86, 58);
        rule(116, 58, 116, 110, 24, 0x101010);
        head(158, 84, 9, 0xd0d0d0);                     /* Miss Index */
        oval(158, 78, 10, 5, 0x404040, 0x202020);
        cv_disc(163, 71, 5, 0x404040, 0x202020);
        POLY(0x909090, 0x505050, 146, 110, 150, 94, 166, 94, 170, 110);
        break;
    case R_TRACKS:
    case R_NINE:
        sky(0x101010, 0x303030);
        for (int k = 0; k < 13; k++)
            oval(r == R_NINE ? 40 : 116, r == R_NINE ? 170 : 132, 190 - k * 13, 84 - k * 6, k % 2 ? 0xa0a0a0 : 0x707070, k % 2 ? 0x606060 : 0x484848);
        if (r == R_TRACKS) {
            POLY(0, 0, 84, 62, 122, 60, 126, 82, 78, 84);
            oval(116, 132, 26, 11, 0xffffff, 0xa0a0a0);
        } else {
            for (int i = 0; i < 260; i++)
                cv_disc(cv_rand(PW), 84 + cv_rand(66), 1, 0xffffff, 0xffffff);
            POLY(0xffffff, 0xd0d0d0, 150, 92, 178, 86, 184, 104, 158, 112);
        }
        break;
    case R_FOUNDRY:
        sky(0x202020, 0x505050);
        for (int y = 0; y < 3; y++)
            for (int x = 0; x < 9; x++) {
                char s[2] = { (char)('A' + y * 9 + x), 0 };
                cv_rect(4 + x * 25, 5 + y * 23, 23, 21, x == 4 && !y ? 0x080808 : 0xb8b8b8);
                cv_font(SERIF, 18, bold);
                if (s[0] <= 'Z' && !(x == 4 && !y))
                    cv_centre(15 + x * 25, 21 + y * 23, s, 0x101010);
            }
        oval(60, 138, 50, 22, 0xffffff, 0x909090);
        POLY(0x404040, 0x101010, 30, 98, 90, 98, 82, 134, 38, 134);
        oval(60, 98, 31, 7, 0xffffff, 0xf0f0f0);
        head(170, 96, 12, 0xc0c0c0);                    /* Old Serif, square at his ends */
        POLY(0x707070, 0x303030, 150, 150, 158, 110, 182, 110, 190, 150);
        cv_rect(144, 145, 52, 5, 0x181818);
        cv_rect(154, 81, 32, 5, 0x181818);
        break;
    case R_CLIP:
        sky(0xffffff, 0xf0f0f0);
        POLY(0xd8d8d8, 0xb0b0b0, 0, 150, 60, 116, 172, 116, 232, 150);
        rule(60, 0, 60, 116, 14, 0x808080);
        rule(172, 0, 172, 116, 14, 0x808080);
        cv_rect(78, 78, 76, 5, 0x404040);
        cv_rect(84, 83, 4, 8, 0x404040);
        cv_rect(144, 83, 4, 8, 0x404040);
        cv_rect(92, 22, 48, 34, 0x404040);
        cv_rect(94, 24, 44, 30, 0xffffff);
        for (int i = 0; i < 4; i++)
            cv_rect(99, 30 + i * 6, 34 - i * 5, 2, 0x606060);
        break;
    case R_GATE:
        sky(0x484848, 0xc0c0c0);
        cv_rect(24, 20, 30, 130, 0x606060);
        cv_rect(178, 20, 30, 130, 0x606060);
        cv_rect(20, 12, 38, 10, 0x303030);
        cv_rect(174, 12, 38, 10, 0x303030);
        cv_rect(54, 22, 124, 18, 0x181818);
        cv_font(kFontSans, 12, bold);
        cv_centre(116, 36, "SYSTEM", 0xffffff);
        for (int i = 0; i < 9; i++)
            rule(61 + i * 14, 40, 61 + i * 14, 150, 50, 0x101010);
        rule(54, 92, 178, 92, 50, 0x101010);
        POLY(0x909090, 0x404040, 100, 150, 104, 106, 128, 106, 132, 150);
        head(116, 92, 12, 0xd0d0d0);
        POLY(0xe0e0e0, 0x303030, 102, 88, 104, 74, 116, 66, 128, 74, 130, 88);
        rule(108, 98, 124, 98, 50, 0);
        break;
    case R_SYSTEM:
        sky(0x181818, 0x606060);
        for (int i = 0; i < 7; i++)
            rule(i * 39, 0, i * 39, 56 + (i * 31) % 40, 110, i % 2 ? 0x909090 : 0x484848);
        cv_disc(116, 78, 50, 0xb0b0b0, 0x202020);
        cv_disc(116, 78, 41, 0x303030, 0x585858);
        for (int a = 0; a < 256; a += 32)
            cv_disc(116 + cv_cos(a) * 45 / 4096, 78 + cv_sin(a) * 45 / 4096, 2, 0xffffff, 0xffffff);
        cv_disc(116, 78, 23, 0xffffff, 0xc0c0c0);
        rule(116, 78, 129, 64, 34, 0);
        cv_rect(0, 128, PW, 22, 0x282828);
        cv_rect(8, 62, 34, 66, 0x101010);
        break;
    case R_JAR:
        sky(0x282828, 0x484848);
        for (int y = 0; y < 2; y++) {
            for (int x = 0; x < 7; x++) {
                int jx = 6 + x * 32, jy = 14 + y * 68;
                bool full = x == 3 && y;
                cv_box(jx, jy + 6, 24, 40, 6, full ? 0xffffff : 0x808080, full ? 0xd0d0d0 : 0x505050);
                cv_rect(jx + 3, jy, 18, 6, 0xc0c0c0);
                cv_rect(jx + 5, jy + 30, 14, 8, 0xe8e8e8);
                if (full) {
                    for (int a = 0; a < 256; a += 28)
                        rule(jx + 12, jy + 20, jx + 12 + cv_cos(a) * 11 / 4096, jy + 20 + cv_sin(a) * 11 / 4096, 26, 0x202020);
                    cv_disc(jx + 12, jy + 20, 7, 0x606060, 0x303030);
                    cv_disc(jx + 9, jy + 19, 2, 0xffffff, 0xffffff);
                    cv_disc(jx + 15, jy + 19, 2, 0xffffff, 0xffffff);
                }
            }
            cv_rect(0, 60 + y * 68, PW, 6, 0xa0a0a0);
        }
        break;
    case R_ROM:
        sky(0x181818, 0x383838);
        for (int y = 0; y < 6; y++)
            for (int x = -1; x < 6; x++) {
                int bx = x * 48 + (y & 1) * 24;
                cv_rect(bx, y * 25, 46, 23, 0x707070);
                cv_rect(bx, y * 25 + 17, 46, 6, 0x505050);
            }
        cv_font(SERIF, 24, bold);
        cv_centre(118, 54, "WAKE. LOOK.", 0xd0d0d0);
        cv_centre(116, 52, "WAKE. LOOK.", 0x080808);
        cv_rect(150, 118, 40, 6, 0xffffff);
        cv_rect(154, 124, 32, 26, 0x282828);
        break;
    case R_KEYS:
        sky(0xa0a0a0, 0xf8f8f8);
        for (int y = 0; y < 3; y++)
            for (int x = 0; x < 4; x++) {
                static const char k[] = "TREWGFDSBVCX";
                char s[2] = { k[y * 4 + x], 0 };
                int kx = 8 + x * 57 - y * 8, ky = 32 + y * 38, up = s[0] == 'E' ? 7 : 0;
                cv_box(kx, ky + 6, 50, 32, 6, 0x404040, 0x181818);
                cv_box(kx + 3, ky - up, 44, 28, 5, 0xffffff, 0xc8c8c8);
                cv_font(kFontSans, 18, bold);
                cv_centre(kx + 25, ky + 20 - up, s, 0x181818);
            }
        for (int i = 0; i < 12; i++)
            cv_disc(cv_rand(PW), 66 + cv_rand(3) * 38 + cv_rand(5), 2 + cv_rand(3), 0x909090, 0x404040);
        break;
    case R_SOUND:
        sky(0x505050, 0x808080);
        for (int y = 0; y < 6; y++)
            for (int x = 0; x < 9; x++) {
                int qx = x * 28 + (y & 1) * 14, qy = y * 20 + 4;
                oval(qx, qy, 13, 9, 0xb8b8b8, 0x585858);
            }
        cv_rect(0, 118, PW, 32, 0x282828);
        rule(82, 78, 82, 126, 40, 0x101010);
        oval(82, 128, 20, 4, 0x101010, 0x101010);
        cv_begin();
        cv_pt(62 * 16, 82 * 16);
        cv_curve(68 * 16, 76 * 16, 66 * 16, 52 * 16, 82 * 16, 52 * 16);
        cv_curve(98 * 16, 52 * 16, 96 * 16, 76 * 16, 102 * 16, 82 * 16);
        cv_close();
        cv_fill(0xffffff, 0x808080);
        head(154, 88, 15, 0xe0e0e0);
        for (int i = 0; i < 5; i++)
            cv_rect(142, 103 + i * 5, 24, 5, i % 2 ? 0xffffff : 0x202020);
        oval(154, 95, 3, 3, 0x202020, 0x202020);
        break;
    case R_NIGHT:
        sky(0, 0);
        for (int i = 0; i < 130; i++) {
            int a = cv_rand(256), d = 8 + cv_rand(130);
            cv_disc(116 + cv_cos(a) * d / 4096, 75 + cv_sin(a) * d / 4096, d > 80 ? 1 : 0, 0xffffff, 0xffffff);
            cv_set(MAX(MIN(116 + cv_cos(a) * d / 4096, PW - 1), 0), MAX(MIN(75 + cv_sin(a) * d / 4096, PH - 1), 0), 0xffffff);
        }
        if (st.at[O_PAGE3] == R_NIGHT)
            POLY(0xffffff, 0xb0b0b0, 156, 40, 176, 34, 182, 54, 163, 62);
        break;
    case R_PORTS:
        sky(0x404040, 0xb0b0b0);
        cv_rect(0, 20, PW, 72, 0x787878);
        for (int i = 0; i < 4; i++) {
            oval(34 + i * 55, 60, 19, 23, 0x383838, 0x282828);
            oval(34 + i * 55, 60, 15, 19, 0, 0);
            cv_rect(26 + i * 55, 24, 16, 10, 0xffffff);
        }
        cv_rect(0, 92, PW, 6, 0xd0d0d0);
        for (int y = 98; y < PH; y += 5)
            for (int x = 0; x < PW; x += 2)
                cv_rect(x, y + cv_sin(x * 7 + y * 40) / 2400, 2, 5, y / 5 % 2 ? 0x505050 : 0x181818);
        POLY(0x909090, 0x303030, 138, 112, 224, 112, 210, 132, 150, 132);
        cv_disc(162, 106, 9, 0xffffff, 0xa0a0a0);
        cv_disc(186, 106, 9, 0xffffff, 0xa0a0a0);
        head(206, 86, 8, 0xc0c0c0);
        POLY(0x505050, 0x202020, 196, 112, 200, 95, 212, 95, 216, 112);
        break;
    }
    for (int y = 0; y < PH; y++)                        /* dots, two pixels square */
        for (int x = 0; x < PW; x++) {
            int l = (int)(cv_get(x, y) & 255), t = bayer[(y & 3) * 4 + (x & 3)] * 15 + 12;
            cv_set(x, y, l > t ? PAPER : INK);
        }
    cv_seed = keep;
    cv_use(&app_canvas);
    scene_of = r;
    scene_was = st.at[O_PAGE3];
}

/* ---- the page ---- */
/* One paragraph, broken into lines; drawn when `draw`. Returns its height. */
static int para(const char *s, int len, int y, bool draw)
{
    bool title = *s == '*', mine = *s == '>';
    if (title)
        s++, len--, cv_font(SERIF, 18, bold);
    else
        cv_font(SERIF, 14, mine ? italic : 0);
    int h = title ? 8 : 0, step = title ? 24 : LINE;
    while (len > 0) {
        int n = 0, fit = 0;
        while (n < len) {                               /* as many words as fit */
            int e = n;
            while (e < len && s[e] != ' ')
                e++;
            if (TextWidth(s, 0, (int16_t)e) > TW && fit)
                break;
            fit = e;
            n = e + 1;
        }
        if (draw && y + h + step > TOP && y + h < BOTTOM) {
            char row[200];
            int k = MIN(fit, (int)sizeof row - 1);
            memcpy(row, s, (size_t)k);
            row[k] = 0;
            cv_text(TX, y + h + step - 5, row, mine ? 0x9a3828 : title ? 0x34306a : INK);
        }
        h += step;
        s += MIN(fit + 1, len);
        len -= MIN(fit + 1, len);
    }
    return h + (title ? 2 : 7);
}
static int page(int y, bool draw)
{
    int from = y;
    for (int i = 0; i < ntext;) {
        int e = i;
        while (text[e] != '\n')
            e++;
        y += para(text + i, e - i, y, draw);
        i = e + 1;
    }
    return y - from;
}

static void map_place(int r, int *x, int *y)
{
    static const int8_t at[NROOMS][2] = { { 2, 1 }, { 3, 1 }, { 2, 0 }, { 2, 4 }, { 2, 3 }, { 3, 3 }, { 3, 4 }, { 1, 4 }, { 2, 5 }, { 2, 6 }, { 1, 6 }, { 3, 6 }, { 1, 1 }, { 1, 0 }, { 3, 0 }, { 2, 2 } };
    *x = PX + 38 + (at[r][0] - 1) * 78;
    *y = MAPY + 14 + at[r][1] * 27;
}
static void draw_map(void)
{
    static const char *const shorts[NROOMS] = { "Desktop", "Bin", "Menu Bar", "Hall", "Tracks", "Nine", "Foundry", "Clipboard", "Gate", "System", "Quarantine", "Cellar", "Keys", "Sound", "Night", "Ports" };
    for (int pass = 0; pass < 2; pass++)
        for (int r = 0; r < NROOMS; r++) {
            int x, y, x2, y2;
            if (!(st.seen >> r & 1))
                continue;
            map_place(r, &x, &y);
            for (int d = 0; !pass && d < NDIRS; d++) {
                int to = st_room[r].to[d];
                if (to < 0)
                    continue;
                map_place(to, &x2, &y2);
                if ((r == R_DESKTOP && to == R_HALL) || (r == R_HALL && to == R_DESKTOP)) {      /* round the Ports */
                    int mx = x - 39;
                    rule(x, y, mx, y + (y2 > y ? 14 : -14), 18, FAINT);
                    rule(mx, y + (y2 > y ? 14 : -14), mx, y2 + (y2 > y ? -14 : 14), 18, FAINT);
                    rule(mx, y2 + (y2 > y ? -14 : 14), x2, y2, 18, FAINT);
                } else if (st.seen >> to & 1) {
                    rule(x, y, x2, y2, 18, FAINT);
                } else {                                /* a way not taken yet: half a line */
                    rule(x, y, x + (x2 - x) * 5 / 8, y + (y2 - y) * 5 / 8, 18, 0xd0c4ac);
                }
            }
            if (pass) {
                bool here = r == st.room;
                cv_box(x - 35, y - 9, 70, 18, 5, here ? 0x34306a : FAINT, here ? 0x34306a : FAINT);
                cv_box(x - 34, y - 8, 68, 16, 4, here ? 0x5a54a4 : 0xfffaf0, here ? 0x443e88 : 0xf0e6cc);
                cv_font(kFontSans, 10, here ? bold : 0);
                cv_centre(x, y + 4, shorts[r], here ? 0xffffff : INK);
            }
        }
}

static void draw(void)
{
    char s[120];
    cv_rect(0, 0, W, H, PAPER);
    for (int y = TOP + LINE; y < H; y += LINE)
        cv_rect(0, y, 492, 1, 0xf0e8d2);
    tall = page(0, false);
    scroll = MAX(MIN(scroll, tall - (BOTTOM - TOP)), 0);
    page(tall < BOTTOM - TOP ? TOP : BOTTOM - tall + scroll, true);
    cv_rect(0, 0, 492, TOP, PAPER);
    cv_rect(0, BOTTOM, 492, H - BOTTOM, 0xefe5c8);
    cv_rect(0, BOTTOM, 492, 1, FAINT);
    cv_font(SERIF, 14, italic);
    cv_text(TX - 14, BOTTOM + 26, ">", 0x9a3828);
    cv_text(TX, BOTTOM + 26, typed, 0x9a3828);
    if (TickCount() / 30 % 2 || recall)
        cv_rect(TX + TextWidth(typed, 0, (int16_t)MIN(field.caret, (int)strlen(typed))), BOTTOM + 12, 1, 19, INK);
    if (tall > BOTTOM - TOP) {                          /* how far down the page */
        int room = BOTTOM - TOP, h = MAX(room * room / tall, 24), y = TOP + (room - h) * (tall - room - scroll) / (tall - room);
        cv_box(482, TOP, 6, room, 3, 0xe8dcc0, 0xe8dcc0);
        cv_box(482, y, 6, h, 3, 0xa89c88, 0x988c78);
    }
    cv_rect(492, 0, W - 492, H, 0xe8dcc0);
    cv_rect(492, 0, 1, H, FAINT);
    if (scene_of != st.room || scene_was != st.at[O_PAGE3])
        paint_scene(st.room);
    cv_rect(PX - 4, 12, PW + 8, PH + 8, INK);
    cv_rect(PX - 3, 13, PW + 6, PH + 6, PAPER);
    cv_blit(&scene, 0, 0, PW, PH, PX, 16, -1);
    draw_map();
    int y = 402;
    cv_font(kFontSans, 10, bold);
    cv_text(PX, y, "Carrying", 0x6a5e50);
    ksnprintf(s, sizeof s, "%d of 100", st.score);
    cv_text(PX + PW - cv_width(s), y, s, 0x6a5e50);
    cv_font(kFontSans, 10, 0);
    int n = 0;
    for (int o = 0; o < NOBJS; o++)
        if (st.at[o] == R_ME) {
            const char *t = st_obj[o].name;
            cv_text(PX, y + 15 + n * 13, t, INK);
            n++;
        }
    if (!n)
        cv_text(PX, y + 15, "nothing", FAINT);
}

/* ---- typing ---- */
static void keep(void)
{
    file.now = st;
    file.aloud = aloud;
    app_save("Lost Cluster", &file, sizeof file);
}
static void say_it(void)
{
    if (aloud && spoken[0])
        NFSpeak(spoken, -1, 0);
    spoken[0] = 0;
}
static void does(const char *line)
{
    char s[100];
    int ended = st.over;
    ksnprintf(s, sizeof s, ">%s", line);
    spoken[0] = 0;
    st_say(s);
    st_command(line);
    if (st.over && !ended) {
        app_sound(201);
        trophy_if(st.won, 0), trophy_if(st.won && st.score >= 100, 1);
        best_score(st.score);
    }
    scroll = 0;
    say_it();
    keep();
    app_dirty = true;
}
static void key(int ch, int vk, int mods)
{
    (void)mods;
    if (vk == 0x74 || vk == 0x79) {                     /* Page Up, Page Down */
        scroll += vk == 0x74 ? 380 : -380;
    } else if (vk == 0x73 || vk == 0x77) {              /* Home, End */
        scroll = vk == 0x73 ? tall : 0;
    } else if (ch == 30 || ch == 31) {                  /* up, down: what was typed before */
        recall = MAX(MIN(recall + (ch == 30 ? 1 : -1), MIN(npast, (int)ARRAY_SIZE(past))), 0);
        ksnprintf(typed, sizeof typed, "%s", recall ? past[(npast - recall) % ARRAY_SIZE(past)] : "");
        field.caret = (int)strlen(typed);
    } else if (ch == 13 || ch == 3) {
        char line[80];
        ksnprintf(line, sizeof line, "%s", typed);
        typed[0] = 0;
        field.caret = recall = 0;
        if (line[0]) {
            ksnprintf(past[npast++ % ARRAY_SIZE(past)], sizeof past[0], "%s", line);
            does(line);
        }
    } else if (app_field_key(&field, ch)) {
        recall = 0;
        scroll = 0;
    }
    app_dirty = true;
}
static void press(int x, int y, int clicks, int mods)
{
    (void)clicks, (void)mods;
    grabbed = x > 474 && x < 492;
    if (x < 492)
        return;
    for (int d = 0; d < NDIRS; d++) {                   /* a place next door, on the map */
        int to = st_room[st.room].to[d], rx, ry;
        if (to < 0 || st.over)
            continue;
        map_place(to, &rx, &ry);
        if (ABS(x - rx) < 36 && ABS(y - ry) < 11) {
            does(st_dirs[d]);
            return;
        }
    }
    if (y < PH + 24)
        does("look");
}
static void drag(int x, int y)
{
    (void)x;
    int room = BOTTOM - TOP, h = MAX(room * room / MAX(tall, 1), 24);
    if (grabbed && tall > room) {
        scroll = (tall - room) - (y - TOP - h / 2) * (tall - room) / MAX(room - h, 1);
        app_dirty = true;
    }
}
static void release(int x, int y)
{
    if (grabbed)
        drag(x, y);
    grabbed = false;
}
static void tick(void) { app_dirty = true; }           /* the caret */

static void menus(void)
{
    MenuHandle m = GetMenuHandle(M_STORY);
    CheckItem(m, I_ALOUD, aloud);
    (file.kept.magic == ST_MAGIC ? EnableItem : DisableItem)(m, I_BACK);
}
static void command(int menu, int item)
{
    if (menu != M_STORY)
        return;
    switch (item) {
    case I_NEW:
        ntext = 0;
        spoken[0] = 0;
        st_start();
        say_it();
        keep();
        break;
    case I_SAVE:
        file.kept = st;
        st_say("(Your place is kept. Go Back to the Kept Place, in the Story menu, returns to it.)");
        keep();
        break;
    case I_BACK:
        st = file.kept;
        st_can_undo = false;
        st_say("(Back to the place you kept.)");
        st_look(true);
        keep();
        break;
    case I_HINT: does("hint"); break;
    case I_ALOUD:
        aloud = !aloud;
        if (aloud) {
            spoken[0] = 0;
            st_say(st_room[st.room].text);
            say_it();
        } else {
            NFStopSpeech();
        }
        keep();
        break;
    case I_QUIT: app_quit = true; break;
    }
    scroll = 0;
    app_dirty = true;
}
static bool closing(void)
{
    if (aloud)
        NFStopSpeech();
    return true;
}

static void start(void)
{
    if (!cv_new(&scene, PW, PH)) {
        app_quit = true;
        return;
    }
    cv_use(&app_canvas);
    bool was = app_load("Lost Cluster", &file, sizeof file) == sizeof file && file.now.magic == ST_MAGIC && file.now.room >= 0 && file.now.room < NROOMS && file.now.shelf < NOBJS;
    if (file.kept.room < 0 || file.kept.room >= NROOMS || file.kept.shelf >= NOBJS)
        file.kept.magic = 0;
    aloud = was && file.aloud;
    if (was && file.now.moves && !file.now.over) {
        st = file.now;
        st_say("*LOST CLUSTER");
        st_say("(The story goes on from where you left it. New Story, in the Story menu, begins again.)");
        st_look(true);
    } else {
        st_start();
    }
    say_it();
}

static void wheel(int x, int y, int n)          /* the mouse's wheel (1.0) */
{
    (void)x, (void)y;
    scroll -= n * 60;                           /* measured from the end; draw keeps it in bounds */
    app_dirty = true;
}

int main(void)
{
    static struct app a = { "Lost Cluster", FOUR_CC('N', 'f', 'L', 'c'), W, H, 15, false, start, tick, draw, press, drag, release,
                            key, menus, command, NULL, closing, NULL, NULL, NULL, { 0, 0, 0, 0 } };
    a.wheel = wheel;
    return app_run(&a);
}
