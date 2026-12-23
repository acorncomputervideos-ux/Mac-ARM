/*
 * Tinker's language, part two: reading what was typed, and the machine
 * that carries it out. See lang.h and docs/TINKER.md. Original code.
 */
#include <stdarg.h>

enum { OP_CONST, OP_NOTHING, OP_TRUE, OP_FALSE, OP_GLOBAL, OP_SETGLOBAL, OP_LOCAL, OP_SETLOCAL, OP_THINGREF, OP_ME, OP_APP, OP_SETAPP,
    OP_PROP, OP_SETPROP, OP_INDEX, OP_SETINDEX, OP_DUP, OP_DUP2, OP_POP, OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_MOD, OP_INTDIV, OP_POWER, OP_NEG,
    OP_JOIN, OP_EQ, OP_NE, OP_LT, OP_LE, OP_GT, OP_GE, OP_NOT, OP_HAS, OP_IN, OP_JUMP, OP_IFNOT, OP_IFNOTKEEP, OP_IFKEEP, OP_LIST, OP_WORD,
    OP_CALL, OP_RETURN, OP_FOR, OP_EACHSTART, OP_EACH, OP_TIMES, OP_ADDTO, OP_DELETEAT, OP_TOBOOL, OP_CHECKNUM };

enum { TL_CODE = 60000, TL_CONSTS = 3000, TL_GLOBALS = 600, TL_FUNCS = 300, TL_LOCALS = 48, TL_HANDLERS = 400, TL_TIMERS = 24, TL_STACK = 20000, TL_DEEP = 2000,
       TL_MENUS = 8, TL_ITEMS = 24 };

static struct {
    /* the program */
    int32_t *code;
    uint16_t *line;
    int ncode;
    val konst[TL_CONSTS];
    int nkonst;
    struct { char name[TL_NAME]; val v; bool set; int line, col; } global[TL_GLOBALS];
    int nglobal;
    struct { char name[TL_NAME]; int at, args, locals, line; } func[TL_FUNCS];
    int nfunc;
    struct { int ev, thing, item, func; } on[TL_HANDLERS];
    int non;
    struct { int ms, func; } timer[TL_TIMERS];
    int ntimer;
    int menu[TL_MENUS][TL_ITEMS];       /* constants; 0: none (constant 0 is "") */
    int nmenu;
    bool ready;
    /* running */
    val *stack;
    struct { int pc, base, func; } *frame;
    int sp, deep, me;
    int how;
    struct tl_error *r;
    /* reading */
    const char *src;
    int pos, tok, tpos, open;
    const char *ts;
    int tn;
    int cline;
    int nlocal, func_now, loop, breaks[64], nbreak, nexts[64], nnext;
    char local[TL_LOCALS][TL_NAME];
    int maxlocal;
    int elast;
} L;

bool tl_running(void) { return L.deep > 0; }

void tl_wrong(const char *fmt, ...)
{
    if (L.how)
        return;
    L.how = TL_WRONG;
    if (!L.r)
        return;
    L.r->line = L.cline;
    va_list ap;
    va_start(ap, fmt);
    kvsnprintf(L.r->why, sizeof L.r->why, fmt, ap);
    va_end(ap);
}
/* a word of the program, as a C string for messages */
static const char *tl_w(const char *s, int n)
{
    static char b[3][40];
    static int k;
    k = (k + 1) % 3;
    n = n > 36 ? 36 : n;
    memcpy(b[k], s, (size_t)n);
    b[k][n] = 0;
    return b[k];
}

static bool tl_isquote(int c) { return c == '"' || (uint8_t)c == 0xd2 || (uint8_t)c == 0xd3; }       /* straight, or the Mac's curly ones */
/* From just after a ", where the closing one is (or the line's end). What
 * is in { } may have words in quotes of its own. */
static int tl_quote(const char *s, int e, bool inside)
{
    int from = e, deep = 0;
    for (; s[e] && s[e] != '\n' && s[e] != '\r'; e++) {
        if (s[e] == '\\' && s[e + 1] && s[e + 1] != '\n' && s[e + 1] != '\r')
            e++;
        else if (tl_isquote(s[e]) && !deep)
            return e;
        else if (tl_isquote(s[e])) {
            e = tl_quote(s, e + 1, false);
            if (!tl_isquote(s[e]))
                break;
        } else if (inside && s[e] == '{')
            deep++;
        else if (deep && s[e] == '}')
            deep--;
    }
    return inside && deep ? tl_quote(s, from, false) : e;     /* a { that nothing closes: take it as it is */
}

/* ---- tokens: 0 a line's end, -1 the end, w a word, n a number, s a string, or a sign ---- */
static int tl_lex(void)
{
    const char *s = L.src;
    int i = L.pos;
again:
    while (s[i] == ' ' || s[i] == '\t' || s[i] == '\xca' || (L.open && (s[i] == '\n' || s[i] == '\r')))
        i++;
    if (s[i] == '-' && s[i + 1] == '-') {
        while (s[i] && s[i] != '\n' && s[i] != '\r')
            i++;
        if (L.open && s[i])
            goto again;
    }
    L.tpos = i;
    L.ts = s + i;
    L.tn = 1;
    int c = (uint8_t)s[i], e = i + 1;
    if (!c) {
        L.pos = i;
        L.tn = 0;
        return L.tok = -1;
    }
    if (c == '\n' || c == '\r') {
        L.pos = e;
        return L.tok = 0;
    }
    if (tl_isquote(c)) {
        e = tl_quote(s, e, true);
        if (!s[e] || s[e] == '\n' || s[e] == '\r')
            tl_wrong("The closing \" is missing.");
        L.ts = s + i + 1;
        L.tn = e - i - 1;
        L.pos = s[e] && s[e] != '\n' && s[e] != '\r' ? e + 1 : e;
        return L.tok = 's';
    }
    if (tl_letter(c)) {
        while (tl_letter((uint8_t)s[e]) || tl_digit(s[e]))
            e++;
        L.tok = 'w';
    } else if (tl_digit(c) || (c == '.' && tl_digit(s[e]))) {
        while (tl_digit(s[e]) || (s[e] == '.' && tl_digit(s[e + 1])))
            e++;
        L.tok = 'n';
    } else if (c == '#' && (tl_digit(s[e]) || (tl_low(s[e]) >= 'a' && tl_low(s[e]) <= 'f'))) {
        while (tl_digit(s[e]) || (tl_low(s[e]) >= 'a' && tl_low(s[e]) <= 'f'))
            e++;
        L.tok = 's';                    /* #ff8000, as good as "#ff8000" */
    } else {
        int d = s[e];
        L.tok = c;
        if (c == 0xb2 || (c == '<' && d == '='))
            L.tok = 'l', e += c == '<';
        else if (c == 0xb3 || (c == '>' && d == '='))
            L.tok = 'g', e += c == '>';
        else if (c == 0xad || (c == '<' && d == '>') || (c == '!' && d == '='))
            L.tok = '#', e += c != 0xad;
        else if (c == '=' && d == '=')
            L.tok = '=', e++;
        else if (c == '&' && d == '&')
            L.tok = '&', e++;
        else if (c == 0xd6)
            L.tok = '/';
        else if ((c == '+' || c == '-' || c == '*' || c == '/' || c == '&') && d == '=')
            L.tok = c == '+' ? 'P' : c == '-' ? 'M' : c == '*' ? 'T' : c == '/' ? 'D' : 'A', e++;
    }
    L.tn = e - i;
    L.pos = e;
    return L.tok;
}
static bool tl_at(const char *w) { return L.tok == 'w' && tl_is(L.ts, L.tn, w); }
static bool tl_eat(const char *w)
{
    if (!tl_at(w))
        return false;
    tl_lex();
    return true;
}
static bool tl_eats(int c)
{
    if (L.tok != c)
        return false;
    tl_lex();
    return true;
}
struct tl_mark { int pos, tok, tpos, tn; const char *ts; };
static struct tl_mark tl_mark(void) { return (struct tl_mark){ L.pos, L.tok, L.tpos, L.tn, L.ts }; }
static void tl_backto(struct tl_mark m) { L.pos = m.pos, L.tok = m.tok, L.tpos = m.tpos, L.tn = m.tn, L.ts = m.ts; }

/* ---- making instructions ---- */
static int tl_emit(int32_t x)
{
    if (L.ncode >= TL_CODE) {
        tl_wrong("This program is too long for me.");
        return 0;
    }
    L.code[L.ncode] = x;
    L.line[L.ncode] = (uint16_t)L.cline;
    return L.ncode++;
}
static void tl_op(int op, int x) { tl_emit(op); tl_emit(x); }
static int tl_const(val v)              /* takes v over */
{
    for (int i = 0; i < L.nkonst; i++) {
        val k = L.konst[i];
        if (k.t == v.t && (v.t == T_NUM ? k.m == v.m && k.e == v.e
                           : k.s->n == v.s->n && !memcmp(k.s->s, v.s->s, (size_t)v.s->n))) {
            tl_drop(&v);
            return i;
        }
    }
    if (L.nkonst >= TL_CONSTS) {
        tl_wrong("There are too many words and numbers in this program for me.");
        tl_drop(&v);
        return 0;
    }
    L.konst[L.nkonst] = v;
    return L.nkonst++;
}
static int tl_kname(const char *s, int n) { return tl_const(tl_textn(s, n)); }
static int tl_jump(int op) { tl_emit(op); return tl_emit(0); }
static void tl_here(int at) { L.code[at] = L.ncode; }

