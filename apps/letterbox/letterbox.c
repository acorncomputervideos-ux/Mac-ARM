/*
 * Letterbox - electronic mail (0.89; original code, pictures, words and
 * sounds; docs/LETTERBOX.md). mime.h is what letters are made of, post.h
 * the talk with the servers, sheet.h the paper; this is the window.
 */
#include "apps/common/app.h"
#include "apps/common/weblink.h"
#include "apps/common/spelling.h"
#ifdef LETTERBOX_PRETEND                 /* tests/pretend/mail.h: a mail server inside the program, for a machine with no network */
#include "tests/pretend/mail.h"
#endif
#include "apps/letterbox/post.h"
#include "apps/letterbox/sheet.h"

enum { M_FILE = 129, M_EDIT = 130, M_LETTER = 131 };
enum { I_WRITE = 1, I_GET = 2, I_KEEP = 4, I_SAVE, I_ACCOUNT = 7, I_QUIT = 9 };
enum { I_CUT = 3, I_COPY = 4, I_PASTE = 5, I_ALL = 6, I_FIND = 8, I_SPELL = 10 };
enum { I_REPLY = 1, I_REPLYALL, I_FORWARD, I_UNREAD = 5, I_STAR, I_BIN = 8, I_OLDER = 10 };
enum { W0 = 940, H0 = 650, BAR = 42, FOOT = 22, LW = 172, X = LW + 1, ROW = 20, HEAD = 64, CHIP = 24 };
#define W (app->w)                      /* as the window is now (1.6) */
#define H (app->h)
#define RW (W - X)
#define LISTH (220 + (H - H0) / 3)     /* a third of what is gained or lost */
#define READY (BAR + LISTH + 1)
enum { B_GET = 1, B_WRITE, B_REPLY, B_REPLYALL, B_FORWARD, B_BIN, B_SEND, B_ATTACH, B_LATER, B_THROW, B_DONE, B_KEEPPASS, B_COPYLINK, B_NOLINK, B_ACCOUNT, B_OLDER, B_OPENLINK };
enum { S_POST = 201, S_SENT = 202 };
enum { V_MAIL, V_WRITE, V_ACCOUNT };

/* ---- what is kept (Preferences > Letterbox, Letterbox Letter) ---- */
#define MAGIC 0x4c747231u
enum { A_NAME, A_ADDRESS, A_PASS, A_IN, A_OUT, A_USER, A_FIELDS };
static struct { uint32_t magic; int32_t keep; char f[A_FIELDS][128]; char sign[256]; } set;
enum { L_TO, L_CC, L_SUBJECT, L_FIELDS };
static struct { uint32_t magic; int32_t n; char f[L_FIELDS][800]; char reply[260], refs[1000]; uint32_t answers; char body[60000]; } out;

/* ---- the window's state ---- */
static int view, focus, list_top, back_view;
static char account[A_FIELDS][128], find[80], status[300], note[300];
static struct app_field a_field[A_FIELDS], l_field[L_FIELDS], find_field = { find, sizeof find, 0 };
static bool finding, trouble, was_front;
static uint32_t cur, asked, shown, tried;      /* the letter chosen, the one asked for, the one on the sheet; when we last tried */
static struct sheet paper, writing;
static struct ml_view look;
static char raw[PO_FETCH + 65536], words[500000], more_info[4][600];   /* the letter; more_info: From, To, Cc, Reply-To as Mac Roman */
static char its_id[260], its_refs[1000], its_subject[200];
static int64_t its_date;
static int raw_n, link_at = -1, sending_seen;
static bool cut_short, out_waits;
#ifdef LETTERBOX_PRETEND
enum { POOL = 500000 };
#else
enum { POOL = 2500000 };
#endif
static char pool[POOL];                        /* files to go with a letter */
static struct { char name[64]; int at, n; } add[8];
static int adds, pooled;
static int row_of[IM_MAX], rows;
static int grab, drag_x, drag_y, over_folder = -1;             /* grab: 1 text, 2 a letter, 3 the sheet's bar, 4 the list's */
static int grab_from;

static void say(const char *s, bool bad) { ksnprintf(status, sizeof status, "%s", s); trouble = bad; app_dirty = true; }
static bool has_account(void) { return set.f[A_ADDRESS][0] && set.f[A_PASS][0] && set.f[A_IN][0] && set.f[A_OUT][0]; }
static struct sheet *sheet(void) { return view == V_WRITE ? &writing : &paper; }

/* ---- who runs the mail of an address ---- */
struct maker { char ends[4][16]; char in[28], out[28]; char tip[260]; };
static const struct maker makers[] = {
    { { "gmail.com", "googlemail.com" }, "imap.gmail.com", "smtp.gmail.com",
      "Google wants an app password, not your usual one: turn on 2-Step Verification, then make one at myaccount.google.com/apppasswords." },
    { { "icloud.com", "me.com", "mac.com" }, "imap.mail.me.com", "smtp.mail.me.com:587",
      "Apple wants an app-specific password, not your usual one: make one at account.apple.com, under Sign-In and Security." },
    { { "yahoo.com", "yahoo.co.uk", "ymail.com" }, "imap.mail.yahoo.com", "smtp.mail.yahoo.com",
      "Yahoo wants an app password, not your usual one: make one in your Yahoo account's security settings." },
    { { "aol.com" }, "imap.aol.com", "smtp.aol.com", "AOL may want an app password, not your usual one: look in your account's security settings." },
    { { "fastmail.com", "fastmail.fm" }, "imap.fastmail.com", "smtp.fastmail.com", "Fastmail wants an app password, not your usual one: make one in its settings, under Privacy & Security." },
    { { "zoho.com", "zohomail.com" }, "imap.zoho.com", "smtp.zoho.com", "IMAP has to be turned on in Zoho's settings first." },
    { { "gmx.com" }, "imap.gmx.com", "mail.gmx.com", "IMAP may have to be turned on in GMX's settings first." },
    { { "outlook.com", "hotmail.com", "live.com", "msn.com" }, "", "",
      "Sorry: Microsoft only lets programs in through a sign-in page of its own, which Letterbox can't show. This address won't work here." },
};
static const struct maker *maker_of(const char *addr)
{
    const char *at = NULL;
    for (const char *p = addr; *p; p++)
        if (*p == '@')
            at = p + 1;
    for (int i = 0; at && i < (int)ARRAY_SIZE(makers); i++)
        for (int k = 0; k < 4 && makers[i].ends[k][0]; k++)
            if (ml_is(at, makers[i].ends[k]))
                return &makers[i];
    return NULL;
}
static void guess_servers(void)         /* from the address, until they are typed */
{
    const struct maker *m = maker_of(account[A_ADDRESS]);
    const char *at = account[A_ADDRESS];
    while (*at && *at != '@')
        at++;
    if (m) {
        ksnprintf(account[A_IN], 128, "%s", m->in);
        ksnprintf(account[A_OUT], 128, "%s", m->out);
    } else if (*at && at[1]) {
        ksnprintf(account[A_IN], 128, "imap.%s", at + 1);
        ksnprintf(account[A_OUT], 128, "smtp.%s", at + 1);
    } else {
        account[A_IN][0] = account[A_OUT][0] = 0;
    }
}
static const char *login(bool reading, char *t, int cap)
{
    ksnprintf(t, (size_t)cap, "%s", set.f[A_USER][0] ? set.f[A_USER] : set.f[A_ADDRESS]);
    if (!set.f[A_USER][0] && reading && ml_begins(set.f[A_IN], "imap.mail.me.com"))
        for (char *p = t; *p; p++)      /* Apple: the name without what follows the @ */
            if (*p == '@')
                *p = 0;
    return t;
}
static void save_settings(void)
{
    char pass[128];
    memcpy(pass, set.f[A_PASS], 128);
    if (!set.keep)
        memset(set.f[A_PASS], 0, 128);
    set.magic = MAGIC;
    app_save("Letterbox", &set, sizeof set);
    memcpy(set.f[A_PASS], pass, 128);
    memset(pass, 0, sizeof pass);
}

