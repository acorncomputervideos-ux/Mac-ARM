/*
 * Installer - one application at a time (1.0; original code;
 * docs/INSTALLER.md). A package (.nfapp) opened in the Finder shows what it
 * is and what is new; Install puts it in its place, without restarting.
 * Opened on its own, it lists what it installed, to open or to remove. The
 * system does the work (src/kernel/package.inc).
 */
#include "apps/common/app.h"

enum { W0 = 500, H0 = 340, ROW = 34, TOP = 66, MAXI = 60 };
#define W (app->w)                      /* as the window is now (1.6) */
#define H (app->h)
#define ROWS ((H - 136) / ROW)
enum { B_INSTALL = 1, B_CANCEL, B_OPEN, B_DONE, B_CHOOSE, B_REMOVE, B_LAUNCH, B_LIST };
static enum { LIST, ASK, WORK, OVER, WRONG } view;
static NFPackageInfo pk;                /* the one shown */
static FSSpec file;
static char note[160], was[16];
static int32_t done_kb, total_kb;
static struct { char name[64], version[16], by[64], opens[200]; } had[MAXI];
static int nhad, picked = -1, top;
static bool sure;                       /* Remove was clicked once */
static bool there;                      /* no package brought it, but it is on the disk: it came with Ninefold */
static bool asked;                      /* a file has come */

static void buttons(void)
{
    app_nbuttons = 0;
    app_down = -1;
    int y = H - 38;
    if (view == LIST) {
        app_add_button(B_CHOOSE, B_PUSH, 20, y, 130, 24, "Open Package...");
        app_add_button(B_REMOVE, B_PUSH, W - 220, y, 96, 24, sure ? "Remove it" : "Remove");
        app_add_button(B_LAUNCH, B_PUSH, W - 112, y, 92, 24, "Open");
        app_button(B_REMOVE)->off = app_button(B_LAUNCH)->off = picked < 0;
        if (picked >= 0 && !had[picked].opens[0])
            app_button(B_LAUNCH)->off = true;
    } else if (view == ASK) {
        app_add_button(B_CANCEL, B_PUSH, W - 220, y, 96, 24, "Cancel");
        app_add_button(B_INSTALL, B_PUSH, W - 112, y, 92, 24, was[0] || there ? "Replace" : "Install");
    } else if (view == OVER) {
        app_add_button(B_LIST, B_PUSH, 20, y, 160, 24, "Installed Applications");
        app_add_button(B_DONE, B_PUSH, W - 220, y, 96, 24, "Done");
        app_add_button(B_OPEN, B_PUSH, W - 112, y, 92, 24, "Open It");
    } else if (view == WRONG) {
        app_add_button(B_LIST, B_PUSH, 20, y, 160, 24, "Installed Applications");
        app_add_button(B_DONE, B_PUSH, W - 112, y, 92, 24, "OK");
    }
    app_dirty = true;
}

static void show(int v)
{
    view = v;
    sure = false;
    buttons();
}

static void list(void)
{
    nhad = 0;
    for (int16_t i = 0; nhad < MAXI && !NFPackageInstalled(i, &pk); i++) {
        ksnprintf(had[nhad].name, sizeof had[0].name, "%s", pk.name);
        ksnprintf(had[nhad].version, sizeof had[0].version, "%s", pk.version);
        ksnprintf(had[nhad].by, sizeof had[0].by, "%s", pk.by);
        ksnprintf(had[nhad++].opens, sizeof had[0].opens, "%s", pk.opens);
    }
    picked = nhad ? 0 : -1;
    top = 0;
    show(LIST);
}

static void open_spec(const FSSpec *spec)
{
    asked = true;
    if (view == WORK) {
        SysBeep(10);
        return;
    }
    file = *spec;
    note[0] = 0;
    OSErr e = NFPackageLook(&file, &pk, note);
    if (e && !note[0])
        ksnprintf(note, sizeof note, "It can't be read (error %d).", e);
    if (e) {
        int n = MIN(spec->name[0], 60);
        memcpy(pk.name, spec->name + 1, (size_t)n);
        pk.name[n] = 0;
    }
    ksnprintf(was, sizeof was, "%s", e ? "" : pk.have);
    char p[260];
    FSSpec now;
    ksnprintf(p, sizeof p, "/boot/%s", pk.opens);
    there = !e && !was[0] && pk.opens[0] && !NFPathToSpec(p, &now);
    show(e ? WRONG : ASK);
}

