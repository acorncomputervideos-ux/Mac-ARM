/*
 * Kernel side of the Event Manager: turns the kernel event queue (USB HID,
 * the serial console, storage and worker threads) into Event Manager
 * input, and connects the pointer to the display.
 *
 * USB keys carry their HID usage, which is translated into the Mac
 * virtual key codes that applications see in keyCodeMask (the published
 * Apple Extended Keyboard codes). A right click is a control-click, the
 * Mac OS 8 convention for contextual menus.
 *
 * The serial console is a pointer device by default ("mouse keys"):
 *   w a s d / arrows  move 8 px      W A S D   move 32 px
 *   space, Return     click          h         press / release (to drag)
 *   r                 right click
 *   `                 switch to typing (keys go to applications) and back
 *   ?                 help           !         test exception (debug)
 */
#include "accel.h"
#include "toolbox/tabkeys.h"
#include "toolbox/eventsrc.h"
#include "toolbox/sound.h"
#include "toolbox/speak.h"
#include "toolbox/eventmgr.h"
#include "toolbox/kchr.h"
#include "gfx/gfx.h"
#include "fb.h"
#include "sched.h"
#include "vblank.h"
#include "ui/busy.h"
#include "ui/screenshot.h"
#include "events.h"
#include "hidreport.h"
#include "kprintf.h"
#include "timer.h"
#include "heap.h"
#include "toolbox/memory.h"
#include "toolbox/process.h"

/* HID usage (0x04..0x52) -> Mac virtual key code; 0xff: none */
static const uint8_t hid_mac[0x53] = {
    [0x04] = 0x00, [0x05] = 0x0b, [0x06] = 0x08, [0x07] = 0x02, [0x08] = 0x0e, [0x09] = 0x03,
    [0x0a] = 0x05, [0x0b] = 0x04, [0x0c] = 0x22, [0x0d] = 0x26, [0x0e] = 0x28, [0x0f] = 0x25,
    [0x10] = 0x2e, [0x11] = 0x2d, [0x12] = 0x1f, [0x13] = 0x23, [0x14] = 0x0c, [0x15] = 0x0f,
    [0x16] = 0x01, [0x17] = 0x11, [0x18] = 0x20, [0x19] = 0x09, [0x1a] = 0x0d, [0x1b] = 0x07,
    [0x1c] = 0x10, [0x1d] = 0x06,
    [0x1e] = 0x12, [0x1f] = 0x13, [0x20] = 0x14, [0x21] = 0x15, [0x22] = 0x17, [0x23] = 0x16,
    [0x24] = 0x1a, [0x25] = 0x1c, [0x26] = 0x19, [0x27] = 0x1d,
    [0x28] = 0x24, [0x29] = 0x35, [0x2a] = 0x33, [0x2b] = 0x30, [0x2c] = 0x31, [0x2d] = 0x1b,
    [0x2e] = 0x18, [0x2f] = 0x21, [0x30] = 0x1e, [0x31] = 0x2a, [0x33] = 0x29, [0x34] = 0x27,
    [0x35] = 0x32, [0x36] = 0x2b, [0x37] = 0x2f, [0x38] = 0x2c,
    [0x3a] = 0x7a, [0x3b] = 0x78, [0x3c] = 0x63, [0x3d] = 0x76, [0x3e] = 0x60, [0x3f] = 0x61,
    [0x40] = 0x62, [0x41] = 0x64, [0x42] = 0x65, [0x43] = 0x6d, [0x44] = 0x67, [0x45] = 0x6f,
    [0x4a] = 0x73, [0x4b] = 0x74, [0x4c] = 0x75, [0x4d] = 0x77, [0x4e] = 0x79,
    [0x4f] = 0x7c, [0x50] = 0x7b, [0x51] = 0x7d, [0x52] = 0x7e,
};

