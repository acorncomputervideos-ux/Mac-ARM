/*
 * Ninefold Radio: a station that lives in the computer (original code, words,
 * music, people and voices; docs/RADIO.md). deck.h mixes, show.h decides what
 * goes out, and this is the wireless on your desk.
 */
#include "apps/common/app.h"
#define MP3_NO_STRING
#include "media/mp3.c"
#include "apps/radio/script.gen.h"

enum { W = 960, H = 600 };
enum { M_FILE = 129, M_EDIT, M_RADIO, M_RECORDS };
enum { I_ON = 1, I_NEXT, I_NEWS, I_LOUDER = 5, I_QUIETER, I_OPENS = 8 };
#include "apps/radio/deck.h"
#include "apps/radio/show.h"

static const char *const people[] = { "Rosalind Peck", "Gerald Ottershaw", "Terry Nibbs", "Dame Cordelia Vane", "Edwin" };

/* ---- the loudspeaker ---- */
static SndChannelPtr chan;
static Ptr heads, buffer[2];
static bool on;
static int needle_m, needle_v;
static struct { uint32_t magic; int32_t loud; bool quiet_start; } prefs = { 0x52414431, 78, false };

static void set_loud(int v)
{
    prefs.loud = MAX(0, MIN(100, v));
    uint32_t g = (uint32_t)(prefs.loud * prefs.loud * 256 / 10000);
    SndCommand c = { volumeCmd, 0, (int32_t)(g << 16 | g) };
    if (chan)
        SndDoImmediate(chan, &c);
    app_dirty = true;
}
static void fill(int i)
{
    desk_take((int16_t *)Gn(buffer[i] + 16, BLOCK * 4), BLOCK);
    wr32(buffer[i], BLOCK), wr32(buffer[i] + 4, 1);
}
static void back(SndChannelPtr c, const SndCommand *cmd)
{
    (void)c;
    if (cmd->cmd == SND_DOUBLEBACK && on)
        fill(cmd->param1 & 1);
}
static void load_all(void)
{
    for (int i = -1; i < TUNES + STINGS; i++) {
        Handle h = GetResource(i < 0 ? FOUR_CC('N', 'f', 'V', 'o') : FOUR_CC('N', 'f', 'M', 'u'), (int16_t)(i < 0 ? 128 : 128 + i));
        if (!h)
            continue;
        HLock(h);
        int32_t n = GetHandleSize(h);
        const uint8_t *d = Gn(rd32(h), (uint32_t)n);
        if (i < 0)
            voice_data = d;
        else
            reels[i].data = d, reels[i].len = n;
    }
}
static void turn_off(void)
{
    on = false;
    if (chan)
        SndDisposeChannel(chan, true);
    chan = 0;
    level_m = level_v = needle_m = needle_v = 0;
    app_dirty = true;
}
static void turn_on(void)
{
    if (on)
        return;
    if (!heads)
        heads = NewPtrClear(24), buffer[0] = NewPtrClear(16 + BLOCK * 4), buffer[1] = NewPtrClear(16 + BLOCK * 4);
    if (!heads || !buffer[0] || !buffer[1] || SndNewChannel(&chan, sampledSynth, 0, 0) != noErr) {
        chan = 0;
        SysBeep(10);
        return;
    }
    SndSetNativeCallBack(chan, back);
    wr16(heads, 2), wr16(heads + 2, 16), wr16(heads + 4, 0), wr16(heads + 6, 0);
    wr32(heads + 8, 44100u << 16), wr32(heads + 12, buffer[0]), wr32(heads + 16, buffer[1]), wr32(heads + 20, 0);
    on = true;
    set_loud(prefs.loud);
    fill(0), fill(1);
    if (SndPlayDoubleBuffer(chan, heads) != noErr)
        turn_off();
    app_dirty = true;
}

/* ---- the wireless ---- */
enum { GX = 322, GY = 46, GW = 596, GH = 262 };         /* the glass */
enum { SX = 172, SY = 186, SR = 118 };                  /* the speaker */
enum { KY = 352, B1 = 360, B2 = 452, B3 = 544, KX = 838 };      /* the buttons, and the knob */
enum { RX = 40, RY = 430, RS = 88, RG = 11 };           /* the records */
enum { HIT_NONE, HIT_ON, HIT_NEXT, HIT_NEWS, HIT_KNOB, HIT_RECORD };
static struct canvas cabinet;
static int down, down_arg, over = -1, slide;

