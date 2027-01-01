/* Navigator's live pages: see live.h. This file is the whole of what is
 * compiled with the floating-point unit: the engine (js.c), the tree
 * (dom.c), the functions between them, and the scripts' side (live.js, as
 * a string in livelib.h). Original code. */
#include "js.c"
#include "live.h"
#include "dom.c"
#include "livelib.h"

/* ---- objects for nodes ---- */
static jsv proto_for(struct live *L, struct dnode *n)
{
    js *J = L->J;
    const char *k = n->type == N_ELEM ? n->svg ? "#svg" : n->tag->s : n->type == N_TEXT ? "#text" : n->type == N_NOTE ? "#comment" : n->type == N_DOC ? "#document" : "#fragment";
    jsv p = js_get(J, L->protos, k);
    if (!IS_OBJ(p)) {
        bool dash = false;
        for (const char *c = k; *c; c++)
            dash |= *c == '-';
        p = js_get(J, L->protos, dash ? "#html" : "#unknown");
    }
    return IS_OBJ(p) ? p : OBJ_V(J->proto[PR_object]);
}
static jsv wrap(struct live *L, struct dnode *n)
{
    if (!n)
        return JS_NULL;
    if (!n->wrap) {
        jsv p = proto_for(L, n), w = js_make(L->J, p, K_NODE, n);
        if (js_data(w, K_NODE) != n)
            return JS_NULL;
        n->wrap = w;
    }
    return n->wrap;
}
#define ND(v) ((struct dnode *)js_data(v, K_NODE))
#define SELF_NODE() struct live *L = DOM(J); struct dnode *n = ND(self); (void)L; if (!n) return js_error(J, JS_TYPE, "that isn't a node")
#define SELF_ELEM() SELF_NODE(); if (n->type != N_ELEM) return js_error(J, JS_TYPE, "that isn't an element")
#define A(i) (argc > (i) ? argv[i] : JS_UNDEF)
#define DFN(f) static jsv f(js *J, jsv self, int argc, jsv *argv)

static jsv hook(struct live *L, const char *name, int argc, jsv *argv)
{
    js *J = L->J;
    jsv f = js_get(J, L->hook, name);
    if (!js_is_fn(f))
        return JS_UNDEF;
    jsv r = js_call(J, f, JS_UNDEF, argc, argv);
    if (J->halt)
        L->halted = true;
    if (r == JS_THROWN)
        L->errors++, js_report_error(J);
    return r;
}
static void tell(struct live *L, const char *what, struct dnode *target, jsv a, jsv b, jsv c)       /* observers and custom elements */
{
    if (!L->telling || L->quiet)
        return;
    js *J = L->J;
    jsv f = js_get(J, L->hook, "changed");
    if (js_is_fn(f) && js_call(J, f, JS_UNDEF, 5, (jsv[]){ js_str(J, what, -1), wrap(L, target), a, b, c }) == JS_THROWN)
        js_report_error(J);
}

/* Scripts in what has just come into the page: those are to run. */
static void new_scripts(struct live *L, struct dnode *top)
{
    if (!in_page(L, top))
        return;
    for (struct dnode *n = top; n; n = follow_(n, top))
        if (is_tag(n, T_script, L) && !n->begun && (n->first || attr_of(n, WORD(L, src)))) {
            if (L->nfresh == L->fresh_room) {
                if (!grow(L->J, &L->fresh, L->nfresh * sizeof *L->fresh, (L->fresh_room + 16) * sizeof *L->fresh))
                    return;
                L->fresh_room += 16;
            }
            n->begun = true;
            L->fresh[L->nfresh++] = n;
        }
}
static void run_fresh(struct live *L)           /* ... now, or when they have been fetched: live.js sees to it */
{
    if (L->nfresh && L->started && !L->quiet)
        hook(L, "fresh", 0, NULL);
}
static void no_scripts(struct live *L, struct dnode *top)        /* (innerHTML's never run) */
{
    for (struct dnode *n = top; n; n = follow_(n, top))
        if (is_tag(n, T_script, L))
            n->begun = true;
}

