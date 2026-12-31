/*
 * Corner Shop - games, applications and new versions of them, from the
 * Internet (1.2; original code; docs/SHOP.md). It reads the shelf's list
 * (shelf.h) over a secure connection, shows what there is, and fetches a
 * package, checks it against the list and has the system install it, as the
 * Installer does. A new Ninefold goes to Software Update.
 *
 * The shelf is the folder `shop` of the project's own public repository:
 * nothing is sent there but the names of the files asked for.
 */
#define be32 crypto_be32                /* (the Toolbox has one too) */
#include "src/net/crypto.c"             /* SHA-256 */
#undef be32
#include "apps/common/app.h"
#include "apps/browser/core.c"
#include "apps/browser/cookies.c"
#define BROWSER_AGENT "Ninefold Corner Shop/1.0"
#ifdef SHOP_PRETEND                     /* tests/pretend/shelf.h: the shelf is a folder of the disk, for a machine without a network */
#include "tests/pretend/shelf.h"
#else
#include "apps/browser/fetch.h"
#endif
#include "shelf.h"
#pragma clang diagnostic ignored "-Wunused-function"

static int64_t fetch_now(void) { return (int64_t)NFClockNow() - 2082844800; }

/* If there are several, the list with the highest number is the shop. */
static const char *const places[] = {
    "https://raw.githubusercontent.com/acorncomputervideos-ux/ninefold-shop/main/",
};
enum { PLACES = 1 };

enum { W0 = 760, H0 = 520, SIDE = 156, TOP = 84, FOOT = 40, ROW = 66, X0 = SIDE + 1 };
#define W (app->w)                      /* as the window is now (1.6) */
#define H (app->h)
#define CW (W - X0)
#define VIEW (H - TOP - FOOT)
#define ROWS (VIEW / ROW)
enum { B_BACK = 1, B_STOP, B_AGAIN, B_ALL, B_MAIN, B_ROW = 100 };
enum { Q_NONE, Q_WAITS, Q_FETCH, Q_CHECK, Q_PUT, Q_DONE, Q_WRONG };

static struct shelf shop, coming;
static char base[200];                  /* where the shop's files are */
static bool open_shop, old_list;        /* there is a list; it is from last time */
static char trouble[240], ninefold[16];

static struct { char have[16]; bool there; uint8_t q; char why[160]; } st[64];
static int32_t sheet, picture;          /* pictures; 0: none */
static int picture_of = -1, sheet_n;    /* sheet_n: the icons on the sheet */

static char shelves[12][20];
static int nshelves, cur;               /* 0: everything; the last: updates */
static int rows[64], nrows, top, shown = -1;    /* shown: the item whose page it is */

/* ---- what is on the disk ---- */
static bool spec_of(const char *path, FSSpec *s)        /* from the top of the start-up disk */
{
    char p[260];
    ksnprintf(p, sizeof p, "/boot/%s", path);
    return !NFPathToSpec(p, s);
}

/* The version a program says it is: its 'vers' 1. */
static uint32_t be(const uint8_t *p, int n) { uint32_t v = 0; while (n--) v = v << 8 | *p++; return v; }
static bool part(int16_t ref, uint32_t at, void *to, int32_t n) { return !SetFPos(ref, fsFromStart, (int32_t)at) && !FSRead(ref, &n, to); }
static void own_version(const FSSpec *s, char out[16])
{
    static uint8_t map[32 * 1024];
    uint8_t h[16], v[64];
    int16_t ref;
    out[0] = 0;
    if (FSpOpenRF(s, fsRdPerm, &ref))
        return;
    if (part(ref, 0, h, 16)) {
        uint32_t data = be(h, 4), at = be(h + 4, 4), len = be(h + 12, 4);
        if (len >= 30 && len <= sizeof map && part(ref, at, map, (int32_t)len)) {
            uint32_t types = be(map + 24, 2);
            int n = types + 2 <= len ? (int)be(map + types, 2) + 1 : 0;
            for (int i = 0; i < n && types + 10 + (uint32_t)i * 8 <= len; i++) {
                const uint8_t *t = map + types + 2 + i * 8;
                uint32_t refs = types + be(t + 6, 2);
                if (be(t, 4) != FOUR_CC('v', 'e', 'r', 's') || refs + 12 > len)
                    continue;
                int32_t k = sizeof v;
                if (!SetFPos(ref, fsFromStart, (int32_t)(data + be(map + refs + 5, 3) + 4)))
                    FSRead(ref, &k, v);
                if (k > 7) {
                    int m = MIN(MIN((int)v[6], 15), (int)k - 7);
                    memcpy(out, v + 7, (size_t)m);
                    out[m] = 0;
                }
                break;
            }
        }
    }
    FSClose(ref);
}

