/* Navigator's live pages: the tree of nodes, made from HTML and written
 * out as HTML again; selectors; and what the scripts' side (live.js) asks
 * of them. Original code, from the HTML and DOM Living Standards and
 * Selectors Level 4. Part of live.c: see live.h.
 *
 * Nodes live in the engine's memory but aren't its cells. A node's object
 * for scripts is made when one is first asked for, and lives as long as
 * the tree it is in does, or a script holds any object of that tree;
 * trees that are in no page and that no script holds go at live_step. */

enum { N_ELEM = 1, N_TEXT = 3, N_NOTE = 8, N_DOC = 9, N_TYPE = 10, N_FRAG = 11 };
enum { K_NODE = 1, K_STYLE = 2 };

struct name { struct name *next; uint32_t hash; uint16_t id, len; char s[]; };
struct attr { struct name *name; char *v; };
struct dnode {
    uint8_t type;
    uint8_t checked;                    /* a box or an <option>: 1 no, 2 yes; 0: as its attribute says */
    bool begun;                         /* a <script>: it has run, or never will */
    bool svg;                           /* its name keeps its capitals */
    uint16_t nattrs, room;
    struct name *tag;
    struct attr *attrs;
    struct dnode *up, *first, *last;
    struct dnode *prev, *next;           /* beside it; the top of a tree that is in no page: the others of those */
    struct dnode *content, *host;        /* a <template>'s contents; whose they are */
    char *text;                         /* text, notes; a field: what is in it now (NULL: what its attribute says) */
    uint32_t len;
    uint32_t start, end;                /* where it was in the last HTML; 0, 0: nowhere */
    uint32_t seen;                      /* a tree's top: the last sweep that came by */
    jsv wrap;                           /* its object, or 0 */
};

/* names asked for here */
#define TAGS(X) X(html) X(head) X(body) X(title) X(meta) X(link) X(style) X(script) X(base) X(template) X(noscript) X(p) X(li) X(ul) X(ol) X(menu) \
    X(dd) X(dt) X(dl) X(option) X(optgroup) X(select) X(table) X(thead) X(tbody) X(tfoot) X(tr) X(td) X(th) X(caption) X(colgroup) X(col) X(a) X(button) \
    X(br) X(img) X(input) X(hr) X(area) X(embed) X(source) X(track) X(wbr) X(param) X(textarea) X(xmp) X(iframe) X(noembed) X(noframes) X(plaintext) X(svg) X(math) \
    X(div) X(form) X(h1) X(h2) X(h3) X(h4) X(h5) X(h6) X(section) X(article) X(aside) X(header) X(footer) X(nav) X(main) X(figure) X(figcaption) X(address) \
    X(blockquote) X(center) X(pre) X(fieldset) X(details) X(summary) X(hgroup) X(dialog) X(frame) X(image) \
    X(id) X(type) X(value) X(checked) X(selected) X(disabled) X(src) X(hidden) X(dir) X(slot) X(search) X(listing) X(video) X(audio) X(canvas) X(object)
enum {
    T_none,
#define X(n) T_##n,
    TAGS(X)
#undef X
    T_class, T_count
};

struct sel;
struct live {
    js *J;
    struct live_api api;
    struct dnode *doc, *orphans;
    struct name *names[256];
    struct name *t[T_count];
    jsv protos;                         /* an object: a tag's prototype */
    jsv hook;                           /* an object: live.js's functions for here */
    uint32_t changed, written;          /* how often the tree has; at the last HTML */
    uint32_t sweep;
    char *html;
    size_t html_n, html_cap;
    bool no_words, latin1, started, halted, telling, quiet;       /* quiet: changes are not to be told (the parser's) */
    bool scripts_on;                    /* <noscript> isn't shown */
    int errors, next_ask;
    struct dnode **fresh;                /* scripts that have come into the page and are to run */
    uint32_t nfresh, fresh_room;
    struct sel *sels[16];
    uint32_t sel_turn;
    char url[2048];
};
#define DOM(J) ((struct live *)js_host_of(J))
#define WORD(L, x) ((L)->t[T_##x])

