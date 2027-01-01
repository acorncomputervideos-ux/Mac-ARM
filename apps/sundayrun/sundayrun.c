/*
 * The Sunday Run, a Ninefold application (original code, pictures, sounds and
 * music; docs/SUNDAYRUN.md): a borrowed sports car, a cat, and five stretches
 * of road to do before tea. road.h draws it, drive.h drives it, run.h and
 * screens.h are the game; this is the window, the wireless and the engine.
 */
#define THIS_GAME TG_SUNDAYRUN
#include "apps/common/app.h"
#include "media/inflate.c"
#define MP3_NO_STRING
#define bits mp3_bits
#include "media/mp3.c"
#undef bits
#define AHEAD WL_AHEAD                  /* VECTOR's player; its ring is not our road */
#include "apps/vector/player.h"
#undef AHEAD
#include "apps/sundayrun/edition.h"
static int cv_wave(int a) { return (cv_sin(a) + cv_sin(a * 3 / 2 + 40)) / 205; }
#define SPRINT(b, ...) ksnprintf(b, sizeof b, __VA_ARGS__)
#define SPRINT_N(b, n, ...) ksnprintf(b, n, __VA_ARGS__)
#include "apps/sundayrun/art.gen.h"
#include "apps/sundayrun/gfx.h"
#include "apps/sundayrun/letters.h"
#include "apps/sundayrun/road.h"
#include "apps/sundayrun/stage.h"
#include "apps/sundayrun/drive.h"
#include "apps/sundayrun/places.h"
#include "apps/sundayrun/run.h"
#include "apps/sundayrun/screens.h"

enum { Z = 2, W = SW * Z, H = SH * Z };
enum { M_GAME = 129, M_EDIT = 130, M_OPTIONS = 131 };
enum { I_TITLE = 1, I_PAUSE, I_HOW = 4, I_FORGET, I_QUIT = 7 };
enum { O_FULL = 1, O_MUSIC = 3, O_SOUND };
#define NAME "The Sunday Run"

static bool full, ready;
static int tapped;

/* ---- the wireless, and the pair of buffers it plays into ---- */
static SndChannelPtr player;
static Ptr heads, buffer[2];
static int playing, wanted, loud;
static void band_loud(void)
{
    SndCommand c = { volumeCmd, 0, (int32_t)((uint32_t)loud << 16 | (uint32_t)loud) };
    if (player)
        SndDoImmediate(player, &c);
}
static void band_fill(int i)
{
    band_take((int16_t *)Gn(buffer[i] + 16, BLOCK * 4), BLOCK);
    wr32(buffer[i], BLOCK), wr32(buffer[i] + 4, 1);
}
static void band_back(SndChannelPtr c, const SndCommand *cmd)
{
    (void)c;
    if (cmd->cmd == SND_DOUBLEBACK && playing)
        band_fill(cmd->param1 & 1);
}
static void band_stop(void)
{
    if (player)
        SndDisposeChannel(player, true);
    player = 0, playing = 0;
}
static bool band_start(int id)
{
    static Handle tune[8];
    Handle *h = &tune[id & 7];
    if (!*h && (*h = GetResource(FOUR_CC('N', 'f', 'T', 'm'), (int16_t)(127 + id))) != 0)
        HLock(*h);
    band.to[0] = 4096;
    if (!*h || !band_open(0, Gn(rd32(*h), (uint32_t)GetHandleSize(*h)), (int)GetHandleSize(*h)))
        return false;
    if (!heads)
        heads = NewPtrClear(24), buffer[0] = NewPtrClear(16 + BLOCK * 4), buffer[1] = NewPtrClear(16 + BLOCK * 4);
    if (!heads || !buffer[0] || !buffer[1] || SndNewChannel(&player, sampledSynth, 0, 0) != noErr) {
        player = 0;
        return false;
    }
    SndSetNativeCallBack(player, band_back);
    wr16(heads, 2), wr16(heads + 2, 16), wr16(heads + 4, 0), wr16(heads + 6, 0);
    wr32(heads + 8, 44100u << 16), wr32(heads + 12, buffer[0]), wr32(heads + 16, buffer[1]), wr32(heads + 20, 0);
    playing = id;
    band_loud();
    band_fill(0), band_fill(1);
    if (SndPlayDoubleBuffer(player, heads) == noErr)
        return true;
    band_stop();
    return false;
}
static bool here(void) { return FrontWindow() == (full ? app_fullwin : app_win); }
static void band_tick(void)
{
    int want = prefs.no_music || !here() ? 0 : wanted, to = G1.paused ? 50 : G1.screen == S_RUN ? 104 : 120;
    band.mudto = G1.paused ? 0 : 4096;
    if (playing != want && loud && player) {
        loud = MAX(loud - 10, 0);
        band_loud();
    } else if (playing != want) {
        band_stop();
        if (want && !band_start(want))
            wanted = 0;
    } else if (playing) {
        if (loud != to) {
            loud += loud < to ? MIN(4, to - loud) : -MIN(4, loud - to);
            band_loud();
        }
        if (band.in - band.out < BLOCK + 1152)
            band_make();
    }
}
static void play_music(int id) { wanted = id; }
static void play_sound(int id) { if (!G1.demo || id == SO_MOVE || id == SO_PICK) app_sound(199 + id); }
static void rumble(int much, int time) { if (!G1.demo) NFRumble((int16_t)MIN(255, much), (int16_t)(much / 2), (int16_t)(time * 17)); }