/* ---- Node ---- */
static struct dnode *first_elem(struct dnode *n) { while (n && n->type != N_ELEM) n = n->next; return n; }
static struct dnode *last_elem(struct dnode *n) { while (n && n->type != N_ELEM) n = n->prev; return n; }
DFN(e_parent) { SELF_NODE(); return wrap(L, n->up); }
DFN(e_parent_elem) { SELF_NODE(); return wrap(L, n->up && n->up->type == N_ELEM ? n->up : NULL); }
DFN(e_first) { SELF_NODE(); return wrap(L, n->first); }
DFN(e_last) { SELF_NODE(); return wrap(L, n->last); }
DFN(e_next) { SELF_NODE(); return wrap(L, n->up ? n->next : NULL); }
DFN(e_prev) { SELF_NODE(); return wrap(L, n->up ? n->prev : NULL); }
DFN(e_first_elem) { SELF_NODE(); return wrap(L, first_elem(n->first)); }
DFN(e_last_elem) { SELF_NODE(); return wrap(L, last_elem(n->last)); }
DFN(e_next_elem) { SELF_NODE(); return wrap(L, n->up ? first_elem(n->next) : NULL); }
DFN(e_prev_elem) { SELF_NODE(); return wrap(L, n->up ? last_elem(n->prev) : NULL); }
DFN(e_type) { SELF_NODE(); return js_num(n->type); }
DFN(e_child_count)
{
    SELF_NODE();
    int k = 0;
    for (struct dnode *c = n->first; c; c = c->next)
        k += c->type == N_ELEM;
    return js_num(k);
}
static jsv kids_list(js *J, struct live *L, struct dnode *n, bool elems)
{
    jsv a = js_array(J);
    for (struct dnode *c = n->first; c; c = c->next)
        if (!elems || c->type == N_ELEM)
            js_push(J, a, wrap(L, c));
    return a;
}
DFN(e_nodes) { SELF_NODE(); return kids_list(J, L, n, false); }
DFN(e_children) { SELF_NODE(); return kids_list(J, L, n, true); }
DFN(e_name)
{
    SELF_NODE();
    if (n->type != N_ELEM)
        return js_str(J, n->type == N_TEXT ? "#text" : n->type == N_NOTE ? "#comment" : n->type == N_DOC ? "#document" : "#document-fragment", -1);
    if (n->svg)
        return js_str(J, n->tag->s, n->tag->len);
    char t[64];
    int k = 0;
    for (; n->tag->s[k] && k < 63; k++)
        t[k] = n->tag->s[k] >= 'a' && n->tag->s[k] <= 'z' ? (char)(n->tag->s[k] - 32) : n->tag->s[k];
    return js_str(J, t, k);
}
DFN(e_local) { SELF_NODE(); return n->type == N_ELEM ? js_str(J, n->tag->s, n->tag->len) : JS_UNDEF; }
DFN(e_is_svg) { SELF_NODE(); return JS_BOOL(n->svg); }
DFN(e_connected) { SELF_NODE(); return JS_BOOL(in_page(L, n)); }
DFN(e_contains) { SELF_NODE(); struct dnode *o = ND(A(0)); return JS_BOOL(o && holds_node(n, o)); }
DFN(e_top) { SELF_NODE(); while (n->up) n = n->up; return wrap(L, n); }
DFN(e_order)                            /* compareDocumentPosition */
{
    SELF_NODE();
    struct dnode *o = ND(A(0));
    if (!o)
        return js_error(J, JS_TYPE, "that isn't a node");
    if (o == n)
        return js_num(0);
    if (holds_node(n, o))
        return js_num(20);
    if (holds_node(o, n))
        return js_num(10);
    struct dnode *t = top_of(n);
    if (t != top_of(o))
        return js_num(35);
    for (struct dnode *q = t; q; q = follow_(q, t))
        if (q == n || q == o)
            return js_num(q == n ? 4 : 2);
    return js_num(35);
}
DFN(e_value)                            /* nodeValue, data */
{
    SELF_NODE();
    return n->type == N_TEXT || n->type == N_NOTE ? text_v(J, n->text, n->len) : JS_NULL;
}
DFN(e_set_value)
{
    SELF_NODE();
    if (n->type != N_TEXT && n->type != N_NOTE)
        return JS_UNDEF;
    jsv old = L->telling ? text_v(J, n->text, n->len) : JS_NULL;
    uint32_t len = 0;
    char *t = A(0) == JS_NULL ? copy_z(L, "", 0) : utf8_of(J, A(0), &len);
    if (!t)
        return JS_THROWN;
    if (len != n->len || memcmp(t, n->text ? n->text : "", len))
        L->changed++;
    mem_free(J, n->text);
    n->text = t, n->len = len;
    tell(L, "characterData", n, JS_NULL, JS_NULL, old);
    return JS_UNDEF;
}
DFN(e_text)
{
    SELF_NODE();
    if (n->type == N_DOC)
        return JS_NULL;
    if (n->type == N_TEXT || n->type == N_NOTE)
        return text_v(J, n->text, n->len);
    struct out b = { L, NULL, 0, 0, false };
    w_text(&b, n);
    jsv r = text_v(J, b.s, b.n);
    mem_free(J, b.s);
    return r;
}
static jsv take_kids(js *J, struct live *L, struct dnode *n)     /* all of them out; a list of them if anyone is to be told */
{
    jsv gone = L->telling && !L->quiet ? js_array(J) : JS_NULL;
    while (n->first) {
        struct dnode *c = n->first;
        if (gone != JS_NULL)
            js_push(J, gone, wrap(L, c));
        take_node_out(L, c);
    }
    return gone;
}
DFN(e_set_text)
{
    SELF_NODE();
    if (n->type == N_TEXT || n->type == N_NOTE)
        return e_set_value(J, self, argc, argv);
    uint32_t len = 0;
    char *t = IS_NIL(A(0)) ? copy_z(L, "", 0) : utf8_of(J, A(0), &len);
    if (!t)
        return JS_THROWN;
    /* (most often the same words again, or others in the same place) */
    if (n->first && n->first == n->last && n->first->type == N_TEXT && n->first->len == len && !memcmp(n->first->text, t, len) && !L->telling) {
        mem_free(J, t);
        return JS_UNDEF;
    }
    jsv gone = take_kids(J, L, n), come = L->telling ? js_array(J) : JS_NULL;
    if (len) {
        struct dnode *c = new_node(L, N_TEXT, NULL);
        if (c) {
            c->text = t, c->len = len;
            link_in(L, n, c, NULL);
            if (come != JS_NULL)
                js_push(J, come, wrap(L, c));
        }
    } else {
        mem_free(J, t);
    }
    tell(L, "childList", n, come, gone, JS_NULL);
    return JS_UNDEF;
}
static jsv place_in(js *J, struct live *L, struct dnode *up, struct dnode *c, struct dnode *before)
{
    if (up->type == N_TEXT || up->type == N_NOTE || c->type == N_DOC || holds_node(c, up) || (before && before->up != up))
        return js_error(J, JS_ERROR, "that node can't go there");
    jsv come = L->telling ? js_array(J) : JS_NULL;
    if (c->type == N_FRAG) {
        struct dnode *from = c->first, *upto = NULL;
        for (struct dnode *k = c->first, *next; k; k = next) {
            next = k->next;
            if (come != JS_NULL)
                js_push(J, come, wrap(L, k));
            take_node_out(L, k);
            link_in(L, up, k, before);
            upto = k;
        }
        for (struct dnode *k = from; k; k = k == upto ? NULL : k->next)
            new_scripts(L, k);
    } else {
        struct dnode *was = c->up;
        if (before == c)
            before = c->next;
        if (come != JS_NULL)
            js_push(J, come, wrap(L, c));
        if (was) {
            take_node_out(L, c);
            if (come != JS_NULL)
                tell(L, "childList", was, js_array(J), come, JS_NULL);
        }
        link_in(L, up, c, before);
        new_scripts(L, c);
    }
    tell(L, "childList", up, come, JS_NULL, JS_NULL);
    run_fresh(L);
    return JS_UNDEF;
}
DFN(e_insert)                           /* insertBefore */
{
    SELF_NODE();
    struct dnode *c = ND(A(0)), *b = ND(A(1));
    if (!c || (!b && !IS_NIL(A(1))))
        return js_error(J, JS_TYPE, "that isn't a node");
    return place_in(J, L, n, c, b) == JS_THROWN ? JS_THROWN : A(0);
}
DFN(e_remove_child)
{
    SELF_NODE();
    struct dnode *c = ND(A(0));
    if (!c || c->up != n)
        return js_error(J, JS_ERROR, "NotFoundError: that node isn't in this one");
    jsv gone = L->telling ? js_array(J) : JS_NULL;
    if (gone != JS_NULL)
        js_push(J, gone, A(0));
    take_node_out(L, c);
    tell(L, "childList", n, JS_NULL, gone, JS_NULL);
    return A(0);
}
DFN(e_remove) { SELF_NODE(); return n->up ? e_remove_child(J, wrap(L, n->up), 1, (jsv[]){ self }) : JS_UNDEF; }
DFN(e_replace_child)
{
    SELF_NODE();
    struct dnode *c = ND(A(0)), *o = ND(A(1));
    if (!c || !o || o->up != n)
        return js_error(J, JS_ERROR, "NotFoundError: that node isn't in this one");
    if (c == o)
        return A(1);
    if (place_in(J, L, n, c, o) == JS_THROWN)
        return JS_THROWN;
    return o->up == n ? e_remove_child(J, self, 1, (jsv[]){ A(1) }) : A(1);
}
static struct dnode *copy_node(struct live *L, struct dnode *n)
{
    struct dnode *c = new_node(L, n->type, n->tag);
    if (!c)
        return NULL;
    c->svg = n->svg, c->checked = n->checked, c->begun = n->begun;
    if (n->text && (c->text = copy_z(L, n->text, n->len)))
        c->len = n->len;
    for (int i = 0; i < n->nattrs; i++)
        put_attr(L, c, n->attrs[i].name, copy_z(L, n->attrs[i].v, strlen(n->attrs[i].v)));
    return c;
}
static struct dnode *copy_tree(struct live *L, struct dnode *top, int depth)
{
    struct dnode *r = copy_node(L, top), *to = r;
    if (!r || depth > 20)
        return r;
    if (top->content && (r->content = copy_tree(L, top->content, depth + 1)))
        from_orphans(L, r->content), r->content->host = r;
    for (struct dnode *n = top->first; n && to;) {
        struct dnode *c = copy_node(L, n);
        if (!c)
            break;
        if (n->content && (c->content = copy_tree(L, n->content, depth + 1)))
            from_orphans(L, c->content), c->content->host = c;
        link_in(L, to, c, NULL);
        if (n->first) {
            n = n->first, to = c;
            continue;
        }
        while (n && !n->next)
            n = n->up == top ? NULL : n->up, to = to->up;
        n = n ? n->next : NULL;
    }
    return r;
}
DFN(e_clone)
{
    SELF_NODE();
    uint32_t was = L->changed;
    struct dnode *c = js_to_bool(A(0)) ? copy_tree(L, n, 0) : copy_node(L, n);
    L->changed = was;
    return c ? wrap(L, c) : no_room(J);
}

