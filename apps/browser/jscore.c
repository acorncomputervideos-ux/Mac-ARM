/* Navigator's JavaScript: memory, strings, objects. See js.h. */

/* The C stack is nearly used up. */
#define deep(J) ((J)->c_base && (size_t)((uint8_t *)(J)->c_base - (uint8_t *)__builtin_frame_address(0)) > (J)->c_max)

/* ---- memory: pages of 4 KB in the one region ---- */
#define PAGE 4096u
enum { PG_FREE, PG_SMALL, PG_BIG, PG_MORE };
struct page {
    uint8_t use, cells;                 /* cells: what the collector looks after */
    uint16_t size;                      /* PG_SMALL: of each, in 16 bytes */
    uint32_t n;                         /* PG_SMALL: used; PG_BIG: pages */
    uint32_t free;                      /* PG_SMALL: the first free one's offset + 1 */
    uint32_t next;                      /* PG_SMALL: the next page with room, + 1 */
};

/* Every cell begins with this. */
enum { C_FREE, C_STR, C_ROPE, C_SYM, C_OBJ, C_CELL, C_ACCESS, C_CODE, C_FRAME, C_MAP };
struct hdr { uint8_t kind, mark, flags, sub; };

struct str {                            /* C_STR */
    struct hdr h;
    int32_t len;
    uint32_t hash;
    uint32_t atom;                      /* 1: the one of its kind, a property's name; + 1 + index if it is one */
    uint16_t s[];
};
struct rope {                           /* C_ROPE: two strings yet to be joined */
    struct hdr h;
    int32_t len;
    struct str *flat;                   /* joined: here */
    void *l, *r;
};
struct sym { struct hdr h; uint32_t id; jsv words; };
struct cell { struct hdr h; jsv v; };           /* a variable an inner function uses */
struct access { struct hdr h; jsv get, set; };

enum { P_WRITE = 1, P_ENUM = 2, P_CONF = 4, P_ACCESS = 8, P_ALL = 7 };
struct prop { jsv key, v; uint32_t flags, pad; };

/* hdr.sub: what an object is */
enum cls { O_PLAIN, O_ARRAY, O_FUNC, O_NATIVE, O_BOUND, O_ERROR, O_BOOL, O_NUM, O_STRING, O_SYMBOL, O_DATE, O_REGEX,
           O_MAP, O_SET, O_WEAKMAP, O_WEAKSET, O_PROMISE, O_GEN, O_ITER, O_ARGS, O_PROXY, O_BYTES, O_HOST };
enum { F_FIXED = 1, F_NOCALL = 2, F_CTOR = 4, F_FROZEN = 8 };      /* hdr.flags */

struct code;
struct obj {
    struct hdr h;
    int32_t kind;                       /* O_HOST: the browser's */
    uint32_t nprops, room;
    struct prop *props;
    uint32_t *index;                    /* more than 8 of them: where each is, + 1 */
    uint32_t nindex, holes;
    struct obj *proto;
    union {
        struct { jsv *at; uint32_t len, room; } a;                      /* arrays, arguments */
        struct { struct code *code; struct cell **cells; struct obj *home; jsv self; struct obj *fields; } f;   /* self: an arrow's this */
        struct { js_native f; jsv data, data2; } n;
        struct { jsv fn, self; struct obj *args; } b;
        struct { jsv v; double d; } p;                                  /* boxes, dates */
        struct { struct re *re; struct str *src; struct str *flags; } r;
        struct { struct map *m; } m;
        struct { jsv v; struct obj *then; uint8_t state, seen, told; } q;     /* promises */
        struct { struct frame_cell *fr; uint8_t state, async; jsv done; } g;
        struct { jsv of, next, last; uint32_t at; uint8_t how, over; } i;
        struct { jsv target, handler; } x;
        struct { uint8_t *at; uint32_t len; uint8_t type; struct obj *buf; uint32_t off; } y;
        void *data;
    } u;
};

#define OBJ(v)   ((struct obj *)(uintptr_t)((v) & 0xffffffffffffull))
#define PTR(v)   ((void *)(uintptr_t)((v) & 0xffffffffffffull))
#define STR_V(p) ((uint64_t)JS_T_STR << 48 | (uint64_t)(uintptr_t)(p))
#define OBJ_V(p) ((uint64_t)JS_T_OBJ << 48 | (uint64_t)(uintptr_t)(p))
#define SYM_V(p) ((uint64_t)JS_T_SYM << 48 | (uint64_t)(uintptr_t)(p))
#define IS_OBJ(v) (JS_TAG(v) == JS_T_OBJ)
#define IS_STR(v) (JS_TAG(v) == JS_T_STR)
#define IS_SYM(v) (JS_TAG(v) == JS_T_SYM)
#define IS_NUM(v) (JS_TAG(v) < JS_T_ODD)
#define IS_NIL(v) ((v) == JS_UNDEF || (v) == JS_NULL)
#define SUB(v)    (OBJ(v)->h.sub)

/* strings the engine itself asks for by name */
#define NAMES(X) X(length) X(prototype) X(constructor) X(name) X(message) X(stack) X(toString) X(valueOf) X(next) X(done) X(value) \
    X(get) X(set) X(enumerable) X(writable) X(configurable) X(then) X(index) X(input) X(groups) X(lastIndex) X(callee) X(toJSON) X(raw) \
    X(undefined) X(null) X(true) X(false) X(number) X(string) X(boolean) X(object) X(function) X(symbol) X(join) X(source) X(flags) \
    X(return) X(throw) X(cause) X(errors) X(arguments) X(default) X(async) X(of) X(static) X(as) X(from) X(eval) X(target) X(__proto__) \
    X(size) X(add) X(has) X(resolve) X(status) X(reason) X(exec) X(apply) X(deleteProperty) X(ownKeys) X(getOwnPropertyDescriptor) X(construct) X(global) X(description)
enum {
#define X(n) A_##n,
    NAMES(X)
#undef X
    A_empty, A_MANY
};
enum { S_iterator, S_asyncIterator, S_hasInstance, S_toPrimitive, S_toStringTag, S_species, S_MANY };
enum { PR_object, PR_function, PR_array, PR_string, PR_number, PR_boolean, PR_symbol, PR_error, PR_iterator, PR_arrayiter, PR_generator, PR_asyncgen,
       PR_promise, PR_regexp, PR_date, PR_map, PR_set, PR_weakmap, PR_weakset, PR_buffer, PR_typed, PR_err0, PR_errlast = PR_err0 + 7, PR_bytes0, PR_byteslast = PR_bytes0 + 9,
       PR_fn1, PR_fnlast = PR_fn1 + 2 /* async functions', generators', both */, PR_MANY };

