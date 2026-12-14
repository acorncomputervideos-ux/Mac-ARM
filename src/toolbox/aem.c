/*
 * Apple Event Manager: the data side (see aem.h). Original code.
 */
#include "toolbox/aem.h"
#include "kprintf.h"           /* memmove */

#define MAGIC AE_TYPE('N', 'f', 'A', 'E')
enum { HDR = 8, ITEM = 16 };

static uint32_t pad2(uint32_t n) { return (n + 1) & ~1u; }

void ae_set_null(uint32_t desc)
{
    wr32(desc, typeNull);
    wr32(desc + 4, 0);
}

bool ae_is_aggregate(uint32_t desc)
{
    uint32_t t = rd32(desc);
    Handle h = rd32(desc + 4);
    return (t == typeAEList || t == typeAERecord || t == typeAppleEvent) && h && deref(h) &&
           GetHandleSize(h) >= HDR && rd32(deref(h)) == MAGIC;
}

OSErr ae_create_desc(uint32_t type, const void *data, int32_t size, uint32_t desc)
{
    ae_set_null(desc);
    if (size < 0)
        return paramErr;
    if (type == typeNull)
        return noErr;
    Handle h = NewHandleFrom(data, size);
    if (!h)
        return memFullErr;
    wr32(desc, type);
    wr32(desc + 4, h);
    return noErr;
}

OSErr ae_dispose_desc(uint32_t desc)
{
    Handle h = rd32(desc + 4);
    if (h)
        DisposeHandle(h);
    ae_set_null(desc);
    return noErr;
}

OSErr ae_duplicate(uint32_t src, uint32_t dst)
{
    uint32_t type = rd32(src);
    Handle h = rd32(src + 4);
    if (!h) {
        wr32(dst, type);
        wr32(dst + 4, 0);
        return noErr;
    }
    Handle c = h;
    OSErr e = HandToHand(&c);
    if (e)
        return e;
    wr32(dst, type);
    wr32(dst + 4, c);
    return noErr;
}

static Handle new_aggregate(void)
{
    Handle h = NewHandleClear(HDR);
    if (h)
        wr32(deref(h), MAGIC);
    return h;
}

OSErr ae_create_list(bool record, uint32_t desc)
{
    ae_set_null(desc);
    Handle h = new_aggregate();
    if (!h)
        return memFullErr;
    wr32(desc, record ? typeAERecord : typeAEList);
    wr32(desc + 4, h);
    return noErr;
}

/* ---- walking the items ---- */
struct item { uint32_t off, key, type, size; uint16_t flags; };

static bool item_at(Handle h, uint32_t off, struct item *it)
{
    uint32_t total = (uint32_t)GetHandleSize(h);
    if (off + ITEM > total)
        return false;
    uint32_t p = deref(h) + off;
    it->off = off;
    it->key = rd32(p);
    it->type = rd32(p + 4);
    it->flags = rd16(p + 8);
    it->size = rd32(p + 12);
    return it->size <= total - off - ITEM;
}
static uint32_t item_next(const struct item *it) { return it->off + ITEM + pad2(it->size); }
static uint32_t item_data(Handle h, const struct item *it) { return deref(h) + it->off + ITEM; }

/* The item with that index (1-based, attributes not counted) or keyword. */
static OSErr find(Handle h, int32_t index, uint32_t key, bool attr, struct item *out)
{
    uint32_t n = rd32(deref(h) + 4), off = HDR;
    int32_t k = 0;
    for (uint32_t i = 0; i < n; i++) {
        struct item it;
        if (!item_at(h, off, &it))
            return errAECorruptData;
        bool is_attr = it.flags & AE_ATTR;
        if (key ? (it.key == key && is_attr == attr) : (!is_attr && ++k == index)) {
            *out = it;
            return noErr;
        }
        off = item_next(&it);
    }
    return key ? errAEDescNotFound : errAEIllegalIndex;
}

OSErr ae_count(uint32_t list, int32_t *n)
{
    *n = 0;
    if (!ae_is_aggregate(list))
        return errAEWrongDataType;
    Handle h = rd32(list + 4);
    uint32_t cnt = rd32(deref(h) + 4), off = HDR;
    for (uint32_t i = 0; i < cnt; i++) {
        struct item it;
        if (!item_at(h, off, &it))
            return errAECorruptData;
        if (!(it.flags & AE_ATTR))
            (*n)++;
        off = item_next(&it);
    }
    return noErr;
}

