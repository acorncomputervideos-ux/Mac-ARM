/* Navigator's JavaScript: running it. See js.h. */

#define FRAMES 2400
#define LEFT      JS_ODD(6)             /* thrown by a generator's return(): only finally sees it */
enum { W_END, W_AWAIT, W_YIELD };
struct frame {
    struct code *code;
    struct obj *fn;
    jsv *base, *ret;                    /* its slots; where its result goes */
    struct obj *made, *gen;             /* new: the object; a generator's own */
    jsv newt;
    uint32_t pc;
    int32_t tries;                      /* the innermost try's record, from base; -1 */
    bool is_new, outer;                 /* outer: C called it */
};
struct frame_cell { struct hdr h; struct frame f; uint32_t n; jsv v[]; };
#define FR(J) (&(J)->frames[(J)->nframes - 1])
/* a try's record on the stack, and a finally's way back: no script sees them */
#define REC(pc, up, fin) JS_ODD(1ull << 47 | (uint64_t)(fin) << 46 | (uint64_t)((up) + 1) << 24 | (uint64_t)(pc))
#define BACK(pc)         JS_ODD(1ull << 45 | (uint64_t)(pc))
#define CELL_V(c)        ((uint64_t)JS_T_RAW << 48 | (uint64_t)(uintptr_t)(c))

static void mark_frame(js *J, struct frame *f)
{
    mark_cell(J, f->code), mark_cell(J, f->fn), mark_cell(J, f->made), mark_cell(J, f->gen), mark_v(J, f->newt);
}
static void mark_more(js *J, struct hdr *h)
{
    if (h->kind == C_CODE) {
        struct code *c = (void *)h;
        mark_v(J, c->name), mark_v(J, c->file);
        for (uint32_t i = 0; i < c->nk; i++)
            mark_v(J, c->k[i]), mark_raw(J, c->k[i]);
    } else if (h->kind == C_FRAME) {
        struct frame_cell *f = (void *)h;
        mark_frame(J, &f->f);
        for (uint32_t i = 0; i < f->n; i++)
            mark_v(J, f->v[i]), mark_raw(J, f->v[i]);
    } else if (h->kind == C_OBJ && h->sub == O_FUNC) {
        struct obj *o = (void *)h;
        mark_cell(J, o->u.f.code), mark_cell(J, o->u.f.home), mark_cell(J, o->u.f.fields);
        for (uint32_t i = 0; o->u.f.cells && i < o->u.f.code->nup; i++)
            mark_cell(J, o->u.f.cells[i]);
    }
}
static void mark_roots(js *J)
{
    for (uint32_t i = 0; i < J->nframes; i++)
        mark_frame(J, &J->frames[i]);
    mark_v(J, J->newt), mark_cell(J, J->callee);
}

static bool to_d(js *J, jsv v, double *d);
static jsv call_it(js *J, jsv fn, jsv self, int argc, jsv *argv);
static jsv n_settle(js *J, jsv self, int argc, jsv *argv);
static bool copy_props(js *J, struct obj *to, jsv from, struct obj *but);
#define MIN2(a, b) ((a) < (b) ? (a) : (b))
static double js_round_even(double d)
{
    double f = js_floor(d), r = d - f;
    return r < 0.5 || (r == 0.5 && js_mod(f, 2) == 0) ? f : f + 1;
}

/* ---- errors ---- */
static int line_at(const struct code *c, uint32_t pc)
{
    uint32_t l = 0;
    for (uint32_t i = 0; i < c->nlines && c->lines[i].at <= pc; i++)
        l = c->lines[i].line;
    return (int)l;
}
static void b_num(struct build *b, int n)
{
    char t[40];
    int k = js_num_text(n, t);
    for (int i = 0; i < k; i++)
        b_ch(b, (uint8_t)t[i]);
}
static jsv get(js *J, jsv v, jsv key);
static jsv to_str(js *J, jsv v);
static jsv trace(js *J, jsv head)       /* head, and where it happened */
{
    struct build b = { .J = J };
    b_str(&b, head);
    for (uint32_t i = J->nframes, n = 0; i && n < 8; i--) {
        struct frame *f = &J->frames[i - 1];
        if (str_is(J, f->code->file, "live"))
            continue;                   /* (our own part of the page: no news to its author) */
        n++;
        b_ascii(&b, "\n    at ");
        if (IS_STR(f->code->name) && len_of(f->code->name))
            b_str(&b, f->code->name), b_ch(&b, ' ');
        b_ch(&b, '('), b_str(&b, f->code->file), b_ch(&b, ':'), b_num(&b, line_at(f->code, f->pc ? f->pc - 1 : 0)), b_ch(&b, ')');
    }
    return b_done(&b);
}
static const char *const err_names[] = { "Error", "TypeError", "RangeError", "ReferenceError", "SyntaxError", "URIError", "EvalError", "AggregateError" };
static jsv make_error(js *J, struct obj *proto, int kind, jsv msg)
{
    struct obj *o = new_obj(J, O_ERROR, proto);
    jsv e = OBJ_V(o);
    if (o->h.sub != O_ERROR)
        return J->name[A_empty];        /* no memory even for that */
    o->u.p.v = JS_UNDEF;
    struct build b = { .J = J };
    b_ascii(&b, err_names[kind]);
    if (msg != JS_UNDEF) {
        if (len_of(msg))
            b_ascii(&b, ": "), b_str(&b, msg);
        put(J, o, J->name[A_message], msg, P_WRITE | P_CONF);
    }
    put(J, o, J->name[A_stack], trace(J, b_done(&b)), P_WRITE | P_CONF);
    return e;
}
jsv js_error(js *J, enum js_err kind, const char *fmt, ...)     /* %s, %d, and %v: a string */
{
    va_list ap;
    struct build b = { .J = J };
    va_start(ap, fmt);
    for (; *fmt; fmt++) {
        if (*fmt != '%') {
            b_ch(&b, (uint8_t)*fmt);
            continue;
        }
        fmt++;
        if (*fmt == 's') {
            const char *s = va_arg(ap, const char *);
            uint32_t c;
            for (int n = (int)strlen(s), i = 0; i < n;)
                i += utf8_next(s + i, n - i, &c), b_cp(&b, c);
        } else if (*fmt == 'd')
            b_num(&b, va_arg(ap, int));
        else {
            jsv v = va_arg(ap, jsv);
            struct str *s = IS_STR(v) ? S(v) : IS_SYM(v) && IS_STR(((struct sym *)PTR(v))->words) ? S(((struct sym *)PTR(v))->words) : NULL;
            if (s)
                b_add(&b, s->s, s->len > 80 ? 80 : s->len);
        }
    }
    va_end(ap);
    jsv m = b_done(&b);
    return js_throw(J, make_error(J, J->proto[PR_err0 + kind], kind, IS_STR(m) ? m : J->name[A_empty]));
}
jsv js_take_error(js *J) { jsv v = J->thrown; J->thrown = JS_UNDEF; return v; }

/* ---- what functions have that is only made when looked at ---- */
enum { F_FILLED = 16 };
static void fn_fill(js *J, struct obj *o)
{
    struct code *c = o->u.f.code;
    if (o->h.flags & F_FILLED)
        return;
    o->h.flags |= F_FILLED;
    if (!own(o, J->name[A_length]))
        add(J, o, J->name[A_length], js_num(c->nparams), P_CONF);
    if (!own(o, J->name[A_name]))
        add(J, o, J->name[A_name], c->name, P_CONF);
    if (((!c->arrow && !c->method && !c->async) || c->gen) && !own(o, J->name[A_prototype])) {
        struct obj *p = new_obj(J, O_PLAIN, J->proto[c->gen ? c->async ? PR_asyncgen : PR_generator : PR_object]);
        if (!c->gen)
            add(J, p, J->name[A_constructor], OBJ_V(o), P_WRITE | P_CONF);
        add(J, o, J->name[A_prototype], OBJ_V(p), P_WRITE);
    }
}

static uint32_t idx_of(jsv key) { uint32_t a = IS_STR(key) ? ((struct str *)PTR(key))->atom : 0; return a > 1 ? a - 2 : UINT32_MAX; }
static const uint8_t ty_size[] = { 1, 1, 1, 2, 2, 4, 4, 4, 8 };         /* Int8, Uint8, Clamped, Int16, Uint16, Int32, Uint32, Float32, Float64 */
static uint8_t *ty_at(struct obj *o) { return o->u.y.buf ? o->u.y.buf->u.y.at + o->u.y.off : o->u.y.at; }
static jsv ty_get(struct obj *o, uint32_t i)
{
    union { int16_t s; uint16_t us; int32_t i; uint32_t u; float f; double d; } x;
    uint8_t *p = ty_at(o) + (size_t)i * ty_size[o->u.y.type];
    memcpy(&x, p, ty_size[o->u.y.type]);
    switch (o->u.y.type) {
    case 0: return js_num((int8_t)*p);
    case 1: case 2: return js_num(*p);
    case 3: return js_num(x.s);
    case 4: return js_num(x.us);
    case 5: return js_num(x.i);
    case 6: return js_num(x.u);
    case 7: return js_num((double)x.f);
    }
    return js_num(x.d);
}
static void ty_set(struct obj *o, uint32_t i, double d)
{
    union { int32_t i; float f; double d; } x;
    uint8_t t = o->u.y.type;
    if (t == 2)
        x.i = d != d || d < 0 ? 0 : d > 255 ? 255 : (int)js_round_even(d);
    else if (t == 7)
        x.f = (float)d;
    else if (t == 8)
        x.d = d;
    else
        x.i = js_int32(d);
    memcpy(ty_at(o) + (size_t)i * ty_size[t], &x, ty_size[t]);
}
#define IS_TY(o) ((o)->h.sub == O_BYTES && (o)->u.y.buf)

/* What an object itself has: 0 nothing, 1 a value, 2 a pair of functions, -1 thrown. */
static jsv proxy_trap(js *J, struct obj *o, int name)
{
    if (!IS_OBJ(o->u.x.handler))
        return js_error(J, JS_TYPE, "the proxy is revoked");
    return get(J, o->u.x.handler, J->name[name]);
}
static int own_get(js *J, struct obj *o, jsv key, jsv *v, int *flags)
{
    uint32_t i;
    *flags = P_ALL;
    switch (o->h.sub) {
    case O_ARRAY: case O_ARGS:
        if ((i = idx_of(key)) != UINT32_MAX) {
            if (i < o->u.a.len && o->u.a.at[i] != JS_HOLE) {
                *v = o->u.a.at[i], *flags = o->h.flags & F_FROZEN ? P_ENUM : P_ALL;
                return 1;
            }
            return 0;
        }
        if (key == J->name[A_length]) {
            *v = js_num(o->u.a.len), *flags = o->h.flags & F_FROZEN ? 0 : P_WRITE;
            return 1;
        }
        if (o->h.sub == O_ARGS && key == SYM_V(J->well[S_iterator])) {
            struct prop *p = own(J->proto[PR_array], key);
            *v = p ? p->v : JS_UNDEF, *flags = P_WRITE | P_CONF;
            return 1;
        }
        break;
    case O_STRING: {
        struct str *s = S(o->u.p.v);
        if ((i = idx_of(key)) < (uint32_t)s->len) {
            *v = js_str16(J, s->s + i, 1), *flags = P_ENUM;
            return 1;
        }
        if (key == J->name[A_length]) {
            *v = js_num(s->len), *flags = 0;
            return 1;
        }
        break;
    }
    case O_FUNC:
        if (!(o->h.flags & F_FILLED) && (key == J->name[A_prototype] || key == J->name[A_name] || key == J->name[A_length]))
            fn_fill(J, o);
        break;
    case O_BYTES:
        if (o->u.y.buf && (i = idx_of(key)) != UINT32_MAX) {
            if (i >= o->u.y.len)
                return 0;
            *v = ty_get(o, i);
            return 1;
        }
        break;
    case O_HOST:
        if (o->kind < KINDS && J->mget[o->kind]) {
            jsv x = JS_UNDEF;
            if (J->mget[o->kind](J, OBJ_V(o), key, &x)) {
                *v = x;
                return x == JS_THROWN ? -1 : 1;
            }
        }
        break;
    case O_PROXY: {
        jsv t;
        if (!IS_OBJ(o->u.x.target))
            return 0;
        if ((t = proxy_trap(J, o, A_getOwnPropertyDescriptor)) == JS_THROWN)
            return -1;
        if (js_is_fn(t)) {
            jsv d = js_call(J, t, o->u.x.handler, 2, (jsv[]){ o->u.x.target, key });
            if (d == JS_THROWN)
                return -1;
            if (!IS_OBJ(d))
                return 0;
            *v = get(J, d, J->name[A_value]);
            *flags = (js_to_bool(get(J, d, J->name[A_writable])) ? P_WRITE : 0) | (js_to_bool(get(J, d, J->name[A_enumerable])) ? P_ENUM : 0) | (js_to_bool(get(J, d, J->name[A_configurable])) ? P_CONF : 0);
            return *v == JS_THROWN ? -1 : 1;
        }
        return own_get(J, OBJ(o->u.x.target), key, v, flags);
    }
    }
    struct prop *p = own(o, key);
    if (!p)
        return 0;
    *v = p->v, *flags = (int)p->flags;
    return p->flags & P_ACCESS ? 2 : 1;
}

