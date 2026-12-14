/*
 * Swatches - a small classic Mac application, original, written for
 * Ninefold to try 68k definition procedures compiled with Retro68 and its
 * open Multiversal Interfaces (no Apple code).
 *
 * The Colour menu is drawn by this application's own menu definition (a
 * grid of colour swatches, SwatchMDEF), and the brightness slider by its
 * own control definition (SliderCDEF). Both are compiled into the
 * application; a 10-byte 'MDEF' and 'CDEF' stub in swatches.r jumps to
 * them, so GetMenu and NewControl find them the way they find any 68k
 * definition. Drag the slider's knob, or click either side of it.
 * File > Quit or Command-Q quits.
 */
#include <Quickdraw.h>
#include <Windows.h>
#include <Menus.h>
#include <Dialogs.h>                     /* Multiversal declares the Control Manager here */
#include <Events.h>
#include <Fonts.h>
#include <TextEdit.h>
#include <Resources.h>
#include <TextUtils.h>
#include <ToolUtils.h>
#include <string.h>

#define P(s) ((ConstStr255Param)(s))      /* a "\p..." literal as a Str255 */

enum { kAppleMenu = 128, kFileMenu = 129, kColourMenu = 130, kQuitItem = 1 };
enum { kStubID = 128 };                   /* the 'MDEF' and 'CDEF' stubs */
enum { kColours = 8, kCols = 4, kSwatch = 24, kGap = 6 };
enum { kKnob = 14 };

static const RGBColor kColour[kColours] = {
    { 0xDDDD, 0x2222, 0x2222 }, { 0xFFFF, 0x8888, 0x0000 }, { 0xEEEE, 0xCCCC, 0x1111 },
    { 0x2222, 0xAAAA, 0x3333 }, { 0x1111, 0xAAAA, 0xBBBB }, { 0x2222, 0x4444, 0xCCCC },
    { 0x8888, 0x3333, 0xBBBB }, { 0x7777, 0x5555, 0x3333 },
};
static const RGBColor kBlack = { 0, 0, 0 }, kWhite = { 0xFFFF, 0xFFFF, 0xFFFF };
static const RGBColor kTrack = { 0xBBBB, 0xBBBB, 0xBBBB }, kPressed = { 0x6666, 0x6666, 0x6666 };

/* RGBForeColor with a constant colour (Multiversal's takes a non-const pointer) */
static void fore(const RGBColor *c)
{
    RGBColor t = *c;
    RGBForeColor(&t);
}

static WindowPtr win;
static ControlHandle slider;
static short colour = 6;                  /* menu item, 1-based */
static Boolean quitting;

/* ---- the menu definition: a grid of swatches ---- */
static void swatch_rect(const Rect *menu, short item, Rect *r)
{
    short i = (short)(item - 1);
    r->left = (short)(menu->left + kGap + (i % kCols) * (kSwatch + kGap));
    r->top = (short)(menu->top + kGap + (i / kCols) * (kSwatch + kGap));
    r->right = (short)(r->left + kSwatch);
    r->bottom = (short)(r->top + kSwatch);
}

static void draw_swatch(const Rect *menu, short item, Boolean hilited)
{
    Rect r, ring;
    swatch_rect(menu, item, &r);
    ring = r;
    InsetRect(&ring, -3, -3);
    PenSize(2, 2);
    fore(hilited ? &kBlack : &kWhite);
    FrameRect(&ring);
    PenSize(1, 1);
    fore(&kColour[item - 1]);
    PaintRect(&r);
    fore(&kBlack);
    FrameRect(&r);
}

static pascal void SwatchMDEF(short message, MenuHandle menu, Rect *menuRect, Point hit, short *whichItem)
{
    short rows = (kColours + kCols - 1) / kCols, item = 0;
    switch (message) {
    case mSizeMsg:
        (**menu).menuWidth = kGap + kCols * (kSwatch + kGap);
        (**menu).menuHeight = (short)(kGap + rows * (kSwatch + kGap));
        break;
    case mDrawMsg:
        for (short i = 1; i <= kColours; i++)
            draw_swatch(menuRect, i, false);
        break;
    case mChooseMsg:
        for (short i = 1; i <= kColours; i++) {
            Rect r;
            swatch_rect(menuRect, i, &r);
            if (PtInRect(hit, &r))
                item = i;
        }
        if (item != *whichItem) {
            if (*whichItem > 0)
                draw_swatch(menuRect, *whichItem, false);
            if (item)
                draw_swatch(menuRect, item, true);
            *whichItem = item;
        }
        break;
    }
}

