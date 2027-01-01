/* Rescue (2.0; docs/RESCUE.md): part of welcome.c, for its painter. Original
 * code and words.
 *
 * Each start leaves a note on the card until the desktop has been up for a
 * while; two notes in a row that nobody took away, or a Shift key, and this
 * comes before anything on the card is opened. It needs the ROM only. */
#include "backup.h"
#include "update.h"
#define NOTE "/boot/ninefold/Starting.txt"
#define WANT "/boot/ninefold/Rescue.txt"
#define ASIDE "/boot/ninefold/settings (set aside).txt"
enum { SETTLED_US = 20000000, TRIES = 2, WAIT_S = 60 };

static bool note_left, asked_for;
static int failed;                              /* starts in a row that didn't come to anything */
static uint64_t note_at;

static void note_gone(void)
{
    if (note_left && !vfs_unlink(NOTE))
        kprintf("rescue: this start went well\n");
    note_left = false;
}
void rescue_alive(void)
{
    if (note_left && timer_us() - note_at > SETTLED_US)
        note_gone();
}
void rescue_leaving(void) { note_gone(); }
void rescue_next_time(void) { vfs_write_file(WANT, "Ninefold shows its Rescue screen at the next start.\n", 52); }

int rescue_note(void)
{
    static const char is[] = "Ninefold " NINEFOLD_VERSION " is starting, time ";
    char t[sizeof is + 8];
    void *was = NULL;
    uint32_t n = 0;
    struct vfs_dirent d;
    failed = 0;
    if (!vfs_read_file(NOTE, &was, &n, 200) && n >= sizeof is && !memcmp(was, is, sizeof is - 1)) {
        int c = ((const char *)was)[sizeof is - 1] - '0';
        failed = c >= 1 && c <= 9 ? c : 0;
    }
    kfree(was);
    asked_for = !vfs_stat(WANT, &d);
    if (asked_for)
        vfs_unlink(WANT);
    ksnprintf(t, sizeof t, "%s%d\n", is, MIN(failed + 1, 9));
    note_left = !vfs_write_file(NOTE, t, (uint32_t)strlen(t));
    note_at = timer_us();
    if (failed)
        kprintf("rescue: %d start(s) before this one didn't finish\n", failed);
    return failed;
}
bool rescue_wanted(void)
{
    asked_for |= em_shift_seen();
    return asked_for || failed >= TRIES;
}

/* ---- the screen ---- */
enum { R_USUAL = 200, R_BACK, R_NET, R_PLAIN, R_MEND, R_DO, R_CANCEL, R_OLDER, R_NEWER, R_OFF };
static struct backup_run *runs;
static int nruns, run_at, chosen, kb;           /* kb: the one the arrow keys are on */
static uint32_t runs_serial;
static char stick[32], trouble[200];
static struct update_status up;
static struct backup_status bk;

