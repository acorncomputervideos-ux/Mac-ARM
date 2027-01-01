/* Find Anything: see anything.h. Original code. */
#include "anything.h"
#include "heap.h"
#include "kprintf.h"
#include "macroman.h"
#include "sched.h"
#include "vfs.h"
#include "toolbox/agenda.h"

enum { MOST = 60000, CHUNK = 65536, TEXTS = 600, TEXT_MAX = 32768, KNOWN = 48 };
struct entry { const char *name, *more, *path; const char *volatile text; int32_t ref; uint8_t kind; };
struct chunk { struct chunk *next; uint32_t used; char b[CHUNK]; };
struct index { struct entry *e; int n, cap; struct chunk *pool; };

static struct index *now, *volatile done;   /* the one in use, and a newer one */
static struct entry known[KNOWN];
static int nknown;
static volatile bool busy, more_texts;

static int low(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static bool letter(int c) { c = low(c); return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c >= 0x80; }

/* ---- what there is ---- */
static char *put(struct index *x, const char *s, size_t n)
{
    if (n + 1 > CHUNK)
        n = CHUNK - 1;
    if (!x->pool || x->pool->used + n + 1 > CHUNK) {
        struct chunk *c = kmalloc(sizeof *c);
        if (!c)
            return NULL;
        c->next = x->pool, c->used = 0;
        x->pool = c;
    }
    char *p = x->pool->b + x->pool->used;
    memcpy(p, s, n);
    p[n] = 0;
    x->pool->used += (uint32_t)n + 1;
    return p;
}

static struct entry *add(struct index *x, enum any_kind kind, const char *name, const char *more, const char *path, int32_t ref)
{
    if (x->n == x->cap) {
        int cap = x->cap ? x->cap * 2 : 1024;
        struct entry *e = cap <= MOST ? kmalloc((size_t)cap * sizeof *e) : NULL;
        if (!e)
            return NULL;
        if (x->n)
            memcpy(e, x->e, (size_t)x->n * sizeof *e);
        kfree(x->e);
        x->e = e, x->cap = cap;
    }
    struct entry e = { put(x, name, strlen(name)), put(x, more, strlen(more)), put(x, path, strlen(path)), NULL, ref, (uint8_t)kind };
    if (!e.name || !e.more || !e.path)
        return NULL;
    x->e[x->n] = e;
    return &x->e[x->n++];
}

/* A thing whose words are a program's, in Mac Roman */
static void add_mac(struct index *x, enum any_kind kind, const char *name, const char *more, const char *path, int32_t ref)
{
    char a[520], b[520];
    macroman_to_utf8((const uint8_t *)name, (int)MIN(strlen(name), 160), a, sizeof a);
    macroman_to_utf8((const uint8_t *)more, (int)MIN(strlen(more), 160), b, sizeof b);
    add(x, kind, a, b, path, ref);
}

static void drop(struct index *x)
{
    while (x->pool) {
        struct chunk *c = x->pool;
        x->pool = c->next;
        kfree(c);
    }
    kfree(x->e);
    kfree(x);
}

void any_known(enum any_kind kind, const char *name, const char *words, int32_t ref)
{
    if (nknown < KNOWN)
        known[nknown++] = (struct entry){ name, "", "", words, ref, (uint8_t)kind };
}

/* Is `s` `t`, whatever the capitals? */
static bool same(const char *s, const char *t)
{
    while (*s && low((uint8_t)*s) == low((uint8_t)*t))
        s++, t++;
    return !*s && !*t;
}
static const char *ending(const char *name)
{
    const char *e = "";
    for (const char *s = name; *s; s++)
        if (*s == '.')
            e = s + 1;
    return e;
}

/* "/NINEBOOT/Documents/Old/x" is in "NINEBOOT > Documents > Old" */
static void where(const char *path, char *out, size_t cap)
{
    size_t k = 0;
    const char *last = path;
    for (const char *s = path; *s; s++)
        if (*s == '/')
            last = s;
    for (const char *s = path + 1; s < last && k + 4 < cap; s++)
        if (*s == '/')
            memcpy(out + k, " > ", 3), k += 3;
        else
            out[k++] = *s;
    out[k] = 0;
}

struct listing { struct index *x; char dir[512], path[780], in[200]; bool system; };
static int listed(void *ctx, const struct vfs_dirent *d)
{
    struct listing *l = ctx;
    if (d->name[0] == '.' || d->hidden || d->type == 0x4e66416c /* 'NfAl', an alias */)
        return 0;
    size_t n = strlen(l->dir) + strlen(d->name) + 2;
    if (n > sizeof l->path || n > 500)
        return 0;
    bool app = d->type == 0x4150504c;           /* 'APPL' */
    if (l->system && !app)
        return 0;
    ksnprintf(l->path, sizeof l->path, "%s/%s", l->dir, d->name);
    const char *e = ending(d->name);
    bool song = !d->dir && !app && (same(e, "mp3") || same(e, "wav"));
    if (song)
        for (int i = 0; i < l->x->n && l->x->e[i].kind == ANY_SONG; i++)       /* the Jukebox has told of it */
            if (!strcmp(l->x->e[i].path, l->path))
                return 0;
    if (!l->in[0])
        where(l->path, l->in, sizeof l->in);
    return add(l->x, d->dir ? ANY_FOLDER : app ? ANY_APP : song ? ANY_SONG : ANY_FILE, d->name, l->in, l->path, 0) ? 0 : 1;
}
static void list(struct listing *l, const char *dir, bool system)
{
    ksnprintf(l->dir, sizeof l->dir, "%s", dir);
    l->in[0] = 0;
    l->system = system;
    vfs_list(l->dir, listed, l);
}

static char *field(char **p, char end)
{
    char *s = *p;
    while (**p && **p != end && **p != '\n' && **p != '\r')
        ++*p;
    if (**p)
        *(*p)++ = 0;
    return s;
}
static char *whole(const char *path, uint32_t *n, uint32_t max)
{
    void *b;
    if (vfs_read_file(path, &b, n, max))
        return NULL;
    char *s = kmalloc(*n + 1);
    if (s)
        memcpy(s, b, *n), s[*n] = 0;
    kfree(b);
    return s;
}

/* The Jukebox's library: its lines "S path title artist album ...", by tabs */
static void songs(struct index *x)
{
    uint32_t n;
    char *b = whole("/boot/ninefold/Preferences/Jukebox Library", &n, 8u << 20), *p = b;
    struct vfs_volume *v = vfs_volume(0);
    while (p && *p) {
        char *q = p, *end = p;
        while (*end && *end != '\n')
            end++;
        if (*end)
            *end++ = 0;
        p = end;
        if (q[0] != 'S' || q[1] != '\t')
            continue;
        q += 2;
        char *path = field(&q, '\t'), *title = field(&q, '\t'), *artist = field(&q, '\t'), *album = field(&q, '\t');
        char full[520], more[200];
        ksnprintf(full, sizeof full, "%s", path);
        if (strlen(path) > 6 && !memcmp(path, "/boot/", 6) && v)
            ksnprintf(full, sizeof full, "/%s%s", v->name, path + 5);
        ksnprintf(more, sizeof more, "%s%s%s", artist, artist[0] && album[0] ? ", " : "", album);
        add_mac(x, ANY_SONG, title, more, full, 0);
    }
    kfree(b);
}

/* Letterbox's list of the letters in the inbox: number, from, subject, by tabs */
static void letters(struct index *x)
{
    uint32_t n;
    char *b = whole("/boot/ninefold/Preferences/Letterbox List", &n, 1u << 20), *p = b;
    while (p && *p) {
        char *q = p, *end = p;
        while (*end && *end != '\n')
            end++;
        if (*end)
            *end++ = 0;
        p = end;
        char *uid = field(&q, '\t'), *from = field(&q, '\t'), *subject = field(&q, '\t');
        int32_t u = 0;
        while (*uid >= '0' && *uid <= '9')
            u = (int32_t)((uint32_t)u * 10 + (uint32_t)(*uid++ - '0'));
        if (u)
            add_mac(x, ANY_LETTER, subject[0] ? subject : "(no subject)", from, "", u);
    }
    kfree(b);
}

static void dates(struct index *x)
{
    static const char *const month[12] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
    uint32_t n;
    char *b = whole("/boot/ninefold/Preferences/Calendar", &n, 1u << 20);
    struct agenda_event *ev = kmalloc(600 * sizeof *ev);
    int k = b && ev ? ag_read(b, n, ev, 600) : 0;
    for (int i = 0; i < k; i++) {
        int y, m, d;
        char more[60], t[16] = "";
        ag_date(ev[i].day, &y, &m, &d);
        if (ev[i].minute >= 0)
            ksnprintf(t, sizeof t, ", %d:%02d", ev[i].minute / 60, ev[i].minute % 60);
        ksnprintf(more, sizeof more, "%d %s %d%s", d, month[m - 1], y, t);
        add_mac(x, ANY_DATE, ev[i].text, more, "", ev[i].day);
    }
    kfree(ev);
    kfree(b);
}

/* A text, for the words in it: small letters, one space between words */
static char *words_of(const char *b, uint32_t n, bool rtf)
{
    char *t = kmalloc(n + 1);
    uint32_t k = 0;
    for (uint32_t i = 0; t && i < n; i++) {
        int c = (uint8_t)b[i];
        if (rtf && c == '\\') {
            while (i + 1 < n && letter((uint8_t)b[i + 1]))
                i++;
            c = ' ';
        } else if (rtf && (c == '{' || c == '}')) {
            c = ' ';
        }
        if (c <= ' ') {
            if (k && t[k - 1] != ' ')
                t[k++] = ' ';
        } else {
            t[k++] = (char)low(c);
        }
    }
    if (t)
        t[k] = 0;
    return t;
}
static void texts(struct index *x)
{
    int got = 0;
    for (int i = 0; i < x->n && got < TEXTS; i++) {
        struct entry *e = &x->e[i];
        const char *end = ending(e->name);
        bool rtf = same(end, "rtf");
        struct vfs_dirent d;
        if (e->kind != ANY_FILE || !(rtf || !*end || same(end, "txt") || same(end, "md") || same(end, "text")) || vfs_stat(e->path, &d) ||
            (!*end && d.type != 0x54455854 /* 'TEXT' */) || d.size > TEXT_MAX || !d.size)
            continue;
        uint32_t n;
        char *b = whole(e->path, &n, TEXT_MAX), *t = b ? words_of(b, n, rtf) : NULL;
        kfree(b);
        char *kept = t ? put(x, t, strlen(t)) : NULL;
        kfree(t);
        __atomic_store_n(&e->text, kept, __ATOMIC_RELEASE);
        got++;
        thread_sleep_ms(1);                     /* (others want the card too) */
    }
}

static void gather(void *arg)
{
    (void)arg;
    struct index *x = kzalloc(sizeof *x);
    struct listing *l = kzalloc(sizeof *l);
    if (x && l) {
        l->x = x;
        songs(x);
        letters(x);
        dates(x);
        for (int i = 0; i < vfs_volume_count(); i++) {
            char root[VFS_MAX_NAME + 40];
            int from = x->n;
            ksnprintf(root, sizeof root, "/%s", vfs_volume(i)->name);
            list(l, root, false);
            if (!i) {                           /* the system's own folder: only the desk accessories */
                ksnprintf(root, sizeof root, "/%s/ninefold/Indigo Menu Items", vfs_volume(i)->name);
                list(l, root, true);
            }
            for (; from < x->n; from++)         /* every folder found, until no more are */
                if (x->e[from].kind == ANY_FOLDER && !(!i && same(x->e[from].name, "ninefold"))) {
                    list(l, x->e[from].path, false);
                    thread_sleep_ms(1);
                }
        }
        __atomic_store_n(&done, x, __ATOMIC_RELEASE);
        texts(x);                               /* (the list is in use by now: only `text` changes) */
        more_texts = true;
    } else {
        kfree(x);
    }
    kfree(l);
    busy = false;
}

void any_gather(void)
{
    if (busy || done || !vfs_volume_count())
        return;
    busy = true;
#ifdef HOST_TEST
    gather(NULL);
#else
    if (!thread_create("anything", gather, NULL, -1))
        busy = false;
#endif
}

/* (The thread may still be at the texts of the one taken here: it only ever
 * adds to it, and no other is begun until it is through.) */
bool any_fresh(void)
{
    struct index *x = __atomic_load_n(&done, __ATOMIC_ACQUIRE);
    if (x) {
        if (now)
            drop(now);
        now = x;
        done = NULL;
        return true;
    }
    bool t = more_texts;
    more_texts = false;
    return t;
}
int any_count(void) { return (now ? now->n : 0) + nknown; }

/* ---- matching ---- */
/* How well one word (n letters) is in s: 100 at its start, 80 at a word's, 50 within, 0 not */
static int in(const char *s, const char *w, int n)
{
    int best = 0;
    for (int i = 0; s[i]; i++) {
        int k = 0;
        while (k < n && low((uint8_t)s[i + k]) == low((uint8_t)w[k]))
            k++;
        if (k < n)
            continue;
        bool ends = !letter((uint8_t)s[i + n]);
        int v = (!i ? 100 : !letter((uint8_t)s[i - 1]) ? 80 : n > 1 ? 50 : 0) + (ends ? 6 : 0);
        best = MAX(best, v);
        if (!i)
            break;
    }
    return best;
}
/* "dkt" for Death Keeps Time */
static bool initials(const char *s, const char *w, int n)
{
    int k = 0;
    for (int i = 0; s[i] && k < n; i++)
        if (letter((uint8_t)s[i]) && (!i || !letter((uint8_t)s[i - 1]))) {
            if (low((uint8_t)s[i]) != low((uint8_t)w[k]))
                return false;
            k++;
        }
    return k == n;
}

static int score(const struct entry *e, const char *text, bool *within)
{
    static const int8_t liking[ANY_KINDS] = { [ANY_APP] = 30, [ANY_SETTING] = 24, [ANY_ACTION] = 20, [ANY_FOLDER] = 12, [ANY_FILE] = 8, [ANY_SONG] = 10, [ANY_LETTER] = 6, [ANY_DATE] = 9 };
    int sum = 0, words = 0;
    *within = false;
    bool name = false;
    for (const char *p = text; *p;) {
        while (*p == ' ')
            p++;
        int n = 0;
        while (p[n] && p[n] != ' ')
            n++;
        if (!n)
            break;
        int v = in(e->name, p, n);
        name |= v > 0;
        if (!v && n > 1 && n < 6 && e->kind == ANY_APP && initials(e->name, p, n))
            v = 70, name = true;
        if (!v && n > 1)
            v = in(e->more, p, n) * 4 / 10;
        if (!v && n > 2 && e->text) {
            v = in(e->text, p, n);
            v = e->kind == ANY_SETTING || e->kind == ANY_ACTION ? (v >= 80 ? 60 : 0) : v / 5;
            *within |= v > 0 && e->kind == ANY_FILE;
        }
        if (!v)
            return 0;
        sum += v, words++;
        p += n;
    }
    if (!words)
        return 0;
    *within &= !name;
    int len = 0, full = 0;
    while (e->name[len])
        len++;
    while (text[full])
        full++;
    if (len >= full && in(e->name, text, full) >= 100 && (!e->name[full] || e->name[full] == '.'))
        sum += 40 * words;                      /* that, and nothing more */
    return MAX(1, sum / words + liking[e->kind] - MIN(len, 64) / 8);
}

static int before(const struct any_hit *a, const struct any_hit *b)
{
    if (a->score != b->score)
        return b->score - a->score;
    const char *x = a->name, *y = b->name;
    while (*x && low((uint8_t)*x) == low((uint8_t)*y))
        x++, y++;
    return low((uint8_t)*x) - low((uint8_t)*y);
}

int any_find(const char *text, struct any_hit *out, int max)
{
    int n = 0;
    for (int k = 0; k < nknown + (now ? now->n : 0); k++) {
        const struct entry *e = k < nknown ? &known[k] : &now->e[k - nknown];
        struct any_hit h = { (enum any_kind)e->kind, e->name, e->more, e->path, e->ref, false, 0 };
        h.score = score(e, text, &h.within);
        if (!h.score || (n == max && before(&h, &out[n - 1]) >= 0))
            continue;
        int j = n < max ? n++ : n - 1;
        for (; j && before(&h, &out[j - 1]) < 0; j--)
            out[j] = out[j - 1];
        out[j] = h;
    }
    return n;
}

/* ---- sums: + - * / and brackets, per cent, in millionths ---- */
#define ONE 1000000ll
struct sum { const char *p; bool bad, did; };
static int64_t plus(struct sum *s);
static void gap(struct sum *s) { while (*s->p == ' ') s->p++; }
static int64_t times(struct sum *s, int64_t a, int64_t b)
{
    int64_t x, y;
    if (__builtin_mul_overflow(a / ONE, b, &x) || __builtin_mul_overflow(a % ONE, b % ONE, &y))
        return s->bad = true, 0;
    int64_t z = a % ONE * (b / ONE), r;
    y = (y + (y < 0 ? -ONE / 2 : ONE / 2)) / ONE;
    if (__builtin_add_overflow(x, y, &r) || __builtin_add_overflow(r, z, &r))
        s->bad = true;
    return s->bad ? 0 : r;
}
static int64_t over(struct sum *s, int64_t a, int64_t b)
{
    if (!b || b > INT64_MAX / ONE || b < -(INT64_MAX / ONE))
        return s->bad = true, 0;
    int64_t q, r = a % b * ONE;
    if (__builtin_mul_overflow(a / b, ONE, &q))
        return s->bad = true, 0;
    int64_t half = (b < 0 ? -b : b) / 2;
    return q + (r + (r < 0 ? -half : half)) / b;
}
static int64_t one(struct sum *s)
{
    gap(s);
    int64_t v = 0;
    if (*s->p == '-') {
        s->p++;
        return -one(s);
    }
    if (*s->p == '(') {
        static int deep;
        s->p++;
        if (deep > 20)
            return s->bad = true, 0;
        deep++;
        v = plus(s);
        deep--;
        gap(s);
        if (*s->p == ')')
            s->p++;
        else
            s->bad = true;
    } else {
        int digits = 0;
        for (; (*s->p >= '0' && *s->p <= '9') || (*s->p == ',' && digits); s->p++)
            if (*s->p != ',' && ++digits <= 12)
                v = v * 10 + *s->p - '0';
        if (digits > 12)
            return s->bad = true, 0;
        v *= ONE;
        if (*s->p == '.') {
            int64_t place = ONE;
            for (s->p++; *s->p >= '0' && *s->p <= '9'; s->p++)
                place /= 10, v += (*s->p - '0') * place, digits++;
        }
        if (!digits)
            s->bad = true;
    }
    gap(s);
    if (*s->p == '%')
        s->p++, v = over(s, v, 100 * ONE), s->did = true;
    return v;
}
static int64_t product(struct sum *s)
{
    int64_t v = one(s);
    while (!s->bad) {
        gap(s);
        char c = *s->p;
        if (c == '*' || c == 'x' || c == 'X' || (uint8_t)c == 0xd7)
            s->p++, v = times(s, v, one(s));
        else if (c == 'o' && s->p[1] == 'f')
            s->p += 2, v = times(s, v, one(s));
        else if (c == '/' || (uint8_t)c == 0xd6)                /* 0xd6: the Mac's division sign */
            s->p++, v = over(s, v, one(s));
        else
            break;
        s->did = true;
    }
    return v;
}
static int64_t plus(struct sum *s)
{
    int64_t v = product(s), b;
    while (!s->bad) {
        gap(s);
        char c = *s->p;
        if (c != '+' && c != '-')
            break;
        s->p++;
        b = product(s);
        if (c == '+' ? __builtin_add_overflow(v, b, &v) : __builtin_sub_overflow(v, b, &v))
            s->bad = true;
        s->did = true;
    }
    return v;
}
bool any_sum(const char *text, char *out, size_t cap)
{
    struct sum s = { text, false, false };
    int64_t v = plus(&s);
    gap(&s);
    if (*s.p == '=')
        s.p++, gap(&s);
    if (s.bad || !s.did || *s.p)
        return false;
    uint64_t u = v < 0 ? 0 - (uint64_t)v : (uint64_t)v, whole = u / ONE, part = u % ONE;
    char d[32], f[8];
    int n = 0, k = 0;
    do {                                        /* from the right, a comma every three */
        if (n % 4 == 3)
            d[n++] = ',';
        d[n++] = (char)('0' + whole % 10);
    } while (whole /= 10);
    if (v < 0)
        d[n++] = '-';
    char t[48];
    while (n)
        t[k++] = d[--n];
    t[k] = 0;
    f[0] = 0;
    if (part) {
        ksnprintf(f, sizeof f, "%06u", (unsigned)part);
        for (n = 6; n && f[n - 1] == '0';)
            f[--n] = 0;
    }
    ksnprintf(out, cap, "%s%s%s", t, f[0] ? "." : "", f);
    return true;
}
