/*
 * Ninefold Navigator - pictures in the page itself: an <svg> drawing, or a
 * "data:" address (RFC 2397). What their files would hold. Original code.
 */
static const char *laid_html;           /* what was laid out last */
static size_t laid_n;

static uint32_t hex8(const char *s)
{
    uint32_t v = 0;
    for (int i = 0; i < 8; i++)
        v = v << 4 | (uint32_t)hexval(s[i]);
    return v;
}

/* What a "data:" address holds. Its length, 0: nothing that makes sense. */
static int data_bytes(const char *s, int n, char *out)
{
    int i = 0, o = 0, bits = 0;
    uint32_t v = 0;
    while (i < n && s[i] != ',')
        i++;
    bool base64 = css_has(s, i, ";base64");
    for (i++; i < n; i++) {
        int c = (uint8_t)s[i];
        if (c == '%' && i + 2 < n && hexval(s[i + 1]) >= 0 && hexval(s[i + 2]) >= 0) {
            c = hexval(s[i + 1]) << 4 | hexval(s[i + 2]);
            i += 2;
        } else if (c == '&' && !base64) {
            uint32_t cp;
            int k = char_ref(s + i, (size_t)(n - i), &cp);
            c = k && cp < 128 ? (int)cp : c;
            i += k && cp < 128 ? k - 1 : 0;
        }
        if (!base64) {
            out[o++] = (char)c;
            continue;
        }
        int d = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' || c == '-' ? 62 : c == '/' || c == '_' ? 63 : -1;
        if (d < 0)
            continue;
        v = v << 6 | (uint32_t)d;
        bits += 6;
        if (bits >= 8)
            bits -= 8, out[o++] = (char)(v >> bits);
    }
    return o;
}

/* The element with this id, somewhere on the page: its length. */
static int element_with(const char *id, int n, const char **at)
{
    const char *h = laid_html;
    for (size_t i = 0; i + (size_t)n + 5 < laid_n; i++) {
        if (h[i] != 'i' || h[i + 1] != 'd' || h[i + 2] != '=' || (h[i + 3] != '"' && h[i + 3] != '\'') || memcmp(h + i + 4, id, (size_t)n) || h[i + 4 + (size_t)n] != h[i + 3])
            continue;
        size_t a = i, next;
        while (a > 0 && h[a] != '<')
            a--;
        struct mark m;
        read_mark(h, laid_n, a, &m);
        if (m.kind != M_OPEN)
            return 0;
        find_end(h, laid_n, m.next, m.name, &next);
        *at = h + a;
        return next - a < 60000 ? (int)(next - a) : 0;
    }
    return 0;
}

/* A drawing as a picture's file: with the colours it has on the page, and
 * the shapes it uses from elsewhere on it. */
static int drawing_bytes(const char *s, int n, uint32_t rgb, int32_t fill, const char *shapes, char *out, int cap)
{
    int o = ksnprintf(out, (size_t)cap, "<svg color=\"#%06x\" ", (unsigned)rgb), i = 4;
    if (fill == NO_COLOUR)
        o += ksnprintf(out + o, (size_t)(cap - o), "fill=\"none\" ");
    else if (fill == INK_COLOUR || fill >= 0)
        o += ksnprintf(out + o, (size_t)(cap - o), "fill=\"#%06x\" ", (unsigned)(fill >= 0 ? (uint32_t)fill : rgb));
    char q = 0;
    for (; i < n && (q || s[i] != '>') && o < cap - 2; i++) {
        q = q ? (s[i] == q ? 0 : q) : s[i] == '"' || s[i] == '\'' ? s[i] : 0;
        out[o++] = s[i];
    }
    if (i >= n || s[i - 1] == '/')
        return 0;
    out[o++] = s[i++];
    for (int k = i; k + 8 < n; k++) {
        if (s[k] != '<' || !bw_starts(s + k, (size_t)(n - k), "<use"))
            continue;
        int a = k, e;
        while (a < n && s[a] != '#' && s[a] != '>')
            a++;
        for (e = a + 1; e < n && s[e] != '"' && s[e] != '\'' && s[e] != '>'; e++)
            ;
        const char *at;
        int len = s[a] == '#' && e - a > 1 ? element_with(s + a + 1, e - a - 1, &at) : 0;
        if (len && !(at >= s && at < s + n) && o + len + 20 < cap) {
            memcpy(out + o, "<defs>", 6), memcpy(out + o + 6, at, (size_t)len), memcpy(out + o + 6 + len, "</defs>", 7);
            o += len + 13;
        }
    }
    for (; strlen(shapes) >= 24; shapes += 24) {        /* the sheets' colours, each after its shape's name */
        int at = (int)hex8(shapes);
        static const char *const what[2] = { "fill", "stroke" };
        if (at < i || at >= n || s[at] != '<')
            continue;
        for (at++; at < n && !bw_space(s[at]) && s[at] != '>' && s[at] != '/'; at++)
            ;
        if (o + at - i + 60 > cap)
            return 0;
        memcpy(out + o, s + i, (size_t)(at - i));
        o += at - i;
        i = at;
        o += ksnprintf(out + o, (size_t)(cap - o), " style=\"");
        for (int k = 0; k < 2; k++) {
            int32_t c = (int32_t)hex8(shapes + 8 + 8 * k);
            if (c == NO_COLOUR)
                o += ksnprintf(out + o, (size_t)(cap - o), "%s:none;", what[k]);
            else if (c != -3)
                o += ksnprintf(out + o, (size_t)(cap - o), "%s:#%06x;", what[k], (unsigned)(c >= 0 ? (uint32_t)c & 0xffffff : rgb));
        }
        out[o++] = '"';
    }
    if (o + n - i > cap)
        return 0;
    memcpy(out + o, s + i, (size_t)(n - i));
    return o + n - i;
}
