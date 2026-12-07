/*
 * Control panels (original): Date & Time, Mouse and Keyboard. Each one
 * saves its choices in settings.txt and applies them at startup
 * (panels_settings_loaded). Desktop Settings lives in src/ui/panel.c.
 */
#include "apps/app.h"
#include "toolbox/quickdraw.h"
#include "toolbox/fonts.h"
#include "toolbox/dialogs.h"
#include "toolbox/textedit.h"
#include "toolbox/datetime.h"
#include "toolbox/eventsrc.h"
#include "settings.h"
#include "usb.h"
#include "kprintf.h"

/* ---- Shared ------------------------------------------------------------- */
static ControlHandle button(WindowPtr w, int l, int t, int r, int b, const char *title, int16_t proc, int value)
{
    Str255 s;
    c2pstr_copy(s, title);
    Rect bb = app_rect(l, t, r, b);
    return NewControl(w, &bb, s, true, (int16_t)value, 0, 1, proc, 0);
}

static void panel_background(void)
{
    Rect r;
    GetPortRect(&r);
    app_rgb(0xdddddd);
    PaintRect(&r);
    app_rgb(0x000000);
}

static void heading(int x, int y, const char *s)
{
    TextFont(kFontSans);
    TextSize(10);
    TextFace(bold);
    app_text(x, y, s);
    TextFace(normal);
}

static void group_box(int l, int t, int r, int b)
{
    Rect g = app_rect(l, t, r, b);
    app_rgb(0x999999);
    FrameRect(&g);
    OffsetRect(&g, 1, 1);
    app_rgb(0xffffff);
    FrameRect(&g);
    app_rgb(0x000000);
}

/* A row of radio buttons; returns the index clicked, or -1. */
struct radios { ControlHandle c[4]; int n; };

static void radios_make(struct radios *g, WindowPtr w, int x, int y, int step, const char *const *labels, int n, int sel)
{
    g->n = n;
    for (int i = 0; i < n; i++)
        g->c[i] = button(w, x + i * step, y, x + i * step + step - 4, y + 18, labels[i], radioButProc, i == sel);
}

static int radios_hit(struct radios *g, ControlHandle c)
{
    for (int i = 0; i < g->n; i++)
        if (g->c[i] == c) {
            for (int k = 0; k < g->n; k++)
                SetControlValue(g->c[k], k == i);
            return i;
        }
    return -1;
}

static int setting_index(const char *key, const char *const *names, int n, int def)
{
    const char *v = settings_get(key, names[def]);
    for (int i = 0; i < n; i++)
        if (strcmp(v, names[i]) == 0)
            return i;
    return def;
}

static void save_setting(const char *key, const char *value)
{
    settings_set(key, value);
    int err = settings_save();
    if (err)
        kprintf("panels: could not save %s (error %d)\n", key, err);
}

/* ---- Settings applied at startup ----------------------------------------- */
static const char *const speed_keys[] = { "slow", "normal", "fast" };
static const char *const dbl_keys[] = { "slow", "normal", "fast" };
static const uint32_t dbl_ticks[] = { 48, 30, 18 };
static const char *const delay_keys[] = { "off", "long", "normal", "short" };
static const uint32_t delay_us[] = { 0, 800000, 500000, 250000 };
static const char *const rate_keys[] = { "slow", "normal", "fast" };
static const uint32_t rate_us[] = { 100000, 40000, 20000 };

static int m_speed = 1, m_dbl = 1, k_delay = 2, k_rate = 1;

static void apply_mouse(void)
{
    eventsrc_set_tracking(m_speed);
    em_set_dbl_time(dbl_ticks[m_dbl]);
}

static void apply_keyboard(void)
{
    hid_set_repeat(delay_us[k_delay], rate_us[k_rate]);
}

void panels_settings_loaded(void)
{
    m_speed = setting_index("mouse.speed", speed_keys, 3, 1);
    m_dbl = setting_index("mouse.doubleclick", dbl_keys, 3, 1);
    k_delay = setting_index("keyboard.delay", delay_keys, 4, 2);
    k_rate = setting_index("keyboard.rate", rate_keys, 3, 1);
    apply_mouse();
    apply_keyboard();
}

