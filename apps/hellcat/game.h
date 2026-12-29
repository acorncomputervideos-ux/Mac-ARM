#pragma once
/*
 * Hellcat: from the title to the bitter end (original; docs/HELLCAT.md).
 * The program (or a test) gives it the keys sixty times a second, a place
 * when it asks for one with place_get, and somewhere to draw.
 */
#include "apps/hellcat/view.h"
enum { LAST = 9, PIT = 9, HOUSE = 10, PLACES_ = 11 };          /* nine circles, 0 to 8; then the pit and the old house */
enum { S_TITLE, S_SKILL, S_CARD, S_PLAY, S_TALLY, S_OVER, S_END, S_HOW };
enum { MK_UP = 1, MK_DOWN = 2, MK_LEFT = 4, MK_RIGHT = 8, MK_YES = 16, MK_NO = 32 };
enum { UI_MOVE = 1, UI_YES, UI_NO };            /* sounds of the menus */
struct kept {                                   /* what is written down between one night and the next */
    uint32_t magic;
    uint8_t level, skill, players, going, house, slow, no_music, no_sound;      /* going: there is one to carry on with; slow: he walks unless Shift is held */
    uint8_t look, upside, pad[2];               /* look: how fast the mouse turns him, 0 to 4 (2); upside: it looks the other way up */
    int32_t clock, lives, pit;                  /* pit: the most waves */
    struct { int32_t hp, armour, coat, have, ammo[AMMOS]; } him[2];
    struct { int32_t time; uint8_t fish, picks, secrets, done; } best[PLACES_];
};
static struct kept K;
static struct { int screen, age, pick, level, clock, fade, next; bool paused, plan, pit, ready; int streak, streakt; uint8_t typed[4]; } Q;
static int g_ui[4], g_nui;                      /* menu sounds asked for in this step */
static bool place_get(int level);               /* unpacks it, and has the renderer use it; the program's */
static const struct place *g_place;
static void ui(int s) { if (g_nui < 4) g_ui[g_nui++] = s; }
static void go(int screen) { Q.screen = screen, Q.age = 0, Q.paused = false, Q.pick = 0; }

/* Puns. He is not sorry. */
static const char *const puns[] = {
    "Slimelight!", "The Spirit of Radiator", "La Villa Scratchiato", "Far Meow", "Fur Ten!", "Test for Gecko", "The Big Moggy", "Red Barkchetta", "Vital Scents", "Xanamew",
    "Subdogvisions", "Countertops", "Show, Don't Smell", "Catch the Mouse On the Run", "Roll the Fishbones", "One Kittle Victory", "Snakes and Sparrows", "Hold Your Fur", "Presto. Gone.", "The Paws",
    "Mystic Biscuits", "Middletown Creams", "Clawkwork Angels", "Purrspirit", "Headlong Bite", "Signals: two flicks of the tail", "Paw-er Windows", "Mew World Man", "Different Stringer", "Cygnus Eggs One",
};
static const char *const skills[4][2] = {
    { "Kitten", "They are more frightened of you" }, { "Moggy", "A fair fight. He has had his tea" },
    { "Tom", "They bite. He bites back" }, { "Hellcat", "All nine lives will be wanted" },
};

