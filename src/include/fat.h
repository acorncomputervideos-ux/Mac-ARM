#pragma once
#include "blockdev.h"

/* FAT32 file system. Paths are relative to the volume root and use '/'.
 * Names are matched case-insensitively; long file names (VFAT LFN) are
 * read and written. All calls take the volume mutex (threads only). */

#define FAT_MAX_NAME 256

#define FAT_ATTR_RO     0x01
#define FAT_ATTR_HIDDEN 0x02
#define FAT_ATTR_SYSTEM 0x04
#define FAT_ATTR_VOLID  0x08
#define FAT_ATTR_DIR    0x10
#define FAT_ATTR_ARCH   0x20
#define FAT_ATTR_LFN    0x0F

#define FAT_O_READ   0x01
#define FAT_O_WRITE  0x02
#define FAT_O_CREATE 0x04
#define FAT_O_TRUNC  0x08
#define FAT_O_APPEND 0x10


struct fat_dirent {
    char name[FAT_MAX_NAME];     /* long name if present, else 8.3 */
    char short_name[13];
    uint8_t attr;
    uint32_t size;
    uint32_t cluster;
    uint16_t wdate, wtime;
    /* location of the short entry and of the first LFN entry */
    uint32_t ent_clus, ent_idx;
    uint32_t lfn_clus, lfn_idx;
    int nlfn;
};

struct fat_vol;
struct fat_file;

int  fat_mount(struct blockdev *dev, struct fat_vol **out);
void fat_unmount(struct fat_vol *v);           /* no file of it may be open */
const char *fat_label(struct fat_vol *v);
bool fat_writable(struct fat_vol *v);
void fat_set_writable(struct fat_vol *v, bool rw);
/* Where new and written files get their date and time (the kernel's clock);
 * unset, they get the time fat.c was compiled. */
void fat_set_clock(void (*fn)(uint16_t *date, uint16_t *time));
uint64_t fat_total_bytes(struct fat_vol *v);
int64_t  fat_free_bytes(struct fat_vol *v);       /* -1 if unknown */
uint32_t fat_cluster_bytes(struct fat_vol *v);

int fat_stat(struct fat_vol *v, const char *path, struct fat_dirent *out);
/* Calls cb for each entry (not "." / ".."); cb returns non-zero to stop. */
int fat_list(struct fat_vol *v, const char *path,
             int (*cb)(void *ctx, const struct fat_dirent *e), void *ctx);

struct fat_file *fat_open(struct fat_vol *v, const char *path, int flags, int *err);
int  fat_read(struct fat_file *f, void *buf, uint32_t n);
int  fat_write(struct fat_file *f, const void *buf, uint32_t n);
int  fat_seek(struct fat_file *f, uint32_t pos);
uint32_t fat_size(struct fat_file *f);
void fat_close(struct fat_file *f);
/* Make a file open for writing at least `size` bytes long, all of it at
 * once: what is new holds whatever was on the card. Then find where every
 * part of it lies, so that a seek costs nothing however long it is. While
 * such a file is open it can't be deleted or replaced (E_BUSY), and writes
 * inside it leave its folder alone: only its data moves. */
int  fat_reserve(struct fat_file *f, uint32_t size);

int fat_mkdir(struct fat_vol *v, const char *path);
/* Give a file or folder this date and time of modification. */
int fat_touch(struct fat_vol *v, const char *path, uint16_t date, uint16_t time);
int fat_unlink(struct fat_vol *v, const char *path);
/* Rename or move a file or folder within the volume. `to` must not exist;
 * a folder cannot move into itself. Its data is not copied. */
int fat_rename(struct fat_vol *v, const char *from, const char *to);
/* Two files' contents change places, neither being copied: one sector of
 * `a`'s folder is written, then one of `b`'s, so whenever the power goes
 * `a` is whole, the old or the new. Cut off between the two, both name the
 * new contents: do it again, or with `mend` (which changes nothing else),
 * and `b` is made empty, before anything is written to or deleted. A file
 * open for reading goes on reading what it was opened with. */
int fat_exchange(struct fat_vol *v, const char *a, const char *b, bool mend);
