#pragma once
/*
 * Must Be This Tall: one step of everybody's day (original; docs/TALL.md).
 */
static struct shop *shop_of(int thing) { int s = thing >= 0 ? W.thing[thing].shop : -1; return s >= 0 ? &W.shop[s] : 0; }
static int kind_of(int shop) { return shop >= 0 && shop < SHOPS && W.shop[shop].thing >= 0 ? W.thing[W.shop[shop].thing].kind : T_NONE; }
static bool is_staff(const struct folk *p) { return p->what < ROLES; }
static bool is_guest(const struct folk *p) { return p->what >= MAN && p->what <= GIRL; }
static int count(int what) { int n = 0; EACH(i) n += W.folk[i].what == what; return n; }
static int shops_of(int kind) { int n = 0; for (int s = 0; s < SHOPS; s++) n += kind_of(s) == kind; return n; }
static void say(struct folk *p, int bubble, int secs) { p->bubble = (uint8_t)bubble, p->bt = (uint8_t)lim(secs * 10, 0, 255); }
static void cheer(struct folk *p, int n) { p->happy = (int16_t)lim(p->happy + n, 0, 1000); }
static void think(struct folk *p, int what, int about) { p->thinks = (uint8_t)what, p->about = (uint8_t)about; }
static void please(int n) { W.liked = (int16_t)lim(W.liked + n, 0, 1000); }
static int letter(int kind, int a, int n, int x, int y)
{
    for (int i = 0; i < W.nletter; i++)
        if (W.letter[i].kind == kind)
            return -1;
    if (W.nletter == LETTERS)
        memmove(W.letter, W.letter + 1, sizeof *W.letter * (size_t)--W.nletter);
    W.letter[W.nletter] = (struct letter){ (uint8_t)kind, (uint8_t)a, (uint8_t)x, (uint8_t)y, (int16_t)n, 900 };
    tell(EV_LETTER, x, y, 0);
    return W.nletter++;
}
static void letter_drop(int i) { memmove(W.letter + i, W.letter + i + 1, sizeof *W.letter * (size_t)(--W.nletter - i)); }
static int letter_asks(int kind) { return kind == L_BUS ? 2 : 1; }
static int light(void)                                          /* 0 broad day to 4 night */
{
    int h = (int)(W.steps % DAY);
    return h < 2250 ? 0 : h < 2350 ? 1 : h < 2450 ? 2 : h < 2550 ? 3 : h < 3300 ? 4 : h < 3380 ? 3 : h < 3460 ? 2 : h < 3540 ? 1 : 0;
}
static int hour_now(void) { return (int)(9 + W.steps % DAY * 24 / DAY) % 24; }

/* ---- people ---- */
static int folk_new(int what, int x, int y)
{
    for (int i = 0; i < FOLK; i++)
        if (W.folk[i].what == GONE) {
            struct folk *p = &W.folk[i];
            memset(p, 0, sizeof *p);
            p->what = (uint8_t)what, p->state = ST_IDLE, p->look = (uint8_t)rnd(256), p->x = (int16_t)(x * ONE + 128), p->y = (int16_t)(y * ONE + 128), p->cx = (uint8_t)x, p->cy = (uint8_t)y;
            p->last = (uint8_t)rnd((int)(sizeof last_name / sizeof *last_name)), p->shop = p->last_shop = -1, p->happy = 620, p->way = N_;
            do
                p->first = (uint8_t)rnd((int)(sizeof first_name / sizeof *first_name));
            while ((what == MAN || what == BOY || what == WOMAN || what == GIRL) && lady_name[p->first] != (what == WOMAN || what == GIRL));
            return i;
        }
    return -1;
}
static int guest_new(void)
{
    struct spot g = gate();
    int k = rnd(100), i = folk_new(k < 27 ? MAN : k < 54 ? WOMAN : k < 77 ? BOY : GIRL, g.x - rnd(2), GH - 2);
    if (i < 0)
        return -1;
    struct folk *p = &W.folk[i];
    bool wee = p->what >= BOY;
    p->tall = (uint8_t)(wee ? 88 + rnd(58) : 150 + rnd(42)), p->brave = (uint8_t)(10 + rnd(50) + rnd(40)), p->belly = (uint8_t)(20 + rnd(70)), p->hue = (uint8_t)rnd(7);
    p->purse = (int16_t)(wee ? 170 + rnd(240) : 290 + rnd(600)), p->food = (int16_t)rnd(450), p->drink = (int16_t)rnd(450), p->wee = (int16_t)rnd(300), p->happy = (int16_t)(560 + rnd(160));
    p->state = ST_WALK, p->seat = 0;
    if (W.sky > 0 && rnd(3) == 0)
        p->hold |= HOLD_BROLLY;
    return i;
}
static int tall_as(const struct folk *p) { return p->tall + (p->hold & HOLD_HAT ? 16 : 0); }
static bool step_to(struct folk *p, int x, int y, int speed)    /* straight there; true when it has been reached */
{
    int dx = x - p->x, dy = y - p->y;
    if (ABS(dx) > 6 || ABS(dy) > 6)
        p->way = (uint8_t)(ABS(dx) > ABS(dy) ? dx > 0 ? E_ : W_ : dy > 0 ? S_ : N_);
    int l = root((uint32_t)(dx * dx + dy * dy));
    p->walking = l > speed;
    if (l <= speed) {
        p->x = (int16_t)x, p->y = (int16_t)y;
        return true;
    }
    p->x = (int16_t)(p->x + dx * speed / l), p->y = (int16_t)(p->y + dy * speed / l), p->step++;
    return false;
}
static int lane(const struct folk *p) { return (p->look * 37 + p->last * 11) % 131 - 65; }
static int pace(const struct folk *p) { return (p->what >= BOY && p->what <= GIRL ? 7 : 8) + (p->look & 1) + (p->state == ST_LEAVE && W.sky > 0 ? 2 : 0) - (p->tired > 750 ? 2 : 0) + (p->what == GOOSE ? 2 : 0); }
static int walk(struct folk *p, int gx, int gy)                 /* along the paths; 1 there, -1 there is no way */
{
    int off = lane(p), tx = p->tx * ONE + 128 + off, ty = p->ty * ONE + 128 + (off * 7 % 101) * 60 / 100;
    if (p->walking) {
        if (!step_to(p, tx, ty, pace(p)))
            return 0;
        p->cx = p->tx, p->cy = p->ty, p->walking = 0;
    }
    if (p->cx == gx && p->cy == gy)
        return 1;
    const uint16_t *f = to_cell(gx, gy);
    int c = AT(p->cx, p->cy), best = -1, far = f[c];
    for (int i = 0, k = p->look & 3; i < 4; i++, k = (k + 1) & 3)
        if (can[c] >> k & 1 && f[AT(p->cx + way_x[k], p->cy + way_y[k])] < far)
            best = k, far = f[AT(p->cx + way_x[k], p->cy + way_y[k])];
    if (best < 0) {
        if (W.path[c])
            return -1;
        for (int r = 1; r < 9; r++)                             /* off the path: back to the nearest bit of it */
            for (int k = 0; k < 4; k++) {
                int a = p->cx + way_x[k] * r, b = p->cy + way_y[k] * r;
                if (inside(a, b) && W.path[AT(a, b)]) {
                    p->tx = (uint8_t)a, p->ty = (uint8_t)b, p->walking = 1;
                    return 0;
                }
            }
        struct spot g = gate();
        p->tx = (uint8_t)g.x, p->ty = (uint8_t)g.y, p->walking = 1;
        return 0;
    }
    p->tx = (uint8_t)(p->cx + way_x[best]), p->ty = (uint8_t)(p->cy + way_y[best]), p->walking = 1;
    return 0;
}
static void wander(struct folk *p)
{
    if (p->walking) {
        walk(p, p->tx, p->ty);
        return;
    }
    if (p->t-- > 0)
        return;
    int c = AT(p->cx, p->cy), pick = -1, n = 0;
    for (int k = 0; k < 4; k++)
        if (can[c] >> k & 1 && W.path[AT(p->cx + way_x[k], p->cy + way_y[k])] == PA_PATH && !is_gate(p->cx + way_x[k], p->cy + way_y[k]) && (k != ((p->way + 2) & 3) || !n) && rnd(++n) == 0)
            pick = k;
    if (pick < 0) {
        if (!W.path[c])
            walk(p, gate().x, gate().y);
        p->t = 30;
        return;
    }
    p->tx = (uint8_t)(p->cx + way_x[pick]), p->ty = (uint8_t)(p->cy + way_y[pick]), p->walking = 1, p->t = (int16_t)(rnd(6) ? 0 : 20 + rnd(60));
}

