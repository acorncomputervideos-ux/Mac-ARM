#include "apps/common/owner.gen.h"
#pragma once
/*
 * The screens of Dunfermline Manager and what their buttons do
 * (docs/DUNFERMLINE.md). Nothing here is the Toolbox's, so that
 * tests/host/dunfermline_look.c can press everything on a PC. Text comes in
 * at the pointer: each thing that can be clicked is listed as it is drawn.
 */
#include "apps/dunfermline/paint.h"
#include "apps/dunfermline/scene.h"
#include "apps/dunfermline/talk.h"
#include "apps/dunfermline/pitch.h"
#include "apps/dunfermline/style.h"

enum { S_NEWS, S_TEAM, S_SQUAD, S_TRAIN, S_GAMES, S_TABLES, S_CUPS, S_STATS, S_MARKET, S_STAFF, S_MONEY, S_GROUND, S_CLUB, S_BOSS, S_OFFICE, NAVS, S_MAN = NAVS, S_LIVE, S_AFTER, S_TITLE, S_NEW, SCREENS };
static const char *const nav_name[NAVS] = { "News", "Team", "Squad", "Training", "Games", "Tables", "Cups", "Statistics", "Market", "Staff", "Money", "Ground", "Clubs", "Manager", "Office" };
enum { I_NONE, I_NAV, I_GO, I_MAN, I_CLUB, I_SCROLL, I_TAB, I_SORT, I_DIV, I_COMP, I_ROUND, I_DAY, I_STORY, I_ANSWER, I_SPOT, I_PICKMAN, I_SET, I_TRAIN, I_EFFORT, I_SKILL, I_FILTER, I_JOB, I_HIRE, I_SEND, I_TICKET, I_BANK, I_BUILD, I_BETTER,
       I_APPLY, I_RESIGN, I_DOMAN, I_DEAL, I_BACK, I_KICK, I_SPEED, I_SHOW, I_PANEL, I_LIVESET, I_LIVEMAN, I_SUB, I_NEWGAME, I_OPEN, I_CHOOSE, I_BEGIN, I_NAME, I_PANELBACK, I_SKIP, I_TALK, I_CAMERA, I_FRIENDLY, I_HOLIDAY, I_PLAN, I_SCEN };
enum { BX = 84, BY = 23, BW = 389, BH = 281 };
enum { DEAL_NONE, DEAL_FEE, DEAL_TERMS, DEAL_ASK, DEAL_SAID, DEAL_RESIGN, DEAL_WORD };
static struct {
    int screen, tab, top, sort, frame;
    int back[8], back_arg[8], nback;
    int man, club, div, comp, round, day, story, job;
    int spot;                           /* chosen on the Team page: 0-15 a place, 100 + a man; -1: none */
    int f_role, f_age, f_price, f_good, f_where;       /* what the Market shows */
    int deal, deal_man, deal_years, deal_tries, deal_ask; int32_t deal_v, deal_fee, deal_want; char said[160];
    int speed, view, panel, off, on;    /* the match: speed 1-3; view: what is in the middle; panel: 1 the dugout, 2 half-time */
    bool whole, no_replay; int part;    /* all of the pitch rather than near the ball; part: of 256, how far between two steps we are */
    char hint[90]; int hint_for;
    char first[20], last[20]; int field, begin_div, begin_club, begin_scen;
    bool changed, want_open;            /* for the program: something is not saved; Open was pressed */
    bool going;                         /* a game has begun */
} see = { .screen = S_TITLE, .spot = -1, .speed = 1, .first = "Alex", .last = "Marshall", .begin_div = S1, .off = -1, .on = -1 };
static uint16_t found[400];
static int nfound;

/* ---- the match as it is watched ---- */
static struct play live;
static int seen_ev, wait_, lead_, shown_h, shown_a, pens_h, pens_a, flash_at, nlines, big_for;
static bool playing, kicked, over, paused;
static struct { char s[110]; uint8_t min, colour; } lines[60];
static struct { uint16_t man; uint8_t side, min, pen; } scorers[40];
static int nscorers;
static char bar_[180];                  /* what is being said, and by whose colours; side 2: nobody's */
static int bar_side, bar_flash, talk_due, kick_next, ntrend;       /* talk_due: 1 half-time has come, 2 they are in the dressing room; kick_next: who kicks off when the goal has been seen, + 1 */
static int8_t trend[130];                /* minute by minute, who was on top */
enum { M_PITCH, M_WORDS, M_MARKS, M_NUMBERS, M_SCORES, MIDDLES };

static void hint(const char *s) { ksnprintf(see.hint, sizeof see.hint, "%s", s), see.hint_for = 60; }
static void show(int screen)
{
    if (see.screen < S_LIVE && see.screen != screen) {
        if (see.nback == 8)
            memmove(see.back, see.back + 1, 7 * sizeof *see.back), memmove(see.back_arg, see.back_arg + 1, 7 * sizeof *see.back_arg), see.nback--;
        see.back[see.nback] = see.screen, see.back_arg[see.nback++] = see.screen == S_MAN ? see.man : see.club;
    }
    see.screen = screen, see.top = see.tab = 0, see.spot = -1, see.sort = 0, see.deal = DEAL_NONE;
}
static void go_back(void)
{
    if (!see.nback)
        return;
    int s = see.back[--see.nback], a = see.back_arg[see.nback];
    see.screen = s, see.top = 0, see.tab = 0, see.deal = DEAL_NONE;
    if (s == S_MAN)
        see.man = a;
    else
        see.club = a;
}
static void show_man(int i) { if (i < MEN && W.man[i].last) show(S_MAN), see.man = i; }
static void show_club(int c) { if (c < CLUBS) show(S_CLUB), see.club = c; }

/* ---- the bits every page has ---- */
static void head_(int x, int y, int w, const char *s)
{
    for (int i = 0; i < 2 * w; i += 4) {        /* bright where it is read, and away to nothing much */
        uint32_t v = mix(0x35508c, 0x1a2747, (unsigned)(i * 128 / w));
        fade(2 * x + i, 2 * y, MIN(4, 2 * w - i), 24, mix(v, 0xffffff, 22), v), fade(2 * x + i, 2 * y, MIN(4, 2 * w - i), 1, mix(v, 0xffffff, 90), mix(v, 0xffffff, 90));
    }
    fill(2 * x, 2 * y + 23, 2 * w, 1, INK), fade(2 * x, 2 * y, 5, 23, 0xffe63c, 0xc89010);
    shadowed(x + 6, y + 2, s, WHITE);
}
static void panel_(int x, int y, int w, int h, const char *s)
{
    box(x, y, w, h, NAVY), fade(2 * x - 1, 2 * y - 1, 2 * w + 2, 1, 0x4c6498, 0x4c6498), fade(2 * x - 1, 2 * y - 1, 1, 2 * h + 2, 0x4c6498, 0x2c3c60), fade(2 * x - 1, 2 * (y + h), 2 * w + 2, 1, 0x05070c, 0x05070c), fade(2 * (x + w), 2 * y - 1, 1, 2 * h + 2, 0x05070c, 0x05070c);
    if (s)
        head_(x, y, w, s);
}
static void strip(int x, int y, int w, int i, bool lit)
{
    box(x, y, w, 10, i & 1 ? NAVY2 : NAVY);
    if (lit)
        fade(2 * x, 2 * y, 2 * w, 20, 0x3459a4, 0x274280), fade(2 * x, 2 * y, 2 * w, 1, 0x6c90d8, 0x6c90d8);
}
static bool over_row(int id, int arg) { return over_id == id && over_arg == arg; }
static void scroller(int x, int y, int total, int shown)        /* up and down, if there is more */
{
    see.top = lim(see.top, 0, MAX(total - shown, 0));
    if (total <= shown)
        return;
    push(I_SCROLL, -shown + 1, x, y, 15, 10, "^", see.top ? PLAIN : FAINT);
    push(I_SCROLL, shown - 1, x + 16, y, 15, 10, "_", see.top < total - shown ? PLAIN : FAINT);
}
static void tabs(int x, int y, int n, const char *const *s, int w)
{
    for (int i = 0; i < n; i++)
        push(I_TAB, i, x + i * (w + 2), y, w, 13, s[i], see.tab == i ? LIT : PLAIN);
}
static void arrows(int id, int x, int y, int w, const char *s)
{
    push(id, -1, x, y, 14, 13, "<", PLAIN), push(id, 1, x + w - 14, y, 14, 13, ">", PLAIN);
    slab(x + 15, y, w - 30, 13, NAVY2, true);
    centre(x + w / 2, y + 3, s, GOLD);
}
static const char *places(const struct man *m)  /* "DR DC" */
{
    static char t[32];
    int k = 0;
    int best = f_main(m);
    k = ksnprintf(t, sizeof t, "%s", f_role[best]);
    for (int r = 0; r < ROLES; r++)
        if (r != best && m->pos >> r & 1 && k < 24)
            k += ksnprintf(t + k, sizeof t - (size_t)k, " %s", f_role[r]);
    return t;
}
static const char *how_good(int i)      /* a number, or about */
{
    static char t4[4][12];
    static int at;
    char *t = t4[at++ & 3];
    int g = f_good(&W.man[i]);
    if (f_known(i))
        ksnprintf(t, 12, "%d", g);
    else
        ksnprintf(t, 12, "%d+?", g / 10 * 10);
    return t;
}
static int guess(int i) { int g = f_good(&W.man[i]); return f_known(i) ? g : g / 10 * 10; }
static const char *state_of(const struct man *m, int *c)        /* hurt, banned, and so on; "" if none */
{
    static char t4[4][12];
    static int at;
    char *t = t4[at++ & 3];
    *c = RED, t[0] = 0;
    if (m->hurt)
        ksnprintf(t, 12, "Inj %dw", (m->hurt + 1) / 2);
    else if (m->ban)
        ksnprintf(t, 12, "Ban %d", m->ban);
    else if (m->flags & T_UNHAPPY)
        ksnprintf(t, 12, "Unhappy"), *c = ORANGE;
    else if (m->lender != FREE)
        ksnprintf(t, 12, "Loan"), *c = SKY;
    else if (m->flags & T_LISTED)
        ksnprintf(t, 12, "Listed"), *c = GOLD;
    else if (m->flags & T_LOANS)
        ksnprintf(t, 12, "For loan"), *c = GOLD;
    return t;
}
static void stars(int x, int y, int v, int most)
{
    for (int i = 0; i < 5; i++) {
        bool on = v * 10 >= most * (2 * i + 1);
        disc(2 * x + 14 * i + 5, 2 * y + 5, 5, 0x05070c), disc(2 * x + 14 * i + 5, 2 * y + 5, 4, on ? pal_[GOLD] : 0x2a3a58);
    }
}
static void form_(int x, int y, const uint8_t *f)
{
    for (int i = 0; i < 6; i++) {
        int r = f[i];
        if (!r)
            continue;
        box(x + i * 8, y, 7, 7, r == 3 ? GREEN2 : r == 2 ? GREY1 : RED2);
        glyphs(2 * (x + i * 8) + 7 - broad(r == 3 ? "W" : r == 2 ? "D" : "L", 0) / 2, 2 * y + 13, r == 3 ? "W" : r == 2 ? "D" : "L", pal_[WHITE], 0, 0);
    }
}
static int next_game(void) { return W.me == FREE ? -1 : f_next_game(W.me, W.slot); }
static int unread(void)
{
    int n = 0;
    for (int k = 0; k < NEWS_; k++)
        if (f_news_at(k) && !(f_news_at(k)->flags & 1))
            n++;
    return n;
}
static void page_name(char *t, int n)
{
    const char *who = W.me != FREE ? clubname(W.me) : user();
    if (see.screen == S_MAN)
        ksnprintf(t, (size_t)n, "%s", mname(see.man));
    else if (see.screen == S_CLUB)
        ksnprintf(t, (size_t)n, "%s", clubname(lim(see.club, 0, CLUBS - 1)));
    else if (see.screen == S_TABLES || see.screen == S_STATS)
        ksnprintf(t, (size_t)n, "%s", f_div[see.div % DIVS]);
    else if (see.screen == S_CUPS)
        ksnprintf(t, (size_t)n, "%s", f_comp[lim(see.comp, C_FA, C_CWC)]);
    else if (see.screen == S_MARKET)
        ksnprintf(t, (size_t)n, "Transfer market");
    else if (see.screen == S_BOSS || see.screen == S_OFFICE)
        ksnprintf(t, (size_t)n, "%s", user());
    else
        ksnprintf(t, (size_t)n, "%s", who);
}
static const uint8_t nav_order[NAVS] = { S_NEWS, S_OFFICE, S_BOSS, S_TEAM, S_SQUAD, S_TRAIN, S_GAMES, S_TABLES, S_CUPS, S_STATS, S_CLUB, S_MARKET, S_STAFF, S_MONEY, S_GROUND };
static int nav_next(int from, int by)           /* the page below that one, or above it */
{
    for (int i = 0; i < NAVS; i++)
        if (nav_order[i] == from)
            return nav_order[(i + by + NAVS) % NAVS];
    return S_NEWS;
}
static void cell(int x, int w, const char *what, const char *s, int c)  /* in the bar along the top: a small thing to know */
{
    plate(2 * x, 6, 2 * w, 32, 0x0c1220, true);
    text(x + 5, 3, what, GREY2), text_in(x + 5, 11, w - 8, s, c);
}
static void frame_all(void)             /* the bar along the top, in somebody's colours, and the pages down the side */
{
    static const uint8_t scene_of[NAVS + 1] = { B_BALL, B_NIGHT, B_PEGS, B_BALL, B_NIGHT, B_CROWD, B_NIGHT, B_CROWD, B_PEGS, B_NIGHT, B_CROWD, B_NIGHT, B_CROWD, B_NIGHT, B_PEGS, B_PEGS };
    int own = W.me != FREE ? W.me : FREE, whose = see.screen == S_CLUB ? lim(see.club, 0, CLUBS - 1) : see.screen == S_MAN ? W.man[lim(see.man, 0, MEN - 1)].club : own;
    char s[80];
    backdrop(scene_of[lim(see.screen, 0, NAVS)], whose < CLUBS ? whose : FREE);
    /* the bar: a shirt, whose page it is and which, then the day, the bank, and on */
    struct kit k = whose < CLUBS ? kit_of(whose) : (struct kit){ 0, 3, 4, 4, 0 };
    uint32_t base = pal_[kit(k.c1, 1)], edge = pal_[kit(k.c2, 1)];
    fade(0, 0, PW, 22, mix(base, 0xffffff, 34), mix(base, 0xffffff, 12)), fade(0, 22, PW, 18, base, mix(base, 0, 60)), fade(0, 40, PW, 4, edge, mix(edge, 0, 70)), fill(0, 44, PW, 2, INK);
    for (int j = 0; j < 40; j++)        /* and a slash of the other colour behind the shirt */
        fade(24 - j / 2 + 20, j, 22, 1, edge, edge), fade(24 - j / 2 + 48, j, 6, 1, edge, edge);
    shirt(5, 2, k);
    int ink = over_kit(k.c1);
    page_name(s, sizeof s);
    glyphs(80 + 2, 24, s, ink == INK ? 0xffffff : 0, 1, 0), glyphs(80, 22, s, pal_[ink], 1, 0);
    int div = whose < BRITISH ? W.club[whose].div : DIVS;
    if (see.screen == S_MAN)
        ksnprintf(s, sizeof s, "%s", whose < CLUBS ? clubname(whose) : "Without a club");
    else if (div < DIVS && f_place(whose))
        ksnprintf(s, sizeof s, "%s  -  %s in the %s", nav_name[lim(see.screen, 0, NAVS - 1)], nth(f_place(whose)), f_div[div]);
    else
        ksnprintf(s, sizeof s, "%s", nav_name[lim(see.screen, 0, NAVS - 1)]);
    text_in(40, 12, W.me != FREE ? 208 : 266, s, ink == INK ? NAVY2 : GREY4);
    cell(312, 73, "Today", date_of(f_today(), true), WHITE);
    if (W.me != FREE)
        cell(252, 58, "In the bank", cash(W.club[W.me].money), W.club[W.me].money < 0 ? RED : GOLD);
    int g = next_game();
    push(I_GO, 0, 388, 3, 85, 16, g >= 0 && W.game[g].slot == W.slot ? "To the match" : "Continue", GO);
    /* the pages, in four lots */
    static const char *const lot[4] = { "YOU", "THE TEAM", "THE SEASON", "THE CLUB" };
    static const uint8_t from[5] = { 0, 3, 6, 11, 15 };
    static const uint32_t of_lot[4] = { 0xc89010, 0x3468c8, 0x289048, 0xa03850 };
    fade(0, 46, 164, PH - 46, 0x131c34, 0x0a1020), fade(164, 46, 2, PH - 46, 0x3c5078, 0x24304c), fill(166, 46, 1, PH - 46, INK);
    int y = 24;
    for (int l = 0; l < 4; l++) {
        text(5, y, lot[l], GREY2), fade(2 * (8 + width(lot[l])), 2 * y + 9, 154 - 2 * (8 + width(lot[l])), 1, 0x3c5078, 0x3c5078);
        y += 9;
        for (int i = from[l]; i < from[l + 1]; i++, y += 16) {
            int p = nav_order[i], u = p == S_NEWS ? unread() : 0;
            bool on = see.screen == p, over = over_id == I_NAV && over_arg == p, in = down_id == I_NAV && down_arg == p;
            uint32_t v = on ? 0xe8c028 : over ? 0x2c4888 : 0x1a2747;
            fade(4, 2 * y, 156, 30, mix(v, 0xffffff, on ? 60 : 12), v), fade(4, 2 * y, 156, 1, mix(v, 0xffffff, on ? 150 : 44), mix(v, 0xffffff, on ? 150 : 44)), fade(4, 2 * y + 29, 156, 1, mix(v, 0, 130), mix(v, 0, 130));
            fade(4, 2 * y, 5, 30, of_lot[l], mix(of_lot[l], 0, 60));
            if (on)
                fade(12, 2 * y + 3, 26, 24, 0x1a2747, 0x1a2747);
            picture_at(14 + in, 2 * y + 5 + in, page_icon[p], 10, !on && !over);
            if (!on)
                glyphs(44 + in + 1, 2 * y + 21 + in, nav_name[p], pal_[INK], 0, 0);
            glyphs(44 + in, 2 * y + 20 + in, nav_name[p], pal_[on ? INK : over ? WHITE : GREY4], 0, 0);
            if (u) {                    /* so many not read */
                ksnprintf(s, sizeof s, "%d", MIN(u, 99));
                int wide_ = broad(s, 0) + 10;
                fade(154 - wide_, 2 * y + 7, wide_, 17, 0xc02c30, 0x8c1a1e), glyphs(159 - wide_, 2 * y + 20, s, 0xffffff, 0, 0);
            }
            button_at(I_NAV, p, 1, y, 80, 16);
        }
        y += 1;
    }
}

