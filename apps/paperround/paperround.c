/*
 * Paper Round - the news, from the papers you choose (1.0; original code;
 * docs/PAPERROUND.md). It fetches RSS and Atom feeds (feed.h), keeps their
 * stories on the disk to be read without a network, and lays a front page
 * out of the newest. A story is drawn by the Web Browser's own page core.
 */
#include "apps/common/app.h"
#include "apps/common/letters.h"
#include "apps/browser/core.c"
#include "apps/browser/cookies.c"
#define BROWSER_AGENT "Mozilla/5.0 (Ninefold; ARM64) NinefoldPaperRound/1.0"
#ifdef PAPER_PRETEND                    /* tests/pretend/papers.h: the papers are files of the disk, for a machine without a network */
#include "tests/pretend/papers.h"
#else
#include "apps/browser/fetch.h"
#endif
#include "feed.h"
#pragma clang diagnostic ignored "-Wunused-function"

enum { W0 = 980, H0 = 680, TB = 46, FOOT = 22, SIDE = 196, SB = 14, LX = SIDE + 1, LW = 292, RX = LX + LW + 1, ROW = 62, SROW = 22 };
#define W (app->w)                      /* as the window is now (1.6) */
#define H (app->h)
#define RW (W - RX)
#define BODY (H - TB - FOOT)
#define SEEN (BODY / ROW)
#define SSEEN ((BODY - 8) / SROW)
enum { MAX_P = 64, KEEP = 100, MAX_LIST = (MAX_P + 1) * KEEP * 2, SAVED = MAX_P };
enum { BLACK = 0x1c1c26, DIM = 0x7a7e92, BLUE = 0x2f5fd0, PAPER = 0xfffdf7 };
enum { ST_STAY = 8 };                   /* read just now: it stays among the unread ones until another list is chosen */

/* ---- the papers ---- */
static struct paper {
    char url[400], title[80], folder[40], site[400], etag[120], mod[48], why[160];
    int64_t looked, wait;               /* when; not again before */
    bool named, dirty, wants, probe;    /* named by a person; its file is behind; to be fetched; never worked yet */
    int unread, count;
    struct pr_store st;
    Ptr mem;
} paper[MAX_P + 1];                     /* the last: what was saved */
static int npapers;
static char folders[MAX_P][40];
static bool shut[MAX_P];
static int nfolders;

static struct { int every, zoom; bool edwin, pictures, book; int off; char mute[200]; } set = { 30, 0, true, true, true, 0, "" };
static int64_t last_round;
static char status[260];
static uint32_t status_at;

/* what is chosen */
enum { S_FRONT, S_ALL, S_UNREAD, S_SAVED, S_FOLDER = 100, S_PAPER = 1000 };
static int source = S_FRONT, side_top;
static struct { int64_t date; int16_t p; int32_t at; } list[MAX_LIST];
static int nlist, top;
static int cur_p = -1;
static uint64_t cur_id;
static char find[60];
static struct app_field find_field = { find, sizeof find, 0 };
enum { F_NOTHING, F_FIND, F_A, F_B, F_C };
static int focus;

static void say(const char *s) { ksnprintf(status, sizeof status, "%s", s); status_at = TickCount(); app_dirty = true; }

/* ---- the time: UTC, seconds since 1970 ---- */
static int64_t now_utc(void)
{
    int64_t local = (int64_t)NFClockNow() - 2082844800, u = NFClockUTC();
    if (u > 0) {
        int64_t d = local - u;
        set.off = (int)((d + (d < 0 ? -450 : 450)) / 900 * 900);
    }
    return local - set.off;
}
static int64_t fetch_now(void) { return now_utc(); }
static void civil(int64_t t, int *y, int *m, int *d, int *wd)
{
    int64_t days = t / 86400;
    *wd = (int)((days + 4) % 7);
    int lo = 1970;
    while (pr_days(lo + 1, 1, 1) <= days)
        lo++;
    *y = lo;
    *m = 1;
    while (*m < 12 && pr_days(lo, *m + 1, 1) <= days)
        ++*m;
    *d = (int)(days - pr_days(lo, *m, 1)) + 1;
}
static const char *const months[] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
static const char *const weekdays[] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
static void when(int64_t t, char *out, int cap, bool full)
{
    int64_t now = now_utc(), ago = now - t;
    int y, m, d, wd, y2, m2, d2, wd2;
    if (!full && ago < 60) {
        ksnprintf(out, (size_t)cap, "Just now");
    } else if (!full && ago < 3600) {
        ksnprintf(out, (size_t)cap, "%d min", (int)(ago / 60));
    } else if (!full && ago < 86400) {
        ksnprintf(out, (size_t)cap, "%d h", (int)(ago / 3600));
    } else {
        civil(MAX(t + set.off, 0), &y, &m, &d, &wd);
        civil(MAX(now + set.off, 0), &y2, &m2, &d2, &wd2);
        int s = (int)(MAX(t + set.off, 0) % 86400);
        if (full)
            ksnprintf(out, (size_t)cap, "%s %d %s %d, %d:%02d", weekdays[wd], d, months[m - 1], y, s / 3600, s / 60 % 60);
        else if (y == y2)
            ksnprintf(out, (size_t)cap, "%d %c%c%c", d, months[m - 1][0], months[m - 1][1], months[m - 1][2]);
        else
            ksnprintf(out, (size_t)cap, "%d %c%c%c %d", d, months[m - 1][0], months[m - 1][1], months[m - 1][2], y);
    }
}

/* ---- the disk ---- */
#define PLACE "/boot/ninefold/Paper Round"
static bool file_of(const char *name, FSSpec *s)
{
    char p[120];
    int32_t dir;
    if (NFPathToSpec(PLACE, s) == fnfErr)
        FSpDirCreate(s, smSystemScript, &dir);
    ksnprintf(p, sizeof p, PLACE "/%s", name);
    OSErr e = NFPathToSpec(p, s);
    return !e || e == fnfErr;
}
static void name_of(int p, char *out, int cap)
{
    uint64_t h = pr_hash(paper[p].url, 0);
    if (p == SAVED)
        ksnprintf(out, (size_t)cap, "Saved Stories");
    else
        ksnprintf(out, (size_t)cap, "%08x%08x.news", (unsigned)(h >> 32), (unsigned)h);
}
#define MAGIC "PRnews1\n"
static char fresh_mem[640 * 1024] __attribute__((aligned(16)));
static bool hold(struct paper *a, const char *d, int n, int cap)       /* its stories are these now */
{
    Ptr m = NewPtr(cap + 16);
    if (!m)
        return false;
    char *c = (char *)Gn(m, (uint32_t)(cap + 16));
    memcpy(c, d, (size_t)n);
    if (a->mem)
        DisposePtr(a->mem);
    a->mem = m;
    a->st = (struct pr_store){ c, n, cap };
    return true;
}
static void read_news(int p)
{
    char name[40];
    FSSpec s;
    int16_t ref;
    name_of(p, name, sizeof name);
    int32_t n = sizeof fresh_mem, m = 8;
    char magic[8] = "";
    if (!file_of(name, &s) || FSpOpenDF(&s, fsRdPerm, &ref))
        return;
    FSRead(ref, &m, magic);
    OSErr e = m == 8 && !memcmp(magic, MAGIC, 8) ? FSRead(ref, &n, fresh_mem) : ioErr;
    FSClose(ref);
    if (e && e != eofErr)
        return;
    struct pr_store t = { fresh_mem, n, sizeof fresh_mem };
    pr_check(&t);
    hold(&paper[p], t.d, t.n, p == SAVED ? (int)sizeof fresh_mem : t.n);
}
static void write_news(int p)
{
    struct paper *a = &paper[p];
    char name[40];
    FSSpec s;
    int16_t ref;
    a->dirty = false;
    name_of(p, name, sizeof name);
    if (!file_of(name, &s))
        return;
    OSErr e = FSpCreate(&s, app->creator, FOUR_CC('n', 'e', 'w', 's'), smSystemScript);
    if ((e && e != dupFNErr) || FSpOpenDF(&s, fsRdWrPerm, &ref))
        return;
    int32_t m = 8, n = a->st.n;
    e = FSWrite(ref, &m, MAGIC);
    if (!e && n)
        e = FSWrite(ref, &n, a->st.d);
    if (!e)
        SetEOF(ref, a->st.n + 8);
    FSClose(ref);
    if (e)
        say("The disk wouldn't take the news: is it full?");
}
static char text_buf[256 * 1024];
static void save_papers(void)           /* the list of them, and the settings */
{
    int n = ksnprintf(text_buf, sizeof text_buf, "Paper Round 1\nset %d %d %d %d %d %d %d\nmute %s\n", set.every, set.zoom, set.edwin, set.pictures, set.book, set.off, 0, set.mute);
    for (int i = 0; i < npapers; i++) {
        const struct paper *a = &paper[i];
        char t[24];
        int64_t v = a->looked;
        ksnprintf(t, sizeof t, "%u", (unsigned)v);
        n += ksnprintf(text_buf + n, sizeof text_buf - (size_t)n, "paper %s\t%s\t%s\t%s\t%s\t%s\t%s\t%d\n", a->url, a->title, a->folder, a->site, a->etag, a->mod, t, a->named);
    }
    for (int i = 0; i < nfolders; i++)
        if (shut[i])
            n += ksnprintf(text_buf + n, sizeof text_buf - (size_t)n, "shut %s\n", folders[i]);
    app_save("Paper Round", text_buf, n);
}
static int number(const char **s)
{
    int v = 0, sign = 1;
    while (**s == ' ')
        ++*s;
    if (**s == '-')
        sign = -1, ++*s;
    while (bw_digit(**s))
        v = v * 10 + *(*s)++ - '0';
    return v * sign;
}
static void count(void);
static bool load_papers(void)
{
    static char keep_shut[MAX_P][40];
    int nshut = 0;
    int32_t n = app_load("Paper Round", text_buf, sizeof text_buf - 1);
    if (n <= 0 || !bw_starts(text_buf, (size_t)n, "paper round 1\n"))
        return false;
    text_buf[n] = 0;
    for (char *l = text_buf; *l;) {
        char *e = l;
        while (*e && *e != '\n')
            e++;
        char *next = *e ? e + 1 : e;
        *e = 0;
        const char *s = l + 4;
        if (!memcmp(l, "set ", 4)) {
            int a = number(&s), b = number(&s);     /* (MIN and MAX look at things twice) */
            set.every = MAX(a, 0);
            set.zoom = MIN(MAX(b, -1), 3);
            set.edwin = number(&s) != 0;
            set.pictures = number(&s) != 0;
            set.book = number(&s) != 0;
            set.off = number(&s);
        } else if (e - l > 5 && !memcmp(l, "mute ", 5)) {
            bw_copy(set.mute, sizeof set.mute, l + 5, -1);
        } else if (e - l > 5 && !memcmp(l, "shut ", 5) && nshut < MAX_P) {
            bw_copy(keep_shut[nshut++], 40, l + 5, -1);
        } else if (e - l > 6 && !memcmp(l, "paper ", 6) && npapers < MAX_P) {
            struct paper *a = &paper[npapers];
            char num[16] = "", nam[4] = "";
            struct { char *to; int cap; } part[8] = { { a->url, sizeof a->url }, { a->title, sizeof a->title }, { a->folder, sizeof a->folder }, { a->site, sizeof a->site },
                                                      { a->etag, sizeof a->etag }, { a->mod, sizeof a->mod }, { num, sizeof num }, { nam, sizeof nam } };
            char *q = l + 6;
            for (int k = 0; k < 8; k++) {
                char *t = q;
                while (*t && *t != '\t')
                    t++;
                bw_copy(part[k].to, part[k].cap, q, (int)(t - q));
                q = *t ? t + 1 : t;
            }
            for (const char *t = num; bw_digit(*t); t++)
                a->looked = a->looked * 10 + *t - '0';
            a->named = nam[0] == '1';
            if (a->url[0])
                npapers++;
        }
        l = next;
    }
    for (int i = 0; i < npapers; i++)
        read_news(i);
    count();
    for (int i = 0; i < nfolders; i++)
        for (int k = 0; k < nshut; k++)
            shut[i] = shut[i] || !strcmp(folders[i], keep_shut[k]);
    return true;
}

