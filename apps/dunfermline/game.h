#pragma once
/*
 * The football of Dunfermline Manager (0.992; original code;
 * docs/DUNFERMLINE.md): 202 clubs, nine leagues, ten cups, some five
 * thousand players, and what happens to them all between one Saturday and
 * the next. Whole numbers only and nothing of the Toolbox's, so that
 * tests/host/test_dunfermline.c can play decades of it on a PC. The clubs
 * and players of 1996-97 come from data.py's blob; the match is match.h.
 */
enum { CLUBS = 202, BRITISH = 154, MEN = 6200, DIVS = 9, EUROPE = 9, FREE = 255, GAMES = 5600, NEWS_ = 64, SQUAD = 44 };
enum { E1, E2, E3, E4, E5, S1, S2, S3, S4 };
static const char *const f_div[10] = { "Premier League", "Division One", "Division Two", "Division Three", "Conference", "Premier Division", "First Division", "Second Division", "Third Division", "Abroad" };
static const uint8_t f_size[DIVS] = { 20, 24, 24, 24, 22, 10, 10, 10, 10 };
static bool f_scot(int d) { return d >= S1 && d <= S4; }

/* ---- what a player can do ---- */
enum { KEEP, TACK, HEAD, PASS, SKIL, SHOT, PACE, STAM, SKILLS };
static const char *const f_skill[SKILLS] = { "Keeping", "Tackling", "Heading", "Passing", "Skill", "Shooting", "Pace", "Stamina" };
enum { R_GK, R_DR, R_DL, R_DC, R_MR, R_ML, R_MC, R_FC, ROLES };
static const char *const f_role[ROLES] = { "GK", "DR", "DL", "DC", "MR", "ML", "MC", "FC" };
static const char *const f_role_long[ROLES] = { "Goalkeeper", "Right back", "Left back", "Centre half", "Right wing", "Left wing", "Midfield", "Forward" };
static const uint8_t f_weight[ROLES][SKILLS] = {
    { 100, 0, 0, 0, 0, 0, 0, 0 },    { 0, 38, 8, 15, 7, 0, 20, 12 },   { 0, 38, 8, 15, 7, 0, 20, 12 },   { 0, 44, 26, 8, 2, 0, 12, 8 },
    { 0, 6, 3, 24, 30, 8, 19, 10 },  { 0, 6, 3, 24, 30, 8, 19, 10 },   { 0, 22, 5, 32, 15, 8, 6, 12 },   { 0, 0, 17, 8, 18, 38, 14, 5 },
};
/* playing out of place: what of himself is left, of 100 */
static const uint8_t f_away[ROLES][ROLES] = {          /* [his own][asked] */
    { 100, 15, 15, 15, 15, 15, 15, 15 }, { 12, 100, 90, 88, 86, 78, 82, 70 }, { 12, 90, 100, 88, 78, 86, 82, 70 }, { 12, 89, 87, 100, 72, 72, 82, 74 },
    { 12, 82, 72, 70, 100, 92, 90, 87 }, { 12, 72, 82, 70, 92, 100, 90, 87 }, { 12, 80, 80, 80, 90, 90, 100, 84 }, { 12, 66, 66, 72, 86, 86, 82, 100 },
};
enum { T_LISTED = 1, T_LOANS = 2, T_KEEP = 4, T_UNHAPPY = 8, T_MADE = 16, T_SEEN = 32, T_YOUTH = 64, T_WATCH = 128 };       /* a man's marks */
struct man {
    uint16_t first, last, born, wage;   /* born: days since 1940; wage: pounds a week */
    uint32_t cost;                      /* what the club paid; 0: nothing */
    uint8_t club, pos, nation, could, sk[SKILLS];      /* pos: a bit for each role; could: how good he may become */
    uint8_t temper, steady, glass, caps;       /* 0-100: quick to foul; plays as he can; is hurt */
    uint8_t fit, mood, form, until;     /* form: the last few marks, 0-100; until: June of that year, after 1990 */
    uint8_t hurt, wound, ban, cards;    /* hurt: half weeks to go; ban: games to go */
    uint8_t lender, back, flags, train; /* lender: the club he is lent by, or FREE; back: the slot he goes home; train: a skill + 1 */
    uint8_t apps, subs, goals, lgoals, helps, best, booked, off;
    uint16_t marks, all_apps, all_goals;       /* marks: the sum, in tenths */
    uint8_t joined, spare;
};
struct row { uint8_t w[2], d[2], l[2], f[2], a[2]; int8_t less; uint8_t was; };        /* at home, away; was: the place last week */
enum { K_WAGES, K_FEES_OUT, K_STAFF, K_GROUND, K_LOAN, K_BONUS, K_FINES, K_OTHER_OUT, K_GATE, K_SEASON, K_FEES_IN, K_TV, K_SPONSOR, K_SHOP, K_PRIZE, K_OTHER_IN, KINDS };
static const char *const f_kind[KINDS] = { "Players' wages", "Players bought", "Staff", "Ground and building", "Interest and loans", "Bonuses", "Travel and fines", "Other costs",
                                           "Gate money", "Season tickets", "Players sold", "Television", "Sponsors", "Club shop", "Prize money", "Other income" };
