/*
 * Scribble - a desk accessory, original, written for Ninefold with
 * Retro68 and its open Multiversal Interfaces, to try the Desk Manager:
 * a small note pad that opens from any application's Indigo menu.
 *
 * A desk accessory is a driver ('DRVR' resource): a header (flags, the
 * events it wants, its period, five routine offsets and its name), then
 * code. The Device Manager calls the Open, Control and Close routines
 * with the parameter block in A0 and the driver's device control entry
 * in A1, and takes the result from D0 (Inside Macintosh: Devices, and
 * Inside Macintosh Volume I, "The Desk Manager"). The header and the
 * five entry points are the few lines of assembly language below; the
 * rest is C. Retro68 links it as one piece of position-independent code
 * (--mac-flat), and RETRO68_RELOCATE fixes its addresses up wherever the
 * resource was loaded.
 *
 * Its window is a TextEdit note. The Control routine gets the events the
 * Desk Manager passes on (accEvent), a call every half second to blink
 * the caret (accRun, with dNeedTime set), and Cut, Copy, Paste and Clear
 * from the application's Edit menu (accCut... through SystemEdit).
 */
#include <Multiverse.h>
#include <Retro68Runtime.h>

enum { kDelay = 30 };                   /* accRun every 30 ticks */

/* The header ('DRVR' layout, Inside Macintosh: Devices), and the entry
 * points. Open and Close return straight away; Control returns through
 * IODone unless it was called with noQueueBit (an immediate call). */
__asm__(
    "    .section .rsrcheader,\"ax\"\n"
    "drvr_header:\n"
    "    .short 0x6400\n"               /* dNeedLock | dNeedTime | dCtlEnable */
    "    .short 30\n"                   /* drvrDelay: kDelay */
    "    .short 0x016A\n"               /* drvrEMask: mouseDown, keyDown, autoKey, update, activate */
    "    .short 0\n"                    /* drvrMenu: none */
    "    .short entry_open - drvr_header\n"
    "    .short entry_none - drvr_header\n"     /* Prime */
    "    .short entry_control - drvr_header\n"
    "    .short entry_none - drvr_header\n"     /* Status */
    "    .short entry_close - drvr_header\n"
    "    .byte 8\n"
    "    .ascii \"Scribble\"\n"
    "    .align 2\n"
    "entry_open:\n"
    "    movem.l %d1-%d2/%a0-%a1,-(%sp)\n"
    "    move.l %a1,-(%sp)\n"
    "    move.l %a0,-(%sp)\n"
    "    jsr scribble_open(%pc)\n"
    "    addq.l #8,%sp\n"
    "    movem.l (%sp)+,%d1-%d2/%a0-%a1\n"
    "    rts\n"
    "entry_close:\n"
    "    movem.l %d1-%d2/%a0-%a1,-(%sp)\n"
    "    move.l %a1,-(%sp)\n"
    "    move.l %a0,-(%sp)\n"
    "    jsr scribble_close(%pc)\n"
    "    addq.l #8,%sp\n"
    "    movem.l (%sp)+,%d1-%d2/%a0-%a1\n"
    "    rts\n"
    "entry_control:\n"
    "    movem.l %d1-%d2/%a0-%a1,-(%sp)\n"
    "    move.l %a1,-(%sp)\n"
    "    move.l %a0,-(%sp)\n"
    "    jsr scribble_control(%pc)\n"
    "    addq.l #8,%sp\n"
    "    movem.l (%sp)+,%d1-%d2/%a0-%a1\n"
    "    btst #1,6(%a0)\n"              /* ioTrap's noQueueBit: an immediate call */
    "    bne.s 1f\n"
    "    move.l 0x8FC,-(%sp)\n"         /* JIODone */
    "1:  rts\n"
    "entry_none:\n"
    "    moveq #-17,%d0\n"              /* controlErr */
    "    rts\n"
    "    .text\n");

/* The note's text and window live in the driver's globals: the resource
 * stays loaded and locked (dNeedLock) while the accessory is open. */
static TEHandle te;

static void draw(WindowPtr w)
{
    Rect r = w->portRect;
    EraseRect(&r);
    if (te)
        TEUpdate(&r, te);
}

short scribble_open(ParmBlkPtr pb, DCtlPtr dce)
{
    RETRO68_RELOCATE();
    (void)pb;
    if (dce->dCtlWindow) {              /* open already: bring it forward */
        SelectWindow(dce->dCtlWindow);
        return noErr;
    }
    GrafPtr save;
    GetPort(&save);
    Rect bounds = { 80, 120, 80 + 140, 120 + 240 };
    WindowPtr w = NewWindow(NULL, &bounds, (ConstStr255Param) "\pScribble", true, noGrowDocProc,
                            (WindowPtr)-1, true, 0);
    if (!w)
        return -108;                    /* memFullErr */
    ((WindowPeek)w)->windowKind = dce->dCtlRefNum;      /* a desk accessory's window */
    SetPort(w);
    TextFont(1);                        /* the application font */
    TextSize(12);
    Rect view = w->portRect;
    InsetRect(&view, 4, 4);
    te = TENew(&view, &view);
    if (te) {
        TEInsert("Notes:", 6, te);
        TESetSelect(6, 6, te);
        TEActivate(te);
    }
    SetWRefCon(w, (long)te);            /* where the note is, for anyone who looks */
    dce->dCtlWindow = w;
    dce->dCtlDelay = kDelay;
    SetPort(save);
    return noErr;
}

short scribble_close(ParmBlkPtr pb, DCtlPtr dce)
{
    RETRO68_RELOCATE();
    (void)pb;
    if (te)
        TEDispose(te);
    te = NULL;
    if (dce->dCtlWindow)
        DisposeWindow(dce->dCtlWindow);
    dce->dCtlWindow = NULL;
    return noErr;
}

static void event(WindowPtr w, EventRecord *e)
{
    switch (e->what) {
    case updateEvt:
        BeginUpdate(w);
        draw(w);
        EndUpdate(w);
        break;
    case activateEvt:
        if (te) {
            if (e->modifiers & activeFlag)
                TEActivate(te);
            else
                TEDeactivate(te);
        }
        break;
    case mouseDown: {
        Point p = e->where;
        GlobalToLocal(&p);
        if (te)
            TEClick(p, (e->modifiers & shiftKey) != 0, te);
        break;
    }
    case keyDown:
    case autoKey:
        if (te && !(e->modifiers & cmdKey))
            TEKey((char)(e->message & charCodeMask), te);
        break;
    }
}

short scribble_control(CntrlParam *pb, DCtlPtr dce)
{
    RETRO68_RELOCATE();
    WindowPtr w = dce->dCtlWindow;
    if (!w)
        return noErr;
    GrafPtr save;
    GetPort(&save);
    SetPort(w);
    switch (pb->csCode) {
    case accEvent:
        event(w, *(EventRecord **)pb->csParam);
        break;
    case accRun:
        if (te)
            TEIdle(te);
        break;
    case accCut:
        if (te)
            TECut(te);
        break;
    case accCopy:
        if (te)
            TECopy(te);
        break;
    case accPaste:
        if (te)
            TEPaste(te);
        break;
    case accClear:
        if (te)
            TEDelete(te);
        break;
    }
    SetPort(save);
    return noErr;
}
