#pragma once
/* What went wrong (2.3): when a program quits badly, or is stuck and has
 * to be stopped, a page about it goes on the card: first in plain words,
 * then what whoever wrote the program needs to find the fault. The
 * newest twenty are kept. Nothing leaves the computer, and nothing about
 * networks, files or people is in it. docs/DESKTOP.md. */
#include "types.h"

#define REPORTS "/boot/ninefold/Reports"

struct report {
    char name[64], path[256];           /* the program */
    char why[160];                      /* "it ...", for "because" */
    bool stuck;                         /* it stopped answering, and was stopped */
    char kind;                          /* 'n'ative, '6'8k, 'p'owerpc */
    uint32_t ran_s;
    /* native: the fault, as addresses in the program's file (0: outside it) */
    uint32_t code, size;                /* ESR; the program's size in memory */
    uint64_t pc, far;
    bool inside;                        /* pc is in the program, not in Ninefold */
    uint32_t from[16];                  /* the calls that led there, the last one first */
    int nfrom;
};

/* The calls that led to a place, from a chain of AArch64 frame records
 * in the stack [lo, hi): fills from[]. Trusts nothing it finds there. */
void report_walk(struct report *r, uint64_t fp, uint64_t lr, uintptr_t lo, uintptr_t hi, uintptr_t base, uint64_t (*read)(uintptr_t));
/* The page itself; its length. version: the program's, or "". log: what
 * was printed lately; only the lines about programs are used. */
int report_text(const struct report *r, const char *version, const char *when, const char *log, size_t nlog, char *out, int cap);
/* When the page of this name was written ("2027-01-02 083640.txt"), in
 * letters that sort; NULL: it is not one of ours. */
const char *report_when(const char *name);
/* Writes it; path gets where. 0 or an error. */
int report_save(const struct report *r, char *path, int cap);