/* ---- the control definition: a slider with a round knob ---- */
static short span(ControlHandle c)
{
    return (short)((**c).contrlRect.right - (**c).contrlRect.left - kKnob);
}

static void knob_rect(ControlHandle c, Rect *k)
{
    const Rect *r = &(**c).contrlRect;
    short min = (**c).contrlMin, max = (**c).contrlMax, v = (**c).contrlValue;
    short x = (short)(r->left + (max > min ? (long)(v - min) * span(c) / (max - min) : 0));
    short mid = (short)((r->top + r->bottom) / 2);
    SetRect(k, x, (short)(mid - kKnob / 2), (short)(x + kKnob), (short)(mid + kKnob / 2));
}

static void draw_slider(ControlHandle c)
{
    Rect r = (**c).contrlRect, t, k;
    Boolean inactive = (**c).contrlHilite == 255;
    EraseRect(&r);
    t = r;
    t.top = (short)((r.top + r.bottom) / 2 - 2);
    t.bottom = (short)(t.top + 4);
    InsetRect(&t, kKnob / 2, 0);
    fore(&kTrack);
    PaintRect(&t);
    fore(&kBlack);
    FrameRect(&t);
    if (inactive)
        return;                           /* an inactive slider shows no knob */
    knob_rect(c, &k);
    fore((**c).contrlHilite == inThumb ? &kPressed : &kWhite);
    PaintOval(&k);
    fore(&kBlack);
    FrameOval(&k);
}

static pascal long SliderCDEF(short varCode, ControlHandle c, short message, long param)
{
    (void)varCode;
    switch (message) {
    case drawCntl:
        if ((**c).contrlVis)
            draw_slider(c);
        return 0;
    case testCntl: {
        Point p;
        Rect k;
        p.v = HiWord(param);
        p.h = LoWord(param);
        if ((**c).contrlHilite == 255 || !PtInRect(p, &(**c).contrlRect))
            return 0;
        knob_rect(c, &k);
        if (PtInRect(p, &k))
            return inThumb;
        return p.h < k.left ? inPageUp : inPageDown;
    }
    case calcCRgns: {
        RgnHandle rgn = (RgnHandle)(param & 0x7FFFFFFF);
        Rect k;
        if (param & 0x80000000) {         /* just the indicator */
            knob_rect(c, &k);
            RectRgn(rgn, &k);
        } else {
            RectRgn(rgn, &(**c).contrlRect);
        }
        return 0;
    }
    case thumbCntl: {
        /* param: limitRect, slopRect, axis; the pointer starts at limitRect's top left */
        struct { Rect limit, slop; short axis; } *t = (void *)param;
        Rect k;
        short grab;
        knob_rect(c, &k);
        grab = (short)(t->limit.left - k.left);
        SetRect(&t->limit, (short)((**c).contrlRect.left + grab), -16000,
                (short)((**c).contrlRect.left + span(c) + grab + 1), 16000);
        SetRect(&t->slop, -16000, -16000, 16000, 16000);
        t->axis = hAxisOnly;
        return 0;
    }
    case posCntl: {                       /* the indicator was dragged LoWord(param) across */
        Rect k;
        short min = (**c).contrlMin, max = (**c).contrlMax, s = span(c), x, v;
        knob_rect(c, &k);
        x = (short)(k.left + LoWord(param) - (**c).contrlRect.left);
        v = (short)(min + (s > 0 ? ((long)x * (max - min) + s / 2) / s : 0));
        (**c).contrlValue = v < min ? min : v > max ? max : v;
        draw_slider(c);
        return 0;
    }
    }
    return 0;
}

/* Point a 10-byte stub (move.l L1(pc),-(sp); rts; L1: dc.l proc) at proc. */
static void install_stub(ResType type, void *proc)
{
    Handle h = GetResource(type, kStubID);
    if (!h)
        return;
    HLock(h);
    BlockMoveData(&proc, *h + 6, 4);
}

