#pragma once
/*
 * Bedpan Alley: what everybody does all day (original; docs/BEDPAN.md).
 * sim_step() is a thirtieth of a second of it. Nobody dies: who cannot be
 * cured here goes off by taxi to the big hospital down the road.
 */
#define EACH(i) for (int i = 0; i < FOLK; i++) if (W.folk[i].what != GONE)
enum { GONE = 255 };
static bool is_staff(const struct folk *p) { return p->what < ROLES; }
static int index_of(const struct folk *p) { return (int)(p - W.folk); }
static void say(struct folk *p, int what, int secs) { p->bubble = (uint8_t)what, p->bt = (uint8_t)MIN(secs * 6, 250); }
static void cheer(struct folk *p, int by) { p->mood = (int16_t)lim(p->mood + by, 0, 1000); }
static void please(int by) { W.liked = (int16_t)lim(W.liked + (by > 0 ? (by * (1150 - W.liked) + 999) / 1000 : by * (W.liked + 250) / 1000), 0, 1000); }

/* ---- the post ---- */
static int post_letter(int kind, int a, int n, int secs)        /* not twice the same */
{
    for (int i = 0; i < W.nletter; i++)
        if (W.letter[i].kind == kind && W.letter[i].a == a)
            return -1;
    if (W.nletter == LETTERS)
        memmove(W.letter, W.letter + 1, sizeof *W.letter * --W.nletter);
    W.letter[W.nletter] = (struct letter){ (uint8_t)kind, (uint8_t)a, 0, 0, (int16_t)n, (int16_t)(secs * 10) };
    tell(EV_LETTER, 0, 0, kind);
    return W.nletter++;
}
static void letter_drop(int i)
{
    if (i >= 0 && i < W.nletter)
        memmove(W.letter + i, W.letter + i + 1, sizeof *W.letter * (size_t)(--W.nletter - i));
}

/* ---- walking ---- */
static void go_to(struct folk *p, int x, int y) { p->gx = (uint8_t)x, p->gy = (uint8_t)y, p->walking = 1; }
static int pace(const struct folk *p)
{
    int v = p->what == GOOSE ? 30 : p->what == CAT ? 15 : is_staff(p) ? 21 : 16;
    if (is_staff(p) && p->habit == H_QUICK)
        v += 8;
    if (is_staff(p) && p->tired > 800)
        v -= 7;
    if (p->what == PATIENT && p->ill == C_FLAT && !p->cured)
        v = 8;
    if (p->what == PATIENT && (p->state == ST_LOO || p->state == ST_CALLED || p->state == ST_LEAVE))
        v += 6;
    return v;
}
static bool walk(struct folk *p)                                /* false: cannot get there */
{
    int wx = p->tx * ONE + ONE / 2, wy = p->ty * ONE + ONE / 2, v = pace(p);
    if (p->x == wx && p->y == wy) {
        p->cx = p->tx, p->cy = p->ty;
        if (p->cx == p->gx && p->cy == p->gy) {
            p->walking = 0;
            return true;
        }
        const uint16_t *f = to_cell(p->gx, p->gy);
        int c = AT(p->cx, p->cy), best = FAR, way = -1;
        for (int k = 0; k < 4; k++) {
            int q = (k + p->way) & 3;                           /* straight on, if it is as good */
            if (!(can[c] >> q & 1))
                continue;
            int n = AT(p->cx + way_x[q], p->cy + way_y[q]);
            if (block[n] && !(p->cx + way_x[q] == p->gx && p->cy + way_y[q] == p->gy))
                continue;
            if (f[n] < best)
                best = f[n], way = q;
        }
        if (way < 0 || (best >= f[c] && !block[c])) {
            p->walking = 0;
            return false;
        }
        p->way = (uint8_t)way;
        int nx = p->cx + way_x[way], ny = p->cy + way_y[way];
        if (p->walking == 2 && nx == p->gx && ny == p->gy && block[AT(nx, ny)]) {       /* next to it will do */
            p->walking = 0;
            return true;
        }
        p->tx = (uint8_t)nx, p->ty = (uint8_t)ny;
        wx = nx * ONE + ONE / 2, wy = ny * ONE + ONE / 2;
    }
    p->x = (int16_t)(p->x + lim(wx - p->x, -v, v)), p->y = (int16_t)(p->y + lim(wy - p->y, -v, v));
    p->step = (uint8_t)(p->step + v / 2);
    return true;
}
static bool there(const struct folk *p) { return !p->walking && p->cx == p->gx && p->cy == p->gy && p->x == p->cx * ONE + ONE / 2 && p->y == p->cy * ONE + ONE / 2; }

/* ---- seats, beds and the like ---- */
static void get_up(struct folk *p)
{
    if (p->thing >= 0 && p->seat >= 0 && W.thing[p->thing].sit[p->seat] == index_of(p))
        W.thing[p->thing].sit[p->seat] = -1;
    p->thing = p->seat = -1;
}
static struct spot seat_cell(const struct thing *t, int seat) { return turned(t, seat, 0); }
static bool take_seat(struct folk *p, int kind, int room, int reach, int x, int y)      /* the nearest to x, y; room -2: any */
{
    const uint16_t *f = to_cell(x, y);
    int best = reach + 1, bt = -1, bs = 0;
    for (int i = 0; i < THINGS; i++) {
        const struct thing *t = &W.thing[i];
        if (t->kind != kind || (room > -2 && t->room != room))
            continue;
        for (int s = 0; s < thing_kind[kind].seats; s++) {
            struct spot c = seat_cell(t, s);
            if (t->sit[s] < 0 && f[AT(c.x, c.y)] < best)
                best = f[AT(c.x, c.y)], bt = i, bs = s;
        }
    }
    if (bt < 0)
        return false;
    get_up(p);
    p->thing = (int16_t)bt, p->seat = (int16_t)bs, W.thing[bt].sit[bs] = (int16_t)index_of(p);
    struct spot c = seat_cell(&W.thing[bt], bs);
    go_to(p, c.x, c.y);
    return true;
}

