/* Game controllers on a PC: what they report (hidreport.c, xpad.c's
 * decoder), and what becomes of it (gamepad.c). The descriptors are written
 * here in the manner of the common kinds. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "events.h"
#include "gamepad.h"
#include "hidreport.h"
#include "spinlock.h"
#include "usb.h"

static int checks, failures;
#define CHECK(x) (checks++, (x) ? 0 : (failures++, printf("FAIL line %d: %s\n", __LINE__, #x)))

int ksnprintf(char *b, size_t n, const char *f, ...) { __builtin_va_list a; __builtin_va_start(a, f); int r = vsnprintf(b, n, f, a); __builtin_va_end(a); return r; }
void spin_lock(spinlock_t *l) { assert(!l->locked); l->locked = 1; }
void spin_unlock(spinlock_t *l) { assert(l->locked); l->locked = 0; }
int hid_char(uint8_t u, uint8_t mods)
{
    if (u >= 4 && u < 30) return (mods & 0x22 ? 'A' : 'a') + u - 4;
    return u == 0x28 ? 13 : u == 0x29 ? 27 : u == 0x2c ? ' ' : u >= 0x4f && u <= 0x52 ? 0x1c + u - 0x4f : -1;
}
static int down[256], downs, ups, repeats, wheel, button[3], mx, my;
static uint32_t mods;
bool event_post(uint16_t what, uint32_t m)
{
    uint8_t u = (uint8_t)(m >> 8);
    switch (what) {
    case EV_KEY_DOWN:
        if (m & KEY_REPEAT) { repeats++; CHECK(down[u]); break; }
        CHECK(!down[u]); down[u] = 1, downs++; break;
    case EV_KEY_UP: CHECK(down[u]); down[u] = 0, ups++; break;
    case EV_MODIFIERS: mods = m; break;
    case EV_WHEEL: wheel += (int32_t)m; break;
    case EV_MOUSE_DOWN: CHECK(!button[m]); button[m] = 1; break;
    case EV_MOUSE_UP: CHECK(button[m]); button[m] = 0; break;
    default: CHECK(0);
    }
    return true;
}
bool event_post_move(int dx, int dy) { mx += dx, my += dy; return true; }
void pointer_led(int dx, int dy) { (void)dx, (void)dy; }
void pointer_unmoved(void) { }
static int held(void) { int n = button[1] + button[2] + __builtin_popcount(mods); for (int i = 0; i < 256; i++) n += down[i]; return n; }

/* Four axes of a byte, a hat, fourteen buttons, then two triggers: as Sony's; report 1 */
static const uint8_t sony[] = {
    5,1, 9,5, 0xa1,1, 0x85,1, 9,0x30, 9,0x31, 9,0x32, 9,0x35, 0x15,0, 0x26,0xff,0, 0x75,8, 0x95,4, 0x81,2,
    9,0x39, 0x15,0, 0x25,7, 0x35,0, 0x46,0x3b,1, 0x65,0x14, 0x75,4, 0x95,1, 0x81,0x42, 0x65,0,
    5,9, 0x19,1, 0x29,14, 0x15,0, 0x25,1, 0x75,1, 0x95,14, 0x81,2, 6,0,0xff, 9,0x20, 0x75,6, 0x95,1, 0x81,2,
    5,1, 9,0x33, 9,0x34, 0x15,0, 0x26,0xff,0, 0x75,8, 0x95,2, 0x81,2, 0xc0 };
/* The cheap one after a Super Nintendo's: a byte of 25 FF for the top, the direction pad as X and Y */
static const uint8_t cheap[] = { 5,1, 9,4, 0xa1,1, 0xa1,2, 0x75,8, 0x95,2, 0x15,0, 0x25,0xff, 9,0x30, 9,0x31, 0x81,2,
    0x75,1, 0x95,10, 0x15,0, 0x25,1, 5,9, 0x19,1, 0x29,10, 0x81,2, 0xc0, 0xc0 };