static struct obj *proto_of(js *J, jsv v)
{
    if (IS_OBJ(v))
        return OBJ(v);
    if (IS_STR(v))
        return J->proto[PR_string];
    if (IS_NUM(v))
        return J->proto[PR_number];
    if (v == JS_TRUE || v == JS_FALSE)
        return J->proto[PR_boolean];
    return IS_SYM(v) ? J->proto[PR_symbol] : NULL;
}
static jsv get_from(js *J, struct obj *o, jsv key, jsv self)
{
    jsv v;
    int fl, steps = 0;
    for (; o; o = o->proto) {
        if (o->h.sub == O_PROXY) {
            jsv t = proxy_trap(J, o, A_get);
            if (t == JS_THROWN || deep(J) || ++steps > 1000)
                return t == JS_THROWN ? t : js_error(J, JS_RANGE, "too much recursion");
            if (js_is_fn(t))
                return js_call(J, t, o->u.x.handler, 3, (jsv[]){ o->u.x.target, key, self });
            return get_from(J, OBJ(o->u.x.target), key, self);
        }
        if (o->h.sub == O_PLAIN) {
            struct prop *p = own(o, key);
            if (!p)
                continue;
            if (!(p->flags & P_ACCESS))
                return p->v;
            v = p->v;
        } else {
            int r = own_get(J, o, key, &v, &fl);
            if (!r)
                continue;
            if (r == 1)
                return v;
            if (r < 0)
                return JS_THROWN;
        }
        v = PTR(v) ? ((struct access *)PTR(v))->get : JS_UNDEF;
        return v == JS_UNDEF ? v : js_call(J, v, self, 0, NULL);
    }
    return JS_UNDEF;
}
static jsv get(js *J, jsv v, jsv key)
{
    if (IS_STR(v)) {
        if (key == J->name[A_length])
            return js_num(len_of(v));
        uint32_t i = idx_of(key);
        if (i < (uint32_t)len_of(v))
            return js_str16(J, S(v)->s + i, 1);
    }
    struct obj *o = proto_of(J, v);
    if (!o)
        return js_error(J, JS_TYPE, "can't read '%v' of %s", key, v == JS_NULL ? "null" : "undefined");
    return get_from(J, o, key, v);
}
static int has(js *J, struct obj *o, jsv key)           /* -1 thrown */
{
    jsv v;
    int fl;
    for (; o; o = o->proto) {
        if (o->h.sub == O_PROXY) {
            jsv t = proxy_trap(J, o, A_has);
            if (t == JS_THROWN)
                return -1;
            if (!js_is_fn(t))
                return deep(J) ? 0 : has(J, OBJ(o->u.x.target), key);
            jsv r = js_call(J, t, o->u.x.handler, 2, (jsv[]){ o->u.x.target, key });
            return r == JS_THROWN ? -1 : js_to_bool(r);
        }
        int r = own_get(J, o, key, &v, &fl);
        if (r)
            return r < 0 ? -1 : 1;
    }
    return 0;
}

/* Give a property a value: 1 done, 0 refused, -1 thrown. */
static int set_on(js *J, struct obj *o, jsv key, jsv v, jsv self)
{
    struct obj *me = IS_OBJ(self) ? OBJ(self) : NULL;
    uint32_t i;
    for (struct obj *q = o; q; q = q->proto) {
        struct prop *p;
        switch (q->h.sub) {
        case O_PROXY: {
            jsv t = proxy_trap(J, q, A_set);
            if (t == JS_THROWN || deep(J))
                return -1;
            if (!js_is_fn(t))
                return set_on(J, OBJ(q->u.x.target), key, v, self == OBJ_V(q) ? q->u.x.target : self);
            jsv r = js_call(J, t, q->u.x.handler, 4, (jsv[]){ q->u.x.target, key, v, self });
            return r == JS_THROWN ? -1 : js_to_bool(r);
        }
        case O_ARRAY: case O_ARGS:
            if (q != me)
                break;
            if ((i = idx_of(key)) != UINT32_MAX) {
                if (q->h.flags & F_FROZEN || (i >= q->u.a.len && q->h.flags & F_FIXED))
                    return 0;
                if (i >= q->u.a.len && ((i > q->u.a.len + 2000000 && i > 2000000) || !arr_len(J, q, i + 1))) {
                    no_room(J);
                    return -1;
                }
                q->u.a.at[i] = v;
                return 1;
            }
            if (key == J->name[A_length]) {
                double d;
                if (!to_d(J, v, &d))
                    return -1;
                if (d < 0 || d > 4294967295.0 || d != js_floor(d)) {
                    js_error(J, JS_RANGE, "an array can't have that length");
                    return -1;
                }
                if (q->h.flags & F_FROZEN)
                    return 0;
                if (d > 1 << 26 || !arr_len(J, q, (uint32_t)d)) {
                    no_room(J);
                    return -1;
                }
                return 1;
            }
            break;
        case O_STRING: if (key == J->name[A_length]) return 0; break;
        case O_FUNC: if (q->h.flags & F_FILLED || (key != J->name[A_prototype] && key != J->name[A_name] && key != J->name[A_length])) break; fn_fill(J, q); break;
        case O_BYTES:
            if (q->u.y.buf && (i = idx_of(key)) != UINT32_MAX) {
                double d;
                if (!to_d(J, v, &d))
                    return -1;
                if (i < q->u.y.len)
                    ty_set(q, i, d);
                return 1;
            }
            break;
        case O_HOST:
            if (q == me && q->kind < KINDS && J->mset[q->kind]) {
                J->thrown = JS_HOLE;
                if (J->mset[q->kind](J, OBJ_V(q), key, v))
                    return J->thrown == JS_HOLE ? 1 : -1;
            }
            break;
        }
        if (!(p = own(q, key)))
            continue;
        if (p->flags & P_ACCESS) {
            jsv f = ((struct access *)PTR(p->v))->set;
            if (!js_is_fn(f))
                return 0;
            return js_call(J, f, self, 1, &v) == JS_THROWN ? -1 : 1;
        }
        if (!(p->flags & P_WRITE))
            return 0;
        if (q == me) {
            p->v = v;
            return 1;
        }
        break;
    }
    if (!me)
        return 0;
    if (me->h.sub == O_PROXY)           /* a set trap passing it on to the proxy it was set on */
        return deep(J) || !IS_OBJ(me->u.x.target) ? -1 : set_on(J, OBJ(me->u.x.target), key, v, me->u.x.target);
    struct prop *p = own(me, key);
    if (p && !(p->flags & P_ACCESS)) {
        p->v = v;
        return 1;
    }
    if (me->h.flags & F_FIXED)
        return 0;
    if (!add(J, me, key, v, P_ALL)) {
        no_room(J);
        return -1;
    }
    return 1;
}
static bool set(js *J, jsv o, jsv key, jsv v, bool strict)      /* false: thrown */
{
    struct obj *p = proto_of(J, o);
    if (!p) {
        js_error(J, JS_TYPE, "can't set '%v' of %s", key, o == JS_NULL ? "null" : "undefined");
        return false;
    }
    int r = set_on(J, p, key, v, o);
    if (!r && strict) {
        js_error(J, JS_TYPE, "'%v' can't be changed", key);
        return false;
    }
    return r >= 0;
}
/* Put a property there whatever its prototypes say. */
static bool define(js *J, struct obj *o, jsv key, jsv v, int flags)
{
    uint32_t i = idx_of(key);
    if (o->h.sub == O_PROXY && IS_OBJ(o->u.x.target))
        return define(J, OBJ(o->u.x.target), key, v, flags);
    if ((o->h.sub == O_ARRAY || o->h.sub == O_ARGS) && i != UINT32_MAX && !(flags & P_ACCESS))
        return set_on(J, o, key, v, OBJ_V(o)) > 0;
    if (o->h.sub == O_FUNC)
        fn_fill(J, o);
    if (o->h.sub == O_HOST && !(flags & P_ACCESS) && o->kind < KINDS && J->mset[o->kind] && J->mset[o->kind](J, OBJ_V(o), key, v))
        return true;
    put(J, o, key, v, flags);
    return !J->full;
}
static int del(js *J, struct obj *o, jsv key)           /* 1, 0 refused, -1 thrown */
{
    uint32_t i = idx_of(key);
    if (o->h.sub == O_PROXY) {
        jsv t = proxy_trap(J, o, A_deleteProperty);
        if (t == JS_THROWN)
            return -1;
        if (!js_is_fn(t))
            return deep(J) ? 0 : del(J, OBJ(o->u.x.target), key);
        jsv r = js_call(J, t, o->u.x.handler, 2, (jsv[]){ o->u.x.target, key });
        return r == JS_THROWN ? -1 : js_to_bool(r);
    }
    if ((o->h.sub == O_ARRAY || o->h.sub == O_ARGS) && i != UINT32_MAX) {
        if (o->h.flags & F_FROZEN)
            return 0;
        if (i < o->u.a.len)
            o->u.a.at[i] = JS_HOLE;
        return 1;
    }
    if (o->h.sub == O_FUNC)
        fn_fill(J, o);
    if (o->h.sub == O_HOST && o->kind < KINDS && J->mset[o->kind] && J->mset[o->kind](J, OBJ_V(o), key, JS_HOLE))
        return 1;                       /* (to a magic object, a gap is "take it out") */
    struct prop *p = own(o, key);
    return !p || take_out(J, o, p);
}

