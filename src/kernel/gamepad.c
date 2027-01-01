/* Game controllers into keys and the pointer: see gamepad.h. Original code. */
#include "gamepad.h"
#include "events.h"
#include "kprintf.h"
#include "spinlock.h"
#include "usb.h"

enum { STICK_ON = 17000, STICK_OFF = 12000, STICK_DEAD = 5200, REPEAT_DELAY = 500000, REPEAT_RATE = 40000, WHEEL_RATE = 70000 };

static spinlock_t lock;
static struct pad {
    struct pad_info i;
    bool joystick;
    uint32_t down;                              /* PB_ bits, the sticks' too */
    uint8_t did[PB_ALL];                        /* what each did when it went down, to be undone */
    uint8_t strong, weak;                       /* its motors, until: */
    uint64_t still_at;
} pads[PADS];
static struct pad_map map;
static struct pad_teach taught[PAD_TAUGHT];
static int ntaught, speed = 100, last_pad = -1; /* below 0: the keyboard was used last */
static bool held, home;
static uint64_t both[PADS];                      /* Back and Start are down together since then */
static uint32_t news;
static uint8_t count[256];                      /* how many controls hold this down */
static uint8_t mods;
static uint32_t repeat_msg;
static uint8_t repeat_act;
static uint64_t repeat_at, last_tick, wheel_at;
static int32_t restx, resty;                    /* parts of a pixel */

/* ---- one thing done, and undone ---- */
static bool alike(const void *a, const void *b, size_t n)
{
    const uint8_t *p = a, *q = b;
    while (n && *p == *q)
        n--, p++, q++;
    return !n;
}
static uint32_t key_msg(uint8_t u)
{
    int c = hid_char(u, mods);
    return (uint32_t)(c < 0 ? 0 : c) | (uint32_t)u << 8 | (uint32_t)mods << 16;
}
static void act_down(uint8_t a)
{
    if (a == PA_NONE || a >= PA_POINTER || count[a]++)
        return;
    if (a == PA_CLICK || a == PA_RIGHT_CLICK) {
        event_post(EV_MOUSE_DOWN, a == PA_CLICK ? 1 : 2);
    } else if (a == PA_WHEEL_UP || a == PA_WHEEL_DOWN) {
        event_post(EV_WHEEL, a == PA_WHEEL_UP ? 1 : (uint32_t)-1);
        wheel_at = 0;
    } else if (a >= 0xe0 && a <= 0xe7) {
        mods |= (uint8_t)(1 << (a - 0xe0));
        event_post(EV_MODIFIERS, mods);
    } else if (hid_char(a, mods) >= 0) {
        repeat_msg = key_msg(a);
        repeat_act = a;
        repeat_at = 0;
        event_post(EV_KEY_DOWN, repeat_msg);
    }
}
static void act_up(uint8_t a)
{
    if (a == PA_NONE || a >= PA_POINTER || !count[a] || --count[a])
        return;
    if (a == PA_CLICK || a == PA_RIGHT_CLICK) {
        event_post(EV_MOUSE_UP, a == PA_CLICK ? 1 : 2);
    } else if (a >= 0xe0 && a <= 0xe7) {
        mods &= (uint8_t)~(1 << (a - 0xe0));
        event_post(EV_MODIFIERS, mods);
    } else if (a < 0xe0 && hid_char(a, mods) >= 0) {
        event_post(EV_KEY_UP, key_msg(a));
        if (repeat_act == a)
            repeat_act = 0;
    }
}
static const uint8_t *acts(int pad)             /* the second controller there is has the second player's keys */
{
    int before = 0;
    for (int i = 0; i < pad; i++)
        before += pads[i].i.here;
    return map.act[before == 1];
}
static void let_go(struct pad *p)
{
    for (int b = 0; b < PB_ALL; b++)
        if (p->did[b])
            act_up(p->did[b]), p->did[b] = 0;
}

