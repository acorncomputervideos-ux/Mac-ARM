#pragma once
/*
 * Dunfermline Manager between games (docs/DUNFERMLINE.md): a new game, the
 * week's money, training, injuries, buying and selling, managers sacked and
 * hired, the board, the ground; and the summer, when clubs go up and down,
 * players grow old and boys sign on.
 */
static int32_t f_worth(int rep)         /* what a player as good as the club is worth */
{
    static const int32_t t[21] = { 1, 2, 4, 7, 10, 16, 25, 50, 100, 200, 420, 850, 1800, 3500, 7000, 13000, 25000, 45000, 85000, 145000, 200000 };
    return f_step(t, rep) * 1;
}
static const char *f_boss_name(const struct boss *b, char *t, int n)
{
    ksnprintf(t, (size_t)n, "%s%s%s", fd_pool + b->first, b->first ? " " : "", fd_pool + b->last);
    return t;
}

/* ---- office.h ---- */
static void x_medal(int i);
static bool x_no_cheques(void);
static void x_new_club(void);
static void x_after(struct play *p);
static void x_week(void);
static void x_evening(void);
static void x_season(const struct champs *h, int div, int place);

/* ---- moving house ---- */
static void f_move(int i, int to, int32_t fee)
{
    struct man *m = &W.man[i];
    int from = m->club;
    d_keep(i, false);
    if (from < CLUBS)
        W.club[from].money += fee;
    if (to < CLUBS)
        W.club[to].money -= fee;
    if (from == W.me && from != FREE)
        W.club[from].money -= fee, f_pay(K_FEES_IN, fee), W.got += fee, W.fund += fee / 10 * 7;
    if (to == W.me && to != FREE)
        W.club[to].money += fee, f_pay(K_FEES_OUT, fee), W.spent += fee, W.fund -= fee;
    m->club = (uint8_t)to, m->cost = (uint32_t)fee, m->lender = FREE, m->back = 0;
    m->flags &= (uint8_t)~(T_LISTED | T_LOANS | T_KEEP | T_UNHAPPY | T_YOUTH), m->joined = W.year, m->train = 0;
    m->mood = (uint8_t)MAX(m->mood, 60);
    if (to == W.me)
        m->flags |= T_SEEN;
    if (fee > W.top_buy)
        W.top_buy = fee, W.top_buy_man = (uint16_t)i, W.top_buy_club = (uint8_t)to;
    f_index();
    f_tidy_team();
}
static int f_grade(int c, int i)        /* where he stands in his club: 0 its best, 100 its worst */
{
    int n = 0, g = f_good(&W.man[i]);
    for (int k = 0; k < f_nsquad[c]; k++)
        n += f_good(&W.man[f_squad[c][k]]) > g;
    return n * 100 / MAX(f_nsquad[c], 1);
}
static int32_t f_price(int i)           /* what his club would want */
{
    const struct man *m = &W.man[i];
    int32_t v = f_value(m);
    if (m->club == FREE)
        return 0;
    int g = f_grade(m->club, i), by = m->flags & T_LISTED ? 82 : g < 15 ? 165 : g < 40 ? 138 : g < 65 ? 112 : 95;
    if (m->flags & T_KEEP)
        by += 60;
    return f_round((int32_t)((int64_t)v * by / 100));
}

/* ---- the user buys ---- */
enum { D_YES, D_MORE, D_NO, D_SHUT, D_MONEY, D_FULL, D_SMALL, D_SNUB, D_LOANED };     /* what they say */
static const char *const f_says[] = { "They accept.", "They want more.", "They will not sell him for that.", "Nobody may be bought between the end of March and the summer.", "The board will not spend so much.",
                                      "There is no room in the squad: forty is the most.", "He thinks the club too small for him.", "They will not talk about him again for a while.", "He is only on loan where he is." };
static bool f_snubbed(int i)
{
    for (int k = 0; k < 12; k++)
        if (W.snub[k] == i && W.snub_until[k] > W.slot)
            return true;
    return false;
}
static void f_snub(int i, int slots)
{
    int k = 0;
    for (int j = 0; j < 12; j++)
        if (W.snub_until[j] < W.snub_until[k])
            k = j;
    W.snub[k] = (uint16_t)i, W.snub_until[k] = (uint8_t)MIN(W.slot + slots, 250);
}
static int f_may_buy(int i)
{
    const struct man *m = &W.man[i];
    return !f_window() ? D_SHUT : f_nsquad[W.me] >= 40 ? D_FULL : f_snubbed(i) ? D_SNUB : m->lender != FREE ? D_LOANED : D_YES;
}
static int f_offer(int i, int32_t fee, int *tries, int32_t *want)       /* tries: 0 at first */
{
    int why = f_may_buy(i);
    if (why)
        return why;
    if (fee > W.fund || (fee && x_no_cheques()) || fee > W.club[W.me].money + 50000)
        return D_MONEY;
    int32_t p = f_price(i);
    *want = p;
    if (fee >= p)
        return D_YES;
    if (fee < p / 2 || ++*tries > 3) {
        f_snub(i, 8);
        return D_NO;
    }
    if (fee >= p - p / 100 * (4 + (int)rnd(8)))
        return D_YES;
    *want = f_round(p - (p - fee) / 6 * *tries);        /* they come down a little */
    return D_MORE;
}
static int32_t f_wants(int i, int c)    /* a week, to play for club c */
{
    const struct man *m = &W.man[i];
    int32_t w = f_wage(f_good(m), f_age(m));
    if (m->club == c)
        w = MAX(w, m->wage) + w / 20;
    else
        w = MAX(w, m->wage / 100 * 104) + w / 12;
    int down = W.club[c].rep - f_good(m);
    if (down < -3)                      /* a small club pays for it */
        w += w / 100 * MIN((-3 - down) * 5, 60);
    if (m->flags & T_UNHAPPY)
        w += w / 6;
    return MIN(w < 1000 ? (w + 9) / 10 * 10 : (w + 49) / 50 * 50, 65000);
}
static int32_t f_extra(int i) { return f_round(f_wants(i, W.me) * (W.man[i].club == FREE ? 8 : 5)); }  /* for signing */
static int f_terms(int i, int32_t wage, int years, int *tries)
{
    const struct man *m = &W.man[i];
    int gap = f_good(m) - W.club[W.me].rep, from = m->club < CLUBS ? W.club[m->club].rep - W.club[W.me].rep : -20;
    int32_t want = f_wants(i, W.me);
    if (m->club != W.me && gap > 9 && from > 6 && !(m->flags & T_LISTED))
        return D_SMALL;
    if (f_age(m) > 31 && years == 1)
        want += want / 12;              /* he would like it longer; a boy is as happy with less */
    if (wage >= want)
        return D_YES;
    if (++*tries > 3 || wage < want / 100 * 70) {
        f_snub(i, 6);
        return D_NO;
    }
    return wage >= want / 100 * 96 && pc(50) ? D_YES : D_MORE;
}
static void f_contract(int i, int32_t wage, int years)
{
    W.man[i].wage = (uint16_t)lim((int)wage, 30, 65000), W.man[i].until = (uint8_t)(W.year - 90 + years);
}
static void f_sign(int i, int32_t fee, int32_t wage, int years)
{
    int from = W.man[i].club;
    int32_t extra = f_extra(i);
    f_move(i, W.me, fee);
    f_contract(i, wage, years);
    f_pay(K_FEES_OUT, extra);
    f_tell(N_BOUGHT, i, from, 0, fee, false);
}
static int f_borrow(int i)
{
    const struct man *m = &W.man[i];
    int why = f_may_buy(i), n = 0;
    if (why || m->club == FREE)
        return why ? why : D_NO;
    for (int k = 0; k < f_nsquad[W.me]; k++)
        n += W.man[f_squad[W.me][k]].lender != FREE;
    if (n >= 4)
        return D_FULL;
    if (!(m->flags & T_LOANS) && (f_grade(m->club, i) < 55 || f_age(m) > 27)) {
        f_snub(i, 8);
        return D_NO;
    }
    if (f_good(m) - W.club[W.me].rep > 8)
        return D_SMALL;
    int from = m->club, wage = m->wage, until = m->until, flags = m->flags;
    f_move(i, W.me, 0);
    W.man[i].lender = (uint8_t)from, W.man[i].back = (uint8_t)MIN(W.slot + 26, SLOTS - 2), W.man[i].wage = (uint16_t)wage, W.man[i].until = (uint8_t)until, W.man[i].flags = (uint8_t)(flags | T_SEEN);
    f_tell(N_LOANED, i, from, 0, 0, false);
    return D_YES;
}
static void f_go_back(int i)            /* a loan is over */
{
    struct man *m = &W.man[i];
    int to = m->lender, was = m->club, until = m->until;
    if (was == W.me || to == W.me)
        f_tell(N_LOAN_BACK, i, was == W.me ? to : was, was == W.me, 0, false);
    f_move(i, to, 0);
    m->until = (uint8_t)until;
}
static void f_let_go(int i)             /* his contract is paid up */
{
    struct man *m = &W.man[i];
    int32_t pay = (int32_t)m->wage * MAX(m->until + 90 - W.year, 0) * 20;
    if (m->lender != FREE) {
        f_go_back(i);
        return;
    }
    f_pay(K_OTHER_OUT, pay);
    f_tell(N_LEFT, i, W.me, 1, pay, false);
    f_move(i, FREE, 0);
}
static void f_bid_for(int i, int by, int32_t fee)
{
    for (int k = 0; k < 8; k++)
        if (W.asks[k].man == i)
            return;
    for (int k = 0; k < 8; k++)
        if (W.asks[k].man >= MEN) {
            W.asks[k] = (struct ask){ (uint16_t)i, (uint8_t)by, 0, fee };
            f_tell(N_BID, i, by, k, fee, true);
            return;
        }
}
static struct ask *f_ask_of(int man)
{
    for (int k = 0; k < 8; k++)
        if (W.asks[k].man == man)
            return &W.asks[k];
    return 0;
}
static int f_answer(struct ask *a, int say, int32_t want)      /* 0 no, 1 yes, 2 want so much; D_YES: he is sold, D_MORE: a.fee is new, D_NO: it is off */
{
    int i = a->man, by = a->club;
    int32_t fee = a->fee;
    struct man *m = &W.man[i];
    if (say == 2) {
        int32_t most = f_value(m) / 100 * (118 + (m->pos * 7 + by * 13 + i) % 60);
        if (want <= most || want <= fee) {
            a->fee = fee = want, say = 1;
        } else if (++a->tries < 3 && want < most * 2) {
            a->fee = MAX(fee, f_round(fee + (most - fee) / 2));
            return D_MORE;
        } else {
            a->man = MEN;
            return D_NO;
        }
    }
    a->man = MEN;
    if (!say || m->club != W.me) {
        if (W.club[by].rep > W.club[W.me].rep + 5 && f_age(m) > 21 && pc(35))
            m->mood = (uint8_t)MAX(m->mood - 25, 5);    /* he would have liked to go */
        return D_NO;
    }
    f_move(i, by, fee);
    f_contract(i, f_wage(f_good(m), f_age(m)), 3);
    f_tell(N_SOLD, i, by, 0, fee, false);
    if (fee >= 1000000)
        x_medal(15);
    return D_YES;
}

