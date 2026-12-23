/* The spelling checker's work: see wordlist.h. Original code. */
#include "toolbox/wordlist.h"
#include "kprintf.h"

static uint32_t link_at(const struct wordlist *w, uint32_t i)
{
    const uint8_t *p = w->links + (uint64_t)i * 4;
    return i < w->n ? (uint32_t)(p[0] | p[1] << 8 | p[2] << 16) | (uint32_t)p[3] << 24 : 0x100;
}

bool wl_open(struct wordlist *w, const void *file, uint32_t len)
{
    const uint8_t *p = file;
    w->links = p + 12, w->n = 0;
    if (len < 16 || memcmp(p, "NFWD\1\0\0\0", 8))
        return false;
    uint32_t n = (uint32_t)(p[8] | p[9] << 8 | p[10] << 16) | (uint32_t)p[11] << 24;
    if (!n || n > (len - 12) / 4)
        return false;
    w->n = n;
    return true;
}

/* capitals of Mac Roman with an accent, and their small letters */
static const uint8_t caps[][2] = {
    { 0x80, 0x8a }, { 0x81, 0x8c }, { 0x82, 0x8d }, { 0x83, 0x8e }, { 0x84, 0x96 }, { 0x85, 0x9a }, { 0x86, 0x9f }, { 0xae, 0xbe }, { 0xaf, 0xbf },
    { 0xcb, 0x88 }, { 0xcc, 0x8b }, { 0xcd, 0x9b }, { 0xce, 0xcf }, { 0xd9, 0xd8 }, { 0xe5, 0x89 }, { 0xe6, 0x90 }, { 0xe7, 0x87 }, { 0xe8, 0x91 },
    { 0xe9, 0x8f }, { 0xea, 0x92 }, { 0xeb, 0x94 }, { 0xec, 0x95 }, { 0xed, 0x93 }, { 0xee, 0x97 }, { 0xef, 0x99 }, { 0xf1, 0x98 }, { 0xf2, 0x9c },
    { 0xf3, 0x9e }, { 0xf4, 0x9d },
};
int wl_low(int c)
{
    c &= 255;
    if (c >= 'A' && c <= 'Z')
        return c + 32;
    for (unsigned i = 0; c >= 0x80 && i < sizeof caps / sizeof *caps; i++)
        if (caps[i][0] == c)
            return caps[i][1];
    return c;
}
static int big(int c)
{
    if (c >= 'a' && c <= 'z')
        return c - 32;
    for (unsigned i = 0; c >= 0x80 && i < sizeof caps / sizeof *caps; i++)
        if (caps[i][1] == c)
            return caps[i][0];
    return c;
}
static bool is_big(int c) { return wl_low(c) != (c & 255); }
static int plain(int c)                 /* without its accent */
{
    static const char to[] = "AACENOUaaaaaaceeeeiiiinooooouuuu";
    c = wl_low(c);
    return c >= 0x80 && c <= 0x9f ? to[c - 0x80] : c;
}
bool wl_letter(int c)
{
    c &= 255;
    int l = wl_low(c);
    return (l >= 'a' && l <= 'z') || c == '\'' || c == 0xd5 || (l >= 0x87 && l <= 0x9f) || l == 0xa7 || l == 0xbe || l == 0xbf || l == 0xcf || l == 0xd8;
}

