/* The Controllers control panel: see padpanel.h. Original code; the
 * controller in it is drawn here, and is nobody's in particular. */
#include "ui/padpanel.h"
#include "events.h"
#include "gamepad.h"
#include "heap.h"
#include "kprintf.h"
#include "timer.h"
#include "toolbox/process.h"
#include "ui/uidraw.h"
#include "ui/wm.h"
#include "usb.h"
#include "vfs.h"

#define KEPT "/boot/ninefold/controllers.txt"
enum { K_RIGHT = 0x4f, K_LEFT, K_DOWN, K_UP, K_RET = 0x28, K_ESC, K_TAB = 0x2b, K_SPC, K_COMMA = 0x36, K_DOT, K_SLASH, K_CTRL = 0xe0, K_SHIFT, K_OPT, K_CMD, K_RSHIFT = 0xe5 };
#define K(c) (4 + (c) - 'a')
#define ARROWS K_UP, K_DOWN, K_LEFT, K_RIGHT
#define WASD K('w'), K('s'), K('a'), K('d')
#define POINTER PA_POINTER, 0, 0, 0
#define WHEEL PA_WHEEL_UP, PA_WHEEL_DOWN, 0, 0

/* ---- what programs come with ----
 * Order: A B X Y, L1 R1 L2 R2, Back Start L3 R3, the directions, Guide, the left stick, the right one. */
