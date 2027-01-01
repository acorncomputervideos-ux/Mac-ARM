#pragma once
/*
 * The Sunday Run, from the front door to the tea table (original code;
 * docs/SUNDAYRUN.md): the clock, the forks, the Wardens, Morag, what Edwin
 * thinks of it all, and every screen there is. sundayrun.c is the window.
 */
enum { S_TITLE, S_RADIO, S_RUN, S_OVER, S_HOME, S_WHERE, S_HOW, S_BOARD, S_ATTRACT };
enum { IN_L = 1, IN_R = 2, IN_U = 4, IN_D = 8, IN_OK = 16, IN_BACK = 32 };
enum { RUN_ = 0, CLOCK_ = 1, TUNES = 4, BEST = 6, GHOST = 1500, GHOST_EVERY = 4 };
enum { RUN_MAGIC = 0x53755231 };
struct ghost { int32_t time; int32_t n; struct { int32_t pos; int16_t x, yaw; } at[GHOST]; };
static struct prefs {
    uint32_t magic;
    int32_t best[BEST];                 /* the run: the scores, and how each ended */
    int8_t ended[BEST];
    int32_t quickest[PLACES];           /* against the clock, in sixtieths */
    uint16_t seen, homes, runs;         /* places been to, and ways home found: a bit each */
    uint8_t tune, no_music, no_sound, auto_go, rumble_off;
    int32_t morags, tins, wardens;
} prefs;
static struct {
    int screen, pick, mode, leg, place, age, tune, wait, place_at, place_end, goal;
    int32_t clock, took, lock_pos, legs_time;
    int name_t, say_t, added, next_warden, passed_check, tick, go, auto_t, ended, row, over_t, track_t, last_tick, idle;
    bool paused, demo;
    char say[44];
    uint8_t road[LEGS];
    struct hour was;
    int ghost_n;
} G1;
static struct ghost ghosts[2];          /* the best there has been, and the one being driven */
static const char *const tunes[TUNES] = { "Gran's Good Car", "Two-Lane Sunday", "Headlamp Weather", "The Long Way Home" };
static void play_music(int which);      /* 0 none, 1 to 4 the radio, 5 the front page, 6 home, 7 cold tea */
static void rumble(int much, int time);
static void keep(void);
static bool ghost_load(int place);
static void ghost_keep(int place);

static void edwin(const char *s)
{
    int n = 0;
    if (G1.demo || (G1.say_t > 60 && s[0] != '!'))
        return;
    for (s += *s == '!'; s[n] && n < 42; n++)
        G1.say[n] = s[n];
    G1.say[n] = 0, G1.say_t = 150;
}
static int leg_seconds(int leg) { static const uint8_t t[LEGS] = { 62, 52, 50, 48, 46 }; return t[leg]; }

/* Forget what has been driven, and lay the next place after what is left */
static void next_leg(void)
{
    int here = (me.pos + CARZ) / SEG, cut = MAX(0, here - 30) / 2048 * 2048, o = 0;
    if (cut) {                                  /* by so much that the ground's pattern does not jump */
        for (int i = cut; i < segs; i++)
            road[i - cut] = road[i];
        for (int i = 0; i < nthings; i++)
            if (things[i].at >= cut)
                things[o] = things[i], things[o++].at -= cut;
        nthings = o, segs -= cut, me.pos -= cut * SEG, G1.lock_pos -= cut * SEG, fork_at -= cut;
        for (int i = 0; i < ncars; i++)
            cars[i].pos -= cut * SEG;
    }
    for (int i = 0; i < nthings; i++)           /* what was passed long ago makes room */
        if (things[i].pic == -1)
            things[i].at = MAX(things[i].at, 0);
    bool last = G1.leg == LEGS - 1;
    lay_mid = road[segs - 1].mid, lay_y = road[segs - 1].y, lay_bend = road[segs - 1].bend;
    int a = segs, far = road[segs - 1].twin, side = far > 0 ? 1 : -1;
    dice = 1984 + (uint32_t)G1.place * 77;
    G1.place_end = lay_place(G1.place, false, last, false);
    for (int n = 0; n < 300 && a + n < segs; n++)       /* the road not taken goes its own way */
        road[a + n].twin = far + side * n * n * 2 / 5;
    G1.place_at = a, fork_at = last ? 1 << 30 : G1.place_end;
    G1.goal = last ? segs - 340 : 0;
    settle();
}
static void chosen(void)
{
    int32_t car_z = me.pos + CARZ - NEARZ + 200;
    bool right = (me.x >> 8) * 2 > twin_at(car_z);
    if (right) {
        me.x -= twin_at(car_z) * 256;
        for (int i = fork_at; i < segs; i++)
            road[i].mid += road[i].twin, road[i].twin = -road[i].twin;
        for (int i = first_thing[fork_at]; i < nthings; i++)
            things[i].other ^= 1;
        for (int i = 0; i < ncars; i++)
            if (!cars[i].kind)
                cars[i].other ^= 1;
    }
    G1.was = now_hour, G1.lock_pos = me.pos, far_low = 1;
    G1.place = after[G1.place][right], G1.road[++G1.leg] = (uint8_t)G1.place;
    next_leg();
    play_sound(SO_PICK);
}

