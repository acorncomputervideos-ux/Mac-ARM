/* Host unit test for src/toolbox/eventmgr.c, with a fake clock and a
 * scripted input source in place of the kernel. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "toolbox/eventmgr.h"
#include "toolbox/qdint.h"

void *kmalloc(size_t n) { return malloc(n); }
void kfree(void *p) { free(p); }

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static uint64_t clock_us;
static int watch_on = -1;
static void fake_watch(bool on) { watch_on = on; }
static uint64_t fake_now(void) { return clock_us; }

/* scripted input: at time t, call fn(arg) */
struct step { uint64_t t; void (*fn)(int); int arg; };
static struct step script[64];
static int nscript, waits;

static void at(uint64_t t, void (*fn)(int), int arg) { script[nscript++] = (struct step){ t, fn, arg }; }
static void fire_due(void)
{
    for (int i = 0; i < nscript; i++)
        if (script[i].fn && script[i].t <= clock_us) {
            void (*fn)(int) = script[i].fn;
            script[i].fn = NULL;
            fn(script[i].arg);
        }
}
static void fake_wait(uint64_t timeout)
{
    waits++;
    uint64_t end = clock_us + timeout, next = end;
    for (int i = 0; i < nscript; i++)
        if (script[i].fn && script[i].t < next)
            next = script[i].t;
    if (timeout && next > clock_us)
        clock_us = next;                    /* sleep until the next input or the timeout */
    fire_due();
}

static int cur_x, cur_y, cur_vis = -1;
static void moved(int x, int y) { cur_x = x; cur_y = y; }
static void vis(bool on) { cur_vis = on; }
static void image(const uint32_t *px, int w, int h, int hx, int hy) { (void)px; (void)w; (void)h; (void)hx; (void)hy; }

static void press(int d) { em_input_button(d, 0); }
static void key(int c) { em_input_key((uint8_t)c, 0x0c, true, false); }
static void move(int d) { em_input_mouse_delta(d, d); }

/* Window Manager stand-ins */
static int pending_activate, pending_update;
static bool act(EventRecord *e, bool remove)
{
    if (!pending_activate) return false;
    e->what = activateEvt; e->message = 0x1234; e->modifiers = activeFlag;
    if (remove) pending_activate--;
    return true;
}
static bool upd(EventRecord *e, bool remove)
{
    if (!pending_update) return false;
    e->what = updateEvt; e->message = 0x5678;
    if (remove) pending_update--;
    return true;
}