static uint32_t step(const struct wordlist *w, uint32_t at, int c)      /* the link for a letter, or 0 */
{
    for (;; at++) {
        uint32_t l = link_at(w, at);
        if ((int)(l & 255) == c)
            return l;
        if (l & 0x100 || (l & 255) > (uint32_t)c)
            return 0;
    }
}
static int ends(const struct wordlist *w, uint32_t at, int english)     /* does a word end here, and how common */
{
    int best = -1;
    for (int i = 0; i < 9; i++, at++) {
        uint32_t l = link_at(w, at);
        int c = (int)(l & 255) - 1;
        if (c < 0 || c > 8)
            break;
        if ((c % 3 == 0 || c % 3 == (english == WL_AMERICAN ? 2 : 1)) && best < 0)
            best = c / 3;
        if (l & 0x100)
            break;
    }
    return best;
}
int wl_has(const struct wordlist *w, const char *s, int n, int english)
{
    uint32_t at = 0;
    if (n < 1 || n > WL_LETTERS || !w->n)
        return -1;
    for (int i = 0; i < n; i++) {
        int c = s[i] & 255;
        uint32_t l = c > 9 ? step(w, at, c) : 0;
        if (!l || !(l >> 9))
            return -1;
        at = l >> 9;
    }
    return ends(w, at, english);
}
static int any_case(const struct wordlist *w, const char *s, int n, int english)    /* or with a small letter first */
{
    char t[WL_LETTERS];
    int a = wl_has(w, s, n, english), b = -1;
    if (n >= 1 && n <= WL_LETTERS && is_big(s[0])) {
        memcpy(t, s, (size_t)n);
        t[0] = (char)wl_low(t[0]);
        b = wl_has(w, t, n, english);
    }
    return a < 0 || (b >= 0 && b < a) ? b : a;
}
/* The word as the list has it: straight apostrophes, and none at the ends. 0: too long. */
static int tidy(char *t, const char *s, int n)
{
    int k = 0;
    while (n && (*s == '\'' || *s == (char)0xd5))
        s++, n--;
    while (n && (s[n - 1] == '\'' || s[n - 1] == (char)0xd5))
        n--;
    if (n > WL_LETTERS)
        return 0;
    for (int i = 0; i < n; i++)
        t[k++] = s[i] == (char)0xd5 ? '\'' : s[i];
    return k;
}
bool wl_good(const struct wordlist *w, const char *s, int n, int english)
{
    char t[WL_LETTERS];
    if (!w->n || (n = tidy(t, s, n)) < 2)
        return true;
    for (int i = 0; i < n; i++)         /* initials, codes, names like McKay */
        if (!wl_letter(t[i]) || (i && is_big(t[i])))
            return true;
    if (any_case(w, t, n, english) >= 0)
        return true;
    return n > 3 && t[n - 2] == '\'' && t[n - 1] == 's' && any_case(w, t, n - 2, english) >= 0;
}