static void him_keep(void)
{
    K.lives = W.lives, K.clock = Q.clock;
    for (int i = 0; i < 2; i++) {
        const struct player *p = &W.pl[i];
        K.him[i].hp = MAX(p->hp, 50), K.him[i].armour = p->armour, K.him[i].coat = p->coat, K.him[i].have = p->have | 1;
        for (int a = 0; a < AMMOS; a++) K.him[i].ammo[a] = p->ammo[a];
    }
}
static void him_back(void)
{
    W.lives = MIN(MAX(K.lives, 1), 99), Q.clock = MAX(K.clock, 0);
    for (int i = 0; i < 2; i++) {
        struct player *p = &W.pl[i];
        *p = (struct player){ .in = i < K.players, .hp = MIN(MAX(K.him[i].hp, 50), 199), .armour = MIN(MAX(K.him[i].armour, 0), 200), .coat = MIN(MAX(K.him[i].coat, 0), 2), .have = (K.him[i].have & 63) | 1 };
        for (int a = 0; a < AMMOS; a++) p->ammo[a] = MIN(MAX(K.him[i].ammo[a], 0), ammo_most[a]);
        if (p->have >> A_NAILS & 1) p->gun = p->next = A_NAILS;
    }
}
static bool enter(int level, bool fresh)
{
    Q.level = level, Q.pit = level == PIT;
    if (!place_get(level)) { Q.ready = false; return false; }
    if (fresh) W.lives = 9;
    world_enter(g_place, K.skill, K.players, fresh);
    if (level == HOUSE) K.house = 1;
    memset(seen_, 0, sizeof seen_);
    go(S_CARD);
    return true;
}
static void begin(int level, bool fresh)
{
    if (fresh) Q.clock = 0;
    else him_back();
    enter(level, fresh);
    if (level != PIT) K.level = (uint8_t)level, K.going = 1, him_keep();
}
static void to_title(void)
{
    go(S_TITLE);
    place_get(HOUSE), W.lives = 9;
    int skill = K.skill;
    world_enter(g_place, skill, 1, true);
    W.pl[0].x = 13 * ONE, W.pl[0].y = 9 * ONE / 2, W.pl[0].z = 27 * ONE;
}
enum { TI_ON, TI_NEW, TI_TWO, TI_PIT, TI_HOW, TI_COUNT };
static bool title_has(int i) { return i != TI_ON || K.going; }

