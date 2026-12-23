#pragma once
/*
 * Ledger's sheet (0.94; original code; docs/TALLY.md): cells, exact decimal
 * numbers, formulas, recalculation, undo and files. No drawing and no
 * system calls, so tests/host/test_ledger.c runs it on another computer.
 *
 * A number is a whole count of millionths in 64 bits: 0.1 + 0.2 is 0.3,
 * and the largest is 9,223,372,036,854. Everything is checked for
 * overflow. Results are rounded to the nearest, halves away from zero.
 */
enum { TL_COLS = 26, TL_ROWS = 500, TL_CELLS = TL_COLS * TL_ROWS, TL_ONE = 1000000, TL_ENTRY = 119, TL_TEXT = 168, TL_RES = 64 };
enum { TV_NONE, TV_NUM, TV_BOOL, TV_TEXT, TV_ERR };
enum { TE_DIV = 1, TE_VALUE, TE_REF, TE_NAME, TE_NUM, TE_LOOP, TE_NA, TE_FORM, TE_COUNT };
static const char *const tl_errors[TE_COUNT] = { "", "#DIV/0!", "#VALUE!", "#REF!", "#NAME?", "#NUM!", "#LOOP!", "#N/A", "#ERROR!" };
/* how a cell looks: bits 0-2 the kind of number, 3 bold, 4-5 where it goes, 6-8 its colour */
enum { TF_PLAIN, TF_WHOLE, TF_TWO, TF_POUND, TF_DOLLAR, TF_EURO, TF_PERCENT, TF_NUMBERS = 7, TF_BOLD = 8, TF_LEFT = 16, TF_MIDDLE = 32, TF_RIGHT = 48,
       TF_SIDE = 48, TF_FILL = 7 << 6 };

struct tl_val { int kind; int64_t n; char s[TL_RES]; };      /* n: millionths, or which error */
struct tl_cell { char text[TL_TEXT]; char res[TL_RES]; int64_t n; uint8_t kind, state; uint16_t look; };
struct tl_chart { int kind, c0, r0, c1, r1; };               /* kind 0: none, 1 bars, 2 lines, 3 a pie */
static struct tl_cell tl_cell[TL_CELLS];
static int tl_wide[TL_COLS];
static struct tl_chart tl_chart;
#define TL_AT(c, r) ((r) * TL_COLS + (c))

static bool tl_digit(char c) { return c >= '0' && c <= '9'; }
static bool tl_alpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
static char tl_up(char c) { return c >= 'a' && c <= 'z' ? (char)(c - 32) : c; }
static int tl_cmp(const char *a, const char *b)         /* capitals and small letters the same */
{
    while (*a && tl_up(*a) == tl_up(*b))
        a++, b++;
    return (uint8_t)tl_up(*a) - (uint8_t)tl_up(*b);
}
static void tl_copy(char *to, const char *s, int cap)
{
    int i = 0;
    for (; s[i] && i < cap - 1; i++)
        to[i] = s[i];
    to[i] = 0;
}

/* ---- numbers ---- */
static bool tl_add(int64_t a, int64_t b, int64_t *r) { return !__builtin_add_overflow(a, b, r) && *r != INT64_MIN; }
static bool tl_muldiv(int64_t a, int64_t b, int64_t d, int64_t *r)     /* a * b / d, rounded */
{
    bool neg = ((a < 0) != (b < 0)) != (d < 0);
    uint64_t ua = (uint64_t)(a < 0 ? -a : a), ub = (uint64_t)(b < 0 ? -b : b), ud = (uint64_t)(d < 0 ? -d : d);
    unsigned __int128 p = (unsigned __int128)ua * ub;
    uint64_t rem = (uint64_t)(p >> 64), lo = (uint64_t)p, q = 0;
    if (!ud || rem >= ud)
        return false;
    for (int i = 0; i < 64; i++) {      /* rem < ud < 2^63, so nothing is lost */
        rem = rem << 1 | lo >> 63;
        lo <<= 1;
        q <<= 1;
        if (rem >= ud)
            rem -= ud, q |= 1;
    }
    if (rem >= ud - rem)
        q++;
    if (q > INT64_MAX)
        return false;
    *r = neg ? -(int64_t)q : (int64_t)q;
    return true;
}
static int64_t tl_floor(int64_t n, int64_t to) { int64_t m = n % to; return m < 0 ? n - m - to : n - m; }     /* no overflow: |n| < 2^63 - to is asked */
static bool tl_root(int64_t n, int64_t *r)
{
    if (n < 0)
        return false;
    unsigned __int128 v = (unsigned __int128)(uint64_t)n * TL_ONE;
    uint64_t lo = 0, hi = 4000000000000ull;
    while (lo < hi) {                   /* the largest whose square is no more than v */
        uint64_t m = (lo + hi + 1) / 2;
        if ((unsigned __int128)m * m <= v)
            lo = m;
        else
            hi = m - 1;
    }
    if (v - (unsigned __int128)lo * lo > lo)
        lo++;
    *r = (int64_t)lo;
    return true;
}
static bool tl_power(int64_t a, int64_t b, int64_t *r)
{
    if (b == TL_ONE / 2)
        return tl_root(a, r);
    if (b % TL_ONE || b > 1000 * (int64_t)TL_ONE || b < -1000 * (int64_t)TL_ONE)
        return false;
    int e = (int)(b / TL_ONE);
    int64_t v = TL_ONE;
    for (int i = 0; i < (e < 0 ? -e : e); i++)
        if (!tl_muldiv(v, a, TL_ONE, &v))
            return false;
    return e < 0 ? tl_muldiv(TL_ONE, TL_ONE, v, r) : (*r = v, true);
}

/* A number as people write them: "1,234.50", "-3", ".5", "12%", "\xa3 5".
 * *kind: the look it asks for (TF_PLAIN: none). */
