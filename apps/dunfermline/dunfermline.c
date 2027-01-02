/*
 * Dunfermline Manager - the football of 1996-97, for Ninefold (0.992;
 * original code and pictures; docs/DUNFERMLINE.md). The football is game.h
 * and those it brings in, what is seen view.h; this is the pointer, the
 * keys, the menus and the files.
 */
#define THIS_GAME TG_DUNFERMLINE
#include "apps/common/app.h"
#define put inflate_put
#include "src/media/inflate.c"
#undef put
#include "apps/dunfermline/game.h"
#include "apps/dunfermline/view.h"
static bool unpack(const uint8_t *from, int len, uint8_t *to, int room) { return inflate_zlib(from, (size_t)len, to, (size_t)room) == room; }

enum { MN_FILE = 129, MN_PAGE, MN_MATCH };
enum { F_NEW = 1, F_OPEN, F_SAVE = 4, F_SAVE_AS, F_QUIT = 7 };
enum { A_KICK = 1, A_BENCH, A_FINISH, A_SLOW = 5, A_NEAR = 9, A_REPLAY, A_SOUND = 12 };
static bool has_spec, holding;
static uint8_t quiet;
static uint32_t stepped;                /* when things last moved, in ticks */
static void put_by(void) { uint8_t b = (uint8_t)(quiet | see.whole << 1 | see.no_replay << 2); app_save("Dunfermline Manager", &b, 1); }
static FSSpec spec;
static int held_id, held_arg;            /* the button the pointer went down on */
static int32_t next_v[V_SOUNDS];        /* when it may be heard again */

static void v_sound(int id)
{
    if (quiet || id < 0 || id >= V_SOUNDS || (int32_t)TickCount() < next_v[id])
        return;
    next_v[id] = (int32_t)TickCount() + (id == V_KICK ? 12 : 4);
    app_sound(200 + id);
}

/* ---- files: the world as it is, sealed ---- */
static bool in_game(void) { return see.going && see.screen != S_TITLE && see.screen != S_NEW; }
static void say(const char *s)
{
    uint8_t t[256];
    ParamText(nf_pstr(t, s), NULL, NULL, NULL);
    NoteAlert(129, NULL);
}
static void set_title(void)
{
    uint8_t t[64];
    SetWTitle(app_win, has_spec ? spec.name : nf_pstr(t, "Dunfermline Manager"));
}
static bool save(bool ask)
{
    if (!has_spec || ask) {
        StandardFileReply r;
        uint8_t q[40], name[64];
        char u[48];
        ksnprintf(u, sizeof u, "%s %d.dfm", W.me != FREE ? club_[W.me].shortly : see.last, W.year);
        StandardPutFile(nf_pstr(q, "Save this game as:"), nf_pstr(name, u), &r);
        if (!r.sfGood)
            return false;
        spec = r.sfFile;
        has_spec = true;
    }
    if (see.screen == S_LIVE)           /* no going back to a match that has begun */
        live_skip(), go_on();
    f_seal();
    OSErr e = app_write(&spec, &all_, sizeof all_, app->creator, FOUR_CC('N', 'f', 'D', 'S'));
    if (e) {
        say(e == dskFulErr ? "The disk is full: the game was not saved." : "The game could not be saved there.");
        return false;
    }
    see.changed = false;
    set_title();
    hint("The game is saved.");
    return true;
}
static bool may_leave(void)
{
    if (!see.going || !see.changed)
        return true;
    switch (CautionAlert(130, NULL)) {
    case 1: return save(false);
    case 3: return true;
    default: return false;
    }
}
static void read_game(const FSSpec *s)
{
    static __typeof__(all_) was;
    int16_t ref;
    int32_t n = sizeof all_;
    if (FSpOpenDF(s, fsRdPerm, &ref) != noErr) {
        say("That game could not be opened.");
        return;
    }
    was = all_;
    OSErr e = FSRead(ref, &n, &all_);
    FSClose(ref);
    if ((e && e != eofErr) || n < (int32_t)sizeof W || !f_sound() || !x_read((int)n)) {
        all_ = was;
        f_index(), f_busy_again();
        say("That is not one of Dunfermline Manager's games, or it is damaged.");
        return;
    }
    spec = *s, has_spec = true;
    settle();
    see.changed = false;
    set_title();
    app_dirty = true;
}
static void open_game(const FSSpec *s)  /* from the Finder */
{
    if (may_leave())
        read_game(s);
}
static void ask_open(void)
{
    if (!may_leave())
        return;
    StandardFileReply r;
    static const OSType ours[1] = { FOUR_CC('N', 'f', 'D', 'S') };
    StandardGetFile(NULL, 1, ours, &r);
    if (r.sfGood)
        read_game(&r.sfFile);
}
static uint8_t *resource(OSType type, int32_t *n)
{
    Handle h = GetResource(type, 128);
    if (!h)
        return 0;
    HLock(h);
    *n = GetHandleSize(h);
    return Gn(rd32(h), (uint32_t)*n);
}