static const struct { const char *name; uint8_t act[PB_ALL]; } usual[] = {
    { "", { PA_CLICK, K_ESC, K_SPC, K_RET, PA_RIGHT_CLICK, PA_CLICK, 0, 0, K_ESC, K_RET, PA_CLICK, 0, ARROWS, 0, POINTER, WHEEL } },
    { "Corner Pocket", { K_SPC, PA_CLICK, 0, 0, PA_CLICK, PA_CLICK, 0, K_SPC, K_ESC, K_RET, 0, PA_CLICK, WASD, 0, ARROWS, POINTER } },
    { "Doom", { K_RET, K_SPC, K_SPC, K_TAB, K_COMMA, K_CTRL, K_SHIFT, K_CTRL, K_TAB, K_ESC, K_SHIFT, 0, ARROWS, 0, K_UP, K_DOWN, K_COMMA, K_DOT, 0, 0, K_LEFT, K_RIGHT } },
    { "Edwin's Night Out", { K_SPC, K('x'), K('x'), K_SPC, K('x'), K('x'), 0, 0, K_ESC, K('p'), 0, 0, ARROWS, 0, ARROWS, 0, 0, 0, 0 } },
    { "Bedpan Alley", { PA_CLICK, K_ESC, K_SPC, K('r'), K('t'), K('s'), PA_RIGHT_CLICK, 0, K_ESC, K_ESC, PA_CLICK, K('f'), ARROWS, 0, POINTER, ARROWS } },
    { "Must Be This Tall", { PA_CLICK, K_ESC, K_SPC, K('r'), K('t'), K('p'), PA_RIGHT_CLICK, 0, K_ESC, K_ESC, PA_CLICK, K('f'), ARROWS, 0, POINTER, ARROWS } },
    { "Edwin's Night Out 3D", { K_SPC, K('x'), K('x'), K_SPC, K('q'), K('e'), K('q'), K('e'), K_ESC, K('p'), 0, 0, ARROWS, 0, ARROWS, 0, 0, K('q'), K('e') } },
    { "Games Room", { K_RET, K_ESC, K('t'), K('t'), K_COMMA, K_DOT, K_COMMA, K_DOT, K_ESC, K_RET, 0, 0, ARROWS, 0, ARROWS, 0, 0, 0, 0 } },
    { "Green Baize", { K_SPC, PA_CLICK, 0, 0, PA_CLICK, PA_CLICK, 0, K_SPC, K_ESC, K_RET, 0, PA_CLICK, WASD, 0, ARROWS, POINTER } },
    { "It Was Like That", { K_SPC, K('s'), K('x'), K('m'), K('c'), K('z'), K('c'), K('z'), K_ESC, K('p'), 0, 0, ARROWS, 0, ARROWS, 0, 0, 0, 0 } },
    { "New Balls Please", { K_SPC, K_SLASH, K_SPC, K_DOT, K_DOT, K_SLASH, K_SPC, K_SPC, K_ESC, K('p'), 0, 0, ARROWS, 0, ARROWS, 0, 0, 0, 0 } },
    { "Night Fair", { K_SPC, K_SLASH, K('x'), K('c'), K('z'), K_SLASH, K('z'), K_SLASH, K('p'), K_RET, 0, 0, K_SPC, K_SPC, K('z'), K_SLASH, 0, 0, K_SPC, K('x'), K('c'), 0, 0, 0, 0 } },
    { "Nimby", { PA_CLICK, K_ESC, K_SPC, K_RET, PA_RIGHT_CLICK, PA_CLICK, 0, 0, K_ESC, K_SPC, PA_CLICK, 0, ARROWS, 0, POINTER, ARROWS } },
    { "No Fault Found", { K_RET, K_ESC, K_SPC, K('o'), K_SPC, K_SPC, 0, 0, K_ESC, K_ESC, 0, K('f'), ARROWS, 0, ARROWS, POINTER } },
    { "Paper Wings", { K_SPC, K('v'), K('v'), K('m'), 0, 0, 0, 0, K('p'), K_RET, 0, 0, ARROWS, 0, ARROWS, 0, 0, 0, 0 } },
    { "Skirting Board Grand Prix", { K_RET, K_DOWN, K_UP, K_RET, K_RET, K_RET, K_DOWN, K_UP, K_ESC, K('p'), 0, 0, ARROWS, 0, ARROWS, 0, 0, 0, 0 } },
    { "Slime and Punishment", { K_SPC, K_RET, K('q'), K('b'), K('n'), K('r'), K_SPC, K_SPC, K_ESC, K('p'), 0, 0, ARROWS, 0, ARROWS, 0, 0, 0, 0 } },
    { "Square Go", { K('f'), K('h'), K('g'), K('j'), K('h'), K('g'), K('j'), K('g'), K_ESC, K('p'), 0, 0, WASD, 0, WASD, 0, 0, 0, 0 } },
    { "Route One", { K_SPC, K('x'), K('c'), K('c'), K('z'), K('z'), K('z'), K('z'), K_ESC, K('p'), 0, K('f'), ARROWS, 0, ARROWS, 0, 0, 0, 0 } },
    { "The Sunday Run", { K_RET, K('x'), K_SPC, K_SPC, K_SPC, K_SPC, K('x'), K('z'), K_ESC, K('p'), 0, K('f'), ARROWS, 0, ARROWS, 0, 0, 0, 0 } },
    { "VECTOR", { K_SPC, K('c'), K('x'), K('f'), K('q'), K('e'), K('v'), K('v'), K_ESC, K('p'), 0, 0, ARROWS, 0, ARROWS, 0, 0, K('q'), K('e') } },
    { "Waddlers", { PA_CLICK, K_ESC, K('p'), K_RET, PA_RIGHT_CLICK, PA_CLICK, 0, 0, K_ESC, K('p'), PA_CLICK, 0, ARROWS, 0, POINTER, WHEEL } },
};
#define NUSUAL ((int)(sizeof usual / sizeof *usual))
/* The second player's, where two play: the keys of the other hand. */
static const uint8_t skirting2[PB_ALL] = { K('q'), K('s'), K('w'), K('q'), K('q'), K('q'), K('s'), K('w'), K_ESC, K('p'), 0, 0, WASD, 0, WASD, 0, 0, 0, 0 };
static const uint8_t tennis2[PB_ALL] = { K('f'), K('g'), K('f'), K('h'), K('h'), K('g'), K('f'), K('f'), K_ESC, K('p'), 0, 0, WASD, 0, WASD, 0, 0, 0, 0 };
static const uint8_t route2[PB_ALL] = { K('f'), K('g'), K('h'), K('h'), K('r'), K('r'), K('r'), K('r'), K_ESC, K('p'), 0, 0, WASD, 0, WASD, 0, 0, 0, 0 };
static const uint8_t square2[PB_ALL] = { K('m'), K_DOT, K_COMMA, K_SLASH, K_DOT, K_COMMA, K_SLASH, K_COMMA, K_ESC, K('p'), 0, 0, ARROWS, 0, ARROWS, 0, 0, 0, 0 };

/* ---- what the user has changed ---- */
enum { ROW_PAD = 13, ROW_LEFT, ROW_RIGHT, ROWS };
static const uint8_t row_first[ROWS] = { PB_A, PB_B, PB_X, PB_Y, PB_L1, PB_R1, PB_L2, PB_R2, PB_BACK, PB_START, PB_L3, PB_R3, PB_GUIDE, PB_UP, PB_LUP, PB_RUP };
static const char *const row_name[ROWS] = { "A (lower)", "B (right)", "X (left)", "Y (upper)", "Left bumper", "Right bumper", "Left trigger", "Right trigger",
    "Back", "Start", "Left stick press", "Right stick press", "Home", "Direction pad", "Left stick", "Right stick" };
static int row_width(int row) { return row >= ROW_PAD ? 4 : 1; }

#define CHANGES 160
static struct change { char prog[32]; uint8_t row, act[4]; } changes[CHANGES];
static int nchanges, speed = 100;
static struct pad_teach teach[PAD_TAUGHT];
static int nteach;
static bool loaded, saved_ok = true;
static uint32_t edition = 1;                    /* of all this: goes up when it changes */

