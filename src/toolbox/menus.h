#pragma once
/*
 * Menu Manager - clean-room, after Inside Macintosh: Macintosh Toolbox
 * Essentials, chapter 3.
 *
 * Menus are MenuInfo records in guest memory in the documented layout:
 *   menuID (2), menuWidth (2), menuHeight (2), menuProc (Handle, 4),
 *   enableFlags (4), menuData: title (Str255), then for each item its
 *   text (Str255) and icon, cmdKey, markChar, style (1 byte each),
 *   ending with a zero byte.
 * A 'MENU' resource has the same layout, so GetMenu uses it directly.
 * Menus are drawn by Ninefold's own Platinum-style menu definition, with
 * QuickDraw, when menuProc is 0; a menuProc that is a handle to a 68k
 * 'MDEF' is called with the documented messages instead (mm_set_defs). An item can
 * have a menu beside it (since 1.9), and that one items with menus too.
 *
 * Like Mac OS 8, menus are "sticky": a click on a title (press and
 * release) leaves the menu open, and the next click chooses.
 */
#include "toolbox/quickdraw.h"

typedef Handle MenuHandle;

#define checkMark   0x12            /* markChar for a check mark */
#define noMark      0
#define kFindAnythingCmd 0x1f       /* and the space bar with Command */
#define kForceQuitCmd 0x1e          /* Ninefold's own: Option-Command-esc is shown at the item's end (the keys are events.c's) */
#define hMenuCmd    0x1b            /* an item's command: a menu opens beside it, whose ID is the item's mark */
#define kApplicationMenuID (-16489)  /* the Process Manager's menu at the right */
#define kAppleMenuTitle 0x14
#define hierMenu    (-1)            /* InsertMenu: into the hierarchical portion of the list (IM: Toolbox Essentials, ch. 3) */        /* a title of this one character shows the system logo */

enum {
    kMenuID = 0, kMenuWidth = 2, kMenuHeight = 4, kMenuProc = 6,
    kMenuEnableFlags = 10, kMenuData = 14,
};

void InitMenus(void);
MenuHandle NewMenu(int16_t menuID, const uint8_t *title);
MenuHandle GetMenu(int16_t resID);                 /* from a 'MENU' resource */
void DisposeMenu(MenuHandle m);
void AppendMenu(MenuHandle m, const uint8_t *data);     /* with metacharacters ; ^ ! < / ( */
void InsertMenuItem(MenuHandle m, const uint8_t *data, int16_t afterItem);
void DeleteMenuItem(MenuHandle m, int16_t item);
void AppendResMenu(MenuHandle m, ResType type);    /* names of all resources of a type, sorted */
void InsertMenu(MenuHandle m, int16_t beforeID);   /* 0: at the end; hierMenu: not in the bar */
void DeleteMenu(int16_t menuID);
void ClearMenuBar(void);
void DrawMenuBar(void);
void InvalMenuBar(void);
Handle GetMenuBar(void);
void SetMenuBar(Handle list);
Handle GetNewMBar(int16_t mbarID);                 /* from an 'MBAR' resource */
MenuHandle GetMenuHandle(int16_t menuID);
int16_t GetMBarHeight(void);
/* Mac OS 8.5's: a full-screen program hides the menu bar (it comes back
 * when another program comes to the front, and when this one quits). */
void HideMenuBar(void);
void ShowMenuBar(void);
bool IsMenuBarVisible(void);
void mm_hide_bar(bool hide);
extern void (*mm_bar_hook)(bool hidden);  /* told when the bar is hidden or shown (the Window Manager) */            /* a full-screen program hid the menu bar (MBarHeight 0) */
bool mm_bar_hidden(void);

