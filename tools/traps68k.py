#!/usr/bin/env python3
"""The A-line traps Ninefold implements for 68k applications (original code;
docs/MAC68K.md).

    traps68k.py kernel OUT.inc      the dispatcher's tables (src/mac68k/traps_gen.inc)
    traps68k.py sdk OUTDIR          the 68k SDK's prototypes and glue (Traps.h, glue.s)
    traps68k.py ppc OUT.inc         the PowerPC InterfaceLib's table (src/mac68k/ppcglue_gen.inc)
    traps68k.py names               list the traps, one per line

A classic Mac application calls the Toolbox with A-line instructions: a
16-bit word $Axxx the 68000 does not know, which makes the processor take
the "line 1010" exception. The Mac OS handler (the Trap Dispatcher) looks
the number up in a table and runs the routine. Ninefold's handler
(src/mac68k/dispatch.c) does the same, with routines that are Ninefold's
own native Toolbox.

Two kinds of trap (Inside Macintosh: Operating System Utilities, "Trap
Manager"):

  * Toolbox traps, $A800-$AFFF: Pascal calling conventions. The caller
    makes room for the result, pushes the parameters left to right, and
    runs the trap; the routine removes the parameters and leaves the
    result on the stack. These are generated from the table below.
  * Operating System traps, $A000-$A7FF: parameters and results in
    registers (A0, A1, D0...). These are written by hand in dispatch.c
    (OS_TRAPS below only names them).

Each TRAPS line is a C prototype as a C programmer calls it with the SDK
(sdk68k/), with the trap word in front. Parameter types decide how the
dispatcher reads them from the 68k stack:

  short, char                 a word (Pascal INTEGER, CHAR)
  Boolean                     a word with the value in its high byte
  long, pointers, handles     a long, passed on as a guest address
  Point                       a long: v, then h
  const Rect *, Rect *        a pointer; the Rect is copied in (and back out)
  Str255 / ConstStr255Param   a pointer to a Pascal string, used in place
  ... see TYPES.

A '!' after the trap word marks a trap whose routine is written by hand in
dispatch.c (sp_Name); the table then only gives its parameters to the SDK.
'=Native' at the end names the Ninefold routine when it differs.

The trap numbers are those Apple published (Inside Macintosh; the MPW
interface file Traps.h). The prototypes follow Inside Macintosh; they are
written here from that documentation, not copied from Apple's headers.
"""
import os
import re
import sys

