#pragma once
/*
 * Bedpan Alley: somebody who runs a hospital by himself (original). The
 * attract mode is his, and so are the trials in tests/host.
 */
static struct { int wait, next; } Z;
static void robot_new(void) { Z.wait = 30, Z.next = 0; }
static int rooms_of(int kind) { int n = 0; for (int r = 0; r < ROOMS; r++) n += W.room[r].kind == kind; return n; }
static int robot_room(int kind)                                 /* somewhere along a wall, and near the door if it can be */
{
    const struct room_kind *k = &room_kind[kind];
    struct spot g = gate();
    int best = 1 << 20, bx = 0, by = 0, bw = 0, bh = 0;
    if (!knows(kind) || W.cash < room_cost(kind, k->w, k->h))
        return -1;
    for (int t = 0; t < 2; t++) {
        int w = t ? k->h : k->w, h = t ? k->w : k->h;
        for (int y = 0; y + h <= GH; y++)
            for (int x = 0; x + w <= GW; x++) {
                if (!floor_free(x, y, w, h))
                    continue;
                int edge = 0, gap = 0;                          /* against something all along, or else a corridor two wide */
                for (int i = -1; i <= w; i++)
                    for (int q = 0; q < 2; q++) {
                        int cy = q ? y + h : y - 1, in_ = inside(x + i, cy) && W.ground[AT(x + i, cy)] && !W.in[AT(x + i, cy)];
                        edge += !in_;
                        int c2 = q ? cy + 1 : cy - 1;
                        gap += in_ && !(inside(x + i, c2) && W.ground[AT(x + i, c2)] && !W.in[AT(x + i, c2)]);
                    }
                for (int i = 0; i < h; i++)
                    for (int q = 0; q < 2; q++) {
                        int cx = q ? x + w : x - 1, in_ = inside(cx, y + i) && W.ground[AT(cx, y + i)] && !W.in[AT(cx, y + i)];
                        edge += !in_;
                        int c2 = q ? cx + 1 : cx - 1;
                        gap += in_ && !(inside(c2, y + i) && W.ground[AT(c2, y + i)] && !W.in[AT(c2, y + i)]);
                    }
                int near = ABS(x + w / 2 - g.x) + ABS(y + h / 2 - g.y), q = near * 2 - edge * 4 + gap * 12 + (near < 6 ? 60 : 0) + rnd(3 + Z.next * 6);
                if (q < best)
                    best = q, bx = x, by = y, bw = w, bh = h;
            }
    }
    int dx, dy, way;
    Z.next = Z.next > 20 ? 0 : Z.next + 1;                      /* further afield, should this one not do */
    if (best == 1 << 20 || !room_door(kind, bx, by, bw, bh, &dx, &dy, &way))
        return -1;
    Z.next = 0;
    return room_put(kind, bx, by, bw, bh, dx, dy, way, false);
}
static bool robot_thing(int kind, int room, int x, int y, int reach)
{
    for (int n = 0; n < 60; n++) {
        int cx = x + rnd(reach * 2 + 1) - reach, cy = y + rnd(reach * 2 + 1) - reach, f = rnd(2);
        if (inside(cx, cy) && W.in[AT(cx, cy)] == room + 1 && thing_put(kind, cx, cy, f) > 0)
            return true;
    }
    return false;
}
static int robot_hire(int role)
{
    int best = -1, v = -1;
    for (int i = 0; i < POOL; i++) {
        const struct offer *o = &W.pool[role][i];
        int q = o->skill - (o->habit == H_CLUMSY || o->habit == H_MOAN) * 25 + (o->habit == H_KIND) * 15;
        if (o->wage && q > v)
            v = q, best = i;
    }
    return best < 0 ? -1 : hire(role, best);
}
static void robot(void)
{
    for (int i = 0; i < W.nletter; i++)
        if (letter_asks(W.letter[i].kind) == 2 && W.letter[i].t < 500) {
            letter_answer(i, 1);
            break;
        }
    if (--Z.wait > 0)
        return;
    Z.wait = 25;
    struct spot g = gate();
    if (!rooms_of(R_DESK)) {
        robot_thing(T_DESK, -1, g.x, g.y - 4, 3);
        return;
    }
    static const uint8_t first[] = { R_LOOK, R_POTION, R_PROD, R_LOO, R_KETTLE };
    for (unsigned i = 0; i < ARRAY_SIZE(first); i++)
        if (!rooms_of(first[i])) {
            robot_room(first[i]);
            return;
        }
    int wantd = 0, wantn = 0, rooms = 0;
    for (int r = 0; r < ROOMS; r++)
        for (int k = 0; k < 2; k++)
            if (W.room[r].kind && W.room[r].kind != R_SHED)
                wantd += room_kind[W.room[r].kind].staff[k] == DOCTOR, wantn += room_kind[W.room[r].kind].staff[k] == NURSE, rooms++;
    rooms /= 2;
    wantd = (wantd * 3 + 3) / 4, wantn = (wantn * 3 + 3) / 4;   /* they take turns */
    wantd += (rooms_of(R_SHED) > 0);
    int pay = wages();
    if (count(CLERK) < rooms_of(R_DESK) + (W.month + W.year * 12 > 2)) { robot_hire(CLERK); return; }
    if (count(DOCTOR) < wantd && W.cash > pay) { robot_hire(DOCTOR); return; }
    if (count(NURSE) < wantn && W.cash > pay) { robot_hire(NURSE); return; }
    if (count(PORTER) < 1 + rooms / 6) { robot_hire(PORTER); return; }
    if (W.cash < pay && W.loan < 10000)
        borrow(2500);
    else if (W.loan && W.cash > pay * 3 + 5000)
        borrow(-2500);
    int keep = pay + 800;
    if (rooms_of(R_LOOK) < 2 + (W.where > 3) && W.cash > pay + 1200 && robot_room(R_LOOK) >= 0)     /* everybody goes there first */
        return;
    for (int i = 0; i < ILLS; i++)                              /* what people have come with */
        if (W.cash > keep + room_kind[ill[i].room].cost && (place[W.where].ills >> i & 1)) {
            int k = ill[i].room;
            if (k == R_THEATRE && !rooms_of(R_WARD))
                k = R_WARD;
            if (!rooms_of(k) && knows(k)) {
                robot_room(k);
                return;
            }
        }
    if (W.idea_for && !rooms_of(R_SHED) && W.cash > keep + 2000) { robot_room(R_SHED); return; }
    for (int r = 0; r < ROOMS; r++)                             /* somewhere to sit, near every door */
        if (W.room[r].kind && W.room[r].kind != R_KETTLE && W.room[r].kind != R_LOO && W.room[r].kind != R_SHED && W.cash > keep && rnd(4) == 0) {
            struct spot s = outside(&W.room[r]);
            int n = 0;
            for (int i = 0; i < THINGS; i++)
                n += W.thing[i].kind == T_CHAIRS && ABS(W.thing[i].x - s.x) + ABS(W.thing[i].y - s.y) < 7;
            if (n < 2 && robot_thing(T_CHAIRS, -1, s.x, s.y, 4))
                return;
        }
    int tea = 0, plant = 0, bin = 0;
    for (int i = 0; i < THINGS; i++)
        tea += W.thing[i].kind == T_TEA, plant += W.thing[i].kind == T_PLANT, bin += W.thing[i].kind == T_BIN;
    if (W.cash > keep && tea * 9 < rooms) { robot_thing(T_TEA, -1, g.x, g.y - 6, 10); return; }
    if (W.cash > keep && plant * 3 < rooms * 2) { robot_thing(T_PLANT, -1, g.x, g.y - 6, 10); return; }
    if (W.cash > keep && bin * 3 < rooms) { robot_thing(T_BIN, -1, g.x, g.y - 6, 10); return; }
    int busy = -1, n = 3;
    for (int r = 0; r < ROOMS; r++)
        if (W.room[r].kind && !W.room[r].shut && W.room[r].nq > n && rooms_of(W.room[r].kind) < 5 && (W.room[r].kind != R_LOOK || rooms_of(R_LOOK) < 4))
            n = W.room[r].nq, busy = W.room[r].kind;
    if (busy == R_DESK && W.cash > keep) { robot_thing(T_DESK, -1, g.x, g.y - 4, 5); return; }
    if (busy > 0 && W.cash > keep + room_kind[busy].cost) { robot_room(busy); return; }
    if (knows(R_XRAY) && !rooms_of(R_XRAY) && W.cash > keep + 3500) { robot_room(R_XRAY); return; }
    if (rooms_of(R_LOO) < 1 + rooms / 12 && W.cash > keep + 1000) { robot_room(R_LOO); return; }
    if (rooms_of(R_KETTLE) < 1 + rooms / 11 && W.cash > keep + 1500) { robot_room(R_KETTLE); return; }
    if (rooms_of(R_EAR) < 1 && knows(R_EAR) && W.cash > keep + 6000) { robot_room(R_EAR); return; }
}
