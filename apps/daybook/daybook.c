/*
 * Daybook - a calendar with reminders (0.81; original code;
 * docs/NATIVE.md). It keeps a text file, ninefold/Preferences/Calendar
 * (src/toolbox/agenda.h); the Finder reads the same file and shows the
 * reminders, so they come up whatever is running.
 */
#include "apps/common/app.h"
#include "toolbox/agenda.h"

enum { M_FILE = 129, M_EDIT = 130, M_GO = 131 };
enum { W0 = 900, H0 = 600, SIDE = 300, GX = 14, GY = 78, LISTY = 74, ROWH = 36, LISTN = 5, EDY = 280 };
#define W (app->w)                      /* as the window is now (1.6) */
#define H (app->h)
#define X (W - SIDE)
#define CW ((X - 26) / 7)              /* a day */
#define CH ((H - 96) / 6)
enum { B_PREV = 1, B_TODAY, B_NEXT, B_NEW, B_DELETE, B_HM, B_HP, B_MM, B_MP, B_LM, B_LP, B_ALLDAY, B_REPEAT, B_REMIND };
enum { MAXEV = 600 };
static struct agenda_event ev[MAXEV];
static int nev, sel = -1;               /* the event being looked at */
static int32_t day, today;              /* the day chosen */
static int year, month;                 /* the month shown */
static bool changed, h24, readonly, fresh;      /* fresh: typing replaces "New event" */
static uint32_t changed_at;
static struct app_field title = { NULL, 80, 0 };
static const uint32_t colours[6] = { 0x5a62d8, 0xd8484e, 0x2f9a5c, 0xd88a1c, 0xa050c0, 0x2a94b8 };
static const char *const months[12] = { "January", "February", "March", "April", "May", "June", "July", "August",
                                        "September", "October", "November", "December" };
static const char *const days[7] = { "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday" };
static const int16_t reminds[] = { -1, 0, 5, 15, 30, 60, 120, 1440 };
static const char *const remind_names[] = { "None", "When it starts", "5 minutes before", "15 minutes before", "30 minutes before",
                                            "An hour before", "2 hours before", "A day before" };
static const char *const repeat_names[] = { "Once", "Every day", "Every week", "Every month", "Every year", "Monday to Friday" };

/* ---- the file ---- */
static void load(void)
{
    static char buf[MAXEV * 120];
    int32_t n = app_load("Calendar", buf, sizeof buf);
    nev = n > 0 ? ag_read(buf, (uint32_t)n, ev, MAXEV) : 0;
}
static void save(void)
{
    static char buf[MAXEV * 120 + 200];
    if (!changed)
        return;
    int n = (int)strlen("# Daybook's events: docs/NATIVE.md\r");
    memcpy(buf, "# Daybook's events: docs/NATIVE.md\r", (size_t)n);
    for (int i = 0; i < nev; i++) {
        int y, m, d;
        char t[8] = "--:--", r[8] = "none";
        ag_date(ev[i].day, &y, &m, &d);
        if (ev[i].minute >= 0)
            ksnprintf(t, sizeof t, "%02d:%02d", ev[i].minute / 60, ev[i].minute % 60);
        if (ev[i].remind >= 0)
            ksnprintf(r, sizeof r, "%04d", ev[i].remind);
        n += ksnprintf(buf + n, sizeof buf - (size_t)n, "%04d-%02d-%02d %s %04d %s %s %d %s\r", y, m, d, t, ev[i].length,
                       ag_repeat[ev[i].repeat], r, ev[i].colour, ev[i].text);
    }
    FSSpec spec;
    if (app_pref("Calendar", &spec) || app_write(&spec, buf, n, FOUR_CC('N', 'f', 'D', 'b'), FOUR_CC('T', 'E', 'X', 'T')))
        readonly = true;
    changed = false;
    NFRemindersChanged();
}
static void touch(void)
{
    changed = true;
    changed_at = TickCount();
    app_dirty = true;
}