/* ---- which stories ---- */
static bool muted(const struct pr_rec *r) { return set.mute[0] && (pr_has(pr_part(r, PS_TITLE), set.mute) || pr_has(pr_part(r, PS_START), set.mute)); }
static int order(const char *a, const char *b)
{
    while (*a && bw_lower(*a) == bw_lower(*b))
        a++, b++;
    return (uint8_t)bw_lower(*a) - (uint8_t)bw_lower(*b);
}
static void count(void)                 /* unread ones, and the folders there are */
{
    static char was[MAX_P][40];
    static bool was_shut[MAX_P];
    int nwas = nfolders;
    memcpy(was, folders, sizeof was);
    memcpy(was_shut, shut, sizeof shut);
    nfolders = 0;
    for (int i = 0; i <= npapers; i++) {
        struct paper *a = &paper[i < npapers ? i : SAVED];
        a->unread = a->count = 0;
        for (struct pr_rec *r = NULL; (r = pr_next(&a->st, r)) != NULL;)
            if (i == npapers || !muted(r))
                a->count++, a->unread += !(r->flags & PR_READ);
        int k = 0;
        while (k < nfolders && strcmp(folders[k], a->folder))
            k++;
        if (i < npapers && a->folder[0] && k == nfolders)
            bw_copy(folders[nfolders++], 40, a->folder, -1);
    }
    for (int i = 1; i < nfolders; i++)          /* by name */
        for (int k = i; k && order(folders[k], folders[k - 1]) < 0; k--) {
            char t[40];
            memcpy(t, folders[k], 40), memcpy(folders[k], folders[k - 1], 40), memcpy(folders[k - 1], t, 40);
        }
    for (int i = 0; i < nfolders; i++) {
        shut[i] = false;
        for (int k = 0; k < nwas; k++)
            shut[i] = shut[i] || (was_shut[k] && !strcmp(was[k], folders[i]));
    }
}
static int all_unread(void)
{
    int n = 0;
    for (int i = 0; i < npapers; i++)
        n += paper[i].unread;
    return n;
}
static bool holds(const char *text, const char *what)
{
    int k = (int)strlen(what);
    for (; *text; text++) {
        int i = 0;
        while (i < k && text[i] && bw_lower(text[i]) == bw_lower(what[i]))
            i++;
        if (i == k)
            return true;
    }
    return !k;
}
static bool in_source(int p)
{
    if (source == S_SAVED)
        return p == SAVED;
    if (p >= npapers)
        return false;
    if (source >= S_PAPER)
        return p == source - S_PAPER;
    if (source >= S_FOLDER)
        return source - S_FOLDER < nfolders && !strcmp(paper[p].folder, folders[source - S_FOLDER]);
    return true;
}
static void sift(int i, int n)
{
    for (int k; (k = i * 2 + 1) < n; i = k) {
        k += k + 1 < n && list[k + 1].date < list[k].date;
        if (list[i].date <= list[k].date)
            return;
        __typeof__(list[0]) t = list[i];
        list[i] = list[k];
        list[k] = t;
    }
}
static int cur_row(void)
{
    for (int i = 0; i < nlist; i++)
        if (list[i].p == cur_p && pr_at(&paper[cur_p].st, list[i].at)->id == cur_id)
            return i;
    return -1;
}
static struct pr_rec *cur_rec(void) { return cur_p >= 0 ? pr_find(&paper[cur_p].st, cur_id) : NULL; }
static void build(void)
{
    nlist = 0;
    for (int p = 0; p <= SAVED; p++) {
        if (!in_source(p))
            continue;
        for (struct pr_rec *r = NULL; (r = pr_next(&paper[p].st, r)) != NULL && nlist < MAX_LIST;) {
            if (source == S_UNREAD && r->flags & PR_READ && !(r->flags & ST_STAY))
                continue;
            if (p != SAVED && muted(r))
                continue;
            if (find[0] && !holds(pr_part(r, PS_TITLE), find) && !holds(pr_part(r, PS_START), find) && !holds(pr_part(r, PS_AUTHOR), find))
                continue;
            list[nlist].date = r->date;
            list[nlist].p = (int16_t)p;
            list[nlist++].at = (int32_t)((char *)r - paper[p].st.d);
        }
    }
    for (int i = nlist / 2; i-- > 0;)   /* the newest first (a heap's sort) */
        sift(i, nlist);
    for (int n = nlist; n-- > 1;) {
        __typeof__(list[0]) t = list[0];
        list[0] = list[n];
        list[n] = t;
        sift(0, n);
    }
    top = MAX(MIN(top, nlist - SEEN), 0);
    app_dirty = true;
}

/* ---- pictures ---- */
enum { P_NONE, P_WANTED, P_COMING, P_HERE, P_BAD };
static struct pic { int state; int32_t ref; NFPictureInfo info; uint32_t used; char url[1024]; } pics[24];
static uint32_t pic_turn;
static struct fetch pic_f;
enum { PIC_MAX = 3 << 20, JOB_MAX = 1536 * 1024, UTF_MAX = 2 << 20 };
static char *pic_buf;                   /* these are too big for the program itself: see start */
static int pic_n, pic_at = -1;
static struct pic *picture_at(const char *url, bool want)
{
    struct pic *old = NULL;
    for (int i = 0; i < (int)ARRAY_SIZE(pics); i++) {
        if (pics[i].state && !strcmp(pics[i].url, url)) {
            pics[i].used = ++pic_turn;
            return &pics[i];
        }
        if (pics[i].state != P_COMING && (!old || pics[i].used < old->used))
            old = &pics[i];
    }
    if (!want || !old || strlen(url) >= sizeof old->url)
        return NULL;
    if (old->state == P_HERE)
        NFClosePicture(old->ref);
    old->state = P_WANTED;
    old->used = ++pic_turn;
    ksnprintf(old->url, sizeof old->url, "%s", url);
    return old;
}
static bool pic_headed(struct fetch *f) { return f->h.status == 200 && f->h.length < PIC_MAX; }
static bool pic_take(struct fetch *f, const char *d, int n)
{
    (void)f;
    if (pic_n + n > PIC_MAX)
        return false;
    memcpy(pic_buf + pic_n, d, (size_t)n);
    pic_n += n;
    return true;
}
static void picture_came(const char *url);
static void pic_step(void)
{
    if (pic_at < 0) {
        for (int i = 0; i < (int)ARRAY_SIZE(pics); i++)
            if (pics[i].state == P_WANTED && (pic_at < 0 || pics[i].used < pics[pic_at].used))
                pic_at = i;
        if (pic_at < 0)
            return;
        pics[pic_at].state = P_COMING;
        pic_n = 0;
        pic_f.headed = pic_headed;
        pic_f.take = pic_take;
        fetch_ready(&pic_f, pics[pic_at].url, NULL, "image/png, image/jpeg, image/gif, */*;q=0.5");
        fetch_ask(&pic_f);
    }
    if (F_BUSY(&pic_f)) {
        fetch_step(&pic_f);
        if (F_BUSY(&pic_f))
            return;
    }
    struct pic *p = &pics[pic_at];
    pic_at = -1;
    p->state = P_BAD;
    if (pic_f.state == F_DONE && !pic_f.cut && pic_n) {
        p->ref = NFOpenPictureData(pic_buf, pic_n, &p->info);
        if (p->ref > 0 && p->info.width > 0 && p->info.height > 0)
            p->state = P_HERE;
    }
    if (p->state == P_HERE)
        picture_came(p->url);
}

/* ---- the story being read ---- */
static struct canvas page;
static struct bw_doc doc;
static char pool[768 * 1024];
static struct bw_run runs[12000];
static char html[PR_BODY + 16384];
static int32_t scroll;
static int hover = -1;
static bool laid;
static char base_url[BW_URL_MAX];

static void use_style(uint8_t st)
{
    static const int16_t families[4] = { 21, 2, kFontMono, 2 };
    int f = BW_FAMILY(st);
    TextFont(set.book && f == BW_SANS ? 2 : families[f]);
    TextSize(bw_sizes[BW_SIZE_IX(st)]);
    TextFace(BW_FACE(st));
}
static int measure(void *ctx, uint8_t st, const char *s, int n) { (void)ctx; use_style(st); return TextWidth(s, 0, (int16_t)n); }
static void metrics(void *ctx, uint8_t st, int *a, int *d)
{
    (void)ctx;
    FontInfo fi;
    use_style(st);
    GetFontInfo(&fi);
    *a = fi.ascent;
    *d = fi.descent + fi.leading + 1;
}
static bool picture_size(void *ctx, const char *src, int *w, int *h)
{
    (void)ctx;
    static char u[BW_URL_MAX];
    pr_address(base_url, src, u, 1024);
    if (!u[0])
        return false;
    struct pic *p = picture_at(u, true);
    if (!p || p->state != P_HERE)
        return false;
    *w = p->info.width;
    *h = p->info.height;
    return true;
}
static int put_link(char *o, int cap, const char *url, const char *words)
{
    static char u[4096];
    if (!url[0])
        return 0;
    pr_xml(u, sizeof u, url, tk_roman);
    return ksnprintf(o, (size_t)cap, "<a href=\"%s\">%s</a> &nbsp; ", u, words);
}
static void lay_out(void)
{
    const struct pr_rec *r = cur_rec();
    static char t[2048], who[600], pic[4400];
    laid = r != NULL;
    hover = -1;
    app_dirty = true;
    if (!r)
        return;
    const char *link = pr_part(r, PS_LINK), *body = pr_part(r, PS_BODY), *image = pr_part(r, PS_IMAGE);
    const char *site = cur_p < npapers ? paper[cur_p].site[0] ? paper[cur_p].site : paper[cur_p].url : "";
    ksnprintf(base_url, sizeof base_url, "%s", link[0] ? link : site);
    char date[60], w[200];
    when(r->date, date, sizeof date, true);
    ksnprintf(w, sizeof w, "%s%s%s, %s", pr_part(r, PS_PAPER), pr_part(r, PS_AUTHOR)[0] ? ", by " : "", pr_part(r, PS_AUTHOR), date);
    pr_xml(who, sizeof who, w, tk_roman);
    pr_xml(t, sizeof t, pr_part(r, PS_TITLE), tk_roman);
    pic[0] = 0;
    if (image[0] && !holds(body, "<img")) {     /* the paper's picture for it, if the story has none */
        static char u[4096];
        pr_xml(u, sizeof u, image, tk_roman);
        ksnprintf(pic, sizeof pic, "<p><img src=\"%s\"></p>", u);
    }
    int n = ksnprintf(html, sizeof html, "<h2>%s</h2><p><font color=\"#7a7e92\"><small>%s</small></font></p><hr>%s", t, who, pic);
    int k = MIN((int)strlen(body), (int)sizeof html - n - 9000);
    memcpy(html + n, body, (size_t)MAX(k, 0));
    n += MAX(k, 0);
    n += ksnprintf(html + n, sizeof html - (size_t)n, "</div></div><br clear=all><hr><p>");
    n += put_link(html + n, 3000, link, "Read it all where it came from");
    n += put_link(html + n, 3000, pr_part(r, PS_TALK), "What people say");
    n += put_link(html + n, 2900, pr_part(r, PS_AUDIO), "Listen");
    SetPort(page.gw);
    doc.pool = pool;
    doc.pool_cap = sizeof pool;
    doc.runs = runs;
    doc.runs_cap = ARRAY_SIZE(runs);
    doc.measure = measure;
    doc.metrics = metrics;
    doc.picture = set.pictures ? picture_size : NULL;
    doc.no_sheets = true;
    doc.zoom = set.zoom;
    bw_layout(&doc, html, (size_t)n, BW_UTF8, false, page.w);
    scroll = MAX(MIN(scroll, doc.height - page.h), 0);
}
static void picture_came(const char *url)
{
    if (source == S_FRONT)
        app_dirty = true;
    static char u[BW_URL_MAX];
    for (int i = 0; laid && i < doc.nimages; i++) {
        pr_address(base_url, pool + doc.images[i].src, u, 1024);
        if (!strcmp(u, url)) {
            lay_out();
            return;
        }
    }
}
static void paint_page(void)
{
    struct canvas *was = cv;
    cv_use(&page);
    cv_rect(0, 0, page.w, page.h, PAPER);
    SetPort(page.gw);
    int32_t from = scroll - 40, to = scroll + page.h + 40;
    for (int i = 0; laid && i < doc.nruns; i++) {
        const struct bw_run *r = &doc.runs[i];
        if (r->y > to || r->y + r->h < from)
            continue;
        int x = r->x, y = (int)(r->y - scroll);
        RGBColor c = { (uint16_t)((r->rgb >> 16 & 255) * 257), (uint16_t)((r->rgb >> 8 & 255) * 257), (uint16_t)((r->rgb & 255) * 257) };
        if (r->kind == BW_TEXT) {
            use_style(r->style);
            RGBForeColor(&c);
            MoveTo((int16_t)x, (int16_t)y);
            DrawText(doc.pool + r->text, 0, (int16_t)r->len);
        } else if (r->kind == BW_RULE) {
            cv_rect(x, y, r->w, 1, 0xb0aca0);
        } else if (r->kind == BW_BULLET) {
            cv_disc(x + 3, y - 4, 3, r->rgb, r->rgb);
        } else if (r->kind == BW_FILL) {
            if (r->rgb != 0xffffff)
                cv_rect(x, y, r->w, r->h, r->rgb);
        } else if (r->kind == BW_FRAME) {
            cv_rect(x, y, r->w, 1, r->rgb), cv_rect(x, y + r->h - 1, r->w, 1, r->rgb);
            cv_rect(x, y, 1, r->h, r->rgb), cv_rect(x + r->w - 1, y, 1, r->h, r->rgb);
        } else if (r->kind == BW_IMAGE && r->image >= 0) {
            static char u[BW_URL_MAX];
            pr_address(base_url, pool + doc.images[r->image].src, u, 1024);
            struct pic *p = u[0] ? picture_at(u, false) : NULL;
            int x0 = MAX(x, 0), y0 = MAX(y, 0), x1 = MIN(x + r->w, page.w), y1 = MIN(y + r->h, page.h);
            if (x0 >= x1 || y0 >= y1)
                continue;
            if (!p || p->state != P_HERE || NFShowPictureOver(p->ref, 0, r->w, r->h, x0 - x, y0 - y, x1 - x0, y1 - y0, cv_px + y0 * page.w + x0, page.w))
                cv_rect(x0, y0, x1 - x0, y1 - y0, 0xeeebe2);
        }
    }
    cv_use(was);
}

