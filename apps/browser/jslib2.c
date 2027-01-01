/* Navigator's JavaScript: the standard objects, second half: numbers,
 * Math, JSON, Map and Set, Promise, errors, Date, Reflect, typed arrays,
 * addresses, the console; and putting them all in place. See js.h. */

/* ---- Number, Boolean, Symbol ---- */
FN(n_make)
{
    double d = 0;
    jsv nt = J->newt;
    if (argc)
        TRYD(d, argv[0]);
    return nt == JS_UNDEF ? js_num(d) : to_obj(J, js_num(d));
}
static bool this_num(js *J, jsv self, double *d)
{
    if (IS_OBJ(self) && SUB(self) == O_NUM)
        self = OBJ(self)->u.p.v;
    if (!IS_NUM(self)) {
        js_error(J, JS_TYPE, "that isn't a number");
        return false;
    }
    *d = NUM(self);
    return true;
}
FN(n_value)
{
    double d;
    return this_num(J, self, &d) ? js_num(d) : JS_THROWN;
}
static char digit36(int k) { return (char)(k < 10 ? '0' + k : 'a' + k - 10); }
FN(n_to_string)
{
    double d, base = 10;
    if (!this_num(J, self, &d))
        return JS_THROWN;
    if (ARG(0) != JS_UNDEF)
        TRYD(base, argv[0]);
    int r = whole(base);
    if (r < 2 || r > 36)
        return js_error(J, JS_RANGE, "a number can't be written that way");
    if (r == 10 || d - d != 0)
        return num_str(J, d);
    char t[2300], *p = t + 1100, *q = p;        /* the whole part backwards, then the rest */
    double w = js_floor(__builtin_fabs(d)), f = __builtin_fabs(d) - w;
    do {
        *--p = digit36((int)js_mod(w, r));
        w = js_floor(w / r);
    } while (w > 0 && p > t + 2);
    if (d < 0)
        *--p = '-';
    if (f > 0) {
        double e = __builtin_fabs(d) * 0x1p-53;
        *q++ = '.';
        if (e < 5e-324)
            e = 5e-324;
        do {
            f *= r, e *= r;
            int k = (int)f;
            f -= k;
            if (f > 1 - e && k + 1 < r)
                k++, f = 0;
            *q++ = digit36(k);
        } while (f > e && q < t + sizeof t);
    }
    return js_str(J, p, (int)(q - p));
}
FN(n_places)                            /* data: 0 toFixed, 1 toPrecision, 2 toExponential */
{
    int how = DATA_OF(J), p, n, point;
    double d, k = 0;
    bool given = ARG(0) != JS_UNDEF;
    char t[460];
    struct build b = { .J = J };
    if (!this_num(J, self, &d))
        return JS_THROWN;
    if (given)
        TRYD(k, argv[0]);
    if (d - d != 0 || (how == 1 && !given) || (!how && __builtin_fabs(d) >= 1e21))
        return num_str(J, d);
    p = whole(k);
    if (p > 100 || p < (how == 1))
        return js_error(J, JS_RANGE, "that many places can't be had");
    if (how == 2 && !given)
        n = js_digits(__builtin_fabs(d), t, &point), p = n - 1;
    else
        n = js_round_digits(__builtin_fabs(d), how == 2 ? p + 1 : p, how != 0, t, sizeof t, &point);
    if (!d)
        point = 1;
#define DIG(i) ((i) >= 0 && (i) < n ? (uint32_t)(uint8_t)t[i] : '0')
    if (d < 0)
        b_ch(&b, '-');
    if (how == 2 || (how == 1 && (point - 1 < -6 || point - 1 >= p))) {
        int digits = how == 2 ? p + 1 : p, x = point - 1;
        b_ch(&b, DIG(0));
        if (digits > 1)
            b_ch(&b, '.');
        for (int i = 1; i < digits; i++)
            b_ch(&b, DIG(i));
        b_ch(&b, 'e'), b_ch(&b, x < 0 ? '-' : '+'), b_num(&b, x < 0 ? -x : x);
        return b_done(&b);
    }
    int places = how ? p - point : p;
    for (int i = 0; i < (point > 0 ? point : 1); i++)
        b_ch(&b, point > 0 ? DIG(i) : '0');
    if (places > 0)
        b_ch(&b, '.');
    for (int i = 0; i < places; i++)
        b_ch(&b, DIG(point + i));
    return b_done(&b);
}
FN(n_is)                                /* data: 0 isInteger, 1 isSafeInteger, 2 isFinite, 3 isNaN */
{
    int how = DATA_OF(J);
    if (!IS_NUM(ARG(0)))
        return JS_FALSE;
    double d = NUM(argv[0]);
    if (how == 3)
        return JS_BOOL(d != d);
    return JS_BOOL(d - d == 0 && (how == 2 || (js_floor(d) == d && (!how || __builtin_fabs(d) <= 9007199254740991.0))));
}
FN(g_is)                                /* the old ones: data 1 isNaN, 0 isFinite */
{
    bool nan = DATA_OF(J);
    double d;
    TRYD(d, ARG(0));
    return JS_BOOL(nan ? d != d : d - d == 0);
}
static int number_start(struct str *s, bool *neg)
{
    int a = 0;
    while (a < s->len && space16(s->s[a]))
        a++;
    *neg = a < s->len && s->s[a] == '-';
    return a + (*neg || (a < s->len && s->s[a] == '+'));
}
FN(g_parse_float)
{
    jsv sv;
    TRY(sv, to_str(J, ARG(0)));
    struct str *s = S(sv);
    char t[400];
    bool neg;
    int n = 0;
    double d = 0;
    for (int a = number_start(s, &neg); a < s->len && n < 399 && s->s[a] < 127; a++)
        t[n++] = (char)s->s[a];
    if (n >= 8 && !memcmp(t, "Infinity", 8))
        d = __builtin_inf();
    else if (js_read_num(t, n, &d) <= 0)
        return js_num(__builtin_nan(""));
    return js_num(neg ? -d : d);
}
FN(g_parse_int)
{
    jsv sv;
    double b, v = 0;
    TRY(sv, to_str(J, ARG(0)));
    TRYD(b, ARG(1));
    struct str *s = S(sv);
    bool neg;
    int a = number_start(s, &neg), base = js_int32(b), n = 0;
    char t[400];
    if ((!base || base == 16) && a + 1 < s->len && s->s[a] == '0' && (s->s[a + 1] | 32) == 'x')
        a += 2, base = 16;
    base = base ? base : 10;
    if (base < 2 || base > 36)
        return js_num(__builtin_nan(""));
    for (; a < s->len; a++, n++) {
        uint32_t c = s->s[a], q = c - '0' < 10u ? c - '0' : (c | 32) - 'a' < 26u ? (c | 32) - 'a' + 10 : 99;
        if (q >= (uint32_t)base)
            break;
        v = v * base + q;
        if (n < 399)
            t[n] = (char)c;
    }
    if (!n)
        return js_num(__builtin_nan(""));
    if (base == 10 && v > 9e15 && n < 399)
        js_read_num(t, n, &v);
    return js_num(neg ? -v : v);
}
FN(b_make)
{
    jsv v = JS_BOOL(js_to_bool(ARG(0)));
    return J->newt == JS_UNDEF ? v : to_obj(J, v);
}
FN(b_value)                             /* data: 1 as text */
{
    bool text = DATA_OF(J);
    if (IS_OBJ(self) && SUB(self) == O_BOOL)
        self = OBJ(self)->u.p.v;
    if (self != JS_TRUE && self != JS_FALSE)
        return js_error(J, JS_TYPE, "that isn't true or false");
    return text ? J->name[self == JS_TRUE ? A_true : A_false] : self;
}
FN(y_make)
{
    jsv w = ARG(0);
    if (J->newt != JS_UNDEF)
        return js_error(J, JS_TYPE, "a symbol isn't made with new");
    if (w != JS_UNDEF)
        TRY(w, to_str(J, w));
    return sym_new(J, w);
}
FN(y_about)                             /* data: 0 toString, 1 description, 2 valueOf */
{
    int how = DATA_OF(J);
    if (IS_OBJ(self) && SUB(self) == O_SYMBOL)
        self = OBJ(self)->u.p.v;
    if (!IS_SYM(self))
        return js_error(J, JS_TYPE, "that isn't a symbol");
    return how == 1 ? ((struct sym *)PTR(self))->words : how ? self : sym_text(J, self);
}

