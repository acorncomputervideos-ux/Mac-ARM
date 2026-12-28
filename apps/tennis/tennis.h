#pragma once
/*
 * New Balls Please: tennis by the real rules (original; docs/NATIVE.md). No
 * drawing and no system calls: tests/host/test_tennis.c plays it by itself.
 * Places are in centimetres from the middle of the net, times 256: x to the
 * right, y toward us, z up. Side 0 is the near one, side 1 the far one.
 * Time is ticks, 60 a second; tn_step() is one of them.
 */
#include <stdbool.h>
#include <stdint.h>

enum { Q = 256, FALL = 70, SIDE = 412, BASE = 1189, BOX = 640, NET = 91 };
enum { IN_L = 1, IN_R = 2, IN_U = 4, IN_D = 8, IN_DRIVE = 16, IN_SLICE = 32, IN_LOB = 64, IN_HIT = IN_DRIVE | IN_SLICE | IN_LOB };
enum { P_WAIT, P_TOSS, P_RALLY, P_DONE, P_OVER };
enum { WHY_NONE, WHY_OUT, WHY_NET, WHY_TWICE, WHY_ACE, WHY_DOUBLE, WHY_FAULT, WHY_LET, WHY_BODY };
enum { SO_HIT = 200, SO_SMASH, SO_SLICE, SO_LOB, SO_BOUNCE, SO_NET, SO_CLAP, SO_OOH, SO_OUT, SO_TOSS, SO_WHIFF, SO_CLICK, SO_PICK, SO_WIN, SO_CHEER, SO_LET, SO_MEOW };
enum { A_READY, A_RUN, A_FORE, A_BACK, A_OVER, A_GLAD, A_SAD, A_SERVE };
enum { PEOPLE = 8, COURTS = 5, LEVELS = 4 };
/* out of ten: legs, arm, eye (how little goes astray), serve; and what they like, of 16: slices, lobs, short ones, the net */
static const struct person { const char *name, *what; uint8_t legs, arm, eye, serve, slice, lob, shorts, net; } people[PEOPLE] = {
    { "Penny Backhand", "Good at everything, and says so", 8, 7, 8, 7, 3, 1, 1, 1 },
    { "Bernard Lobb", "Up it goes. Bring a cushion.", 5, 5, 7, 5, 2, 7, 1, 0 },
    { "Rocket Rita", "Hits first and looks afterwards", 8, 10, 7, 10, 1, 0, 0, 2 },
    { "Dot Dropshot", "Eighty-one, and still got it", 5, 4, 10, 4, 6, 2, 6, 1 },
    { "Hank Spindle", "All arms and legs, mostly arms", 7, 7, 6, 10, 2, 1, 1, 5 },
    { "Professor Spin", "Has worked it all out on paper", 6, 6, 9, 6, 11, 1, 3, 1 },
    { "Betty Baseline", "Will still be here on Tuesday", 9, 6, 9, 5, 1, 2, 0, 0 },
    { "Edwin", "A cat. Nobody has beaten him yet.", 10, 9, 10, 9, 3, 1, 2, 2 },
};
static const struct court { const char *name, *what; uint8_t pace, lift; } courts[COURTS] = {      /* of 256: what a bounce leaves */
    { "The Lawn", "Fast and low, with strawberries", 214, 158 },
    { "The Clay", "Slow and high. Mind your socks.", 172, 204 },
    { "The Arena", "Hard, blue and fair", 196, 186 },
    { "The Rooftop", "Don't chase the wide ones", 204, 190 },
    { "The Pier", "Planks, gulls, sea air", 184, 178 },
};
struct player { int32_t x, y; int16_t swing, ran; uint8_t who, kind, act, press, hold; int8_t side; uint16_t anim; int32_t goal; int16_t wait; uint8_t plan, aim; };  /* kind 0: a person; else 1 to LEVELS */
static struct {
    struct player p[2];
    struct { int32_t x, y, z, vx, vy, vz; uint8_t live, bounces, slice, cord, fresh; int8_t by; int16_t speed; } b;
    uint8_t phase, court, server, second, box, why, tie, quick;
    int8_t won;                                         /* whose point it was */
    int16_t wait, rally, longest;
    uint8_t pts[2], games[2], sets[2], was[3][2], played, to_games, to_sets;
    uint16_t aces[2], doubles[2], winners[2], total[2], fastest[2];
    uint32_t seed, ticks;
    int8_t champion;
} tn;

