/*
 * Night Fair - a pinball table (0.82, redrawn in 32 colours for 2.0;
 * original code, design and pictures; docs/NATIVE.md). The table itself,
 * its physics and rules, is table.h; paint.h draws it on the small screen
 * of pix.h; this shows that at twice the size and listens to the keys.
 */
#define THIS_GAME TG_NIGHTFAIR
#include "apps/common/app.h"
#include "apps/nightfair/paint.h"

enum { M_GAME = 129, M_EDIT = 130 };
enum { I_NEW = 1, I_SOUND = 3, I_HOW = 4, I_BEST = 5, I_QUIT = 7 };
enum { W = LW * 2, H = LH * 2 };

static int pull;                        /* the plunger, 0 to 100 */
static bool pulling;
static struct { uint32_t best[5]; } prefs;
static struct { char s[48]; int left; } sayings[4];
static int nsay, wheel_at, wheel_v, age;
static uint32_t shown;                  /* the score, counting up */
static int was_ballno, final_place = -1;

static bool demo;                       /* nobody is there, and the table plays itself */
static void tb_sound(int id)
{
    if (!demo)                          /* it plays itself quietly */
        app_sound(199 + id);
}
static void tb_say(const char *s)
{
    if (nsay == (int)ARRAY_SIZE(sayings)) {
        memmove(sayings, sayings + 1, sizeof sayings - sizeof sayings[0]);
        nsay--;
    }
    ksnprintf(sayings[nsay].s, sizeof sayings[0].s, "%s", s);
    sayings[nsay++].left = 110;
}

/* the small screen, each dot of it four of the window's */
static void draw(void)
{
    struct show w = { age, wheel_at / 8, pull, final_place, shown, { 0 }, nsay ? sayings[0].s : NULL, nsay && sayings[0].left > 80, demo };
    memcpy(w.best, prefs.best, sizeof w.best);
    paint(&w);
    uint32_t pal[32];
    for (int c = 1; c < 32; c++)
        pal[c] = __builtin_bswap32(px_rgb(c, 0));
    for (int y = 0; y < LH; y++) {
        uint32_t *to = cv_px + (size_t)(y * 2 * W);
        pal[0] = __builtin_bswap32(px_rgb(0, y));
        for (int x = 0; x < LW; x++)
            to[2 * x] = to[2 * x + 1] = pal[px_scr[y][x]];
        memcpy(to + W, to, W * sizeof *to);
    }
}

/* ---- the game ---- */
static bool paused;
static int idle, demo_hold[2];
static void demo_play(void)
{
    if (tb_ballno && tb_ball[0].lane)
        tb_launch(40 + tb_rand(60));
    for (int s = 0; s < 2; s++) {
        for (int i = 0; i < TB_BALLS; i++) {
            const struct tb_ball *b = &tb_ball[i];
            int x = b->x >> 16, y = b->y >> 16, dx = s ? tb_flip[1].x - x : x - tb_flip[0].x;
            if (b->live && b->vy > -TB_SPEED(60) && dx > 14 + tb_rand(12) && dx < 62 && y > 566 && y < 622)
                demo_hold[s] = 8;
        }
        demo_hold[s] = MAX(demo_hold[s] - 1, 0);
        tb_flipper(s, demo_hold[s] > 0);
    }
}
static void new_game(void)
{
    demo = false;
    idle = 0;
    tb_seed = TickCount() * 2654435761u | 1;
    final_place = -1;
    shown = 0;
    nsay = 0;
    paused = false;
    tb_new_game();
    tb_say("ROLL UP!  ROLL UP!");
    app_sound(199 + S_BANK);
    app_dirty = true;
}
static void finished(void)
{
    if (demo) {
        demo = false;
        return;
    }
    trophy_if(tb_score >= 100000, 0), trophy_if(tb_score >= 500000, 1), trophy_if(tb_score >= 1000000, 2);
    if (tb_score)
        best_score((int32_t)MIN(tb_score, 2000000000u));
    for (int i = 0; i < 5; i++)
        if (tb_score > prefs.best[i]) {
            memmove(prefs.best + i + 1, prefs.best + i, (size_t)(4 - i) * sizeof prefs.best[0]);
            prefs.best[i] = tb_score;
            final_place = i;
            app_save("Night Fair", &prefs, sizeof prefs);
            break;
        }
}

static bool down(const KeyMap k, int code) { return ((const uint8_t *)k)[code >> 3] >> (code & 7) & 1; }