/* ---- news ---- */
static bool waits(const struct news *n)         /* its answer is still wanted */
{
    return n->kind == N_BID ? n->man < MEN && f_ask_of(n->man) != 0 : n->kind == N_PRESS ? x_asked(n) : n->kind == N_OFFER && W.offer == n->club;
}
static void draw_news(void)
{
    char h[90], s[600];
    int g = next_game(), y = BY;
    panel_(BX, y, BW, 40, 0);
    if (g >= 0) {
        const struct game *q = &W.game[g];
        int o = q->home == W.me ? q->away : q->home;
        /* the two of them, as on the front of a programme */
        clip(BX, y, BW, 40);
        for (int e = 0; e < 2; e++) {
            struct kit t = kit_of(e ? q->away : q->home);
            uint32_t c = mix(pal_[kit(t.c1, 1)], 0x0a1228, 96), c2 = mix(pal_[kit(t.c2, 1)], 0x0a1228, 60);
            for (int j = 0; j < 80; j++) {
                int len = 330 - j / 2;
                fade(e ? 2 * (BX + BW) - len : 2 * BX, 2 * y + j, len, 1, c, c), fade(e ? 2 * (BX + BW) - len - 10 : 2 * BX + len, 2 * y + j, 6, 1, c2, c2);
            }
        }
        unclip();
        great_shirt(BX + 6, y + 9, kit_of(q->home), 0), great_shirt(BX + BW - 31, y + 9, kit_of(q->away), 0);
        big(BX + 38, y + 12, cl(q->home), WHITE, 2), big(BX + BW - 38 - wide(cl(q->away), 2), y + 12, cl(q->away), WHITE, 2);
        centre(BX + BW / 2, y + 27, date_of(f_slot_day(q->slot), false), GOLD), centre(BX + BW / 2, y + 16, "v", WHITE), width(comp_of(q)) > 62 ? fade(2 * BX + BW - broad(comp_of(q), 0) / 2 - 8, 2 * y + 4, broad(comp_of(q), 0) + 16, 20, 0x0a1228, 0x0a1228) : (void)0, centre(BX + BW / 2, y + 4, comp_of(q), SKY);
        button_at(I_CLUB, o, BX, y, BW, 40);
        int p = W.club[W.me].div < DIVS ? f_place(W.me) : 0, po = o < BRITISH ? f_place(o) : 0;
        if (p)
            shadowed(BX + 38, y + 29, nth(q->home == W.me ? p : po ? po : p), GREY4);
        if (po)
            ksnprintf(s, sizeof s, "%s", nth(q->home == W.me ? po : p)), shadowed(BX + BW - 38 - width(s), y + 29, s, GREY4);
    } else {
        text(BX + 6, y + 8, W.me == FREE ? "You have no club. The Manager page lists those that need one." : "No more games this season.", GREY4);
        text(BX + 6, y + 22, W.me == FREE ? "Continue goes on to the next day; the telephone may ring." : "Continue goes on towards the summer.", GREY2);
    }
    y += 44;
    int n = 0, rows = 11;
    while (n < NEWS_ && f_news_at(n))
        n++;
    see.story = lim(see.story, 0, MAX(n - 1, 0));
    panel_(BX, y, BW, 13 + rows * 10 + 2, "In the papers");
    scroller(BX + BW - 34, y + 1, n, rows);
    for (int r = 0; r < rows && see.top + r < n; r++) {
        int k = see.top + r, yy = y + 13 + r * 10;
        const struct news *q = f_news_at(k);
        f_news(q, h, sizeof h, s, sizeof s);
        strip(BX, yy, BW, r, k == see.story);
        int day = f_slot_day(q->slot);
        text(BX + 5, yy + 1, date_of(day, false) + 4, GREY2);
        if (!(q->flags & 1))
            fade(2 * BX, 2 * yy, 4, 20, 0xe04038, 0xa01c20);
        text_in(BX + 42, yy + 1, BW - 110, h, waits(q) ? GOLD : q->flags & 1 ? GREY3 : WHITE);
        if (waits(q))
            right(BX + BW - 6, yy + 1, "Answer?", GOLD);
        button_at(I_STORY, k, BX, yy, BW, 10);
    }
    y += 13 + rows * 10 + 6;
    int hh = BY + BH - y;
    sheet_of_paper(BX, y, BW, hh);
    const struct news *q = f_news_at(see.story);
    if (!q)
        return;
    /* the evening paper: its name and the day, then a photograph if there is room for one */
    static const uint32_t black = 0x1c1814, grey = 0x5c5244;
    f_news(q, h, sizeof h, s, sizeof s);
    fade(2 * BX + 12, 2 * y + 27, 2 * BW - 28, 2, black, black), fade(2 * BX + 12, 2 * y + 30, 2 * BW - 28, 1, black, black);
    glyphs(PW / 2 + 83 - broad("THE EVENING WHISTLE", 0) / 2, 2 * y + 20, "THE EVENING WHISTLE", black, 0, 0), glyphs(2 * BX + 14, 2 * y + 20, date_of(f_slot_day(q->slot), true), grey, 0, 0), glyphs(2 * (BX + BW) - 16 - broad("30p", 0), 2 * y + 20, "30p", grey, 0, 0);
    bool asks = q->kind == N_PRESS && waits(q), foot = waits(q) || (q->man < MEN && W.man[q->man].last) || q->kind == N_SCOUTED || q->kind == N_MEDAL || q->kind == N_CHALLENGE || q->kind == N_BOARD_BAD || q->kind == N_YOU_SACKED;
    int f = broad(h, 1) < 2 * BW - 30, tx = BX + 7, tw = BW - 18, pw = 104, ty = y + (f ? 33 : 29);
    clip(0, 0, 0, 0);
    int narrow = wrapped(tx, ty, tw - pw - 8, s, INK);
    unclip();
    if (!asks && broad(h, 1) < 2 * (tw - pw - 8) && narrow <= y + hh - (foot ? 20 : 4))
        photograph(BX + BW - pw - 9, y + 20, pw, hh - 28, q), tw -= pw + 8;
    glyphs(2 * tx, 2 * y + (f ? 54 : 49), h, black, f, 0);
    clip(BX, y, BW, hh - 3);
    wrapped(tx, ty, tw, s, INK);
    unclip();
    for (int k = 0; asks && k < 3; k++) {
        x_words(h, sizeof h, x_ask[(unsigned)q->v % QUESTIONS].a[k].say, q->man, q->club);
        push(I_ANSWER, k, BX + 8, y + hh - 50 + k * 16, BW - 16, 14, h, PLAIN);
    }
    int by = y + hh - 17;
    if (q->kind == N_BID && waits(q)) {
        push(I_ANSWER, 1, BX + 8, by, 80, 14, "Sell him", GO), push(I_ANSWER, 0, BX + 92, by, 80, 14, "Refuse", STOP), push(I_ANSWER, 2, BX + 176, by, 100, 14, "Name a price", PLAIN);
        push(I_MAN, q->man, BX + 280, by, 100, 14, "Look at him", PLAIN);
    } else if (q->kind == N_OFFER && waits(q)) {
        push(I_ANSWER, 1, BX + 8, by, 110, 14, "Take the job", GO), push(I_ANSWER, 0, BX + 122, by, 80, 14, "No, thanks", STOP), push(I_CLUB, q->club, BX + 206, by, 100, 14, "Look at them", PLAIN);
    } else if (q->kind == N_CONTRACT || q->kind == N_UNHAPPY || q->kind == N_HURT || q->kind == N_FIT || q->kind == N_WORLD_BUY || q->kind == N_BOUGHT || q->kind == N_PROMISE || q->kind == N_LENT || q->kind == N_FIRST_CAP || q->kind == N_CALLED || (q->kind == N_SCOUTED && q->man < MEN)) {
        if (q->man < MEN && W.man[q->man].last)
            push(I_MAN, q->man, BX + 8, by, 100, 14, "Look at him", PLAIN);
    } else if (q->kind == N_SCOUTED) {
        push(I_NAV, S_MARKET, BX + 8, by, 100, 14, "The short list", PLAIN);
    } else if (q->kind == N_MEDAL || q->kind == N_CHALLENGE) {
        push(I_NAV, S_OFFICE, BX + 8, by, 110, 14, "The office", PLAIN);
    } else if (q->kind == N_BOARD_BAD || q->kind == N_YOU_SACKED) {
        push(I_NAV, S_BOSS, BX + 8, by, 110, 14, "The Manager page", PLAIN);
    }
}

/* ---- the team ---- */
static uint16_t in_order[SQUAD];
static int by_place(int c)              /* the squad, by where they play and how well */
{
    int n = f_nsquad[c], key[SQUAD];
    for (int k = 0; k < n; k++) {
        const struct man *m = &W.man[f_squad[c][k]];
        int v = f_main(m) * 1000 - f_good(m), i = k;
        for (; i && key[i - 1] > v; i--)
            key[i] = key[i - 1], in_order[i] = in_order[i - 1];
        key[i] = v, in_order[i] = f_squad[c][k];
    }
    return n;
}
static int place_in_team(int man)
{
    for (int i = 0; i < 16; i++)
        if (W.team.pick[i] == man)
            return i;
    return -1;
}
static bool chosen(int man) { return see.spot >= 100 ? see.spot - 100 == man : see.spot >= 0 && W.team.pick[see.spot] == man; }
static const char *const set_name[9] = { "Shape", "Style", "Attack", "Tackling", "Offside trap", "Captain", "Penalties", "Free kicks", "Corners" };
static const char *setting(int i)
{
    const struct team *t = &W.team;
    static const uint8_t none = 0;
    (void)none;
    if (i >= 5) {
        int who = i == 5 ? t->captain : i == 6 ? t->pens : i == 7 ? t->frees : t->corners;
        return who < 11 && t->pick[who] < MEN ? f_last(&W.man[t->pick[who]]) : "-";
    }
    return i == 0 ? f_shape[t->shape].name : i == 1 ? f_style[t->style] : i == 2 ? f_bold[t->bold] : i == 3 ? f_hard[t->hard] : t->trap ? "Yes" : "No";
}
static void draw_team(void)
{
    const struct team *t = &W.team;
    int px = BX, py = BY, pw = 208, ph = 202;
    lawn(2 * px, 2 * py, 2 * pw, 2 * ph);
    for (int i = 0; i < 11; i++) {
        const struct place *q = &f_shape[t->shape].at[i];
        int x = px + pw * q->x / 100 - 12, y = i ? py + ph - 39 - (ph - 38) * (q->y - 4) / 80 : py + ph - 35, m = t->pick[i];
        bool lit = see.spot == i || (see.spot >= 100 && see.spot - 100 == m), wrong = m < MEN && !(W.man[m].pos >> q->role & 1);
        y = MAX(y, py + 3);
        for (int j = 0; j < 10; j++) {  /* where he stands */
            int half = 30 - (2 * j - 9) * (2 * j - 9) / 4;
            for (int k = 2 * x + 25 - half; k < 2 * x + 25 + half; k++)
                scr[2 * y + 42 + j][lim(k, 0, PW - 1)] = mix(scr[2 * y + 42 + j][lim(k, 0, PW - 1)], 0x04140a, 90);
        }
        if (lit || over_row(I_SPOT, i))
            line_box(2 * x - 6, 2 * y - 5, 62, 71, lit ? 0xffe63c : 0xffffff);
        if (m < MEN) {
            struct kit k = kit_of(W.me);
            if (!i)
                k = (struct kit){ 0, 8, 6, 5, 0 };
            great_shirt(x, y, k, i + 1);
            const struct man *p = &W.man[m];
            const char *nm = f_last(p);
            int w = width(nm) + 6, cx = lim(x + 12, px + w / 2 + 1, px + pw - w / 2 - 1), v = f_at(p, q->role);
            uint32_t bar = p->fit > 75 ? 0x3cb054 : p->fit > 55 ? 0xe8c028 : 0xe04038;
            fade(2 * cx - w, 2 * y + 46, 2 * w, 18, 0x10192f, 0x0a1020), fade(2 * cx - w, 2 * y + 64, 2 * w, 3, 0x05070c, 0x05070c), fade(2 * cx - w, 2 * y + 64, 2 * w * p->fit / 100, 3, bar, bar);
            centre(cx, y + 24, nm, f_able(p) ? WHITE : RED);
            tile(x + 23, y - 1, 15, num(v), v);
        } else {
            line_box(2 * x + 8, 2 * y + 6, 34, 34, 0xa8d0a8), centre(x + 13, y + 9, "?", GREY4);
        }
        if (m >= MEN || lit || over_row(I_SPOT, i) || wrong)    /* red: not where he plays */
            tag(x - 13, y, f_role[q->role], wrong ? 0xd02c28 : line_colour[f_line(q->role)]);
        button_at(I_SPOT, i, x - 4, y - 2, 34, 35);
    }
    /* who may be picked */
    int lx = BX + pw + 4, lw = BW - pw - 4, n = by_place(W.me), rows = 18;
    panel_(lx, py, lw, ph, "The squad");
    scroller(lx + lw - 34, py + 1, n, rows);
    text(lx + lw - 62, py + 2, "Fit", GREY4);
    for (int r = 0; r < rows && see.top + r < n; r++) {
        int m = in_order[see.top + r], y = py + 13 + r * 10, at = place_in_team(m), c;
        const struct man *p = &W.man[m];
        strip(lx, y, lw, r, chosen(m));
        char s[8];
        if (at >= 0) {
            if (at < 11)
                ksnprintf(s, sizeof s, "%s", f_role[f_shape[t->shape].at[at].role]);
            else
                ksnprintf(s, sizeof s, "S%d", at - 10);
            tag(lx + 2, y, s, at < 11 ? line_colour[f_line(f_shape[t->shape].at[at].role)] : at < 11 + f_bench(W.me) ? 0x9a6c10 : 0x3c4658);
        }
        text_in(lx + 20, y + 1, 66, f_last(p), f_able(p) ? WHITE : GREY2);
        text(lx + 88, y + 1, f_role[f_main(p)], GREY3);
        int v = see.spot >= 0 && see.spot < 11 ? f_at(p, f_shape[t->shape].at[see.spot].role) : f_good(p);
        tile(lx + 101, y, 15, num(v), v);
        const char *st = state_of(p, &c);
        if (*st && !f_able(p))
            text_in(lx + 119, y + 1, 34, st, c);
        else
            meter(lx + 119, y + 3, 24, p->fit, 100, p->fit > 75 ? GREEN : p->fit > 55 ? GOLD : RED);
        button_at(I_PICKMAN, m, lx, y, lw - 14, 10);
        fade(2 * (lx + lw) - 22, 2 * y + 2, 16, 16, 0x2c4888, 0x1a2747), text(lx + lw - 9, y + 1, "i", WHITE), button_at(I_MAN, m, lx + lw - 14, y, 14, 10);
    }
    /* how they play */
    int y = py + ph + 4;
    panel_(BX, y, BW, BY + BH - y, 0);
    for (int i = 0; i < 9; i++) {
        int x = BX + 4 + i % 3 * 129, yy = y + 4 + i / 3 * 18;
        text(x, yy + 3, set_name[i], GREY3);
        push(I_SET, i, x + 57, yy, 68, 14, "", PLAIN);
        text_in(x + 61, yy + 3, 55, setting(i), WHITE), text(x + 118, yy + 3, ">", SKY);
    }
    push(I_SET, 9, BX + 4, y + 58, 118, 14, "Pick the best eleven", GO);
    push(I_SET, 10, BX + 126, y + 58, 80, 14, "Clear", PLAIN);
    int w = f_trouble();
    char s[90];
    if (w)
        ksnprintf(s, sizeof s, "Somebody is needed: %s.", f_role_long[f_shape[t->shape].at[w - 1].role]);
    else
        ksnprintf(s, sizeof s, "%d may sit on the bench.", f_bench(W.me));
    text_in(BX + 212, y + 61, BW - 214, s, w ? RED : GREY2);
}
static void swap_picks(int a, int b) { uint16_t t = W.team.pick[a]; W.team.pick[a] = W.team.pick[b], W.team.pick[b] = t; }
static void choose(int a)               /* a: a place, or 100 + a man */
{
    if (a >= 100 && place_in_team(a - 100) >= 0)
        a = place_in_team(a - 100);
    if (see.spot < 0) {
        see.spot = a;
        return;
    }
    int b = see.spot;
    see.spot = -1;
    if (b >= 100 && place_in_team(b - 100) >= 0)
        b = place_in_team(b - 100);
    if (a == b)
        return;
    if (a >= 100 && b >= 100) {         /* two who are not in the team: the second is looked at now */
        see.spot = a;
        return;
    }
    if (a < 100 && b < 100)
        swap_picks(a, b);
    else
        W.team.pick[a < 100 ? a : b] = (uint16_t)((a < 100 ? b : a) - 100);
    see.changed = true, v_sound(V_CLICK);
}
static int next_of_team(int who, int by)
{
    for (int k = 0; k < 11; k++) {
        who = (who + by + 11) % 11;
        if (W.team.pick[who] < MEN)
            return who;
    }
    return 0;
}
static void set(int i)
{
    struct team *t = &W.team;
    see.changed = true;
    switch (i) {
    case 0: t->shape = (uint8_t)((t->shape + 1) % SHAPES); break;
    case 1: t->style = (uint8_t)((t->style + 1) % STYLES); break;
    case 2: t->bold = (uint8_t)((t->bold + 1) % 3); break;
    case 3: t->hard = (uint8_t)((t->hard + 1) % 3); break;
    case 4: t->trap = !t->trap; break;
    case 5: t->captain = (uint8_t)next_of_team(t->captain, 1); break;
    case 6: t->pens = (uint8_t)next_of_team(t->pens, 1); break;
    case 7: t->frees = (uint8_t)next_of_team(t->frees, 1); break;
    case 8: t->corners = (uint8_t)next_of_team(t->corners, 1); break;
    case 9: f_team_auto(), hint("The assistant has picked them."); break;
    default:
        for (int k = 0; k < 16; k++)
            t->pick[k] = MEN;
        break;
    }
}