/* The best there has been, drawn as a shape in the air */
static void spectre(const struct view *v)
{
    const struct ghost *g = &ghosts[0];
    int i = G1.took / GHOST_EVERY, f = G1.took % GHOST_EVERY;
    if (G1.mode != CLOCK_ || G1.demo || i + 1 >= g->n || G1.go > 10 || G1.ended)
        return;
    int32_t pos = g->at[i].pos + (g->at[i + 1].pos - g->at[i].pos) * f / GHOST_EVERY;
    int z = pos - me.pos + CARZ, n = z / SEG, x = g->at[i].x + (g->at[i + 1].x - g->at[i].x) * f / GHOST_EVERY;
    if (z < NEARZ || n >= AHEAD - 1)
        return;
    const struct proj *a = &proj[MAX(0, n - NEARZ / SEG)];
    if (a->z <= 0)
        return;
    int w = pic_of(P_YOU0).wide * FOCAL / a->z, px = (a->x + (int)((int64_t)a->hw * x / HALF)) >> 4, py = (a->y + 15) >> 4, h = w * 64 / 110;
    for (int y = MAX(0, py - h); y < MIN(py, MIN(a->clip, SH)); y++)
        for (int xx = MAX(0, px - w / 2); xx < MIN(SW, px + w / 2); xx++)
            if ((y + xx + me.tick / 4) & 1 && (y - py + h > h / 3 || ABS(xx - px) < w / 4))
                scr[y][xx] = added(scr[y][xx], 0x60c0ff, 90);
    (void)v;
}
static void set_off(int mode, int place, bool demo)
{
    memset(&me, 0, sizeof me), memset(&wd, 0, sizeof wd), memset(puffs, 0, sizeof puffs);
    dice = 1984 + (uint32_t)place * 77;
    clean_road(places[place].left, places[place].right);
    G1.mode = mode, G1.place = place, G1.leg = 0, G1.road[0] = (uint8_t)place, G1.demo = demo;
    G1.place_end = lay_place(place, true, mode == CLOCK_, mode == CLOCK_);
    G1.place_at = 0, G1.goal = mode == CLOCK_ ? segs - 340 : 0, fork_at = mode == CLOCK_ ? 1 << 30 : G1.place_end;
    settle();
    others(70, 1500, places[place].cars);
    cars[0] = (struct car){ mode == CLOCK_ ? 0 : 200 * SEG, 0, (int16_t)(mode == CLOCK_ || demo ? -1 : P_RIVAL0), 300, 1, 1, 0, 0 };
    if (mode == CLOCK_)
        ncars = 0;
    now_far = places[place].far, far_low = 0, also_on = spectre;
    me.y = road_y(CARZ), me.lean = me.y + EYE, me.hor = 116 * 16, me.gear = 1;
    G1.clock = leg_seconds(0) * 60, G1.took = 0, G1.name_t = 260, G1.say_t = 0, G1.added = 0, G1.go = demo ? 0 : 210, G1.paused = false;
    G1.was = *places[place].from, G1.lock_pos = -10000000, G1.next_warden = 0, G1.ended = 0, G1.legs_time = 0, G1.track_t = 300, G1.ghost_n = 0;
    now_hour = *places[place].from;
    if (mode == CLOCK_ && !ghost_load(place))
        ghosts[0].n = 0;
    ghosts[1].n = 0;
    prefs.seen |= (uint16_t)(demo ? 0 : 1 << place);
}
static void hours(void)                         /* the light goes from hour to hour as the road does */
{
    const struct place *p = &places[G1.place];
    int here = me.pos / SEG, n = MAX(1, segs - AHEAD - G1.place_at), t = MIN(256, MAX(0, (here - G1.place_at) * 256 / n));
    struct hour to = between(p->from, p->to, t);
    int k = (int)MIN(256, (me.pos - G1.lock_pos) / SEG * 256 / 900);
    now_hour = k < 256 ? between(&G1.was, &to, MAX(0, k)) : to;
    if (far_low) {                              /* one lot of hills goes down, another comes up */
        if (now_far != p->far) {
            far_low += G1.tick % 3 == 0;
            if (far_low > 70)
                now_far = p->far;
        } else if (G1.tick % 3 == 0)
            far_low--;
    }
}

