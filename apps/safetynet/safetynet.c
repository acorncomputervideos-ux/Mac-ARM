/*
 * Safety Net - backups on a USB stick, and the way back (1.9; original
 * code; docs/SAFETYNET.md). On the left, the days there are backups of; on
 * the right, the files as they were then, to look at or to put back. The
 * system makes the backups, whether this is open or not
 * (src/kernel/backup.c).
 */
#include "apps/common/app.h"
#include "apps/common/when.h"

enum { W0 = 680, H0 = 460, ROW = 22, DROW = 34, LEFT = 216, TOP = 118, FOOT = 46, MAXD = 420, MAXF = 1200 };
#define W (app->w)
#define H (app->h)
#define DROWS ((H - TOP - FOOT) / DROW)
#define ROWS ((H - TOP - FOOT - 24) / ROW)
enum { B_NOW = 1, B_STOP, B_LOOK, B_BACK, B_UP, B_USE, B_NEXT, B_YES, B_NO, B_RESTART };
static enum { CHOOSE, SHOW } view;
static NFSafetyInfo st;
static NFSafetyDay day[MAXD];
static NFSafetyItem *item;
static int ndays, nitems, dpick, dtop, pick = -1, top;
static int32_t days_serial = -1;
static bool items_old = true, asking, putting;
static char folder[800], said[200];
static struct { char name[32]; int32_t free, total; bool used; } disk[8];
static int ndisks, disk_pick;

static void hour(uint32_t t, char *out, int cap)
{
    int h = (int)(t % 86400 / 3600), m = (int)(t % 3600 / 60);
    if (NFClock24())
        ksnprintf(out, (size_t)cap, "%02d:%02d", h, m);
    else
        ksnprintf(out, (size_t)cap, "%d:%02d %s", h % 12 ? h % 12 : 12, m, h < 12 ? "am" : "pm");
}
static void date(uint32_t t, char *out, int cap)        /* "Today", "Yesterday", "Tuesday", "3 May", "3 May 2025" */
{
    uint32_t now = NFClockNow(), a = now / 86400, b = t / 86400;
    struct when d = when_of(t), n = when_of(now);
    if (a == b)
        ksnprintf(out, (size_t)cap, "Today");
    else if (a == b + 1)
        ksnprintf(out, (size_t)cap, "Yesterday");
    else if (a > b && a - b < 7)
        ksnprintf(out, (size_t)cap, "%s", when_days[d.weekday]);
    else if (d.year == n.year)
        ksnprintf(out, (size_t)cap, "%d %s", d.day, when_months[d.month]);
    else
        ksnprintf(out, (size_t)cap, "%d %s %d", d.day, when_months[d.month], d.year);
}
static void amount(char *out, int cap, uint32_t kb)
{
    if (kb < 1000)
        ksnprintf(out, (size_t)cap, "%u KB", (unsigned)kb);
    else if (kb < 1000 * 1024)
        ksnprintf(out, (size_t)cap, "%u.%u MB", (unsigned)(kb / 1024), (unsigned)(kb % 1024 * 10 / 1024));
    else
        ksnprintf(out, (size_t)cap, "%u.%u GB", (unsigned)(kb >> 20), (unsigned)((kb >> 10) % 1024 * 10 / 1024));
}

static void buttons(void)
{
    app_nbuttons = 0;
    app_down = -1;
    bool busy = st.state != kSafetyIdle;
    int y = H - 35;
    if (asking) {
        int x = W / 2 + 210, by = H / 2 + 52;
        app_add_button(B_YES, B_PUSH, x - 130, by, 120, 24, "Put It All Back");
        app_add_button(B_NO, B_PUSH, x - 224, by, 84, 24, "Cancel");
    } else if (view == CHOOSE) {
        app_add_button(B_USE, B_PUSH, W - 162, y, 142, 24, "Use This Stick");
        app_button(B_USE)->off = !ndisks;
    } else {
        app_add_button(busy ? B_STOP : B_NOW, B_PUSH, W - 134, 20, 114, 24, busy ? "Stop" : "Back Up Now");
        app_add_button(B_UP, B_PUSH, LEFT + 12, TOP - 28, 32, 22, "Up");
        app_add_button(B_LOOK, B_PUSH, W - 214, y, 90, 24, "Look at It");
        app_add_button(B_BACK, B_PUSH, W - 114, y, 94, 24, "Put Back");
        app_button(B_UP)->off = !folder[0];
        app_button(B_LOOK)->off = pick < 0;
        app_button(B_BACK)->off = pick < 0 || busy;
        if (st.restart && !busy)
            app_add_button(B_RESTART, B_PUSH, LEFT + 12, y, 90, 24, "Restart");
    }
    app_dirty = true;
}

