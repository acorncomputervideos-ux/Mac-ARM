#pragma once
/*
 * Resource Manager: resource files, the resource chain, resources loaded
 * into handles, and changes written back (milestone 8d).
 *
 * Original implementation from the resource fork format and behaviour
 * documented in "Inside Macintosh: More Macintosh Toolbox", chapter 1.
 * The resource map of each open file is kept in a handle in its on-disk
 * layout, and each loaded resource's handle is stored in the map's
 * reference entry, as on Mac OS.
 *
 * Writing: AddResource, ChangedResource, RemoveResource and SetResInfo
 * change the map in memory (marking it mapChanged, and changed resources
 * resChanged); UpdateResFile (also called by WriteResource and
 * CloseResFile) writes the whole fork again in the standard layout, the
 * changed resources' bytes from their handles and the others from the old
 * fork. A file whose res_io has no write function is read-only
 * (mapReadOnly): changes stay in memory and are never written.
 */
#include "toolbox/memory.h"

/* Resource attributes */
enum {
    resSysHeap = 64, resPurgeable = 32, resLocked = 16,
    resProtected = 8, resPreload = 4, resChanged = 2,
};

/* Where a resource file's bytes come from. */
struct res_io {
    int  (*read)(void *ctx, uint32_t off, void *buf, uint32_t n);   /* 0 or error */
    void (*close)(void *ctx);
    void *ctx;
    uint32_t size;
    /* Replace the whole fork with n bytes (afterwards read gives the new
     * bytes): noErr or a Mac error (wrPermErr, dskFulErr, ioErr...).
     * NULL: the file is read-only. */
    OSErr (*write)(void *ctx, const void *buf, uint32_t n);
};

/* Resource file attributes (GetResFileAttrs) */
enum { mapReadOnly = 128, mapCompact = 64, mapChanged = 32 };

/* Open a resource file. The first file opened becomes the system resource
 * file (bottom of the chain). The new file becomes the current one.
 * Returns a reference number (> 0), or -1 (see ResError). */
int16_t OpenResFileWith(const struct res_io *io, const char *name);
int16_t OpenResFilePath(const char *path);           /* kernel: through the VFS, read-only */
int16_t OpenResFilePathPerm(const char *path, bool writable);
void    CloseResFile(int16_t refNum);
int16_t CurResFile(void);
void    UseResFile(int16_t refNum);
int16_t HomeResFile(Handle h);
OSErr   ResError(void);
void    rm_set_error(OSErr e);                      /* for the File Manager: a file not there... */
/* The VFS path a resource file was opened from (OpenResFilePath records
 * it), to find a file that is open already. -1 if none. */
void    rm_set_path(int16_t ref, const char *path);
int16_t rm_find_path(const char *path);
/* Ninefold: a file's resources load into the zone current when it was
 * opened (the System and ROM files' into the system zone); rm_set_zone
 * changes it, rm_close_zone closes every file whose zone is z (before z
 * is freed: an application's heap, when it quits). */
void    rm_set_zone(int16_t ref, THz z);
void    rm_close_zone(THz z);
void    SetResLoad(bool load);

Handle GetResource(ResType type, int16_t id);
Handle Get1Resource(ResType type, int16_t id);
Handle GetNamedResource(ResType type, const uint8_t *name);   /* Pascal string */
Handle Get1NamedResource(ResType type, const uint8_t *name);
void   LoadResource(Handle h);
void   ReleaseResource(Handle h);
void   DetachResource(Handle h);

int16_t CountResources(ResType type);
int16_t Count1Resources(ResType type);
Handle  GetIndResource(ResType type, int16_t index);           /* 1-based */
Handle  Get1IndResource(ResType type, int16_t index);
int16_t CountTypes(void);
int16_t Count1Types(void);
void    GetIndType(ResType *type, int16_t index);
void    Get1IndType(ResType *type, int16_t index);

void    GetResInfo(Handle h, int16_t *id, ResType *type, uint8_t *name);  /* name: Str255 or NULL */
int16_t GetResAttrs(Handle h);
int32_t GetResourceSizeOnDisk(Handle h);

/* Changing resources (the current file for AddResource; a Pascal name,
 * NULL or empty for none; SetResInfo's NULL name keeps the name). */
void    AddResource(Handle h, ResType type, int16_t id, const uint8_t *name);
void    ChangedResource(Handle h);
void    RemoveResource(Handle h);
void    WriteResource(Handle h);
void    UpdateResFile(int16_t refNum);
void    SetResInfo(Handle h, int16_t id, const uint8_t *name);
void    SetResAttrs(Handle h, int16_t attrs);
int16_t GetResFileAttrs(int16_t refNum);
void    SetResFileAttrs(int16_t refNum, int16_t attrs);
int16_t UniqueID(ResType type);                    /* >= 128, unused along the chain */
int16_t Unique1ID(ResType type);                   /* >= 128, unused in the current file */
void    SetResPurge(bool install);                 /* accepted; nothing to do (see resource.c) */

/* Native convenience: look a resource up by type + id along the chain and
 * return a native pointer to its bytes (valid until memory moves). */
const uint8_t *res_bytes(ResType type, int16_t id, Size *len);