static const char *when_said(uint32_t when)
{
    static char t[48];
    static const char *const month[] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
    DateTimeRec d;
    SecondsToDate(when, &d);
    ksnprintf(t, sizeof t, "%d %s %d, %d:%02d", d.day, month[(d.month + 11) % 12], d.year, d.hour, d.minute);
    return t;
}
static bool can(int id)
{
    return id == R_USUAL || id == R_PLAIN || (id == R_BACK && up.previous[0]) || (id == R_NET && nruns) || (id == R_MEND && up.state == UPDATE_FOUND);
}
static void row_icon(int id, int x, int y)      /* 40 across */
{
    static const uint32_t c[5][2] = { { 0x7a56e8, 0x4a26b8 }, { 0x4aa0f0, 0x2560c8 }, { 0x38c0a0, 0x168068 }, { 0xf0a840, 0xd06a20 }, { 0xf0688a, 0xc03060 } };
    int i = id - R_USUAL;
    bool on = can(id);
    box_a(R(x, y, 40, 40), 11, on ? c[i][0] : 0xc8c4d4, on ? c[i][1] : 0xaca6bc, 255);
    fx = x, fy = y, fs = 40;
    const uint32_t w = 0xffffff;
    if (id == R_USUAL) {
        FP(w, w, 48, 36, 48, 92, 96, 64);
    } else if (id == R_BACK) {                  /* an arrow back round */
        for (int a = 0; a < 176; a += 8)
            fl(64 + 28 * cv_cos(a - 120) / 4096, 66 + 28 * cv_sin(a - 120) / 4096, 64 + 28 * cv_cos(a - 112) / 4096, 66 + 28 * cv_sin(a - 112) / 4096, 9, w);
        FP(w, w, 24, 40, 56, 34, 46, 64);
    } else if (id == R_NET) {                   /* a life ring */
        fe(64, 64, 36, 36, w, w), fe(64, 64, 15, 15, on ? 0x26a084 : 0xbab4c8, on ? 0x26a084 : 0xbab4c8);
        for (int k = 0; k < 4; k++) {
            int a = 32 + k * 64;
            fl(64 + 21 * cv_cos(a) / 4096, 64 + 21 * cv_sin(a) / 4096, 64 + 31 * cv_cos(a) / 4096, 64 + 31 * cv_sin(a) / 4096, 10, on ? 0xe05058 : 0xaca6bc);
        }
    } else if (id == R_PLAIN) {                 /* three sliders */
        for (int k = 0; k < 3; k++) {
            static const int8_t at[] = { 50, 80, 62 };
            fl(32, 42 + k * 22, 96, 42 + k * 22, 6, w), fe(at[k], 42 + k * 22, 9, 9, w, w);
        }
    } else {                                    /* a plaster */
        fl(44, 84, 84, 44, 32, w), fe(64, 64, 4, 4, 0xe08aa0, 0xe08aa0), fe(56, 72, 4, 4, 0xe08aa0, 0xe08aa0), fe(72, 56, 4, 4, 0xe08aa0, 0xe08aa0);
    }
}
static void menu_paint(int left)
{
    char t[260];
    page_begin(620, 480, MAX((H - 480) / 2 + 24, 96));
    int x = card.x + 30, y = card.y + 44;
    cv_font(kFontSans, 24, 1);
    cv_text(x, y, failed >= TRIES ? "Let's get you going again" : "Rescue", INK);
    cv_font(kFontSans, 14, 0);
    cv_text(x, y + 26, trouble[0] ? trouble : failed >= TRIES ? "The last starts didn't finish. What would you like to do?" : "Ways to put this computer right. None of them touches your documents.", trouble[0] ? BAD : SOFT);
    for (int i = 0; i < 5; i++) {
        int id = R_USUAL + i;
        rect_t r = R(card.x + 18, card.y + 88 + i * 62, card.w - 36, 58);
        bool on = can(id);
        if (on && (over == id || kb == i))
            box_a(r, 12, 0xe8e0ff, 0xdcd0fc, 255);
        row_icon(id, r.x + 12, r.y + 9);
        const char *a, *b = t;
        switch (id) {
        case R_USUAL: a = "Start as usual", b = "Try again, as things are."; break;
        case R_BACK:
            a = "Go back a version";
            if (on)
                ksnprintf(t, sizeof t, "To Ninefold %s, which is still on the card. You can come back to %s later.", up.previous, NINEFOLD_VERSION);
            else
                b = up.state == UPDATE_LOOKING || up.state == UPDATE_IDLE ? "Looking..." : "There is no earlier version on the card.";
            break;
        case R_NET:
            a = "Put things back from Safety Net";
            if (on)
                ksnprintf(t, sizeof t, "Your files and settings as they were. The newest backup is from %s.", when_said(runs[0].when));
            else
                b = bk.stick[0] ? "Looking..." : "Plug in your Safety Net stick.";
            break;
        case R_PLAIN: a = "Start with plain settings", b = "The look and the rest as new. Your name, password and Wi-Fi stay."; break;
        default:
            a = "Mend Ninefold";
            if (on)
                ksnprintf(t, sizeof t, "Put Ninefold %s on again, from %s.", up.version, up.where);
            else
                b = up.state == UPDATE_LOOKING ? "Looking..." : "Plug in a USB stick with a Ninefold update on it.";
        }
        cv_font(kFontSans, 14, 1);
        cv_text(r.x + 66, r.y + 25, a, on ? INK : 0x9c96ac);
        cv_font(kFontSans, 12, 0);
        cv_text(r.x + 66, r.y + 43, b, on ? SOFT : 0x9c96ac);
        if (on)
            spot_add(r, id);
    }
    button(card.x + 30, card.y + card.h - 52, 120, "Shut Down", R_OFF, false);
    cv_font(kFontSans, 12, 0);
    if (left >= 0) {
        ksnprintf(t, sizeof t, "Starts as usual in %d second%s", left, left == 1 ? "" : "s");
        cv_text(card.x + card.w - 30 - cv_width(t), card.y + card.h - 30, t, SOFT);
    } else {
        cv_text(card.x + card.w - 30 - cv_width("Arrows choose, Return goes on"), card.y + card.h - 30, "Arrows choose, Return goes on", SOFT);
    }
}
static void ask_paint(void)
{
    char t[200];
    const char *head, *l1, *l2, *l3 = "", *go;
    page_begin(620, 300, MAX((H - 300) / 2 + 24, 96));
    switch (chosen) {
    case R_BACK:
        ksnprintf(t, sizeof t, "Go back to Ninefold %s?", up.previous);
        head = t, go = "Go Back";
        l1 = "The system and its programs will be as they were before the last update.";
        l2 = "Your documents and settings stay as they are. The newer version is";
        l3 = "kept, and Software Update in the Indigo Menu returns to it.";
        break;
    case R_NET:
        head = "Put everything back?", go = "Put It Back";
        l1 = "Files that are missing come back. Where a file has changed since, the";
        l2 = "newer one stays beside it, named \"(replaced)\". Your settings will be";
        l3 = "the ones from then.";
        break;
    case R_PLAIN:
        head = "Start with plain settings?", go = "Start";
        l1 = "The look, sounds, desktop and so on will be as on the first day.";
        l2 = "Your old settings are kept in the ninefold folder, as \"settings (set aside)\".";
        break;
    default:
        ksnprintf(t, sizeof t, "Put Ninefold %s on again?", up.version);
        head = t, go = "Mend It";
        l1 = "Every part of the system that isn't as it should be is replaced.";
        l2 = "Your documents and settings stay as they are.";
    }
    int x = card.x + 100, y = card.y + 50;
    row_icon(chosen, card.x + 34, card.y + 30);
    cv_font(kFontSans, 24, 1);
    cv_text(x, y + 8, head, INK);
    cv_font(kFontSans, 14, 0);
    cv_text(x, y + 44, l1, SOFT), cv_text(x, y + 64, l2, SOFT), cv_text(x, y + 84, l3, SOFT);
    if (chosen == R_NET) {
        ksnprintf(t, sizeof t, "As on %s", when_said(runs[run_at].when));
        cv_font(kFontSans, 14, 1);
        cv_text(x, y + 120, t, INK);
        if (run_at + 1 < nruns)
            button(x, y + 136, 90, "Earlier", R_OLDER, false);
        if (run_at)
            button(x + 100, y + 136, 90, "Later", R_NEWER, false);
    }
    button(card.x + card.w - 290, card.y + card.h - 54, 120, "Not Now", R_CANCEL, false);
    button(card.x + card.w - 160, card.y + card.h - 54, 130, go, R_DO, true);
}
static void busy_paint(const char *what, const char *more, int k, int n)
{
    page_begin(620, 200, MAX((H - 200) / 2 + 24, 96));
    cv_font(kFontSans, 24, 1);
    cv_text(card.x + 40, card.y + 60, what, INK);
    cv_font(kFontSans, 14, 0);
    cv_text(card.x + 40, card.y + 90, more, SOFT);
    rect_t r = R(card.x + 40, card.y + 124, card.w - 80, 14);
    box_a(r, 7, 0xc8c0e4, 0xd8d0f0, 255);
    if (n > 0)
        box_a(R(r.x, r.y, MAX((int)((int64_t)r.w * MIN(k, n) / n), 14), r.h), 7, 0x8a68f4, 0x4a26b8, 255);
}
static void show_page(void) { copy_rect(R(0, 0, W, H)); }

