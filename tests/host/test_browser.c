/*
 * Host test for the Web Browser's core (apps/browser/core.c): URLs
 * against RFC 3986's examples, HTTP heads and chunked bodies, the HTML
 * reader's layout, character sets, forms, and damaged input under ASan.
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../apps/browser/core.c"

static int checks, failures;
#define CHECK(c, ...)                                                       \
    do {                                                                    \
        checks++;                                                           \
        if (!(c)) {                                                         \
            failures++;                                                     \
            printf("FAIL %s:%d: %s: ", __FILE__, __LINE__, #c);             \
            printf(__VA_ARGS__);                                            \
            printf("\n");                                                   \
        }                                                                   \
    } while (0)

/* A pretend font: every character is 0.6 of the size wide. */
static int measure(void *ctx, uint8_t style, const char *s, int n)
{
    (void)ctx, (void)s;
    int size = bw_sizes[BW_SIZE_IX(style)];
    return n * (size * 6 / 10 + ((BW_FACE(style) & BW_BOLD) ? 1 : 0));
}

static void metrics(void *ctx, uint8_t style, int *a, int *d)
{
    (void)ctx;
    int size = bw_sizes[BW_SIZE_IX(style)];
    *a = size;
    *d = size / 4 + 1;
}

static char pool[1 << 20];
static struct bw_run runs[20000];
static struct bw_doc doc;

static struct bw_doc *lay(const char *html, int width)
{
    memset(&doc, 0, sizeof doc);
    doc.pool = pool;
    doc.pool_cap = sizeof pool;
    doc.runs = runs;
    doc.runs_cap = (int)(sizeof runs / sizeof runs[0]);
    doc.measure = measure;
    doc.metrics = metrics;
    size_t n = strlen(html);
    bw_layout(&doc, html, n, bw_guess_charset(html, n, NULL), false, width);
    return &doc;
}

/* all the page's text, runs joined by '|' */
static const char *text_of(const struct bw_doc *d)
{
    static char t[65536];
    t[0] = 0;
    for (int i = 0; i < d->nruns; i++)
        if (d->runs[i].kind == BW_TEXT) {
            if (t[0])
                strcat(t, "|");
            strncat(t, d->pool + d->runs[i].text, sizeof t - strlen(t) - 2);
        }
    return t;
}