static bool tl_number(const char *s, int64_t *out, int *look)
{
    bool neg = false, any = false, close = false;
    uint64_t v = 0;
    int places = -1, group = -1;
    *look = TF_PLAIN;
    while (*s == ' ')
        s++;
    if (*s == '(')
        close = neg = true, s++;
    if (*s == '-' || *s == '+')
        neg ^= *s++ == '-';
    if (*s == '$' || *s == (char)0xa3 || *s == (char)0xdb)
        *look = *s == '$' ? TF_DOLLAR : *s == (char)0xa3 ? TF_POUND : TF_EURO, s++;
    while (*s == ' ')
        s++;
    if (*s == '-')
        neg = !neg, s++;
    for (;; s++) {
        if (tl_digit(*s)) {
            any = true;
            if (places >= 6) {
                if (places++ == 6 && *s >= '5')
                    v++;
                continue;
            }
            if (__builtin_mul_overflow(v, 10ull, &v) || __builtin_add_overflow(v, (uint64_t)(*s - '0'), &v))
                return false;
            places += places >= 0;
            group += group >= 0 && places < 0;
        } else if (*s == '.' && places < 0) {
            if (group >= 0 && group != 3)
                return false;
            places = 0;
        } else if (*s == ',' && places < 0 && any && (group < 0 || group == 3)) {
            group = 0;
        } else {
            break;
        }
    }
    if (!any || (group >= 0 && group != 3))
        return false;
    for (places = MAX(places, 0); places < 6; places++)
        if (__builtin_mul_overflow(v, 10ull, &v))
            return false;
    while (*s == ' ')
        s++;
    if (*s == '%') {
        v = (v + 50) / 100;
        *look = TF_PERCENT;
        s++;
    }
    if (close && *s++ != ')')
        return false;
    while (*s == ' ')
        s++;
    if (*s || v > INT64_MAX)
        return false;
    *out = neg ? -(int64_t)v : (int64_t)v;
    return true;
}

static void tl_show_number(int64_t n, int look, char *out)      /* up to 32 characters */
{
    char t[32];
    int k = 0, places = look == TF_PLAIN || look == TF_PERCENT ? 6 : look == TF_WHOLE ? 0 : 2, o = 0;
    uint64_t v = (uint64_t)(n < 0 ? -n : n), step = 1;
    if (look == TF_PERCENT)
        places = 4;                     /* of the number; two fewer of the percentage */
    for (int i = places; i < 6; i++)
        step *= 10;
    v = (v + step / 2) / step;
    if (look == TF_PERCENT)
        places = 2;
    bool commas = look != TF_PLAIN && look != TF_PERCENT, zeros = commas;
    uint64_t whole = v, part = 0, unit = 1;
    for (int i = 0; i < places; i++)
        unit *= 10;
    whole = v / unit, part = v % unit;
    if (n < 0 && v)
        out[o++] = '-';
    if (look == TF_POUND || look == TF_DOLLAR || look == TF_EURO)
        out[o++] = look == TF_POUND ? (char)0xa3 : look == TF_DOLLAR ? '$' : (char)0xdb;
    do {
        if (commas && k % 4 == 3)
            t[k++] = ',';
        t[k++] = (char)('0' + whole % 10);
        whole /= 10;
    } while (whole);
    while (k)
        out[o++] = t[--k];
    if (places && (part || zeros)) {
        out[o++] = '.';
        for (uint64_t u = unit / 10; u && (part || zeros); u /= 10) {
            out[o++] = (char)('0' + part / u);
            part %= u;
        }
    }
    if (look == TF_PERCENT)
        out[o++] = '%';
    out[o] = 0;
}

static void tl_show_val(const struct tl_val *v, int look, char *out)    /* TL_RES */
{
    if (v->kind == TV_NUM)
        tl_show_number(v->n, look & 7, out);
    else
        tl_copy(out, v->kind == TV_BOOL ? (v->n ? "TRUE" : "FALSE") : v->kind == TV_TEXT ? v->s : v->kind == TV_ERR ? tl_errors[v->n] : "", TL_RES);
}

/* ---- names of cells ---- */
/* A cell's name at s ("B7", "$b$7"): how long, or 0. */
struct tl_ref { int c, r; bool ac, ar; };
static int tl_ref(const char *s, struct tl_ref *f)
{
    const char *p = s;
    f->ac = *p == '$';
    p += f->ac;
    if (!tl_alpha(*p))
        return 0;
    f->c = tl_up(*p++) - 'A';
    f->ar = *p == '$';
    p += f->ar;
    if (!tl_digit(*p) || *p == '0')
        return 0;
    f->r = 0;
    while (tl_digit(*p) && f->r < 100000)
        f->r = f->r * 10 + *p++ - '0';
    f->r--;
    if (tl_alpha(*p) || tl_digit(*p) || *p == '(' || *p == '_')
        return 0;
    return (int)(p - s);
}
static int tl_name(char *o, int c, int r)
{
    int n = 0, k = 0;
    char t[8];
    o[n++] = (char)('A' + c);
    for (r++; r; r /= 10)
        t[k++] = (char)('0' + r % 10);
    while (k)
        o[n++] = t[--k];
    o[n] = 0;
    return n;
}

/* ---- formulas ----
 * Read and worked out in one go. A cell not worked out yet is noted in
 * tl_wait and the answer is thrown away: see tl_recalc. */
static const char *tl_p;
static int tl_deep, tl_err;
static bool tl_mute;                    /* reading only: the other side of an IF */
static int tl_wait[4 * TL_CELLS], tl_nwait;     /* cells to work out, the last first */
static bool tl_missed, tl_loop;
static int64_t tl_list[TL_CELLS * 2];           /* MEDIAN's numbers */
static int tl_nlist;

static void tl_expr(struct tl_val *v);
static void tl_set(struct tl_val *v, int kind, int64_t n) { v->kind = kind; v->n = n; v->s[0] = 0; }
static void tl_fail(struct tl_val *v, int e) { tl_set(v, TV_ERR, e); }
static void tl_space(void) { while (*tl_p == ' ') tl_p++; }
static bool tl_eat(char c)
{
    tl_space();
    if (*tl_p != c)
        return false;
    tl_p++;
    return true;
}
static void tl_need(char c)
{
    if (!tl_eat(c) && !tl_err)
        tl_err = TE_FORM;
}

static void tl_get(int c, int r, struct tl_val *v)
{
    tl_set(v, TV_NONE, 0);
    if (tl_mute)
        return;
    if (c < 0 || c >= TL_COLS || r < 0 || r >= TL_ROWS) {
        tl_fail(v, TE_REF);
        return;
    }
    struct tl_cell *q = &tl_cell[TL_AT(c, r)];
    if (q->state != 2) {
        if (q->state == 1)
            tl_loop = true;
        else if (!tl_missed || tl_nwait < 3 * TL_CELLS)      /* room is kept for one more at every step down */
            tl_wait[tl_nwait++] = TL_AT(c, r);
        tl_missed = true;
        return;
    }
    v->kind = q->kind;
    v->n = q->n;
    if (q->kind == TV_TEXT)
        tl_copy(v->s, q->text[0] == '=' ? q->res : q->text + (q->text[0] == '\''), TL_RES);
}

