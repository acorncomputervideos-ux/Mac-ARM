#pragma once
/*
 * Engaged Tone on a screen of 384 x 240 (original): the desk with the modem
 * on it, the browser, what the pages look like while they come down the
 * wire, the chat room and the telephone bill. pages.h has the words.
 */
#include "apps/engaged/art.gen.h"
#include "apps/common/small.h"
#include "apps/engaged/line.h"
#include "apps/engaged/pages.h"

static void play_music(int on);
static void keep(void);
enum { U_DESK, U_WEB, U_BILL };
enum { ET_MAGIC = 0x45543031, NLINES = 90, FIELD = 46, TOP = 48, FOOT = 222, PAGE_W = SW - 12, GUESTS = 5 };
static struct { uint32_t magic, visitors, worst; uint8_t speed, engaged, no_music, no_sound, asked, nguests; char guest[GUESTS][FIELD]; } prefs;
struct row { char kind; uint8_t arg; const char *s; int y, h, from, cost; };     /* it comes after `from` bytes and takes `cost` */
static struct {
    uint8_t screen, page, back_n, adv, adv_n, file, tune, post;
    uint8_t back[16];
    uint32_t t;
    int got, all, stall, scroll, tall, rows, file_got, file_left, note_t, bill_min, bill_p, press_x, press_y, typed, chat_n, chat_in, chat_back, chat_from, adv_x, adv_y, calls;
    char field[FIELD], note[48], chat[10][64], answer[150];
    uint8_t chat_by[10];
    struct row row[NLINES];
} ui;

static int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }
/* ---- drawing words the way a page does: no edge ---- */
static void ink(int x, int y, const char *s, uint32_t c)
{
    for (; *s; s++)
        if (*s >= 32 && *s < 127)
            blit(P_FONT + *s - 32, x, y, false, c, 256), x += pic_of(P_FONT + *s - 32).w;
}
static void ink_mid(int x, int y, const char *s, uint32_t c) { ink(x - words_wide(s) / 2, y, s, c); }
static void ink_big(int x, int y, const char *s, uint32_t c)    /* twice the size */
{
    for (; *s; s++) {
        if (*s < 32 || *s > 126) continue;
        struct pic p = pic_of(P_FONT + *s - 32);
        for (int r = 0; r < p.h; r++)
            for (int q = 0; q < p.w; q++)
                if (p.px[r * p.w + q])
                    box(x + 2 * q, y + 2 * r, 2, 2, c, 256);
        x += 2 * p.w;
    }
}
static int flow(int x, int y, int w, const char *s, uint32_t c, bool draw)      /* lines no wider than w; how many */
{
    int lines = 0;
    while (*s) {
        char t[80];
        int n = 0, keep_ = 0;
        while (s[n] && n < 79) {
            t[n] = s[n], t[n + 1] = 0;
            if (words_wide(t) > w) break;
            n++;
            if (!s[n] || s[n] == ' ') keep_ = n;
        }
        n = keep_ ? keep_ : n ? n : 1, t[n] = 0;
        if (draw) ink(x, y + lines * 13, t, c);
        lines++, s += n;
        while (*s == ' ') s++;
    }
    return lines;
}
static void raised(int x, int y, int w, int h, uint32_t c, bool in)
{
    uint32_t hi = in ? 0x707070 : 0xffffff, lo = in ? 0xffffff : 0x606060;
    box(x, y, w, h, c, 256), box(x, y, w, 1, hi, 256), box(x, y, 1, h, hi, 256), box(x, y + h - 1, w, 1, lo, 256), box(x + w - 1, y, 1, h, lo, 256);
}
static void knob(int x, int y, int w, const char *s, bool off)
{
    bool in = !off && ui.press_x >= x && ui.press_x < x + w && ui.press_y >= y && ui.press_y < y + 17;
    raised(x, y, w, 17, 0xc8c8c8, in), ink_mid(x + w / 2 + in, y + 2 + in, s, off ? 0x909090 : 0x101010);
}
static bool hit(int x, int y, int bx, int by, int w, int h) { return x >= bx && x < bx + w && y >= by && y < by + h; }
static int text_n(char *t, const char *a, int v, const char *b)
{
    int n = 0;
    for (; *a; a++) t[n++] = *a;
    n += number(t + n, v);
    for (; *b; b++) t[n++] = *b;
    t[n] = 0;
    return n;
}
static int text_money(char *t, int p)
{
    int n = number(t, p / 100);
    t[n++] = '.', t[n++] = (char)('0' + p % 100 / 10), t[n++] = (char)('0' + p % 10), t[n] = 0;
    return n;
}

