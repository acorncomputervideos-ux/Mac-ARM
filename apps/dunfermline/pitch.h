#pragma once
/*
 * The match as it is seen (docs/DUNFERMLINE.md): a stand full of people, a
 * pitch, and twenty-two little men. match.h says what happened; here a move
 * is made up that ends that way, and played. Along the pitch x goes from 0
 * to 1000, across it y from 0 (the far side) to 1000.
 */
enum { V_WHISTLE, V_KICK, V_ROAR, V_GROAN, V_CLICK, V_CASH, V_NO, V_CLAP, V_LONG, V_PAPER, V_SOUNDS };
static void v_sound(int id);            /* the program's, or the test's */
static uint32_t v_seed = 12345;
static int vr(int n) { v_seed = v_seed * 1664525u + 1013904223u; return n > 0 ? (int)((v_seed >> 10) % (unsigned)n) : 0; }

enum { P_TOP = 125, P_BOTTOM = 243 };
static void seen(int x, int y, int *sx, int *sy)
{
    int v = (y * 750 + y * y / 4) / 1000;       /* nearer is larger */
    *sy = P_TOP + v * (P_BOTTOM - P_TOP) / 1000;
    int half = 184 + 46 * v / 1000;
    *sx = SW_ / 2 + (x - 500) * half / 500;
}
struct sprite { int x, y, tx, ty, speed, step; };       /* in eighths; step: how far he has run, for his legs */
enum { A_PASS, A_RUN, A_SHOT, A_WAIT, A_SHOW };
struct act { uint8_t kind, side, frames, arc; int8_t who; int16_t x, y, z; };
static struct {
    struct sprite man[2][16];
    int bx, by, bz, fx, fy, fz, tx, ty, tz;     /* the ball, whence and whither */
    int side, who;                      /* whose it is; who: -1 on its way */
    struct act act[14]; int nact, at, t;
    bool ends, party, still;            /* ends: they have changed over; still: waiting for a kick */
    int party_side, frame;
    struct kit kits[2], keeper[2];
    int full;                           /* of 100: how full the ground is */
} field;

