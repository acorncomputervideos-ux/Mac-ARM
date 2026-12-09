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
    struct res_io io = { fread_at, fclose_cb, f, (uint32_t)ftell(f), NULL };
    int16_t r = OpenResFileWith(&io, name);
    if (r < 0) fclose(f);
    return r;
}

/* A writable file: write replaces it, then it is read again. */
struct wfile { FILE *f; char path[512]; int writes; };

static int wread_at(void *ctx, uint32_t off, void *buf, uint32_t n)
{
    struct wfile *w = ctx;
    return fseek(w->f, off, SEEK_SET) || fread(buf, 1, n, w->f) != n ? -1 : 0;
}
static void wclose_cb(void *ctx) { fclose(((struct wfile *)ctx)->f); }
static OSErr wwrite(void *ctx, const void *buf, uint32_t n)
{
    struct wfile *w = ctx;
    fclose(w->f);
    FILE *o = fopen(w->path, "wb");
    bool ok = o && fwrite(buf, 1, n, o) == n;
    if (o) fclose(o);
    w->f = fopen(w->path, "rb");
    w->writes++;
    return ok && w->f ? noErr : ioErr;
}

static long file_size(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fclose(f);
    return n;
}

static void copy_file(const char *from, const char *to)
{
    FILE *a = fopen(from, "rb"), *b = fopen(to, "wb");
    if (!a || !b) { perror(from); exit(1); }
    int c;
    while ((c = fgetc(a)) != EOF) fputc(c, b);
    fclose(a); fclose(b);
}

static bool pstr_is(Handle h, const char *s);

static Handle new_pstr(const char *s)
{
    Handle h = NewHandle((Size)strlen(s) + 1);
    uint8_t *p = HandleBytes(h);
    p[0] = (uint8_t)strlen(s);
    memcpy(p + 1, s, p[0]);
    return h;
}

/* Changes to w-out.rsrc (a copy of w.rsrc); check_rsrc_written.py then
 * reads the file with tools/rsrc.py. */
