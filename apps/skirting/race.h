#pragma once
/*
 * Skirting Board Grand Prix: what happens (1.5; original). Whole numbers,
 * no pictures and no clock of its own, so that a test can run it: places
 * are in 256ths of a dot, a turn is 65536, and race_step() is a sixtieth
 * of a second.
 */
#include <stdbool.h>
#include <stdint.h>

enum { ROAD, OFF, ROUGH, VOID, WET, SLICK, JAM, BOOST, JUMP, WALL };            /* what a dot is to drive on: tracks.py */
enum { KITCHEN, DESK, BEDROOM, GARDEN };
enum { SNAIL, TRAIN, PAW, TOAST, MARBLE, MOUSE };
enum { TRACKS = 8, DRIVERS = 8, CARS = 6, WAY_MAX = 800, MOVES_MAX = 8, PARCELS_MAX = 12, DROPS = 24, LAPS = 3 };
enum { IN_L = 1, IN_R = 2, IN_GO = 4, IN_BACK = 8, IN_USE = 16 };
enum { T_NONE, T_SUGAR, T_MARBLES, T_BAND, T_SPRING, THINGS };                  /* what a parcel has in it */
enum { E_BUMP = 1, E_SPIN = 2, E_FALL = 4, E_BOOST = 8, E_HOP = 16, E_LAND = 32, E_PARCEL = 64, E_USE = 128, E_LAP = 256, E_BEST = 512, E_DONE = 1024, E_SPLAT = 2048, E_THUMP = 4096, E_BEEP = 8192, E_GO = 16384, E_BACK = 32768 };

struct way { int16_t x, y, u, v; };                     /* and which way it goes there, of 256 */
struct mover { int16_t kind, x0, y0, x1, y1, every, r; };
struct track {
    int w, h, place, half, n, moves, parcels;
    struct way way[WAY_MAX];
    struct mover move[MOVES_MAX];
    int16_t parcel[PARCELS_MAX][2];
    const uint8_t *surf, *px, *pal;                     /* w * h of each; 3 a colour */
    char name[21];
};
struct model { uint8_t top, go, grip, turn; };          /* of 100 */
static const struct model model[DRIVERS] = { { 102, 97, 98, 100 }, { 97, 100, 104, 96 }, { 99, 94, 106, 94 }, { 104, 95, 94, 98 }, { 98, 104, 102, 98 }, { 96, 106, 104, 97 }, { 100, 100, 100, 100 }, { 100, 101, 95, 105 } };

struct car {
    int x, y, vx, vy, z, vz;                            /* z: up in the air */
    uint16_t ang;
    int16_t who, at, lap, spin, boost, lost, back, blink, thing, wet;       /* at: the nearest point of the way; lost: falling, back soon */
    int32_t went, best, lap_from, done;                 /* points gone altogether; frames; done: when it finished */
    bool human, used, skid;
    uint8_t under, place;
    int16_t side, want, stuck, wait;                    /* for the ones that drive themselves */
    int32_t far;
    int16_t idle;                                       /* since it last got any further */
};
struct drop { int32_t x, y, vx, vy; int16_t kind, by, left; };              /* a marble lying there, or a rubber band going by */
struct race {
    const struct track *t;
    struct car car[CARS];
    struct drop drop[DROPS];
    int16_t gone[PARCELS_MAX];                          /* until a parcel is back */
    int32_t time;                                       /* 0 is GO; the count is before it */
    uint32_t seed;
    int cars, humans, laps, skill, finished;
    uint32_t ev[CARS];
};

/* ---- numbers ---- */
static const int16_t quarter[65] = { 0, 6, 13, 19, 25, 31, 38, 44, 50, 56, 62, 68, 74, 80, 86, 92, 98, 104, 109, 115, 121, 126, 132, 137, 142, 147, 152, 157, 162, 167, 172, 177, 181, 185, 190, 194, 198, 202, 206, 209, 213, 216, 220, 223, 226, 229, 231, 234, 237, 239, 241, 243,
                                     245, 247, 248, 250, 251, 252, 253, 254, 255, 255, 256, 256, 256 };
