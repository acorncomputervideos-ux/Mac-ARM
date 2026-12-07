/*
 * Partition maps and volume names.
 *
 *   MBR  - IBM PC master boot record (what macOS "MBRFormat" writes)
 *   GPT  - UEFI GUID partition table (header + entries; CRCs not checked)
 *   APM  - Apple Partition Map, used by classic Mac OS disks
 *          (Inside Macintosh: Devices, "Partition Map Entry")
 *
 * Volume names: FAT16/32 boot-sector label, HFS Master Directory Block
 * drVN. HFS Plus keeps its name in the catalog B-tree; that is read by the
 * HFS+ driver in a later milestone.
 */
#include "partition.h"
#include "kprintf.h"

static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint64_t le64(const uint8_t *p) { return le32(p) | (uint64_t)le32(p + 4) << 32; }
static uint16_t be16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

static bool mem_eq(const void *a, const void *b, size_t n)
{
    const uint8_t *x = a, *y = b;
    while (n--)
        if (*x++ != *y++)
            return false;
    return true;
}

static void copy_str(char *dst, const uint8_t *src, size_t n, size_t cap)
{
    size_t i = 0;
    for (; i < n && i + 1 < cap && src[i]; i++)
        dst[i] = (src[i] >= 32 && src[i] < 127) ? (char)src[i] : '?';
    while (i > 0 && dst[i - 1] == ' ')   /* FAT labels are space-padded */
        i--;
    dst[i] = 0;
}

const char *part_scheme_name(enum part_scheme s)
{
    switch (s) {
    case SCHEME_MBR: return "MBR";
    case SCHEME_GPT: return "GPT";
    case SCHEME_APM: return "Apple Partition Map";
    default:         return "none";
    }
}

const char *fs_kind_name(enum fs_kind k)
{
    static const char *const n[] = { "unknown", "FAT16", "FAT32", "exFAT", "HFS",
                                     "HFS Plus", "Linux", "scratch", "Apple metadata" };
    return n[k];
}

/* Look inside a partition to identify the file system and its name. */
static void probe_fs(part_read_fn rd, void *ctx, struct part_info *p)
{
    uint8_t b[512];
    if (p->count < 4 || rd(ctx, p->first, 1, b) != 0)
        return;
    if (b[510] == 0x55 && b[511] == 0xAA) {
        if (mem_eq(b + 3, "EXFAT   ", 8)) {
            p->fs = FS_EXFAT;
        } else if (mem_eq(b + 82, "FAT32   ", 8)) {
            p->fs = FS_FAT32;
            copy_str(p->label, b + 71, 11, sizeof p->label);
        } else if (mem_eq(b + 54, "FAT16   ", 8) || mem_eq(b + 54, "FAT12   ", 8)) {
            p->fs = FS_FAT16;
            copy_str(p->label, b + 43, 11, sizeof p->label);
        }
        if (p->label[0] && mem_eq(p->label, "NO NAME", 7))
            p->label[0] = 0;
        if (p->fs != FS_UNKNOWN)
            return;
    }
    /* HFS MDB / HFS+ volume header live at byte offset 1024 (block 2). */
    if (rd(ctx, p->first + 2, 1, b) != 0)
        return;
    uint16_t sig = be16(b);
    if (sig == 0x4244) {                       /* 'BD': HFS */
        p->fs = FS_HFS;
        uint8_t len = b[36];
        copy_str(p->label, b + 37, len > 27 ? 27 : len, sizeof p->label);
        /* An HFS wrapper around HFS+ has drEmbedSigWord 'H+' at 0x7C. */
        if (be16(b + 0x7C) == 0x482B)
            p->fs = FS_HFSPLUS;
    } else if (sig == 0x482B || sig == 0x4858) {  /* 'H+' / 'HX' */
        p->fs = FS_HFSPLUS;
    }
}

static int add(struct part_table *t, uint64_t first, uint64_t count)
{
    if (t->n >= MAX_PARTS || !count)
        return -1;
    struct part_info *p = &t->p[t->n];
    memset(p, 0, sizeof *p);
    p->first = first;
    p->count = count;
    return t->n++;
}

static void scan_apm(part_read_fn rd, void *ctx, uint64_t blocks, struct part_table *t)
{
    uint8_t b[512];
    uint32_t nmap = 1;
    for (uint32_t i = 1; i <= nmap && i < 64; i++) {
        if (rd(ctx, i, 1, b) != 0 || be16(b) != 0x504D)   /* 'PM' */
            break;
        nmap = be32(b + 4);
        uint64_t start = be32(b + 8), count = be32(b + 12);
        if (start + count > blocks)
            continue;
        int k = add(t, start, count);
        if (k < 0)
            break;
        struct part_info *p = &t->p[k];
        copy_str(p->name, b + 16, 32, sizeof p->name);
        copy_str(p->type, b + 48, 32, sizeof p->type);
        if (mem_eq(p->type, "Apple_partition_map", 19) || mem_eq(p->type, "Apple_Driver", 12) ||
            mem_eq(p->type, "Apple_Free", 10) || mem_eq(p->type, "Apple_Patches", 13))
            p->fs = FS_APPLE_META;
    }
}