static void pun(void) { say_(puns[wr((int)(sizeof puns / sizeof *puns))]); }
static void play_step(const struct input in[2])
{
    int was = W.gone, lv = W.wave;
    world_step(in), seen_step();
    if (Q.level != HOUSE && !W.done) Q.clock++;
    Q.streakt -= Q.streakt > 0;
    if (!Q.streakt) Q.streak = 0;
    if (W.gone > was) {
        Q.streak += W.gone - was, Q.streakt = 300;
        if (Q.streak >= 4 && W.sayt < 60) Q.streak = 0, pun();
    }
    if (Q.pit && W.wave != lv) {
        K.pit = MAX(K.pit, W.wave);
        say_(W.wave == 21 ? "Wave twenty-one, in the year of our cat twenty-one twelve" : W.wave % 5 == 0 ? "Something large is coming down the stairs" : puns[W.wave * 7 % (int)(sizeof puns / sizeof *puns)]);
    }
    bool anyone = false;
    for (int i = 0; i < 2; i++) {
        struct player *p = &W.pl[i];
        if (!p->in) continue;
        if (p->dead > 70 && (p->dead > 400 || (in[i].keys & (IN_FIRE | IN_JUMP | IN_USE)))) world_again(i);
        anyone = anyone || !p->dead || W.lives > 0;
    }
    if (!anyone && W.pl[0].dead + W.pl[1].dead > 150) go(S_OVER);
    if (W.done > 70) {
        if (!Q.pit) {
            int t = W.time;
            if (!K.best[Q.level].done || t < K.best[Q.level].time) K.best[Q.level].time = t;
            K.best[Q.level].done = 1;
            K.best[Q.level].secrets = MAX(K.best[Q.level].secrets, W.secrets ? W.found * 100 / W.secrets : 100);
            K.best[Q.level].fish = MAX(K.best[Q.level].fish, W.foes ? MIN(W.gone * 100 / W.foes, 100) : 100);
            K.best[Q.level].picks = MAX(K.best[Q.level].picks, W.picks ? MIN(W.got * 100 / W.picks, 100) : 100);
        }
        Q.next = W.next ? W.next - 1 : Q.level + 1;
        go(S_TALLY);
    }
}
static void game_step(const struct input in[2], int press)
{
    g_nui = 0;
    Q.age++;
    if (!Q.ready) return;
    bool yes = press & MK_YES, no = press & MK_NO;
    switch (Q.screen) {
    case S_TITLE:
        W.time++;
        for (int d = (press & MK_DOWN ? 1 : press & MK_UP ? -1 : 0), n = 0; d && n < TI_COUNT; n++) {
            Q.pick = (Q.pick + d + TI_COUNT) % TI_COUNT;
            if (title_has(Q.pick)) { ui(UI_MOVE); break; }
        }
        while (!title_has(Q.pick)) Q.pick++;
        if (yes && Q.age > 8) {
            ui(UI_YES);
            int p = Q.pick;
            if (p == TI_ON) begin(K.level, false);
            else if (p == TI_HOW) go(S_HOW);
            else Q.pit = p == TI_PIT, K.players = p == TI_TWO ? 2 : 1, go(S_SKILL), Q.pick = K.skill;
        }
        break;
    case S_HOW: if ((yes || no) && Q.age > 8) ui(UI_NO), to_title(), Q.pick = TI_HOW; break;
    case S_SKILL:
        W.time++;
        if (press & (MK_UP | MK_DOWN)) Q.pick = (Q.pick + (press & MK_DOWN ? 1 : 3)) & 3, ui(UI_MOVE);
        if (yes && Q.age > 8) ui(UI_YES), K.skill = (uint8_t)Q.pick, begin(Q.pit ? PIT : 0, true);
        else if (no) ui(UI_NO), to_title();
        break;
    case S_CARD: if (Q.age > 260 || (yes && Q.age > 20)) go(S_PLAY); break;
    case S_PLAY:
        if (Q.paused) {
            if (yes) Q.paused = false, ui(UI_YES);
            else if (no) ui(UI_NO), to_title();
        } else if (no) {
            if (Q.plan) Q.plan = false; else Q.paused = true, ui(UI_NO);
        } else {
            play_step(in);
        }
        break;
    case S_TALLY:
        if (yes && Q.age > 40) {
            ui(UI_YES);
            if (Q.next >= LAST && Q.next != HOUSE) { K.going = 0, go(S_END); break; }
            him_keep(), begin(Q.next, false);
        }
        break;
    case S_OVER:
        if (yes && Q.age > 40) {                /* the place again, as he came to it */
            ui(UI_YES);
            if (Q.pit) begin(PIT, true);
            else { K.lives = MAX(K.lives, 9); begin(K.level, false); }
        } else if (no) ui(UI_NO), to_title();
        break;
    case S_END: if ((yes || no) && Q.age > 200) ui(UI_YES), to_title(); break;
    }
}
/* a number typed: there is one that every fan will try */
static bool game_typed(int c)
{
    if (c < '0' || c > '9') return false;
    Q.typed[0] = Q.typed[1], Q.typed[1] = Q.typed[2], Q.typed[2] = Q.typed[3], Q.typed[3] = (uint8_t)c;
    if (Q.typed[0] != '2' || Q.typed[1] != '1' || Q.typed[2] != '1' || Q.typed[3] != '2') return false;
    if (Q.screen == S_TITLE) { K.players = 1, begin(HOUSE, true), K.level = 0, K.going = 0; return true; }
    if (Q.screen != S_PLAY || Q.paused) return false;
    for (int i = 0; i < 2; i++) { W.pl[i].have = 63; for (int a = 0; a < AMMOS; a++) W.pl[i].ammo[a] = ammo_most[a]; }
    say_("Twenty-one Twelve! Everything in the cupboard."), ev(EV_NIP, W.pl[0].x, W.pl[0].z);
    return true;
}

