/* Host unit test for src/toolbox/menus.c:
 *
 *   test_menus ROM.rsrc System.rsrc
 *
 * Menus from the shell's 'MENU'/'MBAR' resources and from AppendMenu,
 * item attributes, MenuKey, and MenuSelect driven by scripted mouse and
 * keyboard input (press-drag-release, sticky clicks, cancel, keys). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "toolbox/menus.h"
#include "toolbox/eventmgr.h"
#include "toolbox/qdint.h"
#include "toolbox/fonts.h"

void *kmalloc(size_t n) { return malloc(n); }
void kfree(void *p) { free(p); }

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static uint64_t clock_us;
static uint64_t fake_now(void) { return clock_us; }

/* scripted input */
static int fread_at(void *ctx, uint32_t off, void *buf, uint32_t n)
{
    FILE *f = ctx;
    return fseek(f, off, SEEK_SET) || fread(buf, 1, n, f) != n ? -1 : 0;
}
static void open_file(const char *path)
{
    FILE *fp = fopen(path, "rb");
    if (!fp) { perror(path); exit(1); }
    fseek(fp, 0, SEEK_END);
    static struct res_io io[2];
    static int n;
    io[n] = (struct res_io){ fread_at, NULL, fp, (uint32_t)ftell(fp), NULL };
    CHECK(OpenResFileWith(&io[n++], path) > 0, "open %s", path);
}

#define SW 640
#define SH 480
static Ptr screen;
static uint32_t snap[SW * SH];
static void take(uint32_t *buf) { memcpy(buf, G(screen), sizeof snap); }
static bool same_as(const uint32_t *buf) { return !memcmp(buf, G(screen), sizeof snap); }

enum { MOVE, DOWN, UP, KEY, SWITCH, PAINT, WAIT };
struct step { int what, a, b; };
static struct step script[32];
static int nscript, pos;
static void run(const struct step *s, int n) { memcpy(script, s, sizeof *s * (size_t)n); nscript = n; pos = 0; }
static void fake_wait(uint64_t timeout)
{
    /* one scripted input per wait that sleeps; time passes as asked */
    clock_us += timeout ? timeout : 0;
    if (!timeout || pos >= nscript)
        return;
    struct step *s = &script[pos++];
    if (s->what == WAIT && s->a-- > 0) {                /* so many turns of nothing */
        pos--;
        return;
    }
    switch (s->what) {
    case MOVE: em_input_mouse_to(s->a, s->b); break;
    case DOWN: em_input_mouse_to(s->a, s->b); em_input_button(true, 0); break;
    case UP:   em_input_mouse_to(s->a, s->b); em_input_button(false, 0); break;
    case KEY:  em_input_key((uint8_t)s->a, 0, true, false); break;
    case SWITCH: mm_cancel_select(); break;             /* another program comes to the front */
    case PAINT:                                         /* one draws, under the open menu */
        for (int i = 0; i < SW * SH; i++)
            if (i / SW > 24)
                ((uint32_t *)G(screen))[i] = __builtin_bswap32(0x123456);
        break;
    }
}

static uint32_t px(int x, int y)
{
    uint32_t a = screen + (uint32_t)(y * SW + x) * 4;
    return (uint32_t)rd8(a + 1) << 16 | (uint32_t)rd8(a + 2) << 8 | rd8(a + 3);
}

/* the Application menu's hooks, as the Process Manager's */
static int built, chosen;
static void fake_app_title(uint8_t *t) { memcpy(t, "\x06" "Finder", 7); }
/* A layer for menus (menulayer.c does this with gfx.c): while a menu is
 * lifted off, the screen is the programs' */
static int lifted, down, opened, closed_;
static uint32_t held[SW * SH];
static bool fake_layer(enum mm_layer what, const Rect *r)
{
    if (what == mmLayerOpen) {
        CHECK(r && r->right > r->left, "a menu's layer has a place");
        opened++, down = 1, lifted = 0;
        take(held);
    } else if (what == mmLayerDown) {
        CHECK(lifted && !down, "laid down once lifted");
        down = 1, lifted = 0;
        take(held);
    } else if (what == mmLayerLift) {
        CHECK(down, "lifted when down");
        down = 0, lifted = 1;
        memcpy(G(screen), held, sizeof held);
    } else {
        CHECK(lifted, "closed when lifted");
        closed_++;
    }
    return true;
}

