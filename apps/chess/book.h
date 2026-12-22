#pragma once
/* The first moves of well-known openings, so that games differ (0.87).
 * A move is from square, to square. */
static const char *const book[] = {
    "e2e4 e7e5 g1f3 b8c6 f1b5 a7a6 b5a4 g8f6 e1g1 f8e7 f1e1 b7b5 a4b3 d7d6 c2c3 e8g8",     /* Ruy Lopez */
    "e2e4 e7e5 g1f3 b8c6 f1b5 g8f6 e1g1 f6e4 d2d4 e4d6 b5c6 d7c6 d4e5 d6f5",
    "e2e4 e7e5 g1f3 b8c6 f1c4 f8c5 c2c3 g8f6 d2d3 d7d6 e1g1 e8g8",                         /* Italian */
    "e2e4 e7e5 g1f3 b8c6 f1c4 g8f6 d2d3 f8e7 e1g1 e8g8 f1e1 d7d6",
    "e2e4 e7e5 g1f3 b8c6 d2d4 e5d4 f3d4 g8f6 d4c6 b7c6 e4e5 d8e7",                         /* Scotch */
    "e2e4 e7e5 g1f3 g8f6 f3e5 d7d6 e5f3 f6e4 d2d4 d6d5 f1d3 f8d6",                         /* Petrov */
    "e2e4 e7e5 b1c3 g8f6 f1c4 b8c6 d2d3 f8b4",                                             /* Vienna */
    "e2e4 e7e5 f2f4 e5f4 g1f3 g7g5 h2h4 g5g4 f3e5 g8f6",                                   /* King's Gambit */
    "e2e4 c7c5 g1f3 d7d6 d2d4 c5d4 f3d4 g8f6 b1c3 a7a6 c1e3 e7e5 d4b3 f8e7",               /* Sicilian */
    "e2e4 c7c5 g1f3 b8c6 d2d4 c5d4 f3d4 g8f6 b1c3 e7e5 d4b5 d7d6",
    "e2e4 c7c5 g1f3 e7e6 d2d4 c5d4 f3d4 b8c6 b1c3 d8c7",
    "e2e4 c7c5 c2c3 g8f6 e4e5 f6d5 d2d4 c5d4 g1f3 b8c6",
    "e2e4 e7e6 d2d4 d7d5 b1c3 g8f6 c1g5 f8e7 e4e5 f6d7 g5e7 d8e7",                         /* French */
    "e2e4 e7e6 d2d4 d7d5 e4e5 c7c5 c2c3 b8c6 g1f3 d8b6",
    "e2e4 c7c6 d2d4 d7d5 b1c3 d5e4 c3e4 c8f5 e4g3 f5g6 h2h4 h7h6",                         /* Caro-Kann */
    "e2e4 c7c6 d2d4 d7d5 e4e5 c8f5 g1f3 e7e6 f1e2 c6c5",
    "e2e4 d7d5 e4d5 d8d5 b1c3 d5a5 d2d4 g8f6 g1f3 c8f5",                                   /* Scandinavian */
    "e2e4 d7d6 d2d4 g8f6 b1c3 g7g6 g1f3 f8g7 f1e2 e8g8",                                   /* Pirc */
    "d2d4 d7d5 c2c4 e7e6 b1c3 g8f6 c1g5 f8e7 e2e3 e8g8 g1f3 h7h6",                         /* Queen's Gambit */
    "d2d4 d7d5 c2c4 c7c6 g1f3 g8f6 b1c3 d5c4 a2a4 c8f5 e2e3 e7e6",                         /* Slav */
    "d2d4 d7d5 c2c4 d5c4 g1f3 g8f6 e2e3 e7e6 f1c4 c7c5 e1g1 a7a6",
    "d2d4 d7d5 g1f3 g8f6 c1f4 e7e6 e2e3 f8d6 f4g3 e8g8 f1d3 c7c5",                         /* London */
    "d2d4 g8f6 c2c4 e7e6 b1c3 f8b4 e2e3 e8g8 f1d3 d7d5 g1f3 c7c5 e1g1",                    /* Nimzo-Indian */
    "d2d4 g8f6 c2c4 e7e6 g1f3 b7b6 g2g3 c8b7 f1g2 f8e7 e1g1 e8g8",                         /* Queen's Indian */
    "d2d4 g8f6 c2c4 g7g6 b1c3 f8g7 e2e4 d7d6 g1f3 e8g8 f1e2 e7e5 e1g1 b8c6",               /* King's Indian */
    "d2d4 g8f6 c2c4 g7g6 b1c3 d7d5 c4d5 f6d5 e2e4 d5c3 b2c3 f8g7",                         /* Gruenfeld */
    "d2d4 f7f5 g2g3 g8f6 f1g2 e7e6 g1f3 f8e7 e1g1 e8g8",                                   /* Dutch */
    "c2c4 e7e5 b1c3 g8f6 g1f3 b8c6 g2g3 d7d5 c4d5 f6d5",                                   /* English */
    "c2c4 c7c5 g1f3 g8f6 b1c3 b8c6 g2g3 g7g6 f1g2 f8g7",
    "g1f3 d7d5 g2g3 g8f6 f1g2 e7e6 e1g1 f8e7 d2d3 e8g8",                                   /* Reti */
};

static move_t square_move(struct pos *p, const char *s)
{
    int from = (s[1] - '1') * 16 + s[0] - 'a', to = (s[3] - '1') * 16 + s[2] - 'a';
    move_t m[MAX_MOVES];
    int n = legal(p, m);
    for (int i = 0; i < n; i++)
        if (FROM(m[i]) == from && TO(m[i]) == to)
            return m[i];
    return 0;
}

/* A book move for the game so far (from the usual start), or 0. */
static move_t book_move(struct pos *p, const move_t *game, int n, int (*dice)(int))
{
    move_t best = 0;
    int k = 0;
    for (unsigned i = 0; i < sizeof book / sizeof book[0]; i++) {
        const char *s = book[i];
        int j = 0;
        for (; j < n && *s; j++, s += s[4] ? 5 : 4)
            if ((s[1] - '1') * 16 + s[0] - 'a' != FROM(game[j]) || (s[3] - '1') * 16 + s[2] - 'a' != TO(game[j]))
                break;
        if (j < n || !*s)
            continue;
        move_t m = square_move(p, s);
        if (m && !dice(++k))
            best = m;
    }
    return best;
}