/* ---- from one kind of value to another ---- */
bool js_to_bool(jsv v)
{
    if (IS_NUM(v)) {
        double d = NUM(v);
        return d == d && d != 0;
    }
    return IS_STR(v) ? len_of(v) > 0 : IS_OBJ(v) || IS_SYM(v) || v == JS_TRUE;
}
static jsv to_prim(js *J, jsv v, int hint)              /* 0 either, 1 a number, 2 a string */
{
    if (!IS_OBJ(v))
        return v;
    jsv f = get(J, v, SYM_V(J->well[S_toPrimitive])), r;
    if (f == JS_THROWN)
        return f;
    if (!IS_NIL(f)) {
        jsv h = J->name[hint == 1 ? A_number : hint ? A_string : A_default];
        r = js_call(J, f, v, 1, &h);
        return IS_OBJ(r) ? js_error(J, JS_TYPE, "an object can't be made a plain value") : r;
    }
    if (!hint && SUB(v) == O_DATE)
        hint = 2;
    for (int i = 0; i < 2; i++) {
        f = get(J, v, J->name[(hint == 2) ^ i ? A_toString : A_valueOf]);
        if (f == JS_THROWN)
            return f;
        if (js_is_fn(f)) {
            r = js_call(J, f, v, 0, NULL);
            if (!IS_OBJ(r))
                return r;
        }
    }
    return js_error(J, JS_TYPE, "an object can't be made a plain value");
}
static bool to_d(js *J, jsv v, double *d)               /* false: thrown */
{
    if (IS_NUM(v)) {
        *d = NUM(v);
        return true;
    }
    if (IS_OBJ(v) && (v = to_prim(J, v, 1)) == JS_THROWN)
        return false;
    if (IS_NUM(v))
        *d = NUM(v);
    else if (IS_STR(v))
        *d = str_num(J, v);
    else if (IS_SYM(v)) {
        js_error(J, JS_TYPE, "a symbol can't be a number");
        return false;
    } else
        *d = v == JS_UNDEF ? __builtin_nan("") : v == JS_TRUE;
    return true;
}
double js_to_num(js *J, jsv v)
{
    double d;
    if (!to_d(J, v, &d))
        J->thrown = JS_UNDEF, d = __builtin_nan("");
    return d;
}
static int whole(double d) { return d != d ? 0 : d > 2147483647.0 ? 2147483647 : d < -2147483648.0 ? -2147483647 - 1 : (int)d; }
int js_to_int(js *J, jsv v) { return whole(js_to_num(J, v)); }
static jsv to_str(js *J, jsv v)
{
    if (IS_STR(v))
        return v;
    if (IS_OBJ(v) && (v = to_prim(J, v, 2)) == JS_THROWN)
        return v;
    if (IS_STR(v))
        return v;
    if (IS_NUM(v))
        return num_str(J, NUM(v));
    if (IS_SYM(v))
        return js_error(J, JS_TYPE, "a symbol can't be a string");
    return J->name[v == JS_NULL ? A_null : v == JS_TRUE ? A_true : v == JS_FALSE ? A_false : A_undefined];
}
jsv js_to_str(js *J, jsv v) { return to_str(J, v); }
int js_text(js *J, jsv v, char *out, int cap)
{
    int n = 0, i = 0;
    jsv s = IS_SYM(v) ? J->name[A_symbol] : to_str(J, v);
    if (s == JS_THROWN)
        J->thrown = JS_UNDEF, s = J->name[A_empty];
    struct str *t = S(s);
    while (i < t->len) {
        char c[4];
        int k = put8(c, next16(t->s, t->len, &i));
        if (n + k >= cap)
            break;
        memcpy(out + n, c, (size_t)k), n += k;
    }
    if (cap > 0)
        out[n] = 0;
    return n;
}
static jsv to_key(js *J, jsv v)         /* an atom or a symbol */
{
    if (IS_OBJ(v) && (v = to_prim(J, v, 2)) == JS_THROWN)
        return v;
    if (IS_SYM(v))
        return v;
    if (IS_NUM(v)) {
        double d = NUM(v);
        if (d >= 0 && d < 1e9 && d == (double)(uint32_t)d) {
            uint16_t t[12];
            int n = 12;
            uint32_t u = (uint32_t)d;
            do
                t[--n] = (uint16_t)('0' + u % 10);
            while (u /= 10);
            return atom16(J, t + n, 12 - n, NULL);
        }
    }
    v = to_str(J, v);
    return v == JS_THROWN ? v : atom_of(J, v);
}
static jsv get_i(js *J, jsv o, jsv i)   /* o[i] */
{
    if (IS_NUM(i) && IS_OBJ(o)) {
        struct obj *p = OBJ(o);
        double d = NUM(i);
        uint32_t u = (uint32_t)d;
        if (d >= 0 && d == (double)u) {
            if ((p->h.sub == O_ARRAY || p->h.sub == O_ARGS) && u < p->u.a.len && p->u.a.at[u] != JS_HOLE)
                return p->u.a.at[u];
            if (IS_TY(p))
                return u < p->u.y.len ? ty_get(p, u) : JS_UNDEF;
        }
    } else if (IS_NUM(i) && IS_STR(o)) {
        double d = NUM(i);
        if (d >= 0 && d < len_of(o) && d == (double)(uint32_t)d)
            return js_str16(J, S(o)->s + (uint32_t)d, 1);
    }
    if (IS_NIL(o)) {
        jsv k = IS_OBJ(i) ? J->name[A_object] : to_key(J, i);
        return js_error(J, JS_TYPE, "can't read '%v' of %s", k, o == JS_NULL ? "null" : "undefined");
    }
    jsv k = to_key(J, i);
    return k == JS_THROWN ? k : get(J, o, k);
}
static bool set_i(js *J, jsv o, jsv i, jsv v, bool strict)
{
    if (IS_NUM(i) && IS_OBJ(o)) {
        struct obj *p = OBJ(o);
        double d = NUM(i);
        uint32_t u = (uint32_t)d;
        if (d >= 0 && d == (double)u && p->h.sub == O_ARRAY && !p->h.flags) {
            if (u < p->u.a.len) {
                p->u.a.at[u] = v;
                return true;
            }
            if (u == p->u.a.len && u < 1u << 26) {
                arr_push(J, p, v);
                if (p->u.a.len > u)
                    return true;
                no_room(J);
                return false;
            }
        }
        if (d >= 0 && d == (double)u && IS_TY(p) && IS_NUM(v)) {
            if (u < p->u.y.len)
                ty_set(p, u, NUM(v));
            return true;
        }
    }
    jsv k = to_key(J, i);
    return k != JS_THROWN && set(J, o, k, v, strict);
}
static jsv to_obj(js *J, jsv v)
{
    if (IS_OBJ(v))
        return v;
    if (IS_NIL(v))
        return js_error(J, JS_TYPE, "%s isn't an object", v == JS_NULL ? "null" : "undefined");
    struct obj *o = new_obj(J, IS_STR(v) ? O_STRING : IS_NUM(v) ? O_NUM : IS_SYM(v) ? O_SYMBOL : O_BOOL, proto_of(J, v));
    o->u.p.v = v;
    return OBJ_V(o);
}

jsv js_get(js *J, jsv o, const char *name)
{
    jsv r = IS_OBJ(o) ? get(J, o, atom(J, name)) : JS_UNDEF;
    return r;
}
bool js_set(js *J, jsv o, const char *name, jsv v) { return set(J, o, atom(J, name), v, false); }
jsv js_global(js *J) { return OBJ_V(J->global); }

/* The names an object has of its own. what: 1 those for..in gives, 2 all strings, 4 symbols too. */
static void sort_idx(jsv *a, uint32_t n)                /* by number: a shell sort */
{
    for (uint32_t g = n / 2; g; g /= 2)
        for (uint32_t i = g; i < n; i++)
            for (uint32_t j = i; j >= g && idx_of(a[j - g]) > idx_of(a[j]); j -= g) {
                jsv t = a[j];
                a[j] = a[j - g], a[j - g] = t;
            }
}
static jsv own_keys(js *J, struct obj *o, int what)     /* an array; or JS_THROWN */
{
    struct obj *r = new_array(J, 0);
    jsv rv = OBJ_V(r);
    if (o->h.sub == O_PROXY) {
        jsv t = proxy_trap(J, o, A_ownKeys);
        if (t == JS_THROWN)
            return t;
        if (js_is_fn(t)) {
            jsv l = js_call(J, t, o->u.x.handler, 1, &o->u.x.target);
            for (int i = 0; i < js_array_len(l); i++) {
                jsv k = js_array_at(l, i), v;
                int fl, h;
                if (IS_SYM(k) ? !(what & 4) : !IS_STR(k))
                    continue;
                if (IS_STR(k))
                    k = atom_of(J, k);
                if (what & 1 && ((h = own_get(J, o, k, &v, &fl)) <= 0 || !(fl & P_ENUM)))
                    continue;
                arr_push(J, r, k);
            }
            return l == JS_THROWN ? l : rv;
        }
        return deep(J) ? rv : own_keys(J, OBJ(o->u.x.target), what);
    }
    if (what & 3) {
        uint32_t n = o->h.sub == O_ARRAY || o->h.sub == O_ARGS ? o->u.a.len : o->h.sub == O_STRING ? (uint32_t)len_of(o->u.p.v) : IS_TY(o) ? o->u.y.len : 0;
        for (uint32_t i = 0; i < n; i++)
            if ((o->h.sub != O_ARRAY && o->h.sub != O_ARGS) || o->u.a.at[i] != JS_HOLE)
                arr_push(J, r, to_key(J, js_num(i)));
        if (what & 2 && (o->h.sub == O_ARRAY || o->h.sub == O_STRING || o->h.sub == O_ARGS))
            arr_push(J, r, J->name[A_length]);
        if (o->h.sub == O_FUNC && what & 2)
            fn_fill(J, o);
        if (o->h.sub == O_HOST && o->kind < KINDS && J->mget[o->kind]) {        /* asked with a gap for a name, it may list them */
            jsv l = JS_UNDEF;
            if (J->mget[o->kind](J, OBJ_V(o), JS_HOLE, &l))
                for (int i = 0; i < js_array_len(l); i++)
                    arr_push(J, r, atom_of(J, js_array_at(l, i)));
        }
        uint32_t from = r->u.a.len;
        for (uint32_t i = 0; i < o->nprops; i++)
            if (idx_of(o->props[i].key) != UINT32_MAX && (what & 2 || o->props[i].flags & P_ENUM))
                arr_push(J, r, o->props[i].key);
        if (r->u.a.len > from + 1)
            sort_idx(r->u.a.at + from, r->u.a.len - from);
        for (uint32_t i = 0; i < o->nprops; i++)
            if (IS_STR(o->props[i].key) && idx_of(o->props[i].key) == UINT32_MAX && (what & 2 || o->props[i].flags & P_ENUM) && ((struct str *)PTR(o->props[i].key))->s[0] != '#')
                arr_push(J, r, o->props[i].key);
    }
    if (what & 4)
        for (uint32_t i = 0; i < o->nprops; i++)
            if (IS_SYM(o->props[i].key) && (!(what & 1) || o->props[i].flags & P_ENUM))
                arr_push(J, r, o->props[i].key);
    return rv;
}

/* ---- same, equal, less ---- */
static bool same(js *J, jsv a, jsv b)   /* === */
{
    if (IS_NUM(a) && IS_NUM(b))
        return NUM(a) == NUM(b);
    return a == b || (IS_STR(a) && IS_STR(b) && str_eq(J, a, b));
}
static int equal(js *J, jsv a, jsv b)   /* ==; -1 thrown */
{
    for (;;) {
        if (IS_NIL(a) || IS_NIL(b))
            return IS_NIL(a) && IS_NIL(b);
        if (JS_TAG(a) == JS_TAG(b) || (IS_NUM(a) && IS_NUM(b)))
            return same(J, a, b);
        if (IS_OBJ(a) || IS_OBJ(b)) {
            if (IS_OBJ(a))
                a = to_prim(J, a, 0);
            else
                b = to_prim(J, b, 0);
            if (a == JS_THROWN || b == JS_THROWN)
                return -1;
            continue;
        }
        if (IS_SYM(a) || IS_SYM(b))
            return 0;
        double x, y;
        to_d(J, a, &x), to_d(J, b, &y);
        return x == y;
    }
}
static int less(js *J, jsv a, jsv b, int op)            /* -1 thrown */
{
    double x, y;
    if ((IS_OBJ(a) && (a = to_prim(J, a, 1)) == JS_THROWN) || (IS_OBJ(b) && (b = to_prim(J, b, 1)) == JS_THROWN))
        return -1;
    if (IS_STR(a) && IS_STR(b)) {
        int c = str_cmp(J, a, b);
        return op == I_LT ? c < 0 : op == I_GT ? c > 0 : op == I_LE ? c <= 0 : c >= 0;
    }
    if (!to_d(J, a, &x) || !to_d(J, b, &y))
        return -1;
    return op == I_LT ? x < y : op == I_GT ? x > y : op == I_LE ? x <= y : x >= y;
}
static jsv plus(js *J, jsv a, jsv b)
{
    double x, y;
    if ((IS_OBJ(a) && (a = to_prim(J, a, 0)) == JS_THROWN) || (IS_OBJ(b) && (b = to_prim(J, b, 0)) == JS_THROWN))
        return JS_THROWN;
    if (IS_STR(a) || IS_STR(b)) {
        if ((a = to_str(J, a)) == JS_THROWN || (b = to_str(J, b)) == JS_THROWN)
            return JS_THROWN;
        return join2(J, a, b);
    }
    return to_d(J, a, &x) && to_d(J, b, &y) ? js_num(x + y) : JS_THROWN;
}
static jsv math(js *J, int op, jsv a, jsv b)
{
    double x, y;
    if (!to_d(J, a, &x) || !to_d(J, b, &y))
        return JS_THROWN;
    switch (op) {
    case I_SUB_: return js_num(x - y);
    case I_MUL: return js_num(x * y);
    case I_DIV: return js_num(x / y);
    case I_MOD: return js_num(js_mod(x, y));
    case I_POW: return js_num(js_pow(x, y));
    case I_SHL: return js_num((int32_t)((uint32_t)js_int32(x) << (js_int32(y) & 31)));
    case I_SHR: return js_num(js_int32(x) >> (js_int32(y) & 31));
    case I_USHR: return js_num((uint32_t)js_int32(x) >> (js_int32(y) & 31));
    case I_AND: return js_num(js_int32(x) & js_int32(y));
    case I_OR: return js_num(js_int32(x) | js_int32(y));
    }
    return js_num(js_int32(x) ^ js_int32(y));
}
static int instance(js *J, jsv v, jsv c)
{
    if (!IS_OBJ(c) || (!js_is_fn(c) && SUB(c) != O_PROXY)) {
        js_error(J, JS_TYPE, "what follows instanceof isn't a class");
        return -1;
    }
    jsv f = get(J, c, SYM_V(J->well[S_hasInstance]));
    if (js_is_fn(f)) {
        jsv r = js_call(J, f, c, 1, &v);
        return r == JS_THROWN ? -1 : js_to_bool(r);
    }
    while (SUB(c) == O_BOUND)
        c = OBJ(c)->u.b.fn;
    jsv p = get(J, c, J->name[A_prototype]);
    if (p == JS_THROWN)
        return -1;
    if (IS_OBJ(v) && IS_OBJ(p))
        for (struct obj *o = OBJ(v)->proto; o; o = o->proto)
            if (o == OBJ(p))
                return 1;
    return 0;
}
static jsv type_of(js *J, jsv v)
{
    if (IS_NUM(v))
        return J->name[A_number];
    return J->name[IS_STR(v) ? A_string : IS_SYM(v) ? A_symbol : IS_OBJ(v) ? js_is_fn(v) ? A_function : A_object : v == JS_NULL ? A_object : v == JS_UNDEF ? A_undefined : A_boolean];
}