struct club {
    int32_t money;
    uint16_t holds, fans;               /* hundreds the ground holds; tens who usually come */
    uint8_t div, rep, mood, boss;       /* rep: how strong it is thought to be; mood: the fans'; boss: who manages it */
    uint8_t shape, style, bold, hard;   /* the way it plays */
    uint8_t form[6];                    /* the last six: 0 none, 1 lost, 2 drew, 3 won */
    uint8_t was, was_div, target, euro; /* last season's place; what the board hopes for */
    struct row t;
    uint16_t gate_n; uint32_t gate_sum;
    uint16_t titles, cups, honours;
};
struct boss { uint16_t first, last; uint8_t club, rep, age, made; };
enum { BOSSES = 200 };
struct game { uint8_t home, away, comp, round, slot, flags; uint8_t h, a, ph, pa; uint16_t gate; int16_t tie; };       /* gate: tens; tie: its other leg */
enum { G_DONE = 1, G_NEUTRAL = 2, G_LEG1 = 4, G_LEG2 = 8, G_ET = 16, G_REPLAY = 32, G_AGAIN = 64, G_MOVED = 128 };     /* AGAIN: a draw means a replay */
enum { C_LEAGUE, C_FA, C_LC, C_SHIELD, C_SC, C_SLC, C_CHALL, C_EC, C_UEFA, C_CWC, C_PLAY, C_FRIEND, COMPS };
static const char *const f_comp[COMPS] = { "League", "FA Cup", "League Cup", "Associate Members' Cup", "Scottish Cup", "Scottish League Cup", "Challenge Cup", "European Cup", "UEFA Cup", "Cup Winners' Cup",
                                           "Play-offs", "Friendly" };

/* ---- news: a kind and a few numbers; f_news says it in words ---- */
enum { N_NONE, N_WELCOME, N_WON, N_DREW, N_LOST, N_HURT, N_BANNED, N_BID, N_BOUGHT, N_SOLD, N_WORLD_BUY, N_SACKED, N_HIRED, N_DRAW, N_CUP_OUT, N_CUP_WON, N_CUP_WINNER, N_CHAMPIONS, N_UP, N_DOWN, N_STAYED,
       N_BUILT, N_BOARD_BAD, N_BOARD_GOOD, N_FANS_BAD, N_YOU_SACKED, N_OFFER, N_CONTRACT, N_LEFT, N_RETIRED, N_YOUTH, N_SCOUTED, N_MONTH, N_YEAR_BOSS, N_POTY, N_DEBT, N_LOAN_BACK, N_UNHAPPY, N_BETTER,
       N_NEWSEASON, N_SPONSOR, N_FIT, N_POSTPONED, N_EUROPE, N_NO_JOB, N_LOANED, N_RECORD, N_REFUSED, N_INTEREST,
       N_PRESS, N_PROMISE, N_LENT, N_FRIENDLY, N_FIRST_CAP, N_CALLED, N_NATION, N_LETTER, N_MEDAL, N_CHALLENGE, NEWS_KINDS };
struct news { uint8_t kind, slot, flags, club; uint16_t man, x; int32_t v; };  /* flags: 1 read, 2 wants an answer */

/* ---- the user's club, beyond what every club has ---- */
enum { J_ASSIST, J_COACH, J_PHYSIO, J_YOUTH, J_SCOUT, J_SCOUT2, JOBS };
static const char *const f_job[JOBS] = { "Assistant manager", "Coach", "Physio", "Youth coach", "Chief scout", "Scout" };
struct helper { uint16_t first, last, wage; uint8_t good, age; };       /* good: 1-20; 0: nobody */
enum { B_STAND, B_PITCH = 4, B_TRAIN, B_YOUTH, B_SHOP, B_BOXES, WORKS_ };      /* what can be built */
static const char *const f_work[WORKS_] = { "North stand", "South stand", "East stand", "West stand", "Pitch", "Training ground", "Youth academy", "Club shop", "Boxes" };
struct stand { uint16_t holds; uint8_t seats, roof; };  /* holds: hundreds */
enum { TR_ALL, TR_FIT, TR_ATTACK, TR_DEFEND, TR_PASS, TR_SET, TR_REST, TRAININGS };
static const char *const f_training[TRAININGS] = { "A bit of everything", "Fitness", "Attacking", "Defending", "Keeping the ball", "Set pieces", "Rest and a bath" };
struct team {                           /* how the user's side is sent out */
    uint16_t pick[16];                  /* eleven and five on the bench; MEN: nobody */
    uint8_t shape, style, bold, hard, trap, captain, pens, frees, corners;    /* the last four: places in pick */
};
struct past { uint8_t year, club, div, place, of, w, d, l; uint16_t cups; uint8_t spare[2]; };
struct champs { uint8_t year, league[DIVS], cup[COMPS]; };
struct ask { uint16_t man; uint8_t club, tries; int32_t fee; };         /* a bid for one of the user's */

