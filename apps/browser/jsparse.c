/* Navigator's JavaScript: source to instructions. See js.h.
 * The parser makes a tree (kept in memory of its own, freed at the end);
 * the compiler walks it once. A variable an inner function uses is only
 * known to be one afterwards, so its instructions are put right at the end
 * of its function (patch). */

enum { T_END, T_NUM, T_STR, T_TMPL, T_ID, T_PRIV, T_REGEX, T_PUNCT, T_KEY };
/* punctuation and words: numbers of their own */
#define PUNCTS(X) X("{", LBRACE) X("}", RBRACE) X("(", LP) X(")", RP) X("[", LB) X("]", RB) X(";", SEMI) X(",", COMMA) X("~", TILDE) X(":", COLON) \
    X(">>>=", USHRA) X("...", DOTS) X("===", SEQ) X("!==", SNE) X("**=", POWA) X("<<=", SHLA) X(">>=", SHRA) X(">>>", USHR) X("&&=", ANDANDA) X("||=", ORORA) X("?" "?=", NULLA) \
    X("=>", ARROW) X("==", EQ) X("!=", NE) X("<=", LE) X(">=", GE) X("&&", ANDAND) X("||", OROR) X("?" "?", NULLISH) X("?.", OPT) X("++", INC) X("--", DEC) X("+=", ADDA) X("-=", SUBA) \
    X("*=", MULA) X("/=", DIVA) X("%=", MODA) X("&=", ANDA) X("|=", ORA) X("^=", XORA) X("<<", SHL) X(">>", SHR) X("**", POW) \
    X("=", ASSIGN) X("<", LT) X(">", GT) X("+", ADD) X("-", SUB) X("*", MUL) X("/", DIV) X("%", MOD) X("&", AND) X("|", OR) X("^", XOR) X("!", NOT) X("?", COND) X(".", DOT)
#define KEYS(X) X(break) X(case) X(catch) X(class) X(const) X(continue) X(debugger) X(delete) X(do) X(else) X(extends) X(finally) X(for) X(function) X(if) X(in) X(instanceof) \
    X(let) X(new) X(return) X(super) X(switch) X(this) X(throw) X(try) X(typeof) X(var) X(void) X(while) X(with) X(yield) X(await) X(null) X(true) X(false) X(import) X(export)
enum {
    Q_NONE,
#define X(s, n) Q_##n,
    PUNCTS(X)
#undef X
#define X(n) K_##n,
    KEYS(X)
#undef X
    Q_MANY
};
static const char *const punct_text[] = {
#define X(s, n) s,
    PUNCTS(X)
#undef X
};
static const char *const key_text[] = {
#define X(n) #n,
    KEYS(X)
#undef X
};

enum nt { N_NUM, N_STR, N_TEMPLATE, N_TAGGED, N_REGEX, N_ID, N_THIS, N_SUPER, N_NEWTARGET, N_ARRAY, N_OBJECT, N_PROP, N_HOLE, N_SPREAD, N_FUNC, N_CLASS, N_UNARY, N_UPDATE,
          N_BIN, N_LOGIC, N_ASSIGN, N_COND, N_CALL, N_NEW, N_DOT, N_INDEX, N_CHAIN, N_SEQ, N_YIELD, N_AWAIT, N_CONST, N_IMPORT,
          N_VAR, N_DECL, N_EXPR, N_IF, N_FOR, N_FORIN, N_WHILE, N_WITH, N_DO, N_RET, N_BREAK, N_CONT, N_THROW, N_TRY, N_SWITCH, N_CASE, N_BLOCK, N_LABEL, N_EMPTY };
enum { NF_OPT = 1, NF_COMPUTED = 2, NF_STATIC = 4, NF_PREFIX = 8, NF_PAREN = 16, NF_SHORT = 32, NF_METHOD = 64 };
enum { PK_INIT, PK_GET, PK_SET, PK_SPREAD, PK_FIELD, PK_BLOCK };
enum { V_VAR, V_LET, V_CONST, V_CLASS, V_FUNC, V_PARAM, V_SELF, V_SPECIAL, V_WITH };
struct nm { jsv name; struct nm *next; uint8_t kind; };
struct scope { struct nm *first, *last; };
struct node {
    uint8_t t, op, fl, kind;
    int32_t line;
    jsv v;
    struct node *a, *b, *c, *d, *next;
    struct scope *sc;
    struct fn *fn;
};
struct fn {
    jsv name;
    struct node *params, *body;         /* body: statements, or an expression */
    struct node *fields;                /* a class's own function, to set them up */
    struct scope vars, top;             /* var and parameters; let, const, class and functions of its body */
    bool arrow, async, gen, expr, method, ctor, derived, simple, decl, strict, self;
    int nparams, line;
};

struct pool { struct pool *next; size_t n, room; };
struct tok { uint8_t t; bool nl, esc; int q; double num; jsv v, raw; int at, end, line; };
struct parse {
    js *J;
    const char *s;
    int n, at, line;
    struct tok k;
    const char *name;
    struct pool *mem;
    struct fn *fn;
    struct scope *sc;
    bool bad, in_class_fields, no_in;
    jsv hold, file;
};

static void *pool(struct parse *P, size_t n)
{
    n = (n + 15) & ~(size_t)15;
    if (!P->mem || P->mem->n + n > P->mem->room) {
        size_t r = n > 8000 ? n + 64 : 16384 - 64;
        struct pool *p = mem(P->J, sizeof *p + 16 + r, false);
        if (!p) {
            static uint64_t spare[64];          /* nothing good comes of it, but P->bad is seen soon */
            P->bad = true;
            zero(spare, sizeof spare);
            return spare;
        }
        p->next = P->mem, p->n = 0, p->room = r, P->mem = p;
    }
    void *q = (uint8_t *)P->mem + 32 + P->mem->n;
    P->mem->n += n;
    return q;
}
_Static_assert(sizeof(struct pool) <= 32, "pool");

static void syntax(struct parse *P, const char *why)
{
    if (!P->bad) {
        P->bad = true;
        js_error(P->J, JS_SYNTAX, "%s (%s, line %d)", why, P->name, P->k.line);
    }
    P->k.t = T_END, P->k.q = 0;
}

static struct node *node(struct parse *P, int t, struct node *a, struct node *b)
{
    struct node *n = pool(P, sizeof *n);
    n->t = (uint8_t)t, n->a = a, n->b = b, n->line = P->k.line, n->v = JS_UNDEF;
    return n;
}

static jsv hold(struct parse *P, jsv v) { js_push(P->J, P->hold, v); return v; }

/* ---- words ---- */
static bool id_start(uint32_t c) { return (c | 32) - 'a' < 26u || c == '$' || c == '_' || (c >= 0xaa && !space16(c) && c != 0xd7 && c != 0xf7 && !(c >= 0x2010 && c <= 0x206f)); }
static bool id_part(uint32_t c) { return id_start(c) || c - '0' < 10u || c == 0x200c || c == 0x200d; }

static uint32_t peek_cp(struct parse *P, int at, int *len)
{
    uint32_t c;
    if (at >= P->n) {
        *len = 0;
        return 0;
    }
    *len = utf8_next(P->s + at, P->n - at, &c);
    return c;
}
static int hex(int c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; }

static uint32_t u_escape(struct parse *P, bool *bad)            /* after \u */
{
    uint32_t v = 0;
    const char *s = P->s;
    if (P->at < P->n && s[P->at] == '{') {
        int k = 0;
        for (P->at++; P->at < P->n && hex(s[P->at]) >= 0; P->at++, k++)
            if (v <= 0x10ffff)
                v = v * 16 + (uint32_t)hex(s[P->at]);
        *bad |= !k || v > 0x10ffff || P->at >= P->n || s[P->at] != '}';
        P->at++;
        return v;
    }
    for (int i = 0; i < 4; i++) {
        int h = P->at < P->n ? hex(s[P->at]) : -1;
        if (h < 0) {
            *bad = true;
            return 0xfffd;
        }
        v = v * 16 + (uint32_t)h, P->at++;
    }
    return v;
}

static void escape(struct parse *P, struct build *b, bool *bad)         /* after a backslash, in a string */
{
    int len;
    uint32_t c = peek_cp(P, P->at, &len);
    P->at += len;
    switch (c) {
    case 'n': b_ch(b, '\n'); break;
    case 't': b_ch(b, '\t'); break;
    case 'r': b_ch(b, '\r'); break;
    case 'b': b_ch(b, '\b'); break;
    case 'f': b_ch(b, '\f'); break;
    case 'v': b_ch(b, 11); break;
    case '\r':
        if (P->at < P->n && P->s[P->at] == '\n')
            P->at++;
        /* fall through */
    case '\n': case 0x2028: case 0x2029: P->line++; break;
    case 'x': {
        int h = P->at < P->n ? hex(P->s[P->at]) : -1, l = P->at + 1 < P->n ? hex(P->s[P->at + 1]) : -1;
        if (h < 0 || l < 0)
            *bad = true;
        else
            b_ch(b, (uint32_t)(h * 16 + l)), P->at += 2;
        break;
    }
    case 'u': b_cp(b, u_escape(P, bad)); break;
    default:
        if (c >= '0' && c <= '7') {
            int v = (int)c - '0';
            while (P->at < P->n && P->s[P->at] >= '0' && P->s[P->at] <= '7' && v * 8 + P->s[P->at] - '0' < 256)
                v = v * 8 + P->s[P->at++] - '0';
            b_ch(b, (uint32_t)v);
        } else
            b_cp(b, c);
    }
}

/* A template's next piece, up to ${ (true) or its end. */
static bool template_piece(struct parse *P, jsv *cooked, jsv *raw)
{
    struct build b = { .J = P->J }, r = { .J = P->J };
    bool bad = false, more = false;
    for (;;) {
        if (P->at >= P->n) {
            syntax(P, "a template never ends");
            break;
        }
        char c = P->s[P->at];
        if (c == '`') {
            P->at++;
            break;
        }
        if (c == '$' && P->at + 1 < P->n && P->s[P->at + 1] == '{') {
            P->at += 2, more = true;
            break;
        }
        int was = P->at;
        if (c == '\\') {
            P->at++;
            escape(P, &b, &bad);
        } else {
            uint32_t cp;
            P->at += utf8_next(P->s + P->at, P->n - P->at, &cp);
            if (cp == '\r') {
                if (P->at < P->n && P->s[P->at] == '\n')
                    continue;
                cp = '\n';
            }
            P->line += cp == '\n';
            b_cp(&b, cp);
        }
        while (was < P->at && was < P->n) {
            uint32_t cp;
            was += utf8_next(P->s + was, P->n - was, &cp);
            b_cp(&r, cp);
        }
    }
    *cooked = bad ? (mem_free(P->J, b.s), JS_UNDEF) : hold(P, b_done(&b));
    *raw = hold(P, b_done(&r));
    return more;
}

static void advance(struct parse *P)
{
    struct tok *k = &P->k;
    const char *s = P->s;
    k->nl = k->esc = false, k->q = 0;
    for (;;) {                          /* spaces and comments */
        int len;
        uint32_t c = peek_cp(P, P->at, &len);
        if (!len)
            break;
        if (c == '\n' || c == 0x2028 || c == 0x2029)
            k->nl = true, P->line++, P->at += len;
        else if (c == '\r')
            k->nl = true, P->at++;
        else if (space16(c))
            P->at += len;
        else if (c == '/' && P->at + 1 < P->n && s[P->at + 1] == '/')
            goto line;
        else if (c == '/' && P->at + 1 < P->n && s[P->at + 1] == '*') {
            for (P->at += 2; P->at < P->n && !(s[P->at] == '*' && P->at + 1 < P->n && s[P->at + 1] == '/'); P->at++)
                if (s[P->at] == '\n')
                    k->nl = true, P->line++;
            P->at += 2;
        } else if ((c == '<' && P->n - P->at > 3 && !memcmp(s + P->at, "<!--", 4)) || (c == '#' && !P->at && P->n > 1 && s[1] == '!') ||
                   (c == '-' && (k->nl || !P->at) && P->n - P->at > 2 && !memcmp(s + P->at, "-->", 3))) {
line:
            while (P->at < P->n && s[P->at] != '\n')
                P->at++;
        } else
            break;
    }
    if (P->at > P->n)
        P->at = P->n;
    k->at = P->at, k->line = P->line;
    if (P->at >= P->n || P->bad) {
        k->t = T_END, k->end = P->at;
        return;
    }
    int len;
    uint32_t c = peek_cp(P, P->at, &len);
    if (id_start(c) || c == '\\' || c == '#') {
        uint16_t small[128];
        int n = 0;
        struct build b = { .J = P->J };
        bool priv = c == '#', bad = false;
        for (bool first = true;; first = false) {
            if (c == '\\' && P->at + 1 < P->n && s[P->at + 1] == 'u')
                P->at += 2, c = u_escape(P, &bad), k->esc = true;
            else if ((first && priv) || id_part(c))
                P->at += len;
            else
                break;
            if (n < 126 && !b.n)
                n += put16(small + n, c);
            else {
                if (!b.n)
                    b_add(&b, small, n);
                b_cp(&b, c);
            }
            c = peek_cp(P, P->at, &len);
            if (!len)
                break;
        }
        k->v = b.n ? atom16(P->J, b.s, (int)b.n, NULL) : atom16(P->J, small, n, NULL);
        mem_free(P->J, b.s);
        hold(P, k->v);
        k->t = priv ? T_PRIV : T_ID;
        if (bad || (!n && !b.n))
            syntax(P, "a name that isn't one");
        if (!priv && !k->esc && n >= 2 && n <= 10 && !b.n && small[0] >= 'a')
            for (int i = 0; i < (int)(sizeof key_text / sizeof *key_text); i++) {
                int j = 0;
                while (j < n && key_text[i][j] && small[j] == (uint8_t)key_text[i][j])
                    j++;
                if (j == n && !key_text[i][j]) {
                    k->t = T_KEY, k->q = Q_NONE + 1 + (int)(sizeof punct_text / sizeof *punct_text) + i;
                    break;
                }
            }
        k->end = P->at;
        return;
    }
    char d = s[P->at], e = P->at + 1 < P->n ? s[P->at + 1] : 0;
    if ((d >= '0' && d <= '9') || (d == '.' && e >= '0' && e <= '9')) {
        k->t = T_NUM;
        int base = d == '0' ? ((e | 32) == 'x' ? 16 : (e | 32) == 'o' ? 8 : (e | 32) == 'b' ? 2 : 0) : 0;
        if (base || (d == '0' && e >= '0' && e <= '7')) {
            P->at += base ? 2 : 1;
            base = base ? base : 8;
            double v = 0;
            for (; P->at < P->n; P->at++) {
                if (s[P->at] == '_')
                    continue;
                int h = hex(s[P->at]);
                if (h < 0 || h >= base)
                    break;
                v = v * base + h;
            }
            k->num = v;
        } else {
            char t[400];
            int n = 0, a = P->at;
            for (; a < P->n && n < (int)sizeof t; a++) {
                char x = s[a];
                if (x == '_')
                    continue;
                if (!((x >= '0' && x <= '9') || x == '.' || (x | 32) == 'e' || ((x == '+' || x == '-') && n && (t[n - 1] | 32) == 'e')))
                    break;
                t[n++] = x;
            }
            int used = js_read_num(t, n, &k->num);
            for (a = P->at; used > 0; a++)
                used -= s[a] != '_';
            P->at = a;
        }
        if (P->at < P->n && s[P->at] == 'n')
            P->at++;                    /* a big integer: as near as a number can be */
        else if (P->at < P->n && id_start((uint8_t)s[P->at]))
            syntax(P, "a number with letters in it");
        k->end = P->at;
        return;
    }
    if (d == '"' || d == '\'') {
        struct build b = { .J = P->J };
        bool bad = false;
        for (P->at++;;) {
            if (P->at >= P->n || s[P->at] == '\n') {
                bad = true;
                break;
            }
            if (s[P->at] == d) {
                P->at++;
                break;
            }
            if (s[P->at] == '\\') {
                P->at++, k->esc = true;
                escape(P, &b, &bad);
                continue;
            }
            uint32_t cp;
            P->at += utf8_next(s + P->at, P->n - P->at, &cp);
            b_cp(&b, cp);
        }
        k->t = T_STR, k->v = hold(P, b_done(&b)), k->end = P->at;
        if (bad)
            syntax(P, "a string never ends");
        return;
    }
    if (d == '`') {
        P->at++;
        k->t = T_TMPL, k->end = P->at;
        return;
    }
    for (int i = 0; i < (int)(sizeof punct_text / sizeof *punct_text); i++) {
        const char *p = punct_text[i];
        int j = 0;
        while (p[j] && P->at + j < P->n && s[P->at + j] == p[j])
            j++;
        if (p[j] || !j)
            continue;
        if (i + 1 == Q_OPT && P->at + 2 < P->n && s[P->at + 2] >= '0' && s[P->at + 2] <= '9')
            continue;                   /* a ?.5 : b */
        k->t = T_PUNCT, k->q = i + 1, P->at += j, k->end = P->at;
        return;
    }
    syntax(P, "a character that means nothing here");
}

