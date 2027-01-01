/* Navigator's JavaScript: the standard objects, first half: Object,
 * Function, Array, generators, String, RegExp. See js.h. What is called often
 * is in C; the rest is in JavaScript itself (jslib.js, made into jsprelude.h
 * by tools/jsprelude.py). */

#define FN(n) static jsv n(js *J, jsv self, int argc, jsv *argv)
#define ARG(i) (argc > (i) ? argv[i] : JS_UNDEF)
#define TRY(v, e) do { if (((v) = (e)) == JS_THROWN) return JS_THROWN; } while (0)
#define TRYD(d, e) do { if (!to_d(J, e, &(d))) return JS_THROWN; } while (0)
#define DATA_OF(J) whole(NUM((J)->callee->u.n.data))    /* a native that is several: which */
struct nf { const char *name; js_native f; int n; };

static void methods(js *J, struct obj *o, const struct nf *t, int n)
{
    for (int i = 0; i < n; i++)
        js_method(J, OBJ_V(o), t[i].name, t[i].f, t[i].n);
}
#define METHODS(o, t) methods(J, o, t, (int)(sizeof t / sizeof *t))
static struct obj *ctor(js *J, const char *name, js_native f, int n, struct obj *proto)
{
    struct obj *o = new_native(J, atom(J, name), f, n);
    o->h.flags |= F_CTOR;
    if (proto) {
        put(J, o, J->name[A_prototype], OBJ_V(proto), 0);
        put(J, proto, J->name[A_constructor], OBJ_V(o), P_WRITE | P_CONF);
    }
    put(J, J->global, atom(J, name), OBJ_V(o), P_WRITE | P_CONF);
    return o;
}
static void tag(js *J, struct obj *o, const char *name) { put(J, o, SYM_V(J->well[S_toStringTag]), atom(J, name), P_CONF); }
static jsv sym_new(js *J, jsv words)
{
    struct sym *s = mem(J, sizeof *s, true);
    if (!s)
        return no_room(J);
    s->h.kind = C_SYM, s->id = ++J->nsyms, s->words = words;
    return SYM_V(s);
}
/* A place in something n long: counted from its end if below 0. */
static bool place(js *J, jsv v, double n, double dflt, double *at)
{
    double d = dflt;
    if (v != JS_UNDEF) {
        if (!to_d(J, v, &d))
            return false;
        d = d != d ? 0 : js_trunc(d);
        if (d < 0)
            d = d + n < 0 ? 0 : d + n;
    }
    *at = d > n ? n : d;
    return true;
}

