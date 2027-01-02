/*
 * Find Anything (2.0): Command-Space in whatever program, a few letters,
 * and Return: programs, settings, files, songs, letters and diary entries,
 * sums too. What there is comes from src/kernel/anything.c.
 * Original drawing and code; docs/DESKTOP.md.
 */
#include "anything.h"
#include "heap.h"
#include "kprintf.h"
#include "toolbox/fonts.h"
#include "toolbox/icons.h"
#include "toolbox/indigomenu.h"
#include "macroman.h"
#include "toolbox/quickdraw.h"
#include "toolbox/theme.h"
#include "ui/bigicon.h"
#include "ui/uidraw.h"
#include "ui/wm.h"

enum { ROWS = 10, ROW = 35, PIC = 28, TOP = 62, MOST = 40 };
static char text[64], sum[64];
static int at, n, chosen, top;
static struct any_hit hit[MOST];
static struct { char path[260]; uint32_t px[PIC * PIC]; bool has; uint32_t used; } icons[24];
static uint32_t clock_;

static rect_t field(rect_t c) { return R(c.x + 14, c.y + 12, c.w - 28, 38); }
static rect_t row(rect_t c, int i) { return R(c.x + 10, c.y + TOP + i * ROW, c.w - 20, ROW - 1); }

static void look(bool keep)
{
    char was[64] = "";
    if (keep && chosen < n)
        ksnprintf(was, sizeof was, "%s", hit[chosen].name);
    n = chosen = top = 0;
    char utf[200];
    macroman_to_utf8((const uint8_t *)text, (int)strlen(text), utf, sizeof utf);
    const char *t = utf;
    while (*t == ' ')
        t++;
    if (!*t)
        return;
    if (any_sum(t, sum, sizeof sum))
        hit[n++] = (struct any_hit){ ANY_SUM, sum, "Return copies it", "", 0, false, 999 };
    n += any_find(t, hit + n, MOST - 1 - n);
    hit[n++] = (struct any_hit){ ANY_WEB, "Look for it on the web", "", "", 0, false, 0 };
    for (int i = 0; was[0] && i < n; i++)
        if (!strcmp(was, hit[i].name)) {
            chosen = i;
            top = MAX(0, i - ROWS + 1);
            break;
        }
}

static void tell(void)
{
    static const struct { const char *name; int panel; const char *words; } set[] = {
        { "Appearance", kPanelAppearance, "theme themes look colours colors font fonts text windows wallpaper dark night nocturne light day porcelain style design" },
        { "Desktop", kPanelDesktop, "wallpaper background picture clock weather widget" },
        { "Screen Saver", kPanelSaver, "sleep idle blank screensaver edwin" },
        { "Bluetooth", kPanelBluetooth, "headphones speaker wireless sound" },
        { "Controllers", kPanelControllers, "gamepad joystick joypad games pad buttons" },
        { "Keyboard", kPanelKeyboard, "layout keys typing repeat british american" },
        { "Sound", kPanelSound, "volume loud louder quiet mute alert beep chime" },
        { "Network", kPanelNetwork, "internet address ethernet cable connection" },
        { "Sharing", kPanelSharing, "share files phone send" },
        { "Wi-Fi", kPanelWiFi, "wifi wireless internet network password router" },
        { "Date & Time", kPanelDateTime, "clock timezone zone hour 24-hour" },
        { "Login", kPanelLogin, "password account name lock user" },
        { "Software Update", kPanelUpdate, "upgrade version new install go back" },
        { "Chooser", kPanelChooser, "printer print paper" },
        { "Launcher", kPanelLauncher, "buttons programs" },
        { "Force Quit", kPanelForceQuit, "stuck frozen crash freeze kill stop" },
    };
    static const struct { const char *name; int what; const char *words; } act[] = {
        { "Sleep", ANY_DO_SLEEP, "blank screen off" }, { "Restart", ANY_DO_RESTART, "reboot start again" },
        { "Shut Down", ANY_DO_SHUTDOWN, "off power turn switch" }, { "Empty Bin", ANY_DO_BIN, "trash rubbish delete throw" },
        { "New Folder", ANY_DO_FOLDER, "make create" }, { "About This Computer", ANY_DO_ABOUT, "version memory ram ninefold" },
        { "Ninefold Help", ANY_DO_HELP, "how manual guide" }, { "Restart in Rescue", ANY_DO_RESCUE, "repair mend fix broken recover go back version trouble" },
        { "Crash Reports", ANY_DO_REPORTS, "what went wrong error bug quit unexpectedly program crashed" },
    };
    for (int i = 0; i < (int)ARRAY_SIZE(set); i++)
        any_known(ANY_SETTING, set[i].name, set[i].words, set[i].panel);
    for (int i = 0; i < (int)ARRAY_SIZE(act); i++)
        any_known(ANY_ACTION, act[i].name, act[i].words, act[i].what);
}

void anypanel_opening(void)
{
    static bool told;
    if (!told) {
        told = true;
        tell();
    }
    text[0] = 0;
    at = n = chosen = top = 0;
    memset(icons, 0, sizeof icons);             /* the look, or a program, may have changed */
    any_fresh();
    any_gather();
}
bool anypanel_changed(void)
{
    if (!any_fresh())
        return false;
    look(true);
    return true;
}