/* ---- days ---- */
static int on_day(int32_t d, int *list, int max)       /* its events in order: all-day ones, then by time */
{
    int n = 0;
    for (int i = 0; i < nev; i++) {
        if (!ag_on(&ev[i], d))
            continue;
        int p = n < max ? n++ : -1;
        if (p < 0)
            break;
        while (p && ev[list[p - 1]].minute > ev[i].minute) {
            list[p] = list[p - 1];
            p--;
        }
        list[p] = i;
    }
    return n;
}
static void pick(int i)
{
    sel = i;
    title.s = i >= 0 ? ev[i].text : NULL;
    title.caret = i >= 0 ? (int)strlen(ev[i].text) : 0;
    fresh = false;
    app_dirty = true;
}
static void choose_day(int32_t d)
{
    int m, dd, list[1];
    if (d < 0 || d > ag_day(2039, 12, 31))
        return;
    day = d;
    ag_date(d, &year, &m, &dd);
    month = m;
    pick(on_day(d, list, 1) ? list[0] : -1);
}
static void turn_month(int by)
{
    int y, m, d;
    ag_date(day, &y, &m, &d);
    m = month + by;
    y = year + (m < 1 ? -1 : m > 12 ? 1 : 0);
    m = m < 1 ? 12 : m > 12 ? 1 : m;
    if (y >= 1904 && y <= 2039)
        choose_day(ag_day(y, m, MIN(d, ag_month_days(y, m))));
}
static void new_event(void)
{
    if (nev == MAXEV) {
        SysBeep(10);
        return;
    }
    int hour = (int)(NFClockNow() / 3600 % 24);
    ev[nev] = (struct agenda_event){ day, (int16_t)(day == today ? MIN(hour + 1, 23) * 60 : 540), 60, AG_ONCE, 15,
                                     (int16_t)(nev % 6), "New event" };
    nev++;
    pick(nev - 1);
    fresh = true;
    touch();
}
static void delete_event(void)
{
    if (sel < 0)
        return;
    memmove(ev + sel, ev + sel + 1, (size_t)(nev - sel - 1) * sizeof ev[0]);
    nev--;
    touch();
    choose_day(day);
}

/* ---- drawing ---- */
static void time_text(char *s, size_t n, int m)
{
    if (h24)
        ksnprintf(s, n, "%d:%02d", m / 60, m % 60);
    else
        ksnprintf(s, n, "%d:%02d %s", (m / 60 + 11) % 12 + 1, m % 60, m < 720 ? "AM" : "PM");
}
static void fit(char *s, int w)
{
    int n = (int)strlen(s);
    if (cv_width(s) <= w)
        return;
    while (n > 1 && TextWidth(s, 0, (int16_t)n) + 8 > w)
        n--;
    s[n] = (char)0xc9;                                  /* an ellipsis */
    s[n + 1] = 0;
}

