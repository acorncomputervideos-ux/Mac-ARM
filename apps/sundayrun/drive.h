#pragma once
/*
 * The Sunday Run: driving it, and drawing it (original code). Sixty times a
 * second: the keys, the car, the others, then the whole picture from the far
 * hills to the bonnet.
 */
enum { TOP = 400 << 8, BOOST_TOP = 500 << 8, MOST_CAR = 40, MOST_PUFF = 90, MOST_RAIN = 110 };
enum { K_LEFT = 1, K_RIGHT = 2, K_GO = 4, K_BRAKE = 8, K_BOOST = 16 };
struct puff { int16_t x, y, vx, vy, r, left, most, kind; };     /* on the picture, in 16ths */
static struct car cars[MOST_CAR];
static int ncars;
static struct puff puffs[MOST_PUFF];
static struct {
    int32_t pos, v, x, y, vy;           /* v in 256ths of a unit a picture; x in 256ths of a unit; y height */
    int wheel, slide, yaw, air, shake, squash, spin;
    int boost, boosting, combo, combo_t, gear, revs, drift_got, slip, best_combo, tins, passed, spins;
    bool drifting, rough, braking;
    int32_t score;
    int tick, flash, bg, cam, lean, hor, gy;    /* gy: where the road is under it, on the picture */
    char shout[40];
    int shout_t, shout_c;
} me;
static struct hour now_hour;
static int now_far, far_low;            /* the hills far off, and how much of them is still below the edge */
static int fork_at = 1 << 30;           /* where the road parts, in pieces */
enum { FORK = 460, CHOOSE = 155, PART = 7000 };
enum { SO_DRIFT = 1, SO_BOOST, SO_CLOSE, SO_BUMP, SO_SPIN, SO_TIN, SO_CHECK, SO_LAND, SO_SIREN, SO_FREE, SO_FINE, SO_TICK, SO_MOVE, SO_PICK, SO_MIAOW, SO_COMBO, SO_LAST };
static void play_sound(int which);
static void edwin(const char *s);

static void shout(const char *s, int colour)
{
    int n = 0;
    for (; s[n] && n < 38; n++)
        me.shout[n] = s[n];
    me.shout[n] = 0, me.shout_t = 74, me.shout_c = colour;
}
static void scored(const char *what, int points, int boost)
{
    char b[40];
    me.combo = MIN(me.combo + 1, 9), me.combo_t = 200;
    me.score += points * me.combo, me.boost = MIN(me.boost + boost, 1000);
    SPRINT(b, "%s  +%d", what, points * me.combo);
    shout(b, me.combo > 3 ? 2 : me.combo > 1);
}
static void smoke(int x, int y, int vx, int vy, int r, int life, int kind)
{
    static int next;
    puffs[next] = (struct puff){ (int16_t)(x * 16), (int16_t)(y * 16), (int16_t)vx, (int16_t)vy, (int16_t)(r * 16), (int16_t)life, (int16_t)life, (int16_t)kind };
    next = (next + 1) % MOST_PUFF;
}
static void smoke_drifts(void)
{
    for (int i = 0; i < MOST_PUFF; i++) {
        struct puff *p = &puffs[i];
        if (p->left <= 0)
            continue;
        p->left--, p->x += p->vx, p->y += p->vy, p->vx -= p->vx / 10;
        if (p->kind == 3)
            p->vy += 6;
        else if (p->kind != 2)
            p->r += 9;
        else
            p->vy += 3;
    }
}
static int road_y(int32_t z)                    /* how high the road is, `z` along it */
{
    int s = z / SEG, f = z % SEG, a = road[s % segs].y, b = road[(s + 1) % segs].y;
    return a + (b - a) * f / SEG;
}
static int ease_to(int v, int to, int step) { return v < to ? MIN(v + step, to) : MAX(v - step, to); }

