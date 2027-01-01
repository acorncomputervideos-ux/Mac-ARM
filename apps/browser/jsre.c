/* Web Browser's JavaScript: regular expressions. See js.h.
 * A pattern becomes instructions; matching tries them, and keeps a list of
 * what to go back to. Lookbehind is compiled to run leftwards. */

enum { R_CHAR, R_ANY, R_SET, R_SPLIT, R_JMP, R_SAVE, R_RESET, R_LOOP1, R_LOOK, R_OK, R_REF, R_BOL, R_EOL, R_WORD, R_NWORD, R_MARK, R_MOVED, R_MATCH };
struct ri { uint8_t op, back, neg, lazy; uint32_t a, b, c; };   /* back: leftwards */
struct rset { uint32_t at, n; uint8_t neg; };   /* of ranges */
struct re {
    uint32_t n, room, nsets, sets_room, nr, r_room;
    int groups, marks;
    bool icase, multi, dot, uni, sticky, global, bad;
    const char *why;
    struct ri *p;
    struct rset *sets;
    struct { uint32_t a, b; } *r;
    jsv names;                          /* an array: number, name... ; only while compiling */
};
struct rc { js *J; struct re *e; const uint16_t *s; int n, i, depth; bool back; jsv names; int total; };

static uint32_t fold(uint32_t c)        /* capitals and small letters alike */
{
    if (c < 128)
        return c - 'A' < 26u ? c + 32 : c;
    if ((c >= 0xc0 && c <= 0xde && c != 0xd7) || (c >= 0x391 && c <= 0x3a9) || (c >= 0x410 && c <= 0x42f))
        return c + 32;
    if (c >= 0x400 && c <= 0x40f)
        return c + 80;
    if ((c >= 0x100 && c <= 0x137 && c != 0x130 && c != 0x131) || (c >= 0x14a && c <= 0x177) || (c >= 0x460 && c <= 0x481) || (c >= 0x48a && c <= 0x4bf) || (c >= 0x4d0 && c <= 0x52f) || (c >= 0x1e00 && c <= 0x1e95) || (c >= 0x1ea0 && c <= 0x1eff))
        return c | 1;
    if ((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17e))
        return c & 1 ? c + 1 : c;
    return c == 0x178 ? 0xff : c;
}
static uint32_t upper(uint32_t c)
{
    if (c < 128)
        return c - 'a' < 26u ? c - 32 : c;
    if ((c >= 0xe0 && c <= 0xfe && c != 0xf7) || (c >= 0x3b1 && c <= 0x3c9 && c != 0x3c2) || (c >= 0x430 && c <= 0x44f))
        return c - 32;
    if (c == 0xff)
        return 0x178;
    if (c >= 0x450 && c <= 0x45f)
        return c - 80;
    if (c > 0x100 && c < 0x1f00 && fold(c - 1) == c && c - 1 >= 0x100)
        return c - 1;
    return c;
}
static bool word16(uint32_t c) { return (c | 32) - 'a' < 26u || c - '0' < 10u || c == '_'; }

