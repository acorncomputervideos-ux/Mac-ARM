#pragma once
/*
 * The match as it is seen (docs/DUNFERMLINE.md; made anew for 1.0). match.h
 * says what happened; here a move is made up that ends that way, and
 * played. Along the pitch x goes from 0 to 1000, across it y from 0 (the
 * far side) to 1000; heights are in tenths of a metre: a man is 18, the bar
 * 24. The men think twenty times a second; each time how things stand is
 * put by (struct still_), and what is drawn, sixty times a second, lies
 * between the last two. A replay is the same thing from further back.
 */
enum { V_WHISTLE, V_KICK, V_ROAR, V_GROAN, V_CLICK, V_CASH, V_NO, V_CLAP, V_LONG, V_PAPER, V_SOUNDS };
static void v_sound(int id);            /* the program's, or the test's */
static uint32_t v_seed = 12345;
static int vr(int n) { v_seed = v_seed * 1664525u + 1013904223u; return n > 0 ? (int)((v_seed >> 10) % (unsigned)n) : 0; }

enum { U = 64, REFS = 3, STILLS = 200 };  /* U: a man's place is in 64ths; STILLS: so many are kept */
enum { P_RUN, P_KICK, P_HEAD, P_SLIDE, P_DOWN, P_DIVE, P_UP, P_CARD, P_FLAG, P_HOLD, P_ALAS, P_KNEES };
enum { D_RIGHT = 0, D_NEAR = 2, D_LEFT = 4, D_AWAY = 6 };      /* eighths of a turn; the odd ones are between */
/* the pictures of them, in men.py's order; what is seen of a man is one of these, and how far through it he is */
enum { M_STAND, M_WALK, M_JOG, M_RUN, M_KICK, M_HEAD, M_SLIDE, M_DOWN, M_DIVE, M_READY, M_CARRY, M_UP, M_GLAD, M_WINGS, M_KNEES, M_ALAS, M_CARD, M_FLAG, M_SETS };
#define CYCLE(m) (((m) >= M_WALK && (m) <= M_RUN) || (m) == M_UP || (m) == M_WINGS)
struct sprite { int x, y, vx, vy, tx, ty; uint8_t pose, left, step, dir, placed, slow, all, gait, right; };      /* left: how long the pose lasts, of all; placed: he goes to tx, ty and waits; right: a keeper's dive is to that hand */
struct spot { int16_t x, y; uint8_t pose, step, dir, on; };    /* x, y in 16ths */
struct still_ { struct spot man[2][16], ref[REFS]; int16_t bx, by, bz; int8_t side, who; };
enum { A_PASS, A_RUN, A_SHOT, A_WAIT, A_SHOW, A_SET, A_FOUL, A_CARD };
enum { SET_CORNER = 1, SET_FREE, SET_PEN };
struct act { uint8_t kind, side, set, arc; int8_t who; int16_t x, y, z, frames; };
static struct {
    struct sprite man[2][16], ref[REFS];
    int bx, by, bz, fx, fy, fz;         /* the ball, and whence it was kicked */
    int lx, ly, tide, fall;              /* where play has been of late; tide: -64 to 64, who has had it; fall: how long the ball has been falling */
    int side, who;                      /* whose it is; who: -1 on its way */
    struct act act[16]; int nact, at, t, tell;          /* tell: what happened may be said once this act begins */
    bool ends, party, dead, hold, hands;        /* ends: they have changed over; dead: the ball waits for a kick; hold: no new pass is begun; hands: a keeper has it; one_way: a shoot-out, all at the same goal */
    int party_side, frame, want, chaser[2], fouled, one_way, saved;
    uint16_t on[2];                     /* who has been seen to be on the pitch */
    struct kit kits[2], keeper[2];
    int game, full, sky, wet;            /* full: of 100: how full the ground is; wet: how many drops */
    bool wind;
    struct still_ past[STILLS]; int npast, goal_at;
    int replay, replay_end, wipe;       /* in halves of a still; 0: none */
    int camx, camy;                     /* in 16ths of a dot of the screen */
    bool camera_set;
} field;
enum { SKY_DAY, SKY_NIGHT, SKY_RAIN, SKY_SNOW, SKY_FOG };
static const int8_t f_sin[32] = { 0, 12, 24, 36, 45, 53, 59, 63, 64, 63, 59, 53, 45, 36, 24, 12, 0, -12, -24, -36, -45, -53, -59, -63, -64, -63, -59, -53, -45, -36, -24, -12 };

static int way(int k) { return (k == 0) != field.ends ? 1 : -1; }       /* which way side k plays */
static int fwd(int k, int x) { return way(k) > 0 ? x : 1000 - x; }      /* x for side k: 0 its own goal */
static int far_(int dx, int dy)         /* how far, as x is measured: the pitch is two thirds as wide as long */
{
    dx = ABS(dx), dy = ABS(dy) * 2 / 3;
    return MAX(dx, dy) + MIN(dx, dy) * 3 / 8;
}
static bool is_on(const struct play *g, int k, int i) { return i >= 0 && i < g->s[k].n && (field.on[k] >> i & 1); }
static bool is_keeper(const struct play *g, int k, int i) { return g->s[k].p[i].role == R_GK && f_on(&g->s[k].p[i]); }
static void home_of(const struct play *g, int k, int i, int *x, int *y) /* where he belongs, with the ball where it is */
{
    const struct player *p = &g->s[k].p[i];
    int slot = p->slot < 11 ? p->slot : 0;
    const struct place *q = &f_shape[g->s[k].shape].at[slot];
    int ball = fwd(k, field.lx / U), side = way(k) > 0 ? field.ly / U : 1000 - field.ly / U, up, across, sway = f_sin[(field.frame / 6 + i * 7 + k * 3) & 31], roll = f_sin[(field.frame / 7 + i * 5 + k * 11) & 31];
    if (p->role != R_GK) {
        up = 70 + q->y * 8 + (ball - 500) * 48 / 100 + (k ? -field.tide : field.tide) * (p->role == R_FC ? 70 : 45) / 64;
        up += (g->s[k].bold == 2 ? 40 : g->s[k].bold == 0 ? -35 : 0) + sway / 4;
        across = 60 + q->x * 88 / 10;
        across += (side - across) / 5 + roll / 3;
    } else {
        up = 16 + lim((ball - 120) / 8, 0, 70), across = 500 + (side - 500) * (ball < 300 ? 9 : 5) / 100;
    }
    *x = fwd(k, lim(up, 12, 930)), *y = way(k) > 0 ? lim(across, 30, 970) : 1000 - lim(across, 30, 970);
}
static void stand(struct sprite *s, int x, int y) { s->x = s->tx = x * U, s->y = s->ty = y * U, s->vx = s->vy = 0, s->pose = P_RUN, s->left = 0; }
static void place(struct sprite *s, int x, int y) { s->tx = x * U, s->ty = y * U, s->placed = 1; }
static void strike(struct sprite *s, int pose, int frames) { s->pose = (uint8_t)pose, s->left = s->all = (uint8_t)frames; }
static const int16_t dir_x[8] = { 256, 181, 0, -181, -256, -181, 0, 181 }, dir_y[8] = { 0, 181, 256, 181, 0, -181, -256, -181 };
static int dir_of(int dx, int dy, int now)      /* which eighth that is, in yards and not in parts of the pitch; he stays at now if there is not much in it */
{
    int best = now, much = INT32_MIN;
    dx = dx / 4 * 105, dy = dy / 4 * 68;
    for (int k = 0; k < 8; k++) {
        int v = dx / 256 * dir_x[k] + dy / 256 * dir_y[k];
        v += k == now ? ABS(v) / 14 : 0;
        if (v > much)
            much = v, best = k;
    }
    return best;
}
static void turn(struct sprite *s, int to)      /* an eighth at a time */
{
    int d = (to - s->dir) & 7;
    if (d)
        s->dir = (uint8_t)((s->dir + (d <= 4 ? 1 : 7)) & 7);
}
static void face(struct sprite *s, int x, int y) { s->dir = (uint8_t)dir_of(x - s->x, y - s->y, s->dir); }
static void boot(struct sprite *s, bool head)   /* he is at it already, or starts where foot and ball meet */
{
    int pose = head ? P_HEAD : P_KICK;
    if (s->pose != pose)
        strike(s, pose, 10), s->left = 7;
}
static void keep_still(const struct play *g);
static void line_up(const struct play *g, int first)    /* for the kick-off, which is side first's */
{
    memset(field.man, 0, sizeof field.man), memset(field.ref, 0, sizeof field.ref);
    field.bx = field.by = field.lx = field.ly = 500 * U, field.bz = field.tide = 0, field.nact = field.at = field.t = 0;
    field.party = field.dead = field.hands = field.hold = false, field.who = -1, field.side = field.want = first, field.camera_set = false;
    int n = 0;
    for (int k = 0; k < 2; k++) {
        field.on[k] = 0;
        for (int i = 0; i < g->s[k].n; i++) {
            struct sprite *s = &field.man[k][i];
            int x, y;
            if (!f_on(&g->s[k].p[i]))
                continue;
            field.on[k] |= (uint16_t)(1 << i);
            home_of(g, k, i, &x, &y);
            int half = fwd(k, x);       /* everybody in his own half */
            half = half > 470 ? 470 - (half - 470) / 5 : half * 95 / 100;
            if (k != first && far_(half - 500, y - 500) < 95)
                half = 400;
            if (k == first && g->s[k].p[i].role == R_FC && n < 2) {
                half = n ? 485 : 492, y = n ? 560 : 497;
                if (!n)
                    field.who = i;
                n++;
            }
            stand(s, fwd(k, half), y), s->dir = way(k) > 0 ? D_RIGHT : D_LEFT;
        }
    }
    for (int i = 0; field.who < 0 && i < g->s[first].n; i++)
        if (f_on(&g->s[first].p[i]) && g->s[first].p[i].role != R_GK)
            field.who = i, stand(&field.man[first][i], fwd(first, 492), 497);
    stand(&field.ref[0], 455, 610), stand(&field.ref[1], 620, -14), stand(&field.ref[2], 380, 1016);
    field.ref[1].dir = D_NEAR, field.ref[2].dir = D_AWAY;
    keep_still(g), keep_still(g);
}
static void field_new(const struct play *g)
{
    memset(&field, 0, sizeof field);
    field.game = g->game;
    field.kits[0] = kit_of(g->s[0].club), field.kits[1] = change_of(g->s[1].club, field.kits[0]);
    field.keeper[0] = (struct kit){ 0, 8, 8, 5, 0 }, field.keeper[1] = (struct kit){ 0, 6, 6, 5, 0 };
    for (int k = 0; k < 2; k++)
        if (near_(field.kits[0].c1, field.keeper[k].c1) > 4 || near_(field.kits[1].c1, field.keeper[k].c1) > 4)
            field.keeper[k].c1 = field.keeper[k].c2 = k ? 11 : 10;
    const struct game *f = &W.game[g->game];
    int holds = f->flags & G_NEUTRAL ? 6000 : W.club[f->home].holds * 10, day = f_slot_day(f->slot);
    field.full = lim(g->gate * 100 / MAX(holds, 1), 4, 100);
    int wx = g->weather;                /* 1 January 1940 was a Monday */
    field.sky = wx == WX_SNOW ? SKY_SNOW : wx == WX_RAIN || wx == WX_POUR ? SKY_RAIN : wx == WX_FOG ? SKY_FOG : day % 7 < 5 ? SKY_NIGHT : SKY_DAY;
    field.wet = wx == WX_POUR ? 300 : 170, field.wind = wx == WX_WIND;
    line_up(g, vr(2));
}
static const char *weather(const struct play *g) { return field.sky == SKY_NIGHT && g->weather == WX_FINE ? "A clear night" : x_weather_[g->weather % WEATHERS]; }
static bool field_busy(void) { return field.at < field.nact; }
static int somebody(const struct play *g, int k, int from, int to, int but)     /* on the pitch, with a role between those */
{
    int n = 0, pick = -1;
    for (int i = 0; i < g->s[k].n; i++)
        if (f_on(&g->s[k].p[i]) && is_on(g, k, i) && i != but && g->s[k].p[i].role >= from && g->s[k].p[i].role <= to && vr(++n) == 0)
            pick = i;
    return pick;
}
static int nearest(const struct play *g, int k, int x, int y, int but)  /* of side k's men to x, y (in 64ths); not the keeper */
{
    int best = -1, v = 1 << 30;
    for (int i = 0; i < g->s[k].n; i++) {
        const struct sprite *s = &field.man[k][i];
        if (i == but || !is_on(g, k, i) || !f_on(&g->s[k].p[i]) || g->s[k].p[i].role == R_GK || s->pose == P_DOWN)
            continue;
        int d = far_(s->x - x, s->y - y);
        if (d < v)
            v = d, best = i;
    }
    return best;
}