static bool newer(int i) { return shelf_compare(shop.item[i].version, shop.item[i].system ? ninefold : st[i].have) > 0 && (shop.item[i].system || st[i].there); }
static bool too_new(int i) { return !shop.item[i].system && shelf_compare(shop.item[i].needs, ninefold) > 0; }
/* This program can't change places with itself while it runs: the Installer does that one. */
static bool is_me(int i) { return !strcmp(shop.item[i].name, "Corner Shop"); }
static int updates(void)
{
    int n = 0;
    for (int i = 0; i < shop.n; i++)
        n += newer(i);
    return n;
}

static void look_at_disk(void)
{
    static NFPackageInfo p;
    FSSpec s;
    for (int i = 0; i < shop.n; i++) {
        st[i].have[0] = 0;
        st[i].there = shop.item[i].opens[0] && spec_of(shop.item[i].opens, &s);
        if (st[i].there)
            own_version(&s, st[i].have);
    }
    for (int16_t k = 0; !NFPackageInstalled(k, &p); k++)
        for (int i = 0; i < shop.n; i++)
            if (!strcmp(p.name, shop.item[i].name) && st[i].there && shelf_compare(p.version, st[i].have) > 0)
                ksnprintf(st[i].have, sizeof st[i].have, "%s", p.version);
}

/* ---- what is shown ---- */
static const char *word(int i)          /* on an item's button */
{
    return newer(i) ? "Update" : shop.item[i].system ? "" : st[i].there ? "Open" : "Get";
}
static void add_main(int id, int i, int x, int y)
{
    int q = st[i].q;
    if (q == Q_WAITS || q == Q_FETCH) {
        app_add_button(id, B_PUSH, x, y, 76, 24, "Stop");
    } else if (q == Q_CHECK || q == Q_PUT || !word(i)[0]) {
        return;
    } else {
        app_add_button(id, B_PUSH, x, y, 76, 24, word(i));
        app_button(id)->off = too_new(i) && word(i)[0] != 'O';
    }
}

static void layout(void)
{
    app_nbuttons = 0;
    app_down = -1;
    app_dirty = true;
    nrows = 0;
    for (int i = 0; i < shop.n; i++)
        if (!cur ? !shop.item[i].system || newer(i) : cur == nshelves - 1 ? newer(i) || (st[i].q == Q_DONE) : !strcmp(shop.item[i].shelf, shelves[cur]))
            rows[nrows++] = i;
    top = MAX(MIN(top, nrows - ROWS), 0);
    if (!open_shop) {
        if (trouble[0])
            app_add_button(B_AGAIN, B_PUSH, X0 + CW / 2 - 50, TOP + 230, 100, 24, "Try Again");
        return;
    }
    if (shown >= 0) {
        app_add_button(B_BACK, B_PUSH, X0 + 16, TOP + 12, 70, 24, "Back");
        add_main(B_MAIN, shown, W - 96, TOP + 58);
        return;
    }
    for (int k = top; k < nrows && k < top + ROWS; k++)
        add_main(B_ROW + rows[k], rows[k], W - 108, TOP + (k - top) * ROW + 14);
    if (cur == nshelves - 1 && updates() > 1)
        app_add_button(B_ALL, B_PUSH, W - 116, H - 32, 100, 24, "Update All");
}

static void go_shelf(int k)
{
    cur = MIN(MAX(k, 0), nshelves - 1);
    top = 0;
    shown = -1;
    layout();
}

/* A new list has come: what it says of shelves and disk. */
static void stock(void)
{
    char was[20];
    ksnprintf(was, sizeof was, "%s", nshelves ? shelves[cur] : "");
    nshelves = 1;
    ksnprintf(shelves[0], 20, "Everything");
    for (int i = 0; i < shop.n; i++) {
        int k = 1;
        while (k < nshelves && strcmp(shelves[k], shop.item[i].shelf))
            k++;
        if (k == nshelves && k < 10 && !shop.item[i].system)
            ksnprintf(shelves[nshelves++], 20, "%s", shop.item[i].shelf);
    }
    ksnprintf(shelves[nshelves++], 20, "Updates");
    cur = 0;
    for (int k = 0; k < nshelves; k++)
        if (!strcmp(was, shelves[k]))
            cur = k;
    shown = -1;
    memset(st, 0, sizeof st);
    look_at_disk();
    open_shop = shop.n > 0;
    layout();
}

/* ---- small things from the shelf: the list, the sheet, a picture ---- */
enum { S_IDLE, S_LIST, S_SHEET, S_PICTURE };
static struct fetch small, big;
static char small_buf[2 << 20];
static int small_n, asking, place, best;
static char list_text[256 * 1024];      /* the best so far */

