/*
 * New Balls Please - tennis for two, or for one and the computer (original
 * code, players, pictures, sounds and music; docs/NATIVE.md). tennis.h has
 * the rules, game.h what it looks like; this is the window, the keys and the
 * band.
 */
#define THIS_GAME TG_TENNIS
#include "apps/common/app.h"
#include "apps/tennis/game.h"

enum { Z = 2, W = SW * Z, H = SH * Z };
enum { M_GAME = 129, M_EDIT = 130, M_OPTIONS = 131 };
enum { I_TITLE = 1, I_WHO, I_PAUSE = 4, I_HOW, I_KEYS, I_QUIT = 8 };
enum { O_FULL = 1, O_MUSIC = 3, O_SOUND };

static bool full, ready;

/* ---- the band: one channel that goes round and round ---- */
static SndChannelPtr player;
static int playing, wanted, loud;
static void band_do(int cmd, uint32_t p2)
{
    SndCommand c = { (uint16_t)cmd, 0, (int32_t)p2 };
    if (player)
        SndDoImmediate(player, &c);
}
static void band_loud(void) { band_do(volumeCmd, (uint32_t)loud << 16 | (uint32_t)loud); }
static void band_tick(void)
{
    static Handle tune[8];
    int want = prefs.no_music || FrontWindow() != (full ? app_fullwin : app_win) ? 0 : wanted, to = ui.paused ? 30 : 84;
    if (playing != want && loud) {
        loud = MAX(loud - 6, 0);
        band_loud();
    } else if (playing != want) {
        band_do(quietCmd, 0);
        playing = 0;
        if (!want)
            return;
        if (!tune[want] && (tune[want] = GetResource(FOUR_CC('N', 'f', 'T', 'm'), (int16_t)(128 + want))) != 0)
            HLock(tune[want]);
        if (!tune[want] || (!player && SndNewChannel(&player, sampledSynth, 0, 0) != noErr)) {
            wanted = 0;
            return;
        }
        playing = want;
        band_loud();
        band_do(soundCmd, rd32(tune[want]));
        band_do(freqCmd, 60);
    } else if (playing && loud != to) {
        loud += loud < to ? MIN(4, to - loud) : -MIN(4, loud - to);
        band_loud();
    }
}
static void play_music(int id) { wanted = id; }
static void play_sound(int id) { app_sound(id); }
static void prizes(void)               /* the trophies, by what has been done so far */
{
    trophy_if(prefs.cups > 0, 1), trophy_if(prefs.cups >= 3, 3);
}
static void keep(void) { if (together >= 0) return; prizes(), app_save("New Balls Please", &prefs, sizeof prefs); }

#include "apps/common/sidebyside.h"

/* ---- the small screen, on the large one ---- */
static void show_on(uint32_t *to, int w, int h)
{
    int fw = MIN(w, h * SW / SH), fh = fw * SH / SW, x0 = (w - fw) / 2, y0 = (h - fh) / 2, was = -1;
    static int16_t from[1920];
    fw = MIN(fw, (int)ARRAY_SIZE(from));
    for (int x = 0; x < fw; x++)
        from[x] = (int16_t)(x * SW / fw);
    for (int y = 0; y < fh; y++) {
        uint32_t *row = to + (size_t)((y0 + y) * w + x0);
        int sy = y * SH / fh;
        if (sy == was)
            memcpy(row, row - w, (size_t)fw * 4);
        else
            for (int x = 0; x < fw; x++)
                row[x] = __builtin_bswap32(scr[sy][from[x]]);
        was = sy;
    }
}
static void paint(void)
{
    game_draw();
    ss_draw(together ? "You are at the far end" : "You are at the near end");
}
static void draw(void)
{
    if (!ready) {
        cv_rect(0, 0, W, H, 0x140f30);
        return;
    }
    paint();
    show_on(cv_px, W, H);
}
static void set_full(bool on)
{
    if (on == full)
        return;
    if (on) {
        app_full_max = 1920;
        if (!app_go_full()) {
            SysBeep(10);
            return;
        }
        cv_rect(0, 0, app_full.w, app_full.h, 0);
    } else {
        app_end_full();
    }
    full = on;
}

