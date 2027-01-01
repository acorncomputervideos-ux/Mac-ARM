/*
 * Ninefold Navigator - live pages in the window (4.0; original code): what
 * stands between live.c, which has the page's scripts and its tree, and
 * browser.c, which fetches, lays out, draws and hears the reader. Part of
 * browser.c.
 *
 * A page with scripts is laid out from the tree's HTML; when scripts have
 * changed it, it is laid out again. The engine runs on a stack of its own
 * and never waits: where a script wants to go somewhere or the keyboard
 * moved, that is noted here and done when the scripts have returned. If a
 * page's scripts break and take most of its words with them, the page goes
 * back to how it was sent.
 */
#include "live.h"

static bool use_scripts = true;
static struct live *alive;              /* the page in front, if it has scripts */
static Ptr live_mem, live_stk;
enum { LIVE_STACK = 768 * 1024 };
static int32_t live_no;                 /* which one: the history knows its places */
static bool live_begun, live_off;       /* its scripts have started; have been stopped */
static bool live_busy, live_hold;       /* they are at work; the page must keep still a moment */
static bool live_judged, live_acted;    /* they have been seen to work; the reader has done something */
static bool live_fresh_look, live_focus_moved;
static int32_t live_to;                 /* scroll there, -1: no */
static size_t live_had;                 /* the letters on the page before them */
static uint32_t live_due, live_look;    /* when they want to go on; when the page may be laid out next */
static int live_measured;               /* times the page was laid out in this call only to be measured */
static bool live_sleeps;
static struct { bool on; int how; char url[BW_URL_MAX], type[160]; Ptr post; } live_way;       /* where a script wants to go */
static int field_was_len;
static char field_was[BW_VALUE_MAX];    /* what was in the field when typing began */
static const char *go_type;             /* for go: what kind of thing is posted, NULL: a form */

static void lay_out(void);
static void lay_out_again(void);
static void set_title(void);
static void draw_page(void);
static void draw_tabs(void);
static void go(const char *url, bool push, const char *post, int32_t want_scroll);
static bool load_file(const char *path, int32_t most, Ptr *buf, int32_t *n);
static void back(void);
static void forward(void);
static void reload(void);
static void to_utf8(const char *s, char *out, int cap);
static void push_hist(struct tab *t, const char *url, bool push, int32_t was);
static bool too_many_turns(void);

/* ---- time ---- */
static uint64_t live_clock(void)
{
    uint64_t t, f;
    __asm__ volatile("isb\n mrs %0, cntvct_el0\n mrs %1, cntfrq_el0" : "=r"(t), "=r"(f));
    return f ? t / f * 1000000 + t % f * 1000000 / f : 0;
}
static int live_east(void)                      /* minutes, if the clock has been set over the network */
{
    int64_t utc = NFClockUTC();
    int64_t d = utc ? fetch_now() - utc : 0;
    d = (d + (d < 0 ? -450 : 450)) / 900 * 15;
    return ABS(d) > 14 * 60 ? 0 : (int)d;
}
static int64_t live_now(void)
{
    static uint64_t at;
    static int64_t base;
    static int east;
    if (!base) {
        at = live_clock();
        east = live_east();
        base = (fetch_now() - east * 60) * 1000;
    }
    int64_t ms = base + (int64_t)((live_clock() - at) / 1000), real = (fetch_now() - east * 60) * 1000;
    if (ABS(ms - real) > 3000)                  /* the clock has been set */
        base += real - ms, ms = real;
    return ms;
}

/* ---- what pages keep here (localStorage, sessionStorage) ---- */
enum { SHELF_MAX = 69000 };
static struct shelf { char origin[200]; Ptr text; int32_t n; uint32_t used; int32_t tab; } shelves[40];        /* tab 0: kept */
enum { SECRET_SHELF = -1 };                     /* the private tabs' */
static uint32_t shelf_clock;
static bool shelves_changed;

static void origin_of(const struct bw_url *u, char *out, int cap)
{
    if (bw_eq(u->scheme, "file"))
        ksnprintf(out, (size_t)cap, "null");
    else if (u->port)
        ksnprintf(out, (size_t)cap, "%s://%s:%d", u->scheme, u->host, u->port);
    else
        ksnprintf(out, (size_t)cap, "%s://%s", u->scheme, u->host);
}
static void page_origin(char *out, int cap)
{
    static struct bw_url u;
    out[0] = 0;
    if (bw_url_parse(page_url, &u))
        origin_of(&u, out, cap);
}
static void shelf_empty(struct shelf *s)
{
    if (s->text)
        DisposePtr(s->text);
    memset(s, 0, sizeof *s);
}
static struct shelf *shelf_find(const char *origin, int32_t tab, bool make)
{
    struct shelf *old = NULL;
    for (int i = 0; i < (int)ARRAY_SIZE(shelves); i++) {
        struct shelf *s = &shelves[i];
        if (s->text && s->tab == tab && !strcmp(s->origin, origin)) {
            s->used = ++shelf_clock;
            return s;
        }
        if (!old || (old->text && (!s->text || s->used < old->used)))
            old = s;
    }
    if (!make)
        return NULL;
    shelf_empty(old);
    ksnprintf(old->origin, sizeof old->origin, "%s", origin);
    old->tab = tab;
    old->used = ++shelf_clock;
    return old;
}
static void shelf_put(const char *origin, int32_t tab, const char *text, int32_t n)
{
    if (n > SHELF_MAX || n <= 0)
        return;
    Ptr p = NewPtr(n + 1);
    if (!p)
        return;
    char *t = Gn(p, (uint32_t)n + 1);
    memcpy(t, text, (size_t)n);
    t[n] = 0;
    struct shelf *s = shelf_find(origin, tab, true);
    if (s->text)
        DisposePtr(s->text);
    s->text = p;
    s->n = n;
    shelves_changed = shelves_changed || !tab;
}
static void shelves_forget(int32_t tab)         /* a tab's; 0: everything */
{
    for (int i = 0; i < (int)ARRAY_SIZE(shelves); i++)
        if (!tab || shelves[i].tab == tab)
            shelf_empty(&shelves[i]);
    shelves_changed = shelves_changed || !tab;
}

