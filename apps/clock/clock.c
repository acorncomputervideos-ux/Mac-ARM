/*
 * Clock - a native Ninefold application (original code; docs/APPS.md).
 *
 * An analog clock face with the time and date under it, and an alarm.
 * The face is drawn into an offscreen GWorld and copied to the window
 * once a second, so it does not flicker. When the alarm time comes the
 * Clock beeps, comes forward and says so; it rings while the Clock is
 * open. The alarm is kept in a small preferences file ("Clock
 * Preferences", in the ninefold folder when it can find it, otherwise
 * beside the application). The time itself is set in the Date & Time
 * control panel.
 */
#include "ninefold.h"

enum { MBAR_ID = 128, WIND_ID = 128, ALRT_ABOUT = 128, ALRT_ALARM = 129 };
enum { M_APPLE = 128, M_FILE = 129, M_EDIT = 130, M_CLOCK = 131 };
enum { I_ABOUT = 1 };
enum { I_CLOSE = 1, I_QUIT = 3 };
enum { I_COPY = 4 };
enum { I_SECONDS = 1, I_24H = 2, I_ALARM_ON = 4 };
#define TEXT_TYPE 0x54455854u               /* 'TEXT' */
#define PREF_TYPE 0x70726566u               /* 'pref' */
#define CLOCK_SIG 0x4e66436cu               /* 'NfCl' */

#define W 260
#define FACE 220
#define FACE_L ((W - FACE) / 2)
#define FACE_T 12
#define BAND_T (FACE_T + FACE + 6)
#define RULE_T (BAND_T + 46)
#define ALARM_T (RULE_T + 10)
#define H (ALARM_T + 32)

static const int16_t sin60[60] = {          /* sin(i * 6 degrees) * 1024 */
    0, 107, 213, 316, 416, 512, 602, 685, 761, 828, 887, 935, 974, 1002, 1018, 1024, 1018, 1002, 974,
    935, 887, 828, 761, 685, 602, 512, 416, 316, 213, 107, 0, -107, -213, -316, -416, -512, -602,
    -685, -761, -828, -887, -935, -974, -1002, -1018, -1024, -1018, -1002, -974, -935, -887, -828,
    -761, -685, -602, -512, -416, -316, -213, -107,
};

static const char *const months[12] = {
    "January", "February", "March", "April", "May", "June", "July", "August", "September",
    "October", "November", "December",
};
static const char *const days[7] = {
    "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday",
};

/* The preferences, as they are in the file. */
static struct prefs {
    uint8_t version, alarm_on, alarm_h, alarm_m, seconds, h24, pad[2];
} prefs = { 1, 0, 7, 0, 1, 0, { 0, 0 } };

static WindowPtr win;
static GWorldPtr face;
static ControlHandle alarm_box, hour_btn, min_btn;
static uint32_t last_drawn = 0xffffffff, rang_at;
static bool quitting;

/* ---- the preferences file ---- */
static bool prefs_spec(FSSpec *spec)
{
    OSErr e = FSMakeFSSpec(0, 0, (const uint8_t *)"\x1c" "::ninefold:Clock Preferences", spec);
    if (e == noErr || e == fnfErr)
        return true;
    e = FSMakeFSSpec(0, 0, (const uint8_t *)"\x11" "Clock Preferences", spec);
    return e == noErr || e == fnfErr;
}

static void load_prefs(void)
{
    FSSpec spec;
    int16_t ref;
    if (!prefs_spec(&spec) || FSpOpenDF(&spec, fsRdPerm, &ref) != noErr)
        return;
    struct prefs p;
    int32_t n = (int32_t)sizeof p;
    if (FSRead(ref, &n, &p) == noErr && n == (int32_t)sizeof p && p.version == 1) {
        prefs = p;
        prefs.alarm_h %= 24;
        prefs.alarm_m %= 60;
    }
    FSClose(ref);
}

static void save_prefs(void)
{
    FSSpec spec;
    int16_t ref;
    if (!prefs_spec(&spec))
        return;
    OSErr e = FSpCreate(&spec, CLOCK_SIG, PREF_TYPE, smSystemScript);
    if (e != noErr && e != dupFNErr)
        return;
    if (FSpOpenDF(&spec, fsRdWrPerm, &ref) != noErr)
        return;
    int32_t n = (int32_t)sizeof prefs;
    FSWrite(ref, &n, &prefs);
    SetEOF(ref, (int32_t)sizeof prefs);
    FSClose(ref);
}