/* Replace `oldlen` bytes at `off` with `newlen` bytes (left uninitialised). */
static OSErr splice(Handle h, uint32_t off, uint32_t oldlen, uint32_t newlen)
{
    uint32_t total = (uint32_t)GetHandleSize(h);
    if (newlen > oldlen) {
        SetHandleSize(h, (Size)(total + newlen - oldlen));
        if (MemError())
            return MemError();
    }
    uint32_t p = deref(h);
    memmove(G(p + off + newlen), G(p + off + oldlen), total - off - oldlen);
    if (newlen < oldlen)
        SetHandleSize(h, (Size)(total - (oldlen - newlen)));
    return noErr;
}

/* data: native; it must not be inside a relocatable block that can move
 * (callers lock the handles they pass). */
static OSErr put(uint32_t list, int32_t index, uint32_t key, uint32_t type, const void *data, int32_t size,
                 bool attr)
{
    if (!ae_is_aggregate(list))
        return errAEWrongDataType;
    if (size < 0)
        return paramErr;
    uint32_t lt = rd32(list);
    Handle h = rd32(list + 4);
    if (lt == typeAEList)
        key = 0, attr = false;
    else if (!key)
        return errAEWrongDataType;
    int32_t count;
    OSErr e = ae_count(list, &count);
    if (e)
        return e;
    struct item old;
    uint32_t off, oldlen = 0;
    bool replace = false;
    if (key) {
        replace = find(h, 0, key, attr, &old) == noErr;
    } else {
        if (index < 0 || index > count + 1)
            return errAEIllegalIndex;
        replace = index >= 1 && index <= count && find(h, index, 0, false, &old) == noErr;
    }
    if (replace) {
        off = old.off;
        oldlen = ITEM + pad2(old.size);
    } else
        off = (uint32_t)GetHandleSize(h);
    uint32_t newlen = ITEM + pad2((uint32_t)size);
    uint8_t state = HGetState(h);
    if ((e = splice(h, off, oldlen, newlen)) != noErr)
        return e;
    HSetState(h, state);
    uint32_t p = deref(h) + off;
    wr32(p, key);
    wr32(p + 4, type);
    wr16(p + 8, attr ? AE_ATTR : 0);
    wr16(p + 10, 0);
    wr32(p + 12, (uint32_t)size);
    if (size)
        memmove(G(p + ITEM), data, (size_t)size);
    if (size & 1)
        wr8(p + ITEM + (uint32_t)size, 0);
    if (!replace)
        wr32(deref(h) + 4, rd32(deref(h) + 4) + 1);
    return noErr;
}

OSErr ae_put_ptr(uint32_t list, int32_t index, uint32_t key, uint32_t type, const void *data, int32_t size,
                 bool attr)
{
    return put(list, index, key, type, data, size, attr);
}

OSErr ae_put_desc(uint32_t list, int32_t index, uint32_t key, uint32_t desc, bool attr)
{
    uint32_t type = rd32(desc);
    Handle d = rd32(desc + 4);
    if (!d)
        return put(list, index, key, type, "", 0, attr);
    if (d == rd32(list + 4))
        return paramErr;                                /* a list into itself */
    uint8_t state = HGetState(d);
    HLock(d);
    OSErr e = put(list, index, key, type, G(deref(d)), (int32_t)GetHandleSize(d), attr);
    HSetState(d, state);
    return e;
}

/* ---- coercion ---- */
static bool is_int(uint32_t t) { return t == typeShortInteger || t == typeLongInteger || t == typeMagnitude; }
static bool is_four(uint32_t t) { return t == typeType || t == typeEnumerated || t == typeKeyword; }

