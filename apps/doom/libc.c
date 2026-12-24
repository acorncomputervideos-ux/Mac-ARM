/*
 * The little C library the Doom engine needs, over Ninefold's File and
 * Memory Managers (original). The text part is also built on its own for
 * tests/host/test_doom.c (LIBC_TEXT_ONLY).
 */
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* ---- printing ---- */
int doom_vsnprintf(char *out, size_t cap, const char *f, va_list a)
{
    size_t n = 0;
#define PUT(c) do { if (n + 1 < cap) out[n] = (char)(c); n++; } while (0)
    for (; *f; f++) {
        if (*f != '%') {
            PUT(*f);
            continue;
        }
        bool left = false, zero = false, plus = false, space = false;
        for (f++;; f++)
            if (*f == '-') left = true;
            else if (*f == '0') zero = true;
            else if (*f == '+') plus = true;
            else if (*f == ' ') space = true;
            else if (*f != '#') break;
        int wide = 0, prec = -1, big = 0;
        if (*f == '*') {
            wide = va_arg(a, int), f++;
            if (wide < 0)
                left = true, wide = -wide;
        } else {
            while (*f >= '0' && *f <= '9')
                wide = wide * 10 + *f++ - '0';
        }
        if (*f == '.') {
            prec = 0;
            if (*++f == '*')
                prec = va_arg(a, int), f++;
            else
                while (*f >= '0' && *f <= '9')
                    prec = prec * 10 + *f++ - '0';
        }
        for (; *f == 'l' || *f == 'z' || *f == 'h'; f++)
            big |= *f != 'h';
        char tmp[24];
        const char *s = tmp;
        int len = 0, digits = 0;
        char sign = 0;
        switch (*f) {
        case 'c':
            tmp[len++] = (char)va_arg(a, int);
            break;
        case 's':
            s = va_arg(a, const char *);
            if (!s)
                s = "(null)";
            while ((prec < 0 || len < prec) && s[len])
                len++;
            zero = false;
            break;
        case 'd': case 'i': case 'f':   /* (a float is an int here) */
        case 'u': case 'x': case 'X': case 'o': case 'p': {
            uint64_t v;
            unsigned base = *f == 'x' || *f == 'X' || *f == 'p' ? 16 : *f == 'o' ? 8 : 10;
            if (*f == 'd' || *f == 'i' || *f == 'f') {
                int64_t i = big ? va_arg(a, long) : va_arg(a, int);
                sign = i < 0 ? '-' : plus ? '+' : space ? ' ' : 0;
                v = i < 0 ? 0 - (uint64_t)i : (uint64_t)i;
            } else {
                v = *f == 'p' ? (uint64_t)(uintptr_t)va_arg(a, void *) : big ? va_arg(a, unsigned long) : va_arg(a, unsigned);
            }
            char *e = tmp + sizeof tmp;
            do
                *--e = (*f == 'X' ? "0123456789ABCDEF" : "0123456789abcdef")[v % base];
            while (v /= base);
            s = e;
            len = (int)(tmp + sizeof tmp - e);
            digits = *f == 'f' ? 0 : prec;
            if (prec >= 0)
                zero = false;
            break;
        }
        case 0:
            f--;
            continue;
        default:
            PUT(*f);
            continue;
        }
        int pad = digits > len ? digits - len : 0, room = wide - len - pad - (sign != 0);
        if (zero && !left && room > 0)
            pad += room, room = 0;
        for (; !left && room > 0; room--)
            PUT(' ');
        if (sign)
            PUT(sign);
        while (pad-- > 0)
            PUT('0');
        for (int i = 0; i < len; i++)
            PUT(s[i]);
        for (; room > 0; room--)
            PUT(' ');
    }
    if (cap)
        out[n < cap ? n : cap - 1] = 0;
    return (int)n;
}

