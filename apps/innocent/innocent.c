/*
 * It Was Like That - three in the morning, a shelf, and Edwin (original
 * code, design, pictures, music and sounds; docs/INNOCENT.md). play.h is
 * what happens, draw.h how it looks, game.h from the title to four o'clock;
 * this is the window, the keys and the noise.
 */
#define THIS_GAME TG_INNOCENT
#include "apps/common/app.h"
#include "apps/innocent/game.h"
#include "src/media/inflate.c"

#define NAME "It Was Like That"
#define MAGIC 0x49774c31u
enum { WW = 960, WH = 728 };
enum { M_GAME = 129, M_EDIT, M_OPTIONS };
enum { I_TITLE = 1, I_AGAIN, I_PAUSE = 4, I_HOW, I_FORGET, I_QUIT = 8 };
enum { O_FULL = 1, O_MUSIC = 3, O_SOUND };
static bool full, started;

static void prizes(void)               /* the trophies, by what has been done so far */
{
    int all = 0;
    for (int i = 0; i < ROOMS_; i++) {
        trophy_if(K.best[i] >= 5000, 0);
        trophy_if(K.done[i] == (1 << NTASK) - 1, 1);
        all += K.done[i] == (1 << NTASK) - 1;
    }
    trophy_if(all == ROOMS_, 2), trophy_if(K.broken >= 100, 3), trophy_if(K.broken >= 1000, 4);
}
static void keep(void) { prizes(), K.magic = MAGIC, K.no_sound = app_mute, app_save(NAME, &K, sizeof K); }

/* ---- the rooms, packed ---- */
static bool unpack(int id, uint8_t *to, uint32_t room, uint32_t *n)
{
    Handle h = GetResource(FOUR_CC('I', 'w', 'R', 'm'), (int16_t)id);
    if (!h) return false;
    HLock(h);
    uint32_t len = (uint32_t)GetHandleSize(h);
    const uint8_t *p = Gn(rd32(h), len);
    *n = len > 4 ? f32(p) : 0;
    bool ok = *n && *n <= room && inflate_zlib(p + 4, len - 4, to, *n) == (int64_t)*n;
    HUnlock(h), ReleaseResource(h);
    return ok;
}
enum { ROOM_BYTES = RW * RH * (4 + LAMPS) + 4096, UP_BYTES = RW * UP_H * (4 + LAMPS) + 4096 };
static uint8_t *room_mem, *up_mem;
static bool room_get(int room)
{
    static int have = -1;
    uint32_t n;
    if (room == have) return true;
    have = -1;
    if (!unpack(129 + room, room_mem, ROOM_BYTES, &n) || !room_open(room_mem, n, &sh_.room, &Q.place) || sh_.room.h != RH) return false;
    have = room;
    return true;
}
static uint8_t *room_for(uint32_t n) { Ptr p = NewPtr((int32_t)n); return p ? Gn(p, n) : 0; }
static bool load_all(void)
{
    Handle h = GetResource(FOUR_CC('I', 'w', 'P', 'c'), 128);
    if (!h || GetHandleSize(h) < 1000) return false;
    HLock(h), art = Gn(rd32(h), (uint32_t)GetHandleSize(h));
    if (f32(art) != P_COUNT) return false;
    uint32_t n;
    uint8_t *a = room_for(FW * FH * 4), *b = room_for(FW * (UP_H + RH) * 4), *c = room_for(FW * (UP_H + RH) * 4);
    room_mem = room_for(ROOM_BYTES), up_mem = room_for(UP_BYTES);
    if (!a || !b || !c || !room_mem || !up_mem) return false;
    fb = (void *)a, lit = (void *)b, lux = (void *)c;
    return unpack(128, up_mem, UP_BYTES, &n) && room_open(up_mem, n, &sh_.up, 0) && sh_.up.h == UP_H;
}

/* ---- the band: one channel that goes round and round ---- */
static SndChannelPtr player;
static int playing, loud;
static void band_do(int cmd, uint32_t p2)
{
    SndCommand c = { (uint16_t)cmd, 0, (int32_t)p2 };
    if (player) SndDoImmediate(player, &c);
}
static void band_loud(void) { band_do(volumeCmd, (uint32_t)loud << 16 | (uint32_t)loud); }
static int tune_wanted(void)
{
    if (K.no_music) return 0;
    if (Q.screen == S_TALLY) return 5;
    if (Q.screen != S_PLAY) return 1;
    return Q.g.zoom ? 4 : Q.g.h >= H_WAKES && Q.g.h <= H_LEAVES ? 3 : 2;
}
static void band_tick(void)
{
    static Handle tune[6];
    int want = FrontWindow() != (full ? app_fullwin : app_win) ? 0 : tune_wanted(), to = Q.paused ? 30 : Q.screen == S_PLAY ? 80 : 104;
    if (playing != want && loud) {
        loud = MAX(loud - 8, 0), band_loud();
    } else if (playing != want) {
        band_do(quietCmd, 0), playing = 0;
        if (!want) return;
        if (!tune[want] && (tune[want] = GetResource(FOUR_CC('N', 'f', 'T', 'm'), (int16_t)(128 + want))) != 0) HLock(tune[want]);
        if (!tune[want] || (!player && SndNewChannel(&player, sampledSynth, 0, 0) != noErr)) { K.no_music = 1; return; }
        playing = want;
        band_loud(), band_do(soundCmd, rd32(tune[want])), band_do(freqCmd, 60);
    } else if (playing && loud != to) {
        loud += loud < to ? MIN(4, to - loud) : -MIN(4, loud - to), band_loud();
    }
}
/* what is heard of a step: not twice the same */
static void hear(void)
{
    uint32_t did = 0;
    for (int i = 0; i < Q.g.nev; i++) {
        int e = Q.g.ev[i];
        if (e <= 0 || e >= EV_COUNT || did >> e & 1) continue;
        did |= 1u << e;
        app_sound(200 + e);
    }
    Q.g.nev = 0;
}

