#pragma once
/*
 * What Square Go looks like, on a small screen of 384 x 240, and how one
 * screen leads to another (original). The program gives it the keys and the
 * noise; the test does without either.
 */
#include "apps/squarego/art.gen.h"
#include "apps/common/small.h"
#include "apps/squarego/fight.h"

static void play_sound(int id);                         /* the program's */
static void play_music(int id);
static void keep(void);
enum { MU_NONE, MU_TITLE, MU_CHOOSE, MU_FIGHT, MU_FIGHT2, MU_FIGHT3, MU_END, MU_LAST = MU_END };
enum { U_TITLE, U_MENU, U_CHOOSE, U_VERSUS, U_PLAY, U_AFTER, U_END };
enum { G_TOUR, G_ONE, G_TWO, G_WATCH, GAMES };
enum { V_GAME, V_LEVEL, V_ROUNDS, V_GO, ROWS };
enum { SG_MAGIC = 0x53473130, GROUND = 214, FARM = 184 };
static struct { uint32_t magic; uint8_t game, who[2], level, rounds, no_music, no_sound, crowns, tour_who, stage; } prefs;
static struct { uint8_t screen, paused, row, picking, sure[2], after; uint32_t t; int over, said_t, said, note_t, tour[PEOPLE], grudge; uint16_t held; } ui;
static const char *const game_name[GAMES] = { "The Kingdom Tour", "One fight", "Two players", "Let them get on with it" };
static const char *const level_name[LEVELS + 1] = { "", "Gentle", "Keen", "Serious", "Fierce" };
static const char *const place_name[PEOPLE] = { "Kirk hall, Dunfermline", "The Lang Toun, Kirkcaldy", "School dinners, Cowdenbeath", "Carnegie Library, Dunfermline", "The Glen, Dunfermline", "By the Bridge, North Queensferry", "Ceres Games", "A back wall, Anstruther" };
static const uint32_t who_col[PEOPLE] = { 0xf890b8, 0xf8e040, 0x90d0ff, 0xa8d088, 0xff9080, 0xffb050, 0x70e0c0, 0xc8b0ff };
/* what it is about, this time */
static const char *const grudges[] = {
    "The last steak bridie in the shop.", "Somebody parked across somebody's drive.", "Who had the good spot at Aberdour beach.", "Whether you say chips or a fish supper.",
    "A borrowed ladder. Four years ago.", "Somebody sat in somebody's seat on the bus.", "It was said that Kirkcaldy smells of lino.", "Salt and vinegar, or salt and sauce.",
    "Pushing in at the Links Market.", "Somebody said it was just a wee bit of haar.", "The wrong bin, on the wrong day.", "Who really won the raffle.",
    "Somebody asked if Fife is near Dundee.", "A slow lane, on the Bridge, at half past five.", "Somebody called it a scone. The other way.", "Nobody remembers. That's the worst of it.",
};
static const char *const last_word[PEOPLE][3] = {
    { "That'll be three pound fifty, son.", "I've had worse at a christening.", "And you can put that jumper back." },
    { "Stop. Look. Listen. Lie down.", "Thirty years. Nobody crosses me.", "Right, over you go." },
    { "You'll eat it and you'll like it.", "It takes a lang spoon to sup with a Fifer.", "Who's wanting seconds?" },
    { "Wheesht.", "That's you overdue.", "There is a fine for that." },
    { "I only came up for the weekend.", "It's called a tradition.", "Mind the bells." },
    { "I can fit you in a week on Tuesday.", "You'll have had your tea.", "That'll need a skip." },
    { "That's how we do it in Ceres.", "Timber!", "You're awfy light, are you not?" },
    { "It was like that when I got here.", "Meow. That means you lost.", "Is that a fish supper?" },
};
static const char *const ending[PEOPLE] = {
    "Maureen has beaten all of Fife and is home for her tea. The jumble sale raised eleven pounds. Nobody has asked for their money back.",
    "Big Alan walked the length of the Lang Toun with his pole held high. Every car stopped. Two of them have still not dared to move.",
    "Doreen is Champion of the Kingdom. Stovies are now served in Cowdenbeath at breakfast, dinner and tea. There have been no complaints. None.",
    "Nigel has brought peace to Fife. You could hear a pin drop in Dunfermline. He heard it, and he has written to the pin.",
    "Barnaby won, and was given the freedom of the Glen. The peacocks have learned the dance. They won't stop.",
    "Kev has finished them all, which is the first thing he has ever finished. He'll be back on Tuesday to do the snagging.",
    "Morag threw the last of them clean over West Lomond. They were found in Kinross, very sorry about the whole thing.",
    "Edwin rules the Kingdom of Fife. He has done nothing about it since, apart from a fish supper in Anstruther and a long sleep on the harbour wall.",
};

