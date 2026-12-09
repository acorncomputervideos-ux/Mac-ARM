/*
 * Two small control panels from the Apple menu:
 *
 *   Keyboard     - the keyboard layout ('KCHR'), with a line to try it
 *   Date & Time  - set the clock; 12- or 24-hour; the menu-bar clock
 *
 * Both save to /boot/ninefold/settings.txt (keyboard.layout, clock.*).
 * Original code; the panels follow the classic ones in spirit only.
 */
#include "ui/wm.h"
#include "ui/uidraw.h"
#include "toolbox/kchr.h"
#include "toolbox/utils.h"
#include "clock.h"
#include "kprintf.h"
#include "macroman.h"
#include "settings.h"
#include "vfs.h"

/* ---- shared bits ---------------------------------------------------------- */
static void saved_status(char *out, size_t n, int r)
{
    struct vfs_volume *v = vfs_volume(0);
    if (!v)
        ksnprintf(out, n, "No boot volume: this lasts until restart.");
    else if (r)
        ksnprintf(out, n, "Not saved: %s%s", vfs_strerror(r),
                  r == E_RDONLY ? " (add ninefold/allow-writes)" : "");
    else
        ksnprintf(out, n, "Saved to %s/ninefold/settings.txt", v->name);
}

static void default_status(char *out, size_t n)
{
    struct vfs_volume *v = vfs_volume(0);
    if (!v)
        ksnprintf(out, n, "No boot volume: changes last until restart.");
    else
        ksnprintf(out, n, "Changes are saved to %s%s.", v->name,
                  v->writable ? "" : " (read-only, so they won't be kept)");
}

static void status_bar(rect_t c, const char *msg, bool err)
{
    ui_fill(R(c.x, c.y + c.h - 20, c.w, 20), C_PLAT_LT);
    ui_hline(c.x, c.y + c.h - 20, c.w, C_PLAT_DK);
    ui_text_clipped(c.x + 8, c.y + c.h - 16, msg, c.w - 16, err ? C_ERROR : C_SHADOW);
}

static void checkbox(int x, int y, const char *label, bool on)
{
    rect_t b = R(x, y + 2, 12, 12);
    ui_fill(b, C_WHITE);
    ui_frame(b, C_BLACK);
    if (on)
        for (int i = 0; i < 8; i++) {           /* an X */
            ui_fill(R(b.x + 2 + i, b.y + 2 + i, 1, 1), C_BLACK);
            ui_fill(R(b.x + 9 - i, b.y + 2 + i, 1, 1), C_BLACK);
        }
    ui_text(x + 18, y, label, C_BLACK);
}

/* Up and down arrows in one 13 x 22 box, as the Control Manager's little arrows. */
static void little_arrows(rect_t a)
{
    ui_fill(a, C_PLAT);
    ui_frame(a, C_BLACK);
    ui_hline(a.x + 1, a.y + a.h / 2, a.w - 2, C_BLACK);
    int cx = a.x + a.w / 2;
    for (int i = 0; i < 4; i++) {
        ui_hline(cx - i, a.y + 3 + i, 2 * i + 1, C_BLACK);                 /* up */
        ui_hline(cx - i, a.y + a.h - 4 - i, 2 * i + 1, C_BLACK);           /* down */
    }
}

static void wrap(int x, int y, int w, const char *s, color_t col)
{
    char line[96];
    int lh = ui_font_height() + 2;
    while (*s) {
        int n = 0, cut = 0;
        while (s[n] && s[n] != '\n' && n < (int)sizeof line - 1) {
            line[n] = s[n];
            line[n + 1] = 0;
            if (ui_text_width(line) > w)
                break;
            n++;
            if (s[n] == ' ' || !s[n] || s[n] == '\n')
                cut = n;
        }
        if (!cut)
            cut = n ? n : 1;
        memcpy(line, s, (size_t)cut);
        line[cut] = 0;
        ui_text(x, y, line, col);
        y += lh;
        s += cut;
        while (*s == ' ' || *s == '\n')
            s++;
    }
}

