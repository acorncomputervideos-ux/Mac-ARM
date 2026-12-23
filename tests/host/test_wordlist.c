/* The spelling checker's words (src/toolbox/wordlist.c), on a PC:
 *   test_wordlist DICTIONARY words.txt more.txt
 * Original code. */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>
#include "toolbox/wordlist.h"

static int checks, bad;
#define CHECK(x, ...) do { checks++; if (!(x)) { bad++; printf("FAIL " __VA_ARGS__); putchar('\n'); } } while (0)

int main(int argc, char **argv)
{
    static uint8_t file[4 << 20];
    struct wordlist w;
    if (argc < 4)
        return 2;
    FILE *f = fopen(argv[1], "rb");
    uint32_t len = f ? (uint32_t)fread(file, 1, sizeof file, f) : 0;
    if (f)
        fclose(f);
    CHECK(wl_open(&w, file, len), "the list opens");
    static char line[200];
    int n = 0;
    for (int a = 2; a < 4; a++) {
        if (!(f = fopen(argv[a], "r")))
            return 2;
        while (fgets(line, sizeof line, f)) {   /* every word of plain letters is there, for the right English */
            char *tag = strpbrk(line, " \n"), c = *tag;
            if (*line == '#' || *line == '\n')
                continue;
            *tag = 0;
            tag += c == ' ';
            bool plain = true;
            for (char *p = line; *p; p++)
                plain &= !(*p & 0x80);
            if (!plain)
                continue;
            int k = (int)strlen(line);
            n++;
            if (a == 2) {                       /* (more.txt may say otherwise of a word) */
                CHECK(strchr(tag, 'A') || wl_has(&w, line, k, WL_BRITISH) >= 0, "%s (British)", line);
                CHECK(strchr(tag, 'B') || wl_has(&w, line, k, WL_AMERICAN) >= 0, "%s (American)", line);
            } else {
                CHECK((wl_has(&w, line, k, WL_AMERICAN) >= 0) == !strchr(tag, 'B'), "%s (more)", line);
            }
        }
        fclose(f);
    }
    CHECK(n > 80000, "%d words", n);
    static const struct { const char *s; int british, american; } judge[] = {
        { "colour", 1, 0 }, { "color", 0, 1 }, { "Colour", 1, 0 }, { "organise", 1, 0 }, { "organize", 1, 1 }, { "the", 1, 1 }, { "The", 1, 1 }, { "teh", 0, 0 },
        { "don't", 1, 1 }, { "don\xd5t", 1, 1 }, { "dog's", 1, 1 }, { "dog\xd5s", 1, 1 }, { "dgo's", 0, 0 }, { "dogs'", 1, 1 }, { "'quoted'", 1, 1 },
        { "London", 1, 1 }, { "london", 0, 0 }, { "BBC", 1, 1 }, { "R2D2", 1, 1 }, { "iPod", 1, 1 }, { "x", 1, 1 }, { "", 1, 1 }, { "caf\x8e", 1, 1 }, { "cafe", 1, 1 },
        { "\x83tude", 1, 1 }, { "zzxqj", 0, 0 }, { "Ninefold", 1, 1 }, { "wifi", 1, 1 }, { "aluminium", 1, 0 }, { "o'clock", 1, 1 }, { "alot", 0, 0 },
        { "antidisestablishmentarianismantidisestablishmentarianism", 1, 1 },
    };
    for (unsigned i = 0; i < sizeof judge / sizeof *judge; i++) {
        CHECK(wl_good(&w, judge[i].s, (int)strlen(judge[i].s), WL_BRITISH) == judge[i].british, "\"%s\" in Britain", judge[i].s);
        CHECK(wl_good(&w, judge[i].s, (int)strlen(judge[i].s), WL_AMERICAN) == judge[i].american, "\"%s\" in America", judge[i].s);
    }
    /* what people type, and what should be among the first three */
    static const char *const slips[][2] = {
        { "teh", "the" }, { "recieve", "receive" }, { "Recieve", "Receive" }, { "seperate", "separate" }, { "definately", "definitely" }, { "definatly", "definitely" },
        { "accomodate", "accommodate" }, { "occured", "occurred" }, { "untill", "until" }, { "wich", "which" }, { "becuase", "because" }, { "beleive", "believe" },
        { "freind", "friend" }, { "tommorow", "tomorrow" }, { "tomorow", "tomorrow" }, { "goverment", "government" }, { "enviroment", "environment" }, { "adress", "address" },
        { "neccessary", "necessary" }, { "necesary", "necessary" }, { "embarass", "embarrass" }, { "calender", "calendar" }, { "wierd", "weird" }, { "thier", "their" },
        { "arguement", "argument" }, { "begining", "beginning" }, { "bizzare", "bizarre" }, { "buisness", "business" }, { "collegue", "colleague" }, { "concious", "conscious" },
        { "dissapear", "disappear" }, { "existance", "existence" }, { "foriegn", "foreign" }, { "gaurd", "guard" }, { "happend", "happened" }, { "immediatly", "immediately" },
        { "independant", "independent" }, { "knowlege", "knowledge" }, { "libary", "library" }, { "lisence", "licence" }, { "mispell", "misspell" }, { "noticable", "noticeable" },
        { "ocassion", "occasion" }, { "persistant", "persistent" }, { "posession", "possession" }, { "prefered", "preferred" }, { "publically", "publicly" }, { "realy", "really" },
        { "reccomend", "recommend" }, { "restarant", "restaurant" }, { "rythm", "rhythm" }, { "sence", "sense" }, { "succesful", "successful" },
        { "suprise", "surprise" }, { "truely", "truly" }, { "usualy", "usually" }, { "wether", "whether" }, { "writting", "writing" }, { "dont", "don't" },
        { "cant", "can't" }, { "alot", "a lot" }, { "infact", "in fact" }, { "color", "colour" }, { "london", "London" }, { "monday", "Monday" }, { "freind's", "friend's" },
        { "hwo", "how" }, { "tihs", "this" }, { "waht", "what" }, { "peice", "piece" }, { "speach", "speech" }, { "nieghbour", "neighbour" }, { "grammer", "grammar" },
    };
    int first = 0, all = 0;
    clock_t slow = 0;
    for (unsigned i = 0; i < sizeof slips / sizeof *slips; i++) {
        char o[6][WL_LETTERS + 1];
        clock_t t = clock();
        int k = wl_suggest(&w, slips[i][0], (int)strlen(slips[i][0]), WL_BRITISH, o, 6), at = -1;
        t = clock() - t;
        slow = t > slow ? t : slow;
        for (int j = k - 1; j >= 0; j--)
            if (!strcmp(o[j], slips[i][1]))
                at = j;
        all++, first += at == 0;
        CHECK(at >= 0 && at < 3, "%s: %s is number %d of %s, %s, %s, %s", slips[i][0], slips[i][1], at + 1, k > 0 ? o[0] : "", k > 1 ? o[1] : "", k > 2 ? o[2] : "", k > 3 ? o[3] : "");
    }
    printf("wordlist: %d words; %d of %d slips put right by the first suggestion; %.1f ms at most\n", n, first, all, (double)slow * 1000 / CLOCKS_PER_SEC);
    /* damaged lists, and words of anything */
    srand(5);
    uint8_t *q = malloc(len);
    for (int r = 0; r < 36; r++) {
        memcpy(q, file, len);
        for (int k = 0; k < 1 << (r % 12); k++)
            q[8 + (uint32_t)(rand() * 32768LL + rand()) % (r % 3 ? 4000 : len - 8)] = (uint8_t)rand();
        struct wordlist d;
        if (!wl_open(&d, q, r % 7 ? len : len / 2 + 1))
            continue;
        for (int k = 0; k < 4; k++) {
            char s[60], o[6][WL_LETTERS + 1];
            int m = rand() % 60;
            for (int j = 0; j < m; j++)
                s[j] = (char)(k & 1 ? 'a' + rand() % 26 : rand());
            wl_good(&d, s, m, k & 1);
            int got = wl_suggest(&d, s, m, k & 1, o, 6);
            CHECK(got >= 0 && got <= 6, "a damaged list");
            for (int j = 0; j < got; j++)
                CHECK(memchr(o[j], 0, sizeof o[j]) != NULL, "a suggestion ends");
        }
    }
    free(q);
    printf("wordlist: %d checks, %d failed\n", checks, bad);
    return bad != 0;
}
