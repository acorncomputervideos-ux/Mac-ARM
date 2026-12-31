#pragma once
/*
 * What Ninefold's Indigo menu items share (original code; docs/DESKTOP.md).
 *
 * Note Pad, Stickies, Calculator, Scrapbook, Key Caps and Puzzle are
 * small native programs kept in the card's ninefold/Indigo Menu Items
 * folder; the Indigo menu of the Finder and of every program lists them
 * (src/toolbox/indigomenu.c). Their windows are their whole interface:
 * closing the last one quits. What they keep - pages, notes, clippings -
 * goes in a file of their own in ninefold/Preferences, the folder beside
 * theirs, written when it changes and when they quit.
 */
#include "ninefold.h"

#define DA_DRAG_LIMIT { 24, 4, 764, 1020 }

/* A file of theirs in ninefold/Preferences (the Finder makes the folder) */
static inline OSErr da_pref_spec(const char *name, FSSpec *spec)
{
    char p[96];
    uint8_t pp[97];
    ksnprintf(p, sizeof p, "::Preferences:%s", name);   /* their folder is Indigo Menu Items, beside it */
    OSErr e = FSMakeFSSpec(0, 0, nf_pstr(pp, p), spec);
    return e == fnfErr ? noErr : e;
}

/* Up to cap bytes of it: how many, or -1 if there is none */
static inline int32_t da_load(const char *name, void *buf, int32_t cap)
{
    FSSpec spec;
    int16_t ref;
    if (da_pref_spec(name, &spec) || FSpOpenDF(&spec, fsRdPerm, &ref))
        return -1;
    int32_t n = cap;
    OSErr e = FSRead(ref, &n, buf);
    FSClose(ref);
    return e && e != eofErr ? -1 : n;
}

static inline bool da_save(const char *name, const void *buf, int32_t len, OSType creator, OSType type)
{
    FSSpec spec;
    int16_t ref;
    if (da_pref_spec(name, &spec))
        return false;
    OSErr e = FSpCreate(&spec, creator, type, smSystemScript);
    if (e && e != dupFNErr)
        return false;
    if (FSpOpenDF(&spec, fsRdWrPerm, &ref))
        return false;
    int32_t n = len;
    e = FSWrite(ref, &n, buf);
    if (!e)
        e = SetEOF(ref, len);
    FSClose(ref);
    if (e)
        kprintf("%s: can't write it (error %d)\n", name, e);
    return !e;
}

/* The required Apple events: only Quit Application matters (the Finder
 * asks when it shuts down); *quit is set. */
static bool *da_quit_flag;
static OSErr da_on_quit(const AppleEvent *ev, AppleEvent *reply, int32_t refcon)
{
    if (da_quit_flag)
        *da_quit_flag = true;
    return noErr;
}
static OSErr da_on_other(const AppleEvent *ev, AppleEvent *reply, int32_t refcon) { return noErr; }

static inline void da_start(Handle mbar, bool *quit)
{
    if (mbar) {
        SetMenuBar(mbar);
        DrawMenuBar();
    }
    InitCursor();
    da_quit_flag = quit;
    AEInstallEventHandler(kCoreEventClass, kAEOpenApplication, da_on_other, 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEOpenDocuments, da_on_other, 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEQuitApplication, da_on_quit, 0, false);
}

static inline void da_drag(WindowPtr w, Point where)
{
    Rect limit = DA_DRAG_LIMIT;
    DragWindow(w, where, &limit);
}

/* Big-endian numbers in their files */
static inline void da_put16(uint8_t *p, int v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static inline int da_get16(const uint8_t *p) { return (int16_t)(p[0] << 8 | p[1]); }

/* A string in the current port, centred on x */
static inline void da_centre(const char *s, int x, int y)
{
    int16_t w = TextWidth(s, 0, (int16_t)strlen(s));
    MoveTo((int16_t)(x - w / 2), (int16_t)y);
    DrawText(s, 0, (int16_t)strlen(s));
}
