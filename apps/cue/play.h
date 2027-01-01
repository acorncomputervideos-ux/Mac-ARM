#pragma once
/*
 * Playing it (original): whose turn it is, the cue, the power and the spin,
 * the score, and the page where a game is chosen. The program that includes
 * this shows the table its own way, with the view_ functions below.
 */
#include "apps/common/app.h"
#include "apps/common/nameplate.h"
#include "apps/cue/player.h"
#include "apps/cue/look.h"

static void view_scene(void);           /* the table and all on it */
static void view_press(int x, int y);   /* the button goes down on the table; is held; comes up */
static void view_drag(int x, int y);
static void view_release(int x, int y);
static void view_hover(int x, int y);
static void view_begin(void);           /* a new stroke is to be played */
static const char *const view_help;
static const int8_t *const view_kinds;  /* the games on offer, then -1 */
static const char *const view_name;

enum { P_TITLE, P_AIM, P_PULL, P_ROLL, P_WAIT, P_THINK, P_SHOW, P_END };
enum { FRIEND = PEOPLE, ALONE };        /* who else there is to play */
static struct { uint8_t kind, against, frames, noline, mute, cloth, spare[2]; uint16_t best; uint16_t won[PEOPLE], lost[PEOPLE]; } prefs;
static const uint32_t cloths[4] = { 0x1a8a4c, 0x1b7fb0, 0x8c1c30, 0x5a4a9c };       /* green, blue, claret, purple */
static uint32_t cloth(void) { return cloths[prefs.cloth & 3]; }
static int state = P_TITLE, since;      /* ticks in this state */
static struct shot aim;                 /* what is being lined up */
static int power, pull;                 /* of 1000; how far back the cue is, mm */
static bool holding, demo, replaying, placing;  /* holding: the power is being set */
static struct game before;              /* the last stroke, to see it again */
static struct shot before_shot;
static int32_t before_lie[BALLS][3][3];
static bool have_before;
static struct { int32_t x, y; int who, t, at; } sinking[6];     /* balls dropping into pockets */
static int loud[4];                     /* the noises of this tick */

static bool human(int turn) { return !demo && (turn == 0 || prefs.against >= FRIEND); }
static bool my_turn(void) { return human(g.turn) && !replaying; }
static int brain(void) { return demo ? 3 + g.turn : MIN(prefs.against, PEOPLE - 1); }
static int speed_of(int p) { return 130 + (int)((int64_t)p * p * (snooker() ? 6000 : 7000) / 1000000) + p * 9 / 10; }
static int power_of(int v)
{
    int p = 0;
    while (p < 1000 && speed_of(p) < v)
        p += 5;
    return p;
}
static void go(int s) { state = s, since = 0; app_dirty = true; }
static void keep(void) { app_save(view_name, &prefs, sizeof prefs); }

static void noise(int what, int32_t speed) { loud[what] = MAX(loud[what], (int)((int64_t)speed * STEPS / MM)); }
static void play_noises(void)
{
    if (state != P_TITLE) {
        if (loud[S_BALL] > 40)
            app_sound(loud[S_BALL] > 2000 ? 202 : loud[S_BALL] > 600 ? 201 : 200);
        if (loud[S_RAIL] > 250)
            app_sound(loud[S_RAIL] > 1500 ? 204 : 203);
        if (loud[S_POCKET])
            app_sound(205);
    }
    memset(loud, 0, sizeof loud);
}

