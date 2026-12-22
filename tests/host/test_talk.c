/*
 * apps/tincans/talk.h: the requests are proper JSON and UTF-8 (test_talk.py
 * reads them), answers are understood however they are cut up, and nonsense
 * does no harm.   test_talk | test_talk ask SERVICE MODEL | test_talk hear SERVICE STEP < answer
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define ksnprintf snprintf
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#include "apps/tincans/talk.h"
#include "apps/tincans/friends.h"

static struct tk_in in;
static int hear(int service, int step, const char *p, int n, char *all, int cap)
{
    char say[TK_SAY];
    int said, got = 0;
    tk_begin(&in, service);
    for (int i = 0; i < n && in.state == TK_BUSY && in.part != 5;) {
        int k = step ? step : 1 + rand() % 40;
        i += tk_feed(&in, p + i, MIN(k, n - i), say, sizeof say, &said);
        if (got + said < cap)
            memcpy(all + got, say, (size_t)said), got += said;
    }
    said = tk_end(&in, say, sizeof say);
    if (got + said < cap)
        memcpy(all + got, say, (size_t)said), got += said;
    all[got] = 0;
    return got;
}

int main(int argc, char **argv)
{
    static char buf[300000], all[300000];
    if (argc > 3 && !strcmp(argv[1], "ask")) {
        int n = (int)fread(all, 1, sizeof all, stdin);
        struct tk_ask a = { atoi(argv[2]), "example.org:80", argv[3], "sk-test", "You are \"Beep\" \x8e\\.", all, n };
        n = tk_request(&a, buf, sizeof buf);
        if (n < 0)
            return 3;
        fwrite(buf, 1, (size_t)n, stdout);
        return 0;
    }
    if (argc > 3 && !strcmp(argv[1], "hear")) {
        int n = (int)fread(buf, 1, sizeof buf, stdin);
        hear(atoi(argv[2]), atoi(argv[3]), buf, n, all, sizeof all);
        char why[400];
        tk_explain(&in, why, sizeof why);
        printf("%d %d|%s|%s", in.state, in.status, all, why);
        return 0;
    }
    /* nonsense */
    static const char *const seed[] = {
        "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n40\r\ndata: {\"type\":\"content_block_delta\",\"delta\":{\"type\":\"text_delta\",\r\n1a\r\n\"text\":\"a\\ud83d\\ude00\\u00e9b\"}}\n\r\n0\r\n\r\n",
        "HTTP/1.1 200 OK\r\n\r\n{\"message\":{\"role\":\"assistant\",\"content\":\"hi \xf0\x9f\x98\x80\"},\"done\":false}\n{\"message\":{\"content\":\"\"},\"done\":true}\n",
        "HTTP/1.1 429 No\r\n\r\n{\"type\":\"error\",\"error\":{\"type\":\"rate_limit_error\",\"message\":\"slow down\"}}",
    };
    srand(3);
    for (int r = 0; r < 200000; r++) {
        const char *s = seed[r % 3];
        int n = (int)strlen(s);
        char *p = malloc((size_t)n);
        memcpy(p, s, (size_t)n);
        for (int k = rand() % 5; k > 0; k--)
            p[rand() % n] = (char)(rand() % 2 ? rand() : "{}[]\"\\:,\r\n0"[rand() % 11]);
        hear(1 + rand() % 2, 0, p, rand() % 4 ? n : rand() % n, all, sizeof all);
        if (in.state == TK_BUSY)
            return printf("talk: an answer never ended\n"), 1;
        free(p);
    }
    /* the friends who need no network: always an answer, whole and printable */
    static const char *const words[] = { "hello", "I", "am", "sad", "my", "computer", "why", "?", "you", "are", "joke", "bye", "", "\x8e", "FONT", "because", "help", "what", "is", "the", "time", "love", "!", "virus", "book", "sleep" };
    int longest = 0, used = 0;
    for (int f = 0; f < FR_COUNT; f++) {
        char seen[64][40];
        int nseen = 0;
        for (int r = 0; r < 20000; r++) {
            char say[300] = "", out[FR_SAY];
            for (int k = rand() % 9; k >= 0; k--)
                snprintf(say + strlen(say), sizeof say - strlen(say), "%s ", words[rand() % (int)(sizeof words / sizeof *words)]);
            fr_answer(f, say, (unsigned)rand(), 10, 42, out, sizeof out);
            int n = (int)strlen(out);
            longest = MAX(longest, n);
            if (!n || n > FR_SAY - 2 || strchr(out, '%') || strchr(out, '\1'))
                return printf("talk: %s said \"%s\" to \"%s\"\n", fr_all[f].name, out, say), 1;
            int k = 0;
            while (k < nseen && strncmp(seen[k], out, 20))
                k++;
            if (k == nseen && nseen < 64)
                snprintf(seen[nseen++], 40, "%.39s", out);
        }
        used += nseen;
        if (nseen < 15)
            return printf("talk: %s has only %d things to say\n", fr_all[f].name, nseen), 1;
    }
    printf("talk: 200000 damaged answers did no harm; %d friends with %d openings, the longest answer %d letters\n", FR_COUNT, used, longest);
    return 0;
}