static int mid_at(int32_t z) { int s = z / SEG % segs, f = z % SEG, a = road[s].mid; return a + (road[(s + 1) % segs].mid - a) * f / SEG; }
static int twin_at(int32_t z) { int s = z / SEG % segs, f = z % SEG, a = road[s].twin; return a + (road[(s + 1) % segs].twin - a) * f / SEG; }

static void drive(uint32_t keys, int steer)             /* steer: how far over, of 256 */
{
    int turn = steer > 40 ? 1 : steer < -40 ? -1 : 0, fast = (int)((int64_t)me.v * 256 / TOP);
    int32_t car_z = me.pos + CARZ - NEARZ + 200;
    const struct seg *s = &road[car_z / SEG % segs];
    me.tick++;
    smoke_drifts();
    if (me.spin) {                              /* round and round, and no harm done */
        me.spin--, me.v -= me.v / 24, turn = 0, steer = 0, keys = 0, me.drifting = false;
    }
    /* the engine, and what holds it back */
    me.boosting = me.boosting > 0 ? me.boosting - 1 : 0;
    if ((keys & K_BOOST) && me.boost >= 250 && !me.boosting && !me.air)
        me.boosting = 80, me.boost -= 250, me.shake = 10, me.flash = 3, shout("Overdrive!", 2), play_sound(SO_BOOST);
    int top = me.boosting ? BOOST_TOP : TOP + me.slip * 120;
    if (keys & K_GO && !me.air)
        me.v += me.v < top ? me.boosting ? 760 : (TOP + (TOP >> 2) - MIN(me.v, TOP)) / 190 : 0;
    else if (!me.air)
        me.v -= 180 + me.v / 400;
    if (me.v > top)
        me.v -= (me.v - top) / 24 + 40;
    me.braking = keys & K_BRAKE;
    if (keys & K_BRAKE && !me.drifting && !me.air)
        me.v -= 720;
    /* a dab of brake in a bend, and the back comes round */
    if (!me.drifting && !me.air && turn && keys & K_BRAKE && fast > 130)
        me.drifting = true, me.slide = turn * 90, me.drift_got = 0, play_sound(SO_DRIFT);
    me.wheel = ease_to(me.wheel, steer, me.air ? 6 : turn && (turn > 0) == (me.wheel > 0) ? 17 : 30);
    int grip = MIN(256, fast * 2), push = me.wheel * 15 * grip / 256;       /* in 256ths of a unit */
    if (me.drifting) {
        int side = me.slide > 0 ? 1 : -1;
        me.slide = ease_to(me.slide, side * (turn == side ? 256 : turn ? 60 : 130), turn == side ? 9 : 7);
        push = me.slide * 13 + me.wheel * 7;
        me.v -= me.v > TOP * 8 / 10 ? 90 : 0;
        me.drift_got += 1 + MIN(fast, 256) / 90;
        if (!me.air && me.tick % 2 == 0)
            for (int k = -1; k <= 1; k += 2)
                smoke(SW / 2 + me.cam + k * 58 - side * 16, 250, -side * 22 + k * 8, -6 - roll(8), 5 + roll(4), 20 + roll(10), s->left == G_SNOW);
        if (fast < 100 || (turn != side && ABS(me.slide) < 70) || (!turn && ABS(me.slide) <= 130 && me.drift_got > 20)) {
            me.drifting = false;
            if (me.drift_got > 50)
                scored(me.drift_got > 260 ? "What a slide!" : me.drift_got > 130 ? "Lovely drift" : "Drift", me.drift_got * 2, me.drift_got * 2 / 3);
        }
    } else
        me.slide = ease_to(me.slide, 0, 16);
    if (me.air)
        push /= 4;
    int pull = (int)((int64_t)s->bend * (me.v >> 8) * (me.v >> 8) * (me.drifting ? 7 : 11) / 4096 / 8);
    me.x += push * 10 - (me.air ? 0 : pull * 4);
    /* off the road, where it is slower and bumpier */
    int other = twin_at(car_z), out = other ? MIN(ABS(me.x >> 8), ABS((me.x >> 8) - other)) : ABS(me.x >> 8);
    me.rough = out > HALF - 120 && !me.air;
    if (me.rough) {
        int slow = 165 << 8;
        if (me.v > slow)
            me.v -= (me.v - slow) / 40 + 200;
        if (me.v > 30 << 8 && me.tick % 3 == 0)
            smoke(SW / 2 + me.cam + roll(120) - 60, 254, roll(40) - 20, -14 - roll(20), 3 + roll(5), 18, 2), me.shake = MAX(me.shake, 3);
    }
    int edge = (road[car_z / SEG % segs].left == G_SEA && me.x < 0) || (road[car_z / SEG % segs].right == G_SEA && me.x > 0) ? HALF * 5 / 4 : HALF * 4;
    if (ABS(me.x >> 8) > edge && !other)
        me.x = (me.x > 0 ? edge : -edge) * 256, me.v -= me.v / 30;
    me.v = MAX(0, MIN(me.v, BOOST_TOP));
    me.pos += me.v >> 8;
    if (car_z / SEG >= fork_at) { /* where the road parts, one goes with the nearer */
        int t = twin_at(car_z);
        if ((me.x >> 8) * 2 > t)
            me.x += (twin_at(car_z + (me.v >> 8)) - t) * 256;
    }
    /* up hill, down dale, and off the top of one if fast enough */
    int was = me.y, floor = road_y(car_z + (me.v >> 8));
    if (me.air) {
        me.vy -= 620, me.y += me.vy >> 8, me.air++;
        if (me.y <= floor) {
            int hard = me.air;
            me.y = floor, me.air = 0, me.squash = MIN(12, hard / 3), me.shake = MIN(12, hard / 4 + 2), play_sound(SO_LAND);
            for (int k = 0; k < 8; k++)
                smoke(SW / 2 + me.cam + roll(140) - 70, 254, (roll(2) ? 1 : -1) * roll(40), -roll(16), 4 + roll(5), 16 + roll(10), 0);
            if (hard > 22)
                scored(hard > 48 ? "Flying!" : "Airborne", hard * 12, hard * 2);
        }
    } else {
        int rise = (floor - was) * 256;
        if (rise < me.vy - 1500 && me.v > TOP / 2)
            me.air = 1, me.vy = MIN(me.vy, 15500), me.y += me.vy >> 8;
        else
            me.y = floor, me.vy = rise;
    }
    me.squash = me.squash > 0 ? me.squash - 1 : 0, me.shake = me.shake > 0 ? me.shake - 1 : 0;
    /* the others, minding their own business; and going close behind or close by */
    int slip = 0;
    for (int i = 0; i < ncars; i++) {
        struct car *c = &cars[i];
        c->pos += c->v;
        if (c->pic < 0)
            continue;
        int want = c->lane == 0 ? -HALF * 2 / 3 : c->lane == 1 ? 0 : HALF * 2 / 3, d = c->pos - car_z, dx = (me.x >> 8) - c->x - (c->other ? other : 0);
        c->x = (int16_t)ease_to(c->x, want, 5);
        if (c->kind == 1) {                     /* she is always about, a little ahead or a little behind */
            int to = d > 60000 ? 300 : d > 20000 ? 350 : d > 0 ? 372 : d > -5000 ? 384 : 420;
            c->v = (int16_t)ease_to(c->v, me.v > TOP / 3 || d < 0 ? to : 220, 1);
            if (me.tick % 130 == 0)
                c->lane = (uint8_t)roll(3);
            if (d < 0 && d > -900 && !c->near)
                c->near = 1, me.passed++, scored("Past Morag!", 1000, 120), edwin("Wave at her. Slowly."), play_sound(SO_CLOSE);
            if (d > 4000)
                c->near = 0;
        } else if (d < -3000)
            c->pos += 700 * SEG / 4 * (3 + roll(3)), c->lane = (uint8_t)roll(3), c->near = 0;
        if (me.spin || me.air > 8)
            continue;
        if (d > 0 && d < 420 && ABS(dx) < 640 && (me.v >> 8) > c->v) {
            me.v = c->v * 200, me.shake = 12, c->v += 40, me.combo = 0, me.drifting = false, c->near = 1;
            for (int k = 0; k < 10; k++)
                smoke(SW / 2 + me.cam + roll(60) - 30, 200 + roll(30), roll(120) - 60, -roll(70), 2, 14, 3);
            play_sound(SO_BUMP);
        } else if (d < 0 && d > -900 && !c->near) {
            c->near = 1, me.passed++;
            if (ABS(dx) < 1000 && fast > 170)
                scored(ABS(dx) < 760 ? "By a whisker!" : "Close one", ABS(dx) < 760 ? 300 : 120, ABS(dx) < 760 ? 90 : 45), play_sound(SO_CLOSE);
        } else if (d > 420 && d < 5200 && ABS(dx) < 520 && fast > 150)
            slip = 256;
        if (c->v > 190 && !c->kind)
            c->v--;
    }
    if (slip && me.slip > 100 && me.tick % 2)
        me.boost = MIN(1000, me.boost + 1);
    me.slip = ease_to(me.slip, slip, slip ? 4 : 2);
    me.best_combo = MAX(me.best_combo, me.combo);
    if (me.combo_t && !--me.combo_t)
        me.combo = 0;
    if (me.shout_t)
        me.shout_t--;
    if (me.flash)
        me.flash--;
    /* what stands still */
    if (!me.spin)
        for (int q = car_z / SEG, i = first_thing[q % segs]; i < first_thing[MIN(q % segs + 3, segs)]; i++) {
            struct thing *t = &things[i];
            if (t->pic < 0 || (t->pic != P_TIN && (out < HALF - 200 || me.air || me.v < 60 << 8)))
                continue;
            int tx = t->x * HALF / 256 + (t->other ? other : 0), half = pic_of(t->pic).wide / 4 + 260;
            if (t->pic == P_TIN) {
                if (ABS(tx - (me.x >> 8)) < 620 && me.air < 14)
                    t->pic = -1, me.tins++, me.boost = MIN(1000, me.boost + 50), me.score += 100 * MAX(1, me.combo), me.combo_t = MAX(me.combo_t, me.combo ? 90 : 0), play_sound(SO_TIN);
                continue;
            }
            if (t->solid && ABS(tx - (me.x >> 8)) < half) {
                me.spin = 54, me.v = me.v * 2 / 5, me.shake = 16, me.combo = 0, me.x -= (tx > 0 ? 1 : -1) * 260 * 256;
                shout("Oof!", 0), play_sound(SO_SPIN), me.spins++, edwin(roll(2) ? "I am telling your gran." : "That was a hedge, that.");
                break;
            }
        }
    /* gears: five, and it changes them itself */
    static const int16_t up[6] = { 0, 66, 118, 172, 226, 999 };
    int kind = MIN(5, me.gear ? me.gear : 1);
    if (fast > up[kind] && kind < 5)
        kind++;
    if (kind > 1 && fast < up[kind - 1] - 22)
        kind--;
    me.gear = kind;
    int lo = kind > 1 ? up[kind - 1] - 40 : 0, hi = kind < 5 ? up[kind] : 270;
    me.revs = ease_to(me.revs, MIN(256, 60 + (fast - lo) * 190 / MAX(1, hi - lo)), 10);
    me.yaw = ease_to(me.yaw, me.wheel * 3 / 4 + me.slide * 5 / 4, 26);
    me.bg += s->bend * (me.v >> 8) / 62;
    me.cam = ease_to(me.cam, me.wheel / 22 + me.slide / 9, 1);
}

