#pragma once
/*
 * Square Go: the rules (original code). Two of eight fighters, on a strip of
 * ground 480 dots wide; x and y (up) in 256ths of a dot, sixty steps a second.
 * Nothing here draws or makes a noise; fg_sound, fg_bang and fg_said tell the
 * program, and everything can be played again from its seed. A blow lands
 * where the picture has the fist, the foot or the handbag: art.gen.h says.
 */
#include <stdbool.h>
#include <stdint.h>

enum { Q = 256, WIDE = 480, EDGE = 22, FALL = 112, FULL = 1000 };
enum { IN_L = 1, IN_R = 2, IN_U = 4, IN_D = 8, IN_LIGHT = 16, IN_HEAVY = 32, IN_SPECIAL = 64, IN_HUFF = 128, IN_HIT = 240 };
enum { MAUREEN, ALAN, DOREEN, NIGEL, BARNABY, KEV, MORAG, EDWIN, PEOPLE };
enum { LEVELS = 4, SHOTS = 14 };
enum { S_FREE, S_AIR, S_MOVE, S_AIRMOVE, S_BLOCK, S_HURT, S_FLY, S_DOWN, S_UP, S_DIZZY, S_HELD, S_WIN, S_LOSE };
enum { M_JAB, M_BIG, M_TOE, M_SWEEP, M_AIR, M_AIRBIG, M_GRAB, M_THROW, M_SHOT, M_LUNGE, M_BARGE, M_RISE, M_SPIN, M_LEAP, M_RAIN, M_ROLL, M_RUSH, M_FLURRY, M_TAUNT, MOVES };
enum { H_MID, H_LOW, H_HIGH };                          /* high: from the air, not to be ducked behind a guard */
enum { R_INTRO, R_FIGHT, R_DONE, R_OVER };
enum { SO_WHIFF = 200, SO_SWISH, SO_HIT, SO_THUMP, SO_CRACK, SO_BLOCK, SO_JUMP, SO_LAND, SO_FALL, SO_THROW, SO_SPLAT, SO_BELL, SO_HUFF, SO_FLASH, SO_WHEELS, SO_DIZZY, SO_CLICK, SO_PICK, SO_OOH, SO_CHEER, SO_MEOW, SO_TAUNT, SO_LAST = SO_TAUNT };
enum { B_HIT, B_BIG, B_BLOCK, B_DUST, B_SPLAT };        /* bangs */
enum { SAY_ROUND, SAY_GO, SAY_OUT, SAY_TIME, SAY_DRAW, SAY_CLEAN };

/* what is thrown */
enum { T_MINT, T_MASH, T_CEMENT, T_WHEESHT, T_HAGGIS, T_HAIR, T_CAR, T_BARROW, T_BAG, T_DUMPLING, T_BOOK, T_LOG };
static const struct { int16_t vx, vy; uint8_t fall, low, hurt, stun, r, splat; } thrown[12] = {
    { 900, 0, 0, 0, 55, 16, 6, 2 }, { 640, 1150, 60, 0, 70, 20, 9, 0 }, { 560, 1300, 64, 0, 78, 20, 9, 1 }, { 440, 0, 0, 0, 48, 34, 20, 2 }, { 720, 0, 0, 1, 58, 18, 8, 0 }, { 620, 0, 0, 0, 62, 18, 8, 3 },
    { 1250, 0, 0, 0, 104, 24, 24, 2 }, { 1050, 0, 0, 0, 104, 24, 22, 1 }, { 0, 0, 70, 0, 52, 20, 11, 2 }, { 0, 0, 70, 0, 50, 20, 10, 0 }, { 0, 0, 70, 0, 50, 20, 11, 2 }, { 0, 0, 90, 0, 176, 26, 15, 2 },
};

struct person { const char *name, *job; uint8_t walk, jump, power, tough, slow; uint8_t a, b, big; uint8_t shot, bigshot; const char *na, *nb, *nbig; };
static const struct person people[PEOPLE] = {           /* walk and jump: of 10; power and tough: per cent; slow: more steps before a heavy blow */
    { "Maureen", "Runs the jumble sale, Dunfermline", 6, 5, 108, 104, 0, M_SHOT, M_SPIN, M_RAIN, T_MINT, T_BAG, "Humbug", "Handbag Helicopter", "Three For A Pound" },
    { "Big Alan", "Lollipop man, Kirkcaldy", 4, 4, 88, 98, 5, M_LUNGE, M_LEAP, M_ROLL, T_CAR, T_CAR, "Mind Out", "Pole Vault", "Rush Hour" },
    { "Doreen", "School dinners, Cowdenbeath", 5, 5, 100, 100, 0, M_SHOT, M_RISE, M_RAIN, T_MASH, T_DUMPLING, "One Scoop", "Lang Spoon", "Eat Your Dinner" },
    { "Nigel", "Carnegie Library, Dunfermline", 7, 6, 112, 108, 0, M_SHOT, M_RISE, M_RAIN, T_WHEESHT, T_BOOK, "Wheesht", "Overdue", "New Arrivals" },
    { "Barnaby", "Morris dancer. Lost since May.", 8, 7, 108, 106, 0, M_LEAP, M_SPIN, M_RUSH, 0, 0, "Leapfrog", "Merry Go Round", "The Full Morris" },
    { "Kev", "Builder, Methil. There Tuesday.", 5, 4, 86, 94, 3, M_SHOT, M_BARGE, M_ROLL, T_CEMENT, T_BARROW, "Quick Set", "Tea Break", "Special Delivery" },
    { "Morag", "Tosses cabers, Ceres", 5, 4, 110, 110, 3, M_SHOT, M_SPIN, M_RAIN, T_HAGGIS, T_LOG, "Wild Haggis", "Hammer Throw", "Timber" },
    { "Edwin", "Cat, Anstruther. It's the fish.", 10, 9, 112, 106, 0, M_SHOT, M_LEAP, M_RUSH, T_HAIR, 0, "Hairball", "Pounce", "Three In The Morning" },
};