/* ---- Object ---- */
static jsv desc_of(js *J, struct obj *o, jsv key)
{
    jsv v;
    int fl, r = own_get(J, o, key, &v, &fl);
    if (r <= 0)
        return r ? JS_THROWN : JS_UNDEF;
    struct obj *d = new_obj(J, O_PLAIN, J->proto[PR_object]);
    if (r == 2) {
        struct access *a = PTR(v);
        add(J, d, J->name[A_get], a ? a->get : JS_UNDEF, P_ALL), add(J, d, J->name[A_set], a ? a->set : JS_UNDEF, P_ALL);
    } else
        add(J, d, J->name[A_value], v, P_ALL), add(J, d, J->name[A_writable], JS_BOOL(fl & P_WRITE), P_ALL);
    add(J, d, J->name[A_enumerable], JS_BOOL(fl & P_ENUM), P_ALL), add(J, d, J->name[A_configurable], JS_BOOL(fl & P_CONF), P_ALL);
    return OBJ_V(d);
}
static int desc_bit(js *J, jsv d, int name, int bit, int was)   /* -1 thrown */
{
    int h = has(J, OBJ(d), J->name[name]);
    if (h <= 0)
        return h < 0 ? -1 : was & bit;
    jsv v = get(J, d, J->name[name]);
    return v == JS_THROWN ? -1 : js_to_bool(v) ? bit : 0;
}
static bool def_by(js *J, struct obj *o, jsv key, jsv d)
{
    jsv was = JS_UNDEF, g, s, v;
    int fl = 0, r, a, b, c;
    if (!IS_OBJ(d)) {
        js_error(J, JS_TYPE, "a property's description isn't an object");
        return false;
    }
    if ((r = own_get(J, o, key, &was, &fl)) < 0)
        return false;
    if (!r)
        fl = 0, was = JS_UNDEF;
    if (!r && o->h.flags & F_FIXED) {
        js_error(J, JS_TYPE, "'%v' can't be added", key);
        return false;
    }
    if ((a = desc_bit(J, d, A_enumerable, P_ENUM, fl)) < 0 || (b = desc_bit(J, d, A_configurable, P_CONF, fl)) < 0 || (c = desc_bit(J, d, A_writable, P_WRITE, fl)) < 0)
        return false;
    int hg = has(J, OBJ(d), J->name[A_get]), hs = has(J, OBJ(d), J->name[A_set]), hv = has(J, OBJ(d), J->name[A_value]);
    if (hg < 0 || hs < 0 || hv < 0)
        return false;
    if (r && !(fl & P_CONF) && (b || hg || hs || !(fl & P_WRITE))) {
        if (!hg && !hs && !b && hv && same(J, get(J, d, J->name[A_value]), was))
            return true;
        js_error(J, JS_TYPE, "'%v' can't be defined again", key);
        return false;
    }
    if (hg || hs) {
        struct access *old = r == 2 ? PTR(was) : NULL;
        g = hg ? get(J, d, J->name[A_get]) : old ? old->get : JS_UNDEF;
        s = hs ? get(J, d, J->name[A_set]) : old ? old->set : JS_UNDEF;
        if (g == JS_THROWN || s == JS_THROWN)
            return false;
        return define(J, o, key, new_access(J, g, s), P_ACCESS | a | b);
    }
    v = r == 1 ? was : JS_UNDEF;
    if (hv && (v = get(J, d, J->name[A_value])) == JS_THROWN)
        return false;
    if (r == 2 && !hv && has(J, OBJ(d), J->name[A_writable]) <= 0)
        return define(J, o, key, was, P_ACCESS | a | b);
    if (key == J->name[A_length] && o->h.sub == O_ARRAY)
        return set_on(J, o, key, v, OBJ_V(o)) >= 0;
    return define(J, o, key, v, a | b | c);
}
FN(o_make)
{
    return argc && !IS_NIL(argv[0]) ? to_obj(J, argv[0]) : js_object(J);
}
static jsv listed(js *J, jsv v, int how)                /* 0 names, 1 values, 2 both */
{
    jsv o, l, x;
    TRY(o, to_obj(J, v));
    TRY(l, own_keys(J, OBJ(o), 1));
    if (!how)
        return l;
    struct obj *r = new_array(J, OBJ(l)->u.a.len);
    for (uint32_t i = 0; i < OBJ(l)->u.a.len; i++) {
        jsv k = OBJ(l)->u.a.at[i];
        TRY(x, get(J, o, k));
        arr_push(J, r, how == 2 ? pair(J, k, x) : x);
    }
    return OBJ_V(r);
}
FN(o_keys) { return listed(J, ARG(0), 0); }
FN(o_values) { return listed(J, ARG(0), 1); }
FN(o_entries) { return listed(J, ARG(0), 2); }
FN(o_assign)
{
    jsv o;
    TRY(o, to_obj(J, ARG(0)));
    for (int i = 1; i < argc; i++) {
        jsv s, l, v;
        if (IS_NIL(argv[i]))
            continue;
        TRY(s, to_obj(J, argv[i]));
        TRY(l, own_keys(J, OBJ(s), 5));
        for (uint32_t j = 0; j < OBJ(l)->u.a.len; j++) {
            TRY(v, get(J, s, OBJ(l)->u.a.at[j]));
            if (!set(J, o, OBJ(l)->u.a.at[j], v, true))
                return JS_THROWN;
        }
    }
    return o;
}
FN(o_def_many)
{
    jsv l, v;
    if (!IS_OBJ(ARG(0)) || !IS_OBJ(ARG(1)))
        return js_error(J, JS_TYPE, "that isn't an object");
    TRY(l, own_keys(J, OBJ(argv[1]), 5));
    for (uint32_t j = 0; j < OBJ(l)->u.a.len; j++) {
        TRY(v, get(J, argv[1], OBJ(l)->u.a.at[j]));
        if (!def_by(J, OBJ(argv[0]), OBJ(l)->u.a.at[j], v))
            return JS_THROWN;
    }
    return argv[0];
}
FN(o_create)
{
    if (!IS_OBJ(ARG(0)) && ARG(0) != JS_NULL)
        return js_error(J, JS_TYPE, "a prototype is an object or null");
    jsv o = OBJ_V(new_obj(J, O_PLAIN, argv[0] == JS_NULL ? NULL : OBJ(argv[0])));
    if (ARG(1) != JS_UNDEF)
        return o_def_many(J, self, 2, (jsv[]){ o, argv[1] });
    return o;
}
FN(o_define)
{
    jsv k;
    if (!IS_OBJ(ARG(0)))
        return js_error(J, JS_TYPE, "that isn't an object");
    TRY(k, to_key(J, ARG(1)));
    return def_by(J, OBJ(argv[0]), k, ARG(2)) ? argv[0] : JS_THROWN;
}
FN(o_proto_of)
{
    struct obj *o = proto_of(J, ARG(0));
    if (!o)
        return js_error(J, JS_TYPE, "that isn't an object");
    if (!IS_OBJ(argv[0]))
        return OBJ_V(o);
    while (o->h.sub == O_PROXY && IS_OBJ(o->u.x.target))
        o = OBJ(o->u.x.target);
    return o->proto ? OBJ_V(o->proto) : JS_NULL;
}
FN(o_set_proto)
{
    jsv p = ARG(1);
    if (!IS_OBJ(p) && p != JS_NULL)
        return js_error(J, JS_TYPE, "a prototype is an object or null");
    if (IS_OBJ(ARG(0))) {
        for (struct obj *q = IS_OBJ(p) ? OBJ(p) : NULL; q; q = q->proto)
            if (q == OBJ(argv[0]))
                return js_error(J, JS_TYPE, "a prototype can't be its own");
        OBJ(argv[0])->proto = IS_OBJ(p) ? OBJ(p) : NULL;
    }
    return ARG(0);
}
FN(o_fix)                               /* data: 0 preventExtensions, 1 seal, 2 freeze */
{
    int how = DATA_OF(J);
    if (!IS_OBJ(ARG(0)))
        return ARG(0);
    struct obj *o = OBJ(argv[0]);
    if (o->h.sub == O_FUNC)
        fn_fill(J, o);
    o->h.flags |= how == 2 ? F_FIXED | F_FROZEN : F_FIXED;
    for (uint32_t i = 0; how && i < o->nprops; i++)
        o->props[i].flags &= how == 2 && !(o->props[i].flags & P_ACCESS) ? ~(uint32_t)(P_CONF | P_WRITE) : ~(uint32_t)P_CONF;
    return argv[0];
}
FN(o_fixed)
{
    int how = DATA_OF(J);
    if (!IS_OBJ(ARG(0)))
        return JS_BOOL(how);
    struct obj *o = OBJ(argv[0]);
    bool f = o->h.flags & F_FIXED;
    if (!how)
        return JS_BOOL(!f);
    for (uint32_t i = 0; i < o->nprops; i++)
        f &= o->props[i].key == JS_HOLE || !(o->props[i].flags & P_CONF || (how == 2 && o->props[i].flags & P_WRITE && !(o->props[i].flags & P_ACCESS)));
    if (o->h.sub == O_ARRAY && o->u.a.len && how == 2)
        f &= (o->h.flags & F_FROZEN) != 0;
    return JS_BOOL(f);
}
FN(o_names)                             /* data: own_keys' what */
{
    jsv o;
    int what = DATA_OF(J);
    TRY(o, to_obj(J, ARG(0)));
    return own_keys(J, OBJ(o), what);
}
FN(o_desc)
{
    jsv o, k;
    TRY(o, to_obj(J, ARG(0)));
    TRY(k, to_key(J, ARG(1)));
    return desc_of(J, OBJ(o), k);
}
FN(o_from)
{
    jsv it, e, k, v, o = js_object(J);
    int r;
    TRY(it, iterate(J, ARG(0), false));
    while ((r = iter_next(J, OBJ(it), &e)) > 0) {
        TRY(k, get_i(J, e, js_num(0)));
        TRY(v, get_i(J, e, js_num(1)));
        TRY(k, to_key(J, k));
        put(J, OBJ(o), k, v, P_ALL);
    }
    return r < 0 ? JS_THROWN : o;
}
FN(o_is) { return JS_BOOL(ARG(0) == ARG(1) || (IS_STR(ARG(0)) && IS_STR(ARG(1)) && str_eq(J, argv[0], argv[1]))); }
static jsv has_own(js *J, jsv ov, jsv kv)
{
    jsv o, k, v;
    int fl, r;
    TRY(k, to_key(J, kv));
    TRY(o, to_obj(J, ov));
    r = own_get(J, OBJ(o), k, &v, &fl);
    return r < 0 ? JS_THROWN : JS_BOOL(r);
}
FN(o_has_own) { return has_own(J, ARG(0), ARG(1)); }
FN(op_has_own) { return has_own(J, self, ARG(0)); }
FN(op_is_enum)
{
    jsv o, k, v;
    int fl;
    TRY(k, to_key(J, ARG(0)));
    TRY(o, to_obj(J, self));
    return JS_BOOL(own_get(J, OBJ(o), k, &v, &fl) > 0 && fl & P_ENUM);
}
FN(op_is_proto)
{
    if (IS_OBJ(ARG(0)) && IS_OBJ(self))
        for (struct obj *o = OBJ(argv[0])->proto; o; o = o->proto)
            if (o == OBJ(self))
                return JS_TRUE;
    return JS_FALSE;
}
FN(op_to_string)
{
    static const char *const names[O_HOST + 1] = { [O_ARRAY] = "Array", [O_FUNC] = "Function", [O_NATIVE] = "Function", [O_BOUND] = "Function", [O_ERROR] = "Error", [O_BOOL] = "Boolean", [O_NUM] = "Number",
                                                   [O_STRING] = "String", [O_DATE] = "Date", [O_REGEX] = "RegExp", [O_ARGS] = "Arguments" };
    if (IS_NIL(self))
        return js_str(J, self == JS_NULL ? "[object Null]" : "[object Undefined]", -1);
    jsv o = to_obj(J, self), t;
    TRY(t, get(J, o, SYM_V(J->well[S_toStringTag])));
    struct build b = { .J = J };
    b_ascii(&b, "[object ");
    if (IS_STR(t))
        b_str(&b, t);
    else
        b_ascii(&b, names[SUB(o)] ? names[SUB(o)] : "Object");
    b_ch(&b, ']');
    return b_done(&b);
}
FN(op_self) { return to_obj(J, self); }
FN(op_locale)
{
    jsv f;
    TRY(f, get(J, self, J->name[A_toString]));
    return js_call(J, f, self, 0, NULL);
}
FN(op_get_proto) { return o_proto_of(J, self, 1, &self); }
FN(op_set_proto)
{
    if (!IS_OBJ(ARG(0)) && ARG(0) != JS_NULL)
        return JS_UNDEF;
    return o_set_proto(J, self, 2, (jsv[]){ self, argv[0] });
}