int32_t MenuSelect(Point start);                   /* menuID << 16 | item, or 0 */
/* A pop-up menu with `item` at (top, left), global; tracked while the button is down. */
int32_t PopUpMenuSelect(MenuHandle m, int16_t top, int16_t left, int16_t item);
void InsertResMenu(MenuHandle m, ResType type, int16_t after);
int32_t MenuKey(int16_t ch);                       /* command-key equivalent */
void HiliteMenu(int16_t menuID);                   /* 0: none */
void FlashMenuBar(int16_t menuID);
bool mm_selecting(void);                           /* inside MenuSelect: the mouse is the menus' */

int16_t CountMenuItems(MenuHandle m);
void GetMenuItemText(MenuHandle m, int16_t item, uint8_t *text);
void SetMenuItemText(MenuHandle m, int16_t item, const uint8_t *text);
void EnableItem(MenuHandle m, int16_t item);       /* item 0: the whole menu */
void DisableItem(MenuHandle m, int16_t item);
bool mm_item_enabled(MenuHandle m, int16_t item);
void CheckItem(MenuHandle m, int16_t item, bool checked);
void SetItemMark(MenuHandle m, int16_t item, int16_t mark);
void GetItemMark(MenuHandle m, int16_t item, int16_t *mark);
void SetItemCmd(MenuHandle m, int16_t item, int16_t cmd);
void GetItemCmd(MenuHandle m, int16_t item, int16_t *cmd);
void SetItemStyle(MenuHandle m, int16_t item, int16_t style);
void GetItemStyle(MenuHandle m, int16_t item, int16_t *style);
void CalcMenuSize(MenuHandle m);

/* menu definition messages */
enum { mDrawMsg = 0, mChooseMsg = 1, mSizeMsg = 2, mPopUpMsg = 3 };
/* Who calls 68k 'MDEF's: PROCEDURE MDEF(message: INTEGER; theMenu:
 * MenuHandle; VAR menuRect: Rect; hitPt: Point; VAR whichItem: INTEGER),
 * with menuRect and whichItem in guest memory. */
struct mm_defs {
    void *(*owner)(void);           /* the running 68k application */
    void (*call)(void *owner, Handle def, int16_t msg, MenuHandle m, uint32_t menuRect, Point hit,
                 uint32_t whichItem);
};
void mm_set_defs(const struct mm_defs *d);

/* ---- native ---- */
/* A menu in a layer of its own, above the windows (src/ui/menulayer.c):
 * open (r: where; with its hard shadow, in the looks that have one) before it is drawn on the screen, lift
 * after, down and lift around every change, close at the end. */
enum mm_layer { mmLayerOpen, mmLayerDown, mmLayerLift, mmLayerClose };
struct mm_hooks {
    bool (*layer)(enum mm_layer what, const Rect *r);    /* false: not this one */
    void (*draw_logo)(int x, int y, bool hilited);  /* the Apple-menu position */
    void (*draw_extras)(void);                       /* after DrawMenuBar: clock etc. */
    int16_t right_margin;                            /* pixels at the right the extras use */
    /* The Application menu (the Process Manager's): with app_build set, every
     * menu bar ends with it, at the right. Its title is the front
     * application's name (app_title, a Str255) after its icon
     * (draw_app_icon, 16x16 at x, y); app_build fills it each time it opens,
     * and a choice goes to app_choose, never to the application: MenuSelect
     * returns 0 for it. */
    void (*app_title)(uint8_t *name);
    void (*draw_app_icon)(int x, int y, bool hilited);
    void (*app_build)(MenuHandle m);
    void (*app_choose)(int16_t item);
    /* More names for AppendResMenu of `type` (Str255s; at most `max`),
     * such as the desk accessories in their own files for 'DRVR'. */
    int (*res_names)(ResType type, uint8_t (*names)[256], int max);
    /* The system's own menus beside items (the Indigo menu's), by ID; made
     * anew when `fresh`. 0: there is none with that ID. */
    MenuHandle (*submenu)(int16_t id, bool fresh);
};
extern struct mm_hooks mm_hooks;
uint32_t menu_line(void);               /* the line round a menu in the theme there is */
void mm_cancel_select(void);            /* another program is in front now: an open menu closes, choosing nothing */
#define kMenuBarHeight 20
