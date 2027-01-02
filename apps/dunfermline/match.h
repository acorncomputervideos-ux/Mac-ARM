#pragma once
/*
 * Dunfermline Manager's ninety minutes (docs/DUNFERMLINE.md). Each minute
 * one side has the ball, by the strength of the midfields; now and then it
 * makes a chance, by its attack against the other's defence; somebody
 * shoots, by how he shoots against how the keeper keeps. The user's game
 * and the seventy others of an afternoon are played by the same rules; the
 * user's is only looked at more slowly.
 */
enum { EV_KICK, EV_HALF, EV_SECOND, EV_FULL, EV_EXTRA, EV_GOAL, EV_SAVE, EV_WIDE, EV_POST, EV_BLOCK, EV_YELLOW, EV_RED, EV_HURT, EV_SUB, EV_PEN, EV_PEN_GOAL, EV_PEN_MISS, EV_OFFSIDE, EV_CORNER, EV_SHOOT_IN, EV_SHOOT_OUT,
       EV_SHOOTOUT, EV_KINDS };
enum { H_THROUGH, H_CROSS, H_DRIBBLE, H_LONG, H_CORNER, H_FREE, H_SCRAMBLE, H_PENALTY, HOWS };  /* how a chance came */
struct event { uint8_t min, side, kind, how; int8_t who, who2; uint8_t h, a; uint16_t salt; };  /* who: a place among the side's sixteen */
struct player { uint16_t man; uint8_t role, slot; uint8_t yellow, off, came, went, goals, helps; int16_t mark; int16_t puff; };      /* slot: of the shape; 255: not on. mark, puff: tenths */
struct side {
    uint8_t club, shape, style, bold, hard, trap, n, subs, human;      /* n: how many are in p; subs: how many may still come on */
    struct player p[16];
    int8_t captain, pens, frees, corners;
    int def, mid, att, gk;
    int talk;                           /* per cent: what was said at half-time does */
    uint16_t shots, target, corner, fouls, ball;
};
enum { FIRST_HALF, SECOND_HALF, EXTRA_ONE, EXTRA_TWO, SHOOTOUT, OVER };
enum { EVENTS = 240 };
struct play {
    int game, minute, half, added;
    struct side s[2];
    int8_t score[2], kicks[2], kicked;
    bool neutral, quick, derby;
    uint8_t weather;
    uint16_t gate;
    struct event ev[EVENTS]; int nev;
};