/* ---- squads ---- */
static void squad_of(int c, int x, int y, int w, int rows, int tab)
{
    static const uint8_t col[SKILLS] = { 0, 18, 36, 54, 72, 90, 108, 126 };
    static const char *const kh[SKILLS] = { "Kp", "Tk", "Hd", "Ps", "Sk", "Sh", "Pc", "St" };
    int n = by_place(c);
    if (see.sort) {                     /* by a column: the most first */
        int key[SQUAD];
        for (int k = 0; k < n; k++) {
            int m = in_order[k], s = see.sort;
            const struct man *p = &W.man[m];
            int v = s == 1 ? -f_age(p) : s == 2 ? guess(m) : s <= 10 ? p->sk[s - 3] : s == 11 ? p->apps + p->subs : s == 12 ? p->goals : s == 13 ? f_avg(p) : s == 14 ? (int)(f_value(p) / 100) : s == 15 ? p->wage : s == 16 ? -p->until : p->helps, i = k;
            uint16_t keep = in_order[k];
            for (; i && key[i - 1] < v; i--)
                key[i] = key[i - 1], in_order[i] = in_order[i - 1];
            key[i] = v, in_order[i] = keep;
        }
    }
    int sx = x + 170;
#define HEAD(id, xx, s) (text(xx, y + 2, s, see.sort == (id) ? GOLD : GREY4), button_at(I_SORT, id, (xx) - 2, y, width(s) + 4, 12))
    head_(x, y, w, "Name"), button_at(I_SORT, 0, x, y, 40, 12);
    HEAD(1, x + 118, "Age"), HEAD(2, x + 140, "Ability");
    sx = x + 184;
    if (tab == 0)
        for (int k = 0; k < SKILLS; k++)
            HEAD(3 + k, sx + col[k], kh[k]);
    else if (tab == 1) {
        HEAD(11, sx, "Games"), HEAD(12, sx + 32, "Goals"), HEAD(17, sx + 60, "Assists"), HEAD(13, sx + 96, "Mark"), text(sx + 122, y + 2, "Cards", GREY4);
    } else {
        HEAD(14, sx, "Value"), HEAD(15, sx + 44, "Wage"), HEAD(16, sx + 84, "Until"), text(sx + 116, y + 2, "Mood", GREY4);
    }
    scroller(x + w - 34, y + 1, n, rows);
#undef HEAD
    for (int r = 0; r < rows && see.top + r < n; r++) {
        int m = in_order[see.top + r], yy = y + 13 + r * 10, cc;
        const struct man *p = &W.man[m];
        strip(x, yy, w, r, over_row(I_MAN, m));
        bool know = f_known(m);
        role_tag(x + 2, yy, f_main(p));
        text_in(x + 20, yy + 1, 96, mname(m), f_able(p) ? WHITE : GREY2);
        text(x + 120, yy + 1, num(f_age(p)), GREY4);
        tile(x + 141, yy, 24, how_good(m), guess(m));
        if (tab == 0)
            for (int k = 0; k < SKILLS; k++) {
                if (know)
                    tile(sx + col[k] - 3, yy, 17, num(p->sk[k]), p->sk[k]);
                else
                    text(sx + col[k], yy + 1, "-", SLATE);
            }
        else if (tab == 1) {
            char s[24];
            ksnprintf(s, sizeof s, p->subs ? "%d+%d" : "%d", p->apps, p->subs);
            text(sx + 4, yy + 1, s, GREY4), text(sx + 38, yy + 1, num(p->goals), p->goals ? WHITE : SLATE), text(sx + 68, yy + 1, num(p->helps), p->helps ? WHITE : SLATE);
            if (p->apps + p->subs)
                ksnprintf(s, sizeof s, "%d.%d", f_avg(p) / 10, f_avg(p) % 10), text(sx + 98, yy + 1, s, f_avg(p) >= 70 ? GREEN : GREY4);
            for (int k = 0; k < MIN(p->booked, 6); k++)
                box(sx + 124 + k * 4, yy + 2, 3, 5, GOLD);
            for (int k = 0; k < p->off; k++)
                box(sx + 124 + (MIN(p->booked, 6) + k) * 4, yy + 2, 3, 5, RED);
        } else {
            text(sx, yy + 1, cash(f_value(p)), GREY4), text(sx + 44, yy + 1, cash(p->wage), GREY4), text(sx + 84, yy + 1, num(p->until + 1990), p->until + 90 <= W.year + 1 ? RED : GREY4);
            meter(sx + 116, yy + 3, 26, p->mood, 100, p->mood > 50 ? GREEN : p->mood > 25 ? GOLD : RED);
        }
        const char *st = state_of(p, &cc);
        right(x + w - 4, yy + 1, st, cc);
        button_at(I_MAN, m, x, yy, w, 10);
    }
}
static const char *const squad_tabs[3] = { "Skills", "This season", "Contracts" };
static void draw_squad(void)
{
    char s[80];
    tabs(BX, BY, 3, squad_tabs, 80);
    ksnprintf(s, sizeof s, "%d players, %s a week", f_nsquad[W.me], cash(f_wage_bill(W.me)));
    shadowed(BX + BW - 4 - width(s), BY + 3, s, GREY4);
    panel_(BX, BY + 16, BW, BH - 16, 0);
    squad_of(W.me, BX, BY + 16, BW, 25, see.tab);
}

/* ---- one player ---- */
enum { DO_LIST, DO_LOANS, DO_KEEP, DO_TERMS, DO_FREE, DO_BUY, DO_BORROW, DO_WATCH, DO_SCOUT, DO_WORD };
static void draw_man(void)
{
    int i = see.man, x = BX, y = BY, c;
    const struct man *m = &W.man[i];
    if (!m->last) {
        panel_(x, y, BW, BH, "He has gone"), push(I_BACK, 0, x + 6, y + 20, 60, 14, "Back", PLAIN);
        return;
    }
    bool mine = m->club == W.me && W.me != FREE, know = f_known(i);
    char s[120];
    panel_(x, y, BW, 58, 0);
    head_(x, y, BW, mname(i));
    great_shirt(x + 4, y + 23, m->club < CLUBS ? kit_of(m->club) : (struct kit){ 0, 6, 6, 6, 0 }, 0);
    ksnprintf(s, sizeof s, "%s, %d, %s", f_role_long[f_main(m)], f_age(m), f_land(m->nation));
    text(x + 34, y + 17, s, WHITE);
    int yy, mo, d;
    f_date(m->born, &yy, &mo, &d);
    ksnprintf(s, sizeof s, "Born %d %s %d. Plays %s.%s", d, f_month[mo - 1], yy, places(m), m->flags & T_MADE ? "" : "");
    text(x + 34, y + 29, s, GREY3);
    if (m->club < CLUBS)
        push(I_CLUB, m->club, x + 34, y + 40, 116, 14, cl(m->club), PLAIN);
    else
        text(x + 34, y + 43, "Without a club", GREY3);
    if (m->lender != FREE)
        ksnprintf(s, sizeof s, "on loan from %s", cl(m->lender)), text(x + 156, y + 43, s, SKY);
    else if (m->caps)
        ksnprintf(s, sizeof s, "%d cap%s", m->caps, m->caps == 1 ? "" : "s"), text(x + 156, y + 43, s, GOLD);
    const char *st = state_of(m, &c);
    right(x + BW - 6, y + 43, st, c);
    if (m->hurt)
        right(x + BW - 6, y + 29, f_wound[m->wound % 12], RED);
    { const char *g = how_good(i); int gw = wide(g, 2) + 12; uint32_t gv = good_tile(guess(i)); plate(2 * (x + BW - 4 - gw), 2 * y + 28, 2 * gw, 30, gv, false), outlined(2 * (x + BW - 4) - gw, 2 * y + 51, g, 0xffffff, 1); }
    y += 62;
    /* what he can do */
    panel_(x, y, 190, 100, "What he can do");
    for (int k = 0; k < SKILLS; k++) {
        int r = y + 15 + k * 10;
        text(x + 6, r, f_skill[k], GREY4);
        if (know)
            meter(x + 62, r + 1, 98, m->sk[k], 100, good_colour(m->sk[k])), text(x + 166, r, num(m->sk[k]), good_colour(m->sk[k]));
        else
            text(x + 62, r, "?", SLATE);
        if (mine) {
            text(x + 180, r, m->train == k + 1 ? "*" : "+", m->train == k + 1 ? GOLD : SLATE), button_at(I_SKILL, k, x, r - 1, 190, 10);
        }
    }
    int x2 = x + 194, w2 = BW - 194;
    panel_(x2, y, w2, 100, "How he is");
    static const char *const how[4] = { "Fitness", "Mood", "Form", "Temper" };
    int v[4] = { m->fit, m->mood, m->form, m->temper };
    for (int k = 0; k < 4; k++)
        if (mine || k == 0) {
            text(x2 + 6, y + 15 + k * 10, how[k], GREY4);
            meter(x2 + 62, y + 16 + k * 10, 98, v[k], 100, (k == 3 ? 100 - v[k] : v[k]) > 50 ? GREEN : (k == 3 ? 100 - v[k] : v[k]) > 25 ? GOLD : RED);
        }
    text(x2 + 6, y + 57, "Value", GREY4), text(x2 + 62, y + 57, cash(f_value(m)), WHITE);
    text(x2 + 6, y + 67, "Wage", GREY4), ksnprintf(s, sizeof s, "%s a week", cash(m->wage)), text(x2 + 62, y + 67, m->club == FREE ? "-" : s, WHITE);
    text(x2 + 6, y + 77, "Contract", GREY4), ksnprintf(s, sizeof s, "until June %d", m->until + 1990), text(x2 + 62, y + 77, m->club == FREE ? "-" : s, m->until + 90 <= W.year + 1 ? RED : WHITE);
    if (know && f_age(m) < 24)
        text(x2 + 6, y + 87, m->could - f_good(m) > 20 ? "He could go a very long way." : m->could - f_good(m) > 8 ? "There is more to come from him." : "He is about as good as he will be.", SKY);
    y += 104;
    panel_(x, y, BW, 40, "This season");
    ksnprintf(s, sizeof s, "Played %d, and %d as a substitute. %d goal%s, %d assist%s.", m->apps, m->subs, m->goals, m->goals == 1 ? "" : "s", m->helps, m->helps == 1 ? "" : "s");
    text(x + 6, y + 16, s, WHITE);
    ksnprintf(s, sizeof s, "Average mark %d.%d; best player %d time%s; booked %d, sent off %d.", f_avg(m) / 10, f_avg(m) % 10, m->best, m->best == 1 ? "" : "s", m->booked, m->off);
    text(x + 6, y + 27, s, GREY3);
    y += 44;
    panel_(x, y, BW, BY + BH - y, mine ? "What to do with him" : "What to do about him");
    int by = y + 17;
    if (mine) {
        bool ours = m->lender == FREE;
        push(I_DOMAN, DO_LIST, x + 6, by, 90, 14, "For sale", !ours ? FAINT : m->flags & T_LISTED ? LIT : PLAIN), push(I_DOMAN, DO_LOANS, x + 100, by, 90, 14, "For loan", !ours ? FAINT : m->flags & T_LOANS ? LIT : PLAIN);
        push(I_DOMAN, DO_KEEP, x + 194, by, 90, 14, "Not for sale", !ours ? FAINT : m->flags & T_KEEP ? LIT : PLAIN);
        push(I_DOMAN, DO_TERMS, x + 6, by + 18, 90, 14, "New contract", ours ? GO : FAINT), push(I_DOMAN, DO_FREE, x + 100, by + 18, 90, 14, ours ? "Let him go" : "Send him back", STOP);
        push(I_DOMAN, DO_WORD, x + 194, by + 18, 90, 14, "A word with him", x_word(i) ? FAINT : PLAIN);
        text(x + 6, by + 37, "Click a skill for extra work on it in training.", GREY2);
    } else {
        bool can = W.me != FREE;
        push(I_DOMAN, DO_BUY, x + 6, by, 90, 14, m->club == FREE ? "Sign him" : "Make an offer", can ? GO : FAINT), push(I_DOMAN, DO_BORROW, x + 100, by, 90, 14, "Borrow him", can && m->club != FREE ? PLAIN : FAINT);
        push(I_DOMAN, DO_WATCH, x + 6, by + 18, 90, 14, "Short list", m->flags & T_WATCH ? LIT : PLAIN);
        bool sent = false;
        for (int k = 0; k < 6; k++)
            sent = sent || W.scouted[k] == i;
        push(I_DOMAN, DO_SCOUT, x + 100, by + 18, 90, 14, sent ? "Being watched" : "Have him watched", know || !can || sent ? FAINT : PLAIN);
        if (can && m->club != FREE)
            ksnprintf(s, sizeof s, "To spend: %s", cash(MAX(W.fund, 0))), text(x + 200, by + 3, s, GREY3);
    }
    if (see.nback)
        push(I_BACK, 0, x + BW - 66, BY + BH - 18, 60, 14, "Back", PLAIN);
}
static void say_so(const char *s) { ksnprintf(see.said, sizeof see.said, "%s", s), see.deal = DEAL_SAID; }
static void deal_terms(int i, int32_t fee)
{
    see.deal = DEAL_TERMS, see.deal_man = i, see.deal_fee = fee, see.deal_tries = 0, see.deal_want = f_wants(i, W.me), see.deal_years = 3, see.said[0] = 0;
    see.deal_v = see.deal_want / 100 * 92;
    see.deal_v = MAX(see.deal_v < 1000 ? see.deal_v / 10 * 10 : see.deal_v / 50 * 50, 30);
}
static void do_man(int what)
{
    int i = see.man;
    struct man *m = &W.man[i];
    bool mine = m->club == W.me;
    if (!m->last || W.me == FREE)
        return;
    see.changed = true;
    switch (what) {
    case DO_LIST: if (mine) m->flags ^= T_LISTED, m->flags &= (uint8_t)~T_KEEP; break;
    case DO_LOANS: if (mine) m->flags ^= T_LOANS; break;
    case DO_KEEP: if (mine) m->flags ^= T_KEEP, m->flags &= (uint8_t)~(T_LISTED | T_LOANS); break;
    case DO_TERMS:
        if (mine && f_snubbed(i))
            say_so("He has said what he thinks of that and will not talk about it for a while.");
        else if (mine)
            deal_terms(i, 0);
        break;
    case DO_FREE:
        if (mine && f_nsquad[W.me] <= 14)
            say_so("There would not be enough left to play.");
        else if (mine) {
            f_let_go(i), f_tidy_team();
            v_sound(V_NO);
        }
        break;
    case DO_BUY: case DO_BORROW: {
        int why = what == DO_BUY ? f_may_buy(i) : f_borrow(i);
        if (why || what == DO_BORROW) {
            say_so(why == D_NO ? "They will not lend him." : why ? f_says[why] : "He will be here in the morning. They want him back when the loan is up.");
            v_sound(why ? V_NO : V_CASH);
        } else if (m->club == FREE) {
            deal_terms(i, 0);
        } else {
            see.deal = DEAL_FEE, see.deal_man = i, see.deal_tries = 0, see.said[0] = 0, see.deal_v = MIN(f_value(m), MAX(W.fund, 0));
        }
        break;
    }
    case DO_WORD: if (mine) see.deal = DEAL_WORD, see.deal_man = i; break;
    case DO_WATCH: m->flags ^= T_WATCH; break;
    default:
        for (int k = 0; k < 6; k++)
            if (W.scouted[k] >= MEN && W.staff[J_SCOUT].good + W.staff[J_SCOUT2].good) {
                W.scouted[k] = (uint16_t)i, W.scout_left[k] = (uint8_t)(W.staff[J_SCOUT2].good ? 1 : 2);
                hint("Somebody will go and watch him this week.");
                return;
            }
        hint("The scouts have their hands full.");
        break;
    }
}
static int32_t deal_step(int32_t v, bool wage) { return wage ? (v < 200 ? 10 : v < 1000 ? 20 : v < 5000 ? 100 : 500) : v < 20000 ? 1000 : v < 100000 ? 5000 : v < 1000000 ? 25000 : v < 5000000 ? 100000 : 250000; }
static void draw_deal(void)
{
    int w = 260, h = 118, x = BX + (BW - w) / 2, y = 92, i = see.deal_man;
    nhot = 0;                           /* nothing else can be clicked */
    for (int j = 42; j < PH; j++)       /* the page goes dark */
        for (int k = 0; k < PW; k++)
            scr[j][k] = scr[j][k] >> 1 & 0x7f7f7f;
    plate(2 * x, 2 * y, 2 * w, 2 * h, 0x24304c, false), frame_(x - 1, y - 1, w + 2, h + 2, INK);
    char s[160];
    const struct man *m = &W.man[lim(i, 0, MEN - 1)];
    if (see.deal == DEAL_WORD) {
        ksnprintf(s, sizeof s, "In your office: %s", mname(lim(i, 0, MEN - 1))), head_(x + 2, y + 2, w - 4, s);
        for (int k = 0; k < SAYS; k++)
            push(I_DEAL, 20 + k, x + 10, y + 20 + k * 18, w - 20, 15, x_say[k], PLAIN);
        push(I_DEAL, 5, x + w - 80, y + h - 20, 70, 14, "Never mind", PLAIN);
        return;
    }
    if (see.deal == DEAL_SAID || see.deal == DEAL_RESIGN) {
        head_(x + 2, y + 2, w - 4, see.deal == DEAL_SAID ? "Well..." : "Resign?");
        wrapped(x + 10, y + 26, w - 20, see.said, WHITE);
        if (see.deal == DEAL_RESIGN)
            push(I_DEAL, 9, x + 10, y + h - 20, 90, 14, "Resign", STOP), push(I_DEAL, 5, x + w - 90, y + h - 20, 80, 14, "Stay", GO);
        else
            push(I_DEAL, 5, x + w - 80, y + h - 20, 70, 14, "Right", PLAIN);
        return;
    }
    ksnprintf(s, sizeof s, see.deal == DEAL_FEE ? "An offer to %s for %s" : see.deal == DEAL_ASK ? "A price for %s: %s" : "Terms for %s: %s", see.deal == DEAL_FEE ? cl(m->club) : f_last(m), see.deal == DEAL_FEE ? f_last(m) : f_role_long[f_main(m)]);
    head_(x + 2, y + 2, w - 4, s);
    bool wage = see.deal == DEAL_TERMS;
    if (see.deal == DEAL_FEE)
        ksnprintf(s, sizeof s, "He is worth about %s. You may spend %s.", cash(f_value(m)), cash(MAX(W.fund, 0)));
    else if (wage)
        ksnprintf(s, sizeof s, m->club == W.me ? "He is on %s a week now." : "He is asking about %s a week, and %s to sign.", cash(m->club == W.me ? m->wage : see.deal_want), cash(f_extra(i)));
    else
        ksnprintf(s, sizeof s, "%s have offered %s.", cl(see.deal_ask < 8 ? W.asks[see.deal_ask].club : FREE), cash(see.deal_fee));
    text(x + 10, y + 20, s, GREY4);
    int yy = y + 36;
    push(I_DEAL, 0, x + 10, yy, 22, 16, "--", PLAIN), push(I_DEAL, 1, x + 34, yy, 16, 16, "-", PLAIN), push(I_DEAL, 2, x + w - 50, yy, 16, 16, "+", PLAIN), push(I_DEAL, 3, x + w - 32, yy, 22, 16, "++", PLAIN);
    slab(x + 54, yy, w - 108, 16, NAVY2, true);
    ksnprintf(s, sizeof s, wage ? "~%s a week" : "~%s", num(see.deal_v)), centre(x + w / 2, yy + 5, s, GOLD);
    if (wage) {
        text(x + 10, yy + 24, "For", GREY4);
        for (int k = 1; k <= 5; k++)
            push(I_DEAL, 10 + k, x + 34 + (k - 1) * 26, yy + 21, 24, 13, num(k), see.deal_years == k ? LIT : PLAIN);
        text(x + 168, yy + 24, "years", GREY4);
    }
    text_in(x + 10, y + h - 36 + (wage ? 4 : -6), w - 20, see.said, ORANGE);
    push(I_DEAL, 4, x + 10, y + h - 20, 90, 14, see.deal == DEAL_ASK ? "Ask for that" : "Offer that", GO), push(I_DEAL, 5, x + w - 80, y + h - 20, 70, 14, "Leave it", PLAIN);
}
static void resign_(void)
{
    int c = W.me;
    if (c == FREE)
        return;
    W.club[c].boss = FREE, W.me = FREE, W.stage = 2, W.offer = FREE;
    f_vacancy(c);
    see.changed = true;
    show(S_BOSS);
}
static void do_deal(int what)
{
    int i = see.deal_man;
    bool wage = see.deal == DEAL_TERMS;
    int32_t st = deal_step(see.deal_v, wage), want = 0;
    if (see.deal == DEAL_WORD && what >= 20) {
        say_so(x_have_word(i, what - 20)), see.changed = true, v_sound(what == 20 + SAY_FINE ? V_CASH : V_CLICK);
        return;
    }
    if (what < 4) {
        see.deal_v += what == 0 ? -5 * st : what == 1 ? -st : what == 2 ? st : 5 * st;
        see.deal_v = MAX(see.deal_v, 0), see.deal_v = MIN(see.deal_v, wage ? 65000 : 60000000);
        return;
    }
    if (what > 10) {
        see.deal_years = what - 10;
        return;
    }
    if (what == 5) {
        see.deal = DEAL_NONE;
        return;
    }
    if (what == 9) {
        see.deal = DEAL_NONE, resign_();
        return;
    }
    if (what != 4 || W.me == FREE)
        return;
    see.changed = true;
    if (see.deal == DEAL_FEE) {
        int a = f_offer(i, see.deal_v, &see.deal_tries, &want);
        if (a == D_YES) {
            deal_terms(i, see.deal_v), ksnprintf(see.said, sizeof see.said, "They accept. Now for the player himself."), v_sound(V_CASH);
        } else if (a == D_MORE) {
            ksnprintf(see.said, sizeof see.said, "\"More like %s,\" they say.", cash(want)), v_sound(V_NO);
        } else {
            say_so(f_says[a]), v_sound(V_NO);
        }
    } else if (wage) {
        bool mine = W.man[i].club == W.me;
        if (see.deal_v > W.club[W.me].money + 20000 && !mine) {
            ksnprintf(see.said, sizeof see.said, "We could not pay him that.");
            return;
        }
        int a = f_terms(i, see.deal_v, see.deal_years, &see.deal_tries);
        if (a == D_YES) {
            if (mine) {
                f_contract(i, see.deal_v, see.deal_years), W.man[i].mood = (uint8_t)MIN(W.man[i].mood + 25, 100), W.man[i].flags &= (uint8_t)~T_UNHAPPY;
                say_so("He signs. Hands are shaken and a photograph is taken.");
            } else {
                f_sign(i, see.deal_fee, see.deal_v, see.deal_years);
                say_so("He signs! He will train with the others in the morning.");
            }
            v_sound(V_CLAP);
        } else if (a == D_MORE) {
            ksnprintf(see.said, sizeof see.said, "\"I was thinking of a bit more than that.\""), v_sound(V_NO);
        } else {
            say_so(a == D_SMALL ? f_says[a] : "\"I'm sorry, I don't think you're serious.\" That is the end of it."), v_sound(V_NO);
        }
    } else if (see.deal_ask < 8 && W.asks[see.deal_ask].man == i) {
        struct ask *q = &W.asks[see.deal_ask];
        int a = f_answer(q, 2, see.deal_v);
        if (a == D_YES)
            say_so("They pay it. He is clearing his locker."), v_sound(V_CASH);
        else if (a == D_MORE)
            see.deal_fee = q->fee, ksnprintf(see.said, sizeof see.said, "\"Too much. We could go to %s.\"", cash(q->fee));
        else
            say_so("They have put the telephone down."), v_sound(V_NO);
    } else {
        see.deal = DEAL_NONE;
    }
}