/* ---- drawing ---- */
static void sample_rect(Rect *r) { SetRect(r, 20, 20, 280, 120); }

static void draw_sample(void)
{
    Rect r;
    long v = GetControlValue(slider);
    RGBColor c = kColour[colour - 1];
    c.red = (unsigned short)(c.red * v / 100);
    c.green = (unsigned short)(c.green * v / 100);
    c.blue = (unsigned short)(c.blue * v / 100);
    sample_rect(&r);
    fore(&c);
    PaintRect(&r);
    fore(&kBlack);
    FrameRect(&r);

    Str255 s;
    Rect line;
    SetRect(&line, 20, 160, 280, 178);
    EraseRect(&line);
    NumToString(v, s);
    MoveTo(20, 174);
    DrawString(P("\pBrightness: "));
    DrawString(s);
    DrawString(P("\p%"));
}

static void draw_window(void)
{
    draw_sample();
    DrawControls(win);
}

/* ---- events ---- */
static void do_menu(long choice)
{
    short menu = (short)(choice >> 16), item = (short)choice;
    if (menu == kColourMenu && item >= 1 && item <= kColours) {
        colour = item;
        SetPort(win);
        draw_sample();
    } else if (menu == kFileMenu && item == kQuitItem) {
        quitting = true;
    }
    HiliteMenu(0);
}

static void do_content(EventRecord *e)
{
    Point p = e->where;
    ControlHandle c;
    GlobalToLocal(&p);
    short part = FindControl(p, win, &c);
    if (!part || c != slider)
        return;
    part = TrackControl(c, p, NULL);
    if (part == inPageUp || part == inPageDown)
        SetControlValue(c, (short)(GetControlValue(c) + (part == inPageUp ? -10 : 10)));
    if (part)
        draw_sample();
}

int main(void)
{
    InitGraf(&qd.thePort);
    InitFonts();
    InitWindows();
    InitMenus();
    TEInit();
    InitDialogs(NULL);
    InitCursor();

    /* the stubs must point at the definitions before anything uses them */
    install_stub('MDEF', (void *)SwatchMDEF);
    install_stub('CDEF', (void *)SliderCDEF);

    MenuHandle apple = NewMenu(kAppleMenu, P("\p\x14"));
    AppendMenu(apple, P("\pAbout Swatches"));
    InsertMenu(apple, 0);
    MenuHandle file = NewMenu(kFileMenu, P("\pFile"));
    AppendMenu(file, P("\pQuit/Q"));
    InsertMenu(file, 0);
    InsertMenu(GetMenu(kColourMenu), 0);  /* its 'MENU' names MDEF 128 */
    DrawMenuBar();

    Rect wr = { 70, 80, 70 + 200, 80 + 300 };
    win = NewCWindow(NULL, &wr, P("\pSwatches"), true, noGrowDocProc, (WindowPtr)-1, true, 0);
    SetPort(win);
    TextFont(systemFont);
    TextSize(12);
    Rect sr = { 128, 20, 128 + 20, 280 };
    slider = NewControl(win, &sr, P("\p"), true, 80, 0, 100, kStubID * 16, 0);

    while (!quitting) {
        EventRecord e;
        WindowPtr w;
        if (!WaitNextEvent(everyEvent, &e, 30, NULL))
            continue;
        switch (e.what) {
        case mouseDown:
            switch (FindWindow(e.where, &w)) {
            case inMenuBar:
                do_menu(MenuSelect(e.where));
                break;
            case inDrag:
                DragWindow(w, e.where, &qd.screenBits.bounds);
                break;
            case inGoAway:
                if (TrackGoAway(w, e.where))
                    quitting = true;
                break;
            case inContent:
                if (w != FrontWindow())
                    SelectWindow(w);
                else
                    do_content(&e);
                break;
            }
            break;
        case keyDown:
            if (e.modifiers & cmdKey)
                do_menu(MenuKey((char)(e.message & charCodeMask)));
            break;
        case updateEvt:
            BeginUpdate((WindowPtr)e.message);
            draw_window();
            EndUpdate((WindowPtr)e.message);
            break;
        case activateEvt:
            HiliteControl(slider, (e.modifiers & activeFlag) ? 0 : 255);
            break;
        }
    }
    DisposeWindow(win);
    return 0;
}