/* ---- making up a move: acts one after another, each with time enough for those in it to get there ---- */
static struct act *add_act(int kind, int side, int who, int x, int y, int z, int frames, int arc)
{
    static struct act none;
    struct act *a = field.nact < 16 ? &field.act[field.nact++] : &none;
    *a = (struct act){ (uint8_t)kind, (uint8_t)side, 0, (uint8_t)arc, (int8_t)who, (int16_t)x, (int16_t)y, (int16_t)z, (int16_t)MAX(frames, 1) };
    return a;
}
static void pass_to(int k, int i, int x, int y, int z, int arc)
{
    if (!field.nact && (field.bx < 0 || field.bx > 1000 * U) && ABS(field.by - 500 * U) < 116 * U)      /* it lies behind a goal: round the net, not through it */
        add_act(A_PASS, k, -1, field.bx < 0 ? 6 : 994, field.by < 500 * U ? 384 : 616, 0, 12, 0);
    int fx = field.bx / U, fy = field.by / U, all = 0, mx = field.man[k][MAX(i, 0)].x / U, my = field.man[k][MAX(i, 0)].y / U, from = 0, holder = field.who, side = field.side;
    for (int n = field.at; n < field.nact; n++) {
        const struct act *a = &field.act[n];
        all += a->frames, fx = a->x, fy = a->y;
        if (a->kind == A_PASS || a->kind == A_RUN)
            holder = a->who, side = a->side;
        if (a->who == i && a->side == k)
            mx = a->x, my = a->y, from = all;
    }
    int d = far_(fx - x, fy - y), frames = lim(d / (arc > 30 ? 15 : 17), 5, 34), need = i < 0 ? 0 : far_(mx - x, my - y) / 6 + 2, slack = all - from + frames;
    if (need > slack) {                 /* whoever has it takes it on a little, and waits for the run */
        int pad = MIN(need - slack, 40);
        struct act *last = field.nact ? &field.act[field.nact - 1] : 0;
        if (last && (last->kind == A_RUN || last->kind == A_WAIT))
            last->frames = (int16_t)(last->frames + pad);
        else if (holder >= 0 && !field.dead)
            add_act(A_RUN, side, holder, lim(fx + way(side) * pad * 2, 30, 970), lim(fy + (fy < 500 ? pad : -pad), 30, 970), 0, pad, 0);
        else
            add_act(A_WAIT, side, holder, fx, fy, 0, pad, 0);
    }
    add_act(A_PASS, k, i, x, y, z, frames, arc);
}
static void run_to(int k, int i, int x, int y)
{
    int n = field.nact, fx = n ? field.act[n - 1].x : field.bx / U, fy = n ? field.act[n - 1].y : field.by / U;
    add_act(A_RUN, k, i, x, y, 0, far_(fx - x, fy - y) / 5 + 2, 0);
}
static void field_idle(const struct play *g)    /* the ball goes about; field.want: who should have it */
{
    if (field_busy() || field.dead || field.party || field.hold)
        return;
    field.nact = field.at = field.t = 0;
    int k = field.side, h = field.who;
    if (h < 0 || !is_on(g, k, h) || !f_on(&g->s[k].p[h])) {     /* nobody's: the nearest */
        bool out = field.bx < 10 * U || field.bx > 990 * U;
        if (out) {                      /* a goal kick: the keeper of that end has it back, and kicks it to whose turn it is */
            k = (field.bx < 500 * U) == (way(0) > 0) ? 0 : 1, h = f_keeper(&g->s[k]);
            if (h >= 0 && is_on(g, k, h)) {
                pass_to(k, h, fwd(k, 45), field.by < 500 * U ? 425 : 575, 0, 20);
                return;
            }
        }
        k = field.want, h = nearest(g, k, field.bx, field.by, -1);
        if (h >= 0)
            pass_to(k, h, lim((field.bx + field.man[k][h].x) / 2 / U, 20, 980), lim((field.by + field.man[k][h].y) / 2 / U, 20, 980), 0, 0);
        return;
    }
    const struct sprite *s = &field.man[k][h];
    int x = s->x / U, y = s->y / U;
    if (g->s[k].p[h].role == R_GK) {    /* the keeper clears it */
        int to = somebody(g, field.want, R_MR, R_FC, h);
        if (to < 0)
            return;
        add_act(A_RUN, k, h, fwd(k, 70), y, 0, 14, 0);
        pass_to(field.want, to, fwd(k, 480 + vr(140)), 250 + vr(500), 0, 90);
        return;
    }
    if (field.want != k) {              /* it is lost: a tackle, or a pass that somebody reads */
        int o = nearest(g, !k, s->x, s->y, -1);
        if (o < 0)
            return;
        const struct sprite *q = &field.man[!k][o];
        if (far_(q->x - s->x, q->y - s->y) < 90 * U && vr(3)) {
            run_to(k, h, lim(x + way(k) * 20, 30, 970), y);
            add_act(A_PASS, !k, o, lim(x + way(k) * 34, 30, 970), lim(y + vr(60) - 30, 30, 970), 0, 6, 0)->set = 1;
        } else {
            pass_to(!k, o, lim((q->x / U * 3 + x) / 4, 30, 970), lim((q->y / U * 3 + y) / 4, 30, 970), 0, 0);
        }
        return;
    }
    if (vr(5)) {
        int step = 24 + vr(50), nx = fwd(k, lim(fwd(k, x) + step, 60, 800));
        run_to(k, h, nx, lim(y + vr(120) - 60, 50, 950));
        x = field.act[0].x, y = field.act[0].y;
    }
    int best = -1, v = -1000;
    for (int i = 0; i < g->s[k].n; i++) {
        const struct sprite *q = &field.man[k][i];
        if (i == h || !is_on(g, k, i) || !f_on(&g->s[k].p[i]) || (g->s[k].p[i].role == R_GK && vr(12)))
            continue;
        int d = far_(q->x / U - x, q->y / U - y), up = fwd(k, q->x / U) - fwd(k, x), w = vr(110) - ABS(d - 170) / 3 + lim(up, -120, 120) / 3;
        if (d > 80 && d < 480 && w > v)
            v = w, best = i;
    }
    if (best < 0)
        return;
    const struct sprite *q = &field.man[k][best];
    int d = far_(q->x / U - x, q->y / U - y), lead = MIN(d / 17, 16);
    pass_to(k, best, lim((q->x + q->vx * lead) / U + way(k) * 14, 30, 970), lim((q->y + q->vy * lead) / U, 30, 970), 0, d > 300 ? 70 : vr(6) ? 0 : 30);
}
static bool on_spot(const struct event *e) { return e->kind == EV_PEN_GOAL || e->kind == EV_PEN_MISS || e->kind == EV_SHOOT_IN || e->kind == EV_SHOOT_OUT; }
static void arrange(const struct play *g, const struct act *a)  /* everybody to his place for a corner, a free kick, a penalty */
{
    int k = a->side, w = field.one_way ? field.one_way : way(k), n[2] = { 0, 0 };
#define X_(v) (w > 0 ? (v) : 1000 - (v))
    for (int j = 0; j < 2; j++)
        for (int i = 0; i < g->s[j].n; i++) {
            struct sprite *s = &field.man[j][i];
            int role = g->s[j].p[i].role, c = n[j];
            if (!is_on(g, j, i))
                continue;
            if (role == R_GK && f_on(&g->s[j].p[i])) {
                j == k ? place(s, X_(field.one_way ? 960 : 180), field.one_way ? 780 : 500) : place(s, X_(990), 500);
                continue;
            }
            n[j]++;
            if (a->set == SET_PEN && field.one_way)       /* shoot-out: they wait in the middle */
                place(s, X_(c % 2 ? 505 : 485) + c * 4, (j ? 240 : 560) + c * 22);
            else if (a->set == SET_PEN)
                place(s, X_(790 - (c * 5 + j * 3) % 7 * 7), 190 + (c * 2 + j) * 28);
            else if (a->set == SET_CORNER) {
                if (j == k ? c < 6 : c < 8)
                    place(s, X_((j == k ? 895 : 935) + (c * 7 + j * 4) % 9 * 5), 350 + (c * 5 + j * 2) % 9 * 36);
                else
                    place(s, X_(j == k ? 640 + c * 6 : 700), 200 + c * 60);
            } else if (j != k && c < 4)                 /* the wall */
                place(s, a->x + w * 82, a->y + (500 - a->y) / 3 - 42 + 27 * c);
            else
                place(s, X_((j == k ? 850 : 880) + (c * 7) % 5 * 8), 230 + (c * 5 + j * 3) % 11 * 52);
        }
    if (a->who >= 0)
        place(&field.man[k][a->who], a->x - w * (a->set == SET_CORNER ? -4 : 46), a->y + (a->set == SET_CORNER ? (a->y > 500 ? 26 : -26) : 12));
    place(&field.ref[0], X_(a->set == SET_FREE ? 770 : 860), a->y > 500 ? 330 : 690);
#undef X_
}
static void field_move(const struct play *g, const struct event *e)     /* a move that ends as e says */
{
    int k = e->side, who = e->who, help = e->who2;
    bool pen = on_spot(e), in = e->kind == EV_GOAL || e->kind == EV_PEN_GOAL || e->kind == EV_SHOOT_IN;
    if (who < 0)
        return;
    field.one_way = e->kind == EV_SHOOT_IN || e->kind == EV_SHOOT_OUT ? 1 : 0;
    int w = field.one_way ? field.one_way : way(k), goal = w > 0 ? 1000 : 0;
    if (e->kind == EV_SAVE || e->kind == EV_BLOCK || pen || (help >= 0 && !is_on(g, k, help)))
        help = -1;
    field.nact = field.at = field.t = 0, field.hands = false;
#define X_(v) (w > 0 ? (v) : 1000 - (v))
    int side = vr(2), sx = 880, sy = 420 + vr(160), wing = side ? 920 : 80;
    bool header = false;
    if (field.who < 0 && !field.dead)
        field.who = nearest(g, field.side, field.bx, field.by, -1);
    if (pen) {
        field.dead = true, field.who = who, field.side = k;
        if (field.one_way)                /* he has walked up already */
            field.bx = X_(890) * U, field.by = 500 * U, field.bz = 0, stand(&field.man[k][who], X_(800), 500), keep_still(g);
        add_act(A_SET, k, who, X_(890), 500, 0, field.one_way ? 24 : 40, 0)->set = SET_PEN;
        add_act(A_RUN, k, who, X_(882), 505, 0, 10, 0);
        sx = 890, sy = 500;
    } else if (e->how == H_CORNER) {
        int c = help >= 0 ? help : somebody(g, k, R_MR, R_MC, who), y = side ? 994 : 6;
        if (c < 0)
            c = who;
        pass_to(k, c, X_(840), side ? 860 : 140, 0, 30);
        run_to(k, c, X_(925), side ? 890 : 110);
        add_act(A_SHOT, !k, -2, X_(1022), side ? 800 : 200, 4, 9, 10);          /* put behind */
        add_act(A_PASS, k, -1, X_(996), y, 0, 20, 0);
        add_act(A_SET, k, c, X_(996), y, 0, 30, 0)->set = SET_CORNER;
        sx = 935, sy = 430 + vr(140), header = true;
        add_act(A_PASS, k, who, X_(sx), sy, 19, 22, 75);
    } else if (e->how == H_FREE) {
        int v = help >= 0 ? help : somebody(g, k, R_MR, R_FC, who);
        sx = 780, sy = 330 + vr(340);
        if (v < 0)
            v = who;
        pass_to(k, v, X_(sx - 70), sy, 0, 0);
        run_to(k, v, X_(sx), sy);
        add_act(A_FOUL, k, v, X_(sx), sy, 0, 26, 0);
        add_act(A_SET, k, who, X_(sx), sy, 0, 36, 0)->set = SET_FREE;
        add_act(A_RUN, k, who, X_(sx - 8), sy + 4, 0, 10, 0);
    } else {
        int m = somebody(g, k, R_DR, R_MC, who);
        if (m >= 0 && m != help)
            pass_to(k, m, X_(440 + vr(120)), 250 + vr(500), 0, 0), run_to(k, m, X_(580 + vr(40)), 300 + vr(400));
        switch (e->how) {
        case H_CROSS:
            sx = 925, sy = 430 + vr(140), header = true;
            if (help < 0)
                help = m >= 0 ? m : who;
            pass_to(k, help, X_(730), wing, 0, 40);
            run_to(k, help, X_(895), wing);
            pass_to(k, who, X_(sx), sy, 19, 65);
            break;
        case H_DRIBBLE:
            pass_to(k, who, X_(640), side ? 700 : 300, 0, 0);
            run_to(k, who, X_(730), side ? 580 : 420), run_to(k, who, X_(790), side ? 670 : 330), run_to(k, who, X_(840), side ? 590 : 410);
            sx = 878, sy = side ? 540 : 460;
            run_to(k, who, X_(sx), sy);
            break;
        case H_LONG:
            sx = 740 + vr(40), sy = 300 + vr(400);
            pass_to(k, who, X_(sx - 45), sy, 0, 0);
            run_to(k, who, X_(sx), sy);
            break;
        case H_SCRAMBLE:
            sx = 952, sy = 450 + vr(100);
            pass_to(k, help >= 0 ? help : who, X_(840), side ? 760 : 240, 0, 0);
            pass_to(k, who, X_(925), 500 + (side ? 70 : -70), 0, 24);
            run_to(k, who, X_(sx), sy);
            break;
        default:
            if (help >= 0)
                pass_to(k, help, X_(650), 300 + vr(400), 0, 0), run_to(k, help, X_(700), 380 + vr(240));
            pass_to(k, who, X_(815), sy, 0, 0);
            run_to(k, who, X_(sx), sy);
            break;
        }
    }
    /* the end of it */
    if (e->kind == EV_OFFSIDE) {        /* the flag, as the ball reaches him */
        while (field.nact > 1 && field.act[field.nact - 1].kind != A_PASS)
            field.nact--;
        field.tell = field.nact;
        const struct act a = field.act[field.nact - 1];
        add_act(A_WAIT, k, who, a.x, a.y, 0, 34, 0)->set = 9;
        return;
    }
    int out = w, y = in ? (vr(2) ? 458 + vr(16) : 526 + vr(16)) : 474 + vr(52), fr = lim((1000 - sx) / 17, 5, 15), z = header ? 4 + vr(12) : 1 + vr(19);
    if (header)
        fr += 2;
    field.tell = field.nact + 1, field.saved = 0;
    if (in) {
        add_act(A_SHOT, k, who, goal + out * 13, y, z, fr, e->how == H_FREE ? 26 : 0);
        add_act(A_SHOW, k, who, goal + out * 13, y, 0, field.one_way ? 26 : 74, 0);
    } else if (e->kind == EV_SAVE || e->kind == EV_PEN_MISS || e->kind == EV_SHOOT_OUT) {
        field.saved = 1;
        add_act(A_SHOT, k, who, goal - out * 14, y, z / 2 + 3, fr, e->how == H_FREE ? 26 : 0);
        add_act(A_WAIT, !k, f_keeper(&g->s[!k]), goal - out * 14, y, 9, 28, 0)->set = 8;
    } else if (e->kind == EV_POST) {
        int d = nearest(g, !k, X_(880) * U, 500 * U, -1);
        add_act(A_SHOT, k, who, goal, vr(2) ? 446 : 554, 6 + vr(14), fr, 0);
        add_act(A_SHOT, !k, -2, goal - out * 90, 400 + vr(200), 0, 10, 14);
        add_act(A_PASS, !k, d, goal - out * 150, 300 + vr(400), 0, 12, 0);
    } else if (e->kind == EV_BLOCK) {
        int mx = X_((sx + 1000) / 2 - 20), my = (sy + 500) / 2, d = e->who2 >= 0 && is_on(g, !k, e->who2) ? e->who2 : nearest(g, !k, mx * U, my * U, -1);
        if (d >= 0)
            place(&field.man[!k][d], mx, my);
        add_act(A_SHOT, k, who, mx - out * 6, my, 3, 6, 0)->set = (uint8_t)(d + 1);
        add_act(A_SHOT, !k, -2, X_(760), vr(2) ? 200 : 800, 0, 16, 46);
    } else {
        bool over = vr(2);
        add_act(A_SHOT, k, who, goal + out * 46, over ? 470 + vr(60) : vr(2) ? 370 + vr(50) : 580 + vr(50), over ? 38 + vr(20) : 3, fr + 2, 0);
        int by = field.act[field.nact - 1].y;
        add_act(A_WAIT, !k, -1, goal + out * 46, 500, 0, 24, 0)->set = 7;
        by = (over ? vr(2) : by < 500) ? 384 : 616;     /* a boy behind the goal rolls it round the side of the net */
        add_act(A_PASS, !k, -1, goal - out * 6, by, 0, over ? 18 : 10, 0);
        add_act(A_PASS, !k, f_keeper(&g->s[!k]), X_(955), by < 500 ? 425 : 575, 0, 16, 20);      /* and it is thrown back for the goal kick */
    }
#undef X_
}
static void field_foul(const struct play *g, const struct event *e)     /* a yellow card, a red one, or somebody hurt */
{
    int k = e->kind == EV_HURT ? !e->side : e->side, i = e->kind == EV_HURT ? e->who2 : e->who, v = e->kind == EV_HURT ? e->who : -1, x, y;
    field.nact = field.at = field.t = 0, field.hands = false, field.one_way = 0;
    if (v < 0 || !is_on(g, !k, v))
        v = field.side != k && field.who >= 0 && !is_keeper(g, !k, field.who) ? field.who : nearest(g, !k, field.bx, field.by, -1);
    if (i < 0 || v < 0 || !is_on(g, k, i))
        return;
    x = lim(field.man[!k][v].x / U, 90, 910), y = lim(field.man[!k][v].y / U, 90, 910);
    if (field.who != v || field.side == k)
        pass_to(!k, v, x, y, 0, 0);
    int need = far_(field.man[k][i].x / U - x, field.man[k][i].y / U - y) / 6 + 4, have = field.nact ? field.act[field.nact - 1].frames : 0;
    add_act(A_RUN, !k, v, lim(x + way(!k) * 40, 60, 940), y, 0, lim(need - have, 10, 60), 0);
    x = field.act[field.nact - 1].x;
    add_act(A_FOUL, !k, v, x, y, 0, 24, 0)->set = (uint8_t)(i + 1);
    field.tell = field.nact;
    add_act(A_CARD, k, i, x, y, 0, e->kind == EV_HURT ? 34 : 40, 0)->set = e->kind == EV_HURT ? 0 : e->kind == EV_RED ? 2 : 1;
}
static void field_award(int k, int who)     /* he is brought down in the area */
{
    field.nact = field.at = field.t = 0, field.hands = false, field.one_way = 0;
    pass_to(k, who, fwd(k, 800), 440 + vr(120), 0, 0), run_to(k, who, fwd(k, 885), 420 + vr(160));
    const struct act a = field.act[field.nact - 1];
    field.tell = field.nact, add_act(A_FOUL, k, who, a.x, a.y, 0, 34, 0);
}
static void field_sync(const struct play *g)    /* those on the pitch are those who are playing */
{
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < 16; i++) {
            bool on = i < g->s[k].n && f_on(&g->s[k].p[i]);
            if (on && !(field.on[k] >> i & 1))
                stand(&field.man[k][i], k ? 515 : 485, -18);
            field.on[k] = (uint16_t)((field.on[k] & ~(1 << i)) | on << i);
        }
}
static void field_over(const struct play *g)    /* whatever it was is over: the ball is somebody's */
{
    field.party = field.dead = field.hold = false, field.one_way = 0, field.nact = field.at = field.t = 0;
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < 16; i++)
            field.man[k][i].placed = 0;
    field_sync(g);
    field.ref[0].placed = 0;
}
static void field_change(const struct play *g, int k, int on, int off)  /* one off, one on, by the halfway line */
{
    (void)g;
    if (on < 0 || off < 0)
        return;
    if (!(field.on[k] >> on & 1))
        stand(&field.man[k][on], k ? 515 : 485, -18), field.man[k][on].dir = D_NEAR;
    field.on[k] = (uint16_t)((field.on[k] | 1 << on) & ~(1 << off));
    if (field.side == k && field.who == off)    /* he leaves it where it is, for the nearest */
        field.who = -1, field.want = k, field.hands = false, field.nact = field.at = field.t = 0;
}

