#pragma once
/*
 * Engaged Tone (original): the browser, the chat room and the bill, as rules:
 * what a page is made of and when it comes down the wire, what a click or a
 * key does. pages.h has the words, look.h draws it all. The browser is a
 * picture of 768 x 480; the program says how wide its letters are.
 */
#include "apps/engaged/art.gen.h"
#include "apps/common/small.h"
#include "apps/engaged/line.h"
#include "apps/engaged/pages.h"

static void play_music(int on);
static void keep(void);
enum { T_PAGE, T_HEAD, T_UI, T_STYLES };                /* a page's words, its headings, and everything round it */
static int letter_wide(int style, int ch);
enum { U_DIAL, U_WEB, U_BILL };
enum { WEB_W = 768, WEB_H = 480, TOP = 78, FOOT = 458, PAGE_W = WEB_W - 16, LEAD = 19 };
enum { ET_MAGIC = 0x45543031, NLINES = 90, FIELD = 46, GUESTS = 5, CHATS = 17, NAME = 24, REDIAL = 240 };
static struct {
    uint32_t magic, visitors, worst; uint8_t speed, engaged, no_music, no_sound, asked, nguests; char guest[GUESTS][FIELD];
    char number[NUMBER], name[NAME]; uint8_t isp, stars, no_redial;                     /* 1.1; stars: how long the password is. Not what it is */
} prefs;
struct row { char kind; uint8_t arg; const char *s; int y, h, from, cost; };     /* it comes after `from` bytes and takes `cost` */
static struct {
    uint8_t screen, page, back_n, adv, adv_n, file, tune, post;
    uint8_t back[16];
    uint32_t t;
    int redial, got, all, stall, scroll, tall, rows, file_got, file_left, note_t, bill_min, bill_p, press_x, press_y, typed, chat_n, chat_in, chat_back, chat_from, calls_web, adv_x, adv_y, calls;
    char field[FIELD], note[48], chat[CHATS][64], answer[150];
    uint8_t chat_by[CHATS];
    struct row row[NLINES];
} ui;

