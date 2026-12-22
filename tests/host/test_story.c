/* Lost Cluster from beginning to end, by several roads; then a great many
 * nonsense commands. It must always say something, never break, and be
 * possible to finish from anywhere. -v prints the walkthrough. */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static char out[20000];
static int nout;
static bool loud;
static void st_say(const char *t);
#include "apps/lostcluster/story.h"
static void st_say(const char *t)
{
    if (loud)
        printf("%s\n", t);
    nout += snprintf(out + nout, sizeof out - (size_t)nout > 1 ? sizeof out - (size_t)nout : 1, "%s\n", t);
    if (nout > (int)sizeof out - 2000)
        nout = 0;
}
static int bad;
static void cmd(const char *c)
{
    nout = 0;
    out[0] = 0;
    if (loud)
        printf("\n> %s\n", c);
    st_command(c);
    if (!out[0] && ++bad < 9)
        printf("  \"%s\" was met with silence\n", c);
}
static void run(const char *const *c) { while (*c) cmd(*c++); }
static void expect(const char *c, const char *want)
{
    cmd(c);
    if (!strstr(out, want) && ++bad)
        printf("  \"%s\" said %s  and not \"%s\"\n", c, out, want);
}

static const char *const road[] = { "read note", "take the note", "e", "search the papers", "w", "w", "x crumbs", "take e", "n", "talk to beep", "take battery", "s", "e", "d", "ask miss index about the letter",
    "x librarian", "read the ledger", "e", "give the e to old serif", "w", "w", "put battery on shelf", "copy", "take all", "take battery", "take copy", "e", "s", "show pass to guard", "s", "d", "take tile", "read words",
    "u", "w", "talk to virus", "ask virus about the letter", "open the jar", "e", "n", "n", "n", "put tile in gap", "n", "take page", "s", "s", "u", "u", "put the battery in the clock", "d", "w", "n",
    "give copy to beep", "s", "e", "wait", "z", "wait", "x stars", "take page", "blow whistle", "d", "s", "s", "w", "give the pieces to the virus", "e", "n", "n", "x drawers", "accuse miss index", "u", "s", NULL };

int main(int argc, char **argv)
{
    loud = argc > 1 && !strcmp(argv[1], "-v");
    st_start();
    run(road);
    expect("give the letter to the spooler", "THE END");
    if ((st.score != ST_MOST || !st.won) && ++bad)
        printf("  it ended with %d points\n", st.score);
    int sum = 0;
    for (int i = 0; i < NPOINTS; i++)
        sum += st_points[i];
    if (sum != ST_MOST && ++bad)
        printf("  the points come to %d\n", sum);
    printf("  the walkthrough: %d moves, %d points\n", st.moves, st.score);
    loud = false;
    /* other ways of saying things */
    st_start();
    expect("go north", "no way");
    expect("GO DOWN THE STAIR!", "Filing Hall");
    expect("accuse miss index", "Bring me the letter whole");
    expect("ask about ink", "One gets ink");
    expect("ask index about the purge", "I do");
    expect("s", "The Gate");
    expect("s", "Pass?");
    expect("please", "in writing");
    expect("undo", "The Gate");
    expect("undo", "nothing to take back");
    expect("frobnicate the gate", "not one of your instructions");
    expect("take unicorn", "don't know");
    expect("take battery", "can't see");
    expect("go to the hall", "Filing Hall");
    expect("climb up", "Desktop");
    expect("pet the hedgehog", "stroke");
    expect("go to the bin", "In the Bin");
    expect("w", "Desktop");
    expect("wait", "seven minutes past three");
    expect("w", "Terraces");
    expect("pick up the key", "click");
    expect("drop it", "Dropped");
    expect("take it", "click");
    expect("i", "a loose letter E");
    /* the clock can be started and robbed */
    run((const char *const[]){ "n", "take battery", "s", "e", "u", "use battery", NULL });
    if (!st.clock && ++bad)
        printf("  the battery did not start the clock\n");
    expect("take the battery from the clock", "stops");
    expect("put it in the clock", "TICK");
    expect("take battery", "stops");
    expect("give battery to clock", "Nothing comes");
    /* wander about at random; then see that the road's end can still be reached by the hints' order */
    static const char *const v[] = { "take", "drop", "x", "give", "put", "open", "talk to", "ask", "accuse", "copy", "blow", "wait", "n", "s", "e", "w", "u", "d", "undo", "use", "read", "go", "" };
    srand(5);
    long said = 0;
    for (int g = 0; g < 400; g++) {
        st_start();
        for (int i = 0; i < 400; i++) {
            char line[200] = "";
            int n = 0;
            n += snprintf(line + n, sizeof line - (size_t)n, "%s ", v[rand() % (int)(sizeof v / sizeof v[0])]);
            for (int k = rand() % 3; k > 0; k--) {
                const char *p = st_obj[rand() % NOBJS].words + 1;
                int len = (int)strcspn(p, " ");
                n += snprintf(line + n, sizeof line - (size_t)n, "%.*s %s ", len, p, k == 2 ? (rand() % 2 ? "to" : rand() % 2 ? "in" : "about") : "");
            }
            if (rand() % 40 == 0)
                for (int k = 0; k < 60; k++)
                    line[k] = (char)(1 + rand() % 255), line[k + 1] = 0;
            cmd(line);
            said++;
            if ((st.room < 0 || st.room >= NROOMS || st.score > ST_MOST) && ++bad)
                return printf("  \"%s\" broke the world\n", line), 1;
            if (st.over)
                break;
        }
        /* nothing needed may ever be lost */
        bool page1 = !(st.done >> P_PAGE1 & 1) || st.at[O_PAGE1] != R_GONE || (st.done >> P_JOIN & 1);
        bool page3 = !(st.done >> P_PAGE3 & 1) || st.at[O_PAGE3] != R_GONE || (st.done >> P_JOIN & 1);
        bool tile = st.at[O_TILE] != R_GONE || (st.done >> P_TILE & 1);
        bool power = st.clock || st.at[O_BATTERY] != R_GONE || st.at[O_COPY] != R_GONE;
        bool pass = st.at[O_KEYCAP] != R_GONE || st.at[O_PASS] != R_GONE;
        if (!(page1 && page3 && tile && power && pass) && ++bad < 9)
            printf("  game %d can't be finished: %d %d %d %d %d (clock %d, copied %d)\n", g, page1, page3, tile, power, pass, st.clock, st.done >> P_COPY & 1);
    }
    if (bad)
        printf("story: %d FAILED\n", bad);
    else
        printf("story: it can be finished, and %ld odd commands did no harm\n", said);
    return bad != 0;
}