static void draw(void)
{
    char s[128];
    int list[40];
    cv_rect(0, 0, W, H, 0xdddde2);
    /* the month */
    cv_font(kFontSans, 24, bold);
    ksnprintf(s, sizeof s, "%s %d", months[month - 1], year);
    cv_text(GX + 2, 38, s, 0x1c1c24);
    cv_font(kFontSans, 10, bold);
    for (int i = 0; i < 7; i++) {
        ksnprintf(s, 4, "%s", days[i]);
        cv_centre(GX + i * CW + CW / 2, GY - 6, s, i > 4 ? 0x9a4a50 : 0x44444e);
    }
    int32_t first = ag_day(year, month, 1);
    int32_t d0 = first - ag_weekday(first);
    cv_rect(GX - 1, GY - 1, CW * 7 + 1, CH * 6 + 1, 0x8a8a96);
    for (int k = 0; k < 42; k++) {
        int x = GX + k % 7 * CW, y = GY + k / 7 * CH, yy, m, d;
        int32_t dd = d0 + k;
        ag_date(dd, &yy, &m, &d);
        bool in = m == month;
        cv_rect(x, y, CW - 1, CH - 1, dd == day ? 0xdfe2ff : !in ? 0xe9e9ee : k % 7 > 4 ? 0xfaf6f2 : 0xffffff);
        if (dd == day)
            for (int b = 0; b < 2; b++) {
                cv_rect(x + b, y + b, CW - 1 - 2 * b, 1, 0x4a52b8);
                cv_rect(x + b, y + CH - 2 - b, CW - 1 - 2 * b, 1, 0x4a52b8);
                cv_rect(x + b, y + b, 1, CH - 1 - 2 * b, 0x4a52b8);
                cv_rect(x + CW - 2 - b, y + b, 1, CH - 1 - 2 * b, 0x4a52b8);
            }
        ksnprintf(s, sizeof s, "%d", d);
        cv_font(kFontSans, 12, bold);
        if (dd == today) {
            cv_disc(x + 15, y + 14, 10, 0xe85a50, 0xc03038);
            cv_centre(x + 15, y + 18, s, 0xffffff);
        } else {
            cv_text(x + 8, y + 18, s, in ? 0x1c1c24 : 0xa0a0ac);
        }
        int n = on_day(dd, list, 40);
        cv_font(kFontSans, 10, 0);
        for (int i = 0; i < n && i < 4; i++) {
            const struct agenda_event *e = &ev[list[i]];
            int ry = y + 27 + i * 13;
            if (i == 3 && n > 4) {
                ksnprintf(s, sizeof s, "and %d more", n - 3);
                cv_text(x + 7, ry + 9, s, 0x6a6a78);
                break;
            }
            uint32_t c = colours[e->colour];
            cv_box(x + 4, ry, CW - 9, 12, 3, in ? c : cv_mix(c, 0xe9e9ee, 130), in ? c : cv_mix(c, 0xe9e9ee, 130));
            ksnprintf(s, sizeof s, "%s", e->text);
            fit(s, CW - 17);
            cv_text(x + 8, ry + 9, s, 0xffffff);
        }
    }
    /* the day */
    int y0, m0, d1;
    ag_date(day, &y0, &m0, &d1);
    cv_font(kFontSans, 18, bold);
    cv_text(X, 38, days[ag_weekday(day)], 0x1c1c24);
    cv_font(kFontSans, 12, 0);
    ksnprintf(s, sizeof s, "%d %s %d%s", d1, months[m0 - 1], y0, day == today ? ", today" : day == today + 1 ? ", tomorrow" : "");
    cv_text(X, 58, s, 0x55555f);
    int n = on_day(day, list, 40);
    cv_rect(X, LISTY, SIDE - 16, ROWH * LISTN + 2, 0x8a8a96);
    cv_rect(X + 1, LISTY + 1, SIDE - 18, ROWH * LISTN, 0xffffff);
    int at = 0;
    for (int i = 0; i < n; i++)
        if (list[i] == sel)
            at = i;
    int from = MAX(0, MIN(at - LISTN / 2, n - LISTN));
    if (!n) {
        cv_centre(X + (SIDE - 16) / 2, LISTY + ROWH * LISTN / 2 + 4, "Nothing on this day", 0x8a8a96);
    }
    for (int i = from; i < n && i < from + LISTN; i++) {
        const struct agenda_event *e = &ev[list[i]];
        int y = LISTY + 1 + (i - from) * ROWH;
        cv_rect(X + 1, y, SIDE - 18, ROWH, list[i] == sel ? 0xdfe2ff : 0xffffff);
        cv_rect(X + 1, y + ROWH - 1, SIDE - 18, 1, 0xe4e4ec);
        cv_box(X + 7, y + 6, 6, ROWH - 13, 3, colours[e->colour], colours[e->colour]);
        cv_font(kFontSans, 12, bold);
        ksnprintf(s, sizeof s, "%s", e->text);
        fit(s, SIDE - 50);
        cv_text(X + 20, y + 15, s, 0x1c1c24);
        cv_font(kFontSans, 10, 0);
        if (e->minute < 0) {
            ksnprintf(s, sizeof s, "All day");
        } else {
            char a[16], b[16];
            time_text(a, sizeof a, e->minute);
            time_text(b, sizeof b, (e->minute + e->length) % 1440);
            if (e->length)
                ksnprintf(s, sizeof s, "%s to %s", a, b);
            else
                ksnprintf(s, sizeof s, "%s", a);
        }
        if (e->repeat)
            ksnprintf(s + strlen(s), sizeof s - strlen(s), ", %s", repeat_names[e->repeat]);
        cv_text(X + 20, y + 28, s, 0x66666f);
    }
    if (n > LISTN) {
        ksnprintf(s, sizeof s, "%d in all", n);
        cv_font(kFontSans, 10, 0);
        cv_text(W - 16 - cv_width(s), 58, s, 0x66666f);
    }
    /* the event */
    bool on = sel >= 0;
    for (int b = B_DELETE; b <= B_REMIND; b++)
        app_button(b)->off = !on || (b >= B_HM && b <= B_LP && ev[sel].minute < 0);
    cv_rect(X, EDY + 14, SIDE - 16, 1, 0xa8a8b2);
    cv_rect(X, EDY + 15, SIDE - 16, 1, 0xffffff);
    if (on) {
        const struct agenda_event *e = &ev[sel];
        int r = 0;
        while (r < 7 && reminds[r] != e->remind)
            r++;
        app_button(B_ALLDAY)->on = e->minute < 0;
        app_button(B_REPEAT)->label = repeat_names[e->repeat];
        app_button(B_REMIND)->label = remind_names[r];
        cv_font(kFontSans, 12, 0);
        app_field_draw(&title, X, EDY + 26, SIDE - 16, 24, true);
        cv_text(X, EDY + 76, "Starts", 0x33333c);
        cv_text(X, EDY + 106, "Lasts", 0x33333c);
        cv_text(X, EDY + 166, "Repeats", 0x33333c);
        cv_text(X, EDY + 196, "Reminder", 0x33333c);
        cv_text(X, EDY + 228, "Colour", 0x33333c);
        cv_font(kFontSans, 12, bold);
        if (e->minute >= 0) {
            time_text(s, sizeof s, e->minute);
            cv_centre(X + 160, EDY + 76, s, 0x1c1c24);
            ksnprintf(s, sizeof s, e->length % 60 ? "%d h %02d min" : e->length == 60 ? "%d hour" : "%d hours", e->length / 60, e->length % 60);
            if (e->length < 60)
                ksnprintf(s, sizeof s, "%d minutes", e->length);
            cv_centre(X + 160, EDY + 106, s, 0x1c1c24);
        }
        for (int c = 0; c < 6; c++) {
            if (c == e->colour)
                cv_disc(X + 82 + c * 30, EDY + 224, 12, 0x1c1c24, 0x1c1c24);
            cv_disc(X + 82 + c * 30, EDY + 224, c == e->colour ? 10 : 9, cv_mix(colours[c], 0xffffff, 50), colours[c]);
        }
    } else {
        cv_font(kFontSans, 12, 0);
        cv_centre(X + (SIDE - 16) / 2, EDY + 110, "Double-click a day to add an event.", 0x77777f);
    }
    if (readonly) {
        cv_font(kFontSans, 10, 0);
        cv_text(X, H - 46, "The card can't be written: changes won't be kept.", 0xb03030);
    }
    for (int b = 0; b < app_nbuttons; b++)              /* an unchosen event has no controls */
        if (!on && app_buttons[b].id >= B_HM)
            app_buttons[b].x = MAX(app_buttons[b].x, 0) + 2000 * (app_buttons[b].x < 2000);
        else if (on && app_buttons[b].x >= 2000)
            app_buttons[b].x -= 2000;
    app_draw_buttons();
}

