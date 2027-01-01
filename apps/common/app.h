#pragma once
/*
 * One window, one picture, one event loop: what Ninefold's newer programs
 * share (0.80; original code; docs/NATIVE.md). A program fills in a
 * struct app and calls app_run. Its window is 'WIND' 128 with a canvas
 * the same size; app_dirty asks for `draw`.
 */
#include "ninefold.h"
#include "apps/common/canvas.h"
#ifdef THIS_GAME                        /* it has trophies (2.0) */
#include "apps/common/trophies.h"
#endif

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
    int fit;                            /* what a change of the window's size does (1.6): below */
    int minw, minh;                     /* FIT_FLOW: no smaller than this */
    void (*resized)(void);              /* FIT_FLOW: w, h and the canvas are new; put things where they go */
    bool own_full;                      /* it has a full screen of its own */
    void (*fill)(bool on);              /* and this is what shows it (2.0) */
};
/* The picture enlarged with its shape kept; or a canvas as big as the
 * window, laid out again by the program; or a window of one size only. */
enum { FIT_SCALE, FIT_FLOW, FIT_FIXED };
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
static bool app_period;                 /* buttons as they were before 2.0: for what should look its age */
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
static void app_put(int id, int x, int y) { struct app_button *b = app_button(id); if (b->id == id) b->x = x, b->y = y; }
static void app_pill(int x, int y, int w, int h, const char *label, bool down, bool off)
{
    int r = MIN(h / 2, 7);
    if (!off)
        cv_box(x, y + 1, w, h, r, 0xd2d3e0, 0xc2c3d4);
    cv_box(x, y, w, h, r, off ? 0xd6d7e2 : 0xbcbed4, off ? 0xd6d7e2 : 0xaeb0c8);
    cv_box(x + 1, y + 1, w - 2, h - 2, r - 1, down ? 0x7a66e4 : off ? 0xf4f4f9 : 0xffffff, down ? 0x5a46cc : off ? 0xf0f0f6 : 0xeeeef6);
    if (label)
        cv_centre(x + w / 2, y + h / 2 + 4, label, down ? 0xffffff : off ? 0xa4a5b6 : 0x1c1c24);
}
static void app_draw_buttons(void)
{
    cv_font(kFontSans, 12, 0);
    for (int i = 0; i < app_nbuttons; i++) {
        const struct app_button *b = &app_buttons[i];
        bool down = app_down == i;
        uint32_t ink = b->off ? 0x9a9aa2 : 0x1c1c24;
        if (b->kind == B_PUSH) {
            if (!app_period) {              /* 2.0: as the system's own, white with a fine line */
                app_pill(b->x, b->y, b->w, b->h, b->label, down, b->off);
                continue;
            }
            cv_box(b->x, b->y, b->w, b->h, 5, b->off ? 0xa0a0a8 : 0x3a3a44, b->off ? 0xa0a0a8 : 0x24242c);
            cv_box(b->x + 1, b->y + 1, b->w - 2, b->h - 2, 4, down ? 0x8a8a96 : 0xffffff, down ? 0xb0b0ba : 0xb8b8c2);
            cv_box(b->x + 2, b->y + 2, b->w - 4, b->h - 4, 3, down ? 0x9a9aa6 : 0xf0f0f4, down ? 0xa6a6b0 : 0xd4d4dc);
            cv_centre(b->x + b->w / 2, b->y + b->h / 2 + 4, b->label, ink);
            continue;
        }
        int y = b->y + b->h / 2 - 6;
        if (!app_period) {
            bool lit = b->on && !b->off;
            uint32_t line = b->off ? 0xd0d1de : lit ? 0x4a36bc : 0x9c9eb8, in = b->off ? 0xf0f0f6 : lit ? 0x7a66e4 : down ? 0xdcd8f6 : 0xffffff;
            int r = b->kind == B_CHECK ? 3 : 6;
            uint32_t mark = b->off ? 0xa8a9ba : 0xffffff;
            cv_box(b->x, y, 13, 13, r, line, line), cv_box(b->x + 1, y + 1, 11, 11, r - 1, in, lit ? 0x5a46cc : in);
            if (b->on && b->kind == B_CHECK)
                cv_stroke(b->x + 3, y + 6, b->x + 5, y + 9, 28, mark), cv_stroke(b->x + 5, y + 9, b->x + 10, y + 3, 28, mark);
            else if (b->on)
                cv_disc(b->x + 6, y + 6, 2, mark, mark);
            cv_text(b->x + 19, y + 10, b->label, ink);
            continue;
        }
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
    if (app_period) {
        cv_rect(x, y, w, h, active ? 0x3a3a9a : 0x6a6a74);
        cv_rect(x + 1, y + 1, w - 2, h - 2, 0xffffff);
    } else {
        cv_box(x, y, w, h, 4, active ? 0x6a54e0 : 0xb4b6cc, active ? 0x6a54e0 : 0xc4c6d8);
        cv_box(x + 1, y + 1, w - 2, h - 2, 3, 0xffffff, 0xffffff);
    }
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

/* ---- the window, of whatever size it is dragged to (1.6) ---- */
static Rect app_at;                     /* where in the window the picture is */
static bool app_filling;                /* it fills the screen; the menu bar is away */
static uint32_t app_hint;               /* until then: how to come back */
static bool app_same(void) { return app_at.right - app_at.left == app->w && app_at.bottom - app_at.top == app->h; }
static void app_place(void)             /* after the window's size has changed */
{
    Rect p;
    SetPort(app_win);
    GetPortRect(&p);
    int ww = p.right - p.left, wh = p.bottom - p.top, w = app->w, h = app->h;
    if (app->fit == FIT_SCALE && (ww != w || wh != h)) {
        w = ww, h = (ww * app->h + app->w / 2) / app->w;
        if (h > wh)
            h = wh, w = MIN((wh * app->w + app->h / 2) / app->h, ww);
    }
    int x = MAX((ww - w) / 2, 0), y = MAX((wh - h) / 2, 0);
    app_at = (Rect){ (int16_t)y, (int16_t)x, (int16_t)(y + h), (int16_t)(x + w) };
    app_dirty = true;
}
static void app_to_picture(Point *p)
{
    int w = MAX(app_at.right - app_at.left, 1), h = MAX(app_at.bottom - app_at.top, 1), x = p->h - app_at.left, y = p->v - app_at.top;
    if (w != app->w)
        x = (x < 0 ? x - w : x) * app->w / w;
    if (h != app->h)
        y = (y < 0 ? y - h : y) * app->h / h;
    p->h = (int16_t)x, p->v = (int16_t)y;
}
static bool app_port(void)
{
    GrafPtr g;
    GetPort(&g);
    return g == app_win && app_at.right;
}
/* A program knows only its picture: these take the place of the Toolbox's. */
static void app_get_mouse(Point *p)
{
    GetMouse(p);
    if (app_port())
        app_to_picture(p);
}
static void app_to_local(Point *p)
{
    GlobalToLocal(p);
    if (app_port())
        app_to_picture(p);
}
static void app_to_global(Point *p)
{
    if (app_port()) {
        p->h = (int16_t)(app_at.left + p->h * (app_at.right - app_at.left) / app->w);
        p->v = (int16_t)(app_at.top + p->v * (app_at.bottom - app_at.top) / app->h);
    }
    LocalToGlobal(p);
}

/* The picture enlarged or reduced: between two of its dots the colours are
 * mixed over one dot of the screen only, so the edges stay sharp and no dot
 * comes out wider than its neighbour. A strip at a time. */
enum { APP_STRIP = 32, APP_WIDE = 4096 };
static struct canvas app_strip;
static void app_step(int i, int from, int to, int *at, int *mix)
{
    int f = (int)(((2 * (int64_t)i + 1) * from * 128) / to) - 128, t = f & 255;
    *at = f >> 8;
    if (to > from)
        t = (t - 128) * to / from + 128;
    *mix = t < 0 ? 0 : t > 256 ? 256 : t;
    if (*at < 0)
        *at = 0, *mix = 0;
    if (*at >= from - 1)
        *at = from - 1, *mix = 0;
}
static uint32_t app_blend(uint32_t a, uint32_t b, uint32_t t)
{
    a >>= 8, b >>= 8;
    uint32_t rb = ((a & 0xff00ff) * (256 - t) + (b & 0xff00ff) * t) >> 8 & 0xff00ff;
    uint32_t g = ((a & 0xff00) * (256 - t) + (b & 0xff00) * t) >> 8 & 0xff00;
    return (rb | g) << 8;
}
static bool app_enlarge(void)
{
    static uint16_t col[APP_WIDE], mix[APP_WIDE];
    static uint32_t row[2][APP_WIDE];
    static int made_w, made_from;
    int w = app_at.right - app_at.left, h = app_at.bottom - app_at.top, has[2] = { -1, -1 };
    if (w > APP_WIDE || w < 1 || h < 1)
        return false;
    if (!app_strip.gw || app_strip.w != w) {
        struct canvas *was = cv;
        if (app_strip.gw)
            NFDisposeGWorld(app_strip.gw);
        app_strip.gw = 0;
        bool ok = cv_new(&app_strip, w, APP_STRIP);
        cv_use(was ? was : &app_canvas);
        if (!ok)
            return false;
    }
    if (made_w != w || made_from != app->w) {
        for (int i = 0; i < w; i++) {
            int a, m;
            app_step(i, app->w, w, &a, &m);
            col[i] = (uint16_t)a, mix[i] = (uint16_t)m;
        }
        made_w = w, made_from = app->w;
    }
    for (int y0 = 0; y0 < h; y0 += APP_STRIP) {
        int n = MIN(APP_STRIP, h - y0);
        const uint32_t *from = (const uint32_t *)(const void *)Gn(rd32(rd32(GetGWorldPixMap(app_canvas.gw))), (uint32_t)(app_canvas.w * app_canvas.h * 4));
        uint32_t *to = (uint32_t *)(void *)Gn(rd32(rd32(GetGWorldPixMap(app_strip.gw))), (uint32_t)(w * APP_STRIP * 4));
        for (int y = 0; y < n; y++, to += w) {
            int at, m;
            app_step(y0 + y, app->h, h, &at, &m);
            for (int k = 0; k < 2; k++) {       /* the two rows it lies between, each widened once */
                int r = at + k;
                if ((k && !m) || has[r & 1] == r)
                    continue;
                const uint32_t *s = from + r * app->w;
                uint32_t *d = row[r & 1];
                for (int i = 0; i < w; i++)
                    d[i] = !mix[i] ? s[col[i]] : mix[i] == 256 ? s[col[i] + 1] : app_blend(s[col[i]], s[col[i] + 1], mix[i]);
                has[r & 1] = r;
            }
            const uint32_t *a = row[at & 1], *b = row[(at + 1) & 1];
            if (!m)
                memcpy(to, a, (size_t)w * 4);
            else if (m == 256)
                memcpy(to, b, (size_t)w * 4);
            else
                for (int i = 0; i < w; i++)
                    to[i] = app_blend(a[i], b[i], (uint32_t)m);
        }
        Rect f = { 0, 0, (int16_t)n, (int16_t)w };
        Rect t = { (int16_t)(app_at.top + y0), app_at.left, (int16_t)(app_at.top + y0 + n), app_at.right };
        cv_show(&app_strip, &f, &t);
    }
    return true;
}
/* The canvas to the window, as it is: `part` of it, or 0 for all. */
static void app_copy(const Rect *part)
{
    Rect all = { 0, 0, (int16_t)app->h, (int16_t)app->w }, p;
    SetPort(app_win);
    if (app_same()) {
        Rect f = part ? *part : all, t = f;
        t.left += app_at.left, t.right += app_at.left, t.top += app_at.top, t.bottom += app_at.top;
        cv_show(&app_canvas, &f, &t);
    } else if (!app_enlarge()) {
        cv_show(&app_canvas, &all, &app_at);
    }
    GetPortRect(&p);
    if (part || (!app_at.left && !app_at.top && app_at.right >= p.right && app_at.bottom >= p.bottom))
        return;
    RGBColor black = { 0, 0, 0 };
    RGBForeColor(&black);
    Rect bar[4] = { { 0, 0, app_at.top, p.right }, { app_at.bottom, 0, p.bottom, p.right },
                    { app_at.top, 0, app_at.bottom, app_at.left }, { app_at.top, app_at.right, app_at.bottom, p.right } };
    for (int i = 0; i < 4; i++)
        if (bar[i].bottom > bar[i].top && bar[i].right > bar[i].left)
            PaintRect(&bar[i]);
}
static int app_full_key;                /* the letter that fills the screen, or 0 */
static void app_extras(void)            /* on the picture, over what the program painted */
{
    if (app->fit != FIT_FIXED && !app_filling)      /* the corner to pull at */
        for (int i = 0; i < 3; i++)
            for (int k = 0; k < 4 + i * 4; k++) {
                int x = app->w - 3 - k, y = app->h - 3 - (3 + i * 4) + k;
                cv_set(x, y, 0x585868), cv_set(x, y + 1, 0xf4f4fa);
            }
    if (app_hint && app_filling) {
        const char *t = app_full_key ? "Command-F to leave the full screen. The menus are at the very top." : "The menus are at the very top of the screen.";
        cv_font(kFontSans, 12, 0);
        int w = cv_width(t) + 32, x = (app->w - w) / 2, y = app->h - 54;
        cv_box(x, y, w, 30, 9, 0x101018, 0x101018);
        cv_centre(app->w / 2, y + 19, t, 0xffffff);
    }
}
static void app_present(void)
{
    if (app_dirty) {
        app_dirty = false;
        cv_use(&app_canvas);
        app->draw();
        cv_use(&app_canvas);
        app_extras();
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
        app_copy(0);
    }
    if (app->redrawn)
        app->redrawn();
}

static void app_screen(Rect *r)
{
    GrafPtr wm, save;
    GetPort(&save);
    GetWMgrPort(&wm);
    SetPort(wm);
    GetPortRect(r);
    SetPort(save);
}
static void app_window_is(Rect *r)      /* its content, on the screen */
{
    Point p = { 0, 0 };
    SetPort(app_win);
    LocalToGlobal(&p);
    GetPortRect(r);
    *r = (Rect){ p.v, p.h, (int16_t)(p.v + r->bottom - r->top), (int16_t)(p.h + r->right - r->left) };
}
/* The window put at `to`. A program that lays itself out gets a canvas to
 * match; if there is no memory for one, everything stays as it was. */
static bool app_window_to(const Rect *to)
{
    int w = to->right - to->left, h = to->bottom - to->top;
    if (app->fit == FIT_FLOW && (w != app->w || h != app->h)) {
        NFDisposeGWorld(app_canvas.gw);         /* its room is wanted; and if that isn't enough, it is there still */
        if (!cv_new(&app_canvas, w, h)) {
            if (!cv_new(&app_canvas, app->w, app->h))
                ExitToShell();
            app_dirty = true;
            SysBeep(10);
            return false;
        }
        app->w = w, app->h = h;
        cv_rect(0, 0, w, h, 0xffffff);
        if (app->resized)
            app->resized();
    }
    MoveWindow(app_win, to->left, to->top, false);
    SizeWindow(app_win, (int16_t)w, (int16_t)h, true);
    app_place();
    Rect p;
    GetPortRect(&p);
    InvalRect(&p);
    return true;
}
static int app_w0, app_h0;              /* the size it was made for */
static Rect app_was, app_unzoomed;
static void app_fill_screen(bool on)
{
    Rect r;
    if (on == app_filling || app->fit == FIT_FIXED || app->own_full)
        return;
    if (on) {
        app_window_is(&app_was);
        app_screen(&r);
        HideMenuBar();
        if (!app_window_to(&r)) {
            ShowMenuBar();
            return;
        }
        app_filling = true;
        app_hint = TickCount() + 240;
    } else {
        app_filling = false;
        app_hint = 0;
        app_window_to(&app_was);
        ShowMenuBar();
        DrawMenuBar();
    }
    app_dirty = true;
}
#ifdef THIS_GAME
static void app_from_sofa(void)         /* opened from the Games Room: the whole screen from the start (2.0) */
{
    static bool asked;
    if (asked || FrontWindow() != app_win)
        return;
    asked = true;
    if (!NFFromGamesRoom() || app_filling)
        return;
    if (!app->own_full)
        app_fill_screen(true);
    else if (app->fill)
        app->fill(true);
}
#endif
static void app_shape(int *w, int *h, int was_w, int was_h)     /* a size asked for, made one it can have */
{
    if (app->fit == FIT_FLOW) {
        *w = MAX(*w, MIN(app->minw ? app->minw : app_w0 * 2 / 3, app_w0)), *h = MAX(*h, MIN(app->minh ? app->minh : app_h0 * 2 / 3, app_h0));
        return;
    }
    /* the side that was pulled further says how big; the other goes with it */
    int by_w = ABS(*w - was_w) * was_h, by_h = ABS(*h - was_h) * was_w;
    int k = by_w >= by_h ? *w * 1000 / app->w : *h * 1000 / app->h;
    k = MAX(k, 500);
    *w = (app->w * k + 500) / 1000, *h = (app->h * k + 500) / 1000;
    if (ABS(*w - app->w) < 14)          /* near its own size, exactly its own size */
        *w = app->w, *h = app->h;
}
static void app_grow(Point where)
{
    Rect r, lim = { 100, 150, 4000, APP_WIDE };
    app_window_is(&r);
    if (app->fit == FIT_FLOW)
        lim.top = (int16_t)MIN(app->minh ? app->minh : app_h0 * 2 / 3, app_h0), lim.left = (int16_t)MIN(app->minw ? app->minw : app_w0 * 2 / 3, app_w0);
    int32_t sz = GrowWindow(app_win, where, &lim);
    if (!sz)
        return;
    int w = sz & 0xffff, h = sz >> 16 & 0xffff;
    app_shape(&w, &h, r.right - r.left, r.bottom - r.top);
    r.right = (int16_t)(r.left + w), r.bottom = (int16_t)(r.top + h);
    app_window_to(&r);
}
/* On a screen with fewer lines than the window has (1280 x 720): as much
 * of it as fits below the menu bar. */
static void app_fit_screen(void)
{
    Rect s, r;
    app_screen(&s);
    app_window_is(&r);
    int most = s.bottom - 4 - r.top, w = r.right - r.left;
    if (r.bottom - r.top <= most || most < 200 || app->fit == FIT_FIXED)
        return;
    if (app->fit == FIT_SCALE) {
        int to = most * app->w / app->h;
        r.left = (int16_t)(r.left + (w - to) / 2), r.right = (int16_t)(r.left + to);
    }
    r.bottom = (int16_t)(r.top + most);
    app_window_to(&r);
}
static void app_zoom(void)              /* as big as fits below the menu bar, and back */
{
    Rect s, r, to;
    app_screen(&s);
    app_window_is(&r);
    int top = 24 + 22, most_w = s.right - 16, most_h = s.bottom - top - 10, w = most_w, h = most_h;
    if (app->fit == FIT_SCALE) {
        h = w * app->h / app->w;
        if (h > most_h)
            h = most_h, w = h * app->w / app->h;
    }
    to = (Rect){ (int16_t)top, (int16_t)((s.right - w) / 2), (int16_t)(top + h), (int16_t)((s.right - w) / 2 + w) };
    if (ABS(r.right - r.left - w) < 3 && ABS(r.bottom - r.top - h) < 3) {       /* it is: back */
        if (app_unzoomed.right)
            to = app_unzoomed;
        else
            to.left = (int16_t)((s.right - app_w0) / 2), to.right = (int16_t)(to.left + app_w0), to.bottom = (int16_t)(to.top + app_h0);
    } else {
        app_unzoomed = r;
    }
    app_window_to(&to);
}
/* A Window menu after the program's own: nothing for it to do itself. */
enum { APP_WINDOW_MENU = 190, APP_FULL = 1, APP_ZOOM, APP_NORMAL };
static void app_window_menu(void)
{
    uint8_t t[64];
    if (app->fit == FIT_FIXED)
        return;
    app_full_key = app->own_full ? 0 : 'F';
    for (int id = 129; GetMenuHandle((int16_t)id); id++) {
        MenuHandle m = GetMenuHandle((int16_t)id);
        for (int i = 1; i <= CountMenuItems(m); i++) {
            int16_t c = 0;
            GetItemCmd(m, (int16_t)i, &c);
            if (c == 'F' || c == 'f')
                app_full_key = 0;
        }
    }
    MenuHandle m = NewMenu(APP_WINDOW_MENU, nf_pstr(t, "Window"));
    if (!m)
        return;
    AppendMenu(m, nf_pstr(t, app->own_full ? "(Full Screen" : app_full_key ? "Full Screen/F" : "Full Screen"));
    AppendMenu(m, nf_pstr(t, "As Big as Fits"));
    AppendMenu(m, nf_pstr(t, "Normal Size"));
    if (app->own_full)
        DeleteMenuItem(m, 1);
    InsertMenu(m, 0);
}
static void app_window_command(int item)
{
    Rect r;
    item += app->own_full;
    if (item == APP_FULL) {
        app_fill_screen(!app_filling);
        return;
    }
    app_fill_screen(false);
    if (item == APP_ZOOM) {
        app_zoom();
    } else if (item == APP_NORMAL) {
        app_window_is(&r);
        r.right = (int16_t)(r.left + app_w0), r.bottom = (int16_t)(r.top + app_h0);
        app_window_to(&r);
    }
}
/* With the screen filled: the menu bar comes down when the pointer goes to
 * the very top, and goes when it leaves. */
static void app_watch_top(void)
{
    Point p = { 0, 0 };
    if (!app_filling)
        return;
    if (app_hint && (int32_t)(TickCount() - app_hint) > 0)
        app_hint = 0, app_dirty = true;
    if (app_win != FrontWindow())
        return;
    SetPort(app_win);
    GetMouse(&p);
    if (p.v <= 1 && !IsMenuBarVisible()) {
        ShowMenuBar();
    } else if (p.v > 26 && IsMenuBarVisible()) {
        HideMenuBar();
        app_dirty = true;
    }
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
    if (menu == APP_WINDOW_MENU)
        app_window_command(item);
    else if (menu == 128 && item == 1)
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
    int part = FindWindow(e->where, &w);
    if (app_filling && ((part == inMenuBar && !IsMenuBarVisible()) || (w == app_win && part != inMenuBar)))
        part = inContent, w = app_win;
    switch (part) {
    case inGrow:
        if (w == app_win && app->fit != FIT_FIXED)
            app_grow(e->where);
        break;
    case inZoomIn:
    case inZoomOut:
        if (TrackBox(w, e->where, (int16_t)part))
            app_zoom();
        break;
    case inMenuBar:
        if (app->menus)
            app->menus();
        app_command(MenuSelect(e->where));
        break;
    case inDrag: {
        Rect limit = { 24, 4, 3000, 4000 };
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
        app_to_local(&p);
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
                app_get_mouse(&p);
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
            app_get_mouse(&p);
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
        app_get_mouse(&p);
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
    app_w0 = a->w, app_h0 = a->h;
    app_place();
    app_fit_screen();
    app_window_menu();
    DrawMenuBar();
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
        uint32_t gone = TickCount() - last, wait = !a->period ? (app_filling ? 6 : 30) : gone >= (uint32_t)a->period ? 0 : (uint32_t)a->period - gone;
        bool ev = WaitNextEvent(everyEvent, &e, MAX(wait, 1u), 0);
        int turned = a->wheel ? NFTakeWheel(0) : 0;
        if (turned) {
            SetPort(app_win);
            Point p;
            app_get_mouse(&p);
            a->wheel(p.h, p.v, turned);
        }
#ifdef THIS_GAME
        app_from_sofa();
#endif
        if (a->tick && a->period && TickCount() - last >= (uint32_t)a->period) {
            last = TickCount();
            if (a->background || app_win == FrontWindow() || (app_fullwin && app_fullwin == FrontWindow()))
                a->tick();
        }
        app_watch_top();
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
    if (app_filling)
        ShowMenuBar();
    DisposeWindow(app_win);
    NFDisposeGWorld(app_canvas.gw);
    return 0;
}
#define GetMouse app_get_mouse
#define GlobalToLocal app_to_local
#define LocalToGlobal app_to_global