static void test_urls(void)
{
    struct bw_url u;
    char out[BW_URL_MAX];
    CHECK(bw_url_parse("example.com", &u) && !strcmp(u.scheme, "http") && !strcmp(u.host, "example.com") &&
              !strcmp(u.path, "/") && !u.port, "typed host");
    CHECK(bw_url_parse("  HTTP://Example.COM:80/a/B?x=1#frag ", &u) && !strcmp(u.host, "example.com") && !u.port &&
              !strcmp(u.path, "/a/B?x=1") && !strcmp(u.frag, "frag"), "full: %s %d %s", u.host, u.port, u.path);
    bw_url_format(&u, out, sizeof out);
    CHECK(!strcmp(out, "http://example.com/a/B?x=1#frag"), "%s", out);
    CHECK(bw_url_parse("localhost:8080/x", &u) && !strcmp(u.host, "localhost") && u.port == 8080 &&
              !strcmp(u.path, "/x"), "host:port %s %d", u.host, u.port);
    CHECK(bw_url_parse("https://x.org:8443", &u) && u.port == 8443 && !strcmp(u.scheme, "https"), "https port");
    bw_url_format(&u, out, sizeof out);
    CHECK(!strcmp(out, "https://x.org:8443/"), "%s", out);
    CHECK(bw_url_parse("about:home", &u) && !strcmp(u.scheme, "about") && !strcmp(u.path, "home"), "about");
    CHECK(!bw_url_parse("two words", &u), "words are not an address");
    CHECK(!bw_url_parse("", &u) && !bw_url_parse("http://", &u), "empty");
    CHECK(!bw_url_parse("http://a:99999/", &u) && !bw_url_parse("http://a:x/", &u), "bad port");
    CHECK(bw_url_parse("http://user:pw@host.net/", &u) && !strcmp(u.host, "host.net"), "user info dropped");

    /* RFC 3986 section 5.4 */
    static const char *const ex[][2] = {
        {"g:h", "g:h"}, {"g", "http://a/b/c/g"}, {"./g", "http://a/b/c/g"}, {"g/", "http://a/b/c/g/"},
        {"/g", "http://a/g"}, {"//g", "http://g/"}, {"?y", "http://a/b/c/d;p?y"}, {"g?y", "http://a/b/c/g?y"},
        {"#s", "http://a/b/c/d;p?q#s"}, {"g#s", "http://a/b/c/g#s"}, {"g?y#s", "http://a/b/c/g?y#s"},
        {";x", "http://a/b/c/;x"}, {"g;x", "http://a/b/c/g;x"}, {"", "http://a/b/c/d;p?q"},
        {".", "http://a/b/c/"}, {"./", "http://a/b/c/"}, {"..", "http://a/b/"}, {"../", "http://a/b/"},
        {"../g", "http://a/b/g"}, {"../..", "http://a/"}, {"../../", "http://a/"}, {"../../g", "http://a/g"},
        {"../../../g", "http://a/g"}, {"../../../../g", "http://a/g"}, {"/./g", "http://a/g"},
        {"/../g", "http://a/g"}, {"g.", "http://a/b/c/g."}, {".g", "http://a/b/c/.g"}, {"g..", "http://a/b/c/g.."},
        {"..g", "http://a/b/c/..g"}, {"./../g", "http://a/b/g"}, {"./g/.", "http://a/b/c/g/"},
        {"g/./h", "http://a/b/c/g/h"}, {"g/../h", "http://a/b/c/h"}, {"g;x=1/./y", "http://a/b/c/g;x=1/y"},
        {"g;x=1/../y", "http://a/b/c/y"}, {"g?y/./x", "http://a/b/c/g?y/./x"},
        {"g?y/../x", "http://a/b/c/g?y/../x"}, {"g#s/./x", "http://a/b/c/g#s/./x"},
        {"HTTP://Other.org/x", "http://other.org/x"}, {"mailto:someone@example.com", "mailto:someone@example.com"},
        {" g\n h ", "http://a/b/c/g%20h"}, {"a b", "http://a/b/c/a%20b"},
    };
    for (unsigned i = 0; i < sizeof ex / sizeof ex[0]; i++) {
        bw_url_resolve("http://a/b/c/d;p?q", ex[i][0], out, sizeof out);
        CHECK(!strcmp(out, ex[i][1]), "resolve \"%s\": %s, not %s", ex[i][0], out, ex[i][1]);
    }
    bw_url_resolve("https://h.org:8443/dir/page.html", "img/x.png", out, sizeof out);
    CHECK(!strcmp(out, "https://h.org:8443/dir/img/x.png"), "%s", out);

    out[0] = 0;
    bw_url_encode(out, sizeof out, "a b&c=d/\xe9");
    CHECK(!strcmp(out, "a+b%26c%3Dd%2F%E9"), "%s", out);
}

static void test_http(void)
{
    struct bw_http h;
    const char *r = "HTTP/1.1 301 Moved Permanently\r\nLocation: http://x.org/new\r\n"
                    "Content-Type: Text/HTML; Charset=\"ISO-8859-1\"\r\nContent-Length: 12\r\n\r\nbody";
    int n = bw_http_head(r, strlen(r), &h);
    CHECK(n > 0 && !strcmp(r + n, "body"), "head length %d", n);
    CHECK(h.status == 301 && !strcmp(h.location, "http://x.org/new") && !strcmp(h.ctype, "text/html") &&
              !strcmp(h.charset, "iso-8859-1") && h.length == 12 && !h.chunked,
          "%d %s %s %s %ld", h.status, h.location, h.ctype, h.charset, h.length);
    const char *r2 = "HTTP/1.0 200 OK\nTransfer-Encoding: chunked\ncontent-type: text/plain\n\n";
    CHECK(bw_http_head(r2, strlen(r2), &h) > 0 && h.chunked && h.status == 200 && !strcmp(h.ctype, "text/plain") &&
              h.length == -1, "bare newlines");
    CHECK(bw_http_head("HTTP/1.1 200 OK\r\nX: y\r\n", 23, &h) == 0, "not all there");
    CHECK(bw_http_head("SSH-2.0-OpenSSH\r\n\r\n", 19, &h) == -1, "not HTTP");
    CHECK(bw_http_head("HTTP/1.1 2x0 OK\r\n\r\n", 19, &h) == -1, "bad status");

    char b[] = "4\r\nWiki\r\n5;ext=1\r\npedia\r\nE\r\n in\r\n\r\nchunks.\r\n0\r\n\r\n";
    size_t m = bw_http_dechunk(b, strlen(b));
    CHECK(m == 23 && !memcmp(b, "Wikipedia in\r\n\r\nchunks.", 23), "dechunk %zu %.*s", m, (int)m, b);
    char c[] = "ff\r\nshort";
    m = bw_http_dechunk(c, strlen(c));
    CHECK(m == 5 && !memcmp(c, "short", 5), "cut short %zu", m);
}