/* A scalar coercion into tmp (at most 8 bytes): true if it can be done. */
static bool coerce_scalar(uint32_t type, const uint8_t *d, int32_t n, uint32_t want, uint8_t *tmp, int32_t *outn)
{
    int64_t v;
    if (is_int(type) || type == typeBoolean) {
        if (type == typeShortInteger && n == 2)
            v = (int16_t)(d[0] << 8 | d[1]);
        else if (type == typeBoolean && n == 1)
            v = d[0] != 0;
        else if ((type == typeLongInteger || type == typeMagnitude) && n == 4)
            v = type == typeMagnitude ? (int64_t)(uint32_t)(d[0] << 24 | d[1] << 16 | d[2] << 8 | d[3])
                                      : (int32_t)((uint32_t)d[0] << 24 | (uint32_t)d[1] << 16 | (uint32_t)d[2] << 8 | d[3]);
        else
            return false;
    } else if (type == typeTrue || type == typeFalse)
        v = type == typeTrue;
    else if (is_four(type) && is_four(want) && n == 4) {
        for (int i = 0; i < 4; i++)
            tmp[i] = d[i];
        *outn = 4;
        return true;
    } else
        return false;
    switch (want) {
    case typeShortInteger:
        if (v < -32768 || v > 32767)
            return false;
        tmp[0] = (uint8_t)(v >> 8), tmp[1] = (uint8_t)v, *outn = 2;
        return true;
    case typeLongInteger: case typeMagnitude:
        if (want == typeLongInteger ? (v < INT32_MIN || v > INT32_MAX) : (v < 0 || v > (int64_t)UINT32_MAX))
            return false;
        tmp[0] = (uint8_t)(v >> 24), tmp[1] = (uint8_t)(v >> 16), tmp[2] = (uint8_t)(v >> 8), tmp[3] = (uint8_t)v;
        *outn = 4;
        return true;
    case typeBoolean:
        if (v != 0 && v != 1)
            return false;
        tmp[0] = (uint8_t)v, *outn = 1;
        return true;
    }
    return false;
}

/* The data of `type`/`d`/`n` as `want`: a pointer to it (d itself, or
 * tmp), its size and type. Lists are made by ae_get's caller. */
static OSErr coerce(uint32_t type, const uint8_t *d, int32_t n, uint32_t want, uint8_t *tmp, const uint8_t **out,
                    int32_t *outn, uint32_t *outtype)
{
    if (want == typeWildCard || want == type) {
        *out = d, *outn = n, *outtype = type;
        return noErr;
    }
    if (coerce_scalar(type, d, n, want, tmp, outn)) {
        *out = tmp, *outtype = want;
        return noErr;
    }
    return errAECoercionFail;
}

static OSErr make_desc(uint32_t type, const void *data, int32_t size, uint32_t want, uint32_t out)
{
    if (want == typeAEList && type != typeAEList) {     /* one item: a list of it */
        OSErr e = ae_create_list(false, out);
        if (e == noErr && (e = put(out, 0, 0, type, data, size, false)) != noErr)
            ae_dispose_desc(out);
        return e;
    }
    uint8_t tmp[8];
    const uint8_t *p;
    int32_t n;
    uint32_t t;
    OSErr e = coerce(type, data, size, want, tmp, &p, &n, &t);
    return e ? e : ae_create_desc(t, p, n, out);
}

OSErr ae_coerce_ptr(uint32_t type, const void *data, int32_t size, uint32_t want, uint32_t out)
{
    ae_set_null(out);
    return make_desc(type, data, size, want, out);
}

OSErr ae_coerce_desc(uint32_t desc, uint32_t want, uint32_t out)
{
    uint32_t type = rd32(desc);
    Handle h = rd32(desc + 4);
    if (want == typeWildCard || want == type)
        return ae_duplicate(desc, out);
    if (!h)
        return errAECoercionFail;
    uint8_t state = HGetState(h);
    HLock(h);
    OSErr e = ae_coerce_ptr(type, G(deref(h)), (int32_t)GetHandleSize(h), want, out);
    HSetState(h, state);
    return e;
}

/* ---- reading ---- */
/* keyMissedKeywordAttr: the first parameter not read yet */
static OSErr missed(Handle h, uint32_t *key)
{
    uint32_t n = rd32(deref(h) + 4), off = HDR;
    for (uint32_t i = 0; i < n; i++) {
        struct item it;
        if (!item_at(h, off, &it))
            return errAECorruptData;
        if (!(it.flags & (AE_ATTR | AE_READ))) {
            *key = it.key;
            return noErr;
        }
        off = item_next(&it);
    }
    return errAEDescNotFound;
}

