#pragma once
/*
 * One window, one picture, one event loop: what Ninefold's newer programs
 * share (0.80; original code; docs/NATIVE.md). A program fills in a
 * struct app and calls app_run. Its window is 'WIND' 128 with a canvas
 * the same size; app_dirty asks for `draw`.
 */
#include "ninefold.h"
#include "apps/common/canvas.h"

struct app {
    const char *name;
    OSType creator;
    int w, h;                           /* the window's and the picture's size */
    int period;                         /* ticks between calls of `tick`; 0: none */
    bool background;                    /* tick when another program is in front too */
    void (*start)(void);                /* the canvas and window are there */
    void (*tick)(void);
    void (*draw)(void);                 /* paint all of the canvas */
    void (*press)(int x, int y, int clicks, int mods);
    void (*drag)(int x, int y);         /* the button is held */
    void (*release)(int x, int y);
    void (*key)(int ch, int vk, int mods);
    void (*menus)(void);                /* set the menus' marks before one opens */
    void (*command)(int menu, int item);       /* menus 129 on */
    void (*open)(const FSSpec *spec);   /* a document from the Finder */
    bool (*close)(void);                /* false: not yet */
    void (*button)(int id);             /* one of app_buttons was clicked */
    bool (*event)(const EventRecord *e);       /* first look at each event; true: dealt with */
    void (*redrawn)(void);              /* the canvas has just been copied to the window */
    Rect hole;                          /* a part of the window the canvas is never copied to */
    void (*wheel)(int x, int y, int n); /* the mouse's wheel: n notches, above 0 down the page (1.0) */
};
static struct app *app;
static WindowPtr app_win;
static struct canvas app_canvas;
static bool app_dirty = true, app_quit;

/* ---- sounds: 'snd ' resources, on four channels in turn ---- */
static SndChannelPtr app_chan[4];
static bool app_mute;
static void app_sound(int id)
{
    static int turn;
    if (app_mute)
        return;
    Handle h = GetResource(FOUR_CC('s', 'n', 'd', ' '), (int16_t)id);
    SndChannelPtr *c = &app_chan[turn++ % 4];
    if (!h || (!*c && SndNewChannel(c, sampledSynth, 0, 0) != noErr))
        return;
    SndCommand f = { flushCmd, 0, 0 }, q = { quietCmd, 0, 0 };
    SndDoImmediate(*c, &f);
    SndDoImmediate(*c, &q);
    SndPlay(*c, h, true);
}

/* ---- a file of its own in ninefold/Preferences ---- */
static OSErr app_pref(const char *name, FSSpec *spec)
{
    char p[96];
    ksnprintf(p, sizeof p, "/boot/ninefold/Preferences/%s", name);
    OSErr e = NFPathToSpec(p, spec);
    return e == fnfErr ? noErr : e;
}
static int32_t app_load(const char *name, void *buf, int32_t cap)      /* -1: none */
{
    FSSpec spec;
    int16_t ref;
    if (app_pref(name, &spec) || FSpOpenDF(&spec, fsRdPerm, &ref))
        return -1;
    int32_t n = cap;
    OSErr e = FSRead(ref, &n, buf);
    FSClose(ref);
    return e && e != eofErr ? -1 : n;
}
static OSErr app_write(const FSSpec *spec, const void *buf, int32_t len, OSType creator, OSType type)
{
    int16_t ref;
    OSErr e = FSpCreate(spec, creator, type, smSystemScript);
    if (e && e != dupFNErr)
        return e;
    if ((e = FSpOpenDF(spec, fsRdWrPerm, &ref)) != noErr)
        return e;
    int32_t n = len;
    e = FSWrite(ref, &n, buf);
    if (!e)
        e = SetEOF(ref, len);
    FSClose(ref);
    return e;
}
static bool app_save(const char *name, const void *buf, int32_t len)
{
    FSSpec spec;
    return !app_pref(name, &spec) && !app_write(&spec, buf, len, app->creator, FOUR_CC('p', 'r', 'e', 'f'));
}