static void regex_token(struct parse *P)        /* the '/' or '/=' just read begins one */
{
    int a = P->k.at + 1, i = a;
    bool set = false;
    for (; i < P->n && (P->s[i] != '/' || set); i++) {
        if (P->s[i] == '\\')
            i++;
        else if (P->s[i] == '[')
            set = true;
        else if (P->s[i] == ']')
            set = false;
        else if (P->s[i] == '\n')
            break;
    }
    if (i >= P->n || P->s[i] != '/') {
        syntax(P, "a regular expression never ends");
        return;
    }
    int f = ++i;
    while (i < P->n && id_part((uint8_t)P->s[i]) && (uint8_t)P->s[i] < 128)
        i++;
    P->k.t = T_REGEX, P->k.q = 0;
    P->k.v = hold(P, js_str(P->J, P->s + a, f - 1 - a)), P->k.raw = hold(P, js_str(P->J, P->s + f, i - f));
    P->at = P->k.end = i;
}

static bool is(struct parse *P, int q) { return P->k.q == q; }
static bool eat(struct parse *P, int q)
{
    if (P->k.q != q)
        return false;
    advance(P);
    return true;
}
static void need(struct parse *P, int q)
{
    if (!eat(P, q)) {
        char t[60];
        const char *w = q <= (int)(sizeof punct_text / sizeof *punct_text) ? punct_text[q - 1] : key_text[q - 1 - (int)(sizeof punct_text / sizeof *punct_text)];
        int n = 0;
        for (const char *a = "expected "; *a; a++)
            t[n++] = *a;
        while (*w && n < 58)
            t[n++] = *w++;
        t[n] = 0;
        syntax(P, t);
    }
}
static bool is_word(struct parse *P, int a) { return P->k.t == T_ID && P->k.v == P->J->name[a] && !P->k.esc; }
static void semi(struct parse *P)
{
    if (!eat(P, Q_SEMI) && !is(P, Q_RBRACE) && P->k.t != T_END && !P->k.nl)
        syntax(P, "something is missing here");
}
/* Words that are names where they aren't needed as words. */
static bool is_name(struct parse *P)
{
    return P->k.t == T_ID || is(P, K_let) || (is(P, K_yield) && !(P->fn->gen || P->fn->strict)) || (is(P, K_await) && !P->fn->async);
}
static jsv name_(struct parse *P)
{
    jsv v = P->k.v;
    if (!is_name(P))
        syntax(P, "expected a name");
    else
        advance(P);
    return v;
}

static void declare(struct parse *P, struct scope *s, jsv name, int kind)
{
    for (struct nm *n = s->first; n; n = n->next)
        if (n->name == name) {
            if (kind == V_LET || kind == V_CONST || kind == V_CLASS || n->kind == V_LET || n->kind == V_CONST || n->kind == V_CLASS)
                syntax(P, "a name declared twice");
            if (kind == V_FUNC && n->kind == V_VAR)
                n->kind = V_FUNC;
            return;
        }
    struct nm *n = pool(P, sizeof *n);
    n->name = name, n->kind = (uint8_t)kind, n->next = NULL;
    if (s->last)
        s->last->next = n;
    else
        s->first = n;
    s->last = n;
}
static void declare_pattern(struct parse *P, struct node *t, int kind)
{
    if (!t || P->bad)
        return;
    switch (t->t) {
    case N_ID: declare(P, kind == V_VAR || kind == V_PARAM ? &P->fn->vars : P->sc, t->v, kind); break;
    case N_ASSIGN: declare_pattern(P, t->a, kind); break;
    case N_SPREAD: declare_pattern(P, t->a, kind); break;
    case N_ARRAY:
        for (struct node *e = t->a; e; e = e->next)
            declare_pattern(P, e, kind);
        break;
    case N_OBJECT:
        for (struct node *e = t->a; e; e = e->next)
            declare_pattern(P, e->b, kind);
        break;
    case N_HOLE: break;
    default: syntax(P, "that can't be given a value");
    }
}

static struct node *expression(struct parse *P), *assign(struct parse *P), *statement(struct parse *P), *unary(struct parse *P);
static struct node *statements(struct parse *P, int until);

struct was { struct fn *fn; struct scope *sc; bool fields, no_in; };
static struct was enter(struct parse *P, struct fn *f)
{
    struct was w = { P->fn, P->sc, P->in_class_fields, P->no_in };
    f->strict |= w.fn && w.fn->strict;
    P->fn = f, P->sc = &f->top, P->in_class_fields = false, P->no_in = false;
    return w;
}
static void leave(struct parse *P, struct was w) { P->fn = w.fn, P->sc = w.sc, P->in_class_fields = w.fields, P->no_in = w.no_in; }

static struct node *target(struct parse *P)     /* a name or a pattern, in a declaration */
{
    if (is(P, Q_LB) || is(P, Q_LBRACE))
        return unary(P);
    struct node *n = node(P, N_ID, NULL, NULL);
    n->v = name_(P);
    return n;
}
static void fn_body(struct parse *P, struct fn *f)
{
    need(P, Q_LBRACE);
    while (P->k.t == T_STR && !P->bad) {        /* "use strict" */
        if (!P->k.esc && str_is(P->J, P->k.v, "use strict"))
            f->strict = true;
        struct node *e = expression(P), *x = node(P, N_EXPR, e, NULL);
        semi(P);
        if (e->t != N_STR) {
            x->next = NULL, f->body = x;
            break;
        }
    }
    struct node *rest = statements(P, Q_RBRACE);
    if (f->body)
        f->body->next = rest;
    else
        f->body = rest;
    /* the closing brace belongs to the function around it */
}
static void fn_params(struct parse *P, struct fn *f)
{
    struct node **at = &f->params;
    need(P, Q_LP);
    f->simple = true;
    bool counting = true;
    while (!is(P, Q_RP) && !P->bad) {
        struct node *t;
        if (eat(P, Q_DOTS))
            t = node(P, N_SPREAD, target(P), NULL), f->simple = counting = false;
        else {
            t = target(P);
            if (t->t != N_ID)
                f->simple = false;
            if (eat(P, Q_ASSIGN))
                t = node(P, N_ASSIGN, t, assign(P)), t->op = Q_ASSIGN, f->simple = counting = false;
            f->nparams += counting;
        }
        declare_pattern(P, t, V_PARAM);
        *at = t, at = &t->next;
        if (!is(P, Q_RP))
            need(P, Q_COMMA);
    }
    need(P, Q_RP);
}
static struct node *function(struct parse *P, struct fn *f)     /* from its ( on */
{
    struct node *n = node(P, N_FUNC, NULL, NULL);
    n->fn = f, f->line = P->k.line;
    if (deep(P->J))
        syntax(P, "too deep");
    struct was w = enter(P, f);
    fn_params(P, f);
    fn_body(P, f);
    leave(P, w);
    need(P, Q_RBRACE);
    
    return n;
}
static struct fn *new_fn(struct parse *P)
{
    struct fn *f = pool(P, sizeof *f);
    f->name = P->J->name[A_empty], f->simple = true;
    return f;
}
/* Names from an expression that turned out to be an arrow's parameters. */
static struct node *arrow(struct parse *P, struct node *params, bool async)
{
    struct fn *f = new_fn(P);
    struct node *n = node(P, N_FUNC, NULL, NULL);
    n->fn = f, f->arrow = true, f->async = async, f->line = P->k.line, f->params = params;
    if (P->k.nl)
        syntax(P, "a new line before =>");
    advance(P);
    bool no_in = P->no_in;
    struct was w = enter(P, f);
    bool counting = true;
    for (struct node *p = params; p; p = p->next) {
        if (p->t != N_ID)
            f->simple = false;
        if (p->t == N_ASSIGN || p->t == N_SPREAD)
            counting = false;
        f->nparams += counting;
        declare_pattern(P, p, V_PARAM);
    }
    if (deep(P->J))
        syntax(P, "too deep");
    if (is(P, Q_LBRACE)) {
        fn_body(P, f);
        leave(P, w);
        need(P, Q_RBRACE);
    } else {
        P->no_in = no_in;
        f->expr = true, f->body = assign(P);
        leave(P, w);
    }
    
    return n;
}

static struct node *prop_key(struct parse *P, bool *computed)
{
    struct node *k = node(P, N_STR, NULL, NULL);
    *computed = false;
    switch (P->k.t) {
    case T_ID: case T_KEY: case T_PRIV: k->v = P->k.v; advance(P); break;
    case T_STR: k->v = hold(P, atom_of(P->J, P->k.v)); advance(P); break;
    case T_NUM: k->v = hold(P, atom_of(P->J, num_str(P->J, P->k.num))); advance(P); break;
    default:
        if (eat(P, Q_LB)) {
            bool no = P->no_in;
            P->no_in = false;
            k = assign(P), *computed = true;
            P->no_in = no;
            need(P, Q_RB);
        } else
            syntax(P, "expected a property's name");
    }
    return k;
}
static bool key_follows(struct parse *P) { return P->k.t == T_ID || P->k.t == T_KEY || P->k.t == T_STR || P->k.t == T_NUM || P->k.t == T_PRIV || is(P, Q_LB); }

/* get x() {}, async *x() {}, x() {}: what an object and a class have in common. */
static struct node *member(struct parse *P, bool in_class)
{
    struct node *p = node(P, N_PROP, NULL, NULL);
    struct fn *f = new_fn(P);
    bool computed = false;
    p->kind = PK_INIT;
    f->method = true;
    struct node *key = NULL;
    if (is_word(P, A_get) || is_word(P, A_set) || is_word(P, A_async)) {
        int kind = is_word(P, A_get) ? PK_GET : is_word(P, A_set) ? PK_SET : PK_INIT;
        key = node(P, N_STR, NULL, NULL), key->v = P->k.v;
        struct node *id = node(P, N_ID, NULL, NULL);
        id->v = P->k.v;
        advance(P);
        bool word = key_follows(P) || (kind == PK_INIT && is(P, Q_MUL));
        if (word && in_class && P->k.nl && kind == PK_INIT)
            word = false;
        if (word) {
            key = NULL;
            if (kind == PK_INIT)
                f->async = true;
            else
                p->kind = (uint8_t)kind;
        } else if (!in_class && (is(P, Q_COMMA) || is(P, Q_RBRACE) || is(P, Q_ASSIGN)))
            p->b = id;
    }
    if (!key && eat(P, Q_MUL))
        f->gen = true;
    if (!key) {
        struct node *id = is_name(P) ? node(P, N_ID, NULL, NULL) : NULL;
        if (id)
            id->v = P->k.v;
        key = prop_key(P, &computed);
        if (!in_class && p->kind == PK_INIT && !f->async && !f->gen && (is(P, Q_COMMA) || is(P, Q_RBRACE) || is(P, Q_ASSIGN))) {
            if (!id)
                syntax(P, "expected a value");
            p->b = id;
        }
    }
    p->a = key;
    if (computed)
        p->fl |= NF_COMPUTED;
    if (p->b) {                         /* { a } and { a = 1 } */
        p->fl |= NF_SHORT;
        if (eat(P, Q_ASSIGN))
            p->b = node(P, N_ASSIGN, p->b, assign(P)), p->b->op = Q_ASSIGN;
        return p;
    }
    if (is(P, Q_LP)) {
        if (!computed)
            f->name = key->v;
        if (in_class && !computed && !(p->fl & NF_STATIC) && key->v == P->J->name[A_constructor])
            f->ctor = true, f->name = P->J->name[A_empty];      /* (the class's name, if it has one) */
        p->b = function(P, f);
        p->fl |= NF_METHOD;
    } else if (p->kind != PK_INIT || f->async || f->gen)
        syntax(P, "expected (");
    return p;
}