const struct any_hit *anypanel_chosen(void) { return chosen < n ? &hit[chosen] : NULL; }
const char *anypanel_text(void)                 /* in UTF-8 */
{
    static char utf[200];
    macroman_to_utf8((const uint8_t *)text, (int)strlen(text), utf, sizeof utf);
    return utf;
}

/* A cogwheel on a tile, for the settings; a tick-tock for what the computer does itself */
static void cog(uint32_t *px)
{
    enum { Z = 4, M = PIC * Z / 2 };
    for (int y = 0; y < PIC; y++)
        for (int x = 0; x < PIC; x++) {
            int in = theme_cover(x, y, PIC, PIC, 7), gear = 0;
            for (int k = 0; k < Z * Z; k++) {
                int u = x * Z + k % Z - M, v = y * Z + k / Z - M, p = (u + v) * 181 / 256, q = (u - v) * 181 / 256, r = u * u + v * v;
                int a = u < 0 ? -u : u, b = v < 0 ? -v : v, c = p < 0 ? -p : p, d = q < 0 ? -q : q;
                bool tooth = (a < 7 && b < 39) || (b < 7 && a < 39) || (c < 7 && d < 39) || (d < 7 && c < 39);
                gear += r > 13 * 13 && (r < 30 * 30 || tooth);
            }
            uint32_t c = theme_mix(theme_mix(0x9a9cf0, 0x5a50d0, y * 256 / PIC), 0xffffff, gear * 256 / (Z * Z));
            px[y * PIC + x] = in <= 0 ? ICON_CLEAR : (uint32_t)(255 - MIN(in, 255)) << 24 | (c & 0xffffff);
        }
}

static const uint32_t *picture(const struct any_hit *h)
{
    static uint32_t gear[PIC * PIC];
    static bool made;
    static const char *const who[ANY_KINDS] = { [ANY_SONG] = "Applications/Jukebox", [ANY_LETTER] = "Applications/Letterbox", [ANY_DATE] = "Applications/Daybook",
                                                [ANY_WEB] = "Applications/Ninefold Navigator", [ANY_SUM] = "ninefold/Indigo Menu Items/Calculator" };
    if (h->kind == ANY_SETTING || h->kind == ANY_ACTION) {
        if (!made)
            cog(gear);
        made = true;
        return gear;
    }
    char p[260];
    if (who[h->kind])
        ksnprintf(p, sizeof p, "/boot/%s", who[h->kind]);
    else
        ksnprintf(p, sizeof p, "%s", h->path);
    int old = 0;
    for (int i = 0; i < (int)ARRAY_SIZE(icons); i++) {
        if (!strcmp(icons[i].path, p)) {
            icons[i].used = ++clock_;
            return icons[i].has ? icons[i].px : NULL;
        }
        if (icons[i].used < icons[old].used)
            old = i;
    }
    static struct icon32 ic;
    char kind[32];
    ksnprintf(icons[old].path, sizeof icons[old].path, "%s", p);
    icons[old].used = ++clock_;
    if ((icons[old].has = files_about(p, &ic, kind, sizeof kind)))
        icon_sized(&ic, icons[old].px, PIC);
    return icons[old].has ? icons[old].px : NULL;
}

/* A magnifying glass, 20 across */
static void lens(int x0, int y0)
{
    uint32_t px[20 * 20];
    for (int y = 0; y < 20; y++)
        for (int x = 0; x < 20; x++) {
            int got = 0;
            for (int k = 0; k < 16; k++) {
                int u = x * 4 + k % 4 - 32, v = y * 4 + k / 4 - 32, r = u * u + v * v, d = u - v;
                got += (r >= 23 * 23 && r <= 30 * 30) || (r > 30 * 30 && u > 0 && v > 0 && d > -7 && d < 7 && u + v < 84);
            }
            px[y * 20 + x] = (uint32_t)(255 - MIN(got * 16, 255)) << 24 | C_SHADOW;
        }
    ui_blit_keyed(x0, y0, 20, 20, px, 20);
}

static int big(int x, int y, const char *s, color_t c)      /* 18 point; the width */
{
    uint8_t p[72];
    TextFont(kFontSans);
    TextFace(0);
    TextMode(srcOr);
    TextSize(18);
    p[0] = (uint8_t)MIN(strlen(s), sizeof p - 1);
    memcpy(p + 1, s, p[0]);
    int w = StringWidth(p);
    if (y >= 0) {
        RGBColor k = { (uint16_t)((c >> 16 & 255) * 257), (uint16_t)((c >> 8 & 255) * 257), (uint16_t)((c & 255) * 257) }, was;
        GetForeColor(&was);
        RGBForeColor(&k);
        MoveTo((int16_t)x, (int16_t)y);
        DrawString(p);
        RGBForeColor(&was);
    }
    TextFont(systemFont);
    TextSize(12);
    return w;
}