/* Sixteen-bit signed sticks, brake and accelerator, a hat from 1 to 8: as made for Android */
static const uint8_t android[] = { 5,1, 9,5, 0xa1,1, 0x16,1,0x80, 0x26,0xff,0x7f, 0x75,16, 0x95,4, 9,0x30, 9,0x31, 9,0x32, 9,0x35, 0x81,2,
    5,2, 9,0xc5, 9,0xc4, 0x15,0, 0x26,0xff,3, 0x75,16, 0x95,2, 0x81,2,
    5,1, 9,0x39, 0x15,1, 0x25,8, 0x75,8, 0x95,1, 0x81,0x42, 5,9, 0x19,1, 0x29,15, 0x15,0, 0x25,1, 0x75,1, 0x95,16, 0x81,2, 0xc0 };
static const uint8_t mouse[] = { 5,1, 9,2, 0xa1,1, 9,1, 0xa1,0, 5,9, 0x19,1, 0x29,3, 0x15,0, 0x25,1, 0x95,3, 0x75,1, 0x81,2, 0x95,1, 0x75,5, 0x81,3,
    5,1, 9,0x30, 9,0x31, 0x15,0x81, 0x25,0x7f, 0x75,8, 0x95,2, 0x81,6, 0xc0, 0xc0 };

static struct pad_info now(int n) { struct pad_info i[PADS]; gamepad_get(i); return i[n]; }
#define BIT(b) (1u << (b))

static void hid(void)
{
    struct hid_layout l;
    struct pad_raw r = { 0 };
    hid_layout_read(&l, sony, sizeof sony);
    CHECK(l.pad && !l.joystick && l.ids && !l.mouse && !l.keys);
    int p = gamepad_add("One of Sony's", 0x54c, 0x9cc, false, l.joystick);
    CHECK(p == 0);
    uint8_t rep[64] = { 1, 128, 128, 128, 128, 8, 0, 0, 0, 0 };
    CHECK(hid_pad_apply(&l, rep, 64, &r) && !r.buttons && !r.hat && r.axis[0] > 0 && r.axis[0] < 300);
    gamepad_input_raw(p, &r);
    CHECK(!now(p).now.buttons && !now(p).now.l2);
    static const struct { int at; uint8_t v; int b; } each[] = { { 5, 0x18, PB_X }, { 5, 0x28, PB_A }, { 5, 0x48, PB_B }, { 5, 0x88, PB_Y },
        { 6, 1, PB_L1 }, { 6, 2, PB_R1 }, { 6, 4, PB_L2 }, { 6, 8, PB_R2 }, { 6, 16, PB_BACK }, { 6, 32, PB_START }, { 6, 64, PB_L3 }, { 6, 128, PB_R3 }, { 7, 1, PB_GUIDE },
        { 5, 0, PB_UP }, { 5, 2, PB_RIGHT }, { 5, 4, PB_DOWN }, { 5, 6, PB_LEFT }, { 8, 200, PB_L2 }, { 9, 200, PB_R2 } };
    for (size_t i = 0; i < sizeof each / sizeof *each; i++) {
        uint8_t was = rep[each[i].at];
        rep[each[i].at] = each[i].v;
        CHECK(hid_pad_apply(&l, rep, 64, &r));
        gamepad_input_raw(p, &r);
        if (now(p).now.buttons != BIT(each[i].b)) printf("sony %zu: %x\n", i, now(p).now.buttons);
        CHECK(now(p).now.buttons == BIT(each[i].b));
        rep[each[i].at] = was;
    }
    rep[1] = 0, rep[2] = 255, rep[3] = 255, rep[4] = 0, rep[5] = 1;
    hid_pad_apply(&l, rep, 64, &r), gamepad_input_raw(p, &r);
    struct pad_state s = now(p).now;
    CHECK(s.lx == -32767 && s.ly == 32767 && s.rx == 32767 && s.ry == -32767 && s.buttons == (BIT(PB_UP) | BIT(PB_RIGHT)));
    rep[0] = 2;
    CHECK(!hid_pad_apply(&l, rep, 64, &r));     /* another report */

    /* taught otherwise */
    struct pad_teach t = { 0x54c, 0x9cc, { 1 } };
    gamepad_teach(&t, 1);
    r.buttons = 1, r.hat = 0;
    gamepad_input_raw(p, &r);
    CHECK(now(p).now.buttons == BIT(PB_A) && now(p).taught);
    gamepad_teach(&t, 0);
    gamepad_remove(p);

    memset(&r, 0, sizeof r);
    hid_layout_read(&l, cheap, sizeof cheap);
    CHECK(l.pad && l.joystick && !l.ids);
    p = gamepad_add("", 1, 2, false, true);
    uint8_t c[4] = { 0, 255, 1, 2 };
    CHECK(hid_pad_apply(&l, c, 4, &r));
    gamepad_input_raw(p, &r);
    s = now(p).now;
    CHECK(s.lx == -32767 && s.ly == 32767 && s.buttons == (BIT(PB_A) | BIT(PB_START)) && !strcmp(now(p).name, "Controller"));
    gamepad_remove(p);

    memset(&r, 0, sizeof r);
    hid_layout_read(&l, android, sizeof android);
    CHECK(l.pad && !l.joystick);
    p = gamepad_add("Droid", 1, 3, false, false);
    uint8_t a[15] = { 0, 0, 1, 0x80, 0xff, 0x7f, 0, 0, 0, 0, 0xff, 3, 4, 1 | 64, 8 };
    CHECK(hid_pad_apply(&l, a, 15, &r));
    gamepad_input_raw(p, &r);
    s = now(p).now;
    CHECK(s.lx == 0 && s.ly == -32767 && s.rx == 32767 && s.ry == 0 && s.l2 == 0 && s.r2 == 255);
    CHECK(s.buttons == (BIT(PB_A) | BIT(PB_L1) | BIT(PB_START) | BIT(PB_R2) | BIT(PB_RIGHT) | BIT(PB_DOWN)));
    a[12] = 0, hid_pad_apply(&l, a, 15, &r);
    CHECK(!r.hat);
    gamepad_remove(p);

    hid_layout_read(&l, mouse, sizeof mouse);   /* a mouse is a mouse still */
    CHECK(l.mouse && !l.pad);
}