static bool same(const char *a, const char *b)
{
    for (;; a++, b++) {
        if ((*a | 32) != (*b | 32) || !*a != !*b)
            return false;
        if (!*a)
            return true;
    }
}
static void map_of(const char *prog, struct pad_map *m)
{
    int u = 0;
    for (int i = 1; i < NUSUAL; i++)
        if (same(usual[i].name, prog))
            u = i;
    memcpy(m->act[0], usual[u].act, PB_ALL);
    /* what was changed for every program, where this has nothing of its own; then for this one */
    for (int pass = u ? 1 : 0; pass < 2; pass++)
        for (int i = 0; i < nchanges; i++)
            if (same(changes[i].prog, pass ? prog : ""))
                memcpy(m->act[0] + row_first[changes[i].row], changes[i].act, (size_t)row_width(changes[i].row));
    memcpy(m->act[1], same(prog, "Skirting Board Grand Prix") ? skirting2 : same(prog, "New Balls Please") ? tennis2 : same(prog, "Square Go") ? square2 : same(prog, "Route One") ? route2 : m->act[0], PB_ALL);
}
static void change(const char *prog, int row, const uint8_t act[4])
{
    int i = 0;
    while (i < nchanges && !(changes[i].row == row && same(changes[i].prog, prog)))
        i++;
    if (i == CHANGES)
        return;
    if (i == nchanges)
        nchanges++;
    ksnprintf(changes[i].prog, sizeof changes[i].prog, "%s", prog);
    changes[i].row = (uint8_t)row;
    memcpy(changes[i].act, act, 4);
    edition++;
}

/* ---- the file ---- */
static bool number(const char **p, const char *e, int *v)
{
    const char *s = *p;
    while (s < e && *s == ' ')
        s++;
    if (s >= e || *s < '0' || *s > '9')
        return false;
    for (*v = 0; s < e && *s >= '0' && *s <= '9'; s++)
        *v = MIN(*v * 10 + *s - '0', 65535);
    *p = s;
    return true;
}
static bool word(const char **p, const char *e, const char *w)
{
    const char *s = *p;
    while (*w)
        if (s >= e || *s++ != *w++)
            return false;
    *p = s;
    return true;
}
static void load(void)
{
    void *buf;
    uint32_t n;
    loaded = true;
    if (vfs_read_file(KEPT, &buf, &n, 32768))
        return;
    for (const char *p = buf, *end = p + n; p < end; p++) {
        const char *e = p;
        while (e < end && *e != '\n' && *e != '\r')
            e++;
        int v[4], row;
        if (word(&p, e, "speed")) {
            if (number(&p, e, &row))
                speed = MIN(MAX(row, 20), 300);
        } else if (word(&p, e, "does")) {       /* does ROW A B C D PROGRAM */
            bool ok = number(&p, e, &row) && row < ROWS;
            uint8_t act[4];
            for (int i = 0; i < 4 && ok; i++)
                ok = number(&p, e, &v[i]) && v[i] <= PA_POINTER, act[i] = (uint8_t)v[i];
            char name[32];
            size_t k = 0;
            for (p += p < e; p < e && k + 1 < sizeof name; p++)
                name[k++] = *p;
            name[k] = 0;
            if (ok)
                change(name, row, act);
        } else if (word(&p, e, "buttons") && nteach < PAD_TAUGHT) {      /* buttons VENDOR PRODUCT and seventeen numbers */
            struct pad_teach t = { 0 };
            bool ok = number(&p, e, &v[0]) && number(&p, e, &v[1]);
            t.vendor = (uint16_t)v[0], t.product = (uint16_t)v[1];
            for (int i = 0; i < PB_REAL && ok; i++)
                ok = number(&p, e, &row) && row <= 32, t.button[i] = (uint8_t)row;
            if (ok)
                teach[nteach++] = t;
        }
        p = e;
    }
    kfree(buf);
    gamepad_teach(teach, nteach);
    gamepad_speed(speed);
}
static void save(void)
{
    static char t[16384];
    size_t n = (size_t)ksnprintf(t, sizeof t, "speed %d\n", speed);
    for (int i = 0; i < nchanges && n < sizeof t - 100; i++)
        n += (size_t)ksnprintf(t + n, sizeof t - n, "does %d %d %d %d %d %s\n", changes[i].row, changes[i].act[0], changes[i].act[1], changes[i].act[2], changes[i].act[3], changes[i].prog);
    for (int i = 0; i < nteach && n < sizeof t - 100; i++) {
        n += (size_t)ksnprintf(t + n, sizeof t - n, "buttons %d %d", teach[i].vendor, teach[i].product);
        for (int b = 0; b < PB_REAL; b++)
            n += (size_t)ksnprintf(t + n, sizeof t - n, " %d", teach[i].button[b]);
        n += (size_t)ksnprintf(t + n, sizeof t - n, "\n");
    }
    saved_ok = !vfs_write_file(KEPT, t, (uint32_t)n);
}

