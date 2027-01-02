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

enum { S_NEWS, S_TEAM, S_SQUAD, S_TRAIN, S_GAMES, S_TABLES, S_CUPS, S_STATS, S_MARKET, S_STAFF, S_MONEY, S_GROUND, S_CLUB, S_BOSS, S_OFFICE, S_TODAY, NAVS, S_MAN = NAVS, S_LIVE, S_AFTER, S_TITLE, S_NEW, SCREENS };
static const char *const nav_name[NAVS] = { "News", "Team", "Squad", "Training", "Games", "Tables", "Cups", "Statistics", "Market", "Staff", "Money", "Ground", "Clubs", "Manager", "Office", "Today" };
enum { I_NONE, I_NAV, I_GO, I_MAN, I_CLUB, I_SCROLL, I_TAB, I_SORT, I_DIV, I_COMP, I_ROUND, I_DAY, I_STORY, I_ANSWER, I_SPOT, I_PICKMAN, I_SET, I_TRAIN, I_EFFORT, I_SKILL, I_FILTER, I_JOB, I_HIRE, I_SEND, I_TICKET, I_BANK, I_BUILD, I_BETTER,
       I_APPLY, I_RESIGN, I_DOMAN, I_DEAL, I_BACK, I_KICK, I_SPEED, I_SHOW, I_PANEL, I_LIVESET, I_LIVEMAN, I_SUB, I_NEWGAME, I_OPEN, I_CHOOSE, I_BEGIN, I_NAME, I_PANELBACK, I_SKIP, I_TALK, I_CAMERA, I_FRIENDLY, I_HOLIDAY, I_PLAN, I_SCEN, I_LOT, I_RUN, I_WITH };