/* ---- buttons, drawn in the canvas ---- */
enum { B_PUSH, B_CHECK, B_RADIO };
struct app_button { int id, kind, x, y, w, h; const char *label; bool on, off; };     /* off: greyed */
static struct app_button app_buttons[40];
static int app_nbuttons, app_down = -1; /* the one held down */
static void app_add_button(int id, int kind, int x, int y, int w, int h, const char *label)
{
    if (app_nbuttons < (int)ARRAY_SIZE(app_buttons))
        app_buttons[app_nbuttons++] = (struct app_button){ id, kind, x, y, w, h, label, false, false };
}
static struct app_button *app_button(int id)
{
    for (int i = 0; i < app_nbuttons; i++)
        if (app_buttons[i].id == id)
            return &app_buttons[i];
    return &app_buttons[0];
}
static void app_draw_buttons(void)
{
    cv_font(kFontSans, 12, 0);
    for (int i = 0; i < app_nbuttons; i++) {
        const struct app_button *b = &app_buttons[i];
        bool down = app_down == i;
        uint32_t ink = b->off ? 0x9a9aa2 : 0x1c1c24;
        if (b->kind == B_PUSH) {
            cv_box(b->x, b->y, b->w, b->h, 5, b->off ? 0xa0a0a8 : 0x3a3a44, b->off ? 0xa0a0a8 : 0x24242c);
            cv_box(b->x + 1, b->y + 1, b->w - 2, b->h - 2, 4, down ? 0x8a8a96 : 0xffffff, down ? 0xb0b0ba : 0xb8b8c2);
            cv_box(b->x + 2, b->y + 2, b->w - 4, b->h - 4, 3, down ? 0x9a9aa6 : 0xf0f0f4, down ? 0xa6a6b0 : 0xd4d4dc);
            cv_centre(b->x + b->w / 2, b->y + b->h / 2 + 4, b->label, ink);
            continue;
        }
        int y = b->y + b->h / 2 - 6;
        if (b->kind == B_CHECK) {
            cv_rect(b->x, y, 12, 12, ink);
            cv_rect(b->x + 1, y + 1, 10, 10, down ? 0xb0b0ba : 0xffffff);
            if (b->on) {
                cv_stroke(b->x + 2, y + 5, b->x + 5, y + 8, 32, 0x2a2a90);
                cv_stroke(b->x + 5, y + 8, b->x + 11, y - 1, 32, 0x2a2a90);
            }
        } else {
            cv_disc(b->x + 6, y + 6, 6, ink, ink);
            cv_disc(b->x + 6, y + 6, 5, down ? 0xa8a8b2 : 0xe4e4ea, down ? 0xb8b8c2 : 0xffffff);
            if (b->on)
                cv_disc(b->x + 6, y + 6, 3, 0x2a2a90, 0x2a2a90);
        }
        cv_text(b->x + 18, y + 10, b->label, ink);
    }
}

/* ---- one line of text to edit ---- */
struct app_field { char *s; int cap, caret; };
static bool app_field_key(struct app_field *f, int ch) /* true: it was for the field */
{
    int n = (int)strlen(f->s);
    f->caret = MIN(MAX(f->caret, 0), n);
    if (ch == 28) {
        f->caret -= f->caret > 0;
    } else if (ch == 29) {
        f->caret += f->caret < n;
    } else if (ch == 8) {
        if (!f->caret)
            return true;
        memmove(f->s + f->caret - 1, f->s + f->caret, (size_t)(n - f->caret + 1));
        f->caret--;
    } else if (ch >= 32 && ch != 127) {
        if (n + 1 >= f->cap)
            return true;
        memmove(f->s + f->caret + 1, f->s + f->caret, (size_t)(n - f->caret + 1));
        f->s[f->caret++] = (char)ch;
    } else {
        return false;
    }
    app_dirty = true;
    return true;
}
/* In the canvas's font; the text slides so that the caret shows. */
static void app_field_draw(const struct app_field *f, int x, int y, int w, int h, bool active)
{
    cv_rect(x, y, w, h, active ? 0x3a3a9a : 0x6a6a74);
    cv_rect(x + 1, y + 1, w - 2, h - 2, 0xffffff);
    const char *s = f->s;
    int at = MIN(f->caret, (int)strlen(s));
    while (at > 0 && TextWidth(s, 0, (int16_t)at) > w - 14)
        s++, at--;
    char t[256];
    ksnprintf(t, sizeof t, "%s", s);
    while (t[0] && cv_width(t) > w - 10)
        t[strlen(t) - 1] = 0;
    cv_text(x + 5, y + h / 2 + 5, t, 0x14141c);
    if (active)
        cv_rect(x + 5 + TextWidth(s, 0, (int16_t)at), y + 4, 1, h - 8, 0x14141c);
}

