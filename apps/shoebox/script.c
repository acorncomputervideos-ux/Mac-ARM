/*
 * Shoebox's script language, and editing text: see core.h and
 * docs/SHOEBOX.md. Original code. Included after core.c.
 *
 * A script is lines; `on click` ... `end` is what to do when something
 * happens. It is run straight from its text. Values are text; numbers have
 * four decimal places and are kept as whole ten-thousandths.
 */
#define SB_ONE 10000
enum { SB_VARS = 120, SB_ROOM = 160000, SB_DEEP = 24 };

struct sb_val { const char *s; int n; };
static struct { char name[SB_NAME]; char *s; } sb_var[SB_VARS];
static int sb_nvars;

static struct {
    struct sb_box *b;
    const struct sb_host *h;
    struct sb_run *r;
    const char *src;
    int pos, me, whose_card;            /* whose script src is: a thing's, or (-1) a card's */
    int how;                            /* 0 going on, else SB_STOPPED or SB_WRONG */
    int deep, calls, steps;
    const char *key;
    int tok, tpos;                      /* the token at pos: see lex */
    struct sb_val tv;
} S;
static char sb_room[SB_ROOM];           /* what expressions make */
static int sb_used;

/* ---- saying what is wrong ---- */
static void wrong_at(int pos, const char *a, const char *b, int bn, const char *c)
{
    if (S.how)
        return;
    S.how = SB_WRONG;
    struct sb_run *r = S.r;
    int line = 1, k = 0;
    for (int i = 0; i < pos && S.src[i]; i++)
        line += S.src[i] == '\n';
    r->error_line = line;
    r->error_thing = S.me;
    r->error_card = S.whose_card;
    for (; *a && k < 150; a++)
        r->error[k++] = *a;
    for (int i = 0; i < bn && i < 40 && k < 150; i++)
        r->error[k++] = b[i] == '\n' ? ' ' : b[i];
    for (; *c && k < 150; c++)
        r->error[k++] = *c;
    r->error[k] = 0;
}
static void wrong(const char *a, const char *b, int bn, const char *c) { wrong_at(S.tpos, a, b, bn, c); }

/* ---- tokens: 0 the line's end, w a word, n a number, s a string, or a sign ---- */
static int lex(void)
{
    const char *s = S.src;
    int i = S.pos;
    while (s[i] == ' ' || s[i] == '\t')
        i++;
    S.tpos = i;
    S.tv = (struct sb_val){ s + i, 1 };
    int c = (unsigned char)s[i];
    if (!c || c == '\n' || c == '\r' || (c == '-' && s[i + 1] == '-')) {
        S.pos = i;
        S.tv.n = 0;
        return S.tok = 0;
    }
    if (c == '"') {
        int e = i + 1;
        while (s[e] && s[e] != '"' && s[e] != '\n' && s[e] != '\r')
            e++;
        S.tv = (struct sb_val){ s + i + 1, e - i - 1 };
        if (s[e] != '"')
            wrong("The closing \" is missing.", "", 0, "");
        S.pos = e + (s[e] == '"');
        return S.tok = 's';
    }
    int e = i + 1;
    while (c == '#' && e < i + 7 && (sb_digit(s[e]) || (sb_low(s[e]) >= 'a' && sb_low(s[e]) <= 'f')))
        e++;
    if (c == '#' && e == i + 7) {       /* #ff8000: a colour, as good as "#ff8000" */
        S.tok = 's';
    } else if (e = i + 1, sb_letter(c)) {
        while (sb_letter(s[e]) || sb_digit(s[e]))
            e++;
        S.tok = 'w';
    } else if (sb_digit(c) || (c == '.' && sb_digit(s[e]))) {
        while (sb_digit(s[e]) || (s[e] == '.' && sb_digit(s[e + 1])))
            e++;
        S.tok = 'n';
    } else {
        S.tok = c;
        if (c == '<' && s[e] == '=')
            S.tok = 'l', e++;
        else if (c == '>' && s[e] == '=')
            S.tok = 'g', e++;
        else if (c == '<' && s[e] == '>')
            S.tok = '#', e++;
        else if (c == '&' && s[e] == '&')
            S.tok = 'j', e++;
    }
    S.tv.n = e - i;
    S.pos = e;
    return S.tok;
}
/* S.tok is always the next, unused one; S.pos is after it. */
static void go_to(int pos) { S.pos = pos; lex(); }
static bool is(const char *w) { return S.tok == 'w' && sb_same(S.tv.s, S.tv.n, w, (int)strlen(w)); }
static bool eat(const char *w)
{
    if (!is(w))
        return false;
    lex();
    return true;
}
static bool eat_sign(int c)
{
    if (S.tok != c)
        return false;
    lex();
    return true;
}
static bool want(const char *w)
{
    if (eat(w))
        return true;
    wrong("I expected the word ", w, (int)strlen(w), " here.");
    return false;
}
static bool next_line(void)             /* false: that was the last */
{
    int i = S.tok ? S.pos : S.tpos;
    while (S.src[i] && S.src[i] != '\n' && S.src[i] != '\r')
        i++;
    if (!S.src[i])
        return false;
    go_to(i + 1);
    return true;
}
static int peek(void)                   /* the token after this one, which stays */
{
    int pos = S.pos, tok = S.tok, tpos = S.tpos, how = S.how;
    struct sb_val v = S.tv;
    int t = lex();
    S.pos = pos;
    S.tok = tok;
    S.tpos = tpos;
    S.tv = v;
    if (S.how != how)
        S.how = how;                    /* it is said when its turn comes */
    return t;
}

