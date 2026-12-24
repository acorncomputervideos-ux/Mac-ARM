#pragma once
/* Part of the little C library for the Doom engine (original; libc.c). */
#include <stdarg.h>
#include <stddef.h>
typedef struct doom_file FILE;
enum { SEEK_SET, SEEK_CUR, SEEK_END };
#define EOF (-1)
#define stdin ((FILE *)0)
#define stdout ((FILE *)0)
#define stderr ((FILE *)0)
#define printf doom_printf
#define fprintf doom_fprintf
#define vfprintf doom_vfprintf
#define snprintf doom_snprintf
#define vsnprintf doom_vsnprintf
#define sscanf doom_sscanf
#define fscanf doom_fscanf
#define puts doom_puts
#define putchar doom_putchar
int printf(const char *f, ...);
int fprintf(FILE *o, const char *f, ...);
int vfprintf(FILE *o, const char *f, va_list a);
int snprintf(char *out, size_t cap, const char *f, ...);
int vsnprintf(char *out, size_t cap, const char *f, va_list a);
int sscanf(const char *s, const char *f, ...);
int fscanf(FILE *i, const char *f, ...);
int puts(const char *s);
int putchar(int c);
FILE *fopen(const char *path, const char *mode);
int fclose(FILE *f);
size_t fread(void *p, size_t size, size_t n, FILE *f);
size_t fwrite(const void *p, size_t size, size_t n, FILE *f);
int fseek(FILE *f, long off, int from);
long ftell(FILE *f);
int feof(FILE *f);
int fflush(FILE *f);
int remove(const char *path);
int rename(const char *from, const char *to);