/* ---- rooms and who is in them ---- */
static bool wants(int r) { return W.room[r].kind && (W.room[r].kind == R_DESK || W.room[r].nq || W.room[r].in >= 0); }
static struct spot outside(const struct room *o)
{
    return o->kind == R_DESK ? (struct spot){ (int8_t)o->dx, (int8_t)o->dy } : (struct spot){ (int8_t)(o->dx + way_x[o->dway]), (int8_t)(o->dy + way_y[o->dway]) };
}
static void unqueue(struct folk *p)
{
    if (p->room < 0)
        return;
    struct room *o = &W.room[p->room];
    int me = index_of(p);
    for (int i = 0; i < o->nq; i++)
        if (o->queue[i] == me) {
            memmove(o->queue + i, o->queue + i + 1, sizeof *o->queue * (size_t)(o->nq - i - 1)), o->nq--;
            break;
        }
    if (o->in == me)
        o->in = -1, o->t = 0;
    for (int k = 0; k < 2; k++)
        if (o->who[k] == me && is_staff(p))
            o->who[k] = -1;
    p->room = -1;
}
static void let_go(struct folk *p) { get_up(p), unqueue(p), p->walking = 0; }
static bool staffed(const struct room *o)
{
    for (int k = 0; k < 2; k++)
        if (room_kind[o->kind].staff[k] >= 0 && (o->who[k] < 0 || W.folk[o->who[k]].state != ST_WORK))
            return false;
    return true;
}
static int nearby_floor(int x, int y, int room, int n)          /* the cell, about n cells from there and clear of things and doors; -1 */
{
    const uint16_t *f = to_cell(x, y);
    int pick = -1, seen = 0;
    for (int c = 0; c < CELLS; c++)
        if (f[c] <= n && f[c] > 0 && !W.on[c] && W.in[c] == room + 1 && !door_way(c % GW, c / GW) && !rnd(++seen))
            pick = c;
    return pick;
}
static struct spot post_of(int r, int slot)                     /* where somebody who works there stands */
{
    const struct room *o = &W.room[r];
    if (o->main >= 0 && has_spot(W.thing[o->main].kind, true)) {
        struct spot s = spot_of(&W.thing[o->main], true);
        if (!slot)
            return s;
        s = turned(&W.thing[o->main], 1, 1);
        if (inside(s.x, s.y) && W.in[AT(s.x, s.y)] == r + 1 && !block[AT(s.x, s.y)])
            return s;
    }
    int c = nearby_floor(o->dx, o->dy, r, 3);
    return c < 0 ? (struct spot){ (int8_t)o->dx, (int8_t)o->dy } : (struct spot){ (int8_t)(c % GW), (int8_t)(c / GW) };
}