static void re_bad(struct rc *C, const char *why)
{
    if (!C->e->bad)
        C->e->bad = true, C->e->why = why;
    C->i = C->n;
}
static uint32_t ri(struct rc *C, int op, uint32_t a, uint32_t b)
{
    struct re *e = C->e;
    if (e->n == e->room) {
        uint32_t r = e->room ? e->room * 2 : 32;
        if (r > 65536 || !grow(C->J, &e->p, e->n * sizeof *e->p, r * sizeof *e->p)) {
            re_bad(C, "too big");
            e->n = e->n ? e->n - 1 : 0;
            if (!e->p)
                return 0;
        } else
            e->room = r;
    }
    e->p[e->n] = (struct ri){ .op = (uint8_t)op, .back = C->back, .a = a, .b = b };
    return e->n++;
}
static void range(struct rc *C, uint32_t a, uint32_t b)
{
    struct re *e = C->e;
    if (e->nr == e->r_room) {
        uint32_t r = e->r_room ? e->r_room * 2 : 32;
        if (!grow(C->J, &e->r, e->nr * sizeof *e->r, r * sizeof *e->r)) {
            re_bad(C, "too big");
            return;
        }
        e->r_room = r;
    }
    e->r[e->nr].a = a, e->r[e->nr++].b = b;
}
static uint32_t new_set(struct rc *C)
{
    struct re *e = C->e;
    if (e->nsets == e->sets_room) {
        uint32_t r = e->sets_room ? e->sets_room * 2 : 8;
        if (!grow(C->J, &e->sets, e->nsets * sizeof *e->sets, r * sizeof *e->sets)) {
            re_bad(C, "too big");
            return 0;
        }
        e->sets_room = r;
    }
    e->sets[e->nsets] = (struct rset){ .at = e->nr };
    return e->nsets++;
}
static const uint32_t cls_d[] = { '0', '9' }, cls_w[] = { '0', '9', 'A', 'Z', '_', '_', 'a', 'z' },
    cls_s[] = { 9, 13, 32, 32, 0xa0, 0xa0, 0x1680, 0x1680, 0x2000, 0x200a, 0x2028, 0x2029, 0x202f, 0x202f, 0x205f, 0x205f, 0x3000, 0x3000, 0xfeff, 0xfeff },
    /* \p{...}, near enough: letters, capitals, small ones, digits, marks, pictures */
    cls_l[] = { 'A', 'Z', 'a', 'z', 0xaa, 0xaa, 0xb5, 0xb5, 0xba, 0xba, 0xc0, 0xd6, 0xd8, 0xf6, 0xf8, 0x2c1, 0x370, 0x373, 0x376, 0x377, 0x37b, 0x37d, 0x386, 0x386, 0x388, 0x481, 0x48a, 0x556, 0x561, 0x587, 0x5d0, 0x5ea,
                0x620, 0x64a, 0x671, 0x6d3, 0x904, 0x939, 0xe01, 0xe30, 0x10a0, 0x10ff, 0x1100, 0x11ff, 0x1e00, 0x1fff, 0x2c00, 0x2dff, 0x3041, 0x3096, 0x30a1, 0x30fa, 0x3400, 0x4dbf, 0x4e00, 0x9fff, 0xac00, 0xd7a3, 0xf900, 0xfaff, 0x20000, 0x323af },
    cls_lu[] = { 'A', 'Z', 0xc0, 0xd6, 0xd8, 0xde, 0x391, 0x3a9, 0x400, 0x42f }, cls_ll[] = { 'a', 'z', 0xdf, 0xf6, 0xf8, 0xff, 0x3b1, 0x3c9, 0x430, 0x45f },
    cls_n[] = { '0', '9', 0xb2, 0xb3, 0xb9, 0xb9, 0xbc, 0xbe, 0x660, 0x669, 0x966, 0x96f, 0x2070, 0x2089, 0x2150, 0x218b, 0x2460, 0x249b },
    cls_p[] = { '!', '#', '%', '*', ',', '/', ':', ';', '?', '@', '[', ']', '_', '_', '{', '{', '}', '}', 0xa1, 0xa1, 0xa7, 0xa7, 0xab, 0xab, 0xb6, 0xb7, 0xbb, 0xbb, 0xbf, 0xbf, 0x2010, 0x2027, 0x2030, 0x205e, 0x3001, 0x3003, 0x3008, 0x3011 },
    cls_m[] = { 0x300, 0x36f, 0x483, 0x489, 0x1ab0, 0x1aff, 0x1dc0, 0x1dff, 0x20d0, 0x20ff, 0xfe00, 0xfe0f, 0xfe20, 0xfe2f }, cls_sy[] = { '$', '$', '+', '+', '<', '>', '^', '^', '`', '`', '|', '|', '~', '~', 0xa2, 0xa9, 0x20a0, 0x20bf, 0x2100, 0x23ff, 0x2500, 0x27bf },
    cls_e[] = { 0x203c, 0x203c, 0x2049, 0x2049, 0x2122, 0x2122, 0x2139, 0x2139, 0x2194, 0x21aa, 0x231a, 0x23ff, 0x25aa, 0x27bf, 0x2934, 0x2b55, 0x1f000, 0x1faff };
static void cls(struct rc *C, const uint32_t *t, int n, bool neg)       /* n: numbers, pairs in order */
{
    uint32_t from = 0;
    for (int i = 0; i < n; i += 2) {
        if (!neg)
            range(C, t[i], t[i + 1]);
        else {
            if (t[i] > from)
                range(C, from, t[i] - 1);
            from = t[i + 1] + 1;
        }
    }
    if (neg)
        range(C, from, 0x10ffff);
}
#define CLS(t, neg) cls(C, t, (int)(sizeof t / sizeof *t), neg)

