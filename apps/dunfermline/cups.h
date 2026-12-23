#pragma once
/*
 * Dunfermline Manager's fixtures (docs/DUNFERMLINE.md): who meets whom and
 * when. Leagues are drawn up in the summer; a cup's round is drawn when the
 * last is settled; a league game in the way of a cup-tie is put off.
 */
static uint32_t f_busy[CLUBS][3];       /* a bit for each slot a club plays in; not saved */
static bool f_is_busy(int c, int s) { return f_busy[c][s / 32] >> s % 32 & 1; }
static void f_mark_busy(const struct game *g) { f_busy[g->home][g->slot / 32] |= 1u << g->slot % 32, f_busy[g->away][g->slot / 32] |= 1u << g->slot % 32; }
static void f_busy_again(void)
{
    memset(f_busy, 0, sizeof f_busy);
    for (int i = 0; i < W.ngames; i++)
        f_mark_busy(&W.game[i]);
}
static const uint8_t f_last_week[DIVS] = { 40, 39, 39, 39, 39, 40, 40, 40, 40 };
static int f_free_slot(int h, int a, int from, int to)
{
    for (int s = from; s <= to; s++)
        if (!f_is_busy(h, s) && !f_is_busy(a, s))
            return s;
    return -1;
}
static void f_make_way(int c, int s)    /* its league game then, if there is one, is put off */
{
    for (int i = 0; i < W.ngames; i++) {
        struct game *g = &W.game[i];
        if (g->slot != s || g->comp != C_LEAGUE || (g->flags & G_DONE) || (g->home != c && g->away != c))
            continue;
        int to = f_free_slot(g->home, g->away, s + 1, SAT(f_last_week[W.club[c].div]));
        if (to < 0)
            to = f_free_slot(g->home, g->away, W.slot + 1, SAT(f_last_week[W.club[c].div]));
        if (to < 0)
            return;                     /* they play twice that day; it cannot be helped */
        g->slot = (uint8_t)to, g->flags |= G_MOVED;
        f_busy_again();
        if (g->home == W.me || g->away == W.me)
            f_tell(N_POSTPONED, i, g->home == W.me ? g->away : g->home, to, 0, false);
        return;
    }
}
static int f_add_game(int h, int a, int comp, int round, int slot, int flags)
{
    if (W.ngames >= GAMES)
        return -1;
    if (comp != C_LEAGUE) {
        for (int k = 0; k < 2; k++)
            if (f_is_busy(k ? a : h, slot))
                f_make_way(k ? a : h, slot);
        if (f_is_busy(h, slot) || f_is_busy(a, slot)) {        /* still: two cups at once */
            int to = f_free_slot(h, a, slot + 1, MIN(slot + 8, SLOTS - 1));
            if (to >= 0)
                slot = to;
        }
    }
    struct game *g = &W.game[W.ngames];
    *g = (struct game){ (uint8_t)h, (uint8_t)a, (uint8_t)comp, (uint8_t)round, (uint8_t)slot, (uint8_t)flags, 0, 0, 0, 0, 0, -1 };
    f_mark_busy(g);
    return W.ngames++;
}