/* ---- Math ---- */
enum { M_ABS, M_CEIL, M_FLOOR, M_ROUND, M_TRUNC, M_SIGN, M_SQRT, M_CBRT, M_SIN, M_COS, M_TAN, M_ASIN, M_ACOS, M_ATAN, M_EXP, M_LOG, M_LOG2, M_LOG10, M_LOG1P, M_EXPM1, M_SINH, M_COSH, M_TANH, M_FROUND, M_CLZ32 };
static const char *const math_names[] = { "abs", "ceil", "floor", "round", "trunc", "sign", "sqrt", "cbrt", "sin", "cos", "tan", "asin", "acos", "atan", "exp", "log", "log2", "log10", "log1p", "expm1", "sinh", "cosh", "tanh", "fround", "clz32" };
FN(m_one)
{
    int w = DATA_OF(J);
    double x, r, a;
    TRYD(x, ARG(0));
    a = __builtin_fabs(x);
    bool tiny = a < 1e-5;
    switch (w) {
    case M_ABS: r = a; break;
    case M_CEIL: r = -js_floor(-x); break;
    case M_FLOOR: r = js_floor(x); break;
    case M_ROUND:
        r = js_floor(x);
        if (x - r >= 0.5)
            r += 1;
        if (!r && (x < 0 || js_num(x) >> 63))
            r = -0.0;
        break;
    case M_TRUNC: r = js_trunc(x); break;
    case M_SIGN: r = x > 0 ? 1 : x < 0 ? -1 : x; break;
    case M_SQRT: r = js_sqrt(x); break;
    case M_CBRT:
        if (!(a > 0) || a - a != 0)
            return js_num(x);
        r = js_exp(js_log(a) / 3);
        r = r - (r - a / (r * r)) / 3, r = r - (r - a / (r * r)) / 3;
        r = x < 0 ? -r : r;
        break;
    case M_SIN: r = js_sin(x); break;
    case M_COS: r = js_cos(x); break;
    case M_TAN: r = js_tan(x); break;
    case M_ASIN: r = js_asin(x); break;
    case M_ACOS: r = js_acos(x); break;
    case M_ATAN: r = js_atan(x); break;
    case M_EXP: r = js_exp(x); break;
    case M_LOG: r = js_log(x); break;
    case M_LOG2: r = js_log2(x); break;
    case M_LOG10: r = js_log10(x); break;
    case M_LOG1P: r = tiny ? x - x * x / 2 + x * x * x / 3 : 1 + x == 1.0 / 0.0 ? x : js_log(1 + x) - ((1 + x - 1) - x) / (1 + x); break;
    case M_EXPM1: r = tiny ? x + x * x / 2 + x * x * x / 6 : js_exp(x) - 1; break;
    case M_SINH: r = tiny ? x + x * x * x / 6 : (js_exp(x) - js_exp(-x)) / 2; break;
    case M_COSH: r = (js_exp(x) + js_exp(-x)) / 2; break;
    case M_TANH: r = x > 20 ? 1 : x < -20 ? -1 : tiny ? x - x * x * x / 3 : 1 - 2 / (js_exp(2 * x) + 1); break;
    case M_FROUND: r = (double)(float)x; break;
    default: {
        uint32_t u = (uint32_t)js_int32(x);
        r = u ? __builtin_clz(u) : 32;
    }
    }
    return js_num(r);
}
FN(m_two)                               /* data: 0 pow, 1 atan2, 2 imul */
{
    int w = DATA_OF(J);
    double x, y;
    TRYD(x, ARG(0));
    TRYD(y, ARG(1));
    return js_num(!w ? js_pow(x, y) : w == 1 ? js_atan2(x, y) : (double)(int32_t)((uint32_t)js_int32(x) * (uint32_t)js_int32(y)));
}
FN(m_most)                              /* data: 1 max, 0 min, 2 hypot */
{
    int w = DATA_OF(J);
    double r = w == 1 ? -__builtin_inf() : w ? 0 : __builtin_inf(), d;
    for (int i = 0; i < argc; i++) {
        TRYD(d, argv[i]);
        bool minus = js_num(d) >> 63;
        if (w == 2)
            r += d * d;
        else if (d != d || r != r)
            r = __builtin_nan("");
        else if (w ? d > r || (d == 0 && r == 0 && !minus) : d < r || (d == 0 && r == 0 && minus))
            r = d;
    }
    return js_num(w == 2 ? js_sqrt(r) : r);
}
FN(m_random)
{
    J->seed ^= J->seed << 13, J->seed ^= J->seed >> 7, J->seed ^= J->seed << 17;
    return js_num((double)(J->seed * 0x2545f4914f6cdd1dull >> 11) * 0x1p-53);
}

/* ---- JSON ---- */
struct jp { js *J; const uint16_t *s; int n, i; };
static uint32_t jp_at(struct jp *P) { return P->i < P->n ? P->s[P->i] : 0; }
static uint32_t jp_space(struct jp *P)
{
    while (P->i < P->n && (P->s[P->i] == ' ' || P->s[P->i] == '\n' || P->s[P->i] == '\r' || P->s[P->i] == '\t'))
        P->i++;
    return jp_at(P);
}
static jsv jp_bad(struct jp *P) { return js_error(P->J, JS_SYNTAX, P->i < P->n ? "JSON that isn't right, at character %d" : "JSON that ends too soon, at character %d", P->i); }
static jsv jp_str(struct jp *P, bool key)       /* after its " */
{
    int a = P->i;
    while (P->i < P->n && P->s[P->i] != '"' && P->s[P->i] != '\\' && P->s[P->i] >= 32)
        P->i++;
    if (jp_at(P) == '"') {
        int n = P->i++ - a;
        return key ? atom16(P->J, P->s + a, n, NULL) : js_str16(P->J, P->s + a, n);
    }
    struct build b = { .J = P->J };
    b_add(&b, P->s + a, P->i - a);
    while (P->i < P->n && P->s[P->i] != '"') {
        uint32_t c = P->s[P->i++];
        if (c < 32)
            goto bad;
        if (c == '\\') {
            static const char from[] = "\"\\/bfnrt", to[] = "\"\\/\b\f\n\r\t";
            int k = 0;
            c = P->i < P->n ? P->s[P->i++] : 0;
            while (from[k] && (uint8_t)from[k] != c)
                k++;
            if (c == 'u') {
                uint32_t v = 0;
                for (k = 0; k < 4; k++, P->i++) {
                    int h = jp_at(P) < 128 ? hex((int)jp_at(P)) : -1;
                    if (h < 0)
                        goto bad;
                    v = v * 16 + (uint32_t)h;
                }
                c = v;
            } else if (!c || !from[k])
                goto bad;
            else
                c = (uint8_t)to[k];
        }
        b_ch(&b, c);
    }
    if (P->i >= P->n)
        goto bad;
    P->i++;
    jsv v = b_done(&b);
    return key && IS_STR(v) ? atom_of(P->J, v) : v;
bad:
    mem_free(P->J, b.s);
    return jp_bad(P);
}
static jsv jp_value(struct jp *P)
{
    js *J = P->J;
    jsv v, k;
    uint32_t c = jp_space(P);
    if (deep(J))
        return js_error(J, JS_RANGE, "too much recursion");
    if (c == '{' || c == '[') {
        struct obj *o = c == '{' ? new_obj(J, O_PLAIN, J->proto[PR_object]) : new_array(J, 0);
        uint32_t end = c + 2;           /* } and ] */
        P->i++;
        if (jp_space(P) == end) {
            P->i++;
            return OBJ_V(o);
        }
        for (;;) {
            if (c == '{') {
                if (jp_space(P) != '"')
                    return jp_bad(P);
                P->i++;
                TRY(k, jp_str(P, true));
                if (jp_space(P) != ':')
                    return jp_bad(P);
                P->i++;
                TRY(v, jp_value(P));
                put(J, o, k, v, P_ALL);
            } else {
                TRY(v, jp_value(P));
                arr_push(J, o, v);
            }
            if (J->full)
                return no_room(J);
            uint32_t d = jp_space(P);
            if (d != ',' && d != end)
                return jp_bad(P);
            P->i++;
            if (d == end)
                return OBJ_V(o);
        }
    }
    if (c == '"') {
        P->i++;
        return jp_str(P, false);
    }
    if (c == '-' || (c >= '0' && c <= '9')) {
        char t[64];
        int n = 0, a = P->i;
        double d;
        bool neg = c == '-';
        P->i += neg;
        for (int i = P->i; i < P->n && n < 63 && ((P->s[i] >= '0' && P->s[i] <= '9') || P->s[i] == '.' || (P->s[i] | 32) == 'e' || P->s[i] == '+' || P->s[i] == '-'); i++)
            t[n++] = (char)P->s[i];
        int u = n && t[0] >= '0' && t[0] <= '9' && !(t[0] == '0' && n > 1 && t[1] >= '0' && t[1] <= '9') ? js_read_num(t, n, &d) : 0;
        if (u <= 0 || t[u - 1] == '.') {
            P->i = a;
            return jp_bad(P);
        }
        P->i += u;
        return js_num(neg ? -d : d);
    }
    static const struct { const char *w; jsv v; } words[] = { { "true", JS_TRUE }, { "false", JS_FALSE }, { "null", JS_NULL } };
    for (int i = 0; i < 3; i++) {
        int n = 0;
        while (words[i].w[n] && P->i + n < P->n && P->s[P->i + n] == (uint8_t)words[i].w[n])
            n++;
        if (!words[i].w[n]) {
            P->i += n;
            return words[i].v;
        }
    }
    return jp_bad(P);
}
static jsv revive(js *J, jsv holder, jsv key, jsv f)
{
    jsv v, l, x;
    TRY(v, get(J, holder, key));
    if (deep(J))
        return js_error(J, JS_RANGE, "too much recursion");
    if (IS_OBJ(v)) {
        TRY(l, own_keys(J, OBJ(v), 1));
        for (uint32_t i = 0; i < OBJ(l)->u.a.len; i++) {
            TRY(x, revive(J, v, OBJ(l)->u.a.at[i], f));
            if (x == JS_UNDEF)
                del(J, OBJ(v), OBJ(l)->u.a.at[i]);
            else
                define(J, OBJ(v), OBJ(l)->u.a.at[i], x, P_ALL);
        }
    }
    return js_call(J, f, holder, 2, (jsv[]){ key, v });
}
FN(j_parse)
{
    jsv s, v;
    TRY(s, to_str(J, ARG(0)));
    struct str *t = S(s);
    struct jp P = { .J = J, .s = t->s, .n = t->len };
    TRY(v, jp_value(&P));
    jp_space(&P);
    if (P.i < P.n)
        return jp_bad(&P);
    if (js_is_fn(ARG(1))) {
        jsv h = js_object(J);
        put(J, OBJ(h), J->name[A_empty], v, P_ALL);
        return revive(J, h, J->name[A_empty], argv[1]);
    }
    return v;
}
static void b_hex(struct build *b, uint32_t c, int n)
{
    for (int k = n * 4 - 4; k >= 0; k -= 4)
        b_ch(b, (uint8_t)"0123456789abcdef"[c >> k & 15]);
}
static void b_quote(struct build *b, jsv v)
{
    struct str *s = flat(b->J, PTR(v));
    b_ch(b, '"');
    for (int i = 0; i < s->len; i++) {
        uint32_t c = s->s[i];
        const char *e = c == '"' ? "\\\"" : c == '\\' ? "\\\\" : c == '\n' ? "\\n" : c == '\r' ? "\\r" : c == '\t' ? "\\t" : c == '\b' ? "\\b" : c == '\f' ? "\\f" : NULL;
        bool first = (c & 0xfc00) == 0xd800, second = (c & 0xfc00) == 0xdc00;
        if (e)
            b_ascii(b, e);
        else if (c < 32 || (first && !(i + 1 < s->len && (s->s[i + 1] & 0xfc00) == 0xdc00)) || (second && !(i && (s->s[i - 1] & 0xfc00) == 0xd800)))
            b_ascii(b, "\\u"), b_hex(b, c, 4);
        else
            b_ch(b, c);
    }
    b_ch(b, '"');
}
struct js_out { struct build b; jsv f, only, pad; struct obj *stack; };
static void jo_line(struct js_out *o, int depth)
{
    if (o->pad == JS_UNDEF)
        return;
    b_ch(&o->b, '\n');
    for (int i = 0; i < depth; i++)
        b_str(&o->b, o->pad);
}
static int jo_value(struct js_out *o, jsv holder, jsv key, jsv v, int depth)    /* 1, 0 nothing to say, -1 thrown */
{
    js *J = o->b.J;
    if (IS_OBJ(v)) {
        jsv f = get(J, v, J->name[A_toJSON]);
        if (f == JS_THROWN)
            return -1;
        if (js_is_fn(f) && (v = js_call(J, f, v, 1, &key)) == JS_THROWN)
            return -1;
    }
    if (o->f != JS_UNDEF && (v = js_call(J, o->f, holder, 2, (jsv[]){ key, v })) == JS_THROWN)
        return -1;
    if (IS_OBJ(v) && (SUB(v) == O_NUM || SUB(v) == O_STRING || SUB(v) == O_BOOL))
        v = OBJ(v)->u.p.v;
    if (v == JS_UNDEF || IS_SYM(v) || js_is_fn(v) || v == JS_HOLE)
        return 0;
    if (IS_STR(v)) {
        b_quote(&o->b, v);
        return 1;
    }
    if (!IS_OBJ(v)) {
        b_str(&o->b, IS_NUM(v) && NUM(v) - NUM(v) != 0 ? J->name[A_null] : to_str(J, v));
        return 1;
    }
    for (uint32_t i = 0; i < o->stack->u.a.len; i++)
        if (o->stack->u.a.at[i] == v) {
            js_error(J, JS_TYPE, "an object that holds itself can't be JSON");
            return -1;
        }
    if (deep(J)) {
        js_error(J, JS_RANGE, "too much recursion");
        return -1;
    }
    arr_push(J, o->stack, v);
    bool first = true, arr = is_array(v);
    jsv l = JS_UNDEF;
    double n;
    b_ch(&o->b, arr ? '[' : '{');
    if (arr) {
        if (!length_of(J, v, &n))
            return -1;
    } else {
        l = o->only != JS_UNDEF ? o->only : own_keys(J, OBJ(v), 1);
        if (l == JS_THROWN)
            return -1;
        n = OBJ(l)->u.a.len;
    }
    for (double i = 0; i < n && !o->b.bad; i++) {
        jsv k = arr ? num_str(J, i) : js_array_at(l, (int)i), x = arr ? get_i(J, v, js_num(i)) : get(J, v, k);
        uint32_t was = o->b.n;
        if (x == JS_THROWN)
            return -1;
        if (!first)
            b_ch(&o->b, ',');
        jo_line(o, depth + 1);
        if (!arr) {
            b_quote(&o->b, k), b_ch(&o->b, ':');
            if (o->pad != JS_UNDEF)
                b_ch(&o->b, ' ');
        }
        int r = jo_value(o, v, k, x, depth + 1);
        if (r < 0)
            return -1;
        if (!r && !arr) {
            o->b.n = was;
            continue;
        }
        if (!r)
            b_ascii(&o->b, "null");
        first = false;
    }
    if (!first)
        jo_line(o, depth);
    b_ch(&o->b, arr ? ']' : '}');
    o->stack->u.a.len--;
    return 1;
}
FN(j_stringify)
{
    struct js_out o = { .b = { .J = J }, .f = JS_UNDEF, .only = JS_UNDEF, .pad = JS_UNDEF, .stack = new_array(J, 0) };
    jsv sp = ARG(2);
    if (js_is_fn(ARG(1)))
        o.f = argv[1];
    else if (js_array_len(ARG(1)) >= 0) {
        o.only = js_array(J);
        for (int i = 0; i < js_array_len(argv[1]); i++) {
            jsv k;
            TRY(k, to_key(J, js_array_at(argv[1], i)));
            js_push(J, o.only, k);
        }
    }
    if (IS_NUM(sp) && NUM(sp) >= 1)
        o.pad = js_str(J, "          ", MIN2(whole(NUM(sp)), 10));
    else if (IS_STR(sp) && len_of(sp))
        o.pad = part(J, sp, 0, 10);
    jsv h = js_object(J);
    if (o.f != JS_UNDEF)
        put(J, OBJ(h), J->name[A_empty], ARG(0), P_ALL);
    int r = jo_value(&o, h, J->name[A_empty], ARG(0), 0);
    if (r == 1)
        return b_done(&o.b);
    mem_free(J, o.b.s);
    return r ? JS_THROWN : JS_UNDEF;
}

