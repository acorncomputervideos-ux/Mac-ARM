/*
 * Bedpan Alley, a Ninefold application (original code, pictures, sounds and
 * music; docs/BEDPAN.md): a hospital, and everything that is the matter with
 * it. world.h, tables.h and sim.h are the hospital, robot.h somebody who can
 * run one, view.h what it looks like, words.h what is said and game.h the
 * buttons; this is the window, the music and the hands.
 */
#define THIS_GAME TG_BEDPAN
#include "apps/common/app.h"
#include "media/inflate.c"
#define MP3_NO_STRING
#define bits mp3_bits
#include "media/mp3.c"
#undef bits
#include "apps/vector/player.h"
#include "apps/bedpan/edition.h"
static int cv_wave(int a) { return cv_sin(a) * 9 / 4096; }
#define SPRINT(b, ...) ksnprintf(b, sizeof b, __VA_ARGS__)
#define SPRINT_N(b, n, ...) ksnprintf(b, (size_t)(n), __VA_ARGS__)
#define G GAME_                             /* the Toolbox has a G of its own */
#include "apps/bedpan/world.h"
#include "apps/bedpan/sim.h"
#include "apps/bedpan/robot.h"
#include "apps/bedpan/view.h"
#include "apps/bedpan/words.h"
#include "apps/bedpan/game.h"
#define GM GAME_
#undef G

enum { WIN_W = VW * 3 / 2, WIN_H = VH * 3 / 2 };
enum { M_GAME = 129, M_EDIT = 130, M_OPTIONS = 131 };
enum { I_TITLE = 1, I_FORGET = 3, I_QUIT = 5 };
enum { O_FULL = 1, O_MUSIC = 3, O_SOUND, O_WALLS = 6 };
#define NAME "Bedpan Alley"

static bool full, ready, fresh, held;

/* ---- the band, and the pair of buffers it plays into ---- */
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
    static Handle tune[4];
    Handle *h = &tune[id & 3];
    if (!*h && (*h = GetResource(FOUR_CC('B', 'p', 'T', 'm'), (int16_t)(127 + id))) != 0)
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
    int want = prefs.no_music || !here() ? 0 : wanted, to = wanted == 1 ? 150 : 100;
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
static void play_sound(int id)
{
    app_sound(199 + id);
    if (id == SO_BANG)
        NFRumble(200, 140, 260);
}
static void want_full(void);

/* ---- what is kept ---- */
static void keep(void)
{
    int all = 0, places = 0;
    for (int i = 0; i < PLACES; i++)
        all += prefs.stars[i], places += prefs.stars[i] > 0;
    if (GM.screen == S_PLAY && !W.demo) {
        trophy_if(W.cured > 0, 0), trophy_if(W.liked >= 900, 3), trophy_if(W.cash >= 50000, 4);
        best_score((int)W.cured);
    }
    trophy_if(places >= 1, 1), trophy_if(places >= 4, 2), trophy_if(places >= PLACES, 5), trophy_if(all >= PLACES * 3, 6);
    app_save(NAME, &prefs, sizeof prefs);
}

/* ---- 640 by 360 on whatever there is: each point of the screen is the one
 * it lies in, and only those that fall on an edge are shared ---- */