/* ---- pages, and how they arrive ---- */
static const int pic_first[PICS] = { P_EDWIN, P_LORRY, P_SAUCER, P_SHED, P_GERBIL, P_DIG, P_GLOBE, P_POST };
static struct pic shown(int k) { return pic_of(pic_first[k]); }
static int num(const char **s)
{
    int v = 0;
    while (**s >= '0' && **s <= '9') v = v * 10 + *(*s)++ - '0';
    if (**s == ' ') (*s)++;
    return v;
}
static const char *line_of(const char *s, char *t, int cap)     /* one line out of a page */
{
    int n = 0;
    for (; *s && *s != '\n'; s++)
        if (n < cap - 1) t[n++] = *s;
    t[n] = 0;
    return *s ? s + 1 : s;
}
static void page_lay(void)
{
    const char *s = pages[ui.page].text;
    int y = 6, at = 700;                                /* and a while for nothing at all */
    ui.rows = 0;
    while (*s && ui.rows < NLINES) {
        char t[260];
        struct row *r = &ui.row[ui.rows++];
        const char *next = line_of(s, t, sizeof t), *u = t + 1;
        *r = (struct row){ .kind = *s, .y = y, .h = 13, .from = at, .cost = 260 };
        if (*s == '@' || *s == '>' || *s == '*' || *s == '~') r->arg = (uint8_t)num(&u);
        r->s = s + (u - t);
        switch (*s) {
        case '@': r->h = shown(r->arg).h + 4, r->cost = r->arg == PIC_GERBILS ? 1800 : shown(r->arg).w * shown(r->arg).h; break;
        case '#': r->h = 28; break;
        case '^': r->h = 20, r->cost = 1500; break;
        case '-': r->h = 9; break;
        case '?': r->h = 22; break;
        case '%': r->h = ui.answer[0] ? flow(0, 0, 330, ui.answer, 0, false) * 13 + 8 : 0; break;
        case '&': r->h = prefs.nguests * 13 + 2 * 13 + 4; break;
        case '$': r->h = 20, r->cost = 900; break;
        case ' ': r->h = flow(0, 0, PAGE_W - 24, u, 0, false) * 13 + 4, r->cost = 500; break;
        default: r->h = 15; break;
        }
        y += r->h, at += r->cost, s = next;
    }
    ui.tall = y + 8, ui.all = at;
}
static void say(const char *a) { put_text(ui.note, 48, a, 0), ui.note_t = 260; }
static void chat_put(int by, const char *s)
{
    if (ui.chat_n == 10) {
        for (int i = 0; i < 9; i++) put_text(ui.chat[i], 64, ui.chat[i + 1], 0), ui.chat_by[i] = ui.chat_by[i + 1];
        ui.chat_n = 9;
    }
    ui.chat_by[ui.chat_n] = (uint8_t)by, put_text(ui.chat[ui.chat_n++], 64, s, 0);
}
static void tune(bool on) { if (on != ui.tune) ui.tune = on, play_music(on); }
static void page_open(int p, bool remember)
{
    if (remember) {
        if (ui.back_n == 16) {
            for (int i = 0; i < 15; i++) ui.back[i] = ui.back[i + 1];
            ui.back_n = 15;
        }
        ui.back[ui.back_n++] = ui.page;
    }
    ui.page = (uint8_t)p, ui.got = 0, ui.scroll = 0, ui.stall = 20 + toss(50), ui.field[0] = 0, ui.typed = 0, ui.answer[0] = 0, ui.file = 0;
    tune(false), prefs.visitors += 1 + (uint32_t)toss(2);
    if (p == PG_POST) ui.post = 0;
    if (p == PG_CHAT) {
        ui.chat_n = 0, ui.chat_in = 200, ui.chat_back = 0;
        chat_put(5, "* You have come into the Front Room"), chat_put(5, "* There are 4 people here. Wipe your feet.");
    }
    page_lay();
}
static void advert(void) { ui.adv = (uint8_t)(1 + toss(ADVERTS)), ui.adv_x = 20 + toss(130), ui.adv_y = 58 + toss(70), play_sound(SO_DING); }

