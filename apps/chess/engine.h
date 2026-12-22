#pragma once
/*
 * Chess: the rules and the player (0.87; original code; docs/CHESS.md).
 * Nothing here draws or waits, so tests/host/test_chess.c runs it too.
 *
 * The board is 16 x 8 ("0x88"): square = rank * 16 + file, and a square is
 * off the board when square & 0x88. A piece is 1 to 6 (pawn, knight,
 * bishop, rook, queen, king), plus 8 for Black.
 */
enum { EMPTY, PAWN, KNIGHT, BISHOP, ROOK, QUEEN, KING, BLACK = 8 };
enum { SQ_A1 = 0, SQ_E1 = 4, SQ_H1 = 7, SQ_A8 = 112, SQ_E8 = 116, SQ_H8 = 119 };
enum { WK = 1, WQ = 2, BK = 4, BQ = 8 };        /* may still castle */
typedef uint32_t move_t;                        /* from, to << 7, new piece << 14, kind << 17 */
enum { MV_EP = 1 << 17, MV_CASTLE = 1 << 18, MV_DOUBLE = 1 << 19, MV_CAPTURE = 1 << 20 };
#define FROM(m) ((int)((m) & 127))
#define TO(m) ((int)((m) >> 7 & 127))
#define PROMO(m) ((int)((m) >> 14 & 7))

enum { MAX_MOVES = 256, MAX_PLY = 64, MAX_GAME = 1024, MATE = 30000 };

struct undo_info { uint64_t key; uint8_t taken, castle, half; int8_t ep; };
struct pos {
    uint8_t b[128];
    int side;                           /* 0 White, 8 Black */
    int castle, ep, half;               /* ep: the square passed over, or -1 */
    int king[2];
    uint64_t key;
    int n;                              /* moves made: hist[0 .. n - 1] */
    struct undo_info hist[MAX_GAME + MAX_PLY * 2];
};

static uint64_t zob[16][128], zob_side, zob_castle[16], zob_ep[8];
static int8_t mg_sq[7][128], eg_sq[7][128];     /* where a white piece likes to be */
static const int mg_val[7] = { 0, 86, 325, 340, 485, 980, 0 }, eg_val[7] = { 0, 108, 300, 318, 540, 960, 0 };

static const int8_t step_n[8] = { 33, 31, 18, 14, -33, -31, -18, -14 };
static const int8_t step_k[8] = { 16, 1, -16, -1, 17, 15, -17, -15 };   /* rook ways, then bishop ways */

static void chess_init(void)
{
    uint64_t s = 0x9e3779b97f4a7c15ull;
#define NEXT (s ^= s << 13, s ^= s >> 7, s ^= s << 17)
    for (int p = 0; p < 16; p++)
        for (int q = 0; q < 128; q++)
            zob[p][q] = NEXT;
    zob_side = NEXT;
    for (int i = 0; i < 16; i++)
        zob_castle[i] = NEXT;
    for (int i = 0; i < 8; i++)
        zob_ep[i] = NEXT;
#undef NEXT
    for (int q = 0; q < 128; q++) {
        if (q & 0x88)
            continue;
        int f = q & 7, r = q >> 4;
        int cf = f < 4 ? f : 7 - f, cr = r < 4 ? r : 7 - r;     /* 0 at the edge to 3 in the middle */
        int c = cf + cr;
        mg_sq[PAWN][q] = (int8_t)(cf == 3 ? (r == 3 ? 24 : r == 2 ? 10 : r == 4 ? 28 : r == 1 ? -18 : 0) + (r > 4 ? r * 6 : 0)
                                          : r * r - (r == 1 ? 0 : 4) + (cf == 2 && r == 3 ? 6 : 0));
        eg_sq[PAWN][q] = (int8_t)(r * r * 2 - 4);
        mg_sq[KNIGHT][q] = (int8_t)(c * 11 - 38 - (r == 0 ? 8 : 0) + (r == 4 || r == 5 ? 8 : 0));
        eg_sq[KNIGHT][q] = (int8_t)(c * 9 - 32);
        mg_sq[BISHOP][q] = (int8_t)(c * 5 - 14 - (r == 0 ? 10 : 0) + (r == 1 && cf == 1 ? 14 : 0));
        eg_sq[BISHOP][q] = (int8_t)(c * 4 - 12);
        mg_sq[ROOK][q] = (int8_t)(cf * 3 - 5 + (r == 6 ? 18 : 0) - (r == 0 && cf == 0 ? 4 : 0));
        eg_sq[ROOK][q] = (int8_t)(r == 6 ? 10 : 0);
        mg_sq[QUEEN][q] = (int8_t)(c * 2 - 5 - (r == 0 ? 3 : 0) - (r > 3 ? 4 : 0));
        eg_sq[QUEEN][q] = (int8_t)(c * 6 - 18);
        mg_sq[KING][q] = (int8_t)(r > 1 ? -50 : r == 1 ? -28 : f == 6 || f == 1 ? 30 : f == 2 ? 16 : f == 7 || f == 0 ? 20 : -8);
        eg_sq[KING][q] = (int8_t)(c * 11 - 34);
    }
}