static int way(int k) { return (k == 0) != field.ends ? 1 : -1; }       /* which way side k plays */
static int fwd(int k, int x) { return way(k) > 0 ? x : 1000 - x; }      /* x for side k: 0 its own goal */
static void home_of(const struct play *g, int k, int i, int *x, int *y) /* where he belongs, with the ball where it is */
{
    const struct player *p = &g->s[k].p[i];
    int slot = p->slot < 11 ? p->slot : 0;
    const struct place *q = &f_shape[g->s[k].shape].at[slot];
    int ball = fwd(k, field.bx / 8), up = p->role == R_GK ? 25 : 70 + q->y * 8 + (ball - 500) * 45 / 100, across = 60 + q->x * 88 / 10;
    if (p->role != R_GK) {
        if (g->s[k].bold == 2)
            up += 40;
        else if (g->s[k].bold == 0)
            up -= 35;
        across += (((way(k) > 0 ? field.by : 8000 - field.by) / 8) - across) / 5;
    } else {
        across = 500 + ((way(k) > 0 ? field.by : 8000 - field.by) / 8 - 500) / 10;
    }
    *x = fwd(k, lim(up, 20, 940)), *y = way(k) > 0 ? lim(across, 30, 970) : 1000 - lim(across, 30, 970);
}
static void line_up(const struct play *g, bool at_once)
{
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < 16; i++) {
            struct sprite *s = &field.man[k][i];
            int x, y;
            home_of(g, k, i, &x, &y);
            int half = fwd(k, x);       /* everybody in his own half */
            x = fwd(k, half > 480 ? 480 - (half - 480) / 6 : half * 9 / 10);
            s->tx = x * 8, s->ty = y * 8, s->speed = 40;
            if (at_once)
                s->x = s->tx, s->y = s->ty;
        }
}
static void field_new(const struct play *g)
{
    memset(&field, 0, sizeof field);
    field.bx = field.by = 4000, field.who = -1;
    field.kits[0] = kit_of(g->s[0].club), field.kits[1] = change_of(g->s[1].club, field.kits[0]);
    field.keeper[0] = (struct kit){ 0, 8, 8, 5 }, field.keeper[1] = (struct kit){ 0, 6, 6, 5 };
    for (int k = 0; k < 2; k++)
        if (near_(field.kits[0].c1, field.keeper[k].c1) > 4 || near_(field.kits[1].c1, field.keeper[k].c1) > 4)
            field.keeper[k].c1 = field.keeper[k].c2 = k ? 11 : 10;
    const struct game *f = &W.game[g->game];
    int holds = f->flags & G_NEUTRAL ? 6000 : W.club[f->home].holds * 10;
    field.full = lim(g->gate * 100 / MAX(holds, 1), 4, 100);
    line_up(g, true);
}
static void add_act(int kind, int side, int who, int x, int y, int z, int frames, int arc)
{
    if (field.nact < 14)
        field.act[field.nact++] = (struct act){ (uint8_t)kind, (uint8_t)side, (uint8_t)MAX(frames, 1), (uint8_t)arc, (int8_t)who, (int16_t)x, (int16_t)y, (int16_t)z };
}
static bool field_busy(void) { return field.at < field.nact; }
static int somebody(const struct play *g, int k, int from, int to, int but)     /* on the pitch, with a role between those */
{
    int n = 0, pick = -1;
    for (int i = 0; i < g->s[k].n; i++)
        if (f_on(&g->s[k].p[i]) && i != but && g->s[k].p[i].role >= from && g->s[k].p[i].role <= to && vr(++n) == 0)
            pick = i;
    return pick;
}
static void pass_to(const struct play *g, int k, int i, int x, int y, int arc)
{
    (void)g;
    int n = field.nact, fx = field.bx / 8, fy = field.by / 8;
    if (n)
        fx = field.act[n - 1].x, fy = field.act[n - 1].y;
    int d = MAX(ABS(fx - x), ABS(fy - y) * 2 / 3);
    add_act(A_PASS, k, i, x, y, 0, lim(d / (arc ? 26 : 30), 5, 22), arc);
}
static void field_idle(const struct play *g, int k)     /* the ball goes about in midfield */
{
    if (field_busy())
        return;
    field.nact = field.at = field.t = 0;
    int i = somebody(g, k, R_DR, R_FC, field.side == k ? field.who : -1), x, y;
    if (i < 0)
        return;
    home_of(g, k, i, &x, &y);
    x = lim(x + vr(80) - 40, 60, 940), y = lim(y + vr(80) - 40, 40, 960);
    pass_to(g, k, i, x, y, vr(4) ? 0 : 60);
    if (vr(2))
        add_act(A_RUN, k, i, lim(x + way(k) * (30 + vr(60)), 60, 940), lim(y + vr(80) - 40, 40, 960), 0, 10 + vr(6), 0);
}
static void field_move(const struct play *g, const struct event *e)     /* a move that ends as e says */
{
    int k = e->side, w = way(k), goal = w > 0 ? 1000 : 0, who = e->who, help = e->who2;
    bool pen = e->kind == EV_PEN_GOAL || e->kind == EV_PEN_MISS || e->kind == EV_SHOOT_IN || e->kind == EV_SHOOT_OUT, in = e->kind == EV_GOAL || e->kind == EV_PEN_GOAL || e->kind == EV_SHOOT_IN;
    if (who < 0)
        return;
    if (e->kind == EV_SAVE || e->kind == EV_BLOCK || pen)
        help = -1;
    field.nact = field.at = field.t = 0;
#define X_(v) (w > 0 ? (v) : 1000 - (v))
    int side = vr(2), sx = 880, sy = 420 + vr(160), wing = side ? 910 : 90;
    if (pen) {
        field.still = true;
        field.bx = X_(890) * 8, field.by = 4000, field.bz = 0, field.who = -1;
        for (int j = 0; j < 2; j++)
            for (int i = 0; i < 16; i++) {
                struct sprite *s = &field.man[j][i];
                bool keeper = j != k && g->s[j].p[i].role == R_GK;
                s->tx = X_(keeper ? 992 : 770 + (i * 7 + j * 3) % 12 * 3) * 8, s->ty = (keeper ? 500 : 180 + (i * 2 + j) * 20) * 8, s->speed = 100;
            }
        field.man[k][who].tx = X_(860) * 8, field.man[k][who].ty = 4000;
        add_act(A_WAIT, k, who, X_(890), 500, 0, 26, 0);
        sx = 890, sy = 500;
    } else if (e->how == H_CORNER) {
        int c = help >= 0 ? help : somebody(g, k, R_MR, R_MC, who);
        field.still = true;
        field.bx = X_(996) * 8, field.by = (side ? 996 : 4) * 8, field.who = -1;
        for (int j = 0; j < 2; j++)
            for (int i = 0; i < g->s[j].n; i++)
                if (g->s[j].p[i].role != R_GK && i % 4) {
                    struct sprite *s = &field.man[j][i];
                    s->tx = X_(880 + vr(90)) * 8, s->ty = (330 + vr(340)) * 8, s->speed = 90;
                }
        if (c >= 0)
            field.man[k][c].tx = X_(998) * 8, field.man[k][c].ty = (side ? 1000 : 0) * 8, field.man[k][c].speed = 130;
        add_act(A_WAIT, k, c, X_(996), side ? 996 : 4, 0, 24, 0);
        sx = 935, sy = 440 + vr(120);
        pass_to(g, k, who, X_(sx), sy, 150);
    } else if (e->how == H_FREE) {
        sx = 790, sy = 330 + vr(340);
        field.still = true;
        field.bx = X_(sx) * 8, field.by = sy * 8, field.who = -1;
        for (int i = 0, n = 0; i < g->s[!k].n; i++)     /* the wall */
            if (f_on(&g->s[!k].p[i]) && g->s[!k].p[i].role != R_GK && n < 4)
                field.man[!k][i].tx = X_(870) * 8, field.man[!k][i].ty = (sy + (500 - sy) / 3 - 40 + 26 * n++) * 8, field.man[!k][i].speed = 90;
        field.man[k][who].tx = X_(sx - 40) * 8, field.man[k][who].ty = sy * 8, field.man[k][who].speed = 110;
        add_act(A_WAIT, k, who, X_(sx), sy, 0, 28, 0);
    } else {
        int m = somebody(g, k, R_DR, R_MC, who);
        if (m >= 0 && m != help)
            pass_to(g, k, m, X_(430 + vr(120)), 250 + vr(500), 0);
        switch (e->how) {
        case H_CROSS:
            sx = 930, sy = 430 + vr(140);
            if (help >= 0) {
                pass_to(g, k, help, X_(700), wing, 40);
                add_act(A_RUN, k, help, X_(890), wing, 0, 14, 0);
            } else {
                pass_to(g, k, m >= 0 ? m : who, X_(880), wing, 40);
            }
            pass_to(g, k, who, X_(sx), sy, 130);
            break;
        case H_DRIBBLE:
            pass_to(g, k, who, X_(660), side ? 700 : 300, 0);
            add_act(A_RUN, k, who, X_(760), side ? 560 : 430, 0, 9, 0);
            add_act(A_RUN, k, who, X_(810), side ? 640 : 350, 0, 6, 0);
            sx = 880, sy = side ? 570 : 430;
            add_act(A_RUN, k, who, X_(sx), sy, 0, 8, 0);
            break;
        case H_LONG:
            sx = 740 + vr(40), sy = 300 + vr(400);
            pass_to(g, k, who, X_(sx), sy, 0);
            break;
        case H_SCRAMBLE:
            sx = 955, sy = 450 + vr(100);
            pass_to(g, k, help >= 0 ? help : who, X_(840), side ? 700 : 300, 0);
            pass_to(g, k, who, X_(930), 500 + (side ? 80 : -80), 30);
            pass_to(g, k, who, X_(sx), sy, 0);
            break;
        default:
            if (help >= 0)
                pass_to(g, k, help, X_(640), 300 + vr(400), 0);
            pass_to(g, k, who, X_(830), sy, 0);
            add_act(A_RUN, k, who, X_(sx), sy, 0, 6, 0);
            break;
        }
    }
    /* the end of it */
    if (e->kind == EV_OFFSIDE) {
        field.nact = MAX(field.nact - 1, 1);
        return;
    }
    int far = goal == 1000 ? 1 : -1, y = in ? (vr(2) ? 456 + vr(18) : 526 + vr(18)) : 470 + vr(60), fr = lim((1000 - sx) / 32, 5, 11);
    if (in) {
        add_act(A_SHOT, k, who, goal + far * 14, y, vr(16), fr, 0);
        add_act(A_SHOW, k, who, goal + far * 14, y, 0, 40, 0);
    } else if (e->kind == EV_SAVE || e->kind == EV_PEN_MISS || e->kind == EV_SHOOT_OUT) {
        add_act(A_SHOT, k, who, goal - far * 12, y, vr(10), fr, 0);
        add_act(A_WAIT, !k, f_keeper(&g->s[!k]), goal - far * 12, y, 0, 14, 0);
    } else if (e->kind == EV_POST) {
        add_act(A_SHOT, k, who, goal, vr(2) ? 446 : 554, 6, fr, 0);
        add_act(A_SHOT, !k, -2, goal - far * 130, 300 + vr(400), 0, 10, 0);
        add_act(A_WAIT, !k, -1, goal - far * 130, 500, 0, 8, 0);
    } else if (e->kind == EV_BLOCK) {
        int mx = X_((sx + 1000) / 2 - 20), my = (sy + 500) / 2;
        if (e->who2 >= 0) {
            field.man[!k][e->who2].tx = mx * 8, field.man[!k][e->who2].ty = my * 8, field.man[!k][e->who2].speed = 90;
        }
        add_act(A_SHOT, k, who, mx, my, 0, 4, 0);
        add_act(A_SHOT, !k, -2, X_(700), vr(2) ? 40 : 960, 0, 12, 50);
    } else {
        bool over = vr(2);
        add_act(A_SHOT, k, who, goal + far * 40, over ? 480 + vr(40) : vr(2) ? 360 + vr(50) : 590 + vr(50), over ? 44 : 6, fr + 1, 0);
        add_act(A_WAIT, !k, -1, goal + far * 40, 500, 0, 12, 0);
    }
#undef X_
}
static void walk(struct sprite *s)
{
    int dx = s->tx - s->x, dy = s->ty - s->y, d = MAX(ABS(dx), ABS(dy)) + MIN(ABS(dx), ABS(dy)) / 2;
    if (d <= s->speed || !d) {
        s->x = s->tx, s->y = s->ty, s->step = d ? s->step + 1 : 0;
        return;
    }
    s->x += dx * s->speed / d, s->y += dy * s->speed / d, s->step++;
}
static void field_step(const struct play *g)
{
    field.frame++;
    const struct act *a = field_busy() ? &field.act[field.at] : 0;
    if (a && field.t == 0) {            /* it begins */
        field.fx = field.bx, field.fy = field.by, field.fz = field.bz;
        field.side = a->side;
        if (a->kind == A_PASS || a->kind == A_RUN) {
            field.still = false;
            if (a->kind == A_PASS)
                field.who = -1;
            if (a->who >= 0) {          /* he will be there when it is */
                struct sprite *s = &field.man[a->side][a->who];
                s->tx = a->x * 8, s->ty = a->y * 8;
                int d = MAX(ABS(s->tx - s->x), ABS(s->ty - s->y)) + MIN(ABS(s->tx - s->x), ABS(s->ty - s->y)) / 2;
                s->speed = d / a->frames + 1;
            }
        } else if (a->kind == A_SHOT) {
            field.still = false, field.who = -1;
            if (a->who >= 0)
                v_sound(V_KICK);
            int kp = f_keeper(&g->s[!a->side]);
            if (kp >= 0 && a->who != -2) {
                bool late = field.at + 1 < field.nact && field.act[field.at + 1].kind == A_SHOW;
                struct sprite *s = &field.man[!a->side][kp];
                s->tx = fwd(!a->side, 12) * 8, s->ty = (late ? 500 + (a->y - 500) / 3 : a->y) * 8, s->speed = 60;
            }
        } else if (a->kind == A_SHOW) {
            field.party = true, field.party_side = a->side;
        } else if (a->kind == A_WAIT && a->who >= 0 && !field.still) {
            field.who = a->who;
        }
    }
    if (a) {
        field.t++;
        if (a->kind == A_PASS || a->kind == A_SHOT) {
            int t = field.t, n = a->frames;
            field.bx = field.fx + (a->x * 8 - field.fx) * t / n, field.by = field.fy + (a->y * 8 - field.fy) * t / n;
            field.bz = (field.fz * (n - t) + a->z * 8 * t) / n + a->arc * 8 * 4 * t * (n - t) / (n * n) / 4;
        } else if (a->kind == A_RUN && a->who >= 0) {
            field.who = a->who;
        }
        if (field.t >= a->frames) {
            if (a->kind == A_PASS)
                field.who = a->who;
            field.t = 0, field.at++;
        }
    }
    if (field.who >= 0 && !(a && (a->kind == A_PASS || a->kind == A_SHOT || a->kind == A_SHOW))) {      /* at his feet */
        const struct sprite *s = &field.man[field.side][field.who];
        field.bx = s->x + way(field.side) * 80, field.by = s->y + 30, field.bz = 0;
    }
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < 16; i++) {
            struct sprite *s = &field.man[k][i];
            bool busy = a && a->who == i && a->side == k;
            if (!field.still && !busy && !field.party && (field.frame + i * 5 + k * 3) % 8 == 0 && !(a && a->kind == A_SHOT)) {
                int x, y;
                home_of(g, k, i, &x, &y);
                s->tx = (x + vr(50) - 25) * 8, s->ty = (y + vr(50) - 25) * 8;
                s->speed = 24 + vr(16);
                if (k != field.side && g->s[k].p[i].role != R_GK && ABS(s->x - field.bx) + ABS(s->y - field.by) < 1300)   /* he closes in */
                    s->tx = field.bx + way(k) * -160, s->ty = field.by, s->speed = 40;
            }
            if (field.party && k == field.party_side && g->s[k].p[i].role != R_GK) {
                const struct sprite *h = &field.man[k][MAX(a && a->who >= 0 ? a->who : 0, 0)];
                if (s != h)
                    s->tx = h->x + ((i * 37) % 9 - 4) * 90, s->ty = h->y + ((i * 53) % 9 - 4) * 70, s->speed = 60;
            }
            walk(s);
        }
}

