/*
 * FAT32 file system driver (clean-room, from the published FAT32 layout:
 * boot sector/BPB, FSInfo, FAT, 32-byte directory entries, VFAT long
 * names). Reads and writes; long file names in both directions.
 *
 * Design notes
 *  - All metadata goes through blk_read/blk_write single-block calls, so it
 *    is served from the write-through block cache. Whole sectors of file
 *    data are moved with multi-block calls straight to/from the device.
 *  - Every public call takes the volume mutex; calls are thread-only.
 *  - Directory entries are written as each operation finishes (no delayed
 *    write-back), so pulling the card loses at most the call in progress.
 *  - The volume is read-only until fat_set_writable(v, true). The VFS only
 *    does that when the volume holds "ninefold/allow-writes".
 */
#include "fat.h"
#include "heap.h"
#include "kprintf.h"

#define EOC      0x0FFFFFF8u     /* >= this: end of chain */
#define EOC_MARK 0x0FFFFFFFu
#define BAD_CLUS 0x0FFFFFF7u
#define MAX_LFN_ENTS 20          /* 20 x 13 = 260 >= 255 characters */

struct fat_vol {
    struct blockdev *dev;
    mutex_t lock;
    uint32_t spc;                /* sectors per cluster */
    uint32_t reserved;           /* first FAT sector */
    uint32_t nfats, fat_sz;      /* sectors per FAT */
    uint32_t data_start;         /* first sector of cluster 2 */
    uint32_t nclusters;          /* valid cluster numbers are 2..nclusters+1 */
    uint32_t root_clus;
    uint32_t fsinfo_sec;         /* 0 if none */
    uint32_t free_count;         /* 0xFFFFFFFF if unknown */
    uint32_t next_free;
    bool fsinfo_dirty;
    bool writable;
    char label[12];
    struct fat_file *mapped;     /* files that fat_reserve was called for */
    uint8_t sec[BLOCK_SIZE];     /* scratch sector, used under lock */
};

struct fat_file {
    struct fat_vol *v;
    uint32_t ent_clus, ent_idx;  /* directory entry location */
    uint32_t first, size, pos;
    uint32_t cur_clus, cur_n;    /* cluster number of cluster index cur_n */
    int flags;
    uint16_t wdate, wtime;
    struct run { uint32_t n, clus; } *run;   /* fat_reserve: cluster index n on is at clus on... */
    uint32_t nruns;
    struct fat_file *next_mapped;
};

/* ------------------------------------------------------------ helpers */

static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static void wr16(uint8_t *p, uint16_t x) { p[0] = (uint8_t)x; p[1] = (uint8_t)(x >> 8); }
static void wr32(uint8_t *p, uint32_t x)
{
    p[0] = (uint8_t)x; p[1] = (uint8_t)(x >> 8); p[2] = (uint8_t)(x >> 16); p[3] = (uint8_t)(x >> 24);
}

static char upc(char c) { return (c >= 'a' && c <= 'z') ? (char)(c - 32) : c; }
static char lowc(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }

static bool name_eq(const char *a, const char *b)
{
    while (*a && *b)
        if (upc(*a++) != upc(*b++))
            return false;
    return *a == *b;
}

static uint32_t cbytes(struct fat_vol *v) { return v->spc * BLOCK_SIZE; }
static uint32_t ents_per_clus(struct fat_vol *v) { return v->spc * (BLOCK_SIZE / 32); }
static uint32_t clus_sec(struct fat_vol *v, uint32_t c) { return v->data_start + (c - 2) * v->spc; }
static bool clus_ok(struct fat_vol *v, uint32_t c) { return c >= 2 && c < v->nclusters + 2; }

static void (*clock_fn)(uint16_t *date, uint16_t *time);

void fat_set_clock(void (*fn)(uint16_t *date, uint16_t *time)) { clock_fn = fn; }

/* The time for new and written files: the system clock, or (in host tests
 * and before the clock is set up) the time this file was compiled. */