/* ---- what is pressed ---- */
static bool leaning(int v, bool was) { return v > (was ? STICK_OFF : STICK_ON); }
enum { BOTH = 1 << PB_BACK | 1 << PB_START };
static void pressed(int n)
{
    struct pad *p = &pads[n];
    const struct pad_state *s = &p->i.now;
    uint32_t d = s->buttons & ((1u << PB_REAL) - 1), w = p->down;
    int stick[8] = { -s->ly, s->ly, -s->lx, s->lx, -s->ry, s->ry, -s->rx, s->rx };
    for (int k = 0; k < 8; k++)
        d |= (uint32_t)leaning(stick[k], w >> (PB_LUP + k) & 1) << (PB_LUP + k);
    if (d & ~w)
        last_pad = n;
    p->down = d;
    if (held)
        return;
    const uint8_t *a = acts(n);
    home |= d & ~w & 1u << PB_GUIDE && !a[PB_GUIDE];
    if ((d & BOTH) != BOTH)
        both[n] = 0;
    else if (!both[n])
        both[n] = last_tick + 1;
    for (int b = 0; b < PB_ALL; b++) {          /* what is let go first, so that a thumb can roll from one to the next */
        if (w >> b & 1 && !(d >> b & 1) && p->did[b])
            act_up(p->did[b]), p->did[b] = 0;
    }
    for (int b = 0; b < PB_ALL; b++) {
        int first = b < PB_LUP ? b : b < PB_RUP ? PB_LUP : PB_RUP;
        if (!(w >> b & 1) && d >> b & 1 && !(first != b && a[first] == PA_POINTER) && a[b] != PA_POINTER)
            act_down(p->did[b] = a[b]);
    }
}

int gamepad_add(const char *name, uint16_t vendor, uint16_t product, bool standard, bool joystick)
{
    spin_lock(&lock);
    int n = 0;
    while (n < PADS && pads[n].i.here)
        n++;
    if (n < PADS) {
        memset(&pads[n], 0, sizeof pads[n]);
        pads[n].i.here = true;
        pads[n].i.standard = standard;
        pads[n].i.vendor = vendor;
        pads[n].i.product = product;
        pads[n].joystick = joystick;
        ksnprintf(pads[n].i.name, sizeof pads[n].i.name, "%s", name[0] ? name : "Controller");
        news++;
    }
    spin_unlock(&lock);
    return n < PADS ? n : E_NOSPC;
}
void gamepad_remove(int n)
{
    if (n < 0 || n >= PADS)
        return;
    spin_lock(&lock);
    let_go(&pads[n]);
    pads[n].i.here = false;
    if (last_pad == n)
        last_pad = -1;
    news++;
    spin_unlock(&lock);
}
void gamepad_input(int n, const struct pad_state *s)
{
    if (n < 0 || n >= PADS)
        return;
    spin_lock(&lock);
    if (pads[n].i.here) {
        pads[n].i.now = *s;
        pads[n].i.raw = s->buttons;
        pressed(n);
    }
    spin_unlock(&lock);
}

/* ---- HID controllers: which button is which ----
 * HID numbers the buttons and doesn't say where they are. Three habits
 * cover most: that of Sony's (and nearly every cheap one after them), that
 * of Android's (known by its brake and accelerator), and a joystick's. For
 * the rest there is Set Up Buttons in the panel. */
static const uint8_t habit_sony[PB_REAL] = { 2, 3, 1, 4, 5, 6, 7, 8, 9, 10, 11, 12, 0, 0, 0, 0, 13 },
    habit_android[PB_REAL] = { 1, 2, 4, 5, 7, 8, 9, 10, 11, 12, 14, 15, 0, 0, 0, 0, 13 },
    habit_stick[PB_REAL] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 0, 0, 0, 0, 0 };
enum { AX_X, AX_Y, AX_Z, AX_RX, AX_RY, AX_RZ, AX_BRAKE, AX_GAS };
static int16_t axis_of(const struct pad_raw *r, int k) { return r->axes >> k & 1 ? (int16_t)MIN(MAX(r->axis[k], -32767), 32767) : 0; }
static uint8_t pull(const struct pad_raw *r, int k) { return r->axes >> k & 1 ? (uint8_t)((axis_of(r, k) + 32767) >> 8) : 0; }

