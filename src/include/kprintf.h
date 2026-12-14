#pragma once
#include "types.h"
extern bool kprintf_unlocked;
int  kprintf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
int  ksnprintf(char *buf, size_t n, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
/* The kernel log (the last 32 KB printed): klog_pos is how many bytes have
 * ever been printed; klog_copy copies from position `from` (or the oldest
 * kept) up to `cap` bytes, the newest ones, and says where they start.
 * Native applications get both (the Console). */
uint32_t klog_pos(void);
uint32_t klog_copy(uint32_t from, char *out, uint32_t cap, uint32_t *start);
int  kvsnprintf(char *buf, size_t n, const char *fmt, va_list ap);
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
void *memmove(void *d, const void *s, size_t n);
size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
int memcmp(const void *a, const void *b, size_t n);