/* ---- Element ---- */
static struct name *attr_name(struct live *L, struct dnode *n, jsv v)
{
    char b[300];
    int k = js_text(L->J, v, b, sizeof b);
    return name_of_(L, b, (size_t)k, !n->svg);
}
DFN(e_attr)
{
    SELF_ELEM();
    const char *v = attr_of(n, attr_name(L, n, A(0)));
    return v ? js_str(J, v, -1) : JS_NULL;
}
DFN(e_has_attr) { SELF_ELEM(); return JS_BOOL(attr_of(n, attr_name(L, n, A(0)))); }
DFN(e_set_attr)
{
    SELF_ELEM();
    struct name *a = attr_name(L, n, A(0));
    const char *old = attr_of(n, a);
    char *v = utf8_of(J, A(1), NULL);
    if (!v)
        return JS_THROWN;
    if (!a->len) {
        mem_free(J, v);
        return js_error(J, JS_ERROR, "InvalidCharacterError: an attribute needs a name");
    }
    jsv was = L->telling && old ? js_str(J, old, -1) : JS_NULL;
    uint32_t c = L->changed;
    bool same = old && !strcmp(old, v);
    put_attr(L, n, a, v);
    if (same)
        L->changed = c;
    tell(L, "attributes", n, js_str(J, a->s, a->len), JS_NULL, was);
    if (a == WORD(L, src) && is_tag(n, T_script, L) && !n->begun)
        new_scripts(L, n), run_fresh(L);
    return JS_UNDEF;
}
DFN(e_drop_attr)
{
    SELF_ELEM();
    struct name *a = attr_name(L, n, A(0));
    const char *old = attr_of(n, a);
    if (!old)
        return JS_UNDEF;
    jsv was = L->telling ? js_str(J, old, -1) : JS_NULL;
    drop_attr(L, n, a);
    tell(L, "attributes", n, js_str(J, a->s, a->len), JS_NULL, was);
    return JS_UNDEF;
}
DFN(e_attr_names)
{
    SELF_ELEM();
    jsv a = js_array(J);
    for (int i = 0; i < n->nattrs; i++)
        js_push(J, a, js_str(J, n->attrs[i].name->s, n->attrs[i].name->len));
    return a;
}
static jsv written(js *J, struct live *L, struct dnode *n, bool self)
{
    struct out b = { L, NULL, 0, 0, false };
    write_tree(&b, n, self, false);
    jsv r = text_v(J, b.s, b.n);
    mem_free(J, b.s);
    return r;
}
DFN(e_html) { SELF_NODE(); return written(J, L, n, false); }
DFN(e_outer) { SELF_NODE(); return written(J, L, n, true); }
static struct dnode *read_piece(js *J, struct live *L, struct dnode *in, jsv v, bool live)   /* HTML as it is read inside `in`: a fragment */
{
    uint32_t len = 0;
    char *t = v == JS_NULL ? copy_z(L, "", 0) : utf8_of(J, v, &len);
    struct dnode *f = t ? new_node(L, N_FRAG, NULL) : NULL;
    if (f) {
        bool l1 = L->latin1;
        uint32_t was = L->changed;
        L->latin1 = false;
        f->tag = in && in->type == N_ELEM ? in->tag : NULL;     /* (not an element, but the reader asks what it is in) */
        f->svg = in && in->type == N_ELEM && in->svg;
        read_into(L, f, t, len, false);
        f->tag = NULL, f->svg = false;
        L->latin1 = l1, L->changed = was;
        if (!live)
            no_scripts(L, f);
    }
    mem_free(J, t);
    return f;
}
DFN(e_set_html)
{
    SELF_NODE();
    struct dnode *to = n->content ? n->content : n;
    if (is_tag(n, T_textarea, L) || is_tag(n, T_title, L) || is_tag(n, T_script, L) || is_tag(n, T_style, L))
        return e_set_text(J, self, argc, argv);
    struct dnode *f = read_piece(J, L, n, A(0), false);
    if (!f)
        return JS_THROWN;
    jsv gone = take_kids(J, L, to), come = L->telling ? js_array(J) : JS_NULL;
    while (f->first) {
        struct dnode *c = f->first;
        take_node_out(L, c);
        link_in(L, to, c, NULL);
        if (come != JS_NULL)
            js_push(J, come, wrap(L, c));
    }
    L->changed++;
    tell(L, "childList", to, come, gone, JS_NULL);
    return JS_UNDEF;
}
DFN(e_piece)                            /* (html, the element it is to go in, its scripts are to run): a fragment */
{
    struct live *L = DOM(J);
    struct dnode *f = read_piece(J, L, ND(A(1)), A(0), js_to_bool(A(2)));
    return f ? wrap(L, f) : JS_THROWN;
}
DFN(e_content) { SELF_NODE(); if (!n->content && is_tag(n, T_template, L)) { struct dnode *c = new_node(L, N_FRAG, NULL); if (c) from_orphans(L, c), c->host = n, n->content = c; } return n->content ? wrap(L, n->content) : JS_UNDEF; }