#define STACK_MAX 48000                 /* values */
#define KEEP_MAX 4096
#define MARKS 8192
#define KINDS 40
struct job { jsv fn, a, b, c; };
struct js {
    uint8_t *base;                      /* the pages */
    struct page *pages;
    uint32_t npages, hint, top;         /* top: pages ever used */
    uint32_t avail[130];                /* small sizes: a page with room, + 1; [cells * 65 + size / 16] */
    size_t used, since, next_gc, toobig;
    bool stuck, full, sweeping;

    struct str **atoms;                 /* a hash table, half empty at most */
    uint32_t atom_cap, natoms;
    jsv name[A_MANY];
    struct sym *well[S_MANY];
    uint32_t nsyms;
    struct obj *proto[PR_MANY];
    struct obj *global;
    struct cell_table { struct str **key; struct cell **cell; uint8_t *konst; uint32_t n, cap; } tops;     /* let, const and class of scripts */

    jsv *stack, *sp, *stack_end;
    struct frame *frame;
    struct str *re_last;                /* RegExp.$1 and friends: the last match */
    int32_t re_cap[20];
    jsv thrown;
    int depth;                          /* of calls into run() */
    void *c_base;                       /* the C stack, where the outermost call began */

    jsv *keep;
    uint32_t keep_free;
    struct job *jobs;
    uint32_t njobs, jobs_room, job_at;

    uint64_t (*clock)(void);
    int ms;
    uint64_t until;
    uint32_t ticks;
    void (*say)(void *, const char *, int);
    void *say_ctx;
    void *host;
    double (*date)(void);
    int east;
    uint64_t seed;
    bool (*mget[KINDS])(js *, jsv, jsv, jsv *);
    bool (*mset[KINDS])(js *, jsv, jsv, jsv);
    void (*mgone[KINDS])(js *, void *);
    void (*mtrace[KINDS])(js *, void *);        /* mark what the browser's object leads to */
    void (*mroots)(js *);               /* and what it holds in any case */

    struct frame *frames;
    uint32_t nframes;
    jsv newt;                           /* a native's new.target, and the native itself */
    struct obj *callee;
    jsv left;                           /* what a generator's return() was given */
    int why;                            /* run() left by await or yield */
    bool halt;                          /* out of time: nothing catches it */
    size_t c_max;
    struct obj *joining[32];
    uint32_t njoin;
    double rnd;
    void **marks;
    int nmarks;
    bool overflow;
};

static void zero(void *p, size_t n) { memset(p, 0, n); }

static uint32_t take_pages(js *J, uint32_t n)           /* the first one's number + 1 */
{
    uint32_t run = 0;
    for (uint32_t i = J->hint, seen = 0; seen < J->npages + n; seen++, i++) {
        if (i >= J->npages)
            i = 0, run = 0;
        run = J->pages[i].use == PG_FREE ? run + 1 : 0;
        if (run == n) {
            uint32_t a = i + 1 - n;
            J->hint = i + 1 < J->npages ? i + 1 : 0;
            J->top = J->top > i + 1 ? J->top : i + 1;
            J->used += (size_t)n * PAGE;
            return a + 1;
        }
    }
    return 0;
}

static int size_bin(size_t n)
{
    size_t s = (n + 15) / 16;
    if (s <= 16)
        return (int)s;
    if (s <= 32)
        return (int)((s + 3) & ~3u);
    return s <= 42 ? 42 : 64;
}

static void collect(js *J);
static void *mem_try(js *J, size_t n, bool cells)
{
    void *r = NULL;
    J->since += n;
    if (n <= 1024) {
        int s = size_bin(n ? n : 1);
        uint32_t *av = &J->avail[cells * 65 + s];
        if (!*av) {
            uint32_t p = take_pages(J, 1);
            if (!p)
                goto full;
            struct page *pg = &J->pages[p - 1];
            uint8_t *b = J->base + (size_t)(p - 1) * PAGE;
            int each = s * 16, m = (int)PAGE / each;
            *pg = (struct page){ .use = PG_SMALL, .cells = cells, .size = (uint16_t)s, .free = 1 };
            for (int i = 0; i < m; i++) {
                uint32_t *f = (uint32_t *)(b + i * each);
                f[0] = 0, f[1] = i + 1 < m ? (uint32_t)((i + 1) * each + 1) : 0;
            }
            *av = p;
        }
        struct page *pg = &J->pages[*av - 1];
        uint8_t *b = J->base + (size_t)(*av - 1) * PAGE;
        uint32_t *f = (uint32_t *)(b + pg->free - 1);
        pg->free = f[1], pg->n++;
        if (!pg->free)
            *av = pg->next, pg->next = 0;
        r = f;
        zero(r, (size_t)s * 16);
        return r;
    }
    {
        uint32_t m = (uint32_t)((n + PAGE - 1) / PAGE), p = n < (1u << 30) ? take_pages(J, m) : 0;
        if (!p)
            goto full;
        for (uint32_t i = 1; i < m; i++)
            J->pages[p - 1 + i] = (struct page){ .use = PG_MORE };
        J->pages[p - 1] = (struct page){ .use = PG_BIG, .cells = cells, .n = m };
        r = J->base + (size_t)(p - 1) * PAGE;
        zero(r, n);
        return r;
    }
full:
    return NULL;
}
static void *mem(js *J, size_t n, bool cells)
{
#ifdef JS_STRESS
    static unsigned turn;
    if (J->c_base && !J->sweeping && !(++turn % JS_STRESS))
        collect(J);
#endif
    void *p = mem_try(J, n, cells);
    if (!p && J->c_base && !J->sweeping && J->since > 65536 && (!J->toobig || n < J->toobig || J->since > n + (1u << 20))) {  /* (what C holds is found on its stack) */
        collect(J);
        p = mem_try(J, n, cells);
    }
    if (!p)                             /* (and it isn't swept again for the same thing at once) */
        J->full = J->stuck = true, J->since = 0, J->toobig = n;
    return p;
}

