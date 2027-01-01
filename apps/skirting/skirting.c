/*
 * Skirting Board Grand Prix - tiny cars on the kitchen table (1.5; original
 * code, pictures, tracks and music; docs/NATIVE.md). race.h is what
 * happens, game.h the way through it and how it looks; this is the window,
 * the keys, the engines and the band.
 */
#define THIS_GAME TG_SKIRTING
#include "apps/common/app.h"
#include "apps/skirting/game.h"
#include "media/inflate.c"

enum { Z = 2, W = SW * Z, H = SH * Z };
enum { M_GAME = 129, M_EDIT = 130, M_OPTIONS = 131 };
enum { I_TITLE = 1, I_AGAIN, I_PAUSE = 4, I_HOW, I_FORGET, I_QUIT = 8 };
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
    int want = prefs.no_music || FrontWindow() != (full ? app_fullwin : app_win) ? 0 : wanted, to = G2.paused ? 24 : G2.screen == S_RACE ? 52 : 76;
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
/* ---- the engines: a channel each, that only changes its note ---- */
static SndChannelPtr motor[2];
static int revs[2], hum[2];
static void engine(int p, int hz, int much)
{
    static Handle h;
    if (app_mute || FrontWindow() != (full ? app_fullwin : app_win))
        much = 0;
    if (much && !motor[p]) {
        if (!h && (h = GetResource(FOUR_CC('N', 'f', 'T', 'm'), 160)) != 0)
            HLock(h);
        if (!h || SndNewChannel(&motor[p], sampledSynth, 0, 0) != noErr) {
            motor[p] = 0;
            return;
        }
        SndCommand on = { soundCmd, 0, (int32_t)rd32(h) }, note = { freqCmd, 0, 128 };
        SndDoImmediate(motor[p], &on), SndDoImmediate(motor[p], &note);
        hum[p] = -1, revs[p] = 128;
    }
    if (!motor[p])
        return;
    if (hum[p] != much) {
        SndCommand c = { volumeCmd, 0, much << 16 | much };
        SndDoImmediate(motor[p], &c);
        hum[p] = much;
    }
    if (much && (hz - revs[p] > 2 || revs[p] - hz > 2)) {
        SndCommand c = { freqCmd, 0, MAX(hz + 70, 130) };
        SndDoImmediate(motor[p], &c);
        revs[p] = hz;
    }
}