/* ---- calls ---- */
static bool constructs(jsv f)
{
    if (!js_is_fn(f))
        return false;
    struct obj *o = OBJ(f);
    if (o->h.sub == O_FUNC)
        return o->u.f.code->ctor || (!o->u.f.code->arrow && !o->u.f.code->method && !o->u.f.code->gen && !o->u.f.code->async);
    return o->h.sub == O_BOUND ? constructs(o->u.b.fn) : o->h.sub == O_PROXY ? constructs(o->u.x.target) : o->h.flags & F_CTOR;
}
static bool out_of_time(js *J)
{
    if (J->clock && J->until && J->clock() > J->until) {
        if (!J->halt)
            js_error(J, JS_RANGE, "it took too long");
        return J->halt = true;
    }
    return false;
}

static jsv run(js *J, bool throwing);

/* Make a frame for a function whose arguments are the last argc values on
 * the stack. ret: where its answer goes. */
static bool push_frame(js *J, struct obj *fn, jsv self, jsv newt, int argc, jsv *ret)
{
    struct code *c = fn->u.f.code;
    jsv *base = J->sp - argc;
    if (J->nframes >= FRAMES || base + c->nslots + c->depth + argc + 8 > J->stack_end) {
        js_error(J, JS_RANGE, "too much recursion");
        return false;
    }
    struct obj *args = NULL, *rest = NULL;
    if (c->slot[SL_ARGS] >= 0) {
        args = new_obj(J, O_ARGS, J->proto[PR_object]);
        if (args->h.sub == O_ARGS && arr_len(J, args, (uint32_t)argc) && argc)
            memcpy(args->u.a.at, base, sizeof(jsv) * (size_t)argc);
    }
    if (c->rest >= 0) {
        rest = new_array(J, 0);
        for (int i = c->rest; i < argc; i++)
            arr_push(J, rest, base[i]);
    }
    for (int i = MIN2(argc, c->nargs); i < c->nslots; i++)
        base[i] = JS_UNDEF;
    if (rest)
        base[c->rest] = OBJ_V(rest);
    struct frame *f = &J->frames[J->nframes++];
    *f = (struct frame){ .code = c, .fn = fn, .base = base, .ret = ret, .newt = newt, .tries = -1 };
    if (c->slot[SL_THIS] >= 0)
        base[c->slot[SL_THIS]] = !c->strict && !c->ctor && IS_NIL(self) ? OBJ_V(J->global) : self;
    if (args)
        base[c->slot[SL_ARGS]] = OBJ_V(args);
    if (c->slot[SL_TARGET] >= 0)
        base[c->slot[SL_TARGET]] = newt;
    if (c->slot[SL_FUNC] >= 0)
        base[c->slot[SL_FUNC]] = OBJ_V(fn);
    if (c->slot[SL_HOME] >= 0)
        base[c->slot[SL_HOME]] = fn->u.f.home ? OBJ_V(fn->u.f.home) : JS_UNDEF;
    J->sp = base + c->nslots;
    for (uint32_t i = 0; i < c->ncells; i++) {
        struct cell *q = mem(J, sizeof *q, true);
        if (!q) {
            J->nframes--;
            no_room(J);
            return false;
        }
        q->h.kind = C_CELL, q->v = base[c->cells[i]], base[c->cells[i]] = CELL_V(q);
    }
    return true;
}

static jsv call_native(js *J, struct obj *o, jsv self, int argc, jsv *argv, jsv newt)
{
    if (deep(J))
        return js_error(J, JS_RANGE, "too much recursion");
    J->callee = o, J->newt = newt;
    return o->u.n.f(J, self, argc, argv);
}

static jsv construct(js *J, jsv fv, int argc, jsv *argv, jsv newt);
static bool set_fields(js *J, struct obj *fn, jsv self)
{
    return !fn->u.f.fields || js_call(J, OBJ_V(fn->u.f.fields), self, 0, NULL) != JS_THROWN;
}

static jsv call_it(js *J, jsv fv, jsv self, int argc, jsv *argv)
{
    jsv *was = J->sp;
    if (!js_is_fn(fv))
        return js_error(J, JS_TYPE, "that isn't a function");
    struct obj *o = OBJ(fv);
    if (deep(J))
        return js_error(J, JS_RANGE, "too much recursion");
    switch (o->h.sub) {
    case O_NATIVE: return call_native(J, o, self, argc, argv, JS_UNDEF);
    case O_PROXY: {
        jsv t = proxy_trap(J, o, A_apply), a = js_array(J);
        if (t == JS_THROWN)
            return t;
        if (!js_is_fn(t))
            return call_it(J, o->u.x.target, self, argc, argv);
        for (int i = 0; i < argc; i++)
            js_push(J, a, argv[i]);
        return call_it(J, t, o->u.x.handler, 3, (jsv[]){ o->u.x.target, self, a });
    }
    case O_BOUND: case O_FUNC: break;
    }
    int more_ = o->h.sub == O_BOUND && o->u.b.args ? (int)o->u.b.args->u.a.len : 0;
    if (J->sp + argc + more_ + 16 > J->stack_end)
        return js_error(J, JS_RANGE, "too much recursion");
    *J->sp++ = fv, *J->sp++ = self;
    jsv *a = J->sp;
    for (int i = 0; i < more_; i++)
        *J->sp++ = o->u.b.args->u.a.at[i];
    for (int i = 0; i < argc; i++)
        *J->sp++ = argv[i];
    jsv r;
    if (o->h.sub == O_BOUND)
        r = call_it(J, o->u.b.fn, o->u.b.self, argc + more_, a);
    else if (o->u.f.code->ctor)
        r = js_error(J, JS_TYPE, "a class is made with new");
    else if (!push_frame(J, o, self, JS_UNDEF, argc, NULL))
        r = JS_THROWN;
    else {
        FR(J)->outer = true;
        r = run(J, false);
    }
    J->sp = was;
    return r;
}
static jsv new_proto(js *J, jsv newt, int dflt)         /* newt.prototype */
{
    jsv p = get(J, newt, J->name[A_prototype]);
    return p == JS_THROWN || IS_OBJ(p) ? p : OBJ_V(J->proto[dflt]);
}
static jsv construct(js *J, jsv fv, int argc, jsv *argv, jsv newt)
{
    jsv *was = J->sp, r;
    if (!constructs(fv))
        return js_error(J, JS_TYPE, "that can't be used with new");
    struct obj *o = OBJ(fv);
    if (deep(J) || J->sp + argc + 64 > J->stack_end)
        return js_error(J, JS_RANGE, "too much recursion");
    if (o->h.sub == O_NATIVE) {
        r = call_native(J, o, JS_UNDEF, argc, argv, newt);
        if (newt != fv && IS_OBJ(r)) {
            jsv p = new_proto(J, newt, PR_object);
            if (p == JS_THROWN)
                return p;
            OBJ(r)->proto = OBJ(p);
        }
        return r;
    }
    if (o->h.sub == O_BOUND) {
        jsv a = js_array(J);
        for (uint32_t i = 0; o->u.b.args && i < o->u.b.args->u.a.len; i++)
            js_push(J, a, o->u.b.args->u.a.at[i]);
        for (int i = 0; i < argc; i++)
            js_push(J, a, argv[i]);
        return construct(J, o->u.b.fn, js_array_len(a), OBJ(a)->u.a.at, newt == fv ? o->u.b.fn : newt);
    }
    if (o->h.sub == O_PROXY) {
        jsv t = proxy_trap(J, o, A_construct), a = js_array(J);
        if (t == JS_THROWN)
            return t;
        if (!js_is_fn(t))
            return construct(J, o->u.x.target, argc, argv, newt == fv ? o->u.x.target : newt);
        for (int i = 0; i < argc; i++)
            js_push(J, a, argv[i]);
        return js_call(J, t, o->u.x.handler, 3, (jsv[]){ o->u.x.target, a, newt });
    }
    jsv self = JS_HOLE;
    if (!o->u.f.code->derived) {
        jsv p = new_proto(J, newt, PR_object);
        if (p == JS_THROWN)
            return p;
        self = OBJ_V(new_obj(J, O_PLAIN, OBJ(p)));
        if (!set_fields(J, o, self))
            return JS_THROWN;
    }
    *J->sp++ = fv, *J->sp++ = self;
    for (int i = 0; i < argc; i++)
        *J->sp++ = argv[i];
    if (!push_frame(J, o, self, newt, argc, NULL))
        r = JS_THROWN;
    else {
        FR(J)->outer = FR(J)->is_new = true;
        FR(J)->made = IS_OBJ(self) ? OBJ(self) : NULL;
        r = run(J, false);
    }
    J->sp = was;
    return r;
}

/* From outside: the clock starts, and the C stack's depth is known. */
__attribute__((noinline)) static bool enter_js(js *J, void *here)
{
    if (J->c_base)
        return false;
    J->c_base = here, J->halt = false;
    J->until = J->clock && J->ms ? J->clock() + (uint64_t)J->ms * 1000 : 0;
    return true;
}
static void leave_js(js *J, bool first)
{
    if (first)
        J->c_base = NULL, J->sp = J->stack, J->nframes = 0;
}
jsv js_call(js *J, jsv fn, jsv self, int argc, jsv *argv)
{
    bool first = enter_js(J, (uint8_t *)__builtin_frame_address(0) + 256);
    jsv r = J->halt ? js_throw(J, J->thrown) : call_it(J, fn, self, argc, argv);
    leave_js(J, first);
    return r;
}

