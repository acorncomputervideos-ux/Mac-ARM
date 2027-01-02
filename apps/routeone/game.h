#pragma once
/*
 * Route One, the game round the football (original; docs/ROUTEONE.md): the
 * name of it, its menus, a summer tournament, the goal again, slowly, and
 * what the paper said. No window here and no loudspeaker: the program has
 * those, and the test does without.
 */
#include "apps/routeone/view.h"
#include "apps/routeone/voices.gen.h"
#include "apps/routeone/words.h"

enum { IN_BACK = 256, IN_PAUSE = 512, IN_OK = IN_PASS | IN_SHOOT };
enum { S_TITLE, S_MENU, S_TEAMS, S_LINEUP, S_PLAY, S_PAPER, S_TABLES, S_KNOCK, S_CUP, S_OPTIONS, S_HOW };
enum { G_FRIENDLY, G_TWO, G_CUP_, G_PENS, G_DEMO };
enum { UI_MOVE = 220, UI_OK, UI_BACK, UI_CLAP, UI_SONG };
enum { MUSIC_NONE, MUSIC_TITLE, MUSIC_MENU, MUSIC_CUP };
#define ROUTE_MAGIC 0x524f5531
static struct prefs {
    uint32_t magic;
    uint8_t level, length, weather, no_offside, no_music, no_sound, team, other;
    uint8_t cup_on, stage, field[16], dates, cups, no_talk;
    int8_t res[24][2], ko[7][2], kp[7][2];      /* -1: not played yet; penalties, or -1 */
    uint16_t won, lost, drawn, scored;
} prefs;
static struct {
    int screen, pick, t, idle, kind, home, away, done, side, step, paused, pausepick, again, photo_t, paper, ended, how_page;
    int match, shape_shown, met_cat, demo_big;
    bool quit;
} GM;
static uint16_t held_[2];
static char caption[96];
static int caption_t, shout_t;
static const char *shout;
static uint32_t dice = 1;
static int roll(int n) { dice = dice * 1664525u + 1013904223u; return n > 0 ? (int)((dice >> 10) % (uint32_t)n) : 0; }
static void play_sound(int id);
static void play_music(int id);
static void rumble(int much, int time);
static void keep(void);
static void prize(int n);
static void speak(int clip);                    /* the man with the microphone: a V_, at once; -1: hush */
static void sing(int song);                     /* the terraces: a T_, at once; -1: stop */

/* ---- the picture for the paper, and the goal once more ---- */
enum { PHOTO_W = 132, PHOTO_H = 88, TAPE = 300 };
static uint8_t photo[PHOTO_H][PHOTO_W];
static bool photo_ready;
static uint8_t tape[TAPE][sizeof so];
static int tape_at, tape_n, play_at, play_to, slow;
static uint8_t now_[sizeof so];
static void take_photo(void)
{
    const struct man *m = &so.m[so.scorer < 0 ? 0 : so.scorer];
    bool him = so.phase == PH_GOAL;
    int bx = him ? m->x : so.b.x, by = him ? m->y : so.b.y;
    int x0 = so_clip(see_x(bx, by) - PHOTO_W / 2, 0, vw - PHOTO_W), y0 = so_clip(see_y(bx, by) - PHOTO_H * 3 / 5 - 8, 0, vh - PHOTO_H);
    for (int y = 0; y < PHOTO_H; y++)
        for (int x = 0; x < PHOTO_W; x++) {
            uint32_t c = scr[y0 + y][x0 + x];
            photo[y][x] = (uint8_t)((part(c, 16) * 3 + part(c, 8) * 5 + part(c, 0) * 2) / 10);
        }
    photo_ready = true;
}

/* ---- what the football says ---- */
static void so_sound(int id)
{
    if (GM.again) return;
    play_sound(id);
    if (id == SO_ROAR) noise_ = 256;
    else if (id == SO_OOH) noise_ = so_max(noise_, 200);
    if (id == SO_POST) rumble(160, 8);
    else if (id == SO_TACKLE) rumble(110, 6);
    else if (id == SO_HARD) rumble(60, 4);
}
static void fill_in(char *t, int room, const char *s, const char *who, const char *us, const char *them)
{
    t[0] = 0;
    for (; *s; s++) {
        char one[2] = { *s, 0 };
        add_to(t, *s == '$' ? who : *s == '@' ? us : *s == '#' ? them : one, room);
    }
}

