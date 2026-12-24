/* The eyes in the menu bar: see eyes.h. Original code. */
#include "ui/eyes.h"
#include "ui/wm.h"
#include "toolbox/theme.h"
#include "gfx/gfx.h"
#include "toolbox/eventmgr.h"
#include "settings.h"
#include "kprintf.h"

enum { EW = 15, EH = 16, SS = 4 };      /* each eye, and how finely its edge is worked out */
static int look_x[2], look_y[2];        /* where the pupils are, in quarter pixels from the middle */
static bool shut;
static int on = -1;

bool eyes_on(void)
{
    if (on < 0)
        on = strcmp(settings_get("desktop.eyes", "on"), "off") != 0;
    return on;
}

void eyes_set_on(bool v)
{
    on = v;
    settings_set("desktop.eyes", v ? "on" : "off");
    settings_save();
}

static int left(void) { return screen.w - 130 - EYES_W + 4; }

static int root(int v)
{
    int r = 0;
    while ((r + 1) * (r + 1) <= v)
        r++;
    return r;
}

static bool aim(void)
{
    Point m = em_mouse();
    bool moved = false;
    for (int i = 0; i < 2; i++) {
        int dx = m.h - (left() + i * (EW + 2) + EW / 2), dy = m.v - (2 + EH / 2);
        while (dx > 1000 || dx < -1000 || dy > 1000 || dy < -1000)
            dx /= 2, dy /= 2;
        int len = root(dx * dx + dy * dy), reach = MIN(len * SS, 100);
        int x = len ? dx * 14 * reach / len / 100 : 0, y = len ? dy * 16 * reach / len / 100 : 0;
        moved |= x != look_x[i] || y != look_y[i];
        look_x[i] = x;
        look_y[i] = y;
    }
    return moved;
}

void eyes_draw(void)
{
    if (!eyes_on())
        return;
    for (int y = 1; y < MENU_H - 2; y++)
        gfx_fill(R(left() - 2, y, EYES_W - 2, 1), theme_bar(y - 1, MENU_H - 3));
    for (int i = 0; i < 2; i++)
        for (int y = 0; y < EH; y++)
            for (int x = 0; x < EW; x++) {
                int white = 0, line = 0;        /* of SS x SS points in this pixel */
                for (int sy = 0; sy < SS; sy++)
                    for (int sx = 0; sx < SS; sx++) {
                        /* in half quarter-pixels from the eye's middle */
                        int px = 2 * (x * SS + sx) + 1 - EW * SS, py = 2 * (y * SS + sy) + 1 - EH * SS;
                        int a = EW * SS, b = EH * SS;
                        int64_t e = (int64_t)px * px * b * b + (int64_t)py * py * a * a, full = (int64_t)a * a * b * b;
                        if (e > full)
                            continue;
                        int ia = a - 9, ib = b - 9;
                        bool rim = (int64_t)px * px * ib * ib + (int64_t)py * py * ia * ia > (int64_t)ia * ia * ib * ib;
                        int ux = px - 2 * look_x[i], uy = py - 2 * look_y[i];
                        bool pupil = ux * ux + uy * uy < 21 * 21;
                        if (shut ? rim || (py > 0 && py < 9) : rim || pupil)
                            line++;
                        else
                            white++;
                    }
                if (!white && !line)
                    continue;
                int bare = SS * SS - white - line;
                uint32_t c = 0;
                for (int s = 0; s < 24; s += 8) {
                    int bg = (int)(theme_bar(1 + y, MENU_H - 3) >> s & 255), lid = shut ? (int)(0xe8c4a0 >> s & 255) : 255;
                    c |= (uint32_t)((bg * bare + lid * white + 0x20 * line) / (SS * SS)) << s;
                }
                gfx_pixel(left() + i * (EW + 2) + x, 2 + y, c);
            }
}

void eyes_idle(void)
{
    static uint32_t blink_at;
    if (!eyes_on())
        return;
    uint32_t t = TickCount();
    if (!blink_at)
        blink_at = t + 300;
    bool was = shut;
    shut = t >= blink_at;
    if (t >= blink_at + 8) {                    /* open again; the next in 4 to 12 seconds */
        shut = false;
        blink_at = t + 240 + t * 7919u % 480;
    }
    if (aim() || shut != was)
        eyes_draw();
}
