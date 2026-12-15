/*
 * For building ssheven (github.com/cy384/ssheven) for Ninefold only:
 * forced into each of its files (-include) by compat/ssheven/build.sh.
 * Original.
 *
 * ssheven's OT_event_string (ssheven-debug.c), which turns an event code
 * into its name for debug output, names Open Transport events that
 * Ninefold doesn't have, and whose values aren't given by any source
 * Ninefold is written from. These are NOT Apple's values: each is a
 * distinct placeholder ('NF' and a count) that Ninefold never sends, so
 * those cases compile and are never taken. Nothing else uses them, and
 * they aren't in the general headers (sdk68k/include) for that reason.
 */
#ifndef NINEFOLD_SSHEVEN_H
#define NINEFOLD_SSHEVEN_H

/* ssheven-console.c uses va_list without including <stdarg.h> itself */
#include <stdarg.h>

enum {
    T_GOEXDATA = 0x4E460001, T_REQUEST = 0x4E460002, T_REPLY = 0x4E460003, T_RESET = 0x4E460004,
    T_REPLYCOMPLETE = 0x4E460005, T_OPTMGMTCOMPLETE = 0x4E460006, T_RESOLVEADDRCOMPLETE = 0x4E460007,
    T_SYNCCOMPLETE = 0x4E460008, T_MEMORYRELEASED = 0x4E460009, T_REGNAMECOMPLETE = 0x4E46000A,
    T_DELNAMECOMPLETE = 0x4E46000B, T_LKUPNAMECOMPLETE = 0x4E46000C, T_LKUPNAMERESULT = 0x4E46000D,
    kOTProviderIsDisconnected = 0x4E46000E, kOTProviderIsReconnected = 0x4E46000F,
    kOTProviderWillClose = 0x4E460010, kOTProviderIsClosed = 0x4E460011,
};

#endif