/* ---- talking ---- */
static void connect(void)
{
    char t[130];
    if (!has_account() || im.step != IM_OFF)
        return;
    tried = TickCount();
    say("Signing in\xc9", false);
    im_begin(set.f[A_IN], login(true, t, sizeof t), set.f[A_PASS]);
}
static void im_news(int n)
{
    char t[80];
    ksnprintf(t, sizeof t, n == 1 ? "A new letter has come." : "%d new letters have come.", n);
    say(t, false);
    app_sound(S_POST);
}
static void im_failed(const char *why) { say(why, true); asked = 0; }
static void to_roman(const char *field, char *o, int cap)      /* a header of people, as we write them */
{
    static char t[8000];
    char name[100], addr[210], one[330];
    int at = 0, k = 0;
    ml_header(raw, ml_head_end(raw, raw_n), field, t, sizeof t);
    o[0] = 0;
    while (ml_person(t, &at, name, sizeof name, addr, sizeof addr)) {
        bool quote = false;
        for (char *p = name; *p; p++) {
            quote = quote || *p == ',' || *p == ';' || *p == '<' || *p == '(' || *p == ':' || *p == '@';
            if (*p == '"' || *p == '\\')
                *p = '\'';
        }
        ksnprintf(one, sizeof one, !name[0] ? "%s%s" : quote ? "\"%s\" <%s>" : "%s <%s>", name, addr);
        int n = (int)strlen(one);
        if (k + n + 3 > cap)
            return;
        if (k)
            o[k++] = ',', o[k++] = ' ';
        memcpy(o + k, one, (size_t)n + 1);
        k += n;
    }
}
static void im_letter(uint32_t uid, const char *msg, int n, bool cut)
{
    char t[2000];
    if (uid != cur)
        return;
    raw_n = MIN(n, (int)sizeof raw - 1);
    memcpy(raw, msg, (size_t)raw_n);
    raw[raw_n] = 0;
    cut_short = cut;
    int h = ml_head_end(raw, raw_n);
    to_roman("From", more_info[0], sizeof more_info[0]);
    to_roman("To", more_info[1], sizeof more_info[1]);
    to_roman("Cc", more_info[2], sizeof more_info[2]);
    to_roman("Reply-To", more_info[3], sizeof more_info[3]);
    ml_header(raw, h, "Subject", t, sizeof t);
    ml_words(t, its_subject, sizeof its_subject);
    ml_header(raw, h, "Date", t, sizeof t);
    its_date = ml_date(t);
    ml_header(raw, h, "Message-ID", its_id, sizeof its_id);
    ml_header(raw, h, "References", its_refs, sizeof its_refs);
    ml_read(&look, words, sizeof words, raw, raw_n);           /* unpacks the text where it lies, the files not */
    paper.s = words;
    sh_set(&paper, look.n);
    shown = uid;
    asked = 0;
    link_at = -1;
    if (cut)
        say("This letter is very big: only its first part was fetched.", true);
    else if (!trouble)
        say("", false);
    app_dirty = true;
}
static void save_letter(void)
{
    out.magic = MAGIC;
    out.n = writing.n;
    bool any = writing.n || out.f[L_TO][0] || out.f[L_SUBJECT][0];
    app_save("Letterbox Letter", &out, any ? (int)(out.body - (char *)&out) + writing.n : 0);
}
static void new_letter(void)
{
    memset(&out, 0, sizeof out);
    writing.s = out.body;
    writing.cap = sizeof out.body;
    writing.edit = true;
    writing.w = paper.w = RW;
    writing.h = 400;
    adds = pooled = 0;
    if (set.sign[0])
        ksnprintf(out.body, sizeof out.body, "\n\n-- \n%s", set.sign);
    sh_set(&writing, (int)strlen(out.body));
    for (int i = 0; i < L_FIELDS; i++)
        l_field[i] = (struct app_field){ out.f[i], sizeof out.f[i], 0 };
}
static void sm_over(const char *why)
{
    if (why) {
        ksnprintf(note, sizeof note, "%s", why);
        say("", false);
        view = V_WRITE;
        focus = L_FIELDS;
        return;
    }
    app_sound(S_SENT);
    int k = im_kind(FO_SENT);
    bool google = ml_begins(set.f[A_OUT], "smtp.gmail.com");   /* Google keeps its own copy */
    out_waits = k >= 0 && !google && im_keep(k, po_out, sm.n);
    if (out.answers && im.selected == im.want && im_find(out.answers))
        im_mark(out.answers, "+FLAGS.SILENT (\\Answered)");
    say("Sent.", false);
    new_letter();
    save_letter();
    app_dirty = true;
}
static bool copy_pending(void)          /* the sent letter is still being filed */
{
    bool any = im.now.kind == J_APPEND;
    for (int i = 0; i < im.jobs; i++)
        any = any || im.job[i].kind == J_APPEND;
    return im.step != IM_OFF && any;
}

/* ---- pictures and words ---- */
static void bar(int x, int y, int w, int h) { for (int i = 0; i < h; i++) cv_rect(x, y + i, w, 1, cv_mix(0xf6f6fa, 0xd2d3de, i * 256 / h)); }
static void fit(int x, int y, int w, const char *s, uint32_t c)        /* cut with "..." if it is too long */
{
    char t[300];
    int n = (int)strlen(s);
    ml_copy(t, sizeof t, s, n);
    n = (int)strlen(t);
    bool cut = false;
    while (n > 1 && cv_width(t) > w) {
        t[--n] = 0;
        t[n - 1] = (char)0xc9;
        cut = true;
    }
    (void)cut;
    cv_text(x, y, t, c);
}
static int64_t zone(void)               /* seconds this clock is ahead of UTC */
{
    int64_t u = NFClockUTC(), l = (int64_t)NFClockNow() - 2082844800;
    if (!u)
        return 0;
    int64_t d = l - u;
    return (d >= 0 ? d + 450 : d - 449) / 900 * 900;
}
static void when(int64_t t, char *o, int cap, bool whole)
{
    int c[6], n[6];
    o[0] = 0;
    if (!t)
        return;
    int64_t now = (int64_t)NFClockNow() - 2082844800;
    t += zone();
    ml_civil(t, c);
    ml_civil(now, n);
    char at[16];
    if (NFClock24())
        ksnprintf(at, sizeof at, "%02d:%02d", c[3], c[4]);
    else
        ksnprintf(at, sizeof at, "%d:%02d %s", (c[3] + 11) % 12 + 1, c[4], c[3] < 12 ? "AM" : "PM");
    const char *m = ml_months + c[1] * 3 - 3;
    if (whole)
        ksnprintf(o, (size_t)cap, "%d %c%c%c %d at %s", c[2], m[0], m[1], m[2], c[0], at);
    else if (t / 86400 == now / 86400)
        ksnprintf(o, (size_t)cap, "%s", at);
    else if (t / 86400 == now / 86400 - 1)
        ksnprintf(o, (size_t)cap, "Yesterday");
    else if (c[0] == n[0])
        ksnprintf(o, (size_t)cap, "%d %c%c%c", c[2], m[0], m[1], m[2]);
    else
        ksnprintf(o, (size_t)cap, "%d %c%c%c %d", c[2], m[0], m[1], m[2], c[0]);
}
static void size_text(char *o, int cap, int n)
{
    if (n < 1000)
        ksnprintf(o, (size_t)cap, "%d bytes", n);
    else if (n < 1000000)
        ksnprintf(o, (size_t)cap, "%d KB", (n + 500) / 1000);
    else
        ksnprintf(o, (size_t)cap, "%d.%d MB", n / 1000000, n / 100000 % 10);
}
static void envelope(int x, int y, int w, int h, bool open)
{
    cv_box(x, y, w, h, 2, 0xfffdf6, 0xf0e8d4);
    cv_stroke(x, y, x + w, y, 16, 0x8a7c5c);
    cv_stroke(x, y + h, x + w, y + h, 16, 0x8a7c5c);
    cv_stroke(x, y, x, y + h, 16, 0x8a7c5c);
    cv_stroke(x + w, y, x + w, y + h, 16, 0x8a7c5c);
    cv_stroke(x, y, x + w / 2, open ? y - h / 2 : y + h * 3 / 5, 16, 0x8a7c5c);
    cv_stroke(x + w / 2, open ? y - h / 2 : y + h * 3 / 5, x + w, y, 16, 0x8a7c5c);
}
static void folder_mark(int kind, int x, int y, uint32_t ink)  /* small things in 14 x 12 */
{
    switch (kind) {
    case FO_INBOX: cv_stroke(x, y + 5, x + 3, y + 11, 24, ink); cv_stroke(x + 3, y + 11, x + 11, y + 11, 24, ink); cv_stroke(x + 11, y + 11, x + 14, y + 5, 24, ink); cv_stroke(x + 7, y, x + 7, y + 7, 28, ink); cv_stroke(x + 4, y + 4, x + 7, y + 7, 28, ink); cv_stroke(x + 10, y + 4, x + 7, y + 7, 28, ink); return;
    case FO_SENT: cv_stroke(x, y + 6, x + 14, y, 24, ink); cv_stroke(x + 14, y, x + 9, y + 11, 24, ink); cv_stroke(x + 9, y + 11, x + 5, y + 7, 24, ink); cv_stroke(x + 5, y + 7, x, y + 6, 24, ink); cv_stroke(x + 5, y + 7, x + 14, y, 16, ink); return;
    case FO_TRASH: cv_stroke(x + 1, y + 2, x + 13, y + 2, 24, ink); cv_stroke(x + 3, y + 3, x + 4, y + 12, 24, ink); cv_stroke(x + 11, y + 3, x + 10, y + 12, 24, ink); cv_stroke(x + 4, y + 12, x + 10, y + 12, 24, ink); cv_stroke(x + 7, y + 4, x + 7, y + 10, 16, ink); cv_stroke(x + 5, y, x + 9, y, 24, ink); return;
    case FO_DRAFTS: cv_stroke(x + 2, y + 11, x + 11, y + 2, 40, ink); cv_stroke(x + 1, y + 12, x + 5, y + 12, 16, ink); return;
    case FO_JUNK: cv_disc(x + 7, y + 6, 6, ink, ink); cv_stroke(x + 4, y + 9, x + 10, y + 3, 28, 0xffffff); return;
    default: cv_box(x, y + 2, 14, 10, 1, ink, ink); cv_box(x, y, 6, 4, 1, ink, ink); cv_rect(x + 1, y + 5, 12, 6, cv_mix(ink, 0xffffff, 170)); return;
    }
}
static void star(int x, int y, bool on)
{
    cv_begin();
    for (int i = 0; i < 10; i++) {
        int r = i % 2 ? 42 : 100;
        cv_pt(x * 16 + cv_sin(i * 256 / 10 + 128) * r / 4096, y * 16 + cv_cos(i * 256 / 10 + 128) * r / 4096);
    }
    cv_close();
    cv_fill(on ? 0xffc93a : 0xe0e2ea, on ? 0xe89a10 : 0xcfd2dc);
}