/* ---- the leagues ---- */
static bool f_wed_ok(int div, int w)
{
    static const uint8_t eng[] = { 2, 4, 6, 7, 11, 16, 22, 27, 29, 17, 19, 23, 26, 28, 33, 36 }, low[] = { 18, 20, 24, 25, 30, 37 }, scot[] = { 1, 3, 6, 11, 23, 26, 28, 33, 36 }, chall[] = { 2, 4, 7, 9, 13 },
                         top[] = { 0, 2, 5, 7, 10, 12, 15, 17, 30, 32, 35, 37, 39 };
#define IN(t) for (unsigned i = 0; i < sizeof t; i++) if (t[i] == w) return false
    if (f_scot(div)) {
        IN(scot);
        if (div != S1)
            IN(chall);
    } else if (div != E5) {
        IN(eng);
        if (div >= E3)
            IN(low);
    }
    if (div == E1 || div == S1)
        IN(top);
#undef IN
    return true;
}
static bool f_sat_ok(int div, int w)
{
    static const uint8_t no[DIVS][8] = { { 22, 25, 28, 31, 35, 36 }, { 22, 25, 28, 35, 36 }, { 15, 18, 22 }, { 15, 18, 22 }, { 15 }, { 16, 25, 28, 31, 36 }, { 16, 25, 28, 31, 36 }, { 22, 25, 28 }, { 22, 25, 28 } };
    for (int i = 0; i < 8; i++)
        if (no[div][i] == w)
            return false;
    return w >= (div == S1 ? 1 : 2) && w <= f_last_week[div];
}
static void f_league(int div)
{
    uint8_t t[24], when[46];
    int n = 0;
    for (int c = 0; c < BRITISH; c++)
        if (W.club[c].div == div && n < 24)
            t[n++] = (uint8_t)c;
    for (int i = n - 1; i > 0; i--) {
        int j = (int)rnd((unsigned)i + 1);
        uint8_t x = t[i];
        t[i] = t[j], t[j] = x;
    }
    int half = n - 1, rounds = half * (n == 10 ? 4 : 2), k = 0, weds = 0, have = 0, sats = 0;
    for (int w = 0; w < 43; w++)
        sats += f_sat_ok(div, w), weds += f_wed_ok(div, w) && w >= 3 && w < f_last_week[div];
    int need = MAX(rounds - sats, 0), spare = MAX(sats - rounds, 0), seen = 0;
    for (int w = 0; w < 43 && k < rounds; w++) {
        if (f_sat_ok(div, w)) {
            if (spare && w > 12 && w % 9 == 4)          /* a free Saturday now and then */
                spare--;
            else
                when[k++] = (uint8_t)SAT(w);
        }
        if (need && k < rounds && f_wed_ok(div, w) && w >= 3 && w < f_last_week[div]) {      /* spread evenly over the winter */
            seen++;
            if (have * weds < need * seen)
                when[k++] = (uint8_t)WED(w), have++;
        }
    }
    for (int r = 0; r < k; r++) {
        int q = r % half, turn = r / half;
        for (int i = 0; i < n / 2; i++) {
            int a = i ? (q + i) % half : q, b = i ? (q + half - i) % half : half;
            bool swap = (i ? i & 1 : q & 1) ^ (turn & 1);
            f_add_game(t[swap ? b : a], t[swap ? a : b], C_LEAGUE, r, when[r], 0);
        }
    }
}