static uint32_t r_hex(struct rc *C, int n, bool *ok)
{
    uint32_t v = 0;
    if (C->i + n > C->n) {
        *ok = false;
        return 0;
    }
    for (int i = 0; i < n; i++) {
        int h = C->s[C->i + i] < 128 ? hex(C->s[C->i + i]) : -1;
        if (h < 0) {
            *ok = false;
            return 0;
        }
        v = v * 16 + (uint32_t)h;
    }
    C->i += n, *ok = true;
    return v;
}
/* After a backslash: a character (its value), or -1 and its ranges added. */
static int32_t r_escape(struct rc *C)
{
    uint32_t c = C->i < C->n ? next16(C->s, C->n, &C->i) : '\\';
    bool ok;
    switch (c) {
    case 'd': CLS(cls_d, false); return -1;
    case 'D': CLS(cls_d, true); return -1;
    case 'w': CLS(cls_w, false); return -1;
    case 'W': CLS(cls_w, true); return -1;
    case 's': CLS(cls_s, false); return -1;
    case 'S': CLS(cls_s, true); return -1;
    case 'n': return 10;
    case 'r': return 13;
    case 't': return 9;
    case 'v': return 11;
    case 'f': return 12;
    case '0': return 0;
    case 'c': if (C->i < C->n && (uint32_t)((C->s[C->i] | 32) - 'a') < 26u) return C->s[C->i++] & 31; C->i--; return '\\';
    case 'x': {
        uint32_t v = r_hex(C, 2, &ok);
        return ok ? (int32_t)v : 'x';
    }
    case 'u': {
        if (C->e->uni && C->i < C->n && C->s[C->i] == '{') {
            uint32_t v = 0;
            for (C->i++; C->i < C->n && C->s[C->i] != '}'; C->i++) {
                int h = C->s[C->i] < 128 ? hex(C->s[C->i]) : -1;
                if (h < 0 || v > 0x10ffff) {
                    re_bad(C, "an escape that isn't one");
                    return 0;
                }
                v = v * 16 + (uint32_t)h;
            }
            C->i++;
            return (int32_t)v;
        }
        uint32_t v = r_hex(C, 4, &ok);
        if (!ok)
            return 'u';
        if (C->e->uni && (v & 0xfc00) == 0xd800 && C->i + 6 <= C->n && C->s[C->i] == '\\' && C->s[C->i + 1] == 'u') {
            int was = C->i;
            C->i += 2;
            uint32_t w = r_hex(C, 4, &ok);
            if (ok && (w & 0xfc00) == 0xdc00)
                return (int32_t)(0x10000 + ((v & 0x3ff) << 10 | (w & 0x3ff)));
            C->i = was;
        }
        return (int32_t)v;
    }
    case 'p': case 'P':
        if (C->e->uni && C->i < C->n && C->s[C->i] == '{') {
            char t[40];
            int n = 0;
            for (C->i++; C->i < C->n && C->s[C->i] != '}'; C->i++) {
                if (C->s[C->i] == '=')
                    n = 0;
                else if (n < 39)
                    t[n++] = (char)C->s[C->i];
            }
            C->i++, t[n] = 0;
            bool g = c == 'P';
#define IS(w) (!strcmp(t, w))
            if (IS("L") || IS("Letter") || IS("Alphabetic") || IS("ID_Start") || IS("ID_Continue"))
                CLS(cls_l, g);
            else if (IS("Lu") || IS("Uppercase_Letter") || IS("Uppercase"))
                CLS(cls_lu, g);
            else if (IS("Ll") || IS("Lowercase_Letter") || IS("Lowercase"))
                CLS(cls_ll, g);
            else if (IS("N") || IS("Number") || IS("Nd"))
                CLS(cls_n, g);
            else if (IS("P") || IS("Punctuation"))
                CLS(cls_p, g);
            else if (IS("S") || IS("Symbol") || IS("Sc") || IS("Sm") || IS("So"))
                CLS(cls_sy, g);
            else if (IS("M") || IS("Mark") || IS("Mn"))
                CLS(cls_m, g);
            else if (IS("Z") || IS("Zs") || IS("White_Space") || IS("Separator"))
                CLS(cls_s, g);
            else if (IS("Emoji") || IS("Extended_Pictographic") || IS("Emoji_Presentation"))
                CLS(cls_e, g);
            else
                CLS(cls_l, g);
#undef IS
            return -1;
        }
        return (int32_t)c;
    }
    return (int32_t)c;
}
static uint32_t r_next(struct rc *C) { return C->e->uni ? next16(C->s, C->n, &C->i) : C->s[C->i++]; }
static uint32_t r_set(struct rc *C)     /* after [ */
{
    uint32_t id = new_set(C);
    bool neg = C->i < C->n && C->s[C->i] == '^';
    C->i += neg;
    while (C->i < C->n && C->s[C->i] != ']' && !C->e->bad) {
        uint32_t c = r_next(C);
        int32_t a = (int32_t)c, b;
        if (c == '\\')
            a = C->i < C->n && C->s[C->i] == 'b' ? (C->i++, 8) : C->i < C->n && C->s[C->i] == '-' ? (C->i++, '-') : r_escape(C);
        if (C->i + 1 < C->n && C->s[C->i] == '-' && C->s[C->i + 1] != ']') {
            C->i++;
            c = r_next(C), b = (int32_t)c;
            if (c == '\\')
                b = C->i < C->n && C->s[C->i] == 'b' ? (C->i++, 8) : r_escape(C);
            if (a < 0 || b < 0) {       /* [\w-x]: all three */
                if (a >= 0)
                    range(C, (uint32_t)a, (uint32_t)a);
                if (b >= 0)
                    range(C, (uint32_t)b, (uint32_t)b);
                range(C, '-', '-');
            } else if (b < a)
                re_bad(C, "a range the wrong way round");
            else
                range(C, (uint32_t)a, (uint32_t)b);
        } else if (a >= 0)
            range(C, (uint32_t)a, (uint32_t)a);
    }
    if (C->i >= C->n)
        re_bad(C, "a [ never ends");
    C->i++;
    if (!C->e->bad)
        C->e->sets[id].n = C->e->nr - C->e->sets[id].at, C->e->sets[id].neg = neg;
    return id;
}