static struct node *object(struct parse *P)
{
    struct node *o = node(P, N_OBJECT, NULL, NULL), **at = &o->a;
    bool no = P->no_in;
    P->no_in = false;
    need(P, Q_LBRACE);
    while (!is(P, Q_RBRACE) && !P->bad) {
        struct node *p;
        if (eat(P, Q_DOTS)) {
            p = node(P, N_PROP, NULL, NULL), p->kind = PK_SPREAD;
            p->b = assign(P);
        } else {
            p = member(P, false);
            if (!p->b) {
                need(P, Q_COLON);
                p->b = assign(P);
            }
        }
        *at = p, at = &p->next;
        if (!is(P, Q_RBRACE))
            need(P, Q_COMMA);
    }
    P->no_in = no;
    need(P, Q_RBRACE);
    return o;
}
static struct node *list(struct parse *P, int end)      /* an array's or a call's */
{
    struct node *first = NULL, **at = &first;
    bool no = P->no_in;
    P->no_in = false;
    while (!is(P, end) && !P->bad) {
        struct node *e;
        if (end == Q_RB && is(P, Q_COMMA)) {
            e = node(P, N_HOLE, NULL, NULL);
            advance(P);
            *at = e, at = &e->next;
            continue;
        }
        e = eat(P, Q_DOTS) ? node(P, N_SPREAD, assign(P), NULL) : assign(P);
        if (e->next)                    /* a tree's node is in one list */
            e = node(P, N_SEQ, e, NULL);
        *at = e, at = &e->next;
        if (!is(P, end))
            need(P, Q_COMMA);
    }
    P->no_in = no;
    need(P, end);
    return first;
}
static struct node *template(struct parse *P)           /* its ` is read */
{
    struct node *t = node(P, N_TEMPLATE, NULL, NULL), **at = &t->a;
    for (;;) {
        struct node *s = node(P, N_STR, NULL, NULL);
        jsv raw;
        bool more = template_piece(P, &s->v, &raw);
        struct node *r = node(P, N_STR, NULL, NULL);
        r->v = raw, s->b = r;
        *at = s, at = &s->next;
        advance(P);
        if (!more || P->bad)
            return t;
        bool no = P->no_in;
        P->no_in = false;
        struct node *e = expression(P);
        P->no_in = no;
        if (!is(P, Q_RBRACE))
            syntax(P, "expected }");
        e = node(P, N_SEQ, e, NULL);
        *at = e, at = &e->next;
        /* P->at is just past the } : the piece goes on from there */
    }
}
static struct node *class(struct parse *P, bool decl)   /* class is read */
{
    struct node *c = node(P, N_CLASS, NULL, NULL), **at = &c->c;
    c->v = JS_UNDEF;
    if (is_name(P) && !is(P, K_extends))
        c->v = name_(P);
    else if (decl)
        syntax(P, "expected a name");
    c->sc = pool(P, sizeof *c->sc);
    if (c->v != JS_UNDEF)
        declare(P, c->sc, c->v, V_CONST);
    if (deep(P->J))
        syntax(P, "too deep");
    bool strict = P->fn->strict;
    P->fn->strict = true;
    if (eat(P, K_extends))
        c->b = unary(P);
    need(P, Q_LBRACE);
    struct fn *ff = new_fn(P), *sf = new_fn(P);         /* the functions that set up fields: each object's, and the class's */
    struct node **fat = &ff->body, **sat = &sf->body;
    ff->method = sf->method = ff->strict = sf->strict = true;
    while (!is(P, Q_RBRACE) && !P->bad) {
        if (eat(P, Q_SEMI))
            continue;
        bool stat = false;
        struct node *p = NULL;
        if (is_word(P, A_static)) {
            struct node *key = node(P, N_STR, NULL, NULL);
            key->v = P->k.v;
            advance(P);
            if (is(P, Q_LP)) {
                struct fn *f = new_fn(P);
                f->method = true, f->name = key->v;
                p = node(P, N_PROP, key, function(P, f)), p->fl = NF_METHOD;
            } else if (is(P, Q_ASSIGN) || is(P, Q_SEMI) || is(P, Q_RBRACE))
                p = node(P, N_PROP, key, NULL);
            else if (is(P, Q_LBRACE)) {
                struct was w = enter(P, sf);
                struct node *b = node(P, N_BLOCK, NULL, NULL);
                b->sc = pool(P, sizeof *b->sc);
                P->sc = b->sc;
                advance(P);
                b->a = statements(P, Q_RBRACE);
                leave(P, w);
                need(P, Q_RBRACE);
                *sat = b, sat = &b->next;
                continue;
            } else
                stat = true;
        }
        if (!p)
            p = member(P, true);
        if (stat) {
            p->fl |= NF_STATIC;
            if (p->b)
                p->b->fn->ctor = false;
        }
        if (!p->b) {                    /* a field */
            p->kind = PK_FIELD;
            struct was w = enter(P, stat ? sf : ff);
            P->in_class_fields = true;
            if (eat(P, Q_ASSIGN))
                p->b = assign(P);
            if (!(p->fl & NF_COMPUTED) && p->b && p->b->t == N_FUNC && p->b->fn->name == P->J->name[A_empty])
                p->b->fn->name = p->a->v;
            leave(P, w);
            semi(P);
            struct node *x = node(P, N_PROP, p->a, p->b);
            x->kind = PK_FIELD, x->fl = p->fl;
            if (stat)
                *sat = x, sat = &x->next;
            else
                *fat = x, fat = &x->next;
            if (!(p->fl & NF_COMPUTED))
                continue;
            x->d = p;                   /* its name is worked out once, where the class is */
        }
        if (p->b && p->b->t == N_FUNC && p->b->fn->ctor && p->kind != PK_FIELD) {
            p->b->fn->derived = c->b != NULL;
            c->a = p->b;
            continue;
        }
        *at = p, at = &p->next;
    }
    need(P, Q_RBRACE);
    P->fn->strict = strict;
    
    if (!c->a) {
        struct fn *f = new_fn(P);
        f->ctor = f->method = f->strict = true, f->derived = c->b != NULL;
        c->a = node(P, N_FUNC, NULL, NULL), c->a->fn = f;
        if (c->b) {                     /* constructor(...args) { super(...args) } */
            struct node *id = node(P, N_ID, NULL, NULL), *id2 = node(P, N_ID, NULL, NULL);
            id->v = id2->v = P->J->name[A_arguments];
            struct node *call = node(P, N_CALL, node(P, N_SUPER, NULL, NULL), node(P, N_SPREAD, id, NULL));
            f->body = node(P, N_EXPR, call, NULL);
        }
    }
    if (c->v != JS_UNDEF)
        c->a->fn->name = c->v;
    c->a->fn->fields = ff->body ? node(P, N_FUNC, NULL, NULL) : NULL;
    if (ff->body)
        c->a->fn->fields->fn = ff;
    if (sf->body)
        c->d = node(P, N_FUNC, NULL, NULL), c->d->fn = sf;
    return c;
}

static struct node *primary(struct parse *P)
{
    struct node *n;
    struct tok k = P->k;
    switch (k.t) {
    case T_NUM: n = node(P, N_NUM, NULL, NULL), n->v = js_num(k.num); advance(P); return n;
    case T_STR: n = node(P, N_STR, NULL, NULL), n->v = k.v; advance(P); return n;
    case T_TMPL: return template(P);
    case T_PRIV: n = node(P, N_STR, NULL, NULL), n->v = k.v; advance(P); return n;     /* #x in o */
    case T_ID:
        n = node(P, N_ID, NULL, NULL), n->v = k.v;
        advance(P);
        if (k.v == P->J->name[A_async] && !k.esc && !P->k.nl) {
            if (is(P, K_function)) {
                advance(P);
                struct fn *f = new_fn(P);
                f->async = true, f->gen = eat(P, Q_MUL);
                if (!is(P, Q_LP))
                    f->name = name_(P), f->self = true;
                return function(P, f);
            }
            if (is_name(P) && !is(P, Q_ARROW)) {        /* async x => */
                struct node *p = node(P, N_ID, NULL, NULL);
                p->v = name_(P);
                if (!is(P, Q_ARROW))
                    syntax(P, "expected =>");
                return arrow(P, p, true);
            }
            if (is(P, Q_LP)) {          /* async (x) =>, or a call of something called async */
                advance(P);
                struct node *l = list(P, Q_RP);
                if (is(P, Q_ARROW) && !P->k.nl)
                    return arrow(P, l, true);
                return node(P, N_CALL, n, l);
            }
        }
        return is(P, Q_ARROW) && !P->k.nl ? arrow(P, n, false) : n;
    default: break;
    }
    switch (k.q) {
    case Q_LP: {
        advance(P);
        struct node *first = NULL, **at = &first;
        bool must = false, no = P->no_in;
        int count = 0;
        P->no_in = false;
        while (!is(P, Q_RP) && !P->bad) {
            struct node *e;
            if (eat(P, Q_DOTS))
                e = node(P, N_SPREAD, target(P), NULL), must = true;
            else
                e = assign(P);
            if (e->next)
                e = node(P, N_SEQ, e, NULL);
            *at = e, at = &e->next, count++;
            if (is(P, Q_RP))
                break;
            need(P, Q_COMMA);
            must |= is(P, Q_RP);
        }
        P->no_in = no;
        need(P, Q_RP);
        if (is(P, Q_ARROW))
            return arrow(P, first, false);
        if (!count || must) {
            syntax(P, "expected =>");
            return node(P, N_CONST, NULL, NULL);
        }
        if (count == 1) {
            first->fl |= NF_PAREN;
            return first;
        }
        n = node(P, N_SEQ, first, NULL), n->fl = NF_PAREN;
        return n;
    }
    case Q_LB: advance(P); n = node(P, N_ARRAY, NULL, NULL), n->a = list(P, Q_RB); return n;
    case Q_LBRACE: return object(P);
    case Q_DIV: case Q_DIVA:
        regex_token(P);
        n = node(P, N_REGEX, NULL, NULL), n->v = P->k.v;
        n->a = node(P, N_STR, NULL, NULL), n->a->v = P->k.raw;
        advance(P);
        return n;
    case K_function: {
        advance(P);
        struct fn *f = new_fn(P);
        f->gen = eat(P, Q_MUL);
        if (!is(P, Q_LP)) {
            f->name = P->k.v, f->self = true;
            if (P->k.t != T_ID && P->k.t != T_KEY)
                syntax(P, "expected a name");
            advance(P);
        }
        return function(P, f);
    }
    case K_class: advance(P); return class(P, false);
    case K_this: advance(P); return node(P, N_THIS, NULL, NULL);
    case K_super: advance(P); return node(P, N_SUPER, NULL, NULL);
    case K_null: advance(P); n = node(P, N_CONST, NULL, NULL), n->v = JS_NULL; return n;
    case K_true: advance(P); n = node(P, N_CONST, NULL, NULL), n->v = JS_TRUE; return n;
    case K_false: advance(P); n = node(P, N_CONST, NULL, NULL), n->v = JS_FALSE; return n;
    case K_import: advance(P); return node(P, N_IMPORT, NULL, NULL);
    default:
        if (is_name(P)) {
            n = node(P, N_ID, NULL, NULL), n->v = k.v;
            advance(P);
            return is(P, Q_ARROW) && !P->k.nl ? arrow(P, n, false) : n;
        }
        syntax(P, k.t == T_END ? "it ends too soon" : "something that doesn't belong here");
        return node(P, N_CONST, NULL, NULL);
    }
}
static struct node *postfix(struct parse *P, bool calls)        /* a.b[c](d) */
{
    struct node *e;
    if (is(P, K_new)) {
        int line = P->k.line;
        advance(P);
        if (eat(P, Q_DOT)) {
            if (!is_word(P, A_target))
                syntax(P, "expected target");
            advance(P);
            e = node(P, N_NEWTARGET, NULL, NULL);
        } else {
            if (deep(P->J))
                syntax(P, "too deep");
            e = node(P, N_NEW, postfix(P, false), NULL), e->line = line;
            if (eat(P, Q_LP))
                e->b = list(P, Q_RP);
            
        }
    } else
        e = primary(P);
    if (e->t == N_FUNC && e->fn->arrow && !(e->fl & NF_PAREN))
        return e;
    bool chain = false;
    while (!P->bad) {
        struct node *n;
        int line = P->k.line;
        if (is(P, Q_DOT) || (is(P, Q_OPT) && calls)) {
            bool opt = is(P, Q_OPT);
            advance(P);
            chain |= opt;
            if (opt && eat(P, Q_LP))
                n = node(P, N_CALL, e, list(P, Q_RP));
            else if (opt && eat(P, Q_LB)) {
                n = node(P, N_INDEX, e, expression(P));
                need(P, Q_RB);
            } else {
                n = node(P, N_DOT, e, NULL), n->v = P->k.v;
                if (P->k.t != T_ID && P->k.t != T_KEY && P->k.t != T_PRIV)
                    syntax(P, "expected a property's name");
                advance(P);
            }
            n->fl = opt ? NF_OPT : 0;
        } else if (is(P, Q_LB)) {
            advance(P);
            bool no = P->no_in;
            P->no_in = false;
            n = node(P, N_INDEX, e, expression(P));
            P->no_in = no;
            need(P, Q_RB);
        } else if (is(P, Q_LP) && calls) {
            advance(P);
            n = node(P, N_CALL, e, list(P, Q_RP));
        } else if (P->k.t == T_TMPL)
            n = node(P, N_TAGGED, e, template(P));
        else
            break;
        n->line = line;
        e = n;
    }
    return chain ? node(P, N_CHAIN, e, NULL) : e;
}
static bool can_take(struct node *e, bool patterns)
{
    return e->t == N_ID || e->t == N_DOT || e->t == N_INDEX || (patterns && !(e->fl & NF_PAREN) && (e->t == N_ARRAY || e->t == N_OBJECT));
}
static struct node *unary(struct parse *P)
{
    int q = P->k.q, line = P->k.line;
    struct node *n;
    if (deep(P->J))
        syntax(P, "too deep");
    if (q == Q_NOT || q == Q_TILDE || q == Q_ADD || q == Q_SUB || q == K_typeof || q == K_void || q == K_delete) {
        advance(P);
        n = node(P, N_UNARY, unary(P), NULL), n->op = (uint8_t)q;
    } else if (q == Q_INC || q == Q_DEC) {
        advance(P);
        n = node(P, N_UPDATE, unary(P), NULL), n->op = (uint8_t)q, n->fl = NF_PREFIX;
        if (!can_take(n->a, false))
            syntax(P, "that can't be given a value");
    } else if (q == K_await && P->fn->async) {
        advance(P);
        n = node(P, N_AWAIT, unary(P), NULL);
    } else {
        n = postfix(P, true);
        if ((is(P, Q_INC) || is(P, Q_DEC)) && !P->k.nl) {
            if (!can_take(n, false))
                syntax(P, "that can't be given a value");
            int op = P->k.q;
            n = node(P, N_UPDATE, n, NULL), n->op = (uint8_t)op;
            advance(P);
        }
        if (is(P, Q_POW)) {
            advance(P);
            n = node(P, N_BIN, n, unary(P)), n->op = Q_POW;
        }
    }
    n->line = line;
    
