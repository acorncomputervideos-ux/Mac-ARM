/*
 * Edwin's Night Out - a platform game over the rooftops of London (1.5;
 * original code, pictures, levels and music; docs/NATIVE.md). play.h is
 * what happens, draw.h how it looks, night.h the way through it; this is
 * the window, the keys and the band.
 */
#define THIS_GAME TG_NIGHTOUT
#include "apps/common/app.h"
#include "apps/nightout/night.h"

enum { Z = 2, W = SW * Z, H = SH * Z };
enum { M_GAME = 129, M_EDIT = 130, M_OPTIONS = 131 };
enum { I_TITLE = 1, I_STREET, I_AGAIN, I_PAUSE = 5, I_HOW, I_FORGET, I_QUIT = 9 };
enum { O_FULL = 1, O_MUSIC = 3, O_SOUND, O_HAT = 6 };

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
    int want = prefs.no_music || FrontWindow() != (full ? app_fullwin : app_win) ? 0 : wanted, to = N.paused ? 30 : 84;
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
    int done = 0;
    for (int i = 0; i < LEVELS; i++)
        done += prefs.best[i].done != 0, trophy_if((prefs.best[i].bells & 7) == 7, 1);
    trophy_if(done > 0, 0), trophy_if(done * 2 >= LEVELS, 2), trophy_if(prefs.seen_end, 3), trophy_if(bells_all() == 3 * LEVELS, 4);
}
static void keep(void) { prizes(), app_save("Edwin's Night Out", &prefs, sizeof prefs); }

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
    night_draw();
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
static void see_hat(void)
{
    /* from the first of December to Twelfth Night, as the desktop has it */
    uint32_t days = NFClockNow() / 86400, year = 1904;
    while (days >= (year % 4 ? 365u : 366u))
        days -= year++ % 4 ? 365 : 366;
    uint32_t dec = year % 4 ? 334 : 335;
    hat = prefs.hat == 1 || (!prefs.hat && year >= 2020 && (days >= dec || days < 6));
}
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
        if (N.screen == N_PLAY && !N.paused)
            N.paused = true, app_dirty = true;
        return;
    }
    KeyMap k;
    GetKeys(k);
    if (!down(k, 0x37)) {
        in |= (down(k, 0x7b) || down(k, 0x00)) * IN_L | (down(k, 0x7c) || down(k, 0x02)) * IN_R;       /* the arrows, or WASD */
        in |= (down(k, 0x7e) || down(k, 0x0d)) * IN_U | (down(k, 0x7d) || down(k, 0x01)) * IN_D;
        in |= (down(k, 0x31) || down(k, 0x06) || down(k, 0x24)) * IN_JUMP;                             /* Space, Z, Return */
        in |= (down(k, 0x07) || down(k, 0x38) || down(k, 0x3c)) * IN_POUNCE;                           /* X, Shift */
    }
    for (int i = 0; i < n; i++) {
        night_step(in | tapped);
        tapped = 0;
    }
    if (full) {
        cv_use(&app_full);
        night_draw();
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
    if (ch == 27) {
        if (N.screen == N_TITLE && full)
            set_full(false);
        else
            night_escape();
    } else if ((ch == 'p' || ch == 'P') && N.screen == N_PLAY) {
        N.paused = !N.paused;
    } else if (ch == 'f' || ch == 'F') {
        set_full(!full);
    } else if ((ch == ' ' || ch == 13 || ch == 'z' || ch == 'Z') && !down(k, vk)) {
        tapped |= IN_JUMP;
    } else if ((ch == 'x' || ch == 'X') && !down(k, vk)) {
        tapped |= IN_POUNCE;
    }
    if (N.paused && N.screen == N_PLAY && ch == ' ')
        N.paused = false;
    app_dirty = true;
}
static void press(int x, int y, int clicks, int mods)
{
    (void)clicks, (void)mods;
    x /= Z, y /= Z;
    if (N.screen == N_STREET) {
        int h = (x - 12) / 74, i = (y - 92) / 42;
        if (x >= 12 && h < 5 && (x - 12) % 74 < 64 && y >= 92 && i < 3 && may_play(h * 3 + i)) {
            if (N.pick == h * 3 + i)
                begin(N.pick);
            else
                N.pick = h * 3 + i, app_sound(SO_PICK);
        }
    } else {
        tapped |= IN_JUMP;
    }
}

static void menus(void)
{
    MenuHandle g = GetMenuHandle(M_GAME), o = GetMenuHandle(M_OPTIONS);
    if (N.screen == N_PLAY) EnableItem(g, I_AGAIN), EnableItem(g, I_PAUSE);
    else DisableItem(g, I_AGAIN), DisableItem(g, I_PAUSE);
    CheckItem(g, I_PAUSE, N.paused);
    CheckItem(o, O_MUSIC, !prefs.no_music), CheckItem(o, O_SOUND, !app_mute), CheckItem(o, O_HAT, hat);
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
        case I_STREET: N.pick = may_play(prefs.at) ? prefs.at : 0, to_street(); break;
        case I_AGAIN: begin(N.level); break;
        case I_PAUSE: N.paused = !N.paused; break;
        case I_HOW:
            tell("The arrows (or A, S, D and W) prowl and climb. Space jumps: hold it to go higher. X pounces, even in the air. "
                 "Down and Space drops through a plank. P waits, F fills the screen, Esc goes back to the street.");
            break;
        case I_FORGET:
            memset(prefs.best, 0, sizeof prefs.best);
            prefs.at = 0, N.pick = 0;
            keep();
            to_title();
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
        case O_HAT: prefs.hat = hat ? 2 : 1, see_hat(); break;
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
        tapped |= IN_JUMP;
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
    if (app_load("Edwin's Night Out", &prefs, sizeof prefs) != (int32_t)sizeof prefs || prefs.magic != NO_MAGIC || prefs.at >= LEVELS)
        memset(&prefs, 0, sizeof prefs), prefs.magic = NO_MAGIC;
    app_mute = prefs.no_sound;
    prizes();
    see_hat();
    uint32_t n = 0, m = 0;
    const uint8_t *a = resource(FOUR_CC('N', 'f', 'N', 'a'), &n), *l = resource(FOUR_CC('N', 'f', 'N', 'l'), &m);
    ready = a && l && art_open(a, n) && levels_open(l, m);
    if (ready)
        to_title();
}

int main(void)
{
    static struct app a = { .name = "Edwin's Night Out", .creator = FOUR_CC('N', 'f', 'E', 'N'), .w = W, .h = H, .own_full = true, .fill = set_full, .period = 1, .background = true, .start = start,
                            .tick = tick, .draw = draw, .press = press, .key = key, .menus = menus, .command = command, .close = closing, .event = event };
    return app_run(&a);
}