/* ---- Map, Set and the weak ones (which hold on, here) ---- */
FN(c_make)                              /* data: which */
{
    int w = DATA_OF(J), r;
    jsv it, e, k, v;
    if (J->newt == JS_UNDEF)
        return js_error(J, JS_TYPE, "that is made with new");
    struct obj *o = new_obj(J, O_MAP + w, J->proto[PR_map + w]);
    if (o->h.sub != O_MAP + w || !(o->u.m.m = mem(J, sizeof *o->u.m.m, true)))
        return no_room(J);
    o->u.m.m->h.kind = C_MAP;
    if (IS_NIL(ARG(0)))
        return OBJ_V(o);
    TRY(it, iterate(J, argv[0], false));
    while ((r = iter_next(J, OBJ(it), &e)) > 0) {
        k = v = e;
        if (!(w & 1)) {
            TRY(k, get_i(J, e, js_num(0)));
            TRY(v, get_i(J, e, js_num(1)));
        }
        if (!map_put(J, o->u.m.m, k, v))
            return no_room(J);
    }
    return r < 0 ? JS_THROWN : OBJ_V(o);
}
static struct map *this_map(js *J, jsv self)
{
    if (IS_OBJ(self) && SUB(self) >= O_MAP && SUB(self) <= O_WEAKSET && OBJ(self)->u.m.m)
        return OBJ(self)->u.m.m;
    js_error(J, JS_TYPE, "that isn't a Map or a Set");
    return NULL;
}
FN(c_do)                                /* data: 0 get, 1 set, 2 has, 3 delete, 4 clear, 5 size, 6 add, 7 forEach */
{
    int w = DATA_OF(J);
    struct map *m = this_map(J, self);
    struct entry *e;
    jsv r;
    if (!m)
        return JS_THROWN;
    switch (w) {
    case 0: return (e = map_find(J, m, ARG(0))) ? e->v : JS_UNDEF;
    case 1: case 6:
        if ((SUB(self) == O_WEAKMAP || SUB(self) == O_WEAKSET) && !IS_OBJ(ARG(0)) && !IS_SYM(ARG(0)))
            return js_error(J, JS_TYPE, "only an object can be held weakly");
        return map_put(J, m, ARG(0), w == 1 ? ARG(1) : ARG(0)) ? self : no_room(J);
    case 2: return JS_BOOL(map_find(J, m, ARG(0)));
    case 3: return JS_BOOL(map_drop(J, m, ARG(0)));
    case 4:
        m->count = m->n = 0;
        if (m->nslots)
            zero(m->slot, m->nslots * sizeof *m->slot);
        return JS_UNDEF;
    case 5: return js_num(m->count);
    }
    for (uint32_t i = 0; i < m->n; i++)
        if (m->e[i].used)
            TRY(r, js_call(J, ARG(0), ARG(1), 3, (jsv[]){ m->e[i].v, m->e[i].k, self }));
    return JS_UNDEF;
}
FN(c_iter)                              /* data: how */
{
    int how = DATA_OF(J);
    return this_map(J, self) ? new_iter(J, self, how) : JS_THROWN;
}

/* ---- Promise: the rest is in JavaScript ---- */
FN(p_make)
{
    if (J->newt == JS_UNDEF)
        return js_error(J, JS_TYPE, "a promise is made with new");
    if (!js_is_fn(ARG(0)))
        return js_error(J, JS_TYPE, "a promise needs a function");
    struct obj *p = new_promise(J);
    jsv pv = OBJ_V(p);
    jsv r = js_call(J, argv[0], JS_UNDEF, 2, (jsv[]){ native_with(J, n_settle_once, 1, pv, JS_TRUE), native_with(J, n_settle_once, 1, pv, JS_FALSE) });
    if (r == JS_THROWN) {
        if (J->halt)
            return r;
        jsv e = js_take_error(J);
        if (!p->u.q.told)
            p->u.q.told = 1, settle(J, p, false, e);
    }
    return pv;
}
FN(p_then)
{
    if (!IS_OBJ(self) || SUB(self) != O_PROMISE)
        return js_error(J, JS_TYPE, "that isn't a promise");
    struct obj *n = new_promise(J);
    n->proto = OBJ(self)->proto;
    then(J, OBJ(self), ARG(0), ARG(1), OBJ_V(n));
    return OBJ_V(n);
}
FN(p_resolve) { return OBJ_V(as_promise(J, ARG(0))); }
FN(p_reject)
{
    struct obj *p = new_promise(J);
    settle(J, p, false, ARG(0));
    return OBJ_V(p);
}
FN(g_microtask)
{
    if (!js_is_fn(ARG(0)))
        return js_error(J, JS_TYPE, "that isn't a function");
    job(J, argv[0], JS_UNDEF, JS_UNDEF, JS_TRUE);
    return JS_UNDEF;
}

/* ---- Error ---- */
FN(e_make)                              /* data: kind */
{
    int k = DATA_OF(J), many = k == 7, h;
    jsv m = ARG(many), e, es = JS_UNDEF, o = ARG(1 + many);
    if (many)
        TRY(es, a_from(J, JS_UNDEF, MIN2(argc, 1), argv));
    if (m != JS_UNDEF)
        TRY(m, to_str(J, m));
    e = make_error(J, J->proto[PR_err0 + k], k, m);
    if (!IS_OBJ(e))
        return e;
    if (many)
        put(J, OBJ(e), J->name[A_errors], es, P_WRITE | P_CONF);
    if (IS_OBJ(o) && (h = has(J, OBJ(o), J->name[A_cause]))) {
        if (h < 0)
            return JS_THROWN;
        TRY(m, get(J, o, J->name[A_cause]));
        put(J, OBJ(e), J->name[A_cause], m, P_WRITE | P_CONF);
    }
    return e;
}
FN(e_to_string)
{
    jsv n, m;
    if (!IS_OBJ(self))
        return js_error(J, JS_TYPE, "that isn't an error");
    TRY(n, get(J, self, J->name[A_name]));
    TRY(m, get(J, self, J->name[A_message]));
    TRY(n, n == JS_UNDEF ? js_str(J, "Error", -1) : to_str(J, n));
    TRY(m, m == JS_UNDEF ? J->name[A_empty] : to_str(J, m));
    if (!len_of(m) || !len_of(n))
        return len_of(m) ? m : n;
    struct build b = { .J = J };
    b_str(&b, n), b_ascii(&b, ": "), b_str(&b, m);
    return b_done(&b);
}
FN(e_nothing) { return JS_UNDEF; }