OSErr ae_get(uint32_t list, int32_t index, uint32_t key, bool attr, uint32_t want, uint32_t *key_out,
             uint32_t *type_out, void *buf, int32_t max, int32_t *size_out, uint32_t out_desc)
{
    if (out_desc)
        ae_set_null(out_desc);
    if (!ae_is_aggregate(list))
        return errAEWrongDataType;
    Handle h = rd32(list + 4);
    uint8_t keyb[4];
    struct item it;
    const uint8_t *src;
    uint8_t state = HGetState(h);
    HLock(h);
    OSErr e;
    if (attr && key == keyMissedKeywordAttr && rd32(list) == typeAppleEvent) {
        uint32_t k;
        e = missed(h, &k);
        keyb[0] = (uint8_t)(k >> 24), keyb[1] = (uint8_t)(k >> 16), keyb[2] = (uint8_t)(k >> 8), keyb[3] = (uint8_t)k;
        it = (struct item){ 0, key, typeKeyword, 4, AE_ATTR };
        src = keyb;
    } else {
        e = find(h, key ? 0 : index, key, attr, &it);
        src = e ? NULL : G(item_data(h, &it));
        if (!e && key && !attr)
            wr16(deref(h) + it.off + 8, (uint16_t)(it.flags | AE_READ));
    }
    if (!e) {
        if (key_out)
            *key_out = it.key;
        if (out_desc)
            e = make_desc(it.type, src, (int32_t)it.size, want, out_desc);
        else {
            uint8_t tmp[8];
            const uint8_t *p;
            int32_t n;
            uint32_t t;
            e = coerce(it.type, src, (int32_t)it.size, want, tmp, &p, &n, &t);
            if (!e) {
                if (type_out)
                    *type_out = t;
                if (size_out)
                    *size_out = n;
                if (buf && max > 0)
                    memmove(buf, p, (size_t)(n < max ? n : max));
            }
        }
        if (!e && out_desc && type_out)
            *type_out = rd32(out_desc);
    }
    HSetState(h, state);
    return e;
}

OSErr ae_size_of(uint32_t list, int32_t index, uint32_t key, bool attr, uint32_t *type, int32_t *size)
{
    *type = typeNull, *size = 0;
    if (attr && key == keyMissedKeywordAttr) {
        uint32_t k;
        if (!ae_is_aggregate(list))
            return errAEWrongDataType;
        OSErr e = missed(rd32(list + 4), &k);
        if (!e)
            *type = typeKeyword, *size = 4;
        return e;
    }
    if (!ae_is_aggregate(list))
        return errAEWrongDataType;
    struct item it;
    OSErr e = find(rd32(list + 4), key ? 0 : index, key, attr, &it);
    if (!e)
        *type = it.type, *size = (int32_t)it.size;
    return e;
}

OSErr ae_delete(uint32_t list, int32_t index, uint32_t key, bool attr)
{
    if (!ae_is_aggregate(list))
        return errAEWrongDataType;
    Handle h = rd32(list + 4);
    struct item it;
    OSErr e = find(h, key ? 0 : index, key, attr, &it);
    if (e)
        return e;
    if ((e = splice(h, it.off, ITEM + pad2(it.size), 0)) != noErr)
        return e;
    wr32(deref(h) + 4, rd32(deref(h) + 4) - 1);
    return noErr;
}

OSErr ae_create_event(uint32_t cls, uint32_t id, uint32_t target, int16_t return_id, int32_t transaction,
                      uint32_t desc)
{
    static int16_t next_id = 1;
    ae_set_null(desc);
    Handle h = new_aggregate();
    if (!h)
        return memFullErr;
    wr32(desc, typeAppleEvent);
    wr32(desc + 4, h);
    if (return_id == -1)                                /* kAutoGenerateReturnID */
        return_id = next_id++ & 0x7fff;
    uint8_t b[4];
    OSErr e;
    #define PUT4(k, t, v) (b[0] = (uint8_t)((v) >> 24), b[1] = (uint8_t)((v) >> 16), b[2] = (uint8_t)((v) >> 8), \
                           b[3] = (uint8_t)(v), put(desc, 0, k, t, b, 4, true))
    if ((e = PUT4(keyEventClassAttr, typeType, cls)) || (e = PUT4(keyEventIDAttr, typeType, id)) ||
        (e = PUT4(keyTransactionIDAttr, typeLongInteger, (uint32_t)transaction))) {
        ae_dispose_desc(desc);
        return e;
    }
    #undef PUT4
    b[0] = (uint8_t)((uint16_t)return_id >> 8), b[1] = (uint8_t)return_id;
    if ((e = put(desc, 0, keyReturnIDAttr, typeShortInteger, b, 2, true)) != noErr ||
        (target && (e = ae_put_desc(desc, 0, keyAddressAttr, target, true)) != noErr)) {
        ae_dispose_desc(desc);
        return e;
    }
    return noErr;
}