/* ---- values ---- */
static const struct sb_val v_none = { "", 0 };
static struct sb_val v_str(const char *s) { return (struct sb_val){ s, (int)strlen(s) }; }
static struct sb_val v_bool(bool b) { return v_str(b ? "true" : "false"); }
static char *room(int n)
{
    if (n < 0 || n > SB_ROOM - sb_used) {
        wrong("That makes more text than Shoebox can hold.", "", 0, "");
        return NULL;
    }
    char *p = sb_room + sb_used;
    sb_used += n;
    return p;
}
static struct sb_val v_keep(const char *s, int n)
{
    char *p = room(n);
    if (!p)
        return v_none;
    memcpy(p, s, (size_t)n);
    return (struct sb_val){ p, n };
}
static struct sb_val v_join(struct sb_val a, const char *mid, struct sb_val b)
{
    int m = (int)strlen(mid);
    char *p = room(a.n + m + b.n);
    if (!p)
        return v_none;
    memcpy(p, a.s, (size_t)a.n);
    memcpy(p + a.n, mid, (size_t)m);
    memcpy(p + a.n + m, b.s, (size_t)b.n);
    return (struct sb_val){ p, a.n + m + b.n };
}
static struct sb_val v_num(int64_t v)
{
    char d[32];
    int n = 0;
    uint64_t u = v < 0 ? 0u - (uint64_t)v : (uint64_t)v;
    int part = (int)(u % SB_ONE);
    u /= SB_ONE;
    char t[8];
    int k = 0;
    for (int div = SB_ONE / 10; part; part %= div, div /= 10) {
        t[k++] = (char)('0' + part / div);
        if (div == 1)
            break;
    }
    while (k && t[k - 1] == '0')
        k--;
    for (int i = k; i--;)
        d[n++] = t[i];
    if (k)
        d[n++] = '.';
    do
        d[n++] = (char)('0' + u % 10);
    while (u /= 10);
    if (v < 0)
        d[n++] = '-';
    char *p = room(n);
    if (!p)
        return v_none;
    for (int i = 0; i < n; i++)
        p[i] = d[n - 1 - i];
    return (struct sb_val){ p, n };
}
static bool number(struct sb_val v, int64_t *out)
{
    int i = 0, n = v.n;
    while (n && (v.s[n - 1] == ' ' || v.s[n - 1] == '\n'))
        n--;
    while (i < n && v.s[i] == ' ')
        i++;
    *out = 0;
    if (i == n)
        return true;                    /* nothing: 0 */
    bool minus = v.s[i] == '-';
    i += minus;
    int64_t w = 0;
    int digits = 0;
    for (; i < n && sb_digit(v.s[i]); i++, digits++)
        if ((w = w * 10 + v.s[i] - '0') > 90000000000000LL)
            return false;
    w *= SB_ONE;
    if (i < n && v.s[i] == '.') {
        i++;
        for (int64_t unit = SB_ONE / 10; i < n && sb_digit(v.s[i]); i++, digits++, unit /= 10)
            w += unit * (v.s[i] - '0');
    }
    if (i < n || !digits)
        return false;
    *out = minus ? -w : w;
    return true;
}
static int64_t num(struct sb_val v)
{
    int64_t n = 0;
    if (!S.how && !number(v, &n))
        wrong("\"", v.s, v.n, "\" isn't a number.");
    return S.how ? 0 : n;
}
static int whole(struct sb_val v)
{
    int64_t n = num(v) / SB_ONE;
    return (int)SB_MIN(SB_MAX(n, -1000000000), 1000000000);
}
static struct sb_val v_int(int n) { return v_num((int64_t)n * SB_ONE); }
static bool truth(struct sb_val v)
{
    if (sb_same(v.s, v.n, "true", 4) || sb_same(v.s, v.n, "yes", 3))
        return true;
    if (v.n && !sb_same(v.s, v.n, "false", 5) && !sb_same(v.s, v.n, "no", 2))
        wrong("\"", v.s, v.n, "\" is neither true nor false.");
    return false;
}

static const struct { const char *name; uint32_t c; } sb_colours[] = {
    { "black", 0x101014 }, { "white", 0xffffff }, { "grey", 0x9a9aa4 }, { "gray", 0x9a9aa4 }, { "silver", 0xd8d8e0 },
    { "red", 0xd8342c }, { "orange", 0xf08a24 }, { "yellow", 0xf8d648 }, { "green", 0x3f9e4d }, { "lime", 0x9ed84a },
    { "teal", 0x2a9d8f }, { "blue", 0x2f6fd0 }, { "sky", 0x9fd3f5 }, { "navy", 0x1d2f5e }, { "purple", 0x7a4fb5 },
    { "pink", 0xf49ac1 }, { "brown", 0x8a5a34 }, { "sand", 0xecd9ac }, { "cream", 0xfffdf4 }, { "night", 0x14182e },
};
bool sb_colour(const char *s, int n, uint32_t *c)
{
    for (size_t i = 0; i < sizeof sb_colours / sizeof sb_colours[0]; i++)
        if (sb_same(s, n, sb_colours[i].name, (int)strlen(sb_colours[i].name))) {
            *c = sb_colours[i].c;
            return true;
        }
    if (n == 7 && s[0] == '#') {
        *c = in_hex(s + 1, 6);
        return true;
    }
    return false;
}

/* ---- variables ---- */
void sb_forget(void)
{
    for (int i = 0; i < sb_nvars; i++)
        sb_set(&sb_var[i].s, NULL, 0);
    sb_nvars = 0;
}
static int var_find(struct sb_val w)
{
    for (int i = 0; i < sb_nvars; i++)
        if (sb_same(sb_var[i].name, (int)strlen(sb_var[i].name), w.s, SB_MIN(w.n, SB_NAME - 1)))
            return i;
    return -1;
}
static void var_put(struct sb_val w, struct sb_val v)
{
    int i = var_find(w);
    if (i < 0) {
        if (sb_nvars == SB_VARS) {
            wrong("There are too many different names; the last is ", w.s, w.n, ".");
            return;
        }
        i = sb_nvars++;
        sb_var[i].s = NULL;
        sb_name(sb_var[i].name, w.s, w.n);
    }
    if (!sb_set(&sb_var[i].s, v.s, v.n))
        wrong("There isn't enough memory.", "", 0, "");
}

/* ---- expressions ---- */
static struct sb_val expr(void);
static struct sb_val primary(void);

