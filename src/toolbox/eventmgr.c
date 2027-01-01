/*
 * Event Manager and cursor routines - original implementation (see
 * eventmgr.h).
 */
#include "toolbox/eventmgr.h"
#include "kprintf.h"

struct em_hooks em_hooks;

#define QSIZE 32
static EventRecord queue[QSIZE];
static int qhead, qcount;

static Point mouse;
static Rect bounds = { 0, 0, 768, 1024 };
static bool button;
static uint16_t mods;                       /* without btnState */
static KeyMap keys;

static int cursor_level;                    /* 0: visible, < 0: hidden */
static bool obscured;

static uint64_t now_us(void) { return em_hooks.now_us ? em_hooks.now_us() : 0; }
static uint32_t tick_of(uint64_t us) { return em_hooks.tick ? em_hooks.tick(us) : (uint32_t)(us * 60 / 1000000); }
uint32_t TickCount(void)
{
    static uint32_t last;
    uint32_t t = tick_of(now_us());
    return last = last - t == 1 ? last : t;     /* (never back, when the display's time is put right by a hair) */
}
uint32_t GetDblTime(void) { return 30; }
uint32_t GetCaretTime(void) { return 32; }

Point em_mouse(void) { return mouse; }
bool em_button(void) { return button; }
uint16_t em_modifiers(void) { return (uint16_t)(mods | (button ? 0 : btnState)); }

static bool deaf, is_input(int what);
static void (*tap)(const EventRecord *e);
static void enqueue(int16_t what, uint32_t message)
{
    if (deaf && is_input(what)) {
        EventRecord t = { what, message, TickCount(), mouse, em_modifiers() };
        if (tap)
            tap(&t);
        return;
    }
    if (qcount == QSIZE) {                  /* full: the oldest event is lost */
        qhead = (qhead + 1) % QSIZE;
        qcount--;
    }
    EventRecord *e = &queue[(qhead + qcount++) % QSIZE];
    e->what = what;
    e->message = message;
    e->when = TickCount();
    e->where = mouse;
    e->modifiers = em_modifiers();
}

static void show_cursor_state(void)
{
    if (em_hooks.cursor_visible)
        em_hooks.cursor_visible(cursor_level >= 0 && !obscured);
}

void em_init(const Rect *mb, Point start)
{
    bounds = *mb;
    mouse = start;
    qhead = qcount = 0;
    button = false;
    mods = 0;
    memset(keys, 0, sizeof keys);
    if (em_hooks.cursor_moved)
        em_hooks.cursor_moved(mouse.h, mouse.v);
}

static volatile uint32_t inputs;                /* counts the person's input (0.72: the screen saver) */
uint32_t em_input_count(void) { return inputs; }
/* While a screen saver runs, the other programs go on behind it, but the
 * key or click that ends it is for nobody (1.8.4). */
void em_deaf(bool on) { deaf = on; }
/* ... except for the one that has the whole screen, which is told of each (1.9: the login screen). */
void em_tap(void (*f)(const EventRecord *e)) { tap = f; }
void em_rest(uint32_t ms) { if (em_hooks.wait) em_hooks.wait((uint64_t)ms * 1000); }

void em_input_mouse_to(int x, int y)
{
    x = MAX(bounds.left, MIN(bounds.right - 1, x));
    y = MAX(bounds.top, MIN(bounds.bottom - 1, y));
    if (x == mouse.h && y == mouse.v)
        return;
    inputs++;
    mouse.h = (int16_t)x;
    mouse.v = (int16_t)y;
    if (em_hooks.cursor_moved)
        em_hooks.cursor_moved(x, y);
    if (obscured) {
        obscured = false;
        show_cursor_state();
    }
}

void em_input_mouse_delta(int dx, int dy) { em_input_mouse_to(mouse.h + dx, mouse.v + dy); }

void em_input_button(bool down, uint16_t extra)
{
    if (down == button)
        return;
    inputs++;
    button = down;
    uint16_t save = mods;
    mods |= extra;
    enqueue(down ? mouseDown : mouseUp, 0);
    mods = save;
}

void em_input_stir(void) { inputs++; }
int em_queued(void) { return qcount; }

void em_input_click_at(Point p)
{
    Point save = mouse;
    mouse = p;
    enqueue(mouseDown, 0);
    enqueue(mouseUp, 0);
    mouse = save;
}