static uint8_t mac_key(uint8_t usage)
{
    if (usage == 0x32)                  /* ISO # (where ANSI has \) */
        return 0x2a;
    if (usage == 0x64)                  /* the ISO key left of Z */
        return 0x0a;
    return usage < sizeof hid_mac ? hid_mac[usage] : 0x7f;
}

uint8_t hid_usage_of(uint8_t vk)
{
    for (unsigned u = 4; u < sizeof hid_mac; u++)
        if (hid_mac[u] == vk)
            return u > 4 && !vk ? 0 : (uint8_t)u;
    return 0;
}

/* The key a US keyboard would have used for a character (serial input). */
static uint8_t key_of_char(uint8_t c)
{
    static const char plain[] = "abcdefghijklmnopqrstuvwxyz1234567890\r\x1b\b\t -=[]\\#;'`,./";
    static const char shift[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ!@#$%^&*()\r\x1b\b\t _+{}|~:\"~<>?";
    for (int i = 0; plain[i]; i++)
        if (plain[i] == c || shift[i] == c)
            return mac_key((uint8_t)(0x04 + i));
    return 0x7f;
}

static uint16_t mac_mods(uint32_t usb)
{
    uint16_t m = 0;
    if (usb & MOD_CMD)    m |= cmdKey;
    if (usb & MOD_SHIFT)  m |= shiftKey;
    if (usb & MOD_OPTION) m |= optionKey;
    if (usb & 0x40)       m |= rightOptionKey;  /* right Alt: AltGr */
    if (usb & MOD_CTRL)   m |= controlKey;
    return m;
}

static bool anything;                   /* Command-Space */
static int force_quit;                  /* 1: its window; 2: the program in front goes at once */
bool eventsrc_take_anything(void)
{
    bool r = anything;
    anything = false;
    return r;
}
int eventsrc_take_force_quit(void)
{
    int r = force_quit;
    force_quit = 0;
    return r;
}

/* The last of the power, sleep and volume keys pressed (HK_*), for the Finder (1.0). */
static int special_key;
int eventsrc_take_special(void)
{
    int k = special_key;
    special_key = 0;
    return k;
}

static bool serial_typing, held, serial_cmd;
static int esc;

/* The button, unless an area of the screen is being chosen (0.80). */
static void press(bool down, uint16_t extra)
{
    if (shot_choosing())
        shot_button(down);
    else
        em_input_button(down, extra);
}

/* Command-Shift-3 and -4, by the keys' places on any layout, and Escape
 * (or any key) while choosing an area. True: the key was for us. */
static bool shot_key(uint8_t vk, uint16_t mods, bool down)
{
    static uint8_t eaten;                       /* its release is ours too */
    if (!down)
        return eaten && eaten == vk + 1 ? (eaten = 0, true) : false;
    if (shot_choosing()) {
        shot_cancel();
        eaten = (uint8_t)(vk + 1);
        return true;
    }
    if ((mods & (cmdKey | shiftKey)) != (cmdKey | shiftKey) || (vk != 0x14 && vk != 0x15))
        return false;
    if (eaten != vk + 1) {                      /* not again as the key repeats */
        if (vk == 0x14)
            shot_screen();
        else
            shot_area_begin();
    }
    eaten = (uint8_t)(vk + 1);
    return true;
}

static void serial_click(void)
{
    press(true, 0);
    press(false, 0);
}

static void serial_char(uint8_t c)
{
    if (tab_held() && c != '^' && !serial_cmd) {
        if (c == 27)
            tab_key(0x29, MOD_CMD, true);
        else if (c == 'q')
            tab_key(0x14, MOD_CMD, true);
        else
            tab_mods(0);
        return;
    }
    if (c == '`') {
        serial_typing = !serial_typing;
        kprintf("serial console: %s\n", serial_typing ? "typing (` for the pointer)" : "pointer (` for typing)");
        return;
    }
    if (serial_typing) {
        if (c == '\n')
            c = '\r';
        uint8_t k = key_of_char(c);
        em_input_key(c, k, true, false);
        em_input_key(c, k, false, false);
        return;
    }
    if (serial_cmd) {                            /* '^' then a key: that key with Command */
        serial_cmd = false;
        uint8_t k = key_of_char(c);
        if (c == '\t') {                         /* held until any other key, which lets go */
            tab_key(0x2b, MOD_CMD, true);
            tab_key(0x2b, MOD_CMD, false);
            return;
        }
        if (c == 'q' && tab_held()) {
            tab_key(0x14, MOD_CMD, true);
            tab_key(0x14, MOD_CMD, false);
            return;
        }
        if (c == ' ') {
            anything = true;
            return;
        }
        if (c == '#' || c == '$') {             /* Shift-3, Shift-4 */
            shot_key(k, cmdKey | shiftKey, true);
            shot_key(k, 0, false);
            return;
        }
        em_input_modifiers(cmdKey);
        em_input_key(c, k, true, false);
        em_input_key(c, k, false, false);
        em_input_modifiers(0);
        return;
    }
    if (esc == 1) { esc = c == '[' ? 2 : 0; return; }
    if (esc == 2) {
        esc = 0;
        if (c == 'A') em_input_mouse_delta(0, -8);
        else if (c == 'B') em_input_mouse_delta(0, 8);
        else if (c == 'C') em_input_mouse_delta(8, 0);
        else if (c == 'D') em_input_mouse_delta(-8, 0);
        return;
    }
    switch (c) {
    case 27:  esc = 1; break;
    case 'w': em_input_mouse_delta(0, -8); break;
    case 's': em_input_mouse_delta(0, 8); break;
    case 'a': em_input_mouse_delta(-8, 0); break;
    case 'd': em_input_mouse_delta(8, 0); break;
    case 'W': em_input_mouse_delta(0, -32); break;
    case 'S': em_input_mouse_delta(0, 32); break;
    case 'A': em_input_mouse_delta(-32, 0); break;
    case 'D': em_input_mouse_delta(32, 0); break;
    case ' ': case '\r': case '\n':
        if (held) { held = false; press(false, 0); }
        else serial_click();
        break;
    case '^': serial_cmd = true; break;
    case '+': event_post(EV_WHEEL, 1); break;
    case '-': event_post(EV_WHEEL, (uint32_t)-1); break;
    case 'P': event_post(EV_SPECIAL, HK_POWER); break;
    case 'h':
        held = !held;
        press(held, 0);
        break;
    case 'r':
        press(true, controlKey);
        press(false, 0);
        break;
    case '!':   /* deliberate BRK: tests the exception path */
        kprintf("Triggering a test exception...\n");
        __asm__ volatile("brk #0x99");
        break;
    case 'm':   /* memory, for the stress test (tests/stress): leaks show as growth */
        kprintf("mem: kernel heap %u bytes in use, system zone %u in use, %d applications, %u bad calls\n",
                (unsigned)heap_bytes_in_use(), (unsigned)zone_used(SystemZone()), proc_count(),
                (unsigned)mm_bad_total);
        break;
    case 'M': heap_report(); break;   /* who holds the kernel heap */
    case '?': {
        Point p = em_mouse();
        kprintf("pointer at %d,%d. arrows/wasd move, WASD fast, space click, h press/release, r right click, ` typing, "
                "^ then a key: with Command, m memory, M heap by caller\n", p.h, p.v);
        break;
    }
    }
}

/* ---- the pointer ----
 * It is drawn where the mouse is as each report comes in (pointer_moved,
 * on the USB thread), as a Mac moved it from an interrupt, so it stays
 * smooth while a program is busy. The programs learn of the same moves
 * later, from the queue; until they have had the last one, what the Event
 * Manager says about the pointer's place is old and is not shown. */
static int live_x, live_y, screen_w, screen_h;
static volatile int on_the_way;                 /* moves shown and not yet fed */

void pointer_led(int dx, int dy)
{
    if (!screen_w)
        return;
    live_x = MAX(0, MIN(screen_w - 1, live_x + dx));
    live_y = MAX(0, MIN(screen_h - 1, live_y + dy));
    __atomic_add_fetch(&on_the_way, 1, __ATOMIC_SEQ_CST);
    gfx_cursor_live(live_x, live_y);
}

void pointer_moved(int *dx, int *dy)
{
    static struct accel hand;
    if (!screen_w)
        return;
    accel_move(&hand, timer_us(), *dx, *dy, dx, dy);
    pointer_led(*dx, *dy);
}

void pointer_unmoved(void)
{
    if (screen_w)
        __atomic_sub_fetch(&on_the_way, 1, __ATOMIC_SEQ_CST);
}

static void cursor_moved(int x, int y)
{
    if (on_the_way > 0)
        return;
    live_x = x;
    live_y = y;
    gfx_cursor_move(x, y);
}

static void feed(const struct event *e)
{
    switch (e->what) {
    case EV_MOUSE_MOVED: {
        em_input_mouse_delta((int16_t)(e->message & 0xffff), (int16_t)(e->message >> 16));
        if (on_the_way > 0 && !__atomic_sub_fetch(&on_the_way, 1, __ATOMIC_SEQ_CST)) {
            Point p = em_mouse();                       /* the last: both agree again */
            cursor_moved(p.h, p.v);
        }
        break;
    }
    case EV_MOUSE_DOWN:
    case EV_MOUSE_UP:
        if (e->message == 1 || e->message == 2)        /* right button: control-click */
            press(e->what == EV_MOUSE_DOWN, e->message == 2 ? controlKey : 0);
        break;
    case EV_WHEEL:
        proc_wheel((int)e->message);
        em_input_stir();
        break;
    case EV_SPECIAL:
        em_input_stir();
        special_key = (int)e->message;
        break;
    case EV_MODIFIERS:
        tab_mods(e->message);
        em_input_modifiers(mac_mods(e->message));
        break;
    case EV_KEY_DOWN:
    case EV_KEY_UP: {
        uint8_t c = (uint8_t)e->message, usage = (uint8_t)(e->message >> 8);
        if (e->what == EV_KEY_DOWN && events_force_quit_at() && events_force_keys(e->message)) {
            events_force_quit_taken();                 /* Command-Option-Escape: the Finder's */
            force_quit = events_force_keys(e->message);
            break;
        }
        if (usage == 0x2c && (e->message >> 16 & (MOD_CMD | MOD_CTRL | MOD_OPTION)) == (e->message >> 16 & MOD_CMD) && (e->message >> 16 & MOD_CMD)) {
            if (e->what == EV_KEY_DOWN && !(e->message & KEY_REPEAT))
                anything = true;               /* Command-Space: Find Anything, the Finder's too */
            break;
        }
        if (usage && tab_key(usage, e->message >> 16 & 0xff, e->what == EV_KEY_DOWN))
            break;                                     /* Command-Tab: the switcher's, in the Finder */
        if (!usage) {                                  /* the serial console */
            if (e->what == EV_KEY_DOWN)
                serial_char(c);
            break;
        }
        uint16_t mods = mac_mods(e->message >> 16) | ((e->message & KEY_CAPS) ? alphaLock : 0);
        em_input_modifiers(mods);
        /* the character from the keyboard layout (dead keys wait for the next key) */
        uint8_t vk = mac_key(usage);
        bool down = e->what == EV_KEY_DOWN;
        if (shot_key(vk, mods, down))
            break;
        uint32_t t = kbd_translate(vk, mods, !down, c);
        if (!t && down)
            break;
        if ((t >> 16) & 0xff) {                        /* an accent that did not combine */
            em_input_key((uint8_t)(t >> 16), vk, true, false);
            em_input_key((uint8_t)(t >> 16), vk, false, false);
        }
        em_input_key((uint8_t)t, vk, down, e->message & KEY_REPEAT);
        break;
    }
    case EV_DISK:
        em_input_event(diskEvt, e->message);
        break;
    case EV_APP:
        em_input_event(app1Evt, e->message);
        break;
    }
}

/* ---- keeping step with the display (2.2.2; vblank.h) ----
 * Something large that moves goes to the display as it begins a picture,
 * and all of it is there before the picture reaches it: nothing is torn,
 * and every picture is shown for the same time. What changes now and then
 * goes at once, as ever. */
enum { IN_TIME = 2200, MOVING = 60000, LOOK_EVERY = 20000000 };     /* microseconds */
static uint64_t look_at;
static void until(uint64_t us)              /* threads sleep in steps of 2 ms: the rest is waited for here */
{
    for (uint64_t now = timer_us(); now < us; now = timer_us())
        if (us - now > 2600)
            thread_sleep_ms((us - now - 2200) / 1000 + 1);
        else
            __asm__ volatile("yield");
}
static void look_again(uint64_t next)       /* does it still begin them when it is thought to? */
{
    until(next - 900);
    bool ok = fb_wait_picture();
    vblank_seen(ok ? timer_us() : next + 5000);
    look_at = timer_us() + LOOK_EVERY;
}
static void in_step(void)
{
    static uint64_t large;
    if (!vblank_on() || gfx_changed() < screen_w * screen_h / 12)
        return;
    uint64_t now = timer_us(), was = large;
    large = now;
    if (now - was > MOVING)
        return;
    uint64_t next = vblank_next(now), late = now - MIN(now, vblank_last(now));
    if (late > IN_TIME) {
        if (now >= look_at)
            look_again(next);
        until(next);
        large = timer_us();
    }
}

/* Before sleeping, show what has been drawn: this keeps the display up to
 * date in the application's event loop and in every Toolbox tracking
 * loop (menus, window dragging) alike. */
static void wait(uint64_t timeout_us)
{
    struct event e;
    busy_rest(true);
    speak_idle();
    snd_idle();                             /* sound callbacks for the running program */
    uint64_t deadline = timer_us() + timeout_us;
    in_step();
    shot_present();
    if (vblank_on() && timeout_us > 60000 && timer_us() >= look_at)     /* nothing moves: a good time */
        look_again(vblank_next(timer_us() + 1000));
    while (event_wait(&e, deadline)) {
        feed(&e);
        deadline = timer_us();              /* got one: drain the rest, then return */
    }
    busy_rest(false);
}

static uint64_t now(void) { return timer_us(); }

void eventsrc_init(int sw, int sh)
{
    em_hooks.wait = wait;
    em_hooks.now_us = now;
    if (vblank_learn(fb_signal.pixels, fb_signal.khz, fb_wait_picture, timer_us)) {
        em_hooks.tick = vblank_tick;
        em_hooks.tick_at = vblank_tick_at;
        look_at = timer_us() + LOOK_EVERY;
    }
    if (fb_signal.khz)
        kprintf("display: %s\n", !vblank_on() ? "doesn't say when its pictures begin" : vblank_ticks() ? "a tick is a picture" : "pictures in step");
    em_hooks.cursor_image = gfx_cursor_set;
    em_hooks.cursor_moved = cursor_moved;
    em_hooks.cursor_visible = gfx_cursor_show;
    em_hooks.cursor_watch = busy_watch;
    Rect b = { 0, 0, (int16_t)sh, (int16_t)sw };
    em_init(&b, (Point){ (int16_t)(sh / 2 + 60), (int16_t)(sw / 2) });
    live_x = sw / 2;
    live_y = sh / 2 + 60;
    screen_h = sh;
    screen_w = sw;
    InitCursor();
    busy_init();
}