enum { P_TEXT, P_X, P_Y, P_WIDTH, P_HEIGHT, P_COLOUR, P_COLOR, P_INK, P_NAME, P_SIZE, P_COUNT };
static const char *const prop_name[P_COUNT] = { "text", "x", "y", "width", "height", "colour", "color", "ink", "name", "size" };
static int prop(void)                   /* `text of`, `x of`..., eaten; -1: something else */
{
    for (int i = 0; i < P_COUNT; i++)
        if (is(prop_name[i])) {
            int pos = S.pos, tok = S.tok, tpos = S.tpos;
            struct sb_val v = S.tv;
            lex();
            if (eat("of") || (i == P_TEXT && S.tok == 's'))
                return i;
            S.pos = pos;
            S.tok = tok;
            S.tpos = tpos;
            S.tv = v;
        }
    return -1;
}
static int which(void)                  /* a thing: `me` or its name; -1 with an error */
{
    if (eat("me")) {
        if (S.me < 0)
            wrong("Only a thing's own script can say me; this is a card's.", "", 0, "");
        return S.how ? -1 : S.me;
    }
    struct sb_val v = primary();
    int i = S.how ? -1 : sb_find_thing(S.b, S.b->at, v.s, v.n);
    if (i < 0)
        wrong("There is nothing called \"", v.s, v.n, "\" on this card.");
    return i;
}
static struct sb_val v_colour(uint32_t c)
{
    char *p = room(7);
    if (!p)
        return v_none;
    p[0] = '#';
    for (int i = 0; i < 6; i++)
        p[1 + i] = "0123456789abcdef"[c >> (20 - 4 * i) & 15];
    return (struct sb_val){ p, 7 };
}
static struct sb_val prop_get(int p, int i)
{
    if (i < 0)
        return v_none;
    const struct sb_thing *t = &S.b->thing[i];
    switch (p) {
    case P_TEXT:   return v_keep(sb_str(t->text), (int)strlen(sb_str(t->text)));
    case P_X:      return v_int(t->x + t->w / 2);
    case P_Y:      return v_int(t->y + t->h / 2);
    case P_WIDTH:  return v_int(t->w);
    case P_HEIGHT: return v_int(t->h);
    case P_INK:    return v_colour(t->ink);
    case P_NAME:   return v_str(t->name);
    case P_SIZE:   return v_int(t->size);
    default:       return v_colour(t->colour);
    }
}
static void place(struct sb_thing *t, int x, int y)    /* by its middle */
{
    t->x = SB_MIN(SB_MAX(x, -4000), 4000) - t->w / 2;
    t->y = SB_MIN(SB_MAX(y, -4000), 4000) - t->h / 2;
}
static void prop_put(int p, int i, struct sb_val v)
{
    if (i < 0 || S.how)
        return;
    struct sb_thing *t = &S.b->thing[i];
    int cx = t->x + t->w / 2, cy = t->y + t->h / 2;
    switch (p) {
    case P_TEXT:
        if (!sb_set(&t->text, v.s, v.n))
            wrong("There isn't enough memory.", "", 0, "");
        break;
    case P_X: place(t, whole(v), cy); break;
    case P_Y: place(t, cx, whole(v)); break;
    case P_WIDTH:
        t->w = SB_MIN(SB_MAX(whole(v), 1), 2000);
        place(t, cx, cy);
        break;
    case P_HEIGHT:
        t->h = SB_MIN(SB_MAX(whole(v), 1), 2000);
        place(t, cx, cy);
        break;
    case P_NAME: sb_name(t->name, v.s, v.n); break;
    case P_SIZE: t->size = (uint8_t)SB_MIN(SB_MAX(whole(v), 1), 96); break;
    default:
        if (!sb_colour(v.s, v.n, p == P_INK ? &t->ink : &t->colour))
            wrong("I don't know the colour \"", v.s, v.n, "\". Try red, sky or #ff8000.");
    }
    if (!S.how)
        S.h->changed(i);
}

/* Words, items (between commas), lines and characters. */
enum { C_WORD, C_ITEM, C_LINE, C_CHAR, C_COUNT };
static const char *const chunk_name[C_COUNT] = { "word", "item", "line", "character" };
static const char *const chunks_name[C_COUNT] = { "words", "items", "lines", "characters" };
static bool chunk_next(int kind, struct sb_val v, int *pos, struct sb_val *out)
{
    int i = *pos;
    if (kind == C_CHAR) {
        if (i >= v.n)
            return false;
        *out = (struct sb_val){ v.s + i, 1 };
        *pos = i + 1;
        return true;
    }
    if (kind == C_WORD) {
        while (i < v.n && (v.s[i] == ' ' || v.s[i] == '\n'))
            i++;
        if (i >= v.n)
            return false;
        int e = i;
        while (e < v.n && v.s[e] != ' ' && v.s[e] != '\n')
            e++;
        *out = (struct sb_val){ v.s + i, e - i };
        *pos = e;
        return true;
    }
    if (i > v.n || !v.n)
        return false;
    int e = i, stop = kind == C_ITEM ? ',' : '\n';
    while (e < v.n && v.s[e] != stop)
        e++;
    *pos = e + 1;
    while (kind == C_ITEM && i < e && v.s[i] == ' ')
        i++;
    *out = (struct sb_val){ v.s + i, e - i };
    return true;
}
static int chunk_count(int kind, struct sb_val v)
{
    int n = 0, pos = 0;
    struct sb_val t;
    while (chunk_next(kind, v, &pos, &t))
        n++;
    return n;
}

static uint32_t sb_seed;
static uint32_t sb_random(uint32_t n)
{
    if (!sb_seed) {
        char t[24] = "";
        S.h->look(2, t, sizeof t);
        sb_seed = 2463534242u;
        for (int i = 0; t[i]; i++)
            sb_seed = sb_seed * 31 + (unsigned char)t[i];
        sb_seed |= 1;
    }
    sb_seed ^= sb_seed << 13;
    sb_seed ^= sb_seed >> 17;
    sb_seed ^= sb_seed << 5;
    return (sb_seed >> 2) % n;
}

/* Functions: f(a), f(a, b) or, with one, f of a. */
enum { F_RANDOM, F_LENGTH, F_UPPER, F_LOWER, F_ROUND, F_ABS, F_ROOT, F_MIN, F_MAX, F_WORDS, F_ITEMS, F_LINES, F_CHARACTERS,
       F_EXISTS, F_SHOWN, F_TOUCHING, F_COUNT };
static const char *const func_name[F_COUNT] = { "random", "length", "upper", "lower", "round", "abs", "root", "min", "max",
                                                "words", "items", "lines", "characters", "exists", "shown", "touching" };
/* Names with a value of their own */
enum { N_TRUE, N_FALSE, N_CARD, N_CARDS, N_CARDNAME, N_TIME, N_DATE, N_TICKS, N_MOUSEX, N_MOUSEY, N_KEY, N_EMPTY, N_SPACE, N_NEWLINE,
       N_QUOTE, N_COMMA, N_COUNT };
static const char *const fixed_name[N_COUNT] = { "true", "false", "card", "cards", "cardname", "time", "date", "ticks", "mousex",
                                                 "mousey", "key", "empty", "space", "newline", "quote", "comma" };
static bool reserved(struct sb_val w)
{
    static const char *const more[] = { "me", "the", "of", "to", "by", "and", "or", "not", "is", "then", "else", "end", "with", "into",
                                        "after", "before", "mod", "contains", "times", "from" };
    for (int i = 0; i < N_COUNT; i++)
        if (sb_same(w.s, w.n, fixed_name[i], (int)strlen(fixed_name[i])))
            return true;
    for (size_t i = 0; i < sizeof more / sizeof more[0]; i++)
        if (sb_same(w.s, w.n, more[i], (int)strlen(more[i])))
            return true;
    return false;
}