/* ---- the picture ---- */
static struct tint lit_at(const struct view *v, int z, int x, int lamp)
{
    const struct hour *h = &v->h;
    struct tint t = { h->light, h->haze, haze_at(h, z) };
    if (h->dark > 20) {
        if (v->beams) {
            int b = beam_at(x - v->rx, z) * 210 / 256;
            t.light = mixed(t.light, 0x908874, b * h->dark >> 8), t.much -= t.much * b / 512;
        }
        if (lamp)
            t.light = mixed(t.light, lamp > 1 ? 0x989898 : 0x706a70, h->dark), t.much = t.much * (lamp > 1 ? 1 : 2) / 3;
    }
    return t;
}
static const int16_t yaws[6] = { 0, 40, 86, 138, 196, 264 };
static void (*also_on)(const struct view *v);   /* who else is on this road, when it is against the clock */
static void my_car(const struct view *v, bool lights)
{
    int yaw = me.yaw, k = 0;
    if (me.spin) {
        static const int16_t w[8] = { 0, 130, 260, 130, 0, -130, -260, -130 };
        yaw = w[me.spin / 5 & 7];
    }
    while (k < 5 && ABS(yaw) > (yaws[k] + yaws[k + 1]) / 2)
        k++;
    bool left = yaw < 0;
    int first = k == 0 ? P_YOU0 : (left ? P_YOUL1 : P_YOU1) + (P_YOU2 - P_YOU1) * (k - 1);
    int bounce = (me.v >> 8) > 20 && !me.air ? (me.tick / 3 & 1) * (me.rough ? 3 : me.v > TOP * 3 / 4) : 0;
    int x = SW / 2 + me.cam, y = v->hor + (v->y - me.y) * FOCAL / CARZ - bounce + me.squash / 3, wide = pic_of(P_YOU0).wide * FOCAL / CARZ;
    int gy = v->hor + (v->y - road_y(v->pos + CARZ - NEARZ + 200)) * FOCAL / CARZ;
    me.gy = gy;
    int half = 74 - MIN(24, (gy - y) / 3);
    for (int r = -7; r <= 7; r++) {             /* its shadow stays on the road */
        int w = 0;
        while (w * w * 49 < half * half * (49 - r * r))
            w++;
        for (int q = -w; q <= w; q++)
            if (gy - 4 + r < SH && gy - 4 + r >= 0 && x + q >= 0 && x + q < SW)
                scr[gy - 4 + r][x + q] = mixed(scr[gy - 4 + r][x + q], 0x0a0814, 150);
    }
    struct tint t = { mixed(v->h.light, 0x808080, 70), v->h.haze, 0 };
    sprite(first + lights, x, y, wide + me.squash, false, SH, &t);
    if (v->h.dark > 60 || lights)
        for (int s = -1; s <= 1; s += 2) {
            int off = s * 57 - ABS(yaw) * s / 40 - yaw / 26;
            glow(x + off, y - 37, lights ? 20 : 11, lights ? 12 : 7, 0xff2418, lights ? 220 : 130, SH);
        }
    if (me.boosting)
        for (int s = -1; s <= 1; s += 2) {
            int l = 10 + roll(9);
            glow(x + s * 20 - yaw / 12, y - 9, 9, l, 0x50a0ff, 256, SH), glow(x + s * 20 - yaw / 12, y - 9, 5, l - 4, 0xffd890, 256, SH);
        }
}
static void draw_puffs(const struct view *v)
{
    for (int i = 0; i < MOST_PUFF; i++) {
        struct puff *p = &puffs[i];
        if (p->left <= 0)
            continue;
        int r = p->r / 16, cx = p->x / 16, cy = p->y / 16 + me.gy - 254, much = p->left * 130 / p->most;
        uint32_t c = times(p->kind == 2 ? 0x8a6a48 : p->kind == 1 ? 0xf4f8ff : 0xe4e0e6, mixed(v->h.light, 0x808080, 60));
        if (p->kind == 3) {
            box(cx, cy, 2, 2, p->left > 7 ? 0xfff2b0 : 0xff9a30, 256);
            continue;
        }
        for (int y = -r; y <= r; y++)
            for (int x = -r; x <= r; x++) {
                int d = x * x + y * y;
                if (d <= r * r && cy + y >= 0 && cy + y < SH && cx + x >= 0 && cx + x < SW && much * (r * r - d / 2) / (r * r + 1) > bayer[(cy + y) & 3][(cx + x) & 3] * 7)
                    scr[cy + y][cx + x] = mixed(scr[cy + y][cx + x], c, 120);
            }
    }
}
static void rain(const struct view *v)
{
    int n = v->h.rain * MOST_RAIN / 256;
    for (int i = 0; i < n; i++) {
        uint32_t r = hash2((uint32_t)i, 9);
        int sp = 9 + (int)(r & 7), x = (int)((r >> 8) % (SW + 120)) - ((v->tick * sp) % (SW + 120)) / 4, y = (int)(((r >> 4) + (uint32_t)(v->tick * sp)) % (SH + 30)) - 20, away = (x - SW / 2) / 40;
        if (x < 0)
            x += SW;
        for (int k = 0; k < 9 + (int)(r & 3); k++)
            if (y + k >= 0 && y + k < SH && x + away * k / 8 >= 0 && x + away * k / 8 < SW)
                scr[y + k][x + away * k / 8] = mixed(scr[y + k][x + away * k / 8], 0xc8dcf4, 64 + k * 4);
    }
}
static void speed_lines(int much)
{
    for (int i = 0; i < 26; i++) {
        uint32_t r = hash2((uint32_t)i, (uint32_t)me.tick / 2);
        int a = (int)(r & 255), from = 170 + (int)(r >> 8 & 63), len = 20 + (int)(r >> 14 & 31);
        for (int k = 0; k < len; k++) {
            int x = SW / 2 + cv_cos(a) * (from + k) / 4096, y = SH / 2 + cv_sin(a) * (from + k) * 9 / 16 / 4096;
            if (x >= 0 && x < SW && y >= 0 && y < SH - 20)
                scr[y][x] = mixed(scr[y][x], 0xffffff, much);
        }
    }
}