static int together = -1;                               /* with the house next door: which side is mine (apps/common/sidebyside.h) */
static uint32_t dice = 77;                              /* its own: the fight must not notice */
static int toss(int n) { dice = dice * 1103515245u + 12345u; return (int)((dice >> 12) % (uint32_t)n); }
static bool quiet(void) { return ui.screen != U_PLAY; }
static struct { int16_t x, y; uint8_t kind, what, t; } bang[24];
static int bang_next;
static void fg_sound(int id) { if (!quiet()) play_sound(id); }
static void fg_bang(int kind, int x, int y, int what)
{
    bang[bang_next].x = (int16_t)x, bang[bang_next].y = (int16_t)y, bang[bang_next].kind = (uint8_t)kind, bang[bang_next].what = (uint8_t)what, bang[bang_next].t = 1;
    bang_next = (bang_next + 1) % 24;
}
static void fg_said(int what) { ui.said = what, ui.said_t = what == SAY_ROUND ? 68 : what == SAY_GO ? 42 : 110; }

/* ---- painting ---- */
static void big_words(int x, int y, const char *s, int z, uint32_t c, uint32_t c2)     /* z times the size, in the middle, light to dark */
{
    int w = words_wide(s) * z, x0 = x - w / 2;
    for (int pass = 0; pass < 2; pass++) {
        int at = x0;
        for (const char *q = s; *q; q++) {
            if (*q < 32 || *q > 126) continue;
            struct pic p = pic_of(P_FONT + *q - 32);
            for (int r = 0; r < p.h; r++)
                for (int k = 0; k < p.w; k++) {
                    if (!p.px[r * p.w + k]) continue;
                    if (!pass) box(at + k * z - 2, y + r * z - 2, z + 4, z + 5, 0x181024, 256);
                    else box(at + k * z, y + r * z, z, z, mixed(c, c2, r * 256 / 12 > 256 ? 256 : r * 256 / 12), 256);
                }
            at += p.w * z;
        }
    }
}
static void frame(int x, int y, int w, int h, uint32_t c) { box(x - 2, y - 2, w + 4, h + 4, 0x181024, 256), box(x - 1, y - 1, w + 2, h + 2, c, 256), box(x, y, w, h, 0x201838, 256); }
static void dim(int much) { box(0, 0, SW, SH, 0x100820, much); }
static void put_mid(int i, int x, int y, bool flip) { struct pic p = pic_of(i); blit(i, x - p.w / 2, y - p.h / 2, flip, 0, 0); }
static void figure(int who, int pose, int x, int y, int face, uint32_t tint, int much)   /* feet at x, y */
{
    int i = P_FIG + who * POSES + pose, dx = fig_at[who][pose][0], dy = fig_at[who][pose][1];
    blit(i, face > 0 ? x + dx : x - dx - pic_of(i).w, y + dy, face < 0, tint, much);
}
static void shade_under(int x, int w, int much)
{
    static const uint8_t wide[5] = { 10, 14, 16, 14, 10 };
    for (int r = 0; r < 5; r++) { int k = w * wide[r] / 16; box(x - k, GROUND - 2 + r, k * 2, 1, 0x100820, much); }
}
static const int16_t stood[PEOPLE][7] = {              /* where they watch from; the rest is empty */
    { 60, 118, 170, 262, 306, 372, 0 }, { 40, 74, 150, 198, 248, 318, 382 }, { 26, 96, 0 }, { 60, 176, 330, 396, 0 }, { 36, 156, 226, 268, 352, 392, 0 }, { 60, 118, 210, 338, 0 }, { 106, 180, 262, 292, 340, 0 }, { 0 },
};
static void place_draw(int k, int cam)                  /* cam: 0 to 96 dots */
{
    int sway = (int)ui.t / 7;
    blit(P_BACK + k, -(cam * 58 / 96), 0, false, 0, 0);
    for (int i = 0; i < 7 && stood[k][i]; i++) {
        int x = stood[k][i] - cam * 58 / 96, wild = fg.shake || fg.phase == R_DONE, up = wild ? (sway + i) % 2 : (sway / 4 + i * 5) % 9 == 0;
        blit(P_CROWD + (i * 5 + k * 3) % 6 * 2 + up, x - 15, 128 - (wild ? (sway + i * 3) % 3 : 0), i & 1, 0, 0);
    }
    struct pic p = pic_of(P_FLOOR + k);
    uint32_t pal[256];
    for (int c = 0; c < p.n; c++) pal[c] = sm32(p.pal + 4 * c);
    for (int r = 0; r < p.h && FARM + r < SH; r++) {    /* nearer rows slide faster */
        int f = 154 + r * 34 / 10, x0 = p.w / 2 - 192 + (cam - 48) * f / 256;
        const uint8_t *from = p.px + r * p.w;
        for (int x = 0; x < SW; x++) scr[FARM + r][x] = pal[from[x0 + x < 0 ? 0 : x0 + x >= p.w ? p.w - 1 : x0 + x]];
    }
}
static void fight_draw(void)
{
    int cam = fg.cam / Q, shake = fg.shake ? (fg.shake & 1 ? 2 : -2) : 0;
    place_draw(fg.place, cam);
    if (fg.flash) box(0, 0, SW, SH, 0x080418, 168);
    for (int i = 0; i < 2; i++) {
        struct man *p = &fg.m[i];
        int up = p->y / Q;
        shade_under(p->x / Q - cam, p->state == S_DOWN ? 34 : 22 - up / 10, 130 - (up > 100 ? 100 : up));
    }
    int front = fg.flash ? fg.flash_by : fg.m[1].state == S_MOVE || fg.m[1].state == S_AIRMOVE ? 1 : 0;        /* the busy one in front */
    if (fg.m[0].state == S_MOVE || fg.m[0].state == S_AIRMOVE) front = fg.flash ? front : 0;
    for (int k = 0; k < 2; k++) {
        int i = k ? front : !front;
        struct man *p = &fg.m[i];
        int x = p->x / Q - cam, y = GROUND - p->y / Q + (i ? 0 : 1);
        if (fg.stop && (p->state == S_HURT || p->state == S_FLY || p->state == S_BLOCK)) x += fg.stop & 1 ? 2 : -2;
        bool same = fg.m[0].who == fg.m[1].who && i, lit = fg.stop > 3 && fg.stop / 2 % 2 && (p->state == S_HURT || p->state == S_FLY);
        if (p->safe && p->state == S_FREE && ui.t / 2 % 2) lit = true;
        if (fg.flash && fg.flash_by == i) glow(x, y - 44, 60 - fg.flash / 2, who_col[p->who], 150);
        figure(p->who, p->pose, x, y, p->face, lit ? 0xffffff : same ? 0x4060f0 : 0, lit ? 120 : same ? 70 : 0);
        if (p->state == S_DIZZY)
            for (int s = 0; s < 3; s++) {
                int a = ((int)ui.t * 4 + s * 64) & 255, sx = a < 128 ? a - 64 : 192 - a, sy = a < 128 ? 3 : -3;
                put_mid(P_BANG + 12 + ((int)ui.t / 6 + s) % 2, x + sx * 20 / 64, y - 82 + sy, false);
            }
    }
    for (int i = 0; i < SHOTS; i++) {
        const struct shot *s = &fg.s[i];
        if (s->on) put_mid(P_FLY + s->kind * 2 + s->t / 5 % 2, s->x / Q - cam, GROUND - s->y / Q - (s->kind == T_LOG ? 40 : 0), s->vx < 0);
    }
    for (int i = 0; i < 24; i++) {
        if (!bang[i].t) continue;
        int k = bang[i].kind, f = (bang[i].t - 1) / 4, x = bang[i].x - cam, y = GROUND - bang[i].y;
        if (k == B_SPLAT) put_mid(P_SPLAT + bang[i].what * 2 + (f > 1), x, y, false);
        else put_mid(P_BANG + (k == B_HIT ? 0 : k == B_BIG ? 3 : k == B_BLOCK ? 6 : 9) + (f > 2 ? 2 : f), x, y, false);
    }
    if (shake)                                          /* all of it, a little up or down */
        for (int r = 0; r < SH; r++) {
            int y = shake > 0 ? r : SH - 1 - r, from = y + shake;
            if (from >= 0 && from < SH) for (int x = 0; x < SW; x++) scr[y][x] = scr[from][x];
        }
}
static void bar(int x, int y, int w, int h, int v, int was, bool right, uint32_t c, uint32_t c2)       /* v and was of 1000; right: it empties toward the right */
{
    box(x - 2, y - 2, w + 4, h + 4, 0x181024, 256), box(x - 1, y - 1, w + 2, h + 2, 0xf4f0ff, 256), box(x, y, w, h, 0x481828, 256);
    for (int k = 0; k < 2; k++) {
        int n = (k ? v : was) * w / 1000, x0 = right ? x + w - n : x;
        if (n <= 0) continue;
        box(x0, y, n, h, k ? c : 0xf0d8d0, 256);
        if (k) box(x0, y + h * 2 / 3, n, h - h * 2 / 3, c2, 256), box(x0, y, n, 1, mixed(c, 0xffffff, 150), 256);
    }
}
static void score_draw(void)
{
    char t[12];
    for (int i = 0; i < 2; i++) {
        struct man *p = &fg.m[i];
        const char *n = people[p->who].name;
        int x = i ? SW - 162 : 34, fx = i ? SW - 30 : 2;
        bool low = p->dignity < 260, full = p->huff >= FULL;
        uint32_t c = low ? (ui.t / 8 % 2 ? 0xff5038 : 0xf8a030) : p->dignity < 560 ? 0xf8d038 : 0x60d850;
        bar(x, 8, 128, 10, p->dignity, p->shown, !i, c, mixed(c, 0x301030, 80));
        struct pic f = pic_of(P_FACE + p->who);
        for (int r = 0; r < 28; r++)
            for (int k = 0; k < 28; k++) {
                int q = f.px[(r * 44 / 28) * f.w + (i ? 27 - k : k) * 44 / 28];
                if (q) scr[3 + r][fx + k] = sm32(f.pal + 4 * q);
            }
        write_at(i ? SW - 34 - words_wide(n) : 34, 20, n, who_col[p->who]);
        for (int r = 0; r < fg.to_win; r++) {
            int rx = i ? SW - 160 + r * 11 : 152 - r * 11;
            box(rx, 22, 8, 8, 0x181024, 256), box(rx + 1, 23, 6, 6, r < fg.wins[i] ? 0xf8d040 : 0x504870, 256);
            if (r < fg.wins[i]) box(rx + 2, 24, 2, 2, 0xfffff0, 256);
        }
        int hx = i ? SW - 118 : 10;                     /* the Huff */
        uint32_t h = full ? (ui.t / 5 % 2 ? 0xfff080 : 0xf88030) : 0x58a8f8;
        bar(hx, 227, 108, 6, p->huff, p->huff, i, h, mixed(h, 0x301060, 90));
        if (full) write_at(i ? hx + 108 - words_wide("IN A HUFF!") : hx, 212, "IN A HUFF!", ui.t / 5 % 2 ? 0xfff080 : 0xf88030);
        if (fg.m[!i].combo > 1 && fg.m[!i].state != S_DOWN && ui.screen == U_PLAY) {
            char s[24];
            int k = number(s, fg.m[!i].combo);
            for (const char *q = " IN A ROW"; *q; q++) s[k++] = *q;
            s[k] = 0;
            write_at(i ? SW - 8 - words_wide(s) : 8, 48, s, 0xfff080);
        }
    }
    int sec = (fg.clock + 59) / 60, k = 0;
    if (sec < 10) t[k++] = '0';
    number(t + k, sec);
    big_words(SW / 2, 4, t, 2, sec < 10 && ui.t / 10 % 2 ? 0xff7060 : 0xffffff, sec < 10 ? 0xf83040 : 0xf8c848);
}
static void said_draw(void)
{
    static const char *const nth[8] = { "ROUND ONE", "ROUND TWO", "ROUND THREE", "ROUND FOUR", "ROUND FIVE", "ROUND SIX", "LAST ROUND", "LAST ROUND" };
    if (!ui.said_t) return;
    int in = ui.said_t > 100 ? (ui.said_t - 100) * 2 : 0;
    switch (ui.said) {
    case SAY_ROUND: big_words(SW / 2, 86, nth[fg.round & 7], 3, 0xffffff, 0x70b0ff); break;
    case SAY_GO: big_words(SW / 2, 78 + (int)ui.t % 2, "SQUARE GO!", 4, 0xfff080, 0xf03020); break;
    case SAY_OUT: big_words(SW / 2, 82 - in, "PURE MORTIFIED!", 3, 0xfff080, 0xf03020); break;
    case SAY_CLEAN: big_words(SW / 2, 74 - in, "PURE MORTIFIED!", 3, 0xfff080, 0xf03020), big_words(SW / 2, 120, "No a scratch", 2, 0xffffff, 0x70e0c0); break;
    case SAY_TIME: big_words(SW / 2, 82 - in, "TIME, PLEASE!", 3, 0xffffff, 0x70b0ff); break;
    case SAY_DRAW: big_words(SW / 2, 82 - in, "HONOURS EVEN", 3, 0xffffff, 0x70b0ff); break;
    }
}