/* ---- the list ---- */
static bool holds(const char *s, const char *w)
{
    int n = (int)strlen(w);
    for (; *s; s++)
        if (ml_begins(s, w))
            return true;
    return !n;
}
static void lay_rows(void)              /* the newest on top */
{
    rows = 0;
    for (int i = im_heads - 1; i >= 0; i--)
        if (!find[0] || holds(im_head[i].from, find) || holds(im_head[i].addr, find) || holds(im_head[i].to, find) || holds(im_head[i].subject, find))
            row_of[rows++] = i;
    int see = (LISTH - 20) / ROW;
    list_top = MIN(MAX(list_top, 0), MAX(rows + (im.low > 1) - see, 0));
}
static bool sent_folder(void) { return im.want >= 0 && im.want < im_folders && (im_folder[im.want].kind == FO_SENT || im_folder[im.want].kind == FO_DRAFTS); }
static void draw_list(bool front)
{
    int y = BAR + 20, see = (LISTH - 20) / ROW, wide = RW - 14;
    char t[64];
    lay_rows();
    cv_rect(X, BAR, RW, LISTH, 0xffffff);
    bar(X, BAR, RW, 19);
    cv_rect(X, BAR + 19, RW, 1, 0xa4a6b4);
    cv_font(kFontSans, 10, bold);
    cv_text(X + 44, BAR + 14, sent_folder() ? "To" : "From", 0x40425a);
    cv_text(X + 238, BAR + 14, "Subject", 0x40425a);
    cv_text(X + wide - 80, BAR + 14, "Date", 0x40425a);
    for (int r = list_top; r < rows && r < list_top + see; r++, y += ROW) {
        const struct im_head *h = &im_head[row_of[r]];
        bool on = h->uid == cur;
        cv_rect(X, y, wide, ROW, on ? (front ? 0x6854dc : 0xb8bfd0) : r % 2 ? 0xf5f7fc : 0xffffff);
        uint32_t ink = on && front ? 0xffffff : h->seen ? 0x44465a : 0x10101c;
        if (!h->seen)
            cv_disc(X + 11, y + 10, 4, 0x6aa4ff, 0x2a5ee0);
        else if (h->answered)
            cv_stroke(X + 8, y + 10, X + 15, y + 10, 24, ink), cv_stroke(X + 8, y + 10, X + 11, y + 7, 24, ink), cv_stroke(X + 8, y + 10, X + 11, y + 13, 24, ink);
        star(X + 28, y + 10, h->starred);
        cv_font(kFontSans, 12, h->seen ? 0 : bold);
        fit(X + 44, y + 14, 186, sent_folder() ? h->to : h->from, ink);
        fit(X + 238, y + 14, wide - 330, h->subject[0] ? h->subject : "(no subject)", ink);
        cv_font(kFontSans, 11, 0);
        when(h->date, t, sizeof t, false);
        cv_text(X + wide - 80, y + 14, t, on && front ? 0xe0e8ff : 0x6a6c80);
    }
    cv_font(kFontSans, 12, 0);
    if (!rows && im.want >= 0) {
        bool wait = im.selected != im.want || im_busy();
        cv_centre(X + RW / 2, BAR + LISTH / 2 + 10, im.step == IM_OFF ? "Not signed in." : wait ? "Fetching the letters\xc9" : find[0] ? "Nothing here has that in it." : "This folder is empty.", 0x8a8ca0);
    }
    int whole = rows + (im.low > 1);
    if (whole > see) {
        int tall = LISTH - 24, k = MAX(tall * see / whole, 20);
        cv_rect(X + wide, BAR + 20, 14, LISTH - 20, 0xeceef4);
        cv_box(X + wide + 2, BAR + 22 + (tall - k) * list_top / (whole - see), 10, k, 4, 0xb8bccc, 0x9a9eb2);
    }
    cv_rect(X, BAR + LISTH, RW, 1, 0xc6c8da);
}
static int older_y(void)                /* where the button for older ones goes, or -1 */
{
    int see = (LISTH - 20) / ROW;
    return im.low > 1 && im.selected == im.want && rows - list_top < see ? BAR + 20 + (rows - list_top) * ROW : -1;
}
static void draw_folders(void)
{
    cv_rect(0, BAR, LW, H - BAR, 0xe4e7f1);
    int y = BAR + 6;
    for (int i = 0; i < im_folders && y < H - FOOT - 46; i++, y += 22) {
        bool on = i == im.want, over = i == over_folder;
        if (on || over)
            cv_box(5, y, LW - 10, 21, 5, over ? 0xffd27a : 0x8a78ec, over ? 0xf0a83a : 0x5f4bd2);
        uint32_t ink = over ? 0x3a2608 : on ? 0xffffff : 0x34364a;
        folder_mark(im_folder[i].kind, 14, y + 5, ink);
        cv_font(kFontSans, 12, on ? bold : 0);
        fit(36, y + 15, LW - 48, im_folder[i].name, ink);
    }
    cv_rect(LW, BAR, 1, H - BAR, 0xc6c8da);
}
static int chips(bool draw, int px, int py)    /* the letter's files; the one at px, py, or how many lines they take */
{
    int x = X + 12, y = H - FOOT - 4, lines = look.files ? 1 : 0, hit = -1;
    char t[120], z[20];
    cv_font(kFontSans, 11, 0);
    for (int pass = 0; pass < 2; pass++) {
        x = X + 12;
        int line = 0;
        for (int i = 0; i < look.files; i++) {
            size_text(z, sizeof z, look.file[i].size);
            ksnprintf(t, sizeof t, "%s, %s", look.file[i].name, z);
            int w = MIN(cv_width(t), 300) + 30;
            if (x + w > W - 12 && x > X + 12)
                x = X + 12, line++;
            if (line > 2)
                break;
            if (pass) {
                int cy = y - (lines - line) * CHIP;
                if (draw) {
                    cv_box(x, cy, w, 20, 6, 0xffffff, 0xe4e8f2);
                    cv_stroke(x + 9, cy + 13, x + 9, cy + 6, 20, 0x6a6c80);
                    cv_stroke(x + 9, cy + 6, x + 13, cy + 6, 20, 0x6a6c80);
                    cv_stroke(x + 13, cy + 6, x + 13, cy + 14, 20, 0x6a6c80);
                    fit(x + 21, cy + 14, 300, t, 0x24344e);
                }
                if (px >= x && px < x + w && py >= cy && py < cy + 20)
                    hit = i;
            }
            x += w + 8;
        }
        if (!pass && look.files)
            lines = MIN(line, 2) + 1;
    }
    return px >= 0 ? hit : lines;
}
static void draw_reading(bool front)
{
    char t[300], d[60];
    const struct im_head *h = im_find(cur);
    int bottom = H - FOOT;
    if (!cur || !h) {
        cv_rect(X, READY, RW, bottom - READY, 0xf2f4fa);
        int cx = X + RW / 2, cy = READY + (bottom - READY) / 2 - 30;
        cv_box(cx - 34, cy - 30, 68, 58, 12, 0xe25a4c, 0xa82a26);       /* a letterbox on a wall */
        cv_box(cx - 24, cy - 16, 48, 10, 3, 0x2a1414, 0x4a2020);
        cv_box(cx - 16, cy - 24, 32, 14, 1, 0xffffff, 0xf0ead8);
        cv_box(cx - 26, cy - 8, 52, 5, 2, 0xf27a6a, 0xc84038);
        cv_box(cx - 16, cy + 6, 32, 12, 2, 0xf8f4e8, 0xe4dcc4);
        cv_font(kFontSans, 12, 0);
        cv_centre(cx, cy + 52, im_folders ? "Choose a letter to read it." : has_account() ? "Your letters will be here." : "Set up your account to begin.", 0x7a7c92);
        return;
    }
    int lines = shown == cur ? chips(false, -1, -1) : 0, linky = link_at >= 0 ? 26 : 0;
    paper.x = X, paper.y = READY + HEAD, paper.w = RW, paper.h = bottom - paper.y - (lines ? lines * CHIP + 8 : 0) - linky;
    if (shown == cur) {
        sh_scroll(&paper, 0);
        sh_draw(&paper, front && focus < 0);
        cv_rect(X, paper.y + paper.h, RW, bottom - paper.y - paper.h, 0xeef0f6);
        if (lines)
            cv_rect(X, paper.y + paper.h, RW, 1, 0xc4c6d4), chips(true, -1, -1);
        if (linky) {
            int y = paper.y + paper.h;
            cv_rect(X, y, RW, linky, 0xfff4cc);
            cv_rect(X, y, RW, 1, 0xe0c060);
            cv_font(kFontSans, 11, 0);
            fit(X + 12, y + 17, RW - 300, look.linktext + look.link[link_at], 0x4a3a08);
        }
        if (!look.n && !look.files) {
            cv_font(kFontSans, 12, 0);
            cv_text(X + 14, paper.y + 22, "There is nothing written in this letter.", 0x8a8ca0);
        }
    } else {
        cv_rect(X, READY, RW, bottom - READY, 0xffffff);
        cv_font(kFontSans, 12, 0);
        if (asked && im.in > 30000)
            ksnprintf(t, sizeof t, "Fetching it: %d of %d KB\xc9", im.in / 1000, h->size / 1000);
        else
            ksnprintf(t, sizeof t, asked ? "Fetching it\xc9" : "It could not be fetched.");
        cv_text(X + 14, READY + HEAD + 22, t, 0x8a8ca0);
    }
    bar(X, READY, RW, HEAD);
    cv_rect(X, READY + HEAD - 1, RW, 1, 0xc0c2d0);
    cv_font(20, 18, 0);
    fit(X + 12, READY + 24, RW - 210, h->subject[0] ? h->subject : "(no subject)", 0x1a1a28);
    cv_font(kFontSans, 11, 0);
    when(h->date, d, sizeof d, true);
    cv_text(W - 14 - cv_width(d), READY + 22, d, 0x5a5c70);
    if (h->addr[0] && strcmp(h->addr, h->from))
        ksnprintf(t, sizeof t, "From %s <%s>", h->from, h->addr);
    else
        ksnprintf(t, sizeof t, "From %s", h->from);
    fit(X + 12, READY + 41, RW - 30, t, 0x34364a);
    if (shown == cur) {
        ksnprintf(t, sizeof t, more_info[2][0] ? "To %s. Copies to %s" : "To %s", more_info[1], more_info[2]);
        fit(X + 12, READY + 56, RW - 30, t, 0x6a6c80);
    }
}

/* ---- people written to before (Preferences > Letterbox People) ----
 * One to a line, the latest first, as they are typed: "Ada <ada@example.org>". */
