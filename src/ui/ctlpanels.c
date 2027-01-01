/*
 * Small control panels from the Indigo menu:
 *
 *   Keyboard     - the keyboard layout ('KCHR'), with a line to try it
 *   Date & Time  - set the clock; 12- or 24-hour; the menu-bar clock
 *
 *   Appearance   - the theme (colours) and smooth text          (milestone 12)
 *   Sound        - the alert sound, output and alert volumes    (milestone 12)
 *   Network      - DHCP or a fixed address                      (milestone 12)
 *
 * All save to /boot/ninefold/settings.txt (keyboard.layout, clock.*,
 * appearance.*, sound.*, net.*).
 * Original code; the panels follow the classic ones in spirit only.
 */
#include "ui/qr.h"
#include "share.h"
#include "ui/wm.h"
#include "ui/living.h"
#include "ui/sky.h"
#include "ui/uidraw.h"
#include "toolbox/kchr.h"
#include "toolbox/utils.h"
#include "clock.h"
#include "timezone.h"
#include "kprintf.h"
#include "gfx/image.h"
#include "heap.h"
#include "macroman.h"
#include "settings.h"
#include "vfs.h"
#include "audiohost.h"
#include "bthost.h"
#include "ui/btfirm.h"
#include "net.h"
#include "nethost.h"
#include "toolbox/fonts.h"
#include "toolbox/windows.h"
#include "toolbox/resource.h"
#include "toolbox/sound.h"
#include "toolbox/theme.h"
#include "toolbox/process.h"
#include "ui/uifonts.h"
#include "ui/widget.h"
#include "ui/zoom.h"

/* ---- shared bits ---------------------------------------------------------- */
/* What a driver says of itself ("no cable"), to stand on its own ("No cable"). */
static void sentence(char *t)
{
    if (t[0] >= 'a' && t[0] <= 'z')
        t[0] = (char)(t[0] - 32);
}

static void saved_status(char *out, size_t n, int r)
{
    struct vfs_volume *v = vfs_volume(0);
    if (!v)
        ksnprintf(out, n, "There is no start-up disk, so this lasts until you restart.");
    else if (r)
        ksnprintf(out, n, r == E_RDONLY ? "%s is locked, so this lasts until you restart." : "This could not be saved on %s.", v->name);
    else
        ksnprintf(out, n, "Saved on %s.", v->name);
}

static void default_status(char *out, size_t n)
{
    struct vfs_volume *v = vfs_volume(0);
    if (!v)
        ksnprintf(out, n, "There is no start-up disk, so changes last until you restart.");
    else
        ksnprintf(out, n, v->writable ? "Changes are saved on %s." : "%s is locked, so changes last until you restart.", v->name);
}

void panel_status(rect_t c, const char *msg, bool err)
{
    ui_fill(R(c.x, c.y + c.h - 20, c.w, 20), C_PLAT_LT);
    ui_hline(c.x, c.y + c.h - 20, c.w, C_PLAT_DK);
    ui_text_clipped(c.x + 8, c.y + c.h - 16, msg, c.w - 16, err ? C_ERROR : C_SHADOW);
}

/* A small round-cornered box in the looks that have such, as the Control
 * Manager's. false: this isn't one of them, and nothing was drawn. */
static bool made_soft(rect_t b, int round, bool on, bool enabled)
{
    if (!ROUNDED)
        return false;
    theme_box(b.x, b.y, b.x + b.w, b.y + b.h, round, theme_flatshade(on && enabled ? GEL : GEL_CLEAR), !enabled ? GEL_FAINT : on ? GEL_DEEP : GEL_LINE, GLASS, false);
    return true;
}

static void checkbox(int x, int y, const char *label, bool on)
{
    rect_t b = R(x, y + 2, 12, 12);
    if (made_soft(R(b.x - 1, b.y - 1, 14, 14), 3, on, true)) {
        if (on)
            theme_mark(MARK_CHECK, b.x - 2, b.y - 2, GEL_INK);
        ui_text(x + 18, y, label, C_BLACK);
        return;
    }
    ui_fill(b, C_WHITE);
    ui_frame(b, C_BLACK);
    if (on && LOOK != LOOK_SEVEN && LOOK != LOOK_MONO)
        theme_mark(MARK_CHECK, b.x - 2, b.y - 2, C_BLACK);
    else if (on)
        for (int i = 0; i < 8; i++) {           /* an X */
            ui_fill(R(b.x + 2 + i, b.y + 2 + i, 1, 1), C_BLACK);
            ui_fill(R(b.x + 9 - i, b.y + 2 + i, 1, 1), C_BLACK);
        }
    ui_text(x + 18, y, label, C_BLACK);
}

/* Up and down arrows in one 13 x 22 box, as the Control Manager's little arrows. */
static void little_arrows(rect_t a)
{
    if (made_soft(a, 6, false, true)) {
        theme_mark(MARK_UP, a.x - 1, a.y - 2, C_BLACK);
        theme_mark(MARK_DOWN, a.x - 1, a.y + a.h - 13, C_BLACK);
        return;
    }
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
    draw_panel_frame(r, "Keyboard");
    rect_t c = window_content(r);
    kb_n = kbd_layouts(kb_names, kb_ids, KB_MAX);
    ui_text(c.x + 20, c.y + 12, "Keyboard layout", C_BLACK);
    rect_t l = kb_list(c);
    ui_fill(l, C_WHITE);
    ui_frame(l, C_LINE);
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
    ui_frame(f, C_LINE);
    char utf[sizeof kb_try * 3 + 1];
    int n = macroman_to_utf8(kb_try, kb_len, utf, sizeof utf);
    utf[n] = 0;
    ui_text_clipped(f.x + 6, f.y + 5, utf, f.w - 12, C_BLACK);
    int cx = f.x + 6 + ui_text_width(utf);
    if (cx < f.x + f.w - 4)
        ui_vline(cx + 1, f.y + 4, 16, C_BLACK);     /* the insertion point */
    if (!kb_status[0])
        default_status(kb_status, sizeof kb_status);
    panel_status(c, kb_status, kb_err);
}