static void find_disks(void)
{
    int n = 0;
    while (n < 8 && !NFSafetyDisk((int16_t)n, disk[n].name, &disk[n].free, &disk[n].total, &disk[n].used))
        n++;
    if (n != ndisks) {
        ndisks = n;
        disk_pick = MIN(disk_pick, MAX(n - 1, 0));
        buttons();
    }
}

static void read_days(void)
{
    char was[24];
    ksnprintf(was, sizeof was, "%s", dpick > 0 && dpick < ndays ? day[dpick].name : "");
    int n = NFSafetyDays(day, MAXD);
    if (n == -1)
        return;
    ndays = MAX(n, 0);
    days_serial = st.serial;
    dpick = 0;
    for (int i = 1; i < ndays; i++)
        if (!strcmp(day[i].name, was))
            dpick = i;
    dtop = MIN(dtop, MAX(ndays - DROWS, 0));
    items_old = true;
    app_dirty = true;
}
static void read_items(void)
{
    if (!ndays) {
        nitems = 0;
        items_old = false;
        return;
    }
    int n = NFSafetyList(day[dpick].name, folder, item, MAXF);
    if (n == -1)
        return;
    items_old = false;
    if (n <= 0 && folder[0]) {          /* that folder was not there then */
        int k = (int)strlen(folder);
        while (k && folder[k] != '/')
            k--;
        folder[k] = 0;
        items_old = true;
        return;
    }
    nitems = MAX(n, 0);
    int k = 0;                          /* the folders first */
    for (int i = 0; i < nitems; i++)
        if (item[i].folder && i != k) {
            NFSafetyItem t = item[i];
            memmove(&item[k + 1], &item[k], (size_t)(i - k) * sizeof *item);
            item[k++] = t;
        } else if (item[i].folder) {
            k++;
        }
    pick = -1;
    top = 0;
    buttons();
}

static void refresh(void)
{
    int16_t was = st.state;
    char stick[32];
    int32_t kb = st.doneKB;
    ksnprintf(stick, sizeof stick, "%s", st.stick);
    NFSafetyStatus(&st);
    if (strcmp(stick, st.stick)) {
        view = st.stick[0] ? SHOW : CHOOSE;
        folder[0] = 0, ndays = nitems = 0, days_serial = -1;
        buttons();
    }
    if (st.state != was || st.doneKB != kb) {
        if (!st.state && was == kSafetyPuttingBack && putting) {
            putting = false;
            if (st.note[0])
                ksnprintf(said, sizeof said, "%s", st.note);
            else if (st.files)
                ksnprintf(said, sizeof said, st.kept ? "%d %s put back. What was there is now called \"... (replaced)\"." : "%d %s put back.",
                          (int)st.files, st.files == 1 ? "file was" : "files were");
            else
                ksnprintf(said, sizeof said, "Nothing to put back: it is the same now.");
        }
        buttons();
    }
    if (view == CHOOSE)
        find_disks();
    else if (st.state == kSafetyIdle) {
        if (days_serial != st.serial)
            read_days();
        if (items_old)
            read_items();
    }
}
static void tick(void)
{
    static int n;
    if (st.state == kSafetyCopying || st.state == kSafetyPuttingBack || !(n++ % 4))
        refresh();
    if (st.state != kSafetyIdle)
        app_dirty = true;
}

