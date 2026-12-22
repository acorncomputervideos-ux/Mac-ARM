#pragma once
/*
 * What Tin Cans says to a service that runs a language model, and how it
 * reads the answer (0.82; original code; docs/TINCANS.md). Two services:
 *
 *   Claude          POST https://api.anthropic.com/v1/messages, the answer
 *                   as server-sent events ("data: {...}" lines)
 *   your own        POST http://ADDRESS/api/chat as Ollama has it, the
 *                   answer as a line of JSON for each few letters
 *
 * No network here: tests/host/test_talk.c runs it on a PC. Text inside
 * Ninefold is Mac Roman, and on the wire UTF-8.
 */
enum { TK_CLAUDE = 1, TK_OWN = 2 };
enum { TK_LINE = 16384, TK_SAY = 4096 };

/* ---- Mac Roman and UTF-8 ---- */
static const uint16_t tk_roman[128] = {
    0xc4, 0xc5, 0xc7, 0xc9, 0xd1, 0xd6, 0xdc, 0xe1, 0xe0, 0xe2, 0xe4, 0xe3, 0xe5, 0xe7, 0xe9, 0xe8,
    0xea, 0xeb, 0xed, 0xec, 0xee, 0xef, 0xf1, 0xf3, 0xf2, 0xf4, 0xf6, 0xf5, 0xfa, 0xf9, 0xfb, 0xfc,
    0x2020, 0xb0, 0xa2, 0xa3, 0xa7, 0x2022, 0xb6, 0xdf, 0xae, 0xa9, 0x2122, 0xb4, 0xa8, 0x2260, 0xc6, 0xd8,
    0x221e, 0xb1, 0x2264, 0x2265, 0xa5, 0xb5, 0x2202, 0x2211, 0x220f, 0x3c0, 0x222b, 0xaa, 0xba, 0x3a9, 0xe6, 0xf8,
    0xbf, 0xa1, 0xac, 0x221a, 0x192, 0x2248, 0x2206, 0xab, 0xbb, 0x2026, 0xa0, 0xc0, 0xc3, 0xd5, 0x152, 0x153,
    0x2013, 0x2014, 0x201c, 0x201d, 0x2018, 0x2019, 0xf7, 0x25ca, 0xff, 0x178, 0x2044, 0x20ac, 0x2039, 0x203a, 0xfb01, 0xfb02,
    0x2021, 0xb7, 0x201a, 0x201e, 0x2030, 0xc2, 0xca, 0xc1, 0xcb, 0xc8, 0xcd, 0xce, 0xcf, 0xcc, 0xd3, 0xd4,
    0xf8ff, 0xd2, 0xda, 0xdb, 0xd9, 0x131, 0x2c6, 0x2dc, 0xaf, 0x2d8, 0x2d9, 0x2da, 0xb8, 0x2dd, 0x2db, 0x2c7,
};
static int tk_put_utf8(char *o, uint32_t c)     /* up to 4 bytes */
{
    if (c < 0x80)
        return o[0] = (char)c, 1;
    if (c < 0x800)
        return o[0] = (char)(0xc0 | c >> 6), o[1] = (char)(0x80 | (c & 63)), 2;
    if (c < 0x10000)
        return o[0] = (char)(0xe0 | c >> 12), o[1] = (char)(0x80 | (c >> 6 & 63)), o[2] = (char)(0x80 | (c & 63)), 3;
    return o[0] = (char)(0xf0 | c >> 18), o[1] = (char)(0x80 | (c >> 12 & 63)), o[2] = (char)(0x80 | (c >> 6 & 63)), o[3] = (char)(0x80 | (c & 63)), 4;
}
/* One character as we can show it, up to 4 bytes; what has no letter here
 * becomes the nearest thing people typed before there were pictures. */