void gamepad_input_raw(int n, const struct pad_raw *r)
{
    if (n < 0 || n >= PADS)
        return;
    spin_lock(&lock);
    struct pad *p = &pads[n];
    if (p->i.here) {
        bool android = r->axes >> AX_BRAKE & 1 && r->axes >> AX_GAS & 1, zrz = r->axes >> AX_Z & 1 && r->axes >> AX_RZ & 1;
        const uint8_t *which = p->joystick ? habit_stick : android ? habit_android : habit_sony;
        p->i.taught = false;
        for (int i = 0; i < ntaught; i++)
            if (taught[i].vendor == p->i.vendor && taught[i].product == p->i.product)
                which = taught[i].button, p->i.taught = true;
        struct pad_state s = { 0 };
        for (int b = 0; b < PB_REAL; b++)
            if (which[b] >= 1 && which[b] <= 32 && r->buttons >> (which[b] - 1) & 1)
                s.buttons |= 1u << b;
        for (int k = 0; k < 4; k++)             /* PH_UP and so on are in the order of PB_UP */
            s.buttons |= (uint32_t)(r->hat >> k & 1) << (PB_UP + k);
        s.lx = axis_of(r, AX_X);
        s.ly = axis_of(r, AX_Y);
        s.rx = p->joystick ? axis_of(r, AX_RZ) : axis_of(r, zrz ? AX_Z : AX_RX);
        s.ry = p->joystick ? 0 : axis_of(r, zrz ? AX_RZ : AX_RY);
        if (android) {
            s.l2 = pull(r, AX_BRAKE), s.r2 = pull(r, AX_GAS);
        } else if (zrz && r->axes >> AX_RX & 1 && r->axes >> AX_RY & 1) {
            s.l2 = pull(r, AX_RX), s.r2 = pull(r, AX_RY);
        } else {
            s.l2 = s.buttons >> PB_L2 & 1 ? 255 : 0, s.r2 = s.buttons >> PB_R2 & 1 ? 255 : 0;
        }
        if (s.l2 > 100)
            s.buttons |= 1u << PB_L2;
        if (s.r2 > 100)
            s.buttons |= 1u << PB_R2;
        p->i.now = s;
        p->i.raw = r->buttons;
        pressed(n);
    }
    spin_unlock(&lock);
}

/* ---- time going by ---- */
static uint32_t root(uint32_t v)
{
    uint32_t r = 0;
    for (uint32_t b = 1u << 15; b; b >>= 1)
        if ((r | b) * (r | b) <= v)
            r |= b;
    return r;
}
/* A stick's push in thousandths of a pixel over so many microseconds: slow
 * near the middle, for aiming; fast at the rim, for crossing the screen. */
static void lean(int x, int y, uint32_t us, int32_t *mx, int32_t *my)
{
    x /= 2, y /= 2;                             /* the squares fit */
    int far = (int)root((uint32_t)(x * x + y * y)) * 2;
    if (far <= STICK_DEAD)
        return;
    int64_t t = MIN((far - STICK_DEAD) * 1024 / (32767 - STICK_DEAD), 1024);
    int64_t rate = 60 * t / 1024 + 1140 * t * t / 1024 / 1024 * t / 1024;       /* pixels a second: at most 1200 */
    rate = rate * speed / 100;
    *mx += (int32_t)(rate * us / 1000 * x * 2 / far);
    *my += (int32_t)(rate * us / 1000 * y * 2 / far);
}
#ifdef GAMEPAD_PRETEND
#include "../../tests/pretend/gamepad.h"
#endif
void gamepad_tick(uint64_t now)
{
#ifdef GAMEPAD_PRETEND
    pretend(now);
#endif
    spin_lock(&lock);
    uint32_t us = (uint32_t)MIN(now - last_tick, 50000);
    last_tick = now;
    int32_t mx = 0, my = 0;
    for (int i = 0; i < PADS && !held; i++)
        if (pads[i].i.here) {
            const uint8_t *a = acts(i);
            const struct pad_state *s = &pads[i].i.now;
            if (a[PB_LUP] == PA_POINTER)
                lean(s->lx, s->ly, us, &mx, &my);
            if (a[PB_RUP] == PA_POINTER)
                lean(s->rx, s->ry, us, &mx, &my);
        }
    for (int i = 0; i < PADS; i++)
        if (both[i] && both[i] != ~0ull && now > both[i] + 700000)
            both[i] = ~0ull, home = true;
    for (int i = 0; i < PADS; i++)
        if (pads[i].still_at && now >= pads[i].still_at)
            pads[i].strong = pads[i].weak = 0, pads[i].still_at = 0;
    if (repeat_act) {
        if (!repeat_at) {
            repeat_at = now + REPEAT_DELAY;
        } else if (now >= repeat_at) {
            repeat_at = now + REPEAT_RATE;
            event_post(EV_KEY_DOWN, repeat_msg | KEY_REPEAT);
        }
    }
    if (count[PA_WHEEL_UP] || count[PA_WHEEL_DOWN]) {
        if (!wheel_at) {
            wheel_at = now + 4 * WHEEL_RATE;
        } else if (now >= wheel_at) {
            wheel_at = now + WHEEL_RATE;
            event_post(EV_WHEEL, count[PA_WHEEL_UP] ? 1 : (uint32_t)-1);
        }
    }
    int dx = 0, dy = 0;
    if (mx || my) {
        restx += mx, resty += my;
        dx = restx / 1000, dy = resty / 1000;
        restx -= dx * 1000, resty -= dy * 1000;
    } else {
        restx = resty = 0;
    }
    spin_unlock(&lock);
    if (dx || dy) {
        pointer_led(dx, dy);
        if (!event_post_move(dx, dy))
            pointer_unmoved();
    }
}