static void tick(void)
{
    static uint32_t last;
    uint32_t now = TickCount();
    int n = (int)MIN(now - last, 4u);
    last = now;
    if (paused)
        return;
    KeyMap k;
    GetKeys(k);
    bool cmd = down(k, 0x37);
    if (!tb_ballno && (idle += n) > 25 * 60) {
        new_game();
        demo = true;
        nsay = 0;
    }
    if (demo && tb_ballno) {
        demo_play();
    } else {
        tb_flipper(0, !cmd && (down(k, 0x06) || down(k, 0x7b) || down(k, 0x38)));   /* Z, Left, Shift */
        tb_flipper(1, !cmd && (down(k, 0x2c) || down(k, 0x7c) || down(k, 0x3c)));   /* /, Right, the other Shift */
        bool space = !cmd && (down(k, 0x31) || down(k, 0x7d));                      /* Space, Down */
        if (tb_ballno && space) {
            pulling = true;
            pull = MIN(pull + 2 * n, 100);
        } else if (pulling) {
            pulling = false;
            tb_launch(pull);
            pull = 0;
        }
    }
    for (int i = 0; i < n * TB_STEPS; i++)
        tb_step();
    age += n;
    wheel_v += ((tb_cup || tb_multi ? 40 : tb_wheel_lit ? 16 : 6) - wheel_v) / 4;
    wheel_at += wheel_v * n;
    for (int i = 0; i < n && shown != tb_score; i++)
        shown = tb_score < shown ? tb_score : shown + (tb_score - shown + 7) / 8;
    if (nsay && (sayings[0].left -= n) <= (nsay > 1 ? 50 : 0)) {
        memmove(sayings, sayings + 1, sizeof sayings - sizeof sayings[0]);
        nsay--;
    }
    if (was_ballno && !tb_ballno)
        finished();
    was_ballno = tb_ballno;
    app_dirty = true;
}

static void key(int ch, int vk, int mods)
{
    (void)vk, (void)mods;
    if (demo) {
        demo = false;
        tb_ballno = was_ballno = 0;
    }
    idle = 0;
    KeyMap k;
    GetKeys(k);
    if (ch == ' ' && !down(k, 0x31)) {          /* a tap too short to see: a good strong pull */
        tb_launch(80);
    } else if (ch == 13 || ch == 3) {
        if (!tb_ballno)
            new_game();
    } else if (ch == 'x' || ch == 'X') {
        tb_nudge(1);
    } else if (ch == 'c' || ch == 'C') {
        tb_nudge(-1);
    } else if (ch == '.' || ch == '>') {
        tb_nudge(0);
    } else if ((ch == 'p' || ch == 'P') && tb_ballno) {
        paused = !paused;
        nsay = 0;
        if (paused)
            tb_say("PAUSED  P to go on");
        app_dirty = true;
    }
}

static void menus(void)
{
    CheckItem(GetMenuHandle(M_GAME), I_SOUND, !app_mute);
}
static void say(const char *s)
{
    Str255 t;
    t[0] = (uint8_t)MIN(strlen(s), 255u);
    memcpy(t + 1, s, t[0]);
    ParamText(t, NULL, NULL, NULL);
    Alert(129, NULL);
}
static void command(int menu, int item)
{
    if (menu != M_GAME)
        return;
    switch (item) {
    case I_NEW: new_game(); break;
    case I_SOUND: app_mute = !app_mute; break;
    case I_HOW:
        say("Knock down F, A, I and R to light the big wheel, then send the ball into its cup: a second ball joins in, "
            "and each ride after that is a jackpot. The lanes at the top multiply your bonus. Hit the high striker hard. "
            "Nudge gently, or the table tilts.");
        break;
    case I_BEST:
        memset(&prefs, 0, sizeof prefs);
        app_save("Night Fair", &prefs, sizeof prefs);
        final_place = -1;
        break;
    case I_QUIT: app_quit = true; break;
    }
    app_dirty = true;
}

static void start(void)
{
    tb_setup();
    app_load("Night Fair", &prefs, sizeof prefs);
    paint_table();
}

int main(void)
{
    static struct app a = { "Night Fair", FOUR_CC('N', 'f', 'N', 'F'), W, H, 1, false, start, tick, draw, NULL, NULL, NULL,
                            key, menus, command, NULL, NULL, NULL, NULL, NULL, { 0, 0, 0, 0 } };
    return app_run(&a);
}
