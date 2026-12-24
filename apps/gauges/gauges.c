/*
 * Gauges - what the computer is doing (0.81; original code;
 * docs/NATIVE.md): live graphs of the processor's cores, memory, network
 * and temperature, and what is running.
 */
#include "apps/common/app.h"

enum { M_FILE = 129, M_EDIT = 130, M_TASK = 131 };
enum { W0 = 640, H0 = 560, NHIST = 120, LIST_Y = 282, ROW_H = 19 };
#define W (app->w)                      /* as the window is now (1.6) */
#define H (app->h)
#define PANELW ((W - 32) / 2)
#define ROWS ((H - 351) / ROW_H)
enum { B_FRONT = 1, B_QUIT, B_ALL, B_FORCE };

static NFSystemStats now;
static int16_t load[4][NHIST];
static int32_t down[NHIST], up[NHIST], mem[NHIST], heat[NHIST];
static uint32_t last_rx, last_tx;
static int nhist;
static struct row { NFTaskStats t; uint32_t before; int share; } row[64];    /* share: tenths of a percent of one core */
static int nrow, top;
static char chosen[32];
static bool all;                        /* the system's threads too */
static const uint32_t core_colour[4] = { 0x58e08a, 0x4ac0f8, 0xffc24a, 0xf87ab0 };

static void push(int32_t *h, int32_t v)
{
    memmove(h, h + 1, (NHIST - 1) * sizeof *h);
    h[NHIST - 1] = v;
}

static void measure(void)
{
    static NFTaskStats t[64];
    static struct row old[64];
    static uint32_t at;
    uint32_t ticks = TickCount(), passed = MAX((ticks - at) * 1000 / 60, 1u);
    NFGetSystemStats(&now);
    for (int i = 0; i < 4; i++) {
        memmove(load[i], load[i] + 1, (NHIST - 1) * sizeof load[i][0]);
        load[i][NHIST - 1] = now.load[i];
    }
    push(mem, (int32_t)(now.zoneKB - now.zoneFreeKB));
    push(heat, now.celsius);
    push(down, at ? (int32_t)((now.received - last_rx) * 1000ull / passed) : 0);
    push(up, at ? (int32_t)((now.sent - last_tx) * 1000ull / passed) : 0);
    last_rx = now.received;
    last_tx = now.sent;
    nhist = MIN(nhist + 1, (int)NHIST);
    int n = NFGetTasks(t, 64), nold = nrow, k = 0;
    memcpy(old, row, sizeof old);
    for (int i = 0; i < n; i++) {
        if (!all && !t[i].application)
            continue;
        struct row r = { t[i], t[i].milliseconds, 0 };
        for (int j = 0; j < nold; j++)
            if (old[j].t.process == t[i].process && old[j].t.application == t[i].application && !strcmp(old[j].t.name, t[i].name) && at)
                r.share = (int)((t[i].milliseconds - old[j].before) * 1000ull / passed);
        int p = k++;
        while (p && row[p - 1].share < r.share) {       /* the busiest first */
            row[p] = row[p - 1];
            p--;
        }
        row[p] = r;
    }
    nrow = k;
    top = MIN(top, MAX(0, nrow - ROWS));
    at = ticks;
    app_dirty = true;
}

static void panel(int x, int y, int w, int h, const char *title, const char *value, uint32_t c)
{
    cv_box(x, y, w, h, 8, 0x70707c, 0xf4f4f8);
    cv_box(x + 1, y + 1, w - 2, h - 2, 7, 0x1a2028, 0x0c1016);
    cv_font(kFontSans, 12, bold);
    cv_text(x + 12, y + 20, title, 0xe8ecf4);
    cv_text(x + w - 12 - cv_width(value), y + 20, value, c);
    for (int i = 0; i <= 4; i++)
        cv_rect(x + 10, y + 32 + i * (h - 44) / 4, w - 20, 1, 0x26303c);
}

/* A line of the last two minutes; `most` is the top of the graph. */
static void graph(const int32_t *h, int x, int y, int w, int ht, int32_t most, uint32_t c, bool solid)
{
    int from = NHIST - nhist;
    if (nhist < 2 || most < 1)
        return;
#define GX(i) ((x * 16) + (int)((int64_t)(i) * w * 16 / (NHIST - 1)))
#define GY(i) ((y + ht) * 16 - (int)((int64_t)MIN(h[i], most) * ht * 16 / most))
    if (solid) {
        cv_begin();
        cv_pt(GX(from), (y + ht) * 16);
        for (int i = from; i < NHIST; i++)
            cv_pt(GX(i), GY(i));
        cv_pt(GX(NHIST - 1), (y + ht) * 16);
        cv_close();
        cv_fill_at(c, c, 70, 0, 0);
    }
    cv_begin();                         /* a ribbon a pixel and a half thick */
    for (int i = from; i < NHIST; i++)
        cv_pt(GX(i), GY(i) - 12);
    for (int i = NHIST - 1; i >= from; i--)
        cv_pt(GX(i), GY(i) + 12);
    cv_close();
    cv_fill(c, c);
#undef GX
#undef GY
}