/* ---- Function ---- */
FN(f_call) { return js_call(J, self, ARG(0), argc > 1 ? argc - 1 : 0, argv + (argc > 0)); }
static jsv spread(js *J, jsv v)         /* an array of an array-like */
{
    double d;
    jsv l, x;
    if (IS_NIL(v))
        return js_array(J);
    if (!IS_OBJ(v))
        return js_error(J, JS_TYPE, "that isn't a list");
    if (SUB(v) == O_ARRAY || SUB(v) == O_ARGS) {
        bool holes = false;
        for (uint32_t i = 0; i < OBJ(v)->u.a.len; i++)
            holes |= OBJ(v)->u.a.at[i] == JS_HOLE;
        if (!holes)
            return v;
    }
    TRY(l, get(J, v, J->name[A_length]));
    TRYD(d, l);
    struct obj *r = new_array(J, 0);
    for (int i = 0; i < whole(d) && !J->full; i++) {
        TRY(x, get_i(J, v, js_num(i)));
        arr_push(J, r, x);
    }
    return OBJ_V(r);
}
FN(f_apply)
{
    jsv l;
    TRY(l, spread(J, ARG(1)));
    return js_call(J, self, ARG(0), (int)OBJ(l)->u.a.len, OBJ(l)->u.a.at);
}
FN(f_bind)
{
    if (!js_is_fn(self))
        return js_error(J, JS_TYPE, "that isn't a function");
    struct obj *o = new_obj(J, O_BOUND, OBJ(self)->proto);
    if (o->h.sub != O_BOUND)
        return no_room(J);
    o->u.b.fn = self, o->u.b.self = ARG(0);
    if (argc > 1) {
        struct obj *a = new_array(J, (uint32_t)argc - 1);
        for (int i = 1; i < argc; i++)
            arr_push(J, a, argv[i]);
        o->u.b.args = a;
    }
    jsv l = get(J, self, J->name[A_length]), n = get(J, self, J->name[A_name]);
    double d = IS_NUM(l) ? NUM(l) - (argc > 1 ? argc - 1 : 0) : 0;
    add(J, o, J->name[A_length], js_num(d > 0 ? d : 0), P_CONF);
    add(J, o, J->name[A_name], join2(J, js_str(J, "bound ", -1), IS_STR(n) ? n : J->name[A_empty]), P_CONF);
    return OBJ_V(o);
}
FN(f_to_string)
{
    if (!js_is_fn(self))
        return js_error(J, JS_TYPE, "that isn't a function");
    jsv n = get(J, self, J->name[A_name]);
    bool cls = SUB(self) == O_FUNC && OBJ(self)->u.f.code->ctor;
    struct build b = { .J = J };
    b_ascii(&b, cls ? "class " : "function ");
    if (IS_STR(n))
        b_str(&b, n);
    b_ascii(&b, cls ? " { }" : "() { [native code] }");
    return b_done(&b);
}
FN(f_has_instance)
{
    jsv p;
    if (!js_is_fn(self) || !IS_OBJ(ARG(0)))
        return JS_FALSE;
    while (SUB(self) == O_BOUND)
        self = OBJ(self)->u.b.fn;
    TRY(p, get(J, self, J->name[A_prototype]));
    for (struct obj *o = OBJ(argv[0])->proto; o && IS_OBJ(p); o = o->proto)
        if (o == OBJ(p))
            return JS_TRUE;
    return JS_FALSE;
}
static jsv run_source(js *J, const char *src, int n, const char *name)
{
    struct code *c = compile_source(J, src, n, name);
    if (!c)
        return JS_THROWN;
    struct obj *o = new_obj(J, O_FUNC, J->proto[PR_function]);
    if (o->h.sub != O_FUNC)
        return no_room(J);
    o->u.f.code = c, o->u.f.self = JS_UNDEF;
    return js_call(J, OBJ_V(o), OBJ_V(J->global), 0, NULL);
}
static jsv run_str(js *J, jsv s)
{
    int cap = len_of(s) * 3 + 1;
    char *t = mem(J, (size_t)cap, false);
    if (!t)
        return no_room(J);
    int n = js_text(J, s, t, cap);
    jsv r = run_source(J, t, n, "eval");
    mem_free(J, t);
    return r;
}
FN(f_make)                              /* new Function("a", "b", "return a + b") */
{
    struct build b = { .J = J };
    jsv s;
    static const char *const kinds[] = { "(function anonymous(", "(async function anonymous(", "(function* anonymous(", "(async function* anonymous(" };
    b_ascii(&b, kinds[IS_NUM(J->callee->u.n.data) ? DATA_OF(J) & 3 : 0]);
    for (int i = 0; i + 1 < argc; i++) {
        TRY(s, to_str(J, argv[i]));
        if (i)
            b_ch(&b, ',');
        b_str(&b, s);
    }
    b_ascii(&b, "\n) {\n");
    if (argc) {
        TRY(s, to_str(J, argv[argc - 1]));
        b_str(&b, s);
    }
    b_ascii(&b, "\n})");
    TRY(s, b_done(&b));
    return run_str(J, s);
}
FN(g_eval) { return IS_STR(ARG(0)) ? run_str(J, argv[0]) : ARG(0); }