static void mem_free(js *J, void *q)
{
    if (!q)
        return;
    size_t off = (size_t)((uint8_t *)q - J->base);
    uint32_t p = (uint32_t)(off / PAGE);
    struct page *pg = &J->pages[p];
    if (pg->use == PG_BIG) {
        uint32_t n = pg->n;
        for (uint32_t i = 0; i < n; i++)
            J->pages[p + i].use = PG_FREE;
        J->used -= (size_t)n * PAGE;
        if (p < J->hint)
            J->hint = p;
        return;
    }
    uint32_t *f = q, *av = &J->avail[pg->cells * 65 + pg->size];
    f[0] = 0, f[1] = pg->free;
    if (!pg->free)
        pg->next = *av, *av = p + 1;
    pg->free = (uint32_t)(off % PAGE) + 1;
    pg->n--;                            /* an empty page goes back when memory is swept */
}

static size_t mem_size(js *J, void *q)
{
    struct page *pg = &J->pages[(size_t)((uint8_t *)q - J->base) / PAGE];
    return pg->use == PG_BIG ? (size_t)pg->n * PAGE : pg->size * 16u;
}

static bool grow(js *J, void *pp, size_t was, size_t want)      /* a buffer, kept (bytes) */
{
    void **p = pp, *q;
    if (*p && mem_size(J, *p) >= want) {
        memset((uint8_t *)*p + was, 0, want - was);
        return true;
    }
    if (!(q = mem(J, want, false)))
        return false;
    if (*p)
        memcpy(q, *p, was), mem_free(J, *p);
    *p = q;
    return true;
}

/* A buffer's next size up. */
static uint32_t more(uint32_t n) { return n < 4 ? 4 : n + n / 2 + 1; }

/* ---- what is thrown ---- */
jsv js_throw(js *J, jsv v)
{
    J->thrown = v;
    return JS_THROWN;
}
static jsv no_room(js *J) { return js_error(J, JS_RANGE, "out of memory"); }

/* ---- strings ---- */
static struct str *new_str(js *J, int n)        /* NULL: no room */
{
    struct str *s = n < 0 || n > (1 << 28) ? NULL : mem(J, sizeof *s + 2 * (size_t)n, true);
    if (s)
        s->h.kind = C_STR, s->len = n;
    return s;
}

static struct str *flat(js *J, void *p)         /* a string in one piece; the empty one if there is no room */
{
    struct str *s = p;
    if (s->h.kind == C_STR)
        return s;
    struct rope *r = p;
    if (r->flat)
        return r->flat;
    if (!(s = new_str(J, r->len)))
        return PTR(J->name[A_empty]);
    /* fill from the right, going down the left: a += b, over and over, is that shape */
    int at = r->len, n = 0;
    void *small[64], **todo = small, *q = r;
    int room = 64;
    for (;;) {
        struct rope *o = q;
        if (o->h.kind == C_ROPE && !o->flat) {
            if (n == room) {
                void **t = mem(J, sizeof *t * (size_t)room * 2, false);
                if (!t)
                    break;
                memcpy(t, todo, sizeof *t * (size_t)room);
                if (todo != small)
                    mem_free(J, todo);
                todo = t, room *= 2;
            }
            todo[n++] = o->l, q = o->r;
            continue;
        }
        struct str *f = o->h.kind == C_ROPE ? o->flat : q;
        at -= f->len;
        memcpy(s->s + at, f->s, 2 * (size_t)f->len);
        if (!n)
            break;
        q = todo[--n];
    }
    if (todo != small)
        mem_free(J, todo);
    r->flat = s, r->l = r->r = NULL;
    return s;
}
#define S(v) flat(J, PTR(v))

static int len_of(jsv v) { return ((struct str *)PTR(v))->len; }        /* the same place in both */

static uint32_t hash16(const uint16_t *s, int n)
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < n; i++)
        h = (h ^ s[i]) * 16777619u;
    return h ? h : 1;
}

static uint32_t index_in(const uint16_t *s, int n)      /* "12" is 12, + 1; 0: not an index */
{
    if (!n || n > 10 || (n > 1 && s[0] == '0'))
        return 0;
    uint64_t v = 0;
    for (int i = 0; i < n; i++) {
        if (s[i] < '0' || s[i] > '9')
            return 0;
        v = v * 10 + s[i] - '0';
    }
    return v < 0xfffffffeu ? (uint32_t)v + 1 : 0;
}

static jsv atom16(js *J, const uint16_t *s, int n, struct str *have)    /* the one string like that, a property's name */
{
    uint32_t h = have && have->hash ? have->hash : hash16(s, n);
    if (J->natoms * 2 >= J->atom_cap) {
        uint32_t cap = J->atom_cap ? J->atom_cap * 2 : 2048;
        struct str **t = mem(J, sizeof *t * cap, false);
        if (t) {
            for (uint32_t i = 0; i < J->atom_cap; i++)
                if (J->atoms[i]) {
                    uint32_t k = J->atoms[i]->hash & (cap - 1);
                    while (t[k])
                        k = (k + 1) & (cap - 1);
                    t[k] = J->atoms[i];
                }
            mem_free(J, J->atoms);
            J->atoms = t, J->atom_cap = cap;
        } else if (J->natoms + 1 >= J->atom_cap)
            return J->name[A_empty];
    }
    uint32_t k = h & (J->atom_cap - 1);
    for (; J->atoms[k]; k = (k + 1) & (J->atom_cap - 1)) {
        struct str *a = J->atoms[k];
        if (a->hash == h && a->len == n && !memcmp(a->s, s, 2 * (size_t)n))
            return STR_V(a);
    }
    struct str *a = have;
    if (!a) {
        if (!(a = new_str(J, n)))
            return J->name[A_empty];
        memcpy(a->s, s, 2 * (size_t)n);
        for (k = h & (J->atom_cap - 1); J->atoms[k];)   /* (making room may have moved them) */
            k = (k + 1) & (J->atom_cap - 1);
    }
    a->hash = h, a->atom = 1 + index_in(s, n);
    J->atoms[k] = a, J->natoms++;
    return STR_V(a);
}
static jsv atom_of(js *J, jsv v)
{
    struct str *s = S(v);
    return s->atom ? STR_V(s) : atom16(J, s->s, s->len, s);
}
static jsv atom(js *J, const char *s)           /* ASCII */
{
    uint16_t t[64];
    int n = 0;
    for (; s[n] && n < 64; n++)
        t[n] = (uint8_t)s[n];
    return atom16(J, t, n, NULL);
}

