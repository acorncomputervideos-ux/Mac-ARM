/*
 * Host test for Jukebox's portable parts (apps/jukebox/meta.c and
 * visuals.c): ID3 tags of every version and text encoding, the station
 * directory's JSON (and damaged copies of it), playlists, ICY metadata
 * cut at every byte, and the visualisers drawn from a decoded MP3, every
 * frame checked to stay in its buffer (run under ASan). With a third
 * argument it writes a contact sheet of frames (a PPM) to look at.
 *
 *   test_jukebox MP3FILE RATE [SHEET.ppm]
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ksnprintf snprintf
#include "kernel/macroman.c"
#include "media/mp3.h"
#include "../../apps/jukebox/meta.c"
#include "../../apps/jukebox/visuals.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
#define STREQ(a, b) CHECK(!strcmp((a), (b)), "%s: \"%s\", want \"%s\"", #a, (a), (b))

/* ---- building tags ---- */
static uint8_t tag[4096];
static int tn;

static void put(const void *p, int n) { memcpy(tag + tn, p, (size_t)n); tn += n; }

static void begin(int ver, int flags)
{
    tn = 0;
    put("ID3", 3);
    tag[tn++] = (uint8_t)ver;
    tag[tn++] = 0;
    tag[tn++] = (uint8_t)flags;
    tn += 4;
}

static void finish(void)
{
    uint32_t s = (uint32_t)tn - 10;
    tag[6] = s >> 21 & 127, tag[7] = s >> 14 & 127, tag[8] = s >> 7 & 127, tag[9] = s & 127;
}

static void frame(int ver, const char *id, const uint8_t *d, int n)
{
    if (ver == 2) {
        put(id, 3);
        tag[tn++] = (uint8_t)(n >> 16), tag[tn++] = (uint8_t)(n >> 8), tag[tn++] = (uint8_t)n;
    } else {
        put(id, 4);
        if (ver == 4)
            tag[tn++] = n >> 21 & 127, tag[tn++] = n >> 14 & 127, tag[tn++] = n >> 7 & 127, tag[tn++] = n & 127;
        else
            tag[tn++] = (uint8_t)(n >> 24), tag[tn++] = (uint8_t)(n >> 16), tag[tn++] = (uint8_t)(n >> 8), tag[tn++] = (uint8_t)n;
        tag[tn++] = 0, tag[tn++] = 0;
    }
    put(d, n);
}

static void text(int ver, const char *id, int enc, const char *s)
{
    uint8_t d[300];
    int n = 0;
    d[n++] = (uint8_t)enc;
    if (enc == 1 || enc == 2) {             /* s is ASCII or 2-byte UTF-8 here */
        if (enc == 1)
            d[n++] = 0xff, d[n++] = 0xfe;
        for (const uint8_t *p = (const uint8_t *)s; *p;) {
            uint32_t c = *p++;
            if (c >= 0xc0)
                c = (c & 0x1f) << 6 | (*p++ & 0x3f);
            if (enc == 1)
                d[n++] = (uint8_t)c, d[n++] = (uint8_t)(c >> 8);
            else
                d[n++] = (uint8_t)(c >> 8), d[n++] = (uint8_t)c;
        }
    } else {
        memcpy(d + n, s, strlen(s));
        n += (int)strlen(s);
    }
    frame(ver, id, d, n);
}

