/*
 * Earshot - podcasts (1.9; original code; docs/EARSHOT.md). Shows are
 * found in two open directories, gpodder.net and fyyd.de, or by their
 * feed's address; the ones followed are looked at for new episodes, which
 * play as they come or from the disk, and always go on from where they
 * were left. pod.h: the directories and the faster speech; play.h: the
 * player; the feeds are read by Paper Round's feed.h.
 */
#include "apps/common/app.h"
#include "apps/common/playing.h"
#include "apps/common/letters.h"
#define MP3_NO_STRING
#include "media/mp3.c"
#define BW_URL_MAX 8192                 /* (each hop of a podcast's advertisers adds to the address) */
#include "apps/browser/core.c"
#include "apps/browser/cookies.c"
#define BROWSER_AGENT "Mozilla/5.0 (Ninefold; ARM64) NinefoldEarshot/1.0"
#include "apps/browser/fetch.h"
#include "apps/common/weblink.h"
#include "apps/paperround/feed.h"
#include "pod.h"
#include "play.h"
#pragma clang diagnostic ignored "-Wunused-function"

#ifdef EARSHOT_LOCAL                    /* tests: the directories and the shelf come from a computer at hand */
#define GPODDER EARSHOT_LOCAL "/gpodder.json?q="
#define GPOTAG  EARSHOT_LOCAL "/tag-%s.json"
#define FYYD    EARSHOT_LOCAL "/fyyd.json?title="
#define BBC     EARSHOT_LOCAL "/"
#else
#define GPODDER "https://gpodder.net/search.json?q="
#define GPOTAG  "https://gpodder.net/api/2/tag/%s/40.json"
#define FYYD    "https://api.fyyd.de/0.2/search/podcast?count=30&title="
#define BBC     "https://podcasts.files.bbci.co.uk/"
#endif
#define PLACE "/boot/ninefold/Earshot"
#define DOWN "/boot/Podcasts"

enum { W0 = 1000, H0 = 690, SIDE = 210, BAR = 92, TB = 50, SB = 14, ROW = 62, PAD = 22 };
#define W (app->w)
#define H (app->h)
#define VX SIDE                         /* the page */
#define VY TB
#define VW (W - SIDE - SB)
#define VH (H - TB - BAR)
enum { INK = 0x221d33, DIM = 0x7b7590, FAINT = 0xe6e2ef, ACC = 0x6b3fd4, ACC2 = 0xf08a2c, PAGE = 0xffffff, SIDEC = 0xf0edf7 };

/* ---- what there is ---- */
struct ep { uint64_t id; int64_t date; int32_t secs, size; char title[160], url[900], about[900]; };
struct show {
    char url[600], title[100], author[80], site[400], art[600], text[700], tag[120], why[120];
    int64_t looked, since;              /* since: older episodes aren't news */
    bool itself, wants;                 /* fetch new ones without asking; look at it now */
    int nnew, nrec;
    struct ep rec[6];                   /* its newest */
};
enum { MAX_SHOWS = 80, MAX_EPS = 1500, MAX_KEPT = 240, MAX_PLACES = 4000 };
static struct show shows[MAX_SHOWS];
static int nshows;

/* episodes begun, waiting their turn, or on the disk: all of what is needed to play them */
enum { K_NEXT = 1, K_WANT = 2, K_HERE = 4 };
struct item { struct ep e; char show[100], surl[600], art[600], path[200]; uint32_t flags; int64_t when; int32_t order, have, whole; };
static struct item kept[MAX_KEPT];
static int nkept;
static int32_t next_order = 1;
static struct place { uint64_t id; uint32_t ms, len; int64_t when; uint32_t done, spare; } places[MAX_PLACES];
static int nplaces;
static bool dirty_shows, dirty_kept, dirty_places;
static uint32_t save_at;

static struct item cur;                 /* in the player; no e.url: nothing */
static uint32_t cur_saved;              /* where it was when that was last written down */
static int sleep_kind;                  /* 0, minutes, or -1: when this one ends */
static uint32_t sleep_at;
static int off_utc;

/* ---- what is on the page ---- */
enum { V_HOME, V_FIND, V_NEXT, V_DOWN, V_SHOW };
static int view = V_HOME, back_to = V_HOME, view_show;     /* the show followed, or -1 */
static struct show vs;                  /* the show looked at */
static struct ep *eps;                  /* its episodes */
static Ptr eps_mem;
static int neps;
static uint64_t open_id;                /* the row that is open, with its notes */
static int scroll, tall, side_scroll;
static char find[80], asked[80], filter[80];
static struct app_field find_field = { find, sizeof find, 0 };
static bool typing;
static struct pod_found hits[90];
static int nhits;
static int looking;                     /* directories still to answer */
static int tag_on = -1;
static char status[260];
static uint32_t status_at;
static void say(const char *s) { ksnprintf(status, sizeof status, "%s", s); status_at = TickCount(); app_dirty = true; }

static const struct { const char *file, *title, *by; } shelf[] = {
    { "b006qykl.rss", "In Our Time", "BBC Radio 4" }, { "b006qnmr.rss", "Desert Island Discs", "BBC Radio 4" },
    { "p02nq0gn.rss", "Global News Podcast", "BBC World Service" }, { "b00snr0w.rss", "The Infinite Monkey Cage", "BBC Radio 4" },
    { "p07mdbhg.rss", "You're Dead to Me", "BBC Radio 4" }, { "p02pc9pj.rss", "Friday Night Comedy", "BBC Radio 4" },
    { "p02nrss1.rss", "More or Less", "BBC Radio 4" }, { "p02nrsln.rss", "Football Daily", "BBC Radio 5 Live" },
    { "p016tmg1.rss", "The History Hour", "BBC World Service" }, { "p05299nl.rss", "Newscast", "BBC News" },
    { "p02nrvd3.rss", "Composer of the Week", "BBC Radio 3" }, { "b006qtl3.rss", "The World Tonight", "BBC Radio 4" },
};
static const char *const tags[][2] = { { "Comedy", "comedy" }, { "Science", "science" }, { "History", "history" }, { "Music", "music" }, { "Technology", "technology" },
                                       { "News", "news" }, { "Sport", "sports" }, { "Games", "games" }, { "Stories", "storytelling" }, { "Film", "film" } };