static bool plain_settings(void)
{
    static const char *const stay[] = { "user.", "login", "welcome", "wifi.", "net.", "clock.", "keyboard.", "safety.", "weather." };
    void *b = NULL;
    uint32_t n = 0;
    if (vfs_read_file(SETTINGS_PATH, &b, &n, 65536))
        return true;                            /* there are none */
    bool ok = !vfs_write_file(ASIDE, b, n);
    kfree(b);
    if (!ok)
        return false;
    settings_only(stay, (int)ARRAY_SIZE(stay));
    return !settings_save();
}

/* True: done (*out says what is next); false: back to the menu. */
static bool do_it(enum rescue_said *out)
{
    uint64_t now;
    trouble[0] = 0;
    if (chosen == R_BACK) {
        *out = RESCUE_BACK;
        return true;
    }
    if (chosen == R_PLAIN) {
        *out = RESCUE_RESTART;
        if (plain_settings())
            return true;
        ksnprintf(trouble, sizeof trouble, "The card can't be written to, so the settings are as they were.");
        return false;
    }
    if (chosen == R_NET) {
        int r = backup_put_back(runs[run_at].name, "");
        if (r) {
            ksnprintf(trouble, sizeof trouble, r == E_BUSY ? "Safety Net is busy. Try again in a moment." : "That backup can't be used: %s.", vfs_strerror(r));
            return false;
        }
        do {
            char t[80];
            now = timer_us();
            backup_get_status(&bk);
            ksnprintf(t, sizeof t, "%u file%s so far. Please leave the stick in.", bk.files, bk.files == 1 ? "" : "s");
            busy_paint("Putting things back...", t, (int)(now / 20000 % 100), 100);
            show_page(), ed_step(now), rest(now);
        } while (bk.state == BACKUP_RESTORING);
        if (bk.note[0]) {
            ksnprintf(trouble, sizeof trouble, "%s", bk.note);
            return false;
        }
        *out = RESCUE_RESTART;
        return true;
    }
    update_prepare();
    do {
        now = timer_us();
        update_get_status(&up);
        busy_paint("Checking every part...", "This takes a minute or two.", (int)up.done, (int)up.total);
        show_page(), ed_step(now), rest(now);
    } while (up.state == UPDATE_PREPARING);
    if (up.state != UPDATE_READY) {
        ksnprintf(trouble, sizeof trouble, "%s", up.error[0] ? up.error : "It couldn't be prepared.");
        update_look();
        return false;
    }
    *out = RESCUE_INSTALL;
    return true;
}