static int pos_find_king(const struct pos *p, int side)
{
    for (int q = 0; q < 120; q++)
        if (!(q & 0x88) && p->b[q] == (KING | side))
            return q;
    return 0;
}

static uint64_t pos_key(const struct pos *p)
{
    uint64_t k = p->side ? zob_side : 0;
    for (int q = 0; q < 120; q++)
        if (!(q & 0x88) && p->b[q])
            k ^= zob[p->b[q]][q];
    return k ^ zob_castle[p->castle] ^ (p->ep >= 0 ? zob_ep[p->ep & 7] : 0);
}

/* A position in Forsyth-Edwards Notation. false: it isn't one. */
static bool pos_set(struct pos *p, const char *s)
{
    static const char letters[] = " PNBRQK";
    memset(p, 0, sizeof *p);
    int r = 7, f = 0;
    for (; *s && *s != ' '; s++) {
        if (*s == '/') {
            r--;
            f = 0;
        } else if (*s >= '1' && *s <= '8') {
            f += *s - '0';
        } else {
            char up = *s >= 'a' ? (char)(*s - 32) : *s;
            int k = 1;
            while (k < 7 && letters[k] != up)
                k++;
            if (k == 7 || r < 0 || f > 7)
                return false;
            p->b[r * 16 + f++] = (uint8_t)(k | (*s >= 'a' ? BLACK : 0));
        }
    }
    if (*s++ != ' ' || !*s)
        return false;
    p->side = *s++ == 'b' ? BLACK : 0;
    for (; *s == ' '; s++) { }
    for (; *s && *s != ' '; s++)
        p->castle |= *s == 'K' ? WK : *s == 'Q' ? WQ : *s == 'k' ? BK : *s == 'q' ? BQ : 0;
    for (; *s == ' '; s++) { }
    p->ep = *s >= 'a' && *s <= 'h' && s[1] ? (s[1] - '1') * 16 + *s - 'a' : -1;
    while (*s && *s != ' ')
        s++;
    for (; *s == ' '; s++) { }
    for (; *s >= '0' && *s <= '9'; s++)
        p->half = MIN(p->half * 10 + *s - '0', 200);
    p->king[0] = pos_find_king(p, 0);
    p->king[1] = pos_find_king(p, BLACK);
    if (p->b[p->king[0]] != KING || p->b[p->king[1]] != (KING | BLACK))
        return false;
    p->key = pos_key(p);
    return true;
}
#define START_FEN "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"

/* Can `by` (0 or BLACK) take on square q? */
static bool attacked(const struct pos *p, int q, int by)
{
    int d = by ? 16 : -16;              /* from q back to its pawns */
    for (int i = -1; i <= 1; i += 2) {
        int s = q + d + i;
        if (!(s & 0x88) && p->b[s] == (PAWN | by))
            return true;
    }
    for (int i = 0; i < 8; i++) {
        int s = q + step_n[i];
        if (!(s & 0x88) && p->b[s] == (KNIGHT | by))
            return true;
    }
    for (int i = 0; i < 8; i++) {
        int st = step_k[i], s = q + st;
        if (!(s & 0x88) && p->b[s] == (KING | by))
            return true;
        while (!(s & 0x88) && !p->b[s])
            s += st;
        if (!(s & 0x88) && (p->b[s] == (QUEEN | by) || p->b[s] == ((i < 4 ? ROOK : BISHOP) | by)))
            return true;
    }
    return false;
}
static bool in_check(const struct pos *p) { return attacked(p, p->king[p->side >> 3], p->side ^ BLACK); }

