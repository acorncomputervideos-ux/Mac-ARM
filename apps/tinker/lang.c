/*
 * Tinker's language: see lang.h and docs/TINKER.md. Original code.
 * Included by tinker.c and by the host test.
 */
typedef struct tl_val val;
typedef unsigned __int128 u128;

static bool tl_letter(int c)            /* the Mac's accented letters too, not its signs */
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || (c >= 0x80 && c <= 0x9f) || c == 0xa7 || c == 0xae || c == 0xaf
        || c == 0xbe || c == 0xbf || (c >= 0xcb && c <= 0xcf) || c == 0xd8 || (c >= 0xe5 && c <= 0xf4 && c != 0xf0);
}
static bool tl_digit(int c) { return c >= '0' && c <= '9'; }
static int tl_low(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static bool tl_same(const char *a, int an, const char *b, int bn)
{
    if (an != bn)
        return false;
    for (int i = 0; i < an; i++)
        if (tl_low((uint8_t)a[i]) != tl_low((uint8_t)b[i]))
            return false;
    return true;
}
static bool tl_is(const char *a, int an, const char *b) { return tl_same(a, an, b, (int)strlen(b)); }

/* ---- memory: every text and list is on one ring, so that all can go at the end ---- */
static struct tl_obj tl_ring = { &tl_ring, &tl_ring, 1, 0 };
static bool tl_full;                    /* memory ran out */
static void *tl_make(size_t n, int t)
{
    struct tl_obj *o = tl_get(n);
    if (!o) {
        tl_full = true;
        return NULL;
    }
    memset(o, 0, n);
    o->ref = 1;
    o->t = (uint8_t)t;
    o->next = tl_ring.next;
    o->prev = &tl_ring;
    o->next->prev = tl_ring.next = o;
    return o;
}
static void tl_gone(struct tl_obj *o)
{
    o->next->prev = o->prev;
    o->prev->next = o->next;
    tl_free(o);
}
static void tl_unlist(struct tl_list *l)
{
    if (l->v)
        tl_free(l->v);
    if (l->key)
        tl_free(l->key);
}
static void tl_textoff(struct tl_text *s)
{
    if (s && !--s->o.ref)
        tl_gone(&s->o);
}
static int tl_dropping;
void tl_drop(val *v)
{
    val was = *v;
    v->t = T_NOTHING;
    v->m = 0;
    if (was.t == T_TEXT) {
        tl_textoff(was.s);
    } else if (was.t == T_LIST && was.l && !--was.l->o.ref) {
        if (tl_dropping > 200) {        /* very deep: the end of the program frees it */
            was.l->o.ref = 1;
            return;
        }
        tl_dropping++;
        for (int i = 0; i < was.l->n; i++) {
            tl_drop(&was.l->v[i]);
            if (was.l->key)
                tl_textoff(was.l->key[i]);
        }
        tl_dropping--;
        tl_unlist(was.l);
        tl_gone(&was.l->o);
    }
}
val tl_keep(val v)
{
    if (v.t == T_TEXT)
        v.s->o.ref++;
    else if (v.t == T_LIST)
        v.l->o.ref++;
    return v;
}
static void tl_free_all(void)
{
    while (tl_ring.next != &tl_ring) {
        struct tl_obj *o = tl_ring.next;
        if (o->t == T_LIST)
            tl_unlist((struct tl_list *)o);
        tl_gone(o);
    }
}

/* ---- numbers ---- */
static const int64_t tl_ten[19] = { 1, 10, 100, 1000, 10000, 100000, 1000000, 10000000, 100000000, 1000000000, 10000000000, 100000000000,
    1000000000000, 10000000000000, 100000000000000, 1000000000000000, 10000000000000000, 100000000000000000, 1000000000000000000 };
enum { TL_PLACES = 12 };
#define TL_BIG 1000000000000000000ll    /* eighteen digits */

static u128 tl_div32(u128 a, uint32_t d, uint32_t *rem)        /* long division (there is no library for it) */
{
    u128 q = 0;
    uint64_t r = 0;
    for (int i = 3; i >= 0; i--) {
        uint64_t x = r << 32 | (uint32_t)(a >> (i * 32));
        q |= (u128)(x / d) << (i * 32);
        r = x % d;
    }
    *rem = (uint32_t)r;
    return q;
}
static val tl_mk(bool neg, u128 m, int e)      /* m x 10^-e, cut to fit, rounded */
{
    uint32_t r = 0;
    while ((m >= (u128)TL_BIG * 1000000 && e >= 6) || e > TL_PLACES + 6) {
        m = tl_div32(m, 1000000, &r);
        e -= 6;
    }
    while (e > 0 && (e > TL_PLACES || m >= (u128)TL_BIG)) {
        m = tl_div32(m, 10, &r);
        e--;
        if (r >= 5 && (e <= TL_PLACES && m < (u128)TL_BIG))
            m++;
    }
    val v = { .t = T_NUM };
    if (m >= (u128)TL_BIG * 9) {
        tl_wrong("That number is too big for me.");
        return v;
    }
    int64_t k = (int64_t)m;
    while (e > 0 && !(k % 10)) {
        k /= 10;
        e--;
    }
    v.m = neg ? -k : k;
    v.e = (int8_t)e;
    return v;
}
#define TL_ABS(x) ((x) < 0 ? 0 - (uint64_t)(x) : (uint64_t)(x))
val tl_num(int64_t n) { return (val){ .m = n, .t = T_NUM }; }
val tl_frac(int64_t m, int e) { return tl_mk(m < 0, TL_ABS(m), e); }
val tl_bool(bool b) { return (val){ .m = b, .t = T_BOOL }; }
val tl_thing(int id) { return (val){ .m = id, .t = T_THING }; }

static val tl_add(val a, val b, bool minus)
{
    int64_t bm = minus ? -b.m : b.m, r;
    if (a.e == b.e && !__builtin_add_overflow(a.m, bm, &r)) {
        if (!a.e && TL_ABS(r) < TL_BIG * 9ull)
            return tl_num(r);
        return tl_mk(r < 0, TL_ABS(r), a.e);
    }
    int e = a.e > b.e ? a.e : b.e;
    u128 x = (u128)TL_ABS(a.m) * (uint64_t)tl_ten[e - a.e], y = (u128)TL_ABS(bm) * (uint64_t)tl_ten[e - b.e];
    if ((a.m < 0) == (bm < 0))
        return tl_mk(a.m < 0, x + y, e);
    return x >= y ? tl_mk(a.m < 0, x - y, e) : tl_mk(bm < 0, y - x, e);
}
static val tl_mul(val a, val b)
{
    int64_t r;
    if (!a.e && !b.e && !__builtin_mul_overflow(a.m, b.m, &r) && TL_ABS(r) < TL_BIG * 9ull)
        return tl_num(r);
    return tl_mk((a.m < 0) != (b.m < 0), (u128)TL_ABS(a.m) * TL_ABS(b.m), a.e + b.e);
}
static val tl_divide(val a, val b)
{
    bool neg = (a.m < 0) != (b.m < 0);
    uint64_t n = TL_ABS(a.m), d = TL_ABS(b.m);
    int e = a.e - b.e;
    if (!d) {
        tl_wrong("Nothing can be divided by zero.");
        return tl_num(0);
    }
    while (d >= (uint64_t)TL_BIG) {     /* room for a digit more */
        d = (d + 5) / 10;
        e++;
    }
    uint64_t q = n / d, r = n % d;
    while (r && e < TL_PLACES + 1 && q < (uint64_t)TL_BIG / 10) {
        r *= 10;
        q = q * 10 + r / d;
        r %= d;
        e++;
    }
    u128 m = q;
    while (e < 0) {
        m *= 10;
        e++;
        if (m > (u128)TL_BIG * 100)
            break;
    }
    return tl_mk(neg, m, e);
}
static int tl_cmp(val a, val b)         /* equal when ten places are */
{
    if (!a.e && !b.e)
        return a.m < b.m ? -1 : a.m > b.m;
    val d = tl_add(a, b, true);
    if (d.e > 10 && TL_ABS(d.m) < (uint64_t)tl_ten[d.e - 10])
        return 0;
    return d.m < 0 ? -1 : d.m > 0;
}
static val tl_round(val a, int places)  /* halves away from nothing */
{
    if (a.e <= places)
        return a;
    int k = a.e - places;
    if (k > 18)
        return tl_num(0);
    uint64_t m = TL_ABS(a.m), t = (uint64_t)tl_ten[k];
    m = m / t + (m % t >= t / 2 + (t == 1));
    if (places < 0)
        return tl_mk(a.m < 0, (u128)m * (uint64_t)tl_ten[-places], 0);
    return tl_mk(a.m < 0, m, places);
}
static val tl_floor(val a)
{
    if (!a.e)
        return a;
    int64_t t = tl_ten[a.e], q = a.m / t;
    return tl_num(q - (a.m < 0 && a.m % t));
}
int64_t tl_int(val v) { return v.t == T_NUM && v.e ? tl_round(v, 0).m : v.m; }
int64_t tl_scaled(val v, int places)
{
    val r = tl_round(v, places);
    int64_t out;
    if (__builtin_mul_overflow(r.m, tl_ten[places - r.e], &out))
        return r.m < 0 ? -TL_BIG : TL_BIG;
    return out;
}
static val tl_root(val a)
{
    if (a.m < 0) {
        tl_wrong("A number below zero has no square root.");
        return tl_num(0);
    }
    u128 n = (uint64_t)a.m;
    int e = a.e;
    if (e & 1)
        n *= 10, e++;
    while (e < 2 * TL_PLACES && n < (u128)TL_BIG * 1000000000ull * 100000ull)
        n *= 100, e += 2;
    u128 r = 0, bit = (u128)1 << 126;
    while (bit > n)
        bit >>= 2;
    for (; bit; bit >>= 2) {
        if (n >= r + bit) {
            n -= r + bit;
            r = (r >> 1) + bit;
        } else {
            r >>= 1;
        }
    }
    return tl_mk(false, r, e / 2);
}
/* The sine of an angle in degrees: twelve places inside, ten out. */
static int64_t tl_mul12(int64_t a, int64_t b)
{
    uint32_t r;
    u128 p = tl_div32(tl_div32((u128)TL_ABS(a) * TL_ABS(b), 1000000, &r), 1000000, &r);
    return (a < 0) != (b < 0) ? -(int64_t)p : (int64_t)p;
}
static val tl_sin(val deg, bool cosine)
{
    int64_t turn = 360000000000ll, a = tl_scaled(tl_add(deg, tl_mul(tl_floor(tl_divide(deg, tl_num(360))), tl_num(360)), true), 9);
    if (cosine)
        a += 90000000000ll;
    a %= turn;
    bool neg = a >= turn / 2;
    if (neg)
        a -= turn / 2;
    if (a > turn / 4)
        a = turn / 2 - a;
    int64_t x = tl_mul12(a * 1000, 17453292520ll), xx = tl_mul12(x, x), t = x, s = x;   /* a in 10^-12 degrees; pi/180 */
    for (int k = 2; k < 18; k += 2) {
        t = -tl_mul12(t, xx) / (k * (k + 1));
        s += t;
    }
    return tl_round(tl_mk(neg, TL_ABS(s), 12), 10);
}
static val tl_angle(val dx, val dy)     /* degrees clockwise from the right, as y goes down */
{
    if (!dx.m && !dy.m)
        return tl_num(0);
    val lo = tl_num(0), hi = tl_num(180);
    if (!dy.m)
        return tl_num(dx.m < 0 ? 180 : 0);
    bool up = dy.m < 0;
    dy.m = up ? -dy.m : dy.m;
    for (int i = 0; i < 40; i++) {      /* halving: sin(t) dx - cos(t) dy goes from below to above nothing */
        val t = tl_divide(tl_add(lo, hi, false), tl_num(2));
        if (tl_add(tl_mul(tl_sin(t, false), dx), tl_mul(tl_sin(t, true), dy), true).m < 0)
            lo = t;
        else
            hi = t;
    }
    val r = tl_round(hi, 6);
    if (up)
        r = tl_add(tl_num(360), r, true);
    return r;
}
static val tl_power(val a, val b)
{
    if (b.e == 1 && TL_ABS(b.m) == 5) {
        val r = tl_root(a);
        return b.m < 0 ? tl_divide(tl_num(1), r) : r;
    }
    if (b.e || TL_ABS(b.m) > 1000) {
        tl_wrong("I can only raise to whole powers, or to 0.5.");
        return tl_num(0);
    }
    val r = tl_num(1);
    for (uint64_t n = TL_ABS(b.m); n; n >>= 1) {
        if (n & 1)
            r = tl_mul(r, a);
        if (n > 1)
            a = tl_mul(a, a);
    }
    return b.m < 0 ? tl_divide(tl_num(1), r) : r;
}
static bool tl_parsenum(const char *s, int n, val *out)
{
    int i = 0;
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\r' || s[n - 1] == '\n' || s[n - 1] == '\t'))
        n--;
    while (i < n && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r'))
        i++;
    bool neg = i < n && s[i] == '-', dot = false, any = false;
    i += neg || (i < n && s[i] == '+');
    u128 m = 0;
    int e = 0;
    for (; i < n; i++) {
        if (s[i] == '.' && !dot) {
            dot = true;
        } else if (tl_digit(s[i])) {
            any = true;
            if (m < (u128)TL_BIG * 100) {
                m = m * 10 + (uint32_t)(s[i] - '0');
                e += dot;
            } else if (!dot) {
                return false;
            }
        } else if ((s[i] == 'e' || s[i] == 'E') && any && i + 1 < n) {
            bool below = s[i + 1] == '-';
            int k = i + 1 + (below || s[i + 1] == '+'), p = 0;
            if (k >= n)
                return false;
            for (; k < n; k++) {
                if (!tl_digit(s[k]) || p > 30)
                    return false;
                p = p * 10 + s[k] - '0';
            }
            for (; p > 0; p--) {
                if (below)
                    e++;
                else if (e > 0)
                    e--;
                else if (m < (u128)TL_BIG * 100)
                    m *= 10;
                else
                    return false;
            }
            break;
        } else {
            return false;
        }
    }
    if (!any || (m >= (u128)TL_BIG && !e))
        return false;
    while (e > 30) {
        uint32_t r;
        m = tl_div32(m, 10, &r);
        e--;
    }
    *out = tl_mk(neg, m, e);
    return true;
}
bool tl_isnum(val v, val *n)
{
    if (v.t == T_NUM) {
        *n = v;
        return true;
    }
    return v.t == T_TEXT && tl_parsenum(v.s->s, v.s->n, n);
}
static int tl_shownum(val v, char *out)        /* up to 32 */
{
    char t[24];
    int n = 0, k = 0;
    v = tl_round(v, 10);
    if (v.e && TL_ABS(v.m) >= (uint64_t)tl_ten[14])     /* sixteen digits or so are noise at the end */
        v = tl_round(v, v.e > 4 ? v.e - 3 : v.e);
    uint64_t m = TL_ABS(v.m);
    do {
        t[n++] = (char)('0' + m % 10);
        m /= 10;
    } while (m || n <= v.e);
    if (v.m < 0)
        out[k++] = '-';
    while (n) {
        if (n == v.e)
            out[k++] = '.';
        out[k++] = t[--n];
    }
    out[k] = 0;
    return k;
}

/* ---- texts and lists ---- */
val tl_textn(const char *s, int n)
{
    struct tl_text *t = tl_make(sizeof *t + (size_t)n + 1, T_TEXT);
    if (!t)
        return (val){ .t = T_NOTHING };
    memcpy(t->s, s, (size_t)n);
    t->n = n;
    return (val){ .s = t, .t = T_TEXT };
}
val tl_str(const char *s) { return tl_textn(s, (int)strlen(s)); }
val tl_newlist(void)
{
    struct tl_list *l = tl_make(sizeof *l, T_LIST);
    return l ? (val){ .l = l, .t = T_LIST } : (val){ .t = T_NOTHING };
}
static bool tl_room(struct tl_list *l, bool keys)
{
    if (l->n == l->cap || (keys && !l->key)) {
        int cap = l->n == l->cap ? (l->cap ? l->cap * 2 : 8) : l->cap;
        val *v = tl_get((size_t)cap * sizeof *v);
        struct tl_text **k = keys || l->key ? tl_get((size_t)cap * sizeof *k) : NULL;
        if (!v || ((keys || l->key) && !k)) {
            if (v)
                tl_free(v);
            if (k)
                tl_free(k);
            tl_full = true;
            return false;
        }
        for (int i = 0; i < l->n; i++) {
            v[i] = l->v[i];
            if (k)
                k[i] = l->key ? l->key[i] : NULL;
        }
        tl_unlist(l);
        l->v = v;
        l->key = k;
        l->cap = cap;
    }
    return true;
}
bool tl_push(val list, val v)
{
    if (list.t != T_LIST || !tl_room(list.l, false)) {
        tl_drop(&v);
        return false;
    }
    if (list.l->key)
        list.l->key[list.l->n] = NULL;
    list.l->v[list.l->n++] = v;
    return true;
}
static int tl_key(val list, const char *key, int n)
{
    if (list.l->key)
        for (int i = 0; i < list.l->n; i++)
            if (list.l->key[i] && tl_same(list.l->key[i]->s, list.l->key[i]->n, key, n))
                return i;
    return -1;
}
const val *tl_look(val list, const char *key, int n)
{
    int i = list.t == T_LIST ? tl_key(list, key, n) : -1;
    return i < 0 ? NULL : &list.l->v[i];
}
bool tl_put(val list, const char *key, int n, val v)
{
    if (list.t == T_LIST) {
        int i = tl_key(list, key, n);
        if (i >= 0) {
            val was = list.l->v[i];
            list.l->v[i] = v;
            tl_drop(&was);
            return true;
        }
        val k = tl_textn(key, n);
        if (k.t && tl_room(list.l, true)) {
            list.l->key[list.l->n] = k.s;
            list.l->v[list.l->n++] = v;
            return true;
        }
        tl_drop(&k);
    }
    tl_drop(&v);
    return false;
}
static void tl_cutitem(struct tl_list *l, int i)
{
    val was = l->v[i];
    struct tl_text *k = l->key ? l->key[i] : NULL;
    for (l->n--; i < l->n; i++) {
        l->v[i] = l->v[i + 1];
        if (l->key)
            l->key[i] = l->key[i + 1];
    }
    tl_drop(&was);
    tl_textoff(k);
}
static val tl_copy(val v, int deep)
{
    if (v.t != T_LIST || deep <= 0)
        return tl_keep(v);
    val r = tl_newlist();
    for (int i = 0; r.t && i < v.l->n; i++) {
        val x = tl_copy(v.l->v[i], deep - 1);
        if (v.l->key && v.l->key[i])
            tl_put(r, v.l->key[i]->s, v.l->key[i]->n, x);
        else
            tl_push(r, x);
    }
    return r;
}

/* Writing a value out: into out if it fits, counting all the same. */
struct tl_out { char *s; int cap, n; };
static void tl_putc(struct tl_out *o, int c)
{
    if (o->n < o->cap - 1)
        o->s[o->n] = (char)c;
    o->n++;
}
static void tl_puts(struct tl_out *o, const char *s, int n)
{
    for (int i = 0; i < n; i++)
        tl_putc(o, s[i]);
}
static void tl_quoted(struct tl_out *o, const char *s, int n)
{
    tl_putc(o, '"');
    for (int i = 0; i < n; i++) {
        int c = (uint8_t)s[i];
        if (c == '"' || c == '\\')
            tl_putc(o, '\\'), tl_putc(o, c);
        else if (c == '\n' || c == '\r')
            tl_puts(o, "\\n", 2);
        else if (c == '\t')
            tl_puts(o, "\\t", 2);
        else if (c >= 32)
            tl_putc(o, c);
    }
    tl_putc(o, '"');
}
static void tl_write(struct tl_out *o, val v, int in, bool json)       /* in: how deep; json: for a file */
{
    char t[40];
    if (v.t == T_NUM) {
        tl_puts(o, t, tl_shownum(v, t));
    } else if (v.t == T_BOOL) {
        tl_puts(o, v.m ? "true" : "false", v.m ? 4 : 5);
    } else if (v.t == T_TEXT) {
        if (in || json)
            tl_quoted(o, v.s->s, v.s->n);
        else
            tl_puts(o, v.s->s, v.s->n);
    } else if (v.t == T_THING) {
        val name = { .t = T_NOTHING };
        if (tl_thing_there((int)v.m))
            tl_thing_get((int)v.m, "name", 4, &name);
        if (name.t == T_TEXT)
            tl_write(o, name, json, json);
        else
            tl_puts(o, json ? "null" : "(deleted)", json ? 4 : 9);
        tl_drop(&name);
    } else if (v.t == T_LIST) {
        if (in > 30) {
            tl_puts(o, json ? "null" : "...", json ? 4 : 3);
            return;
        }
        bool named = false;
        for (int i = 0; v.l->key && i < v.l->n; i++)
            named |= v.l->key[i] != NULL;
        tl_putc(o, json && named ? '{' : '[');
        for (int i = 0; i < v.l->n; i++) {
            if (i)
                tl_puts(o, ", ", json ? 1 : 2);
            if (named && v.l->key[i]) {
                if (json)
                    tl_quoted(o, v.l->key[i]->s, v.l->key[i]->n);
                else
                    tl_puts(o, v.l->key[i]->s, v.l->key[i]->n);
                tl_puts(o, ": ", json ? 1 : 2);
            } else if (named && json) {
                tl_putc(o, '"');
                tl_puts(o, t, tl_shownum(tl_num(i + 1), t));
                tl_puts(o, "\":", 2);
            }
            tl_write(o, v.l->v[i], in + 1, json);
        }
        tl_putc(o, json && named ? '}' : ']');
    } else {
        tl_puts(o, json ? "null" : "nothing", json ? 4 : 7);
    }
}
int tl_show(val v, char *out, int cap)
{
    struct tl_out o = { out, cap, 0 };
    if (v.t != T_NOTHING)
        tl_write(&o, v, 0, false);
    if (cap > 0)
        out[o.n < cap ? o.n : cap - 1] = 0;
    return o.n;
}
static val tl_written(val v, bool json)
{
    struct tl_out o = { NULL, 0, 0 };
    tl_write(&o, v, 0, json);
    struct tl_text *t = tl_make(sizeof *t + (size_t)o.n + 1, T_TEXT);
    if (!t)
        return (val){ .t = T_NOTHING };
    o = (struct tl_out){ t->s, o.n + 1, 0 };
    tl_write(&o, v, 0, json);
    t->n = o.n;
    return (val){ .s = t, .t = T_TEXT };
}
val tl_astext(val v) { return v.t == T_TEXT ? tl_keep(v) : v.t == T_NOTHING ? tl_textn("", 0) : tl_written(v, false); }
val tl_tojson(val v) { return tl_written(v, true); }

static int tl_ju;                       /* reading JSON: where */
static const char *tl_js;
static int tl_jn;
static int tl_jskip(void)
{
    while (tl_ju < tl_jn && (tl_js[tl_ju] == ' ' || tl_js[tl_ju] == '\n' || tl_js[tl_ju] == '\r' || tl_js[tl_ju] == '\t'))
        tl_ju++;
    return tl_ju < tl_jn ? (uint8_t)tl_js[tl_ju] : 0;
}
static bool tl_jtext(val *out)
{
    int from = ++tl_ju, n = 0;
    while (tl_ju < tl_jn && tl_js[tl_ju] != '"')
        tl_ju += tl_js[tl_ju] == '\\' ? 2 : 1;
    if (tl_ju >= tl_jn)
        return false;
    *out = tl_textn(tl_js + from, tl_ju - from);
    if (!out->t)
        return false;
    char *s = out->s->s;
    for (int i = from; i < tl_ju; i++) {
        int c = (uint8_t)tl_js[i];
        if (c == '\\') {
            c = (uint8_t)tl_js[++i];
            if (c == 'u' && i + 4 < tl_ju) {
                uint32_t u = 0;
                for (int k = 0; k < 4; k++) {
                    int h = tl_low((uint8_t)tl_js[++i]);
                    u = u * 16 + (uint32_t)(tl_digit(h) ? h - '0' : h >= 'a' && h <= 'f' ? h - 'a' + 10 : 0);
                }
                n += tk_put_roman(s + n, u) ;
                continue;
            }
            c = c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\n' : c == 'b' || c == 'f' ? ' ' : c;
        }
        s[n++] = (char)c;
    }
    s[n] = 0;
    out->s->n = n;
    tl_ju++;
    return true;
}
static bool tl_jvalue(val *out, int deep)
{
    int c = tl_jskip();
    *out = (val){ .t = T_NOTHING };
    if (deep > 60)
        return false;
    if (c == '"')
        return tl_jtext(out);
    if (c == '[' || c == '{') {
        int close = c == '[' ? ']' : '}';
        *out = tl_newlist();
        tl_ju++;
        if (tl_jskip() == close) {
            tl_ju++;
            return out->t;
        }
        for (;;) {
            val k = { .t = T_NOTHING }, v;
            if (close == '}') {
                if (tl_jskip() != '"' || !tl_jtext(&k))
                    return false;
                if (tl_jskip() != ':') {
                    tl_drop(&k);
                    return false;
                }
                tl_ju++;
            }
            bool ok = tl_jvalue(&v, deep + 1) && (k.t ? tl_put(*out, k.s->s, k.s->n, v) : tl_push(*out, v));
            tl_drop(&k);
            if (!ok)
                return false;
            c = tl_jskip();
            tl_ju++;
            if (c == close)
                return true;
            if (c != ',')
                return false;
        }
    }
    int from = tl_ju;
    while (tl_ju < tl_jn && (tl_letter((uint8_t)tl_js[tl_ju]) || tl_digit(tl_js[tl_ju]) || tl_js[tl_ju] == '-' || tl_js[tl_ju] == '+' || tl_js[tl_ju] == '.'))
        tl_ju++;
    const char *s = tl_js + from;
    int n = tl_ju - from;
    if (tl_is(s, n, "true") || tl_is(s, n, "false")) {
        *out = tl_bool(n == 4);
        return true;
    }
    return tl_is(s, n, "null") || tl_parsenum(s, n, out);
}
bool tl_fromjson(const char *s, int n, val *out)
{
    tl_js = s;
    tl_jn = n;
    tl_ju = 0;
    bool ok = tl_jvalue(out, 0) && !tl_jskip();
    if (!ok)
        tl_drop(out);
    return ok;
}
