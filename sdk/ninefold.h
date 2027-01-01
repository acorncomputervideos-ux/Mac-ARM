#pragma once
/*
 * Ninefold native application SDK - the one header an application
 * includes (original; docs/NATIVE.md).
 *
 * A native application is C compiled for AArch64 that calls the Ninefold
 * Toolbox: the calls Inside Macintosh documents (QuickDraw, the Window,
 * Menu, Control, Dialog and Event Managers, TextEdit, the Memory and
 * Resource Managers), with the same names and arguments as in the
 * Toolbox headers below. Structures that applications pass by pointer
 * (Rect, Point, EventRecord) are ordinary C structs; handles, Ptrs,
 * windows, ports and menus are 32-bit addresses in the shared,
 * big-endian Mac memory, read with rd16/rd32 and G() from mactypes.h.
 *
 * Differences from a Mac application:
 *   - the Toolbox is already set up: do not call InitGraf, InitWindows,
 *     InitMenus and so on (they are not in the SDK);
 *   - the entry point is main(void); returning from it quits, as
 *     ExitToShell does;
 *   - no floating point yet (the compiler flags in sdk/app.mk forbid it);
 *   - the application heap is 1 MB unless a 'SIZE' resource (ID -1)
 *     asks for another preferred size (128 KB to 8 MB); it is freed,
 *     with everything in it, when the application quits;
 *   - memset, memcpy, memmove, strlen, strcmp, memcmp and ksnprintf (a
 *     snprintf) are the C library; kprintf writes to the serial console.
 */
#include "kprintf.h"
#include "toolbox/mactypes.h"
#include "toolbox/memory.h"
#include "toolbox/resource.h"
#include "toolbox/quickdraw.h"
#include "toolbox/fonts.h"
#include "toolbox/eventmgr.h"
#include "toolbox/windows.h"
#include "toolbox/menus.h"
#include "toolbox/controls.h"
#include "toolbox/textedit.h"
#include "toolbox/dialogs.h"
#include "toolbox/process.h"
#include "toolbox/nffiles.h"
#include "toolbox/nfaevents.h"
#include "toolbox/sound.h"
#include "toolbox/speak.h"
#include "toolbox/nfsys.h"
#include "toolbox/nf3d.h"
#include "toolbox/spell.h"
#include "toolbox/nfnet.h"
#include "toolbox/nfstore.h"
#include "toolbox/nfhelp.h"
#include "toolbox/nfdrag.h"
#include "toolbox/scrap.h"
#include "toolbox/picture.h"
#include "toolbox/kchr.h"
#include "errors.h"

int main(void);

/* A Pascal string from a C string (at most 255 bytes, Mac Roman). */
static inline uint8_t *nf_pstr(uint8_t *out, const char *s)
{
    size_t n = strlen(s);
    if (n > 255)
        n = 255;
    out[0] = (uint8_t)n;
    memcpy(out + 1, s, n);
    return out;
}