/* ---- drawing ---- */
static void clip(int x, int y, int w, const char *s, uint32_t c)
{
    char t[260];
    ksnprintf(t, sizeof t, "%s", s);
    int n = (int)strlen(t);
    if (cv_width(t) > w) {
        while (n > 1 && cv_width(t) > w) {
            n--;
            t[n - 1] = '\xc9', t[n] = 0;
        }
    }
    cv_text(x, y, t, c);
}
static void small_folder(int x, int y)
{
    cv_box(x, y + 1, 7, 4, 1, 0x4a72b8, 0x4a72b8);
    cv_box(x, y + 3, 16, 11, 1, 0x3a5a98, 0x3a5a98);
    cv_box(x + 1, y + 4, 14, 9, 1, 0xb4d2ff, 0x6c9ae8);
}
static void small_page(int x, int y)
{
    cv_begin();
    cv_pt((x + 2) * 16, y * 16); cv_pt((x + 10) * 16, y * 16); cv_pt((x + 14) * 16, (y + 4) * 16); cv_pt((x + 14) * 16, (y + 14) * 16); cv_pt((x + 2) * 16, (y + 14) * 16);
    cv_close();
    cv_fill(0x6a7080, 0x6a7080);
    cv_begin();
    cv_pt((x + 3) * 16, (y + 1) * 16); cv_pt((x + 9) * 16 + 8, (y + 1) * 16); cv_pt((x + 13) * 16, (y + 4) * 16 + 8); cv_pt((x + 13) * 16, (y + 13) * 16); cv_pt((x + 3) * 16, (y + 13) * 16);
    cv_close();
    cv_fill(0xffffff, 0xdfe6f4);
    for (int i = 0; i < 3; i++)
        cv_rect(x + 5, y + 5 + i * 3, 6, 1, 0x8a96b4);
}
/* The net, and a page that bounces in it while there is work to do. */
static void net(int x, int y, bool busy)
{
    int t = (int)TickCount(), up = busy ? MAX(cv_sin(t * 3), 0) * 20 / 4096 : 0, sag = busy ? (4096 - cv_sin(t * 3)) * 5 / 8192 : 3;
    cv_box(x, y + 18, 6, 46, 2, 0xffce5a, 0xd67814);
    cv_box(x + 70, y + 18, 6, 46, 2, 0xffce5a, 0xd67814);
    int px = x + 28, py = y + 17 - up + sag;
    cv_box(px - 1, py - 1, 22, 26, 2, 0x4a5a80, 0x4a5a80);
    cv_box(px, py, 20, 24, 1, 0xffffff, 0xd0def8);
    for (int i = 0; i < 4; i++)
        cv_rect(px + 4, py + 5 + i * 4, 12, 1, 0x6a86c0);
    for (int i = 0; i < 8; i++) {       /* the mesh */
        int a = i * 64 / 8, b = (i + 1) * 64 / 8;
        int ya = y + 24 + cv_sin(a * 2) * (14 + sag) / 4096, yb = y + 24 + cv_sin(b * 2) * (14 + sag) / 4096;
        for (int k = 0; k < 4; k++)
            cv_stroke(x + 6 + i * 8, ya + k * 6, x + 14 + i * 8, yb + k * 6, 20, 0x2f9a5c);
        cv_stroke(x + 6 + i * 8, ya, x + 6 + i * 8, ya + 18, 20, 0x2f9a5c);
    }
}
static void well(int x, int y, int w, int h)
{
    cv_rect(x - 1, y - 1, w + 2, h + 2, 0x70707a);
    cv_rect(x, y, w, h, 0xffffff);
}
static void slider(int x, int y, int h, int first, int shown, int all)
{
    if (all <= shown)
        return;
    int k = MAX(h * shown / all, 16);
    cv_box(x, y + 2 + (h - 4 - k) * first / (all - shown), 5, k, 2, 0xa0a8c4, 0x8890b0);
}