static void xbox(void)
{
    struct pad_state s = { 0 };
    uint8_t r[20] = { 0, 20, 0x11, 0x14, 255, 10, 0xff, 0x7f, 0, 0x80, 0, 0, 0xff, 0x7f };
    CHECK(xpad_decode(false, r, 20, &s));
    CHECK(s.buttons == (BIT(PB_UP) | BIT(PB_START) | BIT(PB_A) | BIT(PB_GUIDE) | BIT(PB_L2)) && s.l2 == 255 && s.r2 == 10);
    CHECK(s.lx == 32767 && s.ly == 32767 && s.rx == 0 && s.ry == -32767);
    r[0] = 1;
    CHECK(!xpad_decode(false, r, 20, &s));      /* its lights */
    struct pad_state o = { 0 };
    uint8_t g[6] = { 7, 0x30, 1, 2, 1, 0x5b };
    CHECK(xpad_decode(true, g, 6, &o) && o.buttons == BIT(PB_GUIDE));
    uint8_t n[18] = { 0x20, 0, 1, 14, 0x24, 0x28, 0, 0, 0xff, 3, 0, 0x80, 0xff, 0x7f, 0, 0, 0, 0 };
    CHECK(xpad_decode(true, n, 18, &o));
    CHECK(o.buttons == (BIT(PB_GUIDE) | BIT(PB_START) | BIT(PB_B) | BIT(PB_RIGHT) | BIT(PB_R1) | BIT(PB_R2)) && !o.l2 && o.r2 == 255);
    CHECK(o.lx == -32767 && o.ly == -32767);
    CHECK(!xpad_decode(true, n, 17, &o));
}