/* ---- Date & Time ---------------------------------------------------------- */
enum { F_YEAR, F_MONTH, F_DAY, F_HOUR, F_MIN, NFIELDS };
static const char *const field_names[NFIELDS] = { "Year", "Month", "Day", "Hour", "Minute" };
static DateTimeRec edit;                    /* what the panel will set */
static ControlHandle dt_minus[NFIELDS], dt_plus[NFIELDS], dt_set, dt_now, dt_24;
static uint32_t dt_last;

#define DT_ROW(i) (92 + (i) * 26)

static void dt_edit_from_clock(void)
{
    uint32_t t;
    GetDateTime(&t);
    SecondsToDate(t, &edit);
    edit.second = 0;
}

static void dt_draw_now(void)
{
    Rect band = app_rect(14, 30, 306, 72);
    app_rgb(0xeef0f4);
    PaintRect(&band);
    app_rgb(0x000000);
    FrameRect(&band);
    uint32_t t;
    GetDateTime(&t);
    char s[64];
    dt_format_time(t, true, s, sizeof s);
    TextFont(kFontSans);
    TextSize(12);
    TextFace(bold);
    app_text_centered(&band, band.top + 18, s);
    TextFace(normal);
    TextSize(10);
    dt_format_date(t, s, sizeof s);
    app_text_centered(&band, band.top + 34, s);
    if (!dt_clock_set()) {
        app_rgb(0xaa3322);
        TextSize(9);
        app_text(14, 86, "The clock has not been set yet.");
        app_rgb(0x000000);
    }
}

static void dt_draw_fields(void)
{
    TextFont(kFontSans);
    TextSize(10);
    for (int i = 0; i < NFIELDS; i++) {
        int y = DT_ROW(i) + 4;
        Rect v = app_rect(150, y - 2, 240, y + 18);
        app_rgb(0xffffff);
        PaintRect(&v);
        app_rgb(0x777777);
        FrameRect(&v);
        app_rgb(0x000000);
        char s[24];
        int val[NFIELDS] = { edit.year, edit.month, edit.day, edit.hour, edit.minute };
        if (i == F_MONTH)
            ksnprintf(s, sizeof s, "%s", dt_month_names[edit.month - 1]);
        else if (i == F_MIN)
            ksnprintf(s, sizeof s, "%02d", val[i]);
        else
            ksnprintf(s, sizeof s, "%d", val[i]);
        app_text_centered(&v, y + 12, s);
        app_text(24, y + 12, field_names[i]);
    }
}

static void dt_draw(WindowPtr w)
{
    panel_background();
    heading(14, 22, "Current time");
    dt_draw_now();
    group_box(14, DT_ROW(0) - 4, 306, DT_ROW(NFIELDS) + 4);
    dt_draw_fields();
}

static void dt_open(WindowPtr w)
{
    app_rgb_back(0xdddddd);                 /* controls erase to the panel's grey */
    dt_edit_from_clock();
    for (int i = 0; i < NFIELDS; i++) {
        int y = DT_ROW(i) + 2;
        dt_minus[i] = button(w, 118, y, 144, y + 20, "-", pushButProc, 0);
        dt_plus[i] = button(w, 246, y, 272, y + 20, "+", pushButProc, 0);
    }
    int y = DT_ROW(NFIELDS) + 14;
    dt_24 = button(w, 14, y + 2, 140, y + 20, "24-hour clock", checkBoxProc, dt_24h());
    dt_now = button(w, 154, y, 224, y + 20, "Revert", pushButProc, 0);
    dt_set = button(w, 228, y, 306, y + 20, "Set Clock", pushButProc, 0);
    SetControlData(dt_set, 0, kControlPushButtonDefaultTag, 1, "\x01");
}

