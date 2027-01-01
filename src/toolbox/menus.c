/*
 * Menu Manager - original implementation (see menus.h).
 */
#include "toolbox/menus.h"
#include "toolbox/eventmgr.h"
#include "toolbox/fonts.h"
#include "toolbox/qdint.h"
#include "kprintf.h"

struct mm_hooks mm_hooks;

#define MAXMENUS 16
static struct { MenuHandle h; int16_t left, width; } bar[MAXMENUS + 1];   /* + the Application menu */
static int nbar;
/* The hierarchical portion of the menu list (InsertMenu with beforeID
 * hierMenu, -1): menus that are not in the bar, such as those of pop-up
 * controls, found by GetMenuHandle. */
#define MAXHIER 32
static MenuHandle hier[MAXHIER];
static int nhier;
static MenuHandle appm;                     /* the Application menu, the system's */
static uint8_t apptitle[64];                /* its title: the front application's name */
static int16_t hilited;                     /* menu ID whose title is highlighted */
static GrafPtr mport;                       /* a colour port on the whole screen */
static Ptr glyph_bm;                        /* 1-bit BitMap for the check and command glyphs */

/* Platinum colours */
#include "toolbox/theme.h"

#define ITEM_H 18
#define SEP_H  8

/* ---- MenuInfo access ---- */
static uint32_t mbase(MenuHandle m) { return deref(m); }
static int16_t menu_id(MenuHandle m) { return (int16_t)rd16(mbase(m) + kMenuID); }

/* Offset (from the start of the record) of item `item`'s text, or 0. */
static uint32_t item_off(MenuHandle m, int item)
{
    uint32_t b = mbase(m), off = kMenuData + 1 + rd8(b + kMenuData);
    Size size = GetHandleSize(m);
    for (int i = 1; off < (uint32_t)size && rd8(b + off); i++) {
        if (i == item)
            return off;
        off += 1 + rd8(b + off) + 4;
    }
    return 0;
}

static uint32_t end_off(MenuHandle m)     /* offset of the terminating 0 */
{
    uint32_t b = mbase(m), off = kMenuData + 1 + rd8(b + kMenuData);
    while (rd8(b + off))
        off += 1 + rd8(b + off) + 4;
    return off;
}

int16_t CountMenuItems(MenuHandle m)
{
    int n = 0;
    while (item_off(m, n + 1))
        n++;
    return (int16_t)n;
}

/* item attribute bytes: 0 icon, 1 cmd, 2 mark, 3 style */
static uint32_t attr(MenuHandle m, int item, int which)
{
    uint32_t o = item_off(m, item);
    return o ? mbase(m) + o + 1 + rd8(mbase(m) + o) + (uint32_t)which : 0;
}

bool mm_item_enabled(MenuHandle m, int16_t item)
{
    uint32_t f = rd32(mbase(m) + kMenuEnableFlags);
    if (!(f & 1))
        return false;
    return item > 31 || (f & (1u << item));
}

static void set_flag(MenuHandle m, int item, bool on)
{
    if (item > 31)
        return;
    uint32_t a = mbase(m) + kMenuEnableFlags, f = rd32(a);
    wr32(a, on ? f | (1u << item) : f & ~(1u << item));
}

void EnableItem(MenuHandle m, int16_t item) { set_flag(m, item, true); }
void DisableItem(MenuHandle m, int16_t item) { set_flag(m, item, false); }

static bool is_separator(MenuHandle m, int item)
{
    uint32_t o = item_off(m, item);
    return o && rd8(mbase(m) + o) >= 1 && rd8(mbase(m) + o + 1) == '-';
}

void GetMenuItemText(MenuHandle m, int16_t item, uint8_t *t)
{
    uint32_t o = item_off(m, item);
    t[0] = 0;
    if (o)
        memcpy(t, G(mbase(m) + o), 1 + rd8(mbase(m) + o));
}

void CheckItem(MenuHandle m, int16_t item, bool c) { SetItemMark(m, item, c ? checkMark : noMark); }
void SetItemMark(MenuHandle m, int16_t item, int16_t v) { uint32_t a = attr(m, item, 2); if (a) wr8(a, (uint8_t)v); }
void GetItemMark(MenuHandle m, int16_t item, int16_t *v) { uint32_t a = attr(m, item, 2); *v = a ? rd8(a) : 0; }
void SetItemCmd(MenuHandle m, int16_t item, int16_t v) { uint32_t a = attr(m, item, 1); if (a) wr8(a, (uint8_t)v); }
void GetItemCmd(MenuHandle m, int16_t item, int16_t *v) { uint32_t a = attr(m, item, 1); *v = a ? rd8(a) : 0; }
void SetItemStyle(MenuHandle m, int16_t item, int16_t v) { uint32_t a = attr(m, item, 3); if (a) wr8(a, (uint8_t)v); }
void GetItemStyle(MenuHandle m, int16_t item, int16_t *v) { uint32_t a = attr(m, item, 3); *v = a ? rd8(a) : 0; }

/* Replace `oldlen` bytes at `off` with `n` bytes from `src` (native). */
static bool splice(MenuHandle m, uint32_t off, uint32_t oldlen, const uint8_t *src, uint32_t n)
{
    Size size = GetHandleSize(m);
    if (n > oldlen) {
        SetHandleSize(m, size + (Size)(n - oldlen));
        if (MemError())
            return false;
    }
    uint8_t *p = G(mbase(m));
    memmove(p + off + n, p + off + oldlen, (size_t)size - off - oldlen);
    if (n)
        memcpy(p + off, src, n);
    if (n < oldlen)
        SetHandleSize(m, size - (Size)(oldlen - n));
    return true;
}

void SetMenuItemText(MenuHandle m, int16_t item, const uint8_t *t)
{
    uint32_t o = item_off(m, item);
    if (o)
        splice(m, o, 1 + rd8(mbase(m) + o), t, 1u + t[0]);
}

/* ---- 68k menu definitions ----
 * A menu whose menuProc is a handle (a 'MDEF' resource, set by GetMenu
 * from the ID in the 'MENU', or by the application) is sized, drawn and
 * tracked by that 68k code, through the caller set with mm_set_defs.
 * A menuProc of 0 is Ninefold's own Platinum definition. */
static struct mm_defs defs;
void mm_set_defs(const struct mm_defs *d) { defs = *d; }

static Handle mdef_of(MenuHandle m)
{
    Handle h = m && defs.call ? rd32(mbase(m) + kMenuProc) : 0;
    return h && deref(h) ? h : 0;
}

/* Call the definition with a menuRect and a whichItem in guest memory. */
static void mdef(MenuHandle m, int16_t msg, const Rect *r, Point hit, int *item)
{
    Handle h = mdef_of(m);
    uint32_t a = h ? NewPtrClear(10) : 0;
    if (!a)
        return;
    if (r)
        wr_rect(a, r);
    wr16(a + 8, (uint16_t)(item ? *item : 0));
    defs.call(defs.owner ? defs.owner() : NULL, h, msg, m, a, hit, a + 8);
    if (item)
        *item = (int16_t)rd16(a + 8);
    DisposePtr(a);
}

