/* Host unit test for src/toolbox/windows.c:
 *
 *   test_windows ROM.rsrc System.rsrc
 *
 * Windows paint their content in their own colour only in response to
 * update events (BeginUpdate/EndUpdate), as applications do. After every
 * operation the screen is compared with a model: each pixel shows the
 * front-most window whose structure covers it (its content colour inside
 * the content area, a frame colour elsewhere) or the desktop colour. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "toolbox/windows.h"
#include "toolbox/menus.h"
#include "toolbox/qdint.h"
#include "toolbox/fonts.h"

void *kmalloc(size_t n) { return malloc(n); }
void kfree(void *p) { free(p); }

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static uint64_t clock_us;
static uint64_t fake_now(void) { return clock_us; }

enum { MOVE, DOWN, UP };
struct step { int what, a, b; };
static struct step script[16];
static int nscript, pos;
static void run(const struct step *s, int n) { memcpy(script, s, sizeof *s * (size_t)n); nscript = n; pos = 0; }
static void fake_wait(uint64_t timeout)
{
    clock_us += timeout;
    if (!timeout || pos >= nscript)
        return;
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
#define DESK 0x123456
static Ptr screen;
static uint32_t px(int x, int y)
{
    uint32_t a = screen + (uint32_t)(y * SW + x) * 4;
    return (uint32_t)rd8(a + 1) << 16 | (uint32_t)rd8(a + 2) << 8 | rd8(a + 3);
}

static void paint_desk(RgnHandle r)
{
    GrafPtr save, wm;
    GetPort(&save);
    GetWMgrPort(&wm);
    SetPort(wm);
    RGBColor c = { 0x1212, 0x3434, 0x5656 };
    RGBForeColor(&c);
    PaintRgn(r);
    SetPort(save);
}

#define MAXW 8
static WindowPtr wins[MAXW];
static uint32_t colors[MAXW] = { 0xcc0000, 0x00aa00, 0x0000cc, 0xaaaa00, 0x00aaaa, 0xaa00aa, 0x884400, 0x448800 };
static int nwin;

static uint32_t color_of(WindowPtr w)
{
    for (int i = 0; i < nwin; i++)
        if (wins[i] == w)
            return colors[i];
    return 0x777777;
}

static int activations[16][2], nact;

/* Handle events until none are left, like an application's event loop. */
static void settle(void)
{
    EventRecord e;
    for (int guard = 0; guard < 100 && GetNextEvent(everyEvent, &e); guard++) {
        if (e.what == updateEvt) {
            WindowPtr w = e.message;
            GrafPtr save;
            GetPort(&save);
            SetPort(w);
            BeginUpdate(w);
            uint32_t c = color_of(w);
            RGBColor rc = { (uint16_t)((c >> 16) * 0x101), (uint16_t)((c >> 8 & 0xff) * 0x101), (uint16_t)((c & 0xff) * 0x101) };
            RGBForeColor(&rc);
            Rect pr;
            GetPortRect(&pr);
            PaintRect(&pr);
            EndUpdate(w);
            SetPort(save);
        } else if (e.what == activateEvt && nact < 16) {
            activations[nact][0] = (int)e.message;
            activations[nact++][1] = e.modifiers & activeFlag;
        }
    }
}

static bool is_content_color(uint32_t c)
{
    for (int i = 0; i < MAXW; i++)
        if (c == colors[i])
            return true;
    return false;
}

/* ownership map: painted back to front from the regions */
static int owner[SH][SW];                   /* 0 desk, else 1 + window index; negative: content */
static int paint_id;
static void mark(const Rect *r, void *ctx)
{
    (void)ctx;
    for (int y = MAX(r->top, 0); y < MIN(r->bottom, SH); y++)
        for (int x = MAX(r->left, 0); x < MIN(r->right, SW); x++)
            owner[y][x] = paint_id;
}