/* ---- the whole screen: a second window and canvas ---- */
static WindowPtr app_fullwin;
static struct canvas app_full;
static int app_full_max = 1920;         /* a wider screen gets a smaller picture, enlarged */
static bool app_go_full(void)           /* the canvas in use is app_full after this */
{
    GrafPtr wm, save;
    Rect r;
    GetPort(&save);
    GetWMgrPort(&wm);
    SetPort(wm);
    GetPortRect(&r);
    SetPort(save);
    int w = r.right - r.left, h = r.bottom - r.top, half = (w + app_full_max - 1) / app_full_max;
    if (!cv_new(&app_full, w / half, h / half)) {
        cv_use(&app_canvas);
        return false;
    }
    HideMenuBar();
    app_fullwin = NewCWindow(0, &r, (const uint8_t *)"\0", true, plainDBox, kFirstWindowOfClass, false, 0);
    HideCursor();
    return true;
}
static void app_show_full(void)
{
    Rect from = { 0, 0, (int16_t)app_full.h, (int16_t)app_full.w }, to;
    SetPort(app_fullwin);
    GetPortRect(&to);
    cv_show(&app_full, &from, &to);
}
static void app_end_full(void)
{
    ShowCursor();
    DisposeWindow(app_fullwin);
    app_fullwin = 0;
    NFDisposeGWorld(app_full.gw);
    cv_use(&app_canvas);
    ShowMenuBar();
    DrawMenuBar();
    SetPort(app_win);
    app_dirty = true;
}

/* ---- the window ---- */
static void app_present(void)
{
    if (app_dirty) {
        app_dirty = false;
        cv_use(&app_canvas);
        app->draw();
    }
    SetPort(app_win);
    Rect r = { 0, 0, (int16_t)app->h, (int16_t)app->w };
    if (app->hole.right > app->hole.left) {     /* four strips round it */
        Rect h = app->hole, part[4] = { { 0, 0, h.top, r.right }, { h.bottom, 0, r.bottom, r.right },
                                        { h.top, 0, h.bottom, h.left }, { h.top, h.right, h.bottom, r.right } };
        for (int i = 0; i < 4; i++)
            if (part[i].bottom > part[i].top && part[i].right > part[i].left)
                cv_show(&app_canvas, &part[i], &part[i]);
    } else {
        cv_show(&app_canvas, &r, &r);
    }
    if (app->redrawn)
        app->redrawn();
}

static OSErr app_on_quit(const AppleEvent *ev, AppleEvent *reply, int32_t refcon)
{
    (void)ev, (void)reply, (void)refcon;
    app_quit = true;
    return noErr;
}
static OSErr app_on_open(const AppleEvent *ev, AppleEvent *reply, int32_t refcon)
{
    (void)reply, (void)refcon;
    AEDescList list;
    int32_t n = 0;
    if (AEGetParamDesc(ev, keyDirectObject, typeAEList, &list) != noErr)
        return errAEDescNotFound;
    AECountItems(&list, &n);
    for (int32_t i = 1; i <= n; i++) {
        FSSpec spec;
        AEKeyword kw;
        DescType t;
        Size got;
        if (AEGetNthPtr(&list, i, typeFSS, &kw, &t, &spec, sizeof spec, &got) == noErr && app->open)
            app->open(&spec);
    }
    AEDisposeDesc(&list);
    return noErr;
}
static OSErr app_on_start(const AppleEvent *ev, AppleEvent *reply, int32_t refcon)
{
    (void)ev, (void)reply, (void)refcon;
    return noErr;
}

static void app_command(int32_t mc)
{
    int menu = (int)(mc >> 16), item = (int)(mc & 0xffff);
    if (menu == 128 && item == 1)
        Alert(128, NULL);
    else if (menu > 128)
        app->command(menu, item);
    HiliteMenu(0);
}

