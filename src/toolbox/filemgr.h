#pragma once
/*
 * File Manager: the Mac's file calls on Ninefold's volumes (FAT32 cards,
 * HFS and HFS Plus disks and images). Original code, written from Inside
 * Macintosh: Files; the interface (parameter blocks, FSSpecs, result
 * codes) is the Mac's, the implementation is Ninefold's and sits on its
 * VFS (src/kernel/vfs.c).
 *
 * Parameter blocks, FSSpecs and the strings in them are in guest memory,
 * in the Mac's layout, so 68k applications pass their own straight
 * through (src/mac68k/dispatch.c).
 *
 * The model, and what it maps to:
 *   - volumes: every mounted VFS volume, reference numbers -1, -2, ...
 *     (in mount order), names as the VFS shows them;
 *   - directories: HFS-style directory IDs, 2 for each volume's root and
 *     1 for "above the roots". The VFS has paths, not IDs, so IDs are
 *     given out as directories are first seen and kept until restart;
 *   - working directories (OpenWD, SFReply, GetVol): reference numbers
 *     from -32000 up, a volume and a directory together;
 *   - open files (FCBs): reference numbers 2, 96, 190... A file opened
 *     for writing is read whole into memory and written back to the
 *     volume when it is closed or flushed (the VFS writes whole forks).
 *     Up to FM_MAX_WRITE bytes per fork.
 *   - names: Mac Roman, at most 31 characters. A longer name (FAT allows
 *     255) is shown shortened, ending in '#' and a few hex digits, as Mac
 *     OS 9 did for long HFS Plus names; the short form opens the file.
 *     Characters FAT can't store (\ / : * ? " < > |) become '_' there.
 *
 * Writing needs a writable FAT volume (with ninefold/allow-writes, see
 * vfs.h); HFS volumes are read-only, and writes there return wPrErr.
 * Resource forks and Finder info go into the "._" (AppleDouble) file
 * beside the file, as macOS writes them.
 */
#include "toolbox/mactypes.h"
#include "vfs.h"

/* result codes (Inside Macintosh: Files); ioErr, eofErr and fnfErr are in mactypes.h */
enum {
    dirFulErr = -33, dskFulErr = -34, nsvErr = -35, bdNamErr = -37, fnOpnErr = -38,
    posErr = -40, tmfoErr = -42, wPrErr = -44, fLckdErr = -45,
    vLckdErr = -46, fBsyErr = -47, dupFNErr = -48, opWrErr = -49, fm_paramErr = -50, rfNumErr = -51,
    gfpErr = -52, permErr = -54, wrPermErr = -61, fm_memFullErr = -108, dirNFErr = -120,
    tmwdoErr = -121, badMovErr = -122, wrgVolTypErr = -123, notAFileErr = -1302,
};

#define FM_MAX_WRITE (16u << 20)        /* the largest fork that can be opened for writing */

/* One application's File Manager state. */
struct fm_proc {
    int owner;                          /* its open files and working directories */
    int16_t def_vref;                   /* the default: a volume or working directory, 0: none set */
    uint32_t def_dir;                   /* with a volume: HSetVol's directory (0: the root) */
    int16_t sf_vref;                    /* Standard File: the folder it showed last (0: none yet) */
    uint32_t sf_dir;
};

/* Start an application's state; its default directory is the VFS folder
 * `home` (its own folder), or the first volume's root. */
void fm_proc_init(struct fm_proc *p, const char *home);
/* It has ended: close its files (writing back what it wrote) and its
 * working directories. */
void fm_proc_end(struct fm_proc *p);

/* A parameter-block call: `trap` is the trap word ($A000-$A2FF: the low
 * byte is the call, $200 the HFS "H" variant, $400 async), `pb` the
 * parameter block, `selector` for _HFSDispatch ($A060). Calls complete at
 * once (async ones too, without calling their completion routine). The
 * result is also stored in ioResult. */
OSErr fm_call(struct fm_proc *p, uint16_t trap, uint32_t pb, uint16_t selector);
bool fm_is_call(uint16_t trap);         /* is this an OS trap fm_call handles? */

/* FSSpec calls (_HighLevelFSDispatch): `spec` and names are guest addresses. */
OSErr fm_make_spec(struct fm_proc *p, int16_t vref, int32_t dir, uint32_t name, uint32_t spec);
OSErr fm_spec_open(struct fm_proc *p, uint32_t spec, bool rsrc, int8_t perm, int16_t *ref);
OSErr fm_spec_create(struct fm_proc *p, uint32_t spec, OSType creator, OSType type);
OSErr fm_spec_dir_create(struct fm_proc *p, uint32_t spec, int32_t *dir);
OSErr fm_spec_delete(struct fm_proc *p, uint32_t spec);
OSErr fm_spec_get_finfo(struct fm_proc *p, uint32_t spec, uint32_t finfo);
OSErr fm_spec_set_finfo(struct fm_proc *p, uint32_t spec, uint32_t finfo);
OSErr fm_spec_rename(struct fm_proc *p, uint32_t spec, uint32_t name);
OSErr fm_spec_move(struct fm_proc *p, uint32_t spec, uint32_t dest);
OSErr fm_spec_exchange(struct fm_proc *p, uint32_t a, uint32_t b);

/* Where a file is on the VFS: by volume or working directory, directory
 * ID and (Pascal) name, as the File Manager resolves them, or by FSSpec.
 * noErr if it exists; fnfErr if not but its folder does (`path` is then
 * where it would be); another error if neither. */
OSErr fm_path(struct fm_proc *p, int16_t vref, int32_t dir, const uint8_t *name, char *path, int cap);
OSErr fm_spec_path(struct fm_proc *p, uint32_t spec, char *path, int cap);
/* The other way: a VFS path as a volume reference, parent directory ID
 * and Mac name (a Str63). For a volume's root: parent 1, the volume's name. */
OSErr fm_path_spec(const char *path, int16_t *vref, int32_t *parent, uint8_t name[64]);
/* A directory's ID (it must exist), and a working directory for it. */
int32_t fm_dir_id(const char *path);
int16_t fm_open_wd(struct fm_proc *p, int16_t vref, int32_t dir);
/* Mac name (a Str31: length byte, at most 31 characters) of a VFS name. */
void fm_mac_name(const char *vfs_name, uint8_t out[32]);
/* Mac dates: seconds from 1 January 1904. */
uint32_t fm_mac_date(int year, int month, int day);
/* Give the file at `path` an empty resource fork (CreateResFile),
 * creating the file first (with this type and creator) if it isn't
 * there. dupFNErr if it has a resource fork already. */
OSErr fm_create_resource_fork(const char *path, OSType creator, OSType type);
/* Fill the catalog information block at `pb` (a CInfoPBRec, 108 bytes)
 * for the file or folder at `path`; ioNamePtr is left as it is. */
OSErr fm_cat_info_path(const char *path, uint32_t pb);
/* The visible files and folders in the VFS folder `path`, in the Mac's
 * catalog order, with their Mac names: a kmalloc'd array (the caller
 * kfrees it) and its length, or -1. */
struct fm_item {
    uint8_t name[32];
    struct vfs_dirent d;
};
int fm_list(const char *path, struct fm_item **out);
/* Something changed on a volume outside the File Manager. */
void fm_changed(void);