/* what the program does about it */
static void tn_sound(int id);
static void tn_mark(int x, int y);                      /* it bounced there */
static void tn_said(void);                              /* the umpire has something to say */

static int tn_rand(int n) { tn.seed = tn.seed * 1664525u + 1013904223u; return (int)((tn.seed >> 8) % (uint32_t)(n < 1 ? 1 : n)); }
static int tn_abs(int v) { return v < 0 ? -v : v; }
static int tn_near(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static int tn_root(int v) { int r = 0; for (int b = 1 << 14; b; b >>= 1) if ((r + b) * (r + b) <= v) r += b; return r; }
static int up_to(int side) { return side ? -1 : 1; }    /* their side of the net */
static int legs(const struct player *p) { return 1550 + people[p->who].legs * 85; }            /* Q cm a tick */

/* ---- the score ---- */
static int serving(void)                                /* who serves this point */
{
    if (!tn.tie)
        return tn.server;
    return ((tn.pts[0] + tn.pts[1] + 1) / 2 & 1) ^ tn.server;
}
static void serve_ready(void)
{
    int s = serving(), n = tn.pts[0] + tn.pts[1];
    tn.box = n & 1;                                     /* 0 from the right, 1 from the left */
    int right = up_to(s) * (tn.box ? -1 : 1);
    for (int i = 0; i < 2; i++) {
        struct player *p = &tn.p[i];
        p->x = (i == s ? right * 110 : -right * 270) * Q, p->y = up_to(i) * (i == s ? BASE + 24 : BASE + 90) * Q;
        p->swing = 0, p->act = i == s ? A_SERVE : A_READY, p->press = 0, p->plan = 0, p->wait = (int16_t)(40 + tn_rand(50));
        p->hold = 0xff;
    }
    tn.b.live = 0, tn.b.cord = 0, tn.b.bounces = 0, tn.rally = 0, tn.b.by = (int8_t)s;
    tn.phase = P_WAIT, tn.wait = 0;
}
static bool point_to(int side)                          /* true: that was the match */
{
    int o = !side;
    tn.pts[side]++, tn.total[side]++;
    int need = tn.tie ? 7 : 4;
    if (tn.pts[side] < need || tn.pts[side] - tn.pts[o] < 2) {
        if (!tn.tie && tn.pts[0] >= 4 && tn.pts[1] >= 4)
            tn.pts[0] = tn.pts[1] = 3;                  /* deuce again */
        return false;
    }
    bool tie = tn.tie;
    tn.pts[0] = tn.pts[1] = 0, tn.tie = 0;
    tn.games[side]++;
    tn.server ^= 1;
    if (tie || (tn.games[side] >= tn.to_games && tn.games[side] - tn.games[o] >= 2)) {
        tn.was[tn.played][0] = tn.games[0], tn.was[tn.played][1] = tn.games[1];
        tn.played++, tn.sets[side]++;
        tn.games[0] = tn.games[1] = 0;
        if (tn.sets[side] >= tn.to_sets) {
            tn.champion = (int8_t)side;
            return true;
        }
    } else if (tn.games[0] == tn.to_games && tn.games[1] == tn.to_games) {
        tn.tie = 1;
    }
    return false;
}
static void tn_new(uint32_t seed, int a, int b, int kind_a, int kind_b, int court, int games, int sets)
{
    uint8_t *z = (uint8_t *)&tn;
    for (uint32_t i = 0; i < sizeof tn; i++) z[i] = 0;
    tn.seed = seed, tn.court = (uint8_t)court, tn.to_games = (uint8_t)games, tn.to_sets = (uint8_t)sets, tn.champion = -1;
    tn.p[0].who = (uint8_t)a, tn.p[1].who = (uint8_t)b, tn.p[0].kind = (uint8_t)kind_a, tn.p[1].kind = (uint8_t)kind_b;
    tn.server = (uint8_t)tn_rand(2);
    serve_ready();
}

/* ---- the ball ---- */
static void over(int to, int why)
{
    if (tn.phase == P_DONE)
        return;
    tn.why = (uint8_t)why, tn.won = (int8_t)to;
    tn.phase = P_DONE, tn.wait = 0;
    if (to >= 0) {
        if (why == WHY_ACE) tn.aces[to]++;
        if (why == WHY_DOUBLE) tn.doubles[!to]++;
        if (why == WHY_TWICE) tn.winners[to]++;
        for (int i = 0; i < 2; i++)
            tn.p[i].act = i == to ? A_GLAD : A_SAD, tn.p[i].anim = 0, tn.p[i].swing = 0;
        if (tn.rally > tn.longest)
            tn.longest = tn.rally;
        tn.second = 0;
    }
    tn_said();
    tn_sound(why == WHY_ACE || tn.rally > 9 ? SO_CHEER : why == WHY_TWICE ? SO_CLAP : why == WHY_FAULT || why == WHY_LET ? SO_LET : SO_OUT);
}
static void fault(void)
{
    if (tn.second)
        over(!serving(), WHY_DOUBLE);
    else
        tn.second = 1, over(-1, WHY_FAULT);
}
static void landed(void)
{
    int x = tn.b.x / Q, y = tn.b.y / Q, by = tn.b.by, far = up_to(!by) * y;
    tn_mark(x, y);
    tn_sound(SO_BOUNCE);
    if (tn.phase != P_RALLY)
        return;
    tn.b.bounces++;
    if (tn.b.bounces == 1) {
        if (tn.b.fresh) {                               /* a serve: into the box across */
            int across = -up_to(by) * (tn.box ? -1 : 1);
            bool in = far >= 0 && far <= BOX + 6 && tn_abs(x) <= SIDE + 6 && x * across >= -6;
            if (!in)
                fault();
            else if (tn.b.cord)
                over(-1, WHY_LET);
        } else if (far < 0 || far > BASE + 6 || tn_abs(x) > SIDE + 6) {
            over(!by, far < 0 ? WHY_NET : WHY_OUT);
        }
    } else {
        over(by, tn.b.fresh ? WHY_ACE : WHY_TWICE);
    }
}
static void ball_step(void)
{
    if (!tn.b.live)
        return;
    int32_t was = tn.b.y;
    tn.b.vz -= FALL;
    tn.b.x += tn.b.vx, tn.b.y += tn.b.vy, tn.b.z += tn.b.vz;
    if ((was > 0) != (tn.b.y > 0) && tn_abs(tn.b.x) < 560 * Q) {
        int h = tn.b.z / Q, top = NET + tn_abs(tn.b.x) / Q * 16 / 500;
        if (h < top - 5) {                              /* into the net */
            tn.b.y = was > 0 ? 6 * Q : -6 * Q;
            tn.b.vy = -tn.b.vy / 9, tn.b.vx /= 4, tn.b.vz = tn.b.vz > 0 ? 0 : tn.b.vz / 2;
            tn_sound(SO_NET);
            if (tn.phase == P_RALLY) {
                if (tn.b.fresh) fault();
                else over(!tn.b.by, WHY_NET);
            }
        } else if (h < top + 5) {                       /* the top of it: anybody's */
            tn.b.cord = 1;
            tn.b.vy = tn.b.vy * 2 / 5, tn.b.vx = tn.b.vx * 2 / 5, tn.b.vz = Q / 2 + tn_rand(Q);
            tn_sound(SO_NET);
        }
    }
    if (tn.b.z <= 0 && tn.b.vz < 0) {
        const struct court *c = &courts[tn.court];
        int lift = c->lift * (tn.b.slice ? 170 : 256) / 256;
        tn.b.z = 0;
        tn.b.vz = -tn.b.vz * lift / 256;
        tn.b.vx = tn.b.vx * c->pace / 256, tn.b.vy = tn.b.vy * (tn.b.slice ? c->pace + 14 : c->pace) / 256;
        if (tn.b.vz < 150)
            tn.b.vz = 0;
        if (tn_abs(tn.b.vx) + tn_abs(tn.b.vy) + tn.b.vz > 200)
            landed();
    }
    if (tn_abs(tn.b.y) > 1900 * Q)                      /* the back wall */
        tn.b.y = (tn.b.y > 0 ? 1900 : -1900) * Q, tn.b.vy = -tn.b.vy / 4, tn.b.vx /= 2;
    if (tn_abs(tn.b.x) > 1150 * Q)
        tn.b.x = (tn.b.x > 0 ? 1150 : -1150) * Q, tn.b.vx = -tn.b.vx / 4;
}
/* From where it is to (tx, ty) on the ground at `speed` cm a tick, over the net by `clear`. */
static void send(int by, int tx, int ty, int speed, int clear, bool slice)
{
    int x = tn.b.x / Q, y = tn.b.y / Q, z = tn.b.z / Q, dx = tx - x, dy = ty - y;
    int t = tn_root(dx * dx + dy * dy) / (speed < 8 ? 8 : speed), dn = tn_abs(y), all = tn_abs(dy) < 1 ? 1 : tn_abs(dy);
    t = t < 10 ? 10 : t;
    for (; t < 170; t += t > 60 ? 3 : 1) {              /* slower is higher */
        int vz = (-z * Q + FALL * t * (t + 1) / 2) / t, k = t * dn / all, h = (z * Q + vz * k - FALL * k * (k + 1) / 2) / Q;
        if (h >= NET + clear)
            break;
    }
    tn.b.vx = dx * Q / t, tn.b.vy = dy * Q / t, tn.b.vz = (-z * Q + FALL * t * (t + 1) / 2) / t;
    tn.b.by = (int8_t)by, tn.b.bounces = 0, tn.b.cord = 0, tn.b.slice = slice, tn.b.live = 1;
    int v = tn_root((dx / 4) * (dx / 4) + (dy / 4) * (dy / 4)) * 4 / t;
    tn.b.speed = (int16_t)(v * 60 * 36 / 1000);         /* km an hour */
    if (tn.b.speed > tn.fastest[by])
        tn.fastest[by] = (uint16_t)tn.b.speed;
}

/* ---- a stroke ---- */
enum { SWING = 24, SWEET = 7 };
static int stretch_of(const struct player *p) { return 105 + people[p->who].legs * 3; }
static bool may_hit(int i)
{
    return tn.phase == P_RALLY && tn.b.live && tn.b.by != i && !(tn.b.fresh && !tn.b.bounces) && tn.b.y * up_to(i) > 0;
}
static void stroke(int i)                               /* the ball is there, and the racket */
{
    struct player *p = &tn.p[i];
    const struct person *m = &people[p->who];
    int up = up_to(i), late = tn_abs(p->swing - SWEET), dx = tn_abs(tn.b.x - p->x) / Q, z = tn.b.z / Q;
    int off = late * 9 + (dx > 70 ? (dx - 70) * 2 : 0) + (p->ran > 10 ? 12 : 0) + (tn.b.speed > 75 ? (tn.b.speed - 75) / 2 : 0), aim = p->hold;
    int stray = 40 + (10 - m->eye) * 9 + off * (22 - m->eye) / 12, dump = 2 + (10 - m->eye) / 2 + off / 8;
    int deep = up > 0 ? IN_U : IN_D, shorter = up > 0 ? IN_D : IN_U;
    int tx = aim & IN_L ? -318 : aim & IN_R ? 318 : (tn.b.x - p->x) / Q * up / 2 + tn_rand(120) - 60, ty = aim & shorter ? 420 : aim & deep ? 1010 : 850;
    if (p->kind)                                        /* the computer's have a level too */
        stray += 14 + (LEVELS - p->kind) * 30, dump += (LEVELS - p->kind) * 2;
    else
        stray = stray * 2 / 3, dump = dump * 2 / 3;     /* and people are forgiven */
    tx += tn_rand(2 * stray + 1) - stray, ty += (tn_rand(2 * stray + 1) - stray) * 5 / 4;
    int speed = 24 + m->arm * 5 / 2 - off / 9, clear = 22 + tn_rand(26);
    bool slice = false, high = z > 165;
    if (p->press & IN_LOB && !(high && p->press & IN_DRIVE)) {
        speed = 13, clear = 250 + tn_rand(90), ty = aim & shorter ? 300 : ty + 70, dump = 0, stray = stray * 4 / 3;
        if (aim & shorter) speed = 16, clear = 40 + tn_rand(20);        /* a drop shot, really */
        tn_sound(SO_LOB);
    } else if (p->press & IN_SLICE) {
        speed = speed * 3 / 4, slice = true, clear = 12 + tn_rand(22);
        ty = aim & shorter ? 330 : ty;
        tn_sound(SO_SLICE);
    } else if (high) {
        speed = 52 + m->arm * 2, clear = 10, ty = aim & shorter ? 560 : 800, dump = 2, stray = stray * 2 / 3;
        tn_sound(SO_SMASH);
    } else {
        tn_sound(SO_HIT);
    }
    send(i, tx, -up * ty, speed, clear, slice);
    if (tn_rand(100) < dump)                            /* not quite over */
        tn.b.vz -= 60 + tn_rand(500);
    tn.b.fresh = 0;
    tn.rally++;
    tn.p[!i].plan = 0;
}
static void serve_hit(int i)
{
    struct player *p = &tn.p[i];
    const struct person *m = &people[p->who];
    int up = up_to(i), h = tn.b.z / Q, best = 262, off = tn_abs(h - best) / 4, aim = p->hold, across = -up * (tn.box ? -1 : 1);
    int stray = 44 + (10 - m->eye) * 7 + off * 2 + (p->kind ? (LEVELS - p->kind) * 13 : 0);
    int wide = across > 0 ? IN_R : IN_L, tee = across > 0 ? IN_L : IN_R;
    int tx = across * (aim & wide ? 330 : aim & tee ? 60 : 200), ty = 520;
    int speed = 40 + m->serve * 5 / 2 - off / 3, clear = 4 + tn_rand(22) - (off > 24 && tn_rand(2) ? 30 : 0);
    bool slice = false;
    if (p->press & IN_SLICE) speed = speed * 4 / 5, slice = true, ty = 470;
    if (p->press & IN_LOB) speed = 24, clear = 40, ty = 450, stray = stray * 3 / 4;
    if (tn.second && p->kind) speed = speed * 3 / 4, stray = stray * 2 / 3;
    if (!p->kind) stray = stray / 2;
    tx += tn_rand(2 * stray + 1) - stray, ty += tn_rand(2 * stray + 1) - stray;
    send(i, tx, -up * ty, speed, clear, slice);
    if (tn_rand(100) < (tn.second ? 5 : 9) + off / 3)
        tn.b.vz -= 200 + tn_rand(260);
    tn.b.fresh = 1, tn.rally = 1;
    tn.phase = P_RALLY, tn.wait = 0;
    p->act = A_OVER, p->anim = 0, p->swing = 8;
    tn_sound(off < 6 ? SO_SMASH : SO_HIT);
}

/* ---- people, and the computer's people ---- */
static bool meet(int i, int *mx, int *when)             /* where along the line they stand on it will come to hand */
{
    struct { int32_t x, y, z, vx, vy, vz; } b = { tn.b.x, tn.b.y, tn.b.z, tn.b.vx, tn.b.vy, tn.b.vz };
    int up = up_to(i), bounces = tn.b.bounces, best = -1, score = 1 << 30;
    const struct court *c = &courts[tn.court];
    struct player *p = &tn.p[i];
    for (int t = 1; t < 170; t++) {
        b.vz -= FALL, b.x += b.vx, b.y += b.vy, b.z += b.vz;
        if (b.z <= 0 && b.vz < 0) {
            if (++bounces > 1)
                break;
            b.z = 0, b.vz = -b.vz * (c->lift * (tn.b.slice ? 170 : 256) / 256) / 256, b.vx = b.vx * c->pace / 256, b.vy = b.vy * (tn.b.slice ? c->pace + 14 : c->pace) / 256;
        }
        int y = b.y / Q * up, z = b.z / Q;
        if (y < 70 || y > 1700 || (tn.b.fresh && !bounces) || z > 215)
            continue;
        int dx = b.x - p->x, dy = b.y - p->y, far = (tn_abs(dx) + tn_abs(dy)) / legs(p);
        int s = (far > t ? 4000 + (far - t) * 60 : far * 3) + tn_abs(z - 95) + (bounces ? 0 : 60) + (y > BASE + 250 ? 40 : 0);
        if (s < score)
            score = s, best = t, *mx = b.x, p->goal = b.y;
    }
    *when = best;
    return best > 0;
}
static int bot(int i)
{
    struct player *p = &tn.p[i], *o = &tn.p[!i];
    const struct person *m = &people[p->who];
    int up = up_to(i), in = 0, lv = p->kind;
    if (tn.phase == P_WAIT && serving() == i) {
        if (++tn.wait < p->wait + 30)
            return 0;
        p->aim = (uint8_t)(tn_rand(3) == 0 ? 0 : tn_rand(2) ? IN_L : IN_R);
        p->plan = (uint8_t)(tn.second ? (tn_rand(2) ? IN_SLICE : IN_LOB) : tn_rand(16) < m->slice ? IN_SLICE : IN_DRIVE);
        p->goal = 262 - tn_rand((LEVELS - lv) * 9 + 4);
        return IN_DRIVE;
    }
    if (tn.phase == P_TOSS && serving() == i)
        return p->aim | (tn.b.vz < 0 && tn.b.z / Q <= p->goal ? p->plan : 0);
    if (tn.phase != P_RALLY)
        return 0;
    int tx, ty, when = 0, mx = 0, slack = 14;
    if (tn.b.by != i) {
        if (!p->plan) {                                 /* the moment it takes to see it */
            p->plan = 1, p->wait = (int16_t)(5 + (LEVELS - lv) * 6 + tn_rand(9) - m->legs / 3 + (tn.b.fresh ? tn_rand(tn_rand(4) ? 14 : 44) : 0));
            p->aim = 0;
        }
        if (p->wait > 0) {
            p->wait--;
            return 0;
        }
        if (!meet(i, &mx, &when))
            return 0;
        int side = mx > p->x ? 1 : -1;
        tx = mx / Q - side * 46, ty = p->goal / Q;
        if (tn_abs(mx - p->x) < 80 * Q)
            tx = p->x / Q;
        if (!p->aim) {                                  /* what to do with it */
            bool deep_man = tn_abs(o->y) > 900 * Q;
            int k = tn_rand(16);
            p->aim = o->x > 60 * Q ? IN_L : o->x < -60 * Q ? IN_R : tn_rand(2) ? IN_L : IN_R;
            if (tn_rand(8) > lv + 2)
                p->aim ^= IN_L | IN_R;
            if (tn_rand(5) > lv)
                p->aim = 0x80;
            p->plan = IN_DRIVE;
            if (k < m->slice) p->plan = IN_SLICE;
            else if (k < m->slice + m->lob || (!deep_man && tn_rand(3) == 0)) p->plan = IN_LOB;
            p->aim |= tn_rand(16) < m->shorts && deep_man ? (up > 0 ? IN_D : IN_U) : tn_rand(3) ? (up > 0 ? IN_U : IN_D) : 0;
            p->aim |= 0x80;
        }
        if (when > 0 && when <= SWEET + 1 && !p->swing && tn_abs(mx - p->x) < stretch_of(p) * Q && tn_rand(8) < lv + 5)
            return (p->aim & 15) | p->plan;
        if (p->swing)
            return p->aim & 15;
        if (tn.b.fresh && !tn.b.bounces)
            slack = 24;
    } else {                                            /* back to the middle, or up to the net */
        tx = o->x / Q / 9, ty = up * (m->net > 3 && tn.rally > 2 ? 330 : BASE + 60);
        slack = 30;
    }
    if (p->x / Q < tx - slack) in |= IN_R;
    if (p->x / Q > tx + slack) in |= IN_L;
    if (p->y / Q < ty - slack) in |= IN_D;
    if (p->y / Q > ty + slack) in |= IN_U;
    return in;
}
static void player_step(int i, int in)
{
    struct player *p = &tn.p[i];
    int up = up_to(i), fresh = in & ~p->hold & IN_HIT;
    bool serves = serving() == i && (tn.phase == P_WAIT || tn.phase == P_TOSS);
    p->hold = (uint8_t)in, p->anim++;
    if (tn.phase == P_DONE || tn.phase == P_OVER)
        return;
    if (serves) {
        int right = up * (tn.box ? -1 : 1);
        if (tn.phase == P_WAIT) {
            if (in & (IN_L | IN_R)) {
                p->x += (in & IN_L ? -1 : 1) * legs(p) / 3;
                int a = p->x * right / Q;
                p->x = tn_near(a, 16, 380) * right * Q;
            }
            p->act = A_SERVE, p->anim = 0;
            if (fresh) {
                tn.phase = P_TOSS;
                tn.b.x = p->x + right * 14 * Q, tn.b.y = p->y - up * 26 * Q, tn.b.z = 150 * Q;
                tn.b.vx = tn.b.vy = 0, tn.b.vz = 2140, tn.b.live = 1, tn.b.slice = tn.b.cord = 0;
                tn_sound(SO_TOSS);
            }
        } else {
            if (fresh && tn.b.z > 195 * Q) {
                p->press = (uint8_t)fresh;
                serve_hit(i);
            } else if (tn.b.vz < 0 && tn.b.z < 130 * Q) {               /* thought better of it */
                tn.b.live = 0, tn.phase = P_WAIT, tn.wait = 0;
            }
        }
        return;
    }
    if (p->swing) {
        bool live = p->swing >= 2 && p->swing <= 14;
        if (live && may_hit(i) && p->act != A_OVER + 8) {
            int dx = (tn.b.x - p->x) / Q, dy = (tn.b.y - p->y) / Q, z = tn.b.z / Q;
            if (tn_abs(dx) <= stretch_of(p) && tn_abs(dy) < 62 && z < 245)
                stroke(i);
        }
        if (++p->swing > SWING)
            p->swing = 0, p->act = A_READY;
    }
    if (fresh && (!p->swing || p->swing > 17) && (may_hit(i) || tn.b.by != i) && tn.phase == P_RALLY) {
        p->swing = 1, p->press = (uint8_t)fresh, p->anim = 0;
        int mx, when;
        p->side = (int8_t)(tn.b.x + tn.b.vx * 6 >= p->x ? 1 : -1);
        if (may_hit(i) || tn.b.fresh) {
            int32_t keep = p->goal;                     /* a step to where it will be */
            if (meet(i, &mx, &when) && when < 26)
                p->side = (int8_t)(mx >= p->x ? 1 : -1);
            p->goal = keep;
        }
        bool high = tn.b.z > 170 * Q && tn_abs(tn.b.x - p->x) < 90 * Q;
        p->act = high ? A_OVER : p->side * up > 0 ? A_FORE : A_BACK;
        tn_sound(SO_WHIFF);
    }
    int v = legs(p), dx = ((in & IN_R) != 0) - ((in & IN_L) != 0), dy = ((in & IN_D) != 0) - ((in & IN_U) != 0);
    if (p->swing) {                                     /* leaning into it */
        v /= 5;
        if (p->swing < 13 && may_hit(i)) {
            int gap = tn.b.x + tn.b.vx * 4 - p->x - p->side * 48 * Q;
            if (tn_abs(gap) < 170 * Q)
                p->x += tn_near(gap, -v * 3, v * 3);
            dx = 0;
        }
    }
    if (dx && dy)
        v = v * 181 / 256;
    p->x += dx * v, p->y += dy * v;
    p->x = tn_near(p->x, -760 * Q, 760 * Q);
    p->y = up * tn_near(p->y * up, 90 * Q, 1560 * Q);
    p->ran = (int16_t)(dx || dy ? tn_near(p->ran + 1, 0, 99) : 0);
    if (!p->swing)
        p->act = dx || dy ? A_RUN : A_READY;
}
static void tn_step(int in0, int in1)                   /* what the two press; the computer's own don't look */
{
    tn.ticks++;
    int in[2] = { in0, in1 };
    for (int i = 0; i < 2; i++)
        player_step(i, tn.p[i].kind ? bot(i) : in[i]);
    ball_step();
    if (tn.phase == P_RALLY && ++tn.wait > 1500)        /* somebody lost it */
        over(tn.b.by, WHY_TWICE);
    if (tn.phase == P_DONE && ++tn.wait > (tn.won < 0 ? 70 : tn.quick ? 60 : 150)) {
        bool match = tn.won >= 0 && point_to(tn.won);
        if (match) {
            tn.phase = P_OVER, tn.wait = 0, tn.why = WHY_NONE;
            tn.p[tn.champion].act = A_GLAD, tn.p[!tn.champion].act = A_SAD;
            tn_said();
            tn_sound(SO_WIN);
        } else {
            serve_ready();
        }
    }
}
