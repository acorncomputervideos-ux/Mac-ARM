/*
 * Clock (original): an analog clock face with the date, and an alarm.
 *
 * The face is drawn into an offscreen GWorld and copied to the window
 * once a second, so it does not flicker. The alarm is a time of day; when
 * it comes and the alarm is on, the menu bar flashes and a note says so.
 * The alarm is saved in settings.txt ("clock.alarm = 7:30 on").
 * The time itself is set in the Date & Time control panel.
 */
#include "apps/app.h"
#include "toolbox/quickdraw.h"
#include "toolbox/fonts.h"
#include "toolbox/dialogs.h"
#include "toolbox/datetime.h"
#include "settings.h"
#include "kprintf.h"

#define W 260
#define FACE 200
#define FACE_L ((W - FACE) / 2)
#define FACE_T 12

static const int16_t sin60[60] = {     /* sin(i * 6 degrees) * 1024 */
    0, 107, 213, 316, 416, 512, 602, 685, 761, 828, 887, 935, 974, 1002, 1018, 1024, 1018, 1002, 974,
    935, 887, 828, 761, 685, 602, 512, 416, 316, 213, 107, 0, -107, -213, -316, -416, -512, -602,
    -685, -761, -828, -887, -935, -974, -1002, -1018, -1024, -1018, -1002, -974, -935, -887, -828,
    -761, -685, -602, -512, -416, -316, -213, -107,
};

static GWorldPtr face;
static ControlHandle alarm_box, hour_btn, min_btn;
static uint32_t last_drawn = 0xffffffff;
static int alarm_h = 7, alarm_m = 0;
static bool alarm_on;
static uint32_t alarm_rang_at;          /* the minute it last rang (no repeat in the same minute) */
static bool loaded;

/* ---- Settings ----------------------------------------------------------- */
static void load_alarm(void)
{
    loaded = true;
    const char *s = settings_get("clock.alarm", "7:00 off");
    int h = 0, m = 0;
    while (*s >= '0' && *s <= '9')
        h = h * 10 + (*s++ - '0');
    if (*s == ':')
        s++;
    while (*s >= '0' && *s <= '9')
        m = m * 10 + (*s++ - '0');
    while (*s == ' ')
        s++;
    alarm_h = h % 24;
    alarm_m = m % 60;
    alarm_on = s[0] == 'o' && s[1] == 'n';
}

static void save_alarm(void)
{
    char b[24];
    ksnprintf(b, sizeof b, "%d:%02d %s", alarm_h, alarm_m, alarm_on ? "on" : "off");
    settings_set("clock.alarm", b);
    settings_save();
}

/* ---- Drawing ------------------------------------------------------------- */
static void hand(int cx, int cy, int pos, int len, int width, uint32_t color)
{
    int dx = sin60[pos % 60] * len / 1024, dy = -sin60[(pos + 15) % 60] * len / 1024;
    app_rgb(color);
    PenSize((int16_t)width, (int16_t)width);
    MoveTo((int16_t)(cx - width / 2), (int16_t)(cy - width / 2));
    LineTo((int16_t)(cx + dx - width / 2), (int16_t)(cy + dy - width / 2));
    PenSize(1, 1);
}

static void draw_face(uint32_t now)
{
    if (!face)
        return;
    GrafPtr save;
    GetPort(&save);
    SetPort(face);
    Rect all = app_rect(0, 0, FACE, FACE);
    app_rgb(0xdddddd);
    PaintRect(&all);
    Rect rim = app_rect(2, 2, FACE - 2, FACE - 2);
    app_rgb(0x445577);
    PaintOval(&rim);
    InsetRect(&rim, 6, 6);
    app_rgb(0xfbfaf4);
    PaintOval(&rim);
    int c = FACE / 2, r = c - 14;
    for (int i = 0; i < 60; i++) {                      /* minute and hour marks */
        int in = i % 5 ? r - 4 : r - 12;
        int x0 = c + sin60[i] * in / 1024, y0 = c - sin60[(i + 15) % 60] * in / 1024;
        int x1 = c + sin60[i] * r / 1024, y1 = c - sin60[(i + 15) % 60] * r / 1024;
        app_rgb(i % 5 ? 0x888888 : 0x222222);
        PenSize(i % 5 ? 1 : 2, i % 5 ? 1 : 2);
        MoveTo((int16_t)x0, (int16_t)y0);
        LineTo((int16_t)x1, (int16_t)y1);
    }
    PenSize(1, 1);
    TextFont(kFontSans);
    TextSize(10);
    TextFace(bold);
    app_rgb(0x222222);
    for (int h = 1; h <= 12; h++) {
        char s[4];
        ksnprintf(s, sizeof s, "%d", h);
        int in = r - 24, i = h * 5 % 60;
        int x = c + sin60[i] * in / 1024, y = c - sin60[(i + 15) % 60] * in / 1024;
        app_text(x - app_text_width(s) / 2, y + 4, s);
    }
    TextFace(normal);
    TextSize(9);
    app_rgb(0x777777);
    Rect nm = app_rect(0, 0, FACE, 0);
    app_text_centered(&nm, c + 34, "NINEFOLD");
    DateTimeRec d;
    SecondsToDate(now, &d);
    hand(c, c, d.hour % 12 * 5 + d.minute / 12, r * 52 / 100, 5, 0x222222);
    hand(c, c, d.minute, r * 80 / 100, 3, 0x222222);
    hand(c, c, d.second, r * 88 / 100, 1, 0xcc2222);
    Rect hub = app_rect(c - 4, c - 4, c + 5, c + 5);
    app_rgb(0xcc2222);
    PaintOval(&hub);
    app_rgb(0x000000);
    SetPort(save);
}