/* As a number: a blank is 0, words are an error. */
static bool tl_num(struct tl_val *v)
{
    int look;
    if (v->kind == TV_NONE || v->kind == TV_BOOL)
        v->kind = TV_NUM;
    else if (v->kind == TV_TEXT && !tl_number(v->s, &v->n, &look))
        tl_fail(v, TE_VALUE);
    else if (v->kind == TV_TEXT)
        v->kind = TV_NUM;
    return v->kind == TV_NUM;
}
static int tl_order(const struct tl_val *a, const struct tl_val *b)    /* numbers before words */
{
    bool ta = a->kind == TV_TEXT, tb = b->kind == TV_TEXT;
    if (ta != tb) {                     /* a blank is as good as "" */
        if ((ta && !a->s[0] && b->kind == TV_NONE) || (tb && !b->s[0] && a->kind == TV_NONE))
            return 0;
        return ta ? 1 : -1;
    }
    return ta ? tl_cmp(a->s, b->s) : a->n < b->n ? -1 : a->n > b->n;
}

/* An argument that is a block of cells: "A1:B9" or "A1". */
static bool tl_block(int *b)
{
    struct tl_ref f, g;
    const char *was = tl_p;
    tl_space();
    int n = tl_ref(tl_p, &f);
    if (n) {
        tl_p += n;
        g = f;
        if (tl_eat(':')) {
            tl_space();
            if ((n = tl_ref(tl_p, &g)) != 0)
                tl_p += n;
        }
        tl_space();
        if (n && (*tl_p == ',' || *tl_p == ')')) {
            b[0] = MIN(f.c, g.c), b[1] = MIN(f.r, g.r), b[2] = MAX(f.c, g.c), b[3] = MAX(f.r, g.r);
            if (b[3] < TL_ROWS)
                return true;
            if (!tl_err)
                tl_err = TE_REF;
            return b[3] = MIN(b[3], TL_ROWS - 1), true;
        }
    }
    tl_p = was;
    return false;
}

/* Does v pass a test such as ">5", "<>done" or "cake"? */
static bool tl_passes(const struct tl_val *v, const struct tl_val *test)
{
    struct tl_val t = *test;
    int want = 0;                       /* 0 =, 1 <>, 2 <, 3 <=, 4 >, 5 >= */
    if (t.kind == TV_TEXT) {
        const char *s = t.s;
        int look;
        if (*s == '<' || *s == '>' || *s == '=') {
            want = *s == '=' ? 0 : *s == '<' ? 2 : 4;
            if (*s++ != '=' && (*s == '=' || (*s == '>' && want == 2)))
                want = *s++ == '>' ? 1 : want + 1;
        }
        char rest[TL_RES];
        tl_copy(rest, s, sizeof rest);
        if (tl_number(rest, &t.n, &look))
            t.kind = TV_NUM;
        else
            tl_copy(t.s, rest, sizeof t.s);
    }
    if (v->kind == TV_ERR)
        return false;
    bool same_sort = (v->kind == TV_TEXT) == (t.kind == TV_TEXT) && (v->kind != TV_NONE || (t.kind == TV_TEXT && !t.s[0]));
    if (v->kind == TV_NONE && t.kind == TV_TEXT && !t.s[0])
        return want == 0 || want == 3 || want == 5;
    if (!same_sort)
        return want == 1;
    int o = tl_order(v, &t);
    return want == 0 ? o == 0 : want == 1 ? o != 0 : want == 2 ? o < 0 : want == 3 ? o <= 0 : want == 4 ? o > 0 : o >= 0;
}

enum { FN_SUM, FN_AVERAGE, FN_MIN, FN_MAX, FN_COUNT, FN_MEDIAN, FN_AND, FN_OR, FN_LISTS, FN_IF, FN_NOT, FN_ROUND, FN_ABS, FN_INT, FN_MOD, FN_SQRT,
       FN_SUMIF, FN_COUNTIF, FN_LOOKUP, FN_LEN, FN_UPPER, FN_LOWER, FN_LEFT, FN_RIGHT, FN_PI, FN_TRUE, FN_FALSE, FN_IFERROR, FN_COUNT_ };
static const char *const tl_fn[FN_COUNT_] = { "SUM", "AVERAGE", "MIN", "MAX", "COUNT", "MEDIAN", "AND", "OR", "", "IF", "NOT", "ROUND", "ABS", "INT", "MOD",
    "SQRT", "SUMIF", "COUNTIF", "LOOKUP", "LEN", "UPPER", "LOWER", "LEFT", "RIGHT", "PI", "TRUE", "FALSE", "IFERROR" };

static void tl_over_list(int fn, struct tl_val *v)      /* SUM and its friends: any number of blocks and values */
{
    int64_t sum = 0, lo = 0, hi = 0, n = 0;
    int from = tl_nlist, bad = 0;
    bool all = true, any = false;
    struct tl_val a;
    do {
        int b[4];
        bool block = tl_block(b);
        if (!block) {
            tl_expr(&a);
            if (a.kind != TV_NONE && a.kind != TV_ERR)
                tl_num(&a);
            b[0] = b[1] = b[2] = b[3] = 0;
        }
        if (tl_mute || tl_err)
            continue;
        for (int r = b[1]; r <= b[3]; r++)
            for (int c = b[0]; c <= b[2]; c++) {
                if (block)
                    tl_get(c, r, &a);
                if (a.kind == TV_ERR && !bad && fn != FN_COUNT)
                    bad = (int)a.n;
                if (a.kind != TV_NUM && a.kind != TV_BOOL)
                    continue;           /* words and blanks are passed over */
                if (!tl_add(sum, a.n, &sum) && !bad && (fn == FN_SUM || fn == FN_AVERAGE))
                    bad = TE_NUM;
                lo = n ? MIN(lo, a.n) : a.n;
                hi = n ? MAX(hi, a.n) : a.n;
                all &= a.n != 0, any |= a.n != 0;
                n++;
                if (fn == FN_MEDIAN && tl_nlist < TL_CELLS * 2)
                    tl_list[tl_nlist++] = a.n;
            }
    } while (tl_eat(','));
    if (bad) {
        tl_fail(v, bad);
    } else if (fn == FN_AND || fn == FN_OR) {
        tl_set(v, TV_BOOL, (fn == FN_AND ? all : any) ? TL_ONE : 0);
    } else if (fn == FN_COUNT) {
        tl_set(v, TV_NUM, n * TL_ONE);
    } else if (fn == FN_AVERAGE || (fn == FN_MEDIAN && !n)) {
        tl_set(v, TV_NUM, 0);
        if (!n)
            tl_fail(v, TE_DIV);
        else
            tl_muldiv(sum, 1, n, &v->n);
    } else if (fn == FN_MEDIAN) {
        int64_t *l = tl_list + from;
        int k = tl_nlist - from;
        for (int gap = k / 2; gap; gap /= 2)            /* Shell's sort */
            for (int i = gap; i < k; i++) {
                int64_t x = l[i];
                int j = i;
                for (; j >= gap && l[j - gap] > x; j -= gap)
                    l[j] = l[j - gap];
                l[j] = x;
            }
        int64_t m = l[k / 2], o = l[(k - 1) / 2];
        tl_set(v, TV_NUM, o == m ? m : 0);
        if (o != m && (!tl_add(o, m, &sum) || !tl_muldiv(sum, 1, 2, &v->n)))
            tl_fail(v, TE_NUM);
    } else {
        tl_set(v, TV_NUM, fn == FN_SUM ? sum : fn == FN_MIN ? lo : hi);
    }
    tl_nlist = from;
}