static int tl_near(const char *a, int an, const char *b, int bn)       /* how many letters to change */
{
    int row[TL_NAME + 1];
    if (an > TL_NAME - 1 || bn > TL_NAME - 1)
        return 99;
    for (int j = 0; j <= bn; j++)
        row[j] = j;
    for (int i = 1; i <= an; i++) {
        int corner = row[0];
        row[0] = i;
        for (int j = 1; j <= bn; j++) {
            int up = row[j], d = corner + (tl_low((uint8_t)a[i - 1]) != tl_low((uint8_t)b[j - 1]));
            d = d < up + 1 ? d : up + 1;
            row[j] = d < row[j - 1] + 1 ? d : row[j - 1] + 1;
            corner = up;
        }
    }
    return row[bn];
}
static const char *const tl_app_names[] = { "width", "height", "mouse_x", "mouse_y", "mouse_down", "page", "title", "background", "key" };
static const char *const tl_colours_[] = { "red", "orange", "yellow", "green", "blue", "purple", "pink", "brown", "black", "white", "grey", "gray", "cyan",
    "navy", "gold", "cream", "sky", "lime", "maroon", "silver", "teal", "clear" };
static const char *tl_guess(const char *s, int n, bool doing)  /* the known word most like it, or NULL */
{
    static char out[TL_NAME];
    int best = n < 6 ? 2 : 3;
    out[0] = 0;
#define TRY(w) do { int d_ = tl_near(s, n, (w), (int)strlen(w)); if (d_ < best && d_ < (int)strlen(w)) { best = d_; ksnprintf(out, sizeof out, "%s", (w)); } } while (0)
    for (int i = 0; i < tl_nwords; i++)
        TRY(tl_words[i].name);
    for (int i = 0; i < L.nfunc; i++)
        if (L.func[i].name[0])
            TRY(L.func[i].name);
    if (!doing) {
        for (int i = 0; i < L.nglobal; i++)
            if (L.global[i].set)
                TRY(L.global[i].name);
        for (int i = 0; i < L.nlocal; i++)
            TRY(L.local[i]);
        for (unsigned i = 0; i < sizeof tl_app_names / sizeof *tl_app_names; i++)
            TRY(tl_app_names[i]);
        for (unsigned i = 0; i < sizeof tl_colours_ / sizeof *tl_colours_; i++)
            TRY(tl_colours_[i]);
    } else {
        static const char *const w[] = { "repeat", "if", "for", "return", "wait", "local", "set", "break", "continue", "else", "end" };
        for (unsigned i = 0; i < sizeof w / sizeof *w; i++)
            TRY(w[i]);
    }
#undef TRY
    return out[0] ? out : NULL;
}

static int tl_find_local(const char *s, int n)
{
    for (int i = L.nlocal - 1; i >= 0; i--)
        if (tl_is(s, n, L.local[i]))
            return i;
    return -1;
}
static int tl_new_local(const char *s, int n)
{
    if (L.nlocal >= TL_LOCALS) {
        tl_wrong("There are too many local names here.");
        return 0;
    }
    n = n > TL_NAME - 1 ? TL_NAME - 1 : n;
    memcpy(L.local[L.nlocal], s, (size_t)n);
    L.local[L.nlocal][n] = 0;
    if (++L.nlocal > L.maxlocal)
        L.maxlocal = L.nlocal;
    return L.nlocal - 1;
}
static int tl_find_global(const char *s, int n, bool set)
{
    int i = 0;
    while (i < L.nglobal && !tl_is(s, n, L.global[i].name))
        i++;
    if (n > TL_NAME - 1) {
        tl_wrong("The name \"%s...\" is too long: 31 letters at most.", tl_w(s, 24));
        return 0;
    }
    if (i == L.nglobal) {
        if (i == TL_GLOBALS) {
            tl_wrong("There are too many names in this program for me.");
            return 0;
        }
        memcpy(L.global[i].name, s, (size_t)n);
        L.global[i].name[n] = 0;
        L.global[i].line = L.cline;
        L.global[i].set = false;
        L.global[i].v = (val){ .t = T_NOTHING };
        L.nglobal++;
    }
    L.global[i].set |= set;
    return i;
}
static int tl_find_func(const char *s, int n)
{
    for (int i = 0; i < L.nfunc; i++)
        if (L.func[i].name[0] && tl_is(s, n, L.func[i].name))
            return i;
    return -1;
}
int tl_word_at(const char *s, int n)
{
    for (int i = 0; i < tl_nwords; i++)
        if (tl_is(s, n, tl_words[i].name))
            return i;
    return -1;
}
static bool tl_is_app(const char *s, int n)
{
    for (unsigned i = 0; i < sizeof tl_app_names / sizeof *tl_app_names; i++)
        if (tl_is(s, n, tl_app_names[i]))
            return true;
    return false;
}
static bool tl_reserved(const char *s, int n)
{
    static const char *const w[] = { "if", "then", "else", "end", "repeat", "while", "until", "for", "each", "in", "to", "step", "times", "on", "every",
        "and", "or", "not", "is", "contains", "mod", "div", "return", "break", "continue", "local", "set", "me", "true", "false", "nothing", "wait", "menu", "quit" };
    for (unsigned i = 0; i < sizeof w / sizeof *w; i++)
        if (tl_is(s, n, w[i]))
            return true;
    return false;
}

/* ---- expressions ---- */
static void tl_expr(void);
static int tl_exdeep;