/* ---- a twentieth of a second ---- */
static void go(struct sprite *s, int vx, int vy)        /* he can't turn on the spot */
{
    s->vx += (vx - s->vx) * 3 / 8, s->vy += (vy - s->vy) * 3 / 8;
    if (ABS(vx - s->vx) < 6)
        s->vx = vx;
    if (ABS(vy - s->vy) < 6)
        s->vy = vy;
}
static void towards(struct sprite *s, int tx, int ty, int most) /* and slows down as he gets there */
{
    int dx = tx - s->x, dy = ty - s->y, d = far_(dx, dy), v = MIN(most, d / 6);
    if (d < (s->slow ? 26 * U : 7 * U)) {
        s->slow = 1, go(s, 0, 0);
        return;
    }
    s->slow = 0, go(s, dx * v / d, dy * v / d);
}
static void moved(struct sprite *s)
{
    if (s->left && --s->left == 0)
        s->pose = P_RUN;
    if (s->pose == P_DOWN || s->pose == P_SLIDE)
        s->vx = s->vx * 13 / 16, s->vy = s->vy * 13 / 16;
    s->x += s->vx, s->y += s->vy;
    static const uint8_t pace[4] = { 20, 20, 27, 36 };  /* how far two steps take him */
    int v = far_(s->vx, s->vy), g = s->gait;
    s->gait = (uint8_t)(v < 12 ? 0 : v < (g > 1 ? 88 : 104) ? 1 : v < (g > 2 ? 230 : 262) ? 2 : 3);
    s->step = v < 12 ? 0 : (uint8_t)(s->step + v * 256 / (pace[s->gait] * U));
    if (s->pose != P_RUN && s->pose != P_UP)
        return;
    if (v > 40)
        turn(s, dir_of(s->vx * 16, s->vy * 16, s->dir));
    else if (v < 12 && field.frame % 3 == 0 && far_(field.bx - s->x, field.by - s->y) > 20 * U)
        turn(s, dir_of(field.bx - s->x, field.by - s->y, s->dir));      /* he watches the ball */
}
/* the nets are not to be run through: nobody gets over the line between the posts, nor in from the side or the back */
enum { POST_A = 436, POST_B = 564, NET_DEEP = 42 };
static bool in_net(const struct sprite *s)
{
    return s->y > POST_A * U && s->y < POST_B * U && ((s->x < 4 * U && s->x > -NET_DEEP * U) || (s->x > 996 * U && s->x < (1000 + NET_DEEP) * U));
}
static void kept_out(struct sprite *s, int wasx, int wasy)
{
    if (!in_net(s))
        return;
    if (wasx >= 4 * U && wasx <= 996 * U)
        s->x = s->x < 500 * U ? 4 * U : 996 * U, s->vx = 0;
    else if (wasy <= POST_A * U || wasy >= POST_B * U)
        s->y = wasy, s->vy = 0;
    else
        s->x = wasx, s->vx = 0;
}
/* what is to be seen of him */
static struct spot pictured(const struct sprite *s, int i, bool keeper, bool has)
{
    struct spot q = { (int16_t)(s->x / 4), (int16_t)(s->y / 4), M_STAND, 0, s->dir, 1 };
    int part = s->all ? 255 - s->left * 255 / s->all : 255;
    switch (s->pose) {
    case P_KICK: q.pose = M_KICK; break;
    case P_HEAD: q.pose = M_HEAD; break;
    case P_SLIDE: q.pose = M_SLIDE; break;
    case P_DOWN: q.pose = M_DOWN; break;
    case P_DIVE: q.pose = s->left > 4 ? M_DIVE : M_DOWN, part = MIN(part * 2, 255); break;        /* and up again */
    case P_KNEES: q.pose = M_KNEES, part = MIN(part * 4, 255); break;
    case P_ALAS: q.pose = M_ALAS, part = MIN(part * 4, 255); break;
    case P_CARD: q.pose = M_CARD; break;
    case P_FLAG: q.pose = M_FLAG, part = MIN(part * 4, 255); break;
    case P_HOLD: q.pose = part < 150 ? M_READY : M_CARRY; break;
    case P_UP:
        q.pose = s->gait ? has ? M_WINGS : M_UP : M_GLAD, part = s->gait ? s->step : (field.frame * 20 + i * 50) & 255;
        break;
    default:
        q.pose = s->gait ? M_STAND + s->gait : M_STAND, part = s->gait ? s->step : (field.frame * 5 + i * 37) & 255;
        if (keeper && !s->gait)
            q.pose = has && field.hands ? M_CARRY : M_READY;
    }
    q.step = (uint8_t)part;
    return q;
}
static void keep_still(const struct play *g)
{
    if (field.npast == STILLS)
        memmove(field.past, field.past + 1, (STILLS - 1) * sizeof *field.past), field.npast--, field.goal_at--;
    struct still_ *q = &field.past[field.npast++];
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < 16; i++) {
            const struct sprite *s = &field.man[k][i];
            q->man[k][i] = pictured(s, i, is_keeper(g, k, i), field.party ? field.nact && field.act[field.nact - 1].who == i : field.who == i && field.side == k);
            q->man[k][i].on = is_on(g, k, i) ? 1 | s->right << 1 : 0;
        }
    for (int i = 0; i < REFS; i++)
        q->ref[i] = pictured(&field.ref[i], i, false, false);
    q->bx = (int16_t)(field.bx / 4), q->by = (int16_t)(field.by / 4), q->bz = (int16_t)(field.bz / 4), q->side = (int8_t)field.side, q->who = (int8_t)(field.party ? -1 : field.who);
}
static void begin(const struct play *g, struct act *a)
{
    int had = field.who, had_side = field.side;
    field.fx = field.bx, field.fy = field.by, field.fz = field.bz;
    if (a->kind == A_PASS) {
        if (had >= 0 && !(had == a->who && had_side == a->side)) {
            struct sprite *s = &field.man[had_side][had];
            if (a->set == 1 && a->who >= 0)     /* it is taken off him */
                strike(&field.man[a->side][a->who], P_SLIDE, 11), face(&field.man[a->side][a->who], s->x, s->y);
            else
                boot(s, field.bz > 12 * U), face(s, a->x * U, a->y * U);
            if (a->arc > 60)
                v_sound(V_KICK);
        }
        field.dead = a->who < 0, field.hands = false, field.side = a->side, field.who = -1;
    } else if (a->kind == A_RUN) {
        field.side = a->side, field.who = a->who, field.hands = field.hands && is_keeper(g, a->side, a->who);
    } else if (a->kind == A_SHOT) {
        field.side = a->side, field.who = -1, field.dead = field.hands = false;
        v_sound(V_KICK);
        if (a->who >= 0) {
            struct sprite *s = &field.man[a->side][a->who];
            boot(s, field.bz > 12 * U), face(s, a->x * U, a->y * U);
            int kp = f_keeper(&g->s[!a->side]);
            if (kp >= 0 && is_on(g, !a->side, kp)) {
                bool in = field.at + 1 < field.nact && field.act[field.at + 1].kind == A_SHOW;
                int y = in ? vr(3) ? 500 + (a->y - 500) * 72 / 100 : 1000 - a->y : field.saved ? a->y : lim(a->y, 455, 545);
                struct sprite *q = &field.man[!a->side][kp];
                place(q, a->x > 500 ? 988 : 12, y);
                q->dir = a->x > 500 ? D_LEFT : D_RIGHT, q->right = (y * U > q->y) == (a->x <= 500);
                if (ABS(q->y - y * U) > 9 * U)
                    strike(q, P_DIVE, a->frames + (field.saved ? 10 : 18));
                else
                    strike(q, P_HOLD, a->frames + 6);
            }
        }
        if (a->set)                     /* somebody throws himself at it */
            strike(&field.man[!a->side][a->set - 1], P_SLIDE, 14), face(&field.man[!a->side][a->set - 1], field.bx, field.by);
    } else if (a->kind == A_SHOW) {
        field.party = true, field.party_side = a->side, field.goal_at = field.npast;
    } else if (a->kind == A_SET) {
        field.dead = true, field.side = a->side, field.who = a->who;
        arrange(g, a);
    } else if (a->kind == A_FOUL) {
        struct sprite *v = &field.man[a->side][a->who];
        int i = a->set ? a->set - 1 : nearest(g, !a->side, v->x, v->y, -1);
        strike(v, P_DOWN, 34), field.dead = true, field.who = -1;
        v_sound(V_WHISTLE);
        if (i >= 0) {
            struct sprite *q = &field.man[!a->side][i];
            strike(q, P_SLIDE, 14), face(q, v->x, v->y);
        }
        place(&field.ref[0], a->x - 40, lim(a->y + 60, 40, 960));
    } else if (a->kind == A_CARD) {
        for (int k = 0; k < 2; k++)
            for (int i = 0; i < 16; i++)
                if (field.man[k][i].pose != P_DOWN)
                    place(&field.man[k][i], field.man[k][i].x / U, field.man[k][i].y / U);
        place(&field.man[a->side][a->who], a->x + 26, lim(a->y - 30, 30, 970));
        if (a->set)
            strike(&field.ref[0], P_CARD, 38), field.ref[0].dir = D_NEAR;
        else
            strike(&field.man[!a->side][field.act[field.at - 1].who], P_DOWN, 38);
        field.fouled = a->set;
    } else if (a->kind == A_WAIT) {
        if (a->set == 9)                /* offside */
            strike(&field.ref[a->x > 500 ? 1 : 2], P_FLAG, 40), v_sound(V_WHISTLE);
        else if (a->set == 8)
            field.side = a->side, field.who = a->who, field.hands = true;
        if ((a->set == 8 || a->set == 7) && field.at && field.act[field.at - 1].who >= 0)
            strike(&field.man[!a->side][field.act[field.at - 1].who], P_ALAS, 26);
    }
}
static void field_step(const struct play *g)
{
    field.frame++;
    field_idle(g);
    struct act *a = field_busy() ? &field.act[field.at] : 0;
    if (a && field.t == 0)
        begin(g, a);
    int shown = a ? a->kind : -1;
    if (a && field.who >= 0 && field.at + 1 < field.nact && (a->kind == A_RUN || a->kind == A_WAIT || a->kind == A_SET || a->kind == A_PASS) && a->frames - field.t == 3) {  /* he draws his foot back */
        const struct act *n = &field.act[field.at + 1];
        struct sprite *s = &field.man[field.side][field.who];
        if ((n->kind == A_SHOT || n->kind == A_PASS) && a->kind != A_PASS && n->set != 1 && s->pose == P_RUN && !field.hands)
            strike(s, P_KICK, 10), face(s, n->x * U, n->y * U);
    }
    if (a) {
        field.t++;
        int t = field.t, n = a->frames;
        if (a->kind == A_PASS || a->kind == A_SHOT) {
            int dx = a->x * U, dy = a->y * U, p = 256 * t / n;
            if (a->kind == A_PASS && a->who >= 0) {     /* to where he will be */
                const struct sprite *s = &field.man[a->side][a->who];
                dx += (s->x - dx) * p / 256, dy += (s->y - dy) * p / 256;
            }
            if (!a->arc && a->kind == A_PASS)
                p += p * (256 - p) / 640;       /* along the ground it slows */
            field.bx = field.fx + (dx - field.fx) / 16 * p / 16, field.by = field.fy + (dy - field.fy) / 16 * p / 16;
            field.bz = (field.fz * (n - t) + a->z * U * t) / n + a->arc * U * 4 * t / n * (n - t) / n;
        }
        if (a->kind == A_SET) {         /* it is rolled to the spot */
            int p = MIN(t * 16, 256);
            field.bx = field.fx + (a->x * U - field.fx) / 16 * p / 16, field.by = field.fy + (a->y * U - field.fy) / 16 * p / 16, field.bz = field.fz * (256 - p) / 256;
            if (p == 256)
                field.bx = a->x * U, field.by = a->y * U;
        }
        bool there = true;
        if (a->kind == A_SET && a->who >= 0) {
            const struct sprite *s = &field.man[a->side][a->who];
            there = far_(s->x - s->tx, s->y - s->ty) < 14 * U || t >= n + 60;
        }
        if (t >= n && there) {
            if (a->kind == A_PASS)
                field.who = a->who;
            field.t = 0, field.at++;
        }
    }
    if ((field.party || field.who < 0) && shown != A_PASS && shown != A_SHOT && field.bz > 0)   /* nobody has it: it drops, in the net or behind it */
        field.fall = MIN(field.fall + 2, 9), field.bz = MAX(field.bz - field.fall * U, 0);
    else
        field.fall = 0;
    if (field.who >= 0 && !field.dead && !(shown == A_PASS || shown == A_SHOT || shown == A_SHOW)) {   /* at his feet, or in his hands */
        const struct sprite *s = &field.man[field.side][field.who];
        int d = field.hands ? 3 : s->gait && (s->step & 127) < 50 ? 10 : 6, x = s->x + dir_x[s->dir] * d * U / 256 + s->vx, y = s->y + (dir_y[s->dir] * d * 3 / 2 / 256 + 2) * U + s->vy;     /* a touch at every other step */
        field.bx += (x - field.bx) / 2, field.by += (y - field.by) / 2, field.bz += ((field.hands ? 13 * U : 0) - field.bz) / 2;
    }
    field.lx += (field.bx - field.lx) / 14, field.ly += (field.by - field.ly) / 14;
    field.tide = lim(field.tide + (field.side ? -2 : 2), -64, 64);
    if (field.frame % 6 == 0)
        for (int k = 0; k < 2; k++)
            field.chaser[k] = k == field.side ? -1 : nearest(g, k, field.bx + way(!k) * 20 * U, field.by, -1);
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < g->s[k].n; i++) {
            struct sprite *s = &field.man[k][i];
            if (!is_on(g, k, i))
                continue;
            int left = -field.t, duty = -1, wasx = s->x, wasy = s->y;
            for (int n = field.at; n < field.nact && duty < 0; n++) {   /* the next thing he has to do, and when */
                const struct act *q = &field.act[n];
                left += q->frames;
                if (q->kind == A_SET)
                    break;
                if (q->who == i && q->side == k && (q->kind == A_PASS || q->kind == A_RUN))
                    duty = n;
            }
            if (s->pose == P_SLIDE || s->pose == P_DOWN) {
            } else if (field.party) {
                bool scorer = a && a->who == i;
                int cx = field.bx > 500 * U ? 925 : 75, cy = field.act[field.nact - 1].y > 500 ? 905 : 95;
                if (k == field.party_side && !is_keeper(g, k, i)) {
                    const struct sprite *h = &field.man[k][a ? a->who : i];
                    if (scorer)
                        towards(s, cx * U, cy * U, 7 * U / 2 + 60);
                    else
                        towards(s, h->x + ((i * 37) % 9 - 4) * 13 * U, h->y + ((i * 53) % 9 - 4) * 16 * U, 5 * U);
                    if (scorer && (s->pose == P_KNEES || far_(s->x - cx * U, s->y - cy * U) < 60 * U)) {        /* the last of it on his knees */
                        if (s->pose != P_KNEES)
                            strike(s, P_KNEES, 90);
                        s->vx = s->vx * 15 / 16, s->vy = s->vy * 15 / 16;
                    } else if (scorer || far_(s->x - h->x, s->y - h->y) < 90 * U) {
                        s->pose = P_UP, s->left = 3;
                    }
                } else {
                    towards(s, s->x + way(k) * -U, s->y, 0);
                    if (is_keeper(g, k, i) && k != field.party_side && s->pose == P_RUN)
                        strike(s, P_ALAS, 30);
                }
            } else if (duty >= 0) {
                const struct act *q = &field.act[duty];
                int T = MAX(left, 1), dx = q->x * U - s->x, dy = q->y * U - s->y;
                if (T > 8 && far_(dx, dy) / T > 7 * U)
                    dx = dx * 7 * U / MAX(far_(dx, dy) / T, 1), dy = dy * 7 * U / MAX(far_(dx, dy) / T, 1);
                if (T < 4)
                    s->vx = dx / T, s->vy = dy / T;
                else
                    go(s, dx / T, dy / T);
                int v = far_(s->vx, s->vy);
                if (v > 10 * U)         /* nobody is that fast */
                    s->vx = s->vx * 10 * U / v, s->vy = s->vy * 10 * U / v;
            } else if (s->pose == P_DIVE) {
                int T = MAX(shown == A_SHOT ? a->frames - field.t : 1, 1);
                s->vx = lim((s->tx - s->x) / T, -9 * U, 9 * U), s->vy = lim((s->ty - s->y) / T, -12 * U, 12 * U);
            } else if (s->placed) {
                towards(s, s->tx, s->ty, (field.dead ? 5 : 6) * U);
            } else if (i == field.chaser[k] && !field.dead && shown != A_SHOT && field.bx > 0 && field.bx < 1000 * U) {  /* he closes in, goal side; once it is out he lets it go */
                towards(s, lim(field.bx - way(k) * 26 * U, 14 * U, 986 * U), field.by + 8 * U, 4 * U + 20);
            } else if (!(k == field.side && i == field.who)) {
                int x, y;
                home_of(g, k, i, &x, &y);
                int d = far_(x * U - s->x, y * U - s->y);
                towards(s, x * U, y * U, d > 110 * U ? 5 * U : 5 * U / 2);
            } else if (a == 0 || shown == A_WAIT) {
                go(s, 0, 0);
            }
            for (int j = 0; j < 2; j++)         /* they do not stand in one another */
                for (int m = 0; m < g->s[j].n; m++) {
                    const struct sprite *q = &field.man[j][m];
                    int dx = s->x - q->x, dy = s->y - q->y;
                    if (q == s || duty >= 0 || !is_on(g, j, m) || ABS(dx) > 16 * U || ABS(dy) > 26 * U || s->pose != P_RUN)
                        continue;
                    s->x += dx > 0 || (!dx && i & 1) ? U / 2 : -U / 2, s->y += dy > 0 || (!dy && i & 1) ? U : -U;
                }
            moved(s), kept_out(s, wasx, wasy);
        }
    struct sprite *r = field.ref;
    if (r[0].pose == P_RUN)
        r[0].placed ? towards(r, r[0].tx, r[0].ty, 5 * U) : towards(r, field.lx + (field.lx > 500 * U ? -70 : 70) * U, field.ly + (field.ly > 500 * U ? -130 : 130) * U, 4 * U);
    else
        go(r, 0, 0);
    towards(&r[1], lim(field.lx / U + 30, 505, 985) * U, -14 * U, 4 * U), towards(&r[2], lim(field.lx / U - 30, 15, 495) * U, 1016 * U, 4 * U);
    for (int i = 0; i < REFS; i++)
        moved(&r[i]);
    keep_still(g);
}