/* ---- choosing ---- */
static void show_row(int i)
{
    if (i >= 0)
        top = MAX(MIN(top, i), i - SEEN + 1);
    top = MAX(MIN(top, nlist - SEEN), 0);
}
static void mark(struct pr_rec *r, int p, bool read)
{
    uint32_t was = r->flags;
    r->flags = (r->flags & ~(uint32_t)(PR_READ | PR_NEW)) | (read ? PR_READ | ST_STAY : 0);
    if (((was ^ r->flags) & PR_READ) != 0) {
        if (!muted(r) || p == SAVED)
            paper[p].unread += read ? -1 : 1;
        paper[p].dirty = true;
        if (p == SAVED) {               /* the same one in its paper */
            for (int i = 0; i < npapers; i++) {
                struct pr_rec *q = pr_find(&paper[i].st, r->id);
                if (q && (q->flags ^ r->flags) & PR_READ)
                    q->flags ^= PR_READ, paper[i].dirty = true;
            }
            count();
        }
    }
    app_dirty = true;
}
static void read_story(int p, uint64_t id)
{
    struct pr_rec *r = pr_find(&paper[p].st, id);
    if (!r)
        return;
    NFStopSpeech();
    cur_p = p;
    cur_id = id;
    scroll = 0;
    mark(r, p, true);
    lay_out();
    show_row(cur_row());
}
static void read_row(int i)
{
    if (i >= 0 && i < nlist)
        read_story(list[i].p, pr_at(&paper[list[i].p].st, list[i].at)->id);
}
static void no_story(void)
{
    cur_p = -1;
    laid = false;
    NFStopSpeech();
}
static void choose(int s)
{
    for (int p = 0; p <= SAVED; p++)
        for (struct pr_rec *r = NULL; (r = pr_next(&paper[p].st, r)) != NULL;)
            r->flags &= ~(uint32_t)ST_STAY;
    source = s;
    top = 0;
    no_story();
    build();
}
static void go_on(int by, bool unread)
{
    if (source == S_FRONT)
        choose(unread ? S_UNREAD : S_ALL);
    int i = cur_row();
    i = i < 0 ? (by > 0 ? 0 : nlist - 1) : i + by;
    while (unread && i >= 0 && i < nlist && pr_at(&paper[list[i].p].st, list[i].at)->flags & PR_READ)
        i += by;
    if (i >= 0 && i < nlist)
        read_row(i);
    else
        say(unread ? "That is all the news." : by > 0 ? "That was the last one." : "That was the first one.");
}

/* ---- fetching the papers ---- */
static struct job { struct fetch f; int p, n; char ask[260], *buf; } jobs[3];
static char *utf;
static int fresh_total;                 /* new stories in this round */
static bool by_itself;                  /* nobody asked for this round */

static void header(const struct fetch *f, const char *name, char *out, int cap)
{
    int k = (int)strlen(name);
    out[0] = 0;
    for (int i = 0; i < f->head_n;) {
        int e = i;
        while (e < f->head_n && f->head[e] != '\r' && f->head[e] != '\n')
            e++;
        if (e == i && i)
            break;                      /* the end of the head */
        if (e - i > k && bw_starts(f->head + i, (size_t)(e - i), name) && f->head[i + k] == ':') {
            int a = i + k + 1;
            while (a < e && bw_space(f->head[a]))
                a++;
            if (e - a < cap)            /* (part of one is no use) */
                bw_copy(out, cap, f->head + a, e - a);
            for (char *c = out; *c; c++)
                if (*c == '\t')
                    out[0] = 0;
            return;
        }
        i = e + (e + 1 < f->head_n && f->head[e] == '\r' ? 2 : 1);
    }
}
static bool job_headed(struct fetch *f)
{
    struct job *j = f->owner;
    if (f->h.status == 200 && j->p >= 0) {
        header(f, "etag", paper[j->p].etag, sizeof paper[0].etag);
        header(f, "last-modified", paper[j->p].mod, sizeof paper[0].mod);
    }
    return true;
}
static bool job_take(struct fetch *f, const char *d, int n)
{
    struct job *j = f->owner;
    if (j->n + n > JOB_MAX)
        return false;
    memcpy(j->buf + j->n, d, (size_t)n);
    j->n += n;
    return true;
}
static void begin_job(struct job *j, int p)
{
    struct paper *a = &paper[p];
    int n = 0;
    j->p = p;
    j->n = 0;
    j->ask[0] = 0;
    if (a->etag[0] && a->st.n)
        n += ksnprintf(j->ask, sizeof j->ask, "If-None-Match: %s\r\n", a->etag);
    if (a->mod[0] && a->st.n)
        ksnprintf(j->ask + n, sizeof j->ask - (size_t)n, "If-Modified-Since: %s\r\n", a->mod);
    a->wants = false;
    j->f.owner = j;
    j->f.headed = job_headed;
    j->f.take = job_take;
    fetch_ready(&j->f, a->url, NULL, "application/rss+xml, application/atom+xml, application/xml;q=0.9, text/xml;q=0.9, */*;q=0.5");
    j->f.extra = j->ask;
    fetch_ask(&j->f);
    app_dirty = true;
}
static void trouble(int p, const char *why)
{
    ksnprintf(paper[p].why, sizeof paper[p].why, "%s", why);
    char t[260];
    ksnprintf(t, sizeof t, "%s: %s", paper[p].title, why);
    if (!by_itself || paper[p].probe)
        say(t);
}
static void panel_said(const char *why);
static void forget(int p);
static void job_over(struct job *j)
{
    int p = j->p;
    j->p = -1;
    if (p < 0)
        return;
    struct paper *a = &paper[p];
    int64_t now = now_utc();
    a->looked = now;
    a->why[0] = 0;
    char t[160] = "";
    if (j->f.state != F_DONE) {
        ksnprintf(t, sizeof t, "%s", j->f.why[0] ? j->f.why : "it couldn't be fetched.");
    } else if (j->f.h.status == 304) {
        count();
        return;
    } else if (j->f.h.status != 200) {
        ksnprintf(t, sizeof t, j->f.h.status == 404 || j->f.h.status == 410 ? "there is nothing at that address." :
                  j->f.h.status == 429 ? "it asks to be left alone for a while." : "its server said no (%d).", j->f.h.status);
        a->wait = now + (j->f.h.status == 429 ? 4 * 3600 : 600);
    } else {
        int n = pr_to_utf8(j->buf, j->n, j->f.h.charset, utf, UTF_MAX);
        int kind = pr_kind(utf, n);
        struct pr_store to = { fresh_mem, 0, 400 * 1024 };
        struct pr_merge g = { &to, &a->st, a->title, now, 0, 0, KEEP };
        struct pr_about about;
        static char there[BW_URL_MAX];
        if (kind == 'h' && a->probe && pr_discover(utf, n, j->f.url, there, sizeof a->url)) {
            int same = -1;
            for (int i = 0; i < npapers; i++)
                same = !strcmp(paper[i].url, there) ? i : same;
            if (same >= 0) {
                panel_said("You have that one already.");
                forget(p);
                return;
            }
            ksnprintf(a->url, sizeof a->url, "%s", there);      /* a website that says where its news is */
            a->etag[0] = a->mod[0] = 0;
            a->wants = true;
            return;
        }
        if (kind != 'r' && kind != 'a') {
            ksnprintf(t, sizeof t, kind == 'h' ? "that is a web page, and it doesn't say where its news is." : "what came isn't a news feed.");
        } else {
            static struct pr_about names;       /* its name first: the stories carry it */
            if (!a->named || a->probe) {
                struct pr_store none = { fresh_mem, 0, 0 };
                struct pr_merge look = { &none, &none, "", now, 0, 0, 0 };
                pr_read(utf, n, j->f.url, &names, pr_merge_take, &look);
                if (names.title[0] && !a->named)
                    ksnprintf(a->title, sizeof a->title, "%s", names.title);
            }
            pr_read(utf, n, j->f.url, &about, pr_merge_take, &g);
            pr_merge_end(&g);
            if (about.site[0])
                ksnprintf(a->site, sizeof a->site, "%s", about.site);
            if (!hold(a, to.d, to.n, to.n))
                ksnprintf(t, sizeof t, "there isn't enough memory for it.");
            if (!a->probe)
                fresh_total += g.fresh;
            a->probe = false;
            write_news(p);
            count();
            if (source != S_FRONT)
                build();
            app_dirty = true;
        }
    }
    if (t[0]) {
        if (a->probe) {
            char w[260];
            ksnprintf(w, sizeof w, "%s: %s", a->title, t);
            panel_said(w);
            forget(p);
            return;
        }
        trouble(p, t);
    }
}
static int busy(void)                   /* papers still to come */
{
    int n = 0;
    for (int i = 0; i < npapers; i++)
        n += paper[i].wants;
    for (int i = 0; i < (int)ARRAY_SIZE(jobs); i++)
        n += jobs[i].p >= 0;
    return n;
}
static void look_all(bool itself)
{
    NetInfo net;
    NetGetInfo(&net);
    last_round = now_utc();
    if (!net.ready) {
        if (!itself)
            say("This computer isn't on a network. Choose Settings, then Network or Wi-Fi, in the Indigo menu.");
        last_round -= MAX(set.every, 1) * 60 - 20;      /* again in a moment */
        return;
    }
    if (!busy())
        fresh_total = 0;
    by_itself = itself;
    for (int i = 0; i < npapers; i++)
        paper[i].wants = paper[i].wants || !itself || now_utc() >= paper[i].wait;
    status[0] = 0;
    app_dirty = true;
}
static void jobs_step(void)
{
    static bool was;
    for (int i = 0; i < (int)ARRAY_SIZE(jobs); i++) {
        struct job *j = &jobs[i];
        if (j->p < 0) {
            for (int p = 0; p < npapers && j->p < 0; p++)
                if (paper[p].wants)
                    begin_job(j, p);
            continue;
        }
        if (F_BUSY(&j->f))
            fetch_step(&j->f);
        if (!F_BUSY(&j->f))
            job_over(j);
    }
    bool is = busy() > 0;
    if (was && !is) {
        save_papers();
        app_dirty = true;
        if (fresh_total) {
            char t[60];
            ksnprintf(t, sizeof t, "%d new %s.", fresh_total, fresh_total == 1 ? "story" : "stories");
            say(t);
            if (by_itself && set.edwin)
                NFPostArrived((int16_t)MIN(fresh_total, 99));
        } else if (!by_itself && !status[0]) {
            say("Nothing new.");
        }
    }
    was = is;
}

/* ---- papers come and go ---- */
static int add_paper(const char *url, const char *title, const char *folder, bool probe)
{
    for (int i = 0; i < npapers; i++)
        if (!strcmp(paper[i].url, url))
            return i;
    if (npapers == MAX_P)
        return -1;
    struct paper *a = &paper[npapers];
    memset(a, 0, sizeof *a);
    ksnprintf(a->url, sizeof a->url, "%s", url);
    ksnprintf(a->folder, sizeof a->folder, "%s", folder);
    a->named = title[0] != 0;
    a->probe = probe;
    a->wants = true;
    if (title[0]) {
        ksnprintf(a->title, sizeof a->title, "%s", title);
    } else {
        struct bw_url u;
        ksnprintf(a->title, sizeof a->title, "%s", bw_url_parse(url, &u) ? u.host : url);
    }
    npapers++;
    by_itself = false;
    count();
    return npapers - 1;
}
static void forget(int p)
{
    char name[40];
    FSSpec s;
    for (int i = 0; i < (int)ARRAY_SIZE(jobs); i++) {
        if (jobs[i].p == p)
            fetch_stop(&jobs[i].f), jobs[i].p = -1;
        else if (jobs[i].p > p)
            jobs[i].p--;
    }
    name_of(p, name, sizeof name);
    if (file_of(name, &s))
        FSpDelete(&s);
    if (paper[p].mem)
        DisposePtr(paper[p].mem);
    memmove(&paper[p], &paper[p + 1], (size_t)(npapers - p - 1) * sizeof paper[0]);
    memset(&paper[--npapers], 0, sizeof paper[0]);
    if (source >= S_FOLDER)
        source = S_ALL;
    if (cur_p == p)
        no_story();
    else if (cur_p > p && cur_p < SAVED)
        cur_p--;
    count();
    build();
    save_papers();
}