/* ---- the program in front ---- */
static char last_app[32];                       /* the last that was, to be offered in the menu */
void padpanel_idle(void)
{
#ifdef GAMEPAD_PRETEND                          /* no USB there to tick it */
    gamepad_tick(timer_us());
#endif
    static uint32_t had;
    static char of[32] = "?";
    if (!loaded)
        load();
    const char *name = proc_front() > 0 ? proc_name(proc_front()) : "";
    if (!name)
        name = "";
    if (had == edition && same(of, name))
        return;
    had = edition;
    ksnprintf(of, sizeof of, "%s", name);
    if (of[0])
        ksnprintf(last_app, sizeof last_app, "%s", of);
    struct pad_map m;
    map_of(of, &m);
    gamepad_use(&m);
}

/* ---- what the window shows ---- */
static struct pad_info pads[PADS];
static char prog[32];                           /* the one whose controls are shown; "": every other */
static int chosen = -1;                         /* the row that waits for a key */
static int step = -1;                           /* Set Up Buttons: the control that is asked for */
static struct pad_teach learning;
static uint32_t already;                        /* buttons that were down when it was asked */
static int popup_row;                           /* -1: the programs */
static char told[96];
static const uint8_t asked[PB_REAL] = { PB_A, PB_B, PB_X, PB_Y, PB_L1, PB_R1, PB_L2, PB_R2, PB_BACK, PB_START, PB_L3, PB_R3, PB_GUIDE, PB_UP, PB_DOWN, PB_LEFT, PB_RIGHT };
static const char *const ask_name[PB_REAL] = { "the lower button (A)", "the right button (B)", "the left button (X)", "the upper button (Y)", "the left bumper", "the right bumper",
    "the left trigger", "the right trigger", "Back or Select", "Start", "the left stick, straight down", "the right stick, straight down", "up", "down", "left", "right", "the Home button" };

enum { PIC_W = 236, PIC_H = 150, ROW_H = 22 };
static rect_t pic(rect_t c) { return R(c.x + 16, c.y + 12, PIC_W, PIC_H); }
static rect_t info(rect_t c) { return R(c.x + 268, c.y + 16, c.w - 284, 0); }
static rect_t speed_bar(rect_t c) { return R(c.x + 268, c.y + 112, c.w - 292, 15); }
static rect_t setup_button(rect_t c) { return R(c.x + 268, c.y + 140, 132, 22); }
static rect_t skip_button(rect_t c) { return R(c.x + 268, c.y + 140, 70, 22); }
static rect_t done_button(rect_t c) { return R(c.x + 346, c.y + 140, 70, 22); }
static rect_t prog_box(rect_t c) { return R(c.x + 84, c.y + 178, 236, 20); }
static rect_t usual_button(rect_t c) { return R(c.x + c.w - 146, c.y + 177, 130, 22); }
static rect_t row_box(rect_t c, int i) { return R(c.x + 126 + i / 8 * 264, c.y + 212 + i % 8 * ROW_H, 138, 19); }

/* The pad most lately touched, or the first; -1: none */
static int shown(void)
{
    static int last;
    for (int i = 0; i < PADS; i++)
        if (pads[i].here && (pads[i].now.buttons || pads[i].raw))
            last = i;
    if (pads[last].here)
        return last;
    for (int i = 0; i < PADS; i++)
        if (pads[i].here)
            return last = i;
    return -1;
}