/* ---- standing in line ---- */
static int q_room(int s) { int n = q_len[s]; return lines_up(kind_of(s)) ? n ? MIN(QUEUE, n * 4) : 6 : kind_of(s) == T_LOOS ? 7 : 5; }
static void q_spot(int s, int k, int *x, int *y)                /* where number k stands */
{
    const struct thing *t = &W.thing[W.shop[s].thing];
    struct spot d = door_of(t);
    int ox = t->face ? 1 : 0, oy = !ox, a = k * 66;             /* out from the door */
    if (!q_len[s]) {
        a = MIN(a, 66 * 4);
        *x = d.x * ONE + (ox ? 60 + a : 128), *y = d.y * ONE + (oy ? 60 + a : 128);
        return;
    }
    a = k * 64 + 30;
    int n = MIN(a / ONE, q_len[s] - 1), f = a - n * ONE;
    int x0 = q_x[s][n] * ONE + 128, y0 = q_y[s][n] * ONE + 128, in, out;
    f = MIN(f, 250);
    in = n ? q_x[s][n - 1] - q_x[s][n] : -ox, out = n ? q_y[s][n - 1] - q_y[s][n] : -oy;
    if (f < 128) {
        *x = x0 + in * (128 - f), *y = y0 + out * (128 - f);
        return;
    }
    in = n + 1 < q_len[s] ? q_x[s][n + 1] - q_x[s][n] : -in, out = n + 1 < q_len[s] ? q_y[s][n + 1] - q_y[s][n] : -out;
    *x = x0 + in * (f - 128), *y = y0 + out * (f - 128);
}
static struct spot q_end(int s)                                 /* where one joins it */
{
    int n = q_len[s];
    return n ? (struct spot){ q_x[s][n - 1], q_y[s][n - 1] } : door_of(&W.thing[W.shop[s].thing]);
}
static void q_leave(int i)
{
    for (int s = 0; s < SHOPS; s++)
        for (int k = 0; k < W.shop[s].nq; k++)
            if (W.shop[s].q[k] == i) {
                memmove(W.shop[s].q + k, W.shop[s].q + k + 1, sizeof(int16_t) * (size_t)(W.shop[s].nq - k - 1)), W.shop[s].nq--;
                return;
            }
}
static void stand_at(struct folk *p)                            /* what square they are on now */
{
    int x = lim(p->x / ONE, 0, GW - 1), y = lim(p->y / ONE, 0, GH - 1);
    p->cx = p->tx = (uint8_t)x, p->cy = p->ty = (uint8_t)y, p->walking = 0;
}
static bool open_for(int s) { return !W.shop[s].shut && !(W.cut > 0 && thing_kind[kind_of(s)].group == G_RIDE && kind_of(s) != T_PADDOCK && kind_of(s) != T_SLIDEY && kind_of(s) != T_HAGGIS); }