/* the moves: poses and how long each; which of them can land */
struct beat { uint8_t pose, t, hits; };
static const struct move { struct beat b[7]; uint8_t n, how, hurt, stun, guard, knock, r, chain; int16_t push; } moves[MOVES] = {
    [M_JAB] = { { { F_JAB0, 3, 0 }, { F_JAB1, 4, 1 }, { F_JAB0, 5, 0 } }, 3, H_MID, 34, 15, 11, 0, 7, 1, 520 },
    [M_BIG] = { { { F_BIG0, 8, 0 }, { F_BIG1, 2, 1 }, { F_BIG2, 5, 1 }, { F_BIG3, 11, 0 } }, 4, H_MID, 88, 21, 14, 0, 9, 1, 900 },
    [M_TOE] = { { { F_TOE0, 4, 0 }, { F_TOE1, 4, 1 }, { F_TOE0, 6, 0 } }, 3, H_LOW, 30, 15, 11, 0, 7, 1, 500 },
    [M_SWEEP] = { { { F_SWEEP0, 8, 0 }, { F_SWEEP1, 5, 1 }, { F_TOE0, 15, 0 } }, 3, H_LOW, 72, 20, 14, 1, 9, 0, 700 },
    [M_AIR] = { { { F_JUMP1, 3, 0 }, { F_AIR1, 14, 1 }, { F_JUMP1, 40, 0 } }, 3, H_HIGH, 46, 17, 12, 0, 9, 0, 520 },
    [M_AIRBIG] = { { { F_AIRBIG0, 7, 0 }, { F_AIRBIG1, 9, 1 }, { F_JUMP1, 40, 0 } }, 3, H_HIGH, 84, 22, 15, 0, 10, 0, 800 },
    [M_GRAB] = { { { F_GRAB0, 5, 0 }, { F_GRAB0, 3, 1 }, { F_JAB0, 16, 0 } }, 3, H_MID, 0, 0, 0, 0, 6, 0, 0 },
    [M_THROW] = { { { F_GRAB0, 7, 0 }, { F_GRAB1, 14, 0 }, { F_BIG2, 14, 0 }, { F_BIG3, 12, 0 } }, 4, H_MID, 118, 0, 0, 1, 0, 0, 0 },
    [M_SHOT] = { { { F_THROW0, 11, 0 }, { F_THROW1, 6, 0 }, { F_THROW1, 15, 0 } }, 3, H_MID, 0, 0, 0, 0, 0, 0, 0 },
    [M_LUNGE] = { { { F_BIG0, 9, 0 }, { F_LUNGE, 12, 1 }, { F_BIG3, 16, 0 } }, 3, H_MID, 96, 24, 15, 1, 11, 0, 1000 },
    [M_BARGE] = { { { F_DIP, 8, 0 }, { F_BARGE, 20, 1 }, { F_DIP, 15, 0 } }, 3, H_MID, 98, 24, 15, 1, 16, 0, 1000 },
    [M_RISE] = { { { F_RISE0, 4, 0 }, { F_RISE1, 16, 1 }, { F_JUMP1, 60, 0 } }, 3, H_MID, 104, 24, 14, 1, 14, 0, 700 },
    [M_SPIN] = { { { F_DIP, 6, 0 }, { F_SPIN0, 5, 1 }, { F_SPIN1, 4, 0 }, { F_SPIN2, 5, 1 }, { F_SPIN3, 4, 0 }, { F_SPIN0, 6, 1 }, { F_BIG3, 14, 0 } }, 7, H_MID, 44, 22, 13, 0, 12, 0, 330 },
    [M_LEAP] = { { { F_DIP, 6, 0 }, { F_LEAP, 24, 1 }, { F_JUMP1, 60, 0 } }, 3, H_HIGH, 84, 23, 14, 1, 13, 0, 700 },
    [M_RAIN] = { { { F_WIN0, 18, 0 }, { F_WIN1, 66, 0 }, { F_IDLE2, 8, 0 } }, 3, H_MID, 0, 0, 0, 0, 0, 0, 0 },
    [M_ROLL] = { { { F_WIN0, 14, 0 }, { F_THROW1, 30, 0 }, { F_IDLE2, 10, 0 } }, 3, H_MID, 0, 0, 0, 0, 0, 0, 0 },
    [M_RUSH] = { { { F_DIP, 8, 0 }, { F_BARGE, 26, 1 }, { F_BIG3, 22, 0 } }, 3, H_MID, 20, 20, 16, 0, 15, 0, 200 },
    [M_FLURRY] = { { { F_JAB1, 88, 0 }, { F_WIN1, 20, 0 } }, 2, H_MID, 0, 0, 0, 0, 0, 0, 0 },
    [M_TAUNT] = { { { F_HUFF0, 12, 0 }, { F_HUFF1, 10, 0 }, { F_HUFF0, 10, 0 }, { F_HUFF1, 12, 0 } }, 4, H_MID, 0, 0, 0, 0, 0, 0, 0 },
};

struct man {
    int32_t x, y, vx, vy;
    int16_t dignity, shown, huff, dizzy, combo, t, hold;
    uint8_t who, kind, state, move, beat, beat_t, landed, struck, low, wants, wants_t, safe, pose, was, knocked, air_used, sent;
    int8_t face;
    uint8_t plan, plan_t, guess, seen, level_cd;
};
struct shot { int32_t x, y, vx, vy; uint8_t kind, on, by, t, hits, rest; };
static struct {
    struct man m[2];
    struct shot s[SHOTS];
    uint8_t round, phase, place, wins[2], to_win, stop, flash, flash_by, said, drawn;
    int8_t champion, winner;
    int16_t clock, t, shake;
    int32_t cam;
    uint32_t seed, ticks;
    uint16_t blows[2], best[2];
} fg;

static void fg_sound(int id);
static void fg_bang(int kind, int x, int y, int what);          /* in dots; y up from the ground */
static void fg_said(int what);