static int utf8_next(const char *s, int n, uint32_t *cp)        /* bytes taken */
{
    uint8_t c = (uint8_t)s[0];
    int k = c < 0x80 ? 0 : c >= 0xf0 && c < 0xf5 ? 3 : c >= 0xe0 ? 2 : c >= 0xc2 ? 1 : -1;
    if (c >= 0xf5)
        k = -1;
    if (k < 0 || k >= n) {
        *cp = 0xfffd;
        return 1;
    }
    uint32_t v = k == 0 ? c : k == 1 ? c & 31 : k == 2 ? c & 15 : c & 7;
    for (int i = 1; i <= k; i++) {
        if (((uint8_t)s[i] & 0xc0) != 0x80) {
            *cp = 0xfffd;
            return 1;
        }
        v = v << 6 | ((uint8_t)s[i] & 63);
    }
    if ((k == 2 && v < 0x800) || (k == 3 && (v < 0x10000 || v > 0x10ffff))) {
        *cp = 0xfffd;
        return 1;
    }
    *cp = v;
    return k + 1;
}
static int put16(uint16_t *o, uint32_t cp)
{
    if (cp < 0x10000) {
        o[0] = (uint16_t)cp;
        return 1;
    }
    cp -= 0x10000, o[0] = (uint16_t)(0xd800 | cp >> 10), o[1] = (uint16_t)(0xdc00 | (cp & 0x3ff));
    return 2;
}
static int put8(char *o, uint32_t c)
{
    if (c < 0x80) {
        o[0] = (char)c;
        return 1;
    }
    if (c < 0x800) {
        o[0] = (char)(0xc0 | c >> 6), o[1] = (char)(0x80 | (c & 63));
        return 2;
    }
    if (c < 0x10000) {
        o[0] = (char)(0xe0 | c >> 12), o[1] = (char)(0x80 | (c >> 6 & 63)), o[2] = (char)(0x80 | (c & 63));
        return 3;
    }
    o[0] = (char)(0xf0 | c >> 18), o[1] = (char)(0x80 | (c >> 12 & 63)), o[2] = (char)(0x80 | (c >> 6 & 63)), o[3] = (char)(0x80 | (c & 63));
    return 4;
}
static uint32_t next16(const uint16_t *s, int n, int *i)        /* a character, pairs joined */
{
    uint32_t c = s[(*i)++];
    if ((c & 0xfc00) == 0xd800 && *i < n && (s[*i] & 0xfc00) == 0xdc00)
        c = 0x10000 + ((c & 0x3ff) << 10 | (s[(*i)++] & 0x3ff));
    return c;
}

jsv js_str16(js *J, const uint16_t *s, int n)
{
    if (!n)
        return J->name[A_empty];
    struct str *r = new_str(J, n);
    if (!r)
        return J->name[A_empty];
    memcpy(r->s, s, 2 * (size_t)n);
    return STR_V(r);
}
jsv js_str(js *J, const char *t, int n)
{
    if (n < 0)
        n = (int)strlen(t);
    int k = 0;
    uint32_t c;
    for (int i = 0; i < n;) {
        i += utf8_next(t + i, n - i, &c);
        k += 1 + (c >= 0x10000);
    }
    struct str *r = k ? new_str(J, k) : NULL;
    if (!r)
        return J->name[A_empty];
    k = 0;
    for (int i = 0; i < n;) {
        i += utf8_next(t + i, n - i, &c);
        k += put16(r->s + k, c);
    }
    return STR_V(r);
}
const uint16_t *js_chars(js *J, jsv v, int *n)
{
    struct str *s = S(IS_STR(v) ? v : J->name[A_empty]);
    *n = s->len;
    return s->s;
}
int js_str_len(js *J, jsv v) { (void)J; return IS_STR(v) ? len_of(v) : 0; }

static jsv join2(js *J, jsv a, jsv b)
{
    int la = len_of(a), lb = len_of(b);
    if (!la || !lb)
        return la ? a : b;
    if (la + (int64_t)lb > 1 << 27)
        return no_room(J);
    if (la + lb < 24) {
        struct str *x = S(a), *y = S(b), *r = new_str(J, la + lb);
        if (!r)
            return no_room(J);
        memcpy(r->s, x->s, 2 * (size_t)la), memcpy(r->s + la, y->s, 2 * (size_t)lb);
        return STR_V(r);
    }
    struct rope *r = mem(J, sizeof *r, true);
    if (!r)
        return no_room(J);
    r->h.kind = C_ROPE, r->len = la + lb, r->l = PTR(a), r->r = PTR(b);
    return STR_V(r);
}
static jsv part(js *J, jsv v, int a, int b)     /* characters a to b */
{
    struct str *s = S(v);
    return a <= 0 && b >= s->len ? STR_V(s) : b <= a ? J->name[A_empty] : js_str16(J, s->s + a, b - a);
}
static int str_cmp(js *J, jsv a, jsv b)
{
    struct str *x = S(a), *y = S(b);
    int n = x->len < y->len ? x->len : y->len;
    for (int i = 0; i < n; i++)
        if (x->s[i] != y->s[i])
            return x->s[i] < y->s[i] ? -1 : 1;
    return x->len - y->len;
}
static bool str_eq(js *J, jsv a, jsv b)
{
    if (PTR(a) == PTR(b))
        return true;
    if (len_of(a) != len_of(b))
        return false;
    struct str *x = S(a), *y = S(b);
    return x == y || (!(x->atom && y->atom) && !memcmp(x->s, y->s, 2 * (size_t)x->len));
}
static bool str_is(js *J, jsv a, const char *t)         /* ASCII */
{
    struct str *s = S(a);
    int i = 0;
    for (; i < s->len && t[i]; i++)
        if (s->s[i] != (uint8_t)t[i])
            return false;
    return i == s->len && !t[i];
}

/* A string made a piece at a time. */
struct build { js *J; uint16_t *s; uint32_t n, room; bool bad; };
static void b_ch(struct build *b, uint32_t c)
{
    if (b->n == b->room) {
        uint32_t r = b->room ? b->room * 2 : 64;
        if (b->bad || r > 1u << 27 || !grow(b->J, &b->s, b->n * 2u, r * 2u)) {
            b->bad = true;
            return;
        }
        b->room = r;
    }
    b->s[b->n++] = (uint16_t)c;
}
static void b_cp(struct build *b, uint32_t c)
{
    uint16_t t[2];
    int n = put16(t, c);
    for (int i = 0; i < n; i++)
        b_ch(b, t[i]);
}
static void b_add(struct build *b, const uint16_t *s, int n)
{
    for (int i = 0; i < n; i++)
        b_ch(b, s[i]);
}
static void b_str(struct build *b, jsv v) { struct str *s = flat(b->J, PTR(v)); b_add(b, s->s, s->len); }
static void b_ascii(struct build *b, const char *s)
{
    while (*s)
        b_ch(b, (uint8_t)*s++);
}
static jsv b_done(struct build *b)
{
    jsv v = b->bad ? no_room(b->J) : js_str16(b->J, b->s, (int)b->n);
    mem_free(b->J, b->s);
    b->s = NULL, b->n = b->room = 0;
    return v;
}