/* ---- patients ---- */
static bool have(int kind)
{
    for (int r = 0; r < ROOMS; r++)
        if (W.room[r].kind == kind)
            return true;
    return false;
}
static int folk_new(int what)
{
    for (int i = 0; i < FOLK; i++)
        if (W.folk[i].what == GONE) {
            struct folk *p = &W.folk[i];
            struct spot g = gate();
            memset(p, 0, sizeof *p);
            p->what = (uint8_t)what, p->look = (uint8_t)rnd(256), p->first = (uint8_t)rnd(ARRAY_SIZE(first_name)), p->last = (uint8_t)rnd(ARRAY_SIZE(last_name));
            p->cx = p->tx = (uint8_t)(g.x + rnd(2)), p->cy = p->ty = (uint8_t)g.y;
            p->x = (int16_t)(p->cx * ONE + ONE / 2), p->y = (int16_t)(p->cy * ONE + ONE / 2 + 2 * ONE);
            p->way = N_, p->room = p->thing = p->seat = -1, p->mood = 800, p->gx = p->cx, p->gy = p->cy, p->walking = 1;
            return i;
        }
    return -1;
}
static int pick_ill(void)
{
    int all = 0, pick = C_BUTTER;
    for (int i = 0; i < ILLS; i++)
        if (place[W.where].ills >> i & 1) {
            int n = ill[i].often;
            if (W.year == 0 && W.month < 3 && ill[i].room != R_POTION && ill[i].room != R_POND)        /* the simple ones first */
                n = (n + 2) / 3;
            all += n;
            if (rnd(all) < n)
                pick = i;
        }
    return pick;
}
static int patient_in(int of)                                   /* of what; -1: whatever is going round */
{
    int i = folk_new(PATIENT);
    if (i < 0)
        return -1;
    struct folk *p = &W.folk[i];
    p->ill = (uint8_t)(of < 0 ? pick_ill() : of), p->state = ST_WALK_IN;
    p->mood = (int16_t)(700 + rnd(250)), p->thirst = (int16_t)rnd(500), p->wee = (int16_t)rnd(450), p->sure = (uint8_t)rnd(15);
    W.came++;
    return i;
}
static void leave(struct folk *p)
{
    struct spot g = gate();
    let_go(p);
    p->state = ST_LEAVE, go_to(p, g.x + rnd(2), g.y);
}
static void storm_out(struct folk *p)
{
    say(p, B_CROSS, 20);
    W.cross++, W.cross_year++, please(-9), tell(EV_CROSS, p->cx, p->cy, 0);
    if (p->kind == 1 && W.famous == index_of(p) + 1)
        please(-45), post_letter(L_FAMOUS_BADLY, 0, 0, 20), W.famous = 0;
    leave(p);
}
static int wants_next(const struct folk *p)                     /* what sort of room */
{
    static const uint8_t finds[3] = { R_PROD, R_XRAY, R_EAR };
    if (!(p->tried & 1))
        return R_DESK;
    if (!(p->tried & 2))
        return R_LOOK;
    if (p->sure < W.sure_at && !p->ops) {
        int best = -1, n = 99;
        for (int k = 0; k < 3; k++)
            if (!(p->tried >> (k + 2) & 1))
                for (int r = 0; r < ROOMS; r++)
                    if (W.room[r].kind == finds[k] && !W.room[r].shut && W.room[r].nq < n)
                        n = W.room[r].nq, best = finds[k];
        if (best >= 0)
            return best;
    }
    if (ill[p->ill].room == R_THEATRE)
        return p->ops == 1 ? R_THEATRE : R_WARD;
    return ill[p->ill].room;
}
static void wait_here(struct folk *p)                           /* a chair near the door, or a bit of floor */
{
    struct spot s = outside(&W.room[p->room]);
    p->state = ST_QUEUE;
    if (take_seat(p, T_CHAIRS, -1, 9, s.x, s.y))
        return;
    int c = nearby_floor(s.x, s.y, -1, 3);
    if (c < 0)
        c = nearby_floor(s.x, s.y, -1, 7);
    if (c >= 0)
        go_to(p, c % GW, c / GW);
}
static void next_for(struct folk *p)
{
    let_go(p);
    int kind = wants_next(p), best = -1, bq = 1 << 20;
    for (int r = 0; r < ROOMS; r++) {
        const struct room *o = &W.room[r];
        if (o->kind != kind || o->nq >= QUEUE)
            continue;
        int q = o->nq * 12 + (o->in >= 0) * 6 + far_off(p->cx, p->cy, o->dx, o->dy) + (o->shut ? 60 : 0);
        if (q < bq)
            bq = q, best = r;
    }
    if (best < 0) {                                             /* there is none: wait a little, in case somebody builds it */
        p->state = ST_LOST, p->t = 90, p->kind |= 2;
        if (!have(kind))
            post_letter(L_NO_ROOM, kind, p->ill, 15);
        say(p, B_LOST, 3);
        int c = nearby_floor(p->cx, p->cy, W.in[AT(p->cx, p->cy)] - 1, 5);
        if (c >= 0 && !W.in[AT(p->cx, p->cy)])
            go_to(p, c % GW, c / GW);
        else if (W.in[AT(p->cx, p->cy)]) {
            struct spot s = outside(&W.room[W.in[AT(p->cx, p->cy)] - 1]);
            go_to(p, s.x, s.y);
        }
        return;
    }
    p->room = (int16_t)best, W.room[best].queue[W.room[best].nq++] = (int16_t)index_of(p);
    wait_here(p);
}
static int fee_of(int kind) { return room_kind[kind].fee * W.price / 400 * 5; }
static void pays(struct folk *p, int kind)
{
    int n = fee_of(kind);
    if (!n || (W.price > 130 && rnd(100) < W.price - 130)) {
        if (n)
            say(p, B_MONEY, 4), cheer(p, -120);
        return;
    }
    earn(n, p->cx, p->cy), p->paid = (int16_t)(p->paid + n);
    if (W.price > 100)
        cheer(p, (100 - W.price) * 2);
}
static void well(struct folk *p, int r)
{
    p->cured = 1, W.cured++, W.cured_year++, W.room[r].cured++;
    if (W.met[p->ill] < 255)
        W.met[p->ill]++;
    say(p, B_HAPPY, 20), cheer(p, 500), please(5 + p->mood / 250), tell(EV_CURED, p->cx, p->cy, p->ill);
    if (p->kind & 4)
        W.bus_cured++;
    if (W.famous == index_of(p) + 1)
        W.famous = 0, please(60), post_letter(L_FAMOUS_WELL, 0, 500, 20), earn(500, p->cx, p->cy);
}
static void unwell(struct folk *p)                              /* a taxi, and no charge */
{
    W.failed++, please(-7), say(p, B_LOST, 20), tell(EV_FAILED, p->cx, p->cy, p->ill);
    if (W.famous == index_of(p) + 1)
        W.famous = 0, please(-45), post_letter(L_FAMOUS_BADLY, 0, 0, 20);
}
static int skill_in(const struct room *o)
{
    int n = 0, all = 0;
    for (int k = 0; k < 2; k++)
        if (o->who[k] >= 0)
            all += W.folk[o->who[k]].skill, n++;
    return n ? all / n : 30;
}
static void seen_to(int r, struct folk *p)                      /* and what comes of it */
{
    struct room *o = &W.room[r];
    const struct room_kind *k = &room_kind[o->kind];
    o->seen++, o->earned += fee_of(o->kind);
    for (int i = 0; i < 2; i++)
        if (o->who[i] >= 0) {
            struct folk *s = &W.folk[o->who[i]];
            s->done++;
            if (s->skill < 99 && !rnd(6))
                s->skill++;
            if (s->habit == H_KIND)
                cheer(p, 120);
            if (s->habit == H_CLUMSY && o->main >= 0 && (thing_kind[W.thing[o->main].kind].flags & F_MACHINE))
                W.thing[o->main].cond = (uint8_t)MAX(W.thing[o->main].cond - 5, 0);
        }
    if (o->main >= 0 && (thing_kind[W.thing[o->main].kind].flags & F_MACHINE)) {
        struct thing *t = &W.thing[o->main];
        int worn = 3 + rnd(3);
        t->cond = (uint8_t)MAX(t->cond - worn, 0);
        if (!t->cond && !o->shut)
            o->shut = 1, post_letter(L_BROKEN, r, 0, 15), tell(EV_BROKEN, o->x + o->w / 2, o->y + o->h / 2, o->kind);
    }
    if (o->kind == R_DESK) {
        p->tried |= 1;
    } else if (k->group == G_FIND) {
        p->sure = (uint8_t)lim(p->sure + k->finds + skill_in(o) / 5 - ill[p->ill].hard / 2, 0, 100);
        p->tried |= (uint8_t)(o->kind == R_LOOK ? 2 : o->kind == R_PROD ? 4 : o->kind == R_XRAY ? 8 : 16);
        pays(p, o->kind);
    } else {
        int chance = lim(p->sure + 22 + skill_in(o) / 4 - ill[p->ill].hard / 2, 15, 99);
        if (rnd(100) < chance) {
            pays(p, o->kind);
            if (o->kind != R_THEATRE) {
                well(p, r);
                leave(p);
                return;
            }
            p->ops = 2;
        } else {
            unwell(p);
            leave(p);
            return;
        }
    }
    next_for(p);
}
static void patient_think(struct folk *p)
{
    bool waits = p->state == ST_QUEUE || p->state == ST_LOST || p->state == ST_SEATED;
    int slow = W.steps + (uint32_t)index_of(p) * 7;
    if (slow % 30 == 0) {                                       /* once a second */
        p->thirst = (int16_t)MIN(p->thirst + 7, 1000), p->wee = (int16_t)MIN(p->wee + 6, 1000);
        if (waits || p->state == ST_LOO || p->state == ST_TEA)
            cheer(p, -(p->state == ST_SEATED ? 4 : 9) - (p->thirst > 800) * 3 - (p->wee > 850) * 5 - (W.dark > 0) * 2);
        for (int y = p->cy - 1; y <= p->cy + 1; y++)            /* what is round about */
            for (int x = p->cx - 1; x <= p->cx + 1; x++)
                if (inside(x, y)) {
                    int c = AT(x, y);
                    if (W.on[c] && thing_kind[W.thing[W.on[c] - 1].kind].nice && (W.thing[W.on[c] - 1].kind != T_PLANT || W.thing[W.on[c] - 1].water > 25))
                        cheer(p, thing_kind[W.thing[W.on[c] - 1].kind].nice);
                    if (W.mess[c])
                        cheer(p, -2);
                }
        if (p->walking && p->state != ST_LEAVE && !W.in[AT(p->cx, p->cy)] && !W.on[AT(p->cx, p->cy)] && !rnd(W.goose ? 30 : 42) && W.mess[AT(p->cx, p->cy)] < 3) {
            bool bin = false;
            for (int y = p->cy - 3; y <= p->cy + 3; y++)
                for (int x = p->cx - 3; x <= p->cx + 3; x++)
                    bin |= inside(x, y) && W.on[AT(x, y)] && W.thing[W.on[AT(x, y)] - 1].kind == T_BIN;
            if (!bin || p->ill == C_MARBLES)
                W.mess[AT(p->cx, p->cy)]++;
        }
        if (waits && p->mood < 260 && !p->bubble)
            say(p, B_HMM, 4);
        if (waits && p->mood <= 0) {
            if (p->room >= 0)
                W.room[p->room].bad++;
            storm_out(p);
            return;
        }
    }
    switch (p->state) {
    case ST_WALK_IN:
        if (there(p))
            next_for(p);
        break;
    case ST_QUEUE:
        if (there(p) && p->seat >= 0)
            p->state = ST_SEATED;
        /* fallthrough */
    case ST_SEATED:
        if (slow % 20 || p->walking)
            break;
        if (p->wee > 780) {
            bool any = false;
            for (int r = 0; r < ROOMS && !any; r++)
                if (W.room[r].kind == R_LOO && (any = take_seat(p, T_LOO, -2, 60, p->cx, p->cy)))
                    p->state = ST_LOO;
            if (any)
                break;
            if (!have(R_LOO))
                post_letter(L_LOOS, 0, 0, 12);
            if (!p->bubble)
                say(p, B_LOO, 3);
        }
        if (p->thirst > 720) {
            const uint16_t *f = to_cell(p->cx, p->cy);
            int best = 30, at = -1;
            for (int i = 0; i < THINGS; i++)
                if (W.thing[i].kind == T_TEA) {
                    struct spot s = spot_of(&W.thing[i], false);
                    if (f[AT(s.x, s.y)] < best)
                        best = f[AT(s.x, s.y)], at = i;
                }
            if (at >= 0) {
                struct spot s = spot_of(&W.thing[at], false);
                get_up(p), p->state = ST_TEA, go_to(p, s.x, s.y);
            } else if (!p->bubble && !rnd(8)) {
                say(p, B_TEA, 3);
            }
        }
        break;
    case ST_LOO:
        if (there(p))
            p->state = ST_ON_LOO, p->t = 150;
        break;
    case ST_ON_LOO:
        if (--p->t <= 0)
            p->wee = 0, cheer(p, 90), get_up(p), wait_here(p);
        break;
    case ST_TEA:
        if (there(p))
            p->state = ST_DRINK, p->t = 75;
        break;
    case ST_DRINK:
        if (--p->t <= 0)
            p->thirst = 0, p->wee = (int16_t)MIN(p->wee + 200, 1000), cheer(p, 130), earn(3, p->cx, p->cy), wait_here(p);
        break;
    case ST_LOST:
        if (--p->t <= 0) {
            cheer(p, -45);
            if (p->mood <= 0)
                storm_out(p);
            else
                next_for(p);
        }
        break;
    case ST_CALLED:
        if (there(p))
            p->state = ST_SEEN;
        break;
    case ST_BED:
        if (!there(p))
            break;
        if (p->room >= 0 && staffed(&W.room[p->room]) && --p->t <= 0) {
            int r = p->room;
            W.room[r].seen++, W.room[r].earned += fee_of(R_WARD);
            pays(p, R_WARD);
            if (p->ops == 2)
                well(p, r), leave(p);
            else
                p->ops = 1, next_for(p);
        }
        break;
    case ST_LEAVE:
        if (there(p)) {
            if (W.famous == index_of(p) + 1)
                W.famous = 0;
            p->state = ST_GONE;
            return;
        }
        break;
    }
}

