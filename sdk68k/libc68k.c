/*
 * The few C library routines a 68k application built with the SDK needs,
 * and the application's QuickDraw globals (original code).
 */
#include "Mac.h"

QDGlobals qd;

void *memset(void *d, int c, unsigned long n)
{
    volatile unsigned char *p = d;          /* volatile: not turned back into a memset call */
    while (n--)
        *p++ = (unsigned char)c;
    return d;
}

void *memcpy(void *d, const void *s, unsigned long n)
{
    volatile unsigned char *p = d;
    const unsigned char *q = s;
    while (n--)
        *p++ = *q++;
    return d;
}

void *memmove(void *d, const void *s, unsigned long n)
{
    volatile unsigned char *p = d;
    const unsigned char *q = s;
    if (p < q) {
        while (n--)
            *p++ = *q++;
    } else {
        p += n;
        q += n;
        while (n--)
            *--p = *--q;
    }
    return d;
}

unsigned long strlen(const char *s)
{
    unsigned long n = 0;
    while (s[n])
        n++;
    return n;
}

void CopyCStringToPascal(const char *src, Str255 dst)
{
    unsigned long n = strlen(src);
    if (n > 255)
        n = 255;
    dst[0] = (unsigned char)n;
    memcpy(dst + 1, src, n);
}

/* Inside Macintosh: Text: the index-th string of 'STR#' strListID. */
void GetIndString(Str255 theString, short strListID, short index)
{
    theString[0] = 0;
    Handle h = GetResource('STR#', strListID);
    if (!h || !*h || index < 1)
        return;
    const unsigned char *p = (const unsigned char *)*h;
    short count = (short)(p[0] << 8 | p[1]);
    if (index > count)
        return;
    p += 2;
    while (--index)
        p += 1 + p[0];
    memcpy(theString, p, (unsigned long)p[0] + 1);
}