/* ---- the window, whole or not ---- */
static void show(int w, int h, int zoom)        /* so many dots of the house, each zoom wide, into the canvas in use */
{
    static int eye = -1;
    int most = FW - w, want = MIN(MAX((Q.g.x >> 8) + Q.g.dir * 30 - w / 2, 0), MAX(most, 0));
    if (most <= 0) eye = 0;
    else if (eye < 0 || eye > most || Q.t < 2) eye = want;
    else eye += (want - eye) / 12 + (want > eye) - (want < eye);
    int spare = h - (UNDER_Y - UP_Y), end = h >= FH ? FH : MIN(FH, UNDER_Y + MAX(spare, 0)), top = MAX(end - h, 0), black = MAX(h - FH, 0) / 2;
    bottom = end, game_draw(eye, eye + MIN(w, FW), top);
    for (int y = 0; y < h; y++) {
        uint32_t *to = cv_px + y * zoom * cv->w;
        int from = top + y - black;
        if (y * zoom >= cv->h) break;
        if (from < 0 || from >= FH) {
            memset(to, 0, (size_t)cv->w * 4);
        } else if (zoom == 1) {
            for (int x = 0; x < w; x++) to[x] = __builtin_bswap32(fb[from][eye + x]);
        } else {
            for (int x = 0; x < w; x++) to[x * 2] = to[x * 2 + 1] = __builtin_bswap32(fb[from][eye + x]);
        }
        if (zoom == 2 && y * 2 + 1 < cv->h) memcpy(to + cv->w, to, (size_t)cv->w * 4);
    }
}
static void picture(void)
{
    if (full) cv_use(&app_full), show(app_full.w, app_full.h, 1);
    else if (started) cv_use(&app_canvas), show(cv->w / 2, cv->h / 2, 2);
}
static void set_full(bool on)
{
    if (on == full) return;
    if (on) {
        app_full_max = FW;
        if (!app_go_full()) { SysBeep(10); return; }
        if (app_full.w > FW || app_full.h < 1) { app_end_full(), SysBeep(10); return; }
    } else {
        app_end_full();
    }
    full = on, app_dirty = true;
}
static bool down(const KeyMap k, int code) { return ((const uint8_t *)k)[code >> 3] >> (code & 7) & 1; }
static int tapped, pressed;                     /* keys that came and went between two looks */
static int read_keys(const KeyMap k)
{
    if (down(k, 0x37)) return 0;                /* Command: that is a menu's */
    return (down(k, 0x7b) || down(k, 0x00)) * IN_LEFT | (down(k, 0x7c) || down(k, 0x02)) * IN_RIGHT | (down(k, 0x31) || down(k, 0x7e) || down(k, 0x0d)) * IN_JUMP | (down(k, 0x07) || down(k, 0x24) || down(k, 0x4c)) * IN_PAW |
           (down(k, 0x7d) || down(k, 0x01)) * IN_DOWN | (down(k, 0x2e) || down(k, 0x0c)) * IN_MEOW | down(k, 0x06) * IN_ZOOM | down(k, 0x08) * IN_HAIR;
}
static void tick(void)
{
    static uint32_t last;
    uint32_t now = TickCount();
    int n = (int)MIN(now - last, 4u), was = Q.screen;
    last = now;
    if (!started) return;
    static bool opened;                         /* the whole screen, once its window is there to be in front of */
    if (!opened && FrontWindow() == app_win) opened = true, set_full(true);
    band_tick();
    if (FrontWindow() != (full ? app_fullwin : app_win)) {
        if (Q.screen == S_PLAY && !Q.paused) Q.paused = true, app_dirty = true;
        return;
    }
    if (!n) return;
    KeyMap k;
    GetKeys(k);
    int in = read_keys(k);
    for (int i = 0; i < n; i++) game_step(in | tapped, pressed, now), pressed = tapped = 0, hear();
    if (was != Q.screen) {
        keep();
        if (Q.screen == S_TALLY && Q.g.score > 0) best_score(Q.g.score);
    }
    if (full) picture(), app_show_full();
    else app_dirty = true;
}
static void key(int ch, int vk, int mods)
{
    (void)mods;
    KeyMap k;
    GetKeys(k);
    bool gone = !down(k, vk);                   /* a tap too quick to be seen held */
    if (ch >= 'A' && ch <= 'Z') ch += 32;
    if (ch == 27) { if (Q.screen == S_TITLE && full) set_full(false); else pressed |= MK_NO; }
    if (ch == ' ' || ch == 13 || ch == 3) pressed |= Q.screen == S_PLAY && !Q.paused ? 0 : MK_YES;
    if (ch == 28 || ch == 'a') pressed |= MK_LEFT;
    if (ch == 29 || ch == 'd') pressed |= MK_RIGHT;
    if (ch == 'h' && Q.screen != S_PLAY) pressed |= MK_HOW;
    if (ch == 'p') pressed |= MK_PAUSE;
    if (gone && Q.screen == S_PLAY && !Q.paused)
        tapped |= ch == ' ' || ch == 30 || ch == 'w' ? IN_JUMP : ch == 'x' || ch == 13 || ch == 3 ? IN_PAW : ch == 'm' || ch == 'q' ? IN_MEOW : ch == 'z' ? IN_ZOOM : ch == 'c' ? IN_HAIR : 0;
}
static void clicked(int x)                      /* x: how far across, of 256 */
{
    if (Q.screen == S_TITLE && (x < 92 || x > 164)) pressed |= x < 92 ? MK_LEFT : MK_RIGHT;
    else if (Q.screen != S_PLAY || Q.paused) pressed |= MK_YES;
}
static void press(int x, int y, int clicks, int mods) { (void)y, (void)clicks, (void)mods; clicked(x * 256 / WW); }

