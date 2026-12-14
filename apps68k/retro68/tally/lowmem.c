/*
 * Tally's sixth line: the low-memory accessors a PowerPC program imports
 * from InterfaceLib (LowMem.h in Apple's Universal Interfaces). Retro68's
 * own headers make LMGetTicks and the rest inline reads of low memory, so
 * they're declared here, away from those headers, and the linker binds
 * them to InterfaceLib's exports instead. Each is checked against a direct
 * read of the same address, the other way PowerPC code reaches low memory.
 * Original code.
 */
#include "stdc.h"

struct lm_point { short v, h; };

unsigned long LMGetTicks(void);
short LMGetMBarHeight(void);
unsigned char *LMGetCurApName(void);
unsigned char *LMGetApplScratch(void);
void LMSetApplScratch(const void *value);
struct lm_point LMGetMouseLocation(void);
void *LMGetDAStrings(short which);
void LMSetDAStrings(void *value, short which);
void LMSetCurApName(const unsigned char *name);

#define LOW(type, at) (*(volatile type *)(at))

void tally_lowmem(char *s, short mbar)
{
    unsigned long t = LMGetTicks(), direct = LOW(unsigned long, 0x16A);
    int ticks_ok = direct >= t && direct - t < 60;

    unsigned char *name = LMGetCurApName();
    int name_ok = name == (unsigned char *)0x910;

    static const char scratch[12] = "Tally 12 b.";
    LMSetApplScratch(scratch);
    int scratch_ok = !memcmp((const void *)0xA78, scratch, 12) && LMGetApplScratch() == (unsigned char *)0xA78;

    void *was = LMGetDAStrings(2);
    LMSetDAStrings((void *)0x1234, 2);
    int da_ok = LOW(unsigned long, 0xAA0 + 8) == 0x1234 && LMGetDAStrings(2) == (void *)0x1234;
    LMSetDAStrings(was, 2);

    struct lm_point m = LMGetMouseLocation();
    int mouse_ok = m.v == LOW(short, 0x830) && m.h == LOW(short, 0x832);

    int ok = ticks_ok && name_ok && scratch_ok && da_ok && mouse_ok && LMGetMBarHeight() == mbar;
    sprintf(s, "Low memory: %.*s, menu bar %d, mouse %d,%d: %s", name[0], (const char *)name + 1, LMGetMBarHeight(),
            m.h, m.v, ok ? "all agree" : "MISMATCH");
    if (!ok)
        sprintf(s + strlen(s), " (%d%d%d%d%d)", ticks_ok, name_ok, scratch_ok, da_ok, mouse_ok);
}