/* ---- the others buy and sell ---- */
static bool f_can_lose(int c, int i)    /* the club can spare him: enough are left, and of his kind */
{
    int same = 0, line = f_line(f_main(&W.man[i]));
    static const uint8_t least[4] = { 2, 5, 5, 3 };
    for (int k = 0; k < f_nsquad[c]; k++)
        same += f_line(f_main(&W.man[f_squad[c][k]])) == line;
    return f_nsquad[c] > 18 && same > least[line];
}
static void f_trade(void)
{
    int c = pc(88) ? (int)rnd(BRITISH) : BRITISH + (int)rnd(CLUBS - BRITISH);
    const struct club *k = &W.club[c];
    uint16_t p[16];
    if (c == W.me || k->money < 5000 || f_nsquad[c] >= 34 || !f_best_team(c, k->shape, p, false))
        return;
    int worst = -1, wv = 999;           /* the place that needs somebody */
    for (int i = 0; i < 11; i++) {
        int role = f_shape[k->shape].at[i].role, v = f_at(&W.man[p[i]], role) + (int)rnd(7);
        if (v < wv)
            wv = v, worst = role;
    }
    int best = -1, bv = -999;
    for (int t = 0; t < 260; t++) {
        int i = (int)rnd(MEN);
        const struct man *m = &W.man[i];
        if (!m->last || m->club == c || !(m->pos >> worst & 1) || m->lender != FREE || (m->flags & T_KEEP) || (m->joined == W.year && m->club != FREE))
            continue;
        int g = f_good(m), from = m->club == FREE ? 0 : W.club[m->club].rep;
        bool abroad = c >= BRITISH || (m->club < CLUBS && m->club >= BRITISH);
        if (g < wv + 1 || g > k->rep + 7 || from > k->rep + (m->flags & T_LISTED ? 9 : 2) || (abroad && !pc(12)))
            continue;
        if (m->club != FREE && m->club != W.me && !f_can_lose(m->club, i))
            continue;
        int32_t v = m->club == W.me ? f_value(m) : f_price(i);
        if (v > k->money)
            continue;
        int score = g * 3 + (m->could - g) - MAX(f_age(m) - 27, 0) * 3 + (m->flags & T_LISTED ? 8 : 0);
        if (score > bv)
            bv = score, best = i;
    }
    if (best < 0)
        return;
    struct man *m = &W.man[best];
    int from = m->club;
    if (from == W.me && from != FREE) {
        if ((m->flags & T_LISTED) || pc(30))
            f_bid_for(best, c, f_round(f_value(m) / 100 * (int32_t)(m->flags & T_LISTED ? 65 + rnd(35) : 88 + rnd(30))));
        return;
    }
    int32_t fee = f_price(best);
    f_move(best, c, fee);
    f_contract(best, f_wage(f_good(m), f_age(m)), 2 + (int)rnd(3));
    int div = W.me != FREE ? W.club[W.me].div : -1;
    if (fee >= 2500000 || (fee >= 1000000 && f_scot(k->div) == f_scot(div)) || k->div == div || (from < CLUBS && W.club[from].div == div))
        f_tell(N_WORLD_BUY, best, c, from, fee, false);
}
static void f_list_some(int c)          /* those a club would be glad to lose */
{
    for (int k = 0; k < f_nsquad[c]; k++) {
        int i = f_squad[c][k];
        struct man *m = &W.man[i];
        int g = f_grade(c, i);
        bool out = f_nsquad[c] > 22 && ((g > 70 && f_age(m) > 22 && f_good(m) < W.club[c].rep - 5) || (g > 45 && f_age(m) > 31));
        m->flags = (uint8_t)((m->flags & ~(T_LISTED | T_LOANS)) | (out ? T_LISTED : 0) | (g > 55 && f_age(m) < 23 ? T_LOANS : 0));
    }
}