static void test_id3(void)
{
    struct jb_tags t;
    /* 2.3, Latin-1 and UTF-16 with a BOM, a picture frame to pass over */
    begin(3, 0);
    text(3, "TIT2", 1, "Caf\xc3\xa9 Song");
    text(3, "TPE1", 0, "Na\xefve Band");          /* Latin-1 */
    uint8_t pic[200];
    memset(pic, 0xff, sizeof pic);
    frame(3, "APIC", pic, sizeof pic);
    text(3, "TALB", 0, "First Album");
    text(3, "TRCK", 0, "3/12");
    text(3, "TYER", 0, "1999");
    text(3, "TCON", 0, "(17)");
    tn += 50;                                       /* padding */
    finish();
    CHECK(jb_id3v2_size(tag) == (uint32_t)tn, "2.3 size %u, want %d", jb_id3v2_size(tag), tn);
    memset(&t, 0, sizeof t);
    jb_id3v2_parse(tag, tn, &t);
    STREQ(t.title, "Caf\x8e Song");
    STREQ(t.artist, "Na\x95ve Band");
    STREQ(t.album, "First Album");
    STREQ(t.genre, "Rock");
    CHECK(t.track == 3 && t.year == 1999, "track %d year %d", t.track, t.year);

    /* 2.4: UTF-8, UTF-16BE, TDRC, genre "(13)Pop-ish", album artist only */
    begin(4, 0);
    text(4, "TIT2", 3, "\xc3\x9c" "ber Alles");
    text(4, "TPE2", 2, "Album Artist");
    text(4, "TDRC", 3, "2004-05-06");
    text(4, "TCON", 3, "(13)Pop-ish");
    text(4, "TLEN", 0, "183000");
    finish();
    memset(&t, 0, sizeof t);
    jb_id3v2_parse(tag, tn, &t);
    STREQ(t.title, "\x86" "ber Alles");
    STREQ(t.artist, "Album Artist");
    STREQ(t.genre, "Pop-ish");
    CHECK(t.year == 2004 && t.ms == 183000, "year %d ms %u", t.year, t.ms);

    /* 2.2 */
    begin(2, 0);
    text(2, "TT2", 0, "Old Tag");
    text(2, "TP1", 0, "Someone");
    text(2, "TAL", 0, "Record");
    finish();
    memset(&t, 0, sizeof t);
    jb_id3v2_parse(tag, tn, &t);
    STREQ(t.title, "Old Tag");
    STREQ(t.artist, "Someone");
    STREQ(t.album, "Record");

    /* 2.3 unsynchronised: a 0xFF in the text is written FF 00 */
    begin(3, 0x80);
    {   /* the frame is 4 bytes (0, 'A', 0xFF, 'B': Latin-1 y with diaeresis); the
         * tag as written has FF 00 for the FF */
        frame(3, "TIT2", (const uint8_t *)"\0A\xff", 3);
        tag[tn - 3 - 3] = 4;                        /* its size says 4 */
        tag[tn++] = 0x00;
        tag[tn++] = 'B';
    }
    finish();
    memset(&t, 0, sizeof t);
    jb_id3v2_parse(tag, tn, &t);
    STREQ(t.title, "A\xd8" "B");

    /* ID3v1.1 fills what 2.x lacked */
    uint8_t v1[128];
    memset(v1, 0, sizeof v1);
    memcpy(v1, "TAG", 3);
    memcpy(v1 + 3, "V1 Title", 8);
    memcpy(v1 + 33, "V1 Artist                     ", 30);
    memcpy(v1 + 93, "1987", 4);
    v1[126] = 7;
    v1[127] = 8;
    memset(&t, 0, sizeof t);
    strcpy(t.title, "Kept");
    CHECK(jb_id3v1_parse(v1, &t), "v1");
    STREQ(t.title, "Kept");
    STREQ(t.artist, "V1 Artist");
    STREQ(t.genre, "Jazz");
    CHECK(t.track == 7 && t.year == 1987, "v1 track %d year %d", t.track, t.year);

    /* damaged tags: every length, random bytes: must not read outside */
    begin(4, 0);
    text(4, "TIT2", 1, "Something long enough to matter");
    text(4, "TPE1", 2, "x");
    finish();
    static uint8_t copy[4096];
    for (int cut = 0; cut <= tn; cut++) {
        uint8_t *b = malloc((size_t)cut + 1);
        memcpy(b, tag, (size_t)cut);
        memset(&t, 0, sizeof t);
        jb_id3v2_parse(b, cut, &t);
        free(b);
    }
    srand(7);
    for (int r = 0; r < 20000; r++) {
        memcpy(copy, tag, (size_t)tn);
        for (int k = 0; k < 1 + r % 6; k++)
            copy[rand() % tn] = (uint8_t)rand();
        memset(&t, 0, sizeof t);
        jb_id3v2_parse(copy, tn, &t);
        CHECK(strlen(t.title) < sizeof t.title && strlen(t.genre) < sizeof t.genre, "fields end");
    }

    char out[64];
    jb_title_from_name("03_My_Song.mp3", out, sizeof out);
    STREQ(out, "03 My Song");
    CHECK(jb_has_ext("a.MP3", "mp3") && !jb_has_ext("mp3", "mp3") && !jb_has_ext("a.mp4", "mp3"), "has_ext");
    CHECK(jb_compare("The Zebras", "apples") > 0 && jb_compare("the apples", "Bees") < 0, "compare skips The");
    CHECK(jb_compare("", "a") > 0 && jb_compare("abc", "ABC") == 0, "compare: empty last, case");
    CHECK(jb_contains("Caf\x8e Society", "\x83" "f\x8e") == false && jb_contains("Caf\x8e Society", "SOCI"), "contains");
    CHECK(jb_contains("\x80pfel", "\x8apf"), "contains: accented capitals");
}