static struct sel *sel_arg(js *J, struct live *L, jsv v)        /* NULL: it threw */
{
    char *t = utf8_of(J, v, NULL);
    if (!t)
        return NULL;
    struct sel *s = sel_of(L, t);
    if (!s)
        js_error(J, JS_SYNTAX, "'%s' is not a valid selector", t);
    mem_free(J, t);
    return s;
}
DFN(e_query)
{
    SELF_NODE();
    struct sel *s = sel_arg(J, L, A(0));
    if (!s)
        return JS_THROWN;
    for (struct dnode *q = n->first; q; q = follow_(q, n))
        if (sel_matches(L, s, q, n))
            return wrap(L, q);
    return JS_NULL;
}
DFN(e_query_all)
{
    SELF_NODE();
    struct sel *s = sel_arg(J, L, A(0));
    if (!s)
        return JS_THROWN;
    jsv a = js_array(J);
    for (struct dnode *q = n->first; q; q = follow_(q, n))
        if (sel_matches(L, s, q, n))
            js_push(J, a, wrap(L, q));
    return a;
}
DFN(e_matches) { SELF_ELEM(); struct sel *s = sel_arg(J, L, A(0)); return s ? JS_BOOL(sel_matches(L, s, n, n)) : JS_THROWN; }
DFN(e_closest)
{
    SELF_ELEM();
    struct sel *s = sel_arg(J, L, A(0));
    if (!s)
        return JS_THROWN;
    for (struct dnode *q = n; q; q = q->up)
        if (sel_matches(L, s, q, n))
            return wrap(L, q);
    return JS_NULL;
}
DFN(e_by_tag)
{
    SELF_NODE();
    char b[100];
    int k = js_text(J, A(0), b, sizeof b);
    bool any = k == 1 && b[0] == '*';
    struct name *t = any ? NULL : name_of_(L, b, (size_t)k, true);
    jsv a = js_array(J);
    for (struct dnode *q = n->first; q; q = follow_(q, n))
        if (q->type == N_ELEM && (any || q->tag == t))
            js_push(J, a, wrap(L, q));
    return a;
}
DFN(e_by_class)
{
    SELF_NODE();
    char *w = utf8_of(J, A(0), NULL);
    if (!w)
        return JS_THROWN;
    jsv a = js_array(J);
    for (struct dnode *q = n->first; q; q = follow_(q, n)) {
        if (q->type != N_ELEM)
            continue;
        const char *c = attr_of(q, WORD(L, class));
        bool all = c != NULL, some = false;
        for (const char *s = w; *s && all;) {
            while (is_sp(*s))
                s++;
            const char *e = s;
            while (*e && !is_sp(*e))
                e++;
            if (e > s)
                some = true, all = has_word(c, s, (size_t)(e - s));
            s = e;
        }
        if (all && some)
            js_push(J, a, wrap(L, q));
    }
    mem_free(J, w);
    return a;
}
DFN(e_by_id)
{
    SELF_NODE();
    char *w = utf8_of(J, A(0), NULL);
    if (!w)
        return JS_THROWN;
    struct dnode *r = NULL;
    const char *v;
    for (struct dnode *q = n->first; q && !r && *w; q = follow_(q, n))
        if (q->type == N_ELEM && (v = attr_of(q, WORD(L, id))) && !strcmp(v, w))
            r = q;
    mem_free(J, w);
    return wrap(L, r);
}
DFN(e_create)                           /* (name, svg) */
{
    struct live *L = DOM(J);
    char b[100];
    int k = js_text(J, A(0), b, sizeof b);
    bool svg = js_to_bool(A(1)), ok = k > 0 && is_al(b[0]);
    for (int i = 0; i < k; i++)
        ok &= !is_sp(b[i]) && b[i] != '>' && b[i] != '<' && b[i] != '/' && b[i] != '"';
    if (!ok)
        return js_error(J, JS_ERROR, "InvalidCharacterError: an element can't be called '%s'", b);
    struct dnode *n = new_node(L, N_ELEM, name_of_(L, b, (size_t)k, !svg));
    if (!n)
        return no_room(J);
    n->svg = svg;
    return wrap(L, n);
}
DFN(e_create_text)                      /* (words, a comment) */
{
    struct live *L = DOM(J);
    uint32_t len;
    char *t = utf8_of(J, A(0), &len);
    struct dnode *n = t ? new_node(L, js_to_bool(A(1)) ? N_NOTE : N_TEXT, NULL) : NULL;
    if (!n)
        return JS_THROWN;
    n->text = t, n->len = len;
    return wrap(L, n);
}
DFN(e_create_frag) { struct live *L = DOM(J); struct dnode *n = new_node(L, js_to_bool(A(0)) ? N_DOC : N_FRAG, NULL); return n ? wrap(L, n) : no_room(J); }

/* ---- fields ---- */
DFN(e_field)                            /* what is in it now; undefined: as its attribute or words say */
{
    SELF_ELEM();
    if (n->text)
        return text_v(J, n->text, n->len);
    if (is_tag(n, T_textarea, L))
        return e_text(J, self, 0, NULL);
    const char *v = attr_of(n, WORD(L, value));
    return v ? js_str(J, v, -1) : JS_UNDEF;
}
static void set_field(struct live *L, struct dnode *n, char *t, uint32_t len)
{
    if (!n->text || n->len != len || memcmp(n->text, t, len))
        L->changed++;
    mem_free(L->J, n->text);
    n->text = t, n->len = len;
}
DFN(e_set_field)
{
    SELF_ELEM();
    uint32_t len = 0;
    if (A(0) == JS_UNDEF) {
        mem_free(J, n->text);
        n->text = NULL, n->len = 0, L->changed++;
        return JS_UNDEF;
    }
    char *t = A(0) == JS_NULL ? copy_z(L, "", 0) : utf8_of(J, A(0), &len);
    if (!t)
        return JS_THROWN;
    set_field(L, n, t, len);
    return JS_UNDEF;
}
DFN(e_checked) { SELF_ELEM(); return JS_BOOL(opt_checked(L, n)); }
DFN(e_set_checked)                      /* undefined: as its attribute says */
{
    SELF_ELEM();
    uint8_t c = A(0) == JS_UNDEF ? 0 : js_to_bool(A(0)) ? 2 : 1;
    L->changed += n->checked != c;
    n->checked = c;
    return JS_UNDEF;
}