TRAPS = r"""
# ---- QuickDraw (Imaging With QuickDraw) ----
A86E ! void InitGraf(void *globalPtr)
A850   void InitCursor(void)
A851   void SetCursor(const Cursor *crsr)
A852   void HideCursor(void)
A853   void ShowCursor(void)
A856   void ObscureCursor(void)
A873   void SetPort(GrafPtr port)
A874   void GetPort(GrafPtr *port)
A87D   void ClosePort(GrafPtr port)
A86F ! void OpenPort(GrafPtr port)
A86D ! void InitPort(GrafPtr port)
A875   void SetPortBits(const BitMap *bm)
A876   void PortSize(short width, short height)
A877   void MovePortTo(short left, short top)
A878   void SetOrigin(short h, short v)
A879   void SetClip(RgnHandle rgn)
A87A   void GetClip(RgnHandle rgn)
A87B   void ClipRect(const Rect *r)
A87C   void BackPat(const Pattern *pat)
A896   void HidePen(void)
A897   void ShowPen(void)
A89A   void GetPen(Point *pt)
A89B   void PenSize(short width, short height)
A89C   void PenMode(short mode)
A89D   void PenPat(const Pattern *pat)
A89E   void PenNormal(void)
A893   void MoveTo(short h, short v)
A894   void Move(short dh, short dv)
A891   void LineTo(short h, short v)
A892   void Line(short dh, short dv)
A887   void TextFont(short font)
A888   void TextFace(short face)
A889   void TextMode(short mode)
A88A   void TextSize(short size)
A883   void DrawChar(short ch)
A884   void DrawString(ConstStr255Param s)
A885   void DrawText(const void *textBuf, short firstByte, short byteCount)
A88D   short CharWidth(short ch)
A88C   short StringWidth(ConstStr255Param s)
A886   short TextWidth(const void *textBuf, short firstByte, short byteCount)
A88B   void GetFontInfo(FontInfo *info)
A862   void ForeColor(long color)
A863   void BackColor(long color)
AA14   void RGBForeColor(const RGBColor *color)
AA15   void RGBBackColor(const RGBColor *color)
AA19   void GetForeColor(RGBColor *color)
AA1A   void GetBackColor(RGBColor *color)
A8A7   void SetRect(Rect *r, short left, short top, short right, short bottom)
A8A8   void OffsetRect(Rect *r, short dh, short dv)
A8A9   void InsetRect(Rect *r, short dh, short dv)
A8AA   Boolean SectRect(const Rect *src1, const Rect *src2, Rect *dstRect)
A8AB   void UnionRect(const Rect *src1, const Rect *src2, Rect *dstRect)
A8A6   Boolean EqualRect(const Rect *rect1, const Rect *rect2)
A8AE   Boolean EmptyRect(const Rect *r)
A8AD   Boolean PtInRect(Point pt, const Rect *r)
A8AC   void Pt2Rect(Point pt1, Point pt2, Rect *dstRect)
A87E   void AddPt(Point src, Point *dst)
A87F   void SubPt(Point src, Point *dst)
A880   void SetPt(Point *pt, short h, short v)
A881 ! Boolean EqualPt(Point pt1, Point pt2)
A8A1   void FrameRect(const Rect *r)
A8A2   void PaintRect(const Rect *r)
A8A3   void EraseRect(const Rect *r)
A8A4   void InvertRect(const Rect *r)
A8A5   void FillRect(const Rect *r, const Pattern *pat)
A8B7   void FrameOval(const Rect *r)
A8B8   void PaintOval(const Rect *r)
A8B9   void EraseOval(const Rect *r)
A8BA   void InvertOval(const Rect *r)
A8BB   void FillOval(const Rect *r, const Pattern *pat)
A8B0   void FrameRoundRect(const Rect *r, short ovalWidth, short ovalHeight)
A8B1   void PaintRoundRect(const Rect *r, short ovalWidth, short ovalHeight)
A8B2   void EraseRoundRect(const Rect *r, short ovalWidth, short ovalHeight)
A8B3   void InvertRoundRect(const Rect *r, short ovalWidth, short ovalHeight)
A8B4   void FillRoundRect(const Rect *r, short ovalWidth, short ovalHeight, const Pattern *pat)
A8BE   void FrameArc(const Rect *r, short startAngle, short arcAngle)
A8BF   void PaintArc(const Rect *r, short startAngle, short arcAngle)
A8C0   void EraseArc(const Rect *r, short startAngle, short arcAngle)
A8C1   void InvertArc(const Rect *r, short startAngle, short arcAngle)
A8C2   void FillArc(const Rect *r, short startAngle, short arcAngle, const Pattern *pat)
A870   void LocalToGlobal(Point *pt)
A871   void GlobalToLocal(Point *pt)
A861   short Random(void)
A8D8   RgnHandle NewRgn(void)
A8D9   void DisposeRgn(RgnHandle rgn)
A8DC   void CopyRgn(RgnHandle srcRgn, RgnHandle dstRgn)
A8DD   void SetEmptyRgn(RgnHandle rgn)
A8DE   void SetRectRgn(RgnHandle rgn, short left, short top, short right, short bottom)
A8DF   void RectRgn(RgnHandle rgn, const Rect *r)
A8DA   void OpenRgn(void)
A8DB   void CloseRgn(RgnHandle dstRgn)
A8E0   void OffsetRgn(RgnHandle rgn, short dh, short dv)
A8E1   void InsetRgn(RgnHandle rgn, short dh, short dv)
A8E4   void SectRgn(RgnHandle srcRgnA, RgnHandle srcRgnB, RgnHandle dstRgn)
A8E5   void UnionRgn(RgnHandle srcRgnA, RgnHandle srcRgnB, RgnHandle dstRgn)
A8E6   void DiffRgn(RgnHandle srcRgnA, RgnHandle srcRgnB, RgnHandle dstRgn)
A8E7   void XorRgn(RgnHandle srcRgnA, RgnHandle srcRgnB, RgnHandle dstRgn)
A8E8   Boolean PtInRgn(Point pt, RgnHandle rgn)
A8E9   Boolean RectInRgn(const Rect *r, RgnHandle rgn)
A8E3   Boolean EqualRgn(RgnHandle rgnA, RgnHandle rgnB)
# pictures (Imaging With QuickDraw 7): src/toolbox/picture.c
A8F3   PicHandle OpenPicture(const Rect *picFrame)
A8F4   void ClosePicture(void)
A8F5   void KillPicture(PicHandle myPicture)
A8F6   void DrawPicture(PicHandle myPicture, const Rect *dstRect)
A9BC   PicHandle GetPicture(short picID)
A8F2   void PicComment(short kind, short dataSize, Handle dataHandle)
A8E2   Boolean EmptyRgn(RgnHandle rgn)
A8D2   void FrameRgn(RgnHandle rgn)
A8D3   void PaintRgn(RgnHandle rgn)
A8D4   void EraseRgn(RgnHandle rgn)
A8D5   void InvertRgn(RgnHandle rgn)
A8D6   void FillRgn(RgnHandle rgn, const Pattern *pat)
A8EF   void ScrollRect(const Rect *r, short dh, short dv, RgnHandle updateRgn)
A8EC   void CopyBits(const BitMap *srcBits, const BitMap *dstBits, const Rect *srcRect, const Rect *dstRect, short mode, RgnHandle maskRgn)
A817   void CopyMask(const BitMap *srcBits, const BitMap *maskBits, const BitMap *dstBits, const Rect *srcRect, const Rect *maskRect, const Rect *dstRect)
A865   Boolean GetPixel(short h, short v)
A898 ! void GetPenState(PenState *pnState)
A899 ! void SetPenState(const PenState *pnState)
A88E   void SpaceExtra(long extra)
A864   void ColorBit(short whichBit)
A8F8   void ScalePt(Point *pt, const Rect *srcRect, const Rect *dstRect)
A8F9   void MapPt(Point *pt, const Rect *srcRect, const Rect *dstRect)
A8FA   void MapRect(Rect *r, const Rect *srcRect, const Rect *dstRect)
A8FB   void MapRgn(RgnHandle rgn, const Rect *srcRect, const Rect *dstRect)
A8FC   void MapPoly(PolyHandle poly, const Rect *srcRect, const Rect *dstRect)
A8CB   PolyHandle OpenPoly(void)
A8CC   void ClosePoly(void)
A8CD   void KillPoly(PolyHandle poly)
A8CE   void OffsetPoly(PolyHandle poly, short dh, short dv)
A8C6   void FramePoly(PolyHandle poly)
A8C7   void PaintPoly(PolyHandle poly)
A8C8   void ErasePoly(PolyHandle poly)
A8C9   void InvertPoly(PolyHandle poly)
A8CA   void FillPoly(PolyHandle poly, const Pattern *pat)

# ---- Font Manager ----
A8FE ! void InitFonts(void)
A8FF   void GetFontName(short familyID, Str255 name)
A900   void GetFNum(ConstStr255Param name, short *familyID)
A902   Boolean RealFont(short fontNum, short size)

# ---- Event Manager ----
A970 ! Boolean GetNextEvent(short eventMask, EventRecord *theEvent)
A860 ! Boolean WaitNextEvent(short eventMask, EventRecord *theEvent, long sleep, RgnHandle mouseRgn)
A971 ! Boolean EventAvail(short eventMask, EventRecord *theEvent)
A972   void GetMouse(Point *mouseLoc)
A973   Boolean StillDown(void)
A974   Boolean Button(void)
A975   long TickCount(void)
A976   void GetKeys(KeyMap theKeys)
A977   Boolean WaitMouseUp(void)
A9B4 ! void SystemTask(void)
A9B3 ! void SystemClick(const EventRecord *theEvent, WindowPtr theWindow)
A9B2 ! Boolean SystemEvent(const EventRecord *theEvent)
A9B5 ! void SystemMenu(long menuResult)
A9B6 ! short OpenDeskAcc(ConstStr255Param deskAccName)

# ---- Window Manager ----
A912 ! void InitWindows(void)
A910   void GetWMgrPort(GrafPtr *wPort)
A913   WindowPtr NewWindow(void *wStorage, const Rect *boundsRect, ConstStr255Param title, Boolean visible, short procID, WindowPtr behind, Boolean goAwayFlag, long refCon)
AA45   WindowPtr NewCWindow(void *wStorage, const Rect *boundsRect, ConstStr255Param title, Boolean visible, short procID, WindowPtr behind, Boolean goAwayFlag, long refCon)
A9BD   WindowPtr GetNewWindow(short windowID, void *wStorage, WindowPtr behind)
AA46   WindowPtr GetNewCWindow(short windowID, void *wStorage, WindowPtr behind)
A914   void DisposeWindow(WindowPtr theWindow)
A92D   void CloseWindow(WindowPtr theWindow)
A915   void ShowWindow(WindowPtr theWindow)
A916   void HideWindow(WindowPtr theWindow)
A908   void ShowHide(WindowPtr theWindow, Boolean showFlag)
A91F   void SelectWindow(WindowPtr theWindow)
A91C   void HiliteWindow(WindowPtr theWindow, Boolean fHilite)
A920   void BringToFront(WindowPtr theWindow)
A921   void SendBehind(WindowPtr theWindow, WindowPtr behindWindow)
A924   WindowPtr FrontWindow(void)
A92C   short FindWindow(Point thePoint, WindowPtr *theWindow)
A91B   void MoveWindow(WindowPtr theWindow, short hGlobal, short vGlobal, Boolean front)
A91D   void SizeWindow(WindowPtr theWindow, short w, short h, Boolean fUpdate)
A925   void DragWindow(WindowPtr theWindow, Point startPt, const Rect *boundsRect)
A905   long DragGrayRgn(RgnHandle theRgn, Point startPt, const Rect *limitRect, const Rect *slopRect, short axis, IgnoredProc actionProc)
A92B   long GrowWindow(WindowPtr theWindow, Point startPt, const Rect *bBox)
A91E   Boolean TrackGoAway(WindowPtr theWindow, Point thePt)
A83B   Boolean TrackBox(WindowPtr theWindow, Point thePt, short partCode)
A83A   void ZoomWindow(WindowPtr theWindow, short partCode, Boolean front)
A904   void DrawGrowIcon(WindowPtr theWindow)
A91A   void SetWTitle(WindowPtr theWindow, ConstStr255Param title)
A919   void GetWTitle(WindowPtr theWindow, Str255 title)
A918   void SetWRefCon(WindowPtr theWindow, long data)
A917   long GetWRefCon(WindowPtr theWindow)
A928   void InvalRect(const Rect *badRect)
A927   void InvalRgn(RgnHandle badRgn)
A92A   void ValidRect(const Rect *goodRect)
A929   void ValidRgn(RgnHandle goodRgn)
A922   void BeginUpdate(WindowPtr theWindow)
A923   void EndUpdate(WindowPtr theWindow)
A911   Boolean CheckUpdate(EventRecord *theEvent)
A90C   void PaintOne(WindowPtr window, RgnHandle clobberedRgn)
A90D   void PaintBehind(WindowPtr startWindow, RgnHandle clobberedRgn)
A909   void CalcVis(WindowPtr window)
A90A   void CalcVisBehind(WindowPtr startWindow, RgnHandle clobberedRgn)

# ---- Menu Manager ----
A930 ! void InitMenus(void)
A931   MenuHandle NewMenu(short menuID, ConstStr255Param menuTitle)
A9BF   MenuHandle GetMenu(short resourceID)
A932   void DisposeMenu(MenuHandle theMenu)
A933   void AppendMenu(MenuHandle menu, ConstStr255Param data)
A826   void InsertMenuItem(MenuHandle theMenu, ConstStr255Param itemString, short afterItem)
A952   void DeleteMenuItem(MenuHandle theMenu, short item)
A94D   void AppendResMenu(MenuHandle theMenu, ResType theType)
A935   void InsertMenu(MenuHandle theMenu, short beforeID)
A936   void DeleteMenu(short menuID)
A934   void ClearMenuBar(void)
A937   void DrawMenuBar(void)
A93B   Handle GetMenuBar(void)
A93C   void SetMenuBar(Handle menuList)
A9C0   Handle GetNewMBar(short menuBarID)
A949   MenuHandle GetMenuHandle(short menuID)
A93D   long MenuSelect(Point startPt)
A93E   long MenuKey(short ch)
A938   void HiliteMenu(short menuID)
A94C   void FlashMenuBar(short menuID)
A950   short CountMenuItems(MenuHandle theMenu)
A946   void GetMenuItemText(MenuHandle theMenu, short item, Str255 itemString)
A947   void SetMenuItemText(MenuHandle theMenu, short item, ConstStr255Param itemString)
A939   void EnableItem(MenuHandle theMenu, short item)
A93A   void DisableItem(MenuHandle theMenu, short item)
A945   void CheckItem(MenuHandle theMenu, short item, Boolean checked)
A944   void SetItemMark(MenuHandle theMenu, short item, short markChar)
A943   void GetItemMark(MenuHandle theMenu, short item, short *markChar)
A84F   void SetItemCmd(MenuHandle theMenu, short item, short cmdChar)
A84E   void GetItemCmd(MenuHandle theMenu, short item, short *cmdChar)
A942   void SetItemStyle(MenuHandle theMenu, short item, short chStyle)
A941   void GetItemStyle(MenuHandle theMenu, short item, Style *chStyle)
A948   void CalcMenuSize(MenuHandle theMenu)
A94B   void PlotIcon(const Rect *theRect, Handle theIcon)

# ---- Control Manager ----
A954   ControlHandle NewControl(WindowPtr owningWindow, const Rect *boundsRect, ConstStr255Param controlTitle, Boolean initiallyVisible, short initialValue, short minimumValue, short maximumValue, short procID, long controlReference)
A9BE   ControlHandle GetNewControl(short resourceID, WindowPtr owningWindow)
A955   void DisposeControl(ControlHandle theControl)
A956   void KillControls(WindowPtr theWindow)
A957   void ShowControl(ControlHandle theControl)
A958   void HideControl(ControlHandle theControl)
A969   void DrawControls(WindowPtr theWindow)
A96D   void Draw1Control(ControlHandle theControl)
A953   void UpdateControls(WindowPtr theWindow, RgnHandle updateRegion)
A95D   void HiliteControl(ControlHandle theControl, short hiliteState)
A96C   short FindControl(Point testPoint, WindowPtr theWindow, ControlHandle *theControl)
A966   short TestControl(ControlHandle theControl, Point testPoint)
A968 ! short TrackControl(ControlHandle theControl, Point startPoint, ControlActionProc actionProc)
A959   void MoveControl(ControlHandle theControl, short h, short v)
A95C   void SizeControl(ControlHandle theControl, short w, short h)
A963   void SetControlValue(ControlHandle theControl, short newValue)
A960   short GetControlValue(ControlHandle theControl)
A964   void SetControlMinimum(ControlHandle theControl, short newMinimum)
A961   short GetControlMinimum(ControlHandle theControl)
A965   void SetControlMaximum(ControlHandle theControl, short newMaximum)
A962   short GetControlMaximum(ControlHandle theControl)
A95F   void SetControlTitle(ControlHandle theControl, ConstStr255Param title)
A95E   void GetControlTitle(ControlHandle theControl, Str255 title)
A95B   void SetControlReference(ControlHandle theControl, long data)
A95A   long GetControlReference(ControlHandle theControl)
A96B ! void SetControlAction(ControlHandle theControl, ControlActionProc actionProc)
A96A ! ControlActionProc GetControlAction(ControlHandle theControl)

# ---- TextEdit ----
A9CC ! void TEInit(void)
A9D2   TEHandle TENew(const Rect *destRect, const Rect *viewRect)
A9CD   void TEDispose(TEHandle hTE)
A9CF   void TESetText(const void *text, long length, TEHandle hTE)
A9CB   Handle TEGetText(TEHandle hTE)
A9D0   void TECalText(TEHandle hTE)
A9D1   void TESetSelect(long selStart, long selEnd, TEHandle hTE)
A9D8   void TEActivate(TEHandle hTE)
A9D9   void TEDeactivate(TEHandle hTE)
A9DA   void TEIdle(TEHandle hTE)
A9DC   void TEKey(short key, TEHandle hTE)
A9D4   void TEClick(Point pt, Boolean fExtend, TEHandle h)
A9D3   void TEUpdate(const Rect *rUpdate, TEHandle hTE)
A9CE   void TETextBox(const void *text, long length, const Rect *box, short just)
A9DD   void TEScroll(short dh, short dv, TEHandle hTE)
A9DF   void TESetAlignment(short just, TEHandle hTE)
A9DE   void TEInsert(const void *text, long length, TEHandle hTE)
A9D7   void TEDelete(TEHandle hTE)
A9D6   void TECut(TEHandle hTE)
A9D5   void TECopy(TEHandle hTE)
A9DB   void TEPaste(TEHandle hTE)
A83C   short TEGetOffset(Point pt, TEHandle hTE)

# ---- Dialog Manager ----
A97B ! void InitDialogs(long resumeProc)
A97C   DialogPtr GetNewDialog(short dialogID, void *dStorage, WindowPtr behind)
A97D   DialogPtr NewDialog(void *dStorage, const Rect *boundsRect, ConstStr255Param title, Boolean visible, short procID, WindowPtr behind, Boolean goAwayFlag, long refCon, Handle items)
A982   void CloseDialog(DialogPtr theDialog)
A983   void DisposeDialog(DialogPtr theDialog)
A991 ! void ModalDialog(ModalFilterProc modalFilter, short *itemHit)
A97F   Boolean IsDialogEvent(const EventRecord *theEvent)
A980   Boolean DialogSelect(const EventRecord *theEvent, DialogPtr *theDialog, short *itemHit)
A981   void DrawDialog(DialogPtr theDialog)
A978   void UpdateDialog(DialogPtr theDialog, RgnHandle updateRgn)
A98D   void GetDialogItem(DialogPtr theDialog, short itemNo, short *itemType, Handle *item, Rect *box)
A98E ! void SetDialogItem(DialogPtr theDialog, short itemNo, short itemType, Handle item, const Rect *box)
A990   void GetDialogItemText(Handle item, Str255 text)
A98F   void SetDialogItemText(Handle item, ConstStr255Param text)
A97E   void SelectDialogItemText(DialogPtr theDialog, short itemNo, short strtSel, short endSel)
A827   void HideDialogItem(DialogPtr theDialog, short itemNo)
A828   void ShowDialogItem(DialogPtr theDialog, short itemNo)
A984   short FindDialogItem(DialogPtr theDialog, Point thePt)
A98B   void ParamText(ConstStr255Param param0, ConstStr255Param param1, ConstStr255Param param2, ConstStr255Param param3)
A985 ! short Alert(short alertID, ModalFilterProc modalFilter)
A986 ! short StopAlert(short alertID, ModalFilterProc modalFilter)
A987 ! short NoteAlert(short alertID, ModalFilterProc modalFilter)
A988 ! short CautionAlert(short alertID, ModalFilterProc modalFilter)
A9C8   void SysBeep(short duration)

# ---- Resource Manager ----
A994   short CurResFile(void)
A998   void UseResFile(short refNum)
A99A   void CloseResFile(short refNum)
A9A4   short HomeResFile(Handle theResource)
A9AF   short ResError(void)
A99B   void SetResLoad(Boolean load)
A9A0   Handle GetResource(ResType theType, short theID)
A81F   Handle Get1Resource(ResType theType, short theID)
A9A1   Handle GetNamedResource(ResType theType, ConstStr255Param name)
A820   Handle Get1NamedResource(ResType theType, ConstStr255Param name)
A9A2   void LoadResource(Handle theResource)
A9A3   void ReleaseResource(Handle theResource)
A992   void DetachResource(Handle theResource)
A99C   short CountResources(ResType theType)
A80D   short Count1Resources(ResType theType)
A99D   Handle GetIndResource(ResType theType, short index)
A80E   Handle Get1IndResource(ResType theType, short index)
A99E   short CountTypes(void)
A81C   short Count1Types(void)
A99F   void GetIndType(ResType *theType, short index)
A80F   void Get1IndType(ResType *theType, short index)
A9A8   void GetResInfo(Handle theResource, short *theID, ResType *theType, Str255 name)
A9A6   short GetResAttrs(Handle theResource)
A9A5   long GetResourceSizeOnDisk(Handle theResource)
A821   long GetMaxResourceSize(Handle theResource) =GetResourceSizeOnDisk
A9AB   void AddResource(Handle theData, ResType theType, short theID, ConstStr255Param name)
A9AA   void ChangedResource(Handle theResource)
A9AD   void RemoveResource(Handle theResource)
A9B0   void WriteResource(Handle theResource)
A999   void UpdateResFile(short refNum)
A9A9   void SetResInfo(Handle theResource, short theID, ConstStr255Param name)
A9A7   void SetResAttrs(Handle theResource, short attrs)
A9F6   short GetResFileAttrs(short refNum)
A9F7   void SetResFileAttrs(short refNum, short attrs)
A9C1   short UniqueID(ResType theType)
A810   short Unique1ID(ResType theType)
A993   void SetResPurge(Boolean install)

# ---- Toolbox Utilities, Segment Loader, debugging ----
A9BA ! StringHandle GetString(short stringID)
A906   StringHandle NewString(ConstStr255Param theString)
A907   void SetString(StringHandle theString, ConstStr255Param strNew)
A86A   short HiWord(long x)
A86B   short LoWord(long x)
A869   long FixRatio(short numer, short denom)
A868   long FixMul(long a, long b)
A86C   short FixRound(long x)
A9E0 ! long Munger(Handle h, long offset, const void *ptr1, long len1, const void *ptr2, long len2)
A9B9 ! CursHandle GetCursor(short cursorID)
A9BB ! Handle GetIcon(short iconID)
A9B8 ! PatHandle GetPattern(short patternID)
A9F0 ! void LoadSeg(short segID)
A9F1 ! void UnloadSeg(void *routineAddr)
A9F4 ! void ExitToShell(void)
A9F5 ! void GetAppParms(Str255 apName, short *apRefNum, Handle *apParam)
A816 ! void Pack8(void)
A9FF ! void Debugger(void)
ABFF ! void DebugStr(ConstStr255Param debuggerMsg)
A89F ! void Unimplemented(void)

# ---- Scrap Manager (8i, toolbox/scrap.c) ----
A9FC   long ZeroScrap(void)
A9FE   long PutScrap(long length, ResType theType, void *source)
A9FD   long GetScrap(Handle hDest, ResType theType, long *offset)
A9FB   long LoadScrap(void)
A9FA   long UnloadScrap(void)
A9F9   Ptr InfoScrap(void)

# ---- more of the Toolbox (8i) ----
A80B   long PopUpMenuSelect(MenuHandle menu, short top, short left, short popUpItem)
A951   void InsertResMenu(MenuHandle theMenu, ResType theType, short afterItem)
A809   short GetCVariant(ControlHandle theControl) =GetControlVariant
A80A   short GetWVariant(WindowPtr theWindow)
A967 ! void DragControl(ControlHandle theControl, Point startPt, const Rect *limitRect, const Rect *slopRect, short axis)
A979 ! void CouldDialog(short dialogID)
A97A ! void FreeDialog(short dialogID)
A989 ! void CouldAlert(short alertID)
A98A ! void FreeAlert(short alertID)
A98C ! void ErrorSound(void *soundProc)
A8CF ! void PackBits(Ptr *srcPtr, Ptr *dstPtr, short srcBytes)
A8D0 ! void UnpackBits(Ptr *srcPtr, Ptr *dstPtr, short dstBytes)
A866 ! void StuffHex(void *thingPtr, ConstStr255Param s)
A9C3 ! long KeyTranslate(const void *transData, short keycode, long *state)

# ---- International Utilities (Pack6, the selector pushed after the parameters; toolbox/intl.c) ----
A9ED/00 ! void IUDateString(long dateTime, short longFlag, Str255 result)
A9ED/02 ! void IUTimeString(long dateTime, Boolean wantSeconds, Str255 result)
A9ED/04 ! Boolean IUMetric(void)
A9ED/06 ! Handle IUGetIntl(short theID)
A9ED/08 ! void IUSetIntl(short refNum, short theID, Handle intlHandle)
A9ED/0A ! short IUMagString(const void *aPtr, const void *bPtr, short aLen, short bLen)
A9ED/0C ! short IUMagIDString(const void *aPtr, const void *bPtr, short aLen, short bLen)
A9ED/0E ! void IUDatePString(long dateTime, short longFlag, Str255 result, Handle intlHandle)
A9ED/10 ! void IUTimePString(long dateTime, Boolean wantSeconds, Str255 result, Handle intlHandle)
A9ED/18 ! void IUClearCache(void)
A9ED/1A ! short IUMagPString(const void *aPtr, const void *bPtr, short aLen, short bLen, Handle itl2Handle)
A9ED/1C ! short IUMagIDPString(const void *aPtr, const void *bPtr, short aLen, short bLen, Handle itl2Handle)

# ---- Process Manager and temporary memory (_OSDispatch, the selector pushed after the parameters) ----
A88F/15 ! long TempMaxMem(long *grow)
A88F/16 ! Ptr TempTopMem(void)
A88F/18 ! long TempFreeMem(void)
A88F/1D ! Handle TempNewHandle(long logicalSize, short *resultCode)
A88F/1E ! void TempHLock(Handle h, short *resultCode)
A88F/1F ! void TempHUnlock(Handle h, short *resultCode)
A88F/20 ! void TempDisposeHandle(Handle h, short *resultCode)
A88F/37 ! OSErr GetCurrentProcess(void *PSN)
A88F/38 ! OSErr GetNextProcess(void *PSN)
A88F/39 ! OSErr GetFrontProcess(void *PSN)
A88F/3A ! OSErr GetProcessInformation(const void *PSN, void *info)
A88F/3B ! OSErr SetFrontProcess(const void *PSN)
A88F/3C ! OSErr WakeUpProcess(const void *PSN)
A88F/3D ! OSErr SameProcess(const void *PSN1, const void *PSN2, Boolean *result)

# ---- Styled TextEdit calls (_TEDispatch, the selector pushed after the parameters).
# Ninefold's TextEdit is monostyled: these do what Inside Macintosh: Text says
# they do on a record made by TENew (mac68k/moretraps.inc) ----
A83D/00 ! void TEStylePaste(TEHandle hTE)
A83D/01 ! void TESetStyle(short mode, const void *newStyle, Boolean fRedraw, TEHandle hTE)
A83D/02 ! void TEReplaceStyle(short mode, const void *oldStyle, const void *newStyle, Boolean fRedraw, TEHandle hTE)
A83D/03 ! void TEGetStyle(short offset, void *theStyle, short *lineHeight, short *fontAscent, TEHandle hTE)
A83D/04 ! Handle TEGetStyleHandle(TEHandle hTE)
A83D/05 ! void TESetStyleHandle(Handle theHandle, TEHandle hTE)
A83D/06 ! Handle TEGetStyleScrapHandle(TEHandle hTE)
A83D/07 ! void TEStyleInsert(const void *text, long length, Handle hST, TEHandle hTE)
A83D/08 ! long TEGetPoint(short offset, TEHandle hTE)
A83D/09 ! long TEGetHeight(long endLine, long startLine, TEHandle hTE)
A83D/0A ! Boolean TEContinuousStyle(short *mode, void *aStyle, TEHandle hTE)
A83D/0B ! void TEUseStyleScrap(long rangeStart, long rangeEnd, Handle newStyles, Boolean fRedraw, TEHandle hTE)
A83D/0C ! void TECustomHook(short which, void *addr, TEHandle hTE)
A83D/0D ! long TENumStyles(long rangeStart, long rangeEnd, TEHandle hTE)
A83D/0E ! short TEFeatureFlag(short feature, short action, TEHandle hTE)

# ---- Folder Manager (_AliasDispatch, the selector in D0; Inside Macintosh: Files) ----
A823:00 ! OSErr FindFolder(short vRefNum, OSType folderType, Boolean createFolder, short *foundVRefNum, long *foundDirID)
A823:02 ! OSErr NewAlias(const FSSpec *fromFile, const FSSpec *target, Handle *alias)
A823:08 ! OSErr NewAliasMinimal(const FSSpec *target, Handle *alias)
A823:03 ! OSErr ResolveAlias(const FSSpec *fromFile, Handle alias, FSSpec *target, Boolean *wasChanged)

# ---- Drag Manager (_DragDispatch, the selector in D0; Inside Macintosh: Drag
# and Drop). Names, selectors and parameters as in the Multiversal Interfaces
# (DragMgr.yaml). DragRef is a pointer, DragItemRef a long.
ABED:01 ! OSErr InstallTrackingHandler(ProcPtr trackingHandler, WindowPtr theWindow, void *handlerRefCon)
ABED:02 ! OSErr InstallReceiveHandler(ProcPtr receiveHandler, WindowPtr theWindow, void *handlerRefCon)
ABED:03 ! OSErr RemoveTrackingHandler(ProcPtr trackingHandler, WindowPtr theWindow)
ABED:04 ! OSErr RemoveReceiveHandler(ProcPtr receiveHandler, WindowPtr theWindow)
ABED:05 ! OSErr NewDrag(Ptr *theDrag)
ABED:06 ! OSErr DisposeDrag(Ptr theDrag)
ABED:07 ! OSErr AddDragItemFlavor(Ptr theDrag, long theItemRef, OSType theType, const void *dataPtr, Size dataSize, long theFlags)
ABED:09 ! OSErr SetDragItemFlavorData(Ptr theDrag, long theItemRef, OSType theType, const void *dataPtr, Size dataSize, long dataOffset)
ABED:0A ! OSErr SetDragSendProc(Ptr theDrag, ProcPtr sendProc, void *dragSendRefCon)
ABED:0B ! OSErr SetDragInputProc(Ptr theDrag, ProcPtr inputProc, void *dragInputRefCon)
ABED:0C ! OSErr SetDragDrawingProc(Ptr theDrag, ProcPtr drawingProc, void *dragDrawingRefCon)
ABED:0D ! OSErr TrackDrag(Ptr theDrag, const EventRecord *theEvent, RgnHandle theRegion)
ABED:0E ! OSErr CountDragItems(Ptr theDrag, short *numItems)
ABED:0F ! OSErr GetDragItemReferenceNumber(Ptr theDrag, short index, long *theItemRef)
ABED:10 ! OSErr CountDragItemFlavors(Ptr theDrag, long theItemRef, short *numFlavors)
ABED:11 ! OSErr GetFlavorType(Ptr theDrag, long theItemRef, short index, OSType *theType)
ABED:12 ! OSErr GetFlavorFlags(Ptr theDrag, long theItemRef, OSType theType, long *theFlags)
ABED:13 ! OSErr GetFlavorDataSize(Ptr theDrag, long theItemRef, OSType theType, Size *dataSize)
ABED:14 ! OSErr GetFlavorData(Ptr theDrag, long theItemRef, OSType theType, void *dataPtr, Size *dataSize, long dataOffset)
ABED:15 ! OSErr GetDragItemBounds(Ptr theDrag, long theItemRef, Rect *itemBounds)
ABED:16 ! OSErr SetDragItemBounds(Ptr theDrag, long theItemRef, const Rect *itemBounds)
ABED:17 ! OSErr GetDropLocation(Ptr theDrag, void *dropLocation)
ABED:18 ! OSErr SetDropLocation(Ptr theDrag, const void *dropLocation)
ABED:19 ! OSErr GetDragAttributes(Ptr theDrag, long *flags)
ABED:1A ! OSErr GetDragMouse(Ptr theDrag, Point *mouse, Point *globalPinnedMouse)
ABED:1B ! OSErr SetDragMouse(Ptr theDrag, Point globalPinnedMouse)
ABED:1C ! OSErr GetDragOrigin(Ptr theDrag, Point *globalInitialMouse)
ABED:1D ! OSErr GetDragModifiers(Ptr theDrag, short *modifiers, short *mouseDownModifiers, short *mouseUpModifiers)
ABED:1E ! OSErr ShowDragHilite(Ptr theDrag, RgnHandle hiliteFrame, Boolean inside)
ABED:1F ! OSErr HideDragHilite(Ptr theDrag)
ABED:20 ! OSErr DragPreScroll(Ptr theDrag, short dH, short dV)
ABED:21 ! OSErr DragPostScroll(Ptr theDrag)
ABED:22 ! OSErr UpdateDragHilite(Ptr theDrag, RgnHandle updateRgn)
ABED:23 ! Boolean WaitMouseMoved(Point initialMouse)
ABED:24 ! OSErr ZoomRects(const Rect *fromRect, const Rect *toRect, short zoomSteps, short acceleration)
ABED:25 ! OSErr ZoomRegion(RgnHandle region, Point zoomDistance, short zoomSteps, short acceleration)
ABED:26 ! OSErr GetDragHiliteColor(WindowPtr window, RGBColor *color)
ABED:27 ! OSErr SetDragImage(Ptr theDrag, PixMapHandle imagePixMap, RgnHandle imageRgn, Point imageOffsetPt, long theImageFlags)
ABED:28 ! OSErr ChangeDragBehaviors(Ptr theDrag, long inBehaviorsToSet, long inBehaviorsToClear)

# ---- Dialog Manager (_DialogDispatch, the selector in D0) ----
AA68:03 ! OSErr GetStdFilterProc(long *theProc)
AA68:04 ! OSErr SetDialogDefaultItem(DialogPtr theDialog, short newItem)
AA68:05 ! OSErr SetDialogCancelItem(DialogPtr theDialog, short newItem)
AA68:06 ! OSErr SetDialogTracksCursor(DialogPtr theDialog, Boolean tracks)

# ---- Sound Manager (toolbox/sound.c; Inside Macintosh: Sound) ----
A807 ! OSErr SndNewChannel(SndChannelPtr *chan, short synth, long init, void *userRoutine)
A801 ! OSErr SndDisposeChannel(SndChannelPtr chan, Boolean quietNow)
A803 ! OSErr SndDoCommand(SndChannelPtr chan, const SndCommand *cmd, Boolean noWait)
A804 ! OSErr SndDoImmediate(SndChannelPtr chan, const SndCommand *cmd)
A805 ! OSErr SndPlay(SndChannelPtr chan, Handle sndHdl, Boolean async)
A806 ! OSErr SndControl(short id, SndCommand *cmd)
A802 ! OSErr SndAddModifier(SndChannelPtr chan, void *modifier, short id, long init)

# ---- Resource Manager: opening and creating resource files (by name) ----
A997 ! short OpenResFile(ConstStr255Param fileName)
A9C4 ! short OpenRFPerm(ConstStr255Param fileName, short vRefNum, SignedByte permission)
A81A ! short HOpenResFile(short vRefNum, long dirID, ConstStr255Param fileName, SignedByte permission)
A9B1 ! void CreateResFile(ConstStr255Param fileName)
A81B ! void HCreateResFile(short vRefNum, long dirID, ConstStr255Param fileName)

# ---- File Manager, FSSpec calls (_HighLevelFSDispatch, the selector in D0) ----
AA52:01 ! OSErr FSMakeFSSpec(short vRefNum, long dirID, ConstStr255Param fileName, FSSpec *spec)
AA52:02 ! OSErr FSpOpenDF(const FSSpec *spec, SignedByte permission, short *refNum)
AA52:03 ! OSErr FSpOpenRF(const FSSpec *spec, SignedByte permission, short *refNum)
AA52:04 ! OSErr FSpCreate(const FSSpec *spec, OSType creator, OSType fileType, ScriptCode scriptTag)
AA52:05 ! OSErr FSpDirCreate(const FSSpec *spec, ScriptCode scriptTag, long *createdDirID)
AA52:06 ! OSErr FSpDelete(const FSSpec *spec)
AA52:07 ! OSErr FSpGetFInfo(const FSSpec *spec, FInfo *fndrInfo)
AA52:08 ! OSErr FSpSetFInfo(const FSSpec *spec, const FInfo *fndrInfo)
AA52:09 ! OSErr FSpSetFLock(const FSSpec *spec)
AA52:0A ! OSErr FSpRstFLock(const FSSpec *spec)
AA52:0B ! OSErr FSpRename(const FSSpec *spec, ConstStr255Param newName)
AA52:0C ! OSErr FSpCatMove(const FSSpec *source, const FSSpec *dest)
AA52:0D ! short FSpOpenResFile(const FSSpec *spec, SignedByte permission)
AA52:0E ! void FSpCreateResFile(const FSSpec *spec, OSType creator, OSType fileType, ScriptCode scriptTag)
AA52:0F ! OSErr FSpExchangeFiles(const FSSpec *source, const FSSpec *dest)

# ---- Standard File (Pack3, the selector pushed after the parameters) ----
A9E7/00 ! void LActivate(Boolean act, ListHandle lHandle)
A9E7/04 ! short LAddColumn(short count, short colNum, ListHandle lHandle)
A9E7/08 ! short LAddRow(short count, short rowNum, ListHandle lHandle)
A9E7/0C ! void LAddToCell(const void *dataPtr, short dataLen, Cell theCell, ListHandle lHandle)
A9E7/10 ! void LAutoScroll(ListHandle lHandle)
A9E7/14 ! void LCellSize(Point cSize, ListHandle lHandle)
A9E7/18 ! Boolean LClick(Point pt, short modifiers, ListHandle lHandle)
A9E7/1C ! void LClrCell(Cell theCell, ListHandle lHandle)
A9E7/20 ! void LDelColumn(short count, short colNum, ListHandle lHandle)
A9E7/24 ! void LDelRow(short count, short rowNum, ListHandle lHandle)
A9E7/28 ! void LDispose(ListHandle lHandle)
A9E7/2C ! void LSetDrawingMode(Boolean drawIt, ListHandle lHandle)
A9E7/30 ! void LDraw(Cell theCell, ListHandle lHandle)
A9E7/34 ! void LGetCellDataLocation(short *offset, short *len, Cell theCell, ListHandle lHandle)
A9E7/38 ! void LGetCell(void *dataPtr, short *dataLen, Cell theCell, ListHandle lHandle)
A9E7/3C ! Boolean LGetSelect(Boolean next, Cell *theCell, ListHandle lHandle)
A9E7/40 ! long LLastClick(ListHandle lHandle)
A9E7/44 ! ListHandle LNew(const Rect *rView, const Rect *dataBounds, Point cSize, short theProc, WindowPtr theWindow, Boolean drawIt, Boolean hasGrow, Boolean scrollHoriz, Boolean scrollVert)
A9E7/48 ! Boolean LNextCell(Boolean hNext, Boolean vNext, Cell *theCell, ListHandle lHandle)
A9E7/4C ! void LRect(Rect *cellRect, Cell theCell, ListHandle lHandle)
A9E7/50 ! void LScroll(short dCols, short dRows, ListHandle lHandle)
A9E7/54 ! Boolean LSearch(const void *dataPtr, short dataLen, void *searchProc, Cell *theCell, ListHandle lHandle)
A9E7/58 ! void LSetCell(const void *dataPtr, short dataLen, Cell theCell, ListHandle lHandle)
A9E7/5C ! void LSetSelect(Boolean setIt, Cell theCell, ListHandle lHandle)
A9E7/60 ! void LSize(short listWidth, short listHeight, ListHandle lHandle)
A9E7/64 ! void LUpdate(RgnHandle theRgn, ListHandle lHandle)
A9EA/01 ! void SFPutFile(Point where, ConstStr255Param prompt, ConstStr255Param origName, DlgHookProc dlgHook, SFReply *reply)
A9EA/02 ! void SFGetFile(Point where, ConstStr255Param prompt, FileFilterProc fileFilter, short numTypes, ConstSFTypeListPtr typeList, DlgHookProc dlgHook, SFReply *reply)
A9EA/03 ! void SFPPutFile(Point where, ConstStr255Param prompt, ConstStr255Param origName, DlgHookProc dlgHook, SFReply *reply, short dlgID, ModalFilterProc filterProc)
A9EA/04 ! void SFPGetFile(Point where, ConstStr255Param prompt, FileFilterProc fileFilter, short numTypes, ConstSFTypeListPtr typeList, DlgHookProc dlgHook, SFReply *reply, short dlgID, ModalFilterProc filterProc)
A9EA/05 ! void StandardPutFile(ConstStr255Param prompt, ConstStr255Param defaultName, StandardFileReply *reply)
A9EA/06 ! void StandardGetFile(FileFilterProc fileFilter, short numTypes, ConstSFTypeListPtr typeList, StandardFileReply *reply)
A9EA/07 ! void CustomPutFile(ConstStr255Param prompt, ConstStr255Param defaultName, StandardFileReply *reply, short dlgID, Point where, DlgHookProc dlgHook, ModalFilterProc filterProc, short *activeList, void *activate, void *yourDataPtr)
A9EA/08 ! void CustomGetFile(FileFilterProc fileFilter, short numTypes, ConstSFTypeListPtr typeList, StandardFileReply *reply, short dlgID, Point where, DlgHookProc dlgHook, ModalFilterProc filterProc, short *activeList, void *activate, void *yourDataPtr)
# ---- wider compatibility (12, mac68k/compattraps.inc) ----
A849 ! long FracSqrt(long x)
A848 ! long FracSin(long x)
A847 ! long FracCos(long x)
A818 ! long FixATan2(long x, long y)
A84D ! long FixDiv(long x, long y)
A84A ! long FracMul(long x, long y)
A84B ! long FracDiv(long x, long y)
A83F ! long Long2Fix(long x)
A840 ! long Fix2Long(long x)
A841 ! long Fix2Frac(long x)
A842 ! long Frac2Fix(long x)
A858 ! long BitAnd(long a, long b)
A85B ! long BitOr(long a, long b)
A859 ! long BitXor(long a, long b)
A85A ! long BitNot(long a)
A85C ! long BitShift(long a, short n)
A85D ! Boolean BitTst(const void *bytePtr, long bitNum)
A85E ! void BitSet(void *bytePtr, long bitNum)
A85F ! void BitClr(void *bytePtr, long bitNum)
A867 ! void LongMul(long a, long b, void *result)
A94F ! long DeltaPoint(Point a, Point b)
A94E ! long PinRect(const Rect *r, Point p)
A8C3 ! void PtToAngle(const Rect *r, Point p, short *angle)
A814 ! void SetFractEnable(Boolean enable)
A834 ! void SetFScaleDisable(Boolean disable)
A94A ! void SetMenuFlash(short count)
A9E5 ! void InitPack(short packID)
A9E6 ! void InitAllPacks(void)
A9B7 ! void CloseDeskAcc(short refNum)
AA23 ! void CharExtra(long extra)
A9C2 ! Boolean SystemEdit(short editCmd)
A81D ! void InvalMenuBar(void)
AA48 ! void GetCWMgrPort(GrafPtr *wPort)
A83E ! TEHandle TEStyleNew(const Rect *destRect, const Rect *viewRect)
A812 ! void TEPinScroll(short dh, short dv, TEHandle hTE)
A813 ! void TEAutoView(Boolean autoView, TEHandle hTE)
# outline fonts (_FontDispatch; Ninefold's fonts are all bitmaps or smoothed strikes)
A854:00 ! Boolean IsOutline(Point numer, Point denom)
A854:01 ! void SetOutlinePreferred(Boolean outlinePreferred)
A854:09 ! Boolean GetOutlinePreferred(void)
A854:0A ! void SetPreserveGlyph(Boolean preserveGlyph)
A854:0B ! Boolean GetPreserveGlyph(void)
A854:0C ! OSErr FlushFonts(void)
# part of a resource (_ResourceDispatch)
A822:01 ! void ReadPartialResource(Handle theResource, long offset, void *buffer, long count)
# the Help menu (_Pack14, the Help Manager: Ninefold has none)
A830:0200 ! OSErr HMGetHelpMenuHandle(Handle *mh)
# an icon family by resource ID (_IconDispatch)
ABC9:0500 ! OSErr PlotIconID(const Rect *theRect, short align, short transform, short theResID)
A855 ! void ShieldCursor(const Rect *shieldRect, Point offsetPt)

# ---- Colour QuickDraw: ports, PixMaps, screen devices, colours (mac68k/cqd.inc) ----
AA00 ! void OpenCPort(CGrafPtr port)
AA01 ! void InitCPort(CGrafPtr port)
AA02 ! void CloseCPort(CGrafPtr port)
AA03 ! PixMapHandle NewPixMap(void)
AA04 ! void DisposePixMap(PixMapHandle pm)
AA05 ! void CopyPixMap(PixMapHandle srcPM, PixMapHandle dstPM)
AA06 ! void SetPortPix(PixMapHandle pm)
# colour pixel patterns (quickdraw.c)
AA07   PixPatHandle NewPixPat(void)
AA08   void DisposePixPat(PixPatHandle pp)
AA09   void CopyPixPat(PixPatHandle srcPP, PixPatHandle dstPP)
AA0A   void PenPixPat(PixPatHandle pp)
AA0B   void BackPixPat(PixPatHandle pp)
AA0C   PixPatHandle GetPixPat(short patID)
AA0D   void MakeRGBPat(PixPatHandle pp, const RGBColor *myColor)
AA0E   void FillCRect(const Rect *r, PixPatHandle pp)
AA0F   void FillCOval(const Rect *r, PixPatHandle pp)
AA10   void FillCRoundRect(const Rect *r, short ovalWidth, short ovalHeight, PixPatHandle pp)
AA11   void FillCArc(const Rect *r, short startAngle, short arcAngle, PixPatHandle pp)
AA12   void FillCRgn(RgnHandle rgn, PixPatHandle pp)
AA13   void FillCPoly(PolyHandle poly, PixPatHandle pp)
AA27 ! GDHandle GetMaxDevice(const Rect *globalRect)
AA28 ! long GetCTSeed(void)
AA29 ! GDHandle GetDeviceList(void)
AA2A ! GDHandle GetMainDevice(void)
AA2B ! GDHandle GetNextDevice(GDHandle curDevice)
AA2C ! Boolean TestDeviceAttribute(GDHandle gdh, short attribute)
AA2D ! void SetDeviceAttribute(GDHandle gdh, short attribute, Boolean value)
AA31 ! void SetGDevice(GDHandle gd)
AA32 ! GDHandle GetGDevice(void)
AA33 ! long Color2Index(const RGBColor *myColor)
AA34 ! void Index2Color(long index, RGBColor *aColor)
AA35 ! void InvertColor(RGBColor *myColor)
AA36 ! Boolean RealColor(const RGBColor *color)
AA18 ! CTabHandle GetCTable(short ctID)
AA24 ! void DisposeCTable(CTabHandle cTable)
AA1E ! CIconHandle GetCIcon(short iconID)
AA1F ! void PlotCIcon(const Rect *theRect, CIconHandle theIcon)
AA25 ! void DisposeCIcon(CIconHandle theIcon)
AA40 ! short QDError(void)
AA21 ! void OpColor(const RGBColor *color)
AA22 ! void HiliteColor(const RGBColor *color)
ABCA ! void DeviceLoop(RgnHandle drawingRgn, DeviceLoopDrawingUPP drawingProc, long userData, long flags)
AAA2:0A14 ! short HasDepth(GDHandle gd, short depth, short whichFlags, short flags)
AAA2:0A13 ! OSErr SetDepth(GDHandle gd, short depth, short whichFlags, short flags)
AAA2:0015 ! short PMgrVersion(void)
AAA2:0000 ! long Entry2Index(short entry)
# offscreen graphics worlds (_QDExtensions, a long selector in D0: parameter bytes, routine)
AB1D:00160000 ! QDErr NewGWorld(GWorldPtr *offscreenGWorld, short pixelDepth, const Rect *boundsRect, CTabHandle cTable, GDHandle aGDevice, long flags)
AB1D:00040001 ! Boolean LockPixels(PixMapHandle pm)
AB1D:00040002 ! void UnlockPixels(PixMapHandle pm)
AB1D:00160003 ! long UpdateGWorld(GWorldPtr *offscreenGWorld, short pixelDepth, const Rect *boundsRect, CTabHandle cTable, GDHandle aGDevice, long flags)
AB1D:00040004 ! void DisposeGWorld(GWorldPtr offscreenGWorld)
AB1D:00080005 ! void GetGWorld(CGrafPtr *port, GDHandle *gdh)
AB1D:00080006 ! void SetGWorld(CGrafPtr port, GDHandle gdh)
AB1D:00040007 ! void CTabChanged(CTabHandle ctab)
AB1D:00040008 ! void PixPatChanged(PixPatHandle ppat)
AB1D:00040009 ! void PortChanged(GrafPtr port)
AB1D:0004000A ! void GDeviceChanged(GDHandle gdh)
AB1D:0004000B ! void AllowPurgePixels(PixMapHandle pm)
AB1D:0004000C ! void NoPurgePixels(PixMapHandle pm)
AB1D:0004000D ! long GetPixelsState(PixMapHandle pm)
AB1D:0008000E ! void SetPixelsState(PixMapHandle pm, long state)
AB1D:0004000F ! Ptr GetPixBaseAddr(PixMapHandle pm)
AB1D:00040012 ! GDHandle GetGWorldDevice(GWorldPtr offscreenGWorld)
AB1D:00040013 ! Boolean QDDone(GrafPtr port)
AB1D:00000014 ! long OffscreenVersion(void)
AB1D:00040016 ! Boolean PixMap32Bit(PixMapHandle pm)
AB1D:00040017 ! PixMapHandle GetGWorldPixMap(GWorldPtr offscreenGWorld)
# the Palette Manager (a direct screen: palettes give colours, change none)
AA90 ! void InitPalettes(void)
AA91 ! PaletteHandle NewPalette(short entries, CTabHandle srcColors, short srcUsage, short srcTolerance)
AA92 ! PaletteHandle GetNewPalette(short paletteID)
AA93 ! void DisposePalette(PaletteHandle srcPalette)
AA94 ! void ActivatePalette(WindowPtr srcWindow)
AA95 ! void NSetPalette(WindowPtr dstWindow, PaletteHandle srcPalette, short nCUpdates)
AA96 ! PaletteHandle GetPalette(WindowPtr srcWindow)
AA97 ! void PmForeColor(short dstEntry)
AA98 ! void PmBackColor(short dstEntry)
AA9B ! void GetEntryColor(PaletteHandle srcPalette, short srcEntry, RGBColor *dstRGB)
AA9C ! void SetEntryColor(PaletteHandle dstPalette, short dstEntry, const RGBColor *srcRGB)
AA9D ! void GetEntryUsage(PaletteHandle srcPalette, short srcEntry, short *dstUsage, short *dstTolerance)
AA9E ! void SetEntryUsage(PaletteHandle dstPalette, short dstEntry, short srcUsage, short srcTolerance)

# ---- the Print Manager (_PrGlue, a long selector pushed last; mac68k/printing.inc) ----
A8FD@BA000000 ! short PrError(void)
A8FD@C0000200 ! void PrSetError(short iErr)
A8FD@C8000000 ! void PrOpen(void)
A8FD@D0000000 ! void PrClose(void)
A8FD@80000000 ! void PrDrvrOpen(void)
A8FD@88000000 ! void PrDrvrClose(void)
A8FD@A0000E00 ! void PrCtlCall(short iWhichCtl, long lParam1, long lParam2, long lParam3)
A8FD@94000000 ! Handle PrDrvrDCE(void)
A8FD@9A000000 ! short PrDrvrVers(void)
A8FD@20040480 ! void PrintDefault(THPrint hPrint)
A8FD@52040498 ! Boolean PrValidate(THPrint hPrint)
A8FD@2A040484 ! Boolean PrStlDialog(THPrint hPrint)
A8FD@32040488 ! Boolean PrJobDialog(THPrint hPrint)
A8FD@3C04040C ! TPPrDlg PrStlInit(THPrint hPrint)
A8FD@44040410 ! TPPrDlg PrJobInit(THPrint hPrint)
A8FD@4A040894 ! Boolean PrDlgMain(THPrint hPrint, ProcPtr pDlgInit)
A8FD@5804089C ! void PrJobMerge(THPrint hPrintSrc, THPrint hPrintDst)
A8FD@04000C00 ! TPPrPort PrOpenDoc(THPrint hPrint, TPPrPort pPrPort, Ptr pIOBuf)
A8FD@08000484 ! void PrCloseDoc(TPPrPort pPrPort)
A8FD@10000808 ! void PrOpenPage(TPPrPort pPrPort, TPRect pPageFrame)
A8FD@1800040C ! void PrClosePage(TPPrPort pPrPort)
A8FD@60051480 ! void PrPicFile(THPrint hPrint, TPPrPort pPrPort, Ptr pIOBuf, Ptr pDevBuf, TPrStatus *prStatus)
A8FD@70070480 ! void PrGeneral(Ptr pData)
"""