static void tl_call(int fn, struct tl_val *v)           /* after the "(", up to the ")" */
{
    struct tl_val a, b;
    int bl[4], to[4];
    tl_set(v, TV_NONE, 0);
    if (fn < FN_LISTS) {
        tl_over_list(fn, v);
        return;
    }
    switch (fn) {
    case FN_PI:
        tl_set(v, TV_NUM, 3141593);
        return;
    case FN_TRUE:
    case FN_FALSE:
        tl_set(v, TV_BOOL, fn == FN_TRUE ? TL_ONE : 0);
        return;
    case FN_IF: {
        bool was = tl_mute, missed = tl_missed;
        tl_missed = false;
        tl_expr(&a);
        bool known = !tl_missed;        /* else wait for it before looking at either side */
        tl_missed |= missed;
        if (a.kind != TV_ERR)
            tl_num(&a);
        bool ok = known && a.kind == TV_NUM;
        tl_need(',');
        tl_mute = was || !ok || !a.n;
        tl_expr(v);
        tl_mute = was || !ok || a.n;
        if (tl_eat(','))
            tl_expr(&b);
        else
            tl_set(&b, TV_BOOL, 0);
        tl_mute = was;
        if (a.kind == TV_ERR)
            *v = a;
        else if (!a.n)
            *v = b;
        return;
    }
    case FN_IFERROR:
        tl_expr(v);
        tl_need(',');
        tl_expr(&b);
        if (v->kind == TV_ERR)
            *v = b;
        return;
    case FN_SUMIF:
    case FN_COUNTIF:
    case FN_LOOKUP: {
        if (fn == FN_LOOKUP) {
            tl_expr(&a);
            tl_need(',');
        }
        if (!tl_block(bl)) {
            tl_err = tl_err ? tl_err : TE_FORM;
            return;
        }
        if (fn != FN_LOOKUP) {
            tl_need(',');
            tl_expr(&a);
        }
        memcpy(to, bl, sizeof to);
        if (fn == FN_LOOKUP ? (tl_need(','), true) : fn == FN_SUMIF && tl_eat(','))
            if (!tl_block(to)) {
                tl_err = tl_err ? tl_err : TE_FORM;
                return;
            }
        if (a.kind == TV_ERR) {
            *v = a;
            return;
        }
        tl_set(v, TV_NUM, 0);
        if (tl_mute || tl_err)
            return;
        for (int r = bl[1]; r <= bl[3]; r++)
            for (int c = bl[0]; c <= bl[2]; c++) {
                tl_get(c, r, &b);
                if (fn == FN_LOOKUP ? b.kind == TV_ERR || b.kind == TV_NONE || tl_order(&a, &b) : !tl_passes(&b, &a))
                    continue;
                if (fn == FN_COUNTIF) {
                    v->n += TL_ONE;
                    continue;
                }
                tl_get(to[0] + c - bl[0], to[1] + r - bl[1], &b);
                if (fn == FN_LOOKUP) {
                    *v = b;
                    return;
                }
                if (b.kind == TV_ERR) {
                    *v = b;
                    return;
                }
                if ((b.kind == TV_NUM || b.kind == TV_BOOL) && !tl_add(v->n, b.n, &v->n)) {
                    tl_fail(v, TE_NUM);
                    return;
                }
            }
        if (fn == FN_LOOKUP)
            tl_fail(v, TE_NA);
        return;
    }
    }
    /* the rest: one value, perhaps with a number after it */
    tl_expr(&a);
    tl_set(&b, TV_NONE, 0);
    bool two = (fn == FN_ROUND || fn == FN_MOD || fn == FN_LEFT || fn == FN_RIGHT) && tl_eat(',');
    if (two)
        tl_expr(&b);
    else if (fn == FN_MOD)
        tl_need(',');
    if (a.kind == TV_ERR) {
        *v = a;
        return;
    }
    if (b.kind == TV_ERR || (two && !tl_num(&b))) {
        *v = b;
        return;
    }
    if (fn >= FN_LEN && fn <= FN_RIGHT) {
        char t[TL_RES];
        tl_show_val(&a, TF_PLAIN, t);
        int n = (int)strlen(t), k = two ? (int)MIN(MAX(b.n / TL_ONE, 0), TL_RES) : 1;
        if (fn == FN_LEN) {
            tl_set(v, TV_NUM, (int64_t)n * TL_ONE);
            return;
        }
        tl_set(v, TV_TEXT, 0);
        tl_copy(v->s, fn == FN_RIGHT ? t + MAX(n - k, 0) : t, fn == FN_LEFT ? MIN(k + 1, TL_RES) : TL_RES);
        for (char *p = v->s; fn != FN_LEFT && fn != FN_RIGHT && *p; p++)
            *p = fn == FN_UPPER ? tl_up(*p) : *p >= 'A' && *p <= 'Z' ? (char)(*p + 32) : *p;
        return;
    }
    if (!tl_num(&a)) {
        *v = a;
        return;
    }
    tl_set(v, TV_NUM, a.n);
    bool ok = true;
    switch (fn) {
    case FN_NOT: tl_set(v, TV_BOOL, a.n ? 0 : TL_ONE); break;
    case FN_ABS: v->n = a.n < 0 ? -a.n : a.n; break;
    case FN_INT:
        if ((ok = a.n > INT64_MIN + 2 * (int64_t)TL_ONE))
            v->n = tl_floor(a.n, TL_ONE);
        break;
    case FN_SQRT: ok = tl_root(a.n, &v->n); break;
    case FN_MOD: {
        if (!b.n) {
            tl_fail(v, TE_DIV);
            return;
        }
        int64_t m = a.n % b.n;
        v->n = m && (m < 0) != (b.n < 0) ? m + b.n : m;
        break;
    }
    case FN_ROUND: {
        int places = (int)MIN(MAX(b.n / TL_ONE, -12), 6);
        int64_t unit = 1, q = 0;
        for (int i = places; i < 6; i++)
            unit *= 10;
        ok = tl_muldiv(a.n, 1, unit, &q) && !__builtin_mul_overflow(q, unit, &v->n);
        break;
    }
    }
    if (!ok)
        tl_fail(v, TE_NUM);
}