    return n;
}
static int rank(struct parse *P)
{
    switch (P->k.q) {
    case Q_NULLISH: return 1;
    case Q_OROR: return 2;
    case Q_ANDAND: return 3;
    case Q_OR: return 4;
    case Q_XOR: return 5;
    case Q_AND: return 6;
    case Q_EQ: case Q_NE: case Q_SEQ: case Q_SNE: return 7;
    case K_in: return P->no_in ? 0 : 8;
    case Q_LT: case Q_GT: case Q_LE: case Q_GE: case K_instanceof: return 8;
    case Q_SHL: case Q_SHR: case Q_USHR: return 9;
    case Q_ADD: case Q_SUB: return 10;
    case Q_MUL: case Q_DIV: case Q_MOD: return 11;
    }
    return 0;
}
static struct node *binary(struct parse *P, int least)
{
    struct node *l = unary(P);
    for (int r; (r = rank(P)) >= least && r && !P->bad;) {
        int q = P->k.q, line = P->k.line;
        advance(P);
        if (deep(P->J))
            syntax(P, "too deep");
        struct node *rt = binary(P, r + 1);
        
        l = node(P, r <= 3 ? N_LOGIC : N_BIN, l, rt), l->op = (uint8_t)q, l->line = line;
    }
    return l;
}
static struct node *assign(struct parse *P)
{
    struct node *n;
    int line = P->k.line;
    if (deep(P->J))
        syntax(P, "too deep");
    if (is(P, K_yield) && P->fn->gen) {
        advance(P);
        n = node(P, N_YIELD, NULL, NULL);
        if (!P->k.nl) {
            if (eat(P, Q_MUL))
                n->op = 1, n->a = assign(P);
            else if (!is(P, Q_RP) && !is(P, Q_RB) && !is(P, Q_RBRACE) && !is(P, Q_COMMA) && !is(P, Q_SEMI) && !is(P, Q_COLON) && !is(P, K_in) && P->k.t != T_END)
                n->a = assign(P);
        }
        
        return n;
    }
    n = binary(P, 1);
    if (is(P, Q_COND)) {
        advance(P);
        bool no = P->no_in;
        P->no_in = false;
        struct node *c = node(P, N_COND, n, assign(P));
        P->no_in = no;
        need(P, Q_COLON);
        c->c = assign(P), n = c;
    } else {
        int q = P->k.q;
        if (q == Q_ASSIGN || (q >= Q_ADDA && q <= Q_XORA) || q == Q_POWA || q == Q_SHLA || q == Q_SHRA || q == Q_USHRA || q == Q_ANDANDA || q == Q_ORORA || q == Q_NULLA) {
            if (!can_take(n, q == Q_ASSIGN))
                syntax(P, "that can't be given a value");
            advance(P);
            n = node(P, N_ASSIGN, n, assign(P)), n->op = (uint8_t)q;
        }
    }
    n->line = line;
    
    return n;
}
static struct node *expression(struct parse *P)
{
    struct node *e = assign(P);
    if (!is(P, Q_COMMA))
        return e;
    struct node *s = node(P, N_SEQ, e, NULL), **at = &e->next;
    while (eat(P, Q_COMMA) && !P->bad) {
        e = assign(P);
        if (e->next)
            e = node(P, N_SEQ, e, NULL);
        *at = e, at = &e->next;
    }
    return s;
}

/* ---- statements ---- */
static struct node *declaration(struct parse *P, int kind, bool in_for)         /* var, let or const is read */
{
    struct node *v = node(P, N_VAR, NULL, NULL), **at = &v->a;
    v->kind = (uint8_t)kind;
    do {
        struct node *t = target(P), *d = node(P, N_DECL, t, NULL);
        declare_pattern(P, t, kind);
        if (eat(P, Q_ASSIGN))
            d->b = assign(P);
        else if (!in_for && (t->t != N_ID || kind == V_CONST))
            syntax(P, "expected a value");
        *at = d, at = &d->next;
    } while (eat(P, Q_COMMA) && !P->bad);
    return v;
}
static struct node *block(struct parse *P)
{
    struct node *b = node(P, N_BLOCK, NULL, NULL);
    struct scope *was = P->sc;
    b->sc = pool(P, sizeof *b->sc);
    need(P, Q_LBRACE);
    P->sc = b->sc;
    b->a = statements(P, Q_RBRACE);
    P->sc = was;
    need(P, Q_RBRACE);
    return b;
}
static bool let_starts(struct parse *P)         /* let as a declaration: a name, [ or { follows */
{
    int i = P->k.end;
    while (i < P->n && (space16((uint8_t)P->s[i]) && (uint8_t)P->s[i] < 128))
        i++;
    if (i >= P->n)
        return false;
    uint32_t c;
    utf8_next(P->s + i, P->n - i, &c);
    if (P->n - i > 2 && P->s[i] == 'i' && P->s[i + 1] == 'n' && !id_part((uint8_t)P->s[i + 2]))
        return false;
    return id_start(c) || c == '[' || c == '{' || c == '\\';
}
static struct node *fn_decl(struct parse *P, bool async)        /* function is read */
{
    struct fn *f = new_fn(P);
    f->async = async, f->gen = eat(P, Q_MUL), f->decl = true;
    f->name = name_(P);
    bool top = P->sc == &P->fn->top;
    declare(P, top ? &P->fn->vars : P->sc, f->name, V_FUNC);
    if (!top && !P->fn->strict && !f->async && !f->gen)
        declare(P, &P->fn->vars, f->name, V_VAR);
    return function(P, f);
}
static struct node *statement(struct parse *P)
{
    struct node *n;
    struct tok k = P->k;
    int line = k.line;
    if (deep(P->J))
        syntax(P, "too deep");
    switch (k.q) {
    case Q_LBRACE: n = block(P); break;
    case Q_SEMI: advance(P); n = node(P, N_EMPTY, NULL, NULL); break;
    case K_var: case K_const: advance(P); n = declaration(P, k.q == K_var ? V_VAR : V_CONST, false); semi(P); break;
    case K_function: advance(P); n = fn_decl(P, false); break;
    case K_class: {
        advance(P);
        struct node *c = class(P, true), *d = node(P, N_ID, NULL, NULL);
        d->v = c->v;
        if (!P->bad)
            declare(P, P->sc, c->v, V_CLASS);
        n = node(P, N_VAR, node(P, N_DECL, d, c), NULL), n->kind = V_LET;
        break;
    }
    case K_if:
        advance(P);
        need(P, Q_LP);
        n = node(P, N_IF, expression(P), NULL);
        need(P, Q_RP);
        n->b = statement(P);
        if (eat(P, K_else))
            n->c = statement(P);
        break;
    case K_with:
        if (P->fn->strict)
            syntax(P, "'with' isn't allowed in strict code");
        advance(P);
        need(P, Q_LP);
        n = node(P, N_WITH, expression(P), NULL);
        need(P, Q_RP);
        n->d = statement(P);
        break;
    case K_while:
        advance(P);
        need(P, Q_LP);
        n = node(P, N_WHILE, expression(P), NULL);
        need(P, Q_RP);
        n->d = statement(P);
        break;
    case K_do:
        advance(P);
        n = node(P, N_DO, NULL, NULL);
        n->d = statement(P);
        need(P, K_while);
        need(P, Q_LP);
        n->a = expression(P);
        need(P, Q_RP);
        eat(P, Q_SEMI);
        break;
    case K_for: {
        advance(P);
        bool aw = P->fn->async && eat(P, K_await);
        need(P, Q_LP);
        struct scope *was = P->sc, *sc = pool(P, sizeof *sc);
        P->sc = sc;
        struct node *init = NULL;
        P->no_in = true;
        if (is(P, K_var) || is(P, K_const) || (is(P, K_let) && let_starts(P))) {
            int kind = is(P, K_var) ? V_VAR : is(P, K_const) ? V_CONST : V_LET;
            advance(P);
            init = declaration(P, kind, true);
        } else if (!is(P, Q_SEMI))
            init = expression(P);
        P->no_in = false;
        bool of = is_word(P, A_of);
        if (init && (of || is(P, K_in))) {
            advance(P);
            n = node(P, N_FORIN, init, of ? assign(P) : expression(P)), n->op = of ? aw ? 2 : 1 : 0;
        } else {
            n = node(P, N_FOR, init, NULL);
            need(P, Q_SEMI);
            if (!is(P, Q_SEMI))
                n->b = expression(P);
            need(P, Q_SEMI);
            if (!is(P, Q_RP))
                n->c = expression(P);
        }
        need(P, Q_RP);
        n->sc = sc;
        n->d = statement(P);
        P->sc = was;
        break;
    }
    case K_return:
        advance(P);
        n = node(P, N_RET, NULL, NULL);
        if (!is(P, Q_SEMI) && !is(P, Q_RBRACE) && P->k.t != T_END && !P->k.nl)
            n->a = expression(P);
        semi(P);
        break;
    case K_break: case K_continue:
        advance(P);
        n = node(P, k.q == K_break ? N_BREAK : N_CONT, NULL, NULL);
        if (is_name(P) && !P->k.nl)
            n->v = name_(P);
        semi(P);
        break;
    case K_throw: advance(P); n = node(P, N_THROW, expression(P), NULL); semi(P); break;
    case K_try: {
        advance(P);
        n = node(P, N_TRY, block(P), NULL);
        if (eat(P, K_catch)) {
            struct scope *was = P->sc;
            n->sc = P->sc = pool(P, sizeof *n->sc);
            if (eat(P, Q_LP)) {
                n->b = target(P);
                declare_pattern(P, n->b, V_LET);
                need(P, Q_RP);
            }
            n->c = block(P);
            P->sc = was;
        }
        if (eat(P, K_finally))
            n->d = block(P);
        else if (!n->c)
            syntax(P, "expected catch");
        break;
    }
    case K_switch: {
        advance(P);
        need(P, Q_LP);
        n = node(P, N_SWITCH, expression(P), NULL);
        need(P, Q_RP);
        need(P, Q_LBRACE);
        struct scope *was = P->sc;
        n->sc = P->sc = pool(P, sizeof *n->sc);
        struct node **at = &n->b;
        while (!is(P, Q_RBRACE) && !P->bad) {
            struct node *c = node(P, N_CASE, NULL, NULL);
            if (eat(P, K_case))
                c->a = expression(P);
            else if (is_word(P, A_default))
                advance(P);
            else
                syntax(P, "expected case");
            need(P, Q_COLON);
            c->b = statements(P, 0);
            *at = c, at = &c->next;
        }
        P->sc = was;
        need(P, Q_RBRACE);
        break;
    }
    case K_debugger: advance(P); semi(P); n = node(P, N_EMPTY, NULL, NULL); break;
    case K_import: case K_export:
        if (k.q == K_export || (P->at < P->n && P->s[P->at] != '(' && P->s[P->at] != '.'))
            syntax(P, "import and export aren't understood");
        /* fall through */
    default:
        if (k.q == K_let && let_starts(P)) {
            advance(P);
            n = declaration(P, V_LET, false);
            semi(P);
            break;
        }
        if (is_word(P, A_async)) {      /* async function, on one line */
            int i = k.end;
            while (i < P->n && (P->s[i] == ' ' || P->s[i] == '\t'))
                i++;
            if (P->n - i > 8 && !memcmp(P->s + i, "function", 8) && !id_part((uint8_t)P->s[i + 8])) {
                advance(P), advance(P);
                n = fn_decl(P, true);
                break;
            }
        }
        n = expression(P);
        if (n->t == N_ID && !(n->fl & NF_PAREN) && is(P, Q_COLON)) {
            advance(P);
            struct node *l = node(P, N_LABEL, NULL, NULL);
            l->v = n->v, l->a = statement(P);
            n = l;
        } else {
            n = node(P, N_EXPR, n, NULL);
            semi(P);
        }
    }
    n->line = line;
    
    return n;
}
static struct node *statements(struct parse *P, int until)      /* 0: a case's */
{
    struct node *first = NULL, **at = &first;
    while (P->k.t != T_END && !P->bad) {
        if (until ? is(P, until) : is(P, Q_RBRACE) || is(P, K_case) || (is_word(P, A_default) && P->k.t == T_ID))
            break;
        struct node *s = statement(P);
        *at = s, at = &s->next;
    }
    return first;
}

/* ======== instructions ======== */
/* how many values each takes off and puts on; -: see effect() */
#define OPS(X) \
    X(NOP,0,0) X(CONST,0,1) X(INT,0,1) X(UNDEF,0,1) X(NUL,0,1) X(TRUE_,0,1) X(FALSE_,0,1) X(HOLE,0,1) \
    X(GETL,0,1) X(GETLC,0,1) X(SETL,1,1) X(SETLC,1,1) X(INITL,1,0) X(LET,0,0) X(COPY,0,0) \
    X(GETC,0,1) X(GETCC,0,1) X(SETC,1,1) X(SETCC,1,1) X(INITC,1,0) X(LETC,0,0) X(COPYC,0,0) \
    X(GETU,0,1) X(GETUC,0,1) X(SETU,1,1) X(SETUC,1,1) X(INITU,1,0) X(ISCONST,0,0) \
    X(GETG,0,1) X(TYPEG,0,1) X(SETG,1,1) X(DEFG,1,0) X(VARG,0,0) X(TOPG,0,0) X(INITG,1,0) \
    X(POP,1,0) X(DUP,1,2) X(DUP2,2,4) X(SWAP,2,2) X(ROT3,3,3) X(ROT4,4,4) \
    X(GET,1,1) X(GETM,1,2) X(GETI,2,1) X(GETIM,2,2) X(SET,2,1) X(SETI,3,1) X(DEL,1,1) X(DELI,2,1) X(DELG,0,1) \
    X(OBJECT,0,1) X(DEFP,2,1) X(DEFI,3,1) X(DEFGET,3,1) X(DEFSET,3,1) X(DEFM,3,1) X(SPREADO,2,1) X(HOME,2,2) X(KEY,1,1) X(FNAME,2,2) \
    X(SGET,3,1) X(SSET,4,1) X(NARRAY,0,1) X(ARRAY,0,1) X(APPEND,2,1) X(SPREADA,2,1) \
    X(CALL,0,1) X(CALLV,3,1) X(NEW,0,1) X(NEWV,2,1) X(SUPERV,3,1) \
    X(ADD,2,1) X(SUB_,2,1) X(MUL,2,1) X(DIV,2,1) X(MOD,2,1) X(POW,2,1) X(SHL,2,1) X(SHR,2,1) X(USHR,2,1) X(AND,2,1) X(OR,2,1) X(XOR,2,1) \
    X(EQ,2,1) X(NE,2,1) X(SEQ,2,1) X(SNE,2,1) X(LT,2,1) X(GT,2,1) X(LE,2,1) X(GE,2,1) X(IN,2,1) X(INSTOF,2,1) \
    X(NEG,1,1) X(PLUS,1,1) X(NOT,1,1) X(BNOT,1,1) X(TYPEOF,1,1) X(INC,1,1) X(DEC,1,1) X(TSTR,1,1) \
    X(JMP,0,0) X(JF,1,0) X(JT,1,0) X(JFK,1,0) X(JTK,1,0) X(JVK,1,0) X(JNIL,1,1) X(JDEF,1,0) \
    X(ITER,1,1) X(ITERA,1,1) X(KEYS,1,1) X(NEXT,1,2) X(ITNEXT,1,2) X(ITREST,1,2) X(ITEND,1,0) X(ITVAL,1,1) X(NEXTA,1,2) X(DONEA,2,2) X(OREST,2,1) X(ISOBJ,1,1) \
    X(TRYC,0,1) X(TRYF,0,1) X(ENDTRY,1,0) X(GOSUB,0,0) X(RETSUB,1,0) X(THROW,1,0) X(RET,1,0) X(YIELD,1,1) X(AWAIT,1,1) X(GENSTART,0,0) \
    X(FUNC,0,1) X(CLASS,2,2) X(FIELDS,2,1) X(SETFIELD,3,1) X(REGEX,0,1) X(TMPL,0,1) X(CHECKSELF,1,1)
