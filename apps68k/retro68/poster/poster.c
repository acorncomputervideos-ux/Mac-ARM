/*
 * Poster - a small classic Mac application, original, written for
 * Ninefold to try Colour QuickDraw's devices and offscreen worlds and the
 * Print Manager with a real compiler: Retro68 and its open Multiversal
 * Interfaces. It builds for the 68k and for the PowerPC.
 *
 * The window shows a poster: a sky drawn with RGB colours, a sun, a title,
 * and a tile of pixels made in an offscreen graphics world (NewGWorld,
 * written through GetPixBaseAddr, then CopyBits). Updates go through
 * DeviceLoop, as an application that cares about the screen's depth draws
 * them. Its own icon, top right, is a colour icon (GetCIcon, PlotCIcon).
 * The line at the bottom says what it found out about the main
 * device. File > Page Setup and File > Print print the poster (and a
 * second page of notes) the classic way: PrOpen, PrJobDialog, PrOpenDoc,
 * PrOpenPage ... PrCloseDoc, PrClose. On Ninefold that makes a PDF in the
 * Printouts folder on the card.
 *
 * It also takes desk accessories as an application of the time did: their
 * names are added to the Indigo menu (AppendResMenu 'DRVR') and open with
 * OpenDeskAcc; a click in an accessory's window (inSysWindow) goes to
 * SystemClick, the Edit menu to SystemEdit first, File > Close closes an
 * accessory's window with CloseDeskAcc, and SystemTask gives them time.
 */
#include <Multiverse.h>

#define P(s) ((ConstStr255Param)(s))

enum { kAppleMenu = 128, kFileMenu = 129, kEditMenu = 130 };
enum { kClose = 1, kPageSetup = 3, kPrint = 4, kQuit = 6 };
enum { TILE_W = 96, TILE_H = 64 };

static WindowPtr win;
static GWorldPtr tile;
static CIconHandle badge;                /* 'cicn' 128: the program's icon, in colour */
static THPrint print_rec;
static Str255 status;
static Boolean quitting;

/* ---- text ---- */
static void pcat(Str255 s, const char *c)
{
    while (*c && s[0] < 255)
        s[++s[0]] = (unsigned char)*c++;
}
static void pcat_int(Str255 s, long v)
{
    char d[12];
    int k = 0;
    if (v < 0) {
        pcat(s, "-");
        v = -v;
    }
    do {
        d[k++] = (char)('0' + v % 10);
        v /= 10;
    } while (v);
    while (k) {
        char c[2] = { d[--k], 0 };
        pcat(s, c);
    }
}

static void rgb(unsigned short r, unsigned short g, unsigned short b)
{
    RGBColor c;
    c.red = r, c.green = g, c.blue = b;
    RGBForeColor(&c);
}

/* ---- the offscreen tile: pixels written directly, 32 bits each ---- */
static void make_tile(void)
{
    Rect r;
    SetRect(&r, 0, 0, TILE_W, TILE_H);
    if (NewGWorld(&tile, 32, &r, NULL, NULL, 0) != noErr || !tile)
        return;
    PixMapHandle pm = GetGWorldPixMap(tile);
    if (!LockPixels(pm))
        return;
    long row = (**pm).rowBytes & 0x3FFF;
    unsigned char *base = (unsigned char *)GetPixBaseAddr(pm);
    for (int y = 0; y < TILE_H; y++) {
        unsigned long *p = (unsigned long *)(base + y * row);
        for (int x = 0; x < TILE_W; x++) {
            unsigned long red = (unsigned long)(x * 255 / (TILE_W - 1));
            unsigned long blue = (unsigned long)(y * 255 / (TILE_H - 1));
            unsigned long green = ((x / 8 + y / 8) & 1) ? 200 : 60;
            p[x] = red << 16 | green << 8 | blue;
        }
    }
    /* and QuickDraw drawing into it: a white ring */
    CGrafPtr save;
    GDHandle save_dev;
    GetGWorld(&save, &save_dev);
    SetGWorld((CGrafPtr)tile, NULL);
    rgb(0xFFFF, 0xFFFF, 0xFFFF);
    PenSize(3, 3);
    SetRect(&r, 30, 14, 66, 50);
    FrameOval(&r);
    PenNormal();
    SetGWorld(save, save_dev);
    UnlockPixels(pm);
}