static void now_dos(uint16_t *date, uint16_t *time)
{
    if (clock_fn) {
        clock_fn(date, time);
        return;
    }
    static const char mon[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    const char *d = __DATE__, *t = __TIME__;     /* "Mmm dd yyyy", "hh:mm:ss" */
    int m = 1;
    for (int i = 0; i < 12; i++)
        if (d[0] == mon[i * 3] && d[1] == mon[i * 3 + 1] && d[2] == mon[i * 3 + 2])
            m = i + 1;
    int day = (d[4] == ' ' ? 0 : d[4] - '0') * 10 + d[5] - '0';
    int yr = (d[7] - '0') * 1000 + (d[8] - '0') * 100 + (d[9] - '0') * 10 + d[10] - '0';
    int hh = (t[0] - '0') * 10 + t[1] - '0', mm = (t[3] - '0') * 10 + t[4] - '0';
    int ss = (t[6] - '0') * 10 + t[7] - '0';
    *date = (uint16_t)((yr - 1980) << 9 | m << 5 | day);
    *time = (uint16_t)(hh << 11 | mm << 5 | ss / 2);
}

/* ------------------------------------------------------------ FAT table */

static int fat_get(struct fat_vol *v, uint32_t c, uint32_t *out)
{
    uint32_t off = c * 4;
    int r = blk_read(v->dev, v->reserved + off / BLOCK_SIZE, 1, v->sec);
    if (r)
        return r;
    *out = rd32(v->sec + off % BLOCK_SIZE) & 0x0FFFFFFF;
    return 0;
}

static int fat_set(struct fat_vol *v, uint32_t c, uint32_t val)
{
    uint32_t off = c * 4;
    for (uint32_t f = 0; f < v->nfats; f++) {
        uint32_t s = v->reserved + f * v->fat_sz + off / BLOCK_SIZE;
        int r = blk_read(v->dev, s, 1, v->sec);
        if (r)
            return r;
        uint8_t *p = v->sec + off % BLOCK_SIZE;
        wr32(p, (rd32(p) & 0xF0000000) | (val & 0x0FFFFFFF));   /* keep top 4 bits */
        if ((r = blk_write(v->dev, s, 1, v->sec)))
            return r;
    }
    return 0;
}

/* Allocate one cluster, mark it end-of-chain, link it after `prev` (if
 * non-zero) and optionally zero it. */
static int clus_alloc(struct fat_vol *v, uint32_t prev, bool zero, uint32_t *out)
{
    uint32_t start = clus_ok(v, v->next_free) ? v->next_free : 2;
    uint32_t c = start, val;
    for (uint32_t n = 0; n < v->nclusters; n++) {
        int r = fat_get(v, c, &val);
        if (r)
            return r;
        if (val == 0) {
            if ((r = fat_set(v, c, EOC_MARK)))
                return r;
            if (prev && (r = fat_set(v, prev, c)))
                return r;
            if (zero) {
                memset(v->sec, 0, BLOCK_SIZE);
                for (uint32_t s = 0; s < v->spc; s++)
                    if ((r = blk_write(v->dev, clus_sec(v, c) + s, 1, v->sec)))
                        return r;
            }
            if (v->free_count != 0xFFFFFFFF && v->free_count)
                v->free_count--;
            v->next_free = c + 1;
            v->fsinfo_dirty = true;
            *out = c;
            return 0;
        }
        if (++c >= v->nclusters + 2)
            c = 2;
    }
    return E_NOSPC;
}

/* One sector of the FAT, being changed: written to every copy at once. */
struct fatsec { uint32_t s; bool dirty; uint8_t b[BLOCK_SIZE]; };

static int fatsec_flush(struct fat_vol *v, struct fatsec *t)
{
    int r = 0;
    for (uint32_t k = 0; t->dirty && k < v->nfats && !r; k++)
        r = blk_write(v->dev, v->reserved + k * v->fat_sz + t->s, 1, t->b);
    t->dirty = false;
    return r;
}

static int fatsec_at(struct fat_vol *v, struct fatsec *t, uint32_t c)
{
    uint32_t s = c * 4 / BLOCK_SIZE;
    if (t->s == s)
        return 0;
    int r = fatsec_flush(v, t);
    t->s = 0xFFFFFFFF;
    if (!r)
        r = blk_read(v->dev, v->reserved + s, 1, t->b);
    if (!r)
        t->s = s;
    return r;
}

/* A sector of the FAT is read and written once, however many of the
 * chain's clusters are in it (2.3). */
static int chain_free(struct fat_vol *v, uint32_t c)
{
    struct fatsec *t = kmalloc(sizeof *t);
    if (!t)
        return E_NOMEM;
    t->s = 0xFFFFFFFF;
    t->dirty = false;
    int r = 0;
    while (clus_ok(v, c) && !(r = fatsec_at(v, t, c))) {
        uint8_t *e = t->b + c * 4 % BLOCK_SIZE;
        uint32_t next = rd32(e) & 0x0FFFFFFF;
        if (!next)
            break;                      /* free already: a chain that runs into itself */
        wr32(e, rd32(e) & 0xF0000000);
        t->dirty = true;
        if (v->free_count != 0xFFFFFFFF)
            v->free_count++;
        if (c < v->next_free)
            v->next_free = c;
        v->fsinfo_dirty = true;
        c = next;
    }
    int w = fatsec_flush(v, t);
    kfree(t);
    return r ? r : w;
}

static int fsinfo_flush(struct fat_vol *v)
{
    if (!v->fsinfo_dirty || !v->fsinfo_sec)
        return 0;
    int r = blk_read(v->dev, v->fsinfo_sec, 1, v->sec);
    if (r)
        return r;
    if (rd32(v->sec) == 0x41615252 && rd32(v->sec + 484) == 0x61417272) {
        wr32(v->sec + 488, v->free_count);
        wr32(v->sec + 492, v->next_free);
        if ((r = blk_write(v->dev, v->fsinfo_sec, 1, v->sec)))
            return r;
    }
    v->fsinfo_dirty = false;
    return 0;
}

/* ------------------------------------------------------------ directory entries */

/* A position in a directory: cluster + entry index within that cluster. */
struct dpos { uint32_t clus, idx; };

static int ent_read(struct fat_vol *v, struct dpos p, uint8_t ent[32])
{
    uint32_t off = p.idx * 32;
    int r = blk_read(v->dev, clus_sec(v, p.clus) + off / BLOCK_SIZE, 1, v->sec);
    if (!r)
        memcpy(ent, v->sec + off % BLOCK_SIZE, 32);
    return r;
}

static int ent_write(struct fat_vol *v, struct dpos p, const uint8_t ent[32])
{
    uint32_t off = p.idx * 32, s = clus_sec(v, p.clus) + off / BLOCK_SIZE;
    int r = blk_read(v->dev, s, 1, v->sec);
    if (r)
        return r;
    memcpy(v->sec + off % BLOCK_SIZE, ent, 32);
    return blk_write(v->dev, s, 1, v->sec);
}

/* Advance; returns 1 at end of chain (p unchanged), <0 on error. If
 * `grow`, a new zeroed cluster is appended instead of ending. */
static int dpos_next(struct fat_vol *v, struct dpos *p, bool grow)
{
    if (++p->idx < ents_per_clus(v))
        return 0;
    uint32_t next;
    int r = fat_get(v, p->clus, &next);
    if (r)
        return r;
    if (next >= EOC || !clus_ok(v, next)) {
        p->idx--;
        if (!grow)
            return 1;
        if ((r = clus_alloc(v, p->clus, true, &next)))
            return r;
    }
    p->clus = next;
    p->idx = 0;
    return 0;
}

static uint8_t lfn_sum(const uint8_t *sn)
{
    uint8_t s = 0;
    for (int i = 0; i < 11; i++)
        s = (uint8_t)(((s & 1) << 7) + (s >> 1) + sn[i]);
    return s;
}

/* 8.3 entry name -> "NAME.EXT", honouring the NT lower-case flags. */
static void short_to_str(const uint8_t *e, char *out)
{
    int k = 0;
    bool lb = e[12] & 0x08, le = e[12] & 0x10;
    for (int i = 0; i < 8 && e[i] != ' '; i++) {
        char c = (char)(i == 0 && e[0] == 0x05 ? 0xE5 : e[i]);
        out[k++] = lb ? lowc(c) : c;
    }
    if (e[8] != ' ') {
        out[k++] = '.';
        for (int i = 8; i < 11 && e[i] != ' '; i++)
            out[k++] = le ? lowc((char)e[i]) : (char)e[i];
    }
    out[k] = 0;
}

static int utf8_put(char *out, int k, int max, uint16_t c)
{
    if (c < 0x80) {
        if (k + 1 < max) out[k++] = (char)c;
    } else if (c < 0x800) {
        if (k + 2 < max) { out[k++] = (char)(0xC0 | c >> 6); out[k++] = (char)(0x80 | (c & 0x3F)); }
    } else if (k + 3 < max) {
        out[k++] = (char)(0xE0 | c >> 12);
        out[k++] = (char)(0x80 | ((c >> 6) & 0x3F));
        out[k++] = (char)(0x80 | (c & 0x3F));
    }
    return k;
}

static const uint8_t lfn_off[13] = { 1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30 };

/* Directory iterator yielding complete entries (long name assembled). */
struct dir_it {
    struct dpos p;
    bool done;
};

/* Returns 1 with *d filled, 0 at end, <0 on error. Skips deleted entries,
 * the volume label and (unless want_dots) "." / "..". */
static int dir_next(struct fat_vol *v, struct dir_it *it, struct fat_dirent *d, bool want_dots)
{
    uint16_t lfn[MAX_LFN_ENTS * 13 + 1];
    int expect = 0, nlfn = 0;
    uint8_t sum = 0;
    struct dpos lfn_pos = { 0, 0 };
    uint8_t e[32];
    while (!it->done) {
        struct dpos here = it->p;
        int r = ent_read(v, here, e);
        if (r)
            return r;
        r = dpos_next(v, &it->p, false);
        if (r < 0)
            return r;
        if (r == 1)
            it->done = true;
        if (e[0] == 0x00) {
            it->done = true;
            return 0;
        }
        if (e[0] == 0xE5) {
            expect = 0;
            continue;
        }
        if ((e[11] & 0x3F) == FAT_ATTR_LFN) {
            int ord = e[0] & 0x1F;
            if (e[0] & 0x40) {
                if (ord < 1 || ord > MAX_LFN_ENTS) { expect = 0; continue; }
                nlfn = ord;
                sum = e[13];
                lfn_pos = here;
                lfn[ord * 13] = 0;
                expect = ord;
            } else if (ord != expect || e[13] != sum) {
                expect = 0;
                continue;
            }
            for (int i = 0; i < 13; i++)
                lfn[(ord - 1) * 13 + i] = rd16(e + lfn_off[i]);
            expect = ord - 1 > 0 ? ord - 1 : -1;   /* -1: complete, short entry next */
            continue;
        }
        if (e[11] & FAT_ATTR_VOLID) {
            expect = 0;
            continue;
        }
        bool dot = e[0] == '.' && (e[1] == ' ' || (e[1] == '.' && e[2] == ' '));
        if (dot && !want_dots) {
            expect = 0;
            continue;
        }
        memset(d, 0, sizeof *d);
        short_to_str(e, d->short_name);
        if (expect == -1 && lfn_sum(e) == sum) {
            int k = 0;
            for (int i = 0; i < nlfn * 13 && lfn[i] && lfn[i] != 0xFFFF; i++)
                k = utf8_put(d->name, k, FAT_MAX_NAME, lfn[i]);
            d->name[k] = 0;
            d->nlfn = nlfn;
            d->lfn_clus = lfn_pos.clus;
            d->lfn_idx = lfn_pos.idx;
        } else {
            memcpy(d->name, d->short_name, 13);
            d->lfn_clus = here.clus;
            d->lfn_idx = here.idx;
        }
        d->attr = e[11];
        d->size = rd32(e + 28);
        d->cluster = (uint32_t)rd16(e + 20) << 16 | rd16(e + 26);
        d->wtime = rd16(e + 22);
        d->wdate = rd16(e + 24);
        d->ent_clus = here.clus;
        d->ent_idx = here.idx;
        return 1;
    }
    return 0;
}

static void dir_open(struct fat_vol *v, uint32_t clus, struct dir_it *it)
{
    it->p.clus = clus ? clus : v->root_clus;
    it->p.idx = 0;
    it->done = false;
}

static void root_dirent(struct fat_vol *v, struct fat_dirent *d)
{
    memset(d, 0, sizeof *d);
    d->attr = FAT_ATTR_DIR;
    d->cluster = v->root_clus;
}

/* Find `name` (one component, length n) in directory `clus`. */
static int dir_find(struct fat_vol *v, uint32_t clus, const char *name, int n, struct fat_dirent *d)
{
    char comp[FAT_MAX_NAME];
    if (n <= 0 || n >= FAT_MAX_NAME)
        return E_NOENT;
    memcpy(comp, name, (size_t)n);
    comp[n] = 0;
    bool dots = !strcmp(comp, ".") || !strcmp(comp, "..");
    struct dir_it it;
    dir_open(v, clus, &it);
    int r;
    while ((r = dir_next(v, &it, d, dots)) == 1) {
        if (name_eq(d->name, comp) || name_eq(d->short_name, comp)) {
            if (dots && (d->cluster == 0 || d->cluster == v->root_clus))
                d->cluster = v->root_clus;      /* ".." of a top-level folder */
            return 0;
        }
    }
    return r < 0 ? r : E_NOENT;
}

/* Resolve a full path. If `leaf` is non-NULL, only the parent directory is
 * resolved: *parent gets it and *leaf points at the last component. */
static int lookup(struct fat_vol *v, const char *path, struct fat_dirent *d, const char **leaf)
{
    root_dirent(v, d);
    while (*path == '/')
        path++;
    while (*path) {
        const char *end = path;
        while (*end && *end != '/')
            end++;
        const char *rest = end;
        while (*rest == '/')
            rest++;
        if (leaf && !*rest) {
            *leaf = path;
            return 0;
        }
        if (!(d->attr & FAT_ATTR_DIR))
            return E_NOTDIR;
        int r = dir_find(v, d->cluster, path, (int)(end - path), d);
        if (r)
            return r;
        path = rest;
    }
    if (leaf)
        return E_INVAL;         /* path names the root */
    return 0;
}

/* ------------------------------------------------------------ creating entries */

static bool sfn_char_ok(char c)
{
    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || (unsigned char)c >= 0x80)
        return true;
    for (const char *s = "$%'-_@~`!(){}^#&"; *s; s++)
        if (c == *s)
            return true;
    return false;
}