void em_input_key(uint8_t ch, uint8_t keycode, bool down, bool repeat)
{
    inputs++;
    if (keycode < 128) {
        if (down) keys[keycode >> 3] |= (uint8_t)(1 << (keycode & 7));
        else      keys[keycode >> 3] &= (uint8_t)~(1 << (keycode & 7));
    }
    enqueue(!down ? keyUp : repeat ? autoKey : keyDown, (uint32_t)keycode << 8 | ch);
}

static bool shift_seen;
bool em_shift_seen(void) { return shift_seen; }

void em_input_modifiers(uint16_t m)
{
    shift_seen |= (m & shiftKey) != 0;
    mods = m & (cmdKey | shiftKey | alphaLock | optionKey | controlKey);
    /* GetKeys shows the modifier keys too, at their virtual key codes
     * (Command 0x37, Shift 0x38, Caps Lock 0x39, Option 0x3A, Control 0x3B) */
    static const struct { uint16_t bit; uint8_t vk; } mk[] = {
        { cmdKey, 0x37 }, { shiftKey, 0x38 }, { alphaLock, 0x39 }, { optionKey, 0x3a }, { controlKey, 0x3b },
    };
    for (unsigned i = 0; i < sizeof mk / sizeof mk[0]; i++)
        if (mods & mk[i].bit)
            keys[mk[i].vk >> 3] |= (uint8_t)(1 << (mk[i].vk & 7));
        else
            keys[mk[i].vk >> 3] &= (uint8_t)~(1 << (mk[i].vk & 7));
}

void em_input_event(int16_t what, uint32_t message) { enqueue(what, message); }

/* ---- getting events ---- */
static void pump(void)
{
    if (em_hooks.wait)
        em_hooks.wait(0);
}

static bool is_input(int what)
{
    return what == mouseDown || what == mouseUp || what == keyDown || what == keyUp || what == autoKey;
}

static bool from_queue(uint16_t mask, EventRecord *e, bool remove)
{
    bool held = false;                      /* behind another process's mouseDown */
    for (int i = 0; i < qcount; i++) {
        int k = (qhead + i) % QSIZE;
        int what = queue[k].what;
        if (held && is_input(what))
            continue;
        if (em_hooks.accept && !em_hooks.accept(&queue[k])) {
            /* another process's. A mouseDown decides who is in front, so
             * the input behind it waits until that process has taken it:
             * its mouseUp, and keys typed after it, are that process's. */
            if (what == mouseDown)
                held = true;
            continue;
        }
        if (!(mask & (1u << what)))
            continue;
        *e = queue[k];
        if (remove) {
            for (int j = i; j > 0; j--)     /* close the gap (keeps order) */
                queue[(qhead + j) % QSIZE] = queue[(qhead + j - 1) % QSIZE];
            qhead = (qhead + 1) % QSIZE;
            qcount--;
        }
        return true;
    }
    return false;
}

static void stamp(EventRecord *e)
{
    e->when = TickCount();
    e->where = mouse;
    e->modifiers = em_modifiers();
}

/* Activate events first, then the queue, then update events. */
static bool next(uint16_t mask, EventRecord *e, bool remove)
{
    if ((mask & activMask) && em_hooks.activate_event && em_hooks.activate_event(e, remove)) {
        uint32_t msg = e->message;
        uint16_t m = e->modifiers;
        stamp(e);
        e->message = msg;
        e->modifiers = (uint16_t)((e->modifiers & ~activeFlag) | (m & activeFlag));
        return true;
    }
    if (from_queue(mask, e, remove)) {
        if (remove && em_hooks.taken)
            em_hooks.taken(e);
        if (!(remove && e->what == mouseDown && em_hooks.system_click && em_hooks.system_click(e)))
            return true;
    }
    if ((mask & updateMask) && em_hooks.update_event && em_hooks.update_event(e, remove)) {
        uint32_t msg = e->message;
        stamp(e);
        e->message = msg;
        return true;
    }
    if (em_hooks.high_level && em_hooks.high_level(mask, e, remove)) {
        uint32_t msg = e->message;
        Point id = e->where;                    /* the event ID, not the mouse */
        stamp(e);
        e->message = msg;
        e->where = id;
        return true;
    }
    e->what = nullEvent;
    e->message = 0;
    stamp(e);
    return false;
}

bool em_pending(void)
{
    EventRecord e;
    return next(everyEvent, &e, false) || (em_hooks.nudged && em_hooks.nudged(false));
}

bool GetNextEvent(uint16_t mask, EventRecord *e)
{
    pump();
    return next(mask, e, true);
}