/* ---- the poster, the same on the screen and on paper ---- */
static void draw_poster(const Rect *frame)
{
    short w = frame->right - frame->left, h = frame->bottom - frame->top;
    Rect r;
    for (int i = 0; i < 24; i++) {          /* the sky: dark blue to orange */
        long t = i * 65535L / 23;
        rgb((unsigned short)(0x1000 + t * 0xE000 / 65535), (unsigned short)(0x2000 + t * 0x7000 / 65535),
            (unsigned short)(0x7000 - t * 0x5000 / 65535));
        SetRect(&r, frame->left, frame->top + (short)(h * 2 / 3 * i / 24), frame->right,
                frame->top + (short)(h * 2 / 3 * (i + 1) / 24));
        PaintRect(&r);
    }
    rgb(0xFFFF, 0xD000, 0x2000);            /* the sun */
    SetRect(&r, frame->left + w / 2 - h / 6, frame->top + h / 3, frame->left + w / 2 + h / 6, frame->top + h * 2 / 3);
    PaintOval(&r);
    rgb(0x1800, 0x5000, 0x2800);            /* the hills */
    SetRect(&r, frame->left, frame->top + h * 2 / 3, frame->right, frame->bottom);
    PaintRect(&r);
    rgb(0x2400, 0x7000, 0x3000);
    SetRect(&r, frame->left - w / 4, frame->top + h * 3 / 5, frame->left + w / 2, frame->bottom + h / 4);
    PaintArc(&r, 270, 180);
    rgb(0xFFFF, 0xFFFF, 0xFFFF);            /* the title */
    TextFont(20);
    TextFace(bold);
    TextSize(24);
    MoveTo(frame->left + 16, frame->top + 36);
    DrawString(P("\pNinefold"));
    TextSize(12);
    TextFace(normal);
    MoveTo(frame->left + 18, frame->top + 54);
    DrawString(P("\pColour QuickDraw, printed"));
    if (tile) {                             /* the offscreen tile, bottom right */
        PixMapHandle pm = GetGWorldPixMap(tile);
        if (LockPixels(pm)) {
            Rect src, dst;
            SetRect(&src, 0, 0, TILE_W, TILE_H);
            SetRect(&dst, frame->right - TILE_W - 12, frame->bottom - TILE_H - 12, frame->right - 12, frame->bottom - 12);
            rgb(0, 0, 0);
            RGBColor white = { 0xFFFF, 0xFFFF, 0xFFFF };
            RGBBackColor(&white);
            CopyBits((BitMap *)*pm, &qd.thePort->portBits, &src, &dst, srcCopy, NULL);   /* the window, or the page */
            UnlockPixels(pm);
        }
    }
    if (badge) {                            /* the colour icon, top right, through its mask */
        SetRect(&r, frame->right - 44, frame->top + 12, frame->right - 12, frame->top + 44);
        PlotCIcon(&r, badge);
    }
    rgb(0, 0, 0);
    TextFont(0);
    TextSize(0);
}

static pascal void draw_device(short depth, short flags, GDHandle device, long data)
{
    (void)depth, (void)flags, (void)device, (void)data;
    Rect frame = win->portRect;
    frame.bottom -= 24;
    draw_poster(&frame);
    Rect line = win->portRect;
    line.top = line.bottom - 24;
    EraseRect(&line);
    MoveTo(8, line.top + 16);
    DrawString(status);
}

static void update(void)
{
    static DeviceLoopDrawingUPP upp;
    if (!upp)
        upp = NewDeviceLoopDrawingUPP(draw_device);
    BeginUpdate(win);
    SetPort(win);
    DeviceLoop(win->visRgn, upp, 0, 0);
    EndUpdate(win);
}

/* ---- the main device, as an application asks about it ---- */
static void look_at_devices(void)
{
    GDHandle gd = GetMainDevice();
    status[0] = 0;
    if (!gd) {
        pcat(status, "No main device");
        return;
    }
    PixMapHandle pm = (**gd).gdPMap;
    pcat(status, "Screen: ");
    pcat_int(status, (**pm).pixelSize);
    pcat(status, "-bit, ");
    pcat_int(status, (**gd).gdRect.right - (**gd).gdRect.left);
    pcat(status, " x ");
    pcat_int(status, (**gd).gdRect.bottom - (**gd).gdRect.top);
    pcat(status, (GetDeviceList() == gd && !GetNextDevice(gd)) ? ", one" : ", more");
    pcat(status, HasDepth(gd, 32, 0, 0) ? "; HasDepth 32" : "; no 32");
    pcat(status, HasDepth(gd, 8, 0, 0) ? ", 8" : ", not 8");
    pcat(status, tile ? "; GWorld made" : "; no GWorld");
}

/* ---- printing ---- */
static void say_print(const char *what, short err)
{
    status[0] = 0;
    pcat(status, what);
    if (err) {
        pcat(status, " (error ");
        pcat_int(status, err);
        pcat(status, ")");
    }
    InvalRect(&win->portRect);
}