static bool small_headed(struct fetch *f) { return f->h.status == 200 && f->h.length < (long)sizeof small_buf; }
static bool small_take(struct fetch *f, const char *d, int n)
{
    (void)f;
    if (small_n + n >= (int)sizeof small_buf)
        return false;
    memcpy(small_buf + small_n, d, (size_t)n);
    small_n += n;
    return true;
}
static void ask(int what, const char *from, const char *file)
{
    char url[320];
    asking = what;
    small_n = 0;
    small.headed = small_headed;
    small.take = small_take;
    ksnprintf(url, sizeof url, "%s%s", from, file);
    fetch_ready(&small, url, NULL, "*/*");
    small.fresh = what == S_LIST;
    fetch_ask(&small);
}
static void ask_picture(void)
{
    if (shown < 0 || picture_of == shown || !shop.item[shown].picture[0] || asking || old_list)
        return;
    char f[100];
    if (picture)
        NFClosePicture(picture);
    picture = 0;
    picture_of = shown;
    ksnprintf(f, sizeof f, "files/%s", shop.item[shown].picture);
    ask(S_PICTURE, base, f);
}

static void begin_list(void)
{
    trouble[0] = 0;
    place = 0;
    best = -1;
    ask(S_LIST, places[0], "catalogue.txt");
    layout();
}

static void list_over(void)             /* every place has been asked */
{
    if (best >= 0) {
        shelf_read(&shop, list_text);
        ksnprintf(base, sizeof base, "%s", places[best]);
        old_list = false;
        app_save("Corner Shop Shelf", list_text, (int32_t)strlen(list_text));
        stock();
        if (sheet)
            NFClosePicture(sheet);
        sheet = 0;
        picture_of = -1;
        if (shop.sheet[0]) {
            char f[100];
            ksnprintf(f, sizeof f, "files/%s", shop.sheet);
            ask(S_SHEET, base, f);
        }
        return;
    }
    NetInfo net;
    NetGetInfo(&net);
    if (!net.ready)
        ksnprintf(trouble, sizeof trouble, "This computer isn't on a network. Choose Settings, then Network or Wi-Fi, in the Indigo menu, then try again.");
    else
        ksnprintf(trouble, sizeof trouble, "%s", small.why[0] ? small.why : "The shelf's list couldn't be read. It may have been made for a newer shop.");
    int32_t n = app_load("Corner Shop Shelf", list_text, sizeof list_text - 1);
    if (!open_shop && n > 0) {          /* last time's, to look at */
        list_text[n] = 0;
        if (shelf_read(&shop, list_text)) {
            old_list = true;
            stock();
        }
    }
    layout();
}

static void small_step(void)
{
    if (!asking)
        return;
    if (F_BUSY(&small)) {
        fetch_step(&small);
        if (F_BUSY(&small))
            return;
    }
    int was = asking;
    bool ok = small.state == F_DONE && !small.cut && small_n;
    small_buf[small_n] = 0;
    asking = S_IDLE;
    app_dirty = true;
    if (was == S_LIST) {
        if (ok && small_n < (int)sizeof list_text && shelf_read(&coming, small_buf) && coming.n && (best < 0 || coming.issue > shop.issue)) {
            best = place;
            shop.issue = coming.issue;          /* (the rest is read again when all have answered) */
            memcpy(list_text, small_buf, (size_t)small_n + 1);
        }
        if (++place < PLACES)
            ask(S_LIST, places[place], "catalogue.txt");
        else
            list_over();
    } else if (ok) {
        NFPictureInfo info;
        int32_t r = NFOpenPictureData(small_buf, small_n, &info);
        if (r > 0 && was == S_SHEET && info.width != 64)
            NFClosePicture(r);
        else if (r > 0)
            *(was == S_SHEET ? &sheet : &picture) = r;
        if (r > 0 && was == S_SHEET)
            sheet_n = info.height / 64;
    }
    ask_picture();
}

/* ---- fetching a package ---- */
#define ARRIVING "ninefold/Corner Shop/arriving.nfapp"
static int getting = -1, store = -1;    /* the item on its way */
static bool made;                       /* the file has its room */
static struct sha2 sum;
static char load[256 * 1024];
static int nload;
static uint32_t written;
static FSSpec parcel;
static char parcel_path[200];
static int32_t put_done, put_all;