static char known[12000];
static bool same_text(const char *a, const char *b, int n)     /* big or small letters alike */
{
    for (int i = 0; i < n; i++)
        if (!a[i] || ml_lower((uint8_t)a[i]) != ml_lower((uint8_t)b[i]))
            return false;
    return true;
}
static const char *addr_in(const char *p, int n, int *len)     /* the address itself, in "Ada <ada@...>" */
{
    int a = 0, b = n;
    for (int i = 0; i < n; i++)
        if (p[i] == '<')
            a = i + 1;
        else if (p[i] == '>' && a)
            b = i;
    *len = MAX(b - a, 0);
    return p + a;
}
static void know(const char *p, int n)
{
    static char keep[sizeof known];
    int len, k = 0;
    while (n && *p == ' ')
        p++, n--;
    while (n && p[n - 1] == ' ')
        n--;
    const char *a = addr_in(p, n, &len);
    if (n < 3 || n > 300 || len < 3)
        return;
    memcpy(keep, p, (size_t)n);
    keep[k = n] = '\n', k++;
    for (const char *q = known; *q;) {
        int m = 0, l2;
        while (q[m] && q[m] != '\n')
            m++;
        const char *b = addr_in(q, m, &l2);
        if ((l2 != len || !same_text(b, a, len)) && k + m + 2 < (int)sizeof keep) {
            memcpy(keep + k, q, (size_t)m);
            k += m;
            keep[k++] = '\n';
        }
        q += m + (q[m] == '\n');
    }
    keep[k] = 0;
    memcpy(known, keep, (size_t)k + 1);
}
static int next_person(const char *s, int from)                /* where the one that begins there ends: at a comma outside quotes */
{
    bool quote = false;
    int i = from;
    for (; s[i] && (quote || (s[i] != ',' && s[i] != ';')); i++)
        quote ^= s[i] == '"';
    return i;
}
static void know_all(const char *s)
{
    for (int a = 0; s[a];) {
        int b = next_person(s, a);
        know(s + a, b - a);
        a = b + (s[b] != 0);
    }
}
/* The one that begins as what is being typed in To or Copies to; its length in *n */
static const char *guess(int *n, int *from)
{
    if (view != V_WRITE || focus < 0 || focus > L_CC)
        return NULL;
    const char *s = out.f[focus];
    int a = 0, len = (int)strlen(s);
    if (l_field[focus].caret < len)
        return NULL;
    for (int b; b = next_person(s, a), s[b];)
        a = b + 1;
    while (s[a] == ' ')
        a++;
    int m = len - a;
    if (m < 2 || s[len - 1] == '>')
        return NULL;
    for (const char *q = known; *q;) {
        int k = 0, l2;
        while (q[k] && q[k] != '\n')
            k++;
        const char *b = addr_in(q, k, &l2);
        bool word = false;              /* the name, any word of it, or the address */
        for (int i = 0; i < k && !word; i++)
            word = (!i || q[i - 1] == ' ' || q[i - 1] == '"' || q + i == b) && k - i >= m && same_text(q + i, s + a, m);
        if (word && !(l2 == m && same_text(b, s + a, m))) {
            *n = k, *from = a;
            return q;
        }
        q += k + (q[k] == '\n');
    }
    return NULL;
}
static bool take_guess(void)
{
    int n, a;
    char t[320];
    const char *q = guess(&n, &a);
    char *s = q ? out.f[focus] : NULL;
    if (!q || a + n + 3 > (int)sizeof out.f[0])
        return false;
    ml_copy(t, sizeof t, q, n);
    ksnprintf(s + a, sizeof out.f[0] - (size_t)a, "%s, ", t);
    l_field[focus].caret = (int)strlen(s);
    return true;
}

/* ---- writing ---- */
static void draw_writing(bool front)
{
    static const char *const what[L_FIELDS] = { "To", "Copies to", "Subject" };
    char t[120], z[20];
    int y = BAR + 8;
    int top = y + 28 * L_FIELDS + 4, foot = H - FOOT - (adds ? 32 : 0) - (note[0] ? 24 : 0);
    writing.x = X, writing.y = top, writing.w = RW, writing.h = foot - top;
    sh_scroll(&writing, 0);
    sh_draw(&writing, front && focus == L_FIELDS);
    cv_rect(X, BAR, RW, top - BAR, 0xeef0f6);
    cv_rect(X, top - 1, RW, 1, 0xb0b2c0);
    for (int i = 0; i < L_FIELDS; i++, y += 28) {
        cv_font(kFontSans, 12, bold);
        cv_text(X + 78 - cv_width(what[i]), y + 16, what[i], 0x40425a);
        cv_font(kFontSans, 12, 0);
        app_field_draw(&l_field[i], X + 86, y, RW - 100, 23, front && focus == i);
        if (!out.f[i][0] && focus != i && i < 2)
            cv_text(X + 94, y + 16, i ? "" : "name@example.org, another@example.org", 0xaaacba);
    }
    int gn, ga;
    const char *g = guess(&gn, &ga);
    if (g) {                                    /* under the field: Tab takes it */
        char p[320];
        ml_copy(p, sizeof p, g, gn);
        int gy = BAR + 8 + focus * 28 + 24;
        cv_font(kFontSans, 12, 0);
        int gw = MIN(cv_width(p) + 96, RW - 104);
        cv_box(X + 88, gy, gw, 22, 4, 0x8088a8, 0x707898);
        cv_box(X + 89, gy + 1, gw - 2, 20, 3, 0xfffbe6, 0xfff3c0);
        fit(X + 97, gy + 15, gw - 84, p, 0x24344e);
        cv_font(kFontSans, 10, 0);
        cv_text(X + 88 + gw - 68, gy + 15, "Tab takes it", 0x8a7a4a);
    }
    cv_rect(X, foot, RW, H - FOOT - foot, 0xeef0f6);
    cv_rect(X, foot, RW, 1, 0xc4c6d4);
    if (adds) {
        int x = X + 12;
        cv_font(kFontSans, 11, 0);
        for (int i = 0; i < adds; i++) {
            size_text(z, sizeof z, add[i].n);
            ksnprintf(t, sizeof t, "%s, %s  \xa5 remove", add[i].name, z);
            int w = MIN(cv_width(t) + 18, 220);
            cv_box(x, foot + 6, w, 20, 6, 0xffffff, 0xe4e8f2);
            fit(x + 9, foot + 20, w - 14, t, 0x24344e);
            x += w + 6;
        }
    }
    if (note[0]) {
        cv_rect(X, H - FOOT - 24, RW, 24, 0xffe4de);
        cv_font(kFontSans, 11, 0);
        fit(X + 12, H - FOOT - 8, RW - 24, note, 0x8a2018);
    }
}
static void draw_account(bool front)
{
    static const char *const what[A_FIELDS] = { "Your name", "E-mail address", "Password", "Incoming (IMAP)", "Outgoing (SMTP)", "Sign-in name" };
    int x = X + 150, y = BAR + 52;
    char t[130];
    cv_rect(X, BAR, RW, H - BAR, 0xf2f3f8);
    cv_font(20, 18, 0);
    cv_text(X + 28, BAR + 32, "Your mail account", 0x20202c);
    for (int i = 0; i < A_FIELDS; i++) {
        cv_font(kFontSans, 12, bold);
        cv_text(x - 12 - cv_width(what[i]), y + 16, what[i], 0x34364a);
        cv_font(kFontSans, 12, 0);
        if (i == A_PASS) {              /* dots: nobody reads it over your shoulder */
            struct app_field f = a_field[i];
            int n = (int)strlen(account[i]);
            memset(t, 0xa5, (size_t)n);
            t[n] = 0;
            f.s = t;
            app_field_draw(&f, x, y, 400, 24, front && focus == i);
        } else {
            app_field_draw(&a_field[i], x, y, 400, 24, front && focus == i);
        }
        if (i == A_USER && !account[i][0] && focus != i)
            cv_text(x + 8, y + 16, "the address, unless your provider says otherwise", 0xaaacba);
        y += i == A_PASS ? 56 : 32;
    }
    const struct maker *m = maker_of(account[A_ADDRESS]);
    static const char *const help[] = {
        "The line to both servers is always secure, and they have to prove who they are before the password is sent.",
        "The password is kept in ninefold/Preferences on this card as it is, not locked: anyone with the card can read it.",
        "Untick the box to type it each time instead. Sharing never shows that folder to other computers.",
        "A port other than the usual one goes after the server's name: smtp.example.org:587",
    };
    y += 8;
    cv_font(kFontSans, 12, 0);
    if (m) {                            /* the tip, over two lines */
        char a[260];
        ml_copy(a, sizeof a, m->tip, 259);
        int n = (int)strlen(a), k = n;
        while (cv_width(a) > RW - 60 && k > 0) {
            do
                k--;
            while (k > 0 && m->tip[k] != ' ');
            a[k] = 0;
        }
        cv_box(X + 20, y - 4, RW - 40, 44, 8, 0xfff6d4, 0xffeeb8);
        cv_text(X + 32, y + 13, a, 0x4a3a08);
        if (k < n)
            cv_text(X + 32, y + 30, m->tip + k + 1, 0x4a3a08);
    }
    y += 62;
    cv_font(kFontSans, 11, 0);
    for (int i = 0; i < (int)ARRAY_SIZE(help); i++, y += 17)
        cv_text(X + 28, y, help[i], 0x64667a);
    cv_font(kFontSans, 12, 0);
    cv_text(X + 28, y + 12, note, 0x9a2a20);
}
static void buttons(void)
{
    app_nbuttons = 0;
    const struct im_head *h = im_find(cur);
    if (view == V_MAIL) {
        app_add_button(B_GET, B_PUSH, 10, 9, 84, 24, "Get Mail");
        app_add_button(B_WRITE, B_PUSH, 100, 9, 70, 24, "Write");
        app_add_button(B_REPLY, B_PUSH, 190, 9, 70, 24, "Reply");
        app_add_button(B_REPLYALL, B_PUSH, 266, 9, 90, 24, "Reply to All");
        app_add_button(B_FORWARD, B_PUSH, 362, 9, 80, 24, "Forward");
        app_add_button(B_BIN, B_PUSH, 462, 9, 70, 24, "Delete");
        app_button(B_GET)->off = !has_account() || (im.step != IM_OFF && im.step != IM_READY);
        app_button(B_WRITE)->off = !has_account();
        app_button(B_REPLY)->off = app_button(B_REPLYALL)->off = app_button(B_FORWARD)->off = !h || shown != cur;
        app_button(B_BIN)->off = !h;
        if (link_at >= 0 && shown == cur) {
            app_add_button(B_OPENLINK, B_PUSH, W - 284, paper.y + paper.h + 3, 78, 20, "Open");
            app_button(B_OPENLINK)->off = !ml_begins(look.linktext + look.link[link_at], "http");
            app_add_button(B_COPYLINK, B_PUSH, W - 200, paper.y + paper.h + 3, 110, 20, "Copy Address");
            app_add_button(B_NOLINK, B_PUSH, W - 82, paper.y + paper.h + 3, 70, 20, "Close");
        }
        if (older_y() >= 0)
            app_add_button(B_OLDER, B_PUSH, X + RW / 2 - 80, older_y() + 1, 160, 18, "Fetch Older Letters");
    } else if (view == V_WRITE) {
        app_add_button(B_SEND, B_PUSH, 10, 9, 84, 24, sm.step ? "Sending\xc9" : "Send");
        app_add_button(B_ATTACH, B_PUSH, 190, 9, 110, 24, "Add a File\xc9");
        app_add_button(B_LATER, B_PUSH, 306, 9, 130, 24, "Finish It Later");
        app_add_button(B_THROW, B_PUSH, 462, 9, 100, 24, "Throw Away");
        app_button(B_SEND)->off = sm.step || !out.f[L_TO][0];
        app_button(B_ATTACH)->off = sm.step || adds == (int)ARRAY_SIZE(add);
        app_button(B_THROW)->off = sm.step != 0;
    } else {
        app_add_button(B_KEEPPASS, B_CHECK, X + 150, BAR + 52 + 32 * 3 - 4, 300, 20, "Keep the password on this card");
        app_button(B_KEEPPASS)->on = set.keep != 0;
        app_add_button(B_DONE, B_PUSH, W - 120, H - FOOT - 38, 100, 26, "Done");
        app_button(B_DONE)->off = !account[A_ADDRESS][0] || !account[A_PASS][0] || !account[A_IN][0] || !account[A_OUT][0];
    }
    app_add_button(B_ACCOUNT, B_PUSH, 10, H - FOOT - 34, LW - 20, 24, view == V_ACCOUNT ? "Back" : "Account\xc9");
}
static void draw(void)
{
    bool front = FrontWindow() == app_win;
    if (view == V_MAIL) {
        draw_reading(front);
        draw_list(front && focus < 0);
    } else if (view == V_WRITE)
        draw_writing(front);
    else
        draw_account(front);
    draw_folders();
    bar(0, 0, W, BAR - 1);
    cv_rect(0, BAR - 1, W, 1, 0xc6c8da);
    if (view == V_MAIL) {
        cv_font(kFontSans, 12, 0);
        app_field_draw(&find_field, W - 200, 10, 188, 22, front && finding);
        if (!find[0] && !finding)
            cv_text(W - 190, 25, "Find in this list", 0xa4a6b4);
    }
    bar(0, H - FOOT, W, FOOT);
    cv_rect(0, H - FOOT, W, 1, 0xc6c8da);
    bool on = im.step == IM_READY;
    cv_disc(14, H - 11, 4, on ? 0x66dc6a : im.step ? 0xffd45c : 0xc4c6d0, on ? 0x209a38 : im.step ? 0xe09a18 : 0x9c9eaa);
    cv_font(kFontSans, 11, 0);
    char t[320];
    if (status[0] || !on)
        ksnprintf(t, sizeof t, "%s", status[0] ? status : im.step ? "Signing in\xc9" : "Not signed in.");
    else {
        int fresh = 0;
        for (int i = 0; i < im_heads; i++)
            fresh += !im_head[i].seen;
        ksnprintf(t, sizeof t, "%s: %d letter%s%s", im.want >= 0 && im.want < im_folders ? im_folder[im.want].name : "", im.exists, im.exists == 1 ? "" : "s", im_busy() ? "\xc9" : "");
        if (fresh)
            ksnprintf(t + strlen(t), sizeof t - strlen(t), ", %d unread", fresh);
    }
    fit(26, H - 7, W - 40, t, trouble && status[0] ? 0x9a2018 : 0x44465a);
    buttons();
    app_draw_buttons();
    if (grab == 2 && drag_x >= 0)
        envelope(drag_x - 10, drag_y - 7, 22, 15, false);
}