/* ---- things to do with a story ---- */
static void open_url(const char *url)   /* the Web Browser opens a page of ours that sends it there */
{
    static char u[8300], t[9000];
    FSSpec s;
    if (!url[0])
        return;
    pr_xml(u, sizeof u, url, tk_roman);
    /* (Web Browser 3.1 goes there by itself; one before it shows this, to be clicked) */
    int n = ksnprintf(t, sizeof t, "<title>Paper Round</title><meta http-equiv=\"refresh\" content=\"0;url=%s\"><h2><a href=\"%s\">Read the story</a></h2>", u, u);
    if (!file_of("Story.html", &s) || app_write(&s, t, n, FOUR_CC('N', 'f', 'W', 'b'), FOUR_CC('T', 'E', 'X', 'T')) || NFOpenInFinder(&s))
        say("The Web Browser couldn't be opened.");
}
static void save_story(void)
{
    struct pr_rec *r = cur_rec();
    if (!r)
        return;
    struct pr_rec *kept = pr_find(&paper[SAVED].st, cur_id);
    if (kept) {
        uint64_t id = cur_id;
        if (cur_p == SAVED)
            no_story();
        pr_remove(&paper[SAVED].st, id);
        say("Not kept any more.");
    } else {
        if (!paper[SAVED].mem && !hold(&paper[SAVED], "", 0, sizeof fresh_mem))
            return;
        if (!pr_copy(&paper[SAVED].st, r)) {
            say("There is no more room for saved stories: let some go first.");
            return;
        }
        pr_find(&paper[SAVED].st, cur_id)->flags |= PR_READ | PR_SAVED;
        say("Kept among the saved stories.");
    }
    write_news(SAVED);
    count();
    build();
}
static void mark_all(void)
{
    for (int i = 0; i < nlist; i++)
        mark(pr_at(&paper[list[i].p].st, list[i].at), list[i].p, true);
    if (source == S_FRONT)
        for (int p = 0; p < npapers; p++)
            for (struct pr_rec *r = NULL; (r = pr_next(&paper[p].st, r)) != NULL;)
                mark(r, p, true);
    count();
}
static void read_aloud(void)
{
    static char t[12000];
    const struct pr_rec *r = cur_rec();
    if (NFSpeechBusy()) {
        NFStopSpeech();
        return;
    }
    if (!r)
        return;
    int n = ksnprintf(t, sizeof t, "%s. ", pr_part(r, PS_TITLE));
    pr_plain(pr_part(r, PS_BODY), (int)strlen(pr_part(r, PS_BODY)), t + n, 6000);
    if (NFSpeak(t, -1, 0))
        say("There is no voice for that just now.");
}
static void put_scrap(const char *s, int n)
{
    Ptr p = NewPtr(n + 1);
    if (!p)
        return;
    memcpy(G(p), s, (size_t)n);
    ZeroScrap();
    PutScrap(n, FOUR_CC('T', 'E', 'X', 'T'), p);
    DisposePtr(p);
}
static void copy_story(void)
{
    static char t[100000];
    if (!laid || !doc.nruns)
        return;
    int last = doc.nruns - 1;
    while (last > 0 && doc.runs[last].kind != BW_TEXT)
        last--;
    put_scrap(t, bw_copy_text(&doc, (struct bw_place){ 0, 0 }, (struct bw_place){ last, doc.runs[last].len }, t, sizeof t));
    say("The story is copied.");
}

/* ---- drawing ---- */
static void fit(int x, int y, int w, const char *s, uint32_t c)        /* cut to w, with three dots */
{
    char t[260];
    bw_copy(t, sizeof t, s, -1);
    int n = (int)strlen(t);
    if (cv_width(t) > w) {
        while (n > 1 && cv_width(t) > w) {
            t[--n] = 0;
            t[n - 1] = (char)0xc9;
        }
    }
    cv_text(x, y, t, c);
}
/* Words in lines w wide, `most` of them; draw: or only counted. */
static int lines(int x, int y, int w, int lh, const char *s, int most, uint32_t c, bool draw)
{
    int n = 0;
    while (*s && n < most) {
        while (*s == ' ')
            s++;
        int fits = 0, i = 0, wide = 0;
        for (;;) {
            int from = i;
            while (s[i] == ' ')
                i++;
            while (s[i] && s[i] != ' ')
                i++;
            wide += TextWidth(s, (int16_t)from, (int16_t)(i - from));
            if (wide > w || i > 250)
                break;
            fits = i;
            if (!s[i])
                break;
        }
        if (!fits) {                    /* one long word */
            while (s[fits] && TextWidth(s, 0, (int16_t)(fits + 1)) <= w && fits < 250)
                fits++;
            fits = MAX(fits, 1);
        }
        if (draw) {
            char t[260];
            if (n == most - 1 && s[fits])
                fit(x, y + n * lh, w, s, c);
            else
                bw_copy(t, sizeof t, s, fits), cv_text(x, y + n * lh, t, c);
        }
        n++;
        s += fits;
    }
    return n;
}
static void bar(int x, int y, int w, int h) { for (int i = 0; i < h; i++) cv_rect(x, y + i, w, 1, cv_mix(0xf6f6fa, 0xd2d3de, i * 256 / h)); }
static void thumb(int total, int see, int at, int y0, int h, int *y, int *len)
{
    *len = total > see ? MAX(24, (int)((int64_t)h * see / total)) : h;
    *y = y0 + (total > see ? (int)((int64_t)(h - *len) * at / (total - see)) : 0);
}
static void draw_bar(int x, int y0, int h, int total, int see, int at)
{
    int y, len;
    cv_rect(x, y0, SB, h, 0xe6e7ee);
    cv_rect(x, y0, 1, h, 0xb8bac8);
    if (total <= see)
        return;
    thumb(total, see, at, y0, h, &y, &len);
    cv_box(x + 2, y + 1, SB - 3, len - 2, 4, 0x6f7390, 0x5f6380);
    cv_box(x + 3, y + 2, SB - 5, len - 4, 3, 0xc6cae4, 0xa6abd0);
}
static uint32_t hue(const char *s)
{
    static const uint32_t c[12] = { 0xc0392b, 0x1f8a4c, 0x2f5fd0, 0xb8720a, 0x7a3fb0, 0x0a8f96, 0xc23a80, 0x5f7f12, 0x4a4ab8, 0xc05a20, 0x2f7f9f, 0x7a5848 };
    uint64_t h = pr_hash(s, 0);
    return c[(h ^ h >> 17) % 12];
}
static void tile(int x, int y, int side, const char *title, const char *key)
{
    char t[2] = { '?', 0 };
    for (const char *p = title; *p; p++)
        if (bw_alpha(*p) || bw_digit(*p) || *p & 0x80) {
            if (!bw_starts(p, strlen(p), "the ")) {
                t[0] = *p >= 'a' && *p <= 'z' ? (char)(*p - 32) : *p;
                break;
            }
            p += 3;
        }
    uint32_t c = hue(key);
    cv_box(x, y, side, side, 3, cv_mix(c, 0xffffff, 60), c);
    cv_font(kFontSans, side > 15 ? 12 : 10, 1);
    cv_centre(x + side / 2, y + side / 2 + (side > 15 ? 5 : 4), t, 0xffffff);
}
static void star(int cx, int cy, int r, uint32_t a, uint32_t b)
{
    cv_begin();
    for (int i = 0; i < 10; i++) {
        int k = i & 1 ? r * 7 : r * 16;
        cv_pt(cx * 16 + k * cv_cos(i * 256 / 10 - 64) / 4096, cy * 16 + k * cv_sin(i * 256 / 10 - 64) / 4096);
    }
    cv_close();
    cv_fill(a, b);
}

/* the buttons at the top */
enum { T_LOOK, T_ADD, T_DONE, T_SAVE, T_WEB, T_ALOUD, T_ALL };
static const char *const tool_words[T_ALL] = { "Look for News", "Add a Paper", "Mark All as Read", "Save This Story", "Open in the Web Browser", "Read Aloud" };
static int tool_down = -1, tool_over = -1;
static int tool_x(int i) { return 10 + i * 38 + (i > 2 ? 12 : 0); }
static bool tool_on(int i) { return i < T_DONE || (i == T_DONE ? all_unread() > 0 : laid && (i != T_WEB || pr_part(cur_rec(), PS_LINK)[0])); }
static void draw_tool(int i)
{
    int x = tool_x(i), y = 7, cx = x + 16, cy = y + 16;
    bool on = tool_on(i), down = tool_down == i && tool_over == i;
    uint32_t c = on ? 0x3a4470 : 0xb4b6c6;
    if (on && (down || tool_over == i)) {
        cv_box(x, y, 32, 32, 6, 0x9a9db4, 0x9a9db4);
        cv_box(x + 1, y + 1, 30, 30, 5, down ? 0xb8bbd0 : 0xffffff, down ? 0xc8cade : 0xdfe0ea);
    }
    if (i == T_LOOK) {
        int a0 = busy() ? (int)(TickCount() * 4 & 255) : 200;
        cv_begin();
        cv_arc(cx * 16, cy * 16, 9 * 16, 9 * 16, a0, a0 + 200);
        for (int a = 200; a >= 0; a -= 8)
            cv_pt(cx * 16 + 6 * 16 * cv_cos(a0 + a) / 4096, cy * 16 + 6 * 16 * cv_sin(a0 + a) / 4096);
        cv_close();
        cv_fill(c, c);
        int a = a0 + 200, px = cx * 16 + 120 * cv_cos(a) / 4096, py = cy * 16 + 120 * cv_sin(a) / 4096;
        cv_begin();
        cv_pt(px + 72 * cv_cos(a) / 4096, py + 72 * cv_sin(a) / 4096);
        cv_pt(px + 88 * cv_cos(a + 64) / 4096, py + 88 * cv_sin(a + 64) / 4096);
        cv_pt(px - 72 * cv_cos(a) / 4096, py - 72 * cv_sin(a) / 4096);
        cv_close();
        cv_fill(c, c);
    } else if (i == T_ADD) {
        cv_box(cx - 2, cy - 9, 4, 18, 1, on ? 0x2f9a4c : c, on ? 0x1f7a3a : c);
        cv_box(cx - 9, cy - 2, 18, 4, 1, on ? 0x2f9a4c : c, on ? 0x1f7a3a : c);
    } else if (i == T_DONE) {
        cv_stroke(cx - 9, cy, cx - 3, cy + 7, 50, c);
        cv_stroke(cx - 3, cy + 7, cx + 9, cy - 7, 50, c);
    } else if (i == T_SAVE) {
        bool kept = laid && pr_find(&paper[SAVED].st, cur_id);
        star(cx, cy, 11, on ? 0xb87a10 : c, on ? 0x9a6208 : c);
        star(cx, cy, 8, kept ? 0xffe070 : 0xf8f8fc, kept ? 0xf4b820 : 0xeeeef4);
    } else if (i == T_WEB) {
        cv_disc(cx, cy, 10, c, c);
        cv_disc(cx, cy, 9, on ? 0xa8d4ff : 0xeeeef4, on ? 0x4a90e0 : 0xe4e4ec);
        cv_rect(cx - 9, cy, 18, 1, c);
        cv_rect(cx, cy - 9, 1, 18, c);
        cv_begin(), cv_ellipse(cx * 16 + 8, cy * 16, 5 * 16, 9 * 16), cv_arc(cx * 16 + 8, cy * 16, 4 * 16, 8 * 16 + 6, 0, 252), cv_hole(), cv_fill(c, c);
    } else {
        bool talks = NFSpeechBusy();
        cv_begin();
        cv_pt((cx - 9) * 16, (cy - 3) * 16), cv_pt((cx - 5) * 16, (cy - 3) * 16), cv_pt((cx + 1) * 16, (cy - 9) * 16), cv_pt((cx + 1) * 16, (cy + 9) * 16);
        cv_pt((cx - 5) * 16, (cy + 3) * 16), cv_pt((cx - 9) * 16, (cy + 3) * 16);
        cv_close();
        cv_fill(c, c);
        for (int k = 0; k < 2; k++)
            cv_stroke(cx + 4 + k * 4, cy - 4 - k * 2, cx + 4 + k * 4, cy + 4 + k * 2, 24, talks ? 0xd05a20 : c);
    }
}
static void draw_top(void)
{
    char t[80];
    int y, m, d, wd;
    bar(0, 0, W, TB);
    cv_rect(0, TB - 1, W, 1, 0x8a8c9e);
    for (int i = 0; i < T_ALL; i++)
        draw_tool(i);
    cv_font(2, 24, 1);
    cv_centre(W / 2 + 40, 26, "Paper Round", 0x2a2e48);
    civil(MAX(now_utc() + set.off, 0), &y, &m, &d, &wd);
    ksnprintf(t, sizeof t, "%s %d %s %d", weekdays[wd], d, months[m - 1], y);
    cv_font(kFontSans, 10, 0);
    cv_centre(W / 2 + 40, 39, t, 0x6a6e88);
    cv_font(kFontSans, 12, 0);
    app_field_draw(&find_field, W - 198, 12, 184, 22, focus == F_FIND);
    if (!find[0] && focus != F_FIND)
        cv_text(W - 190, 27, "Find a story", 0xa4a6b4);
}