/* ---- */
static void button(int id)
{
    struct agenda_event *e = sel >= 0 ? &ev[sel] : NULL;
    int r = 0;
    switch (id) {
    case B_PREV:  turn_month(-1); return;
    case B_NEXT:  turn_month(1); return;
    case B_TODAY: choose_day(today); return;
    case B_NEW:   new_event(); return;
    case B_DELETE: delete_event(); return;
    }
    if (!e)
        return;
    switch (id) {
    case B_HM: e->minute = (int16_t)((e->minute + 1440 - 60) % 1440); break;
    case B_HP: e->minute = (int16_t)((e->minute + 60) % 1440); break;
    case B_MM: e->minute = (int16_t)((e->minute + 1440 - 5) % 1440); break;
    case B_MP: e->minute = (int16_t)((e->minute + 5) % 1440); break;
    case B_LM: e->length = (int16_t)MAX(0, e->length - (e->length > 60 ? 30 : 15)); break;
    case B_LP: e->length = (int16_t)MIN(1440, e->length + (e->length >= 60 ? 30 : 15)); break;
    case B_ALLDAY: e->minute = e->minute < 0 ? 540 : -1; break;
    case B_REPEAT: e->repeat = (int16_t)((e->repeat + 1) % AG_NREPEAT); break;
    case B_REMIND:
        while (r < 7 && reminds[r] != e->remind)
            r++;
        e->remind = reminds[(r + 1) % 8];
        break;
    }
    touch();
}