/* ---- numbers ---- */
jsv js_num(double d)
{
    union { double d; uint64_t u; } x = { .d = d };
    return d != d ? 0x7ffull << 52 | 1ull << 51 : x.u;
}
static inline double NUM(jsv v) { union { uint64_t u; double d; } x = { .u = v }; return x.d; }

static bool space16(uint32_t c)
{
    return c == ' ' || (c >= 9 && c <= 13) || c == 0xa0 || c == 0xfeff || c == 0x1680 || (c >= 0x2000 && c <= 0x200a) || c == 0x2028 || c == 0x2029 ||
           c == 0x202f || c == 0x205f || c == 0x3000;
}
static double str_num(js *J, jsv v)
{
    struct str *s = S(v);
    int a = 0, b = s->len;
    while (a < b && space16(s->s[a]))
        a++;
    while (b > a && space16(s->s[b - 1]))
        b--;
    if (a == b)
        return 0;
    if (b - a > 2 && s->s[a] == '0') {
        int k = s->s[a + 1] | 32, base = k == 'x' ? 16 : k == 'o' ? 8 : k == 'b' ? 2 : 0;
        if (base) {
            double d = 0;
            for (a += 2; a < b; a++) {
                int c = s->s[a], q = c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : 99;
                if (q >= base)
                    return __builtin_nan("");
                d = d * base + q;
            }
            return d;
        }
    }
    bool neg = s->s[a] == '-';
    if (neg || s->s[a] == '+')
        a++;
    char t[400];
    int n = 0;
    for (; a < b; a++) {
        if (s->s[a] > 126 || n == (int)sizeof t)
            return __builtin_nan("");
        t[n++] = (char)s->s[a];
    }
    double d;
    if (n == 8 && !memcmp(t, "Infinity", 8))
        d = __builtin_inf();
    else if (!n || js_read_num(t, n, &d) != n)
        return __builtin_nan("");
    return neg ? -d : d;
}
static jsv num_str(js *J, double d)
{
    char t[40];
    return js_str(J, t, js_num_text(d, t));
}

/* ---- objects ---- */
static struct obj *new_obj(js *J, int sub, struct obj *proto)   /* never NULL: an object that is already there if no room (J->full says) */
{
    struct obj *o = mem(J, sizeof *o, true);
    if (!o)
        return J->global;
    o->h.kind = C_OBJ, o->h.sub = (uint8_t)sub, o->proto = proto;
    return o;
}
jsv js_object(js *J) { return OBJ_V(new_obj(J, O_PLAIN, J->proto[PR_object])); }
static struct obj *new_array(js *J, uint32_t room)
{
    struct obj *o = new_obj(J, O_ARRAY, J->proto[PR_array]);
    if (room && o->h.sub == O_ARRAY && (o->u.a.at = mem(J, sizeof(jsv) * room, false)))
        o->u.a.room = room;
    return o;
}
jsv js_array(js *J) { return OBJ_V(new_array(J, 0)); }
static bool arr_len(js *J, struct obj *o, uint32_t n)
{
    if (o->h.sub != O_ARRAY && o->h.sub != O_ARGS)
        return false;
    if (n > o->u.a.room) {
        uint32_t r = more(o->u.a.room);
        r = r < n ? n : r;
        if (n > 1u << 26 || !grow(J, &o->u.a.at, o->u.a.len * sizeof(jsv), (size_t)r * sizeof(jsv)))
            return false;
        o->u.a.room = r;
    }
    for (uint32_t i = o->u.a.len; i < n; i++)
        o->u.a.at[i] = JS_HOLE;
    o->u.a.len = n;
    return true;
}
static void arr_push(js *J, struct obj *o, jsv v)
{
    if (o->u.a.len < o->u.a.room && o->h.sub == O_ARRAY)
        o->u.a.at[o->u.a.len++] = v;
    else if (arr_len(J, o, o->u.a.len + 1))
        o->u.a.at[o->u.a.len - 1] = v;
}
void js_push(js *J, jsv a, jsv v) { arr_push(J, OBJ(a), v); }
int js_array_len(jsv v) { return IS_OBJ(v) && SUB(v) == O_ARRAY ? (int)OBJ(v)->u.a.len : -1; }
jsv js_array_at(jsv v, int i)
{
    jsv x = i < 0 || i >= js_array_len(v) ? JS_UNDEF : OBJ(v)->u.a.at[i];
    return x == JS_HOLE ? JS_UNDEF : x;
}

static uint32_t key_hash(jsv k) { return IS_STR(k) ? ((struct str *)PTR(k))->hash : ((struct sym *)PTR(k))->id * 2654435761u; }