/* ---- creating menus ---- */
static GrafPtr menu_port(void);

void CalcMenuSize(MenuHandle m)
{
    GrafPtr save;
    GetPort(&save);
    SetPort(menu_port());
    if (mdef_of(m)) {
        mdef(m, mSizeMsg, NULL, (Point){ 0, 0 }, NULL);
        SetPort(save);
        return;
    }
    int n = CountMenuItems(m), w = 0, h = 4;
    int cmds = 0;
    for (int i = 1; i <= n; i++) {
        if (is_separator(m, i)) {
            h += SEP_H;
            continue;
        }
        h += ITEM_H;
        int16_t st, cmd;
        GetItemStyle(m, (int16_t)i, &st);
        GetItemCmd(m, (int16_t)i, &cmd);
        TextFace(st);
        uint8_t t[256];
        GetMenuItemText(m, (int16_t)i, t);
        w = MAX(w, StringWidth(t));
        cmds = MAX(cmds, cmd > 0x20 ? 36 : cmd == kForceQuitCmd ? 58 : cmd == kFindAnythingCmd ? 60 : 0);     /* a key; 0x1B-0x1F are special */
    }
    TextFace(0);
    w += 16 + 22 + cmds;
    wr16(mbase(m) + kMenuWidth, (uint16_t)MAX(w, 60));
    wr16(mbase(m) + kMenuHeight, (uint16_t)h);
    SetPort(save);
}

MenuHandle NewMenu(int16_t id, const uint8_t *title)
{
    MenuHandle m = NewHandleClear(kMenuData + 1 + title[0] + 1);
    if (!m)
        return 0;
    uint32_t b = mbase(m);
    wr16(b + kMenuID, (uint16_t)id);
    wr32(b + kMenuEnableFlags, 0xffffffffu);
    memcpy(G(b + kMenuData), title, 1u + title[0]);
    return m;
}

MenuHandle GetMenu(int16_t resID)
{
    MenuHandle m = GetResource(FOUR_CC('M', 'E', 'N', 'U'), resID);
    if (!m)
        return 0;
    HNoPurge(m);
    /* the resource holds the MDEF's ID in menuProc's first word */
    int16_t def = (int16_t)rd16(mbase(m) + kMenuProc);
    Handle h = def && defs.call ? GetResource(FOUR_CC('M', 'D', 'E', 'F'), def) : 0;
    if (h)
        HLock(h);
    wr32(mbase(m) + kMenuProc, h);
    CalcMenuSize(m);
    return m;
}

void DisposeMenu(MenuHandle m)
{
    if (!m)
        return;
    int16_t id;
    ResType t;
    GetResInfo(m, &id, &t, NULL);
    if (ResError() == noErr && t == FOUR_CC('M', 'E', 'N', 'U'))
        ReleaseResource(m);
    else
        DisposeHandle(m);
}

/* Parse items in AppendMenu syntax and insert them after `after`. */
static void add_items(MenuHandle m, const uint8_t *data, int after)
{
    int n = data[0], i = 1;
    int count = CountMenuItems(m);
    int pos = MIN(MAX(after, 0), count);
    while (i <= n) {
        uint8_t rec[256 + 4], text[256];
        int tl = 0;
        uint8_t icon = 0, cmd = 0, mark = 0, style = 0;
        bool disabled = false;
        for (; i <= n && data[i] != ';' && data[i] != '\r'; i++) {
            uint8_t c = data[i];
            if ((c == '^' || c == '!' || c == '<' || c == '/') && i < n) {
                uint8_t v = data[++i];
                if (c == '^') icon = (uint8_t)(v - '0');
                else if (c == '!') mark = v;
                else if (c == '/') cmd = v;
                else style |= v == 'B' ? bold : v == 'I' ? italic : v == 'U' ? underline :
                              v == 'O' ? outline : v == 'S' ? shadow : 0;
            } else if (c == '(') {
                disabled = true;
            } else if (tl < 255) {
                text[1 + tl++] = c;
            }
        }
        i++;                                /* skip the separator */
        if (tl == 0)
            continue;
        text[0] = (uint8_t)tl;
        memcpy(rec, text, 1u + (unsigned)tl);
        rec[1 + tl] = icon;
        rec[2 + tl] = cmd;
        rec[3 + tl] = mark;
        rec[4 + tl] = style;
        uint32_t off = pos < CountMenuItems(m) ? item_off(m, pos + 1) : end_off(m);
        if (!splice(m, off, 0, rec, 5u + (unsigned)tl))
            return;
        pos++;
        /* items from pos on move up one: so do their enable bits */
        if (pos <= 31) {
            uint32_t fa = mbase(m) + kMenuEnableFlags, f = rd32(fa);
            uint32_t keep = f & ((1u << pos) - 1), moved = pos < 31 ? (f >> pos) << (pos + 1) : 0;
            wr32(fa, keep | moved | (disabled ? 0 : 1u << pos));
        }
    }
    CalcMenuSize(m);
}

void AppendMenu(MenuHandle m, const uint8_t *data) { add_items(m, data, 1 << 14); }
void InsertMenuItem(MenuHandle m, const uint8_t *data, int16_t after) { add_items(m, data, after); }

void DeleteMenuItem(MenuHandle m, int16_t item)
{
    uint32_t o = item_off(m, item);
    if (!o)
        return;
    splice(m, o, 5u + rd8(mbase(m) + o), NULL, 0);
    if (item <= 31) {                       /* later items move down one */
        uint32_t a = mbase(m) + kMenuEnableFlags, f = rd32(a);
        uint32_t low = f & ((1u << item) - 1), high = item < 31 ? (f >> (item + 1)) << item : 0;
        wr32(a, low | high | 0x80000000u);  /* item 32 (always enabled) becomes 31 */
    }
    CalcMenuSize(m);
}

/* Add `nm` to the sorted list (case-insensitive), unless it is there */
static void add_name(uint8_t (*names)[256], int *k, int max, const uint8_t *nm)
{
    for (int d = 0; d < *k; d++)            /* the same name further down the chain (ROM fonts) */
        if (pstr_equal(names[d], nm))
            return;
    if (*k >= max)
        return;
    int j = (*k)++;
    while (j > 0) {                         /* insertion sort, case-insensitive */
        int a = 0, la = names[j - 1][0], lb = nm[0], cmp = 0;
        for (; a < la && a < lb && !cmp; a++) {
            int x = names[j - 1][1 + a], y = nm[1 + a];
            x = x >= 'a' && x <= 'z' ? x - 32 : x;
            y = y >= 'a' && y <= 'z' ? y - 32 : y;
            cmp = x - y;
        }
        if (!cmp) cmp = la - lb;
        if (cmp <= 0) break;
        memcpy(names[j], names[j - 1], 256);
        j--;
    }
    memcpy(names[j], nm, 256);
}

