#pragma once
/*
 * Bedpan Alley: the hospital itself (original; docs/BEDPAN.md). Whole
 * numbers only, thirty steps to the second, and everything that matters is
 * in W, so that a saved game is W and nothing else. No Toolbox here:
 * tests/host/test_bedpan.c runs years of it on a PC.
 */
#include "tables.h"
enum { GW = 44, GH = 32, CELLS = GW * GH, FOLK = 170, ROOMS = 48, THINGS = 360, QUEUE = 14, LETTERS = 12, POOL = 4, MONTH = 1500, SEC = 30, ONE = 256 };
enum { N_, E_, S_, W_ };                                        /* ways: up the grid, right, down, left */
static const int8_t way_x[4] = { 0, 1, 0, -1 }, way_y[4] = { -1, 0, 1, 0 };

struct spot { int8_t x, y; };
struct room {
    uint8_t kind, x, y, w, h, dx, dy, dway;                     /* the door: the cell inside, and the way out of it */
    int16_t who[2], in, main;                                   /* staff, whoever is being seen to, and the thing that matters */
    int16_t queue[QUEUE], nq;
    int16_t t, all;                                             /* of what is going on now: steps left, and in all */
    uint16_t seen, cured;
    int32_t earned;
    uint8_t shut, bad;                                          /* shut: till it is mended; bad: month's complaints about waiting */
};
struct thing { uint8_t kind, x, y, face; int8_t room; uint8_t cond, water, busy; int16_t sit[2]; };
/* what somebody is at */
enum { ST_NONE, ST_WALK_IN, ST_QUEUE, ST_SEATED, ST_CALLED, ST_SEEN, ST_LOO, ST_ON_LOO, ST_TEA, ST_DRINK, ST_BED, ST_LEAVE, ST_LOST,
       ST_IDLE, ST_STROLL, ST_TO_WORK, ST_WORK, ST_TO_REST, ST_REST, ST_JOB, ST_DOING, ST_HELD, ST_GONE };
enum { B_NONE, B_HMM, B_CROSS, B_HAPPY, B_LOO, B_TEA, B_ZZZ, B_MONEY, B_HEART, B_LOST, B_BROKEN, B_NOTE, B_IDEA };      /* what is in the bubble over a head */
struct folk {
    uint8_t what, state, way, look;                             /* look: hair, clothes and the rest come from this */
    int16_t x, y;                                               /* in ONEths of a cell, where the feet are */
    uint8_t cx, cy, tx, ty;                                     /* the cell stood on, and the one being walked to */
    uint8_t gx, gy, walking, step;
    uint8_t first, last, habit, skill;
    int16_t mood, tired, thirst, wee;                           /* 0 to 1000 each */
    int16_t room, thing, seat, t;
    uint8_t ill, sure, tried, bubble, bt, cured, ops, kind;     /* tried: which finding-out rooms; ops: how far with the Theatre */
    int16_t wage, paid;
    uint16_t done;
};
struct letter { uint8_t kind, a, x, y; int16_t n, t; };         /* what the tannoy, or somebody at the door, has to say */
struct offer { uint8_t role, first, last, habit, skill, look; int16_t wage; };
struct world {
    char magic[4];
    uint32_t seed, steps;
    uint8_t where, month, year, won;                            /* won: 1 yes, 2 lost */
    int32_t cash, loan, worth;
    int16_t liked, liked_was;                                   /* 0 to 1000 */
    uint16_t cured, failed, cross, came, cured_year, cross_year;
    int32_t took, spent, took_was, spent_was, wages_was;        /* this month, and the last */
    uint8_t price, sure_at, rest_at, hold;                      /* what the user has decided: percent, percent, percent */
    uint8_t ground[CELLS], in[CELLS];                           /* in: the room, and one more */
    uint16_t on[CELLS];                                         /* the thing, and one more */
    uint8_t mess[CELLS];
    struct room room[ROOMS];
    struct thing thing[THINGS];
    struct folk folk[FOLK];
    struct offer pool[ROLES][POOL];
    struct letter letter[LETTERS];
    int16_t nletter, next_in, debt, ideas, idea_for;
    uint32_t know;                                              /* rooms that can be built */
    int16_t bus, bus_left, bus_ill, bus_cured, bus_want;        /* a whole busload with the same thing */
    int16_t famous, goose, inspect, dark;                       /* who, or how long */
    uint8_t had, cat_x, cat_y, pad;
    int16_t graph[3][48], ngraph;                               /* month by month: money in hundreds, liked, cured */
    uint8_t demo, met[ILLS];                                    /* met: complaints seen here, and how many were cured */
    uint32_t sum;
};
static struct world W;
enum { L_NONE, L_NO_ROOM, L_NO_STAFF, L_BUS, L_BUS_WELL, L_BUS_BADLY, L_GOOSE, L_GOOSE_OUT, L_FAMOUS, L_FAMOUS_WELL, L_FAMOUS_BADLY, L_INSPECT, L_INSPECTED, L_DARK, L_LIGHT, L_BROKEN, L_MENDED,
       L_IDEA, L_RAISE, L_QUIT, L_TIRED, L_DEBT, L_WON, L_LOST, L_LOOS, L_MESS, L_YEAR, L_WARD, L_SEATS, LETTER_KINDS };

