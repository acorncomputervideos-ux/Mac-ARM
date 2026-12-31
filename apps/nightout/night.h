#pragma once
/* Edwin's Night Out from the title to the last bell: which screen it is
 * on, what the keys do there, and what is kept (original). The caller
 * gives play_sound, play_music and keep. */
#include "apps/nightout/draw.h"

enum { LEVELS = 15 };
enum { N_TITLE, N_STREET, N_CARD, N_PLAY, N_TALLY, N_OVER, N_END };
enum { SO_JUMP = 200, SO_LAND, SO_FISH, SO_BELL, SO_MILK, SO_CATNIP, SO_HURT, SO_SPLASH, SO_SPRING, SO_POUNCE, SO_BONK, SO_LAMP, SO_COO, SO_BARK, SO_HOME, SO_CRACK, SO_CAW, SO_SWOOP, SO_PICK };
enum { MU_NONE, MU_TITLE, MU_ROOFS, MU_MARKET, MU_RIVER, MU_SNOW, MU_CLOCK, MU_BIRD };
static void play_sound(int id);
static void play_music(int id);
static void keep(void);

#define NO_MAGIC 0x4e694f31u
struct best { uint8_t done, bells; int16_t fish; int32_t time; };
static struct { uint32_t magic; uint8_t at, no_music, no_sound, hat, seen_end, pad[3]; struct best best[LEVELS]; } prefs;
static struct {
    int screen, age, level, pick, was, seconds60, shown, first;
    bool paused, new_time;
    struct level l;
    struct world w;
    struct view v;
} N;
static const uint8_t *levels_data;
static uint32_t levels_len;
static const char *level_name[LEVELS], *say[16];

static bool levels_open(const uint8_t *p, uint32_t len)
{
    if (len < 8 + 8 * LEVELS || no16(p) != LEVELS || no16(p + 2) > 16)
        return false;
    levels_data = p, levels_len = len;
    const char *s = (const char *)p + 8 + 8 * LEVELS;
    for (int i = 0; i < LEVELS + no16(p + 2); i++) {
        *(i < LEVELS ? &level_name[i] : &say[i - LEVELS]) = s;
        while (*s)
            s++;
        s++;
    }
    return true;
}
static bool level_get(struct level *l, int i)
{
    uint32_t at = sm32(levels_data + 8 + 8 * i), len = sm32(levels_data + 12 + 8 * i);
    return at <= levels_len && len <= levels_len - at && level_read(l, levels_data + at, len);
}
static void go(int screen) { N.screen = screen, N.age = 0, N.paused = false; }
static bool may_play(int i) { return i >= 0 && i < LEVELS && (!i || prefs.best[i - 1].done || prefs.best[i].done); }
static int bells_all(void)
{
    int n = 0;
    for (int i = 0; i < LEVELS; i++)
        for (int b = 0; b < 3; b++)
            n += prefs.best[i].bells >> b & 1;
    return n;
}
static void to_title(void)
{
    go(N_TITLE);
    level_get(&N.l, 0);
    world_start(&N.l, &N.w, LIVES);
    look(&N.l, &N.w, &N.v, true);
    play_music(MU_TITLE);
}
static void to_street(void) { go(N_STREET), play_music(MU_TITLE); }
static void begin(int i)
{
    if (!may_play(i) || !level_get(&N.l, i))
        return;
    N.level = N.pick = i, prefs.at = (uint8_t)i;
    world_start(&N.l, &N.w, LIVES);
    __builtin_memset(&N.v, 0, sizeof N.v), __builtin_memset(speck, 0, sizeof speck);
    look(&N.l, &N.w, &N.v, true);
    N.seconds60 = 0;
    go(N_CARD);
    play_music(i == LEVELS - 1 ? MU_BIRD : MU_ROOFS + N.l.zone);
}