/* ---- what somebody does next ---- */
static int nearest(const struct folk *p, bool (*ok)(int kind), bool pay)
{
    int best = -1, far = 60;
    for (int s = 0; s < SHOPS; s++) {
        int k = kind_of(s);
        if (!k || !ok(k) || !open_for(s) || W.shop[s].nq >= q_room(s) - (p->last_shop == s && p->thinks == TH_QUEUE) || (pay && W.shop[s].price > p->purse * 10))
            continue;
        if (thing_kind[k].group == G_USE && k == T_BENCH && W.shop[s].nin + W.shop[s].nq >= 2)
            continue;
        struct spot d = q_end(s);
        if (!W.path[AT(d.x, d.y)])
            continue;
        int f = far_off(p->cx, p->cy, d.x, d.y);
        if (f == FAR)
            continue;
        f += W.shop[s].nq * 4;
        if (pay)                                                /* dear: somewhere else, or nowhere */
            f += lim((W.shop[s].price - thing_kind[k].price) * 40 / MAX((int)thing_kind[k].price, 1), -10, 70);
        if (f < far)
            far = f, best = s;
    }
    return best;
}
static bool is_food(int k) { return k == T_CHIPS || k == T_ICE || k == T_FLOSS; }
static bool is_drink(int k) { return k == T_TEA; }
static bool is_loo(int k) { return k == T_LOOS; }
static bool is_bench(int k) { return k == T_BENCH; }
static bool is_tent(int k) { return k == T_TENT; }
static bool is_hat(int k) { return k == T_HATS; }
static bool is_brolly(int k) { return k == T_BROLLIES; }
static bool is_toy(int k) { return k == T_BALLOONS || k == T_FLOSS; }
static void go_to(struct folk *p, int s) { p->shop = (int16_t)s, p->state = ST_WALK; }
static int dark_near(const struct folk *p);
static int ride_wanted(struct folk *p)                          /* the one they fancy, or -1 */
{
    int best = -1, most = 18, small = -1, small_by = 0;
    for (int s = 0; s < SHOPS; s++) {
        int k = kind_of(s);
        if (!k || thing_kind[k].group != G_RIDE)
            continue;
        const struct shop *o = &W.shop[s];
        struct spot d = q_end(s);
        int far = far_off(p->cx, p->cy, d.x, d.y);
        if (far == FAR || !open_for(s) || o->cond < 8)
            continue;
        int score = 74 - ABS((int)o->thrill - p->brave) * 2 / 3 - far * 2 / 3 - o->nq * 2 + rnd(24);
        score += o->thrill > p->brave + 35 ? -20 : 0;
        score += p->been >> k & 1 ? -12 : 14;
        score -= p->last_shop == s ? 22 : 0;
        score -= W.sky > 0 && !thing_kind[k].dry && !(p->hold & HOLD_BROLLY) ? 22 : 0;
        int fair = thing_kind[k].price + (o->thrill - thing_kind[k].thrill) * 9;
        score -= (o->price - fair) * 46 / MAX(fair, 40);
        score -= o->queasy > p->belly + 20 && p->been >> k & 1 ? 20 : 0;
        if (o->price > p->purse * 10) {
            if (score > 40)
                think(p, TH_BROKE, k);
            continue;
        }
        if (o->nq >= q_room(s)) {
            if (score > 50 && rnd(3) == 0)
                think(p, TH_QUEUE, k), cheer(p, -6);
            continue;
        }
        if (tall_as(p) < thing_kind[k].tall) {
            if (score > small_by)
                small_by = score, small = s;
            continue;
        }
        if (score > most)
            most = score, best = s;
    }
    if (small >= 0 && small_by > most + 12 && p->what >= BOY && !(p->hold & HOLD_HAT)) {
        think(p, TH_SMALL, kind_of(small)), say(p, B_TALL, 4), cheer(p, -12), W.small++;
        int s = nearest(p, is_hat, true);
        if (s >= 0 && rnd(2))
            return s;
    }
    return best;
}
static void decide(struct folk *p)
{
    int s = -1;
    if (p->purse < 8 || p->happy < 140 || p->hours > 130 + p->look / 3 || (p->tired > 900 && p->hours > 50)) {
        think(p, p->purse < 8 ? TH_BROKE : p->happy < 140 ? TH_BORED : TH_HOME, 0);
        if (p->happy < 140)
            W.cross++, say(p, B_CROSS, 5);
        p->state = ST_LEAVE, p->shop = -1;
        return;
    }
    if (p->sick > 420 && (s = nearest(p, is_tent, false)) >= 0) {
        go_to(p, s);
        return;
    }
    if (p->sick > 560) {
        p->state = ST_SICK, p->t = 90;
        return;
    }
    if (p->wee > 680) {
        if ((s = nearest(p, is_loo, true)) >= 0) {
            go_to(p, s);
            return;
        }
        think(p, TH_LOO, 0), say(p, B_LOO, 4), cheer(p, -28);
    }
    if (p->food > 620 && !(p->hold & 7)) {
        if ((s = nearest(p, is_food, true)) >= 0) {
            go_to(p, s);
            return;
        }
        think(p, TH_HUNGRY, 0), cheer(p, -18);
        if (rnd(3) == 0)
            say(p, B_FOOD, 4);
    }
    if (p->drink > 660 && !(p->hold & 7)) {
        if ((s = nearest(p, is_drink, true)) >= 0) {
            go_to(p, s);
            return;
        }
        think(p, TH_THIRSTY, 0), cheer(p, -16);
        if (rnd(3) == 0)
            say(p, B_DRINK, 4);
    }
    if (p->tired > 720 && (s = nearest(p, is_bench, false)) >= 0) {
        go_to(p, s);
        return;
    }
    if (W.sky > 0 && !(p->hold & HOLD_BROLLY) && rnd(2) && (s = nearest(p, is_brolly, true)) >= 0) {
        go_to(p, s);
        return;
    }
    if (!(p->hold & 7) && rnd(p->what >= BOY ? 9 : 26) == 0 && (s = nearest(p, is_toy, true)) >= 0) {
        go_to(p, s);
        return;
    }
    if ((s = ride_wanted(p)) >= 0) {
        go_to(p, s);
        return;
    }
    if (p->thinks != TH_QUEUE && p->thinks != TH_SMALL && p->thinks != TH_BROKE && rnd(3) == 0)
        think(p, TH_BORED, 0);
    cheer(p, -14), p->state = ST_IDLE, p->t = 0, p->job = (uint8_t)(3 + rnd(5)), p->shop = -1;
}
static int near_thing(int x, int y, int kind, int r)
{
    for (int i = 0; i < THINGS; i++)
        if (W.thing[i].kind == kind && ABS(W.thing[i].x - x) <= r && ABS(W.thing[i].y - y) <= r)
            return i;
    return -1;
}
static uint8_t nice[CELLS], lit[CELLS];                         /* how pretty it is thereabouts, and whether there is a lamp */
static void nice_map(void)
{
    memset(nice, 0, sizeof nice), memset(lit, 0, sizeof lit);
    for (int i = 0; i < THINGS; i++) {
        const struct thing *t = &W.thing[i];
        if (!t->kind || (!thing_kind[t->kind].pretty && t->kind != T_LAMP))
            continue;
        for (int b = -4; b <= 4; b++)
            for (int a = -4; a <= 4; a++)
                if (inside(t->x + a, t->y + b)) {
                    int c = AT(t->x + a, t->y + b);
                    nice[c] = (uint8_t)MIN(nice[c] + thing_kind[t->kind].pretty * (5 - MAX(ABS(a), ABS(b))) / 4, 60);
                    if (t->kind == T_LAMP || thing_kind[t->kind].group != G_PRETTY)
                        lit[c] = 1;
                }
    }
}
static int dark_near(const struct folk *p) { return light() >= 3 && !lit[AT(p->cx, p->cy)]; }
static void after_ride(struct folk *p, int s)
{
    const struct shop *o = &W.shop[s];
    int k = kind_of(s), gap = (int)o->thrill - p->brave, joy = 74 - ABS(gap) * 3 / 4 + (p->been >> k & 1 ? -14 : 16), sick;
    p->rides++, p->last_shop = (int16_t)s;
    if (gap > 35)
        think(p, TH_SCARY, k), joy -= 20;
    else if (gap < -38)
        think(p, TH_DULL, k), joy -= 16;
    else
        think(p, TH_GREAT, k), say(p, B_HAPPY, 3);
    p->been |= 1u << k;
    cheer(p, joy);
    sick = (o->queasy - p->belly) * 5 + (p->hold_t > 0 && (p->hold & 7) < HOLD_BALLOON ? 160 : 0) + (p->food < 200 ? 90 : 0) + rnd(160);
    if (o->queasy > 18 && sick > 0)
        p->sick = (int16_t)lim(p->sick + sick, 0, 1000);
    if (p->sick > 560)
        think(p, TH_SICK, k), say(p, B_SICK, 4);
    p->tired = (int16_t)lim(p->tired + 30, 0, 1000);
}
static void serve(struct folk *p, int s)                        /* they have it, and have paid */
{
    int k = kind_of(s);
    int rain = k == T_BROLLIES && W.sky > 0;
    switch (k) {
    case T_CHIPS: p->food = (int16_t)MAX(p->food - 640, 0), p->drink = (int16_t)MIN(p->drink + 120, 1000), p->hold = (uint8_t)((p->hold & ~7) | HOLD_CHIPS), p->hold_t = 120, cheer(p, 34); break;
    case T_ICE: p->food = (int16_t)MAX(p->food - 380, 0), p->drink = (int16_t)MAX(p->drink - 120, 0), p->hold = (uint8_t)((p->hold & ~7) | HOLD_ICE), p->hold_t = 110, cheer(p, 40); break;
    case T_FLOSS: p->food = (int16_t)MAX(p->food - 300, 0), p->hold = (uint8_t)((p->hold & ~7) | HOLD_FLOSS), p->hold_t = 120, cheer(p, 36); break;
    case T_TEA: p->drink = (int16_t)MAX(p->drink - 760, 0), p->wee = (int16_t)MIN(p->wee + 160, 1000), p->hold = (uint8_t)((p->hold & ~7) | HOLD_TEA), p->hold_t = 90, cheer(p, 28); break;
    case T_BALLOONS: p->hold = (uint8_t)((p->hold & ~7) | HOLD_BALLOON), p->hold_t = 250, cheer(p, 44); break;
    case T_HATS: p->hold |= HOLD_HAT, cheer(p, 40), think(p, TH_HAT, 0); break;
    case T_BROLLIES: p->hold |= HOLD_BROLLY, cheer(p, rain ? 50 : 10); break;
    default: break;
    }
    if (W.shop[s].price > thing_kind[k].price * 3 / 2 && !rain)
        think(p, TH_DEAR, k), cheer(p, -26), say(p, B_MONEY, 3);
    else if (is_food(k) || is_drink(k))
        think(p, TH_FOOD, k);
}
static void pay(struct folk *p, int s)
{
    struct shop *o = &W.shop[s];
    if (!o->price)
        return;
    struct spot d = door_of(&W.thing[o->thing]);
    int n = MIN(o->price / 10, p->purse);                       /* it may have gone up while they stood there */
    p->purse = (int16_t)(p->purse - n), p->spent = (int16_t)(p->spent + n), o->took += n * 10;
    earn(n * 10, d.x, d.y);
}
static void guest_step(int i)
{
    struct folk *p = &W.folk[i];
    int s = p->shop, k = kind_of(s);
    struct spot g = gate();
    if ((W.steps + (uint32_t)i) % 30 == 0) {                    /* once a second */
        p->hours++;
        p->food = (int16_t)MIN(p->food + 7, 1000), p->drink = (int16_t)MIN(p->drink + 8, 1000), p->wee = (int16_t)MIN(p->wee + 5, 1000), p->sick = (int16_t)MAX(p->sick - 9, 0);
        if (p->state != ST_RIDE && p->state != ST_SIT)
            p->tired = (int16_t)MIN(p->tired + 6, 1000);
        int c = AT(p->cx, p->cy), m = W.mess[c];
        if (m && p->state != ST_RIDE) {
            cheer(p, m == 4 ? -12 : -4 * m);
            if (m > 1 && rnd(4) == 0)
                think(p, TH_MESS, 0);
        }
        if (nice[c] > 6 && p->state != ST_RIDE && rnd(3) == 0) {
            cheer(p, MIN(nice[c] / 5, 6));
            if (rnd(14) == 0)
                think(p, TH_PRETTY, 0);
        }
        if (W.sky > 0 && p->state != ST_RIDE && p->state != ST_SIT && !(p->hold & HOLD_BROLLY)) {
            cheer(p, -4);
            if (rnd(12) == 0)
                think(p, TH_RAIN, 0), say(p, B_RAIN, 3);
        }
        if (dark_near(p) && p->state != ST_RIDE) {
            cheer(p, -3);
            if (rnd(20) == 0)
                think(p, TH_DARK, 0);
        }
        if (p->state == ST_QUEUE && ++p->t > 40 && rnd(3) == 0) {
            cheer(p, -5);
            if (p->t > 75) {
                think(p, TH_QUEUE, k), say(p, B_CROSS, 3), q_leave(i), stand_at(p), p->last_shop = (int16_t)s, decide(p);
                return;
            }
        }
        if (p->hold_t && --p->hold_t == 0 && p->hold & 7) {     /* and where does the paper go? */
            int h = p->hold & 7;
            p->hold &= (uint8_t)~7;
            if (h == HOLD_BALLOON)
                tell(EV_POP, p->cx, p->cy, 0);
            else if (h != HOLD_ICE && near_thing(p->cx, p->cy, T_BIN, 3) < 0 && rnd(5) < 3 && W.path[c] && W.mess[c] < 3)
                W.mess[c]++;
        }
    }
    if (p->bt && W.steps % 3 == 0 && --p->bt == 0)
        p->bubble = B_NONE;
    switch (p->state) {
    case ST_WALK:
        if (s < 0) {                                            /* coming in: pay at the gate */
            if (walk(p, g.x, g.y) == 1) {
                int want = W.gate_price / 10;
                if (want > p->purse / 2 || (want > 20 && rnd(want) > 30 + W.liked / 12)) {
                    think(p, TH_DEAR, 0), say(p, B_MONEY, 4), p->state = ST_LEAVE;
                    break;
                }
                p->purse = (int16_t)(p->purse - want), p->spent = (int16_t)want, W.came++, W.gate_took += want * 10;
                if (want)
                    earn(want * 10, g.x, g.y);
                think(p, TH_IN, 0), p->hours = 0, decide(p);
                if (p->state == ST_IDLE)
                    p->job = (uint8_t)(6 + rnd(4));
            }
            break;
        }
        if (!k || !open_for(s)) {
            if (k)
                think(p, TH_SHUT, k);
            p->shop = -1, p->state = ST_IDLE, p->job = 1;
            break;
        }
        {
            struct spot d = q_end(s);
            int r = walk(p, d.x, d.y);
            if (r < 0)
                p->shop = -1, p->state = ST_IDLE, p->job = 2;
            else if (r || (p->walking && p->tx == d.x && p->ty == d.y)) {
                struct shop *o = &W.shop[s];
                if (o->nq >= q_room(s))
                    stand_at(p), think(p, TH_QUEUE, k), cheer(p, -8), p->last_shop = (int16_t)s, p->shop = -1, p->state = ST_IDLE, p->job = 2;
                else
                    o->q[o->nq++] = (int16_t)i, p->state = ST_QUEUE, p->t = 0;
            }
        }
        break;
    case ST_QUEUE: {
        int x, y, n = 0;
        struct shop *o = &W.shop[s];
        while (n < o->nq && o->q[n] != i)
            n++;
        if (!k || n == o->nq || (!open_for(s) && !o->busy)) {
            if (k)
                think(p, TH_SHUT, k), cheer(p, -14);
            q_leave(i), stand_at(p), p->shop = -1, p->state = ST_IDLE, p->job = 1;
            break;
        }
        q_spot(s, n, &x, &y);
        if (step_to(p, x, y, 8)) {
            struct spot d = door_of(&W.thing[o->thing]);
            p->way = (uint8_t)(n == 0 ? W.thing[o->thing].face ? W_ : N_ : p->way), (void)d;
        }
        p->cx = p->tx = (uint8_t)lim(p->x / ONE, 0, GW - 1), p->cy = p->ty = (uint8_t)lim(p->y / ONE, 0, GH - 1);
        break;
    }
    case ST_RIDE: case ST_SIT: case ST_SERVED:
        if (!k)
            stand_at(p), p->shop = -1, p->state = ST_IDLE;
        break;
    case ST_SICK:
        if (--p->t == 40) {
            int c = AT(p->cx, p->cy);
            if (W.path[c])
                W.mess[c] = 4;
            tell(EV_SICK, p->cx, p->cy, 0), W.sick++, cheer(p, -60);
        }
        if (p->t <= 0)
            p->sick = 120, p->food = 500, p->state = ST_IDLE, p->job = 1;
        break;
    case ST_LEAVE:
        if (walk(p, g.x, GH - 2) != 0)
            p->state = ST_GONE, p->what = GONE;
        break;
    case ST_HELD: break;
    default:
        if (p->sick > 700) {
            stand_at(p), p->state = ST_SICK, p->t = 90;
            break;
        }
        wander(p);
        if (!p->walking && p->job-- == 0)
            decide(p);
        else if (!p->walking && p->job > 200)
            p->job = 0;
        break;
    }
}

