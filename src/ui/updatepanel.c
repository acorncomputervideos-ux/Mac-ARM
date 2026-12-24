/*
 * Software Update (0.997): looks for an update file on the disks, says
 * what is new in it, and prepares it (kernel/update.c). What is installed
 * is installed as the computer restarts. Original drawing and code.
 */
#include "ui/wm.h"
#include "ui/uidraw.h"
#include "ui/bootscreen.h"
#include "toolbox/theme.h"
#include "kprintf.h"
#include "update.h"
#include "version.h"

static struct update_status st;

static rect_t well(rect_t c) { return R(c.x + 20, c.y + 126, c.w - 40, 116); }
static rect_t main_button(rect_t c) { return R(c.x + c.w - 124, c.y + c.h - 56, 104, 22); }
static rect_t look_button(rect_t c) { return R(c.x + c.w - 240, c.y + c.h - 56, 104, 22); }
static rect_t back_button(rect_t c) { return R(c.x + 20, c.y + c.h - 56, 150, 22); }

static bool busy(void) { return st.state == UPDATE_LOOKING || st.state == UPDATE_PREPARING; }
static bool older(void) { return update_compare(st.version, NINEFOLD_VERSION) < 0; }
static bool can_install(void) { return st.state == UPDATE_READY || (st.state == UPDATE_FOUND && !older()); }

bool updatepanel_changed(void)
{
    static uint32_t was;
    update_get_status(&st);
    uint32_t sum = (uint32_t)st.state * 1000003u + (st.total ? st.done * 400u / st.total : 0) + (uint32_t)st.error[0] * 7919u + (uint32_t)st.previous[0] * 104729u;
    bool r = sum != was;
    was = sum;
    return r;
}

void updatepanel_opening(void)
{
    update_get_status(&st);
    if (st.state != UPDATE_READY)
        update_look();
    updatepanel_changed();
}

/* Lines to fit, those of `s` begun with a dot if `dots`. */
static int lines(int x, int y, int w, int most, const char *s, color_t col, bool dots)
{
    char line[120];
    int lh = ui_font_height() + 2, in = dots ? 12 : 0;
    bool first = true;
    for (int k = 0; *s && k < most; k++) {
        int n = 0, cut = 0;
        for (;;) {
            if (!s[n] || s[n] == '\n') {
                cut = n;
                break;
            }
            line[n] = s[n];
            line[n + 1] = 0;
            if (n == (int)sizeof line - 2 || ui_text_width(line) > w - in)
                break;
            if (s[n++] == ' ')
                cut = n;
        }
        cut = cut || !n || s[0] == '\n' ? cut : n;
        memcpy(line, s, (size_t)cut);
        line[cut] = 0;
        if (first && dots && cut)
            ui_fill(R(x + 1, y + lh / 2 - 2, 4, 4), col);
        ui_text(x + in, y, line, col);
        y += lh;
        s += cut;
        first = *s == '\n';
        s += first;
    }
    return y;
}