/* Build an 8.3 name for `name`. Returns true if the name is exactly
 * representable (so no long-name entries are needed). */
static bool make_sfn(const char *name, uint8_t sn[11])
{
    memset(sn, ' ', 11);
    bool exact = true;
    const char *dot = NULL;
    for (const char *s = name; *s; s++)
        if (*s == '.')
            dot = s;
    if (dot == name)
        dot = NULL;                 /* ".profile": no extension */
    int k = 0;
    for (const char *s = name; *s && s != dot; s++) {
        char c = *s;
        if (c == ' ' || c == '.') { exact = false; continue; }
        if (c != upc(c)) exact = false;
        c = upc(c);
        if ((unsigned char)c >= 0x80 || !sfn_char_ok(c)) { exact = false; c = '_'; }
        if (k < 8) sn[k++] = (uint8_t)c;
        else exact = false;
    }
    if (k == 0) { exact = false; sn[0] = '_'; }
    if (dot) {
        k = 0;
        for (const char *s = dot + 1; *s; s++) {
            char c = *s;
            if (c == ' ') { exact = false; continue; }
            if (c != upc(c)) exact = false;
            c = upc(c);
            if ((unsigned char)c >= 0x80 || !sfn_char_ok(c)) { exact = false; c = '_'; }
            if (k < 3) sn[8 + k++] = (uint8_t)c;
            else exact = false;
        }
    }
    if (sn[0] == 0xE5)
        sn[0] = 0x05;
    return exact;
}

static int sfn_exists(struct fat_vol *v, uint32_t dir, const uint8_t sn[11], bool *exists)
{
    struct dir_it it;
    struct fat_dirent d;
    char want[13];
    short_to_str((const uint8_t[32]){ sn[0], sn[1], sn[2], sn[3], sn[4], sn[5], sn[6], sn[7],
                                      sn[8], sn[9], sn[10] }, want);
    dir_open(v, dir, &it);
    int r;
    *exists = false;
    while ((r = dir_next(v, &it, &d, true)) == 1)
        if (name_eq(d.short_name, want)) {
            *exists = true;
            return 0;
        }
    return r;
}

#define MAX_TAIL 99999

/* The lowest numeric tail N for which "BASE~N.EXT" (sn: the 8.3 name,
 * its first `bl` characters the base) is not in folder `dir`. */
static int free_tail(struct fat_vol *v, uint32_t dir, const uint8_t sn[11], int bl, int *out)
{
    uint8_t *used = kzalloc(MAX_TAIL / 8 + 1);
    if (!used)
        return E_NOMEM;
    char ext[4];
    int el = 0;
    for (int i = 8; i < 11 && sn[i] != ' '; i++)
        ext[el++] = (char)sn[i];
    ext[el] = 0;
    struct dir_it it;
    struct fat_dirent d;
    dir_open(v, dir, &it);
    int r;
    while ((r = dir_next(v, &it, &d, true)) == 1) {
        const char *s = d.short_name, *dot = s, *t = NULL;
        while (*dot && *dot != '.')
            dot++;
        for (const char *c = s; c < dot; c++)
            if (*c == '~')
                t = c;
        /* the same extension */
        const char *e = *dot ? dot + 1 : dot;
        int k = 0;
        while (e[k] && k < el && upc(e[k]) == ext[k])
            k++;
        if (!t || k != el || e[k])
            continue;
        int num = 0, digits = 0;
        for (const char *c = t + 1; c < dot && digits < 6; c++, digits++) {
            if (*c < '0' || *c > '9') {
                digits = 0;
                break;
            }
            num = num * 10 + (*c - '0');
        }
        if (!digits || t + 1 + digits != dot || num < 1 || num > MAX_TAIL)
            continue;
        /* the base, as cut for a tail this long */
        int pl = bl < 8 - (1 + digits) ? bl : 8 - (1 + digits);
        bool same = (int)(t - s) == pl;
        for (int i = 0; same && i < pl; i++)
            same = upc(s[i]) == (char)sn[i];
        if (same)
            used[num / 8] |= (uint8_t)(1 << (num % 8));
    }
    int n = 1;
    while (n <= MAX_TAIL && (used[n / 8] >> (n % 8) & 1))
        n++;
    kfree(used);
    if (r < 0)
        return r;
    if (n > MAX_TAIL)
        return E_EXIST;
    *out = n;
    return 0;
}