/* ---- the man with the microphone, and the terraces ---- */
static struct { int t, rank, next, next_rank, wait, last[2], sung, gap, song, quiet; } hear_;
static void hush(void) { if (hear_.t > 0) speak(-1); if (hear_.sung > 0) sing(-1); memset(&hear_, 0, sizeof hear_); hear_.next = hear_.song = hear_.last[0] = hear_.last[1] = -1, hear_.gap = 300; }
static const struct clip *remark(int what, int side, int wait)  /* something to say about it, or 0 */
{
    const struct clip *pick = 0;
    int n = 0;
    if (prefs.no_talk || prefs.no_sound || GM.kind == G_DEMO) return 0;
    for (unsigned i = 0; i < sizeof clips_ / sizeof *clips_; i++) {
        const struct clip *c = &clips_[i];
        if (c->what != what || (c->whose == DUN && (side < 0 || sides_team[side]))) continue;
        int w = c->v == hear_.last[0] || c->v == hear_.last[1] ? 1 : c->whose == DUN ? 16 : 8;
        n += w;
        if (roll(n) < w) pick = c;
    }
    if (!pick || (hear_.t > 20 && hear_.rank >= pick->rank) || (hear_.next >= 0 && hear_.next_rank >= pick->rank)) return 0;
    hear_.next = pick->v, hear_.next_rank = pick->rank, hear_.wait = wait;
    return pick;
}
static void song(int i)
{
    static const char *const words_[] = { 0, 0, 0, 0, "\"Dunferm-line! Dunferm-line!\"", "\"We want pies! We want pies!\"", "\"Are you blind, ref?\"" };
    hear_.song = i, hear_.sung = t_len[i], sing(i);
    if (words_[i] && caption_t <= 0 && GM.kind != G_DEMO) copy_to(caption, words_[i], sizeof caption), caption_t = 150;
}
static void hear_step(void)                     /* sixty times a second while there is a match */
{
    if (hear_.t > 0) hear_.t--; else hear_.rank = 0;
    if (hear_.next >= 0 && --hear_.wait <= 0) {
        int v = hear_.next;
        hear_.last[1] = hear_.last[0], hear_.last[0] = v;
        hear_.rank = hear_.next_rank, hear_.t = v_len[v] + 12, hear_.next = -1;
        speak(v);
    }
    if (hear_.quiet > 0) hear_.quiet--;
    if (hear_.sung > 0) { if (!--hear_.sung) hear_.gap = 420 + roll(900), hear_.song = -1; return; }
    if (so.phase == PH_GOAL || so.phase == PH_OVER || so.phase == PH_CAT || so.phase == PH_SHOOTOUT || GM.again || --hear_.gap > 0) return;
    int pool[10], n = 0, ahead_ = so.s[0].score - so.s[1].score;
    bool dun = !sides_team[0] || !sides_team[1];
    static int was = -1;
    pool[n++] = T_SAINTS, pool[n++] = T_OHS, pool[n++] = T_CLAPS, pool[n++] = T_PIES;
    if (dun) pool[n++] = T_STRIPES, pool[n++] = T_STRIPES;
    if (so.half & 1 && so.clock > so.half_len * 2 / 3 && ahead_) pool[n++] = T_SYNE, pool[n++] = T_SYNE;    /* it is in the bag */
    int k = pool[roll(n)];
    if (k == was) k = pool[roll(n)];
    was = k, song(k);
}
static void said_so(int what, int side, int who);
static void so_said(int what, int side, int who)
{
    if (GM.again) return;
    if (so.chip && (what == SAY_GOAL || what == SAY_IN)) so.chip = 0, said_so(what, side, who), what = SAY_CHIP;
    else if (so.chip && (what == SAY_MISSED || (what == SAY_SAVE && so.phase != PH_SHOOTOUT))) so.chip = 0, said_so(what, side, who), who = so.taker >= 0 ? so.taker : who, side = team_of(who), what = SAY_CHIPPED;
    else if (what == SAY_SAVE && so.phase == PH_SHOOTOUT) { hear_.quiet = 90; return; }      /* (its result says so) */
    else if (what == SAY_MISSED && hear_.quiet) said_so(SAY_MISSED, side, who), what = SAY_STOPPED, side = !side, who = side * 11;
    said_so(what, side, who);
}
static void said_so(int what, int side, int who)
{
    int n = 0, want;
    if (what == SAY_TACKLE && (roll(5) || caption_t > 0)) return;
    if (what == SAY_CAT) GM.met_cat = 1, prize(6);
    shout = what == SAY_GOAL ? "GOAL!" : what == SAY_OWN ? "OWN GOAL!" : what == SAY_PEN ? "PENALTY!" : what == SAY_RED ? "RED CARD!" : what == SAY_HALF ? "HALF TIME" : what == SAY_FULL ? "FULL TIME" : what == SAY_EXTRA ? "EXTRA TIME" : what == SAY_SHOOTOUT ? "SHOOT-OUT" : what == SAY_IN ? "SCORED!" : what == SAY_MISSED ? "MISSED!" : what == SAY_OFFSIDE ? "OFFSIDE" : 0;
    if (shout) shout_t = what == SAY_GOAL || what == SAY_OWN ? 190 : 100;
    if (what == SAY_GOAL && side == 0 && GM.kind != G_DEMO && human(0)) { prize(0); prefs.scored++; if (so.s[0].score >= 5) prize(4); }
    if (what == SAY_GOAL || what == SAY_OWN || what == SAY_PEN || what == SAY_HALF || what == SAY_FULL || what == SAY_EXTRA || what == SAY_SHOOTOUT) { if (hear_.sung > 0) sing(-1); hear_.sung = 0, hear_.song = -1, hear_.gap = 150 + roll(200); }
    else if ((what == SAY_FOUL || what == SAY_YELLOW || what == SAY_OFFSIDE) && hear_.sung <= 0 && GM.kind != G_DEMO && !roll(3)) hear_.gap = 1 << 20, song(T_REF);
    const struct clip *c = remark(what == SAY_WIDE && so.b.z > GOAL_H && so_abs(so.b.y - MID) < GOAL_W + 200 * Q ? SAY_OVER : what, side, what == SAY_GOAL || what == SAY_OWN ? 26 : 14);
    const char *line = c ? c->line : 0;
    for (unsigned i = 0; i < sizeof lines_ / sizeof *lines_; i++) n += lines_[i].what == what;
    if (line) n = 1;
    if (!n) return;
    want = roll(n);
    for (unsigned i = 0; i < sizeof lines_ / sizeof *lines_; i++) {
        if (!line && (lines_[i].what != what || want--)) continue;
        int s = side < 0 ? 0 : side;
        fill_in(caption, sizeof caption, line ? line : lines_[i].line, who < 0 ? "" : teams[sides_team[team_of(who)]].men[who % 11], teams[sides_team[s]].name, teams[sides_team[!s]].name);
        caption_t = 200;
        return;
    }
}

/* ---- a match ---- */
static const uint8_t halves[4] = { 60, 90, 150, 240 };
static const char *const half_name[4] = { "2 minutes", "3 minutes", "5 minutes", "8 minutes" };
static void side_set(int s, int t, int pad)
{
    const struct team *k = &teams[t];
    so.s[s].pace = k->rate[0], so.s[s].skill = k->rate[1], so.s[s].shot = k->rate[2], so.s[s].tackle = k->rate[3], so.s[s].keeper = k->rate[4], so.s[s].pad = (int8_t)pad;
}
static void music_off(void) { play_music(MUSIC_NONE); }
static void begin_match(void)
{
    bool cup = GM.kind == G_CUP_, pens = GM.kind == G_PENS, demo = GM.kind == G_DEMO;
    side_set(0, GM.home, demo ? -1 : 0), side_set(1, GM.away, GM.kind == G_TWO ? 1 : -1);
    weather = demo ? roll(5) ? SUN : SNOW : prefs.weather == 3 ? (roll(3) ? SUN : roll(2) ? RAIN : SNOW) : prefs.weather;
    so.wet = weather != SUN;
    GM.again = 0;
    so_new((uint32_t)roll(1 << 20) + dice, pens ? 60 : halves[demo ? 1 : prefs.length], demo ? 2 : prefs.level, !prefs.no_offside, pens || (cup && prefs.stage > 2));
    dress_all(GM.home, GM.away);
    linesman[0].x = linesman[1].x = 0;
    if (pens) so.turn = (uint8_t)roll(2), next_penalty();
    hush();
    noise_ = 120, caption_t = shout_t = 0, photo_ready = false, tape_n = tape_at = 0, held_[0] = held_[1] = IN_PASS | IN_SHOOT | IN_LOB;
    so.were[0] = so.were[1] = 255;
    GM.screen = S_PLAY, GM.paused = 0, GM.t = 0, GM.ended = 0, GM.met_cat = 0;
    follow(true);
    if (!pens) remark(SAY_KICKOFF, -1, 50);
    if (!demo) music_off();
    play_sound(SO_WHISTLE);
}
static int result_kind(void)                    /* for side 0: see words.h */
{
    int a = so.s[0].score, b = so.s[1].score;
    if (a == b && so.s[0].pens) return so.champion == 0 ? 5 : 6;
    return a > b + 2 ? 0 : a > b ? 1 : a == b ? 2 : b > a + 2 ? 4 : 3;
}