/* Shapes by their distance, in sixteenths of a pixel, with soft edges */
static uint32_t art[PIC_W * PIC_H];
static int root(uint32_t v)
{
    uint32_t r = 0;
    for (uint32_t b = 1u << 15; b; b >>= 1)
        if ((r | b) * (r | b) <= v)
            r |= b;
    return (int)r;
}
static uint32_t blend(uint32_t a, uint32_t b, int t)        /* t of 16 */
{
    uint32_t rb = ((a & 0xff00ff) * (uint32_t)(16 - t) + (b & 0xff00ff) * (uint32_t)t) >> 4 & 0xff00ff,
             g = ((a & 0xff00) * (uint32_t)(16 - t) + (b & 0xff00) * (uint32_t)t) >> 4 & 0xff00;
    return rb | g;
}
/* A line from one point to another, as thick as a disc of radius r (all in pixels); top and foot: its colours */
static void bar(int x0, int y0, int x1, int y1, int r, uint32_t top, uint32_t foot)
{
    int t0 = MIN(y0, y1) - r, h = MAX(y0, y1) + r - t0;
    int dx = x1 - x0, dy = y1 - y0, len = dx * dx + dy * dy;
    for (int y = MAX(t0 - 1, 0); y < MIN(t0 + h + 2, PIC_H); y++)
        for (int x = MAX(MIN(x0, x1) - r - 1, 0); x < MIN(MAX(x0, x1) + r + 2, PIC_W); x++) {
            int t = len ? ((x - x0) * dx + (y - y0) * dy) * 256 / len : 0;
            t = MIN(MAX(t, 0), 256);
            int ex = (x - x0) * 16 - dx * t / 16, ey = (y - y0) * 16 - dy * t / 16;
            int in = 8 + r * 16 - root((uint32_t)(ex * ex + ey * ey));
            if (in > 0)
                art[y * PIC_W + x] = blend(art[y * PIC_W + x], blend(top, foot, MIN(MAX((y - t0) * 16 / h, 0), 16)), MIN(in, 16));
        }
}
static void disc(int x, int y, int r, uint32_t top, uint32_t foot) { bar(x, y, x, y, r, top, foot); }
static void knob(int x, int y, int r, bool on, uint32_t ink)       /* a button that sits in the body */
{
    disc(x, y + 1, r + 1, 0x24262e, 0x5a5e6c);
    disc(x, y, r, on ? 0xffe9a0 : blend(ink, 0xffffff, 6), on ? 0xffb020 : ink);
}

static void body(int grow, uint32_t top, uint32_t foot)
{
    bar(62, 62, 174, 62, 38 + grow, top, foot);
    bar(48, 72, 34, 116, 24 + grow, top, foot);
    bar(188, 72, 202, 116, 24 + grow, top, foot);
}
static void picture(rect_t at, const struct pad_state *s, bool here, int ask)
{
    static uint32_t still[PIC_W * PIC_H];
    static color_t behind = 0xffffffff;
    if (behind != C_PLAT) {
        behind = C_PLAT;
        for (int i = 0; i < PIC_W * PIC_H; i++)
            art[i] = C_PLAT & 0xffffff;
        body(1, 0x30323a, 0x1c1e24);
        body(0, 0x8a90a0, 0x4c505e);
        body(-2, 0x767c8c, 0x565a68);
        memcpy(still, art, sizeof still);
    }
    memcpy(art, still, sizeof art);
    uint32_t b = s->buttons;
    if (ask >= 0 && ask < PB_REAL && timer_us() / 400000 & 1)
        b |= 1u << ask;                         /* the one that is asked for blinks */
#define ON(k) (b >> (k) & 1)
    static const uint32_t ink[4] = { 0x3f9a4e, 0xc0443c, 0x3c6cc4, 0xd0a028 };
    static const uint8_t fx[4] = { 178, 194, 162, 178 }, fy[4] = { 72, 56, 56, 40 };
    for (int side = 0; side < 2; side++) {      /* shoulders: the bumper, and the trigger filling as it is pulled */
        int x = side ? 168 : 44, pull = side ? s->r2 : s->l2;
        bool l2 = ON(side ? PB_R2 : PB_L2), l1 = ON(side ? PB_R1 : PB_L1);
        bar(x, 6, x + 26, 6, 5, 0x30323a, 0x30323a);
        bar(x, 6, x + 26, 6, 4, 0xa0a4b0, 0x808490);
        if (pull > 8 || l2)
            bar(x, 6, x + (l2 ? 26 : 26 * pull / 255), 6, 4, 0xffe9a0, 0xffb020);
        bar(x - 4, 18, x + 30, 18, 5, 0x30323a, 0x30323a);
        bar(x - 4, 18, x + 30, 18, 4, l1 ? 0xffe9a0 : 0xb4b8c4, l1 ? 0xffb020 : 0x8c909c);
    }
    for (int i = 0; i < 4; i++)
        knob(fx[i], fy[i], 8, ON(PB_A + i), ink[i]);
    for (int i = 0; i < 2; i++) {               /* sticks */
        int x = i ? 146 : 58, y = i ? 88 : 54, px = (i ? s->rx : s->lx) * 7 / 32767, py = (i ? s->ry : s->ly) * 7 / 32767;
        bool in = ON(i ? PB_R3 : PB_L3);
        disc(x, y, 18, 0x1c1e24, 0x6c7080);
        disc(x, y, 16, 0x2c2e36, 0x3c3e48);
        disc(x + px, y + py + 1, 12, 0x14151a, 0x14151a);
        disc(x + px, y + py, 11, in ? 0xffe9a0 : 0x8c909c, in ? 0xffb020 : 0x50545f);
        disc(x + px, y + py, 7, in ? 0xffc850 : 0x5c606c, in ? 0xffd878 : 0x70747f);
    }
    static const int8_t dx[4] = { 0, 0, -1, 1 }, dy[4] = { -1, 1, 0, 0 };
    bar(90, 77, 90, 99, 7, 0x1c1e24, 0x1c1e24), bar(79, 88, 101, 88, 7, 0x1c1e24, 0x1c1e24);
    bar(90, 78, 90, 98, 5, 0xb4b8c4, 0x8c909c), bar(80, 88, 100, 88, 5, 0xa8acb8, 0x989ca8);
    for (int i = 0; i < 4; i++)
        if (ON(PB_UP + i))
            bar(90 + dx[i] * 6, 88 + dy[i] * 6, 90 + dx[i] * 10, 88 + dy[i] * 10, 5, 0xffe9a0, 0xffb020);
    knob(102, 52, 4, ON(PB_BACK), 0xa8acb8);
    knob(134, 52, 4, ON(PB_START), 0xa8acb8);
    knob(118, 38, 8, ON(PB_GUIDE), 0xd8dce4);
    if (!here && ask < 0)
        for (int i = 0; i < PIC_W * PIC_H; i++)
            art[i] = blend(art[i], C_PLAT & 0xffffff, 9);
    ui_blit(at.x, at.y, PIC_W, PIC_H, art, PIC_W);
    static const char letter[4][2] = { "A", "B", "X", "Y" };
    for (int i = 0; i < 4 && here; i++)
        ui_text(at.x + fx[i] - ui_text_width(letter[i]) / 2, at.y + fy[i] - ui_font_height() / 2, letter[i], ON(PB_A + i) ? 0x202020 : 0xffffff);
#undef ON
}