/* ---- the Wardens ---- */
static void warden(void)
{
    int32_t car_z = me.pos + CARZ - NEARZ + 200;
    int here = car_z / SEG, into = here - G1.place_at;
    if (!wd.on) {
        if (G1.mode == RUN_ && G1.leg > 0 && !G1.ended && G1.next_warden == G1.leg && into > 700 && here < G1.place_end - 900)
            memset(&wd, 0, sizeof wd), wd.on = 1, wd.z = -1100, wd.up = 2600, wd.x = (me.x >> 8) / 2, wd.t = 0, shout("WARDEN!", 3), edwin("!Look natural."), play_sound(SO_SIREN);
        return;
    }
    wd.t++;
    if (!wd.lost) {
        int lag = MIN(24 + G1.leg * 5, 46), to = (me.x >> 8) + cv_sin(wd.t) * 700 / 4096;
        wd.z = ease_to(wd.z, 2300, 26), wd.up = ease_to(wd.up, 1150 + cv_sin(wd.t * 2) * 90 / 4096, 14);
        wd.x = ease_to(wd.x, MAX(-HALF, MIN(HALF, to)), lag);
        bool seen = wd.z > 1200 && ABS(wd.x - (me.x >> 8)) < 560 && !me.spin;
        wd.heat = MAX(0, MIN(256, wd.heat + (seen ? me.drifting ? -2 : 2 : -2)));
        if (wd.t % 60 == 0)
            play_sound(SO_SIREN);
        if (me.drifting && wd.z > 1200 && ++wd.sway > 75 - G1.leg * 3 + 10)
            wd.lost = 1;
        if (me.boosting > 30 && wd.z > 1200)
            wd.lost = 1;
        if (wd.lost) {
            scored("Shaken off!", 1500, 150), edwin("!Ha. Parking inspectors."), play_sound(SO_FREE), prefs.wardens += !G1.demo;
        } else if (wd.heat >= 256) {
            wd.lost = 2, G1.clock = MAX(60, G1.clock - 300), me.v = me.v * 2 / 5, me.combo = 0, me.shake = 10, me.flash = 6;
            shout("Fined! 5 seconds", 3), edwin("!I was never here."), play_sound(SO_FINE), rumble(200, 20);
        } else if (wd.t > 1000)
            wd.lost = 1, edwin("They have gone for their tea.");
    } else {
        wd.z += wd.lost == 2 ? 200 : 60, wd.up += 60, wd.heat = MAX(0, wd.heat - 6);
        if (wd.up > 9000)
            wd.on = 0, G1.next_warden = G1.leg + 1;
    }
}