static void soft(int x, int y, int w, int h, int r, int deep, int a)    /* a shadow */
{
    for (int i = deep; i > 0; i--) {
        cv_begin();
        cv_round((x - i) * 16, (y - i / 3) * 16, (w + i * 2) * 16, (h + i + i / 3) * 16, (r + i) * 16);
        cv_fill_at(0x180c3c, 0x180c3c, a / deep, 0, 0);
    }
}
static void sleeve(int t, int x, int y, int s)
{
    uint32_t a = tunes[t].c0, b = tunes[t].c1;
#define X(v) (x * 16 + (v) * s * 16 / 100)
#define Y(v) (y * 16 + (v) * s * 16 / 100)
#define D(v) ((v) * s * 16 / 100)
    cv_box(x, y, s, s, 4, a, b);
    switch (t) {
    case 0:                                     /* the sun, in a cup */
        for (int i = 0; i < 12; i++) {
            int c = cv_cos(i * 64 / 3), q = cv_sin(i * 64 / 3);
            cv_begin(), cv_line(X(50) + D(27) * c / 4096, Y(40) + D(27) * q / 4096, X(50) + D(34) * c / 4096, Y(40) + D(34) * q / 4096, D(4)), cv_fill(0xfff3c4, 0xfff3c4);
        }
        cv_begin(), cv_ellipse(X(50), Y(40), D(21), D(21)), cv_fill(0xfffbe4, 0xffe27a);
        cv_begin(), cv_round(X(24), Y(54), D(46), D(28), D(13)), cv_round(X(24), Y(54), D(46), D(14), D(2)), cv_fill(0xffffff, 0xf2e6d8);
        cv_begin(), cv_ellipse(X(72), Y(65), D(10), D(9)), cv_ellipse(X(72), Y(65), D(6), D(5)), cv_hole(), cv_fill(0xf8efe4, 0xf2e6d8);
        break;
    case 1:                                     /* a bus, in the rain */
        for (int i = 0; i < 16; i++) {
            int q = (i * 37) % 100, r = (i * 61) % 52;
            cv_begin(), cv_line(X(q), Y(r), X(q - 3), Y(r + 8), D(1)), cv_fill_at(0xbfe0ff, 0xbfe0ff, 130, 0, 0);
        }
        cv_begin(), cv_round(X(14), Y(44), D(72), D(34), D(6)), cv_fill(0xe8503a, 0xa82c26);
        for (int i = 0; i < 4; i++)
            cv_begin(), cv_round(X(20 + i * 16), Y(50), D(12), D(12), D(2)), cv_fill(0xffe9a0, 0xffc85a);
        cv_begin(), cv_ellipse(X(32), Y(79), D(7), D(7)), cv_ellipse(X(69), Y(79), D(7), D(7)), cv_fill(0x14142a, 0x14142a);
        cv_begin(), cv_rect(x + 2, y + s * 86 / 100, s - 4, MAX(s / 50, 1), 0x6f9ad0);
        break;
    case 2:                                     /* somebody asleep on the piano */
        for (int i = 0; i < 9; i++)
            cv_begin(), cv_round(X(6 + i * 10), Y(60), D(9), D(32), D(1)), cv_fill(0xfffef8, 0xe9e2d2);
        for (int i = 0; i < 8; i++)
            if (i % 7 != 2 && i % 7 != 6)
                cv_begin(), cv_round(X(13 + i * 10), Y(60), D(5), D(19), D(1)), cv_fill(0x17131f, 0x2c2638);
        cv_begin(), cv_ellipse(X(53), Y(49), D(28), D(13)), cv_ellipse(X(27), Y(45), D(12), D(11)), cv_fill(0x191520, 0x191520);
        cv_begin(), cv_pt(X(17), Y(40)), cv_pt(X(18), Y(27)), cv_pt(X(26), Y(36)), cv_close(), cv_pt(X(28), Y(36)), cv_pt(X(36), Y(28)), cv_pt(X(37), Y(41)), cv_close(), cv_fill(0x191520, 0x191520);
        cv_begin(), cv_line(X(78), Y(52), X(90), Y(66), D(6)), cv_fill(0x191520, 0x191520);
        cv_begin(), cv_ellipse(X(30), Y(56), D(5), D(3)), cv_fill(0xffffff, 0xffffff);
        break;
    case 3:                                     /* nine of them */
        for (int i = 0; i < 9; i++) {
            static const uint32_t k[] = { 0xffe14a, 0xff8a3c, 0xff4f6a, 0x7af0c0, 0xffffff, 0xff7ad8, 0x4ac8ff, 0x7a8aff, 0xc07aff };
            cv_begin(), cv_round(X(18 + i % 3 * 22), Y(18 + i / 3 * 22), D(19), D(19), D(4)), cv_fill(k[i], cv_mix(k[i], 0x3a1480, 90));
        }
        break;
    case 4:                                     /* a disk, and lightning */
        cv_begin(), cv_ellipse(X(50), Y(50), D(37), D(37)), cv_ellipse(X(50), Y(50), D(8), D(8)), cv_hole(), cv_fill(0xf0f0f6, 0x8a8a98);
        for (int i = 1; i < 4; i++)
            cv_begin(), cv_ellipse(X(50), Y(50), D(10 + i * 7), D(10 + i * 7)), cv_ellipse(X(50), Y(50), D(9 + i * 7), D(9 + i * 7)), cv_hole(), cv_fill(0x9a9aaa, 0x6a6a7a);
        cv_begin(), cv_pt(X(58), Y(6)), cv_pt(X(30), Y(54)), cv_pt(X(47), Y(54)), cv_pt(X(38), Y(95)), cv_pt(X(72), Y(41)), cv_pt(X(54), Y(41)), cv_close(), cv_fill(0xfff07a, 0xffa020);
        break;
    case 5:                                     /* a little boat, and the moon */
        cv_begin(), cv_ellipse(X(70), Y(27), D(13), D(13)), cv_fill(0xfffbe8, 0xf4ecc4);
        cv_begin(), cv_pt(X(47), Y(20)), cv_pt(X(47), Y(58)), cv_pt(X(20), Y(58)), cv_close(), cv_fill(0xffffff, 0xe4f0f0);
        cv_begin(), cv_pt(X(51), Y(30)), cv_pt(X(51), Y(58)), cv_pt(X(69), Y(58)), cv_close(), cv_fill(0xfff0e8, 0xf0d0c8);
        cv_begin(), cv_pt(X(16), Y(62)), cv_pt(X(80), Y(62)), cv_pt(X(68), Y(76)), cv_pt(X(28), Y(76)), cv_close(), cv_fill(0x7a3f2c, 0x54281e);
        cv_begin(), cv_rect(x + 2, y + s * 75 / 100, s - 4, s * 22 / 100, 0x2c6a88);
        for (int i = 0; i < 5; i++)
            cv_begin(), cv_ellipse(X(12 + i * 19), Y(82 + i % 2 * 6), D(7), D(1)), cv_fill(0xb4e4e4, 0xb4e4e4);
        break;
    case 6:                                     /* hello */
        cv_begin(), cv_line(X(50), Y(20), X(50), Y(10), D(3)), cv_ellipse(X(50), Y(10), D(5), D(5)), cv_fill(0xffffff, 0xffffff);
        cv_begin(), cv_round(X(20), Y(22), D(60), D(48), D(12)), cv_fill(0xffffff, 0xd6e6e0);
        cv_begin(), cv_round(X(27), Y(30), D(46), D(26), D(8)), cv_fill(0x12382c, 0x0c241e);
        cv_begin(), cv_ellipse(X(40), Y(42), D(5), D(6)), cv_ellipse(X(60), Y(42), D(5), D(6)), cv_fill(0x8affc0, 0x4ae890);
        for (int i = 0; i < 5; i++)
            cv_begin(), cv_round(X(33 + i * 7), Y(60), D(5), D(5), D(1)), cv_fill(0x1f9a6a, 0x1f9a6a);
        cv_begin(), cv_round(X(30), Y(75), D(40), D(20), D(6)), cv_fill(0xf4fbf8, 0xc4d8d0);
        break;
    case 7:                                     /* two-tone */
        for (int j = 0; j < 4; j++)
            for (int i = 0; i < 9; i++)
                if ((i + j) & 1)
                    cv_begin(), cv_rect(x + s * (5 + i * 10) / 100, y + s * (64 + j * 8) / 100, s / 10 + 1, s * 8 / 100 + 1, 0x15151b);
        cv_begin(), cv_ellipse(X(50), Y(24), D(11), D(12)), cv_fill(0x15151b, 0x15151b);
        cv_begin(), cv_round(X(33), Y(13), D(34), D(5), D(2)), cv_round(X(39), Y(3), D(22), D(13), D(2)), cv_fill(0x15151b, 0x15151b);
        cv_begin(), cv_pt(X(33), Y(62)), cv_pt(X(38), Y(38)), cv_pt(X(62), Y(38)), cv_pt(X(67), Y(62)), cv_close(), cv_fill(0x15151b, 0x15151b);
        cv_begin(), cv_pt(X(45), Y(38)), cv_pt(X(55), Y(38)), cv_pt(X(50), Y(58)), cv_close(), cv_fill(0xffffff, 0xffffff);
        cv_begin(), cv_pt(X(48), Y(40)), cv_pt(X(52), Y(40)), cv_pt(X(53), Y(54)), cv_pt(X(50), Y(58)), cv_pt(X(47), Y(54)), cv_close(), cv_fill(0x15151b, 0x15151b);
        break;
    default:                                    /* one window still lit */
        for (int i = 0; i < 12; i++)
            cv_begin(), cv_ellipse(X((i * 41 + 7) % 92 + 4), Y((i * 23 + 5) % 44 + 4), D(1), D(1)), cv_fill(0xffffff, 0xffffff);
        for (int i = 0; i < 5; i++) {
            int h = 26 + (i * 17) % 24;
            cv_begin(), cv_rect(x + s * (4 + i * 19) / 100, y + s * (95 - h) / 100, s * 17 / 100, s * h / 100, 0x0a0722);
        }
        cv_begin(), cv_rect(x + s * 47 / 100, y + s * 62 / 100, s * 7 / 100, s * 9 / 100, 0xffd060);
        cv_begin(), cv_ellipse(X(51), Y(66), D(14), D(14)), cv_fill_at(0xffd060, 0xffd060, 50, 0, 0);
    }
    cv_begin(), cv_pt(x * 16, y * 16), cv_pt((x + s) * 16, y * 16), cv_pt((x + s) * 16, (y + s / 5) * 16), cv_pt(x * 16, (y + s * 3 / 5) * 16), cv_close(), cv_fill_at(0xffffff, 0xffffff, 26, 0, 0);
#undef X
#undef Y
#undef D
}
static void build_cabinet(void)                 /* what doesn't move */
{
    cv_use(&cabinet);
    for (int y = 0; y < H; y++)                 /* clear indigo plastic, with the light coming through it */
        for (int x = 0; x < W; x++) {
            int dx = (x - 300) / 4, dy = (y + 60) / 2, d = MIN(256, (dx * dx + dy * dy) / 420);
            uint32_t c = cv_mix(0x8f7df0, 0x3b25a4, d);
            if ((x + y) % 2 && y % 2)
                c = cv_mix(c, 0xffffff, 3);
            cv_px[y * W + x] = __builtin_bswap32(c);
        }
    cv_begin(), cv_round(8 * 16, 6 * 16, (W - 16) * 16, 30 * 16, 15 * 16), cv_fill_at(0xffffff, 0xb4a8ff, 70, 0, 0);
    soft(20, 20, W - 40, H - 40, 30, 10, 130);
    cv_box(19, 19, W - 38, H - 38, 31, 0xffffff, 0x9a90c8);
    cv_box(21, 21, W - 42, H - 42, 29, 0xfdfdff, 0xdcdce6);     /* the front, in white, with a fine stripe */
    for (int y = 24; y < H - 24; y += 4) {
        int in = y < 50 ? 50 - y : y > H - 50 ? y - (H - 50) : 0, e = 21 + (in ? 29 - cv_sqrt(MAX(0, 29 * 29 - in * in)) : 0);
        for (int x = e + 1; x < W - e - 1; x++)
            cv_set(x, y, cv_mix(cv_get(x, y), 0x6a6aa0, 14)), cv_set(x, y + 1, cv_mix(cv_get(x, y + 1), 0x6a6aa0, 7));
    }
    /* the speaker */
    cv_disc(SX, SY + 2, SR + 15, 0xa8a8ba, 0xffffff);
    cv_disc(SX, SY, SR + 13, 0xffffff, 0xa0a0b4);
    cv_disc(SX, SY, SR + 8, 0x8a8a9e, 0xe8e8f0);
    cv_disc(SX, SY, SR + 4, 0x2a2048, 0x443a70);
    for (int ring_ = 0; ring_ * 9 <= SR - 4; ring_++) {
        int n = ring_ ? ring_ * 6 : 1;
        for (int i = 0; i < n; i++) {
            int a16 = i * 4096 / n, a = a16 / 16, f = a16 % 16;         /* the sixteenths between two angles */
            int s = (cv_sin(a) * (16 - f) + cv_sin(a + 1) * f) / 16, c = (cv_cos(a) * (16 - f) + cv_cos(a + 1) * f) / 16;
            int x = SX * 16 + ring_ * 9 * 16 * c / 4096, y = SY * 16 + ring_ * 9 * 16 * s / 4096;
            cv_begin(), cv_ellipse(x, y + 10, 52, 52), cv_fill(0x6a60a0, 0x6a60a0);
            cv_begin(), cv_ellipse(x, y, 50, 50), cv_fill(0x0e081e, 0x1a1230);
        }
    }
    cv_font(kFontSans, 12, 1);
    cv_centre(SX, SY + SR + 40, "NINEFOLD RADIO", 0x4a3a9a);
    cv_font(kFontSans, 11, 0);
    cv_centre(SX, SY + SR + 56, "the only station inside your computer", 0x77778c);
    /* the glass */
    cv_box(GX - 7, GY - 6, GW + 14, GH + 14, 25, 0xa4a4b8, 0xffffff);
    cv_box(GX - 5, GY - 5, GW + 10, GH + 10, 23, 0x5a5478, 0xb0acc8);
    cv_box(GX, GY, GW, GH, 18, 0x140b38, 0x33207c);
    /* the shelf of records */
    cv_font(kFontSans, 12, 1);
    cv_text(RX + 2, RY - 13, "Ask for a record", 0x4a3a9a);
    for (int t = 0; t < TUNES; t++) {
        int x = RX + t * (RS + RG);
        soft(x, RY, RS, RS, 4, 6, 150);
        sleeve(t, x, RY, RS);
        cv_font(kFontSans, 11, 0);
        char a[40], b[40] = "";
        ksnprintf(a, sizeof a, "%s", tunes[t].name);
        if (cv_width(a) > RS + 8)               /* in two lines, at the space that suits */
            for (int i = (int)strlen(a) - 1; i > 0; i--)
                if (a[i] == ' ') {
                    a[i] = 0;
                    if (cv_width(a) <= RS + 8) {
                        ksnprintf(b, sizeof b, "%s", tunes[t].name + i + 1);
                        break;
                    }
                    a[i] = ' ';
                }
        cv_centre(x + RS / 2, RY + RS + 15, a, 0x33334a);
        cv_centre(x + RS / 2, RY + RS + 28, b, 0x33334a);
    }
}
static void button(int x, int y, int r, int what, bool lit)
{
    bool in = down == what;
    cv_disc(x, y + 3, r + 4, 0xb0b0c4, 0xffffff);
    cv_disc(x, y, r + 3, 0xffffff, 0x8c8ca4);
    if (lit)
        cv_disc(x, y, r, in ? 0x4a2cc0 : 0xa08cff, in ? 0x7a60f0 : 0x4322b8);
    else
        cv_disc(x, y, r, in ? 0xc4c4d2 : 0xffffff, in ? 0xe4e4ee : 0xc6c6d6);
    cv_begin(), cv_ellipse(x * 16, (y - r * 4 / 9) * 16, r * 12, r * 7), cv_fill_at(0xffffff, 0xffffff, lit ? 60 : 130, 0, 0);
    uint32_t c = lit ? 0xffffff : 0x3c3470;
    if (what == HIT_ON) {                       /* the usual sign for it */
        for (int i = 0; i < 15; i++)
            cv_begin(), cv_line(x * 16 + 9 * cv_cos(i * 12 - 42) / 256, y * 16 + 9 * cv_sin(i * 12 - 42) / 256, x * 16 + 9 * cv_cos(i * 12 - 30) / 256, y * 16 + 9 * cv_sin(i * 12 - 30) / 256, 40), cv_fill(c, c);
        cv_begin(), cv_line(x * 16, (y - 11) * 16, x * 16, (y - 2) * 16, 40), cv_fill(c, c);
    } else if (what == HIT_NEXT) {
        for (int i = 0; i < 2; i++)
            cv_begin(), cv_pt((x - 9 + i * 8) * 16, (y - 7) * 16), cv_pt((x - 1 + i * 8) * 16, y * 16), cv_pt((x - 9 + i * 8) * 16, (y + 7) * 16), cv_close(), cv_fill(c, c);
        cv_rect(x + 7, y - 7, 3, 14, c);
    } else {                                    /* a newspaper */
        cv_begin(), cv_round((x - 10) * 16, (y - 8) * 16, 20 * 16, 16 * 16, 24), cv_fill(c, c);
        uint32_t p = lit ? 0x5a3ad0 : 0xe8e8f2;
        cv_rect(x - 8, y - 6, 16, 3, p), cv_rect(x - 8, y - 1, 7, 7, p);
        for (int i = 0; i < 4; i++)
            cv_rect(x + 1, y - 1 + i * 2, 7, 1, p);
    }
}
static int wrap(int x, int y, int w, int lh, const char *s, int most, uint32_t c, bool draw)
{
    int n = 0;
    while (*s && n < most) {
        while (*s == ' ')
            s++;
        int len = (int)strlen(s), k = 0, room = 0;
        while (k < len) {
            int e = k + 1;
            while (e < len && s[e] != ' ')
                e++;
            if (TextWidth(s, 0, (int16_t)e) > w)
                break;
            room = k = e;
        }
        if (!room)
            break;
        if (draw) {
            char t[200];
            memcpy(t, s, (size_t)MIN(room, 199)), t[MIN(room, 199)] = 0;
            cv_text(x, y + n * lh, t, c);
        }
        n++, s += room;
    }
    return n;
}
static void clip_to(int x, int y, int w, int h)
{
    Rect r = { (int16_t)y, (int16_t)x, (int16_t)(y + h), (int16_t)(x + w) };
    SetPort(cv->gw);
    ClipRect(&r);
}
static void glass(void)
{
    enum { AMBER = 0xffc46a, PALE = 0xe9e4ff, DIM = 0x8f82d4 };
    /* the scale along the top, and the needle that is always in the same place */
    cv_font(kFontSans, 11, 0);
    for (int i = 0; i <= 40; i++) {
        int x = GX + 28 + i * 9;
        cv_rect(x, GY + 34, 1, i % 4 ? 4 : 8, on ? 0x8f82d4 : 0x4a3e86);
        if (!(i % 8)) {
            char t[8];
            ksnprintf(t, sizeof t, "%d", 88 + i / 2);
            cv_centre(x, GY + 26, t, on ? 0xb9aef0 : 0x5a4e96);
        }
    }
    int x = GX + 28 + 238 * 9 / 10;             /* 99.9 */
    if (on)
        for (int i = 5; i; i--)
            cv_begin(), cv_round((x - i) * 16, (GY + 14) * 16, (i * 2 + 2) * 16, 32 * 16, i * 16), cv_fill_at(0xff7a3a, 0xff7a3a, 22, 0, 0);
    cv_rect(x, GY + 14, 2, 32, on ? 0xffa060 : 0x7a4a5a);
    /* the lamp */
    int lx = GX + GW - 118;
    if (on)
        soft(lx, GY + 16, 92, 22, 11, 6, 90);
    cv_box(lx, GY + 16, 92, 24, 12, on ? 0xff6a58 : 0x3a2a5c, on ? 0xd01c24 : 0x2c1f4c);
    cv_font(kFontSans, 12, 1);
    cv_centre(lx + 46, GY + 32, "ON AIR", on ? 0xffffff : 0x6a5a98);
    clip_to(GX + 20, GY, GW - 40, GH);
    if (!on) {
        cv_font(kFontSans, 24, 1);
        cv_text(GX + 28, GY + 110, "It's very quiet.", DIM);
        cv_font(kFontSans, 15, 0);
        cv_text(GX + 28, GY + 138, "Press the power button, and they'll start without you.", 0x6f62b4);
    } else {
        bool record = now_on.page == PG_RECORD && now_on.tune >= 0;
        cv_font(kFontSans, 11, 1);
        cv_text(GX + 28, GY + 72, page_name[now_on.page], AMBER);
        int clip = record && !voice.on ? -1 : now_on.clip;
        if (record && music[live].on && clip < 0) {
            const char *nm = tunes[now_on.tune].name;
            sleeve(now_on.tune, GX + 28, GY + 84, 104);
            cv_font(kFontSans, 24, 1);
            if (cv_width(nm) > GW - 190)
                cv_font(kFontSans, 20, 1);
            cv_text(GX + 150, GY + 112, nm, 0xffffff);
            cv_font(kFontSans, 15, 0);
            cv_text(GX + 150, GY + 136, tunes[now_on.tune].by, PALE);
            const struct deck *d = &music[live];
            int w = GW - 190, at = d->total > 0 ? (int)((int64_t)(d->total - d->left) * w / d->total) : 0, sec = d->total == 0x7fffffff ? 0 : d->left / 44100;
            cv_box(GX + 150, GY + 160, w, 6, 3, 0x1a1046, 0x2c1c6c), cv_box(GX + 150, GY + 160, MAX(at, 6), 6, 3, 0xffd890, 0xff9a3c);
            char t[24];
            ksnprintf(t, sizeof t, "-%d:%02d", sec / 60, sec % 60);
            cv_font(kFontSans, 11, 0);
            cv_text(GX + 150, GY + 184, t, DIM);
        } else if (clip >= 0) {
            const char *s = clips[clip].words;
            int size = 20, lh = 25;
            cv_font(kFontSans, size, 0);
            if (wrap(0, 0, GW - 60, lh, s, 9, 0, false) > 4)
                size = 16, lh = 20, cv_font(kFontSans, size, 0);
            wrap(GX + 28, GY + 100, GW - 60, lh, s, 6, PALE, true);
            cv_font(kFontSans, 12, 1);
            cv_text(GX + 28, GY + 212, people[clips[clip].who], DIM);
        } else {                                /* a jingle, and nobody speaking yet */
            static const char *const busy[][2] = {
                { "Ninefold Radio", "Somebody is looking for the microphone." }, { "Ninefold Radio", "The next record is being dusted." },
                { "Ninefold Radio", "The only station inside your computer." }, { "And now, this.", "Hold on to your purse." },
                { "Ninefold Radio News", "Gerald is straightening his tie." }, { "The Weather", "Gerald is looking out of the window." },
                { "Your Letters", "Rosalind is finding the letter opener." }, { "The Desktop Forecast", "Issued by the Finder." },
                { "Thought for the Day", "The speaker is washing one leg." }, { "The Creaking Gate", "Please dim the lights." } };
            cv_font(kFontSans, 24, 1);
            cv_text(GX + 28, GY + 118, busy[now_on.page][0], 0xffffff);
            cv_font(kFontSans, 15, 0);
            cv_text(GX + 28, GY + 144, busy[now_on.page][1], PALE);
        }
        if (next_tune >= 0) {                   /* what is to come */
            char t[100];
            ksnprintf(t, sizeof t, "Later: %s", tunes[next_tune].name);
            cv_font(kFontSans, 12, 0);
            cv_text(GX + GW - 28 - cv_width(t), GY + 212, t, DIM);
        }
    }
    /* what has been happening, going by */
    clip_to(GX + 20, GY + GH - 36, GW - 40, 30);
    cv_rect(GX + 20, GY + GH - 36, GW - 40, 1, 0x5a48b0);
    if (on && today[0]) {
        cv_font(kFontSans, 13, 0);
        int w = cv_width(today) + 80;
        slide %= w;
        for (int q = -slide; q < GW; q += w)
            cv_text(GX + 24 + q, GY + GH - 14, today, 0xffd9a0);
    }
    clip_to(0, 0, W, H);
    cv_begin();                                 /* the light from the window, on the glass */
    cv_pt((GX + 18) * 16, GY * 16), cv_curve((GX + 2) * 16, (GY + 2) * 16, GX * 16, (GY + 12) * 16, GX * 16, (GY + 20) * 16), cv_pt(GX * 16, (GY + 150) * 16);
    cv_curve((GX + 200) * 16, (GY + 120) * 16, (GX + 420) * 16, (GY + 60) * 16, (GX + GW) * 16, (GY + 52) * 16);
    cv_pt((GX + GW) * 16, (GY + 20) * 16), cv_curve((GX + GW) * 16, (GY + 8) * 16, (GX + GW - 4) * 16, GY * 16, (GX + GW - 18) * 16, GY * 16), cv_close();
    cv_fill_at(0xffffff, 0xffffff, 16, 0, 0);
}
static void meter(int x, int y, int v)          /* ten little lamps */
{
    for (int i = 0; i < 12; i++) {
        uint32_t c = i < 8 ? 0x4ad07a : i < 10 ? 0xffc040 : 0xff5040;
        bool lit = v > i * 1500;
        cv_box(x + i * 8, y, 6, 10, 2, lit ? cv_mix(c, 0xffffff, 90) : 0xb4b4c6, lit ? c : 0xc8c8d6);
    }
}
static void draw(void)
{
    cv_blit(&cabinet, 0, 0, W, H, 0, 0, -1);
    int push = MIN(MAX(needle_m, needle_v) / 2600, 9);          /* the cone moves */
    if (on && push)
        for (int i = push; i; i--)
            cv_begin(), cv_ellipse(SX * 16, SY * 16, (SR - 10 - i * 7) * 16, (SR - 10 - i * 7) * 16), cv_fill_at(0xa890ff, 0x6a4af0, 11, 0, 0);
    glass();
    button(B1, KY, 24, HIT_ON, on), button(B2, KY, 24, HIT_NEXT, false), button(B3, KY, 24, HIT_NEWS, on && now_on.page == PG_NEWS);
    cv_font(kFontSans, 11, 0);
    cv_centre(B1, KY + 44, on ? "On" : "Off", 0x55556c), cv_centre(B2, KY + 44, "Next", 0x55556c), cv_centre(B3, KY + 44, "News", 0x55556c);
    cv_text(610, KY - 9, "Talking", 0x55556c), cv_text(610, KY + 13, "Music", 0x55556c);
    meter(664, KY - 18, needle_v), meter(664, KY + 4, needle_m);
    /* the knob: brushed, and lit from above */
    for (int i = 0; i <= 20; i++) {
        int a = 64 + 32 + i * 192 / 20, c = cv_cos(a), s = cv_sin(a);
        bool lit = i * 5 <= prefs.loud;
        cv_begin(), cv_line(KX * 16 + 39 * c / 256, KY * 16 + 39 * s / 256, KX * 16 + 43 * c / 256, KY * 16 + 43 * s / 256, 34), cv_fill(lit ? 0x6a48e0 : 0xb8b8ca, lit ? 0x6a48e0 : 0xb8b8ca);
    }
    cv_disc(KX, KY + 3, 35, 0x9a9ab0, 0xc8c8d8), cv_disc(KX, KY, 34, 0xffffff, 0x7c7c94), cv_disc(KX, KY, 31, 0xd2d2e0, 0xfafaff), cv_disc(KX, KY, 28, 0xf6f6fc, 0xc8c8d8);
    int a = 64 + 32 + prefs.loud * 192 / 100, c = cv_cos(a), s = cv_sin(a);
    cv_begin(), cv_line(KX * 16 + 15 * c / 256, KY * 16 + 15 * s / 256, KX * 16 + 24 * c / 256, KY * 16 + 24 * s / 256, 64), cv_fill(0x5a3ad0, 0x5a3ad0);
    cv_centre(KX, KY + 52, "Volume", 0x55556c);
    for (int t = 0; t < TUNES; t++) {
        int x = RX + t * (RS + RG);
        bool mine = on && now_on.tune == t && now_on.page == PG_RECORD;
        if (mine || over == t) {
            cv_box(x - 4, RY - 4, RS + 8, RS + 8, 7, mine ? 0xffa83c : 0x8a70f4, mine ? 0xf07820 : 0x5a3ad0);
            cv_blit(&cabinet, x, RY, RS, RS, x, RY, -1);
        }
    }
}
static int at(int x, int y, int *arg)
{
#define IN(cx, r) ((x - (cx)) * (x - (cx)) + (y - KY) * (y - KY) <= (r) * (r))
    if (IN(B1, 28)) return HIT_ON;
    if (IN(B2, 28)) return HIT_NEXT;
    if (IN(B3, 28)) return HIT_NEWS;
    if (IN(KX, 46)) return HIT_KNOB;
#undef IN
    int t = (x - RX) / (RS + RG);
    if (x >= RX && t < TUNES && (x - RX) % (RS + RG) < RS && y >= RY && y < RY + RS + 30) {
        *arg = t;
        return HIT_RECORD;
    }
    return HIT_NONE;
}
static void request(int t) { ask(t); turn_on(); app_dirty = true; }
static int held_y, held_loud;
static void press(int x, int y, int clicks, int mods)
{
    (void)clicks, (void)mods;
    down = at(x, y, &down_arg);
    held_y = y - x, held_loud = prefs.loud;
    app_dirty = true;
}
static void drag(int x, int y)
{
    if (down == HIT_KNOB)
        set_loud(held_loud + (held_y - (y - x)) / 2);
}
static void release(int x, int y)
{
    int arg = 0, h = at(x, y, &arg), was = down;
    down = HIT_NONE, app_dirty = true;
    if (h != was)
        return;
    if (h == HIT_ON)
        on ? turn_off() : turn_on();
    else if (h == HIT_NEXT)
        on ? skip() : turn_on();
    else if (h == HIT_NEWS)
        news_now(), turn_on();
    else if (h == HIT_RECORD && arg == down_arg)
        request(arg);
}
static void key(int ch, int vk, int mods)
{
    (void)vk, (void)mods;
    if (ch == ' ')
        on ? turn_off() : turn_on();
    else if (ch == 0x1d)
        on ? skip() : turn_on();
    else if (ch == 0x1e || ch == '+' || ch == '=')
        set_loud(prefs.loud + 5);
    else if (ch == 0x1f || ch == '-')
        set_loud(prefs.loud - 5);
    else if (ch >= '1' && ch <= '9')
        request(ch - '1');
    else if (ch == 'n' || ch == 'N')
        news_now(), turn_on(), app_dirty = true;
}
static void wheel(int x, int y, int n) { (void)x, (void)y; set_loud(prefs.loud - n * 4); }
static void menus(void)
{
    MenuHandle m = GetMenuHandle(M_RADIO);
    SetMenuItemText(m, I_ON, nf_pstr((Str255){ 0 }, on ? "Off" : "On"));
    CheckItem(m, I_OPENS, !prefs.quiet_start);
    for (int i = 0; i < TUNES; i++)
        CheckItem(GetMenuHandle(M_RECORDS), (int16_t)(i + 1), on && now_on.tune == i && now_on.page == PG_RECORD);
}
static void command(int menu, int item)
{
    if (menu == M_FILE)
        app_quit = true;
    else if (menu == M_RECORDS)
        request(item - 1);
    else if (menu == M_RADIO) {
        if (item == I_ON)
            on ? turn_off() : turn_on();
        else if (item == I_NEXT)
            on ? skip() : turn_on();
        else if (item == I_NEWS)
            news_now(), turn_on();
        else if (item == I_LOUDER || item == I_QUIETER)
            set_loud(prefs.loud + (item == I_LOUDER ? 10 : -10));
        else if (item == I_OPENS)
            prefs.quiet_start = !prefs.quiet_start;
    }
    app_dirty = true;
}
static void tick(void)
{
    static uint32_t drawn, looked;
    uint32_t now = TickCount();
    if (on)
        desk_ahead(2);
    Point p;
    app_get_mouse(&p);
    int arg = -1, h = FrontWindow() == app_win ? at(p.h, p.v, &arg) : HIT_NONE, was = over;
    over = h == HIT_RECORD ? arg : -1;
    if (over != was)
        app_dirty = true;
    if (on && now - drawn >= 3) {
        needle_m = MAX(level_m * (duck >> 4) >> 8 > needle_m ? level_m : 0, needle_m - 1100), needle_v = MAX(level_v, needle_v - 1400);
        drawn = now, slide += 2, app_dirty = true;
    }
    if (on && now - looked > 60 * 30)
        looked = now, look_round();
}
static bool closing(void)
{
    turn_off();
    app_save("Ninefold Radio", &prefs, sizeof prefs);
    return true;
}
static void start(void)
{
    __typeof__(prefs) was;
    if (app_load("Ninefold Radio", &was, sizeof was) == (int32_t)sizeof was && was.magic == prefs.magic)
        prefs = was;
    cv_seed ^= (NFClockNow() + TickCount()) * 2654435761u | 1;
    load_all();
    cv_new(&cabinet, W, H);
    build_cabinet();
    cv_use(&app_canvas);
    if (!prefs.quiet_start)
        turn_on();
}
int main(void)
{
    static struct app a = {
        .name = "Ninefold Radio", .creator = FOUR_CC('N', 'f', 'R', 'a'), .w = W, .h = H, .period = 1, .background = true,
        .start = start, .tick = tick, .draw = draw, .press = press, .drag = drag, .release = release, .key = key, .menus = menus, .command = command, .close = closing, .wheel = wheel,
    };
    return app_run(&a);
}
