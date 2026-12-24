/* apps/paperround/feed.h: feeds good, odd and damaged, dates, lists of papers.
 *   test_feed            the checks
 *   test_feed fuzz SEED  rubbish made of them
 *   test_feed read FILE  what is in a feed, for a look by hand */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#define ksnprintf snprintf
#include "apps/browser/core.c"
#include "apps/common/letters.h"
#include "apps/paperround/feed.h"

static int checks, fails;
#define CHECK(c) (checks++, (c) ? 0 : (fails++, printf("FAIL %d: %s\n", __LINE__, #c)))
#define SAME(a, b) (checks++, !strcmp(a, b) ? 0 : (fails++, printf("FAIL %d: \"%s\" is not \"%s\"\n", __LINE__, a, b)))

static struct pr_about ab;
static struct got { struct pr_item it; char body[2000]; } got[40];
static int ngot;
static void take(void *ctx, struct pr_item *it)
{
    (void)ctx;
    if ((int)strlen(it->body) != it->body_n)
        abort();
    if (ngot < 40) {
        got[ngot].it = *it;
        snprintf(got[ngot].body, sizeof got[0].body, "%s", it->body);
    }
    ngot++;
}
static char utf[1 << 20];
static bool readn(const char *s, int n, const char *cs, const char *url)
{
    ngot = 0;
    memset(got, 0, sizeof got);
    int k = pr_to_utf8(s, n, cs, utf, sizeof utf);
    return pr_read(utf, k, url, &ab, take, NULL);
}
static bool rd(const char *s) { return readn(s, (int)strlen(s), "", "https://paper.example/news/feed.xml"); }

static const char rss2[] =
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<!-- a <rss> in a comment -->\n<rss version=\"2.0\" xmlns:content=\"c\" xmlns:dc=\"d\" xmlns:media=\"m\" xmlns:atom=\"a\"><channel>"
    "<title>The Daily &amp;amp; Weekly</title><atom:link href=\"https://paper.example/self.xml\" rel=\"self\"/><link>https://paper.example/</link><description>All of it</description>"
    "<image><title>LOGO</title><url>x.png</url><link>https://no.example/</link></image>"
    "<item><title>Cats &amp; dogs: \xe2\x80\x9cpeace\xe2\x80\x9d at last</title><link> /a?x=1&amp;y=2 </link><guid isPermaLink=\"false\">one</guid><pubDate>Thu, 24 Dec 2026 10:00:00 GMT</pubDate>"
    "<description>Short &lt;b&gt;words&lt;/b&gt;</description><content:encoded><![CDATA[<p>The <b>whole</b> thing &amp; more</p>]]></content:encoded><dc:creator><![CDATA[A. Writer]]></dc:creator>"
    "<comments>https://paper.example/a#talk</comments><media:thumbnail url=\"https://paper.example/a.jpg\"/><media:title>NOT THIS</media:title></item>"
    "<item><title><![CDATA[Second <i>one</i>]]></title><link>https://paper.example/b</link><pubDate>Thu, 24 Dec 26 11:30 +0100</pubDate><description><p>Bare <b>markup</b></p></description>"
    "<enclosure url=\"https://paper.example/b.mp3\" length=\"1\" type=\"audio/mpeg\"/></item>"
    "<item><description>A note with no heading at all, which goes on for rather longer than anybody would want to see in a list of headings.</description><guid>https://paper.example/c</guid></item>"
    "</channel></rss>";
static const char atom1[] =
    "<?xml version='1.0'?><feed xmlns='http://www.w3.org/2005/Atom' xml:lang='en'><title type='text'>Notes &lt;tm&gt;</title><link rel='self' href='https://n.example/atom'/><link href='https://n.example/'/>"
    "<author><name>Everyone</name></author><entry><id>tag:n.example,2026:1</id><title type='html'>A &amp;lt;b&amp;gt; &lt;em&gt;tag&lt;/em&gt;</title><updated>2026-12-24T12:00:00Z</updated><published>2026-12-23T23:30:00.25-01:30</published>"
    "<link rel='replies' href='talk/1'/><link rel='alternate' href='one.html'/><author><name>Jo Bloggs</name><uri>x</uri></author><source><title>Elsewhere</title><id>zzz</id></source>"
    "<content type='xhtml'><div xmlns='x'><p>Tea &amp; <a href='/t'>toast</a><br/></p><content>odd</content></div></content></entry>"
    "<entry><id>2</id><title>Plain</title><updated>2026-12-24</updated><summary>5 &lt; 6 &amp; so on</summary></entry></feed>";
