#pragma once
/*
 * Event Manager and cursor routines - clean-room, after Inside Macintosh:
 * Macintosh Toolbox Essentials, chapter 2, and Imaging With QuickDraw
 * (cursors).
 *
 * The queue holds mouse, keyboard, disk and application events. Activate
 * and update events are not queued: the Window Manager supplies them when
 * asked (activate events first, update events only when nothing else is
 * pending), as on Mac OS.
 *
 * Input comes from the em_input_* calls (the kernel glue in eventsrc.c,
 * or a test). The em_hooks connect the manager to time, the display and
 * the Window Manager.
 */
#include "toolbox/quickdraw.h"

enum {
    nullEvent = 0, mouseDown = 1, mouseUp = 2, keyDown = 3, keyUp = 4, autoKey = 5,
    updateEvt = 6, diskEvt = 7, activateEvt = 8, app1Evt = 12, osEvt = 15,
};
enum {
    mDownMask = 1 << mouseDown, mUpMask = 1 << mouseUp, keyDownMask = 1 << keyDown,
    keyUpMask = 1 << keyUp, autoKeyMask = 1 << autoKey, updateMask = 1 << updateEvt,
    diskMask = 1 << diskEvt, activMask = 1 << activateEvt, app1Mask = 1 << app1Evt,
    osMask = 1 << osEvt, everyEvent = 0xffff,
};
/* modifiers */
enum {
    activeFlag = 0x0001, btnState = 0x0080, cmdKey = 0x0100, shiftKey = 0x0200,
    alphaLock = 0x0400, optionKey = 0x0800, controlKey = 0x1000,
    rightShiftKey = 0x2000, rightOptionKey = 0x4000, rightControlKey = 0x8000,
};
#define charCodeMask 0x000000ffu
#define keyCodeMask  0x0000ff00u
#define mouseMovedMessage 0xfau             /* osEvt message >> 24 */

typedef struct {
    int16_t what;
    uint32_t message;
    uint32_t when;                          /* ticks */
    Point where;                            /* global */
    uint16_t modifiers;
} EventRecord;

typedef uint8_t KeyMap[16];

/* ---- Toolbox API ---- */
bool GetNextEvent(uint16_t mask, EventRecord *e);
bool WaitNextEvent(uint16_t mask, EventRecord *e, uint32_t sleep, RgnHandle mouseRgn);
bool EventAvail(uint16_t mask, EventRecord *e);
OSErr PostEvent(int16_t what, uint32_t message);
void FlushEvents(uint16_t whichMask, uint16_t stopMask);
void GetMouse(Point *p);                    /* local to the current port */
bool Button(void);
bool StillDown(void);
bool WaitMouseUp(void);
uint32_t TickCount(void);
uint32_t GetDblTime(void);
uint32_t GetCaretTime(void);
void GetKeys(KeyMap k);

void InitCursor(void);                      /* arrow, visible */
void SetCursor(const Cursor *c);
void HideCursor(void);
void ShowCursor(void);
void ObscureCursor(void);                   /* hidden until the mouse moves */

/* ---- native ---- */
struct em_hooks {
    /* Block until input arrives or timeout_us passes (0: just collect what
     * is pending), feeding it in through em_input_*. */
    void (*wait)(uint64_t timeout_us);
    uint64_t (*now_us)(void);
    /* The display: pointer image (w*h 0xffRRGGBB/0), position, visibility. */
    void (*cursor_image)(const uint32_t *px, int w, int h, int hotx, int hoty);
    void (*cursor_moved)(int x, int y);
    void (*cursor_visible)(bool on);
    /* The Window Manager's activate and update events. */
    bool (*activate_event)(EventRecord *e, bool remove);
    bool (*update_event)(EventRecord *e, bool remove);
    /* The Process Manager: is a queued event for the process asking
     * (NULL: every event is)? And one was taken from the queue. */
    bool (*accept)(const EventRecord *e);
    void (*taken)(const EventRecord *e);
    /* The Process Manager: a high-level event (kHighLevelEvent, an Apple
     * event) for the process asking, if mask has highLevelEventMask; after
     * the queue's events and updates (8k). */
    bool (*high_level)(uint16_t mask, EventRecord *e, bool remove);
    /* A click the system deals with itself, wherever it is: a window's
     * collapse box works in every program (1.0). True: nobody sees it. */
    bool (*system_click)(const EventRecord *e);
    /* Something that isn't an event waits for the process asking (the
     * mouse's wheel, 1.0): its WaitNextEvent returns early, once. */
    bool (*nudged)(bool take);
    /* Ticks that keep step with the display (2.2.2): the tick it is at
     * that time, and when one begins. NULL: by the clock. */
    uint32_t (*tick)(uint64_t us);
    uint64_t (*tick_at)(uint64_t tick);
    void (*cursor_watch)(bool on);              /* the pointer set is (not) the system's watch */
};
extern struct em_hooks em_hooks;
/* A click at a place of its own, as if the pointer had been there. */
void em_input_click_at(Point where);
int em_queued(void);
void em_input_stir(void);                   /* somebody is there: no event, but not idle */

void em_init(const Rect *mouse_bounds, Point start);
void em_input_mouse_delta(int dx, int dy);
void em_input_mouse_to(int x, int y);
void em_input_button(bool down, uint16_t extra_mods);   /* extra: controlKey for a right click */
void em_input_key(uint8_t ch, uint8_t keycode, bool down, bool repeat);
void em_input_modifiers(uint16_t mods);     /* cmdKey | shiftKey | ... */
void em_input_event(int16_t what, uint32_t message);   /* disk, app1 ... */
Point em_mouse(void);                       /* global */
bool em_button(void);                       /* down, as last seen; no pumping */
/* Is an event (not a null event) waiting for the process asking? Does not
 * collect new input. */
bool em_pending(void);
bool em_shift_seen(void);                   /* since the computer was started */
uint16_t em_modifiers(void);                /* including btnState */
uint32_t em_input_count(void);              /* goes up with each move, click or key (0.72) */
void em_deaf(bool on);                      /* input is counted, but is nobody's event (1.8.4) */
void em_tap(void (*f)(const EventRecord *e));       /* while deaf, this is told of the keys and clicks (1.9); NULL: nobody */
void em_rest(uint32_t ms);                  /* the Finder has nothing to do so long: others run */
