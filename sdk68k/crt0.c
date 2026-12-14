/*
 * The start of a 68k application built with the SDK (original code;
 * docs/MAC68K.md). tools/link68k.py puts _start at the very beginning of
 * CODE 1, which the jump table's first entry names, so the Segment Loader
 * runs it first.
 *
 * Everything of the program (code, constants, variables) is in CODE 1.
 * Its absolute addresses (the global offset table, pointers in data) are
 * linked as offsets from _start; the linker lists where they are. Before
 * anything else, _start adds its own address to each of them. It keeps
 * the address it used, so it does the work once, and again only by the
 * difference if the segment were ever moved.
 *
 * Until that is done, nothing may use an absolute address: the code only
 * reaches _start, __reloc_base and __reloc_table PC-relative (they are
 * hidden), and calls go PC-relative too.
 */
#include "Mac.h"

#define HIDDEN __attribute__((visibility("hidden")))

extern long __reloc_base HIDDEN;            /* the address the table was last applied for */
extern const long __reloc_table[] HIDDEN;   /* a count, then offsets from _start */
int main(void);
void _start(void) HIDDEN;

void _start(void)
{
    char *here = (char *)&_start;
    long *base = &__reloc_base;
    const long *t = __reloc_table;
    /* no PC-relative stores (see tools/m68kfix.py): addresses in registers */
    __asm__ volatile("" : "+a"(base), "+a"(t), "+a"(here));
    long delta = (long)here - *base;
    if (delta) {
        long n = *t++;
        while (n-- > 0) {
            long *p = (long *)(here + *t++);
            __asm__ volatile("" : "+a"(p));
            *p += delta;
        }
        *base += delta;
    }
    main();
    ExitToShell();
}