/* ---- rooms ---- */
static void room_step(int r)
{
    struct room *o = &W.room[r];
    const struct room_kind *k = &room_kind[o->kind];
    if (k->group == G_HOUSE && o->kind != R_DESK && o->kind != R_SHED)
        return;
    if (o->kind == R_SHED) {
        if (staffed(o) && W.idea_for && W.steps % 3 == 0) {
            const struct folk *p = &W.folk[o->who[0]];
            if (rnd(100) < 25 + p->skill / 2 + (p->habit == H_GENIUS) * 40 && ++W.ideas >= room_kind[W.idea_for].idea * 3)
                W.know |= 1u << W.idea_for, post_letter(L_IDEA, W.idea_for, 0, 25), tell(EV_IDEA, o->x, o->y, W.idea_for), W.idea_for = 0, W.ideas = 0;
        }
        return;
    }
    if (o->shut || !staffed(o))
        return;
    if (o->in >= 0 && o->kind != R_WARD) {
        struct folk *p = &W.folk[o->in];
        if (p->state != ST_SEEN)
            return;
        if (!o->t) {
            const struct folk *s = &W.folk[o->who[0]];
            o->all = o->t = (int16_t)MAX(k->secs * SEC * (140 - s->skill * 6 / 10 + s->tired / 20) / 100, 20);
            tell(EV_MACHINE, o->x + o->w / 2, o->y + o->h / 2, o->kind);
        }
        if (W.dark && W.steps % 2 && o->main >= 0 && (thing_kind[W.thing[o->main].kind].flags & F_MACHINE))
            return;
        if (--o->t == 0)
            o->in = -1, seen_to(r, p);
        return;
    }
    int i = -1, near = 1 << 20;
    for (int j = 0, n = 0; j < o->nq && n < 4; j++) {           /* next, please: the first, or one not far behind who is nearer */
        const struct folk *p = &W.folk[o->queue[j]];
        if (p->state != ST_QUEUE && p->state != ST_SEATED)
            continue;
        int d = ABS(p->cx - o->dx) + ABS(p->cy - o->dy) + n++ * 4;
        if (d < near)
            near = d, i = j;
    }
    if (i >= 0) {
        struct folk *p = &W.folk[o->queue[i]];
        int me = o->queue[i];
        if (o->kind == R_WARD) {
            if (!take_seat(p, T_BED, r, 400, o->dx, o->dy))
                return;
            p->state = ST_BED, p->t = (int16_t)(k->secs * SEC);
        } else {
            struct spot s = spot_of(&W.thing[o->main], false);
            get_up(p), p->state = ST_CALLED, go_to(p, s.x, s.y), o->in = (int16_t)me, o->t = 0;
        }
        memmove(o->queue + i, o->queue + i + 1, sizeof *o->queue * (size_t)(o->nq - i - 1)), o->nq--;
    }
}
static int lying(int r)                                         /* how many are in bed */
{
    int n = 0;
    EACH(i)
        n += W.folk[i].state == ST_BED && W.folk[i].room == r;
    return n;
}