static void test_writing(const char *dir)
{
    static struct wfile w;
    char src[512];
    snprintf(src, sizeof src, "%s/w.rsrc", dir);
    snprintf(w.path, sizeof w.path, "%s/w-out.rsrc", dir);
    copy_file(src, w.path);
    w.f = fopen(w.path, "rb");
    struct res_io io = { wread_at, wclose_cb, &w, (uint32_t)file_size(w.path), wwrite };
    int16_t ref = OpenResFileWith(&io, "w-out.rsrc");
    CHECK(ref > 0 && GetResFileAttrs(ref) == 0, "writable file opens without attributes");

    UpdateResFile(ref);
    CHECK(ResError() == noErr && w.writes == 0, "nothing to write: nothing written");

    Handle keep = Get1Resource(T("STR "), 128), chg = Get1Resource(T("STR "), 129);
    Handle data = Get1Resource(T("DATA"), 5), prot = Get1Resource(T("PROT"), 1);
    CHECK(keep && chg && data && prot, "resources there");

    SetHandleSize(chg, 9);
    memcpy(HandleBytes(chg), "\x08" "changed!", 9);
    ChangedResource(chg);
    CHECK(ResError() == noErr && (GetResAttrs(chg) & resChanged), "ChangedResource marks it");
    CHECK(GetResFileAttrs(ref) & mapChanged, "and the map");
    ReleaseResource(chg);
    CHECK(ResError() == resAttrErr && HomeResFile(chg) == ref, "a changed resource can't be released");
    DetachResource(chg);
    CHECK(ResError() == resAttrErr, "nor detached");

    Handle fresh = new_pstr("fresh");
    uint8_t nm[256];
    c2pstr_copy(nm, "Fresh");
    AddResource(fresh, T("NEW "), 200, nm);
    CHECK(ResError() == noErr && HomeResFile(fresh) == ref, "AddResource, new type");
    CHECK(HGetState(fresh) & kHandleIsResourceMask, "it is a resource now");
    Handle s130 = new_pstr("added 130");
    AddResource(s130, T("STR "), 130, NULL);
    CHECK(ResError() == noErr, "AddResource, existing type");
    AddResource(keep, T("STR "), 131, NULL);
    CHECK(ResError() == addResFailed, "a resource can't be added twice");
    AddResource(0, T("STR "), 132, NULL);
    CHECK(ResError() == addResFailed, "nor nil");
    enum { BIG = 100000 };
    Handle big = NewHandle(BIG);
    for (int i = 0; i < BIG; i++) HandleBytes(big)[i] = (uint8_t)(i * 3 + 5);
    AddResource(big, T("BIG "), 1, NULL);
    CHECK(ResError() == noErr && GetResourceSizeOnDisk(big) == BIG, "big added; its size is its handle's");
    CHECK(Get1NamedResource(T("NEW "), nm) == fresh && Get1Resource(T("STR "), 130) == s130, "added ones found");

    RemoveResource(data);
    CHECK(ResError() == noErr && !(HGetState(data) & kHandleIsResourceMask), "RemoveResource");
    CHECK(Get1Resource(T("DATA"), 5) == 0 && Count1Resources(T("DATA")) == 0, "removed");
    CHECK(!memcmp(HandleBytes(data), "xxxxx", 5), "its handle stays the caller's");
    RemoveResource(data);
    CHECK(ResError() == rmvResFailed, "not a resource any more");

    c2pstr_copy(nm, "Renamed");
    SetResInfo(keep, 300, nm);
    CHECK(ResError() == noErr, "SetResInfo");
    int16_t id = 0; ResType ty = 0; uint8_t got[256];
    GetResInfo(keep, &id, &ty, got);
    CHECK(id == 300 && ty == T("STR ") && got[0] == 7 && !memcmp(got + 1, "Renamed", 7), "new id and name");
    SetResInfo(keep, 301, NULL);
    GetResInfo(keep, &id, &ty, got);
    CHECK(id == 301 && got[0] == 7, "a nil name keeps the name");
    CHECK(Unique1ID(T("STR ")) == 128 && UniqueID(T("NEW ")) == 128, "unique ids from 128");

    ChangedResource(prot);
    CHECK(ResError() == resAttrErr, "protected: ChangedResource refused");
    RemoveResource(prot);
    CHECK(ResError() == rmvResFailed, "protected: RemoveResource refused");
    SetResInfo(prot, 2, NULL);
    CHECK(ResError() == resAttrErr, "protected: SetResInfo refused");

    WriteResource(chg);
    CHECK(ResError() == noErr && w.writes == 1, "WriteResource writes");
    CHECK(!(GetResAttrs(chg) & resChanged) && !(GetResAttrs(fresh) & resChanged), "nothing marked changed now");
    CHECK(!(GetResFileAttrs(ref) & mapChanged), "nor the map");
    UpdateResFile(ref);
    CHECK(w.writes == 1, "UpdateResFile after: nothing to do");
    ReleaseResource(chg);
    CHECK(ResError() == noErr, "written: can be released");
    chg = Get1Resource(T("STR "), 129);
    CHECK(pstr_is(chg, "changed!"), "reloaded from the new file");
    Handle text = Get1Resource(T("TEXT"), 9);
    bool ok = text && GetHandleSize(text) == 30000;
    for (int i = 0; ok && i < 30000; i++) ok = HandleBytes(text)[i] == (uint8_t)(i * 13 + 1);
    CHECK(ok, "an unchanged resource came through");

    /* a second round, then close (which updates) */
    Handle s130b = Get1Resource(T("STR "), 130);
    RemoveResource(s130b);
    DisposeHandle(s130b);
    SetHandleSize(fresh, 6);
    memcpy(HandleBytes(fresh), "\x05" "FRESH", 6);
    ChangedResource(fresh);
    CloseResFile(ref);
    CHECK(ResError() == noErr && w.writes == 2, "CloseResFile writes the changes");

    /* opened again, read-only */
    FILE *f = fopen(w.path, "rb");
    struct res_io ro = { fread_at, fclose_cb, f, (uint32_t)file_size(w.path), NULL };
    ref = OpenResFileWith(&ro, "w-out.rsrc");
    CHECK(ref > 0 && (GetResFileAttrs(ref) & mapReadOnly), "read-only without a writer");
    CHECK(pstr_is(Get1Resource(T("NEW "), 200), "FRESH") && pstr_is(Get1Resource(T("STR "), 301), "keep me"),
          "contents after reopening");
    CHECK(Get1Resource(T("STR "), 130) == 0 && Get1Resource(T("DATA"), 5) == 0, "removed ones gone");
    Handle b2 = Get1Resource(T("BIG "), 1);
    ok = b2 && GetHandleSize(b2) == BIG;
    for (int i = 0; ok && i < BIG; i++) ok = HandleBytes(b2)[i] == (uint8_t)(i * 3 + 5);
    CHECK(ok, "big resource round trip");
    long before = file_size(w.path);
    Handle c = Get1Resource(T("STR "), 129);
    ChangedResource(c);
    UpdateResFile(ref);
    CHECK(ResError() == noErr && file_size(w.path) == before, "read-only: changes stay in memory");
    CloseResFile(ref);
    DisposeHandle(data);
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

    test_writing(dir);
    CHECK(mm_check_zone(z, report) == 0, "zone consistent after writing");

    /* An application's heap: a file opened while its zone is current loads
     * there, the system file's resources still go to the system zone, and
     * rm_close_zone closes the application's files before its heap goes. */
    Ptr blk = NewPtr(256 * 1024);
    THz app = InitZone(blk, blk + 256 * 1024, 32);
    CHECK(app, "application zone");
    SetZone(app);
    int16_t c = open_file(dir, "b.rsrc");
    CHECK(c > 0, "open in the application zone");
    Handle ah = Get1Resource(T("STR "), 128);
    CHECK(ah && HandleZone(ah) == app, "its resources load in its zone");
    UseResFile(a);
    Handle sh = Get1Resource(T("STR "), 129);
    CHECK(sh && HandleZone(sh) == z, "the system file's stay in the system zone");
    rm_close_zone(app);
    CHECK(GetResource(T("STR "), 200) == 0, "its file is closed");
    zone_forget(app);
    DisposePtr(blk);
    CHECK(GetZone() == z && mm_check_zone(z, report) == 0, "system zone consistent after the heap goes");

    if (fails) { printf("resource: %d check(s) FAILED\n", fails); return 1; }
    printf("resource: all checks passed\n");
    return 0;
}