/* ---- training ---- */
static void draw_train(void)
{
    int x = BX, y = BY, n = by_place(W.me), rows = 25;
    panel_(x, y, 132, 13 + TRAININGS * 14 + 4, "This week's training");
    for (int i = 0; i < TRAININGS; i++)
        push(I_TRAIN, i, x + 4, y + 15 + i * 14, 124, 13, f_training[i], W.training == i ? LIT : PLAIN);
    y += 13 + TRAININGS * 14 + 8;
    static const char *const eff[3] = { "Easy", "Normal", "Hard" };
    panel_(x, y, 132, 32, "How hard");
    for (int i = 0; i < 3; i++)
        push(I_EFFORT, i, x + 4 + i * 42, y + 15, 40, 13, eff[i], W.effort == i ? LIT : PLAIN);
    y += 36;
    panel_(x, y, 132, BY + BH - y, "The coaches say");
    wrapped(x + 6, y + 17, 122, "Hard work makes them better, and more of them hurt. Skills that the week's training is about grow quickest; those under 21 grow most of all, if they play.\n\nClick a player's extra work to change it.", GREY3);
    int lx = BX + 136, lw = BW - 136;
    panel_(lx, BY, lw, BH, "The squad");
    text(lx + 104, BY + 2, "Fit", GREY4), text(lx + 138, BY + 2, "Mood", GREY4), text(lx + 172, BY + 2, "Extra", GREY4);
    scroller(lx + lw - 34, BY + 1, n, rows);
    for (int r = 0; r < rows && see.top + r < n; r++) {
        int m = in_order[see.top + r], yy = BY + 13 + r * 10, c;
        const struct man *p = &W.man[m];
        strip(lx, yy, lw, r, false);
        role_tag(lx + 2, yy, f_main(p)), text_in(lx + 20, yy + 1, 80, f_last(p), f_able(p) ? WHITE : GREY2), button_at(I_MAN, m, lx, yy, 100, 10);
        if (p->hurt)
            text(lx + 104, yy + 1, state_of(p, &c), RED);
        else
            meter(lx + 104, yy + 3, 28, p->fit, 100, p->fit > 75 ? GREEN : p->fit > 55 ? GOLD : RED);
        meter(lx + 138, yy + 3, 28, p->mood, 100, p->mood > 50 ? GREEN : p->mood > 25 ? GOLD : RED);
        text(lx + 172, yy + 1, p->train ? f_skill[(p->train - 1) % SKILLS] : "-", p->train ? SKY : SLATE);
        button_at(I_SKILL, 100 + m, lx + 168, yy, lw - 168, 10);
    }
}

/* ---- games ---- */
static int list_at(int x, int y, int w, int rows, const uint16_t *g, int n, bool ours)
{
    for (int r = 0; r < rows && see.top + r < n; r++) {
        const struct game *q = &W.game[g[see.top + r]];
        int yy = y + r * 10, h = q->home, a = q->away;
        strip(x, yy, w, r, q->slot == W.slot && ours);
        if (ours) {
            bool home = h == W.me;
            text(x + 4, yy + 1, date_of(f_slot_day(q->slot), false), GREY3);
            char s[60];
            const char *cm = comp_of(q);
            text_in(x + 62, yy + 1, 125, q->comp == C_LEAGUE ? "League" : cm, q->comp == C_LEAGUE ? GREY3 : SKY);
            ksnprintf(s, sizeof s, "%s", cl(home ? a : h)), little_shirt(x + 188, yy + 1, kit_of(home ? a : h)), text(x + 200, yy + 1, s, WHITE), text(x + 284, yy + 1, q->flags & G_NEUTRAL ? "N" : home ? "H" : "A", home ? GOLD : GREY2);
            if (q->flags & G_DONE) {
                int us = home ? q->h : q->a, th = home ? q->a : q->h, up = home ? q->ph : q->pa, tp = home ? q->pa : q->ph;
                ksnprintf(s, sizeof s, us == th && up != tp ? "%s %d-%d p" : "%s %d-%d", us == th && up == tp ? "D" : us > th || (us == th && up > tp) ? "W" : "L", us, th);
                text(x + 300, yy + 1, s, us > th || (us == th && up > tp) ? GREEN : us == th && up == tp ? GREY4 : RED);
                right(x + w - 4, yy + 1, num(q->gate * 10), GREY2);
            }
            button_at(I_CLUB, home ? a : h, x, yy, w, 10);
        } else {
            int mid = x + w / 2;
            little_shirt(mid - 30, yy + 1, kit_of(h)), little_shirt(mid + 21, yy + 1, kit_of(a)), right(mid - 34, yy + 1, cl(h), h == W.me ? GOLD : WHITE), text(mid + 34, yy + 1, cl(a), a == W.me ? GOLD : WHITE);
            char s[16];
            if (q->flags & G_DONE)
                ksnprintf(s, sizeof s, "%d - %d", q->h, q->a);
            else
                ksnprintf(s, sizeof s, "v");
            centre(mid, yy + 1, s, q->flags & G_DONE ? GOLD : GREY2);
            if (q->flags & G_DONE && q->ph != q->pa)
                ksnprintf(s, sizeof s, "%d-%d pens", q->ph, q->pa), right(x + w - 4, yy + 1, s, GREY2);
            else if (q->flags & G_DONE)
                right(x + w - 4, yy + 1, num(q->gate * 10), GREY2);
            button_at(I_CLUB, h, x, yy, w / 2, 10), button_at(I_CLUB, a, mid, yy, w / 2, 10);
        }
    }
    return n;
}
static uint16_t some[GAMES];
static int games_of(int c)
{
    int n = 0;
    for (int i = 0; i < W.ngames && n < GAMES; i++)
        if (W.game[i].home == c || W.game[i].away == c) {
            int k = n++;
            for (; k && W.game[some[k - 1]].slot > W.game[i].slot; k--)
                some[k] = some[k - 1];
            some[k] = (uint16_t)i;
        }
    return n;
}
static void draw_games(void)
{
    static const char *const t[2] = { "Our games", "Every game" };
    tabs(BX, BY, 2, t, 80);
    int rows = 25;
    panel_(BX, BY + 16, BW, BH - 16, 0);
    if (see.tab == 0) {
        int n = games_of(W.me);
        head_(BX, BY + 16, BW, "Our season"), text(BX + 320, BY + 18, "", GREY4);
        scroller(BX + BW - 34, BY + 17, n, rows), list_at(BX, BY + 29, BW, rows, some, n, true);
        return;
    }
    char s[60];
    int n = 0;
    ksnprintf(s, sizeof s, "%s", date_of(f_slot_day(see.day), true));
    arrows(I_DAY, BX + 170, BY, 120, s);
    arrows(I_DIV, BX + 6 + 170 + 118, BY, 95, see.div < DIVS ? f_div[see.div] : "Cups");
    for (int i = 0; i < W.ngames; i++)
        if (W.game[i].slot == see.day && (see.div < DIVS ? W.game[i].comp == C_LEAGUE && W.club[W.game[i].home].div == see.div : W.game[i].comp != C_LEAGUE && W.game[i].comp != C_FRIEND))
            some[n++] = (uint16_t)i;
    head_(BX, BY + 16, BW, see.div < DIVS ? f_div[see.div] : "Cup ties");
    scroller(BX + BW - 34, BY + 17, n, rows);
    if (!n)
        centre(BX + BW / 2, BY + 80, "Nothing on that day.", GREY2);
    list_at(BX, BY + 29, BW, rows, some, n, false);
}
static void draw_tables(void)
{
    uint8_t t[24];
    int n = f_table(see.div % DIVS, t), d = see.div % DIVS;
    char s[80];
    arrows(I_DIV, BX, BY, 150, f_div[d]);
    static const uint8_t up[DIVS] = { 0, 2, 2, 3, 1, 0, 1, 2, 2 }, po[DIVS] = { 0, 6, 6, 7, 0, 0, 2, 0, 0 }, down[DIVS] = { 3, 3, 4, 1, 0, 1, 2, 2, 0 };
    shadowed(BX + 158, BY + 3, d == E1 || d == S1 ? "Blue plays in Europe, red goes down." : d == E5 ? "The winners go up into the Football League." : "Green goes up, yellow plays off, red goes down.", GREY4);
    int y = BY + 16, x = BX;
    panel_(x, y, BW, BH - 16, 0), head_(x, y, BW, "Club");
    static const char *const h[8] = { "P", "W", "D", "L", "F", "A", "GD", "Pts" };
    static const int16_t hx[8] = { 134, 154, 174, 194, 216, 238, 262, 290 };
    for (int i = 0; i < 8; i++)
        right(x + hx[i], y + 2, h[i], GREY4);
    text(x + 306, y + 2, "Last six", GREY4);
    for (int i = 0; i < n; i++) {
        int c = t[i], yy = y + 13 + i * 10;
        const struct row *r = &W.club[c].t;
        strip(x, yy, BW, i, c == W.me);
        int mark = i < up[d] ? GREEN : i < po[d] ? GOLD : i >= n - down[d] ? RED : d == S1 && i == 8 ? GOLD : (d == E1 && i < 5) || (d == S1 && i < 3) ? BLUE : CLEAR;
        if (mark)
            box(x, yy, 3, 9, mark);
        right(x + 17, yy + 1, num(i + 1), GREY3);
        if (r->was && f_played(r) > 1 && r->was != i + 1)
            text(x + 20, yy + 1, r->was > i + 1 ? "^" : "_", r->was > i + 1 ? GREEN : RED);
        little_shirt(x + 28, yy + 1, kit_of(c)), text(x + 41, yy + 1, cl(c), WHITE);
        int v[8] = { f_played(r), r->w[0] + r->w[1], r->d[0] + r->d[1], r->l[0] + r->l[1], f_for(r), f_against(r), f_for(r) - f_against(r), f_points(r) };
        for (int k = 0; k < 8; k++) {
            ksnprintf(s, sizeof s, k == 6 && v[k] > 0 ? "+%d" : "%d", v[k]);
            right(x + hx[k], yy + 1, s, k == 7 ? GOLD : GREY4);
        }
        form_(x + 306, yy + 1, W.club[c].form);
        button_at(I_CLUB, c, x, yy, BW, 10);
    }
    if (n == 10) {                      /* there is room for how it is at home and away */
        int yy = y + 13 + 110;
        head_(x, yy, BW, "At home and away");
        for (int i = 0; i < n; i++) {
            const struct row *r = &W.club[t[i]].t;
            strip(x, yy + 13 + i * 10, BW, i, t[i] == W.me);
            little_shirt(x + 28, yy + 14 + i * 10, kit_of(t[i])), text(x + 41, yy + 14 + i * 10, cl(t[i]), WHITE);
            for (int k = 0; k < 2; k++)
                ksnprintf(s, sizeof s, "%s  %d-%d-%d  %d:%d", k ? "Away" : "Home", r->w[k], r->d[k], r->l[k], r->f[k], r->a[k]), text(x + 134 + k * 120, yy + 14 + i * 10, s, k ? GREY3 : GREY4);
        }
    }
}
static void draw_cups(void)
{
    int comp = lim(see.comp, C_FA, C_CWC), n = 0;
    see.round = lim(see.round, 0, f_cup[comp].n - 1);
    arrows(I_COMP, BX, BY, 190, f_comp[comp]), arrows(I_ROUND, BX + 196, BY, BW - 196, f_round_name(comp, see.round));
    int y = BY + 16;
    panel_(BX, y, BW, BH - 16, 0);
    char s[90];
    const struct champs *was = &W.champs[MAX(W.nchamps - 1, 0)], *now = &W.champs[MIN(W.nchamps, 39)];
    int holder = now->cup[comp] != FREE ? now->cup[comp] : was->cup[comp];
    ksnprintf(s, sizeof s, now->cup[comp] != FREE ? "Won by %s" : "Holders: %s", clubname(holder));
    head_(BX, y, BW, s);
    if (comp == C_EC && see.round == 1 && W.groups_on) {
        for (int g = 0; g < 4; g++) {
            uint8_t o[4];
            f_group_order(g, o);
            int x = BX + 4 + (g & 1) * 193, yy = y + 20 + g / 2 * 66;
            ksnprintf(s, sizeof s, "Group %c", 'A' + g), text(x + 2, yy, s, GOLD), right(x + 186, yy, "P  F-A  Pts", GREY2);
            for (int i = 0; i < 4; i++) {
                const struct row *r = &W.gt[o[i]];
                int c = W.group[o[i]];
                strip(x, yy + 10 + i * 10, 188, i, c == W.me);
                if (i < 2)
                    box(x, yy + 10 + i * 10, 2, 9, GREEN);
                little_shirt(x + 5, yy + 11 + i * 10, kit_of(c)), text(x + 18, yy + 11 + i * 10, cl(c), WHITE);
                ksnprintf(s, sizeof s, "%d  %d-%d  %d", f_played(r), f_for(r), f_against(r), f_points(r)), right(x + 184, yy + 11 + i * 10, s, GREY4);
                button_at(I_CLUB, c, x, yy + 10 + i * 10, 188, 10);
            }
        }
        for (int i = 0; i < W.ngames; i++)      /* and our own games in it, or the last played */
            if (W.game[i].comp == comp && W.game[i].round == 1 && (W.me != FREE && f_still_in(C_EC, W.me) ? W.game[i].home == W.me || W.game[i].away == W.me : W.game[i].slot >= W.slot - 6 && W.game[i].slot < W.slot + 4))
                some[n++] = (uint16_t)i;
        see.top = 0;
        list_at(BX, y + 156, BW, 10, some, n, false);
        return;
    }
    for (int i = 0; i < W.ngames; i++)
        if (W.game[i].comp == comp && W.game[i].round == see.round)
            some[n++] = (uint16_t)i;
    scroller(BX + BW - 34, y + 1, n, 25);
    if (!n) {
        const struct cup_round *r = &f_cup[comp].r[see.round];
        centre(BX + BW / 2, y + 60, "Not drawn yet.", GREY3);
        ksnprintf(s, sizeof s, "To be played about %s.", date_of(f_slot_day(r->s1), true)), centre(BX + BW / 2, y + 74, s, GREY2);
    }
    list_at(BX, y + 13, BW, 25, some, n, false);
}

/* ---- who does best ---- */
static int best_of(int what, int div, int most)         /* into found[] */
{
    static int key[60];
    int n = 0;
    for (int i = 0; i < MEN; i++) {
        const struct man *m = &W.man[i];
        if (!m->last || m->club >= CLUBS || W.club[m->club].div != div)
            continue;
        int v = what == 0 ? m->lgoals * 100 - m->apps - m->subs : what == 1 ? (m->apps + m->subs >= MAX(W.slot / 5, 3) ? f_avg(m) * 100 + m->apps : 0) : what == 2 ? m->helps * 100 - m->apps : (m->booked + 3 * m->off) * 100;
        if (v <= 0)
            continue;
        int k = n < most ? n++ : most;
        for (; k && key[k - 1] < v; k--)
            if (k < most)
                key[k] = key[k - 1], found[k] = found[k - 1];
        if (k < most)
            key[k] = v, found[k] = (uint16_t)i;
    }
    return n;
}
static void draw_stats(void)
{
    static const char *const t[4] = { "Goals", "Marks", "Assists", "Cards" };
    tabs(BX, BY, 4, t, 56);
    arrows(I_DIV, BX + 240, BY, BW - 240, f_div[see.div % DIVS]);
    int y = BY + 16, n = best_of(see.tab, see.div % DIVS, 25);
    panel_(BX, y, BW, BH - 16, 0), head_(BX, y, BW, "Player");
    text(BX + 150, y + 2, "Club", GREY4), right(BX + 300, y + 2, "Games", GREY4), right(BX + 370, y + 2, see.tab == 0 ? "League goals" : t[see.tab], GREY4);
    if (!n)
        centre(BX + BW / 2, y + 60, "It is too soon to say.", GREY2);
    for (int i = 0; i < n; i++) {
        const struct man *m = &W.man[found[i]];
        int yy = y + 13 + i * 10;
        char s[24];
        strip(BX, yy, BW, i, m->club == W.me);
        right(BX + 17, yy + 1, num(i + 1), GREY3), text_in(BX + 24, yy + 1, 122, mname(found[i]), WHITE), little_shirt(BX + 150, yy + 1, kit_of(m->club)), text(BX + 163, yy + 1, cl(m->club), GREY4), right(BX + 296, yy + 1, num(m->apps + m->subs), GREY4);
        if (see.tab == 1)
            ksnprintf(s, sizeof s, "%d.%d", f_avg(m) / 10, f_avg(m) % 10);
        else if (see.tab == 3)
            ksnprintf(s, sizeof s, "%d + %d off", m->booked, m->off);
        else
            ksnprintf(s, sizeof s, "%d", see.tab == 0 ? m->lgoals : m->helps);
        right(BX + 366, yy + 1, s, GOLD);
        button_at(I_MAN, found[i], BX, yy, BW, 10);
    }
}