/* ---- managers ---- */
static int f_new_boss(int rep)
{
    for (int i = 0; i < BOSSES; i++)
        if (!W.boss[i].last) {
            int n = pc(35) ? 1 : pc(80) ? 0 : 2 + (int)rnd(2);
            W.boss[i] = (struct boss){ (uint16_t)f_16(fd_first[n].at + 2 * rnd((unsigned)fd_first[n].n)), (uint16_t)f_16(fd_last[n].at + 2 * rnd((unsigned)fd_last[n].n)), FREE, (uint8_t)lim(rep, 10, 95),
                                       (uint8_t)(38 + rnd(20)), 1 };
            return i;
        }
    int old = 0;                        /* the oldest without a club makes room */
    for (int i = 0; i < BOSSES; i++)
        if (W.boss[i].club == FREE && (W.boss[old].club != FREE || W.boss[i].age > W.boss[old].age))
            old = i;
    memset(&W.boss[old], 0, sizeof W.boss[old]);
    return W.boss[old].club == FREE ? old : f_new_boss(rep);
}
static void f_appoint(int c)            /* somebody other than the user */
{
    int best = -1;
    for (int i = 0; i < BOSSES; i++) {
        const struct boss *b = &W.boss[i];
        if (b->last && b->club == FREE && b->rep >= W.club[c].rep - 9 && b->rep <= W.club[c].rep + 14 && (best < 0 || pc(35)))
            best = i;
    }
    if (best < 0)
        best = f_new_boss(W.club[c].rep);
    W.boss[best].club = (uint8_t)c, W.club[c].boss = (uint8_t)best;
    W.club[c].shape = (uint8_t)(pc(55) ? 0 : rnd(SHAPES)), W.club[c].style = (uint8_t)rnd(STYLES), W.club[c].mood = (uint8_t)MAX(W.club[c].mood, 50);
    if (W.me == FREE || W.club[c].div == W.club[W.me].div || W.club[c].rep > 74)
        f_tell(N_HIRED, best, c, 0, 0, false);
}
static void f_vacancy(int c)
{
    for (int k = 0; k < 12; k++)
        if (W.jobs[k] == FREE) {
            W.jobs[k] = (uint8_t)c, W.applied[k] = 0, W.vacant[k] = 0;
            return;
        }
    f_appoint(c);
}
static void f_sack(int c)
{
    int b = W.club[c].boss;
    if (b < BOSSES) {
        if (W.me == FREE || W.club[c].div == W.club[W.me].div || W.club[c].rep > 74)
            f_tell(N_SACKED, b, c, f_place(c), 0, false);
        W.boss[b].club = FREE, W.boss[b].rep = (uint8_t)MAX(W.boss[b].rep - 4, 10);
    }
    W.club[c].boss = FREE;
    f_vacancy(c);
}
static void f_staff_fresh(void);
static int f_target_of(int c)           /* what a board may hope for: its place by reputation */
{
    int n = 1;
    for (int k = 0; k < BRITISH; k++)
        n += k != c && W.club[k].div == W.club[c].div && W.club[k].rep > W.club[c].rep;
    return n;
}
static void f_take_over(int c)          /* the user becomes the manager of club c */
{
    int old = W.me;
    if (old != FREE && old != c) {
        W.me = FREE;
        W.club[old].boss = FREE;
        f_vacancy(old);
    }
    if (W.club[c].boss < BOSSES)
        W.boss[W.club[c].boss].club = FREE;
    W.club[c].boss = FREE;
    for (int k = 0; k < 12; k++)
        if (W.jobs[k] == c)
            W.jobs[k] = FREE;
    W.me = (uint8_t)c, W.stage = 1;
    if (old != c)
        x_new_club();
    struct club *k = &W.club[c];
    int rep = k->rep;
    W.board = 60, W.warned = 0, W.weeks = 0, W.debt = 0, W.offer = FREE;
    W.team = (struct team){ .shape = k->shape, .style = 0, .bold = 1, .hard = 1 };
    static const uint8_t part[4] = { 32, 28, 20, 20 };
    for (int i = 0; i < 4; i++)
        W.stands[i] = (struct stand){ (uint16_t)(k->holds * part[i] / 100), (uint8_t)(rep >= 58 || i == 0), (uint8_t)(rep >= 50 || i == 0) };
    W.stands[0].holds = (uint16_t)(k->holds - W.stands[1].holds - W.stands[2].holds - W.stands[3].holds);
    for (int i = 0; i < WORKS_; i++)
        W.level[i] = (uint8_t)lim(rep / 17 - 1 + (int)rnd(2), 0, 5), W.building[i] = 0;
    W.level[B_PITCH] = (uint8_t)lim(rep / 20, 1, 4);
    W.ticket = (uint8_t)(5 + rep / 8);
    memset(W.book, 0, sizeof W.book), memset(W.graph, 0, sizeof W.graph), W.ngraph = 0;
    W.spent = W.got = 0;
    k->money = f_round(f_worth(rep) * 90 + 60000), W.fund = f_round(k->money / 100 * 65);
    k->target = (uint8_t)f_target_of(c);
    W.sponsor = (uint8_t)rnd(12);
    W.training = TR_ALL, W.effort = 1, W.auto_subs = 0;
    for (int i = 0; i < 8; i++)
        W.asks[i].man = MEN;
    for (int i = 0; i < 6; i++)
        W.scouted[i] = MEN;
    W.find_left = 0;
    for (int j = 0; j < JOBS; j++) {
        W.staff[j] = (struct helper){ (uint16_t)f_16(fd_first[f_scot(k->div)].at + 2 * rnd((unsigned)fd_first[f_scot(k->div)].n)), (uint16_t)f_16(fd_last[f_scot(k->div)].at + 2 * rnd((unsigned)fd_last[f_scot(k->div)].n)), 0,
                                      (uint8_t)lim(rep / 6 + bell(3), 3, 19), (uint8_t)(35 + rnd(25)) };
        W.staff[j].wage = (uint16_t)(W.staff[j].good * W.staff[j].good * 4 + 120);
    }
    if (rep < 50)
        W.staff[J_SCOUT2].good = 0;
    f_staff_fresh();
    for (int i = 0; i < f_nsquad[c]; i++)
        W.man[f_squad[c][i]].flags |= T_SEEN;
    f_team_auto();
}
static void f_staff_fresh(void)         /* who is looking for work */
{
    int rep = W.me == FREE ? 50 : W.club[W.me].rep;
    for (int i = 0; i < 14; i++) {
        int n = pc(50);
        struct helper *h = &W.wanted[i];
        *h = (struct helper){ (uint16_t)f_16(fd_first[n].at + 2 * rnd((unsigned)fd_first[n].n)), (uint16_t)f_16(fd_last[n].at + 2 * rnd((unsigned)fd_last[n].n)), 0, (uint8_t)lim(rep / 6 + 1 + bell(6), 2, 20), (uint8_t)(32 + rnd(28)) };
        h->wage = (uint16_t)(h->good * h->good * 4 + 130);
    }
}
static bool f_hire(int from, int job)
{
    struct helper *h = &W.wanted[from];
    if (!h->good)
        return false;
    if (W.staff[job].good)
        f_pay(K_STAFF, W.staff[job].wage * 8);          /* the old one is paid off */
    W.staff[job] = *h, h->good = 0;
    return true;
}
static int f_apply(int k)               /* for W.jobs[k]: decided in a few days */
{
    if (W.jobs[k] == FREE || W.applied[k])
        return 0;
    W.applied[k] = 1;
    return 1;
}

/* ---- the ground ---- */
static int32_t f_cost_of(int what)      /* of the next step */
{
    if (what < 4)                       /* a thousand more, all with a seat and a roof if the stand has them */
        return 280000 + W.stands[what].seats * 170000 + W.stands[what].roof * 90000;
    static const int32_t t[WORKS_ - 4] = { 40000, 90000, 75000, 35000, 60000 };
    return t[what - 4] * (W.level[what] + 1) * (W.level[what] + 1);
}
static int32_t f_cost_better(int s) { return W.stands[s].seats && W.stands[s].roof ? 0 : (int32_t)W.stands[s].holds * (W.stands[s].seats ? 6000 : 12000) / 10 * 4; }   /* seats, then a roof */
static bool f_build(int what, bool better)
{
    better = better && what < 4;
    int32_t cost = better ? f_cost_better(what) : f_cost_of(what);
    if (W.me == FREE || W.building[what] || !cost || cost > W.club[W.me].money || (what >= 4 && W.level[what] >= 5) || (what < 4 && W.stands[what].holds >= 250 && !better))
        return false;
    f_pay(K_GROUND, cost);
    W.building[what] = (uint8_t)((what < 4 ? 24 : 12) | (better ? 128 : 0));
    return true;
}
static void f_builders(void)
{
    for (int i = 0; i < WORKS_; i++) {
        int left = W.building[i] & 127, better = W.building[i] & 128;
        if (!left)
            continue;
        W.building[i] = (uint8_t)(--left ? left | better : 0);
        if (left)
            continue;
        if (i >= 4)
            W.level[i]++;
        else if (!better)
            W.stands[i].holds = (uint16_t)(W.stands[i].holds + 10);
        else if (!W.stands[i].seats)
            W.stands[i].seats = 1;
        else
            W.stands[i].roof = 1;
        int sum = 0;
        for (int s = 0; s < 4; s++)
            sum += W.stands[s].holds;
        W.club[W.me].holds = (uint16_t)sum;
        f_tell(N_BUILT, i, W.me, better ? 1 : 0, 0, false);
    }
}

