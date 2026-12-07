#pragma once
#include "types.h"

enum part_scheme { SCHEME_NONE, SCHEME_MBR, SCHEME_GPT, SCHEME_APM };

enum fs_kind { FS_UNKNOWN, FS_FAT16, FS_FAT32, FS_EXFAT, FS_HFS, FS_HFSPLUS,
               FS_LINUX, FS_SCRATCH, FS_APPLE_META };

#define MAX_PARTS 16

struct part_info {
    uint64_t first, count;     /* 512-byte blocks */
    char type[32];             /* "0x0C", GPT type name, or APM pmParType */
    char name[32];             /* APM/GPT partition name if any */
    char label[32];            /* volume name read from the file system */
    enum fs_kind fs;
};

struct part_table {
    enum part_scheme scheme;
    int n;
    struct part_info p[MAX_PARTS];
};

/* Block reader callback: keeps this parser host-testable. */
typedef int (*part_read_fn)(void *ctx, uint64_t lba, uint32_t count, void *buf);

int partition_scan(part_read_fn rd, void *ctx, uint64_t disk_blocks, struct part_table *out);
const char *part_scheme_name(enum part_scheme s);
const char *fs_kind_name(enum fs_kind k);
