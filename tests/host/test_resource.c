/* Host unit test for src/toolbox/resource.c (Resource Manager), on files
 * made by tests/host/mk_rsrc_tests.py with tools/rsrc.py. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "toolbox/resource.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)
#define T(s) FOUR_CC(s[0], s[1], s[2], s[3])

static int fread_at(void *ctx, uint32_t off, void *buf, uint32_t n)
{
    FILE *f = ctx;
    return fseek(f, off, SEEK_SET) || fread(buf, 1, n, f) != n ? -1 : 0;
}
static void fclose_cb(void *ctx) { fclose(ctx); }

static int16_t open_file(const char *dir, const char *name)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END);
    struct res_io io = { fread_at, fclose_cb, f, (uint32_t)ftell(f) };
    int16_t r = OpenResFileWith(&io, name);
    if (r < 0) fclose(f);
    return r;
}

static bool pstr_is(Handle h, const char *s)
{
    uint8_t *p = HandleBytes(h);
    return p && p[0] == strlen(s) && !memcmp(p + 1, s, p[0]);
}

static void report(const char *msg, uint32_t a) { printf("zone: %s at 0x%x\n", msg, a); }

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : ".";
    uint32_t size = 2u << 20;
    guest_init(calloc(1, size), size);
    THz z = InitZone(0x1000, size, 64);

    int16_t a = open_file(dir, "a.rsrc");
    int16_t b = open_file(dir, "b.rsrc");
    CHECK(a > 0 && b > 0 && a != b, "open: %d %d", a, b);
    CHECK(CurResFile() == b, "newest file is current");
    CHECK(open_file(dir, "bad.rsrc") < 0 && ResError() == mapReadErr, "truncated file refused (%d)", ResError());

    Handle h = GetResource(T("STR "), 128);
    CHECK(pstr_is(h, "app 128"), "app overrides system");
    CHECK(HomeResFile(h) == b, "HomeResFile");
    CHECK(HGetState(h) & kHandleIsResourceMask, "resource bit set");
    CHECK(GetResource(T("STR "), 128) == h, "same handle twice");
    CHECK(Get1Resource(T("STR "), 129) == 0 && ResError() == resNotFound, "Get1Resource searches one file");
    Handle s129 = GetResource(T("STR "), 129);
    CHECK(pstr_is(s129, "system 129"), "falls through to system file");

    uint8_t name[256];
    c2pstr_copy(name, "second");
    CHECK(GetNamedResource(T("STR "), name) == s129, "named lookup is case-insensitive");
    int16_t id = 0; ResType ty = 0;
    GetResInfo(s129, &id, &ty, name);
    CHECK(id == 129 && ty == T("STR ") && name[0] == 6 && !memcmp(name + 1, "Second", 6), "GetResInfo");

    CHECK(CountResources(T("STR ")) == 4 && Count1Resources(T("STR ")) == 2, "counts");
    CHECK(pstr_is(GetIndResource(T("STR "), 2), "app 200"), "GetIndResource order");
    CHECK(pstr_is(GetIndResource(T("STR "), 3), "system 128"), "GetIndResource into system file");
    CHECK(GetIndResource(T("STR "), 5) == 0, "index past the end");
    CHECK(CountTypes() == 6 && Count1Types() == 2, "types: %d %d", CountTypes(), Count1Types());
    ResType t3; GetIndType(&t3, 3);
    CHECK(t3 == T("TEXT"), "GetIndType");

    Handle big = GetResource(T("TEXT"), 1);
    CHECK(GetHandleSize(big) == 70000 && GetResourceSizeOnDisk(big) == 70000, "big resource size");
    bool ok = true;
    for (int i = 0; i < 70000; i++) ok &= HandleBytes(big)[i] == (uint8_t)(i * 7 + 3);
    CHECK(ok, "big resource contents");
    Handle e = GetResource(T("EMPT"), 7);
    CHECK(e && deref(e) && GetHandleSize(e) == 0, "empty resource");

    Handle lk = GetResource(T("LOCK"), 6);
    CHECK(HGetState(lk) & kHandleLockedMask, "resLocked -> locked handle");
    Handle pg = GetResource(T("PURG"), 5);
    CHECK((HGetState(pg) & kHandlePurgeableMask) && (GetResAttrs(pg) & resPurgeable), "resPurgeable -> purgeable");
    PurgeMem(0);
    CHECK(deref(pg) == 0, "purged");
    CHECK(GetResource(T("PURG"), 5) == pg && !memcmp(HandleBytes(pg), "purge me", 8), "reloaded into same handle");

    ReleaseResource(big);
    Handle big2 = GetResource(T("TEXT"), 1);
    CHECK(big2 && GetHandleSize(big2) == 70000, "reload after ReleaseResource");

    SetResLoad(false);
    Handle icon = GetResource(T("ICON"), 1);
    SetResLoad(true);
    CHECK(icon && deref(icon) == 0, "SetResLoad(false) gives an empty handle");
    LoadResource(icon);
    CHECK(deref(icon) && GetHandleSize(icon) == 128, "LoadResource");

    Handle keep = GetResource(T("STR "), 200);
    DetachResource(keep);
    UseResFile(a);
    CHECK(pstr_is(GetResource(T("STR "), 128), "system 128"), "UseResFile(system)");
    UseResFile(b);
    CloseResFile(b);
    CHECK(CurResFile() == a, "closing the current file falls back");
    CHECK(pstr_is(keep, "app 200"), "detached resource survives CloseResFile");
    CHECK(pstr_is(GetResource(T("STR "), 128), "system 128"), "after close");
    CHECK(mm_check_zone(z, report) == 0, "zone consistent");

    if (fails) { printf("resource: %d check(s) FAILED\n", fails); return 1; }
    printf("resource: all checks passed\n");
    return 0;
}