/* ---- Array (and whatever has a length) ---- */
static bool length_of(js *J, jsv o, double *n)
{
    if (IS_OBJ(o) && (SUB(o) == O_ARRAY || SUB(o) == O_ARGS)) {
        *n = OBJ(o)->u.a.len;
        return true;
    }
    jsv l = get(J, o, J->name[A_length]);
    if (l == JS_THROWN || !to_d(J, l, n))
        return false;
    *n = *n > 0 ? js_floor(*n > 2e9 ? 2e9 : *n) : 0;
    return true;
}
#define LIST(o, n) jsv o; double n; TRY(o, to_obj(J, self)); if (!length_of(J, o, &n)) return JS_THROWN
static int there(js *J, jsv o, double i, jsv *v)        /* 0: a gap; -1 thrown */
{
    if (IS_OBJ(o) && SUB(o) == O_ARRAY && i < OBJ(o)->u.a.len && (*v = OBJ(o)->u.a.at[(uint32_t)i]) != JS_HOLE)
        return 1;
    jsv k = to_key(J, js_num(i));
    int r = has(J, OBJ(o), k);
    if (r > 0 && (*v = get(J, o, k)) == JS_THROWN)
        return -1;
    return r;
}
FN(a_make)
{
    struct obj *o = new_array(J, 0);
    if (argc == 1 && IS_NUM(argv[0])) {
        double d = NUM(argv[0]);
        if (d < 0 || d != js_floor(d) || d > 4294967295.0)
            return js_error(J, JS_RANGE, "an array can't have that length");
        if (d > 1 << 25 || !arr_len(J, o, (uint32_t)d))
            return no_room(J);
        return OBJ_V(o);
    }
    for (int i = 0; i < argc; i++)
        arr_push(J, o, argv[i]);
    return OBJ_V(o);
}
static bool is_array(jsv v)
{
    while (IS_OBJ(v) && SUB(v) == O_PROXY)
        v = OBJ(v)->u.x.target;
    return IS_OBJ(v) && SUB(v) == O_ARRAY;
}
FN(a_is) { return JS_BOOL(is_array(ARG(0))); }
FN(a_of)
{
    jsv a = js_array(J);
    for (int i = 0; i < argc; i++)
        js_push(J, a, argv[i]);
    return a;
}
FN(a_from)
{
    jsv src = ARG(0), f = ARG(1), it, v, r = js_array(J);
    int k;
    if (IS_NIL(src))
        return js_error(J, JS_TYPE, "there is nothing to make an array from");
    TRY(it, get(J, src, SYM_V(J->well[S_iterator])));
    if (!IS_NIL(it)) {
        TRY(it, iterate(J, src, false));
        for (int i = 0; (k = iter_next(J, OBJ(it), &v)) > 0 && !J->full; i++) {
            if (f != JS_UNDEF)
                TRY(v, js_call(J, f, ARG(2), 2, (jsv[]){ v, js_num(i) }));
            js_push(J, r, v);
        }
        return k < 0 ? JS_THROWN : r;
    }
    double n;
    TRY(src, to_obj(J, src));
    if (!length_of(J, src, &n))
        return JS_THROWN;
    for (double i = 0; i < n && !J->full; i++) {
        TRY(v, get_i(J, src, js_num(i)));
        if (f != JS_UNDEF)
            TRY(v, js_call(J, f, ARG(2), 2, (jsv[]){ v, js_num(i) }));
        js_push(J, r, v);
    }
    return r;
}
static bool set_len(js *J, jsv o, double n) { return set(J, o, J->name[A_length], js_num(n), true); }
static bool frozen(jsv o) { return OBJ(o)->h.flags & (F_FIXED | F_FROZEN); }
FN(a_push)
{
    LIST(o, n);
    if (SUB(o) == O_ARRAY && !frozen(o)) {
        for (int i = 0; i < argc; i++)
            arr_push(J, OBJ(o), argv[i]);
        return js_num(n + argc);
    }
    for (int i = 0; i < argc; i++)
        if (!set_i(J, o, js_num(n + i), argv[i], true))
            return JS_THROWN;
    return set_len(J, o, n + argc) ? js_num(n + argc) : JS_THROWN;
}
FN(a_pop)
{
    jsv v;
    LIST(o, n);
    if (!n)
        return set_len(J, o, 0) ? JS_UNDEF : JS_THROWN;
    TRY(v, get_i(J, o, js_num(n - 1)));
    if (SUB(o) != O_ARRAY && del(J, OBJ(o), to_key(J, js_num(n - 1))) < 0)
        return JS_THROWN;
    return set_len(J, o, n - 1) ? v : JS_THROWN;
}
FN(a_splice)
{
    double at, k;
    LIST(o, n);
    if (!place(J, ARG(0), n, 0, &at))
        return JS_THROWN;
    if (argc < 2)
        k = argc ? n - at : 0;
    else {
        TRYD(k, argv[1]);
        k = k > 0 ? js_floor(k) : 0;
        k = k > n - at ? n - at : k;
    }
    struct obj *out = new_array(J, (uint32_t)k);
    int more_ = argc > 2 ? argc - 2 : 0;
    double m = n - k + more_;
    if (SUB(o) == O_ARRAY && !frozen(o)) {
        struct obj *p = OBJ(o);
        uint32_t a = (uint32_t)at, c = (uint32_t)k, tail = p->u.a.len - a - c;
        for (uint32_t i = 0; i < c; i++)
            arr_push(J, out, p->u.a.at[a + i]);
        if (m > n && !arr_len(J, p, (uint32_t)m))
            return no_room(J);
        if (tail)
            memmove(p->u.a.at + a + more_, p->u.a.at + a + c, tail * sizeof(jsv));
        p->u.a.len = (uint32_t)m;
        for (int i = 0; i < more_; i++)
            p->u.a.at[a + (uint32_t)i] = argv[i + 2];
        return OBJ_V(out);
    }
    jsv v;
    for (double i = 0; i < k; i++) {
        TRY(v, get_i(J, o, js_num(at + i)));
        arr_push(J, out, v);
    }
    struct obj *rest = new_array(J, 0);
    for (double i = at + k; i < n; i++) {
        TRY(v, get_i(J, o, js_num(i)));
        arr_push(J, rest, v);
    }
    for (int i = 0; i < more_ + (int)rest->u.a.len; i++)
        if (!set_i(J, o, js_num(at + i), i < more_ ? argv[i + 2] : rest->u.a.at[i - more_], true))
            return JS_THROWN;
    for (double i = m; i < n; i++)
        del(J, OBJ(o), to_key(J, js_num(i)));
    return set_len(J, o, m) ? OBJ_V(out) : JS_THROWN;
}
FN(a_shift)
{
    jsv r, a[2] = { js_num(0), js_num(1) };
    TRY(r, a_splice(J, self, 2, a));
    return js_array_at(r, 0);
}
FN(a_unshift)
{
    struct obj *a = new_array(J, (uint32_t)argc + 2);
    jsv r;
    arr_push(J, a, js_num(0)), arr_push(J, a, js_num(0));
    for (int i = 0; i < argc; i++)
        arr_push(J, a, argv[i]);
    TRY(r, a_splice(J, self, (int)a->u.a.len, a->u.a.at));
    return get(J, self, J->name[A_length]);
}
FN(a_slice)
{
    double a, b;
    jsv v;
    LIST(o, n);
    if (!place(J, ARG(0), n, 0, &a) || !place(J, ARG(1), n, n, &b))
        return JS_THROWN;
    struct obj *r = new_array(J, b > a ? (uint32_t)(b - a) : 0);
    if (SUB(o) == O_ARRAY) {
        for (uint32_t i = (uint32_t)a; i < b && i < OBJ(o)->u.a.len; i++)
            arr_push(J, r, OBJ(o)->u.a.at[i]);
        return OBJ_V(r);
    }
    for (; a < b; a++) {
        TRY(v, get_i(J, o, js_num(a)));
        arr_push(J, r, v);
    }
    return OBJ_V(r);
}
FN(a_concat)
{
    struct obj *r = new_array(J, 0);
    jsv o;
    TRY(o, to_obj(J, self));
    for (int i = -1; i < argc; i++) {
        jsv v = i < 0 ? o : argv[i];
        if (IS_OBJ(v) && SUB(v) == O_ARRAY)
            for (uint32_t j = 0; j < OBJ(v)->u.a.len && !J->full; j++)
                arr_push(J, r, OBJ(v)->u.a.at[j]);
        else
            arr_push(J, r, v);
    }
    return OBJ_V(r);
}
FN(a_join)
{
    jsv sep = JS_UNDEF, v;
    LIST(o, n);
    struct build b = { .J = J };
    if (ARG(0) != JS_UNDEF)
        TRY(sep, to_str(J, argv[0]));
    if (deep(J))
        return js_error(J, JS_RANGE, "too much recursion");
    for (uint32_t i = 0; i < J->njoin; i++)             /* a list that is in itself */
        if (J->joining[i] == OBJ(o))
            return J->name[A_empty];
    bool on = J->njoin < 32;
    if (on)
        J->joining[J->njoin++] = OBJ(o);
    for (double i = 0; i < n && !b.bad; i++) {
        if (i) {
            if (sep == JS_UNDEF)
                b_ch(&b, ',');
            else
                b_str(&b, sep);
        }
        v = get_i(J, o, js_num(i));
        if (v != JS_THROWN && !IS_NIL(v))
            v = to_str(J, v);
        if (v == JS_THROWN) {
            J->njoin -= on, mem_free(J, b.s);
            return v;
        }
        if (!IS_NIL(v))
            b_str(&b, v);
    }
    J->njoin -= on;
    return b_done(&b);
}
FN(a_to_string) { return a_join(J, self, 0, NULL); }
FN(a_reverse)
{
    jsv a, b;
    LIST(o, n);
    for (double i = 0, j = n - 1; i < j; i++, j--) {
        TRY(a, get_i(J, o, js_num(i)));
        TRY(b, get_i(J, o, js_num(j)));
        if (!set_i(J, o, js_num(i), b, true) || !set_i(J, o, js_num(j), a, true))
            return JS_THROWN;
    }
    return o;
}
FN(a_index)
{
    double at;
    jsv v;
    LIST(o, n);
    if (!place(J, ARG(1), n, 0, &at))
        return JS_THROWN;
    for (; at < n; at++) {
        int r = there(J, o, at, &v);
        if (r < 0)
            return JS_THROWN;
        if (r && same(J, v, ARG(0)))
            return js_num(at);
    }
    return js_num(-1);
}
FN(a_last)
{
    double at;
    jsv v;
    LIST(o, n);
    at = n - 1;
    if (argc > 1) {
        TRYD(at, argv[1]);
        at = at < 0 ? n + js_trunc(at) : at > n - 1 ? n - 1 : js_trunc(at);
    }
    for (; at >= 0; at--) {
        int r = there(J, o, at, &v);
        if (r < 0)
            return JS_THROWN;
        if (r && same(J, v, ARG(0)))
            return js_num(at);
    }
    return js_num(-1);
}
FN(a_includes)
{
    double at;
    jsv v, w = ARG(0);
    LIST(o, n);
    if (!place(J, ARG(1), n, 0, &at))
        return JS_THROWN;
    for (; at < n; at++) {
        TRY(v, get_i(J, o, js_num(at)));
        if (same(J, v, w) || v == w)
            return JS_TRUE;
    }
    return JS_FALSE;
}
enum { EACH, MAP, FILTER, SOME, EVERY, FIND, FINDI };
static jsv walk(js *J, jsv self, int argc, jsv *argv, int how)
{
    jsv f = ARG(0), v, r, out = JS_UNDEF;
    LIST(o, n);
    if (!js_is_fn(f))
        return js_error(J, JS_TYPE, "that isn't a function");
    if (how == MAP) {
        out = js_array(J);
        if (n > 1 << 26 || !arr_len(J, OBJ(out), (uint32_t)n))
            return no_room(J);
    } else if (how == FILTER)
        out = js_array(J);
    for (double i = 0; i < n; i++) {
        if (how >= FIND)
            TRY(v, get_i(J, o, js_num(i)));
        else {
            int t = there(J, o, i, &v);
            if (t < 0)
                return JS_THROWN;
            if (!t)
                continue;
        }
        TRY(r, js_call(J, f, ARG(1), 3, (jsv[]){ v, js_num(i), o }));
        bool y = js_to_bool(r);
        switch (how) {
        case MAP:
            if (i < OBJ(out)->u.a.len)
                OBJ(out)->u.a.at[(uint32_t)i] = r;
            break;
        case FILTER:
            if (y)
                js_push(J, out, v);
            break;
        case SOME:
            if (y)
                return JS_TRUE;
            break;
        case EVERY:
            if (!y)
                return JS_FALSE;
            break;
        case FIND:
            if (y)
                return v;
            break;
        case FINDI:
            if (y)
                return js_num(i);
            break;
        }
    }
    return how == SOME ? JS_FALSE : how == EVERY ? JS_TRUE : how == FINDI ? js_num(-1) : out;
}
FN(a_each) { return walk(J, self, argc, argv, EACH); }
FN(a_map) { return walk(J, self, argc, argv, MAP); }
FN(a_filter) { return walk(J, self, argc, argv, FILTER); }
FN(a_some) { return walk(J, self, argc, argv, SOME); }
FN(a_every) { return walk(J, self, argc, argv, EVERY); }
FN(a_find) { return walk(J, self, argc, argv, FIND); }
FN(a_findi) { return walk(J, self, argc, argv, FINDI); }
static jsv reduce(js *J, jsv self, int argc, jsv *argv, int step)
{
    jsv v, acc = ARG(1);
    bool have = argc > 1;
    LIST(o, n);
    if (!js_is_fn(ARG(0)))
        return js_error(J, JS_TYPE, "that isn't a function");
    for (double i = step > 0 ? 0 : n - 1; i >= 0 && i < n; i += step) {
        int t = there(J, o, i, &v);
        if (t < 0)
            return JS_THROWN;
        if (!t)
            continue;
        if (!have) {
            acc = v, have = true;
            continue;
        }
        TRY(acc, js_call(J, argv[0], JS_UNDEF, 4, (jsv[]){ acc, v, js_num(i), o }));
    }
    return have ? acc : js_error(J, JS_TYPE, "nothing to start from in an empty list");
}
FN(a_reduce) { return reduce(J, self, argc, argv, 1); }
FN(a_reducer) { return reduce(J, self, argc, argv, -1); }