/* ---- what scripts fetch ---- */
/* Another site's answers are shown to a page's scripts only if that site
 * says so (the Fetch standard's CORS): it is told who asks, and before
 * anything out of the ordinary it is asked first. */
struct lreq {
    Ptr self, next;
    int id, body_n, url, method, head, body;    /* where they are in data */
    bool script;
    char data[];
};
static Ptr lreqs;                               /* those waiting, the first first */
#define LREQ(p) ((struct lreq *)Gn(p, sizeof(struct lreq)))
enum { REPLY_MAX = 4 << 20 };
static struct ljob {
    struct fetch f;
    Ptr r, buf;                                 /* 0: it is free */
    int32_t n, cap;
    bool cross, asking, allowed;
    char origin[200], head[8192], extra[6000];
    int head_n;
} ljobs[4];

static void lreq_unlink(Ptr r)
{
    for (Ptr *p = &lreqs; *p; p = &LREQ(*p)->next)
        if (*p == r) {
            *p = LREQ(r)->next;
            return;
        }
}
static void ljob_free(struct ljob *j)
{
    fetch_stop(&j->f);
    if (j->r)
        DisposePtr(j->r);
    if (j->buf)
        DisposePtr(j->buf);
    j->r = j->buf = 0;
    j->n = j->cap = 0;
}
static void live_ask(void *c, int id, const char *url, const char *method, const char *head, const char *body, int n, bool script)
{
    (void)c;
    int a = (int)strlen(url) + 1, b = (int)strlen(method) + 1, h = (int)strlen(head) + 1;
    Ptr p = NewPtr((Size)sizeof(struct lreq) + a + b + h + n + 1);
    if (!p)
        return;
    struct lreq *r = Gn(p, (uint32_t)((int)sizeof(struct lreq) + a + b + h + n + 1));
    *r = (struct lreq){ .self = p, .id = id, .body_n = n, .url = 0, .method = a, .head = a + b, .body = a + b + h, .script = script };
    memcpy(r->data, url, (size_t)a);
    memcpy(r->data + a, method, (size_t)b);
    memcpy(r->data + a + b, head, (size_t)h);
    if (n)
        memcpy(r->data + a + b + h, body, (size_t)n);
    r->data[a + b + h + n] = 0;
    Ptr *q = &lreqs;
    while (*q)
        q = &LREQ(*q)->next;
    *q = p;
}
static void live_drop(void *c, int id)
{
    (void)c;
    for (Ptr p = lreqs; p; p = LREQ(p)->next)
        if (LREQ(p)->id == id) {
            lreq_unlink(p);
            DisposePtr(p);
            return;
        }
    for (int i = 0; i < (int)ARRAY_SIZE(ljobs); i++)
        if (ljobs[i].r && LREQ(ljobs[i].r)->id == id)
            ljob_free(&ljobs[i]);
}

/* A line of a reply's head. Its length, -1: there is none. */
static int head_line(const char *h, int n, const char *name, char *out, int cap)
{
    int k = (int)strlen(name);
    for (int i = 0; i < n;) {
        int e = i;
        while (e < n && h[e] != '\n')
            e++;
        if (e - i > k && h[i + k] == ':' && bw_starts(h + i, (size_t)k, name)) {
            int a = i + k + 1, b = e;
            while (a < b && bw_space(h[a]))
                a++;
            while (b > a && bw_space(h[b - 1]))
                b--;
            bw_copy(out, cap, h + a, b - a);
            return b - a;
        }
        i = e + 1;
    }
    return -1;
}
static bool in_list(const char *list, const char *what, int n)          /* "a, b, c" */
{
    while (*list) {
        while (*list == ',' || bw_space(*list))
            list++;
        int k = 0;
        while (list[k] && list[k] != ',' && !bw_space(list[k]))
            k++;
        if (k == n && bw_starts(list, (size_t)k, what) && k)
            return true;
        if (k == 1 && *list == '*')
            return true;
        list += k;
        while (*list && *list != ',')
            list++;
    }
    return false;
}
static bool lets_in(const struct ljob *j)       /* does the other site allow it? */
{
    char v[300];
    return head_line(j->head, j->head_n, "access-control-allow-origin", v, sizeof v) > 0 && (!strcmp(v, "*") || !strcmp(v, j->origin));
}
static bool live_headed(struct fetch *f)
{
    struct ljob *j = f->owner;
    int n = 0;
    while (n < f->head_n && !(f->head[n] == '\n' && n + 2 < f->head_n && (f->head[n + 1] == '\n' || (f->head[n + 1] == '\r' && f->head[n + 2] == '\n'))))
        n++;
    n = MIN(n + 1, f->head_n);
    int i = 0;
    while (i < n && f->head[i] != '\n')         /* (not "HTTP/1.1 200 OK") */
        i++;
    j->head_n = MIN(n - i, (int)sizeof j->head);
    memcpy(j->head, f->head + i, (size_t)j->head_n);
    char to[200];
    origin_of(&f->u, to, sizeof to);
    j->cross = strcmp(to, j->origin) != 0;
    j->allowed = LREQ(j->r)->script || !j->cross || lets_in(j);
    if (!j->allowed || j->asking)
        return false;
    int32_t want = f->h.length > 0 ? (int32_t)MIN(f->h.length, REPLY_MAX) : 32768;
    j->buf = NewPtr(want);
    j->cap = j->buf ? want : 0;
    j->n = 0;
    return j->buf != 0;
}
static bool live_take(struct fetch *f, const char *d, int n)
{
    struct ljob *j = f->owner;
    if (j->n + n > j->cap) {
        int32_t cap = MAX(j->cap * 2, j->n + n);
        Ptr more = cap > REPLY_MAX * 2 ? 0 : NewPtr(cap);
        if (!more)
            return false;
        memcpy(Gn(more, (uint32_t)MAX(j->n, 1)), Gn(j->buf, (uint32_t)MAX(j->n, 1)), (size_t)j->n);
        DisposePtr(j->buf);
        j->buf = more;
        j->cap = cap;
    }
    memcpy(Gn(j->buf + (uint32_t)j->n, (uint32_t)n), d, (size_t)n);
    j->n += n;
    return true;
}