/* ---- the week ---- */
static int32_t f_tv(int div)            /* a season's television money */
{
    static const int32_t t[10] = { 5200000, 750000, 420000, 300000, 60000, 650000, 150000, 60000, 45000, 0 };
    return t[div];
}
static int32_t f_sponsor_money(int c) { return (int32_t)W.club[c].fans * 45 + f_worth(W.club[c].rep) * 6 + 15000; }      /* a season */
static int32_t f_wage_bill(int c)
{
    int32_t n = 0;
    for (int i = 0; i < f_nsquad[c]; i++)
        n += W.man[f_squad[c][i]].wage;
    return n;
}
static void f_week_money(void)
{
    for (int c = 0; c < CLUBS; c++)     /* the others' books are simple */
        if (c != W.me && W.club[c].money < f_worth(W.club[c].rep) * 500)
            W.club[c].money += f_worth(W.club[c].rep) * 100 / 32;
    if (W.me == FREE)
        return;
    struct club *k = &W.club[W.me];
    f_pay(K_WAGES, f_wage_bill(W.me));
    int32_t s = 0;
    for (int j = 0; j < JOBS; j++)
        s += W.staff[j].good ? W.staff[j].wage : 0;
    f_pay(K_STAFF, s);
    f_pay(K_GROUND, k->holds * 6 + W.level[B_TRAIN] * 250 + W.level[B_YOUTH] * 220 + W.level[B_PITCH] * 120);
    f_pay(K_OTHER_OUT, 200 + f_worth(k->rep) / 8 + k->fans / 2);
    f_pay(K_TV, f_tv(k->div) / 46);
    f_pay(K_SPONSOR, f_sponsor_money(W.me) / 46);
    f_pay(K_SHOP, (int32_t)k->fans * (2 + W.level[B_SHOP] * 2) * (50 + k->mood) / 100 + 40);
    if (W.level[B_BOXES])
        f_pay(K_OTHER_IN, W.level[B_BOXES] * (400 + k->rep * 14));
    if (W.debt) {
        f_pay(K_LOAN, W.debt / 520 + 1);
        int32_t back = MIN(W.debt, W.debt / 60 + 500);
        f_pay(K_LOAN, back), W.debt -= back;
    }
    if (k->money < 0)
        f_pay(K_LOAN, -k->money / 400);
    if (W.ngraph == 60)
        memmove(W.graph, W.graph + 1, sizeof W.graph - sizeof *W.graph), W.ngraph--;
    W.graph[W.ngraph++] = (uint16_t)lim(k->money / 1000 + 10000, 0, 65535);     /* thousands, and ten million */
}
static void f_match_money(int game)     /* a game of the user's club */
{
    const struct game *g = &W.game[game];
    struct club *k = &W.club[W.me];
    int32_t take = (int32_t)g->gate * 10 * W.ticket;
    if (g->flags & G_NEUTRAL)
        f_pay(K_GATE, take / 100 * 38);
    else if (g->home == W.me)
        f_pay(K_GATE, g->comp == C_LEAGUE ? take / 100 * (100 - W.tickets_sold) : g->comp == C_LC || g->comp == C_FA || g->comp == C_SC ? take / 100 * 55 : take);
    else
        f_pay(K_FINES, 300 + k->rep * 12);
    if (g->home != W.me && (g->comp == C_FA || g->comp == C_SC || g->comp == C_LC) && !(g->flags & G_NEUTRAL))
        f_pay(K_GATE, (int32_t)g->gate * 10 * (5 + W.club[g->home].rep / 8) / 100 * 40);
    int won = f_winner(g) == W.me || (g->home == W.me ? g->h > g->a : g->a > g->h);
    if (won && g->comp != C_FRIEND)
        f_pay(K_BONUS, f_wage_bill(W.me) / 12);
    if (g->comp >= C_EC && g->comp <= C_CWC)
        f_pay(K_PRIZE, g->comp == C_EC ? (won ? 420000 : 180000) : won ? 90000 : 50000);
}
static void f_grow(void)                /* a week's training, and a week older */
{
    static const uint8_t what[TRAININGS][SKILLS] = { { 6, 6, 6, 6, 6, 6, 5, 6 }, { 4, 3, 3, 2, 2, 2, 11, 16 }, { 3, 2, 7, 6, 9, 13, 5, 3 }, { 9, 14, 10, 4, 2, 1, 5, 4 }, { 4, 5, 2, 14, 11, 4, 3, 4 }, { 4, 3, 11, 10, 5, 10, 1, 1 },
                                                     { 1, 1, 1, 1, 1, 1, 1, 1 } };
    for (int i = 0; i < MEN; i++) {
        struct man *m = &W.man[i];
        if (!m->last)
            continue;
        bool mine = m->club == W.me && W.me != FREE;
        int age = f_age(m) - (m->pos == 1 ? 4 : 0), good = f_good(m), gap = m->could - good, role = f_main(m), up = 0, down = 0;
        if (age < 28 && gap > 0)
            up = 25 + gap * (m->apps + m->subs > W.slot / 6 ? 12 : 8);
        if (age > 30)
            down = (age - 30) * (age - 30) * 12 + 45;
        if (mine) {
            int help = 70 + W.staff[J_COACH].good * 3 + W.level[B_TRAIN] * 5 + (W.effort - 1) * 18 - (W.training == TR_REST ? 60 : 0);
            up = up * help / 100, down = down * 100 / MAX(help, 40);
            if (age < 21)
                up = up * (85 + W.staff[J_YOUTH].good * 2 + W.level[B_YOUTH] * 4) / 100;
            if (up < 6 && gap > -3 && age < 31)
                up = 6;                 /* a good trainer finds a little more */
        }
        if (m->hurt)
            up = 0;
        if ((int)rnd(1000) < up) {
            int w[SKILLS], sum = 0, k = 0;
            for (int s = 0; s < SKILLS; s++)
                sum += w[s] = m->sk[s] >= 99 || (s == KEEP) != (role == R_GK) ? 0 : f_weight[role][s] * (mine ? what[W.training][s] : 6) + (mine && m->train == s + 1 ? 120 : 0);
            int r = (int)rnd((unsigned)MAX(sum, 1));
            while (k < SKILLS - 1 && (r -= w[k]) >= 0)
                k++;
            if (sum && m->sk[k] < 99) {
                m->sk[k]++;
                if (role == R_GK && m->sk[KEEP] < 99)
                    m->sk[KEEP] = (uint8_t)(m->sk[KEEP] + (rnd(4) == 0));
            }
        }
        if ((int)rnd(1000) < down) {
            static const uint8_t goes[8] = { PACE, STAM, PACE, SKIL, TACK, HEAD, SHOT, STAM };
            int k = role == R_GK ? KEEP : goes[rnd(8)];
            m->sk[k] = (uint8_t)MAX(m->sk[k] - 1 - (k == PACE), 3);
        }
    }
}
static void f_heal(void)                /* half a week goes by */
{
    for (int i = 0; i < MEN; i++) {
        struct man *m = &W.man[i];
        if (!m->last)
            continue;
        bool mine = m->club == W.me && W.me != FREE;
        int age = f_age(m), rest = 15 + m->sk[STAM] / 9 - MAX(age - 30, 0) / 2;
        if (mine)
            rest += W.staff[J_PHYSIO].good / 4 + (W.training == TR_REST ? 8 : W.training == TR_FIT ? 2 : 0) - (W.effort - 1) * 4;
        if (m->hurt) {
            m->fit = (uint8_t)MAX(m->fit - 1, 45);
            if (!--m->hurt && mine)
                f_tell(N_FIT, i, W.me, 0, 0, false);
        } else {
            m->fit = (uint8_t)MIN(m->fit + rest, 100);
        }
        if (mine && !m->hurt && (int)rnd(10000) < 14 + W.effort * 14 + m->glass / 4) {
            m->hurt = (uint8_t)(1 + rnd(8)), m->wound = (uint8_t)rnd(12);
            f_tell(N_HURT, i, W.me, 1, m->hurt, false);
        }
        if (m->back && W.slot >= m->back && m->lender != FREE)
            f_go_back(i);
        if (rnd(4) == 0 && m->mood != 55 && !(m->flags & T_UNHAPPY))
            m->mood = (uint8_t)(m->mood + (m->mood < 55 ? 1 : -1));
        if (rnd(9) == 0 && m->form != 50)
            m->form = (uint8_t)(m->form + (m->form < 50 ? 1 : -1));
    }
}
static void f_moods(void)               /* the user's players, each week */
{
    int games = 0;
    for (int i = 0; i < W.ngames; i++)
        games += (W.game[i].flags & G_DONE) && (W.game[i].home == W.me || W.game[i].away == W.me) && W.game[i].comp != C_FRIEND;
    for (int k = 0; k < f_nsquad[W.me]; k++) {
        int i = f_squad[W.me][k], g = f_grade(W.me, i);
        struct man *m = &W.man[i];
        if (g < 35 && games > 6 && !m->hurt && (m->apps + m->subs) * 100 < games * 45 && f_age(m) > 20)
            m->mood = (uint8_t)MAX(m->mood - 2, 5);     /* he thinks he should be playing */
        if (m->until + 90 <= W.year + 1 && W.slot > SAT(20) && g < 45)
            m->mood = (uint8_t)MAX(m->mood - 1, 5);
        if (m->mood < 22 && !(m->flags & T_UNHAPPY)) {
            m->flags |= T_UNHAPPY;
            f_tell(N_UNHAPPY, i, W.me, (m->apps + m->subs) * 100 < games * 45, 0, false);
        } else if (m->mood > 45 && (m->flags & T_UNHAPPY)) {
            m->flags &= (uint8_t)~T_UNHAPPY;
        }
    }
}
static void f_scouts(void)
{
    for (int i = 0; i < 6; i++)
        if (W.scouted[i] < MEN && W.scout_left[i] && !--W.scout_left[i]) {
            W.man[W.scouted[i]].flags |= T_SEEN;
            f_tell(N_SCOUTED, W.scouted[i], W.man[W.scouted[i]].club, 0, 0, false);
            W.scouted[i] = MEN;
        }
    if (!W.find_left || --W.find_left)
        return;
    int found = 0, rep = W.club[W.me].rep;
    for (int n = 0; n < 2 + W.staff[J_SCOUT].good / 4; n++) {   /* the better he is the better he finds */
        int best = -1, bv = -1;
        for (int t = 0; t < 250 + W.staff[J_SCOUT].good * 60; t++) {
            int i = (int)rnd(MEN);
            const struct man *m = &W.man[i];
            if (!m->last || m->club == W.me || !(m->pos >> W.find_role & 1) || (m->flags & T_WATCH) || m->lender != FREE || (m->club != FREE && f_price(i) > W.find_most))
                continue;
            int g = f_good(m), from = m->club == FREE ? 0 : W.club[m->club].rep;
            if (g - rep > 9 && from > rep + 6 && !(m->flags & T_LISTED))
                continue;
            int v = g * 3 + (m->could - g) * W.staff[J_SCOUT].good / 14 - MAX(f_age(m) - 29, 0) * 5;
            if (v > bv)
                bv = v, best = i;
        }
        if (best >= 0)
            W.man[best].flags |= T_WATCH | T_SEEN, found++;
    }
    f_tell(N_SCOUTED, MEN, W.find_role, found, W.find_most, false);
}
static bool f_known(int i)              /* the user knows how good he is */
{
    const struct man *m = &W.man[i];
    return (m->flags & T_SEEN) || (m->club == W.me && W.me != FREE) || m->caps >= 25;
}
static void f_board(void)               /* what they think upstairs, each week */
{
    struct club *k = &W.club[W.me];
    int p = f_place(W.me), played = f_played(&k->t), size = f_size[k->div];
    if (played >= 5) {
        int by = (k->target - p) * 20 / size;   /* above or below what they hoped for */
        W.board = (uint8_t)lim(W.board + lim(by > 0 ? (by + 2) / 3 : (by - 1) / 3, -3, 2) + (W.board < 55 && by >= 0), 0, 100);
    }
    if (k->money < -f_worth(k->rep) * 15)
        W.board = (uint8_t)MAX(W.board - 2, 0);
    if (k->money < 0 && W.slot % 8 == 0)
        f_tell(N_DEBT, 0, W.me, 0, k->money, false);
    if (W.board < 24 && !W.warned && W.weeks > 6)
        W.warned = 1, f_tell(N_BOARD_BAD, 0, W.me, p, 0, false);
    else if (W.board > 45)
        W.warned = 0;
    if (W.board < 9 && W.weeks > 11 && W.warned) {
        f_tell(N_YOU_SACKED, 0, W.me, p, 0, false);
        int c = W.me;
        W.me = FREE, W.stage = 2, W.rep = (uint8_t)MAX(W.rep - 5, 20);
        f_vacancy(c);
        x_new_club();
    }
}
static void f_jobs(void)                /* who is sacked, who gets what */
{
    if (W.slot > SAT(7) && W.slot < SAT(38))
        for (int t = 0; t < 14; t++) {
            int c = (int)rnd(BRITISH);
            if (c == W.me || W.club[c].boss == FREE)
                continue;
            int by = (f_place(c) - W.club[c].target) * 20 / f_size[W.club[c].div];
            if (by > 5 && pc(by - 2))
                f_sack(c);
        }
    for (int k = 0; k < 12; k++) {
        int c = W.jobs[k];
        if (c == FREE)
            continue;
        W.vacant[k]++;
        if (W.applied[k] == 1 && W.vacant[k] > 1) {
            int chance = 45 + (W.rep - W.club[c].rep) * 9;
            if (W.me == FREE)
                chance += W.weeks > 200 ? 0 : 12;
            if (pc(lim(chance, 0, 92))) {
                W.offer = (uint8_t)c, W.offer_until = (uint8_t)(W.slot + 4), W.applied[k] = 3;
                f_tell(N_OFFER, 0, c, 0, 0, true);
            } else {
                W.applied[k] = 2;
                f_tell(N_NO_JOB, 0, c, 0, 0, false);
            }
            continue;
        }
        if (W.applied[k] == 0 && W.offer == FREE && W.club[c].rep <= W.rep + 2 && (W.me == FREE ? pc(22) : W.club[c].rep > W.club[W.me].rep + 1 && W.rep > W.club[W.me].rep + 2 && pc(9))) {
            W.offer = (uint8_t)c, W.offer_until = (uint8_t)(W.slot + 4), W.applied[k] = 3;
            f_tell(N_OFFER, 0, c, 1, 0, true);
        }
        if (W.vacant[k] > 5 && W.offer != c) {
            W.jobs[k] = FREE;
            f_appoint(c);
        }
    }
    if (W.offer != FREE && W.slot >= W.offer_until)
        W.offer = FREE;
    if (W.me == FREE && W.slot % 6 == 0) {      /* somebody always needs a manager, somewhere */
        int c = f_scot(rnd(9)) ? 134 + (int)rnd(20) : 68 + (int)rnd(46), free = 0;
        for (int k = 0; k < 12; k++)
            free += W.jobs[k] != FREE;
        if (free < 3 && W.club[c].boss != FREE)
            f_sack(c);
    }
}
static void f_months(void)              /* the manager of the month: whoever has done best in the last six */
{
    for (int d = 0; d < DIVS; d++) {
        if (W.me == FREE ? d != E1 && d != S1 : d != W.club[W.me].div)
            continue;
        int best = -1, bv = -1;
        for (int c = 0; c < BRITISH; c++) {
            if (W.club[c].div != d)
                continue;
            int v = 0;
            for (int i = 0; i < 6; i++)
                v += W.club[c].form[i] == 3 ? 30 : W.club[c].form[i] == 2 ? 10 : 0;
            v += 12 - W.club[c].rep / 10;
            if (v > bv)
                bv = v, best = c;
        }
        if (best < 0)
            continue;
        f_tell(N_MONTH, W.club[best].boss, best, (W.slot / 2 + 7 - 1) % 12, 0, false);
        if (best == W.me)
            W.rep = (uint8_t)MIN(W.rep + 1, 99), W.board = (uint8_t)MIN(W.board + 5, 100);
    }
}