/* ---- reading: %d %i %x %o %s %[^...] and widths ---- */
struct from { const char *s; int (*next)(void *); void *arg; int c; };  /* a string, or something that gives characters */
static int look(struct from *i) { return i->next ? i->c : (uint8_t)*i->s; }
static void step(struct from *i)
{
    if (i->next)
        i->c = i->next(i->arg);
    else if (*i->s)
        i->s++;
}
static bool gap(int c) { return c == ' ' || (c >= 9 && c <= 13); }
static int scan(struct from *in, const char *f, va_list a)
{
    int got = 0;
    for (; *f; f++) {
        if (gap(*f)) {
            while (gap(look(in)))
                step(in);
            continue;
        }
        if (*f != '%') {
            if (look(in) != (uint8_t)*f)
                return got;
            step(in);
            continue;
        }
        int wide = 0;
        for (f++; *f >= '0' && *f <= '9'; f++)
            wide = wide * 10 + *f - '0';
        wide = wide ? wide : 1 << 30;
        if (*f == 's' || *f == '[') {
            char stop = 0;
            if (*f == '[') {            /* only [^c] */
                stop = f[2];
                f += 3;
            } else {
                while (gap(look(in)))
                    step(in);
            }
            char *to = va_arg(a, char *);
            int n = 0;
            for (int c; n < wide && (c = look(in)) > 0 && (stop ? c != stop : !gap(c)); step(in))
                to[n++] = (char)c;
            to[n] = 0;
            if (!n)
                return got ? got : look(in) > 0 ? 0 : -1;
            got++;
            continue;
        }
        while (gap(look(in)))
            step(in);
        int base = *f == 'x' ? 16 : *f == 'o' ? 8 : *f == 'i' ? 0 : 10;
        bool neg = look(in) == '-', any = false;
        if (neg || look(in) == '+')
            step(in);
        if (look(in) == '0' && (!base || base == 16)) {
            step(in);
            any = true;
            if ((look(in) | 32) == 'x')
                step(in), base = 16;
            else if (!base)
                base = 8;
        }
        base = base ? base : 10;
        uint32_t v = 0;
        for (;; step(in)) {
            int c = look(in), d = c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : 99;
            if (d >= base)
                break;
            v = v * (uint32_t)base + (uint32_t)d;
            any = true;
        }
        if (!any)
            return got;
        *va_arg(a, int *) = neg ? (int)(0 - v) : (int)v;
        got++;
    }
    return got;
}
int doom_vsscanf(const char *s, const char *f, va_list a)
{
    struct from in = { s, 0, 0, 0 };
    return scan(&in, f, a);
}

#ifndef LIBC_TEXT_ONLY
#include "ninefold.h"
#include "libc/stdio.h"
#include "port.h"

int errno;
int doom_snprintf(char *out, size_t cap, const char *f, ...)
{
    va_list a;
    va_start(a, f);
    int n = doom_vsnprintf(out, cap, f, a);
    va_end(a);
    return n;
}
int doom_sscanf(const char *s, const char *f, ...)
{
    va_list a;
    va_start(a, f);
    int n = doom_vsscanf(s, f, a);
    va_end(a);
    return n;
}
int doom_puts(const char *s) { port_say(s); port_say("\n"); return 0; }
int doom_putchar(int c) { char t[2] = { (char)c, 0 }; port_say(t); return c; }