static const char rdf[] =
    "<rdf:RDF xmlns:rdf='r' xmlns='http://purl.org/rss/1.0/' xmlns:dc='d'><channel rdf:about='x'><title>Old School</title><link>http://old.example/</link><items><rdf:Seq><rdf:li resource='a'/></rdf:Seq></items></channel>"
    "<image rdf:about='i'><title>pic</title></image><item rdf:about='a'><title>First</title><link>http://old.example/1</link><dc:date>2003-05-06T07:08+00:00</dc:date><dc:creator>me</dc:creator><description>d</description></item></rdf:RDF>";
static const char prefixed[] =
    "<a:feed xmlns:a='http://www.w3.org/2005/Atom'><a:title>P</a:title><a:entry><a:title>T</a:title><a:id>9</a:id><a:link href='https://p.example/9'/><a:content type='html'>&lt;p&gt;x&lt;/p&gt;</a:content></a:entry></a:feed>";
static const char *const samples[] = { rss2, atom1, rdf, prefixed };

static char ol[4000];
static int nol;
static void paper(void *ctx, const char *t, const char *u, const char *f) { (void)ctx; nol += snprintf(ol + nol, sizeof ol - (size_t)nol, "%s|%s|%s\n", t, u, f); nol = MIN(nol, (int)sizeof ol - 1); }

static char store_a[1 << 19], store_b[1 << 19];