static void press(int x, int y, int clicks, int mods)
{
    (void)mods;
    if (x >= GX && x < GX + 7 * CW && y >= GY && y < GY + 6 * CH) {
        int32_t first = ag_day(year, month, 1);
        choose_day(first - ag_weekday(first) + (y - GY) / CH * 7 + (x - GX) / CW);
        if (clicks == 2)
            new_event();
    } else if (x >= X && y >= LISTY && y < LISTY + LISTN * ROWH) {
        int list[40], n = on_day(day, list, 40), at = 0;
        for (int i = 0; i < n; i++)
            if (list[i] == sel)
                at = i;
        int i = MAX(0, MIN(at - LISTN / 2, n - LISTN)) + (y - LISTY) / ROWH;
        if (i < n)
            pick(list[i]);
        else if (clicks == 2)
            new_event();
    } else if (sel >= 0 && y >= EDY + 212 && y < EDY + 238 && x >= X + 68) {
        int c = (x - X - 67) / 30;
        if (c < 6) {
            ev[sel].colour = (int16_t)c;
            touch();
        }
    } else if (sel >= 0 && y >= EDY + 26 && y < EDY + 50 && x >= X) {
        cv_use(&app_canvas);
        cv_font(kFontSans, 12, 0);
        int n = (int)strlen(title.s);
        title.caret = 0;
        while (title.caret < n && TextWidth(title.s, 0, (int16_t)(title.caret + 1)) < x - X - 2)
            title.caret++;
        app_dirty = true;
    }
}

static void key(int ch, int vk, int mods)
{
    if (sel >= 0 && fresh && ((ch >= 32 && ch != 127) || ch == 8)) {
        title.s[0] = 0;
        fresh = false;
        if (ch == 8) {
            touch();
            return;
        }
    }
    if (sel >= 0 && !(mods & optionKey) && ch != 30 && ch != 31 && app_field_key(&title, ch)) {
        touch();
        return;
    }
    (void)vk;
    if (ch == 28)
        choose_day(day - 1);
    else if (ch == 29)
        choose_day(day + 1);
    else if (ch == 30)
        choose_day(day - 7);
    else if (ch == 31)
        choose_day(day + 7);
    else if (ch == 9) {                 /* Tab: the day's next event */
        int list[40], n = on_day(day, list, 40);
        for (int i = 0; i < n; i++)
            if (list[i] == sel) {
                pick(list[(i + 1) % n]);
                break;
            }
    }
}