static void snow(const struct view *v)
{
    int n = -v->h.rain * MOST_RAIN / 256;
    for (int i = 0; i < n; i++) {               /* out of the middle, and past one */
        uint32_t r = hash2((uint32_t)i, 31);
        int t = (int)((r >> 20) + (uint32_t)v->tick * (1 + (uint32_t)(me.v >> 15))) % 128, d = 20 + t * t / 46, a = (int)(r & 255);
        int x = SW / 2 - me.wheel / 12 + cv_cos(a) * d / 4096 + cv_sin(v->tick + (int)(r >> 9 & 255)) / 900, y = 110 + cv_sin(a) * d * 3 / 4 / 4096 + t / 4, s = 1 + t / 56;
        box(x, y, s, s, 0xf4f8ff, 110 + t);
    }
}
static void l_tin(int x, int y, int w, int clip) { glow(x, y - w / 3, w, w * 2 / 3, 0xffe890, 70, clip); }

/* ---- the Wardens: they hang in the air, and shine a light on one ---- */
static struct { int on, z, x, up, heat, t, lost, sway; } wd;
static void warden_draw(const struct view *v)
{
    if (!wd.on)
        return;
    int32_t at = v->pos + CARZ - NEARZ + 200 + wd.z;
    int n = MAX(0, MIN(AHEAD - 1, at / SEG - v->pos / SEG)), z = MAX(600, CARZ + wd.z);
    const struct proj *p = &proj[n];
    int x = (p->x + (int)((int64_t)p->hw * wd.x / HALF)) >> 4, y = (p->y >> 4) - wd.up * FOCAL / z, w = pic_of(P_WARDEN0).wide * FOCAL / z, face = (wd.x - v->rx) * 256 / z;
    int road_ = (p->y >> 4), lit = wd.lost ? 0 : 110 + wd.heat / 3, from = w / 10;
    uint32_t c = mixed(0x80c8ff, 0xff3030, wd.heat);
    if (wd.z > 0 && lit)
        for (int yy = MAX(0, y - w / 8); yy < MIN(road_ + w / 12, SH); yy++) {
            int half = from + (yy - y) * (w * 42 / 100 - from) / MAX(1, road_ - y), e = MAX(1, half / 4);
            if (yy > road_)
                half = half * (road_ + w / 12 - yy) / MAX(1, w / 12);
            for (int xx = MAX(0, x - half); xx < MIN(SW, x + half); xx++)
                scr[yy][xx] = added(scr[yy][xx], c, MIN(lit, lit * (half - ABS(xx - x)) / e) * (yy > road_ - 2 ? 3 : 2) / 4);
        }
    struct tint t = { mixed(v->h.light, 0x808080, 90), v->h.haze, 0 };
    sprite(P_WARDEN0 + (ABS(face) > 90 ? 2 : ABS(face) > 34), x, y, w, face > 0, SH, &t);
    bool flip = wd.t / 9 & 1;
    glow(x - w / 7, y - w * 40 / 100, w / 4, w / 6, flip ? 0xff3030 : 0x3060ff, 230, SH), glow(x + w / 7, y - w * 40 / 100, w / 4, w / 6, flip ? 0x3060ff : 0xff3030, 230, SH);
    glow(x, y + 2, w / 2, w / 9, 0x80d0ff, 150, SH);
}