static int add_pawn(move_t *m, int n, int from, int to, uint32_t kind, bool all)
{
    if ((to >> 4) % 7) {
        m[n++] = (move_t)from | (move_t)to << 7 | kind;
        return n;
    }
    for (int k = QUEEN; k >= (all ? KNIGHT : QUEEN); k--)
        m[n++] = (move_t)from | (move_t)to << 7 | (move_t)k << 14 | kind;
    return n;
}

/* Moves that may leave the king in check; `quiet` false: captures and
 * queens only. */
static int gen(const struct pos *p, move_t *m, bool quiet)
{
    int n = 0, side = p->side, fwd = side ? -16 : 16;
    for (int q = 0; q < 120; q++) {
        if (q & 8) {
            q += 7;
            continue;
        }
        int c = p->b[q];
        if (!c || (c & 8) != side)
            continue;
        int k = c & 7;
        if (k == PAWN) {
            int t = q + fwd;
            if (!p->b[t] && (quiet || !((t >> 4) % 7))) {
                n = add_pawn(m, n, q, t, 0, quiet);
                if (quiet && q >> 4 == (side ? 6 : 1) && !p->b[t + fwd])
                    m[n++] = (move_t)q | (move_t)(t + fwd) << 7 | MV_DOUBLE;
            }
            for (int i = -1; i <= 1; i += 2) {
                int s = t + i;
                if (s & 0x88)
                    continue;
                if (p->b[s] && (p->b[s] & 8) != side)
                    n = add_pawn(m, n, q, s, MV_CAPTURE, quiet);
                else if (s == p->ep)
                    m[n++] = (move_t)q | (move_t)s << 7 | MV_EP | MV_CAPTURE;
            }
            continue;
        }
        const int8_t *st = k == KNIGHT ? step_n : step_k;
        int from = k == BISHOP ? 4 : 0, to = k == ROOK ? 4 : 8;
        for (int i = from; i < to; i++)
            for (int s = q + st[i]; !(s & 0x88); s += st[i]) {
                int x = p->b[s];
                if (x) {
                    if ((x & 8) != side)
                        m[n++] = (move_t)q | (move_t)s << 7 | MV_CAPTURE;
                    break;
                }
                if (quiet)
                    m[n++] = (move_t)q | (move_t)s << 7;
                if (k == KNIGHT || k == KING)
                    break;
            }
        if (k == KING && quiet) {
            int home = side ? SQ_E8 : SQ_E1, rights = side ? p->castle >> 2 : p->castle, foe = side ^ BLACK;
            if (q != home || !(rights & 3) || attacked(p, q, foe))
                continue;
            if (rights & WK && !p->b[q + 1] && !p->b[q + 2] && !attacked(p, q + 1, foe))
                m[n++] = (move_t)q | (move_t)(q + 2) << 7 | MV_CASTLE;
            if (rights & WQ && !p->b[q - 1] && !p->b[q - 2] && !p->b[q - 3] && !attacked(p, q - 1, foe))
                m[n++] = (move_t)q | (move_t)(q - 2) << 7 | MV_CASTLE;
        }
    }
    return n;
}

static void put_piece(struct pos *p, int q, int c)
{
    p->key ^= zob[p->b[q]][q] * (p->b[q] != 0) ^ zob[c][q] * (c != 0);
    p->b[q] = (uint8_t)c;
}