/* ---- the course of a game ---- */
static void next_stroke(void)
{
    power = 350, pull = 30, holding = false;
    aim.side = aim.up = 0;
    placing = g.hand && my_turn();
    if (human(g.turn)) {                /* something to look at first: the easiest there is */
        int to = 0;
        chances(&g.k, &to);
        for (int i = 1; !to && i < g.k.n; i++)
            if (ball_on(i))
                to = i;
        const struct ball *c = &g.k.b[0];
        if (g.opening)                  /* the front of the pack; at snooker, the back corner on this side */
            to = 1;
        for (int i = 1; g.opening && snooker() && i < YELLOW; i++) {
            int32_t side = c->y < tb.h / 2 ? -1 : 1;
            if (g.k.b[i].on && g.k.b[i].y * side + g.k.b[i].x / 4 > g.k.b[to].y * side + g.k.b[to].x / 4)
                to = i;
        }
        const struct ball *b = &g.k.b[to];
        aim.a = q_angle(b->y - c->y, b->x - c->x);
        go(P_AIM);
    } else {
        think_begin(brain());
        go(P_THINK);
    }
    view_begin();
}
static void begin(int kind, int target, bool showing_off)
{
    demo = showing_off;
    replaying = have_before = false;
    ksnprintf(g.name[0], sizeof g.name[0], "%s", demo ? "Nan Pickles" : prefs.against == FRIEND ? "Player 1" : "You");
    ksnprintf(g.name[1], sizeof g.name[1], "%s", demo ? "Midnight Mick" : prefs.against == FRIEND ? "Player 2" : prefs.against == ALONE ? "Nobody" : people[prefs.against].name);
    g.starts = demo || prefs.against == ALONE ? 0 : (int8_t)q_rand(2);
    lie_anyhow();
    game_begin(kind, target);
    memset(sinking, 0, sizeof sinking);
    next_stroke();
}
static void to_title(void)
{
    begin(prefs.kind, 1, true);
    state = P_TITLE;
}

static void hit(void)                   /* the tip meets the ball */
{
    if (!replaying) {
        before = g, before_shot = aim;
        memcpy(before_lie, lie, sizeof lie);
        have_before = !demo;
    }
    g.may_pass = 0;
    strike(&g.k, aim.a, aim.v, aim.side, aim.up);
    if (!demo)
        app_sound(206);
    go(P_ROLL);
}
static void see_again(void)
{
    if (!have_before || (state != P_AIM && state != P_END && state != P_WAIT))
        return;
    static struct game now;
    static int32_t now_lie[BALLS][3][3];
    if (replaying)
        return;
    now = g;
    memcpy(now_lie, lie, sizeof lie);
    g = before, aim = before_shot;
    before = now, before_shot = aim;    /* what to come back to */
    memcpy(lie, before_lie, sizeof lie);
    memcpy(before_lie, now_lie, sizeof lie);
    replaying = true;
    placing = holding = false;
    power = power_of(aim.v), pull = 30 + power / 3;
    ksnprintf(g.say, sizeof g.say, "Again");
    g.more[0] = 0;
    go(P_SHOW);
}
static void end_again(void)
{
    static struct game now;
    static int32_t now_lie[BALLS][3][3];
    now = before;
    memcpy(now_lie, before_lie, sizeof lie);
    replaying = false;
    have_before = false;
    g = now;
    memcpy(lie, now_lie, sizeof lie);
    if (g.over)
        go(P_END);
    else
        next_stroke();
}
static void take_back(void)             /* practising alone: as it was before the stroke */
{
    if (!have_before || replaying || prefs.against != ALONE || (state != P_AIM && state != P_END))
        return;
    struct shot s = before_shot;
    g = before;
    memcpy(lie, before_lie, sizeof lie);
    have_before = false;
    next_stroke();
    aim = s;
    power = power_of(s.v);
    view_begin();
}
static void sink(void)                  /* those that have gone since the last look */
{
    static uint32_t seen;
    uint32_t down = state == P_ROLL ? g.k.down : 0;
    for (int i = 0; i < g.k.n; i++)
        if ((down & ~seen) >> i & 1) {
            int at = 0;
            for (int n = 1; n < 6; n++)
                if (sinking[n].t < sinking[at].t)
                    at = n;
            sinking[at].x = g.k.b[i].x, sinking[at].y = g.k.b[i].y;
            sinking[at].who = i, sinking[at].t = 20, sinking[at].at = g.k.b[i].pocket;
        }
    seen = down;
}
static void settled(void)
{
    if (replaying) {
        end_again();
        return;
    }
    int was = g.turn;
    game_settle();
    if (!demo && prefs.against == ALONE && !g.over) {   /* nobody else: it is always your turn */
        if (g.turn != was) {
            g.turn = 0;
            if (g.kind == G_EIGHT)
                g.group[0] = 0;
            ksnprintf(g.say, sizeof g.say, g.foul ? "That was a foul" : "");
        }
        g.may_pass = g.free_ball = 0;
    }
    if (!demo) {
        if (g.over && prefs.against < PEOPLE && g.match_over) {
            uint16_t *n = g.winner ? &prefs.lost[prefs.against] : &prefs.won[prefs.against];
            *n = (uint16_t)MIN(*n + 1, 9999);
        }
        if (snooker() && g.best[0] > prefs.best && prefs.against != FRIEND)
            prefs.best = (uint16_t)g.best[0];
#ifdef THIS_GAME
        if (g.over && g.match_over && g.winner == 0 && prefs.against < PEOPLE)
            trophy_won(0);
        if (snooker() && prefs.against != FRIEND) {
            trophy_if(prefs.best >= 30, 1), trophy_if(prefs.best >= 50, 2), trophy_if(prefs.best >= 100, 3);
            if (g.over && g.best[0])
                best_score(g.best[0]);
        }
        int beaten = 0;
        for (int i = 0; i < PEOPLE; i++)
            beaten += prefs.won[i] > 0;
        trophy_if(beaten == PEOPLE, 4);
#endif
        if (g.over)
            keep();
        if ((g.over && (g.winner == 0 || prefs.against >= FRIEND)) || (snooker() && g.brk >= 30 && g.brk / 10 != (g.brk - 7) / 10))
            app_sound(207);
    }
    go(P_WAIT);
}