static uint8_t was_[VH][VW];
static uint32_t lines_[2][1920];
static uint32_t share(uint32_t a, uint32_t b, int k)     /* k of 16 parts are b's */
{
    uint32_t rb = ((a & 0xff00ff) * (uint32_t)(16 - k) + (b & 0xff00ff) * (uint32_t)k) >> 4 & 0xff00ff;
    uint32_t ga = ((a >> 8 & 0xff00ff) * (uint32_t)(16 - k) + (b >> 8 & 0xff00ff) * (uint32_t)k) << 4 & 0xff00ff00;
    return rb | ga;
}
static void edge(int i, int from, int to, int *at, int *k)      /* where point i of `to` falls, and its share in the next one */
{
    int a = i * from, b = a + from, n = a / to;
    *at = n, *k = b > (n + 1) * to ? (b - (n + 1) * to) * 16 / from : 0;
}
static void fit(int w, int h, int *fw, int *fh, int *x0, int *y0)
{
    *fw = MIN(MIN(w, h * VW / VH), 1920), *fh = *fw * VH / VW;
    *x0 = (w - *fw) / 2, *y0 = (h - *fh) / 2;
}
static bool show_on(uint32_t *to, int w, int h, bool all)       /* only the rows that have changed */
{
    static int16_t at[1920];
    static uint8_t k[1920];
    static uint32_t ink[256];
    static int ready_w, nrow[2];
    int fw, fh, x0, y0;
    bool any = false, new_[VH + 1];
    fit(w, h, &fw, &fh, &x0, &y0);
    if (ready_w != fw) {
        ready_w = fw;
        for (int i = 0; i < K_COUNT; i++)
            ink[i] = __builtin_bswap32(pal_rgb[i] & 0xffffff);
        for (int x = 0; x < fw; x++) {
            int n, q;
            edge(x, VW, fw, &n, &q);
            at[x] = (int16_t)n, k[x] = (uint8_t)(n + 1 < VW ? q : 0);
        }
    }
    for (int y = 0; y < VH; y++) {
        new_[y] = all || memcmp(scr + y * VW, was_[y], VW) != 0;
        if (new_[y])
            memcpy(was_[y], scr + y * VW, VW), any = true;
    }
    new_[VH] = false;
    if (!any)
        return false;
    nrow[0] = nrow[1] = -1;
    for (int y = 0; y < fh; y++) {
        int n, q;
        edge(y, VH, fh, &n, &q);
        q = n + 1 < VH ? q : 0;
        if (!new_[n] && !(q && new_[n + 1]))
            continue;
        for (int r = n; r <= n + (q > 0); r++)
            if (nrow[r & 1] != r) {
                uint32_t *l = lines_[r & 1];
                const uint8_t *p = scr + r * VW;
                for (int x = 0; x < fw; x++) {
                    uint8_t c = p[at[x]], d = k[x] ? p[at[x] + 1] : c;
                    l[x] = c == d ? ink[c] : share(ink[c], ink[d], k[x]);
                }
                nrow[r & 1] = r;
            }
        uint32_t *row = to + (size_t)((y0 + y) * w + x0);
        if (!q)
            memcpy(row, lines_[n & 1], (size_t)fw * 4);
        else
            for (int x = 0; x < fw; x++)
                row[x] = share(lines_[n & 1][x], lines_[(n + 1) & 1][x], q);
    }
    return true;
}
static bool ready_once;
static void draw(void)
{
    if (!ready) {
        cv_rect(0, 0, WIN_W, WIN_H, 0);
        return;
    }
    if (!ready_once)
        game_draw(), ready_once = true;
    show_on(cv_px, WIN_W, WIN_H, true);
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
        ShowCursor();                           /* it is a game to point at */
        cv_rect(0, 0, app_full.w, app_full.h, 0);
    } else {
        HideCursor();
        app_end_full();
    }
    full = on, fresh = true;
}
static bool turn_full;
static void want_full(void) { turn_full = true; }       /* when nothing is being drawn or pressed */

/* ---- hands ---- */
static void on_full(Point p, int *x, int *y)    /* from the screen's own points */
{
    Rect r;
    int fw, fh, x0, y0;
    SetPort(app_fullwin);
    GetPortRect(&r);
    fit(app_full.w, app_full.h, &fw, &fh, &x0, &y0);
    *x = (p.h * app_full.w / MAX(1, r.right - r.left) - x0) * VW / fw;
    *y = (p.v * app_full.h / MAX(1, r.bottom - r.top) - y0) * VH / fh;
}
static void where(int *x, int *y)
{
    Point p;
    if (full) {
        SetPort(app_fullwin);
        (GetMouse)(&p);
        on_full(p, x, y);
    } else {
        GetMouse(&p);
        *x = p.h * VW / WIN_W, *y = p.v * VH / WIN_H;
    }
    *x = lim(*x, 0, VW - 1), *y = lim(*y, 0, VH - 1);
}
static void hit(int x, int y, int mods)
{
    if (mods & 0x1000)                          /* the other button */
        ptr_right();
    else
        ptr_down(x, y), held = true;
}
static bool down(const uint8_t *k, int vk) { return k[vk >> 3] >> (vk & 7) & 1; }
static void tick(void)
{
    static uint32_t last;
    static int seen_x = -1, seen_y = -1;
    uint32_t now = TickCount();
    int n = (int)MIN(now - last, 5u), x, y;
    last = now;
    if (!ready)
        return;
    app_mute = prefs.no_sound;
    band_tick();
    if (!here())
        return;
    where(&x, &y);
    if (x != seen_x || y != seen_y)
        seen_x = x, seen_y = y, ptr_move(x, y);
    if (held && !Button())
        held = false, ptr_up(x, y);
    KeyMap k;
    GetKeys(k);
    const uint8_t *m = (const uint8_t *)k;
    int look = 0;
    if (!down(m, 0x37))
        look = (down(m, 0x7e) ? IN_U : 0) | (down(m, 0x7d) ? IN_D : 0) | (down(m, 0x7b) ? IN_L : 0) | (down(m, 0x7c) ? IN_R : 0);
    for (int i = 0; i < n; i++)
        game_step(look);
    if (turn_full)
        turn_full = false, set_full(!full);
    game_draw();
    if (full) {
        cv_use(&app_full);
        if (fresh)
            cv_rect(0, 0, app_full.w, app_full.h, 0);
        if (show_on(cv_px, app_full.w, app_full.h, fresh))
            app_show_full();
    } else if (fresh || memcmp(scr, was_, sizeof was_)) {
        app_dirty = true;
    }
    fresh = false;
}
static void key(int ch, int vk, int mods)
{
    (void)vk, (void)mods;
    if (!ready)
        return;
    if (ch >= 'A' && ch <= 'Z')
        ch += 32;
    if (ch == 27 && GM.screen == S_TITLE && full)
        set_full(false);
    else if (ch == 'f')
        turn_full = true;
    else
        key_down(ch == 3 ? 13 : ch == 8 ? 27 : ch);
}
static void press(int x, int y, int clicks, int mods)
{
    (void)clicks;
    if (ready)
        hit(x * VW / WIN_W, y * VH / WIN_H, mods);
}

