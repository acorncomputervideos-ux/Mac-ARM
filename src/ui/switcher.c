/*
 * The switcher (2.3): hold Command (or Alt) and press Tab, and everything
 * that is open is there in a row, the last one used first; let go, and it
 * is in front. A quick tap of both goes back to the one before without
 * showing anything. Over full-screen games too. Original drawing and
 * code; docs/DESKTOP.md.
 */
#include "ui/wm.h"
#include "ui/bigicon.h"
#include "ui/brand48.h"
#include "gfx/gfx.h"
#include "heap.h"
#include "kprintf.h"
#include "timer.h"
#include "toolbox/fonts.h"
#include "toolbox/icons.h"
#include "toolbox/indigomenu.h"
#include "toolbox/process.h"
#include "toolbox/sound.h"
#include "toolbox/dialogs.h"
#include "toolbox/tabkeys.h"
#include "toolbox/theme.h"
#include "toolbox/toolbox.h"

enum { CELL = 92, EDGE = 18, NAME_H = 34, LATER = 130000, SS = 4 };
static int who[MAX_PROCESSES], n, at;
static bool on, shown;
static uint64_t since;
static uint32_t *px;
static int wide, high;

static void list(void)                  /* the last used first */
{
    n = 0;
    for (int p = 0; p < MAX_PROCESSES; p++)
        if (proc_name(p)) {
            int i = n++;
            while (i > 0 && proc_used(who[i - 1]) < proc_used(p))
                who[i] = who[i - 1], i--;
            who[i] = p;
        }
}

static uint32_t over(uint32_t d, uint32_t c, int a)     /* c, a of 255 solid, on d (0xAARRGGBB) */
{
    int da = (int)(d >> 24), oa = a + da * (255 - a) / 255;
    return oa ? (uint32_t)oa << 24 | (theme_mix(d & 0xffffff, c, a * 256 / oa) & 0xffffff) : 0;
}

static void slab(int x0, int y0, int w, int h, int r, uint32_t top, uint32_t foot, int a)       /* round corners, smooth */
{
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int in = theme_cover(x, y, w, h, r);
            if (in)
                px[(y0 + y) * wide + x0 + x] = over(px[(y0 + y) * wide + x0 + x], theme_mix(top, foot, y * 256 / h), a * MIN(in, 255) / 255);
        }
}

static void words(int mid, int y, const char *s, uint32_t c)
{
    struct fm_font f;
    struct fm_target t = { px, wide, 8, 0, wide - 8, high, FM_BLEND };
    if (fm_get(kFontSans, 14, bold, &f))
        fm_draw(&f, &t, MAX(mid - fm_text_width(&f, s, -1) / 2, 12), y, s, -1, 0xff000000u | c);
}

static void face(int p, int x0, int y0)
{
    const struct icon32 *ic = proc_icon(p);
    bool faint = proc_hidden(p);
    int side = ic ? icon_side() : 48;
    const uint32_t *f = ic ? icon_face(ic, false) : brand_icon48;
    for (int y = 0; y < side; y++)
        for (int x = 0; x < side; x++) {
            uint32_t c = f[y * side + x];
            int a = ic ? 255 - (int)(c >> 24) : (int)(c >> 24);
            uint32_t *d = &px[(y0 + (CELL - side) / 2 + y) * wide + x0 + (CELL - side) / 2 + x];
            if (a)
                *d = over(*d, c & 0xffffff, faint ? a / 2 : a);
        }
}

static void gone(void)
{
    gfx_switch_set(NULL, R(0, 0, 0, 0));
    kfree(px);
    px = NULL;
    shown = false;
}

static void show(void)
{
    int across = MAX(1, MIN(n, (screen.w - 80) / CELL)), down = (n + across - 1) / across;
    gone();
    wide = MAX(across * CELL, 2 * CELL) + 2 * EDGE, high = down * CELL + 2 * EDGE + NAME_H - 8;
    if (!(px = kzalloc((size_t)(wide * high) * 4)))
        return;
    slab(0, 0, wide, high, 22, 0x8d84c8, 0x4a4380, 235);
    slab(1, 1, wide - 2, high - 2, 21, 0x3a3268, 0x1b1633, 245);
    for (int i = 0; i < n; i++) {
        int in_row = i / across == down - 1 ? n - (down - 1) * across : across;
        int x = (wide - in_row * CELL) / 2 + i % across * CELL, y = EDGE + i / across * CELL;
        if (i == at) {
            slab(x + 3, y + 3, CELL - 6, CELL - 6, 15, 0xffffff, 0xd9d4ff, 255);
            slab(x + 5, y + 5, CELL - 10, CELL - 10, 13, 0x6d62c4, 0x4b3fa4, 255);
        }
        face(who[i], x, y);
    }
    const char *name = proc_name(who[at]);
    char t[110];
    bool stuck = proc_hung(who[at]);
    ksnprintf(t, sizeof t, stuck ? "%s is not answering" : "%s", name ? name : "");
    words(wide / 2, high - 20, t, stuck ? 0xffb0a8 : 0xffffff);
    gfx_switch_set(px, R((screen.w - wide) / 2, (screen.h - high) / 2, wide, high));
    shown = true;
}

static void go(int p)
{
    int from = proc_front();
    if (p == from || !proc_name(p))
        return;
    bool all = proc_full_screen(from);
    proc_bring_front(p);
    if (all)                            /* a game that has the whole screen would still be all there is to see */
        proc_hide(from);
}

bool switcher_on(void) { return on; }

void switcher_idle(void)
{
    if (!on && !tab_fresh())
        return;
    bool held = tab_held();
    struct tab_news k = tab_take();
    if (!on) {
        list();
        at = 0;
        since = timer_us();
        on = true;
    }
    for (int i = 0; i < n; i++)
        if (!proc_name(who[i])) {       /* it ended meanwhile */
            memmove(&who[i], &who[i + 1], (size_t)(--n - i) * sizeof who[0]);
            at -= at > i || (at == i && at == n);
            i--;
            shown = false;
        }
    at = ((at + k.steps) % n + n) % n;
    if (k.quit && who[at] > 0) {
        snd_ui(SND_UI_CLOSE);
        if (proc_hung(who[at])) {       /* asking is no use */
            char t[8];
            ksnprintf(t, sizeof t, AMI_PANEL "%d", kPanelForceQuit);
            proc_request_open(t);
            k.act = TAB_CANCEL;
            tab_forget();
        } else if (!proc_ask_quit(who[at])) {
            SysBeep(1);
        }
    }
    if (k.act || !held) {
        gone();
        on = false;
        if (k.act != TAB_CANCEL)
            go(who[at]);
        return;
    }
    if (timer_us() - since > LATER && (!shown || k.steps))
        show();
}