static void hear(uint32_t e)            /* and see */
{
    const struct world *w = &N.w;
    static const struct { uint32_t e; int s; } of[] = { { E_JUMP, SO_JUMP }, { E_LAND, SO_LAND }, { E_FISH, SO_FISH }, { E_BELL, SO_BELL }, { E_MILK, SO_MILK }, { E_CATNIP, SO_CATNIP }, { E_HURT, SO_HURT },
        { E_SPLASH, SO_SPLASH }, { E_SPRING, SO_SPRING }, { E_POUNCE, SO_POUNCE }, { E_BONK, SO_BONK }, { E_LAMP, SO_LAMP }, { E_COO, SO_COO }, { E_BARK, SO_BARK }, { E_HOME, SO_HOME }, { E_CRACK, SO_CRACK },
        { E_CAW, SO_CAW }, { E_SWOOP, SO_SWOOP } };
    for (int i = 0; i < 18; i++)
        if (e & of[i].e)
            play_sound(of[i].s);
    int32_t mid = w->y - 9 * U;
    if (e & E_FISH)
        burst(S_SPARK, w->x, mid, 3, 260, 24);
    if (e & (E_BELL | E_LAMP | E_MILK | E_CATNIP))
        burst(S_SPARK, w->x, mid, 14, 560, 44);
    if (e & (E_LAND | E_JUMP))
        for (int s = -1; s <= 1; s += 2) {
            if (N.l.zone == 3)
                for (int i = 0; i < 3; i++)
                    add_speck(S_SNOW, w->x + s * 6 * U, w->y - 2 * U, s * (120 + roll(200)), -200 - roll(260), 24);
            else if (e & E_LAND)
                add_speck(S_PUFF, w->x + s * 9 * U, w->y - 3 * U, s * 160, -20, 16);
        }
    if (e & E_POUNCE)
        add_speck(S_PUFF, w->x - w->dir * 12 * U, w->y - 5 * U, -w->dir * 200, 0, 18);
    if (e & E_BONK)
        burst(S_PUFF, w->x + w->dir * 12 * U, mid, 4, 300, 22), burst(S_FEATHER, w->x + w->dir * 12 * U, mid, 8, 640, 90);
    if (e & E_COO)
        burst(S_FEATHER, w->x + w->dir * 22 * U, mid, 4, 420, 80);
    if (e & E_SPLASH)
        for (int i = 0; i < 22; i++)
            add_speck(S_DROP, w->x + (roll(21) - 10) * U, w->y - 6 * U, roll(700) - 350, -500 - roll(900), 50);
    if (e & E_CRACK)
        for (int i = 0; i < 6; i++)
            add_speck(S_DARK, w->x + (roll(29) - 14) * U, w->y + 6 * U, roll(200) - 100, 0, 34);
}

static void finish(void)
{
    struct best *b = &prefs.best[N.level];
    N.first = !b->done;
    N.new_time = !b->time || N.seconds60 < b->time;
    b->done = 1, b->bells |= N.w.bells;
    if (N.w.fish > b->fish)
        b->fish = N.w.fish;
    if (N.new_time)
        b->time = N.seconds60;
    N.shown = 0;
    if (N.level + 1 < LEVELS)
        N.pick = N.level + 1;
    keep();
    go(N_TALLY);
    play_music(MU_TITLE);
}