static int32_t shortest(int32_t from, int32_t to) { return ((to - from + FULL * 3 / 2) & (FULL - 1)) - FULL / 2; }
static void play_tick(int n)            /* n ticks have gone by */
{
    static struct shot will;
    static int32_t from;
    since += n;
    for (int i = 0; i < 6; i++)
        if (sinking[i].t > 0)
            sinking[i].t -= n, app_dirty = true;
    switch (state) {
    case P_TITLE: case P_THINK:
        app_dirty = true;
        if (state == P_TITLE)
            break;
        for (int i = 0; i < 5; i++) {
            if (!think())
                continue;
            if (since < 25)
                break;
            if (mind.pass) {
                game_pass();
                next_stroke();
                return;
            }
            will = take_aim(brain());
            if (g.opening && !snooker())
                will.v = MIN(will.v, 7400);
            power = power_of(will.v);
            aim.side = will.side, aim.up = will.up, aim.v = will.v;
            from = aim.a;
            go(P_SHOW);
            break;
        }
        break;
    case P_SHOW: {                      /* the other lines it up; or the last stroke is shown again */
        enum { TURN = 45, BACK = 75 };
        app_dirty = true;
        if (!replaying) {
            int t = MIN(since, TURN), e = t * t * (3 * TURN - 2 * t) / (TURN * TURN);
            aim.a = from + (int32_t)((int64_t)shortest(from, will.a) * e / TURN);
        }
        pull = since < TURN ? 30 : 30 + MIN(since - TURN, 30) * power / 3 / 30;
        if (since > BACK)
            go(P_PULL);
        break;
    }
    case P_PULL:                        /* the cue comes through */
        pull -= n * (12 + power / 14);
        app_dirty = true;
        if (pull <= 0) {
            pull = 0;
            hit();
        }
        break;
    case P_AIM:
        if (holding)
            app_dirty = true;
        break;
    case P_ROLL:
        app_dirty = true;
        q_noise = noise;
        for (int i = 0; i < n * STEPS / 60 && !still(&g.k); i++) {
            step(&g.k);
            lie_roll(&g.k);
        }
        sink();
        play_noises();
        if (still(&g.k)) {
            if (since > 20)
                settled();
        }
        break;
    case P_WAIT:
        sink();
        if (since > (g.foul ? 100 : 35))
            g.over ? go(P_END) : next_stroke();
        break;
    case P_END:
        if (demo && since > 200)
            begin(prefs.kind, 1, true);
        break;
    }
}
static void play_now(void)              /* the player lets go */
{
    if (state != P_AIM || !my_turn())
        return;
    holding = placing = false;
    g.hand = 0;
    aim.v = speed_of(power);
    go(P_PULL);
}
static void turn_aim(int32_t by)
{
    if (state == P_AIM && my_turn()) {
        aim.a = (aim.a + by) & (FULL - 1);
        app_dirty = true;
    }
}
static void turn_spin(int side, int up)
{
    if (state != P_AIM || !my_turn())
        return;
    int s = aim.side + side, u = aim.up + up, d = (int)q_root((uint64_t)(s * s + u * u));
    if (d > 128)
        s = s * 128 / d, u = u * 128 / d;
    aim.side = s, aim.up = u;
    app_dirty = true;
}