static void choose(void)
{
    StandardFileReply r;
    StandardGetFile(NULL, -1, NULL, &r);
    if (r.sfGood)
        open_spec(&r.sfFile);
}

static void install(void)
{
    OSErr e = NFPackageInstall(&file);
    done_kb = total_kb = 0;
    if (e)
        ksnprintf(note, sizeof note, e == fBsyErr ? "Something else is being installed. Try again in a moment." : "It couldn't begin (error %d).", e);
    show(e ? WRONG : WORK);
}

static void launch(const char *opens)
{
    char p[260];
    FSSpec s;
    ksnprintf(p, sizeof p, "/boot/%s", opens);
    if (!opens[0] || NFPathToSpec(p, &s) || NFOpenInFinder(&s))
        SysBeep(10);
    else
        app_quit = true;
}

static void tick(void)
{
    static int wait;
    if (!asked && view == LIST && !wait++)
        list();
    if (view != WORK)
        return;
    OSErr e;
    bool busy = NFPackageStatus(&done_kb, &total_kb, &e, note);
    app_dirty = true;
    if (!busy)
        show(e ? WRONG : OVER);
}

/* ---- drawing ---- */
static void parcel(int x, int y, int open)      /* 72 wide; its lid opens 0 to 24 */
{
    cv_begin();
    cv_pt((x + 6) * 16, (y + 34) * 16); cv_pt((x + 66) * 16, (y + 34) * 16); cv_pt((x + 62) * 16, (y + 74) * 16); cv_pt((x + 10) * 16, (y + 74) * 16);
    cv_close();
    cv_fill(0x78aaf0, 0x2c54b8);
    for (int s = 0; s < 2; s++) {
        int d = s ? 1 : -1, ex = x + (s ? 66 : 6);
        cv_begin();
        cv_pt(ex * 16, (y + 34) * 16); cv_pt((ex + d * open / 2) * 16, (y + 32 - open / 2) * 16);
        cv_pt((x + 36 + d * open) * 16, (y + 28 - open / 2) * 16); cv_pt((x + 36) * 16, (y + 34) * 16);
        cv_close();
        cv_fill(0xc4defc, 0x7cacf0);
    }
    cv_rect(x + 32, y + 35, 8, 38, 0xf4c242);
    cv_rect(x + 32, y + 35, 2, 38, 0xfce08a);
}

static int wrapped(int x, int y, int w, int lines, const char *s, uint32_t c)  /* the y after it */
{
    while (*s && lines--) {
        int n = 0, good = 0;
        while (s[n] && s[n] != '\n') {
            n++;
            if (TextWidth(s, 0, (int16_t)n) > w)
                break;
            if (!s[n] || s[n] == ' ' || s[n] == '\n')
                good = n;
        }
        if (!good)
            good = n ? n : 0;
        char t[200];
        int k = MIN(good, (int)sizeof t - 1);
        memcpy(t, s, (size_t)k);
        t[k] = 0;
        cv_text(x, y, t, c);
        y += 17;
        s += good;
        while (*s == ' ')
            s++;
        if (*s == '\n')
            s++;
    }
    return y;
}

static void clipped(int x, int y, int w, const char *s, uint32_t c)
{
    char t[200];
    ksnprintf(t, sizeof t, "%s", s);
    while (t[0] && cv_width(t) > w)
        t[strlen(t) - 1] = 0;
    cv_text(x, y, t, c);
}

static void size_words(char *out, int cap, int kb)
{
    if (kb < 1000)
        ksnprintf(out, (size_t)cap, "%d KB", kb);
    else
        ksnprintf(out, (size_t)cap, "%d.%d MB", kb / 1024, kb % 1024 * 10 / 1024);
}