struct world {
    char magic[4];
    uint32_t rng;
    uint8_t year, slot, me, stage;      /* year: after 1900, of its August; me: the user's club or FREE */
    char name[2][20];                   /* the user's */
    uint8_t rep, board, warned, cheek;  /* the user's standing; the board's confidence */
    uint16_t won, drew, lost, weeks, cups_won, titles_won;
    int32_t spent, got;                 /* on players, this season */
    int32_t book[2][KINDS];             /* this season, last season */
    int32_t debt, fund;                 /* owed to the bank; what the board allows for players */
    uint16_t graph[60]; uint8_t ngraph, ticket, sponsor, tickets_sold;
    struct helper staff[JOBS], wanted[14];
    struct stand stands[4];
    uint8_t level[WORKS_], building[WORKS_];   /* half weeks to go */
    uint8_t training, effort, auto_subs, nothing;
    struct team team;
    uint16_t scouted[6]; uint8_t scout_left[6];
    uint8_t find_role, find_left; int32_t find_most;   /* what the chief scout looks for */
    uint16_t snub[12]; uint8_t snub_until[12];  /* those who will not talk again until then */
    uint8_t vacant[12];                         /* how long each of jobs has been open */
    uint8_t offer, offer_until;                 /* a club that wants the user; FREE: none */
    struct news news[NEWS_]; uint16_t nnews;   /* the newest at nnews - 1, round and round */
    struct ask asks[8];
    uint8_t jobs[12], applied[12];             /* clubs with nobody in charge; FREE: none */
    struct past past[40]; uint8_t npast;
    struct champs champs[40]; uint8_t nchamps;
    struct club club[CLUBS];
    struct boss boss[BOSSES];
    struct man man[MEN];
    struct game game[GAMES]; uint16_t ngames;
    uint8_t in[COMPS][128]; uint8_t nin[COMPS], round[COMPS];   /* who is left in each cup */
    uint8_t group[16], groups_on; struct row gt[16];
    uint8_t euro[3][16], neuro[3];      /* the British in Europe next season */
    uint16_t top_buy_man; int32_t top_buy; uint8_t top_buy_club, spare2[3];
    uint32_t sum;                       /* of all before it, in a file */
};
#include "apps/dunfermline/keep.h"
static struct { struct world w; struct more x; struct deep d; } all_;    /* a file is all three, one after the other */
#define W all_.w
#define XT all_.x
#define XD all_.d

/* ---- what never changes: the blob ---- */
static const uint8_t *fd, *fd_men, *fd_land, *fd_names;
static const char *fd_pool;
static int fd_clubs, fd_nmen, fd_lands, fd_len;
struct about { const char *name, *shortly, *nick, *ground, *boss, *land; uint8_t div, rep, pattern, c1, c2, c3, socks, change[6]; uint16_t holds; };       /* socks: 0 like the shirt, else a colour + 1; change: 1 if known, then pattern, two colours, shorts, socks */
static struct about club_[CLUBS];
static struct { int n; const uint8_t *at; } fd_first[4], fd_last[4];
static int f_16(const uint8_t *b) { return b[0] | b[1] << 8; }
static bool f_data(const uint8_t *b, int len)
{
    if (len < 12 || memcmp(b, "DfM2", 4))
        return false;
    fd = b, fd_len = len, fd_clubs = f_16(b + 4), fd_nmen = f_16(b + 6), fd_lands = f_16(b + 8);
    const uint8_t *c = b + 12;
    fd_men = c + fd_clubs * 27, fd_land = fd_men + fd_nmen * 14, fd_names = fd_land + fd_lands * 2;
    fd_pool = (const char *)fd_names + f_16(b + 10);
    if (fd_clubs != CLUBS)
        return false;
    for (int i = 0; i < CLUBS; i++, c += 27) {
        const char **s = &club_[i].name;
        for (int k = 0; k < 6; k++)
            s[k] = fd_pool + f_16(c + 2 * k);
        club_[i].holds = (uint16_t)f_16(c + 12);
        club_[i].div = c[14], club_[i].rep = c[15], club_[i].pattern = c[16], club_[i].c1 = c[17], club_[i].c2 = c[18], club_[i].c3 = c[19], club_[i].socks = c[20], memcpy(club_[i].change, c + 21, 6);
    }
    const uint8_t *n = fd_names;
    for (int t = 0; t < 8; t++) {
        int k = f_16(n);
        *(t < 4 ? &fd_first[t].n : &fd_last[t - 4].n) = k;
        *(t < 4 ? &fd_first[t].at : &fd_last[t - 4].at) = n + 2;
        n += 2 + 2 * k;
    }
    return true;
}
static const char *f_land(int n) { return fd_pool + f_16(fd_land + 2 * n); }
static const char *f_first(const struct man *m) { return fd_pool + m->first; }
static const char *f_last(const struct man *m) { return fd_pool + m->last; }