static int sine(int a)                                  /* of 256 */
{
    a = a >> 8 & 255;
    int q = a & 63, v = a & 64 ? quarter[64 - q] : quarter[q];
    return a & 128 ? -v : v;
}
static int cosine(int a) { return sine(a + 16384); }
static int root(uint32_t v)
{
    uint32_t r = 0, b = 1u << 30;
    while (b > v)
        b >>= 2;
    for (; b; b >>= 2) {
        if (v >= r + b)
            v -= r + b, r = (r >> 1) + b;
        else
            r >>= 1;
    }
    return (int)r;
}
static int toward(int x, int y)                         /* the angle of (x, y) */
{
    int a = x < 0 ? -x : x, b = y < 0 ? -y : y, t;
    if (!a && !b)
        return 0;
    if (a >= b) t = b * 8192 / a, t = t + (t * (8192 - t) >> 13) * 2 / 7;
    else t = a * 8192 / b, t = 16384 - (t + (t * (8192 - t) >> 13) * 2 / 7);
    if (x < 0) t = 32768 - t;
    return y < 0 ? -t : t;
}
static int track_num(const uint8_t *p) { return (int16_t)(p[0] << 8 | p[1]); }
static uint32_t roll(struct race *r) { r->seed = r->seed * 1664525u + 1013904223u; return r->seed >> 16; }

/* The file of one track, but for its two pictures: where those begin, or 0. */
static const uint8_t *track_open(struct track *t, const uint8_t *p, uint32_t len, uint32_t *packed)
{
    if (len < 40 + 768)
        return 0;
    t->w = track_num(p), t->h = track_num(p + 2), t->place = track_num(p + 4), t->half = track_num(p + 6), t->n = track_num(p + 8), t->moves = track_num(p + 10), t->parcels = track_num(p + 12);
    *packed = (uint32_t)p[16] << 24 | (uint32_t)p[17] << 16 | (uint32_t)p[18] << 8 | p[19];
    if (t->n < 100 || t->n > WAY_MAX || t->moves > MOVES_MAX || t->parcels > PARCELS_MAX || t->moves < 0 || t->parcels < 0 || t->w < 384 || t->h < 240 || t->w > 1400 || t->h > 1010)
        return 0;
    if (len < 40 + 768 + (uint32_t)(t->n * 8 + t->moves * 14 + t->parcels * 4) + *packed)
        return 0;
    for (int i = 0; i < 20; i++)
        t->name[i] = (char)p[20 + i];
    t->name[20] = 0;
    t->pal = p + 40;
    p += 40 + 768;
    for (int i = 0; i < t->n; i++, p += 8)
        t->way[i] = (struct way){ (int16_t)track_num(p), (int16_t)track_num(p + 2), (int16_t)track_num(p + 4), (int16_t)track_num(p + 6) };
    for (int i = 0; i < t->moves; i++, p += 14)
        t->move[i] = (struct mover){ (int16_t)track_num(p), (int16_t)track_num(p + 2), (int16_t)track_num(p + 4), (int16_t)track_num(p + 6), (int16_t)track_num(p + 8), (int16_t)track_num(p + 10), (int16_t)track_num(p + 12) };
    for (int i = 0; i < t->parcels; i++, p += 4)
        t->parcel[i][0] = (int16_t)track_num(p), t->parcel[i][1] = (int16_t)track_num(p + 2);
    return p;
}
static int under(const struct track *t, int x, int y) { return x < 0 || y < 0 || x >= t->w || y >= t->h ? VOID : t->surf[y * t->w + x]; }
static const struct way *way_at(const struct track *t, int i) { return &t->way[((i % t->n) + t->n) % t->n]; }

