/* Host test for src/toolbox/aem.c: Apple event descriptors, lists,
 * records and events in guest memory. */
#include "toolbox/aem.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void report(const char *msg, uint32_t addr) { printf("  zone: %s at %08x\n", msg, addr); }

static uint8_t be[8];
static const uint8_t *s16(int16_t v) { be[0] = (uint8_t)(v >> 8), be[1] = (uint8_t)v; return be; }
static const uint8_t *s32(uint32_t v)
{
    be[0] = (uint8_t)(v >> 24), be[1] = (uint8_t)(v >> 16), be[2] = (uint8_t)(v >> 8), be[3] = (uint8_t)v;
    return be;
}
static uint32_t get32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

int main(void)
{
    uint32_t size = 4u << 20;
    guest_init(calloc(1, size), size);
    THz z = InitZone(0x1000, size, 64);
    uint32_t d1 = NewPtrClear(64), d2 = d1 + 8, d3 = d1 + 16, ev = d1 + 24, d4 = d1 + 32;

    /* a simple descriptor, duplicated and coerced */
    CHECK(ae_create_desc(typeShortInteger, s16(-7), 2, d1) == noErr && rd32(d1) == typeShortInteger, "AECreateDesc");
    CHECK(ae_duplicate(d1, d2) == noErr && rd32(d2 + 4) != rd32(d1 + 4) && (int16_t)rd16(deref(rd32(d2 + 4))) == -7,
          "AEDuplicateDesc copies the data");
    CHECK(ae_coerce_desc(d1, typeLongInteger, d3) == noErr && rd32(d3) == typeLongInteger &&
          (int32_t)rd32(deref(rd32(d3 + 4))) == -7, "shor -> long");
    ae_dispose_desc(d3);
    CHECK(ae_coerce_desc(d1, typeMagnitude, d3) == errAECoercionFail && rd32(d3) == typeNull, "-7 is no magnitude");
    CHECK(ae_coerce_desc(d1, typeFSS, d3) == errAECoercionFail, "a number is no FSSpec");
    ae_dispose_desc(d2);

    /* a list: put, count, get by index, replace, delete */
    CHECK(ae_create_list(false, d2) == noErr && rd32(d2) == typeAEList, "AECreateList");
    int32_t n = -1;
    CHECK(ae_count(d2, &n) == noErr && n == 0, "an empty list");
    CHECK(ae_put_ptr(d2, 0, 0, typeChar, "abc", 3, false) == noErr, "AEPutPtr at the end");
    CHECK(ae_put_desc(d2, 0, 0, d1, false) == noErr, "AEPutDesc at the end");
    CHECK(ae_put_ptr(d2, 3, 0, typeLongInteger, s32(1234567), 4, false) == noErr, "AEPutPtr at count + 1");
    CHECK(ae_put_ptr(d2, 5, 0, typeLongInteger, s32(1), 4, false) == errAEIllegalIndex, "index past the end");
    CHECK(ae_count(d2, &n) == noErr && n == 3, "three items (%d)", n);
    char buf[16] = { 0 };
    uint32_t key = 1, type = 0;
    int32_t got = 0;
    CHECK(ae_get(d2, 1, 0, false, typeWildCard, &key, &type, buf, sizeof buf, &got, 0) == noErr && key == 0 &&
          type == typeChar && got == 3 && !memcmp(buf, "abc", 3), "AEGetNthPtr 1");
    CHECK(ae_get(d2, 1, 0, false, typeWildCard, NULL, NULL, buf, 2, &got, 0) == noErr && got == 3,
          "a short buffer still gets the size");
    CHECK(ae_get(d2, 2, 0, false, typeLongInteger, NULL, &type, buf, 4, &got, 0) == noErr && type == typeLongInteger &&
          got == 4 && (int32_t)get32((uint8_t *)buf) == -7, "AEGetNthPtr coerces shor to long");
    CHECK(ae_get(d2, 4, 0, false, typeWildCard, NULL, NULL, buf, 4, &got, 0) == errAEIllegalIndex, "no item 4");
    CHECK(ae_put_ptr(d2, 1, 0, typeChar, "hello", 5, false) == noErr && ae_count(d2, &n) == noErr && n == 3,
          "AEPutPtr replaces item 1");
    CHECK(ae_get(d2, 1, 0, false, typeChar, NULL, NULL, buf, sizeof buf, &got, 0) == noErr && got == 5 &&
          !memcmp(buf, "hello", 5), "the new item 1");
    CHECK(ae_get(d2, 3, 0, false, typeWildCard, NULL, NULL, NULL, 0, NULL, d3) == noErr && rd32(d3) == typeLongInteger &&
          rd32(deref(rd32(d3 + 4))) == 1234567, "AEGetNthDesc");
    ae_dispose_desc(d3);
    CHECK(ae_delete(d2, 2, 0, false) == noErr && ae_count(d2, &n) == noErr && n == 2, "AEDeleteItem");
    CHECK(ae_get(d2, 2, 0, false, typeLongInteger, NULL, NULL, buf, 4, &got, 0) == noErr &&
          get32((uint8_t *)buf) == 1234567, "the items after it move up");
    uint32_t st;
    int32_t ss;
    CHECK(ae_size_of(d2, 1, 0, false, &st, &ss) == noErr && st == typeChar && ss == 5, "AESizeOfNthItem");

    /* a list inside a record, and a record's keys */
    CHECK(ae_create_list(true, d3) == noErr, "a record");
    CHECK(ae_put_desc(d3, 0, keyDirectObject, d2, false) == noErr, "AEPutParamDesc: a list");
    CHECK(ae_put_ptr(d3, 0, 0, typeChar, "x", 1, false) == errAEWrongDataType, "a record's items need keys");
    CHECK(ae_put_ptr(d3, 0, keyErrorNumber, typeShortInteger, s16(-43), 2, false) == noErr, "AEPutParamPtr");
    CHECK(ae_put_ptr(d3, 0, keyErrorNumber, typeShortInteger, s16(-50), 2, false) == noErr &&
          ae_count(d3, &n) == noErr && n == 2, "the same key replaces");
    CHECK(ae_get(d3, 0, keyErrorNumber, false, typeLongInteger, NULL, NULL, buf, 4, &got, 0) == noErr &&
          (int32_t)get32((uint8_t *)buf) == -50, "AEGetParamPtr");
    CHECK(ae_get(d3, 0, keyDirectObject, false, typeAEList, NULL, NULL, NULL, 0, NULL, d4) == noErr &&
          ae_count(d4, &n) == noErr && n == 2, "AEGetParamDesc: the list comes back");
    CHECK(ae_get(d4, 1, 0, false, typeChar, NULL, NULL, buf, sizeof buf, &got, 0) == noErr && got == 5 &&
          !memcmp(buf, "hello", 5), "with its items");
    ae_dispose_desc(d4);
    CHECK(ae_get(d3, 0, keyErrorNumber, false, typeAEList, NULL, NULL, NULL, 0, NULL, d4) == noErr &&
          ae_count(d4, &n) == noErr && n == 1, "one descriptor as a list: a list of one");
    ae_dispose_desc(d4);
    CHECK(ae_get(d3, 0, keyErrorString, false, typeChar, NULL, NULL, buf, 4, &got, 0) == errAEDescNotFound,
          "a missing key");

    /* an Apple event: attributes, parameters, keyMissedKeywordAttr */
    CHECK(ae_create_event(kCoreEventClass, kAEOpenDocuments, 0, -1, 0, ev) == noErr && rd32(ev) == typeAppleEvent,
          "AECreateAppleEvent");
    CHECK(ae_get(ev, 0, keyEventIDAttr, true, typeType, NULL, &type, buf, 4, &got, 0) == noErr && type == typeType &&
          get32((uint8_t *)buf) == kAEOpenDocuments, "its event ID attribute");
    CHECK(ae_count(ev, &n) == noErr && n == 0, "attributes are not parameters");
    CHECK(ae_put_desc(ev, 0, keyDirectObject, d2, false) == noErr, "a direct object");
    CHECK(ae_get(ev, 0, keyMissedKeywordAttr, true, typeWildCard, NULL, &type, buf, 4, &got, 0) == noErr &&
          type == typeKeyword && get32((uint8_t *)buf) == keyDirectObject, "it is missed until it is read");
    CHECK(ae_get(ev, 0, keyDirectObject, false, typeAEList, NULL, NULL, NULL, 0, NULL, d4) == noErr, "read it");
    ae_dispose_desc(d4);
    CHECK(ae_get(ev, 0, keyMissedKeywordAttr, true, typeWildCard, NULL, &type, buf, 4, &got, 0) == errAEDescNotFound,
          "now nothing is missed");
    CHECK(ae_delete(ev, 0, keyDirectObject, false) == noErr && ae_count(ev, &n) == noErr && n == 0, "AEDeleteParam");
    CHECK(ae_count(d1, &n) == errAEWrongDataType, "a number is not a list");

    ae_dispose_desc(ev);
    ae_dispose_desc(d3);
    ae_dispose_desc(d2);
    ae_dispose_desc(d1);
    CHECK(mm_check_zone(z, report) == 0, "the zone is sound");
    if (fails) { printf("aem: %d failure(s)\n", fails); return 1; }
    printf("aem: all checks passed\n");
    return 0;
}
