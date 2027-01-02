#pragma once
#include "fat.h"
#include "hfs.h"

/* Volume-level file access over FAT32 (read-write) and HFS / HFS+
 * (read-only). Paths are absolute and start with a volume name:
 * "/NINEBOOT/ninefold/settings.txt". "/boot/..." is an alias for the
 * first FAT volume (the one the Pi firmware booted from).
 *
 * Volumes come from partitions of the SD card, or from disk image files
 * on another volume (vfs_mount_image): raw HFS/HFS+ images, DiskCopy 4.2
 * images, and images with an Apple partition map.
 *
 * Mac files on FAT32 keep their resource fork and Finder info the way
 * macOS and older Mac tools store them there (macfile.h): an AppleDouble
 * "._name" file beside the file, or a MacBinary file ("name.bin"), whose
 * forks the VFS unpacks. Listings and vfs_open show either as one Mac
 * file with two forks; "._" files themselves are hidden.
 *
 * WRITE SAFETY: a FAT volume is mounted read-only unless its root contains
 * "ninefold/allow-writes". Create that file on a card you are happy for
 * this experimental kernel to modify. HFS volumes are always read-only. */

#define VFS_MAX_VOLUMES 8
#define VFS_MAX_NAME 256

enum vfs_kind { VFS_FAT, VFS_HFS };
enum vfs_fork { VFS_DATA, VFS_RSRC };
/* How a FAT file carries its Mac parts. */
enum vfs_wrap { VFS_PLAIN, VFS_APPLEDOUBLE, VFS_MACBINARY, VFS_APPLESINGLE, VFS_BINHEX };

struct vfs_volume {
    char name[32];
    enum vfs_kind kind;
    struct fat_vol *fat;
    struct hfs_vol *hfs;
    struct blockdev *dev;
    bool writable;
    char image[160];            /* the disk image file it was mounted from, or "" */
};

struct vfs_dirent {
    char name[VFS_MAX_NAME];
    bool dir;
    bool hidden;                /* FAT hidden/system, HFS invisible */
    uint64_t size;              /* data fork */
    uint64_t rsrc_size;         /* resource fork (HFS) */
    uint32_t type, creator;     /* Finder type and creator, else 0 */
    uint16_t finder_flags;      /* Finder flags (kHasCustomIcon, kIsInvisible...) */
    int16_t loc_v, loc_h;       /* the icon's place in its window, from Finder info; 0, 0 if none */
    uint16_t year;              /* modification date; 0 if unknown */
    uint8_t month, day;
    uint8_t wrap;               /* enum vfs_wrap */
};

struct vfs_file;

/* Changes when a program's resources may have. */
uint32_t vfs_programs_generation(void);

/* One of the files at the top of the card that the Raspberry Pi starts from. */
bool vfs_startup_name(const char *name);
/* The owner of a disk says that it may be written to: it is told so for good
 * ("ninefold/allow-writes" is made on it). */
int vfs_allow_writes(int volume);
/* Mount `dev` as FAT32 / HFS; return the volume index or a negative error. */
int vfs_mount_fat(struct blockdev *dev);
int vfs_mount_hfs(struct blockdev *dev, const char *image);
/* Mount the HFS volume(s) in a disk image file; returns the index of the
 * first (the existing one if that image is already mounted). */
int vfs_mount_image(const char *path);
int vfs_volume_count(void);
/* Changes whenever a volume is mounted or unmounted: volume indices kept
 * from before are stale. */
uint32_t vfs_generation(void);
/* Unmount every volume on `disk` (a whole disk: an SD card, a USB disk or
 * a disk image), and first the disk images mounted from files on it. With
 * files open on them it fails with E_BUSY, unless `force` (the disk is
 * gone): then the open files fail from now on. Partition devices of the
 * disk are unregistered and freed; a disk image's device is closed and
 * freed. Returns the number of volumes unmounted. Not for volume 0. */
int vfs_unmount_disk(struct blockdev *disk, bool force);
/* The whole disk a volume is on. */
struct blockdev *vfs_volume_disk(struct vfs_volume *v);
struct vfs_volume *vfs_volume(int i);
const char *vfs_format_name(struct vfs_volume *v);     /* "FAT32", "HFS", "HFS+" */
uint64_t vfs_total_bytes(struct vfs_volume *v);
int64_t vfs_free_bytes(struct vfs_volume *v);          /* -1 if unknown */