/* ---- rides and stalls ---- */
static struct spot way_out(int s)                               /* a bit of path beside it, or else its own door */
{
    const struct thing *t = &W.thing[W.shop[s].thing];
    struct spot d = door_of(t), best = d;
    int w, h, far = 999;
    size_of(t->kind, t->face, &w, &h);
    for (int b = -1; b <= h; b++)
        for (int a = -1; a <= w; a++) {
            bool side = (a == -1 || a == w) != (b == -1 || b == h);
            int x = t->x + a, y = t->y + b;
            if (side && inside(x, y) && W.path[AT(x, y)] == PA_PATH && ABS(x - d.x) + ABS(y - d.y) < far)
                far = ABS(x - d.x) + ABS(y - d.y), best = (struct spot){ (int16_t)x, (int16_t)y };
        }
    return best;
}
static void let_out(int s)
{
    struct shop *o = &W.shop[s];
    struct spot e = lines_up(kind_of(s)) ? way_out(s) : door_of(&W.thing[o->thing]);
    for (int k = 0; k < o->nin; k++) {
        struct folk *p = &W.folk[o->in[k]];
        p->x = (int16_t)(e.x * ONE + 40 + rnd(176)), p->y = (int16_t)(e.y * ONE + 40 + rnd(176));
        stand_at(p), p->shop = -1, p->state = ST_IDLE, p->job = (uint8_t)(1 + rnd(3)), p->t = 0;
    }
    o->nin = 0;
}
static void ride_broke(int s)
{
    struct shop *o = &W.shop[s];
    const struct thing *t = &W.thing[o->thing];
    o->shut = 2;
    tell(EV_BROKEN, t->x, t->y, 0);
    if (o->nin && thing_kind[t->kind].group == G_RIDE) {
        letter(L_STUCK, t->kind, o->nin, t->x, t->y);
        for (int k = 0; k < o->nin; k++)
            think(&W.folk[o->in[k]], TH_STUCK, t->kind), cheer(&W.folk[o->in[k]], -90);
    } else
        letter(L_BROKEN, t->kind, 0, t->x, t->y);
}
static int run_of(int s)                                        /* steps for once round; a coaster's comes from its rails */
{
    int k = kind_of(s);
    return k == T_TENT ? 420 : thing_kind[k].run;
}
static int32_t coaster_step(int s, int id)                      /* 1: it is home again */
{
    struct shop *o = &W.shop[s];
    struct rails *r = &rails[id];
    if (!r->n)
        track_lay(id);
    int lo = 0, hi = r->n - 1;
    while (lo < hi) {                                           /* the first point past where it is */
        int m = (lo + hi) / 2;
        if (r->at[m] < o->t) lo = m + 1; else hi = m;
    }
    bool was = r->s[lo].pitch == 14 || r->s[lo].pitch == 15 || r->s[lo].kind == 4;
    o->t += r->v[lo];
    if (was && o->nin && W.steps % 50 == 0)
        tell(EV_SCREAM, r->s[lo].x / ONE, r->s[lo].y / ONE, 0);
    return o->t >= r->all;
}
static void shop_step(int s)
{
    struct shop *o = &W.shop[s];
    int k = kind_of(s), seats = thing_kind[k].seats, group = thing_kind[k].group;
    if (k == T_BENCH || k == T_LOOS || k == T_TENT) {           /* each of them for as long as they like */
        for (int i = 0; i < o->nin; i++) {
            struct folk *p = &W.folk[o->in[i]];
            if (k == T_BENCH)
                p->tired = (int16_t)MAX(p->tired - 2, 0);
            if (--p->t > 0)
                continue;
            if (k == T_LOOS)
                p->wee = 0, cheer(p, 24);
            else if (k == T_TENT)
                p->sick = 0, cheer(p, 50), think(p, TH_NONE, 0);
            else
                cheer(p, 12);
            int keep_n = o->nin;
            int16_t one = o->in[i];
            memmove(o->in + i, o->in + i + 1, sizeof(int16_t) * (size_t)(keep_n - i - 1));
            int16_t rest[SEATS];
            memcpy(rest, o->in, sizeof rest);
            o->in[0] = one, o->nin = 1, let_out(s), memcpy(o->in, rest, sizeof rest), o->nin = (uint8_t)(keep_n - 1), i--;
        }
        if (o->nq && o->nin < seats && !o->shut && !W.folk[o->q[0]].walking) {
            int i = o->q[0];
            struct folk *p = &W.folk[i];
            q_leave(i), pay(p, s), o->in[o->nin++] = (int16_t)i, o->rides++;
            p->state = k == T_BENCH ? ST_SIT : ST_RIDE, p->seat = (uint8_t)(o->nin - 1), p->t = (int16_t)(thing_kind[k].run * 3 / 4 + rnd(thing_kind[k].run / 2)), p->walking = 0;
        }
        o->busy = o->nin > 0;
        return;
    }
    if (group == G_STALL) {
        if (o->busy) {
            if (++o->t >= thing_kind[k].run) {
                o->busy = 0, o->t = 0, o->rides++;
                if (o->nq) {
                    int i = o->q[0];
                    struct folk *p = &W.folk[i];
                    q_leave(i), pay(p, s), serve(p, s), p->shop = -1, p->last_shop = (int16_t)s, p->state = ST_IDLE, stand_at(p), p->job = (uint8_t)(1 + rnd(3)), p->t = 30;
                }
            }
        } else if (o->nq && !o->shut && !W.folk[o->q[0]].walking)
            o->busy = 1, o->t = 0;
        return;
    }
    int id = k == T_COASTER ? track_of(o->thing) : -1;
    if (o->shut == 2)
        return;
    if (o->busy) {
        bool home = k == T_COASTER ? id < 0 || coaster_step(s, id) : ++o->t >= run_of(s);
        if (k == T_LIFT && o->t == run_of(s) * 5 / 8)
            tell(EV_SCREAM, W.thing[o->thing].x, W.thing[o->thing].y, 0);
        if ((k == T_WASHING || k == T_BATH || k == T_TOASTER) && o->t % 120 == 60 && rnd(2))
            tell(EV_SCREAM, W.thing[o->thing].x, W.thing[o->thing].y, 0);
        if (o->cond < 40 && !home && rnd(60 * (o->cond + 8)) == 0) {
            ride_broke(s);
            return;
        }
        if (!home)
            return;
        for (int i = 0; i < o->nin; i++)
            after_ride(&W.folk[o->in[i]], s);
        let_out(s), o->busy = 0, o->t = 0, o->rides++;
        int wear = thing_kind[k].wear * (100 + (int)o->age * 3);
        o->cond = (uint8_t)MAX(o->cond - wear / 1000 - (rnd(1000) < wear % 1000), 1);
        return;
    }
    if (!o->nq || !open_for(s)) {
        o->t = 0;
        return;
    }
    int ready = 0;
    for (int i = 0; i < o->nq && i < seats; i++)
        ready += !W.folk[o->q[i]].walking;
    if (ready && (ready >= seats || ++o->t > 110)) {
        o->t = 0, o->busy = 1, o->nin = 0;
        for (int i = 0, left = o->nq; i < left && o->nin < seats; i++) {
            int n = o->q[0];
            struct folk *p = &W.folk[n];
            q_leave(n), pay(p, s), o->in[o->nin++] = (int16_t)n, p->state = ST_RIDE, p->walking = 0;
        }
        struct spot d = door_of(&W.thing[o->thing]);
        tell(EV_BELL, d.x, d.y, 0);
    }
}