/* ---- walking things ---- */
enum { IT_VALUES, IT_KEYS, IT_BOTH, IT_STRING, IT_MAP, IT_MAPK, IT_MAPB, IT_NAMES, IT_OTHER, IT_REGEX, IT_SYNC };
static jsv new_iter(js *J, jsv of, int how)
{
    struct obj *o = new_obj(J, O_ITER, J->proto[PR_arrayiter]);
    o->u.i.of = of, o->u.i.how = (uint8_t)how, o->u.i.next = o->u.i.last = JS_UNDEF;
    return OBJ_V(o);
}
static jsv pair(js *J, jsv a, jsv b)
{
    struct obj *o = new_array(J, 2);
    arr_push(J, o, a), arr_push(J, o, b);
    return OBJ_V(o);
}
static jsv iterate(js *J, jsv v, bool async)            /* something to walk it with, or JS_THROWN */
{
    jsv f = JS_UNDEF, it;
    bool sync = !async;
    if (IS_NIL(v))
        return js_error(J, JS_TYPE, "%s can't be gone through", v == JS_NULL ? "null" : "undefined");
    if (async && (f = get(J, v, SYM_V(J->well[S_asyncIterator]))) == JS_THROWN)
        return f;
    if (IS_NIL(f))
        sync = true, f = get(J, v, SYM_V(J->well[S_iterator]));
    if (f == JS_THROWN)
        return f;
    if (!js_is_fn(f))
        return js_error(J, JS_TYPE, "%v can't be gone through", type_of(J, v));
    it = js_call(J, f, v, 0, NULL);
    if (it == JS_THROWN)
        return it;
    if (!IS_OBJ(it))
        return js_error(J, JS_TYPE, "an iterator isn't an object");
    if (SUB(it) != O_ITER) {
        jsv next = get(J, it, J->name[A_next]);
        if (next == JS_THROWN)
            return next;
        it = new_iter(J, it, IT_OTHER);
        OBJ(it)->u.i.next = next;
    }
    if (async && sync) {                /* plain values, each waited for */
        it = new_iter(J, it, IT_SYNC);
    }
    return it;
}
static int iter_next(js *J, struct obj *o, jsv *v)      /* 1 a value, 0 no more, -1 thrown */
{
    jsv of = o->u.i.of;
    *v = JS_UNDEF;
    if (o->u.i.over)
        return 0;
    switch (o->u.i.how) {
    case IT_VALUES: case IT_KEYS: case IT_BOTH: {
        struct obj *a = OBJ(of);
        uint32_t i = o->u.i.at, n;
        if (a->h.sub == O_ARRAY || a->h.sub == O_ARGS)
            n = a->u.a.len;
        else if (IS_TY(a))
            n = a->u.y.len;
        else {
            double d;
            jsv l = get(J, of, J->name[A_length]);
            if (l == JS_THROWN || !to_d(J, l, &d))
                return -1;
            n = d > 0 ? (uint32_t)whole(d) : 0;
        }
        if (i >= n)
            break;
        o->u.i.at++;
        *v = o->u.i.how == IT_KEYS ? js_num(i) : get_i(J, of, js_num(i));
        if (*v == JS_THROWN)
            return -1;
        if (o->u.i.how == IT_BOTH)
            *v = pair(J, js_num(i), *v);
        return 1;
    }
    case IT_NAMES:
        for (;;) {                      /* for..in: names still there */
            jsv k, x = OBJ(of)->u.a.at[0], dummy;
            int fl;
            if (o->u.i.at + 1 >= OBJ(of)->u.a.len)
                break;
            k = OBJ(of)->u.a.at[++o->u.i.at];
            if (OBJ(x)->h.sub == O_PLAIN && own(OBJ(x), k)) {
                *v = k;
                return 1;
            }
            bool there = false;
            for (struct obj *p = OBJ(x); p && !there; p = p->proto)
                there = p->h.sub == O_PROXY || p->h.sub == O_HOST || own_get(J, p, k, &dummy, &fl) > 0;
            if (there) {
                *v = k;
                return 1;
            }
        }
        break;
    case IT_STRING: {
        struct str *s = S(of);
        int i = (int)o->u.i.at;
        if (i >= s->len)
            break;
        next16(s->s, s->len, &i);
        *v = js_str16(J, s->s + o->u.i.at, i - (int)o->u.i.at);
        o->u.i.at = (uint32_t)i;
        return 1;
    }
    case IT_MAP: case IT_MAPK: case IT_MAPB: {
        struct map *m = OBJ(of)->u.m.m;
        while (o->u.i.at < m->n && !m->e[o->u.i.at].used)
            o->u.i.at++;
        if (o->u.i.at >= m->n)
            break;
        struct entry *e = &m->e[o->u.i.at++];
        *v = o->u.i.how == IT_MAP ? e->v : o->u.i.how == IT_MAPK ? e->k : pair(J, e->k, e->v);
        return 1;
    }
    case IT_REGEX: {                    /* of: the expression; next: the text; last: global? */
        jsv r = js_call(J, get(J, of, J->name[A_exec]), of, 1, &o->u.i.next);
        if (r == JS_THROWN)
            return -1;
        if (r == JS_NULL)
            break;
        if (o->u.i.last != JS_TRUE)
            o->u.i.over = 1;
        else if (!len_of(js_array_at(r, 0)) ) {
            double d = js_to_num(J, get(J, of, J->name[A_lastIndex]));
            set(J, of, J->name[A_lastIndex], js_num(d + 1), false);
        }
        *v = r;
        return 1;
    }
    case IT_SYNC: return iter_next(J, OBJ(of), v);
    case IT_OTHER: {
        jsv r = js_call(J, o->u.i.next, of, 0, NULL), d;
        if (r == JS_THROWN) {
            o->u.i.over = 1;
            return -1;
        }
        if (!IS_OBJ(r)) {
            js_error(J, JS_TYPE, "an iterator's answer isn't an object");
            return -1;
        }
        if ((d = get(J, r, J->name[A_done])) == JS_THROWN || (*v = get(J, r, J->name[A_value])) == JS_THROWN)
            return -1;
        if (!js_to_bool(d))
            return 1;
        o->u.i.last = *v;
        break;
    }
    }
    o->u.i.over = 1;
    return 0;
}
static bool iter_end(js *J, struct obj *o)              /* left early: tell it */
{
    if (o->u.i.how == IT_SYNC)
        o = OBJ(o->u.i.of);
    if (o->u.i.how != IT_OTHER || o->u.i.over)
        return true;
    o->u.i.over = 1;
    jsv f = get(J, o->u.i.of, J->name[A_return]);
    return f != JS_THROWN && (IS_NIL(f) || js_call(J, f, o->u.i.of, 0, NULL) != JS_THROWN);
}
static jsv iter_result(js *J, jsv v, bool done)
{
    struct obj *o = new_obj(J, O_PLAIN, J->proto[PR_object]);
    add(J, o, J->name[A_value], v, P_ALL), add(J, o, J->name[A_done], JS_BOOL(done), P_ALL);
    return OBJ_V(o);
}
static jsv all_names(js *J, jsv v)      /* for..in: the object, then its names and its prototypes' */
{
    struct obj *r = new_array(J, 0), *seen = NULL;
    if (IS_NIL(v)) {
        arr_push(J, r, OBJ_V(r));
        return new_iter(J, OBJ_V(r), IT_NAMES);
    }
    v = to_obj(J, v);
    arr_push(J, r, v);
    struct map *m = NULL;
    for (struct obj *o = OBJ(v); o; o = o->proto) {
        bool plain = o->h.sub == O_PLAIN || o->h.sub == O_FUNC;
        bool any = !plain || !m;
        for (uint32_t i = 0; plain && !any && i < o->nprops; i++)
            any = o->props[i].flags & P_ENUM;
        if (!any)
            continue;
        jsv k = own_keys(J, o, 1);
        if (k == JS_THROWN)
            return k;
        if (o->proto && !m) {           /* only needed if something is inherited */
            bool more_ = false;
            for (struct obj *p = o->proto; p; p = p->proto)
                for (uint32_t i = 0; i < p->nprops; i++)
                    more_ |= (p->props[i].flags & P_ENUM) != 0;
            if (more_ && (m = mem(J, sizeof *m, true)))
                m->h.kind = C_MAP;
        }
        for (uint32_t i = 0; i < OBJ(k)->u.a.len; i++) {
            jsv n = OBJ(k)->u.a.at[i];
            if (m && map_find(J, m, n))
                continue;
            if (m)
                map_put(J, m, n, n);
            arr_push(J, r, n);
        }
        if (!m)
            break;
    }
    (void)seen;
    return new_iter(J, OBJ_V(r), IT_NAMES);
}

/* ---- promises and functions that wait ---- */
static void job(js *J, jsv fn, jsv a, jsv b, jsv c)
{
    if (J->njobs == J->jobs_room) {
        if (J->job_at > J->njobs / 2) {
            memmove(J->jobs, J->jobs + J->job_at, (J->njobs - J->job_at) * sizeof *J->jobs);
            J->njobs -= J->job_at, J->job_at = 0;
        } else {
            uint32_t r = J->jobs_room ? J->jobs_room * 2 : 32;
            if (!grow(J, &J->jobs, J->njobs * sizeof *J->jobs, r * sizeof *J->jobs))
                return;
            J->jobs_room = r;
        }
    }
    J->jobs[J->njobs++] = (struct job){ fn, a, b, c };
}
static struct obj *new_promise(js *J)
{
    struct obj *p = new_obj(J, O_PROMISE, J->proto[PR_promise]);
    p->u.q.v = JS_UNDEF;
    return p;
}
static void settle(js *J, struct obj *p, bool good, jsv v)
{
    if (p->h.sub != O_PROMISE || p->u.q.state)
        return;
    p->u.q.state = good ? 1 : 2, p->u.q.v = v;
    struct obj *l = p->u.q.then;
    p->u.q.then = NULL;
    for (uint32_t i = 0; l && i + 2 < l->u.a.len; i += 3)
        job(J, l->u.a.at[i + !good], v, l->u.a.at[i + 2], JS_BOOL(good));
    if (!good && !p->u.q.seen)
        job(J, JS_UNDEF, OBJ_V(p), JS_UNDEF, JS_NULL);          /* nobody listening? asked again later */
}
static void resolve(js *J, struct obj *p, jsv v)
{
    if (p->h.sub != O_PROMISE || p->u.q.state)
        return;
    if (v == OBJ_V(p)) {
        js_error(J, JS_TYPE, "a promise can't wait for itself");
        settle(J, p, false, js_take_error(J));
        return;
    }
    if (IS_OBJ(v)) {
        jsv f = get(J, v, J->name[A_then]);
        if (f == JS_THROWN) {
            settle(J, p, false, js_take_error(J));
            return;
        }
        if (js_is_fn(f)) {
            job(J, f, v, OBJ_V(p), JS_HOLE);
            return;
        }
    }
    settle(J, p, true, v);
}
static void then(js *J, struct obj *p, jsv good, jsv bad, jsv next)
{
    p->u.q.seen = 1;
    if (p->u.q.state) {
        job(J, p->u.q.state == 1 ? good : bad, p->u.q.v, next, JS_BOOL(p->u.q.state == 1));
        return;
    }
    if (!p->u.q.then)
        p->u.q.then = new_array(J, 0);
    arr_push(J, p->u.q.then, good), arr_push(J, p->u.q.then, bad), arr_push(J, p->u.q.then, next);
}
static struct obj *as_promise(js *J, jsv v)
{
    if (IS_OBJ(v) && SUB(v) == O_PROMISE)
        return OBJ(v);
    struct obj *p = new_promise(J);
    resolve(J, p, v);
    return p;
}
static jsv native_with(js *J, js_native f, int n, jsv d, jsv d2)
{
    struct obj *o = new_native(J, J->name[A_empty], f, n);
    if (o->h.sub == O_NATIVE)
        o->u.n.data = d, o->u.n.data2 = d2;
    return OBJ_V(o);
}

enum { G_NEXT, G_THROW, G_RETURN };
enum { GS_NEW, GS_WAIT, GS_RUN, GS_OVER, GS_HELD };    /* WAIT: at a yield; HELD: at an await */
static jsv resume(js *J, struct obj *g, int how, jsv v)         /* J->why says how it stopped */
{
    struct frame_cell *fc = g->u.g.fr;
    J->why = W_END;
    if (g->u.g.state == GS_RUN)
        return js_error(J, JS_TYPE, "it is running already");
    if (g->u.g.state == GS_NEW && how != G_NEXT)
        g->u.g.state = GS_OVER;
    if (g->u.g.state == GS_OVER)
        return how == G_THROW ? js_throw(J, v) : how == G_RETURN ? v : JS_UNDEF;
    if (deep(J) || J->nframes >= FRAMES || J->sp + fc->n + fc->f.code->depth + 8 > J->stack_end)
        return js_error(J, JS_RANGE, "too much recursion");
    jsv *was = J->sp;
    struct frame *f = &J->frames[J->nframes++];
    *f = fc->f, f->base = J->sp, f->outer = true, f->gen = g;
    memcpy(J->sp, fc->v, sizeof(jsv) * fc->n);
    J->sp += fc->n;
    bool fresh = g->u.g.state == GS_NEW;
    g->u.g.state = GS_RUN;
    g->u.g.fr = NULL;
    if (how == G_NEXT && !fresh)
        *J->sp++ = v;
    else if (how == G_THROW)
        js_throw(J, v);
    else if (how == G_RETURN)
        J->left = v, js_throw(J, LEFT);
    jsv r = run(J, how != G_NEXT);
    J->sp = was;
    if (g->u.g.state == GS_RUN)
        g->u.g.state = GS_OVER, J->why = W_END;
    if (r == JS_THROWN && J->thrown == LEFT) {
        J->thrown = JS_UNDEF;
        return J->left;
    }
    return r;
}
static void async_step(js *J, struct obj *g, int how, jsv v);
static jsv n_async_go(js *J, jsv self, int argc, jsv *argv)     /* what an async function waited for is here */
{
    struct obj *me = J->callee;
    (void)self;
    async_step(J, OBJ(me->u.n.data), me->u.n.data2 == JS_TRUE ? G_NEXT : G_THROW, argc ? argv[0] : JS_UNDEF);
    return JS_UNDEF;
}
/* An async generator's requests wait in a list on it: kind, value, promise. */
static void async_gen_pump(js *J, struct obj *g);
static void async_step(js *J, struct obj *g, int how, jsv v)
{
    jsv r = resume(J, g, how, v);
    if (J->why == W_AWAIT && r != JS_THROWN) {
        struct obj *p = as_promise(J, r);
        then(J, p, native_with(J, n_async_go, 1, OBJ_V(g), JS_TRUE), native_with(J, n_async_go, 1, OBJ_V(g), JS_FALSE), JS_UNDEF);
        return;
    }
    if (g->u.g.async == 1) {
        struct obj *p = OBJ(g->u.g.done);
        if (r == JS_THROWN) {
            if (!J->halt)
                settle(J, p, false, js_take_error(J));
        } else
            resolve(J, p, r);
        return;
    }
    struct obj *q = OBJ(g->u.g.done);
    jsv p = js_array_at(g->u.g.done, 2);
    bool thrown = r == JS_THROWN, more_ = J->why == W_YIELD;
    if (q->u.a.len >= 3)
        memmove(q->u.a.at, q->u.a.at + 3, (q->u.a.len - 3) * sizeof(jsv)), q->u.a.len -= 3;
    if (IS_OBJ(p)) {
        if (thrown)
            settle(J, OBJ(p), false, js_take_error(J));
        else
            resolve(J, OBJ(p), iter_result(J, r, !more_));
    }
    async_gen_pump(J, g);
}
static void async_gen_pump(js *J, struct obj *g)
{
    if (g->u.g.state == GS_RUN || g->u.g.state == GS_HELD || js_array_len(g->u.g.done) < 3 || g->u.g.async != 2)
        return;
    async_step(J, g, whole(NUM(js_array_at(g->u.g.done, 0))), js_array_at(g->u.g.done, 1));
}