static const char *tl_seen(void)        /* what is there, for "but I found" */
{
    return L.tok <= 0 ? "the end of the line" : L.tok == 's' ? tl_w(L.ts - 1, L.tn + 2) : tl_w(L.ts, L.tn);
}
static void tl_want(int c, const char *what)
{
    if (!tl_eats(c))
        tl_wrong("I expected %s here, but found %s.", what, tl_seen());
}
static void tl_string(void)             /* "Hello {name}, \n" */
{
    const char *s = L.ts;
    int n = L.tn, from = 0, parts = 0;
    struct tl_mark after = tl_mark();
    char *b = tl_get((size_t)n + 1);
    int k = 0;
    if (!b) {
        tl_full = true;
        return;
    }
    for (int i = from; i <= n && !L.how; i++) {
        if (i < n && s[i] == '\\' && i + 1 < n && (s[i + 1] == 'n' || s[i + 1] == 't' || s[i + 1] == '{' || s[i + 1] == '\\' || s[i + 1] == '"')) {
            i++;
            b[k++] = s[i] == 'n' ? '\n' : s[i] == 't' ? '\t' : s[i];
            continue;
        }
        if (i < n && s[i] != '{') {
            b[k++] = s[i];
            continue;
        }
        if (k || (i == n && !parts)) {
            tl_op(OP_CONST, tl_kname(b, k));
            if (parts++)
                tl_emit(OP_JOIN);
            k = 0;
        }
        if (i < n) {
            int open = L.open, shut = i;
            while (shut < n && s[shut] != '}')
                shut++;
            if (shut == n) {
                tl_wrong("The } after { in these words is missing. Write \\{ for a plain one.");
                break;
            }
            L.open = 0;
            L.pos = (int)(s + i + 1 - L.src);
            tl_lex();
            if (L.tok == '}') {
                tl_wrong("There is nothing between { and }. Write \\{ for a plain one.");
                break;
            }
            tl_expr();
            L.open = open;
            if (L.how)
                break;
            if (L.tok != '}' || L.tpos >= (int)(s + n - L.src)) {
                tl_wrong("The } after { in these words is missing. Write \\{ for a plain one.");
                break;
            }
            i = (int)(L.src + L.tpos - s);
            if (parts++)
                tl_emit(OP_JOIN);
            else {                      /* a text, even of a number alone */
                tl_op(OP_CONST, 0);
                tl_emit(OP_JOIN);
            }
        }
    }
    tl_free(b);
    if (!L.how) {
        tl_backto(after);
        tl_lex();
    }
}
static int tl_args(int close)           /* up to `close` (0: the line's end or `then`, `else`); how many */
{
    int n = 0;
    if (close ? L.tok == close : L.tok <= 0 || tl_at("else"))
        return 0;
    do {
        tl_expr();
        n++;
    } while (!L.how && tl_eats(','));
    return n;
}
static void tl_check_count(const char *name, int nl, int n, int least, int most)
{
    if (n < least || (most >= 0 && n > most)) {
        if (least == most)
            tl_wrong("%s needs %d %s after it, and here it has %d.", tl_w(name, nl), least, least == 1 ? "value" : "values", n);
        else if (n < least)
            tl_wrong("%s needs at least %d %s after it, and here it has %d.", tl_w(name, nl), least, least == 1 ? "value" : "values", n);
        else
            tl_wrong("%s takes %d %s at most, and here it has %d.", tl_w(name, nl), most, most == 1 ? "value" : "values", n);
    }
}
/* A call, its values already made; false: there is no such word. */
static bool tl_call(const char *s, int sn, int n)
{
    int f = tl_find_func(s, sn), w;
    if (f >= 0) {
        tl_check_count(s, sn, n, L.func[f].args, L.func[f].args);
        tl_op(OP_CALL, f);
        return true;
    }
    if ((w = tl_word_at(s, sn)) >= 0) {
        tl_check_count(s, sn, n, tl_words[w].least, tl_words[w].most);
        tl_emit(OP_WORD);
        tl_emit(w);
        tl_emit(n);
        return true;
    }
    return false;
}
static void tl_nosuch(const char *s, int n, bool doing)
{
    int w = tl_word_at(s, n);
    if (w >= 0) {
        tl_wrong("%s wants its values in brackets here, as in: %s", tl_words[w].name, tl_words[w].how);
        return;
    }
    const char *g = tl_guess(s, n, doing);
    if (g)
        tl_wrong(doing ? "I don't know how to \"%s\". Did you mean %s?" : "I don't know \"%s\". Did you mean %s?", tl_w(s, n), g);
    else
        tl_wrong(doing ? "I don't know how to \"%s\"." : "I don't know \"%s\".", tl_w(s, n));
}
static void tl_name(const char *s, int n)      /* a name's value */
{
    int i = tl_find_local(s, n);
    if (i >= 0)
        tl_op(OP_LOCAL, i);
    else if ((i = tl_thing_named(s, n)))
        tl_op(OP_THINGREF, i);
    else if (tl_is(s, n, "true"))
        tl_emit(OP_TRUE);
    else if (tl_is(s, n, "false"))
        tl_emit(OP_FALSE);
    else if (tl_is(s, n, "nothing"))
        tl_emit(OP_NOTHING);
    else if (tl_is(s, n, "me"))
        tl_emit(OP_ME);
    else if (tl_is(s, n, "pi"))
        tl_op(OP_CONST, tl_const(tl_frac(314159265359ll, 11)));
    else if (tl_is(s, n, "newline"))
        tl_op(OP_CONST, tl_kname("\n", 1));
    else if (tl_is_app(s, n))
        tl_op(OP_APP, tl_kname(s, n));
    else if (tl_reserved(s, n))
        tl_wrong("I expected a value here, but found the word \"%s\".", tl_w(s, n));
    else
        tl_op(OP_GLOBAL, tl_find_global(s, n, false));
}
static void tl_open(int by) { L.open += by; }
static void tl_primary(void)
{
    if (L.how)
        return;
    if (L.tok == 'n') {
        val v;
        if (!tl_parsenum(L.ts, L.tn, &v)) {
            tl_wrong("I can't read the number %s.", tl_w(L.ts, L.tn));
            return;
        }
        tl_op(OP_CONST, tl_const(v));
        tl_lex();
    } else if (L.tok == 's') {
        tl_string();
    } else if (L.tok == '(') {
        tl_open(1);
        tl_lex();
        tl_expr();
        tl_open(-1);
        tl_want(')', "a )");
    } else if (L.tok == '[') {
        int n = 0;
        tl_open(1);
        tl_lex();
        while (L.tok != ']' && !L.how) {
            struct tl_mark m = tl_mark();
            const char *s = L.ts;
            int sn = L.tn, key = 0;
            if (L.tok == 'w' || L.tok == 's') {
                tl_lex();
                if (L.tok == ':') {
                    key = tl_kname(s, sn) + 1;
                    tl_lex();
                } else {
                    tl_backto(m);
                }
            }
            tl_op(OP_CONST, 0);
            L.code[L.ncode - 1] = key ? key - 1 : -1;  /* -1: no name */
            tl_expr();
            n++;
            if (L.tok != ']' && !tl_eats(',')) {
                tl_wrong("I expected a , or a ] in this list, but found %s.", tl_seen());
                return;
            }
        }
        tl_open(-1);
        tl_want(']', "a ]");
        tl_op(OP_LIST, n);
    } else if (L.tok == 'w') {
        const char *s = L.ts;
        int n = L.tn, end = L.pos;
        tl_lex();
        if (L.tok == '(' && L.tpos == end) {
            if (tl_reserved(s, n)) {
                tl_wrong("I expected a value here, but found the word \"%s\".", tl_w(s, n));
                return;
            }
            tl_open(1);
            tl_lex();
            int a = tl_args(')');
            tl_open(-1);
            tl_want(')', "a )");
            if (!L.how && !tl_call(s, n, a))
                tl_nosuch(s, n, false);
        } else {
            tl_name(s, n);
        }
    } else {
        tl_wrong(L.tok <= 0 ? "Something is missing at the end of this line." : "I expected a value here, but found %s.", tl_seen());
        return;
    }
    while (!L.how) {
        if (L.tok == '[') {
            tl_open(1);
            tl_lex();
            tl_expr();
            tl_open(-1);
            tl_want(']', "a ]");
            tl_emit(OP_INDEX);
        } else if (L.tok == '.') {
            tl_lex();
            if (L.tok != 'w') {
                tl_wrong("A name should follow the dot.");
                return;
            }
            tl_op(OP_PROP, tl_kname(L.ts, L.tn));
            tl_lex();
        } else {
            break;
        }
    }
}
static void tl_unary(void)
{
    if (tl_eats('-')) {
        tl_unary();
        tl_emit(OP_NEG);
        return;
    }
    tl_eats('+');
    tl_primary();
    if (!L.how && tl_eats('^')) {
        tl_unary();
        tl_emit(OP_POWER);
    }
}
static void tl_product(void)
{
    tl_unary();
    while (!L.how) {
        int op = L.tok == '*' ? OP_MUL : L.tok == '/' ? OP_DIV : tl_at("mod") || L.tok == '%' ? OP_MOD : tl_at("div") ? OP_INTDIV : -1;
        if (op < 0)
            return;
        tl_lex();
        tl_unary();
        tl_emit(op);
    }
}
static void tl_sum(void)
{
    tl_product();
    while (!L.how && (L.tok == '+' || L.tok == '-')) {
        int op = L.tok == '+' ? OP_ADD : OP_SUB;
        tl_lex();
        tl_product();
        tl_emit(op);
    }
}
static void tl_joined(void)
{
    tl_sum();
    while (!L.how && tl_eats('&')) {
        tl_sum();
        tl_emit(OP_JOIN);
    }
}
static void tl_compare(void)
{
    if (tl_eat("not")) {
        tl_compare();
        tl_emit(OP_NOT);
        return;
    }
    tl_joined();
    while (!L.how) {
        int op = L.tok == '=' ? OP_EQ : L.tok == '#' ? OP_NE : L.tok == '<' ? OP_LT : L.tok == '>' ? OP_GT : L.tok == 'l' ? OP_LE : L.tok == 'g' ? OP_GE : -1;
        bool no = false;
        if (tl_at("is")) {
            op = OP_EQ;
            struct tl_mark m;
            tl_lex();
            m = tl_mark();
            if (tl_eat("not"))
                op = OP_NE;
            else
                tl_backto(m);
        } else if (tl_at("contains")) {
            op = OP_HAS;
            tl_lex();
        } else if (tl_at("in")) {
            op = OP_IN;
            tl_lex();
        } else if (op >= 0) {
            tl_lex();
        } else {
            return;
        }
        (void)no;
        tl_joined();
        tl_emit(op);
    }
}
static void tl_both(void)
{
    tl_compare();
    while (!L.how && tl_eat("and")) {
        int j = tl_jump(OP_IFNOTKEEP);
        tl_compare();
        tl_emit(OP_TOBOOL);
        tl_here(j);
    }
}
static void tl_expr(void)
{
    if (++tl_exdeep > 60)
        tl_wrong("There are too many brackets inside brackets here.");
    tl_both();
    while (!L.how && tl_eat("or")) {
        int j = tl_jump(OP_IFKEEP);
        tl_both();
        tl_emit(OP_TOBOOL);
        tl_here(j);
    }
    tl_exdeep--;
}

/* ---- lines ---- */
static int tl_lpos, tl_lline;
static bool tl_nextline(void)           /* to the next line with something on it; false: there is none */
{
    while (!L.tok)
        tl_lex();
    if (L.tok < 0)
        return false;
    int line = 1;                       /* (quick enough: from the last one known) */
    if (L.tpos >= tl_lpos && tl_lpos) {
        line = tl_lline;
    } else {
        tl_lpos = 0;
    }
    for (int i = tl_lpos; i < L.tpos; i++)
        line += L.src[i] == '\n' || (L.src[i] == '\r' && L.src[i + 1] != '\n');
    tl_lpos = L.tpos;
    tl_lline = L.cline = line;
    return true;
}
static void tl_lineend(void)
{
    if (L.tok > 0 && !L.how)
        tl_wrong("I didn't expect %s here.", tl_seen());
}
static void tl_block(const char *opened, int line);
static bool tl_endword(void) { return tl_at("end") || tl_at("else"); }
static void tl_statement(void);