static void app_mouse(const EventRecord *e)
{
    static uint32_t last;
    static Point where;
    static int clicks;
    WindowPtr w;
    switch (FindWindow(e->where, &w)) {
    case inMenuBar:
        if (app->menus)
            app->menus();
        app_command(MenuSelect(e->where));
        break;
    case inDrag: {
        Rect limit = { 24, 4, 764, 1020 };
        DragWindow(w, e->where, &limit);
        break;
    }
    case inGoAway:
        if (TrackGoAway(w, e->where))
            app_quit = true;
        break;
    case inContent: {
        if (w != FrontWindow()) {
            SelectWindow(w);
            break;
        }
        bool again = e->when - last < GetDblTime() && ABS(where.h - e->where.h) < 5 && ABS(where.v - e->where.v) < 5;
        clicks = again ? clicks + 1 : 1;
        last = e->when;
        where = e->where;
        Point p = e->where;
        SetPort(app_win);
        GlobalToLocal(&p);
        for (int i = app_nbuttons - 1; i >= 0; i--) {
            const struct app_button *b = &app_buttons[i];
            if (b->off || p.h < b->x || p.h >= b->x + b->w || p.v < b->y || p.v >= b->y + b->h)
                continue;
            bool in = true;
            app_down = i;
            app_dirty = true;
            app_present();
            while (StillDown()) {
                SetPort(app_win);
                GetMouse(&p);
                bool now = p.h >= b->x && p.h < b->x + b->w && p.v >= b->y && p.v < b->y + b->h;
                if (now != in) {
                    in = now;
                    app_down = in ? i : -1;
                    app_dirty = true;
                    app_present();
                }
            }
            app_down = -1;
            app_dirty = true;
            if (in)
                app->button(b->id);
            return;
        }
        if (app->press)
            app->press(p.h, p.v, clicks, e->modifiers);
        if (!app->drag && !app->release)
            break;
        Point was = p;
        uint32_t t = 0;
        while (StillDown()) {
            SetPort(app_win);
            GetMouse(&p);
            if (app->drag && (p.h != was.h || p.v != was.v))
                app->drag(p.h, p.v);
            was = p;
            if (app->tick && app->period && TickCount() - t >= (uint32_t)app->period) {
                t = TickCount();
                app->tick();
            }
            if (app_dirty)
                app_present();
        }
        SetPort(app_win);
        GetMouse(&p);
        if (app->release)
            app->release(p.h, p.v);
        break;
    }
    }
}

static int app_run(struct app *a)
{
    app = a;
    Handle mbar = GetNewMBar(128);
    if (!mbar)
        return 1;
    SetMenuBar(mbar);
    DrawMenuBar();
    InitCursor();
    AEInstallEventHandler(kCoreEventClass, kAEOpenApplication, app_on_start, 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEOpenDocuments, app_on_open, 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEQuitApplication, app_on_quit, 0, false);
    cv_seed ^= TickCount() * 2654435761u;
    if (!cv_seed)
        cv_seed = 1;
    if (!cv_new(&app_canvas, a->w, a->h) || !(app_win = GetNewCWindow(128, 0, kFirstWindowOfClass))) {
        SysBeep(10);
        return 1;
    }
    SetPort(app_win);
    if (a->start)
        a->start();
    cv_use(&app_canvas);
    ShowWindow(app_win);
    SelectWindow(app_win);
    uint32_t last = TickCount();
    for (;;) {
        if (app_quit) {
            if (!a->close || a->close())
                break;
            app_quit = false;
        }
        EventRecord e;
        uint32_t gone = TickCount() - last, wait = !a->period ? 30 : gone >= (uint32_t)a->period ? 0 : (uint32_t)a->period - gone;
        bool ev = WaitNextEvent(everyEvent, &e, MAX(wait, 1u), 0);
        int turned = a->wheel ? NFTakeWheel(0) : 0;
        if (turned) {
            SetPort(app_win);
            Point p;
            GetMouse(&p);
            a->wheel(p.h, p.v, turned);
        }
        if (a->tick && a->period && TickCount() - last >= (uint32_t)a->period) {
            last = TickCount();
            if (a->background || app_win == FrontWindow())
                a->tick();
        }
        if (app_dirty)
            app_present();
        if (!ev || (a->event && a->event(&e)))
            continue;
        switch (e.what) {
        case mouseDown:
            app_mouse(&e);
            break;
        case keyDown:
        case autoKey:
            if (e.modifiers & cmdKey) {
                if (a->menus)
                    a->menus();
                app_command(MenuKey((int16_t)(e.message & charCodeMask)));
            } else if (a->key) {
                a->key((int)(e.message & charCodeMask), (int)(e.message >> 8 & 0xff), e.modifiers);
            }
            break;
        case updateEvt:
            SetPort(app_win);
            BeginUpdate(app_win);
            app_present();
            EndUpdate(app_win);
            break;
        case kHighLevelEvent:
            AEProcessAppleEvent(&e);
            break;
        }
    }
    for (int i = 0; i < 4; i++)
        if (app_chan[i])
            SndDisposeChannel(app_chan[i], true);
    DisposeWindow(app_win);
    NFDisposeGWorld(app_canvas.gw);
    return 0;
}