static struct sb_val func(int f)
{
    bool paren = eat_sign('(');
    if (!paren && !eat("of")) {
        wrong(func_name[f], "", 0, " needs something in brackets after it.");
        return v_none;
    }
    struct sb_val r = v_none;
    if (f == F_EXISTS) {
        struct sb_val v = primary();
        r = v_bool(sb_find_thing(S.b, S.b->at, v.s, v.n) >= 0);
    } else if (f == F_SHOWN) {
        int i = which();
        r = v_bool(i >= 0 && !S.b->thing[i].hidden);
    } else if (f == F_TOUCHING) {
        int i = which(), k = -1;
        if (!S.how && !eat_sign(','))
            wrong("touching needs two things: touching(\"Duck\", \"Bread\").", "", 0, "");
        if (!S.how)
            k = which();
        if (!S.how) {
            const struct sb_thing *a = &S.b->thing[i], *c = &S.b->thing[k];
            r = v_bool(!a->hidden && !c->hidden && a->x < c->x + c->w && c->x < a->x + a->w && a->y < c->y + c->h && c->y < a->y + a->h);
        }
    } else {
        struct sb_val v = paren ? expr() : primary();
        int64_t n;
        switch (f) {
        case F_RANDOM: r = v_int(1 + (int)sb_random((uint32_t)SB_MAX(whole(v), 1))); break;
        case F_LENGTH: r = v_int(v.n); break;
        case F_UPPER:
        case F_LOWER: {
            char *p = room(v.n);
            if (!p)
                break;
            for (int i = 0; i < v.n; i++)
                p[i] = (char)(f == F_LOWER ? sb_low(v.s[i]) : v.s[i] >= 'a' && v.s[i] <= 'z' ? v.s[i] - 32 : v.s[i]);
            r = (struct sb_val){ p, v.n };
            break;
        }
        case F_ROUND:
            n = num(v);
            r = v_num((n + (n < 0 ? -SB_ONE / 2 : SB_ONE / 2)) / SB_ONE * SB_ONE);
            break;
        case F_ABS: n = num(v); r = v_num(n < 0 ? -n : n); break;
        case F_ROOT: {
            n = num(v);
            if (n < 0 || n > 90000000000000LL) {
                wrong("I can't take the root of ", v.s, v.n, ".");
                break;
            }
            uint64_t x = (uint64_t)n * SB_ONE, lo = 0, hi = 1000000000;
            while (lo < hi) {
                uint64_t m = (lo + hi + 1) / 2;
                if (m * m <= x)
                    lo = m;
                else
                    hi = m - 1;
            }
            r = v_num((int64_t)lo);
            break;
        }
        case F_MIN:
        case F_MAX:
            n = num(v);
            while (!S.how && eat_sign(',')) {
                int64_t m = num(expr());
                n = (f == F_MIN) == (m < n) ? m : n;
            }
            r = v_num(n);
            break;
        default: r = v_int(chunk_count(f - F_WORDS, v)); break;
        }
    }
    if (paren && !S.how && !eat_sign(')'))
        wrong("A closing ) is missing.", "", 0, "");
    return S.how ? v_none : r;
}

static struct sb_val primary(void)
{
    struct sb_val v = S.tv;
    if (S.how)
        return v_none;
    if (S.deep > 60) {
        wrong("That is too complicated.", "", 0, "");
        return v_none;
    }
    switch (S.tok) {
    case 's':
        lex();
        return v;
    case 'n': {
        int64_t n;
        if (!number(v, &n))
            wrong("The number ", v.s, v.n, " is too big, or odd.");
        lex();
        return v;
    }
    case '(':
        lex();
        v = expr();
        if (!eat_sign(')'))
            wrong("A closing ) is missing.", "", 0, "");
        return v;
    case '-':
        lex();
        S.deep++;
        v = primary();
        S.deep--;
        return v_num(-num(v));
    case 'w':
        break;
    default:
        wrong(S.tok ? "I don't understand " : "Something is missing at the end of the line.", v.s, v.n, S.tok ? " here." : "");
        return v_none;
    }
    while (is("the"))
        lex();
    if (S.tok != 'w')
        return S.tok == 's' || S.tok == 'n' ? primary() : v_none;
    int p = prop();
    if (p >= 0)
        return prop_get(p, which());
    int after = peek();
    for (int i = 0; i < C_COUNT; i++)
        if ((is(chunk_name[i]) || (i == C_CHAR && is("char"))) && (after == 'n' || after == 'w' || after == '(' || after == '-')) {
            lex();
            S.deep++;
            int k = whole(primary());
            if (!S.how && want("of"))
                v = primary();
            S.deep--;
            if (S.how)
                return v_none;
            if (k < 0)
                k += chunk_count(i, v) + 1;
            int pos = 0;
            struct sb_val t = v_none;
            for (int j = 0; j < k; j++)
                if (!chunk_next(i, v, &pos, &t))
                    return v_none;
            return k > 0 ? t : v_none;
        }
    v = S.tv;
    for (int i = 0; i < F_COUNT; i++)
        if (is(func_name[i])) {
            int next = peek();
            if (next != '(' && next != 'w')
                break;                  /* a name that happens to be the same */
            lex();
            if (next == 'w' && !is("of"))
                break;
            S.deep++;
            v = func(i);
            S.deep--;
            return v;
        }
    if (S.tv.s != v.s)                  /* `random` and then some word: random is a name */
        goto name;
    for (int i = 0; i < N_COUNT; i++)
        if (is(fixed_name[i])) {
            char t[80] = "";
            lex();
            switch (i) {
            case N_CARD:     return v_int(S.b->at);
            case N_CARDS:    return v_int(S.b->ncards);
            case N_CARDNAME: return v_str(S.b->card[S.b->at].name);
            case N_TIME: case N_DATE: case N_TICKS: case N_MOUSEX: case N_MOUSEY:
                S.h->look(i - N_TIME, t, sizeof t);
                return v_keep(t, (int)strlen(t));
            case N_KEY:      return v_str(S.key ? S.key : "");
            case N_EMPTY:    return v_none;
            case N_SPACE:    return v_str(" ");
            case N_NEWLINE:  return v_str("\n");
            case N_QUOTE:    return v_str("\"");
            case N_COMMA:    return v_str(",");
            default:         return v_bool(i == N_TRUE);
            }
        }
    if (reserved(v)) {
        wrong("I didn't expect the word ", v.s, v.n, " here.");
        return v_none;
    }
    lex();
name:;
    int i = var_find(v);
    return i < 0 ? v : v_keep(sb_str(sb_var[i].s), (int)strlen(sb_str(sb_var[i].s)));
}