/* the side: what there is to read */
static struct { int s; int16_t kind; } side[8 + MAX_P * 2];     /* kind: 0 a list, 1 a gap, 2 a folder, 3 a paper */
static int nside;
static void build_side(void)
{
    nside = 0;
    for (int i = 0; i < 4; i++)
        side[nside].kind = 0, side[nside++].s = S_FRONT + i;
    side[nside++].kind = 1;
    for (int f = -1; f < nfolders; f++) {
        if (f >= 0) {
            side[nside].kind = 2;
            side[nside++].s = S_FOLDER + f;
            if (shut[f])
                continue;
        }
        int at = nside;
        for (int p = 0; p < npapers; p++)
            if (f < 0 ? !paper[p].folder[0] : !strcmp(paper[p].folder, folders[f])) {
                int k = nside++;
                while (k > at && order(paper[p].title, paper[side[k - 1].s - S_PAPER].title) < 0)
                    side[k] = side[k - 1], k--;
                side[k].kind = 3;
                side[k].s = S_PAPER + p;
            }
    }
    side_top = MAX(MIN(side_top, nside - SSEEN), 0);
}
static void pill(int right, int cy, int n, bool chosen)
{
    char t[12];
    if (!n)
        return;
    ksnprintf(t, sizeof t, "%d", n);
    cv_font(kFontSans, 10, 1);
    int w = cv_width(t) + 12;
    cv_box(right - w, cy - 7, w, 14, 7, chosen ? 0xffffff : 0x8a90b4, chosen ? 0xffffff : 0x7a80a6);
    cv_text(right - w + 6, cy + 4, t, chosen ? 0x4a5ab0 : 0xffffff);
}
static void draw_side(void)
{
    static const char *const names[] = { "Front Page", "Everything", "Unread", "Saved" };
    build_side();
    cv_rect(0, TB, SIDE, BODY, 0xe4e7f1);
    cv_rect(SIDE, TB, 1, BODY, 0x9a9cb0);
    bool more = nside > SSEEN;
    int right = SIDE - (more ? SB : 0);
    for (int i = side_top; i < nside && i < side_top + SSEEN; i++) {
        int y = TB + 6 + (i - side_top) * SROW, s = side[i].s, cy = y + SROW / 2;
        if (side[i].kind == 1) {
            cv_rect(12, cy, right - 24, 1, 0xc0c4d6);
            continue;
        }
        bool chosen = s == source;
        if (chosen)
            cv_box(5, y, right - 10, SROW, 5, 0x7f92e0, 0x5268c4);
        uint32_t c = chosen ? 0xffffff : BLACK;
        if (side[i].kind == 0) {
            uint32_t k = chosen ? 0xffffff : 0x50588a;
            if (s == S_FRONT) {
                cv_rect(12, cy - 7, 13, 14, k), cv_rect(13, cy - 6, 11, 12, chosen ? 0x6a7cd0 : 0xffffff), cv_rect(15, cy - 4, 7, 2, k), cv_rect(15, cy, 3, 4, k);
                cv_rect(19, cy, 3, 1, k), cv_rect(19, cy + 3, 3, 1, k);
            } else if (s == S_ALL) {
                for (int q = 0; q < 3; q++)
                    cv_rect(12, cy - 5 + q * 5, 13, 2, k);
            } else if (s == S_UNREAD) {
                cv_disc(18, cy, 5, chosen ? 0xffffff : 0x4a90f0, chosen ? 0xffffff : 0x2f5fd0);
            } else {
                star(18, cy, 7, chosen ? 0xffffff : 0xf4b820, chosen ? 0xffffff : 0xc88a10);
            }
            cv_font(kFontSans, 12, 1);
            cv_text(32, cy + 4, names[s], c);
            pill(right - 12, cy, s == S_UNREAD ? all_unread() : s == S_SAVED ? paper[SAVED].count : 0, chosen);
        } else if (side[i].kind == 2) {
            int f = s - S_FOLDER, n = 0;
            for (int p = 0; p < npapers; p++)
                n += strcmp(paper[p].folder, folders[f]) ? 0 : paper[p].unread;
            cv_begin();
            if (shut[f])
                cv_pt(12 * 16, (cy - 5) * 16), cv_pt(18 * 16, cy * 16), cv_pt(12 * 16, (cy + 5) * 16);
            else
                cv_pt(10 * 16, (cy - 3) * 16), cv_pt(20 * 16, (cy - 3) * 16), cv_pt(15 * 16, (cy + 3) * 16);
            cv_close();
            cv_fill(chosen ? 0xffffff : 0x6a6e8c, chosen ? 0xffffff : 0x6a6e8c);
            cv_font(kFontSans, 12, 1);
            fit(25, cy + 4, right - 80, folders[f], c);
            pill(right - 12, cy, n, chosen);
        } else {
            const struct paper *a = &paper[s - S_PAPER];
            int in = a->folder[0] ? 25 : 12;
            tile(in, cy - 7, 14, a->title, a->url);
            cv_font(kFontSans, 12, 0);
            fit(in + 20, cy + 4, right - in - 20 - (a->unread || a->why[0] ? 44 : 14), a->title, c);
            if (a->why[0])
                cv_font(kFontSans, 12, 1), cv_text(right - 18, cy + 4, "!", chosen ? 0xffffff : 0xd04020);
            else
                pill(right - 12, cy, a->unread, chosen);
        }
    }
    if (more)
        draw_bar(SIDE - SB, TB, BODY, nside, SSEEN, side_top);
}

/* the list of stories */
static void draw_list(void)
{
    cv_rect(LX, TB, LW, BODY, 0xffffff);
    cv_rect(LX + LW, TB, 1, BODY, 0x9a9cb0);
    if (!nlist) {
        cv_font(kFontSans, 12, 0);
        cv_centre(LX + LW / 2, TB + 120, find[0] ? "Nothing has those words in it." : !npapers ? "No papers yet: press the green cross." : source == S_SAVED ? "Press the star to keep a story here."
                  : busy() ? "The papers are on their way\xc9" : "Nothing here.", DIM);
        return;
    }
    int wide = LW - SB - 34, here = cur_row();
    for (int i = top; i < nlist && i < top + SEEN + 1; i++) {
        int y = TB + (i - top) * ROW;
        if (y + ROW > H - FOOT)
            break;
        const struct pr_rec *r = pr_at(&paper[list[i].p].st, list[i].at);
        bool chosen = i == here, unread = !(r->flags & PR_READ);
        if (chosen)
            for (int k = 0; k < ROW; k++)
                cv_rect(LX, y + k, LW - SB, 1, cv_mix(0x7f92e0, 0x5268c4, k * 256 / ROW));
        if (unread)
            cv_disc(LX + 12, y + 15, 4, chosen ? 0xffffff : 0x4a90f0, chosen ? 0xffffff : 0x2f5fd0);
        cv_font(kFontSans, 12, unread);
        int n = lines(LX + 24, y + 19, wide, 15, pr_part(r, PS_TITLE), 2, chosen ? 0xffffff : unread ? BLACK : 0x5a5e72, true);
        char t[120], w[24];
        when(r->date, w, sizeof w, false);
        ksnprintf(t, sizeof t, "%s", pr_part(r, PS_PAPER));
        cv_font(kFontSans, 10, 0);
        int ww = cv_width(w), yy = y + 19 + MAX(n, 1) * 15 - 1;
        cv_text(LX + 24 + wide - ww, yy, w, chosen ? 0xe0e6ff : DIM);
        fit(LX + 24, yy, wide - ww - 24, t, chosen ? 0xe0e6ff : hue(list[i].p < SAVED ? paper[list[i].p].url : t));
        if (r->flags & PR_SAVED || pr_find(&paper[SAVED].st, r->id))
            star(LX + 12, y + 33, 5, 0xf4b820, 0xc88a10);
        if (!chosen)
            cv_rect(LX + 24, y + ROW - 1, LW - SB - 24, 1, 0xe4e6ee);
    }
    draw_bar(LX + LW - SB, TB, BODY, nlist, SEEN, top);
}
static void draw_reader(void)
{
    cv_rect(RX, TB, RW, BODY, PAPER);
    if (!laid) {
        cv_font(2, 18, 0);
        cv_centre(RX + RW / 2, TB + 250, nlist ? "Choose a story to read" : "", 0xa8a498);
        cv_font(kFontSans, 11, 0);
        cv_centre(RX + RW / 2, TB + 274, nlist ? "Space goes through them: down the page, then on to the next." : "", 0xa8a498);
        return;
    }
    paint_page();
    cv_blit(&page, 0, 0, page.w, page.h, RX + 14, TB, -1);
    draw_bar(W - SB, TB, BODY, (int)doc.height, page.h, (int)scroll);
}