static bool sort_le(js *J, jsv f, jsv a, jsv b, bool *bad)      /* a goes before b, or is its equal */
{
    if (a == JS_UNDEF || b == JS_UNDEF)
        return b == JS_UNDEF;
    if (f != JS_UNDEF) {
        double d;
        jsv r = js_call(J, f, JS_UNDEF, 2, (jsv[]){ a, b });
        if (r == JS_THROWN || !to_d(J, r, &d))
            *bad = true, d = 0;
        return !(d > 0);
    }
    if ((!IS_STR(a) && (a = to_str(J, a)) == JS_THROWN) || (!IS_STR(b) && (b = to_str(J, b)) == JS_THROWN)) {
        *bad = true;
        return true;
    }
    return str_cmp(J, a, b) <= 0;
}
FN(a_sort)                              /* a merge sort: equals stay as they were */
{
    jsv f = ARG(0), v;
    bool bad = false;
    LIST(o, n);
    if (f != JS_UNDEF && !js_is_fn(f))
        return js_error(J, JS_TYPE, "that isn't a function");
    struct obj *x = new_array(J, (uint32_t)n), *y = new_array(J, (uint32_t)n);
    for (double i = 0; i < n; i++) {
        int t = there(J, o, i, &v);
        if (t < 0)
            return JS_THROWN;
        if (t)
            arr_push(J, x, v);
    }
    uint32_t m = x->u.a.len;
    if (!arr_len(J, y, m))
        return no_room(J);
    for (uint32_t w = 1; w < m && !bad; w *= 2) {
        for (uint32_t i = 0; i < m && !bad; i += 2 * w) {
            uint32_t a = i, am = MIN2(i + w, m), b = am, bm = MIN2(i + 2 * w, m), k = i;
            while (a < am && b < bm && !bad) {
                bool le = sort_le(J, f, x->u.a.at[a], x->u.a.at[b], &bad);
                y->u.a.at[k++] = le ? x->u.a.at[a++] : x->u.a.at[b++];
            }
            while (a < am)
                y->u.a.at[k++] = x->u.a.at[a++];
            while (b < bm)
                y->u.a.at[k++] = x->u.a.at[b++];
        }
        struct obj *t = x;
        x = y, y = t;
    }
    if (bad)
        return JS_THROWN;
    for (uint32_t i = 0; i < m; i++)
        if (!set_i(J, o, js_num(i), x->u.a.at[i], true))
            return JS_THROWN;
    for (double i = m; i < n; i++)
        del(J, OBJ(o), to_key(J, js_num(i)));
    return o;
}
FN(a_fill)
{
    double a, b;
    LIST(o, n);
    if (!place(J, ARG(1), n, 0, &a) || !place(J, ARG(2), n, n, &b))
        return JS_THROWN;
    for (; a < b; a++)
        if (!set_i(J, o, js_num(a), ARG(0), true))
            return JS_THROWN;
    return o;
}
FN(a_at)
{
    double d;
    LIST(o, n);
    TRYD(d, ARG(0));
    d = d != d ? 0 : js_trunc(d);
    d = d < 0 ? d + n : d;
    return d < 0 || d >= n ? JS_UNDEF : get_i(J, o, js_num(d));
}
static bool flatten(js *J, struct obj *to, jsv a, double depth)
{
    if (deep(J)) {
        js_error(J, JS_RANGE, "too much recursion");
        return false;
    }
    for (uint32_t i = 0; i < OBJ(a)->u.a.len && !J->full; i++) {
        jsv v = OBJ(a)->u.a.at[i];
        if (v == JS_HOLE)
            continue;
        if (depth >= 1 && js_array_len(v) >= 0) {
            if (!flatten(J, to, v, depth - 1))
                return false;
        } else
            arr_push(J, to, v);
    }
    return true;
}
FN(a_flat)
{
    double d = 1;
    struct obj *r = new_array(J, 0);
    jsv l;
    if (ARG(0) != JS_UNDEF)
        TRYD(d, argv[0]);
    l = self;
    if (js_array_len(l) < 0)
        TRY(l, spread(J, self));
    return flatten(J, r, l, d) ? OBJ_V(r) : JS_THROWN;
}
FN(a_iter)                              /* data: how */
{
    int how = DATA_OF(J);
    jsv o;
    TRY(o, to_obj(J, self));
    return new_iter(J, o, how);
}
FN(it_next)
{
    jsv v;
    if (!IS_OBJ(self) || SUB(self) != O_ITER)
        return js_error(J, JS_TYPE, "that isn't an iterator");
    int r = iter_next(J, OBJ(self), &v);
    return r < 0 ? JS_THROWN : iter_result(J, r ? v : JS_UNDEF, !r);
}
FN(it_self) { return self; }

/* ---- generators ---- */
FN(gen_go)                              /* data: G_NEXT... */
{
    int how = DATA_OF(J);
    if (!IS_OBJ(self) || SUB(self) != O_GEN)
        return js_error(J, JS_TYPE, "that isn't a generator");
    struct obj *g = OBJ(self);
    if (g->u.g.async == 2) {
        struct obj *p = new_promise(J), *q = OBJ(g->u.g.done);
        arr_push(J, q, js_num(how)), arr_push(J, q, ARG(0)), arr_push(J, q, OBJ_V(p));
        if (q->u.a.len == 3)
            async_gen_pump(J, g);
        return OBJ_V(p);
    }
    jsv r = resume(J, g, how, ARG(0));
    return r == JS_THROWN ? r : iter_result(J, r, J->why != W_YIELD);
}