/* The names of the lines in a request's head that need leave, in `out`. */
static bool odd_lines(const char *h, char *out, int cap)
{
    out[0] = 0;
    while (*h) {
        int k = 0, e = 0;
        while (h[k] && h[k] != ':' && h[k] != '\n')
            k++;
        while (h[e] && h[e] != '\n')
            e++;
        bool type = k == 12 && bw_starts(h, 12, "content-type"), plain = (k == 6 && bw_starts(h, 6, "accept")) || (k == 15 && bw_starts(h, 15, "accept-language")) ||
                                                                        (k == 16 && bw_starts(h, 16, "content-language"));
        if (type) {
            const char *v = h + k + 1;
            while (*v == ' ')
                v++;
            size_t n = (size_t)(h + e - v);
            plain = bw_starts(v, n, "text/plain") || bw_starts(v, n, "application/x-www-form-urlencoded") || bw_starts(v, n, "multipart/form-data");
        }
        if (!plain && k) {
            if (out[0])
                bw_cat(out, cap, ",", 1);
            bw_cat(out, cap, h, k);
        }
        h += e + (h[e] == '\n');
    }
    return out[0];
}
static void ljob_ask(struct ljob *j, bool first)        /* first: ask for leave if that is needed */
{
    struct lreq *r = LREQ(j->r);
    static char url[BW_URL_MAX];
    static char odd[600];
    static struct bw_url u;
    const char *m = r->data + r->method;
    ksnprintf(url, sizeof url, "%s", r->data + r->url);
    j->f.owner = j;
    j->f.headed = live_headed;
    j->f.take = live_take;
    j->head_n = 0;
    j->allowed = false;
    page_origin(j->origin, sizeof j->origin);
    if (bw_starts(j->origin, strlen(j->origin), "https:") && bw_starts(url, strlen(url), "http:"))
        ksnprintf(url, sizeof url, "https:%s", r->data + r->url + 5);
    char to[200] = "", line[260] = "";
    if (bw_url_parse(url, &u))
        origin_of(&u, to, sizeof to);
    bool cross = strcmp(to, j->origin) != 0;
    bool usual = bw_eq(m, "GET") || bw_eq(m, "HEAD") || bw_eq(m, "POST");
    if (!r->script && (cross || !(bw_eq(m, "GET") || bw_eq(m, "HEAD"))))
        ksnprintf(line, sizeof line, "origin: %s\r\n", j->origin);
    bool strange = odd_lines(r->data + r->head, odd, sizeof odd);
    j->asking = first && cross && !r->script && (!usual || strange);
    fetch_ready(&j->f, url, NULL, "*/*");
    page_host(page_url, j->f.from, sizeof j->f.from);
    j->f.part = true;
    j->f.secret = tabs[cur].secret;
    if (j->asking) {
        ksnprintf(j->extra, sizeof j->extra, "%saccess-control-request-method: %s\r\n%s%s%s", line, m, odd[0] ? "access-control-request-headers: " : "", odd, odd[0] ? "\r\n" : "");
        j->f.method = "OPTIONS";
    } else {
        static char v[100];
        ksnprintf(j->extra, sizeof j->extra, "%s%s", line, r->data + r->head);
        if (head_line(r->data + r->head, (int)strlen(r->data + r->head), "accept", v, sizeof v) >= 0)
            j->f.accept = NULL;
        if (!bw_eq(m, "GET") || r->body_n) {
            j->f.method = m;
            j->f.body = r->data + r->body;
            j->f.body_n = r->body_n;
        }
    }
    j->f.extra = j->extra;
    if (strlen(line) + strlen(r->data + r->head) >= sizeof j->extra)
        fetch_fail(&j->f, "", "");
    else
        fetch_ask(&j->f);
}
static bool may_go_on(struct ljob *j)           /* the other site's answer to being asked first */
{
    struct lreq *r = LREQ(j->r);
    static char v[1000], odd[600];
    const char *m = r->data + r->method;
    if (!j->allowed || j->f.h.status < 200 || j->f.h.status > 299)
        return false;
    bool usual = bw_eq(m, "GET") || bw_eq(m, "HEAD") || bw_eq(m, "POST");
    if (!usual && (head_line(j->head, j->head_n, "access-control-allow-methods", v, sizeof v) < 0 || !in_list(v, m, (int)strlen(m))))
        return false;
    if (!odd_lines(r->data + r->head, odd, sizeof odd))
        return true;
    if (head_line(j->head, j->head_n, "access-control-allow-headers", v, sizeof v) < 0)
        return false;
    for (const char *p = odd; *p;) {
        int k = 0;
        while (p[k] && p[k] != ',')
            k++;
        if (!in_list(v, p, k))
            return false;
        p += k + (p[k] == ',');
    }
    return true;
}
/* What of the head a script may see: no cookies; of another site's, what that site says. */
static int seen_head(const struct ljob *j, char *out, int cap)
{
    static char shown[600];
    int n = 0;
    if (!j->cross || head_line(j->head, j->head_n, "access-control-expose-headers", shown, sizeof shown) < 0)
        shown[0] = 0;
    for (int i = 0; i < j->head_n;) {
        int e = i, k = 0;
        while (e < j->head_n && j->head[e] != '\n')
            e++;
        while (i + k < e && j->head[i + k] != ':')
            k++;
        const char *h = j->head + i;
        bool ours = bw_starts(h, (size_t)k, "set-cookie");
        bool usual = in_list("cache-control, content-language, content-length, content-type, expires, last-modified, pragma", h, k);
        if (!ours && k && (!j->cross || usual || in_list(shown, h, k)) && n + e - i + 1 < cap) {
            memcpy(out + n, h, (size_t)(e - i));
            n += e - i;
            out[n++] = '\n';
        }
        i = e + 1;
    }
    return n;
}