static void unmake(struct pos *p, move_t m)
{
    const struct undo_info *u = &p->hist[--p->n];
    int from = FROM(m), to = TO(m);
    p->side ^= BLACK;
    int c = PROMO(m) ? PAWN | p->side : p->b[to];
    p->b[from] = (uint8_t)c;
    p->b[to] = m & MV_EP ? 0 : u->taken;
    if (m & MV_EP)
        p->b[p->side ? to + 16 : to - 16] = u->taken;
    if ((c & 7) == KING)
        p->king[p->side >> 3] = from;
    if (m & MV_CASTLE) {
        int rf = to > from ? to + 1 : to - 2, rt = to > from ? to - 1 : to + 1;
        p->b[rf] = p->b[rt];
        p->b[rt] = 0;
    }
    p->castle = u->castle;
    p->ep = u->ep;
    p->half = u->half;
    p->key = u->key;
}

static int castle_lost(int q)
{
    return q == SQ_E1 ? WK | WQ : q == SQ_H1 ? WK : q == SQ_A1 ? WQ : q == SQ_E8 ? BK | BQ : q == SQ_H8 ? BK : q == SQ_A8 ? BQ : 0;
}

/* Make a move; false (and it is taken back) if it leaves the king in check. */
static bool make(struct pos *p, move_t m)
{
    int from = FROM(m), to = TO(m), side = p->side, c = p->b[from];
    int cap = m & MV_EP ? (side ? to + 16 : to - 16) : to;
    p->hist[p->n++] = (struct undo_info){ p->key, p->b[cap], (uint8_t)p->castle, (uint8_t)MIN(p->half, 255), (int8_t)p->ep };
    p->half = (c & 7) == PAWN || p->b[cap] ? 0 : p->half + 1;
    if (p->ep >= 0)
        p->key ^= zob_ep[p->ep & 7];
    p->ep = -1;
    if (m & MV_EP)
        put_piece(p, cap, 0);
    put_piece(p, from, 0);
    put_piece(p, to, PROMO(m) ? PROMO(m) | side : c);
    if ((c & 7) == KING)
        p->king[side >> 3] = to;
    if (m & MV_CASTLE) {
        int rf = to > from ? to + 1 : to - 2, rt = to > from ? to - 1 : to + 1;
        put_piece(p, rt, p->b[rf]);
        put_piece(p, rf, 0);
    }
    if (m & MV_DOUBLE) {                /* only when it can be taken: so that repeated positions match */
        int foe = PAWN | (side ^ BLACK);
        if ((!((to + 1) & 0x88) && p->b[to + 1] == foe) || (!((to - 1) & 0x88) && p->b[to - 1] == foe)) {
            p->ep = (from + to) / 2;
            p->key ^= zob_ep[p->ep & 7];
        }
    }
    int lost = castle_lost(from) | castle_lost(to);
    if (p->castle & lost) {
        p->key ^= zob_castle[p->castle];
        p->castle &= ~lost;
        p->key ^= zob_castle[p->castle];
    }
    p->side ^= BLACK;
    p->key ^= zob_side;
    if (attacked(p, p->king[side >> 3], side ^ BLACK)) {
        unmake(p, m);
        return false;
    }
    return true;
}

static int legal(struct pos *p, move_t *m)
{
    int n = gen(p, m, true), k = 0;
    for (int i = 0; i < n; i++)
        if (make(p, m[i])) {
            unmake(p, m[i]);
            m[k++] = m[i];
        }
    return k;
}

/* ---- how a game ends ---- */
enum { GOING, CHECKMATE, STALEMATE, THREEFOLD, FIFTY, TOO_FEW };

static int times_seen(const struct pos *p)      /* this position, earlier in the game */
{
    int k = 0;
    for (int i = p->n - 2; i >= 0 && i >= p->n - p->half; i -= 2)
        k += p->hist[i].key == p->key;
    return k;
}

static bool too_few(const struct pos *p)        /* nobody could ever mate */
{
    int minor = 0, light = 0, dark = 0, knights = 0;
    for (int q = 0; q < 120; q++) {
        if (q & 0x88 || !p->b[q])
            continue;
        int k = p->b[q] & 7;
        if (k == PAWN || k == ROOK || k == QUEEN)
            return false;
        if (k == KING)
            continue;
        minor++;
        knights += k == KNIGHT;
        if (k == BISHOP)
            *((q + (q >> 4)) & 1 ? &light : &dark) += 1;
    }
    return minor <= 1 || (!knights && (!light || !dark));
}