static void rate_text(char *s, size_t n, int32_t v)
{
    if (v < 1024)
        ksnprintf(s, n, "%d B/s", (int)v);
    else if (v < 1024 * 1024)
        ksnprintf(s, n, "%d KB/s", (int)(v >> 10));
    else
        ksnprintf(s, n, "%d.%d MB/s", (int)(v >> 20), (int)((v >> 10) % 1024 * 10 / 1024));
}

static void draw(void)
{
    char s[96], a[24], b[24];
    static int32_t h[NHIST];
    cv_rect(0, 0, W, H, 0xdddde2);
    int sum = 0;
    for (int i = 0; i < now.cores && i < 4; i++)
        sum += now.load[i];
    ksnprintf(s, sizeof s, "%d%%", now.cores ? sum / now.cores : 0);
    panel(12, 12, PANELW, 124, "Processor", s, 0xffffff);
    for (int c = 0; c < 4; c++) {
        for (int i = 0; i < NHIST; i++)
            h[i] = load[c][i];
        if (c < now.cores) {
            graph(h, 22, 44, PANELW - 20, 80, 100, core_colour[c], false);
            cv_disc(98 + c * 42, 27, 4, core_colour[c], core_colour[c]);
            cv_font(kFontSans, 10, 0);
            ksnprintf(s, sizeof s, "%d%%", now.load[c]);        /* each core's own, in its colour */
            cv_text(105 + c * 42, 31, s, 0xa8b0bc);
        }
    }
    ksnprintf(s, sizeof s, "%d of %d MB", (int)((now.zoneKB - now.zoneFreeKB) >> 10), (int)(now.zoneKB >> 10));
    panel(20 + PANELW, 12, PANELW, 124, "Memory for programs", s, 0xc0a0ff);
    graph(mem, 30 + PANELW, 44, PANELW - 20, 80, (int32_t)now.zoneKB, 0xb08cff, true);
    int32_t most = 10240;
    for (int i = 0; i < NHIST; i++)
        most = MAX(most, MAX(down[i], up[i]));
    rate_text(a, sizeof a, down[NHIST - 1]);
    rate_text(b, sizeof b, up[NHIST - 1]);
    ksnprintf(s, sizeof s, "in %s, out %s", a, b);
    panel(12, 144, PANELW, 124, "Network", s, 0x7ad8f0);
    graph(down, 22, 176, PANELW - 20, 80, most, 0x4ac0f8, true);
    graph(up, 22, 176, PANELW - 20, 80, most, 0xffa04a, false);
    if (now.celsius)
        ksnprintf(s, sizeof s, "%d.%d\xa1" "C at %d MHz", now.celsius / 10, now.celsius % 10, (int)now.clockMHz);
    else
        ksnprintf(s, sizeof s, "not known here");
    panel(20 + PANELW, 144, PANELW, 124, "Temperature", s, now.celsius >= 800 ? 0xff6a5a : 0xffb060);
    graph(heat, 30 + PANELW, 176, PANELW - 20, 80, 900, 0xff8a4a, true);        /* up to 90 degrees; the Pi slows down at 80 */
    /* what is running */
    cv_rect(12, LIST_Y, W - 24, ROW_H * (ROWS + 1) + 2, 0x55555c);
    cv_rect(13, LIST_Y + 1, W - 26, ROW_H, 0xc8c8d0);
    cv_rect(13, LIST_Y + 1 + ROW_H, W - 26, ROW_H * ROWS, 0xffffff);
    cv_font(kFontSans, 12, bold);
    cv_text(22, LIST_Y + 15, all ? "Program or part of the system" : "Program", 0x22222a);
    cv_text(360, LIST_Y + 15, "Processor", 0x22222a);
    cv_text(450, LIST_Y + 15, "Time", 0x22222a);
    cv_text(530, LIST_Y + 15, "Memory", 0x22222a);
    bool can = false, stuck = false;
    cv_font(kFontSans, 12, 0);
    for (int i = 0; i < ROWS && top + i < nrow; i++) {
        const struct row *r = &row[top + i];
        int y = LIST_Y + 1 + ROW_H * (i + 1);
        bool on = chosen[0] && !strcmp(chosen, r->t.name);
        uint32_t ink = on ? 0xffffff : r->t.application ? 0x14141c : 0x6a6a78;
        bool dead = r->t.application && NFNotResponding(r->t.process);
        can = can || (on && r->t.application), stuck = stuck || (on && dead);
        if (dead && !on)
            ink = 0xc02020;
        cv_rect(13, y, W - 26, ROW_H, on ? 0x4a52b8 : (top + i) % 2 ? 0xf0f0f6 : 0xffffff);
        cv_text(22, y + 14, r->t.name, ink);
        if (dead)
            cv_text(200, y + 14, "not responding", ink);
        cv_rect(300, y + 6, 50, 7, on ? 0x363c90 : 0xdcdce6);
        cv_rect(300, y + 6, MIN(r->share, 1000) * 50 / 1000, 7, 0x3cb06a);
        ksnprintf(s, sizeof s, "%d.%d%%", r->share / 10, r->share % 10);
        cv_text(360, y + 14, s, ink);
        ksnprintf(s, sizeof s, "%d:%02d.%d", (int)(r->t.milliseconds / 60000), (int)(r->t.milliseconds / 1000 % 60),
                  (int)(r->t.milliseconds / 100 % 10));
        cv_text(450, y + 14, s, ink);
        if (r->t.memoryKB) {
            ksnprintf(s, sizeof s, "%d.%d MB", (int)(r->t.memoryKB >> 10), (int)(r->t.memoryKB % 1024 * 10 / 1024));
            cv_text(530, y + 14, s, ink);
        }
    }
    app_button(B_FRONT)->off = !can;
    app_button(B_QUIT)->label = stuck ? "Force Quit" : "Quit Program";
    app_button(B_QUIT)->off = !can || !strcmp(chosen, "Finder");
    app_button(B_ALL)->on = all;
    ksnprintf(s, sizeof s, "On for %d:%02d:%02d", (int)(now.seconds / 3600), (int)(now.seconds / 60 % 60), (int)(now.seconds % 60));
    cv_centre(300, H - 17, s, 0x44444e);
    app_draw_buttons();
}