/* ---- the engine at work, on its own stack ---- */
enum { OP_START, OP_STEP, OP_MOUSE, OP_KEY, OP_TYPED, OP_SETTLED, OP_FOCUS, OP_SUBMIT, OP_SCROLLED, OP_SIZED, OP_HASH, OP_MOVED, OP_REPLY, OP_NEW };
static struct {
    int op, x, y, mods, button, status, head_n;
    int32_t at;
    bool on, yes;
    const char *s, *head, *body;
    size_t n;
    void *mem;
    size_t size;
    const struct live_api *api;
} lc;

static void live_work(void *arg)
{
    (void)arg;
    struct live *L = alive;
    switch (lc.op) {
    case OP_NEW: alive = live_new(lc.mem, lc.size, lc.api, lc.s, lc.body, lc.n, lc.on, LIVE_STACK * 5 / 8); break;
    case OP_START: live_start(L); break;
    case OP_STEP: lc.status = live_step(L); break;
    case OP_MOUSE: lc.yes = live_mouse(L, lc.s, lc.at, lc.x, lc.y, lc.mods, lc.button); break;
    case OP_KEY: lc.yes = live_key(L, lc.s, lc.at, lc.x, lc.mods); break;
    case OP_TYPED: live_typed(L, lc.at, lc.s, lc.on, lc.x); break;
    case OP_SETTLED: live_settled(L, lc.at); break;
    case OP_FOCUS: live_focus(L, lc.at, lc.on); break;
    case OP_SUBMIT: live_submit(L, lc.at, lc.on); break;
    case OP_SCROLLED: live_scrolled(L); break;
    case OP_SIZED: live_sized(L); break;
    case OP_HASH: live_hash(L, lc.s); break;
    case OP_MOVED: live_moved(L, lc.s, lc.x); break;
    case OP_REPLY: live_reply(L, lc.x, lc.status, lc.s, lc.head, lc.head_n, lc.body, lc.n); break;
    }
}
static bool live_do(int op)
{
    if (live_busy || (op != OP_NEW && (!alive || live_off)))
        return false;
    lc.op = op;
    lc.yes = false;
    live_busy = true;
    live_measured = 0;
    uint64_t t0 = live_clock();
    live_on(live_work, NULL, (uint8_t *)Gn(live_stk, LIVE_STACK) + (LIVE_STACK - 64) - ((uintptr_t)Gn(live_stk, LIVE_STACK) & 15));
    live_busy = false;
    if (live_clock() - t0 > 500000)
        kprintf("page: scripts took %d ms (%d)\n", (int)((live_clock() - t0) / 1000), op);
    live_due = TickCount();                     /* (there may be more to do now) */
    live_sleeps = false;
    SetPort(win);
    return lc.yes;
}