/* ---- the cups ---- */
enum { ONE, REPLAY, LEGS, FINAL_, GROUPS };
struct cup_round { uint8_t to, mode, s1, s2; const char *name; };       /* to: how many are left after it */
static const struct cup_round
    r_fa[] = { { 40, REPLAY, SAT(15), WED(17), "First round" }, { 20, REPLAY, SAT(18), WED(19), "Second round" }, { 32, REPLAY, SAT(22), WED(23), "Third round" }, { 16, REPLAY, SAT(25), WED(26), "Fourth round" },
               { 8, REPLAY, SAT(28), WED(28), "Fifth round" }, { 4, REPLAY, SAT(31), WED(33), "Sixth round" }, { 2, REPLAY, SAT(36), WED(36), "Semi-final" }, { 1, FINAL_, SAT(41), 0, "Final" } },
    r_lc[] = { { 0, LEGS, WED(2), WED(4), "First round" }, { 0, LEGS, WED(6), WED(7), "Second round" }, { 16, ONE, WED(11), 0, "Third round" }, { 8, ONE, WED(16), 0, "Fourth round" }, { 4, ONE, WED(22), 0, "Fifth round" },
               { 2, LEGS, WED(27), WED(29), "Semi-final" }, { 1, FINAL_, SAT(35), 0, "Final" } },
    r_shield[] = { { 32, ONE, WED(18), 0, "First round" }, { 16, ONE, WED(20), 0, "Second round" }, { 8, ONE, WED(24), 0, "Third round" }, { 4, ONE, WED(25), 0, "Quarter-final" }, { 2, ONE, WED(30), 0, "Semi-final" },
                   { 1, FINAL_, WED(37), 0, "Final" } },
    r_sc[] = { { 8, REPLAY, SAT(22), WED(23), "Second round" }, { 16, REPLAY, SAT(25), WED(26), "Third round" }, { 8, REPLAY, SAT(28), WED(28), "Fourth round" }, { 4, REPLAY, SAT(31), WED(33), "Quarter-final" },
               { 2, REPLAY, SAT(36), WED(36), "Semi-final" }, { 1, FINAL_, SAT(42), 0, "Final" } },
    r_slc[] = { { 8, ONE, SAT(0), 0, "First round" }, { 16, ONE, WED(1), 0, "Second round" }, { 8, ONE, WED(3), 0, "Third round" }, { 4, ONE, WED(6), 0, "Quarter-final" }, { 2, ONE, WED(11), 0, "Semi-final" },
                { 1, FINAL_, SAT(16), 0, "Final" } },
    r_chall[] = { { 16, ONE, WED(2), 0, "First round" }, { 8, ONE, WED(4), 0, "Second round" }, { 4, ONE, WED(7), 0, "Quarter-final" }, { 2, ONE, WED(9), 0, "Semi-final" }, { 1, FINAL_, WED(13), 0, "Final" } },
    r_ec[] = { { 16, LEGS, WED(0), WED(2), "Qualifying round" }, { 8, GROUPS, WED(5), WED(17), "Group stage" }, { 4, LEGS, WED(30), WED(32), "Quarter-final" }, { 2, LEGS, WED(35), WED(37), "Semi-final" },
               { 1, FINAL_, WED(42), 0, "Final" } },
    r_uefa[] = { { 8, LEGS, WED(5), WED(7), "First round" }, { 4, LEGS, WED(10), WED(12), "Quarter-final" }, { 2, LEGS, WED(30), WED(32), "Semi-final" }, { 1, LEGS, WED(39), WED(41), "Final" } },
    r_cwc[] = { { 8, LEGS, WED(5), WED(7), "First round" }, { 4, LEGS, WED(10), WED(12), "Quarter-final" }, { 2, LEGS, WED(30), WED(32), "Semi-final" }, { 1, FINAL_, WED(40), 0, "Final" } };
#define N_OF(t) (int)(sizeof t / sizeof *t)
static const struct { const struct cup_round *r; int n; } f_cup[COMPS] = { { 0, 0 }, { r_fa, N_OF(r_fa) }, { r_lc, N_OF(r_lc) }, { r_shield, N_OF(r_shield) }, { r_sc, N_OF(r_sc) }, { r_slc, N_OF(r_slc) },
    { r_chall, N_OF(r_chall) }, { r_ec, N_OF(r_ec) }, { r_uefa, N_OF(r_uefa) }, { r_cwc, N_OF(r_cwc) }, { 0, 0 }, { 0, 0 } };