/* ---- drawn ---- */
static void logo(int y, int k)
{
    const char *s = "HELLCAT";
    int x = (vw_w - word_width(s, k)) / 2;
    for (int d = 3; d > 0; d--) words_at(x + d, y + d, s, k, 0x300408, 0x100204);
    words_at(x, y, s, k, 0xfff0a0, 0xd01810);
    for (int i = 0; i < 40; i++) {              /* still warm */
        uint32_t h = sky_h(i, 1, 3);
        int t = (Q.age * 2 + (int)(h % 90)) % 90, ex = x + (int)(h / 97 % (uint32_t)MAX(word_width(s, k), 1)) + (fsin((t * 900 + i * 5000) & 65535) >> 12);
        vw_box(ex, y + k * 10 - t * 2 / 3, 1 + (t < 40), 1 + (t < 40), t < 30 ? 0xffe060 : t < 60 ? 0xff7010 : 0x902010, 230);
    }
}
static const int ui_light[3] = { 128, 128, 128 };
static void row(int y, const char *s, bool on)
{
    if (on) {
        int w = word_width(s, 1);
        vw_box(vw_w / 2 - w / 2 - 14, y - 1, w + 28, 15, 0xc02810, 150);
        pic_at(S_THING + (T_KEYFISH - T_MILK) * S_PER + Q.age / 8 % 4, vw_w / 2 - w / 2 - 16, y + 16, 150, ui_light, 0, vw_h, false);
    }
    words_mid(vw_w / 2, y, s, 1, on ? 0xffffff : 0xd0b8c0, on ? 0xffe080 : 0x9080a0);
}
static void face_big(int f, int x, int y, int size) { pic_at(S_FACE + f, x, y, size, ui_light, 0, vw_h, false); }
static void clock_big(int x, int y, int k)
{
    char s[24];
    int m = Q.clock / 540;
    ksnprintf(s, sizeof s, "%d:%02d AM", 3 + m / 60, m % 60);
    words_mid(x, y, s, k, 0xa0ffb0, 0x20b040);
}
static void time_text(char *s, size_t n, int t) { ksnprintf(s, n, "%d:%02d", t / 3600, t / 60 % 60); }
static void views(bool hud)
{
    bool two = W.pl[1].in;
    int h = two ? vw_h / 2 : vw_h;
    view_draw(0, 0, 0, vw_w, h);
    if (two) view_draw(1, 0, h, vw_w, vw_h - h);
    rd_px = vw_px, rd_w = vw_w, rd_h = vw_h, rd_stride = vw_stride;
    if (hud) hud_draw(0, 0, 0, vw_w, h, Q.clock);
    if (hud && two) hud_draw(1, 0, h, vw_w, vw_h - h, Q.clock), vw_box(0, h - 1, vw_w, 2, 0x08040c, 256);
}
static void tally_row(int y, const char *what, const char *n, bool all)
{
    int x = vw_w / 2;
    words_at(x - 100, y, what, 1, 0xd0c0d8, 0x9080a0), words_at(x + 100 - word_width(n, 1), y, n, 1, all ? 0xfff0a0 : 0xffffff, all ? 0xffa030 : 0xb0a0c0);
}
static void game_draw(void)
{
    char s[80], t[16];
    int mx = vw_w / 2, my = vw_h / 2;
    if (!Q.ready) { vw_box(0, 0, vw_w, vw_h, 0x100408, 256), words_mid(mx, my, "Hellcat's places are missing. Please install it again.", 1, 0xffffff, 0xffffff); return; }
    switch (Q.screen) {
    case S_TITLE: case S_SKILL: case S_HOW: {
        struct player *p = &W.pl[0];            /* the old house, from the top of the sideboard */
        p->yaw = (24500 + (fsin(Q.age * 30 & 65535) >> 2)) & 65535, p->pitch = 0, p->dead = 0, p->bob = 0, p->frame = 0, p->gun = 0, p->kick = 0, W.shake = 0;
        int keep = vw_h;
        { int was = W.time; W.time = 0, view_draw(0, 0, 0, vw_w, vw_h), W.time = was; }
        vw_box(0, 0, vw_w, keep, 0x10040c, Q.screen == S_HOW ? 215 : 130);
        if (Q.screen == S_HOW) {
            static const char *const how[][2] = { { "Go, and step aside", "W S A D" }, { "Look round", "the mouse, or the arrows" }, { "Claws, and everything else", "click, or Control" }, { "Jump, and jump again", "Space" }, { "Scratch at a wall", "E" }, { "Meow at them", "Q" },
                { "Another weapon", "1 to 6, or the wheel" }, { "Walk softly", "Shift" }, { "Where he has been", "Tab" }, { "Full screen, pause", "Command-F, P" } };
            words_mid(mx, 8, "HOW TO BE A HELLCAT", 1, 0xfff0a0, 0xff6020);
            for (int i = 0; i < 10; i++) words_at(mx - 140, 26 + i * 14, how[i][0], 1, 0xd0c0d8, 0xa090b0), words_at(mx + 140 - word_width(how[i][1], 1), 26 + i * 14, how[i][1], 1, 0xffffff, 0xffd080);
            words_mid(mx, vw_h - 30, "Walk into the rope of a scratching post and up he goes", 1, 0xa0ffb0, 0x60d080);
            words_mid(mx, vw_h - 16, "Two of you: see the Game menu", 1, 0x9080a0, 0x9080a0);
            break;
        }
        int k = vw_w >= 420 ? 7 : 6;
        logo(my - 92, k);
        if (Q.screen == S_SKILL) {
            words_mid(mx, my + 2, Q.pit ? "How deep is the pit?" : "How bad a night is it?", 1, 0xffffff, 0xffc0a0);
            for (int i = 0; i < 4; i++) row(my + 22 + i * 15, skills[i][0], i == Q.pick);
            words_mid(mx, my + 84, skills[Q.pick][1], 1, 0xffe0a0, 0xc09060);
        } else {
            static const char *const names[TI_COUNT] = { "Carry On", "New Game", "Two Cats", "The Pit", "How to Play" };
            words_mid(mx, my - 6, "It is three o'clock in the morning. He is up. Obviously.", 1, 0xa0ffb0, 0x40c060);
            for (int i = 0, y = my + 14; i < TI_COUNT; i++) if (title_has(i)) {
                if (i == TI_ON) ksnprintf(s, sizeof s, "Carry On: %s", K.level < LAST ? "circle " : "the old house"), (void)(K.level < LAST ? ksnprintf(s, sizeof s, "Carry On: circle %d", K.level + 1) : 0);
                else if (i == TI_PIT && K.pit) ksnprintf(s, sizeof s, "The Pit (best: wave %d)", (int)K.pit);
                else ksnprintf(s, sizeof s, "%s", names[i]);
                row(y, s, i == Q.pick), y += 15;
            }
        }
        break;
    }
    case S_CARD: {
        vw_box(0, 0, vw_w, vw_h, 0x0a0408, 256);
        for (int i = 0; i < 60; i++) { uint32_t h = sky_h(i, 2, 8); int y = vw_h - (Q.age + (int)(h % 200)) % 200 * vw_h / 200; vw_box((int)(h / 211 % (uint32_t)vw_w), y, 2, 2, 0xff6010, MIN(y * 200 / vw_h, 200)); }
        if (Q.level < LAST) ksnprintf(s, sizeof s, "Circle %d of nine", Q.level + 1);
        else ksnprintf(s, sizeof s, "%s", Q.pit ? "As long as he can" : "A secret place");
        clock_big(mx, my - 78, 2);
        words_mid(mx, my - 44, s, 1, 0xff9060, 0xc04020);
        int k = word_width(g_place->name, 2) <= vw_w - 10 ? 2 : 1;
        words_mid(mx, my - 28, g_place->name, k, 0xffffff, 0xffa030);
        words_in(24, my + 6, vw_w - 48, g_place->line, 0xd0c0d8, true);
        face_big(Q.age % 170 < 10 ? FACE_BLINK : Q.age / 40 % 3, mx, my + 66, 256);
        if (Q.age > 60 && Q.age / 24 & 1) words_mid(mx, vw_h - 15, "Space", 1, 0xffe080, 0xffa030);
        break;
    }
    case S_PLAY:
        views(true);
        if (Q.plan) plan_draw(20, 22, vw_w - 40, (W.pl[1].in ? vw_h : vw_h - 40) - 24);
        if (W.time < 700 && Q.level == 0 && !W.sayt && !Q.paused) {
            static const char *const tip[4] = { "Move the mouse to look. W, A, S and D go.", "Click to use his claws. Space jumps, and again in the air.", "Q meows at them. They hate it.", "Tab shows where he has been." };
            words_in(40, vw_h * 3 / 4 - 24, vw_w - 80, tip[W.time / 175], 0xffffff, true);
        }
        if (Q.paused) {
            vw_box(0, 0, vw_w, vw_h, 0x08040c, 170);
            words_mid(mx, my - 40, "YYZzz...", 3, 0xffffff, 0x8080ff);
            words_mid(mx, my + 14, "Having a nap", 1, 0xd0c0d8, 0x9080a0);
            words_mid(mx, my + 34, "Space to go on      Escape for the title", 1, 0xffe080, 0xffa030);
        }
        break;
    case S_TALLY: {
        vw_box(0, 0, vw_w, vw_h, 0x0a0408, 256);
        words_mid(mx, my - 88, Q.level == HOUSE ? "He will find his way back" : Q.level == 7 ? "Got the shiny thing" : Q.level == 8 ? "Good dog" : "One Kittle Victory", 2, 0xfff0a0, 0xff5010);
        words_mid(mx, my - 58, g_place->name, 1, 0xd0c0d8, 0x9080a0);
        int a = W.foes ? MIN(W.gone * 100 / W.foes, 100) : 100, b = W.picks ? MIN(W.got * 100 / W.picks, 100) : 100;
        int up = MIN(MAX(Q.age - 10, 0) * 3, 100);
        ksnprintf(s, sizeof s, "%d%%", MIN(a, up)), tally_row(my - 36, "Seen off", s, a == 100 && up == 100);
        ksnprintf(s, sizeof s, "%d%%", MIN(b, up)), tally_row(my - 20, "Eaten or pocketed", s, b == 100 && up == 100);
        ksnprintf(s, sizeof s, "%d of %d", W.found, W.secrets), tally_row(my - 4, "Secret places", s, W.found == W.secrets);
        time_text(s, sizeof s, W.time), tally_row(my + 12, "He took", s, W.p->par && W.time < W.p->par * 60);
        if (W.p->par) time_text(t, sizeof t, W.p->par * 60), tally_row(my + 28, "Any cat should take", t, false);
        face_big(Q.age % 150 < 90 ? FACE_GRIN : 1, mx, my + 72, 256);
        if (Q.age > 60 && Q.age / 24 & 1) words_mid(mx, vw_h - 15, "Space", 1, 0xffe080, 0xffa030);
        break;
    }
    case S_OVER:
        vw_box(0, 0, vw_w, vw_h, 0x180408, 256);
        face_big(FACE_DEAD, mx, my - 8, 512);
        words_mid(mx, my + 36, "That was all nine", 2, 0xffffff, 0xd02010);
        if (Q.pit) ksnprintf(s, sizeof s, "He got as far as wave %d", W.wave), words_mid(mx, my + 62, s, 1, 0xffe080, 0xffa030);
        words_mid(mx, my + 78, "Space to have nine more      Escape for the title", 1, 0xd0c0d8, 0x9080a0);
        break;
    case S_END: {
        for (int y = 0; y < vw_h; y++) vw_box(0, y, vw_w, 1, vw_mix(0x283868, 0xffb070, y * 256 / vw_h), 256);
        clock_big(mx, 8, 2);
        words_mid(mx, 36, "The cat flap is shut.", 2, 0xffffff, 0xffe0a0);
        words_in(30, 66, vw_w - 60, "The dog has gone back to being a dog. The vacuum cleaner is in its cupboard and is thinking about what it did. The fish tags, the mouse tags and the bird tags are under the sofa, where they will never be found.", 0x201830, true);
        words_in(30, 118 + (vw_h > 220) * 10, vw_w - 60, "Edwin sits down on your chest, puts one paw on your nose, and tells you, at some length, that it is time for breakfast.", 0x201830, true);
        face_big(Q.age % 120 < 60 ? FACE_OUCH : 1, mx, vw_h - 14, 256);
        break;
    }
    }
    draw_grain();
}