/* ---- the market ---- */
static const char *const where_name[6] = { "Anybody", "For sale", "For loan", "No club", "Short list", "Contract ending" };
static const int32_t most_price[9] = { 0, 10000, 50000, 100000, 250000, 500000, 1000000, 3000000, 8000000 };
static void look_about(void)            /* into found[], the best first */
{
    static int key[400];
    nfound = 0;
    for (int i = 0; i < MEN; i++) {
        const struct man *m = &W.man[i];
        if (!m->last || (m->club == W.me && W.me != FREE) || (see.f_role && !(m->pos >> (see.f_role - 1) & 1)))
            continue;
        int w = see.f_where, g = guess(i);
        if ((w == 1 && !(m->flags & T_LISTED)) || (w == 2 && !(m->flags & T_LOANS)) || (w == 3 && m->club != FREE) || (w == 4 && !(m->flags & T_WATCH)) || (w == 5 && (m->club == FREE || m->until + 90 > W.year + 1)))
            continue;
        if ((w == 1 || w == 2) && m->club == FREE)
            continue;
        if (see.f_age && f_age(m) > (int[]){ 0, 19, 21, 24, 28, 32 }[see.f_age])
            continue;
        if (see.f_good && g < 20 + see.f_good * 10)
            continue;
        if (see.f_price && f_price(i) > most_price[see.f_price])
            continue;
        int v = see.sort == 1 ? 100 - f_age(m) : see.sort == 2 ? -(int)(f_value(m) / 100) : g, k = nfound < 400 ? nfound++ : 400;
        for (; k && key[k - 1] < v; k--)
            if (k < 400)
                key[k] = key[k - 1], found[k] = found[k - 1];
        if (k < 400)
            key[k] = v, found[k] = (uint16_t)i;
    }
}
static void draw_market(void)
{
    char s[80];
    int x = BX, y = BY;
    static const char *const label[5] = { "Plays", "Up to age", "Costs at most", "Ability", "Who" };
    panel_(x, y, BW, 34, 0);
    for (int i = 0; i < 5; i++) {
        int bx = x + 4 + i * 77;
        text(bx, y + 4, label[i], GREY3);
        push(I_FILTER, i, bx, y + 14, 74, 15, "", PLAIN);
        static const uint8_t ages[6] = { 0, 19, 21, 24, 28, 32 };
        if (i == 0)
            ksnprintf(s, sizeof s, "%s", see.f_role ? f_role_long[see.f_role - 1] : "Anywhere");
        else if (i == 1)
            ksnprintf(s, sizeof s, see.f_age ? "%d" : "Any age", ages[see.f_age]);
        else if (i == 2)
            ksnprintf(s, sizeof s, "%s", see.f_price ? cash(most_price[see.f_price]) : "Any price");
        else if (i == 3)
            ksnprintf(s, sizeof s, see.f_good ? "%d or more" : "Any", 20 + see.f_good * 10);
        else
            ksnprintf(s, sizeof s, "%s", where_name[see.f_where]);
        text_in(bx + 4, y + 18, 68, s, WHITE);
    }
    y += 38;
    look_about();
    int rows = 21;
    panel_(x, y, BW, 13 + rows * 10 + 2, "Name");
    text(x + 118, y + 2, "Age", see.sort == 1 ? GOLD : GREY4), button_at(I_SORT, 1, x + 114, y, 26, 12), text(x + 142, y + 2, "Ability", see.sort == 0 ? GOLD : GREY4), button_at(I_SORT, 0, x + 140, y, 40, 12);
    text(x + 188, y + 2, "Club", GREY4), right(x + 314, y + 2, "Value", see.sort == 2 ? GOLD : GREY4), button_at(I_SORT, 2, x + 286, y, 34, 12);
    scroller(x + BW - 34, y + 1, nfound, rows);
    for (int r = 0; r < rows && see.top + r < nfound; r++) {
        int i = found[see.top + r], yy = y + 13 + r * 10, c;
        const struct man *m = &W.man[i];
        strip(x, yy, BW, r, over_row(I_MAN, i));
        role_tag(x + 2, yy, f_main(m)), text_in(x + 20, yy + 1, 96, mname(i), WHITE), text(x + 120, yy + 1, num(f_age(m)), GREY4), tile(x + 143, yy, 24, how_good(i), guess(i));
        m->club < CLUBS ? little_shirt(x + 176, yy + 1, kit_of(m->club)) : (void)0, text(x + 188, yy + 1, m->club == FREE ? "-" : cl(m->club), GREY4), right(x + 314, yy + 1, cash(f_value(m)), GREY4);
        const char *st = state_of(m, &c);
        text_in(x + 322, yy + 1, 60, m->flags & T_WATCH && !*st ? "Short list" : st, *st ? c : SKY);
        button_at(I_MAN, i, x, yy, BW, 10);
    }
    if (!nfound)
        centre(x + BW / 2, y + 60, "Nobody like that.", GREY2);
    ksnprintf(s, sizeof s, nfound == 400 ? "The best 400 are shown." : "%d found.", nfound);
    text(x + 4, BY + BH - 11, s, GREY2);
    if (W.me != FREE)
        ksnprintf(s, sizeof s, f_window() ? "To spend: %s" : "The market is closed until the summer.", cash(MAX(W.fund, 0))), right(x + BW - 4, BY + BH - 11, s, GOLD);
}

/* ---- staff ---- */
static void draw_staff(void)
{
    static const char *const use[JOBS] = { "picks the side when asked", "makes the squad better, sooner", "mends the injured, sooner", "brings on the boys", "looks for players for you", "watches players for you" };
    int x = BX, y = BY;
    char s[80];
    panel_(x, y, BW, 13 + JOBS * 12 + 2, "Who works for you");
    right(x + 310, y + 2, "Wage", GREY4);
    for (int j = 0; j < JOBS; j++) {
        const struct helper *h = &W.staff[j];
        int yy = y + 13 + j * 12;
        box(x, yy, BW, 12, see.job == j ? SEA : j & 1 ? NAVY2 : NAVY);
        text(x + 4, yy + 2, f_job[j], GOLD);
        if (h->good) {
            ksnprintf(s, sizeof s, "%s %s, %d", fd_pool + h->first, fd_pool + h->last, h->age), text_in(x + 96, yy + 2, 124, s, WHITE), stars(x + 226, yy + 3, h->good, 20), right(x + 310, yy + 2, cash(h->wage), GREY4);
        } else {
            text(x + 96, yy + 2, "nobody", GREY2), text_in(x + 140, yy + 2, 180, use[j], GREY2);
        }
        button_at(I_JOB, j, x, yy, BW, 12);
    }
    y += 13 + JOBS * 12 + 6;
    ksnprintf(s, sizeof s, "Looking for work: hire one as %s", f_job[see.job]);
    panel_(x, y, BW, 13 + 14 * 10 + 2, s);
    for (int i = 0; i < 14; i++) {
        const struct helper *h = &W.wanted[i];
        int yy = y + 13 + i * 10;
        strip(x, yy, BW, i, over_row(I_HIRE, i) && h->good);
        if (!h->good)
            continue;
        ksnprintf(s, sizeof s, "%s %s, %d", fd_pool + h->first, fd_pool + h->last, h->age), text(x + 4, yy + 1, s, WHITE), stars(x + 226, yy + 2, h->good, 20), right(x + 310, yy + 1, cash(h->wage), GREY4), fade(2 * x + 674, 2 * yy + 1, 52, 17, 0x1c7c38, 0x14582a), text(x + 341, yy + 1, "Hire", WHITE);
        button_at(I_HIRE, i, x, yy, BW, 10);
    }
    y += 13 + 14 * 10 + 6;
    panel_(x, y, BW, BY + BH - y, 0);
    text(x + 4, y + 8, "Chief scout, find", GREY4), push(I_SEND, 1, x + 92, y + 4, 72, 14, f_role_long[W.find_role % ROLES], PLAIN), text(x + 170, y + 8, "for", GREY4);
    push(I_SEND, 2, x + 190, y + 4, 60, 14, cash(MAX(W.find_most, 10000)), PLAIN), text(x + 256, y + 8, "or less.", GREY4);
    push(I_SEND, 0, x + BW - 84, y + 4, 80, 14, W.find_left ? "He is away" : "Send him", W.find_left || !W.staff[J_SCOUT].good ? FAINT : GO);
}

/* ---- money and the ground ---- */
static int32_t bank_most(void) { return f_worth(W.club[W.me].rep) * 200 + 50000; }
static void draw_money(void)
{
    int x = BX, y = BY;
    char s[80];
    panel_(x, y, BW, 13 + 9 * 10 + 14, "Money in");
    right(x + 128, y + 2, "This year", GREY4), right(x + 188, y + 2, "Last", GREY4), text(x + 200, y + 2, "Money out", WHITE), right(x + 326, y + 2, "This year", GREY4), right(x + 384, y + 2, "Last", GREY4);
    int32_t sum[2][2] = { { 0 } };
    for (int i = 0; i < 8; i++) {
        int yy = y + 13 + i * 10;
        strip(x, yy, BW, i, false);
        for (int side = 0; side < 2; side++) {
            int k = side ? i : K_GATE + i, bx = x + side * 196;
            text(bx + 4, yy + 1, f_kind[k], GREY4), right(bx + 128, yy + 1, num(W.book[0][k]), WHITE), right(bx + 188, yy + 1, num(W.book[1][k]), GREY2);
            sum[side][0] += W.book[0][k], sum[side][1] += W.book[1][k];
        }
    }
    int yy = y + 96;
    box(x, yy, BW, 1, SLATE);
    for (int side = 0; side < 2; side++)
        text(x + side * 196 + 4, yy + 4, "In all", GOLD), right(x + side * 196 + 128, yy + 4, num(sum[side][0]), GOLD), right(x + side * 196 + 188, yy + 4, num(sum[side][1]), GREY3);
    y += 121;
    panel_(x, y, 190, 96, "In the bank, week by week");
    int lo = 65535, hi = 0;
    for (int i = 0; i < W.ngraph; i++)
        lo = MIN(lo, W.graph[i]), hi = MAX(hi, W.graph[i]);
    lo = MIN(lo, 10000), hi = MAX(hi, lo + 100);
    int zero = y + 90 - (10000 - lo) * 70 / (hi - lo);
    box(x + 5, zero, 180, 1, SLATE);
    for (int i = 0; i < W.ngraph; i++) {
        int v = y + 90 - (W.graph[i] - lo) * 70 / (hi - lo);
        box(x + 5 + i * 3, MIN(v, zero), 2, ABS(v - zero) + 1, W.graph[i] >= 10000 ? GREEN2 : RED2), box(x + 5 + i * 3, v, 2, 1, W.graph[i] >= 10000 ? GREEN : RED);
    }
    int x2 = x + 194, w2 = BW - 194;
    panel_(x2, y, w2, 96, "The club");
    static const char *const lab[6] = { "In the bank", "To spend on players", "Wages, a week", "Owed to the bank", "Sponsor", "Usual crowd" };
    for (int i = 0; i < 6; i++) {
        text(x2 + 5, y + 16 + i * 12, lab[i], GREY4);
        right(x2 + w2 - 6, y + 16 + i * 12, i == 0 ? cash(W.club[W.me].money) : i == 1 ? cash(MAX(W.fund, 0)) : i == 2 ? cash(f_wage_bill(W.me)) : i == 3 ? cash(W.debt) : i == 4 ? f_sponsors[W.sponsor % 12] : W.club[W.me].gate_n ? num((int)(W.club[W.me].gate_sum / W.club[W.me].gate_n) * 10) : "-", i == 3 && W.debt ? RED : WHITE);
    }
    y += 100;
    panel_(x, y, BW, BY + BH - y, 0);
    text(x + 6, y + 9, "A ticket costs", GREY4), push(I_TICKET, -1, x + 92, y + 5, 16, 14, "-", PLAIN), push(I_TICKET, 1, x + 146, y + 5, 16, 14, "+", PLAIN);
    ksnprintf(s, sizeof s, "~%d", W.ticket), centre(x + 127, y + 9, s, GOLD);
    int fair = 5 + W.club[W.me].rep / 8;
    text(x + 172, y + 9, W.ticket > fair + 2 ? "The supporters are grumbling about it." : W.ticket < fair - 2 ? "The supporters think it a bargain." : "The supporters think it about right.", GREY2);
    int32_t step = f_round(bank_most() / 5);
    text(x + 6, y + 29, "The bank", GREY4);
    ksnprintf(s, sizeof s, "Borrow %s", cash(step)), push(I_BANK, 1, x + 92, y + 25, 110, 14, s, W.debt + step <= bank_most() ? PLAIN : FAINT);
    ksnprintf(s, sizeof s, "Pay back %s", cash(MIN(step, W.debt))), push(I_BANK, -1, x + 206, y + 25, 110, 14, s, W.debt && W.club[W.me].money > MIN(step, W.debt) ? PLAIN : FAINT);
    text(x + 6, y + 47, "Loans cost about 10 per cent a year and are paid back every week.", GREY2);
}
static void draw_ground(void)
{
    int x = BX, y = BY, seats = 0;
    char s[90];
    const struct club *k = &W.club[W.me];
    ground_at(x, y, BW, 118, W.stands, k->holds, kit_of(W.me), 45);
    line_box(2 * x - 2, 2 * y - 2, 2 * BW + 4, 240, 0x05070c);
    for (int i = 0; i < 4; i++)
        seats += W.stands[i].seats ? W.stands[i].holds : 0;
    if (seats >= k->holds)
        ksnprintf(s, sizeof s, "%s: %s, all of them seats", club_[W.me].ground, num(k->holds * 100));
    else
        ksnprintf(s, sizeof s, "%s: %s, and %s of them seats", club_[W.me].ground, num(k->holds * 100), num(seats * 100));
    fade(2 * x, 2 * y + 2, 2 * width(s) + 20, 24, 0x0a1228, 0x0a1228), fade(2 * x, 2 * y + 2, 5, 24, 0xffe63c, 0xc89010), text(x + 6, y + 4, s, WHITE);
    y += 122;
    panel_(x, y, BW, BY + BH - y, "What could be done");
    right(x + 288, y + 2, "Cost", GREY4);
    for (int i = 0; i < WORKS_; i++) {
        int yy = y + 13 + i * 16, left = W.building[i] & 127;
        box(x, yy, BW, 16, i & 1 ? NAVY2 : NAVY);
        text(x + 5, yy + 4, f_work[i], WHITE);
        if (i < 4)
            ksnprintf(s, sizeof s, "%s, %s%s", num(W.stands[i].holds * 100), W.stands[i].seats ? "seats" : "standing", W.stands[i].roof ? ", roof" : ""), text(x + 92, yy + 4, s, GREY3);
        else
            stars(x + 92, yy + 5, W.level[i], 5);
        if (left) {
            ksnprintf(s, sizeof s, "Builders in: %s", halves(left)), text(x + 210, yy + 4, s, GOLD);
            continue;
        }
        bool can = i < 4 ? W.stands[i].holds < 250 : W.level[i] < 5;
        int32_t c1 = f_cost_of(i), c2 = i < 4 ? f_cost_better(i) : 0;
        if (can)
            right(x + 288, yy + 4, cash(c1), c1 <= k->money ? GREY4 : RED), push(I_BUILD, i, x + 294, yy + 1, 44, 14, i < 4 ? "+1,000" : "Better", c1 <= k->money ? PLAIN : FAINT);
        if (c2)
            ksnprintf(s, sizeof s, "%s", W.stands[i].seats ? "Roof" : "Seats"), push(I_BETTER, i, x + 341, yy + 1, 44, 14, s, c2 <= k->money ? PLAIN : FAINT);
    }
}