static struct prop *own(const struct obj *o, jsv key)           /* key: an atom or a symbol */
{
    if (!o->index) {
        for (uint32_t i = 0; i < o->nprops; i++)
            if (o->props[i].key == key)
                return &o->props[i];
        return NULL;
    }
    uint32_t m = o->nindex - 1;
    for (uint32_t k = key_hash(key) & m; o->index[k]; k = (k + 1) & m)
        if (o->props[o->index[k] - 1].key == key)
            return &o->props[o->index[k] - 1];
    return NULL;
}
static bool reindex(js *J, struct obj *o)
{
    uint32_t n = 32;
    while (n < o->room * 2)
        n *= 2;
    uint32_t *t = mem(J, n * sizeof *t, false);
    if (!t)
        return false;
    for (uint32_t i = 0; i < o->nprops; i++) {
        if (o->props[i].key == JS_HOLE)
            continue;
        uint32_t k = key_hash(o->props[i].key) & (n - 1);
        while (t[k])
            k = (k + 1) & (n - 1);
        t[k] = i + 1;
    }
    mem_free(J, o->index);
    o->index = t, o->nindex = n;
    return true;
}
static struct prop *add(js *J, struct obj *o, jsv key, jsv v, int flags)        /* it has none yet; NULL: no room */
{
    if (o->nprops == o->room) {
        if (o->holes > o->nprops / 2) {         /* taken out ones: close up */
            uint32_t w = 0;
            for (uint32_t i = 0; i < o->nprops; i++)
                if (o->props[i].key != JS_HOLE)
                    o->props[w++] = o->props[i];
            o->nprops = w, o->holes = 0;
        } else {
            uint32_t r = o->room < 4 ? 4 : o->room * 2;
            if (!grow(J, &o->props, o->nprops * sizeof *o->props, r * sizeof *o->props))
                return NULL;
            o->room = r;
        }
        if (o->room > 8 && !reindex(J, o))
            return NULL;
    }
    struct prop *p = &o->props[o->nprops++];
    *p = (struct prop){ key, v, (uint32_t)flags, 0 };
    if (o->index) {
        uint32_t k = key_hash(key) & (o->nindex - 1);
        while (o->index[k])
            k = (k + 1) & (o->nindex - 1);
        o->index[k] = o->nprops;
    }
    return p;
}
static void put(js *J, struct obj *o, jsv key, jsv v, int flags)        /* whatever was there */
{
    struct prop *p = own(o, key);
    if (p)
        p->v = v, p->flags = (uint32_t)flags;
    else
        add(J, o, key, v, flags);
}
static bool take_out(js *J, struct obj *o, struct prop *p)
{
    if (!(p->flags & P_CONF))
        return false;
    p->key = JS_HOLE, p->v = JS_UNDEF, p->flags = 0, o->holes++;
    if (o->index)
        reindex(J, o);
    return true;
}
static jsv new_access(js *J, jsv get, jsv set)
{
    struct access *a = mem(J, sizeof *a, true);
    if (!a)
        return JS_UNDEF;
    a->h.kind = C_ACCESS, a->get = get, a->set = set;
    return (uint64_t)JS_T_RAW << 48 | (uint64_t)(uintptr_t)a;
}
static struct obj *new_native(js *J, jsv name, js_native f, int nargs)
{
    struct obj *o = new_obj(J, O_NATIVE, J->proto[PR_function]);
    if (o->h.sub != O_NATIVE)
        return o;
    o->u.n.f = f, o->u.n.data = o->u.n.data2 = JS_UNDEF;
    add(J, o, J->name[A_length], js_num(nargs), P_CONF);
    add(J, o, J->name[A_name], name, P_CONF);
    return o;
}
void js_method(js *J, jsv o, const char *name, js_native f, int nargs)
{
    jsv k = atom(J, name);
    put(J, OBJ(o), k, OBJ_V(new_native(J, k, f, nargs)), P_WRITE | P_CONF);
}
void js_getset(js *J, jsv o, const char *name, js_native get, js_native set)
{
    jsv k = atom(J, name);
    put(J, OBJ(o), k, new_access(J, get ? OBJ_V(new_native(J, k, get, 0)) : JS_UNDEF, set ? OBJ_V(new_native(J, k, set, 1)) : JS_UNDEF), P_ACCESS | P_CONF | P_ENUM);
}
bool js_is_fn(jsv v) { return IS_OBJ(v) && (SUB(v) == O_FUNC || SUB(v) == O_NATIVE || SUB(v) == O_BOUND || (SUB(v) == O_PROXY && js_is_fn(OBJ(v)->u.x.target))); }

jsv js_make(js *J, jsv proto, int kind, void *data)
{
    struct obj *o = new_obj(J, O_HOST, OBJ(proto));
    if (o->h.sub == O_HOST)
        o->kind = kind, o->u.data = data;
    return OBJ_V(o);
}
int js_kind(jsv v) { return IS_OBJ(v) && SUB(v) == O_HOST ? OBJ(v)->kind : 0; }
void *js_data(jsv v, int kind) { int k = js_kind(v); return k && (!kind || k == kind) ? OBJ(v)->u.data : NULL; }
void js_set_data(jsv v, void *d)
{
    if (js_kind(v))
        OBJ(v)->u.data = d;
}
void js_magic(js *J, int kind, bool (*get)(js *, jsv, jsv, jsv *), bool (*set)(js *, jsv, jsv, jsv))
{
    if (kind > 0 && kind < KINDS)
        J->mget[kind] = get, J->mset[kind] = set;
}
void js_gone(js *J, int kind, void (*gone)(js *, void *))
{
    if (kind > 0 && kind < KINDS)
        J->mgone[kind] = gone;
}

int js_keep(js *J, jsv v)
{
    uint32_t k = J->keep_free;
    if (!k || JS_TAG(J->keep[k]) != JS_T_RAW)
        return 0;
    J->keep_free = (uint32_t)(J->keep[k] & 0xffffffff);
    J->keep[k] = v;
    return (int)k;
}
jsv js_kept(js *J, int k) { return k > 0 && k < KEEP_MAX && JS_TAG(J->keep[k]) != JS_T_RAW ? J->keep[k] : JS_UNDEF; }
void js_let_go(js *J, int k)
{
    if (k > 0 && k < KEEP_MAX && JS_TAG(J->keep[k]) != JS_T_RAW)
        J->keep[k] = (uint64_t)JS_T_RAW << 48 | J->keep_free, J->keep_free = (uint32_t)k;
}

/* ---- maps and sets: in the order things were put in ---- */
struct entry { jsv k, v; uint32_t next, used; };
struct map { struct hdr h; uint32_t n, count, room, nslots; struct entry *e; uint32_t *slot; };