/* ---- what scripts ask of the browser ---- */
static void live_say(void *c, const char *t, int n)
{
    (void)c;
    char s[400];
    bw_copy(s, sizeof s, t, n);
    kprintf("page: %s\n", s);
}
static void live_go(void *c, int how, const char *url, const char *post, const char *type)
{
    (void)c;
    if (live_way.post)
        DisposePtr(live_way.post);
    live_way.post = 0;
    live_way.on = true;
    live_way.how = how;
    ksnprintf(live_way.url, sizeof live_way.url, "%s", url);
    ksnprintf(live_way.type, sizeof live_way.type, "%s", type ? type : "");
    if (post && (live_way.post = NewPtr((Size)strlen(post) + 1)))
        memcpy(Gn(live_way.post, (uint32_t)strlen(post) + 1), post, strlen(post) + 1);
}
static void live_address(void *c, const char *url, bool push)
{
    (void)c;
    if (push && live_acted)
        push_hist(&tabs[cur], url, true, scroll);
    else
        push_hist(&tabs[cur], url, false, scroll);
    hist[hist_pos].life = live_no;
    ksnprintf(page_url, sizeof page_url, "%s", url);
    if (!addr_focus)
        ksnprintf(address, sizeof address, "%s", url);
    live_fresh_look = true;
}
static void live_scroll(void *c, int y)
{
    (void)c;
    live_to = MAX(y, 0);
}
static void live_wants_focus(void *c, int32_t at)
{
    (void)c, (void)at;
    live_focus_moved = true;
}
static bool live_dialog(void *c, int kind, const char *words, char *answer, int cap)
{
    (void)c;
    static uint32_t began;
    static int times;
    uint8_t p[256], who[200];
    char t[1200], host[128];
    Str255 q;
    if (TickCount() - began > 60 * 60)
        began = TickCount(), times = 0;
    if (++times > 12) {                         /* a page that won't let go */
        live_off = true;
        return false;
    }
    t[decode(words, strlen(words), BW_UTF8, false, t, 250)] = 0;
    for (char *s = t; *s; s++)
        *s = *s == '\n' ? '\r' : *s;
    page_host(page_url, host, sizeof host);
    char says[180];
    ksnprintf(says, sizeof says, "%s says:", host[0] ? host : "This page");
    static const uint8_t none[1];
    ParamText(nf_pstr(p, t), nf_pstr(who, says), none, none);
    InitCursor();
    bool ok;
    if (kind != LIVE_PROMPT) {
        ok = NoteAlert(kind == LIVE_ALERT ? 130 : 131, NULL) == 1;
    } else {
        DialogPtr d = GetNewDialog(132, 0, kFirstWindowOfClass);
        if (!d)
            return false;
        int16_t type, item = 0;
        Handle h;
        Rect box;
        t[decode(answer, strlen(answer), BW_UTF8, false, t, 250)] = 0;
        GetDialogItem(d, 3, &type, &h, &box);
        SetDialogItemText(h, nf_pstr(p, t));
        SetDialogDefaultItem(d, 1);
        SetDialogCancelItem(d, 2);
        SelectDialogItemText(d, 3, 0, 32767);
        ShowWindow(d);
        while (item != 1 && item != 2)
            ModalDialog(NULL, &item);
        GetDialogItemText(h, q);
        memcpy(t, q + 1, q[0]);
        t[q[0]] = 0;
        to_utf8(t, answer, cap);
        DisposeDialog(d);
        ok = item == 1;
    }
    SetPort(win);
    live_fresh_look = true;
    return ok;
}
static int live_words_for(void *c, int what, const char *in, char *out, int cap)
{
    (void)c;
    static struct bw_url u;
    char o[200];
    if (what == LIVE_AGENT)
        return ksnprintf(out, (size_t)cap, "%s", BROWSER_AGENT);
    if (!bw_url_parse(page_url, &u))
        return 0;
    if (what == LIVE_COOKIES || what == LIVE_SET_COOKIE) {
        int n = 0;
        for_script = true;
        for_secret = tabs[cur].secret;
        if (what == LIVE_COOKIES)
            n = cookies_for(&u, false, fetch_now(), out, cap);
        else
            cookie_set(&u, in, (int)strlen(in), fetch_now());
        for_script = false;
        return n;
    }
    origin_of(&u, o, sizeof o);
    int32_t tab = *in == 's' ? tabs[cur].id + 1 : tabs[cur].secret ? SECRET_SHELF : 0;
    if (cookie_rule == COOKIES_NONE)
        return 0;
    if (what == LIVE_STORE) {
        struct shelf *s = shelf_find(o, tab, false);
        if (!s || s->n >= cap)
            return 0;
        memcpy(out, Gn(s->text, (uint32_t)s->n), (size_t)s->n);
        return s->n;
    }
    shelf_put(o, tab, in + 1, (int32_t)strlen(in + 1));
    return 0;
}
static bool live_box(void *c, uint32_t from, uint32_t to, int32_t *r)
{
    (void)c;
    bool any = false;
    int32_t x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    for (int i = 0; i < doc.nruns; i++) {
        const struct bw_run *q = &doc.runs[i];
        if (q->at < from || q->at >= to)
            continue;
        int32_t a = q->y, b = q->y + q->h;
        if (q->kind == BW_TEXT || q->kind == BW_BULLET) {
            int up, down;
            metrics(NULL, q->style, &up, &down);
            a = q->y - up, b = q->y + down;
        }
        x0 = any ? MIN(x0, q->x) : q->x, x1 = any ? MAX(x1, q->x + q->w) : q->x + q->w;
        y0 = any ? MIN(y0, a) : a, y1 = any ? MAX(y1, b) : b;
        any = true;
    }
    r[0] = x0, r[1] = y0, r[2] = x1 - x0, r[3] = y1 - y0;
    return any;
}
static void live_view(void *c, int32_t *v)
{
    (void)c;
    Rect r = content_rect();
    GrafPtr wm;
    GetWMgrPort(&wm);
    SetPort(wm);
    Rect s = port_rect();
    SetPort(win);
    v[0] = r.right - r.left, v[1] = r.bottom - r.top, v[2] = scroll, v[3] = doc.width, v[4] = doc.height, v[5] = s.right - s.left, v[6] = s.bottom - s.top;
}
static void live_measure(void *c)
{
    (void)c;
    if (live_hold || ++live_measured > 12)
        return;
    lay_out_again();
    live_fresh_look = true;
}

