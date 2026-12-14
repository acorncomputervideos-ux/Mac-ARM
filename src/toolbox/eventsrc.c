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
 *   `                 switch to typing (keys go to applications) and back
 *   @x,y;             move the pointer to x, y (for scripted tests)
 * While typing, Ctrl-Q (0x11) holds the command key for the next character.
 *   ?                 help           !         test exception (debug)
 */
#include "toolbox/eventsrc.h"
#include "toolbox/sound.h"
#include "toolbox/eventmgr.h"
#include "toolbox/kchr.h"
#include "gfx/gfx.h"
#include "events.h"
#include "kprintf.h"
#include "timer.h"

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

static bool serial_typing, held;
static int esc;
static bool cmd_next;
static int tracking = 1;                    /* the Mouse control panel: 0 slow, 1 normal, 2 fast */

void eventsrc_set_tracking(int level) { tracking = level < 0 ? 0 : level > 2 ? 2 : level; }
static int warp = -1, warp_x, warp_y;       /* @x,y; : -1 off, 0 reading x, 1 reading y */

static void serial_click(void)
{
    em_input_button(true, 0);
    em_input_button(false, 0);
}

static void serial_char(uint8_t c)
{
    if (c == '`') {
        serial_typing = !serial_typing;
        kprintf("serial console: %s\n", serial_typing ? "typing (` for the pointer)" : "pointer (` for typing)");
        return;
    }
    if (serial_typing) {
        if (c == 0x11) {
            cmd_next = true;
            return;
        }
        if (c == '\n')
            c = '\r';
        uint8_t k = key_of_char(c);
        if (cmd_next)
            em_input_modifiers(cmdKey);
        em_input_key(c, k, true, false);
        em_input_key(c, k, false, false);
        if (cmd_next)
            em_input_modifiers(0);
        cmd_next = false;
        return;
    }
    if (warp >= 0) {
        int *v = warp ? &warp_y : &warp_x;
        if (c >= '0' && c <= '9')
            *v = *v * 10 + (c - '0');
        else if (c == ',')
            warp = 1;
        else {
            if (c == ';')
                em_input_mouse_to(warp_x, warp_y);
            warp = -1;
        }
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
    case '@': warp = 0; warp_x = warp_y = 0; break;
    case 'w': em_input_mouse_delta(0, -8); break;
    case 's': em_input_mouse_delta(0, 8); break;
    case 'a': em_input_mouse_delta(-8, 0); break;
    case 'd': em_input_mouse_delta(8, 0); break;
    case 'W': em_input_mouse_delta(0, -32); break;
    case 'S': em_input_mouse_delta(0, 32); break;
    case 'A': em_input_mouse_delta(-32, 0); break;
    case 'D': em_input_mouse_delta(32, 0); break;
    case ' ': case '\r': case '\n':
        if (held) { held = false; em_input_button(false, 0); }
        else serial_click();
        break;
    case 'h':
        held = !held;
        em_input_button(held, 0);
        break;
    case '!':   /* deliberate BRK: tests the exception path */
        kprintf("Triggering a test exception...\n");
        __asm__ volatile("brk #0x99");
        break;
    case '?': {
        Point p = em_mouse();
        kprintf("pointer at %d,%d. arrows/wasd move, WASD fast, space click, h press/release, ` typing\n", p.h, p.v);
        break;
    }
    }
}

static void feed(const struct event *e)
{
    switch (e->what) {
    case EV_MOUSE_MOVED: {
        /* simple acceleration: slow movements stay precise */
        int dx = (int16_t)(e->message & 0xffff), dy = (int16_t)(e->message >> 16);
        int speed = ABS(dx) + ABS(dy), k = speed > 24 ? 3 : speed > 8 ? 2 : 1;
        if (tracking == 0)
            k = 1;                                      /* slow: no acceleration */
        else if (tracking == 2)
            k = k == 1 ? 2 : k + 1;                     /* fast */
        em_input_mouse_delta(dx * k, dy * k);
        break;
    }
    case EV_MOUSE_DOWN:
    case EV_MOUSE_UP:
        if (e->message == 1 || e->message == 2)        /* right button: control-click */
            em_input_button(e->what == EV_MOUSE_DOWN, e->message == 2 ? controlKey : 0);
        break;
    case EV_MODIFIERS:
        em_input_modifiers(mac_mods(e->message));
        break;
    case EV_KEY_DOWN:
    case EV_KEY_UP: {
        uint8_t c = (uint8_t)e->message, usage = (uint8_t)(e->message >> 8);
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

/* Before sleeping, show what has been drawn: this keeps the display up to
 * date in the application's event loop and in every Toolbox tracking
 * loop (menus, window dragging) alike. */
static void wait(uint64_t timeout_us)
{
    struct event e;
    snd_idle();                             /* sound callbacks for the running program */
    gfx_present();
    uint64_t deadline = timer_us() + timeout_us;
    while (event_wait(&e, deadline)) {
        feed(&e);
        deadline = timer_us();              /* got one: drain the rest, then return */
    }
}

static uint64_t now(void) { return timer_us(); }

void eventsrc_init(int screen_w, int screen_h)
{
    em_hooks.wait = wait;
    em_hooks.now_us = now;
    em_hooks.cursor_image = gfx_cursor_set;
    em_hooks.cursor_moved = gfx_cursor_move;
    em_hooks.cursor_visible = gfx_cursor_show;
    Rect b = { 0, 0, (int16_t)screen_h, (int16_t)screen_w };
    em_init(&b, (Point){ (int16_t)(screen_h / 2 + 60), (int16_t)(screen_w / 2) });
    InitCursor();
}