/* One sixtieth of a second, with the keys that are down (IN_...). */
static void night_step(int in)
{
    int press = in & ~N.was;
    N.was = in;
    N.age++;
    specks_step();
    switch (N.screen) {
    case N_CARD:
        if (N.age > 130 || (N.age > 20 && press & (IN_JUMP | IN_POUNCE)))
            go(N_PLAY);
        break;
    case N_PLAY:
        if (N.paused)
            break;
        step(&N.l, &N.w, in);
        hear(N.w.events);
        N.seconds60 += !N.w.done;
        N.v.age = N.age;
        N.v.still = N.w.vx || !N.w.ground ? 0 : N.v.still + 1;
        if (N.w.time % 4 == 0) {
            for (int i = 5; i > 0; i--)
                N.v.was[i][0] = N.v.was[i - 1][0], N.v.was[i][1] = N.v.was[i - 1][1], N.v.wasd[i] = N.v.wasd[i - 1], N.v.wasf[i] = N.v.wasf[i - 1];
            N.v.was[0][0] = N.w.mad ? N.w.x : 0, N.v.was[0][1] = N.w.y, N.v.wasd[0] = N.w.dir, N.v.wasf[0] = (int16_t)edwin_pic(&N.w, 0);
        }
        if (!N.w.down || N.w.down > 50)
            look(&N.l, &N.w, &N.v, false);
        if (N.w.over)
            go(N_OVER), play_music(MU_NONE);
        else if (N.w.done && ++N.w.done > 110)
            finish();
        break;
    case N_STREET:
        if (press & IN_R && may_play(N.pick + 1))
            N.pick++, play_sound(SO_PICK);
        else if (press & IN_L && N.pick)
            N.pick--, play_sound(SO_PICK);
        else if (press & IN_D && may_play(N.pick + 3))
            N.pick += 3, play_sound(SO_PICK);
        else if (press & IN_U && N.pick >= 3)
            N.pick -= 3, play_sound(SO_PICK);
        else if (press & (IN_JUMP | IN_POUNCE) && N.age > 10)
            begin(N.pick);
        break;
    case N_TITLE:
        if (press & (IN_JUMP | IN_POUNCE) && N.age > 10)
            N.pick = may_play(prefs.at) ? prefs.at : 0, to_street(), play_sound(SO_BELL);
        break;
    case N_TALLY:
        if (N.age % 3 == 0 && N.shown < N.w.fish)
            N.shown++, play_sound(SO_FISH);
        if (press & (IN_JUMP | IN_POUNCE) && N.age > 30) {
            if (N.level == LEVELS - 1)
                prefs.seen_end = 1, keep(), go(N_END);
            else
                to_street();
        }
        break;
    case N_OVER:
        if (press & (IN_JUMP | IN_POUNCE) && N.age > 40)
            begin(N.level);
        break;
    case N_END:
        if (press & (IN_JUMP | IN_POUNCE) && N.age > 120)
            to_title();
        break;
    }
}
static void night_escape(void)
{
    if (N.screen == N_PLAY || N.screen == N_CARD || N.screen == N_OVER || N.screen == N_TALLY)
        N.pick = N.level, to_street();
    else if (N.screen != N_TITLE)
        to_title();
}