static uint32_t map_hash(js *J, jsv k)
{
    if (IS_STR(k)) {
        struct str *s = S(k);
        return s->hash ? s->hash : (s->hash = hash16(s->s, s->len));
    }
    k ^= k >> 29, k *= 0xbf58476d1ce4e5b9ull;
    return (uint32_t)(k >> 32);
}
static jsv map_key(jsv k) { return k == 1ull << 63 ? 0 : k; }           /* -0 is 0 */
static struct entry *map_find(js *J, struct map *m, jsv k)
{
    if (!m->nslots)
        return NULL;
    k = map_key(k);
    for (uint32_t i = m->slot[map_hash(J, k) & (m->nslots - 1)]; i; i = m->e[i - 1].next)
        if (m->e[i - 1].used && (m->e[i - 1].k == k || (IS_STR(k) && IS_STR(m->e[i - 1].k) && str_eq(J, k, m->e[i - 1].k))))
            return &m->e[i - 1];
    return NULL;
}
static bool map_put(js *J, struct map *m, jsv k, jsv v)
{
    struct entry *e = map_find(J, m, k);
    if (e) {
        e->v = v;
        return true;
    }
    k = map_key(k);
    if (m->n == m->room) {
        uint32_t r = m->room ? m->room * 2 : 8;
        if (!grow(J, &m->e, m->n * sizeof *m->e, r * sizeof *m->e))
            return false;
        m->room = r;
        uint32_t *s = mem(J, r * sizeof *s, false);
        if (!s)
            return false;
        mem_free(J, m->slot);
        m->slot = s, m->nslots = r;
        for (uint32_t i = 0; i < m->n; i++) {
            uint32_t *q = &s[map_hash(J, m->e[i].k) & (r - 1)];
            m->e[i].next = *q, *q = i + 1;
        }
    }
    uint32_t *q = &m->slot[map_hash(J, k) & (m->nslots - 1)];
    m->e[m->n] = (struct entry){ k, v, *q, 1 };
    *q = ++m->n, m->count++;
    return true;
}
static bool map_drop(js *J, struct map *m, jsv k)       /* its place stays, so that who is walking it isn't lost */
{
    struct entry *e = map_find(J, m, k);
    if (!e)
        return false;
    e->used = 0, e->k = e->v = JS_UNDEF, m->count--;
    return true;
}

/* ---- the collector: marks what can be reached, frees the rest ---- */
static void mark_cell(js *J, void *p)
{
    struct hdr *h = p;
    if (!h || h->mark)
        return;
    h->mark = 1;
    if (h->kind == C_STR)
        return;
    if (J->nmarks < MARKS)
        J->marks[J->nmarks++] = p;
    else
        h->mark = 2, J->overflow = true;        /* come back to it */
}
static void mark_v(js *J, jsv v)
{
    unsigned t = (unsigned)JS_TAG(v);
    if (t >= JS_T_STR && t <= JS_T_SYM)
        mark_cell(J, PTR(v));
}
static void mark_raw(js *J, jsv v)              /* a property that is a pair of functions */
{
    if (JS_TAG(v) == JS_T_RAW && PTR(v))
        mark_cell(J, PTR(v));
}
static void mark_more(js *J, struct hdr *h);    /* code and frames: jsrun.c */

static void mark_kids(js *J, struct hdr *h)
{
    switch (h->kind) {
    case C_ROPE: {
        struct rope *r = (void *)h;
        if (r->flat)
            mark_cell(J, r->flat);
        else
            mark_cell(J, r->l), mark_cell(J, r->r);
        break;
    }
    case C_SYM: mark_v(J, ((struct sym *)(void *)h)->words); break;
    case C_CELL: mark_v(J, ((struct cell *)(void *)h)->v); break;
    case C_ACCESS: mark_v(J, ((struct access *)(void *)h)->get), mark_v(J, ((struct access *)(void *)h)->set); break;
    case C_MAP: {
        struct map *m = (void *)h;
        for (uint32_t i = 0; i < m->n; i++)
            mark_v(J, m->e[i].k), mark_v(J, m->e[i].v);
        break;
    }
    case C_OBJ: {
        struct obj *o = (void *)h;
        mark_cell(J, o->proto);
        for (uint32_t i = 0; i < o->nprops; i++) {
            mark_v(J, o->props[i].key);
            if (o->props[i].flags & P_ACCESS)
                mark_raw(J, o->props[i].v);
            else
                mark_v(J, o->props[i].v);
        }
        switch (h->sub) {
        case O_ARRAY: case O_ARGS:
            for (uint32_t i = 0; i < o->u.a.len; i++)
                mark_v(J, o->u.a.at[i]);
            break;
        case O_NATIVE: mark_v(J, o->u.n.data), mark_v(J, o->u.n.data2); break;
        case O_BOUND: mark_v(J, o->u.b.fn), mark_v(J, o->u.b.self), mark_cell(J, o->u.b.args); break;
        case O_BOOL: case O_NUM: case O_STRING: case O_SYMBOL: case O_ERROR: mark_v(J, o->u.p.v); break;
        case O_REGEX: mark_cell(J, o->u.r.src), mark_cell(J, o->u.r.flags); break;
        case O_MAP: case O_SET: case O_WEAKMAP: case O_WEAKSET: mark_cell(J, o->u.m.m); break;
        case O_PROMISE: mark_v(J, o->u.q.v), mark_cell(J, o->u.q.then); break;
        case O_GEN: mark_cell(J, o->u.g.fr), mark_v(J, o->u.g.done); break;
        case O_ITER: mark_v(J, o->u.i.of), mark_v(J, o->u.i.next), mark_v(J, o->u.i.last); break;
        case O_PROXY: mark_v(J, o->u.x.target), mark_v(J, o->u.x.handler); break;
        case O_BYTES: mark_cell(J, o->u.y.buf); break;
        case O_HOST:
            if (o->kind < KINDS && J->mtrace[o->kind])
                J->mtrace[o->kind](J, o->u.data);
            break;
        default: mark_more(J, h);
        }
        break;
    }
    default: mark_more(J, h);
    }
}

static void *cell_at(js *J, uint64_t v)         /* the cell a word points to or into, if it does */
{
    v &= 0xffffffffffffull;
    uint64_t b = (uint64_t)(uintptr_t)J->base;
    if (v < b || v >= b + (uint64_t)J->npages * PAGE)
        return NULL;
    uint32_t p = (uint32_t)((v - b) / PAGE);
    while (J->pages[p].use == PG_MORE && p)
        p--;
    struct page *pg = &J->pages[p];
    if (!pg->cells || (pg->use != PG_SMALL && pg->use != PG_BIG))
        return NULL;
    uint8_t *q = J->base + (size_t)p * PAGE;
    if (pg->use == PG_SMALL) {
        uint32_t each = pg->size * 16u, i = (uint32_t)((v - b) % PAGE) / each;
        if ((i + 1) * each > PAGE)
            return NULL;
        q += i * each;
    }
    return ((struct hdr *)(void *)q)->kind ? q : NULL;
}

/* What the C code is holding: any word on its stack that looks like a cell. */
__attribute__((noinline, no_sanitize("address", "undefined"))) static void mark_c_stack(js *J)
{
    void *regs[32];
    __builtin_unwind_init();            /* registers onto the stack */
    regs[0] = NULL;
    __asm__ volatile("" : : "r"(regs) : "memory");
    uintptr_t a = (uintptr_t)__builtin_frame_address(0) & ~(uintptr_t)7, b = (uintptr_t)J->c_base;
    for (; a < b; a += 8) {
        void *c = cell_at(J, *(volatile uint64_t *)a);
        if (c)
            mark_cell(J, c);
    }
}

