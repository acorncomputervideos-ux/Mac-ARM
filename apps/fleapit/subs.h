#pragma once
/* Subtitles from a .srt file beside the film (original code). */
#include "apps/common/letters.h"
enum { CUES = 6000, WORDS = 400 << 10 };
static struct { int32_t from, to, at; } cue[CUES];
static char words[WORDS];
static int ncues, nwords;
static int srt_time(const char **p, const char *end)    /* milliseconds, or -1 */
{
    const char *s = *p;
    int v[4] = { 0 }, n = 0;
    while (s < end && (*s == ' ' || *s == '\t'))
        s++;
    for (; n < 4; n++) {
        if (s >= end || *s < '0' || *s > '9')
            return -1;
        while (s < end && *s >= '0' && *s <= '9' && v[n] < 100000)
            v[n] = v[n] * 10 + *s++ - '0';
        if (n < 3 && (s >= end || (*s != ':' && *s != ',' && *s != '.')))
            break;
        s += n < 3;
    }
    *p = s;
    return n < 3 || v[0] > 99 || v[1] > 99 || v[2] > 99 || v[3] > 999 ? -1 : ((v[0] * 60 + v[1]) * 60 + v[2]) * 1000 + v[3];
}
static void subs_read(const char *d, int len)
{
    const char *p = d, *end = d + len;
    bool utf8 = true;
    ncues = nwords = 0;
    for (const uint8_t *s = (const uint8_t *)d, *e = s + len; s < e && utf8; s++)
        if (*s >= 0x80) {
            int n = *s >= 0xf0 ? 3 : *s >= 0xe0 ? 2 : *s >= 0xc2 ? 1 : 9;
            for (; n && utf8; n--)
                utf8 = n < 9 && ++s < e && (*s & 0xc0) == 0x80;
        }
    while (p < end && ncues < CUES) {
        const char *eol = p;
        while (eol < end && *eol != '\n' && *eol != '\r')
            eol++;
        const char *q = p;
        int a = srt_time(&q, eol), b = -1;
        if (a >= 0) {
            while (q < eol && (*q == ' ' || *q == '-' || *q == '>'))
                q++;
            b = srt_time(&q, eol);
        }
        p = eol;
        if (p < end && *p == '\r')
            p++;
        if (p < end && *p == '\n')
            p++;
        if (b <= a)
            continue;
        int at = nwords, line = 0;      /* its words, up to an empty line */
        while (p < end && nwords < WORDS - 8) {
            if (*p == '\r') {
                p++;
                continue;
            }
            if (*p == '\n') {
                p++;
                if (!line)
                    break;
                line = 0;
                words[nwords++] = '\n';
                continue;
            }
            line++;
            if (*p == '<' || (*p == '{' && p + 1 < end && p[1] == '\\')) {      /* how it should look: as we please */
                char stop = *p == '<' ? '>' : '}';
                const char *s = p;
                while (s < end && *s != stop && *s != '\n')
                    s++;
                if (s < end && *s == stop) {
                    p = s + 1;
                    continue;
                }
            }
            uint32_t c = (uint8_t)*p++;
            if (c >= 0x80 && utf8) {
                int n = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : 1;
                c &= 0x3fu >> n;
                for (; n; n--)
                    c = c << 6 | ((uint8_t)*p++ & 63);
            }
            if (c != 0xfeff)
                nwords += tk_put_roman(words + nwords, c);
        }
        while (nwords > at && words[nwords - 1] == '\n')
            nwords--;
        words[nwords++] = 0;
        if (words[at])
            cue[ncues].from = a, cue[ncues].to = b, cue[ncues++].at = at;
        else
            nwords = at;
    }
}
static const char *subs_at(int ms)      /* what is being said, or NULL */
{
    static int last;
    if (last >= ncues || cue[last].from > ms)
        last = 0;
    for (int i = last; i < ncues && cue[i].from <= ms; i++)
        if (ms < cue[i].to) {
            last = i;
            return words + cue[i].at;
        }
    return NULL;
}