/* ---- drawing it ---- */
static void crowd(int x, int y, int w, int h, struct kit a, struct kit b, int full, int hop)
{
    static const uint8_t skin[4] = { SKIN1, SKIN1, SKIN2, SKIN3 }, coat[8] = { SLATE, GREY1, BROWN, STEEL, GREY2, GREEN2, BROWN2, RED2 };
    for (int r = 0; r * 5 < h; r++)
        for (int i = 0; i * 4 < w; i++) {
            int gx = x + i * 4 + (r & 1) * 2, gy = y + r * 5;
            unsigned p = speck(gx, gy + 7);
            box(gx, gy, 4, 5, r & 1 ? CONC2 : STEEL);
            if ((int)(p % 100) >= full)
                continue;
            struct kit k = i * 4 < w * 4 / 5 ? a : b;
            int up = hop && (p >> 9) % 3 != 0 && (hop + (int)(p >> 7)) % 4 < 2;
            int c = (p >> 12) % 5 < 3 ? kit((p >> 15) & 1 ? k.c1 : k.c2, 1) : coat[(p >> 16) & 7];
            box(gx, gy + 2 - up, 3, 3, c), box(gx + 1, gy - up, 1, 2, skin[(p >> 20) & 3]);
            if (up)
                dot(gx, gy, skin[(p >> 20) & 3]), dot(gx + 2, gy, skin[(p >> 20) & 3]);
        }
}
static void pitch_line(int x0, int y0, int x1, int y1)
{
    int a, b, c, d;
    seen(x0, y0, &a, &b), seen(x1, y1, &c, &d);
    line_(a, b, c, d, GREY4);
}
static void little_man(int x, int y, struct kit k, int skin, int hair, int step, bool dive, int face, bool arms)     /* x, y: his feet */
{
    int s = kit(k.c1, 1), t = kit(k.pattern == 1 || k.pattern == 2 || k.pattern == 4 || k.pattern == 5 ? k.c2 : k.c1, 1), sl = kit(k.pattern == 3 ? k.c2 : k.c1, k.pattern == 3 ? 1 : 0), sh = kit(k.shorts, 1);
    box(x - 3, y, 7, 1, GRASS0);
    if (dive) {                         /* full stretch */
        box(x - 5, y - 4, 3, 2, sh), box(x - 7, y - 3, 2, 1, skin), box(x - 2, y - 5, 5, 3, s), box(x + 3, y - 6, 2, 2, skin), box(x + 5, y - 7, 3, 1, skin);
        return;
    }
    int f = step / 2 % 4;
    box(x - 1, y - 12, 3, 1, hair), box(x - 1, y - 11, 3, 2, skin);
    if (face < 0)
        dot(x + 1, y - 11, hair);
    else
        dot(x - 1, y - 11, hair);
    box(x - 1, y - 9, 3, 4, s);
    if (k.pattern == 1)
        box(x, y - 9, 1, 4, t);
    else if (k.pattern == 2)
        box(x - 1, y - 8, 3, 1, t), box(x - 1, y - 6, 3, 1, t);
    else if (k.pattern == 4)
        box(x + 1, y - 9, 1, 4, t);
    else if (k.pattern == 5)
        box(x - 1, y - 8, 3, 1, t);
    if (arms) {
        dot(x - 2, y - 10, sl), dot(x + 2, y - 10, sl), dot(x - 3, y - 11, skin), dot(x + 3, y - 11, skin);
    } else {
        dot(x - 2, y - 9, sl), dot(x + 2, y - 9, sl);
        dot(x - 2 - (f == 1), y - 8 + (f != 1), skin), dot(x + 2 + (f == 3), y - 8 + (f != 3), skin);
    }
    box(x - 1, y - 5, 3, 2, sh);
    if (!step || f == 0 || f == 2) {
        box(x - 1, y - 3, 1, 2, skin), box(x + 1, y - 3, 1, 2, skin), dot(x - 1, y - 1, INK), dot(x + 1, y - 1, INK);
    } else {
        dot(x - 1, y - 3, skin), dot(x + 1, y - 3, skin), dot(x - 2, y - 2, skin), dot(x + 2, y - 2, skin), dot(x + (f == 1 ? 3 : -3), y - 2, INK), dot(x + (f == 1 ? -2 : 2), y - 1, INK);
    }
}
static void draw_field(const struct play *g, int y0)    /* from y0 down to P_BOTTOM + 4 */
{
    static const char *const boards[6] = { "TARTAN TAXIS", "BRIDIE & SONS", "NINEFOLD", "FORTH FISH SUPPERS", "MUCKLE TYRES", "ABBEY GLAZING" };
    clip(0, y0, SW_, P_BOTTOM + 4 - y0);
    shade(0, y0, SW_, 10, DUSK0, SEA);
    box(0, y0 + 6, SW_, 2, GREY2), box(0, y0 + 8, SW_, 3, STEEL);       /* the roof of the stand */
    crowd(0, y0 + 11, SW_, P_TOP - 8 - y0 - 11, field.kits[0], field.kits[1], field.full, field.party ? field.frame : 0);
    for (int x = 58; x < SW_; x += 119)
        box(x, y0 + 8, 2, P_TOP - 16 - y0, GREY1);
    for (int i = 0, x = 0; x < SW_; i++) {
        static const uint8_t board[4] = { GREY4, SEA, GOLD, RED2 }, ink[4] = { RED2, GOLD, INK, WHITE };
        int w = width(boards[i % 6]) + 14;
        box(x, P_TOP - 11, w, 9, board[i & 3]), text(x + 7, P_TOP - 10, boards[i % 6], ink[i & 3]), x += w;
    }
    box(0, P_TOP - 2, SW_, 1, INK);
    for (int y = P_TOP - 1; y < P_BOTTOM + 4; y++) {    /* the grass, mown in bands */
        int half = 184 + 46 * (y - P_TOP) / (P_BOTTOM - P_TOP);
        for (int b = -2; b < 12; b++) {
            int a = SW_ / 2 + (b * 100 - 500) * half / 500, c = SW_ / 2 + (b * 100 - 400) * half / 500;
            fade(2 * a, 2 * y, 2 * (c - a), 2, b & 1 ? 0x2a7038 : 0x3a8842, b & 1 ? 0x2a7038 : 0x3a8842);
        }
    }
    static const int16_t ring[24][2] = { { 1000, 0 }, { 966, 259 }, { 866, 500 }, { 707, 707 }, { 500, 866 }, { 259, 966 }, { 0, 1000 }, { -259, 966 }, { -500, 866 }, { -707, 707 }, { -866, 500 }, { -966, 259 },
                                         { -1000, 0 }, { -966, -259 }, { -866, -500 }, { -707, -707 }, { -500, -866 }, { -259, -966 }, { 0, -1000 }, { 259, -966 }, { 500, -866 }, { 707, -707 }, { 866, -500 }, { 966, -259 } };
    pitch_line(0, 0, 1000, 0), pitch_line(0, 1000, 1000, 1000), pitch_line(0, 0, 0, 1000), pitch_line(1000, 0, 1000, 1000), pitch_line(500, 0, 500, 1000);
    for (int i = 0; i < 24; i++)
        pitch_line(500 + ring[i][0] * 87 / 1000, 500 + ring[i][1] * 135 / 1000, 500 + ring[(i + 1) % 24][0] * 87 / 1000, 500 + ring[(i + 1) % 24][1] * 135 / 1000);
    for (int e = 0; e < 2; e++) {
#define E_(v) (e ? 1000 - (v) : (v))
        pitch_line(E_(0), 205, E_(157), 205), pitch_line(E_(0), 795, E_(157), 795), pitch_line(E_(157), 205, E_(157), 795);
        pitch_line(E_(0), 365, E_(52), 365), pitch_line(E_(0), 635, E_(52), 635), pitch_line(E_(52), 365, E_(52), 635);
        int x, y;
        seen(E_(110), 500, &x, &y), dot(x, y, WHITE);
        int ax, ay, bx, by, out = e ? 9 : -9;           /* the goal: posts, bar and net */
        seen(E_(0), 440, &ax, &ay), seen(E_(0), 560, &bx, &by);
        for (int i = 0; i <= 9; i += 3)
            line_(ax + (e ? i : -i), ay - 11 + i / 3, bx + (e ? i : -i), by - 11 + i / 3, GREY2);
        for (int i = 0; i <= by - ay; i += 3)
            line_(ax + (bx - ax) * i / MAX(by - ay, 1) + out, ay + i - 8, ax + (bx - ax) * i / MAX(by - ay, 1) + out, ay + i, GREY2);
#undef E_
    }
    /* the men, far ones first, and the ball in its turn */
    struct { int16_t y; int8_t k, i; } order[33];
    int n = 0;
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < g->s[k].n; i++)
            if (f_on(&g->s[k].p[i]))
                order[n].y = (int16_t)(field.man[k][i].y / 8), order[n].k = (int8_t)k, order[n++].i = (int8_t)i;
    order[n].y = (int16_t)(field.by / 8), order[n].k = 2, order[n++].i = 0;
    for (int i = 1; i < n; i++)
        for (int j = i; j && order[j].y < order[j - 1].y; j--) {
            __typeof__(order[0]) t = order[j];
            order[j] = order[j - 1], order[j - 1] = t;
        }
    for (int q = 0; q < n; q++) {
        int k = order[q].k, i = order[q].i, x, y;
        if (k == 2) {
            seen(field.bx / 8, field.by / 8, &x, &y);
            box(x - 1, y, 3, 1, GRASS0);
            int z = field.bz * 3 / 16;
            box(x - 1, y - 2 - z, 3, 2, WHITE), dot(x, y - 3 - z, WHITE), dot(x + 1, y - 1 - z, GREY2);
            continue;
        }
        const struct sprite *s = &field.man[k][i];
        const struct man *m = f_man(&g->s[k].p[i]);
        seen(s->x / 8, s->y / 8, &x, &y);
        static const uint8_t hair[4] = { BROWN2, INK, BROWN, GOLD2 };
        bool gk = g->s[k].p[i].role == R_GK, dive = gk && field_busy() && field.act[field.at].kind == A_SHOT && field.act[field.at].side != k && field.t > 3 && ABS(s->ty - s->y) > 60;
        little_man(x, y, gk ? field.keeper[k] : field.kits[k], SKIN2, hair[m->first % 4], s->step, dive, way(k), field.party && k == field.party_side && field.frame / 3 % 2);
        if (field.who == i && field.side == k && !field.party) {
            const char *nm = f_last(m);
            shadowed(lim(x - width(nm) / 2, 2, SW_ - width(nm) - 2), y - 22, nm, WHITE);
        }
    }
    unclip();
}