/* ---- text ---- */
static void format_time(int h, int m, int s, bool with_seconds, char *out, int cap)
{
    if (prefs.h24) {
        if (with_seconds)
            ksnprintf(out, (size_t)cap, "%02d:%02d:%02d", h, m, s);
        else
            ksnprintf(out, (size_t)cap, "%02d:%02d", h, m);
        return;
    }
    int h12 = h % 12 ? h % 12 : 12;
    if (with_seconds)
        ksnprintf(out, (size_t)cap, "%d:%02d:%02d %s", h12, m, s, h < 12 ? "AM" : "PM");
    else
        ksnprintf(out, (size_t)cap, "%d:%02d %s", h12, m, h < 12 ? "AM" : "PM");
}

static void format_date(const DateTimeRec *d, char *out, int cap)
{
    ksnprintf(out, (size_t)cap, "%s, %d %s %d", days[(d->dayOfWeek + 6) % 7], d->day,
              months[(d->month + 11) % 12], d->year);
}

/* ---- drawing ---- */
static void rgb(uint32_t c)
{
    RGBColor r = { (uint16_t)((c >> 16 & 0xff) * 0x101), (uint16_t)((c >> 8 & 0xff) * 0x101),
                   (uint16_t)((c & 0xff) * 0x101) };
    RGBForeColor(&r);
}

static void rgb_back(uint32_t c)
{
    RGBColor r = { (uint16_t)((c >> 16 & 0xff) * 0x101), (uint16_t)((c >> 8 & 0xff) * 0x101),
                   (uint16_t)((c & 0xff) * 0x101) };
    RGBBackColor(&r);
}

static void text_at(int h, int v, const char *s)
{
    MoveTo((int16_t)h, (int16_t)v);
    DrawText(s, 0, (int16_t)strlen(s));
}

static int text_width(const char *s) { return TextWidth(s, 0, (int16_t)strlen(s)); }

static void text_centered(int l, int r, int v, const char *s)
{
    text_at((l + r - text_width(s)) / 2, v, s);
}

static Rect rect(int l, int t, int r, int b)
{
    Rect x;
    SetRect(&x, (int16_t)l, (int16_t)t, (int16_t)r, (int16_t)b);
    return x;
}

/* A hand at pos (0..59, in minutes of the dial), len long. */
static void hand(int c, int pos, int len, int tail, int width, uint32_t colour)
{
    int sx = sin60[pos % 60], cy = sin60[(pos + 15) % 60];
    rgb(colour);
    PenSize((int16_t)width, (int16_t)width);
    int o = width / 2;
    MoveTo((int16_t)(c - sx * tail / 1024 - o), (int16_t)(c + cy * tail / 1024 - o));
    LineTo((int16_t)(c + sx * len / 1024 - o), (int16_t)(c - cy * len / 1024 - o));
    PenSize(1, 1);
}