static void r_alt(struct rc *C);
static uint32_t r_name(struct rc *C, jsv *name)         /* <name> */
{
    int a = C->i;
    while (C->i < C->n && C->s[C->i] != '>')
        C->i++;
    if (C->i >= C->n)
        re_bad(C, "a name never ends");
    *name = atom16(C->J, C->s + a, C->i - a, NULL);
    C->i++;
    return 0;
}
static void move_code(struct rc *C, uint32_t at, uint32_t by)   /* room for `by` instructions */
{
    struct re *e = C->e;
    uint32_t n = e->n;
    for (uint32_t i = 0; i < by; i++)
        ri(C, R_JMP, 0, 0);
    if (e->bad)
        return;
    memmove(e->p + at + by, e->p + at, (n - at) * sizeof *e->p);
    for (uint32_t i = at + by; i < n + by; i++) {
        struct ri *p = &e->p[i];
        if (p->op == R_SPLIT || p->op == R_JMP || p->op == R_LOOK) {
            if (p->a >= at)
                p->a += by;
            if (p->op == R_SPLIT && p->b >= at)
                p->b += by;
        }
    }
}
static void copy_code(struct rc *C, uint32_t at, uint32_t n)    /* another of what is at `at` */
{
    uint32_t to = C->e->n;
    for (uint32_t i = 0; i < n && !C->e->bad; i++) {
        struct ri p = C->e->p[at + i];
        uint32_t k = ri(C, p.op, p.a, p.b);
        if (p.op == R_SPLIT || p.op == R_JMP || p.op == R_LOOK) {
            p.a = p.a - at + to;
            if (p.op == R_SPLIT)
                p.b = p.b - at + to;
        }
        C->e->p[k] = p;
    }
}
static void r_atom(struct rc *C)
{
    struct re *e = C->e;
    uint32_t at = e->n, c = C->s[C->i];
    int g0 = e->groups;
    bool can = true;
    if (c == '(') {
        C->i++;
        int kind = 0;                   /* 1 (?:  2 (?= 3 (?! 4 (?<= 5 (?<! */
        jsv name = JS_UNDEF;
        if (C->i < C->n && C->s[C->i] == '?') {
            uint32_t d = C->i + 1 < C->n ? C->s[C->i + 1] : 0, f = C->i + 2 < C->n ? C->s[C->i + 2] : 0;
            kind = d == ':' ? 1 : d == '=' ? 2 : d == '!' ? 3 : d == '<' && f == '=' ? 4 : d == '<' && f == '!' ? 5 : 0;
            if (kind)
                C->i += kind > 3 ? 3 : 2;
            else if (d == '<')
                C->i += 2, r_name(C, &name);
            else
                re_bad(C, "a group that isn't one");
        }
        if (++C->depth > 200)
            re_bad(C, "too deep");
        if (kind < 2) {
            int g = kind ? 0 : ++e->groups;
            if (name != JS_UNDEF)
                js_push(C->J, C->names, js_num(g)), js_push(C->J, C->names, name);
            if (g)
                ri(C, R_SAVE, (uint32_t)(g * 2 + C->back), 0);
            r_alt(C);
            if (g)
                ri(C, R_SAVE, (uint32_t)(g * 2 + !C->back), 0);
        } else {
            bool was = C->back;
            uint32_t l = ri(C, R_LOOK, 0, 0);
            C->back = kind > 3;
            r_alt(C);
            ri(C, R_OK, 0, 0);
            C->back = was;
            if (!e->bad)
                e->p[l].a = e->n, e->p[l].neg = kind == 3 || kind == 5;
            can = kind < 4;
        }
        C->depth--;
        if (C->i >= C->n || C->s[C->i] != ')')
            re_bad(C, "a ( never ends");
        C->i++;
    } else if (c == '[') {
        C->i++;
        uint32_t s = r_set(C);
        ri(C, R_SET, s, 0);
    } else if (c == '.')
        C->i++, ri(C, R_ANY, 0, 0);
    else if (c == '^' || c == '$')
        C->i++, ri(C, c == '^' ? R_BOL : R_EOL, 0, 0), can = false;
    else if (c == '*' || c == '+' || c == '?') {
        re_bad(C, "nothing to repeat");
    } else if (c == '\\') {
        uint32_t d = C->i + 1 < C->n ? C->s[C->i + 1] : 0;
        C->i++;
        if (d == 'b' || d == 'B')
            C->i++, ri(C, d == 'b' ? R_WORD : R_NWORD, 0, 0), can = false;
        else if (d >= '1' && d <= '9') {
            int v = 0, was = C->i;
            while (C->i < C->n && (uint32_t)(C->s[C->i] - '0') < 10u && v < 1000)
                v = v * 10 + C->s[C->i++] - '0';
            if (v <= C->total)
                ri(C, R_REF, (uint32_t)v, 0);
            else {                      /* an old octal escape */
                C->i = was, v = 0;
                while (C->i < C->n && (uint32_t)(C->s[C->i] - '0') < 8u && v * 8 < 256)
                    v = v * 8 + C->s[C->i++] - '0';
                if (C->i == was)
                    v = C->s[C->i++];
                ri(C, R_CHAR, (uint32_t)v, 0);
            }
        } else if (d == 'k' && C->i + 1 < C->n && C->s[C->i + 1] == '<') {
            jsv name;
            C->i += 2, r_name(C, &name);
            ri(C, R_REF, 0, 1);
            js_push(C->J, C->names, js_num(-(double)e->n)), js_push(C->J, C->names, name);      /* which, when all are known */
        } else {
            uint32_t s = new_set(C);
            int32_t v = r_escape(C);
            if (v >= 0) {
                e->nsets = s;
                ri(C, R_CHAR, e->icase ? fold((uint32_t)v) : (uint32_t)v, 0);
            } else if (!e->bad)
                e->sets[s].n = e->nr - e->sets[s].at, ri(C, R_SET, s, 0);
        }
    } else {
        c = r_next(C);
        ri(C, R_CHAR, e->icase ? fold(c) : c, 0);
    }

    /* how often */
    if (C->i >= C->n || e->bad)
        return;
    uint32_t min = 1, max = 1, q = C->s[C->i];
    if (q == '*')
        min = 0, max = UINT32_MAX, C->i++;
    else if (q == '+')
        max = UINT32_MAX, C->i++;
    else if (q == '?')
        min = 0, C->i++;
    else if (q == '{') {
        int i = C->i + 1;
        uint64_t a = 0, b;
        if (i >= C->n || (uint32_t)(C->s[i] - '0') >= 10u)
            return;
        for (; i < C->n && (uint32_t)(C->s[i] - '0') < 10u; i++)
            a = a < 1000000 ? a * 10 + C->s[i] - '0' : a;
        b = a;
        if (i < C->n && C->s[i] == ',') {
            i++, b = UINT32_MAX;
            if (i < C->n && (uint32_t)(C->s[i] - '0') < 10u)
                for (b = 0; i < C->n && (uint32_t)(C->s[i] - '0') < 10u; i++)
                    b = b < 1000000 ? b * 10 + C->s[i] - '0' : b;
        }
        if (i >= C->n || C->s[i] != '}')
            return;                     /* a { that is only a { */
        C->i = i + 1, min = (uint32_t)a, max = (uint32_t)b;
        if (max < min)
            re_bad(C, "numbers the wrong way round");
    } else
        return;
    bool lazy = C->i < C->n && C->s[C->i] == '?';
    C->i += lazy;
    if (!can) {
        re_bad(C, "nothing to repeat");
        return;
    }
    uint32_t len = e->n - at;
    if (e->bad)
        return;
    if (len == 1 && e->p[at].op <= R_SET) {             /* one character, over and over: quick */
        move_code(C, at, 1);
        if (!e->bad)
            e->p[at] = (struct ri){ .op = R_LOOP1, .back = C->back, .lazy = lazy, .a = min, .b = max };
        return;
    }
    if (!max) {
        e->n = at;
        return;
    }
    if (e->groups > g0)                 /* each time round forgets what its groups caught */
        move_code(C, at, 1), len++, e->bad ? (void)0 : (void)(e->p[at] = (struct ri){ .op = R_RESET, .back = C->back, .a = (uint32_t)g0 + 1, .b = (uint32_t)e->groups });
    if ((uint64_t)len * (min + (max == UINT32_MAX ? 1 : max - min)) > 40000) {
        re_bad(C, "too big");
        return;
    }
    /* min of them, then either a loop or max - min that may be left out */
    uint32_t one = at;
    for (uint32_t i = 1; i < min; i++)
        copy_code(C, one, len);
    if (max == min)
        return;
    uint32_t m = (uint32_t)e->marks++, body;
    if (!min) {                         /* the one already there becomes the optional part's */
        move_code(C, at, 2);
        if (e->bad)
            return;
        body = at;
        e->p[at] = (struct ri){ .op = R_SPLIT, .lazy = lazy }, e->p[at + 1] = (struct ri){ .op = R_MARK, .a = m };
        one = at + 2;
    } else {
        body = ri(C, R_SPLIT, 0, 0);
        ri(C, R_MARK, m, 0);
        if (e->bad)
            return;
        e->p[body].lazy = lazy;
        copy_code(C, one, len);
    }
    ri(C, R_MOVED, m, 0);
    if (e->bad)
        return;
    e->p[body].a = body + 1;
    if (max == UINT32_MAX) {
        ri(C, R_JMP, body, 0);
        if (!e->bad)
            e->p[body].b = e->n;
        return;
    }
    uint32_t outs = body, k = min ? max - min : max;
    e->p[body].b = 0;                   /* a chain of those that leave */
    for (uint32_t i = 1; i < k && !e->bad; i++) {
        uint32_t s = ri(C, R_SPLIT, 0, 0);
        ri(C, R_MARK, m, 0);
        if (e->bad)
            return;
        e->p[s].a = s + 1, e->p[s].b = outs + 1, e->p[s].lazy = lazy, outs = s;
        copy_code(C, one, len);
        ri(C, R_MOVED, m, 0);
    }
    for (uint32_t s = outs + 1; s && !e->bad;) {
        uint32_t nx = e->p[s - 1].b;
        e->p[s - 1].b = e->n, s = nx;
    }
}
static void r_seq(struct rc *C)
{
    struct re *e = C->e;
    uint32_t start = e->n;
    while (C->i < C->n && C->s[C->i] != '|' && C->s[C->i] != ')' && !e->bad) {
        uint32_t at = e->n;
        r_atom(C);
        if (C->back && at > start && !e->bad) {         /* leftwards: the last piece first */
            uint32_t len = e->n - at, m = at - start;
            struct ri *t = mem(C->J, len * sizeof *t, false);
            if (!t) {
                re_bad(C, "too big");
                return;
            }
            memcpy(t, e->p + at, len * sizeof *t);
            memmove(e->p + start + len, e->p + start, m * sizeof *t);
            memcpy(e->p + start, t, len * sizeof *t);
            mem_free(C->J, t);
            for (uint32_t i = start; i < e->n; i++) {
                struct ri *p = &e->p[i];
                bool mine = i < start + len;
                if (p->op == R_SPLIT || p->op == R_JMP || p->op == R_LOOK) {
                    p->a = mine ? p->a - m : p->a + len;
                    if (p->op == R_SPLIT)
                        p->b = mine ? p->b - m : p->b + len;
                }
            }
        }
    }
}
static void r_alt(struct rc *C)
{
    struct re *e = C->e;
    uint32_t at = e->n, outs = 0;
    r_seq(C);
    while (C->i < C->n && C->s[C->i] == '|' && !e->bad) {
        C->i++;
        move_code(C, at, 1);
        uint32_t j = ri(C, R_JMP, outs, 1);
        if (e->bad)
            return;
        e->p[at] = (struct ri){ .op = R_SPLIT, .back = C->back, .a = at + 1, .b = e->n };
        outs = j + 1;
        at = e->n;
        r_seq(C);
    }
    while (outs && !e->bad) {
        uint32_t nx = e->p[outs - 1].a;
        e->p[outs - 1].a = e->n, e->p[outs - 1].b = 0, outs = nx;
    }
}