static void tl_oneline(void)            /* after `then`: until `else` or the line's end */
{
    if (L.tok <= 0)
        tl_wrong("Something is missing after \"then\".");
    else
        tl_statement();
}
static void tl_if(void)
{
    int line = L.cline, outs[40], n = 0;
    for (;;) {
        tl_expr();
        int no = tl_jump(OP_IFNOT);
        bool then = tl_eat("then");
        if (L.how)
            return;
        if (L.tok > 0) {
            if (!then) {
                tl_wrong("I expected \"then\" here, but found %s.", tl_seen());
                return;
            }
            tl_oneline();
            if (tl_eat("else")) {
                int over = tl_jump(OP_JUMP);
                tl_here(no);
                if (tl_eat("if")) {
                    tl_if();
                } else {
                    tl_oneline();
                }
                tl_here(over);
            } else {
                tl_here(no);
            }
            break;
        }
        tl_block("if", line);
        if (L.how)
            return;
        if (tl_eat("else")) {
            if (n < 40)
                outs[n++] = tl_jump(OP_JUMP);
            else
                tl_wrong("There are too many \"else if\"s here.");
            tl_here(no);
            if (tl_eat("if"))
                continue;
            tl_lineend();
            tl_block("if", line);
            if (!L.how && tl_at("else"))
                tl_wrong("This \"if\" already has its \"else\".");
        } else {
            tl_here(no);
        }
        if (!L.how) {
            tl_lex();                   /* end */
            tl_eat("if");
            tl_lineend();
        }
        break;
    }
    while (n)
        tl_here(outs[--n]);
}
struct tl_loop { int nbreak, nnext; };
static struct tl_loop tl_loopin(void) { L.loop++; return (struct tl_loop){ L.nbreak, L.nnext }; }
static void tl_loopout(struct tl_loop was, bool breaks)        /* next: here (first), then break: here */
{
    if (!breaks) {
        while (L.nnext > was.nnext)
            tl_here(L.nexts[--L.nnext]);
        return;
    }
    while (L.nbreak > was.nbreak)
        tl_here(L.breaks[--L.nbreak]);
    L.loop--;
}
static void tl_loopbody(const char *what, int line)
{
    tl_lineend();
    tl_block(what, line);
    if (L.how)
        return;
    if (tl_at("else")) {
        tl_wrong("There is no \"if\" for this \"else\".");
        return;
    }
    tl_lex();
    if (!tl_eat("repeat") && !tl_eat("for"))
        tl_eat("while");
    tl_lineend();
}
static void tl_for(int line)
{
    int locals = L.nlocal;
    bool each = tl_eat("each");
    if (L.tok != 'w' || tl_reserved(L.ts, L.tn)) {
        tl_wrong("A name should follow \"for\", as in: for i = 1 to 10");
        return;
    }
    const char *s = L.ts;
    int n = L.tn;
    if (tl_thing_named(s, n)) {
        tl_wrong("%s is one of your things. Choose another name for counting.", tl_w(s, n));
        return;
    }
    tl_lex();
    struct tl_loop was = tl_loopin();
    if (each || tl_at("in")) {
        if (!tl_eat("in")) {
            tl_wrong("I expected \"in\" here, as in: for each name in friends");
            return;
        }
        tl_expr();
        int list = tl_new_local("(list)", 6), at = tl_new_local("(at)", 4), v = tl_new_local(s, n);
        (void)v;
        (void)at;
        tl_op(OP_EACHSTART, list);
        int top = L.ncode;
        tl_emit(OP_EACH);
        tl_emit(list);
        int out = tl_emit(0);
        tl_loopbody("for", line);
        tl_loopout(was, false);
        tl_op(OP_JUMP, top);
        tl_here(out);
    } else {
        tl_want('=', "= after the name");
        tl_expr();
        tl_emit(OP_CHECKNUM);
        int v = tl_new_local(s, n), last = tl_new_local("(last)", 6), step = tl_new_local("(step)", 6);
        tl_op(OP_SETLOCAL, v);
        if (!tl_eat("to")) {
            tl_wrong("I expected \"to\" here, as in: for i = 1 to 10");
            return;
        }
        tl_expr();
        tl_emit(OP_CHECKNUM);
        tl_op(OP_SETLOCAL, last);
        if (tl_eat("step"))
            tl_expr();
        else
            tl_op(OP_CONST, tl_const(tl_num(1)));
        tl_emit(OP_CHECKNUM);
        tl_op(OP_SETLOCAL, step);
        int top = L.ncode;
        tl_emit(OP_FOR);
        tl_emit(v);
        int out = tl_emit(0);
        tl_loopbody("for", line);
        tl_loopout(was, false);
        tl_op(OP_LOCAL, v);
        tl_op(OP_LOCAL, step);
        tl_emit(OP_ADD);
        tl_op(OP_SETLOCAL, v);
        tl_op(OP_JUMP, top);
        tl_here(out);
    }
    tl_loopout(was, true);
    L.nlocal = locals;
}
static void tl_repeat(int line, bool whiled)
{
    struct tl_loop was;
    bool ever = !whiled && tl_eat("forever");
    if (!whiled && !ever && tl_eat("for")) {
        if (!(ever = tl_eat("ever"))) {
            tl_for(line);
            return;
        }
    }
    bool until = !whiled && tl_at("until");
    if (whiled || until || tl_at("while")) {
        if (!whiled)
            tl_lex();
        was = tl_loopin();
        int top = L.ncode;
        tl_expr();
        if (until)
            tl_emit(OP_NOT);
        int out = tl_jump(OP_IFNOT);
        tl_loopbody("repeat", line);
        tl_loopout(was, false);
        tl_op(OP_JUMP, top);
        tl_here(out);
        tl_loopout(was, true);
    } else if (ever || L.tok <= 0) {
        was = tl_loopin();
        int top = L.ncode;
        tl_loopbody("repeat", line);
        tl_loopout(was, false);
        tl_op(OP_JUMP, top);
        tl_loopout(was, true);
    } else {
        int locals = L.nlocal;
        tl_expr();
        if (!tl_eat("times"))
            tl_wrong("I expected \"times\" here, as in: repeat 10 times");
        tl_emit(OP_CHECKNUM);
        int left = tl_new_local("(left)", 6);
        tl_op(OP_SETLOCAL, left);
        was = tl_loopin();
        int top = L.ncode;
        tl_emit(OP_TIMES);
        tl_emit(left);
        int out = tl_emit(0);
        tl_loopbody("repeat", line);
        tl_loopout(was, false);
        tl_op(OP_JUMP, top);
        tl_here(out);
        tl_loopout(was, true);
        L.nlocal = locals;
    }
}
static void tl_store(const char *s, int n)     /* the value on the stack, into a name */
{
    int i = tl_find_local(s, n);
    if (i >= 0)
        tl_op(OP_SETLOCAL, i);
    else if (tl_thing_named(s, n))
        tl_wrong("%s is one of your things. Say what about it to change, as in: %s.text = \"Hello\"", tl_w(s, n), tl_w(s, n));
    else if (tl_is_app(s, n))
        tl_op(OP_SETAPP, tl_kname(s, n));
    else if (tl_reserved(s, n) || tl_is(s, n, "pi") || tl_is(s, n, "newline"))
        tl_wrong("\"%s\" is a word I use myself. Choose another name.", tl_w(s, n));
    else
        tl_op(OP_SETGLOBAL, tl_find_global(s, n, true));
}
/* name = ..., name.x += ..., list[3] = ...; false: it is no such line (and nothing was made) */
static bool tl_assign(bool set)
{
    struct tl_mark start = tl_mark();
    int code = L.ncode;
    const char *s = L.ts;
    int n = L.tn, pend = 0, prop = 0;   /* pend: 1 a property (prop), 2 an index on the stack */
    bool based = false;
    tl_lex();
    while (!L.how && (L.tok == '.' || L.tok == '[')) {
        if (!based)
            tl_name(s, n);
        based = true;
        if (pend == 1)
            tl_op(OP_PROP, prop);
        else if (pend == 2)
            tl_emit(OP_INDEX);
        if (tl_eats('.')) {
            if (L.tok != 'w') {
                tl_wrong("A name should follow the dot.");
                return true;
            }
            prop = tl_kname(L.ts, L.tn);
            pend = 1;
            tl_lex();
        } else {
            struct tl_mark m = tl_mark();
            if (!pend && start.pos != L.tpos) {        /* a space: `add [1, 2] to x`, not add[1] */
                L.ncode = code;
                tl_backto(start);
                return false;
            }
            (void)m;
            tl_open(1);
            tl_lex();
            tl_expr();
            tl_open(-1);
            tl_want(']', "a ]");
            pend = 2;
        }
    }
    int t = L.tok, op = t == 'P' ? OP_ADD : t == 'M' ? OP_SUB : t == 'T' ? OP_MUL : t == 'D' ? OP_DIV : t == 'A' ? OP_JOIN : -1;
    if (L.how)
        return true;
    if (set ? !tl_at("to") && t != '=' : t != '=' && op < 0) {
        if (pend || set) {
            tl_wrong(set ? "I expected \"to\" here, as in: set score to 10" : "I expected = here, but found %s.", tl_seen());
            return true;
        }
        L.ncode = code;
        tl_backto(start);
        return false;
    }
    tl_lex();
    if (op >= 0) {
        if (!pend)
            tl_name(s, n);
        else if (pend == 1)
            tl_emit(OP_DUP), tl_op(OP_PROP, prop);
        else
            tl_emit(OP_DUP2), tl_emit(OP_INDEX);
    }
    tl_expr();
    if (op >= 0)
        tl_emit(op);
    if (L.how)
        return true;
    if (!pend)
        tl_store(s, n);
    else if (pend == 1)
        tl_op(OP_SETPROP, prop);
    else
        tl_emit(OP_SETINDEX);
    return true;
}
static void tl_statement(void)
{
    if (L.how)
        return;
    int line = L.cline;
    if (L.tok != 'w') {
        tl_wrong("A line should start with a word, not %s.", tl_seen());
        return;
    }
    const char *s = L.ts;
    int n = L.tn;
    if (tl_eat("if")) {
        tl_if();
    } else if (tl_eat("repeat")) {
        tl_repeat(line, false);
    } else if (tl_eat("while")) {
        tl_repeat(line, true);
    } else if (tl_eat("for")) {
        tl_for(line);
    } else if (tl_eat("return")) {
        if (L.tok > 0 && !tl_at("else"))
            tl_expr();
        else
            tl_emit(OP_NOTHING);
        tl_emit(OP_RETURN);
    } else if (tl_at("break") || tl_at("continue")) {
        bool out = tl_at("break");
        tl_lex();
        if (!L.loop)
            tl_wrong("\"%s\" only makes sense inside a repeat or a for.", out ? "break" : "continue");
        else if (L.nbreak >= 64 || L.nnext >= 64)
            tl_wrong("There are too many breaks here.");
        else if (out)
            L.breaks[L.nbreak++] = tl_jump(OP_JUMP);
        else
            L.nexts[L.nnext++] = tl_jump(OP_JUMP);
    } else if (tl_eat("local")) {
        do {
            if (L.tok != 'w' || tl_reserved(L.ts, L.tn)) {
                tl_wrong("A name should follow \"local\".");
                return;
            }
            s = L.ts;
            n = L.tn;
            tl_lex();
            if (tl_eats('='))
                tl_expr();
            else
                tl_emit(OP_NOTHING);
            tl_op(OP_SETLOCAL, tl_new_local(s, n));
        } while (!L.how && tl_eats(','));
    } else if (tl_eat("set")) {
        tl_assign(true);
    } else if (tl_at("add") || tl_at("delete")) {
        bool add = tl_at("add");
        struct tl_mark m = tl_mark();
        tl_lex();
        if (L.tok == '=' || L.tok == '.' || L.tok == 'P') {
            tl_backto(m);
            tl_assign(false);
            return;
        }
        if (add) {                      /* add x to list */
            tl_expr();
            if (!tl_eat("to")) {
                tl_wrong("I expected \"to\" here, as in: add 5 to scores");
                return;
            }
            tl_expr();
            tl_emit(OP_ADDTO);
        } else {                        /* delete list[3], delete ball */
            int from = L.ncode;
            tl_expr();
            if (!L.how && L.ncode > from && L.code[L.ncode - 1] == OP_INDEX) {
                L.ncode--;
                tl_emit(OP_DELETEAT);
            } else if (!L.how) {
                tl_emit(OP_WORD);
                tl_emit(tl_word_at("delete", 6));
                tl_emit(1);
                tl_emit(OP_POP);
            }
        }
    } else if (tl_at("wait")) {
        tl_lex();
        tl_expr();
        if (!tl_eat("seconds"))
            tl_eat("second");
        tl_call("wait", 4, 1);
        tl_emit(OP_POP);
    } else if (tl_at("end") || tl_at("else")) {
        tl_wrong("There is nothing for this \"%s\" to go with.", tl_w(s, n));
    } else if (tl_at("on") || tl_at("to") || tl_at("every")) {
        tl_wrong("\"%s\" can't be inside something else. Is an \"end\" missing above?", tl_w(s, n));
    } else if (!tl_assign(false)) {     /* a command and its values */
        int end = L.pos;
        tl_lex();
        if (L.tok == '(' && L.tpos == end) {   /* with brackets, if they close at the line's end */
            struct tl_mark m = tl_mark();
            int i = L.tpos, deep = 0;
            for (; L.src[i] && L.src[i] != '\n' && L.src[i] != '\r'; i++) {
                int c = L.src[i];
                if (tl_isquote(c)) {
                    i = tl_quote(L.src, i + 1, true);
                    if (!tl_isquote(L.src[i]))
                        break;
                }
                deep += c == '(';
                if (c == ')' && !--deep)
                    break;
            }
            int k = i;
            if (!deep) {
                L.pos = i + 1;
                tl_lex();
                k = L.tok <= 0 || tl_at("else") ? 1 : 0;
                tl_backto(m);
                if (k) {
                    tl_open(1);
                    tl_lex();
                    int a = tl_args(')');
                    tl_open(-1);
                    tl_want(')', "a )");
                    if (!L.how && !tl_call(s, n, a))
                        tl_nosuch(s, n, true);
                    tl_emit(OP_POP);
                    return;
                }
            }
        }
        bool known = tl_find_func(s, n) >= 0 || tl_word_at(s, n) >= 0;
        if (!known) {
            if (L.tok <= 0 && (tl_find_local(s, n) >= 0 || tl_thing_named(s, n)))
                tl_wrong("What should I do with %s?", tl_w(s, n));
            else
                tl_nosuch(s, n, true);
            return;
        }
        int a = tl_args(0);
        if (!L.how)
            tl_call(s, n, a);
        tl_emit(OP_POP);
    }
}
static void tl_block(const char *opened, int line)     /* lines up to an `end` or `else`, which is left */
{
    int locals = L.nlocal;
    while (!L.how) {
        if (!tl_nextline()) {
            L.cline = line;
            tl_wrong("The \"end\" for this \"%s\" is missing.", opened);
            return;
        }
        if (tl_endword())
            break;
        tl_statement();
        if (!L.how && !tl_endword())
            tl_lineend();
    }
    L.nlocal = locals;
}