/* ---- Keyboard ------------------------------------------------------------- */
#define KB_MAX 16
#define KB_ROW 18
static char kb_names[KB_MAX][32];
static int16_t kb_ids[KB_MAX];
static int kb_n;
static char kb_status[96];
static bool kb_err;
static uint8_t kb_try[48];                  /* Mac Roman, as typed */
static int kb_len;

static rect_t kb_list(rect_t c) { return R(c.x + 20, c.y + 32, 190, KB_ROW * 10 + 4); }
static rect_t kb_field(rect_t c) { return R(c.x + 20, c.y + 250, c.w - 40, 24); }

void kbdpanel_draw(rect_t r)
{
    draw_window_frame(r, "Keyboard");
    rect_t c = window_content(r);
    kb_n = kbd_layouts(kb_names, kb_ids, KB_MAX);
    ui_text(c.x + 20, c.y + 12, "Keyboard layout", C_BLACK);
    rect_t l = kb_list(c);
    ui_fill(l, C_WHITE);
    ui_frame(l, C_BLACK);
    for (int i = 0; i < kb_n && i < 10; i++) {
        rect_t row = R(l.x + 2, l.y + 2 + i * KB_ROW, l.w - 4, KB_ROW);
        bool on = kb_ids[i] == kbd_layout();
        if (on)
            ui_fill(row, C_HILITE);
        ui_text(row.x + 8, row.y + 2, kb_names[i], on ? C_WHITE : C_BLACK);
    }
    wrap(l.x + l.w + 20, l.y, c.x + c.w - (l.x + l.w + 20) - 16,
         "Shift and Caps Lock type capitals. Option (Alt or Alt Gr) types "
         "the symbols and accented letters printed on the right of the keys.\n"
         "An accent key types nothing until the next key: the two make one "
         "letter, such as ^ then e for \xc3\xaa.\n"
         "The layout applies to every application.", C_SHADOW);
    ui_text(c.x + 20, c.y + 232, "Type here to try it (click to clear):", C_BLACK);
    rect_t f = kb_field(c);
    ui_fill(f, C_WHITE);
    ui_frame(f, C_BLACK);
    char utf[sizeof kb_try * 3 + 1];
    int n = macroman_to_utf8(kb_try, kb_len, utf, sizeof utf);
    utf[n] = 0;
    ui_text_clipped(f.x + 6, f.y + 5, utf, f.w - 12, C_BLACK);
    int cx = f.x + 6 + ui_text_width(utf);
    if (cx < f.x + f.w - 4)
        ui_vline(cx + 1, f.y + 4, 16, C_BLACK);     /* the insertion point */
    if (!kb_status[0])
        default_status(kb_status, sizeof kb_status);
    status_bar(c, kb_status, kb_err);
}

bool kbdpanel_click(rect_t r, int x, int y)
{
    rect_t c = window_content(r), l = kb_list(c);
    if (rect_contains(kb_field(c), x, y)) {
        kb_len = 0;
        return true;
    }
    if (!rect_contains(l, x, y))
        return false;
    int i = (y - l.y - 2) / KB_ROW;
    if (i < 0 || i >= kb_n || kb_ids[i] == kbd_layout())
        return false;
    if (kbd_choose(kb_names[i])) {
        int e = settings_save();
        saved_status(kb_status, sizeof kb_status, e);
        kb_err = e != 0;
        kprintf("keyboard: layout %s\n", kb_names[i]);
    }
    return true;
}

bool kbdpanel_key(uint8_t ch)
{
    if (ch == 0x08) {                       /* Delete */
        if (kb_len)
            kb_len--;
        return true;
    }
    if (ch < ' ' || ch == 0x7f)
        return false;
    if (kb_len == (int)sizeof kb_try)
        memmove(kb_try, kb_try + 1, --kb_len);
    kb_try[kb_len++] = ch;
    return true;
}