static void menus(void) { (sel >= 0 ? EnableItem : DisableItem)(GetMenuHandle(M_FILE), 2); }

static void command(int menu, int item)
{
    if (menu == M_FILE) {
        if (item == 1)
            new_event();
        else if (item == 2)
            delete_event();
        else
            app_quit = true;
    } else if (menu == M_GO) {
        button(item == 1 ? B_TODAY : item == 2 ? B_PREV : B_NEXT);
    }
    app_dirty = true;
}

/* Find Anything (2.0) asked for a day */
static void asked_for(void)
{
    static bool front;
    bool f = FrontWindow() == app_win;
    if (f == front)
        return;
    front = f;
    char t[16];
    int32_t n = app_load("Daybook Open", t, sizeof t - 1), d = 0;
    if (!f || n <= 0)
        return;
    app_save("Daybook Open", t, 0);
    for (int i = 0; i < n && t[i] >= '0' && t[i] <= '9' && i < 7; i++)
        d = d * 10 + t[i] - '0';
    if (d)
        choose_day(d);
}

static void tick(void)
{
    asked_for();
    uint32_t now = NFClockNow();
    if ((int32_t)(now / 86400) != today) {
        today = (int32_t)(now / 86400);
        app_dirty = true;
    }
    if (changed && TickCount() - changed_at > 90)
        save();
}

static bool closing(void)
{
    save();
    return true;
}

static void buttons(void)
{
    const struct { int id, kind, x, y, w; const char *label; } b[] = {
        { B_PREV, B_PUSH, X - 178, 18, 34, "<" }, { B_TODAY, B_PUSH, X - 138, 18, 78, "Today" }, { B_NEXT, B_PUSH, X - 54, 18, 40, ">" },
        { B_NEW, B_PUSH, W - 116, H - 36, 100, "New Event" }, { B_DELETE, B_PUSH, W - 224, H - 36, 100, "Delete" },
        { B_HM, B_PUSH, X + 66, EDY + 60, 22, "-" }, { B_HP, B_PUSH, X + 92, EDY + 60, 22, "+" },
        { B_MM, B_PUSH, X + 206, EDY + 60, 22, "-" }, { B_MP, B_PUSH, X + 232, EDY + 60, 22, "+" },
        { B_LM, B_PUSH, X + 66, EDY + 90, 22, "-" }, { B_LP, B_PUSH, X + 232, EDY + 90, 22, "+" },
        { B_ALLDAY, B_CHECK, X + 66, EDY + 121, 120, "All day" },
        { B_REPEAT, B_PUSH, X + 66, EDY + 150, 188, "" }, { B_REMIND, B_PUSH, X + 66, EDY + 180, 188, "" },
    };
    for (unsigned i = 0; i < ARRAY_SIZE(b); i++)
        if (app_nbuttons < (int)ARRAY_SIZE(b))
            app_add_button(b[i].id, b[i].kind, b[i].x, b[i].y, b[i].w, 22, b[i].label);
        else                            /* the window has another size */
            app_put(b[i].id, b[i].x, b[i].y);
}
static void start(void)
{
    buttons();
    h24 = NFClock24();
    load();
    uint32_t now = NFClockNow();
    today = (int32_t)(now / 86400);
    choose_day(today);
}

int main(void)
{
    static struct app a = { "Daybook", FOUR_CC('N', 'f', 'D', 'b'), W0, H0, 30, true, start, tick, draw, press, NULL, NULL,
                            key, menus, command, NULL, closing, button, NULL, NULL, { 0, 0, 0, 0 } };
    a.fit = FIT_FLOW;
    a.minw = 830;
    a.minh = 560;
    a.resized = buttons;
    return app_run(&a);
}