/* ---- a page's life ---- */
static void live_end(void)
{
    while (lreqs) {
        Ptr p = lreqs;
        lreqs = LREQ(p)->next;
        DisposePtr(p);
    }
    for (int i = 0; i < (int)ARRAY_SIZE(ljobs); i++)
        ljob_free(&ljobs[i]);
    if (live_mem)
        DisposePtr(live_mem);
    if (live_stk)
        DisposePtr(live_stk);
    if (live_way.post)
        DisposePtr(live_way.post);
    live_mem = live_stk = live_way.post = 0;
    live_way.on = false;
    alive = NULL;
}

/* Is there anything for the engine on the page? */
static bool has_scripts(const char *h, size_t n)
{
    for (size_t i = 0; i + 8 < n; i++) {
        if (h[i] == '<' && bw_starts(h + i, n - i, "<script"))
            return true;
        if (bw_space(h[i]) && bw_lower(h[i + 1]) == 'o' && bw_lower(h[i + 2]) == 'n' &&
            (bw_starts(h + i + 1, n - i - 1, "onclick=") || bw_starts(h + i + 1, n - i - 1, "onsubmit=") || bw_starts(h + i + 1, n - i - 1, "onchange=")))
            return true;
        if (h[i] == '"' && bw_starts(h + i, n - i, "\"javascript:"))
            return true;
    }
    return false;
}

/* The page in body[], at url, comes to life (its scripts begin later). */
static void live_begin(const char *url)
{
    static const struct live_api api = { .clock = live_clock, .now_ms = live_now, .char_ref = char_ref, .say = live_say, .ask = live_ask, .drop = live_drop, .go = live_go,
                                         .address = live_address, .scroll = live_scroll, .focus = live_wants_focus, .dialog = live_dialog, .words = live_words_for, .box = live_box,
                                         .view = live_view, .lay_out = live_measure };
    static struct live_api mine;
    live_begun = live_off = live_judged = live_acted = live_fresh_look = live_scrolled_by = live_focus_moved = live_hold = false;
    live_to = -1;
    if (!use_scripts || body_plain || body_cs == BW_MACROMAN || !(bw_starts(url, strlen(url), "http") || bw_starts(url, strlen(url), "file:")) || !has_scripts(body, body_n))
        return;
    int32_t size = 24 << 20;
    if (!(live_stk = NewPtr(LIVE_STACK)))
        return;
    while (!(live_mem = NewPtr(size + 16)) && size > 8 << 20)
        size -= 4 << 20;
    if (!live_mem) {
        live_end();
        return;
    }
    mine = api;
    mine.minutes_east = live_east();
    uintptr_t m = (uintptr_t)Gn(live_mem, (uint32_t)size + 16);
    lc.mem = (void *)((m + 15) & ~(uintptr_t)15);
    lc.size = (size_t)size;
    lc.api = &mine;
    lc.s = url;
    lc.body = body;
    lc.n = body_n;
    lc.on = body_cs != BW_UTF8;
    live_do(OP_NEW);
    if (!alive) {
        live_end();
        return;
    }
    live_no++;
    live_had = live_words(alive);
    live_look = 0;
    live_due = TickCount();
}

/* The HTML to lay out: the page's own, or as its scripts have it. */
static const char *live_source(size_t *n, enum bw_charset *cs)
{
    size_t k;
    const char *h = alive ? live_html(alive, &k) : NULL;
    if (!h) {
        *n = body_n, *cs = body_cs;
        return body;
    }
    *n = k, *cs = BW_UTF8;
    return h;
}

static int field_at_place(int32_t at)
{
    for (int i = 0; i < doc.ninputs && at >= 0; i++)
        if (doc.inputs[i].at == (uint32_t)at && (doc.inputs[i].type == BW_IN_TEXT || doc.inputs[i].type == BW_IN_PASSWORD))
            return i;
    return -1;
}
static void field_remember(void)
{
    if (field >= 0 && field < doc.ninputs)
        ksnprintf(field_was, sizeof field_was, "%s", doc.inputs[field].value);
}

static void live_show(void)                     /* the page, laid out again and drawn */
{
    char was[sizeof doc.title];
    uint32_t t = TickCount();
    ksnprintf(was, sizeof was, "%s", doc.title);
    page_no++;                                  /* (pictures no longer on it may go) */
    if (live_changed(alive))
        lay_out_again();
    if (!addr_focus && !finding)
        field = field_at_place(live_focused(alive));
    if (strcmp(was, doc.title)) {
        set_title();
        draw_tabs();
    }
    if (live_to >= 0) {
        scroll = MIN(live_to, max_scroll());
        sync_bar();
        live_to = -1;
        live_scrolled_by = true;
    }
    SetPort(win);
    draw_page();
    DrawControls(win);
    draw_address();
    live_fresh_look = false;
    live_look = TickCount() + MAX(4, 2 * (TickCount() - t));
}

/* The scripts have returned: what they wanted is done now. soon: the
 * reader waits for it. */
