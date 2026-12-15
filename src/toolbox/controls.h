#pragma once
/*
 * Control Manager - clean-room, after Inside Macintosh: Macintosh Toolbox
 * Essentials, chapter 5, and the Mac OS 8 Appearance Manager additions
 * (progress bar, group box, separator, default push buttons).
 *
 * A control is a ControlRecord in a relocatable block in guest memory, in
 * the documented 296-byte layout. A window's controls are a list starting
 * at its wControlList field, newest first. Coordinates are local to the
 * owner window's port.
 *
 * Controls are drawn by Ninefold's own Platinum-style control definition
 * with QuickDraw. contrlDefProc holds the control definition ID (procID),
 * not a handle to a 'CDEF'. A procID whose definition ID (procID >> 4) is
 * not a built-in one uses the 68k 'CDEF' resource of that ID, if there
 * is one: it is sent the documented messages (see cm_set_defs).
 *
 * Action procedures are native C functions. Passing kUseStoredAction to
 * TrackControl uses the one set with SetControlAction (the Mac passes
 * (ProcPtr)-1 for the same purpose); it is kept outside guest memory, so
 * contrlAction stays 0.
 */
#include "toolbox/windows.h"

typedef Handle ControlHandle;
typedef Handle ControlRef;
typedef void (*ControlActionProcPtr)(ControlHandle c, int16_t part);
#define kUseStoredAction ((ControlActionProcPtr)(uintptr_t)-1)

/* ControlRecord fields */
enum {
    contrlNextControl = 0, contrlOwner = 4, contrlRect = 8, contrlVis = 16, contrlHilite = 17,
    contrlValue = 18, contrlMin = 20, contrlMax = 22, contrlDefProc = 24, contrlData = 28,
    contrlAction = 32, contrlRfCon = 36, contrlTitle = 40, kControlRecordSize = 296,
};

/* definition IDs */
enum {
    pushButProc = 0, checkBoxProc = 1, radioButProc = 2, useWFont = 8, scrollBarProc = 16,
    kControlProgressBarProc = 80, kControlSeparatorLineProc = 144, kControlGroupBoxTextTitleProc = 160,
    kControlPushButtonProc = 368, kControlCheckBoxProc = 369, kControlRadioButtonProc = 370,
    kControlScrollBarProc = 384, kControlScrollBarLiveProc = 386,
    popupMenuProc = 1008,                   /* CDEF 63 */
};

/* pop-up menu control: variation codes, and title styles and
 * justification for the CNTL's initial value (Multiversal Interfaces,
 * ControlMgr) */
enum {
    popupFixedWidth = 1 << 0, popupUseAddResMenu = 1 << 2, popupUseWFont = 1 << 3,
    popupTitleBold = 1 << 8, popupTitleItalic = 1 << 9, popupTitleUnderline = 1 << 10,
    popupTitleOutline = 1 << 11, popupTitleShadow = 1 << 12, popupTitleCondense = 1 << 13,
    popupTitleExtend = 1 << 14, popupTitleNoStyle = 1 << 15,
    popupTitleLeftJust = 0x00, popupTitleCenterJust = 0x01, popupTitleRightJust = 0xFF,
};
/* What TestControl and TrackControl give for a pop-up menu control.
 * Ninefold's choice: no reference at hand gives the part code that
 * Apple's pop-up CDEF returned; programs only test it for non-zero. */
#define kPopupMenuPart 2

/* part codes */
enum {
    kControlNoPart = 0, inButton = 10, inCheckBox = 11, inUpButton = 20, inDownButton = 21,
    inPageUp = 22, inPageDown = 23, inThumb = 129, kControlInactivePart = 255,
};

/* check box and radio button values */
enum { kControlCheckBoxUncheckedValue = 0, kControlCheckBoxCheckedValue = 1, kControlCheckBoxMixedValue = 2 };

/* SetControlData tags */
#define kControlPushButtonDefaultTag FOUR_CC('d', 'f', 'l', 't')

/* control definition messages */
enum {
    drawCntl = 0, testCntl = 1, calcCRgns = 2, initCntl = 3, dispCntl = 4, posCntl = 5,
    thumbCntl = 6, dragCntl = 7, autoTrack = 8,
};
/* Who calls 68k 'CDEF's: the same caller as 'WDEF's (the control handle
 * goes where the window pointer goes). */
void cm_set_defs(const struct wm_defs *d);

ControlHandle NewControl(WindowPtr owner, const Rect *bounds, const uint8_t *title, bool visible,
                         int16_t value, int16_t min, int16_t max, int16_t procID, int32_t refCon);
ControlHandle GetNewControl(int16_t id, WindowPtr owner);     /* from a 'CNTL' resource */
void DisposeControl(ControlHandle c);
void KillControls(WindowPtr w);

void ShowControl(ControlHandle c);
void HideControl(ControlHandle c);
void DrawControls(WindowPtr w);
void Draw1Control(ControlHandle c);
void UpdateControls(WindowPtr w, RgnHandle updateRgn);       /* local coordinates */
void HiliteControl(ControlHandle c, int16_t state);          /* 0, a part, or 255 (inactive) */

int16_t FindControl(Point local, WindowPtr w, ControlHandle *c);
int16_t TestControl(ControlHandle c, Point local);
int16_t TrackControl(ControlHandle c, Point start, ControlActionProcPtr action);
void MoveControl(ControlHandle c, int16_t h, int16_t v);
void SizeControl(ControlHandle c, int16_t w, int16_t h);

void SetControlValue(ControlHandle c, int16_t v);
int16_t GetControlValue(ControlHandle c);
void SetControlMinimum(ControlHandle c, int16_t v);
int16_t GetControlMinimum(ControlHandle c);
void SetControlMaximum(ControlHandle c, int16_t v);
int16_t GetControlMaximum(ControlHandle c);
void SetControlTitle(ControlHandle c, const uint8_t *title);
void GetControlTitle(ControlHandle c, uint8_t *title);
void SetControlReference(ControlHandle c, int32_t r);
int32_t GetControlReference(ControlHandle c);
void SetControlAction(ControlHandle c, ControlActionProcPtr action);
ControlActionProcPtr GetControlAction(ControlHandle c);
int16_t GetControlVariant(ControlHandle c);
void GetControlBounds(ControlHandle c, Rect *r);
int16_t GetControlHilite(ControlHandle c);
bool IsControlVisible(ControlHandle c);
bool IsControlActive(ControlHandle c);
OSErr SetControlData(ControlHandle c, int16_t part, ResType tag, Size size, const void *data);
OSErr GetControlData(ControlHandle c, int16_t part, ResType tag, Size size, void *data, Size *actual);