/* What a control does, in words */
static void words(uint8_t a, char *t, size_t n)
{
    static const struct { uint8_t a; const char *s; } known[] = {
        { 0, "Nothing" }, { PA_CLICK, "Click" }, { PA_RIGHT_CLICK, "Right click" }, { PA_WHEEL_UP, "Scroll up" }, { PA_WHEEL_DOWN, "Scroll down" },
        { K_UP, "Up arrow" }, { K_DOWN, "Down arrow" }, { K_LEFT, "Left arrow" }, { K_RIGHT, "Right arrow" }, { K_RET, "Return" }, { K_ESC, "Escape" },
        { K_TAB, "Tab" }, { K_SPC, "Space" }, { 0x2a, "Delete" }, { K_CTRL, "Control" }, { K_SHIFT, "Shift" }, { K_OPT, "Option" }, { K_CMD, "Command" }, { K_RSHIFT, "Right Shift" } };
    for (size_t i = 0; i < sizeof known / sizeof *known; i++)
        if (known[i].a == a) {
            ksnprintf(t, n, "%s", known[i].s);
            return;
        }
    int c = hid_char(a, 0);
    if (c > 32 && c < 127)
        ksnprintf(t, n, "Key %c", c >= 'a' && c <= 'z' ? c - 32 : c);
    else
        ksnprintf(t, n, "Key %d", a);
}
static const struct { const char *name; uint8_t act[4]; } ways[] = {      /* for a stick, or the direction pad */
    { "Pointer", { POINTER } }, { "Arrow keys", { ARROWS } }, { "W A S D keys", { WASD } }, { "Scroll", { WHEEL } }, { "Nothing", { 0 } } };
#define NWAYS 5
static int way_of(const uint8_t *a)
{
    for (int i = 0; i < NWAYS; i++)
        if (a[0] == ways[i].act[0] && a[1] == ways[i].act[1] && a[2] == ways[i].act[2] && a[3] == ways[i].act[3])
            return i;
    return -1;
}

