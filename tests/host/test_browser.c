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
#include <time.h>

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
static bool picture(void *ctx, const char *src, int *w, int *h)
{
    (void)ctx;
    if (strcmp(src, "known.png"))
        return false;
    *w = 200, *h = 100;
    return true;
}

static const struct bw_run *with(const char *text)
{
    for (int i = 0; i < doc.nruns; i++)
        if (doc.runs[i].kind == BW_TEXT && strstr(doc.pool + doc.runs[i].text, text))
            return &doc.runs[i];
    static struct bw_run none;
    return &none;
}

static const struct bw_run *of_kind(int kind, int nth)
{
    for (int i = 0; i < doc.nruns; i++)
        if (doc.runs[i].kind == kind && !nth--)
            return &doc.runs[i];
    static struct bw_run none;
    return &none;
}

static void test_tables(void)
{
    lay("<table><tr><td>a<td>second<tr><td>a longer one<td>x</table>after", 600);
    CHECK(with("a longer")->x == with("a")->x, "columns line up");
    CHECK(with("second")->x == with("x")->x && with("second")->x > with("a longer")->x + with("a longer")->w, "second column");
    CHECK(with("after")->y > with("a longer")->y, "what follows is below");
    /* long text wraps inside its column, beside the other one */
    lay("<table><tr><td>menu<td>word word word word word word word word word word word word word word word word word word word word "
        "word word word word word word word word word word word word word word word word word word last</table>", 400);
    CHECK(with("last")->x >= with("menu")->x + with("menu")->w && with("last")->y > with("word")->y, "wraps in its column");
    CHECK(doc.width <= 400, "fits: %d", doc.width);
    /* spans: the wide cell over both, the tall one beside both */
    lay("<table><tr><td colspan=2>both together at once<tr><td>L<td>R</table>", 600);
    CHECK(with("both")->x == with("L")->x && with("R")->x > with("L")->x && with("R")->y == with("L")->y, "colspan");
    lay("<table><tr><td rowspan=2 valign=top>tall<td>one<tr><td>two</table>", 600);
    CHECK(with("one")->x == with("two")->x && with("two")->x > with("tall")->x && with("two")->y > with("one")->y, "rowspan");
    /* tables in tables, a table without an end, widths */
    lay("<table><tr><td><table><tr><td>in<td>ner</table><td>outer</table>", 600);
    CHECK(with("in")->x < with("ner")->x && with("ner")->x < with("outer")->x, "nested");
    lay("<table width=100%><tr><td width=50%>left<td>right", 620);
    CHECK(with("right")->x > 290 && with("right")->x < 330, "half: %d", with("right")->x);
    lay("<table align=right><tr><td>edge</table>", 600);
    CHECK(with("edge")->x > 500, "a table at the right: %d", with("edge")->x);
    lay("<table><tr><td align=right width=200>r<td valign=bottom>b<br>b<br>b</table>", 600);
    CHECK(with("r")->x > 180, "right in its cell %d", with("r")->x);
    CHECK(with("r")->y > with("b")->y, "middle of a tall row");
    /* a background as big as its cell; readable text on it */
    lay("<table><tr><td bgcolor=navy>dark<td>light<br>two</table>", 600);
    const struct bw_run *f = of_kind(BW_FILL, 0);
    CHECK(f->rgb == 0x80 && f->w > with("dark")->w && f->h > 30, "fill %x %d %d", f->rgb, f->w, f->h);
    CHECK(with("dark")->rgb == 0xffffff && with("light")->rgb == 0, "text you can read");
    /* a form across cells */
    lay("<table><form action=/go><tr><td><input name=q><td><input type=submit></form></table>", 600);
    CHECK(doc.ninputs == 2 && doc.nforms == 1 && doc.inputs[0].form == 0 && doc.inputs[1].form == 0, "form %d %d", doc.ninputs, doc.nforms);
    lay("<table><caption>Title of it</caption><tr><td>c</table>", 600);
    CHECK(with("Title")->y < with("c")->y && with("Title")->len, "caption");
    /* measuring leaves nothing behind */
    lay("<table><tr><td><a href=x name=n id=m>t</a><img src=p.png width=9 height=9></table>", 600);
    CHECK(doc.nlinks == 1 && doc.nanchors == 2 && doc.nimages == 1, "%d %d %d", doc.nlinks, doc.nanchors, doc.nimages);
}