static int64_t times(int64_t a, int64_t b)
{
    int64_t x, y, r;
    if (__builtin_mul_overflow(a / SB_ONE, b, &x) || __builtin_mul_overflow(a % SB_ONE, b, &y) || __builtin_add_overflow(x, y / SB_ONE, &r) ||
        r > 900000000000000000LL || r < -900000000000000000LL) {
        wrong("That number is too big.", "", 0, "");
        return 0;
    }
    return r;
}
static struct sb_val product(void)
{
    struct sb_val v = primary();
    while (!S.how && (S.tok == '*' || S.tok == '/' || is("mod"))) {
        int op = S.tok;
        lex();
        int64_t a = num(v), b = num(primary());
        if (S.how)
            break;
        if (op == '*') {
            v = v_num(times(a, b));
        } else if (!b) {
            wrong("I can't divide by nothing.", "", 0, "");
        } else if (op == '/') {
            int64_t q = a / b, r = a % b, big;
            if (__builtin_mul_overflow(q, SB_ONE, &big) || big > 900000000000000000LL || big < -900000000000000000LL)
                wrong("That number is too big.", "", 0, "");
            else
                v = v_num(big + (r > 900000000000000LL || r < -900000000000000LL ? r / (b / SB_ONE) : r * SB_ONE / b));
        } else {
            v = v_num(a % b);
        }
    }
    return v;
}
static struct sb_val sum(void)
{
    struct sb_val v = product();
    while (!S.how && (S.tok == '+' || S.tok == '-')) {
        int op = S.tok;
        lex();
        int64_t a = num(v), b = num(product());
        int64_t r = op == '+' ? a + b : a - b;          /* both within 0.9e18, or an error */
        if (r > 900000000000000000LL || r < -900000000000000000LL)
            wrong("That number is too big.", "", 0, "");
        else
            v = v_num(r);
    }
    return v;
}
static struct sb_val joined(void)
{
    struct sb_val v = sum();
    while (!S.how && (S.tok == '&' || S.tok == 'j')) {
        int op = S.tok;
        lex();
        v = v_join(v, op == 'j' ? " " : "", sum());
    }
    return v;
}
static struct sb_val compared(void)
{
    struct sb_val v = joined();
    while (!S.how) {
        int op = S.tok;
        if (is("is"))
            op = '=';
        else if (is("contains"))
            op = 'c';
        else if (op != '=' && op != '<' && op != '>' && op != 'l' && op != 'g' && op != '#')
            break;
        lex();
        if (op == '=' && eat("not"))
            op = '#';
        struct sb_val w = joined();
        if (S.how)
            break;
        int64_t a, b;
        int d = 0;
        if (op == 'c') {
            v = v_bool(sb_in(v.s, v.n, w.s, w.n) >= 0);
            continue;
        }
        if (v.n && w.n && number(v, &a) && number(w, &b)) {
            d = a < b ? -1 : a > b;
        } else {
            for (int i = 0; !d && i < v.n && i < w.n; i++)
                d = sb_low(v.s[i]) - sb_low(w.s[i]);
            if (!d)
                d = v.n - w.n;
        }
        v = v_bool(op == '=' ? !d : op == '#' ? d != 0 : op == '<' ? d < 0 : op == '>' ? d > 0 : op == 'l' ? d <= 0 : d >= 0);
    }
    return v;
}
static struct sb_val negated(void)
{
    bool flip = false;
    while (eat("not"))
        flip = !flip;
    struct sb_val v = compared();
    return flip && !S.how ? v_bool(!truth(v)) : v;
}
static struct sb_val both(void)
{
    struct sb_val v = negated();
    while (!S.how && eat("and")) {
        bool a = truth(v), b = truth(negated());
        v = v_bool(a && b);
    }
    return v;
}
static struct sb_val expr(void)
{
    if (++S.deep > 60)
        wrong("That is too complicated.", "", 0, "");
    struct sb_val v = S.how ? v_none : both();
    while (!S.how && eat("or")) {
        bool a = truth(v), b = truth(both());
        v = v_bool(a || b);
    }
    S.deep--;
    return S.how ? v_none : v;
}

/* ---- statements ---- */
enum { DO_ON, DO_LEAVE };               /* DO_LEAVE: `exit repeat` */
static int block(bool loose);
static const char *cstr(struct sb_val v)       /* with a 0 at its end */
{
    char *p = room(v.n + 1);
    if (!p)
        return "";
    memcpy(p, v.s, (size_t)v.n);
    p[v.n] = 0;
    return p;
}

static bool breathe(void)
{
    if (!S.how && (++S.steps & 63) == 0 && !S.h->breathe())
        S.how = SB_STOPPED;
    return !S.how;
}

struct target { int prop, thing; struct sb_val name; };
static struct target target(void)       /* where a value can be put */
{
    struct target t = { -1, -1, v_none };
    while (is("the"))
        lex();
    if ((t.prop = prop()) >= 0) {
        t.thing = which();
        return t;
    }
    t.name = S.tv;
    if (S.tok == 's')                   /* put "x" into "Score": the thing's text */
        t.prop = P_TEXT, t.thing = which();
    else if (S.tok != 'w' || reserved(S.tv))
        wrong("I can't put anything into ", S.tv.s, S.tv.n, S.tok ? "." : "nothing.");
    else
        lex();
    return t;
}
static struct sb_val target_get(const struct target *t)
{
    if (t->prop >= 0)
        return prop_get(t->prop, t->thing);
    int i = var_find(t->name);
    return i < 0 ? v_none : v_keep(sb_str(sb_var[i].s), (int)strlen(sb_str(sb_var[i].s)));
}
static void target_put(const struct target *t, struct sb_val v)
{
    if (S.how)
        return;
    if (t->prop >= 0)
        prop_put(t->prop, t->thing, v);
    else
        var_put(t->name, v);
}

/* From the line at hand to the `end` or `else` that belongs to where we
 * are, over blocks inside. */
static bool block_if(void)              /* `if ... then` with nothing after it */
{
    while (S.tok && !is("then"))
        lex();
    return eat("then") && !S.tok;
}
static void skip(void)
{
    int depth = 0;
    for (;;) {
        if (is("end") && depth-- == 0)
            return;
        if (!depth && is("else"))
            return;
        if (is("repeat") || is("on"))
            depth++;
        else if (is("if") && block_if())
            depth++;
        if (S.how)
            return;
        if (!next_line()) {
            wrong("An end is missing.", "", 0, "");
            return;
        }
    }
}

static int one(void);                   /* a statement on this line */

static int do_if(void)
{
    bool c = truth(expr());
    if (S.how || !want("then"))
        return DO_ON;
    if (S.tok) {                        /* on one line */
        if (!c) {
            while (S.tok && !is("else"))
                lex();
            if (!S.tok)
                return DO_ON;
        } else {
            int f = one();
            if (S.how || f != DO_ON)
                return f;
            if (S.tok && !is("else"))
                wrong("I don't understand ", S.tv.s, S.tv.n, " here.");
            while (S.tok)
                lex();
            return DO_ON;
        }
        lex();
        return one();
    }
    int flow = DO_ON;
    for (bool done = false; !S.how;) {
        next_line();
        if (c && !done) {
            done = true;
            if ((flow = block(false)) != DO_ON || S.how)
                return flow;
        } else {
            skip();
        }
        if (S.how || eat("end")) {
            while (!S.how && S.tok)
                lex();
            return DO_ON;
        }
        lex();                          /* else */
        c = true;
        if (eat("if")) {
            c = !done && truth(expr());
            if (done)
                while (S.tok && !is("then"))
                    lex();
            if (S.how || !want("then"))
                return DO_ON;
        }
        if (S.tok)
            wrong("Put what comes after else on a line of its own.", "", 0, "");
    }
    return flow;
}

