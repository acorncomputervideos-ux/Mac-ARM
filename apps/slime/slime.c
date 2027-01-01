/*
 * Slime and Punishment - snails, sprouts and no hard feelings: turns taken
 * at lobbing things over ground that falls to bits (original code, pictures,
 * sounds and music; docs/NATIVE.md). snails.h has the rules, game.h what it
 * looks like; this is the window, the keys and the band.
 */
#define THIS_GAME TG_SLIME
#include "apps/common/app.h"
#include "apps/slime/game.h"

enum { Z = 2, W = SW * Z, H = SH * Z };
enum { M_GAME = 129, M_EDIT = 130, M_OPTIONS = 131 };
enum { I_TITLE = 1, I_WHO, I_AGAIN, I_PAUSE = 5, I_HOW, I_KEYS, I_QUIT = 9 };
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
    trophy_if(prefs.games > 0, 0), trophy_if(prefs.games >= 10, 1), trophy_if(prefs.games >= 50, 3);
    if (ui.screen == U_PLAY && gn.phase == T_OVER && gn.winner >= 0 && gn.t[gn.winner].kind == K_PERSON) {
        int n = 0;
        for (int i = gn.winner * PER; i < gn.winner * PER + PER; i++)
            n += alive(i);
        trophy_if(n == gn.per, 2);
    }
}
static void keep(void) { prizes(), app_save("Slime and Punishment", &prefs, sizeof prefs); }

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
static void draw(void)
{
    if (!ready) {
        cv_rect(0, 0, W, H, 0x140f30);
        return;
    }
    game_draw();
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
static int tapped;                      /* pressed and let go again between two looks */
static void tick(void)
{
    static uint32_t last;
    uint32_t now = TickCount();
    int n = (int)MIN(now - last, 4u), in = 0;
    last = now;
    if (!ready)
        return;
    band_tick();
    if (FrontWindow() != (full ? app_fullwin : app_win)) {
        if (ui.screen == U_PLAY && !ui.paused && gn.phase != T_OVER)
            ui.paused = 1, app_dirty = true;
        return;
    }
    KeyMap k;
    GetKeys(k);
    if (!down(k, 0x37)) {
        in |= (down(k, 0x7b) || down(k, 0x00)) * IN_L | (down(k, 0x7c) || down(k, 0x02)) * IN_R;       /* the arrows, or WASD */
        in |= (down(k, 0x7e) || down(k, 0x0d)) * IN_U | (down(k, 0x7d) || down(k, 0x01)) * IN_D;
        in |= down(k, 0x31) * IN_FIRE | down(k, 0x24) * IN_HOP | (down(k, 0x33) || down(k, 0x0b)) * IN_FLIP;   /* Space; Return; Delete, B */
    }
    for (int i = 0; i < n; i++) {
        game_step(in | tapped);
        tapped = 0;
    }
    if (full) {
        cv_use(&app_full);
        game_draw();
        show_on(cv_px, app_full.w, app_full.h);
        app_show_full();
    } else {
        app_dirty = true;
    }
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
    if (ch == 27) {
        if (ui.screen == U_TITLE && full)
            set_full(false);
        else
            escape();
    } else if (ch == 'p' && ui.screen == U_PLAY && gn.phase != T_OVER) {
        ui.paused = !ui.paused;
    } else if (ch == 'f') {
        set_full(!full);
    } else if (ch == 'q' || ch == 9) {
        if (ui.screen == U_PLAY)
            bag_open();
    } else if (ch == 'n' && bag_may()) {
        gn_change();
    } else if (ch == 'r') {
        next_fuse();
    } else if ((ch == '[' || ch == ']') && bag_may() && !ui.bag) {
        choose_next(ch == '[' ? -1 : 1);
    } else if (ch >= '1' && ch <= '5' && bag_may()) {
        gn.t[gn.team].fuse = (uint8_t)(ch - '0'), app_sound(SO_CLICK);
    } else if (gone) {
        tapped |= ch == ' ' ? IN_FIRE : ch == 13 ? IN_HOP : ch == 8 || ch == 'b' ? IN_FLIP : ch == 28 ? IN_L : ch == 29 ? IN_R : ch == 30 ? IN_U : ch == 31 ? IN_D : 0;
    }
    if (ui.paused && ch == ' ')
        ui.paused = 0;
    app_dirty = true;
}
static void press(int x, int y, int clicks, int mods)
{
    (void)clicks, (void)mods;
    if (ready)
        game_click(x / Z, y / Z), app_dirty = true;
}
static void wheel(int x, int y, int n)
{
    (void)x, (void)y;
    if (ready && bag_may() && !ui.bag)
        choose_next(n > 0 ? 1 : -1), app_dirty = true;
}

static void menus(void)
{
    MenuHandle g = GetMenuHandle(M_GAME), o = GetMenuHandle(M_OPTIONS);
    if (ui.screen == U_PLAY) EnableItem(g, I_AGAIN), EnableItem(g, I_PAUSE);
    else DisableItem(g, I_AGAIN), DisableItem(g, I_PAUSE);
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
    if (menu == M_GAME && ready) {
        switch (item) {
        case I_TITLE: to_title(); break;
        case I_WHO: to_title(), to_setup(); break;
        case I_AGAIN: play_new(TickCount() * 2654435761u); break;
        case I_PAUSE: ui.paused = !ui.paused; break;
        case I_HOW:
            tell("Take turns to be rude to the other snails. Left and Right crawl, Up and Down aim. Hold Space for more puff and let go. "
                 "Sprouts drift in the wind, eggs bounce. The water is bad for everybody. The last team standing wins.");
            break;
        case I_KEYS:
            tell("Q opens the bag of weapons; [ and ] go through it. Return hops, B hops backwards, N is another of your snails. "
                 "1 to 5 (or R) sets an egg's seconds. P waits, F fills the screen. Players take turns at the same keys, or a controller each.");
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
        if (ready && x >= 0 && y >= 0 && x < fw && y < fh)
            game_click(x * SW / fw, y * SH / fh);
        return true;
    }
    return false;
}
static bool closing(void)
{
    set_full(false);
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
    if (app_load("Slime and Punishment", &prefs, sizeof prefs) != (int32_t)sizeof prefs)
        prefs.magic = 0;
    uint32_t n = 0;
    const uint8_t *a = resource(FOUR_CC('N', 'f', 'S', 'a'), &n);
    dice = NFClockNow() * 2654435761u ^ TickCount();
    ready = a && art_open(a, n);
    if (ready)
        game_first();
    app_mute = prefs.no_sound;
}

int main(void)
{
    static struct app a = { .name = "Slime and Punishment", .creator = FOUR_CC('N', 'f', 'S', 'P'), .w = W, .h = H, .own_full = true, .fill = set_full, .period = 1, .background = true, .start = start,
                            .tick = tick, .draw = draw, .press = press, .key = key, .menus = menus, .command = command, .close = closing, .event = event, .wheel = wheel };
    return app_run(&a);
}