/* ---- style: the declarations in an attribute, by their names ---- */
static bool next_decl(const char **at, const char **k, int *kn, const char **v, int *vn)
{
    const char *s = *at;
    for (;;) {
        while (is_sp(*s) || *s == ';')
            s++;
        if (!*s)
            return false;
        *k = s;
        while (*s && *s != ':' && *s != ';')
            s++;
        *kn = (int)(s - *k);
        while (*kn && is_sp((*k)[*kn - 1]))
            --*kn;
        if (*s != ':')
            continue;
        s++;
        while (is_sp(*s))
            s++;
        *v = s;
        int deep = 0;
        char q = 0;
        for (; *s && (*s != ';' || deep || q); s++) {
            if (q)
                q = *s == q ? 0 : q;
            else if (*s == '"' || *s == '\'')
                q = *s;
            else if (*s == '(')
                deep++;
            else if (*s == ')')
                deep -= deep > 0;
        }
        *vn = (int)(s - *v);
        while (*vn && is_sp((*v)[*vn - 1]))
            --*vn;
        *at = s;
        return true;
    }
}
static bool decl_is(const char *k, int kn, const char *name)
{
    int i = 0;
    while (i < kn && low1(k[i]) == name[i] && name[i])
        i++;
    return i == kn && !name[i];
}
static jsv style_get(js *J, struct dnode *n, struct live *L, const char *name)
{
    const char *s = attr_of(n, WORD(L, style)), *k, *v;
    int kn, vn;
    jsv r = js_str(J, "", 0);
    while (s && next_decl(&s, &k, &kn, &v, &vn))
        if (decl_is(k, kn, name)) {
            for (int i = vn - 1; i > 0; i--)
                if (v[i] == '!') {
                    vn = i;
                    while (vn && is_sp(v[vn - 1]))
                        vn--;
                    break;
                }
            r = js_str(J, v, vn);
        }
    return r;
}
static void style_put(struct live *L, struct dnode *n, const char *name, const char *val, bool important)
{
    const char *s = attr_of(n, WORD(L, style)), *k, *v;
    int kn, vn;
    bool done = false;
    struct out b = { L, NULL, 0, 0, false };
    while (s && next_decl(&s, &k, &kn, &v, &vn)) {
        bool it = decl_is(k, kn, name);
        if (it && (!*val || done))
            continue;
        if (b.n)
            w_(&b, " ", 1);
        w_(&b, k, (size_t)kn);
        w_(&b, ": ", 2);
        if (it)
            wz(&b, val), wz(&b, important ? " !important" : ""), done = true;
        else
            w_(&b, v, (size_t)vn);
        w_(&b, ";", 1);
    }
    if (!done && *val) {
        if (b.n)
            w_(&b, " ", 1);
        wz(&b, name), w_(&b, ": ", 2), wz(&b, val), wz(&b, important ? " !important;" : ";");
    }
    const char *was = attr_of(n, WORD(L, style));
    if (b.s)
        b.s[b.n] = 0;
    if (was && !strcmp(was, b.s ? b.s : "")) {
        mem_free(L->J, b.s);
        return;
    }
    jsv old = L->telling && was ? js_str(L->J, was, -1) : JS_NULL;
    if (b.s || was)
        put_attr(L, n, WORD(L, style), b.s ? b.s : copy_z(L, "", 0));
    tell(L, "attributes", n, js_str(L->J, "style", 5), JS_NULL, old);
}
/* "backgroundColor" as style sheets have it. false: not such a name. */
static bool css_name(js *J, jsv v, char *out, int cap)
{
    char b[80];
    if (!IS_STR(v) || js_str_len(J, v) > 70)
        return false;
    int n = js_text(J, v, b, sizeof b), k = 0;
    if (!strcmp(b, "cssFloat"))
        return memcpy(out, "float", 6), true;
    if (b[0] == '-' && b[1] == '-')
        return memcpy(out, b, (size_t)n + 1), true;
    if ((b[0] >= 'A' && b[0] <= 'Z') || (b[0] == 'w' && !memcmp(b, "webkit", 6 < n ? 6 : (size_t)n) && n > 6))
        out[k++] = '-';
    for (int i = 0; i < n && k + 3 < cap; i++) {
        if (b[i] >= 'A' && b[i] <= 'Z')
            out[k++] = '-', out[k++] = (char)(b[i] + 32);
        else if ((b[i] >= 'a' && b[i] <= 'z') || b[i] == '-' || (b[i] >= '0' && b[i] <= '9'))
            out[k++] = b[i];
        else
            return false;
    }
    if (k > 1 && out[0] == '-' && out[1] == '-')
        memmove(out, out + 1, (size_t)--k);
    out[k] = 0;
    return k > 0;
}
static bool known_css(const char *s)
{
    static const char all[] = " align-content align-items align-self animation animation-delay animation-duration animation-name appearance aspect-ratio backface-visibility background background-attachment "
        "background-color background-image background-position background-repeat background-size border border-bottom border-bottom-color border-bottom-style border-bottom-width border-collapse border-color "
        "border-left border-left-color border-left-style border-left-width border-radius border-right border-right-color border-right-style border-right-width border-spacing border-style border-top border-top-color "
        "border-top-style border-top-width border-width bottom box-shadow box-sizing caption-side clear clip clip-path color column-count column-gap columns content cursor direction display filter flex flex-basis "
        "flex-direction flex-flow flex-grow flex-shrink flex-wrap float font font-family font-size font-style font-variant font-weight gap grid grid-area grid-column grid-row grid-template grid-template-areas "
        "grid-template-columns grid-template-rows height hyphens inset justify-content justify-items justify-self left letter-spacing line-height list-style list-style-image list-style-position list-style-type margin "
        "margin-bottom margin-left margin-right margin-top max-height max-width min-height min-width object-fit object-position opacity order outline outline-color outline-offset outline-style outline-width overflow "
        "overflow-wrap overflow-x overflow-y padding padding-bottom padding-left padding-right padding-top perspective place-content place-items pointer-events position quotes resize right row-gap scroll-behavior "
        "table-layout text-align text-decoration text-indent text-overflow text-shadow text-transform top touch-action transform transform-origin transform-style transition transition-delay transition-duration "
        "transition-property transition-timing-function unicode-bidi user-select vertical-align visibility white-space width will-change word-break word-spacing word-wrap writing-mode z-index zoom ";
    size_t n = strlen(s);
    for (const char *p = all + 1, *e; *p; p = e + 1) {
        for (e = p; *e != ' '; e++)
            ;
        if ((size_t)(e - p) == n && !memcmp(p, s, n))
            return true;
    }
    return false;
}
static bool style_magic_get(js *J, jsv o, jsv name, jsv *v)
{
    char k[120];
    struct dnode *n = js_data(o, K_STYLE);
    if (!n || !css_name(J, name, k, sizeof k) || (!known_css(k) && !(k[0] == '-' && k[1] == '-')))
        return false;
    *v = style_get(J, n, DOM(J), k);
    return true;
}
static bool style_magic_set(js *J, jsv o, jsv name, jsv v)
{
    char k[120];
    struct dnode *n = js_data(o, K_STYLE);
    if (!n || !css_name(J, name, k, sizeof k) || !known_css(k))
        return false;
    char *t = IS_NIL(v) ? copy_z(DOM(J), "", 0) : utf8_of(J, v, NULL);
    if (t)
        style_put(DOM(J), n, k, t, false);
    mem_free(J, t);
    return true;
}
DFN(e_style) { struct live *L = DOM(J); struct dnode *n = ND(A(0)); return n ? js_make(J, js_get(J, L->protos, "#style"), K_STYLE, n) : JS_NULL; }
DFN(e_style_get)
{
    struct dnode *n = js_data(A(0), K_STYLE);
    char k[120];
    return n && css_name(J, A(1), k, sizeof k) ? style_get(J, n, DOM(J), k) : js_str(J, "", 0);
}
DFN(e_style_put)
{
    struct dnode *n = js_data(A(0), K_STYLE);
    char k[120];
    char *t = IS_NIL(A(2)) ? copy_z(DOM(J), "", 0) : utf8_of(J, A(2), NULL);
    if (!t)
        return JS_THROWN;
    if (n && css_name(J, A(1), k, sizeof k))
        style_put(DOM(J), n, k, t, js_to_bool(A(3)));
    mem_free(J, t);
    return JS_UNDEF;
}
DFN(e_style_names)
{
    struct dnode *n = js_data(A(0), K_STYLE);
    jsv a = js_array(J);
    const char *s = n ? attr_of(n, WORD(DOM(J), style)) : NULL, *k, *v;
    int kn, vn;
    while (s && next_decl(&s, &k, &kn, &v, &vn))
        js_push(J, a, js_str(J, k, kn));
    return a;
}

