/*
 * Route One, a Ninefold application (original code, pictures, sounds and
 * music; docs/ROUTEONE.md): football as it was in 1994. soccer.h plays it,
 * view.h draws it, game.h is the game round it; this is the window, the
 * wireless, the crowd and the hands.
 */
#define THIS_GAME TG_ROUTEONE
#include "apps/common/app.h"
#include "media/inflate.c"
#define MP3_NO_STRING
#define bits mp3_bits
#include "media/mp3.c"
#undef bits
#undef Q
#define AHEAD WL_AHEAD                  /* VECTOR's player */
#include "apps/vector/player.h"
#undef AHEAD
#include "apps/routeone/edition.h"
#include "apps/routeone/art.gen.h"
#include "apps/routeone/game.h"

enum { Z = 2, W = 426 * Z, H = 240 * Z };
enum { M_GAME = 129, M_EDIT = 130, M_OPTIONS = 131 };
enum { I_TITLE = 1, I_PAUSE, I_HOW = 4, I_FORGET, I_QUIT = 7 };
enum { O_FULL = 1, O_MUSIC = 3, O_SOUND, O_TALK };
#define NAME "Route One"

static bool full, ready;
static int tapped;

/* ---- the wireless, and the pair of buffers it plays into ---- */
static SndChannelPtr player;
static Ptr heads, buffer[2];
static int playing, wanted, loud;
static void chan_loud(SndChannelPtr c, int v)
{
    SndCommand q = { volumeCmd, 0, (int32_t)((uint32_t)v << 16 | (uint32_t)v) };
    if (c)
        SndDoImmediate(c, &q);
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
    static Handle tune[4];
    Handle *h = &tune[id & 3];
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
    chan_loud(player, loud);
    band_fill(0), band_fill(1);
    if (SndPlayDoubleBuffer(player, heads) == noErr)
        return true;
    band_stop();
    return false;
}
static bool here(void) { return FrontWindow() == (full ? app_fullwin : app_win); }
static void band_tick(void)
{
    int want = prefs.no_music || !here() ? 0 : wanted, to = 120;
    if (playing != want && loud && player) {
        loud = MAX(loud - 10, 0);
        chan_loud(player, loud);
    } else if (playing != want) {
        band_stop();
        if (want && !band_start(want))
            wanted = 0;
    } else if (playing) {
        if (loud != to) {
            loud += loud < to ? MIN(6, to - loud) : -MIN(6, loud - to);
            chan_loud(player, loud);
        }
        if (band.in - band.out < BLOCK + 1152)
            band_make();
    }
}
static void play_music(int id) { wanted = id; }
static void play_sound(int id) { if (GM.kind != G_DEMO || GM.screen != S_PLAY || id == SO_ROAR || id == SO_OOH || id == SO_WHISTLE) app_sound(id); }
static void rumble(int much, int time) { if (GM.kind != G_DEMO) NFRumble((int16_t)MIN(255, much), (int16_t)(much / 2), (int16_t)(time * 17)); }

