/* Host unit test for src/toolbox/controls.c:
 *
 *   test_controls ROM.rsrc System.rsrc
 *
 * Record layout, values and clamping, hit testing, tracking with scripted
 * mouse input (buttons, scroll bar arrows, pages and thumb, action
 * procedures), drawing checked at chosen pixels, clipping to the owner
 * window's visible region, and the 'CNTL' resource. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "toolbox/controls.h"
#include "toolbox/qdint.h"
#include "toolbox/fonts.h"
#include "toolbox/menus.h"

void *kmalloc(size_t n) { return malloc(n); }
void kfree(void *p) { free(p); }

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static uint64_t clock_us;
static uint64_t fake_now(void) { return clock_us; }

/* Scripted mouse: each wait applies the next step; past the end, the
 * button is released. */
enum { MOVE, DOWN, UP };
struct step { int what, a, b; };
static struct step script[256];
static int nscript, pos;
static void run(const struct step *s, int n) { memcpy(script, s, sizeof *s * (size_t)n); nscript = n; pos = 0; }
static void fake_wait(uint64_t timeout)
{
    clock_us += timeout;
    if (!timeout)
        return;
    if (pos >= nscript) {
        em_input_button(false, 0);
        return;
    }
    struct step *s = &script[pos++];
    em_input_mouse_to(s->a, s->b);
    if (s->what == DOWN) em_input_button(true, 0);
    if (s->what == UP) em_input_button(false, 0);
}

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
static uint32_t px(int x, int y)
{
    uint32_t a = screen + (uint32_t)(y * SW + x) * 4;
    return (uint32_t)rd8(a + 1) << 16 | (uint32_t)rd8(a + 2) << 8 | rd8(a + 3);
}

/* A button is shaded (1.3): its face is one of the greys between the light one and the plain one. */
static bool face(uint32_t c) { return (c & 255) >= 0xdd && (c & 255) <= 0xee && (c & 255) == (c >> 8 & 255) && (c & 255) == c >> 16; }

static WindowPtr win;
static Rect content;
/* global screen pixel at a point local to `win` */
static uint32_t lpx(int h, int v) { return px(content.left + h, content.top + v); }

/* Press at a local point: the mouse-down has happened, as when an
 * application calls TrackControl. */
static Point press(int h, int v)
{
    em_input_mouse_to(content.left + h, content.top + v);
    em_input_button(true, 0);
    EventRecord e;
    GetNextEvent(mDownMask, &e);
    return (Point){ (int16_t)v, (int16_t)h };
}

static int action_calls, action_part;
static ControlHandle action_ctl;
static void action(ControlHandle c, int16_t part)
{
    action_calls++;
    action_part = part;
    action_ctl = c;
    SetControlValue(c, (int16_t)(GetControlValue(c) + (part == inUpButton ? -1 : part == inDownButton ? 1 : 0)));
}

static int count_color(int h0, int h1, int v, uint32_t c)
{
    int n = 0;
    for (int h = h0; h < h1; h++)
        n += lpx(h, v) == c;
    return n;
}

static void settle(void)
{
    EventRecord e;
    for (int guard = 0; guard < 50 && GetNextEvent(everyEvent, &e); guard++)
        if (e.what == updateEvt) {
            WindowPtr w = e.message;
            GrafPtr save;
            GetPort(&save);
            SetPort(w);
            BeginUpdate(w);
            Rect pr;
            GetPortRect(&pr);
            EraseRect(&pr);
            DrawControls(w);
            EndUpdate(w);
            SetPort(save);
        }
}