/* ---- the summer tournament: four groups of four, then the last eight ---- */
static const uint8_t pairs_[3][2][2] = { { { 0, 1 }, { 2, 3 } }, { { 2, 0 }, { 3, 1 } }, { { 3, 0 }, { 1, 2 } } };
static void simulate(int a, int b, bool must, int8_t *r, int8_t *p)
{
    int sa = 0, sb = 0, n[2] = { 0, 0 };
    for (int i = 0; i < 5; i++) sa += teams[a].rate[i], sb += teams[b].rate[i];
    for (int i = 0; i < 7; i++) n[0] += roll(100) < 16 + (sa - sb) * 3 / 2, n[1] += roll(100) < 16 + (sb - sa) * 3 / 2;
    r[0] = (int8_t)n[0], r[1] = (int8_t)n[1];
    if (must && n[0] == n[1]) { int w = roll(2); p[w] = (int8_t)(3 + roll(3)), p[!w] = (int8_t)(p[w] - 1 - roll(2)); }
}
static void cup_new(int mine)
{
    uint8_t all[TEAMS];
    int n = 0;
    prefs.team = (uint8_t)mine;
    for (int i = 0; i < TEAMS; i++) if (i != mine) all[n++] = (uint8_t)i;
    for (int i = n - 1; i > 0; i--) { int j = roll(i + 1); uint8_t q = all[i]; all[i] = all[j], all[j] = q; }
    for (int i = 0; i < 16; i++) prefs.field[i] = i ? all[i - 1] : (uint8_t)mine;
    memset(prefs.res, -1, sizeof prefs.res), memset(prefs.ko, -1, sizeof prefs.ko), memset(prefs.kp, -1, sizeof prefs.kp);
    prefs.cup_on = 1, prefs.stage = 0;
    keep();
}
struct row { uint8_t who, played, won, drew, lost; int8_t scored, let, points; };
static void table(int g, struct row r[4])       /* in order */
{
    for (int i = 0; i < 4; i++) r[i] = (struct row){ .who = (uint8_t)i };
    for (int d = 0; d < 3; d++) for (int m = 0; m < 2; m++) {
        const int8_t *q = prefs.res[g * 6 + d * 2 + m];
        if (q[0] < 0) continue;
        for (int s = 0; s < 2; s++) {
            struct row *t = &r[pairs_[d][m][s]];
            int a = q[s], b = q[!s];
            t->played++, t->scored = (int8_t)(t->scored + a), t->let = (int8_t)(t->let + b), t->won += a > b, t->drew += a == b, t->lost += a < b, t->points = (int8_t)(t->points + (a > b ? 3 : a == b));
        }
    }
    for (int i = 1; i < 4; i++) for (int j = i; j > 0; j--) {
        int a = r[j].points * 10000 + (r[j].scored - r[j].let) * 100 + r[j].scored, b = r[j - 1].points * 10000 + (r[j - 1].scored - r[j - 1].let) * 100 + r[j - 1].scored;
        if (a <= b) break;
        struct row q = r[j]; r[j] = r[j - 1], r[j - 1] = q;
    }
}
static int ko_winner(int m) { const int8_t *r = prefs.ko[m], *p = prefs.kp[m]; return r[0] < 0 ? -1 : r[0] != r[1] ? r[1] > r[0] : p[1] > p[0]; }
static int ko_team(int m, int s)                /* matches 0 to 3, then 4 and 5, then 6; -1: not known yet */
{
    if (m < 4) {
        static const uint8_t from[4][2] = { { 0, 1 }, { 2, 3 }, { 1, 0 }, { 3, 2 } };
        struct row r[4];
        int g = from[m][s];
        if (prefs.stage < 3) return -1;
        table(g, r);
        return prefs.field[g * 4 + r[s].who];
    }
    int k = m < 6 ? (m - 4) * 2 + s : 4 + s, w = ko_winner(k);
    return w < 0 ? -1 : ko_team(k, w);
}
static int cup_first(void) { return prefs.stage == 3 ? 0 : prefs.stage == 4 ? 4 : 6; }
static int cup_many(void) { return prefs.stage == 3 ? 4 : prefs.stage == 4 ? 2 : 1; }
static int cup_mine(int *home, int *away)       /* my next match: its number, or -1 */
{
    if (prefs.stage < 3) {
        for (int m = 0; m < 2; m++) for (int s = 0; s < 2; s++) if (pairs_[prefs.stage][m][s] == 0) {
            *home = prefs.field[0], *away = prefs.field[pairs_[prefs.stage][m][!s]];
            return m * 2 + s;
        }
    } else if (prefs.stage < 6)
        for (int m = cup_first(); m < cup_first() + cup_many(); m++) for (int s = 0; s < 2; s++) if (ko_team(m, s) == prefs.team) {
            *home = prefs.team, *away = ko_team(m, !s);
            return m * 2 + s;
        }
    return -1;
}
static void cup_round(const int8_t *mine, const int8_t *pens)   /* everybody else's, and on to the next */
{
    int h, a, me = cup_mine(&h, &a);
    if (prefs.stage < 3) {
        for (int g = 0; g < 4; g++) for (int m = 0; m < 2; m++) {
            int8_t *r = prefs.res[g * 6 + prefs.stage * 2 + m], p[2];
            if (!g && me >= 0 && me / 2 == m && mine) r[me & 1] = mine[0], r[!(me & 1)] = mine[1];
            else simulate(prefs.field[g * 4 + pairs_[prefs.stage][m][0]], prefs.field[g * 4 + pairs_[prefs.stage][m][1]], false, r, p);
        }
    } else
        for (int m = cup_first(); m < cup_first() + cup_many(); m++) {
            if (me >= 0 && me / 2 == m && mine) { int s = me & 1; prefs.ko[m][s] = mine[0], prefs.ko[m][!s] = mine[1], prefs.kp[m][s] = pens[0], prefs.kp[m][!s] = pens[1]; }
            else simulate(ko_team(m, 0), ko_team(m, 1), true, prefs.ko[m], prefs.kp[m]);
        }
    prefs.stage++;
    keep();
}
static const char *stage_name(void)
{
    static const char *const n[7] = { "GROUP MATCH 1", "GROUP MATCH 2", "GROUP MATCH 3", "QUARTER-FINAL", "SEMI-FINAL", "THE FINAL", "IT IS OVER" };
    return n[so_min(prefs.stage, 6)];
}
static void after_match(void)
{
    if (GM.kind != G_CUP_) { GM.screen = S_MENU, play_music(MUSIC_MENU); return; }
    int8_t r[2] = { (int8_t)so.s[0].score, (int8_t)so.s[1].score }, p[2] = { -1, -1 };
    if (r[0] == r[1] && so.s[0].pens) p[0] = (int8_t)so.s[0].held10, p[1] = (int8_t)so.s[1].held10;
    bool final = prefs.stage == 5, group = prefs.stage < 3;
    cup_round(r, p);
    if (final && so.champion == 0) { prefs.cups++, prize(2); if (!prefs.team) prize(3); keep(); GM.screen = S_CUP, GM.t = 0, play_music(MUSIC_CUP), play_sound(SO_ROAR); const struct clip *c = remark(SAY_CUP, 0, 0); if (c) hear_.next = -1, speak(c->v); return; }
    GM.screen = group ? S_TABLES : S_KNOCK, GM.t = 0;
    play_music(MUSIC_MENU);
}