/* ---- Date & Time ---------------------------------------------------------- */
enum { F_DAY, F_MONTH, F_YEAR, F_HOUR, F_MIN, F_AMPM, NFIELDS };
static const char *const months[] = { "January", "February", "March", "April", "May", "June", "July",
                                      "August", "September", "October", "November", "December" };
static const char *const weekdays[] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday",
                                        "Friday", "Saturday" };
static bool editing;                        /* the fields hold the user's time, not the clock's */
static DateTimeRec ed;
static int field = -1;                      /* the selected one */
static int typed;                           /* digits typed into it so far */
static char dt_status[96];
static bool dt_err;

#define YEAR_MIN 2000
#define YEAR_MAX 2039                       /* the Mac's 32-bit clock ends in February 2040 */

static int days_in(int y, int m)
{
    DateTimeRec a = { .year = (int16_t)y, .month = (int16_t)m, .day = 1 };
    DateTimeRec b = { .year = (int16_t)y, .month = (int16_t)(m + 1), .day = 1 };
    return (int)((DateToSeconds(&b) - DateToSeconds(&a)) / 86400);
}

/* The rows and their fields' rectangles. */
static int dt_row_y(rect_t c, int row) { return c.y + 80 + row * 40; }

static rect_t field_rect(rect_t c, int f)
{
    static const int fx[NFIELDS] = { 70, 104, 204, 70, 104, 138 };
    static const int fw[NFIELDS] = { 30, 96, 46, 30, 30, 34 };
    return R(c.x + fx[f], dt_row_y(c, f >= F_HOUR), fw[f], 22);
}

static rect_t arrows_rect(rect_t c, int row)
{
    int right = row ? (clock_24h() ? F_MIN : F_AMPM) : F_YEAR;
    rect_t f = field_rect(c, right);
    return R(f.x + f.w + 6, f.y, 13, 22);
}

static rect_t set_button(rect_t c) { return R(c.x + c.w - 110, dt_row_y(c, 1) - 2, 90, 24); }
static rect_t check_rect(rect_t c, int i) { return R(c.x + 20, c.y + 176 + i * 22, 260, 18); }

static void field_text(int f, char *b, size_t n)
{
    switch (f) {
    case F_DAY:   ksnprintf(b, n, "%d", ed.day); break;
    case F_MONTH: ksnprintf(b, n, "%s", months[ed.month - 1]); break;
    case F_YEAR:  ksnprintf(b, n, "%d", ed.year); break;
    case F_HOUR:  ksnprintf(b, n, clock_24h() ? "%02d" : "%d", clock_24h() ? ed.hour : (ed.hour + 11) % 12 + 1); break;
    case F_MIN:   ksnprintf(b, n, "%02d", ed.minute); break;
    default:      ksnprintf(b, n, "%s", ed.hour < 12 ? "AM" : "PM"); break;
    }
}

