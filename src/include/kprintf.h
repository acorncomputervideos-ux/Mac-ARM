#pragma once
#include "types.h"
extern bool kprintf_unlocked;
int  kprintf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
int  ksnprintf(char *buf, size_t n, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
int  kvsnprintf(char *buf, size_t n, const char *fmt, va_list ap);
/* Copy the most recent printed output (up to 64 KiB) into out; returns its length. */
size_t klog_copy(char *out, size_t cap);
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
void *memmove(void *d, const void *s, size_t n);
size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
int memcmp(const void *a, const void *b, size_t n);
