/*
 * VECTOR: Beyond the Grid - a 3D platform adventure (original code, story,
 * characters, worlds, pictures, sounds and music; docs/NATIVE.md). world.h and
 * bosses.h have the rules, gfx.h and scene.h draw them, game.h is everything
 * round them; this is the window, the keys and the band.
 */
#include "apps/common/app.h"
#include "apps/vector/game.h"

enum { Z = 2, W = SW * Z, H = SH * Z };
enum { M_GAME = 129, M_EDIT = 130, M_OPTIONS = 131 };
enum { I_TITLE = 1, I_PAUSE, I_HOW = 4, I_KEYS, I_QUIT = 7 };
enum { O_FULL = 1, O_MUSIC = 3, O_SOUND };

static bool full, ready;
static int tapped;                              /* pressed and let go again between two looks; and the mouse */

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
    static Handle tune[TUNES];
    int want = prefs.no_music || FrontWindow() != (full ? app_fullwin : app_win) ? 0 : wanted, to = ui.paused ? 34 : ui.screen == U_PLAY ? 80 : 92;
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
static void keep(void) { dirty = false, app_save("VECTOR", &prefs, sizeof prefs); }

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
        cv_rect(0, 0, W, H, 0x000000);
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
static void tick(void)
{
    static uint32_t last;
    static int was;
    uint32_t now = TickCount();
    int n = (int)MIN(now - last, 4u), in = 0;
    last = now;
    if (!ready)
        return;
    app_mute = prefs.no_sound;
    band_tick();
    if (dirty)
        keep();
    if (FrontWindow() != (full ? app_fullwin : app_win)) {
        if (ui.screen == U_PLAY && !ui.paused)
            ui.paused = 1, ui.sel = 0, app_dirty = true;
        return;
    }
    KeyMap k;
    GetKeys(k);
    if (!down(k, 0x37)) {
        static const struct { uint8_t code; uint16_t what; } on[] = {
            { 0x7b, K_L }, { 0x7c, K_R }, { 0x7e, K_U }, { 0x7d, K_D }, { 0x00, K_L }, { 0x02, K_R }, { 0x0d, K_U }, { 0x01, K_D }, { 0x31, K_JUMP }, { 0x07, K_SPIN }, { 0x08, K_DASH }, { 0x38, K_DASH },
            { 0x09, K_POUND }, { 0x03, K_PULSE }, { 0x0c, K_CL }, { 0x0e, K_CR }, { 0x23, K_PAUSE }, { 0x35, K_BACK }, { 0x24, K_OK } };
        for (int i = 0; i < (int)ARRAY_SIZE(on); i++)
            if (down(k, on[i].code)) in |= on[i].what;
    }
    int press = (in & ~was) | tapped;
    for (int i = 0; i < n; i++) {
        game_step(in, press);
        press = 0, was = in, tapped = 0;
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
    if (ch == 27 && ui.screen == U_TITLE && full) {
        set_full(false);
    } else if (!down(k, vk)) {
        tapped |= ch == ' ' ? K_JUMP : ch == 13 ? K_OK : ch == 27 ? K_BACK : ch == 'p' ? K_PAUSE : ch == 'x' ? K_SPIN : ch == 'c' ? K_DASH : ch == 'v' ? K_POUND : ch == 'f' ? K_PULSE
                : ch == 28 || ch == 'a' ? K_L : ch == 29 || ch == 'd' ? K_R : ch == 30 || ch == 'w' ? K_U : ch == 31 || ch == 's' ? K_D : 0;
    }
    app_dirty = true;
}
static void press(int x, int y, int clicks, int mods)
{
    (void)clicks, (void)mods;
    if (ready)
        tapped |= game_click(x / Z, y / Z), app_dirty = true;
}
static void menus(void)
{
    MenuHandle g = GetMenuHandle(M_GAME), o = GetMenuHandle(M_OPTIONS);
    if (ui.screen == U_PLAY && ui.paused != 2) EnableItem(g, I_PAUSE);
    else DisableItem(g, I_PAUSE);
    CheckItem(g, I_PAUSE, ui.paused == 1);
    CheckItem(o, O_MUSIC, !prefs.no_music), CheckItem(o, O_SOUND, !prefs.no_sound);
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
    if (menu == M_GAME && item == I_QUIT) {
        app_quit = true;
    } else if (menu == M_GAME && ready) {
        switch (item) {
        case I_TITLE: go_to(U_TITLE, 0); break;
        case I_PAUSE: if (ui.screen == U_PLAY && ui.paused != 2) ui.paused = !ui.paused, ui.sel = 0; break;
        case I_HOW:
            tell("The Nexus has gone out, and you are the only one awake. Get VECTOR to the beacon at the end of each level. Crystals give it more to work with, three records are hidden in each place, "
                 "and all nine of a world open a door. It learns the rest of its tricks on the way.");
            break;
        case I_KEYS:
            tell("Arrows or W A S D: go. Space: jump. X: spin. Q and E: look round. Later on, C or Shift: dash. V: ground pound. F: pulse. P waits, Command-F fills the screen. "
                 "On a controller: A, X, B, triggers and Y, with the shoulders or the right stick to look round.");
            break;
        }
    } else if (menu == M_OPTIONS && ready) {
        switch (item) {
        case O_FULL: set_full(!full); break;
        case O_MUSIC: prefs.no_music = !prefs.no_music; break;
        case O_SOUND: prefs.no_sound = !prefs.no_sound; break;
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
            tapped |= game_click(x * SW / fw, y * SH / fh);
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
    if (app_load("VECTOR", &prefs, sizeof prefs) != (int32_t)sizeof prefs)
        prefs.magic = 0;
    uint32_t n = 0, m = 0;
    const uint8_t *a = resource(FOUR_CC('N', 'f', 'N', 'a'), &n), *l = resource(FOUR_CC('N', 'f', 'L', 'v'), &m);
    demo_data = resource(FOUR_CC('N', 'f', 'D', 'm'), &demo_len);
    film_data = resource(FOUR_CC('N', 'f', 'F', 'm'), &film_len);
    fl_seed = NFClockNow() * 2654435761u ^ TickCount();
    ready = a && l && art_split(a, n) && levels_open(l, m);
    if (ready)
        game_first();
    app_mute = prefs.no_sound;
}

int main(void)
{
    static struct app a = { .name = "VECTOR", .creator = FOUR_CC('N', 'f', 'V', 'E'), .w = W, .h = H, .own_full = true, .period = 1, .background = true, .start = start,
                            .tick = tick, .draw = draw, .press = press, .key = key, .menus = menus, .command = command, .close = closing, .event = event };
    return app_run(&a);
}