/* ---- the ground, painted once in two sizes: the whole of it with dots of two, and nearer with dots of three ---- */
enum { VIEW_Y = 104, VIEW_H = 390, TOP = 72, DEPTH = TOP + 123, FAR_W = PW, NEAR_W = 1560, NEAR_H = 3 * DEPTH };       /* TOP: so far down the grass begins, in units */
static int live_home(void) { int h = W.game[field.game].home; return h < CLUBS ? h : 0; }
static uint32_t far_ground[VIEW_H][FAR_W], near_ground[NEAR_H][NEAR_W];
static int ground_w(int u) { return u == 2 ? FAR_W : NEAR_W; }
static void seen(int x, int y, int u, int *sx, int *sy)         /* x, y in 16ths; to 16ths of a dot in that picture */
{
    int v = (y * 750 + y * y / 64) / 1000, half = u * (184000 + 46 * v / 16);   /* nearer is larger */
    *sy = (TOP + 1) * u * 16 + v * 118 * u / 1000;
    *sx = ground_w(u) * 8 + (int)((int64_t)(x - 8000) * half / 500000);
}
static void crowd(int ox, int oy, int u, int w, struct kit a, struct kit b, int full, int hop, int only)        /* only: just those who are up; its corner is at ox, oy */
{
    static const uint8_t skin[4] = { SKIN1, SKIN1, SKIN2, SKIN3 }, coat[8] = { SLATE, GREY1, BROWN, STEEL, GREY2, GREEN2, BROWN2, RED2 };
    int first = MAX(-ox / (4 * u) - 1, 0), last = MIN((PW - ox) / (4 * u) + 1, w / (4 * u) + 1);
    for (int r = 0; r < 9; r++)         /* five rows upstairs, four down */
        for (int i = first; i < last; i++) {
            int gx = ox + (i * 4 + (r & 1) * 2) * u, gy = oy + (r * 5 + (r > 4 ? 7 : 0)) * u;
            unsigned p = speck(i * 4 + (r & 1) * 2, r * 5 + 7);
            int up = hop && (int)(p % 100) < full && (only == 1 ? (int)((p >> 9) % 61) == hop / 14 % 61 : (p >> 9) % 4 != 0 && (hop / 5 + (int)(p >> 7)) % 4 < 2);
            if (only && !up)
                continue;
            unsigned dark = r < 5 ? 110 - (unsigned)r * 14 : r == 5 ? 120 : 60 - (unsigned)(r - 6) * 20;      /* under the roof, and under the seats above */
            uint32_t step = mix(pal_[r & 1 ? CONC2 : STEEL], 0x060a18, dark);
            fade(gx, gy, 4 * u, 5 * u, step, step);
            if ((int)(p % 100) >= full) {       /* a seat nobody is in */
                uint32_t seat = mix(mix(pal_[kit(field.kits[0].c1, 1)], 0x8c98ac, 90), 0x060a18, MIN(dark + 60, 200u)), lid = mix(seat, 0xffffff, 40);
                fade(gx, gy + 3 * u, 3 * u, 2 * u, seat, seat), fade(gx, gy + 3 * u, 3 * u, 1, lid, lid);
                continue;
            }
            struct kit k = i * 4 * u < w * 4 / 5 ? a : b;
            int c = (p >> 12) % 5 < 3 ? kit((p >> 15) & 1 ? k.c1 : k.c2, 1) : coat[(p >> 16) & 7], s = skin[(p >> 20) & 3], y = gy - up * u;
            uint32_t cv = mix(pal_[c], 0x060a18, dark), cl_ = mix(cv, 0, 70), sv = mix(pal_[s], 0x060a18, dark), hv = mix((p >> 22) % 5 ? 0x2a1c12 : (p >> 25) & 1 ? 0xb0a080 : pal_[kit(k.c1, 1)], 0x060a18, dark);
            fade(gx, y + 2 * u, 3 * u, 3 * u, cv, cv), fade(gx + 2 * u, y + 2 * u, u, 3 * u, cl_, cl_), fade(gx + u, y + u, u, u, sv, sv), fade(gx + u, y, u, u, hv, hv);
            if (up && only != 1)
                fade(gx, y, u, u, sv, sv), fade(gx + 2 * u, y, u, u, sv, sv);
        }
}
static void stroke(int x0, int y0, int x1, int y1, int wide, int c)     /* in dots */
{
    int dx = ABS(x1 - x0), dy = -ABS(y1 - y0), e = dx + dy;
    for (;;) {
        fill(x0, y0, wide, wide, c);
        if (x0 == x1 && y0 == y1)
            return;
        int f = 2 * e;
        if (f >= dy)
            e += dy, x0 += x0 < x1 ? 1 : -1;
        if (f <= dx)
            e += dx, y0 += y0 < y1 ? 1 : -1;
    }
}
static int g_ox, g_oy, g_u;
static void chalk(int x0, int y0, int x1, int y1)
{
    int a, b, c, d;
    seen(x0 * 16, y0 * 16, g_u, &a, &b), seen(x1 * 16, y1 * 16, g_u, &c, &d);
    a = g_ox + a / 16, b = g_oy + b / 16, c = g_ox + c / 16, d = g_oy + d / 16;
    if (field.sky == SKY_SNOW)          /* swept, so that it can be seen */
        stroke(a, b, c, d, 1 + g_u, GRASS2);
    else
        stroke(a, b, c, d, 2, GREY4);
}
static void paint_ground(int ox, int oy, int u)         /* so that its corner is at ox, oy of the screen */
{
    static const char *const boards[6] = { "TARTAN TAXIS", "BRIDIE & SONS", "NINEFOLD", "FORTH FISH SUPPERS", "MUCKLE TYRES", "ABBEY GLAZING" };
    int w = ground_w(u), night = field.sky == SKY_NIGHT;
    fade(ox, oy, w, 10 * u, pal_[night ? INK : DUSK0], pal_[night ? DUSK0 : SEA]);
    fill(ox, oy + 6 * u, w, 2 * u, GREY2), fill(ox, oy + 8 * u, w, 3 * u, STEEL);       /* the roof of the stand */
    fade(ox, oy + 11 * u, w, 60 * u, 0x0a1020, 0x0a1020);
    crowd(ox, oy + 11 * u, u, w, field.kits[0], field.kits[1], field.full, 0, 0);
    /* the front of the upstairs, in the club's colours, with what they have hung on it */
    uint32_t c1 = pal_[kit(field.kits[0].c1, 1)], c2 = pal_[kit(field.kits[0].c2, 1)];
    fade(ox, oy + 36 * u, w, 7 * u, 0x0a1020, 0x0a1020), fade(ox, oy + 36 * u, w, 5 * u, mix(c1, 0xffffff, 20), mix(c1, 0, 50)), fade(ox, oy + 36 * u, w, u, 0xb4bece, 0xb4bece);
    for (int i = 0, x = 30 * u; x < w - 60 * u; i++) {
        static const char *const flag[5] = { "", "NORTH STAND BAR", "ON AND ON", "", "SATURDAYS ARE FOR THIS" };
        const char *t = i % 5 == 0 ? club_[live_home()].nick : i % 5 == 3 ? club_[live_home()].shortly : flag[i % 5];
        int b = broad(t, 0) + 10 * u;
        uint32_t cloth_ = i & 1 ? c2 : 0xf0f2f6, on = i & 1 ? (over_kit(field.kits[0].c2) == INK ? 0x0a0a10 : 0xffffff) : 0x0a0a10;
        fade(ox + x, oy + 35 * u, b, 8 * u, cloth_, mix(cloth_, 0, 50)), fade(ox + x, oy + 35 * u, b, 1, 0x05070c, 0x05070c), glyphs(ox + x + 5 * u, oy + 39 * u + 5, t, on, 0, 0);
        x += b + (50 + (int)(speck(i, 61) % 60)) * u;
    }
    for (int x = 58 * u; x < w; x += 119 * u)
        fade(ox + x, oy + 8 * u, u, 28 * u, 0xb4bece, 0xb4bece), fade(ox + x + u, oy + 8 * u, u, 28 * u, 0x5c6880, 0x5c6880);
    if (night)
        for (int i = 0; i < 4; i++)     /* the lamps under the roof */
            for (int j = 0; j < 9; j++)
                fill(ox + w * (2 * i + 1) / 8 + (j - 4) * 3 * u, oy + 7 * u, 2 * u, u, LAMP);
    int f = u > 2, y = oy + (TOP - 9) * u - u, h = 9 * u;
    for (int i = 0, x = 0; x < w; i++) {
        static const uint8_t board[4] = { GREY4, SEA, GOLD, RED2 }, ink[4] = { RED2, GOLD, INK, WHITE };
        int b = broad(boards[i % 6], f) + 14 * u;
        fill(ox + x, y, b, h, board[i & 3]), fill(ox + x, y, 1, h, INK), glyphs(ox + x + 7 * u, y + (f ? 22 : 15), boards[i % 6], pal_[ink[i & 3]], f, 0), x += b;
    }
    fill(ox, oy + (TOP - 1) * u, w, u, INK), fade(ox, oy + (TOP - 1) * u - h - u, w, u, 0xb4bece, 0xb4bece);
    uint32_t g0 = 0x2a7038, g1 = 0x3a8842;
    if (night)
        g0 = 0x1f6034, g1 = 0x2f7a40;
    else if (field.sky == SKY_RAIN)
        g0 = 0x265c36, g1 = 0x31703e;
    else if (field.sky == SKY_SNOW)
        g0 = 0xb4c8c4, g1 = 0xc8d8d6;
    bool muddy = f_slot_day(W.game[field.game].slot) % 365 < 90 || field.sky == SKY_RAIN;
    for (int j = TOP * u; j < DEPTH * u; j += u) {         /* the grass, mown in bands, and worn */
        int v = lim((j - (TOP + 1) * u) * 1000 / (118 * u), 0, 1040), half = u * (184 + 46 * v / 1000);
        for (int i = 0; i < w; i += u) {
            int x = (i - w / 2) * 500 / half + 500, band = (x + 1000) / 100;
            unsigned p = speck(i / u, j / u + 900);
            int across = v / 170;
            uint32_t c = band & 1 ? g0 : g1;
            if (across & 1)             /* mown both ways */
                c = mix(c, band & 1 ? g1 : g0, 90);
            if (night)                  /* the lamps are over the middle */
                c = mix(c, 0x0a2818, (unsigned)lim(ABS(x - 500) * 90 / 500 + ABS(v - 420) * 50 / 600 - 20, 0, 140));
            if (x < -25 || x > 1025)
                c = mix(c, 0x102818, 60);
            int worn = muddy ? MAX(MAX(70 - ABS(x - 30) - ABS(v - 520) / 5, 70 - ABS(x - 970) - ABS(v - 520) / 5), 40 - (ABS(x - 500) + ABS(v - 520) / 4) / 2) : 0;
            if (worn > 0 && (int)(p >> 8 & 63) < worn)
                c = mix(c, field.sky == SKY_SNOW ? 0x5c8068 : 0x5a4a2c, 60 + (p >> 16 & 63));
            else if (p % 9 == 0)
                c = mix(c, field.sky == SKY_SNOW ? 0x5c8c70 : 0x123c1c, 40);
            else if (p % 11 == 0)
                c = mix(c, 0xa0d080, 24);
            fade(ox + i, oy + j, u, u, c, c);
        }
    }
    g_ox = ox, g_oy = oy, g_u = u;
    chalk(0, 0, 1000, 0), chalk(0, 1000, 1000, 1000), chalk(0, 0, 0, 1000), chalk(1000, 0, 1000, 1000), chalk(500, 0, 500, 1000);
    for (int q = 0; q < 3; q++)         /* the circle, and as much of two more as is outside the boxes */
        for (int i = -87; i < 87; i++) {
            int mx_ = q == 0 ? 500 : q == 1 ? 110 : 890, y0_ = root(7569 - i * i) * 135 / 87, y1_ = root(7569 - (i + 1) * (i + 1)) * 135 / 87;
            if ((q == 1 && mx_ + i < 157) || (q == 2 && mx_ + i >= 843))
                continue;
            chalk(mx_ + i, 500 + y0_, mx_ + i + 1, 500 + y1_), chalk(mx_ + i, 500 - y0_, mx_ + i + 1, 500 - y1_);
        }
    int sx, sy;
    seen(8000, 8000, u, &sx, &sy), fill(ox + sx / 16 - 1, oy + sy / 16 - 1, 4, 3, GREY4);
    for (int e = 0; e < 2; e++) {
#define E_(v) (e ? 1000 - (v) : (v))
        chalk(E_(0), 205, E_(157), 205), chalk(E_(0), 795, E_(157), 795), chalk(E_(157), 205, E_(157), 795);
        chalk(E_(0), 365, E_(52), 365), chalk(E_(0), 635, E_(52), 635), chalk(E_(52), 365, E_(52), 635);
        seen(E_(110) * 16, 8000, u, &sx, &sy), fill(ox + sx / 16 - 1, oy + sy / 16 - 1, 3, 3, GREY4);
        int ax, ay, bx, by, out = e ? 1 : -1, H = 15 * u;       /* the goal: net, posts and bar */
        seen(E_(0) * 16, 446 * 16, u, &ax, &ay), seen(E_(0) * 16, 554 * 16, u, &bx, &by);
        ax = ox + ax / 16, ay = oy + ay / 16, bx = ox + bx / 16, by = oy + by / 16;
        for (int i = 0; i <= 6; i++) {
            int x = ax + (bx - ax) * i / 6, y = ay + (by - ay) * i / 6;
            stroke(x + out * 7 * u, y - H + u, x + out * 12 * u, y, 1, GREY2), stroke(x, y - H, x + out * 7 * u, y - H + u, 1, GREY2);
        }
        for (int i = 0; i <= 5; i++) {
            int dx = out * (7 * u + i * u), dy = -H + u + i * (H - u) / 5;
            stroke(ax + dx, ay + dy, bx + dx, by + dy, 1, GREY2);
            stroke(ax, ay - H * (5 - i) / 5, ax + dx, ay + dy, 1, GREY2), stroke(bx, by - H * (5 - i) / 5, bx + dx, by + dy, 1, GREY2);
        }
        fill(ax, ay - H, u, H, WHITE), fill(bx, by - H, u, H, WHITE), stroke(ax, ay - H, bx, by - H, u, WHITE);
        for (int s = 0; s < 2; s++) {   /* corner flags */
            seen(E_(0) * 16, s * 16000, u, &sx, &sy);
            sx = ox + sx / 16, sy = oy + sy / 16;
            fill(sx, sy - 10 * u, MAX(u - 1, 1), 10 * u, GOLD), fill(sx + (out < 0 ? 0 : -4 * u), sy - 10 * u, 4 * u, 3 * u, RED);
        }
#undef E_
    }
}
static void field_ready(void)           /* paints it if it is not that of this match; the screen is drawn over */
{
    static uint32_t is;
    uint32_t key = 1;
    for (int k = 0; k < 2; k++)
        key = key * 31 + field.kits[k].pattern, key = key * 31 + field.kits[k].c1, key = key * 31 + field.kits[k].c2;
    key = (key * 101 + (uint32_t)field.full) * 7 + (uint32_t)field.sky + 1000003u * (uint32_t)field.game;
    if (key == is)
        return;
    is = key, unclip();
    paint_ground(0, 0, 2);
    memcpy(far_ground, scr, sizeof far_ground);
    for (int x = 0; x < NEAR_W; x += PW) {
        paint_ground(-x, 0, 3);
        for (int y = 0; y < NEAR_H; y++)
            memcpy(near_ground[y] + x, scr[y], (size_t)MIN((int)PW, NEAR_W - x) * 4);
    }
}