static void over(int i, int q, const char *why)
{
    st[i].q = (uint8_t)q;
    ksnprintf(st[i].why, sizeof st[i].why, "%s", why);
    layout();
}
/* The one on its way is not wanted any more, or went wrong. */
static void drop(int q, const char *why)
{
    int i = getting;
    getting = -1;
    fetch_stop(&big);
    if (store >= 0)
        NFStoreClose(store);
    store = -1;
    FSpDelete(&parcel);
    over(i, q, why);
    if (q == Q_WRONG)
        SysBeep(10);
}

static bool big_headed(struct fetch *f) { return f->h.status == 200 && !f->h.chunked && f->h.length == (long)shop.item[getting].size; }
static bool big_take(struct fetch *f, const char *d, int n)
{
    (void)f;
    if (nload + n > (int)sizeof load)
        return false;                   /* (never: big_step leaves room for all that one step can bring) */
    memcpy(load + nload, d, (size_t)n);
    nload += n;
    sha2_add(&sum, d, (size_t)n);
    return true;
}

static void begin(int i)
{
    const struct shelf_item *k = &shop.item[i];
    char url[320];
    getting = i;
    st[i].q = Q_FETCH;
    if (k->system)
        ksnprintf(parcel_path, sizeof parcel_path, "/boot/Downloads/Ninefold-%s-Update.zip", k->version);
    else if (is_me(i))
        ksnprintf(parcel_path, sizeof parcel_path, "/boot/Downloads/Corner Shop %s.nfapp", k->version);
    else
        ksnprintf(parcel_path, sizeof parcel_path, "/boot/" ARRIVING);
    if (!NFPathToSpec(parcel_path, &parcel))
        FSpDelete(&parcel);
    store = -1;
    if (NFStoreRoom("/boot") < (int64_t)k->size * 3 + (1 << 20)) {      /* the package, what is unpacked, and what was there */
        drop(Q_WRONG, "There isn't enough room on the start-up disk.");
        return;
    }
    store = NFStoreNew();
    if (store < 0 || NFStoreAddFile(store, parcel_path, k->size, true) < 0 || NFStorePrepare(store, true, 1)) {
        drop(Q_WRONG, "The disk wouldn't take the file.");
        return;
    }
    made = false;
    nload = 0;
    written = 0;
    sha2_init(&sum, 256);
    big.headed = big_headed;
    big.take = big_take;
    ksnprintf(url, sizeof url, "%sfiles/%s", base, k->file);
    fetch_ready(&big, url, NULL, "*/*");
    fetch_ask(&big);
    layout();
}

static void arrived(void)               /* all of it is on the disk */
{
    static NFPackageInfo p;
    const struct shelf_item *k = &shop.item[getting];
    uint8_t d[32];
    char why[160] = "";
    NFStoreClose(store);
    store = -1;
    sha2_end(&sum, d);
    if (memcmp(d, k->sum, 32) || NFPathToSpec(parcel_path, &parcel)) {
        drop(Q_WRONG, "It was damaged on the way. Try again.");
        return;
    }
    if (k->system || is_me(getting)) {  /* Software Update, or the Installer, does the rest */
        int i = getting;
        getting = -1;
        app_quit = is_me(i);
        over(i, Q_DONE, "");
        NFOpenInFinder(&parcel);
        return;
    }
    if (NFPackageLook(&parcel, &p, why)) {
        drop(Q_WRONG, why);
        return;
    }
    if (strcmp(p.name, k->name) || strcmp(p.version, k->version)) {
        drop(Q_WRONG, "It isn't what the list says it is.");
        return;
    }
    OSErr e = NFPackageInstall(&parcel);
    if (e == fBsyErr)
        return;                         /* the Installer is at work: ask again */
    if (e) {
        drop(Q_WRONG, "It couldn't be installed.");
        return;
    }
    st[getting].q = Q_PUT;
    put_done = put_all = 0;
    layout();
}