static void copy_face(WindowPtr w)
{
    if (!face)
        return;
    Rect src = app_rect(0, 0, FACE, FACE), dst = src;
    OffsetRect(&dst, FACE_L, FACE_T);
    app_rgb(0x000000);
    app_rgb_back(0xffffff);
    CopyBits(face + gpPortBits, w + gpPortBits, &src, &dst, srcCopy, 0);
    app_rgb_back(0xdddddd);
}

static void draw_text_part(uint32_t now)
{
    Rect band = app_rect(0, FACE_T + FACE + 4, W, FACE_T + FACE + 48);
    app_rgb(0xdddddd);
    PaintRect(&band);
    char s[48];
    dt_format_time(now, true, s, sizeof s);
    TextFont(kFontSans);
    TextSize(12);
    TextFace(bold);
    app_rgb(0x000000);
    app_text_centered(&band, band.top + 18, s);
    TextFace(normal);
    TextSize(10);
    dt_format_date(now, s, sizeof s);
    app_rgb(0x333333);
    app_text_centered(&band, band.top + 36, s);
    app_rgb(0x000000);
}

static void draw_alarm_time(void)
{
    Rect t = app_rect(84, FACE_T + FACE + 64, 148, FACE_T + FACE + 84);
    app_rgb(0xffffff);
    PaintRect(&t);
    app_rgb(0x777777);
    FrameRect(&t);
    char s[24];
    dt_format_time((uint32_t)(alarm_h * 3600 + alarm_m * 60), false, s, sizeof s);
    TextFont(kFontSans);
    TextSize(10);
    app_rgb(alarm_on ? 0x000000 : 0x888888);
    app_text_centered(&t, t.top + 14, s);
    app_rgb(0x000000);
}

static void clock_draw(WindowPtr w)
{
    Rect r;
    GetPortRect(&r);
    app_rgb(0xdddddd);
    PaintRect(&r);
    uint32_t now;
    GetDateTime(&now);
    draw_face(now);
    copy_face(w);
    draw_text_part(now);
    app_rgb(0x999999);
    MoveTo(10, FACE_T + FACE + 54);
    LineTo(W - 10, FACE_T + FACE + 54);
    app_rgb(0xffffff);
    MoveTo(10, FACE_T + FACE + 55);
    LineTo(W - 10, FACE_T + FACE + 55);
    draw_alarm_time();
    last_drawn = now;
}

/* ---- Behaviour ------------------------------------------------------------ */
static void ring(uint32_t now)
{
    char t[24], m[80];
    dt_format_time(now, false, t, sizeof t);
    ksnprintf(m, sizeof m, "It's %s. This is the alarm you set in the Clock.", t);
    kprintf("clock: alarm at %s\n", t);
    for (int i = 0; i < 3; i++)
        SysBeep(1);
    app_note(m);
}

static void clock_idle(WindowPtr w)
{
    uint32_t now;
    GetDateTime(&now);
    if (now == last_drawn)
        return;
    last_drawn = now;
    draw_face(now);
    copy_face(w);
    draw_text_part(now);
}

/* The alarm rings even while the Clock's window is closed: see clock_tick. */
void clock_tick(void)
{
    if (!loaded)
        return;
    uint32_t now;
    GetDateTime(&now);
    DateTimeRec d;
    SecondsToDate(now, &d);
    uint32_t minute = now / 60;
    if (alarm_on && d.hour == alarm_h && d.minute == alarm_m && minute != alarm_rang_at) {
        alarm_rang_at = minute;
        ring(now);
    }
}

static void clock_open(WindowPtr w)
{
    Rect fr = app_rect(0, 0, FACE, FACE);
    face = qd_new_gworld(&fr);
    SetPort(w);
    app_rgb_back(0xdddddd);                 /* controls erase to the window's grey */
    if (!loaded)
        load_alarm();
    int y = FACE_T + FACE + 64;
    Rect b = app_rect(12, y + 1, 80, y + 19);
    alarm_box = NewControl(w, &b, (const uint8_t *)"\x05" "Alarm", true, alarm_on, 0, 1, checkBoxProc, 0);
    b = app_rect(156, y, 202, y + 20);
    hour_btn = NewControl(w, &b, (const uint8_t *)"\x04" "Hour", true, 0, 0, 1, pushButProc, 0);
    b = app_rect(206, y, 250, y + 20);
    min_btn = NewControl(w, &b, (const uint8_t *)"\x03" "Min", true, 0, 0, 1, pushButProc, 0);
}

static void clock_click(WindowPtr w, Point p, const EventRecord *e)
{
    ControlHandle c = app_track(w, p, NULL);
    bool back = (e->modifiers & (shiftKey | optionKey)) != 0;
    if (!c)
        return;
    if (c == alarm_box) {
        alarm_on = !alarm_on;
        SetControlValue(alarm_box, alarm_on);
    } else if (c == hour_btn) {
        alarm_h = (alarm_h + (back ? 23 : 1)) % 24;
        alarm_on = true;
    } else if (c == min_btn) {
        alarm_m = (alarm_m + (back ? 55 : 5)) % 60;
        alarm_on = true;
    }
    SetControlValue(alarm_box, alarm_on);
    draw_alarm_time();
    save_alarm();
}

void clock_settings_loaded(void)
{
    load_alarm();
    if (alarm_box)
        SetControlValue(alarm_box, alarm_on);
}

const struct app app_clock = {
    .name = "Clock", .width = W, .height = FACE_T + FACE + 96,
    .left = 650, .top = 330,
    .open = clock_open, .draw = clock_draw, .click = clock_click, .idle = clock_idle,
};