static void draw_choose(void)
{
    char s[200], a[24], b[24];
    cv_font(kFontSans, 18, bold);
    cv_text(118, 42, "Never lose anything again", 0x1c1c24);
    cv_font(kFontSans, 12, 0);
    cv_text(118, 62, "Leave a USB stick in this computer, and Safety Net copies your files to it each hour,", 0x44444e);
    cv_text(118, 79, "by itself. It keeps what they were like before, too, to go back to.", 0x44444e);
    int h = H - TOP - FOOT;
    well(20, TOP, W - 40, h);
    if (!ndisks) {
        cv_font(kFontSans, 14, bold);
        cv_centre(W / 2, TOP + h / 2 - 16, "Plug in a USB stick", 0x33449c);
        cv_font(kFontSans, 12, 0);
        cv_centre(W / 2, TOP + h / 2 + 8, "Bigger than your card is best. It must be of the kind called FAT32;", 0x6a6a74);
        cv_centre(W / 2, TOP + h / 2 + 25, "if it doesn't show up here, format it as that on another computer.", 0x6a6a74);
    }
    for (int i = 0; i < ndisks; i++) {
        int y = TOP + i * 44;
        bool on = i == disk_pick;
        cv_rect(20, y, W - 40, 44, on ? 0x33449c : 0xffffff);
        cv_box(34, y + 10, 36, 24, 4, 0x5a6478, 0x343c4c);
        cv_box(35, y + 11, 34, 22, 3, 0xd8e0ee, 0x98a4ba);
        cv_box(70, y + 15, 12, 14, 1, 0xf4f4f8, 0xa8a8b4);
        cv_font(kFontSans, 14, bold);
        cv_text(96, y + 20, disk[i].name, on ? 0xffffff : 0x1c1c24);
        cv_font(kFontSans, 12, 0);
        amount(a, sizeof a, (uint32_t)disk[i].total * 1024u), amount(b, sizeof b, (uint32_t)MAX(disk[i].free, 0) * 1024u);
        ksnprintf(s, sizeof s, "%s, %s free%s", a, b, disk[i].used ? ". There is a Safety Net on it already" : ". What is on it stays");
        cv_text(96, y + 36, s, on ? 0xd0d8ff : 0x6a6a74);
    }
    if (said[0])
        clip(20, H - 18, W - 200, said, 0x8a2a20);
}