/* ---- staff, and animals ---- */
static void hire(int role)
{
    struct spot g = gate();
    int i = folk_new(role, g.x, g.y);
    if (i < 0)
        return;
    struct folk *p = &W.folk[i];
    p->happy = 700, p->brave = (uint8_t)(50 + rnd(50)), spend(wage_of[role] * 100);
}
static int job_for(int i)                                       /* staff only: what wants doing */
{
    struct folk *p = &W.folk[i];
    int best = -1, far = 999;
    if (p->what == FIXER) {
        for (int s = 0; s < SHOPS; s++) {
            struct shop *o = &W.shop[s];
            int k = kind_of(s);
            if (!k || o->called || !(o->shut == 2 || (o->cond < 62 && thing_kind[k].wear)))
                continue;
            struct spot d = door_of(&W.thing[o->thing]);
            int f = far_off(p->cx, p->cy, d.x, d.y);
            if (f == FAR)
                continue;
            f += o->shut == 2 ? 0 : o->cond;
            if (f < far)
                far = f, best = s;
        }
        if (best >= 0) {
            struct spot d = door_of(&W.thing[W.shop[best].thing]);
            W.shop[best].called = 1, p->shop = (int16_t)best, p->jx = d.x, p->jy = d.y;
        }
    } else if (p->what == SWEEPER) {
        for (int y = 0; y < GH; y++)
            for (int x = 0; x < GW; x++) {
                int m = W.mess[AT(x, y)];
                if (!m || ABS(x - p->cx) + ABS(y - p->cy) - m * 3 >= far)
                    continue;
                bool mine = true;
                EACH(j)
                    if (j != i && W.folk[j].what == SWEEPER && (W.folk[j].state == ST_JOB || W.folk[j].state == ST_DOING) && W.folk[j].jx == x && W.folk[j].jy == y)
                        mine = false;
                if (mine && far_off(p->cx, p->cy, x, y) != FAR)
                    far = ABS(x - p->cx) + ABS(y - p->cy) - m * 3, best = 0, p->jx = (int16_t)x, p->jy = (int16_t)y;
            }
    } else if (rnd(3) == 0) {                                   /* the goose goes where the queues are */
        for (int s = 0; s < SHOPS; s++)
            if (kind_of(s) && W.shop[s].nq > 5 && lines_up(kind_of(s))) {
                struct spot d = q_end(s);
                int f = far_off(p->cx, p->cy, d.x, d.y);
                if (f != FAR && f - W.shop[s].nq < far && f > 2)
                    far = f - W.shop[s].nq, best = s, p->jx = d.x, p->jy = d.y;
            }
    }
    return best;
}
static void staff_step(int i)
{
    struct folk *p = &W.folk[i];
    if (p->bt && W.steps % 3 == 0 && --p->bt == 0)
        p->bubble = B_NONE;
    if (p->what == GOOSEY && (W.steps + (uint32_t)i * 7) % 60 == 0)
        EACH(j)
            if (is_guest(&W.folk[j]) && ABS(W.folk[j].x - p->x) + ABS(W.folk[j].y - p->y) < 700) {
                cheer(&W.folk[j], 9);
                if (W.folk[j].state == ST_QUEUE && W.folk[j].t > 0)
                    W.folk[j].t = (int16_t)MAX(W.folk[j].t - 3, 0);
                if (rnd(12) == 0)
                    think(&W.folk[j], TH_MASCOT, 0), say(&W.folk[j], B_HEART, 2);
            }
    switch (p->state) {
    case ST_HELD: break;
    case ST_LEAVE:
        if (walk(p, gate().x, GH - 2) != 0)
            p->what = GONE;
        break;
    case ST_JOB: {
        int r = walk(p, p->jx, p->jy);
        if (r == 1)
            p->state = ST_DOING, p->t = (int16_t)(p->what == FIXER ? 150 : p->what == SWEEPER ? 50 : 200);
        else if (r < 0) {
            if (p->what == FIXER && p->shop >= 0)
                W.shop[p->shop].called = 0;
            p->shop = -1, p->state = ST_IDLE, p->t = 60;
        }
        break;
    }
    case ST_DOING:
        if (--p->t > 0)
            break;
        if (p->what == FIXER && kind_of(p->shop)) {
            struct shop *o = &W.shop[p->shop];
            bool was = o->shut == 2;
            o->cond = (uint8_t)MAX(100 - MIN(o->age, 30), 70), o->called = 0;
            spend(300 + was * 1500);
            if (was)
                o->shut = 0, tell(EV_MENDED, W.thing[o->thing].x, W.thing[o->thing].y, 0), say(p, B_IDEA, 2);
        } else if (p->what == SWEEPER)
            W.mess[AT(p->jx, p->jy)] = 0;
        p->shop = -1, p->state = ST_IDLE, p->t = 10;
        break;
    default:
        wander(p);
        if (!p->walking && (W.steps + (uint32_t)i) % 8 == 0 && job_for(i) >= 0)
            p->state = ST_JOB;
        break;
    }
}
static void beast_step(int i)
{
    struct folk *p = &W.folk[i];
    if (p->bt && W.steps % 3 == 0 && --p->bt == 0)
        p->bubble = B_NONE;
    if (p->what == CAT && p->state == ST_DOING) {               /* asleep in the middle of the path */
        if (--p->t <= 0)
            p->state = ST_IDLE;
        return;
    }
    wander(p);
    if (p->what == CAT && !p->walking && rnd(400) == 0)
        p->state = ST_DOING, p->t = 900;
    if (p->what == GOOSE && (W.steps + (uint32_t)i) % 45 == 0) {
        EACH(j)
            if (W.folk[j].what != GOOSE && W.folk[j].what != CAT && ABS(W.folk[j].x - p->x) + ABS(W.folk[j].y - p->y) < 300) {
                if (is_guest(&W.folk[j])) {
                    cheer(&W.folk[j], -24), think(&W.folk[j], TH_GOOSE, 0);
                    if (rnd(3) == 0)
                        tell(EV_HONK, p->cx, p->cy, 0), say(p, B_NOTE, 1);
                } else if (is_staff(&W.folk[j]) && rnd(3) == 0) {       /* shown the way home */
                    p->what = GONE;
                    if (!count(GOOSE))
                        W.goose = 0, letter(L_GOOSE_IN, 0, 0, p->cx, p->cy);
                    return;
                }
            }
    }
    if (p->what == INSPECTOR && ++p->hours > 1500) {
        int dirty = 0, worn = 0;
        for (int c = 0; c < CELLS; c++)
            dirty += W.mess[c] > 1;
        for (int s = 0; s < SHOPS; s++)
            worn += kind_of(s) && (W.shop[s].shut == 2 || W.shop[s].cond < 30);
        int fine = dirty * 20 + worn * 150;
        letter(L_INSPECTED, fine > 0, MIN(fine, 2000), p->cx, p->cy);
        if (fine)
            spend(MIN(fine, 2000) * 100), please(-30);
        else
            please(60);
        p->state = ST_LEAVE, W.inspect = 0;
    }
    if (p->what == INSPECTOR && p->state == ST_LEAVE)
        p->what = GONE;
}