/* ---- a voice, or a song: an MP3 read out into the memory it is being played from ---- */
static struct tape_ { SndChannelPtr c; Handle h; Ptr to; int n, room, left, vol; struct reel r; } mic, choir;
enum { HEADER = 64, MP3_RATE = 32000, MOST = 24 * MP3_RATE };
static void tape_stop(struct tape_ *p)
{
    if (p->c)
        SndDisposeChannel(p->c, true);
    if (p->h)
        HUnlock(p->h), ReleaseResource(p->h);
    if (p->to)
        DisposePtr(p->to);
    p->c = 0, p->h = 0, p->to = 0, p->left = 0;
}
static void tape_more(struct tape_ *p, int frames)      /* (much faster than it is heard) */
{
    while (p->to && frames-- > 0 && p->n < p->room && reel_more(&p->r)) {
        int many = MIN(p->r.n - p->r.k, p->room - p->n);
        uint8_t *to = Gn(p->to + HEADER + p->n * 2, (uint32_t)many * 2);
        for (int i = 0; i < many; i++) {
            int v = p->r.pcm[(p->r.k + i) * 2];
            to[i * 2] = (uint8_t)(v >> 8), to[i * 2 + 1] = (uint8_t)v;
        }
        p->n += many;
    }
}
static void tape_play(struct tape_ *p, int id, int sixtieths, int vol)
{
    tape_stop(p);
    p->room = MIN(MOST, sixtieths * MP3_RATE / 60), p->n = 0;
    p->h = GetResource(FOUR_CC('N', 'f', 'T', 'm'), (int16_t)id);
    p->to = NewPtrClear(HEADER + p->room * 2);
    if (!p->h || !p->to || SndNewChannel(&p->c, sampledSynth, 0, 0) != noErr) {
        tape_stop(p);
        return;
    }
    HLock(p->h);
    p->r.len = (int)GetHandleSize(p->h), p->r.data = Gn(rd32(p->h), (uint32_t)p->r.len);
    reel_back(&p->r);
    wr32(p->to + 4, 1), wr32(p->to + 8, (uint32_t)MP3_RATE << 16);              /* an extended header: one channel, sixteen bits */
    wr8(p->to + 20, 0xff), wr8(p->to + 21, 60), wr32(p->to + 22, (uint32_t)p->room), wr16(p->to + 48, 16);
    tape_more(p, 8);
    p->vol = vol, p->left = sixtieths + 30;
    chan_loud(p->c, vol);
    SndCommand go = { bufferCmd, 0, (int32_t)p->to };
    SndDoImmediate(p->c, &go);
}
static void tape_tick(struct tape_ *p, int vol, int steps)
{
    if (!p->c)
        return;
    tape_more(p, 6);
    if (p->vol != vol)
        p->vol += p->vol < vol ? MIN(6, vol - p->vol) : -MIN(6, p->vol - vol), chan_loud(p->c, p->vol);
    if ((p->left -= steps) <= 0)
        tape_stop(p);
}
static void speak(int v)
{
    if (v < 0 || prefs.no_sound || prefs.no_talk) tape_stop(&mic);
    else tape_play(&mic, 200 + v, v_len[v], 256);
}
static void sing(int t)
{
    if (t < 0 || prefs.no_sound) tape_stop(&choir);
    else tape_play(&choir, 300 + t, t_len[t], 0);
}
static int sing_loud(void) { return (40 + noise_ * 2 / 5) * (mic.c ? 2 : 4) / 4 / (GM.kind == G_DEMO ? 2 : 1); }

/* ---- thirty thousand people, round and round ---- */
static SndChannelPtr stands, was_[4];
static int under_[4];
static void crowd_tick(void)
{
    static int now = -1;
    static Handle h;
    bool on = here() && !prefs.no_sound && GM.screen == S_PLAY && !GM.paused;
    static int under = 256;                     /* everything else makes room while he talks, the roar too */
    int room = mic.c && on ? 154 : 256;
    under += under < room ? MIN(4, room - under) : -MIN(12, under - room);
    for (int i = 0; i < 4; i++)
        if (app_chan[i] && (under_[i] != under || app_chan[i] != was_[i]))
            chan_loud(app_chan[i], under_[i] = under), was_[i] = app_chan[i];
    int to = !on ? 0 : (22 + noise_ / 2) * (mic.c ? 7 : 16) / 16 / (GM.kind == G_DEMO ? 2 : 1);
    if (to && !stands) {
        if (!h && (h = GetResource(FOUR_CC('N', 'f', 'T', 'm'), 160)) != 0)
            HLock(h);
        if (!h || SndNewChannel(&stands, sampledSynth, 0, 0) != noErr) {
            stands = 0;
            return;
        }
        now = 0;
        chan_loud(stands, 0);
        SndCommand go = { soundCmd, 0, (int32_t)rd32(h) }, note = { freqCmd, 0, 60 };
        SndDoImmediate(stands, &go), SndDoImmediate(stands, &note);
    }
    if (!stands || now == to)
        return;
    now += now < to ? MIN(5, to - now) : -MIN(mic.c ? 8 : 3, now - to);
    chan_loud(stands, now);
}

/* ---- what is kept ---- */
static void keep(void) { app_save(NAME, &prefs, sizeof prefs); }
static void prize(int n) { trophy_won(n); }