static struct re *re_compile(js *J, struct str *src, struct str *flags, jsv *names)     /* NULL: thrown */
{
    struct re *e = mem(J, sizeof *e, false);
    if (!e) {
        no_room(J);
        return NULL;
    }
    struct rc C = { .J = J, .e = e, .s = src->s, .n = src->len, .names = js_array(J) };
    for (int i = 0; i < flags->len; i++)
        switch (flags->s[i]) {
        case 'i': e->icase = true; break;
        case 'm': e->multi = true; break;
        case 's': e->dot = true; break;
        case 'u': case 'v': e->uni = true; break;
        case 'y': e->sticky = true; break;
        case 'g': e->global = true; break;
        case 'd': break;
        default: re_bad(&C, "a flag that isn't one"), C.i = 0;
        }
    for (int i = 0, in = 0; i < C.n; i++) {             /* how many groups there will be */
        if (C.s[i] == '\\')
            i++;
        else if (C.s[i] == '[')
            in = 1;
        else if (C.s[i] == ']')
            in = 0;
        else if (C.s[i] == '(' && !in && (i + 1 >= C.n || C.s[i + 1] != '?' || (i + 3 < C.n && C.s[i + 2] == '<' && C.s[i + 3] != '=' && C.s[i + 3] != '!')))
            C.total++;
    }
    if (!e->bad)
        r_alt(&C);
    if (!e->bad && C.i < C.n)
        re_bad(&C, "a ) too many");
    ri(&C, R_MATCH, 0, 0);
    struct obj *l = OBJ(C.names), *out = new_array(J, 0);
    for (uint32_t i = 0; i + 1 < l->u.a.len && !e->bad; i += 2) {
        double g = NUM(l->u.a.at[i]);
        if (g > 0) {
            arr_push(J, out, l->u.a.at[i]), arr_push(J, out, l->u.a.at[i + 1]);
            continue;
        }
        bool found = false;             /* \k<name>: find the instruction (it may have been moved or copied) */
        for (uint32_t j = 0; j + 1 < l->u.a.len; j += 2)
            if (NUM(l->u.a.at[j]) > 0 && l->u.a.at[j + 1] == l->u.a.at[i + 1]) {
                found = true;
                for (uint32_t p = 0; p < e->n; p++)
                    if (e->p[p].op == R_REF && !e->p[p].a && e->p[p].b == 1) {
                        e->p[p].a = (uint32_t)NUM(l->u.a.at[j]);
                        break;
                    }
            }
        if (!found)
            re_bad(&C, "a group nobody named");
    }
    *names = OBJ_V(out);
    if (e->groups > 250)
        re_bad(&C, "too many groups");
    if (e->bad) {
        js_error(J, JS_SYNTAX, "a regular expression isn't right: %s", e->why);
        mem_free(J, e->p), mem_free(J, e->sets), mem_free(J, e->r), mem_free(J, e);
        return NULL;
    }
    return e;
}