static void page_setup(void)
{
    PrOpen();
    if (PrError() == noErr) {
        PrValidate(print_rec);
        if (PrStlDialog(print_rec))
            say_print("Page set up", 0);
    }
    PrClose();
}

static void print_it(void)
{
    GrafPtr save;
    GetPort(&save);
    PrOpen();
    short err = PrError();
    if (err == noErr) {
        PrValidate(print_rec);
        if (!PrJobDialog(print_rec)) {
            PrClose();
            return;
        }
        TPPrPort port = PrOpenDoc(print_rec, NULL, NULL);
        if (PrError() == noErr) {
            Rect page = (**print_rec).prInfo.rPage;
            PrOpenPage(port, NULL);             /* page 1: the poster, as big as the page allows */
            if (PrError() == noErr) {
                Rect frame = page;
                short w = page.right - page.left;
                frame.bottom = frame.top + w * 3 / 4;
                if (frame.bottom > page.bottom)
                    frame.bottom = page.bottom;
                draw_poster(&frame);
            }
            PrClosePage(port);
            PrOpenPage(port, NULL);             /* page 2: notes */
            if (PrError() == noErr) {
                TextFont(22);
                TextSize(12);
                MoveTo(page.left, page.top + 20);
                DrawString(P("\pPrinted by Poster, a Retro68 sample, on Ninefold."));
                MoveTo(page.left, page.top + 40);
                DrawString(status);
                PenSize(2, 2);
                MoveTo(page.left, page.top + 52);
                LineTo(page.right, page.top + 52);
                PenNormal();
            }
            PrClosePage(port);
        }
        PrCloseDoc(port);
        err = PrError();
    }
    PrClose();
    SetPort(save);
    say_print(err ? "Printing failed" : "Printed: see the Printouts folder", err);
}

/* ---- menus and events ---- */
static void do_menu(long choice)
{
    short menu = (short)(choice >> 16), item = (short)choice;
    if (menu == kAppleMenu && item == 1)
        say_print("Poster: Colour QuickDraw and the Print Manager", 0);
    if (menu == kAppleMenu && item > 2) {       /* a desk accessory */
        Str255 name;
        GrafPtr save;
        GetPort(&save);
        GetMenuItemText(GetMenuHandle(kAppleMenu), item, name);
        OpenDeskAcc(name);
        SetPort(save);
    }
    if (menu == kEditMenu)
        SystemEdit(item - 1);                   /* Poster has nothing to edit itself */
    if (menu == kFileMenu) {
        if (item == kClose) {
            WindowPtr w = FrontWindow();
            if (w && ((WindowPeek)w)->windowKind < 0)
                CloseDeskAcc(((WindowPeek)w)->windowKind);
        }
        if (item == kPageSetup)
            page_setup();
        if (item == kPrint)
            print_it();
        if (item == kQuit)
            quitting = true;
    }
    HiliteMenu(0);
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
    SetMenuBar(GetNewMBar(128));
    AppendResMenu(GetMenuHandle(kAppleMenu), 'DRVR');
    DrawMenuBar();
    win = GetNewCWindow(128, NULL, (WindowPtr)-1);
    SetPort(win);
    print_rec = (THPrint)NewHandleClear(sizeof(TPrint));
    PrOpen();
    PrintDefault(print_rec);
    PrClose();
    make_tile();
    badge = GetCIcon(128);
    look_at_devices();
    while (!quitting) {
        EventRecord e;
        SystemTask();
        if (!WaitNextEvent(everyEvent, &e, 30, NULL))
            continue;
        switch (e.what) {
        case mouseDown: {
            WindowPtr w;
            short part = FindWindow(e.where, &w);
            if (part == inMenuBar)
                do_menu(MenuSelect(e.where));
            else if (part == inSysWindow)
                SystemClick(&e, w);
            else if (part == inDrag)
                DragWindow(w, e.where, &qd.screenBits.bounds);
            else if (part == inGoAway && TrackGoAway(w, e.where))
                quitting = true;
            else if (part == inContent && w != FrontWindow())
                SelectWindow(w);
            break;
        }
        case keyDown:
            if (e.modifiers & cmdKey)
                do_menu(MenuKey((char)(e.message & charCodeMask)));
            break;
        case updateEvt:
            if ((WindowPtr)e.message == win)
                update();
            break;
        }
    }
    if (tile)
        DisposeGWorld(tile);
    if (badge)
        DisposeCIcon(badge);
    return 0;
}