/* ---- one sixtieth of a second ---- */
static void to_title(void) { hush(); GM.screen = S_TITLE, GM.t = GM.idle = GM.paused = 0, GM.kind = G_FRIENDLY, play_music(MUSIC_TITLE); }
static void demo(void)
{
    GM.kind = G_DEMO, GM.home = GM.demo_big++ % 2 ? roll(TEAMS) : 0;
    do GM.away = roll(TEAMS); while (GM.away == GM.home);
    begin_match();
}
static void again_end(void)
{
    memcpy(&so, now_, sizeof so);
    GM.again = 0, follow(true), noise_ = 200;
}
static void play_step(int in0, int in1, int hit)
{
    GM.t++;
    if (GM.kind == G_DEMO) {
        if (hit || GM.t > 60 * 55) { to_title(); return; }
        in0 = in1 = 0;
    } else if (hit & (IN_PAUSE | IN_BACK) && !GM.again && so.phase != PH_OVER) { GM.paused = 1, GM.pausepick = 0, play_sound(UI_OK); return; }
    if (caption_t > 0) caption_t--;
    if (shout_t > 0) shout_t--;
    hear_step();
    if (GM.again) {                              /* once more, at half the pace */
        if (hit & (IN_OK | IN_BACK | IN_PAUSE)) { again_end(); return; }
        if (++slow & 1) return;
        if (++play_at >= play_to) { again_end(); return; }
        memcpy(&so, tape[play_at % TAPE], sizeof so);
        follow(false);
        return;
    }
    so_step(in0 & 255, in1 & 255);
    line_step();
    follow(false);
    int near = so_min(so.b.x, PL - so.b.x) / (100 * Q), to = so.phase == PH_PLAY ? near < 20 ? 225 : near < 30 ? 170 : near < 40 ? 115 : 70 : so.phase == PH_GOAL ? 256 : 80;
    noise_ += (to > noise_) - (to < noise_ && !(GM.t & 1));
    int o = so.b.owner;
    if (so.phase == PH_PLAY && o >= 0 && !is_keeper(o) && !hear_.quiet && ahead(team_of(o), so.b.x) > PL - 1900 * Q && so_abs(so.b.y - MID) < 1100 * Q) {
        hear_.quiet = 60 * 9;                   /* one of these is plenty */
        if (!roll(3)) remark(SAY_CHANCE, team_of(o), 1);
    }
    if (so.phase == PH_PLAY || so.phase == PH_GOAL) {
        memcpy(tape[tape_at % TAPE], &so, sizeof so), tape_at++, tape_n = so_min(tape_n + 1, TAPE);
        if (so.phase == PH_GOAL && so.wait == 96 && tape_n > 260 && GM.kind != G_DEMO) {
            memcpy(now_, &so, sizeof so);
            play_to = tape_at - 1 - 130, play_at = tape_at - tape_n + 20, slow = 0;     /* until a little after it went in */
            GM.again = 1;
            if (!roll(3)) remark(SAY_AGAIN, -1, 40);
            memcpy(&so, tape[play_at % TAPE], sizeof so), follow(true);
            return;
        }
    } else if (so.phase != PH_GOAL) tape_n = 0;
    if (so.phase == PH_GOAL && so.wait == 196) GM.photo_t = 1;
    if (so.phase == PH_OVER && ++GM.ended == 1) {
        if (GM.kind != G_DEMO && GM.kind != G_TWO) {
            if (so.champion == 0) prefs.won++; else if (so.champion == 1) prefs.lost++; else prefs.drawn++;
            if (so.champion == 0 && !so.s[1].score && GM.kind != G_PENS) prize(1);
            if (so.champion == 0 && so.s[0].pens) prize(5);
            keep();
        }
        if (so.champion >= 0) play_sound(SO_ROAR);
        noise_ = 256;
    }
    if (GM.ended && (GM.ended > 420 || (GM.ended > 70 && hit & (IN_OK | IN_BACK | IN_PAUSE)))) {
        if (GM.kind == G_DEMO) { to_title(); return; }
        if (!photo_ready) take_photo();
        hush();
        GM.screen = S_PAPER, GM.t = 0, GM.paper = roll(1 << 12), play_music(MUSIC_MENU);
    }
}
static void ok(void) { play_sound(UI_OK); }
static void lineup(int kind) { GM.kind = kind, GM.screen = S_LINEUP, GM.pick = 0, GM.t = 0; so.s[0].shape = teams[GM.home].shape, so.s[1].shape = teams[GM.away].shape; }
static void menu_do(int i)
{
    ok();
    GM.t = 0;
    switch (i) {
    case 0: GM.kind = G_FRIENDLY, GM.screen = S_TEAMS, GM.step = 0, GM.pick = prefs.team; break;
    case 1:
        GM.kind = G_CUP_;
        if (prefs.cup_on) GM.screen = prefs.stage < 3 ? S_TABLES : S_KNOCK;
        else GM.screen = S_TEAMS, GM.step = 0, GM.pick = prefs.team;
        break;
    case 2: GM.kind = G_TWO, GM.screen = S_TEAMS, GM.step = 0, GM.pick = prefs.team; break;
    case 3: GM.kind = G_PENS, GM.screen = S_TEAMS, GM.step = 0, GM.pick = prefs.team; break;
    case 4: GM.screen = S_OPTIONS, GM.pick = 0; break;
    case 5: GM.screen = S_HOW, GM.how_page = 0; break;
    }
}
static const char *const level_name[4] = { "Sunday League", "Semi-Pro", "Proper Football", "Brazil in the Sun" };
static const char *const weather_name[4] = { "Sunny, somehow", "Rain", "Snow, orange ball", "Whatever comes" };
enum { OPTS = 7, OPT_GAP = 22 };
static void option(int i, int way)
{
    play_sound(UI_MOVE);
    if (i == 0) prefs.level = (uint8_t)((prefs.level + 4 + way) % 4);
    else if (i == 1) prefs.length = (uint8_t)((prefs.length + 4 + way) % 4);
    else if (i == 2) prefs.weather = (uint8_t)((prefs.weather + 4 + way) % 4);
    else if (i == 3) prefs.no_offside = !prefs.no_offside;
    else if (i == 4) prefs.no_music = !prefs.no_music;
    else if (i == 5) prefs.no_sound = !prefs.no_sound;
    else if (i == 6) prefs.no_talk = !prefs.no_talk;
    keep();
}
static void next_cup_match(void)
{
    int h, a;
    if (cup_mine(&h, &a) >= 0) { GM.home = h, GM.away = a, lineup(G_CUP_); return; }
    if (prefs.stage < 6) { while (prefs.stage < 6) cup_round(0, 0); GM.screen = S_KNOCK, GM.t = 0; return; }      /* out: see who did win it */
    prefs.cup_on = 0, keep(), GM.screen = S_MENU, GM.pick = 1;
}
static void game_step(int in0, int in1, int tapped)
{
    int up0 = in0 & ~held_[0], up1 = in1 & ~held_[1], hit = up0 | up1 | tapped;
    held_[0] = (uint16_t)in0, held_[1] = (uint16_t)in1;
    clock_++;
    roll(2);
    if (GM.screen == S_PLAY) {
        if (!GM.paused) { play_step(in0, in1, hit); return; }
        if (hit & (IN_U | IN_D)) GM.pausepick = (GM.pausepick + (hit & IN_D ? 1 : 3)) % 4, play_sound(UI_MOVE);
        if (GM.pausepick == 1 && hit & (IN_L | IN_R | IN_OK)) so.s[0].shape = (uint8_t)((so.s[0].shape + (hit & IN_L ? SHAPES - 1 : 1)) % SHAPES), play_sound(UI_MOVE);
        else if (hit & (IN_PAUSE | IN_BACK) || (hit & IN_OK && !GM.pausepick)) GM.paused = 0, so.were[0] = so.were[1] = 255, ok();
        else if (hit & IN_OK && GM.pausepick == 2) { ok(); begin_match(); }
        else if (hit & IN_OK && GM.pausepick == 3) { ok(); GM.paused = 0, GM.screen = S_MENU, GM.pick = 0, play_music(MUSIC_MENU); }
        return;
    }
    GM.t++;
    int dx = !!(hit & IN_R) - !!(hit & IN_L), dy = !!(hit & IN_D) - !!(hit & IN_U);
    bool yes = hit & IN_OK, no = hit & (IN_BACK | IN_LOB);
    switch (GM.screen) {
    case S_TITLE:
        if (hit & ~IN_BACK) { ok(); GM.screen = S_MENU, GM.pick = 0, GM.t = 0, play_music(MUSIC_MENU); }
        else if (GM.t > 60 * 16) demo();
        break;
    case S_MENU:
        if (dy) GM.pick = (GM.pick + 6 + dy) % 6, play_sound(UI_MOVE);
        if (yes) menu_do(GM.pick);
        else if (no) play_sound(UI_BACK), to_title();
        else if (hit) GM.t = 0;
        else if (GM.t > 60 * 60) to_title();
        break;
    case S_TEAMS:
        if (dx || dy) {
            GM.pick = (GM.pick / 5 + 5 + dy) % 5 * 5 + (GM.pick % 5 + 5 + dx) % 5, play_sound(UI_MOVE);
            if (GM.step && GM.pick == GM.home) GM.pick = (GM.pick / 5 + 5 + dy) % 5 * 5 + (GM.pick % 5 + 5 + dx) % 5;
        }
        if (yes) {
            if (!GM.step) {
                ok();
                GM.home = GM.pick, prefs.team = (uint8_t)GM.pick;
                if (GM.kind == G_CUP_) { cup_new(GM.pick); GM.screen = S_TABLES, GM.t = 0; break; }
                GM.step = 1, GM.pick = prefs.other == GM.home ? (GM.home + 1) % TEAMS : prefs.other % TEAMS;
            } else if (GM.pick != GM.home) ok(), GM.away = GM.pick, prefs.other = (uint8_t)GM.pick, lineup(GM.kind);
        } else if (no) {
            play_sound(UI_BACK);
            if (GM.step) GM.step = 0, GM.pick = GM.home;
            else GM.screen = S_MENU, GM.t = 0, GM.pick = GM.kind == G_CUP_ ? 1 : GM.kind == G_TWO ? 2 : GM.kind == G_PENS ? 3 : 0;
        }
        break;
    case S_LINEUP: {
        int a = !!(up0 & IN_R) - !!(up0 & IN_L), b = !!(up1 & IN_R) - !!(up1 & IN_L);
        if (!a && !up1) a = dx;
        if (a) so.s[0].shape = (uint8_t)((so.s[0].shape + SHAPES + a) % SHAPES), play_sound(UI_MOVE);
        if (b && GM.kind == G_TWO) so.s[1].shape = (uint8_t)((so.s[1].shape + SHAPES + b) % SHAPES), play_sound(UI_MOVE);
        if (yes && GM.t > 15) ok(), begin_match();
        else if (no) { play_sound(UI_BACK); if (GM.kind == G_CUP_) GM.screen = prefs.stage < 3 ? S_TABLES : S_KNOCK; else GM.screen = S_TEAMS, GM.step = 1, GM.pick = GM.away; }
        break; }
    case S_PAPER: if ((yes || no) && GM.t > 30) ok(), after_match(); break;
    case S_TABLES: case S_KNOCK:
        if (yes && GM.t > 20) ok(), next_cup_match();
        else if (no) play_sound(UI_BACK), GM.screen = S_MENU, GM.pick = 1;
        else if (hit & IN_PAUSE) GM.screen = GM.screen == S_TABLES ? S_KNOCK : S_TABLES, play_sound(UI_MOVE);
        break;
    case S_CUP: if ((yes || no) && GM.t > 90) { ok(); prefs.cup_on = 0, keep(); to_title(); } break;
    case S_OPTIONS:
        if (dy) GM.pick = (GM.pick + OPTS + dy) % OPTS, play_sound(UI_MOVE);
        if (dx || yes) option(GM.pick, dx ? dx : 1);
        else if (no) play_sound(UI_BACK), GM.screen = S_MENU, GM.pick = 4;
        break;
    case S_HOW:
        if (dx || yes) { play_sound(UI_MOVE); if (yes && GM.how_page == 3) GM.screen = S_MENU, GM.pick = 5; else GM.how_page = (GM.how_page + 4 + (dx ? dx : 1)) % 4; }
        else if (no) play_sound(UI_BACK), GM.screen = S_MENU, GM.pick = 5;
        break;
    }
}