void AppendResMenu(MenuHandle m, ResType type)
{
    int n = CountResources(type);
    static uint8_t names[64][256];
    int k = 0;
    for (int i = 1; i <= n && k < 64; i++) {
        SetResLoad(false);
        Handle h = GetIndResource(type, (int16_t)i);
        SetResLoad(true);
        if (!h)
            continue;
        uint8_t nm[256];
        GetResInfo(h, NULL, NULL, nm);
        if (!nm[0] || nm[1] == '.' || nm[1] == '%')    /* hidden by convention */
            continue;
        add_name(names, &k, 64, nm);
    }
    if (mm_hooks.res_names) {               /* names from elsewhere: desk accessory files */
        static uint8_t more[16][256];
        int got = mm_hooks.res_names(type, more, 16);
        for (int i = 0; i < got; i++)
            add_name(names, &k, 64, more[i]);
    }
    for (int i = 0; i < k; i++) {
        /* names may contain metacharacters: add with no parsing */
        uint8_t rec[260];
        int tl = names[i][0];
        memcpy(rec, names[i], 1u + (unsigned)tl);
        memset(rec + 1 + tl, 0, 4);
        int pos = CountMenuItems(m);
        if (!splice(m, end_off(m), 0, rec, 5u + (unsigned)tl))
            break;
        EnableItem(m, (int16_t)(pos + 1));
    }
    CalcMenuSize(m);
}

/* ---- the menu bar ---- */
static GrafPtr menu_port(void)
{
    if (!mport) {
        GrafPtr save;
        GetPort(&save);
        THz z = GetZone();
        SetZone(SystemZone());                  /* the system's, whoever asks first */
        mport = NewPortNative(true);
        SetZone(z);
        SetPort(save);
    }
    return mport;
}

static void make_glyphs(void)
{
    /* rows 0-9: command key (our drawing of U+2318), rows 10-19: check mark, rows 20-29: option */
    static const uint16_t rows[30] = {
        0x6180, 0x9240, 0x9240, 0x7f80, 0x1200, 0x1200, 0x7f80, 0x9240, 0x9240, 0x6180,
        0x0000, 0x0040, 0x00c0, 0x0180, 0x8300, 0xc600, 0x6c00, 0x3800, 0x1000, 0x0000,
        0x0000, 0xe3c0, 0x1000, 0x1000, 0x0800, 0x0800, 0x0400, 0x0400, 0x03c0, 0x0000,
    };
    THz z = GetZone();
    SetZone(SystemZone());                      /* the system's, whoever draws first */
    Ptr bits = NewPtrClear(2 * 30);
    glyph_bm = NewPtrClear(14);
    SetZone(z);
    for (int i = 0; i < 30; i++)
        wr16(bits + 2 * (uint32_t)i, rows[i]);
    wr32(glyph_bm, bits);
    wr16(glyph_bm + 4, 2);
    wr_rect(glyph_bm + 6, &(Rect){ 0, 0, 30, 16 });
}

void InitMenus(void)
{
    nbar = 0;
    nhier = 0;
    hilited = 0;
    menu_port();
    if (!glyph_bm)
        make_glyphs();
    DrawMenuBar();
}

static void color(uint32_t rgb)
{
    RGBColor c = { (uint16_t)((rgb >> 16) * 0x101), (uint16_t)((rgb >> 8 & 0xff) * 0x101), (uint16_t)((rgb & 0xff) * 0x101) };
    RGBForeColor(&c);
}

static void fill(int l, int t, int r, int b, uint32_t rgb)
{
    Rect x = { (int16_t)t, (int16_t)l, (int16_t)b, (int16_t)r };
    color(rgb);
    PaintRect(&x);
}

static int screen_width(void)
{
    Rect r;
    GetPortRect(&r);
    return r.right - r.left;
}

static bool is_logo(MenuHandle m)
{
    uint32_t t = mbase(m) + kMenuData;
    return rd8(t) == 1 && rd8(t + 1) == kAppleMenuTitle;
}

/* The titles in the bar: the application's menus, then (when the Process
 * Manager provides one) the Application menu, kept at the right end of
 * every menu bar in slot nbar. */
static int ntitles(void)
{
    if (!mm_hooks.app_build)
        return nbar;
    if (!appm) {
        THz z = GetZone();
        SetZone(SystemZone());                  /* it outlives any application */
        appm = NewMenu(kApplicationMenuID, (const uint8_t *)"\x01?");
        SetZone(z);
    }
    if (!appm)
        return nbar;
    bar[nbar].h = appm;
    return nbar + 1;
}

static void layout(void)
{
    int x = 10;
    TextFont(systemFont);
    TextSize(12);
    TextFace(0);
    for (int i = 0; i < nbar; i++) {
        bar[i].left = (int16_t)x;
        bar[i].width = (int16_t)(is_logo(bar[i].h) ? 30 : StringWidth(G(mbase(bar[i].h) + kMenuData)) + 16);
        x += bar[i].width;
    }
    if (ntitles() > nbar) {
        apptitle[0] = 0;
        if (mm_hooks.app_title)
            mm_hooks.app_title(apptitle);
        if (!apptitle[0])
            memcpy(apptitle, "\x0b" "Application", 12);
        int w = StringWidth(apptitle) + 16 + 20;            /* a 16-pixel icon, then the name */
        int left = screen_width() - mm_hooks.right_margin - w;
        bar[nbar].left = (int16_t)MAX(left, x);
        bar[nbar].width = (int16_t)w;
    }
}

static void jelly(int l, int t, int r, int b, bool hi)          /* shaded, for that look and the dressed ones */
{
    if (LOOK == LOOK_DRESS) {
        for (int y = t; y < b; y++)
            fill(l, y, r, y + 1, theme_shade(hi ? DRESS->chosen : DRESS->bar, y - t, b - t));
        return;
    }
    if (!hi && qd_is_night()) {
        fill(l, t, r, b, C_PLAT);
        return;
    }
    if (!hi && PORCELAIN && qd_glass) {
        theme_glass(l, t, r, b);
        return;
    }
    for (int y = t; y < b; y++)
        fill(l, y, r, y + 1, hi ? theme_mix(theme_mix(C_HILITE, 0xffffff, y == t ? 110 : 70), C_HILITE, (y - t) * 256 / (b - t)) : theme_bar(y - t, kMenuBarHeight - 3));
}

static void draw_title(int i, bool hi)
{
    MenuHandle m = bar[i].h;
    int x = bar[i].left;
    fill(x, 1, x + bar[i].width, kMenuBarHeight - 2, hi ? C_HILITE : C_PLAT);
    if (ROUNDED)
        jelly(x, 1, x + bar[i].width, kMenuBarHeight - 2, hi);
    if (m == appm && i == nbar) {
        int tx = x + 8;
        if (mm_hooks.draw_app_icon) {
            mm_hooks.draw_app_icon(x + 8, 2, hi);
            tx += 20;
        }
        color(hi ? 0xffffff : BAR_INK);
        TextFont(systemFont);
        TextSize(12);
        MoveTo((int16_t)tx, 15);
        DrawString(apptitle);
        return;
    }
    if (is_logo(m)) {
        if (mm_hooks.draw_logo)
            mm_hooks.draw_logo(x + 8, 4, hi);
        else
            fill(x + 9, 5, x + 21, 15, hi ? 0xffffff : 0x000000);
        return;
    }
    color(hi ? 0xffffff : mm_item_enabled(m, 0) ? BAR_INK : LOOK == LOOK_DRESS ? theme_mix(BAR_INK, DRESS->bar.foot, 128) : C_DISABLED);
    TextFont(systemFont);
    TextSize(12);
    MoveTo((int16_t)(x + 8), 15);
    DrawString(G(mbase(m) + kMenuData));
}