void datepanel_draw(rect_t r)
{
    draw_window_frame(r, "Date & Time");
    rect_t c = window_content(r);
    uint32_t now = clock_now();
    DateTimeRec d;
    SecondsToDate(now, &d);
    if (!editing)
        ed = d;
    char l[96], t[24];
    /* "Wednesday 9 December 2026" and, at the right, the time with seconds */
    ksnprintf(l, sizeof l, "%s %d %s %d", weekdays[d.dayOfWeek - 1], d.day, months[d.month - 1], d.year);
    ui_text(c.x + 20, c.y + 14, l, C_BLACK);
    if (clock_24h())
        ksnprintf(t, sizeof t, "%02d:%02d:%02d", d.hour, d.minute, d.second);
    else
        ksnprintf(t, sizeof t, "%d:%02d:%02d %s", (d.hour + 11) % 12 + 1, d.minute, d.second, d.hour < 12 ? "AM" : "PM");
    ui_text(c.x + c.w - 20 - ui_text_width(t), c.y + 14, t, C_BLACK);
    const char *how = clock_state() == CLOCK_SET ? "Set since Ninefold started."
                    : clock_state() == CLOCK_RESUMED ? "Carried on from when Ninefold last ran; time switched off is not counted."
                    : "Not set yet: counting from the time this version was built.";
    ui_text_clipped(c.x + 20, c.y + 34, how, c.w - 40, clock_state() == CLOCK_GUESS ? C_ERROR : C_SHADOW);
    ui_hline(c.x + 16, c.y + 56, c.w - 32, C_PLAT_DK);

    ui_text(c.x + 20, dt_row_y(c, 0) + 3, "Date", C_BLACK);
    ui_text(c.x + 20, dt_row_y(c, 1) + 3, "Time", C_BLACK);
    for (int f = 0; f < NFIELDS; f++) {
        if (f == F_AMPM && clock_24h())
            continue;
        rect_t fr = field_rect(c, f);
        bool sel = f == field;
        ui_fill(fr, sel ? C_HILITE : C_WHITE);
        ui_frame(fr, C_PLAT_DK);
        field_text(f, l, sizeof l);
        ui_text(fr.x + (fr.w - ui_text_width(l)) / 2, fr.y + 4, l, sel ? C_WHITE : C_BLACK);
    }
    little_arrows(arrows_rect(c, 0));
    little_arrows(arrows_rect(c, 1));
    rect_t b = set_button(c);
    ui_button(b, "Set", editing);
    if (!editing)
        ui_text(b.x, dt_row_y(c, 0) + 3, "Click a field", C_SHADOW);

    checkbox(check_rect(c, 0).x, check_rect(c, 0).y, "24-hour clock", clock_24h());
    checkbox(check_rect(c, 1).x, check_rect(c, 1).y, "Show the clock in the menu bar", clock_in_menubar());
    wrap(c.x + 300, c.y + 176, c.w - 316,
         "The Pi 400 has no battery clock: Ninefold saves the time as it goes and carries on from it at start.",
         C_SHADOW);
    if (!dt_status[0])
        default_status(dt_status, sizeof dt_status);
    status_bar(c, dt_status, dt_err);
}

static void begin_edit(void)
{
    if (!editing) {
        SecondsToDate(clock_now(), &ed);
        editing = true;
    }
}

static void clamp(void)
{
    if (ed.year < YEAR_MIN) ed.year = YEAR_MIN;
    if (ed.year > YEAR_MAX) ed.year = YEAR_MAX;
    int dim = days_in(ed.year, ed.month);
    if (ed.day > dim) ed.day = (int16_t)dim;
    if (ed.day < 1) ed.day = 1;
}

static void step(int f, int by)
{
    begin_edit();
    switch (f) {
    case F_DAY:   ed.day = (int16_t)((ed.day - 1 + by + days_in(ed.year, ed.month)) % days_in(ed.year, ed.month) + 1); break;
    case F_MONTH: ed.month = (int16_t)((ed.month - 1 + by + 12) % 12 + 1); break;
    case F_YEAR:  ed.year = (int16_t)(ed.year + by); break;
    case F_HOUR:  ed.hour = (int16_t)((ed.hour + by + 24) % 24); break;
    case F_MIN:   ed.minute = (int16_t)((ed.minute + by + 60) % 60); break;
    case F_AMPM:  ed.hour = (int16_t)((ed.hour + 12) % 24); break;
    }
    ed.second = 0;
    clamp();
}

static void apply(void)
{
    if (!editing)
        return;
    clamp();
    ed.second = 0;
    clock_set(DateToSeconds(&ed));
    editing = false;
    field = -1;
    struct vfs_volume *v = vfs_volume(0);
    int e = v && !v->writable ? E_RDONLY : 0;
    saved_status(dt_status, sizeof dt_status, e);
    dt_err = e != 0;
    SecondsToDate(clock_now(), &ed);
    kprintf("clock: set to %04d-%02d-%02d %02d:%02d\n", ed.year, ed.month, ed.day, ed.hour, ed.minute);
}