void updatepanel_draw(rect_t r)
{
    char head[80], sub[260], name[40];
    int lw, lh, fh = ui_font_height();
    draw_panel_frame(r, "Software Update");
    rect_t c = window_content(r);
    bootscreen_about_logo_size(&lw, &lh);
    bootscreen_about_logo(c.x + 14, c.y + 10, C_PLAT);

    ksnprintf(sub, sizeof sub, "This computer has Ninefold %s.", NINEFOLD_VERSION);
    switch (st.state) {
    case UPDATE_FOUND:
    case UPDATE_PREPARING:
    case UPDATE_READY: {
        int k = update_compare(st.version, NINEFOLD_VERSION);
        if (st.state == UPDATE_READY)
            ksnprintf(head, sizeof head, "Restart to finish");
        else if (st.state == UPDATE_PREPARING)
            ksnprintf(head, sizeof head, "Preparing Ninefold %s", st.version);
        else
            ksnprintf(head, sizeof head, k > 0 ? "Ninefold %s is here" : k ? "Only an older update was found" : "Ninefold is up to date", st.version);
        if (st.state == UPDATE_READY)
            ksnprintf(sub, sizeof sub, "Ninefold %s will be installed as the computer restarts: %u %s. It takes a few seconds.", st.version,
                      st.changed, st.changed == 1 ? "file" : "files");
        else
            ksnprintf(sub, sizeof sub, "This computer has %s. The update to %s is in %s.", NINEFOLD_VERSION, st.version, st.where);
        break;
    }
    case UPDATE_NONE: ksnprintf(head, sizeof head, "No update was found"); break;
    default:          ksnprintf(head, sizeof head, "Looking for an update..."); break;
    }
    int x = c.x + lw + 30;
    ui_text_font(x, c.y + 24, head, C_BLACK, 0, 1);
    lines(x, c.y + 24 + fh + 8, c.x + c.w - 16 - x, 4, sub, C_BLACK, false);

    rect_t w = well(c);
    ui_well(w, true, false);
    if (st.state == UPDATE_NONE) {
        lines(w.x + 10, w.y + 8, w.w - 20, 6, "Put the file \"Ninefold-...-Update.zip\" on a USB disk and plug it in, or send it here "
              "from another computer or a phone with Sharing. Then click Look Again.\n\n"
              "It need not be unpacked. The disks' top level, Documents, Downloads and Desktop Folder are looked in.", C_BLACK, false);
    } else if (st.state != UPDATE_LOOKING && st.state != UPDATE_IDLE) {
        ksnprintf(sub, sizeof sub, "New in %s", st.version);
        ui_text_font(w.x + 10, w.y + 8, sub, C_BLACK, 0, 1);
        lines(w.x + 10, w.y + 12 + fh, w.w - 20, (w.h - 16 - fh) / (fh + 2), st.notes, C_BLACK, true);
    }

    if (st.state == UPDATE_PREPARING) {
        rect_t b = R(c.x + 20, w.y + w.h + 14, c.w - 40, 12);
        uint32_t t = st.total ? st.total : 1, d = MIN(st.done, t);
        int fill = (int)((uint64_t)d * (uint32_t)(b.w - 2) / t);
        if (!ui_gel_meter(b, fill, GEL)) {
            ui_fill(b, C_WHITE);
            ui_frame(b, C_BLACK);
            ui_fill(R(b.x + 1, b.y + 1, fill, b.h - 2), C_HILITE);
        }
    } else {
        lines(c.x + 20, w.y + w.h + 6, c.w - 40, 2, st.error, C_ERROR, false);
    }

    if (st.previous[0]) {
        ksnprintf(name, sizeof name, "%s %s...", update_compare(st.previous, NINEFOLD_VERSION) > 0 ? "Return to" : "Go Back to", st.previous);
        if (busy())
            ui_button_off(back_button(c), name);
        else
            ui_button(back_button(c), name, false);
    }
    if (busy() || st.state == UPDATE_READY)
        ui_button_off(look_button(c), "Look Again");
    else
        ui_button(look_button(c), "Look Again", !can_install());
    const char *what = st.state == UPDATE_READY ? "Restart..." : st.state == UPDATE_FOUND && !update_compare(st.version, NINEFOLD_VERSION) ? "Install Again" : "Install";
    if (can_install())
        ui_button(main_button(c), what, true);
    else
        ui_button_off(main_button(c), what);

    ui_fill(R(c.x, c.y + c.h - 20, c.w, 20), C_PLAT_LT);
    ui_hline(c.x, c.y + c.h - 20, c.w, C_PLAT_DK);
    ui_text_clipped(c.x + 8, c.y + c.h - 16, st.state == UPDATE_PREPARING ? "Checking and unpacking. Nothing in use is touched." :
                    "Your documents and settings are left alone, and the version before is kept.", c.w - 16, C_SHADOW);
}

static enum update_act install(void)
{
    if (st.state == UPDATE_READY)
        return UPDATE_ACT_RESTART;
    if (!can_install())
        return UPDATE_ACT_NONE;
    update_prepare();
    updatepanel_changed();
    return UPDATE_ACT_DRAW;
}

enum update_act updatepanel_click(rect_t r, int x, int y)
{
    rect_t c = window_content(r);
    if (rect_contains(main_button(c), x, y))
        return install();
    if (rect_contains(look_button(c), x, y) && !busy() && st.state != UPDATE_READY) {
        update_look();
        updatepanel_changed();
        return UPDATE_ACT_DRAW;
    }
    if (rect_contains(back_button(c), x, y) && st.previous[0] && !busy())
        return UPDATE_ACT_SWITCH;
    return UPDATE_ACT_NONE;
}

enum update_act updatepanel_key(int ch) { return ch == '\r' || ch == 3 ? install() : UPDATE_ACT_NONE; }