/* ---- pictures come in passes: first in lumps, then finer ---- */
static bool row_in(int s, int h, int rows)
{
    int e = (h + 7) / 8, q = (h + 3) / 8, u = (h + 1) / 4;
    int k = !(s & 7) ? s / 8 : !(s & 3) ? e + s / 8 : !(s & 1) ? e + q + s / 4 : e + q + u + s / 2;
    return k < rows;
}
static void picture(int i, int x, int y, int part, int whole)
{
    struct pic p = pic_of(i);
    int rows = whole ? (int)((int64_t)p.h * part / whole) : p.h;
    for (int r = 0; r < p.h; r++) {
        int from = -1, sy = y + r;
        for (int m = 0; m < 4 && from < 0; m++)
            if (row_in(r & ~((1 << m) - 1), p.h, rows)) from = r & ~((1 << m) - 1);
        if (sy < clip_y0 || sy >= clip_y1) continue;
        for (int q = 0; q < p.w; q++) {
            int v = from < 0 ? 0 : p.px[from * p.w + q];
            if (from < 0) scr[sy][x + q] = r == 0 || q == 0 || r == p.h - 1 || q == p.w - 1 ? 0x808080 : 0xd0d0d0;
            else if (v) scr[sy][x + q] = sm32(p.pal + 4 * v);
        }
    }
}
static void field_draw(int x, int y, int w)
{
    char t[FIELD + 2];
    raised(x, y, w, 17, 0xffffff, true);
    put_text(t, sizeof t, ui.field, ui.t / 30 % 2 ? "_" : "");
    ink(x + 4, y + 2, t, 0x101010);
}
static void row_draw(const struct row *r, int y)
{
    const struct page *p = &pages[ui.page];
    int part = ui.got - r->from, w = PAGE_W, tick = (int)ui.t;
    char t[260];
    if (part <= 0) return;
    line_of(r->s, t, sizeof t);
    switch (r->kind) {
    case '#': {
        int n = words_wide(t) * 2;
        if (n > w - 8) ink_mid(w / 2, y + 6, t, p->ink);
        else ink_big((w - n) / 2 + 2, y + 2, t, mixed(p->ink, p->paper, 170)), ink_big((w - n) / 2, y, t, p->ink);
        break;
    }
    case '=': ink_mid(w / 2, y, t, p->ink); break;
    case '.': ink_mid(w / 2, y, t, mixed(p->ink, p->paper, 90)); break;
    case '-': box(10, y + 3, w - 20, 1, 0x808080, 256), box(10, y + 4, w - 20, 1, 0xffffff, 256); break;
    case ' ': flow(12, y, w - 24, t, p->ink, true); break;
    case '>': case '*': case '~': {
        uint32_t c = p->paper == 0xf4f0ff || p->paper > 0xc00000 ? 0x0000e0 : 0x70e0ff;
        int n = words_wide(t);
        box(14, y + 5, 4, 4, p->ink, 256), ink(24, y, t, c), box(24, y + 12, n, 1, c, 256);
        if (r->kind == '*') blit(P_NEW + tick / 16 % 2, 30 + n, y, false, 0, 0);
        break;
    }
    case '^':
        for (int x = 10; x < w - 24; x += 16) blit(P_FIRE + (tick / 6 + x / 16) % 3, x, y, false, 0, 0);
        break;
    case '$': {
        text_n(t, "", (int)(prefs.visitors + 1000000), "");
        const char *a = "You are visitor number";
        int n = words_wide(a) + 8, x = (w - n - 66) / 2;
        ink(x, y + 2, a, p->ink);
        for (int k = 1; k < 7; k++) {
            char d[2] = { t[k], 0 };
            box(x + n + k * 11 - 11, y, 10, 16, 0x101010, 256), ink_mid(x + n + k * 11 - 6, y + 1, d, 0x60ff60);
        }
        break;
    }
    case '?': field_draw(30, y, 250), knob(286, y, 56, ui.page == PG_GUESTS ? "Sign it" : "Ask", false); break;
    case '%': if (ui.answer[0]) flow(24, y, 330, ui.answer, 0x803010, true); break;
    case '&':
        ink(12, y, "NICE PAGE!! VISIT MINE!! - Dave", p->ink), ink(12, y + 13, "My mum says hello - a gerbil", p->ink);
        for (int k = 0; k < prefs.nguests; k++) {
            put_text(t, sizeof t, prefs.guest[k], " - you");
            ink(12, y + 26 + k * 13, t, 0xc02060);
        }
        break;
    case '@': {
        int k = r->arg, f = k == PIC_GERBILS || k == PIC_DIG ? tick / 12 % 2 : k == PIC_GLOBE ? tick / 8 % 6 : 0;
        if (k == PIC_GERBILS) {
            for (int j = 0; j < 9; j++) picture(pic_first[k] + (f + j) % 2, 16 + j * 38, y + (f + j) % 2 * -2 + 2, part, r->cost);
        } else {
            picture(pic_first[k] + f, (w - shown(k).w) / 2, y, part, r->cost);
        }
        break;
    }
    }
}
static void page_draw(void)
{
    const struct page *p = &pages[ui.page];
    clip(0, TOP, PAGE_W, FOOT - TOP);
    box(0, TOP, PAGE_W, FOOT - TOP, ui.got > 500 || ui.page == PG_CHAT ? p->paper : 0xc0c0c0, 256);
    if (p->tile >= 0 && ui.got > 700)
        for (int y = TOP - ui.scroll % 32; y < FOOT; y += 32)
            for (int x = 0; x < PAGE_W; x += 32) blit(P_TILE + p->tile, x, y, false, 0, 0);
    if (ui.page == PG_CHAT) {
        for (int i = 0; i < ui.chat_n; i++) {
            int by = ui.chat_by[i], y = TOP + 3 + i * 13, x = 6;
            if (by < 5) {
                const char *n = by < 4 ? chat_who[by] : "you";
                ink(x, y, n, chat_col[by]), x += words_wide(n), ink(x, y, ":", chat_col[by]), x += 8;
            }
            ink(x, y, ui.chat[i], by == 5 ? chat_col[5] : 0x202020);
        }
        field_draw(4, FOOT - 20, 296), knob(306, FOOT - 20, 60, "Say it", false);
    } else {
        for (int i = 0; i < ui.rows; i++) {
            int y = TOP + ui.row[i].y - ui.scroll;
            if (y < FOOT && y + ui.row[i].h > TOP) row_draw(&ui.row[i], y);
        }
    }
    clip(0, 0, SW, SH);
    int room = FOOT - TOP;                              /* how far down it is */
    box(PAGE_W, TOP, 12, room, 0xb0b0b0, 256);
    if (ui.tall > room && ui.page != PG_CHAT)
        raised(PAGE_W, TOP + ui.scroll * room / ui.tall, 12, room * room / ui.tall < 12 ? 12 : room * room / ui.tall, 0xd0d0d0, false);
}
static bool loading(void) { return ui.got < ui.all && ui.page != PG_CHAT; }
static void lights(int x, int y, int gap)
{
    bool busy = ln.state == L_SCREECH || (ln.state == L_ON && ((loading() && !ui.stall) || ui.file));
    bool on[5] = { true, ln.state >= L_TONE, ln.state >= L_LOGIN, busy && ui.t / 3 % 2, busy && ui.t * 7 / 16 % 3 == 0 };
    for (int i = 0; i < 5; i++) box(x + i * gap, y, 4, 3, on[i] ? (i < 3 ? 0x50ff50 : 0xff5040) : 0x402828, 256);
}
static void web_draw(void)
{
    static const struct { int x, w; const char *s; } tools[5] = { { 3, 40, "Back" }, { 45, 46, "Home" }, { 93, 56, "Reload" }, { 151, 42, "Stop" }, { 195, 64, "Hang up" } };
    char t[80];
    box(0, 0, SW, 48, 0xc8c8c8, 256), box(0, 47, SW, 1, 0x606060, 256);
    for (int i = 0; i < 5; i++) knob(tools[i].x, 3, tools[i].w, tools[i].s, (i == 0 && !ui.back_n) || (i == 3 && !loading() && !ui.file));
    if (ui.post) blit(P_POSTBIT, 268, 5 + (int)(ui.t / 12 % 2), false, 0, 0), ink(292, 5, "Post!", 0xc02020);
    raised(346, 2, 36, 27, 0x3068b0, true);
    blit(P_PIGEON + (loading() ? (int)ui.t / 7 % 4 : 0), 350, 5, false, 0, 0);
    ink(4, 29, "Go to:", 0x303030), raised(44, 28, 298, 17, 0xffffff, true), ink(48, 30, pages[ui.page].url, 0x101010);
    page_draw();
    box(0, FOOT, SW, SH - FOOT, 0xc8c8c8, 256), box(0, FOOT, SW, 1, 0xffffff, 256);
    if (ui.note_t) put_text(t, 60, ui.note, 0);
    else if (ln.state != L_ON) put_text(t, 60, "", 0);
    else if (ui.file) put_text(t, 60, "Fetching. Do not breathe", 0);
    else if (!loading()) put_text(t, 60, "Done, somehow", 0);
    else if (ui.stall) put_text(t, 60, "Waiting for a reply...", 0);
    else text_n(t, "", ui.got / 1000, " KB of "), text_n(t + slen(t), "", ui.all / 1000 + 1, " KB");
    ink(40, FOOT + 3, t, 0x202020), lights(5, FOOT + 8, 6);
    int n = text_n(t, "", line_minutes(), " min   ");
    if (line_pence() < 100) text_n(t + n, "", line_pence(), "p");
    else text_money(t + n, line_pence());
    ink(SW - 8 - words_wide(t), FOOT + 3, t, line_pence() > 100 ? 0xc02020 : 0x202020);
    if (ui.file) {                                      /* the famous one */
        static const char *const f[3] = { "GERBILS.ZIP", "SONG.WAV", "FASTER.EXE" };
        raised(70, 84, 236, 88, 0xc8c8c8, false), box(72, 86, 232, 14, 0x203880, 256), put_text(t, 60, "Fetching ", f[ui.file - 1]), ink(76, 86, t, 0xffffff);
        raised(80, 106, 216, 15, 0xffffff, true);
        int pc = ui.file_got / 100;
        for (int k = 0; k < pc * 21 / 100 + (pc == 99); k++) box(82 + k * 10, 108, 8, 11, 0x2848a0, 256);
        if (pc < 99) {
            static const char *const left[8] = { "6 days left", "4 minutes left", "11 hours left", "2 seconds left", "a fortnight left", "57 minutes left", "back after Easter", "1 minute left" };
            put_text(t, 60, left[ui.file_left % 8], 0);
        } else {
            put_text(t, 60, "Nearly there! Nearly there!", 0);
        }
        text_n(t + 60, "", pc, "%");
        ink(82, 126, t, 0x202020), ink(270, 126, t + 60, 0x202020), knob(158, 148, 60, "Give up", false);
    }
    if (ui.adv) {
        int k = ui.adv - 1, x = ui.adv_x, y = ui.adv_y;
        uint32_t c = ui.t / 12 % 2 ? 0xffff40 : 0xff60c0;
        raised(x, y, 196, 76, c, false), box(x + 2, y + 2, 192, 14, 0x203880, 256), ink(x + 6, y + 2, adverts[k].title, 0xffffff);
        raised(x + 181, y + 3, 12, 12, 0xc8c8c8, false), ink(x + 184, y + 2, "x", 0);
        ink_mid(x + 98, y + 21, adverts[k].a, 0x101010), ink_mid(x + 98, y + 34, adverts[k].b, 0x101010), knob(x + 74, y + 53, 48, "OK", false);
    }
    if (ln.mum) {
        for (int k = 0; k < 90; k++) box((int)((ui.t / 2 * 7919u + (uint32_t)k * 104729u) % SW), TOP + (int)((ui.t / 2 * 6101u + (uint32_t)k * 7907u) % 172u), 9, 2, k & 1 ? 0xffffff : 0x101010, 200);
        box(28, 74, 328, 104, 0x201430, 256), box(30, 76, 324, 100, 0xffffff, 256);
        blit(P_PHONE, 36, 88 + (int)(ui.t / 5 % 2), false, 0, 0);
        ink(108, 82, "Somebody has picked up the phone:", 0x806080);
        ink(108, 102, mum_says[ln.mum_say][0], 0xa01840), ink(108, 116, mum_says[ln.mum_say][1], 0xa01840);
        knob(108, 148, 132, "Five more minutes!", false), knob(248, 148, 96, "Oh, all right", false);
        box(30, 172, 324 * ln.mum_left / 900, 4, 0xe04040, 256);
    }
}
static void desk_draw(void)
{
    static const char *const doing[8] = { "", "Listening to the telephone hum", "Dialling", "Engaged!", "It's ringing!", "Computers, talking", "Nearly...", "" };
    char t[40];
    blit(P_DESK, 0, 0, false, 0, 0);
    blit(P_EDSIT + (ui.t / 40 % 5 == 1), 40, 43, false, 0, 0);
    lights(52, 193, 11);
    if (ln.state == L_RING && ui.t / 4 % 2) glow(153, 190, 26, 0xffe080, 90);
    if (ln.state == L_SCREECH)                          /* what it sounds like */
        for (int k = 0; k < 18; k++) {
            int h = 3 + (int)((ui.t / 3 * 31u + (uint32_t)k * 97u) % (ln.t < 110 ? 8u : ln.t < 250 ? 18u : 42u));
            box(30 + k * 4, 148 - h, 2, h, k & 1 ? 0xffd040 : 0xff7050, 210);
        }
    raised(196, 22, 180, 196, 0xc8c8c8, false), box(199, 25, 174, 15, 0x203880, 256), ink(204, 26, "Connect to PigeonNet", 0xffffff);
    blit(P_PIGEON + (ln.state ? (int)ui.t / 7 % 4 : 0), 344, 42, false, 0, 0);
    ink(204, 46, "Number", 0x303030), ink(256, 46, number_text, 0x101010);
    ink(204, 61, "Name", 0x303030), ink(256, 61, "you", 0x101010);
    ink(204, 76, "Modem", 0x303030);
    for (int i = 0; i < SPEEDS; i++) {
        bool on = prefs.speed == i;
        raised(204 + i * 42, 91, 40, 16, on ? 0x305090 : 0xd8d8d8, on), ink_mid(224 + i * 42, 92, speeds[i].name, on ? 0xffffff : 0x202020);
    }
    raised(204, 111, 164, 74, 0x081808, true);
    clip(205, 112, 162, 72);
    for (int i = ln.log_n > 5 ? ln.log_n - 5 : 0, y = 114; i < ln.log_n; i++, y += 13) ink(209, y, ln.log[i], 0x50f070);
    clip(0, 0, SW, SH);
    knob(238, 194, 96, ln.state ? "Cancel" : ln.log_n ? "Try again" : "Connect", false);
    put_text(t, 40, ln.state ? doing[ln.state] : ln.dropped ? "You have been cut off" : ln.log_n ? "It is always engaged" : "Is anybody using the phone?", 0);
    write_mid(98, 18, t, 0xffffff);
    if (ln.state == L_IDLE && !ln.log_n && !ln.dropped) ink(209, 116, "Click Connect. Then wait.", 0x50f070), ink(209, 129, "Then wait a bit more.", 0x50f070);
}
static void bill_draw(void)
{
    char t[60];
    blit(P_DESK, 0, 0, false, 0x181030, 140);
    box(66, 8, 252, 224, 0x201430, 256), box(68, 10, 248, 220, 0xfffcf0, 256), box(68, 10, 248, 18, 0x2060a0, 256);
    ink_mid(192, 13, "THE TELEPHONE BILL", 0xffffff);
    struct { const char *what; int p; } rows[5] = { { "Getting through", 5 }, { "", ui.bill_min * 4 }, { "Screeching (free, sadly)", 0 }, { "Nan could not get through", 0 }, { "Wear on the sofa cushion", 12 } };
    text_n(t, "Time on line, ", ui.bill_min, ui.bill_min == 1 ? " minute" : " minutes");
    int total = 0;
    for (int i = 0; i < 5; i++) {
        char m[12];
        total += rows[i].p, text_money(m, rows[i].p);
        ink(78, 38 + i * 15, i == 1 ? t : rows[i].what, 0x303040), ink(306 - words_wide(m), 38 + i * 15, m, 0x303040);
    }
    box(78, 116, 228, 1, 0x303040, 256);
    ink(78, 122, "To pay, by Friday", 0x303040), text_money(t, total), ink_big(306 - 2 * words_wide(t), 119, t, 0xc02030);
    text_n(t, "Times somebody picked up the phone: ", ui.calls, ""), ink(78, 148, t, 0x606070);
    put_text(t, 20, "Your worst ever: ", 0), text_money(t + slen(t), (int)prefs.worst), ink(78, 162, t, 0x606070);
    ink_mid(192, 184, total > 300 ? "DAD HAS SEEN THIS. DAD IS SITTING DOWN." : total > 100 ? "DAD HAS SEEN THIS." : "Hide this before Dad gets home.", 0xc02030);
    knob(152, 206, 80, "Ring again", false);
}
static void game_draw(void)
{
    clip(0, 0, SW, SH);
    if (ui.screen == U_WEB) web_draw();
    else if (ui.screen == U_BILL) bill_draw();
    else desk_draw();
}