enum op {
#define X(n, a, b) I_##n,
    OPS(X)
#undef X
    I_MANY
};
static const uint8_t op_in[] = {
#define X(n, a, b) a,
    OPS(X)
#undef X
}, op_out[] = {
#define X(n, a, b) b,
    OPS(X)
#undef X
};

enum { SL_THIS, SL_ARGS, SL_TARGET, SL_HOME, SL_FUNC, SL_MANY };
struct up { uint16_t at; uint8_t from_up, pad; };       /* an outer variable: the maker's slot, or one the maker has from further out */
struct code {
    struct hdr h;
    uint32_t n, nk, nup, ncells, nlines;
    uint32_t *ops, *cache;
    jsv *k;
    struct up *up;
    uint16_t *cells;                    /* slots that are cells from the start */
    struct { uint32_t at, line; } *lines;
    int16_t slot[SL_MANY];              /* where this, arguments... go; -1: not wanted */
    uint16_t nslots, nargs, depth;
    int16_t nparams, rest;              /* rest: which parameter is the ... one; -1 */
    jsv name, file;
    struct code *fields;
    bool strict, arrow, gen, async, method, ctor, derived, simple, script;
};
static void free_code(js *J, struct code *c)
{
    mem_free(J, c->ops), mem_free(J, c->k), mem_free(J, c->up), mem_free(J, c->cells), mem_free(J, c->lines), mem_free(J, c->cache);
}

struct bind { jsv name; uint16_t slot; uint8_t kind; bool cell; };
enum { CT_LOOP, CT_SWITCH, CT_LABEL, CT_TRY, CT_FIN, CT_ITER };
struct ctl { struct ctl *up; uint8_t t; bool loop; jsv label[4]; int nlabel; int brk, cont, fin; int nbind; };     /* brk...: chains of jumps to put right */
struct comp {
    struct parse *P;
    js *J;
    struct comp *up;
    struct fn *fn;
    struct code *c;
    uint32_t room, kroom, uroom, lroom;
    struct bind *b;
    int nb, broom;
    struct bind special[SL_MANY];       /* this, arguments... */
    int nspecial, nwith;
    uint8_t *celled;                    /* each slot: an inner function uses it */
    int sroom;
    struct ctl *ctl;
    jsv label[4];                       /* before a statement */
    int nlabel;
    int temp;                           /* a slot for a return's value; -1: none yet */
    int line;
};

static void c_bad(struct comp *C, const char *why)
{
    C->P->k.line = C->line;
    syntax(C->P, why);
}
static int emit(struct comp *C, int op, int arg)
{
    struct code *c = C->c;
    if (c->n == C->room) {
        uint32_t r = C->room ? C->room * 2 : 64;
        if (r > 1u << 22 || !grow(C->J, &c->ops, c->n * 4, r * 4)) {
            if (!C->P->bad)
                C->P->bad = true, no_room(C->J);
            c->n = c->n ? c->n - 1 : 0;
        } else
            C->room = r;
        if (!c->ops)
            return 0;
    }
    c->ops[c->n] = (uint32_t)op | (uint32_t)arg << 8;
    return (int)c->n++;
}
#define HERE(C) ((int)(C)->c->n)
static void patch_to(struct comp *C, int at, int to)
{
    if (C->c->ops && (uint32_t)at < C->c->n)
        C->c->ops[at] = (C->c->ops[at] & 255) | (uint32_t)to << 8;
}
static void patch(struct comp *C, int at) { patch_to(C, at, HERE(C)); }
/* a chain: each jump's place holds the one before it, + 1 */
static void chain(struct comp *C, int *head, int op) { int a = emit(C, op, *head); *head = a + 1; }
static void unchain(struct comp *C, int head, int to)
{
    while (head && C->c->ops && !C->P->bad) {
        int a = head - 1;
        head = (int)(C->c->ops[a] >> 8);
        patch_to(C, a, to);
    }
}
static int konst(struct comp *C, jsv v)
{
    struct code *c = C->c;
    uint32_t i = c->nk > 24 ? c->nk - 24 : 0;
    for (; i < c->nk; i++)
        if (c->k[i] == v)
            return (int)i;
    if (c->nk == C->kroom) {
        uint32_t r = C->kroom ? C->kroom * 2 : 16;
        if (!grow(C->J, &c->k, c->nk * 8, r * 8)) {
            if (!C->P->bad)
                C->P->bad = true, no_room(C->J);
            return 0;
        }
        C->kroom = r;
    }
    c->k[c->nk] = v;
    return (int)c->nk++;
}
static void at_line(struct comp *C, int line)
{
    struct code *c = C->c;
    C->line = line;
    if (c->nlines && c->lines[c->nlines - 1].line == (uint32_t)line)
        return;
    if (c->nlines && c->lines[c->nlines - 1].at == c->n) {
        c->lines[c->nlines - 1].line = (uint32_t)line;
        return;
    }
    if (c->nlines == C->lroom) {
        uint32_t r = C->lroom ? C->lroom * 2 : 16;
        if (!grow(C->J, &c->lines, c->nlines * sizeof *c->lines, r * sizeof *c->lines))
            return;
        C->lroom = r;
    }
    c->lines[c->nlines].at = c->n, c->lines[c->nlines++].line = (uint32_t)line;
}

static int new_slot(struct comp *C)
{
    if (C->c->nslots >= 8000) {
        c_bad(C, "too many variables");
        return 0;
    }
    if (C->c->nslots == C->sroom) {
        int r = C->sroom ? C->sroom * 2 : 32;
        if (!grow(C->J, &C->celled, (size_t)C->sroom, (size_t)r)) {
            C->P->bad = true;
            return 0;
        }
        C->sroom = r;
    }
    return C->c->nslots++;
}
static int bind(struct comp *C, jsv name, int kind, int slot)
{
    if (C->nb == C->broom) {
        int r = C->broom ? C->broom * 2 : 16;
        if (!grow(C->J, &C->b, (size_t)C->nb * sizeof *C->b, (size_t)r * sizeof *C->b)) {
            C->P->bad = true;
            return 0;
        }
        C->broom = r;
    }
    if (slot < 0)
        slot = new_slot(C);
    C->b[C->nb++] = (struct bind){ name, (uint16_t)slot, (uint8_t)kind, false };
    return slot;
}
static struct bind *find_bind(struct comp *C, jsv name)
{
    for (int i = C->nb - 1; i >= 0; i--)
        if (C->b[i].name == name)
            return &C->b[i];
    for (int i = 0; i < C->nspecial; i++)
        if (C->special[i].name == name)
            return &C->special[i];
    return NULL;
}
/* this, arguments and the like: a variable of the nearest function that isn't an arrow, if anyone asks */
static jsv special_name(js *J, int w) { (void)J; return (uint64_t)JS_T_RAW << 48 | (uint64_t)(w + 1); }
static struct bind *special(struct comp *C, int w)
{
    jsv n = w == SL_ARGS ? C->J->name[A_arguments] : special_name(C->J, w);
    struct bind *b = find_bind(C, n);
    if (b || C->fn->arrow || (C->c->script && w != SL_THIS))
        return b;
    int s = new_slot(C);
    C->c->slot[w] = (int16_t)s;
    if (C->nspecial == (int)(sizeof C->special / sizeof *C->special))
        return NULL;
    b = &C->special[C->nspecial++];     /* apart, so that it isn't dropped with a block */
    *b = (struct bind){ n, (uint16_t)s, w == SL_THIS && C->fn->derived ? V_LET : V_SPECIAL, false };
    return b;
}

/* Where a name is: 0 nobody's (the page's), 1 here, 2 further out. */
struct ref { int where, at, kind; };
static struct ref find_ref(struct comp *C, jsv name, int w)
{
    struct bind *b = find_bind(C, name);
    if (!b && w >= 0)
        b = special(C, w);
    if (b)
        return (struct ref){ 1, b->slot, b->kind };
    if (!C->up)
        return (struct ref){ 0, 0, V_VAR };
    struct ref r = find_ref(C->up, name, w);
    if (!r.where)
        return r;
    struct code *c = C->c;
    if (r.where == 1 && C->up->celled)
        C->up->celled[r.at] = 1;
    for (uint32_t i = 0; i < c->nup; i++)
        if (c->up[i].at == r.at && c->up[i].from_up == (r.where == 2))
            return (struct ref){ 2, (int)i, r.kind };
    if (c->nup == C->uroom) {
        uint32_t n = C->uroom ? C->uroom * 2 : 8;
        if (!grow(C->J, &c->up, c->nup * sizeof *c->up, n * sizeof *c->up)) {
            C->P->bad = true;
            return (struct ref){ 0, 0, V_VAR };
        }
        C->uroom = n;
    }
    c->up[c->nup] = (struct up){ (uint16_t)r.at, r.where == 2, 0 };
    return (struct ref){ 2, (int)c->nup++, r.kind };
}
static struct ref ref(struct comp *C, jsv name) { return find_ref(C, name, name == C->J->name[A_arguments] ? SL_ARGS : -1); }
static bool early(int kind) { return kind == V_LET || kind == V_CONST || kind == V_CLASS; }

static void get_plain(struct comp *C, jsv name, struct ref r, bool type);
/* with (o) { x }: the objects that might have a name, innermost first */
enum { WITH_MOST = 8 };
static int withs(struct comp *C, jsv name, jsv *w)
{
    int n = 0;
    if (name >> 48 == JS_T_RAW)
        return 0;
    for (; C; C = C->up)
        for (int i = C->nb - 1; i >= 0; i--) {
            if (C->b[i].name == name)
                return n;
            if (C->b[i].kind == V_WITH && n < WITH_MOST)
                w[n++] = C->b[i].name;
        }
    return n;
}
static void get_ref(struct comp *C, jsv name, struct ref r, bool type);
static int with_has(struct comp *C, jsv name, jsv w)            /* leaves the object; the jump is for when it hasn't the name */
{
    emit(C, I_CONST, konst(C, name));
    get_ref(C, w, ref(C, w), false);
    emit(C, I_IN, 0);
    int j = emit(C, I_JF, 0);
    get_ref(C, w, ref(C, w), false);
    return j;
}
static void get_ref(struct comp *C, jsv name, struct ref r, bool type)
{
    jsv w[WITH_MOST];
    int nw = withs(C, name, w), out = 0;
    for (int i = 0; i < nw; i++) {
        int j = with_has(C, name, w[i]);
        emit(C, I_GET, konst(C, name));
        chain(C, &out, I_JMP);
        patch(C, j);
    }
    get_plain(C, name, r, type);
    unchain(C, out, HERE(C));
}
static void get_plain(struct comp *C, jsv name, struct ref r, bool type)
{
    if (!r.where)
        emit(C, type ? I_TYPEG : I_GETG, konst(C, name));
    else if (r.where == 1)
        emit(C, early(r.kind) ? I_GETLC : I_GETL, r.at);
    else
        emit(C, early(r.kind) ? I_GETUC : I_GETU, r.at);
}
static void set_plain(struct comp *C, jsv name, struct ref r, bool init);
static void set_ref(struct comp *C, jsv name, struct ref r, bool init)  /* init: off the stack; else it stays */
{
    jsv w[WITH_MOST];
    int nw = init ? 0 : withs(C, name, w), out = 0;
    for (int i = 0; i < nw; i++) {
        int j = with_has(C, name, w[i]);
        emit(C, I_SWAP, 0), emit(C, I_SET, konst(C, name));
        chain(C, &out, I_JMP);
        patch(C, j);
    }
    set_plain(C, name, r, init);
    unchain(C, out, HERE(C));
}
static void set_plain(struct comp *C, jsv name, struct ref r, bool init)
{
    if (!init && r.where && r.kind == V_CONST) {
        emit(C, I_ISCONST, konst(C, name));
        return;
    }
    if (!init && r.where && r.kind == V_SELF)
        return;                         /* a function's own name inside it: quietly kept */
    if (!r.where)
        emit(C, init ? I_INITG : I_SETG, konst(C, name));
    else if (r.where == 1)
        emit(C, init ? I_INITL : early(r.kind) ? I_SETLC : I_SETL, r.at);
    else
        emit(C, init ? I_INITU : early(r.kind) ? I_SETUC : I_SETU, r.at);
}
static void get_special(struct comp *C, int w)
{
    jsv n = w == SL_ARGS ? C->J->name[A_arguments] : special_name(C->J, w);
    struct ref r = find_ref(C, n, w);
    if (r.where)
        get_ref(C, n, r, false);
    else
        emit(C, I_UNDEF, 0);
}

static void expr(struct comp *C, struct node *n), stmt(struct comp *C, struct node *n), stmts(struct comp *C, struct node *n);
static struct code *compile(struct parse *P, struct comp *up, struct fn *f, bool script);

static void closure(struct comp *C, struct fn *f)
{
    struct code *c = compile(C->P, C, f, false);
    emit(C, I_FUNC, konst(C, (uint64_t)JS_T_RAW << 48 | (uint64_t)(uintptr_t)c));
}
static void named(struct comp *C, struct node *v, jsv name)     /* x = function () {}: it is called x */
{
    if (v->t == N_FUNC && v->fn->name == C->J->name[A_empty] && !(v->fl & NF_PAREN && v->fn->arrow))
        v->fn->name = name;
    if (v->t == N_CLASS && v->v == JS_UNDEF)
        v->a->fn->name = name;
    expr(C, v);
}
static void prop_name(struct comp *C, struct node *k, bool computed)
{
    expr(C, k);
    if (computed)
        emit(C, I_KEY, 0);
}