static void test_json(void)
{
    static const char js[] =
        "[{\"changeuuid\":\"x\",\"stationuuid\":\"y\",\"name\":\"Radio \\u00c9t\\u00e9\",\"url\":\"http://a.example/p.pls\","
        "\"url_resolved\":\"http://stream.example:8000/live\",\"homepage\":\"\",\"tags\":\"jazz,blues\",\"countrycode\":\"FR\","
        "\"codec\":\"MP3\",\"bitrate\":128,\"lastcheckok\":1,\"geo_lat\":null,\"extra\":{\"a\":[1,2,{\"b\":true}]}},\n"
        " {\"name\":\"Secure\",\"url\":\"https://s.example/x\",\"url_resolved\":\"\",\"tags\":\"\",\"codec\":\"AAC\",\"bitrate\":64},"
        " {\"name\":\"\\\"Quoted\\\" \\ud83c\\udfb5\",\"url\":\"http://q.example/\",\"bitrate\":0}]";
    struct jb_station st[8];
    int n = jb_parse_stations(js, (int)strlen(js), st, 8);
    CHECK(n == 3, "stations %d", n);
    if (n == 3) {
        STREQ(st[0].name, "Radio \x83t\x8e");
        STREQ(st[0].url, "http://stream.example:8000/live");
        STREQ(st[0].genre, "Jazz");
        STREQ(st[0].country, "FR");
        CHECK(st[0].bitrate == 128 && st[0].mp3 && !st[0].https, "station 0 details");
        STREQ(st[1].url, "https://s.example/x");
        CHECK(!st[1].mp3 && st[1].https, "station 1 aac https");
        STREQ(st[2].name, "\"Quoted\" ?");
    }
    CHECK(jb_parse_stations("[]", 2, st, 8) == 0, "empty");
    CHECK(jb_parse_stations("{}", 2, st, 8) == 0, "not an array");
    /* every cut and random damage: never past the end */
    int len = (int)strlen(js);
    for (int cut = 0; cut <= len; cut++) {
        char *b = malloc((size_t)cut + 1);
        memcpy(b, js, (size_t)cut);
        jb_parse_stations(b, cut, st, 8);
        free(b);
    }
    srand(11);
    char *b = malloc((size_t)len);
    for (int r = 0; r < 20000; r++) {
        memcpy(b, js, (size_t)len);
        for (int k = 0; k < 1 + r % 4; k++)
            b[rand() % len] = "\"{}[],:\\u0 x"[rand() % 13];
        int m = jb_parse_stations(b, len, st, 8);
        for (int i = 0; i < m; i++)
            CHECK(strlen(st[i].name) < sizeof st[i].name && strlen(st[i].url) < sizeof st[i].url, "station fields end");
    }
    free(b);
}