/* ---- pressing things ---- */
static void do_it(int id, int arg)
{
    app_dirty = true;
    if (id == I_BEGIN) {                /* the game before it goes, if it may */
        if (!may_leave())
            return;
        v_seed ^= TickCount() * 2654435761u;
        act(id, arg);
        has_spec = false, set_title();
        return;
    }
    if (id == I_OPEN) {
        ask_open();
        return;
    }
    if (id != I_GO && id != I_KICK && id != I_DEAL)
        v_sound(V_CLICK);
    act(id, arg);
    if (id == I_CAMERA)
        put_by();
}
static void over_what(int x, int y)     /* what the pointer is over */
{
    int arg = 0, id = x < 0 ? 0 : hit(x / 2, y / 2, &arg);
    if (id != over_id || arg != over_arg)
        over_id = id, over_arg = arg, app_dirty = true;
}
static void press(int x, int y, int clicks, int mods)
{
    (void)clicks, (void)mods;
    over_what(x, y);
    held_id = down_id = over_id, held_arg = down_arg = over_arg, holding = true;
    app_dirty = true;
}
static void drag(int x, int y)
{
    over_what(x, y);
    bool on = over_id == held_id && over_arg == held_arg;
    if (on != (down_id != 0))
        down_id = on ? held_id : 0, down_arg = held_arg, app_dirty = true;
}
static void release(int x, int y)
{
    over_what(x, y);
    int id = down_id, arg = down_arg;
    down_id = down_arg = 0, holding = false, app_dirty = true;
    if (id && id == over_id && arg == over_arg)
        do_it(id, arg);
}
static bool there(int id, int arg)      /* it is on the page, to be clicked */
{
    for (int i = 0; i < nhot; i++)
        if (hot[i].id == id && hot[i].arg == arg)
            return true;
    return false;
}
static bool try_(int id, int arg)
{
    if (!there(id, arg))
        return false;
    do_it(id, arg);
    return true;
}