static void big_step(void)
{
    if (getting < 0) {
        int next = -1;                  /* Ninefold itself and this program last: they call others up */
        for (int i = 0; i < shop.n; i++)
            if (st[i].q == Q_WAITS && (next < 0 || ((shop.item[next].system || is_me(next)) && !shop.item[i].system)))
                next = i;
        if (next >= 0)
            begin(next);
        return;
    }
    const struct shelf_item *k = &shop.item[getting];
    app_dirty = true;
    if (st[getting].q == Q_PUT) {
        OSErr e;
        char why[160];
        if (NFPackageStatus(&put_done, &put_all, &e, why))
            return;
        if (e) {
            drop(Q_WRONG, why[0] ? why : "It couldn't be installed.");
            return;
        }
        drop(Q_DONE, "");
        look_at_disk();
        layout();
        return;
    }
    if (st[getting].q == Q_CHECK) {
        if (store < 0) {
            arrived();                  /* (it waits for the Installer) */
            return;
        }
    }
    NFStoreResult r;
    while (NFStoreDone(store, &r, NULL, 0)) {
        if (r.error) {
            drop(Q_WRONG, "The disk wouldn't take the file.");
            return;
        }
        if (r.op == kStorePrepare)
            made = true;
        else
            written += (uint32_t)r.tag;
    }
    if (st[getting].q == Q_CHECK) {
        if (written == k->size)
            arrived();
        return;
    }
    if (made && nload) {
        int e = NFStoreWrite(store, (int64_t)big.got - nload, load, nload, NULL, nload);
        if (e && e != E_AGAIN) {
            drop(Q_WRONG, "The disk wouldn't take the file.");
            return;
        }
        if (!e)
            nload = 0;
    }
    if (F_BUSY(&big) && nload <= (int)sizeof load - 17 * 8192 - FETCH_HEAD_MAX)
        fetch_step(&big);
    if (F_BUSY(&big) || nload)
        return;
    if (big.state == F_FAILED)
        drop(Q_WRONG, big.why);
    else if (big.state != F_DONE)
        drop(Q_WRONG, "The shelf didn't have it as the list says. Choose Look Again in the Shop menu.");
    else if (big.cut || big.got != k->size)
        drop(Q_WRONG, "The connection broke before all of it had come. Try again.");
    else
        over(getting, Q_CHECK, "");
}