int main(int argc, char **argv)
{
    if (argc < 3) { printf("usage: test_controls ROM.rsrc System.rsrc\n"); return 2; }
    uint32_t size = 24u << 20;
    guest_init(calloc(1, size), size);
    InitZone(0x1000, size, 256);
    open_file(argv[1]);
    open_file(argv[2]);
    screen = NewPtrClear(SW * SH * 4);
    qd_init_screen(screen, SW, SH, SW * 4);
    InitGraf(NewPtrClear(256) + 200);
    em_hooks = (struct em_hooks){ .wait = fake_wait, .now_us = fake_now };
    Rect sb = { 0, 0, SH, SW };
    em_init(&sb, (Point){ 200, 300 });
    InitWindows();
    InitMenus();

    Rect wb = { 60, 40, 420, 600 };
    win = NewCWindow(0, &wb, (const uint8_t *)"\x08" "Controls", true, documentProc, kFirstWindowOfClass, true, 0);
    wm_content_rect(win, &content);
    settle();
    SetPort(win);

    /* ---- creation and the record ---- */
    Rect br = { 20, 20, 40, 100 };
    ControlHandle ok = NewControl(win, &br, (const uint8_t *)"\x02OK", true, 0, 0, 1, pushButProc, 77);
    uint32_t b = deref(ok);
    Rect rr;
    rd_rect(b + contrlRect, &rr);
    CHECK(rd32(win + wControlList) == ok && rd32(b + contrlOwner) == win && EqualRect(&rr, &br) &&
          rd8(b + contrlVis) == 255 && rd32(b + contrlRfCon) == 77 && rd8(b + contrlTitle) == 2 &&
          !memcmp(G(b + contrlTitle + 1), "OK", 2) && rd32(b + contrlDefProc) == pushButProc,
          "ControlRecord fields");
    CHECK(face(lpx(35, 24)) && lpx(20, 30) == 0x000000, "button drawn: face %06x, frame %06x", lpx(35, 24), lpx(20, 30));

    Rect cr = { 60, 20, 78, 140 }, rr2 = { 90, 20, 108, 140 }, rr3 = { 110, 20, 128, 140 };
    ControlHandle chk = NewControl(win, &cr, (const uint8_t *)"\x05" "Check", true, 0, 0, 1, checkBoxProc, 0);
    ControlHandle r1 = NewControl(win, &rr2, (const uint8_t *)"\x03One", true, 1, 0, 1, radioButProc, 0);
    ControlHandle r2 = NewControl(win, &rr3, (const uint8_t *)"\x03Two", true, 0, 0, 1, radioButProc, 0);
    CHECK(rd32(win + wControlList) == r2 && rd32(deref(r2) + contrlNextControl) == r1, "newest first in the list");

    /* check box: the interior gains ink when checked */
    int box_t = 60 + (18 - 12) / 2;
    int ink_off = 0, ink_on = 0;
    for (int y = box_t + 2; y < box_t + 10; y++)
        ink_off += count_color(22, 30, y, 0x000000);
    SetControlValue(chk, 1);
    for (int y = box_t + 2; y < box_t + 10; y++)
        ink_on += count_color(22, 30, y, 0x000000);
    CHECK(ink_off == 0 && ink_on > 6, "check mark: %d -> %d black pixels", ink_off, ink_on);
    SetControlValue(chk, 2);
    CHECK(GetControlValue(chk) == 1, "value clamped to the maximum (1)");
    SetControlMaximum(chk, 2);
    SetControlValue(chk, 2);
    CHECK(GetControlValue(chk) == 2 && lpx(26, box_t + 5) == 0x000000, "mixed value");
    SetControlMaximum(chk, 1);
    CHECK(GetControlValue(chk) == 1, "lowering the maximum clamps the value");

    /* radio: the centre is black when on */
    int rt = 90 + 3, rt2 = 110 + 3;
    CHECK(lpx(26, rt + 6) == 0x000000 && lpx(26, rt2 + 6) == 0xffffff, "radio dots %06x %06x", lpx(26, rt + 6), lpx(26, rt2 + 6));

    /* titles are drawn */
    CHECK(count_color(38, 140, 69, 0x000000) + count_color(38, 140, 70, 0x000000) + count_color(38, 140, 66, 0x000000) > 0,
          "check box title drawn");

    /* ---- hit testing ---- */
    ControlHandle hit;
    CHECK(FindControl((Point){ 30, 50 }, win, &hit) == inButton && hit == ok, "FindControl button");
    CHECK(FindControl((Point){ 69, 80 }, win, &hit) == inCheckBox && hit == chk, "FindControl check box");
    CHECK(FindControl((Point){ 119, 30 }, win, &hit) == inCheckBox && hit == r2, "FindControl radio");
    CHECK(FindControl((Point){ 200, 300 }, win, &hit) == 0 && !hit, "FindControl miss");
    HiliteControl(ok, kControlInactivePart);
    CHECK(TestControl(ok, (Point){ 30, 50 }) == 0 && face(lpx(35, 24)) && lpx(20, 30) == 0x9a9a9a, "inactive: no hits, gray frame");
    HiliteControl(ok, 0);
    HideControl(chk);
    CHECK(TestControl(chk, (Point){ 69, 80 }) == 0 && lpx(26, box_t + 5) == 0xffffff, "hidden: erased, no hits");
    ShowControl(chk);
    int ink_again = 0;
    for (int y = box_t + 2; y < box_t + 10; y++)
        ink_again += count_color(22, 30, y, 0x000000);
    CHECK(TestControl(chk, (Point){ 69, 80 }) == inCheckBox && ink_again == ink_on, "shown again");

    /* ---- tracking a push button ---- */
    uint32_t before[40][80];
    for (int y = 0; y < 40; y++)
        for (int x = 0; x < 80; x++)
            before[y][x] = lpx(x + 20, y + 10);
    Point p = press(50, 30);
    uint32_t seen = 0;
    run((struct step[]){ { MOVE, content.left + 52, content.top + 31 }, { UP, content.left + 52, content.top + 31 } }, 2);
    int16_t part = TrackControl(ok, p, NULL);
    seen = lpx(30, 30);
    CHECK(part == inButton, "released inside: %d", part);
    bool same = true;
    for (int y = 0; y < 40; y++)
        for (int x = 0; x < 80; x++)
            same &= before[y][x] == lpx(x + 20, y + 10);
    CHECK(same && face(seen), "button redrawn normally after tracking");
    p = press(50, 30);
    run((struct step[]){ { MOVE, content.left + 52, content.top + 31 }, { MOVE, content.left + 200, content.top + 200 },
                         { UP, content.left + 200, content.top + 200 } }, 3);
    CHECK(TrackControl(ok, p, NULL) == 0, "released outside");

    /* pressed look, as during tracking */
    HiliteControl(ok, inButton);
    CHECK((lpx(35, 25) & 255) <= 0x66, "pressed button is dark: %06x", lpx(35, 25));
    HiliteControl(ok, 0);

    /* default ring */
    uint8_t on = 1, got = 0;
    CHECK(SetControlData(ok, 0, kControlPushButtonDefaultTag, 1, &on) == noErr && lpx(60, 17) == 0x000000, "default ring drawn");
    CHECK(GetControlData(ok, 0, kControlPushButtonDefaultTag, 1, &got, NULL) == noErr && got == 1, "default flag");
    on = 0;
    SetControlData(ok, 0, kControlPushButtonDefaultTag, 1, &on);
    CHECK(lpx(60, 17) == 0xffffff, "ring removed");
    CHECK(SetControlData(chk, 0, kControlPushButtonDefaultTag, 1, &on) != noErr, "no default ring on a check box");

    /* ---- scroll bar ---- */
    Rect sr = { 0, 300, 200, 316 };
    ControlHandle sbar = NewControl(win, &sr, (const uint8_t *)"", true, 0, 0, 100, scrollBarProc, 0);
    CHECK(TestControl(sbar, (Point){ 5, 308 }) == inUpButton && TestControl(sbar, (Point){ 195, 308 }) == inDownButton &&
          TestControl(sbar, (Point){ 20, 308 }) == inThumb && TestControl(sbar, (Point){ 100, 308 }) == inPageDown,
          "scroll bar parts at value 0");
    SetControlValue(sbar, 100);
    CHECK(TestControl(sbar, (Point){ 180, 308 }) == inThumb && TestControl(sbar, (Point){ 100, 308 }) == inPageUp,
          "thumb at the bottom at the maximum");
    SetControlValue(sbar, 50);
    CHECK(TestControl(sbar, (Point){ 100, 308 }) == inThumb, "thumb in the middle");

    /* arrows: one click calls the action once; holding repeats */
    p = press(308, 5);
    run((struct step[]){ { UP, content.left + 308, content.top + 5 } }, 1);
    action_calls = 0;
    CHECK(TrackControl(sbar, p, action) == inUpButton && action_calls == 1 && action_part == inUpButton &&
          GetControlValue(sbar) == 49, "up arrow click: %d calls, value %d", action_calls, GetControlValue(sbar));
    struct step hold[61];
    for (int i = 0; i < 60; i++)
        hold[i] = (struct step){ MOVE, content.left + 308, content.top + 195 };
    hold[60] = (struct step){ UP, content.left + 308, content.top + 195 };
    run(hold, 61);
    action_calls = 0;
    p = press(308, 195);
    TrackControl(sbar, p, action);
    CHECK(action_calls >= 10 && action_calls <= 20 && GetControlValue(sbar) == 49 + action_calls,
          "holding the down arrow: %d calls", action_calls);
    /* the stored action */
    SetControlAction(sbar, action);
    CHECK(GetControlAction(sbar) == action, "GetControlAction");
    p = press(308, 5);
    run((struct step[]){ { UP, content.left + 308, content.top + 5 } }, 1);
    action_calls = 0;
    TrackControl(sbar, p, kUseStoredAction);
    CHECK(action_calls == 1 && action_ctl == sbar, "kUseStoredAction");
    /* page down, then dragging the thumb */
    SetControlValue(sbar, 0);
    p = press(308, 150);
    run((struct step[]){ { UP, content.left + 308, content.top + 150 } }, 1);
    action_calls = 0;
    CHECK(TrackControl(sbar, p, action) == inPageDown && action_part == inPageDown && action_calls == 1, "page down");
    p = press(308, 20);
    run((struct step[]){ { MOVE, content.left + 308, content.top + 100 }, { MOVE, content.left + 308, content.top + 400 },
                         { UP, content.left + 308, content.top + 400 } }, 3);
    CHECK(TrackControl(sbar, p, NULL) == inThumb && GetControlValue(sbar) == 100, "thumb dragged to the end: %d", GetControlValue(sbar));
    p = press(308, 180);
    run((struct step[]){ { MOVE, content.left + 308, content.top + 99 }, { UP, content.left + 308, content.top + 99 } }, 2);
    TrackControl(sbar, p, NULL);
    CHECK(GetControlValue(sbar) > 40 && GetControlValue(sbar) < 60, "thumb dragged to the middle: %d", GetControlValue(sbar));
    /* no range: inactive look, no parts */
    SetControlMaximum(sbar, 0);
    CHECK(TestControl(sbar, (Point){ 5, 308 }) == 0 && lpx(308, 100) == 0xdddddd, "empty range: no thumb, plain track");
    SetControlMaximum(sbar, 100);

    /* horizontal scroll bar */
    Rect hr = { 250, 20, 266, 220 };
    ControlHandle hbar = NewControl(win, &hr, (const uint8_t *)"", true, 0, 0, 10, scrollBarProc, 0);
    CHECK(TestControl(hbar, (Point){ 258, 25 }) == inUpButton && TestControl(hbar, (Point){ 258, 215 }) == inDownButton &&
          TestControl(hbar, (Point){ 258, 40 }) == inThumb, "horizontal scroll bar parts");

    /* ---- progress bar ---- */
    Rect pr = { 280, 20, 292, 222 };
    ControlHandle prog = NewControl(win, &pr, (const uint8_t *)"", true, 25, 0, 100, kControlProgressBarProc, 0);
    CHECK(200 - count_color(21, 221, 286, 0xeeeeee) == 50, "progress at 25%%: %d px", 200 - count_color(21, 221, 286, 0xeeeeee));
    SetControlValue(prog, 100);
    CHECK(count_color(21, 221, 286, 0xeeeeee) == 0, "progress at 100%%");
    CHECK(TestControl(prog, (Point){ 286, 100 }) == 0, "a progress bar is not clickable");

    /* optional picture of the controls, for looking at */
    if (getenv("CONTROLS_PPM")) {
        Rect gr = { 140, 160, 230, 290 }, sp = { 300, 20, 304, 220 };
        NewControl(win, &gr, (const uint8_t *)"\x05Group", true, 0, 0, 0, kControlGroupBoxTextTitleProc, 0);
        NewControl(win, &sp, (const uint8_t *)"", true, 0, 0, 0, kControlSeparatorLineProc, 0);
        uint8_t d = 1;
        Rect db = { 160, 180, 180, 260 };
        ControlHandle def = NewControl(win, &db, (const uint8_t *)"\x07" "Default", true, 0, 0, 1, pushButProc, 0);
        SetControlData(def, 0, kControlPushButtonDefaultTag, 1, &d);
        FILE *f = fopen(getenv("CONTROLS_PPM"), "wb");
        fprintf(f, "P6 %d %d 255\n", SW, SH);
        for (int y = 0; y < SH; y++)
            for (int x = 0; x < SW; x++) {
                uint32_t c = px(x, y);
                fputc(c >> 16, f); fputc(c >> 8 & 255, f); fputc(c & 255, f);
            }
        fclose(f);
    }

    /* ---- clipping to the visible region ---- */
    Rect fb = { 100, 30, 250, 200 };            /* a window over the button and check box */
    WindowPtr front = NewCWindow(0, &fb, (const uint8_t *)"\x05" "Front", true, documentProc, kFirstWindowOfClass, true, 0);
    settle();
    uint32_t under = px(content.left + 60, content.top + 30);
    SetControlTitle(ok, (const uint8_t *)"\x06" "Cancel");
    HiliteControl(ok, inButton);
    CHECK(px(content.left + 60, content.top + 30) == under, "drawing a covered control leaves the front window alone");
    HiliteControl(ok, 0);
    DisposeWindow(front);
    settle();
    uint8_t t[256];
    GetControlTitle(ok, t);
    CHECK(t[0] == 6 && !memcmp(t + 1, "Cancel", 6) && face(lpx(35, 24)), "uncovered and redrawn by its update");

    /* ---- moving, sizing, disposing ---- */
    MoveControl(ok, 200, 20);
    GetControlBounds(ok, &rr);
    CHECK(rr.left == 200 && rr.top == 20 && rr.right == 280 && lpx(60, 30) == 0xffffff && face(lpx(240, 30)), "MoveControl");
    SizeControl(ok, 100, 30);
    GetControlBounds(ok, &rr);
    CHECK(rr.right == 300 && rr.bottom == 50 && face(lpx(290, 45)), "SizeControl");
    DisposeControl(r1);
    for (ControlHandle c = rd32(win + wControlList); c; c = rd32(deref(c) + contrlNextControl))
        CHECK(c != r1, "disposed control unlinked");
    settle();
    CHECK(lpx(26, rt + 6) == 0xffffff, "disposed control erased");

    /* ---- 'CNTL' ---- */
    ControlHandle rc = GetNewControl(128, win);
    GetControlBounds(rc, &rr);
    CHECK(rc && rr.bottom == 100 && rr.right == 16 && GetControlVariant(rc) == 0 && rd32(deref(rc) + contrlDefProc) == scrollBarProc &&
          IsControlVisible(rc), "GetNewControl(128)");
    CHECK(GetControlVariant(chk) == 1, "variant");

    /* ---- pop-up menu control ---- */
    MenuHandle pm = NewMenu(300, (const uint8_t *)"\x05" "Color");
    AppendMenu(pm, (const uint8_t *)"\x1f" "Black;Red;Green;Blue;Ultraviolet");
    InsertMenu(pm, hierMenu);
    CHECK(GetMenuHandle(300) == pm, "a menu in the hierarchical portion is found");
    Rect ppr = { 200, 20, 219, 260 };
    ControlHandle pop = NewControl(win, &ppr, (const uint8_t *)"\x06" "Color:", true, popupTitleRightJust | popupTitleBold,
                                   300, 70, popupMenuProc + popupFixedWidth, 0);
    CHECK(GetControlValue(pop) == 1 && GetControlMinimum(pop) == 1 && GetControlMaximum(pop) == 5,
          "pop-up: value 1, 1..items (%d %d %d)", GetControlValue(pop), GetControlMinimum(pop), GetControlMaximum(pop));
    Handle pd = rd32(deref(pop) + contrlData);
    CHECK(pd && rd32(deref(pd)) == pm && rd16(deref(pd) + 4) == 300, "pop-up private data: menu handle and ID");
    CHECK(lpx(90, 210) == 0x000000 && lpx(259, 210) == 0x000000 && lpx(100, 199) == 0xffffff,
          "pop-up box framed from the title width to the right (%06x %06x %06x)", lpx(90, 210), lpx(259, 210), lpx(100, 199));
    int title_ink = 0, text_ink = 0;
    for (int y = 202; y < 218; y++) {
        title_ink += count_color(20, 88, y, 0x000000);
        text_ink += count_color(96, 230, y, 0x000000);
    }
    CHECK(title_ink > 10 && text_ink > 10, "pop-up title and choice drawn (%d, %d)", title_ink, text_ink);
    CHECK(TestControl(pop, (Point){ 210, 150 }) == kPopupMenuPart && TestControl(pop, (Point){ 230, 150 }) == 0, "pop-up hit test");
    /* choose the third item: the menu opens with item 1 at the box */
    p = press(150, 210);
    Point gp = { (int16_t)(content.top + 201), (int16_t)(content.left + 91) };
    run((struct step[]){ { MOVE, gp.h + 20, gp.v + 45 }, { MOVE, gp.h + 20, gp.v + 45 }, { UP, gp.h + 20, gp.v + 45 } }, 3);
    part = TrackControl(pop, p, NULL);
    CHECK(part == kPopupMenuPart && GetControlValue(pop) == 3, "pop-up chose item 3: part %d value %d", part, GetControlValue(pop));
    int16_t mk1, mk3;
    GetItemMark(pm, 1, &mk1);
    GetItemMark(pm, 3, &mk3);
    CHECK(!mk1 && !mk3, "no check marks left on the shared menu");
    settle();
    int text3 = 0;
    for (int y = 202; y < 218; y++)
        text3 += count_color(96, 230, y, 0x000000);
    CHECK(text3 > 10 && text3 != text_ink, "the new choice is drawn (%d)", text3);
    /* released away from the menu: nothing chosen */
    p = press(150, 210);
    run((struct step[]){ { MOVE, gp.h + 400, gp.v + 200 }, { UP, gp.h + 400, gp.v + 200 } }, 2);
    CHECK(TrackControl(pop, p, NULL) == 0 && GetControlValue(pop) == 3, "pop-up dismissed");
    /* a quick click leaves it open; the next click chooses (item 3 is at the box now) */
    p = press(150, 210);
    run((struct step[]){ { UP, gp.h + 20, gp.v + 9 }, { MOVE, gp.h + 20, gp.v + 9 + 18 }, { DOWN, gp.h + 20, gp.v + 9 + 18 },
                         { UP, gp.h + 20, gp.v + 9 + 18 } }, 4);
    part = TrackControl(pop, p, NULL);
    CHECK(part == kPopupMenuPart && GetControlValue(pop) == 4, "sticky pop-up, then item 4: part %d value %d", part, GetControlValue(pop));
    /* sticky, then a click outside: nothing */
    p = press(150, 210);
    run((struct step[]){ { UP, gp.h + 20, gp.v + 9 }, { MOVE, gp.h + 400, gp.v + 250 }, { DOWN, gp.h + 400, gp.v + 250 },
                         { UP, gp.h + 400, gp.v + 250 } }, 4);
    CHECK(TrackControl(pop, p, NULL) == 0 && GetControlValue(pop) == 4, "sticky pop-up cancelled outside");
    /* not of fixed width: the box fits the menu */
    ControlHandle pop2 = NewControl(win, &(Rect){ 230, 20, 249, 500 }, (const uint8_t *)"", true, 0, 300, 0, popupMenuProc, 0);
    CHECK(lpx(20, 240) == 0x000000 && lpx(490, 240) != 0x000000, "variable-width pop-up box fits its menu");
    DisposeControl(pop2);
    DisposeControl(pop);
    CHECK(GetMenuHandle(300) == pm, "the shared menu stays with its controls gone");

    KillControls(win);
    CHECK(rd32(win + wControlList) == 0, "KillControls");
    (void)hbar;

    if (fails) {
        printf("controls: %d check(s) failed\n", fails);
        return 1;
    }
    printf("controls: all checks passed\n");
    return 0;
}