/* UTF-8 -> UCS-2 (BMP); returns length or -1 if too long. */
static int to_ucs2(const char *s, uint16_t *out, int max)
{
    int n = 0;
    while (*s) {
        unsigned c = (unsigned char)*s++;
        if (c >= 0xE0 && s[0] && s[1]) {
            c = (c & 0x0F) << 12 | ((unsigned char)s[0] & 0x3F) << 6 | ((unsigned char)s[1] & 0x3F);
            s += 2;
        } else if (c >= 0xC0 && s[0]) {
            c = (c & 0x1F) << 6 | ((unsigned char)s[0] & 0x3F);
            s += 1;
        } else if (c >= 0x80) {
            c = '_';
        }
        if (n >= max)
            return -1;
        out[n++] = (uint16_t)c;
    }
    return n;
}

static bool name_valid(const char *name)
{
    if (!*name || !strcmp(name, ".") || !strcmp(name, ".."))
        return false;
    for (const char *s = name; *s; s++)
        if ((unsigned char)*s < 0x20 || *s == '/' || *s == '\\' || *s == ':' || *s == '*' ||
            *s == '?' || *s == '"' || *s == '<' || *s == '>' || *s == '|')
            return false;
    return true;
}

/* Create a directory entry `name` in directory `dir`. */
static int dir_add(struct fat_vol *v, uint32_t dir, const char *name, uint8_t attr,
                   uint32_t first, struct fat_dirent *out)
{
    if (!name_valid(name) || strlen(name) >= FAT_MAX_NAME)
        return E_INVAL;
    uint16_t u[MAX_LFN_ENTS * 13];
    int ulen = to_ucs2(name, u, 255);
    if (ulen < 0)
        return E_INVAL;

    uint8_t sn[11];
    bool exact = make_sfn(name, sn);
    bool exists;
    int r;
    if (exact) {
        if ((r = sfn_exists(v, dir, sn, &exists)))
            return r;
        if (exists)
            return E_EXIST;
    } else {
        /* Numeric tail: BASE~N.EXT, as short as the number needs, the
         * lowest N not taken. One pass over the folder finds the taken
         * ones (a pass per N would make a folder of similar names slow). */
        int bl = 0;
        while (bl < 8 && sn[bl] != ' ')
            bl++;
        int n;
        if ((r = free_tail(v, dir, sn, bl, &n)))
            return r;
        char tail[8];
        int tl = ksnprintf(tail, sizeof tail, "~%d", n);
        if (bl > 8 - tl)
            bl = 8 - tl;
        memset(sn + bl, ' ', (size_t)(8 - bl));
        memcpy(sn + bl, tail, (size_t)tl);
    }
    int nlfn = exact ? 0 : (ulen + 12) / 13;
    int need = nlfn + 1;

    /* Find `need` consecutive free slots, growing the directory if needed. */
    struct dpos slots[MAX_LFN_ENTS + 1], p = { dir ? dir : v->root_clus, 0 };
    int run = 0;
    uint8_t e[32];
    for (;;) {
        if ((r = ent_read(v, p, e)))
            return r;
        if (e[0] == 0x00 || e[0] == 0xE5) {
            slots[run++] = p;
            if (run == need)
                break;
        } else {
            run = 0;
        }
        r = dpos_next(v, &p, true);
        if (r)
            return r < 0 ? r : E_NOSPC;
    }

    uint8_t sum = lfn_sum(sn);
    for (int i = 0; i < nlfn; i++) {
        int ord = nlfn - i;                    /* stored last-part first */
        memset(e, 0, 32);
        e[0] = (uint8_t)(ord | (i == 0 ? 0x40 : 0));
        e[11] = FAT_ATTR_LFN;
        e[13] = sum;
        for (int j = 0; j < 13; j++) {
            int ci = (ord - 1) * 13 + j;
            uint16_t c = ci < ulen ? u[ci] : ci == ulen ? 0x0000 : 0xFFFF;
            wr16(e + lfn_off[j], c);
        }
        if ((r = ent_write(v, slots[i], e)))
            return r;
    }
    uint16_t date, time;
    now_dos(&date, &time);
    memset(e, 0, 32);
    memcpy(e, sn, 11);
    e[11] = attr;
    wr16(e + 14, time);
    wr16(e + 16, date);
    wr16(e + 18, date);
    wr16(e + 20, (uint16_t)(first >> 16));
    wr16(e + 22, time);
    wr16(e + 24, date);
    wr16(e + 26, (uint16_t)first);
    if ((r = ent_write(v, slots[nlfn], e)))
        return r;
    if (out) {
        memset(out, 0, sizeof *out);
        int k = 0;
        while (name[k] && k < FAT_MAX_NAME - 1) { out->name[k] = name[k]; k++; }
        short_to_str(e, out->short_name);
        out->attr = attr;
        out->cluster = first;
        out->wdate = date;
        out->wtime = time;
        out->ent_clus = slots[nlfn].clus;
        out->ent_idx = slots[nlfn].idx;
        out->lfn_clus = slots[0].clus;
        out->lfn_idx = slots[0].idx;
        out->nlfn = nlfn;
    }
    return 0;
}

/* ------------------------------------------------------------ mount */