/* ---- matching ---- */
struct rback { uint32_t pc; int32_t pos, lo; uint32_t what; };          /* what: 0 go there; 1 LOOP1, pos down (up if lazy) to lo; 2+: put a saved number back */
struct rm { js *J; struct re *e; const uint16_t *s; int n; int32_t *cap; struct rback *b; uint32_t nb, room; uint32_t steps; bool bad; };

static bool push_back(struct rm *M, uint32_t pc, int pos, int lo, uint32_t what)
{
    if (M->nb == M->room) {
        uint32_t r = M->room ? M->room * 2 : 128;
        if (r > 1u << 20 || !grow(M->J, &M->b, M->nb * sizeof *M->b, r * sizeof *M->b)) {
            M->bad = true;
            return false;
        }
        M->room = r;
    }
    M->b[M->nb++] = (struct rback){ pc, pos, lo, what };
    return true;
}
static void re_save(struct rm *M, uint32_t i, int v)
{
    if (M->cap[i] != v)
        push_back(M, 0, M->cap[i], 0, 2 + i), M->cap[i] = v;
}
static bool in_ranges(const struct re *e, const struct rset *t, uint32_t c)
{
    for (uint32_t i = t->at; i < t->at + t->n; i++)
        if (c >= e->r[i].a && c <= e->r[i].b)
            return true;
    return false;
}
static int re_one(struct rm *M, const struct ri *p, int at)     /* one character there: where after it, or -1 */
{
    const struct re *e = M->e;
    uint32_t c;
    if (p->back) {
        if (at <= 0)
            return -1;
        c = M->s[--at];
        if (e->uni && (c & 0xfc00) == 0xdc00 && at > 0 && (M->s[at - 1] & 0xfc00) == 0xd800)
            c = 0x10000 + ((M->s[--at] & 0x3ffu) << 10 | (c & 0x3ff));
    } else {
        if (at >= M->n)
            return -1;
        c = e->uni ? next16(M->s, M->n, &at) : M->s[at++];
    }
    switch (p->op) {
    case R_CHAR: return (e->icase ? fold(c) : c) == p->a ? at : -1;
    case R_ANY: return e->dot || (c != '\n' && c != '\r' && c != 0x2028 && c != 0x2029) ? at : -1;
    }
    const struct rset *t = &e->sets[p->a];
    bool in = in_ranges(e, t, c);
    if (!in && e->icase)
        in = in_ranges(e, t, fold(c)) || in_ranges(e, t, upper(c));
    return in != t->neg ? at : -1;
}
static bool re_line(uint32_t c) { return c == '\n' || c == '\r' || c == 0x2028 || c == 0x2029; }