# Traps that take a selector and dispatch on it: the dispatcher's routine
# for each (sp_Name). Their calls are the TRAPS lines with "WORD:SS" (the
# selector in D0) or "WORD/SS" (the selector pushed as a word last); a
# 4- or 8-digit selector after ':' goes in D0 as a word or a long, and
# "WORD@SSSSSSSS" pushes a long selector last (the Print Manager's _PrGlue).
SELECTOR_DISPATCH = {0xAA52: "HighLevelFSDispatch", 0xA9EA: "Pack3", 0xA9E7: "Pack0", 0xA9ED: "Pack6",
                     0xA88F: "OSDispatch", 0xAA68: "DialogDispatch", 0xA83D: "TEDispatch", 0xA823: "AliasDispatch",
                     0xABED: "DragDispatch",
                     # long selectors, written by hand (no SDK prototypes yet)
                     0xA8B5: "ScriptUtil", 0xA8FD: "PrGlue", 0xA800: "SoundDispatch",
                     0xAB1D: "QDExtensions", 0xAAA2: "PaletteDispatch",
                     0xA854: "FontDispatch", 0xA822: "ResourceDispatch", 0xA830: "Pack14",
                     0xABC9: "IconDispatch"}

# Toolbox traps that take their parameters in registers: written by hand
# in dispatch.c, and in sdk68k/osglue.s for the SDK.
REG_TOOLBOX = {
    0xA9E1: "HandToHand", 0xA9E2: "PtrToXHand", 0xA9E3: "PtrToHand", 0xA9E4: "HandAndHand",
    0xA9EF: "PtrAndHand", 0xA9EE: "Pack7", 0xA9C6: "SecondsToDate", 0xA9C7: "DateToSeconds",
    0xA9EB: "Pack4", 0xA9EC: "Pack5",     # SANE: FP68K and Elems68K (src/sane)
}