/* ---- the front page ---- */
static struct { int x, y, w, h, p; uint64_t id; } spot[16];
static int nspot;
static void place(int x, int y, int w, int h, int p, const struct pr_rec *r)
{
    if (nspot < (int)ARRAY_SIZE(spot))
        spot[nspot].x = x, spot[nspot].y = y, spot[nspot].w = w, spot[nspot].h = h, spot[nspot].p = p, spot[nspot++].id = r->id;
}
/* A picture that goes with a story, or "". */
static void picture_of(int p, const struct pr_rec *r, char *out, int cap)
{
    const char *image = pr_part(r, PS_IMAGE), *link = pr_part(r, PS_LINK);
    ksnprintf(out, (size_t)cap, "%s", image);
    if (image[0])
        return;
    const char *b = pr_part(r, PS_BODY);
    struct px x = { .s = b, .n = (int)strlen(b) };
    static char v[1024];
    for (int e; (e = px_next(&x)) != PX_END;) {
        char w[8];
        if (e != PX_OPEN || strcmp(x.name, "img") || (attr(x.t, x.tn, "width", w, sizeof w) && strlen(w) < 3 && w[0]))
            continue;
        if (attr(x.t, x.tn, "src", v, sizeof v))
            pr_address(link[0] ? link : paper[p].url, v, out, cap);
        if (out[0])
            return;
    }
}
static void byline(int x, int y, int w, int p, const struct pr_rec *r)
{
    char t[24];
    when(r->date, t, sizeof t, false);
    cv_font(kFontSans, 10, 1);
    int ww = cv_width(t) + 8;
    fit(x, y, w - ww, pr_part(r, PS_PAPER), hue(paper[p].url));
    cv_font(kFontSans, 10, 0);
    cv_text(x + w - ww + 8, y, t, DIM);
}
/* One story in a column: heading, words; how far down it went. */
static int column(int x, int y, int w, int bottom, int size, int p, const struct pr_rec *r)
{
    int y0 = y, lh = size + (size > 14 ? 5 : 3);
    byline(x, y + 10, w, p, r);
    cv_font(2, size, r->flags & PR_READ ? 0 : 1);
    y += 14 + size;
    y += lh * lines(x, y, w, lh, pr_part(r, PS_TITLE), 3, r->flags & PR_READ ? 0x5a5a60 : 0x18181c, true) - lh;
    cv_font(2, 12, 0);
    int room = (bottom - y - 8) / 15;
    if (room > 0)
        y += 4 + 15 * lines(x, y + 19, w, 15, pr_part(r, PS_START), MIN(room, 4), 0x44444c, true);
    place(x - 6, y0, w + 12, y - y0 + 8, p, r);
    return y + 10;
}
static void draw_front(void)
{
    static struct { int p; const struct pr_rec *r; } pick[12];
    static char url[1024], u[1024];
    int n = 0, x = LX + 24, w = W - LX - 48, y = TB + 14;
    char t[100];
    nspot = 0;
    cv_rect(LX, TB, W - LX, BODY, PAPER);
    /* the newest of each paper that nobody has read, then the next of each */
    for (int turn = 0; turn < 12 && n < 11; turn++) {
        int from = n;
        for (int p = 0; p < npapers && n < 12; p++) {
            int k = turn;
            const struct pr_rec *best = NULL;
            int64_t under = INT64_MAX;
            do {                        /* the k-th newest */
                best = NULL;
                for (const struct pr_rec *r = NULL; (r = pr_next(&paper[p].st, r)) != NULL;)
                    if (!(r->flags & PR_READ) && r->date < under && (!best || r->date > best->date) && !muted(r))
                        best = r;
                under = best ? best->date : under;
            } while (best && k--);
            if (best)
                pick[n].p = p, pick[n++].r = best;
        }
        if (n == from)
            break;
        for (int i = from + 1; i < n; i++)
            for (int k = i; k > from && pick[k].r->date > pick[k - 1].r->date; k--) {
                __typeof__(pick[0]) q = pick[k];
                pick[k] = pick[k - 1], pick[k - 1] = q;
            }
    }
    cv_rect(x, y, w, 2, 0x18181c);
    cv_rect(x, y + 4, w, 1, 0x18181c);
    cv_font(2, 36, 1);
    cv_centre(x + w / 2, y + 44, "The Front Page", 0x18181c);
    cv_font(2, 12, 2);
    int un = all_unread();
    ksnprintf(t, sizeof t, un == 1 ? "%d story unread" : "%d stories unread", un);
    cv_text(x, y + 42, t, 0x55555c);
    ksnprintf(t, sizeof t, "%d %s", npapers, npapers == 1 ? "paper" : "papers");
    cv_text(x + w - cv_width(t), y + 42, t, 0x55555c);
    cv_rect(x, y + 56, w, 1, 0x18181c);
    y += 66;
    if (!n) {
        cv_font(2, 24, 1);
        cv_centre(x + w / 2, y + 170, !npapers ? "No papers yet" : busy() ? "Hold the front page!" : "You have read it all", 0x3a3a40);
        cv_font(2, 14, 2);
        cv_centre(x + w / 2, y + 200, !npapers ? "Press the green cross to have some delivered." : busy() ? "The papers are on their way\xc9" : "Time to put the kettle on.", 0x66666e);
        return;
    }
    int lead = 0;
    url[0] = 0;
    for (int i = 0; i < n && !url[0] && set.pictures; i++) {
        picture_of(pick[i].p, pick[i].r, u, sizeof u);
        struct pic *q = u[0] ? picture_at(u, true) : NULL;
        if (q && (q->state != P_BAD) && (q->state != P_HERE || (q->info.width >= 180 && q->info.height >= 100)))
            lead = i, ksnprintf(url, sizeof url, "%s", u);
    }
    int bottom = H - FOOT - 12, cw = (w - 48) / 3, lw = cw * 2 + 24, half = n > 3 ? y + 356 : bottom, yy = y;
    const struct pr_rec *r = pick[lead].r;
    struct pic *q = url[0] ? picture_at(url, false) : NULL;
    if (q && q->state == P_HERE) {      /* as much of it as fills the place */
        int ph = 200, iw = q->info.width, ih = q->info.height, sw = iw, sh = (int)((int64_t)iw * ph / lw), sy;
        if (sh > ih)
            sh = ih, sw = (int)((int64_t)ih * lw / ph);
        sy = (ih - sh) / 3;             /* (faces are above the middle) */
        cv_rect(x, y, lw, ph, 0xe8e4d8);
        NFCopyPicture(q->ref, 0, 0, (iw - sw) / 2, sy, sw, sh, cv_px + y * W + x, W, lw, ph);
        yy = y + ph + 6;
    }
    byline(x, yy + 10, lw, pick[lead].p, r);
    int size = yy == y ? 30 : 24, lh = size + 4;
    cv_font(2, size, 1);
    yy += 14 + size;
    yy += lh * lines(x, yy, lw, lh, pr_part(r, PS_TITLE), yy > y + 200 ? 2 : 4, 0x18181c, true) - lh;
    cv_font(2, 14, 0);
    int room = (half - yy - 18) / 18;
    if (room > 0)
        lines(x, yy + 22, lw, 18, pr_part(r, PS_START), MIN(room, 6), 0x33333a, true);
    place(x - 6, y - 4, lw + 12, half - y, pick[lead].p, r);
    int rx = x + lw + 24, ry = y, k = 0;
    cv_rect(rx - 12, y, 1, half - y, 0xc8c4b8);
    for (; k < n && ry < half - 70; k++) {      /* down the right */
        if (k == lead)
            continue;
        if (ry > y)
            cv_rect(rx, ry - 2, cw, 1, 0xc8c4b8);
        ry = column(rx, ry, cw, MIN(half, ry + 124), 14, pick[k].p, pick[k].r);
    }
    if (half < bottom) {                /* and along the bottom */
        cv_rect(x, half + 4, w, 1, 0x18181c);
        for (int c = 0; c < 3 && k < n; k++) {
            if (k == lead)
                continue;
            int cx = x + c * (cw + 24);
            if (c)
                cv_rect(cx - 12, half + 12, 1, bottom - half - 12, 0xc8c4b8);
            column(cx, half + 12, cw, bottom, 14, pick[k].p, pick[k].r);
            c++;
        }
    }
}

/* ---- sheets over the window ---- */
enum { N_NONE, N_ADD, N_EDIT, N_PREFS, N_REMOVE };
enum { K_OK = 1, K_CANCEL, K_REMOVE, K_EVERY = 10, K_EDWIN = 20, K_PICTURES, K_BOOK, K_START = 100 };
static int sheet, sheet_p;
static char fa[400], fb[200], fc[400], sheet_why[260];
static struct app_field fields[3] = { { fa, sizeof fa, 0 }, { fb, sizeof fb, 0 }, { fc, sizeof fc, 0 } };
static const struct { const char *title, *folder, *url; bool ticked; } starts[] = {     /* (ticked: the first time) */
    { "BBC News", "News", "https://feeds.bbci.co.uk/news/rss.xml", true },
    { "BBC Sport", "News", "https://feeds.bbci.co.uk/sport/rss.xml", true },
    { "BBC Scotland", "News", "https://feeds.bbci.co.uk/news/scotland/rss.xml" },
    { "GOV.UK", "News", "https://www.gov.uk/search/news-and-communications.atom" },
    { "Hacker News", "Computers", "https://news.ycombinator.com/rss", true },
    { "Raspberry Pi", "Computers", "https://www.raspberrypi.com/news/feed/", true },
    { "xkcd", "For Fun", "https://xkcd.com/atom.xml" },
    { "On This Day", "For Fun", "https://en.wikipedia.org/w/api.php?action=featuredfeed&feed=onthisday&feedformat=atom", true },
    { "Wikipedia's Best", "For Fun", "https://en.wikipedia.org/w/api.php?action=featuredfeed&feed=featured&feedformat=atom" },
    { "Picture of the Day", "For Fun", "https://en.wikipedia.org/w/api.php?action=featuredfeed&feed=potd&feedformat=atom" },
};
static const int every[4] = { 0, 15, 30, 60 };
static void sheet_box(int *x, int *y, int *w, int *h)
{
    *w = sheet == N_ADD ? 540 : sheet == N_REMOVE ? 420 : 500;
    *h = sheet == N_ADD ? 384 : sheet == N_PREFS ? 330 : sheet == N_REMOVE ? 130 : 230;
    *x = (W - *w) / 2;
    *y = TB + (sheet == N_REMOVE ? 150 : 70);
}
static bool has_paper(const char *url)
{
    for (int i = 0; i < npapers; i++)
        if (!strcmp(paper[i].url, url))
            return true;
    return false;
}
static void show_sheet(int s)
{
    int x, y, w, h;
    sheet = s;
    app_nbuttons = 0;
    app_down = -1;
    app_dirty = true;
    focus = F_NOTHING;
    if (!s)
        return;
    sheet_box(&x, &y, &w, &h);
    const char *ok = s == N_ADD ? "Add" : s == N_REMOVE ? "Remove" : "OK";
    app_add_button(K_OK, B_PUSH, x + w - 96, y + h - 38, 80, 24, ok);
    app_add_button(K_CANCEL, B_PUSH, x + w - 188, y + h - 38, 80, 24, "Cancel");
    focus = s == N_REMOVE ? F_NOTHING : F_A;
    if (s == N_ADD) {
        for (int i = 0; i < (int)ARRAY_SIZE(starts); i++) {
            app_add_button(K_START + i, B_CHECK, x + 24 + i / 4 * 168, y + 214 + i % 4 * 24, 160, 20, starts[i].title);
            app_button(K_START + i)->off = has_paper(starts[i].url);
            app_button(K_START + i)->on = has_paper(starts[i].url);
        }
    } else if (s == N_EDIT) {
        app_add_button(K_REMOVE, B_PUSH, x + 16, y + h - 38, 90, 24, "Remove\xc9");
    } else if (s == N_PREFS) {
        static const char *const words[4] = { "Only when I ask", "Every 15 minutes", "Every 30 minutes", "Every hour" };
        for (int i = 0; i < 4; i++) {
            app_add_button(K_EVERY + i, B_RADIO, x + 24 + i % 2 * 200, y + 66 + i / 2 * 22, 180, 20, words[i]);
            app_button(K_EVERY + i)->on = set.every == every[i];
        }
        app_add_button(K_EDWIN, B_CHECK, x + 24, y + 124, 400, 20, "Edwin the cat brings the news when there is some");
        app_add_button(K_PICTURES, B_CHECK, x + 24, y + 148, 300, 20, "Show pictures");
        app_add_button(K_BOOK, B_CHECK, x + 24, y + 172, 300, 20, "Stories in book type");
        app_button(K_EDWIN)->on = set.edwin;
        app_button(K_PICTURES)->on = set.pictures;
        app_button(K_BOOK)->on = set.book;
        ksnprintf(fa, sizeof fa, "%s", set.mute);
    }
    for (int i = 0; i < 3; i++)
        fields[i].caret = (int)strlen(fields[i].s);
}
static void ask_add(void)
{
    if (sheet)
        return;
    fa[0] = fb[0] = sheet_why[0] = 0;
    if (source >= S_PAPER)
        ksnprintf(fb, sizeof fb, "%s", paper[source - S_PAPER].folder);
    else if (source >= S_FOLDER)
        ksnprintf(fb, sizeof fb, "%s", folders[source - S_FOLDER]);
    show_sheet(N_ADD);
}
static void ask_edit(int p)
{
    if (sheet || p < 0 || p >= npapers)
        return;
    sheet_p = p;
    sheet_why[0] = 0;
    ksnprintf(fa, sizeof fa, "%s", paper[p].title);
    ksnprintf(fb, sizeof fb, "%s", paper[p].folder);
    ksnprintf(fc, sizeof fc, "%s", paper[p].url);
    show_sheet(N_EDIT);
}
static char probed[400];                /* the address just asked for, to be put right */
static void panel_said(const char *why)
{
    say(why);
    if (sheet)
        return;
    ask_add();
    ksnprintf(fa, sizeof fa, "%s", probed);
    fields[0].caret = (int)strlen(fa);
    ksnprintf(sheet_why, sizeof sheet_why, "%s", why);
}
static bool whole_url(const char *typed, char *out, int cap)
{
    static struct bw_url u;
    static char t[BW_URL_MAX];
    while (*typed == ' ')
        typed++;
    if (!*typed)
        return false;
    bool said = holds(typed, "://");
    ksnprintf(t, sizeof t, "%s%s", said ? "" : "https://", bw_starts(typed, strlen(typed), "feed://") ? typed + 7 : typed);
    if (bw_starts(typed, strlen(typed), "feed://"))
        ksnprintf(t, sizeof t, "https://%s", typed + 7);
    pr_address("http://localhost/", t, out, cap);
    return out[0] && bw_url_parse(out, &u) && holds(u.host, ".");
}
static void sheet_ok(void)
{
    char url[400];
    if (sheet == N_ADD) {
        int got = 0;
        for (int i = 0; i < (int)ARRAY_SIZE(starts); i++)
            if (app_button(K_START + i)->on && !app_button(K_START + i)->off)
                got += add_paper(starts[i].url, starts[i].title, fb[0] ? fb : starts[i].folder, false) >= 0;
        if (fa[0]) {
            if (!whole_url(fa, url, sizeof url)) {
                ksnprintf(sheet_why, sizeof sheet_why, "That doesn't look like an address.");
                app_dirty = true;
                return;
            }
            if (has_paper(url)) {
                ksnprintf(sheet_why, sizeof sheet_why, "You have that one already.");
                app_dirty = true;
                return;
            }
            ksnprintf(probed, sizeof probed, "%s", fa);
            got += add_paper(url, "", fb, true) >= 0;
        }
        if (!got && npapers == MAX_P) {
            ksnprintf(sheet_why, sizeof sheet_why, "That is as many papers as fit through the door: %d.", MAX_P);
            app_dirty = true;
            return;
        }
        show_sheet(N_NONE);
        build();
        save_papers();
        return;
    }
    if (sheet == N_REMOVE) {
        show_sheet(N_NONE);
        forget(sheet_p);
        return;
    }
    if (sheet == N_EDIT) {
        struct paper *a = &paper[sheet_p];
        if (!whole_url(fc, url, sizeof url) || (strcmp(url, a->url) && has_paper(url))) {
            ksnprintf(sheet_why, sizeof sheet_why, "That address won't do.");
            app_dirty = true;
            return;
        }
        if (fa[0] && strcmp(fa, a->title))
            ksnprintf(a->title, sizeof a->title, "%s", fa), a->named = true;
        ksnprintf(a->folder, sizeof a->folder, "%s", fb);
        if (strcmp(url, a->url)) {      /* another address: another file, and all of it is fetched */
            char name[40];
            FSSpec s;
            name_of(sheet_p, name, sizeof name);
            if (file_of(name, &s))
                FSpDelete(&s);
            ksnprintf(a->url, sizeof a->url, "%s", url);
            a->etag[0] = a->mod[0] = 0;
            a->wants = a->dirty = true;
        }
        if (source >= S_FOLDER && source < S_PAPER)
            source = S_ALL;
    } else if (sheet == N_PREFS) {
        for (int i = 0; i < 4; i++)
            if (app_button(K_EVERY + i)->on)
                set.every = every[i];
        set.edwin = app_button(K_EDWIN)->on;
        set.pictures = app_button(K_PICTURES)->on;
        set.book = app_button(K_BOOK)->on;
        bw_copy(set.mute, sizeof set.mute, fa, -1);
        lay_out();
    }
    show_sheet(N_NONE);
    count();
    build();
    save_papers();
}
static void button(int id)
{
    if (id == K_OK) {
        sheet_ok();
    } else if (id == K_CANCEL) {
        show_sheet(N_NONE);
    } else if (id == K_REMOVE) {
        show_sheet(N_REMOVE);
    } else if (id >= K_EVERY && id < K_EVERY + 4) {
        for (int i = 0; i < 4; i++)
            app_button(K_EVERY + i)->on = id == K_EVERY + i;
    } else {
        app_button(id)->on = !app_button(id)->on;
    }
    app_dirty = true;
}
static void field_box(int i, int *x, int *y, int *w)
{
    int sx, sy, sw, sh;
    sheet_box(&sx, &sy, &sw, &sh);
    *x = sx + 100;
    *w = sw - 124;
    *y = sheet == N_PREFS ? sy + 224 : sy + 50 + i * 34;
    if (sheet == N_PREFS)
        *x = sx + 24, *w = sw - 48;
    if (sheet == N_ADD)
        *y += 18 * (i == 0);
    if (sheet == N_ADD && i == 1)
        *y += 18, *w = 200;
}
static int nfields(void) { return sheet == N_ADD ? 2 : sheet == N_EDIT ? 3 : sheet == N_PREFS ? 1 : 0; }
static void draw_sheet(void)
{
    static const char *const titles[] = { "", "Have a Paper Delivered", "Paper", "Preferences", "" };
    static const char *const names[2][3] = { { "Address", "Folder", "" }, { "Name", "Folder", "Address" } };
    int x, y, w, h;
    sheet_box(&x, &y, &w, &h);
    cv_begin(), cv_round((x - 3) * 16, (y + 1) * 16, (w + 6) * 16, (h + 6) * 16, 12 * 16), cv_fill_at(0x202030, 0x202030, 70, 0, 0);
    cv_box(x, y, w, h, 9, 0x5a5c70, 0x5a5c70);
    cv_box(x + 1, y + 1, w - 2, h - 2, 8, 0xf6f6fa, 0xe6e7ee);
    cv_font(2, 18, 1);
    cv_text(x + 20, y + 30, titles[sheet], 0x2a2e48);
    cv_font(kFontSans, 12, 0);
    if (sheet == N_ADD) {
        cv_text(x + 20, y + 54, "A news feed's address, or a website's: most say where their news is.", 0x55586c);
        cv_text(x + 20, y + 166, "Or some of these:", 0x55586c);
        static const char *const heads[] = { "News", "Computers", "For Fun" };
        (void)heads;
        cv_rect(x + 20, y + 176, w - 40, 1, 0xc0c4d4);
        cv_font(kFontSans, 10, 0);
        cv_text(x + 24, y + 196, "Leave Folder empty and they sort themselves.", DIM);
    } else if (sheet == N_PREFS) {
        cv_text(x + 20, y + 54, "Look for news:", 0x55586c);
        cv_text(x + 20, y + 216, "Hide stories with these words in them (put commas between):", 0x55586c);
    } else if (sheet == N_REMOVE) {
        char t[160];
        ksnprintf(t, sizeof t, "Stop taking \"%s\"?", paper[sheet_p].title);
        cv_font(kFontSans, 12, 1);
        fit(x + 20, y + 36, w - 40, t, BLACK);
        cv_font(kFontSans, 12, 0);
        cv_text(x + 20, y + 58, "Its stories go too. The ones you saved stay.", 0x55586c);
    } else if (sheet == N_EDIT) {
        char t[200], d[60];
        const struct paper *a = &paper[sheet_p];
        when(a->looked, d, sizeof d, true);
        ksnprintf(t, sizeof t, "%s%s", a->why[0] ? "Last time: " : a->looked ? "Last looked at on " : "", a->why[0] ? a->why : a->looked ? d : "");
        fit(x + 20, y + 168, w - 40, t, a->why[0] ? 0xb03020 : DIM);
    }
    cv_font(kFontSans, 12, 0);
    for (int i = 0; i < nfields(); i++) {
        int fx, fy, fw;
        field_box(i, &fx, &fy, &fw);
        if (sheet != N_PREFS)
            cv_text(x + 24, fy + 15, names[sheet == N_EDIT][i], BLACK);
        app_field_draw(&fields[i], fx, fy, fw, 22, focus == F_A + i);
    }
    if (sheet_why[0])
        fit(x + 20, y + h - 45, w - 40, sheet_why, 0xb03020);
    app_draw_buttons();
}