static void draw_list(void)
{
    char s[100];
    cv_font(kFontSans, 14, bold);
    cv_text(20, 32, "Installed applications", 0x1c1c24);
    cv_font(kFontSans, 12, 0);
    cv_text(20, 51, nhad ? "Those that came from packages. The others are part of Ninefold." : "To add an application, open its package here or in the Finder.", 0x55555f);
    cv_rect(19, TOP - 1, W - 38, ROWS * ROW + 2, 0x70707a);
    cv_rect(20, TOP, W - 40, ROWS * ROW, 0xffffff);
    if (!nhad)
        cv_centre(W / 2, TOP + ROWS * ROW / 2 + 4, "Nothing has been installed from a package yet.", 0x80808a);
    for (int i = top; i < nhad && i < top + ROWS; i++) {
        int y = TOP + (i - top) * ROW;
        bool on = i == picked;
        cv_rect(20, y, W - 40, ROW, on ? 0x33449c : i % 2 ? 0xf2f4fa : 0xffffff);
        cv_font(kFontSans, 12, bold);
        clipped(32, y + 15, 300, had[i].name, on ? 0xffffff : 0x1c1c24);
        cv_font(kFontSans, 10, 0);
        clipped(32, y + 28, 300, had[i].by, on ? 0xd0d8ff : 0x6a6a74);
        cv_font(kFontSans, 12, 0);
        ksnprintf(s, sizeof s, "Version %s", had[i].version);
        cv_text(W - 34 - cv_width(s), y + 21, s, on ? 0xffffff : 0x44444e);
    }
    if (nhad > ROWS) {                  /* how far down */
        int h = ROWS * ROW * ROWS / nhad;
        cv_rect(W - 26, TOP + 2 + (ROWS * ROW - 4 - h) * top / (nhad - ROWS), 4, h, 0xa0a6c0);
    }
    if (sure || note[0]) {
        cv_font(kFontSans, 12, 0);
        ksnprintf(s, sizeof s, "Click again to remove it. Your own documents stay.");
        cv_text(20, H - 50, sure ? s : note, sure ? 0x8a2a20 : 0x44444e);
    }
}

static void draw(void)
{
    char s[200], kb[20];
    cv_rect(0, 0, W, H, 0xdddde2);
    if (view == LIST) {
        draw_list();
        app_draw_buttons();
        return;
    }
    int lid = view == WORK ? 10 + cv_sin((int)TickCount() * 3) * 6 / 4096 : view == OVER ? 22 : view == WRONG ? 0 : 4;
    parcel(26, 12, lid);
    cv_font(kFontSans, 18, bold);
    clipped(122, 42, W - 142, pk.name, 0x1c1c24);
    cv_font(kFontSans, 12, 0);
    if (view != WRONG || pk.version[0]) {
        size_words(kb, sizeof kb, pk.kb);
        ksnprintf(s, sizeof s, "Version %s, by %s", pk.version, pk.by[0] ? pk.by : "someone who doesn't say");
        clipped(122, 62, W - 142, s, 0x44444e);
        ksnprintf(s, sizeof s, was[0] ? strcmp(was, pk.version) ? "Takes the place of version %s. %s." : "Version %s is installed already. %s." : there ? "%sTakes the place of the one on the disk. %s." : "%s%s on the disk.", was, kb);
        clipped(122, 80, W - 142, s, 0x44444e);
    }
    cv_rect(19, 103, W - 38, 174, 0x70707a);
    cv_rect(20, 104, W - 40, 172, 0xffffff);
    if (view == ASK) {
        cv_font(kFontSans, 12, bold);
        cv_text(34, 126, "What's new", 0x33449c);
        cv_font(kFontSans, 12, 0);
        wrapped(34, 146, W - 68, 6, pk.notes[0] ? pk.notes : "It doesn't say.", 0x1c1c24);
        cv_font(kFontSans, 10, 0);
        cv_text(34, 268, "Packages are checked for damage, but not signed: install those from someone you trust.", 0x80808a);
    } else if (view == WORK) {
        int w = total_kb ? (int)((int64_t)MIN(done_kb, total_kb) * (W - 104) / total_kb) : 0;
        cv_text(50, 176, done_kb * 2 < total_kb ? "Checking the package..." : "Installing...", 0x1c1c24);
        cv_rect(50, 188, W - 100, 14, 0x55555c);
        cv_rect(51, 189, W - 102, 12, 0xffffff);
        cv_box(52, 190, MAX(w, 2), 10, 2, 0x8a8af0, 0x4a4ab8);
    } else if (view == OVER) {
        cv_disc(56, 176, 18, 0x7ad070, 0x2f9440);
        cv_stroke(48, 176, 54, 183, 56, 0xffffff);
        cv_stroke(54, 183, 65, 169, 56, 0xffffff);
        cv_font(kFontSans, 14, bold);
        cv_text(90, 172, "It's installed, and ready to use.", 0x1c1c24);
        cv_font(kFontSans, 12, 0);
        clipped(90, 192, W - 130, "It is in Applications. No need to restart, or to keep the package.", 0x44444e);
    } else {
        cv_disc(56, 176, 18, 0xffd860, 0xe09a20);
        cv_rect(54, 164, 4, 14, 0x3a2a10);
        cv_rect(54, 182, 4, 4, 0x3a2a10);
        cv_font(kFontSans, 14, bold);
        cv_text(90, 162, "It wasn't installed", 0x1c1c24);
        cv_font(kFontSans, 12, 0);
        wrapped(90, 182, W - 130, 5, note, 0x44444e);
    }
    app_draw_buttons();
}

