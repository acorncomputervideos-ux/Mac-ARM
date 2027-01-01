/*
 * Host test for Navigator's core (apps/browser/core.c): URLs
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
#include "../../apps/browser/cookies.c"
#define ksnprintf snprintf
#include "../../apps/browser/paint.h"
#include "../../apps/browser/inside.h"
#include "../../apps/browser/reader.h"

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
    CHECK(head >= 0 && BW_FAMILY(d->runs[head].style) == BW_HEAD && BW_SIZE_IX(d->runs[head].style) == SIZE_30 &&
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

static bool sheet(void *ctx, const char *href, const char **css, size_t *n)
{
    (void)ctx;
    if (strcmp(href, "a.css"))
        return false;
    *css = "p { color: #00f } .far { color: green }";
    *n = strlen(*css);
    return true;
}
static bool visited(void *ctx, const char *href) { (void)ctx; return !strcmp(href, "old"); }

#define RGB(css, html, want) do { lay("<style>" css "</style>" html, 600); CHECK(with("x") && with("x")->rgb == (want), "%s | %s: %06x", css, html, with("x") ? with("x")->rgb : 1); } while (0)
#define FACE(css, html, want) do { lay("<style>" css "</style>" html, 600); CHECK(with("x") && BW_FACE(with("x")->style) == (want), "%s | %s: %d", css, html, with("x") ? BW_FACE(with("x")->style) : -1); } while (0)

static void test_sheets(void)
{
    /* which rule wins */
    RGB("p{color:red}", "<p>x", 0xff0000);
    RGB("P { COLOR : Red }", "<p>x", 0xff0000);
    RGB("p{color:red}p{color:blue}", "<p>x", 0x0000ff);
    RGB(".a{color:red}p{color:blue}", "<p class='b a'>x", 0xff0000);
    RGB("#i{color:red}p.a.b{color:blue}", "<p class='b a' id=i>x", 0xff0000);
    RGB("p{color:red!important}#i{color:blue}", "<p id=i style='color:green'>x", 0xff0000);
    RGB("#i{color:blue}", "<p id=i style='color:green'>x", 0x008000);
    RGB("*{color:red}", "<p>x", 0xff0000);
    RGB("h1,p , h2{color:red}", "<p>x", 0xff0000);
    RGB("/* p{color:blue} */p{/*;*/color:red;}", "<p>x", 0xff0000);
    RGB("<!-- p{color:red} -->", "<p>x", 0xff0000);
    /* where it stands */
    RGB("div p{color:red}", "<div><span><p>x", 0xff0000);
    RGB("div p{color:red}", "<div></div><p>x", 0x000000);
    RGB("div>p{color:red}", "<div><p>x", 0xff0000);
    RGB("div > p{color:red}", "<div><section><p>x", 0x000000);
    RGB("body .a > .b i{color:red}", "<body><div class=a><div class=b><p><i>x", 0xff0000);
    RGB("table.t td{color:red}", "<table class=t><tr><td>x</table>", 0xff0000);
    RGB("tr.r > td.c{color:red}", "<table><tbody><tr class=r><td class=c>x</table>", 0xff0000);
    RGB("thead td{color:red}", "<table><thead><tr><td>x<tbody><tr><td>y</table>", 0xff0000);
    RGB("thead td{color:red}", "<table><thead><tr><td>y<tbody><tr><td>x</table>", 0x000000);
    RGB("a{color:red}", "<a href=q>x</a>", 0xff0000);
    RGB("a:link{color:red}a:hover{color:blue}", "<a href=q>x</a>", 0xff0000);
    /* what isn't understood is left out alone */
    RGB("p{color:red}p:not(:last-of-type){color:blue}p:hover{color:blue}p::before{color:blue}p+p{color:blue}p[a=b]{color:blue}", "<p>x", 0xff0000);
    RGB("p{color:red;color:wibble(3);frob:1;:;;}", "<p>x", 0xff0000);
    RGB("@import 'x.css';@charset \"u\";@font-face{color:blue}@keyframes k{from{color:blue}}p{color:red}", "<p>x", 0xff0000);
    RGB("p{color:red}}p{color:blue}", "<p>x", 0x0000ff);
    RGB("p{color:red;& a{color:blue}}", "<p>x", 0xff0000);
    RGB("p{content:\"}\";color:red}", "<p>x", 0xff0000);
    RGB(".md\\:a{color:red}", "<p class='md:a'>x", 0xff0000);
    /* windows and media */
    RGB("@media (max-width:700px){p{color:red}}", "<p>x", 0xff0000);
    RGB("@media screen and (min-width: 700px){p{color:red}}", "<p>x", 0x000000);
    RGB("@media print{p{color:red}}", "<p>x", 0x000000);
    RGB("@media print, screen{p{color:red}}", "<p>x", 0xff0000);
    RGB("@media (prefers-color-scheme:dark){p{color:red}}", "<p>x", 0x000000);
    RGB("@supports (display:grid){@layer a{p{color:red}}}", "<p>x", 0xff0000);
    /* variables */
    RGB(":root{--a:red}p{color:var(--a)}", "<p>x", 0xff0000);
    RGB("p{color:var(--none, red)}", "<p>x", 0xff0000);
    RGB(":root{--a:var(--b);--b:#f00}p{color:var( --a , blue)}", "<p>x", 0xff0000);
    RGB("p{color:red;color:var(--none)}", "<p>x", 0xff0000);
    RGB(":root{--a:var(--a)}p{color:red;color:var(--a)}", "<p>x", 0xff0000);
    RGB(":root,.light{--a:red}.dark{--a:blue}", "<p style='color:var(--a)'>x", 0xff0000);
    /* colours */
    uint32_t c = 0;
    CHECK(bw_colour("hsl(120, 100%, 25%)", &c) && c == 0x007f00, "hsl: %06x", c);
    CHECK(bw_colour("hsl(0 100% 50%)", &c) && c == 0xff0000, "hsl red: %06x", c);
    CHECK(bw_colour("rgba(255,0,0,.9)", &c) && c == 0xff0000, "rgba");
    CHECK(!bw_colour("rgba(0,0,0,.05)", &c) && !bw_colour("rgb(0 0 0 / 5%)", &c) && !bw_colour("#0001", &c) && !bw_colour("#00000010", &c), "hardly there");
    CHECK(bw_colour("#ff0000ff", &c) && c == 0xff0000 && bw_colour("#f00f", &c) && c == 0xff0000, "#rrggbbaa");
    /* faces and sizes */
    FACE("p{font-weight:bold}", "<p>x", BW_BOLD);
    FACE("p{font-weight:700;font-style:italic}", "<p>x", BW_BOLD | BW_ITALIC);
    FACE("h1{font-weight:400}", "<h1>x", 0);
    FACE("a{text-decoration:none}", "<a href=q>x</a>", 0);
    FACE("a{text-decoration:underline}", "<a href=q>x</a>", BW_ULINE);
    FACE("p{font:italic bold 12px/30px Georgia, serif}", "<p>x", BW_BOLD | BW_ITALIC);
    lay("<style>body{font-family:Arial,sans-serif}.big{font-size:2em}code{font-family:Menlo,monospace}</style><body><p>norm<p class=big>wide<p><code>tele", 600);
    CHECK(BW_FAMILY(with("norm")->style) == BW_SANS && BW_FAMILY(with("tele")->style) == BW_MONO, "families");
    CHECK(BW_SIZE_IX(with("norm")->style) == SIZE_14 && BW_SIZE_IX(with("wide")->style) == SIZE_30, "sizes");
    doc.zoom = 0;
    /* a look ends with its element (it used to go on) */
    FACE("", "<b style='color:red'>y</b> x", 0);
    FACE("b{color:red}small{color:blue}", "<b>y</b><small>z</small> x", 0);
    lay("<center style='color:red'>y</center><p>plain", 600);
    CHECK(with("plain")->x == 10, "centring ended: %d", with("plain")->x);
    RGB("", "<font color=red>y</font><p>x", 0x000000);
    RGB("", "<p><font color=red>y<p>x</font>", 0xff0000);
    RGB("", "<b><font color=red><div>y</font></div></b>x", 0x000000);
    FACE("", "<p><b>y<p>x", BW_BOLD);
    FACE("", "<b><div>y</b>x</div>", 0);
    lay("<dl><dt>a<dd>b<dt>c<dd>dee<dt>eff</dl><p>gee", 600);
    CHECK(with("dee")->x == 40 && with("eff")->x == 10 && with("gee")->x == 10, "dd without ends: %d %d %d", with("dee")->x, with("eff")->x, with("gee")->x);
    /* hidden */
    lay("<style>.h{display:none}.v{visibility:hidden}.o{position:absolute;left:-9999px}</style><p class=h>one</p><p class=v>two</p><a class=o href=q>three</a><p>four</p>", 600);
    CHECK(!strcmp(text_of(&doc), "four"), "%s", text_of(&doc));
    lay("<style>div{display:none}</style><form action=q><input type=checkbox name=a checked style='display:none'>x</form>", 600);
    CHECK(doc.ninputs == 1 && doc.inputs[0].checked, "a hidden field is still sent");
    /* boxes */
    lay("<style>.w{max-width:300px;margin:0 auto}</style><div class=w>mid</div>low", 620);
    CHECK(with("mid")->x == 160 && with("low")->x == 10, "centred column: %d, %d", with("mid")->x, with("low")->x);
    lay("<style>div{background:#ffeecc;padding:10px 20px;border-bottom:1px solid red}</style><div>mid</div>low", 620);
    CHECK(with("mid")->x == 30 && runs[0].kind == BW_FILL && runs[0].rgb == 0xffeecc && runs[0].x == 10 && runs[0].w == 600, "a box: %d, %d %d", with("mid")->x, runs[0].x, runs[0].w);
    CHECK(runs[0].y + runs[0].h <= with("low")->y - 12 && runs[2].kind == BW_FILL && runs[2].h == 1 && runs[2].rgb == 0xff0000, "its edges");
    lay("<style>p{margin:0}</style><p>one<p>two", 600);
    int near = with("two")->y - with("one")->y;
    lay("<p>one<p>two", 600);
    CHECK(near < with("two")->y - with("one")->y, "margin: 0");
    lay("<style>ul{list-style:none;padding:0}</style><ul><li>one<li>two</ul>", 600);
    CHECK(with("one")->x == 10 && doc.nruns == 2 && with("two")->y > with("one")->y, "a plain list");
    lay("<style>nav ul{display:flex}</style><nav><ul><li><a href=a>one</a><li><a href=b>two</a><li>three</ul></nav>under", 600);
    CHECK(with("one")->y == with("two")->y && with("two")->y == with("three")->y && with("two")->x > with("one")->x + with("one")->w && with("under")->y > with("one")->y, "a menu in a row");
    CHECK(count_kind(&doc, BW_BULLET) == 0, "without bullets");
    lay("<style>li a{display:block}</style><ul><li><a href=a>one</a><li><a href=b>two</a></ul>", 600);
    CHECK(runs[0].kind == BW_BULLET && runs[0].y == with("one")->y && with("two")->y > with("one")->y, "links that are blocks");
    lay("<ul><li><p>one</p><li><div>two</div></ul>", 600);
    CHECK(runs[0].kind == BW_BULLET && runs[0].y == with("one")->y, "a bullet beside its paragraph");
    lay("<style>span{text-transform:uppercase}i{text-transform:capitalize}</style><span>loud</span> <i>two words</i>", 600);
    CHECK(with("LOUD") && with("Two Words"), "%s", text_of(&doc));
    lay("<style>td{padding:12px;border:1px solid #0f0}</style><table><tr><td>one<td>two</table>", 600);
    CHECK(runs[0].kind == BW_FRAME && runs[0].rgb == 0x00ff00 && with("one")->x == runs[0].x + 12, "cells");
    lay("<style>body{background:#102030;color:#eee}</style><body>x", 600);
    CHECK(doc.bg == 0x102030 && with("x")->rgb == 0xeeeeee, "the page's colours");
    /* a comma stays with its word; long lines of text go on below, and nothing is lost */
    lay("aaaa bbbb <b>cccc dddd</b>, eeee", 160);
    CHECK(with("dddd")->y == with(",")->y && with(",")->y > with("cccc")->y && with("dddd")->x == 10, "the comma: %d %d %d", with("dddd")->y, with(",")->y, with("cccc")->y);
    lay("aaaa bbbb cccc <b>dddd</b>, eeee", 162);
    CHECK(with("dddd")->y == with(",")->y && with("dddd")->x == 10 && with("cccc")->y < with("dddd")->y, "a word of its own and its comma");
    {
        static char in[5000], got[9000];
        int n = 0;
        for (int i = 0; i < 700; i++)
            n += sprintf(in + n, i % 90 == 50 ? "%d\n" : i % 7 ? "%d" : "%d ", i);
        memset(&doc, 0, sizeof doc);
        doc.pool = pool, doc.pool_cap = sizeof pool, doc.runs = runs, doc.runs_cap = 20000;
        doc.measure = measure, doc.metrics = metrics;
        bw_layout(&doc, in, (size_t)n, BW_UTF8, true, 400);
        CHECK(doc.width <= 400, "text %d wide", doc.width);
        got[bw_copy_text(&doc, (struct bw_place){ 0, 0 }, (struct bw_place){ doc.nruns, 0 }, got, sizeof got - 1)] = 0;
        int a = 0, b = 0;
        for (;; a++, b++) {
            while (in[a] == '\n') a++;
            while (got[b] == '\n' || got[b] == '\r') b++;
            if (in[a] != got[b] || !in[a]) break;
        }
        CHECK(!in[a] && !got[b], "copied text differs at %d: %.20s | %.20s", a, in + a, got + b);
    }
    /* sheets of their own, links read before, larger text */
    for (int k = 0; k < 2; k++) {
        static const char h[] = "<link rel=stylesheet href=a.css><link rel='stylesheet' href=b.css><link rel=stylesheet media=print href=c.css>"
                                "<link rel=icon href=d><p>one <a href=old>two</a> <a href=new>three</a><p class=far>four";
        memset(&doc, 0, sizeof doc);
        doc.pool = pool, doc.pool_cap = sizeof pool, doc.runs = runs, doc.runs_cap = 20000;
        doc.measure = measure, doc.metrics = metrics, doc.sheet = sheet, doc.visited = visited;
        doc.zoom = k;
        doc.no_sheets = k;
        bw_layout(&doc, h, strlen(h), BW_UTF8, false, 600);
        CHECK(doc.nsheets == (k ? 0 : 2), "%d sheets", doc.nsheets);
        CHECK(with("one")->rgb == (k ? 0u : 0x0000ffu) && with("four")->rgb == (k ? 0u : 0x008000u), "from a file");
        CHECK(with("two")->rgb != with("three")->rgb, "a link read before");
        CHECK(BW_SIZE_IX(with("one")->style) == SIZE_14 + k, "larger");
    }
    /* sheets with everything in them that takes long */
    static char big[600000];
    int n = sprintf(big, "<style>:root{--a:var(--b)var(--b)var(--b)var(--b)var(--b)var(--b)var(--b)var(--b);--b:var(--c)var(--c)var(--c)var(--c)var(--c);--c:var(--a)}");
    while (n < 300000)
        n += sprintf(big + n, "div div div div div div p.q%d,div{color:var(--a);margin:%dpx}", n, n % 9);
    n += sprintf(big + n, "</style>");
    for (int i = 0; i < 150; i++)
        n += sprintf(big + n, "<div>");
    while (n < 500000)
        n += sprintf(big + n, "<p class=q%d>w", n);
    clock_t t0 = clock();
    lay(big, 600);
    CHECK((clock() - t0) / (double)CLOCKS_PER_SEC < 20, "a heavy sheet: %.1f s", (clock() - t0) / (double)CLOCKS_PER_SEC);
    printf("browser: a heavy sheet took %.2f s\n", (clock() - t0) / (double)CLOCKS_PER_SEC);
}

