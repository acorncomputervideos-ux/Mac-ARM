/* Earshot's parts without a screen: the directories' answers, addresses,
 * a podcast's feed, and speech played faster at the same pitch. */
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define ksnprintf snprintf
#include "apps/browser/core.c"
#include "apps/common/letters.h"
#include "apps/paperround/feed.h"
#include "apps/earshot/pod.h"

static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static struct pod_found all[20];
static int nall;
static void found(void *ctx, const struct pod_found *f) { (void)ctx; if (nall < 20) all[nall++] = *f; }

static struct pr_item eps[10];
static int neps;
static void ep(void *ctx, struct pr_item *it) { (void)ctx; if (neps < 10) eps[neps++] = *it; }

static void directories(void)
{
    static const char g[] = "[{\"url\": \"http://a.example/feed\", \"title\": \"Caf\\u00e9 \\ud83d\\ude00 &amp; Tea\", \"author\": \"A \\\"B\\\"\", \"description\": \"One\\nTwo\", "
                            "\"subscribers\": 1221, \"logo_url\": \"https://a.example/big.jpg\", \"scaled_logo_url\": \"http://g/64\"},"
                            "{\"url\": \"\", \"title\": \"No address\"}, {\"title\":\"Nested\",\"x\":{\"url\":\"http://wrong/\"},\"url\":\"http://b.example/\",\"subscribers\":null}]";
    CHECK(pod_search(g, (int)sizeof g - 1, 1, found, NULL) == 2, "gpodder's shape: %d", nall);
    CHECK(!strcmp(all[0].title, "Caf\x8e :D & Tea") || !strncmp(all[0].title, "Caf\x8e", 4), "title '%s'", all[0].title);
    CHECK(!strcmp(all[0].author, "A \"B\"") && !strcmp(all[0].text, "One Two") && all[0].fans == 1221, "'%s' '%s' %d", all[0].author, all[0].text, all[0].fans);
    CHECK(!strcmp(all[0].art, "https://a.example/big.jpg") && !strcmp(all[1].url, "http://b.example/"), "'%s' '%s'", all[0].art, all[1].url);
    static const char f[] = "\n{ \"status\": 1, \"meta\": { \"title\": \"no\", \"url\": \"http://no/\" }, \"data\": [ { \"title\": \"Sto\\/ry\", \"xmlURL\": \"https:\\/\\/c.example\\/f.xml\", \"url\": \"\", "
                            "\"smallImageURL\": \"https:\\/\\/c.example\\/s.png\", \"categories\": [1, 2] } ] }";
    nall = 0;
    CHECK(pod_search(f, (int)sizeof f - 1, 2, found, NULL) == 1 && !strcmp(all[0].title, "Sto/ry"), "fyyd's shape");
    CHECK(!strcmp(all[0].url, "https://c.example/f.xml") || !all[0].url[0], "'%s'", all[0].url);
    CHECK(!strcmp(all[0].art, "https://c.example/s.png"), "'%s'", all[0].art);
    CHECK(pod_search("<html>", 6, 1, found, NULL) == -1 && pod_search("", 0, 1, found, NULL) == -1 && pod_search("[]", 2, 1, found, NULL) == 0, "not an answer");
    for (int i = 0; i < 20000; i++) {   /* damaged: no crash, nothing outside its room */
        char *t = malloc(sizeof g);
        int n = rand() % (int)sizeof g;
        memcpy(t, g, sizeof g);
        for (int k = 0; k < 4; k++)
            t[rand() % (int)sizeof g] = "\"{}\\u:,[]x"[rand() % 11];
        char *u = malloc((size_t)n + 1);
        memcpy(u, t, (size_t)n);
        nall = 0;
        pod_search(u, n, 1 + rand() % 2, found, NULL);
        free(t), free(u);
    }
    CHECK(pod_same("http://www.a.com/x/", "https://a.com/x") && pod_same("https://A.com/x", "http://a.com/x/") && !pod_same("http://a.com/x", "http://a.com/xy") && !pod_same("http://a.com/xy", "http://a.com/x"), "the same feed");
    char q[100];
    pod_query(q, sizeof q, "in our time & caf\x8e");
    CHECK(!strcmp(q, "in+our+time+%26+caf%C3%A9"), "'%s'", q);
}
static void feed(void)
{
    static const char x[] = "<?xml version=\"1.0\" encoding=\"UTF-8\"?><rss version=\"2.0\" xmlns:itunes=\"i\"><channel><title>A Show</title><link>http://s.example/</link>"
        "<description>All &lt;b&gt;about&lt;/b&gt; it.</description><itunes:author>The BBC</itunes:author><itunes:image href=\"http://s.example/art.jpg\"/><image><url>http://s.example/other.jpg</url><title>no</title></image>"
        "<item><title>One</title><guid>1</guid><description><![CDATA[<p>First.</p>]]></description><itunes:duration>1:02:03</itunes:duration><itunes:image href=\"http://s.example/1.jpg\"/>"
        "<pubDate>Thu, 24 Dec 2026 10:00:00 GMT</pubDate><enclosure url=\"http://s.example/1.mp3\" length=\"47000000\" type=\"audio/mpeg\"/></item>"
        "<item><title>Two</title><guid>2</guid><itunes:duration>2520</itunes:duration><enclosure url=\"http://s.example/2.mp3?x=1\"/></item>"
        "<item><title>Film</title><guid>3</guid><itunes:duration>42:01</itunes:duration><enclosure url=\"http://s.example/3.mp4\" type=\"video/mp4\"/></item></channel></rss>";
    struct pr_about a;
    CHECK(pr_read(x, (int)sizeof x - 1, "http://s.example/feed", &a, ep, NULL) && neps == 3, "read %d", neps);
    CHECK(!strcmp(a.title, "A Show") && !strcmp(a.author, "The BBC") && !strcmp(a.image, "http://s.example/art.jpg") && !strcmp(a.text, "All about it."), "'%s' '%s' '%s' '%s'", a.title, a.author, a.image, a.text);
    CHECK(eps[0].secs == 3723 && eps[0].size == 47000000 && !strcmp(eps[0].audio, "http://s.example/1.mp3") && !strcmp(eps[0].image, "http://s.example/1.jpg"), "%d %d '%s'", eps[0].secs, eps[0].size, eps[0].audio);
    CHECK(eps[1].secs == 2520 && !strcmp(eps[1].audio, "http://s.example/2.mp3?x=1") && eps[2].secs == 2521 && !eps[2].audio[0], "%d '%s' %d '%s'", eps[1].secs, eps[1].audio, eps[2].secs, eps[2].audio);
}
/* A tone played at each speed: as much shorter as it should be, the same pitch, no clicks. */
static void faster(int rate, int hz, int percent)
{
    int n = rate * 6, at = 0, o = 0;
    int16_t *in = calloc((size_t)n + 20000, 4), *out = calloc((size_t)n * 2, 4);
    for (int i = 0; i < n + 20000; i++)
        in[i * 2] = in[i * 2 + 1] = (int16_t)(9000 * sin(2 * M_PI * hz * i / rate) + 5000 * sin(2 * M_PI * hz * 2.5 * i / rate));
    struct stretch st;
    st_start(&st, rate);
    while (at + st_wants(rate, percent) <= n) {
        at += st_step(&st, in + at * 2, percent, out + o * 2);
        o += st_makes(rate);
    }
    int want = (int)((int64_t)at * 100 / percent);
    CHECK(abs(o - want) < rate / 100, "%d Hz at %d%%: %d frames, not %d", hz, percent, o, want);
    int most = 0, usual = 0, up = 0;
    for (int i = 1; i < o; i++) {
        int d = abs(out[i * 2] - out[i * 2 - 2]);
        most = d > most ? d : most;
        up += out[i * 2] >= 0 && out[i * 2 - 2] < 0;
    }
    for (int i = 1; i < n; i++)
        usual = abs(in[i * 2] - in[i * 2 - 2]) > usual ? abs(in[i * 2] - in[i * 2 - 2]) : usual;
    CHECK(most < usual * 5 / 4, "%d Hz at %d%%: a click of %d where %d is usual", hz, percent, most, usual);
    int was = 0;
    for (int i = 1; i < n; i++)
        was += in[i * 2] >= 0 && in[i * 2 - 2] < 0;
    int64_t pitch = (int64_t)up * rate / o, before = (int64_t)was * rate / n;
    CHECK(llabs(pitch - before) * 100 <= before * 3, "%d Hz at %d%%: its pitch is %d, not %d", hz, percent, (int)pitch, (int)before);
    free(in), free(out);
}
int main(void)
{
    directories();
    feed();
    static const int rates[] = { 22050, 44100, 48000 }, hz[] = { 110, 220, 317 }, at[] = { 80, 125, 150, 175, 200 };
    for (int r = 0; r < 3; r++)
        for (int h = 0; h < 3; h++)
            for (int k = 0; k < 5; k++)
                faster(rates[r], hz[h], at[k]);
    printf(bad ? "earshot: %d FAILED\n" : "earshot: all checks passed\n", bad);
    return bad != 0;
}