enum { BX = 4, BY = 50, BW = 468, BH = 237 };
enum { DO_LIST, DO_LOANS, DO_KEEP, DO_TERMS, DO_FREE, DO_BUY, DO_BORROW, DO_WATCH, DO_SCOUT, DO_WORD, DO_BESIDE };
enum { DEAL_NONE, DEAL_FEE, DEAL_TERMS, DEAL_ASK, DEAL_SAID, DEAL_RESIGN, DEAL_WORD };
static struct {
    int screen, tab, top, sort, frame;
    int back[8], back_arg[8], nback;
    int man, club, div, comp, round, day, story, job, with;     /* with: one of ours, next to another */
    uint8_t lot[4];                     /* the page last seen of each lot */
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
    plate(2 * x, 2 * y, 2 * w, 24, 0x1b2468, false);
    fade(2 * x + 2, 2 * y + 2, 2 * w - 4, 10, 0x2c3a8c, 0x232e7a);
    shadowed(x + 5, y + 2, s, WHITE);
}
static void panel_(int x, int y, int w, int h, const char *s)
{
    box(x, y, w, h, NAVY), line_box(2 * x - 1, 2 * y - 1, 2 * w + 2, 2 * h + 2, 0x05070c);
    if (s)
        head_(x, y, w, s);
}
static void row_(int x, int y, int w, int h, int i, bool lit)   /* a line of a list: the picture shows through it */
{
    box(x, y, w, h, i & 1 ? NAVY2 : NAVY), fade(2 * x, 2 * (y + h) - 1, 2 * w, 1, 0x3c4a78, 0x3c4a78);
    if (lit)
        fade(2 * x, 2 * y, 2 * w, 2 * h - 1, 0x2c4cac, 0x1e3684);
}
static void strip(int x, int y, int w, int i, bool lit) { row_(x, y, w, 10, i, lit); }
static bool over_row(int id, int arg) { return over_id == id && over_arg == arg; }
static void scroller(int x, int y, int total, int shown)        /* up and down, if there is more */
{
    see.top = lim(see.top, 0, MAX(total - shown, 0));
    if (total <= shown)
        return;
    push(I_SCROLL, -shown + 1, x, y, 16, 10, "^", see.top ? PLAIN : FAINT);
    push(I_SCROLL, shown - 1, x + 16, y, 16, 10, "_", see.top < total - shown ? PLAIN : FAINT);
}
static void tabs(int x, int y, int n, const char *const *s, int w)
{
    for (int i = 0; i < n; i++)
        push(I_TAB, i, x + i * (w + 2), y, w, 13, s[i], see.tab == i ? LIT : PLAIN);
}
static void arrows(int id, int x, int y, int w, const char *s)
{
    push(id, -1, x, y, 16, 13, "<", PLAIN), push(id, 1, x + w - 16, y, 16, 13, ">", PLAIN);
    plate(2 * x + 33, 2 * y + 1, 2 * w - 66, 24, 0x1b2468, true);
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
static void wrapped_mid(int x, int y, int w, const char *s, int c)     /* about x, over as many lines as it takes */
{
    char t[90];
    int n = 0, cut = 0;
    while (*s) {
        for (n = cut = 0; s[n] && n < 89; n++) {
            if (s[n] == ' ')
                cut = n;
            t[n] = s[n], t[n + 1] = 0;
            if (width(t) > w && cut)
                break;
        }
        if (!s[n])
            cut = n;
        cut = cut ? cut : n, t[cut] = 0, centre(x, y, t, c), y += 11, s += cut;
        while (*s == ' ')
            s++;
    }
}
static void state_tag(int x, int y, const struct man *m) { int c = WHITE; const char *s = state_of(m, &c); note_tag(x, y, s, c); }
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
        const char *l = r == 3 ? "W" : r == 2 ? "D" : "L";
        plate(2 * (x + i * 9), 2 * y - 1, 17, 16, r == 3 ? 0x1f7a3c : r == 2 ? 0x5c5c66 : 0xa02428, false);
        glyphs(2 * (x + i * 9) + 9 - broad(l, 0) / 2, 2 * y + 12, l, 0xffffff, 0, 0);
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
static const uint8_t nav_order[NAVS] = { S_TODAY, S_NEWS, S_OFFICE, S_BOSS, S_TEAM, S_SQUAD, S_TRAIN, S_GAMES, S_TABLES, S_CUPS, S_STATS, S_CLUB, S_MARKET, S_STAFF, S_MONEY, S_GROUND };
static int nav_next(int from, int by)           /* the page below that one, or above it */
{
    for (int i = 0; i < NAVS; i++)
        if (nav_order[i] == from)
            return nav_order[(i + by + NAVS) % NAVS];
    return S_TODAY;
}
static void page_info(int p, char *t, int n)    /* the second line of its button: what there is to know there */
{
    int c = W.me, g;
    t[0] = 0;
    if (p == S_TODAY)
        ksnprintf(t, (size_t)n, "Season %d-%02d", 1900 + W.year, (W.year + 1) % 100);
    else if (p == S_NEWS)
        g = unread(), ksnprintf(t, (size_t)n, g ? "%d not read" : "All read", g);
    else if (p == S_OFFICE)
        ksnprintf(t, (size_t)n, "%d of %d medals", x_medal_count(), MEDALS);
    else if (p == S_BOSS)
        ksnprintf(t, (size_t)n, c == FREE ? "Looking for work" : W.board > 75 ? "The board is delighted" : W.board > 50 ? "The board is content" : W.board > 25 ? "The board is uneasy" : "The board is angry");
    else if (p == S_TABLES && c != FREE && W.club[c].div < DIVS)
        ksnprintf(t, (size_t)n, "%s", nth(MAX(f_place(c), 1)));
    else if (p == S_CUPS)
        ksnprintf(t, (size_t)n, "%s", f_comp[lim(see.comp, C_FA, C_CWC)]);
    else if (p == S_STATS)
        ksnprintf(t, (size_t)n, "Who does best");
    else if (p == S_MARKET)
        c != FREE && f_window() ? ksnprintf(t, (size_t)n, "%s to spend", cash(MAX(W.fund, 0))) : ksnprintf(t, (size_t)n, f_window() ? "Open" : "Closed");
    else if (p == S_CLUB)
        ksnprintf(t, (size_t)n, "%d of them", CLUBS);
    else if (p == S_GAMES)
        g = next_game(), g < 0 ? 0 : ksnprintf(t, (size_t)n, "Next: %s", cl(W.game[g].home == c ? W.game[g].away : W.game[g].home));
    else if (c == FREE)
        ksnprintf(t, (size_t)n, "No club");
    else if (p == S_TEAM)
        ksnprintf(t, (size_t)n, f_trouble() ? "Not ready!" : "%s, %s", f_shape[W.team.shape].name, f_style[W.team.style]);
    else if (p == S_SQUAD)
        ksnprintf(t, (size_t)n, "%d players", f_nsquad[c]);
    else if (p == S_TRAIN)
        ksnprintf(t, (size_t)n, "%s", f_training[W.training % TRAININGS]);
    else if (p == S_STAFF)
        ksnprintf(t, (size_t)n, "%s a week", cash(f_wage_bill(c)));
    else if (p == S_MONEY)
        ksnprintf(t, (size_t)n, "%s", cash(W.club[c].money));
    else if (p == S_GROUND)
        ksnprintf(t, (size_t)n, "Holds %s", num(W.club[c].holds * 100));
}
/* the pages, in four lots */
static const char *const lot_name[4] = { "You", "The team", "The season", "The club" };
static const uint8_t lot_from[5] = { 0, 4, 7, 12, 16 };
static int lot_of(int p)
{
    for (int i = 0; i < NAVS; i++)
        if (nav_order[i] == p)
            for (int l = 0; l < 4; l++)
                if (i < lot_from[l + 1])
                    return l;
    return p == S_MAN ? 1 : 0;
}
static void man_acts(void);
enum { GILT = 99 };                     /* a bar that is no club's: yellow letters */
static void name_bar(const char *s, struct kit k)       /* across the top, in a club's colours, as large as it will go, with a hard shadow */
{
    uint32_t base = k.pattern == GILT ? mix(pal_[kit(k.c1, 1)], 0, 90) : pal_[kit(k.c1, 1)], edge = pal_[kit(k.c2, 1)];
    fade(0, 0, PW, 54, mix(base, 0xffffff, 24), mix(base, 0, 50)), fade(0, 0, PW, 2, mix(base, 0xffffff, 120), mix(base, 0xffffff, 120));
    fade(0, 47, PW, 5, edge, mix(edge, 0, 60)), fill(0, 52, PW, 2, INK);
    int f = broad(s, 2) < 644 ? 2 : 1, at = PW / 2 - broad(s, f) / 2, by = f == 2 ? 37 : 33;
    uint32_t v = k.pattern == GILT ? pal_[GOLD] : near_(k.c1, k.c2) < 5 ? edge : pal_[over_kit(k.c1)], sh = k.c1 == 3 || k.c1 == 4 || v == pal_[INK] ? mix(base, v == pal_[INK] ? 0xffffff : 0, 150) : 0x05070c;
    if (v == pal_[INK] || (k.c1 == 5 && v == pal_[INK]))
        sh = 0x8c8c94;
    for (int d = 3; d > 0; d--)
        glyphs(at + d, by + d, s, sh, f, 0);
    glyphs(at, by, s, v, f, 0);
}
static void frame_all(void)             /* the name along the top; the lot's pages under it; the lots, and on, along the foot */
{
    static const uint8_t scene_of[NAVS + 1] = { B_DESK, B_TUNNEL, B_BOOTS, B_BOOTS, B_NET, B_RAIN, B_CUP, B_NET, B_DESK, B_BOOTS, B_DESK, B_RAIN, B_TUNNEL, B_CUP, B_DESK, B_TUNNEL, B_NET };
    int own = W.me != FREE ? W.me : FREE, whose = see.screen == S_CLUB ? lim(see.club, 0, CLUBS - 1) : see.screen == S_MAN ? W.man[lim(see.man, 0, MEN - 1)].club : own;
    char s[80];
    int scene = scene_of[lim(see.screen, 0, NAVS)];
    if (see.screen == S_MAN)            /* a goalkeeper has the net, a back the wet terraces, and so on */
        scene = (const uint8_t[4]){ B_NET, B_RAIN, B_TUNNEL, B_BOOTS }[f_line(f_main(&W.man[lim(see.man, 0, MEN - 1)]))];
    backdrop(scene);
    page_name(s, sizeof s);
    static const uint8_t own_bar[NAVS] = { [S_TABLES] = 3, [S_CUPS] = 3, [S_STATS] = 3, [S_MARKET] = 9, [S_BOSS] = 8, [S_OFFICE] = 8 };  /* navy, claret, green */
    int bar = see.screen < NAVS ? own_bar[see.screen] : 0;
    name_bar(s, bar ? (struct kit){ GILT, (uint8_t)bar, 6, 6, 0 } : whose < CLUBS ? kit_of(whose) : (struct kit){ 0, 3, 4, 4, 0 });
    /* the day and the bank */
    plate(PW - 142, 8, 134, 32, 0xa4a4ac, false), glyphs(PW - 75 - broad(date_of(f_today(), true), 0) / 2, 29, date_of(f_today(), true), 0x101014, 0, 0);
    if (W.me != FREE)
        plate(8, 8, 108, 32, 0x1c3a9c, true), glyphs(62 - broad(cash(W.club[W.me].money), 3) / 2, 30, cash(W.club[W.me].money), W.club[W.me].money < 0 ? 0xff7a70 : 0xffe63c, 3, 0);
    int lot = lot_of(see.screen), n = lot_from[lot + 1] - lot_from[lot], w = BW / n;
    see.lot[lot] = (uint8_t)(see.screen < NAVS ? see.screen : see.lot[lot]);
    if (see.screen == S_MAN)
        man_acts();
    else
        for (int i = 0; i < n; i++) {
            int p = nav_order[lot_from[lot] + i];
            page_info(p, s, sizeof s), push2(I_NAV, p, BX + i * w, 29, i == n - 1 ? BW - i * w : w - 2, 18, nav_name[p], s, see.screen == p ? LIT : PLAIN);
        }
    for (int l = 0; l < 4; l++)
        push(I_LOT, l, BX + l * 64, 290, 62, 16, lot_name[l], see.screen != S_MAN && l == lot ? LIT : PLAIN);
    if (unread() && lot)                /* something has come */
        ksnprintf(s, sizeof s, "%d", MIN(unread(), 99)), plate(2 * BX + 100, 583, 20, 16, 0xb02024, false), glyphs(2 * BX + 110 - broad(s, 0) / 2, 596, s, 0xffffff, 0, 0);
    push(I_BACK, 0, BX + 256, 290, 48, 16, "Back", see.nback ? PLAIN : FAINT);
    int g = next_game();
    push(I_GO, 0, BX + 306, 290, BW - 306, 16, g >= 0 && W.game[g].slot == W.slot ? "To the match" : "Continue", GO);
}

/* ---- news ---- */
static bool waits(const struct news *n)         /* its answer is still wanted */
{
    return n->kind == N_BID ? n->man < MEN && f_ask_of(n->man) != 0 : n->kind == N_PRESS ? x_asked(n) : n->kind == N_OFFER && W.offer == n->club;
}
static void draw_match(int y)            /* who it is next, in both sides' colours */
{
    char s[90];
    int g = next_game();
    panel_(BX, y, BW, 38, 0);
    if (g >= 0) {
        const struct game *q = &W.game[g];
        int o = q->home == W.me ? q->away : q->home;
        for (int e = 0; e < 2; e++) {   /* the two of them, each in his own colours */
            struct kit t = kit_of(e ? q->away : q->home);
            uint32_t c = pal_[kit(t.c1, 1)], c2 = pal_[kit(t.c2, 1)], v = pal_[over_kit(t.c1)];
            const char *nm = cl(e ? q->away : q->home);
            int x = e ? PW / 2 + 92 : 2 * BX, w = PW / 2 - 92 - 2 * BX, f = broad(nm, 2) < w - 84 ? 2 : 1, at = e ? x + 12 : x + w - 12 - broad(nm, f);
            plate(x, 2 * y, w, 56, c, false), fade(x + 2, 2 * y + 48, w - 4, 6, c2, mix(c2, 0, 60));
            glyphs(at + 2, 2 * y + 39, nm, v == pal_[INK] ? 0x9c9ca4 : 0x05070c, f, 0), glyphs(at, 2 * y + 37, nm, v, f, 0);
            great_shirt(e ? SW_ - 33 : BX + 4, y + 2, t, 0);
            int p = (e ? q->away : q->home) < BRITISH ? f_place(e ? q->away : q->home) : 0;
            if (p)
                ksnprintf(s, sizeof s, "%s", nth(p)), e ? (void)shadowed((x + 12) / 2, y + 29, s, GREY4) : shadowed((x + w - 12 - broad(s, 0)) / 2, y + 29, s, GREY4);
        }
        put_mid(SW_ / 2, y + 1, "v", WHITE), centre(SW_ / 2, y + 13, width(comp_of(q)) > 88 ? "Cup tie" : comp_of(q), SKY), centre(SW_ / 2, y + 25, date_of(f_slot_day(q->slot), false), GOLD);
        button_at(I_CLUB, o, BX, y, BW, 38);
    } else {
        put(BX + 6, y + 6, W.me == FREE ? "You have no club. The Manager page lists those that need one." : "No more games this season.", WHITE);
        text(BX + 6, y + 23, W.me == FREE ? "Continue goes on to the next day; the telephone may ring." : "Continue goes on towards the summer.", GREY4);
    }
}
static void draw_news(void)
{
    char h[90], s[600];
    int y = BY;
    int n = 0, lw = 212, hh = BY + BH - y, rows = (hh - 12) / RH;
    while (n < NEWS_ && f_news_at(n))
        n++;
    see.story = lim(see.story, 0, MAX(n - 1, 0));
    panel_(BX, y, lw, hh, "In the papers");
    scroller(BX + lw - 33, y + 1, n, rows);
    for (int r = 0; r < rows && see.top + r < n; r++) {
        int k = see.top + r, yy = y + 12 + r * RH;
        const struct news *q = f_news_at(k);
        f_news(q, h, sizeof h, s, sizeof s);
        row_(BX, yy, lw, RH, r, k == see.story);
        text(BX + 4, yy + 2, date_of(f_slot_day(q->slot), false) + 4, GREY2);
        if (!(q->flags & 1))
            fade(2 * BX, 2 * yy, 4, 21, 0xe04038, 0xa01c20);
        shadowed(BX + 36, yy + 2, "", WHITE), text_in(BX + 36, yy + 2, lw - 40 - (waits(q) ? 32 : 0), h, waits(q) ? GOLD : q->flags & 1 ? GREY3 : WHITE);
        if (waits(q))
            note_tag(BX + lw - 2, yy + 1, "Answer", GOLD);
        button_at(I_STORY, k, BX, yy, lw, RH);
    }
    const struct news *q = f_news_at(see.story);
    int x = BX + lw + 3, pw = BW - lw - 3;
    sheet_of_paper(x, y, pw, hh);
    if (!q)
        return;
    /* the evening paper: its name and the day, the headline, a photograph if there is room for one */
    static const uint32_t black = 0x1c1814, grey = 0x5c5244;
    f_news(q, h, sizeof h, s, sizeof s);
    fade(2 * x + 12, 2 * y + 27, 2 * pw - 28, 2, black, black), fade(2 * x + 12, 2 * y + 30, 2 * pw - 28, 1, black, black);
    glyphs(2 * x + pw - broad("THE EVENING WHISTLE", 0) / 2, 2 * y + 20, "THE EVENING WHISTLE", black, 0, 0), glyphs(2 * x + 14, 2 * y + 20, date_of(f_slot_day(q->slot), true), grey, 0, 0), glyphs(2 * (x + pw) - 16 - broad("30p", 0), 2 * y + 20, "30p", grey, 0, 0);
    bool asks = q->kind == N_PRESS && waits(q), foot = waits(q) || (q->man < MEN && W.man[q->man].last) || q->kind == N_SCOUTED || q->kind == N_MEDAL || q->kind == N_CHALLENGE || q->kind == N_BOARD_BAD || q->kind == N_YOU_SACKED;
    int tx = x + 7, tw = pw - 18, ty = wrapped_in(tx, y + 20, tw, h, black, 1, 13) + 3, low = y + hh - (asks ? 54 : foot ? 21 : 5);
    clip(0, 0, 0, 0);
    int need = wrapped_in(tx, ty, tw, s, black, 0, 10);
    unclip();
    int room = low - need - 5;
    if (!asks && room > 34)
        photograph(tx, ty, tw, MIN(room, 84), q), ty += MIN(room, 84) + 5;
    clip(x, y, pw, hh - 3);
    wrapped_in(tx, ty, tw, s, black, 0, 10);
    unclip();
    for (int k = 0; asks && k < 3; k++) {
        x_words(h, sizeof h, x_ask[(unsigned)q->v % QUESTIONS].a[k].say, q->man, q->club);
        push(I_ANSWER, k, x + 5, y + hh - 53 + k * 16, pw - 12, 15, h, PLAIN);
    }
    int by = y + hh - 19;
    x += 5;
    if (q->kind == N_BID && waits(q)) {
        push(I_ANSWER, 1, x, by, 52, 15, "Sell him", GO), push(I_ANSWER, 0, x + 54, by, 46, 15, "Refuse", STOP), push(I_ANSWER, 2, x + 102, by, 68, 15, "Name a price", PLAIN);
        push(I_MAN, q->man, x + 172, by, 66, 15, "Look at him", PLAIN);
    } else if (q->kind == N_OFFER && waits(q)) {
        push(I_ANSWER, 1, x, by, 80, 15, "Take the job", GO), push(I_ANSWER, 0, x + 82, by, 70, 15, "No, thanks", STOP), push(I_CLUB, q->club, x + 154, by, 80, 15, "Look at them", PLAIN);
    } else if (q->kind == N_CONTRACT || q->kind == N_UNHAPPY || q->kind == N_HURT || q->kind == N_FIT || q->kind == N_WORLD_BUY || q->kind == N_BOUGHT || q->kind == N_PROMISE || q->kind == N_LENT || q->kind == N_FIRST_CAP || q->kind == N_CALLED || (q->kind == N_SCOUTED && q->man < MEN)) {
        if (q->man < MEN && W.man[q->man].last)
            push(I_MAN, q->man, x, by, 90, 15, "Look at him", PLAIN);
    } else if (q->kind == N_SCOUTED) {
        push(I_NAV, S_MARKET, x, by, 90, 15, "The short list", PLAIN);
    } else if (q->kind == N_MEDAL || q->kind == N_CHALLENGE) {
        push(I_NAV, S_OFFICE, x, by, 90, 15, "The office", PLAIN);
    } else if (q->kind == N_BOARD_BAD || q->kind == N_YOU_SACKED) {
        push(I_NAV, S_BOSS, x, by, 100, 15, "The Manager page", PLAIN);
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
    int px = BX, py = BY, pw = 214, ph = BH;
    lawn(2 * px, 2 * py, 2 * pw, 2 * ph);
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < 11; i++) {
            const struct place *q = &f_shape[t->shape].at[i];
            int x = px + pw * q->x / 100 - 12, y = MAX(i ? py + ph - 44 - (ph - 42) * (q->y - 4) / 80 : py + ph - 37, py + 3), m = t->pick[i], told = d_told(i);
            if (!pass) {                /* where he is told to go */
                int cx = 2 * x + 25, side = q->x < 45 ? 1 : q->x > 55 ? -1 : i & 1 ? 1 : -1;
                if (told == 1 && 2 * y - 2 * py < 70)   /* already as far up as there is: into the box */
                    arrow_to(cx + side * 22, 2 * y + 4, cx + side * 84, 2 * py + 10, 0xffe63c);
                else if (told == 1)
                    arrow_to(cx, 2 * y - 2, cx + side * 8, MAX(2 * y - 86, 2 * py + 8), 0xffe63c);
                else if (told == 2)
                    arrow_to(cx, 2 * y + 70, cx, MIN(2 * y + 124, 2 * (py + ph) - 8), 0x78dcff);
                else if (told == 3)
                    arrow_to(cx + side * 20, 2 * y + 2, lim(cx + side * 78, 2 * px + 8, 2 * (px + pw) - 8), MAX(2 * y - 46, 2 * py + 8), 0xffa040), arrow_to(cx - side * 20, 2 * y + 2, lim(cx - side * 78, 2 * px + 8, 2 * (px + pw) - 8), MAX(2 * y - 46, 2 * py + 8), 0xffa040);
                continue;
            }
            bool lit = see.spot == i || (see.spot >= 100 && see.spot - 100 == m), wrong = m < MEN && !(W.man[m].pos >> q->role & 1);
            if (lit || over_row(I_SPOT, i))
                line_box(2 * x - 6, 2 * y - 5, 62, 71, lit ? 0xffe63c : 0xffffff);
            if (m < MEN) {
                const struct man *p = &W.man[m];
                const char *nm = f_last(p);
                int w = width(nm) + 8, cx = lim(x + 12, px + w / 2 + 1, px + pw - w / 2 - 1), v = f_at(p, q->role);
                uint32_t bar = p->fit > 75 ? 0x3cb054 : p->fit > 55 ? 0xe8c028 : 0xe04038;
                great_shirt(x, y, i ? kit_of(W.me) : (struct kit){ 0, 8, 6, 5, 0 }, i + 1);
                plate(2 * cx - w, 2 * y + 46, 2 * w, 19, 0x1c3a9c, false), fade(2 * cx - w, 2 * y + 65, 2 * w, 3, 0x05070c, 0x05070c), fade(2 * cx - w, 2 * y + 65, 2 * w * p->fit / 100, 3, bar, bar);
                shadowed(cx - width(nm) / 2, y + 24, nm, f_able(p) ? WHITE : RED);
                tile(x + 23, y - 1, 15, num(v), v);
            } else {
                line_box(2 * x + 8, 2 * y + 6, 34, 34, 0xa8d0a8), centre(x + 13, y + 9, "?", GREY4);
            }
            if (m >= MEN || lit || over_row(I_SPOT, i) || wrong)        /* red: not where he plays */
                tag(x - 13, y, f_role[q->role], wrong ? 0xff3028 : line_colour[f_line(q->role)]);
            button_at(I_SPOT, i, x - 4, y - 2, 34, 35);
        }
    /* who may be picked */
    int lx = BX + pw + 3, lw = BW - pw - 3, n = by_place(W.me), rows = 13;
    panel_(lx, py, lw, 12 + rows * RH, "The squad");
    scroller(lx + lw - 33, py + 1, n, rows);
    text(lx + 176, py + 2, "Fit", GREY4);
    for (int r = 0; r < rows && see.top + r < n; r++) {
        int m = in_order[see.top + r], y = py + 12 + r * RH, at = place_in_team(m), c;
        const struct man *p = &W.man[m];
        char s[8];
        row_(lx, y, lw, RH, r, chosen(m));
        if (at >= 0 && at < 11 + f_bench(W.me)) {       /* his number, for Saturday */
            ksnprintf(s, sizeof s, at < 11 ? "%d" : "S%d", at < 11 ? at + 1 : at - 10);
            plate(2 * lx + 2, 2 * y + 1, 32, 19, at < 11 ? 0x1c3a9c : 0x50505a, false), glyphs(2 * lx + 18 - broad(s, 0) / 2, 2 * y + 15, s, 0xffffff, 0, 0);
        }
        put_in(lx + 20, y, 102, f_last(p), f_able(p) ? WHITE : GREY2);
        tag(lx + 124, y, f_role[f_main(p)], line_colour[f_line(f_main(p))]);
        int v = see.spot >= 0 && see.spot < 11 ? f_at(p, f_shape[t->shape].at[see.spot].role) : f_good(p);
        tile(lx + 144, y, 20, num(v), v);
        const char *st = state_of(p, &c);
        if (*st && !f_able(p))
            note_tag(lx + lw - 17, y, st, c);
        else
            meter(lx + 170, y + 3, 50, p->fit, 100, p->fit > 75 ? GREEN2 : p->fit > 55 ? GOLD2 : RED2);
        button_at(I_PICKMAN, m, lx, y, lw - 16, RH);
        plate(2 * (lx + lw) - 30, 2 * y + 1, 28, 19, over_row(I_MAN, m) ? 0xa4a4ac : 0x85858e, false), shadowed(lx + lw - 9, y + 1, "i", WHITE), button_at(I_MAN, m, lx + lw - 15, y, 15, RH);
    }
    /* how they play */
    int y = py + 12 + rows * RH + 3, w3 = (lw + 2) / 3;
    for (int i = 0; i < 9; i++)
        push2(I_SET, i, lx + i % 3 * w3, y + i / 3 * 18, w3 - 2, 17, set_name[i], setting(i), PLAIN);
    y += 55;
    bool one = see.spot > 0 && see.spot < 11;
    push2(I_RUN, 0, lx, y, 2 * w3 - 2, 17, one ? "What he is told (click to change)" : "Orders", one ? d_run[d_told(see.spot)] : "Click somebody on the grass first", one ? PLAIN : FAINT);
    int tr = f_trouble();
    push(I_SET, 9, lx + 2 * w3, y, lw - 2 * w3 - 27, 17, "Pick them", tr ? GO : PLAIN), push(I_SET, 10, lx + lw - 26, y, 26, 17, "Clear", PLAIN);
    if (tr) {
        char s[60];
        ksnprintf(s, sizeof s, "Needed: %s", f_role_long[f_shape[t->shape].at[tr - 1].role]), note_tag(px + pw - 3, py + 2, s, RED);
    }
}
static void squad_heads(int y, int x, int id, const char *s) { shadowed(x, y + 2, s, see.sort == id ? GOLD : GREY4), button_at(I_SORT, id, x - 3, y, width(s) + 6, 12); }
static void squad_lists(int c, int x, int y, int w, int h)      /* by where they play, in two columns */
{
    static const char *const part[4] = { "Goalkeepers", "Defenders", "Midfield", "Forwards" };
    int n = by_place(c), rh = (n + 4) * RH > 2 * h - 24 ? 9 : RH, rows = h / rh, cw = (w - 3) / 2, at = 0, line = -1;
    for (int k = 0; k < n; k++) {
        int m = in_order[k], l = f_line(f_main(&W.man[m]));
        const struct man *p = &W.man[m];
        if (l != line) {
            if (at % rows == rows - 1 || (l == 2 && at < rows))
                at += rows - at % rows;
            if (at < 2 * rows)
                plate(2 * (x + at / rows * (cw + 3)), 2 * (y + at % rows * rh), 2 * cw, 2 * rh - 1, 0x1b2468, false), shadowed(x + at / rows * (cw + 3) + 5, y + at % rows * rh + (rh - 9) / 2 + 1, part[l], WHITE);
            line = l, at++;
        }
        if (at >= 2 * rows)
            break;
        int xx = x + at / rows * (cw + 3), yy = y + at % rows * rh, no = c == W.me ? place_in_team(m) : -1;
        char s[16];
        row_(xx, yy, cw, rh, at, over_row(I_MAN, m));
        if (no >= 0 && no < 11 + f_bench(c))
            ksnprintf(s, sizeof s, no < 11 ? "%d" : "S%d", no < 11 ? no + 1 : no - 10), plate(2 * xx + 2, 2 * yy + 1, 32, 2 * rh - 3, no < 11 ? 0x1c3a9c : 0x50505a, false), glyphs(2 * xx + 18 - broad(s, 0) / 2, 2 * yy + rh + 4, s, 0xffffff, 0, 0);
        else
            plate(2 * xx + 2, 2 * yy + 1, 32, 2 * rh - 3, 0x1c2444, true);
        if (rh == RH)
            put_in(xx + 20, yy, 106, mname(m), f_able(p) ? WHITE : GREY2);
        else
            text_in(xx + 20, yy, 106, mname(m), f_able(p) ? WHITE : GREY2);
        text(xx + 130, yy + (rh - 7) / 2, num(f_age(p)), GREY4), text(xx + 145, yy + (rh - 7) / 2, f_role[f_main(p)], SKY), tile(xx + 161, yy - (rh < RH), 22, how_good(m), guess(m));
        state_tag(xx + cw - 2, yy - (rh < RH), p), button_at(I_MAN, m, xx, yy, cw, rh), at++;
    }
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
static void squad_of(int c, int x, int y, int w, int rows, int tab)     /* tab: 0 skills, 1 this season, 2 contracts */
{
    static const char *const kh[SKILLS] = { "Keep", "Tackle", "Head", "Pass", "Skill", "Shoot", "Pace", "Stam." };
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
    int sx = x + 192;
    head_(x, y, w, "Name"), button_at(I_SORT, 0, x, y, 40, 12);
    squad_heads(y, x + 134, 1, "Age"), squad_heads(y, x + 158, 2, "Ability");
    if (tab == 0) {
        for (int k = 0; k < SKILLS; k++)
            squad_heads(y, sx + 2 + k * 30, 3 + k, kh[k]);
    } else if (tab == 1) {
        squad_heads(y, sx + 2, 11, "Games"), squad_heads(y, sx + 42, 12, "Goals"), squad_heads(y, sx + 78, 17, "Assists"), squad_heads(y, sx + 122, 13, "Mark"), shadowed(sx + 158, y + 2, "Cards", GREY4);
    } else {
        squad_heads(y, sx + 2, 14, "Value"), squad_heads(y, sx + 52, 15, "Wage"), squad_heads(y, sx + 98, 16, "Until"), shadowed(sx + 138, y + 2, "Mood", GREY4);
    }
    scroller(x + w - 33, y + 1, n, rows);
    for (int r = 0; r < rows && see.top + r < n; r++) {
        int m = in_order[see.top + r], yy = y + 12 + r * RH;
        const struct man *p = &W.man[m];
        row_(x, yy, w, RH, r, over_row(I_MAN, m));
        bool know = f_known(m);
        tag(x + 1, yy, f_role[f_main(p)], line_colour[f_line(f_main(p))]);
        put_in(x + 20, yy, 112, mname(m), f_able(p) ? WHITE : GREY2);
        text(x + 137, yy + 2, num(f_age(p)), GREY4);
        tile(x + 158, yy, 28, how_good(m), guess(m));
        if (tab == 0) {
            for (int k = 0; k < SKILLS; k++)
                know ? tile(sx + k * 30, yy, 26, num(p->sk[k]), p->sk[k]) : (void)text(sx + 10 + k * 30, yy + 2, "-", GREY1);
        } else if (tab == 1) {
            char s[24];
            ksnprintf(s, sizeof s, p->subs ? "%d+%d" : "%d", p->apps, p->subs);
            put(sx + 4, yy, s, GREY4), put(sx + 46, yy, num(p->goals), p->goals ? WHITE : GREY1), put(sx + 84, yy, num(p->helps), p->helps ? WHITE : GREY1);
            if (p->apps + p->subs)
                ksnprintf(s, sizeof s, "%d.%d", f_avg(p) / 10, f_avg(p) % 10), tile(sx + 120, yy, 26, s, f_avg(p) >= 70 ? 90 : f_avg(p) >= 60 ? 60 : 30);
            for (int k = 0; k < MIN(p->booked, 6); k++)
                box(sx + 158 + k * 6, yy + 2, 4, 6, GOLD);
            for (int k = 0; k < p->off; k++)
                box(sx + 158 + (MIN(p->booked, 6) + k) * 6, yy + 2, 4, 6, RED);
        } else {
            put(sx, yy, cash(f_value(p)), GREY4), put(sx + 50, yy, cash(p->wage), GREY4), put(sx + 98, yy, num(p->until + 1990), p->until + 90 <= W.year + 1 ? RED : GREY4);
            meter(sx + 138, yy + 3, 54, p->mood, 100, p->mood > 50 ? GREEN2 : p->mood > 25 ? GOLD2 : RED2);
        }
        if (tab)
            state_tag(x + w - 2, yy, p);
        button_at(I_MAN, m, x, yy, w, RH);
    }
}
static const char *const squad_tabs[3] = { "Skills", "This season", "Contracts" };
static void draw_squad(void)
{
    static const char *const t[4] = { "The list", "Skills", "This season", "Contracts" };
    char s[80];
    tabs(BX, BY, 4, t, 74);
    ksnprintf(s, sizeof s, "%d players, %s a week", f_nsquad[W.me], cash(f_wage_bill(W.me)));
    put_right(BX + BW - 4, BY + 1, s, WHITE);
    see.tab ? squad_of(W.me, BX, BY + 15, BW, 19, see.tab - 1) : squad_lists(W.me, BX, BY + 15, BW, BH - 15);
}
/* ---- one player: 0 his page, 1 beside one of ours ---- */
static bool sent_to(int i)
{
    for (int k = 0; k < 6; k++)
        if (W.scouted[k] == i)
            return true;
    return false;
}
static void man_acts(void)              /* in place of the pages: what may be done with him */
{
    int i = lim(see.man, 0, MEN - 1);
    const struct man *m = &W.man[i];
    bool mine = m->club == W.me && W.me != FREE, ours = m->lender == FREE, can = W.me != FREE;
    int n = 0, w = BW / 7;
    if (!m->last)
        return;
#define ACT(what, a, b, look) (push2(I_DOMAN, what, BX + n * w, 29, n == 6 ? BW - 6 * w : w - 2, 18, a, b, look), n++)
    if (mine) {
        ACT(DO_LIST, "For sale", m->flags & T_LISTED ? "He is" : "Put him up", !ours ? FAINT : m->flags & T_LISTED ? LIT : PLAIN), ACT(DO_LOANS, "For loan", m->flags & T_LOANS ? "He is" : "Offer him", !ours ? FAINT : m->flags & T_LOANS ? LIT : PLAIN);
        ACT(DO_KEEP, "Not for sale", m->flags & T_KEEP ? "At any price" : "Say so", !ours ? FAINT : m->flags & T_KEEP ? LIT : PLAIN), ACT(DO_TERMS, "Contract", "A new one", ours ? PLAIN : FAINT);
        ACT(DO_WORD, "A word", x_word(i) ? "Had it" : "In the office", x_word(i) ? FAINT : PLAIN), ACT(DO_FREE, ours ? "Let him go" : "Send back", ours ? "For nothing" : "To his club", STOP);
    } else {
        ACT(DO_BUY, m->club == FREE ? "Sign him" : "Buy him", m->club == FREE ? "He is free" : "Make an offer", can ? GO : FAINT), ACT(DO_BORROW, "Borrow him", "For half a year", can && m->club != FREE ? PLAIN : FAINT);
        ACT(DO_WATCH, "Short list", m->flags & T_WATCH ? "He is on it" : "Put him on it", m->flags & T_WATCH ? LIT : PLAIN), ACT(DO_SCOUT, "Scout him", f_known(i) ? "We know him" : sent_to(i) ? "On his way" : "Send somebody", f_known(i) || !can || sent_to(i) ? FAINT : PLAIN);
        n++, n++;
    }
    n = 6, ACT(DO_BESIDE, "Compare", see.tab ? "Back to him" : "With one of ours", can && f_nsquad[W.me] > 1 ? (see.tab ? LIT : PLAIN) : FAINT);
#undef ACT
}
static uint32_t able_ink(int v) { return v >= 17 ? 0xffe63c : v >= 13 ? 0x8cf09c : v >= 8 ? 0xffffff : 0xa4b0d8; }
static void able_row(int x, int y, int w, int r, const char *name, int v)       /* v: 0, nobody knows */
{
    char s[8];
    row_(x, y, w, RH, r, false), shadowed(x + 4, y + 2, name, WHITE), ksnprintf(s, sizeof s, v ? "%d" : "?", v);
    glyphs(2 * (x + w) - 8 - broad(s, 3) + 1, 2 * y + 18, s, 0x05070c, 3, 0), glyphs(2 * (x + w) - 8 - broad(s, 3), 2 * y + 17, s, v ? able_ink(v) : 0x6c7cac, 3, 0);
}
static int beside(void)                 /* one of ours to put next to him */
{
    int n = f_nsquad[W.me], best = -1, role = f_main(&W.man[see.man]);
    for (int k = 0; k < n; k++)
        if (f_squad[W.me][k] == see.with && see.with != see.man)
            return see.with;
    for (int k = 0; k < n; k++) {
        int m = f_squad[W.me][k];
        if (m != see.man && (best < 0 || f_at(&W.man[m], role) > f_at(&W.man[best], role)))
            best = m;
    }
    return see.with = best;
}
static void draw_beside(void)
{
    int a = see.man, b = beside();
    if (b < 0)
        return;
    bool know = f_known(a);
    for (int e = 0; e < 2; e++) {       /* who they are */
        const struct man *m = &W.man[e ? b : a];
        int x = BX + e * 235, w = 233;
        char s[90];
        panel_(x, BY, w, 30, 0), great_shirt(x + 3, BY + 3, m->club < CLUBS ? kit_of(m->club) : (struct kit){ 0, 6, 6, 6, 0 }, 0);
        put_in(x + 34, BY + 2, 130, mname(e ? b : a), WHITE), ksnprintf(s, sizeof s, "%s, %d. %s", f_role_long[f_main(m)], f_age(m), cash(f_value(m))), text(x + 34, BY + 17, s, SKY);
        tile(x + w - 34, BY + 3, 30, how_good(e ? b : a), guess(e ? b : a));
        if (e)
            push(I_WITH, -1, x + w - 34, BY + 15, 15, 12, "<", PLAIN), push(I_WITH, 1, x + w - 19, BY + 15, 15, 12, ">", PLAIN);
    }
    int gk = W.man[a].pos == 1, ahead[2] = { 0, 0 };
    for (int g = 0; g < 4; g++) {
        int x = BX + (g & 1) * 235, y = BY + 33 + g / 2 * 93, w = 233;
        panel_(x, y, w, 12 + 6 * 13, d_group[gk][g]);
        for (int k = 0; k < 6; k++) {
            int yy = y + 12 + k * 13, i = g * 6 + k, va = know ? d_able(&W.man[a], i) : 0, vb = d_able(&W.man[b], i);
            char s[8];
            row_(x, yy, w, 13, k, false), centre(x + w / 2, yy + 3, d_name[gk][i], WHITE);
            ahead[0] += know && va > vb, ahead[1] += know && vb > va;
            for (int e = 0; e < 2; e++) {       /* bars that grow from the middle */
                int v = e ? vb : va, len = v * 5;
                uint32_t c = !know ? 0x3c4a78 : (e ? vb > va : va > vb) ? 0x2c9c50 : va == vb ? 0x5c6cb0 : 0x3c4a78;
                int bx = e ? 2 * x + w + 78 : 2 * x + w - 78 - len;
                if (v)
                    plate(bx, 2 * yy + 7, len, 13, c, false);
                ksnprintf(s, sizeof s, v ? "%d" : "?", v), glyphs(e ? 2 * (x + w) - 8 - broad(s, 3) : 2 * x + 8, 2 * yy + 20, s, v ? able_ink(v) : 0x6c7cac, 3, 0);
            }
        }
    }
    char s[140];
    if (know)
        ksnprintf(s, sizeof s, "%s is the better at %d of them, %s at %d.", f_last(&W.man[a]), ahead[0], f_last(&W.man[b]), ahead[1]);
    else
        ksnprintf(s, sizeof s, "Nobody here has seen %s play. Send a scout.", f_last(&W.man[a]));
    put_mid(SW_ / 2, BY + BH - 15, s, GOLD);
}

/* ---- one player ---- */
static void draw_man(void)
{
    int i = see.man, x = BX, y = BY;
    const struct man *m = &W.man[i];
    if (!m->last) {
        panel_(x, y, BW, 40, "He has gone"), push(I_BACK, 0, x + 6, y + 18, 60, 14, "Back", PLAIN);
        return;
    }
    if (see.tab && W.me != FREE) {
        draw_beside();
        return;
    }
    bool mine = m->club == W.me && W.me != FREE, know = f_known(i);
    int gk = m->pos == 1, yy, mo, d;
    char s[160];
    /* who he is, in a line */
    f_date(m->born, &yy, &mo, &d);
    ksnprintf(s, sizeof s, "%s. Born %d %s %d in %s (%d). %s%d cap%s.", m->club < CLUBS ? clubname(m->club) : "Without a club", d, f_month[mo - 1], yy, f_land(m->nation), f_age(m), m->caps ? "" : "", m->caps, m->caps == 1 ? "" : "s");
    box(x, y, BW, 13, NAVY), glyphs(SW_ - broad(s, broad(s, 3) < 2 * BW - 12 ? 3 : 0) / 2 + 1, 2 * y + 20, s, 0x05070c, broad(s, 3) < 2 * BW - 12 ? 3 : 0, 0), glyphs(SW_ - broad(s, broad(s, 3) < 2 * BW - 12 ? 3 : 0) / 2, 2 * y + 19, s, 0x78f0ff, broad(s, 3) < 2 * BW - 12 ? 3 : 0, 0);
    if (m->club < CLUBS)
        button_at(I_CLUB, m->club, x, y, BW, 13);
    y += 15;
    /* what he can do, out of twenty, in four lots */
    for (int g = 0; g < 4; g++) {
        int gx = x + g * 118, gw = g == 3 ? BW - 354 : 116;
        panel_(gx, y, gw, 12 + 6 * RH, d_group[gk][g]);
        for (int k = 0; k < 6; k++)
            able_row(gx, y + 12 + k * RH, gw, k, d_name[gk][g * 6 + k], know ? d_able(m, g * 6 + k) : 0);
    }
    y += 12 + 6 * RH + 3;
    /* and the eight skills that training is about, of a hundred */
    for (int k = 0; k < SKILLS; k++) {
        int sx = x + k * 52, sw = 50;
        bool on = mine && m->train == k + 1, over = mine && over_row(I_SKILL, k);
        plate(2 * sx, 2 * y, 2 * sw, 48, on ? 0x474750 : over ? 0x3450b8 : 0x1c3a9c, on), centre(sx + sw / 2, y + 2, f_skill[k], on ? GOLD : GREY4);
        ksnprintf(s, sizeof s, know ? "%d" : "?", m->sk[k]), glyphs(2 * sx + sw - broad(s, 1) / 2 + 2, 2 * y + 43, s, 0x05070c, 1, 0), glyphs(2 * sx + sw - broad(s, 1) / 2, 2 * y + 41, s, know ? good_tile(m->sk[k]) : 0x6c7cac, 1, 0);
        if (mine)
            button_at(I_SKILL, k, sx, y, sw, 24);
    }
    plate(2 * (x + 416), 2 * y, 104, 48, 0x85858e, false), centre(x + 442, y + 2, places(m), WHITE);
    { const char *q = how_good(i); glyphs(2 * (x + 442) - broad(q, 1) / 2 + 2, 2 * y + 43, q, 0x05070c, 1, 0), glyphs(2 * (x + 442) - broad(q, 1) / 2, 2 * y + 41, q, 0xffe63c, 1, 0); }
    y += 27;
    /* season by season */
    int tw = 268, h = BY + BH - y, all[3] = { 0 }, r = 0;
    panel_(x, y, tw, h, "Season by season");
    static const char *const col[4] = { "Games", "Goals", "Assists", "Mark" };
    static const int16_t cx[4] = { 146, 178, 214, 250 };
    for (int k = 0; k < 4; k++)
        plate(2 * (x + cx[k]) - (k == 2 ? 36 : 30), 2 * y + 3, k == 2 ? 72 : 60, 18, 0x85858e, false), centre(x + cx[k], y + 2, col[k], WHITE);
    for (int k = -1; k < YEARS; k++) {
        struct season q = k < 0 ? (struct season){ W.year, m->club, (uint8_t)(m->apps + m->subs - XD.apps[i]), (uint8_t)(m->goals - XD.goals[i]), (uint8_t)(m->helps - XD.helps[i]), (uint8_t)f_avg(m) } : XD.was[i][k];
        int ry = y + 12 + r * RH;
        if (k >= 0 && !q.year)
            break;
        all[0] += q.apps, all[1] += q.goals, all[2] += q.helps;
        row_(x, ry, tw, RH, r++, false), ksnprintf(s, sizeof s, "%d-%02d", 1900 + q.year, (q.year + 1) % 100), text(x + 4, ry + 2, s, k < 0 ? GOLD : GREY3), put_in(x + 46, ry, 86, q.club < CLUBS ? cl(q.club) : "-", WHITE);
        int v[3] = { q.apps, q.goals, q.helps };
        for (int e = 0; e < 3; e++)
            tile(x + cx[e] - 13, ry, 26, num(v[e]), v[e] ? 50 : 0);
        ksnprintf(s, sizeof s, q.mark && q.apps ? "%d.%d" : "-", q.mark / 10, q.mark % 10), tile(x + cx[3] - 13, ry, 26, s, q.mark >= 70 ? 90 : 50);
    }
    if (r < 8 && y + 12 + (r + 1) * RH <= BY + BH) {
        int ry = y + 12 + r * RH;
        row_(x, ry, tw, RH, r, false), put(x + 46, ry, "In all", GOLD);
        for (int e = 0; e < 3; e++)
            tile(x + cx[e] - 13, ry, 26, num(all[e]), 90);
    }
    yy = y + 12 + (r + 1) * RH;
    if (know && BY + BH - yy >= 54) {   /* in words, while there is room */
        bool told[ABLES] = { false };
        panel_(x, yy, tw, BY + BH - yy, "What the coaches see");
        for (int line = 0; line < 2; line++) {
            int k = ksnprintf(s, sizeof s, line ? "Not his game: " : "Best at ");
            for (int n = 0; n < 3; n++) {
                int top = -1;
                for (int a = 0; a < ABLES; a++)
                    if (!told[a] && (!gk || line == 0 || a > 5) && (top < 0 || (line ? d_able(m, a) < d_able(m, top) : d_able(m, a) > d_able(m, top))))
                        top = a;
                told[top] = true, k += ksnprintf(s + k, sizeof s - (size_t)k, "%s%s (%d)", n == 2 ? " and " : n ? ", " : "", d_name[gk][top], d_able(m, top));
            }
            shadowed(x + 5, yy + 15 + line * 12, s, line ? GREY4 : WHITE);
        }
        int lead = d_able(m, AB_LEAD), nerve = d_able(m, AB_NERVE), cross = d_able(m, AB_CROSS);
        shadowed(x + 5, yy + 39, lead > 15 ? "A captain, if you want one." : nerve > 15 ? "The one for a penalty in the last minute." : !gk && cross > 15 ? "Let him take the corners." : lead < 6 ? "Says nothing in the dressing room." : "An honest professional.", SKY);
    }
    /* how he is */
    int hx = x + tw + 3, hw = BW - tw - 3, n = 0;
    panel_(hx, y, hw, h, "How he is"), state_tag(hx + hw - 3, y + 1, m);
    static const char *const how[4] = { "Fitness", "Mood", "Form", "Booked" };
#define FACT(l, ...) (row_(hx, y + 12 + n * RH, hw, RH, n, false), shadowed(hx + 4, y + 14 + n * RH, l, GREY4), ksnprintf(s, sizeof s, __VA_ARGS__), put_right(hx + hw - 4, y + 12 + n * RH, s, WHITE), n++)
    int v[3] = { m->fit, m->mood, m->form };
    for (int k = 0; k < (mine ? 3 : 1); k++)
        row_(hx, y + 12 + n * RH, hw, RH, n, false), shadowed(hx + 4, y + 14 + n * RH, how[k], GREY4), meter(hx + 62, y + 15 + n * RH, hw - 67, v[k], 100, v[k] > 50 ? GREEN2 : v[k] > 25 ? GOLD2 : RED2), n++;
    if (m->hurt)
        FACT("Hurt", "%s", f_wound[m->wound % 12]);
    FACT("Value", "%s", cash(f_value(m)));
    if (m->club != FREE)
        FACT("Contract", "%s a week to %d", cash(m->wage), m->until + 1990);
    if (m->lender != FREE)
        FACT("On loan from", "%s", cl(m->lender));
    if (n < 7)
        FACT("Cards", "%d booked, %d sent off", m->booked, m->off);
    if (know && f_age(m) < 24 && n < 8)
        row_(hx, y + 12 + n * RH, hw, RH, n, false), shadowed(hx + 4, y + 14 + n * RH, m->could - f_good(m) > 20 ? "He could go a very long way." : m->could - f_good(m) > 8 ? "There is more to come from him." : "He is as good as he will be.", SKY), n++;
    if (mine && n < 8)
        row_(hx, y + 12 + n * RH, hw, RH, n, false), shadowed(hx + 4, y + 14 + n * RH, "Click a skill for extra training on it.", GREY2), n++;
#undef FACT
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
    bool was_changed = see.changed;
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
    case DO_BESIDE: see.tab = !see.tab, see.changed = was_changed; break;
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
    int w = 300, h = 122, x = BX + (BW - w) / 2, y = 92, i = see.deal_man;
    nhot = 0;                           /* nothing else can be clicked */
    for (int j = 54; j < PH; j++)       /* the page goes dark */
        for (int k = 0; k < PW; k++)
            scr[j][k] = scr[j][k] >> 1 & 0x7f7f7f;
    fill(2 * x - 3, 2 * y - 3, 2 * w + 6, 2 * h + 6, INK), plate(2 * x, 2 * y, 2 * w, 2 * h, 0x3c3c48, false);
    char s[160];
    const struct man *m = &W.man[lim(i, 0, MEN - 1)];
    if (see.deal == DEAL_WORD) {
        ksnprintf(s, sizeof s, "In your office: %s", mname(lim(i, 0, MEN - 1))), head_(x + 2, y + 2, w - 4, s);
        for (int k = 0; k < SAYS; k++)
            push(I_DEAL, 20 + k, x + 10, y + 20 + k * 18, w - 20, 16, x_say[k], PLAIN);
        push(I_DEAL, 5, x + w - 90, y + h - 21, 80, 16, "Never mind", PLAIN);
        return;
    }
    if (see.deal == DEAL_SAID || see.deal == DEAL_RESIGN) {
        head_(x + 2, y + 2, w - 4, see.deal == DEAL_SAID ? "Well..." : "Resign?");
        wrapped_in(x + 10, y + 24, w - 20, see.said, 0xffffff, 3, 13);
        if (see.deal == DEAL_RESIGN)
            push(I_DEAL, 9, x + 10, y + h - 21, 90, 16, "Resign", STOP), push(I_DEAL, 5, x + w - 100, y + h - 21, 90, 16, "Stay", GO);
        else
            push(I_DEAL, 5, x + w - 90, y + h - 21, 80, 16, "Right", PLAIN);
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
    put_in(x + 10, y + 17, w - 20, s, WHITE);
    int yy = y + 33;
    push(I_DEAL, 0, x + 10, yy, 26, 22, "--", PLAIN), push(I_DEAL, 1, x + 38, yy, 22, 22, "-", PLAIN), push(I_DEAL, 2, x + w - 60, yy, 22, 22, "+", PLAIN), push(I_DEAL, 3, x + w - 36, yy, 26, 22, "++", PLAIN);
    plate(2 * (x + 62), 2 * yy, 2 * w - 248, 44, 0x1c3a9c, true);
    ksnprintf(s, sizeof s, wage ? "~%s a week" : "~%s", num(see.deal_v)), glyphs(2 * x + w - broad(s, 1) / 2 + 2, 2 * yy + 32, s, 0x05070c, 1, 0), glyphs(2 * x + w - broad(s, 1) / 2, 2 * yy + 30, s, 0xffe63c, 1, 0);
    if (wage) {
        put(x + 10, yy + 27, "For", WHITE);
        for (int k = 1; k <= 5; k++)
            push(I_DEAL, 10 + k, x + 38 + (k - 1) * 30, yy + 25, 28, 15, num(k), see.deal_years == k ? LIT : PLAIN);
        put(x + 194, yy + 27, "years", WHITE);
    }
    text_in(x + 10, y + h - 33 + (wage ? 1 : -8), w - 20, see.said, ORANGE);
    push(I_DEAL, 4, x + 10, y + h - 21, 110, 16, see.deal == DEAL_ASK ? "Ask for that" : "Offer that", GO), push(I_DEAL, 5, x + w - 90, y + h - 21, 80, 16, "Leave it", PLAIN);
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
    int x = BX, y = BY, n = by_place(W.me), rows = 20, lw0 = 150;
    panel_(x, y, lw0, 12 + TRAININGS * 15 + 2, "This week's training");
    for (int i = 0; i < TRAININGS; i++)
        push(I_TRAIN, i, x + 2, y + 13 + i * 15, lw0 - 4, 14, f_training[i], W.training == i ? LIT : PLAIN);
    y += 12 + TRAININGS * 15 + 5;
    static const char *const eff[3] = { "Easy", "Normal", "Hard" };
    panel_(x, y, lw0, 30, "How hard");
    for (int i = 0; i < 3; i++)
        push(I_EFFORT, i, x + 2 + i * 49, y + 13, 48, 15, eff[i], W.effort == i ? LIT : PLAIN);
    y += 33;
    panel_(x, y, lw0, BY + BH - y, "The coaches say");
    wrapped(x + 5, y + 16, lw0 - 10, "Hard work makes them better, and more of them hurt. What the week is about grows quickest; those under 21 grow most, if they play.\n\nClick extra work to change it.", GREY4);
    int lx = BX + lw0 + 3, lw = BW - lw0 - 3;
    panel_(lx, BY, lw, BH, "The squad");
    shadowed(lx + 136, BY + 2, "Fit", GREY4), shadowed(lx + 188, BY + 2, "Mood", GREY4), shadowed(lx + 240, BY + 2, "Extra work", GREY4);
    scroller(lx + lw - 33, BY + 1, n, rows);
    for (int r = 0; r < rows && see.top + r < n; r++) {
        int m = in_order[see.top + r], yy = BY + 12 + r * RH;
        const struct man *p = &W.man[m];
        row_(lx, yy, lw, RH, r, over_row(I_MAN, m));
        tag(lx + 1, yy, f_role[f_main(p)], line_colour[f_line(f_main(p))]), put_in(lx + 20, yy, 112, mname(m), f_able(p) ? WHITE : GREY2), button_at(I_MAN, m, lx, yy, 184, RH);
        if (p->hurt)
            state_tag(lx + 180, yy, p);
        else
            meter(lx + 136, yy + 3, 46, p->fit, 100, p->fit > 75 ? GREEN2 : p->fit > 55 ? GOLD2 : RED2);
        meter(lx + 188, yy + 3, 46, p->mood, 100, p->mood > 50 ? GREEN2 : p->mood > 25 ? GOLD2 : RED2);
        push(I_SKILL, 100 + m, lx + 240, yy, lw - 242, RH - 1, p->train ? f_skill[(p->train - 1) % SKILLS] : "-", PLAIN);
    }
}

/* ---- games ---- */
static int list_at(int x, int y, int w, int rows, const uint16_t *g, int n, bool ours)
{
    for (int r = 0; r < rows && see.top + r < n; r++) {
        const struct game *q = &W.game[g[see.top + r]];
        int yy = y + r * RH, h = q->home, a = q->away;
        row_(x, yy, w, RH, r, q->slot == W.slot && ours);
        char s[60];
        if (ours) {
            bool home = h == W.me;
            shadowed(x + 4, yy + 2, date_of(f_slot_day(q->slot), false), GREY4);
            text_in(x + 60, yy + 2, 142, q->comp == C_LEAGUE ? "League" : comp_of(q), q->comp == C_LEAGUE ? GREY3 : SKY);
            little_shirt(x + 204, yy + 2, kit_of(home ? a : h)), put_in(x + 217, yy, 100, cl(home ? a : h), WHITE);
            tag(x + 320, yy, q->flags & G_NEUTRAL ? "N" : home ? "H" : "A", home ? 0xffe63c : 0x70788c);
            if (q->flags & G_DONE) {
                int us = home ? q->h : q->a, th = home ? q->a : q->h, up = home ? q->ph : q->pa, tp = home ? q->pa : q->ph;
                bool won = us > th || (us == th && up > tp), level = us == th && up == tp;
                plate(2 * (x + 340), 2 * yy + 1, 30, 19, won ? 0x1f7a3c : level ? 0x5c5c66 : 0xa02428, false), centre(x + 347, yy + 2, won ? "W" : level ? "D" : "L", WHITE);
                ksnprintf(s, sizeof s, "%d-%d", us, th), put(x + 361, yy, s, won ? GREEN : level ? GREY4 : RED);
                if (us == th && up != tp)
                    shadowed(x + 388, yy + 2, "pens", GREY3);
                put_right(x + w - 4, yy, num(q->gate * 10), GREY3);
            }
            button_at(I_CLUB, home ? a : h, x, yy, w, RH);
        } else {
            int mid = x + w / 2;
            little_shirt(mid - 32, yy + 2, kit_of(h)), little_shirt(mid + 23, yy + 2, kit_of(a)), put_right(mid - 37, yy, cl(h), h == W.me ? GOLD : WHITE), put(mid + 37, yy, cl(a), a == W.me ? GOLD : WHITE);
            plate(2 * mid - 38, 2 * yy + 1, 76, 19, 0x1c3a9c, true);
            if (q->flags & G_DONE)
                ksnprintf(s, sizeof s, "%d - %d", q->h, q->a);
            else
                ksnprintf(s, sizeof s, "v");
            put_mid(mid, yy, s, q->flags & G_DONE ? GOLD : GREY3);
            if (q->flags & G_DONE && q->ph != q->pa)
                ksnprintf(s, sizeof s, "%d-%d pens", q->ph, q->pa), right(x + w - 4, yy + 2, s, GREY3);
            else if (q->flags & G_DONE)
                right(x + w - 4, yy + 2, num(q->gate * 10), GREY3);
            button_at(I_CLUB, h, x, yy, w / 2, RH), button_at(I_CLUB, a, mid, yy, w / 2, RH);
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
    tabs(BX, BY, 2, t, 84);
    int rows = (BH - 27) / RH, y = BY + 15;
    panel_(BX, y, BW, BH - 15, 0);
    if (see.tab == 0) {
        int n = games_of(W.me), v[6] = { 0 };
        char s[80];
        for (int i = 0; i < n; i++) {
            const struct game *q = &W.game[some[i]];
            if (!(q->flags & G_DONE) || q->comp == C_FRIEND)
                continue;
            int us = q->home == W.me ? q->h : q->a, th = q->home == W.me ? q->a : q->h;
            v[us > th ? 0 : us == th ? 1 : 2]++, v[3] += us, v[4] += th;
        }
        ksnprintf(s, sizeof s, "Won %d, drew %d, lost %d. Goals: %d for, %d against.", v[0], v[1], v[2], v[3], v[4]), put_right(BX + BW - 4, BY + 1, s, WHITE);
        head_(BX, y, BW, "Our season"), right(BX + BW - 40, y + 2, "Crowd", GREY4);
        scroller(BX + BW - 33, y + 1, n, rows), list_at(BX, y + 12, BW, rows, some, n, true);
        return;
    }
    int n = 0;
    arrows(I_DAY, BX + 176, BY, 150, date_of(f_slot_day(see.day), true));
    arrows(I_DIV, BX + 330, BY, BW - 330, see.div < DIVS ? f_div[see.div] : "Cups");
    for (int i = 0; i < W.ngames; i++)
        if (W.game[i].slot == see.day && (see.div < DIVS ? W.game[i].comp == C_LEAGUE && W.club[W.game[i].home].div == see.div : W.game[i].comp != C_LEAGUE && W.game[i].comp != C_FRIEND))
            some[n++] = (uint16_t)i;
    head_(BX, y, BW, see.div < DIVS ? f_div[see.div] : "Cup ties");
    scroller(BX + BW - 33, y + 1, n, rows);
    if (!n)
        put_mid(SW_ / 2, BY + 80, "Nothing on that day.", GREY3);
    list_at(BX, y + 12, BW, rows, some, n, false);
}
static void table_row(int x, int yy, int rh, int i, int c)      /* its number, shirt and name */
{
    row_(x, yy, BW, rh, i, c == W.me), plate(2 * x + 8, 2 * yy + 1, 32, 2 * rh - 3, 0x50505a, false), centre(x + 12, yy + (rh - 7) / 2, num(i + 1), WHITE);
    little_shirt(x + 32, yy + (rh - 7) / 2, kit_of(c)), shadowed(x + 46, yy + (rh - 7) / 2, cl(c), WHITE);
}
static void draw_tables(void)
{
    uint8_t t[24];
    int n = f_table(see.div % DIVS, t), d = see.div % DIVS, rh = n > 20 ? 9 : 10, up_ = (rh - 7) / 2;
    char s[80];
    static const uint8_t up[DIVS] = { 0, 2, 2, 3, 1, 0, 1, 2, 2 }, po[DIVS] = { 0, 6, 6, 7, 0, 0, 2, 0, 0 }, down[DIVS] = { 3, 3, 4, 1, 0, 1, 2, 2, 0 };
    int y = BY, x = BX;
    panel_(x, y, BW, 13 + n * rh, 0), plate(2 * x, 2 * y, 2 * BW, 26, 0x1b2468, false);
    arrows(I_DIV, x, y, 150, f_div[d]);
    static const char *const h[8] = { "P", "W", "D", "L", "F", "A", "GD", "Pts" };
    static const int16_t hx[8] = { 176, 200, 224, 248, 274, 300, 330, 362 };
    for (int i = 0; i < 8; i++)
        plate(2 * (x + hx[i]) - 40, 2 * y + 3, 42, 20, 0x85858e, false), centre(x + hx[i] - 9, y + 3, h[i], WHITE);
    shadowed(x + 394, y + 3, "Last six", WHITE);
    for (int i = 0; i < n; i++) {
        int c = t[i], yy = y + 13 + i * rh;
        const struct row *r = &W.club[c].t;
        table_row(x, yy, rh, i, c);
        int mark = i < up[d] ? GREEN : i < po[d] ? GOLD : i >= n - down[d] ? RED : d == S1 && i == 8 ? GOLD : (d == E1 && i < 5) || (d == S1 && i < 3) ? SKY : CLEAR;
        if (mark)
            box(x, yy, 3, rh - 1, mark);
        if (r->was && f_played(r) > 1 && r->was != i + 1)
            text(x + 22, yy + up_, r->was > i + 1 ? "^" : "_", r->was > i + 1 ? GREEN : RED);
        int v[8] = { f_played(r), r->w[0] + r->w[1], r->d[0] + r->d[1], r->l[0] + r->l[1], f_for(r), f_against(r), f_for(r) - f_against(r), f_points(r) };
        for (int k = 0; k < 8; k++) {
            ksnprintf(s, sizeof s, k == 6 && v[k] > 0 ? "+%d" : "%d", v[k]);
            if (k == 7)
                plate(2 * (x + hx[k]) - 42, 2 * yy, 46, 2 * rh - 1, 0x1c3a9c, true);
            centre(x + hx[k] - 9, yy + up_, s, k == 7 ? GOLD : k == 6 ? (v[k] > 0 ? GREEN : v[k] < 0 ? RED : GREY4) : WHITE);
        }
        form_(x + 394, yy + up_, W.club[c].form);
        button_at(I_CLUB, c, x, yy, BW, rh);
    }
    const int after[4] = { up[d], po[d], n - down[d], d == E1 ? 5 : d == S1 ? 3 : 0 };
    for (int k = 0; k < 4; k++)         /* a broken line where it matters */
        for (int i = 0; after[k] > 0 && after[k] < n && i < BW - 4; i += 7)
            fill(2 * (x + 3 + i), 2 * (y + 13 + after[k] * rh) - 2, 8, 2, k == 0 ? GREEN : k == 1 ? GOLD : k == 2 ? RED : SKY);
    if (n <= 20)
        shadowed(x + 4, y + 15 + n * rh, d == E1 || d == S1 ? "Blue plays in Europe, red goes down." : "Green goes up, yellow plays off, red goes down.", GREY4);
    else
        shadowed(x + 4, y + 14 + n * rh, d == E5 ? "The winners go up into the Football League." : "Green goes up, yellow plays off, red goes down.", GREY4);
    if (n == 10) {                      /* there is room for how it is at home and away */
        int yy = y + 13 + 100 + 11;
        panel_(x, yy, BW, 113, "At home and away"), shadowed(x + 176, yy + 2, "At home", GREY4), shadowed(x + 326, yy + 2, "Away", GREY4);
        for (int i = 0; i < n; i++) {
            const struct row *r = &W.club[t[i]].t;
            int ry = yy + 12 + i * 10;
            table_row(x, ry, 10, i, t[i]), button_at(I_CLUB, t[i], x, ry, BW, 10);
            for (int k = 0; k < 2; k++) {
                ksnprintf(s, sizeof s, "%d-%d-%d", r->w[k], r->d[k], r->l[k]), shadowed(x + 176 + k * 150, ry + 1, s, WHITE);
                ksnprintf(s, sizeof s, "%d : %d", r->f[k], r->a[k]), shadowed(x + 236 + k * 150, ry + 1, s, GREY3);
            }
        }
    }
}
static void draw_cups(void)
{
    int comp = lim(see.comp, C_FA, C_CWC), n = 0, rows = (BH - 27) / RH;
    see.round = lim(see.round, 0, f_cup[comp].n - 1);
    arrows(I_COMP, BX, BY, 232, f_comp[comp]), arrows(I_ROUND, BX + 235, BY, BW - 235, f_round_name(comp, see.round));
    int y = BY + 15;
    panel_(BX, y, BW, BH - 15, 0);
    char s[90];
    const struct champs *was = &W.champs[MAX(W.nchamps - 1, 0)], *now = &W.champs[MIN(W.nchamps, 39)];
    int holder = now->cup[comp] != FREE ? now->cup[comp] : was->cup[comp];
    ksnprintf(s, sizeof s, now->cup[comp] != FREE ? "Won by %s" : "Holders: %s", clubname(holder));
    head_(BX, y, BW, s);
    if (comp == C_EC && see.round == 1 && W.groups_on) {
        for (int g = 0; g < 4; g++) {
            uint8_t o[4];
            f_group_order(g, o);
            int x = BX + 2 + (g & 1) * 234, yy = y + 15 + g / 2 * 60, w = 230;
            ksnprintf(s, sizeof s, "Group %c", 'A' + g), head_(x, yy, w, s), right(x + w - 4, yy + 2, "P  F-A  Pts", GREY4);
            for (int i = 0; i < 4; i++) {
                const struct row *r = &W.gt[o[i]];
                int c = W.group[o[i]], ry = yy + 12 + i * RH;
                row_(x, ry, w, RH, i, c == W.me);
                if (i < 2)
                    box(x, ry, 2, RH - 1, GREEN);
                little_shirt(x + 5, ry + 2, kit_of(c)), put(x + 19, ry, cl(c), WHITE);
                ksnprintf(s, sizeof s, "%d  %d-%d  %d", f_played(r), f_for(r), f_against(r), f_points(r)), put_right(x + w - 4, ry, s, GREY4);
                button_at(I_CLUB, c, x, ry, w, RH);
            }
        }
        for (int i = 0; i < W.ngames; i++)      /* and our own games in it, or the last played */
            if (W.game[i].comp == comp && W.game[i].round == 1 && (W.me != FREE && f_still_in(C_EC, W.me) ? W.game[i].home == W.me || W.game[i].away == W.me : W.game[i].slot >= W.slot - 6 && W.game[i].slot < W.slot + 4))
                some[n++] = (uint16_t)i;
        see.top = 0;
        list_at(BX, y + 138, BW, 7, some, n, false);
        return;
    }
    for (int i = 0; i < W.ngames; i++)
        if (W.game[i].comp == comp && W.game[i].round == see.round)
            some[n++] = (uint16_t)i;
    scroller(BX + BW - 33, y + 1, n, rows);
    if (!n) {
        const struct cup_round *r = &f_cup[comp].r[see.round];
        put_mid(SW_ / 2, y + 120, "Not drawn yet.", WHITE);
        ksnprintf(s, sizeof s, "To be played about %s.", date_of(f_slot_day(r->s1), true)), put_mid(SW_ / 2, y + 134, s, GREY4);
    }
    list_at(BX, y + 12, BW, rows, some, n, false);
}
static void best_eleven(int y)          /* who has had the best marks in the division, in their places */
{
    int d = see.div % DIVS, pw = 236, h = BY + BH - y, shape = 0, who[11], lx = BX + pw + 3, lw = BW - pw - 3;
    while (shape < SHAPES - 1 && strcmp(f_shape[shape].name, "4-4-2"))
        shape++;
    lawn(2 * BX, 2 * y, 2 * pw, 2 * h);
    for (int i = 0; i < 11; i++) {
        int role = f_shape[shape].at[i].role, top = 0;
        who[i] = -1;
        for (int k = 0; k < MEN; k++) {
            const struct man *m = &W.man[k];
            if (!m->last || m->club >= CLUBS || W.club[m->club].div != d || !(m->pos >> role & 1) || m->apps + m->subs < MAX(W.slot / 5, 3))
                continue;
            int v = f_avg(m) * 100 + MIN(m->apps, 60) + MIN(m->goals, 30);
            bool has = false;
            for (int j = 0; j < i; j++)
                has = has || who[j] == k;
            if (!has && v > top)
                top = v, who[i] = k;
        }
    }
    panel_(lx, y, lw, h, "The best eleven so far");
    for (int i = 0; i < 11; i++) {
        const struct place *q = &f_shape[shape].at[i];
        int x = BX + pw * q->x / 100 - 12, py = MAX(i ? y + h - 46 - (h - 46) * (q->y - 4) / 80 : y + h - 36, y + 3), ry = y + 14 + i * 18;
        char s[40];
        if (who[i] < 0) {
            line_box(2 * x + 8, 2 * py + 6, 34, 34, 0xa8d0a8), centre(x + 13, py + 9, "?", GREY4);
            continue;
        }
        const struct man *m = &W.man[who[i]];
        const char *nm = f_last(m);
        int w = width(nm) + 8, cx = lim(x + 12, BX + w / 2 + 1, BX + pw - w / 2 - 1);
        great_shirt(x, py, i ? kit_of(m->club) : (struct kit){ 0, 8, 6, 5, 0 }, i + 1), plate(2 * cx - w, 2 * py + 46, 2 * w, 19, 0x1c3a9c, false), shadowed(cx - width(nm) / 2, py + 24, nm, m->club == W.me ? GOLD : WHITE);
        button_at(I_MAN, who[i], x - 4, py - 2, 34, 35);
        row_(lx, ry, lw, 18, i, over_row(I_MAN, who[i])), tag(lx + 2, ry + 4, f_role[q->role], line_colour[f_line(q->role)]);
        put_in(lx + 21, ry, lw - 80, mname(who[i]), m->club == W.me ? GOLD : WHITE), little_shirt(lx + 21, ry + 10, kit_of(m->club)), text(lx + 33, ry + 10, cl(m->club), GREY4);
        ksnprintf(s, sizeof s, "%d games", m->apps + m->subs), right(lx + lw - 34, ry + 10, s, GREY3);
        ksnprintf(s, sizeof s, "%d.%d", f_avg(m) / 10, f_avg(m) % 10), tile(lx + lw - 31, ry + 4, 28, s, f_avg(m) >= 75 ? 90 : f_avg(m) >= 68 ? 70 : 50);
        button_at(I_MAN, who[i], lx, ry, lw, 18);
    }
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
    static const char *const t[5] = { "Goals", "Marks", "Assists", "Cards", "Best eleven" };
    tabs(BX, BY, 5, t, 60);
    arrows(I_DIV, BX + 312, BY, BW - 312, f_div[see.div % DIVS]);
    int y = BY + 15;
    if (see.tab == 4) {
        best_eleven(y);
        return;
    }
    int n = best_of(see.tab, see.div % DIVS, (BH - 27) / RH);
    panel_(BX, y, BW, BH - 15, "Player");
    shadowed(BX + 196, y + 2, "Club", GREY4), right(BX + 372, y + 2, "Games", GREY4), right(BX + BW - 8, y + 2, see.tab == 0 ? "League goals" : t[see.tab], GREY4);
    if (!n)
        put_mid(SW_ / 2, y + 60, "It is too soon to say.", GREY3);
    for (int i = 0; i < n; i++) {
        const struct man *m = &W.man[found[i]];
        int yy = y + 12 + i * RH;
        char s[24];
        row_(BX, yy, BW, RH, i, m->club == W.me);
        plate(2 * BX + 2, 2 * yy + 1, 32, 19, i < 3 ? 0x1c3a9c : 0x50505a, false), centre(BX + 9, yy + 2, num(i + 1), i < 3 ? GOLD : WHITE);
        put_in(BX + 24, yy, 150, mname(found[i]), WHITE), little_shirt(BX + 183, yy + 2, kit_of(m->club)), put(BX + 196, yy, cl(m->club), GREY4), put_right(BX + 366, yy, num(m->apps + m->subs), GREY4);
        if (see.tab == 1)
            ksnprintf(s, sizeof s, "%d.%d", f_avg(m) / 10, f_avg(m) % 10);
        else if (see.tab == 3)
            ksnprintf(s, sizeof s, "%d + %d off", m->booked, m->off);
        else
            ksnprintf(s, sizeof s, "%d", see.tab == 0 ? m->lgoals : m->helps);
        tile(BX + BW - (see.tab == 3 ? 62 : 36), yy, see.tab == 3 ? 58 : 32, s, 90);
        button_at(I_MAN, found[i], BX, yy, BW, RH);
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
    static const uint8_t ages[6] = { 0, 19, 21, 24, 28, 32 };
    for (int i = 0; i < 5; i++) {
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
        push2(I_FILTER, i, x + i * 94, y, i == 4 ? BW - 376 : 92, 18, label[i], s, PLAIN);
    }
    y += 21;
    look_about();
    int rows = 17;
    panel_(x, y, BW, 12 + rows * RH, "Name");
    squad_heads(y, x + 158, 1, "Age"), shadowed(x + 184, y + 2, "Ability", see.sort == 0 ? GOLD : GREY4), button_at(I_SORT, 0, x + 180, y, 44, 12);
    shadowed(x + 241, y + 2, "Club", GREY4), squad_heads(y, x + 352, 2, "Value");
    scroller(x + BW - 33, y + 1, nfound, rows);
    for (int r = 0; r < rows && see.top + r < nfound; r++) {
        int i = found[see.top + r], yy = y + 12 + r * RH, c;
        const struct man *m = &W.man[i];
        row_(x, yy, BW, RH, r, over_row(I_MAN, i));
        tag(x + 1, yy, f_role[f_main(m)], line_colour[f_line(f_main(m))]), put_in(x + 20, yy, 134, mname(i), WHITE), shadowed(x + 161, yy + 2, num(f_age(m)), GREY4), tile(x + 185, yy, 28, how_good(i), guess(i));
        if (m->club < CLUBS)
            little_shirt(x + 228, yy + 2, kit_of(m->club));
        put(x + 241, yy, m->club == FREE ? "No club" : cl(m->club), m->club == FREE ? GREY2 : GREY4), put_right(x + 384, yy, cash(f_value(m)), WHITE);
        const char *st = state_of(m, &c);
        note_tag(x + BW - 2, yy, m->flags & T_WATCH && !*st ? "Short list" : st, *st ? c : SKY);
        button_at(I_MAN, i, x, yy, BW, RH);
    }
    if (!nfound)
        put_mid(x + BW / 2, y + 60, "Nobody like that.", GREY3);
    ksnprintf(s, sizeof s, nfound == 400 ? "The best 400 are shown." : "%d found.", nfound);
    shadowed(x + 4, BY + BH - 13, s, GREY4);
    if (W.me != FREE)
        ksnprintf(s, sizeof s, f_window() ? "To spend: %s" : "The market is closed until the summer.", cash(MAX(W.fund, 0))), put_right(x + BW - 4, BY + BH - 15, s, GOLD);
}

/* ---- staff ---- */
static void draw_staff(void)
{
    static const char *const use[JOBS] = { "picks the side when asked", "makes the squad better, sooner", "mends the injured, sooner", "brings on the boys", "looks for players for you", "watches players for you" };
    int x = BX, y = BY;
    char s[80];
    panel_(x, y, BW, 12 + JOBS * 13, "Who works for you");
    right(x + BW - 6, y + 2, "Wage", GREY4);
    for (int j = 0; j < JOBS; j++) {
        const struct helper *h = &W.staff[j];
        int yy = y + 12 + j * 13;
        row_(x, yy, BW, 13, j, see.job == j);
        put(x + 5, yy + 1, f_job[j], GOLD);
        if (h->good) {
            ksnprintf(s, sizeof s, "%s %s, %d", fd_pool + h->first, fd_pool + h->last, h->age), put_in(x + 124, yy + 1, 190, s, WHITE), stars(x + 330, yy + 3, h->good, 20), put_right(x + BW - 6, yy + 1, cash(h->wage), WHITE);
        } else {
            put(x + 124, yy + 1, "Nobody", GREY2), shadowed(x + 180, yy + 3, use[j], GREY3);
        }
        button_at(I_JOB, j, x, yy, BW, 13);
    }
    y += 12 + JOBS * 13 + 3;
    ksnprintf(s, sizeof s, "Looking for work: hire one as %s", f_job[see.job]);
    panel_(x, y, BW, 12 + 7 * 13, s);
    for (int i = 0; i < 14; i++) {
        const struct helper *h = &W.wanted[i];
        int yy = y + 12 + i % 7 * 13, xx = x + i / 7 * 235, w = 233;
        row_(xx, yy, w, 13, i % 7, false);
        if (!h->good)
            continue;
        ksnprintf(s, sizeof s, "%s %s, %d", fd_pool + h->first, fd_pool + h->last, h->age), put_in(xx + 4, yy + 1, 108, s, WHITE), stars(xx + 115, yy + 3, h->good, 20), right(xx + 196, yy + 3, cash(h->wage), GREY4);
        push(I_HIRE, i, xx + 200, yy, 32, 12, "Hire", GO);
    }
    y += 12 + 7 * 13 + 3;
    panel_(x, y, BW, BY + BH - y, "The chief scout");
    put(x + 5, y + 18, "Find", WHITE), push(I_SEND, 1, x + 34, y + 15, 100, 16, f_role_long[W.find_role % ROLES], PLAIN), put(x + 140, y + 18, "for", WHITE);
    push(I_SEND, 2, x + 160, y + 15, 80, 16, cash(MAX(W.find_most, 10000)), PLAIN), put(x + 246, y + 18, "or less.", WHITE);
    push(I_SEND, 0, x + BW - 106, y + 15, 104, 16, W.find_left ? "He is away" : "Send him", W.find_left || !W.staff[J_SCOUT].good ? FAINT : GO);
}

/* ---- money and the ground ---- */
static int32_t bank_most(void) { return f_worth(W.club[W.me].rep) * 200 + 50000; }
static void draw_money(void)
{
    int x = BX, y = BY, hw = 233;
    char s[80];
    int32_t sum[2][2] = { { 0 } };
    for (int side = 0; side < 2; side++) {
        int bx = x + side * 235;
        panel_(bx, y, hw, 12 + 9 * RH, side ? "Money out" : "Money in"), right(bx + 168, y + 2, "This year", GREY4), right(bx + hw - 4, y + 2, "Last", GREY4);
        for (int i = 0; i < 9; i++) {
            int yy = y + 12 + i * RH, k = side ? i : K_GATE + i;
            row_(bx, yy, hw, RH, i, i == 8);
            int32_t a = i < 8 ? W.book[0][k] : sum[side][0], b = i < 8 ? W.book[1][k] : sum[side][1];
            put(bx + 4, yy, i < 8 ? f_kind[k] : "In all", i < 8 ? WHITE : GOLD), put_right(bx + 168, yy, num(a), i < 8 ? WHITE : GOLD), put_right(bx + hw - 4, yy, num(b), GREY3);
            if (i < 8)
                sum[side][0] += a, sum[side][1] += b;
        }
    }
    y += 12 + 9 * RH + 3;
    int gh = 12 + 6 * RH;
    panel_(x, y, hw, gh, "In the bank, week by week");
    int lo = 65535, hi = 0;
    for (int i = 0; i < W.ngraph; i++)
        lo = MIN(lo, W.graph[i]), hi = MAX(hi, W.graph[i]);
    lo = MIN(lo, 10000), hi = MAX(hi, lo + 100);
    int foot = 2 * (y + gh) - 6, tall = 2 * gh - 36, zero = foot - (10000 - lo) * tall / (hi - lo);
    fade(2 * x + 8, zero, 2 * hw - 16, 1, 0xa0a8c0, 0xa0a8c0);
    for (int i = 0; i < W.ngraph; i++) {
        int v = foot - (W.graph[i] - lo) * tall / (hi - lo), step = 2 * (hw - 8) / (int)(sizeof W.graph / sizeof *W.graph);
        uint32_t c = W.graph[i] >= 10000 ? 0x2c9c50 : 0xb02c30;
        fade(2 * x + 8 + i * step, MIN(v, zero), step - 1, ABS(v - zero) + 1, mix(c, 0xffffff, 60), c);
    }
    int x2 = x + 235;
    panel_(x2, y, hw, gh, "The club");
    static const char *const lab[6] = { "In the bank", "To spend on players", "Wages, a week", "Owed to the bank", "Sponsor", "Usual crowd" };
    for (int i = 0; i < 6; i++) {
        int yy = y + 12 + i * RH;
        row_(x2, yy, hw, RH, i, false), put(x2 + 4, yy, lab[i], GREY4);
        put_right(x2 + hw - 4, yy, i == 0 ? cash(W.club[W.me].money) : i == 1 ? cash(MAX(W.fund, 0)) : i == 2 ? cash(f_wage_bill(W.me)) : i == 3 ? cash(W.debt) : i == 4 ? f_sponsors[W.sponsor % 12] : W.club[W.me].gate_n ? num((int)(W.club[W.me].gate_sum / W.club[W.me].gate_n) * 10) : "-", i == 3 && W.debt ? RED : i == 0 ? GOLD : WHITE);
    }
    y += gh + 3;
    panel_(x, y, BW, BY + BH - y, 0);
    put(x + 5, y + 5, "A ticket costs", WHITE), push(I_TICKET, -1, x + 100, y + 3, 18, 15, "-", PLAIN), plate(2 * (x + 120), 2 * y + 6, 60, 30, 0x1c3a9c, true), push(I_TICKET, 1, x + 152, y + 3, 18, 15, "+", PLAIN);
    ksnprintf(s, sizeof s, "~%d", W.ticket), put_mid(x + 135, y + 5, s, GOLD);
    int fair = 5 + W.club[W.me].rep / 8;
    shadowed(x + 178, y + 7, W.ticket > fair + 2 ? "The supporters are grumbling about it." : W.ticket < fair - 2 ? "The supporters think it a bargain." : "The supporters think it about right.", GREY4);
    int32_t step = f_round(bank_most() / 5);
    put(x + 5, y + 25, "The bank", WHITE);
    ksnprintf(s, sizeof s, "Borrow %s", cash(step)), push(I_BANK, 1, x + 100, y + 22, 110, 15, s, W.debt + step <= bank_most() ? PLAIN : FAINT);
    ksnprintf(s, sizeof s, "Pay back %s", cash(MIN(step, W.debt))), push(I_BANK, -1, x + 212, y + 22, 110, 15, s, W.debt && W.club[W.me].money > MIN(step, W.debt) ? PLAIN : FAINT);
    shadowed(x + 330, y + 26, "About 10 per cent a year,", GREY3), shadowed(x + 330, y + 34, "paid back week by week.", GREY3);
}
static void draw_ground(void)
{
    int x = BX, y = BY, seats = 0, gh = 92;
    char s[90];
    const struct club *k = &W.club[W.me];
    ground_at(x, y, BW, gh, W.stands, k->holds, kit_of(W.me), 45);
    line_box(2 * x - 2, 2 * y - 2, 2 * BW + 4, 2 * gh + 4, 0x05070c);
    for (int i = 0; i < 4; i++)
        seats += W.stands[i].seats ? W.stands[i].holds : 0;
    if (seats >= k->holds)
        ksnprintf(s, sizeof s, "%s: %s, all of them seats", club_[W.me].ground, num(k->holds * 100));
    else
        ksnprintf(s, sizeof s, "%s: %s, and %s of them seats", club_[W.me].ground, num(k->holds * 100), num(seats * 100));
    plate(2 * x + 2, 2 * y + 2, broad(s, 3) + 16, 24, 0x1b2468, false), put(x + 5, y + 1, s, WHITE);
    y += gh + 3;
    panel_(x, y, BW, BY + BH - y, "What could be done");
    right(x + 336, y + 2, "Cost", GREY4);
    for (int i = 0; i < WORKS_; i++) {
        int yy = y + 12 + i * 14, left = W.building[i] & 127;
        row_(x, yy, BW, 14, i, false);
        put(x + 5, yy + 1, f_work[i], WHITE);
        if (i < 4)
            ksnprintf(s, sizeof s, "%s, %s%s", num(W.stands[i].holds * 100), W.stands[i].seats ? "seats" : "standing", W.stands[i].roof ? ", roof" : ""), shadowed(x + 130, yy + 3, s, GREY4);
        else
            stars(x + 130, yy + 4, W.level[i], 5);
        if (left) {
            ksnprintf(s, sizeof s, "Builders in: %s", halves(left)), put(x + 250, yy + 1, s, GOLD);
            continue;
        }
        bool can = i < 4 ? W.stands[i].holds < 250 : W.level[i] < 5;
        int32_t c1 = f_cost_of(i), c2 = i < 4 ? f_cost_better(i) : 0;
        if (can)
            put_right(x + 336, yy + 1, cash(c1), c1 <= k->money ? WHITE : RED), push(I_BUILD, i, x + 344, yy, 60, 13, i < 4 ? "+1,000" : "Better", c1 <= k->money ? PLAIN : FAINT);
        if (c2)
            push(I_BETTER, i, x + 406, yy, 60, 13, W.stands[i].seats ? "Roof" : "Seats", c2 <= k->money ? PLAIN : FAINT);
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
    tabs(x, y, 4, t, 84);
    if (see.tab == 3) {
        arrows(I_DIV, x + 346, y, BW - 346, f_div[see.div]);
        int n = 0;
        for (int i = 0; i < CLUBS; i++)
            if (W.club[i].div == see.div) {
                int bx = x + n % 3 * 157, by = y + 17 + n / 3 * 16;
                push(I_CLUB, i, bx, by, 154, 15, "", PLAIN), little_shirt(bx + 5, by + 4, kit_of(i)), put_in(bx + 20, by + 2, 130, cl(i), i == W.me ? GOLD : WHITE), n++;
            }
        return;
    }
    y += 15;
    panel_(x, y, BW, 42, 0);
    great_shirt(x + 5, y + 9, kit_of(c), 0);
    ksnprintf(s, sizeof s, "%s. %s, %s, holds %s.", a->nick, a->ground, a->land, num(k->holds * 100)), put_in(x + 38, y + 2, BW - 110, s, WHITE);
    if (c < BRITISH)
        ksnprintf(s, sizeof s, "Manager: %s", c == W.me ? user() : k->boss == FREE ? "nobody yet" : bname(k->boss)), shadowed(x + 38, y + 17, s, GREY4), ksnprintf(s, sizeof s, "%s: %s now; %s last season", f_div[k->div], nth(MAX(f_place(c), 1)), nth(MAX(k->was, 1))), shadowed(x + 38, y + 29, s, SKY);
    else
        shadowed(x + 38, y + 17, "One of the great clubs of Europe.", GREY4);
    stars(x + BW - 48, y + 4, k->rep - 25, 65);
    form_(x + BW - 58, y + 27, k->form);
    y += 45;
    if (see.tab == 0) {
        panel_(x, y, BW, BY + BH - y, 0), squad_of(c, x, y, BW, 15, 1);
    } else if (see.tab == 1) {
        int n = games_of(c);
        panel_(x, y, BW, BY + BH - y, "Played and to play"), scroller(x + BW - 33, y + 1, n, 15);
        list_at(x, y + 12, BW, 15, some, n, false);
    } else {
        ground_at(x, y, BW, BY + BH - y, c == W.me ? W.stands : 0, k->holds, kit_of(c), lim(k->fans * 100 / MAX(k->holds * 10, 1), 5, 100));
        ksnprintf(s, sizeof s, "%s: about %s usually come.", a->ground, num(k->fans * 10)), plate(2 * x + 2, 2 * y + 2, broad(s, 3) + 16, 24, 0x1b2468, false), put(x + 5, y + 1, s, WHITE);
    }
}
static void draw_boss(void)
{
    static const char *const t[3] = { "You", "Jobs", "Champions" };
    int x = BX, y = BY + 15;
    char s[120];
    tabs(x, BY, 3, t, 84);
    if (see.tab == 0) {
        panel_(x, y, BW, 12 + 5 * 13, user());
        static const char *const lab[3] = { "The board", "The supporters", "Your name in the game" };
        int v[3] = { W.board, W.me != FREE ? W.club[W.me].mood : 0, W.rep };
        for (int i = 0; i < 5; i++)
            row_(x, y + 12 + i * 13, BW, 13, i, false);
        for (int i = W.me == FREE ? 2 : 0; i < 3; i++)
            put(x + 5, y + 13 + i * 13, lab[i], GREY4), meter(x + 156, y + 16 + i * 13, 160, v[i], 100, v[i] > 50 ? GREEN2 : v[i] > 25 ? GOLD2 : RED2),
                put(x + 326, y + 13 + i * 13, i == 2 ? (v[i] > 80 ? "known everywhere" : v[i] > 60 ? "well thought of" : v[i] > 45 ? "getting about" : "who?") : v[i] > 75 ? "delighted" : v[i] > 50 ? "content" : v[i] > 25 ? "uneasy" : "angry", WHITE);
        ksnprintf(s, sizeof s, "Won %d, drew %d, lost %d. %d league title%s, %d cup%s.", W.won, W.drew, W.lost, W.titles_won, W.titles_won == 1 ? "" : "s", W.cups_won, W.cups_won == 1 ? "" : "s"), put_in(x + 5, y + 52, BW - 10, s, GOLD);
        if (W.me != FREE)
            ksnprintf(s, sizeof s, "The board hopes for %s in the %s this season.", nth(W.club[W.me].target), f_div[W.club[W.me].div]), put_in(x + 5, y + 65, BW - 90, s, WHITE), push(I_RESIGN, 0, x + BW - 76, y + 64, 74, 13, "Resign", STOP);
        y += 12 + 5 * 13 + 3;
        int rows = (BY + BH - y - 12) / RH;
        panel_(x, y, BW, BY + BH - y, "The years so far");
        shadowed(x + 200, y + 2, "League", GREY4), right(x + 372, y + 2, "W-D-L", GREY4);
        if (!W.npast)
            put(x + 5, y + 15, "This is the first.", GREY3);
        scroller(x + BW - 33, y + 1, W.npast, rows);
        for (int r = 0; r < rows && see.top + r < W.npast; r++) {
            const struct past *p = &W.past[W.npast - 1 - see.top - r];
            int yy = y + 12 + r * RH;
            row_(x, yy, BW, RH, r, false);
            ksnprintf(s, sizeof s, "%d-%02d", 1900 + p->year, (p->year + 1) % 100), shadowed(x + 4, yy + 2, s, GREY4), put_in(x + 56, yy, 120, cl(p->club), WHITE);
            ksnprintf(s, sizeof s, "%s, %s", nth(p->place), f_div[p->div]), put_in(x + 178, yy, 140, s, p->place == 1 ? GOLD : GREY4), ksnprintf(s, sizeof s, "%d-%d-%d", p->w, p->d, p->l), put_right(x + 372, yy, s, GREY4);
            int cups = 0;
            for (int c = 0; c < COMPS; c++)
                cups += p->cups >> c & 1;
            for (int c = 0; c < COMPS && cups; c++)
                if (p->cups >> c & 1 && cups == 1)
                    text_in(x + 384, yy + 2, 82, f_comp[c], GOLD);
            if (cups > 1)
                ksnprintf(s, sizeof s, "%d cups", cups), shadowed(x + 384, yy + 2, s, GOLD);
        }
    } else if (see.tab == 1) {
        panel_(x, y, BW, BH - 15, "Clubs without a manager");
        int n = 0;
        for (int k = 0; k < 12; k++) {
            int c = W.jobs[k], yy = y + 12 + n * 17;
            if (c >= CLUBS)
                continue;
            row_(x, yy, BW, 17, n++, false), little_shirt(x + 6, yy + 5, kit_of(c)), put_in(x + 22, yy + 3, 180, clubname(c), WHITE), put(x + 210, yy + 3, f_div[W.club[c].div % 10], GREY4), put(x + 322, yy + 3, nth(MAX(f_place(c), 1)), GOLD);
            button_at(I_CLUB, c, x, yy, 360, 17);
            push(I_APPLY, k, x + 366, yy, 100, 16, W.applied[k] == 0 ? "Apply" : W.applied[k] == 1 ? "Waiting" : W.applied[k] == 2 ? "They said no" : "Offered", W.applied[k] || c == W.me ? FAINT : GO);
        }
        if (!n)
            put(x + 6, y + 18, "Every club has somebody, for now.", GREY4);
    } else {
        int k = W.nchamps - 1 - lim(see.top, 0, MAX(W.nchamps - 1, 0));
        const struct champs *h = &W.champs[MAX(k, 0)];
        ksnprintf(s, sizeof s, "Champions of %d-%02d", 1900 + h->year, (h->year + 1) % 100), panel_(x, y, BW, BH - 15, s);
        push(I_SCROLL, 1, x + BW - 33, y + 1, 16, 10, "<", see.top < W.nchamps - 1 ? PLAIN : FAINT), push(I_SCROLL, -1, x + BW - 17, y + 1, 16, 10, ">", see.top > 0 ? PLAIN : FAINT);
        for (int i = 0; i < DIVS + 9; i++) {
            int c = i < DIVS ? h->league[i] : h->cup[i - DIVS + 1], yy = y + 12 + i * RH;
            row_(x, yy, BW, RH, i, false);
            put(x + 5, yy, i < DIVS ? f_div[i] : f_comp[i - DIVS + 1], GREY4);
            if (c < CLUBS)
                little_shirt(x + 214, yy + 2, kit_of(c)), put(x + 230, yy, clubname(c), c == W.me ? GOLD : WHITE), button_at(I_CLUB, c, x, yy, BW, RH);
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
        backdrop(B_NET);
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
        int ink = over_kit(t.c1), f_ = broad(n, 2) < 290 ? 2 : 1, at = k ? x + 298 - broad(n, f_) : x + 80, by = f_ == 2 ? 58 : 54;
        glyphs(at + 2, by + 2, n, ink == INK ? 0xe0e4ec : 0x05070c, f_, 0), glyphs(at, by, n, pal_[ink], f_, 0);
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
    club_bar(8, 500, PW - 16, 48, k);
    const char *b = !kicked ? (live.derby ? "The teams are out, and the noise is terrific: it's the derby!" : "The teams are out.") : bar_[0] ? bar_ : "And they are off.";
    int f = broad(b, 1) < PW - 40 ? 1 : 0;
    glyphs(PW / 2 - broad(b, f) / 2, f ? 531 : 528, b, pal_[over_kit(k.c1)], f, 0);
    int lean = 0;                       /* who has been on top these last minutes */
    for (int i = MAX(ntrend - 5, 0); i < ntrend; i++)
        lean += trend[i];
    lean = lim(lean / 5, -50, 50);
    int from = 76, all = PW - 8 - from, l = all * (55 + lean) / 110;
    glyphs(12, 566, "On top", pal_[GOLD], 0, 0), fill(from - 1, 553, all + 2, 15, INK);
    for (int e = 0; e < 2; e++) {
        int c1 = field.kits[e].c1;
        plate(e ? from + l + 2 : from, 554, e ? all - l - 2 : l, 13, mix(pal_[kit(c1, 1)], 0xffffff, c1 == 5 ? 70 : 0), false);
    }
    fill(from + all / 2, 551, 2, 3, GOLD), fill(from + all / 2, 567, 2, 3, GOLD);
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
    solid = true, marks_of(us, x + 6, top + 18, 160, true), solid = false;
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
    const char *a = "DUNFERMLINE", *b = "MANAGER";
    backdrop(B_TITLE);
    static const uint32_t silver[3] = { 0xffffff, 0xb4bece, 0x2c4888 }, gold[3] = { 0xffee70, 0xf0c020, 0x7c5410 };
    sign((PW - grown(a, 6)) / 2 - 14, 116, a, 6, silver), sign((PW + grown(a, 6)) / 2 - grown(b, 4) - 14, 186, b, 4, gold);
    int x = 306, y = see.going ? 206 : 230;
    push(I_NEWGAME, 0, x, y, 162, 23, "New game", GO), push(I_OPEN, 0, x, y + 25, 162, 23, "Open a saved game", PLAIN);
    if (see.going)
        push(I_PANELBACK, 0, x, y + 50, 162, 23, "Back to the game", PLAIN);
    for (int j = 0; j < OWNER_H; j++)
        for (int i = 0; i < OWNER_W; i++)
            if (owner_at(i, j))
                scr[PH - 21 + j][PW - OWNER_W - 13 + i] = 0x05060c, scr[PH - 22 + j][PW - OWNER_W - 14 + i] = 0xffffff;
}
static void draw_new(void)
{
    backdrop(B_TUNNEL);
    panel_(6, 6, SW_ - 12, 44, "Who are you?");
    static const char *const l[2] = { "First name", "Surname" };
    for (int i = 0; i < 2; i++) {
        int x = 14 + i * 226;
        put(x, 26, l[i], GREY4), plate(2 * x + 132, 44, 292, 38, see.field == i ? 0x1c3a9c : 0x141c3c, true);
        int e = put(x + 72, 26, i ? see.last : see.first, WHITE);
        if (see.field == i)
            box(e + 1, 26, 1, 11, GOLD);
        button_at(I_NAME, i, x + 66, 22, 146, 19);
    }
    panel_(6, 56, 100, 13 + DIVS * 20 + 3, "Which division?");
    for (int d = 0; d < DIVS; d++)
        push(I_DIV, 100 + d, 8, 70 + d * 20, 96, 19, f_div[d], see.begin_div == d && !see.begin_scen ? LIT : PLAIN);
    push(I_SCEN, see.begin_scen ? 0 : 1, 6, 280, 100, 22, "Challenges", see.begin_scen ? LIT : PLAIN);
    push(I_BEGIN, 0, 308, 256, SW_ - 314, 26, "Begin", see.first[0] && see.last[0] ? GO : FAINT);
    push(I_PANELBACK, 1, 308, 285, SW_ - 314, 17, "Back", PLAIN);
    if (see.begin_scen) {
        draw_begin_challenges();
        return;
    }
    panel_(112, 56, 190, 246, "Which club?");
    int n = 0;
    for (int c = 0; c < BRITISH; c++) {
        if (club_[c].div != see.begin_div)
            continue;
        int two = f_size[see.begin_div] > 10, x = 114 + (two ? n % 2 * 94 : 0), y = 70 + (two ? n / 2 * 19 : n * 23);
        push(I_CHOOSE, c, x, y, two ? 92 : 186, two ? 18 : 21, "", see.begin_club == c ? LIT : PLAIN);
        little_shirt(x + 5, y + (two ? 5 : 7), kit_of(c)), put_in(x + 18, y + (two ? 3 : 5), two ? 72 : 160, cl(c), see.begin_club == c ? GOLD : WHITE), n++;
    }
    const struct about *a = &club_[lim(see.begin_club, 0, BRITISH - 1)];
    char s[160];
    panel_(308, 56, SW_ - 314, 196, a->shortly);
    int y = wrapped_in(314, 72, 118, a->name, 0xffe63c, 3, 12);
    ksnprintf(s, sizeof s, "%s\n%s, which holds %s", a->nick, a->ground, num(a->holds * 100)), y = wrapped(314, MAX(y + 3, 98), 150, s, WHITE);
    text(314, y + 6, "Strength", GREY4), stars(370, y + 7, a->rep - 25, 65);
    int by = 0;
    for (int c = 0; c < BRITISH; c++)
        by += club_[c].div == a->div && club_[c].rep > a->rep;
    ksnprintf(s, sizeof s, "The board would hope to finish about %s.", nth(by + 1)), y = wrapped(314, y + 20, 150, s, GREY4);
    ksnprintf(s, sizeof s, "Manager until today: %s", a->boss[0] ? a->boss : "not recorded here"), wrapped(314, y + 4, 150, s, GREY4);
    great_shirt(438, 72, kit_of(see.begin_club), 0);
}

/* ---- today: all of it at a glance, in eight panes ---- */
static void draw_today(void)
{
    static const uint8_t go[8] = { S_NEWS, S_TEAM, S_SQUAD, S_TABLES, S_MARKET, S_MONEY, S_BOSS, S_OFFICE };
    static const char *const big[8] = { "The papers", "The eleven", "The squad", "The league", "Transfers", "The bank", "The board", "Your office" };
    char a[90], b[90], h[90], long_[600];
    int me = W.me, hurt = 0, ban = 0, sour = 0, w = (BW + 3) / 4;
    draw_match(BY);
    for (int i = 0; me != FREE && i < f_nsquad[me]; i++) {
        const struct man *m = &W.man[f_squad[me][i]];
        hurt += m->hurt != 0, ban += m->ban != 0, sour += (m->flags & T_UNHAPPY) != 0;
    }
    for (int i = 0; i < 8; i++) {
        int p = go[i], x = BX + i % 4 * w, y = BY + 42 + i / 4 * 98, mid = x + w / 2 - 1, c1 = SKY, c2 = GREY4;
        box(x, y, w - 3, 95, NAVY), line_box(2 * x, 2 * y, 2 * (w - 3), 190, 0x2c4cc4), line_box(2 * x - 1, 2 * y - 1, 2 * (w - 3) + 2, 192, 0x05070c);
        glyphs(2 * mid + 2 - broad(big[i], 1) / 2, 2 * y + 42, big[i], 0x05070c, 1, 0), glyphs(2 * mid - broad(big[i], 1) / 2, 2 * y + 40, big[i], 0xffffff, 1, 0), button_at(I_NAV, p, x, y, w - 3, 95);
        page_info(p, a, sizeof a), b[0] = 0;
        if (p == S_NEWS) {
            if (unread())
                c1 = GOLD;
            if (f_news_at(0))
                f_news(f_news_at(0), h, sizeof h, long_, sizeof long_), wrapped_mid(mid, y + 52, w - 14, h, GREY4);
        } else if (p == S_TEAM && me != FREE) {
            c1 = f_trouble() ? RED : SKY;
            ksnprintf(b, sizeof b, "Training: %s", f_training[W.training % TRAININGS]);
        } else if (p == S_SQUAD && me != FREE) {
            c2 = hurt + ban ? RED : GREEN;
            hurt + ban + sour ? ksnprintf(b, sizeof b, "%d hurt, %d banned, %d unhappy", hurt, ban, sour) : ksnprintf(b, sizeof b, "All fit and happy");
        } else if (p == S_TABLES && me != FREE) {
            form_(mid - 27, y + 54, W.club[me].form);
            ksnprintf(h, sizeof h, "%s", f_div[W.club[me].div % DIVS]), centre(mid, y + 72, h, GREY4);
        } else if (p == S_MARKET) {
            ksnprintf(b, sizeof b, f_window() ? "Buying and selling go on until March" : "No more signings this season");
        } else if (p == S_MONEY && me != FREE) {
            c1 = W.club[me].money < 0 ? RED : GREEN, ksnprintf(b, sizeof b, "Wages are %s a week", cash(f_wage_bill(me)));
        } else if (p == S_BOSS && me != FREE) {
            meter(x + 12, y + 56, w - 27, W.board, 100, W.board > 50 ? GREEN : W.board > 25 ? GOLD : RED);
            centre(mid, y + 72, W.club[me].mood > 60 ? "The crowd sing your name" : W.club[me].mood > 35 ? "The crowd will wait" : "The crowd are restless", GREY4);
        } else if (p == S_OFFICE) {
            ksnprintf(b, sizeof b, "What your assistant thinks");
        }
        centre(mid, y + 36, a[0] ? a : "-", c1);
        if (b[0])
            wrapped_mid(mid, y + 52, w - 14, b, c2);
    }
}

/* ---- all of it ---- */
static void draw_all(void)
{
    nhot = 0, unclip();
    if (W.me == FREE && (see.screen == S_TEAM || see.screen == S_SQUAD || see.screen == S_TRAIN || see.screen == S_STAFF || see.screen == S_MONEY || see.screen == S_GROUND)) {
        frame_all(), panel_(BX, BY, BW, 34, "You have no club"), put(BX + 6, BY + 17, "The Manager page lists the clubs that need somebody.", WHITE);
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
    static void (*const page[])(void) = { draw_news, draw_team, draw_squad, draw_train, draw_games, draw_tables, draw_cups, draw_stats, draw_market, draw_staff, draw_money, draw_ground, draw_club, draw_boss, draw_office, draw_today, draw_man };
    page[see.screen]();
    if (see.hint_for) {
        int w = (broad(see.hint, 3) + 1) / 2 + 20, x = SW_ / 2 - w / 2;
        plate(2 * x, 536, 2 * w, 36, 0xe8c028, false), glyphs(SW_ - broad(see.hint, 3) / 2, 560, see.hint, 0x101014, 3, 0);
    }
    if (see.deal)
        draw_deal();
}

/* ---- going on ---- */
static void settle(void)                /* another game is in W */
{
    memset(see.back, 0, sizeof see.back), see.nback = 0;
    see.screen = S_TODAY, see.top = see.tab = see.story = 0, see.deal = DEAL_NONE, see.spot = -1, see.going = true, playing = false;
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
    else
        see.screen = S_TODAY;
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
    case I_LOT: act(I_NAV, lot_of(see.lot[arg & 3]) == (arg & 3) ? see.lot[arg & 3] : nav_order[lot_from[arg & 3]]); break;
    case I_RUN: if (see.spot > 0 && see.spot < 11) XD.run[see.spot] = (uint8_t)((XD.run[see.spot] + 1) % RUNS), see.changed = true; break;
    case I_WITH: {
        int n = by_place(W.me), at = 0;
        while (at < n && in_order[at] != see.with)
            at++;
        do
            at = (at + arg + n) % n;
        while (in_order[at] == see.man);
        see.with = in_order[at];
        break;
    }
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
            see.screen = S_TODAY;
        break;
    default: break;
    }
}