/* ---- the men: a head, a body and legs, in letters: h hair, s skin, c shirt, l sleeve, b shorts, k sock, o boot; all look right ---- */
#define ROW13 [14]
static const char h_side[4] ROW13 = { ".....hhh.....", "....hhhss....", "....hhsss....", ".....sss....." }, h_front[4] ROW13 = { ".....hhh.....", "....hhhhh....", "....hsssh....", ".....sss....." },
                  h_back[4] ROW13 = { ".....hhh.....", "....hhhhh....", "....hhhhh....", ".....hhh....." }, h_up[4] ROW13 = { "..s..hhh..s..", "..s.hhhhh.s..", "..s.hsssh.s..", "..ss.sss.ss.." },
                  h_card[4] ROW13 = { ".....hhh..s..", "....hhhhh.s..", "....hsssh.s..", ".....sss.ss.." };
static const char t_swing[5] ROW13 = { "....lccc.....", "...llcccl....", "..s.cccclss..", "..s.cccc..s..", "....cccc....." }, t_pass[5] ROW13 = { "....lccc.....", "....llcc.....", "....clsc.....", "....csss.....", "....cccc....." },
                  t_front[5] ROW13 = { "....ccccc....", "...lcccccl...", "...lcccccl...", "...scccccs...", "...scccccs..." }, t_up[5] ROW13 = { "...lcccccl...", "....ccccc....", "....ccccc....", "....ccccc....", "....ccccc...." },
                  t_wide[5] ROW13 = { "....ccccc....", ".sllcccccl...", "ss..cccccll..", "....ccccc.ss.", "....ccccc...." }, t_card[5] ROW13 = { "....cccccl...", "...lcccccl...", "...lccccc....", "...sccccc....", "...sccccc...." },
                  t_alas[5] ROW13 = { "...lcccccl...", "..l.ccccc.l..", "....ccccc....", "....ccccc....", "....ccccc...." }, t_hold[5] ROW13 = { "....lccc.....", "....llccc....", "....cllss....", "....cccss....", "....cccc....." };