int fat_mount(struct blockdev *dev, struct fat_vol **out)
{
    uint8_t *b = kmalloc(BLOCK_SIZE);
    if (!b)
        return E_NOMEM;
    int r = blk_read(dev, 0, 1, b);
    if (r) {
        kfree(b);
        return r;
    }
    uint32_t bps = rd16(b + 11), spc = b[13], res = rd16(b + 14), nfats = b[16];
    uint32_t root_ents = rd16(b + 17), fat16 = rd16(b + 22), fat32 = rd32(b + 36);
    uint32_t tot = rd16(b + 19) ? rd16(b + 19) : rd32(b + 32);
    if (b[510] != 0x55 || b[511] != 0xAA || bps != BLOCK_SIZE || !spc || (spc & (spc - 1)) ||
        !res || !nfats || root_ents || fat16 || !fat32 || tot > dev->nblocks) {
        kfree(b);
        return E_BADFS;                 /* not FAT32 with 512-byte sectors */
    }
    struct fat_vol *v = kzalloc(sizeof *v);
    if (!v) {
        kfree(b);
        return E_NOMEM;
    }
    v->dev = dev;
    v->lock = (mutex_t)MUTEX_INIT("fat");
    v->spc = spc;
    v->reserved = res;
    v->nfats = nfats;
    v->fat_sz = fat32;
    v->data_start = res + nfats * fat32;
    v->nclusters = (tot - v->data_start) / spc;
    if (v->nclusters > fat32 * (BLOCK_SIZE / 4) - 2)
        v->nclusters = fat32 * (BLOCK_SIZE / 4) - 2;
    v->root_clus = rd32(b + 44);
    v->fsinfo_sec = rd16(b + 48);
    v->free_count = 0xFFFFFFFF;
    v->next_free = 2;
    /* Label from the boot sector; the root directory's label entry wins. */
    memcpy(v->label, b + 71, 11);
    if (b[66] != 0x29)
        memcpy(v->label, "NO NAME    ", 11);
    if (!clus_ok(v, v->root_clus) || v->nclusters < 65525 / 64) {
        kfree(b);
        kfree(v);
        return E_BADFS;
    }
    if (v->fsinfo_sec && v->fsinfo_sec < res && !blk_read(dev, v->fsinfo_sec, 1, b) &&
        rd32(b) == 0x41615252 && rd32(b + 484) == 0x61417272) {
        if (rd32(b + 488) <= v->nclusters)
            v->free_count = rd32(b + 488);
        if (clus_ok(v, rd32(b + 492)))
            v->next_free = rd32(b + 492);
    } else {
        v->fsinfo_sec = 0;
    }
    kfree(b);

    uint8_t e[32];
    struct dpos p = { v->root_clus, 0 };
    for (int i = 0; i < 64; i++) {
        if (ent_read(v, p, e) || e[0] == 0)
            break;
        if (e[0] != 0xE5 && (e[11] & 0x3F) != FAT_ATTR_LFN && (e[11] & FAT_ATTR_VOLID)) {
            memcpy(v->label, e, 11);
            break;
        }
        if (dpos_next(v, &p, false))
            break;
    }
    for (int i = 10; i >= 0 && v->label[i] == ' '; i--)
        v->label[i] = 0;
    *out = v;
    return 0;
}

void fat_unmount(struct fat_vol *v) { kfree(v); }

const char *fat_label(struct fat_vol *v) { return v->label; }
bool fat_writable(struct fat_vol *v) { return v->writable; }
uint32_t fat_cluster_bytes(struct fat_vol *v) { return cbytes(v); }
uint64_t fat_total_bytes(struct fat_vol *v) { return (uint64_t)v->nclusters * cbytes(v); }

void fat_set_writable(struct fat_vol *v, bool rw)
{
    mutex_lock(&v->lock);
    v->writable = rw;
    if (v->dev->parent || rw)           /* a whole disk's own says whether its switch is on: that stays */
        v->dev->writable = rw;
    mutex_unlock(&v->lock);
}

int64_t fat_free_bytes(struct fat_vol *v)
{
    int64_t r = -1;
    mutex_lock(&v->lock);
    if (v->free_count == 0xFFFFFFFF) {          /* count them, 64 KB of the FAT at a time */
        enum { MANY = 128 };
        uint8_t *b = kmalloc(MANY * BLOCK_SIZE);
        uint32_t n = 0, end = v->nclusters + 2, c = 0;
        bool bad = !b;
        while (c < end && !bad) {
            uint32_t s = c / 128, k = MIN((end - c + 127) / 128, (uint32_t)MANY);
            bad = blk_read(v->dev, v->reserved + s, k, b) != 0;
            for (uint32_t i = 0; i < k * 128 && c < end; i++, c++)
                n += c >= 2 && !(rd32(b + i * 4) & 0x0FFFFFFF);
        }
        kfree(b);
        if (!bad)
            v->free_count = n;
    }
    if (v->free_count != 0xFFFFFFFF)
        r = (int64_t)v->free_count * cbytes(v);
    mutex_unlock(&v->lock);
    return r;
}

/* ------------------------------------------------------------ public: lookup */

int fat_stat(struct fat_vol *v, const char *path, struct fat_dirent *out)
{
    mutex_lock(&v->lock);
    int r = lookup(v, path, out, NULL);
    mutex_unlock(&v->lock);
    return r;
}

int fat_list(struct fat_vol *v, const char *path,
             int (*cb)(void *ctx, const struct fat_dirent *e), void *ctx)
{
    struct fat_dirent *d = kmalloc(sizeof *d);
    if (!d)
        return E_NOMEM;
    mutex_lock(&v->lock);
    int r = lookup(v, path, d, NULL);
    if (!r && !(d->attr & FAT_ATTR_DIR))
        r = E_NOTDIR;
    if (!r) {
        struct dir_it it;
        dir_open(v, d->cluster, &it);
        /* The callback runs with the volume locked: it must not call back
         * into this volume. */
        while ((r = dir_next(v, &it, d, false)) == 1)
            if (cb(ctx, d))
                break;
        if (r > 0)
            r = 0;
    }
    mutex_unlock(&v->lock);
    kfree(d);
    return r;
}

/* ------------------------------------------------------------ files */

/* Is this chain one that fat_reserve has found its way through? */
static bool is_mapped(struct fat_vol *v, uint32_t first)
{
    for (struct fat_file *f = v->mapped; f; f = f->next_mapped)
        if (first && f->first == first)
            return true;
    return false;
}

static int file_update_entry(struct fat_file *f)
{
    uint8_t e[32];
    struct dpos p = { f->ent_clus, f->ent_idx };
    int r = ent_read(f->v, p, e);
    if (r)
        return r;
    wr32(e + 28, f->size);
    wr16(e + 20, (uint16_t)(f->first >> 16));
    wr16(e + 26, (uint16_t)f->first);
    wr16(e + 22, f->wtime);
    wr16(e + 24, f->wdate);
    wr16(e + 18, f->wdate);
    e[11] |= FAT_ATTR_ARCH;
    return ent_write(f->v, p, e);
}

struct fat_file *fat_open(struct fat_vol *v, const char *path, int flags, int *err)
{
    int r = 0;
    struct fat_file *f = NULL;
    struct fat_dirent *d = kmalloc(sizeof *d);
    if (!d) {
        if (err) *err = E_NOMEM;
        return NULL;
    }
    bool wr = flags & (FAT_O_WRITE | FAT_O_CREATE | FAT_O_TRUNC | FAT_O_APPEND);
    mutex_lock(&v->lock);
    if (wr && !v->writable) {
        r = E_RDONLY;
        goto out;
    }
    r = lookup(v, path, d, NULL);
    if (r == E_NOENT && (flags & FAT_O_CREATE)) {
        const char *leaf;
        if ((r = lookup(v, path, d, &leaf)))
            goto out;
        if (!(d->attr & FAT_ATTR_DIR)) {
            r = E_NOTDIR;
            goto out;
        }
        r = dir_add(v, d->cluster, leaf, FAT_ATTR_ARCH, 0, d);
    }
    if (r)
        goto out;
    if (d->attr & FAT_ATTR_DIR) {
        r = E_ISDIR;
        goto out;
    }
    if (wr && (d->attr & FAT_ATTR_RO)) {
        r = E_RDONLY;
        goto out;
    }
    if (wr && is_mapped(v, d->cluster)) {
        r = E_BUSY;
        goto out;
    }
    f = kzalloc(sizeof *f);
    if (!f) {
        r = E_NOMEM;
        goto out;
    }
    f->v = v;
    f->ent_clus = d->ent_clus;
    f->ent_idx = d->ent_idx;
    f->first = d->cluster;
    f->size = d->size;
    f->flags = wr ? flags | FAT_O_WRITE : flags;
    f->wdate = d->wdate;
    f->wtime = d->wtime;
    f->cur_clus = f->first;
    if ((flags & FAT_O_TRUNC) && (f->size || f->first)) {
        r = chain_free(v, f->first);
        f->first = f->cur_clus = 0;
        f->size = 0;
        now_dos(&f->wdate, &f->wtime);
        if (!r)
            r = file_update_entry(f);
        if (!r)
            r = fsinfo_flush(v);
        if (r) {
            kfree(f);
            f = NULL;
        }
    }
out:
    mutex_unlock(&v->lock);
    kfree(d);
    if (err)
        *err = r;
    return f;
}