static int outcome(struct pos *p)
{
    move_t m[MAX_MOVES];
    if (!legal(p, m))
        return in_check(p) ? CHECKMATE : STALEMATE;
    return too_few(p) ? TOO_FEW : p->half >= 100 ? FIFTY : times_seen(p) >= 2 ? THREEFOLD : GOING;
}

/* ---- writing moves ("Nbxd7+") ---- */
static void san(struct pos *p, move_t m, char *out)
{
    static const char letters[] = "  NBRQK";
    int from = FROM(m), to = TO(m), k = p->b[from] & 7, n = 0;
    if (m & MV_CASTLE) {
        for (const char *s = to > from ? "O-O" : "O-O-O"; *s; s++)
            out[n++] = *s;
    } else {
        if (k == PAWN) {
            if (m & MV_CAPTURE)
                out[n++] = (char)('a' + (from & 7));
        } else {
            out[n++] = letters[k];
            move_t l[MAX_MOVES];
            int nl = legal(p, l);
            bool other = false, file = false, rank = false;
            for (int i = 0; i < nl; i++)
                if (TO(l[i]) == to && FROM(l[i]) != from && (p->b[FROM(l[i])] & 7) == k) {
                    other = true;
                    file |= (FROM(l[i]) & 7) == (from & 7);
                    rank |= FROM(l[i]) >> 4 == from >> 4;
                }
            if (other && (!file || rank))
                out[n++] = (char)('a' + (from & 7));
            if (file)
                out[n++] = (char)('1' + (from >> 4));
        }
        if (m & MV_CAPTURE)
            out[n++] = 'x';
        out[n++] = (char)('a' + (to & 7));
        out[n++] = (char)('1' + (to >> 4));
        if (PROMO(m)) {
            out[n++] = '=';
            out[n++] = letters[PROMO(m)];
        }
    }
    if (make(p, m)) {
        if (in_check(p)) {
            move_t l[MAX_MOVES];
            out[n++] = legal(p, l) ? '+' : '#';
        }
        unmake(p, m);
    }
    out[n] = 0;
}

/* The move written so (checks and decorations may be missing), or 0. */
static move_t read_san(struct pos *p, const char *s, int len)
{
    char a[16], b[16];
    int n = 0;
    for (int i = 0; i < len && n < 15; i++)
        if (s[i] != '+' && s[i] != '#' && s[i] != '!' && s[i] != '?')
            a[n++] = s[i] == '0' ? 'O' : s[i];
    a[n] = 0;
    move_t m[MAX_MOVES];
    int k = legal(p, m);
    for (int i = 0; i < k; i++) {
        san(p, m[i], b);
        int l = (int)strlen(b);
        while (l && (b[l - 1] == '+' || b[l - 1] == '#'))
            b[--l] = 0;
        if (!strcmp(a, b))
            return m[i];
    }
    return 0;
}