/* ---- a picture's worth of driving ---- */
static uint32_t feet(void)                      /* a careful driver, for the front page */
{
    int z = me.pos + CARZ - NEARZ + 200, s = z / SEG, bend = road[MIN(s + 8, segs - 1)].bend, lane = MAX(-700, MIN(700, bend * 22));
    uint32_t k = K_GO;
    for (int i = 0; i < ncars; i++) {
        int d = cars[i].pos - z;
        if (cars[i].pic >= 0 && d > 0 && d < 9000 && ABS(cars[i].x - lane) < 800)
            lane = cars[i].x > 0 ? cars[i].x - 1000 : cars[i].x + 1000;
    }
    if (wd.on && !wd.lost)
        lane = wd.x > 0 ? -900 : 900;
    if (s >= fork_at - 60)
        lane = G1.leg & 1 ? twin_at(z) + 500 : -500;
    int off = lane - (me.x >> 8) + road[MIN(s + 3, segs - 1)].bend * 14;
    k |= off > 130 ? K_RIGHT : off < -130 ? K_LEFT : 0;
    if (ABS(bend) > 34 && me.v > TOP * 7 / 8 && !me.drifting)
        k |= K_BRAKE;
    if (me.boost > 700 && ABS(bend) < 8)
        k |= K_BOOST;
    return k;
}
static void finish(int how);
static void run_step(uint32_t keys, int steer)
{
    int32_t was = me.pos;
    if (G1.go) {                                /* ready, steady */
        if (G1.go == 190 || G1.go == 130 || G1.go == 70)
            play_sound(SO_TICK);
        if (--G1.go == 10)
            play_sound(SO_CHECK), edwin("Seat belt. I have one life left.");
        if (G1.go > 10) {
            me.revs = ease_to(me.revs, keys & K_GO ? 200 : 60, 6), me.tick++;
            return;
        }
    }
    if (G1.ended)
        keys = (feet() & (K_LEFT | K_RIGHT)) | (G1.ended == 1 && me.v < TOP / 2 ? K_GO : 0), steer = keys & K_LEFT ? -256 : keys & K_RIGHT ? 256 : 0;
    drive(keys, steer);
    G1.tick++;
    int32_t car_z = me.pos + CARZ - NEARZ + 200;
    int here = car_z / SEG;
    me.score += (me.pos - was) / 40;
    warden();
    hours();
    if (here >= fork_at + CHOOSE)
        chosen();
    if (G1.leg && G1.passed_check != G1.leg && here >= G1.place_at + 58) {
        G1.passed_check = G1.leg;
        bool ahead = cars[0].pic >= 0 && cars[0].pos < car_z;
        G1.clock += (leg_seconds(G1.leg) + (ahead ? 3 : 0)) * 60, G1.added = 150, G1.name_t = 260, me.score += 5000, me.boost = MIN(1000, me.boost + 250);
        shout(ahead ? "Checkpoint, ahead of Morag!" : "Checkpoint!", 1), play_sound(SO_CHECK), rumble(90, 10);
        prefs.morags += ahead && !G1.demo;
        prefs.seen |= (uint16_t)(G1.demo ? 0 : 1 << G1.place);
        G1.next_warden = G1.leg, wd.on = 0;
        for (int i = 1; i < ncars; i++)         /* fewer roads, fuller ones */
            cars[i].other = 0;
    }
    if (!G1.ended && !G1.demo) {
        G1.took++;
        if (G1.mode == RUN_) {
            if (!--G1.clock)
                finish(2);
            else if (G1.clock <= 600 && G1.clock % 60 == 0)
                play_sound(SO_TICK);
            if (G1.clock == 600)
                edwin("!Ten seconds. My dinner is at stake.");
        } else if (G1.took % GHOST_EVERY == 0 && ghosts[1].n < GHOST)
            ghosts[1].at[ghosts[1].n].pos = me.pos, ghosts[1].at[ghosts[1].n].x = (int16_t)(me.x >> 8), ghosts[1].at[ghosts[1].n++].yaw = (int16_t)me.yaw;
    }
    if (G1.goal && here >= G1.goal && !G1.ended)
        finish(1);
    if (G1.ended && (++G1.over_t > 200 || me.pos / SEG > segs - AHEAD + 20)) {
        G1.screen = G1.mode == CLOCK_ ? S_BOARD : G1.ended == 1 ? S_HOME : S_OVER, G1.age = 0, G1.pick = 0;
        play_music(G1.mode == CLOCK_ ? 5 : G1.ended == 1 ? 6 : 7);
    }
    /* Edwin has views */
    static const char *const said[] = { "Crisps?", "You missed a tin.", "My ears are cold.", "Left. No. Other left.", "I could drive this.", "Was that a fish van?", "Are we nearly there?", "Faster. Something smells of chips.", "This is a very good road.", "I have seen better parking." };
    if (!G1.say_t && !G1.ended && G1.tick % 900 == 500)
        edwin(said[roll((int)ARRAY_SIZE(said))]);
    if (me.air == 20)
        edwin("Wheeeee.");
    G1.say_t = MAX(0, G1.say_t - 1), G1.name_t = MAX(0, G1.name_t - 1), G1.added = MAX(0, G1.added - 1), G1.track_t = MAX(0, G1.track_t - 1);
    if (me.spin == 53)
        rumble(255, 24);
    if (me.shake > 8)
        rumble(140, 6);
}
static void finish(int how)
{
    G1.ended = how, G1.over_t = 0, G1.row = -1;
    if (G1.mode == CLOCK_) {
        shout("Home!", 1);
        if (!prefs.quickest[G1.place] || G1.took < prefs.quickest[G1.place])
            prefs.quickest[G1.place] = G1.took, G1.row = 0, ghosts[1].time = G1.took, ghost_keep(G1.place);
        keep();
        return;
    }
    if (how == 1) {
        me.score += G1.clock / 60 * 1000 + 20000, prefs.homes |= (uint16_t)(1 << G1.place);
        shout("Home for tea!", 2), play_sound(SO_CHECK), edwin("!I will need feeding. Twice.");
    } else
        shout("Your tea's out!", 3), play_sound(SO_FINE);
    prefs.tins += me.tins, prefs.runs++;
    for (int i = 0; i < BEST; i++)
        if (me.score > prefs.best[i]) {
            for (int k = BEST - 1; k > i; k--)
                prefs.best[k] = prefs.best[k - 1], prefs.ended[k] = prefs.ended[k - 1];
            prefs.best[i] = me.score, prefs.ended[i] = (int8_t)(how == 1 ? G1.place : -1), G1.row = i;
            break;
        }
    keep();
}

