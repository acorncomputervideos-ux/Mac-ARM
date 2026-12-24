/*
 * Unpacker - opens .zip archives (0.81; original code; docs/NATIVE.md).
 * The work is done by a thread of the system (src/toolbox/nfunzip.c);
 * this shows how far it is, and quits when it is over if the Finder
 * opened it for an archive.
 */
#include "apps/common/app.h"

enum { W = 440, H = 150 };
enum { B_STOP = 1 };
static FSSpec queue[20];
static int nqueue;
static bool going, by_finder, over;
static NFUnzipInfo info;
static char name[70];
static uint32_t started, over_at;

static void next(void)
{
    if (going || !nqueue)
        return;
    int n = queue[0].name[0];
    memcpy(name, queue[0].name + 1, (size_t)MIN(n, 60));
    name[MIN(n, 60)] = 0;
    OSErr e = NFUnzip(&queue[0]);
    if (e == fBsyErr)                   /* another window's: wait for it */
        return;
    memmove(queue, queue + 1, sizeof queue - sizeof queue[0]);
    nqueue--;
    going = e == noErr;
    over = !going;
    memset(&info, 0, sizeof info);
    if (!going)
        ksnprintf(info.note, sizeof info.note, "It couldn't be opened (error %d).", e);
    app_dirty = true;
}

static void open_spec(const FSSpec *spec)
{
    if (TickCount() - started < 180 && !over)
        by_finder = true;
    if (nqueue < (int)ARRAY_SIZE(queue))
        queue[nqueue++] = *spec;
    next();
}

static void tick(void)
{
    next();
    if (going) {
        going = NFUnzipStatus(&info);
        if (!going) {
            over = true;
            over_at = TickCount();
            next();
        }
        app_dirty = true;
    } else if (over && by_finder && !nqueue && !info.note[0] && TickCount() - over_at > 90) {
        app_quit = true;
    }
    if (!by_finder && !going && !over && !nqueue && started && TickCount() - started > 40) {
        started = 0;                    /* opened on its own: ask for an archive */
        StandardFileReply r;
        StandardGetFile(NULL, -1, NULL, &r);
        if (r.sfGood)
            open_spec(&r.sfFile);
    }
}

static void draw(void)
{
    char s[160];
    cv_rect(0, 0, W, H, 0xdddde2);
    /* a box whose flaps open while it works */
    int f = going ? 8 + cv_sin((int)TickCount() * 3) * 5 / 4096 : over ? 14 : 2;
    cv_begin();
    cv_pt(26 * 16, 58 * 16); cv_pt(86 * 16, 58 * 16); cv_pt(82 * 16, 104 * 16); cv_pt(30 * 16, 104 * 16);
    cv_close();
    cv_fill(0xe0b070, 0xb8803c);
    cv_begin();
    cv_pt(26 * 16, 58 * 16); cv_pt((26 - f) * 16, (58 - f) * 16); cv_pt((52 - f) * 16, (56 - f) * 16); cv_pt(56 * 16, 58 * 16);
    cv_close();
    cv_pt(86 * 16, 58 * 16); cv_pt((86 + f) * 16, (58 - f) * 16); cv_pt((60 + f) * 16, (56 - f) * 16); cv_pt(56 * 16, 58 * 16);
    cv_close();
    cv_fill(0xf2cc90, 0xd09c54);
    cv_rect(54, 62, 4, 38, 0x8a5a24);
    for (int y = 64; y < 100; y += 5)
        cv_rect(y % 2 ? 52 : 56, y, 4, 2, 0xf4f0e0);
    cv_font(kFontSans, 14, bold);
    if (!going && !over)
        ksnprintf(s, sizeof s, "Choose a .zip archive to unpack");
    else
        ksnprintf(s, sizeof s, going ? "Unpacking \"%s\"" : info.note[0] && !info.files ? "\"%s\" couldn't be unpacked" : "Unpacked \"%s\"", name);
    while (cv_width(s) > W - 130)
        s[strlen(s) - 1] = 0;
    cv_text(114, 46, s, 0x1c1c24);
    cv_font(kFontSans, 12, 0);
    if (going || (over && !info.note[0])) {
        int w = info.totalKB ? (int)((int64_t)MIN(info.doneKB, info.totalKB) * 304 / info.totalKB) : 0;
        cv_rect(114, 60, 308, 14, 0x55555c);
        cv_rect(115, 61, 306, 12, 0xffffff);
        cv_box(116, 62, over ? 304 : MAX(w, 2), 10, 2, 0x8a8af0, 0x4a4ab8);
        if (over)
            ksnprintf(s, sizeof s, "%d file%s, in \"%s\" beside it.", (int)info.files, info.files == 1 ? "" : "s", info.made);
        else
            ksnprintf(s, sizeof s, "%d files so far", (int)info.files);
    } else if (over) {
        ksnprintf(s, sizeof s, "%s", info.note);
    } else {
        s[0] = 0;
    }
    /* over two lines if need be */
    int n = (int)strlen(s), k = n;
    while (k && TextWidth(s, 0, (int16_t)k) > W - 126)
        for (k--; k && s[k] != ' '; k--) { }
    if (k < n) {
        s[k] = 0;
        cv_text(114, 110, s + k + 1, 0x33333c);
    }
    cv_text(114, 93, s, 0x33333c);
    app_button(B_STOP)->label = going ? "Stop" : "Done";
    app_draw_buttons();
}

static void button(int id)
{
    (void)id;
    if (going)
        NFUnzipStop();
    else
        app_quit = true;
}

static void command(int menu, int item)
{
    if (menu != 129)
        return;
    if (item == 1) {
        StandardFileReply r;
        StandardGetFile(NULL, -1, NULL, &r);
        if (r.sfGood) {
            by_finder = false;
            open_spec(&r.sfFile);
        }
    } else {
        app_quit = true;
    }
}

static bool closing(void)
{
    if (going)
        NFUnzipStop();
    return true;
}

static void start(void)
{
    app_add_button(B_STOP, B_PUSH, W - 90, H - 34, 74, 22, "Done");
    started = TickCount();
}

int main(void)
{
    static struct app a = { "Unpacker", FOUR_CC('N', 'f', 'Z', 'p'), W, H, 4, true, start, tick, draw, NULL, NULL, NULL,
                            NULL, NULL, command, open_spec, closing, button, NULL, NULL, { 0, 0, 0, 0 } };
    a.fit = FIT_FIXED;
    return app_run(&a);
}
