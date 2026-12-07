#pragma once
#include "blockdev.h"

/* HFS and HFS+ file systems, read-only.
 *
 * Original implementation from the published formats: "Inside Macintosh:
 * Files", chapter 2 (HFS), and Apple Technical Note TN1150 (HFS Plus,
 * including HFSX and the HFS wrapper around an HFS Plus volume). No Apple
 * code.
 *
 * Paths are relative to the volume root and use '/'. Names are UTF-8: HFS
 * names are converted from Mac Roman, HFS+ names from UTF-16 (as stored,
 * that is decomposed). A '/' inside a Mac name (legal on the Mac) appears
 * as ':' (which Mac names cannot contain), as Mac OS X shows it. Names are
 * matched without regard to case (HFSX volumes: exactly).
 *
 * Every file has two forks: the data fork and the resource fork. All calls
 * take the volume mutex (threads only). */

#define HFS_MAX_NAME 256         /* UTF-8 bytes, with the NUL; HFS+ names can need up to 766 */

enum hfs_fork { HFS_DATA = 0, HFS_RSRC = 0xff };

struct hfs_dirent {
    char name[HFS_MAX_NAME];
    bool dir;
    uint32_t cnid;               /* catalog node ID (file or folder ID) */
    uint32_t parent;
    uint32_t type, creator;      /* Finder info (files) */
    uint16_t finder_flags;
    int16_t loc_v, loc_h;        /* the icon's place in its window (Finder info) */
    uint64_t data_size, rsrc_size;
    uint32_t valence;            /* folders: number of items (HFS+ and HFS) */
    uint32_t created, modified;  /* seconds since 1 Jan 1904 */
};

struct hfs_vol;
struct hfs_file;

int  hfs_mount(struct blockdev *dev, struct hfs_vol **out);
void hfs_unmount(struct hfs_vol *v);
const char *hfs_label(struct hfs_vol *v);
bool hfs_is_plus(struct hfs_vol *v);         /* HFS+ or HFSX (also when wrapped in HFS) */
uint64_t hfs_total_bytes(struct hfs_vol *v);
uint64_t hfs_free_bytes(struct hfs_vol *v);
uint32_t hfs_block_size(struct hfs_vol *v);  /* allocation block size */

int hfs_stat(struct hfs_vol *v, const char *path, struct hfs_dirent *out);
/* Calls cb for each item in a folder, in catalog order; cb returns
 * non-zero to stop (that value is returned). cb runs with the volume
 * locked: it must not call the volume itself. */
int hfs_list(struct hfs_vol *v, const char *path,
             int (*cb)(void *ctx, const struct hfs_dirent *e), void *ctx);

struct hfs_file *hfs_open(struct hfs_vol *v, const char *path, enum hfs_fork fork, int *err);
int  hfs_read(struct hfs_file *f, void *buf, uint32_t n);
int  hfs_seek(struct hfs_file *f, uint64_t pos);
uint64_t hfs_size(struct hfs_file *f);
void hfs_close(struct hfs_file *f);

/* The signature at byte 1024 of a volume: 0 if neither HFS nor HFS+. */
int hfs_probe(const uint8_t sector2[512]);   /* 1: HFS, 2: HFS+/HFSX */