static const char *f_round_name(int comp, int round)
{
    if (comp == C_PLAY)
        return round & 1 ? "Final" : round / 2 == S1 ? "Play-off" : "Semi-final";
    return comp > C_LEAGUE && comp < C_PLAY && round < f_cup[comp].n ? f_cup[comp].r[round].name : "";
}
static int f_in_europe(int c)           /* 0, or 1 + which of the three */
{
    for (int k = 0; k < 3; k++)
        for (int i = 0; i < W.neuro[k]; i++)
            if (W.euro[k][i] == c)
                return k + 1;
    return 0;
}
static int f_english_abroad(void)       /* those excused the League Cup until its third round */
{
    int n = 0;
    for (int c = 0; c < BRITISH; c++)
        n += W.club[c].div == E1 && f_in_europe(c);
    return n;
}
static int f_target(int comp, int round)
{
    return comp == C_LC && round < 2 ? (round ? 32 : 44) - f_english_abroad() : f_cup[comp].r[round].to;
}
static bool f_enters(int comp, int round, int c)
{
    const struct club *k = &W.club[c];
    int d = k->div;
    switch (comp) {
    case C_FA: return round == 0 ? d >= E3 && d <= E5 : round == 2 && (d == E1 || d == E2);
    case C_LC: return round == 0 ? d >= E2 && d <= E4 : round == 1 ? d == E1 && !f_in_europe(c) : round == 2 && d == E1 && f_in_europe(c);
    case C_SHIELD: return round == 0 && (d == E3 || d == E4);
    case C_SC: case C_SLC: {
        if (!f_scot(d) || round > 1)
            return false;
        bool low = d == S4 || (d == S3 && k->was_div == S3 && k->was > 2 && k->was <= 8);
        return round ? !low : low;
    }
    case C_CHALL: return round == 0 && d >= S2 && d <= S4;
    default: return false;
    }
}
static void f_enter_cup(int comp, int c) { if (W.nin[comp] < 128) W.in[comp][W.nin[comp]++] = (uint8_t)c; }
static void f_leave_cup(int comp, int c)
{
    for (int i = 0; i < W.nin[comp]; i++)
        if (W.in[comp][i] == c) {
            memmove(&W.in[comp][i], &W.in[comp][i + 1], (size_t)(W.nin[comp] - i - 1));
            W.nin[comp]--;
            return;
        }
}
static bool f_still_in(int comp, int c)
{
    for (int i = 0; i < W.nin[comp]; i++)
        if (W.in[comp][i] == c)
            return true;
    return false;
}
static void f_tie(int comp, int round, int h, int a)
{
    const struct cup_round *r = &f_cup[comp].r[round];
    int g = f_add_game(h, a, comp, round, MAX(r->s1, W.slot + 1), r->mode == LEGS ? G_LEG1 : r->mode == REPLAY ? G_AGAIN | (r->to == 2 ? G_NEUTRAL : 0) : r->mode == FINAL_ ? G_NEUTRAL : 0);
    if (r->mode == LEGS && g >= 0) {
        int g2 = f_add_game(a, h, comp, round, MAX(r->s2, W.game[g].slot + 1), G_LEG2);
        if (g2 >= 0)
            W.game[g2].tie = (int16_t)g, W.game[g].tie = (int16_t)g2;
    }
    if (h == W.me || a == W.me)
        f_tell(N_DRAW, comp, h == W.me ? a : h, round, h == W.me, false);
}
static void f_groups(void)              /* sixteen in four groups of four, the best kept apart */
{
    uint8_t *t = W.in[C_EC];
    for (int i = 1; i < 16; i++)
        for (int j = i; j && W.club[t[j]].rep > W.club[t[j - 1]].rep; j--) {
            uint8_t x = t[j];
            t[j] = t[j - 1], t[j - 1] = x;
        }
    for (int pot = 0; pot < 4; pot++) {
        uint8_t p[4] = { 0, 1, 2, 3 };
        for (int i = 3; i > 0; i--) {
            int j = (int)rnd((unsigned)i + 1);
            uint8_t x = p[i];
            p[i] = p[j], p[j] = x;
        }
        for (int i = 0; i < 4; i++)
            W.group[p[i] * 4 + pot] = t[pot * 4 + i];
    }
    memset(W.gt, 0, sizeof W.gt), W.groups_on = 1;
    static const uint8_t week[6] = { 5, 7, 10, 12, 15, 17 }, meet[6][4] = { { 0, 1, 2, 3 }, { 3, 0, 1, 2 }, { 0, 2, 3, 1 }, { 2, 0, 1, 3 }, { 1, 0, 3, 2 }, { 0, 3, 2, 1 } };
    for (int g = 0; g < 4; g++) {
        const uint8_t *q = &W.group[g * 4];
        for (int d = 0; d < 6; d++)
            for (int k = 0; k < 4; k += 2)
                f_add_game(q[meet[d][k]], q[meet[d][k + 1]], C_EC, 1, WED(week[d]), 0);
        for (int k = 0; k < 4; k++)
            if (q[k] == W.me)
                f_tell(N_DRAW, C_EC, q[(k + 1) % 4], 1, 0, false);
    }
}
static int f_group_order(int g, uint8_t out[4])         /* places in W.group, best first */
{
    for (int i = 0; i < 4; i++) {
        int j = i;
        for (; j && f_above(&W.gt[g * 4 + i], &W.gt[out[j - 1]], false); j--)
            out[j] = out[j - 1];
        out[j] = (uint8_t)(g * 4 + i);
    }
    return 4;
}
static void f_draw_round(int comp)      /* W.round[comp]: the one to draw */
{
    int round = W.round[comp];
    const struct cup_round *r = &f_cup[comp].r[round];
    for (int c = 0; c < BRITISH; c++)
        if (f_enters(comp, round, c))
            f_enter_cup(comp, c);
    if (r->mode == GROUPS) {
        f_groups();
        return;
    }
    int n = W.nin[comp], to = f_target(comp, round), ties = MAX(n - to, 0), byes = n - 2 * ties;
    uint8_t t[128];
    memcpy(t, W.in[comp], sizeof t);
    for (int i = n - 1; i > 0; i--) {
        int j = (int)rnd((unsigned)i + 1);
        uint8_t x = t[i];
        t[i] = t[j], t[j] = x;
    }
    for (int b = 0; b < byes; b++) {    /* the strongest go through; the champions of England among them */
        int best = b;
        for (int i = b; i < n; i++) {
            int x = W.club[t[i]].rep + (comp == C_EC && W.club[t[i]].div == E1 ? 9 : 0), y = W.club[t[best]].rep + (comp == C_EC && W.club[t[best]].div == E1 ? 9 : 0);
            if (x > y)
                best = i;
        }
        uint8_t x = t[b];
        t[b] = t[best], t[best] = x;
    }
    for (int i = MAX(byes, 0); i + 1 < n; i += 2)
        f_tie(comp, round, t[i], t[i + 1]);
}
static void f_cup_won(int comp, int c);
static void f_cup_out(int comp, int round, int c, int by);
static void f_step_cups(void)           /* after a day's games: the next round of whichever is settled */
{
    for (int comp = C_FA; comp <= C_CWC; comp++) {
        int round = W.round[comp];
        if (round >= f_cup[comp].n || W.nin[comp] != f_target(comp, round))
            continue;
        if (f_cup[comp].r[round].mode == GROUPS && W.slot < WED(17))
            continue;
        if (++W.round[comp] < f_cup[comp].n)
            f_draw_round(comp);
        else
            f_cup_won(comp, W.in[comp][0]);
    }
    if (W.groups_on && W.slot >= WED(17) && W.round[C_EC] == 1 && W.nin[C_EC] == 16) {  /* two of each group go on */
        for (int g = 0; g < 4; g++) {
            uint8_t o[4];
            f_group_order(g, o);
            for (int i = 2; i < 4; i++)
                f_leave_cup(C_EC, W.group[o[i]]), f_cup_out(C_EC, 1, W.group[o[i]], FREE);
        }
        W.round[C_EC] = 2;
        f_draw_round(C_EC);
    }
}