/* ---- what is written over it ---- */
enum { WHITE_ = 0xffffff, INK = 0x140c2c, GOLD_ = 0xffd24a, PINK_ = 0xff5c9a, SKY_ = 0x7fe0ff };
static int sayn(char *b, int v)                 /* 12,345 */
{
    char d[14];
    int n = 0, o = 0;
    do
        d[n++] = (char)('0' + v % 10), v /= 10;
    while (v);
    while (n)
        b[o++] = d[--n], o += n && n % 3 == 0 ? (b[o] = ',', 1) : 0;
    b[o] = 0;
    return o;
}
static void clock_words(char *b, int t) { SPRINT_N(b, 16, "%d'%02d\"%02d", t / 3600, t / 60 % 60, t % 60 * 100 / 60); }
static void panel(int x, int y, int w, int h, uint32_t c, int t)
{
    box(x + 2, y, w - 4, 1, c, t), box(x + 1, y + 1, w - 2, 1, c, t), box(x, y + 2, w, h - 4, c, t), box(x + 1, y + h - 2, w - 2, 1, c, t), box(x + 2, y + h - 1, w - 4, 1, c, t);
}
static void bubble(void)                        /* over his head */
{
    if (!G1.say_t || G1.ended)
        return;
    int w = words_wide(P_FONT, G1.say) + 12, x = SW / 2 + me.cam - 30 - w, y = MAX(40, me.gy - 92), up = G1.say_t > 140 ? G1.say_t - 140 : 0;
    x = MAX(4, x), y += up;
    panel(x - 1, y - 1, w + 2, 19, INK, 256), panel(x, y, w, 17, 0xfffaf0, 256);
    for (int k = 0; k < 6; k++)
        box(x + w - 14 + k, y + 16 + k, 7 - k, 1, 0xfffaf0, 256), box(x + w - 15 + k, y + 16 + k, 1, 1, INK, 256), box(x + w - 7, y + 16 + k, 1, 1, INK, 256);
    words(P_FONT, x + 6, y + 2, G1.say, INK, 0xfffaf0);
}
static void arc(int cx, int cy, int r, int a0, int a1, int thick, uint32_t c)
{
    for (int a = a0 * 4; a <= a1 * 4; a++)
        for (int k = 0; k < thick; k++) {
            int b = a / 4, f = a & 3, co = (cv_cos(b) * (4 - f) + cv_cos(b + 1) * f) / 4, si = (cv_sin(b) * (4 - f) + cv_sin(b + 1) * f) / 4, x = cx + co * (r - k) / 4096, y = cy + si * (r - k) / 4096;
            if (x >= 0 && x < SW && y >= 0 && y < SH)
                scr[y][x] = c;
        }
}
static void map_of(int x, int y, int step)      /* the tree of roads, and the way one has come */
{
    static const uint8_t col[PLACES] = { 0, 1, 1, 2, 2, 2, 3, 3, 3, 4, 4, 4 };
    static const int8_t rowy[PLACES] = { 0, -1, 1, -2, 0, 2, -2, 0, 2, -2, 0, 2 };
    panel(x - 8, y - step / 2 - 8, step * 4 + 18, step + 18, INK, 110);
#define MX(i) (x + col[i] * step)
#define MY(i) (y + rowy[i] * step / 4)
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < 9; i++)
            for (int k = 0; k < 2; k++) {
                int j = after[i][k], n = step;
                bool on = false;
                for (int l = 0; l < G1.leg && l < LEGS - 1; l++)
                    on |= G1.road[l] == i && G1.road[l + 1] == j;
                if (on != (pass == 1))
                    continue;
                for (int q = 0; q <= n; q++)
                    box(MX(i) + q, MY(i) + (MY(j) - MY(i)) * q / n, 1, 1 + on, on ? GOLD_ : 0xc8c8e0, on ? 256 : 170);
            }
    for (int i = 0; i < PLACES; i++) {
        bool been = false, now = G1.road[G1.leg] == i;
        for (int l = 0; l <= G1.leg; l++)
            been |= G1.road[l] == i;
        box(MX(i) - 1, MY(i) - 1, 4, 4, INK, 200), box(MX(i), MY(i), 2, 2, now ? (G1.tick >> 4 & 1 ? WHITE_ : PINK_) : been ? GOLD_ : 0xc8c8e0, 256);
    }