static void menus(void)
{
    MenuHandle g = GetMenuHandle(M_GAME), o = GetMenuHandle(M_OPTIONS);
    if (Q.screen == S_PLAY) EnableItem(g, I_AGAIN), EnableItem(g, I_PAUSE);
    else DisableItem(g, I_AGAIN), DisableItem(g, I_PAUSE);
    CheckItem(g, I_PAUSE, Q.paused), CheckItem(o, O_MUSIC, !K.no_music), CheckItem(o, O_SOUND, !app_mute);
}
static void command(int menu, int item)
{
    if (menu == M_GAME && item == I_QUIT) {
        app_quit = true;
    } else if (menu == M_GAME && started) {
        switch (item) {
        case I_TITLE: to_title(TickCount()); break;
        case I_AGAIN: if (Q.screen == S_PLAY) begin(TickCount()); break;
        case I_PAUSE: if (Q.screen == S_PLAY) Q.paused = !Q.paused; break;
        case I_HOW: if (Q.screen == S_PLAY) Q.paused = true; else to_title(TickCount()), Q.screen = S_HOW; break;
        case I_FORGET: { uint8_t m = K.no_music; memset(&K, 0, sizeof K); K.no_music = m, Q.room = 0, to_title(TickCount()); break; }
        }
        keep();
    } else if (menu == M_OPTIONS) {
        switch (item) {
        case O_FULL: set_full(!full); break;
        case O_MUSIC: K.no_music = !K.no_music; break;
        case O_SOUND: app_mute = !app_mute; break;
        }
        keep();
    }
    app_dirty = true;
}
static bool event(const EventRecord *e)         /* full screen has a window of its own */
{
    if (app_quit && full) set_full(false);
    if (!full) return false;
    if (e->what == updateEvt && (WindowPtr)e->message == app_fullwin) {
        BeginUpdate(app_fullwin);
        app_show_full();
        EndUpdate(app_fullwin);
        return true;
    }
    if (e->what == mouseDown) { Point p = e->where; Rect r; SetPort(app_fullwin), GetPortRect(&r), clicked(p.h * 256 / MAX(r.right - r.left, 1)); return true; }
    return false;
}
static bool closing(void)
{
    set_full(false);
    keep();
    if (player) SndDisposeChannel(player, true);
    return true;
}
static void start(void)
{
    if (app_load(NAME, &K, sizeof K) != (int32_t)sizeof K || K.magic != MAGIC || K.room >= ROOMS_) memset(&K, 0, sizeof K), K.magic = MAGIC;
    prizes();
    app_mute = K.no_sound, Q.room = K.room;
    started = load_all() && to_title(TickCount());
}

int main(void)
{
    static struct app a = { .name = NAME, .creator = FOUR_CC('N', 'f', 'I', 'w'), .w = WW, .h = WH, .own_full = true, .period = 1, .background = true, .start = start,
                            .tick = tick, .draw = picture, .press = press, .key = key, .menus = menus, .command = command, .close = closing, .event = event };
    return app_run(&a);
}
