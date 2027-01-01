#pragma once
/* The Sunday Run's other screens (original code): the front page, the radio,
 * the postcards, cold tea, and the clock's own board. */
static const char *const front[] = { "Go for a Run", "Against the Clock", "Best Runs", "How to Drive" };
static void to_title(void)
{
    set_off(RUN_, 1, true);
    G1.screen = S_TITLE, G1.age = 0, G1.pick = 0;
    play_music(5);
}
/* Left to itself it plays to the room, as it would in an arcade, until somebody touches something. */
enum { A_CARD, A_LOGO, A_ROAD, A_BOARD, A_HOW };
static const struct scene { uint8_t what, place; int16_t on, len; } reel[] = {      /* on: how far down the road it opens */
    { A_CARD, 0, 0, 190 }, { A_LOGO, 1, 420, 620 }, { A_ROAD, 9, 560, 640 }, { A_ROAD, 3, 760, 560 }, { A_BOARD, 10, 900, 400 },
    { A_LOGO, 10, 1000, 480 }, { A_ROAD, 8, 620, 560 }, { A_ROAD, 5, 700, 560 }, { A_HOW, 0, 600, 460 },
};
static int scene_;
static void demo_step(void)
{
    uint32_t k = feet();
    run_step(k, k & K_LEFT ? -256 : k & K_RIGHT ? 256 : 0);
}
static void show_scene(int i)
{
    const struct scene *s = &reel[scene_ = i];
    set_off(RUN_, s->place, true);
    G1.tune = prefs.tune % TUNES;
    for (int n = 0; n < s->on; n++)
        demo_step();
    G1.screen = S_ATTRACT, G1.age = 0, G1.name_t = 250, G1.say_t = 0;
}
static void attract(bool card) { show_scene(card ? 0 : 1), play_music(5); }
static void begin(void)
{
    set_off(G1.mode, G1.mode == CLOCK_ ? G1.place : 0, false);
    prefs.tune = (uint8_t)G1.tune;
    G1.screen = S_RUN, G1.age = 0;
    play_music(G1.tune + 1);
    edwin("!Shotgun.");
}
static void escape(void)
{
    if (G1.screen == S_RUN && !G1.paused) {
        G1.paused = true, G1.pick = 0;
        return;
    }
    G1.paused = false;
    if (G1.screen == S_TITLE)
        attract(false);
    else if (G1.screen != S_ATTRACT)
        keep(), to_title();
}
static void steps(int *at, int n, uint32_t in, uint32_t less, uint32_t more)
{
    int was = *at;
    if (in & less)
        *at = (*at + n - 1) % n;
    if (in & more)
        *at = (*at + 1) % n;
    if (*at != was)
        play_sound(SO_MOVE);
}
static void game_step(uint32_t held, int steer, uint32_t tapped)        /* held: K_ for driving; tapped: IN_ for choosing */
{
    G1.age++;
    if (tapped & IN_BACK) {
        escape();
        return;
    }
    bool ok = (tapped & IN_OK) && G1.age > 12;
    if (G1.screen != S_RUN && G1.demo) {        /* somebody else's Sunday goes on behind */
        demo_step();
        G1.clock = G1.screen == S_ATTRACT ? 47 * 60 - G1.age : 60 * 60;
        if (G1.ended)
            set_off(RUN_, 1, true);
    }
    switch (G1.screen) {
    case S_ATTRACT:
        if (tapped)
            play_sound(SO_CHECK), to_title();
        else if (G1.age >= reel[scene_].len)
            show_scene(scene_ + 1 < (int)ARRAY_SIZE(reel) ? scene_ + 1 : 1);
        break;
    case S_TITLE:
        if (tapped)
            G1.age = MAX(G1.age, 40), G1.idle = 0;
        else if (++G1.idle > 25 * 60) {
            G1.idle = 0, attract(false);
            break;
        }
        steps(&G1.pick, 4, tapped, IN_U, IN_D);
        if (ok) {
            play_sound(SO_PICK), G1.age = 0;
            if (G1.pick == 0)
                G1.mode = RUN_, G1.screen = S_RADIO, G1.tune = prefs.tune % TUNES, play_music(G1.tune + 1);
            else if (G1.pick == 1)
                G1.screen = S_WHERE, G1.pick = 0;
            else
                G1.screen = G1.pick == 2 ? S_BOARD : S_HOW, G1.mode = RUN_;
        }
        break;
    case S_RADIO: {
        int was = G1.tune;
        steps(&G1.tune, TUNES, tapped, IN_L | IN_U, IN_R | IN_D);
        if (was != G1.tune)
            play_music(G1.tune + 1), G1.wait = 14;
        G1.wait = MAX(0, G1.wait - 1);
        if (ok)
            play_sound(SO_PICK), begin();
        break;
    }
    case S_WHERE:
        steps(&G1.pick, PLACES, tapped, IN_L, IN_R);
        if (tapped & (IN_U | IN_D))
            G1.pick = (G1.pick + (tapped & IN_D ? 4 : 8)) % PLACES, play_sound(SO_MOVE);
        if (ok && (prefs.seen >> G1.pick & 1)) {
            play_sound(SO_PICK);
            int p = G1.pick;
            set_off(CLOCK_, p, true), G1.place = p, G1.mode = CLOCK_, G1.tune = prefs.tune % TUNES, begin();
        } else if (ok)
            play_sound(SO_BUMP);
        break;
    case S_RUN:
        if (G1.paused) {
            steps(&G1.pick, 3, tapped, IN_U, IN_D);
            if (ok || (tapped & IN_OK)) {
                G1.paused = false;
                if (G1.pick == 1)
                    begin();
                else if (G1.pick == 2)
                    to_title();
            }
            return;
        }
        run_step(held, steer);
        break;
    case S_HOME: case S_OVER:
        if (ok && G1.age > 50)
            G1.screen = S_BOARD, G1.age = 0, play_sound(SO_PICK);
        break;
    default:
        if (ok)
            play_sound(SO_PICK), to_title();
    }
}