bool kbdpanel_choose(const char *layout)
{
    if (!kbd_choose(layout))
        return false;
    int e = settings_save();
    saved_status(kb_status, sizeof kb_status, e);
    kb_err = e != 0;
    kprintf("keyboard: layout %s\n", layout);
    return true;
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
    kbdpanel_choose(kb_names[i]);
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
static rect_t zone_popup(rect_t c);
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
static rect_t zone_popup(rect_t c) { return R(c.x + 104, c.y + 160, 250, 20); }
static rect_t check_rect(rect_t c, int i) { return R(c.x + 20, c.y + 196 + i * 22, 270, 18); }
static rect_t ask_button(rect_t c) { return R(c.x + c.w - 110, c.y + 193, 90, 24); }

/* The server sets the clock: there is nothing to type. */
static bool by_server(void) { return clock_network() && clock_state() == CLOCK_NETWORK; }

rect_t datepanel_zone(rect_t r) { return zone_popup(window_content(r)); }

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
    draw_panel_frame(r, "Date & Time");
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
    char net[96];
    const char *how = NULL;
    if (clock_state() == CLOCK_NETWORK && clock_net_when()) {
        DateTimeRec w;
        SecondsToDate(clock_net_when(), &w);
        if (clock_24h())
            ksnprintf(net, sizeof net, "Set over the internet at %02d:%02d.", w.hour, w.minute);
        else
            ksnprintf(net, sizeof net, "Set over the internet at %d:%02d %s.", (w.hour + 11) % 12 + 1, w.minute, w.hour < 12 ? "AM" : "PM");
        how = net;
    } else if (clock_net_state() == CLOCK_NET_ASKING)
        how = "Asking a time server\xc9";
    else if (clock_net_state() == CLOCK_NET_NO_ANSWER)
        how = "The time server did not answer. Ninefold asks again every minute.";
    if (!how)
        how = clock_state() == CLOCK_SET ? "Set since Ninefold started."
                    : clock_state() == CLOCK_RESUMED ? "Carried on from when Ninefold last ran. Check it, and click Set if it is behind."
                    : clock_network() ? "The clock sets itself once Ninefold is on a network. Or set it below."
            : "The clock has not been set. Choose the date and time below and click Set.";
    ui_text_clipped(c.x + 20, c.y + 34, how, c.w - 40, clock_state() == CLOCK_GUESS && !clock_network() ? C_ERROR : C_SHADOW);
    ui_rule(c.x + 16, c.y + 56, c.w - 32);

    ui_text(c.x + 20, dt_row_y(c, 0) + 3, "Date", C_BLACK);
    ui_text(c.x + 20, dt_row_y(c, 1) + 3, "Time", C_BLACK);
    for (int f = 0; f < NFIELDS; f++) {
        if (f == F_AMPM && clock_24h())
            continue;
        rect_t fr = field_rect(c, f);
        bool sel = f == field, dim = by_server();
        ui_fill(fr, sel ? C_HILITE : dim ? C_PLAT_LT : C_WHITE);
        ui_frame(fr, C_PLAT_DK);
        field_text(f, l, sizeof l);
        ui_text(fr.x + (fr.w - ui_text_width(l)) / 2, fr.y + 4, l, sel ? C_WHITE : dim ? C_SHADOW : C_BLACK);
    }
    little_arrows(arrows_rect(c, 0));
    little_arrows(arrows_rect(c, 1));
    rect_t b = set_button(c);
    if (by_server())
        ui_button_off(b, "Set");
    else
        ui_button(b, "Set", editing);
    if (!editing && !by_server())
        ui_text(b.x, dt_row_y(c, 0) + 3, "Click a field", C_SHADOW);

    ui_text(c.x + 20, zone_popup(c).y + 3, "Time zone", C_BLACK);
    ui_popup(zone_popup(c), zone_name(clock_zone()));
    if (zone_summer(clock_zone(), clock_utc()))
        ui_text(zone_popup(c).x + zone_popup(c).w + 10, zone_popup(c).y + 3, "Summer time", C_SHADOW);
    checkbox(check_rect(c, 0).x, check_rect(c, 0).y, "Set the clock over the internet", clock_network());
    checkbox(check_rect(c, 1).x, check_rect(c, 1).y, "24-hour clock", clock_24h());
    checkbox(check_rect(c, 2).x, check_rect(c, 2).y, "Show the clock in the menu bar", clock_in_menubar());
    if (clock_net_state() == CLOCK_NET_OK || clock_net_state() == CLOCK_NET_NO_ANSWER)
        ui_button(ask_button(c), "Set Now", false);
    else
        ui_button_off(ask_button(c), "Set Now");
    if (!dt_status[0])
        default_status(dt_status, sizeof dt_status);
    panel_status(c, dt_status, dt_err);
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
    for (int f = 0; f < NFIELDS && !by_server(); f++)
        if (!(f == F_AMPM && clock_24h()) && rect_contains(field_rect(c, f), x, y)) {
            begin_edit();
            if (f == F_AMPM)
                step(f, 1);
            field = f;
            typed = 0;
            return false;
        }
    for (int row = 0; row < 2 && !by_server(); row++) {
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
    if (rect_contains(ask_button(c), x, y)) {
        if (clock_net_state() == CLOCK_NET_OK || clock_net_state() == CLOCK_NET_NO_ANSWER)
            clock_net_ask();
        return true;
    }
    for (int i = 0; i < 3; i++)
        if (rect_contains(check_rect(c, i), x, y)) {
            bool h = clock_24h(), m = clock_in_menubar();
            if (i == 0) {
                clock_set_network(!clock_network());
                editing = false;
                field = -1;
            } else {
                if (i == 1) h = !h; else m = !m;
                clock_set_options(h, m);
            }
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
    if (by_server())
        return false;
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

/* ==== Milestone 12: Appearance, Sound and Network ========================== */

static void radio(int x, int y, const char *label, bool on, bool enabled)
{
    color_t ink = enabled ? C_BLACK : C_DISABLED;
    rect_t b = R(x, y + 2, 12, 12);
    /* a circle, 12 pixels across, from rows of the right widths */
    static const int half[12] = { 2, 4, 5, 5, 6, 6, 6, 6, 5, 5, 4, 2 };
    if (made_soft(R(b.x - 1, b.y - 1, 14, 14), 7, on, enabled)) {
        if (on)
            theme_mark(MARK_DOT, b.x - 2, b.y - 2, enabled ? GEL_INK : C_DISABLED);
        ui_text(x + 18, y, label, ink);
        return;
    }
    for (int i = 0; i < 12; i++) {
        ui_hline(b.x + 6 - half[i], b.y + i, 2 * half[i], C_WHITE);
        ui_hline(b.x + 6 - half[i], b.y + i, 1, ink);
        ui_hline(b.x + 5 + half[i], b.y + i, 1, ink);
    }
    ui_hline(b.x + 4, b.y, 4, ink);
    ui_hline(b.x + 4, b.y + 11, 4, ink);
    if (on)
        for (int i = 3; i < 9; i++)
            ui_hline(b.x + 6 - (i == 3 || i == 8 ? 2 : 3), b.y + i, i == 3 || i == 8 ? 4 : 6, ink);
    ui_text(x + 18, y, label, ink);
}

/* A horizontal slider: a track with a knob; value 0..100. */
void panel_slider(rect_t s, int value, bool enabled)
{
    int ty = s.y + s.h / 2 - 2;
    if (ROUNDED) {
        int k = s.x + (s.w - 11) * value / 100, m = s.y + s.h / 2;
        theme_box(s.x, m - 3, s.x + s.w, m + 3, 3, (struct shade){ C_TRACK, 0xffffff }, C_PLAT_DK, 0, false);
        if (enabled && k > s.x + 2)
            theme_box(s.x, m - 3, k + 6, m + 3, 3, theme_flatshade(GEL), GEL_DEEP, GLASS, false);
        made_soft(R(k - 2, m - 7, 15, 15), 8, false, enabled);
        return;
    }
    rect_t track = R(s.x, ty, s.w, 5);
    ui_fill(track, C_TRACK);
    ui_frame(track, enabled ? C_BLACK : C_DISABLED);
    if (enabled)
        ui_fill(R(s.x + 1, ty + 1, (s.w - 2) * value / 100, 3), C_FILL);
    int kx = s.x + (s.w - 11) * value / 100;
    rect_t k = R(kx, s.y, 11, s.h);
    ui_fill(k, C_PLAT);
    ui_frame(k, enabled ? C_BLACK : C_DISABLED);
    ui_bevel(R(k.x + 1, k.y + 1, k.w - 2, k.h - 2), C_WHITE, C_PLAT_DK);
}

int panel_slider_value(rect_t s, int x)
{
    int v = (x - s.x - 5) * 100 / (s.w - 11);
    return v < 0 ? 0 : v > 100 ? 100 : v;
}

static void note_saved(char *status, size_t n, bool *err)
{
    int e = settings_save();
    saved_status(status, n, e);
    *err = e != 0;
}

/* ---- Appearance ---------------------------------------------------------- */
static char ap_status[96];
static bool ap_err;

/* The themes (1.2: little pictures of them, in rows), then the rest */
enum { AP_COLS = 6, AP_W = 100, AP_H = 90, TH_W = 88, TH_H = 60 };
static int ap_rows(void) { return (theme_count() + AP_COLS - 1) / AP_COLS; }
/* Since 1.8 there are three leaves: the themes, the desktop pictures, and the rest. */
enum { AP_THEMES, AP_PICTURES, AP_REST, AP_LEAVES, AP_TOP = 40, AP_PAGE = 5 * AP_COLS, AP_PH = 82, AP_MOST = 90 };
static const char *const ap_leaf_name[AP_LEAVES] = { "Themes", "Desktop Pictures", "Text and Windows" };
static int ap_leaf, ap_page;
static rect_t ap_tab(rect_t c, int i) { return R(c.x + c.w / 2 - 210 + i * 140, c.y + 10, 140, 22); }
static rect_t ap_card(rect_t c, int i) { return R(c.x + 13 + i % AP_COLS * AP_W, c.y + AP_TOP + 6 + i / AP_COLS * AP_H, AP_W, AP_H); }
static rect_t ap_paper(rect_t c, int i) { return R(c.x + 13 + i % AP_COLS * AP_W, c.y + AP_TOP + 3 + i / AP_COLS * AP_PH, AP_W, AP_PH); }
static int ap_foot(rect_t c) { return c.y + AP_TOP + 14 + ap_rows() * AP_H; }
static rect_t ap_picture(rect_t c) { return R(c.x + 18, ap_foot(c) - 2, 280, 18); }
static rect_t ap_sunbox(rect_t c) { return R(c.x + 318, ap_foot(c) - 2, 290, 18); }
static rect_t ap_font(rect_t c) { return R(c.x + 150, c.y + 62, 190, 22); }
static rect_t ap_check(rect_t c, int i) { return R(c.x + 150, c.y + 108 + i * 48, 400, 18); }
static rect_t ap_turn(rect_t c, int i) { return R(c.x + c.w - 100 + i * 42, c.y + c.h - 48, 38, 20); }
static bool ap_sun = true;         /* appearance.sun: Porcelain turns into Nocturne at sunset, and back */
static bool ap_follow = true;      /* appearance.picture: the theme sets the desktop picture */

/* The themes' pictures (art/themes/views.jpg, by tools/themeviews.py), one
 * above the other: each is that theme's own window over its own desktop. */
extern const uint8_t theme_views_start[], theme_views_end[];
static const uint32_t *ap_views(void)
{
    static uint32_t *px;
    static bool tried;
    int w = 0, h = 0;
    if (!tried) {
        tried = true;
        if (image_decode(theme_views_start, (uint32_t)(theme_views_end - theme_views_start), &px, &w, &h) || w != TH_W || h != TH_H * theme_count()) {
            kprintf("appearance: the pictures are %dx%d\n", w, h);
            px = NULL;
        }
    }
    return px;
}

/* Theme i's picture, THEME_VIEW_W by THEME_VIEW_H, or NULL (also for the welcome, 1.9) */
const uint32_t *appearpanel_view(int i) { const uint32_t *v = ap_views(); return v ? v + i * TH_W * TH_H : NULL; }

/* ---- the desktop pictures, small ---- */
extern const uint8_t paper_views_start[], paper_views_end[];
#include "ui/paper_names.h"
static struct paper { char name[64], shown[64]; const uint32_t *px; bool tried; } *paper;
static int npaper;                      /* after the Living Desktop and the pattern */

static const uint32_t *paper_view(const char *name)     /* of one that came with Ninefold */
{
    static uint32_t *px;
    static bool tried;
    int w = 0, h = 0, n = (int)ARRAY_SIZE(paper_names);
    if (!tried) {
        tried = true;
        if (image_decode(paper_views_start, (uint32_t)(paper_views_end - paper_views_start), &px, &w, &h) || w != TH_W || h != TH_H * n)
            px = NULL;
    }
    for (int i = 0; px && i < n; i++)
        if (!strcmp(paper_names[i], name))
            return px + i * TH_W * TH_H;
    return NULL;
}

static bool ends(const char *s, size_t n, const char *with)     /* with: in small letters */
{
    size_t k = strlen(with);
    if (n <= k)
        return false;
    for (size_t i = 0; i < k; i++)
        if ((s[n - k + i] | 32) != (with[i] | 32))
            return false;
    return true;
}

static int paper_found(void *ctx, const struct vfs_dirent *e)
{
    size_t n = strlen(e->name);
    (void)ctx;
    if (e->dir || e->hidden || e->name[0] == '.' || n >= sizeof paper->name || !(ends(e->name, n, ".jpg") || ends(e->name, n, ".jpeg") || ends(e->name, n, ".png") || ends(e->name, n, ".bmp") || ends(e->name, n, ".webp")))
        return 0;
    int j = npaper++;
    for (; j && strcmp(paper[j - 1].name, e->name) > 0; j--)
        paper[j] = paper[j - 1];
    struct paper *p = &paper[j];
    memcpy(p->name, e->name, n + 1);
    memcpy(p->shown, e->name, n + 1);
    while (p->shown[--n] != '.')
        ;
    p->shown[n] = 0;
    p->px = paper_view(e->name);
    p->tried = p->px != NULL;
    return npaper == AP_MOST;
}

static void papers_look(void)
{
    if (!paper && !(paper = kzalloc(AP_MOST * sizeof *paper)))
        return;
    static uint32_t *own[AP_MOST];
    for (int i = 0; i < npaper; i++)            /* those made here are made again */
        if (paper[i].px && !paper_view(paper[i].name))
            own[i] = (uint32_t *)(uintptr_t)paper[i].px;
    for (int i = 0; i < AP_MOST; i++)
        kfree(own[i]), own[i] = NULL;
    npaper = ap_page = 0;
    vfs_list("/boot/" DESKTOP_PICTURES, paper_found, NULL);
}

static void paper_path(int i, char *out, size_t n) { ksnprintf(out, n, "/boot/%s/%s", DESKTOP_PICTURES, paper[i].name); }

/* One that somebody added: made small, one at a time, when nothing else is going on. */
bool appearpanel_idle(void)
{
    if (ap_leaf != AP_PICTURES || !paper)
        return false;
    for (int i = 0; i < npaper; i++) {
        if (paper[i].tried)
            continue;
        paper[i].tried = true;
        char at[200];
        uint8_t *data;
        uint32_t len, *px, *out;
        int w, h;
        paper_path(i, at, sizeof at);
        if (vfs_read_file(at, (void **)&data, &len, 32 * 1024 * 1024))
            return false;
        int e = image_decode(data, len, &px, &w, &h);
        kfree(data);
        if (e)
            return false;
        int cw = MIN(w, h * TH_W / TH_H), ch = MAX(cw * TH_H / TH_W, 1);
        if (cw > 0 && (out = kmalloc(TH_W * TH_H * 4))) {
            for (int y = 0; y < TH_H; y++)
                for (int x = 0; x < TH_W; x++) {        /* the mean of what it stands for */
                    int x0 = (w - cw) / 2 + x * cw / TH_W, x1 = MAX((w - cw) / 2 + (x + 1) * cw / TH_W, x0 + 1);
                    int y0 = (h - ch) / 2 + y * ch / TH_H, y1 = MAX((h - ch) / 2 + (y + 1) * ch / TH_H, y0 + 1);
                    uint64_t rr = 0, g = 0, b = 0, n = 0;
                    for (int v = y0; v < MIN(y1, h); v++)
                        for (int u = x0; u < MIN(x1, w); u++) {
                            uint32_t k = px[(size_t)v * (size_t)w + (size_t)u];
                            rr += k >> 16 & 255, g += k >> 8 & 255, b += k & 255, n++;
                        }
                    n = MAX(n, (uint64_t)1);
                    out[y * TH_W + x] = (uint32_t)(rr / n << 16 | g / n << 8 | b / n);
                }
            paper[i].px = out;
        }
        kfree(px);
        return true;
    }
    return false;
}

/* A small picture with its name under it, in a cell; the one that is chosen
 * has a ring round it and a pill behind its name. */
static void ap_one(rect_t k, const char *name, const uint32_t *px, color_t plain, bool on)
{
    char t[64];
    ksnprintf(t, sizeof t, "%s", name);
    for (size_t n = strlen(t); n > 4 && ui_text_width(t) > AP_W - 14; n--)
        memcpy(t + n - 4, "...", 4);
    int x = k.x + (k.w - TH_W) / 2, w = ui_text_width(t);
    if (on && theme_soft()) {
        theme_box(x - 4, k.y - 1, x + TH_W + 4, k.y + TH_H + 7, 5, theme_flatshade(C_HILITE), C_HILITE, 0, false);
        theme_box(k.x + (k.w - w) / 2 - 8, k.y + TH_H + 8, k.x + (k.w + w) / 2 + 8, k.y + TH_H + 24, 8, theme_flatshade(C_HILITE), C_HILITE, 0, false);
    } else if (on) {
        ui_fill(R(x - 4, k.y - 1, TH_W + 8, TH_H + 8), C_HILITE);
        ui_fill(R(k.x + (k.w - w) / 2 - 6, k.y + TH_H + 8, w + 12, 16), C_HILITE);
    }
    ui_frame(R(x - 1, k.y + 2, TH_W + 2, TH_H + 2), on ? C_WHITE : C_PLAT_DK);
    if (px)
        ui_blit(x, k.y + 3, TH_W, TH_H, px, TH_W);
    else
        ui_fill(R(x, k.y + 3, TH_W, TH_H), plain);
    ui_text(k.x + (k.w - w) / 2, k.y + TH_H + 8, t, on ? C_WHITE : C_BLACK);
}

static int papers_pages(void) { return (npaper + 2 + AP_PAGE - 1) / AP_PAGE; }
static bool paper_on(int i)             /* 0: the Living Desktop, 1: the pattern, then the pictures */
{
    char at[200];
    if (i < 2 || !appearance_picture()[0])
        return i == (appearance_living() ? 0 : appearance_picture()[0] ? -1 : 1);
    ksnprintf(at, sizeof at, "%s/%s", DESKTOP_PICTURES, paper[i - 2].name);
    return !strcmp(at, appearance_picture());
}

static void papers_draw(rect_t c)
{
    static uint32_t live[TH_W * TH_H], dots[TH_W * TH_H];
    if (!paper)
        papers_look();
    for (int i = ap_page * AP_PAGE; i < MIN(npaper + 2, (ap_page + 1) * AP_PAGE); i++) {
        rect_t k = ap_paper(c, i % AP_PAGE);
        if (i < 2)
            appearance_small(!i, i ? dots : live, TH_W, TH_H);
        ap_one(k, !i ? "Living Desktop" : i == 1 ? "Pattern" : paper[i - 2].shown, !i ? live : i == 1 ? dots : paper[i - 2].px, C_PLAT_DK, paper_on(i));
    }
    if (papers_pages() > 1) {
        ui_button(ap_turn(c, 0), "<", false);
        ui_button(ap_turn(c, 1), ">", false);
    }
}

static bool papers_click(rect_t c, int x, int y)
{
    if (!paper)
        return false;
    for (int i = 0; i < 2 && papers_pages() > 1; i++)
        if (rect_contains(ap_turn(c, i), x, y)) {
            ap_page = (ap_page + (i ? 1 : papers_pages() - 1)) % papers_pages();
            return true;
        }
    for (int i = ap_page * AP_PAGE; i < MIN(npaper + 2, (ap_page + 1) * AP_PAGE); i++) {
        if (!rect_contains(ap_paper(c, i % AP_PAGE), x, y))
            continue;
        if (paper_on(i))
            return false;
        char at[200];
        const char *msg = "";
        bool ok;
        if (i < 2) {
            ok = panel_set_mode(i ? 0 : 4);
        } else {
            paper_path(i - 2, at, sizeof at);
            ok = appearance_set_picture(at, &msg);
        }
        if (!ok && msg[0])
            ksnprintf(ap_status, sizeof ap_status, "%s", msg);
        else
            default_status(ap_status, sizeof ap_status);
        ap_err = !ok;
        return true;
    }
    return false;
}

static const struct { const char *label, *why; } ap_option[] = {
    { "Smooth text", "The edges of letters are softened." },
    { "Smooth windows", "Windows grow, shrink and roll up as they open and close." },
    { "Clock and weather on the desktop", "Click the clock for its cities and its town; drag it where you like." },
};
static bool ap_option_on(int i) { return !i ? fm_smooth_text : i == 1 ? zoom_smooth() : widget_on(); }

void appearpanel_draw(rect_t r)
{
    draw_panel_frame(r, "Appearance");
    rect_t c = window_content(r);
    for (int i = 0; i < AP_LEAVES; i++) {
        rect_t t = ap_tab(c, i);
        bool on = i == ap_leaf;
        int w = ui_text_width(ap_leaf_name[i]);
        if (theme_soft()) {
            theme_box(t.x, t.y, t.x + t.w - 4, t.y + t.h, 10, on ? theme_flatshade(C_HILITE) : (struct shade){ 0xffffff, C_PLAT }, on ? C_HILITE : C_PLAT_DK, 0, false);
        } else {
            ui_fill(R(t.x, t.y, t.w - 4, t.h), on ? C_HILITE : C_WHITE);
            ui_frame(R(t.x, t.y, t.w - 4, t.h), C_BLACK);
        }
        ui_text(t.x + (t.w - 4 - w) / 2, t.y + 4, ap_leaf_name[i], on ? C_WHITE : C_BLACK);
    }
    if (!ap_status[0])
        default_status(ap_status, sizeof ap_status);
    panel_status(c, ap_status, ap_err);
    if (ap_leaf == AP_PICTURES) {
        papers_draw(c);
        return;
    }
    if (ap_leaf == AP_REST) {
        ui_text(c.x + 150 - 12 - ui_text_width("System font"), ap_font(c).y + 3, "System font", C_BLACK);
        ui_popup(ap_font(c), fm_sysfont_name(fm_sysfont_index()));
        for (int i = 0; i < (int)ARRAY_SIZE(ap_option); i++) {
            rect_t k = ap_check(c, i);
            checkbox(k.x, k.y, ap_option[i].label, ap_option_on(i));
            ui_text(k.x + 18, k.y + 18, ap_option[i].why, C_SHADOW);
        }
        return;
    }
    const uint32_t *views = ap_views();
    for (int i = 0; i < theme_count(); i++)
        ap_one(ap_card(c, i), theme_at(i)->name, views ? views + i * TH_W * TH_H : NULL, theme_at(i)->hilite, i == theme_index());
    ui_rule(c.x + 12, ap_foot(c) - 10, c.w - 24);
    rect_t pc = ap_picture(c);
    checkbox(pc.x, pc.y, "Theme sets the desktop picture", ap_follow);
    if (PORCELAIN) {
        rect_t sb = ap_sunbox(c);
        checkbox(sb.x, sb.y, "Porcelain by day, Nocturne by night", ap_sun);
    }
}

/* Which of the two it is time for: by the sun where the weather is for, or
 * in the middle of Britain. */
static const char *ap_by_sun(void)
{
    struct sky_when w;
    living_now(&w);
    return sky_sun(w.minute, w.yday, w.lat) < -140 ? "Nocturne" : "Porcelain";     /* two degrees down: it is getting dark */
}

bool appearpanel_sun(void)
{
    if (!PORCELAIN || !ap_sun || !strcmp(ui_theme.name, ap_by_sun()))
        return false;
    theme_choose(ap_by_sun());
    wm_look_changed();
    if (ap_follow)
        appearance_theme_picture_now(ui_theme.picture);
    kprintf("appearance: the sun: %s\n", ui_theme.name);
    return true;
}

rect_t appearpanel_font_rect(rect_t r) { return ap_leaf == AP_REST ? ap_font(window_content(r)) : R(0, 0, 0, 0); }

/* Theme i (also from the Control Strip, 0.72); everything needs redrawing after. */
void appearpanel_choose(int i)
{
    if (i < 0 || i >= theme_count())
        return;
    theme_choose(theme_at(i)->name);
    wm_look_changed();
    if (PORCELAIN && strcmp(ui_theme.name, ap_by_sun())) {      /* this one, whatever the time */
        ap_sun = false;
        settings_set("appearance.sun", "off");
    }
    settings_set("appearance.theme", theme_at(i)->name);
    if (ap_follow)
        appearance_theme_picture(theme_at(i)->picture);   /* saves settings.txt itself */
    note_saved(ap_status, sizeof ap_status, &ap_err);
    kprintf("appearance: theme %s\n", theme_at(i)->name);
}

/* System font choice i; everything needs redrawing after. */
void appearpanel_font(int i)
{
    if (i < 0 || i == fm_sysfont_index())
        return;
    if (!fm_sysfont_choose(i)) {
        ksnprintf(ap_status, sizeof ap_status, "The font \"%s\" isn't in the System file.", fm_sysfont_name(i));
        ap_err = true;
        return;
    }
    uifonts_load();                         /* the desktop's own text */
    settings_set("appearance.font", fm_sysfont_name(i));
    note_saved(ap_status, sizeof ap_status, &ap_err);
    kprintf("appearance: system font %s\n", fm_sysfont_name(i));
}

/* true: everything needs redrawing (the colours or the text changed) */
bool appearpanel_click(rect_t r, int x, int y)
{
    rect_t c = window_content(r);
    for (int i = 0; i < AP_LEAVES; i++)
        if (rect_contains(ap_tab(c, i), x, y)) {
            if (i == AP_PICTURES)
                papers_look();
            bool other = i != ap_leaf;
            ap_leaf = i;
            return other;
        }
    if (ap_leaf == AP_PICTURES)
        return papers_click(c, x, y);
    if (ap_leaf == AP_REST) {
        for (int i = 0; i < (int)ARRAY_SIZE(ap_option); i++) {
            if (!rect_contains(ap_check(c, i), x, y))
                continue;
            if (!i) {
                fm_smooth_text = !fm_smooth_text;
                settings_set("appearance.smooth", fm_smooth_text ? "on" : "off");
            } else if (i == 1) {
                zoom_set_smooth(!zoom_smooth());
            } else {
                widget_set_on(!widget_on());
            }
            note_saved(ap_status, sizeof ap_status, &ap_err);
            return true;
        }
        return false;
    }
    for (int i = 0; i < theme_count(); i++)
        if (rect_contains(ap_card(c, i), x, y)) {
            if (i == theme_index())
                return false;
            appearpanel_choose(i);
            return true;
        }
    if (PORCELAIN && rect_contains(ap_sunbox(c), x, y)) {
        ap_sun = !ap_sun;
        settings_set("appearance.sun", ap_sun ? "on" : "off");
        appearpanel_sun();
        settings_set("appearance.theme", ui_theme.name);
        note_saved(ap_status, sizeof ap_status, &ap_err);
        return true;
    }
    if (rect_contains(ap_picture(c), x, y)) {
        ap_follow = !ap_follow;
        settings_set("appearance.picture", ap_follow ? "theme" : "own");
        if (ap_follow)
            appearance_theme_picture(ui_theme.picture);
        note_saved(ap_status, sizeof ap_status, &ap_err);
        return true;
    }
    return false;
}

/* ---- Sound ----------------------------------------------------------------- */
#define SN_MAX 16
#define SN_ROW 18
#define SN_ROWS 12
static char sn_names[SN_MAX][32];
static int sn_n;
static char sn_status[96];
static bool sn_err;

static rect_t sn_list(rect_t c) { return R(c.x + 20, c.y + 32, 170, SN_ROW * SN_ROWS + 4); }
static rect_t sn_slider(rect_t c, int i) { return R(c.x + 226, c.y + 50 + i * 56, c.w - 270, 15); }
static rect_t sn_check(rect_t c) { return R(c.x + 220, c.y + 150, 220, 18); }
static rect_t sn_ui_check(rect_t c) { return R(c.x + 220, c.y + 172, 240, 18); }
static rect_t sn_start_check(rect_t c) { return R(c.x + 220, c.y + 194, 240, 18); }
static bool chime(void) { return strcmp(settings_get("sound.startup", "on"), "off") != 0; }
void soundpanel_chime(void) { if (chime()) snd_ui(SND_UI_START); }

static int vol_pct(int32_t level) { return (int)((level & 0xffff) * 100 / 0x100); }
static int32_t pct_vol(int p) { uint32_t v = (uint32_t)(p * 0x100 / 100); return (int32_t)(v << 16 | v); }

/* The alert sounds: the named 'snd ' resources in the ROM and the System file. */
static void sn_scan(void)
{
    sn_n = 0;
    ResType t = FOUR_CC('s', 'n', 'd', ' ');
    int16_t n = CountResources(t);
    SetResLoad(false);
    for (int16_t i = 1; i <= n && sn_n < SN_MAX; i++) {
        Handle h = GetIndResource(t, i);
        uint8_t name[256];
        int16_t id;
        ResType ty;
        if (!h)
            continue;
        GetResInfo(h, &id, &ty, name);
        if (!name[0] || name[0] >= sizeof sn_names[0])
            continue;
        char s[32];
        memcpy(s, name + 1, name[0]);
        s[name[0]] = 0;
        bool dup = false;
        for (int k = 0; k < sn_n; k++)
            dup |= !strcmp(sn_names[k], s);
        if (!dup)
            memcpy(sn_names[sn_n++], s, sizeof s);
    }
    SetResLoad(true);
}

static void save_volumes(void);

/* For the Control Strip (0.72) */
int soundpanel_volume(void)
{
    int32_t o;
    GetDefaultOutputVolume(&o);
    return vol_pct(o);
}

void soundpanel_set_volume(int pct)
{
    SetDefaultOutputVolume(pct_vol(pct));
    save_volumes();
}

static void save_volumes(void)
{
    int32_t o, b;
    int16_t st;
    char v[8];
    GetDefaultOutputVolume(&o);
    GetSysBeepVolume(&b);
    SndGetSysBeepState(&st);
    ksnprintf(v, sizeof v, "%d", vol_pct(o));
    settings_set("sound.volume", v);
    ksnprintf(v, sizeof v, "%d", vol_pct(b));
    settings_set("sound.alertvolume", v);
    settings_set("sound.alerts", st ? "on" : "off");
    note_saved(sn_status, sizeof sn_status, &sn_err);
}

void soundpanel_draw(rect_t r)
{
    draw_panel_frame(r, "Sound");
    rect_t c = window_content(r);
    sn_scan();
    ui_text(c.x + 20, c.y + 12, "Alert sound", C_BLACK);
    rect_t l = sn_list(c);
    ui_fill(l, C_WHITE);
    ui_frame(l, C_LINE);
    for (int i = 0; i < sn_n && i < SN_ROWS; i++) {
        rect_t row = R(l.x + 2, l.y + 2 + i * SN_ROW, l.w - 4, SN_ROW);
        bool on = !strcmp(sn_names[i], snd_alert_name());
        if (on)
            ui_fill(row, C_HILITE);
        ui_text(row.x + 8, row.y + 2, sn_names[i], on ? C_WHITE : C_BLACK);
    }
    int32_t o, b;
    int16_t st;
    GetDefaultOutputVolume(&o);
    GetSysBeepVolume(&b);
    SndGetSysBeepState(&st);
    const char *label[2] = { "Output volume", "Alert volume" };
    int val[2] = { vol_pct(o), vol_pct(b) };
    for (int i = 0; i < 2; i++) {
        rect_t s = sn_slider(c, i);
        char t[48];
        ksnprintf(t, sizeof t, "%s: %d%%", label[i], val[i]);
        ui_text(s.x - 6, s.y - 20, t, C_BLACK);
        panel_slider(s, val[i], i == 0 || st);
    }
    rect_t k = sn_check(c);
    checkbox(k.x, k.y, "Play alert sounds", st != 0);
    rect_t u = sn_ui_check(c);
    checkbox(u.x, u.y, "Play interface sounds", snd_ui_sounds());
    rect_t a = sn_start_check(c);
    checkbox(a.x, a.y, "Play a chime at start-up", chime());
    char out[96];
    ksnprintf(out, sizeof out, "Sound output: %s", bluetooth_plays() ? "Bluetooth headphones or speaker" : audio_status);
    ui_text_clipped(c.x + 20, c.y + 262, out, c.w - 40, C_SHADOW);
    ui_text_clipped(c.x + 20, c.y + 280, "Click a sound to hear it. Without sound, an alert flashes the menu bar.",
                    c.w - 40, C_SHADOW);
    if (!sn_status[0])
        default_status(sn_status, sizeof sn_status);
    panel_status(c, sn_status, sn_err);
}

bool soundpanel_click(rect_t r, int x, int y)
{
    rect_t c = window_content(r), l = sn_list(c);
    if (rect_contains(l, x, y)) {
        int i = (y - l.y - 2) / SN_ROW;
        if (i < 0 || i >= sn_n)
            return false;
        snd_set_alert_name(sn_names[i]);
        settings_set("sound.alert", sn_names[i]);
        note_saved(sn_status, sizeof sn_status, &sn_err);
        snd_alert();                                /* let it be heard */
        return true;
    }
    for (int i = 0; i < 2; i++) {
        rect_t s = sn_slider(c, i);
        if (rect_contains(R(s.x - 4, s.y - 2, s.w + 8, s.h + 4), x, y)) {
            int32_t v = pct_vol(panel_slider_value(s, x));
            if (i == 0)
                SetDefaultOutputVolume(v);
            else
                SetSysBeepVolume(v);
            save_volumes();
            if (i == 1)
                snd_alert();
            return true;
        }
    }
    if (rect_contains(sn_check(c), x, y)) {
        int16_t st;
        SndGetSysBeepState(&st);
        SndSetSysBeepState(!st);
        save_volumes();
        return true;
    }
    if (rect_contains(sn_start_check(c), x, y)) {
        settings_set("sound.startup", chime() ? "off" : "on");
        note_saved(sn_status, sizeof sn_status, &sn_err);
        soundpanel_chime();
        return true;
    }
    if (rect_contains(sn_ui_check(c), x, y)) {
        snd_set_ui_sounds(!snd_ui_sounds());
        settings_set("sound.ui", snd_ui_sounds() ? "on" : "off");
        note_saved(sn_status, sizeof sn_status, &sn_err);
        snd_ui(SND_UI_MENU);                    /* what it sounds like */
        return true;
    }
    return false;
}

/* ---- Network ---------------------------------------------------------------- */
enum { NF_IP, NF_MASK, NF_ROUTER, NF_DNS, NNF };
static const char *const nf_label[NNF] = { "IP address", "Subnet mask", "Router", "DNS server" };
static const char *const nf_key[NNF] = { "net.ip", "net.mask", "net.router", "net.dns" };
static char nf_text[NNF][16];
static int nf_field = -1;
static bool nf_manual, nf_loaded, nf_dirty;
static char nw_status[96];
static bool nw_err;

static rect_t nw_how(rect_t c) { return R(c.x + 130, c.y + 80, 190, 22); }
static rect_t nw_field(rect_t c, int f) { return R(c.x + 130, c.y + 112 + f * 28, 140, 22); }
static rect_t nw_apply(rect_t c) { return R(c.x + c.w - 110, c.y + 240, 90, 22); }

#define LAMP_ON   0x2fae4a
#define LAMP_WAIT 0xe8a317
#define LAMP_BAD  0xd03030
#define LAMP_OFF  0xa8a8a8

/* The head of both panels: a picture (32 x 32, drawn by the caller), a
 * light, what is going on, and the particulars. */
static void net_head(rect_t c, color_t lamp, const char *what, const char *more, int w)
{
    ui_lamp(c.x + 66, c.y + 15, lamp);
    ui_text_clipped(c.x + 84, c.y + 12, what, w - 84, C_BLACK);
    ui_text_clipped(c.x + 84, c.y + 30, more, w - 84, C_SHADOW);
}

/* Two computers on one cable. */
static void net_picture(int x, int y, bool on)
{
    for (int i = 0; i < 2; i++) {
        rect_t m = R(x + i * 18, y + 2, 14, 12);
        ui_fill(m, 0xe6e6e6);
        ui_frame(m, C_BLACK);
        ui_fill(R(m.x + 2, m.y + 2, 10, 7), on ? C_HILITE : 0x808080);
        ui_hline(m.x + 3, m.y + 3, 3, 0xffffff);
        ui_fill(R(m.x + 5, m.y + 12, 4, 2), C_BLACK);
        ui_hline(m.x + 2, m.y + 14, 10, C_BLACK);
        ui_vline(m.x + 6, m.y + 15, 7, on ? LAMP_ON : C_PLAT_DK);
        ui_vline(m.x + 7, m.y + 15, 7, on ? LAMP_ON : C_PLAT_DK);
    }
    ui_fill(R(x, y + 24, 32, 2), on ? LAMP_ON : C_PLAT_DK);
    ui_fill(R(x + 6, y + 22, 2, 2), on ? LAMP_ON : C_PLAT_DK);
    ui_fill(R(x + 24, y + 22, 2, 2), on ? LAMP_ON : C_PLAT_DK);
    ui_fill(R(x + 13, y + 22, 6, 6), 0xe6e6e6);
    ui_frame(R(x + 13, y + 22, 6, 6), C_BLACK);
}

static void nw_load(void)
{
    if (nf_loaded)
        return;
    nf_loaded = true;
    const char *ip = settings_get("net.ip", "dhcp");
    nf_manual = strcmp(ip, "dhcp") != 0;
    for (int f = 0; f < NNF; f++) {
        const char *v = settings_get(nf_key[f], f == NF_MASK ? "255.255.255.0" : "");
        if (f == NF_IP && !nf_manual)
            v = "";
        ksnprintf(nf_text[f], sizeof nf_text[f], "%s", v);
    }
}

void netpanel_draw(rect_t r)
{
    draw_panel_frame(r, "Network");
    rect_t c = window_content(r);
    nw_load();
    char t[96], head[64];
    int speed;
    bool full;
    bool up = net_link(&speed, &full);
    struct net_config cfg;
    net_get_config(&cfg);
    struct wifi_status w;
    wifi_get_status(&w);
    const uint8_t *mac = net_mac();
    if (up) {
        ksnprintf(head, sizeof head, cfg.ip ? "Connected by cable" : "Asking the network for an address\xE2\x80\xA6");
        ksnprintf(t, sizeof t, "Ethernet, %d Mbit/s, %s duplex", speed, full ? "full" : "half");
    } else if (w.using_wifi) {
        ksnprintf(head, sizeof head, "Connected by Wi-Fi");
        ksnprintf(t, sizeof t, "No cable is plugged in.");
    } else {
        ksnprintf(head, sizeof head, "Not connected");
        ksnprintf(t, sizeof t, "%s", !strcmp(net_status, "no cable") ? "Plug in a network cable, or use Wi-Fi" : net_status);
        sentence(t);
        ksnprintf(t + strlen(t), sizeof t - strlen(t), ".");
    }
    bool on = cfg.ip && (up || w.using_wifi);
    net_picture(c.x + 20, c.y + 13, on);
    net_head(c, on ? LAMP_ON : up ? LAMP_WAIT : LAMP_OFF, head, t, c.w - 20);

    ui_group(R(c.x + 16, c.y + 56, c.w - 32, 174), "Internet address");
    ui_text(c.x + 32, nw_how(c).y + 3, "Configure", C_BLACK);
    ui_popup(nw_how(c), nf_manual ? "Manually" : "Using DHCP");
    uint32_t cur[NNF] = { cfg.ip, cfg.mask, cfg.gw, cfg.dns };
    for (int f = 0; f < NNF; f++) {
        rect_t fr = nw_field(c, f);
        ui_text(c.x + 32, fr.y + 4, nf_label[f], C_BLACK);
        char v[20];
        if (nf_manual) {
            ksnprintf(v, sizeof v, "%s", nf_text[f]);
        } else if (cur[f]) {
            net_format_ip(cur[f], v, sizeof v);
        } else {
            v[0] = 0;
        }
        bool sel = nf_manual && f == nf_field;
        ui_well(fr, nf_manual, sel);
        ui_text(fr.x + 6, fr.y + 4, v, nf_manual ? C_BLACK : C_SHADOW);
        if (sel)
            ui_vline(fr.x + 7 + ui_text_width(v), fr.y + 4, 15, C_BLACK);
    }
    int x = c.x + 300;
    ui_text(x, nw_field(c, 0).y + 4, "Hardware address", C_BLACK);
    if (mac)
        ksnprintf(t, sizeof t, "%02x:%02x:%02x:%02x:%02x:%02x", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    else
        ksnprintf(t, sizeof t, "Not available");
    ui_text(x, nw_field(c, 0).y + 21, t, C_SHADOW);
    if (!nf_manual && cfg.dhcp && cfg.lease_s) {
        unsigned min = (unsigned)(cfg.lease_s + 59) / 60;
        ui_text(x, nw_field(c, 2).y, "Address lent for", C_BLACK);
        if (min >= 120)
            ksnprintf(t, sizeof t, "%u more hours", min / 60);
        else
            ksnprintf(t, sizeof t, "%u more minute%s", min, min == 1 ? "" : "s");
        ui_text(x, nw_field(c, 2).y + 17, t, C_SHADOW);
    }
    if (nf_dirty)
        ui_button(nw_apply(c), "Apply", true);
    else
        ui_button_off(nw_apply(c), "Apply");
    if (!nw_status[0])
        default_status(nw_status, sizeof nw_status);
    panel_status(c, nw_status, nw_err);
}

static void nw_apply_now(void)
{
    uint32_t v[NNF] = { 0 };
    if (nf_manual) {
        for (int f = 0; f < NNF; f++)
            if ((nf_text[f][0] || f <= NF_MASK) && !net_parse_ip(nf_text[f], &v[f])) {
                ksnprintf(nw_status, sizeof nw_status, "%s: \"%s\" is not an address like 192.168.1.20.",
                          nf_label[f], nf_text[f]);
                nw_err = true;
                nf_field = f;
                return;
            }
        for (int f = 0; f < NNF; f++)
            settings_set(nf_key[f], nf_text[f]);
        net_set_static(v[NF_IP], v[NF_MASK], v[NF_ROUTER], v[NF_DNS]);
    } else {
        settings_set("net.ip", "dhcp");
        net_use_dhcp();
    }
    nf_dirty = false;
    note_saved(nw_status, sizeof nw_status, &nw_err);
    kprintf("net: %s (Network control panel)\n", nf_manual ? nf_text[NF_IP] : "DHCP");
}

/* The Configure pop-up menu: the desktop puts it up. */
rect_t netpanel_how_rect(rect_t r) { return nw_how(window_content(r)); }
bool netpanel_manual(void) { return nf_manual; }
void netpanel_set_manual(bool on)
{
    if (nf_manual == on)
        return;
    nf_manual = on;
    nf_dirty = true;
    nf_field = on ? NF_IP : -1;
}

bool netpanel_click(rect_t r, int x, int y)
{
    rect_t c = window_content(r);
    for (int f = 0; f < NNF; f++)
        if (nf_manual && rect_contains(nw_field(c, f), x, y)) {
            nf_field = f;
            return true;
        }
    if (nf_dirty && rect_contains(nw_apply(c), x, y)) {
        nw_apply_now();
        return true;
    }
    return false;
}

bool netpanel_key(uint8_t ch)
{
    if (ch == '\r' || ch == 0x03) {
        if (!nf_dirty)
            return false;
        nw_apply_now();
        return true;
    }
    if (!nf_manual)
        return false;
    if (ch == '\t') {
        nf_field = (nf_field + 1) % NNF;
        return true;
    }
    if (nf_field < 0)
        return false;
    char *s = nf_text[nf_field];
    size_t n = strlen(s);
    if (ch == 0x08) {
        if (!n)
            return false;
        s[n - 1] = 0;
    } else if ((ch >= '0' && ch <= '9') || ch == '.') {
        if (n + 1 >= sizeof nf_text[0])
            return false;
        s[n] = (char)ch;
        s[n + 1] = 0;
    } else {
        return false;
    }
    nf_dirty = true;
    return true;
}

/* The network's state changes on its own (a cable, an address): the panel
 * redraws when what it shows changes. */
bool netpanel_changed(void)
{
    static const char *last;
    static uint32_t last_ip, last_min;
    static bool last_wifi;
    struct net_config cfg;
    struct wifi_status w;
    net_get_config(&cfg);
    wifi_get_status(&w);
    bool ch = last != net_status || last_ip != cfg.ip || last_wifi != w.using_wifi || last_min != cfg.lease_s / 60;
    last = net_status;
    last_ip = cfg.ip;
    last_wifi = w.using_wifi;
    last_min = cfg.lease_s / 60;
    return ch;
}

/* ---- At start: what settings.txt says ---------------------------------------- */
static int atoi_simple(const char *s)
{
    int v = 0;
    while (*s >= '0' && *s <= '9' && v < 1000)
        v = v * 10 + (*s++ - '0');
    return v > 100 ? 100 : v;
}

void prefs_load(void)
{
    if (!settings_get("appearance.sun", NULL)) {        /* the first time with 2.0: its look */
        settings_set("appearance.theme", "Porcelain");
        settings_set("appearance.sun", "on");
        settings_save();
    }
    const char *t = settings_get("appearance.theme", NULL);
    if (t && !theme_choose(t))
        kprintf("appearance: no theme \"%s\"\n", t);
    fm_smooth_text = strcmp(settings_get("appearance.smooth", "on"), "off") != 0;
    const char *f = settings_get("appearance.font", NULL);
    if (f) {
        int i = fm_sysfont_find(f);
        if (i > 0 && fm_sysfont_choose(i))
            uifonts_load();
        else if (i < 0)
            kprintf("appearance: no system font \"%s\"\n", f);
    }
    ap_follow = strcmp(settings_get("appearance.picture", "theme"), "own") != 0;
    ap_sun = strcmp(settings_get("appearance.sun", "on"), "off") != 0;
    if (!appearpanel_sun() && ap_follow)
        appearance_theme_picture_now(ui_theme.picture);
    const char *a = settings_get("sound.alert", NULL);
    if (a)
        snd_set_alert_name(a);
    const char *s;
    if ((s = settings_get("sound.volume", NULL)))
        SetDefaultOutputVolume(pct_vol(atoi_simple(s)));
    if ((s = settings_get("sound.alertvolume", NULL)))
        SetSysBeepVolume(pct_vol(atoi_simple(s)));
    SndSetSysBeepState(strcmp(settings_get("sound.alerts", "on"), "off") != 0);
    snd_set_ui_sounds(strcmp(settings_get("sound.ui", "on"), "off") != 0);
}

/* ---- Wi-Fi ------------------------------------------------------------------- */
/* The networks the chip found, a name and password to join with, and what
 * the chip is doing. The work happens in the kernel's net thread; this
 * shows its snapshot (wifi_get_status) and sends it requests. */
#define WF_ROWS 8
#define WF_ROW 20
#define WF_HEAD 19
static struct wifi_status wf;
static char wf_name[33], wf_pass[64];
static int wf_field = 0;                /* 0: name, 1: password */
static bool wf_show, wf_loaded, wf_scanned;
static char wf_status[112];
static bool wf_err;

static int wf_top;                      /* the first network shown */
static rect_t wf_scan(rect_t c) { return R(c.x + c.w - 118, c.y + 17, 98, 22); }
static rect_t wf_list(rect_t c) { return R(c.x + 28, c.y + 76, c.w - 56, WF_HEAD + WF_ROWS * WF_ROW + 3); }
static rect_t wf_bar(rect_t c) { rect_t l = wf_list(c); return R(l.x + l.w - 16, l.y + WF_HEAD, 16, l.h - WF_HEAD); }
static rect_t wf_fieldr(rect_t c, int f) { return R(c.x + 130, c.y + 282 + f * 28, 200, 22); }
static rect_t wf_join(rect_t c) { return R(c.x + c.w - 118, c.y + 282, 98, 22); }
static rect_t wf_leave(rect_t c) { return R(c.x + c.w - 118, c.y + 311, 98, 22); }
static rect_t wf_showbox(rect_t c) { return R(c.x + 338, c.y + 313, 62, 18); }

static const char *const sec_name[] = { "Open", "WEP", "WPA", "WPA2", "WPA3" };

static void wf_load(void)
{
    if (wf_loaded)
        return;
    wf_loaded = true;
    ksnprintf(wf_name, sizeof wf_name, "%s", settings_get("wifi.ssid", ""));
    ksnprintf(wf_pass, sizeof wf_pass, "%s", settings_get("wifi.password", ""));
}

/* What is going on, and the light for it. */
static color_t wf_state_text(char *t, size_t n)
{
    switch (wf.state) {
    case WIFI_IDLE:
        ksnprintf(t, n, "Not connected");
        return LAMP_OFF;
    case WIFI_JOINING:
        ksnprintf(t, n, "Joining \"%s\"\xE2\x80\xA6", wf.ssid);
        return LAMP_WAIT;
    case WIFI_CONNECTED:
        ksnprintf(t, n, "Connected to \"%s\"", wf.ssid);
        return LAMP_ON;
    case WIFI_FAILED:
        ksnprintf(t, n, "Could not join \"%s\"", wf.ssid);       /* why: in the line at the bottom */
        return LAMP_BAD;
    default:
        ksnprintf(t, n, "Wi-Fi is not available");
        return LAMP_OFF;
    }
}

static int strength(int rssi) { return rssi >= -55 ? 4 : rssi >= -65 ? 3 : rssi >= -75 ? 2 : 1; }

static void padlock(int x, int y, color_t c)
{
    ui_hline(x + 2, y, 4, c);
    ui_vline(x + 1, y + 1, 4, c);
    ui_vline(x + 6, y + 1, 4, c);
    ui_fill(R(x, y + 5, 8, 6), c);
}

static void tick(int x, int y, color_t c)
{
    for (int i = 0; i < 9; i++)
        ui_vline(x + i, y + (i < 3 ? 5 + i : 10 - i), 2, c);
}

static void bars(int x, int y, int rssi, uint32_t on, uint32_t off)
{
    int n = strength(rssi);
    for (int i = 0; i < 4; i++) {
        int h = 4 + 3 * i;
        ui_fill(R(x + i * 5, y + 14 - h, 3, h), i < n ? on : off);
    }
}

void wifipanel_draw(rect_t r)
{
    draw_panel_frame(r, "Wi-Fi");
    rect_t c = window_content(r);
    wf_load();
    wifi_get_status(&wf);
    if (wf.present && !wf_scanned) {            /* look as soon as it opens */
        wf_scanned = true;
        if (!wf.nbss && !wf.scanning)
            wifi_request_scan();
    }
    char t[128], more[128];
    color_t lamp = wf_state_text(t, sizeof t);
    bool joined = wf.state == WIFI_CONNECTED;
    if (!wf.present)
        ksnprintf(more, sizeof more, "%s", wf.note[0] ? wf.note : "The Wi-Fi chip is not running");
    else if (joined && !wf.using_wifi)
        ksnprintf(more, sizeof more, "The network cable is used while it is plugged in");
    else if (joined)
        ksnprintf(more, sizeof more, "%s signal (%d dBm)", ((const char *[]){ "Weak", "Fair", "Good", "Excellent" })[strength(wf.rssi) - 1], wf.rssi);
    else
        ksnprintf(more, sizeof more, "%s, %02x:%02x:%02x:%02x:%02x:%02x", wf.chip,
                  wf.mac[0], wf.mac[1], wf.mac[2], wf.mac[3], wf.mac[4], wf.mac[5]);
    sentence(more);
    ui_waves(c.x + 20, c.y + 11, joined ? strength(wf.rssi) : 0, C_HILITE);
    net_head(c, lamp, t, more, c.w - 128);
    if (wf.present && !wf.scanning)
        ui_button(wf_scan(c), "Look Again", false);
    else
        ui_button_off(wf_scan(c), wf.present ? "Looking\xE2\x80\xA6" : "Look Again");

    ui_group(R(c.x + 16, c.y + 54, c.w - 32, 218), "Networks in range");
    rect_t l = wf_list(c), sb = wf_bar(c);
    ui_well(l, true, false);
    rect_t hd = R(l.x + 1, l.y + 1, l.w - 2, WF_HEAD - 2);
    ui_fill(hd, C_PLAT_LT);
    ui_hline(l.x, l.y + WF_HEAD - 1, l.w, C_BLACK);
    int xs = l.x + l.w - 206, xc = l.x + l.w - 122, xb = l.x + l.w - 58;
    ui_text(l.x + 24, l.y + 2, "Name", C_BLACK);
    ui_text(xs, l.y + 2, "Security", C_BLACK);
    ui_text(xc, l.y + 2, "Channel", C_BLACK);
    ui_text(xb, l.y + 2, "Signal", C_BLACK);
    wf_top = MAX(0, MIN(wf_top, wf.nbss - WF_ROWS));
    if (!wf.nbss)
        ui_text(l.x + 24, l.y + WF_HEAD + 6, wf.present ? (wf.scanning ? "Looking for networks\xE2\x80\xA6" : "No networks were found.")
                                             : "No networks can be shown.", C_SHADOW);
    for (int k = 0; k < WF_ROWS && wf_top + k < wf.nbss; k++) {
        const struct wifi_bss *b = &wf.bss[wf_top + k];
        rect_t row = R(l.x + 1, l.y + WF_HEAD + 1 + k * WF_ROW, l.w - 17, WF_ROW);
        bool sel = !strcmp(b->ssid, wf_name);
        color_t ink = sel ? C_WHITE : C_BLACK, soft = sel ? C_WHITE : C_SHADOW;
        ui_fill(row, sel ? C_HILITE : k & 1 ? 0xf4f4f6 : C_WHITE);
        if (joined && !strcmp(b->ssid, wf.ssid))
            tick(row.x + 7, row.y + 4, ink);
        ui_text_clipped(l.x + 24, row.y + 3, b->ssid, xs - l.x - 34, ink);
        if (b->security != WIFI_OPEN)
            padlock(xs, row.y + 4, soft);
        ui_text(xs + 13, row.y + 3, sec_name[b->security % 5], soft);
        ksnprintf(t, sizeof t, "%u", b->channel);
        ui_text(xc, row.y + 3, t, soft);
        bars(xb, row.y + 2, b->rssi, ink, sel ? 0x8a8ac0 : C_PLAT_DK);
    }
    /* the scroll bar: arrows at its ends, and the thumb between them if there is more */
    bool more_nets = wf.nbss > WF_ROWS;
    ui_fill(sb, more_nets && !ROUNDED ? C_PLAT_DK : C_PLAT_LT);
    ui_frame(sb, C_LINE);
    for (int e = 0; e < 2; e++) {
        rect_t a = R(sb.x, e ? sb.y + sb.h - 16 : sb.y, 16, 16);
        ui_fill(a, C_PLAT);
        ui_frame(a, C_LINE);
        for (int i = 0; i < 4 && !ROUNDED; i++)
            ui_hline(a.x + 7 - i, a.y + (e ? 9 - i : 6 + i), 2 * i + 2, more_nets ? C_BLACK : C_PLAT_DK);
        if (ROUNDED)
            theme_mark(e ? MARK_DOWN : MARK_UP, a.x, a.y, more_nets ? theme_mix(0x000000, C_PLAT, 70) : C_DISABLED);
    }
    if (more_nets) {
        int run = sb.h - 32 - 24, at = run * wf_top / (wf.nbss - WF_ROWS);
        rect_t th = R(sb.x, sb.y + 16 + at, 16, 24);
        if (ROUNDED)
            theme_box(th.x + 1, th.y, th.x + th.w - 1, th.y + th.h, 7, theme_flatshade(GEL), GEL_DEEP, GLASS_ACROSS, false);
        else {
            ui_fill(th, C_PLAT_LT);
            ui_frame(th, C_BLACK);
        }
        for (int i = 0; i < 3 && !ROUNDED; i++)
            ui_hline(th.x + 4, th.y + 8 + i * 3, 8, C_PLAT_DK);
    }

    static const char *const label[2] = { "Network name", "Password" };
    for (int f = 0; f < 2; f++) {
        rect_t fr = wf_fieldr(c, f);
        ui_text(c.x + 20, fr.y + 4, label[f], C_BLACK);
        char v[70];
        if (f == 1 && !wf_show) {
            size_t n = strlen(wf_pass), o = 0;
            for (size_t i = 0; i < n && o + 3 < sizeof v; i++) {   /* bullets */
                v[o++] = (char)0xE2; v[o++] = (char)0x80; v[o++] = (char)0xA2;
            }
            v[o] = 0;
        } else {
            ksnprintf(v, sizeof v, "%s", f ? wf_pass : wf_name);
        }
        ui_well(fr, true, f == wf_field);
        ui_text_clipped(fr.x + 6, fr.y + 4, v, fr.w - 12, C_BLACK);
        if (f == wf_field) {
            int w = ui_text_width(v);
            ui_vline(fr.x + 7 + (w < fr.w - 14 ? w : fr.w - 14), fr.y + 4, 15, C_BLACK);
        }
    }
    checkbox(wf_showbox(c).x, wf_showbox(c).y, "Show", wf_show);
    if (wf.present)
        ui_button(wf_join(c), "Join", true);
    else
        ui_button_off(wf_join(c), "Join");
    if (joined || wf.state == WIFI_JOINING)
        ui_button(wf_leave(c), "Disconnect", false);
    else
        ui_button_off(wf_leave(c), "Disconnect");
    if (!wf_status[0])
        ksnprintf(wf_status, sizeof wf_status,
                  "The password is kept in plain text in ninefold/settings.txt on the card.");
    if (wf.state == WIFI_FAILED && wf.failure[0] && !wf_err) {
        ksnprintf(t, sizeof t, "%s.", wf.failure);
        t[0] = (char)(t[0] >= 'a' && t[0] <= 'z' ? t[0] - 32 : t[0]);
        panel_status(c, t, true);
    } else {
        panel_status(c, wf_status, wf_err);
    }
}

static void wf_join_now(void)
{
    if (!wf_name[0]) {
        ksnprintf(wf_status, sizeof wf_status, "Choose a network or type its name.");
        wf_err = true;
        return;
    }
    size_t pl = strlen(wf_pass);
    if (pl && (pl < 8 || pl > 63) && pl != 64) {
        ksnprintf(wf_status, sizeof wf_status, "A WPA2 password has 8 to 63 characters.");
        wf_err = true;
        wf_field = 1;
        return;
    }
    settings_set("wifi.ssid", wf_name);
    settings_set("wifi.password", wf_pass);
    note_saved(wf_status, sizeof wf_status, &wf_err);
    wifi_request_join(wf_name, wf_pass);
    kprintf("wifi: join \"%s\" (Wi-Fi control panel)\n", wf_name);
}

bool wifipanel_click(rect_t r, int x, int y)
{
    rect_t c = window_content(r);
    if (wf.present && !wf.scanning && rect_contains(wf_scan(c), x, y)) {
        wifi_request_scan();
        wf_status[0] = 0;
        return true;
    }
    rect_t l = wf_list(c), sb = wf_bar(c);
    if (rect_contains(sb, x, y)) {              /* an arrow: a line; between them: a page */
        int run = sb.h - 32 - 24, more = wf.nbss - WF_ROWS;
        if (more <= 0)
            return false;
        int at = sb.y + 16 + run * wf_top / more;
        wf_top += y < sb.y + 16 ? -1 : y >= sb.y + sb.h - 16 ? 1 : y < at ? -WF_ROWS + 1 : y >= at + 24 ? WF_ROWS - 1 : 0;
        return true;                            /* (kept in range when drawn) */
    }
    if (rect_contains(l, x, y)) {
        int k = y < l.y + WF_HEAD + 1 ? -1 : (y - l.y - WF_HEAD - 1) / WF_ROW, i = wf_top + k;
        if (k >= 0 && k < WF_ROWS && i < wf.nbss && strcmp(wf_name, wf.bss[i].ssid)) {
            ksnprintf(wf_name, sizeof wf_name, "%s", wf.bss[i].ssid);
            bool saved = !strcmp(wf_name, settings_get("wifi.ssid", ""));
            ksnprintf(wf_pass, sizeof wf_pass, "%s", saved ? settings_get("wifi.password", "") : "");
            wf_field = wf.bss[i].security == WIFI_OPEN ? 0 : 1;
        }
        return true;
    }
    for (int f = 0; f < 2; f++)
        if (rect_contains(wf_fieldr(c, f), x, y)) {
            wf_field = f;
            return true;
        }
    if (rect_contains(wf_showbox(c), x, y)) {
        wf_show = !wf_show;
        return true;
    }
    if (wf.present && rect_contains(wf_join(c), x, y)) {
        wf_join_now();
        return true;
    }
    if ((wf.state == WIFI_CONNECTED || wf.state == WIFI_JOINING) && rect_contains(wf_leave(c), x, y)) {
        wifi_request_leave();
        settings_set("wifi.ssid", "");
        note_saved(wf_status, sizeof wf_status, &wf_err);
        return true;
    }
    return false;
}

bool wifipanel_key(uint8_t ch)
{
    if (ch == '\r' || ch == 0x03) {
        wf_join_now();
        return true;
    }
    if (ch == '\t') {
        wf_field ^= 1;
        return true;
    }
    char *s = wf_field ? wf_pass : wf_name;
    size_t cap = wf_field ? sizeof wf_pass : sizeof wf_name;
    size_t n = strlen(s);
    if (ch == 0x08) {
        if (!n)
            return false;
        s[n - 1] = 0;
    } else if (ch >= 0x20 && ch < 0x7F) {
        if (n + 1 >= cap)
            return false;
        s[n] = (char)ch;
        s[n + 1] = 0;
    } else {
        return false;
    }
    return true;
}

bool wifipanel_changed(void)
{
    struct wifi_status now;
    wifi_get_status(&now);
    bool ch = now.state != wf.state || now.scanning != wf.scanning || now.nbss != wf.nbss ||
              now.rssi != wf.rssi || now.present != wf.present || strcmp(now.note, wf.note) ||
              strcmp(now.failure, wf.failure) || now.using_wifi != wf.using_wifi;
    return ch;
}

/* ---- Bluetooth (docs/BLUETOOTH.md) --------------------------------------------- */
/* The headphones and speakers that are paired, then the ones found nearby.
 * The work is the kernel's bluetooth thread's (bthost.h). */
#define BP_ROWS 7
#define BP_ROW 22
static struct bluetooth_status bp;
static uint8_t bp_sel[6];
static bool bp_any, bp_looked, bp_err;
static char bp_status[96], bp_told[96];
static struct { const uint8_t *addr; const char *name; const struct bt_found *f; bool paired; } bp_row[BT_PAIRED_MAX + BT_FOUND_MAX];
static int bp_n;

static rect_t bp_look(rect_t c) { return R(c.x + c.w - 118, c.y + 17, 98, 22); }
static rect_t bp_list(rect_t c) { return R(c.x + 28, c.y + 76, c.w - 56, BP_ROWS * BP_ROW + 2); }
static rect_t bp_use(rect_t c) { return R(c.x + c.w - 118, c.y + 254, 98, 22); }
static rect_t bp_drop(rect_t c) { return R(c.x + c.w - 226, c.y + 254, 98, 22); }
static rect_t bp_on(rect_t c) { return R(c.x + 20, c.y + 256, 160, 18); }
static rect_t bp_get(rect_t c) { rect_t l = bp_list(c); return R(l.x + 16, l.y + 104, 130, 22); }

static void headphones(int x, int y, color_t band, color_t cup)
{
    for (int i = 0; i < 24; i++) {              /* the band: half a ring */
        int d = i < 12 ? 11 - i : i - 12, h = 0;
        while (h * h + d * d < 144)
            h++;
        ui_vline(x + 4 + i, y + 14 - h, d > 9 ? 9 : d > 6 ? 5 : 3, band);
    }
    for (int s = 0; s < 2; s++) {
        rect_t e = R(x + (s ? 23 : 1), y + 14, 8, 13);
        ui_fill(e, cup);
        ui_frame(e, C_BLACK);
        ui_vline(e.x + 2, e.y + 2, 6, C_WHITE);
    }
}

static const char *bp_kind(uint32_t kind)
{
    switch (kind >> 2 & 63) {
    case 1: case 2: return "Headset";
    case 5: case 10: return "Speaker";
    case 6: return "Headphones";
    case 8: return "Car";
    }
    return "Sound";
}

static void bp_rows(void)
{
    bp_n = 0;
    for (int i = 0; i < bp.npaired; i++) {
        bp_row[bp_n].addr = bp.paired[i].addr, bp_row[bp_n].name = bp.paired[i].name, bp_row[bp_n].f = NULL;
        for (int k = 0; k < bp.nfound; k++)
            if (!memcmp(bp.found[k].addr, bp.paired[i].addr, 6))
                bp_row[bp_n].f = &bp.found[k];
        bp_row[bp_n++].paired = true;
    }
    for (int k = 0; k < bp.nfound; k++) {
        bool known = !bp.found[k].sound;        /* a telephone or a keyboard: not for here */
        for (int i = 0; i < bp.npaired; i++)
            known |= !memcmp(bp.found[k].addr, bp.paired[i].addr, 6);
        if (known)
            continue;
        bp_row[bp_n].addr = bp.found[k].addr, bp_row[bp_n].name = bp.found[k].name;
        bp_row[bp_n].f = &bp.found[k], bp_row[bp_n++].paired = false;
    }
    if (bp_n && !bp_any)
        memcpy(bp_sel, bp_row[0].addr, 6), bp_any = true;
}
static int bp_chosen(void)
{
    for (int i = 0; i < bp_n; i++)
        if (bp_any && !memcmp(bp_row[i].addr, bp_sel, 6))
            return i;
    return -1;
}
static bool bp_busy_with(int i) { return i >= 0 && bp.state >= BT_CONNECTING && !memcmp(bp_row[i].addr, bp.peer, 6); }

static const char *bp_name(int i, char *t, size_t n)
{
    const uint8_t *a = bp_row[i].addr;
    if (bp_row[i].name[0])
        ksnprintf(t, n, "%s", bp_row[i].name);
    else
        ksnprintf(t, n, "%02x:%02x:%02x:%02x:%02x:%02x", a[5], a[4], a[3], a[2], a[1], a[0]);
    return t;
}

static color_t bp_state_text(char *t, size_t n)
{
    const char *who = bp.peer_name[0] ? bp.peer_name : "the device";
    if (!bp.possible)
        ksnprintf(t, n, "Bluetooth is not available");
    else if (!bp.on)
        ksnprintf(t, n, "Bluetooth is off");
    else if (bp.needs_firmware)
        ksnprintf(t, n, "Bluetooth is nearly ready");
    else if (bp.starting)
        ksnprintf(t, n, "Starting\xE2\x80\xA6");
    else if (bp.state == BT_OFF)
        ksnprintf(t, n, "Bluetooth did not start");
    else if (bp.state == BT_IDLE)
        ksnprintf(t, n, "Not connected");
    else if (bp.state >= BT_READY)
        ksnprintf(t, n, "Connected to \"%s\"", who);
    else
        ksnprintf(t, n, "%s \"%s\"\xE2\x80\xA6", bp.state == BT_PAIRING ? "Pairing with" : "Connecting to", who);
    return bp.state >= BT_READY ? LAMP_ON : bp.starting || bp.state > BT_IDLE ? LAMP_WAIT
         : bp.on && !bp.needs_firmware && bp.state == BT_OFF ? LAMP_BAD : LAMP_OFF;
}

void btpanel_draw(rect_t r)
{
    draw_panel_frame(r, "Bluetooth");
    rect_t c = window_content(r);
    bluetooth_get_status(&bp);
    bp_rows();
    bool up = bp.state != BT_OFF, wants = bp.possible && !up && !bp.starting && (bp.needs_firmware || !bp.on);
    if (up && !bp_looked && bp.state == BT_IDLE) {      /* look as soon as it opens */
        bp_looked = true;
        if (!bp.nfound && !bp.searching)
            bluetooth_search();
    }
    char t[128], more[128];
    color_t lamp = bp_state_text(t, sizeof t);
    if (bp.state == BT_PLAYING)
        ksnprintf(more, sizeof more, "All of Ninefold's sound goes there");
    else if (bp.state == BT_READY)
        ksnprintf(more, sizeof more, "Ready: sound will go there");
    else if (up)
        ksnprintf(more, sizeof more, "This computer is \"Ninefold\", %02x:%02x:%02x:%02x:%02x:%02x", bp.addr[5], bp.addr[4], bp.addr[3], bp.addr[2], bp.addr[1], bp.addr[0]);
    else
        ksnprintf(more, sizeof more, "%s", bp.note[0] ? bp.note : "Sound for wireless headphones and speakers");
    sentence(more);
    headphones(c.x + 20, c.y + 11, up ? 0x404048 : C_PLAT_DK, bp.state >= BT_READY ? C_HILITE : up ? 0x808088 : C_PLAT_DK);
    net_head(c, lamp, t, more, c.w - 128);
    if (up && !bp.searching && bp.state != BT_CONNECTING && bp.state != BT_PAIRING)
        ui_button(bp_look(c), "Look Again", false);
    else
        ui_button_off(bp_look(c), bp.searching ? "Looking\xE2\x80\xA6" : "Look Again");

    ui_group(R(c.x + 16, c.y + 54, c.w - 32, 190), "Headphones and speakers");
    rect_t l = bp_list(c);
    ui_well(l, true, false);
    if (wants && bp.needs_firmware) {
        static const char *const why[] = { "The Bluetooth chip needs a small program from its maker each time it", "starts. Ninefold may not include it, but can fetch it for you, once,",
                                           "from Raspberry Pi's own store on the internet (117 K)." };
        for (int i = 0; i < 3; i++)
            ui_text_clipped(l.x + 16, l.y + 22 + i * 18, why[i], l.w - 24, C_BLACK);
        if (btfirm_busy())
            ui_button_off(bp_get(c), "Fetching\xE2\x80\xA6");
        else
            ui_button(bp_get(c), "Get Firmware", true);
    } else if (!bp_n) {
        ui_text(l.x + 16, l.y + 8, !up ? "Nothing can be shown while Bluetooth is off." : bp.searching ? "Looking for headphones and speakers\xE2\x80\xA6"
                                   : "Nothing was found. Put it in pairing mode, and click Look Again.", C_SHADOW);
    }
    int sel = bp_chosen(), xk = l.x + l.w - 210, xs = l.x + l.w - 122, xb = l.x + l.w - 36;
    for (int i = 0; i < bp_n && i < BP_ROWS && !(wants && bp.needs_firmware); i++) {
        rect_t row = R(l.x + 1, l.y + 1 + i * BP_ROW, l.w - 2, BP_ROW);
        color_t ink = i == sel ? C_WHITE : C_BLACK, soft = i == sel ? C_WHITE : C_SHADOW;
        ui_fill(row, i == sel ? C_HILITE : i & 1 ? 0xf4f4f6 : C_WHITE);
        if (bp_busy_with(i) && bp.state >= BT_READY)
            tick(row.x + 7, row.y + 5, ink);
        ui_text_clipped(l.x + 24, row.y + 4, bp_name(i, t, sizeof t), xk - l.x - 34, ink);
        if (bp_row[i].f)
            ui_text(xk, row.y + 4, bp_kind(bp_row[i].f->kind), soft);
        ui_text(xs, row.y + 4, bp_busy_with(i) ? (bp.state >= BT_READY ? "Connected" : "Connecting") : bp_row[i].paired ? "Paired" : "New", soft);
        if (bp_row[i].f && bp_row[i].f->rssi)
            bars(xb, row.y + 3, bp_row[i].f->rssi + 10, ink, i == sel ? 0x8a8ac0 : C_PLAT_DK);
    }
    checkbox(bp_on(c).x, bp_on(c).y, "Bluetooth on", bp.on);
    if (up && sel >= 0)
        ui_button(bp_use(c), bp_busy_with(sel) ? "Disconnect" : "Connect", true);
    else
        ui_button_off(bp_use(c), "Connect");
    if (sel >= 0 && bp_row[sel].paired)
        ui_button(bp_drop(c), "Forget", false);
    else
        ui_button_off(bp_drop(c), "Forget");
    bool bad = up && bp.state == BT_IDLE && bp.note[0];
    if (btfirm_text()[0] && (wants || btfirm_busy())) {
        panel_status(c, btfirm_text(), btfirm_failed());
    } else if (bad) {
        ksnprintf(t, sizeof t, "%s: %s.", bp.peer_name[0] ? bp.peer_name : "The device", bp.note);
        panel_status(c, t, true);
    } else {
        panel_status(c, bp_status[0] ? bp_status : "Hold the button on the headphones or speaker until its light flashes: that is pairing mode.", bp_err);
    }
    ksnprintf(bp_told, sizeof bp_told, "%s", btfirm_text());
}

static void bp_connect_now(void)
{
    int i = bp_chosen();
    if (i < 0 || bp.state == BT_OFF)
        return;
    if (bp_busy_with(i))
        bluetooth_disconnect();
    else
        bluetooth_connect(bp_row[i].addr);
}

bool btpanel_click(rect_t r, int x, int y, bool twice)
{
    rect_t c = window_content(r), l = bp_list(c);
    bool up = bp.state != BT_OFF;
    int sel = bp_chosen();
    if (bp.possible && rect_contains(bp_on(c), x, y)) {
        settings_set("bluetooth", bp.on ? "off" : "on");
        note_saved(bp_status, sizeof bp_status, &bp_err);
        bluetooth_turn(!bp.on);
        bp_looked = false;
    } else if (up && !bp.searching && rect_contains(bp_look(c), x, y)) {
        bluetooth_search();
        bp_status[0] = 0;
    } else if (!up && bp.needs_firmware && !btfirm_busy() && rect_contains(bp_get(c), x, y)) {
        btfirm_get();
    } else if (up && rect_contains(bp_use(c), x, y)) {
        bp_connect_now();
    } else if (sel >= 0 && bp_row[sel].paired && rect_contains(bp_drop(c), x, y)) {
        bluetooth_forget(bp_row[sel].addr);
    } else if (rect_contains(l, x, y) && (y - l.y - 1) / BP_ROW < MIN(bp_n, BP_ROWS)) {
        int i = (y - l.y - 1) / BP_ROW;
        bool same = i == sel;
        memcpy(bp_sel, bp_row[i].addr, 6);
        bp_any = true;
        if (same && twice && !bp_busy_with(i))
            bp_connect_now();
    } else {
        return false;
    }
    return true;
}

bool btpanel_key(uint8_t ch)
{
    int i = MIN(bp_n, BP_ROWS), s = bp_chosen();
    if (ch == '\r' || ch == 0x03) {
        bp_connect_now();
        return true;
    }
    if ((ch == 0x1e || ch == 0x1f) && i) {      /* the arrows up and down */
        s = MAX(0, MIN(i - 1, s + (ch == 0x1e ? -1 : 1)));
        memcpy(bp_sel, bp_row[s].addr, 6);
        return true;
    }
    return false;
}

bool btpanel_changed(void)
{
    static struct bluetooth_status now;
    bluetooth_get_status(&now);
    return now.news != bp.news || now.starting != bp.starting || now.on != bp.on || strcmp(bp_told, btfirm_text());
}

/* For the Control Strip: "Connect to X" or "Disconnect X", or false if nothing is paired. */
bool btpanel_offer(char *t, size_t n)
{
    static struct bluetooth_status s;
    bluetooth_get_status(&s);
    bool on = s.state >= BT_CONNECTING;
    const char *who = on ? s.peer_name : s.npaired ? s.paired[0].name : "";
    if (s.state == BT_OFF || (!on && !s.npaired))
        return false;
    ksnprintf(t, n, "%s %s", on ? "Disconnect" : "Connect to", who[0] ? who : "Bluetooth");
    return true;
}
void btpanel_offered(void)
{
    static struct bluetooth_status s;
    bluetooth_get_status(&s);
    if (s.state >= BT_CONNECTING)
        bluetooth_disconnect();
    else if (s.npaired)
        bluetooth_connect(s.paired[0].addr);
}

/* ---- Chooser (0.72; docs/DESKTOP.md) ----------------------------------------
 * Programs print to "PDF File" (src/mac68k/printing.inc) or to the printer
 * Press Room found on the network (docs/PRINTING.md). The Chooser picks
 * which, the paper a new print record starts with ("print.paper")
 * and the disk whose Printouts folder takes the files ("print.volume"). */
#define CH_MAXV 6
static char ch_status[96];
static bool ch_err;

static rect_t ch_list(rect_t c) { return R(c.x + 20, c.y + 32, 150, 120); }
static rect_t ch_paper(rect_t c, int i) { return R(c.x + 200, c.y + 36 + i * 22, 140, 18); }
static rect_t ch_vol(rect_t c, int i) { return R(c.x + 200, c.y + 124 + i * 22, c.w - 220, 18); }

/* The writable FAT volumes, in order: at most CH_MAXV. */
static int ch_volumes(struct vfs_volume **out)
{
    int n = 0;
    for (int i = 0; i < vfs_volume_count() && n < CH_MAXV; i++) {
        struct vfs_volume *v = vfs_volume(i);
        if (v && v->kind == VFS_FAT && v->writable && !v->image[0])
            out[n++] = v;
    }
    return n;
}

static rect_t ch_find(rect_t c) { return R(c.x + 20, c.y + 162, 150, 22); }
static bool ch_to_printer(void) { return !strcmp(settings_get("print.to", "pdf"), "printer") && settings_get("print.name", "")[0]; }

static bool ch_is_volume(int i, int nv, struct vfs_volume **vs)
{
    const char *want = settings_get("print.volume", "");
    bool any = false;
    for (int k = 0; k < nv; k++)
        any |= !strcmp(vs[k]->name, want);
    return any ? !strcmp(vs[i]->name, want) : i == 0;     /* unknown or unset: the start-up card */
}

void chooser_draw(rect_t r)
{
    draw_panel_frame(r, "Chooser");
    rect_t c = window_content(r);
    ui_fill(c, C_PLAT);
    rect_t l = ch_list(c);
    ui_text(l.x, l.y - 20, "Printer", C_BLACK);
    ui_fill(l, C_WHITE);
    ui_frame(l, C_LINE);
    bool real = ch_to_printer();
    rect_t row = R(l.x + 2, l.y + 2, l.w - 4, 52);
    if (!real)
        ui_fill(row, C_HILITE);
    /* a page with a folded corner, drawn */
    int px = row.x + (row.w - 24) / 2, py = row.y + 4;
    ui_fill(R(px, py, 24, 30), C_WHITE);
    ui_frame(R(px, py, 24, 30), C_BLACK);
    ui_fill(R(px + 16, py, 8, 8), real ? C_WHITE : C_HILITE);
    for (int i = 0; i < 8; i++)
        ui_hline(px + 16, py + i, i + 1, C_WHITE);
    ui_hline(px + 16, py + 8, 8, C_BLACK);
    ui_vline(px + 16, py, 8, C_BLACK);
    for (int i = 0; i < 4; i++)
        ui_hline(px + 4, py + 12 + i * 4, 15, C_SHADOW);
    ui_fill(R(px + 3, py + 25, 9, 4), 0xd03030);                 /* the "PDF" tag */
    int tw = ui_text_width("PDF File");
    ui_text(row.x + (row.w - tw) / 2, row.y + 36, "PDF File", real ? C_BLACK : C_WHITE);
    const char *pname = settings_get("print.name", "");
    if (pname[0]) {                     /* the one Press Room found */
        char t[64];
        row.y += 56;
        if (real)
            ui_fill(row, C_HILITE);
        px = row.x + (row.w - 32) / 2, py = row.y + 5;
        ui_fill(R(px + 7, py, 18, 12), C_WHITE), ui_frame(R(px + 7, py, 18, 12), C_BLACK);
        ui_fill(R(px, py + 11, 32, 13), 0xd8dce6), ui_frame(R(px, py + 11, 32, 13), C_BLACK);
        ui_fill(R(px + 5, py + 18, 22, 3), C_BLACK), ui_fill(R(px + 25, py + 14, 3, 2), 0x30b040);
        ui_fill(R(px + 7, py + 20, 18, 8), C_WHITE), ui_frame(R(px + 7, py + 20, 18, 8), C_BLACK);
        ksnprintf(t, sizeof t, "%s", pname);
        for (int k = (int)strlen(t); k > 1 && ui_text_width(t) > row.w - 8; k--)
            t[k - 2] = '.', t[k - 1] = 0;
        ui_text(row.x + (row.w - ui_text_width(t)) / 2, row.y + 36, t, real ? C_WHITE : C_BLACK);
    }
    ui_button(ch_find(c), "Find a Printer...", false);

    bool a4 = !strcmp(settings_get("print.paper", "letter"), "a4");
    ui_text(c.x + 200, c.y + 12, "Paper for new documents", C_BLACK);
    radio(ch_paper(c, 0).x, ch_paper(c, 0).y, "US Letter", !a4, true);
    radio(ch_paper(c, 1).x, ch_paper(c, 1).y, "A4", a4, true);
    ui_text(c.x + 200, c.y + 100, "Save printouts on", C_BLACK);
    struct vfs_volume *vs[CH_MAXV];
    int nv = ch_volumes(vs);
    for (int i = 0; i < nv; i++) {
        char t[64];
        ksnprintf(t, sizeof t, "%s, in Printouts", vs[i]->name);
        radio(ch_vol(c, i).x, ch_vol(c, i).y, t, ch_is_volume(i, nv, vs), true);
    }
    if (!nv)
        ui_text(c.x + 200, c.y + 124, "No disk can be written to.", C_SHADOW);
    wrap(c.x + 20, c.y + 192, c.w - 40,
         real ? "What you print goes to this printer. Page Setup chooses the paper for each document."
              : "What you print becomes a PDF file. Page Setup chooses the paper for each document.", C_SHADOW);
    if (!ch_status[0])
        default_status(ch_status, sizeof ch_status);
    panel_status(c, ch_status, ch_err);
}

bool chooser_click(rect_t r, int x, int y)
{
    rect_t c = window_content(r), l = ch_list(c);
    if (rect_contains(ch_find(c), x, y)) {
        proc_request_open("/boot/Applications/Press Room");
        return false;
    }
    if (rect_contains(l, x, y) && y < l.y + 114) {
        bool second = y >= l.y + 58;
        if (!second || settings_get("print.name", "")[0])
            settings_set("print.to", second ? "printer" : "pdf");
        note_saved(ch_status, sizeof ch_status, &ch_err);
        return true;
    }
    for (int i = 0; i < 2; i++)
        if (rect_contains(ch_paper(c, i), x, y)) {
            settings_set("print.paper", i ? "a4" : "letter");
            note_saved(ch_status, sizeof ch_status, &ch_err);
            return true;
        }
    struct vfs_volume *vs[CH_MAXV];
    int nv = ch_volumes(vs);
    for (int i = 0; i < nv; i++)
        if (rect_contains(ch_vol(c, i), x, y)) {
            settings_set("print.volume", vs[i]->name);
            note_saved(ch_status, sizeof ch_status, &ch_err);
            return true;
        }
    return false;
}

/* ---- Sharing (0.86; src/net/share.c, docs/SHARING.md) --------------------
 * On or off, where to go from another computer, the password, and a QR
 * code of the address for a phone's camera. */
static char sh_status[96];
static bool sh_err;

static rect_t sh_check(rect_t c) { return R(c.x + 20, c.y + 14, 330, 18); }
static rect_t sh_new(rect_t c) { return R(c.x + 20, c.y + 146, 130, 24); }

static bool sh_on(void) { return !strcmp(settings_get("share.on", "off"), "on"); }

void sharing_load(void) { share_configure(sh_on(), settings_get("share.password", "")); }

void sharepanel_draw(rect_t r)
{
    draw_panel_frame(r, "Sharing");
    rect_t c = window_content(r);
    bool on = sh_on();
    struct share_status s;
    struct net_config cfg;
    share_get_status(&s);
    net_get_config(&cfg);
    checkbox(sh_check(c).x, sh_check(c).y, "Share this computer's files on the local network", on);
    ui_rule(c.x + 16, c.y + 42, c.w - 32);
    char ip[20], url[40] = "";
    if (cfg.ip && net_ready()) {
        net_format_ip(cfg.ip, ip, sizeof ip);
        ksnprintf(url, sizeof url, "http://%s/", ip);
    }
    const char *pw = settings_get("share.password", "");
    if (!on) {
        ui_text(c.x + 20, c.y + 54, "Turn this on to get files on and off this", C_BLACK);
        ui_text(c.x + 20, c.y + 72, "computer from any other computer or phone", C_BLACK);
        ui_text(c.x + 20, c.y + 90, "in the house, with its web browser.", C_BLACK);
    } else if (!url[0]) {
        ui_text(c.x + 20, c.y + 54, "Waiting for the network:", C_BLACK);
        ui_text_clipped(c.x + 20, c.y + 72, net_status, 300, C_SHADOW);
    } else {
        ui_text(c.x + 20, c.y + 54, "In a web browser there, go to", C_BLACK);
        ui_text_font(c.x + 20, c.y + 72, url, C_BLACK, 0, 1);
        uint8_t m[QR_SIDE][QR_SIDE];
        if (qr_make(url, m)) {
            enum { PX = 4, EDGE = 14 };
            rect_t q = R(c.x + c.w - 20 - QR_SIDE * PX - 2 * EDGE, c.y + 52, QR_SIDE * PX + 2 * EDGE, QR_SIDE * PX + 2 * EDGE);
            ui_fill(q, C_WHITE);
            ui_frame(q, C_PLAT_DK);
            for (int y = 0; y < QR_SIDE; y++)
                for (int x = 0; x < QR_SIDE; x++)
                    if (m[y][x])
                        ui_fill(R(q.x + EDGE + x * PX, q.y + EDGE + y * PX, PX, PX), C_BLACK);
            ui_text(q.x + 2, q.y + q.h + 4, "Or point a phone at this", C_SHADOW);
        }
    }
    if (on) {
        ui_text(c.x + 20, c.y + 100, "and type this password:", C_BLACK);
        ui_text_font(c.x + 20, c.y + 118, pw, C_BLACK, 0, 1);
        ui_button(sh_new(c), "New Password", false);
        char t[96];
        ksnprintf(t, sizeof t, "%u sent, %u received", s.sent, s.received);
        ui_text(c.x + 20, c.y + 184, t, C_SHADOW);
        if (s.refused)
            ksnprintf(t, sizeof t, "%u wrong password%s", s.refused, s.refused == 1 ? "" : "s");
        ui_text_clipped(c.x + 20, c.y + 202, s.last[0] ? s.last : s.refused ? t : "", 280, C_SHADOW);
    }
    if (!sh_status[0])
        ksnprintf(sh_status, sizeof sh_status, "Only computers on this network can connect. Nothing can be deleted from there.");
    panel_status(c, sh_status, sh_err);
}

static bool sh_new_password(void)
{
    char pw[SHARE_PASSWORD_MAX + 1];
    if (!share_new_password(pw, sizeof pw)) {
        ksnprintf(sh_status, sizeof sh_status, "This computer gave no random numbers to make a password from.");
        sh_err = true;
        return false;
    }
    settings_set("share.password", pw);
    return true;
}

void sharepanel_toggle(void)
{
    bool on = sh_on();
    if (!on && !settings_get("share.password", "")[0] && !sh_new_password())
        return;
    settings_set("share.on", on ? "off" : "on");
    sharing_load();
    note_saved(sh_status, sizeof sh_status, &sh_err);
}

bool sharepanel_click(rect_t r, int x, int y)
{
    rect_t c = window_content(r);
    bool on = sh_on();
    if (rect_contains(sh_check(c), x, y)) {
        sharepanel_toggle();
        return true;
    } else if (on && rect_contains(sh_new(c), x, y)) {
        if (!sh_new_password())
            return true;
    } else {
        return false;
    }
    sharing_load();
    note_saved(sh_status, sizeof sh_status, &sh_err);
    return true;
}

bool sharepanel_changed(void)
{
    static struct share_status was;
    static uint32_t ip;
    static const char *net;
    struct share_status s;
    struct net_config cfg;
    share_get_status(&s);
    net_get_config(&cfg);
    bool ch = s.sent != was.sent || s.received != was.received || s.refused != was.refused || s.changes != was.changes ||
              cfg.ip != ip || net != net_status;
    was = s;
    ip = cfg.ip;
    net = net_status;
    return ch;
}