static const char h_alas[4] ROW13 = { "....shhhs....", "...shhhhhs...", "...shsssh.s..", "..s..sss..s.." };
static const char l_run[4][7] ROW13 = {
    { "....bbbb.....", "...bbbbbb....", "...ss..sss...", "..ss.....ss..", ".kk......kk..", ".k........kk.", "oo........oo." },
    { "....bbbb.....", "....bbbb.....", "....ssss.....", "...ss.ss.....", "..kk..kk.....", ".okk..kk.....", ".o....ooo...." },
    { "....bbbb.....", "....bbbbb....", ".....ssss....", ".....s..ss...", ".....kk.kk...", ".....kk.oo...", ".....ooo....." },
    { "....bbbb.....", "...bbbbbb....", "...sss.sss...", "..ss.....ss..", ".kk......kk..", "okk.......koo", "o............" } };
static const char l_stand[7] ROW13 = { "....bbbbb....", "....bb.bb....", "....ss.ss....", "....kk.kk....", "....kk.kk....", "....kk.kk....", "....oo.oo...." },
                  l_wait[7] ROW13 = { "....bbbb.....", "....bbbb.....", "....sss......", "....sss......", "....kkk......", "....kkk......", "....oooo....." },
                  l_toe[2][7] ROW13 = { { "....bbbbb....", "....bb.bb....", "....ss.ss....", "....ss.kk....", "....kk.oo....", "....kk.......", "....oo......." }, { "....bbbbb....", "....bb.bb....", "....ss.ss....", "....kk.ss....", "....oo.kk....", ".......kk....", ".......oo...." } },
                  l_back[7] ROW13 = { "....bbbb.....", "...bbbbb.....", "..sss.ss.....", ".ss....s.....", "kk.....kk....", "ok.....kk....", "o......oo...." }, l_hit[7] ROW13 = { "....bbbb.....", "....bbbbbb...", "....ss..sss..", "....ss....sk.", "....kk.....ko", "....kk......o", "....oo......." },
                  l_jump[7] ROW13 = { "....bbbb.....", "....bbbb.....", "...sssss.....", "..ss..ss.....", "..kk..kk.....", "..oo..kk.....", "......oo....." };
