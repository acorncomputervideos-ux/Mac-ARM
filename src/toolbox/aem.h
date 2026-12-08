#pragma once
/*
 * Apple Event Manager: descriptors, lists, records and Apple events -
 * original code, written from Inside Macintosh: Interapplication
 * Communication, chapters 3 to 5. No Apple code.
 *
 * An AEDesc is 8 bytes in guest memory: descriptorType, then dataHandle.
 * For simple types the handle holds the data itself. For lists ('list'),
 * records ('reco') and Apple events ('aevt') it holds Ninefold's own
 * format, which programs never read directly (Inside Macintosh says they
 * must use the accessor calls):
 *
 *   'NfAE', item count (4 bytes each), then for each item
 *   keyword, type, flags (2), 0 (2), size (4), data padded to an even size
 *
 * A list's items have keyword 0. An Apple event keeps its attributes and
 * its parameters as items, the attributes flagged AE_ATTR. A parameter a
 * program has read is flagged AE_READ, so keyMissedKeywordAttr can say
 * whether any were not.
 *
 * Every routine takes guest addresses for descriptors; data pointers are
 * native pointers (into guest memory, already checked by the caller).
 */
#include "toolbox/memory.h"

enum {
    errAECoercionFail = -1700, errAEDescNotFound = -1701, errAECorruptData = -1702,
    errAEWrongDataType = -1703, errAENotAEDesc = -1704, errAEBadListItem = -1705,
    errAENotAppleEvent = -1707, errAEEventNotHandled = -1708, errAEReplyNotValid = -1709,
    errAEUnknownSendMode = -1710, errAETimeout = -1712, errAEParamMissed = -1715,
    errAEUnknownAddressType = -1716, errAEHandlerNotFound = -1717, errAEIllegalIndex = -1719,
    errAENoSuchObject = -1728,
};

#define AE_TYPE(a, b, c, d) ((uint32_t)(a) << 24 | (uint32_t)(b) << 16 | (uint32_t)(c) << 8 | (uint32_t)(d))
enum {
    typeNull = AE_TYPE('n', 'u', 'l', 'l'), typeWildCard = AE_TYPE('*', '*', '*', '*'),
    typeAEList = AE_TYPE('l', 'i', 's', 't'), typeAERecord = AE_TYPE('r', 'e', 'c', 'o'),
    typeAppleEvent = AE_TYPE('a', 'e', 'v', 't'), typeFSS = AE_TYPE('f', 's', 's', ' '),
    typeType = AE_TYPE('t', 'y', 'p', 'e'), typeEnumerated = AE_TYPE('e', 'n', 'u', 'm'),
    typeKeyword = AE_TYPE('k', 'e', 'y', 'w'), typeShortInteger = AE_TYPE('s', 'h', 'o', 'r'),
    typeLongInteger = AE_TYPE('l', 'o', 'n', 'g'), typeBoolean = AE_TYPE('b', 'o', 'o', 'l'),
    typeTrue = AE_TYPE('t', 'r', 'u', 'e'), typeFalse = AE_TYPE('f', 'a', 'l', 's'),
    typeMagnitude = AE_TYPE('m', 'a', 'g', 'n'), typeChar = AE_TYPE('T', 'E', 'X', 'T'),
    typeProcessSerialNumber = AE_TYPE('p', 's', 'n', ' '), typeApplSignature = AE_TYPE('s', 'i', 'g', 'n'),

    keyDirectObject = AE_TYPE('-', '-', '-', '-'), keyErrorNumber = AE_TYPE('e', 'r', 'r', 'n'),
    keyErrorString = AE_TYPE('e', 'r', 'r', 's'),
    keyEventClassAttr = AE_TYPE('e', 'v', 'c', 'l'), keyEventIDAttr = AE_TYPE('e', 'v', 'i', 'd'),
    keyAddressAttr = AE_TYPE('a', 'd', 'd', 'r'), keyReturnIDAttr = AE_TYPE('r', 't', 'i', 'd'),
    keyTransactionIDAttr = AE_TYPE('t', 'r', 'a', 'n'), keyMissedKeywordAttr = AE_TYPE('m', 'i', 's', 's'),
    keyEventSourceAttr = AE_TYPE('e', 's', 'r', 'c'),

    kCoreEventClass = AE_TYPE('a', 'e', 'v', 't'), kAEOpenApplication = AE_TYPE('o', 'a', 'p', 'p'),
    kAEOpenDocuments = AE_TYPE('o', 'd', 'o', 'c'), kAEPrintDocuments = AE_TYPE('p', 'd', 'o', 'c'),
    kAEQuitApplication = AE_TYPE('q', 'u', 'i', 't'), kAEAnswer = AE_TYPE('a', 'n', 's', 'r'),
};
enum { AE_ATTR = 1, AE_READ = 2 };

void ae_set_null(uint32_t desc);
OSErr ae_create_desc(uint32_t type, const void *data, int32_t size, uint32_t desc);
OSErr ae_dispose_desc(uint32_t desc);
OSErr ae_duplicate(uint32_t src, uint32_t dst);
OSErr ae_create_list(bool record, uint32_t desc);
/* target: an address descriptor (copied into keyAddressAttr), or 0 */
OSErr ae_create_event(uint32_t cls, uint32_t id, uint32_t target, int16_t return_id, int32_t transaction,
                      uint32_t desc);
bool ae_is_aggregate(uint32_t desc);

OSErr ae_count(uint32_t list, int32_t *n);
/* Put an item: in a list by index (0 or count + 1: at the end), in a
 * record or event by keyword (replacing one with that keyword). */
OSErr ae_put_ptr(uint32_t list, int32_t index, uint32_t key, uint32_t type, const void *data, int32_t size,
                 bool attr);
OSErr ae_put_desc(uint32_t list, int32_t index, uint32_t key, uint32_t desc, bool attr);
/* Get an item (by index when key is 0, else by keyword) as type `want`:
 * into buf (at most max bytes; *size_out: its whole size), or as a new
 * descriptor at out_desc when that is not 0. */
OSErr ae_get(uint32_t list, int32_t index, uint32_t key, bool attr, uint32_t want, uint32_t *key_out,
             uint32_t *type_out, void *buf, int32_t max, int32_t *size_out, uint32_t out_desc);
OSErr ae_size_of(uint32_t list, int32_t index, uint32_t key, bool attr, uint32_t *type, int32_t *size);
OSErr ae_delete(uint32_t list, int32_t index, uint32_t key, bool attr);
OSErr ae_coerce_desc(uint32_t desc, uint32_t want, uint32_t out);
OSErr ae_coerce_ptr(uint32_t type, const void *data, int32_t size, uint32_t want, uint32_t out);
