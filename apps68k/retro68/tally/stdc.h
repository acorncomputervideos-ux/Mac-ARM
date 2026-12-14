/*
 * The C library calls Tally makes, declared here rather than taken from
 * Retro68's own headers (newlib's), so that they are StdCLib's: the FILE
 * of the classic Mac OS C library, 24 bytes each in _iob[], with stdin,
 * stdout and stderr its first three. Original.
 */
#ifndef TALLY_STDC_H
#define TALLY_STDC_H
#include <stddef.h>

typedef struct { int cnt; unsigned char *ptr, *base, *end; unsigned short size, flag, file; } FILE;
extern FILE _iob[];
extern int errno;
#define stdout (&_iob[1])
#define EOF (-1)
#define SEEK_SET 0

typedef unsigned long time_t;
struct tm { int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year, tm_wday, tm_yday, tm_isdst; };

int sprintf(char *, const char *, ...);
int printf(const char *, ...);
int fprintf(FILE *, const char *, ...);
int sscanf(const char *, const char *, ...);
FILE *fopen(const char *, const char *);
int fclose(FILE *);
char *fgets(char *, int, FILE *);
int fseek(FILE *, long, int);
long ftell(FILE *);
int remove(const char *);
double strtod(const char *, char **);
void qsort(void *, size_t, size_t, int (*)(const void *, const void *));
void *bsearch(const void *, const void *, size_t, size_t, int (*)(const void *, const void *));
void *malloc(size_t);
void free(void *);
size_t strlen(const char *);
int memcmp(const void *, const void *, size_t);
void *memset(void *, int, size_t);
char *strcpy(char *, const char *);
char *strcat(char *, const char *);
char *strerror(int);
void *memcpy(void *, const void *, size_t);
time_t time(time_t *);
struct tm *localtime(const time_t *);
size_t strftime(char *, size_t, const char *, const struct tm *);
#endif