/* ---- menus and keys ---- */
static void menus(void)
{
#define ABLE(m, i, yes) ((yes) ? EnableItem(m, i) : DisableItem(m, i))
    MenuHandle f = GetMenuHandle(MN_FILE), p = GetMenuHandle(MN_PAGE), m = GetMenuHandle(MN_MATCH);
    bool in = in_game(), on = see.screen == S_LIVE && !over;
    ABLE(f, F_SAVE, in && see.screen != S_LIVE), ABLE(f, F_SAVE_AS, in && see.screen != S_LIVE);
    for (int i = 0; i < NAVS; i++) {
        ABLE(p, (int16_t)(i + 1), in && see.screen < S_LIVE);
        CheckItem(p, (int16_t)(i + 1), see.screen == i);
    }
    SetMenuItemText(m, A_KICK, (const uint8_t *)(!kicked ? "\010Kick Off" : paused ? "\007Play On" : "\005Pause"));
    ABLE(m, A_KICK, on && !see.panel), ABLE(m, A_BENCH, on), ABLE(m, A_FINISH, on && !see.panel);
    for (int i = 0; i < 3; i++)
        CheckItem(m, (int16_t)(A_SLOW + i), see.speed == i + 1);
    CheckItem(m, A_NEAR, !see.whole), CheckItem(m, A_REPLAY, !see.no_replay), CheckItem(m, A_SOUND, !quiet);
}
static void command(int menu, int item)
{
    app_dirty = true;
    if (menu == MN_FILE) {
        if (item == F_NEW)
            see.screen == S_LIVE ? hint("") : act(I_NEWGAME, 0);
        else if (item == F_OPEN)
            ask_open();
        else if ((item == F_SAVE || item == F_SAVE_AS) && in_game() && see.screen != S_LIVE)
            save(item == F_SAVE_AS);
        else if (item == F_QUIT)
            app_quit = true;
    } else if (menu == MN_PAGE) {
        if (in_game() && see.screen < S_LIVE)
            see.deal = DEAL_NONE, act(I_NAV, item - 1);
    } else if (menu == MN_MATCH) {
        if (item == A_SOUND)
            quiet = !quiet, put_by();
        else if (item == A_NEAR)
            see.whole = !see.whole, put_by();
        else if (item == A_REPLAY)
            see.no_replay = !see.no_replay, put_by();
        else if (item >= A_SLOW && item < A_SLOW + 3)
            see.speed = item - A_SLOW + 1;
        else if (see.screen == S_LIVE && !over)
            item == A_KICK ? act(I_KICK, kicked) : item == A_BENCH ? act(I_PANEL, !see.panel) : act(I_SKIP, 0);
    }
}
static void type_name(int ch)
{
    char *s = see.field ? see.last : see.first;
    int n = (int)strlen(s), other = (int)strlen(see.field ? see.first : see.last);
    if (ch == 8) {
        if (n)
            s[n - 1] = 0;
    } else if (ch == 9)
        see.field = !see.field;
    else if (ch == 13 || ch == 3) {
        if (n && other)
            do_it(I_BEGIN, 0);
    } else if (ch == 27)
        act(I_PANELBACK, 1);
    else if (n < 14 && ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (n && (ch == ' ' || ch == '-' || ch == '\''))))
        s[n] = (char)ch, s[n + 1] = 0;
}
static void key(int ch, int vk, int mods)
{
    (void)vk, (void)mods;
    app_dirty = true;
    bool ret = ch == 13 || ch == 3;
    if (see.screen == S_NEW) {
        type_name(ch);
    } else if (see.screen == S_TITLE) {
        if (ret && !try_(I_PANELBACK, 0))
            try_(I_NEWGAME, 0);
    } else if (see.deal) {
        if (ch == 27 || (ret && see.deal == DEAL_SAID))
            act(I_DEAL, 5);
        else if (ret && see.deal != DEAL_RESIGN)
            act(I_DEAL, 4);
        else if (ch == 0x1c || ch == 0x1d)
            try_(I_DEAL, ch == 0x1c ? 1 : 2);
        else if (ch == 0x1e || ch == 0x1f)
            try_(I_DEAL, ch == 0x1e ? 3 : 0);
    } else if (see.screen == S_LIVE) {
        if (see.panel == 2) {
            if (ch >= '1' && ch <= '4')
                act(I_TALK, ch - '1');
            else if (ch == 27 || ret)
                act(I_TALK, 3);
        } else if (see.panel) {
            if (ch == 27 || ret || (ch | 32) == 't')
                act(I_PANEL, 0);
        } else if (over) {
            if (ret || ch == ' ')
                act(I_GO, 0);
        } else if (ret || ch == ' ')
            act(I_KICK, kicked);
        else if ((ch | 32) == 't')
            act(I_PANEL, 1);
        if ((ch | 32) == 'c')
            see.whole = !see.whole, put_by();
        if (ch >= '1' && ch <= '0' + MIDDLES && !see.panel)
            see.view = ch - '1';
        else if (ch == '+' || ch == '=')
            see.speed = MIN(see.speed + 1, 3);
        else if (ch == '-')
            see.speed = MAX(see.speed - 1, 1);
    } else if (ret || ch == ' ') {
        do_it(I_GO, 0);
    } else if (ch == 27) {
        go_back();
    } else if (ch == 0x1e || ch == 0x1f) {      /* a line, or the page before or after */
        for (int i = 0; i < nhot; i++)
            if (hot[i].id == I_SCROLL && (hot[i].arg < 0) == (ch == 0x1e)) {
                act(I_SCROLL, mods & optionKey ? hot[i].arg : ch == 0x1e ? -1 : 1);
                break;
            }
    } else if (ch == 11 || ch == 12) {
        for (int i = 0; i < nhot; i++)
            if (hot[i].id == I_SCROLL && (hot[i].arg < 0) == (ch == 11)) {
                act(I_SCROLL, hot[i].arg);
                break;
            }
    } else if ((ch == 0x1c || ch == 0x1d) && see.screen < NAVS) {
        act(I_NAV, nav_next(see.screen, ch == 0x1c ? -1 : 1));
    }
}