/* ---- String ---- */
static jsv this_str(js *J, jsv self)
{
    if (IS_STR(self))
        return self;
    if (IS_NIL(self))
        return js_error(J, JS_TYPE, "%s isn't text", self == JS_NULL ? "null" : "undefined");
    return to_str(J, self);
}
#define TEXT(s) jsv s##_v; TRY(s##_v, this_str(J, self)); struct str *s = S(s##_v)
static jsv sym_text(js *J, jsv v)
{
    struct build b = { .J = J };
    jsv w = ((struct sym *)PTR(v))->words;
    b_ascii(&b, "Symbol("), b_str(&b, IS_STR(w) ? w : J->name[A_empty]), b_ch(&b, ')');
    return b_done(&b);
}
FN(s_make)
{
    jsv s = J->name[A_empty], nt = J->newt;
    if (argc && IS_SYM(argv[0]) && nt == JS_UNDEF)
        return sym_text(J, argv[0]);
    if (argc)
        TRY(s, to_str(J, argv[0]));
    return nt == JS_UNDEF ? s : to_obj(J, s);
}
FN(s_value)
{
    if (IS_STR(self))
        return self;
    return IS_OBJ(self) && SUB(self) == O_STRING ? OBJ(self)->u.p.v : js_error(J, JS_TYPE, "that isn't a string");
}
FN(s_from_code)
{
    struct build b = { .J = J };
    double d;
    for (int i = 0; i < argc; i++) {
        TRYD(d, argv[i]);
        b_ch(&b, (uint32_t)js_int32(d) & 0xffff);
    }
    return b_done(&b);
}
FN(s_from_cp)
{
    struct build b = { .J = J };
    double d;
    for (int i = 0; i < argc; i++) {
        TRYD(d, argv[i]);
        if (!(d >= 0 && d <= 0x10ffff) || d != js_floor(d))
            return js_error(J, JS_RANGE, "that isn't a character");
        b_cp(&b, (uint32_t)d);
    }
    return b_done(&b);
}
FN(s_char_at)                           /* data: 0 charAt, 1 charCodeAt, 2 codePointAt, 3 at */
{
    int how = DATA_OF(J), i;
    double d;
    TEXT(s);
    TRYD(d, ARG(0));
    d = d != d ? 0 : js_trunc(d);
    if (how == 3 && d < 0)
        d += s->len;
    if (d < 0 || d >= s->len)
        return how == 1 ? js_num(__builtin_nan("")) : how ? JS_UNDEF : J->name[A_empty];
    i = (int)d;
    return how == 1 ? js_num(s->s[i]) : how == 2 ? js_num(next16(s->s, s->len, &i)) : js_str16(J, s->s + i, 1);
}
static int find16(const struct str *s, const struct str *t, int at)
{
    for (; at + t->len <= s->len; at++)
        if (!t->len || (s->s[at] == t->s[0] && !memcmp(s->s + at, t->s, 2 * (size_t)t->len)))
            return at;
    return -1;
}
FN(s_find)                              /* data: 0 indexOf, 1 includes, 2 startsWith, 3 endsWith, 4 lastIndexOf */
{
    int how = DATA_OF(J), r;
    double at;
    jsv tv;
    TEXT(s);
    if (how && how < 4 && IS_OBJ(ARG(0)) && SUB(argv[0]) == O_REGEX)
        return js_error(J, JS_TYPE, "that can't be a regular expression");
    TRY(tv, to_str(J, ARG(0)));
    struct str *t = S(tv);
    at = how == 3 || how == 4 ? s->len : 0;
    if (ARG(1) != JS_UNDEF) {
        TRYD(at, argv[1]);
        at = at != at ? (how == 4 ? s->len : 0) : at < 0 ? 0 : at > s->len ? s->len : js_trunc(at);
    }
    size_t n = 2 * (size_t)t->len;
    switch (how) {
    case 2: return JS_BOOL(at + t->len <= s->len && !memcmp(s->s + (int)at, t->s, n));
    case 3: return JS_BOOL(at >= t->len && !memcmp(s->s + (int)at - t->len, t->s, n));
    case 4:
        for (r = (int)MIN2(at, s->len - t->len); r >= 0; r--)
            if (!memcmp(s->s + r, t->s, n))
                break;
        return js_num(r < 0 ? -1 : r);
    }
    r = find16(s, t, (int)at);
    return how ? JS_BOOL(r >= 0) : js_num(r);
}
FN(s_slice)                             /* data: 0 slice, 1 substring, 2 substr */
{
    int how = DATA_OF(J);
    double a, b;
    TEXT(s);
    if (how == 1) {
        a = 0, b = s->len;
        if (argc)
            TRYD(a, argv[0]);
        if (ARG(1) != JS_UNDEF)
            TRYD(b, argv[1]);
        a = !(a > 0) ? 0 : a > s->len ? s->len : js_floor(a), b = !(b > 0) ? 0 : b > s->len ? s->len : js_floor(b);
        if (a > b) {
            double t = a;
            a = b, b = t;
        }
    } else if (!place(J, ARG(0), s->len, 0, &a))
        return JS_THROWN;
    else if (how == 2) {
        b = s->len;
        if (ARG(1) != JS_UNDEF) {
            TRYD(b, argv[1]);
            b = a + (b > 0 ? js_floor(b) : 0);
        }
    } else if (!place(J, ARG(1), s->len, s->len, &b))
        return JS_THROWN;
    return part(J, s_v, (int)a, (int)(b > s->len ? s->len : b));
}
FN(s_case)                              /* data: 1 up */
{
    bool up = DATA_OF(J), same_ = true;
    TEXT(s);
    for (int i = 0; i < s->len && same_; i++)
        same_ = (up ? upper(s->s[i]) : fold(s->s[i])) == s->s[i] && s->s[i] != 0xdf;
    if (same_)
        return s_v;
    struct build b = { .J = J };
    for (int i = 0; i < s->len; i++) {
        uint32_t c = s->s[i];
        if (up && c == 0xdf)
            b_ch(&b, 'S'), b_ch(&b, 'S');
        else
            b_ch(&b, up ? upper(c) : fold(c));
    }
    return b_done(&b);
}
FN(s_trim)                              /* data: 1 the start, 2 the end, 3 both */
{
    int how = DATA_OF(J), a = 0;
    TEXT(s);
    int b = s->len;
    while (how & 1 && a < b && space16(s->s[a]))
        a++;
    while (how & 2 && b > a && space16(s->s[b - 1]))
        b--;
    return part(J, s_v, a, b);
}
FN(s_pad)                               /* data: 1 the start */
{
    bool start = DATA_OF(J);
    double n;
    jsv fv = J->name[A_empty];
    TEXT(s);
    TRYD(n, ARG(0));
    if (ARG(1) != JS_UNDEF)
        TRY(fv, to_str(J, argv[1]));
    struct str *f = S(fv);
    struct build b = { .J = J };
    int k = n > 1e7 ? 0 : whole(n) - s->len;
    if (k <= 0 || (!f->len && ARG(1) != JS_UNDEF))
        return s_v;
    if (!start)
        b_add(&b, s->s, s->len);
    for (int i = 0; i < k; i++)
        b_ch(&b, f->len ? f->s[i % f->len] : ' ');
    if (start)
        b_add(&b, s->s, s->len);
    return b_done(&b);
}
FN(s_repeat)
{
    double n;
    TEXT(s);
    TRYD(n, ARG(0));
    if (n < 0 || n > 1e9)
        return js_error(J, JS_RANGE, "text can't be repeated that often");
    if ((double)s->len * n > 1 << 26)
        return no_room(J);
    int k = whole(js_trunc(n));
    struct str *r = new_str(J, s->len * k);
    if (!r)
        return no_room(J);
    for (int i = 0; i < k; i++)
        memcpy(r->s + i * s->len, s->s, 2 * (size_t)s->len);
    return STR_V(r);
}
FN(s_concat)
{
    jsv v, t;
    TRY(v, this_str(J, self));
    for (int i = 0; i < argc; i++) {
        TRY(t, to_str(J, argv[i]));
        TRY(v, join2(J, v, t));
    }
    return v;
}
static uint32_t plain_letter(uint32_t c)        /* for putting in order: without its accent */
{
    static const char t[] = "aaaaaaaceeeeiiiidnooooo*ouuuuypsaaaaaaaceeeeiiiidnooooo/ouuuuypy";
    return c >= 0xc0 && c <= 0xff ? (uint32_t)(uint8_t)t[c - 0xc0] : fold(c);
}
FN(s_compare)
{
    jsv tv;
    TEXT(s);
    TRY(tv, to_str(J, ARG(0)));
    struct str *t = S(tv);
    int n = MIN2(s->len, t->len);
    for (int i = 0; i < n; i++) {
        uint32_t a = plain_letter(s->s[i]), b = plain_letter(t->s[i]);
        if (a != b)
            return js_num(a < b ? -1 : 1);
    }
    if (s->len != t->len)
        return js_num(s->len < t->len ? -1 : 1);
    for (int i = 0; i < n; i++)         /* alike: plain before accented, small letters first */
        if (s->s[i] != t->s[i])
            return js_num((s->s[i] < 128) != (t->s[i] < 128) ? (s->s[i] < 128 ? -1 : 1) : s->s[i] > t->s[i] ? -1 : 1);
    return js_num(0);
}
FN(s_normal) { return this_str(J, self); }
FN(s_iter)
{
    jsv s;
    TRY(s, this_str(J, self));
    return new_iter(J, s, IT_STRING);
}