static int chosen_process(void)
{
    for (int i = 0; i < nrow; i++)
        if (row[i].t.application && !strcmp(row[i].t.name, chosen))
            return row[i].t.process;
    return -1;
}

static void button(int id)
{
    int p = chosen_process();
    if (id == B_ALL) {
        all = !all;
        nrow = 0;
        top = 0;
        measure();
    } else if (id == B_FRONT && p >= 0) {
        NFBringToFront((int16_t)p);
    } else if (id == B_FORCE && p > 0) {        /* what it had not saved is lost: so it asks */
        char t[160];
        ksnprintf(t, sizeof t, "Force \xd2%s\xd3 to quit? What you have not saved in it will be lost.", chosen);
        uint8_t s[256], none[1] = { 0 };
        ParamText(nf_pstr(s, t), none, none, none);
        if (CautionAlert(129, 0) == 1)
            NFForceQuit((int16_t)p);
    } else if (id == B_QUIT && p > 0 && NFNotResponding((int16_t)p)) {
        button(B_FORCE);
    } else if (id == B_QUIT && p > 0 && NFAskToQuit((int16_t)p) != noErr) {
        SysBeep(10);
    }
    app_dirty = true;
}

static void press(int x, int y, int clicks, int mods)
{
    (void)x, (void)mods;
    int i = (y - LIST_Y - 1) / ROW_H - 1;
    if (y < LIST_Y + 1 + ROW_H || i >= ROWS)
        return;
    chosen[0] = 0;
    if (top + i < nrow)
        ksnprintf(chosen, sizeof chosen, "%s", row[top + i].t.name);
    if (clicks == 2)
        button(B_FRONT);
    app_dirty = true;
}

static void key(int ch, int vk, int mods)
{
    (void)vk, (void)mods;
    if (ch == 30)
        top = MAX(0, top - 1);
    else if (ch == 31)
        top = MIN(MAX(0, nrow - ROWS), top + 1);
    app_dirty = true;
}

static void menus(void)
{
    MenuHandle m = GetMenuHandle(M_TASK);
    int p = chosen_process();
    (p >= 0 ? EnableItem : DisableItem)(m, 1);
    (p > 0 ? EnableItem : DisableItem)(m, 2);
    (p > 0 ? EnableItem : DisableItem)(m, 3);
    CheckItem(m, 5, all);
}

static void command(int menu, int item)
{
    if (menu == M_FILE)
        app_quit = true;
    else if (menu == M_TASK)
        button(item == 1 ? B_FRONT : item == 2 ? B_QUIT : item == 3 ? B_FORCE : B_ALL);
}

static void start(void)
{
    app_add_button(B_ALL, B_CHECK, 14, H - 32, 200, 20, "Show the system's threads");
    app_add_button(B_FRONT, B_PUSH, W - 238, H - 34, 116, 22, "Bring to Front");
    app_add_button(B_QUIT, B_PUSH, W - 114, H - 34, 102, 22, "Quit Program");
    measure();
}

static void resized(void)
{
    app_put(B_ALL, 14, H - 32);
    app_put(B_FRONT, W - 238, H - 34);
    app_put(B_QUIT, W - 114, H - 34);
    top = MIN(top, MAX(0, nrow - ROWS));
}
int main(void)
{
    static struct app a = { "Gauges", FOUR_CC('N', 'f', 'G', 'a'), W0, H0, 60, true, start, measure, draw, press, NULL, NULL,
                            key, menus, command, NULL, NULL, button, NULL, NULL, { 0, 0, 0, 0 } };
    a.fit = FIT_FLOW;
    a.minw = 640;
    a.minh = 440;
    a.resized = resized;
    return app_run(&a);
}