/* ---- cups won and lost ---- */
static void f_cup_won(int comp, int c)
{
    static const int32_t prize[COMPS] = { 0, 900000, 500000, 60000, 350000, 250000, 30000, 4000000, 1500000, 1200000, 0, 0 };
    W.club[c].cups++;
    if (W.nchamps < 40)
        W.champs[W.nchamps].cup[comp] = (uint8_t)c;
    if (c == W.me) {
        f_pay(K_PRIZE, prize[comp]);
        W.cups_won++, W.rep = (uint8_t)MIN(W.rep + (comp == C_SHIELD || comp == C_CHALL ? 2 : 4), 99), W.board = (uint8_t)MIN(W.board + 25, 100), W.club[c].mood = (uint8_t)MIN(W.club[c].mood + 20, 100);
        f_tell(N_CUP_WON, comp, c, 0, prize[comp], false);
    } else {
        f_tell(N_CUP_WINNER, comp, c, 0, 0, false);
    }
}
static void f_cup_out(int comp, int round, int c, int by)
{
    static const int32_t round_money[COMPS] = { 0, 12000, 9000, 3000, 14000, 9000, 2500, 0, 0, 0, 0, 0 };
    if (by == W.me && W.me != FREE)
        f_pay(K_PRIZE, round_money[comp] * (round + 1) * (round + 1) / 2);
    if (c != W.me || W.me == FREE)
        return;
    int gap = by == FREE ? 0 : W.club[c].rep - W.club[by].rep;
    if (gap > 8)
        W.board = (uint8_t)MAX(W.board - gap / 3, 0);
    f_tell(N_CUP_OUT, comp, by, round, 0, false);
}