/* ---- the screens about it ---- */
static int row_y(int r) { return 128 + r * 21 + (r == V_GO ? 4 : 0); }
static const char *setting(int r)
{
    static const char *const rounds[3] = { "One round", "Best of three", "Best of five" };
    return r == V_GAME ? game_name[prefs.game] : r == V_LEVEL ? level_name[prefs.level] : r == V_ROUNDS ? rounds[prefs.rounds] : prefs.game == G_TOUR && prefs.stage ? "On with the tour" : "Choose your fighter";
}
static bool row_on(int r) { return (r != V_LEVEL || prefs.game != G_TWO) && (r != V_GAME || together < 0); }
static void menu_draw(void)
{
    static const char *const label[ROWS] = { "", "They are", "", "" };
    blit(P_LOGO, SW / 2 - 150, 4, false, 0, 0);
    for (int r = 0; r < ROWS; r++) {
        bool at = ui.row == r, on = row_on(r);
        int y = row_y(r), w = 230, x = SW / 2 - w / 2;
        const char *s = setting(r);
        if (r == V_GO) w = 170, x = SW / 2 - w / 2;
        box(x - 1, y - 1, w + 2, 19, 0x181024, 256), box(x, y, w, 17, at ? (r == V_GO ? 0xd83030 : 0x3850a0) : 0x282048, 256), box(x, y, w, 1, at ? 0xffffff : 0x585090, at ? 160 : 256);
        uint32_t c = !on ? 0x706890 : at ? 0xffffff : 0xc8c0e8;
        if (*label[r]) write_at(x + 26, y + 3, label[r], 0x9890c8), write_at(x + w - 26 - words_wide(s), y + 3, s, c);
        else write_mid(SW / 2, y + 3, s, c);
        if (at && r != V_GO && on) write_at(x + 8 - (int)ui.t / 12 % 2, y + 3, "<", 0xfff080), write_at(x + w - 14 + (int)ui.t / 12 % 2, y + 3, ">", 0xfff080);
    }
}
static int chooser(void) { return prefs.game == G_TWO ? 2 : 1; }
static void choose_draw(void)
{
    for (int y = 0; y < SH; y++) box(0, y, SW, 1, mixed(0x382068, 0x101838, y * 256 / SH), 256);
    for (int i = 0; i < 14; i++) {                      /* saltire blue, sliding by */
        int x = (i * 40 + (int)ui.t / 3) % 560 - 100;
        for (int r = 0; r < SH; r += 1) box(x + r / 2, r, 16, 1, 0x4060a8, 40);
    }
    big_words(SW / 2, 4, prefs.game == G_WATCH ? "WHO FIGHTS WHO?" : "WHO ARE YOU?", 2, 0xffffff, 0xf8c848);
    for (int i = 0; i < 2; i++) {
        int w = prefs.who[i];
        bool show = i == 0 || prefs.game != G_TOUR;
        if (!show) continue;
        int x = i ? SW - 62 : 62;
        static const uint8_t breathe[4] = { F_IDLE0, F_IDLE1, F_IDLE2, F_IDLE3 };
        glow(x, 100, 58, who_col[w], 90);
        box(x - 34, 146, 68, 3, 0x181024, 150);
        figure(w, ui.sure[i] ? F_WIN0 + (int)ui.t / 14 % 2 : breathe[ui.t / 9 % 4], x, 147, i ? -1 : 1, 0, 0);
        write_mid(x, 156, people[w].name, who_col[w]);
    }
    for (int k = 0; k < PEOPLE; k++) {
        int x = SW / 2 - 94 + k % 4 * 47, y = 34 + k / 4 * 52;
        bool a = prefs.who[0] == k, b = prefs.who[1] == k && prefs.game != G_TOUR;
        if (a || b) {
            uint32_t c = a && b && ui.t / 8 % 2 ? 0xff6048 : a ? 0x60c0ff : 0xff6048;
            if (!(ui.picking == (a ? 0 : 1) && chooser() == 1) || ui.t / 6 % 3) box(x - 3, y - 3, 50, 50, c, 256);
        }
        blit(P_FACE + k, x, y, false, 0x201040, a || b ? 0 : 90);
    }
    int w = prefs.who[chooser() == 1 ? ui.picking : 0];
    if (prefs.game != G_TWO) {
        frame(98, 140, SW - 196, 96, who_col[w]);
        paragraph(100, 143, SW - 200, people[w].job, 0xffffff, true, true);
        static const char *const stat[3] = { "Quick", "Strong", "Sturdy" };
        int v[3] = { people[w].walk * 10, (people[w].power - 78) * 100 / 40, (people[w].tough - 82) * 100 / 32 };
        for (int s = 0; s < 3; s++) {
            write_at(108 + s * 60, 171, stat[s], 0x9890c8);
            for (int q = 0; q < 5; q++) box(108 + s * 60 + q * 9, 185, 7, 4, v[s] >= q * 20 + 8 ? who_col[w] : 0x403860, 256);
        }
        write_mid(SW / 2, 193, people[w].na, 0xfff080), write_mid(SW / 2, 206, people[w].nb, 0xfff080), write_mid(SW / 2, 219, people[w].nbig, 0xf88030);
    } else {
        write_mid(SW / 2, 186, together >= 0 ? "The arrows, then Space" : "Left: W A S D, then F      Right: the arrows, then Space", 0xc8c0e8);
        write_mid(SW / 2, 204, ui.sure[0] && !ui.sure[1] ? "Waiting for the right" : ui.sure[1] && !ui.sure[0] ? "Waiting for the left" : together >= 0 ? "Or your controller" : "Or a controller each", 0xfff080);
    }
}
static void versus_draw(void)
{
    int a = fg.m[0].who, b = fg.m[1].who, in = ui.t < 16 ? (16 - (int)ui.t) * 14 : 0;
    for (int y = 0; y < SH; y++)
        for (int x = 0; x < SW; x++) {
            int edge = SW / 2 + (SH / 2 - y) / 3, d = x - edge;
            uint32_t c = d < 0 ? 0x2858b0 : 0xb02840;
            scr[y][x] = d > -4 && d < 4 ? 0xfff8d0 : mixed(c, 0x100820, ((x + y * 2 + (d < 0 ? (int)ui.t : -(int)ui.t)) >> 4 & 1 ? 40 : 90) + y / 3);
        }
    blit(P_BUST + a * 3, 26 - in, 34, false, 0, 0), blit(P_BUST + b * 3, SW - 162 + in, 34, true, 0, 0);
    box(0, 160, SW, 80, 0x181024, 256), box(0, 160, SW, 1, 0xfff8d0, 256);
    big_words(84 - in, 12, people[a].name, 2, 0xffffff, who_col[a]), big_words(SW - 84 + in, 12, people[b].name, 2, 0xffffff, who_col[b]);
    big_words(SW / 2, 84, "V", 4, 0xfff080, 0xf03020);
    write_mid(SW / 2, 168, "The matter in hand:", 0x9890c8);
    paragraph(20, 184, SW - 40, grudges[ui.grudge], 0xffffff, true, true);
    write_mid(SW / 2, 214, place_name[fg.place], 0xfff080);
}
static void after_draw(void)
{
    int w = fg.champion > 0 ? 1 : 0, a = fg.m[w].who, b = fg.m[!w].who;
    blit(P_BACK + fg.place, -29, 0, false, 0x180c30, 120);
    box(0, 158, SW, SH - 158, 0x181024, 256), box(0, 158, SW, 1, who_col[a], 256);
    glow(100, 96, 90, who_col[a], 110);
    blit(P_BUST + a * 3 + 1, 42, 32, false, 0, 0), blit(P_BUST + b * 3 + 2, SW - 168, 32, true, 0x301840, 90);
    big_words(SW / 2, 8, people[a].name, 2, 0xffffff, who_col[a]);
    write_mid(SW / 2, 36, "wins the argument", 0xffffff);
    paragraph(24, 170, SW - 48, last_word[a][ui.after % 3], 0xffffff, true, true);
    if (prefs.game == G_TOUR) {
        char t[48]; int n = 0;
        if (w) { for (const char *q = "Space to have another go"; *q; q++) t[n++] = *q; }
        else { n = number(t, prefs.stage); for (const char *q = " down, "; *q; q++) t[n++] = *q; n += number(t + n, PEOPLE - 1 - prefs.stage); for (const char *q = " to go"; *q; q++) t[n++] = *q; }
        t[n] = 0;
        write_mid(SW / 2, 196, t, 0xfff080);
    }
    if (ui.t > 50 && ui.t / 20 % 2) write_mid(SW / 2, 218, "Press Space", 0x9890c8);
}
static void end_draw(void)
{
    int a = prefs.who[0];
    place_draw(a, 48);
    box(0, 0, SW, SH, 0x100820, 40);
    glow(SW / 2, 160, 110, 0xf8d060, 100);
    shade_under(SW / 2, 24, 120), figure(a, F_WIN0 + (int)ui.t / 16 % 2, SW / 2, GROUND, 1, 0, 0);
    for (int i = 0; i < 60; i++) {
        int x = (i * 71 + (int)ui.t * (i % 3 + 1) / 4) % SW, y = (i * 43 + (int)ui.t * (2 + i % 3) / 3) % SH;
        box(x, y, 2 + i % 2, 3, (i % 4 == 0 ? 0xf85868 : i % 4 == 1 ? 0xf8e050 : i % 4 == 2 ? 0x60c0f8 : 0xffffff), 256);
    }
    big_words(SW / 2, 6, "KINGDOM CHAMPION", 2, 0xfff080, 0xf88030);
    int n = paragraph(0, 0, SW - 80, ending[a], 0, true, false);
    frame(34, 38, SW - 68, n * 13 + 8, who_col[a]);
    paragraph(40, 42, SW - 80, ending[a], 0xffffff, true, true);
    if (ui.t > 120 && ui.t / 20 % 2) write_mid(SW / 2, 224, "Press Space", 0xffffff);
}
static void game_draw(void)
{
    clip(0, 0, SW, SH);
    switch (ui.screen) {
    case U_TITLE:
        fight_draw(), dim(70);
        blit(P_LOGO, SW / 2 - 150, 34 + (ui.t < 20 ? -(20 - (int)ui.t) * 8 : 0), false, 0, 0);
        blit(P_OWNER, SW / 2 - pic_of(P_OWNER).w / 2, 224, false, 0, 0);
        if (ui.t / 24 % 2) write_mid(SW / 2, 176, "Press Space", 0xfff080);
        if (prefs.crowns) { char t[40]; int n = number(t, prefs.crowns); for (const char *q = prefs.crowns == 1 ? " Kingdom won" : " Kingdoms won"; *q; q++) t[n++] = *q; t[n] = 0; write_mid(SW / 2, 200, t, 0xf8c848); }
        break;
    case U_MENU: fight_draw(), dim(120), menu_draw(); break;
    case U_CHOOSE: choose_draw(); break;
    case U_VERSUS: versus_draw(); break;
    case U_PLAY: fight_draw(), score_draw(), said_draw(); if (fg.flash) { const struct man *p = &fg.m[fg.flash_by]; big_words(SW / 2, 56, people[p->who].nbig, 2, 0xffffff, who_col[p->who]); } break;
    case U_AFTER: after_draw(); break;
    case U_END: end_draw(); break;
    }
    if (ui.paused) {
        dim(100);
        frame(SW / 2 - 100, 92, 200, 48, 0xf8c848);
        big_words(SW / 2, 95, "Haud on", 2, 0xffffff, 0xf8c848), write_mid(SW / 2, 123, "P goes on, Esc gives up", 0xffffff);
    }
}