static uint64_t t;
static void pass(int ms) { for (int i = 0; i < ms; i++) gamepad_tick(t += 1000); }
static void motors(void)
{
    uint8_t s = 9, w = 9;
    int a = gamepad_add("a", 0x045e, 1, true, false), b = gamepad_add("b", 0x054c, 1, true, false);
    struct pad_state on = { .buttons = BIT(PB_A) }, off = { 0 };
    gamepad_typed(), CHECK(gamepad_last() == 0);
    gamepad_rumble(255, 255, 500), gamepad_motors(a, &s, &w), CHECK(!s && !w);   /* nobody is holding one */
    gamepad_input(a, &on), CHECK(gamepad_last() == 1);
    gamepad_input(a, &off), CHECK(gamepad_last() == 1);
    gamepad_input(b, &off), CHECK(gamepad_last() == 1);                          /* lying there is not using it */
    gamepad_input(b, &on), CHECK(gamepad_last() == 2);
    pass(5), gamepad_rumble(300, -4, 100), gamepad_motors(b, &s, &w), CHECK(s == 255 && w == 0);
    gamepad_motors(a, &s, &w), CHECK(!s && !w);
    pass(90), gamepad_motors(b, &s, &w), CHECK(s == 255);
    pass(20), gamepad_motors(b, &s, &w), CHECK(!s);
    gamepad_rumble(10, 20, 60000), pass(1990), gamepad_motors(b, &s, &w), CHECK(s == 10 && w == 20);
    pass(20), gamepad_motors(b, &s, &w), CHECK(!s && !w);
    {
        int16_t k[4];
        struct pad_map keys = { 0 };
        struct pad_state half = { 0, 9000, -12000, 300, -32767, 0, 0 }, rest = { 0 };
        keys.act[0][PB_LUP] = keys.act[1][PB_LUP] = 0x52, keys.act[0][PB_RUP] = keys.act[1][PB_RUP] = PA_POINTER;
        gamepad_use(&keys), gamepad_input(b, &rest), gamepad_input(b, &half);
        CHECK(gamepad_sticks(k) && k[0] == 9000 && k[1] == -12000 && !k[2] && !k[3]);     /* the one that moves the pointer is not the game's */
        gamepad_typed(), CHECK(!gamepad_sticks(k) && !k[0] && !k[1]);
        gamepad_input(b, &rest), gamepad_use(NULL);
    }
    gamepad_input(b, &off), gamepad_input(b, &on), gamepad_remove(b), CHECK(gamepad_last() == 0);
    gamepad_rumble(1, 1, 1), gamepad_remove(a);
    gamepad_motors(-1, &s, &w), gamepad_motors(99, &s, &w), CHECK(!s && !w);
}
static void keys(void)
{
    struct pad_map m = { 0 }, two = { 0 };
    m.act[0][PB_A] = 0x2c, m.act[0][PB_B] = 0xe1, m.act[0][PB_X] = PA_CLICK, m.act[0][PB_UP] = m.act[0][PB_Y] = 0x52;
    m.act[0][PB_LUP] = PA_POINTER, m.act[0][PB_RUP] = PA_WHEEL_UP, m.act[0][PB_RDOWN] = PA_WHEEL_DOWN, m.act[0][PB_L1] = 4;
    memcpy(m.act[1], m.act[0], PB_ALL), m.act[1][PB_A] = 5;
    gamepad_use(&m);
    int a = gamepad_add("a", 1, 1, true, false), b = gamepad_add("b", 1, 1, true, false);
    struct pad_state s = { 0 }, z = { 0 };
    s.buttons = BIT(PB_A), gamepad_input(a, &s);
    CHECK(down[0x2c] && held() == 1);
    gamepad_input(b, &s);
    CHECK(down[5] && held() == 2);              /* the second player's */
    pass(400), CHECK(!repeats);
    pass(300), CHECK(repeats >= 3 && repeats <= 6);
    gamepad_input(b, &z), gamepad_input(a, &z);
    CHECK(!held());
    s.buttons = BIT(PB_UP) | BIT(PB_Y), gamepad_input(a, &s);
    s.buttons = BIT(PB_UP), gamepad_input(a, &s);
    CHECK(down[0x52]);                          /* two controls hold it; one still does */
    gamepad_input(a, &z), CHECK(!held());
    s.buttons = BIT(PB_B) | BIT(PB_X) | BIT(PB_L1), gamepad_input(a, &s);
    CHECK(mods == 2 && button[1] && down[4]);
    gamepad_use(&two);                          /* another program comes to the front: all let go, and it stays so */
    CHECK(!held());
    gamepad_input(a, &s), CHECK(!held());
    gamepad_use(&m);
    gamepad_input(a, &s), CHECK(!held());       /* until it is pressed again */
    gamepad_input(a, &z), gamepad_input(a, &s), CHECK(held() == 3);
    gamepad_hold(true), CHECK(!held());
    gamepad_hold(false), gamepad_input(a, &z);

    s = z, s.lx = 32767, gamepad_input(a, &s);
    mx = my = 0, pass(1000);
    CHECK(mx > 1150 && mx <= 1210 && !my);      /* the rim: 1200 a second */
    s.lx = 9000, gamepad_input(a, &s), mx = 0, pass(1000);
    CHECK(mx > 5 && mx < 40);                   /* a little: slow, but it does move */
    s.lx = 4000, gamepad_input(a, &s), mx = 0, pass(1000);
    CHECK(!mx);
    s.lx = -23170, s.ly = -23170, gamepad_input(a, &s), mx = my = 0, pass(1000);
    CHECK(mx < -800 && mx > -870 && mx == my);  /* slantwise no faster */
    gamepad_speed(50), mx = 0, pass(1000), CHECK(mx < -400 && mx > -440), gamepad_speed(100);
    s = z, s.ry = -32767, gamepad_input(a, &s), wheel = 0, pass(1000);
    CHECK(wheel > 8 && wheel < 14);
    s.ry = -15000, gamepad_input(a, &s), wheel = 0, pass(300), CHECK(wheel > 0);         /* let go a little: still on */
    s.ry = -11000, gamepad_input(a, &s), wheel = 0, pass(300), CHECK(!wheel);
    s = z, s.buttons = BIT(PB_A) | BIT(PB_X), gamepad_input(a, &s), CHECK(held() == 2);
    gamepad_remove(a), CHECK(!held());          /* pulled out */
    gamepad_input(b, &s), CHECK(down[0x2c]);    /* and the other is the first now */
    gamepad_remove(b), CHECK(!held());
    for (int i = 0; i < PADS; i++) CHECK(gamepad_add("x", 0, 0, true, false) == i);
    CHECK(gamepad_add("x", 0, 0, true, false) < 0);
    for (int i = 0; i < PADS; i++) gamepad_remove(i);
}