static int index_of(int16_t id)
{
    int n = ntitles();
    for (int i = 0; i < n; i++)
        if (menu_id(bar[i].h) == id)
            return i;
    return -1;
}

/* A program that takes the whole screen sets MBarHeight to 0 (68k
 * programs did it in low memory): the bar, and what the system draws in
 * it, are left alone until the program, or another in front, shows it. */
static bool bar_hidden;
void (*mm_bar_hook)(bool hidden);       /* the Window Manager: windows may cover the bar's strip while it is hidden */
void mm_hide_bar(bool hide)
{
    bool was = bar_hidden;
    bar_hidden = hide;
    if (was != hide && mm_bar_hook)
        mm_bar_hook(hide);
}
bool mm_bar_hidden(void) { return bar_hidden; }

void DrawMenuBar(void)
{
    if (bar_hidden)
        return;
    GrafPtr save;
    GetPort(&save);
    SetPort(menu_port());
    int w = screen_width();
    if (!PORCELAIN)
        fill(0, 0, w, kMenuBarHeight, C_PLAT);
    if (ROUNDED)
        jelly(0, 1, w, kMenuBarHeight - 1, false);
    fill(0, 0, w, 1, LOOK == LOOK_DRESS ? theme_mix(DRESS->bar.top, 0xffffff, 60) : 0xffffff);
    if (!theme_flat())
        fill(0, kMenuBarHeight - 2, w, kMenuBarHeight - 1, C_PLAT_DK);
    fill(0, kMenuBarHeight - 1, w, kMenuBarHeight, LOOK == LOOK_DRESS ? DRESS->line : LOOK == LOOK_GLASS ? 0x7c8294 : PORCELAIN ? 0xc4c6d8 : 0x000000);
    layout();
    int n = ntitles();
    for (int i = 0; i < n; i++)
        draw_title(i, menu_id(bar[i].h) == hilited && hilited);
    /* rounded screen corners, as on the classic desktop */
    fill(0, 0, 2, 1, 0); fill(0, 1, 1, 2, 0);
    fill(w - 2, 0, w, 1, 0); fill(w - 1, 1, w, 2, 0);
    if (mm_hooks.draw_extras)
        mm_hooks.draw_extras();
    SetPort(save);
}

void InvalMenuBar(void) { DrawMenuBar(); }
int16_t GetMBarHeight(void) { return kMenuBarHeight; }

static int hier_of(int16_t id)
{
    for (int i = 0; i < nhier; i++)
        if (menu_id(hier[i]) == id)
            return i;
    return -1;
}

void InsertMenu(MenuHandle m, int16_t before)
{
    if (m && before == hierMenu) {
        if (nhier < MAXHIER && hier_of(menu_id(m)) < 0)
            hier[nhier++] = m;
        return;
    }
    if (!m || nbar == MAXMENUS || index_of(menu_id(m)) >= 0)
        return;
    int at = before ? index_of(before) : -1;
    if (at < 0)
        at = nbar;
    for (int i = nbar; i > at; i--)
        bar[i] = bar[i - 1];
    bar[at].h = m;
    nbar++;
}

void DeleteMenu(int16_t id)
{
    int k = hier_of(id);
    if (k >= 0) {
        for (; k < nhier - 1; k++)
            hier[k] = hier[k + 1];
        nhier--;
        return;
    }
    int i = index_of(id);
    if (i < 0 || i >= nbar)                 /* the Application menu stays */
        return;
    for (; i < nbar - 1; i++)
        bar[i] = bar[i + 1];
    nbar--;
    if (hilited == id)
        hilited = 0;
}

void ClearMenuBar(void) { nbar = 0; nhier = 0; hilited = 0; }

MenuHandle GetMenuHandle(int16_t id)
{
    int i = index_of(id);
    if (i >= 0)
        return bar[i].h;
    i = hier_of(id);
    return i >= 0 ? hier[i] : 0;
}

/* The list handle (Ninefold's own layout): count (2), then a 6-byte entry
 * for each menu: MenuHandle (4), left edge (2); then the hierarchical
 * portion: count (2) and a MenuHandle (4) for each. */
Handle GetMenuBar(void)
{
    Handle h = NewHandleClear(4 + 6 * (Size)nbar + 4 * (Size)nhier);
    if (!h)
        return 0;
    wr16(deref(h), (uint16_t)nbar);
    for (int i = 0; i < nbar; i++) {
        wr32(deref(h) + 2 + 6 * (uint32_t)i, bar[i].h);
        wr16(deref(h) + 6 + 6 * (uint32_t)i, (uint16_t)bar[i].left);
    }
    uint32_t o = deref(h) + 2 + 6 * (uint32_t)nbar;
    wr16(o, (uint16_t)nhier);
    for (int i = 0; i < nhier; i++)
        wr32(o + 2 + 4 * (uint32_t)i, hier[i]);
    return h;
}

void SetMenuBar(Handle list)
{
    if (!list)
        return;
    int n = MIN(rd16(deref(list)), MAXMENUS);
    nbar = 0;
    for (int i = 0; i < n; i++)
        bar[nbar++].h = rd32(deref(list) + 2 + 6 * (uint32_t)i);
    nhier = 0;
    Size len = GetHandleSize(list);
    uint32_t o = 2 + 6 * (uint32_t)rd16(deref(list));
    if (len >= (Size)o + 2) {
        int k = MIN(rd16(deref(list) + o), MAXHIER);
        for (int i = 0; i < k && len >= (Size)(o + 6 + 4 * (uint32_t)i); i++)
            hier[nhier++] = rd32(deref(list) + o + 2 + 4 * (uint32_t)i);
    }
    hilited = 0;
}

Handle GetNewMBar(int16_t id)
{
    Size len;
    const uint8_t *r = res_bytes(FOUR_CC('M', 'B', 'A', 'R'), id, &len);
    if (!r || len < 2)
        return 0;
    int n = be16(r);
    if (len < 2 + 2 * n)
        return 0;
    int16_t ids[MAXMENUS];
    n = MIN(n, MAXMENUS);
    for (int i = 0; i < n; i++)
        ids[i] = (int16_t)be16(r + 2 + 2 * i);      /* copy now: GetMenu may move memory */
    Handle h = NewHandleClear(2 + 6 * n);
    if (!h)
        return 0;
    int k = 0;
    for (int i = 0; i < n; i++) {
        MenuHandle m = GetMenu(ids[i]);
        if (m)
            wr32(deref(h) + 2 + 6 * (uint32_t)k++, m);
    }
    wr16(deref(h), (uint16_t)k);
    return h;
}

void HiliteMenu(int16_t id)
{
    if (id == hilited)
        return;
    GrafPtr save;
    GetPort(&save);
    SetPort(menu_port());
    layout();
    int o = index_of(hilited), n = index_of(id);
    hilited = id;
    if (o >= 0) draw_title(o, false);
    if (n >= 0) draw_title(n, true);
    SetPort(save);
}