/* ---- Date: milliseconds since 1970 ---- */
static double days_from(double y, double m)             /* to the first of a month (m from 0, any number) */
{
    static const int16_t before[] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
    y += js_floor(m / 12), m = m - js_floor(m / 12) * 12;
    double l = y - (m < 2);             /* leap days so far */
    return 365 * (y - 1970) + js_floor(l / 4) - js_floor(l / 100) + js_floor(l / 400) - 477 + before[(int)m];
}
struct when { double y; int m, d, wd, h, mi, s, ms; };
static void split_date(double t, struct when *w)
{
    double day = js_floor(t / 86400000), r = t - day * 86400000, y = js_floor(day / 365.2425) + 1970;
    while (days_from(y, 0) > day)
        y--;
    while (days_from(y + 1, 0) <= day)
        y++;
    w->y = y;
    for (w->m = 0; w->m < 11 && days_from(y, w->m + 1) <= day; w->m++)
        ;
    w->d = (int)(day - days_from(y, w->m)) + 1;
    w->wd = (int)js_mod(js_mod(day + 4, 7) + 7, 7);
    int ms = (int)r;
    w->h = ms / 3600000, w->mi = ms / 60000 % 60, w->s = ms / 1000 % 60, w->ms = ms % 1000;
}
static double join_date(const double *p)        /* year, month... */
{
    for (int i = 0; i < 7; i++)
        if (p[i] - p[i] != 0 || __builtin_fabs(p[i]) > 1e15)
            return __builtin_nan("");
    return (days_from(js_trunc(p[0]), js_trunc(p[1])) + js_trunc(p[2]) - 1) * 86400000 + js_trunc(p[3]) * 3600000 + js_trunc(p[4]) * 60000 + js_trunc(p[5]) * 1000 + js_trunc(p[6]);
}
static double clip_date(double t) { return t - t != 0 || __builtin_fabs(t) > 8.64e15 ? __builtin_nan("") : js_trunc(t) + 0.0; }
#define EAST(J) ((J)->east * 60000.0)
static const char months[] = "JanFebMarAprMayJunJulAugSepOctNovDec", days[] = "SunMonTueWedThuFriSat";

struct dr { char t[80]; int n, i; };
static int dr_num(struct dr *r, int most, double *v)    /* digits read */
{
    int k = 0;
    *v = 0;
    while (r->i < r->n && r->t[r->i] >= '0' && r->t[r->i] <= '9' && k < most)
        *v = *v * 10 + r->t[r->i++] - '0', k++;
    return k;
}
static bool dr_is(struct dr *r, const char *any)
{
    if (r->i >= r->n || !strchr_(any, r->t[r->i]))
        return false;
    r->i++;
    return true;
}
static double dr_iso(js *J, struct dr *r, double y)     /* 2024-05-06T07:08:09.123Z, its year read */
{
    double p[7] = { y, 0, 1, 0, 0, 0, 0 }, v, off = 0, f = 100;
    bool date_only = true, zone = false;
    if (dr_is(r, "-")) {
        if (!dr_num(r, 2, &v))
            return __builtin_nan("");
        p[1] = v - 1;
        if (dr_is(r, "-")) {
            if (!dr_num(r, 2, &v))
                return __builtin_nan("");
            p[2] = v;
        }
    }
    if (dr_is(r, "Tt ")) {
        date_only = false;
        for (int i = 3; i < 6 && dr_num(r, 2, &v); i++) {
            p[i] = v;
            if (!dr_is(r, ":"))
                break;
        }
        if (dr_is(r, ".,")) {
            for (; dr_num(r, 1, &v); f /= 10)
                p[6] += f * v;
            p[6] = js_floor(p[6] + 1e-6);
        }
        while (dr_is(r, " "))
            ;
        if (dr_is(r, "Zz"))
            zone = true;
        else if (r->i < r->n && (r->t[r->i] == '+' || r->t[r->i] == '-')) {
            int sign = r->t[r->i++] == '-' ? -1 : 1;
            dr_num(r, 2, &v), off = v * 60;
            dr_is(r, ":");
            dr_num(r, 2, &v), off = (off + v) * sign, zone = true;
        }
    }
    if (r->i < r->n || p[1] < 0 || p[1] > 11 || p[2] < 1 || p[2] > 31 || p[3] > 24 || p[4] > 59 || p[5] > 59)
        return __builtin_nan("");
    v = join_date(p);
    return date_only ? v : zone ? v - off * 60000 : v - EAST(J);
}
static double read_date(js *J, struct str *s)
{
    struct dr r = { .n = 0 };
    double v, num[3] = { 0, 0, 0 }, p[7] = { 0, 0, 1, 0, 0, 0, 0 }, off = 0;
    while (r.n < s->len && r.n < 79)
        r.t[r.n] = s->s[r.n] < 127 ? (char)s->s[r.n] : ' ', r.n++;
    while (r.n && r.t[r.n - 1] == ' ')
        r.n--;
    int sign = 1;
    if (r.n > 7 && (r.t[0] == '+' || r.t[0] == '-'))
        sign = r.t[0] == '-' ? -1 : 1, r.i = 1;
    if (dr_num(&r, 6, &v) >= 4 && (r.i == r.n || r.t[r.i] == '-' || r.t[r.i] == 'T'))
        return dr_iso(J, &r, v * sign);
    /* anything else: words and numbers in any order */
    int nn = 0;
    bool month = false, zone = false, time = false, pm = false, am = false;
    for (r.i = 0; r.i < r.n;) {
        char c = r.t[r.i], *w = &r.t[r.i];
        if (c >= '0' && c <= '9') {
            dr_num(&r, 6, &v);
            if (!time && dr_is(&r, ":")) {
                time = true, p[3] = v;
                dr_num(&r, 2, &p[4]);
                if (dr_is(&r, ":"))
                    dr_num(&r, 2, &p[5]);
                if (dr_is(&r, "."))
                    dr_num(&r, 3, &p[6]);
            } else if (nn < 3)
                num[nn++] = v;
        } else if ((c == '+' || c == '-') && time) {
            r.i++;
            int k = dr_num(&r, 4, &v);
            off = k <= 2 ? v * 60 : js_floor(v / 100) * 60 + js_mod(v, 100);
            if (k <= 2 && dr_is(&r, ":"))
                dr_num(&r, 2, &v), off += v;
            off = c == '-' ? -off : off, zone = true;
        } else if ((c | 32) >= 'a' && (c | 32) <= 'z') {
            int n = 0;
            while (r.i < r.n && (r.t[r.i] | 32) >= 'a' && (r.t[r.i] | 32) <= 'z')
                r.i++, n++;
            for (int m = 0; n >= 3 && m < 12 && !month; m++)
                if ((months[m * 3] | 32) == (w[0] | 32) && months[m * 3 + 1] == (w[1] | 32) && months[m * 3 + 2] == (w[2] | 32))
                    month = true, p[1] = m;
            if (n == 2 && (w[1] | 32) == 'm')
                pm |= (c | 32) == 'p', am |= (c | 32) == 'a';
            if ((n == 1 && (c | 32) == 'z') || (n == 3 && (((c | 32) == 'g' && (w[1] | 32) == 'm') || ((c | 32) == 'u' && (w[1] | 32) == 't'))))
                zone = true;
        } else if (c == '(')
            break;
        else
            r.i++;
    }
    if (month && nn) {
        bool first = num[0] > 31;
        p[2] = first ? num[1] : num[0], p[0] = nn < 2 ? 2001 : first ? num[0] : num[1];
    } else if (nn == 3 && num[0] > 31)
        p[0] = num[0], p[1] = num[1] - 1, p[2] = num[2];
    else if (nn == 3)
        p[1] = num[0] - 1, p[2] = num[1], p[0] = num[2];
    else
        return __builtin_nan("");
    p[0] += p[0] < 50 ? 2000 : p[0] < 100 ? 1900 : 0;
    if (pm && p[3] < 12)
        p[3] += 12;
    if (am && p[3] == 12)
        p[3] = 0;
    if (p[1] < 0 || p[1] > 11 || p[2] < 1 || p[2] > 31)
        return __builtin_nan("");
    return join_date(p) - (zone ? off * 60000 : EAST(J));
}
double js_now_ms(js *J) { return J->date ? js_floor(J->date()) : 0; }
static void b_pad(struct build *b, int v, int n)
{
    for (int k = n == 6 ? 100000 : n == 4 ? 1000 : n == 3 ? 100 : 10; k > 1 && v < k; k /= 10)
        b_ch(b, '0');
    b_num(b, v);
}
static jsv date_text(js *J, double t, int how)          /* 0 toString, 1 toDateString, 2 toTimeString, 3 ISO, 4 UTC */
{
    struct build b = { .J = J };
    struct when w;
    if (t != t)
        return how == 3 ? js_error(J, JS_RANGE, "a date that isn't one") : js_str(J, "Invalid Date", -1);
    split_date(t + (how < 3 ? EAST(J) : 0), &w);
    int y = (int)w.y;
    if (how == 3) {
        if (y < 0 || y > 9999)
            b_ch(&b, y < 0 ? '-' : '+'), b_pad(&b, y < 0 ? -y : y, 6);
        else
            b_pad(&b, y, 4);
        b_ch(&b, '-'), b_pad(&b, w.m + 1, 2), b_ch(&b, '-'), b_pad(&b, w.d, 2), b_ch(&b, 'T');
        b_pad(&b, w.h, 2), b_ch(&b, ':'), b_pad(&b, w.mi, 2), b_ch(&b, ':'), b_pad(&b, w.s, 2), b_ch(&b, '.'), b_pad(&b, w.ms, 3), b_ch(&b, 'Z');
        return b_done(&b);
    }
    if (how != 2) {
        for (int i = 0; i < 3; i++)
            b_ch(&b, (uint8_t)days[w.wd * 3 + i]);
        b_ascii(&b, how == 4 ? ", " : " ");
        if (how == 4)
            b_pad(&b, w.d, 2), b_ch(&b, ' ');
        for (int i = 0; i < 3; i++)
            b_ch(&b, (uint8_t)months[w.m * 3 + i]);
        if (how != 4)
            b_ch(&b, ' '), b_pad(&b, w.d, 2);
        b_ch(&b, ' '), b_pad(&b, y, 4);
        if (how != 1)
            b_ch(&b, ' ');
    }
    if (how != 1) {
        b_pad(&b, w.h, 2), b_ch(&b, ':'), b_pad(&b, w.mi, 2), b_ch(&b, ':'), b_pad(&b, w.s, 2), b_ascii(&b, " GMT");
        if (how != 4) {
            int e = J->east < 0 ? -J->east : J->east;
            b_ch(&b, J->east < 0 ? '-' : '+'), b_pad(&b, e / 60, 2), b_pad(&b, e % 60, 2);
        }
    }
    return b_done(&b);
}
FN(d_make)
{
    double p[7] = { 0, 0, 1, 0, 0, 0, 0 }, t;
    if (J->newt == JS_UNDEF)
        return date_text(J, js_now_ms(J), 0);
    if (!argc)
        t = js_now_ms(J);
    else if (argc == 1) {
        jsv v = argv[0];
        if (IS_OBJ(v) && SUB(v) == O_DATE)
            t = OBJ(v)->u.p.d;
        else {
            TRY(v, to_prim(J, v, 0));
            if (IS_STR(v))
                t = read_date(J, S(v));
            else
                TRYD(t, v);
        }
    } else {
        for (int i = 0; i < argc && i < 7; i++)
            TRYD(p[i], argv[i]);
        if (p[0] >= 0 && p[0] <= 99)
            p[0] = 1900 + js_trunc(p[0]);
        t = join_date(p) - EAST(J);
    }
    struct obj *o = new_obj(J, O_DATE, J->proto[PR_date]);
    if (o->h.sub != O_DATE)
        return no_room(J);
    o->u.p.v = JS_UNDEF, o->u.p.d = clip_date(t);
    return OBJ_V(o);
}
FN(d_now) { return js_num(js_now_ms(J)); }
FN(d_utc)
{
    double p[7] = { 0, 0, 1, 0, 0, 0, 0 };
    for (int i = 0; i < argc && i < 7; i++)
        TRYD(p[i], argv[i]);
    if (p[0] >= 0 && p[0] <= 99)
        p[0] += 1900;
    return js_num(clip_date(join_date(p)));
}
FN(d_parse)
{
    jsv s;
    TRY(s, to_str(J, ARG(0)));
    return js_num(clip_date(read_date(J, S(s))));
}
#define IS_DATE(v) (IS_OBJ(v) && SUB(v) == O_DATE)
FN(d_get)                               /* data: 0 year, month, day, hours, minutes, seconds, ms, 7 weekday, 8 time, 9 offset; + 16 UTC */
{
    int w = DATA_OF(J);
    struct when q;
    if (!IS_DATE(self))
        return js_error(J, JS_TYPE, "that isn't a date");
    double t = OBJ(self)->u.p.d;
    if (t != t || w == 8)
        return js_num(t);
    if (w == 9)
        return js_num(-J->east + 0.0);
    split_date(t + (w & 16 ? 0 : EAST(J)), &q);
    double f[] = { q.y, q.m, q.d, q.h, q.mi, q.s, q.ms, q.wd };
    return js_num(f[w & 7]);
}
FN(d_set)
{
    int w = DATA_OF(J), from = w & 15;
    struct when q;
    double v;
    if (!IS_DATE(self))
        return js_error(J, JS_TYPE, "that isn't a date");
    struct obj *o = OBJ(self);
    if (from == 8) {
        TRYD(v, ARG(0));
        return js_num(o->u.p.d = clip_date(v));
    }
    double t = o->u.p.d, e = w & 16 ? 0 : EAST(J);
    if (t != t && !from)
        t = 0;
    split_date(t != t ? 0 : t + e, &q);
    double f[] = { q.y, q.m, q.d, q.h, q.mi, q.s, q.ms };
    int last = from < 3 ? 3 : 7;
    for (int i = 0; i < argc && from + i < last; i++)
        TRYD(f[from + i], argv[i]);
    if (!argc)
        f[0] = __builtin_nan("");
    return js_num(o->u.p.d = t != t ? t : clip_date(join_date(f) - e));
}
FN(d_text)
{
    int how = DATA_OF(J);
    return IS_DATE(self) ? date_text(J, OBJ(self)->u.p.d, how) : js_error(J, JS_TYPE, "that isn't a date");
}
FN(d_json)
{
    if (!IS_DATE(self))
        return js_error(J, JS_TYPE, "that isn't a date");
    double t = OBJ(self)->u.p.d;
    return t != t ? JS_NULL : date_text(J, t, 3);
}