static int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }
static int wide(int style, const char *s) { int w = 0; for (; *s; s++) w += letter_wide(style, *s); return w; }
/* How much of s goes on a line no wider than w. */
static int fits(const char *s, int w)
{
    int n = 0, all = 0, at = 0;
    for (; s[n]; n++) {
        if (s[n] == ' ') at = n;
        all += letter_wide(T_PAGE, s[n]);
        if (all > w) return at ? at : n ? n : 1;
    }
    return n;
}
static int lines_of(const char *s, int w)
{
    int k = 0;
    for (; *s; k++) {
        s += fits(s, w);
        while (*s == ' ') s++;
    }
    return k;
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
    int y = 12, at = 700;                                /* and a while for nothing at all */
    ui.rows = 0;
    while (*s && ui.rows < NLINES) {
        char t[260];
        struct row *r = &ui.row[ui.rows++];
        const char *next = line_of(s, t, sizeof t), *u = t + 1;
        *r = (struct row){ .kind = *s, .y = y, .h = LEAD, .from = at, .cost = 260 };
        if (*s == '@' || *s == '>' || *s == '*' || *s == '~') r->arg = (uint8_t)num(&u);
        r->s = s + (u - t);
        switch (*s) {
        case '@': r->h = shown(r->arg).h * 2 + 8, r->cost = r->arg == PIC_GERBILS ? 1800 : shown(r->arg).w * shown(r->arg).h; break;
        case '#': r->h = 44; break;
        case '^': r->h = 38, r->cost = 1500; break;
        case '-': r->h = 14; break;
        case '?': r->h = 32; break;
        case '%': r->h = ui.answer[0] ? lines_of(ui.answer, 620) * LEAD + 12 : 0; break;
        case '&': r->h = (prefs.nguests + 2) * LEAD + 6; break;
        case '$': r->h = 34, r->cost = 900; break;
        case ' ': r->h = lines_of(t + 1, PAGE_W - 48) * LEAD + 8, r->cost = 500; break;
        default: r->h = 23; break;
        }
        y += r->h, at += r->cost, s = next;
    }
    ui.tall = y + 14, ui.all = at;
}
static void say(const char *a) { put_text(ui.note, 48, a, 0), ui.note_t = 260; }
static void chat_put(int by, const char *s)
{
    if (ui.chat_n == CHATS) {
        for (int i = 0; i < CHATS - 1; i++) put_text(ui.chat[i], 64, ui.chat[i + 1], 0), ui.chat_by[i] = ui.chat_by[i + 1];
        ui.chat_n = CHATS - 1;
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
static void advert(void) { ui.adv = (uint8_t)(1 + toss(ADVERTS)), ui.adv_x = 40 + toss(330), ui.adv_y = 100 + toss(180), play_sound(SO_DING); }

static bool loading(void) { return ui.got < ui.all && ui.page != PG_CHAT; }
/* ---- what happens ---- */
static void hang_up(void)
{
    ui.bill_min = line_minutes(), ui.bill_p = line_pence() + 12;
    if ((uint32_t)ui.bill_p > prefs.worst) prefs.worst = (uint32_t)ui.bill_p;
    prefs.engaged = ln.engaged, prefs.asked = 0, ln.asked = 0;
    ui.redial = 0, ui.screen = U_BILL, ui.adv = 0, ui.file = 0, tune(false), keep();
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
        ui.got = 700, ui.stall = 100, scroll_by(180), say("Gladys is walking to the shed...");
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
static void connect(void)                               /* the one button: rings, gives up, or puts the phone down */
{
    if (ln.state == L_ON) { line_sound(SO_DROP), line_to(L_IDLE), hang_up(); return; }
    if (ln.state || ui.redial) { line_sound(0), ln.log_n = 0, ui.redial = 0, line_to(L_IDLE); return; }
    put_text(ln.number, NUMBER, prefs.number, 0);
    if (line_digit(0) < 0) { ln.log_n = 0, log_line("There is no number to dial", 0), play_sound(SO_DING); return; }
    ln.speed = prefs.speed, ln.isp = prefs.isp, ln.engaged = prefs.engaged, line_dial();
}
static void browse(void)
{
    if (ln.state != L_ON || ui.screen != U_DIAL) return;
    ui.screen = U_WEB;
    if (!ui.calls_web) ui.calls_web = 1, ui.back_n = 0, ui.page = PG_HOME, page_open(PG_HOME, false);
}
static void dialler(void) { if (ui.screen != U_DIAL) ui.screen = U_DIAL, tune(false), ui.adv = 0, ui.file = 0; }
static void game_key(int ch)                            /* as typed: letters, 8, 13, 27, 28..31 the arrows */
{
    if (ui.screen == U_BILL) { if (ch == 13 || ch == ' ' || ch == 27) ui.screen = U_DIAL, ln.log_n = 0, ln.dropped = 0; return; }
    if (ln.mum) { if (ch == 13 || ch == ' ') mum_plead(); return; }
    if (ui.screen == U_DIAL) {
        if (ch == 13) { if (ln.state == L_ON) browse(); else if (!ln.state) connect(); }
        else if (ch == 27 && ln.state != L_ON && (ln.state || ui.redial)) connect();
        return;
    }
    if (ui.adv) { if (ch == 13 || ch == 27) advert_close(); return; }
    if (ch == 27) { ui.got = ui.all, ui.file = 0; return; }
    if (ch == 30 || ch == 31) { scroll_by(ch == 30 ? -48 : 48); return; }
    if (has_field()) {
        if (ch == 13) submit();
        else if (ch == 8) { if (ui.typed) ui.field[--ui.typed] = 0; }
        else if (ch >= 32 && ch < 127 && ui.typed < FIELD - 1 && wide(T_PAGE, ui.field) < 420) ui.field[ui.typed++] = (char)ch, ui.field[ui.typed] = 0, play_sound(SO_KEY);
    } else if (ch == ' ') {
        scroll_by(320);
    } else if (ch == 8 && ui.back_n) {
        page_open(ui.back[--ui.back_n], false);
    }
}
enum { TB_BACK, TB_HOME, TB_RELOAD, TB_STOP, TB_POST, TB_PPP, TB_HANG, TOOLS };
static int tool_x(int k) { return 6 + k * 62 + (k > TB_STOP) * 12; }
static int tool_at(int x)
{
    for (int k = 0; k < TOOLS; k++)
        if (x >= tool_x(k) && x < tool_x(k) + 60) return k;
    return -1;
}
static void game_click(int x, int y)
{
    ui.press_x = x, ui.press_y = y;
    if (ui.screen != U_WEB) return;                     /* those two have the system's buttons */
    if (ln.mum) {
        if (hit(x, y, 296, 268, 180, 24)) { if (mum_plead()) say("She said yes. Quick!"); }
        else if (hit(x, y, 490, 268, 130, 24)) line_drop();
        return;
    }
    if (ui.adv) {
        if (hit(x, y, ui.adv_x + 125, ui.adv_y + 100, 80, 24)) ui.adv = 0, page_open(PG_FILES, true);   /* well, you did click OK */
        else if (hit(x, y, ui.adv_x + 2, ui.adv_y + 1, 22, 20)) advert_close();
        return;
    }
    if (ui.file) { if (hit(x, y, 334, 300, 100, 24)) ui.file = 0, play_sound(SO_CLICK); return; }
    if (y < 48) {
        int k = tool_at(x);
        if (k >= 0) play_sound(SO_CLICK);
        if (k == TB_BACK && ui.back_n) page_open(ui.back[--ui.back_n], false);
        else if (k == TB_HOME) page_open(PG_HOME, true);
        else if (k == TB_RELOAD) page_open(ui.page, false);
        else if (k == TB_STOP) ui.got = ui.all;
        else if (k == TB_POST) page_open(PG_POST, true);
        else if (k == TB_PPP) dialler();
        else if (k == TB_HANG) connect();
        return;
    }
    if (y < TOP || y >= FOOT) return;
    if (x >= PAGE_W) { scroll_by(y - TOP < ui.scroll * (FOOT - TOP) / ui.tall ? -300 : 300); return; }
    if (ui.page == PG_CHAT) { if (hit(x, y, 640, FOOT - 32, 100, 24)) submit(); return; }
    for (int i = 0; i < ui.rows; i++) {
        const struct row *r = &ui.row[i];
        int ry = TOP + r->y - ui.scroll;
        if (ui.got <= r->from || y < ry || y >= ry + r->h) continue;
        if (r->kind == '>' || r->kind == '*') play_sound(SO_CLICK), page_open(r->arg, true);
        else if (r->kind == '~') play_sound(SO_CLICK), ui.file = (uint8_t)(r->arg + 1), ui.file_got = 0;
        else if (r->kind == '?' && x >= 540) submit();
        else if (r->kind == '@' && r->arg == PIC_EDWIN) play_sound(SO_MEOW), say("He has seen you");
        return;
    }
}
static void game_release(void) { ui.press_x = ui.press_y = -1; }
static void game_step(void)
{
    ui.t++, toss(2);
    bool was = ln.state == L_ON, busy = ln.state == L_BUSY;
    if (ui.redial && --ui.redial == 0) connect();
    if (line_step()) {
        ui.calls = 0, ui.calls_web = 0, ui.post = 1, ui.adv = 0;
        play_sound(SO_POST), say("You have post!"), keep();
    }
    if (ln.state) prefs.engaged = ln.engaged;
    if (busy && !ln.state && !prefs.no_redial) ui.redial = REDIAL;
    if (ln.mum && ln.mum_left == 900) ui.calls++;
    if (was && ln.state != L_ON && ui.screen != U_BILL) { hang_up(); return; }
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
    if (!prefs.number[0]) put_text(prefs.number, NUMBER, number_first, 0), put_text(prefs.name, NAME, "edwin", 0), prefs.stars = 8;
    prefs.number[NUMBER - 1] = prefs.name[NAME - 1] = 0;
    if (prefs.isp >= ISPS) prefs.isp = 0;
    if (prefs.stars > 16) prefs.stars = 8;
    for (int i = 0; i < GUESTS; i++) prefs.guest[i][FIELD - 1] = 0;
    ui.press_x = ui.press_y = -1;
}