/* ---- staff ---- */
static void idle(struct folk *p) { let_go(p), p->state = ST_IDLE, p->t = (int16_t)(20 + rnd(60)); }
static void put_to(struct folk *p, int r, int slot)
{
    struct room *o = &W.room[r];
    let_go(p);
    if (o->who[slot] >= 0)
        idle(&W.folk[o->who[slot]]);
    o->who[slot] = (int16_t)index_of(p), p->room = (int16_t)r, p->state = ST_TO_WORK, p->t = 0;
    struct spot s = post_of(r, slot);
    go_to(p, s.x, s.y);
}
static void dispatch(void)
{
    for (int r = 0; r < ROOMS; r++) {
        struct room *o = &W.room[r];
        bool need = wants(r) || (o->kind == R_WARD && lying(r));
        if (!o->kind || (!need && !(o->kind == R_SHED && W.idea_for)) || o->shut)
            continue;
        for (int k = 0; k < 2; k++) {
            int role = room_kind[o->kind].staff[k];
            if (role < 0 || o->who[k] >= 0)
                continue;
            int best = 1 << 20, who = -1;
            EACH(i) {
                const struct folk *p = &W.folk[i];
                bool spare = p->state == ST_IDLE || p->state == ST_STROLL || (o->kind != R_SHED && p->state == ST_WORK && p->room >= 0 && (W.room[p->room].kind == R_SHED || (p->t > 150 && !wants(p->room) && !(W.room[p->room].kind == R_WARD && lying(p->room)))));
                if (p->what != role || !spare || (p->tired > W.rest_at * 10 && have(R_KETTLE)))
                    continue;
                int q = far_off(p->cx, p->cy, o->dx, o->dy) - p->skill / 20;
                if (q < best)
                    best = q, who = i;
            }
            if (who >= 0)
                put_to(&W.folk[who], r, k);
            else if (need && o->nq > 3)
                post_letter(L_NO_STAFF, role, r, 10);
        }
    }
}
enum { JOB_MESS = 1, JOB_MEND, JOB_WATER, JOB_GOOSE };
static bool porter_job(struct folk *p)
{
    const uint16_t *f = to_cell(p->cx, p->cy);
    int best = FAR, kind = 0, at = 0;
    EACH(i)
        if (W.folk[i].what == GOOSE && f[AT(W.folk[i].cx, W.folk[i].cy)] < FAR)
            best = f[AT(W.folk[i].cx, W.folk[i].cy)] / 2, kind = JOB_GOOSE, at = i;
    for (int i = 0; i < THINGS; i++) {
        const struct thing *t = &W.thing[i];
        if (!t->kind || t->busy)
            continue;
        bool mend = (thing_kind[t->kind].flags & F_MACHINE) && t->cond < 45, water = t->kind == T_PLANT && t->water < 45;
        if (!mend && !water)
            continue;
        if (mend && t->room >= 0 && W.room[t->room].in >= 0)
            continue;
        struct spot s = mend ? spot_of(t, true) : (struct spot){ (int8_t)t->x, (int8_t)t->y };
        int q = f[AT(s.x, s.y)];
        if (q == FAR)
            continue;
        q = mend ? t->cond ? q / 2 : 0 : q + 4;
        if (q < best)
            best = q, kind = mend ? JOB_MEND : JOB_WATER, at = i;
    }
    for (int c = 0; c < CELLS; c++)
        if (W.mess[c] && !(W.mess[c] & 128) && f[c] < FAR && f[c] + 2 < best && !block[c])
            best = f[c] + 2, kind = JOB_MESS, at = c;
    if (!kind)
        return false;
    get_up(p);
    p->state = ST_JOB, p->kind = (uint8_t)kind, p->seat = -1, p->thing = (int16_t)at, p->t = 0;
    if (kind == JOB_MESS)
        W.mess[at] |= 128, go_to(p, at % GW, at / GW);
    else if (kind == JOB_GOOSE)
        go_to(p, W.folk[at].cx, W.folk[at].cy);
    else {
        struct spot s = kind == JOB_MEND ? spot_of(&W.thing[at], true) : (struct spot){ (int8_t)W.thing[at].x, (int8_t)W.thing[at].y };
        W.thing[at].busy = 1;
        go_to(p, s.x, s.y), p->walking = 2;
    }
    return true;
}
static void job_drop(struct folk *p)
{
    if ((p->state == ST_JOB || p->state == ST_DOING) && p->thing >= 0) {
        if (p->kind == JOB_MESS)
            W.mess[p->thing] &= 127;
        else if (p->kind != JOB_GOOSE)
            W.thing[p->thing].busy = 0;
    }
    if (p->state == ST_JOB || p->state == ST_DOING)
        p->thing = p->seat = -1, p->kind = 0;
}
static void job_done(struct folk *p)
{
    int at = p->thing;
    if (p->kind == JOB_MESS) {
        W.mess[at] = 0;
    } else if (p->kind == JOB_MEND) {
        struct thing *t = &W.thing[at];
        t->cond = 100, t->busy = 0;
        if (t->room >= 0 && W.room[t->room].shut)
            W.room[t->room].shut = 0, tell(EV_BUILT, t->x, t->y, 1);
    } else if (p->kind == JOB_WATER) {
        W.thing[at].water = 100, W.thing[at].busy = 0;
    }
    p->done++, p->thing = -1, p->kind = 0, p->state = ST_IDLE, p->t = 2;
}
static void staff_think(struct folk *p)
{
    int slow = W.steps + (uint32_t)index_of(p) * 11;
    if (slow % 30 == 0) {
        bool works = p->state == ST_WORK || p->state == ST_JOB || p->state == ST_DOING;
        if (p->state != ST_REST && p->state != ST_HELD)
            p->tired = (int16_t)MIN(p->tired + (works ? 5 : 2) * (p->habit == H_EARLY ? 1 : 2) / 2, 1000);
        if (p->habit == H_MOAN && !rnd(12))
            cheer(p, -6);
        if (p->tired > 900)
            cheer(p, -3);
        else if (p->mood < 750)
            cheer(p, 1);
        if (p->tired > 900 && !p->bubble)
            say(p, B_ZZZ, 3);
        if (p->habit == H_PLANTS && p->cy > 0)
            for (int y = p->cy - 1; y <= p->cy + 1; y++)
                for (int x = p->cx - 1; x <= p->cx + 1; x++)
                    if (inside(x, y) && W.on[AT(x, y)] && W.thing[W.on[AT(x, y)] - 1].kind == T_PLANT)
                        W.thing[W.on[AT(x, y)] - 1].water = 100, cheer(p, 4);
        if (!p->mood && p->state != ST_HELD) {
            post_letter(L_QUIT, index_of(p), p->what, 15), job_drop(p), leave(p);
            return;
        }
    }
    bool busy = p->state == ST_WORK && p->room >= 0 && W.room[p->room].in >= 0;
    if (p->tired > W.rest_at * 10 && !busy && (p->state == ST_IDLE || p->state == ST_STROLL || p->state == ST_WORK) && slow % 15 == 0) {
        if (have(R_KETTLE)) {
            let_go(p);
            p->state = ST_TO_REST;
            if (!take_seat(p, T_SOFA, -2, 400, p->cx, p->cy)) {
                int best = FAR, at = -1;
                for (int r = 0; r < ROOMS; r++)
                    if (W.room[r].kind == R_KETTLE && far_off(p->cx, p->cy, W.room[r].dx, W.room[r].dy) < best)
                        best = far_off(p->cx, p->cy, W.room[r].dx, W.room[r].dy), at = r;
                int c = at < 0 ? -1 : nearby_floor(W.room[at].dx, W.room[at].dy, at, 4);
                if (c < 0)
                    idle(p);
                else
                    go_to(p, c % GW, c / GW);
            }
            return;
        }
        if (p->tired > 850)
            post_letter(L_TIRED, 0, 0, 12);
    }
    switch (p->state) {
    case ST_WALK_IN:
        if (there(p))
            idle(p);
        break;
    case ST_IDLE:
        if (--p->t > 0)
            break;
        if (p->what == PORTER && porter_job(p))
            break;
        {
            int c = nearby_floor(p->cx, p->cy, -1, 5);
            if (c >= 0 && rnd(3))
                p->state = ST_STROLL, go_to(p, c % GW, c / GW);
            p->t = (int16_t)(40 + rnd(80));
        }
        break;
    case ST_STROLL:
        if (!p->walking)
            idle(p), p->t = (int16_t)(p->what == PORTER ? 2 : p->t);
        break;
    case ST_TO_WORK:
        if (there(p))
            p->state = ST_WORK, p->t = 0;
        else if (!p->walking)
            idle(p);
        break;
    case ST_WORK:
        p->t = (int16_t)(busy || wants(p->room) ? 0 : MIN(p->t + 1, 30000));
        if (p->habit == H_TEA && !rnd(5000) && !busy)
            p->tired = MAX(p->tired, (int16_t)(W.rest_at * 10 + 1)), say(p, B_TEA, 3);
        break;
    case ST_TO_REST:
        if (there(p))
            p->state = ST_REST, p->t = (int16_t)(p->seat >= 0 ? 0 : 1);
        else if (!p->walking)
            idle(p);
        break;
    case ST_REST:
        p->tired = (int16_t)MAX(p->tired - (p->t ? 1 : 3), 0);
        if (slow % 20 == 0)
            cheer(p, 6);
        if (!p->tired)
            idle(p);
        break;
    case ST_JOB:
        if (p->kind == JOB_GOOSE) {
            struct folk *g = &W.folk[p->thing];
            if (g->what != GOOSE) {
                job_drop(p), idle(p);
            } else if (ABS(g->x - p->x) + ABS(g->y - p->y) < ONE * 3 / 2) {
                W.goose = 0, post_letter(L_GOOSE_OUT, 0, 0, 10), please(8), leave(g), say(g, B_CROSS, 10), p->thing = -1, p->done++, idle(p), say(p, B_HAPPY, 4);
            } else if (!p->walking || slow % 20 == 0) {
                go_to(p, g->cx, g->cy);
            }
        } else if (!p->walking) {
            p->state = ST_DOING, p->t = (int16_t)((p->kind == JOB_MEND ? 160 : p->kind == JOB_MESS ? 40 : 45) * (140 - p->skill * 7 / 10) / 100);
        }
        break;
    case ST_DOING:
        if (--p->t <= 0)
            job_done(p);
        break;
    case ST_LEAVE:
        if (there(p))
            p->state = ST_GONE;
        break;
    }
}

