/*
 * Hellcat - three o'clock in the morning, nine circles down, and he is up
 * anyway (original code, design, levels, pictures and music;
 * docs/HELLCAT.md). level.h is what a place is, forge/ makes them, world.h
 * is what happens, render.h and view.h how it looks, game.h from the title
 * to the end; this is the window, the keys, the mouse and the noise.
 */
#include "apps/common/app.h"
#include "apps/hellcat/game.h"
#include "src/media/inflate.c"

#define NAME "Hellcat"
#define MAGIC 0x48436c31u
enum { WW = 640, WH = 400, FULLW = 480 };
enum { M_GAME = 129, M_EDIT, M_OPTIONS };
enum { I_TITLE = 1, I_AGAIN, I_PAUSE = 4, I_HOW, I_TWO, I_FORGET, I_QUIT = 9 };
enum { O_FULL = 1, O_MUSIC = 3, O_SOUND, O_SLOW = 6, O_UPSIDE, O_FASTER, O_SLOWER };
static bool full, started;
static struct canvas low;                       /* the window's picture, before it is doubled */

static void keep(void) { K.magic = MAGIC, K.no_sound = app_mute, app_save(NAME, &K, sizeof K); }

/* ---- what the forge made, packed ---- */
static uint8_t *unpack(OSType type, int id, uint8_t *to, uint32_t room, uint32_t *n)    /* where to, or memory of its own */
{
    Handle h = GetResource(type, (int16_t)id);
    if (!h) return 0;
    HLock(h);
    uint32_t len = (uint32_t)GetHandleSize(h);
    const uint8_t *p = Gn(rd32(h), len);
    uint32_t want = len > 4 ? (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3] : 0;
    if (!to && want && want < 40u << 20) { Ptr q = NewPtr((int32_t)want); to = q ? Gn(q, want) : 0, room = want; }
    bool ok = to && want && want <= room && inflate_zlib(p + 4, len - 4, to, want) == (int64_t)want;
    HUnlock(h), ReleaseResource(h);
    *n = want;
    return ok ? to : 0;
}
static uint8_t *place_mem;
enum { PLACE_ROOM = sizeof(struct place) + LUX };
static bool place_get(int level)
{
    static int have = -1;
    uint32_t n;
    if (level != have) {
        have = -1, Q.ready = false;
        if (!place_mem || !unpack(FOUR_CC('H', 'c', 'P', 'l'), 128 + level, place_mem, PLACE_ROOM, &n) || n < sizeof(struct place)) return false;
        g_place = (const struct place *)(void *)place_mem;
        if (g_place->magic != 0x48434154 || g_place->nsurf > SURFS || n != sizeof(struct place) + (uint32_t)g_place->nlux) return false;
        sky_make(MIN(g_place->sky, 2)), have = level;
    }
    W.p = g_place;
    place_use(g_place, place_mem + sizeof(struct place));
    Q.ready = true;
    return true;
}
static bool load_all(void)
{
    uint32_t n;
    uint8_t *t = unpack(FOUR_CC('H', 'c', 'T', 'x'), 128, 0, 0, &n);
    if (!t) return false;
    rd_tex = (struct texture *)(void *)t, tex_shrink((int)(n / sizeof(struct texture)));
    if (!(t = unpack(FOUR_CC('H', 'c', 'P', 'c'), 128, 0, 0, &n)) || n < 1056 + sizeof(struct sprite) * S_COUNT) return false;
    memcpy(rd_ramp, t, 1024), memcpy(rd_shine, t + 1024, 32);
    rd_sprites = (const struct sprite *)(const void *)(t + 1056), rd_dots = t + 1056 + sizeof(struct sprite) * S_COUNT;
    Handle f = GetResource(FOUR_CC('H', 'c', 'F', 't'), 128);
    if (!f || GetHandleSize(f) < 95 * LETTER) return false;
    HLock(f), vw_font = Gn(rd32(f), 95 * LETTER);
    Ptr m = NewPtr(PLACE_ROOM), s = NewPtr(3000000 * 4);
    if (!m || !s) return false;
    place_mem = Gn(m, PLACE_ROOM), rd_shelf_n = 3000000, rd_shelf = (uint32_t *)(void *)Gn(s, 3000000 * 4);
    return true;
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
    if (!Q.ready || K.no_music) return 0;
    if (Q.screen == S_TITLE || Q.screen == S_SKILL || Q.screen == S_HOW || Q.screen == S_END) return 1;
    if (Q.screen == S_OVER || Q.screen == S_TALLY) return 0;
    if (Q.level == HOUSE) return 7;
    if (W.boss && W.foe[W.boss - 1].state != F_ASLEEP && W.foe[W.boss - 1].state != F_WAITING && W.foe[W.boss - 1].state < F_DYING) return 6;
    static const uint8_t of[PIT + 1] = { 2, 3, 4, 5, 4, 3, 5, 2, 4, 5 };
    return of[MIN(Q.level, PIT)];
}
static void band_tick(void)
{
    static Handle tune[8];
    int want = FrontWindow() != (full ? app_fullwin : app_win) ? 0 : tune_wanted(), to = Q.paused ? 30 : Q.screen == S_PLAY ? 84 : 110;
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
/* what is heard of a step: not twice the same in one, and nothing from far off */
static void hear(void)
{
    uint64_t did = 0;
    int n = 0;
    for (int i = 0; i < W.nev && n < 4; i++) {
        const struct ev_ *e = &W.ev[i];
        if (e->id <= 0 || e->id >= EV_COUNT || (did >> e->id & 1)) continue;
        bool near = !e->x && !e->z;
        for (int k = 0; k < 2; k++) near = near || (W.pl[k].in && ABS(W.pl[k].x - e->x) < 26 * ONE && ABS(W.pl[k].z - e->z) < 26 * ONE);
        if (!near) continue;
        did |= (uint64_t)1 << e->id, n++;
        app_sound(200 + e->id);
    }
    W.nev = 0;
    for (int i = 0; i < g_nui; i++) app_sound(300 + g_ui[i]);
    g_nui = 0;
}

/* ---- the window, whole or not ---- */
static void picture(void)
{
    if (full) {
        cv_use(&app_full);
        vw_px = cv_px, vw_w = vw_stride = app_full.w, vw_h = app_full.h;
        game_draw();
        return;
    }
    cv_use(&low);
    vw_px = cv_px, vw_w = vw_stride = low.w, vw_h = low.h;
    game_draw();
    const uint32_t *from = cv_px;
    cv_use(&app_canvas);
    int w = MIN(low.w, cv->w / 2), h = MIN(low.h, cv->h / 2);
    for (int y = 0; y < h; y++) {
        uint32_t *a = cv_px + y * 2 * cv->w;
        const uint32_t *f = from + y * low.w;
        for (int x = 0; x < w; x++) a[x * 2] = a[x * 2 + 1] = f[x];
        memcpy(a + cv->w, a, (size_t)cv->w * 4);
    }
}
static void set_full(bool on)
{
    if (on == full) return;
    if (on) {
        app_full_max = FULLW;
        if (!app_go_full()) { SysBeep(10); return; }
        if (app_full.w > RD_MAXW || app_full.h > RD_MAXH) { app_end_full(), SysBeep(10); return; }
    } else {
        app_end_full();
    }
    full = on, app_dirty = true;
}
static bool down(const KeyMap k, int code) { return ((const uint8_t *)k)[code >> 3] >> (code & 7) & 1; }
static int tapped[2], pick, pressed_;           /* keys that came and went between two looks */
static int mouse_x, mouse_y;                    /* how far it has turned him since */
static void mouse_look(void)
{
    static int wx = -1, wy;
    if (Q.screen != S_PLAY || Q.paused || K.players > 1) { wx = -1; return; }
    Point p;
    Rect all;
    SetPort(full ? app_fullwin : app_win);
    GetPortRect(&all), GetMouse(&p);
    int w = all.right - all.left, h = all.bottom - all.top;
    bool in = full || (p.h >= 0 && p.v >= 0 && p.h < w && p.v < h);
    if (wx >= 0 && in) {
        int k = 10 + K.look * 8;
        mouse_x += (p.h - wx) * k, mouse_y -= (p.v - wy) * k * 3 / 4;
        /* at the edge it can't go on, so there it goes on turning */
        int edge = full ? 2 : 24;
        if (p.h <= edge) mouse_x -= 330;
        if (p.h >= w - 1 - edge) mouse_x += 330;
        if (full && p.v <= 1) mouse_y += 160;
        if (full && p.v >= h - 2) mouse_y -= 160;
    }
    wx = in ? p.h : -1, wy = p.v;
}
static void read_keys(struct input in[2], const KeyMap k)
{
    bool two = K.players > 1;
    memset(in, 0, 2 * sizeof *in);
    if (down(k, 0x37)) return;
    struct input *a = &in[0], *b = &in[1];
    a->go = (down(k, 0x0d) - down(k, 0x01)) * 256;                                      /* W S */
    if (two) {                                  /* one has the left of the keyboard, the other the right */
        a->turn = (down(k, 0x02) - down(k, 0x00)) * 560, a->side = (down(k, 0x0e) - down(k, 0x0c)) * 256;               /* A D turn; Q E step aside */
        a->keys = down(k, 0x03) * IN_FIRE | down(k, 0x05) * IN_JUMP | down(k, 0x0f) * IN_NEXT | down(k, 0x11) * IN_MEOW | down(k, 0x09) * IN_USE;                     /* F G R T V */
        b->go = (down(k, 0x7e) - down(k, 0x7d)) * 256, b->turn = (down(k, 0x7c) - down(k, 0x7b)) * 560, b->side = (down(k, 0x2f) - down(k, 0x2b)) * 256;            /* the arrows; , . */
        b->keys = (down(k, 0x24) || down(k, 0x4c)) * IN_FIRE | (down(k, 0x2c) || down(k, 0x3c)) * IN_JUMP | down(k, 0x27) * IN_NEXT | down(k, 0x29) * IN_MEOW | down(k, 0x25) * IN_USE;   /* Return / ' ; L */
        if (!K.slow) a->keys |= IN_RUN, b->keys |= IN_RUN;
    } else {
        a->go += (down(k, 0x7e) - down(k, 0x7d)) * 256, a->go = MIN(MAX(a->go, -256), 256);
        a->side = (down(k, 0x02) - down(k, 0x00)) * 256, a->turn = (down(k, 0x7c) - down(k, 0x7b)) * 560, a->look = (down(k, 0x74) - down(k, 0x79)) * 400;           /* A D; the arrows; Page Up and Down */
        a->keys = (down(k, 0x3b) || down(k, 0x03) || Button()) * IN_FIRE | down(k, 0x31) * IN_JUMP | down(k, 0x0e) * IN_USE | down(k, 0x0c) * IN_MEOW | down(k, 0x0f) * IN_NEXT;
        if ((down(k, 0x38) || down(k, 0x3c)) == (K.slow != 0)) a->keys |= IN_RUN;
        a->pick = pick;
    }
    a->keys |= tapped[0], b->keys |= tapped[1];
}
static void tick(void)
{
    static uint32_t last;
    uint32_t now = TickCount();
    int n = (int)MIN(now - last, 4u);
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
    struct input in[2];
    mouse_look(), read_keys(in, k);
    if (pressed_ && Q.screen != S_PLAY) in[0].keys = in[1].keys = 0;
    in[0].turn += mouse_x / n, in[0].look += (K.upside ? -mouse_y : mouse_y) / n, mouse_x = mouse_y = 0;
    static int was;
    was = Q.screen;
    for (int i = 0; i < n; i++) {
        game_step(in, pressed_), pressed_ = 0, hear();
        in[0].pick = 0, tapped[0] = tapped[1] = pick = 0;
    }
    if (was != Q.screen) keep();
    if (full) picture(), app_show_full();
    else app_dirty = true;
}
static void key(int ch, int vk, int mods)
{
    (void)mods;
    KeyMap k;
    GetKeys(k);
    bool gone = !down(k, vk);                   /* a tap too quick to be seen held */
    if (game_typed(ch)) return;
    if (ch == 27) { if (Q.screen == S_TITLE && full) set_full(false); else pressed_ |= MK_NO; }
    if (ch == ' ' || ch == 13 || ch == 3) pressed_ |= MK_YES;
    if (Q.screen != S_PLAY) {
        if (ch == 30 || ch == 'w' || ch == 'W') pressed_ |= MK_UP;
        if (ch == 31 || ch == 's' || ch == 'S') pressed_ |= MK_DOWN;
        return;
    }
    if (Q.paused) return;
    pressed_ &= ~MK_YES;
    if (ch == 'p' || ch == 'P') Q.paused = true;
    if (ch == 9) Q.plan = !Q.plan;
    if (K.players > 1) {
        if (gone && (ch == 'f' || ch == 'F')) tapped[0] |= IN_FIRE;
        if (gone && (ch == 'g' || ch == 'G')) tapped[0] |= IN_JUMP;
        if (gone && (ch == 13 || ch == 3)) tapped[1] |= IN_FIRE;
        if (gone && ch == '/') tapped[1] |= IN_JUMP;
        return;
    }
    if (ch >= '1' && ch <= '6') pick = ch - '0';
    if (gone && ch == ' ') tapped[0] |= IN_JUMP;
    if (gone && (ch == 'q' || ch == 'Q')) tapped[0] |= IN_MEOW;
    if (gone && (ch == 'e' || ch == 'E')) tapped[0] |= IN_USE;
    if (gone && (ch == 'f' || ch == 'F')) tapped[0] |= IN_FIRE;
}
static void clicked(void)
{
    if (Q.screen == S_PLAY && !Q.paused) tapped[0] |= IN_FIRE;
    else pressed_ |= MK_YES;
}
static void press(int x, int y, int clicks, int mods)
{
    (void)clicks, (void)mods;
    if ((Q.screen == S_TITLE || Q.screen == S_SKILL) && !full) {        /* a line of the menu */
        int my = WH / 4;
        for (int i = 0, at = my + (Q.screen == S_TITLE ? 14 : 22); i < (Q.screen == S_TITLE ? (int)TI_COUNT : 4); i++) {
            if (Q.screen == S_TITLE && !title_has(i)) continue;
            if (y / 2 >= at && y / 2 < at + 15 && ABS(x / 2 - WW / 4) < 90) { Q.pick = i, pressed_ |= MK_YES; return; }
            at += 15;
        }
        return;
    }
    clicked();
}
static void wheel(int x, int y, int n) { (void)x, (void)y, tapped[0] |= n > 0 ? IN_NEXT : IN_PREV; }

static void menus(void)
{
    MenuHandle g = GetMenuHandle(M_GAME), o = GetMenuHandle(M_OPTIONS);
    if (Q.screen == S_PLAY) EnableItem(g, I_AGAIN), EnableItem(g, I_PAUSE);
    else DisableItem(g, I_AGAIN), DisableItem(g, I_PAUSE);
    CheckItem(g, I_PAUSE, Q.paused);
    CheckItem(o, O_MUSIC, !K.no_music), CheckItem(o, O_SOUND, !app_mute), CheckItem(o, O_SLOW, K.slow), CheckItem(o, O_UPSIDE, K.upside);
    if (K.look < 4) EnableItem(o, O_FASTER); else DisableItem(o, O_FASTER);
    if (K.look > 0) EnableItem(o, O_SLOWER); else DisableItem(o, O_SLOWER);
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
    } else if (menu == M_GAME && started) {
        switch (item) {
        case I_TITLE: to_title(); break;
        case I_AGAIN: if (Q.screen == S_PLAY) { if (Q.pit) begin(PIT, true); else begin(Q.level, false); } break;
        case I_PAUSE: if (Q.screen == S_PLAY) Q.paused = !Q.paused; break;
        case I_HOW: if (Q.screen == S_PLAY) Q.paused = true; else go(S_HOW); break;
        case I_TWO:
            tell("One cat has W, S and A, D to turn, Q and E to step aside, F to fire, G to jump, Tab for the next weapon, T to meow. The other has the arrows, comma and full stop, Return to fire, / to jump, ' for the next, ; to meow. Or two controllers.");
            break;
        case I_FORGET: { uint8_t m = K.no_music, l = K.look, s = K.slow, u = K.upside; memset(&K, 0, sizeof K); K.no_music = m, K.look = l, K.slow = s, K.upside = u, K.skill = 1, K.players = 1; to_title(); break; }
        }
        keep();
    } else if (menu == M_OPTIONS) {
        switch (item) {
        case O_FULL: set_full(!full); break;
        case O_MUSIC: K.no_music = !K.no_music; break;
        case O_SOUND: app_mute = !app_mute; break;
        case O_SLOW: K.slow = !K.slow; break;
        case O_UPSIDE: K.upside = !K.upside; break;
        case O_FASTER: K.look = (uint8_t)MIN(K.look + 1, 4); break;
        case O_SLOWER: K.look = (uint8_t)MAX(K.look - 1, 0); break;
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
    if (e->what == mouseDown) { clicked(); return true; }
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
    if (app_load(NAME, &K, sizeof K) != (int32_t)sizeof K || K.magic != MAGIC || K.level >= PLACES_ || K.skill > 3 || K.look > 4 || K.players < 1 || K.players > 2)
        memset(&K, 0, sizeof K), K.magic = MAGIC, K.skill = 1, K.look = 2, K.players = 1;
    app_mute = K.no_sound;
    if (!cv_new(&low, WW / 2, WH / 2)) { app_quit = true; return; }
    cv_use(&app_canvas);
    w_seed = TickCount() | 1;
    Q.ready = load_all();
    started = Q.ready;
    if (started) to_title();
}

int main(void)
{
    static struct app a = { .name = NAME, .creator = FOUR_CC('N', 'f', 'H', 'c'), .w = WW, .h = WH, .own_full = true, .period = 1, .background = true, .start = start,
                            .tick = tick, .draw = picture, .press = press, .key = key, .menus = menus, .command = command, .close = closing, .event = event, .wheel = wheel };
    return app_run(&a);
}