# Operating System traps ($A0xx, the number is the low byte), written by
# hand in dispatch.c. The flag bits 9 and 10 (NewHandle,CLEAR,SYS) are not
# part of the number.
OS_TRAPS = {
    0x93: "Microseconds",
    0x1E: "NewPtr", 0x1F: "DisposePtr", 0x20: "SetPtrSize", 0x21: "GetPtrSize",
    0x22: "NewHandle", 0x23: "DisposeHandle", 0x24: "SetHandleSize", 0x25: "GetHandleSize",
    0x26: "HandleZone", 0x27: "ReallocateHandle", 0x28: "RecoverHandle", 0x29: "HLock",
    0x2A: "HUnlock", 0x2B: "EmptyHandle", 0x2C: "InitApplZone", 0x2D: "SetApplLimit",
    0x2E: "BlockMove", 0x2F: "PostEvent", 0x30: "OSEventAvail", 0x31: "GetOSEvent",
    0x32: "FlushEvents", 0x36: "MoreMasters", 0x39: "ReadDateTime", 0x3B: "Delay",
    0x3C: "CmpString", 0x40: "ResrvMem", 0x49: "HPurge", 0x4A: "HNoPurge",
    0x4B: "SetGrowZone", 0x4C: "CompactMem", 0x4D: "PurgeMem", 0x54: "UprString",
    0x55: "StripAddress", 0x61: "MaxBlock", 0x62: "PurgeSpace", 0x63: "MaxApplZone",
    0x64: "MoveHHi", 0x65: "StackSpace", 0x66: "NewEmptyHandle", 0x67: "HSetRBit",
    0x68: "HClrRBit", 0x69: "HGetState", 0x6A: "HSetState", 0x1A: "GetZone",
    0x1B: "SetZone", 0x1C: "FreeMem", 0x1D: "MaxMem", 0x46: "GetTrapAddress",
    0x47: "SetTrapAddress", 0x90: "SysEnvirons", 0xAD: "Gestalt", 0x98: "HWPriv",
    0xBD: "FlushCodeCache",
}