static void draw_show(void)
{
    char s[300], a[40], b[40];
    bool busy = st.state != kSafetyIdle;
    cv_font(kFontSans, 18, bold);
    if (st.state == kSafetyPuttingBack)
        ksnprintf(s, sizeof s, "Putting back...");
    else if (busy)
        ksnprintf(s, sizeof s, st.state == kSafetyCopying ? "Backing up..." : st.state == kSafetyTidying ? "Tidying up..." : "Looking for what is new...");
    else if (st.last) {
        date(st.last, a, sizeof a), hour(st.last, b, sizeof b);
        ksnprintf(s, sizeof s, a[0] == 'T' && a[1] == 'o' ? "Your files are safe" : "The last backup was %s", a);
        if (a[0] == 'Y')
            s[20] = 'y';
    } else
        ksnprintf(s, sizeof s, "Nothing is backed up yet");
    clip(118, 38, W - 270, s, 0x1c1c24);
    cv_font(kFontSans, 12, 0);
    if (busy && st.totalKB) {
        int w = W - 270, k = (int)((int64_t)MIN(st.doneKB, st.totalKB) * (w - 4) / st.totalKB);
        cv_rect(118, 50, w, 12, 0x55555c);
        cv_rect(119, 51, w - 2, 10, 0xffffff);
        cv_box(120, 52, MAX(k, 2), 8, 2, 0x7ade96, 0x2a9a54);
        amount(a, sizeof a, (uint32_t)st.doneKB), amount(b, sizeof b, (uint32_t)st.totalKB);
        ksnprintf(s, sizeof s, "%d %s, %s of %s", (int)st.files, st.files == 1 ? "file" : "files", a, b);
        cv_text(118, 78, s, 0x44444e);
    } else if (!busy) {
        if (st.last) {
            date(st.last, a, sizeof a), hour(st.last, b, sizeof b);
            ksnprintf(s, sizeof s, "Backed up to \"%s\": %s at %s.", st.stick, a, b);
        } else
            ksnprintf(s, sizeof s, "\"%s\" is ready.", st.stick);
        clip(118, 58, W - 140, s, 0x44444e);
        if (st.note[0])
            clip(118, 75, W - 140, st.note, 0xb02a20);
        else {
            if (!st.automatic)
                ksnprintf(s, sizeof s, "Only when you ask: Back Up Each Hour is off.");
            else if (st.next < 60)
                ksnprintf(s, sizeof s, "The next one begins in a moment.");
            else
                ksnprintf(s, sizeof s, "The next one is in %d min. You can leave the stick in.", (int)(st.next + 59) / 60);
            clip(118, 75, W - 140, s, 0x6a6a74);
        }
    }
    int h = H - TOP - FOOT;
    well(20, TOP, LEFT - 20, h);
    cv_font(kFontSans, 12, bold);
    cv_text(20, TOP - 10, "Go back to", 0x1c1c24);
    for (int i = dtop; i < ndays && i < dtop + DROWS; i++) {
        int y = TOP + (i - dtop) * DROW;
        bool on = i == dpick;
        if (on)
            cv_rect(20, y, LEFT - 20, DROW, 0x33449c);
        cv_disc(34, y + 12, 5, on ? 0xffffff : i ? 0x8ea0d8 : 0x7ad070, on ? 0xc8d4ff : i ? 0x5a6cb8 : 0x2f9440);
        if (i + 1 < ndays)
            cv_rect(33, y + 20, 2, DROW - 15, on ? 0xa0acec : 0xc4cce8);
        date(day[i].when, a, sizeof a), hour(day[i].when, b, sizeof b);
        cv_font(kFontSans, 12, bold);
        cv_text(46, y + 15, a, on ? 0xffffff : 0x1c1c24);
        cv_font(kFontSans, 12, 0);
        cv_text(LEFT - 14 - cv_width(b), y + 15, b, on ? 0xffffff : 0x44444e);
        cv_font(kFontSans, 10, 0);
        int n = (int)(day[i].added + day[i].changed + day[i].removed);
        if (i == ndays - 1)
            ksnprintf(s, sizeof s, "The first one kept");
        else
            ksnprintf(s, sizeof s, "%d %s", n, n == 1 ? "thing was different" : "things were different");
        cv_text(46, y + 28, s, on ? 0xd0d8ff : 0x80808a);
    }
    slider(LEFT - 7, TOP, h, dtop, DROWS, ndays);

    cv_font(kFontSans, 12, bold);
    ksnprintf(s, sizeof s, "%s", folder[0] ? folder : "Your card");
    clip(LEFT + 52, TOP - 12, W - LEFT - 240, s, 0x1c1c24);
    if (ndays) {
        cv_font(kFontSans, 12, 0);
        date(day[dpick].when, a, sizeof a), hour(day[dpick].when, b, sizeof b);
        ksnprintf(s, sizeof s, "as it was: %s, %s", a, b);
        cv_text(W - 20 - cv_width(s), TOP - 12, s, 0x33449c);
    }
    well(LEFT + 12, TOP, W - LEFT - 32, h);
    int x = LEFT + 12, w = W - LEFT - 32;
    for (int i = top; i < nitems && i < top + ROWS + 1; i++) {
        int y = TOP + (i - top) * ROW;
        bool on = i == pick;
        cv_rect(x, y, w, ROW, on ? 0x33449c : i % 2 ? 0xf2f4fa : 0xffffff);
        if (item[i].folder)
            small_folder(x + 8, y + 3);
        else
            small_page(x + 8, y + 4);
        cv_font(kFontSans, 12, 0);
        clip(x + 32, y + 15, w - 210, item[i].name, on ? 0xffffff : 0x1c1c24);
        if (item[i].folder)
            continue;
        cv_font(kFontSans, 10, 0);
        amount(a, sizeof a, (item[i].size + 1023) / 1024);
        cv_text(x + w - 112 - cv_width(a), y + 14, a, on ? 0xd0d8ff : 0x6a6a74);
        if (item[i].modified) {
            date(item[i].modified, a, sizeof a);
            clip(x + w - 100, y + 14, 90, a, on ? 0xd0d8ff : 0x6a6a74);
        }
    }
    cv_rect(x - 1, TOP + h, w + 2, 1, 0x70707a);
    cv_rect(x - 1, TOP + h + 1, w + 2, ROW, 0xdddde2);
    slider(x + w - 7, TOP, h, top, ROWS + 1, nitems);
    if (!nitems) {
        cv_font(kFontSans, 12, 0);
        cv_centre(x + w / 2, TOP + h / 2, busy ? "Wait until the backup is done" : ndays ? "There is nothing in it" : "The first backup goes here", 0x80808a);
    }
    cv_font(kFontSans, 12, 0);
    const char *m = said[0] ? said : st.restart ? "Settings were put back." : "";
    clip(st.restart && !busy ? LEFT + 112 : 20, H - 18, W - 240 - (st.restart && !busy ? LEFT + 92 : 0), m, 0x2a6a3a);
}