/* ---- judging a position, from the side to move ---- */
static int evaluate(const struct pos *p)
{
    int mg[2] = { 0, 0 }, eg[2] = { 0, 0 }, phase = 0, bishops[2] = { 0, 0 };
    uint8_t file[2][10] = { { 0 } }, most[2][10], least[2][10];     /* pawns on each file (1 to 8), from their own side */
    memset(most, 0, sizeof most);
    memset(least, 7, sizeof least);
    for (int q = 0; q < 120; q++)
        if (!(q & 0x88) && (p->b[q] & 7) == PAWN) {
            int s = p->b[q] >> 3, f = (q & 7) + 1, r = s ? 7 - (q >> 4) : q >> 4;
            file[s][f]++;
            most[s][f] = (uint8_t)MAX(most[s][f], r);
            least[s][f] = (uint8_t)MIN(least[s][f], r);
        }
    for (int q = 0; q < 120; q++) {
        if (q & 8) {
            q += 7;
            continue;
        }
        int c = p->b[q];
        if (!c)
            continue;
        int s = c >> 3, k = c & 7, at = s ? q ^ 0x70 : q, f = (q & 7) + 1, r = at >> 4;
        int m = mg_val[k] + mg_sq[k][at], e = eg_val[k] + eg_sq[k][at];
        if (k == PAWN) {
            if (file[s][f] > 1)
                m -= 9, e -= 16;
            if (!file[s][f - 1] && !file[s][f + 1])
                m -= 12, e -= 10;
            else if ((file[s][f - 1] && least[s][f - 1] < r) || (file[s][f + 1] && least[s][f + 1] < r))
                m += 5, e += 4;
            bool passed = true;                 /* no enemy pawn ahead on this file or the next */
            for (int i = f - 1; i <= f + 1; i++)
                if (file[!s][i] && 7 - least[!s][i] > r)
                    passed = false;
            if (passed && r == most[s][f])
                m += r * r * 2, e += r * r * 5;
        } else if (k == KNIGHT || k == BISHOP) {
            phase += 1;
            bishops[s] += k == BISHOP;
        } else if (k == ROOK) {
            phase += 2;
            if (!file[s][f])
                m += file[!s][f] ? 12 : 26, e += 8;
        } else if (k == QUEEN) {
            phase += 4;
        }
        if (k >= BISHOP && k <= QUEEN) {        /* room to move */
            int room = 0;
            for (int i = k == BISHOP ? 4 : 0; i < (k == ROOK ? 4 : 8); i++)
                for (int t = q + step_k[i]; !(t & 0x88); t += step_k[i]) {
                    room++;
                    if (p->b[t])
                        break;
                }
            m += (room - 6) * (k == QUEEN ? 1 : 4);
            e += (room - 6) * (k == QUEEN ? 2 : 4);
        }
        if (k == KING && r <= 1) {              /* pawns in front of it */
            for (int i = MAX(1, f - 1); i <= MIN(8, f + 1); i++)
                m += !file[s][i] ? -20 : least[s][i] == 1 ? 9 : least[s][i] == 2 ? 4 : -7;
        }
        mg[s] += m;
        eg[s] += e;
    }
    for (int s = 0; s < 2; s++)
        if (bishops[s] > 1)
            mg[s] += 28, eg[s] += 45;
    phase = MIN(phase, 24);
    int m = mg[0] - mg[1], e = eg[0] - eg[1];
    if (phase <= 6 && ABS(e) > 200) {           /* winning: drive the king to the edge, and come closer */
        int w = e > 0 ? 1 : 0, l = p->king[w], o = p->king[!w];
        int f = l & 7, r = l >> 4, edge = MAX(MAX(3 - f, f - 4), MAX(3 - r, r - 4));
        int near = MAX(ABS((l & 7) - (o & 7)), ABS((l >> 4) - (o >> 4)));
        e += (edge * 12 + (7 - near) * 6) * (e > 0 ? 1 : -1);
    }
    int v = (m * phase + e * (24 - phase)) / 24 * (100 - MIN(p->half, 100) / 2) / 100;
    return (p->side ? -v : v) + 10;
}

/* ---- the search: alpha-beta, deeper and deeper until the time is up ---- */
#define TT_BITS 17
struct tt { uint32_t check; move_t best; int16_t score; int8_t depth; uint8_t kind; };
enum { TT_NONE, TT_EXACT, TT_LOW, TT_HIGH };
static struct tt tt[1 << TT_BITS];
static struct {
    uint32_t nodes;
    bool stop;
    bool (*enough)(void);               /* asked every 1024 positions: true to stop */
    move_t killer[MAX_PLY + 2][2];
    int history[16][128];
    move_t best;                        /* the root's */
    int score, depth;
} sr;

static bool searching(void)
{
    if (!(++sr.nodes & 1023) && sr.enough && sr.enough())
        sr.stop = true;
    return !sr.stop;
}