bool EventAvail(uint16_t mask, EventRecord *e)
{
    pump();
    return next(mask, e, false);
}

bool WaitNextEvent(uint16_t mask, EventRecord *e, uint32_t sleep, RgnHandle mouseRgn)
{
    /* Until so many ticks have begun, as on a Macintosh: a game that takes
     * ten milliseconds over a picture waits for the other six (2.2.2; it
     * was a whole tick more, and three pictures in ten were missed). */
    uint64_t start = now_us(), end = start + (uint64_t)sleep * 1000000 / 60;
    if (sleep && sleep < 600) {
        uint64_t tick = tick_of(start) + (uint64_t)sleep;
        end = em_hooks.tick_at ? em_hooks.tick_at(tick) : (tick * 1000000 + 59) / 60;
    }
    for (;;) {
        pump();
        if (next(mask, e, true))
            return true;
        if (em_hooks.nudged && em_hooks.nudged(true))
            return false;
        if (mouseRgn && (mask & osMask) && !PtInRgn(mouse, mouseRgn)) {
            e->what = osEvt;
            e->message = mouseMovedMessage << 24;
            return true;
        }
        uint64_t now = now_us();
        if (now >= end || !em_hooks.wait)
            return false;                   /* e is a null event */
        em_hooks.wait(end - now);
    }
}

OSErr PostEvent(int16_t what, uint32_t message)
{
    if (what < 0 || what > 15)
        return 1;                           /* evtNotEnb */
    enqueue(what, message);
    return noErr;
}

void FlushEvents(uint16_t which, uint16_t stop)
{
    pump();
    int n = 0;
    for (int i = 0; i < qcount; i++) {
        EventRecord *e = &queue[(qhead + i) % QSIZE];
        uint16_t bit = (uint16_t)(1u << e->what);
        if (bit & stop) {                   /* keep it and everything after */
            for (; i < qcount; i++)
                queue[(qhead + n++) % QSIZE] = queue[(qhead + i) % QSIZE];
            break;
        }
        if (!(bit & which))
            queue[(qhead + n++) % QSIZE] = *e;
    }
    qcount = n;
}

void GetMouse(Point *p)
{
    pump();
    *p = mouse;
    if (qd_port())
        GlobalToLocal(p);
}

bool Button(void)
{
    pump();
    return button;
}

/* Down, and no button event is waiting since the mouseDown just handled. */
bool StillDown(void)
{
    EventRecord e;
    pump();
    return button && !from_queue(mDownMask | mUpMask, &e, false);
}

bool WaitMouseUp(void)
{
    EventRecord e;
    pump();
    if (from_queue(mUpMask, &e, false)) {
        from_queue(mUpMask, &e, true);
        return false;
    }
    return button && !from_queue(mDownMask, &e, false);
}

void GetKeys(KeyMap k) { pump(); memcpy(k, keys, sizeof keys); }

/* ---- cursor ---- */
void SetCursor(const Cursor *c)
{
    if (!c)                 /* SetCursor(*GetCursor(n)) of a cursor that isn't there: nothing */
        return;
    uint32_t px[256];
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            bool d = c->data[y] & (0x8000 >> x), m = c->mask[y] & (0x8000 >> x);
            px[y * 16 + x] = d ? 0xff000000u : m ? 0xffffffffu : 0;
        }
    if (em_hooks.cursor_image)
        em_hooks.cursor_image(px, 16, 16, c->hotSpot.h, c->hotSpot.v);
    /* GetCursor(watchCursor), as in tools/mkrom.py: the desktop shows its hourglass */
    static const uint16_t watch[16] = { 0x0ff0, 0x0ff0, 0x0ff0, 0x1ff8, 0x300c, 0x6106, 0x4102, 0x4103, 0x41e3, 0x4002, 0x6006, 0x300c, 0x1ff8, 0x0ff0, 0x0ff0, 0x0ff0 };
    if (em_hooks.cursor_watch)
        em_hooks.cursor_watch(!memcmp(c->data, watch, sizeof watch));
}

void InitCursor(void)
{
    Cursor a;
    qd_arrow(&a);
    SetCursor(&a);
    cursor_level = 0;
    obscured = false;
    show_cursor_state();
}

void HideCursor(void) { cursor_level--; show_cursor_state(); }
void ShowCursor(void) { if (cursor_level < 0) cursor_level++; show_cursor_state(); }
void ObscureCursor(void) { obscured = true; show_cursor_state(); }
