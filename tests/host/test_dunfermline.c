/*
 * Years of football on a PC (docs/DUNFERMLINE.md): seasons are played from
 * August to May for clubs large and small, everything the screens let the
 * user do is done at random, and the world is looked over as it goes.
 *   test_dunfermline DATA.bin [seasons [seed [say]]]
 */
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define ABS(a) ((a) < 0 ? -(a) : (a))
#define ksnprintf snprintf
#pragma GCC diagnostic ignored "-Wunused-function"
#include "apps/dunfermline/game.h"

static long checks, failed;
#define OK(c, ...) do { checks++; if (!(c)) { failed++; if (failed < 30) printf("FAILED %d: %s: ", __LINE__, #c), printf(__VA_ARGS__), puts(""); } } while (0)
static bool say;

static void look_over(const char *when)
{
    int n[DIVS] = { 0 };
    for (int c = 0; c < BRITISH; c++)
        n[W.club[c].div]++;
    for (int d = 0; d < DIVS; d++)
        OK(n[d] == f_size[d], "%s: %d in %s", when, n[d], f_div[d]);
    for (int i = 0; i < MEN; i++) {
        const struct man *m = &W.man[i];
        if (!m->last)
            continue;
        OK(m->pos && m->club != 254 && (m->club == FREE || m->club < CLUBS), "man %d club %d", i, m->club);
        for (int k = 0; k < SKILLS; k++)
            OK(m->sk[k] >= 1 && m->sk[k] <= 99, "%s skill %d", f_last(m), m->sk[k]);
        OK(m->fit <= 100 && m->mood <= 100 && m->form <= 100, "%s", f_last(m));
    }
    for (int c = 0; c < CLUBS; c++) {
        uint16_t p[16];
        OK(f_nsquad[c] <= SQUAD && f_nsquad[c] >= 14, "%s %s has %d", when, club_[c].shortly, f_nsquad[c]);
        OK(f_best_team(c, 0, p, false) || c == W.me, "%s: %s cannot field a team (%d)", when, club_[c].shortly, f_nsquad[c]);
    }
    for (int k = 0; k < NEWS_ && f_news_at(k); k++)
        OK(f_news_at(k)->kind && f_news_at(k)->kind < NEWS_KINDS, "news %d", f_news_at(k)->kind);
}
static void meddle(void)                /* whatever a user may do, at random */
{
    int t = 0;
    int32_t w;
    if (W.offer != FREE && W.me != W.offer && rand() % 3 == 0)
        f_take_over(W.offer);
    for (int k = 0; k < 12; k++)
        if (W.jobs[k] != FREE && (W.me == FREE || rand() % 60 == 0))
            f_apply(k);
    if (W.me == FREE)
        return;
    for (int k = 0; k < 8; k++)
        if (W.asks[k].man < MEN && rand() % 2)
            f_answer(&W.asks[k], rand() % 3, W.asks[k].fee * (100 + rand() % 60) / 100);
    if (rand() % 4 == 0) {
        int i = rand() % MEN;
        if (W.man[i].last && W.man[i].club != W.me && f_good(&W.man[i]) > W.club[W.me].rep - 6) {
            int32_t p = f_price(i);
            int a = f_offer(i, p, &t, &w);
            if (a == D_YES && (t = 0, f_terms(i, f_wants(i, W.me), 2, &t)) == D_YES)
                f_sign(i, p, f_wants(i, W.me), 1 + rand() % 4);
            else if (rand() % 2)
                f_borrow(i);
        }
    }
    if (f_nsquad[W.me] > 26 && rand() % 6 == 0)
        f_let_go(f_squad[W.me][rand() % f_nsquad[W.me]]);
    if (rand() % 12 == 0)
        f_build(rand() % WORKS_, rand() & 1);
    if (rand() % 10 == 0)
        f_hire(rand() % 14, rand() % JOBS);
    if (rand() % 10 == 0)
        W.find_role = (uint8_t)(rand() % ROLES), W.find_left = 2, W.find_most = 100000;
    for (int k = 0; k < f_nsquad[W.me]; k++) {
        struct man *m = &W.man[f_squad[W.me][k]];
        if (m->until + 90 <= W.year + 1 && W.slot > 50 && m->lender == FREE && f_grade(W.me, f_squad[W.me][k]) < 75 && rand() % 6 == 0)
            f_contract(f_squad[W.me][k], f_wants(f_squad[W.me][k], W.me), 2);
        if (rand() % 90 == 0)
            m->flags ^= T_LISTED;
    }
    /* and in the office */
    if (XT.press)
        for (int k = 0; k < NEWS_ && f_news_at(k); k++)
            if (x_asked(f_news_at(k)) && rand() % 3)
                x_reply(f_news_at(k), rand() % 3);
    if (rand() % 3 == 0)
        x_have_word(f_squad[W.me][rand() % f_nsquad[W.me]], rand() % SAYS);
    if (rand() % 20 == 0)
        x_friendly(rand() % 3);
    if (rand() % 12 == 0)
        W.man[f_squad[W.me][rand() % f_nsquad[W.me]]].flags |= T_LOANS;
    char what[200];
    int says = 0;
    while (x_advice(says, what, sizeof what)) {
        OK(what[0] && strlen(what) < 190, "advice %d", says);
        says++;
    }
    OK(says && says < 20, "%d pieces of advice", says);
    int g = f_next_game(W.me, W.slot);
    if (g >= 0) {
        struct plan p = x_plan(g);
        OK(p.style < STYLES && p.bold < 3 && p.hard < 3 && p.why, "a plan");
    }
    struct line top[8];
    int n = x_top(top, 8, rand() & 1);
    for (int i = 1; i < n; i++)
        OK(top[i].apps <= top[i - 1].apps || top[i].goals <= top[i - 1].goals, "in order");
    if (rand() % 9 == 0)
        W.team.shape = (uint8_t)(rand() % SHAPES), W.team.style = (uint8_t)(rand() % STYLES), W.team.bold = (uint8_t)(rand() % 3), W.team.hard = (uint8_t)(rand() % 3), W.team.trap = rand() & 1;
}