/* ---- the clock ---- */
static void put_out(int y0, int y1)     /* those rows of the picture, for the window */
{
    for (int y = y0; y < y1; y++) {
        uint32_t *d = cv_px + y * cv->w;
        const uint32_t *s = scr[y];
        for (int x = 0; x < PW; x++)
            d[x] = __builtin_bswap32(s[x]);
    }
}
static int32_t what_is_said(void)       /* it differs when more than the pitch must be drawn */
{
    return live.minute + 200 * seen_ev + 60000 * lead_ + 1700000 * (big_for / 3 + bar_flash / 4) + 7 * live.half + 31 * nlines + 100000007 * over + 300000007 * see.panel;
}
static void tick(void)
{
    uint32_t now = TickCount();
    for (int i = 0; i < MEDALS; i++)
        trophy_if(XT.medal[i], i);
    bool match = see.screen == S_LIVE && playing && kicked && !paused && !over && !see.panel;
    if (now - stepped >= 3) {           /* twenty times a second */
        stepped = now - stepped > 9 ? now : stepped + 3;
        see.frame++;
        if (see.hint_for && --see.hint_for == 0)
            app_dirty = true;
        if (see.screen == S_LIVE) {
            int32_t was = what_is_said();
            live_tick();
            if (what_is_said() != was || (over && (big_for || bar_flash)))
                app_dirty = true;
        }
        if (!holding) {
            Point p;
            SetPort(app_win);
            GetMouse(&p);
            bool in = p.h >= 0 && p.v >= 0 && p.h < PW && p.v < PH && app_win == FrontWindow();
            over_what(in ? p.h : -1, p.v);
        }
    }
    match = match && see.view == M_PITCH && !over && !see.panel;
    app->period = match ? 1 : 3;
    see.part = match ? (int)MIN((now - stepped) * 256 / 3, 255u) : 255;
    if (match && !app_dirty) {          /* only the pitch, sixty times a second */
        Rect r = { VIEW_Y, 0, VIEW_Y + VIEW_H, PW };
        cv_use(&app_canvas);
        draw_pitch(), put_out(VIEW_Y, VIEW_Y + VIEW_H);
        SetPort(app_win);
        app_copy(&r);
    }
}
static void draw(void)
{
    draw_all(), put_out(0, PH);
}
static void start(void)
{
    int32_t n = 0, m = 0;
    letters = resource(FOUR_CC('N', 'f', 'D', 'l'), &m);
    const uint8_t *b = resource(FOUR_CC('N', 'f', 'D', 'c'), &n);
    if (!letters || !b || !f_data(b, n)) {
        SysBeep(10);
        app_quit = true;
        return;
    }
    v_seed = TickCount() * 2654435761u | 1;
    uint8_t kept = 0;
    if (app_load("Dunfermline Manager", &kept, 1) == 1)
        quiet = kept & 1, see.whole = kept >> 1 & 1, see.no_replay = kept >> 2 & 1;
    see.screen = S_TITLE;
}
static bool closing(void) { return may_leave(); }

static void wheel(int x, int y, int n)          /* the mouse's wheel (1.0) */
{
    (void)x, (void)y;
    for (int i = 0; see.screen != S_LIVE && i < nhot; i++)
        if (hot[i].id == I_SCROLL && (hot[i].arg < 0) == (n < 0)) {
            act(I_SCROLL, n);
            break;
        }
}

int main(void)
{
    static struct app a = { "Dunfermline Manager", FOUR_CC('N', 'f', 'D', 'f'), PW, PH, 3, false, start, tick, draw, press, drag, release, key, menus, command, open_game, closing };
    a.wheel = wheel;
    return app_run(&a);
}