void anypanel_draw(rect_t r)
{
    static const char *const kinds[ANY_KINDS] = { "Application", "Setting", "Ninefold", "Folder", "Document", "Song", "Letter", "Diary", "Sum", "Navigator" };
    draw_panel_frame(r, "Find Anything");
    rect_t c = window_content(r), f = field(c);
    ui_well(f, true, true);
    lens(f.x + 10, f.y + 9);
    Rect clip = { (int16_t)f.y, (int16_t)(f.x + 36), (int16_t)(f.y + f.h), (int16_t)(f.x + f.w - 8) };
    char left[64];
    memcpy(left, text, sizeof left);
    left[at] = 0;
    int w = big(0, -1, left, 0), x = f.x + 40 - MAX(0, w - (f.w - 60));
    RgnHandle save = NewRgn();
    GetClip(save);
    ClipRect(&clip);
    if (text[0])
        big(x, f.y + 26, text, C_BLACK);
    else
        big(x, f.y + 26, "Type a few letters", C_DISABLED);
    ui_vline(x + w, f.y + 9, 21, C_BLACK);
    SetClip(save);
    DisposeRgn(save);

    if (!text[0]) {
        static const char *const hints[][2] = {
            { "juke", "opens the Jukebox" }, { "dark", "finds the setting for it" }, { "shopping", "finds it in your files, and inside them" },
            { "12 x 7.5", "works it out" }, { "dkt", "first letters will do" },
        };
        int y = c.y + TOP + 34;
        for (int i = 0; i < (int)ARRAY_SIZE(hints); i++, y += 30) {
            ui_text(c.x + 200 - ui_text_width(hints[i][0]), y, hints[i][0], C_BLACK);
            ui_text(c.x + 220, y, hints[i][1], C_SHADOW);
        }
        const char *foot = "Return opens it.  Command-Return shows where it is.  Escape goes back.";
        ui_text(c.x + (c.w - ui_text_width(foot)) / 2, c.y + c.h - 40, foot, C_SHADOW);
        return;
    }
    for (int i = top; i < n && i < top + ROWS; i++) {
        const struct any_hit *h = &hit[i];
        rect_t k = row(c, i - top);
        bool on = i == chosen;
        if (on) {
            if (ROUNDED)
                theme_box(k.x, k.y, k.x + k.w, k.y + k.h, 8, theme_flatshade(C_HILITE), C_HILITE, GLASS, false);
            else
                ui_fill(k, C_HILITE);
        }
        const uint32_t *px = picture(h);
        if (px)
            ui_blit_keyed(k.x + 8, k.y + 3, PIC, PIC, px, PIC);
        const char *kind = h->within ? "Found inside" : kinds[h->kind];
        int kw = ui_text_width(kind), room = k.w - 46 - kw - 24, nw = MIN(ui_text_width(h->name), h->more[0] ? room * 6 / 10 : room);
        color_t ink = on ? 0xffffff : C_BLACK, pale = on ? 0xffffff : C_SHADOW;
        ui_text_clipped(k.x + 46, k.y + 9, h->name, nw + 1, ink);
        if (h->more[0])
            ui_text_clipped(k.x + 46 + nw + 14, k.y + 9, h->more, room - nw - 14, pale);
        ui_text(k.x + k.w - 12 - kw, k.y + 9, kind, pale);
    }
}

/* 0: nothing; 1: draw again; 2: open the one chosen; 3: show where it is; 4: close */
int anypanel_key(int ch, bool command)
{
    int len = (int)strlen(text);
    switch (ch) {
    case 0x1b:
        return 4;
    case '\r':
    case 3:
        return chosen < n ? command ? 3 : 2 : 0;
    case 0x1e:                                  /* up, down */
    case 0x1f:
        if (!n)
            return 0;
        chosen = MAX(0, MIN(n - 1, chosen + (ch == 0x1e ? -1 : 1)));
        top = MAX(chosen - ROWS + 1, MIN(top, chosen));
        return 1;
    case 0x1c:                                  /* left, right */
    case 0x1d:
        at = ch == 0x1c ? command ? 0 : MAX(0, at - 1) : command ? len : MIN(len, at + 1);
        return 1;
    case 8:
        if (!at)
            return 0;
        if (command) {
            memmove(text, text + at, (size_t)(len - at) + 1);
            at = 0;
        } else {
            memmove(text + at - 1, text + at, (size_t)(len - at) + 1);
            at--;
        }
        break;
    default:
        if (ch < ' ' || ch == 0x7f || command || len >= (int)sizeof text - 1)
            return 0;
        memmove(text + at + 1, text + at, (size_t)(len - at) + 1);
        text[at++] = (char)ch;
    }
    look(false);
    return 1;
}

int anypanel_click(rect_t r, int x, int y)
{
    rect_t c = window_content(r);
    for (int i = 0; i < ROWS && top + i < n; i++)
        if (rect_contains(row(c, i), x, y)) {
            chosen = top + i;
            return 2;
        }
    return 0;
}
bool anypanel_wheel(int by)
{
    int t = MAX(0, MIN(n - ROWS, top + by));
    if (t == top)
        return false;
    top = t;
    return true;
}