static void rate(const struct pos *p, const move_t *m, int *v, int n, move_t first, int ply)
{
    for (int i = 0; i < n; i++) {
        int from = p->b[FROM(m[i])], to = TO(m[i]);
        if (m[i] == first)
            v[i] = 1 << 30;
        else if (m[i] & MV_CAPTURE)
            v[i] = (1 << 24) + (m[i] & MV_EP ? PAWN : p->b[to] & 7) * 16 - (from & 7) + PROMO(m[i]) * 64;
        else if (PROMO(m[i]))
            v[i] = (1 << 24) + PROMO(m[i]) * 64 - 300;
        else
            v[i] = m[i] == sr.killer[ply][0] ? 1 << 23 : m[i] == sr.killer[ply][1] ? (1 << 23) - 1 : sr.history[from][to];
    }
}
static move_t pick_next(move_t *m, int *v, int n, int i)        /* the best of those left */
{
    int b = i;
    for (int k = i + 1; k < n; k++)
        if (v[k] > v[b])
            b = k;
    move_t t = m[b];
    int w = v[b];
    m[b] = m[i], v[b] = v[i];
    m[i] = t, v[i] = w;
    return t;
}

static int quiesce(struct pos *p, int alpha, int beta, int ply)
{
    if (!searching())
        return 0;
    bool check = in_check(p);
    int stand = check ? -MATE + ply : evaluate(p);
    if (ply >= MAX_PLY)
        return evaluate(p);
    if (stand >= beta)
        return stand;
    int best = stand;
    alpha = MAX(alpha, stand);
    move_t m[MAX_MOVES];
    int v[MAX_MOVES], n = gen(p, m, check);
    rate(p, m, v, n, 0, ply);
    for (int i = 0; i < n; i++) {
        move_t mv = pick_next(m, v, n, i);
        if (!check && !PROMO(mv) && stand + 200 + eg_val[mv & MV_EP ? PAWN : p->b[TO(mv)] & 7] < alpha)
            continue;                   /* it could not help enough */
        if (!make(p, mv))
            continue;
        int s = -quiesce(p, -beta, -alpha, ply + 1);
        unmake(p, mv);
        if (sr.stop)
            return 0;
        best = MAX(best, s);
        alpha = MAX(alpha, s);
        if (alpha >= beta)
            break;
    }
    return best;
}