/* ---- clubs and managers ---- */
static void draw_club(void)
{
    int c = lim(see.club, 0, CLUBS - 1), x = BX, y = BY;
    const struct club *k = &W.club[c];
    const struct about *a = &club_[c];
    char s[120];
    static const char *const t[4] = { "Players", "Games", "The ground", "All clubs" };
    tabs(x, y, 4, t, 76);
    if (see.nback)
        push(I_BACK, 0, x + BW - 60, y, 60, 13, "Back", PLAIN);
    y += 16;
    if (see.tab == 3) {
        panel_(x, y, BW, BH - 16, 0);
        arrows(I_DIV, x + 4, y + 4, 150, f_div[see.div]);
        int n = 0;
        for (int i = 0; i < CLUBS; i++)
            if (W.club[i].div == see.div) {
                int bx = x + 4 + n % 3 * 128, by = y + 24 + n / 3 * 14;
                push(I_CLUB, i, bx, by, 125, 13, "", PLAIN), little_shirt(bx + 4, by + 3, kit_of(i)), text(bx + 18, by + 3, cl(i), WHITE), n++;
            }
        return;
    }
    panel_(x, y, BW, 60, a->name);
    great_shirt(x + 4, y + 23, kit_of(c), 0);
    ksnprintf(s, sizeof s, "%s. %s, %s, holds %s.", a->nick, a->ground, a->land, num(k->holds * 100)), text_in(x + 34, y + 17, BW - 90, s, WHITE);
    if (c < BRITISH)
        ksnprintf(s, sizeof s, "Manager: %s", c == W.me ? user() : k->boss == FREE ? "nobody yet" : bname(k->boss)), text(x + 34, y + 29, s, GREY4), ksnprintf(s, sizeof s, "%s: %s now; %s last season", f_div[k->div], nth(MAX(f_place(c), 1)), nth(MAX(k->was, 1))), text(x + 34, y + 41, s, GREY4);
    else
        text(x + 34, y + 29, "One of the great clubs of Europe.", GREY4);
    stars(x + BW - 42, y + 17, k->rep - 25, 65);
    form_(x + BW - 54, y + 41, k->form);
    y += 64;
    panel_(x, y, BW, BY + BH - y, 0);
    if (see.tab == 0) {
        squad_of(c, x, y, BW, 18, 1);
    } else if (see.tab == 1) {
        int n = games_of(c), me = W.me;
        head_(x, y, BW, "Played and to play"), scroller(x + BW - 34, y + 1, n, 18);
        (void)me;
        list_at(x, y + 13, BW, 18, some, n, false);
    } else {
        ground_at(x, y, BW, BY + BH - y, c == W.me ? W.stands : 0, k->holds, kit_of(c), lim(k->fans * 100 / MAX(k->holds * 10, 1), 5, 100));
        ksnprintf(s, sizeof s, "%s: about %s usually come.", a->ground, num(k->fans * 10)), box(x, y + 2, width(s) + 10, 12, INK), text(x + 5, y + 4, s, WHITE);
    }
}
static void draw_boss(void)
{
    static const char *const t[3] = { "You", "Jobs", "Champions" };
    int x = BX, y = BY + 16;
    char s[120];
    tabs(x, BY, 3, t, 80);
    if (see.tab == 0) {
        panel_(x, y, BW, 74, user());
        static const char *const lab[3] = { "The board", "The supporters", "Your name in the game" };
        int v[3] = { W.board, W.me != FREE ? W.club[W.me].mood : 0, W.rep };
        for (int i = W.me == FREE ? 2 : 0; i < 3; i++)
            text(x + 6, y + 17 + i * 11, lab[i], GREY4), meter(x + 118, y + 18 + i * 11, 100, v[i], 100, v[i] > 50 ? GREEN : v[i] > 25 ? GOLD : RED),
                text(x + 224, y + 17 + i * 11, i == 2 ? (v[i] > 80 ? "known everywhere" : v[i] > 60 ? "well thought of" : v[i] > 45 ? "getting about" : "who?") : v[i] > 75 ? "delighted" : v[i] > 50 ? "content" : v[i] > 25 ? "uneasy" : "angry", GREY3);
        ksnprintf(s, sizeof s, "Won %d, drew %d, lost %d. %d league title%s, %d cup%s.", W.won, W.drew, W.lost, W.titles_won, W.titles_won == 1 ? "" : "s", W.cups_won, W.cups_won == 1 ? "" : "s"), text(x + 6, y + 52, s, WHITE);
        if (W.me != FREE)
            ksnprintf(s, sizeof s, "The board hopes for %s in the %s this season.", nth(W.club[W.me].target), f_div[W.club[W.me].div]), text(x + 6, y + 62, s, GREY3), push(I_RESIGN, 0, x + BW - 66, y + 56, 60, 14, "Resign", STOP);
        y += 78;
        panel_(x, y, BW, BY + BH - y, "The years so far");
        text(x + 170, y + 2, "League", GREY4), right(x + 330, y + 2, "W-D-L", GREY4);
        if (!W.npast)
            text(x + 6, y + 18, "This is the first.", GREY2);
        scroller(x + BW - 34, y + 1, W.npast, 16);
        for (int r = 0; r < 16 && see.top + r < W.npast; r++) {
            const struct past *p = &W.past[W.npast - 1 - see.top - r];
            int yy = y + 13 + r * 10;
            strip(x, yy, BW, r, false);
            ksnprintf(s, sizeof s, "%d-%02d", 1900 + p->year, (p->year + 1) % 100), text(x + 4, yy + 1, s, GREY3), text(x + 50, yy + 1, cl(p->club), WHITE);
            ksnprintf(s, sizeof s, "%s, %s", nth(p->place), f_div[p->div]), text(x + 150, yy + 1, s, p->place == 1 ? GOLD : GREY4), ksnprintf(s, sizeof s, "%d-%d-%d", p->w, p->d, p->l), right(x + 330, yy + 1, s, GREY4);
            int cups = 0;
            for (int c = 0; c < COMPS; c++)
                cups += p->cups >> c & 1;
            for (int c = 0; c < COMPS && cups; c++)
                if (p->cups >> c & 1 && cups == 1)
                    text_in(x + 336, yy + 1, 52, f_comp[c], GOLD);
            if (cups > 1)
                ksnprintf(s, sizeof s, "%d cups", cups), text(x + 336, yy + 1, s, GOLD);
        }
    } else if (see.tab == 1) {
        panel_(x, y, BW, BH - 16, "Clubs without a manager");
        int n = 0;
        for (int k = 0; k < 12; k++) {
            int c = W.jobs[k], yy = y + 16 + n * 17;
            if (c >= CLUBS)
                continue;
            n++;
            little_shirt(x + 6, yy + 3, kit_of(c)), text(x + 22, yy + 3, clubname(c), WHITE), text(x + 176, yy + 3, f_div[W.club[c].div % 10], GREY3), text(x + 262, yy + 3, nth(MAX(f_place(c), 1)), GREY3);
            button_at(I_CLUB, c, x, yy, 280, 15);
            push(I_APPLY, k, x + 294, yy, 88, 14, W.applied[k] == 0 ? "Apply" : W.applied[k] == 1 ? "Waiting" : W.applied[k] == 2 ? "They said no" : "Offered", W.applied[k] || c == W.me ? FAINT : GO);
        }
        if (!n)
            text(x + 6, y + 20, "Every club has somebody, for now.", GREY2);
    } else {
        panel_(x, y, BW, BH - 16, 0);
        int k = W.nchamps - 1 - lim(see.top, 0, MAX(W.nchamps - 1, 0));
        const struct champs *h = &W.champs[MAX(k, 0)];
        ksnprintf(s, sizeof s, "Champions of %d-%02d", 1900 + h->year, (h->year + 1) % 100), head_(x, y, BW, s);
        push(I_SCROLL, 1, x + BW - 34, y + 1, 15, 10, "<", see.top < W.nchamps - 1 ? PLAIN : FAINT), push(I_SCROLL, -1, x + BW - 18, y + 1, 15, 10, ">", see.top > 0 ? PLAIN : FAINT);
        for (int i = 0; i < DIVS + 9; i++) {
            int c = i < DIVS ? h->league[i] : h->cup[i - DIVS + 1], yy = y + 15 + i * 13;
            box(x, yy - 1, BW, 13, i & 1 ? NAVY2 : NAVY);
            text(x + 6, yy + 2, i < DIVS ? f_div[i] : f_comp[i - DIVS + 1], GREY4);
            if (c < CLUBS)
                little_shirt(x + 170, yy + 1, kit_of(c)), text(x + 186, yy + 2, clubname(c), c == W.me ? GOLD : WHITE), button_at(I_CLUB, c, x, yy - 1, BW, 13);
        }
    }
}