/* ---- Reflect and Proxy ---- */
FN(x_make)
{
    if (J->newt == JS_UNDEF || !IS_OBJ(ARG(0)) || !IS_OBJ(ARG(1)))
        return js_error(J, JS_TYPE, "a proxy is made with new, from two objects");
    struct obj *o = new_obj(J, O_PROXY, OBJ(argv[0])->proto);
    if (o->h.sub != O_PROXY)
        return no_room(J);
    o->u.x.target = argv[0], o->u.x.handler = argv[1];
    return OBJ_V(o);
}
FN(x_do)                                /* data: 0 get 1 set 2 has 3 deleteProperty 4 apply 5 construct 6 ownKeys 7 defineProperty */
{
    int w = DATA_OF(J), r;
    jsv k = JS_UNDEF, l;
    if (!IS_OBJ(ARG(0)))
        return js_error(J, JS_TYPE, "that isn't an object");
    struct obj *o = OBJ(argv[0]);
    if (w < 4 || w == 7)
        TRY(k, to_key(J, ARG(1)));
    switch (w) {
    case 0: return get_from(J, o, k, argc > 2 ? argv[2] : argv[0]);
    case 1: r = set_on(J, o, k, ARG(2), argc > 3 ? argv[3] : argv[0]); break;
    case 2: r = has(J, o, k); break;
    case 3: r = del(J, o, k); break;
    case 4:
        TRY(l, spread(J, ARG(2)));
        return js_call(J, argv[0], ARG(1), (int)OBJ(l)->u.a.len, OBJ(l)->u.a.at);
    case 5:
        TRY(l, spread(J, ARG(1)));
        return construct(J, argv[0], (int)OBJ(l)->u.a.len, OBJ(l)->u.a.at, argc > 2 ? argv[2] : argv[0]);
    case 6: return own_keys(J, o, 6);
    default:
        r = def_by(J, o, k, ARG(2));
        if (!r)
            J->thrown = JS_UNDEF;
    }
    return r < 0 ? JS_THROWN : JS_BOOL(r);
}

/* ---- ArrayBuffer and the typed arrays ---- */
static struct obj *new_buffer(js *J, double n)
{
    struct obj *o = new_obj(J, O_BYTES, J->proto[PR_buffer]);
    if (o->h.sub != O_BYTES || !(n >= 0 && n < 1 << 27) || !(o->u.y.at = mem(J, (size_t)n + 1, false))) {
        no_room(J);
        return NULL;
    }
    o->u.y.len = (uint32_t)n;
    return o;
}
FN(y_buffer)
{
    double n;
    TRYD(n, ARG(0));
    struct obj *o = new_buffer(J, n > 0 ? js_floor(n) : 0);
    return o ? OBJ_V(o) : JS_THROWN;
}
static jsv new_typed(js *J, int type, struct obj *buf, uint32_t off, uint32_t len)
{
    struct obj *o = new_obj(J, O_BYTES, J->proto[PR_bytes0 + type]);
    if (o->h.sub != O_BYTES)
        return no_room(J);
    o->u.y.type = (uint8_t)type, o->u.y.buf = buf, o->u.y.off = off, o->u.y.len = len;
    return OBJ_V(o);
}
FN(y_typed)                             /* data: type */
{
    int type = DATA_OF(J), size = ty_size[type];
    jsv a = ARG(0), l = JS_UNDEF, v;
    double n = 0, off = 0, d;
    if (J->newt == JS_UNDEF)
        return js_error(J, JS_TYPE, "that is made with new");
    if (IS_OBJ(a) && SUB(a) == O_BYTES && !OBJ(a)->u.y.buf) {
        TRYD(off, ARG(1));
        off = off > 0 ? js_floor(off) : 0;
        n = js_floor((OBJ(a)->u.y.len - off) / size);
        if (ARG(2) != JS_UNDEF)
            TRYD(n, argv[2]);
        n = js_floor(n);
        if (js_mod(off, size) != 0 || !(n >= 0) || off + n * size > OBJ(a)->u.y.len)
            return js_error(J, JS_RANGE, "that isn't inside the buffer");
        return new_typed(J, type, OBJ(a), (uint32_t)off, (uint32_t)n);
    }
    if (IS_OBJ(a)) {
        TRY(l, a_from(J, JS_UNDEF, 1, &a));
        n = OBJ(l)->u.a.len;
    } else if (a != JS_UNDEF)
        TRYD(n, a);
    if (n != n)
        n = 0;
    if (n < 0)
        return js_error(J, JS_RANGE, "an array can't have that length");
    struct obj *b = new_buffer(J, js_floor(n) * size);
    if (!b)
        return JS_THROWN;
    TRY(v, new_typed(J, type, b, 0, (uint32_t)n));
    for (uint32_t i = 0; l != JS_UNDEF && i < n; i++) {
        TRYD(d, js_array_at(l, (int)i));
        ty_set(OBJ(v), i, d);
    }
    return v;
}
FN(y_about_bytes)                       /* data: 0 length 1 byteLength 2 byteOffset 3 buffer 4 subarray 5 buffer's slice 6 set 7 tag */
{
    static const char *const names[] = { "Int8Array", "Uint8Array", "Uint8ClampedArray", "Int16Array", "Uint16Array", "Int32Array", "Uint32Array", "Float32Array", "Float64Array" };
    int w = DATA_OF(J);
    if (!IS_OBJ(self) || SUB(self) != O_BYTES)
        return w == 7 ? JS_UNDEF : js_error(J, JS_TYPE, "that isn't a typed array");
    struct obj *o = OBJ(self);
    double a, b;
    jsv l;
    uint32_t size = o->u.y.buf ? ty_size[o->u.y.type] : 1;
    if (!o->u.y.buf && (w == 4 || w == 6))
        return js_error(J, JS_TYPE, "that isn't a typed array");
    switch (w) {
    case 0: return js_num(o->u.y.len);
    case 1: return js_num((double)o->u.y.len * size);
    case 2: return js_num(o->u.y.off);
    case 3: return o->u.y.buf ? OBJ_V(o->u.y.buf) : JS_UNDEF;
    case 4: case 5:
        if (!place(J, ARG(0), o->u.y.len, 0, &a) || !place(J, ARG(1), o->u.y.len, o->u.y.len, &b))
            return JS_THROWN;
        b = b > a ? b - a : 0;
        if (w == 4)
            return new_typed(J, o->u.y.type, o->u.y.buf, o->u.y.off + (uint32_t)a * size, (uint32_t)b);
        struct obj *n = o->u.y.buf ? NULL : new_buffer(J, b);
        if (!n)
            return js_error(J, JS_TYPE, "that isn't a buffer");
        memcpy(n->u.y.at, o->u.y.at + (uint32_t)a, n->u.y.len);
        return OBJ_V(n);
    case 6:
        a = 0;
        if (argc > 1)
            TRYD(a, argv[1]);
        TRY(l, a_from(J, JS_UNDEF, MIN2(argc, 1), argv));
        if (!(a >= 0) || a + OBJ(l)->u.a.len > o->u.y.len)
            return js_error(J, JS_RANGE, "that doesn't fit");
        for (uint32_t i = 0; i < OBJ(l)->u.a.len; i++) {
            TRYD(b, js_array_at(l, (int)i));
            ty_set(o, (uint32_t)a + i, b);
        }
        return JS_UNDEF;
    }
    return o->u.y.buf ? js_str(J, names[o->u.y.type], -1) : js_str(J, "ArrayBuffer", -1);
}

