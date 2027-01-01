/* Trophies and best scores: what is kept, in what order, and rubbish files. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "trophies.h"
int ksnprintf(char *to, size_t n, const char *f, ...) { va_list v; va_start(v, f); int k = vsnprintf(to, n, f, v); va_end(v); return k; }
static int checks, bad;
#define CHECK(c) do { checks++; if (!(c)) bad++, printf("FAIL line %d: %s\n", __LINE__, #c); } while (0)
static char a[65536], b[65536];
int main(void)
{
    CHECK(trophies_read("", 0) && !trophies_write(a, sizeof a));
    CHECK(trophy_give("Chess", 1, "Checkmate", 100) && !trophy_give("Chess", 1, "Checkmate", 200) && trophy_give("Chess", 2, "Quick", 5));
    CHECK(!trophy_give("", 1, "x", 1) && !trophy_give("Chess", -1, "x", 1) && !trophy_give("Chess", 3, "a\tb", 1) && !trophy_give("Chess", 3, "a\nb", 1));
    CHECK(!trophy_give("A name that is far too long to be a game's name", 1, "x", 1));
    int v[] = { 50, 20, 90, 20, 70, 60, 10, 95 }, place[] = { 1, 2, 1, 0, 2, 3, 0, 1 };
    for (int i = 0; i < 8; i++) CHECK(trophy_score("Night Fair", v[i], false, (uint32_t)i) == place[i]);
    CHECK(trophy_score("Nine Greens", 30, true, 1) == 1 && trophy_score("Nine Greens", 25, true, 1) == 1 && trophy_score("Nine Greens", 28, true, 1) == 2);
    CHECK(trophy_score("Night Fair", 80, false, 9) == 3);
    uint32_t n = trophies_write(a, sizeof a);
    a[n] = 0;
    CHECK(strstr(a, "score\tNight Fair\t95\t7\nscore\tNight Fair\t90\t2\nscore\tNight Fair\t80\t9\nscore\tNight Fair\t70\t4\nscore\tNight Fair\t60\t5\nscore\tNine Greens\t25\t1\nscore\tNine Greens\t28\t1\nscore\tNine Greens\t30\t1\n"));
    CHECK(trophies_read(a, n) && trophies_write(b, sizeof b) == n && !memcmp(a, b, n));
    CHECK(trophy_score("Nine Greens", 24, true, 1) == 1 && !trophy_give("Chess", 2, "Quick", 5));
    CHECK(trophies_write(b, 40) <= 40);
    /* full */
    trophies_read("", 0);
    char g[32]; int got = 0, sc = 0;
    for (int i = 0; i < 1000; i++) sprintf(g, "Game %d", i / 9), got += trophy_give(g, i % 9, "t", 1), sc += trophy_score(g, i, false, 1) > 0;
    CHECK(got == TROPHIES && sc >= SCORES);
    n = trophies_write(a, sizeof a);
    CHECK(trophies_read(a, n) && trophies_write(b, sizeof b) == n && !memcmp(a, b, n));
    /* rubbish: what survives is written and read again the same */
    srand(3);
    for (int r = 0; r < 20000; r++) {
        int k = snprintf(a, sizeof a, "trophy\tChess\t1\t77\tMate\nscore\tNine Greens\t-5\t9\nscore\tNine Greens\t7\t9\n");
        for (int m = rand() % 6; m >= 0; m--) a[rand() % k] = (char)(rand() % 3 ? "\t\n-90as"[rand() % 7] : rand());
        char *c = malloc((size_t)k); memcpy(c, a, (size_t)k);
        trophies_read(c, (uint32_t)k), free(c);
        n = trophies_write(a, sizeof a);
        if (!trophies_read(a, n) || trophies_write(b, sizeof b) != n || memcmp(a, b, n)) { CHECK(!"rubbish"); break; }
    }
    printf("trophies: %d checks, %d failed\n", checks, bad);
    return bad != 0;
}