/* ---- where things are ---- */
DFN(e_box)                              /* [x, y, w, h] on the page, or null */
{
    struct live *L = DOM(J);
    struct dnode *n = ND(A(0));
    int32_t r[4];
    if (!n || !in_page(L, n))
        return JS_NULL;
    if (L->changed != L->written)
        L->api.lay_out(L->api.ctx);
    if (n->end <= n->start || !L->api.box(L->api.ctx, n->start, n->end, r))
        return JS_NULL;
    jsv a = js_array(J);
    for (int i = 0; i < 4; i++)
        js_push(J, a, js_num(r[i]));
    return a;
}
DFN(e_view)
{
    struct live *L = DOM(J);
    int32_t v[7] = { 0 };
    if (js_to_bool(A(0)) && L->changed != L->written)
        L->api.lay_out(L->api.ctx);
    L->api.view(L->api.ctx, v);
    jsv a = js_array(J);
    for (int i = 0; i < 7; i++)
        js_push(J, a, js_num(v[i]));
    return a;
}
DFN(e_scroll) { struct live *L = DOM(J); L->api.scroll(L->api.ctx, js_to_int(J, A(0))); return JS_UNDEF; }
DFN(e_focus) { struct live *L = DOM(J); struct dnode *n = ND(A(0)); L->api.focus(L->api.ctx, n && n->end > n->start ? (int32_t)n->start : -1); return JS_UNDEF; }

/* ---- the world outside ---- */
DFN(e_ask)                              /* (address, method, head, body: words or bytes, a script) */
{
    struct live *L = DOM(J);
    char *u = utf8_of(J, A(0), NULL), *m = u ? utf8_of(J, A(1), NULL) : NULL, *h = m ? utf8_of(J, A(2), NULL) : NULL, *b = NULL;
    uint32_t n = 0;
    if (h && IS_OBJ(A(3)) && SUB(A(3)) == O_BYTES) {
        struct obj *o = OBJ(A(3)), *f = o->u.y.buf ? o->u.y.buf : o;
        n = o->u.y.len;
        if (f->u.y.at && (b = mem(J, n + 1, false)))
            memcpy(b, f->u.y.at + o->u.y.off, n);
    } else if (h && !IS_NIL(A(3))) {
        b = utf8_of(J, A(3), &n);
    }
    int id = ++L->next_ask;
    if (h)
        L->api.ask(L->api.ctx, id, u, m, h, b, (int)n, js_to_bool(A(4)));
    mem_free(J, u), mem_free(J, m), mem_free(J, h), mem_free(J, b);
    return h ? js_num(id) : JS_THROWN;
}
DFN(e_drop) { struct live *L = DOM(J); L->api.drop(L->api.ctx, js_to_int(J, A(0))); return JS_UNDEF; }
DFN(e_go)                               /* (how, address, what is posted, its type) */
{
    struct live *L = DOM(J);
    char *u = utf8_of(J, A(1), NULL), *p = u && !IS_NIL(A(2)) ? utf8_of(J, A(2), NULL) : NULL, *t = p && !IS_NIL(A(3)) ? utf8_of(J, A(3), NULL) : NULL;
    if (!u)
        return JS_THROWN;
    L->api.go(L->api.ctx, js_to_int(J, A(0)), u, p, t);
    mem_free(J, u), mem_free(J, p), mem_free(J, t);
    return JS_UNDEF;
}
DFN(e_address)
{
    struct live *L = DOM(J);
    char *u = utf8_of(J, A(0), NULL);
    if (!u)
        return JS_THROWN;
    L->api.address(L->api.ctx, u, js_to_bool(A(1)));
    mem_free(J, u);
    return JS_UNDEF;
}
DFN(e_dialog)                           /* (kind, words, answer): false, or true, or what was typed */
{
    struct live *L = DOM(J);
    char w[1200], a[260];
    int kind = js_to_int(J, A(0));
    js_text(J, A(1), w, sizeof w);
    js_text(J, IS_NIL(A(2)) ? js_str(J, "", 0) : A(2), a, sizeof a);
    uint64_t t0 = J->clock ? J->clock() : 0;
#ifndef JS_HOST
    __asm__ volatile("" ::: "v8", "v9", "v10", "v11", "v12", "v13", "v14", "v15");    /* (other programs go on meanwhile) */
#endif
    bool ok = L->api.dialog(L->api.ctx, kind, w, a, sizeof a);
    if (J->until)
        J->until += J->clock() - t0;            /* (the reader's time isn't the script's) */
    return kind == LIVE_PROMPT ? ok ? js_str(J, a, -1) : JS_NULL : JS_BOOL(ok);
}
DFN(e_words)                            /* (which, words) */
{
    struct live *L = DOM(J);
    enum { ROOM = 70000 };
    char *in = utf8_of(J, IS_NIL(A(1)) ? js_str(J, "", 0) : A(1), NULL), *o = in ? mem(J, ROOM, false) : NULL;
    if (!o)
        return JS_THROWN;
    int n = L->api.words(L->api.ctx, js_to_int(J, A(0)), in, o, ROOM);
    jsv r = js_str(J, o, n > 0 ? n : 0);
    mem_free(J, in), mem_free(J, o);
    return r;
}
DFN(e_count) { return js_num(DOM(J)->changed); }
DFN(e_want) { DOM(J)->telling = js_to_bool(A(0)); return JS_UNDEF; }
DFN(e_fresh)                            /* the scripts that have come */
{
    struct live *L = DOM(J);
    jsv a = js_array(J);
    for (uint32_t i = 0; i < L->nfresh; i++)
        js_push(J, a, wrap(L, L->fresh[i]));
    L->nfresh = 0;
    return a;
}
DFN(e_run)                              /* (source, its name): true, or false: it threw and has been reported */
{
    struct live *L = DOM(J);
    char name[200];
    uint32_t n;
    char *t = utf8_of(J, A(0), &n);
    if (!t)
        return JS_THROWN;
    js_text(J, A(1), name, sizeof name);
    jsv r = run_source(J, t, (int)n, name);
    if (r == JS_THROWN) {
        if (J->halt) {
            mem_free(J, t);
            return JS_THROWN;
        }
        jsv e = js_take_error(J), h = js_get(J, L->hook, "threw");
        if (js_is_fn(h) && js_call(J, h, JS_UNDEF, 1, &e) == JS_THROWN)
            js_report_error(J);
    }
    mem_free(J, t);
    return JS_BOOL(r != JS_THROWN);
}
DFN(e_report)                           /* (an error, the page has dealt with it) */
{
    DOM(J)->errors++;
    if (!js_to_bool(A(1)))
        js_throw(J, A(0)), js_report_error(J);
    return JS_UNDEF;
}
DFN(e_bytes_text)                       /* bytes as UTF-8 */
{
    if (!IS_OBJ(A(0)) || SUB(A(0)) != O_BYTES)
        return js_str(J, "", 0);
    struct obj *o = OBJ(A(0)), *b = o->u.y.buf ? o->u.y.buf : o;
    const char *t = (const char *)b->u.y.at + o->u.y.off;
    uint32_t n = o->u.y.len;
    if (n >= 3 && !memcmp(t, "\xef\xbb\xbf", 3))
        t += 3, n -= 3;
    return js_str(J, t, (int)n);
}
DFN(e_text_bytes)
{
    uint32_t n;
    char *t = utf8_of(J, A(0), &n);
    if (!t)
        return JS_THROWN;
    struct obj *o = new_buffer(J, n);
    if (o)
        memcpy(o->u.y.at, t, n);
    mem_free(J, t);
    return o ? OBJ_V(o) : JS_THROWN;
}