/* ---- drawing ---- */
static int wrapped(int x, int y, int w, int most, int step, const char *s, uint32_t c)         /* the y after it */
{
    while (*s && most--) {
        int n = 0, good = 0;
        while (s[n] && s[n] != '\n') {
            n++;
            if (TextWidth(s, 0, (int16_t)n) > w)
                break;
            if (!s[n] || s[n] == ' ' || s[n] == '\n')
                good = n;
        }
        if (!good)
            good = n;
        char t[200];
        int k = MIN(good, (int)sizeof t - 1);
        memcpy(t, s, (size_t)k);
        t[k] = 0;
        cv_text(x, y, t, c);
        y += step;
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
static void size_words(char *out, size_t cap, uint32_t bytes)
{
    uint32_t kb = (bytes + 1023) / 1024;
    if (kb < 1000)
        ksnprintf(out, cap, "%d KB", (int)kb);
    else
        ksnprintf(out, cap, "%d.%d MB", (int)(kb / 1024), (int)(kb % 1024 * 10 / 1024));
}

static void icon(int i, int x, int y, int size)
{
    int at = shop.item[i].icon;
    if (sheet && at >= 0 && at < sheet_n) {             /* the whole sheet at this scale, and the one place of it */
        if (!NFShowPictureOver(sheet, 0, size, size * sheet_n, 0, size * at, size, size, cv_px + y * cv->w + x, cv->w))
            return;
    }
    cv_box(x + 4, y + 4, size - 8, size - 8, 8, 0xc8ccd8, 0xa8aec0);
    cv_font(kFontSans, 18, bold);
    char t[2] = { shop.item[i].name[0], 0 };
    cv_centre(x + size / 2, y + size / 2 + 6, t, 0xffffff);
}

static void front(void)                 /* the shop and its street (front.py): 256 colours, then the pixels */
{
    static Handle h;
    if (!h && (h = GetResource(FOUR_CC('N', 'f', 'P', 'i'), 128)) != 0)
        HLock(h);
    if (!h || GetHandleSize(h) < 768 + W0 * TOP) {
        cv_rect(0, 0, W, TOP, 0x40306c);
        return;
    }
    const uint8_t *p = Gn(rd32(h), 768 + W0 * TOP), *px = p + 768;
    uint32_t colour[256];
    for (int i = 0; i < 256; i++)
        colour[i] = __builtin_bswap32((uint32_t)p[i * 3] << 16 | (uint32_t)p[i * 3 + 1] << 8 | p[i * 3 + 2]);
    for (int y = 0; y < TOP; y++, px += W0)     /* the street goes on for as long as the window does */
        for (int x = 0; x < W; x++)
            cv_px[y * cv->w + x] = colour[px[x % (2 * W0) < W0 ? x % W0 : W0 - 1 - x % W0]];
}

static void side(void)
{
    char s[32];
    int nu = open_shop ? updates() : 0;
    cv_rect(0, TOP, SIDE, H - TOP, 0xe8e8f0);
    cv_rect(SIDE, TOP, 1, H - TOP, 0xa8a8b4);
    for (int k = 0; k < nshelves; k++) {
        int y = TOP + 12 + k * 30 + (k == nshelves - 1 ? 14 : 0);
        bool on = k == cur;
        if (on)
            cv_box(8, y, SIDE - 16, 26, 6, 0x5a50c8, 0x40369e);
        cv_font(kFontSans, 12, on ? bold : 0);
        cv_text(20, y + 17, shelves[k], on ? 0xffffff : 0x2a2a34);
        if (k == nshelves - 1 && nu) {
            ksnprintf(s, sizeof s, "%d", nu);
            cv_box(SIDE - 42, y + 4, 26, 18, 9, 0xf0503c, 0xc83020);
            cv_font(kFontSans, 12, bold);
            cv_centre(SIDE - 29, y + 17, s, 0xffffff);
        }
    }
    cv_font(kFontSans, 10, 0);
    ksnprintf(s, sizeof s, "This is Ninefold %s", ninefold);
    cv_text(14, H - 14, s, 0x70707c);
}

/* What is said of an item beside its button. */
static void state_words(int i, char *s, size_t cap, uint32_t *c)
{
    const struct shelf_item *k = &shop.item[i];
    char z[20];
    *c = 0x70707c;
    size_words(z, sizeof z, k->size);
    switch (st[i].q) {
    case Q_WAITS: ksnprintf(s, cap, "Waiting"); return;
    case Q_FETCH: ksnprintf(s, cap, "%d%%", (int)((uint64_t)big.got * 100 / MAX(k->size, 1u))); return;
    case Q_CHECK: ksnprintf(s, cap, "Checking"); return;
    case Q_PUT: ksnprintf(s, cap, "Installing"); return;
    case Q_WRONG: ksnprintf(s, cap, "Not installed"); *c = 0xb02a1c; return;
    }
    if (too_new(i))
        ksnprintf(s, cap, "Needs Ninefold %s", k->needs);
    else if (newer(i))
        ksnprintf(s, cap, "%s to %s", k->system ? ninefold : st[i].have, k->version);
    else if (k->system)
        ksnprintf(s, cap, "Up to date");
    else if (st[i].there)
        ksnprintf(s, cap, "Installed"), *c = 0x2a7a34;
    else
        ksnprintf(s, cap, "%s", z);
}

static void bar(int x, int y, int w, uint32_t done, uint32_t all)
{
    cv_rect(x, y, w, 10, 0x6a6a78);
    cv_rect(x + 1, y + 1, w - 2, 8, 0xffffff);
    cv_box(x + 2, y + 2, MAX((int)((uint64_t)MIN(done, all) * (uint32_t)(w - 4) / MAX(all, 1u)), 2), 6, 2, 0x8a80f0, 0x4a40b0);
}
static void progress(int i, int x, int y, int w)
{
    if (st[i].q == Q_FETCH || st[i].q == Q_CHECK)
        bar(x, y, w, big.got, shop.item[i].size);
    else if (st[i].q == Q_PUT)
        bar(x, y, w, (uint32_t)put_done, (uint32_t)put_all);
}

static void draw_rows(void)
{
    char s[80];
    uint32_t c;
    cv_rect(X0, TOP, CW, VIEW, 0xffffff);
    if (!nrows) {
        cv_disc(X0 + CW / 2, TOP + 130, 26, 0x7ad070, 0x2f9440);
        cv_stroke(X0 + CW / 2 - 12, TOP + 131, X0 + CW / 2 - 3, TOP + 140, 72, 0xffffff);
        cv_stroke(X0 + CW / 2 - 3, TOP + 140, X0 + CW / 2 + 13, TOP + 120, 72, 0xffffff);
        cv_font(kFontSans, 14, bold);
        cv_centre(X0 + CW / 2, TOP + 188, "Everything is up to date", 0x1c1c24);
        cv_font(kFontSans, 12, 0);
        cv_centre(X0 + CW / 2, TOP + 210, "New versions of what you have appear here.", 0x60606c);
        return;
    }
    for (int k = top; k < nrows && k < top + ROWS; k++) {
        int i = rows[k], y = TOP + (k - top) * ROW;
        const struct shelf_item *it = &shop.item[i];
        cv_rect(X0, y, CW, ROW, (k & 1) ? 0xf6f6fb : 0xffffff);
        cv_rect(X0 + 12, y + ROW - 1, CW - 24, 1, 0xe2e2ec);
        icon(i, X0 + 14, y + 9, 48);
        cv_font(kFontSans, 14, bold);
        clipped(X0 + 76, y + 25, CW - 200, it->name, 0x1c1c24);
        cv_font(kFontSans, 12, 0);
        if (st[i].q >= Q_FETCH && st[i].q <= Q_PUT)
            progress(i, X0 + 76, y + 36, CW - 220);
        else
            clipped(X0 + 76, y + 44, CW - 200, st[i].q == Q_WRONG ? st[i].why : it->line, st[i].q == Q_WRONG ? 0xb02a1c : 0x50505c);
        cv_font(kFontSans, 10, 0);
        state_words(i, s, sizeof s, &c);
        cv_centre(W - 70, y + 52, s, c);
    }
    if (nrows > ROWS) {
        int h = VIEW * ROWS / nrows;
        cv_box(W - 9, TOP + 3 + (VIEW - 6 - h) * top / (nrows - ROWS), 6, h, 3, 0xb0b0c8, 0x9a9ab8);
    }
}

static void draw_item(void)
{
    char s[160], z[20];
    uint32_t c;
    const struct shelf_item *it = &shop.item[shown];
    int x = X0 + 18, y = TOP + 48;
    cv_rect(X0, TOP, CW, VIEW, 0xffffff);
    icon(shown, x, y, 64);
    cv_font(kFontSans, 18, bold);
    clipped(x + 80, y + 24, CW - 220, it->name, 0x1c1c24);
    cv_font(kFontSans, 12, 0);
    clipped(x + 80, y + 43, CW - 220, it->line, 0x50505c);
    size_words(z, sizeof z, it->size);
    ksnprintf(s, sizeof s, "Version %s, by %s%s%s", it->version, it->by, it->size ? ". " : "", it->size ? z : "");
    cv_font(kFontSans, 10, 0);
    clipped(x + 80, y + 59, CW - 220, s, 0x70707c);
    state_words(shown, s, sizeof s, &c);
    cv_centre(W - 58, y + 48, s, c);
    y += 78;
    int px = x, pw = 288, ph = 180;
    if (it->picture[0]) {
        cv_rect(px - 1, y - 1, pw + 2, ph + 2, 0x8a8a98);
        cv_rect(px, y, pw, ph, 0xe4e4ee);
        if (picture && picture_of == shown)
            NFShowPicture(picture, 0, pw, ph, 0, 0, pw, ph, cv_px + y * cv->w + px, cv->w);
        px += pw + 18;
    }
    cv_font(kFontSans, 12, 0);
    int end = wrapped(px, y + 11, W - 18 - px, 11, 17, it->about, 0x1c1c24);
    y = it->picture[0] ? y + ph + 22 : end + 14;
    if (st[shown].q >= Q_FETCH && st[shown].q <= Q_PUT) {
        progress(shown, x, y - 8, CW - 40);
        return;
    }
    if (st[shown].q == Q_WRONG) {
        cv_font(kFontSans, 12, bold);
        wrapped(x, y, CW - 40, 2, 16, st[shown].why, 0xb02a1c);
        return;
    }
    if (it->notes[0]) {
        cv_font(kFontSans, 12, bold);
        cv_text(x, y, "What's new", 0x40369e);
        cv_font(kFontSans, 12, 0);
        const char *n = it->notes;
        for (int k = 0; k < 5 && *n; k++) {
            y += 17;
            const char *e = n;
            while (*e && *e != '\n')
                e++;
            size_t m = MIN((size_t)(e - n), sizeof s - 1);
            memcpy(s, n, m);
            s[m] = 0;
            cv_disc(x + 3, y - 4, 2, 0x5a50c8, 0x5a50c8);
            clipped(x + 14, y, CW - 54, s, 0x3a3a46);
            n = *e ? e + 1 : e;
        }
    }
}

static void foot(void)
{
    char s[160], a[20], b[20];
    cv_rect(X0, H - FOOT, CW, FOOT, 0xededf4);
    cv_rect(X0, H - FOOT, CW, 1, 0xc4c4d2);
    cv_font(kFontSans, 12, 0);
    if (getting >= 0) {
        const char *n = shop.item[getting].name;
        size_words(a, sizeof a, big.got);
        size_words(b, sizeof b, shop.item[getting].size);
        if (st[getting].q == Q_FETCH)
            ksnprintf(s, sizeof s, big.got ? "Fetching %s: %s of %s" : "Asking for %s...", n, a, b);
        else
            ksnprintf(s, sizeof s, st[getting].q == Q_PUT ? "Installing %s..." : "Checking %s...", n);
    } else if (asking == S_LIST) {
        ksnprintf(s, sizeof s, "Looking at the shelf...");
    } else if (old_list) {
        ksnprintf(s, sizeof s, "The shop can't be reached. This is what was there last time.");
    } else if (open_shop) {
        ksnprintf(s, sizeof s, "The shelf was last filled on %s.", shop.date);
    } else {
        s[0] = 0;
    }
    clipped(X0 + 14, H - 15, CW - 130, s, 0x50505c);
}

static void draw(void)
{
    cv_rect(0, 0, W, H, 0xffffff);
    front();
    side();
    if (open_shop && shown >= 0) {
        draw_item();
    } else if (open_shop) {
        draw_rows();
    } else if (trouble[0]) {
        cv_font(kFontSans, 14, bold);
        cv_centre(X0 + CW / 2, TOP + 130, "The shop can't be reached", 0x1c1c24);
        cv_font(kFontSans, 12, 0);
        wrapped(X0 + 120, TOP + 156, CW - 240, 4, 17, trouble, 0x50505c);
    } else {
        cv_font(kFontSans, 14, 0);
        cv_centre(X0 + CW / 2, TOP + 180, "Opening up...", 0x60606c);
    }
    foot();
    app_draw_buttons();
}

/* ---- what is clicked ---- */
static void show_item(int i)
{
    shown = i;
    layout();
    ask_picture();
}

static void act(int i)
{
    if (st[i].q == Q_WAITS) {
        over(i, Q_NONE, "");
    } else if (st[i].q == Q_FETCH) {
        drop(Q_NONE, "");
    } else if (st[i].q == Q_CHECK || st[i].q == Q_PUT || !word(i)[0]) {
        return;
    } else if (word(i)[0] == 'O') {
        FSSpec s;
        if (!spec_of(shop.item[i].opens, &s) || NFOpenInFinder(&s))
            SysBeep(10);
    } else if (old_list || too_new(i)) {
        SysBeep(10);
    } else {
        over(i, Q_WAITS, "");
    }
}

static void button(int id)
{
    if (id >= B_ROW)
        act(id - B_ROW);
    else if (id == B_MAIN && shown >= 0)
        act(shown);
    else if (id == B_BACK)
        go_shelf(cur);
    else if (id == B_AGAIN)
        begin_list();
    else if (id == B_ALL)
        for (int i = 0; i < shop.n; i++)
            if (newer(i) && !too_new(i) && (st[i].q == Q_NONE || st[i].q >= Q_DONE))
                over(i, Q_WAITS, "");
}

static void press(int x, int y, int clicks, int mods)
{
    (void)clicks, (void)mods;
    if (!open_shop || y < TOP)
        return;
    if (x < SIDE) {
        for (int k = 0; k < nshelves; k++) {
            int at = TOP + 12 + k * 30 + (k == nshelves - 1 ? 14 : 0);
            if (y >= at && y < at + 26)
                go_shelf(k);
        }
    } else if (shown < 0 && y < TOP + ROWS * ROW) {
        int k = top + (y - TOP) / ROW;
        if (k < nrows)
            show_item(rows[k]);
    }
}

static void wheel(int x, int y, int n)
{
    (void)x, (void)y;
    if (shown < 0) {
        top += n;
        layout();
    }
}

static void key(int ch, int vk, int mods)
{
    (void)vk, (void)mods;
    if (!open_shop) {
        if (ch == 13 && trouble[0])
            begin_list();
    } else if (shown >= 0) {
        if (ch == 27 || ch == 8 || ch == 28)
            go_shelf(cur);
        else if (ch == 13)
            act(shown);
    } else if (ch == 30 || ch == 31) {
        top += ch == 31 ? 1 : -1;
        layout();
    } else if (ch == 9) {
        go_shelf((cur + 1) % nshelves);
    }
}

static void command(int menu, int item)
{
    if (menu != 129)
        return;
    if (item == 1 && getting < 0 && asking != S_LIST) {
        fetch_stop(&small);
        begin_list();
    } else if (item == 1) {
        SysBeep(10);
    } else if (item == 2 && open_shop) {
        go_shelf(nshelves - 1);
    } else if (item > 3) {
        app_quit = true;
    }
}

static bool closing(void)
{
    if (getting >= 0 && st[getting].q == Q_PUT) {       /* a moment: then its parcel is put away */
        SysBeep(10);
        app_quit = false;
        return false;
    }
    if (getting >= 0)
        drop(Q_NONE, "");
    fetch_stop(&small);
    return true;
}

static void tick(void)
{
    small_step();
    big_step();
}

static void start(void)
{
    small.conn = big.conn = -1;
    NFSystemVersion(ninefold);
    begin_list();
}

int main(void)
{
    static struct app a = {
        .name = "Corner Shop", .creator = FOUR_CC('N', 'f', 'C', 's'), .w = W0, .h = H0, .fit = FIT_FLOW, .minw = 620, .minh = 360, .resized = layout, .period = 1, .background = true,
        .start = start, .tick = tick, .draw = draw, .press = press, .key = key, .command = command, .button = button,
        .close = closing, .wheel = wheel,
    };
    return app_run(&a);
}