/* ---- the world outside ---- */
static int worth_it(void)                                       /* how much there is to come for */
{
    int n = 0;
    uint32_t had = 0;
    for (int s = 0; s < SHOPS; s++) {
        int k = kind_of(s);
        if (!k || W.shop[s].shut == 1)
            continue;
        if (thing_kind[k].group == G_RIDE)
            n += (had >> k & 1 ? 5 : 11) + W.shop[s].thrill / 9;
        else if (thing_kind[k].group == G_STALL)
            n += had >> k & 1 ? 1 : 3;
        had |= 1u << k;
    }
    return n;
}
static void judge(void)                                         /* what people are saying about the place */
{
    int n = 0, sum = 0, kinds = 0, dirt = 0, broke = 0, pretty = 0, paths = 0;
    uint32_t had = 0;
    EACH(i)
        if (is_guest(&W.folk[i]))
            n++, sum += W.folk[i].happy;
    W.here = (int16_t)n;
    for (int s = 0; s < SHOPS; s++) {
        int k = kind_of(s);
        if (k && !(had >> k & 1) && thing_kind[k].group != G_PRETTY)
            had |= 1u << k, kinds++;
        broke += k && W.shop[s].shut == 2;
    }
    for (int c = 0; c < CELLS; c++)
        if (W.path[c])
            paths++, dirt += W.mess[c], pretty += MIN(nice[c], 20);
    if (!n)
        return;
    int to = sum / n * 68 / 100 + MIN(kinds, 18) * 11 + pretty * 7 / MAX(paths, 1) - MIN(dirt * 220 / MAX(paths, 30), 160) - MIN(broke * 25, 100);
    W.liked = (int16_t)lim(W.liked + (to > W.liked ? 1 : -1) * (1 + ABS(to - W.liked) / 24), 0, 1000);
}
static int fair_gate(void) { return 60 + worth_it() * 12; }       /* pence: what it is worth to get in */
static void arrive(void)
{
    static const uint8_t season[12] = { 76, 78, 86, 94, 102, 112, 122, 120, 104, 94, 82, 90 };
    int v = worth_it(), fair = fair_gate(), want = v * (200 + W.liked) / 620;
    want = want * season[W.month] / 100 * (W.sky > 0 ? 65 : 100) / 100 * (light() >= 4 ? 70 : 100) / 100;
    if (W.gate_price > fair)
        want = want * fair / W.gate_price;
    want += W.famous > 0 ? 25 : 0;
    want = want > 40 ? 40 + (want - 40) * 2 / 5 : want;         /* a good crowd, and still room to see the rides */
    W.want = (int16_t)MIN(want, 125);
    if (v && W.here < W.want && rnd(1 + 150 / MAX(W.want - W.here, 1)) < 3)
        for (int k = 1 + rnd(3); k > 0; k--)
            guest_new(), W.here++;
}
static void trouble(void)                                       /* now and then, something happens */
{
    struct spot g = gate();
    if (--W.next_in > 0)
        return;
    W.next_in = (int16_t)(1100 + rnd(1700));
    int k = rnd(8);
    if (W.year == 0 && W.month < 2)
        return;
    switch (k) {
    case 0: case 1:
        W.bus = (int16_t)(8 + rnd(8 + W.where * 2)), letter(L_BUS, rnd(4), W.bus, g.x, g.y);
        break;
    case 2:
        if (!count(GOOSE))
            for (int i = 0; i < 1 + (shops_of(T_PADDOCK) > 0) * 2; i++) {
                int x = g.x, y = g.y;
                for (int s = 0; s < SHOPS; s++)
                    if (kind_of(s) == T_PADDOCK)
                        x = door_of(&W.thing[W.shop[s].thing]).x, y = door_of(&W.thing[W.shop[s].thing]).y;
                folk_new(GOOSE, x, y), letter(L_GOOSE, shops_of(T_PADDOCK) > 0, 0, x, y);
            }
        break;
    case 3: W.gulls = 700, letter(L_GULLS, 0, 0, g.x, g.y); break;
    case 4: letter(L_CHILD, rnd(4), 0, g.x, g.y); break;
    case 5:
        if (!W.inspect && W.here > 20) {
            int i = folk_new(INSPECTOR, g.x, g.y);
            if (i >= 0)
                W.inspect = 1, letter(L_INSPECT, 0, 0, g.x, g.y);
        }
        break;
    case 6:
        if (worth_it() > 60)
            W.cut = 420, letter(L_CUT, 0, 0, g.x, g.y);
        break;
    default:
        if (W.liked > 500 && !W.famous)
            W.famous = 1500, letter(L_FAMOUS, rnd(4), 0, g.x, g.y);
        break;
    }
}
static bool goal_met(int k)
{
    const struct place *p = &place[W.where];
    int best = 0;
    for (int i = 0; i < TRACKS; i++)
        if (W.track[i].used && W.track[i].done)
            best = MAX(best, W.track[i].thrill);
    return k == 0 ? W.came >= p->came : k == 1 ? W.liked >= p->liked : k == 2 ? W.cash - W.loan >= p->bank * 100 : best >= p->ride;
}
static int wages(void) { int n = 0; for (int r = 0; r < ROLES; r++) n += count(r) * wage_of[r]; return n; }
static int upkeep(void) { int n = 0; for (int s = 0; s < SHOPS; s++) n += thing_kind[kind_of(s)].upkeep; return n; }
static const uint16_t think_cost[4] = { 0, 60, 150, 320 };
static void idea_next(void)
{
    W.idea_for = 0;
    for (int i = 0; i < (int)sizeof idea_order && !W.idea_for; i++)
        if (!knows(idea_order[i]))
            W.idea_for = idea_order[i];
}
static void month_end(void)
{
    int w = wages();
    W.wages_was = w * 100, spend(w * 100), spend(upkeep() * 100), spend(W.loan / 100), spend(think_cost[W.think] * 100);
    if (W.ngraph == 48)
        for (int k = 0; k < 3; k++)
            memmove(W.graph[k], W.graph[k] + 1, 47 * sizeof(int16_t));
    else
        W.ngraph++;
    W.graph[0][W.ngraph - 1] = (int16_t)lim(W.cash / 10000, -32000, 32000), W.graph[1][W.ngraph - 1] = W.liked, W.graph[2][W.ngraph - 1] = W.here;
    W.took_was = W.took, W.spent_was = W.spent, W.took = W.spent = 0, W.gate_was = W.gate_took, W.gate_took = 0, W.liked_was = W.liked;
    for (int s = 0; s < SHOPS; s++)
        if (kind_of(s))
            W.shop[s].took_was = W.shop[s].took, W.shop[s].took = 0, W.shop[s].age++;
    if (++W.month == 12) {
        W.month = 0, W.year++;
        letter(L_YEAR, W.year, (int)MIN(W.came, 30000), gate().x, gate().y);
    }
    if (W.cash < 0) {
        W.debt++;
        if (W.debt >= 6 && !W.won)
            W.won = 2, letter(L_LOST, 0, 0, gate().x, gate().y);
        else
            letter(L_DEBT, W.debt, 0, gate().x, gate().y);
    } else
        W.debt = 0;
    struct spot g = gate();
    int dirt = 0;
    for (int c = 0; c < CELLS; c++)
        dirt += W.mess[c] > 1;
    if (dirt > 14)
        letter(L_MESS, 0, dirt, g.x, g.y);
    else if (W.sick > 12 && !shops_of(T_TENT))
        letter(L_SICK, 0, W.sick, g.x, g.y);
    else if (W.small > 25 && !shops_of(T_HATS) && knows(T_HATS))
        letter(L_SMALL, 0, W.small, g.x, g.y);
    W.sick = W.small = 0;
    int loo = 0, food = 0, n = 0;
    EACH(i)
        if (is_guest(&W.folk[i]))
            loo += W.folk[i].thinks == TH_LOO, food += W.folk[i].thinks == TH_HUNGRY || W.folk[i].thinks == TH_THIRSTY, n++;
    if (loo * 8 > n && n > 10)
        letter(L_LOOS, 0, loo, g.x, g.y);
    else if (food * 6 > n && n > 10)
        letter(L_HUNGRY, 0, food, g.x, g.y);
}
static void borrow(int pounds)
{
    if (pounds > 0 && W.loan < 2000000)
        W.loan += pounds * 100, W.cash += pounds * 100;
    else if (pounds < 0 && W.loan > 0 && W.cash >= -pounds * 100)
        pounds = MAX(pounds, -W.loan / 100), W.loan += pounds * 100, W.cash += pounds * 100;
}
static void letter_answer(int i, bool yes)
{
    if (i >= W.nletter)
        return;
    if (W.letter[i].kind == L_BUS && yes)                       /* they pay at the gate like anybody else */
        for (int k = 0; k < W.bus; k++) {
            int n = guest_new();
            if (n >= 0)
                W.folk[n].what = (uint8_t)(rnd(2) ? BOY : GIRL), W.folk[n].tall = (uint8_t)(105 + rnd(40)), W.folk[n].y = (int16_t)(W.folk[n].y - rnd(200));
        }
    letter_drop(i);
}
static void sim_step(void)
{
    W.steps++;
    if (W.sky > 0 ? --W.sky == 0 : 0)
        W.wet = 0;
    if (W.steps % 300 == 150 && W.sky <= 0 && rnd(100) < (place[W.where].wet * (W.month < 2 || W.month > 8 ? 13 : 9)) / 40)
        W.sky = (int16_t)(500 + rnd(1100)), W.wet = (uint8_t)(1 + rnd(2)), letter(L_RAIN, W.wet, 0, gate().x, gate().y);
    if (W.cut > 0 && --W.cut == 0)
        letter(L_CUT_OVER, 0, 0, gate().x, gate().y);
    if (W.gulls > 0) {
        W.gulls--;
        if (W.gulls % 50 == 0)
            EACH(i) {
                struct folk *p = &W.folk[i];
                if (is_guest(p) && (p->hold & 7) == HOLD_CHIPS && p->state != ST_RIDE && rnd(4) == 0) {
                    p->hold &= (uint8_t)~7, p->hold_t = 0, p->food = 560, cheer(p, -50), think(p, TH_GULL, 0), say(p, B_CROSS, 4), tell(EV_GULL, p->cx, p->cy, 0);
                    break;
                }
            }
    }
    if (W.famous > 0 && --W.famous == 0)
        letter(W.liked > 560 ? L_FAMOUS_WELL : L_FAMOUS_BADLY, 0, 0, gate().x, gate().y), please(W.liked > 560 ? 40 : -30);
    if (W.steps % 90 == 1)
        nice_map();
    EACH(i) {
        struct folk *p = &W.folk[i];
        if (is_guest(p))
            guest_step(i);
        else if (is_staff(p))
            staff_step(i);
        else
            beast_step(i);
    }
    for (int s = 0; s < SHOPS; s++)
        if (kind_of(s))
            shop_step(s);
    if (W.steps % 30 == 7)
        arrive();
    if (W.steps % 60 == 11)
        judge(), trouble(), W.next_in = (int16_t)(W.next_in - 59);
    for (int i = 0; i < W.nletter; i++)
        if (--W.letter[i].t <= 0 && W.letter[i].kind != L_LOST)
            letter_drop(i), i--;
    if (W.idea_for && W.think) {
        W.ideas += W.think * 2 + 1;
        if (W.ideas >= thing_kind[W.idea_for].idea * 30) {
            W.know |= 1u << W.idea_for, W.ideas = 0, letter(L_IDEA, W.idea_for, 0, gate().x, gate().y), tell(EV_IDEA, gate().x, gate().y, 0);
            idea_next();
        }
    }
    if (W.steps % MONTH == 0)
        month_end();
    if (!W.won && W.steps % 30 == 0 && goal_met(0) && goal_met(1) && goal_met(2) && goal_met(3))
        W.won = 1, letter(L_WON, 0, 0, gate().x, gate().y), tell(EV_WIN, gate().x, gate().y, 0);
}