/* Where the cue ball goes if struck so: how far before it meets something, and what. */
static int32_t way_ahead(int32_t a, int *what)
{
    const struct ball *c = &g.k.b[0];
    int64_t nx = q_cos(a), ny = q_sin(a), best = 4ll * tb.w, two = 2ll * tb.r;
    *what = 0;
    for (int i = 1; i < g.k.n; i++) {
        if (!g.k.b[i].on)
            continue;
        int64_t ox = g.k.b[i].x - c->x, oy = g.k.b[i].y - c->y, on = (ox * nx + oy * ny) >> 30, off = (ox * ny - oy * nx) >> 30;
        if (on <= 0 || q_abs(off) >= two)
            continue;
        int64_t d = on - q_root((uint64_t)(two * two - off * off));
        if (d < best)
            best = MAX(d, 0), *what = i;
    }
    for (int axis = 0; axis < 2; axis++) {
        int64_t n = axis ? ny : nx, p = axis ? c->y : c->x, end = (axis ? tb.h : tb.w) - tb.r;
        if (q_abs(n) < 1000)
            continue;
        int64_t d = ((n > 0 ? end - p : p - tb.r) << 30) / q_abs(n);
        if (d < best)
            best = MAX(d, 0), *what = 0;
    }
    return (int32_t)best;
}