/* ---- the summer ---- */
static uint8_t f_final[DIVS][24];       /* how each table ended */
static void f_go_to(int c, int div)
{
    struct club *k = &W.club[c];
    int up = div < k->div ? 1 : -1;
    if (k->div == div)
        return;
    k->div = (uint8_t)div;
    k->rep = (uint8_t)lim(k->rep + up * 3, 25, 92);
    k->fans = (uint16_t)(k->fans * (up > 0 ? 122 : 84) / 100);
    if (c == W.me)
        f_tell(up > 0 ? N_UP : N_DOWN, 0, c, div, 0, false), W.rep = (uint8_t)lim(W.rep + up * 4, 20, 99), W.board = (uint8_t)lim(W.board + up * 22, 5, 100), k->mood = (uint8_t)lim(k->mood + up * 20, 10, 100);
}
static void f_season_over(void)
{
    struct champs *h = &W.champs[MIN(W.nchamps, 39)];
    h->year = W.year;
    for (int d = 0; d < DIVS; d++) {
        int n = f_table(d, f_final[d]), best = -1, bv = 0;
        for (int i = 0; i < n; i++) {
            struct club *k = &W.club[f_final[d][i]];
            k->was = (uint8_t)(i + 1), k->was_div = (uint8_t)d;
            int by = k->target - (i + 1);       /* better or worse than was thought */
            k->rep = (uint8_t)lim(k->rep + (by > n / 5 ? 1 + (by > n / 2) : by < -n / 5 ? -1 - (by < -n / 2) : 0), 25, 93);
            for (int j = 0; j < f_nsquad[f_final[d][i]]; j++) {
                int m = f_squad[f_final[d][i]][j], v = f_avg(&W.man[m]) * 10 + W.man[m].best * 4 + W.man[m].lgoals * 2;
                if (W.man[m].apps > 22 && v > bv)
                    bv = v, best = m;
            }
        }
        h->league[d] = f_final[d][0], W.club[f_final[d][0]].titles++;
        if (W.me == FREE ? d == E1 || d == S1 : d == W.club[W.me].div || d == E1 || d == S1) {
            f_tell(N_CHAMPIONS, 0, f_final[d][0], d, 0, false);
            if (best >= 0)
                f_tell(N_POTY, best, W.man[best].club, d, bv, false);
        }
    }
    static const int32_t prize[DIVS] = { 1000000, 250000, 120000, 70000, 20000, 420000, 90000, 45000, 35000 };
    if (W.me != FREE) {
        struct club *k = &W.club[W.me];
        int p = k->was, d = k->div, n = f_size[d];
        f_pay(K_PRIZE, prize[d] / n * (n + 1 - p));
        if (p == 1)
            W.titles_won++, W.rep = (uint8_t)MIN(W.rep + 5, 99), W.board = (uint8_t)MIN(W.board + 25, 100);
        int by = (k->target - p) * 20 / n;
        W.board = (uint8_t)lim(W.board + lim(by * 2, -25, 20), 3, 100), W.rep = (uint8_t)lim(W.rep + lim(by / 2, -4, 4), 20, 99);
        if (W.npast == 40)
            memmove(W.past, W.past + 1, sizeof W.past - sizeof *W.past), W.npast--;
        uint16_t cups = 0;
        for (int c = 0; c < COMPS; c++)
            cups |= (uint16_t)((c && h->cup[c] == W.me && h->cup[c] != FREE) << c);
        W.past[W.npast++] = (struct past){ W.year, W.me, (uint8_t)d, (uint8_t)p, (uint8_t)n, (uint8_t)(k->t.w[0] + k->t.w[1]), (uint8_t)(k->t.d[0] + k->t.d[1]), (uint8_t)(k->t.l[0] + k->t.l[1]), cups, { 0, 0 } };
        if (p != 1)
            f_tell(N_STAYED, 0, W.me, p, d, false);
    }
    int was_div = W.me != FREE ? W.club[W.me].div : FREE, was_place = W.me != FREE ? W.club[W.me].was : 0;
    /* who plays abroad next year */
    memset(W.neuro, 0, sizeof W.neuro);
    uint8_t *t = f_final[E1], *u = f_final[S1];
#define SEND(k, c) do { int c_ = (c); if (c_ < BRITISH && !f_in_europe(c_) && W.neuro[k] < 16) { W.euro[k][W.neuro[k]++] = (uint8_t)c_; if (c_ == W.me) f_tell(N_EUROPE, 0, c_, C_EC + (k), 0, false); } } while (0)
    SEND(0, t[0]); SEND(0, u[0]);
    SEND(2, h->cup[C_FA] == t[0] ? t[1] : h->cup[C_FA]); SEND(2, h->cup[C_SC] == u[0] ? u[1] : h->cup[C_SC]);
    SEND(1, h->cup[C_LC]); SEND(1, h->cup[C_SLC]);
    for (int i = 1; i < 20 && W.neuro[1] < 5; i++)
        SEND(1, t[i]);
    for (int i = 1; i < 10 && W.neuro[1] < 7; i++)
        SEND(1, u[i]);
#undef SEND
    /* up and down */
    const uint8_t *won = &W.in[C_PLAY][96];
    static const uint8_t down[4] = { 3, 3, 4, 1 }, straight[4] = { 2, 2, 3, 1 };        /* from each; from the one below, without a play-off */
    for (int d = E1; d < E5; d++) {
        for (int i = 0; i < down[d]; i++)
            f_go_to(f_final[d][f_size[d] - 1 - i], d + 1);
        for (int i = 0; i < straight[d]; i++)
            f_go_to(f_final[d + 1][i], d);
        if (d < E4 && won[d + 1] != FREE)
            f_go_to(won[d + 1], d);
        else if (d < E4)
            f_go_to(f_final[d + 1][straight[d]], d);
    }
    f_go_to(f_final[S1][9], S2), f_go_to(f_final[S2][0], S1);
    if (won[S1] == f_final[S2][1])
        f_go_to(f_final[S1][8], S2), f_go_to(f_final[S2][1], S1);
    for (int d = S2; d < S4; d++)
        for (int i = 0; i < 2; i++)
            f_go_to(f_final[d][9 - i], d + 1), f_go_to(f_final[d + 1][i], d);
    x_season(h, was_div, was_place);
    W.nchamps = (uint8_t)MIN(W.nchamps + 1, 39);
}
static void f_boys(int c, int n)        /* sign on from school */
{
    static const uint8_t which[12] = { R_GK, R_DR, R_DL, R_DC, R_DC, R_MR, R_ML, R_MC, R_MC, R_FC, R_FC, R_FC };
    int rep = W.club[c].rep, plus = lim((rep - f_strength(c)) * 3, -4, 24);      /* a club that has sunk looks harder */
    if (c == W.me)
        plus = plus / 2 + W.level[B_YOUTH] * 2 + W.staff[J_YOUTH].good / 4 - 4;
    for (int k = 0; k < n; k++) {
        int i = f_new_man(c, which[rnd(12)], rep - 26 + (int)rnd(9), 16 + (int)rnd(2), c < BRITISH ? f_nation(c) : W.man[f_nsquad[c] ? f_squad[c][0] : 0].nation);
        if (i < 0)
            return;
        struct man *m = &W.man[i];
        int could = rep - 1 + bell(15) + plus + (rnd(24) == 0 ? 10 : 0);
        m->could = (uint8_t)lim(MAX(could, f_good(m)), 15, 97), m->flags |= T_YOUTH, m->until = (uint8_t)(W.year - 90 + 3);
        if (c == W.me)
            m->flags |= T_SEEN;
    }
    if (c == W.me)
        f_tell(N_YOUTH, 0, c, n, 0, false);
}
static void f_fill(int c)               /* enough to play with, whatever happens */
{
    static const uint8_t need[ROLES] = { 2, 2, 2, 3, 2, 2, 3, 3 };
    int have[ROLES] = { 0 };
    for (int k = 0; k < f_nsquad[c]; k++)
        for (int r = 0; r < ROLES; r++)
            have[r] += W.man[f_squad[c][k]].pos >> r & 1;
    for (int r = 0; r < ROLES; r++)
        for (; have[r] < need[r]; have[r]++)
            f_new_man(c, r, W.club[c].rep - 5 + bell(6) - have[r] * 3, 19 + (int)rnd(13), c < BRITISH ? f_nation(c) : f_nsquad[c] ? W.man[f_squad[c][0]].nation : 0);
}
static void f_summer(void)              /* July: everybody is a year older */
{
    for (int i = 0; i < MEN; i++) {
        struct man *m = &W.man[i];
        if (!m->last)
            continue;
        if (m->lender != FREE)
            f_go_back(i);
        d_keep(i, true);
        int age = f_age(m) - (m->pos == 1 ? 3 : 0), c = m->club, good = f_good(m);
        if (age > 32 && (int)rnd(100) < (age - 32) * 16 + (c == FREE ? 35 : 0) + (good < 40 ? 10 : 0)) {
            if (c == W.me && c != FREE)
                f_tell(N_RETIRED, i, c, m->last, f_age(m), false), f_tidy_team();
            f_free(i);
            continue;
        }
        if (c == FREE) {
            if (rnd(5) < 2)
                f_free(i);
        } else if (m->until + 90 <= W.year) {
            if (c == W.me) {
                f_tell(N_LEFT, i, c, 0, 0, false);
                m->club = FREE, m->flags &= (uint8_t)~T_KEEP;
            } else if (f_grade(c, i) > 82 && f_nsquad[c] > 21 && pc(65)) {
                m->club = FREE;
            } else {
                f_contract(i, f_wage(good, f_age(m)), 1 + (int)rnd(3) + 1);
            }
        }
        m->fit = 96, m->ban = 0, m->cards = 0, m->hurt = (uint8_t)MAX(m->hurt - 12, 0), m->form = 50, m->mood = (uint8_t)((m->mood + 60) / 2);
        m->apps = m->subs = m->goals = m->lgoals = m->helps = m->best = m->booked = m->off = 0, m->marks = 0;
        if (m->flags & T_YOUTH && f_age(m) > 18)
            m->flags &= (uint8_t)~T_YOUTH;
        if (good > 78 && c < CLUBS && rnd(3))
            m->caps = (uint8_t)MIN(m->caps + (int)rnd((unsigned)(good - 76)), 150);
    }
    f_index();
    for (int c = 0; c < CLUBS; c++) {
        if (c != W.me)
            while (f_nsquad[c] > 27) {  /* the worst are let go */
                int worst = 0;
                for (int k = 1; k < f_nsquad[c]; k++)
                    if (f_good(&W.man[f_squad[c][k]]) + W.man[f_squad[c][k]].could < f_good(&W.man[f_squad[c][worst]]) + W.man[f_squad[c][worst]].could)
                        worst = k;
                W.man[f_squad[c][worst]].club = FREE;
                memmove(&f_squad[c][worst], &f_squad[c][worst + 1], (size_t)(f_nsquad[c] - worst - 1) * 2);
                f_nsquad[c]--;
            }
        f_boys(c, c == W.me ? 3 + W.level[B_YOUTH] / 2 : f_nsquad[c] > 23 ? 1 + (int)rnd(2) : 2 + (int)rnd(2));
    }
    f_index();
    for (int c = 0; c < CLUBS; c++)
        if (c != W.me || f_nsquad[c] < 14)
            f_fill(c);
    f_index();
    f_tidy_team();
    for (int b = 0; b < BOSSES; b++)
        W.boss[b].age += W.boss[b].last != 0;
}
static void f_fixtures(void)            /* a season is drawn up */
{
    W.ngames = 0, memset(f_busy, 0, sizeof f_busy), W.groups_on = 0;
    memset(W.nin, 0, sizeof W.nin), memset(W.round, 0, sizeof W.round), memset(W.in[C_PLAY], FREE, sizeof W.in[C_PLAY]);
    memset(&W.champs[W.nchamps], FREE, sizeof *W.champs);
    for (int c = 0; c < CLUBS; c++) {
        struct club *k = &W.club[c];
        memset(&k->t, 0, sizeof k->t), memset(k->form, 0, sizeof k->form);
        k->gate_n = 0, k->gate_sum = 0;
        if (k->div < DIVS)
            k->target = (uint8_t)f_target_of(c);
    }
    for (int d = 0; d < DIVS; d++)
        f_league(d);
    /* Europe: the British who earned it, and the strongest of the rest with a little luck */
    static const uint8_t full[3] = { 24, 16, 16 };
    int order[CLUBS - BRITISH], n = CLUBS - BRITISH;
    for (int i = 0; i < n; i++) {
        order[i] = BRITISH + i;
        W.club[BRITISH + i].was = (uint8_t)rnd(9);
        for (int j = i; j && W.club[order[j]].rep + W.club[order[j]].was > W.club[order[j - 1]].rep + W.club[order[j - 1]].was; j--) {
            int x = order[j];
            order[j] = order[j - 1], order[j - 1] = x;
        }
    }
    int at = 0;
    for (int k = 0; k < 3; k++) {
        for (int i = 0; i < W.neuro[k]; i++)
            f_enter_cup(C_EC + k, W.euro[k][i]);
        while (W.nin[C_EC + k] < full[k] && at < n)
            f_enter_cup(C_EC + k, order[at++]);
        f_draw_round(C_EC + k);
    }
    for (int c = C_FA; c <= C_CHALL; c++)
        if (f_cup[c].r[0].s1 < SAT(10))
            f_draw_round(c);
    if (W.me != FREE)                   /* a few to warm up with */
        for (int w = -2; w <= 0; w++) {
            int c = (int)rnd(CLUBS - 48);
            if (w == 0 && f_is_busy(W.me, SAT(0)))
                continue;
            for (int t = 0; t < 400 && (c == W.me || W.club[c].rep > W.club[W.me].rep + (w == -1 ? 22 : 4) || W.club[c].rep < W.club[W.me].rep - 22 || f_is_busy(c, SAT(w))); t++)
                c = (int)rnd(CLUBS);
            f_add_game(w == -2 ? c : W.me, w == -2 ? W.me : c, C_FRIEND, 0, SAT(w), 0);
        }
}
static void f_late_cups(void)           /* the FA Cup and the like are drawn when they come near */
{
    for (int c = C_FA; c <= C_CHALL; c++)
        if (f_cup[c].r[0].s1 >= SAT(10) && W.slot == f_cup[c].r[0].s1 - 6)
            f_draw_round(c);
}
static void f_season_begins(void)
{
    if (W.me != FREE) {                 /* season tickets */
        const struct club *k = &W.club[W.me];
        W.tickets_sold = (uint8_t)lim(16 + k->mood / 3 + (k->rep > 70 ? 14 : 0), 10, 60);
        int home = f_size[k->div] == 10 ? 18 : f_size[k->div] - 1;
        f_pay(K_SEASON, (int32_t)MIN(k->fans, (uint16_t)(k->holds * 9)) * 10 / 100 * W.tickets_sold * home * W.ticket / 100 * 82);
        W.fund = MAX(f_round((int32_t)MIN((int64_t)k->money * (45 + W.board / 3) / 100, 60000000)), 0);
        f_tell(N_NEWSEASON, 0, W.me, k->target, W.fund, false);
    }
    f_fixtures();
    for (int c = 0; c < CLUBS; c++)
        if (c != W.me)
            f_list_some(c);
    f_team_auto();
}