static void fuzz(int rounds)
{
    static const struct { const uint8_t *d; size_t n; } of[] = { { sony, sizeof sony }, { cheap, sizeof cheap }, { android, sizeof android } };
    for (int i = 0; i < rounds; i++) {
        uint8_t d[200], r[64];
        int k = rand() % 3;
        size_t n = of[k].n;
        memcpy(d, of[k].d, n);
        for (int j = rand() % 6; j--;)
            d[(size_t)rand() % n] = (uint8_t)rand();
        n = rand() % 4 ? n : (size_t)rand() % (n + 1);
        uint8_t *own = malloc(n + !n);          /* so that a byte too far is seen */
        memcpy(own, d, n);
        struct hid_layout l;
        hid_layout_read(&l, own, (int)n);
        free(own);
        struct pad_raw raw = { 0 };
        int p = gamepad_add("fuzz", 0, 0, false, l.joystick);
        struct pad_map m;
        for (size_t j = 0; j < sizeof m; j++)
            ((uint8_t *)&m)[j] = (uint8_t)rand();
        gamepad_use(&m);
        for (int j = 0; j < 8; j++) {
            int len = rand() % 65;
            uint8_t *q = malloc((size_t)len + 1);
            for (int b = 0; b < len; b++)
                q[b] = (uint8_t)(rand() % 3 ? rand() : 1);
            if (hid_pad_apply(&l, q, len, &raw))
                gamepad_input_raw(p, &raw);
            struct pad_state s = { 0 };
            xpad_decode(rand() & 1, q, len, &s);
            free(q);
            (void)r;
            gamepad_tick(t += (uint64_t)(rand() % 100000));
        }
        gamepad_remove(p);
        if (held()) { printf("round %d: %d still held\n", i, held()); failures++; break; }
    }
    checks++;
}

int main(int argc, char **argv)
{
    srand(argc > 1 ? (unsigned)atoi(argv[1]) : 1);
    hid();
    xbox();
    motors();
    keys();
    fuzz(60000);
    printf("test_gamepad: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
