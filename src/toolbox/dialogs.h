#pragma once
/*
 * Dialog Manager - clean-room, after Inside Macintosh: Macintosh Toolbox
 * Essentials, chapter 6.
 *
 * A dialog is a DialogRecord in guest memory, in the documented 170-byte
 * layout: a window record (windowKind = dialogKind), then the item list
 * handle, the TextEdit record shared by its edit fields, the current edit
 * field and the default item. The item list has the 'DITL' format; each
 * item's placeholder holds its control handle (control items) or its text
 * handle (static and edit text), as on the Mac.
 *
 * Dialogs have the Platinum gray background and use the system font.
 * ModalDialog always applies the standard filter: Return and Enter choose
 * the default item, Escape and Command-period the cancel item.
 *
 * Native extensions: user item procedures are C functions registered with
 * dm_set_user_item; dm_hooks.other_event receives the update and activate
 * events of other windows, null events, disk events and application
 * events while a modal dialog or alert is up (ModalDialog would otherwise
 * have to drop them).
 *
 * Picture items draw their 'PICT' (a frame if there is none).
 *
 * Not yet: colour item lists ('ictb', 'dctb'), sounds (alerts flash the menu bar),
 * and 'DLGX'/Appearance dialog features beyond default and cancel items.
 */
#include "toolbox/controls.h"
#include "toolbox/textedit.h"

typedef WindowPtr DialogPtr;
typedef DialogPtr DialogRef;

/* DialogRecord fields after the window record */
enum { dItems = 156, dTextH = 160, dEditField = 164, dEditOpen = 166, dADefItem = 168, kDialogRecordSize = 170 };

/* item types */
enum {
    userItem = 0, ctrlItem = 4, btnCtrl = 0, chkCtrl = 1, radCtrl = 2, resCtrl = 3,
    statText = 8, editText = 16, iconItem = 32, picItem = 64, itemDisable = 128,
};
enum { kStdOkItemIndex = 1, kStdCancelItemIndex = 2 };
enum { kStopIcon = 0, kNoteIcon = 1, kCautionIcon = 2 };

typedef bool (*ModalFilterProcPtr)(DialogPtr d, EventRecord *e, int16_t *item);
typedef void (*UserItemProcPtr)(DialogPtr d, int16_t item);

DialogPtr NewDialog(Ptr storage, const Rect *bounds, const uint8_t *title, bool visible, int16_t procID,
                    WindowPtr behind, bool goAway, int32_t refCon, Handle items);
DialogPtr NewColorDialog(Ptr storage, const Rect *bounds, const uint8_t *title, bool visible, int16_t procID,
                         WindowPtr behind, bool goAway, int32_t refCon, Handle items);
DialogPtr GetNewDialog(int16_t id, Ptr storage, WindowPtr behind);   /* 'DLOG' + its 'DITL' */
void CloseDialog(DialogPtr d);
void DisposeDialog(DialogPtr d);

void ModalDialog(ModalFilterProcPtr filter, int16_t *item);
bool IsDialogEvent(const EventRecord *e);
bool DialogSelect(const EventRecord *e, DialogPtr *d, int16_t *item);
void DrawDialog(DialogPtr d);
void UpdateDialog(DialogPtr d, RgnHandle updateRgn);

int16_t CountDITL(DialogPtr d);
/* Is this window a dialog the Dialog Manager made? (Close it with
 * DisposeDialog, not DisposeWindow, or its items are left behind.) */
bool IsDialogWindow(WindowPtr w);
void GetDialogItem(DialogPtr d, int16_t item, int16_t *type, Handle *h, Rect *box);
void SetDialogItem(DialogPtr d, int16_t item, int16_t type, Handle h, const Rect *box);
void GetDialogItemText(Handle h, uint8_t *text);
void SetDialogItemText(Handle h, const uint8_t *text);
void SelectDialogItemText(DialogPtr d, int16_t item, int16_t start, int16_t end);
void HideDialogItem(DialogPtr d, int16_t item);
void ShowDialogItem(DialogPtr d, int16_t item);
int16_t FindDialogItem(DialogPtr d, Point local);        /* 0-based, -1: none */
OSErr SetDialogDefaultItem(DialogPtr d, int16_t item);
OSErr SetDialogCancelItem(DialogPtr d, int16_t item);
void DialogCut(DialogPtr d);
void DialogCopy(DialogPtr d);
void DialogPaste(DialogPtr d);
void DialogDelete(DialogPtr d);
void ParamText(const uint8_t *p0, const uint8_t *p1, const uint8_t *p2, const uint8_t *p3);
void dm_param_get(int i, uint8_t out[256]);   /* ParamText string i, to put back later */

int16_t Alert(int16_t alertID, ModalFilterProcPtr filter);    /* 'ALRT' + its 'DITL' */
int16_t StopAlert(int16_t alertID, ModalFilterProcPtr filter);
int16_t NoteAlert(int16_t alertID, ModalFilterProcPtr filter);
int16_t CautionAlert(int16_t alertID, ModalFilterProcPtr filter);

void PlotIcon(const Rect *r, Handle icon);                  /* a 32x32 'ICON' */
void SysBeep(int16_t duration);                             /* flashes the menu bar */

/* ---- native ---- */
void dm_set_user_item(DialogPtr d, int16_t item, UserItemProcPtr fn);
struct dm_hooks {
    /* other windows' updates and activates; null, disk, app events. For an
     * update: false if it isn't the hook's window to draw (then it is left
     * for its application, as ModalDialog leaves it) */
    bool (*other_event)(const EventRecord *e);
    /* 0.80: an alert is showing this text (Mac Roman), for speaking */
    void (*alert_text)(const char *text);
    /* 0.89: an icon item with no 'ICON' of its ID: draws the colour icon
     * family of that ID; false if there is none */
    bool (*draw_icon)(int16_t id, const Rect *r);
};
extern struct dm_hooks dm_hooks;