/* ---- what happens ---- */
static void hang_up(void)
{
    ui.bill_min = line_minutes(), ui.bill_p = line_pence() + 12;
    if ((uint32_t)ui.bill_p > prefs.worst) prefs.worst = (uint32_t)ui.bill_p;
    prefs.engaged = ln.engaged, prefs.asked = 0, ln.asked = 0;
    ui.screen = U_BILL, ui.adv = 0, ui.file = 0, tune(false), keep();
}
static bool same_word(const char *in, const char *word)         /* is it in there, big letters or small */
{
    bool inside = false;                                /* of another word */
    for (; *in; in++) {
        int k = 0;
        while (word[k] && (in[k] | 32) == word[k]) k++;
        if (!inside && !word[k] && (k > 2 || (in[k] | 32) < 'a' || (in[k] | 32) > 'z')) return true;
        inside = (*in | 32) >= 'a' && (*in | 32) <= 'z';
    }
    return false;
}
static void scroll_by(int n)
{
    int most = ui.tall - (FOOT - TOP);
    ui.scroll += n;
    if (ui.scroll > most) ui.scroll = most;
    if (ui.scroll < 0 || ui.page == PG_CHAT) ui.scroll = 0;
}
static void submit(void)
{
    if (!ui.field[0]) return;
    if (ui.page == PG_GUESTS) {
        if (prefs.nguests == GUESTS)
            for (int i = 0; i < GUESTS - 1; i++) put_text(prefs.guest[i], FIELD, prefs.guest[i + 1], 0);
        else prefs.nguests++;
        put_text(prefs.guest[prefs.nguests - 1], FIELD, ui.field, 0);
        say("Edwin has read it, and sat on it"), play_sound(SO_MEOW), page_lay(), ui.got = ui.all, keep();
    } else if (ui.page == PG_GLADYS) {
        const char *a = gladys_else[toss((int)(sizeof gladys_else / sizeof *gladys_else))];
        for (int i = (int)(sizeof gladys_knows / sizeof *gladys_knows) - 1; i >= 0; i--)
            if (same_word(ui.field, gladys_knows[i].word)) a = gladys_knows[i].answer;
        put_text(ui.answer, sizeof ui.answer, a, 0), page_lay();
        ui.got = 700, ui.stall = 100, scroll_by(110), say("Gladys is walking to the shed...");
    } else if (ui.page == PG_CHAT) {
        chat_put(4, ui.field), ui.chat_back = 80 + toss(80), ui.chat_from = -1;
        for (int i = 0; i < (int)(sizeof chat_knows / sizeof *chat_knows); i++)
            if (same_word(ui.field, chat_knows[i].word)) ui.chat_from = i;
    }
    ui.field[0] = 0, ui.typed = 0;
}
static bool has_field(void) { return ui.screen == U_WEB && !ln.mum && !ui.adv && !ui.file && (ui.page == PG_GUESTS || ui.page == PG_GLADYS || ui.page == PG_CHAT); }
static void advert_close(void)
{
    ui.adv = 0, play_sound(SO_CLICK);
    if (ui.adv_n && toss(3)) ui.adv_n--, advert();      /* they breed */
}
static void connect(void)
{
    if (ln.state) { line_sound(0), ln.log_n = 0, line_to(L_IDLE); return; }
    ln.speed = prefs.speed, ln.engaged = prefs.engaged, line_dial();
}
static void game_key(int ch)                            /* as typed: letters, 8, 13, 27, 28..31 the arrows */
{
    if (ui.screen == U_BILL) { if (ch == 13 || ch == ' ' || ch == 27) ui.screen = U_DESK, ln.log_n = 0, ln.dropped = 0; return; }
    if (ui.screen == U_DESK) {
        if ((ch == 13 || ch == ' ') && !ln.state) connect();
        else if (ch == 27 && ln.state) connect();
        else if ((ch == 28 || ch == 29) && !ln.state) prefs.speed = (uint8_t)((prefs.speed + (ch == 28 ? 3 : 1)) % 4), play_sound(SO_CLICK);
        return;
    }
    if (ln.mum) { if (ch == 13 || ch == ' ') mum_plead(); return; }
    if (ui.adv) { if (ch == 13 || ch == 27) advert_close(); return; }
    if (ch == 27) { ui.got = ui.all, ui.file = 0; return; }
    if (ch == 30 || ch == 31) { scroll_by(ch == 30 ? -26 : 26); return; }
    if (has_field()) {
        if (ch == 13) submit();
        else if (ch == 8) { if (ui.typed) ui.field[--ui.typed] = 0; }
        else if (ch >= 32 && ch < 127 && ui.typed < FIELD - 1 && words_wide(ui.field) < 232) ui.field[ui.typed++] = (char)ch, ui.field[ui.typed] = 0, play_sound(SO_KEY);
    } else if (ch == ' ') {
        scroll_by(150);
    } else if (ch == 8 && ui.back_n) {
        page_open(ui.back[--ui.back_n], false);
    }
}
static void game_click(int x, int y)
{
    ui.press_x = x, ui.press_y = y;
    if (ui.screen == U_BILL) { if (hit(x, y, 152, 206, 80, 17)) game_key(13); return; }
    if (ui.screen == U_DESK) {
        if (hit(x, y, 238, 194, 96, 17)) play_sound(SO_CLICK), connect();
        for (int i = 0; i < SPEEDS; i++)
            if (!ln.state && hit(x, y, 204 + i * 42, 91, 40, 16)) prefs.speed = (uint8_t)i, play_sound(SO_CLICK), keep();
        return;
    }
    if (ln.mum) {
        if (hit(x, y, 108, 148, 132, 17)) { if (mum_plead()) say("She said yes. Quick!"); }
        else if (hit(x, y, 248, 148, 96, 17)) line_drop();
        return;
    }
    if (ui.adv) {
        if (hit(x, y, ui.adv_x + 74, ui.adv_y + 53, 48, 17)) ui.adv = 0, page_open(PG_FILES, true);     /* well, you did click OK */
        else if (hit(x, y, ui.adv_x + 179, ui.adv_y + 1, 16, 16)) advert_close();
        return;
    }
    if (ui.file) { if (hit(x, y, 158, 148, 60, 17)) ui.file = 0, play_sound(SO_CLICK); return; }
    if (y < 20) {
        play_sound(SO_CLICK);
        if (x < 43 && ui.back_n) page_open(ui.back[--ui.back_n], false);
        else if (x >= 45 && x < 91) page_open(PG_HOME, true);
        else if (x >= 93 && x < 149) page_open(ui.page, false);
        else if (x >= 151 && x < 193) ui.got = ui.all;
        else if (x >= 195 && x < 259) line_sound(SO_DROP), line_to(L_IDLE), hang_up();
        else if (x >= 264 && x < 340 && ui.post) page_open(PG_POST, true);
        return;
    }
    if (y < TOP || y >= FOOT) return;
    if (x >= PAGE_W) { scroll_by(y - TOP < ui.scroll * (FOOT - TOP) / ui.tall ? -140 : 140); return; }
    if (ui.page == PG_CHAT) { if (hit(x, y, 306, FOOT - 20, 60, 17)) submit(); return; }
    for (int i = 0; i < ui.rows; i++) {
        const struct row *r = &ui.row[i];
        int ry = TOP + r->y - ui.scroll;
        if (ui.got <= r->from || y < ry || y >= ry + r->h) continue;
        if (r->kind == '>' || r->kind == '*') play_sound(SO_CLICK), page_open(r->arg, true);
        else if (r->kind == '~') play_sound(SO_CLICK), ui.file = (uint8_t)(r->arg + 1), ui.file_got = 0;
        else if (r->kind == '?' && x >= 286) submit();
        else if (r->kind == '@' && r->arg == PIC_EDWIN) play_sound(SO_MEOW), say("He has seen you");
        return;
    }
}
static void game_release(void) { ui.press_x = ui.press_y = -1; }
static void game_step(void)
{
    ui.t++, toss(2);
    bool was = ln.state == L_ON;
    if (line_step()) {
        ui.screen = U_WEB, ui.back_n = 0, ui.calls = 0, ui.post = 1, ui.page = PG_HOME, ui.adv = 0;
        page_open(PG_HOME, false), play_sound(SO_POST), say("You have post!"), keep();
    }
    if (ln.state) prefs.engaged = ln.engaged;
    if (ln.mum && ln.mum_left == 900) ui.calls++;
    if (was && ln.state != L_ON && ui.screen == U_WEB) { hang_up(); return; }
    if (ui.screen != U_WEB || ln.mum) return;
    if (ui.note_t) ui.note_t--;
    if (ui.file) {                                      /* quick to begin with, and then... */
        int pc = ui.file_got / 100;
        if (ui.t % 90 == 0) ui.file_left = toss(8);
        if (toss(3) == 0) ui.file_got += pc < 60 ? 22 : pc < 90 ? 12 : pc < 99 ? 5 : 0;
        if (pc >= 99 && ln.mum_in > 240) ln.mum_in = 240;       /* of course she does */
        return;
    }
    if (ui.page == PG_CHAT) {
        if (ui.chat_back && --ui.chat_back == 0)
            chat_put(toss(4), ui.chat_from >= 0 ? chat_knows[ui.chat_from].back : chat_back[toss((int)(sizeof chat_back / sizeof *chat_back))]), play_sound(SO_BOING);
        else if (!ui.chat_back && --ui.chat_in <= 0) {
            ui.chat_in = 160 + toss(260);
            if (toss(9) == 0) chat_put(5, "* A cat has walked across the keyboard: jjjjjkkl;;;"), play_sound(SO_MEOW);
            else chat_put(toss(4), chat_idle[toss((int)(sizeof chat_idle / sizeof *chat_idle))]), play_sound(SO_BOING);
        }
        return;
    }
    if (ui.stall) { ui.stall--; return; }
    if (loading()) {
        ui.got += speeds[ln.speed].bytes / 60 + (toss(4) == 0);
        if (toss(420) == 0) ui.stall = 40 + toss(120);
        if (ui.got >= ui.all) {
            ui.got = ui.all;
            if (!ui.adv && ui.back_n && toss(3) == 0) ui.adv_n = 3, advert();
        }
        if (pages[ui.page].tune && ui.got > ui.all / 3) tune(true);
    }
}
static void game_first(void)
{
    if (prefs.magic != ET_MAGIC || prefs.speed >= SPEEDS || prefs.nguests > GUESTS) {
        memset(&prefs, 0, sizeof prefs);
        prefs.magic = ET_MAGIC, prefs.speed = 3, prefs.visitors = 41;
    }
    for (int i = 0; i < GUESTS; i++) prefs.guest[i][FIELD - 1] = 0;
    ui.press_x = ui.press_y = -1;
}