static int tl_new_func(const char *name, int n)
{
    if (L.nfunc >= TL_FUNCS) {
        tl_wrong("There are too many things to do in this program for me.");
        return 0;
    }
    int f = L.nfunc++;
    memset(&L.func[f], 0, sizeof L.func[f]);
    if (n > TL_NAME - 1)
        n = TL_NAME - 1;
    memcpy(L.func[f].name, name, (size_t)n);
    L.func[f].at = -1;
    L.func[f].line = L.cline;
    return f;
}
static void tl_body(int f, const char *what)
{
    int line = L.cline;
    tl_lineend();
    L.func[f].at = L.ncode;
    L.maxlocal = L.nlocal;
    tl_block(what, line);
    if (L.how)
        return;
    if (tl_at("else")) {
        tl_wrong("There is no \"if\" for this \"else\".");
        return;
    }
    tl_lex();
    if (L.tok == 'w')
        tl_lex();                       /* end click, end greet... */
    tl_lineend();
    tl_emit(OP_NOTHING);
    tl_emit(OP_RETURN);
    L.func[f].locals = L.maxlocal;
}
static const char *const tl_events[] = { "start", "quit", "tick", "click", "double_click", "change", "enter", "key", "press", "drag", "release", "choose" };
static void tl_on(void)
{
    int ev = 0;
    while (ev < EV_EVERY && !tl_at(tl_events[ev]))
        ev++;
    if (ev == EV_EVERY) {
        tl_wrong("I don't know when \"%s\" happens. I know: start, click, double_click, change, enter, key, press, drag, release, tick, choose and quit.", tl_seen());
        return;
    }
    tl_lex();
    L.nlocal = L.maxlocal = 0;
    int f = tl_new_func("", 0);
    if (L.tok <= 0 && ev == EV_CHOOSE) {
        tl_wrong("Say which menu item, as in: on choose \"New Game\"");
        return;
    }
    do {
        int thing = 0, item = 0;
        if (L.tok == 's') {
            if (ev != EV_CHOOSE && ev != EV_KEY) {
                tl_wrong("I expected the name of one of your things here.");
                return;
            }
            item = tl_kname(L.ts, L.tn);
            tl_lex();
        } else if (L.tok == 'w') {
            thing = tl_thing_named(L.ts, L.tn);
            if (!thing) {
                tl_wrong("There is no thing called \"%s\" in the window.", tl_w(L.ts, L.tn));
                return;
            }
            tl_lex();
        }
        for (int i = 0; i < L.non; i++)
            if (L.on[i].ev == ev && L.on[i].thing == thing && L.on[i].item == item) {
                tl_wrong("There are two of these: the other is on line %d.", L.func[L.on[i].func].line);
                return;
            }
        if (L.non >= TL_HANDLERS) {
            tl_wrong("There are too many things to do in this program for me.");
            return;
        }
        L.on[L.non++] = (__typeof__(L.on[0])){ ev, thing, item, f };
    } while (!L.how && tl_eats(','));
    if (!L.how)
        tl_body(f, "on");
}
static void tl_prescan(void)            /* the names of the commands made here: they may be used above */
{
    while (L.tok >= 0 && !L.how) {
        if (!tl_nextline())
            break;
        if (tl_eat("to")) {
            if (L.tok != 'w' || tl_reserved(L.ts, L.tn)) {
                tl_wrong("A name should follow \"to\", as in: to greet someone");
                return;
            }
            if (tl_find_func(L.ts, L.tn) >= 0) {
                tl_wrong("There are two of \"%s\": the other is on line %d.", tl_w(L.ts, L.tn), L.func[tl_find_func(L.ts, L.tn)].line);
                return;
            }
            if (tl_word_at(L.ts, L.tn) >= 0) {
                tl_wrong("I already have a word \"%s\". Choose another name.", tl_w(L.ts, L.tn));
                return;
            }
            int f = tl_new_func(L.ts, L.tn);
            tl_lex();
            bool br = tl_eats('(');
            while (L.tok == 'w') {
                L.func[f].args++;
                tl_lex();
                if (!tl_eats(','))
                    break;
            }
            (void)br;
        }
        while (L.tok > 0 && !L.how)
            tl_lex();
    }
}
static void tl_restart(const char *src)
{
    L.src = src;
    L.pos = L.open = L.loop = L.nbreak = L.nnext = L.nlocal = L.maxlocal = 0;
    L.cline = 1;
    tl_exdeep = tl_lpos = 0;
    L.tok = 0;
    L.tn = 0;
    tl_lex();
}
void tl_stop(void)                      /* (things keep theirs; tl_free_all once they are gone too) */
{
    for (int i = 0; i < L.nkonst; i++)
        tl_drop(&L.konst[i]);
    for (int i = 0; i < L.nglobal; i++)
        tl_drop(&L.global[i].v);
    if (L.code)
        tl_free(L.code);
    if (L.line)
        tl_free(L.line);
    if (L.stack)
        tl_free(L.stack);
    if (L.frame)
        tl_free(L.frame);
    L.frame = NULL;
    L.code = NULL;
    L.line = NULL;
    L.stack = NULL;
    L.ncode = L.nkonst = L.nglobal = L.nfunc = L.non = L.ntimer = L.nmenu = L.sp = L.deep = L.me = 0;
    memset(L.menu, 0, sizeof L.menu);
    L.ready = false;
    L.how = 0;
    tl_full = false;
}
bool tl_compile(const char *src, struct tl_error *r)
{
    tl_stop();
    L.r = r;
    L.code = tl_get(TL_CODE * sizeof *L.code);
    L.line = tl_get(TL_CODE * sizeof *L.line);
    L.stack = tl_get(TL_STACK * sizeof *L.stack);
    L.frame = tl_get(TL_DEEP * sizeof *L.frame);
    if (!L.code || !L.line || !L.stack || !L.frame) {
        tl_stop();
        r->line = 1;
        ksnprintf(r->why, sizeof r->why, "There isn't enough memory.");
        return false;
    }
    L.konst[L.nkonst++] = tl_textn("", 0);
    tl_restart(src);
    tl_prescan();
    if (!L.how) {
        tl_restart(src);
        int first = tl_new_func("", 0); /* lines outside everything: done first */
        L.on[L.non++] = (__typeof__(L.on[0])){ EV_MAIN, 0, 0, first };
        /* two walks: those lines, joined up; everything else is hopped over by jumps */
        L.func[first].at = 0;
        int most = 0, jump;
        while (!L.how && tl_nextline()) {
            if (tl_at("on") || tl_at("to") || tl_at("every")) {
                jump = tl_jump(OP_JUMP);
                int locals = L.nlocal, max = L.maxlocal;
                char keep[TL_LOCALS][TL_NAME];
                memcpy(keep, L.local, sizeof keep);
                if (tl_eat("on")) {
                    tl_on();
                } else if (tl_eat("to")) {
                    int f = tl_find_func(L.ts, L.tn);
                    L.nlocal = 0;
                    tl_lex();
                    bool br = tl_eats('(');
                    while (L.tok == 'w' && !L.how) {
                        if (tl_reserved(L.ts, L.tn) || tl_thing_named(L.ts, L.tn))
                            tl_wrong("\"%s\" is a name already in use. Choose another.", tl_w(L.ts, L.tn));
                        tl_new_local(L.ts, L.tn);
                        tl_lex();
                        if (!tl_eats(','))
                            break;
                    }
                    if (br && !L.how)
                        tl_want(')', "a )");
                    if (!L.how)
                        tl_body(f, "to");
                } else {
                    tl_lex();
                    val v = tl_num(1);
                    if (L.tok == 'n') {
                        tl_parsenum(L.ts, L.tn, &v);
                        tl_lex();
                    }
                    if (!tl_eat("seconds") && !tl_eat("second"))
                        tl_wrong("I expected a number and \"seconds\", as in: every 2 seconds");
                    int f = tl_new_func("", 0);
                    L.nlocal = L.maxlocal = 0;
                    if (L.ntimer >= TL_TIMERS)
                        tl_wrong("There are too many timers.");
                    if (!L.how) {
                        int64_t ms = tl_scaled(v, 3);
                        L.timer[L.ntimer].ms = (int)(ms < 10 ? 10 : ms > 2000000000 ? 2000000000 : ms);
                        L.timer[L.ntimer++].func = f;
                        tl_body(f, "every");
                    }
                }
                memcpy(L.local, keep, sizeof keep);
                L.nlocal = locals;
                L.maxlocal = max;
                tl_here(jump);
            } else if (tl_at("menu")) {
                struct tl_mark m = tl_mark();
                tl_lex();
                if (L.tok != 's') {
                    tl_backto(m);
                    tl_statement();
                } else if (L.nmenu >= TL_MENUS) {
                    tl_wrong("There is no room for more menus.");
                } else {
                    int k = 0;
                    do {
                        if (L.tok != 's') {
                            tl_wrong("A menu's items should be in quotes, as in: menu \"Game\", \"New Game/N\"");
                            break;
                        }
                        if (k < TL_ITEMS - 1)
                            L.menu[L.nmenu][k++] = tl_kname(L.ts, L.tn);
                        tl_lex();
                    } while (tl_eats(','));
                    L.nmenu++;
                }
            } else {
                tl_statement();
            }
            if (!L.how)
                tl_lineend();
            if (L.maxlocal > most)
                most = L.maxlocal;
        }
        tl_emit(OP_NOTHING);
        tl_emit(OP_RETURN);
        L.func[first].locals = most;
    }
    for (int i = 0; i < L.nglobal && !L.how; i++)
        if (!L.global[i].set) {         /* used, but never given a value */
            const char *s = L.global[i].name;
            int n = (int)strlen(s), w;
            uint32_t c;
            if (tl_colour(s, n, &c)) {
                L.global[i].v = tl_textn(s, n);
                continue;
            }
            L.cline = L.global[i].line;
            if (((w = tl_word_at(s, n)) >= 0 && !tl_words[w].least) || tl_find_func(s, n) >= 0)
                tl_wrong("Put brackets after it to use it as a value: %s()", s);
            else
                tl_nosuch(s, n, false);
        }
    if (tl_full && !L.how)
        tl_wrong("There isn't enough memory.");
    bool ok = !L.how;
    L.ready = ok;
    if (!ok)
        tl_stop();
    return ok;
}