static void draw(void)
{
    cv_rect(0, 0, W, H, 0xdddde2);
    net(26, 18, st.state != kSafetyIdle);
    if (view == CHOOSE)
        draw_choose();
    else
        draw_show();
    if (asking) {
        char s[120], a[40], b[40];
        int x = W / 2 - 220, y = H / 2 - 90;
        cv_box(x - 2, y - 2, 444, 184, 6, 0x4a4a54, 0x4a4a54);
        cv_box(x, y, 440, 180, 5, 0xf6f6fa, 0xdcdce4);
        date(day[dpick].when, a, sizeof a), hour(day[dpick].when, b, sizeof b);
        cv_font(kFontSans, 14, bold);
        cv_text(x + 20, y + 32, "Put everything back?", 0x1c1c24);
        cv_font(kFontSans, 12, 0);
        ksnprintf(s, sizeof s, "Your files and settings go back to %s, %s.", a, b);
        if (a[0] == 'T' || a[0] == 'Y')
            s[35] |= 32;
        cv_text(x + 20, y + 56, s, 0x44444e);
        cv_text(x + 20, y + 76, "A file that has changed since stays too, as \"... (replaced)\", and newer", 0x44444e);
        cv_text(x + 20, y + 93, "files are left alone. This is also how to fill a new card.", 0x44444e);
    }
    app_draw_buttons();
}