/* ---- small things ---- */
static uint32_t key_of(const char *s) { uint64_t h = pr_hash(s, 0); return (uint32_t)(h ^ h >> 32); }
static int64_t now_utc(void)
{
    int64_t local = (int64_t)NFClockNow() - 2082844800, u = NFClockUTC();
    if (u > 0) {
        int64_t d = local - u;
        off_utc = (int)((d + (d < 0 ? -450 : 450)) / 900 * 900);
    }
    return local - off_utc;
}
static int64_t fetch_now(void) { return now_utc(); }
static bool file_of(const char *name, FSSpec *s)
{
    static bool made;
    char p[160];
    int32_t dir;
    if (!made) {
        if (NFPathToSpec(PLACE, s) == fnfErr)
            FSpDirCreate(s, smSystemScript, &dir);
        if (NFPathToSpec(PLACE "/Pictures", s) == fnfErr)
            FSpDirCreate(s, smSystemScript, &dir);
        if (NFPathToSpec(PLACE "/Shows", s) == fnfErr)
            FSpDirCreate(s, smSystemScript, &dir);
        made = true;
    }
    ksnprintf(p, sizeof p, PLACE "/%s", name);
    OSErr e = NFPathToSpec(p, s);
    return !e || e == fnfErr;
}
static int32_t load_file(const char *name, void *to, int32_t cap)
{
    FSSpec s;
    int16_t ref;
    if (!file_of(name, &s) || FSpOpenDF(&s, fsRdPerm, &ref))
        return -1;
    int32_t n = cap;
    OSErr e = FSRead(ref, &n, to);
    FSClose(ref);
    return e && e != eofErr ? -1 : n;
}
static bool save_file(const char *name, const void *d, int32_t n)
{
    FSSpec s;
    return file_of(name, &s) && !app_write(&s, d, n, app->creator, FOUR_CC('p', 'r', 'e', 'f'));
}
static void ago(int64_t t, char *o, int cap)
{
    int64_t d = now_utc() - t, day = (now_utc() + off_utc) / 86400 - (t + off_utc) / 86400;
    if (!t)
        o[0] = 0;
    else if (d < 3600 && d > -3600)
        ksnprintf(o, (size_t)cap, "Just now");
    else if (day <= 0)
        ksnprintf(o, (size_t)cap, "Today");
    else if (day == 1)
        ksnprintf(o, (size_t)cap, "Yesterday");
    else if (day < 7)
        ksnprintf(o, (size_t)cap, "%d days ago", (int)day);
    else {
        int y, m = 1, days = (int)((t + off_utc) / 86400);
        for (y = 1970; pr_days(y + 1, 1, 1) <= days; y++)
            ;
        while (m < 12 && pr_days(y, m + 1, 1) <= days)
            m++;
        static const char mon[] = "Jan\0Feb\0Mar\0Apr\0May\0Jun\0Jul\0Aug\0Sep\0Oct\0Nov\0Dec";
        ksnprintf(o, (size_t)cap, "%d %s %d", (int)(days - pr_days(y, m, 1)) + 1, mon + (m - 1) * 4, y);
    }
}
static void mins(int secs, char *o, int cap)
{
    int m = (secs + 30) / 60;
    if (m >= 60)
        ksnprintf(o, (size_t)cap, m % 60 ? "%d hr %d min" : "%d hr", m / 60, m % 60);
    else
        ksnprintf(o, (size_t)cap, "%d min", MAX(m, 1));
}
static void clock_of(uint32_t ms, char *o, int cap)
{
    int s = (int)(ms / 1000);
    if (s >= 3600)
        ksnprintf(o, (size_t)cap, "%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60);
    else
        ksnprintf(o, (size_t)cap, "%d:%02d", s / 60, s % 60);
}
static bool holds(const char *s, const char *w)
{
    for (; *s; s++) {
        int i = 0;
        while (w[i] && bw_lower(s[i]) == bw_lower(w[i]))
            i++;
        if (!w[i])
            return true;
    }
    return !*w;
}
static struct place *place_of(uint64_t id, bool make)
{
    int old = 0;
    for (int i = 0; i < nplaces; i++) {
        if (places[i].id == id)
            return &places[i];
        if (places[i].when < places[old].when)
            old = i;
    }
    if (!make)
        return NULL;
    struct place *p = &places[nplaces < MAX_PLACES ? nplaces++ : old];
    *p = (struct place){ .id = id, .when = now_utc() };
    return p;
}
static struct item *kept_of(uint64_t id)
{
    for (int i = 0; i < nkept; i++)
        if (kept[i].e.id == id)
            return &kept[i];
    return NULL;
}
static bool begun(const struct place *p) { return p && !p->done && p->ms > 5000; }
static int show_at(const char *url)
{
    for (int i = 0; i < nshows; i++)
        if (pod_same(shows[i].url, url))
            return i;
    return -1;
}
/* A place for it among those kept; the oldest that is only half heard makes way. */
static struct item *keep(const struct item *it)
{
    struct item *k = kept_of(it->e.id);
    if (k)
        return k;
    if (nkept == MAX_KEPT) {
        int old = -1;
        for (int i = 0; i < nkept; i++)
            if (!kept[i].flags && kept[i].e.id != cur.e.id && (old < 0 || kept[i].when < kept[old].when))
                old = i;
        if (old < 0)
            return NULL;
        kept[old] = kept[--nkept];
    }
    kept[nkept] = *it;
    kept[nkept].flags = 0;
    kept[nkept].when = now_utc();
    dirty_kept = true;
    return &kept[nkept++];
}
static void drop_unused(void)           /* those that nothing holds here any more */
{
    for (int i = 0; i < nkept; i++)
        if (!kept[i].flags && !begun(place_of(kept[i].e.id, false)) && kept[i].e.id != cur.e.id)
            kept[i--] = kept[--nkept], dirty_kept = true;
}

/* ---- written down ---- */
static char *io;                        /* a big buffer: feeds, and files */
static Ptr io_mem;
enum { IO_MAX = 9 << 20 };
static int io_n;
static bool io_bad;
static int io_end;                      /* read up to here */
static void put_n(const void *d, int n) { if (io_n + n <= IO_MAX) memcpy(io + io_n, d, (size_t)n), io_n += n; }
static void put_i(int64_t v) { put_n(&v, 8); }
static void put_s(const char *s) { put_n(s, (int)strlen(s) + 1); }
static int64_t get_i(void)
{
    int64_t v = 0;
    if (io_n + 8 > io_end)
        io_bad = true;
    else
        memcpy(&v, io + io_n, 8), io_n += 8;
    return v;
}
static void get_s(char *o, int cap)
{
    int k = 0;
    o[0] = 0;
    while (io_n < io_end && io[io_n]) {
        if (k < cap - 1)
            o[k++] = io[io_n];
        io_n++;
    }
    o[k] = 0;
    if (io_n++ >= io_end)
        io_bad = true;
}
/* (MIN and MAX look at what they are given twice, and this reads on each time) */
static int get_in(int lo, int hi)
{
    int64_t v = get_i();
    return (int)MIN(MAX(v, lo), hi);
}
#define GET(x) get_s(x, sizeof (x))
static void put_ep(const struct ep *e)
{
    put_i((int64_t)e->id), put_i(e->date), put_i(e->secs), put_i(e->size);
    put_s(e->title), put_s(e->url), put_s(e->about);
}
static void get_ep(struct ep *e)
{
    e->id = (uint64_t)get_i(), e->date = get_i(), e->secs = (int32_t)get_i(), e->size = (int32_t)get_i();
    GET(e->title), GET(e->url), GET(e->about);
}
enum { MARK = 0x31736145 };             /* "Eas1" */
static bool begin_read(const char *name)
{
    io_end = load_file(name, io, IO_MAX);
    io_n = 0;
    io_bad = false;
    return io_end >= 8 && get_i() == MARK;
}
static bool io_free = true;             /* no feed is coming into it */
static void save_shows(void)
{
    io_n = 0;
    put_i(MARK), put_i(nshows), put_i(volume), put_i(pl.percent);
    for (int i = 0; i < nshows; i++) {
        const struct show *s = &shows[i];
        put_s(s->url), put_s(s->title), put_s(s->author), put_s(s->site), put_s(s->art), put_s(s->text), put_s(s->tag);
        put_i(s->looked), put_i(s->since), put_i(s->itself), put_i(s->nrec);
        for (int k = 0; k < s->nrec; k++)
            put_ep(&s->rec[k]);
    }
    dirty_shows = !save_file("Followed", io, io_n);
}
static void load_shows(void)
{
    if (!begin_read("Followed"))
        return;
    int n = (int)get_i();
    volume = get_in(0, 256);
    pl.percent = get_in(80, 200);
    for (int i = 0; i < MIN(n, MAX_SHOWS) && !io_bad; i++) {
        struct show *s = &shows[i];
        GET(s->url), GET(s->title), GET(s->author), GET(s->site), GET(s->art), GET(s->text), GET(s->tag);
        s->looked = get_i(), s->since = get_i(), s->itself = get_i() != 0;
        s->nrec = get_in(0, (int)ARRAY_SIZE(s->rec));
        for (int k = 0; k < s->nrec; k++)
            get_ep(&s->rec[k]);
        nshows += !io_bad;
    }
}
static void save_kept(void)
{
    io_n = 0;
    put_i(MARK), put_i(nkept), put_i((int64_t)cur.e.id), put_i(next_order);
    for (int i = 0; i < nkept; i++) {
        const struct item *k = &kept[i];
        put_ep(&k->e);
        put_s(k->show), put_s(k->surl), put_s(k->art), put_s(k->path);
        put_i(k->flags), put_i(k->when), put_i(k->order), put_i(k->have), put_i(k->whole);
    }
    dirty_kept = !save_file("Kept", io, io_n);
}
static uint64_t last_id;                /* what was in the player */
static void load_kept(void)
{
    if (!begin_read("Kept"))
        return;
    int n = (int)get_i();
    last_id = (uint64_t)get_i();
    next_order = (int32_t)get_i();
    for (int i = 0; i < MIN(n, MAX_KEPT) && !io_bad; i++) {
        struct item *k = &kept[i];
        get_ep(&k->e);
        GET(k->show), GET(k->surl), GET(k->art), GET(k->path);
        k->flags = (uint32_t)get_i(), k->when = get_i(), k->order = (int32_t)get_i(), k->have = (int32_t)get_i(), k->whole = (int32_t)get_i();
        nkept += !io_bad;
    }
}
static void save_places(void) { dirty_places = !save_file("Places", places, nplaces * (int)sizeof places[0]); }
static void save_all(void)
{
    if (dirty_places)
        save_places();
    if (!io_free)
        return;
    if (dirty_kept)
        save_kept();
    if (dirty_shows)
        save_shows();
}
static void list_name(const char *url, char *o, int cap) { ksnprintf(o, (size_t)cap, "Shows/%08x", key_of(url)); }
static void save_list(const char *url)  /* eps, as they are */
{
    char name[40];
    list_name(url, name, sizeof name);
    io_n = 0;
    put_i(MARK), put_i(neps);
    for (int i = 0; i < neps; i++)
        put_ep(&eps[i]);
    save_file(name, io, io_n);
}
static bool load_list(const char *url)
{
    char name[40];
    list_name(url, name, sizeof name);
    neps = 0;
    if (!io_free || !begin_read(name))
        return false;
    int n = (int)get_i();
    for (int i = 0; i < MIN(n, MAX_EPS) && !io_bad; i++)
        get_ep(&eps[i]), neps += !io_bad;
    return neps > 0;
}

/* ---- pictures ---- */
enum { ART = 168, MAX_ARTS = 72 };
enum { A_NONE, A_WANTED, A_COMING, A_HERE, A_BAD };
static struct art { int state; Ptr mem; uint32_t used; char url[600]; } arts[MAX_ARTS];
static uint32_t art_turn;
static struct fetch art_f;
static int art_at = -1, art_n, art_try;
static char *art_buf;
static Ptr art_mem;
enum { ART_MAX = 6 << 20 };
static void art_name(const char *url, char *o, int cap) { ksnprintf(o, (size_t)cap, "Pictures/%08x", key_of(url)); }
static const uint32_t *art_of(const char *url)
{
    struct art *old = NULL;
    if (!url[0])
        return NULL;
    for (int i = 0; i < MAX_ARTS; i++) {
        struct art *a = &arts[i];
        if (a->state && !strcmp(a->url, url)) {
            a->used = ++art_turn;
            return a->state == A_HERE ? Gn(a->mem, ART * ART * 4) : NULL;
        }
        if (a->state != A_COMING && (!old || a->used < old->used))
            old = a;
    }
    if (!old || (!old->mem && !(old->mem = NewPtr(ART * ART * 4))))
        return NULL;
    ksnprintf(old->url, sizeof old->url, "%s", url);
    old->used = ++art_turn;
    char name[40];
    art_name(url, name, sizeof name);
    old->state = load_file(name, Gn(old->mem, ART * ART * 4), ART * ART * 4) == ART * ART * 4 ? A_HERE : A_WANTED;
    return old->state == A_HERE ? Gn(old->mem, ART * ART * 4) : NULL;
}
static bool art_headed(struct fetch *f) { return f->h.status == 200 && f->h.length < ART_MAX; }
static bool art_take(struct fetch *f, const char *d, int n)
{
    (void)f;
    if (art_n + n > ART_MAX)
        return false;
    memcpy(art_buf + art_n, d, (size_t)n);
    art_n += n;
    return true;
}
/* The BBC's picture server makes any size of its pictures: 3000 across is far more than is wanted here. */
static void art_smaller(char *u)
{
    for (char *p = u; *p; p++)
        if (bw_starts(p, strlen(p), "/ic/3000x3000/")) {
            memcpy(p, "/ic/400x400/", 12);
            memmove(p + 12, p + 14, strlen(p + 14) + 1);
            return;
        }
}
static bool worth_keeping(const char *url)      /* on the disk: a show that is followed, or an episode that is kept */
{
    for (int i = 0; i < nshows; i++)
        if (!strcmp(shows[i].art, url))
            return true;
    for (int i = 0; i < nkept; i++)
        if (!strcmp(kept[i].art, url))
            return true;
    return false;
}
static void art_step(void)
{
    static char u[600];
    if (art_at < 0) {
        for (int i = 0; i < MAX_ARTS; i++)
            if (arts[i].state == A_WANTED && (art_at < 0 || arts[i].used < arts[art_at].used))
                art_at = i;
        if (art_at < 0)
            return;
        if (!art_mem && (art_mem = NewPtr(ART_MAX)) != 0)
            art_buf = Gn(art_mem, ART_MAX);
        if (!art_buf) {
            arts[art_at].state = A_BAD, art_at = -1;
            return;
        }
        arts[art_at].state = A_COMING;
        ksnprintf(u, sizeof u, "%s", arts[art_at].url);
        art_smaller(u);
        art_try = strcmp(u, arts[art_at].url) != 0;     /* the whole one, if there is no smaller */
        goto ask;
    }
    if (F_BUSY(&art_f)) {
        fetch_step(&art_f);
        if (F_BUSY(&art_f))
            return;
    }
    struct art *a = &arts[art_at];
    NFPictureInfo info;
    int32_t ref = art_f.state == F_DONE && !art_f.cut && art_n ? NFOpenPictureData(art_buf, art_n, &info) : 0;
    a->state = A_BAD;
    if (ref > 0 && info.width > 0 && info.height > 0) {
        int side = MIN(info.width, info.height);
        uint32_t *to = Gn(a->mem, ART * ART * 4);
        if (!NFCopyPicture(ref, 0, 0, (info.width - side) / 2, (info.height - side) / 2, side, side, to, ART, ART, ART)) {
            a->state = A_HERE;
            app_dirty = true;
            if (worth_keeping(a->url)) {
                char name[40];
                art_name(a->url, name, sizeof name);
                save_file(name, to, ART * ART * 4);
            }
        }
    }
    if (ref > 0)
        NFClosePicture(ref);
    if (a->state == A_BAD && art_try) {
        art_try = 0;
        a->state = A_COMING;
        ksnprintf(u, sizeof u, "%s", a->url);
        goto ask;
    }
    art_at = -1;
    return;
ask:
    art_n = 0;
    art_f.headed = art_headed;
    art_f.take = art_take;
    fetch_ready(&art_f, u, NULL, "image/jpeg, image/png, image/gif;q=0.8, */*;q=0.5");
    fetch_ask(&art_f);
}
static void keep_art(const char *url)   /* it came before the show was followed */
{
    for (int i = 0; i < MAX_ARTS; i++)
        if (arts[i].state == A_HERE && !strcmp(arts[i].url, url)) {
            char name[40];
            art_name(url, name, sizeof name);
            save_file(name, Gn(arts[i].mem, ART * ART * 4), ART * ART * 4);
        }
}

/* ---- feeds, one at a time ---- */
enum { J_NONE, J_VIEW, J_FOLLOWED };
static struct fetch feed;
static int job, job_show, raw_n;
static bool job_same;                   /* the server says: nothing has changed */
static char job_url[600], job_tag[120], job_extra[200];
static bool view_wants, view_coming;
static char view_why[200];
static bool feed_headed(struct fetch *f)
{
    if (f->h.status == 304)
        job_same = true;
    job_tag[0] = 0;
    for (int i = 0; i + 6 < f->head_n; i++)     /* its mark for this edition */
        if (f->head[i] == '\n' && bw_starts(f->head + i + 1, (size_t)(f->head_n - i - 1), "etag:")) {
            int k = i + 6, n = 0;
            while (k < f->head_n && f->head[k] == ' ')
                k++;
            while (k + n < f->head_n && f->head[k + n] != '\r' && f->head[k + n] != '\n')
                n++;
            if (n < (int)sizeof job_tag)
                bw_copy(job_tag, sizeof job_tag, f->head + k, n);
            break;
        }
    return f->h.status == 200;
}
static bool feed_take(struct fetch *f, const char *d, int n)
{
    (void)f;
    int k = MIN(n, IO_MAX - 1 - raw_n);
    memcpy(io + raw_n, d, (size_t)k);
    raw_n += k;
    return k == n;
}
struct taking { struct ep *to; int n, cap; };
static void take_ep(void *ctx, struct pr_item *it)
{
    struct taking *t = ctx;
    if (!it->audio[0] || t->n >= t->cap || strlen(it->audio) >= sizeof t->to->url)
        return;
    struct ep *e = &t->to[t->n++];
    e->id = it->id;
    e->date = it->date;
    e->secs = it->secs;
    e->size = it->size;
    ksnprintf(e->title, sizeof e->title, "%s", it->title);
    ksnprintf(e->url, sizeof e->url, "%s", it->audio);
    int k = pr_plain(it->body, it->body_n, e->about, sizeof e->about);
    if (k >= (int)sizeof e->about - 3) {
        while (k > 600 && e->about[k - 1] != ' ')
            k--;
        e->about[k] = 0;
        e->about[k - 1] = (char)0xc9;
    }
}
static void newest_first(struct ep *e, int n)
{
    /* nearly always so already; some shows send the oldest first */
    static struct ep t;
    if (n > 1 && e[0].date < e[n - 1].date)
        for (int i = 0; i < n / 2; i++)
            t = e[i], e[i] = e[n - 1 - i], e[n - 1 - i] = t;
    for (int i = 1; i < n; i++)
        for (int k = i; k && e[k].date > e[k - 1].date && i - k < 40; k--)
            t = e[k], e[k] = e[k - 1], e[k - 1] = t;
}
static bool is_new(const struct show *s, const struct ep *e)
{
    const struct place *p = e->date > s->since ? place_of(e->id, false) : NULL;
    return e->date > s->since && !(p && (p->done || p->ms > 5000));
}
static void count(void)
{
    for (int i = 0; i < nshows; i++) {
        shows[i].nnew = 0;
        for (int k = 0; k < shows[i].nrec; k++)
            shows[i].nnew += is_new(&shows[i], &shows[i].rec[k]);
    }
}
static void make_item(struct item *it, const struct show *s, const struct ep *e)
{
    memset(it, 0, sizeof *it);
    it->e = *e;
    ksnprintf(it->show, sizeof it->show, "%s", s->title);
    ksnprintf(it->surl, sizeof it->surl, "%s", s->url);
    ksnprintf(it->art, sizeof it->art, "%s", s->art);
}
static void want_download(const struct item *it)
{
    struct item *k = keep(it);
    if (!k)
        say("There is no room for more. Remove a few downloads first.");
    else if (!(k->flags & (K_WANT | K_HERE)))
        k->flags |= K_WANT, k->order = next_order++, dirty_kept = true;
    app_dirty = true;
}
/* What came for job_url, in io. */
static void feed_came(void)
{
    static struct pr_about about;
    static struct ep first[1];
    char why[200] = "";
    int which = job == J_FOLLOWED ? job_show : show_at(job_url);
    bool looked_at = view == V_SHOW && pod_same(vs.url, job_url);
    struct taking t = { eps, 0, MAX_EPS };
    static Ptr other;
    if (feed.state != F_DONE && !job_same) {
        ksnprintf(why, sizeof why, "%s", feed.why[0] ? feed.why : "It couldn't be fetched.");
    } else if (feed.h.status != 200 && !job_same) {
        ksnprintf(why, sizeof why, feed.h.status == 404 || feed.h.status == 410 ? "There is no show at that address any more." : "The show's server said no (%d).", feed.h.status);
    } else if (!job_same) {
        if (!looked_at) {               /* the page keeps what it shows */
            if (!other)
                other = NewPtr(MAX_EPS * (int32_t)sizeof(struct ep));
            t.to = other ? Gn(other, MAX_EPS * sizeof(struct ep)) : first;
            t.cap = other ? MAX_EPS : 1;
        }
        const char *text = io;
        int n = raw_n;
        Ptr conv = 0;
        enum bw_charset set = BW_UTF8;
        io[raw_n] = 0;
        if (n > 2 && !memcmp(io, "\xef\xbb\xbf", 3)) {
            text += 3, n -= 3;
        } else {
            char cs[32];
            bw_copy(cs, sizeof cs, feed.h.charset, -1);
            for (int i = 0; !cs[0] && i + 9 < MIN(n, 200) && io[i] != '>'; i++)
                if (!memcmp(io + i, "encoding=", 9))
                    bw_copy(cs, sizeof cs, io + i + 10, 5);
            if (cs[0] && !bw_starts(cs, strlen(cs), "utf-8"))
                set = BW_LATIN1;
        }
        if (set == BW_LATIN1 || (n > 1 && (!io[0] || !io[1] || (uint8_t)io[0] >= 0xfe))) {
            if ((conv = NewPtr(IO_MAX)) != 0)
                n = pr_to_utf8(io, raw_n, feed.h.charset, Gn(conv, IO_MAX), IO_MAX), text = Gn(conv, IO_MAX);
        }
        if (!pr_read(text, n, job_url, &about, take_ep, &t))
            ksnprintf(why, sizeof why, pr_kind(text, n) == 'h' ? "That is a web page, not a show. Look for the show by its name instead." : "That isn't a show's feed.");
        else if (!t.n)
            ksnprintf(why, sizeof why, "There is nothing to listen to in it.");
        if (conv)
            DisposePtr(conv);
        if (!why[0]) {
            newest_first(t.to, t.n);
            struct show *to[2] = { looked_at ? &vs : NULL, which >= 0 ? &shows[which] : NULL };
            for (int i = 0; i < 2; i++) {
                struct show *s = to[i];
                if (!s)
                    continue;
                if (about.title[0])
                    ksnprintf(s->title, sizeof s->title, "%s", about.title);
                if (about.author[0])
                    ksnprintf(s->author, sizeof s->author, "%s", about.author);
                if (about.text[0])
                    ksnprintf(s->text, sizeof s->text, "%s", about.text);
                ksnprintf(s->site, sizeof s->site, "%s", about.site);
                if (about.image[0] && strlen(about.image) < sizeof s->art)
                    ksnprintf(s->art, sizeof s->art, "%s", about.image);
            }
            if (looked_at)
                neps = t.n;
        } else if (looked_at && t.to == eps) {
            neps = 0;                   /* what it held was written over */
        }
    }
    io_free = true;
    if (which >= 0) {
        struct show *s = &shows[which];
        s->looked = now_utc();
        ksnprintf(s->why, sizeof s->why, "%s", why);
        if (!why[0] && !job_same) {
            int64_t newest = s->nrec ? s->rec[0].date : INT64_MAX;
            s->nrec = MIN(t.n, (int)ARRAY_SIZE(s->rec));
            memcpy(s->rec, t.to, (size_t)s->nrec * sizeof s->rec[0]);
            ksnprintf(s->tag, sizeof s->tag, "%s", feed.cut ? "" : job_tag);
            for (int i = 0; i < s->nrec && s->itself; i++)
                if (s->rec[i].date > newest && is_new(s, &s->rec[i])) {
                    static struct item it;
                    make_item(&it, s, &s->rec[i]);
                    want_download(&it);
                }
            struct ep *was = eps;
            int nwas = neps;
            eps = t.to, neps = t.n;
            save_list(s->url);
            eps = was, neps = nwas;
        }
        dirty_shows = true;
    }
    if (looked_at || (job == J_VIEW && view == V_SHOW)) {
        view_coming = false;
        ksnprintf(view_why, sizeof view_why, "%s", why);
    }
    count();
    app_dirty = true;
}
/* A long list (some have a thousand episodes in five megabytes) begins with
 * the newest: they are shown while the rest is on its way. */
static bool early;
static void feed_early(void)
{
    static struct pr_about about;
    struct taking t = { eps, 0, MAX_EPS };
    early = true;
    if (view != V_SHOW || !pod_same(vs.url, job_url) || neps || feed.h.charset[0] == 'i')
        return;
    if (!pr_read(io, raw_n, job_url, &about, take_ep, &t))
        return;
    newest_first(eps, t.n);
    neps = t.n;
    if (about.text[0])
        ksnprintf(vs.text, sizeof vs.text, "%s", about.text);
    if (about.image[0] && strlen(about.image) < sizeof vs.art)
        ksnprintf(vs.art, sizeof vs.art, "%s", about.image);
    app_dirty = true;
}
static void feed_step(void)
{
    if (job) {
        if (F_BUSY(&feed)) {
            for (int i = 0; i < 4 && F_BUSY(&feed); i++) {
                uint32_t had = feed.got;
                fetch_step(&feed);
                if (feed.got == had)
                    break;
            }
            if (!early && raw_n > 150000)
                feed_early();
            if (F_BUSY(&feed)) {
                if (view_coming)
                    app_dirty = true;
                return;
            }
        }
        feed_came();
        job = J_NONE;
        return;
    }
    if (dirty_shows || dirty_kept)      /* the buffer is free for a moment */
        save_all();
    int from = -1;
    if (view_wants && view == V_SHOW) {
        view_wants = false;
        job = J_VIEW;
        from = show_at(vs.url);
        ksnprintf(job_url, sizeof job_url, "%s", vs.url);
    } else {
        for (int i = 0; i < nshows && !job; i++)
            if (shows[i].wants) {
                shows[i].wants = false;
                job = J_FOLLOWED;
                from = job_show = i;
                ksnprintf(job_url, sizeof job_url, "%s", shows[i].url);
            }
    }
    if (!job)
        return;
    raw_n = 0;
    early = false;
    job_same = false;
    io_free = false;
    feed.headed = feed_headed;
    feed.take = feed_take;
    fetch_ready(&feed, job_url, NULL, "application/rss+xml, application/atom+xml, application/xml;q=0.9, */*;q=0.5");
    if (from >= 0 && shows[from].tag[0] && (job == J_FOLLOWED || neps)) {
        ksnprintf(job_extra, sizeof job_extra, "If-None-Match: %s\r\n", shows[from].tag);
        feed.extra = job_extra;
    }
    fetch_ask(&feed);
}
static void look_all(void)
{
    int64_t now = now_utc();
    for (int i = 0; i < nshows; i++)
        shows[i].wants = true, shows[i].looked = now;
}

/* ---- the directories ---- */
static struct fetch dir[2];
static char *dir_buf[2];
static Ptr dir_mem;
static int dir_n[2], dir_deep[2];
enum { DIR_MAX = 1 << 20 };
static bool dir_headed(struct fetch *f) { return f->h.status == 200; }
static bool dir_take(struct fetch *f, const char *d, int n)
{
    int i = f == &dir[1], k = MIN(n, DIR_MAX - dir_n[i]);
    memcpy(dir_buf[i] + dir_n[i], d, (size_t)k);
    dir_n[i] += k;
    return k == n;
}
static void hit(void *ctx, const struct pod_found *f)
{
    (void)ctx;
    for (int i = 0; i < nhits; i++)
        if (pod_same(hits[i].url, f->url) || (!strcmp(hits[i].title, f->title) && !strcmp(hits[i].author, f->author)))
            return;
    if (nhits == (int)ARRAY_SIZE(hits))
        return;
    /* those with the words in their name before the others; else as they come */
    int at = nhits;
    if (asked[0] && holds(f->title, asked))
        while (at && !holds(hits[at - 1].title, asked))
            at--;
    memmove(&hits[at + 1], &hits[at], (size_t)(nhits - at) * sizeof hits[0]);
    hits[at] = *f;
    nhits++;
}
static void dir_ask(int i, const char *url, int deep)
{
    if (!dir_mem && (dir_mem = NewPtr(DIR_MAX * 2)) != 0)
        dir_buf[0] = Gn(dir_mem, DIR_MAX * 2), dir_buf[1] = dir_buf[0] + DIR_MAX;
    if (!dir_mem)
        return;
    dir_n[i] = 0;
    dir_deep[i] = deep;
    dir[i].headed = dir_headed;
    dir[i].take = dir_take;
    fetch_ready(&dir[i], url, NULL, "application/json");
    fetch_ask(&dir[i]);
    looking |= 1 << i;
}
static void dir_step(void)
{
    for (int i = 0; i < 2; i++) {
        if (!(looking >> i & 1))
            continue;
        if (F_BUSY(&dir[i])) {
            fetch_step(&dir[i]);
            if (F_BUSY(&dir[i]))
                continue;
        }
        looking &= ~(1 << i);
        if (dir[i].state == F_DONE && dir[i].h.status == 200)
            pod_search(dir_buf[i], dir_n[i], dir_deep[i], hit, NULL);
        else if (!looking && !nhits)
            say(dir[i].why[0] ? dir[i].why : "The directory of shows didn't answer. Try again in a little while.");
        app_dirty = true;
    }
}
static bool online(void)
{
    NetInfo n;
    NetGetInfo(&n);
    if (!n.ready)
        say("This computer isn't on a network. Choose Settings, then Network or Wi-Fi, in the Indigo menu.");
    return n.ready;
}

/* ---- playing ---- */
static void go_view(int v)
{
    if (view != v || v == V_SHOW)
        scroll = 0, open_id = 0, filter[0] = 0;
    view = v;
    app_dirty = true;
}
static void note_place(bool now)        /* where the episode is, written down */
{
    if (!cur.e.url[0] || (pl.state != P_PLAYING && pl.state != P_PAUSED))
        return;
    uint32_t at = heard_ms();
    if (!now && ABS((int32_t)(at - cur_saved)) < 15000)
        return;
    cur_saved = at;
    struct place *p = place_of(cur.e.id, true);
    p->ms = at;
    p->len = pl.len ? pl.len : p->len;
    p->when = now_utc();
    p->done = 0;
    if (at > 5000)
        keep(&cur);
    dirty_places = true;
}
static void mark(uint64_t id, bool done)
{
    struct place *p = place_of(id, true);
    p->done = done;
    p->ms = 0;
    p->when = now_utc();
    dirty_places = true;
    count();
    app_dirty = true;
}
static void start_item(const struct item *it, bool wait)
{
    static struct item t;
    t = *it;
    note_place(true);
    const struct place *p = place_of(t.e.id, false);
    uint32_t ms = begun(p) ? p->ms : 0;
    if (ms > 3000)
        ms -= 3000;                     /* a few words again, to find the thread */
    cur = t;
    cur_saved = ms;
    const struct item *k = kept_of(t.e.id);
    if (k)
        cur.flags = k->flags, ksnprintf(cur.path, sizeof cur.path, "%s", k->path);
    if (!(cur.flags & K_HERE && play_start(cur.path, cur.e.url, ms, wait))) {
        if (!wait && !online())
            play_stop();
        else
            play_start(NULL, cur.e.url, ms, wait);
    }
    app_dirty = true;
}
static struct item *next_up(void)
{
    struct item *k = NULL;
    for (int i = 0; i < nkept; i++)
        if (kept[i].flags & K_NEXT && kept[i].e.id != cur.e.id && (!k || kept[i].order < k->order))
            k = &kept[i];
    return k;
}
static void play_next(void)
{
    struct item *k = next_up();
    if (k) {
        k->flags &= ~(uint32_t)K_NEXT;
        dirty_kept = true;
        start_item(k, false);
    }
}
static void toggle(void)
{
    if (!cur.e.url[0]) {
        play_next();
    } else if (pl.state == P_STOPPED || pl.state == P_FAILED) {
        start_item(&cur, false);
    } else {
        note_place(true);
        play_pause();
    }
    app_dirty = true;
}
static void skip(int ms)
{
    if (pl.state != P_PLAYING && pl.state != P_PAUSED)
        return;
    int64_t to = (int64_t)heard_ms() + ms;
    go_to((uint32_t)MAX(to, (int64_t)0));
    app_dirty = true;
}
static void over(void)                  /* it has been heard to the end */
{
    uint64_t id = cur.e.id;
    play_stop();
    mark(id, true);
    memset(&cur, 0, sizeof cur);
    dirty_kept = true;
    if (sleep_kind == -1) {
        sleep_kind = 0;
        return;
    }
    if (next_up())
        play_next();
    else
        drop_unused();
}

/* ---- downloads, one at a time ---- */
static struct fetch dl;
static uint64_t dl_id;
static int dl_store = -1, dl_n, dl_tries;
static char dl_buf[262144], dl_range[60];
static int32_t dl_at;                   /* sent to the disk */
static bool dl_ready;                   /* the file has its room */
static uint32_t dl_wait;
static void name_part(char *o, int cap, const char *s)  /* fit to be a file's name */
{
    int n = 0;
    for (; *s && n < cap - 1; s++)
        o[n++] = (uint8_t)*s >= 0x80 || *s < 32 ? '-' : *s == '/' || *s == ':' || *s == '\\' || *s == '*' || *s == '?' || *s == '"' || *s == '<' || *s == '>' || *s == '|' ? '-' : *s;
    while (n && (o[n - 1] == ' ' || o[n - 1] == '.' || o[n - 1] == '-'))
        n--;
    o[n] = 0;
    if (!n)
        ksnprintf(o, (size_t)cap, "Show");
}
static bool dl_headed(struct fetch *f)
{
    struct item *k = kept_of(dl_id);
    if (!k)
        return false;
    if (f->h.status == 206 && k->whole && dl_at && f->h.length == k->whole - dl_at)
        return true;
    if (f->h.status != 200 || bw_starts(f->h.ctype, strlen(f->h.ctype), "text/")) {
        ksnprintf(f->why, sizeof f->why, f->h.status == 416 ? "The episode has changed." : "\"%s\" isn't there any more.", k->e.title);
        dl_tries = 99;
        return false;
    }
    dl_at = 0;
    if (f->h.length <= 0) {
        dl_tries = 99;
        ksnprintf(f->why, sizeof f->why, "This show's server doesn't say how big its episodes are, so they can be played but not kept.");
        return false;
    }
    int64_t room = NFStoreRoom("/boot");
    FSSpec there;
    if (k->path[0] && !NFPathToSpec(k->path, &there))
        room += k->whole;               /* one that was cut short has its place already */
    if (room >= 0 && room < f->h.length + (8 << 20)) {
        dl_tries = 99;
        ksnprintf(f->why, sizeof f->why, "There isn't room on the disk for \"%s\".", k->e.title);
        return false;
    }
    if (!k->path[0]) {
        char a[60], b[90], end[12] = "";
        name_part(a, sizeof a, k->show);
        name_part(b, sizeof b, k->e.title);
        for (int i = 2; i < 100; i++) {
            FSSpec s;
            ksnprintf(k->path, sizeof k->path, DOWN "/%s/%s%s.mp3", a, b, end);
            if (NFPathToSpec(k->path, &s))
                break;
            ksnprintf(end, sizeof end, " %d", i);
        }
    }
    k->whole = (int32_t)f->h.length;
    if (dl_store >= 0)
        NFStoreClose(dl_store);
    dl_store = NFStoreNew();
    dl_ready = false;
    if (dl_store < 0 || NFStoreAddFile(dl_store, k->path, (uint32_t)k->whole, true) < 0 || NFStorePrepare(dl_store, true, 1) < 0) {
        dl_tries = 99;
        ksnprintf(f->why, sizeof f->why, "\"%s\" couldn't be made on the disk.", k->e.title);
        return false;
    }
    return true;
}
static bool dl_take(struct fetch *f, const char *d, int n)
{
    (void)f;
    if (dl_n + n > (int)sizeof dl_buf)
        return false;
    memcpy(dl_buf + dl_n, d, (size_t)n);
    dl_n += n;
    return true;
}
static void dl_drop(void)
{
    fetch_stop(&dl);
    if (dl_store >= 0)
        NFStoreClose(dl_store);
    dl_store = -1;
    dl_id = 0;
    dl_n = 0;
}
static void dl_failed(struct item *k, const char *why)
{
    k->flags &= ~(uint32_t)K_WANT;
    k->have = 0;
    dirty_kept = true;
    say(why);
    dl_drop();
    drop_unused();
}
static void dl_step(void)
{
    struct item *k = NULL;
    if (!dl_id) {
        if ((int32_t)(TickCount() - dl_wait) < 0)
            return;
        for (int i = 0; i < nkept; i++)
            if (kept[i].flags & K_WANT && !(kept[i].flags & K_HERE) && (!k || kept[i].order < k->order))
                k = &kept[i];
        if (!k)
            return;
        NetInfo net;
        NetGetInfo(&net);
        dl_wait = TickCount() + 120;
        if (!net.ready)
            return;
        dl_id = k->e.id;
        dl_tries = 0;
        dl_at = 0;
        dl_n = 0;
        goto ask;
    }
    if (!(k = kept_of(dl_id)) || !(k->flags & K_WANT)) {        /* it isn't wanted any more */
        dl_drop();
        return;
    }
    NFStoreResult r;
    while (dl_store >= 0 && NFStoreDone(dl_store, &r, NULL, 0)) {
        if (r.error) {
            dl_failed(k, "The disk couldn't hold it.");
            return;
        }
        dl_ready |= r.op == kStorePrepare;
        app_dirty |= view == V_DOWN || view == V_SHOW;
    }
    bool last = !F_BUSY(&dl);
    if (dl_ready && dl_n && (dl_n > 131072 || last)) {
        int e = NFStoreWrite(dl_store, dl_at, dl_buf, dl_n, NULL, 2);
        if (!e || e > 0)
            dl_at += dl_n, dl_n = 0, k->have = dl_at;
        else if (e != -11 /* E_AGAIN */) {
            dl_failed(k, "The disk couldn't hold it.");
            return;
        }
    }
    if (F_BUSY(&dl)) {
        for (int i = 0; i < 4 && F_BUSY(&dl); i++) {
            if (dl_n > (int)sizeof dl_buf - 100000) {
                dl.since = TickCount();
                return;
            }
            uint32_t had = dl.got;
            fetch_step(&dl);
            if (dl.got == had)
                break;
        }
        return;
    }
    if (dl_n)
        return;
    if (dl.state == F_DONE && k->whole && dl_at >= k->whole) {
        if (NFStoreWaiting(dl_store))
            return;
        k->flags = (k->flags | K_HERE) & ~(uint32_t)K_WANT;
        k->have = k->whole;
        if (k->e.id == cur.e.id)
            cur.flags |= K_HERE, ksnprintf(cur.path, sizeof cur.path, "%s", k->path);
        dirty_kept = true;
        app_dirty = true;
        dl_drop();
        dl_wait = TickCount();
        return;
    }
    if (dl_tries > 6) {
        char t[260];
        ksnprintf(t, sizeof t, "%s", dl.why[0] ? dl.why : "The download stopped.");
        dl_failed(k, t);
        return;
    }
    if (!dl_wait || (int32_t)(TickCount() - dl_wait) < 0)
        return;
ask:
    dl_wait = TickCount() + 60u * (uint32_t)(2 << MIN(dl_tries, 5));
    dl_tries++;
    dl.headed = dl_headed;
    dl.take = dl_take;
    fetch_ready(&dl, k->e.url, NULL, "audio/mpeg, audio/*;q=0.8, */*;q=0.5");
    if (dl_at) {
        ksnprintf(dl_range, sizeof dl_range, "Range: bytes=%d-\r\n", (int)dl_at);
        dl.extra = dl_range;
    }
    fetch_ask(&dl);
}
static void undownload(struct item *k)
{
    FSSpec s;
    if (k->path[0] && k->e.id == cur.e.id && pl.ref) {
        say("That one is playing. Pause it, or play another, first.");
        return;
    }
    if (dl_id == k->e.id)
        dl_drop();
    if (k->path[0] && !NFPathToSpec(k->path, &s))
        FSpDelete(&s);
    k->path[0] = 0;
    k->have = k->whole = 0;
    k->flags &= ~(uint32_t)(K_WANT | K_HERE);
    if (k->e.id == cur.e.id)
        cur.flags &= ~(uint32_t)K_HERE;
    dirty_kept = true;
    drop_unused();
    app_dirty = true;
}

/* ---- shows ---- */
static void view_url(const struct pod_found *f)
{
    int i = show_at(f->url);
    back_to = view == V_SHOW ? back_to : view;
    if (i >= 0) {
        vs = shows[i];
    } else {
        memset(&vs, 0, sizeof vs);
        ksnprintf(vs.url, sizeof vs.url, "%s", f->url);
        ksnprintf(vs.title, sizeof vs.title, "%s", f->title);
        ksnprintf(vs.author, sizeof vs.author, "%s", f->author);
        ksnprintf(vs.text, sizeof vs.text, "%s", f->text);
        ksnprintf(vs.art, sizeof vs.art, "%s", f->art);
    }
    view_show = i;
    go_view(V_SHOW);
    neps = 0;
    view_why[0] = 0;
    if (i >= 0 && !load_list(vs.url)) {
        neps = vs.nrec;
        memcpy(eps, vs.rec, (size_t)neps * sizeof *eps);
    }
    if (i < 0 || !neps || now_utc() - vs.looked > 600) {
        view_wants = view_coming = true;
        if (i >= 0)
            shows[i].wants = false;
        if (!online())
            view_wants = view_coming = false;
    }
}
static void view_followed(int i)
{
    static struct pod_found f;
    memset(&f, 0, sizeof f);
    ksnprintf(f.url, sizeof f.url, "%s", shows[i].url);
    view_url(&f);
}
static void follow(void)
{
    if (view != V_SHOW)
        return;
    int i = show_at(vs.url);
    char t[200];
    if (i >= 0) {
        char name[40];
        FSSpec s;
        list_name(vs.url, name, sizeof name);
        if (file_of(name, &s))
            FSpDelete(&s);
        ksnprintf(t, sizeof t, "You no longer follow %s.", shows[i].title);
        memmove(&shows[i], &shows[i + 1], (size_t)(--nshows - i) * sizeof shows[0]);
        if (job == J_FOLLOWED && job_show >= i)
            fetch_stop(&feed), job = J_NONE, io_free = true;
        view_show = -1;
    } else if (nshows == MAX_SHOWS) {
        ksnprintf(t, sizeof t, "Earshot follows %d shows at most. Stop following one first.", MAX_SHOWS);
    } else {
        i = nshows++;
        shows[i] = vs;
        shows[i].nrec = MIN(neps, (int)ARRAY_SIZE(shows[i].rec));
        memcpy(shows[i].rec, eps, (size_t)shows[i].nrec * sizeof *eps);
        shows[i].since = shows[i].nrec > 1 ? shows[i].rec[1].date : 0;  /* its newest is news; those before it aren't */
        shows[i].looked = now_utc();
        while (i && bw_lower(shows[i].title[0]) < bw_lower(shows[i - 1].title[0])) {
            static struct show s;
            s = shows[i], shows[i] = shows[i - 1], shows[i - 1] = s;
            i--;
        }
        if (job == J_FOLLOWED)
            fetch_stop(&feed), job = J_NONE, io_free = true, look_all();
        view_show = i;
        if (io_free && neps)
            save_list(vs.url);
        keep_art(vs.art);
        ksnprintf(t, sizeof t, "You follow %s now. New episodes will be on the Home page.", vs.title);
    }
    dirty_shows = true;
    count();
    say(t);
}
static void search(void)
{
    char q[400], u[600];
    int i = 0;
    while (find[i] == ' ')
        i++;
    if (!find[i])
        return;
    typing = false;
    if (bw_starts(find + i, strlen(find + i), "http") || bw_starts(find + i, strlen(find + i), "feed:") || bw_starts(find + i, strlen(find + i), "www.")) {
        static struct pod_found f;
        memset(&f, 0, sizeof f);
        const char *p = find + i;
        p += bw_starts(p, strlen(p), "feed://") ? 7 : bw_starts(p, strlen(p), "feed:") ? 5 : 0;
        ksnprintf(f.url, sizeof f.url, bw_starts(p, strlen(p), "http") ? "%s" : "https://%s", p);
        ksnprintf(f.title, sizeof f.title, "%s", pod_bare(f.url));
        view_url(&f);
        return;
    }
    go_view(V_FIND);
    scroll = 0;
    nhits = 0;
    tag_on = -1;
    ksnprintf(asked, sizeof asked, "%s", find + i);
    if (!online())
        return;
    pod_query(q, sizeof q, find + i);
    ksnprintf(u, sizeof u, GPODDER "%s", q);
    dir_ask(0, u, 1);
    ksnprintf(u, sizeof u, FYYD "%s", q);
    dir_ask(1, u, 2);
    status[0] = 0;
}
static void by_tag(int t)
{
    char u[200];
    go_view(V_FIND);
    scroll = 0;
    nhits = 0;
    tag_on = t;
    asked[0] = find[0] = 0;
    find_field.caret = 0;
    fetch_stop(&dir[1]);
    looking = 0;
    if (!online())
        return;
    ksnprintf(u, sizeof u, GPOTAG, tags[t][1]);
    dir_ask(0, u, 1);
}
#include "face.h"