/* Give what is on top of the stack (taken off) to a target. how: -1 an assignment; or a declaration's kind. */
static void give(struct comp *C, struct node *t, int how);
static void give_or(struct comp *C, struct node *t, int how)    /* with its default, if it has one */
{
    if (t->t == N_ASSIGN) {
        int j = emit(C, I_JDEF, 0);
        if (t->a->t == N_ID)
            named(C, t->b, t->a->v);
        else
            expr(C, t->b);
        patch(C, j);
        t = t->a;
    }
    give(C, t, how);
}
static void give(struct comp *C, struct node *t, int how)
{
    switch (t->t) {
    case N_ID: {
        struct ref r = ref(C, t->v);
        bool init = how >= 0 && early(how);
        set_ref(C, t->v, r, init);
        if (!init)
            emit(C, I_POP, 0);
        break;
    }
    case N_DOT:                         /* v o -> */
        if (t->a->t == N_SUPER)
            c_bad(C, "super can't go there");
        expr(C, t->a);
        emit(C, I_SWAP, 0);
        emit(C, I_SET, konst(C, t->v)), emit(C, I_POP, 0);
        break;
    case N_INDEX:
        expr(C, t->a), expr(C, t->b);
        emit(C, I_ROT3, 0), emit(C, I_ROT3, 0);         /* v o i -> i v o -> o i v */
        emit(C, I_SETI, 0), emit(C, I_POP, 0);
        break;
    case N_ARRAY:
        emit(C, I_ITER, 0);
        for (struct node *e = t->a; e; e = e->next) {
            emit(C, e->t == N_SPREAD ? I_ITREST : I_ITNEXT, 0);
            if (e->t == N_HOLE)
                emit(C, I_POP, 0);
            else
                give_or(C, e->t == N_SPREAD ? e->a : e, how);
        }
        emit(C, I_ITEND, 0);
        break;
    case N_OBJECT: {
        bool rest = false;
        emit(C, I_ISOBJ, 0);
        for (struct node *e = t->a; e; e = e->next)
            rest |= e->kind == PK_SPREAD;
        if (rest)
            emit(C, I_ARRAY, 0), emit(C, I_SWAP, 0);    /* names taken so far, the object */
        for (struct node *e = t->a; e; e = e->next) {
            if (e->kind == PK_SPREAD) {
                emit(C, I_DUP2, 0), emit(C, I_SWAP, 0);
                emit(C, I_OREST, 0);
                give(C, e->b, how);
                continue;
            }
            emit(C, I_DUP, 0);
            if (!(e->fl & NF_COMPUTED) && !rest)
                emit(C, I_GET, konst(C, e->a->v));
            else {
                prop_name(C, e->a, true);
                if (rest) {             /* names o o key -> names with it, o value */
                    emit(C, I_ROT4, 0), emit(C, I_ROT4, 0), emit(C, I_ROT4, 0);         /* o o key names */
                    emit(C, I_SWAP, 0), emit(C, I_DUP, 0);                              /* o o names key key */
                    emit(C, I_ROT3, 0);                                                 /* o o key names key */
                    emit(C, I_APPEND, 0);                                               /* o o key names */
                    emit(C, I_ROT4, 0);                                                 /* names o o key */
                }
                emit(C, I_GETI, 0);
            }
            give_or(C, e->b, how);
        }
        emit(C, I_POP, 0);
        if (rest)
            emit(C, I_POP, 0);
        break;
    }
    default: c_bad(C, "that can't be given a value");
    }
}

static int bin_op(int q)
{
    switch (q) {
    case Q_ADD: case Q_ADDA: return I_ADD;
    case Q_SUB: case Q_SUBA: return I_SUB_;
    case Q_MUL: case Q_MULA: return I_MUL;
    case Q_DIV: case Q_DIVA: return I_DIV;
    case Q_MOD: case Q_MODA: return I_MOD;
    case Q_POW: case Q_POWA: return I_POW;
    case Q_SHL: case Q_SHLA: return I_SHL;
    case Q_SHR: case Q_SHRA: return I_SHR;
    case Q_USHR: case Q_USHRA: return I_USHR;
    case Q_AND: case Q_ANDA: return I_AND;
    case Q_OR: case Q_ORA: return I_OR;
    case Q_XOR: case Q_XORA: return I_XOR;
    case Q_EQ: return I_EQ;
    case Q_NE: return I_NE;
    case Q_SEQ: return I_SEQ;
    case Q_SNE: return I_SNE;
    case Q_LT: return I_LT;
    case Q_GT: return I_GT;
    case Q_LE: return I_LE;
    case Q_GE: return I_GE;
    case K_in: return I_IN;
    }
    return I_INSTOF;
}

/* An array from a list with ...in it; or a call's arguments. */
static void array_of(struct comp *C, struct node *l)
{
    int n = 0;
    for (; l && l->t != N_SPREAD && n < 60; l = l->next, n++) {
        if (l->t == N_HOLE)
            emit(C, I_HOLE, 0);
        else
            expr(C, l);
    }
    emit(C, I_NARRAY, n);
    for (; l; l = l->next) {
        if (l->t == N_HOLE)
            emit(C, I_HOLE, 0);
        else
            expr(C, l->t == N_SPREAD ? l->a : l);
        emit(C, l->t == N_SPREAD ? I_SPREADA : I_APPEND, 0);
    }
}
static int count_args(struct node *l)           /* -1: made into an array first */
{
    int n = 0;
    for (; l; l = l->next, n++)
        if (l->t == N_SPREAD || n > 60)
            return -1;
    return n;
}
static void super_key(struct comp *C, struct node *n)   /* this, the home object, the name */
{
    get_special(C, SL_THIS), get_special(C, SL_HOME);
    if (n->t == N_DOT)
        emit(C, I_CONST, konst(C, n->v));
    else
        expr(C, n->b);
}
/* A function to call, and its this; skip: a chain's jumps out (?.) */
static void callee(struct comp *C, struct node *f, int *skip);
static void chained(struct comp *C, struct node *n, int *skip)  /* inside a?.b.c: NULL-like ends the whole chain */
{
    if (n->t == N_DOT || n->t == N_INDEX) {
        if (n->a->t == N_SUPER) {
            super_key(C, n);
            emit(C, I_SGET, 0);
            return;
        }
        chained(C, n->a, skip);
        if (n->fl & NF_OPT)
            chain(C, skip, I_JNIL);
        if (n->t == N_DOT)
            at_line(C, n->line), emit(C, I_GET, konst(C, n->v));
        else
            expr(C, n->b), at_line(C, n->line), emit(C, I_GETI, 0);
    } else if (n->t == N_CALL && n->a->t != N_SUPER && n->a->t != N_IMPORT) {
        callee(C, n->a, skip);
        if (n->fl & NF_OPT) {           /* f this: leave with one value */
            emit(C, I_SWAP, 0);
            int j = emit(C, I_JNIL, 0), k;
            emit(C, I_SWAP, 0);
            k = emit(C, I_JMP, 0);
            patch(C, j);
            emit(C, I_SWAP, 0), emit(C, I_POP, 0);
            chain(C, skip, I_JMP);
            patch(C, k);
        }
        int c = count_args(n->b);
        if (c < 0)
            array_of(C, n->b), at_line(C, n->line), emit(C, I_CALLV, 0);
        else {
            for (struct node *a = n->b; a; a = a->next)
                expr(C, a);
            at_line(C, n->line), emit(C, I_CALL, c);
        }
    } else
        expr(C, n);
}
static void callee(struct comp *C, struct node *f, int *skip)
{
    if ((f->t == N_DOT || f->t == N_INDEX) && f->a->t == N_SUPER) {
        super_key(C, f);
        emit(C, I_SGET, 0);
        get_special(C, SL_THIS);
        return;
    }
    if (f->t == N_DOT || f->t == N_INDEX) {
        int *s = skip, mine = 0;
        if (!s)
            s = &mine;
        chained(C, f->a, s);
        if (f->fl & NF_OPT)
            chain(C, s, I_JNIL);
        if (f->t == N_DOT)
            at_line(C, f->line), emit(C, I_GETM, konst(C, f->v));
        else
            expr(C, f->b), at_line(C, f->line), emit(C, I_GETIM, 0);
        return;
    }
    if (f->t == N_CHAIN) {              /* (a?.b)() */
        int s = 0;
        callee(C, f->a, &s);
        if (s) {
            int j = emit(C, I_JMP, 0);
            unchain(C, s, HERE(C));
            emit(C, I_UNDEF, 0);
            patch(C, j);
        }
        return;
    }
    jsv w[WITH_MOST];
    int nw = f->t == N_ID ? withs(C, f->v, w) : 0, out = 0;
    for (int i = 0; i < nw; i++) {
        int j = with_has(C, f->v, w[i]);
        emit(C, I_GETM, konst(C, f->v));
        chain(C, &out, I_JMP);
        patch(C, j);
    }
    if (skip)
        chained(C, f, skip);
    else
        expr(C, f);
    emit(C, I_UNDEF, 0);
    unchain(C, out, HERE(C));
}

static void class_code(struct comp *C, struct node *n)
{
    int nb = C->nb;
    for (struct nm *m = n->sc->first; m; m = m->next)
        emit(C, I_LET, bind(C, m->name, V_CONST, -1));
    if (n->b)
        expr(C, n->b);
    else
        emit(C, I_HOLE, 0);
    closure(C, n->a->fn);
    emit(C, I_CLASS, 0);                /* parent ctor -> ctor proto */
    for (struct node *p = n->c; p; p = p->next) {
        bool st = p->fl & NF_STATIC;
        if (st)
            emit(C, I_SWAP, 0);         /* the object it goes on is on top */
        if (p->kind == PK_FIELD) {      /* its name, worked out once: kept in a variable */
            prop_name(C, p->a, true);
            int s = bind(C, special_name(C->J, 1000 + C->c->nslots), V_VAR, -1);
            p->v = C->b[C->nb - 1].name;
            emit(C, I_LET, s), emit(C, I_INITL, s);
        } else {
            prop_name(C, p->a, p->fl & NF_COMPUTED);
            expr(C, p->b);
            emit(C, p->kind == PK_GET ? I_DEFGET : p->kind == PK_SET ? I_DEFSET : I_DEFM, 1);
        }
        if (st)
            emit(C, I_SWAP, 0);
    }
    if (n->a->fn->fields) {             /* ctor proto fn -> ctor proto */
        emit(C, I_SWAP, 0);
        closure(C, n->a->fn->fields->fn);
        emit(C, I_FIELDS, 0);
        emit(C, I_SWAP, 0);
    }
    emit(C, I_POP, 0);
    for (struct nm *m = n->sc->first; m; m = m->next) {
        emit(C, I_DUP, 0);
        emit(C, I_INITL, find_bind(C, m->name)->slot);
    }
    if (n->d) {                         /* static fields and blocks: a method, called once */
        emit(C, I_DUP, 0);
        closure(C, n->d->fn);
        emit(C, I_HOME, 0);
        emit(C, I_SWAP, 0);
        emit(C, I_CALL, 0), emit(C, I_POP, 0);
    }
    C->nb = nb;
}

static void update(struct comp *C, struct node *n, bool value)
{
    struct node *t = n->a;
    int op = n->op == Q_INC ? I_INC : I_DEC;
    bool post = !(n->fl & NF_PREFIX) && value;
    if (t->t == N_ID) {
        struct ref r = ref(C, t->v);
        get_ref(C, t->v, r, false);
        if (post)
            emit(C, I_PLUS, 0), emit(C, I_DUP, 0);
        emit(C, op, 0);
        set_ref(C, t->v, r, false);
        if (post)
            emit(C, I_POP, 0);
    } else if (t->a->t == N_SUPER) {
        super_key(C, t);                                /* rare enough to be done the long way: this[key] */
        emit(C, I_SWAP, 0), emit(C, I_POP, 0);
        emit(C, I_DUP2, 0), emit(C, I_GETI, 0), emit(C, op, 0), emit(C, I_SETI, 0);
    } else if (t->t == N_DOT) {
        expr(C, t->a);
        emit(C, I_DUP, 0), emit(C, I_GET, konst(C, t->v));
        if (post)
            emit(C, I_PLUS, 0), emit(C, I_DUP, 0), emit(C, I_ROT3, 0);          /* v o v */
        emit(C, op, 0), emit(C, I_SET, konst(C, t->v));
        if (post)
            emit(C, I_POP, 0);
    } else {
        expr(C, t->a), expr(C, t->b);
        emit(C, I_KEY, 0);
        emit(C, I_DUP2, 0), emit(C, I_GETI, 0);
        if (post)
            emit(C, I_PLUS, 0), emit(C, I_DUP, 0), emit(C, I_ROT4, 0);          /* v o i v */
        emit(C, op, 0), emit(C, I_SETI, 0);
        if (post)
            emit(C, I_POP, 0);
    }
}

static void assignment(struct comp *C, struct node *n)
{
    struct node *t = n->a;
    int q = n->op;
    bool logic = q == Q_ANDANDA || q == Q_ORORA || q == Q_NULLA, plain = q == Q_ASSIGN;
    int jop = q == Q_ANDANDA ? I_JFK : q == Q_ORORA ? I_JTK : I_JVK, j = 0, k;
    if (t->t == N_ARRAY || t->t == N_OBJECT) {
        expr(C, n->b);
        emit(C, I_DUP, 0);
        give(C, t, -1);
    } else if (t->t == N_ID) {
        struct ref r = ref(C, t->v);
        if (!plain)
            get_ref(C, t->v, r, false);
        if (logic)
            j = emit(C, jop, 0);
        if (plain || logic)
            named(C, n->b, t->v);
        else
            expr(C, n->b), at_line(C, n->line), emit(C, bin_op(q), 0);
        r = ref(C, t->v);
        set_ref(C, t->v, r, false);
        if (logic)
            patch(C, j);
    } else if (t->a->t == N_SUPER) {
        super_key(C, t);
        if (!plain) {
            emit(C, I_ROT3, 0), emit(C, I_POP, 0);      /* key this (home gone): this[key] op= */
            emit(C, I_SWAP, 0);
            emit(C, I_DUP2, 0), emit(C, I_GETI, 0);
            expr(C, n->b);
            emit(C, logic ? I_NOP : bin_op(q), 0);
            if (logic)
                emit(C, I_SWAP, 0), emit(C, I_POP, 0);
            emit(C, I_SETI, 0);
            return;
        }
        expr(C, n->b);
        emit(C, I_SSET, 0);
    } else if (t->t == N_DOT) {
        expr(C, t->a);
        if (!plain)
            emit(C, I_DUP, 0), at_line(C, n->line), emit(C, I_GET, konst(C, t->v));
        if (logic)
            j = emit(C, jop, 0);
        if (plain || logic)
            named(C, n->b, plain ? C->J->name[A_empty] : t->v);
        else
            expr(C, n->b), emit(C, bin_op(q), 0);
        at_line(C, n->line), emit(C, I_SET, konst(C, t->v));
        if (logic) {
            k = emit(C, I_JMP, 0);
            patch(C, j);
            emit(C, I_SWAP, 0), emit(C, I_POP, 0);
            patch(C, k);
        }
    } else {
        expr(C, t->a), expr(C, t->b);
        if (!plain)
            emit(C, I_KEY, 0), emit(C, I_DUP2, 0), at_line(C, n->line), emit(C, I_GETI, 0);
        if (logic)
            j = emit(C, jop, 0);
        expr(C, n->b);
        if (!plain && !logic)
            emit(C, bin_op(q), 0);
        at_line(C, n->line), emit(C, I_SETI, 0);
        if (logic) {
            k = emit(C, I_JMP, 0);
            patch(C, j);
            emit(C, I_ROT3, 0), emit(C, I_POP, 0), emit(C, I_POP, 0);
            patch(C, k);
        }
    }
}