void FlashMenuBar(int16_t id)
{
    GrafPtr save;
    GetPort(&save);
    SetPort(menu_port());
    int i = index_of(id);
    Rect r = { 0, 0, kMenuBarHeight, (int16_t)screen_width() };
    if (i >= 0)
        r = (Rect){ 1, bar[i].left, kMenuBarHeight - 2, (int16_t)(bar[i].left + bar[i].width) };
    InvertRect(&r);
    SetPort(save);
}

/* ---- pull-down menus ---- */
#define POPUP 1000
#define SIDE  1001
#define MAXDEEP 5                           /* a menu and the ones beside it */

/* The open menus: the first hangs from the bar (or pops up), each of the
 * others belongs to the highlighted item of the one before it (1.9). `open`
 * is the last of them, the only one that is drawn on. */
static struct open_menu {
    int index;                              /* in bar[], -1: none; POPUP: a pop-up menu; SIDE: beside an item */
    MenuHandle m;                           /* the open menu */
    Rect r;                                 /* menu body, global */
    GWorldPtr save;                         /* the bits behind, with the shadow */
    int item;                               /* highlighted item, 0: none */
    bool layered;                           /* in a layer of its own: nothing to put back */
} opened[MAXDEEP];
static int deep;
#define open opened[deep]
static uint32_t over_since;                 /* the pointer came to the item it is over, or strayed from it */
static int over_x;

/* The menu that opens beside an item: its command is hMenuCmd and its mark
 * the menu's ID (IM: Toolbox Essentials, ch. 3). The system has some of its
 * own, for the Indigo menu (mm_hooks.submenu). 0: none. */
static MenuHandle side_menu(MenuHandle m, int item, bool fresh)
{
    int16_t cmd = 0, id = 0;
    if (!item || mdef_of(m))
        return 0;
    GetItemCmd(m, (int16_t)item, &cmd);
    if (cmd != hMenuCmd)
        return 0;
    GetItemMark(m, (int16_t)item, &id);
    MenuHandle s = 0;
    int k = hier_of(id);
    if (k >= 0)
        s = hier[k];
    else if (mm_hooks.submenu)
        s = mm_hooks.submenu(id, fresh);
    return s && deref(s) ? s : 0;
}

static int item_top(MenuHandle m, int item)
{
    int y = open.r.top + 2;
    for (int i = 1; i < item; i++)
        y += is_separator(m, i) ? SEP_H : ITEM_H;
    return y;
}

static void glyph(int which, int x, int y, uint32_t rgb)
{
    Rect s = { (int16_t)(which * 10), 0, (int16_t)(which * 10 + 10), 10 };
    Rect d = { (int16_t)y, (int16_t)x, (int16_t)(y + 10), (int16_t)(x + 10) };
    color(rgb);
    CopyBits(glyph_bm, mport + gpPortBits, &s, &d, srcOr, 0);
}

static void draw_item(MenuHandle m, int item, bool hi)
{
    int y = item_top(m, item);
    Rect r = open.r;
    if (is_separator(m, item)) {
        if (ROUNDED) {
            fill(r.left + 10, y + 3, r.right - 10, y + 4, theme_mix(C_PLAT_DK, C_PLAT, 110));
            return;
        }
        fill(r.left + 1, y + 3, r.right - 1, y + 4, C_PLAT_DK);
        if (LOOK == LOOK_MONO)              /* dots */
            for (int x = r.left + 1; x < r.right - 1; x++)
                fill(x, y + 3, x + 1, y + 4, x & 1 ? 0x000000 : 0xffffff);
        if (!theme_flat())
            fill(r.left + 1, y + 4, r.right - 1, y + 5, 0xffffff);
        return;
    }
    bool en = mm_item_enabled(m, (int16_t)item);
    hi = hi && en;
    fill(r.left + 1, y, r.right - 1, y + ITEM_H, hi ? C_HILITE : C_PLAT);
    if (hi && PORCELAIN) {                      /* a bar with round ends, in from the sides */
        fill(r.left + 1, y, r.right - 1, y + ITEM_H, C_PLAT);
        theme_box(r.left + 4, y, r.right - 4, y + ITEM_H, 5, theme_flatshade(C_HILITE), C_HILITE, GLASS, false);
    } else if (hi && (ROUNDED))
        jelly(r.left + 1, y, r.right - 1, y + ITEM_H, true);
    if (!hi && !theme_flat()) {                 /* keep the bevel */
        fill(r.left + 1, y, r.left + 2, y + ITEM_H, 0xffffff);
        fill(r.right - 2, y, r.right - 1, y + ITEM_H, C_PLAT_DK);
        if (item == 1)
            fill(r.left + 1, r.top + 1, r.right - 1, r.top + 2, 0xffffff);
    }
    uint32_t ink = hi ? QD_WHITE : en ? 0x000000 : C_DISABLED;
    int16_t mark, cmd, style;
    GetItemMark(m, (int16_t)item, &mark);
    GetItemCmd(m, (int16_t)item, &cmd);
    GetItemStyle(m, (int16_t)item, &style);
    if (cmd == hMenuCmd) {                      /* another menu beside it: an arrow */
        for (int i = 0; i < 5; i++)
            fill(r.right - 15 + i, y + 4 + i, r.right - 14 + i, y + 13 - i, ink);
        mark = 0;
    }
    if (mark == checkMark)
        glyph(1, r.left + 4, y + 4, ink);
    else if (mark) {
        color(ink);
        MoveTo((int16_t)(r.left + 4), (int16_t)(y + 14));
        DrawChar((uint8_t)mark);
    }
    uint8_t t[256];
    GetMenuItemText(m, (int16_t)item, t);
    color(ink);
    TextFace(style);
    MoveTo((int16_t)(r.left + 16), (int16_t)(y + 14));
    DrawString(t);
    TextFace(0);
    if (cmd == kForceQuitCmd) {
        glyph(2, r.right - 54, y + 4, ink);
        glyph(0, r.right - 41, y + 4, ink);
        color(ink);
        MoveTo((int16_t)(r.right - 29), (int16_t)(y + 14));
        DrawString((const uint8_t *)"\x03" "esc");
    }
    if (cmd == kFindAnythingCmd) {
        glyph(0, r.right - 54, y + 4, ink);
        color(ink);
        MoveTo((int16_t)(r.right - 42), (int16_t)(y + 14));
        DrawString((const uint8_t *)"\x05" "space");
    }
    if (cmd > 0x20) {
        glyph(0, r.right - 32, y + 4, ink);
        color(ink);
        MoveTo((int16_t)(r.right - 18), (int16_t)(y + 14));
        DrawChar((uint8_t)cmd);
    }
}

uint32_t menu_line(void) { return LOOK == LOOK_DRESS ? theme_mix(DRESS->line, C_PLAT_DK, 70) : LOOK == LOOK_GLASS ? 0x8c90a0 : PORCELAIN ? NIGHT ? 0x6e669c : 0xb2b4ca : 0x000000; }