static void test_playlists_icy(void)
{
    char u[256];
    static const char pls[] = "[playlist]\r\nNumberOfEntries=2\r\nFile1=http://one.example:8010/stream\r\nTitle1=One\r\n";
    CHECK(jb_playlist_url(pls, (int)strlen(pls), u, sizeof u), "pls");
    STREQ(u, "http://one.example:8010/stream");
    static const char m3u[] = "#EXTM3U\n#EXTINF:-1,Two\n  http://two.example/live.mp3  \n";
    CHECK(jb_playlist_url(m3u, (int)strlen(m3u), u, sizeof u), "m3u");
    STREQ(u, "http://two.example/live.mp3");
    CHECK(!jb_playlist_url("#EXTM3U\n", 8, u, sizeof u), "no url");

    static const char head[] = "ICY 200 OK\r\nicy-name: Test FM\r\nIcy-MetaInt:16000\r\ncontent-type: audio/mpeg\r\n\r\n";
    char v[64];
    CHECK(jb_header(head, (int)strlen(head), "icy-metaint", v, sizeof v) && jb_atoi(v) == 16000, "metaint");
    CHECK(jb_header(head, (int)strlen(head), "icy-name", v, sizeof v), "icy-name");
    STREQ(v, "Test FM");
    CHECK(!jb_header(head, (int)strlen(head), "icy-genre", v, sizeof v), "missing header");

    /* a stream: 3 blocks of sound, titles between; fed in every chunk size */
    const int mi = 100;
    uint8_t s[1000];
    int sn = 0, sound = 0;
    const char *titles[3] = { "StreamTitle='Artist - Song';", "", "StreamTitle='Caf\xc3\xa9 Tune';StreamUrl='';" };
    for (int b = 0; b < 3; b++) {
        for (int i = 0; i < mi; i++)
            s[sn++] = (uint8_t)(sound++ & 0x7f);
        int tl = (int)strlen(titles[b]), blocks = (tl + 15) / 16;
        s[sn++] = (uint8_t)blocks;
        memset(s + sn, 0, (size_t)blocks * 16);
        memcpy(s + sn, titles[b], (size_t)tl);
        sn += blocks * 16;
    }
    for (int i = 0; i < 37; i++)
        s[sn++] = (uint8_t)(sound++ & 0x7f);
    static struct jb_icy icy;
    for (int chunk = 1; chunk <= 64; chunk++) {
        jb_icy_start(&icy, mi);
        uint8_t buf[1000];
        int got = 0, want = 0, titles_seen = 0;
        bool ok = true;
        for (int p = 0; p < sn; p += chunk) {
            int k = sn - p < chunk ? sn - p : chunk;
            memcpy(buf, s + p, (size_t)k);
            int o = jb_icy_feed(&icy, buf, k);
            for (int i = 0; i < o; i++, got++)
                if (buf[i] != (want++ & 0x7f))
                    ok = false;
            if (icy.new_title) {
                icy.new_title = false;
                titles_seen++;
            }
        }
        CHECK(ok && got == sound, "chunk %d: sound bytes %d of %d", chunk, got, sound);
        CHECK(titles_seen == 2, "chunk %d: titles %d", chunk, titles_seen);
        STREQ(icy.title, "Caf\x8e Tune");
    }
    char t[64];
    jb_format_time(65000, t, sizeof t);
    STREQ(t, "1:05");
    jb_format_time(3725000, t, sizeof t);
    STREQ(t, "1:02:05");
}

/* ---- visualisers ---- */
static int16_t *pcm;
static long pcm_n;                          /* mono samples */