/* ---- what is written round it, and pressed ---- */
enum { H_KIND = 10, H_WHO = 20, H_FRAMES = 40, H_PLAY = 50, H_SPIN, H_POWER, H_PASS, H_AGAIN, H_NEXT, H_LEAVE };
enum { HUD = 76 };
static struct hot { int id, x, y, w, h; } hots[40];
static int nhots, pressed_on;
static void hot(int id, int x, int y, int w, int h)
{
    if (nhots < (int)ARRAY_SIZE(hots))
        hots[nhots++] = (struct hot){ id, x, y, w, h };
}
static void veil(int x, int y, int w, int h, int r, uint32_t c, int alpha)
{
    cv_begin();
    cv_round(x * 16, y * 16, w * 16, h * 16, r * 16);
    cv_fill_at(c, c, alpha, 0, 0);
}
static void chip(int id, int x, int y, int w, int h, const char *s, bool on)
{
    veil(x, y, w, h, 7, on ? 0xf0c050 : 0x0c1420, on ? 255 : 150);
    cv_font(kFontSans, 12, bold);
    cv_centre(x + w / 2, y + h / 2 + 5, s, on ? 0x2a1c08 : 0xf0ece0);
    hot(id, x, y, w, h);
}
static void spin_ball(int x, int y, int r)
{
    cv_disc(x, y, r + 2, 0x101820, 0x101820);
    cv_disc(x, y, r, 0xfffdf4, 0xc8c0a8);
    cv_rect(x - r + 3, y, 2 * r - 5, 1, 0xb0a890);
    cv_rect(x, y - r + 3, 1, 2 * r - 5, 0xb0a890);
    cv_disc(x + aim.side * r / 180, y - aim.up * r / 180, 5, 0xe04040, 0xa01c20);
}
static void draw_score(int p, int x, int y, int w)
{
    char s[48];
    bool on = g.turn == p && state != P_END;
    if (prefs.against == ALONE && !demo && p)
        return;
    veil(x, y, w, HUD - 12, 9, on ? 0x2c4a6c : 0x1c2838, on ? 225 : 190);
    if (on)
        veil(x, y + 8, 4, HUD - 28, 2, 0xf0c050, 255);
    cv_font(kFontSans, 14, bold);
    cv_text(x + 14, y + 22, g.name[p], 0xffffff);
    if (g.target > 1) {
        ksnprintf(s, sizeof s, "%d", g.frames[p]);
        cv_font(kFontSans, 12, bold);
        veil(x + w - 34, y + 8, 24, 18, 5, 0xf0c050, 255);
        cv_centre(x + w - 22, y + 21, s, 0x2a1c08);
    }
    if (snooker()) {
        ksnprintf(s, sizeof s, "%d", g.score[p]);
        cv_font(kFontSans, 24, bold);
        cv_text(x + 14, y + 52, s, 0xffe8a0);
        int at = x + 24 + cv_width(s);
        cv_font(kFontSans, 12, 0);
        if (on && g.brk)
            ksnprintf(s, sizeof s, "break %d", g.brk);
        else if (g.best[p] > 9)
            ksnprintf(s, sizeof s, "best %d", g.best[p]);
        else
            s[0] = 0;
        cv_text(at, y + 50, s, 0xc8d4e0);
        return;
    }
    int n = 0;
    facing = true;
    for (int i = 1; i < g.k.n; i++) {   /* what is still to go down */
        bool mine = g.kind == G_NINE ? !p : g.group[p] && (in_group(i, g.group[p]) || i == 8);
        if (mine && g.k.b[i].on)
            ball_draw((x + 24 + n++ * 25) * 16, (y + 44) * 16, 11 * 16, i, &from_above, cloth(), 256);
    }
    facing = false;
    cv_font(kFontSans, 12, 0);
    if (g.kind == G_EIGHT && !g.group[p])
        cv_text(x + 14, y + 48, "either kind", 0xc8d4e0);
    if (g.kind == G_NINE && p)
        cv_text(x + 14, y + 48, "lowest number first", 0xc8d4e0);
}
static void draw_hud(void)
{
    int w = cv->w, h = cv->h, y = h - HUD + 4, side = MIN(w / 4 + 10, 262);
    char s[64];
    draw_score(0, 10, y, side);
    draw_score(1, w - 10 - side, y, side);
    cv_font(kFontSans, 18, bold);
    if (h > 0 && view_kinds[0] == G_SNOOKER)    /* the table is behind it */
        veil(side + 20, y, w - 2 * side - 40, HUD - 12, 9, 0x101820, 150);
    const char *say = state == P_THINK && since > 20 ? "Thinking..." : g.say;
    cv_centre(w / 2, y + 24, say, g.foul && state != P_THINK ? 0xffb0a0 : 0xffffff);
    cv_font(kFontSans, 12, 0);
    const char *more = g.more;
    if (state == P_AIM && my_turn() && !replaying) {
        if (placing) {
            more = snooker() ? "Put the cue ball in the D, then play" : g.hand == 2 ? "Put the cue ball behind the line, then play" : "Put the cue ball where you like, then play";
        } else if (!g.foul && snooker()) {
            if (g.phase == ON_LAST)
                ksnprintf(s, sizeof s, "The %s is on.  %d left on the table", colour_name[g.last - YELLOW], points_left());
            else
                ksnprintf(s, sizeof s, g.phase == ON_RED ? "A red is on.  %d left on the table" : "Any colour is on.  %d left on the table", points_left());
            more = s;
        } else if (!more[0] && g.kind == G_EIGHT && g.group[g.turn]) {
            more = ball_on(8) ? "The eight, to win" : g.group[g.turn] == 1 ? "You have 1 to 7" : "You have the stripes";
        }
    }
    cv_centre(w / 2, y + 44, more, 0xd8e0e8);
    if (!my_turn() || state != P_AIM)
        return;
    if (g.may_pass)
        chip(H_PASS, w / 2 - 105, y - 34, 210, 26, "Make them play again instead", false);
    int px = w - 52;                    /* the side: spin and power */
    spin_ball(w - 40, 44, 27);
    hot(H_SPIN, w - 74, 10, 68, 68);
    int top = 92, tall = y - 24 - top;
    veil(px, top, 24, tall, 8, 0x0c1420, 190);
    int fill = (tall - 8) * power / 1000;
    if (fill > 6) {
        cv_begin();
        cv_round((px + 4) * 16, (top + 4) * 16, 16 * 16, fill * 16, 6 * 16);
        cv_fill(0x58c868, power > 700 ? 0xe84830 : power > 350 ? 0xf0b030 : 0xb8d050);
    }
    veil(px - 3, top + 2 + fill, 30, 5, 2, 0xffffff, 255);
    hot(H_POWER, px - 14, top - 6, 52, tall + 12);
}
static void draw_title(void)
{
    int w = cv->w, h = cv->h, pw = 600, x = (w - pw) / 2, y = MAX((h - 440) / 2, 20);
    char s[64];
    veil(x - 12, y - 6, pw + 24, prefs.best ? 440 : 412, 16, 0x081018, 165);
    cv_name(w / 2, y + 8);
    cv_font(kFontSans, 12, 0);
    cv_centre(w / 2, y + 80, "\xa9 2026 Indigo Computers", 0xe8e4d8);
    static const char *const kinds[] = { "Snooker", "Six Reds", "Eight Ball", "Nine Ball" };
    int n = 0;
    while (view_kinds[n] >= 0)
        n++;
    y += 96;
    cv_font(kFontSans, 12, bold);
    int cw = (pw - (n - 1) * 8) / n;
    for (int i = 0; i < n; i++)
        chip(H_KIND + view_kinds[i], x + i * (cw + 8), y, cw, 34, kinds[view_kinds[i]], prefs.kind == view_kinds[i]);
    y += 46;
    for (int i = 0; i < PEOPLE + 2; i++) {      /* who to play */
        int cx = x + i % 2 * (pw / 2 + 4), cy = y + i / 2 * 52, bw = pw / 2 - 4;
        bool on = prefs.against == i;
        veil(cx, cy, bw, 46, 8, on ? 0xf0c050 : 0x0c1420, on ? 255 : 150);
        cv_font(kFontSans, 14, bold);
        cv_text(cx + 12, cy + 19, i == FRIEND ? "A friend" : i == ALONE ? "Practise alone" : people[i].name, on ? 0x2a1c08 : 0xffffff);
        cv_font(kFontSans, 12, 0);
        cv_text(cx + 12, cy + 36, i == FRIEND ? "Two of you, turn about" : i == ALONE ? "Command-Z takes a stroke back" : people[i].about, on ? 0x5a4010 : 0xb8c4d0);
        if (i < PEOPLE) {
            if (prefs.won[i] || prefs.lost[i]) {
                ksnprintf(s, sizeof s, "%d-%d", prefs.won[i], prefs.lost[i]);
                cv_text(cx + bw - 12 - cv_width(s), cy + 19, s, on ? 0x5a4010 : 0xf0c050);
            }
            for (int k = 0; k <= i; k++)
                cv_disc(cx + bw - 16 - k * 10, cy + 32, 3, on ? 0x6a4810 : 0xf0c050, on ? 0x6a4810 : 0xc89030);
        }
        hot(H_WHO + i, cx, cy, bw, 46);
    }
    y += 4 * 52 + 6;
    static const uint8_t many[] = { 1, 3, 5, 9 };
    for (int i = 0; i < 4; i++) {
        ksnprintf(s, sizeof s, many[i] == 1 ? "One frame" : "Best of %d", many[i]);
        chip(H_FRAMES + i, x + i * 100, y, 92, 34, s, prefs.frames == i);
    }
    chip(H_PLAY, x + pw - 184, y, 184, 34, "Play", true);
    if (prefs.best) {
        ksnprintf(s, sizeof s, "Your best break: %d", prefs.best);
        cv_font(kFontSans, 12, 0);
        cv_centre(w / 2, y + 54, s, 0xd8e0e8);
    }
}
static void draw_end(void)
{
    int w = cv->w, h = cv->h, x = w / 2 - 170, y = h / 2 - 90;
    char s[64];
    veil(x, y, 340, 170, 14, 0x081018, 215);
    cv_font(kFontSans, 24, bold);
    cv_centre(w / 2, y + 42, g.say, 0xf4d078);
    cv_font(kFontSans, 14, 0);
    cv_centre(w / 2, y + 68, g.more, 0xffffff);
    if (g.target > 1) {
        ksnprintf(s, sizeof s, "Frames: %d to %d", g.frames[0], g.frames[1]);
        cv_centre(w / 2, y + 92, s, 0xd8e0e8);
    }
    chip(H_NEXT, x + 20, y + 116, 146, 34, g.match_over || prefs.against == ALONE ? "Play again" : "Next frame", true);
    chip(H_LEAVE, x + 174, y + 116, 146, 34, "Leave the table", false);
}
static void play_draw(void)
{
    nhots = 0;
    view_scene();
    if (state == P_TITLE || (demo && !replaying)) {
        draw_title();
        return;
    }
    draw_hud();
    if (state == P_END)
        draw_end();
}