/* ---- the match ---- */
static void line_say(const char *s, int min, int colour)
{
    if (!*s)
        return;
    if (nlines == 60)
        memmove(lines, lines + 1, sizeof lines - sizeof *lines), nlines--;
    ksnprintf(lines[nlines].s, sizeof lines->s, "%s", s), lines[nlines].min = (uint8_t)min, lines[nlines++].colour = (uint8_t)colour;
}
static int my_side(void) { return live.s[0].human ? 0 : live.s[1].human ? 1 : 0; }
static void to_match(int game)
{
    f_others();
    f_start(&live, game, false);
    field_new(&live);
    seen_ev = wait_ = shown_h = shown_a = pens_h = pens_a = flash_at = nlines = nscorers = big_for = lead_ = bar_flash = talk_due = kick_next = ntrend = 0, bar_side = 2, bar_[0] = 0, playing = true, kicked = over = paused = false;
    see.screen = S_LIVE, see.panel = 0, see.off = see.on = -1, see.nback = 0, see.deal = DEAL_NONE;
}
static bool shows(const struct event *e)        /* worth a pause before it */
{
    return e->who >= 0 && (e->kind == EV_GOAL || e->kind == EV_PEN_GOAL || e->kind == EV_PEN_MISS || e->kind == EV_SHOOT_IN || e->kind == EV_SHOOT_OUT || e->kind == EV_SAVE || e->kind == EV_WIDE || e->kind == EV_POST || e->kind == EV_BLOCK || e->kind == EV_OFFSIDE);
}
static void lead_in(const struct event *e)      /* the words before we know */
{
    static const char *const open_[10] = { "%s come forward...", "%s win it in midfield...", "%s work it down the left...", "%s work it down the right...", "%s look for a way through...", "%s push men up...", "%s break quickly...", "Here come %s...", "%s keep the ball...", "A chance for %s..." };
    const char *nm = f_last(&W.man[live.s[e->side].p[e->who].man]);
    if (e->kind == EV_PEN_GOAL || e->kind == EV_PEN_MISS || e->kind == EV_SHOOT_IN || e->kind == EV_SHOOT_OUT)
        ksnprintf(bar_, sizeof bar_, "%s puts the ball on the spot...", nm);
    else
        ksnprintf(bar_, sizeof bar_, open_[vr(10)], cl(live.s[e->side].club));
    bar_side = e->side;
}
static void trend_by(int side, int v) { if (ntrend) trend[ntrend - 1] = (int8_t)lim(trend[ntrend - 1] + (side ? -v : v), -60, 60); }
static void reveal(const struct event *e)
{
    char t[110];
    f_say(&live, e, t, sizeof t);
    bool goal = e->kind == EV_GOAL || e->kind == EV_PEN_GOAL, ours = live.s[e->side].human;
    line_say(t, e->min, goal ? (ours ? GREEN : ORANGE) : e->kind == EV_RED ? RED : e->kind == EV_YELLOW ? GOLD : e->kind == EV_HURT || e->kind == EV_SUB ? SKY : e->kind == EV_HALF || e->kind == EV_FULL ? WHITE : GREY4);
    ksnprintf(bar_, sizeof bar_, "%s", t), bar_side = e->who >= 0 ? e->side : 2;
    if (goal) {
        bar_flash = 40;
        shown_h = e->h, shown_a = e->a, big_for = 26;
        if (nscorers < 40)
            scorers[nscorers].man = live.s[e->side].p[e->who].man, scorers[nscorers].side = e->side, scorers[nscorers].min = e->min, scorers[nscorers++].pen = e->kind == EV_PEN_GOAL;
        v_sound(ours || e->side == 0 ? V_ROAR : V_GROAN);
    } else if (e->kind == EV_SHOOT_IN) {
        e->side ? pens_a++ : pens_h++, v_sound(V_ROAR);
    } else if (e->kind == EV_POST || e->kind == EV_PEN_MISS || e->kind == EV_SHOOT_OUT || e->kind == EV_SAVE || (e->kind == EV_WIDE && e->how != H_LONG)) {
        v_sound(V_GROAN);
    } else if (e->kind == EV_KICK || e->kind == EV_YELLOW || e->kind == EV_RED || e->kind == EV_PEN || e->kind == EV_EXTRA) {
        v_sound(V_WHISTLE);
    } else if (e->kind == EV_HALF || e->kind == EV_FULL) {
        v_sound(V_LONG);
    }
    trend_by(e->side, goal ? 26 : e->kind == EV_SAVE || e->kind == EV_POST || e->kind == EV_WIDE || e->kind == EV_BLOCK ? 12 : 0);
    if (e->kind == EV_SUB)
        field_change(&live, e->side, e->who, e->who2);
    if (e->kind == EV_HALF || e->kind == EV_EXTRA)
        talk_due = e->kind == EV_HALF && (live.s[0].human || live.s[1].human);
}
static bool acted(const struct event *e)       /* worth seeing on the pitch */
{
    return shows(e) || (e->who >= 0 && (e->kind == EV_YELLOW || e->kind == EV_RED || e->kind == EV_HURT || e->kind == EV_PEN));
}
static void cut_(void)                  /* behind the shutters: to the replay, or from it to the kick-off */
{
    if (kick_next > 0 && !field.replay && !see.no_replay && see.speed < 3 && field.goal_at > 45) {
        field.replay = 2 * (field.goal_at - 42), field.replay_end = 2 * MIN(field.goal_at + 9, field.npast - 1);
        return;
    }
    field.replay = 0;
    if (kick_next)
        line_up(&live, ABS(kick_next) - 1);
    kick_next = 0;
}
static bool settled(void)               /* what had to be seen has been; false: a cut has begun */
{
    bool tea = talk_due == 1;
    if (tea)
        talk_due = 2, see.panel = 2;
    if (kick_next) {
        if (see.view == M_PITCH && !tea) {
            field.wipe = 1;
            return false;
        }
        line_up(&live, ABS(kick_next) - 1), kick_next = 0;
    } else if (field.hold) {
        field_over(&live);
    }
    return true;
}
static void live_step(void)
{
    if (field.wipe) {
        field.frame++;
        if (++field.wipe == 8)
            cut_();
        else if (field.wipe >= 16)
            field.wipe = 0;
        return;
    }
    if (field.replay) {
        field.frame++;
        if (++field.replay >= field.replay_end || see.view != M_PITCH)
            kick_next = -ABS(kick_next), field.wipe = 1;
        return;
    }
    field_step(&live);
    if (seen_ev < live.nev) {           /* something to see, or to say */
        const struct event *e = &live.ev[seen_ev];
        bool goal = e->kind == EV_GOAL || e->kind == EV_PEN_GOAL;
        if (lead_) {
            if (--lead_ == 0) {
                reveal(e), seen_ev++, wait_ = goal ? 60 : 26;
                if (goal)
                    kick_next = -1 - !e->side;
            }
            return;
        }
        if (wait_ == -1) {              /* its move is on: it is said as the ball gets there */
            if (see.view != M_PITCH)    /* he has looked away from the pitch */
                field.nact = field.at = 0, field.who = -1, field.dead = false;
            if (field_busy() && field.at < field.tell)
                return;
            reveal(e), seen_ev++, wait_ = goal ? 64 : e->kind == EV_SHOOT_IN || e->kind == EV_SHOOT_OUT ? 34 : 26;
            if (goal)
                kick_next = 1 + !e->side;
            return;
        }
        if (wait_ > 0) {
            if (--wait_ == 0)
                settled();
            return;
        }
        if (see.view != M_PITCH && shows(e)) {
            lead_in(e), lead_ = 18;
            return;
        }
        if (see.view == M_PITCH && acted(e)) {
            field.hold = true;
            if (field_busy())           /* the pass that is on is let go through */
                return;
            if (e->kind == EV_PEN)
                field_award(e->side, e->who);
            else
                shows(e) ? field_move(&live, e) : field_foul(&live, e);
            wait_ = -1;
            return;
        }
        reveal(e), seen_ev++;
        wait_ = e->kind == EV_HALF || e->kind == EV_FULL || e->kind == EV_EXTRA || e->kind == EV_SHOOTOUT ? 40 : 10;
        if (e->kind == EV_HALF || e->kind == EV_EXTRA)
            field.ends = !field.ends, kick_next = -1 - vr(2);
        return;
    }
    if (wait_ > 0) {
        if (--wait_ == 0)
            settled();
        return;
    }
    if (live.half == OVER) {
        over = true;
        return;
    }
    f_minute(&live);
    while (flash_at < f_nflash && f_flash[flash_at].min <= live.minute)
        flash_at++;
    if (seen_ev == live.nev && live.minute % 7 == 3 && vr(3) == 0)
        line_say(f_idle(&live, (unsigned)vr(3000)), live.minute, GREY1), ksnprintf(bar_, sizeof bar_, "%s", lines[nlines - 1].s), bar_side = 2;
    if (seen_ev == live.nev)
        field_sync(&live);
    field.want = live.s[0].ball + live.s[1].ball ? vr(live.s[0].mid + live.s[1].mid) >= live.s[0].mid : 0;
    if (ntrend < 130)
        trend[ntrend] = (int8_t)(ntrend ? trend[ntrend - 1] * 6 / 8 : 0), ntrend++, trend_by(field.want, 7);
    wait_ = see.view == M_PITCH ? 12 : 7;
}
static void live_tick(void)
{
    if (!playing)
        return;
    big_for -= big_for > 0, bar_flash -= bar_flash > 0;
    if (!kicked || over || paused || see.panel)
        return;
    for (int i = 0; i < (see.speed == 3 ? 5 : see.speed) && !over && !see.panel; i++)
        live_step();
}
static void talk(int how)               /* what the manager says at half-time: 0 praise, 1 patience, 2 a roasting, 3 nothing */
{
    static const char *const did[4] = { "You could hear a pin drop. They go out in silence.", "That got through to them. They can't wait to get out there.", "They nod, and look for their boots.", "Wrong thing to say. One or two heads have gone down." };
    int us = my_side(), lead = live.score[us] - live.score[!us], by = 0;
    switch (how) {
    case 0: by = lead > 0 ? 3 : lead == 0 ? 1 : -3; break;
    case 1: by = lead == 0 || lead == -1 ? 2 : lead > 0 ? 1 : -2; break;
    case 2: by = lead < -1 ? 3 : lead < 0 ? 4 : lead == 0 ? vr(5) - 1 : -3; break;
    }
    if (how < 3 && vr(6) == 0)          /* you never know with them */
        by = -by / 2;
    live.s[us].talk = by, f_weigh(&live, us), see.panel = talk_due = 0;
    ksnprintf(bar_, sizeof bar_, "%s", did[how == 3 ? 0 : by >= 2 ? 1 : by >= 0 ? 2 : 3]), bar_side = 2;
    line_say(bar_, 45, SKY);
}
static void live_skip(void)             /* to the end, at once */
{
    while (live.half != OVER)
        f_minute(&live);
    while (seen_ev < live.nev) {
        const struct event *e = &live.ev[seen_ev++];
        char t[110];
        f_say(&live, e, t, sizeof t);
        line_say(t, e->min, e->kind == EV_GOAL || e->kind == EV_PEN_GOAL ? GREEN : GREY4);
        if ((e->kind == EV_GOAL || e->kind == EV_PEN_GOAL) && nscorers < 40)
            scorers[nscorers].man = live.s[e->side].p[e->who].man, scorers[nscorers].side = e->side, scorers[nscorers].min = e->min, scorers[nscorers++].pen = e->kind == EV_PEN_GOAL;
    }
    ksnprintf(bar_, sizeof bar_, "%s", nlines ? lines[nlines - 1].s : ""), bar_side = 2, lead_ = 0;
    shown_h = live.score[0], shown_a = live.score[1], pens_h = live.kicks[0], pens_a = live.kicks[1], flash_at = f_nflash, kicked = over = true, wait_ = 0, see.panel = talk_due = kick_next = 0, field.party = false, field.replay = field.wipe = 0;
    v_sound(V_LONG);
}
static void scorers_at(int x, int y, int w, int side, int c);
static void score_board(void)           /* 52 high: the two of them, the score, the minute, and who scored */
{
    char s[90];
    const struct game *f = &W.game[live.game];
    if (see.screen != S_LIVE || see.view != M_PITCH)
        backdrop(B_NIGHT, live.s[0].club);
    fade(0, 0, PW, 104, 0x101830, 0x060a16), fill(0, 103, PW, 1, INK);
    fade(0, 0, PW, 22, 0x2c4070, 0x1a2747), text(6, 2, comp_of(f), WHITE);
    ksnprintf(s, sizeof s, "%s   -   %s   -   %s here", f->flags & G_NEUTRAL ? "Neutral ground" : club_[live.s[0].club].ground, weather(&live), num(live.gate * 10)), right(SW_ - 6, 2, s, SKY);
    for (int k = 0; k < 2; k++) {
        int x = k ? 566 : 8;
        struct kit t = field.kits[k];
        const char *n = cl(live.s[k].club);
        uint32_t c = pal_[kit(t.c1, 1)], d = pal_[kit(t.c2, 1)];
        fill(x - 1, 26, 380, 46, INK), fade(x, 27, 378, 22, mix(c, 0xffffff, 40), mix(c, 0xffffff, 10)), fade(x, 49, 378, 16, c, mix(c, 0, 50)), fade(x, 65, 378, 6, d, mix(d, 0, 60));
        for (int j = 0; j < 38; j++)    /* a slash of the other colour, and the shirt on it */
            fade(k ? x + 330 - j / 2 : x + 30 - j / 2 + 18, 27 + j, 26, 1, d, d);
        shirt((k ? x + 336 : x + 8) / 2, 15, t);
        int ink = over_kit(t.c1), at = k ? x + 314 - broad(n, 2) : x + 66;
        glyphs(at + 2, 60, n, ink == INK ? 0xe0e4ec : 0x05070c, 2, 0), glyphs(at, 58, n, pal_[ink], 2, 0);
    }
    fill(390, 25, 172, 48, INK), plate(391, 26, 170, 46, 0x101418, true);
    ksnprintf(s, sizeof s, "%d - %d", shown_h, shown_a), glyphs(476 - broad(s, 2) / 2, 61, s, pal_[big_for / 3 % 2 ? WHITE : GOLD], 2, 0);
    if (live.half == SHOOTOUT || pens_h + pens_a)
        ksnprintf(s, sizeof s, "Pens %d - %d", pens_h, pens_a);
    else
        ksnprintf(s, sizeof s, over ? "Full time" : !kicked ? "Kick off" : "%d min", live.minute);
    plate(424, 74, 104, 26, 0x0a0e18, true), glyphs(476 - broad(s, 1) / 2, 95, s, pal_[WHITE], 1, 0);
    scorers_at(8, 37, 196, 0, WHITE), scorers_at(288, 37, 180, 1, WHITE);
}
static void scorers_at(int x, int y, int w, int side, int c)
{
    char s[200];
    int k = 0;
    s[0] = 0;
    for (int i = 0; i < nscorers && k < 180; i++) {
        if (scorers[i].side != side)
            continue;
        bool before = false;
        for (int j = 0; j < i; j++)
            before = before || (scorers[j].side == side && scorers[j].man == scorers[i].man);
        if (before)
            continue;
        k += ksnprintf(s + k, sizeof s - (size_t)k, "%s%s", k ? ", " : "", f_last(&W.man[scorers[i].man]));
        for (int j = i; j < nscorers && k < 180; j++)
            if (scorers[j].side == side && scorers[j].man == scorers[i].man)
                k += ksnprintf(s + k, sizeof s - (size_t)k, " %d%s", scorers[j].min, scorers[j].pen ? "p" : "");
    }
    clip(x, y, w, 14), broad(s, 0) > 2 * w ? (void)text_in(x, y + 2, w, s, c) : side ? right(x + w, y + 2, s, c) : (void)text(x, y + 2, s, c), unclip();
}
static void marks_of(int k, int x, int y, int w, bool pick)     /* one side: who is on, how they are doing */
{
    const struct side *s = &live.s[k];
    for (int i = 0; i < s->n; i++) {
        const struct player *p = &s->p[i];
        const struct man *m = f_man(p);
        int yy = y + i * 10;
        bool on = f_on(p), played = on || p->went;
        if (p->went && !p->came && i >= 11)
            continue;                   /* nobody is sitting there */
        strip(x, yy, w, i, pick && (see.off == i || see.on == i));
        if (on)
            role_tag(x + 2, yy, p->role);
        else
            text(x + 3, yy + 1, i < 11 || p->went ? "off" : "sub", GREY1);
        text_in(x + 22, yy + 1, w - 70, f_last(m), on ? WHITE : GREY2);
        if (p->yellow)
            box(x + w - 46, yy + 2, 4, 6, GOLD);
        if (p->off)
            box(x + w - 46, yy + 2, 4, 6, RED);
        if (p->goals)
            text(x + w - 56, yy + 1, num(p->goals), GREEN);
        if (played || i < 11) {
            int v = f_mark_of(&live, k, i);
            char t[8];
            ksnprintf(t, sizeof t, "%d.%d", v / 10, v % 10), right(x + w - 24, yy + 1, t, v >= 75 ? GREEN : v >= 58 ? GREY4 : ORANGE);
        }
        if (on)
            meter(x + w - 21, yy + 3, 18, p->puff, 1000, p->puff > 700 ? GREEN : p->puff > 500 ? GOLD : RED);
        if (pick)
            button_at(I_LIVEMAN, i, x, yy, w, 10);
    }
}
static void numbers_at(int y)           /* how the two compare, with bars */
{
    const struct side *a = &live.s[0], *b = &live.s[1];
    int all = MAX(a->ball + b->ball, 1), v[5][2] = { { a->ball * 100 / all, b->ball * 100 / all }, { a->shots, b->shots }, { a->target, b->target }, { a->corner, b->corner }, { a->fouls, b->fouls } };
    static const char *const lab[5] = { "Possession, per cent", "Shots", "On target", "Corners", "Fouls" };
    for (int i = 0; i < 5; i++) {
        int yy = y + i * 21, sum = MAX(v[i][0] + v[i][1], 1), l = 760 * v[i][0] / sum;
        if (!(v[i][0] + v[i][1]))
            l = 380;
        centre(SW_ / 2, yy, lab[i], GOLD), text(48, yy, num(v[i][0]), WHITE), right(SW_ - 48, yy, num(v[i][1]), WHITE);
        fill(94, 2 * yy + 21, 764, 18, INK), plate(96, 2 * yy + 23, l, 14, pal_[kit(field.kits[0].c1, 1)], false), plate(96 + l, 2 * yy + 23, 760 - l, 14, pal_[kit(field.kits[1].c1, 1)], false);
        fill(95 + l, 2 * yy + 21, 2, 18, INK);
    }
    int x0 = 96, mid = 2 * y + 262, step = 760 / 95;    /* and who has been on top, minute by minute */
    text(48, y + 105, "On top", GOLD), fill(x0 - 2, mid - 34, 764, 68, INK), fill(x0, mid, 760, 1, GREY1), fill(x0 + 45 * step, mid - 32, 1, 64, GREY1);
    for (int i = MAX(ntrend - 95, 0), n = 0; i < ntrend; i++, n++) {
        int v = lim(trend[i] * 3 / 4, -33, 33);
        fill(x0 + n * step + 1, v > 0 ? mid - v : mid + 1, step - 1, ABS(v), kit(field.kits[v < 0].c1, 1));
    }
}
static void draw_pitch(void)
{
    draw_field(&live, see.part, see.whole ? 2 : 3);
    if (big_for > 0 && !field.replay && !field.wipe) {
        int x = PW / 2 - glyphs(0, -100, "GOAL!", 0, 2, 1) / 2, y = VIEW_Y + 200;
        glyphs(x + 4, y + 4, "GOAL!", pal_[INK], 2, 1), glyphs(x, y, "GOAL!", pal_[big_for / 3 % 2 ? WHITE : GOLD], 2, 1);
    }
}
static void draw_half(void)             /* the dressing room */
{
    static const char *const say_[4] = { "\"Well done. More of the same.\"", "\"Be patient. It will come.\"", "\"You are better than this!\"", "Say nothing" };
    char s[120];
    nhot = 0;
    int us = my_side(), x = 78, w = SW_ - 156, top = 70, h = 174, lead = live.score[us] - live.score[!us];
    const struct side *a = &live.s[us], *b = &live.s[!us];
    plate(2 * x, 2 * top, 2 * w, 2 * h, 0x24304c, false), frame_(x - 1, top - 1, w + 2, h + 2, INK), head_(x + 2, top + 2, w - 4, "Half-time");
    ksnprintf(s, sizeof s, "%s %d, %s %d", cl(live.s[0].club), shown_h, cl(live.s[1].club), shown_a), big(SW_ / 2 - wide(s, 2) / 2, top + 18, s, GOLD, 2);
    ksnprintf(s, sizeof s, "Our shots: %d, theirs %d. On target: %d and %d. Our share of the ball: %d per cent.", a->shots, b->shots, a->target, b->target, a->ball * 100 / MAX(a->ball + b->ball, 1));
    centre(SW_ / 2, top + 38, s, GREY4);
    int best = -1, low = -1, tired = 0;
    for (int i = 0; i < a->n; i++) {
        if (!f_on(&a->p[i]))
            continue;
        if (best < 0 || f_mark_of(&live, us, i) > f_mark_of(&live, us, best))
            best = i;
        if (low < 0 || a->p[i].puff < a->p[low].puff)
            low = i;
        tired += a->p[i].puff < 640;
    }
    if (best >= 0 && low >= 0) {
        ksnprintf(s, sizeof s, "Your assistant: \"%s has been our best. %s %s.\"", f_last(f_man(&a->p[best])), f_last(f_man(&a->p[low])), tired ? "is blowing hard" : "has run the furthest");
        centre(SW_ / 2, top + 51, s, SKY);
    }
    centre(SW_ / 2, top + 66, lead > 0 ? "They look pleased with themselves. What do you say?" : lead < 0 ? "Nobody wants to catch your eye. What do you say?" : "They are waiting for you. What do you say?", WHITE);
    for (int i = 0; i < 4; i++)
        push(I_TALK, i, SW_ / 2 - 90, top + 80 + i * 17, 180, 15, say_[i], PLAIN);
    push(I_PANEL, 1, SW_ / 2 - 90, top + 151, 180, 15, "Change the tactics", PLAIN);
}
static void draw_live(void)
{
    static const char *const vn[MIDDLES] = { "The pitch", "Commentary", "Players", "Statistics", "Latest scores" }, *const sp[3] = { "Slow", "Quick", "Fast" };
    char s[90];
    if (see.view == M_PITCH)
        field_ready();
    score_board();
    int y = 56;
    if (see.view == M_PITCH) {
        fill(0, 494, PW, PH - 494, INK), fade(0, 495, PW, PH - 495, 0x141e38, 0x070b16);
        draw_pitch();
        button_at(I_CAMERA, 0, 0, VIEW_Y / 2, SW_, VIEW_H / 2);
    } else {
        panel_(4, y, SW_ - 8, 188, vn[see.view]);
        if (see.view == M_WORDS) {
            for (int r = 0; r < 17 && r < nlines; r++) {
                int i = nlines - 1 - r, yy = y + 14 + r * 10 + (r > 0) * 2;
                ksnprintf(s, sizeof s, "%d", lines[i].min), strip(4, yy - 1, SW_ - 8, r, false), right(24, yy, s, SKY);
                text(34, yy, lines[i].s, lines[i].colour == GREY4 ? (r ? GREY4 : WHITE) : lines[i].colour == GREY1 ? GREY3 : lines[i].colour);
            }
        } else if (see.view == M_MARKS) {
            marks_of(0, 8, y + 13, 226, false), marks_of(1, 242, y + 13, 226, false);
        } else if (see.view == M_NUMBERS) {
            numbers_at(y + 28);
        } else {
            if (!flash_at)
                centre(SW_ / 2, y + 60, f_nflash ? "No goals anywhere yet." : "Nothing else is on.", GREY3);
            for (int r = 0; r < 17 && r < flash_at; r++) {
                const struct flash *q = &f_flash[flash_at - 1 - r];
                int yy = y + 14 + r * 10;
                strip(4, yy - 1, SW_ - 8, r, false);
                ksnprintf(s, sizeof s, "%d", q->min), right(24, yy, s, SKY), right(214, yy, cl(q->game_h), WHITE), text(262, yy, cl(q->game_a), WHITE);
                ksnprintf(s, sizeof s, "%d - %d", q->h, q->a), centre(238, yy, s, GOLD);
            }
        }
    }
    /* the bar: what is being said now */
    struct kit k = bar_side < 2 ? field.kits[bar_side] : (struct kit){ 0, 5, 6, 6, 0 };
    if (bar_flash / 4 % 2)
        k = (struct kit){ k.pattern, k.c2 == k.c1 ? 4 : k.c2, k.c1, k.shorts, k.socks };
    club_bar(8, 500, PW - 16, 60, k);
    const char *b = !kicked ? (live.derby ? "The teams are out, and the noise is terrific: it's the derby!" : "The teams are out.") : bar_[0] ? bar_ : "And they are off.";
    int f = broad(b, 1) < PW - 40 ? 1 : 0;
    glyphs(PW / 2 - broad(b, f) / 2, f ? 538 : 534, b, pal_[over_kit(k.c1)], f, 0);
    for (int i = 0; i < MIDDLES; i++)
        push(I_SHOW, i, 4 + i * 54, 286, 53, 17, vn[i], see.view == i ? LIT : PLAIN);
    fade(557, 574, 1, 30, 0x5c6880, 0x5c6880);
    if (over) {
        push(I_GO, 0, 388, 286, 84, 17, "Continue", GO);
    } else {
        push(I_SPEED, 0, 286, 286, 34, 17, sp[lim(see.speed, 1, 3) - 1], PLAIN), push(I_SKIP, 0, 322, 286, 38, 17, "Finish", PLAIN);
        push(I_PANEL, 1, 362, 286, 50, 17, "Tactics", PLAIN);
        if (!kicked)
            push(I_KICK, 0, 414, 286, 58, 17, "Kick off", GO);
        else
            push(I_KICK, 1, 414, 286, 58, 17, paused ? "Play on" : "Pause", paused ? GO : PLAIN);
    }
    if (see.panel == 2)
        draw_half();
    if (see.panel != 1)
        return;
    /* the bench: everything waits */
    nhot = 0;
    int us = my_side(), x = 20, w = SW_ - 40, top = 34, h = 210;
    plate(2 * x, 2 * top, 2 * w, 2 * h, 0x24304c, false), frame_(x - 1, top - 1, w + 2, h + 2, INK), head_(x + 2, top + 2, w - 4, "From the dugout");
    marks_of(us, x + 6, top + 18, 160, true);
    const struct side *me = &live.s[us];
    int rx = x + 176;
    ksnprintf(s, sizeof s, "%d substitution%s left.", me->subs, me->subs == 1 ? "" : "s"), text(rx, top + 20, s, WHITE);
    text(rx, top + 32, see.off < 0 ? "Click who is to come off," : see.on < 0 ? "and now who is to go on." : "", GREY3);
    push(I_SUB, 0, rx, top + 44, 110, 14, "Make the change", see.off >= 0 && see.on >= 0 && me->subs ? GO : FAINT);
    static const char *const lab[4] = { "Shape", "Style", "Attack", "Tackling" };
    const char *val[4] = { f_shape[me->shape].name, f_style[me->style], f_bold[me->bold], f_hard[me->hard] };
    for (int i = 0; i < 4; i++)
        text(rx, top + 72 + i * 18, lab[i], GREY4), push(I_LIVESET, i, rx + 56, top + 68 + i * 18, 90, 14, val[i], PLAIN);
    text(rx, top + 144 + 4, "Assistant may", GREY4), push(I_LIVESET, 4, rx + 82, top + 144, 64, 14, W.auto_subs ? "make subs" : "watch", PLAIN);
    ksnprintf(s, sizeof s, "Against: %s, %s", f_shape[live.s[!us].shape].name, f_style[live.s[!us].style]), text(rx, top + 166, s, GREY3);
    push(I_PANEL, 0, x + w - 100, top + h - 20, 90, 14, "Play on", GO);
}
static void live_set(int i)
{
    struct side *s = &live.s[my_side()];
    if (i == 0) {
        s->shape = (uint8_t)((s->shape + 1) % SHAPES);
        for (int k = 0; k < s->n; k++)
            if (f_on(&s->p[k]) && s->p[k].slot < 11)
                s->p[k].role = f_shape[s->shape].at[s->p[k].slot].role;
    } else if (i == 1) {
        s->style = (uint8_t)((s->style + 1) % STYLES);
    } else if (i == 2) {
        s->bold = (uint8_t)((s->bold + 1) % 3);
    } else if (i == 3) {
        s->hard = (uint8_t)((s->hard + 1) % 3);
    } else {
        W.auto_subs = !W.auto_subs;
    }
    f_weigh(&live, my_side());
}
static void live_man(int i)
{
    const struct side *s = &live.s[my_side()];
    if (i >= s->n)
        return;
    if (f_on(&s->p[i]))
        see.off = see.off == i ? -1 : i;
    else if (i >= 11 && !s->p[i].went && !s->p[i].came && s->p[i].man < MEN)
        see.on = see.on == i ? -1 : i;
}
static void draw_after(void)
{
    score_board();
    for (int k = 0; k < 2; k++) {
        int x = 4 + k * 152;
        panel_(x, 57, 148, 13 + 16 * 10 + 2, cl(live.s[k].club));
        marks_of(k, x, 70, 148, false);
    }
    int n = 0;
    const struct game *g = &W.game[live.game];
    panel_(308, 57, 164, 200, "The other games");
    for (int i = 0; i < W.ngames && n < 18; i++) {
        const struct game *q = &W.game[i];
        if (i == live.game || q->slot != g->slot || q->comp != g->comp || !(q->flags & G_DONE) || (g->comp == C_LEAGUE && W.club[q->home].div != W.club[g->home].div))
            continue;
        char s[12];
        int yy = 70 + n * 10;
        strip(308, yy, 164, n++, false);
        ksnprintf(s, sizeof s, "%d-%d", q->h, q->a);
        right(380, yy + 1, cl(q->home), WHITE), centre(391, yy + 1, s, GOLD), text_in(402, yy + 1, 70, cl(q->away), WHITE);
    }
    if (!n)
        text(314, 73, "There were none.", GREY2);
    int bk = 0, bi = 0;
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < live.s[k].n; i++)
            if ((f_on(&live.s[k].p[i]) || live.s[k].p[i].went) && f_mark_of(&live, k, i) > f_mark_of(&live, bk, bi))
                bk = k, bi = i;
    panel_(308, 262, 164, 21, 0), shirt(311, 264, field.kits[bk]), text(334, 264, "Man of the match", GOLD), text(334, 273, mname(live.s[bk].p[bi].man), WHITE);
    const struct side *a = &live.s[0], *b = &live.s[1];
    panel_(4, 238, 300, 65, "How it went");
    int all = MAX(a->ball + b->ball, 1), v[4][2] = { { a->ball * 100 / all, b->ball * 100 / all }, { a->shots, b->shots }, { a->target, b->target }, { a->corner, b->corner } };
    static const char *const lab[4] = { "Possession", "Shots", "On target", "Corners" };
    for (int i = 0; i < 4; i++) {
        int yy = 254 + i * 12, sum = v[i][0] + v[i][1], l = sum ? 160 * v[i][0] / sum : 80;
        text(10, yy, lab[i], GREY4), right(96, yy, num(v[i][0]), WHITE), text(272, yy, num(v[i][1]), WHITE);
        fill(204, 2 * yy, 326, 15, INK), plate(206, 2 * yy + 2, 2 * l, 11, pal_[kit(field.kits[0].c1, 1)], false), plate(206 + 2 * l, 2 * yy + 2, 320 - 2 * l, 11, pal_[kit(field.kits[1].c1, 1)], false);
    }
    push(I_GO, 0, 372, 286, 100, 17, "Continue", GO);
}