/* ---- the small screen, on the large one: every dot the same size ---- */
static void small_for(int w, int h)
{
    int k = MAX(1, MIN(w / 320, h / 224));
    vw = MIN(SMALL_W, w / k), vh = MIN(SMALL_H, h / k);
}
static void show_on(uint32_t *to, int w, int h)
{
    int k = MAX(1, MIN(w / vw, h / vh)), x0 = (w - vw * k) / 2, y0 = (h - vh * k) / 2;
    for (int y = 0; y < vh; y++) {
        uint32_t *row = to + (size_t)((y0 + y * k) * w + x0), *p = row;
        for (int x = 0; x < vw; x++) {
            uint32_t c = __builtin_bswap32(scr[y][x]);
            for (int i = 0; i < k; i++)
                *p++ = c;
        }
        for (int i = 1; i < k; i++)
            memcpy(row + (size_t)(i * w), row, (size_t)(vw * k) * 4);
    }
}
static void draw(void)
{
    if (!ready) {
        cv_rect(0, 0, W, H, 0);
        return;
    }
    if (full)
        return;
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
        small_for(app_full.w, app_full.h);
    } else {
        app_end_full();
        vw = W / Z, vh = H / Z;
    }
    full = on;
    cam.set = false;
    follow(true);
}

/* ---- hands ---- */
static bool down(const KeyMap k, int code) { return ((const uint8_t *)k)[code >> 3] >> (code & 7) & 1; }
static void hands(int in[2])
{
    KeyMap k;
    bool two = GM.screen == S_PLAY && GM.kind == G_TWO;
    in[0] = in[1] = 0;
    GetKeys(k);
    if (down(k, 0x37))                          /* a menu's */
        return;
    in[0] = down(k, 0x7b) * IN_L | down(k, 0x7c) * IN_R | down(k, 0x7e) * IN_U | down(k, 0x7d) * IN_D;
    in[0] |= (down(k, 0x31) || down(k, 0x2b) || down(k, 0x24)) * IN_PASS | (down(k, 0x07) || down(k, 0x2f)) * IN_SHOOT | (down(k, 0x08) || down(k, 0x2c)) * IN_LOB | (down(k, 0x06) || down(k, 0x2e) || down(k, 0x38) || down(k, 0x3c)) * IN_SPRINT;
    in[1] = down(k, 0x00) * IN_L | down(k, 0x02) * IN_R | down(k, 0x0d) * IN_U | down(k, 0x01) * IN_D;
    if (two || GM.screen == S_LINEUP)
        in[1] |= down(k, 0x03) * IN_PASS | down(k, 0x05) * IN_SHOOT | down(k, 0x04) * IN_LOB | down(k, 0x0f) * IN_SPRINT;
    else
        in[0] |= in[1], in[1] = 0;              /* alone, either hand will do */
}
static void tick(void)
{
    static uint32_t last;
    static int late, easy, pace = 1;            /* as VECTOR has it: one step a picture, or steadily two */
    uint32_t now = TickCount();
    if (pace == 2 && now - last < 2)
        return;
    int n = (int)MIN(now - last, 4u), in[2];
    last = now;
    late = MAX(0, MIN(90, late + (n > pace ? 6 : -1)));
    if (pace == 1 && late >= 60) pace = 2, easy = late = 0;
    if (pace == 2 && easy >= 180) pace = 1, easy = late = 0;
    int64_t began = NFMicros();
    if (!ready)
        return;
    app_mute = prefs.no_sound;
    band_tick(), crowd_tick();
    bool on = here() && !GM.paused;             /* (a pause is only a hush: what is being said is said) */
    tape_tick(&mic, on && !prefs.no_sound && !prefs.no_talk ? 256 : 0, n), tape_tick(&choir, on && !prefs.no_sound ? sing_loud() : 0, n);
    if (!here()) {
        if (GM.screen == S_PLAY && GM.kind != G_DEMO && !GM.paused)
            GM.paused = 1, GM.pausepick = 0, app_dirty = true;
        return;
    }
    hands(in);
    for (int i = 0; i < n; i++)
        game_step(in[0] | (GM.screen == S_PLAY ? tapped & 255 : 0), in[1], tapped), tapped = 0;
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
    if (ch == 27 && GM.screen == S_TITLE && full) {
        set_full(false);
    } else if (ch == 'f' && !(GM.kind == G_TWO && (GM.screen == S_PLAY || GM.screen == S_LINEUP))) {
        set_full(!full);
    } else if (!down(k, vk) || ch == 27 || ch == 'p' || ch == 13) {     /* let go already: too quick for the keyboard to have seen */
        static uint32_t when;
        static int was;
        uint32_t now = TickCount();
        bool again = was == ch && now - when < 10 && down(k, vk);
        was = ch, when = now;
        if (!again)
            tapped |= ch == 27 ? IN_BACK : ch == 'p' ? IN_PAUSE : down(k, vk) ? 0 : ch == ' ' || ch == ',' || ch == 13 ? IN_PASS : ch == 'x' || ch == '.' ? IN_SHOOT : ch == 28 ? IN_L : ch == 29 ? IN_R : ch == 30 ? IN_U : ch == 31 ? IN_D : 0;
    }
    app_dirty = true;
}
static void press(int x, int y, int clicks, int mods)   /* the mouse: for the menus */
{
    (void)clicks, (void)mods;
    x /= Z, y /= Z;
    int i = (y - oy - 46) / (GM.screen == S_OPTIONS ? OPT_GAP : 24);
    if (GM.screen == S_MENU || GM.screen == S_OPTIONS) {
        if (y < oy + 46 || i > (GM.screen == S_OPTIONS ? OPTS - 1 : 5) || x < vw / 2 - 130 || x > vw / 2 + 130)
            return;
        GM.pick = i;
    } else if (GM.screen == S_TEAMS) {
        int a = (x - ox - 8) / 33, b = (y - oy - 36) / 33;
        if (x < ox + 8 || a > 4 || y < oy + 36 || b > 4)
            return;
        if (b * 5 + a != GM.pick) {
            if (!(GM.step && b * 5 + a == GM.home))
                GM.pick = b * 5 + a, play_sound(UI_MOVE);
            return;
        }
    } else if (GM.screen == S_PLAY && GM.kind != G_DEMO) {
        if (!GM.paused)
            return;
        i = (y - (vh / 2 - 62) - 24) / 21;
        if (y < vh / 2 - 38 || i > 3)
            return;
        GM.pausepick = i;
    }
    tapped |= IN_PASS;
}