/* ---- what is seen ---- */
static int ox, oy;                              /* the middle 320 x 224 of it */
static void backdrop(int which) { blit(which, (vw - 480) / 2, (vh - 270) / 2, false, 0, 0); }
static void heading(const char *s)
{
    backdrop(P_BEHIND);
    plate(-2, oy + 4, vw + 4, 26, 0x920000);
    big_mid(vw / 2, oy + 8, s);
}
static void foot(const char *s) { plate(-2, oy + 205, vw + 4, 18, 0x242449); plain_mid(vw / 2, oy + 207, s, 0xdbdbff); }
static void row_(int x, int y, int w, const char *l, const char *r, bool on)
{
    plate(x, y, w, 20, on ? 0xb62400 : 0x36496d);
    plain(x + 9, y + 3, l, on ? 0xffff6d : 0xffffff);
    if (r) plain(x + w - 9 - words_wide(r), y + 3, r, on ? 0xffffff : 0xb6dbff);
}
static const char *const menu_item[6] = { "Friendly", "Summer Tournament", "Two Players", "Penalty Shoot-Out", "Options", "How to Play" };
static void bars(int x, int y, const struct team *t)
{
    static const char *const n[5] = { "Pace", "Skill", "Shooting", "Tackling", "Keeper" };
    for (int i = 0; i < 5; i++) {
        plain(x, y + i * 13, n[i], 0xffffff);
        for (int k = 0; k < 10; k++) {
            box(x + 54 + k * 6, y + 3 + i * 13, 5, 8, 0, 256);
            if (k < t->rate[i]) box(x + 54 + k * 6, y + 3 + i * 13, 4, 7, k < 4 ? 0xdb4900 : k < 7 ? 0xffb600 : 0x49db00, 256);
        }
    }
}
static void man_in(int t, int x, int y, int side, int frame)
{
    static uint32_t pal[2 + MATS * SHADES];
    int a = sides_team[0], b = sides_team[1];
    if (t != a) dress_all(t, t ? 0 : 1);
    memcpy(pal, man_pal[9], sizeof pal);
    if (t != a) dress_all(a, b);
    shade(x + 3, y, 9, 2), sprite_man(frame, side, x, y, pal);
}
static void draw_teams(void)
{
    const struct team *t = &teams[GM.pick];
    heading(GM.kind == G_CUP_ ? "WHO ARE YOU?" : !GM.step ? GM.kind == G_TWO ? "PLAYER ONE" : "YOUR TEAM" : GM.kind == G_TWO ? "PLAYER TWO" : "THE OTHER LOT");
    for (int i = 0; i < TEAMS; i++) {
        int x = ox + 8 + i % 5 * 33, y = oy + 36 + i / 5 * 33;
        bool on = i == GM.pick, taken = GM.step && i == GM.home;
        plate(x, y, 32, 32, on ? clock_ / 10 & 1 ? 0xff9200 : 0xb62400 : taken ? 0x6d6d6d : 0x36496d);
        blit(P_FLAG + i, x + 4, y + 3, false, 0x6d6d6d, taken ? 170 : 0);
        plain_mid(x + 16, y + 17, teams[i].tla, on ? 0xffff6d : 0xffffff);
    }
    plate(ox + 176, oy + 36, 138, 164, 0x24366d);
    plain_mid(ox + 245, oy + 40, t->name, 0xffff6d);
    man_in(GM.pick, ox + 222, oy + 100, 2, F_JOG + (clock_ / 7) % 6), man_in(GM.pick, ox + 268, oy + 100, 14, F_RUN + (clock_ / 5) % 8);
    paragraph(ox + 182, oy + 105, 126, t->line, 0xdbdbff, true, true);
    bars(ox + 186, oy + 131, t);
    foot(GM.step ? "Who are you playing?" : "Arrows to choose, and pass to take them");
}
static void draw_shape(int s, int x, int y, int w, int h)
{
    plate(x, y, w, h, 0x007300);
    box(x + w / 2 - 12, y + 2, 24, 7, 0xffffff, 90), box(x + w / 2 - 12, y + h - 9, 24, 7, 0xffffff, 90), box(x + 3, y + h / 2, w - 6, 1, 0xffffff, 150);
    for (int k = 0; k < 11; k++) {
        int px = x + w / 2 + (k ? shapes[so.s[s].shape][k - 1][1] * (w / 2 - 6) / 90 : 0), py = y + h - 7 - (k ? shapes[so.s[s].shape][k - 1][0] * (h - 16) / 84 : 0);
        box(px - 2, py - 2, 5, 5, 0, 256), box(px - 1, py - 1, 3, 3, k ? shirt_of[s] : 0xffdb00, 256);
    }
}
enum { NAMES_X = 18, SHAPE_X = 117, TABLE_X = 32, TABLE_P = 104 };     /* the test sees to it that every name has room */
static void draw_lineup(void)
{
    heading(GM.kind == G_CUP_ ? stage_name() : GM.kind == G_PENS ? "PENALTIES" : "TODAY'S MATCH");
    if (sides_team[0] != GM.home || sides_team[1] != GM.away) dress_all(GM.home, GM.away);
    for (int s = 0; s < 2; s++) {
        int t = s ? GM.away : GM.home, x = ox + 6 + s * 156;
        char b[24];
        plate(x, oy + 34, 152, 168, 0x24366d);
        blit(P_FLAG + t, x + 6, oy + 39, false, 0, 0), plain(x + 35, oy + 40, teams[t].name, 0xffff6d);
        for (int k = 0; k < 11; k++) { number(b, k + 1); plain(x + 15 - words_wide(b), oy + 58 + k * 13, b, 0x92b6ff), plain(x + NAMES_X, oy + 58 + k * 13, teams[t].men[k], 0xffffff); }
        draw_shape(s, x + SHAPE_X, oy + 92, 31, 66);
        plain_mid(x + 133, oy + 160, shape_name[so.s[s].shape], 0xffffff);
        if ((!s || GM.kind == G_TWO) && clock_ / 20 & 1) plain(x + 115, oy + 78, "<", 0xffdb00), plain(x + 145, oy + 78, ">", 0xffdb00);
        shade(x + 136, oy + 89, 9, 2), sprite_man(F_STAND + (clock_ / 40 & 1), s ? 3 : 1, x + 133, oy + 89, man_pal[s * 11 + 9]);     /* in what they will wear today */
    }
    foot("Left and right: shape.  Pass: kick off");
}
static void stats(int y)
{
    static const char *const n[6] = { "Shots", "On target", "Had the ball", "Corners", "Fouls", "Cards" };
    char a[12], b[12];
    int x = vw / 2 - 90;
    uint32_t had = so.s[0].had + so.s[1].had;
    plate(x, y, 180, 96, 0x24366d);
    for (int i = 0; i < 6; i++) {
        struct side_of *p = &so.s[0], *q = &so.s[1];
        int u = i == 0 ? p->shots : i == 1 ? p->on : i == 2 ? (had ? (int)((uint64_t)p->had * 100 / had) : 50) : i == 3 ? p->corners : i == 4 ? p->fouls : p->cards;
        int v = i == 0 ? q->shots : i == 1 ? q->on : i == 2 ? 100 - u : i == 3 ? q->corners : i == 4 ? q->fouls : q->cards;
        number(a, u), number(b, v);
        if (i == 2) add_to(a, "%", 12), add_to(b, "%", 12);
        plain(x + 10, y + 5 + i * 14, a, 0xffff6d), plain_mid(vw / 2, y + 5 + i * 14, n[i], 0xffffff), plain(x + 170 - words_wide(b), y + 5 + i * 14, b, 0xffff6d);
    }
}
static void draw_play(void)
{
    draw_match();
    if (GM.photo_t) take_photo();
    GM.photo_t = 0;
    if (GM.again) {
        plate(6, 6, 74, 18, 0x920000);
        plain(13, 8, clock_ / 20 & 1 ? "REPLAY  >" : "REPLAY", 0xffffff);
        return;
    }
    scoreboard();
    if (so.phase != PH_SHOOTOUT && so.phase != PH_HALF && so.phase != PH_OVER) radar();
    if (GM.kind != G_DEMO) who_has_it();
    if (so.phase == PH_HALF || (so.phase == PH_OVER && GM.kind != G_PENS && GM.ended > 40)) stats(vh / 2 - 22);
    if (shout_t > 0 && shout && !GM.photo_t) {
        int y = vh / 2 - 62;
        if ((shout_t > 100 && shout_t / 8 & 1)) { } else big_mid(vw / 2, y, shout);
    }
    if (caption_t > 0 && so.phase != PH_OVER && !(so.phase == PH_GOAL && so.wait == 196)) {
        int w = words_wide(caption), h = w > 300;
        int n = h ? 2 : 1, y = vh - 54 - (n - 1) * 13;
        plate(vw / 2 - so_min(w, 300) / 2 - 8, y, so_min(w, 300) + 16, 4 + n * 13, 0x242449);
        int lines = 0; const char *s = caption;     /* (plain letters, two lines at the most) */
        (void)lines;
        if (!h) plain_mid(vw / 2, y + 2, s, 0xffffff);
        else {
            char a[96]; int k = 0, cut = 0;
            for (; s[k]; k++) { a[k] = s[k], a[k + 1] = 0; if (s[k] == ' ' && words_wide(a) < 290) cut = k; }
            a[cut] = 0;
            plain_mid(vw / 2, y + 2, a, 0xffffff), plain_mid(vw / 2, y + 15, a + cut + 1, 0xffffff);
        }
    }
    if (GM.kind == G_DEMO && clock_ / 32 & 1) big_mid(vw / 2, 32, "DEMONSTRATION");
    if (so.phase == PH_KICKOFF && human(so.taker_side) && so.dead > 100 && clock_ / 20 & 1) plain_mid(vw / 2, 34, "Pass to kick off", 0xffff6d);
    if (so.phase == PH_SHOOTOUT && so.wait <= 0 && so.dead > 30 && human(so.turn) && so.wait == 0) plain_mid(vw / 2, 46, "Push a way, hold shoot, let go.  Lob: a cheeky chip", 0xffff6d);
    else if (so.phase == PH_SHOOTOUT && so.wait == 0 && human(!so.turn)) plain_mid(vw / 2, 46, "Hold the way you will dive.  Pass: wobbly legs", 0xffff6d);
    if (GM.paused) {
        static const char *const n[4] = { "Carry On", "Shape", "Start Again", "Give Up" };
        box(0, 0, vw, vh, 0, 110);
        int x = vw / 2 - 90, y = vh / 2 - 62;
        plate(x - 8, y - 6, 196, 120, 0x24366d);
        big_mid(vw / 2, y, "PAUSED");
        for (int i = 0; i < 4; i++) row_(x, y + 24 + i * 21, 180, n[i], i == 1 ? shape_name[so.s[0].shape] : 0, i == GM.pausepick);
    }
}
static void ink(int x, int y, const char *s, uint32_t c) { for (; *s; s++) if (*s >= 32 && *s < 127) { blit(P_FONT + *s - 32, x, y, false, c, 256); x += pic_of(P_FONT + *s - 32).w; } }
static int ink_lines(int x, int y, int w, const char *s, uint32_t c, int most)
{
    int n = 0;
    while (*s && n < most) {
        char t[80];
        int k = 0, cut = 0;
        while (s[k] && k < 79) { t[k] = s[k], t[k + 1] = 0; if (words_wide(t) > w) break; k++; if (!s[k] || s[k] == ' ') cut = k; }
        if (!cut) cut = k ? k : 1;
        t[cut] = 0;
        ink(x, y + n++ * 12, t, c);
        s += cut;
        while (*s == ' ') s++;
    }
    return n;
}
static void headline_at(int cx, int y, const char *s)   /* the large letters in printer's black */
{
    for (int x = cx - big_wide(s) / 2; *s; s++) {
        int g = big_glyph(*s);
        if (g < 0) { x += 7; continue; }
        struct pic p = pic_of(g);
        for (int j = 0; j < p.h; j++) for (int i = 0; i < p.w; i++) {
            uint32_t c = sm32(p.pal + 4 * p.px[j * p.w + i]);
            if (p.px[j * p.w + i] && part(c, 16) > 120) dot(x + i, y + j, 0x1c1c1c);
        }
        x += p.w - 3;
    }
}
static void goal_line(char *t, int room, int i)
{
    char n[8];
    int w = so.goals[i].who;
    t[0] = 0, add_to(t, teams[sides_team[team_of(w)]].men[w % 11], room), add_to(t, so.goals[i].own ? " (og) " : " ", room), number(n, so.goals[i].minute), add_to(t, n, room);
}
static void draw_paper(void)
{
    static const uint8_t b4[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    int k = result_kind(), v = GM.paper, x = vw / 2 - 150, y = vh / 2 - 112;
    char t[240], n[8];
    uint32_t page = 0xdbdbb6, black = 0x242424;
    backdrop(P_BEHIND);
    if (GM.t < 20) y += (20 - GM.t) * (20 - GM.t) / 2;
    box(x + 5, y + 5, 300, 224, 0, 130), box(x, y, 300, 224, page, 256);
    headline_at(vw / 2, y + 5, paper_name[v % PAPERS]);
    box(x + 8, y + 27, 284, 1, black, 256), box(x + 8, y + 41, 284, 1, black, 256);
    ink(x + 10, y + 28, GM.kind == G_CUP_ ? "TOURNAMENT SPECIAL" : "SPORTS PAGES", 0x494949), ink(x + 290 - words_wide("30 pence"), y + 28, "30 pence", 0x494949);
    headline_at(vw / 2, y + 46, headline[k][v / 8 % 3]);
    t[0] = 0;
    add_to(t, teams[GM.home].name, sizeof t), add_to(t, " ", sizeof t), number(n, so.s[0].score), add_to(t, n, sizeof t), add_to(t, "  ", sizeof t), add_to(t, teams[GM.away].name, sizeof t), add_to(t, " ", sizeof t), number(n, so.s[1].score), add_to(t, n, sizeof t);
    if (so.s[0].pens) add_to(t, "  (pens ", sizeof t), number(n, so.s[0].held10), add_to(t, n, sizeof t), add_to(t, "-", sizeof t), number(n, so.s[1].held10), add_to(t, n, sizeof t), add_to(t, ")", sizeof t);
    ink(vw / 2 - words_wide(t) / 2, y + 68, t, 0x920000);
    box(x + 9, y + 83, PHOTO_W + 2, PHOTO_H + 2, black, 256);
    for (int j = 0; j < PHOTO_H; j++)
        for (int i = 0; i < PHOTO_W; i++) { int g = so_clip((photo[j][i] - 30) * 2, 0, 255) * 4 + b4[j & 3][i & 3] * 16; static const uint32_t grey[5] = { 0x242424, 0x494949, 0x6d6d6d, 0x929286, 0xdbdbb6 }; dot(x + 10 + i, y + 84 + j, grey[so_min(g / 256, 4)]); }
    ink_lines(x + 10, y + 175, PHOTO_W, GM.met_cat ? "The cat was not available for comment." : so.ngoals ? "It went in. We have a picture of it." : "Nothing happened, in black and white.", 0x494949, 2);
    fill_in(t, sizeof t, report[k][v / 24 % 3], "", teams[GM.home].name, teams[GM.away].name);
    int ly = y + 84 + 12 * ink_lines(x + 152, y + 84, 138, t, black, 8) + 4;
    int room = (y + 188 - ly) / 12;
    for (int i = 0; i < so.ngoals; i++) {
        if (i == room - 1 && so.ngoals > room) { number(n, so.ngoals - i), t[0] = 0, add_to(t, "and ", sizeof t), add_to(t, n, sizeof t), add_to(t, " more", sizeof t), ink(x + 152, ly + i * 12, t, 0x920000); break; }
        goal_line(t, sizeof t, i);
        ink(x + 152, ly + i * 12, t, 0x920000);
    }
    t[0] = 0, add_to(t, "Crowd: ", sizeof t), number(n, 2 + v % 30), add_to(t, n, sizeof t), add_to(t, ",", sizeof t), number(n, 100 + v % 899), add_to(t, n, sizeof t), add_to(t, GM.met_cat ? " and a cat" : " and a dog", sizeof t);
    ink(x + 152, y + 189, t, 0x494949);
    box(x + 8, y + 203, 284, 1, black, 256), ink(x + 10, y + 206, small_ads[v / 72 % 5], 0x494949);
}
static void draw_tables(void)
{
    heading("THE GROUPS");
    for (int g = 0; g < 4; g++) {
        struct row r[4];
        char b[24] = "GROUP A";
        int x = ox + 5 + g % 2 * 157, y = oy + 34 + g / 2 * 85;
        b[6] = (char)('A' + g);
        table(g, r);
        plate(x, y, 153, 82, 0x24366d);
        plain(x + 6, y + 3, b, 0xffff6d), plain(x + TABLE_P, y + 3, "P", 0x92b6ff), plain(x + 128 - words_wide("GD"), y + 3, "GD", 0x92b6ff), plain(x + 149 - words_wide("Pts"), y + 3, "Pts", 0x92b6ff);
        for (int i = 0; i < 4; i++) {
            int w = prefs.field[g * 4 + r[i].who], q = y + 17 + i * 16, d = r[i].scored - r[i].let;
            bool mine = w == prefs.team;
            if (i < 2) box(x + 3, q - 1, 147, 15, 0x366d92, 256);
            blit(P_FLAG + w, x + 5, q - 1, false, 0, 0);
            plain(x + TABLE_X, q, teams[w].name, mine ? clock_ / 16 & 1 ? 0xffff6d : 0xffdb00 : 0xffffff);
            number(b, r[i].played), plain(x + TABLE_P, q, b, 0xffffff);
            b[0] = d < 0 ? '-' : '+', number(b + 1, so_abs(d)), plain(x + 128 - words_wide(d ? b : b + 1), q, d ? b : b + 1, 0xffffff);
            number(b, r[i].points), plain(x + 149 - words_wide(b), q, b, 0xffff6d);
        }
    }
    foot(prefs.stage < 3 ? "Two go through.  Pass: next match" : "Pass: the last eight");
}
static void ko_box(int m, int x, int y)
{
    char b[8];
    plate(x, y, 92, 32, 0x24366d);
    for (int s = 0; s < 2; s++) {
        int t = ko_team(m, s), q = y + 2 + s * 14, w = ko_winner(m);
        if (t < 0) { plain(x + 8, q, "?", 0x92b6ff); continue; }
        if (w == s) box(x + 2, q, 88, 14, 0x366d92, 256);
        blit(P_FLAG + t, x + 3, q - 1, false, 0, 0);
        plain(x + 31, q, teams[t].tla, t == prefs.team ? 0xffff6d : w == !s ? 0x9292b6 : 0xffffff);
        if (w >= 0) {
            number(b, prefs.ko[m][s]), plain(x + 60, q, b, 0xffffff);
            if (prefs.ko[m][0] == prefs.ko[m][1]) { b[0] = '(', number(b + 1, prefs.kp[m][s]), add_to(b, ")", sizeof b); plain(x + 72, q, b, 0xffdb00); }
        }
    }
}
static void draw_knock(void)
{
    int w = ko_winner(6);
    heading(prefs.stage > 5 ? "THE WINNERS" : stage_name());
    for (int k = 0; k < 4; k++) ko_box(k, ox + 6, oy + 37 + k * 42), box(ox + 98, oy + 52 + k * 42, 8, 2, 0xffffff, 256);
    for (int k = 0; k < 2; k++) box(ox + 105, oy + 52 + k * 84, 2, 44, 0xffffff, 256), box(ox + 106, oy + 73 + k * 84, 8, 2, 0xffffff, 256), ko_box(4 + k, ox + 114, oy + 58 + k * 84), box(ox + 206, oy + 73 + k * 84, 8, 2, 0xffffff, 256);
    box(ox + 213, oy + 73, 2, 86, 0xffffff, 256), box(ox + 214, oy + 115, 8, 2, 0xffffff, 256);
    ko_box(6, ox + 222, oy + 100);
    blit(P_CUP, ox + 245, oy + 37, false, 0, 0);
    if (w >= 0) plain_mid(ox + 268, oy + 142, teams[ko_team(6, w)].name, 0xffff6d);
    int h, a;
    foot(prefs.stage > 5 ? "Pass: that is that, for this summer" : cup_mine(&h, &a) >= 0 ? "Pass: next match" : "You are out.  Pass: see who wins it");
}
static void draw_cup(void)
{
    backdrop(P_TITLE);
    for (int i = 0; i < 120; i++) {             /* somebody has been saving up old newspapers */
        uint32_t h = (uint32_t)(i * 7333 + 5) * 2654435761u;
        int x = (int)((h >> 6) % 480) + so_sin(clock_ * 2 + i * 30) / 500, y = ((int)(h >> 20) + clock_ * (2 + i % 3) / 2) % (vh + 20) - 10;
        static const uint32_t c[5] = { 0xffffff, 0xffdb00, 0xdb2400, 0x0049db, 0x49db00 };
        box(x, y, 2 + (clock_ / 9 + i) % 3, 2, i % 3 ? shirt_of[0] : c[i % 5], 256);
    }
    big_mid(vw / 2, oy + 14, "CHAMPIONS!"), big_mid(vw / 2, oy + 36, teams[prefs.team].name);
    blit(P_CUP, vw / 2 - 23, oy + 66 - (so_sin(clock_ * 3) + 4096) / 1400, false, 0, 0);
    for (int k = 0; k < 7; k++) { int x = vw / 2 - 108 + k * 36; man_in(prefs.team, x, oy + 172 + (k & 1) * 8, 4, k == 3 ? F_CARD : F_CHEER + ((clock_ / 9 + k * 2) & 3) % 3); }
    plain_mid(vw / 2, oy + 196, "Open-top bus. Low bridge. Mind your head.", 0xffffff);
}
static void draw_how(void)
{
    static const char *const key_[3][9][3] = {
        { { "", "Keyboard", "Controller" }, { "Run", "Arrows", "Stick or pad" }, { "Pass", "Space or ,", "A" }, { "Shoot (hold)", "X or .", "B" }, { "Lob or cross", "C or /", "X" }, { "Sprint", "Z or M", "Shoulder buttons" }, { "Pause", "P", "Start" }, { "Back", "Escape", "Back" }, { "Full screen", "F, in the menus", "" } },
        { { "", "Player two", "Controller 2" }, { "Run", "W A S D", "Stick or pad" }, { "Pass", "F", "A" }, { "Shoot (hold)", "G", "B" }, { "Lob or cross", "H", "X" }, { "Sprint", "R", "Shoulder buttons" }, { "Player one", "Arrows , . / M", "" }, { 0, 0, 0 }, { 0, 0, 0 } },
        { { 0, 0, 0 } } };
    heading("HOW TO PLAY");
    plate(ox + 6, oy + 34, 308, 168, 0x24366d);
    if (GM.how_page < 2) {
        for (int i = 0; i < 9 && key_[GM.how_page][i][0]; i++) for (int k = 0; k < 3; k++) plain(ox + 16 + (k ? 86 + (k - 1) * 110 : 0), oy + 40 + i * 17, key_[GM.how_page][i][k], !i ? 0xffff6d : k ? 0xffffff : 0x92b6ff);
    } else {
        static const char *const s[2][7] = { { "Without the ball: pass takes the nearest man, shoot slides in.", "Ball in the air? Press shoot for a header, a volley, or something for the cameras.", "After a shot, push the stick and the ball will bend. A bit.", "Never slide from behind. You will anyway.", "A wide lob near the corner is a cross.", "A small cross on the grass is where a high ball will land.", "Edwin is allowed on the pitch. Nobody knows why." },
            { "Penalties: push a way, hold shoot, let go. Flat out often goes wide.", "Or lob: a cheeky chip, straight down the middle. Lovely, if the keeper dives.", "Chip twice and he will be standing there.", "In goal, hold the way you will dive.", "Hold pass too and your legs wobble. It puts him off, but you dive less far.", "His legs wobble? Your power goes up faster.", "The commentator can be told to hush, in Options." } };
        for (int i = 0, y = oy + 40; i < 7; i++) { ink(ox + 14, y, "-", 0xffff6d); y += 12 * ink_lines(ox + 24, y, 284, s[GM.how_page - 2][i], 0xffffff, 3) + 4; }
    }
    foot("Controllers work straight away.  Left and right: more");
}
static void draw_title(void)
{
    int w = pic_of(P_LOGO).w;
    backdrop(P_TITLE);
    blit(P_PLATE, ox + 14, oy + 8, false, 0, 0), blit(P_CUP, ox + 254, oy + 4, false, 0, 0);
    blit(P_LOGO, vw / 2 - w / 2, oy + 72, false, 0, 0);
    blit(P_OWNER, vw / 2 - pic_of(P_OWNER).w / 2, oy + 146, false, 0, 0);
    plain_mid(vw / 2, oy + 162, "All rights reserved. Mostly the left ones used.", 0xb6b6b6);
    if (clock_ / 30 & 1) big_mid(vw / 2, oy + 186, "PRESS A BUTTON");
}
static void game_draw(void)
{
    ox = (vw - 320) / 2, oy = (vh - 224) / 2;
    clip(0, 0, vw, vh);
    switch (GM.screen) {
    case S_TITLE: draw_title(); break;
    case S_MENU:
        heading("ROUTE ONE");
        for (int i = 0; i < 6; i++) row_(vw / 2 - 90, oy + 46 + i * 24, 180, menu_item[i], i == 1 && prefs.cup_on ? "Carry on" : 0, i == GM.pick);
        foot("");
        plain_mid(vw / 2, oy + 207, GM.pick == 0 ? "You against the computer. Nothing at stake but pride." : GM.pick == 1 ? "Sixteen teams, one cup, four weeks of weather." : GM.pick == 2 ? "Same sofa. Different sides." : GM.pick == 3 ? "Eleven yards and a dry mouth." : GM.pick == 4 ? "How hard, how long, how wet." : "It is mostly kicking.", 0xdbdbff);
        break;
    case S_TEAMS: draw_teams(); break;
    case S_LINEUP: draw_lineup(); break;
    case S_PLAY: draw_play(); break;
    case S_PAPER: draw_paper(); break;
    case S_TABLES: draw_tables(); break;
    case S_KNOCK: draw_knock(); break;
    case S_CUP: draw_cup(); break;
    case S_OPTIONS: {
        static const char *const n[OPTS] = { "How good they are", "A match", "Weather", "Offside", "Music", "Sounds", "Commentary" };
        heading("OPTIONS");
        for (int i = 0; i < OPTS; i++) row_(vw / 2 - 130, oy + 46 + i * OPT_GAP, 260, n[i], i == 0 ? level_name[prefs.level & 3] : i == 1 ? half_name[prefs.length & 3] : i == 2 ? weather_name[prefs.weather & 3] : (i == 3 ? prefs.no_offside : i == 4 ? prefs.no_music : i == 5 ? prefs.no_sound : prefs.no_talk) ? "Off" : "On", i == GM.pick);
        foot("Left and right to change.  Escape: back");
        break; }
    case S_HOW: draw_how(); break;
    }
}
static void prefs_new(void) { memset(&prefs, 0, sizeof prefs); prefs.magic = ROUTE_MAGIC, prefs.level = 1, prefs.length = 1, prefs.weather = 3, prefs.other = 8; }
static void game_open(const uint8_t *men, const uint8_t *ground, const uint8_t *pics)
{
    men_data = men, ground_data = ground, art_data = pics;
    ground_open();
    if (prefs.magic != ROUTE_MAGIC || prefs.team >= TEAMS || prefs.stage > 6) prefs_new();
    dress_all(0, 1);
    to_title();
}