static void time_text(char *t, int ticks)
{
    int s = ticks / 60, k = number(t, s / 60);
    t[k++] = ':', t[k++] = (char)('0' + s % 60 / 10), t[k++] = (char)('0' + s % 10), t[k++] = '.', t[k++] = (char)('0' + ticks % 60 / 6), t[k] = 0;
}
static void a_bell(int x, int y, bool have, int phase)
{
    if (have)
        blit(P_BELL + (phase & 3), x, y, false, 0, 0);
    else
        blit(P_BELL, x, y, false, 0x241c48, 215);
}
static void night_draw(void)
{
    char t[40];
    switch (N.screen) {
    case N_TITLE: {
        int a = N.age, x;
        backdrop(0, a / 3, 0, 0);
        for (int i = 0; i < 25; i++)    /* a roof to sit on */
            for (int r = 0; r < 3; r++)
                blit(P_TILES0 + (r ? r == 1 ? T_SLATE : T_SLATE2 : T_RIDGE), i * 16 - 8, 200 + r * 16, false, 0, 0);
        for (int i = 0; i < 2; i++) {
            blit(P_TILES0 + T_POT, 290 + i * 16, 152, false, 0, 0);
            blit(P_TILES0 + T_STACK_TOP, 290 + i * 16, 168, false, 0, 0), blit(P_TILES0 + T_STACK, 290 + i * 16, 184, false, 0, 0);
        }
        for (int k = 0; k < 4; k++) {   /* smoke */
            int q = (a + k * 40) % 160;
            blit(P_PUFF + q / 40, 286 + q / 5 + wave(q * 2) / 900, 134 - q / 3, false, 0x944c80, 130 + q / 2);
        }
        edwin_at(P_EDWIN + (a % 240 < 7 ? 2 : a / 40 & 1) + (hat ? 31 : 0), 96, 200, 1, 0, 0);
        x = a % 900 - 120;
        blit(P_MAGPIE + (a / 5 & 3), x, 118 + wave(a * 2) / 600, false, 0, 0);
        blit(P_LOGO, 42, 12, false, 0, 0), blit(P_OWNER, SW / 2 - pic_of(P_OWNER).w / 2, 223, false, 0, 0);
        if (a / 30 % 3)
            write_mid(SW / 2, 206, "Press Space", 0xffffff);
        break;
    }
    case N_STREET: {                    /* five houses, three windows each: a light for every level that is done */
        static const char *const part[5] = { "Rooftops", "The Market", "The River", "Snow", "The Clock" };
        backdrop(N.pick / 3, 200, 0, 0);
        for (int h = 0; h < 5; h++) {
            int x0 = 12 + h * 74, set = P_TILES0 + h * TILES;
            for (int r = 0; r < 11; r++)
                for (int c = 0; c < 4; c++) {
                    int k = r == 0 ? c == 0 ? T_RIDGE_L : c == 3 ? T_RIDGE_R : T_RIDGE : r == 1 ? T_SLATE : c == 0 ? T_WALL_L : c == 3 ? T_WALL_R : T_WALL;
                    blit(set + k, x0 + c * 16, 58 + r * 16, false, 0, 0);
                }
            blit(set + T_STACK_TOP, x0 + 40, 42, false, 0, 0), blit(set + T_POT, x0 + 40, 26, false, 0, 0);
            for (int i = 0; i < 3; i++) {
                int k = h * 3 + i, y = 94 + i * 42, base = prefs.best[k].done ? T_WIN_A : T_DARK_A;
                if (k == N.pick)
                    glow(x0 + 32, y + 16, 34, 0xffd070, 150);
                for (int q = 0; q < 4; q++)
                    blit(set + base + q, x0 + 16 + q % 2 * 16, y + q / 2 * 16, false, 0x101020, may_play(k) ? 0 : 120);
                for (int b = 0; b < 3; b++)
                    box(x0 + 21 + b * 8, y + 32, 6, 4, prefs.best[k].bells >> b & 1 ? 0xffd048 : 0x241c48, 256);
                if (k == N.pick) {
                    uint32_t c = N.age / 12 & 1 ? 0xffffff : 0xffd060;
                    box(x0 + 13, y - 2, 38, 1, c, 256), box(x0 + 13, y + 37, 38, 1, c, 256), box(x0 + 13, y - 2, 1, 40, c, 256), box(x0 + 50, y - 2, 1, 40, c, 256);
                    edwin_at(P_EDWIN + (N.age % 200 < 6 ? 2 : N.age / 40 & 1) + (hat ? 31 : 0), x0 + 22, 58, 1, 0, 0);
                }
            }
        }
        write_mid(SW / 2, 4, part[N.pick / 3], 0xffd060);
        box(0, 218, SW, 22, 0x140f30, 235);
        write_at(12, 222, level_name[N.pick], 0xffffff);
        const struct best *b = &prefs.best[N.pick];
        if (b->done) {
            time_text(t, b->time);
            write_at(212, 222, t, 0xc8c8f0);
            blit(P_FISH, 266, 223, false, 0, 0);
            number(t, b->fish);
            write_at(284, 222, t, 0xc8c8f0);
        }
        blit(P_BELL, 326, 220, false, 0, 0);
        int k = number(t, bells_all());
        t[k] = '/', t[k + 1] = '4', t[k + 2] = '5', t[k + 3] = 0;
        write_at(344, 222, t, 0xffd060);
        break;
    }
    case N_CARD: {
        level_draw(&N.l, &N.w, &N.v);
        int in = N.age < 20 ? 20 - N.age : N.age > 112 ? N.age - 112 : 0;
        box(0, 84, SW, 62, 0x140f30, 225 - in * 8);
        box(0, 84, SW, 1, 0xffd060, 256 - in * 8), box(0, 145, SW, 1, 0xffd060, 256 - in * 8);
        write_mid(SW / 2 + in * in, 96, level_name[N.level], 0xffffff);
        number(t, N.level + 1);
        write_mid(SW / 2 - in * in, 119, N.level == LEVELS - 1 ? "He still has the bell." : t, 0xffd060);
        blit(P_MAGPIE + (N.age / 5 & 3), N.age * 4 - 60, 40 - N.age / 6, false, 0, 0);
        break;
    }
    case N_PLAY:
        level_draw(&N.l, &N.w, &N.v);
        hud(&N.l, &N.w, N.seconds60 / 60);
        const char *s = sign_near(&N.l, &N.w, say);
        if (N.paused)
            box(0, 0, SW, SH, 0x140f30, 120), write_mid(SW / 2, 104, "Having a wash", 0xffffff), write_mid(SW / 2, 122, "P to go on, Esc for the street", 0xc8c8f0);
        else if (s && !N.w.down)
            speech(s);
        if (N.w.done)
            for (int i = 0; i < N.w.done * 3 - 200; i++)        /* the curtain */
                box(0, i, SW, 1, 0x140f30, 256), box(0, SH - 1 - i, SW, 1, 0x140f30, 256);
        break;
    case N_TALLY:
        backdrop(N.l.zone, 200 + N.age / 4, 0, 0);
        box(72, 30, 240, 176, 0x140f30, 225);
        box(72, 30, 240, 1, 0xffd060, 256), box(72, 205, 240, 1, 0xffd060, 256);
        write_mid(SW / 2, 40, level_name[N.level], 0xffd060);
        for (int i = 0; i < 3; i++)
            a_bell(150 + i * 34, 64, N.w.bells >> i & 1 && N.age > 20 + i * 14, N.age / 9 + i);
        blit(P_FISH, 132, 98, false, 0, 0);
        int k = number(t, N.shown);
        t[k++] = ' ', t[k++] = 'o', t[k++] = 'f', t[k++] = ' ';
        number(t + k, N.l.nfish);
        write_at(156, 97, t, N.shown >= N.l.nfish ? 0x90ff90 : 0xffffff);
        time_text(t, N.seconds60);
        write_at(156, 117, t, N.new_time && !N.first ? 0x90ff90 : 0xffffff);
        write_at(204, 117, N.new_time && !N.first ? "his best yet" : "", 0x90ff90);
        edwin_at(P_EDWIN + (N.w.bells == 7 ? 25 + (N.age / 14 & 1) : 29 + (N.age / 14 & 1)) + (hat ? 31 : 0), SW / 2, 176, 1, 0, 0);
        box(SW / 2 - 30, 176, 60, 1, 0x5c5490, 256);
        if (N.age > 30 && N.age / 30 % 3)
            write_mid(SW / 2, 187, "Space", 0xc8c8f0);
        break;
    case N_OVER:
        backdrop(N.l.zone, 200, 0, 0);
        box(0, 0, SW, SH, 0x0c0a20, 170);
        edwin_at(P_EDWIN + 27 + (N.age / 40 & 1) + (hat ? 31 : 0), SW / 2, 120, 1, 0, 0);
        write_mid(SW / 2, 136, "That's all nine.", 0xffd060);
        write_mid(SW / 2, 156, "Luckily, a good nap gives a cat nine more.", 0xffffff);
        if (N.age > 40 && N.age / 30 % 3)
            write_mid(SW / 2, 190, "Space to try again, Esc for the street", 0xc8c8f0);
        break;
    case N_END: {
        backdrop(3, 100, 0, 0);
        glow(SW / 2, 116, 110, 0xffb050, 150);
        box(SW / 2 - 60, 70, 120, 92, 0x8c5434, 256), box(SW / 2 - 56, 74, 112, 84, 0xffc868, 256);
        for (int i = 0; i < 6; i++)
            box(SW / 2 - 56, 74 + i * 14, 112, 14, (uint32_t[]){ 0xffe8a0, 0xffdc88, 0xffd070, 0xffc058, 0xf8ac48, 0xf09840 }[i], 256);
        box(SW / 2 - 66, 158, 132, 6, 0xf4ece0, 256), box(SW / 2 - 66, 164, 132, 2, 0x8c8070, 256);
        box(SW / 2 - 30, 150, 60, 8, 0xa85030, 256), box(SW / 2 - 28, 148, 56, 3, 0xd07848, 256);
        edwin_at(P_EDWIN + 27 + (N.age / 50 & 1) + (hat ? 31 : 0), SW / 2, 150, 1, 0, 0);
        a_bell(SW / 2 + 32, 142, true, 0);
        write_mid(SW / 2, 20, "The bell is back where it belongs,", 0xffffff);
        write_mid(SW / 2, 36, "and so is Edwin.", 0xffffff);
        for (int i = 0; i < 60; i++) {
            int x = (i * 97 + wave(N.age + i * 40) / 700 + SW) % SW, y = (i * 61 + N.age * (i % 3 + 1) / 3) % SH;
            box(x, y, 2, 1 + i % 2, 0xffffff, 200);
        }
        write_mid(SW / 2, 186, bells_all() == 45 ? "All forty-five bells. London is very quiet now." : "There are still bells to be found out there.", 0xffd060);
        write_mid(SW / 2, 210, "Good night.", 0xc8c8f0);
        break;
    }
    }
}
