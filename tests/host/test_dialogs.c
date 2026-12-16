/* Host unit test for src/toolbox/textedit.c and dialogs.c:
 *
 *   test_dialogs ROM.rsrc System.rsrc
 *
 * TextEdit: line breaking, editing keys, selection, cut and paste,
 * offsets and points, clicks and drags, clipping to the view rectangle,
 * the caret. Dialog Manager: the shell's 'DLOG'/'ALRT'/'DITL' resources,
 * items, edit fields and Tab, ModalDialog with keys and clicks, default
 * and cancel items, ParamText, hiding items, alert icons, and that the
 * screen is restored when an alert goes away. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "toolbox/dialogs.h"
#include "toolbox/menus.h"
#include "toolbox/qdint.h"
#include "toolbox/fonts.h"
#include "toolbox/scrap.h"

void *kmalloc(size_t n) { return malloc(n); }
void kfree(void *p) { free(p); }

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static uint64_t clock_us;
static uint64_t fake_now(void) { return clock_us; }

enum { MOVE, DOWN, UP, KEY };
struct step { int what, a, b; };
static struct step script[64];
static int nscript, pos;
static void run(const struct step *s, int n) { memcpy(script, s, sizeof *s * (size_t)n); nscript = n; pos = 0; }
static void fake_wait(uint64_t timeout)
{
    clock_us += timeout;
    if (!timeout || pos >= nscript)
        return;
    struct step *s = &script[pos++];
    if (s->what == KEY) {
        em_input_key((uint8_t)s->a, 0, true, false);
        em_input_key((uint8_t)s->a, 0, false, false);
        return;
    }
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
static uint32_t *snapshot(void)
{
    uint32_t *s = malloc(SW * SH * 4);
    for (int y = 0; y < SH; y++)
        for (int x = 0; x < SW; x++)
            s[y * SW + x] = px(x, y);
    return s;
}
static int differences(const uint32_t *s)
{
    int n = 0;
    for (int y = 0; y < SH; y++)
        for (int x = 0; x < SW; x++)
            n += s[y * SW + x] != px(x, y);
    return n;
}

static void text_is(TEHandle te, const char *want, const char *what)
{
    Handle h = TEGetText(te);
    int n = rd16(deref(te) + teLength);
    CHECK(n == (int)strlen(want) && (int)GetHandleSize(h) == n && !memcmp(G(deref(h)), want, (size_t)n),
          "%s: text is \"%.*s\", want \"%s\"", what, n, (const char *)G(deref(h)), want);
}
static int sel_start(TEHandle te) { return (int16_t)rd16(deref(te) + teSelStart); }
static int sel_end(TEHandle te) { return (int16_t)rd16(deref(te) + teSelEnd); }
static int lines(TEHandle te) { return (int16_t)rd16(deref(te) + teNLines); }
static int ls(TEHandle te, int i) { return (int16_t)rd16(deref(te) + teLineStarts + 2u * (uint32_t)i); }

static void type(TEHandle te, const char *s)
{
    for (; *s; s++)
        TEKey((uint8_t)*s, te);
}

/* Handle events until none are left. */
static void settle(void)
{
    EventRecord e;
    for (int guard = 0; guard < 50 && GetNextEvent(everyEvent, &e); guard++) {
        DialogPtr d;
        int16_t item;
        if (IsDialogEvent(&e))
            DialogSelect(&e, &d, &item);
        else if (e.what == updateEvt) {
            BeginUpdate((WindowPtr)e.message);
            EndUpdate((WindowPtr)e.message);
        }
    }
}

/* Like an application: run ModalDialog until a button is chosen. */
static int16_t modal_until_button(void)
{
    int16_t item = 0;
    for (int guard = 0; guard < 20; guard++) {
        ModalDialog(NULL, &item);
        if (item == 1 || item == 2)
            break;
    }
    return item;
}