/* ---- the pointer ---- */
static void set_spin(int x, int y)
{
    aim.side = aim.up = 0;
    turn_spin((x - (cv->w - 40)) * 180 / 27, (44 - y) * 180 / 27);
}
static void do_hot(int id)
{
    if (id >= H_KIND && id < H_KIND + G_KINDS) {
        prefs.kind = (uint8_t)(id - H_KIND);
        begin(prefs.kind, 1, true);
    } else if (id >= H_WHO && id < H_WHO + PEOPLE + 2) {
        prefs.against = (uint8_t)(id - H_WHO);
    } else if (id >= H_FRAMES && id < H_FRAMES + 4) {
        prefs.frames = (uint8_t)(id - H_FRAMES);
    } else if (id == H_PLAY || (id == H_NEXT && (g.match_over || prefs.against == ALONE))) {
        keep();
        begin(prefs.kind, (const int[]){ 1, 2, 3, 5 }[prefs.frames & 3], false);
    } else if (id == H_NEXT) {
        frame_begin();
        next_stroke();
    } else if (id == H_LEAVE) {
        keep();
        to_title();
    } else if (id == H_PASS) {
        game_pass();
        next_stroke();
    }
    app_dirty = true;
}
static void play_press(int x, int y)
{
    pressed_on = -1;
    for (int i = 0; i < nhots; i++)
        if (x >= hots[i].x && y >= hots[i].y && x < hots[i].x + hots[i].w && y < hots[i].y + hots[i].h)
            pressed_on = hots[i].id;
    if (pressed_on == H_SPIN) {
        set_spin(x, y);
    } else if (pressed_on == H_POWER) {
        holding = true;
        power = 0, pull = 30;
    } else if (pressed_on >= 0) {
        app_sound(200);
        do_hot(pressed_on);
    } else if (!demo) {
        view_press(x, y);
    }
}
static void play_drag(int x, int y)
{
    if (pressed_on == H_SPIN) {
        set_spin(x, y);
    } else if (pressed_on == H_POWER) {
        int top = 96, tall = cv->h - HUD + 4 - 24 - top;
        power = MAX(0, MIN(1000, (y - top) * 1000 / MAX(tall, 1)));
        pull = 30 + power / 3;
        app_dirty = true;
    } else if (pressed_on < 0 && !demo) {
        view_drag(x, y);
    }
}
static void play_release(int x, int y)
{
    int was = pressed_on;
    pressed_on = -2;
    if (was == H_POWER) {
        if (power > 15)
            play_now();
        else
            holding = false, power = 350, pull = 30, app_dirty = true;
    } else if (was == -1 && !demo) {
        view_release(x, y);
    }
}