static int tk_put_roman(char *o, uint32_t c)
{
    static const struct { uint32_t from, to; char as[5]; } near[] = {
        { 0x2010, 0x2012, "-" }, { 0x2015, 0x2015, "\xd1" }, { 0x2212, 0x2212, "-" }, { 0x2000, 0x200a, " " }, { 0x202f, 0x202f, " " },
        { 0x200b, 0x200f, "" }, { 0xfe00, 0xfe0f, "" }, { 0x1f3fb, 0x1f3ff, "" }, { 0x2192, 0x2192, "->" }, { 0x2190, 0x2190, "<-" },
        { 0xd7, 0xd7, "x" }, { 0x2713, 0x2714, "\xc3" }, { 0x2764, 0x2764, "<3" }, { 0x2665, 0x2665, "<3" }, { 0x1f493, 0x1f49f, "<3" },
        { 0x1f600, 0x1f606, ":D" }, { 0x1f609, 0x1f609, ";)" }, { 0x1f60a, 0x1f60d, ":)" }, { 0x1f60e, 0x1f60e, "B)" }, { 0x1f61b, 0x1f61d, ":P" },
        { 0x1f622, 0x1f62d, ":'(" }, { 0x1f62e, 0x1f632, ":O" }, { 0x1f641, 0x1f641, ":(" }, { 0x1f642, 0x1f642, ":)" }, { 0x1f607, 0x1f64f, ":)" },
        { 0x1f000, 0x1faff, "*" }, { 0x2600, 0x27bf, "*" },
    };
    if (c < 0x80)
        return c == '\n' || c >= 32 ? (o[0] = (char)c, 1) : c == '\t' ? (o[0] = ' ', 1) : 0;
    for (int i = 0; i < 128; i++)
        if (tk_roman[i] == c)
            return o[0] = (char)(128 + i), 1;
    for (unsigned i = 0; i < sizeof near / sizeof *near; i++)
        if (c >= near[i].from && c <= near[i].to) {
            int n = (int)strlen(near[i].as);
            memcpy(o, near[i].as, (size_t)n);
            return n;
        }
    return o[0] = '?', 1;
}

/* ---- writing JSON ---- */
struct tk_out { char *p; int n, cap; bool full; };
static void tk_raw(struct tk_out *o, const char *s, int n)
{
    if (o->n + n > o->cap) {
        o->full = true;
        return;
    }
    memcpy(o->p + o->n, s, (size_t)n);
    o->n += n;
}
static void tk_puts(struct tk_out *o, const char *s) { tk_raw(o, s, (int)strlen(s)); }
static void tk_string(struct tk_out *o, const char *s, int n)          /* Mac Roman in, quoted UTF-8 out */
{
    tk_puts(o, "\"");
    for (int i = 0; i < n; i++) {
        uint8_t c = (uint8_t)s[i];
        char u[8];
        if (c == '"' || c == '\\')
            u[0] = '\\', u[1] = (char)c, tk_raw(o, u, 2);
        else if (c == '\n')
            tk_raw(o, "\\n", 2);
        else if (c < 32)
            tk_raw(o, " ", 1);
        else
            tk_raw(o, u, tk_put_utf8(u, c < 128 ? c : tk_roman[c - 128]));
    }
    tk_puts(o, "\"");
}