static void tl_atom(struct tl_val *v)
{
    tl_set(v, TV_NONE, 0);
    tl_space();
    if (tl_err)
        return;
    if (tl_eat('(')) {
        tl_expr(v);
        tl_need(')');
        if (v->kind == TV_NONE)
            v->kind = TV_NUM;
        return;
    }
    if (*tl_p == '"') {
        int n = 0;
        tl_p++;
        while (*tl_p && (*tl_p != '"' || tl_p[1] == '"')) {     /* "" for a " */
            tl_p += *tl_p == '"';
            if (n < TL_RES - 1)
                v->s[n++] = *tl_p;
            tl_p++;
        }
        v->s[n] = 0;
        v->kind = TV_TEXT;
        if (*tl_p++ != '"')
            tl_p--, tl_err = TE_FORM;
        return;
    }
    if (*tl_p == '#') {                 /* a mistake that was here before: "#REF!" */
        for (int e = 1; e < TE_COUNT; e++) {
            int n = (int)strlen(tl_errors[e]);
            if (!memcmp(tl_p, tl_errors[e], strlen(tl_p) < (size_t)n ? strlen(tl_p) + 1 : (size_t)n)) {
                tl_p += n;
                tl_fail(v, e);
                return;
            }
        }
    }
    if (tl_digit(*tl_p) || *tl_p == '.') {
        char t[40];
        int n = 0, look;
        while ((tl_digit(*tl_p) || *tl_p == '.') && n < 39)
            t[n++] = *tl_p++;
        t[n] = 0;
        v->kind = TV_NUM;
        if (!tl_number(t, &v->n, &look))
            tl_fail(v, TE_NUM);
        return;
    }
    struct tl_ref f;
    int n = tl_ref(tl_p, &f);
    if (n) {
        tl_p += n;
        tl_get(f.c, f.r, v);
        tl_space();
        if (*tl_p == ':')               /* a block where one value is wanted */
            tl_err = TE_VALUE;
        return;
    }
    if (tl_alpha(*tl_p)) {
        char name[12];
        int k = 0, fn = 0;
        while (tl_alpha(*tl_p) || tl_digit(*tl_p) || *tl_p == '_') {
            if (k < 11)
                name[k++] = tl_up(*tl_p);
            tl_p++;
        }
        name[k] = 0;
        while (fn < FN_COUNT_ && (fn == FN_LISTS || tl_cmp(name, tl_fn[fn])))
            fn++;
        if (fn == FN_COUNT_) {
            tl_err = TE_NAME;
            return;
        }
        if (fn == FN_TRUE || fn == FN_FALSE || fn == FN_PI) {
            tl_call(fn, v);
            if (tl_eat('('))
                tl_need(')');
            return;
        }
        tl_need('(');
        if (!tl_err)
            tl_call(fn, v);
        tl_need(')');
        return;
    }
    tl_err = TE_FORM;
}

static void tl_unary(struct tl_val *v);
static void tl_raised(struct tl_val *v)
{
    tl_atom(v);
    for (;;) {
        struct tl_val b;
        if (tl_eat('%')) {
            if (v->kind != TV_ERR && tl_num(v) && !tl_muldiv(v->n, 1, 100, &v->n))
                tl_fail(v, TE_NUM);
        } else if (tl_eat('^')) {
            tl_unary(&b);
            if (v->kind == TV_ERR || !tl_num(v))
                continue;
            if (b.kind == TV_ERR || !tl_num(&b))
                *v = b;
            else if (!v->n && b.n < 0)
                tl_fail(v, TE_DIV);
            else if (!tl_power(v->n, b.n, &v->n))
                tl_fail(v, TE_NUM);
        } else {
            return;
        }
    }
}
static void tl_unary(struct tl_val *v)
{
    int neg = 0;
    bool sign = false;
    for (;; tl_p++) {
        tl_space();
        if (*tl_p != '-' && *tl_p != '+')
            break;
        neg ^= *tl_p == '-', sign = true;
    }
    tl_raised(v);
    if (sign && v->kind != TV_ERR && tl_num(v) && neg)
        v->n = -v->n;
}
static void tl_product(struct tl_val *v)
{
    tl_unary(v);
    for (;;) {
        struct tl_val b;
        bool times = tl_eat('*');
        if (!times && !tl_eat('/'))
            return;
        tl_unary(&b);
        if (v->kind == TV_ERR || !tl_num(v))
            continue;
        if (b.kind == TV_ERR || !tl_num(&b))
            *v = b;
        else if (!times && !b.n)
            tl_fail(v, TE_DIV);
        else if (!(times ? tl_muldiv(v->n, b.n, TL_ONE, &v->n) : tl_muldiv(v->n, TL_ONE, b.n, &v->n)))
            tl_fail(v, TE_NUM);
    }
}
static void tl_total(struct tl_val *v)
{
    tl_product(v);
    for (;;) {
        struct tl_val b;
        bool plus = tl_eat('+');
        if (!plus && !tl_eat('-'))
            return;
        tl_product(&b);
        if (v->kind == TV_ERR || !tl_num(v))
            continue;
        if (b.kind == TV_ERR || !tl_num(&b))
            *v = b;
        else if (!tl_add(v->n, plus ? b.n : -b.n, &v->n))
            tl_fail(v, TE_NUM);
    }
}
static void tl_joined(struct tl_val *v)
{
    tl_total(v);
    while (tl_eat('&')) {
        struct tl_val b;
        char s[TL_RES], t[TL_RES];
        tl_total(&b);
        if (v->kind == TV_ERR)
            continue;
        if (b.kind == TV_ERR) {
            *v = b;
            continue;
        }
        tl_show_val(v, TF_PLAIN, s);
        tl_show_val(&b, TF_PLAIN, t);
        tl_set(v, TV_TEXT, 0);
        tl_copy(v->s, s, TL_RES);
        int n = (int)strlen(s);
        tl_copy(v->s + n, t, TL_RES - n);
    }
}
static void tl_expr(struct tl_val *v)
{
    if (++tl_deep > 40) {               /* brackets in brackets in... */
        tl_err = tl_err ? tl_err : TE_FORM;
        tl_set(v, TV_NONE, 0);
        tl_deep--;
        return;
    }
    tl_joined(v);
    for (;;) {
        struct tl_val b;
        tl_space();
        char c = *tl_p, d = c ? tl_p[1] : 0;
        if (tl_err || (c != '=' && c != '<' && c != '>'))
            break;
        bool two = c != '=' && (d == '=' || (c == '<' && d == '>'));
        tl_p += two ? 2 : 1;
        tl_joined(&b);
        if (v->kind == TV_ERR)
            continue;
        if (b.kind == TV_ERR) {
            *v = b;
            continue;
        }
        int o = tl_order(v, &b);
        bool yes = c == '=' ? !o : two && d == '>' ? o != 0 : c == '<' ? o < 0 || (two && !o) : o > 0 || (two && !o);
        tl_set(v, TV_BOOL, yes ? TL_ONE : 0);
    }
    tl_deep--;
}

