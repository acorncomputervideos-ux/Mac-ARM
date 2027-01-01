/* See qr.h. Original code. */
#include "ui/qr.h"
#include "kprintf.h"

#if QR_VERSION == 3
enum { DATA = 55, ECC = 15 };
#else
enum { DATA = 34, ECC = 10 };
#endif
enum { ALIGN = QR_SIDE - 7 };            /* the middle of the small square */

static uint8_t gf_mul(uint8_t a, uint8_t b)
{
    unsigned r = 0;
    for (int i = 7; i >= 0; i--) {
        r = r << 1 ^ (r >> 7) * 0x11d;
        r ^= (b >> i & 1u) * a;
    }
    return (uint8_t)r;
}

static void finder(uint8_t m[QR_SIDE][QR_SIDE], uint8_t f[QR_SIDE][QR_SIDE], int y, int x)
{
    for (int j = -1; j < 8; j++)
        for (int i = -1; i < 8; i++) {
            if (y + j < 0 || x + i < 0 || y + j >= QR_SIDE || x + i >= QR_SIDE)
                continue;
            int d = MAX(ABS(j - 3), ABS(i - 3));
            m[y + j][x + i] = d == 3 || d <= 1;
            f[y + j][x + i] = 1;
        }
}

static int penalty(uint8_t m[QR_SIDE][QR_SIDE])
{
    int p = 0, dark = 0;
    for (int dir = 0; dir < 2; dir++)
        for (int a = 0; a < QR_SIDE; a++)
            for (int b = 0, run = 0, was = -1; b <= QR_SIDE; b++) {
                int v = b == QR_SIDE ? 2 : dir ? m[b][a] : m[a][b];
                if (v == was) {
                    run++;
                    continue;
                }
                if (run >= 5)
                    p += run - 2;
                was = v;
                run = 1;
            }
    for (int y = 0; y < QR_SIDE; y++)
        for (int x = 0; x < QR_SIDE; x++) {
            dark += m[y][x];
            if (y && x && m[y][x] == m[y - 1][x] && m[y][x] == m[y][x - 1] && m[y][x] == m[y - 1][x - 1])
                p += 3;
        }
    return p + ABS(dark * 100 / (QR_SIDE * QR_SIDE) - 50) / 5 * 10;
}

static bool mask_at(int k, int y, int x)
{
    switch (k) {
    case 0: return (y + x) % 2 == 0;
    case 1: return y % 2 == 0;
    case 2: return x % 3 == 0;
    case 3: return (y + x) % 3 == 0;
    case 4: return (y / 2 + x / 3) % 2 == 0;
    case 5: return y * x % 2 + y * x % 3 == 0;
    case 6: return (y * x % 2 + y * x % 3) % 2 == 0;
    default: return ((y + x) % 2 + y * x % 3) % 2 == 0;
    }
}

bool qr_make(const char *text, uint8_t m[QR_SIDE][QR_SIDE])
{
    size_t n = strlen(text);
    if (n > QR_MOST)
        return false;
    uint8_t cw[DATA + ECC] = { 0 }, gen[ECC] = { 0 }, fixed[QR_SIDE][QR_SIDE] = { { 0 } }, best[QR_SIDE][QR_SIDE];
    cw[0] = (uint8_t)(0x40 | n >> 4);           /* bytes, how many */
    cw[1] = (uint8_t)(n << 4);
    for (size_t i = 0; i < n; i++) {
        cw[1 + i] |= (uint8_t)text[i] >> 4;
        cw[2 + i] = (uint8_t)(text[i] << 4);
    }
    for (size_t i = n + 2, k = 0; i < DATA; i++, k++)
        cw[i] = k & 1 ? 0x11 : 0xec;
    gen[ECC - 1] = 1;                           /* Reed-Solomon */
    uint8_t root = 1;
    for (int i = 0; i < ECC; i++) {
        for (int j = 0; j < ECC; j++)
            gen[j] = gf_mul(gen[j], root) ^ (j + 1 < ECC ? gen[j + 1] : 0);
        root = gf_mul(root, 2);
    }
    for (int i = 0; i < DATA; i++) {
        uint8_t f = cw[i] ^ cw[DATA];
        for (int j = 0; j < ECC; j++)
            cw[DATA + j] = (uint8_t)((j + 1 < ECC ? cw[DATA + j + 1] : 0) ^ gf_mul(gen[j], f));
    }
    memset(m, 0, QR_SIDE * QR_SIDE);
    finder(m, fixed, 0, 0);
    finder(m, fixed, 0, QR_SIDE - 7);
    finder(m, fixed, QR_SIDE - 7, 0);
    for (int j = ALIGN - 2; j < ALIGN + 3; j++) /* alignment */
        for (int i = ALIGN - 2; i < ALIGN + 3; i++) {
            m[j][i] = MAX(ABS(j - ALIGN), ABS(i - ALIGN)) != 1;
            fixed[j][i] = 1;
        }
    for (int i = 8; i < QR_SIDE - 8; i++) {     /* timing */
        m[6][i] = m[i][6] = i % 2 == 0;
        fixed[6][i] = fixed[i][6] = 1;
    }
    for (int i = 0; i < 9; i++) {               /* room for the format */
        fixed[8][i] = fixed[i][8] = 1;
        if (i < 8)
            fixed[8][QR_SIDE - 1 - i] = fixed[QR_SIDE - 1 - i][8] = 1;
    }
    int bit = 0;
    for (int x = QR_SIDE - 1; x > 0; x -= 2) {  /* up and down in pairs of columns */
        if (x == 6)
            x--;
        for (int k = 0; k < QR_SIDE; k++)
            for (int i = 0; i < 2; i++) {
                int y = (x + 1) & 2 ? k : QR_SIDE - 1 - k;
                if (fixed[y][x - i])
                    continue;
                m[y][x - i] = bit < (DATA + ECC) * 8 && cw[bit / 8] >> (7 - bit % 8) & 1;
                bit++;
            }
    }
    int least = 1 << 30;
    for (int k = 0; k < 8; k++) {
        uint8_t t[QR_SIDE][QR_SIDE];
        for (int y = 0; y < QR_SIDE; y++)
            for (int x = 0; x < QR_SIDE; x++)
                t[y][x] = m[y][x] ^ (!fixed[y][x] && mask_at(k, y, x));
        int v = 1 << 3 | k, r = v;              /* level L and the mask, with their check bits */
        for (int i = 0; i < 10; i++)
            r = r << 1 ^ (r >> 9) * 0x537;
        v = (v << 10 | r) ^ 0x5412;
        for (int i = 0; i < 15; i++) {
            uint8_t b = v >> i & 1;
            if (i < 6) t[i][8] = b;
            else if (i < 8) t[i + 1][8] = b;
            else if (i == 8) t[8][7] = b;
            else t[8][14 - i] = b;
            if (i < 8) t[8][QR_SIDE - 1 - i] = b;
            else t[QR_SIDE - 15 + i][8] = b;
        }
        t[QR_SIDE - 8][8] = 1;
        int p = penalty(t);
        if (p < least) {
            least = p;
            memcpy(best, t, sizeof best);
        }
    }
    memcpy(m, best, sizeof best);
    return true;
}