/* ---- a new game ---- */
static void f_new(uint32_t seed, int me, const char *first, const char *last)
{
    memset(&W, 0, sizeof W), x_fresh(), d_fresh();
    W.rng = seed ? seed : 1, W.year = 96, W.me = FREE, W.offer = FREE;
    ksnprintf(W.name[0], sizeof W.name[0], "%s", first), ksnprintf(W.name[1], sizeof W.name[1], "%s", last);
    memset(W.jobs, FREE, sizeof W.jobs), memset(W.champs, FREE, sizeof W.champs);
    W.top_buy_man = MEN;
    static const uint8_t come[10] = { 95, 56, 41, 34, 17, 56, 24, 12, 10, 80 };   /* of 100 that a ground holds */
    int at[DIVS] = { 0 }, b = 0;
    for (int c = 0; c < CLUBS; c++) {
        const struct about *a = &club_[c];
        struct club *k = &W.club[c];
        k->div = a->div, k->rep = a->rep, k->holds = a->holds, k->mood = 60;
        k->fans = (uint16_t)MAX(a->holds * 10 * come[a->div] / 100, 20);
        if (a->div == S1 && a->rep > 75)
            k->fans = (uint16_t)(a->holds * 97 / 10);
        k->shape = (uint8_t)(rnd(100) < 52 ? 0 : rnd(SHAPES)), k->style = (uint8_t)rnd(STYLES), k->bold = 1, k->hard = (uint8_t)(rnd(5) == 0 ? 2 : 1);
        k->money = f_round(f_worth(k->rep) * (90 + (int32_t)rnd(60)));
        if (a->div < DIVS) {
            k->was = (uint8_t)++at[a->div], k->was_div = a->div;
            const char *s = a->boss;    /* the whole of it, as one */
            struct boss *q = &W.boss[b];
            q->club = (uint8_t)c, q->rep = a->rep, q->age = (uint8_t)(38 + rnd(20));
            if (s[0]) {
                q->first = 0, q->last = (uint16_t)(s - fd_pool);
            } else {
                int n = f_scot(a->div);
                q->first = (uint16_t)f_16(fd_first[n].at + 2 * rnd((unsigned)fd_first[n].n)), q->last = (uint16_t)f_16(fd_last[n].at + 2 * rnd((unsigned)fd_last[n].n)), q->made = 1;
            }
            k->boss = (uint8_t)b++;
        }
    }
    for (int i = 0; i < fd_nmen; i++) {
        const uint8_t *q = fd_men + i * 14;
        struct man *m = &W.man[i];
        m->club = q[0], m->nation = q[1], m->first = (uint16_t)f_16(q + 2), m->last = (uint16_t)f_16(q + 4), m->born = (uint16_t)f_16(q + 6), m->pos = q[8], m->could = q[10], m->caps = q[12];
        f_make_skills(m, q[9], q[11], (uint32_t)(m->first * 65537u + m->last * 257u + m->born));
        m->fit = 96, m->mood = (uint8_t)(52 + rnd(20)), m->form = 50, m->lender = FREE, m->joined = 90;
        m->until = (uint8_t)(6 + 1 + rnd(4)), m->wage = (uint16_t)f_wage(f_good(m), f_age(m));
    }
    f_index();
    for (int c = 0; c < CLUBS; c++)
        f_fill(c);
    for (int i = 0; i < 90; i++)        /* some with no club */
        f_new_man(FREE, (int)rnd(ROLES), 32 + (int)rnd(34), 20 + (int)rnd(15), pc(30) ? 1 : 0);
    f_index();
    /* what happened in 1995-96: who came up, who went down, who plays in Europe, who won what */
    static const struct { const char *club; uint8_t div, place; } was[] = {
        { "Dunfermline", S2, 1 }, { "Dundee United", S2, 2 }, { "Falkirk", S1, 10 }, { "Partick", S1, 9 }, { "Stirling", S3, 1 }, { "East Fife", S3, 2 }, { "Hamilton", S2, 9 }, { "Dumbarton", S2, 10 },
        { "Livingston", S4, 1 }, { "Brechin", S4, 2 }, { "Forfar", S3, 9 }, { "Montrose", S3, 10 }, { "Berwick", S3, 3 }, { "Stenhousemuir", S3, 4 }, { "Clyde", S3, 5 }, { "Ayr", S3, 6 }, { "Queen of South", S3, 7 },
        { "Stranraer", S3, 8 }, { "Rangers", S1, 1 }, { "Celtic", S1, 2 }, { "Aberdeen", S1, 3 }, { "Hearts", S1, 4 }, { "Hibs", S1, 5 }, { "Raith Rovers", S1, 6 }, { "Kilmarnock", S1, 7 }, { "Motherwell", S1, 8 },
        { "Morton", S2, 3 }, { "St Johnstone", S2, 4 }, { "Dundee", S2, 5 }, { "St Mirren", S2, 6 }, { "Clydebank", S2, 7 }, { "Airdrie", S2, 8 }, { "Sunderland", E2, 1 }, { "Derby", E2, 2 }, { "Leicester", E2, 5 },
        { "Man City", E1, 18 }, { "QPR", E1, 19 }, { "Bolton", E1, 20 }, { "Swindon", E3, 1 }, { "Oxford United", E3, 2 }, { "Bradford City", E3, 6 }, { "Millwall", E2, 22 }, { "Watford", E2, 23 }, { "Luton", E2, 24 },
        { "Preston", E4, 1 }, { "Gillingham", E4, 2 }, { "Bury", E4, 3 }, { "Plymouth", E4, 4 }, { "Carlisle", E3, 21 }, { "Swansea", E3, 22 }, { "Brighton", E3, 23 }, { "Hull", E3, 24 } };
#define FIND(s) ({ int c_ = 0; while (c_ < CLUBS && strcmp(club_[c_].shortly, s)) c_++; c_; })
    for (unsigned i = 0; i < sizeof was / sizeof *was; i++) {
        int c = FIND(was[i].club);
        if (c < CLUBS)
            W.club[c].was = was[i].place, W.club[c].was_div = was[i].div;
    }
    static const char *const abroad[3][5] = { { "Man United", "Rangers", 0 }, { "Newcastle", "Arsenal", "Aston Villa", "Celtic", "Aberdeen" }, { "Liverpool", "Hearts", 0 } };
    for (int k = 0; k < 3; k++)
        for (int i = 0; i < 5 && abroad[k][i]; i++)
            W.euro[k][W.neuro[k]++] = (uint8_t)FIND(abroad[k][i]);
    static const char *const won95[DIVS] = { "Man United", "Sunderland", "Swindon", "Preston", "Stevenage", "Rangers", "Dunfermline", "Stirling", "Livingston" };
    W.champs[0].year = 95;
    for (int d = 0; d < DIVS; d++)
        W.champs[0].league[d] = (uint8_t)FIND(won95[d]);
    static const struct { uint8_t comp; const char *club; } cups95[] = { { C_FA, "Man United" }, { C_LC, "Aston Villa" }, { C_SHIELD, "Rotherham" }, { C_SC, "Rangers" }, { C_SLC, "Aberdeen" }, { C_CHALL, "Stenhousemuir" },
                                                                         { C_EC, "Juventus" }, { C_UEFA, "Bayern Munich" }, { C_CWC, "Paris S-G" } };
    for (unsigned i = 0; i < sizeof cups95 / sizeof *cups95; i++)
        W.champs[0].cup[cups95[i].comp] = (uint8_t)FIND(cups95[i].club);
#undef FIND
    W.nchamps = 1;
    f_take_over(me);
    W.rep = W.club[me].rep, W.auto_subs = 1;
    f_tell(N_WELCOME, 0, me, 0, 0, false);
    f_season_begins();
}

