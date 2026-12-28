#pragma once
/*
 * Window Manager - clean-room, after Inside Macintosh: Macintosh Toolbox
 * Essentials, chapter 4, and the Mac OS 8 Window Manager additions
 * (collapse box).
 *
 * A window is a CWindowRecord in guest memory, in the documented 156-byte
 * layout: its colour graphics port first, then the fields below. The
 * structure, content and update regions are in global coordinates. As on
 * a Mac with Colour QuickDraw, NewWindow and GetNewWindow make a basic
 * GrafPort and NewCWindow and GetNewCWindow a CGrafPort; RGB colours still
 * draw in a basic port (quickdraw.c keeps them beside it).
 *
 * Window frames are drawn by Ninefold's own Platinum-style window
 * definition with QuickDraw, in the Window Manager port. A procID whose
 * definition ID (procID / 16) is 2 or more uses the application's 'WDEF'
 * of that ID instead, through wm_set_defs (the 68k dispatcher runs it).
 * The windowDefProc field holds the procID, not a handle to the 'WDEF'.
 */
#include "toolbox/quickdraw.h"
#include "toolbox/eventmgr.h"

typedef Ptr WindowPtr;
typedef Ptr WindowRef;

/* CWindowRecord fields after the 108-byte port */
enum {
    wWindowKind = 108, wVisible = 110, wHilited = 111, wGoAwayFlag = 112, wSpareFlag = 113,
    wStrucRgn = 114, wContRgn = 118, wUpdateRgn = 122, wWindowDefProc = 126, wDataHandle = 130,
    wTitleHandle = 134, wTitleWidth = 138, wControlList = 140, wNextWindow = 144,
    wWindowPic = 148, wRefCon = 152, kWindowRecordSize = 156,
};

/* definition IDs */
enum {
    documentProc = 0, dBoxProc = 1, plainDBox = 2, altDBoxProc = 3, noGrowDocProc = 4,
    movableDBoxProc = 5, zoomDocProc = 8, zoomNoGrow = 12, rDocProc = 16,
};
/* FindWindow parts */
enum {
    inDesk = 0, inMenuBar = 1, inSysWindow = 2, inContent = 3, inDrag = 4, inGrow = 5,
    inGoAway = 6, inZoomIn = 7, inZoomOut = 8, inCollapseBox = 11,
};
enum { dialogKind = 2, userKind = 8 };
#define kFirstWindowOfClass ((WindowPtr)0xffffffffu)       /* `behind`: in front of all */
#define kLastWindowOfClass  ((WindowPtr)0)                  /* `behind`: at the back */

void InitWindows(void);
WindowPtr NewWindow(Ptr storage, const Rect *bounds, const uint8_t *title, bool visible,
                    int16_t procID, WindowPtr behind, bool goAway, int32_t refCon);
WindowPtr NewCWindow(Ptr storage, const Rect *bounds, const uint8_t *title, bool visible,
                     int16_t procID, WindowPtr behind, bool goAway, int32_t refCon);
WindowPtr GetNewWindow(int16_t id, Ptr storage, WindowPtr behind);   /* from a 'WIND' resource */
WindowPtr GetNewCWindow(int16_t id, Ptr storage, WindowPtr behind);
void CloseWindow(WindowPtr w);              /* storage stays */
void DisposeWindow(WindowPtr w);

void ShowWindow(WindowPtr w);
void HideWindow(WindowPtr w);
void ShowHide(WindowPtr w, bool show);
void SelectWindow(WindowPtr w);
void HiliteWindow(WindowPtr w, bool on);
void BringToFront(WindowPtr w);
void SendBehind(WindowPtr w, WindowPtr behind);
WindowPtr FrontWindow(void);
WindowPtr GetNextWindow(WindowPtr w);
WindowPtr wm_first_window(void);            /* the window list, visible or not */
WindowPtr wm_next_window(WindowPtr w);      /* ... in it, every application's */
WindowPtr wm_front_window(void);            /* the highlighted one, whoever's it is */
WindowPtr wm_my_first_window(void);         /* the asking application's first window */
void wm_relink(void);                       /* windows changed owner: redo their nextWindow */
int16_t FindWindow(Point p, WindowPtr *w);
int16_t FindWindowPart(Point p, WindowPtr *wp);      /* FindWindow's part, inSysWindow never */

void MoveWindow(WindowPtr w, int16_t h, int16_t v, bool front);
void SizeWindow(WindowPtr w, int16_t width, int16_t height, bool update);
void DragWindow(WindowPtr w, Point start, const Rect *bounds);
int32_t DragGrayRgn(RgnHandle r, Point start, const Rect *limit, const Rect *slop, int16_t axis);
/* Spring-loaded folders (0.72): set by the Finder while it drags its own
 * items. Called often while the mouse is down: with act false, "would
 * you open something now?"; then, with the outline taken away, with act
 * true to do it (it may redraw anything). */