static bool is_sp(char c) { return c == ' ' || c == '\n' || c == '\t' || c == '\r' || c == '\f'; }
static char low1(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static bool is_al(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
static bool is_tag(const struct dnode *n, int t, const struct live *L) { return n && n->type == N_ELEM && n->tag == L->t[t]; }

/* ---- names ---- */
static struct name *name_of_(struct live *L, const char *s, size_t n, bool lower)
{
    uint32_t h = 5381;
    n = n > 1000 ? 1000 : n;
    for (size_t i = 0; i < n; i++)
        h = h * 33 + (uint8_t)(lower ? low1(s[i]) : s[i]);
    struct name **at = &L->names[h & 255];
    for (struct name *p = *at; p; p = p->next)
        if (p->hash == h && p->len == n) {
            size_t i = 0;
            while (i < n && p->s[i] == (lower ? low1(s[i]) : s[i]))
                i++;
            if (i == n)
                return p;
        }
    struct name *p = mem(L->J, sizeof *p + n + 1, false);
    if (!p)
        return L->t[T_div];
    p->hash = h, p->len = (uint16_t)n;
    for (size_t i = 0; i < n; i++)
        p->s[i] = lower ? low1(s[i]) : s[i];
    p->next = *at;
    return *at = p;
}
static struct name *name_z(struct live *L, const char *s) { return name_of_(L, s, strlen(s), true); }

/* ---- text between here and the scripts ---- */
static char *utf8_of(js *J, jsv v, uint32_t *len)       /* in the engine's memory, with a NUL; NULL: it threw */
{
    jsv s = js_to_str(J, v);
    if (s == JS_THROWN)
        return NULL;
    int n;
    const uint16_t *c = js_chars(J, s, &n);
    uint32_t m = 0;
    for (int i = 0; i < n; i++)
        m += c[i] < 0x80 ? 1 : c[i] < 0x800 ? 2 : 3;
    char *o = mem(J, m + 4, false);
    if (!o) {
        no_room(J);
        return NULL;
    }
    c = js_chars(J, s, &n);
    uint32_t k = 0;
    for (int i = 0; i < n; i++) {
        uint32_t u = c[i];
        if (u >= 0xd800 && u < 0xdc00 && i + 1 < n && c[i + 1] >= 0xdc00 && c[i + 1] < 0xe000)
            u = 0x10000 + ((u - 0xd800) << 10) + (c[++i] - 0xdc00u);
        else if (u >= 0xd800 && u < 0xe000)
            u = 0xfffd;
        k += (uint32_t)put8(o + k, u);
    }
    o[k] = 0;
    if (len)
        *len = k;
    return o;
}
static char *copy_z(struct live *L, const char *s, size_t n)
{
    char *o = mem(L->J, n + 1, false);
    if (o)
        memcpy(o, s, n), o[n] = 0;
    return o;
}
static jsv text_v(js *J, const char *s, size_t n) { return js_str(J, s ? s : "", s ? (int)n : 0); }

/* ---- the tree ---- */
static struct dnode *new_node(struct live *L, int type, struct name *tag)
{
    struct dnode *n = mem(L->J, sizeof *n, false);
    if (!n)
        return NULL;
    n->type = (uint8_t)type, n->tag = tag;
    n->next = L->orphans;
    if (L->orphans)
        L->orphans->prev = n;
    L->orphans = n;
    return n;
}
static void from_orphans(struct live *L, struct dnode *n)
{
    if (n->prev)
        n->prev->next = n->next;
    else
        L->orphans = n->next;
    if (n->next)
        n->next->prev = n->prev;
    n->prev = n->next = NULL;
}
static struct dnode *top_of(struct dnode *n)
{
    for (;;)
        if (n->up)
            n = n->up;
        else if (n->host)
            n = n->host;
        else
            return n;
}
static bool in_page(const struct live *L, struct dnode *n)
{
    while (n->up)
        n = n->up;
    return n == L->doc;
}
static bool holds_node(const struct dnode *a, const struct dnode *n)
{
    for (; n; n = n->up ? n->up : n->host)
        if (n == a)
            return true;
    return false;
}
static struct dnode *past(const struct dnode *n, const struct dnode *top)         /* past n and what is in it */
{
    while (n != top) {
        if (n->next)
            return n->next;
        n = n->up;
        if (!n)
            return NULL;
    }
    return NULL;
}
static struct dnode *follow_(const struct dnode *n, const struct dnode *top) { return n->first ? n->first : past(n, top); }

static void link_in(struct live *L, struct dnode *up, struct dnode *n, struct dnode *before)      /* n: the top of its own tree */
{
    from_orphans(L, n);
    n->up = up;
    n->next = before;
    n->prev = before ? before->prev : up->last;
    if (n->prev)
        n->prev->next = n;
    else
        up->first = n;
    if (before)
        before->prev = n;
    else
        up->last = n;
    L->changed++;
}
static void take_node_out(struct live *L, struct dnode *n)
{
    struct dnode *up = n->up;
    if (!up)
        return;
    if (n->prev)
        n->prev->next = n->next;
    else
        up->first = n->next;
    if (n->next)
        n->next->prev = n->prev;
    else
        up->last = n->prev;
    n->up = n->prev = NULL;
    n->next = L->orphans;
    if (L->orphans)
        L->orphans->prev = n;
    L->orphans = n;
    L->changed++;
}

static void free_node(struct live *L, struct dnode *n)
{
    js *J = L->J;
    for (int i = 0; i < n->nattrs; i++)
        mem_free(J, n->attrs[i].v);
    mem_free(J, n->attrs), mem_free(J, n->text);
    if (n->wrap)
        js_set_data(n->wrap, NULL);
    mem_free(J, n);
}
static void free_tree(struct live *L, struct dnode *top)         /* out of every list already */
{
    struct dnode *n = top;
    while (n) {
        if (n->content) {
            struct dnode *c = n->content;
            n->content = NULL;
            free_tree(L, c);
        }
        if (n->first) {
            n = n->first;
            continue;
        }
        while (n && !n->first) {
            struct dnode *up = n == top ? NULL : n->up, *next = n == top ? NULL : n->next;
            free_node(L, n);
            if (up)
                up->first = next;
            n = next ? next : up;
            if (next)
                break;
        }
    }
}

/* The sweep: every object of a tree that one of is held, and the page's. */
static void mark_tree(struct live *L, struct dnode *top)
{
    js *J = L->J;
    if (top->seen == L->sweep)
        return;
    top->seen = L->sweep;
    for (struct dnode *n = top; n; n = follow_(n, top)) {
        if (n->wrap)
            mark_v(J, n->wrap);
        if (n->content)
            mark_tree(L, n->content);
    }
}
static void trace_node(js *J, void *data)
{
    if (data)
        mark_tree(DOM(J), top_of(data));
}
static void dom_roots(js *J)
{
    struct live *L = DOM(J);
    if (!L)
        return;
    L->sweep++;
    mark_v(J, L->protos), mark_v(J, L->hook);
    if (L->doc)
        mark_tree(L, L->doc);
    for (uint32_t i = 0; i < L->nfresh; i++)
        mark_tree(L, top_of(L->fresh[i]));
}
static void node_gone(js *J, void *data)
{
    if (data)
        ((struct dnode *)data)->wrap = 0;
}
static bool is_held(const struct dnode *top)
{
    for (const struct dnode *n = top; n; n = follow_(n, top))
        if (n->wrap || (n->content && is_held(n->content)))
            return true;
    return false;
}
static void tidy(struct live *L)                /* when no script runs: trees nobody can reach go */
{
    for (struct dnode *n = L->orphans, *next; n; n = next) {
        next = n->next;
        bool queued = false;
        for (uint32_t i = 0; i < L->nfresh; i++)
            queued |= top_of(L->fresh[i]) == n;
        if (n != L->doc && !queued && !is_held(n))
            from_orphans(L, n), free_tree(L, n);
    }
}

/* ---- attributes ---- */
static const char *attr_of(const struct dnode *n, const struct name *a)
{
    for (int i = 0; i < n->nattrs; i++)
        if (n->attrs[i].name == a)
            return n->attrs[i].v;
    return NULL;
}
static bool put_attr(struct live *L, struct dnode *n, struct name *a, char *v)   /* v: the node's from now on */
{
    if (!v)
        return false;
    for (int i = 0; i < n->nattrs; i++)
        if (n->attrs[i].name == a) {
            mem_free(L->J, n->attrs[i].v);
            n->attrs[i].v = v;
            L->changed++;
            return true;
        }
    if (n->nattrs == n->room) {
        uint32_t m = n->room ? n->room * 2u : 4;
        if (m > 60000 || !grow(L->J, &n->attrs, n->nattrs * sizeof *n->attrs, m * sizeof *n->attrs)) {
            mem_free(L->J, v);
            return false;
        }
        n->room = (uint16_t)m;
    }
    n->attrs[n->nattrs].name = a, n->attrs[n->nattrs++].v = v;
    L->changed++;
    return true;
}
static void drop_attr(struct live *L, struct dnode *n, const struct name *a)
{
    for (int i = 0; i < n->nattrs; i++)
        if (n->attrs[i].name == a) {
            mem_free(L->J, n->attrs[i].v);
            memmove(n->attrs + i, n->attrs + i + 1, (size_t)(n->nattrs - i - 1) * sizeof *n->attrs);
            n->nattrs--;
            L->changed++;
            return;
        }
}
static bool has_word(const char *s, const char *w, size_t n)    /* one of the words in s */
{
    while (s && *s) {
        while (is_sp(*s))
            s++;
        const char *e = s;
        while (*e && !is_sp(*e))
            e++;
        if ((size_t)(e - s) == n && n && !memcmp(s, w, n))
            return true;
        s = e;
    }
    return false;
}

/* ---- reading HTML ---- */
static bool is_void_(const struct live *L, const struct name *t)
{
    static const uint8_t v[] = { T_br, T_img, T_input, T_hr, T_meta, T_link, T_base, T_area, T_embed, T_source, T_track, T_wbr, T_param, T_col, T_frame, T_image };
    for (unsigned i = 0; i < sizeof v; i++)
        if (t == L->t[v[i]])
            return true;
    return false;
}
static bool is_raw_(const struct live *L, const struct name *t)         /* what is in it is words, whatever it looks like */
{
    static const uint8_t v[] = { T_script, T_style, T_xmp, T_iframe, T_noembed, T_noframes, T_plaintext, T_textarea, T_title };
    for (unsigned i = 0; i < sizeof v; i++)
        if (t == L->t[v[i]])
            return true;
    return false;
}
static bool ends_p(const struct live *L, const struct name *t)
{
    static const uint8_t v[] = { T_address, T_article, T_aside, T_blockquote, T_center, T_details, T_dialog, T_dir, T_div, T_dl, T_dd, T_dt, T_fieldset, T_figcaption, T_figure,
                                 T_footer, T_form, T_h1, T_h2, T_h3, T_h4, T_h5, T_h6, T_header, T_hgroup, T_hr, T_li, T_main, T_menu, T_nav, T_ol, T_p, T_pre, T_search, T_section,
                                 T_summary, T_table, T_ul, T_listing, T_xmp };
    for (unsigned i = 0; i < sizeof v; i++)
        if (t == L->t[v[i]])
            return true;
    return false;
}

/* Words of a page as UTF-8, with their character references read. */
static char *words_of(struct live *L, const char *s, size_t n, bool refs, uint32_t *len)
{
    size_t room = n * (L->latin1 ? 3 : 1) + 8, k = 0;
    char *o = mem(L->J, room, false);
    if (!o)
        return NULL;
    for (size_t i = 0; i < n;) {
        uint8_t c = (uint8_t)s[i];
        uint32_t cp;
        int m;
        if (c == '&' && refs && (m = L->api.char_ref(s + i, n - i, &cp)) > 0) {
            i += (size_t)m;
            if (k + 5 > room) {                 /* ("&lt" is never shorter than what it stands for, but to be sure) */
                if (!grow(L->J, &o, k, room + n + 64))
                    break;
                room += n + 64;
            }
            k += (size_t)put8(o + k, cp);
            continue;
        }
        i++;
        if (c == '\r') {
            if (i < n && s[i] == '\n')
                continue;
            c = '\n';
        }
        if (!c)
            continue;
        if (L->latin1 && c >= 0x80) {
            char r[8] = { '&', '#', (char)('0' + c / 100), (char)('0' + c / 10 % 10), (char)('0' + c % 10), ';' };
            cp = c;
            if (c < 0xa0)                       /* (the reader of references knows Windows' own) */
                L->api.char_ref(r, 6, &cp);
            k += (size_t)put8(o + k, cp);
            continue;
        }
        o[k++] = (char)c;
    }
    o[k] = 0;
    *len = (uint32_t)k;
    return o;
}
static struct dnode *add_words(struct live *L, struct dnode *to, int type, const char *s, size_t n, bool refs)
{
    uint32_t len;
    char *t = words_of(L, s, n, refs, &len);
    if (!t)
        return NULL;
    struct dnode *p = to->last;
    if (type == N_TEXT && p && p->type == N_TEXT) {
        if (len && grow(L->J, &p->text, p->len + 1, p->len + len + 1))
            memcpy(p->text + p->len, t, len + 1), p->len += len;
        mem_free(L->J, t);
        return p;
    }
    if (!(p = new_node(L, type, NULL)))
        return NULL;
    p->text = t, p->len = len;
    link_in(L, to, p, NULL);
    return p;
}
static struct dnode *above(const struct dnode *n) { return n->up ? n->up : n->host; }

static void read_attrs(struct live *L, struct dnode *n, const char *s, const char *e)
{
    while (s < e) {
        while (s < e && (is_sp(*s) || *s == '/'))
            s++;
        const char *a = s;
        while (s < e && !is_sp(*s) && *s != '/' && (*s != '=' || s == a))
            s++;
        if (s == a)
            break;
        struct name *nm = name_of_(L, a, (size_t)(s - a), !n->svg);
        while (s < e && is_sp(*s))
            s++;
        const char *v = s, *ve = s;
        if (s < e && *s == '=') {
            s++;
            while (s < e && is_sp(*s))
                s++;
            if (s < e && (*s == '"' || *s == '\'')) {
                char q = *s++;
                v = s;
                while (s < e && *s != q)
                    s++;
                ve = s;
                s += s < e;
            } else {
                v = s;
                while (s < e && !is_sp(*s))
                    s++;
                ve = s;
            }
        }
        if (attr_of(n, nm))
            continue;                           /* (the first counts) */
        uint32_t len;
        char *t = words_of(L, v, (size_t)(ve - v), true, &len);
        if (!t || !put_attr(L, n, nm, t))
            return;
    }
}

/* Is one of those open, from n up to `top`? Not past the edge of a table's
 * cell (or, for a list's item, of the list). */
static struct dnode *open_one(struct live *L, struct dnode *n, const struct dnode *top, const struct name *t, const uint8_t *edge)
{
    for (; n; n = above(n)) {
        if (n->type == N_ELEM && n->tag == t)
            return n == top ? NULL : n;
        if (n == top)
            return NULL;
        for (const uint8_t *e = edge; e && *e; e++)
            if (is_tag(n, *e, L))
                return NULL;
    }
    return NULL;
}
static struct dnode *add_elem(struct live *L, struct dnode *to, struct name *t)
{
    struct dnode *n = new_node(L, N_ELEM, t);
    if (n)
        link_in(L, to, n, NULL);
    return n;
}

/* HTML into `top`. page: it is a whole document (top is it). */
static void read_into(struct live *L, struct dnode *top, const char *h, size_t n, bool page)
{
    static const uint8_t cell[] = { T_table, T_td, T_th, T_caption, T_button, T_template, T_object, 0 }, list[] = { T_ul, T_ol, T_menu, T_dir, T_table, T_td, T_th, T_template, 0 },
                         dl[] = { T_dl, T_table, T_td, T_th, T_template, 0 }, tab[] = { T_table, T_template, 0 }, sel_[] = { T_select, T_template, 0 };
    struct dnode *cur = top, *html = NULL, *head = NULL, *body = NULL;
    bool quiet = L->quiet;
    L->quiet = true;
    int depth = 0;
    if (page) {
        if (!(html = add_elem(L, top, WORD(L, html))) || !(head = add_elem(L, html, WORD(L, head))))
            goto out;
        cur = head;
    }
#define BODY() do { if (page && !body) { if (!(body = add_elem(L, html, WORD(L, body)))) goto out; cur = body, depth = 0; } } while (0)
    for (size_t i = 0; i < n && !L->J->stuck;) {
        if (h[i] != '<' || i + 1 >= n || !(is_al(h[i + 1]) || h[i + 1] == '/' || h[i + 1] == '!' || h[i + 1] == '?')) {
            size_t a = i++;
            while (i < n && h[i] != '<')
                i++;
            if (page && !body) {
                size_t k = a;
                while (k < i && is_sp(h[k]))
                    k++;
                if (k == i)
                    continue;
                BODY();
            }
            add_words(L, cur, N_TEXT, h + a, i - a, true);
            continue;
        }
        if (h[i + 1] == '!' || h[i + 1] == '?' || (h[i + 1] == '/' && (i + 2 >= n || !is_al(h[i + 2])))) {
            bool note = i + 3 < n && h[i + 1] == '!' && h[i + 2] == '-' && h[i + 3] == '-';
            size_t a = note ? i + 4 : i + 2, e = a;
            if (note) {
                while (e < n && !(h[e] == '>' && e >= a + 2 && h[e - 1] == '-' && h[e - 2] == '-') && !(h[e] == '>' && e == a))
                    e++;
                add_words(L, page && !body ? head : cur, N_NOTE, h + a, e > a + 2 ? e - a - 2 : 0, false);
            } else if (i + 8 < n && h[i + 1] == '!' && h[i + 2] == '[' && !memcmp(h + i + 2, "[CDATA[", 7) && cur->svg) {
                size_t b = i + 9;
                for (e = b; e < n && !(h[e] == '>' && e >= b + 2 && h[e - 1] == ']' && h[e - 2] == ']'); e++)
                    ;
                add_words(L, cur, N_TEXT, h + b, e > b + 2 ? e - b - 2 : 0, false);
            } else {
                while (e < n && h[e] != '>')
                    e++;
            }
            i = e < n ? e + 1 : n;
            continue;
        }
        bool end = h[i + 1] == '/';
        size_t a = i + 1 + end, b = a;
        while (b < n && !is_sp(h[b]) && h[b] != '>' && h[b] != '/')
            b++;
        size_t e = b;
        for (char q = 0; e < n && (q || h[e] != '>'); e++)
            if (q)
                q = h[e] == q ? 0 : q;
            else if ((h[e] == '"' || h[e] == '\'') && e > b) {
                size_t k = e - 1;
                while (k > b && is_sp(h[k]))
                    k--;
                if (h[k] == '=')
                    q = h[e];
            }
        i = e < n ? e + 1 : n;
        bool svg = cur->svg;
        struct name *t = name_of_(L, h + a, b - a, !svg);
        if (end) {
            if (t == WORD(L, body) || t == WORD(L, html) || t == WORD(L, head))
                continue;
            if (t == WORD(L, br) || (t == WORD(L, p) && !open_one(L, cur, top, t, cell))) {
                BODY();
                add_elem(L, cur, t);
                continue;
            }
            bool part = t == WORD(L, table) || t == WORD(L, tr) || t == WORD(L, td) || t == WORD(L, th) || t == WORD(L, tbody) || t == WORD(L, thead) || t == WORD(L, tfoot);
            static const uint8_t edge[] = { T_td, T_th, T_caption, T_template, 0 }, hard[] = { T_template, 0 };
            struct dnode *o = open_one(L, cur, page && body ? body : page ? head : top, t, part || t == WORD(L, template) ? hard : edge);
            if (t == WORD(L, h1) || t == WORD(L, h2) || t == WORD(L, h3) || t == WORD(L, h4))   /* (<h2>…</h3> ends it) */
                for (int k = T_h1; k <= T_h6 && !o; k++)
                    o = open_one(L, cur, page && body ? body : top, L->t[k], cell);
            if (o) {
                if (is_tag(o, T_template, L) && o->content && !o->up)
                    cur = o;
                else
                    cur = above(o);
                depth = 0;
            }
            continue;
        }
        if (page && t == WORD(L, html)) {
            read_attrs(L, html, h + b, h + e);
            continue;
        }
        if (page && t == WORD(L, head))
            continue;
        if (page && (t == WORD(L, body))) {
            BODY();
            read_attrs(L, body, h + b, h + e);
            continue;
        }
        if (page && !body && cur == head && !(t == WORD(L, title) || t == WORD(L, meta) || t == WORD(L, link) || t == WORD(L, script) || t == WORD(L, style) ||
                                              t == WORD(L, base) || t == WORD(L, template) || t == WORD(L, noscript)))
            BODY();
        if (!svg) {
            struct dnode *o;
#define END(tt, ed) do { if ((o = open_one(L, cur, top, WORD(L, tt), ed))) cur = above(o); } while (0)
            if (ends_p(L, t))
                END(p, cell);
            if (t == WORD(L, li))
                END(li, list);
            else if (t == WORD(L, dd) || t == WORD(L, dt)) {
                END(dd, dl);
                END(dt, dl);
            } else if (t == WORD(L, option) || t == WORD(L, optgroup)) {
                END(option, sel_);
                if (t == WORD(L, optgroup))
                    END(optgroup, sel_);
            } else if (t == WORD(L, a) || t == WORD(L, button)) {
                if ((o = open_one(L, cur, top, t, cell)))
                    cur = above(o);
            } else if (t == WORD(L, tr) || t == WORD(L, td) || t == WORD(L, th) || t == WORD(L, tbody) || t == WORD(L, thead) || t == WORD(L, tfoot) || t == WORD(L, caption) ||
                       t == WORD(L, colgroup) || t == WORD(L, col)) {
                bool is_cell = t == WORD(L, td) || t == WORD(L, th), row = t == WORD(L, tr);
                END(td, tab);
                END(th, tab);
                END(caption, tab);
                if (t != WORD(L, col))
                    END(colgroup, tab);
                if (!is_cell)
                    END(tr, tab);
                if (!is_cell && !row) {
                    END(tbody, tab);
                    END(thead, tab);
                    END(tfoot, tab);
                }
                if ((row || is_cell) && is_tag(cur, T_table, L) && !(cur = add_elem(L, cur, WORD(L, tbody))))
                    goto out;
                if (is_cell && (is_tag(cur, T_tbody, L) || is_tag(cur, T_thead, L) || is_tag(cur, T_tfoot, L)) && !(cur = add_elem(L, cur, WORD(L, tr))))
                    goto out;
            }
#undef END
        }
        struct dnode *x = new_node(L, N_ELEM, t);
        if (!x)
            goto out;
        x->svg = svg || t == WORD(L, svg) || t == WORD(L, math);
        size_t ae = e;
        bool shut = ae > b && h[ae - 1] == '/' && (x->svg || svg);
        read_attrs(L, x, h + b, h + ae);
        link_in(L, cur, x, NULL);
        if (is_void_(L, t) || shut)
            continue;
        if (is_raw_(L, t) && !svg) {
            size_t k = i;
            for (; k < n; k++)
                if (h[k] == '<' && k + 1 < n && h[k + 1] == '/' && k + 2 + t->len <= n) {
                    size_t m = 0;
                    while (m < t->len && low1(h[k + 2 + m]) == t->s[m])
                        m++;
                    if (m == t->len && (k + 2 + m >= n || is_sp(h[k + 2 + m]) || h[k + 2 + m] == '>' || h[k + 2 + m] == '/'))
                        break;
                }
            size_t from = i;
            if (t == WORD(L, textarea) && from < k && h[from] == '\n')
                from++;
            if (k > from)
                add_words(L, x, N_TEXT, h + from, k - from, t == WORD(L, textarea) || t == WORD(L, title));
            while (k < n && h[k] != '>')
                k++;
            i = k < n ? k + 1 : n;
            continue;
        }
        if (t == WORD(L, template)) {
            struct dnode *c = new_node(L, N_FRAG, NULL);
            if (!c)
                goto out;
            from_orphans(L, c);
            c->host = x, x->content = c;
            cur = c;
            continue;
        }
        if (t == WORD(L, pre) && i < n && h[i] == '\n')
            i++;
        if (++depth > 400) {                    /* so deep that it must be a mistake: beside, not inside */
            depth = 400;
            int d = 0;
            for (struct dnode *q = cur; q && q != top; q = above(q))
                d++;
            if (d > 400)
                continue;
            depth = d;
        }
        cur = x;
    }
    if (page && !body)
        BODY();
out:
    L->quiet = quiet;
}

/* ---- writing HTML ---- */
struct out { struct live *L; char *s; size_t n, cap; bool bad; };
static void w_(struct out *b, const char *s, size_t n)
{
    if (b->n + n + 1 > b->cap && !b->bad) {
        size_t cap = b->cap ? b->cap * 2 : 4096;
        while (cap < b->n + n + 1)
            cap *= 2;
        if (!grow(b->L->J, &b->s, b->n, cap))
            b->bad = true;
        else
            b->cap = cap;
    }
    if (b->bad)
        return;
    memcpy(b->s + b->n, s, n);
    b->n += n;
}
static void wz(struct out *b, const char *s) { w_(b, s, strlen(s)); }
static void w_words(struct out *b, const char *s, size_t n, bool attr)
{
    size_t a = 0;
    for (size_t i = 0; i < n; i++) {
        const char *r = s[i] == '&' ? "&amp;" : s[i] == '<' && !attr ? "&lt;" : s[i] == '>' && !attr ? "&gt;" : s[i] == '"' && attr ? "&quot;" : NULL;
        if (r) {
            w_(b, s + a, i - a);
            wz(b, r);
            a = i + 1;
        }
    }
    w_(b, s + a, n - a);
}
static bool is_box(const struct live *L, const struct dnode *n)
{
    const char *t = attr_of(n, WORD(L, type));
    return is_tag(n, T_input, L) && t && ((low1(t[0]) == 'c' && low1(t[1]) == 'h') || (low1(t[0]) == 'r' && low1(t[1]) == 'a'));
}
static void w_open(struct out *b, struct dnode *n, bool shown)
{
    struct live *L = b->L;
    bool box = is_box(L, n), field = is_tag(n, T_input, L) && !box, option = is_tag(n, T_option, L);
    w_(b, "<", 1);
    w_(b, n->tag->s, n->tag->len);
    for (int i = 0; i < n->nattrs; i++) {
        struct name *a = n->attrs[i].name;
        if (shown && ((field && n->text && a == WORD(L, value)) || (box && n->checked && a == WORD(L, checked)) || (option && n->checked && a == WORD(L, selected))))
            continue;
        w_(b, " ", 1);
        w_(b, a->s, a->len);
        w_(b, "=\"", 2);
        w_words(b, n->attrs[i].v, strlen(n->attrs[i].v), true);
        w_(b, "\"", 1);
    }
    if (shown && field && n->text) {
        wz(b, " value=\"");
        w_words(b, n->text, n->len, true);
        w_(b, "\"", 1);
    }
    if (shown && (box || option) && n->checked == 2)
        wz(b, box ? " checked" : " selected");
    w_(b, ">", 1);
}
/* shown: as the reader sees it, for the layout, and each node's place is
 * noted; else as scripts read it. self: with n's own tags. */
static void write_tree(struct out *b, struct dnode *top, bool self, bool shown)
{
    struct live *L = b->L;
    struct dnode *n = self ? top : top->content ? top->content->first : top->first;
    const struct dnode *stop = self ? top : top->content ? top->content : top;
    while (n && !b->bad) {
        bool in = false;
        if (shown)
            n->start = (uint32_t)b->n, n->end = 0;
        if (n->type == N_TEXT) {
            const struct dnode *u = n->up;
            if (u && u->type == N_ELEM && is_raw_(L, u->tag) && !is_tag(u, T_textarea, L) && !is_tag(u, T_title, L))
                w_(b, n->text, n->len);
            else
                w_words(b, n->text, n->len, false);
        } else if (n->type == N_NOTE) {
            if (!shown)
                wz(b, "<!--"), w_(b, n->text, n->len), wz(b, "-->");
        } else if (n->type == N_ELEM) {
            if (shown && (is_tag(n, T_script, L) || is_tag(n, T_template, L) || (is_tag(n, T_noscript, L) && L->scripts_on))) {
                n->start = 0;                   /* (nothing to see) */
            } else {
                w_open(b, n, shown);
                in = true;
                if (shown && n->text && is_tag(n, T_textarea, L)) {
                    if (n->len && n->text[0] == '\n')
                        wz(b, "\n");            /* (a reader leaves the first out) */
                    w_words(b, n->text, n->len, false);
                    wz(b, "</textarea>");
                    in = false;
                } else if (is_void_(L, n->tag) && !n->first) {
                    in = false;
                } else if (!shown && n->content) {
                    write_tree(b, n, false, false);
                }
            }
        } else {
            in = true;
        }
        if (in && n->first) {
            n = n->first;
            continue;
        }
        for (;;) {
            if (in && n->type == N_ELEM) {
                wz(b, "</");
                w_(b, n->tag->s, n->tag->len);
                w_(b, ">", 1);
            }
            if (shown && (n->start || n->end || b->n))
                n->end = (uint32_t)b->n;
            if (n == stop)
                return;
            if (n->next) {
                n = n->next;
                break;
            }
            n = n->up, in = true;
            if (!n || (n == stop && !self))
                return;
        }
    }
}
static struct dnode *at_place(struct live *L, int32_t at)
{
    struct dnode *n = L->doc, *best = NULL;
    if (at < 0)
        return NULL;
    while (n) {
        struct dnode *c = n->first;
        while (c && !(c->end > c->start && (uint32_t)at >= c->start && (uint32_t)at < c->end))
            c = c->next;
        if (c)
            best = c;
        n = c;
    }
    return best;
}

/* The words of a tree, as textContent has them. */
static void w_text(struct out *b, struct dnode *top)
{
    for (struct dnode *n = top; n; n = follow_(n, top))
        if (n->type == N_TEXT)
            w_(b, n->text, n->len);
}

/* ---- selectors ---- */
enum { S_TAG, S_ID, S_CLASS, S_HAS, S_IS, S_WORD, S_DASH, S_START, S_END, S_PART, S_NTH, S_NTH_LAST, S_NTH_TYPE, S_NTH_LAST_TYPE, S_NOT, S_ANY, S_WITH,
       S_EMPTY, S_CHECKED, S_DISABLED, S_ENABLED, S_ROOT, S_SCOPE, S_NEVER, S_LINK };
struct part { uint8_t k, comb, nocase; bool first; struct name *name; char *v; int a, b; struct sel *sub; };
/* comb: on the first part of each compound, how the one to its left is
 * found: ' ', '>', '+', '~'; 0: there is none. Compounds stand right to
 * left; `ends` is where each of the selectors in the list ends. */
struct sel { char *src; int n, room; struct part *p; int nends; uint16_t ends[64]; uint32_t used; };

static void sel_free(struct live *L, struct sel *s)
{
    if (!s)
        return;
    for (int i = 0; i < s->n; i++)
        mem_free(L->J, s->p[i].v), sel_free(L, s->p[i].sub);
    mem_free(L->J, s->p), mem_free(L->J, s->src), mem_free(L->J, s);
}
static struct part *sel_part(struct live *L, struct sel *s, int k)
{
    if (s->n == s->room) {
        if (!grow(L->J, &s->p, (size_t)s->n * sizeof *s->p, (size_t)(s->room + 8) * sizeof *s->p))
            return NULL;
        s->room += 8;
    }
    struct part *p = &s->p[s->n++];
    memset(p, 0, sizeof *p);
    p->k = (uint8_t)k;
    return p;
}
static bool id_char(char c) { return is_al(c) || (c >= '0' && c <= '9') || c == '-' || c == '_' || (uint8_t)c >= 0x80 || c == '\\'; }
static int sel_word(const char **at, char *out, int cap)         /* a name, its escapes undone */
{
    const char *s = *at;
    int n = 0;
    while (id_char(*s)) {
        if (*s == '\\') {
            s++;
            uint32_t c = 0;
            int k = 0;
            for (; k < 6 && ((*s >= '0' && *s <= '9') || (low1(*s) >= 'a' && low1(*s) <= 'f')); k++, s++)
                c = c * 16 + (uint32_t)(*s <= '9' ? *s - '0' : low1(*s) - 'a' + 10);
            if (k && is_sp(*s))
                s++;
            if (!k) {
                if (!*s)
                    return -1;
                c = (uint8_t)*s++;
            }
            if (n + 5 < cap)
                n += c >= 0x80 && !k ? (out[n] = (char)c, 1) : put8(out + n, c);
            continue;
        }
        if (n + 5 < cap)
            out[n++] = *s;
        s++;
    }
    out[n] = 0;
    *at = s;
    return n;
}
static void sel_sp(const char **s)
{
    while (is_sp(**s))
        ++*s;
}
static struct sel *sel_read(struct live *L, const char **at, int depth, bool relative);
static bool sel_nth(const char **at, struct part *p)
{
    const char *s = *at;
    char w[40];
    int n = 0;
    while (*s && *s != ')' && n < 39) {
        if (!is_sp(*s))
            w[n++] = low1(*s);
        s++;
    }
    w[n] = 0;
    *at = s;
    if (!strcmp(w, "odd"))
        return p->a = 2, p->b = 1, true;
    if (!strcmp(w, "even"))
        return p->a = 2, p->b = 0, true;
    const char *q = w;
    int sign = 1, v = 0, d = 0;
    if (*q == '+' || *q == '-')
        sign = *q++ == '-' ? -1 : 1;
    for (; *q >= '0' && *q <= '9' && d < 7; q++, d++)
        v = v * 10 + *q - '0';
    if (*q != 'n') {
        p->a = 0, p->b = sign * v;
        return !*q && d;
    }
    q++;
    p->a = sign * (d ? v : 1);
    sign = 1, v = 0, d = 0;
    if (!*q)
        return true;
    if (*q != '+' && *q != '-')
        return false;
    sign = *q++ == '-' ? -1 : 1;
    for (; *q >= '0' && *q <= '9' && d < 7; q++, d++)
        v = v * 10 + *q - '0';
    p->b = sign * v;
    return !*q && d;
}
static bool sel_simple(struct live *L, struct sel *s, const char **at, int depth)
{
    const char *q = *at;
    char w[400];
    struct part *p;
    if (*q == '*') {
        q++;
        p = sel_part(L, s, S_TAG);
    } else if (*q == '#' || *q == '.') {
        bool id = *q++ == '#';
        if (sel_word(&q, w, sizeof w) <= 0 || !(p = sel_part(L, s, id ? S_ID : S_CLASS)))
            return false;
        p->v = copy_z(L, w, strlen(w));
    } else if (*q == '[') {
        q++;
        sel_sp(&q);
        if (sel_word(&q, w, sizeof w) <= 0 || !(p = sel_part(L, s, S_HAS)))
            return false;
        p->name = name_z(L, w);
        sel_sp(&q);
        if (*q != ']') {
            p->k = *q == '=' ? S_IS : *q == '~' ? S_WORD : *q == '|' ? S_DASH : *q == '^' ? S_START : *q == '$' ? S_END : *q == '*' ? S_PART : S_HAS;
            if (p->k == S_HAS)
                return false;
            if (*q != '=')
                q++;
            if (*q++ != '=')
                return false;
            sel_sp(&q);
            if (*q == '"' || *q == '\'') {
                char c = *q++;
                int n = 0;
                while (*q && *q != c) {
                    if (*q == '\\' && q[1]) {
                        q++;
                        uint32_t u = 0;
                        int k = 0;
                        for (; k < 6 && ((*q >= '0' && *q <= '9') || (low1(*q) >= 'a' && low1(*q) <= 'f')); k++, q++)
                            u = u * 16 + (uint32_t)(*q <= '9' ? *q - '0' : low1(*q) - 'a' + 10);
                        if (k && n + 5 < (int)sizeof w)
                            n += put8(w + n, u);
                        if (k) {
                            q += is_sp(*q);
                            continue;
                        }
                    }
                    if (n + 5 < (int)sizeof w)
                        w[n++] = *q;
                    q++;
                }
                w[n] = 0;
                if (!*q++)
                    return false;
            } else if (sel_word(&q, w, sizeof w) <= 0) {
                return false;
            }
            p = &s->p[s->n - 1];
            p->v = copy_z(L, w, strlen(w));
            sel_sp(&q);
            if (low1(*q) == 'i' || low1(*q) == 's')
                p->nocase = low1(*q++) == 'i';
            sel_sp(&q);
        }
        if (*q++ != ']')
            return false;
    } else if (*q == ':') {
        q++;
        bool two = *q == ':';
        q += two;
        if (sel_word(&q, w, sizeof w) <= 0)
            return false;
        for (char *c = w; *c; c++)
            *c = low1(*c);
        static const struct { const char *w; uint8_t k; int8_t a, b, b2; } plain[] = {
            { "first-child", S_NTH, 0, 1, 0 }, { "last-child", S_NTH_LAST, 0, 1, 0 }, { "only-child", S_NTH, 0, 1, 1 }, { "first-of-type", S_NTH_TYPE, 0, 1, 0 },
            { "last-of-type", S_NTH_LAST_TYPE, 0, 1, 0 }, { "only-of-type", S_NTH_TYPE, 0, 1, 1 }, { "empty", S_EMPTY, 0, 0, 0 }, { "checked", S_CHECKED, 0, 0, 0 }, { "disabled", S_DISABLED, 0, 0, 0 },
            { "enabled", S_ENABLED, 0, 0, 0 }, { "root", S_ROOT, 0, 0, 0 }, { "scope", S_SCOPE, 0, 0, 0 }, { "link", S_LINK, 0, 0, 0 }, { "any-link", S_LINK, 0, 0, 0 }, { "defined", S_TAG, 0, 0, 0 },
            { "hover", S_NEVER, 0, 0, 0 }, { "active", S_NEVER, 0, 0, 0 }, { "focus", S_NEVER, 0, 0, 0 }, { "focus-visible", S_NEVER, 0, 0, 0 }, { "focus-within", S_NEVER, 0, 0, 0 },
            { "visited", S_NEVER, 0, 0, 0 }, { "target", S_NEVER, 0, 0, 0 }, { "before", S_NEVER, 0, 0, 0 }, { "after", S_NEVER, 0, 0, 0 }, { "indeterminate", S_NEVER, 0, 0, 0 },
            { "required", S_NEVER, 0, 0, 0 }, { "invalid", S_NEVER, 0, 0, 0 }, { "valid", S_NEVER, 0, 0, 0 }, { "placeholder-shown", S_NEVER, 0, 0, 0 }, { "read-only", S_NEVER, 0, 0, 0 },
            { "fullscreen", S_NEVER, 0, 0, 0 }, { "modal", S_NEVER, 0, 0, 0 }, { "popover-open", S_NEVER, 0, 0, 0 }, { "autofill", S_NEVER, 0, 0, 0 },
        };
        if (*q == '(') {
            q++;
            bool is = !strcmp(w, "is") || !strcmp(w, "where") || !strcmp(w, "matches"), not = !strcmp(w, "not"), has = !strcmp(w, "has");
            int nth = !strcmp(w, "nth-child") ? S_NTH : !strcmp(w, "nth-last-child") ? S_NTH_LAST : !strcmp(w, "nth-of-type") ? S_NTH_TYPE : !strcmp(w, "nth-last-of-type") ? S_NTH_LAST_TYPE : -1;
            if (is || not || has) {
                struct sel *sub = depth < 8 ? sel_read(L, &q, depth + 1, has) : NULL;
                if (!sub || *q != ')') {
                    sel_free(L, sub);
                    return false;
                }
                if (!(p = sel_part(L, s, not ? S_NOT : has ? S_WITH : S_ANY))) {
                    sel_free(L, sub);
                    return false;
                }
                p->sub = sub;
            } else if (nth >= 0) {
                if (!(p = sel_part(L, s, nth)) || !sel_nth(&q, p))
                    return false;
            } else if (!strcmp(w, "lang") || !strcmp(w, "dir")) {
                while (*q && *q != ')')
                    q++;
                p = sel_part(L, s, S_NEVER);
            } else {
                return false;
            }
            if (*q++ != ')')
                return false;
        } else {
            unsigned i = 0;
            while (i < sizeof plain / sizeof plain[0] && strcmp(plain[i].w, w))
                i++;
            if (i == sizeof plain / sizeof plain[0]) {
                if (!two)
                    return false;
                p = sel_part(L, s, S_NEVER);
            } else if ((p = sel_part(L, s, plain[i].k))) {
                p->a = plain[i].a, p->b = plain[i].b;
                if (plain[i].b2 && (p = sel_part(L, s, plain[i].k == S_NTH ? S_NTH_LAST : S_NTH_LAST_TYPE)))
                    p->b = 1;
            }
        }
    } else {
        if (sel_word(&q, w, sizeof w) <= 0)
            return false;
        if (*q == '|')
            return false;
        p = sel_part(L, s, S_TAG);
        if (p)
            p->v = copy_z(L, w, strlen(w)), p->name = name_z(L, w);
    }
    *at = q;
    return p != NULL;
}
static struct sel *sel_read(struct live *L, const char **at, int depth, bool relative)
{
    struct sel *s = mem(L->J, sizeof *s, false);
    const char *q = *at;
    if (!s)
        return NULL;
    for (;;) {
        int from = s->n, comps = 0, lead[40];
        char comb = 0;
        sel_sp(&q);
        if (relative && (*q == '>' || *q == '+' || *q == '~')) {
            comb = *q++;
            sel_sp(&q);
        } else if (relative) {
            comb = ' ';
        }
        if (relative) {                         /* what :has() starts from */
            lead[comps++] = s->n;
            struct part *p = sel_part(L, s, S_SCOPE);
            if (!p)
                goto bad;
            p->first = true;
        }
        for (;;) {                              /* compounds, left to right */
            int a = s->n;
            while (*q && *q != ',' && *q != ')' && *q != '>' && *q != '+' && *q != '~' && !is_sp(*q))
                if (!sel_simple(L, s, &q, depth))
                    goto bad;
            if (s->n == a || comps == 40)
                goto bad;
            s->p[a].first = true, s->p[a].comb = (uint8_t)comb;
            lead[comps++] = a;
            bool gap = is_sp(*q);
            sel_sp(&q);
            if (!*q || *q == ',' || *q == ')')
                break;
            comb = ' ';
            if (*q == '>' || *q == '+' || *q == '~')
                comb = *q++;
            else if (!gap)
                goto bad;
            sel_sp(&q);
        }
        /* turned round */
        int n = s->n - from;
        struct part *t = mem(L->J, (size_t)n * sizeof *t, false);
        if (!t || s->nends == 64)
            goto bad;
        int k = 0;
        for (int c = comps - 1; c >= 0; c--)
            for (int i = lead[c]; i < (c + 1 < comps ? lead[c + 1] : s->n); i++)
                t[k++] = s->p[i];
        memcpy(s->p + from, t, (size_t)n * sizeof *t);
        mem_free(L->J, t);
        s->ends[s->nends++] = (uint16_t)s->n;
        if (*q != ',')
            break;
        q++;
    }
    *at = q;
    return s;
bad:
    sel_free(L, s);
    return NULL;
}
static bool same_text(const char *a, const char *b, size_t n, bool nocase)
{
    for (size_t i = 0; i < n; i++)
        if (nocase ? low1(a[i]) != low1(b[i]) : a[i] != b[i])
            return false;
    return true;
}
static bool sel_matches(struct live *L, const struct sel *s, struct dnode *n, struct dnode *scope);
static bool opt_checked(struct live *L, struct dnode *n)
{
    if (!is_tag(n, T_option, L))
        return n->checked ? n->checked == 2 : attr_of(n, WORD(L, checked)) != NULL;
    struct dnode *s = n->up;
    if (is_tag(s, T_optgroup, L))
        s = s->up;
    if (n->checked)
        return n->checked == 2;
    if (attr_of(n, WORD(L, selected)))
        return true;
    if (!is_tag(s, T_select, L) || attr_of(s, name_z(L, "multiple")))
        return false;
    struct dnode *first = NULL;                  /* with none chosen, the first is */
    for (struct dnode *q = s->first; q; q = follow_(q, s))
        if (is_tag(q, T_option, L)) {
            if (q->checked == 2 || (!q->checked && attr_of(q, WORD(L, selected))))
                return false;
            first = first ? first : q;
        }
    return first == n;
}
static bool part_is(struct live *L, const struct part *p, struct dnode *n, struct dnode *scope)
{
    const char *v;
    size_t a, b;
    switch (p->k) {
    case S_TAG: return !p->name || n->tag == p->name || (n->svg && !strcmp(n->tag->s, p->v));
    case S_ID: return (v = attr_of(n, WORD(L, id))) && p->v && !strcmp(v, p->v);
    case S_CLASS: return p->v && has_word(attr_of(n, WORD(L, class)), p->v, strlen(p->v));
    case S_HAS: return attr_of(n, p->name) != NULL;
    case S_IS: case S_WORD: case S_DASH: case S_START: case S_END: case S_PART:
        if (!(v = attr_of(n, p->name)) || !p->v)
            return false;
        a = strlen(v), b = strlen(p->v);
        if (p->k == S_IS)
            return a == b && same_text(v, p->v, a, p->nocase || p->name == WORD(L, type));
        if (p->k == S_WORD)
            return has_word(v, p->v, b);
        if (p->k == S_DASH)
            return a >= b && same_text(v, p->v, b, p->nocase) && (v[b] == 0 || v[b] == '-');
        if (!b || a < b)
            return false;
        if (p->k == S_START)
            return same_text(v, p->v, b, p->nocase);
        if (p->k == S_END)
            return same_text(v + a - b, p->v, b, p->nocase);
        for (size_t i = 0; i + b <= a; i++)
            if (same_text(v + i, p->v, b, p->nocase))
                return true;
        return false;
    case S_NTH: case S_NTH_LAST: case S_NTH_TYPE: case S_NTH_LAST_TYPE: {
        int k = 1;
        for (const struct dnode *q = p->k == S_NTH || p->k == S_NTH_TYPE ? n->prev : n->next; n->up && q; q = p->k == S_NTH || p->k == S_NTH_TYPE ? q->prev : q->next)
            k += q->type == N_ELEM && (p->k == S_NTH || p->k == S_NTH_LAST || q->tag == n->tag);
        k -= p->b;
        return p->a ? k % p->a == 0 && k / p->a >= 0 : !k;
    }
    case S_NOT: return !sel_matches(L, p->sub, n, scope);
    case S_ANY: return sel_matches(L, p->sub, n, scope);
    case S_WITH: {
        bool beside = false;
        for (int i = 0; i < p->sub->n; i++)
            beside |= p->sub->p[i].comb == '+' || p->sub->p[i].comb == '~';
        struct dnode *top = beside && n->up ? n->up : n;
        for (struct dnode *q = top->first; q; q = follow_(q, top))
            if (q->type == N_ELEM && sel_matches(L, p->sub, q, n))
                return true;
        return false;
    }
    case S_EMPTY:
        for (const struct dnode *q = n->first; q; q = q->next)
            if (q->type == N_ELEM || (q->type == N_TEXT && q->len))
                return false;
        return true;
    case S_CHECKED: return (is_box(L, n) || is_tag(n, T_option, L)) && opt_checked(L, n);
    case S_DISABLED: return attr_of(n, WORD(L, disabled)) != NULL;
    case S_ENABLED: return (is_tag(n, T_input, L) || is_tag(n, T_button, L) || is_tag(n, T_select, L) || is_tag(n, T_textarea, L) || is_tag(n, T_option, L)) && !attr_of(n, WORD(L, disabled));
    case S_ROOT: return n->up && n->up->type == N_DOC;
    case S_SCOPE: return scope && scope->type == N_ELEM ? n == scope : n->up && n->up->type == N_DOC;
    case S_LINK: return is_tag(n, T_a, L) && attr_of(n, name_z(L, "href"));
    }
    return false;
}
static bool sel_from(struct live *L, const struct part *p, const struct part *e, struct dnode *n, struct dnode *scope, int depth)
{
    const struct part *q = p;
    char comb = (char)p->comb;
    if (!n || n->type != N_ELEM || depth > 40)
        return false;
    do
        if (!part_is(L, q, n, scope))
            return false;
    while (++q < e && !q->first);
    if (q == e)
        return true;
    switch (comb) {
    case '>': return sel_from(L, q, e, n->up, scope, depth + 1);
    case '+': case '~':
        for (struct dnode *s = n->up ? n->prev : NULL; s; s = s->prev)
            if (s->type == N_ELEM) {
                if (sel_from(L, q, e, s, scope, depth + 1))
                    return true;
                if (comb == '+')
                    return false;
            }
        return false;
    default:
        for (n = n->up; n; n = n->up)
            if (sel_from(L, q, e, n, scope, depth + 1))
                return true;
        return false;
    }
}
static bool sel_matches(struct live *L, const struct sel *s, struct dnode *n, struct dnode *scope)
{
    if (n->type != N_ELEM)
        return false;
    for (int i = 0, a = 0; i < s->nends; a = s->ends[i++])
        if (sel_from(L, s->p + a, s->p + s->ends[i], n, scope, 0))
            return true;
    return false;
}
/* A selector read before, or read now. NULL: it isn't one, or there is no room. */
static struct sel *sel_of(struct live *L, const char *src)
{
    int old = 0;
    for (int i = 0; i < 16; i++) {
        if (L->sels[i] && !strcmp(L->sels[i]->src, src)) {
            L->sels[i]->used = ++L->sel_turn;
            return L->sels[i];
        }
        if (!L->sels[i] || (L->sels[old] && L->sels[i]->used < L->sels[old]->used))
            old = i;
    }
    const char *q = src;
    struct sel *s = sel_read(L, &q, 0, false);
    if (s && (*q || !(s->src = copy_z(L, src, strlen(src))))) {
        sel_free(L, s);
        return NULL;
    }
    if (s) {
        sel_free(L, L->sels[old]);
        L->sels[old] = s;
        s->used = ++L->sel_turn;
    }
    return s;
}