/* ---- doing things ---- */
static void choose(uint32_t uid)
{
    cur = uid;
    link_at = -1;
    if (shown != cur)
        shown = 0;
    if (cur && shown != cur && im.step == IM_READY) {
        asked = cur;
        im_fetch(cur);
        if (!trouble)
            status[0] = 0;
    }
    for (int r = 0; r < rows; r++) {    /* in view */
        int see = (LISTH - 20) / ROW;
        if (im_head[row_of[r]].uid == uid)
            list_top = r < list_top ? r : r >= list_top + see ? r - see + 1 : list_top;
    }
    trouble = false;
    app_dirty = true;
}
static int row_now(void)
{
    for (int r = 0; r < rows; r++)
        if (im_head[row_of[r]].uid == cur)
            return r;
    return -1;
}
static void go_folder(int i)
{
    if (im.step != IM_READY || i < 0 || i >= im_folders)
        return;
    cur = shown = asked = 0;
    link_at = -1;
    list_top = 0;
    find[0] = 0;
    say("", false);
    im_open(i);
}
static void put_in(int folder)          /* the chosen letter; the next one is chosen */
{
    int r = row_now();
    if (r < 0 || im.step != IM_READY || folder == im.want)
        return;
    uint32_t was = cur, next = r + 1 < rows ? im_head[row_of[r + 1]].uid : r ? im_head[row_of[r - 1]].uid : 0;
    im_put(was, folder);
    lay_rows();
    choose(next);
}
static void bin(void)
{
    if (row_now() < 0)
        return;
    int t = im_kind(FO_TRASH);
    if (t >= 0 && t != im.want)
        put_in(t);
    else if (CautionAlert(130, NULL) == 1)     /* it is in the Trash already, or there is none: gone for good */
        put_in(-1);
}
static void mark(bool star_it)
{
    struct im_head *h = im_find(cur);
    if (h && im.step == IM_READY)
        im_mark(cur, star_it ? (h->starred ? "-FLAGS.SILENT (\\Flagged)" : "+FLAGS.SILENT (\\Flagged)") : (h->seen ? "-FLAGS.SILENT (\\Seen)" : "+FLAGS.SILENT (\\Seen)"));
    app_dirty = true;
}
static void go_write(void) { view = V_WRITE; note[0] = 0; app_dirty = true; }
static bool begun(void) { return out.f[L_TO][0] || out.f[L_SUBJECT][0] || adds || (writing.n && !set.sign[0]) || writing.n > (int)strlen(set.sign) + 8; }
static bool may_start(void)             /* a half-written one is not lost without a word */
{
    if (sm.step) {
        say("One letter at a time: another is still being sent.", true);
        return false;
    }
    return !begun() || CautionAlert(131, NULL) == 1;
}
static void write_new(void)
{
    if (!begun())
        new_letter();
    go_write();
    focus = L_TO;
}
static void answer(bool all, bool forward)
{
    char d[60];
    if (shown != cur || !cur || !may_start())
        return;
    new_letter();
    static char body[60000];
    int k = 0;
    const char *re = forward ? "Fwd: " : "Re: ";
    ksnprintf(out.f[L_SUBJECT], sizeof out.f[0], "%s%s", ml_begins(its_subject, re) || (forward && ml_begins(its_subject, "Fw: ")) ? "" : re, its_subject);
    when(its_date, d, sizeof d, true);
    if (forward) {
        k = ksnprintf(body, 4000, "\n\n---------- Forwarded letter ----------\nFrom: %s\nDate: %s\nSubject: %s\nTo: %s\n\n", more_info[0], d, its_subject, more_info[1]);
    } else {
        ksnprintf(out.f[L_TO], sizeof out.f[0], "%s", more_info[3][0] ? more_info[3] : more_info[0]);
        if (all) {                      /* everyone else, once */
            int n = 0;
            for (int f = 1; f < 3; f++) {
                char name[100], addr[210], one[330];
                int at = 0;
                while (ml_person_raw(more_info[f], &at, name, sizeof name, addr, sizeof addr)) {
                    if (!ml_address_ok(addr) || ml_is(addr, set.f[A_ADDRESS]) || holds(out.f[L_TO], addr) || holds(out.f[L_CC], addr))
                        continue;
                    ksnprintf(one, sizeof one, name[0] ? "%s\"%s\" <%s>" : "%s%s%s", n ? ", " : "", name, addr);
                    if (n + (int)strlen(one) < (int)sizeof out.f[0] - 1)
                        n += ksnprintf(out.f[L_CC] + n, sizeof out.f[0] - (size_t)n, "%s", one);
                }
            }
        }
        const struct im_head *h = im_find(cur);
        k = ksnprintf(body, 1000, "\n\nOn %s, %s wrote:\n> ", d, h ? h->from : more_info[0]);
        ksnprintf(out.reply, sizeof out.reply, "%s", its_id);
        ksnprintf(out.refs, sizeof out.refs, "%s", (int)strlen(its_refs) < (int)sizeof out.refs - 300 ? its_refs : "");
        out.answers = cur;
    }
    for (int i = 0; i < look.n && k < (int)sizeof body - 4; i++) {
        if (words[i] == '\1' || words[i] == '\2')
            continue;
        body[k++] = words[i];
        if (words[i] == '\n' && !forward)
            body[k++] = '>', body[k++] = ' ';
    }
    writing.from = writing.to = 0;
    char sign[260];
    int ns = MIN(writing.n, (int)sizeof sign);
    memcpy(sign, out.body, (size_t)ns);
    writing.n = 0;
    out.body[0] = 0;
    sh_put(&writing, body, k);
    sh_put(&writing, sign, ns);
    writing.from = writing.to = writing.top = 0;
    for (int i = 0; i < L_FIELDS; i++)
        l_field[i].caret = 999;
    go_write();
    focus = forward ? L_TO : L_FIELDS;
    if (forward && look.files)
        ksnprintf(note, sizeof note, "The files in that letter don't go along. To send them, save them first and add them here.");
}
static void send(void)
{
    char wrong[220], t[600], date[60], id[260], user[130];
    static char people[1700];
    if (sm.step || copy_pending()) {
        if (!sm.step)
            ksnprintf(note, sizeof note, "The last letter is still being filed. Try again in a moment.");
        return;
    }
    note[0] = 0;
    int a = ml_people_ok(out.f[L_TO], wrong, sizeof wrong), b = a < 0 ? 0 : ml_people_ok(out.f[L_CC], wrong, sizeof wrong);
    if (a < 0 || b < 0) {
        ksnprintf(note, sizeof note, "This does not look like an address: %s", wrong);
        return;
    }
    if (!a) {
        ksnprintf(note, sizeof note, "Who is it to?");
        return;
    }
    int64_t now = NFClockUTC();
    uint32_t r1 = (uint32_t)cv_rand(1 << 30), r2 = TickCount();
    ml_put_date(date, sizeof date, now ? now : (int64_t)NFClockNow() - 2082844800, now != 0);
    const char *at = set.f[A_ADDRESS];
    while (*at && *at != '@')
        at++;
    ksnprintf(id, sizeof id, "<%08x%08x.%08x%s>", (unsigned)NFClockNow(), (unsigned)r1, (unsigned)r2, at);
    struct ml_send file[ARRAY_SIZE(add)];
    for (int i = 0; i < adds; i++)
        file[i] = (struct ml_send){ add[i].name, pool + add[i].at, add[i].n };
    struct ml_letter l = { set.f[A_NAME], set.f[A_ADDRESS], out.f[L_TO], out.f[L_CC], out.f[L_SUBJECT], out.body, out.reply, out.refs, date, id, file, adds };
    int n = ml_write(po_out, sizeof po_out, &l);
    if (n < 0) {
        ksnprintf(note, sizeof note, "The letter is too big to send.");
        return;
    }
    ksnprintf(people, sizeof people, "%s, %s", out.f[L_TO], out.f[L_CC]);
    know_all(out.f[L_CC]);
    know_all(out.f[L_TO]);
    app_save("Letterbox People", known, (int32_t)strlen(known));
    save_letter();
    say("Sending\xc9", false);
    view = V_MAIL;
    focus = -1;
    ksnprintf(t, sizeof t, "%s", set.f[A_ADDRESS]);
    sm_begin(set.f[A_OUT], login(false, user, sizeof user), set.f[A_PASS], t, people, n);
}
static void attach(void)
{
    StandardFileReply r;
    int16_t ref;
    StandardGetFile(NULL, -1, NULL, &r);
    app_dirty = true;
    if (!r.sfGood || adds == (int)ARRAY_SIZE(add) || FSpOpenDF(&r.sfFile, fsRdPerm, &ref))
        return;
    int32_t n = (int32_t)sizeof pool - pooled;
    OSErr e = FSRead(ref, &n, pool + pooled);
    FSClose(ref);
    if (e != eofErr && e != noErr) {
        ksnprintf(note, sizeof note, "That file could not be read.");
    } else if (n == (int32_t)sizeof pool - pooled) {
        ksnprintf(note, sizeof note, "That is too much: the files of a letter may come to 2.5 MB.");
    } else {
        int len = MIN((int)r.sfFile.name[0], 63);
        memcpy(add[adds].name, r.sfFile.name + 1, (size_t)len);
        add[adds].name[len] = 0;
        add[adds].at = pooled;
        add[adds++].n = n;
        pooled += n;
        note[0] = 0;
    }
}
static void remove_file(int i)
{
    int n = add[i].n, at = add[i].at;
    memmove(pool + at, pool + at + n, (size_t)(pooled - at - n));
    pooled -= n;
    adds--;
    for (; i < adds; i++) {
        add[i] = add[i + 1];
        add[i].at -= n;
    }
}
static void keep_file(int i)            /* one that came with a letter */
{
    StandardFileReply r;
    uint8_t name[64], ask[40];
    if (shown != cur || i < 0 || i >= look.files)
        return;
    if (sm.step || copy_pending()) {    /* it is unpacked where letters to send are put together */
        say("A letter is being sent. Try again in a moment.", true);
        return;
    }
    int len = MIN((int)strlen(look.file[i].name), 31);
    const char *nm = look.file[i].name;
    int dot = (int)strlen(nm);          /* a long name is cut in front of its ending */
    while (dot > 0 && nm[dot] != '.')
        dot--;
    int tail = (int)strlen(nm) - dot;
    name[0] = (uint8_t)len;
    memcpy(name + 1, nm, (size_t)len);
    if ((int)strlen(nm) > 31 && dot && tail < 12)
        memcpy(name + 1 + 31 - tail, nm + dot, (size_t)tail);
    const char *q = "Save this file as:";
    ask[0] = (uint8_t)strlen(q);
    memcpy(ask + 1, q, ask[0]);
    StandardPutFile(ask, name, &r);
    app_dirty = true;
    if (!r.sfGood)
        return;
    int n = MIN(look.file[i].n, (int)sizeof po_out);
    memcpy(po_out, raw + look.file[i].at, (size_t)n);
    n = ml_unpack(po_out, n, look.file[i].enc);
    const char *ty = look.file[i].type;
    OSType type = ml_is(ty, "image/jpeg") ? FOUR_CC('J', 'P', 'E', 'G') : ml_is(ty, "image/png") ? FOUR_CC('P', 'N', 'G', 'f') : ml_is(ty, "image/gif") ? FOUR_CC('G', 'I', 'F', 'f') :
                  ml_begins(ty, "text/") ? FOUR_CC('T', 'E', 'X', 'T') : FOUR_CC('B', 'I', 'N', 'A');
    OSErr e = app_write(&r.sfFile, po_out, n, FOUR_CC('?', '?', '?', '?'), type);
    if (!e && cut_short && i == look.files - 1)
        say("Saved, but the letter was too big to fetch whole, so the end of the file is missing.", true);
    else
        say(e ? "The file could not be saved. Is the card full?" : "Saved.", e != 0);
}

