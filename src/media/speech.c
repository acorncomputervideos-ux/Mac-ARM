/* Ninefold's voice: see speech.h. */
#include "media/speech.h"
#include "kprintf.h"
#include "media/speech_rules.h"

/* ---- the sounds ----
 * Formants in Hz (the resonances of the mouth that tell sounds apart):
 * vowels near the averages phoneticians publish for American English men,
 * consonants placed by hand. A glide moves from the first set to the second. */
enum kind { K_VOWEL, K_GLIDE, K_NASAL, K_FRIC, K_STOP, K_AFFR, K_ASP, K_PAUSE };
struct sound {
    char name[3];
    uint8_t kind, ms;                           /* its length, unstressed */
    int16_t f1, f2, f3;
    int16_t g1, g2, g3;                         /* 0: it stays put */
    uint8_t voice, noise;                       /* loudness of each, 0-100 */
    int16_t nf, nb;                             /* the noise: its middle, its width */
};
static const struct sound snd[] = {
#define V(n, ms, a, b, c) { n, K_VOWEL, ms, a, b, c, 0, 0, 0, 100, 0, 0, 0 }
#define D(n, ms, a, b, c, d, e, f) { n, K_VOWEL, ms, a, b, c, d, e, f, 100, 0, 0, 0 }
    V("IY", 110, 280, 2250, 2950), V("IH", 80, 400, 1950, 2550), V("EH", 95, 540, 1820, 2500), V("AE", 130, 680, 1700, 2440),
    V("AA", 130, 740, 1120, 2480), V("AO", 130, 580, 860, 2450), V("UH", 85, 450, 1050, 2260), V("UW", 110, 310, 900, 2250),
    V("AH", 90, 630, 1210, 2420), V("ER", 115, 480, 1330, 1690), V("AX", 60, 500, 1400, 2450),
    D("EY", 125, 480, 1950, 2550, 320, 2220, 2800), D("AY", 150, 740, 1180, 2450, 400, 2050, 2650),
    D("OY", 160, 550, 850, 2420, 380, 1980, 2550), D("AW", 150, 740, 1250, 2450, 430, 900, 2300),
    D("OW", 130, 560, 1000, 2350, 390, 800, 2280),
    { "W", K_GLIDE, 60, 300, 650, 2200, 0, 0, 0, 70, 0, 0, 0 }, { "Y", K_GLIDE, 60, 270, 2200, 3000, 0, 0, 0, 65, 0, 0, 0 },
    { "R", K_GLIDE, 65, 330, 1080, 1420, 0, 0, 0, 75, 0, 0, 0 }, { "L", K_GLIDE, 65, 340, 1080, 2750, 0, 0, 0, 70, 0, 0, 0 },
    { "M", K_NASAL, 70, 260, 1050, 2200, 0, 0, 0, 55, 0, 0, 0 }, { "N", K_NASAL, 65, 260, 1700, 2600, 0, 0, 0, 55, 0, 0, 0 },
    { "NG", K_NASAL, 80, 260, 2200, 2700, 0, 0, 0, 55, 0, 0, 0 },
    { "F", K_FRIC, 95, 330, 1050, 2150, 0, 0, 0, 0, 17, 6500, 5000 }, { "V", K_FRIC, 60, 280, 1050, 2150, 0, 0, 0, 45, 10, 6500, 5000 },
    { "TH", K_FRIC, 90, 330, 1450, 2550, 0, 0, 0, 0, 13, 7000, 4000 }, { "DH", K_FRIC, 50, 290, 1450, 2550, 0, 0, 0, 50, 8, 7000, 4000 },
    { "S", K_FRIC, 105, 330, 1700, 2600, 0, 0, 0, 0, 55, 6800, 2000 }, { "Z", K_FRIC, 80, 280, 1700, 2600, 0, 0, 0, 40, 34, 6800, 2000 },
    { "SH", K_FRIC, 110, 330, 1850, 2600, 0, 0, 0, 0, 65, 3000, 1300 }, { "ZH", K_FRIC, 75, 280, 1850, 2600, 0, 0, 0, 40, 35, 3000, 1300 },
    { "HH", K_ASP, 60, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { "P", K_STOP, 90, 300, 850, 2150, 0, 0, 0, 0, 28, 900, 900 }, { "B", K_STOP, 75, 250, 850, 2150, 0, 0, 0, 14, 16, 900, 900 },
    { "T", K_STOP, 85, 300, 1750, 2650, 0, 0, 0, 0, 55, 5200, 2600 }, { "D", K_STOP, 65, 250, 1750, 2650, 0, 0, 0, 14, 30, 4600, 2600 },
    { "K", K_STOP, 90, 300, 2000, 2550, 0, 0, 0, 0, 50, 2100, 700 }, { "G", K_STOP, 75, 250, 2000, 2550, 0, 0, 0, 14, 30, 2100, 700 },
    { "CH", K_AFFR, 130, 300, 1850, 2600, 0, 0, 0, 0, 65, 3200, 1500 }, { "JH", K_AFFR, 100, 250, 1850, 2600, 0, 0, 0, 14, 42, 3000, 1500 },
    { ",", K_PAUSE, 180, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { ".", K_PAUSE, 250, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { "?", K_PAUSE, 250, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { "!", K_PAUSE, 250, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { "-", K_PAUSE, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },       /* a word's end: silent */
};
#define NSOUNDS ((int)ARRAY_SIZE(snd))
static bool pause_kind(int ph) { return snd[ph].kind == K_PAUSE; }

const char *speech_phone_name(int ph) { return ph >= 0 && ph < NSOUNDS ? snd[ph].name : "?"; }

static int find_sound(const char *s, int n)
{
    for (int i = 0; i < NSOUNDS; i++)
        if (n <= 2 && snd[i].name[0] == s[0] && snd[i].name[1] == (n == 2 ? s[1] : 0))
            return i;
    return -1;
}

const struct speech_voice speech_voices[] = {
    { "Norbert", 105, 100, 100, 6, 0 }, { "Beryl", 185, 114, 110, 12, 0 }, { "Pip", 265, 128, 130, 8, 0 },
    { "Rusty", 90, 97, 0, 0, 0 }, { "Hush", 100, 105, 0, 100, 0 }, { "Zorp", 150, 88, 60, 4, 22 },
};
const int speech_nvoices = (int)ARRAY_SIZE(speech_voices);

/* ---- text to sounds ---- */
struct say { struct phone *out; int n, cap, word; };    /* word: where the word being said began */

static void emit(struct say *s, int ph, int stress)
{
    if (ph >= 0 && s->n < s->cap)
        s->out[s->n++] = (struct phone){ (uint8_t)ph, (uint8_t)stress };
}

static void emit_list(struct say *s, const char *p)     /* "K 'AE T" */
{
    while (*p) {
        int stress = *p == '\'', n = 0;
        p += stress;
        while (p[n] && p[n] != ' ')
            n++;
        emit(s, find_sound(p, n), stress);
        p += n;
        while (*p == ' ')
            p++;
    }
}

static void pause(struct say *s, char c)
{
    if (s->n && snd[s->out[s->n - 1].ph].name[0] == '-')
        s->n--;
    if (s->n && !pause_kind(s->out[s->n - 1].ph))
        emit(s, find_sound(&c, 1), 0);
}

static bool vowel(char c) { return c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u' || c == 'y'; }
static bool letter(char c) { return c >= 'a' && c <= 'z'; }
static bool cons(char c) { return letter(c) && !vowel(c); }
static bool voiced(char c) { return c == 'b' || c == 'd' || c == 'g' || c == 'j' || c == 'l' || c == 'm' || c == 'n' || c == 'r' || c == 'v' || c == 'w' || c == 'z'; }

/* w[i] is a word in small letters with a 0 at each end (w[0] is before it). */
static bool left_fits(const char *w, int i, const char *rule, int n)    /* rule[0..n), read backwards */
{
    while (n--) {
        char c = rule[n];
        switch (c) {
        case '#':
            if (!vowel(w[i])) return false;
            while (vowel(w[i])) i--;
            break;
        case ':': while (cons(w[i])) i--; break;
        case '^': if (!cons(w[i])) return false; i--; break;
        case '&': if (!voiced(w[i])) return false; i--; break;
        case '+': if (w[i] != 'e' && w[i] != 'i' && w[i] != 'y') return false; i--; break;
        case '_': if (letter(w[i])) return false; break;
        default:  if (w[i] != c) return false; i--; break;
        }
    }
    return true;
}

static bool right_fits(const char *w, int i, const char *rule)
{
    for (; *rule; rule++) {
        switch (*rule) {
        case '#':
            if (!vowel(w[i])) return false;
            while (vowel(w[i])) i++;
            break;
        case ':': while (cons(w[i])) i++; break;
        case '^': if (!cons(w[i])) return false; i++; break;
        case '&': if (!voiced(w[i])) return false; i++; break;
        case '+': if (w[i] != 'e' && w[i] != 'i' && w[i] != 'y') return false; i++; break;
        case '_': if (letter(w[i])) return false; break;
        case '%': {
            static const char *const ends[] = { "e", "es", "ed", "er", "ers", "ing", "ely", "eful" };
            bool ok = false;
            for (int k = 0; k < (int)ARRAY_SIZE(ends) && !ok; k++) {
                int j = 0;
                while (ends[k][j] && w[i + j] == ends[k][j])
                    j++;
                ok = !ends[k][j] && !letter(w[i + j]);
            }
            if (!ok) return false;
            break;
        }
        default: if (w[i] != *rule) return false; i++; break;
        }
    }
    return true;
}

static void by_rules(struct say *s, const char *w)
{
    for (int i = 1; w[i];) {
        int step = 1;
        for (int k = 0; k < (int)ARRAY_SIZE(rules); k++) {
            const char *r = rules[k][0], *open = r;
            while (*open != '[')
                open++;
            if (open[1] != w[i])
                continue;
            int n = 0;
            while (open[1 + n] && open[1 + n] != ']' && open[1 + n] == w[i + n])
                n++;
            const char *right = open + 1 + n;
            if (*right && *right != ']')
                continue;
            if (!left_fits(w, i - 1, r, (int)(open - r)) || (*right && !right_fits(w, i + n, right + 1)))
                continue;
            emit_list(s, rules[k][1]);
            step = n;
            break;
        }
        i += step;
    }
}

/* Which vowel is said strongest, for a word the list doesn't mark: the one
 * before -tion, -ic and the like, else the first that isn't a mumble,
 * skipping the usual weak beginnings. */
static void stress_word(struct say *s, const char *w)
{
    int v[24], nv = 0, len = (int)strlen(w + 1);
    for (int i = s->word; i < s->n; i++)
        if (snd[s->out[i].ph].kind == K_VOWEL && nv < 24)
            v[nv++] = i;
    if (!nv)
        return;
    int pick = 0;
    const char *e = w + 1 + len;                /* only looked behind when the word is long enough */
    if (nv > 1 && len > 4 && (!strcmp(e - 4, "tion") || !strcmp(e - 4, "sion") || !strcmp(e - 2, "ic") || !strcmp(e - 4, "cian")))
        pick = nv - 2;
    else if (nv > 2 && len > 5 && (!strcmp(e - 5, "tions") || !strcmp(e - 3, "ity") || !strcmp(e - 4, "ical")))
        pick = e[-1] == 's' ? nv - 2 : nv - 3;
    else {
        while (pick < nv - 1 && !strcmp(snd[s->out[v[pick]].ph].name, "AX"))
            pick++;
        static const char *const weak[] = { "be", "de", "re", "ex", "con", "com", "un", "pre" };
        for (int k = 0; k < (int)ARRAY_SIZE(weak) && !pick && nv > 1 && len > 5; k++)
            if (!memcmp(w + 1, weak[k], strlen(weak[k])) && strcmp(snd[s->out[v[1]].ph].name, "AX"))
                pick = 1;
    }
    s->out[v[pick]].stress = 1;
}

static void say_word(struct say *s, const char *w)      /* w[0] is 0, the word from w[1] */
{
    s->word = s->n;
    for (int k = 0; k < (int)ARRAY_SIZE(words); k++)
        if (!strcmp(words[k][0], w + 1)) {
            emit_list(s, words[k][1]);
            goto done;
        }
    /* "'s", "'ll" and "'re" after a word are said after it */
    int n = (int)strlen(w + 1), q = n;
    while (q && w[q] != '\'')
        q--;
    char stem[48] = "";
    if (q > 1 && q < 46) {
        memcpy(stem, w, (size_t)q);
        stem[q] = 0;
        const char *t = w + q + 1;
        say_word(s, stem);
        if (s->n > s->word && snd[s->out[s->n - 1].ph].name[0] == '-')
            s->n--;
        emit_list(s, !strcmp(t, "s") ? (s->n && snd[s->out[s->n - 1].ph].voice ? "Z" : "S") : !strcmp(t, "ll") ? "AX L" :
                     !strcmp(t, "re") ? "ER" : !strcmp(t, "ve") ? "V" : !strcmp(t, "d") ? "D" : !strcmp(t, "t") ? "T" : "");
        goto done;
    }
    by_rules(s, w);
    stress_word(s, w);
done:
    emit(s, find_sound("-", 1), 0);
}

static void say(struct say *s, const char *word)        /* one or more words, known to the list */
{
    char w[48];
    while (*word) {
        int n = 0;
        w[0] = 0;
        while (*word && *word != ' ' && n < 45)
            w[++n] = *word++;
        w[n + 1] = 0;
        while (*word == ' ')
            word++;
        say_word(s, w);
    }
}

static void say_number(struct say *s, uint32_t n)
{
    static const char *const ones[] = { "zero", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten",
        "eleven", "twelve", "thirteen", "fourteen", "fifteen", "sixteen", "seventeen", "eighteen", "nineteen" };
    static const char *const tens[] = { "", "", "twenty", "thirty", "forty", "fifty", "sixty", "seventy", "eighty", "ninety" };
    static const struct { uint32_t v; const char *w; } big[] = { { 1000000000, "billion" }, { 1000000, "million" }, { 1000, "thousand" }, { 100, "hundred" } };
    for (int i = 0; i < 4; i++)
        if (n >= big[i].v) {
            say_number(s, n / big[i].v);
            say(s, big[i].w);
            n %= big[i].v;
            if (!n)
                return;
            if (i == 3 || n < 100)
                say(s, "and");
        }
    if (n < 20) {
        say(s, ones[n]);
        return;
    }
    say(s, tens[n / 10]);
    if (n % 10)
        say(s, ones[n % 10]);
}

static void say_letter(struct say *s, char c)
{
    static const char *const names[26] = { "'EY", "B 'IY", "S 'IY", "D 'IY", "'IY", "'EH F", "JH 'IY", "'EY CH", "'AY", "JH 'EY",
        "K 'EY", "'EH L", "'EH M", "'EH N", "'OW", "P 'IY", "K Y 'UW", "'AA R", "'EH S", "T 'IY", "Y 'UW", "V 'IY", "D 'AH B AX L Y UW",
        "'EH K S", "W 'AY", "Z 'IY" };
    emit_list(s, names[c - 'a']);
    emit(s, find_sound("-", 1), 0);
}

static char small(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static bool digit(char c) { return c >= '0' && c <= '9'; }

int speech_phonemes(const char *t, struct phone *out, int cap)
{
    struct say s = { out, 0, cap, 0 };
    for (int i = 0; t[i] && i < SPEECH_MAX_TEXT;) {
        char c = small(t[i]);
        if ((uint8_t)c == 0xD5)                         /* Mac Roman's curly apostrophe */
            c = '\'';
        if (letter(c)) {
            char w[48] = "";
            int n = 0, caps = 0, j = i;
            for (;; j++) {
                char d = (uint8_t)t[j] == 0xD5 ? '\'' : small(t[j]);
                if (!letter(d) && !(d == '\'' && letter(small(t[j + 1]))))
                    break;
                if (n < 45)
                    w[++n] = d;
                caps += t[j] >= 'A' && t[j] <= 'Z';
            }
            w[n + 1] = 0;
            bool vowels = false;
            for (int k = 1; k <= n; k++)
                vowels |= vowel(w[k]);
            /* initials (USB, MP3) are spelled out; so is a word with no vowel */
            bool known = !strcmp(w + 1, "mr") || !strcmp(w + 1, "mrs") || !strcmp(w + 1, "ms") || !strcmp(w + 1, "ok");
            if (!known && ((n == 1 && w[1] != 'a' && w[1] != 'i') || (caps == n && n > 1 && n <= 3 && digit(t[j])) || !vowels ||
                           (caps == n && n > 1 && n <= 4 && !(i && letter(small(t[i - 1]))) && !(t[j] == ' ' && t[j + 1] >= 'A' && t[j + 1] <= 'Z' && t[j + 2] >= 'A' && t[j + 2] <= 'Z') && n <= 3)))
                for (int k = 1; k <= n; k++) {
                    if (letter(w[k]))
                        say_letter(&s, w[k]);
                }
            else if (!strcmp(w + 1, "dr"))
                say(&s, "doctor");
            else
                say_word(&s, w);
            i = j;
            if (known && t[i] == '.')
                i++;
            continue;
        }
        if (digit(c)) {
            uint32_t v = 0;
            int j = i, n = 0;
            for (; digit(t[j]) || (t[j] == ',' && digit(t[j + 1]) && digit(t[j + 2]) && digit(t[j + 3]) && n); j++)
                if (t[j] != ',') {
                    n++;
                    if (n < 10)
                        v = v * 10 + (uint32_t)(t[j] - '0');
                }
            if (n > 9 || (t[i] == '0' && n > 1)) {              /* a telephone number, a code: digit by digit */
                for (int k = i; k < j; k++)
                    if (digit(t[k]))
                        say_number(&s, (uint32_t)(t[k] - '0'));
            } else if (t[j] == ':' && digit(t[j + 1]) && digit(t[j + 2])) {     /* a time */
                uint32_t m = (uint32_t)((t[j + 1] - '0') * 10 + t[j + 2] - '0');
                say_number(&s, v);
                if (!m && (t[j + 3] == ':' || (small(t[j + 4]) != 'a' && small(t[j + 4]) != 'p')))
                    say(&s, "o'clock");
                else if (m && m < 10)
                    say_letter(&s, 'o');
                if (m)
                    say_number(&s, m);
                j += 3;
            } else if (n == 4 && v >= 1100 && v < 2000 && v % 100 && t[j] != ',') {   /* a year */
                say_number(&s, v / 100);
                if (v % 100 < 10)
                    say_letter(&s, 'o');
                say_number(&s, v % 100);
            } else {
                if (i && t[i - 1] == '-' && (i == 1 || t[i - 2] == ' '))
                    say(&s, "minus");
                say_number(&s, v);
                if (t[j] == '.' && digit(t[j + 1])) {
                    say(&s, "point");
                    for (j++; digit(t[j]); j++)
                        say_number(&s, (uint32_t)(t[j] - '0'));
                }
                if (i && t[i - 1] == '$')
                    say(&s, v == 1 ? "dollar" : "dollars");
                else if (i && (uint8_t)t[i - 1] == 0xA3)
                    say(&s, v == 1 ? "pound" : "pounds");
                if ((small(t[j]) == 's' && small(t[j + 1]) == 't') || (small(t[j]) == 'n' && small(t[j + 1]) == 'd') ||
                    (small(t[j]) == 'r' && small(t[j + 1]) == 'd') || (small(t[j]) == 't' && small(t[j + 1]) == 'h')) {
                    if (s.n)                                    /* 4th: the word's end goes, a "th" is added */
                        s.n--;
                    emit_list(&s, small(t[j]) == 's' && v % 10 == 1 ? "S T" : small(t[j]) == 't' ? "TH" : "D");
                    emit(&s, find_sound("-", 1), 0);
                    j += 2;
                }
            }
            i = j;
            continue;
        }
        switch (c) {
        case '.': case ';': pause(&s, '.'); break;
        case '?': pause(&s, '?'); break;
        case '!': pause(&s, '!'); break;
        case ',': case ':': case '(': case ')': case '\n': case '\r': pause(&s, ','); break;
        case '-': if (i && t[i - 1] == ' ' && t[i + 1] == ' ') pause(&s, ','); break;
        case '&': say(&s, "and"); break;
        case '%': say(&s, "percent"); break;
        case '+': say(&s, "plus"); break;
        case '=': say(&s, "equals"); break;
        case '@': say(&s, "at"); break;
        case '/': say(&s, "slash"); break;
        }
        i++;
    }
    if (s.n >= cap && cap)                      /* cut short: still end the sentence */
        s.n = cap - 1;
    pause(&s, '.');
    return s.n;
}

/* ---- sounds to a wave ----
 * Fixed point: resonator gains are Q28, samples plain integers. */
#define Q 28
#define TWO_PI_Q28 1686629713LL                 /* 2 pi */

static int64_t mulq(int64_t a, int64_t b) { return (a * b) >> Q; }

static int64_t cosq(int64_t x)                  /* Q28 radians, 0..pi */
{
    const int64_t half = TWO_PI_Q28 / 4;
    bool neg = x > half;
    if (neg)
        x = 2 * half - x;
    int64_t x2 = mulq(x, x), t = 1LL << Q, sum = t;
    for (int k = 1; k <= 6; k++) {
        t = -mulq(t, x2) / ((2 * k - 1) * (2 * k));
        sum += t;
    }
    return neg ? -sum : sum;
}

static int64_t expq(int64_t x)                  /* e^-x, x >= 0 in Q28 */
{
    int halve = 0;
    while (x > 1LL << (Q - 1)) {
        x >>= 1;
        halve++;
    }
    int64_t t = 1LL << Q, sum = t;
    for (int k = 1; k <= 7; k++) {
        t = -mulq(t, x) / k;
        sum += t;
    }
    while (halve--)
        sum = mulq(sum, sum);
    return sum;
}

/* Balances, found by trying them on a speech recognizer (docs/SPEECH.md). */
#ifndef HISS
#define HISS 2                                  /* hisses against the buzz */
#endif
#ifndef PUFF
#define PUFF 80                                 /* breath after p, t, k, and in h */
#endif
#ifndef SLIDE
#define SLIDE 45                                /* ms from one sound's shape to the next's */
#endif
#ifndef LIFT
#define LIFT 95                                 /* how far the lips favour high notes, percent */
#endif
#ifndef GAIN
#define GAIN 8                                  /* the buzz */
#endif

struct reso { int64_t a, b, c, y1, y2; };

static void tune(struct reso *r, int f, int bw)
{
    if (f > SPEECH_RATE * 45 / 100)
        f = SPEECH_RATE * 45 / 100;
    int64_t e = expq(TWO_PI_Q28 / 2 * bw / SPEECH_RATE);
    r->c = -mulq(e, e);
    r->b = 2 * mulq(e, cosq(TWO_PI_Q28 * f / SPEECH_RATE));
    r->a = (1LL << Q) - r->b - r->c;
}

static int64_t run(struct reso *r, int64_t x)
{
    int64_t y = (r->a * x + r->b * r->y1 + r->c * r->y2) >> Q;
    r->y2 = r->y1;
    r->y1 = y;
    return y;
}

/* A sound as it will be said: its length in samples and what it aims at. */
struct seg { const struct sound *s; int len, stress, f[3], g[3]; };

static void aim(struct seg *o, const struct phone *p, int n, int i, int rate)
{
    const struct sound *s = &snd[p[i].ph];
    o->s = s;
    o->stress = p[i].stress;
    int ms = s->ms;
    int next = i + 1, prev = i - 1;
    while (next < n && snd[p[next].ph].name[0] == '-') next++;
    while (prev >= 0 && snd[p[prev].ph].name[0] == '-') prev--;
    const struct sound *a = next < n ? &snd[p[next].ph] : NULL, *b = prev >= 0 ? &snd[p[prev].ph] : NULL;
    if (s->kind == K_VOWEL) {
        if (o->stress)
            ms = ms * 125 / 100;
        if (a && (a->kind == K_STOP || a->kind == K_FRIC || a->kind == K_AFFR) && !a->voice)
            ms = ms * 85 / 100;                 /* "beat" is shorter than "bead" */
    } else if (s->kind != K_PAUSE && a && a->kind != K_VOWEL && a->kind != K_PAUSE && b && b->kind != K_VOWEL && b->kind != K_PAUSE) {
        ms = ms * 75 / 100;                     /* in the middle of a cluster */
    }
    if (s->kind != K_PAUSE)                     /* the last syllable before a pause is drawn out */
        for (int k = i + 1, v = s->kind == K_VOWEL; k < n; k++) {
            if (snd[p[k].ph].kind == K_VOWEL && v++)
                break;
            if (snd[p[k].ph].kind == K_VOWEL)
                break;
            if (snd[p[k].ph].ms && pause_kind(p[k].ph)) {
                ms = ms * 135 / 100;
                break;
            }
        }
    o->len = (int)((int64_t)ms * SPEECH_RATE / 1000 * 80 / rate);
    const struct sound *shape = s;
    if (s->kind == K_ASP)                       /* H is a whisper of the vowel after it */
        shape = a && a->f1 ? a : &snd[10];
    else if (s->kind == K_PAUSE)
        shape = b && b->f1 ? b : &snd[10];
    bool end = s->kind == K_PAUSE && shape->g1;
    o->f[0] = end ? shape->g1 : shape->f1;
    o->f[1] = end ? shape->g2 : shape->f2;
    o->f[2] = end ? shape->g3 : shape->f3;
    if ((s->name[0] == 'K' || s->name[0] == 'G') && !s->name[1] && a && a->f2)  /* made where the next sound is */
        o->f[1] = (a->f2 * 2 + 2000) / 3 + 100;
    bool moves = s->kind == K_VOWEL && s->g1;
    o->g[0] = moves ? s->g1 : o->f[0];
    o->g[1] = moves ? s->g2 : o->f[1];
    o->g[2] = moves ? s->g3 : o->f[2];
}

static int lerp(int a, int b, int t, int n) { return n <= 0 ? b : a + (int)((int64_t)(b - a) * t / n); }

/* How firmly a sound holds its shape against its neighbour's. */
static int hold(const struct sound *s)
{
    return s->kind == K_VOWEL ? 2 : s->kind == K_PAUSE || s->kind == K_ASP ? 1 : s->kind == K_GLIDE ? 4 : 3;
}

volatile bool speech_cancel;

uint32_t speech_sound(const struct phone *p, int n, const struct speech_voice *v, int rate, uint8_t *out, uint32_t cap)
{
    rate = rate < 50 ? 50 : rate > 250 ? 250 : rate;
    if (!out) {
        uint32_t total = 0;
        for (int i = 0; i < n; i++) {
            struct seg s;
            aim(&s, p, n, i, rate);
            total += (uint32_t)s.len;
        }
        return total;
    }
    struct reso form[5] = { 0 }, fric = { 0 };
    static const int bw[5] = { 70, 90, 130, 250, 300 };
    tune(&form[3], 3500 * (v->size + 100) / 200, bw[3]);
    tune(&form[4], 4500 * (v->size + 100) / 200, bw[4]);
    uint32_t o = 0, rng = 0x2545f491u, lfo = 0;
    int phase = 0, period = SPEECH_RATE / v->pitch;     /* where we are in the buzz */
    int amp_v = 0, amp_h = 0, amp_n = 0;                /* now, 0-100 in 1/256ths */
    int64_t last = 0, lastn = 0;
    int from_start = 0, phrase = 0, bump = 0;
    struct seg prev = { 0 }, cur = { 0 }, next = { 0 };
    for (int i = 0; i < n && o < cap && !speech_cancel; i++) {
        if (snd[p[i].ph].ms == 0)
            continue;
        if (!phrase) {                                  /* a new phrase: how long is it? */
            from_start = 0;
            for (int k = i; k < n; k++) {
                aim(&next, p, n, k, rate);
                if (pause_kind(p[k].ph) && next.len)
                    break;
                phrase += next.len;
            }
            phrase = MAX(phrase, 1);
        }
        aim(&cur, p, n, i, rate);
        int k = i + 1;
        while (k < n && !snd[p[k].ph].ms)
            k++;
        bool more = k < n;
        if (more)
            aim(&next, p, n, k, rate);
        else
            next = cur;
        char stop = '.';                                /* what ends this phrase */
        for (int j = i; j < n; j++)
            if (pause_kind(p[j].ph) && snd[p[j].ph].ms) {
                stop = snd[p[j].ph].name[0];
                break;
            }
        const struct sound *s = cur.s;
        /* at each edge, a shape between the two sounds', nearer the firmer */
        int in[3], ex[3], ha = prev.s ? hold(prev.s) : 0, hc = hold(s), hb = hold(next.s);
        for (int f = 0; f < 3; f++) {
            in[f] = ha ? (prev.g[f] * ha + cur.f[f] * hc) / (ha + hc) : cur.f[f];
            ex[f] = (cur.g[f] * hc + next.f[f] * hb) / (hc + hb);
        }
        int slide = MIN(SPEECH_RATE * SLIDE / 1000 * 80 / rate, cur.len / 2);
        /* a stop: shut, a burst, then breath if it's voiceless and a vowel follows */
        bool plosive = s->kind == K_STOP || s->kind == K_AFFR;
        int burst = s->kind == K_AFFR ? cur.len * 55 / 100 : MIN(SPEECH_RATE * (s->voice ? 8 : 14) / 1000, cur.len / 4);
        int puff = s->kind == K_STOP && !s->voice && (next.s->kind == K_VOWEL || next.s->kind == K_GLIDE || next.s->kind == K_PAUSE) &&
                   !(prev.s && prev.s->name[0] == 'S') ? MIN(SPEECH_RATE * 32 / 1000 * 80 / rate, cur.len / 3) : 0;
        int shut = plosive ? cur.len - burst - puff : 0;
        if (s->noise)
            tune(&fric, s->nf * (v->size + 200) / 300, s->nb);
        for (int t = 0; t < cur.len && o < cap; t++, o++) {
            if (t % 64 == 0) {                          /* the slow things: every 3 ms */
                for (int f = 0; f < 3; f++) {
                    int c = lerp(cur.f[f], cur.g[f], t, cur.len);
                    if (cur.g[f] != cur.f[f])           /* a glide lingers at each end */
                        c = t < cur.len / 4 ? cur.f[f] : t > cur.len * 3 / 4 ? cur.g[f]
                          : lerp(cur.f[f], cur.g[f], t - cur.len / 4, cur.len / 2);
                    if (t < slide)
                        c = lerp(in[f], c, t, slide);
                    else if (t > cur.len - slide)
                        c = lerp(c, ex[f], t - (cur.len - slide), slide);
                    int w = bw[f];
                    if (s->kind == K_NASAL) w = w * (f ? 3 : 1);
                    if (s->kind == K_ASP || puff) w = w * (f ? 1 : 3);
                    tune(&form[f], c * v->size / 100, w);
                }
                /* the tune: it falls along the phrase, bumps up on each stressed
                 * vowel, and ends down for a statement, up for a question */
                int want = s->kind == K_VOWEL && cur.stress ? 16 : 0;
                bump += (want * 256 - bump) / 16;
                int done = (int)((int64_t)from_start * 100 / phrase);
                int pct = 108 - done * 18 / 100 + bump / 256;
                if (done > 78)
                    pct += stop == '?' ? (done - 78) * 2 : stop == ',' ? (done - 78) / 2 : -(done - 78) * 6 / 10;
                pct = 100 + (pct - 100) * v->swing / 100;
                lfo += 64;
                int wob = (int)(lfo % 4000);
                wob = (wob < 2000 ? wob - 1000 : 3000 - wob) * v->wobble / 1000;
                period = SPEECH_RATE * 100 / MAX(100, v->pitch * (pct + wob));
                period = MAX(30, period);
            }
            int av = 0, ah = 0, an = 0;                 /* the loudness wanted: buzz, breath, hiss */
            if (plosive) {
                if (t < shut)
                    av = s->voice;
                else if (t < shut + burst)
                    an = s->noise;
                else
                    ah = PUFF;
            } else if (s->kind == K_ASP) {
                ah = PUFF;
            } else {
                av = s->voice;
                an = s->noise;
                if (s->kind == K_VOWEL && !cur.stress)
                    av = 80;
            }
            if (v->breath) {
                ah += av * v->breath / (v->breath == 100 ? 160 : 400);
                if (v->breath == 100)
                    av = 0;
            }
            int quick = plosive ? 40 : 160;             /* how fast each gets there */
            amp_v += (av * 256 - amp_v) / quick + (av * 256 > amp_v) - (av * 256 < amp_v);
            amp_h += (ah * 256 - amp_h) / quick + (ah * 256 > amp_h) - (ah * 256 < amp_h);
            amp_n += (an * 256 - amp_n) / quick + (an * 256 > amp_n) - (an * 256 < amp_n);
            rng ^= rng << 13;
            rng ^= rng >> 17;
            rng ^= rng << 5;
            int64_t hiss = (int)(rng >> 20) - 2048;
            /* the buzz: air let through for 60% of each beat, rising slowly
             * and shutting fast; its slope is what the mouth hears */
            if (++phase >= period)
                phase = 0;
            int open = period * 6 / 10;
            int64_t g = 0;
            if (phase < open) {
                int64_t u = (int64_t)phase * 1024 / open;
                g = (2 * u * 1024 - 3 * u * u) / 256;           /* the slope of u^2 - u^3 */
            }
            int64_t x = g * amp_v / 100 / 4 + hiss * amp_h / 100 / 3;
            if (s->voice && s->noise && phase >= open)
                hiss /= 2;                              /* a voiced hiss buzzes too */
            for (int f = 0; f < 5; f++)
                x = run(&form[f], x);
            int64_t lift = x - last * LIFT / 100;           /* the lips let high notes out better */
            last = x;
            int64_t nz = run(&fric, hiss * amp_n / 100);
            int64_t nh = nz - lastn;
            lastn = nz;
            int64_t y = (lift * GAIN + nh * HISS) / 5120;
            y = y > 100 ? 100 + (y - 100) / 8 : y < -100 ? -100 + (y + 100) / 8 : y;     /* bend, not clip */
            y = y > 127 ? 127 : y < -127 ? -127 : y;
            out[o] = (uint8_t)(128 + y);
        }
        if (s->kind == K_PAUSE)
            phrase = 0;
        else
            from_start += cur.len;
        prev = cur;
    }
    return o;
}