int main(int argc, char **argv)
{
    static uint8_t data[1 << 18];
    static struct play g;
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : 0;
    int len = f ? (int)fread(data, 1, sizeof data, f) : 0, years = argc > 2 ? atoi(argv[2]) : 3;
    if (!len || !f_data(data, len))
        return puts("no data"), 1;
    unsigned seed = argc > 3 ? (unsigned)atoi(argv[3]) : 7;
    say = argc > 4;
    srand(seed);
    int y, m, d;
    W.year = 96;
    f_date(f_slot_day(SAT(0)), &y, &m, &d);
    OK(y == 1996 && m == 8 && d == 3, "%d-%d-%d", y, m, d);
    f_date(f_slot_day(SAT(41)), &y, &m, &d);
    OK(y == 1997 && m == 5 && d == 17, "%d-%d-%d", y, m, d);
    int me = 0;
    while (strcmp(club_[me].shortly, "Dunfermline"))
        me++;
    if (seed % 3)
        me = rand() % BRITISH;
    f_new(seed * 2654435761u | 1, me, "Bert", "Tester");
    look_over("at first");
    long goals = 0, games = 0, home = 0, draws = 0, cup_games = 0, shoot = 0, reds = 0, yellows = 0, hurts = 0, big = 0, mine = 0;
    for (int s = 0; s < years; s++) {
        int year = W.year;
        for (int c = 0; say && c < BRITISH; c++)
            if (c == 0 || c == 19 || c == 20 || c == 91 || c == 114 || c == 118 || c == 153)
                printf("%d %s rep %d strength %d squad %d worth %d fans %d\n", year, club_[c].shortly, W.club[c].rep, f_strength(c), f_nsquad[c], W.club[c].money, W.club[c].fans * 10);
        while (W.year == year) {
            if (rand() % 40 == 0 && W.me != FREE) {     /* away for a while: the assistant sees to it */
                int was = W.slot, y0 = W.year;
                x_holiday(4);
                OK(W.year > y0 || (W.slot >= was && W.slot <= was + 4), "back at %d from %d", W.slot, was);
                if (W.year > y0)
                    break;
            }
            meddle();
            int before = W.slot;
            f_others();
            int i = f_mine();
            if (i >= 0) {
                if (f_trouble())
                    f_team_auto();
                if (f_trouble())
                    f_new_man(W.me, R_MC, 30, 20, 0), f_new_man(W.me, R_GK, 30, 20, 0), f_index(), f_team_auto();
                f_start(&g, i, false);
                int steps = 0;
                while (g.half != OVER && ++steps < 400) {
                    f_minute(&g);
                    int k = W.game[i].home != W.me;
                    if (rand() % 40 == 0)
                        f_come_on(&g, k, rand() % 11, 11 + rand() % 5);
                    int on = 0;
                    for (int j = 0; j < g.s[k].n; j++)
                        on += f_on(&g.s[k].p[j]);
                    OK(on <= 11 && on >= 5, "%d on the pitch", on);
                    OK(f_keeper(&g.s[k]) >= 0, "nobody in goal at %d", g.minute);
                }
                OK(steps < 400, "a game without end");
                OK(g.nev < EVENTS, "%d events", g.nev);
                for (int e = 0; e < g.nev; e++)
                    yellows += g.ev[e].kind == EV_YELLOW, reds += g.ev[e].kind == EV_RED, hurts += g.ev[e].kind == EV_HURT;
                mine++;
                f_mine_done(&g);
            }
            for (int k = 0; k < W.ngames; k++) {
                const struct game *q = &W.game[k];
                if (q->slot != W.slot)
                    continue;
                OK(q->flags & G_DONE, "not played: %s-%s", club_[q->home].shortly, club_[q->away].shortly);
                if (q->comp == C_LEAGUE)
                    games++, goals += q->h + q->a, home += q->h > q->a, draws += q->h == q->a;
                else
                    cup_games++, shoot += q->ph != q->pa;
                big = MAX(big, MAX(q->h, q->a));
            }
            if (W.slot == SLOTS - 1) {
                for (int k = 0; k < W.ngames; k++)
                    OK(W.game[k].flags & G_DONE, "left over: slot %d %s-%s %s", W.game[k].slot, club_[W.game[k].home].shortly, club_[W.game[k].away].shortly, f_comp[W.game[k].comp]);
                for (int c = 0; c < BRITISH; c++)
                    OK(f_played(&W.club[c].t) == (f_size[W.club[c].div] == 10 ? 36 : 2 * (f_size[W.club[c].div] - 1)), "%s played %d", club_[c].shortly, f_played(&W.club[c].t));
                for (int d = 0; say && d < DIVS; d++) {
                    uint8_t t[24];
                    int n = f_table(d, t);
                    printf("  %s: ", f_div[d]);
                    for (int k = 0; k < n; k++)
                        printf("%s %d (%d-%d)%s", club_[t[k]].shortly, f_points(&W.club[t[k]].t), f_for(&W.club[t[k]].t), f_against(&W.club[t[k]].t), k < n - 1 ? ", " : "\n");
                }
                if (say) {
                    int b[3] = { 0 }, most[3] = { 0 };
                    for (int i = 0; i < MEN; i++)
                        for (int k = 0; k < 3; k++)
                            if (W.man[i].last && W.man[i].club < BRITISH && W.club[W.man[i].club].div == (k ? k == 1 ? S1 : S2 : E1) && W.man[i].lgoals > most[k])
                                b[k] = i, most[k] = W.man[i].lgoals;
                    for (int k = 0; k < 3; k++)
                        printf("  scorer %s %s %d; ", f_last(&W.man[b[k]]), W.man[b[k]].club < CLUBS ? club_[W.man[b[k]].club].shortly : "-", W.man[b[k]].lgoals);
                    puts("");
                }
            }
            f_evening();
            OK(W.slot == before + 1 || W.slot == 0, "slot %d", W.slot);
            if (W.slot == 0) {
                const struct champs *h = &W.champs[W.nchamps - 1];
                for (int c = C_FA; c <= C_CWC; c++)
                    OK(h->cup[c] != FREE, "nobody won the %s", f_comp[c]);
                if (say) {
                    printf("  cups:");
                    for (int c = C_FA; c <= C_CWC; c++)
                        printf(" %s: %s;", f_comp[c], h->cup[c] == FREE ? "-" : club_[h->cup[c]].shortly);
                    printf("\n  you: %s, board %d, rep %d, money %d\n", W.me == FREE ? "nowhere" : club_[W.me].shortly, W.board, W.rep, W.me == FREE ? 0 : W.club[W.me].money);
                    for (int k = 0; k < KINDS && W.me != FREE; k++)
                        printf("  %s %d;", f_kind[k], W.book[1][k]);
                    puts("");
                    int lvl[20] = { 0 }, all = 0;
                    for (int i = 0; i < MEN; i++)
                        if (W.man[i].last)
                            lvl[f_good(&W.man[i]) / 5]++, all++;
                    printf("  %d men:", all);
                    for (int k = 4; k < 20; k++)
                        printf(" %d+:%d", k * 5, lvl[k]);
                    printf("; dearest %s %d\n", W.top_buy_man < MEN ? f_last(&W.man[W.top_buy_man]) : "", W.top_buy);
                }
            }
            if (W.slot % 23 == 0)
                look_over("later");
        }
        f_seal();
        static union { char b[sizeof all_]; } keep;
        memcpy(&keep, &all_, sizeof all_);
        OK(f_sound() && x_read(sizeof all_), "a game that cannot be read again");
        OK(!memcmp(&keep, &all_, sizeof all_), "reading changed it");
        W.club[3].money ^= 1;
        OK(!f_sound(), "a spoilt file was taken");
        memcpy(&all_, &keep, sizeof all_);
        XT.run ^= 1;
        OK(!x_read(sizeof all_), "a spoilt second half was taken");
        OK(!x_read(sizeof W + 5), "half a file was taken");
        OK(f_sound() && x_read(sizeof W) && !XT.run && !XT.nown, "one from before is not read");
        memcpy(&all_, &keep, sizeof all_);
        XD.goals[9] ^= 1;
        OK(!x_read(sizeof all_), "a spoilt third part was taken");
        OK(x_read((int)__builtin_offsetof(__typeof__(all_), d)) && !XD.goals[9] && !XD.was[9][0].year, "one from version 4 is not read");
        memcpy(&all_, &keep, sizeof all_);
        int with = 0;
        for (int i = 0; i < MEN; i++) {
            if (!W.man[i].last)
                continue;
            with += XD.was[i][0].year != 0;
            for (int k = 0; k < ABLES; k++) {
                int v = d_able(&W.man[i], k);
                OK(v >= 1 && v <= 20, "an ability out of twenty is not");
            }
            for (int k = 1; k < YEARS; k++)
                OK(!XD.was[i][k].year || XD.was[i][k - 1].year >= XD.was[i][k].year, "his years are out of order");
        }
        OK(with > 1500, "hardly anybody has a past");
        f_index();
    }
    /* the challenges: each begins as its story says, and ends one way or the other */
    printf("dunfermline: %d medals, %d of the hall, %d answers, %d lent, derbies %d-%d-%d, longest run %d\n", x_medal_count(), XT.nown, XT.answers, XT.lent, XT.derby[0], XT.derby[1], XT.derby[2], XT.run_best);
    for (int i = 0; i < PAIRS; i++)
        for (int k = 0; k < 2; k++)
            OK(x_club(x_pairs[i][k]) < BRITISH, "no club is called %s", x_pairs[i][k]);
    for (int c = seed % 2; c < CHALLENGES; c += 2) {
        int club = x_club(x_challenge[c].club);
        OK(club < BRITISH, "no club for %s", x_challenge[c].name);
        f_new(seed + 77u * (unsigned)c, club, "Bert", "Tester");
        x_challenge_on(c);
        OK(XT.scen_state == 1, "%s is not on", x_challenge[c].name);
        if (c == 0)
            OK(f_points(&W.club[club].t) == -12, "no points gone");
        if (c == 2) {
            int t = 0, i = 0;
            int32_t w;
            W.fund = 50000000, W.club[club].money = 50000000;
            while (W.man[i].club != 40)
                i++;
            OK(f_offer(i, 1000000, &t, &w) == D_MONEY, "a cheque was written");
        }
        for (int s = 0; s < SLOTS && XT.scen_state == 1; s++)
            x_holiday(1);
        if (x_challenge[c].years == 1)
            OK(XT.scen_state > 1, "%s never ends", x_challenge[c].name);
    }
    int sky[WEATHERS] = { 0 };
    for (int i = 0; i < W.ngames; i++)
        sky[x_weather(&W.game[i])]++;
    for (int i = 0; i < WEATHERS; i++)
        OK(sky[i] > W.ngames / 200, "%s: %d of %d", x_weather_[i], sky[i], W.ngames);
    double g1 = (double)goals / games;
    OK(g1 > 2.2 && g1 < 3.1, "%.2f goals a game", g1);
    OK(home * 100 / games > 38 && home * 100 / games < 54, "home wins %ld%%", home * 100 / games);
    printf("dunfermline: %d seasons, %ld league games, %.2f goals, home %ld%%, drawn %ld%%, %ld cup games, %ld shoot-outs, most goals %ld; the user's %ld: %.2f booked, %.2f off, %.2f hurt; world %zu bytes\n", years, games, g1,
           home * 100 / games, draws * 100 / games, cup_games, shoot, big, mine, (double)yellows / MAX(mine, 1), (double)reds / MAX(mine, 1), (double)hurts / MAX(mine, 1), sizeof all_);
    printf("dunfermline: %ld checks, %ld failed\n", checks, failed);
    return failed != 0;
}
