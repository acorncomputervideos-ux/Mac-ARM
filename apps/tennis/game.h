#pragma once
/*
 * New Balls Please on a screen of 384 x 240 (original): the court and all
 * who are on it, the score, the umpire, the menu and the Strawberry Cup. The
 * rules are tennis.h's. The program gives it keys and a place to put sounds;
 * the host test takes pictures with it.
 */
#include "apps/tennis/art.gen.h"
#include "apps/common/small.h"
#include "apps/tennis/tennis.h"

static void play_sound(int id);                         /* the program's */
static void play_music(int id);
static void keep(void);
enum { MU_NONE, MU_TITLE, MU_CUP };
enum { U_TITLE, U_MENU, U_CUP, U_PLAY, U_TROPHY };
enum { G_CUP, G_ONE, G_TWO, G_WATCH, GAMES };
enum { R_GAME, R_A, R_B, R_LEVEL, R_COURT, R_GAMES, R_SETS, R_GO, ROWS };
enum { NB_MAGIC = 0x4e423131 };
static struct { uint32_t magic; uint8_t game, who[2], level, court, games, sets, no_music, no_sound, stage, cup_who, cups; } prefs;
static struct { uint8_t screen, paused, row, quiet, ending; uint32_t t; int cheer, said_t, over, served; uint16_t held; char said[48]; } ui;
static const char *const game_name[GAMES] = { "The Strawberry Cup", "Play the computer", "Two players", "Let them play" };
static const char *const level_name[LEVELS + 1] = { "", "Gentle", "Keen", "Serious", "Fierce" };
static const uint8_t first_to[3] = { 2, 3, 6 };
static const uint32_t who_col[PEOPLE] = { 0xffa0c0, 0x90d0ff, 0xff8070, 0xd0a8f8, 0xffe050, 0xf0c090, 0x70e8d0, 0xf0f060 };

static int together = -1;                               /* with the house next door: which side is mine (apps/common/sidebyside.h) */
static uint32_t dice = 77;                              /* its own: the game must not notice */
static int toss(int n) { dice = dice * 1103515245u + 12345u; return (int)((dice >> 12) % (uint32_t)n); }
static void tn_sound(int id)
{
    if (id == SO_CLAP || id == SO_CHEER || id == SO_WIN)
        ui.cheer = id == SO_CLAP ? 60 : 150;
    if (ui.quiet)
        return;
    play_sound(id);
    if (id == SO_SMASH && people[tn.p[(int)tn.b.by].who].legs == 10)     /* that one says so */
        play_sound(SO_MEOW);
}
static struct { int16_t x, y, t; } marks[10];
static int mark_next;
static void tn_mark(int x, int y) { marks[mark_next].x = (int16_t)x, marks[mark_next].y = (int16_t)y, marks[mark_next].t = tn.court == 1 ? 900 : 40, mark_next = (mark_next + 1) % 10; }

/* ---- the umpire ---- */
static void join(const char *a, const char *b, const char *c)
{
    int n = 0;
    const char *all[3] = { a, b, c };
    for (int i = 0; i < 3; i++)
        for (const char *s = all[i]; s && *s && n < 47; s++)
            ui.said[n++] = *s;
    ui.said[n] = 0, ui.said_t = 110;
}
static const char *first_name(int side)
{
    static char b[2][12];
    const char *s = people[tn.p[side].who].name;
    int n = 0;
    for (; s[n] && s[n] != ' ' && n < 11; n++) b[side][n] = s[n];
    b[side][n] = 0;
    return b[side];
}
static void tn_said(void)
{
    static const char *const s[] = { "", "Out!", "Net!", "", "Ace!", "Double fault!", "Fault!", "Let! Again, please.", "" };
    if (tn.phase == P_OVER)
        join("Game, set and match, ", first_name(tn.champion), "!");
    else if (*s[tn.why])
        join(s[tn.why], 0, 0);
    ui.served = 0;
}
static void call_score(void)
{
    static const char *const n[4] = { "Love", "Fifteen", "Thirty", "Forty" };
    int s = serving(), a = tn.pts[s], b = tn.pts[!s];
    char t[8];
    if (tn.tie) {
        int k = number(t, a);
        t[k++] = ' ', number(t + k, b);
        if (a + b) join(t, 0, 0);
        else join("Tie-break!", 0, 0);
    } else if (a + b == 0) {
        join("Game, ", first_name(tn.won), ".");
    } else if (a >= 3 && b >= 3) {
        if (a == b) join("Deuce", 0, 0);
        else join("Advantage, ", first_name(a > b ? s : !s), 0);
    } else if (a == b) {
        join(n[a], " all", 0);
    } else {
        join(n[a], " ", b ? n[b] : "love");
    }
}

