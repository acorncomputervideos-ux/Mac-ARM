#pragma once
/* Part of the little C library for the Doom engine (original; libc.c). */
#include <stddef.h>
void *malloc(size_t n);
void *calloc(size_t n, size_t size);
void *realloc(void *p, size_t n);
void free(void *p);
_Noreturn void exit(int code);
int atoi(const char *s);
#define atof atoi                       /* no floating point in Ninefold's programs */
char *getenv(const char *name);
int system(const char *command);
int abs(int v);