static void free_code(js *J, struct code *c);
static void re_free(js *J, struct re *e);
static void free_cell(js *J, struct hdr *h)
{
    if (h->kind == C_OBJ) {
        struct obj *o = (void *)h;
        mem_free(J, o->props), mem_free(J, o->index);
        if (h->sub == O_ARRAY || h->sub == O_ARGS)
            mem_free(J, o->u.a.at);
        else if (h->sub == O_FUNC)
            mem_free(J, o->u.f.cells);
        else if (h->sub == O_REGEX)
            re_free(J, o->u.r.re);
        else if (h->sub == O_BYTES && !o->u.y.buf)
            mem_free(J, o->u.y.at);
        else if (h->sub == O_HOST && o->kind < KINDS && J->mgone[o->kind])
            J->mgone[o->kind](J, o->u.data);
    } else if (h->kind == C_MAP) {
        struct map *m = (void *)h;
        mem_free(J, m->e), mem_free(J, m->slot);
    } else if (h->kind == C_CODE)
        free_code(J, (struct code *)(void *)h);
}

static void drain(js *J)
{
    do {
        while (J->nmarks)
            mark_kids(J, J->marks[--J->nmarks]);
        if (J->overflow) {
            J->overflow = false;
            for (uint32_t p = 0; p < J->top; p++) {
                struct page *pg = &J->pages[p];
                if (!pg->cells || (pg->use != PG_SMALL && pg->use != PG_BIG))
                    continue;
                uint32_t each = pg->use == PG_BIG ? PAGE : pg->size * 16u;
                for (uint32_t i = 0; (i + 1) * each <= PAGE; i++) {
                    struct hdr *h = (void *)(J->base + (size_t)p * PAGE + i * each);
                    if (h->kind && h->mark == 2) {
                        h->mark = 1;
                        mark_kids(J, h);
                    }
                }
            }
        }
    } while (J->nmarks || J->overflow);
}

static void mark_roots(js *J);          /* the frames: jsrun.c */

static void collect(js *J)
{
    J->sweeping = true;
    J->nmarks = 0, J->overflow = false;
    for (int i = 0; i < A_MANY; i++)
        mark_v(J, J->name[i]);
    for (int i = 0; i < S_MANY; i++)
        mark_cell(J, J->well[i]);
    for (int i = 0; i < PR_MANY; i++)
        mark_cell(J, J->proto[i]);
    mark_cell(J, J->global);
    for (uint32_t i = 0; i < J->tops.cap; i++)
        mark_cell(J, J->tops.key[i]), mark_cell(J, J->tops.cell[i]);
    for (jsv *p = J->stack; p < J->sp; p++)
        mark_v(J, *p), mark_raw(J, *p);
    for (int i = 0; i < KEEP_MAX; i++)
        mark_v(J, J->keep[i]);
    for (uint32_t i = J->job_at; i < J->njobs; i++)
        mark_v(J, J->jobs[i].fn), mark_v(J, J->jobs[i].a), mark_v(J, J->jobs[i].b), mark_v(J, J->jobs[i].c);
    mark_v(J, J->thrown), mark_v(J, J->left);
    if (J->re_last)
        mark_v(J, STR_V(J->re_last));
    mark_roots(J);
    if (J->mroots)
        J->mroots(J);
    if (J->c_base)
        mark_c_stack(J);
    drain(J);

    uint32_t gone = 0;                  /* names nobody uses leave the table first */
    for (uint32_t i = 0; i < J->atom_cap; i++)
        if (J->atoms[i] && !J->atoms[i]->h.mark)
            J->atoms[i] = NULL, gone++;
    if (gone) {
        struct str **t = J->atoms, **u = mem_try(J, J->atom_cap * sizeof *u, false);
        uint32_t m = J->atom_cap - 1;
        if (u) {                        /* a new table without the gaps */
            for (uint32_t i = 0; i <= m; i++)
                if (t[i]) {
                    uint32_t k = t[i]->hash & m;
                    while (u[k])
                        k = (k + 1) & m;
                    u[k] = t[i];
                }
            J->atoms = u;
            mem_free(J, t);
        } else                          /* no room for one: each is put again from where it belongs */
            for (bool moved = true; moved;) {
                moved = false;
                for (uint32_t i = 0; i <= m; i++) {
                    if (!t[i])
                        continue;
                    uint32_t k = t[i]->hash & m;
                    while (k != i && t[k])
                        k = (k + 1) & m;
                    if (k != i)
                        t[k] = t[i], t[i] = NULL, moved = true;
                }
            }
        J->natoms -= gone;
    }
    /* two rounds: what a dead object owns may lie on any page */
    uint32_t last = 0;
    for (uint32_t p = 0; p < J->top; p++) {
        struct page *pg = &J->pages[p];
        if (pg->use == PG_FREE || !pg->cells || pg->use == PG_MORE)
            continue;
        uint32_t each = pg->use == PG_BIG ? PAGE : pg->size * 16u;
        bool big = pg->use == PG_BIG;
        for (uint32_t i = 0; (i + 1) * each <= PAGE; i++) {
            struct hdr *h = (void *)(J->base + (size_t)p * PAGE + i * each);
            if (!h->kind)
                continue;
            if (h->mark) {
                h->mark = 0;
                continue;
            }
            free_cell(J, h);
            mem_free(J, h);
            if (big)
                break;
        }
    }
    memset(J->avail, 0, sizeof J->avail);
    for (uint32_t p = 0; p < J->top; p++) {
        struct page *pg = &J->pages[p];
        if (pg->use == PG_SMALL && !pg->n)
            pg->use = PG_FREE, pg->cells = 0, J->used -= PAGE;
        if (pg->use != PG_FREE)
            last = p + 1;
        if (pg->use == PG_SMALL && pg->free) {
            uint32_t *av = &J->avail[pg->cells * 65 + pg->size];
            pg->next = *av, *av = p + 1;
        }
    }
    J->top = last, J->hint = 0;
    J->since = 0;
    J->next_gc = J->used / 2 > 1u << 20 ? J->used / 2 : 1u << 20;
    size_t left = (size_t)J->npages * PAGE - J->used;
    if (J->next_gc > left / 2)
        J->next_gc = left / 2 > 128u << 10 ? left / 2 : 128u << 10;   /* nearly full: not every time all the same */
    J->sweeping = false;
}