static int f_pow15(int a, int b)        /* (a / b) to the power 1.5, times 256: how much a better side is better */
{
    int r = lim(a * 256 / MAX(b, 1), 64, 1024), s = 0;
    for (int bit = 1 << 10; bit; bit >>= 1)     /* the square root of r, times 16 */
        if ((s + bit) * (s + bit) <= r * 256)
            s += bit;
    return r * s / 256;
}
static bool f_on(const struct player *p) { return p->slot != 255; }
static const struct man *f_man(const struct player *p) { return &W.man[p->man]; }
static int f_now(const struct side *s, const struct player *p)  /* how he plays at this moment */
{
    const struct man *m = f_man(p);
    (void)s;
    int v = f_at(m, p->role) * 10 + p->mark;
    v += (m->mood - 55) / 2 + (m->form - 50) * 4 / 10;
    return MAX(v * (52 + MIN(p->puff, 1000) * 48 / 1000) / 100, 40);     /* tenths */
}
static void f_weigh(struct play *g, int k)      /* the side's strength, from who is on */
{
    static const uint8_t wd[ROLES] = { 0, 105, 105, 105, 25, 25, 38, 6 }, wm[ROLES] = { 0, 26, 26, 14, 82, 82, 100, 18 }, wa[ROLES] = { 0, 14, 14, 5, 58, 58, 42, 100 };
    struct side *s = &g->s[k];
    int d = 0, m = 0, a = 0, pass = 0, pace = 0, air = 0, n = 0;
    s->gk = 100;
    for (int i = 0; i < s->n; i++) {
        struct player *p = &s->p[i];
        if (!f_on(p))
            continue;
        int v = f_now(s, p);
        if (p->role == R_GK) {
            s->gk = v;
            continue;
        }
        int told = s->human ? d_told(p->slot) : 0;      /* forward, back, or wherever he likes */
        d += v * wd[p->role] * (told == 1 ? 84 : told == 2 ? 112 : told == 3 ? 93 : 100) / 100, m += v * wm[p->role] * (told == 3 ? 109 : 100) / 100, a += v * wa[p->role] * (told == 1 ? 122 : told == 2 ? 78 : told == 3 ? 102 : 100) / 100;
        const struct man *q = f_man(p);
        n++, pass += q->sk[PASS], pace += q->sk[PACE], air += p->role == R_FC ? q->sk[HEAD] : 0;
    }
    n = MAX(n, 1), pass /= n, pace /= n;
    /* a 4-4-2 of equals weighs what each of them does */
    d /= 558, m /= 484, a /= 430;
    int lvl = (d + m + a) / 30;
    switch (s->style) {
    case 1: m = m * (100 + lim((pass - lvl + 7) / 2, -4, 9)) / 100; break;             /* passing suits passers */
    case 2: m = m * 92 / 100, a = a * (104 + lim((air / 2 - lvl) / 3, -4, 7)) / 100; break;     /* the long ball, tall forwards */
    case 3: m = m * 93 / 100, d = d * 104 / 100, a = a * (100 + lim((pace - lvl + 2) / 2, -4, 8)) / 100; break;
    case 4: m = m * 105 / 100, d = d * 99 / 100; break;    /* pressing: it costs breath */
    }
    if (s->bold == 0)
        d = d * 109 / 100, a = a * 88 / 100, m = m * 98 / 100;
    else if (s->bold == 2)
        d = d * 89 / 100, a = a * 110 / 100, m = m * 101 / 100;
    if (s->hard == 2)
        d = d * 103 / 100, m = m * 101 / 100;
    else if (s->hard == 0)
        d = d * 98 / 100;
    if (s->trap)
        d = d * (97 + lim((pace - lvl + 10) / 3, 0, 7)) / 100;
    if (k == 0 && !g->neutral)          /* at home */
        d = d * 107 / 100, m = m * 109 / 100, a = a * 109 / 100;
    switch (g->weather) {               /* what the sky makes of it */
    case WX_RAIN: m = s->style == 1 ? m * 97 / 100 : m; break;
    case WX_POUR: case WX_SNOW: m = s->style == 1 ? m * 93 / 100 : s->style == 2 ? m * 104 / 100 : m * 98 / 100, a = a * 97 / 100; break;
    case WX_WIND: a = s->style == 2 ? a * 94 / 100 : a * 99 / 100; break;
    case WX_FOG: a = a * 98 / 100; break;
    default: break;
    }
    d = d * (100 + s->talk) / 100, m = m * (100 + s->talk) / 100, a = a * (100 + s->talk) / 100;
    s->def = MAX(d, 30), s->mid = MAX(m, 30), s->att = MAX(a, 30);
}
static void f_event(struct play *g, int side, int kind, int how, int who, int who2)
{
    if (g->nev >= EVENTS || (g->quick && kind != EV_GOAL && kind != EV_PEN_GOAL && kind != EV_RED))
        return;
    g->ev[g->nev++] = (struct event){ (uint8_t)g->minute, (uint8_t)side, (uint8_t)kind, (uint8_t)how, (int8_t)who, (int8_t)who2, (uint8_t)g->score[0], (uint8_t)g->score[1], (uint16_t)rnd(65536) };
}
static int f_someone(const struct side *s, const uint8_t w[ROLES], int skill, int but)  /* by the weight of his place, and that skill */
{
    int t[16], sum = 0;
    for (int i = 0; i < s->n; i++) {
        const struct player *p = &s->p[i];
        t[i] = !f_on(p) || i == but ? 0 : w[p->role] * (skill < 0 ? 50 : 15 + f_man(p)->sk[skill]);
        sum += t[i];
    }
    int r = (int)rnd((unsigned)MAX(sum, 1));
    for (int i = 0; i < s->n; i++)
        if ((r -= t[i]) < 0 && t[i])
            return i;
    return -1;
}
static int f_keeper(const struct side *s)
{
    for (int i = 0; i < s->n; i++)
        if (f_on(&s->p[i]) && s->p[i].role == R_GK)
            return i;
    return -1;
}
static int f_kicker(const struct side *s, int wanted, int skill)
{
    if (wanted >= 0 && wanted < s->n && f_on(&s->p[wanted]))
        return wanted;
    int best = -1;
    for (int i = 0; i < s->n; i++)
        if (f_on(&s->p[i]) && s->p[i].role != R_GK && (best < 0 || f_man(&s->p[i])->sk[skill] > f_man(&s->p[best])->sk[skill]))
            best = i;
    return best;
}
static void f_mark(struct side *s, int i, int by) { if (i >= 0) s->p[i].mark = (int16_t)lim(s->p[i].mark + by, -90, 90); }
static bool f_come_on(struct play *g, int k, int off, int on)   /* on for off; both places among the sixteen */
{
    struct side *s = &g->s[k];
    if (s->subs <= 0 || off < 0 || on < 11 || off >= s->n || on >= s->n || !f_on(&s->p[off]) || f_on(&s->p[on]) || s->p[on].came || s->p[on].went || s->p[on].off)
        return false;
    s->p[on].slot = s->p[off].slot, s->p[on].role = s->p[off].role, s->p[on].came = (uint8_t)MAX(g->minute, 1);
    s->p[off].slot = 255, s->p[off].went = (uint8_t)MAX(g->minute, 1);
    s->subs--;
    f_event(g, k, EV_SUB, 0, on, off);
    f_weigh(g, k);
    return true;
}
static int f_from_bench(const struct side *s, int role)
{
    int best = -1, v = -1;
    for (int i = 11; i < s->n; i++) {
        const struct player *p = &s->p[i];
        if (p->man < MEN && !f_on(p) && !p->came && !p->went && f_at(f_man(p), role) > v)
            v = f_at(f_man(p), role), best = i;
    }
    return best;
}
static void f_goes_off(struct play *g, int k, int i)    /* hurt, or sent off; if hurt somebody may come on */
{
    struct side *s = &g->s[k];
    int role = s->p[i].role, slot = s->p[i].slot;
    if (!s->p[i].off) {
        int b = f_from_bench(s, role);
        if (b >= 0 && s->subs > 0) {
            f_come_on(g, k, i, b);
            return;
        }
    }
    s->p[i].slot = 255, s->p[i].went = (uint8_t)MAX(g->minute, 1);
    if (role == R_GK) {                 /* somebody must go in goal: from the bench for a forward, or an outfield player */
        int b = f_from_bench(s, R_GK), f = -1;
        for (int j = 0; j < s->n; j++)
            if (f_on(&s->p[j]) && (f < 0 || f_line(s->p[j].role) > f_line(s->p[f].role)))
                f = j;
        if (f >= 0) {
            bool from_bench = b >= 0 && s->subs > 0 && f_come_on(g, k, f, b);
            int in = from_bench ? b : f;
            s->p[in].role = R_GK, s->p[in].slot = (uint8_t)slot;
        }
    }
    f_weigh(g, k);
}
static void f_foul(struct play *g, int k)       /* side k fouls */
{
    static const uint8_t who[ROLES] = { 1, 10, 10, 13, 7, 7, 14, 7 };
    struct side *s = &g->s[k];
    int i = f_someone(s, who, -1, -1);
    if (i < 0)
        return;
    const struct man *m = f_man(&s->p[i]);
    s->fouls++;
    int nasty = m->temper + (s->hard == 2 ? 30 : s->hard == 0 ? -25 : 0);
    if ((int)rnd(1000) < 6 + nasty / 10) {
        s->p[i].off = 2, s->p[i].mark -= 25;
        f_event(g, k, EV_RED, 0, i, -1);
        f_goes_off(g, k, i);
    } else if ((int)rnd(1000) < 62 + nasty * 13 / 10) {
        if (s->p[i].yellow) {
            if (pc(45)) {               /* referees think twice */
                s->p[i].off = 1, s->p[i].mark -= 20;
                f_event(g, k, EV_RED, 1, i, -1);
                f_goes_off(g, k, i);
            }
        } else {
            s->p[i].yellow = 1, s->p[i].mark -= 3;
            f_event(g, k, EV_YELLOW, 0, i, -1);
        }
    }
    struct side *o = &g->s[!k];
    if ((int)rnd(1000) < 22) {          /* and somebody stays down */
        static const uint8_t hit[ROLES] = { 2, 8, 8, 9, 11, 11, 11, 12 };
        int v = f_someone(o, hit, -1, -1);
        if (v >= 0) {
            o->p[v].mark -= 2;
            f_event(g, !k, EV_HURT, 0, v, i);
            W.man[o->p[v].man].hurt = 1;        /* f_after says for how long */
            f_goes_off(g, !k, v);
        }
    }
}
static void f_scored(struct play *g, int k, int who, int help, int kind, int how)
{
    struct side *s = &g->s[k], *o = &g->s[!k];
    g->score[k]++;
    s->p[who].goals++, f_mark(s, who, 11);
    if (help >= 0)
        s->p[help].helps++, f_mark(s, help, 7);
    f_mark(o, f_keeper(o), -4);
    for (int i = 0; i < 16; i++) {
        if (i < s->n && f_on(&s->p[i]))
            f_mark(s, i, 1);
        if (i < o->n && f_on(&o->p[i]))
            f_mark(o, i, f_line(o->p[i].role) == 1 ? -4 : -1);
    }
    f_event(g, k, kind, how, who, help);
}
static void f_chance(struct play *g, int k)
{
    static const uint8_t often[HOWS] = { 20, 24, 16, 20, 10, 5, 4, 1 };
    static const uint16_t good[HOWS] = { 172, 104, 134, 44, 90, 78, 170, 760 };   /* of 100; of 1000 */
    static const uint8_t runs[ROLES] = { 0, 3, 3, 2, 17, 17, 14, 50 }, heads[ROLES] = { 0, 2, 2, 8, 8, 8, 9, 50 }, corner[ROLES] = { 0, 2, 2, 34, 6, 6, 10, 34 }, far[ROLES] = { 0, 6, 6, 4, 20, 20, 32, 18 },
                         gives[ROLES] = { 1, 12, 12, 4, 26, 26, 24, 16 }, crosses[ROLES] = { 0, 20, 20, 0, 38, 38, 8, 5 };
    struct side *s = &g->s[k], *o = &g->s[!k];
    int how = 0, r = (int)rnd(100), who, help = -1;
    int off[HOWS];
    memcpy(off, (int[HOWS]){ often[0], often[1], often[2], often[3], often[4], often[5], often[6], often[7] }, sizeof off);
    if (s->style == 2)
        off[H_CROSS] += 8, off[H_THROUGH] -= 8;
    else if (s->style == 1)
        off[H_THROUGH] += 5, off[H_CROSS] -= 5;
    while (how < HOWS - 1 && (r -= off[how]) >= 0)
        how++;
    if (how == H_PENALTY && pc(12))
        how = H_SCRAMBLE;
    if (how == H_PENALTY) {
        who = f_kicker(s, s->pens, SHOT);
        if (who < 0)
            return;
        f_event(g, k, EV_PEN, how, who, -1);
        s->shots++;
        int nerve = f_man(&s->p[who])->sk[SHOT] + f_man(&s->p[who])->steady / 6 + d_able(f_man(&s->p[who]), AB_NERVE) * 3 / 2;
        if ((int)rnd(1000) < lim(690 + nerve - o->gk / 12, 560, 860))
            s->target++, f_scored(g, k, who, -1, EV_PEN_GOAL, how);
        else
            f_mark(s, who, -12), f_mark(o, f_keeper(o), 12), f_event(g, k, EV_PEN_MISS, how, who, f_keeper(o));
        return;
    }
    if (how == H_FREE)
        who = f_kicker(s, s->frees, SHOT);
    else
        who = f_someone(s, how == H_CROSS ? heads : how == H_CORNER ? corner : how == H_LONG ? far : runs, how == H_CROSS || how == H_CORNER ? HEAD : how == H_DRIBBLE ? SKIL : SHOT, -1);
    if (who < 0)
        return;
    if (how == H_CORNER)
        s->corner++, help = f_kicker(s, s->corners, PASS);
    else if (how == H_CROSS || how == H_THROUGH || (how == H_LONG && pc(50)) || (how == H_SCRAMBLE && pc(50)))
        help = f_someone(s, how == H_CROSS ? crosses : gives, PASS, who);
    if (help == who)
        help = -1;
    const struct man *m = f_man(&s->p[who]);
    int keep = f_keeper(o), aim = how == H_CROSS || how == H_CORNER ? (m->sk[HEAD] * 2 + m->sk[SHOT]) / 3 : how == H_DRIBBLE ? (m->sk[SHOT] * 2 + m->sk[SKIL]) / 3 : m->sk[SHOT];
    if (o->trap && how == H_THROUGH && pc(38)) {
        f_event(g, k, EV_OFFSIDE, how, who, help);
        return;
    }
    int level = (s->att + o->def) / 20, odds = good[how] * (aim * 10 + s->p[who].mark / 2 + 400) / (MAX(level * 10, 200) + 400);
    int gk = keep >= 0 ? f_now(o, &o->p[keep]) : 60;
    odds = odds * (level * 10 + 400) / (gk + 400);
    s->shots++;
    if (help >= 0)
        f_mark(s, help, 1);
    if ((int)rnd(1000) < lim(odds, 5, 640)) {
        s->target++, f_scored(g, k, who, help, EV_GOAL, how);
        return;
    }
    r = (int)rnd(100);
    int on = 30 + aim / 4;
    if (r < on) {
        s->target++;
        f_mark(s, who, 1), f_mark(o, keep, 4);
        f_event(g, k, EV_SAVE, how, who, keep);
        if (pc(35))
            s->corner++, f_event(g, k, EV_CORNER, 0, f_kicker(s, s->corners, PASS), -1);
    } else if (r < on + 3) {
        f_event(g, k, EV_POST, how, who, -1);
    } else if (r < on + 18) {
        static const uint8_t back[ROLES] = { 0, 22, 22, 40, 4, 4, 9, 1 };
        int b = f_someone(o, back, TACK, -1);
        f_mark(o, b, 3);
        f_event(g, k, EV_BLOCK, how, who, b);
        if (pc(30))
            s->corner++;
    } else {
        f_mark(s, who, how == H_LONG ? -1 : -3);
        f_event(g, k, EV_WIDE, how, who, -1);
    }
}
static void f_think(struct play *g, int k)      /* a manager who is not the user, or an assistant who may */
{
    struct side *s = &g->s[k];
    int lead = g->score[k] - g->score[!k], m = g->minute;
    if (!s->human) {
        int was = s->bold;
        if (m >= 80)
            s->bold = lead < 0 ? 2 : lead == 1 ? 0 : s->bold;
        else if (m >= 60 && lead < 0)
            s->bold = MIN(s->bold + 1, 2);
        if (s->bold != was)
            f_weigh(g, k);
    }
    if (m < 58 || s->subs <= 0 || !pc(m > 75 ? 16 : 9))
        return;
    int worst = -1, w = 9999;           /* whoever has least left */
    for (int i = 0; i < s->n; i++) {
        const struct player *p = &s->p[i];
        if (!f_on(p) || p->role == R_GK || p->came)
            continue;
        int v = p->puff + p->mark * 4 + (p->yellow ? -60 : 0);
        if (v < w)
            w = v, worst = i;
    }
    if (worst < 0 || (w > 640 && m < 78))
        return;
    int b = f_from_bench(s, s->p[worst].role);
    if (b >= 0 && f_at(f_man(&s->p[b]), s->p[worst].role) * 10 > f_now(s, &s->p[worst]) - 90)
        f_come_on(g, k, worst, b);
}
static void f_tire(struct side *s, int heavy)
{
    for (int i = 0; i < s->n; i++) {
        struct player *p = &s->p[i];
        if (!f_on(p))
            continue;
        int cost = p->role == R_GK ? 10 : (s->human && d_told(p->slot) % 2 ? 56 : 52) - f_man(p)->sk[STAM] * 28 / 100 + (s->style == 4 ? 9 : 0) + heavy;
        p->puff = (int16_t)MAX(p->puff - cost / 10 - ((int)rnd(10) < cost % 10), 150);
    }
}
static void f_shoot(struct play *g)             /* one kick of a shoot-out */
{
    int k = g->kicked & 1, turn = g->kicked / 2;
    struct side *s = &g->s[k], *o = &g->s[!k];
    int order[16], n = 0;
    for (int i = 0; i < s->n; i++)
        if (f_on(&s->p[i]))
            order[n++] = i;
    for (int i = 1; i < n; i++)
        for (int j = i; j && f_man(&s->p[order[j]])->sk[SHOT] > f_man(&s->p[order[j - 1]])->sk[SHOT]; j--) {
            int x = order[j];
            order[j] = order[j - 1], order[j - 1] = x;
        }
    int who = n ? order[turn % n] : 0, nerve = n ? f_man(&s->p[who])->sk[SHOT] + f_man(&s->p[who])->steady / 2 : 40;
    bool in = (int)rnd(1000) < lim(640 + nerve - o->gk / 12, 500, 870);
    g->kicks[k] = (int8_t)(g->kicks[k] + in), g->kicked++;
    f_event(g, k, in ? EV_SHOOT_IN : EV_SHOOT_OUT, 0, who, f_keeper(o));
    int left0 = MAX(5 - (g->kicked + 1) / 2, 0), left1 = MAX(5 - g->kicked / 2, 0), d = g->kicks[0] - g->kicks[1];
    if (g->kicked < 10 ? d > left1 || -d > left0 : !(g->kicked & 1) && d)
        g->half = OVER, f_event(g, d < 0, EV_FULL, 0, -1, -1);
}
static void f_minute(struct play *g)            /* a minute goes by; g->half is OVER at the end */
{
    if (g->half == OVER)
        return;
    if (g->half == SHOOTOUT) {
        f_shoot(g);
        return;
    }
    if (g->minute == 0)
        f_event(g, 0, EV_KICK, 0, -1, -1);
    g->minute++;
    if (g->minute % 5 == 0)
        f_weigh(g, 0), f_weigh(g, 1);
    int heavy = g->weather == WX_HOT ? 7 : g->weather == WX_POUR || g->weather == WX_SNOW ? 5 : 0;
    f_tire(&g->s[0], heavy), f_tire(&g->s[1], heavy);
    int64_t h = g->s[0].mid + 200, a = g->s[1].mid + 200;
    h *= h, a *= a;
    int k = (int)rnd(1000) >= (int)(h * 1000 / (h + a));
    g->s[k].ball++;
    struct side *s = &g->s[k], *o = &g->s[!k];
    int odds = 248 * f_pow15(s->att + 250, o->def + 250) / 256;
    if (g->score[k] > g->score[!k] + 2)
        odds = odds * (g->score[k] > g->score[!k] + 4 ? 2 : 3) / 4;       /* the game is won */
    if ((int)rnd(1000) < lim(odds, 20, 480))
        f_chance(g, k);
    if (pc(13 + (g->s[!k].hard - 1) * 4 + g->derby * 4))
        f_foul(g, !k);
    if (pc(5))
        f_foul(g, k);
    for (int i = 0; i < 2; i++)
        if (!g->s[i].human || W.auto_subs)
            f_think(g, i);
    static const uint8_t ends[4] = { 45, 90, 105, 120 };
    if (g->minute < ends[g->half] + (g->half < 2 ? g->added : 0))
        return;
    if (g->half == FIRST_HALF) {
        g->half = SECOND_HALF, g->minute = 45, g->added = (int)rnd(4);
        f_event(g, 0, EV_HALF, 0, -1, -1);
        for (int i = 0; i < 2; i++)     /* a breather and a cup of tea */
            for (int j = 0; j < g->s[i].n; j++)
                g->s[i].p[j].puff = (int16_t)MIN(g->s[i].p[j].puff + 25, 1000);
    } else if (g->half == SECOND_HALF || g->half == EXTRA_TWO) {
        const struct game *f = &W.game[g->game];
        g->minute = ends[(int)g->half];
        if (!f_undecided(f, g->score[0], g->score[1])) {
            g->half = OVER, f_event(g, 0, EV_FULL, 0, -1, -1);
        } else if (g->half == SECOND_HALF) {
            g->half = EXTRA_ONE, f_event(g, 0, EV_EXTRA, 0, -1, -1);
        } else {
            g->half = SHOOTOUT, f_event(g, 0, EV_SHOOTOUT, 0, -1, -1);
        }
    } else {
        g->half = EXTRA_TWO;
    }
}