static int fg_rand(int n) { fg.seed = fg.seed * 1664525u + 1013904223u; return (int)((fg.seed >> 8) % (uint32_t)(n < 1 ? 1 : n)); }
static int fg_abs(int v) { return v < 0 ? -v : v; }
static int fg_near(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static bool grounded(const struct man *p) { return p->y <= 0 && p->state != S_AIR && p->state != S_AIRMOVE && p->state != S_FLY; }
static bool idle(const struct man *p) { return p->state == S_FREE; }
static int tall(const struct man *p) { return p->state == S_DOWN ? 0 : p->low || p->state == S_DIZZY ? 52 : 80; }

static void huffs(struct man *p, int by) { p->huff = (int16_t)fg_near(p->huff + by, 0, FULL); }
static void become(struct man *p, int state) { p->state = (uint8_t)state, p->t = 0; }
static void start_move(struct man *p, int mv)
{
    become(p, p->y > 0 ? S_AIRMOVE : S_MOVE);
    p->move = (uint8_t)mv, p->beat = 0, p->beat_t = 0, p->landed = 0, p->struck = 0, p->wants = 0, p->sent = 0, p->seen++;
    p->low = mv == M_TOE || mv == M_SWEEP;
    if (p->state == S_MOVE)
        p->vx = 0;
    if (mv == M_RAIN || mv == M_ROLL || mv == M_RUSH) {
        p->huff = 0, p->safe = mv == M_RUSH ? 20 : 40;
        fg.flash = 42, fg.flash_by = (uint8_t)(p == &fg.m[1]);
        fg_sound(SO_FLASH);
    } else if (mv == M_RISE) {
        p->safe = 7;
    }
}
static void round_new(void)
{
    for (int i = 0; i < 2; i++) {
        struct man *p = &fg.m[i];
        int huff = p->huff, who = p->who, kind = p->kind;
        *p = (struct man){ .who = (uint8_t)who, .kind = (uint8_t)kind, .huff = (int16_t)huff, .x = (WIDE / 2 + (i ? 62 : -62)) * Q, .face = i ? -1 : 1, .dignity = FULL, .shown = FULL };
    }
    for (int i = 0; i < SHOTS; i++) fg.s[i].on = 0;
    fg.phase = R_INTRO, fg.t = 0, fg.clock = 60 * 60, fg.stop = fg.flash = 0, fg.winner = -1, fg.shake = 0, fg.said = 0;
    fg.cam = (WIDE - 384) / 2 * Q;
    fg_said(SAY_ROUND);
}
static void fg_new(uint32_t seed, int a, int b, int ka, int kb, int place, int to_win)
{
    fg.seed = seed | 1, fg.place = (uint8_t)place, fg.to_win = (uint8_t)to_win, fg.round = 0, fg.wins[0] = fg.wins[1] = 0, fg.champion = -1, fg.drawn = 0;
    fg.blows[0] = fg.blows[1] = fg.best[0] = fg.best[1] = 0, fg.ticks = 0;
    fg.m[0].who = (uint8_t)a, fg.m[1].who = (uint8_t)b, fg.m[0].kind = (uint8_t)ka, fg.m[1].kind = (uint8_t)kb, fg.m[0].huff = fg.m[1].huff = 0;
    round_new();
}

/* ---- a blow lands ---- */
static void round_over(int winner)
{
    fg.phase = R_DONE, fg.t = 0, fg.winner = (int8_t)winner;
    if (winner >= 0) fg.wins[winner]++;
    else fg.drawn++;
}
static void hurt(int i, int amount, int stun, int push, bool knock, int bx, int by, bool heavy)
{
    struct man *p = &fg.m[i], *o = &fg.m[!i];
    int scale = p->combo ? 100 - 11 * p->combo : 100;
    amount = amount * (scale < 30 ? 30 : scale) / 100 * people[o->who].power / people[p->who].tough;
    if (fg.phase != R_FIGHT) amount = 0;
    p->dignity = (int16_t)(p->dignity - (amount < 1 ? 1 : amount));
    if (fg.phase != R_FIGHT && p->dignity < 1) p->dignity = 1;
    p->combo++, fg.blows[!i]++;
    if (p->combo > fg.best[!i]) fg.best[!i] = (uint16_t)p->combo;
    huffs(o, amount * 9 / 10 + 8), huffs(p, amount * 6 / 10);
    p->dizzy = (int16_t)(p->dizzy + amount);
    bool out = p->dignity <= 0, dizzy = p->dizzy > 330 && !out && !knock && p->y <= 0;
    if (p->combo > 6 || out || p->y > 0) knock = true;
    p->face = (int8_t)-o->face, p->low = p->low && !knock;
    if (knock) {
        become(p, S_FLY);
        p->vy = p->y > 60 * Q ? 500 : out ? 1500 : 1150, p->vx = o->face * (out ? 720 : 560), p->y = p->y > 0 ? p->y : 1, p->knocked = 1;
    } else {
        become(p, dizzy ? S_DIZZY : S_HURT);
        p->hold = (int16_t)(dizzy ? 105 : stun - (p->combo > 1 ? p->combo : 0)), p->vx = o->face * push;
        if (dizzy) p->dizzy = 0, fg_sound(SO_DIZZY);
    }
    /* somebody against a wall: it is the other who is pushed */
    if (o->y <= 0 && (p->x < (EDGE + 6) * Q || p->x > (WIDE - EDGE - 6) * Q)) o->vx = -o->face * push * 3 / 4;
    fg.stop = (uint8_t)(out ? 22 : heavy ? 9 : 5), fg.shake = (int16_t)(heavy || out ? 9 : 0);
    fg_bang(heavy ? B_BIG : B_HIT, bx, by, 0);
    fg_sound(out ? SO_CRACK : heavy ? SO_THUMP : SO_HIT);
    if (heavy && fg_rand(3) == 0) fg_sound(SO_OOH);
    if (out) {
        p->dignity = 0;
        round_over(!i);
        fg_said(o->dignity == FULL ? SAY_CLEAN : SAY_OUT);
    }
}
static bool guards(const struct man *p, int how)
{
    int back = p->face > 0 ? IN_L : IN_R;
    if (!(p->was & back) || p->y > 0 || (p->state != S_FREE && p->state != S_BLOCK)) return false;
    return how == H_LOW ? (p->was & IN_D) != 0 : how == H_HIGH ? !(p->was & IN_D) : true;
}
static void blocked(int i, int guard, int push, int amount, int bx, int by)
{
    struct man *p = &fg.m[i], *o = &fg.m[!i];
    become(p, S_BLOCK);
    p->hold = (int16_t)guard, p->vx = o->face * push * 3 / 4, p->low = (p->was & IN_D) != 0;
    if (o->y <= 0) o->vx = -o->face * push / 2;
    if (amount && p->dignity > amount) p->dignity = (int16_t)(p->dignity - amount);     /* nobody is finished off through a guard */
    huffs(p, 14), huffs(o, 12);
    fg.stop = 4;
    fg_bang(B_BLOCK, bx, by, 0), fg_sound(SO_BLOCK);
}
static bool untouchable(const struct man *p) { return p->safe || p->state == S_DOWN || p->state == S_UP || p->state == S_FLY || p->state == S_HELD || p->state == S_WIN || p->state == S_LOSE; }
static int beat_len(const struct man *p, int b)
{
    int t = moves[p->move].b[b].t;
    return b == 0 && (p->move == M_BIG || p->move == M_SWEEP || p->move == M_LUNGE) ? t + people[p->who].slow : t;
}
static int reach_of(int who, int pose) { return fig_hit[who][pose][0]; }
static void strike(int i)
{
    struct man *p = &fg.m[i], *o = &fg.m[!i];
    const struct move *m = &moves[p->move];
    if (!m->b[p->beat].hits || p->landed || untouchable(o)) return;
    int pose = m->b[p->beat].pose, px = p->x / Q, py = p->y / Q, ox = o->x / Q, oy = o->y / Q;
    if (p->move == M_GRAB) {
        if (fg_abs(ox - px) < 49 && o->y <= 0 && p->y <= 0 && (o->state == S_FREE || o->state == S_BLOCK || o->state == S_MOVE || o->state == S_DIZZY)) {
            start_move(p, M_THROW);
            become(o, S_HELD), o->low = 0, o->vx = 0;
            fg_sound(SO_THROW);
        }
        return;
    }
    int hx = fig_hit[p->who][pose][0], hy = -fig_hit[p->who][pose][1] + py;
    int x0 = px + (p->face > 0 ? -4 : -hx - m->r), x1 = px + (p->face > 0 ? hx + m->r : 4);
    int top = oy + tall(o), foot = oy + (o->y > 0 ? 14 : 0);
    if (x1 < ox - 14 || x0 > ox + 14 || hy + m->r < foot || (p->move == M_RISE ? py + 24 : hy - m->r) > top) return;
    int bx = fg_near(px + p->face * hx, ox - 10, ox + 10), by = fg_near(hy, foot + 6, top - 6);
    p->landed = 1;
    bool big = m->hurt > 60, special = p->move >= M_LUNGE;
    if (guards(o, m->how)) {
        blocked(!i, m->guard, m->push, special ? m->hurt / 8 : 0, bx, by);
        return;
    }
    p->struck = 1;
    if (p->move == M_RUSH) {
        start_move(p, M_FLURRY), p->safe = 120;
        become(o, S_HELD), o->low = 0, o->combo = 0;
        p->face = (int8_t)(ox > px ? 1 : -1), o->face = (int8_t)-p->face;
        fg_sound(SO_THUMP);
        return;
    }
    hurt(!i, m->hurt, m->stun, m->push, m->knock || (p->move == M_SPIN && p->beat == 5), bx, by, big);
}

/* ---- things in the air ---- */
static struct shot *send(int by, int kind, int x, int y, int vx, int vy, int hits)
{
    for (int i = 0; i < SHOTS; i++)
        if (!fg.s[i].on) {
            fg.s[i] = (struct shot){ x * Q, y * Q, vx, vy, (uint8_t)kind, 1, (uint8_t)by, 0, (uint8_t)hits, 0 };
            return &fg.s[i];
        }
    return 0;
}
static bool out_there(int by) { for (int i = 0; i < SHOTS; i++) if (fg.s[i].on && fg.s[i].by == by) return true; return false; }
static void shot_gone(struct shot *s) { s->on = 0, fg_bang(B_SPLAT, s->x / Q, s->y / Q, thrown[s->kind].splat), fg_sound(SO_SPLAT); }
static void shots_step(void)
{
    for (int i = 0; i < SHOTS; i++) {
        struct shot *s = &fg.s[i];
        if (!s->on) continue;
        s->t++, s->x += s->vx, s->y += s->vy, s->vy -= thrown[s->kind].fall;
        if (s->rest) s->rest--;
        if (s->x < -60 * Q || s->x > (WIDE + 60) * Q) { s->on = 0; continue; }
        if (s->y < 0 && thrown[s->kind].fall) { s->y = 0, shot_gone(s); if (s->kind == T_LOG) fg.shake = 8, fg_sound(SO_THUMP); continue; }
        struct man *o = &fg.m[!s->by];
        int r = thrown[s->kind].r, dx = fg_abs(s->x - o->x) / Q, sy = s->y / Q, oy = o->y / Q, h = s->kind == T_LOG ? 70 : r;
        for (int j = 0; j < i; j++) {                   /* two that meet */
            struct shot *z = &fg.s[j];
            if (z->on && z->by != s->by && fg_abs(z->x - s->x) < (r + thrown[z->kind].r) * Q && fg_abs(z->y - s->y) < 24 * Q) {
                if (z->hits > s->hits) { shot_gone(s); break; }
                shot_gone(z);
                if (s->hits <= 1) { shot_gone(s); break; }
                s->hits--;
            }
        }
        if (!s->on || s->rest || untouchable(o) || dx > r + 13 || sy - r > oy + tall(o) || sy + h < oy + (o->y > 0 ? 12 : 0)) continue;
        bool last = --s->hits == 0, roll = s->kind == T_CAR || s->kind == T_BARROW;
        int face = fg.m[s->by].face, to = s->vx ? (s->vx > 0 ? 1 : -1) : face;
        fg.m[s->by].face = (int8_t)to;                  /* it pushes the way it was going */
        if (guards(o, thrown[s->kind].low ? H_LOW : H_MID)) blocked(!s->by, 13, 420, thrown[s->kind].hurt / 8, s->x / Q, fg_near(sy, 8, 70));
        else hurt(!s->by, thrown[s->kind].hurt, thrown[s->kind].stun, 420, (roll && last) || s->kind == T_LOG, o->x / Q, fg_near(sy, oy + 10, oy + tall(o) - 6), roll || s->kind == T_LOG);
        fg.m[s->by].face = (int8_t)face;
        s->rest = roll ? 6 : 9;
        if (last && !roll) shot_gone(s);
        if (last && roll) s->hits = 1, s->rest = 255;   /* drives on */
    }
}

/* ---- what each of them does with a step ---- */
static void begin(int i, int in, int hit)
{
    struct man *p = &fg.m[i], *o = &fg.m[!i];
    const struct person *w = &people[p->who];
    int fwd = p->face > 0 ? IN_R : IN_L, dist = fg_abs(o->x - p->x) / Q;
    if (p->y > 0) {
        if (hit & (IN_HEAVY | IN_SPECIAL)) start_move(p, M_AIRBIG), fg_sound(SO_SWISH);
        else if (hit & IN_LIGHT) start_move(p, M_AIR), fg_sound(SO_WHIFF);
        return;
    }
    if (hit & IN_HUFF) {
        if (p->huff >= FULL) start_move(p, w->big);
        else start_move(p, M_TAUNT), fg_sound(p->who == EDWIN ? SO_MEOW : SO_TAUNT);
    } else if (hit & IN_SPECIAL) {
        int mv = in & (fwd | IN_D) ? w->b : w->a;
        if (mv == M_SHOT && out_there(i)) mv = M_JAB;
        start_move(p, mv);
        fg_sound(p->who == EDWIN && mv != M_JAB ? SO_MEOW : SO_SWISH);
    } else if (hit & IN_HEAVY) {
        start_move(p, in & IN_D ? M_SWEEP : M_BIG), fg_sound(SO_SWISH);
    } else if (hit & IN_LIGHT) {
        start_move(p, in & IN_D ? M_TOE : in & fwd && dist < 42 && o->y <= 0 ? M_GRAB : M_JAB), fg_sound(SO_WHIFF);
    }
}
static void move_step(int i, int in)
{
    struct man *p = &fg.m[i], *o = &fg.m[!i];
    const struct move *m = &moves[p->move];
    const struct person *w = &people[p->who];
    int first = p->beat_t == 0;
    p->pose = m->b[p->beat].pose;
    switch (p->move) {
    case M_SHOT:
        if (p->beat == 1 && first && !p->sent) {
            int k = w->shot;
            p->sent = 1, fg_sound(SO_THROW);
            send(i, k, p->x / Q + p->face * 34, thrown[k].low ? 10 : k == T_WHEESHT ? 62 : 58, p->face * thrown[k].vx, thrown[k].vy, 1);
        }
        break;
    case M_LUNGE: if (p->beat == 1) p->vx = p->face * (p->beat_t < 8 ? 900 : 300); break;
    case M_BARGE: if (p->beat == 1) p->vx = p->landed ? 0 : p->face * 1050; break;
    case M_RUSH: if (p->beat == 1) p->vx = p->landed ? 0 : p->face * 1450; break;
    case M_SPIN:
        if (p->beat > 0 && p->beat < 6) p->vx = p->face * 420;
        if (first && (p->beat == 3 || p->beat == 5)) p->landed = 0, fg_sound(SO_SWISH);
        break;
    case M_RISE:
        if (p->beat == 1 && first) p->vy = 1850, p->vx = p->face * 330, p->y = 1, p->state = S_AIRMOVE;
        break;
    case M_LEAP:
        if (p->beat == 1 && first) p->vy = 1150, p->vx = p->face * 1080, p->y = 1, p->state = S_AIRMOVE;
        break;
    case M_RAIN:
        if (p->beat == 1 && p->beat_t % (w->bigshot == T_LOG ? 20 : 9) == 4) {
            int n = p->sent++;
            send(i, w->bigshot, fg_near(o->x / Q + (n % 3 - 1) * 26 + fg_rand(21) - 10, 10, WIDE - 10), 210, 0, -700, 1);
        }
        break;
    case M_ROLL:
        if (p->beat == 1 && first && !p->sent) {
            p->sent = 1, fg_sound(SO_WHEELS);
            send(i, w->bigshot, p->face > 0 ? -50 : WIDE + 50, 20, p->face * thrown[w->bigshot].vx, 0, 3);
        }
        break;
    case M_FLURRY: {
        static const uint8_t blow[8] = { F_JAB1, F_BIG2, F_TOE1, F_RISE1, F_JAB1, F_SPIN2, F_BIG2, F_AIR1 };
        int n = p->t / 9;
        if (n < 8) {
            p->pose = blow[n];
            o->x += (p->x + p->face * 40 * Q - o->x) / 4;
            if (p->t % 9 == 3) {
                int c = o->combo;
                hurt(!i, 38, 40, 0, false, o->x / Q + fg_rand(15) - 7, 30 + fg_rand(44), n & 1);
                o->combo = (int16_t)(c < 4 ? c + 1 : 4);
                if (fg.phase == R_FIGHT) become(o, S_HELD), o->y = 0;
            }
        } else if (n == 8 && p->t % 9 == 3 && o->state == S_HELD) {
            p->pose = F_BIG2, hurt(!i, 60, 0, 0, true, o->x / Q, 50, true);
        }
        break;
    }
    case M_THROW:
        if (p->beat < 2) {
            o->x = p->x + p->face * (p->beat ? 10 : 30) * Q, o->y = p->beat ? 46 * Q : 0;
        } else if (p->beat == 2 && first) {
            o->y = 40 * Q;
            hurt(!i, m->hurt, 0, 0, true, o->x / Q, 40, true);
            if (p->x < 90 * Q || p->x > (WIDE - 90) * Q) p->vx = 0;
        }
        break;
    case M_TAUNT:
        if (p->beat == 3 && p->beat_t == 6) huffs(p, 170), fg_sound(SO_HUFF);
        break;
    default: break;
    }
    strike(i);
    if (p->state != S_MOVE && p->state != S_AIRMOVE) return;
    m = &moves[p->move];
    /* one thing leads to another, if it landed */
    if (m->chain && p->landed && p->struck && p->wants && o->state == S_HURT) {
        int h = p->wants;
        bool up = (h & (IN_SPECIAL | IN_HUFF)) || (h & IN_HEAVY && p->move != M_BIG) || (h & IN_LIGHT && (p->move == M_JAB || p->move == M_TOE) && o->combo < 3);
        if (up && !(h & IN_HUFF && p->huff < FULL)) {
            begin(i, in, h);
            return;
        }
    }
    p->t++;
    if (++p->beat_t >= beat_len(p, p->beat)) {
        p->beat_t = 0;
        if (++p->beat >= m->n) {
            p->beat = 0;
            if (p->y > 0) become(p, S_AIR), p->air_used = 1;
            else become(p, S_FREE);
        }
    }
}
static int bot(int i);
static void man_step(int i, int in)
{
    struct man *p = &fg.m[i], *o = &fg.m[!i];
    const struct person *w = &people[p->who];
    if (p->kind) in = bot(i);
    if (fg.phase != R_FIGHT) in = 0;
    int hit = in & ~p->was & IN_HIT;
    p->was = (uint8_t)in;
    if (hit) p->wants = (uint8_t)hit, p->wants_t = 9;
    else if (p->wants_t && --p->wants_t == 0) p->wants = 0;
    if (p->safe) p->safe--;
    if (p->dizzy && fg.ticks % 3 == 0) p->dizzy--;
    int toward = o->x > p->x ? 1 : -1, fwd = toward > 0 ? IN_R : IN_L;
    switch (p->state) {
    case S_FREE:
        p->combo = 0, p->face = (int8_t)toward, p->low = 0;
        if (p->wants) { begin(i, in, p->wants); p->wants = 0; if (p->state != S_FREE) break; }
        if (in & IN_U) {
            become(p, S_AIR);
            p->vy = 1800 + w->jump * 34, p->y = 1, p->air_used = 0;
            p->vx = in & IN_R ? 520 + w->walk * 14 : in & IN_L ? -520 - w->walk * 14 : 0;
            p->pose = F_DIP, fg_sound(SO_JUMP), fg_bang(B_DUST, p->x / Q, 2, 0);
            break;
        }
        if (in & IN_D) { p->low = 1, p->vx = 0, p->pose = F_CROUCH, p->t = 0; break; }
        if (in & (IN_L | IN_R) && (in & (IN_L | IN_R)) != (IN_L | IN_R)) {
            int ahead = (in & fwd) != 0, step = ++p->t / 5 % 6;
            p->vx = (in & IN_R ? 1 : -1) * (260 + w->walk * 26) * (ahead ? 10 : 8) / 10;
            p->pose = (uint8_t)(F_WALK0 + (ahead ? step : 5 - step));
        } else {
            static const uint8_t breathe[4] = { F_IDLE0, F_IDLE1, F_IDLE2, F_IDLE3 };
            p->vx = 0, p->t++, p->pose = breathe[p->t / 9 % 4];
        }
        break;
    case S_AIR:
        p->t++;
        p->pose = p->vy > 300 ? F_JUMP0 : F_JUMP1;
        if (p->wants && !p->air_used) begin(i, in, p->wants), p->wants = 0;
        break;
    case S_MOVE: case S_AIRMOVE:
        move_step(i, in);
        break;
    case S_BLOCK:
        p->pose = p->low ? F_GUARDLOW : F_GUARD;
        if (--p->hold <= 0) become(p, S_FREE), p->vx = 0;
        break;
    case S_HURT:
        p->pose = p->hold > 9 ? F_HURT0 : F_HURT1;
        if (--p->hold <= 0) become(p, S_FREE), p->vx = 0, p->combo = 0, p->low = 0;
        break;
    case S_DIZZY:
        p->pose = p->t++ / 14 % 2 ? F_HURT1 : F_HURT0, p->low = 0;
        if (hit) p->hold -= 5;                          /* struggling helps */
        if (--p->hold <= 0) become(p, S_FREE), p->combo = 0;
        break;
    case S_HELD: p->pose = p->y > 0 ? F_REEL : F_HURT0, p->vx = p->vy = 0; break;
    case S_FLY: p->pose = p->vy > 0 ? F_REEL : F_FALL; break;
    case S_DOWN:
        p->pose = F_DOWN, p->combo = 0;
        if (fg.phase == R_FIGHT && p->dignity > 0 && ++p->t > 34) become(p, S_UP), p->safe = 34;
        break;
    case S_UP:
        p->pose = p->t < 9 ? F_UP : F_DIP;
        if (++p->t > 16) become(p, S_FREE);
        break;
    case S_WIN: p->pose = p->t++ / 14 % 2 ? F_WIN1 : F_WIN0; break;
    case S_LOSE: p->pose = p->t++ / 22 % 2 ? F_HURT1 : F_DIP; break;
    }
    /* where that puts them */
    if (p->state == S_HELD) return;
    p->x += p->vx;
    if (p->y > 0) {
        p->y += p->vy, p->vy -= FALL;
        if (p->y <= 0) {
            p->y = 0, p->vy = 0;
            fg_bang(B_DUST, p->x / Q, 2, 0);
            if (p->state == S_FLY) {
                if (p->knocked) p->knocked = 0, p->y = 1, p->vy = 520, p->vx /= 2, fg.shake = 5, fg_sound(SO_FALL);
                else become(p, S_DOWN), p->vx = 0;
            } else if (p->state == S_AIR || p->state == S_AIRMOVE) {
                bool stiff = p->state == S_AIRMOVE && (p->move == M_RISE || p->move == M_LEAP);
                p->vx = 0, p->low = 0;
                if (stiff) become(p, S_UP), p->t = -2;
                else become(p, S_FREE);
                p->pose = F_DIP, fg_sound(SO_LAND);
            }
        }
    } else if (p->state == S_BLOCK || p->state == S_HURT || p->state == S_DIZZY || p->state == S_MOVE) {
        p->vx = p->vx * 7 / 8;
    }
    p->x = fg_near(p->x, EDGE * Q, (WIDE - EDGE) * Q);
}
static void apart(void)
{
    struct man *a = &fg.m[0], *b = &fg.m[1];
    if (a->state == S_HELD || b->state == S_HELD || a->state == S_DOWN || b->state == S_DOWN || a->state == S_FLY || b->state == S_FLY) return;
    int dx = b->x - a->x, need = 27 * Q;
    if (fg_abs(a->y - b->y) > 52 * Q) return;
    if (fg_abs(dx) < need) {
        int s = dx > 0 || (dx == 0 && a->x < WIDE / 2 * Q) ? 1 : -1, by = (need - fg_abs(dx)) / 2 + 1;
        by = by > 5 * Q ? 5 * Q : by;
        a->x = fg_near(a->x - s * by, EDGE * Q, (WIDE - EDGE) * Q), b->x = fg_near(b->x + s * by, EDGE * Q, (WIDE - EDGE) * Q);
    }
    dx = b->x - a->x;
    if (fg_abs(dx) > 344 * Q) {                         /* both must be seen */
        int by = (fg_abs(dx) - 344 * Q) / 2, s = dx > 0 ? 1 : -1;
        a->x += s * by, b->x -= s * by;
    }
}

/* ---- the computer's own: it presses the same buttons ---- */
enum { PL_NONE, PL_IN, PL_BACK, PL_JUMP, PL_POKE, PL_BIG, PL_LOW, PL_SWEEP, PL_A, PL_B, PL_GRAB, PL_DUCK, PL_WAIT, PL_TAUNT, PL_HUGE };
static int bot(int i)
{
    static const uint8_t alert[LEVELS + 1] = { 0, 22, 48, 72, 90 }, keen[LEVELS + 1] = { 0, 30, 55, 78, 94 }, nap[LEVELS + 1] = { 0, 34, 20, 11, 6 };
    struct man *p = &fg.m[i], *o = &fg.m[!i];
    const struct person *w = &people[p->who];
    int L = p->kind, right = o->x > p->x, fwd = right ? IN_R : IN_L, back = right ? IN_L : IN_R, d = fg_abs(o->x - p->x) / Q, in = 0;
    int tap = fg.ticks & 1;                             /* a button has to come up before it goes down */
    if (p->plan_t) p->plan_t--;
    if (p->state == S_DIZZY) return tap && fg_rand(5) < L ? IN_LIGHT : 0;
    /* it has landed: follow it up */
    if (p->state == S_MOVE && moves[p->move].chain && p->landed) {
        if (p->struck && tap && fg_rand(100) < keen[L] / 4) return p->huff >= FULL ? IN_HUFF : p->move == M_BIG ? IN_SPECIAL | (w->b != M_LEAP ? fwd : 0) : fg_rand(3) ? IN_HEAVY : IN_SPECIAL;
        return p->was & (IN_L | IN_R | IN_D);
    }
    if (p->state == S_AIR && !p->air_used && p->vy < 300 && d < 62) return tap ? (fg_rand(3) ? IN_HEAVY : IN_LIGHT) : 0;
    if (p->state != S_FREE && p->state != S_BLOCK) return 0;
    /* something is coming */
    bool danger = false;
    int how = H_MID, near = 0;
    if (o->state == S_MOVE || o->state == S_AIRMOVE) {
        const struct move *m = &moves[o->move];
        int pose = o->move == M_BARGE || o->move == M_RUSH ? F_BARGE : m->b[m->n > 2 ? 1 : 0].pose, far = reach_of(o->who, o->move == M_BIG ? F_BIG2 : pose) + 34;
        if (o->move == M_BARGE || o->move == M_RUSH || o->move == M_LEAP || o->move == M_LUNGE) far += 90;
        if (o->move == M_SPIN) far += 40;
        if (o->move != M_SHOT && o->move != M_TAUNT && o->move != M_GRAB && o->move != M_THROW && o->beat + 1 < m->n) danger = d < far, how = m->how, near = o->seen;
    }
    for (int k = 0; k < SHOTS; k++) {
        const struct shot *s = &fg.s[k];
        if (!s->on || s->by == i || s->rest) continue;
        int e = s->x - p->x, closing = s->vx == 0 || (e > 0) != (s->vx > 0);
        if (closing && fg_abs(e) / Q < (s->vx ? 72 : 40)) danger = true, near = 100 + k + s->t / 200, how = thrown[s->kind].low ? H_LOW : H_MID;
    }
    if (danger) {
        if (p->guess != near + 1) {                     /* made up its mind about this one */
            p->guess = (uint8_t)(near + 1);
            int r = fg_rand(100);
            p->plan = PL_NONE, p->plan_t = 0;
            p->level_cd = (uint8_t)(r < alert[L] ? 1 : 0);
            if (p->level_cd && fg_rand(100) > alert[L]) p->level_cd = 2;                /* the wrong way */
            if (p->level_cd == 1 && L > 2 && o->y > 20 * Q && d < 60 && (w->b == M_RISE) && fg_rand(3) == 0) return IN_SPECIAL | fwd;
        }
        if (p->level_cd) {
            bool low = how == H_LOW || (how == H_MID && L > 2 && p->state == S_BLOCK && p->low);
            if (p->level_cd == 2) low = !low;
            return back | (low ? IN_D : 0);
        }
    } else {
        p->guess = 0;
    }
    if (p->state != S_FREE) return 0;
    /* otherwise, a plan */
    if (!p->plan_t) {
        int r = fg_rand(100), reach = reach_of(p->who, F_BIG2) + 12, jab = reach_of(p->who, F_JAB1) + 14;
        bool open = o->state == S_DIZZY || (o->state == S_MOVE && o->beat + 1 >= moves[o->move].n) || o->state == S_HURT, floored = o->state == S_DOWN || o->state == S_UP || o->state == S_FLY;
        if (fg_rand(100) > keen[L] && p->plan != PL_WAIT) p->plan = PL_WAIT, p->plan_t = (uint8_t)(nap[L] + fg_rand(nap[L]));
        else if (p->huff >= FULL && !floored && (w->big != M_RUSH || d < 170) && r < 12 + L * 12) p->plan = PL_HUGE, p->plan_t = 3;
        else if (floored) p->plan = d < 90 ? (r < 30 && p->huff < FULL ? PL_TAUNT : r < 70 ? PL_BACK : PL_WAIT) : r < 40 ? PL_TAUNT : PL_IN, p->plan_t = (uint8_t)(p->plan == PL_TAUNT ? 3 : 14);
        else if (open && d < reach) p->plan = r < 60 ? PL_BIG : PL_SWEEP, p->plan_t = 3;
        else if (d < 40) p->plan = (uint8_t)(r < 26 ? PL_GRAB : r < 48 ? PL_POKE : r < 66 ? PL_LOW : r < 80 ? PL_BACK : PL_B), p->plan_t = (uint8_t)(p->plan == PL_BACK ? 16 : 3);
        else if (d < jab + 8) p->plan = (uint8_t)(r < 30 ? PL_POKE : r < 48 ? PL_LOW : r < 66 ? PL_BIG : r < 78 ? PL_SWEEP : r < 88 ? PL_BACK : PL_IN), p->plan_t = (uint8_t)(p->plan == PL_BACK || p->plan == PL_IN ? 12 : 3);
        else if (d < reach + 6) p->plan = (uint8_t)(r < 42 ? PL_BIG : r < 60 ? PL_SWEEP : r < 74 ? PL_IN : r < 84 ? PL_B : PL_BACK), p->plan_t = (uint8_t)(p->plan == PL_BACK || p->plan == PL_IN ? 12 : 3);
        else if (d < 150) p->plan = (uint8_t)(r < 44 ? PL_IN : r < 58 ? PL_JUMP : r < 74 ? PL_A : r < 86 ? PL_B : PL_BACK), p->plan_t = (uint8_t)(p->plan == PL_IN || p->plan == PL_BACK ? 16 + fg_rand(14) : 3);
        else p->plan = (uint8_t)(r < 52 ? PL_IN : r < 82 ? (w->a == M_SHOT ? PL_A : PL_IN) : r < 92 ? PL_JUMP : p->huff < FULL ? PL_TAUNT : PL_IN), p->plan_t = (uint8_t)(p->plan == PL_IN ? 22 : 3);
    }
    switch (p->plan) {
    case PL_IN: in = fwd; if (d < 32) p->plan_t = 0; break;
    case PL_BACK: in = back; break;
    case PL_JUMP: in = IN_U | fwd; break;
    case PL_POKE: in = tap ? IN_LIGHT : 0; break;
    case PL_BIG: in = tap ? IN_HEAVY : 0; break;
    case PL_LOW: in = IN_D | (tap ? IN_LIGHT : 0); break;
    case PL_SWEEP: in = IN_D | (tap ? IN_HEAVY : 0); break;
    case PL_A: in = tap ? IN_SPECIAL : 0; break;
    case PL_B: in = fwd | (tap ? IN_SPECIAL : 0); break;
    case PL_GRAB: in = fwd | (tap ? IN_LIGHT : 0); break;
    case PL_DUCK: in = IN_D; break;
    case PL_TAUNT: case PL_HUGE: in = tap ? IN_HUFF : 0; break;
    default: break;
    }
    return in;
}

static void fg_step(int in0, int in1)
{
    fg.ticks++;
    if (fg.shake) fg.shake--;
    for (int i = 0; i < 2; i++) {
        struct man *p = &fg.m[i];
        if (p->shown > p->dignity) p->shown = (int16_t)(p->shown - ((p->shown - p->dignity) / 24 + 2) < p->dignity ? p->dignity : p->shown - ((p->shown - p->dignity) / 24 + 2));
    }
    if (fg.flash) { fg.flash--; return; }
    if (fg.stop) {                                      /* a moment to take it in; presses are kept */
        fg.stop--;
        int in[2] = { in0, in1 };
        for (int i = 0; i < 2; i++)
            if (!fg.m[i].kind) {
                int hit = in[i] & ~fg.m[i].was & IN_HIT;
                if (hit && fg.phase == R_FIGHT) fg.m[i].wants = (uint8_t)hit, fg.m[i].wants_t = 9;
                fg.m[i].was = (uint8_t)in[i];
            }
        return;
    }
    fg.t++;
    if (fg.phase == R_INTRO) {
        if (fg.t == 70) fg_said(SAY_GO), fg_sound(SO_BELL);
        if (fg.t >= 84) fg.phase = R_FIGHT, fg.t = 0;
    } else if (fg.phase == R_FIGHT && --fg.clock <= 0) {
        int a = fg.m[0].dignity * people[1].tough, b = fg.m[1].dignity * people[1].tough;
        fg_said(a == b ? SAY_DRAW : SAY_TIME), fg_sound(SO_BELL);
        round_over(a > b ? 0 : b > a ? 1 : -1);
    } else if (fg.phase == R_DONE) {
        for (int i = 0; i < 2; i++) {
            struct man *p = &fg.m[i];
            if (fg.t > 50 && idle(p)) become(p, i == fg.winner ? S_WIN : S_LOSE), p->vx = 0, p->low = 0;
        }
        if (fg.t == 60 && fg.winner >= 0) fg_sound(SO_CHEER);
        if (fg.t > 190) {
            int a = fg.wins[0], b = fg.wins[1];
            if (a >= fg.to_win || b >= fg.to_win || fg.round >= 6) {
                fg.champion = (int8_t)(a > b ? 0 : b > a ? 1 : fg_rand(2));
                fg.phase = R_OVER;
            } else {
                fg.round++;
                round_new();
            }
            return;
        }
    }
    if (fg.phase == R_OVER) return;
    if (fg.phase == R_DONE && fg.t < 40 && fg.ticks % 3) return;         /* slowly, so that nobody misses it */
    int first = (int)(fg.ticks & 1);                    /* neither is always first */
    man_step(first, first ? in1 : in0), man_step(!first, first ? in0 : in1);
    shots_step();
    apart();
    int to = fg_near((fg.m[0].x + fg.m[1].x) / 2 - 192 * Q, 0, (WIDE - 384) * Q);
    fg.cam += (to - fg.cam) / 8;
    for (int i = 0; i < 2; i++) fg.m[i].x = fg_near(fg.m[i].x, EDGE * Q, (WIDE - EDGE) * Q);
}