/* ---- the goose, the inspector and the cat ---- */
static void other_think(struct folk *p)
{
    if (p->state == ST_LEAVE) {
        if (there(p))
            p->state = ST_GONE;
        return;
    }
    if (p->what == GOOSE) {
        if (!rnd(90))
            tell(EV_HONK, p->cx, p->cy, 0), say(p, B_CROSS, 1);
        if (!rnd(200) && !W.in[AT(p->cx, p->cy)] && !W.on[AT(p->cx, p->cy)] && W.mess[AT(p->cx, p->cy)] < 3)
            W.mess[AT(p->cx, p->cy)]++;
    }
    if (p->walking || --p->t > 0)
        return;
    if (p->what == GUEST && --p->ops == 0) {
        W.inspect = 0;
        int mess = 0, broke = 0, worn = 0;
        for (int c = 0; c < CELLS; c++)
            mess += W.mess[c] & 127;
        for (int r = 0; r < ROOMS; r++)
            broke += W.room[r].kind && W.room[r].shut;
        EACH(i)
            worn += is_staff(&W.folk[i]) && W.folk[i].tired > 900;
        int mark = lim(100 - mess * 4 - broke * 20 - worn * 8, 0, 100);
        post_letter(L_INSPECTED, 0, mark, 25), please((mark - 55) / 2);
        if (mark >= 70)
            earn(mark * 10, p->cx, p->cy);
        say(p, mark >= 55 ? B_HAPPY : B_CROSS, 8), leave(p);
        return;
    }
    if (p->what == CAT && p->seat < 0 && !rnd(3) && take_seat(p, T_CHAIRS, -1, 30, p->cx, p->cy)) {
        p->t = (int16_t)(600 + rnd(900)), p->state = ST_SEATED;
        return;
    }
    get_up(p), p->state = ST_STROLL;
    int c = nearby_floor(p->cx, p->cy, -1, p->what == GOOSE ? 14 : 9);
    if (c >= 0)
        go_to(p, c % GW, c / GW);
    p->t = (int16_t)(p->what == GOOSE ? 5 : p->what == CAT ? 90 + rnd(200) : 70);
}

/* ---- hiring, selling, deciding ---- */
static void offer_new(int role, int i)
{
    struct offer *o = &W.pool[role][i];
    *o = (struct offer){ (uint8_t)role, (uint8_t)rnd(ARRAY_SIZE(first_name)), (uint8_t)rnd(ARRAY_SIZE(last_name)), (uint8_t)(rnd(3) ? 1 + rnd(HABITS - 1) : 0), (uint8_t)(20 + rnd(35) + rnd(40)), (uint8_t)rnd(256), 0 };
    static const int16_t base[ROLES] = { 150, 90, 60, 55 };
    o->wage = (int16_t)(base[role] * (60 + o->skill) / 100 / 5 * 5);
}
static int count(int what)
{
    int n = 0;
    EACH(i)
        n += W.folk[i].what == what && W.folk[i].state != ST_LEAVE && W.folk[i].state != ST_GONE;
    return n;
}
static int hire(int role, int i)                                /* a week's money down; -1: no */
{
    struct offer *o = &W.pool[role][i];
    if (!o->wage || W.cash < o->wage)
        return -1;
    int f = folk_new(role);
    if (f < 0)
        return -1;
    struct folk *p = &W.folk[f];
    p->first = o->first, p->last = o->last, p->habit = o->habit, p->skill = o->skill, p->look = o->look, p->wage = o->wage, p->state = ST_WALK_IN, p->mood = 750;
    spend(o->wage / 4), o->wage = 0;
    return f;
}
static void sack(struct folk *p) { job_drop(p), leave(p), say(p, B_CROSS, 6); }
static void pick_up(struct folk *p) { job_drop(p), let_go(p), p->state = ST_HELD; }
static bool put_down(struct folk *p, int x, int y)
{
    if (!inside(x, y) || !W.ground[AT(x, y)] || block[AT(x, y)])
        return false;
    p->cx = p->tx = p->gx = (uint8_t)x, p->cy = p->ty = p->gy = (uint8_t)y, p->x = (int16_t)(x * ONE + ONE / 2), p->y = (int16_t)(y * ONE + ONE / 2), p->walking = 0;
    idle(p), p->t = 60;
    int r = W.in[AT(x, y)] - 1;
    if (r >= 0 && W.room[r].kind == R_KETTLE)
        p->tired = (int16_t)MAX(p->tired, W.rest_at * 10 + 1);
    else if (r >= 0)
        for (int k = 0; k < 2; k++)
            if (room_kind[W.room[r].kind].staff[k] == p->what) {
                put_to(p, r, k);
                break;
            }
    return true;
}
static void clear_out(int r)                                    /* everybody out, before it goes */
{
    EACH(i) {
        struct folk *p = &W.folk[i];
        bool sits = p->seat >= 0 && p->thing >= 0 && W.thing[p->thing].room == r && W.room[r].kind != R_DESK;
        if (p->room != r && !sits)
            continue;
        if (is_staff(p))
            job_drop(p), idle(p);
        else if (p->what == PATIENT && p->state != ST_LEAVE)
            next_for(p), p->state = ST_LOST, let_go(p), p->t = 1;
        else
            get_up(p);
    }
}
static void jobs_off(int thing)                                 /* nobody is to mend what is gone */
{
    EACH(i)
        if ((W.folk[i].state == ST_JOB || W.folk[i].state == ST_DOING) && W.folk[i].thing == thing && (W.folk[i].kind == JOB_MEND || W.folk[i].kind == JOB_WATER))
            job_drop(&W.folk[i]), idle(&W.folk[i]);
}
static void room_sell(int r)
{
    struct room *o = &W.room[r];
    int back = (o->kind == R_DESK ? thing_kind[T_DESK].cost : room_cost(o->kind, o->w, o->h)) / 2;
    int x = o->x + o->w / 2, y = o->y + o->h / 2;
    clear_out(r);
    for (int i = 0; i < THINGS; i++)
        if (W.thing[i].kind && W.thing[i].room == r)
            jobs_off(i);
    W.worth -= back * 2;
    room_strip(r), earn(back, x, y), tell(EV_POP, x, y, 0);
    EACH(i)
        if (W.folk[i].room == r)
            W.folk[i].room = -1;
}
static bool thing_fixed(int i)                                  /* it is what the room is for, or the last of its kind there */
{
    const struct thing *t = &W.thing[i];
    if (t->room < 0 || t->kind == T_DESK)
        return false;
    const struct room_kind *k = &room_kind[W.room[t->room].kind];
    for (int q = 0; q < 3; q++)
        if (k->kit[q] == t->kind) {
            int n = 0;
            for (int j = 0; j < THINGS; j++)
                n += W.thing[j].kind == t->kind && W.thing[j].room == t->room;
            return n <= (k->kit[0] == k->kit[1] ? 1 : 1);
        }
    return false;
}
static bool thing_sell(int i)
{
    struct thing *t = &W.thing[i];
    if (!t->kind || thing_fixed(i))
        return false;
    if (t->kind == T_DESK) {
        room_sell(t->room);
        return true;
    }
    int kind = t->kind, up[2] = { t->sit[0], t->sit[1] };
    jobs_off(i);
    for (int k = 0; k < 2; k++)
        if (up[k] >= 0)
            get_up(&W.folk[up[k]]);
    earn(thing_kind[kind].cost / 2, t->x, t->y), W.worth -= thing_kind[kind].cost, tell(EV_POP, t->x, t->y, 0);
    t->kind = 0;
    for (int r = 0; r < ROOMS; r++)
        if (W.room[r].main == i && W.room[r].kind) {            /* another of the same takes its place */
            W.room[r].main = -1;
            for (int j = 0; j < THINGS; j++)
                if (W.thing[j].kind && W.thing[j].room == r && W.thing[j].kind == room_kind[W.room[r].kind].kit[0])
                    W.room[r].main = (int16_t)j;
        }
    w_map();
    for (int k = 0; k < 2; k++)
        if (up[k] >= 0) {
            struct folk *p = &W.folk[up[k]];
            if (p->what == PATIENT && p->state != ST_LEAVE && p->state != ST_GONE)
                next_for(p);
            else if (is_staff(p) && p->state != ST_LEAVE)
                idle(p);
        }
    return true;
}
static bool useful(int kind)                                    /* is there anybody here it would help? */
{
    if (room_kind[kind].group == G_FIND)
        return true;
    for (int i = 0; i < ILLS; i++)
        if ((place[W.where].ills >> i & 1) && ill[i].room == kind)
            return true;
    return false;
}
static void next_idea(void)
{
    int best = 1 << 20;
    if (W.idea_for)
        return;
    for (int k = 1; k < KINDS; k++)
        if (!knows(k) && useful(k) && room_kind[k].idea < best)
            best = room_kind[k].idea, W.idea_for = (int16_t)k;
}
static void borrow(int n)                                       /* or, less than nothing, pay back */
{
    n = lim(n, -W.loan, 20000 - W.loan);
    if (n < 0)
        n = -MIN(-n, MAX(W.cash, 0));
    W.loan += n, W.cash += n;
}