/* ---- before and after ---- */
static int f_gate(const struct game *g)         /* how many come: tens */
{
    static const uint8_t pull[COMPS] = { 100, 105, 70, 45, 105, 75, 40, 125, 105, 105, 135, 35 };
    const struct club *h = &W.club[g->home], *a = &W.club[g->away];
    bool neutral = g->flags & G_NEUTRAL, final = neutral && g->comp != C_PLAY && f_cup[g->comp].r && f_cup[g->comp].r[g->round].to == 1;
    int64_t n = h->fans;
    if (neutral)
        n = (int64_t)(h->fans + a->fans) * (final ? 24 : 15) / 10;
    n = n * pull[g->comp] / 100;
    n = n * (70 + h->mood * 6 / 10) / 100;
    n = n * lim(100 + (a->rep - h->rep) * 2, 85, 150) / 100;
    if (x_derby(g->home, g->away))
        n = n * 125 / 100;
    n = n * (93 + (int)rnd(15)) / 100;
    if (g->home == W.me && g->comp != C_FRIEND) {
        int fair = 5 + h->rep / 8;      /* pounds: what they think right */
        n = n * lim(100 - (W.ticket - fair) * 5, 25, 125) / 100;
    }
    int most = neutral ? (g->comp == C_SHIELD || g->comp == C_FA || g->comp == C_LC || (g->comp == C_PLAY && g->round / 2 != S1) ? 7900 : g->comp == C_SC || g->comp == C_SLC ? (final ? 5000 : 5000) : 6000) : h->holds * 10;
    return (int)lim((int)n, 8, most);
}
static bool f_side(struct side *s, int c, bool rest)
{
    const struct club *k = &W.club[c];
    memset(s, 0, sizeof *s);
    s->club = (uint8_t)c, s->subs = 3, s->captain = s->pens = s->frees = s->corners = -1;
    uint16_t pick[16];
    const uint16_t *from = pick;
    if (c == W.me) {
        const struct team *t = &W.team;
        s->shape = t->shape, s->style = t->style, s->bold = t->bold, s->hard = t->hard, s->trap = t->trap, s->human = 1;
        s->captain = (int8_t)t->captain, s->pens = (int8_t)t->pens, s->frees = (int8_t)t->frees, s->corners = (int8_t)t->corners;
        from = t->pick;
    } else {
        s->shape = k->shape, s->style = k->style, s->bold = k->bold, s->hard = k->hard;
        f_best_team(c, k->shape, pick, rest);
    }
    bool ok = true;
    int lead = c == W.me && s->captain >= 0 && from[s->captain] < MEN ? (d_able(&W.man[from[s->captain]], AB_LEAD) - 10) / 2 : 0;      /* a good captain lifts them all */
    s->n = (uint8_t)(11 + f_bench(c));
    for (int i = 0; i < 16; i++) {
        int m = from[i];
        bool there = m < MEN && W.man[m].club == c && f_able(&W.man[m]);
        s->p[i].man = (uint16_t)(there ? m : MEN);
        s->p[i].slot = i < 11 && there ? (uint8_t)i : 255;
        s->p[i].role = i < 11 ? f_shape[s->shape].at[i].role : 0;
        if (!there) {
            s->p[i].went = 1;
            ok = ok && i >= 11;
            s->p[i].man = (uint16_t)(f_nsquad[c] ? f_squad[c][0] : 0);
            continue;
        }
        const struct man *q = &W.man[m];
        s->p[i].puff = (int16_t)(q->fit * 10);
        s->p[i].mark = (int16_t)(bell(14 + (100 - q->steady) / 2) + (i == s->captain ? 4 : 0) + lead);  /* some days are better than others */
    }
    return ok;
}
static void f_start(struct play *g, int game, bool quick)
{
    const struct game *f = &W.game[game];
    memset(g, 0, sizeof *g);
    g->game = game, g->quick = quick, g->neutral = f->flags & G_NEUTRAL;
    g->weather = (uint8_t)x_weather(f), g->derby = x_derby(f->home, f->away) && f->comp != C_FRIEND;
    g->added = (int)rnd(3), g->gate = (uint16_t)f_gate(f);
    bool rest = f->comp == C_SHIELD || f->comp == C_CHALL || f->comp == C_FRIEND;
    f_side(&g->s[0], f->home, rest), f_side(&g->s[1], f->away, rest);
    f_weigh(g, 0), f_weigh(g, 1);
}
static int f_mark_of(const struct play *g, int k, int i)        /* out of ten, in tenths */
{
    const struct player *p = &g->s[k].p[i];
    const struct man *m = f_man(p);
    int level = (g->s[0].def + g->s[0].mid + g->s[1].def + g->s[1].mid) / 40, d = g->score[k] - g->score[!k];
    return lim(63 + p->mark / 2 + (f_at(m, p->role) - level) / 3 + lim(d, -3, 3) * 2 + (p->off ? -12 : 0) + (f_line(p->role) < 2 && !g->score[!k] ? 4 : 0), 30, 100);
}
static void f_after(struct play *g)             /* what a game does to those who played in it, and to the tables */
{
    struct game *f = &W.game[g->game];
    bool real = f->comp != C_FRIEND;
    f->h = (uint8_t)g->score[0], f->a = (uint8_t)g->score[1], f->ph = (uint8_t)g->kicks[0], f->pa = (uint8_t)g->kicks[1], f->gate = g->gate;
    if (g->minute > 100)
        f->flags |= G_ET;
    int best = -1, bk = 0, bi = 0;
    for (int k = 0; k < 2; k++) {
        struct side *s = &g->s[k];
        int d = g->score[k] - g->score[!k];
        for (int i = 0; i < s->n; i++) {
            struct player *p = &s->p[i];
            struct man *m = &W.man[p->man];
            bool began = i < 11 && p->puff > 0, played = began || p->came;
            if (!played) {
                if (i >= 11 && p->man < MEN && !p->went)
                    m->mood = (uint8_t)lim(m->mood - (rnd(3) == 0), 5, 100);
                continue;
            }
            int mark = f_mark_of(g, k, i);
            m->fit = (uint8_t)lim(MIN(p->puff, 1000) / 10, 15, 100);
            if (real) {
                began ? m->apps++ : m->subs++;
                m->marks = (uint16_t)(m->marks + mark), m->all_apps++;
                m->goals = (uint8_t)(m->goals + p->goals), m->helps = (uint8_t)(m->helps + p->helps), m->all_goals = (uint16_t)(m->all_goals + p->goals);
                if (f->comp == C_LEAGUE)
                    m->lgoals = (uint8_t)(m->lgoals + p->goals);
                if (mark > best)
                    best = mark, bk = k, bi = i;
                if (p->yellow) {
                    m->booked++, m->cards++;
                    if (m->cards % 5 == 0)
                        m->ban = (uint8_t)(m->ban + 2);         /* this game is taken off below */
                }
                if (p->off)
                    m->off++, m->ban = (uint8_t)(m->ban + (p->off == 2 ? 4 : 2));
            }
            m->form = (uint8_t)lim((m->form * 4 + lim((mark - 45) * 5 / 2, 0, 100)) / 5, 0, 100);
            m->mood = (uint8_t)lim(m->mood + (d > 0 ? 2 : d < 0 ? -2 : 0) + (began ? 1 : 0), 5, 100);
            if (m->hurt) {              /* for how long */
                int bad = (int)rnd(100);
                m->wound = (uint8_t)rnd(12);
                m->hurt = (uint8_t)(bad < 45 ? 1 + rnd(4) : bad < 80 ? 4 + rnd(9) : bad < 95 ? 10 + rnd(20) : 30 + rnd(40));
                if (s->club == W.me)
                    m->hurt = (uint8_t)MAX(m->hurt * (115 - W.staff[J_PHYSIO].good * 2) / 100, 1);
            }
        }
        for (int i = 0; real && i < f_nsquad[s->club]; i++) {   /* one game nearer to playing again */
            struct man *m = &W.man[f_squad[s->club][i]];
            m->ban = (uint8_t)MAX(m->ban - 1, 0);
        }
        struct club *c = &W.club[s->club];
        int gap = W.club[g->s[!k].club].rep - c->rep;
        if (real)
            c->mood = (uint8_t)lim(c->mood + (d > 0 ? 2 + (gap > 4) : d < 0 ? -2 - (gap < -4) - (d < -3) : 0), 5, 100);
    }
    if (best >= 0)
        W.man[g->s[bk].p[bi].man].best++;
    struct club *h = &W.club[f->home];
    if (real && !(f->flags & G_NEUTRAL))
        h->gate_n++, h->gate_sum += f->gate;
    f_settle(g->game);
}