/* ---- the machine ---- */
static const char *tl_kind(val v)
{
    static const char *const k[] = { "nothing", "a number", "true or false", "words", "a list", "a thing" };
    return k[v.t];
}
static const char *tl_short(val v)      /* for messages */
{
    static char b[2][44];
    static int k;
    k ^= 1;
    if (v.t == T_TEXT) {
        ksnprintf(b[k], sizeof b[k], "\"%s\"", tl_w(v.s->s, v.s->n));
        for (char *p = b[k]; *p; p++)
            if (*p == '\n' || *p == '\r')
                *p = ' ';
    } else if (v.t == T_NUM || v.t == T_BOOL) {
        tl_show(v, b[k], sizeof b[k]);
    } else {
        return tl_kind(v);
    }
    return b[k];
}
static bool tl_true(val v)
{
    if (v.t == T_BOOL || v.t == T_NUM)
        return v.m != 0;
    if (v.t == T_TEXT && tl_is(v.s->s, v.s->n, "true"))
        return true;
    if (v.t == T_NOTHING || v.t == T_TEXT)
        return false;
    if (v.t == T_THING)
        return tl_thing_there((int)v.m);
    return v.l->n > 0;
}
static bool tl_equal(val a, val b, int deep)
{
    val x, y;
    if (tl_isnum(a, &x) && tl_isnum(b, &y))
        return !tl_cmp(x, y);
    if (a.t != b.t) {
        if (a.t == T_BOOL && b.t == T_TEXT)
            return tl_is(b.s->s, b.s->n, a.m ? "true" : "false");
        if (b.t == T_BOOL && a.t == T_TEXT)
            return tl_equal(b, a, 0);
        return (a.t == T_NOTHING && b.t == T_TEXT && !b.s->n) || (b.t == T_NOTHING && a.t == T_TEXT && !a.s->n);
    }
    if (a.t == T_TEXT)
        return tl_same(a.s->s, a.s->n, b.s->s, b.s->n);
    if (a.t == T_LIST) {
        if (a.l == b.l)
            return true;
        if (a.l->n != b.l->n || deep > 20)
            return false;
        for (int i = 0; i < a.l->n; i++)
            if (!tl_equal(a.l->v[i], b.l->v[i], deep + 1))
                return false;
        return true;
    }
    return a.t == T_NOTHING || a.m == b.m;
}
static int tl_order(val a, val b)       /* for < and sorting */
{
    val x, y;
    if (tl_isnum(a, &x) && tl_isnum(b, &y))
        return tl_cmp(x, y);
    if (a.t == T_TEXT && b.t == T_TEXT) {
        for (int i = 0; i < a.s->n && i < b.s->n; i++) {
            int d = tl_low((uint8_t)a.s->s[i]) - tl_low((uint8_t)b.s->s[i]);
            if (d)
                return d;
        }
        return a.s->n - b.s->n;
    }
    return a.t - b.t;
}
static int tl_textfind(const char *s, int n, const char *w, int wn, int from)
{
    for (int i = from; i + wn <= n; i++)
        if (tl_same(s + i, wn, w, wn))
            return i;
    return -1;
}
static bool tl_holds(val in, val x)
{
    if (in.t == T_LIST) {
        for (int i = 0; i < in.l->n; i++)
            if (tl_equal(in.l->v[i], x, 0))
                return true;
        return x.t == T_TEXT && tl_key(in, x.s->s, x.s->n) >= 0;
    }
    if (in.t == T_TEXT || in.t == T_NUM) {
        val a = tl_astext(in), b = tl_astext(x);
        bool r = a.t && b.t && tl_textfind(a.s->s, a.s->n, b.s->s, b.s->n, 0) >= 0;
        tl_drop(&a);
        tl_drop(&b);
        return r;
    }
    tl_wrong("I can look for something in a list or in words, but this is %s.", tl_kind(in));
    return false;
}
static val tl_needs(val v)              /* a number, or it is wrong */
{
    val n;
    if (tl_isnum(v, &n))
        return n;
    if (v.t == T_TEXT && !v.s->n)
        tl_wrong("I need a number here, but this is empty.");
    else
        tl_wrong("I need a number here, but this is %s.", tl_short(v));
    return tl_num(0);
}
static val tl_join2(val a, val b)
{
    char ta[40], tb[40];
    val ka = { .t = T_NOTHING }, kb = ka;
    const char *x, *y;
    int xn, yn;
    if (a.t == T_TEXT)
        x = a.s->s, xn = a.s->n;
    else if (a.t == T_NUM)
        x = ta, xn = tl_shownum(a, ta);
    else
        ka = tl_astext(a), x = ka.t ? ka.s->s : "", xn = ka.t ? ka.s->n : 0;
    if (b.t == T_TEXT)
        y = b.s->s, yn = b.s->n;
    else if (b.t == T_NUM)
        y = tb, yn = tl_shownum(b, tb);
    else
        kb = tl_astext(b), y = kb.t ? kb.s->s : "", yn = kb.t ? kb.s->n : 0;
    struct tl_text *t = xn + yn > 8000000 ? NULL : tl_make(sizeof *t + (size_t)(xn + yn) + 1, T_TEXT);
    if (t) {
        memcpy(t->s, x, (size_t)xn);
        memcpy(t->s + xn, y, (size_t)yn);
        t->n = xn + yn;
    } else {
        tl_full = true;
    }
    tl_drop(&ka);
    tl_drop(&kb);
    return t ? (val){ .s = t, .t = T_TEXT } : (val){ .t = T_NOTHING };
}
static int tl_place(val list, val at, bool making)     /* the index `at` means, 0 on; -1: wrong; -2: a new name */
{
    val n;
    if (at.t == T_TEXT && !(tl_isnum(at, &n) && !(list.l->key && tl_key(list, at.s->s, at.s->n) >= 0))) {
        int i = tl_key(list, at.s->s, at.s->n);
        return i >= 0 ? i : -2;
    }
    if (!tl_isnum(at, &n)) {
        tl_wrong("A list needs a number or a name between [ and ], but this is %s.", tl_kind(at));
        return -1;
    }
    int64_t i = tl_int(n);
    if (i < 0)
        i += list.l->n + 1;             /* -1: the last */
    if (i >= 1 && i <= list.l->n)
        return (int)i - 1;
    if (making && i == list.l->n + 1)
        return list.l->n;
    if (!list.l->n)
        tl_wrong("There is nothing in this list yet, so it has no item %d.", (int)tl_int(n));
    else
        tl_wrong("This list has %d %s, so it has no item %d.", list.l->n, list.l->n == 1 ? "item" : "items", (int)tl_int(n));
    return -1;
}