/* ---- working everything out ----
 * From a stack of cells: one that needs others stays there until they,
 * put on top of it, are done. So a chain of any length needs no more of
 * the program's own stack, and a cell met again below itself is a loop. */
static void tl_recalc(void)
{
    for (int i = 0; i < TL_CELLS; i++) {
        struct tl_cell *q = &tl_cell[i];
        int look;
        q->state = 2;
        q->n = 0;
        if (!q->text[0])
            q->kind = TV_NONE;
        else if (q->text[0] == '=')
            q->state = 0;
        else
            q->kind = q->text[0] != '\'' && tl_number(q->text, &q->n, &look) ? TV_NUM : TV_TEXT;
    }
    for (int i = 0; i < TL_CELLS; i++) {
        if (tl_cell[i].state == 2)
            continue;
        tl_nwait = 0;
        tl_wait[tl_nwait++] = i;
        while (tl_nwait) {
            int at = tl_wait[tl_nwait - 1];
            struct tl_cell *q = &tl_cell[at];
            if (q->state == 2) {
                tl_nwait--;
                continue;
            }
            q->state = 1;
            struct tl_val v;
            tl_p = q->text + 1;
            tl_deep = tl_err = tl_nlist = 0;
            tl_mute = tl_missed = tl_loop = false;
            tl_expr(&v);
            tl_space();
            if (!tl_err && *tl_p)
                tl_err = TE_FORM;
            if (tl_missed && !tl_err && !tl_loop)
                continue;
            if (tl_loop)
                tl_fail(&v, TE_LOOP);
            if (tl_err)
                tl_fail(&v, tl_err);
            q->state = 2;
            q->kind = (uint8_t)(v.kind == TV_NONE ? TV_NUM : v.kind);
            q->n = v.n;
            tl_copy(q->res, v.s, TL_RES);
        }
    }
}

/* What a cell shows. */
static void tl_shown(int c, int r, char *out, int cap)
{
    const struct tl_cell *q = &tl_cell[TL_AT(c, r)];
    if (q->kind == TV_TEXT && q->text[0] != '=') {
        tl_copy(out, q->text + (q->text[0] == '\''), cap);
        return;
    }
    struct tl_val v = { .kind = q->kind, .n = q->n };
    char t[TL_RES];
    tl_copy(v.s, q->kind == TV_TEXT ? q->res : "", TL_RES);
    tl_show_val(&v, q->look, t);
    tl_copy(out, t, cap);
}

/* ---- changing cells ---- */
static void tl_type(int c, int r, const char *s)        /* as typed: "\xa3" and "%" choose a look, too */
{
    struct tl_cell *q = &tl_cell[TL_AT(c, r)];
    int64_t n;
    int look;
    tl_copy(q->text, s, TL_ENTRY + 1);
    if (tl_number(q->text, &n, &look) && look != TF_PLAIN && (q->look & 7) == TF_PLAIN)
        q->look = (uint16_t)(q->look | look);
}

/* A formula as it should read somewhere else, or after rows or columns
 * came or went. how: */
enum { TS_MOVE, TS_ROWS, TS_COLS };     /* moved by (a, b); at row or column a, b came (b < 0: went) */
static int tl_slide(int at, int a, int b, bool first, bool last)        /* -1: it has gone */
{
    if (b > 0)
        return at >= a ? at + b : at;
    if (at < a)
        return at;
    if (at >= a - b)
        return at + b;
    return first ? a : last ? a - 1 : -1;                               /* the end of a block draws in */
}
static void tl_shift(const char *s, char *out, int how, int a, int b)
{
    char o[TL_TEXT + 16];
    int n = 0;
    bool quoted = false;
    char before = 0;
    struct tl_ref f, g, first = { 0, 0, false, false };
    int start = -1;                     /* where a block's first name went in o */
    bool block_end = false;
    if (*s != '=') {
        tl_copy(out, s, TL_TEXT);
        return;
    }
    while (*s && n < TL_TEXT) {
        int k = !quoted && !tl_alpha(before) && !tl_digit(before) && before != '$' && before != '_' ? tl_ref(s, &f) : 0;
        if (!k) {
            quoted ^= *s == '"';
            if (*s != ':' && *s != ' ')
                block_end = false;
            before = o[n++] = *s++;
            continue;
        }
        const char *e = s + k;
        while (*e == ' ')
            e++;
        bool opens = *e == ':', gone;
        g = f;
        if (how == TS_MOVE) {
            g.c += f.ac ? 0 : a;
            g.r += f.ar ? 0 : b;
        } else if (how == TS_ROWS) {
            g.r = tl_slide(f.r, a, b, opens, block_end);
        } else {
            g.c = tl_slide(f.c, a, b, opens, block_end);
        }
        gone = g.c < 0 || g.c >= TL_COLS || g.r < 0 || g.r >= TL_ROWS || (block_end && how != TS_MOVE && (g.r < first.r || g.c < first.c));
        if (gone && block_end && start >= 0)
            n = start;                  /* no block at all */
        if (opens)
            start = n, first = g;
        if (gone) {
            for (const char *t = tl_errors[TE_REF]; *t; t++)
                o[n++] = *t;
        } else {
            char t[8];
            tl_name(t, g.c, g.r);
            if (g.ac)
                o[n++] = '$';
            o[n++] = t[0];
            if (g.ar)
                o[n++] = '$';
            for (int i = 1; t[i]; i++)
                o[n++] = t[i];
        }
        block_end = opens;
        s += k;
        before = '1';
    }
    o[n] = 0;
    tl_copy(out, n >= TL_TEXT ? "=#REF!" : o, TL_TEXT);     /* grown too long to keep */
}