static int fuzz(unsigned seed)
{
    static char b[20000];
    srand(seed);
    for (int i = 0; i < 6000; i++) {
        const char *s = samples[rand() % 4], *t = samples[rand() % 4];
        int n = (int)strlen(s), m = (int)strlen(t), a = rand() % n, c = rand() % m;
        memcpy(b, s, (size_t)a);
        memcpy(b + a, t + c, (size_t)(m - c));
        int k = a + m - c;
        for (int j = rand() % 12; j; j--)
            b[rand() % k] = "<>&;/'\"[]!?=: \0\xe2\xff" "ax"[rand() % 19];
        if (rand() % 3 == 0)
            k = rand() % k + 1;
        char *exact = malloc((size_t)k);        /* (so that a look past the end is seen) */
        memcpy(exact, b, (size_t)k);
        char *small = malloc((size_t)k * 3 + 8);
        int u = pr_to_utf8(exact, k, i & 1 ? "" : "utf-8", small, k * 3 + 8);
        char *x8 = malloc((size_t)u + 1);
        memcpy(x8, small, (size_t)u);
        struct pr_store was = { store_a, 0, 5000 }, to = { store_b, 0, 3000 + rand() % 5000 };
        struct pr_merge g = { &to, &was, "P", 1798106400, 0, 0, 10 };
        pr_read(x8, u, "https://f.example/x/", &ab, pr_merge_take, &g);
        pr_merge_end(&g);
        int whole = to.n, count = pr_count(&to);
        pr_check(&to);
        if (to.n != whole || pr_count(&to) != count)
            return printf("a store was not whole\n"), 1;
        for (int j = rand() % 5; j && to.n; j--)        /* a damaged file */
            to.d[rand() % to.n] = (char)rand();
        to.n = to.n ? rand() % to.n : 0;
        pr_check(&to);
        for (struct pr_rec *r = NULL; (r = pr_next(&to, r)) != NULL;)
            if (pr_part(r, PS_BODY) + strlen(pr_part(r, PS_BODY)) >= (char *)r + r->size)
                return printf("a part ran over\n"), 1;
        nol = 0;
        pr_opml(x8, u, paper, NULL);
        char out[300];
        pr_discover(x8, u, "https://f.example/", out, sizeof out);
        pr_plain(x8, u, out, 1 + rand() % 299 + 2);
        free(exact), free(small), free(x8);
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc > 2 && !strcmp(argv[1], "fuzz"))
        return fuzz((unsigned)atoi(argv[2]));
    if (argc > 2) {
        static char f[1 << 20];
        FILE *in = fopen(argv[2], "rb");
        int n = in ? (int)fread(f, 1, sizeof f, in) : 0;
        printf("kind %c read %d\n", pr_kind(f, n) ? pr_kind(f, n) : '-', readn(f, n, "", argc > 3 ? argv[3] : "https://x.example/"));
        printf("\"%s\" %s, %d\n", ab.title, ab.site, ab.items);
        for (int i = 0; i < MIN(ngot, 40); i++) {
            char w[120];
            time_t d = (time_t)got[i].it.date;
            pr_plain(got[i].body, (int)strlen(got[i].body), w, sizeof w);
            printf("- %s\n    %s | %s | by %s | pic %s | talk %s\n    [%d] %s\n", got[i].it.title, got[i].it.link, strtok(ctime(&d), "\n"), got[i].it.author, got[i].it.image, got[i].it.talk, got[i].it.body_n, w);
        }
        return 0;
    }
    CHECK(rd(rss2));
    SAME(ab.title, "The Daily & Weekly");
    SAME(ab.site, "https://paper.example/");
    CHECK(ngot == 3 && ab.items == 3);
    SAME(got[0].it.title, "Cats & dogs: \xd2peace\xd3 at last");
    SAME(got[0].it.link, "https://paper.example/a?x=1&y=2");
    SAME(got[0].body, "<p>The <b>whole</b> thing &amp; more</p>");
    SAME(got[0].it.author, "A. Writer");
    SAME(got[0].it.talk, "https://paper.example/a#talk");
    SAME(got[0].it.image, "https://paper.example/a.jpg");
    CHECK(got[0].it.date == 1798106400);
    SAME(got[1].it.title, "Second one");
    CHECK(got[1].it.date == 1798108200);
    SAME(got[1].body, "<p>Bare <b>markup</b></p>");
    SAME(got[1].it.audio, "https://paper.example/b.mp3");
    CHECK(got[2].it.title[0] == 'A' && (uint8_t)got[2].it.title[strlen(got[2].it.title) - 1] == 0xc9 && strlen(got[2].it.title) < 90);
    SAME(got[2].it.link, "https://paper.example/c");
    CHECK(rd(atom1));
    SAME(ab.title, "Notes <tm>");
    SAME(ab.site, "https://n.example/");
    CHECK(ngot == 2);
    SAME(got[0].it.title, "A <b> tag");
    SAME(got[0].it.author, "Jo Bloggs");
    SAME(got[0].it.link, "https://paper.example/news/one.html");
    SAME(got[0].it.talk, "https://paper.example/news/talk/1");
    CHECK(got[0].it.date == 1798074000);        /* 01:00 on the 24th, UTC */
    SAME(got[0].body, "<div xmlns='x'><p>Tea &amp; <a href='/t'>toast</a><br/></p><content>odd</content></div>");
    SAME(got[1].body, "5 &lt; 6 &amp; so on");
    CHECK(rd(rdf) && ngot == 1 && got[0].it.date == 1052204880);
    SAME(ab.title, "Old School");
    SAME(got[0].it.author, "me");
    CHECK(rd(prefixed) && ngot == 1);
    SAME(got[0].it.title, "T");
    SAME(got[0].body, "<p>x</p>");
    /* not quite right */
    CHECK(rd("<rss><channel><item><title>open<link>https://x.example/1</link></item><item><title>next</title></item></channel></rss>") && ngot == 2);
    CHECK(!rd("<html><head><title>x</title></head></html>") && !rd("") && !rd("{}") && !rd("<"));
    CHECK(readn("<?xml version='1.0' encoding='ISO-8859-1'?><rss><channel><title>caf\xe9 \x93x\x94</title></channel></rss>", 91, "", "http://a/"));
    SAME(ab.title, "caf\x8e \xd2x\xd3");
    char wide[400];
    int w = 0;
    wide[w++] = (char)0xff, wide[w++] = (char)0xfe;
    for (const char *p = "<rss><channel><title>wide</title></channel></rss>"; *p; p++)
        wide[w++] = *p, wide[w++] = 0;
    CHECK(readn(wide, w, "", "http://a/"));
    SAME(ab.title, "wide");
    /* links that lead nowhere good */
    CHECK(rd("<rss><channel><item><title>x</title><link>javascript:alert(1)</link></item></channel></rss>") && !got[0].it.link[0]);
    /* dates, against this machine's own */
    static const struct { const char *s; int64_t t; } dates[] = {
        { "Thu, 01 Jan 1970 00:00:10 GMT", 10 }, { "24 Dec 2026 10:00:00 EST", 1798124400 }, { "Thu, 24 Dec 2026 10:00 BST", 1798102800 }, { "2026-12-24", 1798070400 },
        { "2026-12-24T10:00:00+0530", 1798086600 }, { "Dec 24, 2026 10:00", 1798106400 }, { "yesterday", 0 }, { "", 0 }, { "2026-13-24", 0 }, { "Thu, 32 Dec 2026", 0 },
        { "Thu 24 December 2026 10:00:00 +0000", 1798106400 }, { "Thursday, 24-Dec-26 10:00:00 Z", 1798106400 }, { "2026-12-24 10:00:00", 1798106400 } };
    for (int i = 0; i < (int)(sizeof dates / sizeof dates[0]); i++)
        if (checks++, pr_date(dates[i].s) != dates[i].t)
            fails++, printf("FAIL date %s: %lld\n", dates[i].s, (long long)pr_date(dates[i].s));
    for (int i = 0; i < 20000; i++) {
        time_t t = (time_t)i * 340213;
        char s[60];
        strftime(s, sizeof s, i & 1 ? "%a, %d %b %Y %H:%M:%S +0000" : "%Y-%m-%dT%H:%M:%SZ", gmtime(&t));
        if (pr_date(s) != t) {
            CHECK(!"every date");
            break;
        }
    }
    /* kept articles */
    struct pr_store a = { store_a, 0, sizeof store_a }, b = { store_b, 0, sizeof store_b };
    struct pr_merge g = { &a, &b, "Daily", 1798110000, 0, 0, 100 };
    rd(rss2);
    pr_read(utf, (int)strlen(utf), "https://paper.example/", &ab, pr_merge_take, &g);
    pr_merge_end(&g);
    CHECK(g.fresh == 3 && pr_count(&a) == 3);
    struct pr_rec *r = pr_at(&a, 0);
    SAME(pr_part(r, PS_START), "The whole thing & more");
    SAME(pr_part(r, PS_PAPER), "Daily");
    r->flags = PR_READ | PR_SAVED;
    uint64_t id = r->id;
    g = (struct pr_merge){ &b, &a, "Daily", 1798120000, 0, 0, 3 };
    rd("<rss><channel><item><title>New</title><guid>n</guid></item><item><title>Cats again</title><guid>one</guid></item></channel></rss>");
    pr_read(utf, (int)strlen(utf), "https://paper.example/", &ab, pr_merge_take, &g);
    pr_merge_end(&g);
    CHECK(g.fresh == 1 && pr_count(&b) == 3 && pr_find(&b, id) && pr_find(&b, id)->flags == (PR_READ | PR_SAVED) && pr_find(&b, id)->seen == 1798110000);
    pr_remove(&b, id);
    CHECK(pr_count(&b) == 2 && !pr_find(&b, id));
    int whole = b.n;
    pr_check(&b);
    CHECK(b.n == whole);
    b.n -= 8;
    pr_check(&b);
    CHECK(pr_count(&b) == 1);
    /* lists */
    static const char list[] = "<opml version='2.0'><head><title>x</title></head><body><outline text='News'><outline type='rss' text='A &amp;amp; B' xmlUrl='https://a.example/f?x=1&amp;y=2'/>"
                               "<outline text='Deep'><outline text='C' xmlUrl='feed://c.example/'></outline></outline></outline><outline title='D' xmlUrl='feed:https://d.example/'/><outline text='bad' xmlUrl='file:///etc'/></body></opml>";
    CHECK(pr_opml(list, (int)strlen(list), paper, NULL) == 3);
    SAME(ol, "A & B|https://a.example/f?x=1&y=2|News\nC|http://c.example/|Deep\nD|https://d.example/|\n");
    char out[300];
    pr_xml(out, sizeof out, "A & \"B\" \xd2x\xd3", tk_roman);
    SAME(out, "A &#38; &#34;B&#34; &#8220;x&#8221;");
    static const char page[] = "<!doctype html><head><link rel=stylesheet href=x><link rel=\"alternate\" type=\"application/rss+xml\" title=\"x\" href=\"/feed\"></head>";
    CHECK(pr_kind(page, (int)strlen(page)) == 'h' && pr_discover(page, (int)strlen(page), "https://s.example/a/b", out, sizeof out));
    SAME(out, "https://s.example/feed");
    CHECK(pr_has("Local football: final score", "tennis, football") && !pr_has("Unfootball", "football") && !pr_has("x", "") && !pr_has("x", " , "));
    printf("feed: %d checks, %d wrong\n", checks, fails);
    return fails != 0;
}