/* ---- what moves by itself: all of it from the time alone ---- */
struct where { int x, y, z, dir; bool there, hits; };           /* z: how high it still is (its shadow stays) */
static struct where mover_at(const struct mover *m, int time)
{
    int t = (time + 600 + m->x0 * 7) % m->every, half = m->every / 2;
    struct where w = { m->x0, m->y0, 0, 0, true, true };
    if (m->kind == PAW || m->kind == TOAST) {           /* a shadow, a thump, and it stays a while */
        int d = m->every - 130;
        w.x = m->x1, w.y = m->y1, w.there = t >= d, w.dir = m->x0 > m->x1 ? 1 : m->x0 < m->x1 ? 0 : m->y0 < m->y1 ? 2 : 3;
        t -= d;
        w.z = t < 56 ? 100 : t < 64 ? (64 - t) * 100 / 8 : t < 100 ? 0 : (t - 100) * 100 / 30;
        w.hits = t >= 62 && t < 100;
        return w;
    }
    bool there = m->kind == TRAIN;                      /* it only goes one way: the others come back again */
    int k = there ? t * 256 / m->every : t < half ? t * 256 / half : (m->every - t) * 256 / half;
    w.x = m->x0 + (m->x1 - m->x0) * k / 256, w.y = m->y0 + (m->y1 - m->y0) * k / 256;
    w.dir = !there && t >= half;
    return w;
}

/* ---- a race begins ---- */
static void car_put(struct race *r, struct car *c, int at, int side)
{
    const struct way *p = way_at(r->t, at);
    c->x = (p->x * 256 - p->v * side), c->y = (p->y * 256 + p->u * side);
    c->vx = c->vy = c->z = c->vz = c->spin = c->boost = c->lost = c->back = c->wet = 0;
    c->ang = (uint16_t)toward(p->u, p->v);
    c->at = (int16_t)(((at % r->t->n) + r->t->n) % r->t->n);
}
static void race_begin(struct race *r, const struct track *t, const int *who, int cars, int humans, int laps, int skill, uint32_t seed)
{
    for (unsigned i = 0; i < sizeof *r; i++)
        ((uint8_t *)r)[i] = 0;
    r->t = t, r->cars = cars, r->humans = humans, r->laps = laps, r->skill = skill, r->seed = seed, r->time = -210;
    for (int i = 0; i < cars; i++) {                    /* people start at the back */
        struct car *c = &r->car[i];
        int slot = cars - 1 - i;
        car_put(r, c, -(3 + 3 * slot), slot & 1 ? -13 : 13);
        c->who = (int16_t)who[i], c->human = i < humans, c->went = -(3 + 3 * slot), c->far = c->went, c->side = c->want = slot & 1 ? -13 : 13, c->place = (uint8_t)slot;
    }
}