static const struct { uint8_t guid[16]; const char *name; enum fs_kind fs; } gpt_types[] = {
    /* EBD0A0A2-B9E5-4433-87C0-68B6B72699C7 Microsoft basic data */
    { { 0xA2,0xA0,0xD0,0xEB,0xE5,0xB9,0x33,0x44,0x87,0xC0,0x68,0xB6,0xB7,0x26,0x99,0xC7 }, "Basic data", FS_UNKNOWN },
    /* 48465300-0000-11AA-AA11-00306543ECAC Apple HFS+ */
    { { 0x00,0x53,0x46,0x48,0x00,0x00,0xAA,0x11,0xAA,0x11,0x00,0x30,0x65,0x43,0xEC,0xAC }, "Apple HFS+", FS_HFSPLUS },
    /* 0FC63DAF-8483-4772-8E79-3D69D8477DE4 Linux filesystem */
    { { 0xAF,0x3D,0xC6,0x0F,0x83,0x84,0x72,0x47,0x8E,0x79,0x3D,0x69,0xD8,0x47,0x7D,0xE4 }, "Linux", FS_LINUX },
    /* C12A7328-F81F-11D2-BA4B-00A0C93EC93B EFI system */
    { { 0x28,0x73,0x2A,0xC1,0x1F,0xF8,0xD2,0x11,0xBA,0x4B,0x00,0xA0,0xC9,0x3E,0xC9,0x3B }, "EFI system", FS_UNKNOWN },
};

static void scan_gpt(part_read_fn rd, void *ctx, uint64_t blocks, struct part_table *t)
{
    uint8_t h[512], e[512];
    if (rd(ctx, 1, 1, h) != 0)
        return;
    uint64_t lba = le64(h + 72);
    uint32_t n = le32(h + 80), esz = le32(h + 84);
    if (esz < 128 || esz > 512 || 512 % esz)
        return;
    uint32_t per = 512 / esz;
    for (uint32_t i = 0; i < n && i < 128; i++) {
        if (i % per == 0 && rd(ctx, lba + i / per, 1, e) != 0)
            return;
        const uint8_t *ent = e + (i % per) * esz;
        static const uint8_t zero[16];
        if (mem_eq(ent, zero, 16))
            continue;
        uint64_t first = le64(ent + 32), last = le64(ent + 40);
        if (last < first || last >= blocks)
            continue;
        int k = add(t, first, last - first + 1);
        if (k < 0)
            return;
        struct part_info *p = &t->p[k];
        ksnprintf(p->type, sizeof p->type, "GPT type");
        for (size_t g = 0; g < ARRAY_SIZE(gpt_types); g++)
            if (mem_eq(ent, gpt_types[g].guid, 16)) {
                ksnprintf(p->type, sizeof p->type, "%s", gpt_types[g].name);
                p->fs = gpt_types[g].fs;
            }
        /* Partition name: UTF-16LE, keep the ASCII subset. */
        int j = 0;
        for (int c = 0; c < 36 && j < (int)sizeof p->name - 1; c++) {
            uint16_t ch = le16(ent + 56 + 2 * c);
            if (!ch)
                break;
            p->name[j++] = ch < 128 ? (char)ch : '?';
        }
        p->name[j] = 0;
    }
}

int partition_scan(part_read_fn rd, void *ctx, uint64_t blocks, struct part_table *t)
{
    uint8_t b[512];
    memset(t, 0, sizeof *t);
    if (rd(ctx, 0, 1, b) != 0)
        return -1;

    if (be16(b) == 0x4552) {                           /* 'ER': Apple driver descriptor */
        t->scheme = SCHEME_APM;
        scan_apm(rd, ctx, blocks, t);
    } else if (b[510] == 0x55 && b[511] == 0xAA) {
        bool protective = false;
        for (int i = 0; i < 4; i++)
            if (b[446 + 16 * i + 4] == 0xEE)
                protective = true;
        if (protective) {
            uint8_t h[512];
            if (rd(ctx, 1, 1, h) == 0 && mem_eq(h, "EFI PART", 8)) {
                t->scheme = SCHEME_GPT;
                scan_gpt(rd, ctx, blocks, t);
            }
        } else if (b[446] == 0x00 || b[446] == 0x80) {
            t->scheme = SCHEME_MBR;
            for (int i = 0; i < 4; i++) {
                const uint8_t *e = b + 446 + 16 * i;
                uint8_t type = e[4];
                uint64_t first = le32(e + 8), count = le32(e + 12);
                if (!type || first + count > blocks)
                    continue;
                int k = add(t, first, count);
                if (k < 0)
                    break;
                ksnprintf(t->p[k].type, sizeof t->p[k].type, "0x%02x", type);
                if (type == 0x83) t->p[k].fs = FS_LINUX;
                if (type == 0xDA) t->p[k].fs = FS_SCRATCH;   /* "non-FS data" */
            }
        }
    }

    for (int i = 0; i < t->n; i++)
        if (t->p[i].fs == FS_UNKNOWN || t->p[i].fs == FS_HFSPLUS)
            probe_fs(rd, ctx, &t->p[i]);
    return t->n;
}