static void live_after(bool soon)
{
    if (!alive || live_hold || live_busy)
        return;
    if (live_stuck(alive) && !live_off) {
        live_off = true;
        said = true;
        set_status("The scripts of this page took too much time or memory, and were stopped.");
    }
    if (live_way.on) {
        static char url[BW_URL_MAX], type[160];
        int how = live_way.how;
        Ptr post = live_way.post;
        live_way.on = false;
        live_way.post = 0;
        ksnprintf(url, sizeof url, "%s", live_way.url);
        ksnprintf(type, sizeof type, "%s", live_way.type);
        if (how == LIVE_TRAVEL) {
            if (url[0] == '-')
                back();
            else
                forward();
        } else if (live_acted || !too_many_turns()) {
            bool push = how == LIVE_PUSH && live_acted;
            if (how == LIVE_RELOAD) {
                reload();
            } else if (bw_starts(url, strlen(url), "http") || (bw_starts(url, strlen(url), "file:") && bw_starts(page_url, strlen(page_url), "file:")) || !strcmp(url, "about:blank")) {
                page_host(page_url, go_from, sizeof go_from);
                go_type = post && type[0] ? type : NULL;
                go(url, push, post ? Gn(post, 1) : NULL, -1);
            }
        }
        if (post)
            DisposePtr(post);
        return;
    }
    if (!live_judged && live_begun) {
        bool done = !live_loading(alive) || live_off || live_acted;
        if (done && live_errors(alive) && live_had > 400 && live_words(alive) * 4 < live_had && !live_acted) {
            live_end();                         /* they have done more harm than good */
            page_no++;
            scroll = 0;
            lay_out();
            sync_bar();
            set_title();
            SetPort(win);
            draw_all();
            said = true;
            set_status("The scripts of this page didn't work here. It is shown as it was sent.");
            return;
        }
        live_judged = done;
    }
    bool due = live_changed(alive) || live_fresh_look || live_to >= 0;
    if (due && (soon || (int32_t)(TickCount() - live_look) >= 0) && !StillDown()) {
        live_show();
        live_focus_moved = false;
    } else if (live_focus_moved && !live_changed(alive)) {
        live_focus_moved = false;
        int f = field_at_place(live_focused(alive));
        if (!addr_focus && !finding && f != field) {
            field = f;
            field_remember();
            redraw_page();
        }
    }
}

static void live_send_field(int i)              /* what is in it now */
{
    static char v[BW_VALUE_MAX * 3];
    if (!alive || i < 0 || i >= doc.ninputs)
        return;
    const struct bw_input *in = &doc.inputs[i];
    to_utf8(in->value, v, sizeof v);
    lc.at = (int32_t)in->at;
    lc.s = v;
    lc.on = in->checked;
    lc.x = in->chosen;
    live_do(OP_TYPED);
}
/* Typing goes to field i now (-1: none): the one left and the one come to hear of it. */
static void live_to_field(int i)
{
    if (i == field)
        return;
    bool held = live_hold;
    live_hold = true;
    if (field >= 0 && field < doc.ninputs) {
        lc.at = (int32_t)doc.inputs[field].at;
        if (strcmp(field_was, doc.inputs[field].value))
            live_do(OP_SETTLED);
        lc.at = (int32_t)doc.inputs[field].at;
        lc.on = false;
        if (i < 0)
            live_do(OP_FOCUS);
    }
    field = i;
    if (i >= 0) {
        field_remember();
        lc.at = (int32_t)doc.inputs[i].at;
        lc.on = true;
        live_do(OP_FOCUS);
    }
    live_focus_moved = false;
    live_hold = held;
}

/* Where in the page's HTML the thing at a point is: what is drawn there,
 * or the smallest thing behind it. */
static int32_t live_spot(Point p, int hit)
{
    Rect c = content_rect();
    int32_t x = p.h - c.left, y = p.v - c.top + scroll, best = -1, size = 0x7fffffff;
    if (hit >= 0)
        return (int32_t)doc.runs[hit].at;
    for (int i = 0; i < doc.nruns; i++) {
        const struct bw_run *r = &doc.runs[i];
        if ((r->kind == BW_FILL || r->kind == BW_FRAME) && x >= r->x && x < r->x + r->w && y >= r->y && y < r->y + r->h && r->w / 4 * (r->h / 4 + 1) <= size) {
            size = r->w / 4 * (r->h / 4 + 1);
            best = (int32_t)r->at;
        }
    }
    return best;
}
static int live_mods(int mods)
{
    return (mods & shiftKey ? LIVE_KEY_SHIFT : 0) | (mods & controlKey ? LIVE_KEY_CTRL : 0) | (mods & optionKey ? LIVE_KEY_ALT : 0) | (mods & cmdKey ? LIVE_KEY_META : 0);
}
static bool live_point(const char *type, int32_t at, Point p, int mods)
{
    Rect c = content_rect();
    lc.s = type;
    lc.at = at;
    lc.x = p.h - c.left;
    lc.y = p.v - c.top;
    lc.mods = live_mods(mods);
    lc.button = 0;
    return live_do(OP_MOUSE);
}
static bool live_press(char ch, int mods)       /* true: a script has dealt with it */
{
    static char last;
    lc.s = ch ? "keydown" : "keyup";
    last = ch = ch ? ch : last;
    lc.at = field >= 0 && field < doc.ninputs ? (int32_t)doc.inputs[field].at : -1;
    lc.x = (uint8_t)ch;
    if (lc.x >= 0x80) {                         /* as Unicode */
        char s[2] = { ch, 0 }, u[8];
        to_utf8(s, u, sizeof u);
        const uint8_t *q = (const uint8_t *)u;
        lc.x = q[0] < 0xe0 ? (q[0] & 31) << 6 | (q[1] & 63) : (q[0] & 15) << 12 | (q[1] & 63) << 6 | (q[2] & 63);
    }
    lc.mods = live_mods(mods);
    return live_do(OP_KEY);
}