/* ---- the first page ---- */
static int grown(const char *s, int k) { return broad(s, 2) * k / 2; }
static void sign(int x, int base, const char *s, int k, const uint32_t face[3])  /* the name of the game: large, leaning, and thick; in dots, k half dots to a dot */
{
    static const int8_t rim[8][2] = { { -3, 0 }, { 3, 0 }, { 0, -3 }, { 0, 3 }, { -2, -2 }, { 2, -2 }, { -2, 2 }, { 2, 2 } };
    int cap = 25 * k / 2;
    for (int pass = 0; pass < 19; pass++) {     /* its rim, its depth, then its face */
        int dx = pass < 8 ? rim[pass][0] * 3 / 2 : pass < 18 ? 18 - pass : 0, dy = pass < 8 ? rim[pass][1] * 3 / 2 : dx, at = x;
        for (const char *p = s; *p; p++) {
            const uint8_t *g = letter(2, *p), *d = letters + le32(letters + 4 + 8) + 768 + (g[0] | g[1] << 8);
            int w = g[2], h = g[3], row = (w + 1) / 2, x0 = at + (int8_t)g[4] * k / 2, up = (int8_t)g[5] * k / 2;
#define AT(i, j) ((i) < 0 || (j) < 0 || (i) >= w || (j) >= h ? 0 : d[(j) * row + (i) / 2] >> ((i) & 1 ? 0 : 4) & 15)
            for (int j = -1; j <= h * k / 2; j++)
                for (int i = -1; i <= w * k / 2; i++) {
                    int u = (2 * i + 1) * 64 / k - 32 + 64, v = (2 * j + 1) * 64 / k - 32 + 64, a = u / 64 - 1, b = v / 64 - 1, p_ = u & 63, q = v & 63;       /* between four of its own dots */
                    if ((AT(a, b) * (64 - p_) + AT(a + 1, b) * p_) * (64 - q) + (AT(a, b + 1) * (64 - p_) + AT(a + 1, b + 1) * p_) * q < 30720)
                        continue;
                    int y = up - j, px = x0 + i + y / 5 + dx, py = base - y + dy;
                    if (px >= 0 && px < PW && py >= 0 && py < PH)
                        scr[py][px] = pass < 8 ? 0x05060c : pass < 18 ? (pass < 10 ? 0x05060c : face[2]) : y > cap * 5 / 9 ? face[0] : y > cap * 5 / 9 - 4 ? 0xffffff : face[1];
                }
#undef AT
            at += g[6] * k / 2;
        }
    }
}
#include "apps/dunfermline/desk.h"
static void draw_title(void)
{
    int me = 0;
    while (me < BRITISH - 1 && strcmp(club_[me].shortly, "Dunfermline"))
        me++;
    const char *a = "DUNFERMLINE", *b = "MANAGER";
    backdrop(B_TITLE, me);
    static const uint32_t silver[3] = { 0xffffff, 0xb4bece, 0x2c4888 }, gold[3] = { 0xffee70, 0xf0c020, 0x7c5410 };
    sign((PW - grown(a, 6)) / 2 - 14, 126, a, 6, silver), sign((PW + grown(a, 6)) / 2 - grown(b, 4) - 14, 196, b, 4, gold);
    panel_(22, 214, 162, see.going ? 86 : 60, 0);
    push(I_NEWGAME, 0, 28, 220, 150, 22, "New game", GO), push(I_OPEN, 0, 28, 246, 150, 22, "Open a saved game", PLAIN);
    if (see.going)
        push(I_PANELBACK, 0, 28, 272, 150, 22, "Back to the game", PLAIN);
    for (int j = 0; j < OWNER_H; j++)
        for (int i = 0; i < OWNER_W; i++)
            if (owner_at(i, j))
                scr[PH - 21 + j][PW - OWNER_W - 13 + i] = 0x05060c, scr[PH - 22 + j][PW - OWNER_W - 14 + i] = 0xffffff;
}
static void draw_new(void)
{
    backdrop(B_NIGHT, see.begin_club);
    panel_(6, 6, SW_ - 12, 44, "Who are you?");
    static const char *const l[2] = { "First name", "Surname" };
    for (int i = 0; i < 2; i++) {
        int x = 14 + i * 226;
        text(x, 28, l[i], GREY4), slab(x + 56, 22, 156, 18, see.field == i ? SEA : NAVY2, true);
        int e = text(x + 62, 28, i ? see.last : see.first, WHITE);
        if (see.field == i)
            box(e + 1, 26, 1, 10, GOLD);
        button_at(I_NAME, i, x + 56, 22, 156, 18);
    }
    panel_(6, 56, 100, 13 + DIVS * 17 + 4, "Which division?");
    for (int d = 0; d < DIVS; d++)
        push(I_DIV, 100 + d, 10, 72 + d * 17, 92, 15, f_div[d], see.begin_div == d && !see.begin_scen ? LIT : PLAIN);
    push(I_SCEN, see.begin_scen ? 0 : 1, 6, 280, 100, 20, "Challenges", see.begin_scen ? LIT : PLAIN);
    push(I_BEGIN, 0, 308, 258, SW_ - 314, 22, "Begin", see.first[0] && see.last[0] ? GO : FAINT);
    push(I_PANELBACK, 1, 308, 284, SW_ - 314, 16, "Back", PLAIN);
    if (see.begin_scen) {
        draw_begin_challenges();
        return;
    }
    panel_(112, 56, 190, 246, "Which club?");
    int n = 0;
    for (int c = 0; c < BRITISH; c++) {
        if (club_[c].div != see.begin_div)
            continue;
        int two = f_size[see.begin_div] > 10, x = 116 + (two ? n % 2 * 92 : 0), y = 72 + (two ? n / 2 : n) * 18;
        push(I_CHOOSE, c, x, y, two ? 90 : 182, 16, "", see.begin_club == c ? LIT : PLAIN);
        little_shirt(x + 4, y + 4, kit_of(c)), text_in(x + 16, y + 5, two ? 73 : 160, cl(c), see.begin_club == c ? INK : WHITE), n++;
    }
    const struct about *a = &club_[lim(see.begin_club, 0, BRITISH - 1)];
    char s[160];
    panel_(308, 56, SW_ - 314, 196, a->shortly);
    int y = 74;
    y = wrapped(314, y, 120, a->name, GOLD);
    ksnprintf(s, sizeof s, "%s\n%s, which holds %s", a->nick, a->ground, num(a->holds * 100)), y = wrapped(314, y + 2, 150, s, WHITE);
    text(314, y + 6, "Strength", GREY4), stars(370, y + 7, a->rep - 25, 65);
    int by = 0;
    for (int c = 0; c < BRITISH; c++)
        by += club_[c].div == a->div && club_[c].rep > a->rep;
    ksnprintf(s, sizeof s, "The board would hope to finish about %s.", nth(by + 1)), y = wrapped(314, y + 20, 150, s, GREY3);
    ksnprintf(s, sizeof s, "Manager until today: %s", a->boss[0] ? a->boss : "not recorded here"), wrapped(314, y + 4, 150, s, GREY3);
    great_shirt(440, 72, kit_of(see.begin_club), 0);
}

/* ---- all of it ---- */
static void draw_all(void)
{
    nhot = 0, unclip();
    if (W.me == FREE && (see.screen == S_TEAM || see.screen == S_SQUAD || see.screen == S_TRAIN || see.screen == S_STAFF || see.screen == S_MONEY || see.screen == S_GROUND)) {
        frame_all(), panel_(BX, BY, BW, 40, "You have no club"), text(BX + 6, BY + 20, "The Manager page lists the clubs that need somebody.", GREY4);
        return;
    }
    switch (see.screen) {
    case S_TITLE: draw_title(); return;
    case S_NEW: draw_new(); return;
    case S_LIVE: draw_live(); return;
    case S_AFTER: draw_after(); return;
    default: break;
    }
    frame_all();
    static void (*const page[])(void) = { draw_news, draw_team, draw_squad, draw_train, draw_games, draw_tables, draw_cups, draw_stats, draw_market, draw_staff, draw_money, draw_ground, draw_club, draw_boss, draw_office, draw_man };
    page[see.screen]();
    if (see.hint_for) {
        int w = width(see.hint) + 16;
        box(BX + (BW - w) / 2, 284, w, 16, GOLD), frame_(BX + (BW - w) / 2, 284, w, 16, INK), centre(BX + BW / 2, 289, see.hint, INK);
    }
    if (see.deal)
        draw_deal();
}

/* ---- going on ---- */
static void settle(void)                /* another game is in W */
{
    memset(see.back, 0, sizeof see.back), see.nback = 0;
    see.screen = S_NEWS, see.top = see.tab = see.story = 0, see.deal = DEAL_NONE, see.spot = -1, see.going = true, playing = false;
    see.club = W.me != FREE ? W.me : 0, see.div = W.club[see.club].div, see.comp = f_scot(see.div) ? C_SC : C_FA, see.round = 0, see.day = W.slot, see.job = J_COACH;
    if (W.find_most < 10000)
        W.find_most = 100000;
}
static bool matters(const struct news *n)
{
    return !(n->kind == N_WORLD_BUY || n->kind == N_SACKED || n->kind == N_HIRED || n->kind == N_FIT || n->kind == N_MONTH || n->kind == N_CUP_WINNER || n->kind == N_NATION || n->kind == N_LETTER || n->kind == N_MEDAL);
}
static void go_on(void)
{
    if (see.screen == S_LIVE) {
        if (over)
            f_mine_done(&live), see.screen = S_AFTER, playing = false;
        return;
    }
    for (int k = 0; k < NEWS_; k++)
        if (f_news_at(k))
            f_news_at(k)->flags |= 1;
    see.changed = true;
    if (see.screen != S_AFTER) {
        int g = f_mine();
        if (g >= 0) {
            if (f_trouble()) {
                show(S_TEAM), hint("The team is not ready: somebody is missing, hurt or banned."), v_sound(V_NO);
                return;
            }
            to_match(g);
            return;
        }
        f_others();
    }
    int before = W.nnews;
    for (int i = 0; i < 12; i++) {      /* days with nothing in them go by */
        f_evening();
        int g = next_game();
        bool stop = (g >= 0 && W.game[g].slot == W.slot) || W.slot == 0 || (W.me == FREE && i > 1);
        for (int k = 0; k < (uint16_t)(W.nnews - before) && k < NEWS_; k++)
            stop = stop || matters(f_news_at(k));
        if (stop)
            break;
        f_others();
    }
    see.screen = S_NEWS, see.top = see.story = see.tab = see.nback = 0, see.deal = DEAL_NONE, see.spot = -1, see.day = W.slot;
    for (int k = 0; k < (uint16_t)(W.nnews - before) && k < NEWS_; k++)        /* what matters most is open */
        if (waits(f_news_at(k))) {
            see.story = k;
            break;
        }
    if (W.nnews != before)
        v_sound(V_PAPER);
}
static void act(int id, int arg)        /* a click on something */
{
    switch (id) {
    case I_NAV:
        show(arg);
        if (arg == S_CLUB)
            see.club = W.me != FREE ? W.me : see.club;
        if ((arg == S_TABLES || arg == S_STATS) && W.me != FREE)
            see.div = W.club[W.me].div;
        if (arg == S_TABLES || arg == S_STATS)
            see.div = lim(see.div, 0, DIVS - 1);
        if (arg == S_CUPS)
            see.round = MIN(W.round[lim(see.comp, C_FA, C_CWC)], f_cup[lim(see.comp, C_FA, C_CWC)].n - 1);
        see.nback = 0;
        break;
    case I_GO: go_on(); break;
    case I_MAN: show_man(arg); break;
    case I_CLUB: show_club(arg); break;
    case I_SCROLL: see.top = MAX(see.top + arg, 0); break;
    case I_TAB: see.tab = arg, see.top = see.sort = 0; break;
    case I_SORT: see.sort = see.sort == arg ? 0 : arg, see.top = 0; break;
    case I_DIV:
        if (arg >= 100) {
            see.begin_div = arg - 100, see.begin_scen = 0;
            for (int c = BRITISH - 1; c >= 0; c--)
                if (club_[c].div == see.begin_div)
                    see.begin_club = c;
        } else {
            int n = see.screen == S_GAMES || see.screen == S_CLUB ? DIVS + 1 : DIVS;
            see.div = (see.div + arg + n) % n, see.top = 0;
        }
        break;
    case I_COMP: see.comp = C_FA + (see.comp - C_FA + arg + 9) % 9, see.round = MIN(W.round[see.comp], f_cup[see.comp].n - 1), see.top = 0; break;
    case I_ROUND: see.round = lim(see.round + arg, 0, f_cup[lim(see.comp, C_FA, C_CWC)].n - 1), see.top = 0; break;
    case I_DAY: see.day = lim(see.day + arg, 0, SLOTS - 1), see.top = 0; break;
    case I_STORY: see.story = arg; if (f_news_at(arg)) f_news_at(arg)->flags |= 1; break;
    case I_ANSWER: {
        struct news *n = f_news_at(see.story);
        if (!n || !waits(n))
            break;
        see.changed = true;
        if (n->kind == N_PRESS) {
            x_reply(n, arg), v_sound(V_PAPER);
            break;
        }
        if (n->kind == N_OFFER) {
            int c = W.offer;
            W.offer = FREE;
            if (arg) {
                f_take_over(c), f_tell(N_WELCOME, 0, c, 0, 0, false), see.story = 0, settle(), v_sound(V_CLAP);
            }
            break;
        }
        struct ask *a = f_ask_of(n->man);
        if (arg == 2)
            see.deal = DEAL_ASK, see.deal_man = n->man, see.deal_ask = (int)(a - W.asks), see.deal_fee = a->fee, see.deal_v = MAX(a->fee, f_value(&W.man[n->man])), see.said[0] = 0;
        else if (arg == 1 && f_nsquad[W.me] <= 14)
            say_so("There would not be enough left to play.");
        else
            f_answer(a, arg, 0), v_sound(arg ? V_CASH : V_CLICK), see.story = arg ? 0 : see.story;
        break;
    }
    case I_SCEN: see.begin_scen = lim(arg, 0, CHALLENGES); if (see.begin_scen) see.begin_club = x_club(x_challenge[see.begin_scen - 1].club); break;
    case I_FRIENDLY: {
        int g = x_friendly(arg);
        char t[80];
        if (g >= 0)
            ksnprintf(t, sizeof t, "%s will come on %s.", cl(W.game[g].away), date_of(f_slot_day(W.game[g].slot), false)), hint(t), see.changed = true;
        else
            hint("Nobody is free. Try again another day."), v_sound(V_NO);
        break;
    }
    case I_HOLIDAY: {
        int club = W.me, n = x_holiday(arg);
        char t[80];
        ksnprintf(t, sizeof t, W.me != club ? "You were telephoned at the hotel." : n == 1 ? "Welcome back. One game was played." : "Welcome back. %d games were played.", n);
        settle(), hint(t), see.changed = true, v_sound(V_PAPER);
        break;
    }
    case I_PLAN: {
        int g = next_game();
        if (g < 0)
            break;
        struct plan p = x_plan(g);
        W.team.style = p.style, W.team.bold = p.bold, W.team.hard = p.hard, W.team.trap = p.trap, see.changed = true, hint("He nods, and goes off to tell them.");
        break;
    }
    case I_SPOT: choose(arg); break;
    case I_PICKMAN: choose(100 + arg); break;
    case I_SET: set(arg); break;
    case I_TRAIN: W.training = (uint8_t)arg, see.changed = true; break;
    case I_EFFORT: W.effort = (uint8_t)arg, see.changed = true; break;
    case I_SKILL: {
        struct man *m = &W.man[arg >= 100 ? arg - 100 : see.man];
        if (arg >= 100)
            m->train = (uint8_t)((m->train + 1) % (SKILLS + 1));
        else
            m->train = m->train == arg + 1 ? 0 : (uint8_t)(arg + 1);
        see.changed = true;
        break;
    }
    case I_FILTER:
        see.top = 0;
        if (arg == 0)
            see.f_role = (see.f_role + 1) % (ROLES + 1);
        else if (arg == 1)
            see.f_age = (see.f_age + 1) % 6;
        else if (arg == 2)
            see.f_price = (see.f_price + 1) % 9;
        else if (arg == 3)
            see.f_good = (see.f_good + 1) % 8;
        else
            see.f_where = (see.f_where + 1) % 6;
        break;
    case I_JOB: see.job = arg; break;
    case I_HIRE: if (f_hire(arg, see.job)) hint("A handshake, and a desk by the window."), see.changed = true; break;
    case I_SEND: {
        static const int32_t most[8] = { 10000, 50000, 100000, 250000, 500000, 1000000, 3000000, 8000000 };
        int k = 0;
        if (arg == 0 && W.staff[J_SCOUT].good && !W.find_left)
            W.find_left = 2, hint("He takes the club car. Back in a week or two.");
        else if (arg == 1)
            W.find_role = (uint8_t)((W.find_role + 1) % ROLES);
        else if (arg == 2) {
            while (k < 8 && most[k] <= W.find_most)
                k++;
            W.find_most = most[k % 8];
        }
        see.changed = true;
        break;
    }
    case I_TICKET: W.ticket = (uint8_t)lim(W.ticket + arg, 1, 40), see.changed = true; break;
    case I_BANK: {
        int32_t step = f_round(bank_most() / 5), v = arg > 0 ? step : MIN(step, W.debt);
        if (arg > 0 ? W.debt + v > bank_most() : !v || W.club[W.me].money < v)
            break;
        W.debt += arg > 0 ? v : -v, W.club[W.me].money += arg > 0 ? v : -v, see.changed = true, v_sound(V_CASH);
        break;
    }
    case I_BUILD: case I_BETTER: if (f_build(arg, id == I_BETTER)) hint("The builders start in the morning."), see.changed = true, v_sound(V_CASH); break;
    case I_APPLY: if (f_apply(arg)) hint("The letter is in the post."), see.changed = true; break;
    case I_RESIGN: see.deal = DEAL_RESIGN, ksnprintf(see.said, sizeof see.said, "You would leave %s today, with no other club to go to.", W.me != FREE ? clubname(W.me) : "nobody"); break;
    case I_DOMAN: do_man(arg); break;
    case I_DEAL: do_deal(arg); break;
    case I_BACK: go_back(); break;
    case I_KICK:
        if (field.replay && !paused)    /* enough of that */
            field.replay = field.replay_end;
        else if (arg)
            paused = !paused;
        else
            kicked = true;
        break;
    case I_SPEED: see.speed = see.speed % 3 + 1; break;
    case I_SHOW: see.view = arg; break;
    case I_PANEL: see.panel = !arg && talk_due == 2 ? 2 : arg, see.off = see.on = -1; break;
    case I_SKIP: live_skip(); break;
    case I_TALK: talk(arg); break;
    case I_CAMERA:
        if (field.replay)
            field.replay = field.replay_end;
        else
            see.whole = !see.whole;
        break;
    case I_LIVESET: live_set(arg); break;
    case I_LIVEMAN: live_man(arg); break;
    case I_SUB:
        if (f_come_on(&live, my_side(), see.off, see.on)) {
            hint("");
        }
        see.off = see.on = -1;
        break;
    case I_NEWGAME: see.screen = S_NEW, see.field = 0, act(I_DIV, 100 + see.begin_div);
        for (int c = 0; c < BRITISH; c++)
            if (see.begin_div == S1 && !strcmp(club_[c].shortly, "Dunfermline"))
                see.begin_club = c;
        break;
    case I_OPEN: see.want_open = true; break;
    case I_CHOOSE: see.begin_club = arg; break;
    case I_NAME: see.field = arg; break;
    case I_BEGIN: f_new(v_seed ^ W.rng * 31u, see.begin_club, see.first, see.last), see.begin_scen ? x_challenge_on(see.begin_scen - 1) : (void)0, settle(), see.changed = true, v_sound(V_CLAP); break;
    case I_PANELBACK:
        if (arg || !see.going)
            see.screen = S_TITLE;
        else
            see.screen = S_NEWS;
        break;
    default: break;
    }
}