/* ---- chance ---- */
static unsigned rnd(unsigned n)
{
    W.rng ^= W.rng << 13, W.rng ^= W.rng >> 17, W.rng ^= W.rng << 5;
    return n ? (unsigned)((uint64_t)W.rng * n >> 32) : 0;
}
static bool pc(int of100) { return (int)rnd(100) < of100; }
static int bell(int spread) { return (int)(rnd((unsigned)spread + 1) + rnd((unsigned)spread + 1)) - spread; }  /* -spread to spread, mostly near 0 */
static int lim(int v, int a, int b) { return v < a ? a : v > b ? b : v; }

/* ---- the calendar: a slot is a Saturday or the Wednesday after it ---- */
#define SAT(w) (2 * ((w) + 3))          /* week 0 has the first Saturday of August */
#define WED(w) (2 * ((w) + 3) + 1)
enum { SLOTS = 92, DEADLINE = SAT(33) + 1 };   /* no buying after the end of March */
static bool f_leap(int y) { return y % 4 == 0; }
static const uint8_t f_mdays[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
static int f_days(int y, int m, int d)  /* since 1 January 1940; good until 2099 */
{
    int n = (y - 1940) * 365 + (y - 1937) / 4 + d - 1;
    for (int i = 1; i < m; i++)
        n += f_mdays[i - 1] + (i == 2 && f_leap(y));
    return n;
}
static void f_date(int n, int *y, int *m, int *d)
{
    *y = 1940, *m = 1;
    while (n >= 365 + f_leap(*y))
        n -= 365 + f_leap(*y), ++*y;
    while (n >= f_mdays[*m - 1] + (*m == 2 && f_leap(*y)))
        n -= f_mdays[*m - 1] + (*m == 2 && f_leap(*y)), ++*m;
    *d = n + 1;
}
static int f_slot_day(int slot)         /* days since 1940 */
{
    int n = f_days(1900 + W.year, 8, 1);
    while (n % 7 != 5)                  /* 1 January 1940 was a Monday */
        n++;
    return n - 21 + 7 * (slot / 2) + (slot & 1 ? 4 : 0);
}
static int f_today(void) { return f_slot_day(W.slot); }
static int f_age(const struct man *m) { return (f_today() - m->born) * 100 / 36525; }
static bool f_window(void) { return W.slot <= DEADLINE; }

/* ---- how good ---- */
static int f_raw(const struct man *m, int role)        /* his skills, weighed for that place */
{
    int s = 0;
    for (int k = 0; k < SKILLS; k++)
        s += m->sk[k] * f_weight[role][k];
    return s / 100;
}
static int f_at(const struct man *m, int role)
{
    if (m->pos >> role & 1)
        return f_raw(m, role);
    int best = 0;
    for (int r = 0; r < ROLES; r++)
        if (m->pos >> r & 1)
            best = MAX(best, MIN(f_raw(m, r), role ? (f_raw(m, role) + f_raw(m, r) + 8) / 2 : 100) * f_away[r][role] / 100);
    return best;
}
static int f_main(const struct man *m)  /* the place he is best at */
{
    int best = -1, b = 0;
    for (int r = 0; r < ROLES; r++)
        if (m->pos >> r & 1 && f_raw(m, r) > best)
            best = f_raw(m, r), b = r;
    return b;
}
static int f_good(const struct man *m) { return f_raw(m, f_main(m)); }
static int f_avg(const struct man *m) { int n = m->apps + m->subs; return n ? (m->marks + n / 2) / n : 0; }     /* in tenths */
static int f_line(int role) { return role == R_GK ? 0 : role <= R_DC ? 1 : role <= R_MC ? 2 : 3; }
static bool f_able(const struct man *m) { return !m->hurt && !m->ban; }
#include "apps/dunfermline/deep.h"
static int f_next(uint32_t *h, int n) { *h = *h * 1664525u + 1013904223u; return (int)((*h >> 12) % (unsigned)n); }
static void f_make_skills(struct man *m, int good, int rate, uint32_t h)       /* rate: goals in 100 games, or 255 */
{
    int role = 0;
#define NEXT(n) f_next(&h, n)
    while (!(m->pos >> role & 1))
        role++;
    if (m->pos & 1 << R_FC)
        role = R_FC;
    for (int k = 0; k < SKILLS; k++) {
        int w = f_weight[role][k];
        m->sk[k] = (uint8_t)lim(role == R_GK ? (k == KEEP ? good : k >= PACE ? good * 6 / 10 + NEXT(15) : 12 + NEXT(good / 3 + 4)) :
                                k == KEEP ? 3 + NEXT(12) : good - (w >= 14 ? 0 : w >= 7 ? 4 : 14 + (100 - good) / 6) + NEXT(17) - 8, 3, 99);
    }
    if (role != R_GK && rate < 200) {   /* those who really did score */
        int usual = role == R_FC ? 27 : role >= R_MR ? 11 : 4;
        m->sk[SHOT] = (uint8_t)lim(m->sk[SHOT] + lim((rate - usual) * (role == R_FC ? 4 : 9) / 10, -9, 13), 3, 99);
    }
    for (int pass = 0; pass < 4; pass++) {      /* until they weigh what they should */
        int by = good - f_raw(m, role);
        for (int k = 0; k < SKILLS && by; k++)
            if (f_weight[role][k] >= 7)
                m->sk[k] = (uint8_t)lim(m->sk[k] + by, 3, 99);
    }
    int a = NEXT(45), b = NEXT(40), c = NEXT(40), d = NEXT(30), e = NEXT(50), f = NEXT(40);     /* one by one: every compiler makes the same man */
    m->temper = (uint8_t)(10 + a + b), m->steady = (uint8_t)(30 + c + d), m->glass = (uint8_t)(5 + e + f);
#undef NEXT
}

/* ---- money ---- */
static int32_t f_round(int32_t v)       /* as sums are said */
{
    int32_t u = v < 1000 ? 50 : v < 20000 ? 500 : v < 100000 ? 5000 : v < 1000000 ? 25000 : v < 5000000 ? 100000 : 250000;
    return (v + u / 2) / u * u;
}
static int32_t f_step(const int32_t *t, int good)       /* t: at 0, 5, 10 ... 100 */
{
    int i = lim(good, 0, 99) / 5, r = lim(good, 0, 99) % 5;
    return t[i] + (t[i + 1] - t[i]) / 5 * r;
}
static int32_t f_value(const struct man *m)
{
    static const int32_t t[21] = { 100, 200, 400, 700, 1000, 1600, 2500, 5000, 10000, 20000, 42000, 85000, 180000, 350000, 700000, 1300000, 2500000, 4500000, 8500000, 14500000, 20000000 };
    int age = f_age(m), good = f_good(m);
    if (age < 24)
        good += MAX(m->could - good, 0) * (27 - MAX(age, 16)) / 22;
    int32_t v = f_step(t, good) / 100;
    v *= age < 28 ? 100 : age < 30 ? 92 : age == 30 ? 76 : age == 31 ? 60 : age == 32 ? 44 : age == 33 ? 30 : age == 34 ? 18 : 9;
    int left = m->until + 90 - W.year - (W.slot > SAT(10));     /* years of his contract */
    if (m->club != FREE && left <= 0)
        v = v / 10 * 6;
    return f_round(v);
}
static int32_t f_wage(int good, int age)
{
    static const int32_t t[21] = { 40, 40, 45, 50, 60, 75, 95, 130, 180, 250, 360, 540, 850, 1350, 2200, 3500, 5600, 9000, 15000, 25000, 34000 };
    int32_t w = f_step(t, good);
    if (age < 21)
        w = w * (60 + 8 * MAX(age - 16, 0)) / 100;
    return w < 1000 ? (w + 5) / 10 * 10 : (w + 25) / 50 * 50;
}
static void f_pay(int kind, int32_t v)  /* into or out of the user's club; v is never less than 0 */
{
    if (W.me == FREE)
        return;
    W.club[W.me].money += kind >= K_GATE ? v : -v;
    W.book[0][kind] += v;
}

/* ---- who plays where ---- */
static uint16_t f_squad[CLUBS][SQUAD];  /* made afresh by f_index; not saved */
static uint8_t f_nsquad[CLUBS];
static void f_index(void)
{
    memset(f_nsquad, 0, sizeof f_nsquad);
    for (int i = 0; i < MEN; i++) {
        int c = W.man[i].club;
        if (W.man[i].last && c < CLUBS && f_nsquad[c] < SQUAD)
            f_squad[c][f_nsquad[c]++] = (uint16_t)i;
    }
}
static void x_left(int i);              /* extra.h */
static int f_blank(void)
{
    static int from;
    for (int k = 0; k < MEN; k++) {
        int i = (from + k) % MEN;
        if (!W.man[i].last)
            return from = i;
    }
    int worst = -1;                     /* full: somebody nobody has gives up the game */
    for (int i = 0; i < MEN; i++)
        if (W.man[i].club == FREE && (worst < 0 || f_good(&W.man[i]) < f_good(&W.man[worst])))
            worst = i;
    if (worst >= 0)
        x_left(worst);
    return worst;
}
static int f_nation(int c)
{
    bool scot = c < BRITISH && f_scot(W.club[c].div);
    int r = (int)rnd(100);
    return scot ? (r < 88 ? 1 : r < 95 ? 0 : 3) : r < 86 ? 0 : r < 90 ? 1 : r < 95 ? 2 : 3;
}
static int f_new_man(int c, int role, int good, int age, int nation)
{
    int i = f_blank();
    if (i < 0)
        return -1;
    struct man *m = &W.man[i];
    memset(m, 0, sizeof *m), d_forget(i);
    int n = nation < 4 ? nation : 0;
    if (nation < 4) {
        m->first = (uint16_t)f_16(fd_first[n].at + 2 * rnd((unsigned)fd_first[n].n)), m->last = (uint16_t)f_16(fd_last[n].at + 2 * rnd((unsigned)fd_last[n].n));
    } else {                            /* the first name of one from there and the surname of another */
        for (int part = 0, tries = 0; part < 2; tries++) {
            const uint8_t *b = fd_men + rnd((unsigned)fd_nmen) * 14;
            if (b[1] == nation || tries > 4000)
                *(part ? &m->last : &m->first) = (uint16_t)f_16(b + (part ? 4 : 2)), part++;
        }
    }
    m->born = (uint16_t)(f_today() - age * 36525 / 100 - (int)rnd(365));
    m->nation = (uint8_t)nation, m->pos = (uint8_t)(1 << role), m->club = (uint8_t)c;
    if (role != R_GK && pc(18))
        m->pos |= (uint8_t)(1 << (role == R_DR || role == R_DL ? R_DC : role == R_DC ? (pc(50) ? R_DR : R_MC) : role == R_MC ? (pc(50) ? R_MR : R_DC) : role == R_FC ? (pc(50) ? R_MR : R_ML) : R_FC));
    f_make_skills(m, lim(good, 12, 96), 255, W.rng ^ (uint32_t)i * 2654435761u);
    m->could = (uint8_t)lim(good, 12, 99), m->flags = T_MADE;
    m->fit = 95, m->mood = 60, m->form = 50, m->lender = FREE;
    m->wage = (uint16_t)f_wage(f_good(m), age), m->until = (uint8_t)(W.year - 90 + 1 + (int)rnd(3)), m->joined = W.year;
    return i;
}
static void f_free(int i) { x_left(i), d_forget(i), memset(&W.man[i], 0, sizeof(struct man)); }

/* ---- news ---- */
static void f_tell(int kind, int man, int club, int x, int32_t v, bool answer)
{
    W.news[W.nnews++ % NEWS_] = (struct news){ (uint8_t)kind, W.slot, (uint8_t)(answer ? 2 : 0), (uint8_t)club, (uint16_t)man, (uint16_t)x, v };
}
static struct news *f_news_at(int back) { return back < W.nnews && back < NEWS_ ? &W.news[(W.nnews - 1 - back) % NEWS_] : 0; }

/* ---- shapes: ten places after the goalkeeper; x across, y up the pitch, of 100 ---- */
enum { SHAPES = 10, STYLES = 5 };
struct place { uint8_t role, x, y; };
static const struct { const char *name; struct place at[11]; } f_shape[SHAPES] = {
    { "4-4-2",   { { R_GK, 50, 4 }, { R_DR, 86, 24 }, { R_DC, 62, 19 }, { R_DC, 38, 19 }, { R_DL, 14, 24 }, { R_MR, 86, 52 }, { R_MC, 61, 46 }, { R_MC, 39, 46 }, { R_ML, 14, 52 }, { R_FC, 61, 78 }, { R_FC, 39, 78 } } },
    { "4-3-3",   { { R_GK, 50, 4 }, { R_DR, 86, 24 }, { R_DC, 62, 19 }, { R_DC, 38, 19 }, { R_DL, 14, 24 }, { R_MC, 73, 48 }, { R_MC, 50, 44 }, { R_MC, 27, 48 }, { R_FC, 78, 74 }, { R_FC, 50, 80 }, { R_FC, 22, 74 } } },
    { "4-5-1",   { { R_GK, 50, 4 }, { R_DR, 86, 24 }, { R_DC, 62, 19 }, { R_DC, 38, 19 }, { R_DL, 14, 24 }, { R_MR, 87, 54 }, { R_MC, 67, 46 }, { R_MC, 50, 42 }, { R_MC, 33, 46 }, { R_ML, 13, 54 }, { R_FC, 50, 79 } } },
    { "5-3-2",   { { R_GK, 50, 4 }, { R_DR, 89, 28 }, { R_DC, 69, 19 }, { R_DC, 50, 16 }, { R_DC, 31, 19 }, { R_DL, 11, 28 }, { R_MC, 72, 49 }, { R_MC, 50, 46 }, { R_MC, 28, 49 }, { R_FC, 61, 78 }, { R_FC, 39, 78 } } },
    { "3-5-2",   { { R_GK, 50, 4 }, { R_DC, 72, 20 }, { R_DC, 50, 17 }, { R_DC, 28, 20 }, { R_MR, 89, 48 }, { R_MC, 68, 48 }, { R_MC, 50, 42 }, { R_MC, 32, 48 }, { R_ML, 11, 48 }, { R_FC, 61, 78 }, { R_FC, 39, 78 } } },
    { "4-2-4",   { { R_GK, 50, 4 }, { R_DR, 86, 24 }, { R_DC, 62, 19 }, { R_DC, 38, 19 }, { R_DL, 14, 24 }, { R_MC, 62, 46 }, { R_MC, 38, 46 }, { R_MR, 87, 70 }, { R_FC, 61, 80 }, { R_FC, 39, 80 }, { R_ML, 13, 70 } } },
    { "4-4-1-1", { { R_GK, 50, 4 }, { R_DR, 86, 24 }, { R_DC, 62, 19 }, { R_DC, 38, 19 }, { R_DL, 14, 24 }, { R_MR, 86, 50 }, { R_MC, 61, 43 }, { R_MC, 39, 43 }, { R_ML, 14, 50 }, { R_FC, 55, 64 }, { R_FC, 45, 81 } } },
    { "5-4-1",   { { R_GK, 50, 4 }, { R_DR, 89, 27 }, { R_DC, 69, 19 }, { R_DC, 50, 16 }, { R_DC, 31, 19 }, { R_DL, 11, 27 }, { R_MR, 85, 50 }, { R_MC, 61, 45 }, { R_MC, 39, 45 }, { R_ML, 15, 50 }, { R_FC, 50, 78 } } },
    { "3-4-3",   { { R_GK, 50, 4 }, { R_DC, 72, 20 }, { R_DC, 50, 17 }, { R_DC, 28, 20 }, { R_MR, 87, 50 }, { R_MC, 61, 45 }, { R_MC, 39, 45 }, { R_ML, 13, 50 }, { R_FC, 75, 74 }, { R_FC, 50, 80 }, { R_FC, 25, 74 } } },
    { "4-1-3-2", { { R_GK, 50, 4 }, { R_DR, 86, 24 }, { R_DC, 62, 19 }, { R_DC, 38, 19 }, { R_DL, 14, 24 }, { R_MC, 50, 36 }, { R_MR, 80, 56 }, { R_MC, 50, 57 }, { R_ML, 20, 56 }, { R_FC, 61, 79 }, { R_FC, 39, 79 } } },
};
static const char *const f_style[STYLES] = { "Mixed", "Passing", "Long ball", "Counter-attack", "Pressing" };
static const char *const f_bold[3] = { "Careful", "Normal", "All-out attack" };
static const char *const f_hard[3] = { "Fair", "Normal", "Hard" };
static int f_ready(const struct man *m, int role)       /* as he is this week */
{
    int v = f_at(m, role);
    return v * (60 + m->fit * 2 / 5) / 100 + (m->form - 50) / 14;
}
static bool f_best_team(int c, int shape, uint16_t pick[16], bool rest)        /* false: not even eleven */
{
    const uint16_t *s = f_squad[c];
    int n = f_nsquad[c];
    bool used[SQUAD] = { false };
    for (int i = 0; i < 16; i++)
        pick[i] = MEN;
    for (int turn = 0; turn < 11; turn++) {     /* the place hardest to fill well goes first */
        int bp = -1, bm = -1, bgap = -1;
        for (int p = 0; p < 11; p++) {
            if (pick[p] < MEN)
                continue;
            int a = -1, b = -1, am = -1, role = f_shape[shape].at[p].role;
            for (int k = 0; k < n; k++) {
                const struct man *m = &W.man[s[k]];
                if (used[k] || !f_able(m))
                    continue;
                int v = f_ready(m, role) * 4 + (rest && f_good(m) > 60 ? -30 : 0);
                if (v > a)
                    b = a, a = v, am = k;
                else if (v > b)
                    b = v;
            }
            if (am >= 0 && a - b + (p == 0 ? 500 : 0) > bgap)
                bgap = a - b + (p == 0 ? 500 : 0), bp = p, bm = am;
        }
        if (bp < 0)
            return false;
        pick[bp] = s[bm], used[bm] = true;
    }
    static const uint8_t want[5] = { R_GK, R_MC, R_FC, R_DC, R_MR };
    for (int b = 0; b < 5; b++) {
        int a = -1, am = -1;
        for (int k = 0; k < n; k++) {
            const struct man *m = &W.man[s[k]];
            if (!used[k] && f_able(m) && (want[b] == R_GK) == (m->pos == 1) && f_ready(m, want[b]) > a)
                a = f_ready(m, want[b]), am = k;
        }
        if (am >= 0)
            pick[11 + b] = s[am], used[am] = true;
    }
    return true;
}
static int f_strength(int c)            /* of its best eleven */
{
    uint16_t p[16];
    int s = 0;
    if (!f_best_team(c, W.club[c].shape, p, false))
        return 20;
    for (int i = 0; i < 11; i++)
        s += f_at(&W.man[p[i]], f_shape[W.club[c].shape].at[i].role);
    return s / 11;
}
static void f_team_auto(void)           /* the assistant picks the user's side */
{
    struct team *t = &W.team;
    if (W.me == FREE)
        return;
    f_best_team(W.me, t->shape, t->pick, false);
    int best[4] = { -1, -1, -1, -1 };
    for (int i = 0; i < 11; i++) {
        if (t->pick[i] >= MEN)
            continue;
        const struct man *m = &W.man[t->pick[i]];
        int v[4] = { MIN(f_age(m), 32) * 2 + m->steady / 3 + m->all_apps / 20 - m->temper / 4, i ? m->sk[SHOT] + m->steady / 4 : 0, i ? m->sk[PASS] + m->sk[SHOT] : 0, i ? m->sk[PASS] + m->sk[SKIL] - (m->pos >> R_FC & 1) * 20 : 0 };
        uint8_t *who[4] = { &t->captain, &t->pens, &t->frees, &t->corners };
        for (int k = 0; k < 4; k++)
            if (v[k] > best[k])
                best[k] = v[k], *who[k] = (uint8_t)i;
    }
}
static int f_bench(int c) { return W.club[c].div == E1 || W.club[c].div == EUROPE ? 5 : 3; }    /* how many may sit on it */
static int f_trouble(void)              /* why the user's eleven cannot play: 0, or 1 + the place */
{
    for (int i = 0; i < 11; i++) {
        int m = W.team.pick[i];
        if (m >= MEN || W.man[m].club != W.me || !f_able(&W.man[m]))
            return 1 + i;
    }
    return 0;
}
static void f_tidy_team(void)           /* those who are gone, hurt or banned leave the bench and the team */
{
    for (int i = 0; i < 16; i++) {
        int m = W.team.pick[i];
        if (m < MEN && (W.man[m].club != W.me || !W.man[m].last))
            W.team.pick[i] = MEN;
    }
}

/* ---- tables ---- */
static int f_points(const struct row *r) { return 3 * (r->w[0] + r->w[1]) + r->d[0] + r->d[1] + r->less; }
static int f_played(const struct row *r) { return r->w[0] + r->w[1] + r->d[0] + r->d[1] + r->l[0] + r->l[1]; }
static int f_for(const struct row *r) { return r->f[0] + r->f[1]; }
static int f_against(const struct row *r) { return r->a[0] + r->a[1]; }
static bool f_above(const struct row *a, const struct row *b, bool goals_first)
{
    int x = f_points(a), y = f_points(b);
    if (x != y)
        return x > y;
    int da = f_for(a) - f_against(a), db = f_for(b) - f_against(b);
    if (goals_first && f_for(a) != f_for(b))    /* the Football League counted goals scored first */
        return f_for(a) > f_for(b);
    return da != db ? da > db : f_for(a) > f_for(b);
}
static int f_table(int div, uint8_t *out)       /* the clubs of it, best first */
{
    int n = 0;
    for (int c = 0; c < BRITISH; c++)
        if (W.club[c].div == div) {
            int i = n++;
            for (; i && f_above(&W.club[c].t, &W.club[out[i - 1]].t, div == E2 || div == E3 || div == E4); i--)
                out[i] = out[i - 1];
            out[i] = (uint8_t)c;
        }
    return n;
}
static int f_place(int c)               /* 1: top */
{
    uint8_t t[24];
    int n = W.club[c].div < DIVS ? f_table(W.club[c].div, t) : 0;
    for (int i = 0; i < n; i++)
        if (t[i] == c)
            return i + 1;
    return 0;
}
static void f_enter(struct row *h, struct row *a, int hg, int ag)
{
    int r = hg > ag ? 0 : hg == ag ? 1 : 2;
    (r == 0 ? h->w : r == 1 ? h->d : h->l)[0]++, (r == 0 ? a->l : r == 1 ? a->d : a->w)[1]++;
    h->f[0] = (uint8_t)(h->f[0] + hg), h->a[0] = (uint8_t)(h->a[0] + ag), a->f[1] = (uint8_t)(a->f[1] + ag), a->a[1] = (uint8_t)(a->a[1] + hg);
}
#include "apps/dunfermline/cups.h"
#include "apps/dunfermline/extra.h"
#include "apps/dunfermline/match.h"
#include "apps/dunfermline/life.h"
#include "apps/dunfermline/office.h"