int main(void)
{
    uint32_t size = 4u << 20;
    guest_init(calloc(1, size), size);
    InitZone(0x1000, size, 64);
    em_hooks = (struct em_hooks){ fake_wait, fake_now, image, moved, vis, act, upd };
    Rect b = { 0, 0, 480, 640 };
    em_init(&b, (Point){ 100, 200 });
    InitCursor();
    EventRecord e;

    CHECK(cur_x == 200 && cur_y == 100 && cur_vis == 1, "pointer placed and shown");
    CHECK(!GetNextEvent(everyEvent, &e) && e.what == nullEvent && (e.modifiers & btnState), "null event, button up");

    /* order, masks, where/when/modifiers */
    clock_us = 1000000;
    em_input_mouse_delta(5, -3);
    em_input_modifiers(cmdKey | shiftKey);
    em_input_button(true, 0);
    em_input_key('a', 0x00, true, false);
    em_input_button(false, 0);
    em_input_modifiers(0);
    em_input_event(diskEvt, 7);
    CHECK(cur_x == 205 && cur_y == 97, "pointer follows the mouse");
    CHECK(GetNextEvent(keyDownMask, &e) && e.what == keyDown && e.message == 'a' && (e.modifiers & cmdKey),
          "masked: key first");
    CHECK(GetNextEvent(everyEvent, &e) && e.what == mouseDown && e.where.h == 205 && e.where.v == 97 &&
          (e.modifiers & (cmdKey | shiftKey)) == (cmdKey | shiftKey) && !(e.modifiers & btnState) && e.when == 60,
          "mouseDown with where, when and modifiers");
    CHECK(EventAvail(everyEvent, &e) && e.what == mouseUp, "EventAvail peeks");
    CHECK(GetNextEvent(everyEvent, &e) && e.what == mouseUp && (e.modifiers & btnState), "mouseUp");
    CHECK(GetNextEvent(everyEvent, &e) && e.what == diskEvt && e.message == 7, "diskEvt");
    CHECK(!GetNextEvent(everyEvent, &e), "queue empty");

    /* activate before queued events, update only when nothing else */
    pending_activate = pending_update = 1;
    PostEvent(keyDown, 'x');
    CHECK(GetNextEvent(everyEvent, &e) && e.what == activateEvt && e.message == 0x1234 && (e.modifiers & activeFlag), "activate first");
    CHECK(GetNextEvent(everyEvent, &e) && e.what == keyDown, "then the queue");
    CHECK(GetNextEvent(everyEvent, &e) && e.what == updateEvt && e.message == 0x5678, "then update");
    CHECK(!GetNextEvent(everyEvent, &e), "then null");

    /* FlushEvents: remove keys, stop at the first disk event */
    PostEvent(keyDown, '1'); PostEvent(mouseDown, 0); PostEvent(keyDown, '2');
    PostEvent(diskEvt, 0); PostEvent(keyDown, '3');
    FlushEvents(keyDownMask, diskMask);
    CHECK(GetNextEvent(everyEvent, &e) && e.what == mouseDown, "flush kept mouseDown");
    CHECK(GetNextEvent(everyEvent, &e) && e.what == diskEvt, "flush stopped at disk");
    CHECK(GetNextEvent(everyEvent, &e) && e.what == keyDown && e.message == '3', "events after the stop survive");
    FlushEvents(everyEvent, 0);

    /* overflow loses the oldest */
    for (int i = 0; i < 40; i++)
        PostEvent(keyDown, (uint32_t)i);
    CHECK(GetNextEvent(everyEvent, &e) && e.message == 8, "oldest dropped: first is %u", e.message);
    FlushEvents(everyEvent, 0);

    /* WaitNextEvent sleeps until input or the timeout */
    clock_us = 2000000;
    at(2500000, key, 'k');
    CHECK(WaitNextEvent(everyEvent, &e, 60, 0) && e.what == keyDown && e.message == ('k' | 0x0c00) && clock_us == 2500000,
          "WaitNextEvent wakes for input at %llu", (unsigned long long)clock_us);
    CHECK(!WaitNextEvent(everyEvent, &e, 30, 0) && e.what == nullEvent && clock_us == 3000000, "times out after 30 ticks");
    clock_us = 3000000 + 11000;                 /* part of the way through a tick: to the next one, not a whole one from now (2.2.2) */
    CHECK(!WaitNextEvent(everyEvent, &e, 1, 0) && clock_us >= 3016000 && clock_us <= 3017000, "to the next tick: %llu", (unsigned long long)clock_us);
    clock_us = 3000000;

    /* mouse-moved osEvt when leaving mouseRgn */
    RgnHandle r = NewRgn();
    SetRectRgn(r, 0, 0, 300, 300);
    at(3100000, move, 200);
    CHECK(WaitNextEvent(everyEvent, &e, 60, r) && e.what == osEvt && e.message >> 24 == mouseMovedMessage,
          "osEvt mouse-moved message");
    em_input_mouse_to(1000, -5);
    CHECK(em_mouse().h == 639 && em_mouse().v == 0, "pointer stays on the screen");

    /* StillDown / WaitMouseUp / Button */
    em_input_button(true, 0);
    GetNextEvent(everyEvent, &e);
    CHECK(Button() && StillDown() && WaitMouseUp(), "held down");
    at(clock_us + 1000, press, 0);
    clock_us += 2000;
    CHECK(!WaitMouseUp() && !Button(), "released: WaitMouseUp is false and takes the mouseUp");
    CHECK(!GetNextEvent(mUpMask, &e), "mouseUp was consumed");
    em_input_button(true, 0);
    em_input_button(false, 0);
    em_input_button(true, 0);
    GetNextEvent(mDownMask, &e);
    CHECK(Button() && !StillDown(), "StillDown is false once more button events are queued");
    em_input_button(false, 0);
    FlushEvents(everyEvent, 0);

    /* keys: auto-key, key up, GetKeys */
    em_input_key('q', 0x0c, true, false);
    em_input_key('q', 0x0c, true, true);
    KeyMap km;
    GetKeys(km);
    CHECK(km[1] & 0x10, "GetKeys: key 0x0C down");
    em_input_key('q', 0x0c, false, false);
    GetKeys(km);
    CHECK(!(km[1] & 0x10), "GetKeys: key up");
    CHECK(GetNextEvent(everyEvent, &e) && e.what == keyDown, "keyDown");
    CHECK(GetNextEvent(everyEvent, &e) && e.what == autoKey, "autoKey");
    CHECK(GetNextEvent(everyEvent, &e) && e.what == keyUp && (e.message & keyCodeMask) == 0x0c00, "keyUp");

    /* cursor level */
    HideCursor(); HideCursor(); ShowCursor();
    CHECK(cur_vis == 0, "hidden while level < 0");
    ShowCursor();
    CHECK(cur_vis == 1, "shown again");
    ObscureCursor();
    CHECK(cur_vis == 0, "obscured");
    em_input_mouse_delta(-1, 0);
    CHECK(cur_vis == 1, "moving the mouse shows it again");

    /* the system's watch pointer (tools/mkrom.py) is told from others */
    static const char *const watch[16] = {
        "....########....", "....########....", "....########....", "...##########...", "..##........##..", ".##....#.....##.",
        ".#.....#......#.", ".#.....#......##", ".#.....####...##", ".#............#.", ".##..........##.", "..##........##..",
        "...##########...", "....########....", "....########....", "....########...." };
    Cursor cu;
    memset(&cu, 0, sizeof cu);
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++)
            cu.data[y] |= (uint16_t)((watch[y][x] == '#') << (15 - x));
    em_hooks.cursor_watch = fake_watch;
    SetCursor(&cu);
    CHECK(watch_on == 1, "the watch is known");
    InitCursor();
    CHECK(watch_on == 0, "the arrow ends it");

    /* GetMouse is local to the port */
    qd_init_screen(NewPtrClear(640 * 480 * 4), 640, 480, 640 * 4);
    InitGraf(NewPtrClear(256) + 200);
    NewPortNative(true);
    SetOrigin(-10, -20);
    em_input_mouse_to(50, 60);
    Point p;
    GetMouse(&p);
    CHECK(p.h == 40 && p.v == 40, "GetMouse local: %d,%d", p.h, p.v);
    CHECK(TickCount() == clock_us * 60 / 1000000, "TickCount");

    if (fails) { printf("events: %d check(s) FAILED\n", fails); return 1; }
    printf("events: all checks passed\n");
    return 0;
}