/* ---- the play-offs ---- */
static void f_playoffs(int div)         /* in: [div * 4 ..] the four; [64 + div * 2 ..] the finalists; [96 + div] who won */
{
    uint8_t t[24], *p = &W.in[C_PLAY][div * 4];
    f_table(div, t);
    if (div == S1) {
        uint8_t u[24];
        f_table(S2, u);
        int g = f_add_game(u[1], t[8], C_PLAY, div * 2, SAT(41), G_LEG1), g2 = f_add_game(t[8], u[1], C_PLAY, div * 2, WED(41), G_LEG2);
        if (g >= 0 && g2 >= 0)
            W.game[g].tie = (int16_t)g2, W.game[g2].tie = (int16_t)g;
        if (t[8] == W.me || u[1] == W.me)
            f_tell(N_DRAW, C_PLAY, t[8] == W.me ? u[1] : t[8], div * 2, 0, false);
        return;
    }
    int from = div == E4 ? 3 : 2;
    for (int i = 0; i < 4; i++)
        p[i] = t[from + i];
    for (int i = 0; i < 2; i++) {
        int g = f_add_game(p[3 - i], p[i], C_PLAY, div * 2, SAT(40), G_LEG1), g2 = f_add_game(p[i], p[3 - i], C_PLAY, div * 2, WED(40), G_LEG2);
        if (g >= 0 && g2 >= 0)
            W.game[g].tie = (int16_t)g2, W.game[g2].tie = (int16_t)g;
        if (p[i] == W.me || p[3 - i] == W.me)
            f_tell(N_DRAW, C_PLAY, p[i] == W.me ? p[3 - i] : p[i], div * 2, 0, false);
    }
}
static void f_play_won(const struct game *g, int won)
{
    int div = g->round / 2;
    uint8_t *in = W.in[C_PLAY];
    if (div == S1 || g->round & 1) {
        in[96 + div] = (uint8_t)won;
        return;
    }
    int k = in[64 + div * 2] == FREE ? 0 : 1;
    in[64 + div * 2 + k] = (uint8_t)won;
    if (k)
        f_add_game(in[64 + div * 2], in[64 + div * 2 + 1], C_PLAY, div * 2 + 1, SAT(42), G_NEUTRAL);
    if (k)
        for (int i = 0; i < 2; i++)
            if (in[64 + div * 2 + i] == W.me)
                f_tell(N_DRAW, C_PLAY, in[64 + div * 2 + !i], div * 2 + 1, 0, false);
}