static void menus(void)
{
    MenuHandle o = GetMenuHandle(M_OPTIONS);
    CheckItem(o, O_MUSIC, !prefs.no_music), CheckItem(o, O_SOUND, !prefs.no_sound), CheckItem(o, O_WALLS, walls_low);
}
static void command(int menu, int item)
{
    if (menu == M_GAME && item == I_QUIT) {
        app_quit = true;
    } else if (menu == M_GAME && ready) {
        if (item == I_TITLE) {
            if (GM.screen != S_TITLE)
                to_title();
        } else if (item == I_FORGET) {
            bool m = prefs.no_music, s = prefs.no_sound;
            GM.screen = S_TITLE;
            memset(&prefs, 0, sizeof prefs);
            prefs.magic = BED_MAGIC, prefs.no_music = m, prefs.no_sound = s;
            keep(), to_title();
        }
    } else if (menu == M_OPTIONS) {
        switch (item) {
        case O_FULL: turn_full = true; break;
        case O_MUSIC: prefs.no_music = !prefs.no_music; break;
        case O_SOUND: prefs.no_sound = !prefs.no_sound; break;
        case O_WALLS: walls_low = !walls_low; break;
        }
    }
    fresh = true;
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
    if (e->what == mouseDown && ready) {
        int x, y;
        Point p = e->where;
        SetPort(app_fullwin);
        GlobalToLocal(&p);
        on_full(p, &x, &y);
        hit(lim(x, 0, VW - 1), lim(y, 0, VH - 1), e->modifiers);
        return true;
    }
    return false;
}
static bool closing(void)
{
    set_full(false);
    if (ready && GM.screen == S_PLAY && W.won != 2)
        W.sum = world_sum(), prefs.saved = 1, memcpy(&prefs.kept, &W, sizeof W);
    if (ready)
        keep();
    band_stop();
    return true;
}
static void start(void)
{
    if (app_load(NAME, &prefs, sizeof prefs) != (int32_t)sizeof prefs || prefs.magic != BED_MAGIC)
        memset(&prefs, 0, sizeof prefs), prefs.magic = BED_MAGIC;
    static uint8_t pics[P_BYTES];
    Handle h = GetResource(FOUR_CC('B', 'p', 'P', 'i'), 128);
    if (h) {
        HLock(h);
        uint32_t n = (uint32_t)GetHandleSize(h);
        ready = inflate_zlib(Gn(rd32(h), n), n, pics, sizeof pics) > 0;
        HUnlock(h), ReleaseResource(h);
    }
    if (ready)
        game_begin(pics);
}

int main(void)
{
    static struct app a = { .name = NAME, .creator = FOUR_CC('N', 'f', 'B', 'p'), .w = WIN_W, .h = WIN_H, .own_full = true, .fill = set_full, .period = 1, .background = true, .start = start,
                            .tick = tick, .draw = draw, .press = press, .key = key, .menus = menus, .command = command, .close = closing, .event = event };
    return app_run(&a);
}
