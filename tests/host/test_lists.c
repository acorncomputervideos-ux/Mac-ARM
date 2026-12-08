/* Host unit test for the List Manager (src/toolbox/lists.c):
 *
 *   test_lists ROM.rsrc System.rsrc
 *
 * The ListRec fields, cell data through adding and deleting rows and
 * columns, selection, LNextCell, LRect, LSearch, drawing (selected cells
 * inverted, only while active), scrolling and the scroll bar, and clicks
 * with scripted mouse input: plain, shift, command, dragging, double
 * clicks, lOnlyOne and the scroll bar's arrow. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "toolbox/lists.h"
#include "toolbox/qdint.h"
#include "toolbox/fonts.h"

void *kmalloc(size_t n) { return malloc(n); }
void kfree(void *p) { free(p); }
void report(const char *m, uint32_t ad) { printf("zone: %s at 0x%x\n", m, ad); }

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static uint64_t clock_us;
static uint64_t fake_now(void) { return clock_us; }

enum { MOVE, DOWN, UP };
struct step { int what, a, b; };
static struct step script[64];
static int nscript, pos;
static void run(const struct step *s, int n) { if (n) memcpy(script, s, sizeof *s * (size_t)n); nscript = n; pos = 0; }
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
static WindowPtr win;
static Rect content;
static uint32_t lpx(int h, int v)
{
    uint32_t a = screen + (uint32_t)((content.top + v) * SW + content.left + h) * 4;
    return (uint32_t)rd8(a + 1) << 16 | (uint32_t)rd8(a + 2) << 8 | rd8(a + 3);
}

static Point press(int h, int v)
{
    em_input_mouse_to(content.left + h, content.top + v);
    em_input_button(true, 0);
    EventRecord e;
    GetNextEvent(mDownMask, &e);
    return (Point){ (int16_t)v, (int16_t)h };
}

static void settle(void)
{
    EventRecord e;
    for (int guard = 0; guard < 50 && GetNextEvent(everyEvent, &e); guard++)
        if (e.what == updateEvt) {
            WindowPtr w = e.message;
            BeginUpdate(w);
            EndUpdate(w);
        }
}

static Ptr scratch;
static void set_text(ListHandle lh, int row, int col, const char *s)
{
    memcpy(G(scratch), s, strlen(s));
    LSetCell(scratch, (int16_t)strlen(s), (Cell){ (int16_t)row, (int16_t)col }, lh);
}

static bool text_is(ListHandle lh, int row, int col, const char *s)
{
    int16_t n = 200;
    LGetCell(scratch, &n, (Cell){ (int16_t)row, (int16_t)col }, lh);
    return n == (int16_t)strlen(s) && !memcmp(G(scratch), s, (size_t)n);
}

static int selected(ListHandle lh, char *out)
{
    Cell c = { 0, 0 };
    int n = 0;
    out[0] = 0;
    while (LGetSelect(true, &c, lh)) {
        n++;
        sprintf(out + strlen(out), "%d,%d ", c.v, c.h);
        if (!LNextCell(true, true, &c, lh))
            break;
    }
    return n;
}

int main(int argc, char **argv)
{
    if (argc < 3) { printf("usage: test_lists ROM.rsrc System.rsrc\n"); return 2; }
    uint32_t size = 24u << 20;
    guest_init(calloc(1, size), size);
    THz z = InitZone(0x1000, size, 256);
    open_file(argv[1]);
    open_file(argv[2]);
    screen = NewPtrClear(SW * SH * 4);
    qd_init_screen(screen, SW, SH, SW * 4);
    InitGraf(NewPtrClear(256) + 200);
    em_hooks = (struct em_hooks){ .wait = fake_wait, .now_us = fake_now };
    Rect sb = { 0, 0, SH, SW };
    em_init(&sb, (Point){ 200, 300 });
    InitWindows();
    Rect wb = { 60, 40, 420, 600 };
    win = NewCWindow(0, &wb, (const uint8_t *)"\x05Lists", true, documentProc, kFirstWindowOfClass, true, 0);
    wm_content_rect(win, &content);
    settle();
    SetPort(win);
    scratch = NewPtr(256);

    /* ---- creating ---- */
    Rect rv = { 20, 20, 120, 120 };             /* 100 x 100; the scroll bar outside, at the right */
    ListBounds db = { 0, 0, 0, 1 };
    ListHandle lh = LNew(&rv, &db, (Point){ 0, 0 }, 0, win, true, false, false, true);
    CHECK(lh != 0, "LNew");
    uint32_t L = deref(lh);
    Rect r;
    rd_rect(L + lrRView, &r);
    Point cs = { (int16_t)rd16(L + lrCellSize), (int16_t)rd16(L + lrCellSize + 2) };
    CHECK(EqualRect(&r, &rv) && rd32(L + lrPort) == win && cs.h == 100 && cs.v > 8 && cs.v < 30,
          "ListRec: rView, port, default cell size %dx%d", cs.h, cs.v);
    CHECK(rd32(L + lrVScroll) && !rd32(L + lrHScroll) && rd8(L + lrLActive), "vScroll only; active");
    int ch = cs.v;

    /* ---- rows and data ---- */
    CHECK(LAddRow(20, 0, lh) == 0, "LAddRow returns the first new row");
    L = deref(lh);
    rd_rect(L + lrDataBounds, &r);
    CHECK(r.bottom == 20 && r.right == 1, "dataBounds 20 x 1");
    char buf[32];
    for (int i = 0; i < 20; i++) {
        sprintf(buf, "Item %d", i);
        set_text(lh, i, 0, buf);
    }
    CHECK(text_is(lh, 0, 0, "Item 0") && text_is(lh, 19, 0, "Item 19"), "LSetCell / LGetCell");
    int16_t off, len;
    LGetCellDataLocation(&off, &len, (Cell){ 1, 0 }, lh);
    CHECK(off == 6 && len == 6, "LGetCellDataLocation %d %d", off, len);
    memcpy(G(scratch), "!!", 2);
    LAddToCell(scratch, 2, (Cell){ 3, 0 }, lh);
    CHECK(text_is(lh, 3, 0, "Item 3!!") && text_is(lh, 4, 0, "Item 4"), "LAddToCell");
    set_text(lh, 3, 0, "Item 3");
    LClrCell((Cell){ 2, 0 }, lh);
    CHECK(text_is(lh, 2, 0, "") && text_is(lh, 1, 0, "Item 1") && text_is(lh, 3, 0, "Item 3"), "LClrCell");
    set_text(lh, 2, 0, "Item 2");
    int16_t small = 3;
    LGetCell(scratch, &small, (Cell){ 10, 0 }, lh);
    CHECK(small == 3 && !memcmp(G(scratch), "Ite", 3), "LGetCell truncates");

    CHECK(LAddRow(2, 5, lh) == 5 && text_is(lh, 5, 0, "") && text_is(lh, 6, 0, "") &&
          text_is(lh, 7, 0, "Item 5") && text_is(lh, 21, 0, "Item 19"), "rows inserted before row 5");
    LDelRow(2, 5, lh);
    CHECK(text_is(lh, 5, 0, "Item 5") && text_is(lh, 19, 0, "Item 19"), "and deleted");
    CHECK(LAddRow(1, 99, lh) == 20 && text_is(lh, 20, 0, ""), "a row past the end goes at the end");
    LDelRow(1, 20, lh);
    CHECK(LAddColumn(1, 0, lh) == 0 && text_is(lh, 4, 1, "Item 4") && text_is(lh, 4, 0, ""), "column inserted at 0");
    LDelColumn(1, 0, lh);
    rd_rect(deref(lh) + lrDataBounds, &r);
    CHECK(r.right == 1 && text_is(lh, 4, 0, "Item 4"), "and deleted");

    /* ---- selection ---- */
    char sel[256];
    LSetSelect(true, (Cell){ 2, 0 }, lh);
    LSetSelect(true, (Cell){ 5, 0 }, lh);
    CHECK(selected(lh, sel) == 2 && !strcmp(sel, "2,0 5,0 "), "LGetSelect walks: %s", sel);
    Cell c = { 3, 0 };
    CHECK(!LGetSelect(false, &c, lh), "LGetSelect without next");
    c = (Cell){ 19, 0 };
    CHECK(!LNextCell(true, true, &c, lh) && c.v == 19, "LNextCell at the end");
    LRect(&r, (Cell){ 2, 0 }, lh);
    CHECK(r.top == 20 + 2 * ch && r.left == 20 && r.right == 120 && r.bottom == r.top + ch, "LRect");
    memcpy(G(scratch), "ITEM 7", 6);
    c = (Cell){ 0, 0 };
    CHECK(LSearch(scratch, 6, 0, &c, lh) && c.v == 7, "LSearch ignores case: %d", c.v);
    c = (Cell){ 8, 0 };
    CHECK(!LSearch(scratch, 6, 0, &c, lh), "LSearch from a later cell");

    /* drawing: selected cells are inverted (right edge: no text there) */
    CHECK(lpx(110, 20 + 2 * ch + 2) == 0x000000 && lpx(110, 20 + 3 * ch + 2) == 0xffffff, "selected cell inverted");
    LActivate(false, lh);
    CHECK(lpx(110, 20 + 2 * ch + 2) == 0xffffff, "not while inactive");
    LActivate(true, lh);
    CHECK(lpx(110, 20 + 2 * ch + 2) == 0x000000, "again when active");
    int ink = 0;
    for (int x = 20; x < 80; x++)
        for (int y = 20; y < 20 + ch; y++)
            ink += lpx(x, y) == 0x000000;
    CHECK(ink > 20, "cell text drawn (%d pixels)", ink);

    /* ---- scrolling ---- */
    int full = 100 / ch;
    ControlHandle vs = rd32(deref(lh) + lrVScroll);
    CHECK(GetControlMaximum(vs) == 20 - full && GetControlValue(vs) == 0, "scroll bar max %d", GetControlMaximum(vs));
    LScroll(0, 5, lh);
    rd_rect(deref(lh) + lrVisible, &r);
    CHECK(r.top == 5 && GetControlValue(vs) == 5, "LScroll: visible.top %d", r.top);
    LRect(&r, (Cell){ 5, 0 }, lh);
    CHECK(r.top == 20, "cell 5 now at the top");
    LScroll(0, 100, lh);
    rd_rect(deref(lh) + lrVisible, &r);
    CHECK(r.top == 20 - full, "scrolling stops at the end: %d", r.top);
    LScroll(0, -100, lh);
    LSetSelect(false, (Cell){ 2, 0 }, lh);
    LSetSelect(false, (Cell){ 5, 0 }, lh);
    LSetSelect(true, (Cell){ 15, 0 }, lh);
    LAutoScroll(lh);
    rd_rect(deref(lh) + lrVisible, &r);
    CHECK(r.top <= 15 && r.bottom > 15, "LAutoScroll shows the selection");
    LScroll(0, -100, lh);
    LSetSelect(false, (Cell){ 15, 0 }, lh);

    /* ---- clicks ---- */
    int y1 = 20 + ch + ch / 2, y3 = 20 + 3 * ch + ch / 2, y4 = 20 + 4 * ch + ch / 2;
    run(NULL, 0);
    Point p = press(50, y1);
    CHECK(!LClick(p, 0, lh), "a click");
    CHECK(selected(lh, sel) == 1 && !strcmp(sel, "1,0 "), "selects its cell: %s", sel);
    p = press(50, y1);
    CHECK(LClick(p, 0, lh), "a second click on it soon: a double-click");
    CHECK(LLastClick(lh) == 1 << 16, "LLastClick");
    clock_us += 3000000;
    p = press(50, y1);
    CHECK(!LClick(p, 0, lh), "later: not a double-click");
    p = press(50, y4);
    LClick(p, shiftKey, lh);
    CHECK(selected(lh, sel) == 4 && !strcmp(sel, "1,0 2,0 3,0 4,0 "), "shift extends: %s", sel);
    p = press(50, y3);
    LClick(p, cmdKey, lh);
    CHECK(selected(lh, sel) == 3 && !strcmp(sel, "1,0 2,0 4,0 "), "command toggles: %s", sel);
    /* the button came up on the cell and the mouse moved on before LClick
     * looked: the click is where the button came up */
    p = press(50, y1);
    em_input_button(false, 0);
    em_input_mouse_to(content.left + 50, content.top + y4);
    clock_us += 3000000;
    CHECK(!LClick(p, 0, lh), "a quick click: not a double-click");
    CHECK(selected(lh, sel) == 1 && !strcmp(sel, "1,0 "), "a quick click selects where the button came up: %s", sel);
    p = press(50, y4);
    CHECK(!LClick(p, 0, lh) && selected(lh, sel) == 1 && !strcmp(sel, "4,0 "),
          "then a click on another cell is not a double-click: %s", sel);
    struct step drag[] = { { MOVE, content.left + 50, content.top + y1 }, { MOVE, content.left + 50, content.top + y3 },
                           { UP, content.left + 50, content.top + y3 } };
    run(drag, 3);
    p = press(50, 20 + ch / 2);
    LClick(p, 0, lh);
    CHECK(selected(lh, sel) == 4 && !strcmp(sel, "0,0 1,0 2,0 3,0 "), "dragging selects a range: %s", sel);
    wr8(deref(lh) + lrSelFlags, lOnlyOne);
    run(drag, 3);
    p = press(50, 20 + ch / 2);
    LClick(p, shiftKey, lh);
    CHECK(selected(lh, sel) == 1 && !strcmp(sel, "3,0 "), "lOnlyOne: %s", sel);
    wr8(deref(lh) + lrSelFlags, 0);
    run(NULL, 0);
    p = press(50, 115);                         /* below the last full cell, on a cell */
    LClick(p, 0, lh);
    /* the scroll bar's down arrow */
    Rect bar;
    GetControlBounds(vs, &bar);
    struct step hold[] = { { MOVE, content.left + bar.left + 8, content.top + bar.bottom - 8 },
                           { UP, content.left + bar.left + 8, content.top + bar.bottom - 8 } };
    run(hold, 2);
    p = press(bar.left + 8, bar.bottom - 8);
    CHECK(!LClick(p, 0, lh), "a click in the scroll bar");
    rd_rect(deref(lh) + lrVisible, &r);
    CHECK(r.top >= 1 && GetControlValue(vs) == r.top, "the down arrow scrolled: top %d", r.top);

    /* ---- size ---- */
    LSize(100, 50, lh);
    rd_rect(deref(lh) + lrVisible, &r);
    GetControlBounds(vs, &bar);
    CHECK(r.bottom - r.top == (50 + ch - 1) / ch && bar.bottom == 20 + 50 + 1, "LSize: %d rows, bar to %d",
          r.bottom - r.top, bar.bottom);
    LCellSize((Point){ 25, 50 }, lh);
    rd_rect(deref(lh) + lrVisible, &r);
    CHECK(r.bottom - r.top == 2, "LCellSize");

    LDelRow(0, 0, lh);
    rd_rect(deref(lh) + lrDataBounds, &r);
    CHECK(r.bottom == 0 && GetHandleSize(rd32(deref(lh) + lrCells)) == 0, "LDelRow(0, 0) deletes every row");
    LDispose(lh);
    CHECK(!rd32(win + wControlList), "LDispose removes its scroll bar");
    CHECK(mm_check_zone(z, report) == 0, "the zone is sound");
    if (fails) { printf("lists: %d failure(s)\n", fails); return 1; }
    printf("lists: all checks passed\n");
    return 0;
}