static int count_kind(const struct bw_doc *d, int kind)
{
    int k = 0;
    for (int i = 0; i < d->nruns; i++)
        k += d->runs[i].kind == kind;
    return k;
}

static void test_layout(void)
{
    struct bw_doc *d = lay("<!DOCTYPE html><html><head><title>Hi &amp; there</title>"
                           "<style>p { color: red }</style><script>if (a < b) document.write('x')</script></head>"
                           "<body><h1>Heading</h1><!-- a <comment> --><p>One <a href='/x?a=1&amp;b=2'>two "
                           "words</a> three</p><ul><li>apple<li>pear</ul><ol><li>first<li>second</ol></body>",
                           600);
    CHECK(!strcmp(d->title, "Hi & there"), "title %s", d->title);
    const char *t = text_of(d);
    CHECK(!strstr(t, "color") && !strstr(t, "document") && !strstr(t, "comment"), "hidden text shown: %s", t);
    CHECK(strstr(t, "Heading") && strstr(t, "One") && strstr(t, "two words") && strstr(t, "three") &&
              strstr(t, "1.") && strstr(t, "2.") && strstr(t, "second"), "%s", t);
    CHECK(d->nlinks == 1 && !strcmp(d->pool + d->links[0], "/x?a=1&b=2"), "link %s", d->pool + d->links[0]);
    CHECK(count_kind(d, BW_BULLET) == 2, "bullets %d", count_kind(d, BW_BULLET));
    int head = -1, link = -1;
    for (int i = 0; i < d->nruns; i++) {
        if (d->runs[i].kind == BW_TEXT && !strcmp(d->pool + d->runs[i].text, "Heading"))
            head = i;
        if (d->runs[i].link == 0)
            link = i;
    }
    CHECK(head >= 0 && BW_FAMILY(d->runs[head].style) == BW_HEAD && BW_SIZE_IX(d->runs[head].style) == 5 &&
              (BW_FACE(d->runs[head].style) & BW_BOLD), "h1 style");
    CHECK(link >= 0 && d->runs[link].colour == BW_LINK && (BW_FACE(d->runs[link].style) & BW_ULINE), "link style");
    /* runs go down the page */
    for (int i = 1; i < d->nruns; i++)
        CHECK(d->runs[i].y >= d->runs[i - 1].y || d->runs[i].kind == BW_BULLET ||
                  d->runs[i - 1].kind == BW_BULLET, "run %d above run %d", i, i - 1);
    CHECK(bw_hit(d, d->runs[link].x + 2, d->runs[link].y - 2) == link, "hit the link");
    CHECK(bw_hit(d, 5000, 5000) == -1, "hit nothing");

    /* wrapping */
    char big[20000] = "<p>";
    for (int i = 0; i < 400; i++)
        strcat(big, "lorem ipsum dolor ");
    strcat(big, "</p><p>Averyveryveryveryveryveryveryveryveryveryveryveryveryverylongwordindeed</p>");
    d = lay(big, 300);
    int lines = 0;
    int32_t last_y = -1;
    bool inside = true;
    for (int i = 0; i < d->nruns; i++) {
        if (d->runs[i].y != last_y)
            lines++;
        last_y = d->runs[i].y;
        if (d->runs[i].x < 10 || d->runs[i].x + d->runs[i].w > 290)
            inside = false;
    }
    CHECK(lines > 30 && inside, "wrapped into %d lines, inside %d", lines, inside);
    CHECK(d->height > lines * 10, "height %d", d->height);

    /* character sets */
    d = lay("<p>caf\xc3\xa9 &eacute; &#233; &#x2014; &mdash; &#150; &bogus; &amp &lt;tag&gt;</p>", 600);
    CHECK(!strcmp(text_of(d), "caf\x8e \x8e \x8e \xd1 \xd1 \xd0 &bogus; & <tag>"), "utf-8: %s", text_of(d));
    d = lay("<meta charset=iso-8859-1><p>caf\xe9 \x93quoted\x94</p>", 600);
    CHECK(!strcmp(text_of(d), "caf\x8e \xd2quoted\xd3"), "latin-1: %s", text_of(d));
    CHECK(bw_guess_charset("caf\xe9", 4, NULL) == BW_LATIN1, "not UTF-8");
    CHECK(bw_guess_charset("caf\xc3\xa9", 5, NULL) == BW_UTF8, "UTF-8");
    CHECK(bw_guess_charset("x", 1, "Windows-1252") == BW_LATIN1 && bw_guess_charset("x", 1, "utf-8") == BW_UTF8,
          "from HTTP");
    CHECK(bw_mac_roman(0x20ac) == 0xdb && bw_mac_roman(0x00fc) == 0x9f && bw_mac_roman(0x4e2d) == '?',
          "mac roman");

    /* whitespace */
    d = lay("<p>  a \n\n  b\t\tc  </p><pre>x  y\n\n z</pre>", 600);
    t = text_of(d);
    CHECK(!strcmp(t, "a b c|x  y| z"), "spaces: \"%s\"", t);
    d = lay("<pre>\r\n  10 PRINT\n  20 END\n</pre>", 600);       /* the newline after <pre> goes */
    t = text_of(d);
    CHECK(!strcmp(t, "  10 PRINT|  20 END"), "pre start: \"%s\"", t);

    /* forms */
    d = lay("<form action=\"/search\" method=get>Find: <input name=q value=\"a &amp; b\" size=30>"
            "<input type=hidden name=lang value=en><input type=checkbox name=all checked>"
            "<input type=submit value=Go><button>Send <b>it</b></button></form>"
            "<form method=POST><input type=password name=pw></form>", 600);
    CHECK(d->nforms == 2 && !strcmp(d->pool + d->forms[0].action, "/search") && !d->forms[0].post &&
              d->forms[1].post, "forms %d", d->nforms);
    CHECK(d->ninputs == 6, "inputs %d", d->ninputs);
    CHECK(!strcmp(d->inputs[0].name, "q") && !strcmp(d->inputs[0].value, "a & b") && d->inputs[0].form == 0,
          "q: %s", d->inputs[0].value);
    CHECK(d->inputs[1].type == BW_IN_HIDDEN && d->inputs[2].type == BW_IN_CHECK && d->inputs[2].checked &&
              d->inputs[3].type == BW_IN_SUBMIT && !strcmp(d->inputs[3].value, "Go") &&
              d->inputs[4].type == BW_IN_SUBMIT && !strcmp(d->inputs[4].value, "Send it") &&
              d->inputs[5].type == BW_IN_PASSWORD && d->inputs[5].form == 1, "input kinds: %s", d->inputs[4].value);
    CHECK(count_kind(d, BW_FIELD) == 2 && count_kind(d, BW_BUTTON) == 2 && count_kind(d, BW_CHECK) == 1, "boxes");

    /* anchors, tables, rules, base */
    d = lay("<base href='http://b.org/'><p>top</p><h2 id=sec>Section</h2><a name=old>x</a><hr>"
            "<table><tr><th>A</th><td>B</td></tr><tr><td>C</td></tr></table>", 600);
    CHECK(bw_anchor_y(d, "sec") > 0 && bw_anchor_y(d, "old") > bw_anchor_y(d, "sec") && bw_anchor_y(d, "no") < 0,
          "anchors %d %d", bw_anchor_y(d, "sec"), bw_anchor_y(d, "old"));
    CHECK(count_kind(d, BW_RULE) == 1 && !strcmp(d->base, "http://b.org/"), "rule, base");
    int ya = -1, yb = -2, yc = -3;
    for (int i = 0; i < d->nruns; i++) {
        const char *s = d->pool + d->runs[i].text;
        if (!strcmp(s, "A")) ya = d->runs[i].y;
        if (!strcmp(s, "B")) yb = d->runs[i].y;
        if (!strcmp(s, "C")) yc = d->runs[i].y;
    }
    CHECK(ya == yb && yc > yb, "table rows %d %d %d", ya, yb, yc);

    /* plain text */
    memset(&doc, 0, sizeof doc);
    doc.pool = pool;
    doc.pool_cap = sizeof pool;
    doc.runs = runs;
    doc.runs_cap = 20000;
    doc.measure = measure;
    doc.metrics = metrics;
    const char *pt = "<b>not bold</b>\n\tindented\n";
    bw_layout(&doc, pt, strlen(pt), BW_UTF8, true, 600);
    CHECK(!strcmp(text_of(&doc), "<b>not bold</b>|        indented"), "plain: %s", text_of(&doc));
}

