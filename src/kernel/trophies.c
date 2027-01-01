/* What has been won, and the file it is kept in: see trophies.h. No disk and
 * no screen here, so that tests/host/test_trophies.c can try all of it. */
#include "trophies.h"
#include "kprintf.h"

static struct won { char game[TROPHY_NAME], title[TROPHY_TITLE]; int n; uint32_t when; } won[TROPHIES];
static struct best { char game[TROPHY_NAME]; int32_t value; uint32_t when; } best[SCORES];
static int nwon, nbest;

static bool fit(const char *s, int cap)                /* a name that can be a part of a line */
{
    int n = 0;
    for (; s && s[n]; n++)
        if (n >= cap - 1 || (uint8_t)s[n] < 32)
            return false;
    return n > 0;
}

bool trophy_give(const char *game, int n, const char *title, uint32_t when)
{
    if (!fit(game, TROPHY_NAME) || !fit(title, TROPHY_TITLE) || n < 0 || n > 99)
        return false;
    for (int i = 0; i < nwon; i++)
        if (won[i].n == n && !strcmp(won[i].game, game))
            return false;
    if (nwon == TROPHIES)
        return false;
    struct won *w = &won[nwon++];
    ksnprintf(w->game, sizeof w->game, "%s", game);
    ksnprintf(w->title, sizeof w->title, "%s", title);
    w->n = n, w->when = when;
    return true;
}

/* A game's scores stand together, the best of them first. */
int trophy_score(const char *game, int32_t value, bool lowest, uint32_t when)
{
    if (!fit(game, TROPHY_NAME))
        return 0;
    int from = 0, of = 0, at = 0;
    while (from < nbest && strcmp(best[from].game, game))
        from++;
    while (from + of < nbest && !strcmp(best[from + of].game, game))
        of++;
    while (at < of && (lowest ? best[from + at].value < value : best[from + at].value > value))
        at++;
    if (at < of && best[from + at].value == value)      /* the same again: the first to do it keeps it */
        return 0;
    if (at == SCORES_EACH || (of < SCORES_EACH && nbest == SCORES))
        return 0;
    if (of == SCORES_EACH)
        of--;                                           /* the last of them goes */
    else
        memmove(best + from + of + 1, best + from + of, (size_t)(nbest++ - from - of) * sizeof best[0]);
    memmove(best + from + at + 1, best + from + at, (size_t)(of - at) * sizeof best[0]);
    struct best *b = &best[from + at];
    ksnprintf(b->game, sizeof b->game, "%s", game);
    b->value = value, b->when = when;
    return at + 1;
}

/* ---- the file ---- */
static bool field(const char **p, const char *e, char *to, int cap)
{
    const char *s = *p;
    int n = 0;
    if (s > e)
        return false;
    for (; s < e && *s != '\t'; s++) {
        if (n == cap - 1 || (uint8_t)*s < 32)
            return false;
        to[n++] = *s;
    }
    to[n] = 0;
    *p = s + 1;
    return n > 0;
}
static bool number(const char **p, const char *e, int64_t *v)
{
    char t[16];
    if (!field(p, e, t, sizeof t))
        return false;
    bool minus = t[0] == '-';
    *v = 0;
    for (const char *s = t + minus; *s; s++) {
        if (*s < '0' || *s > '9')
            return false;
        *v = *v * 10 + *s - '0';
    }
    if (minus)
        *v = -*v;
    return t[minus] != 0;
}
bool trophies_read(const char *text, uint32_t n)
{
    bool good = true;
    nwon = nbest = 0;
    for (const char *p = text, *end = text + n; p < end;) {
        const char *e = p;
        while (e < end && *e != '\n' && *e != '\r')
            e++;
        char kind[12], game[TROPHY_NAME], title[TROPHY_TITLE];
        int64_t v, when;
        if (e > p) {
            const char *s = p;
            if (!field(&s, e, kind, sizeof kind) || !field(&s, e, game, sizeof game) || !number(&s, e, &v) || !number(&s, e, &when) || when < 0 || when > 0xffffffffll) {
                good = false;
            } else if (!strcmp(kind, "trophy")) {
                good &= v >= 0 && v <= 99 && field(&s, e, title, sizeof title) && trophy_give(game, (int)v, title, (uint32_t)when);
            } else if (!strcmp(kind, "score") && v >= INT32_MIN && v <= INT32_MAX && nbest < SCORES) {
                /* as they were written: the best first, whichever way that is */
                int of = 0;
                for (int i = 0; i < nbest; i++)
                    of += !strcmp(best[i].game, game);
                if (of < SCORES_EACH && (!of || !strcmp(best[nbest - 1].game, game))) {
                    struct best *b = &best[nbest++];
                    ksnprintf(b->game, sizeof b->game, "%s", game);
                    b->value = (int32_t)v, b->when = (uint32_t)when;
                } else {
                    good = false;
                }
            } else {
                good = false;
            }
        }
        p = e + 1;
    }
    return good;
}
uint32_t trophies_write(char *to, uint32_t room)
{
    uint32_t n = 0;
    char line[128];
    for (int i = 0; i < nwon + nbest; i++) {
        if (i < nwon)
            ksnprintf(line, sizeof line, "trophy\t%s\t%d\t%u\t%s\n", won[i].game, won[i].n, won[i].when, won[i].title);
        else
            ksnprintf(line, sizeof line, "score\t%s\t%d\t%u\n", best[i - nwon].game, best[i - nwon].value, best[i - nwon].when);
        uint32_t k = (uint32_t)strlen(line);
        if (n + k > room)
            break;
        memcpy(to + n, line, k);
        n += k;
    }
    return n;
}