static int re_run(struct rm *M, uint32_t pc, int at, int depth)         /* where it ends, or -1 */
{
    const struct re *e = M->e;
    uint32_t base = M->nb;
    for (;;) {
        const struct ri *p = &e->p[pc];
        bool ok = true;
        if (!(++M->steps & 0xffff) && out_of_time(M->J))
            M->bad = true;
        if (M->bad)
            return -1;
        switch (p->op) {
        case R_CHAR: case R_ANY: case R_SET: {
            int t = re_one(M, p, at);
            ok = t >= 0;
            if (ok)
                at = t, pc++;
            break;
        }
        case R_SPLIT:
            if (p->lazy)
                push_back(M, p->a, at, 0, 0), pc = p->b;
            else
                push_back(M, p->b, at, 0, 0), pc = p->a;
            break;
        case R_JMP: pc = p->a; break;
        case R_SAVE: re_save(M, p->a, at); pc++; break;
        case R_RESET:
            for (uint32_t i = p->a * 2; i < p->b * 2 + 2; i++)
                re_save(M, i, -1);
            pc++;
            break;
        case R_LOOP1: {
            const struct ri *q = p + 1;
            uint32_t n = 0;
            int t, lo;
            while (n < p->a && (t = re_one(M, q, at)) >= 0)
                at = t, n++;
            if (n < p->a) {
                ok = false;
                break;
            }
            lo = at;
            if (p->lazy) {
                if (p->b > n)
                    push_back(M, pc, at, (int)(p->b == UINT32_MAX ? INT32_MAX : p->b - n), 1);
            } else {
                while (n < p->b && (t = re_one(M, q, at)) >= 0)
                    at = t, n++;
                if (at != lo)
                    push_back(M, pc, at, lo, 1);
            }
            pc += 2;
            break;
        }
        case R_LOOK: {
            uint32_t was = M->nb;
            if (depth > 20 || deep(M->J)) {
                M->bad = true;
                return -1;
            }
            int t = re_run(M, pc + 1, at, depth + 1);
            if (M->bad)
                return -1;
            if (p->neg || t < 0) {      /* forget what it caught */
                while (M->nb > was) {
                    struct rback *b = &M->b[--M->nb];
                    if (b->what >= 2)
                        M->cap[b->what - 2] = b->pos;
                }
                ok = (t >= 0) != p->neg;
            } else {                    /* keep that, but never go back into it */
                uint32_t w = was;
                for (uint32_t i = was; i < M->nb; i++)
                    if (M->b[i].what >= 2)
                        M->b[w++] = M->b[i];
                M->nb = w;
            }
            pc = p->a;
            break;
        }
        case R_OK: case R_MATCH: return at;
        case R_REF: {
            int a = M->cap[p->a * 2], b = M->cap[p->a * 2 + 1];
            if (a >= 0 && b >= 0) {
                int len = b - a, from = p->back ? at - len : at;
                ok = from >= 0 && from + len <= M->n;
                for (int i = 0; ok && i < len; i++)
                    ok = e->icase ? fold(M->s[a + i]) == fold(M->s[from + i]) : M->s[a + i] == M->s[from + i];
                if (ok)
                    at = p->back ? from : at + len;
            }
            pc++;
            break;
        }
        case R_BOL: ok = !at || (e->multi && re_line(M->s[at - 1])); pc++; break;
        case R_EOL: ok = at == M->n || (e->multi && re_line(M->s[at])); pc++; break;
        case R_WORD: case R_NWORD:
            ok = ((at > 0 && word16(M->s[at - 1])) != (at < M->n && word16(M->s[at]))) == (p->op == R_WORD);
            pc++;
            break;
        case R_MARK: re_save(M, (uint32_t)(e->groups + 1) * 2 + p->a, at); pc++; break;
        case R_MOVED: ok = M->cap[(uint32_t)(e->groups + 1) * 2 + p->a] != at; pc++; break;
        }
        while (!ok && !M->bad) {        /* go back to the last choice */
            if (M->nb == base)
                return -1;
            struct rback *b = &M->b[--M->nb];
            if (b->what >= 2) {
                M->cap[b->what - 2] = b->pos;
                continue;
            }
            at = b->pos, pc = b->pc, ok = true;
            if (b->what == 1) {
                const struct ri *q = &e->p[pc];
                if (q->lazy) {          /* one more, if there is one */
                    int t = re_one(M, q + 1, at), left = b->lo;
                    if (t < 0) {
                        ok = false;
                        continue;
                    }
                    at = t;
                    if (left > 1)
                        push_back(M, pc, at, left == INT32_MAX ? left : left - 1, 1);
                } else {                /* one fewer */
                    int step = e->uni && q->back == 0 && at - 2 >= b->lo && (M->s[at - 1] & 0xfc00) == 0xdc00 && (M->s[at - 2] & 0xfc00) == 0xd800 ? 2 : 1;
                    at += q->back ? 1 : -step;
                    if (at != b->lo)
                        push_back(M, pc, at, b->lo, 1);
                }
                pc += 2;
            }
        }
    }
}