void padpanel_draw(rect_t r)
{
    draw_panel_frame(r, "Controllers");
    rect_t c = window_content(r);
    int n = shown(), many = 0;
    static const struct pad_state none;
    picture(pic(c), n < 0 ? &none : &pads[n].now, n >= 0, step < 0 ? -1 : asked[step]);
    rect_t f = info(c);
    char t[96];
    if (step >= 0) {
        ui_text(f.x, f.y, "Set up the buttons", C_BLACK);
        ui_text(f.x, f.y + 24, "Press and let go:", C_SHADOW);
        ui_text_clipped(f.x, f.y + 44, ask_name[asked[step]], f.w, C_BLACK);
        ui_text(f.x, f.y + 68, "Skip it if there isn't one.", C_SHADOW);
        ui_button(skip_button(c), "Skip", false);
        ui_button(done_button(c), "Done", true);
    } else {
        for (int i = 0; i < PADS; i++)
            if (pads[i].here) {
                ui_lamp(f.x, f.y + 1 + many * 18, i == n && (pads[i].now.buttons || pads[i].raw) ? 0xffb020 : 0x40b050);
                ui_text_clipped(f.x + 18, f.y + many * 18, pads[i].name, f.w - 18, C_BLACK);
                many++;
            }
        if (!many) {
            ui_text(f.x, f.y, "No controller is plugged in.", C_BLACK);
            ui_text(f.x, f.y + 20, "Plug one into a USB socket.", C_SHADOW);
        }
        ui_text(f.x, speed_bar(c).y - 20, "Pointer speed", C_BLACK);
        panel_slider(speed_bar(c), (speed - 20) * 100 / 280, true);
        if (n >= 0 && !pads[n].standard)
            ui_button(setup_button(c), "Set Up Buttons", false);
        else
            ui_button_off(setup_button(c), "Set Up Buttons");
    }
    ui_rule(c.x + 12, c.y + 169, c.w - 24);
    ui_text(c.x + 20, prog_box(c).y + 3, "Used in", C_BLACK);
    ui_popup(prog_box(c), prog[0] ? prog : "Everything else");
    ui_button(usual_button(c), "Usual Settings", false);
    struct pad_map m;
    map_of(prog, &m);
    for (int i = 0; i < ROWS; i++) {
        rect_t b = row_box(c, i);
        const uint8_t *a = m.act[0] + row_first[i];
        ui_text(b.x - 8 - ui_text_width(row_name[i]), b.y + 3, row_name[i], C_BLACK);
        if (i == chosen)
            ksnprintf(t, sizeof t, "Press a key");
        else if (i < ROW_PAD)
            words(a[0], t, sizeof t);
        else
            ksnprintf(t, sizeof t, "%s", way_of(a) < 0 ? "Keys of its own" : ways[way_of(a)].name);
        ui_popup(b, t);
    }
    panel_status(c, told[0] ? told : chosen >= 0 ? "Press the key it should be, on the keyboard." : "Press something on the controller to see it here.", !saved_ok);
}

static void keep(const char *what)
{
    save();
    ksnprintf(told, sizeof told, "%s", saved_ok ? what : "This could not be saved, so it lasts until you restart.");
}

/* ---- Set Up Buttons ---- */
static void ask(int s)
{
    step = s;
    int n = shown();
    already = n < 0 ? 0 : pads[n].raw;
    if (s >= PB_REAL || n < 0) {
        step = -1;
        gamepad_hold(false);
        bool any = false;
        for (int b = 0; b < PB_REAL; b++)
            any |= learning.button[b] != 0;
        if (n >= 0 && any) {
            int k = 0;
            while (k < nteach && (teach[k].vendor != learning.vendor || teach[k].product != learning.product))
                k++;
            if (k == PAD_TAUGHT)                /* the oldest makes room */
                memmove(teach, teach + 1, sizeof teach - sizeof *teach), k--;
            else if (k == nteach)
                nteach++;
            teach[k] = learning;
            gamepad_teach(teach, nteach);
            keep("The buttons are learned, and kept for this kind of controller.");
        }
    }
}
static void learn(void)
{
    int n = shown();
    if (n < 0 || pads[n].vendor != learning.vendor || pads[n].product != learning.product) {
        ask(PB_REAL);
        return;
    }
    already &= pads[n].raw;                     /* let go since */
    uint32_t fresh = pads[n].raw & ~already;
    if (!fresh)
        return;
    int bit = 0;
    while (!(fresh >> bit & 1))
        bit++;
    for (int b = 0; b < PB_REAL; b++)           /* one button can't be two */
        if (learning.button[b] == bit + 1)
            return;
    learning.button[asked[step]] = (uint8_t)(bit + 1);
    ask(step + 1);
}

bool padpanel_changed(void)
{
    static struct pad_info was[PADS];
    static uint32_t blink;
    gamepad_get(pads);
    if (step >= 0)
        learn();
    uint32_t b = step >= 0 ? (uint32_t)(timer_us() / 400000) : 0;
    bool ch = b != blink;
    blink = b;
    for (int i = 0; i < PADS; i++) {
        const struct pad_info *p = &pads[i];
        struct pad_info *w = &was[i];
        /* a stick at rest trembles: only what would show */
        if (p->here != w->here || !same(p->name, w->name) || p->now.buttons != w->now.buttons || p->raw != w->raw || p->now.lx / 4600 != w->now.lx / 4600 || p->now.ly / 4600 != w->now.ly / 4600
            || p->now.rx / 4600 != w->now.rx / 4600 || p->now.ry / 4600 != w->now.ry / 4600 || p->now.l2 / 10 != w->now.l2 / 10 || p->now.r2 / 10 != w->now.r2 / 10)
            ch = true, *w = *p;
    }
    return ch;
}