/* ---- strings ---- */
static int low(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
int strncmp(const char *a, const char *b, size_t n)
{
    for (; n; n--, a++, b++)
        if (*a != *b || !*a)
            return (uint8_t)*a - (uint8_t)*b;
    return 0;
}
int strncasecmp(const char *a, const char *b, size_t n)
{
    for (; n; n--, a++, b++)
        if (low((uint8_t)*a) != low((uint8_t)*b) || !*a)
            return low((uint8_t)*a) - low((uint8_t)*b);
    return 0;
}
int strcasecmp(const char *a, const char *b) { return strncasecmp(a, b, (size_t)-1); }
char *strcpy(char *to, const char *from) { return memcpy(to, from, strlen(from) + 1); }
char *strncpy(char *to, const char *from, size_t n)
{
    size_t i = 0;
    for (; i < n && from[i]; i++)
        to[i] = from[i];
    for (; i < n; i++)
        to[i] = 0;
    return to;
}
char *strcat(char *to, const char *from) { strcpy(to + strlen(to), from); return to; }
char *strrchr(const char *s, int c)
{
    const char *at = 0;
    for (;; s++) {
        if (*s == (char)c)
            at = s;
        if (!*s)
            return (char *)(uintptr_t)at;
    }
}
char *strchr(const char *s, int c)
{
    for (; *s != (char)c; s++)
        if (!*s)
            return 0;
    return (char *)(uintptr_t)s;
}
char *strstr(const char *s, const char *w)
{
    size_t n = strlen(w);
    for (;; s++) {
        if (!strncmp(s, w, n))
            return (char *)(uintptr_t)s;
        if (!*s)
            return 0;
    }
}
int atoi(const char *s) { int v = 0; doom_sscanf(s, "%d", &v); return v; }
int abs(int v) { return v < 0 ? -v : v; }
char *getenv(const char *name) { (void)name; return 0; }
int system(const char *c) { (void)c; return -1; }
int usleep(unsigned us) { (void)us; port_sleep(); return 0; }
_Noreturn void exit(int code) { (void)code; port_leave(0); }

/* ---- memory: each block has its Ptr and its length 16 bytes before it ---- */
void *malloc(size_t n)
{
    if (n > 60u << 20)
        return 0;
    Ptr p = NewPtr((Size)(n + 32));
    if (!p)
        return 0;
    uint32_t at = (p + 31) & ~15u;
    uint32_t *head = (uint32_t *)(void *)Gn(at - 16, (uint32_t)n + 16);
    head[0] = p, head[1] = (uint32_t)n;
    return head + 4;
}
void free(void *p) { if (p) DisposePtr(((uint32_t *)p)[-4]); }
void *calloc(size_t n, size_t size)
{
    void *p = malloc(n * size);
    if (p)
        memset(p, 0, n * size);
    return p;
}
void *realloc(void *p, size_t n)
{
    void *q = malloc(n);
    if (q && p) {
        memcpy(q, p, MIN((size_t)((uint32_t *)p)[-3], n));
        free(p);
    }
    return q;
}
char *strdup(const char *s)
{
    char *p = malloc(strlen(s) + 1);
    return p ? strcpy(p, s) : 0;
}

/* ---- files ---- */
struct doom_file {
    int16_t ref;
    bool writes, end;
    int32_t at, from, len;              /* the mark; what part of the file buf has (read), or is to be written at */
    uint8_t buf[8192];
};
/* A path from the top is itself. Any other is a file of ours: settings,
 * and saved games, which have the game's name in front. */
static OSErr place(const char *path, FSSpec *spec)
{
    char p[256];
    if (*path == '/')
        return NFPathToSpec(path, spec);
    const char *leaf = strrchr(path, '/') ? strrchr(path, '/') + 1 : path;
    ksnprintf(p, sizeof p, "/boot/ninefold/Preferences/Ninefold Doom/%s%s", strstr(path, "save") || strstr(leaf, ".dsg") ? port_saves : "", leaf);
    return NFPathToSpec(p, spec);
}
int mkdir(const char *path, int mode) { (void)path, (void)mode; return 0; }     /* doom.c makes the one there is */
static void settle(FILE *f)             /* what is waiting is written */
{
    if (f->writes && f->len) {
        int32_t n = f->len;
        SetFPos(f->ref, fsFromStart, f->from);
        if (FSWrite(f->ref, &n, f->buf) != noErr)
            f->end = true;
    }
    f->len = 0;
}
FILE *fopen(const char *path, const char *mode)
{
    FSSpec spec;
    int16_t ref;
    bool w = *mode == 'w';
    OSErr e = place(path, &spec);
    errno = 2;                          /* ENOENT */
    if (w && (e == noErr || e == fnfErr)) {
        e = FSpCreate(&spec, FOUR_CC('N', 'f', 'D', 'm'), FOUR_CC('s', 'a', 'v', 'e'), smSystemScript);
        e = e == dupFNErr ? noErr : e;
    }
    if (e != noErr || FSpOpenDF(&spec, w ? fsRdWrPerm : fsRdPerm, &ref) != noErr)
        return 0;
    if (w)
        SetEOF(ref, 0);
    FILE *f = malloc(sizeof *f);
    if (!f) {
        FSClose(ref);
        return 0;
    }
    f->ref = ref, f->writes = w, f->end = false, f->at = f->from = f->len = 0;
    return f;
}
int fclose(FILE *f)
{
    settle(f);
    bool bad = f->writes && f->end;
    FSClose(f->ref);
    free(f);
    return bad ? EOF : 0;
}
static int32_t file_read(int16_t ref, int32_t at, void *to, int32_t n)
{
    if (SetFPos(ref, fsFromStart, at) != noErr)
        return 0;
    OSErr e = FSRead(ref, &n, to);
    return e == noErr || e == eofErr ? n : 0;
}
size_t fread(void *p, size_t size, size_t n, FILE *f)
{
    int32_t want = (int32_t)(size * n), got = 0;
    if (want <= 0)
        return 0;
    while (got < want) {
        int32_t in = f->at - f->from, k = want - got;
        if (in >= 0 && in < f->len) {
            k = MIN(k, f->len - in);
            memcpy((uint8_t *)p + got, f->buf + in, (size_t)k);
        } else if (k >= (int32_t)sizeof f->buf) {
            k = file_read(f->ref, f->at, (uint8_t *)p + got, k);
        } else {
            f->from = f->at;
            f->len = file_read(f->ref, f->at, f->buf, sizeof f->buf);
            if (f->len)
                continue;
            k = 0;
        }
        if (k <= 0) {
            f->end = true;
            break;
        }
        got += k, f->at += k;
    }
    return (size_t)got / size;
}
size_t fwrite(const void *p, size_t size, size_t n, FILE *f)
{
    int32_t want = (int32_t)(size * n);
    if (!f->writes)
        return 0;
    for (int32_t done = 0; done < want;) {
        if (f->len == (int32_t)sizeof f->buf || f->at != f->from + f->len)
            settle(f);
        if (!f->len)
            f->from = f->at;
        int32_t k = MIN(want - done, (int32_t)sizeof f->buf - f->len);
        memcpy(f->buf + f->len, (const uint8_t *)p + done, (size_t)k);
        f->len += k, f->at += k, done += k;
    }
    return f->end ? 0 : n;
}
int fseek(FILE *f, long off, int from)
{
    int32_t end = 0;
    if (from == SEEK_END) {
        if (f->writes)
            settle(f);
        GetEOF(f->ref, &end);
    }
    f->at = (int32_t)off + (from == SEEK_CUR ? f->at : end);
    f->end = false;
    return 0;
}
long ftell(FILE *f) { return f->at; }
int feof(FILE *f) { return f->end; }
int fflush(FILE *f) { if (f) settle(f); return 0; }
int remove(const char *path)
{
    FSSpec s;
    return place(path, &s) != noErr || FSpDelete(&s) != noErr ? -1 : 0;
}
int rename(const char *from, const char *to)
{
    FSSpec a, b;
    OSErr e = place(to, &b);
    if (place(from, &a) != noErr || (e != noErr && e != fnfErr))
        return -1;
    return FSpRename(&a, b.name) != noErr ? -1 : 0;
}
int doom_vfprintf(FILE *o, const char *f, va_list a)
{
    char t[1024];
    int n = doom_vsnprintf(t, sizeof t, f, a);
    if (o)
        fwrite(t, 1, strlen(t), o);
    else
        port_say(t);
    return n;
}
int doom_fprintf(FILE *o, const char *f, ...)
{
    va_list a;
    va_start(a, f);
    int n = doom_vfprintf(o, f, a);
    va_end(a);
    return n;
}
int doom_printf(const char *f, ...)
{
    va_list a;
    va_start(a, f);
    int n = doom_vfprintf(0, f, a);
    va_end(a);
    return n;
}
static int next_of(void *p)
{
    uint8_t c;
    return fread(&c, 1, 1, p) == 1 ? c : -1;
}
int doom_fscanf(FILE *i, const char *f, ...)
{
    struct from in = { 0, next_of, i, next_of(i) };
    va_list a;
    va_start(a, f);
    int n = scan(&in, f, a);
    va_end(a);
    if (in.c >= 0)                      /* the one looked at but not taken */
        i->at--;
    return n;
}
#endif