static void draw_body(void);
static void layer(enum mm_layer what)
{
    if (open.layered)
        mm_hooks.layer(what, NULL);
}

static void open_menu(int index)
{
    MenuHandle m = bar[index].h;
    if (m == appm && mm_hooks.app_build)
        mm_hooks.app_build(m);              /* the running applications, now */
    CalcMenuSize(m);
    int w = (int16_t)rd16(mbase(m) + kMenuWidth), h = (int16_t)rd16(mbase(m) + kMenuHeight);
    Rect pr;
    GetPortRect(&pr);
    int left = MIN(bar[index].left, pr.right - w - 4);
    open.r = (Rect){ kMenuBarHeight - 1, (int16_t)left, (int16_t)(kMenuBarHeight - 1 + h), (int16_t)(left + w) };
    open.index = index;
    open.m = m;
    draw_title(index, true);
    hilited = menu_id(m);
    draw_body();
}

/* Save what's behind open.r and draw the open menu there. */
static void draw_body(void)
{
    MenuHandle m = open.m;
    open.item = 0;
    Rect sv = { open.r.top, open.r.left, (int16_t)(open.r.bottom + 2), (int16_t)(open.r.right + 2) };
    Rect gb = { 0, 0, (int16_t)(sv.bottom - sv.top), (int16_t)(sv.right - sv.left) };
    open.save = 0;
    open.layered = mm_hooks.layer && mm_hooks.layer(mmLayerOpen, theme_soft() ? &open.r : &sv);
    if (!open.layered) {
        THz z = GetZone();
        SetZone(SystemZone());                  /* a small program's heap has no room for it */
        open.save = qd_new_gworld(&gb);
        SetZone(z);
    }
    if (open.save)
        CopyBits(mport + gpPortBits, open.save + gpPortBits, &sv, &gb, srcCopy, 0);
    Rect r = open.r;
    fill(r.left, r.top, r.right, r.bottom, C_PLAT);
    color(NIGHT ? 0x8c84ba : menu_line());
    FrameRect(&r);
    if (!theme_flat()) {
        fill(r.left + 1, r.top + 1, r.right - 1, r.top + 2, 0xffffff);
        fill(r.left + 1, r.top + 1, r.left + 2, r.bottom - 1, 0xffffff);
        fill(r.left + 1, r.bottom - 2, r.right - 1, r.bottom - 1, C_PLAT_DK);
        fill(r.right - 2, r.top + 1, r.right - 1, r.bottom - 1, C_PLAT_DK);
    }
    int sh = LOOK == LOOK_SEVEN || LOOK == LOOK_MONO ? 1 : 2;
    uint32_t shade = LOOK == LOOK_MONO ? 0x000000 : 0x555555;
    if (!open.layered || !theme_soft()) {   /* drop shadow (the layer has soft ones) */
        fill(r.left + 2, r.bottom, r.right + sh, r.bottom + sh, shade);
        fill(r.right, r.top + 2, r.right + sh, r.bottom, shade);
    }
    if (mdef_of(m)) {
        Rect in = r;                            /* the definition draws inside the frame */
        InsetRect(&in, 1, 1);
        RGBColor black = { 0, 0, 0 }, white = { 0xffff, 0xffff, 0xffff };
        RGBForeColor(&black);
        RGBBackColor(&white);
        EraseRect(&in);
        PenNormal();
        mdef(m, mDrawMsg, &r, (Point){ 0, 0 }, NULL);
        layer(mmLayerLift);
        return;
    }
    int n = CountMenuItems(m);
    for (int i = 1; i <= n; i++)
        draw_item(m, i, false);
    layer(mmLayerLift);
}

static void close_last(bool unhilite)
{
    if (open.index < 0)
        return;
    layer(mmLayerClose);
    open.layered = false;
    if (open.save) {
        Rect sv = { open.r.top, open.r.left, (int16_t)(open.r.bottom + 2), (int16_t)(open.r.right + 2) };
        Rect gb = { 0, 0, (int16_t)(sv.bottom - sv.top), (int16_t)(sv.right - sv.left) };
        CopyBits(open.save + gpPortBits, mport + gpPortBits, &gb, &sv, srcCopy, 0);
        qd_dispose_gworld(open.save);
        open.save = 0;
    }
    if (unhilite && open.index < POPUP) {
        draw_title(open.index, false);
        hilited = 0;
    }
    open.index = -1;
    open.item = 0;                          /* or the next click in an empty part of the bar chose it again (until 1.3.1) */
}

static void close_to(int n)                 /* the menus beside opened[n] go */
{
    while (deep > n) {
        close_last(false);
        deep--;
    }
}
static void close_menu(bool unhilite)
{
    close_to(0);
    close_last(unhilite);
}

static void set_item(int item)
{
    if (item == open.item)
        return;
    MenuHandle m = open.m;
    layer(mmLayerDown);
    if (open.item)
        draw_item(m, open.item, false);
    open.item = item;
    if (item)
        draw_item(m, item, true);
    layer(mmLayerLift);
}

static int title_at(Point p)
{
    if (p.v < 0 || p.v >= kMenuBarHeight)
        return -1;
    int n = ntitles();
    for (int i = 0; i < n; i++)
        if (p.h >= bar[i].left && p.h < bar[i].left + bar[i].width)
            return i;
    return -1;
}

/* The menu beside the highlighted item, if it has one. */
static bool open_side(void)
{
    MenuHandle s = side_menu(open.m, open.item, true);
    if (!s || deep + 1 >= MAXDEEP || !CountMenuItems(s))
        return false;
    CalcMenuSize(s);
    int w = (int16_t)rd16(mbase(s) + kMenuWidth), h = (int16_t)rd16(mbase(s) + kMenuHeight);
    Rect pr, of = open.r;
    GetPortRect(&pr);
    int x = of.right - 4, y = item_top(open.m, open.item) - 2;
    if (x + w > pr.right - 4)
        x = of.left - w + 4;                    /* no room: at the other side */
    y = MIN(y, pr.bottom - 4 - h);
    y = MAX(y, kMenuBarHeight + 1);
    x = MAX(x, 0);
    deep++;
    open.r = (Rect){ (int16_t)y, (int16_t)x, (int16_t)(y + h), (int16_t)(x + w) };
    open.index = SIDE;
    open.m = s;
    draw_body();
    return true;
}

static int item_at(Point p)
{
    if (open.index < 0 || !PtInRect(p, &open.r))
        return 0;
    MenuHandle m = open.m;
    int n = CountMenuItems(m);
    for (int i = 1; i <= n; i++) {
        int y = item_top(m, i), h = is_separator(m, i) ? SEP_H : ITEM_H;
        if (p.v >= y && p.v < y + h)
            return is_separator(m, i) || !mm_item_enabled(m, (int16_t)i) ? 0 : i;
    }
    return 0;
}

/* The open menu that p is in, the last first; -1: none. */
static int depth_at(Point p)
{
    for (int d = deep; d >= 0; d--)
        if (opened[d].index >= 0 && PtInRect(p, &opened[d].r))
            return d;
    return -1;
}