static void decode(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) {
        printf("can't open %s\n", path);
        exit(1);
    }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc((size_t)n);
    if (fread(d, 1, (size_t)n, f) != (size_t)n)
        exit(1);
    fclose(f);
    static struct mp3_decoder dec;
    mp3_init(&dec);
    pcm = malloc((size_t)n * 40);
    int16_t fr[MP3_MAX_SAMPLES * 2];
    long p = 0;
    while (p < n) {
        struct mp3_header h;
        int o = mp3_find(d + p, (int)(n - p), &h);
        if (o < 0 || p + o + h.bytes > n)
            break;
        p += o;
        int s = mp3_decode(&dec, d + p, h.bytes, fr, &h);
        p += h.bytes;
        for (int i = 0; i < s; i++)
            pcm[pcm_n++] = (int16_t)((fr[2 * i] + fr[2 * i + 1]) / 2);
    }
    free(d);
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        printf("usage: test_jukebox MP3FILE RATE [SHEET.ppm]\n");
        return 2;
    }
    test_id3();
    test_json();
    test_playlists_icy();

    decode(argv[1]);
    int rate = atoi(argv[2]);
    CHECK(pcm_n > rate, "decoded %ld samples", pcm_n);
    static struct vz_analysis z;
    static struct vz_audio a;
    static struct vz_canvas c;
    /* odd sizes too, as a window may be any size */
    static const int sizes[][2] = { { 320, 180 }, { 97, 61 }, { 640, 360 }, { 8, 8 } };
    const int TW = 320, TH = 180, SHOTS = 4;
    uint32_t *sheet = calloc((size_t)TW * SHOTS * TH * VZ_COUNT, 4);
    int beats = 0, max_bass = 0;
    for (int si = 0; si < 4; si++) {
        int w = sizes[si][0], h = sizes[si][1];
        uint32_t *b0 = malloc((size_t)w * h * 4), *b1 = malloc((size_t)w * h * 4);
        for (int m = 0; m < VZ_COUNT; m++) {
            c.mode = m;
            vz_init(&c, b0, b1, w, h);
            memset(&z, 0, sizeof z);
            int frames = si == 0 ? 160 : 30;
            for (int f = 0; f < frames; f++) {
                long at = (long)f * rate / 30;              /* 30 frames a second */
                if (at + VZ_N > pcm_n)
                    at = pcm_n - VZ_N;
                memcpy(a.wave, pcm + at, sizeof a.wave);
                vz_analyse(&z, &a, rate);
                if (si == 0 && m == 0) {
                    beats += a.beat;
                    if (a.bass > max_bass)
                        max_bass = a.bass;
                }
                vz_draw(&c, &a);
                if (si == 0 && f >= 40 && (f - 40) % 30 == 0 && (f - 40) / 30 < SHOTS) {
                    int k = (f - 40) / 30;
                    for (int y = 0; y < TH; y++)
                        memcpy(sheet + ((size_t)(m * TH + y) * TW * SHOTS + (size_t)k * TW), c.buf[c.cur] + y * w,
                               (size_t)TW * 4);
                }
            }
        }
        free(b0);
        free(b1);
    }
    CHECK(max_bass > 80, "the bass registers (max %d)", max_bass);
    CHECK(beats >= 2, "beats found: %d", beats);
    /* a silent input gives a still, dark spectrum */
    memset(&a, 0, sizeof a);
    memset(&z, 0, sizeof z);
    vz_analyse(&z, &a, 44100);
    int sum = 0;
    for (int i = 0; i < VZ_BANDS; i++)
        sum += a.band[i];
    CHECK(sum == 0 && !a.beat, "silence: levels %d", sum);
    /* a pure 1 kHz tone peaks in the band holding 1 kHz */
    for (int i = 0; i < VZ_N; i++)
        a.wave[i] = (int16_t)(VZ_SIN(i * 1000 * 1024 / 44100) / 2);
    memset(&z, 0, sizeof z);
    vz_analyse(&z, &a, 44100);
    int best = 0;
    for (int i = 1; i < VZ_BANDS; i++)
        if (a.band[i] > a.band[best])
            best = i;
    CHECK(vz_edges[best] <= 1100 && vz_edges[best + 1] >= 950, "1 kHz in band %d (%d..%d Hz)", best, vz_edges[best],
          vz_edges[best + 1]);
    if (argc > 3) {
        FILE *f = fopen(argv[3], "wb");
        fprintf(f, "P6\n%d %d\n255\n", TW * SHOTS, TH * VZ_COUNT);
        for (long i = 0; i < (long)TW * SHOTS * TH * VZ_COUNT; i++) {
            uint8_t px[3] = { (uint8_t)(sheet[i] >> 16), (uint8_t)(sheet[i] >> 8), (uint8_t)sheet[i] };
            fwrite(px, 1, 3, f);
        }
        fclose(f);
    }
    free(sheet);
    free(pcm);
    if (fails) {
        printf("jukebox: %d checks failed\n", fails);
        return 1;
    }
    printf("jukebox: all checks passed (tags, stations, playlists, ICY, %d visualisers)\n", VZ_COUNT);
    return 0;
}