/* n rows (or columns) come in at `at`, or -n go. false: that would push something off the end. */
static bool tl_insert(bool cols, int at, int n)
{
    int size = cols ? TL_COLS : TL_ROWS, across = cols ? TL_ROWS : TL_COLS;
    if (n > 0)
        for (int i = MAX(size - n, at); i < size; i++)
            for (int j = 0; j < across; j++)
                if (tl_cell[cols ? TL_AT(i, j) : TL_AT(j, i)].text[0])
                    return false;
    int step = n > 0 ? -1 : 1;
    for (int i = n > 0 ? size - 1 : at; n > 0 ? i >= at : i < size; i += step)
        for (int j = 0; j < across; j++) {
            struct tl_cell *to = &tl_cell[cols ? TL_AT(i, j) : TL_AT(j, i)];
            int from = i - n;
            if (from >= at && from < size)
                *to = tl_cell[cols ? TL_AT(from, j) : TL_AT(j, from)];
            else
                memset(to, 0, sizeof *to);
        }
    if (cols)
        for (int i = n > 0 ? size - 1 : at; n > 0 ? i >= at : i < size; i += step)
            tl_wide[i] = i - n >= at && i - n < size ? tl_wide[i - n] : 0;
    for (int i = 0; i < TL_CELLS; i++)
        if (tl_cell[i].text[0] == '=')
            tl_shift(tl_cell[i].text, tl_cell[i].text, cols ? TS_COLS : TS_ROWS, at, n);
    int *lo = cols ? &tl_chart.c0 : &tl_chart.r0, *hi = cols ? &tl_chart.c1 : &tl_chart.r1;
    *lo = tl_slide(*lo, at, n, true, false);
    *hi = MIN(tl_slide(*hi, at, n, false, true), size - 1);
    if (*hi < *lo)
        tl_chart.kind = 0;
    return true;
}

/* The rows of a block in the order of its column `by`. Blanks go last. */
static bool tl_sort(int c0, int r0, int c1, int r1, int by, bool down)
{
    static int order[TL_ROWS];
    static struct tl_cell keep[TL_ROWS];
    int n = r1 - r0 + 1;
    for (int i = 0; i < n; i++) {       /* one after another, so equal rows keep their order */
        struct tl_val v, w;
        tl_set(&v, TV_NONE, 0);
        tl_get(by, r0 + i, &v);
        int j = i;
        for (; j > 0; j--) {
            tl_get(by, r0 + order[j - 1], &w);
            int o = v.kind == TV_NONE ? 1 : w.kind == TV_NONE ? -1 : down ? tl_order(&w, &v) : tl_order(&v, &w);
            if (o >= 0)
                break;
            order[j] = order[j - 1];
        }
        order[j] = i;
    }
    bool moved = false;
    for (int c = c0; c <= c1; c++) {
        for (int i = 0; i < n; i++)
            keep[i] = tl_cell[TL_AT(c, r0 + i)];
        for (int i = 0; i < n; i++) {
            struct tl_cell *q = &tl_cell[TL_AT(c, r0 + i)];
            *q = keep[order[i]];
            tl_shift(q->text, q->text, TS_MOVE, 0, i - order[i]);
            moved |= order[i] != i;
        }
    }
    return moved;
}