/* true: the menu bar (the clock) needs redrawing too; *redraw: the panel */
bool datepanel_click(rect_t r, int x, int y, bool *redraw)
{
    rect_t c = window_content(r);
    *redraw = true;
    for (int f = 0; f < NFIELDS; f++)
        if (!(f == F_AMPM && clock_24h()) && rect_contains(field_rect(c, f), x, y)) {
            begin_edit();
            if (f == F_AMPM)
                step(f, 1);
            field = f;
            typed = 0;
            return false;
        }
    for (int row = 0; row < 2; row++) {
        rect_t a = arrows_rect(c, row);
        if (rect_contains(a, x, y)) {
            if (field < 0 || (field >= F_HOUR) != row)
                field = row ? F_HOUR : F_DAY;
            typed = 0;
            step(field, y < a.y + a.h / 2 ? 1 : -1);
            return false;
        }
    }
    if (rect_contains(set_button(c), x, y)) {
        apply();
        return true;
    }
    for (int i = 0; i < 2; i++)
        if (rect_contains(check_rect(c, i), x, y)) {
            bool h = clock_24h(), m = clock_in_menubar();
            if (i == 0) h = !h; else m = !m;
            clock_set_options(h, m);
            if (!h && field == F_AMPM)
                field = F_HOUR;
            struct vfs_volume *v = vfs_volume(0);
            int e = v && !v->writable ? E_RDONLY : 0;
            saved_status(dt_status, sizeof dt_status, e);
            dt_err = e != 0;
            return true;
        }
    *redraw = false;
    return false;
}

/* Keys while Date & Time is in front: digits type into the selected field,
 * the arrows step it, Tab moves on, Return or Enter sets the clock. */
bool datepanel_key(uint8_t ch, uint8_t code, bool *menubar)
{
    *menubar = false;
    if (ch == '\r' || ch == 0x03) {
        if (!editing)
            return false;
        apply();
        *menubar = true;
        return true;
    }
    if (ch == '\t' || ch == 0x1c || ch == 0x1d) {
        int dir = ch == 0x1c ? -1 : 1;
        int nf = clock_24h() ? F_AMPM : NFIELDS;
        field = field < 0 ? 0 : (field + dir + nf) % nf;
        typed = 0;
        begin_edit();
        return true;
    }
    if (field < 0)
        return false;
    if (ch == 0x1e || ch == 0x1f || code == 0x7e || code == 0x7d) {
        step(field, ch == 0x1e || code == 0x7e ? 1 : -1);
        typed = 0;
        return true;
    }
    if (ch < '0' || ch > '9' || field == F_MONTH || field == F_AMPM)
        return false;
    begin_edit();
    int dgt = ch - '0';
    int16_t *v = field == F_DAY ? &ed.day : field == F_YEAR ? &ed.year : field == F_HOUR ? &ed.hour : &ed.minute;
    if (field == F_YEAR) {
        *v = (int16_t)(typed ? (*v % 1000) * 10 + dgt : dgt);
        if (++typed == 4) {
            clamp();
            typed = 0;
        }
        return true;
    }
    int val = typed ? (*v % 10) * 10 + dgt : dgt;
    if (field == F_HOUR && !clock_24h()) {        /* 1-12, keeping AM or PM */
        int h12 = val % 12;
        if (val > 12 || val == 0)
            h12 = dgt % 12;
        val = h12 + (ed.hour >= 12 ? 12 : 0);
    }
    int max = field == F_DAY ? days_in(ed.year, ed.month) : field == F_HOUR ? 23 : 59;
    if (val > max)
        val = dgt;
    *v = (int16_t)val;
    typed = typed ? 0 : 1;
    ed.second = 0;
    clamp();
    return true;
}

/* Nothing typed and nothing selected: the panel follows the clock. */
bool datepanel_live(void) { return !editing; }