/* ---- a score comes in ---- */
static int f_undecided(const struct game *g, int h, int a)      /* 1: these scores leave a tie level that must be settled today */
{
    if (g->comp == C_LEAGUE || g->comp == C_FRIEND || (g->flags & (G_LEG1 | G_AGAIN)) || (g->comp == C_EC && g->round == 1))
        return 0;
    if (g->flags & G_LEG2) {
        const struct game *b = &W.game[g->tie];         /* its home side is away today */
        return h + b->a == a + b->h && a == b->a;       /* level, and away goals too */
    }
    return h == a;
}
static int f_winner(const struct game *g)       /* of the tie; FREE: nobody yet */
{
    if (g->ph != g->pa)
        return g->ph > g->pa ? g->home : g->away;
    if (g->flags & G_LEG2) {
        const struct game *b = &W.game[g->tie];
        int h = g->h + b->a, a = g->a + b->h;
        return h != a ? (h > a ? g->home : g->away) : g->a > b->a ? g->away : g->home;
    }
    return g->h == g->a ? FREE : g->h > g->a ? g->home : g->away;
}
static void f_settle(int i)             /* game i is over: the tables, the cups */
{
    struct game *g = &W.game[i];
    g->flags |= G_DONE;
    if (g->comp == C_FRIEND)
        return;
    if (g->comp == C_LEAGUE || (g->comp == C_EC && g->round == 1)) {
        if (g->comp == C_LEAGUE) {
            f_enter(&W.club[g->home].t, &W.club[g->away].t, g->h, g->a);
        } else {
            int h = 0, a = 0;
            for (int k = 0; k < 16; k++)
                h = W.group[k] == g->home ? k : h, a = W.group[k] == g->away ? k : a;
            f_enter(&W.gt[h], &W.gt[a], g->h, g->a);
        }
    } else if (g->flags & G_LEG1) {
        ;
    } else if ((g->flags & G_AGAIN) && g->h == g->a) {
        const struct cup_round *r = &f_cup[g->comp].r[g->round];
        f_add_game(g->away, g->home, g->comp, g->round, MAX(r->s2, W.slot + 1), G_REPLAY | (g->flags & G_NEUTRAL));
    } else {
        int won = f_winner(g), lost = won == g->home ? g->away : g->home;
        if (g->comp == C_PLAY) {
            f_play_won(g, won);
        } else {
            f_leave_cup(g->comp, lost);
            f_cup_out(g->comp, g->round, lost, won);
        }
    }
    for (int k = 0; k < 2; k++) {       /* how they have been doing */
        struct club *c = &W.club[k ? g->away : g->home];
        int d = k ? g->a - g->h : g->h - g->a;
        memmove(c->form, c->form + 1, 5);
        c->form[5] = (uint8_t)(d > 0 ? 3 : d ? 1 : 2);
    }
}
static int f_next_game(int c, int from) /* the next one it plays, from that slot on; -1: none */
{
    int best = -1;
    for (int i = 0; i < W.ngames; i++) {
        const struct game *g = &W.game[i];
        if ((g->home == c || g->away == c) && !(g->flags & G_DONE) && g->slot >= from && (best < 0 || g->slot < W.game[best].slot))
            best = i;
    }
    return best;
}