static void expr(struct comp *C, struct node *n)
{
    if (C->P->bad)
        return;
    if (deep(C->J)) {
        c_bad(C, "too deep");
        return;
    }
    js *J = C->J;
    switch (n->t) {
    case N_NUM: {
        double d = NUM(n->v);
        if (d == (double)(int32_t)d && d >= 0 && d < 1 << 22)
            emit(C, I_INT, (int)d);
        else
            emit(C, I_CONST, konst(C, n->v));
        break;
    }
    case N_STR: emit(C, I_CONST, konst(C, n->v)); break;
    case N_CONST: emit(C, n->v == JS_NULL ? I_NUL : n->v == JS_TRUE ? I_TRUE_ : n->v == JS_FALSE ? I_FALSE_ : I_UNDEF, 0); break;
    case N_TEMPLATE: {
        emit(C, I_CONST, konst(C, n->a->v));
        if (n->a->v == JS_UNDEF)
            c_bad(C, "a template's escape that isn't one");
        for (struct node *e = n->a->next; e; e = e->next) {
            if (e->t == N_STR) {
                if (!len_of(e->v))
                    continue;
                emit(C, I_CONST, konst(C, e->v));
            } else
                expr(C, e), emit(C, I_TSTR, 0);
            emit(C, I_ADD, 0);
        }
        break;
    }
    case N_TAGGED: {
        callee(C, n->a, NULL);
        struct obj *s = new_array(J, 0), *r = new_array(J, 0);          /* the strings, and as they were written */
        hold(C->P, OBJ_V(s));
        put(J, s, J->name[A_raw], OBJ_V(r), 0);
        int c = 1;
        for (struct node *e = n->b->a; e; e = e->next)
            if (e->t == N_STR)
                arr_push(J, s, e->v), arr_push(J, r, e->b->v);
        emit(C, I_TMPL, konst(C, OBJ_V(s)));
        for (struct node *e = n->b->a; e; e = e->next)
            if (e->t != N_STR)
                expr(C, e), c++;
        emit(C, I_CALL, c);
        break;
    }
    case N_REGEX: emit(C, I_REGEX, konst(C, n->v)), emit(C, I_NOP, konst(C, n->a->v)); break;
    case N_ID:
        if (n->v == J->name[A_undefined] && !ref(C, n->v).where)
            emit(C, I_UNDEF, 0);
        else
            at_line(C, n->line), get_ref(C, n->v, ref(C, n->v), false);
        break;
    case N_THIS: get_special(C, SL_THIS); break;
    case N_NEWTARGET: get_special(C, SL_TARGET); break;
    case N_SUPER: c_bad(C, "super can't go there"); break;
    case N_IMPORT: c_bad(C, "import isn't understood"); break;
    case N_ARRAY: array_of(C, n->a); break;
    case N_OBJECT:
        emit(C, I_OBJECT, 0);
        for (struct node *p = n->a; p; p = p->next) {
            if (p->kind == PK_SPREAD) {
                expr(C, p->b), emit(C, I_SPREADO, 0);
                continue;
            }
            bool comp = p->fl & NF_COMPUTED;
            if (p->kind == PK_INIT && !comp) {
                if (p->b->t == N_ASSIGN && (p->fl & NF_SHORT))
                    c_bad(C, "expected :");
                named(C, p->b, p->a->v);
                if (p->fl & NF_METHOD)
                    emit(C, I_HOME, 0);
                emit(C, I_DEFP, konst(C, p->a->v));
                if (p->a->v == J->name[A___proto__] && !(p->fl & (NF_SHORT | NF_METHOD)))
                    C->c->ops[C->c->n - 1] |= 1u << 31;                 /* { __proto__: x } */
                continue;
            }
            prop_name(C, p->a, comp);
            if (p->kind == PK_INIT && !(p->fl & NF_METHOD))
                expr(C, p->b), emit(C, I_FNAME, 0), emit(C, I_DEFI, 0);
            else
                expr(C, p->b), emit(C, p->kind == PK_GET ? I_DEFGET : p->kind == PK_SET ? I_DEFSET : I_DEFM, 0);
        }
        break;
    case N_FUNC: closure(C, n->fn); break;
    case N_CLASS: class_code(C, n); break;
    case N_UNARY:
        switch (n->op) {
        case K_typeof:
            if (n->a->t == N_ID)
                get_ref(C, n->a->v, ref(C, n->a->v), true);
            else
                expr(C, n->a);
            emit(C, I_TYPEOF, 0);
            break;
        case K_void: expr(C, n->a), emit(C, I_POP, 0), emit(C, I_UNDEF, 0); break;
        case K_delete: {
            struct node *t = n->a;
            int skip = 0;
            bool ch = t->t == N_CHAIN;
            if (ch)
                t = t->a;
            if (t->t == N_DOT || t->t == N_INDEX) {
                if (ch) {
                    chained(C, t->a, &skip);
                    if (t->fl & NF_OPT)
                        chain(C, &skip, I_JNIL);
                } else
                    expr(C, t->a);
                if (t->t == N_DOT)
                    emit(C, I_DEL, konst(C, t->v));
                else
                    expr(C, t->b), emit(C, I_DELI, 0);
                unchain(C, skip, HERE(C));
            } else if (t->t == N_ID && !ref(C, t->v).where)
                emit(C, I_DELG, konst(C, t->v));
            else
                expr(C, t), emit(C, I_POP, 0), emit(C, t->t == N_ID ? I_FALSE_ : I_TRUE_, 0);
            break;
        }
        case Q_SUB:
            if (n->a->t == N_NUM) {
                emit(C, I_CONST, konst(C, js_num(-NUM(n->a->v))));
                break;
            }
            /* fall through */
        default: expr(C, n->a), emit(C, n->op == Q_SUB ? I_NEG : n->op == Q_ADD ? I_PLUS : n->op == Q_NOT ? I_NOT : I_BNOT, 0);
        }
        break;
    case N_UPDATE: update(C, n, true); break;
    case N_BIN:
        expr(C, n->a), expr(C, n->b);
        if (n->op == K_in || n->op == K_instanceof)
            at_line(C, n->line);
        emit(C, bin_op(n->op), 0);
        break;
    case N_LOGIC: {
        expr(C, n->a);
        int j = emit(C, n->op == Q_ANDAND ? I_JFK : n->op == Q_OROR ? I_JTK : I_JVK, 0);
        expr(C, n->b);
        patch(C, j);
        break;
    }
    case N_ASSIGN: assignment(C, n); break;
    case N_COND: {
        expr(C, n->a);
        int j = emit(C, I_JF, 0), k;
        expr(C, n->b);
        k = emit(C, I_JMP, 0);
        patch(C, j);
        expr(C, n->c);
        patch(C, k);
        break;
    }
    case N_CALL:
        if (n->a->t == N_SUPER) {       /* super(...): makes this */
            get_special(C, SL_FUNC), get_special(C, SL_TARGET);
            array_of(C, n->b);
            at_line(C, n->line), emit(C, I_SUPERV, 0);
            jsv t = special_name(J, SL_THIS);
            struct ref r = find_ref(C, t, SL_THIS);
            emit(C, I_DUP, 0);
            set_ref(C, t, r, true);
            break;
        }
        if (n->a->t == N_IMPORT) {
            c_bad(C, "import isn't understood");
            break;
        }
        chained(C, n, NULL);
        break;
    case N_DOT: case N_INDEX: chained(C, n, NULL); break;
    case N_CHAIN: {
        int s = 0;
        chained(C, n->a, &s);
        unchain(C, s, HERE(C));
        break;
    }
    case N_NEW: {
        expr(C, n->a);
        int c = count_args(n->b);
        if (c < 0)
            array_of(C, n->b), at_line(C, n->line), emit(C, I_NEWV, 0);
        else {
            for (struct node *a = n->b; a; a = a->next)
                expr(C, a);
            at_line(C, n->line), emit(C, I_NEW, c);
        }
        break;
    }
    case N_SEQ:
        for (struct node *e = n->a; e; e = e->next) {
            expr(C, e);
            if (e->next)
                emit(C, I_POP, 0);
        }
        break;
    case N_YIELD:
        if (n->op) {                    /* yield* */
            expr(C, n->a);
            emit(C, C->fn->async ? I_ITERA : I_ITER, 0);
            int top = HERE(C), j;
            if (C->fn->async)
                emit(C, I_NEXTA, 0), emit(C, I_AWAIT, 0), j = emit(C, I_DONEA, 0);
            else
                j = emit(C, I_NEXT, 0);
            emit(C, I_YIELD, 0), emit(C, I_POP, 0);
            emit(C, I_JMP, top);
            patch(C, j);
            emit(C, I_ITVAL, 0);
            break;
        }
        if (n->a)
            expr(C, n->a);
        else
            emit(C, I_UNDEF, 0);
        if (C->fn->async)
            emit(C, I_AWAIT, 0);
        emit(C, I_YIELD, 0);
        break;
    case N_AWAIT: expr(C, n->a), emit(C, I_AWAIT, 0); break;
    default: c_bad(C, "something that doesn't belong here");
    }
}

/* ---- statements ---- */
static void block_fn(struct comp *C, struct fn *f, int nb)       /* a function in a block: there, and (long ago's way) in the function around it */
{
    closure(C, f);
    struct ref in = ref(C, f->name);
    set_ref(C, f->name, in, true);
    if (C->fn->strict || f->async || f->gen)
        return;
    int was = C->nb;
    C->nb = nb;
    struct ref out = ref(C, f->name);
    C->nb = was;
    if (out.where && early(out.kind))
        return;
    get_ref(C, f->name, in, false), set_ref(C, f->name, out, false), emit(C, I_POP, 0);
}
static void open_scope(struct comp *C, struct scope *s, struct node *body)
{
    int nb = C->nb;
    for (struct nm *m = s->first; m; m = m->next)
        emit(C, I_LET, bind(C, m->name, m->kind, -1));
    for (struct node *b = body; b; b = b->next)         /* functions are there from the start */
        if (b->t == N_FUNC && b->fn->decl)
            block_fn(C, b->fn, nb);
}
static void get_out(struct comp *C, struct ctl *to)     /* leave everything inside `to` */
{
    for (struct ctl *t = C->ctl; t && t != to; t = t->up) {
        if (t->t == CT_TRY) {
            emit(C, I_ENDTRY, 0);
            if (t->fin >= 0) {
                struct ctl *was = C->ctl;
                emit(C, I_UNDEF, 0);            /* where a caught error would be: every way in alike */
                chain(C, &t->fin, I_GOSUB);
                emit(C, I_POP, 0);
                C->ctl = was;
            }
        } else if (t->t == CT_FIN)
            emit(C, I_POP, 0), emit(C, I_POP, 0);
        else if (t->t == CT_ITER)
            emit(C, I_ITEND, 0);
    }
}
static void push_ctl(struct comp *C, struct ctl *t, int kind)
{
    *t = (struct ctl){ .up = C->ctl, .t = (uint8_t)kind, .fin = -1, .nbind = C->nb };
    if (kind == CT_LOOP || kind == CT_SWITCH || kind == CT_LABEL) {
        memcpy(t->label, C->label, sizeof t->label), t->nlabel = C->nlabel;
        C->nlabel = 0;
    }
    C->ctl = t;
}
static void pop_ctl(struct comp *C) { C->nb = C->ctl->nbind, C->ctl = C->ctl->up; }

static void drop_value(struct comp *C, struct node *e)          /* an expression whose value nobody wants */
{
    if (e->t == N_UPDATE)
        update(C, e, false);
    else
        expr(C, e);
    emit(C, I_POP, 0);
}