/* ---- from one to the next ---- */
static void clear_bangs(void) { for (int i = 0; i < 24; i++) bang[i].t = 0; ui.said_t = 0; }
static void show_match(void) { int a = toss(PEOPLE), b = (a + 1 + toss(PEOPLE - 1)) % PEOPLE; clear_bangs(); fg_new(dice ^ ui.t, a, b, 3, 3, toss(PEOPLE), 2); }
static void go_to(int screen) { ui.screen = (uint8_t)screen, ui.t = 0; }
static void to_title(void) { go_to(U_TITLE), ui.paused = 0, show_match(), play_music(MU_TITLE); }
static void to_menu(void)
{
    if (ui.screen >= U_VERSUS) to_title();
    go_to(U_MENU), ui.row = V_GO;
    play_music(MU_TITLE);
}
static void tour_order(void)                            /* everybody else; Edwin last, or first of all himself */
{
    int n = 0;
    for (int k = 0; k < PEOPLE; k++) { int w = (k + prefs.who[0]) % PEOPLE; if (w != prefs.who[0] && w != EDWIN) ui.tour[n++] = w; }
    if (prefs.who[0] != EDWIN) ui.tour[n] = EDWIN;
}
static void next_fight(void)
{
    int a = prefs.who[0], b = prefs.who[1], ka = 0, kb = prefs.level, place;
    clear_bangs();
    if (prefs.game == G_TOUR) {
        tour_order();
        b = ui.tour[prefs.stage], kb = prefs.level + (prefs.stage >= 5) - (prefs.stage < 2), kb = kb < 1 ? 1 : kb > LEVELS ? LEVELS : kb;
        place = b;
    } else {
        place = toss(2) ? a : toss(PEOPLE);
        if (prefs.game == G_TWO) kb = 0;
        if (prefs.game == G_WATCH) ka = kb;
    }
    fg_new(dice ^ ui.t * 2654435761u, a, b, ka, kb, place, prefs.rounds + 1);
    ui.grudge = toss((int)(sizeof grudges / sizeof *grudges)), ui.after = (uint8_t)toss(3), ui.over = 0;
    go_to(U_VERSUS), play_music(MU_CHOOSE);
    clear_bangs(), keep();
}
static void to_choose(void) { go_to(U_CHOOSE), ui.picking = 0, ui.sure[0] = ui.sure[1] = 0, play_music(MU_CHOOSE); }
static void escape(void)
{
    if (ui.screen == U_PLAY && !ui.paused) ui.paused = 1;
    else if (ui.screen == U_CHOOSE && ui.picking) ui.picking = 0, ui.sure[0] = 0;
    else if (ui.screen == U_MENU && together < 0) go_to(U_TITLE);
    else if (ui.screen != U_TITLE) to_menu();
}
static void change_row(int by)
{
    if (!row_on(ui.row)) return;
    switch (ui.row) {
    case V_GAME: prefs.game = (uint8_t)((prefs.game + by + GAMES) % GAMES); break;
    case V_LEVEL: prefs.level = (uint8_t)((prefs.level - 1 + by + LEVELS) % LEVELS + 1); break;
    case V_ROUNDS: prefs.rounds = (uint8_t)((prefs.rounds + by + 3) % 3); break;
    }
    play_sound(SO_CLICK);
}
static void picked(int i, int fresh)                    /* one of them, at the faces */
{
    int w = prefs.who[i];
    if (ui.sure[i]) return;
    if (fresh & IN_L) w = w % 4 ? w - 1 : w + 3;
    if (fresh & IN_R) w = w % 4 < 3 ? w + 1 : w - 3;
    if (fresh & (IN_U | IN_D)) w ^= 4;
    if (w != prefs.who[i]) prefs.who[i] = (uint8_t)w, play_sound(SO_CLICK);
    if (fresh & IN_HIT) ui.sure[i] = 1, play_sound(w == EDWIN ? SO_MEOW : SO_PICK), ui.over = 0;
}
static void go_on(void)                                 /* Space, or a click, where there is only one way */
{
    switch (ui.screen) {
    case U_TITLE: to_menu(), play_sound(SO_PICK); break;
    case U_VERSUS: if (ui.t > 12) go_to(U_PLAY), fg_said(SAY_ROUND), play_music(MU_FIGHT + fg.place % 3); break;
    case U_AFTER:
        if (ui.t < 30) break;
        if (prefs.game != G_TOUR) to_choose();
        else if (prefs.stage >= PEOPLE - 1) prefs.stage = 0, prefs.crowns += prefs.crowns < 255, go_to(U_END), play_music(MU_END), play_sound(SO_CHEER), keep();
        else next_fight();
        break;
    case U_END: if (ui.t > 90) to_menu(); break;
    }
}
static void game_step(int in0, int in1)                 /* 0 is the player on the left */
{
    int now = in0 | in1 << 8, up = now & ~ui.held, f0 = up & 255, f1 = up >> 8 & 255, fresh = f0 | f1;
    ui.held = (uint16_t)now;
    if (ui.paused) return;
    ui.t++, toss(2);
    if (ui.said_t) ui.said_t--;
    for (int i = 0; i < 24; i++) if (bang[i].t && ++bang[i].t > (bang[i].kind == B_SPLAT ? 16 : 12)) bang[i].t = 0;
    switch (ui.screen) {
    case U_MENU:
        if (fresh & IN_U) ui.row = (uint8_t)((ui.row + ROWS - 1) % ROWS), play_sound(SO_CLICK);
        if (fresh & IN_D) ui.row = (uint8_t)((ui.row + 1) % ROWS), play_sound(SO_CLICK);
        if (ui.row != V_GO && fresh & (IN_L | IN_R | IN_HIT)) change_row(fresh & IN_L ? -1 : 1);
        else if (fresh & IN_HIT) {
            play_sound(SO_PICK);
            if (prefs.game == G_TOUR && prefs.stage) prefs.who[0] = prefs.tour_who, next_fight();
            else to_choose();
            return;
        }
        break;
    case U_CHOOSE:
        if (prefs.game == G_TWO) {
            picked(0, f0), picked(1, f1);
            if (ui.sure[0] && ui.sure[1] && ++ui.over > 40) next_fight();
        } else {
            if (!ui.sure[ui.picking]) picked(ui.picking, fresh);
            else if (++ui.over > 24) {
                if (ui.picking == 0 && prefs.game != G_TOUR) ui.picking = 1, ui.over = 0;
                else { if (prefs.game == G_TOUR) prefs.stage = 0, prefs.tour_who = prefs.who[0]; next_fight(); }
            }
        }
        return;
    case U_PLAY:
        if (prefs.game != G_TWO) in0 |= in1;            /* alone: either hand will do */
        fg_step(in0, in1);
        if (fg.phase == R_OVER && ++ui.over > 6) {
            if (prefs.game == G_TOUR && fg.champion == 0) prefs.stage++;
            go_to(U_AFTER), play_music(MU_CHOOSE), keep();
        }
        return;
    case U_VERSUS: if (ui.t > 240) { go_on(); return; } break;
    default: break;
    }
    if (ui.screen <= U_MENU) {
        fg_step(0, 0);
        if (fg.phase == R_OVER) show_match();
    }
    if (fresh & IN_HIT && ui.screen != U_MENU) go_on();
}
static void game_click(int x, int y)
{
    if (ui.paused) { ui.paused = 0; return; }
    if (ui.screen == U_MENU) {
        for (int r = 0; r < ROWS; r++)
            if (y >= row_y(r) && y < row_y(r) + 18 && x >= 77 && x < 307) {
                ui.row = (uint8_t)r;
                if (r == V_GO) game_step(IN_LIGHT, 0), ui.held = 0;
                else change_row(x < 110 ? -1 : 1);
                return;
            }
    } else if (ui.screen == U_CHOOSE) {
        int k = (x - (SW / 2 - 94)) / 47, r = (y - 34) / 52, i = prefs.game == G_TWO ? ui.sure[0] : ui.picking;
        if (x >= SW / 2 - 94 && k < 4 && y >= 34 && r < 2 && i < 2 && !ui.sure[i]) {
            if (prefs.who[i] == k + r * 4) picked(i, IN_LIGHT);
            else prefs.who[i] = (uint8_t)(k + r * 4), play_sound(SO_CLICK);
        }
    } else if (ui.screen != U_PLAY) {
        go_on();
    }
}
static void game_first(void)
{
    if (prefs.magic != SG_MAGIC || prefs.game >= GAMES || prefs.who[0] >= PEOPLE || prefs.who[1] >= PEOPLE || prefs.level < 1 || prefs.level > LEVELS || prefs.rounds > 2 || prefs.stage >= PEOPLE - 1 || prefs.tour_who >= PEOPLE) {
        prefs.magic = SG_MAGIC, prefs.game = G_TOUR, prefs.who[0] = MAUREEN, prefs.who[1] = EDWIN, prefs.level = 1, prefs.rounds = 1, prefs.no_music = prefs.no_sound = prefs.crowns = prefs.tour_who = prefs.stage = 0;
    }
    to_title();
}