static void node_methods(js *J, jsv o, bool all)
{
    static const struct { const char *name; js_native f; int8_t n; } m[] = {
        { "insertBefore", e_insert, 2 }, { "removeChild", e_remove_child, 1 }, { "replaceChild", e_replace_child, 2 }, { "cloneNode", e_clone, 1 }, { "contains", e_contains, 1 },
        { "compareDocumentPosition", e_order, 1 }, { "remove", e_remove, 0 }, { "querySelector", e_query, 1 }, { "_all", e_query_all, 1 }, { "_tags", e_by_tag, 1 }, { "_classes", e_by_class, 1 },
        { "getElementById", e_by_id, 1 },
        { "getAttribute", e_attr, 1 }, { "setAttribute", e_set_attr, 2 }, { "removeAttribute", e_drop_attr, 1 }, { "hasAttribute", e_has_attr, 1 }, { "getAttributeNames", e_attr_names, 0 },
        { "matches", e_matches, 1 }, { "closest", e_closest, 1 }, { "_field", e_field, 0 }, { "_setField", e_set_field, 1 }, { "_checked", e_checked, 0 }, { "_setChecked", e_set_checked, 1 },
        { "_content", e_content, 0 }, { "_top", e_top, 0 }, { "_svg", e_is_svg, 0 },
    };
    static const struct { const char *name; js_native get, set; } g[] = {
        { "parentNode", e_parent, NULL }, { "parentElement", e_parent_elem, NULL }, { "firstChild", e_first, NULL }, { "lastChild", e_last, NULL }, { "nextSibling", e_next, NULL },
        { "previousSibling", e_prev, NULL }, { "nodeType", e_type, NULL }, { "nodeName", e_name, NULL }, { "isConnected", e_connected, NULL }, { "nodeValue", e_value, e_set_value },
        { "textContent", e_text, e_set_text }, { "_nodes", e_nodes, NULL },
        { "firstElementChild", e_first_elem, NULL }, { "lastElementChild", e_last_elem, NULL }, { "nextElementSibling", e_next_elem, NULL }, { "previousElementSibling", e_prev_elem, NULL },
        { "childElementCount", e_child_count, NULL }, { "_children", e_children, NULL }, { "tagName", e_name, NULL }, { "localName", e_local, NULL }, { "innerHTML", e_html, e_set_html }, { "_outer", e_outer, NULL },
        { "data", e_value, e_set_value },
    };
    (void)all;
    for (unsigned i = 0; i < sizeof m / sizeof m[0]; i++)
        js_method(J, o, m[i].name, m[i].f, m[i].n);
    for (unsigned i = 0; i < sizeof g / sizeof g[0]; i++)
        js_getset(J, o, g[i].name, g[i].get, g[i].set);
}

/* ---- for the browser ---- */
static uint64_t live_clock_0(void) { return 0; }
static int64_t (*date_ms)(void);
static double date_now(void) { return (double)date_ms(); }

struct live *live_new(void *m, size_t size, const struct live_api *api, const char *url, const char *html, size_t n, bool latin1, size_t stack)
{
    struct live *L = m;
    size_t own = (sizeof *L + 15) & ~(size_t)15;
    if (size < (6u << 20))
        return NULL;
    memset(L, 0, sizeof *L);
    L->api = *api;
    L->latin1 = latin1;
    L->scripts_on = true;
    js *J = L->J = js_new((uint8_t *)m + own, size - own);
    if (!J)
        return NULL;
    L->protos = L->hook = JS_UNDEF;
    js_host(J, L);
    js_stack(J, stack);
    js_report(J, api->say, api->ctx);
    js_limits(J, api->clock ? api->clock : live_clock_0, 5000);
    date_ms = api->now_ms;
    js_set_date(J, date_now, api->minutes_east);
    js_set_random(J, api->clock ? api->clock() : 1);
    for (size_t i = 0; url[i] && i + 1 < sizeof L->url; i++)
        L->url[i] = url[i];
    static const char *const words[] = { NULL,
#define X(w) #w,
        TAGS(X)
#undef X
        "class" };
    for (int i = 1; i < T_count; i++)
        if (!(L->t[i] = name_z(L, words[i])))
            return NULL;
    J->mroots = dom_roots;
    J->mtrace[K_NODE] = trace_node;
    js_gone(J, K_NODE, node_gone);
    js_magic(J, K_STYLE, style_magic_get, style_magic_set);
    if (!(L->doc = new_node(L, N_DOC, NULL)))
        return NULL;
    from_orphans(L, L->doc);
    if (n >= 3 && !memcmp(html, "\xef\xbb\xbf", 3))
        html += 3, n -= 3;
    read_into(L, L->doc, html, n, true);