/* ---- what is clicked ---- */
static void path_of(int i, char *out, int cap)
{
    ksnprintf(out, (size_t)cap, "%s%s%s", folder, folder[0] ? "/" : "", item[i].name);
}
static void enter(int i)
{
    char p[800];
    if ((int)(strlen(folder) + strlen(item[i].name)) + 2 > (int)sizeof folder)
        return;
    path_of(i, p, sizeof p);
    ksnprintf(folder, sizeof folder, "%s", p);
    items_old = true;
    refresh();
}
static void up(void)
{
    int k = (int)strlen(folder);
    while (k && folder[k] != '/')
        k--;
    folder[k] = 0;
    items_old = true;
    refresh();
}
static void look_at(void)
{
    char p[1100];
    FSSpec s;
    if (pick < 0)
        return;
    if (item[pick].folder) {
        enter(pick);
        return;
    }
    path_of(pick, p, sizeof p);
    OSErr e = NFSafetyWhere(day[dpick].name, p, &s);
    if (e || NFOpenInFinder(&s))
        ksnprintf(said, sizeof said, e == fBsyErr ? "Wait until the backup is done." : "It can't be opened.");
    else
        ksnprintf(said, sizeof said, "This is the copy: put it back before you change it.");
    app_dirty = true;
}
static void put_back(const char *path)
{
    OSErr e = NFSafetyPutBack(day[dpick].name, path);
    said[0] = 0;
    if (e)
        ksnprintf(said, sizeof said, e == fBsyErr ? "Wait until the backup is done." : "It can't be put back (error %d).", e);
    putting = !e;
    refresh();
}
static void button(int id)
{
    char p[1100];
    if (id != B_LOOK)
        said[0] = 0;
    switch (id) {
    case B_NOW: NFSafetyNow(); break;
    case B_STOP: NFSafetyStop(); break;
    case B_UP: up(); break;
    case B_LOOK: look_at(); break;
    case B_BACK:
        if (pick >= 0) {
            path_of(pick, p, sizeof p);
            put_back(p);
        }
        break;
    case B_USE:
        if (ndisks) {
            OSErr e = NFSafetyUse(disk[disk_pick].name);
            if (e)
                ksnprintf(said, sizeof said, e == wPrErr ? "That stick can't be written to: look for a little switch on it." : "That stick can't be used (error %d).", e);
            else
                view = SHOW, st.stick[0] = 0;
        }
        break;
    case B_YES: asking = false; put_back(""); break;
    case B_NO: asking = false; break;
    case B_RESTART: NFRestart(); break;
    }
    buttons();
}
static void press(int x, int y, int clicks, int mods)
{
    (void)mods;
    if (asking)
        return;
    if (view == CHOOSE) {
        int i = (y - TOP) / 44;
        if (y >= TOP && i < ndisks)
            disk_pick = i, app_dirty = true;
        return;
    }
    if (y < TOP || y >= H - FOOT)
        return;
    if (x >= 20 && x < LEFT) {
        int i = dtop + (y - TOP) / DROW;
        if (i < ndays && i != dpick) {
            dpick = i, items_old = true, said[0] = 0;
            refresh();
            app_dirty = true;
        }
    } else if (x >= LEFT + 12) {
        int i = top + (y - TOP) / ROW;
        pick = i < nitems ? i : -1;
        said[0] = 0;
        buttons();
        if (pick >= 0 && clicks >= 2)
            look_at();
    }
}
static void scroll(int x, int n)
{
    if (x < LEFT)
        dtop = MAX(MIN(dtop + n, ndays - DROWS), 0);
    else
        top = MAX(MIN(top + n, nitems - ROWS), 0);
    app_dirty = true;
}
static void wheel(int x, int y, int n) { (void)y; scroll(x, n * 3); }
static void key(int ch, int vk, int mods)
{
    (void)vk, (void)mods;
    if (asking) {
        if (ch == 27)
            button(B_NO);
        return;
    }
    if (view == CHOOSE || !nitems)
        return;
    if (ch == 30 || ch == 31) {
        pick = MAX(MIN(pick + (ch == 30 ? -1 : 1), nitems - 1), 0);
        top = MAX(MIN(top, pick), pick - ROWS + 1);
        buttons();
    } else if (ch == 13 || ch == 3) {
        look_at();
    } else if (ch == 8 && folder[0]) {
        up();
    }
}
static void menus(void)
{
    MenuHandle f = GetMenuHandle(129), b = GetMenuHandle(131);
    bool busy = st.state != kSafetyIdle, show = view == SHOW && !asking;
    (show && !busy ? EnableItem : DisableItem)(f, 1);
    (busy ? EnableItem : DisableItem)(f, 2);
    (show && pick >= 0 ? EnableItem : DisableItem)(b, 1);
    (show && pick >= 0 && !busy ? EnableItem : DisableItem)(b, 2);
    (show && ndays && !busy ? EnableItem : DisableItem)(b, 3);
    CheckItem(b, 5, st.automatic);
    CheckItem(b, 6, st.applications);
    (show && !busy ? EnableItem : DisableItem)(b, 8);
}
static void command(int menu, int it)
{
    if (menu == 129) {
        if (it == 1)
            button(B_NOW);
        else if (it == 2)
            button(B_STOP);
        else
            app_quit = true;
    } else if (menu == 131) {
        if (it == 1)
            button(B_LOOK);
        else if (it == 2)
            button(B_BACK);
        else if (it == 3)
            asking = true;
        else if (it == 5 || it == 6)
            NFSafetySet(st.automatic ^ (it == 5), st.applications ^ (it == 6));
        else if (it == 8)
            view = CHOOSE, ndisks = 0;
        refresh();
        buttons();
    }
}
static void resized(void)
{
    dtop = MAX(MIN(dtop, ndays - DROWS), 0);
    top = MAX(MIN(top, nitems - ROWS), 0);
    buttons();
}
static void start(void)
{
    Ptr p = NewPtr(MAXF * (int32_t)sizeof *item);
    if (!p) {
        app_quit = true;
        return;
    }
    item = (NFSafetyItem *)Gn(p, MAXF * sizeof *item);
    st.stick[0] = 0;
    refresh();
    view = st.stick[0] ? SHOW : CHOOSE;
    buttons();
}

int main(void)
{
    static struct app a = {
        .name = "Safety Net", .creator = FOUR_CC('N', 'f', 'S', 'N'), .w = W0, .h = H0, .period = 6, .background = true, .fit = FIT_FLOW, .minw = 600, .minh = 340,
        .start = start, .tick = tick, .draw = draw, .press = press, .key = key, .menus = menus, .command = command, .button = button, .wheel = wheel, .resized = resized,
    };
    return app_run(&a);
}