static void stmt(struct comp *C, struct node *n)
{
    struct ctl t;
    if (C->P->bad)
        return;
    if (deep(C->J)) {
        c_bad(C, "too deep");
        return;
    }
    if (n->t != N_BLOCK && n->t != N_FUNC)
        at_line(C, n->line);
    if (n->t != N_LABEL && n->t != N_FOR && n->t != N_FORIN && n->t != N_WHILE && n->t != N_DO && n->t != N_SWITCH && C->nlabel) {
        push_ctl(C, &t, CT_LABEL);      /* a: { ... break a; } */
        stmt(C, n);
        unchain(C, t.brk, HERE(C));
        pop_ctl(C);
        return;
    }
    switch (n->t) {
    case N_EMPTY: case N_FUNC: break;
    case N_EXPR:
        if (C->c->script && C->fn->self) {              /* the value of a whole script: its last expression's */
            expr(C, n->a);
            emit(C, I_INITL, C->temp);
        } else
            drop_value(C, n->a);
        break;
    case N_PROP:                        /* a class's field: this[name] = value */
        get_special(C, SL_THIS);
        if (n->d) {
            struct ref r = ref(C, n->d->v);
            get_ref(C, n->d->v, r, false);
        } else
            emit(C, I_CONST, konst(C, n->a->v));
        if (n->b)
            expr(C, n->b);
        else
            emit(C, I_UNDEF, 0);
        emit(C, I_SETFIELD, 0);
        emit(C, I_POP, 0);
        break;
    case N_VAR:
        for (struct node *d = n->a; d; d = d->next) {
            if (!d->b && n->kind == V_VAR)
                continue;
            if (!d->b)
                emit(C, I_UNDEF, 0);
            else if (d->a->t == N_ID)
                named(C, d->b, d->a->v);
            else
                expr(C, d->b);
            give(C, d->a, n->kind);
        }
        break;
    case N_IF: {
        expr(C, n->a);
        int j = emit(C, I_JF, 0);
        stmt(C, n->b);
        if (n->c) {
            int k = emit(C, I_JMP, 0);
            patch(C, j);
            stmt(C, n->c);
            patch(C, k);
        } else
            patch(C, j);
        break;
    }
    case N_WITH: {
        int nb = C->nb;
        expr(C, n->a);
        jsv w = special_name(C->J, 64 + C->nwith++);
        for (struct comp *u = C->up; u; u = u->up)
            w += 1024;                  /* no function further in has one of the same name */
        int s = bind(C, w, V_WITH, -1);
        emit(C, I_INITL, s);
        stmt(C, n->d);
        C->nb = nb;
        break;
    }
    case N_WHILE: {
        push_ctl(C, &t, CT_LOOP);
        int top = HERE(C);
        expr(C, n->a);
        chain(C, &t.brk, I_JF);
        stmt(C, n->d);
        unchain(C, t.cont, top);
        emit(C, I_JMP, top);
        unchain(C, t.brk, HERE(C));
        pop_ctl(C);
        break;
    }
    case N_DO: {
        push_ctl(C, &t, CT_LOOP);
        int top = HERE(C);
        stmt(C, n->d);
        unchain(C, t.cont, HERE(C));
        expr(C, n->a);
        emit(C, I_JT, top);
        unchain(C, t.brk, HERE(C));
        pop_ctl(C);
        break;
    }
    case N_FOR: {
        int nb = C->nb;
        jsv lab[4];
        int nl = C->nlabel;
        memcpy(lab, C->label, sizeof lab), C->nlabel = 0;
        open_scope(C, n->sc, NULL);
        int n1 = C->nb;
        if (n->a) {
            if (n->a->t == N_VAR)
                stmt(C, n->a);
            else
                drop_value(C, n->a);
        }
        memcpy(C->label, lab, sizeof lab), C->nlabel = nl;
        push_ctl(C, &t, CT_LOOP);
        int top = HERE(C);
        if (n->b)
            expr(C, n->b), chain(C, &t.brk, I_JF);
        stmt(C, n->d);
        unchain(C, t.cont, HERE(C));
        for (int i = nb; i < n1; i++)   /* each time round has variables of its own */
            if (C->b[i].kind == V_LET)
                emit(C, I_COPY, C->b[i].slot);
        if (n->c)
            drop_value(C, n->c);
        emit(C, I_JMP, top);
        unchain(C, t.brk, HERE(C));
        pop_ctl(C);
        C->nb = nb;
        break;
    }
    case N_FORIN: {
        struct ctl it;
        int nb = C->nb;
        jsv lab[4];
        int nl = C->nlabel;
        memcpy(lab, C->label, sizeof lab), C->nlabel = 0;
        open_scope(C, n->sc, NULL);
        int n1 = C->nb;
        if (n->a->t == N_VAR && n->a->a->b)
            stmt(C, n->a);              /* for (var a = 1 in ...) */
        expr(C, n->b);
        emit(C, n->op == 2 ? I_ITERA : n->op ? I_ITER : I_KEYS, 0);
        push_ctl(C, &it, CT_ITER);
        memcpy(C->label, lab, sizeof lab), C->nlabel = nl;
        push_ctl(C, &t, CT_LOOP);
        int top = HERE(C), j;
        if (n->op == 2)
            emit(C, I_NEXTA, 0), emit(C, I_AWAIT, 0), j = emit(C, I_DONEA, 0);
        else
            j = emit(C, I_NEXT, 0);
        for (int i = nb; i < n1; i++)
            emit(C, I_LET, C->b[i].slot);
        if (n->a->t == N_VAR)
            give(C, n->a->a->a, n->a->kind);
        else
            give(C, n->a, -1);
        stmt(C, n->d);
        unchain(C, t.cont, HERE(C));
        emit(C, I_JMP, top);
        patch(C, j);                    /* done: a value nobody wants, and the walk */
        emit(C, I_POP, 0);
        if (t.brk) {
            int k = emit(C, I_JMP, 0);
            unchain(C, t.brk, HERE(C));
            emit(C, I_ITEND, 0);
            patch(C, k);
        }
        pop_ctl(C), pop_ctl(C);
        C->nb = nb;
        break;
    }
    case N_RET:
        if (C->c->script)
            c_bad(C, "return outside a function");
        if (n->a)
            expr(C, n->a);
        else
            emit(C, I_UNDEF, 0);
        if (C->fn->async && C->fn->gen)
            emit(C, I_AWAIT, 0);
        if (C->ctl) {
            bool any = false;
            for (struct ctl *q = C->ctl; q; q = q->up)
                any |= q->t == CT_TRY || q->t == CT_FIN || q->t == CT_ITER;
            if (any) {
                if (C->temp < 0)
                    C->temp = new_slot(C);
                emit(C, I_INITL, C->temp);
                get_out(C, NULL);
                emit(C, I_GETL, C->temp);
            }
        }
        emit(C, I_RET, 0);
        break;
    case N_BREAK: case N_CONT: {
        struct ctl *q = C->ctl;
        for (; q; q = q->up) {
            bool mine = false;
            if (n->v == JS_UNDEF)
                mine = q->t == CT_LOOP || (q->t == CT_SWITCH && n->t == N_BREAK);
            else
                for (int i = 0; i < q->nlabel; i++)
                    mine |= q->label[i] == n->v;
            if (mine && (n->t == N_BREAK || q->t == CT_LOOP))
                break;
        }
        if (!q) {
            c_bad(C, n->t == N_BREAK ? "nothing to break out of" : "nothing to continue");
            break;
        }
        get_out(C, q);
        chain(C, n->t == N_BREAK ? &q->brk : &q->cont, I_JMP);
        break;
    }
    case N_THROW: expr(C, n->a), at_line(C, n->line), emit(C, I_THROW, 0); break;
    case N_TRY: {
        struct ctl f;
        int h = 0, end = 0;
        if (n->d)
            h = emit(C, I_TRYF, 0), push_ctl(C, &f, CT_TRY), f.fin = 0;
        if (n->c) {
            int c = emit(C, I_TRYC, 0);
            push_ctl(C, &t, CT_TRY);
            stmt(C, n->a);
            pop_ctl(C);
            emit(C, I_ENDTRY, 0);
            int j = emit(C, I_JMP, 0), nb = C->nb;
            patch(C, c);
            open_scope(C, n->sc, NULL);
            if (n->b)
                give(C, n->b, V_LET);
            else
                emit(C, I_POP, 0);
            stmt(C, n->c);
            C->nb = nb;
            patch(C, j);
        } else
            stmt(C, n->a);
        if (n->d) {
            pop_ctl(C);
            emit(C, I_ENDTRY, 0);
            emit(C, I_UNDEF, 0);
            chain(C, &f.fin, I_GOSUB);
            emit(C, I_POP, 0);
            end = emit(C, I_JMP, 0);
            patch(C, h);
            chain(C, &f.fin, I_GOSUB);
            emit(C, I_THROW, 0);
            unchain(C, f.fin, HERE(C));
            push_ctl(C, &t, CT_FIN);
            stmt(C, n->d);
            pop_ctl(C);
            emit(C, I_RETSUB, 0);
            patch(C, end);
        }
        break;
    }
    case N_SWITCH: {
        int nb = C->nb, dflt = -1;
        expr(C, n->a);
        push_ctl(C, &t, CT_SWITCH);
        t.nbind = nb;
        for (struct nm *m = n->sc->first; m; m = m->next)
            emit(C, I_LET, bind(C, m->name, m->kind, -1));
        for (struct node *c = n->b; c; c = c->next)
            for (struct node *b = c->b; b; b = b->next)
                if (b->t == N_FUNC && b->fn->decl)
                    block_fn(C, b->fn, nb);
        for (struct node *c = n->b; c; c = c->next) {
            if (!c->a)
                continue;
            emit(C, I_DUP, 0), expr(C, c->a), emit(C, I_SEQ, 0);
            c->op = 0;
            int j = emit(C, I_JT, 0);
            c->v = js_num(j);
        }
        int none = emit(C, I_JMP, 0), body = -1;
        /* each case starts by dropping the value, unless the one before falls into it */
        for (struct node *c = n->b; c; c = c->next) {
            int over = body >= 0 ? emit(C, I_JMP, 0) : -1;
            if (c->a)
                patch(C, (int)NUM(c->v));
            else
                dflt = HERE(C);
            emit(C, I_POP, 0);
            if (over >= 0)
                patch(C, over);
            for (struct node *b = c->b; b; b = b->next)
                stmt(C, b);
            body = HERE(C);
        }
        if (dflt >= 0)
            patch_to(C, none, dflt);
        else {
            int over = emit(C, I_JMP, 0);
            patch(C, none);
            emit(C, I_POP, 0);
            patch(C, over);
        }
        unchain(C, t.brk, HERE(C));
        pop_ctl(C);
        break;
    }
    case N_BLOCK: {
        int nb = C->nb;
        open_scope(C, n->sc, n->a);
        stmts(C, n->a);
        C->nb = nb;
        break;
    }
    case N_LABEL:
        if (C->nlabel < 4)
            C->label[C->nlabel++] = n->v;
        stmt(C, n->a);
        C->nlabel = 0;
        break;
    default: c_bad(C, "something that doesn't belong here");
    }
}
static void stmts(struct comp *C, struct node *n)
{
    for (; n && !C->P->bad; n = n->next)
        stmt(C, n);
}

/* The most values on the stack at once; and that every way to a place
 * leaves the same number there (it is a mistake of the compiler's if not). */
static bool measure_stack(struct comp *C)
{
    struct code *c = C->c;
    uint16_t *d = mem(C->J, c->n * 2 + 2, false);
    uint32_t *todo = mem(C->J, c->n * 4 + 4, false);
    bool ok = true;
    int n = 0, most = 0;
    if (!d || !todo)
        return false;
    d[0] = 1, todo[n++] = 0;
#define GO(a, x) do { uint32_t a_ = (uint32_t)(a); int x_ = (x); if (a_ >= c->n || (d[a_] && d[a_] != x_ + 1)) ok = false; else if (!d[a_]) d[a_] = (uint16_t)(x_ + 1), todo[n++] = a_; } while (0)
    while (n && ok) {
        uint32_t at = todo[--n], op = c->ops[at] & 255;
        int arg = (int)(c->ops[at] >> 8), x = d[at] - 1, in = op_in[op], out = op_out[op];
        if (op == I_CALL)
            in = arg + 2;
        else if (op == I_NEW)
            in = arg + 1;
        else if (op == I_NARRAY)
            in = arg;
        if (x < in) {
            ok = false;
            break;
        }
        int y = x - in + out;
        most = y > most ? y : most;
        switch (op) {
        case I_JMP: GO(arg, y); continue;
        case I_RET: case I_THROW: case I_RETSUB: continue;
        case I_JF: case I_JT: GO(arg, y); break;
        case I_JFK: case I_JTK: case I_JVK: case I_JDEF: GO(arg, x); break;
        case I_JNIL: GO(arg, x); break;
        case I_NEXT: case I_DONEA: GO(arg, x - in + 1); break;
        case I_TRYC: case I_TRYF: GO(arg, x + 1); break;
        case I_GOSUB: GO(arg, x + 1); break;
        }
        GO(at + 1, y);
    }
    mem_free(C->J, d), mem_free(C->J, todo);
    c->depth = (uint16_t)(most + 4);
    return ok;
}

static struct code *compile(struct parse *P, struct comp *up, struct fn *f, bool script)
{
    js *J = P->J;
    struct comp C = { .P = P, .J = J, .up = up, .fn = f, .temp = -1, .line = f->line };
    struct code *c = mem(J, sizeof *c, true);
    if (!c) {
        if (!P->bad)
            P->bad = true, no_room(J);
        return NULL;
    }
    c->h.kind = C_CODE;
    C.c = c;
    hold(P, (uint64_t)JS_T_STR << 48 | (uint64_t)(uintptr_t)PTR(J->name[A_empty]));
    c->name = f->name, c->nparams = (int16_t)f->nparams, c->strict = f->strict, c->arrow = f->arrow, c->gen = f->gen, c->async = f->async, c->method = f->method || f->arrow;
    c->ctor = f->ctor, c->derived = f->derived, c->simple = f->simple, c->script = script;
    c->rest = -1, c->file = P->file;
    for (int i = 0; i < SL_MANY; i++)
        c->slot[i] = -1;
    at_line(&C, f->line);

    /* parameters: the first slots, as they are given */
    if (f->simple) {
        for (struct node *p = f->params; p; p = p->next) {
            struct bind *b = find_bind(&C, p->v);
            if (b)
                new_slot(&C), b->slot = (uint16_t)(c->nslots - 1);      /* (a, a): the last */
            else
                bind(&C, p->v, V_VAR, -1);
        }
    } else {
        int n = 0;
        for (struct node *p = f->params; p; p = p->next)
            c->rest = p->t == N_SPREAD ? (int16_t)n : c->rest, n++, new_slot(&C);
    }
    c->nargs = c->nslots;
    if (f->self && !script) {           /* its own name */
        bind(&C, f->name, V_SELF, -1);
        c->slot[SL_FUNC] = (int16_t)(c->nslots - 1);
        bind(&C, special_name(J, SL_FUNC), V_SPECIAL, c->nslots - 1);
    }
    if (script) {
        C.temp = new_slot(&C);
        f->self = true;
        for (struct nm *m = f->vars.first; m; m = m->next)
            emit(&C, I_VARG, konst(&C, m->name));
        for (struct nm *m = f->top.first; m; m = m->next)
            emit(&C, I_TOPG, konst(&C, m->name)), emit(&C, I_NOP, m->kind == V_CONST);
    } else {
        for (struct nm *m = f->vars.first; m; m = m->next)
            if (!find_bind(&C, m->name) || (f->self && m->name == f->name && find_bind(&C, m->name)->kind == V_SELF)) {
                if (m->name == J->name[A_arguments] && !f->arrow) {
                    special(&C, SL_ARGS);
                    continue;
                }
                bind(&C, m->name, V_VAR, -1);
            }
    }
    int first_cells = c->nslots;
    if (f->gen || f->async)
        emit(&C, I_GENSTART, 0);
    if (!f->simple) {
        int i = 0;
        for (struct node *p = f->params; p; p = p->next, i++) {
            emit(&C, I_GETL, i);        /* ...rest was gathered by the call */
            give_or(&C, p->t == N_SPREAD ? p->a : p, V_VAR);
        }
    }
    if (f->expr)
        expr(&C, f->body), emit(&C, I_RET, 0);
    else {
        if (!script)
            for (struct nm *m = f->top.first; m; m = m->next)
                emit(&C, I_LET, bind(&C, m->name, m->kind, -1));
        for (struct node *b = f->body; b; b = b->next)
            if (b->t == N_FUNC && b->fn->decl) {
                closure(&C, b->fn);
                if (script)
                    emit(&C, I_DEFG, konst(&C, b->fn->name));
                else
                    set_ref(&C, b->fn->name, ref(&C, b->fn->name), false), emit(&C, I_POP, 0);
            }
        stmts(&C, f->body);
        if (script)
            emit(&C, I_GETL, C.temp);
        else
            emit(&C, I_UNDEF, 0);
        emit(&C, I_RET, 0);
    }
    if (f->fields && !P->bad)
        c->fields = NULL;
    /* variables inner functions use live in cells: now it is known which */
    if (!P->bad) {
        uint32_t m = 0;
        for (uint32_t i = 0; i < c->n; i++) {
            uint32_t op = c->ops[i] & 255, a = c->ops[i] >> 8;
            if (op >= I_GETL && op <= I_COPY) {
                if (a < c->nslots && C.celled[a])
                    c->ops[i] = (op - I_GETL + I_GETC) | a << 8;
                else if (op == I_COPY)
                    c->ops[i] = I_NOP;
            }
        }
        for (int i = 0; i < c->nslots; i++)
            m += C.celled[i];
        if (m && (c->cells = mem(J, m * 2, false)))
            for (int i = 0; i < c->nslots; i++)
                if (C.celled[i])
                    c->cells[c->ncells++] = (uint16_t)i;
        if (!measure_stack(&C) || (m && !c->cells))
            syntax(P, "the browser lost its way in this script");
        c->cache = mem(J, c->nk * 4 + 4, false);
    }
    (void)first_cells;
    mem_free(J, C.b), mem_free(J, C.celled);
    return c;
}

static struct code *compile_source(js *J, const char *src, int n, const char *name)     /* NULL: thrown */
{
    struct parse P = { .J = J, .s = src, .n = n, .line = 1, .name = name, .hold = js_array(J) };
    struct fn *f = new_fn(&P);
    struct code *c = NULL;
    P.file = hold(&P, js_str(J, name, -1));
    f->line = 1;
    P.fn = f, P.sc = &f->top;
    advance(&P);
    while (P.k.t == T_STR && !P.k.esc && str_is(J, P.k.v, "use strict") && !f->strict)
        f->strict = true;               /* read again below, as the expression it is */
    f->body = statements(&P, Q_RBRACE);
    if (is(&P, Q_RBRACE))
        syntax(&P, "a } too many");
    if (!P.bad)
        c = compile(&P, NULL, f, true);
    for (struct pool *p = P.mem, *q; p; p = q)
        q = p->next, mem_free(J, p);
    /* what the code holds on to, it marks itself; P.hold kept the rest alive until now */
    return P.bad ? NULL : c;
}