/* ---- reading JSON: a value by its path, "delta.text"; objects only ---- */
static const char *tk_space(const char *p, const char *e)
{
    while (p < e && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n'))
        p++;
    return p;
}
static const char *tk_skip_string(const char *p, const char *e)        /* p at the quote; after the other one */
{
    for (p++; p < e && *p != '"'; p++)
        if (*p == '\\')
            p++;
    return p < e ? p + 1 : e;
}
static const char *tk_skip(const char *p, const char *e)               /* over any value */
{
    int deep = 0;
    do {
        p = tk_space(p, e);
        if (p >= e)
            return e;
        if (*p == '"') {
            p = tk_skip_string(p, e);
        } else if (*p == '{' || *p == '[') {
            deep++, p++;
        } else if (*p == '}' || *p == ']') {
            deep--, p++;
        } else if (*p == ',' || *p == ':') {
            p++;
        } else {
            while (p < e && *p != ',' && *p != '}' && *p != ']' && *p != ' ' && *p != ':' && *p != '"' && *p != '\r' && *p != '\n' && *p != '\t' && *p != '{' && *p != '[')
                p++;
        }
    } while (deep > 0);
    return p;
}
static const char *tk_find(const char *p, const char *e, const char *path)     /* where the value starts, or NULL */
{
    for (;;) {
        int n = 0;
        while (path[n] && path[n] != '.')
            n++;
        p = tk_space(p, e);
        if (p >= e || *p != '{')
            return NULL;
        p = tk_space(p + 1, e);
        for (;;) {
            if (p >= e || *p != '"')
                return NULL;
            const char *k = p + 1;
            p = tk_skip_string(p, e);
            bool same = p - k - 1 == n && !memcmp(k, path, (size_t)n);
            p = tk_space(p, e);
            if (p >= e || *p != ':')
                return NULL;
            p = tk_space(p + 1, e);
            if (same)
                break;
            p = tk_space(tk_skip(p, e), e);
            if (p >= e || *p != ',')
                return NULL;
            p = tk_space(p + 1, e);
        }
        if (!path[n])
            return p < e ? p : NULL;
        path += n + 1;
    }
}
static int tk_hex4(const char *p, const char *e)
{
    int v = 0;
    if (e - p < 4)
        return -1;
    for (int i = 0; i < 4; i++) {
        int c = p[i], d = c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1;
        if (d < 0)
            return -1;
        v = v * 16 + d;
    }
    return v;
}
/* The string at that path, as Mac Roman. Its length, or -1 if there is none. */
static int tk_get(const char *p, const char *e, const char *path, char *out, int cap)
{
    int n = 0;
    out[0] = 0;
    p = tk_find(p, e, path);
    if (!p || *p != '"')
        return -1;
    for (p++; p < e && *p != '"';) {
        uint32_t c = (uint8_t)*p++;
        if (c == '\\') {
            if (p >= e)
                break;
            c = (uint8_t)*p++;
            if (c == 'n') {
                c = '\n';
            } else if (c == 't') {
                c = ' ';
            } else if (c == 'r' || c == 'b' || c == 'f') {
                continue;
            } else if (c == 'u') {
                int v = tk_hex4(p, e);
                if (v < 0)
                    break;
                p += 4;
                c = (uint32_t)v;
                if (c >= 0xd800 && c < 0xdc00 && e - p >= 6 && p[0] == '\\' && p[1] == 'u') {
                    v = tk_hex4(p + 2, e);
                    if (v >= 0xdc00 && v < 0xe000) {
                        c = 0x10000 + ((c - 0xd800) << 10) + (uint32_t)(v - 0xdc00);
                        p += 6;
                    }
                }
            }
        } else if (c >= 0xc0) {
            int more = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : 1;
            c &= 0x3fu >> more;
            while (more-- && p < e && ((uint8_t)*p & 0xc0) == 0x80)
                c = c << 6 | ((uint8_t)*p++ & 63);
        } else if (c >= 0x80) {
            continue;                   /* half a character */
        }
        char r[8];
        int k = tk_put_roman(r, c);
        if (n + k >= cap)
            break;
        memcpy(out + n, r, (size_t)k);
        n += k;
    }
    out[n] = 0;
    return n;
}

/* ---- the question ---- */
struct tk_ask {
    int service;                        /* TK_CLAUDE, TK_OWN */
    const char *host;                   /* "api.anthropic.com", "192.168.1.20:11434" */
    const char *model, *key;            /* no key for one's own */
    const char *who;                    /* the character, for the model */
    const char *chat;                   /* 'u' or 'b' or '-', the words, '\1'; again and again. '-' is for the reader only */
    int nchat;
};
static bool tk_word_ok(const char *s)   /* fit for a line of a request: nothing that could end it */
{
    if (!*s)
        return false;
    for (; *s; s++)
        if (*s < 33 || *s > 126)
            return false;
    return true;
}
static bool tk_is_haiku(const char *model)
{
    for (; *model; model++)
        if (!memcmp(model, "haiku", MIN(strlen(model), 5u)) && strlen(model) >= 5)
            return true;
    return false;
}
static int tk_request(const struct tk_ask *a, char *out, int cap)      /* its length, or -1 */
{
    enum { HEAD = 900 };
    if (cap < HEAD + 100 || !tk_word_ok(a->host) || !tk_word_ok(a->model) || (a->service == TK_CLAUDE && !tk_word_ok(a->key)))
        return -1;
    struct tk_out o = { out + HEAD, 0, cap - HEAD, false };
    tk_puts(&o, "{\"model\":");
    tk_string(&o, a->model, (int)strlen(a->model));
    tk_puts(&o, ",\"stream\":true,");
    if (a->service == TK_CLAUDE) {
        tk_puts(&o, "\"max_tokens\":4096,\"cache_control\":{\"type\":\"ephemeral\"},\"output_config\":{\"effort\":\"low\"},");
        if (!tk_is_haiku(a->model))     /* if a model declines, another may answer */
            tk_puts(&o, "\"fallbacks\":\"default\",");
        tk_puts(&o, "\"system\":");
        tk_string(&o, a->who, (int)strlen(a->who));
        tk_puts(&o, ",\"messages\":[");
    } else {
        tk_puts(&o, "\"messages\":[{\"role\":\"system\",\"content\":");
        tk_string(&o, a->who, (int)strlen(a->who));
        tk_puts(&o, "}");
    }
    int said = 0;
    char last = 'b';                    /* the first must be ours, and then turn about */
    bool open = false;
    for (int i = 0; i < a->nchat;) {
        char role = a->chat[i++];
        int from = i;
        while (i < a->nchat && a->chat[i] != '\1')
            i++;
        int n = i - from;
        i++;
        if ((role != 'u' && role != 'b') || !n || (!said && role == 'b'))
            continue;
        if (role == last && open) {     /* two in a row: one message */
            o.n -= 2;                   /* the quote and the bracket */
            tk_puts(&o, "\\n");
            int at = o.n;
            tk_string(&o, a->chat + from, n);
            if (!o.full)                /* without its first quote */
                memmove(o.p + at, o.p + at + 1, (size_t)(--o.n - at));
            tk_puts(&o, "}");
            continue;
        }
        tk_puts(&o, said || a->service == TK_OWN ? ",{\"role\":" : "{\"role\":");
        tk_puts(&o, role == 'u' ? "\"user\",\"content\":" : "\"assistant\",\"content\":");
        tk_string(&o, a->chat + from, n);
        tk_puts(&o, "}");
        last = role;
        open = true;
        said++;
    }
    tk_puts(&o, "]}");
    if (o.full || !said || last != 'u')
        return -1;
    int h;
    if (a->service == TK_CLAUDE)
        h = ksnprintf(out, HEAD, "POST /v1/messages HTTP/1.1\r\nHost: %s\r\nConnection: close\r\nContent-Type: application/json\r\nContent-Length: %d\r\n"
                      "x-api-key: %s\r\nanthropic-version: 2026-10-21\r\n%s\r\n", a->host, o.n, a->key,
                      tk_is_haiku(a->model) ? "" : "anthropic-beta: server-side-fallback-2026-07-01\r\n");
    else
        h = ksnprintf(out, HEAD, "POST /api/chat HTTP/1.1\r\nHost: %s\r\nConnection: close\r\nContent-Type: application/json\r\nContent-Length: %d\r\n\r\n", a->host, o.n);
    if (h >= HEAD)
        return -1;
    memmove(out + h, out + HEAD, (size_t)o.n);
    return h + o.n;
}

/* ---- the answer, as it comes ---- */
enum { TK_BUSY, TK_DONE, TK_CUT, TK_DECLINED, TK_LONG, TK_FAILED };
struct tk_in {
    int service, status, state;         /* state: TK_... */
    char type[40], why[300];            /* a failure: the service's own kind and words */
    int part;                           /* 0 head, 1 body, 2 a chunk's size, 3 a chunk, 4 after one, 5 the end */
    bool chunked, over, after;          /* over: this line is too long and is let go; after: past a chunk's size */
    uint32_t left;
    int n;
    char line[TK_LINE];
};
static void tk_begin(struct tk_in *t, int service)
{
    memset(t, 0, sizeof *t - sizeof t->line);
    t->service = service;
}
static bool tk_starts(const char *s, const char *with)                 /* capitals or not */
{
    for (; *with; s++, with++)
        if ((*s >= 'A' && *s <= 'Z' ? *s + 32 : *s) != *with)
            return false;
    return true;
}
/* A line of the answer. The words in it go to say, up to cap. */
static int tk_line(struct tk_in *t, char *say, int cap)
{
    const char *p = t->line, *e = p + t->n;
    char w[40];
    if (t->status != 200 && t->why[0])
        return 0;
    if (t->status != 200) {             /* {"type":"error","error":{"type":..,"message":..}} or {"error":".."} */
        if (tk_get(p, e, "error.message", t->why, sizeof t->why) >= 0)
            tk_get(p, e, "error.type", t->type, sizeof t->type);
        else
            tk_get(p, e, "error", t->why, sizeof t->why);
        return 0;
    }
    if (t->service == TK_OWN) {
        if (tk_get(p, e, "error", t->why, sizeof t->why) >= 0) {
            t->state = TK_FAILED;
            return 0;
        }
        const char *d = tk_find(p, e, "done");
        int n = tk_get(p, e, "message.content", say, cap);
        if (d && *d == 't')
            t->state = tk_get(p, e, "done_reason", w, sizeof w) == 6 && !strcmp(w, "length") ? TK_LONG : TK_DONE;
        return MAX(n, 0);
    }
    if (t->n < 5 || memcmp(p, "data:", 5))
        return 0;
    p += 5;
    if (tk_get(p, e, "type", w, sizeof w) < 0)
        return 0;
    if (!strcmp(w, "content_block_delta")) {
        if (tk_get(p, e, "delta.type", w, sizeof w) > 0 && !strcmp(w, "text_delta"))
            return MAX(tk_get(p, e, "delta.text", say, cap), 0);
    } else if (!strcmp(w, "message_delta")) {
        if (tk_get(p, e, "delta.stop_reason", w, sizeof w) > 0)
            t->state = !strcmp(w, "refusal") ? TK_DECLINED : !strcmp(w, "max_tokens") ? TK_LONG : t->state;
    } else if (!strcmp(w, "message_stop")) {
        if (t->state == TK_BUSY)
            t->state = TK_DONE;
    } else if (!strcmp(w, "error")) {
        tk_get(p, e, "error.type", t->type, sizeof t->type);
        tk_get(p, e, "error.message", t->why, sizeof t->why);
        t->state = TK_FAILED;
    }
    return 0;
}
static bool tk_in_body(const struct tk_in *t) { return t->part == 1 || t->part >= 3; }
/* Some bytes of the answer: takes as many as it can until it has words to
 * say, and tells how many. *said: how many letters are in say. */
static int tk_feed(struct tk_in *t, const char *p, int n, char *say, int cap, int *said)
{
    int i = 0;
    *said = 0;
    say[0] = 0;
    while (i < n && !*said && t->state == TK_BUSY && t->part != 5) {
        char c = p[i++];
        if (t->part == 2) {             /* a chunk's size, in hex */
            int d = c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1;
            if (c == '\n')
                t->part = t->left ? 3 : 5;
            else if (d >= 0 && !t->after && t->left < 1u << 24)
                t->left = t->left * 16 + (uint32_t)d;
            else
                t->after = true;        /* a chunk's extension: nothing to us */
            continue;
        }
        if (t->part == 4) {             /* the line end after a chunk */
            if (c == '\n')
                t->part = 2, t->left = 0, t->after = false;
            continue;
        }
        bool body = t->part != 0;
        if (t->part == 3 && !--t->left)
            t->part = 4;
        if (c != '\n') {
            if (t->n < TK_LINE - 1)
                t->line[t->n++] = c;
            else
                t->over = true;
            continue;
        }
        while (t->n && t->line[t->n - 1] == '\r')
            t->n--;
        t->line[t->n] = 0;
        if (body) {
            if (!t->over)
                *said = tk_line(t, say, cap);
        } else if (!t->status) {
            const char *l = t->line;
            if (t->n < 12 || !tk_starts(l, "http/1.") || l[9] < '1' || l[9] > '5' || l[10] < '0' || l[10] > '9' || l[11] < '0' || l[11] > '9') {
                t->state = TK_FAILED;
                ksnprintf(t->why, sizeof t->why, "What answered is not a web server.");
            } else {
                t->status = (l[9] - '0') * 100 + (l[10] - '0') * 10 + l[11] - '0';
            }
        } else if (t->n) {
            if (tk_starts(t->line, "transfer-encoding:"))
                for (int k = 18; k < t->n; k++)
                    t->chunked |= tk_starts(t->line + k, "chunked");
        } else if (t->status < 200) {
            t->status = 0;              /* "100 Continue": the real one follows */
        } else {
            t->part = t->chunked ? 2 : 1;
            t->left = 0;
        }
        t->n = 0;
        t->over = false;
    }
    return i;
}
/* The connection has ended (or part is 5): the last words, if any, and t->state is no longer TK_BUSY. */
static int tk_end(struct tk_in *t, char *say, int cap)
{
    int n = 0;
    say[0] = 0;
    if (t->state != TK_BUSY)
        return 0;
    t->line[t->n] = 0;
    if (tk_in_body(t) && t->n && !t->over)
        n = tk_line(t, say, cap);
    t->n = 0;
    if (t->state == TK_BUSY)
        t->state = t->status && t->status != 200 ? TK_FAILED : TK_CUT;
    return n;
}
/* What went wrong, for a person. */
static void tk_explain(const struct tk_in *t, char *out, int cap)
{
    bool claude = t->service == TK_CLAUDE;
    const char *s;
    switch (t->state) {
    case TK_DECLINED: s = "The model declined to answer that. Try asking in another way."; break;
    case TK_LONG: s = "The answer was too long and stops here."; break;
    case TK_CUT: s = "The answer was cut off."; break;
    case TK_FAILED:
        if (claude && t->status == 401)
            s = "The key was not accepted. Look at it in Settings.";
        else if (claude && t->status == 402)
            s = "The account that the key belongs to has a billing problem. Look at it in the Claude Console.";
        else if (claude && t->status == 403)
            s = "The key is not allowed to do this.";
        else if (t->status == 404)
            s = claude ? "The service doesn't know this model." : "The server has no model of that name.";
        else if (t->status == 413)
            s = "The conversation is too long to send. Clear it and start again.";
        else if (t->status == 429)
            s = "Too many messages in a short time, or the account's limit is reached. Wait a little and try again.";
        else if (t->status == 529 || !strcmp(t->type, "overloaded_error"))
            s = "The service is very busy. Try again in a minute.";
        else if (t->status >= 500 && !t->why[0])
            s = "The service has a problem of its own. Try again in a minute.";
        else {
            ksnprintf(out, (size_t)cap, "%s", t->why[0] ? t->why : "The server's answer made no sense.");
            return;
        }
        break;
    default: s = ""; break;
    }
    ksnprintf(out, (size_t)cap, "%s", s);
}