static int do_repeat(void)
{
    enum { FOREVER, TIMES, WHILE, UNTIL, WITH } kind = FOREVER;
    int64_t n = 0, i = 0, to = 0;
    int cond = 0, flow = DO_ON;
    struct sb_val name = v_none;
    if (eat("while"))
        kind = WHILE, cond = S.tpos;
    else if (eat("until"))
        kind = UNTIL, cond = S.tpos;
    else if (eat("with")) {
        kind = WITH;
        name = S.tv;
        if (S.tok != 'w' || reserved(name))
            wrong("repeat with needs a name: repeat with i = 1 to 10.", "", 0, "");
        lex();
        if (!eat_sign('=') && !S.how)
            want("from");
        i = num(expr());
        if (!S.how && want("to"))
            to = num(expr());
    } else if (S.tok && !eat("forever")) {
        kind = TIMES;
        n = whole(expr());
        eat("times");
    }
    if (kind != WHILE && kind != UNTIL && S.tok)
        wrong("I don't understand ", S.tv.s, S.tv.n, " here.");
    if (S.how)
        return DO_ON;
    int head = S.pos;
    for (int64_t k = 0; breathe(); k++) {
        int mark = sb_used;
        bool on = flow != DO_LEAVE;
        if (!on) {
            ;
        } else if (kind == TIMES) {
            on = k < n;
        } else if (kind == WITH) {
            if ((on = i <= to))
                var_put(name, v_num(i));
            i += SB_ONE;
        } else if (kind != FOREVER) {
            go_to(cond);
            on = truth(expr()) == (kind == WHILE);
            if (S.tok)
                wrong("I don't understand ", S.tv.s, S.tv.n, " here.");
        }
        sb_used = mark;
        if (S.how)
            return DO_ON;
        go_to(head);
        if (!next_line())
            wrong("An end is missing.", "", 0, "");
        if (!on || S.how)
            break;
        flow = block(false);
        if (S.how)
            return DO_ON;
        if (flow == DO_ON && !is("end"))
            wrong("This else has no if.", "", 0, "");
    }
    if (S.how)
        return DO_ON;
    skip();
    if (!S.how && !eat("end"))
        wrong("This else has no if.", "", 0, "");
    while (!S.how && S.tok)
        lex();
    return DO_ON;
}

static bool call(const char *src, int me, int card, const char *what, bool loose);
static bool sb_closing;                 /* an `on close` is running: a go in it closes nothing more */
static int back[32], nback;             /* where one has been */
void sb_left(int card)
{
    if (nback == 32) {
        memmove(back, back + 1, sizeof back - sizeof back[0]);
        nback--;
    }
    back[nback++] = card;
}
static void do_go(void)
{
    struct sb_box *b = S.b;
    int to = 0;
    bool forget = false;
    eat("to");
    if (eat("next"))
        to = b->at % b->ncards + 1;
    else if (eat("previous"))
        to = (b->at + b->ncards - 2) % b->ncards + 1;
    else if (eat("first"))
        to = 1;
    else if (eat("last"))
        to = b->ncards;
    else if (eat("back")) {
        forget = true;
        to = nback ? back[--nback] : b->at;
        to = SB_MIN(to, b->ncards);
    } else {
        eat("card");
        struct sb_val v = expr();
        if (!S.how && !(to = sb_find_card(b, v.s, v.n)))
            wrong("There is no card called \"", v.s, v.n, "\".");
    }
    eat("card");
    const char *effect = "";
    if (!S.how && eat("with"))
        effect = cstr(expr());
    if (S.how)
        return;
    char how[12];
    int k = 0;
    for (; effect[k] && k < 11; k++)
        how[k] = effect[k];
    how[k] = 0;
    if (to != b->at && !sb_closing) {
        sb_closing = true;
        if (!call(b->card[b->at].script, -1, b->at, "close", false))
            call(b->card[0].script, -1, 0, "close", false);
        sb_closing = false;
        if (S.how)
            return;
    }
    if (to != b->at && !forget)
        sb_left(b->at);
    b->at = to;
    S.h->go(to, how);
}

static int find_on(const char *src, const char *what, bool loose);
static bool call(const char *src, int me, int card, const char *what, bool loose)      /* false: it has none of that name */
{
    if (!src)
        return false;
    const char *osrc = S.src;
    int pos = S.pos, tok = S.tok, tpos = S.tpos, ome = S.me, ocard = S.whose_card, deep = S.deep;
    struct sb_val tv = S.tv;
    S.deep = 0;
    S.me = me;
    S.whose_card = card;
    int there = find_on(src, what, loose);
    if (there && ++S.calls > SB_DEEP)
        wrong("", what, (int)strlen(what), " does itself, over and over.");
    if (there && !S.how) {
        block(there == 2);
        if (!S.how && there == 2 && S.tok)
            wrong("This ", S.tv.s, S.tv.n, " has nothing to go with.");
    }
    if (there)
        S.calls--;
    S.src = osrc;
    S.pos = pos;
    S.tok = tok;
    S.tpos = tpos;
    S.tv = tv;
    S.me = ome;
    S.whose_card = ocard;
    S.deep = deep;
    return there != 0;
}

/* To the first line of `on what`: 1; 2: there is no `on` in the script, and
 * all of it is meant; 0: nothing for this. */
static int find_on(const char *src, const char *what, bool loose)
{
    S.src = src;
    go_to(0);
    bool any = false;
    do {
        if (!eat("on"))
            continue;
        any = true;
        bool it = is(what);
        if (!next_line()) {
            wrong("An end is missing.", "", 0, "");
            return it;
        }
        if (it)
            return 1;
        skip();
        if (S.how)
            return 0;
    } while (next_line());
    if (any || !loose)
        return 0;
    go_to(0);
    return 2;
}

enum { X_GO, X_PUT, X_SET, X_ADD, X_SUBTRACT, X_SHOW, X_HIDE, X_MOVE, X_PLAY, X_SAY, X_TELL, X_ASK, X_CHOOSE, X_WAIT, X_IF, X_REPEAT,
       X_DO, X_EXIT, X_STOP, X_COUNT };
static const char *const word_name[X_COUNT] = { "go", "put", "set", "add", "subtract", "show", "hide", "move", "play", "say", "tell", "ask",
                                                "choose", "wait", "if", "repeat", "do", "exit", "stop" };