static void save_as_text(void)          /* the letter chosen, with who it is from and when */
{
    static char t[sizeof words + 4000];
    StandardFileReply r;
    uint8_t name[64], ask[40];
    char d[60], s[40];
    const struct im_head *h = im_find(cur);
    if (!h || shown != cur)
        return;
    int k = 0;
    for (const char *p = h->subject[0] ? h->subject : "Letter"; *p && k < 30; p++)
        if (*p != ':' && *p != '/' && *p != '\\' && *p != '?' && *p != '*' && *p != '"' && *p != '<' && *p != '>' && *p != '|')
            s[k++] = *p;
    s[k] = 0;
    nf_pstr(name, s);
    nf_pstr(ask, "Save this letter as:");
    StandardPutFile(ask, name, &r);
    app_dirty = true;
    if (!r.sfGood)
        return;
    when(h->date, d, sizeof d, true);
    int n = ksnprintf(t, sizeof t, "From: %s <%s>\nTo: %s\nDate: %s\nSubject: %s\n\n", h->from, h->addr, more_info[1], d, h->subject);
    int m = MIN(paper.n, (int)sizeof t - n);
    memcpy(t + n, paper.s, (size_t)m);
    n += m;
    for (int i = 0; i < n; i++)
        if (t[i] == '\n')
            t[i] = '\r';
    OSErr e = app_write(&r.sfFile, t, n, FOUR_CC('t', 't', 'x', 't'), FOUR_CC('T', 'E', 'X', 'T'));
    say(e ? "The letter could not be saved. Is the card full?" : "Saved.", e != 0);
}
static void go_account(void)
{
    if (view != V_ACCOUNT)
        back_view = view;
    view = V_ACCOUNT;
    note[0] = 0;
    memcpy(account, set.f, sizeof account);
    for (int i = 0; i < A_FIELDS; i++)
        a_field[i] = (struct app_field){ account[i], 128, 999 };
    focus = !account[A_NAME][0] ? A_NAME : A_PASS;
    app_dirty = true;
}
static void trim(char *s)
{
    int a = 0, n = (int)strlen(s);
    while (s[a] == ' ')
        a++;
    while (n > a && (uint8_t)s[n - 1] <= 32)
        n--;
    memmove(s, s + a, (size_t)(n - a));
    s[n - a] = 0;
}
static void done_account(void)
{
    char wrong[130];
    for (int i = 0; i < A_FIELDS; i++)
        if (i != A_PASS)
            trim(account[i]);
    if (ml_begins(account[A_IN], "imap.gmail.com")) {          /* Google shows it in four groups */
        int k = 0;
        for (int i = 0; account[A_PASS][i]; i++)
            if (account[A_PASS][i] != ' ')
                account[A_PASS][k++] = account[A_PASS][i];
        account[A_PASS][k] = 0;
    }
    a_field[A_PASS].caret = 999;
    const struct maker *m = maker_of(account[A_ADDRESS]);
    if (!ml_address_ok(account[A_ADDRESS]))
        ksnprintf(note, sizeof note, "The e-mail address does not look right.");
    else if (m && !m->in[0] && !account[A_IN][0])
        ksnprintf(note, sizeof note, "This address can't be used here.");
    else if (!account[A_IN][0] || !account[A_OUT][0] || !account[A_PASS][0])
        ksnprintf(note, sizeof note, "Something is still missing.");
    else {
        (void)wrong;
        memcpy(set.f, account, sizeof account);
        memset(account, 0, sizeof account);
        save_settings();
        im_off();
        im.want = -1;
        im_heads = im_folders = 0;
        cur = shown = asked = 0;
        view = back_view == V_ACCOUNT ? V_MAIL : back_view;
        focus = view == V_WRITE ? L_FIELDS : -1;
        connect();
    }
    app_dirty = true;
}
static void get_mail(void)
{
    if (im.step == IM_OFF) {
        im_folders = im_heads = 0;
        cur = shown = 0;
        connect();
    } else if (im.step == IM_READY) {
        im_add((struct im_job){ .kind = J_NOOP }, false);
        say("", false);
    }
}
static void button(int id)
{
    switch (id) {
    case B_GET: get_mail(); break;
    case B_WRITE: write_new(); break;
    case B_REPLY: answer(false, false); break;
    case B_REPLYALL: answer(true, false); break;
    case B_FORWARD: answer(false, true); break;
    case B_BIN: bin(); break;
    case B_SEND: send(); break;
    case B_ATTACH: attach(); break;
    case B_LATER:
        save_letter();
        view = V_MAIL;
        focus = -1;
        say("The letter is kept: Write goes on with it.", false);
        break;
    case B_THROW:
        if (!begun() || CautionAlert(131, NULL) == 1) {
            new_letter();
            save_letter();
            view = V_MAIL;
            focus = -1;
        }
        break;
    case B_DONE: done_account(); break;
    case B_KEEPPASS: set.keep = !set.keep; break;
    case B_ACCOUNT:
        if (view == V_ACCOUNT) {
            memset(account, 0, sizeof account);
            view = back_view;
            focus = view == V_WRITE ? L_FIELDS : -1;
        } else
            go_account();
        break;
    case B_NOLINK: link_at = -1; break;
    case B_OLDER: im_older(); break;
    case B_OPENLINK:
        if (web_open("Letterbox", look.linktext + look.link[link_at]))
            say("Opening it in the Web Browser.", false);
        else
            say("The Web Browser couldn't be opened. Copy the address instead.", true);
        link_at = -1;
        break;
    case B_COPYLINK: {
        const char *s = look.linktext + look.link[link_at];
        int n = (int)strlen(s);
        Ptr p = NewPtr(n);
        if (p) {
            memcpy(G(p), s, (size_t)n);
            ZeroScrap();
            PutScrap(n, FOUR_CC('T', 'E', 'X', 'T'), p);
            DisposePtr(p);
            say("Copied. Paste it into the Web Browser's address line to go there.", false);
        }
        link_at = -1;
        break;
    }
    }
    app_dirty = true;
}
static void press(int x, int y, int clicks, int mods)
{
    bool shift = (mods & shiftKey) != 0;
    grab = 0;
    drag_x = -1;
    finding = false;
    app_dirty = true;
    if (x < LW && y >= BAR) {
        int i = (y - BAR - 6) / 22;
        if (y >= BAR + 6 && i < im_folders && y < H - FOOT - 46) {
            if (view == V_WRITE)
                save_letter();
            if (view != V_ACCOUNT)
                view = V_MAIL, focus = -1;
            if (view == V_MAIL)
                go_folder(i);
        }
        return;
    }
    if (view == V_MAIL) {
        focus = -1;
        if (y < BAR) {
            finding = x >= W - 200;
        } else if (y < BAR + LISTH) {
            int r = (y - BAR - 20) / ROW + list_top;
            if (x >= W - 14) {
                grab = 4;
                grab_from = y;
            } else if (y >= BAR + 20 && r < rows) {
                uint32_t uid = im_head[row_of[r]].uid;
                if (uid != cur)
                    choose(uid);
                if (x < X + 38 && x > X + 18)
                    mark(true);
                else
                    grab = 2, grab_from = x * 4096 + y;
            }
        } else if (shown == cur && cur) {
            int c = chips(false, x, y), l = sh_link(&paper, x, y);
            if (c >= 0)
                keep_file(c);
            else if (y >= paper.y && y < paper.y + paper.h) {
                if (x >= W - 13)
                    grab = 3, grab_from = y;
                else {
                    if (l >= 0 && l < look.links)
                        link_at = l;
                    grab = 1;
                    sh_press(&paper, x, y, clicks, shift);
                }
            }
        }
    } else if (view == V_WRITE) {
        if (y < writing.y) {
            for (int i = 0; i < L_FIELDS; i++)
                if (y >= BAR + 8 + i * 28 && y < BAR + 31 + i * 28)
                    focus = i, l_field[i].caret = 999;
        } else if (y < writing.y + writing.h) {
            focus = L_FIELDS;
            if (x >= W - 13)
                grab = 3, grab_from = y;
            else {
                int a, b;
                char t[42];
                grab = 1, sh_press(&writing, x, y, clicks, shift);
                if ((mods & controlKey) && !sm.step && sh_doubt(&writing, writing.to, &a, &b)) {
                    grab = 0;
                    writing.from = a, writing.to = b;
                    int l = sh_line_of(&writing, a), k = sp_menu(writing.s + a, b - a, writing.x + 12 + sh_across(&writing, l, a), writing.y + 26 + l * SH_LINE - writing.top, 0, t);
                    if (k == SP_CHANGE)
                        sh_put(&writing, t, (int)strlen(t));
                }
            }
        } else if (adds && !sm.step) {
            int cx = X + 12;
            char t[120], z[20];
            cv_font(kFontSans, 11, 0);
            for (int i = 0; i < adds; i++) {
                size_text(z, sizeof z, add[i].n);
                ksnprintf(t, sizeof t, "%s, %s  \xa5 remove", add[i].name, z);
                int w = MIN(cv_width(t) + 18, 220);
                if (x >= cx && x < cx + w) {
                    remove_file(i);
                    break;
                }
                cx += w + 6;
            }
        }
    } else {
        int fy = BAR + 52;
        for (int i = 0; i < A_FIELDS; i++) {
            if (y >= fy && y < fy + 24 && x > X + 40 && x < X + 560)
                focus = i;
            fy += i == A_PASS ? 56 : 32;
        }
    }
}
static void drag(int x, int y)
{
    if (grab == 1) {
        sh_drag(sheet(), x, y);
    } else if (grab == 2 && (drag_x >= 0 || ABS(x - grab_from / 4096) + ABS(y - grab_from % 4096) > 8)) {
        if (drag_x != x || drag_y != y)
            app_dirty = true;
        drag_x = MAX(x, 0);
        drag_y = y;
        int i = (y - BAR - 6) / 22;
        over_folder = x >= 0 && x < LW && y >= BAR + 6 && i < im_folders && i != im.want ? i : -1;
    } else if (grab == 3 && y != grab_from) {
        struct sheet *t = sheet();
        sh_scroll(t, (int)((int64_t)(y - grab_from) * (t->lines * SH_LINE + 16) / MAX(t->h, 1)));
        grab_from = y;
    } else if (grab == 4) {
        int step = (y - grab_from) * (rows + 1) / (LISTH - 24);
        if (step) {
            list_top += step;
            grab_from = y;
            app_dirty = true;
        }
    }
}
static void release(int x, int y)
{
    (void)x, (void)y;
    int to = over_folder;
    bool moved = grab == 2 && drag_x >= 0;
    grab = 0;
    drag_x = over_folder = -1;
    if (moved && to >= 0)
        put_in(to);
    app_dirty = true;
}
static struct app_field *active(void)
{
    return view == V_MAIL ? (finding ? &find_field : NULL) : view == V_WRITE ? (focus >= 0 && focus < L_FIELDS ? &l_field[focus] : NULL) : focus >= 0 && focus < A_FIELDS ? &a_field[focus] : NULL;
}
static void typed(struct app_field *f, int ch)
{
    if (!app_field_key(f, ch))
        return;
    if (f == &a_field[A_ADDRESS])
        guess_servers();
    if (f == &a_field[A_ADDRESS])
        a_field[A_IN].caret = a_field[A_OUT].caret = 999;
    if (f == &find_field)
        list_top = 0;
}
static void key(int ch, int vk, int mods)
{
    (void)vk;
    bool shift = (mods & shiftKey) != 0;
    struct app_field *f = active();
    int n = view == V_WRITE ? L_FIELDS + 1 : A_FIELDS;
    app_dirty = true;
    if (ch == 9 && !shift && take_guess())
        return;
    if (view != V_MAIL && (ch == 9 || ((ch == 13 || ch == 3) && f)) && !(view == V_WRITE && focus == L_FIELDS && !shift)) {
        if (view == V_ACCOUNT && ch != 9 && focus >= A_PASS)
            done_account();
        else
            focus = (MAX(focus, 0) + (shift && ch == 9 ? n - 1 : 1)) % n;
        return;
    }
    if (ch == 27) {
        if (view == V_MAIL)
            finding = false, find[0] = 0, link_at = -1;
        else
            button(view == V_WRITE ? B_LATER : B_ACCOUNT);
        return;
    }
    if (f) {
        if (view == V_MAIL && (ch == 13 || ch == 3 || ch == 31))
            finding = false;
        else
            typed(f, ch);
        return;
    }
    struct sheet *t = sheet();
    if (ch == 11 || ch == 12) {
        sh_scroll(t, (ch == 11 ? -1 : 1) * (t->h - 32));
    } else if (view == V_WRITE) {
        if (focus == L_FIELDS && !sm.step)
            sh_key(t, ch, shift);
    } else if (view == V_MAIL) {
        int r = row_now();
        if ((ch == 30 || ch == 31) && rows)
            choose(im_head[row_of[MIN(MAX(r + (r < 0 ? 1 : ch == 30 ? -1 : 1), 0), rows - 1)]].uid);
        else if (ch == 8 || ch == 127)
            bin();
        else if (ch == ' ')
            sh_scroll(t, (shift ? -1 : 1) * (t->h - 32));
    }
}
static void to_clip(const char *s, int n)
{
    Ptr p = n > 0 ? NewPtr(n) : 0;
    if (!p)
        return;
    memcpy(G(p), s, (size_t)n);
    ZeroScrap();
    PutScrap(n, FOUR_CC('T', 'E', 'X', 'T'), p);
    DisposePtr(p);
}
static void copy_out(bool cut)
{
    static char t[500000];
    struct app_field *f = active();
    if (f == &a_field[A_PASS])
        return;                         /* it doesn't come out again */
    if (f)
        to_clip(f->s, (int)strlen(f->s));
    else
        to_clip(t, sh_copy(sheet(), t, sizeof t));
    if (cut && f)
        f->s[0] = 0, f->caret = 0;
    else if (cut && view == V_WRITE && !sm.step)
        sh_put(&writing, "", 0);
}
static void paste(void)
{
    static char t[60000];
    uint32_t off;
    struct app_field *f = active();
    Handle h = NewHandle(0);
    int n = h ? GetScrap(h, FOUR_CC('T', 'E', 'X', 'T'), &off) : 0, k = 0;
    const uint8_t *p = n > 0 ? G(rd32(h)) : NULL;
    for (int i = 0; i < n && k < (int)sizeof t; i++) {
        uint8_t c = p[i];
        if (c == '\r' && i + 1 < n && p[i + 1] == '\n')
            continue;
        if (c >= 32 || c == '\r' || c == '\n')
            t[k++] = c == '\r' ? '\n' : (char)c;
    }
    if (h)
        DisposeHandle(h);
    if (f)
        for (int i = 0; i < MIN(k, 790); i++)
            typed(f, t[i] == '\n' ? ' ' : (uint8_t)t[i]);
    else if (view == V_WRITE && !sm.step)
        sh_put(&writing, t, k);
    app_dirty = true;
}
static void menus(void)
{
    MenuHandle fi = GetMenuHandle(M_FILE), e = GetMenuHandle(M_EDIT), l = GetMenuHandle(M_LETTER);
    const struct im_head *h = im_find(cur);
    bool mail = view == V_MAIL, here = mail && h && shown == cur, text = active() || (view != V_ACCOUNT && sheet()->from != sheet()->to), edits = active() || (view == V_WRITE && focus == L_FIELDS);
    struct { MenuHandle m; int item; bool on; } all[] = {
        { fi, I_WRITE, has_account() && view != V_WRITE }, { fi, I_GET, has_account() && (im.step == IM_OFF || im.step == IM_READY) }, { fi, I_KEEP, here && look.files }, { fi, I_SAVE, here }, { fi, I_ACCOUNT, view != V_ACCOUNT },
        { e, I_CUT, edits && text }, { e, I_COPY, text }, { e, I_PASTE, edits }, { e, I_ALL, view != V_ACCOUNT && !active() }, { e, I_FIND, mail },
        { l, I_REPLY, here }, { l, I_REPLYALL, here }, { l, I_FORWARD, here }, { l, I_UNREAD, mail && h }, { l, I_STAR, mail && h }, { l, I_BIN, mail && h }, { l, I_OLDER, mail && im.low > 1 } };
    for (int i = 0; i < (int)ARRAY_SIZE(all); i++)
        (all[i].on ? EnableItem : DisableItem)(all[i].m, (int16_t)all[i].item);
    CheckItem(e, I_SPELL, sh_spell);
    SetMenuItemText(l, I_UNREAD, (const uint8_t *)(h && !h->seen ? "\014Mark as Read" : "\016Mark as Unread"));
    SetMenuItemText(l, I_STAR, (const uint8_t *)(h && h->starred ? "\013Remove Star" : "\010Add Star"));
}
static void command(int menu, int item)
{
    if (menu == M_FILE) {
        switch (item) {
        case I_WRITE: if (has_account()) write_new(); break;
        case I_GET: get_mail(); break;
        case I_KEEP: keep_file(0); break;
        case I_SAVE: save_as_text(); break;
        case I_ACCOUNT: go_account(); break;
        case I_QUIT: app_quit = true; break;
        }
    } else if (menu == M_EDIT) {
        switch (item) {
        case I_CUT: copy_out(true); break;
        case I_COPY: copy_out(false); break;
        case I_PASTE: paste(); break;
        case I_ALL: sheet()->from = 0; sheet()->to = sheet()->n; break;
        case I_SPELL: sh_spell = !sh_spell; break;
        case I_FIND: view = V_MAIL; finding = true; break;
        }
    } else if (menu == M_LETTER && view == V_MAIL) {
        switch (item) {
        case I_REPLY: answer(false, false); break;
        case I_REPLYALL: answer(true, false); break;
        case I_FORWARD: answer(false, true); break;
        case I_UNREAD: mark(false); break;
        case I_STAR: mark(true); break;
        case I_BIN: bin(); break;
        case I_OLDER: im_older(); break;
        }
    }
    app_dirty = true;
}