/* The first row (or column) of a block into the rest of it. */
static const char *const tl_lists[4][13] = {
    { "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday" }, { "Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun" },
    { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" },
    { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" } };
static void tl_fill(int c0, int r0, int c1, int r1, bool across, bool series)
{
    int lines = across ? r1 - r0 + 1 : c1 - c0 + 1, n = across ? c1 - c0 + 1 : r1 - r0 + 1;
    for (int k = 0; k < lines; k++) {
        int dc = across, dr = !across, c = across ? c0 : c0 + k, r = across ? r0 + k : r0, look, list = -1, day = 0;
        struct tl_cell *a = &tl_cell[TL_AT(c, r)];
        int64_t x, y, step = TL_ONE;
        bool numbers = series && tl_number(a->text, &x, &look);
        int from = 1;
        if (numbers && n > 2 && tl_number(tl_cell[TL_AT(c + dc, r + dr)].text, &y, &look))
            from = tl_add(y, -x, &step) ? 2 : 1, x = y;         /* two to begin with: their step */
        for (int l = 0; series && l < 4 && list < 0; l++)
            for (int i = 0; i < 12 && tl_lists[l][i]; i++)
                if (!tl_cmp(a->text, tl_lists[l][i]))
                    list = l, day = i;
        for (int i = from; i < n; i++) {
            struct tl_cell *q = &tl_cell[TL_AT(c + dc * i, r + dr * i)];
            q->look = a->look;
            if (numbers) {
                if (!tl_add(x, step, &x))
                    break;
                tl_show_number(x, TF_PLAIN, q->text);
            } else if (list >= 0) {
                day++;
                if (day == 12 || !tl_lists[list][day])
                    day = 0;
                tl_copy(q->text, tl_lists[list][day], TL_TEXT);
            } else {
                tl_shift(a->text, q->text, TS_MOVE, dc * i, dr * i);
            }
        }
    }
}

/* ---- the whole sheet as text: files and undo ----
 * "Ledger 1", then a line for each thing: "w B 120" how wide a column is,
 * "g 1 A1 B6" the chart, "c B7 1f =B5*2" a cell, its look in hex. */
static int tl_hex(char c) { return tl_digit(c) ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; }
static int tl_number_to(char *o, int v)
{
    char t[12];
    int k = 0, n = 0;
    do
        t[k++] = (char)('0' + v % 10);
    while (v /= 10);
    while (k)
        o[n++] = t[--k];
    return n;
}
static int tl_pack(char *o, int cap)    /* its length, or -1: no room */
{
    int n = 0;
    memcpy(o, "Ledger 1\n", 9);
    n = 9;
    for (int c = 0; c < TL_COLS; c++)
        if (tl_wide[c]) {
            o[n++] = 'w', o[n++] = ' ', o[n++] = (char)('A' + c), o[n++] = ' ';
            n += tl_number_to(o + n, tl_wide[c]);
            o[n++] = '\n';
        }
    if (tl_chart.kind) {
        o[n++] = 'g', o[n++] = ' ', o[n++] = (char)('0' + tl_chart.kind), o[n++] = ' ';
        n += tl_name(o + n, tl_chart.c0, tl_chart.r0);
        o[n++] = ' ';
        n += tl_name(o + n, tl_chart.c1, tl_chart.r1);
        o[n++] = '\n';
    }
    for (int i = 0; i < TL_CELLS; i++) {
        const struct tl_cell *q = &tl_cell[i];
        if (!q->text[0] && !q->look)
            continue;
        if (n + TL_TEXT + 20 > cap)
            return -1;
        o[n++] = 'c', o[n++] = ' ';
        n += tl_name(o + n, i % TL_COLS, i / TL_COLS);
        o[n++] = ' ';
        for (int k = 8; k >= 0; k -= 4)
            o[n++] = "0123456789abcdef"[q->look >> k & 15];
        o[n++] = ' ';
        for (const char *t = q->text; *t; t++)
            o[n++] = *t;
        o[n++] = '\n';
    }
    return n;
}
static void tl_clear(void)
{
    memset(tl_cell, 0, sizeof tl_cell);
    memset(tl_wide, 0, sizeof tl_wide);
    memset(&tl_chart, 0, sizeof tl_chart);
}
static bool tl_unpack(const char *s, int n)     /* false, and nothing changed: not one of ours. Odd lines are passed over. */
{
    if (n < 9 || memcmp(s, "Ledger 1", 8) || (s[8] != '\n' && s[8] != '\r'))
        return false;
    tl_clear();
    for (int i = 9, e; i < n; i = e + 1) {
        char l[TL_TEXT + 24];
        struct tl_ref f, g;
        for (e = i; e < n && s[e] != '\n' && s[e] != '\r'; e++)
            ;
        int k = MIN(e - i, (int)sizeof l - 1), at;
        memcpy(l, s + i, (size_t)k);
        l[k] = 0;
        if (l[0] == 'w' && k > 4 && l[2] >= 'A' && l[2] <= 'Z') {
            int v = 0;
            for (const char *p = l + 4; tl_digit(*p) && v < 10000; p++)
                v = v * 10 + *p - '0';
            tl_wide[l[2] - 'A'] = MIN(MAX(v, 20), 600);
        } else if (l[0] == 'g' && k > 4 && l[2] >= '1' && l[2] <= '3' && (at = tl_ref(l + 4, &f)) != 0 && l[4 + at] == ' ' && tl_ref(l + 5 + at, &g)) {
            if (f.r <= g.r && f.c <= g.c && g.r < TL_ROWS)
                tl_chart = (struct tl_chart){ l[2] - '0', f.c, f.r, g.c, g.r };
        } else if (l[0] == 'c' && k > 4 && (at = tl_ref(l + 2, &f)) != 0 && f.r < TL_ROWS && k >= at + 6) {
            struct tl_cell *q = &tl_cell[TL_AT(f.c, f.r)];
            int look = 0;
            const char *p = l + 2 + at + 1;
            while (tl_hex(*p) >= 0)
                look = (look << 4 | tl_hex(*p++)) & 0xfff;
            q->look = (uint16_t)((look & 7) == 7 ? look & 0x1f8 : look & 0x1ff);
            if (*p == ' ')
                tl_copy(q->text, p + 1, TL_TEXT);
        }
    }
    return true;
}

/* Undo: whole sheets, packed, one after another; the oldest are let go. */
static char tl_past[3 << 20];
static int tl_from[65], tl_npast, tl_now;       /* sheet i is from tl_from[i] to tl_from[i + 1] */
static bool tl_keep(void)               /* after each change: false if there was no room */
{
    tl_npast = tl_now;
    for (;;) {
        int at = tl_from[tl_npast], n = tl_npast < 64 ? tl_pack(tl_past + at, (int)sizeof tl_past - at) : -1;
        if (n >= 0) {
            tl_from[++tl_npast] = at + n;
            tl_now = tl_npast;
            return true;
        }
        if (!tl_npast)
            return false;
        int cut = tl_from[1];
        memmove(tl_past, tl_past + cut, (size_t)(tl_from[tl_npast] - cut));
        for (int i = 0; i < tl_npast; i++)
            tl_from[i] = tl_from[i + 1] - cut;
        tl_npast--;
    }
}
static bool tl_can(int way) { return way < 0 ? tl_now > 1 : tl_now < tl_npast; }
static bool tl_undo(int way)            /* -1 back, 1 forward again */
{
    if (!tl_can(way))
        return false;
    tl_now += way;
    return tl_unpack(tl_past + tl_from[tl_now - 1], tl_from[tl_now] - tl_from[tl_now - 1]);
}

/* ---- comma-separated files, and what other programs copy ----
 * Read with commas, semicolons or tabs, whichever the first line has most
 * of; quotes; UTF-8 for what Mac Roman has. */
static int tl_used(int *cols)           /* rows, up to the last with something in it */
{
    int r = 0, c = 0;
    for (int i = 0; i < TL_CELLS; i++)
        if (tl_cell[i].text[0])
            r = i / TL_COLS + 1, c = MAX(c, i % TL_COLS + 1);
    *cols = c;
    return r;
}
static int tl_read_table(const char *s, int n, int c0, int r0)          /* how many cells did not fit */
{
    int count[128] = { 0 }, lost = 0, c = c0, r = r0;
    char sep = ',';
    if (n >= 3 && !memcmp(s, "\xef\xbb\xbf", 3))
        s += 3, n -= 3;
    bool q = false;
    for (int i = 0; i < n && (q || (s[i] != '\n' && s[i] != '\r')); i++) {
        q ^= s[i] == '"';
        if (!q && s[i] > 0)
            count[(int)s[i]]++;
    }
    if (count['\t'])
        sep = '\t';
    else if (count[';'] > count[','])
        sep = ';';
    for (int i = 0; i < n;) {
        char t[TL_ENTRY + 1];
        int k = 0;
        bool in = s[i] == '"';
        i += in;
        while (i < n) {
            if (in && s[i] == '"') {
                if (i + 1 < n && s[i + 1] == '"') {
                    i++;
                } else {
                    in = false;
                    i++;
                    continue;
                }
            } else if (!in && (s[i] == sep || s[i] == '\n' || s[i] == '\r')) {
                break;
            }
            char ch = s[i++];
            if (k < TL_ENTRY)
                t[k++] = ch == '\n' || ch == '\r' || ch == '\t' || !ch ? ' ' : ch;
        }
        t[k] = 0;
        if (c < TL_COLS && r < TL_ROWS)
            tl_type(c, r, t);
        else
            lost += k > 0;
        if (i < n && s[i] == sep) {
            c++;
            if (++i == n && c < TL_COLS && r < TL_ROWS)
                tl_type(c, r, "");
            continue;
        }
        if (i < n) {
            i += s[i] == '\r' && i + 1 < n && s[i + 1] == '\n' ? 2 : 1;
            c = c0;
            r++;
        }
    }
    return lost;
}
static int tl_write_table(char *o, int cap, int c0, int r0, int c1, int r1, char sep)   /* the values; -1: no room */
{
    int n = 0;
    for (int r = r0; r <= r1; r++) {
        for (int c = c0; c <= c1; c++) {
            char t[TL_TEXT];
            const struct tl_cell *q = &tl_cell[TL_AT(c, r)];
            if (q->kind == TV_NUM && q->text[0])
                tl_show_number(q->n, sep == ',' ? TF_PLAIN : q->look & 7, t);
            else
                tl_shown(c, r, t, sizeof t);
            if (n + 2 * TL_TEXT + 4 > cap)
                return -1;
            bool quote = false;
            for (const char *p = t; *p; p++)
                quote |= *p == '"' || *p == sep;
            quote &= sep == ',';
            if (quote)
                o[n++] = '"';
            for (const char *p = t; *p; p++) {
                if (quote && *p == '"')
                    o[n++] = '"';
                o[n++] = *p;
            }
            if (quote)
                o[n++] = '"';
            if (c < c1)
                o[n++] = sep;
        }
        o[n++] = '\n';
    }
    return n;
}