bool js_jobs(js *J)
{
    bool first = enter_js(J, (uint8_t *)__builtin_frame_address(0) + 256), any = false;
    while (J->job_at < J->njobs && !J->halt) {
        struct job j = J->jobs[J->job_at++];
        jsv r;
        any = true;
        if (j.c == JS_NULL) {           /* turned down, and nobody minds */
            if (!OBJ(j.a)->u.q.seen) {
                js_throw(J, OBJ(j.a)->u.q.v);
                js_report_error(J);
            }
            continue;
        }
        if (j.c == JS_HOLE) {           /* a thenable: ask it */
            struct obj *p = OBJ(j.b);
            if (IS_OBJ(j.a) && SUB(j.a) == O_PROMISE && OBJ(j.a)->proto == J->proto[PR_promise]) {
                then(J, OBJ(j.a), native_with(J, n_settle, 1, j.b, JS_HOLE), native_with(J, n_settle, 1, j.b, JS_NULL), JS_UNDEF);
                continue;
            }
            r = call_it(J, j.fn, j.a, 2, (jsv[]){ native_with(J, n_settle, 1, j.b, JS_TRUE), native_with(J, n_settle, 1, j.b, JS_FALSE) });
            if (r == JS_THROWN)
                settle(J, p, false, js_take_error(J));
            continue;
        }
        if (js_is_fn(j.fn)) {
            r = call_it(J, j.fn, JS_UNDEF, 1, &j.a);
            if (r == JS_THROWN) {
                if (IS_OBJ(j.b))
                    settle(J, OBJ(j.b), false, js_take_error(J));
                else
                    js_report_error(J);
            } else if (IS_OBJ(j.b))
                resolve(J, OBJ(j.b), r);
        } else if (IS_OBJ(j.b)) {
            if (j.c == JS_TRUE)
                resolve(J, OBJ(j.b), j.a);
            else
                settle(J, OBJ(j.b), false, j.a);
        }
    }
    if (J->halt)
        js_report_error(J);
    if (J->job_at == J->njobs || J->halt)
        J->job_at = J->njobs = 0;
    leave_js(J, first);
    return any;
}
static jsv n_settle(js *J, jsv self, int argc, jsv *argv)       /* resolve and reject; data2 also says "settle it so" */
{
    struct obj *me = J->callee;
    jsv p = me->u.n.data, v = argc ? argv[0] : JS_UNDEF;
    (void)self;
    if (me->u.n.data2 == JS_TRUE)
        resolve(J, OBJ(p), v);
    else
        settle(J, OBJ(p), me->u.n.data2 == JS_HOLE, v);
    return JS_UNDEF;
}
static jsv n_settle_once(js *J, jsv self, int argc, jsv *argv)   /* a new Promise's two: only the first call counts */
{
    struct obj *p = OBJ(J->callee->u.n.data);
    if (p->u.q.told)
        return JS_UNDEF;
    p->u.q.told = 1;
    return n_settle(J, self, argc, argv);
}
static jsv n_no_make(js *J, jsv self, int argc, jsv *argv) { return js_error(J, JS_TYPE, "a page can't make one of those"); }
jsv js_promise(js *J, int *k)
{
    jsv p = OBJ_V(new_promise(J));
    *k = js_keep(J, p);
    return p;
}
void js_settle(js *J, int k, bool good, jsv v)
{
    jsv p = js_kept(J, k);
    js_let_go(J, k);
    if (!IS_OBJ(p))
        return;
    bool first = enter_js(J, (uint8_t *)__builtin_frame_address(0) + 256);
    if (good)
        resolve(J, OBJ(p), v);
    else
        settle(J, OBJ(p), false, v);
    leave_js(J, first);
}

/* ---- the loop ---- */
static bool copy_props(js *J, struct obj *to, jsv from, struct obj *but)       /* false: thrown */
{
    if (IS_NIL(from))
        return true;
    if ((from = to_obj(J, from)) == JS_THROWN)
        return false;
    jsv l = own_keys(J, OBJ(from), 5), v;
    if (l == JS_THROWN)
        return false;
    for (uint32_t i = 0; i < OBJ(l)->u.a.len; i++) {
        jsv key = OBJ(l)->u.a.at[i];
        bool skip = false;
        for (uint32_t j = 0; but && j < but->u.a.len; j++)
            skip |= but->u.a.at[j] == key;
        if (skip)
            continue;
        if ((v = get(J, from, key)) == JS_THROWN || !define(J, to, key, v, P_ALL))
            return false;
    }
    return true;
}
static void not_fn(js *J, struct code *c, uint32_t pc, int n)   /* say which: what put it on the stack */
{
    int d = n + 1;
    jsv name = JS_UNDEF;
    for (uint32_t i = pc - 1; i-- > 0;) {
        uint32_t op = c->ops[i] & 255, arg = c->ops[i] >> 8;
        int out = op_out[op], in = op == I_CALL ? (int)arg + 2 : op == I_NEW ? (int)arg + 1 : op == I_NARRAY ? (int)arg : op_in[op];
        if (d < out) {
            if (op == I_GETM || op == I_GET || op == I_GETG)
                name = c->k[arg];
            break;
        }
        d += in - out;
        if (op >= I_JMP && op <= I_JDEF)
            break;
    }
    if (name == JS_UNDEF)
        js_error(J, JS_TYPE, "something called isn't a function");
    else
        js_error(J, JS_TYPE, "'%v' isn't a function", name);
}

static struct cell *top_cell(js *J, jsv name, bool *konst_)     /* a let, const or class of the page's scripts */
{
    struct cell_table *t = &J->tops;
    if (!t->cap)
        return NULL;
    for (uint32_t k = key_hash(name) & (t->cap - 1); t->key[k]; k = (k + 1) & (t->cap - 1))
        if (STR_V(t->key[k]) == name) {
            if (konst_)
                *konst_ = t->konst[k];
            return t->cell[k];
        }
    return NULL;
}
static bool top_add(js *J, jsv name, bool konst_)
{
    struct cell_table *t = &J->tops;
    if (t->n * 2 >= t->cap) {
        struct cell_table m = { .cap = t->cap ? t->cap * 2 : 64, .n = t->n };
        m.key = mem(J, m.cap * sizeof *m.key, false), m.cell = mem(J, m.cap * sizeof *m.cell, false), m.konst = mem(J, m.cap, false);
        if (!m.key || !m.cell || !m.konst)
            return false;
        for (uint32_t i = 0; i < t->cap; i++)
            if (t->key[i]) {
                uint32_t k = t->key[i]->hash & (m.cap - 1);
                while (m.key[k])
                    k = (k + 1) & (m.cap - 1);
                m.key[k] = t->key[i], m.cell[k] = t->cell[i], m.konst[k] = t->konst[i];
            }
        mem_free(J, t->key), mem_free(J, t->cell), mem_free(J, t->konst);
        *t = m;
    }
    struct cell *c = mem(J, sizeof *c, true);
    if (!c)
        return false;
    c->h.kind = C_CELL, c->v = JS_HOLE;
    uint32_t k = key_hash(name) & (t->cap - 1);
    while (t->key[k])
        k = (k + 1) & (t->cap - 1);
    t->key[k] = PTR(name), t->cell[k] = c, t->konst[k] = konst_, t->n++;
    return true;
}

static jsv make_fn(js *J, struct code *c, struct frame *f)
{
    struct obj *o = new_obj(J, O_FUNC, J->proto[c->async || c->gen ? PR_fn1 + (c->gen ? 1 + c->async : 0) : PR_function]);
    if (o->h.sub != O_FUNC)
        return no_room(J);
    o->u.f.code = c, o->u.f.self = JS_UNDEF;
    if (c->nup) {
        if (!(o->u.f.cells = mem(J, c->nup * sizeof *o->u.f.cells, false)))
            return no_room(J);
        for (uint32_t i = 0; i < c->nup; i++)
            o->u.f.cells[i] = c->up[i].from_up ? f->fn->u.f.cells[c->up[i].at] : PTR(f->base[c->up[i].at]);
    }
    return OBJ_V(o);
}
static void name_fn(js *J, jsv f, jsv key, const char *pre)
{
    if (!IS_OBJ(f) || SUB(f) != O_FUNC || own(OBJ(f), J->name[A_name]))
        return;
    struct build b = { .J = J };
    b_ascii(&b, pre);
    if (IS_SYM(key)) {
        jsv w = ((struct sym *)PTR(key))->words;
        b_ch(&b, '['), b_str(&b, IS_STR(w) ? w : J->name[A_empty]), b_ch(&b, ']');
    } else
        b_str(&b, key);
    add(J, OBJ(f), J->name[A_name], b_done(&b), P_CONF);
}
static jsv make_class(js *J, jsv parent, jsv fv)        /* its prototype */
{
    struct obj *f = OBJ(fv), *pp = J->proto[PR_object];
    if (parent == JS_NULL)
        pp = NULL;
    else if (parent != JS_HOLE) {
        if (!constructs(parent))
            return js_error(J, JS_TYPE, "a class can't extend that");
        jsv p = get(J, parent, J->name[A_prototype]);
        if (p == JS_THROWN)
            return p;
        if (!IS_OBJ(p) && p != JS_NULL)
            return js_error(J, JS_TYPE, "a class can't extend that");
        pp = IS_OBJ(p) ? OBJ(p) : NULL;
        f->proto = OBJ(parent);
    }
    struct obj *p = new_obj(J, O_PLAIN, pp);
    add(J, f, J->name[A_length], js_num(f->u.f.code->nparams), P_CONF);
    add(J, f, J->name[A_prototype], OBJ_V(p), 0);
    add(J, p, J->name[A_constructor], fv, P_WRITE | P_CONF);
    f->u.f.home = p;
    return OBJ_V(p);
}
static void def_half(js *J, struct obj *o, jsv key, jsv f, bool setter, int flags)
{
    struct prop *p = own(o, key);
    struct access *a = p && p->flags & P_ACCESS ? PTR(p->v) : NULL;
    jsv g = setter ? a ? a->get : JS_UNDEF : f, s = setter ? f : a ? a->set : JS_UNDEF;
    define(J, o, key, new_access(J, g, s), P_ACCESS | P_CONF | flags);
}
static jsv regex_new(js *J, struct str *src, struct str *flags);

static bool save_frame(js *J, struct frame *f, struct obj *g, jsv *sp)
{
    uint32_t n = (uint32_t)(sp - f->base);
    struct frame_cell *c = mem(J, sizeof *c + n * sizeof(jsv), true);
    if (!c)
        return false;
    c->h.kind = C_FRAME, c->f = *f, c->n = n, c->f.gen = NULL;
    memcpy(c->v, f->base, n * sizeof(jsv));
    g->u.g.fr = c;
    return true;
}