/* a letter's answer: 0 the left button, 1 the right one */
static int letter_asks(int kind) { return kind == L_BUS || kind == L_RAISE ? 2 : 1; }
static void letter_answer(int i, int yes)
{
    if (i >= W.nletter)
        return;
    struct letter l = W.letter[i];
    letter_drop(i);
    if (l.kind == L_BUS && yes) {
        W.bus = 1, W.bus_ill = l.a, W.bus_want = (int16_t)(l.n * 2 / 3), W.bus_cured = 0, W.bus_left = (int16_t)(MONTH * 3);
        for (int k = 0; k < l.n; k++) {
            int f = patient_in(l.a);
            if (f >= 0)
                W.folk[f].kind |= 4, W.folk[f].y = (int16_t)(W.folk[f].y + k * ONE);
        }
    } else if (l.kind == L_RAISE) {
        struct folk *p = &W.folk[l.a];
        if (p->what < ROLES && yes)
            p->wage = (int16_t)(p->wage + l.n), cheer(p, 400);
        else if (p->what < ROLES)
            cheer(p, -350);
    }
}
static void happenings(void)                                    /* now and then, once things are going */
{
    int age = W.year * 12 + W.month, what = rnd(6);
    if (age < 3 || W.demo)
        return;
    if (what == 0 && !W.goose) {
        int i = folk_new(GOOSE);
        if (i >= 0)
            W.goose = 1, W.folk[i].state = ST_STROLL, W.folk[i].t = 5, post_letter(L_GOOSE, 0, 0, 15);
    } else if (what == 1 && !W.bus) {
        int k = pick_ill();
        if (have(ill[k].room) && ill[k].room != R_THEATRE)
            post_letter(L_BUS, k, 6 + rnd(5), 60);
    } else if (what == 2 && !W.famous) {
        int k = pick_ill(), i = have(ill[k].room) ? patient_in(k) : -1;
        if (i >= 0)
            W.famous = (int16_t)(i + 1), W.folk[i].kind = 1, post_letter(L_FAMOUS, i, 0, 15);
    } else if (what == 3 && !W.inspect) {
        int i = folk_new(GUEST);
        if (i >= 0)
            W.inspect = 1, W.folk[i].state = ST_STROLL, W.folk[i].ops = 7, post_letter(L_INSPECT, 0, 0, 15);
    } else if (what == 4 && !W.dark) {
        W.dark = 20 * SEC, post_letter(L_DARK, 0, 0, 12);
    } else if (what == 5) {
        int pick = -1, n = 0;
        EACH(i)
            if (is_staff(&W.folk[i]) && W.folk[i].skill > 60 && W.folk[i].state != ST_LEAVE && !rnd(++n))
                pick = i;
        if (pick >= 0)
            post_letter(L_RAISE, pick, W.folk[pick].wage / 10 / 5 * 5 + 5, 60);
    }
}
static int wages(void)
{
    int n = 0;
    EACH(i)
        n += is_staff(&W.folk[i]) && W.folk[i].state != ST_LEAVE && W.folk[i].state != ST_GONE ? W.folk[i].wage : 0;
    return n;
}
static bool goal_met(int k)
{
    const struct place *p = &place[W.where];
    return k == 0 ? W.cured >= p->cured : k == 1 ? W.liked >= p->liked : W.cash - W.loan >= p->bank;
}
static void month_end(void)
{
    int pay = wages(), owed = W.loan / 100;
    spend(pay + owed);
    if (W.ngraph == 48)
        for (int k = 0; k < 3; k++)
            memmove(W.graph[k], W.graph[k] + 1, sizeof W.graph[k][0] * 47);
    else
        W.ngraph++;
    W.graph[0][W.ngraph - 1] = (int16_t)lim((W.cash - W.loan) / 100, -32000, 32000), W.graph[1][W.ngraph - 1] = W.liked, W.graph[2][W.ngraph - 1] = (int16_t)W.cured;
    W.took_was = W.took, W.spent_was = W.spent, W.wages_was = pay, W.took = W.spent = 0, W.liked_was = W.liked;
    for (int r = 0; r < ROOMS; r++)
        W.room[r].bad = 0;
    for (int r = 0; r < ROLES; r++)
        for (int i = 0; i < POOL; i++)
            if (!W.pool[r][i].wage || !rnd(3))
                offer_new(r, i);
    if (W.cash < 0 && !W.won) {
        W.debt++, post_letter(L_DEBT, 0, 5 - W.debt, 25);
        if (W.debt >= 5)
            W.won = 2, post_letter(L_LOST, 0, 0, 200);
    } else {
        W.debt = 0;
    }
    if (++W.month == 12)
        W.month = 0, W.year++, post_letter(L_YEAR, 0, W.cured_year, 40), W.cured_year = W.cross_year = 0;
    if (W.won != 2)
        happenings();
}
static void sim_step(void)
{
    if (W.won == 2)
        return;
    W.steps++;
    EACH(i) {
        struct folk *p = &W.folk[i];
        if (p->bt && W.steps % 5 == 0 && !--p->bt)
            p->bubble = 0;
        if (p->state == ST_HELD)
            continue;
        if (p->state == ST_GONE) {                              /* off down the path */
            p->way = S_, p->y = (int16_t)(p->y + pace(p)), p->step = (uint8_t)(p->step + pace(p) / 2);
            if (p->y > (p->cy + 5) * ONE)
                p->what = GONE;
            continue;
        }
        if (p->walking && !walk(p)) {                           /* no way there any more */
            if (p->what == PATIENT && p->state != ST_LEAVE && p->state != ST_WALK_IN)
                next_for(p);
            else if (is_staff(p) && p->state != ST_LEAVE)
                job_drop(p), idle(p);
            else if (p->state == ST_LEAVE)
                p->what = GONE;
            if (p->what == GONE)
                continue;
        }
        if (p->what == PATIENT)
            patient_think(p);
        else if (is_staff(p))
            staff_think(p);
        else
            other_think(p);
    }
    for (int r = 0; r < ROOMS; r++)
        if (W.room[r].kind)
            room_step(r);
    if (W.steps % 15 == 0)
        dispatch(), next_idea();
    if (W.steps % 3 == 0)
        for (int i = W.nletter - 1; i >= 0; i--)
            if (W.letter[i].t > 0 && !--W.letter[i].t)
                letter_answer(i, 0);
    if (W.steps % 90 == 0)
        for (int i = 0; i < THINGS; i++)
            if (W.thing[i].kind == T_PLANT && W.thing[i].water)
                W.thing[i].water--;
    if (W.dark)
        W.dark--;
    if (W.bus && --W.bus_left <= 0) {
        bool ok = W.bus_cured >= W.bus_want;
        post_letter(ok ? L_BUS_WELL : L_BUS_BADLY, W.bus_ill, W.bus_cured, 25), please(ok ? 45 : -25);
        if (ok)
            earn(1500, gate().x, gate().y);
        W.bus = 0;
    } else if (W.bus && W.bus_cured >= W.bus_want) {
        W.bus_left = 1;
    }
    if (--W.next_in <= 0) {
        int age = MIN(W.year * 12 + W.month, 18), gap = place[W.where].rush * SEC * (156 - age * 2) / 100 * 900 / (450 + W.liked);
        if (have(R_DESK))
            patient_in(-1);
        W.next_in = (int16_t)(gap * (70 + rnd(60)) / 100);
    }
    if (W.steps % MONTH == 0)
        month_end();
    if (!W.won && W.steps % 30 == 0 && goal_met(0) && goal_met(1) && goal_met(2))
        W.won = 1, post_letter(L_WON, W.where, W.year * 12 + W.month + 1, 200);
}
static void world_new(int where, uint32_t seed)
{
    memset(&W, 0, sizeof W);
    memcpy(W.magic, "Bed1", 4);
    W.seed = seed | 1, W.where = (uint8_t)where, W.cash = place[where].cash, W.liked = W.liked_was = 330;
    W.price = 100, W.sure_at = 75, W.rest_at = 70, W.next_in = 20 * SEC;
    for (int i = 0; i < FOLK; i++)
        W.folk[i].what = GONE;
    for (int b = 0; b < BLOCKS; b++)
        for (int y = 0; y < place[where].block[b][3]; y++)
            for (int x = 0; x < place[where].block[b][2]; x++)
                W.ground[AT(place[where].block[b][0] + x, place[where].block[b][1] + y)] = 1;
    for (int k = 1; k < KINDS; k++)
        if (room_kind[k].idea <= place[where].known * 10)
            W.know |= 1u << k;
    for (int r = 0; r < ROLES; r++)
        for (int i = 0; i < POOL; i++)
            offer_new(r, i);
    w_map();
    int c = folk_new(CAT);
    W.folk[c].state = ST_STROLL, W.folk[c].t = 30;
}
static uint32_t world_sum(void)
{
    uint32_t keep = W.sum, n = 2166136261u;
    W.sum = 0;
    for (size_t i = 0; i < sizeof W; i++)
        n = (n ^ ((const uint8_t *)&W)[i]) * 16777619u;
    W.sum = keep;
    return n;
}
static bool world_sound(void)                                   /* nothing in it points outside of it */
{
    if (memcmp(W.magic, "Bed1", 4) || W.where >= PLACES || W.sum != world_sum() || W.nletter < 0 || W.nletter > LETTERS || W.ngraph < 0 || W.ngraph > 48 || W.idea_for < 0 || W.idea_for >= KINDS)
        return false;
    for (int r = 0; r < ROOMS; r++) {
        const struct room *o = &W.room[r];
        if (o->kind >= KINDS || (o->kind && (o->x + o->w > GW || o->y + o->h > GH || !inside(o->dx, o->dy) || o->dway > 3 || o->nq < 0 || o->nq > QUEUE || o->in >= FOLK || o->who[0] >= FOLK || o->who[1] >= FOLK || o->main >= THINGS)))
            return false;
        for (int i = 0; o->kind && i < o->nq; i++)
            if (o->queue[i] < 0 || o->queue[i] >= FOLK)
                return false;
    }
    for (int i = 0; i < THINGS; i++) {
        const struct thing *t = &W.thing[i];
        int w, h;
        if (!t->kind)
            continue;
        if (t->kind >= THINGS_ || t->face > 1 || t->room >= ROOMS || t->sit[0] >= FOLK || t->sit[1] >= FOLK)
            return false;
        size_of(t->kind, t->face, &w, &h);
        if (t->x + w > GW || t->y + h > GH)
            return false;
    }
    EACH(i) {
        const struct folk *p = &W.folk[i];
        if (p->what > CAT || p->cx >= GW || p->cy >= GH || p->tx >= GW || p->ty >= GH || p->gx >= GW || p->gy >= GH || p->room >= ROOMS || p->way > 3 || p->ill >= ILLS || p->seat > 1 || p->thing >= CELLS ||
            p->habit >= HABITS || p->first >= ARRAY_SIZE(first_name) || p->last >= ARRAY_SIZE(last_name))
            return false;
    }
    return true;
}