static void draw_face(const DateTimeRec *d)
{
    if (!face)
        return;
    GrafPtr save;
    GetPort(&save);
    SetPort(face);
    Rect all = rect(0, 0, FACE, FACE);
    rgb(0xdddddd);
    PaintRect(&all);
    Rect rim = rect(2, 2, FACE - 2, FACE - 2);
    rgb(0x9aa4b4);                          /* a soft shadow under the rim */
    OffsetRect(&rim, 0, 2);
    PaintOval(&rim);
    OffsetRect(&rim, 0, -2);
    rgb(0x3d4f73);
    PaintOval(&rim);
    InsetRect(&rim, 7, 7);
    rgb(0xfdfcf6);
    PaintOval(&rim);
    int c = FACE / 2, r = c - 16;
    for (int i = 0; i < 60; i++) {          /* minute and hour marks */
        int in = i % 5 ? r - 4 : r - 12;
        int x0 = c + sin60[i] * in / 1024, y0 = c - sin60[(i + 15) % 60] * in / 1024;
        int x1 = c + sin60[i] * r / 1024, y1 = c - sin60[(i + 15) % 60] * r / 1024;
        rgb(i % 5 ? 0x8a8a8a : 0x222222);
        PenSize(i % 5 ? 1 : 2, i % 5 ? 1 : 2);
        MoveTo((int16_t)x0, (int16_t)y0);
        LineTo((int16_t)x1, (int16_t)y1);
    }
    PenSize(1, 1);
    TextFont(kFontSans);
    TextSize(12);
    TextFace(bold);
    rgb(0x222222);
    for (int h = 1; h <= 12; h++) {
        char s[4];
        ksnprintf(s, sizeof s, "%d", h);
        int in = r - 26, i = h * 5 % 60;
        int x = c + sin60[i] * in / 1024, y = c - sin60[(i + 15) % 60] * in / 1024;
        text_at(x - text_width(s) / 2, y + 5, s);
    }
    TextFace(normal);
    TextSize(9);
    rgb(0x8a8a8a);
    text_centered(0, FACE, c + 40, "NINEFOLD");
    if (prefs.alarm_on) {                   /* the alarm's own small hand, in gold */
        hand(c, prefs.alarm_h % 12 * 5 + prefs.alarm_m / 12, r * 40 / 100, 0, 2, 0xd4a017);
    }
    hand(c, d->hour % 12 * 5 + d->minute / 12, r * 52 / 100, 10, 6, 0x222222);
    hand(c, d->minute, r * 80 / 100, 12, 4, 0x222222);
    if (prefs.seconds)
        hand(c, d->second, r * 88 / 100, 18, 1, 0xcc2222);
    Rect hub = rect(c - 5, c - 5, c + 6, c + 6);
    rgb(0xcc2222);
    PaintOval(&hub);
    hub = rect(c - 2, c - 2, c + 3, c + 3);
    rgb(0x222222);
    PaintOval(&hub);
    rgb(0x000000);
    SetPort(save);
}

static void copy_face(void)
{
    if (!face)
        return;
    Rect src = rect(0, 0, FACE, FACE), dst = src;
    OffsetRect(&dst, FACE_L, FACE_T);
    rgb(0x000000);
    rgb_back(0xffffff);
    CopyBits(face + gpPortBits, win + gpPortBits, &src, &dst, srcCopy, 0);
    rgb_back(0xdddddd);
}

static void draw_band(const DateTimeRec *d)
{
    Rect band = rect(0, BAND_T, W, RULE_T - 2);
    rgb(0xdddddd);
    PaintRect(&band);
    char s[48];
    format_time(d->hour, d->minute, d->second, true, s, sizeof s);
    TextFont(kFontSans);
    TextSize(14);
    TextFace(bold);
    rgb(0x000000);
    text_centered(0, W, BAND_T + 18, s);
    TextFace(normal);
    TextSize(10);
    format_date(d, s, sizeof s);
    rgb(0x333333);
    text_centered(0, W, BAND_T + 36, s);
    rgb(0x000000);
}

static void draw_alarm_time(void)
{
    Rect t = rect(84, ALARM_T + 1, 148, ALARM_T + 21);
    rgb(0xffffff);
    PaintRect(&t);
    rgb(0x777777);
    FrameRect(&t);
    char s[24];
    format_time(prefs.alarm_h, prefs.alarm_m, 0, false, s, sizeof s);
    TextFont(kFontSans);
    TextSize(10);
    TextFace(normal);
    rgb(prefs.alarm_on ? 0x000000 : 0x999999);
    text_centered(t.left, t.right, t.top + 14, s);
    rgb(0x000000);
}

static void now_rec(uint32_t *now, DateTimeRec *d)
{
    GetDateTime(now);
    SecondsToDate(*now, d);
}

static void draw_all(void)
{
    Rect r;
    GetPortRect(&r);
    rgb(0xdddddd);
    PaintRect(&r);
    uint32_t now;
    DateTimeRec d;
    now_rec(&now, &d);
    draw_face(&d);
    copy_face();
    draw_band(&d);
    rgb(0x999999);
    MoveTo(10, RULE_T);
    LineTo(W - 10, RULE_T);
    rgb(0xffffff);
    MoveTo(10, RULE_T + 1);
    LineTo(W - 10, RULE_T + 1);
    rgb(0x000000);
    draw_alarm_time();
    DrawControls(win);
    last_drawn = now;
}