/* Split a path into a volume and a volume-relative path. */
int vfs_resolve(const char *path, struct vfs_volume **vol, const char **rel);

int vfs_stat(const char *path, struct vfs_dirent *out);
/* cb returns non-zero to stop (still a success: vfs_list returns 0 or a
 * negative error). It must not call into the same volume. */
int vfs_list(const char *path, int (*cb)(void *ctx, const struct vfs_dirent *e), void *ctx);
int vfs_mkdir(const char *path);
int vfs_unlink(const char *path);                      /* also removes its "._" file */
/* Rename or move within a volume (FAT only), with its "._" file. Moving to
 * another volume is E_XDEV: that is a copy (vfs_copy). */
int vfs_rename(const char *from, const char *to);

/* Delete a file or a folder with everything inside it (FAT only), with
 * the "._" files. The first error, if any; what could go, went. */
int vfs_delete(const char *path);

/* Copy a file or folder (with what is inside) into the folder `to_dir`
 * on a FAT volume, from any volume, as `name` (NULL: its own name). Resource forks and Finder info go
 * into "._" (AppleDouble) files, as macOS writes them; a MacBinary file
 * is unpacked ("Note.bin" becomes "Note" and "._Note"). Characters FAT
 * names cannot hold become "_". The copy's path goes to `made`
 * (on E_EXIST, the path of the item in the way).
 * E_EXIST if the name is taken, E_NOSPC if it would not fit, E_RANGE for
 * a fork of 4 GB or more; on failure nothing of the copy is left.
 * `progress` (may be NULL) is called as bytes are copied; when it returns
 * false the copy stops, nothing of it is left, and the result is
 * E_CANCELED. */
typedef bool (*vfs_progress)(void *ctx, uint64_t done, uint64_t total);
int vfs_copy(const char *from, const char *to_dir, const char *name, char *made, int made_cap, vfs_progress progress,
             void *ctx);

struct vfs_file *vfs_open(const char *path, enum vfs_fork fork, int *err);    /* read-only */
int vfs_read(struct vfs_file *f, void *buf, uint32_t n);
int vfs_seek(struct vfs_file *f, uint64_t pos);
uint64_t vfs_size(struct vfs_file *f);
void vfs_close(struct vfs_file *f);

/* A file to read and write anywhere in, on a writable FAT volume (0.995):
 * made if `make`, to hold `size` bytes, which take up their room on the
 * card at once (what is not yet written holds whatever was there);
 * otherwise it must be there with that size (E_RANGE if not). A file with
 * something else in it is never made longer or shorter: E_EXIST.
 * While it is open it can be moved, but not deleted or replaced. */
struct vfs_file *vfs_open_random(const char *path, uint32_t size, bool make, int *err);
int vfs_write(struct vfs_file *f, const void *buf, uint32_t n);        /* never past its end */

/* Read a whole file's data fork (at most `max` bytes) into a kmalloc'd
 * buffer with a terminating NUL after the data. */
int vfs_read_file(const char *path, void **buf, uint32_t *len, uint32_t max);
/* Create or replace a file with `len` bytes (FAT only). */
int vfs_write_file(const char *path, const void *buf, uint32_t len);
/* Replace one fork of an existing file on a writable FAT volume (the
 * resource fork goes into its "._" file, keeping its Finder info), or set
 * its Finder info (keeping its resource fork). E_RDONLY on HFS, on a
 * read-only volume, and for a MacBinary file (it would need repacking). */
int vfs_write_fork(const char *path, enum vfs_fork fork, const void *buf, uint32_t len);
int vfs_set_finder_info(const char *path, uint32_t type, uint32_t creator, uint16_t flags);

/* A one-file Mac format's extension (".bin", ".macbin", ".as",
 * ".applesingle", ".hqx" for its wrap) is part of the name on the card,
 * not of the Mac file: its length, to leave off when the name is shown,
 * or 0. */
int vfs_wrap_ext_len(const struct vfs_dirent *d);
const char *vfs_strerror(int err);
