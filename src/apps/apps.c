/*
 * The built-in applications' glue to the desktop shell (original).
 *
 * The shell's event loop hands app windows to these functions; they find
 * the app from the window's refCon (APP_REFCON + its index in `apps`),
 * set the port and call the app's hooks. See app.h for the hooks.
 */
#include "apps/app.h"
#include "toolbox/quickdraw.h"
#include "toolbox/dialogs.h"
#include "gfx/gfx.h"
#include "kprintf.h"

#define APP_REFCON 1000
#define MENU_HELP 133                         /* the shell's Help menu: app menus go before it */

static const struct app *const apps[] = {
    &app_datetime, &app_keyboard, &app_mouse,                     /* control panels */
    &app_calculator, &app_clock, &app_console, &app_notepad, &app_paint, &app_editor,
};
#define NAPPS ((int)(sizeof apps / sizeof apps[0]))

static WindowPtr wins[NAPPS];
static MenuHandle menus[NAPPS];
static int menu_item[NAPPS];                  /* the app's item in the Apple menu */
static int menu_shown = -1;                   /* the app whose menu is in the menu bar */
static int opened;                            /* windows made so far (cascading) */

static int index_of(const struct app *a)
{
    for (int i = 0; i < NAPPS; i++)
        if (apps[i] == a)
            return i;
    return -1;
}

static int index_of_window(WindowPtr w)
{
    if (!w)
        return -1;
    for (int i = 0; i < NAPPS; i++)
        if (wins[i] == w)
            return i;
    return -1;
}

const struct app *app_of(WindowPtr w)
{
    int i = index_of_window(w);
    return i < 0 ? NULL : apps[i];
}

WindowPtr app_window(const struct app *a)
{
    int i = index_of(a);
    return i < 0 ? 0 : wins[i];
}

/* Control panels after Desktop Settings (item 3), the rest at the end. */
void apps_init(MenuHandle apple)
{
    if (!apple)
        return;
    int panel_at = 3, n;
    Str255 t;
    for (int i = 0; i < NAPPS; i++) {
        if (!(apps[i]->flags & APP_PANEL))
            continue;
        char s[64];
        ksnprintf(s, sizeof s, "%s\xc9", apps[i]->name);     /* "…": it opens a panel */
        c2pstr_copy(t, s);
        InsertMenuItem(apple, t, (int16_t)panel_at);
        menu_item[i] = ++panel_at;
    }
    n = CountMenuItems(apple);
    c2pstr_copy(t, "(-");
    AppendMenu(apple, t);
    n++;
    for (int i = 0; i < NAPPS; i++) {
        if (apps[i]->flags & APP_PANEL)
            continue;
        /* AppendMenu would read metacharacters in a name: set the text after. */
        c2pstr_copy(t, "x");
        AppendMenu(apple, t);
        menu_item[i] = ++n;
        c2pstr_copy(t, apps[i]->name);
        SetMenuItemText(apple, (int16_t)n, t);
    }
}

bool apps_menu_item(int item)
{
    for (int i = 0; i < NAPPS; i++)
        if (menu_item[i] == item) {
            app_open(apps[i]);
            return true;
        }
    return false;
}

/* The size box, with the scroll bars' edges if the app has scroll bars. */
static void grow_icon(WindowPtr w, const struct app *a)
{
    if (!(a->flags & APP_GROW))
        return;
    if (a->flags & APP_SCROLLBARS)
        DrawGrowIcon(w);
    else
        wm_draw_grow_box(w);
}

static void with_port(WindowPtr w, GrafPtr *save)
{
    GetPort(save);
    SetPort(w);
}

void app_open(const struct app *a)
{
    int i = index_of(a);
    if (i < 0)
        return;
    if (!wins[i]) {
        int k = opened++ % 8;
        int left = 40 + k * 26, top = 60 + k * 22;
        if (a->left || a->top) {
            left = a->left;
            top = a->top;
        }
        if (left + a->width > screen.w - 100)
            left = MAX(4, screen.w - 100 - a->width);
        if (top + a->height > screen.h - 8)
            top = MAX(44, screen.h - 8 - a->height);
        Rect b = { (int16_t)top, (int16_t)left, (int16_t)(top + a->height), (int16_t)(left + a->width) };
        Str255 t;
        c2pstr_copy(t, a->name);
        int16_t proc = (a->flags & APP_GROW) ? zoomDocProc : noGrowDocProc;
        wins[i] = NewCWindow(0, &b, t, false, proc, kFirstWindowOfClass, true, APP_REFCON + i);
        if (!wins[i]) {
            kprintf("apps: no memory for the %s window\n", a->name);
            return;
        }
        if (a->open) {
            GrafPtr save;
            with_port(wins[i], &save);
            a->open(wins[i]);
            SetPort(save);
        }
    }
    WindowPtr w = wins[i];
    if (!wm_is_visible(w))
        ShowWindow(w);
    if (IsWindowCollapsed(w))
        CollapseWindow(w, false);
    SelectWindow(w);
    app_inval(w);
}

void apps_update(WindowPtr w)
{
    const struct app *a = app_of(w);
    GrafPtr save;
    with_port(w, &save);
    BeginUpdate(w);
    if (a && a->draw)
        a->draw(w);
    DrawControls(w);
    if (a)
        grow_icon(w, a);
    EndUpdate(w);
    SetPort(save);
}