static void test_looks(void)
{
    uint32_t c;
    CHECK(bw_colour("#fc0", &c) && c == 0xffcc00, "#fc0");
    CHECK(bw_colour(" #12aBfe;", &c) && c == 0x12abfe, "#12abfe");
    CHECK(bw_colour("rgb(1, 2,300)", &c) && c == 0x0102ff, "rgb %x", c);
    CHECK(bw_colour("rgb(100% 0% 0% / 50%)", &c) && c == 0xff0000, "rgb%% %x", c);
    CHECK(bw_colour("Navy", &c) && c == 0x80, "navy");
    CHECK(!bw_colour("url(x.png)", &c) && !bw_colour("", &c) && !bw_colour("#12", &c) && !bw_colour("transparent", &c), "not colours");
    lay("<body bgcolor=#000000 text=#00ff00 link=yellow>green <a href=x>link</a> <font color=#010101>hidden?</font>", 600);
    CHECK(doc.bg == 0 && with("green")->rgb == 0xff00 && with("link")->rgb == 0xffff00 && with("hidden?")->rgb == 0xffffff, "body colours");
    lay("a <font color=red size=5>big <font size=-1>small</font> big2</font> end", 600);
    CHECK(with("big")->rgb == 0xff0000 && with("end")->rgb == 0 && BW_SIZE_IX(with("big2")->style) > BW_SIZE_IX(with("small")->style), "font");
    lay("<p align=center>mid<p>left<div style='text-align: right'>right</div>end", 600);
    CHECK(with("mid")->x > 250 && with("left")->x == 10 && with("right")->x > 500 && with("end")->x == 10, "alignment");
    lay("<div style='background:#eee;color:#900'>one<div>two</div>three</div>four", 600);
    CHECK(of_kind(BW_FILL, 0)->rgb == 0xeeeeee && with("three")->rgb == 0x990000 && with("four")->rgb == 0, "a block's colours");
    CHECK(of_kind(BW_FILL, 0)->y < with("one")->y && of_kind(BW_FILL, 0)->y + of_kind(BW_FILL, 0)->h > with("three")->y &&
          of_kind(BW_FILL, 0)->y + of_kind(BW_FILL, 0)->h < with("four")->y, "its background");
    lay("a<div style='display:none'>no<div>no</div>no<hr></div><p hidden>no</p><span style='display: none'>no</span>b", 600);
    CHECK(!strstr(text_of(&doc), "no") && !of_kind(BW_RULE, 0)->w && with("b")->len, "hidden: %s", text_of(&doc));
    lay("<p hidden>never closed", 600);
    CHECK(with("never")->len, "an element without an end isn't hidden");
}

static void test_pictures(void)
{
    memset(&doc, 0, sizeof doc);
    doc.pool = pool, doc.pool_cap = sizeof pool, doc.runs = runs, doc.runs_cap = 20000;
    doc.measure = measure, doc.metrics = metrics, doc.picture = picture;
#define LAY(t, w) bw_layout(&doc, t, strlen(t), BW_UTF8, false, w)
    LAY("x<img src=known.png alt=it>", 600);
    CHECK(of_kind(BW_IMAGE, 0)->w == 200 && of_kind(BW_IMAGE, 0)->h == 100, "its own size");
    LAY("<img src=known.png width=100>", 600);
    CHECK(of_kind(BW_IMAGE, 0)->w == 100 && of_kind(BW_IMAGE, 0)->h == 50, "by its width");
    LAY("<img src=known.png>", 120);
    CHECK(of_kind(BW_IMAGE, 0)->w == 100 && of_kind(BW_IMAGE, 0)->h == 50, "made to fit");
    LAY("<img src=other.png alt='a duck'>", 600);
    CHECK(!of_kind(BW_IMAGE, 0)->w && doc.nimages == 1 && !strcmp(text_of(&doc), "[a duck]"), "not known yet: %s", text_of(&doc));
    LAY("<img src=other.png width=30 height=40><img src=t.gif width=1 height=1>", 600);
    CHECK(of_kind(BW_IMAGE, 0)->h == 40 && doc.nimages == 1, "its place is kept; a counter is left out");
    LAY("<img src='data:image/gif;base64,xx' data-src=known.png>", 600);
    CHECK(doc.nimages == 1 && !strcmp(doc.pool + doc.images[0].src, "known.png"), "a late one");
    LAY("<table><tr><td><img src=known.png><td>text</table>", 150);
    CHECK(of_kind(BW_IMAGE, 0)->w < 150 && with("text")->x > of_kind(BW_IMAGE, 0)->w, "shrinks in a table");
}