/* ---- the ones that drive themselves ---- */
static bool in_the_way(const struct race *r, int x, int y, int ahead)
{
    for (int i = 0; i < r->t->moves; i++) {
        struct where w = mover_at(&r->t->move[i], r->time + ahead);
        int d = r->t->move[i].r + 11, dx = w.x - x, dy = w.y - y;
        if (w.there && (w.hits || w.z) && dx * dx + dy * dy < d * d)
            return true;
    }
    for (int i = 0; i < DROPS; i++)
        if (r->drop[i].kind == T_MARBLES) {
            int dx = (r->drop[i].x >> 8) - x, dy = (r->drop[i].y >> 8) - y;
            if (dx * dx + dy * dy < 15 * 15)
                return true;
        }
    return false;
}
static int drive(struct race *r, struct car *c, int me)
{
    const struct track *t = r->t;
    int in = 0, speed = root((uint32_t)((c->vx >> 2) * (c->vx >> 2) + (c->vy >> 2) * (c->vy >> 2))) * 4;
    if ((r->time + me * 3) % 8 == 0) {                  /* have a look: which side of the road is best? */
        int best = 1 << 30, wide = t->half - 9;
        for (int k = -2; k <= 2; k++) {
            int s = wide * k / 2, cost = (s > c->side ? s - c->side : c->side - s) + (s < 0 ? -s : s) / 3 + (int)(roll(r) % (uint32_t)(9 - r->skill * 3));
            for (int a = 3; a < 15; a += 2) {
                const struct way *p = way_at(t, c->at + a);
                int x = p->x - p->v * s / 256, y = p->y + p->u * s / 256, u = under(t, x, y);
                cost += u == VOID || u == WALL ? 400 : u == SLICK || u == WET || u == JAM ? 55 : u == ROUGH ? 40 : u == BOOST ? -25 : 0;
                if (in_the_way(r, x, y, a * 8 * 256 / (speed + 200)))
                    cost += 90;
            }
            for (int i = 0; i < t->parcels; i++) {      /* a parcel is worth going round for */
                const struct way *p = way_at(t, c->at + 8);
                int dx = t->parcel[i][0] - (p->x - p->v * s / 256), dy = t->parcel[i][1] - (p->y + p->u * s / 256);
                if (!c->thing && !r->gone[i] && dx * dx + dy * dy < 300)
                    cost -= 40;
            }
            if (cost < best)
                best = cost, c->want = (int16_t)s;
        }
    }
    if (r->time % 2 == 0)
        c->side = (int16_t)(c->side + (c->want > c->side) - (c->want < c->side));
    int ahead = 4 + speed / 170;
    const struct way *p = way_at(t, c->at + ahead);
    int tx = p->x - p->v * c->side / 256, ty = p->y + p->u * c->side / 256;
    int16_t off = (int16_t)(toward(tx - (c->x >> 8), ty - (c->y >> 8)) - c->ang);
    if (off > 700) in |= IN_R;
    if (off < -700) in |= IN_L;
    int far = off < 0 ? -off : off;
    if (far < 9000 || speed < 260) in |= IN_GO;
    if (far > 14000 && speed > 420) in |= IN_BACK;
    if (c->stuck > 70) {                                /* nose against something: back out, wheels the other way */
        in = IN_BACK | (off > 0 ? IN_L : IN_R);
        if (c->stuck > 120)
            c->stuck = 0;
    }
    if (c->thing && c->wait++ > 40) {
        bool use = false;
        if (c->thing == T_SUGAR || c->thing == T_SPRING)
            use = far < 1800 && c->wait > 90;
        for (int i = 0; i < r->cars; i++) {
            int gap = r->car[i].went - c->went;
            if (i != me && ((c->thing == T_BAND && gap > 2 && gap < 22) || (c->thing == T_MARBLES && gap < -3 && gap > -20)))
                use = roll(r) % 60 == 0;
        }
        if (use)
            in |= IN_USE;
    }
    return in;
}

