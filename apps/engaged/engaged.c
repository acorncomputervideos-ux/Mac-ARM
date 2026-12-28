/*
 * Engaged Tone - the internet of 1997, all of it pretend: a modem that
 * screeches, pages that take their time, and somebody downstairs who wants
 * the phone (original code, words, pictures, sounds and music;
 * docs/NATIVE.md). It never touches the network. line.h is the telephone
 * line, pages.h the internet, web.h what it all looks like; this is the
 * window, the keys and the loudspeaker.
 */
#include "apps/common/app.h"
#include "apps/engaged/web.h"

enum { Z = 2, W = SW * Z, H = SH * Z };
enum { M_LINE = 129, M_EDIT = 130, M_OPTIONS = 131 };
enum { I_RING = 1, I_HOW = 3, I_QUIT = 5 };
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
    int want = prefs.no_music || FrontWindow() != (full ? app_fullwin : app_win) ? 0 : wanted, to = ln.mum ? 20 : 64;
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
static void play_music(int on) { wanted = on; }
/* the telephone line has a channel to itself, so that it can be put down */
static void line_sound(int id)
{
    static SndChannelPtr line;
    SndCommand f = { flushCmd, 0, 0 }, q = { quietCmd, 0, 0 };
    if (line)
        SndDoImmediate(line, &f), SndDoImmediate(line, &q);
    Handle h = id && !app_mute ? GetResource(FOUR_CC('s', 'n', 'd', ' '), (int16_t)id) : 0;
    if (h && (line || SndNewChannel(&line, sampledSynth, 0, 0) == noErr))
        SndPlay(line, h, true);
}
static void play_sound(int id) { app_sound(id); }
static void keep(void) { app_save("Engaged Tone", &prefs, sizeof prefs); }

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

/* ---- the keys and the clock ---- */
static void tick(void)
{
    static uint32_t last;
    uint32_t now = TickCount();
    int n = (int)MIN(now - last, 4u);
    last = now;
    if (!ready)
        return;
    band_tick();
    for (int i = 0; i < n; i++)                         /* the meter runs whether you look or not */
        game_step();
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
    (void)vk, (void)mods;
    if (!ready)
        return;
    if (ch == 27 && full && ui.screen == U_DESK && !ln.state)
        set_full(false);
    else
        game_key(ch);
    app_dirty = true;
}
static void press(int x, int y, int clicks, int mods)
{
    (void)clicks, (void)mods;
    if (ready)
        game_click(x / Z, y / Z), app_dirty = true;
}
static void release(int x, int y) { (void)x, (void)y, game_release(); }
static void wheel(int x, int y, int n)
{
    (void)x, (void)y;
    if (ready && ui.screen == U_WEB && !ln.mum && !ui.file)
        scroll_by(n * 26), app_dirty = true;
}

static void menus(void)
{
    MenuHandle g = GetMenuHandle(M_LINE), o = GetMenuHandle(M_OPTIONS);
    Str255 t;
    SetMenuItemText(g, I_RING, nf_pstr(t, ln.state == L_ON ? "Hang Up" : ln.state ? "Cancel" : "Connect"));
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
    if (menu == M_LINE && item == I_RING && ready) {
        if (ui.screen == U_BILL) game_key(13);
        if (ln.state == L_ON) line_sound(SO_DROP), line_to(L_IDLE), hang_up();
        else connect();
    } else if (menu == M_LINE && item == I_HOW) {
        tell("Click Connect and wait. If it is engaged, try again. The internet has about a dozen pages, and they come when they are ready. "
             "Every minute costs money, somebody will want the phone, and none of it is real: this never goes near your network.");
    } else if (menu == M_LINE && item == I_QUIT) {
        app_quit = true;
    } else if (menu == M_OPTIONS) {
        switch (item) {
        case O_FULL: set_full(!full); break;
        case O_MUSIC: prefs.no_music = !prefs.no_music; break;
        case O_SOUND: line_sound(0), app_mute = !app_mute, prefs.no_sound = app_mute; break;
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
    if (e->what == mouseUp)
        game_release();
    return false;
}
static bool closing(void)
{
    set_full(false);
    line_sound(0);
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
    if (app_load("Engaged Tone", &prefs, sizeof prefs) != (int32_t)sizeof prefs)
        prefs.magic = 0;
    uint32_t n = 0;
    const uint8_t *a = resource(FOUR_CC('N', 'f', 'E', 'a'), &n);
    dice = NFClockNow() * 2654435761u ^ TickCount();
    ready = a && art_open(a, n);
    if (ready)
        game_first();
    app_mute = prefs.no_sound;
}

int main(void)
{
    static struct app a = { .name = "Engaged Tone", .creator = FOUR_CC('N', 'f', 'E', 'T'), .w = W, .h = H, .own_full = true, .period = 1, .background = true, .start = start,
                            .tick = tick, .draw = draw, .press = press, .key = key, .menus = menus, .command = command, .close = closing, .event = event, .release = release, .wheel = wheel };
    return app_run(&a);
}