    jsv N = js_object(J), g = js_global(J);
    js_set(J, g, "__n", N);
    static const struct { const char *name; js_native f; int8_t n; } fn[] = {
        { "create", e_create, 2 }, { "text", e_create_text, 2 }, { "frag", e_create_frag, 1 }, { "piece", e_piece, 2 }, { "style", e_style, 1 }, { "styleGet", e_style_get, 2 }, { "stylePut", e_style_put, 4 },
        { "styleNames", e_style_names, 1 }, { "box", e_box, 1 }, { "view", e_view, 1 }, { "scroll", e_scroll, 1 }, { "focus", e_focus, 1 }, { "ask", e_ask, 5 }, { "drop", e_drop, 1 }, { "go", e_go, 4 },
        { "address", e_address, 2 }, { "dialog", e_dialog, 3 }, { "words", e_words, 2 }, { "tell", e_want, 1 }, { "fresh", e_fresh, 0 }, { "run", e_run, 2 }, { "report", e_report, 1 },
        { "bytesText", e_bytes_text, 1 }, { "textBytes", e_text_bytes, 1 }, { "count", e_count, 0 },
    };
    for (unsigned i = 0; i < sizeof fn / sizeof fn[0]; i++)
        js_method(J, N, fn[i].name, fn[i].f, fn[i].n);
    jsv node = js_object(J);
    js_set(J, N, "node", node);
    node_methods(J, node, true);
    js_set(J, N, "url", js_str(J, L->url, -1));
    L->protos = js_object(J), js_set(J, N, "protos", L->protos);
    L->hook = js_object(J), js_set(J, N, "hook", L->hook);
    if (!js_eval(J, livelib, (int)sizeof livelib - 1, "live"))
        return NULL;
    jsv d = wrap(L, L->doc);
    hook(L, "begin", 1, &d);
    L->errors = 0;
    L->written = L->changed - 1;
    return L;
}
void live_start(struct live *L)
{
    L->started = L->scripts_on = true;
    new_scripts(L, L->doc);
    hook(L, "start", 0, NULL);
    while (js_jobs(L->J))
        ;
}
int live_step(struct live *L)
{
    js *J = L->J;
    while (js_jobs(J) && !J->halt)
        ;
    jsv r = hook(L, "step", 0, NULL);
    while (js_jobs(J) && !J->halt)
        ;
    if (J->halt)
        L->halted = true;
    tidy(L);
    return IS_NUM(r) ? js_to_int(J, r) : -1;
}
bool live_changed(const struct live *L) { return L->changed != L->written; }
const char *live_html(struct live *L, size_t *n)
{
    struct out b = { L, L->html, 0, L->html_cap, false };
    write_tree(&b, L->doc, false, true);
    L->html = b.s, L->html_cap = b.cap;
    L->html_n = b.n;
    L->written = L->changed;
    *n = b.n;
    return b.bad ? NULL : b.s;
}
bool live_loading(const struct live *L) { return js_to_bool(js_get(L->J, L->hook, "loading")); }
bool live_stuck(const struct live *L) { return L->halted || L->J->stuck; }
int live_errors(const struct live *L) { return L->errors; }
size_t live_words(const struct live *L)
{
    size_t k = 0;
    for (struct dnode *n = L->doc; n; n = follow_(n, L->doc))
        if (n->type == N_TEXT && n->up && !(n->up->type == N_ELEM && is_raw_(L, n->up->tag)) && !is_tag(n->up, T_noscript, L))
            for (uint32_t i = 0; i < n->len; i++)
                k += !is_sp(n->text[i]);
    return k;
}
static bool said_no(struct live *L, jsv r)
{
    while (js_jobs(L->J) && !L->J->halt)
        ;
    return r == JS_TRUE;
}
bool live_mouse(struct live *L, const char *type, int32_t at, int x, int y, int mods, int button)
{
    js *J = L->J;
    struct dnode *n = at_place(L, at);
    jsv a[] = { js_str(J, type, -1), wrap(L, n), js_num(x), js_num(y), js_num(mods), js_num(button) };
    return said_no(L, hook(L, "mouse", 6, a));
}
bool live_key(struct live *L, const char *type, int32_t at, int key, int mods)
{
    js *J = L->J;
    jsv a[] = { js_str(J, type, -1), wrap(L, at_place(L, at)), js_num(key), js_num(mods) };
    return said_no(L, hook(L, "key", 4, a));
}
static struct dnode *field_at(struct live *L, int32_t at)
{
    struct dnode *n = at_place(L, at);
    while (n && !is_tag(n, T_input, L) && !is_tag(n, T_textarea, L) && !is_tag(n, T_select, L) && !is_tag(n, T_button, L))
        n = n->up;
    return n;
}
void live_typed(struct live *L, int32_t at, const char *value, bool checked, int chosen)
{
    struct dnode *n = field_at(L, at);
    if (!n)
        return;
    uint32_t was = L->changed, seen = L->written;       /* (the browser has drawn that itself) */
    if (is_tag(n, T_select, L)) {
        int k = 0;
        for (struct dnode *q = n->first; q; q = follow_(q, n))
            if (is_tag(q, T_option, L))
                q->checked = k++ == chosen ? 2 : 1;
    } else if (is_box(L, n)) {
        n->checked = checked ? 2 : 1;
    } else {
        char *t = copy_z(L, value, strlen(value));
        if (t)
            set_field(L, n, t, (uint32_t)strlen(value));
    }
    L->changed = was, L->written = seen;
    jsv a[] = { wrap(L, n) };
    hook(L, "typed", 1, a);
    said_no(L, JS_UNDEF);
}
void live_settled(struct live *L, int32_t at)
{
    jsv a[] = { wrap(L, field_at(L, at)) };
    if (a[0] != JS_NULL)
        hook(L, "settled", 1, a), said_no(L, JS_UNDEF);
}
void live_focus(struct live *L, int32_t at, bool in)
{
    jsv a[] = { wrap(L, field_at(L, at)), JS_BOOL(in) };
    hook(L, "focus", 2, a), said_no(L, JS_UNDEF);
}
void live_submit(struct live *L, int32_t field, bool button)
{
    jsv a[] = { wrap(L, field_at(L, field)), JS_BOOL(button) };
    hook(L, "submit", 2, a), said_no(L, JS_UNDEF);
}
void live_scrolled(struct live *L) { hook(L, "scrolled", 0, NULL); }
void live_sized(struct live *L) { hook(L, "sized", 0, NULL); }
void live_hash(struct live *L, const char *url)
{
    jsv a[] = { js_str(L->J, url, -1) };
    hook(L, "hash", 1, a), said_no(L, JS_UNDEF);
}
void live_moved(struct live *L, const char *url, int state)
{
    jsv a[] = { js_str(L->J, url, -1), js_num(state) };
    hook(L, "moved", 2, a), said_no(L, JS_UNDEF);
}
int32_t live_focused(struct live *L)
{
    struct dnode *n = ND(js_get(L->J, L->hook, "focal"));
    return n && in_page(L, n) && n->end > n->start ? (int32_t)n->start : -1;
}
#ifndef JS_HOST
/* An application's own stack is too small for the engine: f(arg) on another. */
__asm__(".text\n.global live_on\n.type live_on, %function\nlive_on:\n"
        "stp x29, x30, [sp, #-16]!\nmov x29, sp\nmov sp, x2\nmov x9, x0\nmov x0, x1\nblr x9\n"
        "mov sp, x29\nldp x29, x30, [sp], #16\nret\n.size live_on, .-live_on\n");
#endif
void live_reply(struct live *L, int id, int status, const char *url, const char *head, int head_n, const char *body, size_t n)
{
    js *J = L->J;
    bool first = enter_js(J, (uint8_t *)__builtin_frame_address(0) + 256);
    struct obj *b = new_buffer(J, (double)n);
    if (b && n)
        memcpy(b->u.y.at, body, n);
    jsv a[] = { js_num(id), js_num(b ? status : 0), js_str(J, url, -1), js_str(J, head, head_n), b ? OBJ_V(b) : JS_NULL };
    leave_js(J, first);
    hook(L, "reply", 5, a), said_no(L, JS_UNDEF);
}