static int which_command(void)
{
    for (int i = 0; i < X_COUNT; i++)
        if (is(word_name[i]))
            return i;
    return -1;
}
static void unknown(void)
{
    if (is("else") || is("end"))
        wrong("This ", S.tv.s, S.tv.n, " has nothing to go with.");
    else if (peek() == '=')
        wrong("To give something a value, write: put 5 into ", S.tv.s, S.tv.n, "");
    else
        wrong("I don't know how to \"", S.tv.s, S.tv.n, "\".");
}

static int one(void)
{
    int x = which_command();
    struct sb_val v;
    struct target t;
    if (x < 0) {
        unknown();
        return DO_ON;
    }
    lex();
    switch (x) {
    case X_GO:
        do_go();
        break;
    case X_PUT: {
        v = expr();
        int how = is("after") ? 1 : is("before") ? 2 : 0;
        if (how)
            lex();
        else if (!S.how)
            want("into");
        if (S.how)
            break;
        t = target();
        if (how && !S.how) {
            struct sb_val old = target_get(&t);
            v = how == 1 ? v_join(old, "", v) : v_join(v, "", old);
        }
        target_put(&t, v);
        break;
    }
    case X_SET:
        t = target();
        if (!S.how && want("to"))
            target_put(&t, expr());
        break;
    case X_ADD:
    case X_SUBTRACT: {
        int64_t n = num(expr());
        if (S.how || !want(x == X_ADD ? "to" : "from"))
            break;
        t = target();
        int64_t old = num(target_get(&t)), sum = x == X_ADD ? old + n : old - n;
        if (sum > 900000000000000000LL || sum < -900000000000000000LL)
            wrong("That number is too big.", "", 0, "");
        target_put(&t, v_num(sum));
        break;
    }
    case X_SHOW:
    case X_HIDE: {
        int i = which();
        if (i >= 0 && S.b->thing[i].hidden != (x == X_HIDE)) {
            S.b->thing[i].hidden = x == X_HIDE;
            S.h->changed(i);
        }
        break;
    }
    case X_MOVE: {
        int i = which();
        bool by = eat("by");
        if (S.how || (!by && !want("to")))
            break;
        int dx = whole(expr());
        if (!S.how && !eat_sign(','))
            wrong("move needs two numbers, across and down: move \"Duck\" by 10, 0.", "", 0, "");
        int dy = S.how ? 0 : whole(expr());
        if (S.how)
            break;
        struct sb_thing *th = &S.b->thing[i];
        dx = SB_MIN(SB_MAX(dx, -10000), 10000);
        dy = SB_MIN(SB_MAX(dy, -10000), 10000);
        place(th, dx + (by ? th->x + th->w / 2 : 0), dy + (by ? th->y + th->h / 2 : 0));
        S.h->changed(i);
        break;
    }
    case X_PLAY:
        v = expr();
        if (!S.how && !S.h->play(cstr(v)))
            wrong("There is no sound called \"", v.s, v.n, "\".");
        break;
    case X_SAY:
        v = expr();
        if (!S.how)
            S.h->say(cstr(v));
        break;
    case X_TELL:
        v = expr();
        if (!S.how && !S.h->tell(cstr(v)))
            S.how = SB_STOPPED;
        break;
    case X_ASK: {
        v = expr();
        const char *q = cstr(v);
        char *a = room(256);
        if (S.how)
            break;
        a[0] = 0;
        if (eat("with")) {
            v = expr();
            int n = SB_MIN(v.n, 255);
            memcpy(a, v.s, (size_t)n);
            a[n] = 0;
        }
        if (S.how)
            break;
        if (S.h->ask(q, a, 256))
            var_put(v_str("answer"), v_str(a));
        else
            S.how = SB_STOPPED;
        break;
    }
    case X_CHOOSE: {
        const char *q = cstr(expr()), *of[4];
        int n = 0;
        while (!S.how && eat_sign(',')) {
            const char *s = cstr(expr());
            if (n == 4)
                wrong("choose can offer four things at most.", "", 0, "");
            else
                of[n++] = s;
        }
        if (!S.how && !n)
            wrong("choose needs things to choose from: choose \"Which way?\", \"Left\", \"Right\".", "", 0, "");
        if (S.how)
            break;
        int i = S.h->choose(q, of, n);
        if (i < 0 || i >= n)
            S.how = SB_STOPPED;
        else
            var_put(v_str("answer"), v_str(of[i]));
        break;
    }
    case X_WAIT: {
        int64_t ms = num(expr());
        if (eat("ticks") || eat("tick"))
            ms = ms / 60 * 1000 / SB_ONE;
        else {
            if (!eat("seconds"))
                eat("second");
            ms = ms / (SB_ONE / 1000);
        }
        if (!S.how && !S.h->wait((int)SB_MIN(SB_MAX(ms, 0), 3600000)))
            S.how = SB_STOPPED;
        break;
    }
    case X_IF:
        return do_if();
    case X_REPEAT:
        return do_repeat();
    case X_DO: {
        v = S.tv;
        if (S.tok != 'w' && S.tok != 's') {
            wrong("do needs a name: do jump, for the lines from \"on jump\" to \"end\".", "", 0, "");
            break;
        }
        lex();
        const char *name = cstr(v), *own = S.src;
        int at = S.b->at;
        if (S.how || call(own, S.me, S.whose_card, name, false) || S.how)
            break;
        if (own != S.b->card[at].script && (call(S.b->card[at].script, -1, at, name, false) || S.how))
            break;
        if (own != S.b->card[0].script && (call(S.b->card[0].script, -1, 0, name, false) || S.how))
            break;
        wrong("There is no \"on ", v.s, v.n, "\" here, on the card or in the box's script.");
        break;
    }
    case X_EXIT:
        eat("repeat");
        return DO_LEAVE;
    default:
        S.how = SB_STOPPED;
    }
    return DO_ON;
}

/* Lines until the `end` or `else` that closes them, which stays. */
static int block(bool loose)
{
    int mark = sb_used;
    for (;;) {
        if (is("end") || is("else"))
            return DO_ON;
        if (S.tok) {
            if (!breathe())
                return DO_ON;
            int flow = one();
            sb_used = mark;
            if (S.how || flow != DO_ON)
                return flow;
            if (S.tok) {
                wrong("I don't understand ", S.tv.s, S.tv.n, " here.");
                return DO_ON;
            }
        }
        if (!next_line()) {
            if (!loose)
                wrong("An end is missing.", "", 0, "");
            return DO_ON;
        }
    }
}

static bool sb_busy;
static void begin(struct sb_box *b, const struct sb_host *h, struct sb_run *r)
{
    static struct sb_run none;
    memset(&S, 0, sizeof S);
    S.b = b;
    S.h = h;
    S.r = r ? r : &none;
    S.src = "";
    S.me = -1;
    sb_used = 0;
}