/* Highlight the item under p: the 68k definition's mChooseMsg, or ours.
 * An item with a menu beside it opens it after a moment, or `now`. On the
 * way across to that menu the pointer may stray over the items between. */
static void choose_at(Point p, bool now)
{
    int d = depth_at(p), item = 0;
    if (d >= 0 && d < deep) {                   /* back in a menu before the last */
        int was = deep;
        deep = d;
        item = item_at(p);
        deep = was;
        if (item == opened[d].item) {           /* the item the next one belongs to */
            deep == d + 1 ? set_item(0) : close_to(d + 1);
            over_since = TickCount();
            over_x = p.h;
            return;
        }
        bool toward = opened[d + 1].r.left > opened[d].r.left ? p.h > over_x : p.h < over_x;
        if (toward)
            over_since = TickCount();
        over_x = p.h;
        if (!now && TickCount() - over_since < 14)
            return;
        close_to(d);
    }
    MenuHandle m = open.m;
    if (mdef_of(m)) {
        item = open.item;
        layer(mmLayerDown);
        mdef(m, mChooseMsg, &open.r, p, &item);
        layer(mmLayerLift);
        open.item = item;
        return;
    }
    item = item_at(p);
    if (item != open.item)
        over_since = TickCount();
    over_x = p.h;
    set_item(item);
    if (item && (now || TickCount() - over_since >= 8))
        open_side();
}

static bool in_menu(Point p)
{
    int d = depth_at(p), was = deep;
    if (d < 0)
        return false;
    if (mdef_of(opened[d].m) || d < deep)
        return true;
    deep = d;
    bool in = item_at(p) != 0;
    deep = was;
    return in;
}

static void pause_ticks(uint32_t t)
{
    uint32_t end = TickCount() + t;
    while (em_hooks.wait && TickCount() < end)
        em_hooks.wait((uint64_t)(end - TickCount()) * 1000000 / 60);
}

/* Next enabled item from `from` in direction d (keyboard navigation). */
static int step_item(int from, int d)
{
    MenuHandle m = open.m;
    int n = CountMenuItems(m);
    for (int k = 1; k <= n; k++) {
        int i = ((from - 1 + d * k) % n + n) % n + 1;
        if (from == 0 && d < 0 && k == 1)
            i = n;
        if (!is_separator(m, i) && mm_item_enabled(m, (int16_t)i))
            return i;
    }
    return 0;
}

/* The next item after `from` whose name begins with c. */
static int item_starting(int from, char c)
{
    MenuHandle m = open.m;
    int n = CountMenuItems(m);
    if (c >= 'A' && c <= 'Z')
        c = (char)(c + 32);
    for (int k = 0; k < n; k++) {
        int i = (from + k) % n + 1;
        Str255 t;
        GetMenuItemText(m, (int16_t)i, t);
        char f = t[0] ? (char)t[1] : 0;
        if (f >= 'A' && f <= 'Z')
            f = (char)(f + 32);
        if (f == c && !is_separator(m, i) && mm_item_enabled(m, (int16_t)i))
            return i;
    }
    return 0;
}

static int selecting;                       /* inside MenuSelect */
bool mm_selecting(void) { return selecting > 0; }
static bool cancelled;
void mm_cancel_select(void) { cancelled = selecting > 0; }

static int32_t menu_select(Point start);

int32_t MenuSelect(Point start)
{
    selecting++;
    cancelled = false;
    int32_t r = menu_select(start);
    selecting--;
    return r;
}

static int32_t menu_select(Point start)
{
    GrafPtr save;
    GetPort(&save);
    SetPort(menu_port());
    layout();
    TextFont(systemFont);
    TextSize(12);
    HiliteMenu(0);
    SetPort(menu_port());
    deep = 0;
    open.index = -1;
    open.item = 0;
    int t = title_at(start);
    if (t >= 0)
        open_menu(t);
    bool sticky = false, keyed = false;
    int32_t result = 0;
    for (;;) {
        if (cancelled) {                        /* the bar is another program's: only the menu goes */
            close_menu(false);
            break;
        }
        Point p = em_mouse();
        if (!keyed) {
            int tt = title_at(p);
            if (tt >= 0 && tt != opened[0].index) { /* sliding along the bar */
                close_menu(true);
                open_menu(tt);
            }
            if (open.index >= 0)
                choose_at(p, false);
        }
        EventRecord e;
        if (!WaitNextEvent(mDownMask | mUpMask | keyDownMask | autoKeyMask, &e, 2, 0))
            continue;
        if (e.what == mouseDown) {
            keyed = false;
            if (!sticky)
                continue;
            int tt = title_at(e.where);
            if (tt >= 0 && tt == opened[0].index)
                break;                          /* the same title again: close */
            if (tt < 0 && !in_menu(e.where))
                break;                          /* outside: cancel */
            sticky = false;                     /* track the press; choose on release */
        } else if (e.what == mouseUp) {
            if (!keyed && open.index >= 0)
                choose_at(e.where, true);
            if (depth_at(e.where) >= 0 && (depth_at(e.where) < deep || side_menu(open.m, open.item, false))) {
                sticky = true;                  /* on an item with a menu beside it: that is open now */
                continue;
            }
            if (open.item) {
                result = (int32_t)menu_id(open.m) << 16 | open.item;
                break;
            }
            if (!sticky && title_at(e.where) >= 0 && open.index >= 0) {
                sticky = true;                  /* a click on a title: stay open */
                continue;
            }
            break;
        } else {                                /* keyboard */
            uint8_t c = e.message & charCodeMask;
            if (c == 0x1b || (c == '.' && (e.modifiers & cmdKey)))
                break;
            if (open.index < 0 || mdef_of(open.m))
                continue;                       /* a 68k definition is driven by the mouse */
            keyed = true;
            sticky = true;
            if (c == 0x1e || c == 0x1f) {
                set_item(step_item(open.item, c == 0x1f ? 1 : -1));
            } else if (c == 0x1d && open_side()) {
                set_item(step_item(0, 1));
            } else if (c == 0x1c && deep) {
                close_to(deep - 1);
            } else if (c == 0x1c || c == 0x1d) {
                int nt = ntitles();
                int ni = (opened[0].index + (c == 0x1d ? 1 : nt - 1)) % nt;
                close_menu(true);
                open_menu(ni);
            } else if ((c == 0x0d || c == 0x03) && open_side()) {
                set_item(step_item(0, 1));
            } else if ((c == 0x0d || c == 0x03) && open.item) {
                result = (int32_t)menu_id(open.m) << 16 | open.item;
                break;
            } else if (c > ' ' && c < 0x7f) {
                int i = item_starting(open.item, (char)c);      /* 0.90: a letter goes to its item */
                if (i)
                    set_item(i);
            }
        }
    }
    if (result) {
        MenuHandle m = open.m;   /* blink the chosen item */
        int item = open.item;
        if (!mdef_of(m)) {
            set_item(0);
            pause_ticks(3);
            set_item(item);
            pause_ticks(3);
        }
        if (cancelled) {
            close_menu(false);
            SetPort(save);
            return result;
        }
        int16_t id = menu_id(m);
        if (id == kApplicationMenuID) {     /* the system's: the application never sees it */
            close_menu(true);
            SetPort(save);
            if (mm_hooks.app_choose)
                mm_hooks.app_choose((int16_t)(result & 0xffff));
            return 0;
        }
        hilited = menu_id(opened[0].m);         /* (the title, also of a menu beside it) */
        close_menu(false);
    } else {
        close_menu(true);
    }
    SetPort(save);
    return result;
}