static void draw(void)
{
    draw_top();
    draw_side();
    if (source == S_FRONT) {
        draw_front();
    } else {
        draw_list();
        draw_reader();
    }
    bar(0, H - FOOT, W, FOOT);
    cv_rect(0, H - FOOT, W, 1, 0x9a9cac);
    cv_font(kFontSans, 11, 0);
    char t[300];
    int n = busy();
    if (tool_over >= 0 && tool_over < T_ALL)
        ksnprintf(t, sizeof t, "%s", tool_words[tool_over]);
    else if (hover >= 0 && laid && hover < doc.nlinks)
        ksnprintf(t, sizeof t, "%s", pool + doc.links[hover]);
    else if (status[0])
        ksnprintf(t, sizeof t, "%s", status);
    else if (n)
        ksnprintf(t, sizeof t, "Fetching the papers: %d to come.", n);
    else
        ksnprintf(t, sizeof t, npapers ? "%d %s, %d unread." : " ", npapers, npapers == 1 ? "paper" : "papers", all_unread());
    fit(12, H - 7, W - 24, t, 0x44465a);
    if (sheet)
        draw_sheet();
}

/* ---- the hand ---- */
enum { G_NONE, G_SIDE, G_LIST, G_PAGE, G_TOOL };
static int grab, grab_at;
static void use_tool(int i)
{
    if (!tool_on(i))
        return;
    if (i == T_LOOK)
        look_all(false);
    else if (i == T_ADD)
        ask_add();
    else if (i == T_DONE)
        mark_all();
    else if (i == T_SAVE)
        save_story();
    else if (i == T_WEB)
        open_url(pr_part(cur_rec(), PS_LINK));
    else
        read_aloud();
}
static int link_at(int x, int y)
{
    if (!laid || source == S_FRONT || sheet || x < RX + 14 || x >= RX + 14 + page.w || y < TB || y >= TB + page.h)
        return -1;
    int i = bw_hit(&doc, x - RX - 14, y - TB + scroll);
    return i >= 0 ? doc.runs[i].link : -1;
}
static void drag_bar(int y)
{
    int total = grab == G_SIDE ? nside : grab == G_LIST ? nlist : (int)doc.height, see = grab == G_SIDE ? SSEEN : grab == G_LIST ? SEEN : page.h, ty, len;
    if (total <= see)
        return;
    thumb(total, see, 0, TB, BODY, &ty, &len);
    int at = (int)((int64_t)(y - grab_at - TB) * (total - see) / MAX(BODY - len, 1));
    at = MAX(MIN(at, total - see), 0);
    *(grab == G_SIDE ? &side_top : grab == G_LIST ? &top : (int *)&scroll) = at;
    app_dirty = true;
}
static void take_bar(int which, int y, int total, int see, int at)
{
    int ty, len;
    if (total <= see)
        return;
    thumb(total, see, at, TB, BODY, &ty, &len);
    grab = which;
    grab_at = y >= ty && y < ty + len ? y - ty : len / 2;
    drag_bar(y);
}
static void press(int x, int y, int clicks, int mods)
{
    (void)mods;
    grab = G_NONE;
    if (sheet) {
        for (int i = 0; i < nfields(); i++) {
            int fx, fy, fw;
            field_box(i, &fx, &fy, &fw);
            if (x >= fx && x < fx + fw && y >= fy && y < fy + 22)
                focus = F_A + i, fields[i].caret = (int)strlen(fields[i].s), app_dirty = true;
        }
        return;
    }
    focus = F_NOTHING;
    app_dirty = true;
    if (y < TB) {
        if (x >= W - 198 && x < W - 14)
            focus = F_FIND;
        for (int i = 0; i < T_ALL; i++)
            if (x >= tool_x(i) && x < tool_x(i) + 32)
                grab = G_TOOL, tool_down = tool_over = i;
        return;
    }
    if (y >= H - FOOT)
        return;
    if (x < SIDE) {
        if (nside > SSEEN && x >= SIDE - SB) {
            take_bar(G_SIDE, y, nside, SSEEN, side_top);
            return;
        }
        int i = side_top + (y - TB - 6) / SROW;
        if (y < TB + 6 || i >= nside || side[i].kind == 1)
            return;
        if (side[i].kind == 2 && (x < 24 || clicks > 1)) {
            shut[side[i].s - S_FOLDER] ^= 1;
            return;
        }
        if (side[i].kind == 3 && clicks > 1) {
            ask_edit(side[i].s - S_PAPER);
            return;
        }
        choose(side[i].s);
        if (side[i].kind == 3 && paper[side[i].s - S_PAPER].why[0])
            trouble(side[i].s - S_PAPER, paper[side[i].s - S_PAPER].why);
        return;
    }
    if (source == S_FRONT) {
        for (int i = 0; i < nspot; i++)
            if (x >= spot[i].x && x < spot[i].x + spot[i].w && y >= spot[i].y && y < spot[i].y + spot[i].h) {
                int p = spot[i].p;
                uint64_t id = spot[i].id;
                choose(S_UNREAD);
                read_story(p, id);
                return;
            }
        return;
    }
    if (x < RX) {
        if (x >= LX + LW - SB) {
            take_bar(G_LIST, y, nlist, SEEN, top);
            return;
        }
        int i = top + (y - TB) / ROW;
        if (i < nlist && (i - top + 1) * ROW <= BODY)
            read_row(i);
        if (clicks > 1 && laid)
            open_url(pr_part(cur_rec(), PS_LINK));
        return;
    }
    if (laid && x >= W - SB) {
        take_bar(G_PAGE, y, (int)doc.height, page.h, (int)scroll);
        return;
    }
    int l = link_at(x, y);
    if (l >= 0 && l < doc.nlinks) {
        static char u[1024];
        pr_address(base_url, pool + doc.links[l], u, sizeof u);
        open_url(u);
    }
}
static int tool_at(int x, int y)
{
    for (int i = 0; i < T_ALL && !sheet && y >= 7 && y < 39; i++)
        if (x >= tool_x(i) && x < tool_x(i) + 32)
            return i;
    return -1;
}
static void drag(int x, int y)
{
    if (grab == G_TOOL)
        tool_over = tool_at(x, y), app_dirty = true;
    else if (grab)
        drag_bar(y);
}
static void release(int x, int y)
{
    int t = tool_down;
    tool_down = -1;
    app_dirty = true;
    if (grab == G_TOOL && t >= 0 && tool_at(x, y) == t)
        use_tool(t);
    grab = G_NONE;
}
static void wheel(int x, int y, int n)
{
    (void)y;
    if (sheet)
        return;
    if (x < SIDE)
        side_top = MAX(MIN(side_top + n, nside - SSEEN), 0);
    else if (source == S_FRONT)
        return;
    else if (x < RX)
        top = MAX(MIN(top + n, nlist - SEEN), 0);
    else if (laid)
        scroll = MAX(MIN(scroll + n * 60, doc.height - page.h), 0);
    app_dirty = true;
}