/* ---- for Find Anything (2.0): the inbox's letters, a line each; and the one it was asked for ---- */
static void list_kept(void)
{
    static char t[IM_MAX * 260];
    static uint32_t was;
    if (im.step != IM_READY || im_busy() || im.want || !set.keep)  /* (only of an account that is kept) */
        return;
    uint32_t sum = (uint32_t)im_heads;
    for (int i = 0; i < im_heads; i++)
        sum = sum * 31 + im_head[i].uid;
    if (sum == was)
        return;
    was = sum;
    int n = 0;
    for (int i = im_heads - 1; i >= 0 && n < (int)sizeof t - 260; i--) {
        const struct im_head *h = &im_head[i];
        int from = n;
        n += ksnprintf(t + n, 256, "%u\t%s\t%s", h->uid, h->from[0] ? h->from : h->addr, h->subject);
        for (int k = from, tabs = 0; k < n; k++)
            if ((uint8_t)t[k] < ' ' && !(t[k] == '\t' && tabs++ < 2))
                t[k] = ' ';
        t[n++] = '\n';
    }
    app_save("Letterbox List", t, n);
}
static uint32_t wanted;
static void asked_for(void)
{
    char t[16];
    int32_t n = app_load("Letterbox Open", t, sizeof t - 1);
    if (n <= 0)
        return;
    app_save("Letterbox Open", t, 0);
    wanted = 0;
    for (int i = 0; i < n && t[i] >= '0' && t[i] <= '9'; i++)
        wanted = wanted * 10 + (uint32_t)(t[i] - '0');
}
static void show_wanted(void)
{
    if (!wanted || view != V_MAIL || im.step != IM_READY || im_busy())
        return;
    if (im.want) {
        uint32_t w = wanted;
        go_folder(0);
        wanted = w;
        return;
    }
    find[0] = 0;
    lay_rows();
    if (im_find(wanted))
        choose(wanted);
    else
        say("That letter isn't in the inbox any more.", true);
    wanted = 0;
}