/* ---- the engine: one note, round and round ---- */
static SndChannelPtr motor;
static void engine(int hz, int much)
{
    static int revs, hum;
    static Handle h;
    if (much && !motor) {
        if (!h && (h = GetResource(FOUR_CC('N', 'f', 'T', 'm'), 160)) != 0)
            HLock(h);
        if (!h || SndNewChannel(&motor, sampledSynth, 0, 0) != noErr) {
            motor = 0;
            return;
        }
        SndCommand on = { soundCmd, 0, (int32_t)rd32(h) }, note = { freqCmd, 0, 128 };
        for (int i = 0; i < 2; i++)
            SndDoImmediate(motor, &on), SndDoImmediate(motor, &note);
        hum = -1, revs = 128;
    }
    if (!motor)
        return;
    if (hum != much) {
        SndCommand c = { volumeCmd, 0, much << 16 | much };
        SndDoImmediate(motor, &c);
        hum = much;
    }
    if (much && ABS(hz - revs) > 1) {
        SndCommand c = { freqCmd, 0, 90 + hz * 3 / 2 };
        SndDoImmediate(motor, &c);
        revs = hz;
    }
}
static void hum_along(void)
{
    bool on = here() && !prefs.no_sound && G1.screen == S_RUN && !G1.paused;
    engine(me.revs, on ? me.boosting ? 74 : 40 + me.revs / 10 : 0);
}

/* ---- what is kept ---- */
static void prizes(void)
{
    trophy_if(prefs.homes, 0), trophy_if((prefs.homes >> 9 & 7) == 7, 1), trophy_if(prefs.seen == 0xfff, 2);
    trophy_if(prefs.morags >= 10, 3), trophy_if(prefs.wardens >= 10, 4), trophy_if(prefs.best[0] >= 300000, 5), trophy_if(prefs.tins >= 1000, 6);
}
static void keep(void) { prizes(), app_save(NAME, &prefs, sizeof prefs); }
static const char *ghost_name(int place)
{
    static char b[40];
    SPRINT(b, "Sunday Run Ghost %d", place + 1);
    return b;
}
static bool ghost_load(int place)
{
    struct ghost *g = &ghosts[0];
    return app_load(ghost_name(place), g, sizeof *g) == (int32_t)sizeof *g && g->n > 0 && g->n <= GHOST && g->time == prefs.quickest[place];
}
static void ghost_keep(int place) { app_save(ghost_name(place), &ghosts[1], sizeof ghosts[1]); }