static int search(struct pos *p, int depth, int alpha, int beta, int ply, bool null_ok)
{
    bool check = in_check(p);
    depth += check;
    if (depth <= 0 || ply >= MAX_PLY)
        return quiesce(p, alpha, beta, ply);
    if (!searching())
        return 0;
    if (ply && (p->half >= 100 || times_seen(p) || too_few(p)))
        return 0;
    struct tt *t = &tt[p->key & ((1 << TT_BITS) - 1)];
    uint32_t chk = (uint32_t)(p->key >> 32);
    move_t first = 0;
    bool pv = beta - alpha > 1;
    if (t->check == chk && t->kind) {
        first = t->best;
        int s = t->score > MATE - 200 ? t->score - ply : t->score < -MATE + 200 ? t->score + ply : t->score;
        if (ply && !pv && t->depth >= depth && (t->kind == TT_EXACT || (t->kind == TT_LOW && s >= beta) || (t->kind == TT_HIGH && s <= alpha)))
            return s;
    }
    int stand = check ? 0 : evaluate(p);
    if (!check && !pv && depth <= 3 && stand - 110 * depth >= beta && beta > -MATE + 200)
        return stand;
    if (null_ok && !check && !pv && depth >= 3 && stand >= beta) {      /* even if we did nothing? */
        int men = 0;
        for (int q = 0; q < 120; q++)
            men += !(q & 0x88) && p->b[q] && (p->b[q] & 8) == p->side && (p->b[q] & 7) != PAWN && (p->b[q] & 7) != KING;
        if (men) {
            p->hist[p->n++] = (struct undo_info){ p->key, 0, (uint8_t)p->castle, (uint8_t)p->half, (int8_t)p->ep };
            int ep = p->ep, half = p->half;
            uint64_t key = p->key;
            if (ep >= 0)
                p->key ^= zob_ep[ep & 7];
            p->ep = -1;
            p->half = 0;
            p->side ^= BLACK;
            p->key ^= zob_side;
            int s = -search(p, depth - 3 - depth / 6, -beta, -beta + 1, ply + 1, false);
            p->n--;
            p->side ^= BLACK;
            p->ep = ep;
            p->half = half;
            p->key = key;
            if (sr.stop)
                return 0;
            if (s >= beta)
                return s > MATE - 200 ? beta : s;
        }
    }
    move_t m[MAX_MOVES], best_m = 0;
    int v[MAX_MOVES], n = gen(p, m, true), best = -MATE * 2, done = 0, kind = TT_HIGH;
    rate(p, m, v, n, first, ply);
    for (int i = 0; i < n; i++) {
        move_t mv = pick_next(m, v, n, i);
        int c = p->b[FROM(mv)];
        if (!make(p, mv))
            continue;
        done++;
        int s, less = 0;
        if (done > 3 && depth >= 3 && !check && !(mv & MV_CAPTURE) && !PROMO(mv) && v[i] < 1 << 22)
            less = 1 + (done > 10) + (done > 24 && depth > 5);
        if (done == 1) {
            s = -search(p, depth - 1, -beta, -alpha, ply + 1, true);
        } else {
            s = -search(p, depth - 1 - less, -alpha - 1, -alpha, ply + 1, true);
            if (s > alpha && less && !sr.stop)
                s = -search(p, depth - 1, -alpha - 1, -alpha, ply + 1, true);
            if (s > alpha && s < beta && !sr.stop)
                s = -search(p, depth - 1, -beta, -alpha, ply + 1, true);
        }
        unmake(p, mv);
        if (sr.stop)
            return 0;
        if (s > best) {
            best = s;
            best_m = mv;
            if (!ply) {
                sr.best = mv;
                sr.score = s;
            }
        }
        if (s > alpha) {
            alpha = s;
            kind = TT_EXACT;
        }
        if (alpha >= beta) {
            kind = TT_LOW;
            if (!(mv & MV_CAPTURE)) {
                if (sr.killer[ply][0] != mv) {
                    sr.killer[ply][1] = sr.killer[ply][0];
                    sr.killer[ply][0] = mv;
                }
                sr.history[c][TO(mv)] = MIN(sr.history[c][TO(mv)] + depth * depth, 1 << 21);
            }
            break;
        }
    }
    if (!done)
        return check ? -MATE + ply : 0;
    *t = (struct tt){ chk, best_m, (int16_t)(best > MATE - 200 ? best + ply : best < -MATE + 200 ? best - ply : best),
                      (int8_t)depth, (uint8_t)kind };
    return best;
}

/* The best move found in `depth` steps, or by when enough() says so. */
static move_t think(struct pos *p, int depth, bool (*enough)(void))
{
    move_t m[MAX_MOVES];
    int n = legal(p, m);
    memset(&sr, 0, sizeof sr);
    if (!n)
        return 0;
    move_t best = m[0];
    int score = 0;
    for (int d = 1; d <= MIN(depth, MAX_PLY - 8); d++) {
        sr.best = 0;
        sr.enough = d > 1 ? enough : NULL;      /* one step at least */
        search(p, d, -MATE * 2, MATE * 2, 0, false);
        if (sr.best && (!sr.stop || sr.best != best)) {     /* a stopped round counts if it found better */
            best = sr.best;
            score = sr.score;
        }
        if (sr.stop)
            break;
        sr.depth = d;
        if (n == 1 || score > MATE - 200 || score < -MATE + 200)
            break;
    }
    sr.score = score;
    return best;
}

/* Easier players: they look `depth` steps ahead at every move, then think
 * each worth up to `noise` more or less than it is. */
static move_t think_badly(struct pos *p, int depth, int noise, int (*dice)(int), bool (*enough)(void))
{
    move_t m[MAX_MOVES], best = 0;
    int n = legal(p, m), most = -MATE * 3;
    memset(&sr, 0, sizeof sr);
    sr.enough = enough;
    for (int i = 0; i < n; i++) {
        make(p, m[i]);
        int s = -search(p, depth - 1, -MATE * 2, MATE * 2, 1, false);
        unmake(p, m[i]);
        if (sr.stop && best)
            break;
        s += dice(noise * 2 + 1) - noise;
        if (s > most) {
            most = s;
            best = m[i];
        }
    }
    sr.score = most;
    return best;
}
