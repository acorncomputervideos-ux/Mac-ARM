#pragma once
/*
 * The Preferred Executable Format (PEF) loader: the container a classic
 * PowerPC application's code is in (milestone 9c; docs/PPC.md).
 * Original code.
 *
 * Written from Apple's published description of the format: "Mac OS
 * Runtime Architectures" (1997), chapter 8, "PEF Structure", and Inside
 * Macintosh: PowerPC System Software. No Apple code. It does what the
 * Code Fragment Manager does when it prepares a fragment:
 *
 *  - every instantiated section (code, data, pattern-initialized data,
 *    constants) is put in guest memory, in a block of its own from the
 *    current heap, with the alignment it asks for, its uninitialized end
 *    cleared;
 *  - pattern-initialized data is expanded;
 *  - each imported symbol is looked up with the caller's resolver;
 *  - the relocation instructions are run, which add section and import
 *    addresses to the words in the data that point at them;
 *  - the main, init and term entry points, and exported symbols, are
 *    found.
 *
 * Plain C on guest memory (mactypes.h) and the Memory Manager, so the host
 * tests run it.
 */
#include <stdbool.h>
#include <stdint.h>
#include "toolbox/mactypes.h"

#define PEF_MAX_SECTIONS 16

/* Symbol classes (the high byte of an imported or exported symbol; the
 * flag 0x80 on an import means it is weak, and may be missing). */
enum {
    PEF_CODE_SYMBOL = 0,
    PEF_DATA_SYMBOL = 1,
    PEF_TVECT_SYMBOL = 2,       /* a transition vector: code address, then TOC */
    PEF_TOC_SYMBOL = 3,
    PEF_GLUE_SYMBOL = 4,
};

/* Find an imported symbol: its address, or false if there is no such
 * symbol (then a weak import is 0, and a strong one stops the load). */
typedef bool (*pef_resolver)(void *ctx, const char *lib, const char *sym, int cls, uint32_t *addr);

struct pef_fragment {
    int nsect;                                  /* sections in the container */
    uint32_t addr[PEF_MAX_SECTIONS];            /* where each instantiated one is; 0 if none */
    uint32_t size[PEF_MAX_SECTIONS];
    uint8_t kind[PEF_MAX_SECTIONS];
    Ptr block[PEF_MAX_SECTIONS];                /* its Memory Manager block */
    /* the entry points: addresses of transition vectors, 0 if none */
    uint32_t main, init, term;
    /* a copy of the loader section, kept for export lookups */
    Ptr loader;
    uint32_t loader_len;
    uint32_t nimports;                          /* imported symbols, a statistic */
    uint32_t nrelocs;                           /* relocation instructions run */
};

/* Is this a PEF container for the PowerPC ('Joy!' 'peff' 'pwpc')? */
bool pef_is_container(const uint8_t *data, uint32_t len);

/* Load the container in data[0..len): 0, or -1 with a sentence for the
 * user in `why` ("its code ...") and nothing left allocated. */
int pef_load(struct pef_fragment *f, const uint8_t *data, uint32_t len,
             pef_resolver resolve, void *ctx, char *why, int cap);

/* An exported symbol's address (and class), false if not exported. */
bool pef_find_export(const struct pef_fragment *f, const char *name, uint32_t *addr, int *cls);

/* Its exported symbols by index (0 .. pef_export_count - 1), for the Code
 * Fragment Manager's CountSymbols and GetIndSymbol: the name (cut to
 * cap - 1 characters), address and class. false: no such index. */
uint32_t pef_export_count(const struct pef_fragment *f);
bool pef_export_at(const struct pef_fragment *f, uint32_t i, char *name, int cap, uint32_t *addr, int *cls);

/* A library a container imports from (9f): its name, the oldest and
 * current versions of it the importer works with (0: any), and whether
 * it may be missing (weak). */
struct pef_library {
    char name[64];
    uint32_t old_imp, current;
    bool weak;
};

/* The libraries the container in data[0..len) imports from, in order,
 * without loading it: how many there are (at most `max` are filled in),
 * or -1 if it isn't a container or its loader section is damaged. */
int pef_imported_libraries(const uint8_t *data, uint32_t len, struct pef_library *out, int max);

/* Give back its memory. */
void pef_unload(struct pef_fragment *f);