# Traps an application may call that Ninefold does not have: named only so
# that the message when one is called says which. (Apple's trap numbers.)
KNOWN_MISSING = {
    0xA9F2: "Launch", 0xA9F3: "Chain",
    0xA9C9: "SysError",
}
# File Manager traps (Inside Macintosh: Files): src/toolbox/filemgr.c
for n, s in {0x00: "Open", 0x01: "Close", 0x02: "Read", 0x03: "Write", 0x07: "GetVolInfo",
             0x08: "Create", 0x09: "Delete", 0x0A: "OpenRF", 0x0B: "Rename", 0x0C: "GetFileInfo",
             0x0D: "SetFileInfo", 0x10: "Allocate", 0x11: "GetEOF", 0x12: "SetEOF", 0x13: "FlushVol",
             0x14: "GetVol", 0x15: "SetVol", 0x17: "Eject", 0x18: "GetFPos", 0x41: "SetFilLock",
             0x42: "RstFilLock", 0x44: "SetFPos", 0x45: "FlushFile", 0x60: "HFSDispatch"}.items():
    OS_TRAPS.setdefault(n, s)

# C type -> (dispatcher kind, bytes on the Pascal stack)
TYPES = {
    "short": ("w", 2), "Boolean": ("b", 2), "long": ("l", 4), "Point": ("pt", 4),
    "ResType": ("l", 4),
    "const Rect *": ("rect", 4), "Rect *": ("rect_io", 4),
    "Point *": ("pt_io", 4), "short *": ("w_io", 4), "Style *": ("c_io", 4),
    "ResType *": ("l_io", 4), "GrafPtr *": ("l_io", 4), "WindowPtr *": ("l_io", 4),
    "ControlHandle *": ("l_io", 4), "DialogPtr *": ("l_io", 4), "Handle *": ("l_io", 4),
    "ConstStr255Param": ("pstr", 4), "Str255": ("pstr", 4),
    "const Pattern *": ("pat", 4), "const RGBColor *": ("rgb", 4), "RGBColor *": ("rgb_io", 4),
    "EventRecord *": ("evt_io", 4), "const EventRecord *": ("evt", 4),
    "FontInfo *": ("fi_io", 4), "const Cursor *": ("cursor", 4), "KeyMap": ("keymap", 4),
    "const void *": ("data", 4), "void *": ("l", 4), "const BitMap *": ("l", 4),
    "IgnoredProc": ("ignore", 4), "ControlActionProc": ("l", 4), "ModalFilterProc": ("l", 4),
    # hand-written calls only (their sizes, for the SDK's glue)
    "SignedByte": ("b", 2), "OSType": ("l", 4), "ScriptCode": ("w", 2), "long *": ("l_io", 4),
    "FSSpec *": ("l", 4), "const FSSpec *": ("l", 4), "FInfo *": ("l", 4), "const FInfo *": ("l", 4),
    "SFReply *": ("l", 4), "StandardFileReply *": ("l", 4), "ConstSFTypeListPtr": ("l", 4),
    "FileFilterProc": ("l", 4), "DlgHookProc": ("l", 4), "PenState *": ("l", 4), "const PenState *": ("l", 4),
    "Cell": ("pt", 4), "Cell *": ("l", 4),
    "Ptr *": ("l", 4), "Boolean *": ("l", 4), "Ptr": ("l", 4),
    "SndChannelPtr": ("l", 4), "SndChannelPtr *": ("l", 4), "const SndCommand *": ("l", 4),
    "SndCommand *": ("l", 4),
    "GWorldPtr *": ("l", 4), "CGrafPtr *": ("l", 4), "GDHandle *": ("l", 4), "PixMapHandle *": ("l", 4),
    "TPRect": ("l", 4), "TPrStatus *": ("l", 4), "Size": ("l", 4),
    "OSType *": ("l", 4), "Size *": ("l", 4),
}
HANDLES = ("CGrafPtr", "GWorldPtr", "GDHandle", "PixMapHandle", "CTabHandle", "CIconHandle", "PaletteHandle", "PixPatHandle",
           "THPrint", "TPPrPort", "TPPrDlg", "DeviceLoopDrawingUPP", "ProcPtr",
           "GrafPtr", "RgnHandle", "PolyHandle", "WindowPtr", "MenuHandle", "Handle", "ControlHandle",
           "TEHandle", "DialogPtr", "StringHandle", "CursHandle", "PatHandle", "PicHandle", "ListHandle")