/* What their requests brought. */
static void live_replies(void)
{
    static char seen[8192];
    for (int i = 0; i < (int)ARRAY_SIZE(ljobs) && alive; i++) {
        struct ljob *j = &ljobs[i];
        if (!j->r && lreqs && !here()) {
            static struct bw_url u;
            j->r = lreqs;
            lreq_unlink(j->r);
            struct lreq *r = LREQ(j->r);
            r->next = 0;
            if (bw_url_parse(r->data + r->url, &u) && bw_eq(u.scheme, "file")) {        /* a script beside a page on the card */
                bool got = r->script && bw_starts(page_url, strlen(page_url), "file:") && load_file(u.path, REPLY_MAX, &j->buf, &j->n);
                ksnprintf(j->f.url, sizeof j->f.url, "%s", r->data + r->url);
                j->f.h.status = got ? 200 : 0;
                j->f.state = F_DONE;
                j->head_n = 0;
                j->allowed = true;
                j->asking = false;
            } else {
                ljob_ask(j, true);
            }
        }
        if (!j->r)
            continue;
        if (F_BUSY(&j->f))
            fetch_step(&j->f);
        if (F_BUSY(&j->f))
            continue;
        if (j->asking && may_go_on(j)) {
            ljob_ask(j, false);
            continue;
        }
        bool good = j->f.state == F_DONE && j->allowed && !j->asking;
        static const char nothing[1];
        lc.x = LREQ(j->r)->id;
        lc.status = good ? j->f.h.status : 0;
        lc.s = j->f.url;
        lc.head = seen;
        lc.head_n = good ? seen_head(j, seen, sizeof seen) : 0;
        lc.body = good && j->n ? Gn(j->buf, (uint32_t)j->n) : nothing;
        lc.n = good ? (size_t)j->n : 0;
        int32_t life = live_no;
        live_do(OP_REPLY);
        if (life == live_no)
            ljob_free(j);
    }
}

/* Every time round the event loop. Ticks until there is something to do. */
static int live_turn(void)
{
    if (!alive)
        return 60;
    if (!live_begun) {
        live_begun = true;
        live_do(OP_START);
        live_after(false);
        return 1;
    }
    live_replies();
    if (!alive)
        return 1;
    if (live_scrolled_by) {
        live_scrolled_by = false;
        live_do(OP_SCROLLED);
    }
    if (!live_off && !live_sleeps && (int32_t)(TickCount() - live_due) >= 0) {
        live_do(OP_STEP);
        live_sleeps = lc.status < 0;
        live_due = TickCount() + (uint32_t)MIN(MAX(lc.status, 0) * 60 / 1000, 36000);
    }
    live_after(false);
    if (!alive)
        return 1;
    for (int i = 0; i < (int)ARRAY_SIZE(ljobs); i++)
        if (ljobs[i].r)
            return 1;
    if (lreqs)
        return 1;
    int32_t left = live_sleeps ? 60 : (int32_t)(live_due - TickCount());
    if (live_changed(alive) || live_fresh_look)
        left = MIN(left, (int32_t)(live_look - TickCount()));
    return (int)MAX(MIN(left, 60), 1);
}

/* Back or forward to a place that is this same page. */
static bool live_travel(int to)
{
    if (!alive || live_off || hist[to].life != live_no)
        return false;
    hist[hist_pos].scroll = scroll;
    hist_pos = to;
    int32_t y = hist[to].scroll;
    ksnprintf(page_url, sizeof page_url, "%s", hist[to].url);
    ksnprintf(address, sizeof address, "%s", page_url);
    lc.s = page_url;
    lc.x = to;
    live_acted = true;
    live_do(OP_MOVED);
    live_fresh_look = true;
    live_after(true);
    if (alive) {
        scroll_to(y);
        SetPort(win);
        draw_toolbar();
    }
    return true;
}

/* A link to a place on this page. false: it isn't one. */
static bool live_jump(const char *url)
{
    size_t n = 0, m = 0;
    while (url[n] && url[n] != '#')
        n++;
    while (page_url[m] && page_url[m] != '#')
        m++;
    if (!alive || live_off || !url[n] || n != m || memcmp(url, page_url, n))
        return false;
    if (strcmp(url, page_url)) {
        push_hist(&tabs[cur], url, true, scroll);
        hist[hist_pos].life = live_no;
        ksnprintf(page_url, sizeof page_url, "%s", url);
        ksnprintf(address, sizeof address, "%s", url);
        lc.s = page_url;
        live_do(OP_HASH);
        live_after(true);
    }
    if (!alive)
        return true;
    int32_t y = bw_anchor_y(&doc, url + n + 1);
    if (y >= 0 || !url[n + 1])
        scroll_to(MAX(y, 0));
    SetPort(win);
    draw_toolbar();
    return true;
}