static void picture(void)
{
    static struct view v;
    int32_t car_z = me.pos + CARZ - NEARZ + 200;
    int under = road_y(car_z), ahead = road_y(car_z + 14 * SEG) - under;
    v.pos = me.pos, v.rx = me.x >> 8, v.x = v.rx + mid_at(car_z), v.tick = me.tick, v.h = now_hour, v.drift = me.bg, v.beams = now_hour.dark > 90;
    me.hor = ease_to(me.hor, 116 * 16 - MAX(-260, MIN(260, ahead / 5)), 7);
    int jolt = me.shake ? (me.tick & 1 ? 1 : -1) * (me.shake + 2) / 3 : 0;
    v.hor = me.hor / 16 + jolt;
    me.lean += (under + (me.y - under) / 2 + EYE - me.lean) / 3;
    v.y = MAX(MIN(me.lean, under + (258 - v.hor) * CARZ / FOCAL), under + 820);
    project(&v);
    sky(&v);
    struct tint far = { v.h.light, v.h.haze, 90 }, cl = { v.h.cloud, v.h.haze, 20 };
    ribbon(P_CLOUDS, v.drift / 24 + v.tick / 24, v.hor - 112, v.hor, &cl);
    if (now_far == P_SKYLINE)                   /* a town has lights of its own */
        far.light = mixed(v.h.light, 0x808080, 190), far.much = 30;
    if (now_far)
        ribbon(now_far, v.drift / 12, v.hor - pic_of(now_far).h + 2 + far_low, SH, &far);
    ground(&v);
    int base = me.pos / SEG;
    bool brake = false, mine = false;
    for (int n = AHEAD - 1; n >= 0; n--) {
        const struct proj *a = &proj[n], *b = &proj[n + 1];
        int q = base + n, clip = a->clip;
        if (q < segs)
            for (int i = first_thing[q]; i < first_thing[q + 1]; i++) {
                const struct thing *t = &things[i];
                if (t->pic < 0)
                    continue;
                int w = pic_of(t->pic).wide * FOCAL / a->z, x = (a->x + (t->other ? a->tw : 0) + a->hw * t->x / 256) >> 4, y = (a->y + 15) >> 4;
                if (t->pic == P_TIN)
                    y -= (w / 2) + cv_sin(v.tick * 4 + q * 9) * w / 30000, l_tin(x, y, w, clip);
                if (x + w / 2 < 0 || x - w / 2 >= SW || (n < 2 && t->x))
                    continue;
                struct tint l = lit_at(&v, a->z, t->x * HALF / 256 + (t->other ? road[q].twin : 0), t->lamp);
                sprite(t->pic, x, y, w, t->flip, clip, &l);
                if (v.h.dark > 90 && t->pic == P_LAMPPOST)
                    glow(x + (t->flip ? 1 : -1) * w * 34 / 100, y - w * 150 / 46 * 9 / 10, w * 3 / 2, w * 3 / 2, 0xffc878, 150, clip), glow(x + (t->flip ? 1 : -1) * w, y, w * 3, w / 2, 0xffb060, 90, y > clip + 2 ? clip : SH);
                if (v.h.dark > 90 && t->lamp > 1)
                    glow(x, y - w / 2, w * 3 / 4, w / 2, t->pic == P_NEON1 ? 0xff4090 : t->pic == P_NEON2 ? 0x7060ff : 0x40e0a0, 90, clip);
                if (t->pic == P_LIGHTHOUSE && v.h.dark > 30) {
                    int ly = y - w * 223 / 110 * 83 / 100, turn = cv_cos(v.tick * 2);
                    glow(x, ly, w / 5 + 3, w / 6 + 2, 0xffe8a0, 200, clip);
                    for (int d = 0; d < 260; d++)
                        for (int k = -d / 14; k <= d / 14; k++) {
                            int px = x + d * turn / 4096, py = ly + k;
                            if (px >= 0 && px < SW && py >= 0 && py < clip && py < SH)
                                scr[py][px] = added(scr[py][px], 0xfff0b0, (260 - d) * 60 / 260 * (ABS(turn) >> 5) >> 7);
                        }
                }
            }
        for (int i = 0; i < ncars; i++) {
            const struct car *c = &cars[i];
            if (c->pos / SEG != q || c->pic < 0)
                continue;
            int f = c->pos % SEG, z = a->z + f, w = pic_of(c->pic).wide * FOCAL / z, y = (a->y + (b->y - a->y) * f / SEG + 15) >> 4, hw = a->hw + (b->hw - a->hw) * f / SEG, off = c->other ? road[q].twin : 0, x = (a->x + (b->x - a->x) * f / SEG + (c->other ? a->tw : 0) + (int)((int64_t)hw * c->x / HALF)) >> 4;
            int side = c->x + off - v.rx, face = side * 256 / MAX(z, 1), k = ABS(face) > 90 ? 2 : ABS(face) > 34 ? 1 : 0;
            for (int r = -MAX(1, w / 26); r <= 0; r++)
                if (y + r >= 0 && y + r < clip && y + r < SH)
                    for (int xx = MAX(0, x - w * 40 / 100); xx < MIN(SW, x + w * 40 / 100); xx++)
                        scr[y + r][xx] = mixed(scr[y + r][xx], 0x0a0814, 130);
            struct tint l = lit_at(&v, z, c->x + off, 0);
            sprite(c->pic + k, x, y, w, face > 0, clip, &l);
            if (v.h.dark > 60)
                for (int s = -1; s <= 1; s += 2)
                    glow(x + s * w * 30 / 100, y - w * 22 / 100, MAX(2, w / 9), MAX(2, w / 11), 0xff2c20, 190, clip);
        }
        if (!mine && a->z <= CARZ)
            mine = true, warden_draw(&v), also_on ? also_on(&v) : (void)0, my_car(&v, brake || me.braking);
    }
    draw_puffs(&v);
    if (v.h.rain > 0)
        rain(&v);
    if (v.h.rain < 0)
        snow(&v);
    if (me.boosting || me.slip > 150)
        speed_lines(me.boosting ? 120 : 50);
}