/* Space held: the power climbs; let go, and it is played. */
static bool key_down(const KeyMap k, int code) { return ((const uint8_t *)k)[code >> 3] >> (code & 7) & 1; }
static void play_keys(int n)
{
    static bool space;
    static int held, up;
    KeyMap k;
    GetKeys(k);
    if (state != P_AIM || !my_turn() || key_down(k, 0x37)) {
        space = false;
        held = 0;
        return;
    }
    bool now = key_down(k, 0x31);
    if (now && !space) {
        holding = true, power = 0, up = 1;
    } else if (now && holding) {
        power += n * 9 * up;
        if (power >= 1000)
            power = 1000, up = -1;
        else if (power <= 0)
            power = 0, up = 1;
        pull = 30 + power / 3;
    } else if (space && !now && holding) {
        space = false;
        if (power > 15)
            play_now();
        return;
    }
    space = now;
    int turn = key_down(k, 0x7b) - key_down(k, 0x7c), spin = key_down(k, 0x02) - key_down(k, 0x00), lift = key_down(k, 0x0d) - key_down(k, 0x01);      /* the arrows; W A S D */
    held = turn ? held + n : 0;
    if (turn)
        turn_aim(turn * (held < 25 ? FULL / 36000 : held < 70 ? FULL / 7200 : FULL / 1200) * n * (snooker() ? 1 : 2));
    if (spin || lift)
        turn_spin(spin * 2 * n, lift * 2 * n);
}