/* ---- addresses: encodeURIComponent and its family ---- */
static void b_pct(struct build *b, uint32_t c)
{
    b_ch(b, '%'), b_ch(b, (uint8_t)"0123456789ABCDEF"[c >> 4 & 15]), b_ch(b, (uint8_t)"0123456789ABCDEF"[c & 15]);
}
FN(g_encode)                            /* data: 1 a whole address; 2 escape() */
{
    int how = DATA_OF(J);
    jsv v;
    TRY(v, to_str(J, ARG(0)));
    struct str *s = S(v);
    struct build b = { .J = J };
    const char *ok = how == 2 ? "@*_+-./" : how ? "-_.!~*'();/?:@&=+$,#" : "-_.!~*'()";
    for (int i = 0; i < s->len;) {
        uint32_t c = s->s[i];
        if ((c | 32) - 'a' < 26u || c - '0' < 10u || (c && c < 128 && strchr_(ok, (char)c))) {
            b_ch(&b, c), i++;
            continue;
        }
        if (how == 2) {
            i++;
            if (c > 255)
                b_ascii(&b, "%u"), b_hex(&b, c, 4);
            else
                b_pct(&b, c);
            continue;
        }
        char t[4];
        c = next16(s->s, s->len, &i);
        if ((c & 0xfffff800) == 0xd800) {
            mem_free(J, b.s);
            return js_error(J, JS_URI, "half a character can't go in an address");
        }
        for (int k = 0, n = put8(t, c); k < n; k++)
            b_pct(&b, (uint8_t)t[k]);
    }
    return b_done(&b);
}
static int hex_at(const struct str *s, int i, int n)    /* n digits' value, or -1 */
{
    int v = 0;
    if (i + n > s->len)
        return -1;
    for (int k = 0; k < n; k++) {
        int h = s->s[i + k] < 128 ? hex(s->s[i + k]) : -1;
        if (h < 0)
            return -1;
        v = v * 16 + h;
    }
    return v;
}
FN(g_decode)
{
    int how = DATA_OF(J);
    jsv v;
    TRY(v, to_str(J, ARG(0)));
    struct str *s = S(v);
    struct build b = { .J = J };
    for (int i = 0; i < s->len;) {
        int c = s->s[i] == '%' ? hex_at(s, i + 1, 2) : -1;
        if (s->s[i] == '%' && how == 2 && c < 0 && i + 1 < s->len && s->s[i + 1] == 'u' && (c = hex_at(s, i + 2, 4)) >= 0) {
            b_ch(&b, (uint32_t)c), i += 6;
            continue;
        }
        if (s->s[i] != '%' || (how == 2 && c < 0)) {
            b_ch(&b, s->s[i++]);
            continue;
        }
        if (how == 2) {
            b_ch(&b, (uint32_t)c), i += 3;
            continue;
        }
        char t[4];
        int n = c < 0x80 ? 1 : c >= 0xf0 ? 4 : c >= 0xe0 ? 3 : 2, from = i, k = 0;
        uint32_t cp = 0;
        for (; k < n && i < s->len && s->s[i] == '%' && (c = hex_at(s, i + 1, 2)) >= 0; k++)
            t[k] = (char)c, i += 3;
        if (k < n || utf8_next(t, n, &cp) != n) {
            mem_free(J, b.s);
            return js_error(J, JS_URI, "an address that isn't written right");
        }
        if (how == 1 && cp && cp < 128 && strchr_(";/?:@&=+$,#", (char)cp))
            b_add(&b, s->s + from, i - from);
        else
            b_cp(&b, cp);
    }
    return b_done(&b);
}

/* ---- console: what a value looks like ---- */
static void show(struct build *b, jsv v, int depth)
{
    js *J = b->J;
    uint32_t shown = 0;
    if (!IS_OBJ(v)) {
        if (IS_STR(v) && depth)
            b_quote(b, v);
        else if (IS_SYM(v))
            b_str(b, sym_text(J, v));
        else if (v == 1ull << 63)
            b_ascii(b, "-0");
        else
            b_str(b, v == JS_HOLE ? J->name[A_empty] : to_str(J, v));
        return;
    }
    struct obj *o = OBJ(v);
    if (o->h.sub == O_ERROR || o->h.sub == O_REGEX || o->h.sub == O_DATE) {
        struct prop *p = o->h.sub == O_ERROR ? own(o, J->name[A_stack]) : NULL;
        jsv s = p && IS_STR(p->v) ? p->v : to_str(J, v);
        if (s == JS_THROWN)
            J->thrown = JS_UNDEF;
        else
            b_str(b, s);
        return;
    }
    if (js_is_fn(v)) {
        jsv n = get(J, v, J->name[A_name]);
        b_ascii(b, "function "), b_str(b, IS_STR(n) ? n : J->name[A_empty]);
        return;
    }
    if (o->h.sub >= O_BOOL && o->h.sub <= O_SYMBOL) {
        show(b, o->u.p.v, depth);
        return;
    }
    if (o->h.sub == O_HOST || o->h.sub == O_PROXY) {
        b_ascii(b, "[object]");
        return;
    }
    if (depth > 2 || deep(J)) {
        b_ascii(b, o->h.sub == O_ARRAY ? "[...]" : "{...}");
        return;
    }
    if (o->h.sub == O_MAP || o->h.sub == O_SET) {
        struct map *m = o->u.m.m;
        b_ascii(b, o->h.sub == O_MAP ? "Map {" : "Set {");
        for (uint32_t i = 0; i < m->n && shown < 50; i++) {
            if (!m->e[i].used)
                continue;
            if (shown++)
                b_ascii(b, ", ");
            show(b, m->e[i].k, depth + 1);
            if (o->h.sub == O_MAP)
                b_ascii(b, " => "), show(b, m->e[i].v, depth + 1);
        }
        b_ch(b, '}');
        return;
    }
    if (o->h.sub == O_ARRAY || IS_TY(o)) {
        uint32_t n = o->h.sub == O_ARRAY ? o->u.a.len : o->u.y.len;
        b_ch(b, '[');
        for (uint32_t i = 0; i < n && i < 100; i++) {
            if (i)
                b_ascii(b, ", ");
            show(b, o->h.sub == O_ARRAY ? o->u.a.at[i] : ty_get(o, i), depth + 1);
        }
        b_ascii(b, n > 100 ? ", ...]" : "]");
        return;
    }
    b_ch(b, '{');
    for (uint32_t i = 0; i < o->nprops && shown < 50; i++) {
        struct prop *p = &o->props[i];
        if (!IS_STR(p->key) || !(p->flags & P_ENUM))
            continue;
        if (shown++)
            b_ascii(b, ", ");
        b_str(b, p->key), b_ascii(b, ": ");
        if (p->flags & P_ACCESS)
            b_ascii(b, "[getter]");
        else
            show(b, p->v, depth + 1);
    }
    b_ch(b, '}');
}
static void say(js *J, jsv s)
{
    int cap = len_of(s) * 3 + 1;
    char *t = mem(J, (size_t)cap, false);
    if (!t)
        return;
    int n = js_text(J, s, t, cap);
    if (J->say)
        J->say(J->say_ctx, t, n);
    mem_free(J, t);
}
FN(g_log)
{
    struct build b = { .J = J };
    for (int i = 0; i < argc; i++) {
        if (i)
            b_ch(&b, ' ');
        show(&b, argv[i], 0);
    }
    jsv s = b_done(&b);
    if (IS_STR(s))
        say(J, s);
    return JS_UNDEF;
}
void js_report_error(js *J)
{
    struct build b = { .J = J };
    jsv e = js_take_error(J), s;
    J->full = false;
    b_ascii(&b, "Uncaught "), show(&b, e, 0);
    s = b_done(&b);
    if (IS_STR(s))
        say(J, s);
    J->thrown = JS_UNDEF;
}

/* ---- all of it ---- */
static void data_method(js *J, struct obj *o, const char *name, js_native f, int n, int data)
{
    jsv k = atom(J, name);
    struct obj *m = new_native(J, k, f, n);
    m->u.n.data = js_num(data);
    put(J, o, k, OBJ_V(m), P_WRITE | P_CONF);
}
FN(r_last)                              /* RegExp.$1 and friends */
{
    int i = DATA_OF(J);
    struct str *s = J->re_last;
    if (!s || J->re_cap[i * 2] < 0)
        return J->name[A_empty];
    return part(J, STR_V(s), J->re_cap[i * 2], J->re_cap[i * 2 + 1]);
}
static void data_getter(js *J, struct obj *o, const char *name, js_native f, int data)
{
    jsv k = atom(J, name);
    struct obj *m = new_native(J, k, f, 0);
    m->u.n.data = js_num(data);
    put(J, o, k, new_access(J, OBJ_V(m), JS_UNDEF), P_ACCESS | P_CONF);
}
#define DATA(o, name, f, n, d) data_method(J, o, name, f, n, d)
struct num_const { const char *n; double v; };
static void consts(js *J, struct obj *o, const struct num_const *t, int n)
{
    for (int i = 0; i < n; i++)
        put(J, o, atom(J, t[i].n), js_num(t[i].v), 0);
}
static struct obj *plain(js *J, const char *name)       /* Math, JSON... */
{
    struct obj *o = new_obj(J, O_PLAIN, J->proto[PR_object]);
    put(J, J->global, atom(J, name), OBJ_V(o), P_WRITE | P_CONF), tag(J, o, name);
    return o;
}