static void fake_app_build(MenuHandle m)
{
    while (CountMenuItems(m))
        DeleteMenuItem(m, 1);
    AppendMenu(m, (const uint8_t *)"\x2d" "Hide Finder;Hide Others;Show All;-;Finder;Sketch");
    built++;
}
static void fake_app_choose(int16_t item) { chosen = item; }

static int title_x(Handle list, int16_t id)
{
    int n = rd16(deref(list));
    for (int i = 0; i < n; i++)
        if ((int16_t)rd16(deref(rd32(deref(list) + 2 + 6 * (uint32_t)i))) == id)
            return (int16_t)rd16(deref(list) + 6 + 6 * (uint32_t)i) + 12;
    return -1;
}

static int16_t ival(MenuHandle m, int item, void (*get)(MenuHandle, int16_t, int16_t *))
{
    int16_t v;
    get(m, (int16_t)item, &v);
    return v;
}

static void pstr(uint8_t *d, const char *s) { c2pstr_copy(d, s); }

int main(int argc, char **argv)
{
    if (argc < 3) { printf("usage: test_menus ROM.rsrc System.rsrc\n"); return 2; }
    uint32_t size = 16u << 20;
    guest_init(calloc(1, size), size);
    InitZone(0x1000, size, 128);
    open_file(argv[1]);
    open_file(argv[2]);
    screen = NewPtrClear(SW * SH * 4);
    qd_init_screen(screen, SW, SH, SW * 4);
    InitGraf(NewPtrClear(256) + 200);
    em_hooks = (struct em_hooks){ .wait = fake_wait, .now_us = fake_now };
    Rect b = { 0, 0, SH, SW };
    em_init(&b, (Point){ 200, 300 });
    GrafPtr app = NewPortNative(true);
    Rect pr;
    GetPortRect(&pr);
    EraseRect(&pr);

    InitMenus();
    Handle mb = GetNewMBar(128);
    CHECK(mb && rd16(deref(mb)) == 7, "MBAR 128 has 7 menus");
    SetMenuBar(mb);
    DrawMenuBar();
    CHECK(px(5, 5) == 0xdddddd && px(5, 19) == 0 && px(5, 25) == 0xffffff, "menu bar drawn");
    Handle list = GetMenuBar();

    MenuHandle file = GetMenuHandle(129), edit = GetMenuHandle(130), special = GetMenuHandle(132);
    uint8_t t[256];
    CHECK(file && CountMenuItems(file) == 15, "File has 15 items");
    GetMenuItemText(file, 1, t);
    CHECK(t[0] == 10 && !memcmp(t + 1, "New Folder", 10) && ival(file, 1, GetItemCmd) == 'N', "New Folder /N");
    CHECK(!mm_item_enabled(file, 4) && mm_item_enabled(file, 3), "dividers are disabled");
    CHECK(!mm_item_enabled(edit, 1) && mm_item_enabled(edit, 0), "Undo disabled, Edit enabled");
    GetMenuItemText(GetMenuHandle(128), 1, t);
    CHECK(t[0] == 20 && t[20] == 0xc9, "About This Computer\xc9 in Mac Roman");
    int w = (int16_t)rd16(deref(special) + kMenuWidth), h = (int16_t)rd16(deref(special) + kMenuHeight);
    CHECK(w > 100 && h == 4 + 11 * 18 + 2 * 8, "CalcMenuSize %dx%d", w, h);

    /* AppendMenu metacharacters, insert and delete */
    uint8_t d[256];
    MenuHandle m = NewMenu(200, (pstr(d, "Test"), d));
    pstr(d, "Alpha/A;(Beta;Gamma!\x12<B;-;Delta^1");
    AppendMenu(m, d);
    CHECK(CountMenuItems(m) == 5, "5 items: %d", CountMenuItems(m));
    GetMenuItemText(m, 3, t);
    CHECK(t[0] == 5 && !memcmp(t + 1, "Gamma", 5) && ival(m, 3, GetItemMark) == checkMark &&
          ival(m, 3, GetItemStyle) == bold, "Gamma: checked, bold");
    CHECK(ival(m, 1, GetItemCmd) == 'A' && !mm_item_enabled(m, 2) && mm_item_enabled(m, 3), "Alpha /A, Beta disabled");
    pstr(d, "Inserted");
    InsertMenuItem(m, d, 1);
    GetMenuItemText(m, 2, t);
    CHECK(t[0] == 8 && !mm_item_enabled(m, 3) && mm_item_enabled(m, 2) && ival(m, 4, GetItemMark) == checkMark,
          "insert after 1 shifts text, flags and attributes");
    DeleteMenuItem(m, 1);
    GetMenuItemText(m, 1, t);
    CHECK(t[0] == 8 && !mm_item_enabled(m, 2) && CountMenuItems(m) == 5, "delete shifts back");
    pstr(d, "Omega, much longer");
    SetMenuItemText(m, 2, d);
    GetMenuItemText(m, 2, t);
    CHECK(t[0] == 18 && ival(m, 3, GetItemMark) == checkMark, "SetMenuItemText");
    CheckItem(m, 3, false);
    CHECK(ival(m, 3, GetItemMark) == 0, "CheckItem off");
    DisableItem(m, 0);
    CHECK(!mm_item_enabled(m, 1), "whole menu disabled");
    EnableItem(m, 0);

    /* AppendResMenu: names of 'WIND' resources, sorted */
    MenuHandle wm = NewMenu(201, (pstr(d, "Windows"), d));
    AppendResMenu(wm, FOUR_CC('W', 'I', 'N', 'D'));
    CHECK(CountMenuItems(wm) == 25, "25 WIND names: %d", CountMenuItems(wm));
    GetMenuItemText(wm, 1, t);
    uint8_t t2[256];
    GetMenuItemText(wm, 24, t2);
    CHECK(t[0] == 19 && !memcmp(t + 1, "About This Computer", 19) && t2[0] == 4 && !memcmp(t2 + 1, "Text", 4), "sorted");
    DisposeMenu(wm);

    /* MenuKey */
    CHECK(MenuKey('w') == (129 << 16 | 15), "Cmd-W is Close Window");
    CHECK(MenuKey('y') == (129 << 16 | 13), "Cmd-Y is Put Away");
    HiliteMenu(0);
    CHECK(MenuKey('d') == (129 << 16 | 6), "Cmd-D is Duplicate");
    CHECK(px(title_x(list, 129), 5) == 0x3355cc, "MenuKey highlights the title");
    HiliteMenu(0);
    CHECK(px(title_x(list, 129), 5) == 0xdddddd, "HiliteMenu(0)");
    CHECK(MenuKey('z') == 0, "disabled Undo has no key");

    /* MenuSelect: press, drag, release */
    take(snap);
    int fx = title_x(list, 129);
    clock_us = 1000000;
    em_input_mouse_to(fx, 8);
    em_input_button(true, 0);
    EventRecord e;
    GetNextEvent(everyEvent, &e);
    run((struct step[]){ { MOVE, fx + 20, 30 }, { MOVE, fx + 20, 45 }, { UP, fx + 20, 48 } }, 3);
    CHECK(MenuSelect(e.where) == (129 << 16 | 2), "press-drag-release chooses Open Volume");
    CHECK(px(fx, 5) == 0x3355cc, "title stays highlighted after a choice");
    HiliteMenu(0);
    CHECK(same_as(snap), "screen restored after the menu closes");

    /* a click in an empty part of the bar chooses nothing: not the last item again (until 1.3.1) */
    em_input_mouse_to(500, 8);
    em_input_button(true, 0);
    GetNextEvent(everyEvent, &e);
    run((struct step[]){ { UP, 500, 8 } }, 1);
    CHECK(MenuSelect(e.where) == 0 && same_as(snap), "an empty part of the bar");

    /* in a layer: what a program draws under the menu stays */
    mm_hooks.layer = fake_layer;
    em_input_mouse_to(fx, 8);
    em_input_button(true, 0);
    GetNextEvent(everyEvent, &e);
    run((struct step[]){ { MOVE, fx + 20, 30 }, { PAINT, 0, 0 }, { MOVE, fx + 20, 45 }, { UP, fx + 20, 48 } }, 4);
    CHECK(MenuSelect(e.where) == (129 << 16 | 2), "chosen from a layer");
    CHECK(opened == 1 && closed_ == 1, "opened %d, closed %d", opened, closed_);
    CHECK(px(fx + 20, 45) == 0x123456 && px(5, 300) == 0x123456, "what was drawn meanwhile is not undone");
    HiliteMenu(0);
    /* another program comes to the front while a menu is down: it closes, and nothing is chosen */
    em_input_mouse_to(fx, 8);
    em_input_button(true, 0);
    GetNextEvent(everyEvent, &e);
    run((struct step[]){ { MOVE, fx + 20, 30 }, { SWITCH, 0, 0 }, { UP, fx + 20, 30 } }, 3);
    CHECK(MenuSelect(e.where) == 0 && opened == 2 && closed_ == 2, "a menu left behind chooses nothing");
    em_input_button(false, 0);
    FlushEvents(everyEvent, 0);
    HiliteMenu(0);
    mm_hooks.layer = NULL;
    memcpy(G(screen), snap, sizeof snap);

    /* sticky: click the title, then click an item */
    em_input_mouse_to(fx, 8);
    em_input_button(true, 0);
    em_input_button(false, 0);
    GetNextEvent(everyEvent, &e);
    run((struct step[]){ { MOVE, fx + 30, 25 }, { DOWN, fx + 30, 25 }, { UP, fx + 30, 26 } }, 3);
    CHECK(MenuSelect(e.where) == (129 << 16 | 1), "sticky click chooses New Folder");
    HiliteMenu(0);

    /* slide to another title while sticky, then cancel by clicking outside */
    int sx = title_x(list, 132);
    em_input_mouse_to(fx, 8);
    em_input_button(true, 0);
    em_input_button(false, 0);
    GetNextEvent(everyEvent, &e);
    run((struct step[]){ { MOVE, sx, 8 }, { MOVE, 600, 400 }, { DOWN, 600, 400 }, { UP, 600, 400 } }, 4);
    CHECK(MenuSelect(e.where) == 0, "click outside cancels");
    CHECK(same_as(snap), "nothing left on the screen after cancel");
    FlushEvents(everyEvent, 0);

    /* releasing over a disabled item chooses nothing */
    int ex = title_x(list, 130);
    em_input_mouse_to(ex, 8);
    em_input_button(true, 0);
    GetNextEvent(everyEvent, &e);
    run((struct step[]){ { UP, ex + 20, 28 } }, 1);
    CHECK(MenuSelect(e.where) == 0 && same_as(snap), "disabled Undo is not chosen");

    /* keyboard: down skips disabled items, Return chooses (the desktop
     * disables Empty Bin while the Bin is empty) */
    DisableItem(special, 1);
    em_input_mouse_to(sx, 8);
    em_input_button(true, 0);
    em_input_button(false, 0);
    GetNextEvent(everyEvent, &e);
    run((struct step[]){ { KEY, 0x1f, 0 }, { KEY, 0x1f, 0 }, { KEY, 0x1f, 0 }, { KEY, 0x0d, 0 } }, 4);
    CHECK(MenuSelect(e.where) == (132 << 16 | 5), "keyboard: Empty Bin is disabled, third enabled is Give Edwin a Fish");
    HiliteMenu(0);
    /* a letter goes to the item it begins (0.90); again, to the next; one
     * that begins only a disabled item goes nowhere */
    em_input_mouse_to(sx, 8);
    em_input_button(true, 0);
    em_input_button(false, 0);
    GetNextEvent(everyEvent, &e);
    run((struct step[]){ { KEY, 'g', 0 }, { KEY, 's', 0 }, { KEY, 'S', 0 }, { KEY, 's', 0 }, { KEY, 'z', 0 }, { KEY, 0x0d, 0 } }, 6);
    CHECK(MenuSelect(e.where) == (132 << 16 | 13), "keyboard: g, s, s, s is Shut Down");
    HiliteMenu(0);
    em_input_mouse_to(sx, 8);
    em_input_button(true, 0);
    em_input_button(false, 0);
    GetNextEvent(everyEvent, &e);
    run((struct step[]){ { KEY, 0x1b, 0 } }, 1);
    CHECK(MenuSelect(e.where) == 0 && same_as(snap), "Escape cancels");

    /* menus beside items (1.9): Alpha, More > (One, Two, Deep > (Down)), Omega */
    HiliteMenu(0);
    FlushEvents(everyEvent, 0);
    MenuHandle top = NewMenu(210, (pstr(d, "Side"), d)), one = NewMenu(211, d), two = NewMenu(212, d);
    pstr(d, "Alpha;More;Omega"); AppendMenu(top, d);
    pstr(d, "One/1;Two;Deep"); AppendMenu(one, d);
    pstr(d, "Down"); AppendMenu(two, d);
    SetItemCmd(top, 2, hMenuCmd); SetItemMark(top, 2, 211);
    SetItemCmd(one, 3, hMenuCmd); SetItemMark(one, 3, 212);
    InsertMenu(top, 0); InsertMenu(one, hierMenu); InsertMenu(two, hierMenu);
    CalcMenuSize(top); CalcMenuSize(one);
    DrawMenuBar();
    Handle l3 = GetMenuBar();
    int px0 = title_x(l3, 210), left0 = 0;
    take(snap);
    { uint32_t en = deref(l3) + 2 + 6 * 7u; CHECK(rd32(en) == top, "it is the eighth"); left0 = (int16_t)rd16(en + 4); }
    int xs = left0 + (int16_t)rd16(deref(top) + kMenuWidth), xd = xs + (int16_t)rd16(deref(one) + kMenuWidth), y2 = kMenuBarHeight + 1 + 18 + 9;
    #define TITLE_CLICK(x) do { em_input_mouse_to(x, 8); em_input_button(true, 0); em_input_button(false, 0); GetNextEvent(everyEvent, &e); } while (0)
    TITLE_CLICK(px0);
    run((struct step[]){ { MOVE, left0 + 20, y2 }, { WAIT, 30, 0 }, { MOVE, xs + 20, y2 + 18 }, { WAIT, 5, 0 }, { DOWN, xs + 20, y2 + 18 }, { UP, xs + 20, y2 + 18 } }, 6);
    CHECK(MenuSelect(e.where) == (211 << 16 | 2), "over the item, across, and Two is chosen");
    CHECK(px(px0, 5) == 0x3355cc, "the title of the menu it hangs from is lit");
    HiliteMenu(0);
    CHECK(same_as(snap), "both menus are gone");
    /* on the way the pointer strays over Omega: the menu stays open */
    TITLE_CLICK(px0);
    run((struct step[]){ { MOVE, left0 + 20, y2 }, { WAIT, 30, 0 }, { MOVE, left0 + 30, y2 + 16 }, { WAIT, 4, 0 }, { MOVE, left0 + 45, y2 + 18 }, { WAIT, 4, 0 },
                          { MOVE, xs + 20, y2 + 18 }, { WAIT, 5, 0 }, { DOWN, xs + 20, y2 + 18 }, { UP, xs + 20, y2 + 18 } }, 10);
    CHECK(MenuSelect(e.where) == (211 << 16 | 2), "straying a moment doesn't close it");
    HiliteMenu(0);
    /* but staying there does */
    TITLE_CLICK(px0);
    run((struct step[]){ { MOVE, left0 + 20, y2 }, { WAIT, 30, 0 }, { MOVE, left0 + 20, y2 + 18 }, { WAIT, 30, 0 }, { DOWN, left0 + 20, y2 + 18 }, { UP, left0 + 20, y2 + 18 } }, 6);
    CHECK(MenuSelect(e.where) == (210 << 16 | 3), "back in the first: Omega");
    HiliteMenu(0);
    CHECK(same_as(snap), "nothing left behind");
    /* pressed all the way, three deep */
    em_input_mouse_to(px0, 8);
    em_input_button(true, 0);
    GetNextEvent(everyEvent, &e);
    run((struct step[]){ { MOVE, left0 + 20, y2 }, { WAIT, 30, 0 }, { MOVE, xs + 20, y2 + 36 }, { WAIT, 30, 0 }, { MOVE, xd + 10, y2 + 36 }, { WAIT, 5, 0 }, { UP, xd + 10, y2 + 36 } }, 7);
    CHECK(MenuSelect(e.where) == (212 << 16 | 1), "three deep: Down");
    HiliteMenu(0);
    CHECK(same_as(snap), "all three are gone");
    /* a click on an item with a menu chooses nothing; a click outside closes them all */
    TITLE_CLICK(px0);
    run((struct step[]){ { MOVE, left0 + 20, y2 }, { DOWN, left0 + 20, y2 }, { UP, left0 + 20, y2 }, { WAIT, 10, 0 }, { MOVE, 600, 400 }, { DOWN, 600, 400 }, { UP, 600, 400 } }, 7);
    CHECK(MenuSelect(e.where) == 0 && same_as(snap), "click outside closes both");
    FlushEvents(everyEvent, 0);
    /* keyboard: right goes in, left comes out, Return on the item goes in too */
    TITLE_CLICK(px0);
    run((struct step[]){ { KEY, 'm', 0 }, { KEY, 0x1d, 0 }, { KEY, 0x1c, 0 }, { KEY, 0x0d, 0 }, { KEY, 0x1f, 0 }, { KEY, 0x0d, 0 } }, 6);
    CHECK(MenuSelect(e.where) == (211 << 16 | 2), "keyboard: in, out, in, down, Two");
    HiliteMenu(0);
    CHECK(MenuKey('1') == (211 << 16 | 1), "its keys work with it closed");
    /* as a pop-up menu's */
    em_input_mouse_to(left0 + 20, 200);
    em_input_button(true, 0);
    FlushEvents(everyEvent, 0);
    run((struct step[]){ { MOVE, left0 + 20, 220 }, { WAIT, 30, 0 }, { MOVE, xs + 10, 220 }, { WAIT, 5, 0 }, { UP, xs + 10, 220 } }, 5);
    CHECK(PopUpMenuSelect(top, 192, (int16_t)left0, 1) == (211 << 16 | 1) && same_as(snap), "beside a pop-up menu's item");
    DeleteMenu(210); DeleteMenu(211); DeleteMenu(212);
    CHECK(CountMenuItems(top) == 3 && !GetMenuHandle(211), "gone from the list");
    DisposeMenu(top); DisposeMenu(one); DisposeMenu(two);
    DrawMenuBar();

    /* The Application menu: the system's, at the right end of every bar */
    HiliteMenu(0);
    mm_hooks.right_margin = 40;
    mm_hooks.app_title = fake_app_title;
    mm_hooks.app_build = fake_app_build;
    mm_hooks.app_choose = fake_app_choose;
    DrawMenuBar();
    CHECK(GetMenuHandle(kApplicationMenuID) != 0, "the Application menu is in the bar");
    Handle l2 = GetMenuBar();
    CHECK(rd16(deref(l2)) == rd16(deref(list)), "GetMenuBar leaves it out: it is not the application's");
    int ax = SW - 40 - 12;                  /* in its title, at the right */
    em_input_mouse_to(ax, 8);
    em_input_button(true, 0);
    em_input_button(false, 0);
    GetNextEvent(everyEvent, &e);
    run((struct step[]){ { MOVE, SW - 40, 90 }, { DOWN, SW - 40, 90 }, { UP, SW - 40, 90 } }, 3);
    CHECK(MenuSelect(e.where) == 0, "a choice in the Application menu is not the application's");
    CHECK(built == 1 && chosen == 5, "it was built when opened (%d) and item 5 went to the hook (%d)", built, chosen);
    CHECK(GetMenuHandle(130) && same_as(snap) == false, "the bar shows it");
    DeleteMenu(kApplicationMenuID);
    CHECK(GetMenuHandle(kApplicationMenuID) != 0 && GetMenuHandle(132) != 0, "DeleteMenu can't take it away");
    ClearMenuBar();
    CHECK(GetMenuHandle(kApplicationMenuID) != 0, "it stays when the bar is cleared");
    SetMenuBar(l2);
    /* keyboard: left from the first menu wraps round to it */
    em_input_mouse_to(title_x(list, 128), 8);
    em_input_button(true, 0);
    em_input_button(false, 0);
    GetNextEvent(everyEvent, &e);
    chosen = 0;
    run((struct step[]){ { KEY, 0x1c, 0 }, { KEY, 0x1f, 0 }, { KEY, 0x0d, 0 } }, 3);
    CHECK(MenuSelect(e.where) == 0 && chosen == 1, "arrow keys reach it: Hide chosen (%d)", chosen);
    mm_hooks.app_build = NULL;
    DrawMenuBar();

    CHECK(qd_port() == app, "the current port is kept");
    if (fails) { printf("menus: %d check(s) FAILED\n", fails); return 1; }
    printf("menus: all checks passed\n");
    return 0;
}