for h in HANDLES:
    TYPES[h] = ("l", 4)
RESULTS = {"void": "v", "short": "w", "OSErr": "w", "QDErr": "w", "Boolean": "b", "long": "l", "ControlActionProc": "l", "Ptr": "l"}
for h in HANDLES:
    RESULTS[h] = "l"

PROTO = re.compile(r"^([0-9A-F]{4})(?:([:/@])([0-9A-F]{8}|[0-9A-F]{4}|[0-9A-F]{2}))?\s+(!?)\s*(.+?)\s+(\w+)\((.*)\)\s*(?:=(\w+))?$")


class Trap:
    def __init__(self, word, special, result, name, params, native, how=None, sel=0):
        self.word, self.special, self.result, self.name = word, special, result, name
        self.params, self.native = params, native or name
        self.how, self.sel = how, sel           # selector: ':' in D0, '/' pushed last

    @property
    def argbytes(self):
        return sum(TYPES[t][1] for t, _ in self.params)


def parse():
    traps = []
    for line in TRAPS.strip().splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        m = PROTO.match(line)
        if not m:
            sys.exit("traps68k: cannot read: " + line)
        word, how, sel, special, result, name, plist, native = m.groups()
        params = []
        if plist.strip() != "void":
            for p in plist.split(","):
                p = p.strip()
                pm = re.match(r"^(.*?)(\w+)$", p)
                ctype = pm.group(1).strip()
                if ctype not in TYPES:
                    sys.exit("traps68k: %s: unknown parameter type '%s'" % (name, ctype))
                params.append((ctype, pm.group(2)))
        if result not in RESULTS:
            sys.exit("traps68k: %s: unknown result type '%s'" % (name, result))
        if how and (not special or int(word, 16) not in SELECTOR_DISPATCH):
            sys.exit("traps68k: %s: a selector call must be '!' and in SELECTOR_DISPATCH" % name)
        traps.append(Trap(int(word, 16), bool(special), result, name, params, native, how, int(sel or "0", 16)))
    words = [t.word for t in traps if not t.how] + list(REG_TOOLBOX) + list(SELECTOR_DISPATCH)
    if len(set(words)) != len(words):
        sys.exit("traps68k: a trap word is listed twice")
    for t in traps:
        if t.word < 0xA800:
            sys.exit("traps68k: %s: $%04X is not a Toolbox trap" % (t.name, t.word))
    return traps


# ---- the kernel's dispatcher ----
def c_arg(kind, off, i, pre, post):
    """C expression for one parameter at stack offset `off`; may add
    statements before (pre) and after (post) the call."""
    v = "a%d" % i
    if kind == "w":
        return "(int16_t)rd16(sp + %d)" % off
    if kind == "b":
        return "rd8(sp + %d) != 0" % off
    if kind == "l":
        return "rd32(sp + %d)" % off
    if kind == "ignore":
        return None
    if kind == "pt":
        return "arg_pt(sp + %d)" % off
    addr = "rd32(sp + %d)" % off
    direct = {"pstr": ("uint8_t *", 1), "data": ("void *", 1), "keymap": ("uint8_t *", 16),
              "pat": ("const Pattern *", 8)}
    if kind in direct:
        ctype, size = direct[kind]
        pre.append("%sq%d = arg_ptr(t, %s, %d);" % (ctype + ("" if ctype.endswith("*") else " "), i, addr, size))
        return "q%d" % i
    conv = {
        "rect": ("Rect", 8, "get_rect", None), "rect_io": ("Rect", 8, "get_rect", "put_rect"),
        "pt_io": ("Point", 4, "get_pt", "put_pt"), "w_io": ("int16_t", 2, "get_w", "put_w"),
        "c_io": ("int16_t", 1, "get_c", "put_c"), "l_io": ("uint32_t", 4, "get_l", "put_l"),
        "rgb": ("RGBColor", 6, "get_rgb", None), "rgb_io": ("RGBColor", 6, "get_rgb", "put_rgb"),
        "evt": ("EventRecord", 16, "get_evt", None), "evt_io": ("EventRecord", 16, "get_evt", "put_evt"),
        "fi_io": ("FontInfo", 8, "get_fi", "put_fi"), "cursor": ("Cursor", 68, "get_cursor", None),
    }[kind]
    ctype, size, get, put = conv
    pre.append("uint32_t p%d = %s; %s %s; bool h%d = arg_in(t, p%d, %d, &%s, sizeof %s, %s);"
               % (i, addr, ctype, v, i, i, size, v, v, get))
    if put:
        post.append("if (h%d) %s(p%d, &%s);" % (i, put, i, v))
    if put:
        return "&%s" % v                # out parameters always get somewhere to write
    return "h%d ? &%s : NULL" % (i, v)


def kernel(out):
    traps = parse()
    lines = ["/* Generated by tools/traps68k.py from its table: do not edit. */\n"]
    for w, n in sorted(SELECTOR_DISPATCH.items()):
        lines.append("static void sp_%s(struct trapctx *t);\n" % n)
    for t in traps:
        if t.how:
            continue
        if t.special:
            lines.append("static void sp_%s(struct trapctx *t);\n" % t.name)
            continue
        pre, post, args = [], [], []
        off = t.argbytes
        for i, (ctype, _) in enumerate(t.params):
            kind, size = TYPES[ctype]
            off -= size
            a = c_arg(kind, off, i, pre, post)
            if a is not None:
                args.append(a)
        call = "%s(%s)" % (t.native, ", ".join(args))
        r = RESULTS[t.result]
        body = ["    uint32_t sp = t->sp;"] + ["    " + p for p in pre]
        if pre:
            body.append("    if (t->failed) return;")
        if r == "v":
            body.append("    %s;" % call)
        else:
            body.append("    %s r = %s;" % ({"w": "int16_t", "b": "bool", "l": "uint32_t"}[r], call))
        body += ["    " + p for p in post]
        body.append("    t->sp = sp + %d;" % t.argbytes)
        if r == "w":
            body.append("    wr16(t->sp, (uint16_t)r);")
        elif r == "b":
            body.append("    wr8(t->sp, r ? 1 : 0);")
        elif r == "l":
            body.append("    wr32(t->sp, r);")
        lines.append("static void tb_%s(struct trapctx *t)\n{\n%s\n}\n" % (t.name, "\n".join(body)))
    lines.append("\nstatic const struct tbtrap tb_traps[] = {\n")
    for w, n in sorted(SELECTOR_DISPATCH.items()):
        lines.append("    { 0x%03x, 0, 0, sp_%s, \"%s\" },\n" % (w & 0x3ff, n, n))
    for t in traps:
        if t.how:
            continue
        fn = ("sp_" if t.special else "tb_") + t.name
        lines.append("    { 0x%03x, %d, %d, %s, \"%s\" },\n"
                     % (t.word & 0x3ff, t.argbytes, {"v": 0, "w": 2, "b": 2, "l": 4}[RESULTS[t.result]],
                        fn, t.name))
    lines.append("};\n\nstatic const struct trapname reg_names[] = {\n")
    for w, n in sorted(REG_TOOLBOX.items()):
        lines.append("    { 0x%04x, \"%s\" },\n" % (w, n))
    lines.append("};\n\nstatic const struct trapname os_names[] = {\n")
    for w, n in sorted(OS_TRAPS.items()):
        lines.append("    { 0x%02x, \"%s\" },\n" % (w, n))
    lines.append("};\n\nstatic const struct trapname missing_names[] = {\n")
    for w, n in sorted(KNOWN_MISSING.items()):
        lines.append("    { 0x%04x, \"%s\" },\n" % (w, n))
    lines.append("};\n\n/* calls by selector: trap word, selector, parameter and result bytes */\n"
                 "static const struct seltrap sel_traps[] = {\n")
    for t in traps:
        if t.how:
            lines.append("    { 0x%04x, 0x%xu, %d, %d, \"%s\" },\n"
                         % (t.word, t.sel, t.argbytes, {"v": 0, "w": 2, "b": 2, "l": 4}[RESULTS[t.result]], t.name))
    lines.append("};\n")
    with open(out, "w") as f:
        f.write("".join(lines))
    print("traps68k: %s: %d stack-based Toolbox traps (%d written by hand), %d others"
          % (out, len(traps), sum(t.special for t in traps), len(REG_TOOLBOX) + len(OS_TRAPS)))