/* ---- where things are seen ---- */
static int gl_sin(int a)                                /* 256 to the round, 4096 high */
{
    int x = a & 127, v = x * (128 - x);
    v += (v * v / 4096 - v) * 230 / 1024;
    return a & 128 ? -v : v;
}
static int inv(int y) { return 260702 - y * 57; }
static int see_x(int x, int y) { return SW / 2 + (int)((int64_t)x * 65536 / Q / inv(y / Q)); }
static int see_y(int y, int z) { return -103 + (int)((int64_t)908 * 65536 / inv(y / Q)) - (int)((int64_t)z * 58982 / Q / inv(y / Q)); }
static void shade(int x, int y, int w)                 /* on the ground, w cm wide */
{
    int cx = see_x(x, y), cy = see_y(y, 0), r = w * 65536 / inv(y / Q) / 2, h = r * 2 / 5 + 1;
    for (int d = -h; d <= h; d++) {
        int k = r * (256 - d * d * 256 / (h * h + 1)) / 256;
        box(cx - k, cy + d, 2 * k + 1, 1, 0x101028, 90);
    }
}
static int pose_of(int i)
{
    struct player *p = &tn.p[i];
    int k = p->swing < 5 ? 0 : p->swing < 11 ? 1 : 2;
    switch (p->act) {
    case A_RUN: return 2 + p->anim / 5 % 4;
    case A_FORE: return 6 + k;
    case A_BACK: return 9 + k;
    case A_OVER: return 12 + k;
    case A_GLAD: return 15 + p->anim / 14 % 2;
    case A_SAD: return p->anim > 20 ? 17 : 0;
    case A_SERVE: return tn.phase == P_TOSS ? 12 : p->anim / 20 % 2;
    default: return p->anim / 14 % 2;
    }
}
static void player_draw(int i)
{
    struct player *p = &tn.p[i];
    int x = see_x(p->x, p->y), y = see_y(p->y, 0), up = p->act == A_GLAD ? tn_abs(gl_sin(p->anim * 6)) * 6 / 4096 : 0, a = (i ? P_FAR : P_NEAR) + p->who * POSES + pose_of(i);
    struct pic q = pic_of(a);
    blit(a, x - q.w / 2, y - q.h + 3 - up, false, 0, 0);
}
static struct { int32_t x, y, z; } trail[6];
static void ball_draw(void)
{
    if (!tn.b.live)
        return;
    for (int i = 0; i < 6 && tn.b.speed > 70 && tn.phase == P_RALLY; i++)
        if (trail[i].z)
            box(see_x(trail[i].x, trail[i].y) - 1, see_y(trail[i].y, trail[i].z) - 1, 2, 2, 0xf4ffb0, 150 - i * 22);
    int r = tn.b.y < -500 * Q ? 1 : tn.b.y < 900 * Q ? 2 : 3, a = P_BALL + r - 1, w = pic_of(a).w;
    bool now = tn.phase == P_TOSS && tn_abs(tn.b.z / Q - 262) < 22;
    int x = see_x(tn.b.x, tn.b.y), y = see_y(tn.b.y, tn.b.z);
    if (now)
        glow(x, y, 12, 0xffffff, 160);
    blit(a, x - w / 2, y - w / 2, false, 0xffffff, now && ui.t & 2 ? 160 : 0);
}
static void crowd_draw(void)
{
    int bx = see_x(tn.b.x, 0);
    for (int row = 0; row < 2; row++)
        for (int k = 0; k < 33; k++) {
            int x = k * 12 - 4 + row * 6, h = (k * 7 + row * 5 + k / 3) % 6, d = bx - x;
            if ((k * 5 + row * 3) % 11 == 0)            /* gone for an ice cream */
                continue;
            int up = ui.cheer ? tn_abs(gl_sin((int)ui.t * 9 + k * 61)) * 4 / 4096 : 0;
            blit(P_FAN + h * 3 + (d < -40 ? 0 : d > 40 ? 2 : 1), x, 29 + row * 9 - up, false, 0x201838, row ? 0 : 50);
        }
    int x = see_x(640 * Q, -20 * Q), y = see_y(-20 * Q, 0);
    blit(P_UMPIRE + (ui.said_t > 60 && ui.t / 6 % 2), x - 8, y - 48, false, 0, 0);
}
static void bubble(int x, int y, const char *s)         /* its right end at x */
{
    int w = words_wide(s) + 10, px = x - w + 5;
    box(x - w - 1, y - 1, w + 2, 17, 0x201430, 256), box(x - w, y, w, 15, 0xffffff, 256);
    for (int k = 0; k < 4; k++)
        box(x - 12 + k, y + 15 + k, 7 - 2 * k, 1, 0xffffff, 256);
    for (; *s; s++)
        if (*s >= 32 && *s < 127)
            blit(P_FONT + *s - 32, px, y + 1, false, 0x201430, 256), px += pic_of(P_FONT + *s - 32).w;
}
static void frame(int x, int y, int w, int h, uint32_t c)
{
    box(x, y, w, h, 0x201430, 256), box(x + 1, y + 1, w - 2, h - 2, c, 256), box(x + 2, y + 2, w - 4, h - 4, 0x24204c, 256);
}
static void court_draw(void)
{
    blit(P_COURT + tn.court, 0, 0, false, 0, 0);
    crowd_draw();
    for (int i = 0; i < 10; i++)
        if (marks[i].t) {
            int x = see_x(marks[i].x * Q, marks[i].y * Q), y = see_y(marks[i].y * Q, 0);
            box(x - 1, y, 3, 1, tn.court == 1 ? 0x903818 : 0xffffff, tn.court == 1 ? 200 : marks[i].t * 6);
        }
    bool folk = ui.screen == U_TITLE || ui.screen == U_PLAY;     /* else it is only a background */
    int person = !tn.p[0].kind && tn.p[1].kind ? 0 : tn.p[0].kind && !tn.p[1].kind ? 1 : -1, mx, when;
    if (ui.screen == U_PLAY && person >= 0 && tn.phase == P_RALLY && tn.b.by != person) {   /* here is where to be */
        int32_t goal = tn.p[person].goal;
        if (meet(person, &mx, &when)) {
            int x = see_x(mx, tn.p[person].goal), y = see_y(tn.p[person].goal, 0), r = 5 + when / 8;
            for (int k = 0; k < 16; k++)
                box(x + gl_sin(k * 16 + 64) * r / 4096, y + gl_sin(k * 16) * r / 2 / 4096, 1, 1, 0xffffff, 170);
        }
        tn.p[person].goal = goal;
    }
    if (folk)
        shade(tn.p[1].x, tn.p[1].y, 74), shade(tn.p[0].x, tn.p[0].y, 74);
    if (folk && tn.b.live)
        shade(tn.b.x, tn.b.y, 14);
    bool far = tn.b.y < 0;
    if (folk && far && tn.b.y < tn.p[1].y) ball_draw();
    if (folk) player_draw(1);
    if (folk && far && tn.b.y >= tn.p[1].y) ball_draw();
    struct pic n = pic_of(P_NET);
    blit(P_NET, SW / 2 - n.w / 2, see_y(0, 0) - 27, false, 0, 0);
    if (folk && !far && tn.b.y < tn.p[0].y) ball_draw();
    if (folk) player_draw(0);
    if (folk && !far && tn.b.y >= tn.p[0].y) ball_draw();
}
static const char *points_of(int i, char *b)
{
    static const char *const n[4] = { "0", "15", "30", "40" };
    if (tn.tie) return number(b, tn.pts[i]), b;
    if (tn.pts[i] > 3) return "Ad";
    return n[tn.pts[i]];
}
static void score_draw(int x, int y)
{
    int w = 86 + tn.played * 12;
    char b[8];
    frame(x, y, w + 48, 32, 0x8078c0);
    for (int i = 0; i < 2; i++) {
        int r = i ? 0 : 1, ty = y + 3 + r * 13;         /* the far one above */
        if (serving() == i)
            blit(P_BALL + 1, x + 4, ty + 3, false, 0, 0);
        write_at(x + 13, ty, first_name(i), who_col[tn.p[i].who]);
        for (int k = 0; k < tn.played; k++)
            number(b, tn.was[k][i]), write_mid(x + 88 + k * 12, ty, b, tn.was[k][i] > tn.was[k][!i] ? 0xffffff : 0x9890c0);
        number(b, tn.games[i]);
        if (tn.phase != P_OVER)
            write_mid(x + w + 2, ty, b, 0xffe060), write_mid(x + w + 28, ty, points_of(i, b), 0xffffff);
    }
}
static int cup_list(int *who)                           /* those to be beaten, in order */
{
    static const uint8_t order[PEOPLE] = { 2, 1, 0, 4, 6, 5, 3, 7 };
    int n = 0;
    for (int i = 0; i < PEOPLE; i++)
        if (order[i] != prefs.who[0])
            who[n++] = order[i];
    return n;
}
static void dim(int much)
{
    for (int y = 0; y < SH; y++)
        for (int x = 0; x < SW; x++)
            scr[y][x] = mixed(scr[y][x], 0x181440, much);
}
static bool row_on(int r)
{
    if (together >= 0 && r == R_GAME) return false;
    if (prefs.game == G_CUP) return r == R_GAME || r == R_A || r >= R_GAMES;
    return r != R_LEVEL || prefs.game != G_TWO;
}
static int row_y(int r) { return r == R_GO ? 207 : 30 + r * 24; }
static const char *setting(int r, char *b)
{
    switch (r) {
    case R_GAME: return game_name[prefs.game];
    case R_A: return people[prefs.who[0]].name;
    case R_B: return prefs.game == G_CUP ? "All of them" : people[prefs.who[1]].name;
    case R_LEVEL: return prefs.game == G_CUP ? "Harder and harder" : level_name[prefs.level];
    case R_COURT: return prefs.game == G_CUP ? "All of them" : courts[prefs.court].name;
    case R_GAMES: { int n = number(b, first_to[prefs.games]); const char *s = " games"; do b[n++] = *s; while (*s++); return b; }
    default: return prefs.sets ? "Best of three" : "One";
    }
}
static void menu_draw(void)
{
    static const char *const what[ROWS] = { "Play", "You are", "Against", "They are", "Where", "A set is", "Sets", "" };
    dim(200);
    write_mid(SW / 2, 9, "Knock up!", 0xe4f860);
    for (int r = 0; r < ROWS; r++) {
        int y = row_y(r);
        bool on = r == ui.row, ok = row_on(r);
        char b[16];
        if (r == R_GO) {
            frame(SW / 2 - 50, y, 100, 21, on ? 0xffffff : 0x70c0ff);
            box(SW / 2 - 47, y + 3, 94, 15, on ? 0x3888e0 : 0x2860b8, 256);
            write_mid(SW / 2, y + 4, "On court!", 0xffffff);
            continue;
        }
        frame(78, y, 228, 20, on ? 0xe4f860 : 0x504890);
        write_at(86, y + 3, r == R_A && prefs.game == G_TWO ? "Player one" : r == R_A && prefs.game == G_WATCH ? "Near" : r == R_B && prefs.game == G_TWO ? "Player two" : what[r], ok ? 0xb8b0e8 : 0x605890);
        write_mid(224, y + 3, setting(r, b), !ok ? 0x605890 : on ? 0xffffff : 0xe0dcff);
        if (on)
            write_mid(156, y + 3, "<", 0xe4f860), write_mid(296, y + 3, ">", 0xe4f860);
    }
    for (int i = 0; i < 2; i++) {
        int x = i ? 326 : 18, w = prefs.who[i], who[PEOPLE];
        if (i && prefs.game == G_CUP)
            w = who[prefs.stage % cup_list(who)];
        blit(P_FACE + w, x, 34, i, 0, 0);
        blit(P_HERO + w * 4 + (ui.row == R_A + i ? 2 : 0) + (int)(ui.t / 14) % 2, x + 20 - 36, 76, i, 0, 0);
        paragraph(x - 16, 152, 74, people[w].what, who_col[w], true, true);
    }
}
static void cup_draw(void)
{
    int who[PEOPLE], n = cup_list(who), at = prefs.stage;
    dim(200);
    write_mid(SW / 2, 8, "The Strawberry Cup", 0xffd050);
    for (int i = 0; i < n; i++) {
        int x = 17 + i * 51, y = 32;
        blit(P_FACE + who[i], x, y, false, 0x181440, i > at ? 150 : i < at ? 90 : 0);
        if (i == at)
            for (int k = 0; k < 4; k++)
                box(x - 2 + (k == 1) * 42, y - 2 + (k == 3) * 42, k < 2 ? 2 : 44, k < 2 ? 44 : 2, ui.t / 16 % 2 ? 0xffffff : 0xffd050, 256);
        if (i < at)
            write_mid(x + 20, y + 26, "Beaten", 0x90f080);
    }
    int o = who[at], me = prefs.who[0];
    blit(P_HERO + me * 4 + (int)(ui.t / 14) % 2, 40, 104, false, 0, 0), blit(P_HERO + o * 4 + (int)(ui.t / 14 + 1) % 2, SW - 112, 104, true, 0, 0);
    write_mid(76, 180, people[me].name, who_col[me]), write_mid(SW - 76, 180, people[o].name, who_col[o]);
    blit(P_CUP, SW / 2 - 20, 92, false, 0, 0);
    write_mid(SW / 2, 146, at == n - 1 ? "The Final" : at == n - 2 ? "Semi-final" : "Next match", 0xffffff);
    write_mid(SW / 2, 160, courts[at % COURTS].name, 0xc0b8f0);
    write_mid(SW / 2, 196, people[o].what, 0xffffff);
    if (ui.t / 32 % 4)
        write_mid(SW / 2, 216, "Press Space", 0xe4f860);
}
static void stats_draw(void)
{
    static const char *const what[5] = { "Points", "Winners", "Aces", "Double faults", "Fastest, km/h" };
    int w = tn.champion;
    char b[8];
    frame(72, 44, 240, 150, who_col[tn.p[w].who]);
    write_mid(SW / 2, 50, people[tn.p[w].who].name, who_col[tn.p[w].who]);
    write_mid(SW / 2, 64, "wins the match!", 0xffffff);
    blit(P_FACE + tn.p[0].who, 80, 52, false, 0, 0), blit(P_FACE + tn.p[1].who, 264, 52, true, 0, 0);
    for (int k = 0; k < 5; k++) {
        const uint16_t *v = k == 0 ? tn.total : k == 1 ? tn.winners : k == 2 ? tn.aces : k == 3 ? tn.doubles : tn.fastest;
        write_mid(SW / 2, 98 + k * 14, what[k], 0xb8b0e8);
        number(b, v[0]), write_mid(100, 98 + k * 14, b, v[0] > v[1] ? 0xffffff : 0x9890c0);
        number(b, v[1]), write_mid(284, 98 + k * 14, b, v[1] > v[0] ? 0xffffff : 0x9890c0);
    }
    if (ui.over > 60)
        write_mid(SW / 2, 175, "Press Space", 0xe4f860);
}
static void game_draw(void)
{
    clip(0, 0, SW, SH);
    court_draw();
    switch (ui.screen) {
    case U_TITLE:
        blit(P_LOGO, (SW - pic_of(P_LOGO).w) / 2, 62, false, 0, 0);
        box(0, 190, SW, 42, 0x181440, 120);
        if (ui.t / 32 % 4)
            write_mid(SW / 2, 196, "Press Space", 0xffffff);
        blit(P_OWNER, SW / 2 - pic_of(P_OWNER).w / 2, 213, false, 0, 0);
        return;
    case U_MENU: menu_draw(); return;
    case U_CUP: cup_draw(); return;
    case U_TROPHY: {
        int w = prefs.who[0];
        dim(150);
        for (int i = 0; i < 60; i++)
            box((i * 97 + (int)ui.t * (1 + i % 2) / 3) % SW, (i * 61 + (int)ui.t * (2 + i % 3) / 2) % SH, 3, 2 + (int)(ui.t / 6 + (uint32_t)i) % 3, who_col[i % PEOPLE], 256);
        blit(P_CUP, SW / 2 - 20, 40 - tn_abs(gl_sin((int)ui.t * 3)) * 8 / 4096, false, 0, 0);
        blit(P_HERO + w * 4 + 2 + (int)(ui.t / 12) % 2, SW / 2 - 36, 86, false, 0, 0);
        write_mid(SW / 2, 166, people[w].name, who_col[w]), write_mid(SW / 2, 182, "has won the Strawberry Cup!", 0xffffff);
        write_mid(SW / 2, 206, "Cream is served on the lawn.", 0xffe8a0);
        return;
    }
    }
    score_draw(4, 4);
    char b[24];
    if (ui.served && tn.phase == P_RALLY && tn.rally < 4) {
        int n = number(b, ui.served);
        const char *s = " km/h";
        do b[n++] = *s; while (*s++);
        write_at(SW - 8 - words_wide(b), 6, b, 0xffe060);
    } else if (tn.rally > 5 && tn.phase != P_WAIT) {
        const char *s = "Rally ";
        int n = 0;
        while (*s) b[n++] = *s++;
        number(b + n, tn.rally);
        write_at(SW - 8 - words_wide(b), 6, b, 0xffffff);
    }
    if (ui.said_t)
        bubble(SW - 14, 56, ui.said);
    if (tn.phase < P_RALLY && !tn.p[serving()].kind && tn.total[0] + tn.total[1] < 8)
        write_mid(SW / 2, 222, tn.phase == P_WAIT ? "Press to throw it up" : "Now hit it, when it shines", 0xffffff);
    if (tn.phase == P_OVER && ui.over > 100)
        stats_draw();
    if (ui.paused) {
        frame(SW / 2 - 90, 90, 180, 46, 0xe4f860);
        write_mid(SW / 2, 98, "Quiet, please", 0xe4f860), write_mid(SW / 2, 114, "P goes on, Esc gives up", 0xffffff);
    }
}