static void tl_pure(int w, val *a, int n, val *out);

/* Room for a function's own values above what it was given; false: too deep. */
static bool tl_enter(int func, int pc)
{
    int n = L.func[func].args;
    if (L.deep >= TL_DEEP || L.sp + L.func[func].locals + 60 > TL_STACK) {
        tl_wrong("%s keeps starting itself again and never ends.", L.func[func].name[0] ? L.func[func].name : "This");
        return false;
    }
    L.frame[L.deep].pc = pc;            /* where to go on afterwards */
    L.frame[L.deep].base = L.sp - n;
    L.frame[L.deep++].func = func;
    for (int i = n; i < L.func[func].locals; i++)
        L.stack[L.sp++] = (val){ .t = T_NOTHING };
    return true;
}
static int tl_run(int func, val *result)
{
    int first = L.sp, budget = 4000;
    val *st = L.stack;
    result->t = T_NOTHING;
    if (!tl_enter(func, -1))
        return L.how;
    int base = first, pc = L.func[func].at;
#define TOP st[L.sp - 1]
#define PUSH(v) (st[L.sp++] = (v))
#define DROP() tl_drop(&st[--L.sp])
    while (!L.how) {
        int32_t *c = L.code + pc;
        L.cline = L.line[pc];
        if (L.sp > TL_STACK - 20) {
            tl_wrong("This line is too much for me at once.");
            break;
        }
        switch (c[0]) {
        case OP_CONST:
            if (c[1] < 0)
                PUSH(((val){ .t = T_NOTHING }));
            else
                PUSH(tl_keep(L.konst[c[1]]));
            pc += 2;
            break;
        case OP_NOTHING: PUSH(((val){ .t = T_NOTHING })); pc++; break;
        case OP_TRUE: PUSH(tl_bool(true)); pc++; break;
        case OP_FALSE: PUSH(tl_bool(false)); pc++; break;
        case OP_GLOBAL: PUSH(tl_keep(L.global[c[1]].v)); pc += 2; break;
        case OP_LOCAL: PUSH(tl_keep(st[base + c[1]])); pc += 2; break;
        case OP_SETGLOBAL: {
            val was = L.global[c[1]].v;
            L.global[c[1]].v = st[--L.sp];
            tl_drop(&was);
            pc += 2;
            break;
        }
        case OP_SETLOCAL: {
            val was = st[base + c[1]];
            st[base + c[1]] = st[--L.sp];
            tl_drop(&was);
            pc += 2;
            break;
        }
        case OP_THINGREF: PUSH(tl_thing(c[1])); pc += 2; break;
        case OP_ME: PUSH(L.me ? tl_thing(L.me) : (val){ .t = T_NOTHING }); pc++; break;
        case OP_APP: {
            val v = { .t = T_NOTHING };
            tl_app_get(L.konst[c[1]].s->s, L.konst[c[1]].s->n, &v);
            PUSH(v);
            pc += 2;
            break;
        }
        case OP_SETAPP:
            if (tl_app_set(L.konst[c[1]].s->s, L.konst[c[1]].s->n, &TOP) < 0)
                tl_wrong("%s can be read, but not changed.", L.konst[c[1]].s->s);
            DROP();
            pc += 2;
            break;
        case OP_PROP: {
            val o = TOP, v = { .t = T_NOTHING };
            struct tl_text *k = L.konst[c[1]].s;
            if (o.t == T_THING) {
                if (!tl_thing_there((int)o.m))
                    tl_wrong("This thing has been deleted, so it has no %s.", k->s);
                else
                    tl_thing_get((int)o.m, k->s, k->n, &v);
            } else if (o.t == T_LIST) {
                const val *f = tl_look(o, k->s, k->n);
                if (f)
                    v = tl_keep(*f);
                else if (tl_is(k->s, k->n, "length"))
                    v = tl_num(o.l->n);
                else
                    tl_wrong("There is nothing called %s in this list.", k->s);
            } else if (o.t == T_TEXT && tl_is(k->s, k->n, "length")) {
                v = tl_num(o.s->n);
            } else {
                tl_wrong("This is %s, so it has no %s.", tl_kind(o), k->s);
            }
            DROP();
            PUSH(v);
            pc += 2;
            break;
        }
        case OP_SETPROP: {
            val v = st[--L.sp], o = TOP;
            struct tl_text *k = L.konst[c[1]].s;
            if (o.t == T_THING) {
                if (!tl_thing_there((int)o.m))
                    tl_wrong("This thing has been deleted, so its %s can't be changed.", k->s);
                else
                    tl_thing_set((int)o.m, k->s, k->n, v);
                tl_drop(&v);
            } else if (o.t == T_LIST) {
                tl_put(o, k->s, k->n, v);
            } else {
                tl_wrong("This is %s, so it has no %s to change.", tl_kind(o), k->s);
                tl_drop(&v);
            }
            DROP();
            pc += 2;
            break;
        }
        case OP_INDEX: {
            val at = st[L.sp - 1], o = st[L.sp - 2], v = { .t = T_NOTHING };
            if (o.t == T_LIST) {
                int i = tl_place(o, at, false);
                if (i >= 0)
                    v = tl_keep(o.l->v[i]);     /* (a name that is not there: nothing) */
            } else if (o.t == T_TEXT) {
                val n = tl_needs(at);
                int64_t i = tl_int(n);
                i = i < 0 ? i + o.s->n : i - 1;
                if (i >= 0 && i < o.s->n)
                    v = tl_textn(o.s->s + i, 1);
                else if (!L.how)
                    v = tl_textn("", 0);
            } else if (o.t == T_THING && at.t == T_TEXT) {
                tl_thing_get((int)o.m, at.s->s, at.s->n, &v);
            } else {
                tl_wrong("[ ] picks something out of a list or words, but this is %s.", tl_kind(o));
            }
            DROP();
            DROP();
            PUSH(v);
            pc++;
            break;
        }
        case OP_SETINDEX: {
            val v = st[--L.sp], at = st[L.sp - 1], o = st[L.sp - 2];
            if (o.t == T_LIST) {
                int i = tl_place(o, at, true);
                if (i == -2) {
                    tl_put(o, at.s->s, at.s->n, v);
                } else if (i >= 0 && i == o.l->n) {
                    tl_push(o, v);
                } else if (i >= 0) {
                    val was = o.l->v[i];
                    o.l->v[i] = v;
                    tl_drop(&was);
                } else {
                    tl_drop(&v);
                }
            } else if (o.t == T_THING && at.t == T_TEXT) {
                tl_thing_set((int)o.m, at.s->s, at.s->n, v);
                tl_drop(&v);
            } else {
                tl_wrong(o.t == T_TEXT ? "Letters in words can't be changed one by one. Use replace." : "[ ] changes something in a list, but this is %s.", tl_kind(o));
                tl_drop(&v);
            }
            DROP();
            DROP();
            pc++;
            break;
        }
        case OP_DUP: { val d = tl_keep(TOP); PUSH(d); } pc++; break;
        case OP_DUP2: { val d = tl_keep(st[L.sp - 2]), q = tl_keep(TOP); PUSH(d); PUSH(q); } pc++; break;
        case OP_POP: DROP(); pc++; break;
        case OP_ADD: {
            val a = st[L.sp - 2], b = st[L.sp - 1], x, y, r;
            if (tl_isnum(a, &x) && tl_isnum(b, &y)) {
                r = tl_add(x, y, false);
            } else if (a.t == T_LIST && b.t == T_LIST) {
                r = tl_copy(a, 1);
                for (int i = 0; r.t && i < b.l->n; i++) {
                    if (b.l->key && b.l->key[i])
                        tl_put(r, b.l->key[i]->s, b.l->key[i]->n, tl_keep(b.l->v[i]));
                    else
                        tl_push(r, tl_keep(b.l->v[i]));
                }
            } else if (a.t == T_TEXT || b.t == T_TEXT) {
                r = tl_join2(a, b);
            } else {
                tl_needs(a);
                tl_needs(b);
                r = tl_num(0);
            }
            DROP();
            DROP();
            PUSH(r);
            pc++;
            break;
        }
        case OP_SUB: case OP_MUL: case OP_DIV: case OP_MOD: case OP_INTDIV: case OP_POWER: {
            val x = tl_needs(st[L.sp - 2]), y = tl_needs(st[L.sp - 1]), r = tl_num(0);
            if (!L.how) {
                if (c[0] == OP_SUB)
                    r = tl_add(x, y, true);
                else if (c[0] == OP_MUL)
                    r = tl_mul(x, y);
                else if (c[0] == OP_DIV)
                    r = tl_divide(x, y);
                else if (c[0] == OP_POWER)
                    r = tl_power(x, y);
                else if (!x.e && !y.e && y.m) {        /* whole numbers, exactly */
                    int64_t q = x.m / y.m, m = x.m % y.m;
                    if (m && (m < 0) != (y.m < 0))
                        q--, m += y.m;
                    r = tl_num(c[0] == OP_MOD ? m : q);
                } else {
                    r = tl_floor(tl_divide(x, y));
                    if (c[0] == OP_MOD)
                        r = tl_add(x, tl_mul(r, y), true);
                }
            }
            DROP();
            DROP();
            PUSH(r);
            pc++;
            break;
        }
        case OP_NEG: {
            val x = tl_needs(TOP);
            DROP();
            x.m = -x.m;
            PUSH(x);
            pc++;
            break;
        }
        case OP_CHECKNUM: {
            val x = tl_needs(TOP);
            DROP();
            PUSH(x);
            pc++;
            break;
        }
        case OP_JOIN: {
            val r = tl_join2(st[L.sp - 2], st[L.sp - 1]);
            DROP();
            DROP();
            PUSH(r);
            pc++;
            break;
        }
        case OP_EQ: case OP_NE: case OP_HAS: case OP_IN: {
            val a = st[L.sp - 2], b = st[L.sp - 1];
            bool r = c[0] == OP_HAS ? tl_holds(a, b) : c[0] == OP_IN ? tl_holds(b, a) : tl_equal(a, b, 0) == (c[0] == OP_EQ);
            DROP();
            DROP();
            PUSH(tl_bool(r));
            pc++;
            break;
        }
        case OP_LT: case OP_LE: case OP_GT: case OP_GE: {
            val a = st[L.sp - 2], b = st[L.sp - 1], x, y;
            if (!(tl_isnum(a, &x) && tl_isnum(b, &y)) && !(a.t == T_TEXT && b.t == T_TEXT)) {
                tl_needs(a);
                tl_needs(b);
            }
            int d = tl_order(a, b);
            bool r = c[0] == OP_LT ? d < 0 : c[0] == OP_LE ? d <= 0 : c[0] == OP_GT ? d > 0 : d >= 0;
            DROP();
            DROP();
            PUSH(tl_bool(r));
            pc++;
            break;
        }
        case OP_NOT: case OP_TOBOOL: {
            bool r = tl_true(TOP) == (c[0] == OP_TOBOOL);
            DROP();
            PUSH(tl_bool(r));
            pc++;
            break;
        }
        case OP_JUMP:
            pc = c[1];
            budget -= 10;
            break;
        case OP_IFNOT: {
            bool r = tl_true(TOP);
            DROP();
            pc = r ? pc + 2 : c[1];
            break;
        }
        case OP_IFNOTKEEP: case OP_IFKEEP: {
            bool r = tl_true(TOP);
            DROP();
            if (r == (c[0] == OP_IFKEEP)) {
                PUSH(tl_bool(r));
                pc = c[1];
            } else {
                pc += 2;
            }
            break;
        }
        case OP_LIST: {
            int n = c[1], from = L.sp - 2 * n;
            val r = tl_newlist();
            for (int i = 0; i < n; i++) {
                val k = st[from + 2 * i], v = st[from + 2 * i + 1];
                if (k.t == T_TEXT)
                    tl_put(r, k.s->s, k.s->n, v);
                else
                    tl_push(r, v);
                tl_drop(&k);
            }
            L.sp = from;
            PUSH(r);
            pc += 2;
            break;
        }
        case OP_WORD: {
            int w = c[1], n = c[2];
            val r = { .t = T_NOTHING };
            if (tl_words[w].pure)
                tl_pure(w, st + L.sp - n, n, &r);
            else
                tl_do(tl_words[w].name, w, st + L.sp - n, n, &r);
            while (n--)
                DROP();
            PUSH(r);
            pc += 3;
            budget -= 20;
            break;
        }
        case OP_CALL:
            if (tl_enter(c[1], pc + 2)) {
                base = L.frame[L.deep - 1].base;
                pc = L.func[c[1]].at;
            }
            budget -= 5;
            break;
        case OP_RETURN: {
            val r = st[--L.sp];
            while (L.sp > base)
                DROP();
            pc = L.frame[--L.deep].pc;
            if (pc < 0) {
                *result = r;
                return L.how;
            }
            base = L.frame[L.deep - 1].base;
            PUSH(r);
            break;
        }
        case OP_FOR: {
            val v = tl_needs(st[base + c[1]]), step = st[base + c[1] + 2];
            int d = tl_cmp(v, st[base + c[1] + 1]);
            if (!step.m)
                tl_wrong("With a step of 0 this would never end.");
            pc = (step.m > 0 ? d <= 0 : d >= 0) ? pc + 3 : c[2];
            break;
        }
        case OP_TIMES: {
            val *v = &st[base + c[1]];
            if (tl_cmp(*v, tl_num(1)) >= 0) {
                *v = tl_add(*v, tl_num(1), true);
                pc += 3;
            } else {
                pc = c[2];
            }
            break;
        }
        case OP_EACHSTART: {
            val o = TOP, r = { .t = T_NOTHING };
            if (o.t == T_LIST) {
                r = tl_copy(o, 1);
            } else if (o.t == T_THING) {
                r = tl_thing_all((int)o.m);
            } else if (o.t == T_TEXT) {
                r = tl_newlist();
                for (int i = 0; r.t && i < o.s->n; i++)
                    tl_push(r, tl_textn(o.s->s + i, 1));
            } else {
                tl_wrong("\"for each\" goes through a list, but this is %s.", tl_kind(o));
            }
            DROP();
            tl_drop(&st[base + c[1]]);
            st[base + c[1]] = r;
            st[base + c[1] + 1] = tl_num(0);
            pc += 2;
            break;
        }
        case OP_EACH: {
            val l = st[base + c[1]];
            int64_t i = st[base + c[1] + 1].m;
            if (l.t == T_LIST && i < l.l->n) {
                tl_drop(&st[base + c[1] + 2]);
                st[base + c[1] + 2] = tl_keep(l.l->v[i]);
                st[base + c[1] + 1].m++;
                pc += 3;
            } else {
                pc = c[2];
            }
            break;
        }
        case OP_ADDTO: {
            val v = st[L.sp - 2], o = st[L.sp - 1];
            if (o.t == T_LIST)
                tl_push(o, tl_keep(v));
            else
                tl_wrong("add puts something in a list, but this is %s. Make one first, as in: scores = []", tl_kind(o));
            DROP();
            DROP();
            pc++;
            break;
        }
        case OP_DELETEAT: {
            val at = st[L.sp - 1], o = st[L.sp - 2];
            if (o.t == T_LIST) {
                int i = tl_place(o, at, false);
                if (i >= 0)
                    tl_cutitem(o.l, i);
            } else {
                tl_wrong("delete takes something out of a list, but this is %s.", tl_kind(o));
            }
            DROP();
            DROP();
            pc++;
            break;
        }
        }
        if (--budget <= 0) {
            budget = 4000;
            if (!tl_breathe() && !L.how)
                L.how = TL_STOPPED;
        }
        if (tl_full) {
            tl_full = false;
            tl_wrong("There isn't enough memory for this.");
        }
    }
    while (L.sp > first)
        DROP();
    L.deep = 0;
    return L.how;
#undef TOP
#undef PUSH
#undef DROP
}
static int tl_start(int func, int thing, struct tl_error *r)
{
    if (L.deep)
        return TL_NONE;                 /* busy: waiting, or a question is open */
    L.r = r;
    L.how = 0;
    r->line = 0;
    r->why[0] = 0;
    L.me = thing;
    val v;
    int how = tl_run(func, &v);
    tl_drop(&v);
    L.me = 0;
    L.how = 0;
    return how;
}
static int tl_which(int ev, int thing, const char *item)
{
    int of = thing ? tl_thing_of(thing) : 0;
    for (int i = 0; i < L.non; i++)
        if (L.on[i].ev == ev && (L.on[i].thing == thing || L.on[i].thing == of)) {
            struct tl_text *k = L.konst[L.on[i].item].s;
            if (!L.on[i].item ? !item || ev == EV_KEY : item && tl_is(item, (int)strlen(item), k->s))
                return i;
            if (item && L.on[i].item && ev == EV_CHOOSE) {     /* "New/N" */
                int n = k->n;
                if (n > 2 && k->s[n - 2] == '/' && tl_same(k->s, n - 2, item, (int)strlen(item)))
                    return i;
            }
        }
    return -1;
}
bool tl_has(int ev, int thing) { return L.ready && tl_which(ev, thing, NULL) >= 0; }
int tl_event(int ev, int thing, const char *item, struct tl_error *r)
{
    int i = L.ready ? tl_which(ev, thing, item) : -1;
    if (i < 0)
        return TL_NONE;
    if (ev == EV_KEY && L.on[i].item == 0)      /* `on key "a"` goes before `on key` */
        for (int k = 0; k < L.non; k++)
            if (L.on[k].ev == ev && L.on[k].item && tl_is(item, (int)strlen(item), L.konst[L.on[k].item].s->s))
                i = k;
    return tl_start(L.on[i].func, thing, r);
}
int tl_timers(void) { return L.ready ? L.ntimer : 0; }
int64_t tl_timer_ms(int i) { return L.timer[i].ms; }
int tl_timer(int i, struct tl_error *r) { return tl_start(L.timer[i].func, 0, r); }
int tl_menus(void) { return L.ready ? L.nmenu : 0; }
const char *tl_menu(int i, int item) { return item < TL_ITEMS && L.menu[i][item] ? L.konst[L.menu[i][item]].s->s : NULL; }
