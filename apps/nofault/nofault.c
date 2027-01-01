/*
 * No Fault Found, a Ninefold application (original code, pictures, sounds and
 * music; docs/NOFAULT.md): a computer repair shop, four weeks of March 1985,
 * and a cat. words.h is what everybody says, game.h is the shop, screens.h
 * is what you see; this is the window, the music and the hands.
 */
#define THIS_GAME TG_NOFAULT
#include "apps/common/app.h"
#include "media/inflate.c"
#define MP3_NO_STRING
#define bits mp3_bits
#include "media/mp3.c"
#undef bits
#include "apps/vector/player.h"
#include "apps/nofault/edition.h"
static int cv_wave(int a) { return cv_sin(a) * 9 / 4096; }
#define SPRINT(b, ...) ksnprintf(b, sizeof b, __VA_ARGS__)
#define SPRINT_N(b, n, ...) ksnprintf(b, n, __VA_ARGS__)
#include "apps/nofault/words.h"
#include "apps/nofault/art.gen.h"
#include "apps/nofault/game.h"
#include "apps/nofault/screens.h"

enum { W = SW * 3 / 2, H = SH * 3 / 2 };
enum { M_GAME = 129, M_EDIT = 130, M_OPTIONS = 131 };
enum { I_TITLE = 1, I_FORGET = 3, I_QUIT = 5 };
enum { O_FULL = 1, O_MUSIC = 3, O_SOUND };
#define NAME "No Fault Found"

static bool full, ready, fresh;
static int tapped, tapkey;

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
    int want = prefs.no_music || !here() ? 0 : wanted, to = G1.screen == S_TUBE ? 70 : 110;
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
    if (G1.demo)
        return;
    app_sound(199 + id);
    if (id == SO_ZAP || id == SO_BANG)
        NFRumble(220, 160, 300);
}

/* ---- what is kept ---- */
static void keep(void)
{
    if (Y.magic == NF_MAGIC) {
        trophy_if(Y.all.mended, 0), trophy_if(Y.all.honest >= 10, 1), trophy_if(Y.day >= 5, 2), trophy_if(Y.all.lunches, 3);
        trophy_if(Y.all.zaps >= 3, 4), trophy_if(Y.rep >= 100, 5);
    }
    trophy_if(prefs.ends >> END_GOOD & 1, 6);
    if (prefs.best > 0)
        best_score(prefs.best);
    app_save(NAME, &prefs, sizeof prefs);
}

/* ---- sixteen colours and 640 by 400, on whatever there is: each point of
 * the screen is the one it lies in, and only those on an edge are shared ---- */