/* ---- the alarm ---- */
static void handle_event(EventRecord *e);

static void ring(const DateTimeRec *d)
{
    char t[24], m[80];
    uint8_t pm[81];
    format_time(d->hour, d->minute, 0, false, t, sizeof t);
    ksnprintf(m, sizeof m, "It's %s. This is the alarm you set in the Clock.", t);
    kprintf("Clock: alarm at %s\n", t);
    for (int i = 0; i < 3; i++)
        SysBeep(1);
    AEInteractWithUser(-1, NULL, NULL);     /* come forward if in the background */
    if (win)
        SelectWindow(win);
    EventRecord ev;
    while (GetNextEvent(activMask | updateMask, &ev))
        handle_event(&ev);
    ParamText(nf_pstr(pm, m), NULL, NULL, NULL);
    NoteAlert(ALRT_ALARM, NULL);
}

static void tick(void)
{
    uint32_t now;
    DateTimeRec d;
    now_rec(&now, &d);
    if (now == last_drawn)
        return;
    last_drawn = now;
    if (win) {
        GrafPtr save;
        GetPort(&save);
        SetPort(win);
        draw_face(&d);
        copy_face();
        draw_band(&d);
        SetPort(save);
    }
    uint32_t minute = now / 60;
    if (prefs.alarm_on && d.hour == prefs.alarm_h && d.minute == prefs.alarm_m && minute != rang_at) {
        rang_at = minute;
        ring(&d);
    }
}

static void alarm_changed(void)
{
    SetControlValue(alarm_box, prefs.alarm_on);
    draw_alarm_time();
    uint32_t now;
    DateTimeRec d;
    now_rec(&now, &d);
    draw_face(&d);
    copy_face();
    save_prefs();
}

/* ---- the window ---- */
static void open_window(void)
{
    win = GetNewCWindow(WIND_ID, 0, kFirstWindowOfClass);
    if (!win)
        return;
    SizeWindow(win, W, H, false);
    SetPort(win);
    rgb_back(0xdddddd);                     /* the controls erase to the window's grey */
    Rect fr = rect(0, 0, FACE, FACE);
    if (NewGWorld(&face, 32, &fr, 0, 0, 0) != noErr)
        face = 0;
    Rect b = rect(12, ALARM_T + 2, 80, ALARM_T + 20);
    alarm_box = NewControl(win, &b, (const uint8_t *)"\x05" "Alarm", true, prefs.alarm_on, 0, 1, checkBoxProc, 0);
    b = rect(156, ALARM_T + 1, 202, ALARM_T + 21);
    hour_btn = NewControl(win, &b, (const uint8_t *)"\x04" "Hour", true, 0, 0, 1, pushButProc, 0);
    b = rect(206, ALARM_T + 1, 250, ALARM_T + 21);
    min_btn = NewControl(win, &b, (const uint8_t *)"\x03" "Min", true, 0, 0, 1, pushButProc, 0);
    ShowWindow(win);
    SelectWindow(win);
}

static void quit(void)
{
    if (win)
        DisposeWindow(win);
    if (face)
        DisposeGWorld(face);
    win = 0;
    face = 0;
    quitting = true;
}

static void content_click(Point p, const EventRecord *e)
{
    ControlHandle c;
    if (!FindControl(p, win, &c) || !c || !TrackControl(c, p, NULL))
        return;
    bool back = (e->modifiers & (shiftKey | optionKey)) != 0;
    if (c == alarm_box) {
        prefs.alarm_on = !prefs.alarm_on;
    } else if (c == hour_btn) {
        prefs.alarm_h = (uint8_t)((prefs.alarm_h + (back ? 23 : 1)) % 24);
        prefs.alarm_on = 1;
    } else if (c == min_btn) {
        prefs.alarm_m = (uint8_t)((prefs.alarm_m + (back ? 55 : 5)) % 60);
        prefs.alarm_on = 1;
    }
    alarm_changed();
}

/* ---- menus and events ---- */
static void update_menus(void)
{
    MenuHandle m = GetMenuHandle(M_CLOCK);
    CheckItem(m, I_SECONDS, prefs.seconds);
    CheckItem(m, I_24H, prefs.h24);
    CheckItem(m, I_ALARM_ON, prefs.alarm_on);
}

