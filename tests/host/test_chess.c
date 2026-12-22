/* Host test of Chess's rules and player (original code).
 *
 *     test_chess                the counts of positions, mates to find, a game
 *     test_chess games N SEED   N games between random players, for
 *                               check_chess.py to compare with python-chess */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define ABS(a) ((a) < 0 ? -(a) : (a))
#include "apps/chess/engine.h"
#include "apps/chess/book.h"

static int fails;
static struct pos p;
static int dice(int n) { return rand() % n; }

static uint64_t perft(int d)
{
    move_t m[MAX_MOVES];
    int n = gen(&p, m, true);
    uint64_t k = 0;
    for (int i = 0; i < n; i++)
        if (make(&p, m[i])) {
            if (p.key != pos_key(&p)) { printf("FAIL: the key is wrong\n"); exit(1); }
            k += d > 1 ? perft(d - 1) : 1;
            unmake(&p, m[i]);
        }
    return k;
}

static uint32_t limit;
static bool enough(void) { return sr.nodes >= limit; }

static int games(int n, int seed)
{
    srand((unsigned)seed);
    static const char *const ends[] = { "going", "checkmate", "stalemate", "threefold", "fifty", "toofew" };
    for (int g = 0; g < n; g++) {
        pos_set(&p, START_FEN);
        int e;
        while ((e = outcome(&p)) == GOING && p.n < 500) {
            move_t m[MAX_MOVES];
            int k = legal(&p, m), pick = rand() % k;
            for (int i = 0; i < k && g % 2; i++)            /* half of them take what they can: shorter games */
                if (m[i] & MV_CAPTURE && rand() % 3) pick = i;
            char s[16];
            san(&p, m[pick], s);
            if (read_san(&p, s, (int)strlen(s)) != m[pick]) { printf("FAIL: %s read back wrong\n", s); return 1; }
            printf("%d:%s ", k, s);
            make(&p, m[pick]);
        }
        printf("%s\n", ends[e]);
    }
    return 0;
}