# ---- the SDK: C prototypes, and glue from the C calling convention to Pascal's ----
# The glue is written as instruction words (LLVM 18's m68k assembler reads
# few mnemonics); the encodings are from the M68000 Programmer's Reference
# Manual, and `make test` disassembles them to check (tests/host/check_glue68k.py).
LINK_A6 = [0x4E56, 0x0000]          # link.w  a6,#0
SAVE_D2 = [0x2F02]                  # move.l  d2,-(sp)
UNLK_RTS = [0x241F, 0x4E5E, 0x4E75] # move.l  (sp)+,d2 / unlk a6 / rts
PUSH = {"w": 0x3F2E, "b": 0x1F2E}   # move.w / move.b (d16,a6),-(sp)
PUSH_L = 0x2F2E                     # move.l  (d16,a6),-(sp)
ROOM = {"w": [0x4267], "b": [0x4267], "l": [0x42A7], "v": []}       # clr.w / clr.l -(sp)
TAKE = {"w": [0x301F, 0x48C0],      # move.w (sp)+,d0 / ext.l d0
        "b": [0x7000, 0x101F],      # moveq #0,d0 / move.b (sp)+,d0
        "l": [0x201F, 0x2040],      # move.l (sp)+,d0 / movea.l d0,a0
        "v": []}

# register-based calls: C name, C prototype, words. Arguments: 4(sp), 8(sp)...
LD_D0_4, LD_A0_4, LD_A0_8, LD_A1_8, LD_D0_8, LD_D0_C = (
    [0x202F, 4], [0x206F, 4], [0x206F, 8], [0x226F, 8], [0x202F, 8], [0x202F, 12])
RTS = [0x4E75]
REG_GLUE = [
    ("NewHandle", LD_D0_4 + [0xA122, 0x2008] + RTS),          # move.l a0,d0
    ("NewHandleClear", LD_D0_4 + [0xA322, 0x2008] + RTS),
    ("NewPtr", LD_D0_4 + [0xA11E, 0x2008] + RTS),
    ("NewPtrClear", LD_D0_4 + [0xA31E, 0x2008] + RTS),
    ("DisposeHandle", LD_A0_4 + [0xA023] + RTS),
    ("DisposePtr", LD_A0_4 + [0xA01F] + RTS),
    ("HLock", LD_A0_4 + [0xA029] + RTS),
    ("HUnlock", LD_A0_4 + [0xA02A] + RTS),
    ("GetHandleSize", LD_A0_4 + [0xA025, 0x4A80, 0x6A02, 0x7000] + RTS),   # tst.l d0 / bpl.s / moveq #0
    ("SetHandleSize", LD_A0_4 + LD_D0_8 + [0xA024] + RTS),
    ("BlockMove", LD_A0_4 + LD_A1_8 + LD_D0_C + [0xA02E] + RTS),
    ("MoreMasters", [0xA036] + RTS),
    ("MaxApplZone", [0xA063] + RTS),
    ("FreeMem", [0xA01C] + RTS),
    ("MemError", [0x3038, 0x0220, 0x48C0] + RTS),             # move.w $220.w,d0 / ext.l (MemErr)
    # FlushEvents: D0 = stopMask << 16 | whichMask
    ("FlushEvents", LD_D0_8 + [0x4840, 0x302F, 6, 0xA032] + RTS),       # swap / move.w 6(sp),d0
    ("Gestalt", LD_D0_4 + [0xA1AD, 0x226F, 8, 0x2288, 0x48C0] + RTS),   # move.l a0,(a1) / ext.l d0
    ("NumToString", LD_D0_4 + LD_A0_8 + [0x3F3C, 0, 0xA9EE] + RTS),    # move.w #0,-(sp) / _Pack7
    ("StringToNum", LD_A0_4 + [0x3F3C, 1, 0xA9EE, 0x226F, 8, 0x2280] + RTS),   # move.l d0,(a1)
    ("SecondsToDate", LD_D0_4 + LD_A0_8 + [0xA9C6] + RTS),
    ("DateToSeconds", LD_A0_4 + [0xA9C7, 0x226F, 8, 0x2280] + RTS),          # move.l d0,(a1)
    # SetPalette(win, pal, cUpdates: Boolean): _NSetPalette's trap, a Boolean pushed as a word
    ("SetPalette", LINK_A6 + SAVE_D2 + [PUSH_L, 8, PUSH_L, 12, PUSH["b"], 19, 0xAA95] + UNLK_RTS),
    ("Delay", LD_A0_4 + [0xA03B, 0x226F, 8, 0x2209, 0x6702, 0x2280] + RTS),   # move.l a1,d1 / beq.s
]
# More register-based calls PowerPC programs import from InterfaceLib (Aura,
# 0.73). Only the PowerPC table has them (PPC_ONLY): a 68k program gets the
# same calls from its interfaces' inline traps and the SDK's C (files68k.c). Traps and low-memory addresses from Inside Macintosh: Memory,
# Operating System Utilities, Text and Files.
EXT_BL = [0x4880, 0x48C0]                     # ext.w d0 / ext.l d0: a signed byte result
UNIMP = [0x70FC] + RTS                        # moveq #-4,d0 (unimpErr)
ZERO = [0x7000] + RTS                         # moveq #0,d0
CLR_OUT_8 = [0x206F, 8, 0x2008, 0x6702, 0x4290]   # movea.l 8(sp),a0 / if a0: clr.l (a0)
PPC_ONLY_FROM = len(REG_GLUE)
REG_GLUE += [
    ("HGetState", LD_A0_4 + [0xA069] + EXT_BL + RTS),
    ("HSetState", LD_A0_4 + LD_D0_8 + [0xA06A] + RTS),
    ("GetPtrSize", LD_A0_4 + [0xA021, 0x4A80, 0x6A02, 0x7000] + RTS),
    ("SetPtrSize", LD_A0_4 + LD_D0_8 + [0xA020] + RTS),
    ("MaxBlock", [0xA061] + RTS),
    ("HandleZone", LD_A0_4 + [0xA126, 0x2008] + RTS),
    ("ReadDateTime", LD_A0_4 + [0xA039, 0x48C0] + RTS),
    # Microseconds(UnsignedWide *): the trap gives A0 high, D0 low
    ("Microseconds", [0xA193, 0x226F, 4, 0x2288, 0x2340, 4] + RTS),
    ("SetApplLimit", LD_A0_4 + [0xA02D] + RTS),
    ("GetApplLimit", [0x2038, 0x0130] + RTS),                 # move.l ApplLimit,d0
    ("GetDblTime", [0x2038, 0x02F0] + RTS),                   # move.l DoubleTime,d0
    # no virtual memory: every page is always held (Inside Macintosh: Memory, ch. 3)
    ("HoldMemory", ZERO), ("UnholdMemory", ZERO),
    # ReadLocation(MachineLocation *): Ninefold keeps no location; latitude,
    # longitude and the GMT delta read as zero
    ("ReadLocation", LD_A0_4 + [0x4298, 0x4298, 0x4298] + RTS),
    # TextEdit's private scrap: TEScrpLength ($AB0, a word), TEScrpHandle ($AB4)
    ("TEGetScrapLength", [0x3038, 0x0AB0, 0x48C0] + RTS),
    ("TEScrapHandle", [0x2038, 0x0AB4] + RTS),
    # TEFromScrap: GetScrap(TEScrpHandle, 'TEXT', &offset); its length is TEScrpLength
    ("TEFromScrap", [0x4E56, 0xFFFC, 0x42A7, 0x2F38, 0x0AB4, 0x2F3C, 0x5445, 0x5854, 0x486E, 0xFFFC,
                     0xA9FD, 0x201F, 0x6B06, 0x31C0, 0x0AB0, 0x7000, 0x4E5E] + RTS),
    # TEToScrap: ZeroScrap, then PutScrap(TEScrpLength, 'TEXT', *TEScrpHandle)
    ("TEToScrap", [0x598F, 0xA9FC, 0x201F, 0x661A, 0x2078, 0x0AB4, 0x42A7, 0x3038, 0x0AB0, 0x48C0,
                   0x2F00, 0x2F3C, 0x5445, 0x5854, 0x2F10, 0xA9FE, 0x201F] + RTS),
    # The Component Manager: Ninefold has no components, so a search finds
    # none and a program takes its path for a missing component (Aura's
    # Internet Config lookup does)
    ("FindNextComponent", ZERO), ("OpenDefaultComponent", ZERO),
    ("CloseComponent", ZERO), ("CallComponentUPP", UNIMP),
    # The Appearance Manager's control calls (AppearanceLib). Ninefold has no
    # Appearance Manager and does not answer Gestalt 'appr' (sdk68k
    # Appearance.h); the calls with a classic Control Manager equivalent do
    # that, the rest return unimpErr.
    ("ActivateControl", [0x2F2F, 4, 0x4267, 0xA95D, 0x7000] + RTS),               # HiliteControl(c, 0)
    ("DeactivateControl", [0x2F2F, 4, 0x3F3C, 255, 0xA95D, 0x7000] + RTS),        # HiliteControl(c, 255)
    ("SetControlVisibility", [0x4A2F, 11, 0x6708, 0x2F2F, 4, 0xA957, 0x6006,      # Show/HideControl
                              0x2F2F, 4, 0xA958, 0x7000] + RTS),
    # FindControlUnderMouse(pt, w, &part): FindControl, the control or nil
    ("FindControlUnderMouse", [0x4E56, 0xFFFC, 0x42AE, 0xFFFC, 0x4267, 0x2F2E, 8, 0x2F2E, 12, 0x486E, 0xFFFC,
                               0xA96C, 0x301F, 0x206E, 16, 0x2208, 0x6702, 0x3080, 0x202E, 0xFFFC,
                               0x4E5E] + RTS),
    # HandleControlClick(c, pt, modifiers, action): TrackControl(c, pt, action)
    ("HandleControlClick", [0x4E56, 0, 0x4267, 0x2F2E, 8, 0x2F2E, 12, 0x2F2E, 20, 0xA968, 0x301F, 0x48C0,
                            0x4E5E] + RTS),
    ("HandleControlKey", ZERO), ("IdleControls", ZERO),
    ("GetKeyboardFocus", CLR_OUT_8 + UNIMP), ("CreateRootControl", CLR_OUT_8 + UNIMP),
    ("SetKeyboardFocus", UNIMP), ("EmbedControl", UNIMP), ("SetControlFontStyle", UNIMP),
    ("GetControlData", UNIMP), ("SetControlData", UNIMP),
    ("RegisterAppearanceClient", UNIMP), ("UnregisterAppearanceClient", UNIMP),
    ("SetThemeWindowBackground", UNIMP),
]
# HOpen, HOpenDF, HOpenRF(vRefNum, dirID, name, permission, &refNum): an
# HParamBlockRec on the stack (Inside Macintosh: Files: ioNamePtr 18,
# ioVRefNum 22, ioRefNum 24, ioPermssn 27, ioDirID 48), then PBHOpen...
for name, sel in (("HOpen", [0xA200]), ("HOpenDF", [0x701A, 0xA260]), ("HOpenRF", [0xA20A])):
    REG_GLUE.append((name, [0x4E56, 0xFF80, 0x41EE, 0xFF80, 0x701F, 0x4298, 0x51C8, 0xFFFC,   # clear 128 bytes
                            0x41EE, 0xFF80, 0x216E, 16, 18, 0x316E, 10, 22, 0x116E, 23, 27, 0x216E, 12, 48]
                        + sel + [0x48C0, 0x41EE, 0xFF80, 0x226E, 24, 0x2209, 0x6704, 0x32A8, 24,
                                 0x4E5E] + RTS))
