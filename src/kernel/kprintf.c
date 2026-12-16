/* Minimal freestanding printf family plus the libc routines the
 * compiler may emit calls to. */
#include "kprintf.h"
#include "uart.h"
#include "spinlock.h"
#include "mmu.h"

static spinlock_t print_lock = SPINLOCK_INIT("print");
bool kprintf_unlocked;   /* set when panicking: never wait for the lock */

void *memset(void *d, int c, size_t n)
{
    uint8_t *p = d;
    while (n--)
        *p++ = (uint8_t)c;
    return d;
}

void *memcpy(void *d, const void *s, size_t n)
{
    uint8_t *dp = d;
    const uint8_t *sp = s;
    while (n--)
        *dp++ = *sp++;
    return d;
}

void *memmove(void *d, const void *s, size_t n)
{
    uint8_t *dp = d;
    const uint8_t *sp = s;
    if (dp <= sp || dp >= sp + n)
        return memcpy(d, s, n);
    while (n--)
        dp[n] = sp[n];
    return d;
}

size_t strlen(const char *s)
{
    size_t n = 0;
    while (s[n])
        n++;
    return n;
}

/* The last KLOG_SIZE characters printed, kept so that a log can be saved
 * to the card on a machine with no serial cable (klog_copy). */
#define KLOG_SIZE 65536
static char klog[KLOG_SIZE];
static uint64_t klog_total;

static void klog_put(char c) { klog[klog_total++ % KLOG_SIZE] = c; }

size_t klog_copy(char *out, size_t cap)
{
    bool lock = !kprintf_unlocked && mmu_enabled();
    if (lock)
        spin_lock(&print_lock);
    uint64_t total = klog_total;
    size_t n = total < KLOG_SIZE ? (size_t)total : KLOG_SIZE;
    if (n > cap)
        n = cap;
    uint64_t start = total - n;
    for (size_t i = 0; i < n; i++)
        out[i] = klog[(start + i) % KLOG_SIZE];
    if (lock)
        spin_unlock(&print_lock);
    return n;
}

struct out {
    char *buf;
    size_t cap, len;
};

static void emit(struct out *o, char c)
{
    if (o->buf) {
        if (o->len + 1 < o->cap)
            o->buf[o->len] = c;
    } else {
        uart_putc(c);
        klog_put(c);
    }
    o->len++;
}

static void emit_num(struct out *o, uint64_t v, unsigned base, bool neg,
                     int width, char pad, bool upper)
{
    char tmp[24];
    const char *digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    int n = 0;
    do {
        tmp[n++] = digits[v % base];
        v /= base;
    } while (v);
    if (neg)
        tmp[n++] = '-';
    while (width-- > n)
        emit(o, pad);
    while (n)
        emit(o, tmp[--n]);
}

static int format(struct out *o, const char *fmt, va_list ap)
{
    for (; *fmt; fmt++) {
        if (*fmt != '%') {
            emit(o, *fmt);
            continue;
        }
        fmt++;
        char pad = ' ';
        int width = 0, lng = 0;
        bool left = false;
        if (*fmt == '-') {
            left = true;
            fmt++;
        }
        if (*fmt == '0') {
            pad = '0';
            fmt++;
        }
        while (*fmt >= '0' && *fmt <= '9')
            width = width * 10 + (*fmt++ - '0');
        while (*fmt == 'l') {
            lng++;
            fmt++;
        }
        if (*fmt == 'z') {
            lng = 2;
            fmt++;
        }
        switch (*fmt) {
        case 'd': case 'i': {
            int64_t v = lng ? va_arg(ap, int64_t) : va_arg(ap, int);
            emit_num(o, v < 0 ? -(uint64_t)v : (uint64_t)v, 10, v < 0, width, pad, false);
            break;
        }
        case 'u':
            emit_num(o, lng ? va_arg(ap, uint64_t) : va_arg(ap, unsigned), 10, false, width, pad, false);
            break;
        case 'x': case 'X':
            emit_num(o, lng ? va_arg(ap, uint64_t) : va_arg(ap, unsigned), 16, false, width, pad, *fmt == 'X');
            break;
        case 'p':
            emit(o, '0'); emit(o, 'x');
            emit_num(o, (uintptr_t)va_arg(ap, void *), 16, false, 8, '0', false);
            break;
        case 'c':
            emit(o, (char)va_arg(ap, int));
            break;
        case 's': {
            const char *s = va_arg(ap, const char *);
            if (!s)
                s = "(null)";
            int len = (int)strlen(s);
            if (!left)
                for (; width > len; width--)
                    emit(o, ' ');
            while (*s)
                emit(o, *s++);
            for (; width > len; width--)
                emit(o, ' ');
            break;
        }
        case '%':
            emit(o, '%');
            break;
        default:
            emit(o, '%');
            emit(o, *fmt);
            break;
        }
    }
    return (int)o->len;
}

int kvsnprintf(char *buf, size_t n, const char *fmt, va_list ap)
{
    struct out o = { buf, n, 0 };
    int r = format(&o, fmt, ap);
    if (n)
        buf[o.len < n ? o.len : n - 1] = 0;
    return r;
}

int ksnprintf(char *buf, size_t n, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int r = kvsnprintf(buf, n, fmt, ap);
    va_end(ap);
    return r;
}

int kprintf(const char *fmt, ...)
{
    struct out o = { NULL, 0, 0 };
    /* Spinlocks use exclusive accesses, which need the MMU and caches on. */
    bool lock = !kprintf_unlocked && mmu_enabled();
    if (lock)
        spin_lock(&print_lock);
    va_list ap;
    va_start(ap, fmt);
    int r = format(&o, fmt, ap);
    va_end(ap);
    if (lock)
        spin_unlock(&print_lock);
    return r;
}

int strcmp(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return (unsigned char)*a - (unsigned char)*b;
}

int memcmp(const void *a, const void *b, size_t n)
{
    const uint8_t *x = a, *y = b;
    for (; n; n--, x++, y++)
        if (*x != *y)
            return *x - *y;
    return 0;
}