void apps_click(WindowPtr w, const EventRecord *e)
{
    const struct app *a = app_of(w);
    if (!a || !a->click)
        return;
    GrafPtr save;
    with_port(w, &save);
    Point p = e->where;
    GlobalToLocal(&p);
    a->click(w, p, e);
    SetPort(save);
}

bool apps_key(WindowPtr w, const EventRecord *e)
{
    const struct app *a = app_of(w);
    if (!a || !a->key)
        return false;
    GrafPtr save;
    with_port(w, &save);
    bool r = a->key(w, e);
    SetPort(save);
    return r;
}

void apps_activate(WindowPtr w, bool active)
{
    const struct app *a = app_of(w);
    if (!a)
        return;
    GrafPtr save;
    with_port(w, &save);
    /* Controls are dimmed behind other windows, as on Mac OS; the app
     * may then dim the ones that are not available. */
    for (Handle c = (Handle)rd32(w + wControlList); c; c = (Handle)rd32(rd32(c) + contrlNextControl))
        HiliteControl(c, active ? 0 : kControlInactivePart);
    if (a->activate)
        a->activate(w, active);
    grow_icon(w, a);
    SetPort(save);
}

static void resized(WindowPtr w)
{
    const struct app *a = app_of(w);
    GrafPtr save;
    with_port(w, &save);
    if (a && a->resized)
        a->resized(w);
    SetPort(save);
    app_inval(w);
}

void apps_grow(WindowPtr w, Point where)
{
    const struct app *a = app_of(w);
    if (!a || !(a->flags & APP_GROW))
        return;
    Rect lim = { (int16_t)MAX(a->min_h, 60), (int16_t)MAX(a->min_w, 100), (int16_t)screen.h, (int16_t)screen.w };
    int32_t sz = GrowWindow(w, where, &lim);
    if (!sz)
        return;
    SizeWindow(w, (int16_t)(sz & 0xffff), (int16_t)(sz >> 16), true);
    resized(w);
}

void apps_zoomed(WindowPtr w) { resized(w); }

bool apps_close(WindowPtr w)
{
    const struct app *a = app_of(w);
    if (!a)
        return false;
    if (a->close) {
        GrafPtr save;
        with_port(w, &save);
        bool ok = a->close(w);
        SetPort(save);
        if (!ok)
            return false;
    }
    HideWindow(w);                       /* kept, so it reopens where it was */
    return true;
}

void apps_settings_loaded(void)
{
    clock_settings_loaded();
    panels_settings_loaded();
}

void apps_idle(void)
{
    clock_tick();
    for (int i = 0; i < NAPPS; i++) {
        if (!wins[i] || !apps[i]->idle || !wm_is_visible(wins[i]))
            continue;
        GrafPtr save;
        with_port(wins[i], &save);
        apps[i]->idle(wins[i]);
        SetPort(save);
    }
}

uint32_t apps_sleep_ticks(void)
{
    uint32_t s = 60;
    for (int i = 0; i < NAPPS; i++)
        if (wins[i] && wm_is_visible(wins[i]) && (apps[i]->flags & APP_FAST_IDLE))
            s = 3;
    return s;
}

void apps_sync_menu(void)
{
    int want = index_of_window(FrontWindow());
    if (want >= 0 && !apps[want]->menu_title)
        want = -1;
    if (want == menu_shown)
        return;
    if (menu_shown >= 0)
        DeleteMenu(APP_MENU_ID);
    menu_shown = want;
    if (want >= 0) {
        if (!menus[want]) {
            Str255 t;
            c2pstr_copy(t, apps[want]->menu_title);
            menus[want] = NewMenu(APP_MENU_ID, t);
            c2pstr_copy(t, apps[want]->menu_items);
            AppendMenu(menus[want], t);
        }
        InsertMenu(menus[want], MENU_HELP);
    }
    DrawMenuBar();
}

bool apps_menu_command(int menu_id, int item)
{
    if (menu_id != APP_MENU_ID || menu_shown < 0)
        return false;
    const struct app *a = apps[menu_shown];
    WindowPtr w = wins[menu_shown];
    if (a->command && w) {
        GrafPtr save;
        with_port(w, &save);
        a->command(w, item);
        SetPort(save);
    }
    return true;
}

/* Before a menu shows: the app's own menu and the Edit menu. */
void apps_adjust_edit(MenuHandle edit)
{
    WindowPtr w = FrontWindow();
    const struct app *a = app_of(w);
    if (a && a->adjust && menu_shown >= 0 && apps[menu_shown] == a)
        a->adjust(w, menus[menu_shown]);
    if (!edit)
        return;
    for (int c = EDIT_UNDO; c <= EDIT_SELECT_ALL; c++) {
        if (c == 2)
            continue;
        bool on = a && a->edit && a->can_edit && a->can_edit(w, c);
        if (on)
            EnableItem(edit, (int16_t)c);
        else
            DisableItem(edit, (int16_t)c);
    }
}

bool apps_edit(int item)
{
    WindowPtr w = FrontWindow();
    const struct app *a = app_of(w);
    if (!a || !a->edit)
        return false;
    GrafPtr save;
    with_port(w, &save);
    if (!a->can_edit || a->can_edit(w, item))
        a->edit(w, item);
    SetPort(save);
    return true;
}

bool apps_quit_all(void)
{
    for (int i = 0; i < NAPPS; i++) {
        if (!wins[i] || !wm_is_visible(wins[i]) || !apps[i]->close)
            continue;
        GrafPtr save;
        with_port(wins[i], &save);
        bool ok = apps[i]->close(wins[i]);
        SetPort(save);
        if (!ok)
            return false;
    }
    return true;
}