/* sounds and so on that the screen may want to know of; emptied by it */
enum { EV_NONE, EV_CURED, EV_FAILED, EV_MONEY, EV_BUILT, EV_LETTER, EV_HONK, EV_BROKEN, EV_IDEA, EV_MACHINE, EV_CROSS, EV_POP, EV_NO };
static struct { uint8_t what, x, y; int16_t n; } ev[32];
static int nev;
static void tell(int what, int x, int y, int n)
{
    if (nev < 32)
        ev[nev].what = (uint8_t)what, ev[nev].x = (uint8_t)x, ev[nev].y = (uint8_t)y, ev[nev].n = (int16_t)n, nev++;
}

static int rnd(int n)
{
    W.seed ^= W.seed << 13, W.seed ^= W.seed >> 17, W.seed ^= W.seed << 5;
    return n > 0 ? (int)((W.seed >> 4) % (uint32_t)n) : 0;
}
static int lim(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static bool inside(int x, int y) { return x >= 0 && y >= 0 && x < GW && y < GH; }
#define AT(x, y) ((y) * GW + (x))

/* ---- walls and ways through them ---- */
static struct spot gate(void) { return (struct spot){ (int8_t)place[W.where].door[0], (int8_t)place[W.where].door[1] }; }
static bool is_gate(int x, int y, int way)                      /* the front door is two cells wide */
{
    struct spot g = gate();
    if (way == N_)
        y--, way = S_;
    return way == S_ && y == g.y && (x == g.x || x == g.x + 1);
}
static bool wall_at(int x, int y, int way)                      /* from this cell, that way */
{
    int nx = x + way_x[way], ny = y + way_y[way];
    if (!inside(nx, ny) || !inside(x, y))
        return true;
    int a = AT(x, y), b = AT(nx, ny);
    if (!W.ground[a] != !W.ground[b])
        return !is_gate(x, y, way);
    if (W.in[a] == W.in[b])
        return false;
    for (int k = 0; k < 2; k++) {
        int r = k ? W.in[b] : W.in[a];
        if (!r)
            continue;
        const struct room *o = &W.room[r - 1];
        int ox = o->dx + way_x[o->dway], oy = o->dy + way_y[o->dway];
        if ((o->dx == x && o->dy == y && ox == nx && oy == ny) || (o->dx == nx && o->dy == ny && ox == x && oy == y))
            return false;
    }
    return true;
}
static uint8_t can[CELLS], block[CELLS];                        /* can: bits of the ways that are open; block: a thing stands there */
static uint8_t stand[THINGS_][6];                               /* which cells of a thing's footprint can be stood in */

/* where a thing's own cell (u along its back, v out from it) is on the grid */
static struct spot turned(const struct thing *t, int u, int v)
{
    return t->face ? (struct spot){ (int8_t)(t->x + v), (int8_t)(t->y + u) } : (struct spot){ (int8_t)(t->x + u), (int8_t)(t->y + v) };
}
static void size_of(int kind, int face, int *w, int *h)
{
    *w = face ? thing_kind[kind].d : thing_kind[kind].w, *h = face ? thing_kind[kind].w : thing_kind[kind].d;
}
static bool solid_part(int kind, int u, int v)                  /* the rest of it is floor that belongs to whoever works there */
{
    (void)u;
    return kind == T_DESK || kind == T_LOOK || kind == T_COUNTER ? v > 0 : true;
}

enum { FIELDS = 72, FAR = 0xffff };
static uint16_t field[FIELDS][CELLS];
static int16_t field_for[FIELDS];
static uint32_t field_used[FIELDS], field_now;
static void w_map(void)                                         /* after anything has been built */
{
    memset(W.in, 0, sizeof W.in), memset(W.on, 0, sizeof W.on), memset(block, 0, sizeof block);
    for (int r = 0; r < ROOMS; r++)
        if (W.room[r].kind && W.room[r].kind != R_DESK)
            for (int y = 0; y < W.room[r].h; y++)
                for (int x = 0; x < W.room[r].w; x++)
                    W.in[AT(W.room[r].x + x, W.room[r].y + y)] = (uint8_t)(r + 1);
    for (int i = 0; i < THINGS; i++) {
        const struct thing *t = &W.thing[i];
        if (!t->kind)
            continue;
        for (int v = 0; v < thing_kind[t->kind].d; v++)
            for (int u = 0; u < thing_kind[t->kind].w; u++) {
                struct spot s = turned(t, u, v);
                int c = AT(s.x, s.y);
                W.on[c] = (uint16_t)(i + 1);
                block[c] = solid_part(t->kind, u, v);
            }
    }
    for (int y = 0; y < GH; y++)
        for (int x = 0; x < GW; x++) {
            can[AT(x, y)] = 0;
            for (int k = 0; k < 4; k++)
                if (!wall_at(x, y, k))
                    can[AT(x, y)] |= (uint8_t)(1 << k);
        }
    for (int i = 0; i < FIELDS; i++)
        field_for[i] = -1;
    (void)stand;
}
static void spread(uint16_t *f, int gx, int gy)                 /* how far every cell is from there */
{
    static uint16_t list[CELLS];
    int a = 0, b = 0;
    for (int i = 0; i < CELLS; i++)
        f[i] = FAR;
    f[AT(gx, gy)] = 0, list[b++] = (uint16_t)AT(gx, gy);
    while (a < b) {
        int c = list[a++], x = c % GW, y = c / GW;
        for (int k = 0; k < 4; k++) {
            if (!(can[c] >> k & 1))
                continue;
            int n = AT(x + way_x[k], y + way_y[k]);
            if (f[n] != FAR || !W.ground[n])
                continue;
            f[n] = (uint16_t)(f[c] + 1);
            if (!block[n])                                      /* a thing may be got up from, but not walked through */
                list[b++] = (uint16_t)n;
        }
    }
}
static const uint16_t *to_cell(int gx, int gy)
{
    int c = AT(gx, gy), old = 0;
    field_now++;
    for (int i = 0; i < FIELDS; i++) {
        if (field_for[i] == c) {
            field_used[i] = field_now;
            return field[i];
        }
        if (field_for[i] < 0 ? field_for[old] >= 0 : field_for[old] >= 0 && field_used[i] < field_used[old])
            old = i;
    }
    spread(field[old], gx, gy);
    field_for[old] = (int16_t)c, field_used[old] = field_now;
    return field[old];
}
static int far_off(int x, int y, int gx, int gy) { return to_cell(gx, gy)[AT(x, y)]; }

/* ---- what may be built, and where ---- */
static struct spot spot_of(const struct thing *t, bool staff)
{
    const struct thing_kind *k = &thing_kind[t->kind];
    return turned(t, staff ? k->sx : k->px, staff ? k->sy : k->py);
}
static bool has_spot(int kind, bool staff) { return (staff ? thing_kind[kind].sx : thing_kind[kind].px) >= 0; }
static bool all_reached(void)                                   /* every door, and every place somebody has to get to, from the street */
{
    struct spot g = gate();
    const uint16_t *f = to_cell(g.x, g.y);
    for (int r = 0; r < ROOMS; r++) {
        const struct room *o = &W.room[r];
        if (o->kind && o->kind != R_DESK && (f[AT(o->dx, o->dy)] == FAR || block[AT(o->dx, o->dy)] || block[AT(o->dx + way_x[o->dway], o->dy + way_y[o->dway])]))
            return false;
    }
    for (int i = 0; i < THINGS; i++)
        if (W.thing[i].kind)
            for (int k = 0; k < 2; k++)
                if (has_spot(W.thing[i].kind, k)) {
                    struct spot s = spot_of(&W.thing[i], k);
                    if (!inside(s.x, s.y) || f[AT(s.x, s.y)] == FAR || (block[AT(s.x, s.y)] && W.on[AT(s.x, s.y)] != i + 1))
                        return false;
                }
    return true;
}
enum { NO_, NO_ROOM_HERE = 1, NO_WALL, NO_WAY, NO_MONEY, NO_MORE, NO_SMALL, NO_KIT, NO_KNOW, NO_BUSY, YES_ = 0 };
static const char *const no_why[] = { "", "There is something in the way.", "It wants a wall behind it.", "Nobody could get past.", "There is not the money for it.", "There is no more room in the hospital.",
    "It has to be bigger than that.", "What belongs in it would not fit.", "Nobody here knows how to build that yet.", "Somebody is using it." };

static int thing_room(int kind, int x, int y, int face)         /* the room it would be in, and one more; -1: it cannot be there */
{
    int w, h;
    size_of(kind, face, &w, &h);
    int r = -1;
    for (int b = 0; b < h; b++)
        for (int a = 0; a < w; a++) {
            if (!inside(x + a, y + b))
                return -1;
            int c = AT(x + a, y + b);
            if (!W.ground[c] || W.on[c] || (r >= 0 && W.in[c] != r))
                return -1;
            r = W.in[c];
        }
    return r;
}
static bool backed(int kind, int x, int y, int face)            /* a wall behind all of it */
{
    for (int u = 0; u < thing_kind[kind].w; u++)
        if (!wall_at(face ? x : x + u, face ? y + u : y, face ? W_ : N_))
            return false;
    return true;
}
static int thing_add(int kind, int x, int y, int face, int room)
{
    for (int i = 0; i < THINGS; i++)
        if (!W.thing[i].kind) {
            W.thing[i] = (struct thing){ (uint8_t)kind, (uint8_t)x, (uint8_t)y, (uint8_t)face, (int8_t)room, 100, 100, 0, { -1, -1 } };
            return i;
        }
    return -1;
}
static bool door_way(int x, int y)                              /* kept clear: in front of any door, and the front one */
{
    struct spot g = gate();
    if (y == g.y && (x == g.x || x == g.x + 1))
        return true;
    for (int r = 0; r < ROOMS; r++) {
        const struct room *o = &W.room[r];
        if (o->kind && o->kind != R_DESK && ((o->dx == x && o->dy == y) || (o->dx + way_x[o->dway] == x && o->dy + way_y[o->dway] == y)))
            return true;
    }
    return false;
}
static int thing_may(int kind, int x, int y, int face)          /* 0, or why not */
{
    int r = thing_room(kind, x, y, face), w, h;
    if (r < 0)
        return NO_ROOM_HERE;
    if (!(thing_kind[kind].flags & (r ? F_ROOM : F_HALL)))
        return NO_ROOM_HERE;
    if ((thing_kind[kind].flags & F_WALL) && !backed(kind, x, y, face))
        return NO_WALL;
    size_of(kind, face, &w, &h);
    for (int b = 0; b < h; b++)
        for (int a = 0; a < w; a++)
            if (door_way(x + a, y + b))
                return NO_WAY;
    int i = thing_add(kind, x, y, face, r - 1);
    if (i < 0)
        return NO_MORE;
    w_map();
    bool ok = all_reached();
    W.thing[i].kind = 0;
    w_map();
    return ok ? 0 : NO_WAY;
}
static void spend(int n) { W.cash -= n, W.spent += n; }
static void earn(int n, int x, int y)
{
    W.cash += n, W.took += n;
    if (n > 0)
        tell(EV_MONEY, x, y, n);
}
static int room_free(void)
{
    for (int r = 0; r < ROOMS; r++)
        if (!W.room[r].kind)
            return r;
    return -1;
}
static void room_blank(int r, int kind, int x, int y, int w, int h)
{
    struct room *o = &W.room[r];
    memset(o, 0, sizeof *o);
    *o = (struct room){ .kind = (uint8_t)kind, .x = (uint8_t)x, .y = (uint8_t)y, .w = (uint8_t)w, .h = (uint8_t)h, .who = { -1, -1 }, .in = -1, .main = -1 };
}
static int thing_put(int kind, int x, int y, int face)          /* bought: which one, or minus why not */
{
    int no = W.cash < thing_kind[kind].cost ? NO_MONEY : thing_may(kind, x, y, face);
    if (no)
        return -no;
    int room = thing_room(kind, x, y, face) - 1, r = -1;
    if (kind == T_DESK && (r = room_free()) < 0)
        return -NO_MORE;
    int i = thing_add(kind, x, y, face, room);
    if (kind == T_DESK) {
        int w, h;
        size_of(kind, face, &w, &h);
        room_blank(r, R_DESK, x, y, w, h);
        W.room[r].main = (int16_t)i;
        struct spot s = spot_of(&W.thing[i], false);
        W.room[r].dx = (uint8_t)s.x, W.room[r].dy = (uint8_t)s.y, W.room[r].dway = face ? E_ : S_;
        W.thing[i].room = (int8_t)r;
    }
    spend(thing_kind[kind].cost), W.worth += thing_kind[kind].cost;
    w_map();
    tell(EV_BUILT, x, y, 0);
    return i;
}

/* Can a room be there? With the door in the middle of whichever side is given; the door can be moved along after. */
static bool floor_free(int x, int y, int w, int h)
{
    for (int b = 0; b < h; b++)
        for (int a = 0; a < w; a++)
            if (!inside(x + a, y + b) || !W.ground[AT(x + a, y + b)] || W.in[AT(x + a, y + b)] || W.on[AT(x + a, y + b)] || door_way(x + a, y + b))
                return false;
    return true;
}
static bool kit_rest(int r, int n)                              /* the nearest to the best corner that leaves room for the rest */
{
    struct room *o = &W.room[r];
    const struct room_kind *k = &room_kind[o->kind];
    int before = 1000, tries = 0;
    if (n >= 3 || !k->kit[n])
        return true;
    while (tries++ < 24) {
        int best = -1, bx = 0, by = 0, bf = 0;
        for (int f = 0; f < 2; f++)
            for (int y = o->y; y < o->y + o->h; y++)
                for (int x = o->x; x < o->x + o->w; x++) {      /* every place has a number of its own, so that none is tried twice */
                    int q = ((ABS(x - o->dx) + ABS(y - o->dy) + 20 - (f ? y - o->y : x - o->x)) * 2 + f) * 8 + (x - o->x + 3 * (y - o->y)) % 8;
                    if (q > best && q < before && thing_room(k->kit[n], x, y, f) == r + 1 && !thing_may(k->kit[n], x, y, f))
                        best = q, bx = x, by = y, bf = f;
                }
        if (best < 0)
            return false;
        before = best;
        int i = thing_add(k->kit[n], bx, by, bf, r);
        if (i < 0)
            return false;
        w_map();
        if (kit_rest(r, n + 1)) {
            if (!n)
                o->main = (int16_t)i;
            return true;
        }
        W.thing[i].kind = 0;
        w_map();
    }
    return false;
}
static bool kit_out(int r) { return kit_rest(r, 0); }
static void room_strip(int r)
{
    for (int i = 0; i < THINGS; i++)
        if (W.thing[i].kind && W.thing[i].room == r)
            W.thing[i].kind = 0;
    W.room[r].kind = 0;
    w_map();
}
static int room_cost(int kind, int w, int h)
{
    const struct room_kind *k = &room_kind[kind];
    return k->cost + MAX(0, w * h - k->w * k->h) * 20;
}
static bool knows(int kind) { return W.know >> kind & 1; }
/* Put one there, if it can be. dx, dy: the door's cell, inside; way: out of it. Returns which, or minus why not. `try_`: only asking. */
static int room_put(int kind, int x, int y, int w, int h, int dx, int dy, int way, bool try_)
{
    const struct room_kind *k = &room_kind[kind];
    if (!knows(kind))
        return -NO_KNOW;
    if (MIN(w, h) < MIN(k->w, k->h) || MAX(w, h) < MAX(k->w, k->h))
        return -NO_SMALL;
    if (!floor_free(x, y, w, h))
        return -NO_ROOM_HERE;
    int ox = dx + way_x[way], oy = dy + way_y[way];
    if (!inside(ox, oy) || !W.ground[AT(ox, oy)] || W.in[AT(ox, oy)] || block[AT(ox, oy)])
        return -NO_WAY;
    if (W.cash < room_cost(kind, w, h))
        return -NO_MONEY;
    int r = room_free();
    if (r < 0)
        return -NO_MORE;
    room_blank(r, kind, x, y, w, h);
    W.room[r].dx = (uint8_t)dx, W.room[r].dy = (uint8_t)dy, W.room[r].dway = (uint8_t)way;
    w_map();
    int no = !all_reached() ? NO_WAY : !kit_out(r) ? NO_KIT : 0;
    if (no || try_)
        room_strip(r);
    if (no)
        return -no;
    if (!try_)
        spend(room_cost(kind, w, h)), W.worth += room_cost(kind, w, h), tell(EV_BUILT, x + w / 2, y + h / 2, 0);
    return r;
}
/* the best door for a room there: toward the street, if it can be. false: there is none */
static bool room_door(int kind, int x, int y, int w, int h, int *dx, int *dy, int *way)
{
    struct spot g = gate();
    int best = 1 << 20;
    bool any = false;
    for (int k = 0; k < 4; k++) {
        int px = k == E_ ? x - 1 : k == W_ ? x + w : x + w / 2, py = k == S_ ? y - 1 : k == N_ ? y + h : y + h / 2;
        bool backed_ = !inside(px, py) || !W.ground[AT(px, py)];    /* across from the outside wall: there can be another room next door */
        for (int i = 0; i < (k & 1 ? h : w); i++) {
            int cx = k == W_ ? x : k == E_ ? x + w - 1 : x + i, cy = k == N_ ? y : k == S_ ? y + h - 1 : y + i, ox = cx + way_x[k], oy = cy + way_y[k];
            if (!inside(ox, oy) || !W.ground[AT(ox, oy)] || W.in[AT(ox, oy)] || block[AT(ox, oy)])
                continue;
            int q = (ABS(ox - g.x) + ABS(oy - g.y)) * 2 + ABS(i * 2 - (k & 1 ? h : w) + 1) + (k == N_ || k == W_ ? 7 : 0) - backed_ * 30;
            if (q < best && room_put(kind, x, y, w, h, cx, cy, k, true) >= 0)
                best = q, any = true, *dx = cx, *dy = cy, *way = k;
        }
    }
    return any;
}