static void tell(const char *s)
{
    Str255 t;
    t[0] = (uint8_t)MIN(strlen(s), 255u);
    memcpy(t + 1, s, t[0]);
    ParamText(t, NULL, NULL, NULL);
    Alert(129, NULL);
}
static void play_start(void)
{
    q_seed = (uint32_t)TickCount() * 2654435761u | 1;
    if (app_load(view_name, &prefs, sizeof prefs) != (int32_t)sizeof prefs || prefs.against > ALONE || prefs.frames > 3) {
        memset(&prefs, 0, sizeof prefs);
        prefs.kind = (uint8_t)view_kinds[0];
        prefs.against = 1;
    }
    bool ok = false;
    for (int i = 0; view_kinds[i] >= 0; i++)
        ok |= view_kinds[i] == prefs.kind;
    if (!ok)
        prefs.kind = (uint8_t)view_kinds[0];
    app_mute = prefs.mute;
    to_title();
}
/* A menu's item, by what it does. */
enum { D_NEW, D_GIVE, D_AGAIN, D_BACK, D_LINES, D_SOUND, D_HOW, D_QUIT, D_CLOTH };
static void play_do(int what)
{
    switch (what) {
    case D_NEW: keep(); to_title(); break;
    case D_GIVE:
        if (!demo && !g.over && !replaying && state == P_AIM) {
            if (prefs.against == ALONE) {
                to_title();
                break;
            }
            game_give_up();
            go(P_END);
        }
        break;
    case D_AGAIN: see_again(); break;
    case D_BACK: take_back(); break;
    case D_LINES: prefs.noline = !prefs.noline; keep(); break;
    case D_SOUND: app_mute = !app_mute; prefs.mute = app_mute; keep(); break;
    case D_HOW: tell(view_help); break;
    case D_QUIT: app_quit = true; break;
    default: prefs.cloth = (uint8_t)(what - D_CLOTH) & 3; keep(); break;
    }
    app_dirty = true;
}