/* ---- the keyboard ---- */
static void page_by(int by) { scroll = MAX(MIN(scroll + by, doc.height - page.h), 0); app_dirty = true; }
static void key(int ch, int vk, int mods)
{
    (void)vk, (void)mods;
    if (sheet) {
        if (ch == 27)
            show_sheet(N_NONE);
        else if (ch == 13 || ch == 3)
            sheet_ok();
        else if (ch == 9 && nfields())
            focus = F_A + (focus - F_A + 1) % nfields(), app_dirty = true;
        else if (focus >= F_A)
            app_field_key(&fields[focus - F_A], ch);
        return;
    }
    if (focus == F_FIND) {
        if (ch == 27)
            find[0] = 0, focus = F_NOTHING;
        else if (ch == 13 || ch == 3 || ch == 9)
            focus = F_NOTHING;
        else
            app_field_key(&find_field, ch);
        if (source == S_FRONT && find[0])
            choose(S_ALL);
        build();
        return;
    }
    if (ch == 31 || ch == 'j')
        go_on(1, false);
    else if (ch == 30 || ch == 'k')
        go_on(-1, false);
    else if (ch == 'n')
        go_on(1, true);
    else if (ch == ' ' && laid && scroll < doc.height - page.h)
        page_by(page.h - 40);
    else if (ch == ' ')
        go_on(1, true);
    else if (ch == 12)
        page_by(page.h - 40);
    else if (ch == 11)
        page_by(40 - page.h);
    else if (ch == 1)
        page_by(-(int)doc.height);
    else if (ch == 4)
        page_by((int)doc.height);
    else if ((ch == 13 || ch == 3) && laid)
        open_url(pr_part(cur_rec(), PS_LINK));
    else if (ch == 's')
        save_story();
    else if (ch == '/')
        focus = F_FIND, app_dirty = true;
    else if (ch == 27)
        choose(S_FRONT);
}

/* ---- menus ---- */
enum { M_FILE = 129, M_EDIT, M_PAPER, M_STORY };
static void menus(void)
{
    MenuHandle file = GetMenuHandle(M_FILE), edit = GetMenuHandle(M_EDIT), pap = GetMenuHandle(M_PAPER), story = GetMenuHandle(M_STORY);
#define ON(m, i, c) ((c) ? EnableItem(m, i) : DisableItem(m, i))
    int p = source >= S_PAPER ? source - S_PAPER : -1;
    bool typing = focus != F_NOTHING;
    ON(file, 1, !sheet), ON(file, 2, !sheet), ON(file, 3, npapers && !sheet), ON(file, 5, npapers);
    ON(edit, 3, typing), ON(edit, 4, typing || laid), ON(edit, 5, typing), ON(edit, 7, !sheet), ON(edit, 9, !sheet);
    ON(pap, 1, p >= 0 && !sheet), ON(pap, 2, p >= 0), ON(pap, 3, all_unread() > 0), ON(pap, 5, p >= 0 && paper[MAX(p, 0)].site[0]), ON(pap, 7, p >= 0 && !sheet);
    const struct pr_rec *r = laid && !sheet ? cur_rec() : NULL;
    for (int i = 1; i <= 3; i++)
        ON(story, (int16_t)i, npapers && !sheet);
    ON(story, 5, r && pr_part(r, PS_LINK)[0]), ON(story, 6, r && pr_part(r, PS_TALK)[0]), ON(story, 7, r && pr_part(r, PS_AUDIO)[0]);
    ON(story, 9, r != NULL), ON(story, 10, r != NULL), ON(story, 12, r != NULL), ON(story, 13, r && pr_part(r, PS_LINK)[0]);
    ON(story, 15, set.zoom < 3), ON(story, 16, set.zoom > -1);
    CheckItem(story, 9, r && pr_find(&paper[SAVED].st, cur_id));
    CheckItem(story, 12, NFSpeechBusy());
}
static void paste(void)
{
    struct app_field *f = focus == F_FIND ? &find_field : focus >= F_A ? &fields[focus - F_A] : NULL;
    uint32_t off;
    if (!f)
        return;
    Handle h = NewHandle(0);
    int32_t n = h ? GetScrap(h, FOUR_CC('T', 'E', 'X', 'T'), &off) : 0;
    for (int32_t i = 0; i < MIN(n, 1000); i++) {
        char c = ((const char *)G(rd32(h)))[i];
        app_field_key(f, c == '\r' || c == '\n' || c == '\t' ? 0 : (uint8_t)c);
    }
    if (h)
        DisposeHandle(h);
    if (f == &find_field)
        build();
}
static int listed;
static void listed_one(void *ctx, const char *title, const char *url, const char *folder)
{
    (void)ctx;
    int was = npapers;
    if (strlen(url) < sizeof paper[0].url)
        add_paper(url, title, folder, false);
    listed += npapers > was;
}
static void read_list(const FSSpec *s)
{
    int16_t ref;
    if (FSpOpenDF(s, fsRdPerm, &ref)) {
        say("That file couldn't be read.");
        return;
    }
    int32_t n = sizeof text_buf;
    OSErr e = FSRead(ref, &n, text_buf);
    FSClose(ref);
    listed = 0;
    int k = e && e != eofErr ? -1 : pr_opml(utf, pr_to_utf8(text_buf, n, "", utf, UTF_MAX), listed_one, NULL);
    char t[100];
    ksnprintf(t, sizeof t, k < 0 ? "That isn't a list of papers (an OPML file)." : "%d %s added.", listed, listed == 1 ? "paper" : "papers");
    count();
    build();
    save_papers();
    say(t);
}
static void write_list(void)
{
    uint8_t q[60], name[60];
    StandardFileReply r;
    StandardPutFile(nf_pstr(q, "Save the list of papers as:"), nf_pstr(name, "My Papers.opml"), &r);
    if (!r.sfGood)
        return;
    int n = ksnprintf(text_buf, sizeof text_buf, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<opml version=\"2.0\">\n<head><title>Paper Round</title></head>\n<body>\n");
    for (int f = -1; f < nfolders; f++) {
        static char t[400], u[2600], s[2600];
        if (f >= 0) {
            pr_xml(t, sizeof t, folders[f], tk_roman);
            n += ksnprintf(text_buf + n, sizeof text_buf - (size_t)n, "<outline text=\"%s\">\n", t);
        }
        for (int p = 0; p < npapers && n < (int)sizeof text_buf - 6000; p++)
            if (f < 0 ? !paper[p].folder[0] : !strcmp(paper[p].folder, folders[f])) {
                pr_xml(t, sizeof t, paper[p].title, tk_roman);
                pr_xml(u, sizeof u, paper[p].url, tk_roman);
                pr_xml(s, sizeof s, paper[p].site, tk_roman);
                n += ksnprintf(text_buf + n, sizeof text_buf - (size_t)n, "<outline type=\"rss\" text=\"%s\" xmlUrl=\"%s\" htmlUrl=\"%s\"/>\n", t, u, s);
            }
        if (f >= 0)
            n += ksnprintf(text_buf + n, sizeof text_buf - (size_t)n, "</outline>\n");
    }
    n += ksnprintf(text_buf + n, sizeof text_buf - (size_t)n, "</body>\n</opml>\n");
    say(app_write(&r.sfFile, text_buf, n, app->creator, FOUR_CC('T', 'E', 'X', 'T')) ? "It couldn't be saved there." : "The list is saved. Other news readers can read it too.");
}
static void command(int menu, int item)
{
    int p = source >= S_PAPER ? source - S_PAPER : -1;
    const struct pr_rec *r = laid ? cur_rec() : NULL;
    if (menu == M_FILE) {
        if (item == 1)
            ask_add();
        else if (item == 2) {
            StandardFileReply g;
            StandardGetFile(NULL, -1, NULL, &g);
            if (g.sfGood)
                read_list(&g.sfFile);
        } else if (item == 3)
            write_list();
        else if (item == 5)
            look_all(false);
        else if (item == 7)
            app_quit = true;
    } else if (menu == M_EDIT) {
        struct app_field *f = focus == F_FIND ? &find_field : focus >= F_A ? &fields[focus - F_A] : NULL;
        if ((item == 3 || item == 4) && f)
            put_scrap(f->s, (int)strlen(f->s));
        else if (item == 4)
            copy_story();
        if (item == 3 && f)
            f->s[0] = 0, f->caret = 0, app_dirty = true, build();
        if (item == 5)
            paste();
        if (item == 7 && !sheet)
            focus = F_FIND, app_dirty = true;
        if (item == 9 && !sheet)
            sheet_why[0] = 0, show_sheet(N_PREFS);
    } else if (menu == M_PAPER) {
        if (item == 1)
            ask_edit(p);
        else if (item == 2 && p >= 0)
            by_itself = false, paper[p].wants = true;
        else if (item == 3)
            mark_all();
        else if (item == 5 && p >= 0)
            open_url(paper[p].site);
        else if (item == 7 && p >= 0 && !sheet)
            sheet_p = p, sheet_why[0] = 0, show_sheet(N_REMOVE);
    } else if (menu == M_STORY) {
        if (item == 1 || item == 2)
            go_on(item == 1 ? 1 : -1, false);
        else if (item == 3)
            go_on(1, true);
        else if (item >= 15) {
            set.zoom = MIN(MAX(set.zoom + (item == 15 ? 1 : -1), -1), 3);
            lay_out();
            save_papers();
        } else if (!r)
            return;
        else if (item >= 5 && item <= 7)
            open_url(pr_part(r, item == 5 ? PS_LINK : item == 6 ? PS_TALK : PS_AUDIO));
        else if (item == 9)
            save_story();
        else if (item == 10)
            mark(cur_rec(), cur_p, false);
        else if (item == 12)
            read_aloud();
        else if (item == 13)
            put_scrap(pr_part(r, PS_LINK), (int)strlen(pr_part(r, PS_LINK))), say("The address is copied.");
    }
}

/* ---- the turn of the clock ---- */
static void tick(void)
{
    static uint32_t second, turn;
    static int was_busy;
    static bool talked;
    jobs_step();
    pic_step();
    int b = busy();
    if (b != was_busy || (b && TickCount() - turn > 5))
        was_busy = b, turn = TickCount(), app_dirty = true;
    if (app_win == FrontWindow() && !grab) {
        SetPort(app_win);
        Point p;
        GetMouse(&p);
        int l = link_at(p.h, p.v), t = tool_at(p.h, p.v);
        if (l != hover || t != tool_over)
            hover = l, tool_over = t, app_dirty = true;
    }
    if (TickCount() - second < 60)
        return;
    second = TickCount();
    if (talked != NFSpeechBusy())
        talked = !talked, app_dirty = true;
    if (status[0] && TickCount() - status_at > 6 * 60)
        status[0] = 0, app_dirty = true;
    if (set.every && npapers && !b && now_utc() - last_round >= set.every * 60)
        look_all(true);
    static int since;
    if (++since >= 60) {                /* each minute: what was read is written down, and the ages of the stories go on */
        since = 0;
        app_dirty = true;
        for (int p = 0; p <= SAVED; p++)
            if (paper[p].dirty && !b) {
                write_news(p);
                break;
            }
    }
}
static bool closing(void)
{
    NFStopSpeech();
    for (int i = 0; i < (int)ARRAY_SIZE(jobs); i++)
        fetch_stop(&jobs[i].f);
    fetch_stop(&pic_f);
    for (int p = 0; p <= SAVED; p++)
        if (paper[p].dirty)
            write_news(p);
    save_papers();
    return true;
}
static char *room(int32_t n)
{
    Ptr p = NewPtr(n);
    return p ? (char *)Gn(p, (uint32_t)n) : NULL;
}
static void start(void)
{
    bool enough = (pic_buf = room(PIC_MAX)) != NULL && (utf = room(UTF_MAX)) != NULL;
    for (int i = 0; i < (int)ARRAY_SIZE(jobs); i++)
        enough = enough && (jobs[i].buf = room(JOB_MAX)) != NULL;
    if (!enough) {                      /* (the memory it asks for is there before it starts) */
        SysBeep(10);
        ExitToShell();
    }
    for (int i = 0; i < (int)ARRAY_SIZE(jobs); i++)
        jobs[i].p = jobs[i].f.conn = -1;
    pic_f.conn = -1;
    cv_new(&page, RW - 14 - SB - 8, BODY);
    cv_use(&app_canvas);
    read_news(SAVED);
    bool known = load_papers();
    count();
    if (!npapers && !known) {
        ask_add();
        for (int i = 0; i < (int)ARRAY_SIZE(starts); i++)       /* a first bundle, to say yes or no to */
            app_button(K_START + i)->on = starts[i].ticked;
    } else {
        look_all(true);
    }
}

static void resized(void)
{
    static int was_w = W0;
    struct canvas was = page;
    if (cv_new(&page, RW - 14 - SB - 8, BODY)) {
        NFDisposeGWorld(was.gw);
    } else {
        page = was;
    }
    cv_use(&app_canvas);
    int32_t part = doc.height ? scroll * 1000 / doc.height : 0;
    if (laid) {
        lay_out();
        scroll = MAX(MIN(doc.height * part / 1000, doc.height - page.h), 0);
    }
    if (sheet) {                        /* its buttons go with it */
        for (int i = 0; i < app_nbuttons; i++)
            app_buttons[i].x += W / 2 - was_w / 2;
    }
    was_w = W;
}
int main(void)
{
    static struct app a = {
        .name = "Paper Round", .creator = FOUR_CC('N', 'f', 'P', 'R'), .w = W0, .h = H0, .fit = FIT_FLOW, .minw = 860, .minh = 480, .resized = resized, .period = 1, .background = true,
        .start = start, .tick = tick, .draw = draw, .press = press, .drag = drag, .release = release, .key = key, .menus = menus, .command = command,
        .button = button, .close = closing, .wheel = wheel, .open = read_list,
    };
    return app_run(&a);
}