/* ---- from one to the next ---- */
static void match_new(int a, int b, int ka, int kb, int court)
{
    tn_new(dice ^ ui.t * 2654435761u, a, b, ka, kb, court, first_to[prefs.games], 1 + prefs.sets);
    for (int i = 0; i < 10; i++) marks[i].t = 0;
    for (int i = 0; i < 6; i++) trail[i].z = 0;
    ui.over = 0, ui.said_t = 0, ui.paused = 0, ui.cheer = 0, ui.served = 0;
}
static void to_title(void)
{
    ui.screen = U_TITLE, ui.quiet = 1;
    int a = toss(PEOPLE), b = (a + 1 + toss(PEOPLE - 1)) % PEOPLE;
    match_new(a, b, 3, 3, toss(COURTS));
    play_music(MU_TITLE);
}
static void to_menu(void)
{
    if (ui.screen >= U_PLAY || ui.screen == U_CUP)
        to_title();
    ui.screen = U_MENU, ui.row = R_GO;
}
static void on_court(void)
{
    ui.screen = U_PLAY, ui.quiet = 0;
    if (prefs.game == G_CUP) {
        int who[PEOPLE], n = cup_list(who), i = prefs.stage;
        match_new(prefs.who[0], who[i], 0, 1 + i * (LEVELS - 1) / (n - 1), i % COURTS);
    } else {
        match_new(prefs.who[0], prefs.who[1], prefs.game == G_WATCH ? prefs.level : 0, prefs.game == G_TWO ? 0 : prefs.level, prefs.court);
    }
    play_music(MU_NONE);                                /* quiet, please */
    join(first_name(serving()), " to serve", 0);
}
static void start_game(void)
{
    if (prefs.game == G_CUP) {
        if (prefs.cup_who != prefs.who[0])              /* somebody else's cup */
            prefs.stage = 0, prefs.cup_who = prefs.who[0];
        ui.screen = U_CUP, play_music(MU_CUP);
    } else {
        on_court();
    }
    keep();
}
static void match_done(void)
{
    if (prefs.game != G_CUP) {
        to_menu();
        return;
    }
    int who[PEOPLE], n = cup_list(who);
    if (tn.champion == 0 && ++prefs.stage >= n) {
        prefs.stage = 0, prefs.cups++;
        ui.screen = U_TROPHY, ui.over = 0, ui.t = 0;
        play_sound(SO_CHEER);
    } else {
        ui.screen = U_CUP;
    }
    play_music(MU_CUP);
    keep();
}
static void change_row(int by)
{
    if (!row_on(ui.row)) {
        play_sound(SO_CLICK);
        return;
    }
    switch (ui.row) {
    case R_GAME: prefs.game = (uint8_t)((prefs.game + by + GAMES) % GAMES); break;
    case R_A: prefs.who[0] = (uint8_t)((prefs.who[0] + by + PEOPLE) % PEOPLE); break;
    case R_B: prefs.who[1] = (uint8_t)((prefs.who[1] + by + PEOPLE) % PEOPLE); break;
    case R_LEVEL: prefs.level = (uint8_t)((prefs.level - 1 + by + LEVELS) % LEVELS + 1); break;
    case R_COURT: prefs.court = (uint8_t)((prefs.court + by + COURTS) % COURTS), tn.court = prefs.court; break;
    case R_GAMES: prefs.games = (uint8_t)((prefs.games + by + 3) % 3); break;
    case R_SETS: prefs.sets ^= 1; break;
    }
    if (prefs.game == G_CUP && prefs.cup_who != prefs.who[0])
        prefs.stage = 0;
    play_sound(SO_PICK);
}
static void escape(void)
{
    if (ui.screen == U_PLAY && tn.phase != P_OVER && !ui.paused) ui.paused = 1;
    else if (ui.screen == U_MENU && together < 0) ui.screen = U_TITLE;
    else if (ui.screen != U_TITLE) to_menu();
}
static void go_on(void)                                 /* Space, or a click, where there is only one way */
{
    if (ui.screen == U_TITLE) to_menu(), play_sound(SO_PICK);
    else if (ui.screen == U_CUP) on_court();
    else if (ui.screen == U_TROPHY && ui.over > 90) to_menu();
    else if (ui.screen == U_PLAY && tn.phase == P_OVER && ui.over > 60) match_done();
}
static void game_step(int in0, int in1)
{
    int now = in0 | in1 << 8, was = ui.held, fresh = (now & ~was) | (now & ~was) >> 8;
    ui.held = (uint16_t)now, ui.t++;
    toss(2);
    if (ui.paused)
        return;
    if (ui.screen == U_MENU) {
        if (fresh & IN_U) ui.row = (uint8_t)((ui.row + ROWS - 1) % ROWS), play_sound(SO_CLICK);
        if (fresh & IN_D) ui.row = (uint8_t)((ui.row + 1) % ROWS), play_sound(SO_CLICK);
        if (ui.row != R_GO && fresh & (IN_L | IN_R | IN_HIT)) change_row(fresh & IN_L ? -1 : 1);
        else if (fresh & IN_HIT) { start_game(); return; }
    } else if (fresh & IN_HIT && (ui.screen != U_PLAY || tn.phase == P_OVER)) {
        int s = ui.screen;
        go_on();
        if (ui.screen != s || s != U_PLAY)
            return;
    }
    if (ui.screen == U_TROPHY || (ui.screen == U_PLAY && tn.phase == P_OVER))
        ui.over++;
    if (ui.screen != U_PLAY)
        in0 = in1 = 0;
    else if (tn.p[1].kind)                              /* alone: either hand will do */
        in0 |= in1;
    for (int i = 5; i > 0; i--) trail[i] = trail[i - 1];
    trail[0].x = tn.b.x, trail[0].y = tn.b.y, trail[0].z = tn.b.live && tn.phase == P_RALLY ? tn.b.z : 0;
    int phase = tn.phase, pts = tn.total[0] + tn.total[1];
    tn_step(in0, in1);
    if (phase == P_TOSS && tn.phase == P_RALLY)
        ui.served = tn.b.speed;
    if (tn.phase == P_WAIT && phase == P_DONE && pts != tn.total[0] + tn.total[1])
        call_score();
    if (tn.phase == P_OVER && ui.screen != U_PLAY && ++ui.over > 300)
        match_new(tn.p[1].who, toss(PEOPLE), 3, 3, (tn.court + 1) % COURTS);
    if (ui.said_t) ui.said_t--;
    if (ui.cheer) ui.cheer--;
    for (int i = 0; i < 10; i++)
        if (marks[i].t) marks[i].t--;
}
static void game_click(int x, int y)
{
    if (ui.paused) {
        ui.paused = 0;
    } else if (ui.screen == U_MENU) {
        for (int r = 0; r < ROWS; r++)
            if (y >= row_y(r) && y < row_y(r) + 21 && x >= 78 && x < 306) {
                ui.row = (uint8_t)r;
                if (r == R_GO) start_game();
                else change_row(x > 140 && x < 172 ? -1 : 1);
                return;
            }
    } else {
        go_on();
    }
}
static void game_first(void)
{
    if (prefs.magic != NB_MAGIC || prefs.game >= GAMES || prefs.who[0] >= PEOPLE || prefs.who[1] >= PEOPLE || prefs.level < 1 || prefs.level > LEVELS || prefs.court >= COURTS || prefs.games > 2 || prefs.sets > 1 || prefs.stage > 6) {
        memset(&prefs, 0, sizeof prefs);
        prefs.magic = NB_MAGIC, prefs.who[1] = 2, prefs.level = 1, prefs.games = 1, prefs.game = G_ONE;
    }
    to_title();
}