static void copy_time(void)
{
    uint32_t now;
    DateTimeRec d;
    now_rec(&now, &d);
    char t[24], s[80];
    format_time(d.hour, d.minute, d.second, false, t, sizeof t);
    int n = (int)strlen(t);
    ksnprintf(s, sizeof s, "%s, ", t);
    format_date(&d, s + n + 2, (int)sizeof s - n - 2);
    int32_t len = (int32_t)strlen(s);
    Ptr p = NewPtr(len);
    if (!p)
        return;
    memcpy(G(p), s, (size_t)len);
    ZeroScrap();
    PutScrap(len, TEXT_TYPE, p);
    DisposePtr(p);
}

static void do_command(int32_t mc)
{
    int menu = (int)(mc >> 16), item = (int)(mc & 0xffff);
    if (win)
        SetPort(win);
    switch (menu) {
    case M_APPLE:
        if (item == I_ABOUT)
            Alert(ALRT_ABOUT, NULL);
        break;
    case M_FILE:
        if (item == I_CLOSE || item == I_QUIT)
            quit();
        break;
    case M_EDIT:
        if (item == I_COPY)
            copy_time();
        break;
    case M_CLOCK:
        if (item == I_SECONDS)
            prefs.seconds = !prefs.seconds;
        else if (item == I_24H)
            prefs.h24 = !prefs.h24;
        else if (item == I_ALARM_ON)
            prefs.alarm_on = !prefs.alarm_on;
        save_prefs();
        if (win) {
            Rect r;
            GetPortRect(&r);
            InvalRect(&r);
            SetControlValue(alarm_box, prefs.alarm_on);
        }
        break;
    }
    HiliteMenu(0);
}

static void mouse_down(const EventRecord *e)
{
    WindowPtr w;
    int part = FindWindow(e->where, &w);
    switch (part) {
    case inMenuBar:
        update_menus();
        do_command(MenuSelect(e->where));
        break;
    case inDrag: {
        Rect limit = { 24, 4, 764, 1020 };
        DragWindow(w, e->where, &limit);
        break;
    }
    case inGoAway:
        if (TrackGoAway(w, e->where))
            quit();
        break;
    case inContent:
        if (w != FrontWindow()) {
            SelectWindow(w);
        } else {
            Point p = e->where;
            SetPort(w);
            GlobalToLocal(&p);
            content_click(p, e);
        }
        break;
    }
}

static void handle_event(EventRecord *e)
{
    switch (e->what) {
    case mouseDown:
        mouse_down(e);
        break;
    case keyDown:
    case autoKey:
        if (e->modifiers & cmdKey) {
            update_menus();
            do_command(MenuKey((int16_t)(e->message & charCodeMask)));
        }
        break;
    case updateEvt: {
        WindowPtr w = (WindowPtr)e->message;
        SetPort(w);
        BeginUpdate(w);
        draw_all();
        EndUpdate(w);
        break;
    }
    case kHighLevelEvent:
        AEProcessAppleEvent(e);
        break;
    }
}

static OSErr do_open_app(const AppleEvent *ev, AppleEvent *reply, int32_t refcon)
{
    (void)ev, (void)reply, (void)refcon;
    return noErr;
}

static OSErr do_open_docs(const AppleEvent *ev, AppleEvent *reply, int32_t refcon)
{
    (void)ev, (void)reply, (void)refcon;
    return errAEEventNotHandled;
}

static OSErr do_quit(const AppleEvent *ev, AppleEvent *reply, int32_t refcon)
{
    (void)ev, (void)reply, (void)refcon;
    quit();
    return noErr;
}

int main(void)
{
    Handle mbar = GetNewMBar(MBAR_ID);
    if (!mbar)
        return 1;
    SetMenuBar(mbar);
    DrawMenuBar();
    InitCursor();
    AEInstallEventHandler(kCoreEventClass, kAEOpenApplication, do_open_app, 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEOpenDocuments, do_open_docs, 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEQuitApplication, do_quit, 0, false);
    load_prefs();
    open_window();
    if (!win)
        return 1;
    while (!quitting) {
        EventRecord e;
        if (WaitNextEvent(everyEvent, &e, 10, 0))
            handle_event(&e);
        if (!quitting)
            tick();
    }
    return 0;
}