int sb_event(struct sb_box *b, const struct sb_host *h, int thing, const char *what, const char *key, struct sb_run *r)
{
    sb_closing = !strcmp(what, "close");
    if (sb_busy)
        return SB_NONE;
    sb_busy = true;
    begin(b, h, r);
    S.key = key;
    bool did;
    if (thing >= 0 && thing < b->nthings)
        did = call(b->thing[thing].script, thing, b->thing[thing].card, what, sb_same(what, (int)strlen(what), "click", 5));
    else
        did = call(b->card[b->at].script, -1, b->at, what, sb_same(what, (int)strlen(what), "open", 4)) ||
              (!S.how && call(b->card[0].script, -1, 0, what, false));
    sb_busy = false;
    return S.how == SB_WRONG ? SB_WRONG : S.how ? SB_STOPPED : did ? SB_RAN : SB_NONE;
}

bool sb_has(const struct sb_box *b, int thing, const char *what)
{
    const char *s = thing >= 0 ? b->thing[thing].script : b->card[b->at].script;
    if (sb_busy)
        return false;
    begin((struct sb_box *)(uintptr_t)b, NULL, NULL);
    if (s && find_on(s, what, sb_same(what, (int)strlen(what), thing >= 0 ? "click" : "open", thing >= 0 ? 5 : 4)))
        return true;
    if (thing >= 0 || !b->card[0].script)
        return false;
    S.how = 0;
    return find_on(b->card[0].script, what, false) != 0;
}

bool sb_check(const char *script, struct sb_run *r)
{
    char open[64];                      /* what has begun: o, i, r */
    int n = 0;
    if (sb_busy)
        return true;
    begin(NULL, NULL, r);
    S.src = sb_str(script);
    go_to(0);
    do {
        if (!S.tok)
            continue;
        char add = 0;
        if (is("on")) {
            if (n)
                wrong("An end is missing before this line.", "", 0, "");
            lex();
            if (S.tok != 'w')
                wrong("on needs a name: on click.", "", 0, "");
            add = 'o';
        } else if (is("end")) {
            if (!n--)
                unknown();
        } else if (is("else")) {
            if (!n || open[n - 1] != 'i')
                unknown();
        } else {
            while (is("if")) {
                if (block_if()) {
                    add = 'i';
                    break;
                }
                if (!S.tok)
                    wrong("An if needs the word then.", "", 0, "");
            }
            if (!add && !S.how) {
                if (which_command() < 0)
                    unknown();
                if (is("repeat"))
                    add = 'r';
            }
        }
        while (S.tok && !S.how)
            lex();                      /* a " that isn't closed */
        if (add && n == 64)
            wrong("That is too complicated.", "", 0, "");
        else if (add && !S.how)
            open[n++] = add;
    } while (!S.how && next_line());
    if (!S.how && n)
        wrong("An end is missing.", "", 0, "");
    return !S.how;
}

/* ---- editing text ---- */
void ed_begin(struct sb_edit *e, char *buf, int cap)
{
    e->s = buf;
    e->cap = cap;
    e->n = e->at = e->from = (int)strlen(buf);
    e->goal = -1;
}
static void ed_cut(struct sb_edit *e, int a, int b)
{
    memmove(e->s + a, e->s + b, (size_t)(e->n - b + 1));
    e->n -= b - a;
    e->at = e->from = a;
    e->goal = -1;
}
bool ed_type(struct sb_edit *e, const char *s, int n)
{
    int a = SB_MIN(e->at, e->from), b = SB_MAX(e->at, e->from);
    if (n < 0 || e->n - (b - a) + n >= e->cap)
        return false;
    ed_cut(e, a, b);
    memmove(e->s + a + n, e->s + a, (size_t)(e->n - a + 1));
    for (int i = 0; i < n; i++)
        e->s[a + i] = s[i] == '\r' ? '\n' : s[i] ? s[i] : ' ';
    e->n += n;
    e->at = e->from = a + n;
    return true;
}
void ed_rub(struct sb_edit *e, bool forward)
{
    if (e->at != e->from)
        ed_cut(e, SB_MIN(e->at, e->from), SB_MAX(e->at, e->from));
    else if (forward && e->at < e->n)
        ed_cut(e, e->at, e->at + 1);
    else if (!forward && e->at)
        ed_cut(e, e->at - 1, e->at);
}
void ed_move(struct sb_edit *e, int to, bool more)
{
    e->at = SB_MIN(SB_MAX(to, 0), e->n);
    if (!more)
        e->from = e->at;
    e->goal = -1;
}
void ed_word(struct sb_edit *e, int at)
{
    int a = SB_MIN(SB_MAX(at, 0), e->n), b = a;
    while (a && (sb_letter(e->s[a - 1]) || sb_digit(e->s[a - 1])))
        a--;
    while (b < e->n && (sb_letter(e->s[b]) || sb_digit(e->s[b])))
        b++;
    e->from = a;
    e->at = b;
    e->goal = -1;
}
int ed_next(const char *s, int n, int from, int width, sb_width w, int *end)
{
    int x = 0, space = -1;
    for (int i = from; i < n; i++) {
        if (s[i] == '\n') {
            *end = i;
            return i + 1;
        }
        x += w(s + i, 1);
        if (s[i] == ' ')
            space = i + 1;              /* a space may hang over the edge */
        else if (x > width && i > from) {
            *end = space > from ? space : i;
            return *end;
        }
    }
    *end = n;
    return -1;
}
void ed_place(const struct sb_edit *e, int at, int width, sb_width w, int *line, int *x)
{
    int from = 0, end, next;
    for (*line = 0; (next = ed_next(e->s, e->n, from, width, w, &end)) >= 0 && at >= next; ++*line)
        from = next;
    *x = 0;
    for (int i = from; i < at && i < end; i++)
        *x += w(e->s + i, 1);
}
int ed_point(const struct sb_edit *e, int line, int x, int width, sb_width w)
{
    int from = 0, end, next;
    if (line < 0)
        return 0;
    while ((next = ed_next(e->s, e->n, from, width, w, &end)) >= 0 && line--)
        from = next;
    if (next < 0 && line > 0)
        return e->n;
    if (next == end)
        end--;                          /* a wrapped line: the place after it is on the next */
    int i = from;
    for (int at = 0; i < end; i++) {
        int c = w(e->s + i, 1);
        if (at + c / 2 >= x)
            break;
        at += c;
    }
    return i;
}
void ed_updown(struct sb_edit *e, int by, bool more, int width, sb_width w)
{
    int line, x;
    ed_place(e, e->at, width, w, &line, &x);
    if (e->goal < 0)
        e->goal = x;
    int goal = e->goal;
    ed_move(e, line + by < 0 ? 0 : ed_point(e, line + by, goal, width, w), more);
    e->goal = goal;
}