static void tick(void)
{
    static uint32_t before;
    im_step();
    sm_step();
    uint32_t now = (uint32_t)(im.step * 7 + im.tag * 131 + im_heads * 1031 + im.now.kind * 17 + im.jobs * 5 + sm.step * 3 + im.in / 60000 * 65537 + im_folders * 11);
    if (now != before)
        before = now, app_dirty = true;
    static uint32_t newest;                 /* the last letter seen in this folder: anything after it is new */
    static int newest_in = -1;
    if (im.step == IM_READY && !im_busy()) {
        uint32_t last = 0;
        int fresh = 0;
        for (int i = 0; i < im_heads; i++) {
            last = MAX(last, im_head[i].uid);
            fresh += im_head[i].uid > newest && !im_head[i].seen;
        }
        if (newest_in == im.want && newest && fresh)
            NFPostArrived((int16_t)MIN(fresh, 99));
        newest = newest_in == im.want ? MAX(newest, last) : last;
        newest_in = im.want;
    }
    static int step;
    if (step != im.step) {
        step = im.step;
        if (step == IM_READY && !trouble)
            status[0] = 0;
    }
    if (was_front != (FrontWindow() == app_win))
        was_front = !was_front, app_dirty = true, asked_for();
    list_kept();
    show_wanted();
    if (im.step == IM_OFF && has_account() && tried && trouble && TickCount() - tried > 3 * 3600 && !holds(status, "password"))
        connect();                      /* the line went: try again after three minutes */
    if (sending_seen != sm.step)
        sending_seen = sm.step, app_dirty = true;
}
static void start(void)
{
    if (app_load("Letterbox", &set, sizeof set) != (int32_t)sizeof set || set.magic != MAGIC) {
        memset(&set, 0, sizeof set);
        set.keep = 1;
    }
    for (int i = 0; i < A_FIELDS; i++)
        set.f[i][127] = 0;
    set.sign[255] = 0;
    new_letter();
    static char t[sizeof out];
    int head = (int)(out.body - (char *)&out), n = app_load("Letterbox Letter", t, sizeof t);
    if (n > head) {                     /* one that was not finished */
        memcpy(&out, t, (size_t)n);
        for (int i = 0; i < L_FIELDS; i++)
            out.f[i][799] = 0;
        out.reply[259] = out.refs[999] = 0;
        out.answers = 0;
        int k = out.magic == MAGIC ? MIN(MAX(out.n, 0), MIN(n - head, (int)sizeof out.body - 1)) : 0;
        out.body[k] = 0;
        if (out.magic != MAGIC)
            new_letter();
        else
            sh_set(&writing, k);
    }
    n = app_load("Letterbox People", known, sizeof known - 1);
    known[MAX(n, 0)] = 0;
    focus = -1;
    drag_x = -1;
    if (has_account())
        connect();
    else {
        go_account();
        back_view = V_MAIL;
        if (set.f[A_ADDRESS][0])
            ksnprintf(note, sizeof note, "Type the password to sign in.");
    }
}
static bool close_up(void)
{
    if (sm.step && CautionAlert(132, NULL) != 1)
        return false;
    save_letter();
    im_off();
    sm_off();
    memset(set.f[A_PASS], 0, 128);
    memset(account, 0, sizeof account);
    return true;
}

static void wheel(int x, int y, int n)          /* the mouse's wheel (1.0) */
{
    if (view == V_MAIL && x >= X && y >= BAR && y < BAR + LISTH)
        list_top = MAX(0, MIN(list_top + n * 2, rows - (LISTH - 20) / ROW)), app_dirty = true;
    else if (view == V_MAIL || view == V_WRITE)
        sh_scroll(sheet(), n * 3 * SH_LINE);
}

static void resized(void)
{
    writing.w = paper.w = RW;
    sh_lay(&writing);
    sh_lay(&paper);
    list_top = MAX(0, MIN(list_top, rows - (LISTH - 20) / ROW));
}
int main(void)
{
    static struct app a = { .name = "Letterbox", .creator = FOUR_CC('N', 'f', 'L', 't'), .w = W0, .h = H0, .fit = FIT_FLOW, .minw = 860, .minh = 480, .resized = resized, .period = 2, .background = true,
                            .start = start, .tick = tick, .draw = draw, .press = press, .drag = drag, .release = release, .key = key,
                            .menus = menus, .command = command, .close = close_up, .button = button };
    a.wheel = wheel;
    return app_run(&a);
}