/* ---- a slot goes by ---- */
static int f_mine(void)                 /* the user's game now, or -1 */
{
    int g = W.me == FREE ? -1 : f_next_game(W.me, W.slot);
    return g >= 0 && W.game[g].slot == W.slot ? g : -1;
}
struct flash { uint8_t min, game_h, game_a, h, a, scorer_side; uint16_t man; };
static struct flash f_flash[260];       /* goals elsewhere, for the user's afternoon */
static int f_nflash;
static struct play f_quick;
static void f_play_now(int i)
{
    struct play *g = &f_quick;
    f_start(g, i, true);
    while (g->half != OVER)
        f_minute(g);
    const struct game *f = &W.game[i];
    int mine = f_mine();
    if (mine >= 0 && f->comp == W.game[mine].comp && (f->comp != C_LEAGUE || W.club[f->home].div == W.club[W.me].div))
        for (int e = 0; e < g->nev && f_nflash < 260; e++)
            if (g->ev[e].kind == EV_GOAL || g->ev[e].kind == EV_PEN_GOAL) {
                int at = f_nflash++;
                for (; at && f_flash[at - 1].min > g->ev[e].min; at--)
                    f_flash[at] = f_flash[at - 1];
                f_flash[at] = (struct flash){ g->ev[e].min, f->home, f->away, g->ev[e].h, g->ev[e].a, g->ev[e].side, g->s[g->ev[e].side].p[g->ev[e].who].man };
            }
    f_after(g);
}
static void f_others(void)              /* every game now but the user's */
{
    f_nflash = 0;
    int mine = f_mine(), n = W.ngames;  /* what is drawn meanwhile is for later */
    for (int i = 0; i < n; i++)
        if (W.game[i].slot == W.slot && !(W.game[i].flags & G_DONE) && i != mine)
            f_play_now(i);
}
static void f_mine_done(struct play *g) /* the user's game is over */
{
    int i = g->game;
    f_after(g);
    const struct game *f = &W.game[i];
    bool home = f->home == W.me;
    int d = home ? f->h - f->a : f->a - f->h;
    f_match_money(i);
    if (f->comp != C_FRIEND) {
        d > 0 ? W.won++ : d < 0 ? W.lost++ : W.drew++;
        W.board = (uint8_t)lim(W.board + (d > 0 ? 1 : d < -2 ? -2 : 0), 0, 100);
    }
    f_tell(d > 0 ? N_WON : d < 0 ? N_LOST : N_DREW, i, home ? f->away : f->home, home, 0, false);
    for (int k = 0; k < 16; k++) {
        const struct player *p = &g->s[!home].p[k];
        const struct man *m = f_man(p);
        if (p->man < MEN && m->club == W.me && p->puff && !(p->went && k >= 11 && !p->came)) {
            if (m->hurt)
                f_tell(N_HURT, p->man, W.me, 0, m->hurt, false);
            if (m->ban)
                f_tell(N_BANNED, p->man, W.me, p->off, m->ban, false);
        }
    }
    x_after(g);
}
static void f_evening(void)             /* when the last whistle has gone: on to the next slot */
{
    f_step_cups();
    for (int d = E2; d <= E4; d++)
        if (W.slot == SAT(39))
            f_playoffs(d);
    if (W.slot == SAT(40))
        f_playoffs(S1);
    f_heal();
    if (W.me != FREE)
        f_builders();
    if (W.slot & 1) {                   /* a week has gone */
        f_week_money(), f_grow();
        W.weeks++;
        if (W.me != FREE)
            f_moods(), f_scouts();
        if (W.me != FREE)
            f_board();
        for (int c = 0; c < BRITISH; c++) {     /* the shape of things */
            struct club *k = &W.club[c];
            if (k->fans < k->holds * 10 && k->mood > 72 && rnd(6) == 0)
                k->fans = (uint16_t)(k->fans + k->fans / 200 + 1);
            if (k->mood < 30 && rnd(6) == 0)
                k->fans = (uint16_t)MAX(k->fans - k->fans / 200 - 1, 15);
            k->t.was = (uint8_t)f_place(c);
        }
        if (W.slot % 10 == 7)
            for (int c = 0; c < CLUBS; c++)
                if (c != W.me)
                    f_list_some(c);
        if (W.slot / 2 >= 10 && W.slot / 2 <= 43 && (W.slot / 2) % 4 == 3)
            f_months();
        if (W.slot % 24 == 1)
            f_staff_fresh();
    }
    if (f_window())
        for (int i = 0; i < (W.slot < SAT(3) ? 9 : 5); i++)
            f_trade();
    if (W.slot < SAT(43))
        f_jobs();
    if (W.slot == SAT(26) && W.me != FREE)      /* contracts that run out in June */
        for (int k = 0; k < f_nsquad[W.me]; k++)
            if (W.man[f_squad[W.me][k]].until + 90 <= W.year + 1 && W.man[f_squad[W.me][k]].lender == FREE && f_grade(W.me, f_squad[W.me][k]) < 70)
                f_tell(N_CONTRACT, f_squad[W.me][k], W.me, 0, 0, false);
    f_late_cups();
    for (int k = 0; k < 8; k++)         /* a bid does not wait for ever */
        if (W.asks[k].man < MEN && (W.man[W.asks[k].man].club != W.me || rnd(7) == 0))
            W.asks[k].man = MEN;
    f_tidy_team();
    x_evening();
    if (W.me != FREE && (W.slot & 1))
        x_week();
    if (++W.slot < SLOTS)
        return;
    f_season_over();
    if (W.me != FREE)                   /* six weeks with wages and no games */
        for (int i = 0; i < 6; i++)
            f_pay(K_WAGES, f_wage_bill(W.me));
    W.year++, W.slot = 0;
    memset(W.snub_until, 0, sizeof W.snub_until);
    memcpy(W.book[1], W.book[0], sizeof W.book[0]), memset(W.book[0], 0, sizeof W.book[0]), W.spent = W.got = 0;
    f_summer();
    f_season_begins();
}

/* ---- a file: the world as it stands ---- */
static uint32_t f_sum(void)
{
    const uint8_t *b = (const uint8_t *)&W;
    uint32_t s = 2166136261u;
    for (size_t i = 0; i < __builtin_offsetof(struct world, sum); i++)
        s = (s ^ b[i]) * 16777619u;
    return s;
}
static void f_seal(void) { memcpy(W.magic, "DfM2", 4), W.sum = f_sum(), x_seal(); }
static bool f_sound(void)               /* what was read is a game, whole */
{
    if (memcmp(W.magic, "DfM2", 4) || W.sum != f_sum())
        return false;
    if (W.slot >= SLOTS || (W.me != FREE && W.me >= BRITISH) || W.ngames > GAMES || W.npast > 40 || W.nchamps > 39 || W.team.shape >= SHAPES || W.team.style >= STYLES || W.team.bold > 2 || W.team.hard > 2)
        return false;
    int pool = (int)(fd_len - (fd_pool - (const char *)fd));
    for (int i = 0; i < MEN; i++) {     /* nothing in it may point outside */
        const struct man *m = &W.man[i];
        if (m->first >= pool || m->last >= pool || (m->last && (!m->pos || m->nation >= fd_lands || (m->club != FREE && m->club >= CLUBS) || (m->lender != FREE && m->lender >= CLUBS))))
            return false;
    }
    for (int i = 0; i < BOSSES; i++)
        if (W.boss[i].first >= pool || W.boss[i].last >= pool)
            return false;
    for (int i = 0; i < W.ngames; i++)
        if (W.game[i].home >= CLUBS || W.game[i].away >= CLUBS || W.game[i].slot >= SLOTS || W.game[i].comp >= COMPS || W.game[i].tie >= W.ngames)
            return false;
    for (int i = 0; i < CLUBS; i++)
        if (W.club[i].div > EUROPE || W.club[i].shape >= SHAPES || (W.club[i].boss != FREE && W.club[i].boss >= BOSSES))
            return false;
    f_index(), f_busy_again();
    return true;
}