PPC_ONLY = {name for name, _ in REG_GLUE[PPC_ONLY_FROM:]}

# The File Manager's parameter-block calls: OSErr PBxxxSync(void *pb). A0 =
# the block; the result comes back in D0 (and ioResult). Inside Macintosh:
# Files gives the trap words; _HFSDispatch takes its selector in D0.
PB_CALLS = [
    ("PBOpenSync", 0xA000, None), ("PBCloseSync", 0xA001, None), ("PBReadSync", 0xA002, None),
    ("PBWriteSync", 0xA003, None), ("PBGetVInfoSync", 0xA007, None), ("PBCreateSync", 0xA008, None),
    ("PBDeleteSync", 0xA009, None), ("PBOpenRFSync", 0xA00A, None), ("PBRenameSync", 0xA00B, None),
    ("PBGetFInfoSync", 0xA00C, None), ("PBSetFInfoSync", 0xA00D, None), ("PBAllocateSync", 0xA010, None),
    ("PBGetEOFSync", 0xA011, None), ("PBSetEOFSync", 0xA012, None), ("PBFlushVolSync", 0xA013, None),
    ("PBGetVolSync", 0xA014, None), ("PBSetVolSync", 0xA015, None), ("PBGetFPosSync", 0xA018, None),
    ("PBSetFPosSync", 0xA044, None), ("PBFlushFileSync", 0xA045, None),
    ("PBHOpenSync", 0xA200, None), ("PBHOpenRFSync", 0xA20A, None), ("PBHCreateSync", 0xA208, None),
    ("PBHDeleteSync", 0xA209, None), ("PBHRenameSync", 0xA20B, None), ("PBHGetFInfoSync", 0xA20C, None),
    ("PBHSetFInfoSync", 0xA20D, None), ("PBHGetVInfoSync", 0xA207, None), ("PBHGetVolSync", 0xA214, None),
    ("PBHSetVolSync", 0xA215, None),
    ("PBOpenWDSync", 0xA260, 0x01), ("PBCloseWDSync", 0xA260, 0x02), ("PBCatMoveSync", 0xA260, 0x05),
    ("PBDirCreateSync", 0xA260, 0x06), ("PBGetWDInfoSync", 0xA260, 0x07), ("PBGetFCBInfoSync", 0xA260, 0x08),
    ("PBGetCatInfoSync", 0xA260, 0x09), ("PBSetCatInfoSync", 0xA260, 0x0A), ("PBExchangeFilesSync", 0xA260, 0x17),
    ("PBHOpenDFSync", 0xA260, 0x1A), ("PBMakeFSSpecSync", 0xA260, 0x1B), ("PBHGetVolParmsSync", 0xA260, 0x30),
    # the Device Manager's (Inside Macintosh: Devices): MacTCP's driver
    # takes them (0.56); the asynchronous form is the trap with bit 10 set
    ("PBControlSync", 0xA004, None), ("PBControlAsync", 0xA404, None),
]
for name, trap, sel in PB_CALLS:
    REG_GLUE.append((name, LD_A0_4 + ([0x7000 | sel] if sel is not None else []) + [trap, 0x48C0] + RTS))

# The Apple Event Manager (Inside Macintosh: Interapplication
# Communication): _Pack8 with a selector in D0.W whose high byte is the
# size of the Pascal parameters in words. Each call returns an OSErr.
# Parameter sizes: 'l' a long (pointers, types, keywords, Size), 'w' a
# word (AEReturnID, AESendPriority), 'b' a Boolean.
PACK8_CALLS = [
    ("AECoercePtr", 0x0A02, "lllll"), ("AECoerceDesc", 0x0603, "lll"), ("AEDisposeDesc", 0x0204, "l"),
    ("AEDuplicateDesc", 0x0405, "ll"), ("AECreateList", 0x0706, "llbl"), ("AECountItems", 0x0407, "ll"),
    ("AEPutPtr", 0x0A08, "lllll"), ("AEPutDesc", 0x0609, "lll"), ("AEGetNthPtr", 0x100A, "llllllll"),
    ("AEGetNthDesc", 0x0A0B, "lllll"), ("AEDeleteItem", 0x040E, "ll"), ("AEPutParamPtr", 0x0A0F, "lllll"),
    ("AEPutParamDesc", 0x0610, "lll"), ("AEGetParamPtr", 0x0E11, "lllllll"), ("AEGetParamDesc", 0x0812, "llll"),
    ("AEDeleteParam", 0x0413, "ll"), ("AECreateAppleEvent", 0x0B14, "lllwll"),
    ("AEGetAttributePtr", 0x0E15, "lllllll"), ("AEPutAttributePtr", 0x0A16, "lllll"),
    ("AESend", 0x0D17, "lllwlll"), ("AEResumeTheCurrentEvent", 0x0818, "llll"), ("AEResetTimer", 0x0219, "l"),
    ("AEGetTheCurrentEvent", 0x021A, "l"), ("AEProcessAppleEvent", 0x021B, "l"),
    ("AEInteractWithUser", 0x061C, "lll"), ("AEGetInteractionAllowed", 0x021D, "l"),
    ("AESetInteractionAllowed", 0x011E, "b"), ("AEInstallEventHandler", 0x091F, "llllb"),
    ("AERemoveEventHandler", 0x0720, "lllb"), ("AEGetEventHandler", 0x0921, "llllb"),
    ("AECreateDesc", 0x0825, "llll"), ("AEGetAttributeDesc", 0x0826, "llll"), ("AEPutAttributeDesc", 0x0627, "lll"),
    ("AESizeOfAttribute", 0x0828, "llll"), ("AESizeOfParam", 0x0829, "llll"), ("AESizeOfNthItem", 0x082A, "llll"),
    ("AESuspendTheCurrentEvent", 0x022B, "l"), ("AESetTheCurrentEvent", 0x022C, "l"),
]
for name, sel, sizes in PACK8_CALLS:
    if sum(4 if k == "l" else 2 for k in sizes) != (sel >> 8) * 2:
        sys.exit("traps68k: %s: its parameters don't match its selector" % name)
    w = LINK_A6 + SAVE_D2 + ROOM["w"]
    for i, k in enumerate(sizes):
        slot = 8 + 4 * i
        w += [PUSH_L, slot] if k == "l" else [PUSH[k], slot + (3 if k == "b" else 2)]
    REG_GLUE.append((name, w + [0x303C, sel, 0xA816] + TAKE["w"] + UNLK_RTS))   # move.w #sel,d0 / _Pack8


def words(ws):
    return "".join("\t.short\t%s\n" % ", ".join("0x%04X" % w for w in ws[i:i + 8])
                   for i in range(0, len(ws), 8))


def glue():
    """Every C-callable call: (name, prototype or None, 68k glue words). The
    glue takes its arguments as 4-byte stack slots, the C convention, and
    returns the result in D0. The SDK assembles it for 68k programs; the
    PowerPC InterfaceLib (src/mac68k/powerpc.inc) runs the same words."""
    out = []
    for t in parse():
        if t.name in ("Unimplemented",):
            continue
        params = ", ".join("%s%s%s" % (c, "" if c.endswith("*") else " ", nm) for c, nm in t.params) or "void"
        r = RESULTS[t.result]
        w = LINK_A6 + SAVE_D2 + ROOM[r]
        for i, (ctype, _) in enumerate(t.params):
            kind, size = TYPES[ctype]
            slot = 8 + 4 * i
            if kind in PUSH:
                w += [PUSH[kind], slot + (3 if kind == "b" else 2)]
            else:
                w += [PUSH_L, slot]
        if t.how == "/":
            w += [0x3F3C, t.sel]            # move.w #selector,-(sp)
        elif t.how == "@":
            w += [0x2F3C, t.sel >> 16, t.sel & 0xFFFF]     # move.l #selector,-(sp)
        elif t.how == ":" and t.sel > 0xFFFF:
            w += [0x203C, t.sel >> 16, t.sel & 0xFFFF]     # move.l #selector,d0
        elif t.how == ":" and t.sel > 0x7F:
            w += [0x303C, t.sel]            # move.w #selector,d0
        elif t.how == ":":
            w += [0x7000 | t.sel]           # moveq #selector,d0
        w += [t.word] + TAKE[r] + UNLK_RTS
        out.append((t.name, "%s %s(%s);" % (t.result, t.name, params), w))
    for name, w in REG_GLUE:
        out.append((name, None, w))
    return out


def sdk(outdir):
    h = ["/* Generated by tools/traps68k.py: the Toolbox calls a 68k application\n"
         " * can make (sdk68k/Mac.h includes this). Do not edit. */\n\n"]
    s = ["; Generated by tools/traps68k.py: C calls to A-line traps. Arguments\n",
         "; arrive as 4-byte stack slots (the C convention clang uses); each stub\n",
         "; passes them the Pascal way (or in registers), runs the trap and returns\n",
         "; the result in D0 (pointers also in A0). D2 is saved: traps may change it.\n",
         "\t.text\n"]
    n = 0
    for name, proto, w in glue():
        if name in PPC_ONLY:
            continue
        if proto:
            h.append(proto + "\n")
            n += 1
        s.append("\t.globl\t%s\n%s:\n%s" % (name, name, words(w)))
    with open(os.path.join(outdir, "Traps.h"), "w") as f:
        f.write("".join(h))
    with open(os.path.join(outdir, "glue.s"), "w") as f:
        f.write("".join(s))
    print("traps68k: %s: %d stack-based calls, %d register-based" % (outdir, n, len(REG_GLUE) - len(PPC_ONLY)))


# Calls the PowerPC InterfaceLib also exports under their other names: the
# Menu Manager's older names (Inside Macintosh: Macintosh Toolbox Essentials
# renamed them) and CheckMenuItem, the newer name of CheckItem. A program
# imports whichever its headers declared.
PPC_OTHER_NAMES = {"CountMItems": "CountMenuItems", "AddResMenu": "AppendResMenu",
                   "InsMenuItem": "InsertMenuItem", "DelMenuItem": "DeleteMenuItem",
                   "SetItem": "SetMenuItemText", "GetItem": "GetMenuItemText",
                   "CheckMenuItem": "CheckItem"}


def ppc(out):
    """The PowerPC InterfaceLib's table: each call's name and where its 68k
    glue starts in one block of words, sorted by name for a binary search."""
    blob, index = [], []
    for name, _, w in glue():
        index.append((name, len(blob)))
        blob += w
    at = dict(index)
    for other, name in PPC_OTHER_NAMES.items():
        if other not in at:
            index.append((other, at[name]))
    index.sort()
    o = ["/* Generated by tools/traps68k.py ppc: the 68k glue behind each call the\n",
         " * PowerPC InterfaceLib offers (src/mac68k/powerpc.inc). Do not edit. */\n",
         "static const uint16_t ppc_glue_words[%d] = {\n" % len(blob)]
    for i in range(0, len(blob), 12):
        o.append("    " + ", ".join("0x%04X" % x for x in blob[i:i + 12]) + ",\n")
    o.append("};\nstatic const struct ppc_glue { const char *name; uint16_t at; } ppc_glue_index[%d] = {\n" % len(index))
    for name, at in index:
        o.append('    { "%s", %d },\n' % (name, at))
    o.append("};\n")
    with open(out, "w") as f:
        f.write("".join(o))


def names():
    for t in parse():
        print("%04X %s" % (t.word, t.name))
    for w, n in sorted(REG_TOOLBOX.items()):
        print("%04X %s (registers)" % (w, n))
    for w, n in sorted(OS_TRAPS.items()):
        print("A0%02X %s (OS)" % (w, n))


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "kernel":
        kernel(sys.argv[2])
    elif len(sys.argv) == 3 and sys.argv[1] == "sdk":
        sdk(sys.argv[2])
    elif len(sys.argv) == 3 and sys.argv[1] == "ppc":
        ppc(sys.argv[2])
    elif len(sys.argv) == 2 and sys.argv[1] == "names":
        names()
    else:
        sys.exit(__doc__)