/* compare the screen with the model; returns true if it matches */
static bool model(const char *what)
{
    WindowPtr order[32];
    int n = 0;
    for (WindowPtr w = wm_first_window(); w && n < 32; w = GetNextWindow(w))
        order[n++] = w;
    memset(owner, 0, sizeof owner);
    for (int i = n - 1; i >= 0; i--) {
        if (!rd8(order[i] + wVisible))
            continue;
        int k = 0;
        while (k < nwin && wins[k] != order[i]) k++;
        paint_id = k + 1;
        qd_rgn_rects(rd32(order[i] + wStrucRgn), mark, NULL);
        paint_id = -(k + 1);
        qd_rgn_rects(rd32(order[i] + wContRgn), mark, NULL);
    }
    for (int y = 0; y < SH; y++)
        for (int x = 0; x < SW; x++) {
            uint32_t got = px(x, y);
            int o = owner[y][x];
            if (y < kMenuBarHeight) {
                if (got != 0) { CHECK(0, "%s: drew into the menu bar at %d,%d", what, x, y); return false; }
            } else if (o == 0) {
                if (got != DESK) { CHECK(0, "%s: desktop pixel %d,%d is %06x", what, x, y, got); return false; }
            } else if (o < 0) {
                uint32_t want = -o - 1 < nwin ? colors[-o - 1] : 0x777777;
                if (got != want) { CHECK(0, "%s: content pixel %d,%d is %06x, want %06x", what, x, y, got, want); return false; }
            } else if (got == DESK || is_content_color(got)) {
                CHECK(0, "%s: frame pixel %d,%d is %06x", what, x, y, got);
                return false;
            }
        }
    return true;
}

static WindowPtr add(int l, int t, int r, int b, int proc)
{
    uint8_t title[32];
    char n[24];
    snprintf(n, sizeof n, "Window %d", nwin + 1);
    c2pstr_copy(title, n);
    Rect bounds = { (int16_t)t, (int16_t)l, (int16_t)b, (int16_t)r };
    WindowPtr w = NewCWindow(0, &bounds, title, true, (int16_t)proc, kFirstWindowOfClass, true, nwin);
    wins[nwin++] = w;
    return w;
}

static Rect content(WindowPtr w) { Rect r; wm_content_rect(w, &r); return r; }

WindowPtr test_owned[3];
int owner_of_test(WindowPtr w) { return w == test_owned[1] ? 2 : w == test_owned[0] || w == test_owned[2] ? 1 : 0; }

static const uint8_t *outline_under;
static int outline_calls, outline_n, outline_most, outline_drawn;
static bool fake_outline(const Rect *r, int n)
{
    (void)r;
    outline_calls++;
    outline_n = n;
    outline_most = MAX(outline_most, n);
    outline_drawn += memcmp(outline_under, G(screen), SW * SH * 4) != 0;
    return true;
}