/* Cookies: what `from` leaves, and what `to` is sent then. */
static const char *jar(const char *from, const char *c1, const char *c2, const char *to, bool cross)
{
    static char out[6000];
    struct bw_url u;
    ncookies = 0;
    bw_url_parse(from, &u);
    cookie_set(&u, c1, (int)strlen(c1), 1000000);
    if (c2)
        cookie_set(&u, c2, (int)strlen(c2), 1000000);
    bw_url_parse(to, &u);
    CHECK(cookies_for(&u, cross, 1000010, out, sizeof out) == (int)strlen(out), "length");
    return out;
}
#define JAR(from, c1, c2, to, cross, want) do { const char *g = jar(from, c1, c2, to, cross); CHECK(!strcmp(g, want), "%s | %s -> %s: \"%s\"", from, c1, to, g); } while (0)

static void test_cookies(void)
{
    {   /* a private tab's cookies and the others don't meet */
        struct bw_url u;
        char out[200];
        bw_url_parse("http://private.example/", &u);
        ncookies = 0;
        cookie_set(&u, "who=known", 9, 5);
        for_secret = true;
        cookies_changed = false;
        CHECK(!cookies_for(&u, false, 5, out, sizeof out), "a private tab sends %s", out);
        cookie_set(&u, "who=nobody; max-age=900", 23, 5);
        CHECK(cookies_for(&u, false, 5, out, sizeof out) && strstr(out, "nobody") && !strstr(out, "known"), "a private tab sends %s", out);
        CHECK(!cookies_changed, "a private cookie is to be written down");
        for_secret = false;
        CHECK(cookies_for(&u, false, 5, out, sizeof out) && strstr(out, "known") && !strstr(out, "nobody"), "an open tab sends %s", out);
        ncookies = 0;
    }
    JAR("http://a.com/", "x=1", "y=2; Path=/", "http://a.com/z", false, "x=1; y=2");
    JAR("http://a.com/", "x=1", "x=2", "http://a.com/z", false, "x=2");
    JAR("http://a.com/", " x = a=b ; HttpOnly", NULL, "http://a.com/", false, "x=a=b");
    JAR("http://a.com/", "x=", NULL, "http://a.com/", false, "x=");
    JAR("http://a.com/", "nothing", "=1", "http://a.com/", false, "");
    JAR("http://a.com/", "x=1", "y=1\r\nHost: b", "http://a.com/", false, "x=1");
    /* hosts */
    JAR("http://a.com/", "x=1", NULL, "http://b.com/", false, "");
    JAR("http://a.com/", "x=1", NULL, "http://www.a.com/", false, "");
    JAR("http://www.a.com/", "x=1; Domain=a.com", NULL, "http://b.a.com/", false, "x=1");
    JAR("http://www.a.com/", "x=1; domain=.A.com", NULL, "http://a.com/", false, "x=1");
    JAR("http://www.a.com/", "x=1; Domain=a.com", NULL, "http://aa.com/", false, "");
    JAR("http://www.a.com/", "x=1; Domain=b.com", NULL, "http://b.com/", false, "");
    JAR("http://www.a.com/", "x=1; Domain=com", NULL, "http://b.com/", false, "");
    JAR("http://www.a.co.uk/", "x=1; Domain=co.uk", NULL, "http://b.co.uk/", false, "");
    JAR("http://www.a.co.uk/", "x=1; Domain=a.co.uk", NULL, "http://b.a.co.uk/", false, "x=1");
    JAR("http://a.github.io/", "x=1; Domain=github.io", NULL, "http://b.github.io/", false, "");
    JAR("http://a.com/", "x=1; Domain=www.a.com", NULL, "http://www.a.com/", false, "");
    JAR("http://10.0.0.1/", "x=1; Domain=0.0.1", NULL, "http://9.0.0.1/", false, "");
    JAR("http://localhost/", "x=1", NULL, "http://localhost/", false, "x=1");
    /* paths */
    JAR("http://a.com/b/c", "x=1", NULL, "http://a.com/b/", false, "x=1");
    JAR("http://a.com/b/c", "x=1", NULL, "http://a.com/", false, "");
    JAR("http://a.com/", "x=1; Path=/b", NULL, "http://a.com/bc", false, "");
    JAR("http://a.com/", "x=1; Path=/b", NULL, "http://a.com/b?q", false, "x=1");
    JAR("http://a.com/", "x=1; Path=/", "x=2; Path=/b", "http://a.com/b/c", false, "x=2; x=1");
    /* secure ones, and other sites */
    JAR("https://a.com/", "x=1; Secure", NULL, "http://a.com/", false, "");
    JAR("https://a.com/", "x=1; Secure", NULL, "https://a.com/", false, "x=1");
    JAR("http://a.com/", "x=1; Secure", NULL, "https://a.com/", false, "");
    JAR("https://a.com/", "__Host-x=1; Secure; Path=/; Domain=a.com", "__Secure-y=1", "https://a.com/", false, "");
    JAR("http://a.com/", "x=1; SameSite=Strict", "y=2; SameSite=Lax", "http://a.com/", true, "y=2");
    CHECK(same_site("www.a.com", "img.a.com") && !same_site("a.com", "b.com") && !same_site("a.co.uk", "b.co.uk") && same_site("x.a.co.uk", "a.co.uk"), "sites");
    /* how long */
    JAR("http://a.com/", "x=1; Max-Age=5", NULL, "http://a.com/", false, "");
    JAR("http://a.com/", "x=1; Max-Age=50; Expires=Thu, 01 Jan 1970 00:00:01 GMT", NULL, "http://a.com/", false, "x=1");
    JAR("http://a.com/", "x=1", "x=; Expires=Thu, 01-Jan-70 00:00:01 GMT", "http://a.com/", false, "");
    JAR("http://a.com/", "x=1", "x=; Max-Age=0", "http://a.com/", false, "");
    JAR("http://a.com/", "x=1; Expires=soon", NULL, "http://a.com/", false, "x=1");
    CHECK(cookie_date("Wed, 21 Oct 2026 07:28:00 GMT", 29) == 1792567680, "a date: %lld", (long long)cookie_date("Wed, 21 Oct 2026 07:28:00 GMT", 29));
    CHECK(cookie_date("Sunday, 29-Feb-04 00:00:00 GMT", 30) == 1078012800, "a leap day");
    /* no more than there is room for */
    static char s[300];
    struct bw_url u;
    ncookies = 0;
    for (int i = 0; i < 1000; i++) {
        snprintf(s, sizeof s, "http://h%d.com/", i / 60);
        bw_url_parse(s, &u);
        snprintf(s, sizeof s, "n%d=%d", i, i);
        cookie_set(&u, s, (int)strlen(s), 5);
    }
    CHECK(ncookies <= MAX_COOKIES, "%d cookies", ncookies);
    static const char *const bits[] = { "=", ";", " ", "x", "Domain", "Path", "/", ".", "a.com", "Expires", "Max-Age", "99999999999999", "-", "Jan", ":", "1", "Secure", "\x80", "2026" };
    unsigned seed = 5;
    for (int i = 0; i < 20000; i++) {
        int n = 0;
        for (int k = 0; k < 14; k++) {
            seed = seed * 1103515245u + 12345u;
            n += sprintf(s + n, "%s", bits[(seed >> 16) % (sizeof bits / sizeof bits[0])]);
        }
        bw_url_parse(i & 1 ? "https://www.a.com/x/y" : "http://1.2.3.4/", &u);
        cookie_set(&u, s, n, 5);
        cookie_date(s, n);
        char out[300];
        if (i % 10 == 0)
            CHECK(cookies_for(&u, false, 6, out, sizeof out) < 300 && !strchr(out, '\n'), "cookie bits");
    }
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
    CHECK(!strcmp(doc.inputs[1].value, "some\nwords") && doc.inputs[1].area, "textarea: %s", doc.inputs[1].value);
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

#define AT_X(word) (with(word) ? with(word)->x : -1)
#define AT_Y(word) (with(word) ? with(word)->y : -1)
#define END_X(word) (with(word) ? with(word)->x + with(word)->w : -1)

static void test_columns(void)
{
    /* flex rows */
    lay("<style>.r{display:flex}.g{flex:1}</style><div class=r><div class=g>one</div><div class=g>two</div></div>under", 620);
    CHECK(AT_X("one") == 10 && AT_X("two") == 310 && AT_Y("one") == AT_Y("two") && AT_Y("under") > AT_Y("one"), "equal halves: %d %d", AT_X("one"), AT_X("two"));
    lay("<style>.r{display:flex}.a{width:200px}.b{flex:1}</style><div class=r><div class=a>one</div><div class=b>two two two two two two two two two two two two two two two two two two two two two two two two</div></div>", 620);
    CHECK(AT_X("two") == 210 && AT_Y("two") == AT_Y("one") && doc.width == 620, "a column of 200: %d", AT_X("two"));
    lay("<style>.r{display:flex;justify-content:space-between}</style><div class=r><p>one</p><p>two</p><p>three</p></div>", 620);
    CHECK(AT_X("one") == 10 && END_X("three") >= 608 && AT_X("two") > 250 && AT_X("two") < 350, "apart: %d %d %d", AT_X("one"), AT_X("two"), END_X("three"));
    lay("<style>.r{display:flex;justify-content:center;gap:20px}</style><div class=r><p>one</p>two</div>", 620);
    CHECK(AT_X("two") - END_X("one") == 20 && AT_X("one") - 10 == 610 - END_X("two"), "in the middle: %d %d", AT_X("one"), END_X("two"));
    lay("<style>.r{display:flex}.e{margin-left:auto}</style><div class=r><p>one</p><p class=e>two</p></div>", 620);
    CHECK(END_X("two") == 610, "pushed to the end: %d", END_X("two"));
    lay("<style>.r{display:flex;flex-wrap:wrap}.r div{width:50%}</style><div class=r><div>one</div><div>two</div><div>three</div></div>", 620);
    CHECK(AT_X("one") == AT_X("three") && AT_X("two") == 310 && AT_Y("three") > AT_Y("one") && AT_Y("two") == AT_Y("one"), "wrapped: %d %d", AT_X("two"), AT_X("three"));
    lay("<style>.r{display:flex;flex-direction:column;align-items:center}</style><div class=r><div>one</div><div>two</div></div>", 620);
    CHECK(AT_Y("two") > AT_Y("one") && AT_X("one") > 250, "down: %d", AT_X("one"));
    lay("<style>.r{display:flex}.r div{flex:1;background:#ff0000}</style><div class=r><div>one</div><div>two<br>two<br>three</div></div>", 620);
    int32_t tall[2], k = 0;
    for (int i = 0; i < doc.nruns; i++)
        if (doc.runs[i].kind == BW_FILL && k < 2)
            tall[k++] = doc.runs[i].h;
    CHECK(k == 2 && tall[0] == tall[1] && tall[0] > 40, "as tall as each other");
    lay("<style>.r{display:flex;align-items:center}</style><div class=r><div>one</div><div>two<br>mid<br>three</div></div>", 620);
    CHECK(AT_Y("one") == AT_Y("mid"), "centred: %d %d", AT_Y("one"), AT_Y("mid"));
    /* grids */
    lay("<style>.g{display:grid;grid-template-columns:repeat(3,1fr);gap:10px}</style><div class=g><p>one<p>two</p><p>three</p><p>four</p></div>", 620);
    lay("<style>.g{display:grid;grid-template-columns:repeat(3,1fr);gap:10px}</style><div class=g><div>one</div><div>two</div><div>three</div><div>four</div></div>", 620);
    CHECK(AT_X("one") == 10 && AT_X("two") > 208 && AT_X("two") < 215 && AT_X("three") > 410 && AT_Y("four") > AT_Y("one") && AT_X("four") == 10, "three to a row: %d %d", AT_X("two"), AT_X("three"));
    lay("<style>.g{display:grid;grid-template-columns:repeat(auto-fill,minmax(190px,1fr))}</style><div class=g><div>one</div><div>two</div><div>three</div><div>four</div></div>", 620);
    CHECK(AT_X("two") == 210 && AT_X("three") == 410 && AT_X("four") == 10, "as many as fit: %d %d", AT_X("two"), AT_X("three"));
    lay("<style>.g{display:grid;grid-template-columns:100px 1fr;grid-template-areas:'h h' 's m'}.h{grid-area:h}.s{grid-area:s}.m{grid-area:m}</style>"
        "<div class=g><div class=m>main</div><div class=s>side</div><div class=h>head</div></div>", 620);
    CHECK(AT_X("head") == 10 && AT_X("side") == 10 && AT_X("main") == 110 && AT_Y("main") == AT_Y("side") && AT_Y("head") < AT_Y("side"), "areas: %d %d", AT_X("main"), AT_Y("head"));
    lay("<style>.g{display:grid;grid-template-columns:1fr 1fr}.w{grid-column:1/-1}</style><div class=g><div class=w>wide</div><div>one</div><div>two</div></div>", 620);
    CHECK(AT_Y("one") > AT_Y("wide") && AT_Y("two") == AT_Y("one") && AT_X("two") == 310, "over all of them");
    /* floats */
    lay("<style>.f{float:right;width:200px}</style><div class=f>side</div><div>word word word word word word word word word word word word word word word word word word word word word</div>", 620);
    CHECK(AT_X("side") == 410 && AT_Y("side") == AT_Y("word"), "at the right: %d, %d %d", AT_X("side"), AT_Y("side"), AT_Y("word"));
    for (int i = 0; i < doc.nruns; i++)
        CHECK(i == 0 || doc.runs[i].y > AT_Y("side") + 4 || doc.runs[i].x + doc.runs[i].w <= 410, "beside it");
    lay("<img src=q width=100 height=50 align=left>one<br>two<br clear=all>three", 620);
    CHECK(AT_X("one") > 10 && AT_X("three") == 10 && AT_Y("three") > AT_Y("two"), "round a picture: %d %d", AT_X("one"), AT_X("three"));
    lay("<style>li{float:left;width:33%}</style><ul style='list-style:none;padding:0'><li>one<li>two<li>three<li>four</ul><p style=clear:both>under", 620);
    CHECK(AT_Y("one") == AT_Y("two") && AT_Y("four") > AT_Y("one") && AT_X("four") == AT_X("one") && AT_Y("under") > AT_Y("four"), "a grid of floats");
    lay("<style>.a{float:left;width:150px}.b{margin-left:170px}</style><div class=a>menu</div><div class=b>text</div>", 620);
    CHECK(AT_Y("menu") == AT_Y("text") && AT_X("text") == 180, "an old-fashioned column: %d", AT_X("text"));
    lay("some <span style='float:right'>side</span> words", 620);
    CHECK(AT_Y("side") == AT_Y("some") && END_X("side") == 610, "in the middle of a line: %d", END_X("side"));
    /* selectors and sums */
    RGB("p + p{color:red}", "<p>y<p>x", 0xff0000);
    RGB("p + p{color:red}", "<p>x<p>y", 0x000000);
    RGB("li:nth-child(2n+1){color:red}", "<ul><li>a<li>b<li>x</ul>", 0xff0000);
    RGB("li:nth-child(odd){color:red}", "<ul><li>a<li>x<li>c</ul>", 0x000000);
    RGB("li:first-child{color:red}", "<ul><li>x<li>b</ul>", 0xff0000);
    RGB("p:not(.a):not(#b){color:red}", "<p>x", 0xff0000);
    RGB("p:not(.a){color:red}", "<p class=a>x", 0x000000);
    RGB("p:not(:hover){color:red}", "<p>x", 0xff0000);
    RGB(":is(h1,p.a) b{color:red}", "<p class=a><b>x", 0xff0000);
    RGB("[data-k=v]{color:red}", "<p data-k=v>x", 0xff0000);
    RGB("[class^='col-']{color:red}", "<p class='col-3 q'>x", 0xff0000);
    RGB("a[href$=\".pdf\"]{color:red}", "<a href=a.pdf>x</a>", 0xff0000);
    RGB("p[hidden]{color:red}", "<p>x", 0x000000);
    RGB("@media (width >= 300px){p{color:red}}", "<p>x", 0xff0000);
    RGB("@media (width < 300px){p{color:red}}", "<p>x", 0x000000);
    lay("<div style='width:calc(100% - 200px);background:#ff0000'>one</div>", 620);
    CHECK(runs[0].kind == BW_FILL && runs[0].w >= 400 && runs[0].w <= 410, "100%% - 200px: %d", runs[0].w);
    lay("<div style='width:min(100%, 20em + 30px*2);background:#ff0000'>one</div>", 620);
    CHECK(runs[0].kind == BW_FILL && runs[0].w >= 380 && runs[0].w <= 390, "min(): %d", runs[0].w);
    /* a page that sends its reader on */
    lay("<meta http-equiv=refresh content='0; url=/there?a=1&amp;b=2'>x", 620);
    CHECK(!strcmp(doc.next, "/there?a=1&b=2") && doc.next_wait == 0, "refresh: %s", doc.next);
    lay("<meta http-equiv='Refresh' content=\"12;URL='next.html'\">x", 620);
    CHECK(!strcmp(doc.next, "next.html") && doc.next_wait == 12, "refresh: %s", doc.next);
    lay("<meta http-equiv=refresh content=300>x", 620);
    CHECK(!doc.next[0], "only again: %s", doc.next);
    /* menus not opened; words with a background; icons without words */
    lay("<style>.m{position:absolute;opacity:0;height:0;visibility:hidden;left:-1px}.k{left:auto}</style>one<div class='m k'>no</div> two<button><svg></svg></button>", 620);
    CHECK(!with("no")->w && with("two")->w && count_kind(&doc, BW_BUTTON) == 1, "a menu that is shut");
    lay("<style>i{background:#ff0000;padding:2px 8px}</style>one <i>two</i> three", 620);
    CHECK(count_kind(&doc, BW_FILL) == 1 && AT_Y("one") == AT_Y("three"), "a label");
    /* deep and many */
    static char deep[60000];
    strcpy(deep, "<style>div{display:flex}</style>");
    for (int i = 0; i < 400; i++)
        strcat(deep, "<div><span>a</span>");
    clock_t t0 = clock();
    lay(deep, 620);
    CHECK((clock() - t0) / (double)CLOCKS_PER_SEC < 2, "deep columns take too long");
}

/* Everything of a page that isn't text, into pixels: for the checks AddressSanitizer makes. */
#define PW 500
#define PH 400
static uint32_t screen[PW * PH];
static void paint_all(const char *html, size_t n)
{
    struct paint p = { screen, PW, PH };
    static char file[300000];
    laid_html = html, laid_n = n;
    for (int i = 0; i < doc.nruns; i++) {
        const struct bw_run *r = &doc.runs[i];
        const struct bw_box *b = r->box >= 0 ? &doc.boxes[r->box] : NULL;
        if (b && (r->y < 3000)) {
            CHECK(r->box < doc.nboxes, "box %d of %d", r->box, doc.nboxes);
            int x = r->x - 20, y = r->y - 10, px, py, tw, th;
            paint_shadow(&p, x, y, r->w, r->h, b);
            paint_fill(&p, x, y, r->w, r->h, b->round, r->rgb, b->solid, NULL);
            if (b->nstops)
                paint_fill(&p, x, y, r->w, r->h, b->round, 0, 0, b);
            paint_corners(&p, x, y, r->w, r->h, b->round, false);
            paint_corners(&p, x, y, r->w, r->h, b->round, true);
            paint_frame(&p, x, y, r->w, r->h, b->round, b->thick, b->edge);
            paint_place(b, r->w, r->h, 37, 20, &px, &py, &tw, &th);
            CHECK(tw > 0 && th > 0, "a place %d x %d", tw, th);
        }
    }
    for (int i = 0; i < doc.nimages; i++) {
        const char *src = doc.pool + doc.images[i].src;
        if (src[0] == 1) {
            uint32_t from = hex8(src + 10), to = hex8(src + 18);
            CHECK(from <= to && to <= n, "a picture in the page: %u to %u of %zu", from, to, n);
            int k = src[1] == 's' ? drawing_bytes(html + from, (int)(to - from), hex8(src + 26), (int32_t)hex8(src + 34), src + 42, file, (int)sizeof file)
                                  : data_bytes(html + from, (int)(to - from), file);
            CHECK(k >= 0 && k <= (int)sizeof file, "%d bytes", k);
        } else if (!strncmp(src, "data:", 5)) {
            data_bytes(src, (int)strlen(src), file);
        }
    }
}

static const struct bw_run *kind_of(int kind, int which)
{
    for (int i = 0; i < doc.nruns; i++)
        if (doc.runs[i].kind == kind && !which--)
            return &doc.runs[i];
    static const struct bw_run none = { .box = -1, .image = -1 };
    return &none;
}

/* A page laid out with everything: its first box's run. */
static void lay_all(const char *h)
{
    memset(&doc, 0, sizeof doc);
    doc.pool = pool, doc.pool_cap = sizeof pool, doc.runs = runs, doc.runs_cap = 20000;
    doc.measure = measure, doc.metrics = metrics, doc.picture = picture;
    doc.inside = true, doc.tall = 400;
    bw_layout(&doc, h, strlen(h), BW_UTF8, false, 600);
    paint_all(h, strlen(h));
}

static void test_boxes(void)
{
    const struct bw_run *r;
    const struct bw_box *b;
    lay_all("<style>div{background:#123456;border-radius:10px 20px;box-shadow:0 4px 8px 1px rgba(0,0,0,.5);border:3px solid red}</style><div>in</div>");
    r = kind_of(BW_FILL, 0), b = &doc.boxes[MAX(r->box, 0)];
    CHECK(r->box >= 0 && r->rgb == 0x123456 && b->solid == 255 && b->round[0] == 10 && b->round[1] == 20 && b->round[2] == 10 && b->round[3] == 20, "corners");
    CHECK(b->sy == 4 && b->blur == 8 && b->spread == 1 && b->shade_solid > 120 && b->shade_solid < 135, "shadow");
    r = kind_of(BW_FRAME, 0);
    CHECK(r->box >= 0 && doc.boxes[r->box].thick == 3 && r->rgb == 0xff0000, "edge");
    lay_all("<div style='background:linear-gradient(to right,red,#00f 75%)'>in</div>");
    r = kind_of(BW_FILL, 0), b = &doc.boxes[MAX(r->box, 0)];
    CHECK(r->box >= 0 && b->nstops == 2 && b->angle == 90 && b->stop[0].rgb == 0xff0000 && b->stop[1].rgb == 0xff && b->stop[1].at == 75 && !b->solid, "gradient");
    lay_all("<div style='background:url(known.png) center/cover no-repeat'>in</div>");
    r = kind_of(BW_FILL, 0), b = &doc.boxes[MAX(r->box, 0)];
    CHECK(r->image >= 0 && b->fit == BW_FIT_COVER && b->repeat == 0 && b->px_pct && b->px == 5000, "a picture behind");
    lay_all("<div style='position:relative;height:200px'>a<p style='position:absolute;right:10px;bottom:0;width:100px;height:40px;margin:0;background:red'>corner</p></div>");
    r = kind_of(BW_FILL, 0);
    CHECK(r->x + r->w == 590 - 10 && r->w == 100 && r->layer >= with("a")->layer && r->y >= 150, "in its corner: %d, %d, %d wide", r->x, r->y, r->w);
    CHECK(bw_hit(&doc, r->x + 50, r->y + 5) != 0, "in front");
    lay_all("<input placeholder='Look &amp; see' value=''>");
    CHECK(doc.inputs[0].noptions == 1 && !strcmp(doc.pool + doc.inputs[0].options, "Look & see"), "a field's hint");
    lay_all("<div style='min-height:300px;background:red'>a</div>b");
    CHECK(kind_of(BW_FILL, 0)->h == 300 && with("b")->y > 300, "as tall as it is to be");
    lay_all("<style>.a{color:red}.a b{color:inherit}a{color:green}.a a{color:inherit}</style><p class=a><b>bold</b> <a href=x>link</a>");
    CHECK(with("bold")->rgb == 0xff0000 && with("link")->rgb == 0xff0000, "inherit");
    lay_all("<div style='display:table;width:100%'><div style='display:table-cell'>left</div><div style='display:table-cell;width:20%'>right</div></div>");
    CHECK(with("left")->y == with("right")->y && with("right")->x > 400, "cells: %d", with("right")->x);
    lay_all("<div style='padding:0 40px'><div style='margin:0 -30px;background:red'>out</div></div>");
    CHECK(kind_of(BW_FILL, 0)->x < with("out")->x && with("out")->x < 30, "out over its edges: %d", with("out")->x);
    static const char svg[] = "<style>.k{fill:#00ff00}</style><svg width=20 height=20 viewBox='0 0 9 9' style='color:#102030'><path class=k d='M0 0h9v9z'/><use href='#far'/></svg><svg width=0><symbol id='far'><path/></symbol></svg>";
    lay_all(svg);
    r = kind_of(BW_IMAGE, 0);
    char out[2000];
    const char *src = r->image >= 0 ? doc.pool + doc.images[r->image].src : "";
    int n = src[0] != 1 ? 0 : drawing_bytes(svg + hex8(src + 10), (int)(hex8(src + 18) - hex8(src + 10)), hex8(src + 26), (int32_t)hex8(src + 34), src + 42, out, sizeof out - 1);
    out[n] = 0;
    CHECK(r->w == 20 && r->h == 20 && strstr(out, "color=\"#102030\"") && strstr(out, "<path style=\"fill:#00ff00;\" class=k") && strstr(out, "<defs><symbol id='far'>"), "a drawing: %s", out);
    CHECK(data_bytes("data:;base64,SGVsbG8=", 21, out) == 5 && !memcmp(out, "Hello", 5) && data_bytes("data:,a%20b", 11, out) == 3 && !memcmp(out, "a b", 3), "data:");
    /* the painter */
    struct paint p = { screen, PW, PH };
    int16_t round[4] = { 20, 20, 20, 20 }, none[4] = { 0 };
    paint_fill(&p, 0, 0, PW, PH, none, 0xffffff, 255, NULL);
    paint_fill(&p, 100, 100, 100, 80, round, 0xff0000, 255, NULL);
#define AT(x, y) (screen[(y) * PW + (x)] >> 8)          /* 0xBBGGRR */
    CHECK(AT(150, 140) == 0xff && AT(100, 100) == 0xffffff && AT(199, 179) == 0xffffff && AT(120, 100) == 0xff && AT(99, 140) == 0xffffff && AT(200, 140) == 0xffffff, "a round box");
    CHECK(AT(105, 106) != 0xff && AT(106, 105) == AT(105, 106) && AT(105, 106) == AT(194, 106) && AT(105, 173) == AT(194, 173), "the same at each corner");
    paint_fill(&p, 0, 0, 100, 1, none, 0x000000, 128, NULL);
    CHECK((AT(50, 0) & 255) > 120 && (AT(50, 0) & 255) < 135, "half of it");
    struct bw_box g = { .nstops = 2, .angle = 90, .stop = { { 0, 255, 0 }, { 0xffffff, 255, 100 } } };
    paint_fill(&p, 0, 10, 200, 4, none, 0, 0, &g);
    CHECK((AT(0, 11) & 255) < 4 && (AT(199, 11) & 255) > 250 && (AT(100, 11) & 255) > 120 && (AT(100, 11) & 255) < 136, "run together: %x %x %x", AT(0, 11), AT(100, 11), AT(199, 11));
    g.angle = 180;
    paint_fill(&p, 0, 200, 4, 100, none, 0, 0, &g);
    CHECK((AT(1, 200) & 255) < 5 && (AT(1, 299) & 255) > 250, "downwards");
    struct bw_box sh = { .shade_solid = 255, .blur = 10 };
    paint_fill(&p, 0, 0, PW, PH, none, 0xffffff, 255, NULL);
    paint_shadow(&p, 100, 100, 100, 100, &sh);
    CHECK(AT(150, 150) == 0xffffff && (AT(150, 201) & 255) < (AT(150, 206) & 255) && AT(150, 215) == 0xffffff && AT(150, 99) == AT(150, 200) && AT(99, 150) == AT(200, 150), "a soft shadow");
}

/* The Reader: the article and nothing else, and none where there is none. */
static char *reader_room, reader_out[200000];
static size_t reader(const char *h, size_t n)
{
    if (!reader_room)
        reader_room = malloc(RD_ROOM);
    bool is = rd_article(h, n, "http://x.org/a/b", RD_PAPER, reader_room, NULL, 0);
    size_t k = rd_article(h, n, "http://x.org/a/b", RD_PAPER, reader_room, reader_out, sizeof reader_out - 1);
    CHECK(!is == !k && k < sizeof reader_out, "the Reader says %d, then %zu", is, k);
    reader_out[k < sizeof reader_out ? k : 0] = 0;
    return k;
}

static void test_reader(void)
{
    static char h[60000];
    size_t n = 0;
#define ADD(...) (n += (size_t)snprintf(h + n, sizeof h - n, __VA_ARGS__))
    ADD("<title>A lamp</title><body><nav><ul>");
    for (int i = 0; i < 12; i++)
        ADD("<li><a href=/n%d>Menu entry %d</a>", i, i);
    ADD("</ul></nav><div class=main><h1>A lamp on the headland</h1>");
    for (int i = 0; i < 6; i++)
        ADD("<p>Paragraph %d says, at some length, that the lamp is lit every evening, that somebody walks out to it along the rocks, and that it has been so for many years. <a href=\"more%d\">More</a>.", i, i);
    ADD("<div><script>var text = 'a great many words of script that are not read';</script>Advert</div><script>alert('boo')</script>");
    ADD("</div><div class=sidebar><h3>Most read</h3><ul>");
    for (int i = 0; i < 12; i++)
        ADD("<li><a href=/s%d>Sidebar story number %d that you must read</a>", i, i);
    ADD("</ul></div><footer>All rights reserved</footer>");
    CHECK(reader(h, n) > 500, "the article was not found");
    CHECK(strstr(reader_out, "A lamp on the headland") && strstr(reader_out, "Paragraph 0") && strstr(reader_out, "Paragraph 5"), "parts of the article are missing: %s", reader_out);
    CHECK(!strstr(reader_out, "Menu entry") && !strstr(reader_out, "Sidebar story") && !strstr(reader_out, "boo") && !strstr(reader_out, "rights reserved"), "more than the article is there");
    CHECK(!strstr(reader_out, "Advert"), "the advert's label is there");
    CHECK(strstr(reader_out, "http://x.org/a/more3") || strstr(reader_out, "\"more3\""), "the links are gone");
    n = 0;
    ADD("<body><h1>News</h1>");
    for (int i = 0; i < 60; i++)
        ADD("<div><h3><a href=/s%d>Headline number %d of today</a></h3><p>A short line.</div>", i, i);
    CHECK(!reader(h, n), "a front page is not an article");
#undef ADD

    static const struct { const char *in; int at; } gap[] = {
        { "<title>x</title><style>p{}</style><h1>y", 34 }, { "<html><head><link rel=a></head>\n words", 33 }, { "<h1>no sheets", -1 },
        { "<style>a{}</style><body><p>x", -1 }, { "<style><body></style>x", 21 }, { "", -1 }, { "<p>a<style>b{}</style>", 0 },
    };
    for (size_t i = 0; i < sizeof gap / sizeof gap[0]; i++) {
        size_t len = strlen(gap[i].in), at = bw_body_gap(gap[i].in, len);
        CHECK(at == (gap[i].at < 0 ? len : (size_t)gap[i].at), "%s: <body> belongs at %zu", gap[i].in, at);
    }
}

static void test_fuzz(void)
{
    static const char *const bits[] = {
        "<style>.r{border-radius:12px 40%;box-shadow:0 4px 9px 2px #0008;background:linear-gradient(33deg,red,#0f08 30%,blue)}.a{position:absolute;right:-5px;bottom:10%;height:50%}</style>",
        "<style>.t{display:table;width:100%}.c{display:table-cell;vertical-align:middle}.p{position:relative;min-height:90px;margin:-20px -30px;overflow:hidden}svg .s{fill:red;stroke:currentColor}</style>",
        "<div class=r>", "<div class='p r'>", "<p class=a>", "<div class=t>", "<div class=c>", "<div style='background:url(a.png) 10% 5px/cover no-repeat,radial-gradient(#fff,#000);padding:9px'>",
        "<svg viewBox='0 0 9 9' class=r><g class=s><path class=s d='M0 0h9v9z'/></g><use href='#k'/></svg>", "<svg id=k width=20 height=20>", "<button class=r><svg viewBox='0 0 9 9'><path/></svg></button>",
        "<img src='data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mNk+M9QDwADhgGAWjR9awAAAABJRU5ErkJggg=='>", "<span style='color:inherit;border:1px solid;border-radius:9px;background:#00f4'>",
        "<style>", "</style>", "p{", "}", "color:red;", ".a>", ".a ", "#b", "*", ",", "{", ":root{--x:", "var(--x)", "var(", ")", "@media (min-width:1px){",
        "margin:", "padding:9em 2px;", "border:1px solid red;", "display:flex;", "display:grid;grid-template-columns:repeat(3,1fr);gap:4px;", "grid-template-columns:repeat(auto-fit,minmax(90px,1fr)) [x] 20%", "grid-area:2/3/span 2;", "grid-template-areas:'a b' 'c a';", "grid-column:1/-1;",
        "float:left;", "float:right;width:40%;", "clear:both;", "flex:1 1 0;", "flex-wrap:wrap;", "flex-direction:column;", "align-items:center;", "width:calc(100% - 3em);", "min(", "clamp(1px,", "calc(", "line-height:2;",
        ":not(", ":is(.a,#b)", ":nth-child(2n+1)", "[href]", "[class*=a]", "+", "position:absolute;opacity:0;",
        "<style>div{display:flex;flex-wrap:wrap}li{float:left;width:30%}b{float:right}</style>", "<style>*{display:grid}</style>", "<style>*{display:flex;gap:9px;background:#eee}</style>",
        "<style>div{display:grid;grid-template-columns:1fr 2fr}p{float:left}i{display:flex;background:red}</style>", "<div>", "<div>", "<div class=a>", "</div>", "<style>a,i,b{background:#fc0;padding:3px 9px;border:1px solid}</style>",
        "<img src=known.png align=left>", "<img src=known.png style=float:right>", "<br clear=all>", "display:inline;", "display:block;", "background:linear-gradient(", "font:bold 9px/2 x;",
        "<div class=a id=b>", "<li class=a>", "<style>*{display:block;border:1px solid;width:300px;margin:auto;padding:3px}</style>", "/*", "*/", "\"", "!important",
        "<style>li,p,b{display:inline}td{float:left;padding:90px}</style>", "</div>", "</b>", "<b>", "<dd>", "<dt>", "<dl>", "</dl>", "<body style='max-width:300px;margin:0 auto'>",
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
        doc.inside = round & 2;
        doc.tall = 400;
        int width = 40 + (int)(seed % 900);
        bw_layout(&doc, in, n, round % 5 == 0 ? BW_LATIN1 : BW_UTF8, round % 7 == 0, width);
        bool ok = doc.pool_n <= doc.pool_cap && doc.nruns <= doc.runs_cap && doc.height >= 0;
        for (int i = 0; i < doc.nruns && ok; i++)
            ok = doc.runs[i].text + doc.runs[i].len < doc.pool_n && doc.runs[i].link < doc.nlinks && doc.runs[i].image < doc.nimages &&
                 doc.runs[i].input < doc.ninputs && doc.runs[i].h >= 0 && doc.runs[i].y > -100000 && doc.runs[i].y <= doc.height + (doc.layers & ~2 ? 9000 : 40);        /* (what is placed freely may be past the end, and cut off) */
        CHECK(ok, "round %d: %d runs, %d high, width %d", round, doc.nruns, doc.height, width);
        for (int i = 0; i < doc.nruns && !ok; i++)
            if (doc.runs[i].h < 0 || doc.runs[i].y <= -100000 || doc.runs[i].y > doc.height + 40)
                printf("  kind %d y %d h %d w %d\n", doc.runs[i].kind, doc.runs[i].y, doc.runs[i].h, doc.runs[i].w);
        paint_all(in, n);
        reader(in, n);
        bw_body_gap(in, n);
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
    test_sheets();
    test_cookies();
    test_pictures();
    test_menus();
    test_columns();
    test_text();
    test_pieces();
    test_boxes();
    test_speed();
    test_reader();
    test_fuzz();
    printf("browser: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