/* ---- taking things down ---- */
static void shop_clear(int s)
{
    struct shop *o = &W.shop[s];
    let_out(s);
    while (o->nq) {
        struct folk *p = &W.folk[o->q[0]];
        q_leave(o->q[0]), stand_at(p), p->shop = -1, p->state = ST_IDLE, p->job = 1;
    }
    EACH(i) {
        struct folk *p = &W.folk[i];
        if (p->shop == s)
            p->shop = -1, p->state = p->state == ST_HELD || p->state == ST_LEAVE ? p->state : ST_IDLE, p->job = 1, p->t = 0;
        if (p->last_shop == s)
            p->last_shop = -1;
    }
    o->thing = -1;
}
static void thing_sell(int i)                                   /* half of it back */
{
    struct thing *t = &W.thing[i];
    if (!t->kind)
        return;
    int back = thing_kind[t->kind].cost * 50, id = track_of(i);
    if (id >= 0)
        back += W.track[id].n * 2000, W.track[id].used = 0, rails[id].n = 0;
    if (t->shop >= 0)
        shop_clear(t->shop);
    W.cash += back, t->kind = 0;
    tell(EV_BUILT, t->x, t->y, 0);
    w_map(), nice_map();
}
static int thing_on(int x, int y)
{
    for (int i = 0; i < THINGS; i++) {
        int w, h;
        if (!W.thing[i].kind)
            continue;
        size_of(W.thing[i].kind, W.thing[i].face, &w, &h);
        if (x >= W.thing[i].x && y >= W.thing[i].y && x < W.thing[i].x + w && y < W.thing[i].y + h)
            return i;
    }
    return -1;
}
static bool knock(int x, int y)                                 /* whatever is there; rides have to be sold from their own board */
{
    if (!inside(x, y))
        return false;
    int c = AT(x, y), i = thing_on(x, y);
    if (i >= 0) {
        int g = thing_kind[W.thing[i].kind].group;
        if (g == G_RIDE)
            return false;
        thing_sell(i);
        return true;
    }
    if (W.path[c]) {
        if (is_gate(x, y))
            return false;
        W.path[c] = 0, W.mess[c] = 0, w_map(), tell(EV_BUILT, x, y, 0);
        return true;
    }
    if ((W.ground[c] == G_TREE || W.ground[c] == G_ROCK) && W.cash >= (W.ground[c] == G_ROCK ? 6000 : 1500)) {
        spend(W.ground[c] == G_ROCK ? 6000 : 1500), W.ground[c] = G_GRASS, tell(EV_BUILT, x, y, 0);
        return true;
    }
    return false;
}