static int filter_calls;
static bool saw_icon, saw_text;
static Rect alert_text;
static bool look_at_alert(DialogPtr d, EventRecord *e, int16_t *item)
{
    filter_calls++;
    if (e->what != nullEvent)
        return false;
    Rect c;
    wm_content_rect(d, &c);
    saw_icon = px(c.left + 20 + 16, c.top + 10 + 4) == 0xcc2222 && px(c.left + 20 + 16, c.top + 10 + 16) == 0xffffff;
    int ink = 0;
    for (int y = alert_text.top; y < alert_text.top + 16; y++)
        for (int x = alert_text.left; x < alert_text.right; x++)
            ink += px(c.left + x, c.top + y) == 0x000000;
    saw_text = ink > 20;
    if (getenv("ALERT_PPM")) {
        FILE *f = fopen(getenv("ALERT_PPM"), "wb");
        fprintf(f, "P6 %d %d 255\n", SW, SH);
        for (int y = 0; y < SH; y++)
            for (int x = 0; x < SW; x++) {
                uint32_t k = px(x, y);
                fputc(k >> 16, f); fputc(k >> 8 & 255, f); fputc(k & 255, f);
            }
        fclose(f);
    }
    *item = 1;
    return true;
}

int main(int argc, char **argv)
{
    if (argc < 3) { printf("usage: test_dialogs ROM.rsrc System.rsrc\n"); return 2; }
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
    WindowPtr w = NewCWindow(0, &wb, (const uint8_t *)"\x04Text", true, documentProc, kFirstWindowOfClass, true, 0);
    settle();
    SetPort(w);
    TextFont(systemFont);
    TextSize(12);
    Rect c;
    wm_content_rect(w, &c);

    /* ---- TextEdit: line breaking ---- */
    Rect dr = { 10, 10, 200, 110 };
    TEHandle te = TENew(&dr, &dr);
    CHECK(te && lines(te) == 1 && rd32(deref(te) + teInPort) == w && rd16(deref(te) + teLineHeight) > 10, "TENew");
    const char *para = "The quick brown fox jumps over the lazy dog again and again";
    TESetText(para, (int32_t)strlen(para), te);
    int n = lines(te);
    bool ok_lines = n >= 4 && ls(te, 0) == 0 && ls(te, n) == (int)strlen(para);
    for (int i = 0; i < n; i++) {
        int a = ls(te, i), b = ls(te, i + 1), e = b;
        while (e > a && para[e - 1] == ' ')
            e--;
        ok_lines &= b > a && TextWidth(para, (int16_t)a, (int16_t)(e - a)) <= 100;
        if (i > 0)
            ok_lines &= para[a - 1] == ' ' && para[a] != ' ';      /* breaks after spaces, at words */
    }
    CHECK(ok_lines, "word wrap into %d lines of at most 100 px", n);
    TESetText("a\rb\r", 4, te);
    CHECK(lines(te) == 3 && ls(te, 0) == 0 && ls(te, 1) == 2 && ls(te, 2) == 4 && ls(te, 3) == 4, "Returns end lines");
    TESetText("abcdefghijklmnopqrstuvwxyzabcdefghij", 36, te);
    CHECK(lines(te) >= 2 && ls(te, 1) > 0, "a long word is broken anywhere");
    wr16(deref(te) + teCrOnly, (uint16_t)-1);
    TECalText(te);
    CHECK(lines(te) == 1, "crOnly: no wrapping");
    wr16(deref(te) + teCrOnly, 0);

    /* ---- editing ---- */
    TESetText("", 0, te);
    TEActivate(te);
    type(te, "Hello world");
    text_is(te, "Hello world", "typing");
    CHECK(sel_start(te) == 11 && sel_end(te) == 11, "caret after the text");
    TEKey(0x08, te);
    TEKey(0x1c, te);
    TEKey(0x1c, te);
    TEKey('X', te);
    text_is(te, "Hello woXrl", "backspace, left, insert");
    TEKey(0x7f, te);
    text_is(te, "Hello woXl", "forward delete");
    TESetSelect(6, 10, te);
    TEKey('!', te);
    text_is(te, "Hello !", "typing replaces the selection");
    TESetSelect(0, 5, te);
    TECut(te);
    text_is(te, " !", "cut");
    TESetSelect(0, 0, te);
    TEPaste(te);
    TEPaste(te);
    text_is(te, "HelloHello !", "paste twice");
    TESetSelect(5, 5, te);
    TEInsert(" ", 1, te);
    text_is(te, "Hello Hello !", "TEInsert");
    CHECK(sel_start(te) == 6 && sel_end(te) == 6, "TEInsert keeps the selection after the text");
    TESetSelect(3, 3, te);
    TEKey(0x1d, te);
    CHECK(sel_start(te) == 4, "right arrow");
    TESetSelect(0, 100, te);
    CHECK(sel_start(te) == 0 && sel_end(te) == 13, "selection clamped to the text");

    /* offsets and points are inverse */
    TESetText(para, (int32_t)strlen(para), te);
    bool inverse = true;
    for (int o = 0; o <= (int)strlen(para); o++) {
        Point p = TEGetPoint((int16_t)o, te);
        p.v = (int16_t)(p.v - 3);
        int back = TEGetOffset(p, te);
        if (back != o) {
            printf("  offset %d -> point %d,%d -> offset %d\n", o, p.h, p.v, back);
            inverse = false;
            break;
        }
    }
    CHECK(inverse, "TEGetOffset(TEGetPoint(o)) == o");
    /* up and down keep the column */
    TESetSelect(ls(te, 1) + 2, ls(te, 1) + 2, te);
    TEKey(0x1f, te);
    CHECK(sel_start(te) >= ls(te, 2) && sel_start(te) < ls(te, 3), "down arrow: next line (%d)", sel_start(te));
    TEKey(0x1e, te);
    CHECK(sel_start(te) == ls(te, 1) + 2, "up arrow: back to the same place (%d)", sel_start(te));

    /* ---- drawing: inside the view only ---- */
    EraseRect(&(Rect){ 0, 0, 300, 400 });
    Rect vr = { 10, 10, 40, 110 };          /* two lines visible */
    wr_rect(deref(te) + teViewRect, &vr);
    TESetSelect(0, 0, te);
    TEUpdate(&vr, te);
    int inside = 0, outside = 0;
    for (int y = 0; y < 300; y++)
        for (int x = 0; x < 400; x++) {
            bool black = px(c.left + x, c.top + y) == 0x000000;
            if (x >= 10 && x < 110 && y >= 10 && y < 40) inside += black;
            else outside += black;
        }
    CHECK(inside > 50 && outside == 0, "text drawn only in the view (%d inside, %d outside)", inside, outside);
    TESetSelect(4, 9, te);
    Point sp = TEGetPoint(6, te);
    CHECK(px(c.left + sp.h, c.top + sp.v - 12) == 0xccccff || px(c.left + sp.h + 1, c.top + sp.v - 11) == 0xccccff,
          "selection highlighted");
    /* the caret blinks */
    TESetSelect(0, 0, te);
    int caret_x = c.left + 10, caret_y = c.top + 12;
    uint32_t c1 = px(caret_x, caret_y);
    clock_us += 1000000;
    TEIdle(te);
    uint32_t c2 = px(caret_x, caret_y);
    clock_us += 1000000;
    TEIdle(te);
    CHECK(c1 == 0x000000 && c2 == 0xffffff && px(caret_x, caret_y) == 0x000000, "caret blinks %06x %06x", c1, c2);
    TEDeactivate(te);
    CHECK(px(caret_x, caret_y) == 0xffffff, "no caret when inactive");
    TEActivate(te);

    /* ---- clicks ---- */
    Point p0 = TEGetPoint(4, te), p1 = TEGetPoint(9, te);
    p0.v = (int16_t)(p0.v - 3);
    p1.v = (int16_t)(p1.v - 3);
    em_input_mouse_to(c.left + p0.h, c.top + p0.v);
    em_input_button(true, 0);
    EventRecord ev;
    GetNextEvent(mDownMask, &ev);
    run((struct step[]){ { MOVE, c.left + p1.h, c.top + p1.v }, { UP, c.left + p1.h, c.top + p1.v } }, 2);
    clock_us += 2000000;
    TEClick(p0, false, te);
    CHECK(sel_start(te) == 4 && sel_end(te) == 9, "drag selects 4..9: %d..%d", sel_start(te), sel_end(te));
    Point pw = TEGetPoint(11, te);         /* inside "brown" */
    pw.v = (int16_t)(pw.v - 3);
    for (int k = 0; k < 2; k++) {
        em_input_mouse_to(c.left + pw.h, c.top + pw.v);
        em_input_button(true, 0);
        GetNextEvent(mDownMask, &ev);
        run((struct step[]){ { UP, c.left + pw.h, c.top + pw.v } }, 1);
        TEClick(pw, false, te);
    }
    CHECK(sel_start(te) == 10 && sel_end(te) == 15, "double-click selects the word: %d..%d", sel_start(te), sel_end(te));
    TEDispose(te);

    /* ---- fonts by name (0.63): the classic names give the Ninefold
     * family with that role; Ninefold's own names still work ---- */
    {
        static const struct { const char *n; int16_t want; } names[] = {
            { "Times", 20 }, { "times", 20 }, { "Helvetica", 21 }, { "Courier", 22 }, { "Monaco", 4 },
            { "Geneva", 3 }, { "New York", 2 }, { "Chicago", 0 }, { "Arial", 21 }, { "Courier New", 22 },
            { "Ninefold Serif", 20 }, { "Ninefold Mono", 4 }, { "Zapf Chancery", 0 }, { "Tim", 0 },
        };
        for (unsigned i = 0; i < sizeof names / sizeof names[0]; i++) {
            uint8_t pn[64];
            int16_t id = -1;
            pn[0] = (uint8_t)strlen(names[i].n);
            memcpy(pn + 1, names[i].n, pn[0]);
            GetFNum(pn, &id);
            CHECK(id == names[i].want, "GetFNum(\"%s\") = %d, not %d", names[i].n, id, names[i].want);
        }
        uint8_t nm[256];
        GetFontName(20, nm);
        CHECK(nm[0] == 14 && !memcmp(nm + 1, "Ninefold Serif", 14), "family 20 keeps its own name");
        CHECK(RealFont(20, 24) && RealFont(20, 36) && RealFont(21, 30) && RealFont(4, 9) && !RealFont(4, 24), "Ninefold Serif has 24 and 36, Grotesque 30, Mono 9 and not 24");
    }

    /* ---- styled TextEdit ---- */
    {
        TextFont(21);                       /* Ninefold Grotesque: strikes at 12 and 24 */
        TEHandle st = TEStyleNew(&dr, &dr);
        TextFont(systemFont);
        uint32_t b = deref(st);
        CHECK(st && (int16_t)rd16(b + teTxSize) == -1 && rd32(b + teTxFont) && (int16_t)rd16(b + teLineHeight) == -1 &&
              TEIsStyled(st) && TEGetStyleHandle(st) == rd32(b + teTxFont), "TEStyleNew makes a styled record");
        uint32_t sr = deref(TEGetStyleHandle(st));
        CHECK((int16_t)rd16(sr + tsNRuns) == 1 && (int16_t)rd16(sr + tsNStyles) == 1, "one run, one style");
        const char *s = "Hello big world";
        TESetText(s, (int32_t)strlen(s), st);
        int32_t h12 = TEGetHeight(1, 1, st);
        TESetSelect(6, 9, st);
        TextStyle big = { .tsSize = 24 };
        TESetStyle(doSize, &big, false, st);
        sr = deref(TEGetStyleHandle(st));
        CHECK((int16_t)rd16(sr + tsNRuns) == 3 && (int16_t)rd16(sr + tsNStyles) == 2 && TENumStyles(0, 15, st) == 3 &&
              TENumStyles(0, 5, st) == 1, "three runs, two styles: %d %d", (int16_t)rd16(sr + tsNRuns), (int16_t)rd16(sr + tsNStyles));
        CHECK((int16_t)rd16(sr + tsRuns + 4) == 6 && (int16_t)rd16(sr + tsRuns + 8) == 9 && (int16_t)rd16(sr + tsRuns + 12) == 16,
              "runs start at 0, 6, 9 and end at length + 1");
        TextStyle ts;
        int16_t lh, fa;
        TEGetStyle(7, &ts, &lh, &fa, st);
        CHECK(ts.tsSize == 24 && lh > h12, "TEGetStyle: 24 point, taller (%d > %d)", lh, (int)h12);
        TEGetStyle(0, &ts, &lh, &fa, st);
        CHECK(ts.tsSize == 12, "the first word stays 12 point: %d", ts.tsSize);
        CHECK(TEGetHeight(1, 1, st) > h12, "the line is as tall as its biggest style");
        int wbig = TEGetPoint(9, st).h - TEGetPoint(6, st).h;
        TextFont(21);
        CHECK(wbig > TextWidth((const uint8_t *)s, 6, 3) + 6, "24-point text is wider: %d", wbig);
        TextFont(systemFont);
        CHECK(TEGetPoint(1, st).v == TEGetPoint(7, st).v, "one baseline for the line");

        /* bold, toggled on then off */
        TESetSelect(0, 5, st);
        TextStyle bf = { .tsFace = bold };
        TESetStyle(doFace | doToggle, &bf, false, st);
        TEGetStyle(2, &ts, &lh, &fa, st);
        CHECK(ts.tsFace == bold, "doToggle adds bold");
        TESetStyle(doFace | doToggle, &bf, false, st);
        TEGetStyle(2, &ts, &lh, &fa, st);
        CHECK(ts.tsFace == 0 && TENumStyles(0, 15, st) == 3, "and takes it away; the runs merge again");

        /* continuity */
        int16_t mode = doAll;
        TESetSelect(0, 9, st);
        CHECK(!TEContinuousStyle(&mode, &ts, st) && !(mode & doSize) && (mode & doFont), "size isn't continuous over 0..9");
        mode = doAll;
        TESetSelect(6, 9, st);
        CHECK(TEContinuousStyle(&mode, &ts, st) && mode == doAll && ts.tsSize == 24, "everything is over 6..9");

        /* typing takes the style before; the null style wins */
        TESetSelect(9, 9, st);
        TEKey('X', st);
        TEGetStyle(9, &ts, &lh, &fa, st);
        CHECK(ts.tsSize == 24, "typed text takes the style before it");
        TESetSelect(0, 0, st);
        TextStyle red = { .tsColor = { 0xffff, 0, 0 } };
        TESetStyle(doColor, &red, false, st);
        TEKey('Y', st);
        TEGetStyle(0, &ts, &lh, &fa, st);
        CHECK(ts.tsColor.red == 0xffff && ts.tsColor.green == 0, "the null style colours what is typed");
        TEGetStyle(1, &ts, &lh, &fa, st);
        CHECK(ts.tsColor.red == 0, "and only that");
        TEActivate(st);
        TESetSelect(17, 17, st);
        Rect all = dr;
        EraseRect(&all);
        TEUpdate(&all, st);
        bool found_red = false;
        for (int y = c.top + dr.top; y < c.top + dr.top + 40 && !found_red; y++)
            for (int x = c.left + dr.left; x < c.left + dr.left + 20; x++)
                if ((px(x, y) >> 16) > 0x80 && (px(x, y) & 0xffff) < 0x4040)
                    found_red = true;
        CHECK(found_red, "the Y is drawn in red");

        /* the style scrap: copy "big" and paste it at the end */
        TESetSelect(7, 10, st);
        TECopy(st);
        CHECK(GetScrap(0, FOUR_CC('s', 't', 'y', 'l'), NULL) == 2 + kScrpSTElementSize, "TECopy puts 'styl' on the scrap");
        TESetSelect(100, 100, st);
        int len0 = (int16_t)rd16(deref(st) + teLength);
        TEStylePaste(st);
        TEGetStyle((int16_t)(len0 + 1), &ts, &lh, &fa, st);
        CHECK((int16_t)rd16(deref(st) + teLength) == len0 + 3 && ts.tsSize == 24, "TEStylePaste keeps the size");
        TESetSelect(0, 1, st);
        Handle sh = TEGetStyleScrapHandle(st);
        CHECK(sh && (int16_t)rd16(deref(sh)) == 1 && rd16(deref(sh) + 2 + scrpColor) == 0xffff, "TEGetStyleScrapHandle");
        TESetSelect(0, 0, st);
        TEStyleInsert("ab", 2, sh, st);
        TEGetStyle(1, &ts, &lh, &fa, st);
        CHECK(ts.tsColor.red == 0xffff && sel_start(st) == 2, "TEStyleInsert uses the scrap's styles");
        TEUseStyleScrap(4, 6, sh, false, st);
        TEGetStyle(5, &ts, &lh, &fa, st);
        CHECK(ts.tsColor.red == 0xffff, "TEUseStyleScrap");
        DisposeHandle(sh);

        /* replace size 24 with 10 everywhere selected */
        TESetSelect(0, 100, st);
        TextStyle s24 = { .tsSize = 24 }, s10 = { .tsSize = 10 };
        TEReplaceStyle(doSize, &s24, &s10, false, st);
        TEGetStyle(10, &ts, &lh, &fa, st);
        CHECK(ts.tsSize == 10, "TEReplaceStyle: %d", ts.tsSize);
        TEDelete(st);
        sr = deref(TEGetStyleHandle(st));
        CHECK((int16_t)rd16(deref(st) + teLength) == 0 && (int16_t)rd16(sr + tsNRuns) == 1, "deleting everything leaves one run");
        TEDispose(st);
    }

    /* ---- Dialog Manager: the New Folder dialog ---- */
    uint32_t *before = snapshot();
    DialogPtr d = GetNewDialog(-16300, 0, kFirstWindowOfClass);
    CHECK(d && (int16_t)rd16(d + wWindowKind) == dialogKind && CountDITL(d) == 4 && FrontWindow() == d, "GetNewDialog(-16300), New Folder");
    int16_t t;
    Handle h;
    Rect r;
    GetDialogItem(d, 1, &t, &h, &r);
    uint8_t title[256];
    GetControlTitle(h, title);
    CHECK(t == ctrlItem + btnCtrl && title[0] == 6 && !memcmp(title + 1, "Create", 6), "item 1: the Create button");
    GetDialogItem(d, 3, &t, &h, &r);
    CHECK(t == (statText | itemDisable), "item 3: disabled static text");
    GetDialogItem(d, 4, &t, &h, &r);
    uint8_t txt[256];
    GetDialogItemText(h, txt);
    CHECK(t == editText && txt[0] == 15 && !memcmp(txt + 1, "untitled folder", 15), "item 4: edit text");
    TEHandle dte = rd32(d + dTextH);
    CHECK(dte && (int16_t)rd16(d + dEditField) == 3 && rd32(deref(dte) + teHText) == h && sel_start(dte) == 0 && sel_end(dte) == 15,
          "edit field current, its text all selected, its handle shared with TextEdit");
    settle();                               /* draws the dialog */
    Rect dc, b1;
    wm_content_rect(d, &dc);
    GetDialogItem(d, 1, &t, &h, &b1);
    CHECK(px(dc.left + (b1.left + b1.right) / 2, dc.top + b1.top - 3) == 0x000000, "default ring around Create");
    CHECK(px(dc.left + 5, dc.top + 5) == 0xdddddd, "Platinum gray background");
    CHECK(px(dc.left + r.right - 2, dc.top + r.bottom - 2) == 0xffffff, "edit field is white inside: %06x",
          px(dc.left + r.right - 2, dc.top + r.bottom - 2));

    /* type a name, then Return */
    SetDialogCancelItem(d, 2);
    run((struct step[]){ { KEY, 'P', 0 }, { KEY, 'i', 0 }, { KEY, 'x', 0 }, { KEY, '\r', 0 } }, 4);
    int16_t item = modal_until_button();
    GetDialogItem(d, 4, &t, &h, &r);
    GetDialogItemText(h, txt);
    CHECK(item == 1, "Return chooses the default item: %d", item);
    CHECK(txt[0] == 3 && !memcmp(txt + 1, "Pix", 3), "typing replaced the selected text: \"%.*s\"", txt[0], txt + 1);
    /* Escape: the cancel item */
    run((struct step[]){ { KEY, 0x1b, 0 } }, 1);
    ModalDialog(NULL, &item);
    CHECK(item == 2, "Escape chooses the cancel item: %d", item);
    /* a click on Cancel */
    Rect b2;
    GetDialogItem(d, 2, &t, &h, &b2);
    int cx = dc.left + (b2.left + b2.right) / 2, cy = dc.top + (b2.top + b2.bottom) / 2;
    run((struct step[]){ { DOWN, cx, cy }, { UP, cx, cy } }, 2);
    ModalDialog(NULL, &item);
    CHECK(item == 2, "clicking Cancel: %d", item);
    /* a click outside the dialog only beeps */
    run((struct step[]){ { DOWN, 5, 470 }, { UP, 5, 470 }, { KEY, '\r', 0 } }, 3);
    ModalDialog(NULL, &item);
    CHECK(item == 1, "a click outside is ignored: %d", item);
    /* disabled default button: Return does nothing, Escape still works */
    GetDialogItem(d, 1, &t, &h, &r);
    HiliteControl(h, kControlInactivePart);
    run((struct step[]){ { KEY, '\r', 0 }, { KEY, 0x1b, 0 } }, 2);
    item = modal_until_button();
    CHECK(item == 2, "inactive default button is not chosen: %d", item);
    HiliteControl(h, 0);

    /* SetDialogItemText and SelectDialogItemText */
    GetDialogItem(d, 4, &t, &h, &r);
    SetDialogItemText(h, (const uint8_t *)"\x06" "Photos");
    text_is(dte, "Photos", "SetDialogItemText on the current field");
    SelectDialogItemText(d, 4, 0, 3);
    CHECK(sel_start(dte) == 0 && sel_end(dte) == 3, "SelectDialogItemText");

    /* hiding items */
    GetDialogItem(d, 3, &t, &h, &r);
    Point in3 = { (int16_t)(r.top + 2), (int16_t)(r.left + 2) };
    CHECK(FindDialogItem(d, in3) == 2, "FindDialogItem: 0-based");
    HideDialogItem(d, 3);
    GetDialogItem(d, 3, &t, &h, &r);
    CHECK(r.left >= 16384 && FindDialogItem(d, in3) == -1, "HideDialogItem moves it away");
    ShowDialogItem(d, 3);
    CHECK(FindDialogItem(d, in3) == 2, "ShowDialogItem");
    DisposeDialog(d);
    settle();
    CHECK(differences(before) == 0, "screen restored after the dialog: %d pixels differ", differences(before));

    /* ---- two edit fields and Tab ---- */
    static const uint8_t items2[] = {
        0, 2,                                                       /* 3 items */
        0, 0, 0, 0, 0, 60, 0, 120, 0, 80, 0, 200, ctrlItem, 2, 'O', 'K',
        0, 0, 0, 0, 0, 10, 0, 10, 0, 26, 0, 150, editText, 3, 'o', 'n', 'e', 0,
        0, 0, 0, 0, 0, 34, 0, 10, 0, 50, 0, 150, editText, 3, 't', 'w', 'o', 0,
    };
    Rect db = { 100, 100, 200, 320 };
    DialogPtr d2 = NewDialog(0, &db, (const uint8_t *)"", true, dBoxProc, kFirstWindowOfClass, false, 0,
                             NewHandleFrom(items2, sizeof items2));
    settle();
    TEHandle t2 = rd32(d2 + dTextH);
    CHECK((int16_t)rd16(d2 + dEditField) == 1, "first edit field current");
    run((struct step[]){ { KEY, '\t', 0 }, { KEY, 'Z', 0 }, { KEY, '\r', 0 } }, 3);
    item = modal_until_button();
    Handle h2, h3;
    GetDialogItem(d2, 2, &t, &h2, &r);
    GetDialogItem(d2, 3, &t, &h3, &r);
    uint8_t s2[256], s3[256];
    GetDialogItemText(h2, s2);
    GetDialogItemText(h3, s3);
    CHECK((int16_t)rd16(d2 + dEditField) == 2 && s2[0] == 3 && !memcmp(s2 + 1, "one", 3) && s3[0] == 1 && s3[1] == 'Z',
          "Tab selects the next field: \"%.*s\" \"%.*s\"", s2[0], s2 + 1, s3[0], s3 + 1);
    CHECK(rd32(deref(t2) + teHText) == h3, "TextEdit now edits the second field's handle");
    DisposeDialog(d2);
    settle();

    /* ---- alerts ---- */
    before = snapshot();
    ParamText((const uint8_t *)"\x15" "Something went wrong.", NULL, NULL, NULL);
    alert_text = (Rect){ 10, 74, 80, 384 };
    filter_calls = 0;
    int16_t a = StopAlert(-16298, look_at_alert);
    CHECK(a == 1 && filter_calls > 0, "StopAlert returns the filter's item");
    CHECK(saw_icon, "stop icon drawn");
    CHECK(saw_text, "ParamText substituted into the message");
    settle();
    CHECK(differences(before) == 0, "screen restored after the alert: %d pixels differ", differences(before));
    CHECK(FrontWindow() == w, "the window is in front again");
    run((struct step[]){ { KEY, '\r', 0 } }, 1);
    CHECK(CautionAlert(-16299, NULL) == 1, "Return: Shut Down");
    run((struct step[]){ { KEY, 0x1b, 0 } }, 1);
    CHECK(CautionAlert(-16299, NULL) == 2, "Escape: Cancel (found by its title)");
    run((struct step[]){ { KEY, 0x1b, 0 } }, 1);
    CHECK(NoteAlert(-16298, NULL) == 1, "Escape on a one-button alert");
    CHECK(Alert(999, NULL) == -1, "missing 'ALRT'");

    if (fails) {
        printf("dialogs: %d check(s) failed\n", fails);
        return 1;
    }
    printf("dialogs: all checks passed\n");
    return 0;
}