/* ---- RegExp ---- */
#define CAPS 512
static jsv regex_new(js *J, struct str *src, struct str *flags)
{
    jsv names;
    struct re *e = re_compile(J, src, flags, &names);
    if (!e)
        return JS_THROWN;
    struct obj *o = new_obj(J, O_REGEX, J->proto[PR_regexp]);
    if (o->h.sub != O_REGEX) {
        re_free(J, e);
        return no_room(J);
    }
    o->u.r.re = e, o->u.r.src = src, o->u.r.flags = flags;
    add(J, o, J->name[A_lastIndex], js_num(0), P_WRITE);
    if (js_array_len(names))
        add(J, o, J->name[A_groups], names, 0);
    return OBJ_V(o);
}
#define IS_RE(v) (IS_OBJ(v) && SUB(v) == O_REGEX)
FN(r_make)
{
    jsv s = ARG(0), f = ARG(1);
    if (IS_RE(s)) {
        if (f == JS_UNDEF)
            f = STR_V(OBJ(s)->u.r.flags);
        s = STR_V(OBJ(s)->u.r.src);
    }
    TRY(s, s == JS_UNDEF ? js_str(J, "(?:)", -1) : to_str(J, s));
    TRY(f, f == JS_UNDEF ? J->name[A_empty] : to_str(J, f));
    return regex_new(J, S(s), S(f));
}
/* Match from its lastIndex (if it keeps one). 1, 0, -1. */
static int match_next(js *J, struct obj *o, struct str *s, int32_t *cap)
{
    struct re *e = o->u.r.re;
    double at = 0;
    bool keeps = e->global || e->sticky;
    struct prop *p = own(o, J->name[A_lastIndex]);
    if (keeps) {
        if (!p || !to_d(J, p->v, &at))
            return -1;
        at = at > 0 ? js_floor(at) : 0;
    }
    int r = at > s->len ? 0 : re_exec(J, e, s, (int)at, e->sticky, cap);
    if (r >= 0 && keeps && (p = own(o, J->name[A_lastIndex])))
        p->v = js_num(r ? cap[1] : 0);
    return r;
}
static jsv caught(js *J, struct str *s, int a, int b) { return a < 0 || b < 0 ? JS_UNDEF : part(J, STR_V(s), a, b); }
static jsv match_obj(js *J, struct obj *o, struct str *s, const int32_t *cap)
{
    struct re *e = o->u.r.re;
    struct obj *r = new_array(J, (uint32_t)e->groups + 1);
    for (int i = 0; i <= e->groups; i++)
        arr_push(J, r, caught(J, s, cap[i * 2], cap[i * 2 + 1]));
    jsv g = JS_UNDEF;
    struct prop *p = own(o, J->name[A_groups]);
    if (p) {
        struct obj *l = OBJ(p->v), *q = new_obj(J, O_PLAIN, NULL);
        for (uint32_t i = 0; i + 1 < l->u.a.len; i += 2) {
            jsv v = js_array_at(OBJ_V(r), whole(NUM(l->u.a.at[i])));
            if (v != JS_UNDEF || !own(q, l->u.a.at[i + 1]))
                put(J, q, l->u.a.at[i + 1], v, P_ALL);
        }
        g = OBJ_V(q);
    }
    add(J, r, J->name[A_index], js_num(cap[0]), P_ALL), add(J, r, J->name[A_input], STR_V(s), P_ALL), add(J, r, J->name[A_groups], g, P_ALL);
    return OBJ_V(r);
}
FN(r_exec)                              /* data: 1 test */
{
    bool test = DATA_OF(J);
    int32_t cap[CAPS];
    jsv s;
    if (!IS_RE(self))
        return js_error(J, JS_TYPE, "that isn't a regular expression");
    TRY(s, to_str(J, ARG(0)));
    int r = match_next(J, OBJ(self), S(s), cap);
    return r < 0 ? JS_THROWN : test ? JS_BOOL(r) : r ? match_obj(J, OBJ(self), S(s), cap) : JS_NULL;
}
FN(r_about)                             /* data: what about it */
{
    int w = DATA_OF(J);
    if (!IS_RE(self))
        return w ? JS_UNDEF : js_str(J, "(?:)", -1);
    struct obj *o = OBJ(self);
    struct re *e = o->u.r.re;
    switch (w) {
    case 0: {                           /* as it could be written between slashes */
        struct str *s = o->u.r.src;
        struct build b = { .J = J };
        bool set = false;
        for (int i = 0; i < s->len; i++) {
            uint32_t c = s->s[i];
            set = c == '[' ? true : c == ']' ? false : set;
            if ((c == '/' && !set) || c == '\n')
                b_ch(&b, '\\');
            b_ch(&b, c == '\n' ? 'n' : c);
            if (c == '\\' && i + 1 < s->len)
                b_ch(&b, s->s[++i]);
        }
        if (!s->len)
            b_ascii(&b, "(?:)");
        return b_done(&b);
    }
    case 1: return STR_V(o->u.r.flags);
    case 2: return JS_BOOL(e->global);
    case 3: return JS_BOOL(e->icase);
    case 4: return JS_BOOL(e->multi);
    case 5: return JS_BOOL(e->sticky);
    case 6: return JS_BOOL(e->uni);
    }
    return JS_BOOL(e->dot);
}
FN(r_to_string)
{
    struct build b = { .J = J };
    if (!IS_RE(self))
        return js_error(J, JS_TYPE, "that isn't a regular expression");
    b_ch(&b, '/'), b_str(&b, get(J, self, J->name[A_source])), b_ch(&b, '/'), b_str(&b, STR_V(OBJ(self)->u.r.flags));
    return b_done(&b);
}
static jsv as_regex(js *J, jsv v, const char *flags)
{
    jsv s;
    if (IS_RE(v))
        return v;
    TRY(s, v == JS_UNDEF ? js_str(J, "(?:)", -1) : to_str(J, v));
    return regex_new(J, S(s), S(js_str(J, flags, -1)));
}
static int after(struct re *e, struct str *s, int at)   /* past an empty match */
{
    return at + (e->uni && at + 1 < s->len && (s->s[at] & 0xfc00) == 0xd800 ? 2 : 1);
}
FN(s_match)
{
    int32_t cap[CAPS];
    jsv r;
    int at = 0, k;
    TEXT(s);
    TRY(r, as_regex(J, ARG(0), ""));
    struct obj *o = OBJ(r);
    struct re *e = o->u.r.re;
    if (!e->global) {
        k = match_next(J, o, s, cap);
        return k < 0 ? JS_THROWN : k ? match_obj(J, o, s, cap) : JS_NULL;
    }
    struct obj *l = new_array(J, 0);
    while (at <= s->len && (k = re_exec(J, e, s, at, e->sticky, cap)) != 0) {
        if (k < 0)
            return JS_THROWN;
        arr_push(J, l, caught(J, s, cap[0], cap[1]));
        at = cap[1] > cap[0] ? cap[1] : after(e, s, cap[1]);
    }
    put(J, o, J->name[A_lastIndex], js_num(0), P_WRITE);
    return l->u.a.len ? OBJ_V(l) : JS_NULL;
}
FN(s_match_all)
{
    jsv r;
    TEXT(s);
    if (IS_RE(ARG(0))) {
        if (!OBJ(argv[0])->u.r.re->global)
            return js_error(J, JS_TYPE, "matchAll needs the g flag");
        TRY(r, regex_new(J, OBJ(argv[0])->u.r.src, OBJ(argv[0])->u.r.flags));
    } else
        TRY(r, as_regex(J, ARG(0), "g"));
    jsv it = new_iter(J, r, IT_REGEX);
    OBJ(it)->u.i.next = STR_V(s), OBJ(it)->u.i.last = JS_TRUE;
    return it;
}
FN(s_search)
{
    int32_t cap[CAPS];
    jsv r;
    TEXT(s);
    TRY(r, as_regex(J, ARG(0), ""));
    int k = re_exec(J, OBJ(r)->u.r.re, s, 0, false, cap);
    return k < 0 ? JS_THROWN : js_num(k ? cap[0] : -1);
}
/* What goes in a match's place: a function's answer, or text with $1 in it. */
static bool put_in(struct build *b, jsv with, struct str *s, struct obj *rx, const int32_t *cap, int groups)
{
    js *J = b->J;
    bool named = rx && own(rx, J->name[A_groups]);
    if (js_is_fn(with)) {
        struct obj *a = new_array(J, (uint32_t)groups + 4);
        for (int i = 0; i <= groups; i++)
            arr_push(J, a, caught(J, s, cap[i * 2], cap[i * 2 + 1]));
        arr_push(J, a, js_num(cap[0])), arr_push(J, a, STR_V(s));
        if (named)
            arr_push(J, a, get(J, match_obj(J, rx, s, cap), J->name[A_groups]));
        jsv r = js_call(J, with, JS_UNDEF, (int)a->u.a.len, a->u.a.at);
        if (r == JS_THROWN || (r = to_str(J, r)) == JS_THROWN)
            return false;
        b_str(b, r);
        return true;
    }
    struct str *w = S(with);
    for (int i = 0; i < w->len; i++) {
        uint32_t c = w->s[i], d = i + 1 < w->len ? w->s[i + 1] : 0;
        if (c != '$' || !d) {
            b_ch(b, c);
            continue;
        }
        if (d == '$')
            b_ch(b, '$'), i++;
        else if (d == '&')
            b_add(b, s->s + cap[0], cap[1] - cap[0]), i++;
        else if (d == '`')
            b_add(b, s->s, cap[0]), i++;
        else if (d == '\'')
            b_add(b, s->s + cap[1], s->len - cap[1]), i++;
        else if (d >= '0' && d <= '9') {
            int g = (int)d - '0', n = 1;
            if (i + 2 < w->len && w->s[i + 2] >= '0' && w->s[i + 2] <= '9' && g * 10 + w->s[i + 2] - '0' <= groups)
                g = g * 10 + w->s[i + 2] - '0', n = 2;
            if (g < 1 || g > groups) {
                b_ch(b, '$');
                continue;
            }
            if (cap[g * 2] >= 0)
                b_add(b, s->s + cap[g * 2], cap[g * 2 + 1] - cap[g * 2]);
            i += n;
        } else if (d == '<' && named) {
            int e = i + 2;
            while (e < w->len && w->s[e] != '>')
                e++;
            jsv g = get(J, get(J, match_obj(J, rx, s, cap), J->name[A_groups]), atom16(J, w->s + i + 2, e - i - 2, NULL));
            if (IS_STR(g))
                b_str(b, g);
            i = e;
        } else
            b_ch(b, '$');
    }
    return true;
}
FN(s_replace)                           /* data: 1 every one */
{
    bool all = DATA_OF(J), any = false;
    int32_t cap[CAPS];
    jsv with = ARG(1), tv;
    struct build b = { .J = J };
    TEXT(s);
    bool rx = IS_RE(ARG(0));
    TRY(tv, rx ? argv[0] : to_str(J, ARG(0)));
    if (!js_is_fn(with))
        TRY(with, to_str(J, with));
    struct re *e = rx ? OBJ(tv)->u.r.re : NULL;
    int at = 0, done = 0, k;
    if (rx && all && !e->global)
        return js_error(J, JS_TYPE, "replaceAll needs the g flag");
    if (rx)
        all = e->global;
    if (rx && !all && e->sticky) {
        struct prop *p = own(OBJ(tv), J->name[A_lastIndex]);
        at = p && IS_NUM(p->v) ? whole(NUM(p->v)) : 0;
    }
    while (at <= s->len) {
        if (rx)
            k = re_exec(J, e, s, at, e->sticky, cap);
        else {
            struct str *t = S(tv);
            cap[0] = find16(s, t, at), k = cap[0] >= 0, cap[1] = cap[0] + t->len;
        }
        if (k < 0)
            goto bad;
        if (!k)
            break;
        any = true;
        b_add(&b, s->s + done, cap[0] - done);
        if (!put_in(&b, with, s, rx ? OBJ(tv) : NULL, cap, rx ? e->groups : 0))
            goto bad;
        done = cap[1];
        at = cap[1] > cap[0] ? cap[1] : rx ? after(e, s, cap[1]) : cap[1] + 1;
        if (!all)
            break;
    }
    if (rx && (e->global || e->sticky))
        put(J, OBJ(tv), J->name[A_lastIndex], js_num(e->global ? 0 : done), P_WRITE);
    if (!any)
        return s_v;
    b_add(&b, s->s + done, s->len - done);
    return b_done(&b);
bad:
    mem_free(J, b.s);
    return JS_THROWN;
}
FN(s_split)
{
    int32_t cap[CAPS];
    double max = 4294967295.0;
    jsv sep = ARG(0);
    TEXT(s);
    struct obj *l = new_array(J, 0);
    jsv r = OBJ_V(l);
    if (ARG(1) != JS_UNDEF) {
        TRYD(max, argv[1]);
        max = (uint32_t)js_int32(max);
    }
    if (!max)
        return r;
    if (sep == JS_UNDEF) {
        arr_push(J, l, s_v);
        return r;
    }
    int from = 0, at = 0, k;
    if (IS_RE(sep)) {
        struct re *e = OBJ(sep)->u.r.re;
        if (!s->len) {
            if ((k = re_exec(J, e, s, 0, true, cap)) < 0)
                return JS_THROWN;
            if (!k)
                arr_push(J, l, s_v);
            return r;
        }
        while (at < s->len && l->u.a.len < max && !J->full) {
            if ((k = re_exec(J, e, s, at, false, cap)) < 0)
                return JS_THROWN;
            if (!k || cap[0] >= s->len)
                break;
            if (cap[1] == from) {       /* nothing, right where the last piece ended: look one on */
                at = after(e, s, MIN2(cap[0], s->len));
                continue;
            }
            arr_push(J, l, part(J, s_v, from, cap[0]));
            for (int i = 1; i <= e->groups && l->u.a.len < max; i++)
                arr_push(J, l, caught(J, s, cap[i * 2], cap[i * 2 + 1]));
            from = at = cap[1];
        }
        if (l->u.a.len < max)
            arr_push(J, l, part(J, s_v, from, s->len));
        return r;
    }
    TRY(sep, to_str(J, sep));
    struct str *t = S(sep);
    if (!t->len) {
        for (int i = 0; i < s->len && i < max && !J->full; i++)
            arr_push(J, l, js_str16(J, s->s + i, 1));
        return r;
    }
    while (l->u.a.len < max && (at = find16(s, t, from)) >= 0 && !J->full)
        arr_push(J, l, part(J, s_v, from, at)), from = at + t->len;
    if (l->u.a.len < max)
        arr_push(J, l, part(J, s_v, from, s->len));
    return r;
}