/* A pop-up menu: opened with item `item` at (top, left), tracked while
 * the button is down; the result as MenuSelect's. */
int32_t PopUpMenuSelect(MenuHandle m, int16_t top, int16_t left, int16_t item)
{
    if (!m || !deref(m))
        return 0;
    GrafPtr save;
    GetPort(&save);
    SetPort(menu_port());
    TextFont(systemFont);
    TextSize(12);
    selecting++;
    cancelled = false;
    CalcMenuSize(m);
    int w = (int16_t)rd16(mbase(m) + kMenuWidth), h = (int16_t)rd16(mbase(m) + kMenuHeight);
    Rect pr;
    GetPortRect(&pr);
    deep = 0;
    open.m = m;
    open.index = POPUP;
    open.r = (Rect){ 0, 0, (int16_t)h, (int16_t)w };
    int y = top - item_top(m, item >= 1 && item <= CountMenuItems(m) ? item : 1);  /* `item` at top */
    if (y + h > pr.bottom - 4)
        y = pr.bottom - 4 - h;
    if (y < kMenuBarHeight)
        y = kMenuBarHeight;
    int x = MIN(left, pr.right - w - 4);
    if (x < 0)
        x = 0;
    open.r = (Rect){ (int16_t)y, (int16_t)x, (int16_t)(y + h), (int16_t)(x + w) };
    draw_body();
    /* Like the menu bar's, a pop-up stays open after a quick click that
     * doesn't leave the item under the pointer; the next click chooses. */
    choose_at(em_mouse(), false);
    int first = open.item;
    uint32_t t0 = TickCount();
    bool sticky = false, keyed = false;
    int32_t result = 0;
    Point still = em_mouse();
    if (!Button() && item >= 1 && item <= CountMenuItems(m) && !open.item && !mdef_of(m)) {
        set_item(item);                 /* opened from the keyboard: `item` is ready for Return */
        keyed = sticky = true;
    }
    for (;;) {
        if (cancelled)
            break;
        Point now = em_mouse();
        if (keyed && (ABS(now.h - still.h) > 2 || ABS(now.v - still.v) > 2))
            keyed = false;              /* the mouse takes over */
        if (!keyed)
            choose_at(em_mouse(), false);
        EventRecord e;
        if (!WaitNextEvent(mDownMask | mUpMask | keyDownMask | autoKeyMask, &e, 2, 0))
            continue;
        if (e.what == mouseDown) {
            keyed = false;
            if (!sticky)
                continue;
            if (depth_at(e.where) < 0)
                break;                          /* outside: cancel */
            sticky = false;                     /* track the press; choose on release */
            first = -1;
            continue;
        }
        if (e.what == mouseUp) {
            if (sticky)
                continue;               /* of a click that was before the menu */
            if (!keyed)
                choose_at(e.where, true);
            if (depth_at(e.where) >= 0 && (depth_at(e.where) < deep || side_menu(open.m, open.item, false))) {
                sticky = true;
                continue;
            }
            if (first >= 0 && !deep && open.item == first && TickCount() - t0 < GetDblTime()) {
                sticky = true;
                continue;
            }
            if (open.item)
                result = (int32_t)menu_id(open.m) << 16 | open.item;
            break;
        }
        uint8_t c = e.message & charCodeMask;   /* keyboard */
        if (c == 0x1b || (c == '.' && (e.modifiers & cmdKey)))
            break;
        if (mdef_of(m))
            continue;                           /* a 68k definition is driven by the mouse */
        keyed = true;
        sticky = true;
        still = em_mouse();
        if (c == 0x1e || c == 0x1f)
            set_item(step_item(open.item, c == 0x1f ? 1 : -1));
        else if ((c == 0x0d || c == 0x03 || c == 0x1d) && open_side())
            set_item(step_item(0, 1));
        else if (c == 0x1c && deep)
            close_to(deep - 1);
        else if ((c == 0x0d || c == 0x03) && open.item) {
            result = (int32_t)menu_id(open.m) << 16 | open.item;
            break;
        }
    }
    if (result && !mdef_of(open.m)) {
        int it = open.item;
        set_item(0);
        pause_ticks(3);
        set_item(it);
        pause_ticks(3);
    }
    close_menu(false);
    selecting--;
    SetPort(save);
    return result;
}

/* InsertResMenu: the names of a type's resources, after item `after` */
void InsertResMenu(MenuHandle m, ResType type, int16_t after)
{
    int n0 = CountMenuItems(m);
    if (after < 0)
        after = 0;
    if (after >= n0) {
        AppendResMenu(m, type);
        return;
    }
    /* add them at the end, then move the tail (items after `after`) behind them */
    AppendResMenu(m, type);
    int added = CountMenuItems(m) - n0;
    for (int k = 0; k < n0 - after; k++) {
        uint8_t t[256];
        int16_t mark, cmd, style;
        int src = after + 1;                /* the first old item still before the new ones */
        bool en = mm_item_enabled(m, (int16_t)src);
        GetMenuItemText(m, (int16_t)src, t);
        GetItemMark(m, (int16_t)src, &mark);
        GetItemCmd(m, (int16_t)src, &cmd);
        GetItemStyle(m, (int16_t)src, &style);
        DeleteMenuItem(m, (int16_t)src);
        int pos = CountMenuItems(m);
        AppendMenu(m, (const uint8_t *)"\x01" "x");
        SetMenuItemText(m, (int16_t)(pos + 1), t);
        SetItemMark(m, (int16_t)(pos + 1), mark);
        SetItemCmd(m, (int16_t)(pos + 1), cmd);
        SetItemStyle(m, (int16_t)(pos + 1), style);
        if (!en)
            DisableItem(m, (int16_t)(pos + 1));
    }
    (void)added;
}

int32_t MenuKey(int16_t ch)
{
    uint8_t c = (uint8_t)ch;
    if (c >= 'a' && c <= 'z')
        c = (uint8_t)(c - 32);
    for (int i = nbar + nhier - 1; i >= 0; i--) {       /* the menus beside items too */
        MenuHandle m = i < nbar ? bar[i].h : hier[i - nbar];
        if (!mm_item_enabled(m, 0))
            continue;
        int n = CountMenuItems(m);
        for (int k = 1; k <= n; k++) {
            int16_t cmd;
            GetItemCmd(m, (int16_t)k, &cmd);
            uint8_t u = (uint8_t)(cmd >= 'a' && cmd <= 'z' ? cmd - 32 : cmd);
            if (cmd > 0x20 && u == c && mm_item_enabled(m, (int16_t)k)) {
                HiliteMenu(i < nbar ? menu_id(m) : 0);
                return (int32_t)menu_id(m) << 16 | k;
            }
        }
    }
    return 0;
}