static void menus(void)
{
    MenuHandle g = GetMenuHandle(M_GAME), o = GetMenuHandle(M_OPTIONS);
    if (GM.screen == S_PLAY && GM.kind != G_DEMO) EnableItem(g, I_PAUSE);
    else DisableItem(g, I_PAUSE);
    CheckItem(g, I_PAUSE, GM.paused);
    CheckItem(o, O_MUSIC, !prefs.no_music), CheckItem(o, O_SOUND, !prefs.no_sound), CheckItem(o, O_TALK, !prefs.no_talk);
}
static void command(int menu, int item)
{
    if (menu == M_GAME && item == I_QUIT) {
        app_quit = true;
    } else if (menu == M_GAME && ready) {
        switch (item) {
        case I_TITLE: to_title(); break;
        case I_PAUSE: GM.paused = !GM.paused, GM.pausepick = 0; break;
        case I_HOW: to_title(), GM.screen = S_HOW, GM.how_page = 0, play_music(MUSIC_MENU); break;
        case I_FORGET: {
            bool m = prefs.no_music, s = prefs.no_sound, t = prefs.no_talk;
            prefs_new();
            prefs.no_music = m, prefs.no_sound = s, prefs.no_talk = t;
            keep(), to_title();
            break;
        }
        }
    } else if (menu == M_OPTIONS) {
        switch (item) {
        case O_FULL: set_full(!full); break;
        case O_MUSIC: prefs.no_music = !prefs.no_music; break;
        case O_SOUND: prefs.no_sound = !prefs.no_sound; break;
        case O_TALK: prefs.no_talk = !prefs.no_talk; break;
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
        tapped |= GM.screen == S_PLAY && GM.kind != G_DEMO ? 0 : IN_PASS;
        return true;
    }
    return false;
}
static bool closing(void)
{
    set_full(false);
    keep();
    band_stop(), tape_stop(&mic), tape_stop(&choir);
    if (stands)
        SndDisposeChannel(stands, true);
    stands = 0;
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
    static uint8_t men[768 << 10], ground[3 << 20], pics[512 << 10];
    if (app_load(NAME, &prefs, sizeof prefs) != (int32_t)sizeof prefs)
        memset(&prefs, 0, sizeof prefs);
    dice = (uint32_t)NFClockNow() * 2654435761u + TickCount();
    ready = unpack(128, men, sizeof men) && unpack(129, ground, sizeof ground) && unpack(130, pics, sizeof pics);
    if (ready)
        game_open(men, ground, pics);
}

int main(void)
{
    static struct app a = { .name = NAME, .creator = FOUR_CC('N', 'f', 'R', 'o'), .w = W, .h = H, .own_full = true, .fill = set_full, .period = 1, .background = true, .start = start,
                            .tick = tick, .draw = draw, .press = press, .key = key, .menus = menus, .command = command, .close = closing, .event = event };
    return app_run(&a);
}