/* ---- what was meant ---- */
struct hunt {
    const struct wordlist *w;
    int n, english, most, max, found;
    uint8_t s[WL_LETTERS + 1];          /* what was typed, small */
    char word[WL_LETTERS + 4];
    int8_t row[WL_LETTERS + 4][WL_LETTERS + 2];
    struct { int score; char word[WL_LETTERS + 1]; } best[12];
    uint32_t left;                      /* how many more places to look in */
};
static bool vowel(int c) { c = plain(c); return c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u' || c == 'y'; }
static bool near_key(int a, int b)      /* side by side on the keyboard */
{
    static const char rows[3][11] = { "qwertyuiop", "asdfghjkl", "zxcvbnm" };
    for (int r = 0; r < 3; r++)
        for (int i = 0; rows[r][i] && rows[r][i + 1]; i++)
            if ((rows[r][i] == a && rows[r][i + 1] == b) || (rows[r][i] == b && rows[r][i + 1] == a))
                return true;
    return false;
}
static bool alike(int a, int b)         /* letters that can sound the same */
{
    static const char pairs[] = "ckcsszgjfvkqiymn";
    for (int i = 0; pairs[i]; i += 2)
        if ((pairs[i] == a && pairs[i + 1] == b) || (pairs[i] == b && pairs[i + 1] == a))
            return true;
    return false;
}
static int swap_cost(int typed, int c)
{
    if (typed == c)
        return 0;
    if (typed == wl_low(c))
        return 1;
    if (plain(typed) == plain(c))
        return 2;
    typed = plain(typed), c = plain(c);
    return vowel(typed) && vowel(c) ? 6 : alike(typed, c) || near_key(typed, c) ? 8 : 10;
}
static void keep(struct hunt *h, const char *word, int n, int score)
{
    int i;
    for (i = 0; i < h->found; i++)
        if ((int)strlen(h->best[i].word) == n && !memcmp(h->best[i].word, word, (size_t)n)) {
            if (score >= h->best[i].score)
                return;
            for (; i + 1 < h->found; i++)
                h->best[i] = h->best[i + 1];
            h->found--;
            break;
        }
    for (i = h->found; i > 0 && h->best[i - 1].score > score; i--)
        if (i < h->max)
            h->best[i] = h->best[i - 1];
    if (i >= h->max)
        return;
    h->best[i].score = score;
    memcpy(h->best[i].word, word, (size_t)n);
    h->best[i].word[n] = 0;
    if (h->found < h->max)
        h->found++;
}
static void look(struct hunt *h, uint32_t at, int deep)
{
    if (!h->left)
        return;
    h->left--;
    int rank = ends(h->w, at, h->english);
    if (rank >= 0 && deep && h->row[deep][h->n] <= h->most)
        keep(h, h->word, deep, h->row[deep][h->n] + rank * 3 + (plain(h->word[0]) != plain(h->s[0]) ? 5 : 0));
    if (deep >= WL_LETTERS)
        return;
    for (int k = 0; k < 256; k++, at++) {
        uint32_t l = link_at(h->w, at);
        int c = (int)(l & 255), low = wl_low(c), least = 100;
        if (c > 9 && l >> 9) {
            int8_t *r = h->row[deep + 1], *up = h->row[deep];
            const uint8_t *s = h->s;
            int before = deep ? wl_low(h->word[deep - 1]) : 0;
            r[0] = (int8_t)MIN((deep + 1) * 10, 100);
            for (int j = 1; j <= h->n; j++) {
                int v = up[j - 1] + swap_cost(s[j - 1], c), u;
                u = up[j] + (low == before || c == '\'' ? 5 : low == 'e' || low == 'h' ? 8 : 10);       /* a letter left out */
                v = MIN(v, u);
                u = r[j - 1] + (j > 1 && s[j - 1] == s[j - 2] ? 5 : 10);        /* one too many */
                v = MIN(v, u);
                if (j > 1 && deep && s[j - 1] == before && s[j - 2] == low && before != low) {
                    u = h->row[deep - 1][j - 2] + 7;    /* the wrong way round */
                    v = MIN(v, u);
                }
                r[j] = (int8_t)MIN(v, 100);
                least = MIN(least, r[j]);
            }
            if (least <= h->most) {
                h->word[deep] = (char)c;
                look(h, l >> 9, deep + 1);
            }
        }
        if (l & 0x100)
            break;
    }
}
int wl_suggest(const struct wordlist *w, const char *s, int n, int english, char out[][WL_LETTERS + 1], int max)
{
    static struct hunt h;               /* one at a time */
    char t[WL_LETTERS + 1];
    if (!w->n || (n = tidy(t, s, n)) < 1)
        return 0;
    bool capital = is_big(t[0]), owned = n > 4 && t[n - 2] == '\'' && t[n - 1] == 's';
    if (owned)
        n -= 2;
    memset(&h, 0, sizeof h);
    h.w = w, h.n = n, h.english = english, h.left = 400000;
    h.max = MIN(max, (int)(sizeof h.best / sizeof *h.best));
    h.most = n <= 3 ? 12 : n <= 5 ? 18 : n <= 8 ? 22 : 28;
    for (int i = 0; i < n; i++)
        h.s[i] = (uint8_t)wl_low(t[i]);
    for (int j = 0; j <= n; j++)
        h.row[0][j] = (int8_t)MIN(j * 10, 100);
    if (h.max < 1)
        return 0;
    look(&h, 0, 0);
    for (int i = 1; i < n && n < WL_LETTERS; i++) {     /* two words run together */
        char a[WL_LETTERS + 1];
        for (int j = 0; j < n; j++)
            a[j + (j >= i)] = (char)h.s[j];
        a[i] = ' ';
        int x = i == 1 ? (a[0] == 'a' ? 0 : -1) : wl_has(w, a, i, english), y = n - i == 1 ? -1 : wl_has(w, a + i + 1, n - i, english);
        if (x >= 0 && y >= 0 && x + y < 2)
            keep(&h, a, n + 1, 9 + (x + y) * 5);
    }
    for (int k = 1; k < h.found; k++)   /* "Friends" beside "friends" is no help */
        for (int j = 0; j < k; j++) {
            const char *a = h.best[j].word, *b = h.best[k].word;
            if (wl_low(a[0]) == wl_low(b[0]) && !strcmp(a + 1, b + 1)) {
                for (int i = k--; i + 1 < h.found; i++)
                    h.best[i] = h.best[i + 1];
                h.found--;
                break;
            }
        }
    for (int k = 0; k < h.found; k++) {
        int m = (int)strlen(h.best[k].word);
        memcpy(out[k], h.best[k].word, (size_t)m + 1);
        if (capital)
            out[k][0] = (char)big(out[k][0] & 255);
        if (owned && m + 2 <= WL_LETTERS)
            out[k][m] = '\'', out[k][m + 1] = 's', out[k][m + 2] = 0;
    }
    return h.found;
}
