#pragma once
/*
 * Must Be This Tall: somebody who runs a park by himself (original). The
 * attract mode is his, and so are the trials in tests/host. He lays a wide
 * street up the middle with lanes off it, and puts things along them.
 */
static struct { int wait, lanes, fail; } Z;
static void robot_new(void) { Z.wait = 20, Z.lanes = 0, Z.fail = 0; }
static int robot_line(int x, int y, int dx, int dy, int n)      /* path, until something stops it */
{
    int k = 0;
    while (k < n && !path_put(x + dx * k, y + dy * k, PA_PATH))
        k++;
    return k;
}
static bool beside(int x, int y) { for (int k = 0; k < 4; k++) if (inside(x + way_x[k], y + way_y[k]) && W.path[AT(x + way_x[k], y + way_y[k])] == PA_PATH) return true; return false; }
static int squeeze(int kind, int x, int y, int face)           /* how many squares round it have something in them already */
{
    int w, h, n = 0;
    size_of(kind, face, &w, &h);
    for (int b = -1; b <= h; b++)
        for (int a = -1; a <= w; a++)
            n += inside(x + a, y + b) && taken[AT(x + a, y + b)];
    return n;
}
static int robot_put(int kind)                                  /* as near to the gate as its door will go */
{
    struct spot g = gate();
    const uint16_t *f = to_cell(g.x, g.y);
    int best = 1 << 20, bx = 0, by = 0, bf = 0, line = lines_up(kind) ? 3 : 0;
    for (int y = 2; y < GH; y++)
        for (int x = 2; x < GW; x++)
            for (int face = 0; face < 2; face++) {
                struct thing t = { (uint8_t)kind, (uint8_t)x, (uint8_t)y, (uint8_t)face, -1, 0 };
                struct spot d = has_door(kind) ? door_of(&t) : (struct spot){ (int16_t)x, (int16_t)y };
                int ox = face ? 1 : 0, oy = !ox, ex = d.x + ox * line, ey = d.y + oy * line;
                if (!inside(d.x, d.y) || !inside(ex, ey))
                    continue;
                int c = AT(ex, ey);
                if (line || !has_door(kind) ? !beside(ex, ey) && W.path[c] != PA_PATH : W.path[c] != PA_PATH)
                    continue;
                if (!has_door(kind) && !beside(x, y))
                    continue;
                int near = W.path[c] ? f[c] : 999;
                for (int k = 0; k < 4 && near == 999; k++)
                    if (inside(ex + way_x[k], ey + way_y[k]) && f[AT(ex + way_x[k], ey + way_y[k])] < near)
                        near = f[AT(ex + way_x[k], ey + way_y[k])];
                int q = near * 4 + rnd(10);
                if (near >= 999 || q >= best || thing_may(kind, x, y, face))
                    continue;
                q += squeeze(kind, x, y, face) * (thing_kind[kind].group == G_RIDE ? 9 : 5);      /* leave some grass */
                bool clear = true;
                for (int i = 0; i < line && clear; i++)
                    clear = !W.path[AT(d.x + ox * i, d.y + oy * i)] && !cell_may(d.x + ox * i, d.y + oy * i);
                if (thing_kind[kind].group != G_RIDE && near_thing(x, y, kind, 9) >= 0 && kind != T_BENCH)
                    q += 60;
                if (clear && q < best)
                    best = q, bx = x, by = y, bf = face;
            }
    if (best == 1 << 20 || W.cash < thing_cost(kind, bx, by, bf) + 20000)
        return -1;
    int i = thing_put(kind, bx, by, bf);
    if (i >= 0 && line) {
        struct spot d = door_of(&W.thing[i]);
        for (int n = 0; n < line; n++)
            path_put(d.x + bf * n, d.y + !bf * n, PA_QUEUE);
        if (!beside(d.x + bf * (line - 1), d.y + !bf * (line - 1)))
            path_put(d.x + bf * line, d.y + !bf * line, PA_PATH);
    }
    return i;
}
static bool robot_coaster(void)                                 /* one off the shelf, wherever it will go */
{
    for (int n = (int)(sizeof ready_made / sizeof *ready_made) - 1; n >= 0; n--)
        if (W.cash > ready_cost(n) * 3 / 2)
            for (int t = 0; t < 500; t++) {
                int x = 3 + rnd(GW - 8), y = 3 + rnd(GH - 10), f = rnd(2);
                struct thing o = { T_COASTER, (uint8_t)x, (uint8_t)y, (uint8_t)f, -1, 0 };
                struct spot d = door_of(&o);
                if (!inside(d.x + f, d.y + !f) || !(beside(d.x, d.y) || beside(d.x + f, d.y + !f)) || ready_may(n, x, y, f) || ready_put(n, x, y, f) < 0)
                    continue;
                path_put(d.x, d.y, PA_QUEUE), path_put(d.x + f, d.y + !f, PA_QUEUE), path_put(d.x + 2 * f, d.y + 2 * !f, PA_PATH);
                return true;
            }
    return false;
}
static void robot(void)
{
    struct spot g = gate();
    for (int i = 0; i < W.nletter; i++)
        if (letter_asks(W.letter[i].kind) == 2 && W.letter[i].t < 500) {
            letter_answer(i, true);
            break;
        }
    if (--Z.wait > 0)
        return;
    Z.wait = 30;
    if (Z.lanes < 7 && (Z.lanes < 2 || W.cash > 300000)) {
        static const int8_t lane_at[7][4] = { { 0, -5, 0, -17 }, { -1, -9, -14, 0 }, { 1, -9, 14, 0 }, { -1, -16, -14, 0 }, { 1, -16, 14, 0 }, { -1, -22, -14, 0 }, { 1, -22, 14, 0 } };
        const int8_t *l = lane_at[Z.lanes++];
        int dx = l[2] > 0 ? 1 : l[2] < 0 ? -1 : 0, dy = l[3] > 0 ? 1 : l[3] < 0 ? -1 : 0, n = MAX(ABS(l[2]), ABS(l[3]));
        robot_line(g.x + l[0], g.y + l[1], dx, dy, n);
        if (Z.lanes == 1)
            robot_line(g.x - 1, g.y - 5, 0, -1, n);
        return;
    }
    int here = MAX(W.here, 1), rides = 0;
    for (int s = 0; s < SHOPS; s++) {
        rides += thing_kind[kind_of(s)].group == G_RIDE;
        if (kind_of(s) == T_BROLLIES)
            W.shop[s].price = W.sky > 0 ? 300 : 200;
    }
    W.gate_price = (int16_t)(lim(worth_it() * 7, 60, 900) / 10 * 10);
    W.think = W.cash > 600000 ? 3 : W.cash > 250000 ? 2 : rides < 5 ? 0 : 1;
    if (W.loan && W.cash > 1200000 && !W.demo)
        borrow(-1000);
    if (count(FIXER) < 1 + rides / 6 && W.cash > 50000) {
        hire(FIXER);
        return;
    }
    if (count(SWEEPER) < 1 + here / 60 && W.cash > 40000) {
        hire(SWEEPER);
        return;
    }
    if (count(GOOSEY) < here / 70 && W.cash > 200000) {
        hire(GOOSEY);
        return;
    }
    int want = 0;
    static const uint8_t first[] = { T_CUDDIES, T_CHIPS, T_SLIDEY, T_LOOS, T_TEA, T_BENCH, T_HAGGIS, T_ICE, T_COSIES, T_BIN, T_BENCH };
    for (int i = 0; i < (int)sizeof first && !want; i++)
        if (near_thing(GW / 2, GH / 2, first[i], GW) < 0)
            want = first[i];
    if (!want && shops_of(T_LOOS) < 1 + here / 50) want = T_LOOS;
    if (!want && shops_of(T_CHIPS) < 1 + here / 55) want = T_CHIPS;
    if (!want && shops_of(T_TEA) < 1 + here / 55) want = T_TEA;
    if (!want && shops_of(T_BENCH) < 2 + here / 16) want = T_BENCH;
    if (!want && W.sick > 3 && !shops_of(T_TENT)) want = T_TENT;
    if (!want && rnd(3)) {
        static const uint8_t small[] = { T_BIN, T_FLOWERS, T_LAMP, T_GNOME, T_TOPIARY, T_LAMP };
        int n = 0, k = small[rnd((int)sizeof small)];
        for (int i = 0; i < THINGS; i++)
            n += W.thing[i].kind == k;
        if (n < 3 + here / 24 && knows(k) && W.cash > 180000)
            want = k;
    }
    if (!want && !W.track[0].used && knows(T_COASTER) && W.cash > 400000) {
        if (robot_coaster())
            return;
    }
    if (!want) {                                                /* the dearest new thing there is the money for */
        int most = 0, left = rides < 7 ? 45000 : 120000;
        for (int k = 1; k < THINGS_; k++)
            if (k != T_COASTER && knows(k) && !shops_of(k) && has_door(k) && thing_kind[k].cost > most && W.cash > thing_kind[k].cost * 100 + left)
                most = thing_kind[k].cost, want = k;
    }
    if (!want && rides < 15 && W.cash > 1500000 && place[W.where].bank * 100 < W.cash - W.loan - 500000)
        want = idea_order[rnd((int)sizeof idea_order)];
    if (want && knows(want) && want != T_COASTER && W.cash > thing_kind[want].cost * 100 + 30000 && robot_put(want) < 0)
        Z.fail++;
}