int main(int argc, char **argv)
{
    chess_init();
    if (argc > 3) return games(atoi(argv[2]), atoi(argv[3]));
    static const struct { const char *fen; int d; uint64_t n; } count[] = {
        { START_FEN, 4, 197281 },
        { "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 3, 97862 },
        { "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 5, 674624 },
        { "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", 4, 422333 },
        { "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", 3, 62379 },
        { "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10", 3, 89890 },
    };
    for (unsigned i = 0; i < sizeof count / sizeof count[0]; i++) {
        pos_set(&p, count[i].fen);
        uint64_t n = perft(count[i].d);
        if (n != count[i].n) { printf("FAIL position %u: %llu, not %llu\n", i, (unsigned long long)n, (unsigned long long)count[i].n); fails++; }
    }
    /* the best move is not in doubt in these */
    static const struct { const char *fen, *best; } find[] = {
        { "6k1/5ppp/8/8/8/8/5PPP/3R2K1 w - - 0 1", "Rd8#" },
        { "r1bqkb1r/pppp1ppp/2n2n2/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR w KQkq - 4 4", "Qxf7#" },
        { "kbK5/pp6/1P6/8/8/8/8/R7 w - - 0 1", "Rxa7" },                         /* (Ra6 mates in two as well) */
        { "2rr3k/pp3pp1/1nnqbN1p/3pN3/2pP4/2P3Q1/PPB4P/R4RK1 w - - 0 1", "Qg6" },
        { "8/8/8/8/8/6k1/4q3/7K b - - 0 1", "Qe1#" },
        { "4k3/8/8/3q4/8/2N5/8/4K3 w - - 0 1", "Nxd5" },
        { "8/P7/8/8/8/8/2k5/7K w - - 0 1", "a8=Q" },
    };
    for (unsigned i = 0; i < sizeof find / sizeof find[0]; i++) {
        pos_set(&p, find[i].fen);
        limit = 400000;
        char s[16] = "-";
        move_t m = think(&p, 12, enough);
        if (m) san(&p, m, s);
        bool mate = sr.score > MATE - 200;
        if (strcmp(s, find[i].best) && !(strchr(find[i].best, '#') && mate && strchr(s, '#')) && !(i == 2 && mate)) {
            printf("FAIL: %s, not %s in %s (score %d)\n", s, find[i].best, find[i].fen, sr.score);
            fails++;
        }
    }
    static const struct { const char *fen; int end; } ends[] = {
        { "7k/5Q2/6K1/8/8/8/8/8 b - - 0 1", STALEMATE }, { "8/8/8/8/8/6k1/8/6K1 w - - 0 1", TOO_FEW },
        { "8/8/8/8/8/6k1/8/5BK1 w - - 0 1", TOO_FEW }, { "8/8/8/8/8/6k1/8/4RBK1 w - - 100 90", FIFTY },
        { "R6k/6pp/8/8/8/8/8/6K1 b - - 0 1", CHECKMATE }, { START_FEN, GOING },
    };
    for (unsigned i = 0; i < sizeof ends / sizeof ends[0]; i++) {
        pos_set(&p, ends[i].fen);
        if (outcome(&p) != ends[i].end) { printf("FAIL: the end of %s\n", ends[i].fen); fails++; }
    }
    /* every book line is all legal moves, and finds itself */
    for (unsigned i = 0; i < sizeof book / sizeof book[0]; i++) {
        pos_set(&p, START_FEN);
        move_t g[64];
        int n = 0;
        for (const char *s = book[i]; *s; s += s[4] ? 5 : 4) {
            if (!book_move(&p, g, n, dice)) { printf("FAIL: book line %u isn't found at %d\n", i, n); fails++; }
            move_t m = square_move(&p, s);
            if (!m || !make(&p, m)) { printf("FAIL: book line %u: %.4s\n", i, s); fails++; break; }
            g[n++] = m;
        }
    }
    /* harder players beat easier ones: 4 games each, sides changing */
    static const struct { int depth, noise; uint32_t nodes; } level[] = { { 1, 150, 0 }, { 3, 25, 0 }, { 30, 0, 12000 } };
    for (int k = 0; k < 2; k++) {
        int won = 0, drawn = 0;
        for (int g = 0; g < 4; g++) {
            srand((unsigned)(g + 7 * k));
            pos_set(&p, START_FEN);
            move_t game[MAX_GAME];
            int e;
            while ((e = outcome(&p)) == GOING && p.n < 200) {
                int who = (p.side != 0) == (g & 1) ? k + 1 : k;     /* the stronger is White in even games */
                move_t m = book_move(&p, game, p.n, dice);
                limit = level[who].nodes;
                if (!m) m = level[who].noise ? think_badly(&p, level[who].depth, level[who].noise, dice, NULL) : think(&p, 30, enough);
                game[p.n] = m;
                if (!m || !make(&p, m)) { printf("FAIL: an illegal move\n"); fails++; break; }
            }
            if (e == CHECKMATE) won += ((p.side == 0) != 0) == (g & 1);
            else drawn++;
        }
        printf("chess: level %d against %d: won %d, drew %d of 4\n", k + 1, k, won, drawn);
        if (won * 2 + drawn < 5) { printf("FAIL: that is not harder\n"); fails++; }
    }
    pos_set(&p, "r1bq1rk1/pp2bppp/2n1pn2/3p4/2PP4/2N1PN2/PP3PPP/R1BQKB1R w KQ - 0 8");
    limit = 1000000;
    clock_t t = clock();
    think(&p, 40, enough);
    printf("chess: depth %d in 1000000 positions, %.2f s\n", sr.depth, (double)(clock() - t) / CLOCKS_PER_SEC);
    printf("chess: %s\n", fails ? "FAILED" : "all passed");
    return fails != 0;
}