/* ---- what is clicked ---- */
static void take_away(void)
{
    if (picked < 0)
        return;
    if (!sure) {
        sure = true;
        buttons();
        return;
    }
    char n[64], msg[160];
    ksnprintf(n, sizeof n, "%s", had[picked].name);
    OSErr e = NFPackageRemove(n, msg);
    list();
    if (e)
        ksnprintf(note, sizeof note, "%s", msg[0] ? msg : "It couldn't be removed.");
    else
        ksnprintf(note, sizeof note, "%s was removed.", n);
}

static void button(int id)
{
    if (id != B_REMOVE)
        note[0] = 0;
    switch (id) {
    case B_INSTALL: install(); break;
    case B_CHOOSE: choose(); break;
    case B_REMOVE: take_away(); break;
    case B_LAUNCH:
        if (picked >= 0)
            launch(had[picked].opens);
        break;
    case B_OPEN: launch(pk.opens); break;
    case B_LIST: list(); break;
    default: app_quit = true;
    }
}

static void pick(int i)
{
    if (i < 0 || i >= nhad)
        return;
    picked = i;
    top = MIN(top, i);
    top = MAX(top, i - ROWS + 1);
    note[0] = 0;
    show(LIST);
}

static void press(int x, int y, int clicks, int mods)
{
    (void)mods;
    if (view != LIST || x < 20 || x >= W - 20 || y < TOP || y >= TOP + ROWS * ROW)
        return;
    int i = top + (y - TOP) / ROW;
    if (i < nhad)
        pick(i);
    if (i < nhad && clicks > 1)
        launch(had[i].opens);
}

static void wheel(int x, int y, int n)
{
    (void)x, (void)y;
    if (view == LIST && nhad > ROWS) {
        top = MIN(MAX(top + n, 0), nhad - ROWS);
        app_dirty = true;
    }
}

static void key(int ch, int vk, int mods)
{
    (void)vk, (void)mods;
    if (view == LIST) {
        if (ch == 30 || ch == 31)
            pick(picked + (ch == 31 ? 1 : -1));
        else if (ch == 13 && picked >= 0)
            launch(had[picked].opens);
        else if (ch == 27)
            show(LIST);
    } else if (ch == 13) {
        button(view == ASK ? B_INSTALL : view == OVER ? B_OPEN : view == WRONG ? B_DONE : 0);
    } else if (ch == 27 && view != WORK) {
        app_quit = true;
    }
}

static bool closing(void)
{
    if (view == WORK) {                 /* it goes on without this, but would say nothing */
        SysBeep(10);
        app_quit = false;
        return false;
    }
    return true;
}

static void command(int menu, int item)
{
    if (menu != 129)
        return;
    if (view != WORK)
        note[0] = 0;
    if (item == 1 && view != WORK)
        choose();
    else if (item == 2 && view != WORK)
        list();
    else if (item > 2)
        app_quit = true;
}

static void start(void) { show(LIST); }

int main(void)
{
    static struct app a = { .name = "Installer", .creator = FOUR_CC('N', 'f', 'I', 'n'), .w = W0, .h = H0, .fit = FIT_FLOW, .minw = 500, .minh = 340, .resized = buttons, .period = 5, .background = true,
                            .start = start, .tick = tick, .draw = draw, .press = press, .key = key, .command = command,
                            .open = open_spec, .close = closing, .button = button, .wheel = wheel };
    return app_run(&a);
}