/* Cluster number holding byte offset `pos`; allocates when `grow`. */
static int file_clus(struct fat_file *f, uint32_t pos, bool grow, uint32_t *out)
{
    struct fat_vol *v = f->v;
    uint32_t n = pos / cbytes(v);
    int r;
    if (f->run) {
        uint32_t lo = 0, hi = f->nruns;
        while (hi - lo > 1) {
            uint32_t mid = (lo + hi) / 2;
            if (f->run[mid].n <= n)
                lo = mid;
            else
                hi = mid;
        }
        *out = f->run[lo].clus + (n - f->run[lo].n);
        return 0;
    }
    if (!f->first) {
        if (!grow)
            return E_IO;
        if ((r = clus_alloc(v, 0, false, &f->first)))
            return r;
        f->cur_clus = f->first;
        f->cur_n = 0;
    }
    if (n < f->cur_n || !clus_ok(v, f->cur_clus)) {
        f->cur_clus = f->first;
        f->cur_n = 0;
    }
    while (f->cur_n < n) {
        uint32_t next;
        if ((r = fat_get(v, f->cur_clus, &next)))
            return r;
        if (next >= EOC || !clus_ok(v, next)) {
            if (!grow)
                return E_IO;            /* chain shorter than the size says */
            if ((r = clus_alloc(v, f->cur_clus, false, &next)))
                return r;
        }
        f->cur_clus = next;
        f->cur_n++;
    }
    *out = f->cur_clus;
    return 0;
}

/* Move up to n bytes at f->pos to/from buf. */
static int file_io(struct fat_file *f, uint8_t *buf, uint32_t n, bool wr)
{
    struct fat_vol *v = f->v;
    uint32_t cb = cbytes(v), done = 0;
    int r = 0;
    while (done < n) {
        uint32_t c;
        if ((r = file_clus(f, f->pos, wr, &c)))
            break;
        uint32_t off = f->pos % cb;
        uint32_t sec = clus_sec(v, c) + off / BLOCK_SIZE, soff = off % BLOCK_SIZE;
        uint32_t left = n - done;
        if (soff == 0 && left >= BLOCK_SIZE) {
            /* Whole sectors, up to the end of this cluster, and on through
             * those that lie right behind it (2.3): one request. */
            uint32_t want = MIN(left / BLOCK_SIZE, 2048u), ns = MIN(want, (cb - off) / BLOCK_SIZE), c2;
            while (ns < want && !file_clus(f, f->pos + ns * BLOCK_SIZE, wr, &c2) && clus_sec(v, c2) == sec + ns)
                ns = MIN(want, ns + v->spc);
            r = wr ? blk_write(v->dev, sec, ns, buf + done) : blk_read(v->dev, sec, ns, buf + done);
            if (r)
                break;
            done += ns * BLOCK_SIZE;
            f->pos += ns * BLOCK_SIZE;
        } else {
            uint32_t k = MIN(left, BLOCK_SIZE - soff);
            if ((r = blk_read(v->dev, sec, 1, v->sec)))
                break;
            if (wr) {
                memcpy(v->sec + soff, buf + done, k);
                if ((r = blk_write(v->dev, sec, 1, v->sec)))
                    break;
            } else {
                memcpy(buf + done, v->sec + soff, k);
            }
            done += k;
            f->pos += k;
        }
    }
    return done ? (int)done : r;
}

int fat_read(struct fat_file *f, void *buf, uint32_t n)
{
    mutex_lock(&f->v->lock);
    if (f->pos >= f->size)
        n = 0;
    else if (n > f->size - f->pos)
        n = f->size - f->pos;
    int r = n ? file_io(f, buf, n, false) : 0;
    mutex_unlock(&f->v->lock);
    return r;
}

static int chain_grow(struct fat_vol *v, uint32_t last, uint32_t want, uint32_t *first);

/* The clusters that n more bytes at f->pos will need, taken together
 * (2.3) rather than each as the writing gets to it. If that can't be done,
 * the writing does it as far as it goes. */
static void make_room(struct fat_file *f, uint32_t n)
{
    struct fat_vol *v = f->v;
    uint32_t cb = cbytes(v), have = f->size / cb + (f->size % cb != 0), last = 0, next, head;
    uint32_t need = (uint32_t)(((uint64_t)f->pos + n + cb - 1) / cb);
    if (need < have + 2 || (!have && f->first))
        return;
    if (have && (file_clus(f, f->size - 1, false, &last) || fat_get(v, last, &next) || next < EOC))
        return;
    if (!chain_grow(v, last, need - have, &head) && !have)
        f->first = f->cur_clus = head, f->cur_n = 0;
}

int fat_write(struct fat_file *f, const void *buf, uint32_t n)
{
    struct fat_vol *v = f->v;
    if (!(f->flags & FAT_O_WRITE))
        return E_RDONLY;
    mutex_lock(&v->lock);
    int r;
    if (!v->writable) {
        r = E_RDONLY;
        goto out;
    }
    if (f->flags & FAT_O_APPEND)
        f->pos = f->size;
    if ((uint64_t)f->pos + n > 0xFFFFFFFFull)
        n = 0xFFFFFFFFu - f->pos;
    if (f->run) {                       /* reserved: inside it, and only its data */
        n = f->pos >= f->size ? 0 : MIN(n, f->size - f->pos);
        r = n ? file_io(f, (uint8_t *)buf, n, true) : E_RANGE;
        goto out;
    }
    make_room(f, n);
    r = file_io(f, (uint8_t *)buf, n, true);
    if (r > 0 || n == 0) {
        if (f->pos > f->size)
            f->size = f->pos;
        now_dos(&f->wdate, &f->wtime);
        int u = file_update_entry(f);
        int s = fsinfo_flush(v);
        if (u || s)
            r = u ? u : s;
    }
out:
    mutex_unlock(&v->lock);
    return r;
}

int fat_seek(struct fat_file *f, uint32_t pos)
{
    if (pos > f->size)
        return E_INVAL;         /* no sparse files */
    f->pos = pos;
    return 0;
}

uint32_t fat_size(struct fat_file *f) { return f->size; }

void fat_close(struct fat_file *f)
{
    if (!f)
        return;
    if (f->run) {
        mutex_lock(&f->v->lock);
        for (struct fat_file **p = &f->v->mapped; *p; p = &(*p)->next_mapped)
            if (*p == f) {
                *p = f->next_mapped;
                break;
            }
        mutex_unlock(&f->v->lock);
        kfree(f->run);
    }
    kfree(f);
}

/* `want` more clusters after `last` (0: a new chain, from *first). A
 * sector of the FAT is read and written once however many are found in
 * it. If the card fills up or fails, those taken are given back. */