/* ---- building a coaster ---- */
enum { PIECE_COST = 2500, LOOP_COST = 15000 };
static int piece_cost(char c) { return c == 'O' ? LOOP_COST : PIECE_COST; }
static int track_add(int id, char c, bool spend_it)             /* 0, or why not (piece_why), 8 no money, 9 no more */
{
    struct track *t = &W.track[id];
    if (t->n >= PIECES || t->done)
        return 9;
    if (spend_it && W.cash < piece_cost(c))
        return 8;
    struct joint j = track_end(t);
    int no = piece_may(j, c);
    if (no) {                                                   /* unless it has come home */
        struct track b = *t;
        b.way[b.n++] = c;
        (void)b;
        return no;
    }
    struct spot s[3];
    struct joint e;
    int n = piece_cells(j, c, s, &e);
    for (int i = 0; i < n; i++)
        if (W.ground[AT(s[i].x, s[i].y)] == G_TREE)
            W.ground[AT(s[i].x, s[i].y)] = G_GRASS;
    t->way[t->n++] = c, over_add(j, c, id);
    if (spend_it)
        spend(piece_cost(c));
    if (track_home(t, track_end(t))) {
        t->done = 1, track_lay(id);
        struct shop *o = shop_of(t->thing);
        if (!t->fail && o) {
            o->thrill = (uint8_t)t->thrill, o->queasy = (uint8_t)t->queasy, o->shut = 0;
            o->price = (int16_t)lim((290 + t->thrill * 9) / 10 * 10, 100, 1500);
            tell(EV_WIN, W.thing[t->thing].x, W.thing[t->thing].y, 1);
            if (rails[id].n)
                o->busy = 1, o->t = 0, o->nin = 0;              /* once round with nobody in it, to be on the safe side */
        }
    } else
        rails[id].n = 0;
    return 0;
}
static void track_undo(int id)
{
    struct track *t = &W.track[id];
    struct shop *o = shop_of(t->thing);
    if (!t->n)
        return;
    if (o && o->busy)
        let_out(W.thing[t->thing].shop), o->busy = 0, o->t = 0;
    if (o)
        o->shut = 1;
    W.cash += piece_cost(t->way[--t->n]) / 2, t->done = t->fail = 0, rails[id].n = 0;
    over_all();
}
/* The shortest way back to the station from wherever it has got to: for those who have had enough. */
static int track_back(int id, int try_)
{
    static uint8_t came[GW * GH * (TOP + 1) * 4];               /* the piece that got there, and one more */
    static int32_t heap[GW * GH * (TOP + 1) * 4];
    static uint8_t bucket_d[GW * GH * (TOP + 1) * 4];
    char parts[] = "sudlrDjkmn";
    struct track *t = &W.track[id];
    const struct thing *o = &W.thing[t->thing];
    int n = 0, goal = -1;
#define ST(j) (((j.h * 4 + j.way) * GH + j.y) * GW + j.x)
    struct joint a = track_end(t);
    struct spot s[3];
    memset(came, 0, sizeof came);
    for (int i = 9; i > 0 && try_; i--) {                       /* another way about it each time */
        int k = rnd(i + 1);
        char c = parts[i];
        parts[i] = parts[k], parts[k] = c;
    }
    came[ST(a)] = 255, heap[n++] = ST(a);
    bucket_d[ST(a)] = (uint8_t)(a.d + 2);
    for (int at = 0; at < n && goal < 0; at++) {      /* a plain flood: every piece counts the same */
        int c = heap[at];
        struct joint j = { (int16_t)(c % GW), (int16_t)(c / GW % GH), (int8_t)(c / (GW * GH) % 4), (int8_t)(c / (GW * GH * 4)), (int8_t)(bucket_d[c] - 2) }, e;
        if (j.x == o->x && j.y == o->y && !j.h && j.way == (o->face ? S_ : E_) && c != ST(a)) {
            goal = c;
            break;
        }
        for (int k = 0; parts[k]; k++) {
            if (piece_may(j, parts[k]))
                continue;
            piece_cells(j, parts[k], s, &e);
            if (!inside(e.x, e.y) || e.h < 0 || e.h > TOP)
                continue;
            int q = ST(e);
            if (came[q])
                continue;
            came[q] = (uint8_t)(k + 1), bucket_d[q] = (uint8_t)(e.d + 2);
            heap[n++] = q;
        }
    }
    if (goal < 0)
        return -2;                                              /* there is no way at all */
    /* back along it: each piece is undone by trying where it could have begun */
    char way[PIECES];
    int m = 0, c = goal;
    while (came[c] != 255 && m < PIECES) {
        char p = parts[came[c] - 1];
        struct joint e = { (int16_t)(c % GW), (int16_t)(c / GW % GH), (int8_t)(c / (GW * GH) % 4), (int8_t)(c / (GW * GH * 4)), 0 }, b = { 0, 0, 0, 0, 0 }, z;
        int d, k = way_of(p, &d);
        b.h = (int8_t)(e.h - d), b.way = (int8_t)((e.way - (k == 2 ? 0 : k)) & 3);
        piece_cells(b, p, s, &z);
        b.x = (int16_t)(e.x - z.x), b.y = (int16_t)(e.y - z.y);
        way[m++] = p, c = ST(b);
    }
#undef ST
    int added = 0;
    while (m-- > 0) {
        if (track_add(id, way[m], true)) {
            while (added--)
                track_undo(id);
            return -1;
        }
        added++;
    }
    return added;
}
static int track_finish(int id)
{
    int got = -1;
    for (int k = 0; k < 14 && got == -1; k++)
        got = track_back(id, k);
    return got < 0 ? -1 : got;
}
static int ready_cost(int n) { int c = thing_kind[T_COASTER].cost * 100; for (const char *s = ready_made[n].way; *s; s++) c += piece_cost(*s); return c; }
static int ready_may(int n, int x, int y, int face)             /* the whole of it, there */
{
    int no = thing_may(T_COASTER, x, y, face);
    if (no)
        return no;
    struct thing t = { T_COASTER, (uint8_t)x, (uint8_t)y, (uint8_t)face, -1, 0 };
    struct joint j = joint_start(&t), e;
    struct spot s[3], d = door_of(&t);
    for (const char *c = ready_made[n].way; *c; c++) {
        int k = piece_cells(j, *c, s, &e);
        for (int i = 0; i < k; i++) {
            if (!inside(s[i].x, s[i].y))
                return NO_OURS;
            if (MIN(j.h, e.h) < 4 && s[i].x == d.x && s[i].y == d.y)
                return NO_HERE;
        }
        no = piece_may(j, *c);
        if (no)
            return no == 1 ? NO_OURS : no == 6 ? NO_TRACK : NO_HERE;
        j = e;
    }
    return 0;
}
static int ready_put(int n, int x, int y, int face)
{
    int no = !knows(T_COASTER) ? NO_KNOW : ready_may(n, x, y, face);
    if (no)
        return -no;
    if (W.cash < ready_cost(n))
        return -NO_MONEY;
    int i = thing_put(T_COASTER, x, y, face);
    if (i < 0)
        return i;
    int id = track_of(i);
    W.track[id].car = ready_made[n].car;
    for (const char *c = ready_made[n].way; *c; c++)
        if (track_add(id, *c, true)) {
            thing_sell(i);
            return -NO_HERE;
        }
    return i;
}

/* ---- a new park ---- */
static void land(int sort)
{
    struct spot g = gate();
    for (int y = 0; y < GH; y++)
        for (int x = 0; x < GW; x++) {
            int c = AT(x, y), h = hash2(x + sort * 91, y), edge = MIN(MIN(x, GW - 1 - x), y), k = G_GRASS;
            int a = x * 2 - GW, b = y * 2 - GH, n = (sine(x * 9 + sort * 40) + sine(y * 11 + x * 3) + sine(x * 5 - y * 7)) / 512;
            if (edge < 2 || y > g.y)
                k = y > GH - 3 ? G_ROAD : G_OUT;
            else if (sort == LAND_BEACH && x + n / 4 < 11)
                k = x + n / 4 < 7 ? G_WATER : G_SAND;
            else if (sort == LAND_POND && a * a + (b + 10) * (b + 10) + n * 22 < 330)
                k = G_WATER;
            else if (sort == LAND_QUARRY && h % 17 == 0 && ABS(x - g.x) > 2)
                k = G_ROCK;
            else if (sort == LAND_QUARRY && n > 12)
                k = G_SAND;
            else if (sort == LAND_BURN && ABS(y - 18 - n / 5) < 2 && x % 14 > 2)
                k = G_WATER;
            else if (sort == LAND_ISLAND && a * a * 4 / 5 + (b - 6) * (b - 6) + n * 26 > 1480 && y < GH - 9)
                k = G_WATER;
            else if (sort == LAND_ISLAND && a * a * 4 / 5 + (b - 6) * (b - 6) + n * 26 > 1240 && y < GH - 9)
                k = G_SAND;
            else if (sort == LAND_LINKS && n > 13)
                k = G_SAND;
            else if (sort == LAND_LINKS && a * a + (b + 30) * (b + 30) * 3 < 130)
                k = G_WATER;
            int woods = sort == LAND_WOOD ? 5 : sort == LAND_LINKS ? 40 : sort == LAND_BEACH ? 50 : 24;
            if (k == G_GRASS && h % woods == 1 && !(ABS(x - g.x) < 4 && y > g.y - 8))
                k = G_TREE;
            W.ground[c] = (uint8_t)k;
        }
    for (int y = g.y - 5; y < GH; y++)                          /* the way in */
        for (int x = g.x - 1; x <= g.x; x++)
            W.path[AT(x, y)] = PA_PATH, W.ground[AT(x, y)] = y > GH - 3 ? G_ROAD : G_GRASS;
}
static void world_new(int where, uint32_t seed)
{
    memset(&W, 0, sizeof W), memcpy(W.magic, "MBT1", 4);
    W.seed = seed ? seed : 1, W.where = (uint8_t)where, W.month = 3, W.cash = place[where].cash * 100, W.loan = place[where].loan * 100, W.liked = W.liked_was = 420, W.gate_price = 100, W.think = 1, W.next_in = 1500;
    for (int i = 0; i < FOLK; i++)
        W.folk[i].what = GONE;
    for (int i = 0; i < SHOPS; i++)
        W.shop[i].thing = -1;
    for (int k = 1; k < THINGS_; k++)
        if (!thing_kind[k].idea)
            W.know |= 1u << k;
    for (int k = 0; k < place[where].known; k++)
        W.know |= 1u << idea_order[k];
    idea_next();
    for (int i = 0; i < TRACKS; i++)
        rails[i].n = 0;
    land(place[where].land);
    w_map(), nice_map();
    struct spot g = gate();
    hire(SWEEPER), hire(FIXER), W.cash = place[where].cash * 100, W.spent = 0;
    folk_new(CAT, g.x - 1, g.y - 3);
    nev = 0;
}
static uint32_t world_sum(void)                                 /* so that a saved game can be known for one */
{
    uint32_t h = 2166136261u, was = W.sum;
    W.sum = 0;
    for (size_t i = 0; i < sizeof W; i++)
        h = (h ^ ((const uint8_t *)&W)[i]) * 16777619u;
    W.sum = was;
    return h;
}
static bool world_sound(void)
{
    if (memcmp(W.magic, "MBT1", 4) || W.sum != world_sum() || W.where >= PLACES)
        return false;
    for (int i = 0; i < TRACKS; i++)
        rails[i].n = 0;
    w_map(), nice_map();
    for (int i = 0; i < TRACKS; i++)
        if (W.track[i].used)
            track_lay(i);
    return true;
}