int main(int argc, char **argv)
{
    if (argc < 3) { printf("usage: test_windows ROM.rsrc System.rsrc\n"); return 2; }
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
    wm_hooks.paint_desk = paint_desk;
    InitWindows();
    CHECK(model("InitWindows"), "desktop painted");

    /* three overlapping windows */
    WindowPtr a = add(100, 100, 300, 250, zoomDocProc);
    WindowPtr b = add(200, 150, 400, 350, documentProc);
    WindowPtr c = add(300, 50, 500, 200, noGrowDocProc);
    settle();
    CHECK(model("three windows"), "three windows");
    CHECK(FrontWindow() == c && rd8(c + wHilited) && !rd8(a + wHilited) && !rd8(b + wHilited), "newest is active");

    /* activation: deactivate the old front first, then activate */
    nact = 0;
    SelectWindow(a);
    settle();
    CHECK(model("SelectWindow"), "SelectWindow");
    CHECK(nact == 2 && activations[0][0] == (int)c && !activations[0][1] && activations[1][0] == (int)a && activations[1][1],
          "deactivate C, activate A (%d events)", nact);

    /* FindWindow */
    WindowPtr hw;
    Rect ac = content(a);
    CHECK(FindWindow((Point){ 5, 50 }, &hw) == inMenuBar, "menu bar");
    CHECK(FindWindow((Point){ (int16_t)(ac.top + 10), (int16_t)(ac.left + 10) }, &hw) == inContent && hw == a, "content");
    CHECK(FindWindow((Point){ (int16_t)(ac.top - 10), (int16_t)(ac.left + 60) }, &hw) == inDrag && hw == a, "title bar");
    CHECK(FindWindow((Point){ (int16_t)(ac.top - 12), (int16_t)(ac.left + 7) }, &hw) == inGoAway, "close box");
    CHECK(FindWindow((Point){ (int16_t)(ac.top - 12), (int16_t)(ac.right - 27) }, &hw) == inZoomOut, "zoom box");
    CHECK(FindWindow((Point){ (int16_t)(ac.top - 12), (int16_t)(ac.right - 10) }, &hw) == inCollapseBox, "collapse box");
    CHECK(FindWindow((Point){ (int16_t)(ac.bottom - 5), (int16_t)(ac.right - 5) }, &hw) == inGrow, "grow box");
    CHECK(FindWindow((Point){ 470, 630 }, &hw) == inDesk && !hw, "desk");
    Rect cc = content(c);
    CHECK(FindWindow((Point){ (int16_t)(cc.top - 12), (int16_t)(cc.left + 7) }, &hw) == inDrag && hw == c,
          "an inactive window's close box is just title bar");

    /* moving: the front window, and one behind */
    MoveWindow(a, 140, 160, false);
    settle();
    CHECK(model("MoveWindow front"), "move front");
    MoveWindow(c, 20, 60, false);
    settle();
    CHECK(model("MoveWindow behind"), "move behind");
    MoveWindow(b, -100, 300, false);
    settle();
    CHECK(model("MoveWindow off screen"), "partly off screen");

    /* hide, show, send behind */
    HideWindow(a);
    settle();
    CHECK(model("HideWindow") && FrontWindow() == c && rd8(c + wHilited), "hide: next window becomes active");
    ShowWindow(a);
    settle();
    CHECK(model("ShowWindow") && FrontWindow() == a, "show");
    SendBehind(a, 0);
    settle();
    CHECK(model("SendBehind") && FrontWindow() != a && !rd8(a + wHilited), "send behind");

    /* size, collapse, zoom */
    SelectWindow(b);
    SizeWindow(b, 300, 250, true);
    settle();
    CHECK(model("SizeWindow"), "size");
    CollapseWindow(b, true);
    settle();
    CHECK(model("CollapseWindow") && IsWindowCollapsed(b), "collapse");
    CollapseWindow(b, false);
    settle();
    CHECK(model("expand"), "expand");
    SelectWindow(a);
    ZoomWindow(a, inZoomOut, false);
    settle();
    Rect zr = content(a);
    CHECK(model("ZoomWindow out") && zr.right - zr.left > 500, "zoomed out to %d wide", zr.right - zr.left);
    ac = content(a);
    CHECK(FindWindow((Point){ (int16_t)(ac.top - 12), (int16_t)(ac.right - 27) }, &hw) == inZoomIn, "now zoom in");
    ZoomWindow(a, inZoomIn, false);
    settle();
    CHECK(model("ZoomWindow in") && EqualRect(&(Rect){ 160, 140, 310, 340 }, &(Rect){ content(a).top, content(a).left, content(a).bottom, content(a).right }),
          "zoomed back");

    /* DragWindow: press on the title bar, move, release */
    ac = content(a);
    Point start = { (int16_t)(ac.top - 10), (int16_t)(ac.left + 80) };
    em_input_mouse_to(start.h, start.v);
    em_input_button(true, 0);
    EventRecord e;
    GetNextEvent(mDownMask, &e);
    run((struct step[]){ { MOVE, start.h + 20, start.v + 10 }, { MOVE, start.h + 40, start.v + 30 }, { UP, start.h + 40, start.v + 30 } }, 3);
    Rect lim = { 20, 0, SH, SW };
    DragWindow(a, start, &lim);
    settle();
    Rect na = content(a);
    CHECK(na.left == ac.left + 40 && na.top == ac.top + 30, "dragged by 40,30: now %d,%d", na.left - ac.left, na.top - ac.top);
    CHECK(model("DragWindow"), "drag");

    /* the same with the outline shown above the picture (1.3.1): nothing of it is ever drawn there */
    static uint8_t was[SW * SH * 4];
    ac = content(a);
    start = (Point){ (int16_t)(ac.top - 10), (int16_t)(ac.left + 80) };
    em_input_mouse_to(start.h, start.v);
    em_input_button(true, 0);
    GetNextEvent(mDownMask, &e);
    memcpy(was, G(screen), sizeof was);
    outline_under = was;
    wm_hooks.outline = fake_outline;
    run((struct step[]){ { MOVE, start.h - 20, start.v - 10 }, { MOVE, start.h - 40, start.v - 30 }, { UP, start.h - 40, start.v - 30 } }, 3);
    int32_t off = DragGrayRgn(rd32(a + wStrucRgn), start, &lim, &lim, 0);
    CHECK((int16_t)(off & 0xffff) == -40 && off >> 16 == -30, "dragged by %d,%d", (int16_t)(off & 0xffff), off >> 16);
    CHECK(outline_calls >= 6 && !outline_n && !outline_drawn, "%d outlines, %d boxes left, drawn into the picture %d times", outline_calls, outline_n, outline_drawn);
    CHECK(outline_most >= 4 && !memcmp(was, G(screen), sizeof was), "the picture is as it was (%d boxes)", outline_most);
    wm_hooks.outline = NULL;

    /* TrackGoAway: release inside, then outside */
    na = content(a);
    Point cb = { (int16_t)(na.top - 12), (int16_t)(na.left + 7) };
    em_input_mouse_to(cb.h, cb.v);
    em_input_button(true, 0);
    GetNextEvent(mDownMask, &e);
    run((struct step[]){ { UP, cb.h, cb.v } }, 1);
    CHECK(TrackGoAway(a, cb), "release in the close box");
    em_input_button(true, 0);
    GetNextEvent(mDownMask, &e);
    run((struct step[]){ { MOVE, cb.h + 30, cb.v }, { UP, cb.h + 30, cb.v } }, 2);
    CHECK(!TrackGoAway(a, cb), "release outside");
    settle();
    CHECK(model("TrackGoAway"), "close box redrawn");

    /* GrowWindow */
    Point gp = { (int16_t)(na.bottom - 5), (int16_t)(na.right - 5) };
    em_input_mouse_to(gp.h, gp.v);
    em_input_button(true, 0);
    GetNextEvent(mDownMask, &e);
    run((struct step[]){ { MOVE, gp.h + 50, gp.v + 20 }, { UP, gp.h + 50, gp.v + 20 } }, 2);
    Rect sizes = { 80, 80, 1000, 1000 };
    int32_t ns = GrowWindow(a, gp, &sizes);
    int ow = na.right - na.left, oh = na.bottom - na.top;
    CHECK((ns & 0xffff) == ow + 50 && (ns >> 16) == oh + 20, "GrowWindow %dx%d", (int)(ns & 0xffff), (int)(ns >> 16));
    SizeWindow(a, (int16_t)(ns & 0xffff), (int16_t)(ns >> 16), true);
    settle();
    CHECK(model("grown"), "grow");

    /* update regions */
    settle();
    SetPort(a);
    InvalRect(&(Rect){ 10, 10, 30, 40 });
    CHECK(CheckUpdate(&e) && e.message == a, "InvalRect makes an update event");
    RgnHandle u = rd32(a + wUpdateRgn);
    Rect ub;
    GetRegionBounds(u, &ub);
    na = content(a);
    CHECK(ub.top == na.top + 10 && ub.left == na.left + 10 && ub.bottom == na.top + 30 && ub.right == na.left + 40, "global update region");
    ValidRect(&(Rect){ 0, 0, 100, 100 });
    CHECK(!CheckUpdate(&e), "ValidRect clears it");
    InvalRect(&(Rect){ 10, 10, 30, 40 });
    BeginUpdate(a);
    RgnHandle v = rd32(a + gpVisRgn);
    Rect vb;
    GetRegionBounds(v, &vb);
    CHECK(vb.top == 10 && vb.left == 10 && vb.bottom == 30 && vb.right == 40 && EmptyRgn(u), "BeginUpdate: visRgn is the update area");
    EndUpdate(a);
    GetRegionBounds(v, &vb);
    CHECK(vb.right - vb.left > 100, "EndUpdate restores visRgn");

    /* NewWindow / GetNewWindow make basic GrafPorts, as on a Mac (8f):
     * portBits.bounds places the port */
    WindowPtr bwin = NewWindow(0, &(Rect){ 100, 120, 200, 300 }, (const uint8_t *)"\x02" "bw", false, documentProc,
                               kFirstWindowOfClass, true, 0);
    Rect pb;
    rd_rect(bwin + gpPortBits + 6, &pb);
    CHECK(!qd_is_color_port(bwin) && pb.top == -100 && pb.left == -120 && content(bwin).top == 100 &&
          content(bwin).left == 120, "NewWindow: a basic GrafPort, portBits.bounds %d,%d", pb.top, pb.left);
    DisposeWindow(bwin);
    bwin = GetNewWindow(129, 0, kFirstWindowOfClass);
    CHECK(bwin && !qd_is_color_port(bwin), "GetNewWindow: a basic GrafPort");
    DisposeWindow(bwin);
    settle();

    /* each record's nextWindow is the next window of the same application
     * (0.73): two owners' windows, interleaved, created, reordered, disposed */
    {
        WindowPtr ow[3];
        wm_hooks.owner = owner_of_test;
        for (int i = 0; i < 3; i++)
            ow[i] = NewWindow(0, &(Rect){ (int16_t)(60 + 20 * i), 60, (int16_t)(160 + 20 * i), 260 },
                              (const uint8_t *)"\x01" "o", false, documentProc, kFirstWindowOfClass, true, 0);
        memcpy(test_owned, ow, sizeof ow);
        wm_relink();                    /* the owners are known now */
        /* front to back: ow[2] (owner 1), ow[1] (owner 2), ow[0] (owner 1) */
        CHECK(GetNextWindow(ow[2]) == ow[0] && GetNextWindow(ow[1]) == 0 && GetNextWindow(ow[0]) == 0 &&
              wm_next_window(ow[2]) == ow[1], "nextWindow: the same owner's next window; the order of all kept apart");
        BringToFront(ow[0]);
        CHECK(GetNextWindow(ow[0]) == ow[2] && GetNextWindow(ow[2]) == 0 && GetNextWindow(ow[1]) == 0,
              "nextWindow after BringToFront");
        DisposeWindow(ow[2]);
        CHECK(GetNextWindow(ow[0]) == 0 && wm_next_window(ow[0]) == ow[1], "nextWindow after DisposeWindow");
        DisposeWindow(ow[0]);
        DisposeWindow(ow[1]);
        wm_hooks.owner = NULL;
        settle();
    }

    /* a window from a 'WIND' resource */
    WindowPtr r = GetNewCWindow(129, 0, kFirstWindowOfClass);
    uint8_t t[256];
    GetWTitle(r, t);
    Rect rc = content(r);
    CHECK(r && t[0] == 19 && !memcmp(t + 1, "About This Computer", 19) && GetWRefCon(r) == 1 && !rd8(r + wVisible) &&
          rc.top == 66 && rc.left == 250 && GetWVariant(r) == zoomNoGrow && qd_is_color_port(r), "GetNewCWindow(129)");
    DisposeWindow(r);
    settle();
    CHECK(model("after DisposeWindow of a hidden window"), "dispose hidden");

    /* random operations against the model */
    add(10, 300, 200, 460, zoomDocProc);
    add(400, 30, 630, 120, noGrowDocProc);
    add(250, 380, 600, 470, documentProc);
    srand(argc > 3 ? atoi(argv[3]) : 77);
    int ops = 0;
    for (int it = 0; it < 1500 && !fails; it++) {
        WindowPtr w = wins[rand() % nwin];
        int op = rand() % 9;
        bool was_visible = rd8(w + wVisible);
        WindowPtr behind = 0;
        switch (op) {
        case 0: SelectWindow(w); break;
        case 1: MoveWindow(w, (int16_t)(rand() % 600 - 80), (int16_t)(rand() % 440 + 22), rand() % 2); break;
        case 2: HideWindow(w); break;
        case 3: ShowWindow(w); break;
        case 4: behind = rand() % 2 ? 0 : wins[rand() % nwin]; SendBehind(w, behind); break;
        case 5: SizeWindow(w, (int16_t)(60 + rand() % 300), (int16_t)(40 + rand() % 250), true); break;
        case 6: CollapseWindow(w, !IsWindowCollapsed(w)); break;
        case 7: ZoomWindow(w, inZoomOut, false); ZoomWindow(w, inZoomIn, true); break;
        default: BringToFront(w); break;
        }
        settle();
        char what[40];
        snprintf(what, sizeof what, "random op %d (iteration %d)", op, it);
        model(what);
        /* BringToFront does not activate (Inside Macintosh); everything else keeps the front window active */
        static bool brought;
        bool changed_vis = (op == 2 || op == 3) && was_visible != (bool)rd8(w + wVisible);
        brought = op == 8 ? true : op == 0 || (op == 4 && behind != w) || changed_vis ? false : brought;
        CHECK(brought || FrontWindow() == 0 || rd8(FrontWindow() + wHilited), "%s: front window is highlighted", what);
        int hil = 0;
        for (int i = 0; i < nwin; i++)
            hil += rd8(wins[i] + wHilited);
        CHECK(hil == (FrontWindow() ? 1 : 0), "%s: %d highlighted windows", what, hil);
        ops++;
    }

    for (int i = 0; i < nwin; i++)
        DisposeWindow(wins[i]);
    settle();
    CHECK(model("all disposed"), "empty desktop again");
    void report(const char *m, uint32_t ad);
    CHECK(mm_check_zone(z, report) == 0, "zone ok");
    if (fails) { printf("windows: %d check(s) FAILED\n", fails); return 1; }
    printf("windows: %d random operations match the screen model; all checks passed\n", ops);
    return 0;
}

void report(const char *m, uint32_t ad) { printf("zone: %s at 0x%x\n", m, ad); }