static int chain_grow(struct fat_vol *v, uint32_t last, uint32_t want, uint32_t *first)
{
    struct fatsec *t = kmalloc(2 * sizeof *t), *u = t + 1;     /* where we look; where the last one found is */
    if (!t)
        return E_NOMEM;
    t->s = u->s = 0xFFFFFFFF;
    t->dirty = u->dirty = false;
    uint32_t c = clus_ok(v, v->next_free) ? v->next_free : 2, prev = 0, head = 0, got = 0;
    int r = 0;
    for (uint32_t n = 0; n < v->nclusters && got < want; n++) {
        if ((r = fatsec_at(v, t, c)))
            break;
        uint8_t *e = t->b + c * 4 % BLOCK_SIZE;
        if (!(rd32(e) & 0x0FFFFFFF)) {
            wr32(e, (rd32(e) & 0xF0000000) | EOC_MARK);
            t->dirty = true;
            if (prev && prev * 4 / BLOCK_SIZE == t->s) {
                uint8_t *q = t->b + prev * 4 % BLOCK_SIZE;
                wr32(q, (rd32(q) & 0xF0000000) | c);
            } else if (prev) {          /* the one before is in a sector already written */
                if ((r = fatsec_at(v, u, prev)))
                    break;
                uint8_t *q = u->b + prev * 4 % BLOCK_SIZE;
                wr32(q, (rd32(q) & 0xF0000000) | c);
                u->dirty = true;
                if ((r = fatsec_flush(v, u)))
                    break;
                u->s = 0xFFFFFFFF;
            }
            if (!head)
                head = c;
            prev = c;
            got++;
        }
        if (++c >= v->nclusters + 2)
            c = 2;
    }
    int w = fatsec_flush(v, t);
    r = r ? r : w ? w : got < want ? E_NOSPC : 0;
    kfree(t);
    if (got && v->free_count != 0xFFFFFFFF)
        v->free_count -= MIN(got, v->free_count);
    if (got) {
        v->next_free = c;
        v->fsinfo_dirty = true;
    }
    if (!r && last)
        r = fat_set(v, last, head);
    if (r && head)
        chain_free(v, head);
    *first = head;
    return r;
}

int fat_reserve(struct fat_file *f, uint32_t size)
{
    struct fat_vol *v = f->v;
    if (!(f->flags & FAT_O_WRITE))
        return E_RDONLY;
    mutex_lock(&v->lock);
    int r = 0;
    uint32_t cb = cbytes(v), need = size / cb + (size % cb != 0), have = 0, last = 0, next, cap = 0;
    struct run *run = NULL;
    uint32_t nruns = 0;
    if (!v->writable)
        r = E_RDONLY;
    else if (f->run)
        r = E_BUSY;
    for (int pass = 0; !r && pass < 2; pass++) {
        have = last = nruns = 0;
        for (uint32_t c = f->first; clus_ok(v, c) && have <= v->nclusters; c = next) {
            if (!nruns || c != last + 1) {
                if (nruns == cap) {
                    uint32_t ncap = cap ? cap * 2 : 64;
                    struct run *nr = kmalloc(ncap * sizeof *nr);
                    if (!nr) {
                        r = E_NOMEM;
                        break;
                    }
                    if (nruns)
                        memcpy(nr, run, nruns * sizeof *nr);
                    kfree(run);
                    run = nr;
                    cap = ncap;
                }
                run[nruns++] = (struct run){ have, c };
            }
            last = c;
            have++;
            if ((r = fat_get(v, c, &next)))
                break;
        }
        if (r || have >= need)
            break;
        if (pass) {
            r = E_IO;
            break;
        }
        uint32_t head;
        r = chain_grow(v, last, need - have, &head);
        if (!r && !f->first)
            f->first = f->cur_clus = head;
    }
    if (!r && size > f->size) {
        f->size = size;
        now_dos(&f->wdate, &f->wtime);
        r = file_update_entry(f);
    }
    int s = v->writable ? fsinfo_flush(v) : 0;
    r = r ? r : s;
    if (r || !nruns) {
        kfree(run);
    } else {
        f->run = run;
        f->nruns = nruns;
        f->next_mapped = v->mapped;
        v->mapped = f;
    }
    mutex_unlock(&v->lock);
    return r;
}

/* ------------------------------------------------------------ mkdir / unlink */

int fat_mkdir(struct fat_vol *v, const char *path)
{
    struct fat_dirent *d = kmalloc(sizeof *d);
    if (!d)
        return E_NOMEM;
    mutex_lock(&v->lock);
    int r;
    const char *leaf;
    uint32_t c = 0;
    if (!v->writable) {
        r = E_RDONLY;
        goto out;
    }
    if ((r = lookup(v, path, d, NULL)) != E_NOENT) {
        if (!r)
            r = E_EXIST;
        goto out;
    }
    if ((r = lookup(v, path, d, &leaf)))
        goto out;
    if (!(d->attr & FAT_ATTR_DIR)) {
        r = E_NOTDIR;
        goto out;
    }
    uint32_t parent = d->cluster;
    if ((r = clus_alloc(v, 0, true, &c)))
        goto out;
    uint8_t e[32];
    uint16_t date, time;
    now_dos(&date, &time);
    for (int i = 0; i < 2; i++) {
        uint32_t target = i == 0 ? c : (parent == v->root_clus ? 0 : parent);
        memset(e, 0, 32);
        memset(e, ' ', 11);
        e[0] = '.';
        if (i)
            e[1] = '.';
        e[11] = FAT_ATTR_DIR;
        wr16(e + 14, time);
        wr16(e + 16, date);
        wr16(e + 18, date);
        wr16(e + 20, (uint16_t)(target >> 16));
        wr16(e + 22, time);
        wr16(e + 24, date);
        wr16(e + 26, (uint16_t)target);
        if ((r = ent_write(v, (struct dpos){ c, (uint32_t)i }, e)))
            goto out;
    }
    r = dir_add(v, parent, leaf, FAT_ATTR_DIR, c, NULL);
out:
    if (r && c)
        chain_free(v, c);
    int s = fsinfo_flush(v);
    if (!r)
        r = s;
    mutex_unlock(&v->lock);
    kfree(d);
    return r;
}

/* Mark an entry's long-name entries and its short entry deleted. */
static int ent_delete(struct fat_vol *v, const struct fat_dirent *d)
{
    struct dpos p = { d->ent_clus, d->ent_idx };
    uint8_t e[32];
    /* The entry itself first: cut off after that, what is left of its long
     * name means nothing. The other way round it would have a short one. */
    int r = ent_read(v, p, e);
    e[0] = 0xE5;
    if (r || (r = ent_write(v, p, e)))
        return r;
    p = (struct dpos){ d->lfn_clus, d->lfn_idx };
    for (int i = 0; i < d->nlfn; i++) {
        if ((r = ent_read(v, p, e)))
            return r;
        e[0] = 0xE5;
        if ((r = ent_write(v, p, e)))
            return r;
        if ((r = dpos_next(v, &p, false)))
            return r > 0 ? E_BADFS : r;         /* long-name run past the end */
    }
    return 0;
}

int fat_unlink(struct fat_vol *v, const char *path)
{
    struct fat_dirent *d = kmalloc(sizeof *d), *x = kmalloc(sizeof *x);
    int r;
    if (!d || !x) {
        r = E_NOMEM;
        goto done;
    }
    mutex_lock(&v->lock);
    if (!v->writable) {
        r = E_RDONLY;
        goto out;
    }
    if ((r = lookup(v, path, d, NULL)))
        goto out;
    if (d->cluster == v->root_clus && !d->ent_clus) {
        r = E_INVAL;                    /* the root */
        goto out;
    }
    if (d->attr & FAT_ATTR_RO) {
        r = E_RDONLY;
        goto out;
    }
    if (is_mapped(v, d->cluster)) {
        r = E_BUSY;                     /* somebody is writing in it, and knows where it lies */
        goto out;
    }
    if (d->attr & FAT_ATTR_DIR) {
        struct dir_it it;
        dir_open(v, d->cluster, &it);
        r = dir_next(v, &it, x, false);
        if (r < 0)
            goto out;
        if (r == 1) {
            r = E_NOTEMPTY;
            goto out;
        }
    }
    if ((r = ent_delete(v, d)))
        goto out;
    r = chain_free(v, d->cluster);
    int s = fsinfo_flush(v);
    if (!r)
        r = s;
out:
    mutex_unlock(&v->lock);
done:
    kfree(d);
    kfree(x);
    return r;
}