static void choices(const char *const *w, int n, int x, int y, int step)
{
    for (int i = 0; i < n; i++) {
        bool on = G1.pick == i;
        words(P_FONT, x + (on ? 4 : 0), y + i * step, w[i], on ? GOLD_ : WHITE_, INK);
        if (on)
            for (int k = 0; k < 5; k++)
                box(x - 6 - k + cv_sin(G1.age * 4) / 2000, y + i * step + 7 - k, 1, 1 + 2 * k, GOLD_, 256);
    }
}
static void dim(int much) { words_dim(INK, much), box(0, 0, SW, SH, INK, much); }
static void radio_(void)
{
    dim(150);
    int x = 90, y = 74, w = 300, h = 118;
    panel(x - 3, y - 3, w + 6, h + 6, INK, 256), panel(x, y, w, h, 0x4a2c1c, 256), panel(x + 4, y + 4, w - 8, h - 8, 0x6a4028, 256);
    for (int k = 0; k < 12; k++)                /* walnut */
        box(x + 6, y + 8 + k * 9 + (k * 7 & 3), w - 12, 1, 0x5a3420, 256);
    panel(x + 54, y + 16, w - 108, 50, INK, 256), box(x + 57, y + 19, w - 114, 44, 0xffe2a0, 256), box(x + 57, y + 19, w - 114, 8, 0xffc870, 120);
    for (int k = 0; k <= 24; k++)
        box(x + 64 + k * 7, y + 28, 1, k % 4 ? 4 : 8, 0x5a3420, 256);
    static int needle = 40 * 256;
    int to = (12 + G1.tune * 49) * 256;
    needle += (to - needle) / 6;
    box(x + 64 + needle / 256, y + 21, 2, 40, 0xe02828, 256);
    words_mid(P_FONT, x + w / 2, y + 42, tunes[G1.tune], INK, 0xffe2a0);
    for (int s = 0; s < 2; s++) {
        int cx = s ? x + w - 28 : x + 28, cy = y + 40, a = s ? G1.tune * 50 + 20 : 90;
        for (int yy = -17; yy <= 17; yy++)
            for (int xx = -17; xx <= 17; xx++)
                if (xx * xx + yy * yy <= 289)
                    scr[cy + yy][cx + xx] = xx * xx + yy * yy > 210 ? 0xd8c8a8 : mixed(0xf4ead0, 0xb09870, (xx + yy + 34) * 3);
        for (int k = 4; k < 12; k++)
            box(cx + cv_cos(a) * k / 4096 - 1, cy + cv_sin(a) * k / 4096 - 1, 2, 2, 0x3a2418, 256);
    }
    for (int k = 0; k < TUNES; k++)
        panel(x + 62 + k * 46, y + 76 + (k == G1.tune ? 3 : 0), 38, 20, INK, 256), panel(x + 63 + k * 46, y + 77 + (k == G1.tune ? 3 : 0), 36, 16, k == G1.tune ? 0xffc040 : 0xf0e6d0, 256);
    words_mid(P_BIG, SW / 2, 32, "Something for the road?", WHITE_, INK);
    if (G1.age >> 4 & 3)
        words_mid(P_FONT, SW / 2, 214, "Left and right to tune. Space or A to go.", 0xffe8b0, INK);
}
static void where_(void)
{
    dim(190);
    words_mid(P_BIG, SW / 2, 14, "Against the Clock", GOLD_, INK);
    for (int i = 0; i < PLACES; i++) {
        int x = 14 + i % 4 * 114, y = 50 + i / 4 * 62;
        bool on = G1.pick == i, open = prefs.seen >> i & 1;
        const struct hour *h = places[i].to;
        panel(x - 2, y - 2, 112, 56, on ? GOLD_ : INK, 256);
        if (open) {
            for (int k = 0; k < 34; k++)
                box(x, y + k, 108, 1, mixed(k < 17 ? h->top : h->mid, k < 17 ? h->mid : h->low, k % 17 * 15), 256);
            uint32_t g = times(tex_pal[places[i].left == G_SEA ? G_SAND : places[i].left][4], h->light), r = times(0x5c5c64, h->light);
            box(x, y + 26, 108, 26, g, 256);
            for (int k = 0; k < 26; k++) {
                int w = 2 + k * 2, m = x + 54 + (i % 3 - 1) * (26 - k) * (26 - k) / 16;
                box(MAX(x, m - w / 2), y + 26 + k, MIN(w, 108), 1, r, 256);
                if (k / 4 & 1)
                    box(m, y + 26 + k, 1 + k / 12, 1, 0xf0f0f0, 200);
            }
        } else {
            box(x, y, 108, 52, 0x2a2244, 256), words_mid(P_FONT, x + 54, y + 20, "?", 0x6a6088, INK);
        }
    }
    int i = G1.pick;
    char b[60], c[16];
    if (!(prefs.seen >> i & 1))
        words_mid(P_FONT, SW / 2, 240, "Find it on a Sunday first", 0xc8c0e0, INK);
    else {
        words_mid(P_FONT, SW / 2, 234, places[i].name, WHITE_, INK);
        if (prefs.quickest[i])
            clock_words(c, prefs.quickest[i]), SPRINT(b, "Your best: %s", c), words_mid(P_FONT, SW / 2, 249, b, GOLD_, INK);
        else
            words_mid(P_FONT, SW / 2, 249, "Nobody has timed it yet", 0xffe8b0, INK);
    }
}
static void how_(void)
{
    static const char *const h[][3] = { { "Steer", "Left, Right", "Left stick" }, { "Go", "Up or Z", "A or right trigger" }, { "Brake", "Down or X", "B or left trigger" },
                                        { "Overdrive", "Space", "X, Y or a bumper" }, { "Wait", "P", "Start" }, { "Full screen", "F", "Click right stick" } };
    static const char *const tips[] = { "Dab the brake in a bend to slide.", "Slides, near misses and tins fill up Overdrive.", "Beat Morag, in yellow, to a checkpoint: more time.", "Wardens: keep out of the light." };
    dim(200);
    words_mid(P_BIG, SW / 2, 10, "How to Drive", GOLD_, INK);
    words(P_FONT, 158, 42, "KEYBOARD", SKY_, INK), words(P_FONT, 290, 42, "CONTROLLER", SKY_, INK);
    box(40, 56, 400, 1, SKY_, 120);
    for (int i = 0; i < (int)ARRAY_SIZE(h); i++)
        words(P_FONT, 42, 62 + i * 18, h[i][0], GOLD_, INK), words(P_FONT, 158, 62 + i * 18, h[i][1], WHITE_, INK), words(P_FONT, 290, 62 + i * 18, h[i][2], WHITE_, INK);
    box(40, 174, 400, 1, SKY_, 120);
    for (int i = 0; i < (int)ARRAY_SIZE(tips); i++)
        words_mid(P_FONT, SW / 2, 182 + i * 17, tips[i], 0xffe8b0, INK);
}
static void board_(void)
{
    char b[60], n[16];
    dim(200);
    if (G1.mode == CLOCK_) {
        words_mid(P_BIG, SW / 2, 40, places[G1.place].name, GOLD_, INK);
        clock_words(n, G1.took), words_mid(P_BIG, SW / 2, 96, n, WHITE_, INK);
        clock_words(n, prefs.quickest[G1.place]), SPRINT(b, "Best: %s", n), words_mid(P_FONT, SW / 2, 136, b, SKY_, INK);
        if (!G1.row && G1.age >> 4 & 3)
            words_mid(P_FONT, SW / 2, 160, "That's the quickest yet!", 0x80ff90, INK);
        return;
    }
    words_mid(P_BIG, SW / 2, 22, "Best Runs", GOLD_, INK);
    for (int i = 0; i < BEST; i++) {
        int y = 66 + i * 25, in = MAX(0, 40 + i * 8 - G1.age) * 12;
        bool mine = i == G1.row && G1.ended;
        uint32_t c = mine && G1.age >> 3 & 1 ? 0x80ff90 : WHITE_;
        SPRINT(b, "%d", i + 1), words(P_BIG, 96 - in, y - 6, b, SKY_, INK);
        if (prefs.best[i]) {
            sayn(n, prefs.best[i]), words(P_BIG, 230 - words_wide(P_BIG, n) - in, y - 6, n, c, INK);
            words(P_FONT, 250 + in, y + 3, prefs.ended[i] >= 0 && prefs.ended[i] < PLACES ? places[prefs.ended[i]].name : "Cold tea", 0xffe8b0, INK);
        } else
            words(P_FONT, 190 - in, y + 3, "-", 0x8880a8, INK);
    }
}
static void home_(void)                         /* a postcard, from wherever that was */
{
    static const char *const lines[3][6] = { { "Dear Gran,", "Got as far as the", "city. So many lights!", "Edwin made a friend.", "Your car is fine.", "Mostly." },
                                             { "Dear Gran,", "We saw the sun come", "up. Edwin ate a thing", "off the beach.", "Nearly all of your", "car is still here." },
                                             { "Dear Gran,", "It is very cold here.", "Edwin is inside my", "coat. Is your car", "meant to make that", "noise?" } };
    int which = MAX(0, MIN(2, G1.place - 9)), in = MAX(0, 30 - G1.age) * 16, t;
    char b[40];
    picture();
    if (G1.age < 30)
        dim(MIN(256, G1.age * 8));
    else
        box(0, 0, SW, SH, 0x6a4a34, 256);
    for (int y = 0; y < SH && G1.age >= 30; y += 27)    /* gran's table */
        box(0, y, SW, 1, 0x573a28, 256), box((y * 37) % SW, y, 1, 27, 0x573a28, 256);
    int x = 30, y = 26 - in;
    box(x + 4, y + 5, 420, 196, 0x1c1008, 110), box(x, y, 420, 196, 0xf8f0dc, 256);
    const struct hour *h = places[G1.place].to;
    for (int k = 0; k < 176; k++)
        box(x + 10, y + 10 + k, 210, 1, mixed(k < 60 ? h->top : h->mid, k < 60 ? h->mid : h->low, MIN(256, k < 60 ? k * 4 : (k - 60) * 5)), 256);
    if (y >= 0) {                               /* the front of it: the car, and where it got to */
        struct tint l = { 0x808080, 0, 0 }, e = { mixed(h->light, 0x808080, 120), h->haze, 20 };
        glow(x + 60, y + 96, 60, 50, h->sun, 200, y + 110);
        for (int k = 0; k < 76; k++)
            box(x + 10, y + 110 + k, 210, 1, times(k < 8 ? 0x8898a8 : which == 0 ? 0x4c4868 : which == 1 ? 0xb0a070 : 0xd8e4f4, e.light), 256);
        if (which == 0)
            sprite(P_TOWER1, x + 46, y + 124, 40, false, SH, &l), sprite(P_TOWER3, x + 176, y + 124, 34, false, SH, &l), sprite(P_TOWER2, x + 84, y + 122, 38, false, SH, &l), sprite(P_NEON1, x + 190, y + 150, 50, false, SH, &l);
        else if (which == 1)
            sprite(P_LIGHTHOUSE, x + 172, y + 128, 52, false, SH, &e), sprite(P_COTTAGE, x + 56, y + 126, 62, false, SH, &e);
        else
            sprite(P_PINE, x + 40, y + 134, 40, false, SH, &e), sprite(P_PINE, x + 182, y + 138, 46, false, SH, &e), sprite(P_PINE, x + 76, y + 126, 28, false, SH, &e), sprite(P_STONE, x + 200, y + 150, 22, false, SH, &e);
        sprite(P_YOU3, x + 116, y + 178, 140, false, SH, &l);
        words_mid(P_BIG, x + 116, y + 18, places[G1.place].name, WHITE_, 0xc03060);
    }
    box(x + 232, y + 12, 1, 172, 0xc0b498, 256);
    box(x + 378, y + 12, 30, 36, 0xb02838, 256), box(x + 380, y + 14, 26, 32, 0xf0d8c0, 256), words_mid(P_FONT, x + 393, y + 24, "1st", 0xb02838, 0xf0d8c0);
    for (int k = 0; k < 6; k++)
        words(P_FONT, x + 240, y + 54 + k * 13, lines[which][k], 0x30407c, 0xf8f0dc);
    words(P_FONT, x + 240, y + 142, "Back for tea,", 0x30407c, 0xf8f0dc), words(P_BIG, x + 240, y + 156, "E. + me", 0x30407c, 0xf8f0dc);
    t = MIN(me.score, G1.age > 60 ? (G1.age - 60) * (me.score / 90 + 1) : 0);
    b[sayn(b, t)] = 0;
    words(P_FONT, 40, 236, "Score", 0xffe8b0, INK), words(P_BIG, 90, 231, b, GOLD_, INK);
    int m = 0;
    for (int i = 9; i < PLACES; i++)
        m += prefs.homes >> i & 1;
    SPRINT(b, "%d of 3 ways home found", m), words(P_FONT, 440 - words_wide(P_FONT, b), 236, b, WHITE_, INK);
}
static void over_(void)
{
    char b[24];
    dim(MIN(180, G1.age * 5));
    words_mid(P_BIG, SW / 2, 74, "Your tea's out, and it's cold", GOLD_, INK);
    words_mid(P_FONT, SW / 2, 104, "Edwin has eaten his. And some of yours.", 0xffe8b0, INK);
    sayn(b, me.score), words_mid(P_BIG, SW / 2, 136, b, WHITE_, INK);
    SPRINT(b, "%d tins, %d passed", me.tins, me.passed), words_mid(P_FONT, SW / 2, 166, b, SKY_, INK);
}
static void attract_(void)
{
    const struct scene *s = &reel[scene_];
    int a = G1.age, left = s->len - a, shut = MAX(a < 18 ? (18 - a) * 15 : 0, left < 18 ? (18 - left) * 15 : 0), y = 128;
    if (s->what == A_CARD) {
        static const uint32_t bow[3] = { 0xffd24a, 0xff6a50, 0xd8307a };
        box(0, 0, SW, SH, 0x0c0820, 256);
        words_mid(P_BIG, SW / 2, 104, "INDIGO COMPUTERS", WHITE_, 0x0c0820);
        for (int i = 0; i < 3; i++) {
            int w = MAX(0, MIN(252, (a - 20 - i * 8) * 9));
            box(SW / 2 - 126, 134 + i * 5, w, 3, bow[i], 256);
        }
        if (a > 70)
            words_mid(P_FONT, SW / 2, 160, "presents", 0xc8c0e0, 0x0c0820);
        words_mid(P_FONT, SW / 2, SH - 24, "\x7f 1992 INDIGO COMPUTERS", 0x8880b0, 0x0c0820);
        dim(MIN(256, shut));
        return;
    }
    if (s->what == A_LOGO) {
        int in = MAX(0, 40 - a);
        logo_at(88 - in * in / 4, 20);
        box(0, SH - 17, SW, 17, INK, 150);
        words_mid(P_FONT, SW / 2, SH - 15, "\x7f 1992 INDIGO COMPUTERS. ALL RIGHTS RESERVED.", 0xe8e0f8, INK);
    } else if (s->what == A_BOARD) {
        board_(), y = 232;
    } else if (s->what == A_HOW) {
        how_(), y = -1;
    } else {
        hud();
        y = G1.name_t || me.shout_t ? 104 : 72;
    }
    if (y >= 0 && a % 64 < 44)
        words_mid(P_BIG, SW / 2, y, "PRESS START", GOLD_, INK);
    if (shut)
        dim(MIN(256, shut));
}
static void game_draw(void)
{
    nnotes = 0;
    if (G1.screen == S_HOME) {
        home_();
        return;
    }
    picture();
    switch (G1.screen) {
    case S_TITLE: {
        int in = MAX(0, 40 - G1.age);
        logo_at(88 - in * in / 4, 20);
        panel(22, 148, 172, 88, INK, 130), choices(front, 4, 44, 156, 19);
        box(0, SH - 17, SW, 17, INK, 150);
        words(P_FONT, 8, SH - 15, "\x7f 1992 INDIGO COMPUTERS", 0xe8e0f8, INK);
        const char *v = "Version " VERSION_;
        words(P_FONT, SW - 8 - words_wide(P_FONT, v), SH - 15, v, 0xe8e0f8, INK);
        break;
    }
    case S_ATTRACT: attract_(); break;
    case S_RADIO: radio_(); break;
    case S_WHERE: where_(); break;
    case S_HOW: how_(); break;
    case S_BOARD: board_(); break;
    case S_OVER: over_(); break;
    default:
        hud();
        if (G1.paused) {
            static const char *const w[] = { "Carry On", "Start Again", "Go Home" };
            dim(150), words_mid(P_BIG, SW / 2, 74, "Pulled over", GOLD_, INK), choices(w, 3, 206, 120, 20);
        }
    }
}
