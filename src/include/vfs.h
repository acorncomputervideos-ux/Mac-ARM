#pragma once
#include "fat.h"

/* Volume-level file access. Paths are absolute and start with a volume
 * name: "/NINEBOOT/ninefold/settings.txt". "/boot/..." is an alias for the
 * first FAT volume (the one the Pi firmware booted from).
 *
 * WRITE SAFETY: a volume is mounted read-only unless its root contains
 * "ninefold/allow-writes". Create that file on a card you are happy for
 * this experimental kernel to modify. */

#define VFS_MAX_VOLUMES 4

struct vfs_volume {
    char name[32];
    struct fat_vol *fat;
    struct blockdev *dev;
    bool writable;
};

/* Mount `dev` as FAT32; returns the volume index or a negative error. */
int vfs_mount_fat(struct blockdev *dev);
int vfs_volume_count(void);
struct vfs_volume *vfs_volume(int i);

/* Split a path into a volume and a volume-relative path. */
int vfs_resolve(const char *path, struct vfs_volume **vol, const char **rel);

int vfs_stat(const char *path, struct fat_dirent *out);
int vfs_list(const char *path, int (*cb)(void *ctx, const struct fat_dirent *e), void *ctx);
int vfs_mkdir(const char *path);
int vfs_unlink(const char *path);
/* Read a whole file (at most `max` bytes) into a kmalloc'd buffer with a
 * terminating NUL after the data. */
int vfs_read_file(const char *path, void **buf, uint32_t *len, uint32_t max);
/* Create or replace a file with `len` bytes. */
int vfs_write_file(const char *path, const void *buf, uint32_t len);

const char *vfs_strerror(int err);