static void test_menus(void)
{
    lay("<form><select name=s><option value=1>One<option value=2 selected> Two  words </option><option>Three</select>x"
        "<textarea name=t>some\nwords</textarea></form>", 600);
    const struct bw_input *in = &doc.inputs[0];
    CHECK(in->type == BW_IN_SELECT && in->noptions == 3 && in->chosen == 1 && !strcmp(in->value, "2"), "select %d %d %s", in->noptions, in->chosen, in->value);
    const char *p = doc.pool + in->options;
    CHECK(!strcmp(p, "One") && !strcmp(p + 4, "1") && !strcmp(p + 6, "Two words") && !strcmp(p + 16, "2") && !strcmp(p + 18, "Three") && !strcmp(p + 24, "Three"), "options");
    CHECK(of_kind(BW_MENU, 0)->input == 0 && !strcmp(text_of(&doc), "x"), "shown");
    CHECK(!strcmp(doc.inputs[1].value, "some words"), "textarea: %s", doc.inputs[1].value);
}

static void test_text(void)
{
    static char out[4000];
    lay("<h1>Title</h1><p>one two three four five six seven <b>eight</b> nine ten eleven twelve<p>next<table><tr><td>a<td>b</table>", 200);
    struct bw_place a = { 0, 0 }, b = { doc.nruns, 0 }, s1, e1;
    bw_copy_text(&doc, a, b, out, sizeof out);
    CHECK(!strcmp(out, "Title\rone two three four five six seven eight nine ten eleven twelve\rnext\ra\tb"), "copied: %s", out);
    CHECK(bw_find(&doc, "SEVEN eight nine", a, &s1, &e1), "found across styles");
    bw_copy_text(&doc, s1, e1, out, sizeof out);
    CHECK(!strcmp(out, "seven eight nine"), "it is: %s", out);
    CHECK(bw_find(&doc, "t", a, &s1, &e1) && s1.run == 0 && s1.off == 0 && bw_find(&doc, "t", e1, &s1, &e1) && s1.off == 2, "the next one");
    CHECK(!bw_find(&doc, "thirteen", a, &s1, &e1) && !bw_find(&doc, "", a, &s1, &e1), "not there");
    CHECK(bw_copy_text(&doc, a, b, out, 6) == 5, "cut");
    const struct bw_run *t = with("next");
    CHECK(bw_place_at(&doc, t->x + t->w / 2, t->y - 2, &a) && a.off == 2 && &doc.runs[a.run] == t, "a place in a word");
    CHECK(bw_place_at(&doc, 5000, 0, &a) && a.run == 0 && a.off == 5, "past a line's end");
    lay("<img src=x><hr>", 200);
    CHECK(!bw_place_at(&doc, 5, 5, &a), "no text at all");
    lay("AveryveryverylongwordthatmustbecutAveryveryverylongwordthatmustbecut", 200);
    b.run = doc.nruns, a.run = a.off = 0;
    bw_copy_text(&doc, a, b, out, sizeof out);
    CHECK(!strcmp(out, "AveryveryverylongwordthatmustbecutAveryveryverylongwordthatmustbecut"), "a cut word is whole: %s", out);
}

