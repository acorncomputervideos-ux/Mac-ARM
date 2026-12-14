#pragma once
/*
 * StdCLib for PowerPC applications: Ninefold's own implementation of the
 * ANSI C library that classic PowerPC programs import from the shared
 * library called "StdCLib". Original code, written from the C standard
 * (ANSI X3.159-1989 / ISO 9899:1990) and Apple's published description
 * of the PowerPC calling conventions ("Mac OS Runtime Architectures").
 * No Apple code, and none of any other C library.
 *
 * It works on the application's memory (big-endian, as the PowerPC sees
 * it) and asks the host (src/mac68k/stdclib.inc in Ninefold, a model in
 * the host test) for memory, files, the console, the clock and calls back
 * into PowerPC code. It has no floating-point arithmetic of its own: the
 * kernel has none, so doubles are handled as their IEEE bits, with exact
 * integer arithmetic (printf's %e/%f/%g and strtod are correctly rounded).
 *
 * See docs/PPC.md, "StdCLib", for what is there and what is not.
 */
#include <stdbool.h>
#include <stdint.h>

#define STDC_FILES 20           /* FOPEN_MAX: the entries of _iob[] */
#define STDC_FILE_SIZE 24       /* one FILE in the application's memory */
#define STDC_BUF 1024           /* a file's buffer */
#define STDC_ATEXIT 32
#define STDC_BN 136             /* 32-bit words in a big number: enough for strtod's worst case */

/* The block of the application's memory that holds StdCLib's data */
enum {
    STDC_ERRNO = 0,             /* int errno */
    STDC_IOB = 16,              /* FILE _iob[STDC_FILES] */
    STDC_TM = STDC_IOB + STDC_FILES * STDC_FILE_SIZE,   /* localtime's struct tm */
    STDC_ASCTIME = STDC_TM + 40,                        /* asctime's text */
    STDC_STRERROR = STDC_ASCTIME + 32,                  /* strerror's text */
    STDC_LOCALE = STDC_STRERROR + 64,                   /* "C" */
    STDC_DATA_SIZE = STDC_LOCALE + 16,
};

/* errno values: the traditional Unix numbers */
enum {
    STDC_ENOENT = 2, STDC_EIO = 5, STDC_EBADF = 9, STDC_ENOMEM = 12, STDC_EACCES = 13, STDC_EEXIST = 17,
    STDC_EINVAL = 22, STDC_EMFILE = 24, STDC_ENOSPC = 28, STDC_EDOM = 33, STDC_ERANGE = 34,
};

/* fopen's request to the host */
enum { STDC_OPEN_READ = 1, STDC_OPEN_WRITE = 2, STDC_OPEN_CREATE = 4, STDC_OPEN_TRUNC = 8 };

/* What the host provides. File calls return 0 or an errno value. */
struct stdc_os {
    void *ctx;
    uint8_t *mem;               /* the application's memory, addresses 0 to size - 1 */
    uint32_t size;
    uint32_t (*alloc)(void *ctx, uint32_t n);          /* a block (8-byte aligned), 0 if none */
    void (*dispose)(void *ctx, uint32_t a);
    int (*open)(void *ctx, const char *name, int how, int32_t *ref);
    int (*read)(void *ctx, int32_t ref, uint32_t pos, uint32_t buf, uint32_t n, uint32_t *got);
    int (*write)(void *ctx, int32_t ref, uint32_t pos, uint32_t buf, uint32_t n);
    int (*get_eof)(void *ctx, int32_t ref, uint32_t *eof);
    int (*close)(void *ctx, int32_t ref);
    int (*remove)(void *ctx, const char *name);
    int (*rename)(void *ctx, const char *from, const char *to);
    void (*console)(void *ctx, int fd, const char *line);   /* a line written to stdout (1) or stderr (2) */
    uint32_t (*call)(void *ctx, uint32_t tvec, const uint32_t *args, int n);
    uint32_t (*seconds)(void *ctx);                    /* the local time, seconds since 1904 */
    uint32_t (*ticks)(void *ctx);                      /* sixtieths of a second */
    void (*exit)(void *ctx);                           /* end the application (exit, abort) */
};

struct stdc_file {
    bool used, rd, wr, app, writing, eof, err;
    uint8_t con;                /* 1 stdin, 2 stdout, 3 stderr; 0 a file */
    int16_t unget;              /* a character pushed back by ungetc, or -1 */
    int32_t ref;
    uint32_t buf;               /* in the application's memory */
    uint32_t pos;               /* the file position of buf[0] */
    uint32_t len;               /* reading: bytes in buf; writing: bytes waiting */
    uint32_t at;                /* reading: the next byte in buf */
};

struct stdc_bn {
    int n;                      /* words used */
    uint32_t w[STDC_BN];        /* least significant first */
};

struct stdc {
    struct stdc_os os;
    uint32_t data;              /* STDC_DATA_SIZE bytes in the application's memory */
    struct stdc_file f[STDC_FILES];
    char con[2][256];           /* stdout and stderr, a line at a time */
    int conlen[2];
    uint32_t seed;
    uint32_t strtok_at;
    uint32_t atexit_fn[STDC_ATEXIT];
    int natexit;
    bool exiting;
    bool fault;                 /* the last call was given memory outside the application's */
    uint32_t fault_at;
    /* scratch for number conversions (no call back into PowerPC code
     * happens while they are in use) */
    struct stdc_bn a, b, c, d;
    char digits[1200];
    char num[1400];
};

extern const char *const stdc_names[];
extern const int stdc_count;

/* The data symbols StdCLib exports, and where each is in the data block;
 * -1 if `name` isn't one. */
int stdc_data_symbol(const char *name);

/* `data`: STDC_DATA_SIZE bytes of the application's memory. */
void stdc_init(struct stdc *s, const struct stdc_os *os, uint32_t data);

/* Run function number `fn` (an index into stdc_names) with the PowerPC
 * registers as the caller left them (arguments in r3-r10, then the
 * parameter area at r1 + 24). Returns r3; a double result goes in fpr[1]. */
uint32_t stdc_run(struct stdc *s, int fn, const uint32_t *gpr, uint64_t *fpr);

/* The application is ending: write out and close every file. */
void stdc_finish(struct stdc *s);

/* Exposed for the host test. */
uint64_t stdc_strtod_text(struct stdc *s, const char *text, int *used, bool *range);
int stdc_format_double(struct stdc *s, char *out, int cap, uint64_t bits, char conv, int prec, bool alt);
uint32_t stdc_double_to_single(uint64_t d);