/* ---- the user ---- */
bool padpanel_click(rect_t r, int x, int y)
{
    rect_t c = window_content(r);
    int n = shown();
    told[0] = 0;
    chosen = -1;
    if (step >= 0) {
        if (rect_contains(skip_button(c), x, y))
            ask(step + 1);
        else if (rect_contains(done_button(c), x, y))
            ask(PB_REAL);
        return true;
    }
    rect_t s = speed_bar(c);
    if (rect_contains(R(s.x - 4, s.y - 4, s.w + 8, s.h + 8), x, y)) {
        speed = 20 + panel_slider_value(s, x) * 280 / 100;
        gamepad_speed(speed);
        keep("Saved.");
    } else if (rect_contains(setup_button(c), x, y) && n >= 0 && !pads[n].standard) {
        memset(&learning, 0, sizeof learning);
        learning.vendor = pads[n].vendor, learning.product = pads[n].product;
        gamepad_hold(true);
        ask(0);
    } else if (rect_contains(usual_button(c), x, y)) {
        int k = 0;
        for (int i = 0; i < nchanges; i++)
            if (!same(changes[i].prog, prog))
                changes[k++] = changes[i];
        nchanges = k;
        edition++;
        keep(prog[0] ? "This program's controls are as they were." : "The controls are as they were.");
    }
    return true;
}
bool padpanel_key(uint8_t ch, uint8_t vk)
{
    if (step >= 0 && ch == 0x1b) {
        memset(learning.button, 0, sizeof learning.button);
        ask(PB_REAL);
        return true;
    }
    if (chosen < 0)
        return false;
    uint8_t act[4] = { hid_usage_of(vk) };
    if (!act[0] || hid_char(act[0], 0) < 0)
        return false;
    change(prog, chosen, act);
    chosen = -1;
    keep("Saved.");
    return true;
}
void padpanel_shut(void)
{
    if (step >= 0)
        memset(learning.button, 0, sizeof learning.button), ask(PB_REAL);
    chosen = -1;
    told[0] = 0;
}

static const uint8_t singles[] = { 0, PA_CLICK, PA_RIGHT_CLICK, PA_WHEEL_UP, PA_WHEEL_DOWN, 0xff, K_SHIFT, K_CTRL, K_OPT, K_CMD, 0xff };
#define NSINGLES ((int)sizeof singles)
static char offered[24][32];
static int noffered;
static void offer(const char *name)
{
    for (int i = 0; i < noffered; i++)
        if (same(offered[i], name))
            return;
    if (noffered < 24)
        ksnprintf(offered[noffered++], sizeof offered[0], "%s", name);
}
int padpanel_popup(rect_t r, int x, int y, const char *items[24], rect_t *box, int *now)
{
    static char text[NSINGLES][24];
    rect_t c = window_content(r);
    if (step >= 0)
        return 0;
    told[0] = 0;
    chosen = -1;
    *now = -1;
    if (rect_contains(*box = prog_box(c), x, y)) {
        popup_row = -1;
        noffered = 0;
        offer("");
        if (last_app[0])
            offer(last_app);
        for (int i = 1; i < NUSUAL; i++)
            offer(usual[i].name);
        for (int i = 0; i < nchanges; i++)
            offer(changes[i].prog);
        for (int i = 0; i < noffered; i++) {
            items[i] = offered[i][0] ? offered[i] : "Everything else";
            if (same(offered[i], prog))
                *now = i;
        }
        return noffered;
    }
    struct pad_map m;
    map_of(prog, &m);
    for (int i = 0; i < ROWS; i++)
        if (rect_contains(*box = row_box(c, i), x, y)) {
            const uint8_t *a = m.act[0] + row_first[i];
            popup_row = i;
            if (i >= ROW_PAD) {
                for (int k = 0; k < NWAYS; k++)
                    items[k] = ways[k].name;
                *now = way_of(a);
                return NWAYS;
            }
            for (int k = 0; k < NSINGLES; k++) {
                words(singles[k], text[k], sizeof text[k]);
                items[k] = singles[k] == 0xff ? NULL : text[k];
                if (singles[k] == a[0])
                    *now = k;
            }
            items[NSINGLES] = "A key of the keyboard...";
            return NSINGLES + 1;
        }
    return 0;
}
void padpanel_chose(int item)
{
    if (popup_row < 0) {
        if (item < noffered)
            ksnprintf(prog, sizeof prog, "%s", offered[item]);
        return;
    }
    uint8_t act[4] = { 0 };
    if (popup_row >= ROW_PAD) {
        memcpy(act, ways[MIN(item, NWAYS - 1)].act, 4);
    } else if (item >= NSINGLES) {
        chosen = popup_row;
        return;
    } else {
        act[0] = singles[item];
    }
    change(prog, popup_row, act);
    keep("Saved.");
}