/* ---- the desktop's side ---- */
bool gamepad_home(void)
{
    spin_lock(&lock);
    bool was = home;
    home = false;
    spin_unlock(&lock);
    return was;
}
void gamepad_use(const struct pad_map *m)
{
    static const struct pad_map none;
    spin_lock(&lock);
    if (!alike(&map, m ? m : &none, sizeof map)) {
        for (int i = 0; i < PADS; i++)          /* what is still down does nothing until it is pressed again */
            let_go(&pads[i]);
        map = m ? *m : none;
    }
    spin_unlock(&lock);
}
void gamepad_hold(bool on)
{
    spin_lock(&lock);
    if (on && !held)
        for (int i = 0; i < PADS; i++)
            let_go(&pads[i]);
    held = on;
    spin_unlock(&lock);
}
void gamepad_speed(int percent)
{
    speed = MIN(MAX(percent, 10), 400);
}
void gamepad_teach(const struct pad_teach *t, int n)
{
    spin_lock(&lock);
    ntaught = MIN(MAX(n, 0), PAD_TAUGHT);
    memcpy(taught, t, (size_t)ntaught * sizeof *t);
    spin_unlock(&lock);
}
void gamepad_get(struct pad_info info[PADS])
{
    spin_lock(&lock);
    for (int i = 0; i < PADS; i++)
        info[i] = pads[i].i;
    spin_unlock(&lock);
}
void gamepad_motors(int n, uint8_t *strong, uint8_t *weak)
{
    *strong = *weak = 0;
    if (n < 0 || n >= PADS)
        return;
    spin_lock(&lock);
    if (pads[n].i.here)
        *strong = pads[n].strong, *weak = pads[n].weak;
    spin_unlock(&lock);
}
void gamepad_typed(void) { last_pad = -1; }
void gamepad_rumble(int strong, int weak, int ms)
{
    spin_lock(&lock);
    int n = last_pad;
    if (n >= 0 && pads[n].i.here && last_tick) {
        struct pad *p = &pads[n];
        p->strong = (uint8_t)MIN(MAX(strong, 0), 255), p->weak = (uint8_t)MIN(MAX(weak, 0), 255);
        p->still_at = last_tick + (uint64_t)MIN(MAX(ms, 0), 2000) * 1000 + 1;
    }
    spin_unlock(&lock);
}
int gamepad_last(void)
{
    int n = last_pad;
    return n < 0 || !pads[n].i.here ? 0 : pads[n].i.vendor == 0x054c ? 2 : 1;
}
bool gamepad_sticks(int16_t stick[4])
{
    stick[0] = stick[1] = stick[2] = stick[3] = 0;
    spin_lock(&lock);
    int n = last_pad;
    bool on = n >= 0 && pads[n].i.here && !held;
    if (on) {
        const uint8_t *a = acts(n);
        const struct pad_state *s = &pads[n].i.now;
        if (a[PB_LUP] && a[PB_LUP] != PA_POINTER) stick[0] = s->lx, stick[1] = s->ly;
        if ((a[PB_RUP] || a[PB_RLEFT]) && a[PB_RUP] != PA_POINTER) stick[2] = s->rx, stick[3] = s->ry;
    }
    spin_unlock(&lock);
    return on;
}
uint32_t gamepad_news(void) { return news; }