/* ---- the small screen, on the large one ---- */
static int16_t from[1920];
static void show_on(uint32_t *to, int w, int h)
{
    int fw = MIN(w, h * SW / SH), fh = fw * SH / SW, was = -1;
    int x0 = (w - fw) / 2, y0 = (h - fh) / 2;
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
    write_notes(to + (size_t)(y0 * w + x0), w, fw, fh);
}
static void draw(void)
{
    if (!ready) {
        cv_rect(0, 0, W, H, 0x140c2c);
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

/* ---- hands ---- */
static bool down(const KeyMap k, int code) { return ((const uint8_t *)k)[code >> 3] >> (code & 7) & 1; }
static void tick(void)
{
    static uint32_t last;
    static int late, easy, pace = 1;    /* as VECTOR has it: one step a picture, or steadily two */
    uint32_t now = TickCount();
    if (pace == 2 && now - last < 2)
        return;
    int n = (int)MIN(now - last, 4u), steer = 0;
    last = now;
    late = MAX(0, MIN(90, late + (n > pace ? 6 : -1)));
    if (pace == 1 && late >= 60) pace = 2, easy = late = 0;
    if (pace == 2 && easy >= 180) pace = 1, easy = late = 0;
    int64_t began = NFMicros();
    if (!ready)
        return;
    app_mute = prefs.no_sound;
    band_tick(), hum_along();
    if (!here()) {
        if (G1.screen == S_RUN && !G1.paused)
            G1.paused = true, G1.pick = 0, app_dirty = true;
        return;
    }
    KeyMap k;
    GetKeys(k);
    uint32_t held = 0;
    int16_t lean[4];
    bool stick = NFSticks(lean), tall = stick && ABS(lean[1]) > 6000;   /* pushed up, a stick is an arrow too: not the pedals */
    if (!down(k, 0x37)) {
        bool l = down(k, 0x7b) || down(k, 0x00), r = down(k, 0x7c) || down(k, 0x02);
        held |= ((down(k, 0x7e) && !tall) || down(k, 0x0d) || down(k, 0x06) || down(k, 0x24)) * K_GO;
        held |= ((down(k, 0x7d) && !tall) || down(k, 0x01) || down(k, 0x07)) * K_BRAKE | down(k, 0x31) * K_BOOST;
        steer = (r - l) * 256;
    }
    if (stick && ABS(lean[0]) > 5000) {        /* as far as it is pushed, and gently about the middle */
        int a = MIN(256, (ABS(lean[0]) - 5000) * 256 / 24000);
        a = (a * 3 + a * a / 256) / 4;
        steer = lean[0] < 0 ? -a : a;
    }
    held |= steer < -40 ? K_LEFT : steer > 40 ? K_RIGHT : 0;
    for (int i = 0; i < n; i++)
        game_step(held, steer, (uint32_t)tapped), tapped = 0;
    if (full) {
        cv_use(&app_full);
        game_draw();
        show_on(cv_px, app_full.w, app_full.h);
        app_show_full();
        easy = NFMicros() - began < 11000 ? easy + 1 : 0;
    } else {
        pace = 1, late = 0, app_dirty = true;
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
    if (ch == 27 && G1.screen == S_ATTRACT && full)
        set_full(false);
    else if (ch == 'f')
        set_full(!full);
    else if (!down(k, vk)) {
        if (ch == 'p' && G1.screen == S_RUN)
            G1.paused = !G1.paused, G1.pick = 0;
        tapped |= ch == 27 || (ch == 'x' && G1.screen != S_RUN && G1.screen != S_ATTRACT) ? IN_BACK : ch == ' ' || ch == 13 || (ch == 'p' && G1.screen != S_RUN) || G1.screen == S_ATTRACT ? IN_OK : ch == 28 || ch == 'a' ? IN_L : ch == 29 || ch == 'd' ? IN_R : ch == 30 || ch == 'w' ? IN_U : ch == 31 || ch == 's' ? IN_D : 0;
    }
    app_dirty = true;
}
static void press(int x, int y, int clicks, int mods)
{
    (void)clicks, (void)mods;
    x /= Z, y /= Z;
    if (G1.screen == S_TITLE) {
        if (x < 22 || x > 194 || y < 152 || y >= 152 + 4 * 19)
            return;
        G1.pick = (y - 152) / 19;
    } else if (G1.screen == S_WHERE) {
        int i = (x - 14) / 114 + (y - 50) / 62 * 4;
        if (x < 14 || y < 50 || y >= 236 || (x - 14) / 114 > 3)
            return;
        if (i != G1.pick) {
            G1.pick = i, play_sound(SO_MOVE);
            return;
        }
    } else if (G1.screen == S_RADIO && y > 148 && y < 174 && x > 150 && x < 334) {
        int i = MIN(TUNES - 1, (x - 152) / 46);
        if (i != G1.tune)
            G1.tune = i, play_music(i + 1), play_sound(SO_MOVE);
        return;
    } else if (G1.screen == S_RUN) {
        if (!G1.paused || y < 116 || y >= 176)
            return;
        G1.pick = (y - 116) / 20;
    }
    tapped |= IN_OK;
}

static void menus(void)
{
    MenuHandle g = GetMenuHandle(M_GAME), o = GetMenuHandle(M_OPTIONS);
    if (G1.screen == S_RUN) EnableItem(g, I_PAUSE);
    else DisableItem(g, I_PAUSE);
    CheckItem(g, I_PAUSE, G1.paused);
    CheckItem(o, O_MUSIC, !prefs.no_music), CheckItem(o, O_SOUND, !prefs.no_sound);
}
static void command(int menu, int item)
{
    if (menu == M_GAME && item == I_QUIT) {
        app_quit = true;
    } else if (menu == M_GAME && ready) {
        switch (item) {
        case I_TITLE: G1.paused = false, to_title(); break;
        case I_PAUSE: G1.paused = !G1.paused, G1.pick = 0; break;
        case I_HOW: to_title(), G1.screen = S_HOW; break;
        case I_FORGET: {
            bool m = prefs.no_music, s = prefs.no_sound;
            memset(&prefs, 0, sizeof prefs);
            prefs.magic = RUN_MAGIC, prefs.no_music = m, prefs.no_sound = s;
            keep(), to_title();
            break;
        }
        }
    } else if (menu == M_OPTIONS) {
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
        tapped |= G1.screen == S_RUN ? 0 : IN_OK;
        return true;
    }
    return false;
}
static bool closing(void)
{
    set_full(false);
    keep();
    band_stop();
    if (motor)
        SndDisposeChannel(motor, true);
    motor = 0;
    return true;
}
static bool unpack(int id, uint8_t *to, size_t room)
{
    Handle h = GetResource(FOUR_CC('N', 'f', 'S', 'a'), (int16_t)id);
    if (!h)
        return false;
    HLock(h);
    uint32_t n = (uint32_t)GetHandleSize(h);
    bool ok = inflate_zlib(Gn(rd32(h), n), n, to, room) > 0;
    HUnlock(h), ReleaseResource(h);
    return ok;
}
static void start(void)
{
    if (app_load(NAME, &prefs, sizeof prefs) != (int32_t)sizeof prefs || prefs.magic != RUN_MAGIC)
        memset(&prefs, 0, sizeof prefs), prefs.magic = RUN_MAGIC;
    static uint8_t art[2 << 20], let[3 << 20];
    ready = unpack(128, art, sizeof art) && unpack(129, let, sizeof let);
    if (!ready)
        return;
    letters_open(let);
    art_data = art, tex_open(P_TEX0, 7);
    attract(true);
}

int main(void)
{
    static struct app a = { .name = NAME, .creator = FOUR_CC('N', 'f', 'S', 'u'), .w = W, .h = H, .own_full = true, .fill = set_full, .period = 1, .background = true, .start = start,
                            .tick = tick, .draw = draw, .press = press, .key = key, .menus = menus, .command = command, .close = closing, .event = event };
    return app_run(&a);
}