static void lib_objects(js *J)
{
    struct obj *g = J->global, *o, *p, *fp = J->proto[PR_function];
    jsv iter = SYM_V(J->well[S_iterator]);
    static const struct nf of[] = { { "keys", o_keys, 1 }, { "values", o_values, 1 }, { "entries", o_entries, 1 }, { "assign", o_assign, 2 }, { "create", o_create, 2 }, { "defineProperty", o_define, 3 },
        { "defineProperties", o_def_many, 2 }, { "getPrototypeOf", o_proto_of, 1 }, { "setPrototypeOf", o_set_proto, 2 }, { "getOwnPropertyDescriptor", o_desc, 2 }, { "fromEntries", o_from, 1 },
        { "is", o_is, 2 }, { "hasOwn", o_has_own, 2 } };
    o = ctor(J, "Object", o_make, 1, J->proto[PR_object]);
    METHODS(o, of);
    DATA(o, "preventExtensions", o_fix, 1, 0), DATA(o, "seal", o_fix, 1, 1), DATA(o, "freeze", o_fix, 1, 2);
    DATA(o, "isExtensible", o_fixed, 1, 0), DATA(o, "isSealed", o_fixed, 1, 1), DATA(o, "isFrozen", o_fixed, 1, 2);
    DATA(o, "getOwnPropertyNames", o_names, 1, 2), DATA(o, "getOwnPropertySymbols", o_names, 1, 4);
    static const struct nf op[] = { { "hasOwnProperty", op_has_own, 1 }, { "isPrototypeOf", op_is_proto, 1 }, { "propertyIsEnumerable", op_is_enum, 1 }, { "toString", op_to_string, 0 }, { "toLocaleString", op_locale, 0 }, { "valueOf", op_self, 0 } };
    METHODS(J->proto[PR_object], op);
    jsv pn = J->name[A___proto__], pg = OBJ_V(new_native(J, pn, op_get_proto, 0)), ps = OBJ_V(new_native(J, pn, op_set_proto, 1));
    put(J, J->proto[PR_object], pn, new_access(J, pg, ps), P_ACCESS | P_CONF);

    static const struct nf fm[] = { { "call", f_call, 1 }, { "apply", f_apply, 2 }, { "bind", f_bind, 1 }, { "toString", f_to_string, 0 } };
    ctor(J, "Function", f_make, 1, fp);
    METHODS(fp, fm);
    for (int i = 0; i < 3; i++) {
        static const char *const names[] = { "AsyncFunction", "GeneratorFunction", "AsyncGeneratorFunction" };
        p = J->proto[PR_fn1 + i];
        o = new_native(J, atom(J, names[i]), f_make, 1);
        o->h.flags |= F_CTOR, o->u.n.data = js_num(i + 1);
        put(J, o, J->name[A_prototype], OBJ_V(p), 0), put(J, p, J->name[A_constructor], OBJ_V(o), P_CONF);
        tag(J, p, names[i]);
    }
    put(J, fp, SYM_V(J->well[S_hasInstance]), OBJ_V(new_native(J, J->name[A_empty], f_has_instance, 1)), 0);

    static const struct nf as[] = { { "isArray", a_is, 1 }, { "of", a_of, 0 }, { "from", a_from, 1 } };
    static const struct nf am[] = { { "push", a_push, 1 }, { "pop", a_pop, 0 }, { "shift", a_shift, 0 }, { "unshift", a_unshift, 1 }, { "splice", a_splice, 2 }, { "slice", a_slice, 2 }, { "concat", a_concat, 1 },
        { "join", a_join, 1 }, { "toString", a_to_string, 0 }, { "reverse", a_reverse, 0 }, { "indexOf", a_index, 1 }, { "lastIndexOf", a_last, 1 }, { "includes", a_includes, 1 }, { "forEach", a_each, 1 }, { "map", a_map, 1 },
        { "filter", a_filter, 1 }, { "some", a_some, 1 }, { "every", a_every, 1 }, { "find", a_find, 1 }, { "findIndex", a_findi, 1 }, { "reduce", a_reduce, 1 }, { "reduceRight", a_reducer, 1 }, { "sort", a_sort, 1 },
        { "fill", a_fill, 1 }, { "at", a_at, 1 }, { "flat", a_flat, 0 } };
    p = J->proto[PR_array];
    o = ctor(J, "Array", a_make, 1, p);
    METHODS(o, as);
    METHODS(p, am);
    DATA(p, "keys", a_iter, 0, IT_KEYS), DATA(p, "entries", a_iter, 0, IT_BOTH), DATA(p, "values", a_iter, 0, IT_VALUES);
    put(J, p, iter, own(p, atom(J, "values"))->v, P_WRITE | P_CONF);

    put(J, J->proto[PR_iterator], iter, OBJ_V(new_native(J, J->name[A_empty], it_self, 0)), P_WRITE | P_CONF);
    js_method(J, OBJ_V(J->proto[PR_arrayiter]), "next", it_next, 0);
    tag(J, J->proto[PR_arrayiter], "Iterator");
    for (int i = 0; i < 2; i++) {
        p = J->proto[i ? PR_asyncgen : PR_generator];
        DATA(p, "next", gen_go, 1, G_NEXT), DATA(p, "throw", gen_go, 1, G_THROW), DATA(p, "return", gen_go, 1, G_RETURN);
        tag(J, p, i ? "AsyncGenerator" : "Generator");
    }
    put(J, J->proto[PR_asyncgen], SYM_V(J->well[S_asyncIterator]), OBJ_V(new_native(J, J->name[A_empty], it_self, 0)), P_WRITE | P_CONF);

    p = J->proto[PR_string];
    o = ctor(J, "String", s_make, 1, p);
    js_method(J, OBJ_V(o), "fromCharCode", s_from_code, 1), js_method(J, OBJ_V(o), "fromCodePoint", s_from_cp, 1);
    DATA(p, "charAt", s_char_at, 1, 0), DATA(p, "charCodeAt", s_char_at, 1, 1), DATA(p, "codePointAt", s_char_at, 1, 2), DATA(p, "at", s_char_at, 1, 3);
    DATA(p, "indexOf", s_find, 1, 0), DATA(p, "includes", s_find, 1, 1), DATA(p, "startsWith", s_find, 1, 2), DATA(p, "endsWith", s_find, 1, 3), DATA(p, "lastIndexOf", s_find, 1, 4);
    DATA(p, "slice", s_slice, 2, 0), DATA(p, "substring", s_slice, 2, 1), DATA(p, "substr", s_slice, 2, 2);
    DATA(p, "toUpperCase", s_case, 0, 1), DATA(p, "toLowerCase", s_case, 0, 0), DATA(p, "toLocaleUpperCase", s_case, 0, 1), DATA(p, "toLocaleLowerCase", s_case, 0, 0);
    DATA(p, "trim", s_trim, 0, 3), DATA(p, "trimStart", s_trim, 0, 1), DATA(p, "trimEnd", s_trim, 0, 2), DATA(p, "trimLeft", s_trim, 0, 1), DATA(p, "trimRight", s_trim, 0, 2);
    DATA(p, "padStart", s_pad, 2, 1), DATA(p, "padEnd", s_pad, 2, 0), DATA(p, "replace", s_replace, 2, 0), DATA(p, "replaceAll", s_replace, 2, 1);
    static const struct nf sm[] = { { "toString", s_value, 0 }, { "valueOf", s_value, 0 }, { "repeat", s_repeat, 1 }, { "concat", s_concat, 1 }, { "localeCompare", s_compare, 1 }, { "normalize", s_normal, 0 }, { "match", s_match, 1 },
        { "matchAll", s_match_all, 1 }, { "search", s_search, 1 }, { "split", s_split, 2 } };
    METHODS(p, sm);
    put(J, p, iter, OBJ_V(new_native(J, J->name[A_empty], s_iter, 0)), P_WRITE | P_CONF);

    p = J->proto[PR_regexp];
    struct obj *rc = ctor(J, "RegExp", r_make, 2, p);
    for (int i = 1; i < 10; i++) {
        char nm[3] = { '$', (char)('0' + i), 0 };
        data_getter(J, rc, nm, r_last, i);
    }
    data_getter(J, rc, "lastMatch", r_last, 0), data_getter(J, rc, "$&", r_last, 0);
    DATA(p, "exec", r_exec, 1, 0), DATA(p, "test", r_exec, 1, 1), js_method(J, OBJ_V(p), "toString", r_to_string, 0);
    static const char *const rn[] = { "source", "flags", "global", "ignoreCase", "multiline", "sticky", "unicode", "dotAll" };
    for (int i = 0; i < 8; i++)
        data_getter(J, p, rn[i], r_about, i);
    (void)g;
}
static void lib_values(js *J)
{
    struct obj *g = J->global, *o, *p;
    jsv iter = SYM_V(J->well[S_iterator]);
    double nan = __builtin_nan(""), inf = __builtin_inf();

    p = J->proto[PR_number];
    o = ctor(J, "Number", n_make, 1, p);
    DATA(o, "isInteger", n_is, 1, 0), DATA(o, "isSafeInteger", n_is, 1, 1), DATA(o, "isFinite", n_is, 1, 2), DATA(o, "isNaN", n_is, 1, 3);
    const struct num_const nc[] = { { "MAX_SAFE_INTEGER", 9007199254740991.0 }, { "MIN_SAFE_INTEGER", -9007199254740991.0 }, { "MAX_VALUE", 1.7976931348623157e308 }, { "MIN_VALUE", 5e-324 }, { "EPSILON", 0x1p-52 },
                                    { "POSITIVE_INFINITY", inf }, { "NEGATIVE_INFINITY", -inf }, { "NaN", nan } };
    consts(J, o, nc, 8);
    js_method(J, OBJ_V(p), "valueOf", n_value, 0), js_method(J, OBJ_V(p), "toString", n_to_string, 1);
    DATA(p, "toFixed", n_places, 1, 0), DATA(p, "toPrecision", n_places, 1, 1), DATA(p, "toExponential", n_places, 1, 2);
    for (int i = 0; i < 2; i++)
        js_method(J, OBJ_V(i ? g : o), "parseFloat", g_parse_float, 1), js_method(J, OBJ_V(i ? g : o), "parseInt", g_parse_int, 2);
    DATA(g, "isNaN", g_is, 1, 1), DATA(g, "isFinite", g_is, 1, 0);

    p = J->proto[PR_boolean];
    ctor(J, "Boolean", b_make, 1, p);
    DATA(p, "toString", b_value, 0, 1), DATA(p, "valueOf", b_value, 0, 0);

    p = J->proto[PR_symbol];
    o = ctor(J, "Symbol", y_make, 0, p);
    static const char *const wells[] = { "iterator", "asyncIterator", "hasInstance", "toPrimitive", "toStringTag", "species" };
    for (int i = 0; i < S_MANY; i++)
        put(J, o, atom(J, wells[i]), SYM_V(J->well[i]), 0);
    DATA(p, "toString", y_about, 0, 0), DATA(p, "valueOf", y_about, 0, 2), data_getter(J, p, "description", y_about, 1);
    tag(J, p, "Symbol");

    o = plain(J, "Math");
    for (int i = 0; i < (int)(sizeof math_names / sizeof *math_names); i++)
        DATA(o, math_names[i], m_one, 1, i);
    DATA(o, "pow", m_two, 2, 0), DATA(o, "atan2", m_two, 2, 1), DATA(o, "imul", m_two, 2, 2), DATA(o, "max", m_most, 2, 1), DATA(o, "min", m_most, 2, 0), DATA(o, "hypot", m_most, 2, 2);
    js_method(J, OBJ_V(o), "random", m_random, 0);
    static const struct num_const mc[] = { { "PI", 3.141592653589793 }, { "E", 2.718281828459045 }, { "LN2", 0.6931471805599453 }, { "LN10", 2.302585092994046 }, { "LOG2E", 1.4426950408889634 }, { "LOG10E", 0.4342944819032518 }, { "SQRT2", 1.4142135623730951 }, { "SQRT1_2", 0.7071067811865476 } };
    consts(J, o, mc, 8);

    o = plain(J, "JSON");
    js_method(J, OBJ_V(o), "parse", j_parse, 2), js_method(J, OBJ_V(o), "stringify", j_stringify, 3);

    static const char *const cn[] = { "Map", "Set", "WeakMap", "WeakSet" };
    for (int i = 0; i < 4; i++) {
        p = J->proto[PR_map + i];
        o = ctor(J, cn[i], c_make, 0, p);
        o->u.n.data = js_num(i);
        DATA(p, "has", c_do, 1, 2), DATA(p, "delete", c_do, 1, 3), tag(J, p, cn[i]);
        if (i & 1)
            DATA(p, "add", c_do, 1, 6);
        else
            DATA(p, "get", c_do, 1, 0), DATA(p, "set", c_do, 2, 1);
        if (i > 1)
            continue;
        DATA(p, "clear", c_do, 0, 4), DATA(p, "forEach", c_do, 1, 7), data_getter(J, p, "size", c_do, 5);
        DATA(p, "keys", c_iter, 0, IT_MAPK), DATA(p, "values", c_iter, 0, IT_MAP), DATA(p, "entries", c_iter, 0, IT_MAPB);
        put(J, p, iter, own(p, atom(J, i ? "values" : "entries"))->v, P_WRITE | P_CONF);
    }

    p = J->proto[PR_promise];
    o = ctor(J, "Promise", p_make, 1, p);
    js_method(J, OBJ_V(o), "resolve", p_resolve, 1), js_method(J, OBJ_V(o), "reject", p_reject, 1);
    js_method(J, OBJ_V(p), "then", p_then, 2), tag(J, p, "Promise");
    js_method(J, OBJ_V(g), "queueMicrotask", g_microtask, 1);

    for (int i = 0; i < 8; i++) {
        p = J->proto[PR_err0 + i];
        o = ctor(J, err_names[i], e_make, 1, p);
        o->u.n.data = js_num(i);
        put(J, p, J->name[A_name], atom(J, err_names[i]), P_WRITE | P_CONF), put(J, p, J->name[A_message], J->name[A_empty], P_WRITE | P_CONF);
        if (!i)
            js_method(J, OBJ_V(p), "toString", e_to_string, 0), js_method(J, OBJ_V(o), "captureStackTrace", e_nothing, 1);
    }

    p = J->proto[PR_date];
    o = ctor(J, "Date", d_make, 7, p);
    js_method(J, OBJ_V(o), "now", d_now, 0), js_method(J, OBJ_V(o), "UTC", d_utc, 7), js_method(J, OBJ_V(o), "parse", d_parse, 1);
    static const char *const dn[] = { "FullYear", "Month", "Date", "Hours", "Minutes", "Seconds", "Milliseconds", "Day" };
    for (int i = 0; i < 32; i++) {
        char t[24] = "get";
        int n = 3;
        if (i & 8)
            t[0] = 's';
        if (i & 16)
            t[n++] = 'U', t[n++] = 'T', t[n++] = 'C';
        if ((i & 15) == 15)
            continue;
        for (const char *a = dn[i & 7]; *a; a++)
            t[n++] = *a;
        t[n] = 0;
        DATA(p, t, i & 8 ? d_set : d_get, i & 8 ? 1 : 0, (i & 7) | (i & 16));
    }
    DATA(p, "getTime", d_get, 0, 8), DATA(p, "valueOf", d_get, 0, 8), DATA(p, "getTimezoneOffset", d_get, 0, 9), DATA(p, "setTime", d_set, 1, 8);
    DATA(p, "toString", d_text, 0, 0), DATA(p, "toDateString", d_text, 0, 1), DATA(p, "toTimeString", d_text, 0, 2), DATA(p, "toISOString", d_text, 0, 3), DATA(p, "toUTCString", d_text, 0, 4), DATA(p, "toGMTString", d_text, 0, 4);
    js_method(J, OBJ_V(p), "toJSON", d_json, 1);

    ctor(J, "Proxy", x_make, 2, NULL);
    o = plain(J, "Reflect");
    static const char *const xn[] = { "get", "set", "has", "deleteProperty", "apply", "construct", "ownKeys", "defineProperty" };
    for (int i = 0; i < 8; i++)
        DATA(o, xn[i], x_do, 2, i);
    js_method(J, OBJ_V(o), "getPrototypeOf", o_proto_of, 1), js_method(J, OBJ_V(o), "setPrototypeOf", o_set_proto, 2), js_method(J, OBJ_V(o), "getOwnPropertyDescriptor", o_desc, 2);

    p = J->proto[PR_buffer];
    ctor(J, "ArrayBuffer", y_buffer, 1, p);
    data_getter(J, p, "byteLength", y_about_bytes, 1), DATA(p, "slice", y_about_bytes, 2, 5), tag(J, p, "ArrayBuffer");
    p = J->proto[PR_typed];
    data_getter(J, p, "length", y_about_bytes, 0), data_getter(J, p, "byteLength", y_about_bytes, 1), data_getter(J, p, "byteOffset", y_about_bytes, 2), data_getter(J, p, "buffer", y_about_bytes, 3);
    DATA(p, "subarray", y_about_bytes, 2, 4), DATA(p, "set", y_about_bytes, 1, 6);
    static const char *const same_as[] = { "join", "indexOf", "lastIndexOf", "includes", "forEach", "some", "every", "find", "findIndex", "reduce", "reduceRight", "fill", "at", "reverse", "keys", "values", "entries" };
    for (int i = 0; i < (int)(sizeof same_as / sizeof *same_as); i++)
        put(J, p, atom(J, same_as[i]), own(J->proto[PR_array], atom(J, same_as[i]))->v, P_WRITE | P_CONF);
    put(J, p, iter, own(p, atom(J, "values"))->v, P_WRITE | P_CONF);
    struct obj *m = new_native(J, J->name[A_empty], y_about_bytes, 0);
    m->u.n.data = js_num(7);
    put(J, p, SYM_V(J->well[S_toStringTag]), new_access(J, OBJ_V(m), JS_UNDEF), P_ACCESS | P_CONF);
    static const char *const tn[] = { "Int8Array", "Uint8Array", "Uint8ClampedArray", "Int16Array", "Uint16Array", "Int32Array", "Uint32Array", "Float32Array", "Float64Array" };
    for (int i = 0; i < 9; i++) {
        p = J->proto[PR_bytes0 + i];
        o = ctor(J, tn[i], y_typed, 3, p);
        o->u.n.data = js_num(i);
        const struct num_const bc = { "BYTES_PER_ELEMENT", ty_size[i] };
        consts(J, o, &bc, 1), consts(J, p, &bc, 1);
    }

    put(J, g, J->name[A_undefined], JS_UNDEF, 0), put(J, g, atom(J, "NaN"), js_num(nan), 0), put(J, g, atom(J, "Infinity"), js_num(inf), 0);
    put(J, g, atom(J, "globalThis"), OBJ_V(g), P_WRITE | P_CONF);
    js_method(J, OBJ_V(g), "eval", g_eval, 1);
    DATA(g, "encodeURIComponent", g_encode, 1, 0), DATA(g, "encodeURI", g_encode, 1, 1), DATA(g, "escape", g_encode, 1, 2);
    DATA(g, "decodeURIComponent", g_decode, 1, 0), DATA(g, "decodeURI", g_decode, 1, 1), DATA(g, "unescape", g_decode, 1, 2);
    o = plain(J, "console");
    static const char *const ln[] = { "log", "info", "warn", "error", "debug", "trace", "dir" };
    for (int i = 0; i < 7; i++)
        js_method(J, OBJ_V(o), ln[i], g_log, 0);
}
static int proto_up(int i)              /* whose prototype each prototype has */
{
    if (i >= PR_fn1 && i <= PR_fnlast)
        return PR_function;
    return i == PR_arrayiter || i == PR_generator ? PR_iterator : i > PR_err0 && i <= PR_errlast ? PR_err0 : i >= PR_bytes0 && i <= PR_byteslast ? PR_typed : PR_object;
}
static void library(js *J)
{
    J->proto[PR_object] = new_obj(J, O_PLAIN, NULL);
    J->global = new_obj(J, O_PLAIN, J->proto[PR_object]);
    struct obj *fp = J->proto[PR_function] = new_obj(J, O_NATIVE, J->proto[PR_object]);
    fp->u.n.f = e_nothing, fp->u.n.data = fp->u.n.data2 = JS_UNDEF;
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < PR_MANY; i++)
            if (!J->proto[i] && (pass || proto_up(i) == PR_object))
                J->proto[i] = new_obj(J, i == PR_array ? O_ARRAY : i == PR_string ? O_STRING : O_PLAIN, J->proto[proto_up(i)]);
    J->proto[PR_string]->u.p.v = J->name[A_empty];
    for (int i = 0; i < S_MANY; i++) {
        static const char *const words[] = { "Symbol.iterator", "Symbol.asyncIterator", "Symbol.hasInstance", "Symbol.toPrimitive", "Symbol.toStringTag", "Symbol.species" };
        J->well[i] = PTR(sym_new(J, js_str(J, words[i], -1)));
    }
    lib_objects(J);
    lib_values(J);
}