static jsv run(js *J, bool throwing)
{
    struct frame *f = FR(J);
    struct code *c = f->code;
    const uint32_t *ops = c->ops;
    const jsv *k = c->k;
    jsv *sp = J->sp, *base = f->base;
    uint32_t pc = f->pc;
    jsv a, b, v;
    double x, y;
    int r;
    if (throwing)
        goto thrown;

#define RELOAD() (f = FR(J), c = f->code, ops = c->ops, k = c->k, base = f->base, pc = f->pc, sp = J->sp)
#define SAFE() do { if (J->since > J->next_gc) collect(J); if (!(++J->ticks & 1023) && out_of_time(J)) goto thrown; } while (0)
#define CK(e) do { if ((e) == JS_THROWN) goto thrown; } while (0)
#define CELL(i) ((struct cell *)PTR(base[i]))
    for (;;) {
        uint32_t w = ops[pc++];
        int n = (int)(w >> 8);
        J->sp = sp, f->pc = pc;
        switch ((enum op)(w & 255)) {
        case I_NOP: case I_MANY: break;
        case I_CONST: case I_TMPL: *sp++ = k[n]; break;
        case I_INT: *sp++ = js_num(n); break;
        case I_UNDEF: *sp++ = JS_UNDEF; break;
        case I_NUL: *sp++ = JS_NULL; break;
        case I_TRUE_: *sp++ = JS_TRUE; break;
        case I_FALSE_: *sp++ = JS_FALSE; break;
        case I_HOLE: *sp++ = JS_HOLE; break;

        case I_GETL: *sp++ = base[n]; break;
        case I_GETLC: if ((*sp++ = base[n]) == JS_HOLE) goto early_; break;
        case I_SETL: base[n] = sp[-1]; break;
        case I_SETLC: if (base[n] == JS_HOLE) goto early_; base[n] = sp[-1]; break;
        case I_INITL: base[n] = *--sp; break;
        case I_LET: base[n] = JS_HOLE; break;
        case I_COPY: break;
        case I_GETC: *sp++ = CELL(n)->v; break;
        case I_GETCC: if ((*sp++ = CELL(n)->v) == JS_HOLE) goto early_; break;
        case I_SETC: CELL(n)->v = sp[-1]; break;
        case I_SETCC: if (CELL(n)->v == JS_HOLE) goto early_; CELL(n)->v = sp[-1]; break;
        case I_INITC: CELL(n)->v = *--sp; break;
        case I_LETC: case I_COPYC: {
            struct cell *q = mem(J, sizeof *q, true);
            if (!q)
                goto full;
            q->h.kind = C_CELL, q->v = (w & 255) == I_COPYC ? CELL(n)->v : JS_HOLE;
            base[n] = CELL_V(q);
            break;
        }
        case I_GETU: *sp++ = f->fn->u.f.cells[n]->v; break;
        case I_GETUC: if ((*sp++ = f->fn->u.f.cells[n]->v) == JS_HOLE) goto early_; break;
        case I_SETU: f->fn->u.f.cells[n]->v = sp[-1]; break;
        case I_SETUC: if (f->fn->u.f.cells[n]->v == JS_HOLE) goto early_; f->fn->u.f.cells[n]->v = sp[-1]; break;
        case I_INITU: f->fn->u.f.cells[n]->v = *--sp; break;
        case I_ISCONST: js_error(J, JS_TYPE, "'%v' is a const: it can't be changed", k[n]); goto thrown;
early_:
            js_error(J, JS_REFERENCE, "a variable used before it has a value");
            goto thrown;

        case I_GETG: case I_TYPEG: {
            struct cell *q = J->tops.n ? top_cell(J, k[n], NULL) : NULL;
            if (q) {
                if (q->v == JS_HOLE)
                    goto early_;
                *sp++ = q->v;
                break;
            }
            struct obj *g = J->global;
            uint32_t at = c->cache[n];
            if (at < g->nprops && g->props[at].key == k[n] && !(g->props[at].flags & P_ACCESS)) {
                *sp++ = g->props[at].v;
                break;
            }
            struct prop *p = own(g, k[n]);
            if (p && !(p->flags & P_ACCESS)) {
                c->cache[n] = (uint32_t)(p - g->props);
                *sp++ = p->v;
                break;
            }
            CK(v = get(J, OBJ_V(g), k[n]));
            if (v == JS_UNDEF && (w & 255) == I_GETG) {
                if ((r = has(J, g, k[n])) < 0)
                    goto thrown;
                if (!r) {
                    js_error(J, JS_REFERENCE, "there is no '%v'", k[n]);
                    goto thrown;
                }
            }
            *sp++ = v;
            break;
        }
        case I_SETG: case I_INITG: {
            bool kon = false;
            struct cell *q = J->tops.n ? top_cell(J, k[n], &kon) : NULL;
            v = sp[-1];
            if (q) {
                if (q->v == JS_HOLE && (w & 255) == I_SETG)
                    goto early_;
                if (kon && (w & 255) == I_SETG) {
                    js_error(J, JS_TYPE, "'%v' is a const: it can't be changed", k[n]);
                    goto thrown;
                }
                q->v = v;
            } else {
                if (c->strict && !has(J, J->global, k[n])) {
                    js_error(J, JS_REFERENCE, "there is no '%v'", k[n]);
                    goto thrown;
                }
                if (!set(J, OBJ_V(J->global), k[n], v, c->strict))
                    goto thrown;
            }
            if ((w & 255) == I_INITG)
                sp--;
            break;
        }
        case I_DEFG: define(J, J->global, k[n], sp[-1], P_WRITE | P_ENUM); sp--; break;
        case I_VARG:
            if (top_cell(J, k[n], NULL)) {
                js_error(J, JS_SYNTAX, "'%v' is declared already", k[n]);
                goto thrown;
            }
            if ((r = has(J, J->global, k[n])) < 0)
                goto thrown;
            if (!r)
                define(J, J->global, k[n], JS_UNDEF, P_WRITE | P_ENUM);
            break;
        case I_TOPG:
            if (top_cell(J, k[n], NULL)) {
                js_error(J, JS_SYNTAX, "'%v' is declared already", k[n]);
                goto thrown;
            }
            if (!top_add(J, k[n], ops[pc] >> 8))
                goto full;
            break;

        case I_POP: sp--; break;
        case I_DUP: *sp = sp[-1], sp++; break;
        case I_DUP2: sp[0] = sp[-2], sp[1] = sp[-1], sp += 2; break;
        case I_SWAP: v = sp[-1], sp[-1] = sp[-2], sp[-2] = v; break;
        case I_ROT3: v = sp[-1], sp[-1] = sp[-2], sp[-2] = sp[-3], sp[-3] = v; break;
        case I_ROT4: v = sp[-1], sp[-1] = sp[-2], sp[-2] = sp[-3], sp[-3] = sp[-4], sp[-4] = v; break;

        case I_GET: case I_GETM: {
            a = sp[-1];
            if (IS_OBJ(a)) {
                struct obj *o = OBJ(a);
                uint32_t at = c->cache[n];
                if (o->h.sub == O_PLAIN || o->h.sub == O_ARRAY) {
                    if (at < o->nprops && o->props[at].key == k[n] && !(o->props[at].flags & P_ACCESS)) {
                        v = o->props[at].v;
                        goto got;
                    }
                    struct prop *p = own(o, k[n]);
                    if (p && !(p->flags & P_ACCESS)) {
                        c->cache[n] = (uint32_t)(p - o->props);
                        v = p->v;
                        goto got;
                    }
                }
            }
            CK(v = get(J, a, k[n]));
got:
            if ((w & 255) == I_GETM)
                sp[-1] = v, *sp++ = a;
            else
                sp[-1] = v;
            break;
        }
        case I_GETI: CK(v = get_i(J, sp[-2], sp[-1])); sp[-2] = v, sp--; break;
        case I_GETIM: CK(v = get_i(J, sp[-2], sp[-1])); a = sp[-2], sp[-2] = v, sp[-1] = a; break;
        case I_SET: {
            a = sp[-2], v = sp[-1];
            if (IS_OBJ(a) && OBJ(a)->h.sub == O_PLAIN) {
                struct obj *o = OBJ(a);
                uint32_t at = c->cache[n];
                if (at < o->nprops && o->props[at].key == k[n] && (o->props[at].flags & (P_ACCESS | P_WRITE)) == P_WRITE) {
                    o->props[at].v = v;
                    sp[-2] = v, sp--;
                    break;
                }
                struct prop *p = own(o, k[n]);
                if (p)
                    c->cache[n] = (uint32_t)(p - o->props);
            }
            if (!set(J, a, k[n], v, c->strict))
                goto thrown;
            sp[-2] = v, sp--;
            break;
        }
        case I_SETI:
            if (!set_i(J, sp[-3], sp[-2], sp[-1], c->strict))
                goto thrown;
            sp[-3] = sp[-1], sp -= 2;
            break;
        case I_DEL: case I_DELI:
            r = (w & 255) == I_DELI;
            a = sp[-1 - r];
            CK(b = r ? to_key(J, sp[-1]) : k[n]);
            CK(a = to_obj(J, a));
            r = del(J, OBJ(a), b);
            if (!r && c->strict)
                js_error(J, JS_TYPE, "'%v' can't be taken out", b), r = -1;
            if (r < 0)
                goto thrown;
            sp -= (w & 255) == I_DELI;
            sp[-1] = JS_BOOL(r);
            break;
        case I_DELG: *sp++ = JS_BOOL(!top_cell(J, k[n], NULL) && del(J, J->global, k[n]) > 0); break;

        case I_OBJECT: *sp++ = js_object(J); break;
        case I_DEFP:
            if (n >> 23) {
                if (IS_OBJ(sp[-1]) || sp[-1] == JS_NULL)
                    OBJ(sp[-2])->proto = IS_OBJ(sp[-1]) ? OBJ(sp[-1]) : NULL;
            } else {
                struct obj *o = OBJ(sp[-2]);
                struct prop *p = own(o, k[n]);
                if (p)
                    p->v = sp[-1], p->flags = P_ALL;
                else if (!add(J, o, k[n], sp[-1], P_ALL))
                    goto full;
            }
            sp--;
            break;
        case I_DEFI: put(J, OBJ(sp[-3]), sp[-2], sp[-1], P_ALL); sp -= 2; break;
        case I_SETFIELD:
            if (!IS_OBJ(sp[-3]) || !define(J, OBJ(sp[-3]), sp[-2], sp[-1], IS_STR(sp[-2]) && S(sp[-2])->s[0] == '#' ? P_WRITE : P_ALL)) {
                js_error(J, JS_TYPE, "a field can't be made");
                goto thrown;
            }
            name_fn(J, sp[-1], sp[-2], "");
            sp -= 2;
            break;
        case I_DEFM:
            OBJ(sp[-1])->u.f.home = OBJ(sp[-3]);
            name_fn(J, sp[-1], sp[-2], "");
            define(J, OBJ(sp[-3]), sp[-2], sp[-1], n ? P_WRITE | P_CONF : P_ALL);
            sp -= 2;
            break;
        case I_DEFGET: case I_DEFSET:
            r = (w & 255) == I_DEFSET;
            OBJ(sp[-1])->u.f.home = OBJ(sp[-3]);
            name_fn(J, sp[-1], sp[-2], r ? "set " : "get ");
            def_half(J, OBJ(sp[-3]), sp[-2], sp[-1], r, n ? 0 : P_ENUM);
            sp -= 2;
            break;
        case I_SPREADO:
            if (!copy_props(J, OBJ(sp[-2]), sp[-1], NULL))
                goto thrown;
            sp--;
            break;
        case I_HOME: if (IS_OBJ(sp[-1]) && SUB(sp[-1]) == O_FUNC) OBJ(sp[-1])->u.f.home = OBJ(sp[-2]); break;
        case I_KEY:
            if (!IS_NUM(sp[-1]) || (ops[pc] & 255) != I_DUP2) {
                CK(v = to_key(J, sp[-1]));
                sp[-1] = v;
            }
            break;
        case I_FNAME: if (IS_OBJ(sp[-1]) && SUB(sp[-1]) == O_FUNC && !len_of(OBJ(sp[-1])->u.f.code->name)) name_fn(J, sp[-1], sp[-2], ""); break;
        case I_SGET: {
            struct obj *h = IS_OBJ(sp[-2]) ? OBJ(sp[-2])->proto : NULL;
            CK(b = to_key(J, sp[-1]));
            v = JS_UNDEF;
            if (h)
                CK(v = get_from(J, h, b, sp[-3]));
            sp -= 2, sp[-1] = v;
            break;
        }
        case I_SSET: {
            struct obj *h = IS_OBJ(sp[-3]) ? OBJ(sp[-3])->proto : NULL;
            CK(b = to_key(J, sp[-2]));
            if (set_on(J, h ? h : OBJ(sp[-4]), b, sp[-1], sp[-4]) < 0)
                goto thrown;
            sp -= 3, sp[-1] = sp[2];
            break;
        }
        case I_NARRAY: {
            struct obj *o = new_array(J, (uint32_t)n);
            if (o->h.sub != O_ARRAY)
                goto full;
            for (int i = 0; i < n; i++)
                arr_push(J, o, sp[i - n]);
            sp -= n, *sp++ = OBJ_V(o);
            break;
        }
        case I_ARRAY: *sp++ = js_array(J); break;
        case I_APPEND: arr_push(J, OBJ(sp[-2]), sp[-1]); sp--; break;
        case I_SPREADA: {
            CK(v = iterate(J, sp[-1], false));
            sp[-1] = v;
            while ((r = iter_next(J, OBJ(v), &a)) > 0) {
                arr_push(J, OBJ(sp[-2]), a);
                if (J->full)
                    goto full;
            }
            if (r < 0)
                goto thrown;
            sp--;
            break;
        }

        case I_CALL: {
            SAFE();
            a = sp[-n - 2], b = sp[-n - 1];
            if (IS_OBJ(a) && SUB(a) == O_FUNC && !OBJ(a)->u.f.code->ctor) {
                if (!push_frame(J, OBJ(a), b, JS_UNDEF, n, sp - n - 2))
                    goto thrown;
                RELOAD();
                break;
            }
            if (!js_is_fn(a)) {
                not_fn(J, c, pc, n);
                goto thrown;
            }
            v = SUB(a) == O_NATIVE ? call_native(J, OBJ(a), b, n, sp - n, JS_UNDEF) : call_it(J, a, b, n, sp - n);
            CK(v);
            sp -= n + 1, sp[-1] = v;
            break;
        }
        case I_CALLV: {
            SAFE();
            struct obj *l = OBJ(sp[-1]);
            if (sp + l->u.a.len + 64 > J->stack_end) {
                js_error(J, JS_RANGE, "too much recursion");
                goto thrown;
            }
            CK(v = js_call(J, sp[-3], sp[-2], (int)l->u.a.len, l->u.a.at));
            sp -= 2, sp[-1] = v;
            break;
        }
        case I_NEW: case I_NEWV: {
            SAFE();
            struct obj *l = (w & 255) == I_NEWV ? OBJ(sp[-1]) : NULL;
            jsv *from = l ? l->u.a.at : sp - n;
            n = l ? 1 : n;
            a = sp[-n - 1];
            if (!l && IS_OBJ(a) && SUB(a) == O_FUNC && constructs(a) && !OBJ(a)->u.f.code->derived) {
                CK(b = new_proto(J, a, PR_object));
                v = OBJ_V(new_obj(J, O_PLAIN, OBJ(b)));
                if (!set_fields(J, OBJ(a), v) || !push_frame(J, OBJ(a), v, a, n, sp - n - 1))
                    goto thrown;
                FR(J)->is_new = true, FR(J)->made = OBJ(v);
                RELOAD();
                break;
            }
            CK(v = construct(J, a, l ? (int)l->u.a.len : n, from, a));
            sp -= n, sp[-1] = v;
            break;
        }
        case I_SUPERV: {                /* this function, new.target, arguments */
            struct obj *l = OBJ(sp[-1]), *me = OBJ(sp[-3]);
            if (!IS_OBJ(sp[-2]) || !me->proto) {
                js_error(J, JS_TYPE, "super can't be called here");
                goto thrown;
            }
            CK(v = construct(J, OBJ_V(me->proto), (int)l->u.a.len, l->u.a.at, sp[-2]));
            sp[-1] = v;
            if (!set_fields(J, me, v))
                goto thrown;
            sp -= 2, sp[-1] = v;
            break;
        }

#define FAST(OP, e, slow) case OP: a = sp[-2], b = sp[-1]; if (IS_NUM(a) && IS_NUM(b)) { x = NUM(a), y = NUM(b); v = (e); } else CK(v = (slow)); sp[-2] = v, sp--; break;
        FAST(I_ADD, js_num(x + y), plus(J, a, b))
        FAST(I_SUB_, js_num(x - y), math(J, I_SUB_, a, b))
        FAST(I_MUL, js_num(x * y), math(J, I_MUL, a, b))
        FAST(I_DIV, js_num(x / y), math(J, I_DIV, a, b))
        case I_MOD:
            a = sp[-2], b = sp[-1];
            if (IS_NUM(a) && IS_NUM(b)) {
                x = NUM(a), y = NUM(b);
                if (x >= 0 && y > 0 && x < 2e9 && y < 2e9 && x == (double)(int)x && y == (double)(int)y) {
                    sp[-2] = js_num((int)x % (int)y), sp--;
                    break;
                }
            }
            CK(v = math(J, I_MOD, a, b));
            sp[-2] = v, sp--;
            break;
        case I_POW: case I_SHL: case I_SHR: case I_USHR: case I_AND: case I_OR: case I_XOR:
            CK(v = math(J, (int)(w & 255), sp[-2], sp[-1]));
            sp[-2] = v, sp--;
            break;
        case I_SEQ: sp--, sp[-1] = JS_BOOL(same(J, sp[-1], sp[0])); break;
        case I_SNE: sp--, sp[-1] = JS_BOOL(!same(J, sp[-1], sp[0])); break;
        case I_EQ: case I_NE:
            if ((r = equal(J, sp[-2], sp[-1])) < 0)
                goto thrown;
            sp--, sp[-1] = JS_BOOL(r == ((w & 255) == I_EQ));
            break;
#define CMP(OP, o) case OP: a = sp[-2], b = sp[-1]; if (IS_NUM(a) && IS_NUM(b)) r = NUM(a) o NUM(b); else if ((r = less(J, a, b, OP)) < 0) goto thrown; sp--, sp[-1] = JS_BOOL(r); break;
        CMP(I_LT, <)
        CMP(I_GT, >)
        CMP(I_LE, <=)
        CMP(I_GE, >=)
        case I_IN:
            if (!IS_OBJ(sp[-1])) {
                js_error(J, JS_TYPE, "what follows in isn't an object");
                goto thrown;
            }
            CK(b = to_key(J, sp[-2]));
            if ((r = has(J, OBJ(sp[-1]), b)) < 0)
                goto thrown;
            sp--, sp[-1] = JS_BOOL(r);
            break;
        case I_INSTOF:
            if ((r = instance(J, sp[-2], sp[-1])) < 0)
                goto thrown;
            sp--, sp[-1] = JS_BOOL(r);
            break;
        case I_NEG: if (!to_d(J, sp[-1], &x)) goto thrown; sp[-1] = js_num(-x); break;
        case I_PLUS: if (!to_d(J, sp[-1], &x)) goto thrown; sp[-1] = js_num(x); break;
        case I_INC: if (!to_d(J, sp[-1], &x)) goto thrown; sp[-1] = js_num(x + 1); break;
        case I_DEC: if (!to_d(J, sp[-1], &x)) goto thrown; sp[-1] = js_num(x - 1); break;
        case I_BNOT: if (!to_d(J, sp[-1], &x)) goto thrown; sp[-1] = js_num(~js_int32(x)); break;
        case I_NOT: sp[-1] = JS_BOOL(!js_to_bool(sp[-1])); break;
        case I_TYPEOF: sp[-1] = type_of(J, sp[-1]); break;
        case I_TSTR: CK(v = to_str(J, sp[-1])); sp[-1] = v; break;

        case I_JMP:
            if ((uint32_t)n < pc)
                SAFE();
            pc = (uint32_t)n;
            break;
        case I_JF: if (!js_to_bool(*--sp)) pc = (uint32_t)n; break;
        case I_JT:
            sp--;
            if (js_to_bool(*sp)) {
                if ((uint32_t)n < pc)
                    SAFE();
                pc = (uint32_t)n;
            }
            break;
        case I_JFK: if (!js_to_bool(sp[-1])) pc = (uint32_t)n; else sp--; break;
        case I_JTK: if (js_to_bool(sp[-1])) pc = (uint32_t)n; else sp--; break;
        case I_JVK: if (!IS_NIL(sp[-1])) pc = (uint32_t)n; else sp--; break;
        case I_JNIL: if (IS_NIL(sp[-1])) sp[-1] = JS_UNDEF, pc = (uint32_t)n; break;
        case I_JDEF: if (sp[-1] != JS_UNDEF) pc = (uint32_t)n; else sp--; break;

        case I_ITER: case I_ITERA: CK(v = iterate(J, sp[-1], (w & 255) == I_ITERA)); sp[-1] = v; break;
        case I_KEYS: CK(v = all_names(J, sp[-1])); sp[-1] = v; break;
        case I_NEXT:
            if ((r = iter_next(J, OBJ(sp[-1]), &v)) < 0)
                goto thrown;
            if (r)
                *sp++ = v;
            else
                pc = (uint32_t)n;
            break;
        case I_ITNEXT:
            if (iter_next(J, OBJ(sp[-1]), &v) < 0)
                goto thrown;
            *sp = v == JS_HOLE || OBJ(sp[-1])->u.i.over ? JS_UNDEF : v;
            sp++;
            break;
        case I_ITREST: {
            struct obj *o = new_array(J, 0);
            *sp = OBJ_V(o), J->sp = sp + 1;
            while ((r = iter_next(J, OBJ(sp[-1]), &v)) > 0 && !J->full)
                arr_push(J, o, v);
            if (r < 0)
                goto thrown;
            sp++;
            break;
        }
        case I_ITEND: sp--; if (!iter_end(J, OBJ(*sp))) goto thrown; break;
        case I_ITVAL: sp[-1] = OBJ(sp[-1])->u.i.last; break;
        case I_NEXTA: {                 /* a promise of the next {value, done} */
            struct obj *o = OBJ(sp[-1]);
            if (o->u.i.how == IT_SYNC) {
                if ((r = iter_next(J, OBJ(o->u.i.of), &v)) < 0)
                    goto thrown;
                o->u.i.over = !r;
            } else
                CK(v = js_call(J, o->u.i.next, o->u.i.of, 0, NULL));
            *sp++ = v;
            break;
        }
        case I_DONEA: {
            struct obj *o = OBJ(sp[-2]);
            v = sp[-1];
            r = o->u.i.over;
            if (o->u.i.how != IT_SYNC) {
                if (!IS_OBJ(v)) {
                    js_error(J, JS_TYPE, "an iterator's answer isn't an object");
                    goto thrown;
                }
                CK(a = get(J, v, J->name[A_done]));
                CK(v = get(J, v, J->name[A_value]));
                r = js_to_bool(a);
            }
            if (r)
                o->u.i.over = 1, o->u.i.last = v, sp--, pc = (uint32_t)n;
            else
                sp[-1] = v;
            break;
        }
        case I_OREST: {                 /* an object, and the names already taken */
            struct obj *o = new_obj(J, O_PLAIN, J->proto[PR_object]);
            v = *sp = OBJ_V(o), J->sp = sp + 1;
            if (!copy_props(J, o, sp[-2], OBJ(sp[-1])))
                goto thrown;
            sp--, sp[-1] = v;
            break;
        }
        case I_ISOBJ:
            if (IS_NIL(sp[-1])) {
                js_error(J, JS_TYPE, "%s can't be taken apart", sp[-1] == JS_NULL ? "null" : "undefined");
                goto thrown;
            }
            break;

        case I_TRYC: case I_TRYF:
            *sp++ = REC(n, f->tries, (w & 255) == I_TRYF);
            f->tries = (int32_t)(sp - 1 - base);
            break;
        case I_ENDTRY: sp--; f->tries = (int32_t)((*sp >> 24) & 0x3fffff) - 1; break;
        case I_GOSUB: *sp++ = BACK(pc); pc = (uint32_t)n; break;
        case I_RETSUB: pc = (uint32_t)(*--sp & 0xffffff); break;
        case I_THROW: J->thrown = *--sp; goto thrown;

        case I_RET:
            v = sp[-1];
            if (f->is_new && !IS_OBJ(v)) {
                if (f->made)
                    v = OBJ_V(f->made);
                else {
                    int s = c->slot[SL_THIS];
                    v = s < 0 ? JS_HOLE : base[s];
                    if (JS_TAG(v) == JS_T_RAW)
                        v = ((struct cell *)PTR(v))->v;
                    if (v == JS_HOLE) {
                        js_error(J, JS_REFERENCE, "super wasn't called");
                        goto thrown;
                    }
                }
            }
ret:
            J->nframes--;
            if (f->outer)
                return v;
            J->sp = f->ret + 1, f->ret[0] = v;
            RELOAD();
            break;

        case I_GENSTART: {
            int fl = c->gen ? c->async ? 2 : 0 : 1;
            struct obj *g = new_obj(J, O_GEN, J->proto[PR_generator]);
            if (c->gen) {
                CK(a = get(J, OBJ_V(f->fn), J->name[A_prototype]));
                g->proto = IS_OBJ(a) ? OBJ(a) : J->proto[fl ? PR_asyncgen : PR_generator];
            }
            g->u.g.done = fl == 1 ? OBJ_V(new_promise(J)) : fl ? js_array(J) : JS_UNDEF, g->u.g.async = (uint8_t)fl;
            if (!save_frame(J, f, g, sp))
                goto full;
            v = OBJ_V(g);
            if (fl == 1) {
                v = g->u.g.done;
                async_step(J, g, G_NEXT, JS_UNDEF);
                if (J->halt)
                    goto thrown;
            }
            goto ret;
        }
        case I_YIELD: case I_AWAIT:
            v = *--sp;
            if (!f->gen || !save_frame(J, f, f->gen, sp))
                goto full;
            f->gen->u.g.state = (w & 255) == I_AWAIT ? GS_HELD : GS_WAIT;
            J->why = (w & 255) == I_AWAIT ? W_AWAIT : W_YIELD;
            J->nframes--;
            return v;

        case I_FUNC: CK(v = make_fn(J, PTR(k[n]), f)); *sp++ = v; break;
        case I_CLASS: CK(v = make_class(J, sp[-2], sp[-1])); sp[-2] = sp[-1], sp[-1] = v; break;
        case I_FIELDS: OBJ(sp[-2])->u.f.fields = OBJ(sp[-1]), OBJ(sp[-1])->u.f.home = OBJ(sp[-2])->u.f.home; sp--; break;
        case I_REGEX: CK(v = regex_new(J, S(k[n]), S(k[ops[pc] >> 8]))); *sp++ = v; break;
        case I_CHECKSELF: break;
        }
        if (!J->full)
            continue;
full:
        J->full = false;
        no_room(J);
thrown:
        for (;;) {                      /* up through the frames to somebody who catches it */
            bool got_ = false;
            f = FR(J);
            while (f->tries >= 0 && !got_) {
                jsv rec = f->base[f->tries];
                sp = f->base + f->tries;
                f->tries = (int32_t)((rec >> 24) & 0x3fffff) - 1;
                if (J->halt || (J->thrown == LEFT && !(rec >> 46 & 1)))
                    continue;
                *sp++ = J->thrown;
                J->thrown = JS_UNDEF;
                f->pc = (uint32_t)(rec & 0xffffff);
                J->sp = sp, got_ = true;
            }
            if (got_)
                break;
            J->nframes--;
            if (f->outer) {
                J->full = false;
                return JS_THROWN;
            }
            J->sp = f->ret;
        }
        RELOAD();
    }
}