/* ---- one moment ---- */
static void spin(struct race *r, int me, int much)
{
    struct car *c = &r->car[me];
    if (c->spin || c->blink || c->lost)
        return;
    c->spin = (int16_t)much, r->ev[me] |= E_SPIN;
}
static void drop_add(struct race *r, int kind, int by, int x, int y, int vx, int vy, int left)
{
    int k = 0;
    for (int i = 0; i < DROPS; i++) {
        if (!r->drop[i].kind) {
            k = i;
            break;
        }
        if (r->drop[i].left < r->drop[k].left)
            k = i;
    }
    r->drop[k] = (struct drop){ x, y, vx, vy, (int16_t)kind, (int16_t)by, (int16_t)left };
}
static void use(struct race *r, int me)
{
    struct car *c = &r->car[me];
    int cs = cosine(c->ang), sn = sine(c->ang);
    r->ev[me] |= E_USE;
    switch (c->thing) {
    case T_SUGAR: c->boost = 85, r->ev[me] |= E_BOOST; break;
    case T_SPRING: if (!c->z) c->vz = 660, c->z = 1, r->ev[me] |= E_HOP; break;
    case T_MARBLES:
        for (int k = -1; k < 2; k++)
            drop_add(r, T_MARBLES, me, c->x - cs * 17 - sn * 11 * k, c->y - sn * 17 + cs * 11 * k, 0, 0, 1500);
        break;
    case T_BAND: drop_add(r, T_BAND, me, c->x + cs * 14, c->y + sn * 14, cs * 5 + c->vx / 2, sn * 5 + c->vy / 2, 80); break;
    }
    c->thing = 0, c->wait = 0;
}
static void along(struct race *r, int me)               /* where on the way round it is now */
{
    const struct track *t = r->t;
    struct car *c = &r->car[me];
    int best = 1 << 30, k = 0, x = c->x >> 8, y = c->y >> 8;
    for (int i = -12; i <= 12; i++) {
        const struct way *p = way_at(t, c->at + i);
        int d = (p->x - x) * (p->x - x) + (p->y - y) * (p->y - y);
        if (d < best)
            best = d, k = i;
    }
    c->at = (int16_t)((c->at + k + t->n) % t->n), c->went += k;
    if (best > 150 * 150 && !c->lost && !c->z)          /* off to see the world */
        c->lost = 30, r->ev[me] |= E_BACK;
    if (c->went > c->far)
        c->far = c->went, c->idle = 0;
    else if (!c->human && r->time > 0 && ++c->idle > 300 && !c->lost)      /* wedged behind the stapler: a helping hand */
        c->lost = 1, c->idle = 0;
    if (c->went >= (c->lap + 1) * t->n) {
        int took = r->time - c->lap_from;
        c->lap_from = r->time, c->lap++;
        r->ev[me] |= E_LAP;
        if (!c->best || took < c->best)
            r->ev[me] |= c->best ? E_BEST : 0, c->best = took;
        if (c->lap >= r->laps && !c->done) {
            c->done = r->time, r->finished++;
            r->ev[me] |= E_DONE;
        }
    }
}
static void car_step(struct race *r, int me, int in)
{
    const struct track *t = r->t;
    struct car *c = &r->car[me];
    const struct model *m = &model[c->who];
    if (c->blink)
        c->blink--;
    if (c->lost) {                                      /* over the edge: put back where it left the road */
        if (!--c->lost) {
            int at = c->at;
            for (int k = 0; k < 40; k++) {
                const struct way *p = way_at(t, at);
                int u = under(t, p->x, p->y);
                if (u != VOID && u != WALL && u != JUMP)
                    break;
                at--;
            }
            c->went += at - c->at;
            car_put(r, c, at, 0);
            c->side = c->want = 0, c->blink = 70, c->stuck = 0;
        }
        return;
    }
    if (c->done && c->human)                            /* a lap of honour */
        in = drive(r, c, me) & ~IN_USE;
    int u = under(t, c->x >> 8, c->y >> 8);
    c->under = (uint8_t)u, c->skid = false;
    bool up = c->z > 0;
    if (up) {
        c->vz -= 26, c->z += c->vz;
        if (c->z <= 0) {
            c->z = c->vz = 0, up = false;
            r->ev[me] |= E_LAND;
        }
    }
    if (!up && u == VOID) {
        c->lost = 60, c->vx /= 3, c->vy /= 3, r->ev[me] |= E_FALL;
        return;
    }
    if (!up && u == JUMP) {
        int f = c->vx * cosine(c->ang) / 256 + c->vy * sine(c->ang) / 256;
        if (f > 260)
            c->vz = 200 + f / 3, c->z = 1, up = true, r->ev[me] |= E_HOP;
    }
    if (!up && u == BOOST && c->boost < 40)
        c->boost = 52, r->ev[me] |= E_BOOST;
    if (!up && (u == JAM || u == SLICK || u == WET)) {
        if (!c->wet)
            r->ev[me] |= E_SPLAT;
        c->wet = 60;
    } else if (c->wet) {
        c->wet--;
    }
    if (c->spin) {
        c->spin--, in = 0;
        c->ang = (uint16_t)(c->ang + 3600);
        if (!c->spin)                                   /* and it always ends up facing the right way: that is quite enough punishment */
            c->ang = (uint16_t)toward(way_at(t, c->at + 4)->x - (c->x >> 8), way_at(t, c->at + 4)->y - (c->y >> 8));
    }
    int cs = cosine(c->ang), sn = sine(c->ang);
    int f = (c->vx * cs + c->vy * sn) / 256, s = (c->vy * cs - c->vx * sn) / 256;
    /* how fast it may go, and how well it holds */
    int top = 690 * m->top / 100, go = 13 * m->go / 100, grip = 34 * m->grip / 100;
    if (!c->human || c->done) {
        int lead = 0;                                   /* they wait a little for the people, and hurry a little after them */
        for (int i = 0; i < r->humans; i++) {
            int d = c->went - r->car[i].went;
            lead = !i || d < lead ? d : lead;
        }
        lead = !r->humans || lead == 0 ? 0 : lead > 60 ? 60 : lead < -60 ? -60 : lead;
        top = top * (84 + r->skill * 7 - lead / (12 - r->skill * 2)) / 100 + (int)(me * 5);
    }
    if (u == ROUGH) top = top * 62 / 100, grip = grip * 3 / 4;
    if (u == OFF) top = top * 88 / 100;
    if (u == JAM) top = top * 42 / 100;
    if (u == SLICK) grip = 5, go = go / 2;
    if (u == WET) grip = 13;
    if (c->boost) c->boost--, top = top * 145 / 100, go = go * 3;
    if (!up) {
        if (in & IN_GO) f += f < top ? (f < 0 ? go * 2 : go) : 0;
        if (in & IN_BACK) f -= f > 0 ? 22 : f > -240 ? 9 : 0;
        if (f > top) f -= (f - top) / 14 + 3;
        if (!(in & (IN_GO | IN_BACK))) f -= f / 48 + (f > 0) - (f < 0);
        s -= s * grip / 256;
        c->skid = (s > 130 || s < -130) || (in & IN_BACK && f > 200);
        int going = f < 0 ? -f : f, turn = (going > 260 ? 260 : going) * (going > 480 ? 600 - (going - 480) / 3 : 600) / 260 * m->turn / 100;
        if (f < 0) turn = -turn;
        if (in & IN_L) c->ang = (uint16_t)(c->ang - turn);
        if (in & IN_R) c->ang = (uint16_t)(c->ang + turn);
        c->vx = (f * cs - s * sn) / 256, c->vy = (f * sn + s * cs) / 256;
    } else if (in & (IN_L | IN_R)) {
        c->ang = (uint16_t)(c->ang + (in & IN_L ? -200 : 200));
    }
    if (in & IN_USE && !c->used && c->thing && !c->done)
        use(r, me);
    c->used = in & IN_USE;
    /* on it goes; and off whatever is solid */
    int nx = c->x + c->vx, ny = c->y + c->vy;
    if (c->z < 2600) {
        int hx = 0, hy = 0, n = 0;
        for (int k = 0; k < 16; k++) {
            int a = k * 4096, qx = cosine(a), qy = sine(a);
            if (under(t, (nx + qx * 7) >> 8, (ny + qy * 7) >> 8) == WALL)
                hx -= qx, hy -= qy, n++;
        }
        if (n) {
            int l = root((uint32_t)(hx * hx + hy * hy));
            if (l > 40) {
                hx = hx * 256 / l, hy = hy * 256 / l;
                int into = (c->vx * hx + c->vy * hy) / 256;
                if (into < 0) {
                    c->vx -= hx * into * 3 / 2 / 256, c->vy -= hy * into * 3 / 2 / 256;
                    if (into < -160)
                        r->ev[me] |= E_BUMP;
                }
                nx = c->x + c->vx / 2 + hx, ny = c->y + c->vy / 2 + hy;
            } else {                                    /* right in it: back to the road */
                c->lost = 1;
            }
        }
    }
    c->x = nx, c->y = ny;
    along(r, me);
    c->stuck = (int16_t)(!c->human && r->time > 0 && c->vx < 90 && c->vx > -90 && c->vy < 90 && c->vy > -90 && !c->spin ? c->stuck + 1 : c->stuck > 70 ? c->stuck + 1 : 0);
}
static void race_step(struct race *r, const int *in)
{
    const struct track *t = r->t;
    for (int i = 0; i < CARS; i++)
        r->ev[i] = 0;
    r->time++;
    if (r->time < 0) {
        if (r->time % 60 == 0)
            r->ev[0] |= E_BEEP;
        return;
    }
    if (!r->time)
        r->ev[0] |= E_GO;
    for (int i = 0; i < r->cars; i++)
        car_step(r, i, i < r->humans ? in[i] : drive(r, &r->car[i], i));
    /* into each other */
    for (int i = 0; i < r->cars; i++)
        for (int j = i + 1; j < r->cars; j++) {
            struct car *a = &r->car[i], *b = &r->car[j];
            int dx = (b->x - a->x) >> 4, dy = (b->y - a->y) >> 4, d = dx * dx + dy * dy, z = a->z - b->z;
            if (a->lost || b->lost || a->blink || b->blink || z > 2000 || z < -2000 || d >= 15 * 16 * 15 * 16)
                continue;
            int l = root((uint32_t)d);
            if (!l)
                l = 1, dx = 1;
            int ux = dx * 256 / l, uy = dy * 256 / l, push = (15 * 16 - l) * 8;
            a->x -= ux * push / 256, a->y -= uy * push / 256, b->x += ux * push / 256, b->y += uy * push / 256;
            int into = ((a->vx - b->vx) * ux + (a->vy - b->vy) * uy) / 256;
            if (into > 0) {
                into = into * 3 / 4;
                a->vx -= ux * into / 256, a->vy -= uy * into / 256, b->vx += ux * into / 256, b->vy += uy * into / 256;
                if (into > 90)
                    r->ev[i] |= E_BUMP;
            }
        }
    /* what moves by itself */
    for (int k = 0; k < t->moves; k++) {
        const struct mover *m = &t->move[k];
        struct where w = mover_at(m, r->time), was = mover_at(m, r->time - 1);
        if (w.there && w.hits && !was.hits)
            r->ev[0] |= E_THUMP;
        if (!w.there || !w.hits)
            continue;
        for (int i = 0; i < r->cars; i++) {
            struct car *c = &r->car[i];
            int dx = (c->x >> 8) - w.x, dy = (c->y >> 8) - w.y, far = m->r + 7, d = dx * dx + dy * dy;
            if (d >= far * far || c->z > 3000 || c->lost || c->blink)
                continue;
            int l = root((uint32_t)d) + 1;
            if (m->kind == SNAIL) {
                c->x += dx * 512 / l, c->y += dy * 512 / l, c->vx = c->vx * 3 / 4 + dx * 60 / l, c->vy = c->vy * 3 / 4 + dy * 60 / l;
                r->ev[i] |= c->spin ? 0 : E_BUMP;
            } else if (!c->spin) {
                spin(r, i, 48);
                c->vx = c->vx / 3 + dx * 300 / l, c->vy = c->vy / 3 + dy * 300 / l;
            }
        }
    }
    /* what has been dropped, or let go */
    for (int k = 0; k < DROPS; k++) {
        struct drop *d = &r->drop[k];
        if (!d->kind)
            continue;
        d->x += d->vx, d->y += d->vy;
        if (--d->left <= 0 || under(t, d->x >> 8, d->y >> 8) == WALL) {
            d->kind = 0;
            continue;
        }
        for (int i = 0; i < r->cars && d->kind; i++) {
            struct car *c = &r->car[i];
            int dx = (c->x - d->x) >> 8, dy = (c->y - d->y) >> 8, far = d->kind == T_BAND ? 13 : 10;
            if ((i == d->by && (d->kind == T_BAND || d->left > 1440)) || c->z > 1500 || c->lost || dx * dx + dy * dy > far * far)
                continue;
            spin(r, i, 44);
            d->kind = 0;
        }
    }
    /* parcels */
    for (int k = 0; k < t->parcels; k++) {
        if (r->gone[k]) {
            r->gone[k]--;
            continue;
        }
        for (int i = 0; i < r->cars; i++) {
            struct car *c = &r->car[i];
            int dx = (c->x >> 8) - t->parcel[k][0], dy = (c->y >> 8) - t->parcel[k][1];
            if (r->cars < 2 || c->lost || c->thing || c->z > 1500 || dx * dx + dy * dy > 15 * 15)
                continue;
            c->thing = (int16_t)(1 + roll(r) % (THINGS - 1));
            if (c->thing == T_BAND && c->place == 0)    /* nobody in front to let it go at */
                c->thing = T_MARBLES;
            c->wait = 0, r->gone[k] = 420, r->ev[i] |= E_PARCEL;
            break;
        }
    }
    /* who is where */
    for (int i = 0; i < r->cars; i++) {
        int n = 0;
        const struct car *a = &r->car[i];
        for (int j = 0; j < r->cars; j++) {
            const struct car *b = &r->car[j];
            if (j != i && (b->done && a->done ? b->done < a->done || (b->done == a->done && j < i) : b->done || a->done ? b->done != 0 : b->went > a->went || (b->went == a->went && j < i)))
                n++;
        }
        r->car[i].place = (uint8_t)n;
    }
}