static bool look_again(void)                    /* at the disks; true if something is new */
{
    static uint32_t disks = ~0u;
    static enum update_state was;
    static char had[16];
    struct backup_status b;
    bool news = false;
    if (disks != vfs_generation() && up.state != UPDATE_LOOKING)
        disks = vfs_generation(), update_look();
    update_get_status(&up);
    if (up.state != was || strcmp(had, up.previous))
        was = up.state, ksnprintf(had, sizeof had, "%s", up.previous), news = true;
    backup_get_status(&b);
    if (strcmp(b.stick, stick) || (b.stick[0] && b.state == BACKUP_IDLE && (b.serial != runs_serial || !nruns) && timer_us() / 1000000 % 2)) {
        int n = b.stick[0] ? backup_runs(runs, 200) : 0;
        if (n != E_BUSY) {
            news |= strcmp(b.stick, stick) || MAX(n, 0) != nruns;
            nruns = MAX(n, 0), run_at = 0, runs_serial = b.serial;
            ksnprintf(stick, sizeof stick, "%s", b.stick);
        }
    }
    bk = b;
    return news;
}

enum rescue_said rescue_run(void)
{
    enum rescue_said said = RESCUE_GO;
    runs = kzalloc(200 * sizeof *runs);
    uint32_t *keep = before;                    /* the start-up screen: for the login after this */
    before = NULL;
    if (!runs || !take_screen()) {
        kfree(runs);
        before = keep;
        return said;
    }
    if (keep)
        memcpy(shown, keep, bytes);
    kprintf("rescue: the screen (%s)\n", failed >= TRIES ? "starts that didn't finish" : "asked for");
    backup_options(false, false);               /* no backup of its own accord now */
    cv_use(&art);
    for (int y = 0; y < H; y++) {
        uint32_t c = y < H * 2 / 3 ? cv_mix(0x1a1048, 0x4a2c96, y * 384 / H) : cv_mix(0x4a2c96, 0x9a5cb8, (y - H * 2 / 3) * 768 / H);
        for (int x = 0; x < W; x++)
            sky[y * W + x] = __builtin_bswap32(c);
    }
    for (int i = 0; i < 70; i++)
        sky[cv_rand(H * 3 / 5) * W + cv_rand(W)] = __builtin_bswap32(cv_mix(0x8070c0, 0xffffff, cv_rand(256)));
    bool paint = true, ask = false, first = true, touched = failed < TRIES;
    bool moved = false;
    Point m0 = em_mouse();
    int left = WAIT_S;
    uint64_t t0 = timer_us();
    chosen = 0, kb = 0, over = 0, trouble[0] = 0;
    memset(&ed.was, 0, sizeof ed.was);
    look_again();
    for (bool over_with = false; !over_with;) {
        uint64_t now = timer_us();
        struct key k;
        int id = 0;
        Point m = em_mouse();
        moved |= m.h != m0.h || m.v != m0.v;
        touched |= moved;
        int o = moved ? spot_at(m.h, m.v) : 0;
        if (o != over)
            over = o, paint = true;
        while (!id && next_key(&k)) {
            paint = touched = true;
            if (k.click) {
                id = spot_at(k.x, k.y);
            } else if (ask) {
                id = k.ch == '\r' || k.ch == 3 ? R_DO : k.ch == 27 ? R_CANCEL : k.ch == 0x1c ? R_OLDER : k.ch == 0x1d ? R_NEWER : 0;
            } else if (k.ch == '\r' || k.ch == 3) {
                id = R_USUAL + kb;
            } else if (k.ch == 27) {
                id = R_USUAL;
            } else if (k.ch == 0x1e || k.ch == 0x1f || k.ch == '\t') {
                int step = k.ch == 0x1e ? 4 : 1;
                do
                    kb = (kb + step) % 5;
                while (!can(R_USUAL + kb));
            }
        }
        if (look_again())
            paint = true;
        int l = touched ? -1 : WAIT_S - (int)((now - t0) / 1000000);
        if (l != left)
            left = l, paint = true;
        if (!touched && left <= 0)
            id = R_USUAL;
        if (!can(R_USUAL + kb))
            kb = 0;
        if (ask && !can(chosen))                /* the stick was pulled out */
            ask = false, paint = true;
        if (!ask && id >= R_USUAL && id <= R_MEND && can(id)) {
            chosen = id;
            if (id == R_USUAL)
                over_with = true;
            else
                ask = paint = true, run_at = 0;
        } else if (id == R_OFF && !ask) {
            said = RESCUE_OFF, over_with = true;
        } else if (ask && id == R_CANCEL) {
            ask = false, paint = true;
        } else if (ask && chosen == R_NET && (id == R_OLDER || id == R_NEWER)) {
            run_at = MIN(MAX(run_at + (id == R_OLDER ? 1 : -1), 0), nruns - 1), paint = true;
        } else if (ask && id == R_DO) {
            over_with = do_it(&said);
            ask = false, paint = true;
        }
        if (paint && !over_with) {
            if (ask)
                ask_paint();
            else
                menu_paint(left);
            if (first) {
                cross(400);
                ed.ms = 0, ed.pose = PET_SIT, ed.flip = true;
            } else {
                show_page();
            }
            first = paint = false;
            ed.x = card.x + card.w - 90, ed.y = card.y + 2;
        }
        ed_step(now);
        rest(now);
    }
    SetPort(their_port);
    if (said == RESCUE_GO || said == RESCUE_RESTART) {
        backup_options(strcmp(settings_get("safety.auto", "on"), "off"), false);
        before = kmalloc(bytes);
        if (before)
            memcpy(before, shown, bytes);
    }
    if (said != RESCUE_GO)
        note_gone();
    else
        note_at = timer_us();
    bool go = said == RESCUE_GO;
    if (go)
        gfx_hold(true);
    give_back();
    kfree(keep);
    kfree(runs);
    runs = NULL;
    return said;
}