static uint8_t was_[SH][SW];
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
static uint32_t pairs[16][16][17];
static void fit(int w, int h, int *fw, int *fh, int *x0, int *y0)
{
    *fw = MIN(MIN(w, h * SW / SH), 1920), *fh = *fw * SH / SW;
    *x0 = (w - *fw) / 2, *y0 = (h - *fh) / 2;
}
static bool show_on(uint32_t *to, int w, int h, bool all)       /* only the rows that have changed */
{
    static int16_t at[1920];
    static uint8_t k[1920];
    static int ready_w, nrow[2];
    int fw, fh, x0, y0;
    bool any = false, new_[SH + 1];
    fit(w, h, &fw, &fh, &x0, &y0);
    if (!pairs[15][15][0])
        for (int a = 0; a < 16; a++)
            for (int b = 0; b < 16; b++)
                for (int q = 0; q < 17; q++)
                    pairs[a][b][q] = __builtin_bswap32(share(ega[a] & 0xffffff, ega[b] & 0xffffff, q));
    if (ready_w != fw) {
        ready_w = fw;
        for (int x = 0; x < fw; x++) {
            int n, q;
            edge(x, SW, fw, &n, &q);
            at[x] = (int16_t)n, k[x] = (uint8_t)(n + 1 < SW ? q : 0);
        }
    }
    for (int y = 0; y < SH; y++) {
        new_[y] = all || memcmp(scr[y], was_[y], SW) != 0;
        if (new_[y])
            memcpy(was_[y], scr[y], SW), any = true;
    }
    new_[SH] = false;
    if (!any)
        return false;
    nrow[0] = nrow[1] = -1;
    for (int y = 0; y < fh; y++) {
        int n, q;
        edge(y, SH, fh, &n, &q);
        q = n + 1 < SH ? q : 0;
        if (!new_[n] && !(q && new_[n + 1]))
            continue;
        for (int r = n; r <= n + (q > 0); r++)
            if (nrow[r & 1] != r) {
                uint32_t *l = lines_[r & 1];
                const uint8_t *p = scr[r];
                for (int x = 0; x < fw; x++) {
                    int c = p[at[x]] & 15;
                    l[x] = pairs[c][k[x] ? p[at[x] + 1] & 15 : c][k[x]];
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
        cv_rect(0, 0, W, H, 0);
        return;
    }
    if (!ready_once)
        game_draw(), ready_once = true;
    show_on(cv_px, W, H, true);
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

/* ---- hands ---- */
static void on_full(Point p, int *x, int *y)    /* from the screen's own points */
{
    Rect r;
    int fw, fh, x0, y0;
    SetPort(app_fullwin);
    GetPortRect(&r);
    fit(app_full.w, app_full.h, &fw, &fh, &x0, &y0);
    *x = (p.h * app_full.w / MAX(1, r.right - r.left) - x0) * SW / fw;
    *y = (p.v * app_full.h / MAX(1, r.bottom - r.top) - y0) * SH / fh;
}
static void click(int x, int y)
{
    int id = spot_at(x, y);
    if (G1.demo)
        tapped |= IN_OK;
    else if (id)
        G1.focus = id, tapped |= IN_OK;
    else
        still_typing();
}
static void tick(void)
{
    static uint32_t last;
    static Point seen;
    uint32_t now = TickCount();
    int n = (int)MIN(now - last, 6u);
    last = now;
    if (!ready)
        return;
    app_mute = prefs.no_sound;
    band_tick();
    if (!here())
        return;
    Point p;
    GetMouse(&p);
    if (p.h != seen.h || p.v != seen.v) {
        int x = p.h * SW / W, y = p.v * SH / H;
        seen = p;
        if (full) {
            SetPort(app_fullwin);
            (GetMouse)(&p);
            on_full(p, &x, &y);
        }
        hover(x, y), G1.idle = 0;
    }
    if (tapkey)
        key_down(tapkey), tapkey = 0;
    for (int i = 0; i < n; i++)
        game_step(tapped), tapped = 0;
    game_draw();
    if (full) {
        cv_use(&app_full);
        if (fresh)
            cv_rect(0, 0, app_full.w, app_full.h, 0);
        if (show_on(cv_px, app_full.w, app_full.h, fresh))
            app_show_full();
    } else if (fresh || memcmp(scr, was_, sizeof scr)) {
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
    if (ch == 27 && G1.screen == S_TITLE && full)
        set_full(false);
    else if (ch == 'f')
        set_full(!full);
    else if (ch == 27 || ch == 8)
        tapped |= IN_BACK;
    else if (ch == 13 || ch == 3)
        tapped |= IN_OK;
    else if (ch == ' ' || ch == 9)
        tapped |= IN_NEXT;
    else if (ch >= 28 && ch <= 31)
        tapped |= ch == 28 ? IN_L : ch == 29 ? IN_R : ch == 30 ? IN_U : IN_D;
    else if (G1.demo)
        tapped |= IN_OK;
    else
        tapkey = ch;
}
static void press(int x, int y, int clicks, int mods)
{
    (void)clicks, (void)mods;
    if (ready)
        click(x * SW / W, y * SH / H);
}

static void menus(void)
{
    MenuHandle o = GetMenuHandle(M_OPTIONS);
    CheckItem(o, O_MUSIC, !prefs.no_music), CheckItem(o, O_SOUND, !prefs.no_sound);
}
static void command(int menu, int item)
{
    if (menu == M_GAME && item == I_QUIT) {
        app_quit = true;
    } else if (menu == M_GAME && ready) {
        if (item == I_TITLE) {
            to_title();
        } else if (item == I_FORGET) {
            bool m = prefs.no_music, s = prefs.no_sound;
            memset(&prefs, 0, sizeof prefs);
            prefs.magic = NF_MAGIC, prefs.no_music = m, prefs.no_sound = s;
            memset(&Y, 0, sizeof Y);
            keep(), to_title();
        }
    } else if (menu == M_OPTIONS) {
        switch (item) {
        case O_FULL: set_full(!full); break;
        case O_MUSIC: prefs.no_music = !prefs.no_music; break;
        case O_SOUND: prefs.no_sound = !prefs.no_sound; break;
        }
        keep();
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
    if (e->what == mouseDown) {
        int x, y;
        Point p = e->where;
        SetPort(app_fullwin);
        GlobalToLocal(&p);
        on_full(p, &x, &y);
        click(x, y);
        return true;
    }
    return false;
}
static bool closing(void)
{
    set_full(false);
    keep();
    band_stop();
    return true;
}
static void start(void)
{
    if (app_load(NAME, &prefs, sizeof prefs) != (int32_t)sizeof prefs || prefs.magic != NF_MAGIC)
        memset(&prefs, 0, sizeof prefs), prefs.magic = NF_MAGIC;
    static uint8_t art[ART_BYTES];
    Handle h = GetResource(FOUR_CC('N', 'f', 'S', 'a'), 128);
    if (h) {
        HLock(h);
        uint32_t n = (uint32_t)GetHandleSize(h);
        ready = inflate_zlib(Gn(rd32(h), n), n, art, sizeof art) > 0;
        HUnlock(h), ReleaseResource(h);
    }
    if (!ready)
        return;
    art_data = art;
    attract(true);
}

int main(void)
{
    static struct app a = { .name = NAME, .creator = FOUR_CC('N', 'f', 'N', 'o'), .w = W, .h = H, .own_full = true, .fill = set_full, .period = 2, .background = true, .start = start,
                            .tick = tick, .draw = draw, .press = press, .key = key, .menus = menus, .command = command, .close = closing, .event = event };
    return app_run(&a);
}