/* ---- a track: packed on the card, painted out in full here ---- */
static uint8_t world[1400 * 1010 * 2];
static bool track_load(int i)
{
    Handle h = GetResource(FOUR_CC('N', 'f', 'S', 'k'), (int16_t)(128 + i));
    if (!h)
        return false;
    HLock(h);
    uint32_t n = (uint32_t)GetHandleSize(h), packed = 0;
    static uint8_t pal[768];
    const uint8_t *z = track_open(&G2.t, Gn(rd32(h), n), n, &packed);
    size_t want = z ? (size_t)(G2.t.w * G2.t.h * 2) : 0;
    bool ok = z && want <= sizeof world && inflate_zlib(z, packed, world, want) == (int64_t)want;
    if (ok) {
        memcpy(pal, G2.t.pal, sizeof pal);
        G2.t.pal = pal, G2.t.px = world, G2.t.surf = world + G2.t.w * G2.t.h;
    }
    HUnlock(h);
    ReleaseResource(h);
    return ok;
}
static void play_music(int id) { wanted = id; }
static void play_sound(int id) { app_sound(id); }
static void prizes(void)               /* the trophies, by what has been done so far */
{
    const struct race *r = &G2.r;
    int raced = 0, gold = 0;
    for (int i = 0; i < r->humans && i < CARS && G2.mode != M_CLOCK; i++)
        trophy_if(r->car[i].done && !r->car[i].place, 0);
    for (int i = 0; i < TRACKS; i++)
        raced += prefs.race[i] != 0;
    for (int i = 0; i < 3; i++)
        gold += prefs.cup[i] == 1;
    trophy_if(gold > 0, 1), trophy_if(raced == TRACKS, 2), trophy_if(gold == 3, 3);
}
static void keep(void) { if (together >= 0) return; prizes(), app_save("Skirting Board Grand Prix", &prefs, sizeof prefs); }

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
    ss_draw(together ? "You are on the right" : "You are on the left");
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
static uint32_t the_same(void) { return tw_sum(G2.seed ^ G2.r.seed * 31u ^ (uint32_t)G2.age << 8 ^ (uint32_t)G2.screen, G2.r.car, (int)sizeof G2.r.car); }
static void both_wait(void) { if (G2.screen == S_RACE) G2.paused = !G2.paused, quiet(); }
static int tapped;                      /* pressed and let go again between two looks */
static void two_begin(void);
static void tick(void)
{
    static uint32_t last;
    uint32_t now = TickCount();
    int n = (int)MIN(now - last, 4u), left = 0, right = 0;
    last = now;
    if (!ready)
        return;
    if (tw_asked()) {       /* it was open already when somebody asked */
        keep();
        if (ss_begin())
            two_begin();
    }
    band_tick();
    if (together >= 0 && FrontWindow() != (full ? app_fullwin : app_win))
        quiet();
    if (together < 0 && FrontWindow() != (full ? app_fullwin : app_win)) {
        engine(0, 0, 0), engine(1, 0, 0);
        if (G2.screen == S_RACE && !G2.paused)
            G2.paused = true, app_dirty = true;
        return;
    }
    KeyMap k;
    GetKeys(k);
    if (!down(k, 0x37) && FrontWindow() == (full ? app_fullwin : app_win)) {
        /* on the left WASD, with Q or the left Shift; on the right the arrows, with Return, the right Shift or the full stop */
        left = down(k, 0x00) * IN_L | down(k, 0x02) * IN_R | down(k, 0x0d) * IN_GO | down(k, 0x01) * IN_BACK | (down(k, 0x0c) || down(k, 0x38)) * IN_USE;
        right = down(k, 0x7b) * IN_L | down(k, 0x7c) * IN_R | down(k, 0x7e) * IN_GO | down(k, 0x7d) * IN_BACK | (down(k, 0x24) || down(k, 0x3c) || down(k, 0x2f)) * IN_USE;
        if (down(k, 0x31))
            right |= G2.players > 1 && together < 0 ? 32 : IN_USE | 32;
    }
    if (together >= 0) {
        if (ss_steps(n, left | right | tapped, the_same, both_wait, game_escape))
            tapped = 0;
        n = 0;
    }
    for (int i = 0; i < n; i++) {
        game_step(left, right | tapped);
        tapped = 0;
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
    prefs.magic = SK_MAGIC, prefs.who[1] = 7, prefs.skill = 1, prefs.no_music = quiet, G2.seed = tw.seed;
    two_houses();
}
static void alone(void)                 /* its own choices, from the card */
{
    if (app_load("Skirting Board Grand Prix", &prefs, sizeof prefs) != (int32_t)sizeof prefs || prefs.magic != SK_MAGIC || prefs.at >= TRACKS || prefs.who[0] >= DRIVERS || prefs.who[1] >= DRIVERS || prefs.skill > 2)
        memset(&prefs, 0, sizeof prefs), prefs.magic = SK_MAGIC, prefs.who[1] = 7;
}
static void key(int ch, int vk, int mods)
{
    (void)mods;
    KeyMap k;
    GetKeys(k);
    int mine = ready ? ss_key(ch, G2.screen == S_WHO) : 0;
    if (mine == 2)
        alone(), to_title();
    if (mine) {
        app_dirty = true;
        return;
    }
    if (together >= 0 && (ch == 'p' || ch == 'P')) {
        ss_more |= SS_PAUSE;
        return;
    }
    if (ch == 27) {
        if (G2.screen == S_TITLE && full)
            set_full(false);
        else
            game_escape();
    } else if ((ch == 'p' || ch == 'P') && G2.screen == S_RACE) {
        G2.paused = !G2.paused, quiet();
    } else if (ch == 'f' || ch == 'F') {
        set_full(!full);
    } else if ((ch == ' ' || ch == 13) && !down(k, vk)) {
        tapped |= IN_USE | 32;
    } else if (ch >= 28 && ch <= 31 && !down(k, vk)) {
        tapped |= ch == 28 ? IN_L : ch == 29 ? IN_R : ch == 30 ? IN_GO : IN_BACK;
    }
    app_dirty = true;
}
static void press(int x, int y, int clicks, int mods)
{
    (void)clicks, (void)mods;
    if (together >= 0)
        return;
    x /= Z, y /= Z;
    if (G2.screen == S_TITLE && x > 118 && x < 266 && y >= 124 && y < 124 + 17 * MODES)
        G2.pick = (y - 124) / 17, tapped |= 32;
    else if (G2.screen == S_WHERE && y >= 40 && y < 180 && x >= 12 && x < 380 && (x - 12) / 92 + (y - 40) / 70 * 4 != G2.pick)
        G2.pick = (x - 12) / 92 + (y - 40) / 70 * 4, play_sound(SO_PICK);
    else if (G2.screen == S_WHO && G2.players == 1 && y < 174 && x < 110)
        tapped |= x < 60 ? IN_L : 0;
    else if (G2.screen == S_WHO && G2.players == 1 && y < 174 && x < 214)
        tapped |= x > 160 ? IN_R : 0;
    else if (G2.screen != S_RACE)
        tapped |= 32;
}

static void menus(void)
{
    MenuHandle g = GetMenuHandle(M_GAME), o = GetMenuHandle(M_OPTIONS);
    if (G2.screen == S_RACE && G2.mode != M_CUP) EnableItem(g, I_AGAIN);
    else DisableItem(g, I_AGAIN);
    if (G2.screen == S_RACE) EnableItem(g, I_PAUSE);
    else DisableItem(g, I_PAUSE);
    CheckItem(g, I_PAUSE, G2.paused);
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
    if (together >= 0 && menu == M_GAME && (item == I_TITLE || item == I_AGAIN || item == I_PAUSE || item == I_FORGET)) {
        if (item == I_TITLE || item == I_PAUSE)
            ss_more |= item == I_PAUSE ? SS_PAUSE : SS_ESCAPE;
        return;
    }
    if (menu == M_GAME && ready) {
        switch (item) {
        case I_TITLE: to_title(); break;
        case I_AGAIN: line_up(), begin(); break;
        case I_PAUSE: G2.paused = !G2.paused, quiet(); break;
        case I_HOW:
            tell("Up goes, Down stops and backs up, Left and Right steer. Drive into a parcel, then Space uses what was in it. "
                 "Two players: WASD and Q on the left, the arrows and Return on the right. P waits, F fills the screen.");
            break;
        case I_FORGET:
            memset(prefs.lap, 0, sizeof prefs.lap), memset(prefs.race, 0, sizeof prefs.race), memset(prefs.cup, 0, sizeof prefs.cup);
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
        tapped |= G2.screen == S_RACE || together >= 0 ? 0 : 32;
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
    for (int p = 0; p < 2; p++)
        if (motor[p])
            SndDisposeChannel(motor[p], true);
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
    app_mute = prefs.no_sound;
    prizes();
    G2.seed = TickCount() * 2654435u + 7;
    uint32_t n = 0;
    const uint8_t *a = resource(FOUR_CC('N', 'f', 'S', 'a'), &n);
    ready = a && art_open(a, n);
    if (ready && ss_begin())
        two_begin();
    else if (ready)
        to_title();
}

int main(void)
{
    static struct app a = { .name = "Skirting Board Grand Prix", .creator = FOUR_CC('N', 'f', 'S', 'B'), .w = W, .h = H, .own_full = true, .fill = set_full, .period = 1, .background = true, .start = start,
                            .tick = tick, .draw = draw, .press = press, .key = key, .menus = menus, .command = command, .close = closing, .event = event };
    return app_run(&a);
}