/* Damaged and hostile input: nothing may go out of bounds (ASan). */
static void test_fuzz(void)
{
    static const char *const bits[] = {
        "<", ">", "</", "<p>", "</p>", "<a href=\"", "\">", "<li>", "</ul>", "<ul>", "<ol start=9>", "<pre>",
        "</pre>", "<h1>", "</h3>", "<script>", "</script>", "<!--", "-->", "&", "&#", "&#x", "&amp;", ";",
        "\xc3", "\xa9", "\xe2\x80", "\xf0\x9f\x98\x80", "<input name=q>", "<form>", "</form>", "<button>",
        "<table><tr><td>", "<br>", "<hr>", "<blockquote>", "</blockquote>", "word ", "   ", "\n", "\t",
        "<title>", "</title>", "<img alt='x'>", "'", "\"", "=", "<textarea>", "</textarea>", "<center>",
        "<dl><dt>t<dd>d</dl>", "<select><option>a</select>", "<b><i><u>", "</b></i></u>", "<base href=x>",
        "Averyveryveryveryveryveryveryveryveryveryveryveryveryveryverylongword",
    };
    static char in[16384];
    unsigned seed = 12345;
    for (int round = 0; round < 3000; round++) {
        size_t n = 0;
        int parts = 1 + (int)(seed % 400);
        for (int k = 0; k < parts; k++) {
            seed = seed * 1103515245u + 12345u;
            const char *b = bits[(seed >> 8) % (sizeof bits / sizeof bits[0])];
            size_t l = strlen(b);
            if (n + l >= sizeof in - 1)
                break;
            memcpy(in + n, b, l);
            n += l;
        }
        if (round % 3 == 0)
            for (size_t k = 0; k < n; k++) {
                seed = seed * 1103515245u + 12345u;
                if ((seed >> 16) % 50 == 0)
                    in[k] = (char)(seed >> 24);
            }
        /* small buffers, so running out happens too */
        static char small_pool[4096];
        static struct bw_run small_runs[64];
        memset(&doc, 0, sizeof doc);
        bool small = round & 1;
        doc.pool = small ? small_pool : pool;
        doc.pool_cap = small ? sizeof small_pool : sizeof pool;
        doc.runs = small ? small_runs : runs;
        doc.runs_cap = small ? 64 : 20000;
        doc.measure = measure;
        doc.metrics = metrics;
        int width = 40 + (int)(seed % 900);
        bw_layout(&doc, in, n, round % 5 == 0 ? BW_LATIN1 : BW_UTF8, round % 7 == 0, width);
        bool ok = doc.pool_n <= doc.pool_cap && doc.nruns <= doc.runs_cap && doc.height >= 0;
        for (int i = 0; i < doc.nruns && ok; i++)
            ok = doc.runs[i].text < doc.pool_n && doc.runs[i].link < doc.nlinks;
        CHECK(ok, "round %d", round);
        char out[BW_URL_MAX];
        in[n < 300 ? n : 300] = 0;
        bw_url_resolve("http://a/b/c?d", in, out, sizeof out);
        struct bw_url u;
        bw_url_parse(in, &u);
        struct bw_http h;
        bw_http_head(in, n, &h);
        bw_http_dechunk(in, n);
    }
}

int main(void)
{
    test_urls();
    test_http();
    test_layout();
    test_fuzz();
    printf("browser: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