extern int wm_outlining;                /* >0: an outline is being dragged */
extern bool (*wm_drag_spring)(Point mouse, bool act);
void wm_outline_gone(void);              /* the program that dragged one is no more */
void wm_xor_outline(RgnHandle r);           /* a gray outline (global), XORed: twice takes it away */
int32_t GrowWindow(WindowPtr w, Point start, const Rect *sizeRect);   /* height << 16 | width, or 0 */
bool TrackGoAway(WindowPtr w, Point p);
bool TrackBox(WindowPtr w, Point p, int16_t part);
void ZoomWindow(WindowPtr w, int16_t part, bool front);
void CollapseWindow(WindowPtr w, bool collapse);
bool IsWindowCollapsed(WindowPtr w);
void DrawGrowIcon(WindowPtr w);

void SetWTitle(WindowPtr w, const uint8_t *title);
void GetWTitle(WindowPtr w, uint8_t *title);
void SetWRefCon(WindowPtr w, int32_t r);
int32_t GetWRefCon(WindowPtr w);
int16_t GetWVariant(WindowPtr w);

/* update regions; Inval/Valid work in the current port's local coordinates */
void InvalRect(const Rect *r);
void InvalRgn(RgnHandle r);
void ValidRect(const Rect *r);
void ValidRgn(RgnHandle r);
void BeginUpdate(WindowPtr w);
void EndUpdate(WindowPtr w);
bool CheckUpdate(EventRecord *e);

void PaintOne(WindowPtr w, RgnHandle clobbered);       /* w == 0: the desktop */
void PaintBehind(WindowPtr start, RgnHandle clobbered);
void CalcVis(WindowPtr w);
void CalcVisBehind(WindowPtr start, RgnHandle clobbered);
RgnHandle GetGrayRgn(void);
void GetWMgrPort(GrafPtr *p);

/* ---- native ---- */
enum wm_going { WM_HIDE, WM_FOLD, WM_UNFOLD };
bool wm_doc_like(WindowPtr w);           /* a document's window, with a title bar */
struct wm_hooks {
    /* Paint part of the desktop (global coordinates, already clipped to
     * what is visible): the shell's desktop picture and icons. */
    void (*paint_desk)(RgnHandle rgn);
    /* The Process Manager: a window was made or closed; is a window the
     * asking process's (for its update and activate events; NULL: all are)? */
    void (*created)(WindowPtr w);
    void (*closed)(WindowPtr w);
    bool (*mine)(WindowPtr w);
    /* A window is about to appear with this frame (global coordinates). */
    void (*showing)(WindowPtr w, const Rect *frame);
    /* A visible window is about to go, or to be rolled up or down
     * (after: it has been), for a picture of it on its way (1.8). */
    void (*going)(WindowPtr w, enum wm_going what, bool after);
    int (*owner)(WindowPtr w);              /* its application, to link each one's windows */
    /* Windows may have moved, come or gone. Set: soft shadows are drawn by
     * the one who set it, and windows have none of their own (1.3). */
    void (*arranged)(void);
    /* The gray outline that is dragged about: n thin boxes on the screen,
     * shown above everything until the next call; 0: none. false: too many.
     * Without this it is drawn into the picture, and a program that draws
     * there meanwhile leaves bits of it behind (until 1.3.1). */
    bool (*outline)(const Rect *r, int n);
};
extern struct wm_hooks wm_hooks;

/* Window definition messages (Inside Macintosh: Macintosh Toolbox
 * Essentials, 4) and the caller of 'WDEF' code. */
enum { wDraw = 0, wHit = 1, wCalcRgns = 2, wNew = 3, wDispose = 4, wGrow = 5, wDrawGIcon = 6 };
struct wm_defs {
    void *(*owner)(void);           /* whose window is being made (the running 68k application) */
    int32_t (*call)(void *owner, Handle def, int16_t varCode, WindowPtr w, int16_t msg, int32_t param);
};
void wm_set_defs(const struct wm_defs *d);
/* Content rectangle in global coordinates. */
void wm_content_rect(WindowPtr w, Rect *r);
/* The window's visible region (its visRgn) in global coordinates. */
void wm_vis_global(WindowPtr w, RgnHandle out);
void wm_look_changed(void);              /* after theme_choose: the frames' sizes follow the look */
bool wm_is_visible(WindowPtr w);
bool wm_frame(WindowPtr w, Rect *f);     /* the frame of a window on the screen that has a shadow, global */
RgnHandle wm_structure(WindowPtr w);     /* all it covers, global; the window's own */