int fat_touch(struct fat_vol *v, const char *path, uint16_t date, uint16_t time)
{
    struct fat_dirent *d = kmalloc(sizeof *d);
    if (!d)
        return E_NOMEM;
    mutex_lock(&v->lock);
    int r = v->writable ? lookup(v, path, d, NULL) : E_RDONLY;
    uint8_t e[32];
    if (!r && !d->ent_clus)
        r = E_INVAL;                    /* the root */
    if (!r)
        r = ent_read(v, (struct dpos){ d->ent_clus, d->ent_idx }, e);
    if (!r) {
        wr16(e + 22, time);
        wr16(e + 24, date);
        r = ent_write(v, (struct dpos){ d->ent_clus, d->ent_idx }, e);
    }
    mutex_unlock(&v->lock);
    kfree(d);
    return r;
}

/* ------------------------------------------------------------ rename / move */

/* The cluster of a directory's parent, from its ".." entry (0: the root). */
static int parent_of(struct fat_vol *v, uint32_t dir, uint32_t *out)
{
    uint8_t e[32];
    int r = ent_read(v, (struct dpos){ dir, 1 }, e);
    if (r)
        return r;
    if (e[0] != '.' || e[1] != '.')
        return E_BADFS;
    *out = (uint32_t)rd16(e + 20) << 16 | rd16(e + 26);
    return 0;
}

int fat_rename(struct fat_vol *v, const char *from, const char *to)
{
    struct fat_dirent *d = kmalloc(sizeof *d), *pd = kmalloc(sizeof *pd), *nd = kmalloc(sizeof *nd);
    int r;
    if (!d || !pd || !nd) {
        r = E_NOMEM;
        goto done;
    }
    mutex_lock(&v->lock);
    const char *leaf;
    if (!v->writable) {
        r = E_RDONLY;
        goto out;
    }
    if ((r = lookup(v, from, d, NULL)))
        goto out;
    if (d->cluster == v->root_clus && !d->ent_clus) {
        r = E_INVAL;                    /* the root */
        goto out;
    }
    r = lookup(v, to, nd, NULL);
    bool same = !r && nd->ent_clus == d->ent_clus && nd->ent_idx == d->ent_idx;   /* a change of case */
    /* Cut off half-way, with both names there for the same clusters: go on. */
    bool half = !r && !same && d->cluster && nd->cluster == d->cluster;
    if (r != E_NOENT && !same && !half) {
        if (!r)
            r = E_EXIST;
        goto out;
    }
    if ((r = lookup(v, to, pd, &leaf)))
        goto out;
    if (!(pd->attr & FAT_ATTR_DIR)) {
        r = E_NOTDIR;
        goto out;
    }
    uint32_t dest = pd->cluster == v->root_clus ? 0 : pd->cluster;
    bool is_dir = d->attr & FAT_ATTR_DIR;
    if (is_dir) {
        /* Not into itself or a folder inside it. */
        uint32_t c = dest;
        for (int depth = 0; c; depth++) {
            if (c == d->cluster || depth > 4096) {
                r = E_INVAL;
                goto out;
            }
            if ((r = parent_of(v, c, &c)))
                goto out;
        }
    }
    uint8_t old[32], e[32];
    struct dpos op = { d->ent_clus, d->ent_idx };
    if ((r = ent_read(v, op, old)))
        goto out;
    /* The new name's entries, then the old entry's contents under it:
     * attributes, times, first cluster and size stay as they were. */
    if (!half && (r = dir_add(v, pd->cluster, leaf, old[11], d->cluster, nd)))
        goto out;
    struct dpos np = { nd->ent_clus, nd->ent_idx };
    if (!(r = ent_read(v, np, e))) {
        memcpy(e + 11, old + 11, 21);
        e[12] = 0;                      /* no lower-case flags: the long name has the case */
        r = ent_write(v, np, e);
    }
    if (r) {
        ent_delete(v, nd);              /* not to be left with two names */
        goto out;
    }
    if ((r = ent_delete(v, d)) && (r = ent_delete(v, d)))      /* nor here */
        goto out;
    if (is_dir) {
        uint32_t was;
        if (!parent_of(v, d->cluster, &was) && was != dest) {
            if ((r = ent_read(v, (struct dpos){ d->cluster, 1 }, e)))
                goto out;
            wr16(e + 20, (uint16_t)(dest >> 16));
            wr16(e + 26, (uint16_t)dest);
            r = ent_write(v, (struct dpos){ d->cluster, 1 }, e);
        }
    }
out:;
    int s = fsinfo_flush(v);
    if (!r)
        r = s;
    mutex_unlock(&v->lock);
done:
    kfree(d);
    kfree(pd);
    kfree(nd);
    return r;
}

/* ------------------------------------------------------------ exchange */

int fat_exchange(struct fat_vol *v, const char *a, const char *b, bool mend)
{
    struct fat_dirent *da = kmalloc(sizeof *da), *db = kmalloc(sizeof *db);
    int r;
    if (!da || !db) {
        r = E_NOMEM;
        goto done;
    }
    mutex_lock(&v->lock);
    if (!v->writable) {
        r = E_RDONLY;
        goto out;
    }
    if ((r = lookup(v, a, da, NULL)) || (r = lookup(v, b, db, NULL)))
        goto out;
    if ((da->attr | db->attr) & FAT_ATTR_DIR) {
        r = E_ISDIR;
        goto out;
    }
    if (is_mapped(v, da->cluster) || is_mapped(v, db->cluster)) {
        r = E_BUSY;
        goto out;
    }
    struct dpos pa = { da->ent_clus, da->ent_idx }, pb = { db->ent_clus, db->ent_idx };
    uint8_t ea[32], eb[32], t[12], was[32];
    if ((pa.clus == pb.clus && pa.idx == pb.idx) || (r = ent_read(v, pa, ea)) || (r = ent_read(v, pb, eb)))
        goto out;
    bool one = da->cluster && da->cluster == db->cluster;       /* cut off between the two writes */
    if (mend && !one)
        goto out;
    memcpy(was, ea, 32);
    memcpy(t, ea + 20, 12);                 /* first cluster, time, date and size */
    if (!one || (!mend && memcmp(ea + 20, eb + 20, 12))) {
        memcpy(ea + 20, eb + 20, 12);
        if ((r = ent_write(v, pa, ea)))
            goto out;
    }
    if (one) {
        memset(t, 0, 2);
        memset(t + 6, 0, 6);                /* no cluster, no bytes */
    }
    memcpy(eb + 20, t, 12);
    r = ent_write(v, pb, eb);
    if (r && !one)
        ent_write(v, pa, was);              /* the card refused: as it was */
out:
    mutex_unlock(&v->lock);
done:
    kfree(da);
    kfree(db);
    return r;
}