static const char flat_slide[7][19] = { "...hh.............", "..hhss............", "...ssllc..........", "..s.cccccbb.......", ".s...ccccbbbsskk..", "........bbbssskkoo", ".........sskko...." },
                  flat_down[4][19] = { ".....s....s.......", "hhs.lcccbb.sskk...", "hsslccccbbbsskkoo.", ".s..lcccbb.sskkoo." }, flat_dive[5][19] = { "............hhh...", "kk....bbccccchhs.s", "okksssbbccccclssss", "o..ss.bbcccccll...", "..kko............." };
static void man_at(int x, int y, int u, const struct spot *p, struct kit k, int skin, int hair, int extra)     /* in the paper, in large dots; x, y: his feet, in 16ths of a dot; extra: a card's or a flag's colour */
{
    static uint8_t d[18][22];
    memset(d, 0, sizeof d);
    bool side = !(p->dir & 2), flip = p->dir == D_LEFT;
    int w = 13, h = 16, lift = 0, run = p->step >> 6 & 3;
    if (p->pose == P_SLIDE || p->pose == P_DOWN || p->pose == P_DIVE) {
        w = 18, h = p->pose == P_SLIDE ? 7 : p->pose == P_DOWN ? 4 : 5;
        for (int j = 0; j < h; j++)
            for (int i = 0; i < w; i++)
                d[j + 1][i + 1] = (uint8_t)(p->pose == P_SLIDE ? flat_slide : p->pose == P_DOWN ? flat_down : flat_dive)[j][i];
        lift = p->pose == P_DIVE ? 4 : 0;
    } else {
        const char(*a) ROW13 = side ? h_side : p->dir == D_AWAY ? h_back : h_front, (*b) ROW13 = side ? (p->step && (run == 0 || run == 3) ? t_swing : t_pass) : t_front, (*c) ROW13;
        c = !p->step ? (side ? l_wait : l_stand) : side ? l_run[run] : run == 1 ? l_toe[0] : run == 3 ? l_toe[1] : l_stand;
        lift = p->step && side && run == 3;
        if (p->pose == P_KICK)
            a = h_side, b = t_swing, c = l_hit, side = true;
        else if (p->pose == P_HEAD)
            a = h_side, b = t_wide, c = l_jump, lift = 5;
        else if (p->pose == P_UP)
            a = h_up, b = t_up;
        else if (p->pose == P_CARD || p->pose == P_FLAG)
            a = h_card, b = t_card, c = l_stand;
        else if (p->pose == P_ALAS)
            a = h_alas, b = t_alas, c = p->step ? c : l_stand;
        else if (p->pose == P_HOLD)
            a = h_side, b = t_hold;
        for (int i = 0; i < w; i++) {
            for (int j = 0; j < 4; j++)
                d[j + 1][i + 1] = (uint8_t)a[j][i];
            for (int j = 0; j < 5; j++)
                d[j + 5][i + 1] = (uint8_t)b[j][i];
            for (int j = 0; j < 7; j++)
                d[j + 10][i + 1] = (uint8_t)c[j][i];
        }
    }
    x = (x + 8) >> 4, y = (y + 8) >> 4;
    int left = x - (flip ? w - 1 - w / 2 : w / 2) * u - u / 2, top = y - (h + lift) * u;
    for (int j = 0; j < 2 * u; j++) {   /* his shadow */
        int half = (w > 13 ? 7 : 4) * u - ABS(2 * j - 2 * u + 1) * u / 2;
        for (int i = x - half; i < x + half; i++)
            if (i >= cx0 && i < cx1 && y - u + j >= cy0 && y - u + j < cy1)
                scr[y - u + j][i] = mix(scr[y - u + j][i], 0x04140a, 110);
    }
    if (field.sky == SKY_NIGHT || field.sky == SKY_DAY)         /* by lamplight two more, and by day a long one */
        for (int s = field.sky == SKY_DAY; s < 2; s++)
            for (int j = 0; j < 7 * u; j++)
                for (int i = 0; i < 4 * u - j * u / (4 * u); i++) {
                    int a = x + (s ? 1 : -1) * (j * 3 / 2 + i - u), q = y - j / 3;
                    if (a >= cx0 && a < cx1 && q >= cy0 && q < cy1 && w < 14)
                        scr[q][a] = mix(scr[q][a], 0x04140a, field.sky == SKY_DAY ? 34 : 22);
                }
    int trim = k.pattern == 3 ? kit(k.c2, 1) : kit(k.c1, 0);
    for (int j = 0; j < h + 2; j++)
        for (int i = 0; i < w + 2; i++) {
            int ch = d[j][i], c = 0, X = left + (flip ? w - i : i - 1) * u, Y = top + (j - 1) * u;
            switch (ch) {
            case 'h': c = hair; break;
            case 's': c = skin; break;
            case 'l': c = k.pattern == 1 && w < 14 ? kit((i & 1) == (k.c1 == 5) ? k.c1 : k.c2, 1) : trim; break;    /* so that stripes are seen for stripes */
            case 'b': c = kit(k.shorts, 1); break;
            case 'k': c = kit(k.socks ? k.socks - 1 : k.c1, 1); break;
            case 'o': c = INK; break;
            case 'c': {
                bool two = k.pattern == 1 ? i & 1 : k.pattern == 2 ? j & 1 : k.pattern == 4 ? i > 7 : k.pattern == 5 && (w > 13 ? i % 4 == 2 : j == 7);
                c = kit(two ? k.c2 : k.c1, 1);
                break;
            }
            }
            if (c) {                    /* lit from the left: the edge that is away from it is darker */
                uint32_t v = pal_[c];
                bool edge = flip ? d[j][i - 1] != ch : d[j][i + 1] != ch;
                if (edge && ch != 'o' && ch != 'k')
                    v = mix(v, 0x101830, ch == 's' ? 60 : 78);
                else if (ch == 'h' && d[j - 1][i] != 'h')
                    v = mix(v, 0xffffff, 40);
                else if (ch == 'c' && j == 5)
                    v = mix(v, 0xffffff, 46);
                if (ch == 'k' && d[j - 1][i] != 'k')
                    v = pal_[kit(k.c2, 1)];
                fade(X, Y, u, u, v, v);
                continue;
            }
#define SOLID(b, a) ((b) >= 0 && (b) < h + 2 && (a) >= 0 && (a) < w + 2 && d[b][a] > '.')
            if (!SOLID(j, i - 1) && !SOLID(j, i + 1) && !SOLID(j - 1, i) && !SOLID(j + 1, i))
                continue;
#undef SOLID
            for (int b = MAX(Y, cy0); b < MIN(Y + u, cy1); b++)
                for (int a = MAX(X, cx0); a < MIN(X + u, cx1); a++)
                    scr[b][a] = mix(scr[b][a], 0x06120c, 150);
        }
    if (extra)
        fill(left + (flip ? 1 : 10) * u, top - 4 * u, (p->pose == P_FLAG ? 5 : 3) * u, 4 * u, extra);
}
/* ---- the men on the pitch: art/football/men.py's pictures of them, which say of each dot what it is and how well lit ---- */
enum { Z_OUT = 1, Z_HAIR, Z_SKIN, Z_BOOT, Z_SHORTS, Z_SOCK, Z_TOP, Z_GLOVE, Z_SLEEVE, Z_SHIRT, Z_ALL = Z_SHIRT + 16 };
static uint8_t men_raw[700000];
static bool men_there(void)
{
    static int8_t is;
    if (!is) {
        int at = le32(letters + 44), end = le32(letters);
        is = unpack(letters + at, end - at, men_raw, (int)sizeof men_raw) ? 1 : -1;
    }
    return is > 0;
}
static const uint8_t *man_pic(int set, int part, int dir, int far_one)  /* x, y, wide, high, and where its dots are */
{
    int sets = men_raw[0], all = 0, first = 0, n = men_raw[2 + set];
    for (int i = 0; i < sets; i++) {
        if (i == set)
            first = all;
        all += men_raw[2 + i];
    }
    static const uint8_t fall[16] = { 0, 0, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 5, 5 };
    int i = set == M_DOWN ? fall[part >> 4] : CYCLE(set) ? part * n >> 8 : MIN(part * n / 255, n - 1);
    return men_raw + 2 + sets + 8 * ((far_one ? all * 8 : 0) + (first + i) * 8 + dir);
}
static int bright(uint32_t c) { return (int)((c >> 16 & 255) + (c >> 8 & 255) + (c & 255)); }
static void figure(int x, int y, int u, const struct spot *p, struct kit k, int skin, int hair, int extra, bool keeper)      /* x, y: his feet, in 16ths of a dot */
{
    if (!men_there())
        return;
    bool flip = false;
    int dir = p->dir & 7;
    if (p->pose == M_DIVE && (p->on & 2))       /* the other way: the same in a mirror */
        flip = true, dir = (4 - dir) & 7;
    const uint8_t *h = man_pic(p->pose, p->step, dir, u == 2);
    int all = 0;
    for (int i = 0; i < men_raw[0]; i++)
        all += men_raw[2 + i];
    const uint8_t *px = men_raw + 2 + men_raw[0] + 8 * 8 * all * men_raw[1] + le32(h);
    int w = h[6], hh = h[7], left = (int8_t)h[4], top = (int8_t)h[5];
    x = (x + 8) >> 4, y = (y + 8) >> 4;
    if (flip)
        left = -left - w + 1;
    int lo = x + left, hi = lo + w, low = top + hh > 0 && w > hh ? 1 : 0;
    int wide = low ? w / 2 : u * 5 / 2 + 1, mid = low ? (lo + hi) / 2 : x, deep = u + (u > 2);
    for (int j = -deep; j <= deep; j++) {       /* his shadow */
        int half = wide * root((deep * deep + 1 - j * j) * 64) / (8 * deep);
        for (int i = mid - half; i < mid + half; i++)
            if (i >= cx0 && i < cx1 && y + j >= cy0 && y + j < cy1)
                scr[y + j][i] = mix(scr[y + j][i], 0x04140a, 100);
    }
    if (field.sky == SKY_NIGHT || field.sky == SKY_DAY)         /* by lamplight two more, and by day a long one: himself, laid along the grass */
        for (int s = field.sky == SKY_DAY; s < 2; s++)
            for (int j = 0; j < hh; j++) {
                int up = -(top + j), yy = y - up / 4;
                if (up < 0 || yy < cy0 || yy >= cy1 || (up & 3))
                    continue;
                for (int i = 0; i < w; i++) {
                    int a = x + (left + (flip ? w - 1 - i : i)) + (s ? 1 : -1) * up * 3 / 4;
                    if (px[j * w + i] >> 2 > Z_OUT && a >= cx0 && a < cx1)
                        scr[yy][a] = mix(scr[yy][a], 0x04140a, field.sky == SKY_DAY ? 56 : 34);
                }
            }
    uint32_t col[Z_ALL][4];
    for (int c = Z_HAIR; c < Z_ALL; c++) {
        int v = hair, q = c - Z_SHIRT;
        switch (c) {
        case Z_HAIR: break;
        case Z_SKIN: v = skin; break;
        case Z_BOOT: v = INK; break;
        case Z_SHORTS: v = kit(k.shorts, 1); break;
        case Z_SOCK: v = kit(k.socks ? k.socks - 1 : k.c1, 1); break;
        case Z_TOP: v = kit(k.c2, 1); break;
        case Z_GLOVE: v = keeper ? WHITE : skin; break;
        case Z_SLEEVE: v = k.pattern == 3 || (k.pattern == 1 && bright(pal_[kit(k.c2, 1)]) > bright(pal_[kit(k.c1, 1)])) ? kit(k.c2, 1) : kit(k.c1, 1); break;  /* stripes: the lighter, or from the side he is all one colour */
        default: v = kit((k.pattern == 1 ? q & 1 : k.pattern == 2 ? q >> 1 & 1 : k.pattern == 4 ? q >> 2 & 1 : k.pattern == 5 ? q >> 3 & 1 : 0) ? k.c2 : k.c1, 1);
        }
        uint32_t rgb = pal_[v];
        bool dark = bright(rgb) < 130;
        col[c][0] = mix(rgb, 0x0a1024, 104), col[c][1] = mix(rgb, 0x0a1024, 52), col[c][2] = dark ? mix(rgb, 0x8090b0, 22) : rgb, col[c][3] = mix(rgb, 0xffffff, dark ? 44 : 40);
    }
    for (int j = MAX(0, cy0 - y - top); j < hh && y + top + j < cy1; j++) {
        uint32_t *row = scr[y + top + j];
        const uint8_t *q = px + j * w;
        for (int i = 0; i < w; i++) {
            int c = q[flip ? w - 1 - i : i], a = lo + i;
            if (!c || a < cx0 || a >= cx1)
                continue;
            row[a] = c >> 2 == Z_OUT ? mix(row[a], 0x06120c, 165) : col[MIN(c >> 2, Z_ALL - 1)][c & 3];
        }
    }
    if (extra) {                        /* in the hand that is up */
        int hx = lo + w / 2, hy = y + top;
        for (int i = 0; i < w; i++)
            if (px[(flip ? w - 1 - i : i)] >> 2 == Z_OUT) {
                hx = lo + i;
                break;
            }
        fill(hx, hy - (u > 2 ? 4 : 3), p->pose == M_FLAG ? 2 * u : u + 1, u + 2, extra);
    }
}
static int between(int a, int b, int f) { return a + (b - a) * f / 256; }
static struct spot halfway(const struct spot *a, const struct spot *b, int f)
{
    struct spot s = *b;
    if (ABS(a->x - b->x) < 800 && ABS(a->y - b->y) < 1200)      /* not if he was put somewhere else */
        s.x = (int16_t)between(a->x, b->x, f), s.y = (int16_t)between(a->y, b->y, f);
    if (CYCLE(a->pose) && CYCLE(b->pose))
        s.step = (uint8_t)(a->step + (uint8_t)(b->step - a->step) * f / 256);
    else if (a->pose == b->pose && b->step > a->step)
        s.step = (uint8_t)(a->step + (b->step - a->step) * f / 256);
    if (f < 128)
        s.dir = a->dir;
    return s;
}
static void draw_field(const struct play *g, int f, int u)      /* f of 256 of the way from the last still but one to the last; u: 2 the whole pitch, 3 nearer */
{
    int at = MAX(field.npast - 1, 1);
    if (field.replay) {
        int r = field.replay - 1;
        at = lim(r / 2 + 1, 1, field.npast - 1), f = (r & 1) * 128 + f / 2, u = 3;
    }
    const struct still_ *a = &field.past[at - 1], *b = &field.past[at];
    int bx = between(a->bx, b->bx, f), by = between(a->by, b->by, f), bz = between(a->bz, b->bz, f), x, y;
    if (ABS(a->bx - b->bx) > 1200)
        bx = b->bx, by = b->by, bz = b->bz;
    /* the camera: after the ball, and not in a hurry */
    int w = ground_w(u), h = DEPTH * u;
    seen(bx, lim(by, 0, 16000), u, &x, &y);
    x = lim(x - PW * 8, 0, (w - PW) * 16), y = lim(y - 285 * 16, 0, (h - VIEW_H) * 16);
    static int last_u;
    if (!field.camera_set || last_u != u)
        field.camx = x, field.camy = y, field.camera_set = true, last_u = u;
    else
        field.camx += (x - field.camx) / 14, field.camy += (y - field.camy) / 18;
    int cx = field.camx >> 4, cy = field.camy >> 4;
    clip(0, VIEW_Y / 2, SW_, VIEW_H / 2);
    for (int j = 0; j < VIEW_H; j++)
        memcpy(scr[VIEW_Y + j], u == 2 ? far_ground[j] : near_ground[cy + j] + cx, sizeof scr[0]);
    int ox = -cx, oy = VIEW_Y - cy;
    crowd(ox, oy + 11 * u, u, w, field.kits[0], field.kits[1], field.full, field.party || field.replay ? field.frame + 1 : field.frame + 14, field.party || field.replay ? 2 : 1);
    /* the men, far ones first, and the ball in its turn */
    struct { int16_t y; int8_t k, i; } order[2 * 16 + REFS + 1];
    struct spot who[2 * 16 + REFS];
    int n = 0;
    for (int k = 0; k < 3; k++)
        for (int i = 0; i < (k < 2 ? 16 : (int)REFS); i++) {
            const struct spot *p = k < 2 ? &a->man[k][i] : &a->ref[i], *q = k < 2 ? &b->man[k][i] : &b->ref[i];
            if (!q->on)
                continue;
            struct spot s = p->on ? halfway(p, q, f) : *q;
            who[k * 16 + i] = s, order[n].y = s.y, order[n].k = (int8_t)k, order[n++].i = (int8_t)i;
        }
    order[n].y = (int16_t)(by + 1), order[n].k = 3, order[n++].i = 0;
    for (int i = 1; i < n; i++)
        for (int j = i; j && order[j].y < order[j - 1].y; j--) {
            __typeof__(order[0]) t = order[j];
            order[j] = order[j - 1], order[j - 1] = t;
        }
    for (int q = 0; q < n; q++) {
        int k = order[q].k, i = order[q].i;
        if (k == 3) {
            seen(bx, by, u, &x, &y);
            x = ox + ((x + 8) >> 4), y = oy + ((y + 8) >> 4);
            int z = bz * u * 62 / 1600, r = (u == 2 ? 4 : 6) + (bz > 30 * 16);
            for (int j = 0; j < 3; j++)
                for (int m = -r / 2 - (j == 1); m <= r / 2 + (j == 1); m++)
                    if (x + m >= cx0 && x + m < cx1 && y - 1 + j >= cy0 && y - 1 + j < cy1)
                        scr[y - 1 + j][x + m] = mix(scr[y - 1 + j][x + m], 0x04140a, 130);
            int c = field.sky == SKY_SNOW ? ORANGE : WHITE, top = y - z - r, spin = (bx + by) / 60 & 3;
            fill(x - r / 2 - 1, top + 1, r + 2, r - 2, INK), fill(x - r / 2 + 1, top - 1, r - 2, r + 2, INK);
            fill(x - r / 2, top + 1, r, r - 2, c), fill(x - r / 2 + 1, top, r - 2, r, c);
            fill(x - r / 2 + 1 + spin % 2 * 2, top + 1 + spin / 2 * 2, 2, 2, INK), fill(x + r / 2 - 1, top + r - 2, 1, 1, GREY2);
            continue;
        }
        const struct spot *s = &who[k * 16 + i];
        seen(s->x, s->y, u, &x, &y);
        x += ox * 16, y += oy * 16;
        if (k == 2) {
            figure(x, y, u, s, (struct kit){ 0, 5, 4, 5, 0 }, SKIN2, i ? BROWN2 : GREY2, s->pose == M_CARD ? (field.fouled == 2 ? RED : GOLD) : s->pose == M_FLAG ? RED : 0, false);
            continue;
        }
        static const uint8_t hair[5] = { BROWN2, INK, BROWN, GOLD2, BROWN2 };
        const struct man *m = f_man(&g->s[k].p[i]);
        figure(x, y, u, s, is_keeper(g, k, i) ? field.keeper[k] : field.kits[k], SKIN1, hair[(m->first + i) % 5], 0, is_keeper(g, k, i));
        if (b->who == i && b->side == k && !field.replay) {
            const char *nm = f_last(m);
            int wide_ = broad(nm, 0), tx = lim((x >> 4) - wide_ / 2, 4, PW - wide_ - 4), ty = (y >> 4) - 13 * u - 8;
            glyphs(tx + 1, ty + 1, nm, pal_[INK], 0, 0), glyphs(tx, ty, nm, pal_[WHITE], 0, 0);
        }
    }
    if (field.sky == SKY_RAIN || field.sky == SKY_SNOW) {
        static int drop;
        drop++;
        for (int i = 0; i < field.wet; i++) {
            unsigned p = speck(i, 77);
            int snow = field.sky == SKY_SNOW, sx = (int)(p % PW), sy = (int)((p >> 9) % VIEW_H);
            sy = VIEW_Y + (sy + drop * (snow ? 2 + (int)(p >> 28 & 1) : 15 + (int)(p >> 27 & 7))) % VIEW_H;
            sx = (sx + (snow ? f_sin[(drop / 8 + i) & 31] / 5 : -(sy - VIEW_Y) / 6) + 2 * PW) % PW;
            if (snow)
                fill(sx, sy, 2 + (i & 1), 2 + (i & 1), WHITE);
            else
                for (int j = 0; j < 9; j++)
                    if (sy + j < cy1 && sx - j / 5 >= 0)
                        scr[sy + j][sx - j / 5] = mix(scr[sy + j][sx - j / 5], 0xc8dcf0, 90);
        }
    }
    if (field.sky == SKY_FOG)           /* thicker at the far side */
        for (int j = 0; j < VIEW_H; j++) {
            unsigned t = (unsigned)(150 - j * 90 / VIEW_H);
            for (int i = 0; i < PW; i++)
                if (((i >> 1) + (j >> 1)) & 1)
                    scr[VIEW_Y + j][i] = mix(scr[VIEW_Y + j][i], 0xb4bece, t);
                else
                    scr[VIEW_Y + j][i] = mix(scr[VIEW_Y + j][i], 0x8c98ac, t * 3 / 4);
        }
    if (field.wind)                     /* what the wind has found: paper, leaves */
        for (int i = 0; i < 9; i++) {
            unsigned p = speck(i, 91);
            int sx = (int)((p % PW + (unsigned)field.frame * (5 + (p >> 28 & 3))) % PW), sy = VIEW_Y + (int)((p >> 9) % (VIEW_H - 40)) + 20 + f_sin[(field.frame / 3 + i * 5) & 31] / 9;
            fill(sx, sy, 5, 3, i % 3 ? BROWN : PAPER), fill(sx + 2, sy - 1 + (field.frame / 4 & 2), 4, 2, i % 3 ? BROWN2 : PAPER2);
        }
    if (u == 3 && !field.replay) {      /* where everybody is */
        int mw = 150, mh = 58, mx = PW - mw - 10, my = VIEW_Y + VIEW_H - mh - 8;
        for (int j = my; j < my + mh; j++)
            for (int i = mx; i < mx + mw; i++)
                scr[j][i] = i == mx || i == mx + mw - 1 || j == my || j == my + mh - 1 || i == mx + mw / 2 ? mix(scr[j][i], 0xffffff, 120) : mix(scr[j][i], 0x04180c, 130);
        for (int k = 0; k < 2; k++)
            for (int i = 0; i < 16; i++)
                if (b->man[k][i].on)
                    fill(mx + lim(who[k * 16 + i].x * (mw - 4) / 16000, 0, mw - 4), my + lim(who[k * 16 + i].y * (mh - 4) / 16000, 0, mh - 4), 4, 4, kit(is_keeper(g, k, i) ? field.keeper[k].c1 : field.kits[k].c1, 1));
        fill(mx + lim(bx * (mw - 3) / 16000, 0, mw - 3), my + lim(by * (mh - 3) / 16000, 0, mh - 3), 3, 3, WHITE);
    }
    if (field.replay && field.frame / 8 % 3)
        glyphs(19, VIEW_Y + 31, "REPLAY", pal_[INK], 1, 0), glyphs(18, VIEW_Y + 30, "REPLAY", pal_[GOLD], 1, 0);
    if (field.wipe) {                   /* shutters, closing and opening */
        int t = field.wipe > 8 ? 16 - field.wipe : field.wipe;
        for (int i = 0; i < PW; i += 68)
            fill(i, VIEW_Y, 68 * t / 8, VIEW_H, INK);
    }
    unclip();
}