/* Look for it from `at`. cap: 2 for each group and the whole. 1 found, 0 not, -1 thrown. */
static int re_exec(js *J, struct re *e, struct str *s, int at, bool here, int32_t *cap)
{
    uint32_t n = (uint32_t)(e->groups + 1) * 2 + (uint32_t)e->marks;
    struct rm M = { .J = J, .e = e, .s = s->s, .n = s->len };
    int r = 0;
    if (!(M.cap = mem(J, n * 4, false))) {
        no_room(J);
        return -1;
    }
    /* a plain first letter can be looked for quickly */
    const struct ri *p = e->p;
    while (p->op == R_SAVE)
        p++;
    uint32_t first = p->op == R_CHAR && !e->icase && p->a < 0xd800 && !p->back ? p->a : UINT32_MAX;
    for (; at <= s->len && !M.bad; at++) {
        if (first != UINT32_MAX && !here) {
            while (at < s->len && s->s[at] != first)
                at++;
            if (at >= s->len)
                break;
        }
        for (uint32_t i = 0; i < n; i++)
            M.cap[i] = -1;
        M.nb = 0;
        int end = re_run(&M, 0, at, 0);
        if (end >= 0 && !M.bad) {
            M.cap[0] = at, M.cap[1] = end;
            memcpy(cap, M.cap, (size_t)(e->groups + 1) * 8);
            J->re_last = s;
            for (int i = 0; i < 20; i++)
                J->re_cap[i] = i < (e->groups + 1) * 2 ? cap[i] : -1;
            r = 1;
            break;
        }
        if (here)
            break;
    }
    mem_free(J, M.cap), mem_free(J, M.b);
    if (M.bad) {
        if (!J->halt)
            js_error(J, JS_RANGE, "a regular expression is too much work");
        return -1;
    }
    return r;
}
static void re_free(js *J, struct re *e)
{
    if (e)
        mem_free(J, e->p), mem_free(J, e->sets), mem_free(J, e->r), mem_free(J, e);
}