static void test_pieces(void)
{
    /* a chunked body fed in pieces of every size, against the one-go version */
    const char whole[] = "5\r\nhello\r\n1;x=y\r\n \r\n00a\r\n0123456789\r\n0\r\nTrailer: x\r\n\r\nmore";
    for (size_t k = 1; k < sizeof whole; k++) {
        struct bw_chunks c = { 0 };
        char got[100], buf[100];
        size_t n = 0;
        for (size_t i = 0; i < sizeof whole - 1; i += k) {
            size_t m = sizeof whole - 1 - i < k ? sizeof whole - 1 - i : k;
            memcpy(buf, whole + i, m);
            m = bw_chunk_feed(&c, buf, m);
            memcpy(got + n, buf, m);
            n += m;
        }
        CHECK(n == 16 && !memcmp(got, "hello 0123456789", 16) && c.done, "pieces of %zu: %zu", k, n);
    }
    struct bw_http h;
    const char *head = "HTTP/1.1 200 OK\r\nContent-Disposition: attachment; filename=\"a b.zip\"; x=y\r\nContent-Type: application/zip\r\n\r\n";
    CHECK(bw_http_head(head, strlen(head), &h) > 0 && h.attachment && !strcmp(h.filename, "a b.zip"), "named %s", h.filename);
}

static void test_speed(void)
{
    /* tables in tables, all the way down, many times: no blowing up */
    static char big[1 << 20];
    size_t n = 0;
    while (n < sizeof big - 400) {
        for (int k = 0; k < 12; k++)
            n += (size_t)sprintf(big + n, "<table><tr><td>w<td>");
        for (int k = 0; k < 12; k++)
            n += (size_t)sprintf(big + n, "</table>");
    }
    clock_t t = clock();
    lay(big, 700);
    double took = (double)(clock() - t) / CLOCKS_PER_SEC;
    CHECK(took < 5, "took %.1f s", took);
}

static void test_fuzz(void)
{
    static const char *const bits[] = {
        "<", ">", "</", "<p>", "</p>", "<a href=\"", "\">", "<li>", "</ul>", "<ul>", "<ol start=9>", "<pre>",
        "</pre>", "<h1>", "</h3>", "<script>", "</script>", "<!--", "-->", "&", "&#", "&#x", "&amp;", ";",
        "\xc3", "\xa9", "\xe2\x80", "\xf0\x9f\x98\x80", "<input name=q>", "<form>", "</form>", "<button>",
        "<table><tr><td>", "<br>", "<hr>", "<blockquote>", "</blockquote>", "word ", "   ", "\n", "\t",
        "<title>", "</title>", "<img alt='x'>", "'", "\"", "=", "<textarea>", "</textarea>", "<center>",
        "<td colspan=3>", "<td rowspan=0>", "<td rowspan=2 bgcolor=red>", "</td>", "</table>", "<th width=30%>", "<table border=1 width=90%>",
        "<div style='background:#123;color:#fff'>", "</div>", "<img src=known.png>", "<img src=q width=50% height=9>", "<font size=+2 color=lime>",
        "</font>", "<option value=x selected>o", "</select>", "<p align=right>", "<i hidden>", "<caption>", "<form>", "</form>", "<textarea>",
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
        doc.picture = picture;
        int width = 40 + (int)(seed % 900);
        bw_layout(&doc, in, n, round % 5 == 0 ? BW_LATIN1 : BW_UTF8, round % 7 == 0, width);
        bool ok = doc.pool_n <= doc.pool_cap && doc.nruns <= doc.runs_cap && doc.height >= 0;
        for (int i = 0; i < doc.nruns && ok; i++)
            ok = doc.runs[i].text + doc.runs[i].len < doc.pool_n && doc.runs[i].link < doc.nlinks && doc.runs[i].image < doc.nimages &&
                 doc.runs[i].input < doc.ninputs && doc.runs[i].h >= 0 && doc.runs[i].y >= 0 && doc.runs[i].y <= doc.height + 40;
        CHECK(ok, "round %d", round);
        static char copy[3000];
        struct bw_place a = { 0, 0 }, b = { doc.nruns, 0 };
        bw_find(&doc, "word w", a, &a, &b);
        bw_place_at(&doc, (int)(seed % 700), (int)(seed / 7 % 900), &a);
        bw_copy_text(&doc, a, b, copy, sizeof copy);
        struct bw_chunks c = { 0 };
        memcpy(copy, in, n < sizeof copy ? n : sizeof copy);
        bw_chunk_feed(&c, copy, n < sizeof copy ? n : sizeof copy);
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
    test_tables();
    test_looks();
    test_pictures();
    test_menus();
    test_text();
    test_pieces();
    test_speed();
    test_fuzz();
    printf("browser: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