#undef MX
#undef MY
}
static void hud(void)
{
    char b[40];
    int mph = (int)((int64_t)me.v * 128 / TOP), cx = SW - 46, cy = SH - 40;
    if (G1.mode == RUN_) {
        bool low = G1.clock < 600 && !G1.ended;
        words_mid(P_FONT, SW / 2, 6, "TEA IN", 0xfff0c8, INK);
        SPRINT(b, "%d", (int)MAX(0, (G1.clock + 59) / 60));
        words_mid(P_BIG, SW / 2, 16, b, low && G1.tick >> 3 & 1 ? 0xff4040 : GOLD_, INK);
        if (G1.added)
            words(P_FONT, SW / 2 + 24, 24, "More time!", SKY_, INK);
        words(P_FONT, 10, 6, "SCORE", 0xfff0c8, INK);
        sayn(b, me.score);
        words(P_BIG, 10, 16, b, WHITE_, INK);
        map_of(SW - 92, 24, 18);
    } else {
        clock_words(b, G1.took);
        words_mid(P_BIG, SW / 2, 8, b, GOLD_, INK);
        if (prefs.quickest[G1.place])
            clock_words(b, prefs.quickest[G1.place]), words(P_FONT, 10, 6, "BEST", 0xfff0c8, INK), words(P_FONT, 10, 18, b, WHITE_, INK);
    }
    /* the dial */
    for (int y = -30; y <= 30; y++)
        for (int x = -30; x <= 30; x++)
            if (x * x + y * y <= 900 && cy + y < SH)
                scr[cy + y][cx + x] = mixed(scr[cy + y][cx + x], INK, 150);
    arc(cx, cy, 30, 96, 288, 1, 0xd8d8ec), arc(cx, cy, 28, 96, 96 + me.revs * 192 / 256, 3, me.revs > 226 ? 0xff4848 : SKY_);
    SPRINT(b, "%d", mph);
    words_mid(P_BIG, cx, cy - 14, b, WHITE_, INK);
    words_mid(P_FONT, cx, cy + 9, "MPH", 0xc8c8e0, INK);
    SPRINT(b, "%d", me.gear);
    words(P_FONT, cx - 44, cy + 14, b, GOLD_, INK);
    /* overdrive: four to a full one */
    for (int k = 0; k < 4; k++) {
        int x = 10 + k * 27, full = MAX(0, MIN(250, me.boost - k * 250)) * 24 / 250;
        box(x - 1, SH - 15, 26, 8, INK, 200), box(x, SH - 14, 24, 6, 0x40406a, 200), box(x, SH - 14, full, 6, full == 24 ? (me.tick >> 3 & 3) == k ? 0xfff2b0 : 0xff9a30 : 0xb06a30, 256);
    }
    words(P_FONT, 10, SH - 30, "OVERDRIVE", me.boost >= 250 ? 0xffc060 : 0x9c98b8, INK);
    if (me.combo > 1) {
        SPRINT(b, "x%d", me.combo);
        words(P_BIG, 126, SH - 30, b, PINK_, INK), box(128, SH - 8, me.combo_t * 24 / 200, 2, PINK_, 256);
    }
    if (me.shout_t) {
        static const uint32_t c[4] = { WHITE_, SKY_, GOLD_, 0xff6060 };
        int big = words_wide(P_BIG, me.shout) < 460 ? P_BIG : P_FONT, jump = me.shout_t > 66 ? me.shout_t - 66 : 0;
        words_mid(big, SW / 2, 66 - jump, me.shout, c[me.shout_c & 3], INK);
    }
    bubble();
    int32_t car_z = me.pos + CARZ - NEARZ + 200;
    if (fork_at < 1 << 29 && car_z / SEG > fork_at - 330 && !G1.ended) {  /* which way? */
        const char *l = places[after[G1.place][0]].name, *r = places[after[G1.place][1]].name;
        bool over = (me.x >> 8) * 2 > twin_at(car_z), lit = me.tick >> 3 & 1;
        int wl = words_wide(P_FONT, l) + 30, wr = words_wide(P_FONT, r) + 30;
        panel(SW / 2 - 14 - wl, 90, wl, 18, over ? 0x0c5a3c : 0x0f8c58, 235), panel(SW / 2 + 14, 90, wr, 18, over ? 0x0f8c58 : 0x0c5a3c, 235);
        words(P_FONT, SW / 2 - 14 - wl + 20, 92, l, WHITE_, 0x0a3a28), words(P_FONT, SW / 2 + 24, 92, r, WHITE_, 0x0a3a28);
        for (int k = 0; k < 5; k++) {
            uint32_t a = !over && lit ? GOLD_ : WHITE_, c = over && lit ? GOLD_ : WHITE_;
            box(SW / 2 - 14 - wl + 7 + k, 98 - k, 1, 1 + 2 * k, a, 256), box(SW / 2 + 14 + wr - 8 - k, 98 - k, 1, 1 + 2 * k, c, 256);
        }
    } else if (G1.name_t && !me.shout_t && !G1.go) {
        int in = G1.name_t > 236 ? (G1.name_t - 236) * 14 : G1.name_t < 20 ? (20 - G1.name_t) * -20 : 0;
        words_mid(P_BIG, SW / 2 + in, 58, places[G1.place].name, WHITE_, INK), words_mid(P_FONT, SW / 2 - in, 84, places[G1.place].sub, 0xffe8b0, INK);
    }
    if (wd.on && !wd.lost) {
        words_mid(P_FONT, SW / 2, 44, "IN THE LIGHT", wd.heat > 150 && me.tick >> 2 & 1 ? 0xff5050 : WHITE_, INK);
        box(SW / 2 - 41, 57, 82, 6, INK, 220), box(SW / 2 - 40, 58, wd.heat * 80 / 256, 4, mixed(SKY_, 0xff3030, wd.heat), 256);
    }
    if (G1.track_t && !G1.demo) {
        const char *t = tunes[G1.tune];
        int w = words_wide(P_FONT, t) + 20, x = SW - MIN(w + 8, MIN(G1.track_t, 300 - G1.track_t) * 8);
        panel(x, SH - 96, w + 20, 17, INK, 170), words(P_FONT, x + 16, SH - 94, t, 0xffe8b0, INK);
        box(x + 7, SH - 91, 1, 7, GOLD_, 256), box(x + 4, SH - 85, 4, 2, GOLD_, 256), box(x + 8, SH - 91, 3, 2, GOLD_, 256);
    }
    if (G1.go > 10)
        SPRINT(b, "%d", (G1.go - 11) / 60 + 1), words_mid(P_BIG, SW / 2, 104, G1.go > 190 ? "Ready?" : b, GOLD_, INK);
    else if (G1.go)
        words_mid(P_BIG, SW / 2, 104, "GO!", 0x80ff90, INK);
}