/* ---- the keys ---- */
static bool down(const KeyMap k, int code) { return ((const uint8_t *)k)[code >> 3] >> (code & 7) & 1; }
static uint32_t the_same(void) { return tw_sum(dice ^ ui.t * 31u ^ (uint32_t)ui.screen << 24 ^ (uint32_t)ui.row << 16, &tn, (int)sizeof tn); }
static void both_wait(void) { if (ui.screen == U_PLAY && tn.phase != P_OVER) ui.paused = !ui.paused; }
static void both_back(void) { if (ui.paused) to_menu(); else escape(); }
static int tapped0, tapped1;                      /* pressed and let go again between two looks */
static void two_begin(void);
static void tick(void)
{
    static uint32_t last;
    uint32_t now = TickCount();
    int n = (int)MIN(now - last, 4u), in0 = 0, in1 = 0;
    last = now;
    if (!ready)
        return;
    if (tw_asked()) {       /* it was open already when somebody asked */
        keep();
        if (ss_begin())
            two_begin();
    }
    band_tick();
    if (together < 0 && FrontWindow() != (full ? app_fullwin : app_win)) {
        if (ui.screen == U_PLAY && !ui.paused && tn.phase != P_OVER)
            ui.paused = 1, app_dirty = true;
        return;
    }
    KeyMap k;
    GetKeys(k);
    if (!down(k, 0x37) && FrontWindow() == (full ? app_fullwin : app_win)) {
        in0 = down(k, 0x7b) * IN_L | down(k, 0x7c) * IN_R | down(k, 0x7e) * IN_U | down(k, 0x7d) * IN_D;       /* the arrows; Space or Return, / and . */
        in0 |= (down(k, 0x31) || down(k, 0x24)) * IN_DRIVE | down(k, 0x2c) * IN_SLICE | down(k, 0x2f) * IN_LOB;
        in1 = down(k, 0x00) * IN_L | down(k, 0x02) * IN_R | down(k, 0x0d) * IN_U | down(k, 0x01) * IN_D;       /* WASD; F, G and H */
        in1 |= down(k, 0x03) * IN_DRIVE | down(k, 0x05) * IN_SLICE | down(k, 0x04) * IN_LOB;
    }
    if (together >= 0) {
        if (ss_steps(n, in0 | in1 | tapped0 | tapped1, the_same, both_wait, both_back))
            tapped0 = tapped1 = 0;
        n = 0;
    }
    for (int i = 0; i < n; i++) {
        game_step(in0 | tapped0, in1 | tapped1);
        tapped0 = tapped1 = 0;
        if (ui.screen == U_PLAY && (prefs.game == G_CUP || prefs.game == G_ONE) && tn.phase == P_OVER && tn.champion == 0)
            trophy_won(0), trophy_if(prefs.level == 4, 2);
    }
    if (full) {
        cv_use(&app_full);
        paint();
        show_on(cv_px, app_full.w, app_full.h);
        app_show_full();
    } else {
        app_dirty = true;
    }
}
static void two_begin(void)             /* both begin with the very same */
{
    bool quiet = prefs.no_music;
    memset(&prefs, 0, sizeof prefs);
    game_first();
    prefs.game = G_TWO, prefs.no_music = quiet, dice = tw.seed;
    to_title(), to_menu();
}
static void alone(void)                 /* its own choices, from the card */
{
    if (app_load("New Balls Please", &prefs, sizeof prefs) != (int32_t)sizeof prefs)
        prefs.magic = 0;
}
static void key(int ch, int vk, int mods)
{
    (void)mods;
    KeyMap k;
    GetKeys(k);
    if (!ready)
        return;
    if (ch >= 'A' && ch <= 'Z')
        ch += 32;
    bool gone = !down(k, vk);
    int mine = ss_key(ch, ui.screen <= U_MENU);
    if (mine == 2)
        alone(), to_menu();
    if (mine) {
        app_dirty = true;
        return;
    }
    if (together >= 0 && ch == 'p') {
        ss_more |= SS_PAUSE;
        return;
    }
    if (ch == 27) {
        if (ui.paused)
            to_menu();
        else if (ui.screen == U_TITLE && full)
            set_full(false);
        else
            escape();
    } else if (ch == 'p' && ui.screen == U_PLAY && tn.phase != P_OVER) {
        ui.paused = !ui.paused;
    } else if (ch == 'f' && ui.screen != U_PLAY) {
        set_full(!full);
    } else if (gone) {
        tapped0 |= ch == ' ' || ch == 13 ? IN_DRIVE : ch == '/' ? IN_SLICE : ch == '.' ? IN_LOB : ch == 28 ? IN_L : ch == 29 ? IN_R : ch == 30 ? IN_U : ch == 31 ? IN_D : 0;
        tapped1 |= ch == 'f' ? IN_DRIVE : ch == 'g' ? IN_SLICE : ch == 'h' ? IN_LOB : ch == 'a' ? IN_L : ch == 'd' ? IN_R : ch == 'w' ? IN_U : ch == 's' ? IN_D : 0;
    }
    if (ui.paused && ch == ' ' && together >= 0)
        ss_more |= SS_PAUSE;
    else if (ui.paused && ch == ' ')
        ui.paused = 0;
    app_dirty = true;
}
static void press(int x, int y, int clicks, int mods)
{
    (void)clicks, (void)mods;
    if (ready && together < 0)
        game_click(x / Z, y / Z), app_dirty = true;
}
static void menus(void)
{
    MenuHandle g = GetMenuHandle(M_GAME), o = GetMenuHandle(M_OPTIONS);
    if (ui.screen == U_PLAY) EnableItem(g, I_PAUSE);
    else DisableItem(g, I_PAUSE);
    CheckItem(g, I_PAUSE, ui.paused);
    CheckItem(o, O_MUSIC, !prefs.no_music), CheckItem(o, O_SOUND, !app_mute);
}
static void tell(const char *s)
{
    Str255 t;
    t[0] = (uint8_t)MIN(strlen(s), 255u);
    memcpy(t + 1, s, t[0]);
    ParamText(t, NULL, NULL, NULL);
    Alert(129, NULL);
}
static void command(int menu, int item)
{
    if (together >= 0 && menu == M_GAME && (item == I_TITLE || item == I_WHO || item == I_PAUSE)) {
        ss_more |= item == I_PAUSE ? SS_PAUSE : SS_ESCAPE;
        return;
    }
    if (menu == M_GAME && ready) {
        switch (item) {
        case I_TITLE: to_title(); break;
        case I_WHO: to_title(), to_menu(); break;
        case I_PAUSE: ui.paused = !ui.paused; break;
        case I_HOW:
            tell("Run to where the ball is coming down (the ring shows you) and swing as it gets there. Early goes one way, late the other, and the arrows aim. "
                 "To serve, press once to throw the ball up and again as it shines.");
            break;
        case I_KEYS:
            tell("Player one: the arrows, Space to drive, / to slice, . to lob. Player two: W A S D, then F, G and H. "
                 "Or a controller each: A drives, B slices, Y lobs. P waits, Command-F fills the screen.");
            break;
        case I_QUIT: app_quit = true; break;
        }
    } else if (menu == M_GAME && item == I_QUIT) {
        app_quit = true;
    } else if (menu == M_OPTIONS) {
        switch (item) {
        case O_FULL: set_full(!full); break;
        case O_MUSIC: prefs.no_music = !prefs.no_music; break;
        case O_SOUND: app_mute = !app_mute, prefs.no_sound = app_mute; break;
        }
        keep();
    }
    app_dirty = true;
}
static bool event(const EventRecord *e)         /* full screen has a window of its own */
{
    if (app_quit && full)
        set_full(false);
    if (!full)
        return false;
    if (e->what == updateEvt && (WindowPtr)e->message == app_fullwin) {
        BeginUpdate(app_fullwin);
        app_show_full();
        EndUpdate(app_fullwin);
        return true;
    }
    if (e->what == mouseDown) {
        Point p = e->where;
        int w = app_full.w, h = app_full.h, fw = MIN(w, h * SW / SH), fh = fw * SH / SW;
        SetPort(app_fullwin);
        GlobalToLocal(&p);
        int x = p.h - (w - fw) / 2, y = p.v - (h - fh) / 2;
        if (ready && together < 0 && x >= 0 && y >= 0 && x < fw && y < fh)
            game_click(x * SW / fw, y * SH / fh);
        return true;
    }
    return false;
}
static bool closing(void)
{
    set_full(false);
    if (together >= 0)
        tw_leave();
    keep();
    if (player)
        SndDisposeChannel(player, true);
    return true;
}

static uint8_t *resource(OSType type, uint32_t *n)
{
    Handle h = GetResource(type, 128);
    if (!h)
        return 0;
    HLock(h);
    *n = (uint32_t)GetHandleSize(h);
    return Gn(rd32(h), *n);
}
static void start(void)
{
    alone();
    uint32_t n = 0;
    const uint8_t *a = resource(FOUR_CC('N', 'f', 'N', 'a'), &n);
    dice = NFClockNow() * 2654435761u ^ TickCount();
    ready = a && art_open(a, n);
    app_mute = prefs.no_sound;
    if (!ready)
        return;
    if (ss_begin())
        two_begin();
    else
        game_first();
}

int main(void)
{
    static struct app a = { .name = "New Balls Please", .creator = FOUR_CC('N', 'f', 'N', 'B'), .w = W, .h = H, .own_full = true, .fill = set_full, .period = 1, .background = true, .start = start,
                            .tick = tick, .draw = draw, .press = press, .key = key, .menus = menus, .command = command, .close = closing, .event = event };
    return app_run(&a);
}