static int month_len(int y, int m)
{
    static const uint8_t md[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    bool leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
    return m == 2 && leap ? 29 : md[m - 1];
}

static void dt_step(int f, int by)
{
    int n = month_len(edit.year, edit.month);
    switch (f) {
    case F_YEAR:  edit.year = (int16_t)MAX(1904, MIN(2039, edit.year + by)); break;
    case F_MONTH: edit.month = (int16_t)((edit.month - 1 + by + 12) % 12 + 1); break;
    case F_DAY:   edit.day = (int16_t)((edit.day - 1 + by + n) % n + 1); break;
    case F_HOUR:  edit.hour = (int16_t)((edit.hour + by + 24) % 24); break;
    case F_MIN:   edit.minute = (int16_t)((edit.minute + by + 60) % 60); break;
    }
    edit.day = (int16_t)MIN(edit.day, month_len(edit.year, edit.month));
}

static void dt_click(WindowPtr w, Point p, const EventRecord *e)
{
    ControlHandle c = app_track(w, p, NULL);
    if (!c)
        return;
    for (int i = 0; i < NFIELDS; i++)
        if (c == dt_minus[i] || c == dt_plus[i]) {
            int step = (i == F_MIN && (e->modifiers & shiftKey)) ? 10 : 1;
            dt_step(i, c == dt_plus[i] ? step : -step);
        }
    if (c == dt_set) {
        uint32_t t;
        edit.second = 0;
        DateToSeconds(&edit, &t);
        SetDateTime(t);
        dt_save();
        kprintf("clock: set\n");
        app_inval(w);
    } else if (c == dt_now) {
        dt_edit_from_clock();
    } else if (c == dt_24) {
        dt_set_24h(!dt_24h());
        SetControlValue(dt_24, dt_24h());
        dt_draw_now();
    }
    dt_draw_fields();
}

static bool dt_key(WindowPtr w, const EventRecord *e)
{
    char c = (char)(e->message & charCodeMask);
    if (c == '\r' || c == 0x03) {
        uint32_t t;
        DateToSeconds(&edit, &t);
        SetDateTime(t);
        dt_save();
        app_inval(w);
        return true;
    }
    return false;
}

static void dt_idle(WindowPtr w)
{
    uint32_t t;
    GetDateTime(&t);
    if (t != dt_last) {
        dt_last = t;
        dt_draw_now();
    }
}

const struct app app_datetime = {
    .name = "Date & Time", .width = 320, .height = DT_ROW(NFIELDS) + 46, .flags = APP_PANEL,
    .open = dt_open, .draw = dt_draw, .click = dt_click, .key = dt_key, .idle = dt_idle,
};

/* ---- Mouse --------------------------------------------------------------------- */
static struct radios mouse_speed, mouse_dbl;
static uint32_t test_clicked_at, test_last_click;
static bool test_lit;

static Rect test_rect(void) { return app_rect(14, 136, 306, 176); }

static void draw_test(void)
{
    Rect t = test_rect();
    app_rgb(test_lit ? 0x3355cc : 0xffffff);
    PaintRect(&t);
    app_rgb(0x777777);
    FrameRect(&t);
    app_rgb(test_lit ? 0xffffff : 0x333333);
    TextFont(kFontSans);
    TextSize(10);
    app_text_centered(&t, t.top + 24, test_lit ? "Double-click!" : "Double-click here to try the speed");
    app_rgb(0x000000);
}

static void mouse_draw(WindowPtr w)
{
    panel_background();
    heading(14, 20, "Mouse tracking speed");
    group_box(14, 28, 306, 60);
    heading(14, 84, "Double-click speed");
    group_box(14, 92, 306, 124);
    draw_test();
}

static void mouse_open(WindowPtr w)
{
    app_rgb_back(0xdddddd);                 /* controls erase to the panel's grey */
    static const char *const sp[] = { "Slow", "Normal", "Fast" };
    radios_make(&mouse_speed, w, 24, 35, 92, sp, 3, m_speed);
    radios_make(&mouse_dbl, w, 24, 99, 92, sp, 3, m_dbl);
}

static void mouse_click(WindowPtr w, Point p, const EventRecord *e)
{
    Rect t = test_rect();
    if (PtInRect(p, &t)) {
        if (e->when - test_last_click <= GetDblTime()) {
            test_lit = true;
            test_clicked_at = e->when;
            draw_test();
            test_last_click = 0;
        } else {
            test_last_click = e->when;
        }
        return;
    }
    ControlHandle c = app_track(w, p, NULL);
    int i;
    if (!c)
        return;
    if ((i = radios_hit(&mouse_speed, c)) >= 0) {
        m_speed = i;
        save_setting("mouse.speed", speed_keys[i]);
    } else if ((i = radios_hit(&mouse_dbl, c)) >= 0) {
        m_dbl = i;
        save_setting("mouse.doubleclick", dbl_keys[i]);
    }
    apply_mouse();
}

static void mouse_idle(WindowPtr w)
{
    if (test_lit && TickCount() - test_clicked_at > 45) {
        test_lit = false;
        draw_test();
    }
}

const struct app app_mouse = {
    .name = "Mouse", .width = 320, .height = 190, .flags = APP_PANEL,
    .open = mouse_open, .draw = mouse_draw, .click = mouse_click, .idle = mouse_idle,
};

/* ---- Keyboard ------------------------------------------------------------------ */
static struct radios kb_delay, kb_rate;
static TEHandle kb_te;

static Rect kb_test_rect(void) { return app_rect(18, 162, 302, 180); }

static void kb_draw(WindowPtr w)
{
    panel_background();
    heading(14, 20, "Delay until repeat");
    group_box(14, 28, 306, 60);
    heading(14, 84, "Key repeat rate");
    group_box(14, 92, 306, 124);
    heading(14, 148, "Type here to try the settings:");
    Rect t = kb_test_rect();
    InsetRect(&t, -3, -3);
    app_rgb(0xffffff);
    PaintRect(&t);
    app_rgb(0x777777);
    FrameRect(&t);
    app_rgb(0x000000);
    if (kb_te) {
        Rect all;
        GetPortRect(&all);
        app_rgb_back(0xffffff);
        TEUpdate(&all, kb_te);
        app_rgb_back(0xdddddd);
    }
}

static void kb_open(WindowPtr w)
{
    app_rgb_back(0xdddddd);                 /* controls erase to the panel's grey */
    static const char *const dl[] = { "Off", "Long", "Normal", "Short" };
    static const char *const rt[] = { "Slow", "Normal", "Fast" };
    radios_make(&kb_delay, w, 24, 35, 70, dl, 4, k_delay);
    radios_make(&kb_rate, w, 24, 99, 92, rt, 3, k_rate);
    TextFont(kFontSans);
    TextSize(10);
    Rect v = kb_test_rect();
    kb_te = TENew(&v, &v);
    TextFont(0);
    TextSize(0);
}

static void kb_click(WindowPtr w, Point p, const EventRecord *e)
{
    Rect t = kb_test_rect();
    if (PtInRect(p, &t)) {
        TEClick(p, (e->modifiers & shiftKey) != 0, kb_te);
        return;
    }
    ControlHandle c = app_track(w, p, NULL);
    int i;
    if (!c)
        return;
    if ((i = radios_hit(&kb_delay, c)) >= 0) {
        k_delay = i;
        save_setting("keyboard.delay", delay_keys[i]);
    } else if ((i = radios_hit(&kb_rate, c)) >= 0) {
        k_rate = i;
        save_setting("keyboard.rate", rate_keys[i]);
    }
    apply_keyboard();
}

static bool kb_key(WindowPtr w, const EventRecord *e)
{
    uint8_t c = (uint8_t)(e->message & charCodeMask);
    if (c == '\r' || c == 0x03)
        return true;                         /* one line */
    if ((int16_t)rd16(rd32(kb_te) + teLength) >= 200 && c != 0x08)
        return true;
    app_rgb_back(0xffffff);
    TEKey(c, kb_te);
    app_rgb_back(0xdddddd);
    return true;
}

static void kb_activate(WindowPtr w, bool active)
{
    if (active)
        TEActivate(kb_te);
    else
        TEDeactivate(kb_te);
}

static void kb_idle(WindowPtr w)
{
    if (w == FrontWindow()) {
        app_rgb_back(0xffffff);
        TEIdle(kb_te);
        app_rgb_back(0xdddddd);
    }
}

const struct app app_keyboard = {
    .name = "Keyboard", .width = 320, .height = 192, .flags = APP_PANEL | APP_FAST_IDLE,
    .open = kb_open, .draw = kb_draw, .click = kb_click, .key = kb_key,
    .activate = kb_activate, .idle = kb_idle,
};
