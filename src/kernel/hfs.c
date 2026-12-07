/*
 * HFS and HFS+ (read-only) - see hfs.h.
 *
 * Original code, written from the published on-disk formats: "Inside
 * Macintosh: Files" chapter 2 for HFS, Apple Technical Note TN1150 for
 * HFS Plus. No Apple code.
 *
 * Both file systems keep their directory in a B-tree, the catalog: each
 * record is keyed by (parent folder ID, name), so a folder's items are
 * consecutive leaf records. Ordering by name uses Apple's case-folding
 * tables (Mac Roman for HFS, a Unicode table for HFS+). This driver does
 * not need them: it only ever searches for the key (folder ID, empty
 * name), the folder's own thread record, which sorts before every item
 * of the folder whatever the name ordering, and then walks the folder's
 * items in order. Looking a name up compares names case-insensitively
 * while walking (our own folding, which covers Latin, Greek and
 * Cyrillic letters). Large folders cost a walk, which is fine for now.
 *
 * Files longer than the extents in their catalog record (3 for HFS, 8 for
 * HFS+) continue in the extents overflow B-tree, keyed by (file ID, fork,
 * first block in the fork); those keys are numeric.
 */
#include "hfs.h"
#include "heap.h"
#include "kprintf.h"
#include "macroman.h"

#define SIG_HFS   0x4244      /* 'BD' */
#define SIG_PLUS  0x482b      /* 'H+' */
#define SIG_HFSX  0x4858      /* 'HX' */

enum { ND_LEAF = -1, ND_INDEX = 0, ND_HEADER = 1, ND_MAP = 2 };
enum { BT_BIG_KEYS = 2, BT_VARIABLE_INDEX_KEYS = 4 };
enum { CAT_FOLDER = 1, CAT_FILE = 2, CAT_FOLDER_THREAD = 3, CAT_FILE_THREAD = 4 };
enum { ID_ROOT_PARENT = 1, ID_ROOT = 2, ID_EXTENTS = 3, ID_CATALOG = 4 };
#define MAX_DEPTH 16

static inline uint16_t be16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }
static inline uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static inline uint64_t be64(const uint8_t *p) { return (uint64_t)be32(p) << 32 | be32(p + 4); }

struct extent { uint32_t start, count; };

struct fork {
    uint32_t id;
    uint8_t type;              /* HFS_DATA or HFS_RSRC */
    uint64_t size;             /* logical size in bytes */
    struct extent ext[8];      /* from the catalog record (3 used on HFS) */
    /* the last extents overflow record looked up */
    bool ov_valid;
    uint32_t ov_first;         /* fork block of ov[0] */
    struct extent ov[8];
};

struct btree {
    struct fork f;
    uint32_t root, total_nodes;
    uint16_t node_size, max_key;
    uint32_t attr;
};

struct hfs_vol {
    struct blockdev *dev;
    mutex_t lock;
    bool plus;
    bool binary_names;         /* HFSX with binary (case-sensitive) compare */
    uint64_t base;             /* byte offset of allocation block 0 */
    uint32_t bsize, total_blocks, free_blocks;
    int next;                  /* extents per record: 3 (HFS) or 8 (HFS+) */
    struct btree cat, ext;
    char label[HFS_MAX_NAME];
    uint8_t sector[BLOCK_SIZE];
};

struct hfs_file {
    struct hfs_vol *v;
    struct fork f;
    uint64_t pos;
};

/* ---- raw reads ------------------------------------------------------------ */
static int read_bytes(struct hfs_vol *v, uint64_t off, void *buf, uint32_t len)
{
    uint8_t *out = buf;
    while (len) {
        uint64_t lba = off / BLOCK_SIZE;
        uint32_t in = (uint32_t)(off % BLOCK_SIZE);
        if (!in && len >= BLOCK_SIZE) {             /* whole blocks straight in */
            uint32_t n = len / BLOCK_SIZE;
            int r = blk_read(v->dev, lba, n, out);
            if (r)
                return r;
            out += n * BLOCK_SIZE; off += n * BLOCK_SIZE; len -= n * BLOCK_SIZE;
            continue;
        }
        int r = blk_read(v->dev, lba, 1, v->sector);
        if (r)
            return r;
        uint32_t n = MIN(len, BLOCK_SIZE - in);
        memcpy(out, v->sector + in, n);
        out += n; off += n; len -= n;
    }
    return 0;
}

/* ---- B-trees -------------------------------------------------------------- */
static int bt_read_node(struct hfs_vol *v, struct btree *t, uint32_t n, uint8_t *buf);
static int ov_lookup(struct hfs_vol *v, struct fork *f, uint32_t fblock);

/* The physical block of fork block `fb`, and how many blocks follow it
 * contiguously. */
static int fork_map(struct hfs_vol *v, struct fork *f, uint32_t fb, uint32_t *phys, uint32_t *run)
{
    uint32_t base = 0;
    for (int i = 0; i < v->next; i++) {
        uint32_t c = f->ext[i].count;
        if (!c)
            break;
        if (fb < base + c) {
            *phys = f->ext[i].start + (fb - base);
            *run = c - (fb - base);
            return 0;
        }
        base += c;
    }
    if (!f->ov_valid || fb < f->ov_first) {
        int r = ov_lookup(v, f, fb);
        if (r)
            return r;
    }
    for (int pass = 0; pass < 2; pass++) {
        base = f->ov_first;
        for (int i = 0; i < v->next; i++) {
            uint32_t c = f->ov[i].count;
            if (!c)
                break;
            if (fb >= base && fb < base + c) {
                *phys = f->ov[i].start + (fb - base);
                *run = c - (fb - base);
                return 0;
            }
            base += c;
        }
        if (pass == 0) {                        /* beyond this record: look up the next */
            int r = ov_lookup(v, f, fb);
            if (r)
                return r;
        }
    }
    return E_BADFS;
}

static int fork_read(struct hfs_vol *v, struct fork *f, uint64_t off, void *buf, uint32_t len)
{
    if (off >= f->size)
        return 0;
    if (len > f->size - off)
        len = (uint32_t)(f->size - off);
    uint32_t done = 0;
    while (done < len) {
        uint64_t o = off + done;
        uint32_t phys, run;
        int r = fork_map(v, f, (uint32_t)(o / v->bsize), &phys, &run);
        if (r)
            return r;
        uint32_t in = (uint32_t)(o % v->bsize);
        uint64_t avail = (uint64_t)run * v->bsize - in;
        uint32_t n = (uint32_t)MIN((uint64_t)(len - done), avail);
        r = read_bytes(v, v->base + (uint64_t)phys * v->bsize + in, (uint8_t *)buf + done, n);
        if (r)
            return r;
        done += n;
    }
    return (int)done;
}

static int bt_read_node(struct hfs_vol *v, struct btree *t, uint32_t n, uint8_t *buf)
{
    int r = fork_read(v, &t->f, (uint64_t)n * t->node_size, buf, t->node_size);
    if (r < 0)
        return r;
    if (r != t->node_size)
        return E_BADFS;
    uint16_t nrec = be16(buf + 10);
    if (14 + 2u * nrec > t->node_size)
        return E_BADFS;
    uint32_t prev = 14;                     /* record offsets increase; the last entry is the free space */
    for (int i = 0; i <= nrec; i++) {
        uint16_t o = be16(buf + t->node_size - 2 * (i + 1));
        if (o < prev || o > t->node_size - 2 * (nrec + 1))
            return E_BADFS;
        prev = o;
    }
    return 0;
}

static inline int8_t node_kind(const uint8_t *n) { return (int8_t)n[8]; }
static inline uint16_t node_nrec(const uint8_t *n) { return be16(n + 10); }
static inline const uint8_t *rec_ptr(const struct btree *t, const uint8_t *n, int i)
{
    return n + be16(n + t->node_size - 2 * (i + 1));
}

/* Offset of the data that follows a record's key. */
static uint32_t key_data(const struct btree *t, const uint8_t *node, const uint8_t *key, bool index)
{
    uint32_t off = (uint32_t)(key - node);
    if (t->attr & BT_BIG_KEYS) {
        uint32_t kl = (index && !(t->attr & BT_VARIABLE_INDEX_KEYS)) ? t->max_key : be16(key);
        return off + 2 + kl;
    }
    uint32_t kl = (index && !(t->attr & BT_VARIABLE_INDEX_KEYS)) ? t->max_key : key[0];
    return (off + 1 + kl + 1) & ~1u;        /* records start on an even offset */
}

typedef bool (*key_le_fn)(const struct hfs_vol *v, const uint8_t *key, const void *target);

/* Find the leaf record with the greatest key <= target. *idx is -1 when
 * the target sorts before every record of that leaf. */
static int bt_search(struct hfs_vol *v, struct btree *t, key_le_fn le, const void *target,
                     uint8_t *node, uint32_t *node_no, int *idx)
{
    uint32_t n = t->root;
    if (!n)
        return E_NOENT;                     /* empty tree */
    for (int depth = 0; depth < MAX_DEPTH; depth++) {
        int r = bt_read_node(v, t, n, node);
        if (r)
            return r;
        int best = -1, nrec = node_nrec(node);
        for (int i = 0; i < nrec; i++) {
            if (!le(v, rec_ptr(t, node, i), target))
                break;
            best = i;
        }
        if (node_kind(node) == ND_LEAF) {
            *node_no = n;
            *idx = best;
            return 0;
        }
        if (node_kind(node) != ND_INDEX || !nrec)
            return E_BADFS;
        if (best < 0)
            best = 0;
        const uint8_t *k = rec_ptr(t, node, best);
        uint32_t d = key_data(t, node, k, true);
        if (d + 4 > t->node_size)
            return E_BADFS;
        n = be32(node + d);
    }
    return E_BADFS;
}

/* Step to the next leaf record; false at the end of the tree. */
static int bt_next(struct hfs_vol *v, struct btree *t, uint8_t *node, uint32_t *node_no, int *idx)
{
    (*idx)++;
    while (*idx >= node_nrec(node)) {
        uint32_t next = be32(node);
        if (!next)
            return 0;
        int r = bt_read_node(v, t, next, node);
        if (r)
            return r;
        if (node_kind(node) != ND_LEAF)
            return E_BADFS;
        *node_no = next;
        *idx = 0;
    }
    return 1;
}

/* ---- extents overflow ------------------------------------------------------------ */
struct ext_key { uint32_t id; uint8_t type; uint32_t start; };

static void parse_ext_key(const struct hfs_vol *v, const uint8_t *k, struct ext_key *o)
{
    if (v->plus) {
        o->type = k[2]; o->id = be32(k + 4); o->start = be32(k + 8);
    } else {
        o->type = k[1]; o->id = be32(k + 2); o->start = be16(k + 6);
    }
}

static bool ext_le(const struct hfs_vol *v, const uint8_t *k, const void *target)
{
    const struct ext_key *t = target;
    struct ext_key a;
    parse_ext_key(v, k, &a);
    if (a.id != t->id) return a.id < t->id;
    if (a.type != t->type) return a.type < t->type;
    return a.start <= t->start;
}

static void parse_extents(const struct hfs_vol *v, const uint8_t *p, struct extent *e)
{
    for (int i = 0; i < 8; i++)
        e[i] = (struct extent){ 0, 0 };
    for (int i = 0; i < v->next; i++)
        e[i] = v->plus ? (struct extent){ be32(p + 8 * i), be32(p + 8 * i + 4) }
                       : (struct extent){ be16(p + 4 * i), be16(p + 4 * i + 2) };
}

int hfs_overflow_lookups;                   /* statistics (the tests check it) */

static int ov_lookup(struct hfs_vol *v, struct fork *f, uint32_t fblock)
{
    hfs_overflow_lookups++;
    if (f->id == ID_EXTENTS)
        return E_BADFS;                     /* the extents file cannot overflow */
    uint8_t *node = kmalloc(v->ext.node_size);
    if (!node)
        return E_NOMEM;
    struct ext_key t = { f->id, f->type, fblock };
    uint32_t nn;
    int idx, r = bt_search(v, &v->ext, ext_le, &t, node, &nn, &idx);
    if (!r && idx < 0)
        r = E_BADFS;
    if (!r) {
        const uint8_t *k = rec_ptr(&v->ext, node, idx);
        struct ext_key a;
        parse_ext_key(v, k, &a);
        uint32_t d = key_data(&v->ext, node, k, false);
        if (a.id != f->id || a.type != f->type || d + (v->plus ? 64u : 12u) > v->ext.node_size) {
            r = E_BADFS;
        } else {
            parse_extents(v, node + d, f->ov);
            f->ov_first = a.start;
            f->ov_valid = true;
        }
    }
    kfree(node);
    return r;
}

/* ---- names -------------------------------------------------------------------- */

#define MAX_UNITS 255

/* A catalog name as Unicode code points; '/' becomes ':'. */
static int name_cps(const struct hfs_vol *v, const uint8_t *key, uint32_t *cp)
{
    int n = 0;
    if (v->plus) {
        int len = MIN(be16(key + 6), MAX_UNITS);
        len = MIN(len, ((int)be16(key) - 6) / 2);         /* the name must fit in the key */
        const uint8_t *u = key + 8;
        for (int i = 0; i < len; i++) {
            uint32_t c = be16(u + 2 * i);
            if (c >= 0xd800 && c < 0xdc00 && i + 1 < len) {
                uint32_t lo = be16(u + 2 * (i + 1));
                if (lo >= 0xdc00 && lo < 0xe000) {
                    c = 0x10000 + ((c - 0xd800) << 10) + (lo - 0xdc00);
                    i++;
                }
            }
            cp[n++] = c == '/' ? ':' : c;
        }
    } else {
        int len = MIN(key[6], 31);
        len = MIN(len, (int)key[0] - 6);
        for (int i = 0; i < len; i++) {
            uint8_t c = key[7 + i];
            cp[n++] = c == '/' ? ':' : c < 0x80 ? c : mac_roman_hi[c - 0x80];
        }
    }
    return n;
}

static int put_utf8(char *out, int cap, int o, uint32_t c)
{
    char b[4];
    int n;
    if (c < 0x80) { b[0] = (char)c; n = 1; }
    else if (c < 0x800) { b[0] = (char)(0xc0 | c >> 6); b[1] = (char)(0x80 | (c & 0x3f)); n = 2; }
    else if (c < 0x10000) { b[0] = (char)(0xe0 | c >> 12); b[1] = (char)(0x80 | (c >> 6 & 0x3f)); b[2] = (char)(0x80 | (c & 0x3f)); n = 3; }
    else { b[0] = (char)(0xf0 | c >> 18); b[1] = (char)(0x80 | (c >> 12 & 0x3f)); b[2] = (char)(0x80 | (c >> 6 & 0x3f)); b[3] = (char)(0x80 | (c & 0x3f)); n = 4; }
    if (o + n >= cap)
        return -1;
    memcpy(out + o, b, (size_t)n);
    return o + n;
}

static void cps_to_utf8(const uint32_t *cp, int n, char *out, int cap)
{
    int o = 0;
    for (int i = 0; i < n; i++) {
        int r = put_utf8(out, cap, o, cp[i]);
        if (r < 0)
            break;
        o = r;
    }
    out[o] = 0;
}

/* One path component (up to '/' or the end) as code points. */
static int utf8_cps(const char *s, int len, uint32_t *cp, int max)
{
    int n = 0;
    const uint8_t *p = (const uint8_t *)s, *e = p + len;
    while (p < e && n < max) {
        uint32_t c = *p++;
        int more = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0;
        if (more)
            c &= 0x3f >> more;
        while (more-- && p < e)
            c = c << 6 | (*p++ & 0x3f);
        cp[n++] = c;
    }
    return n;
}

static uint32_t fold(uint32_t c)
{
    if (c >= 'A' && c <= 'Z') return c + 32;
    if (c >= 0xc0 && c <= 0xde && c != 0xd7) return c + 32;
    if (c >= 0x100 && c <= 0x17f && c != 0x130 && c != 0x131 && c != 0x138 && c != 0x149) {
        bool odd_lower = (c >= 0x100 && c <= 0x137) || (c >= 0x14a && c <= 0x177);
        if (odd_lower) return c | 1;
        if ((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17e)) return (c & 1) ? c + 1 : c;
    }
    if (c == 0x178) return 0xff;
    if (c >= 0x391 && c <= 0x3a9 && c != 0x3a2) return c + 32;
    if (c >= 0x410 && c <= 0x42f) return c + 32;
    if (c >= 0x400 && c <= 0x40f) return c + 80;
    return c;
}

static bool names_equal(const struct hfs_vol *v, const uint32_t *a, int na, const uint32_t *b, int nb)
{
    if (na != nb)
        return false;
    for (int i = 0; i < na; i++)
        if (a[i] != b[i] && (v->binary_names || fold(a[i]) != fold(b[i])))
            return false;
    return true;
}

/* ---- catalog ---------------------------------------------------------------------- */
static uint32_t cat_parent(const uint8_t *key) { return be32(key + 2); }       /* same offset in HFS and HFS+ keys */
static int cat_name_len(const struct hfs_vol *v, const uint8_t *key) { return v->plus ? be16(key + 6) : key[6]; }

/* key <= (folder, "") */
static bool thread_le(const struct hfs_vol *v, const uint8_t *k, const void *target)
{
    uint32_t want = *(const uint32_t *)target, p = cat_parent(k);
    return p < want || (p == want && cat_name_len(v, k) == 0);
}

static int rec_type(const struct hfs_vol *v, const uint8_t *d) { return v->plus ? be16(d) : (int8_t)d[0]; }

static void get_fork(const struct hfs_vol *v, const uint8_t *p, uint32_t id, uint8_t type, uint64_t size, struct fork *f)
{
    memset(f, 0, sizeof *f);
    f->id = id;
    f->type = type;
    f->size = size;
    parse_extents(v, p, f->ext);
}

/* Fill a dirent from a folder or file record (false for other records).
 * forks: the file's two forks, if wanted. */
static bool parse_record(const struct hfs_vol *v, const uint8_t *key, const uint8_t *d, uint32_t dlen,
                         struct hfs_dirent *e, struct fork *forks)
{
    int t = rec_type(v, d);
    memset(e, 0, sizeof *e);
    if (t != CAT_FOLDER && t != CAT_FILE)
        return false;
    uint32_t need = v->plus ? (t == CAT_FOLDER ? 88 : 248) : (t == CAT_FOLDER ? 70 : 102);
    if (dlen < need)
        return false;
    uint32_t cp[MAX_UNITS];
    int n = name_cps(v, key, cp);
    cps_to_utf8(cp, n, e->name, sizeof e->name);
    e->parent = cat_parent(key);
    e->dir = t == CAT_FOLDER;
    if (v->plus) {
        e->cnid = be32(d + 8);
        e->created = be32(d + 12);
        e->modified = be32(d + 16);
        if (e->dir) {
            e->valence = be32(d + 4);
            e->finder_flags = be16(d + 48 + 8);
            e->loc_v = (int16_t)be16(d + 48 + 10);            /* DInfo.frLocation */
            e->loc_h = (int16_t)be16(d + 48 + 12);
        } else {
            e->type = be32(d + 48);
            e->creator = be32(d + 52);
            e->finder_flags = be16(d + 56);
            e->loc_v = (int16_t)be16(d + 58);                 /* FInfo.fdLocation */
            e->loc_h = (int16_t)be16(d + 60);
            e->data_size = be64(d + 88);
            e->rsrc_size = be64(d + 168);
            if (forks) {
                get_fork(v, d + 88 + 16, e->cnid, HFS_DATA, e->data_size, &forks[0]);
                get_fork(v, d + 168 + 16, e->cnid, HFS_RSRC, e->rsrc_size, &forks[1]);
            }
        }
    } else if (e->dir) {
        e->valence = be16(d + 4);
        e->cnid = be32(d + 6);
        e->created = be32(d + 10);
        e->modified = be32(d + 14);
        e->finder_flags = be16(d + 22 + 8);
        e->loc_v = (int16_t)be16(d + 22 + 10);
        e->loc_h = (int16_t)be16(d + 22 + 12);
    } else {
        e->type = be32(d + 4);
        e->creator = be32(d + 8);
        e->finder_flags = be16(d + 12);
        e->loc_v = (int16_t)be16(d + 14);
        e->loc_h = (int16_t)be16(d + 16);
        e->cnid = be32(d + 20);
        e->data_size = be32(d + 26);
        e->rsrc_size = be32(d + 36);
        e->created = be32(d + 44);
        e->modified = be32(d + 48);
        if (forks) {
            get_fork(v, d + 74, e->cnid, HFS_DATA, e->data_size, &forks[0]);
            get_fork(v, d + 86, e->cnid, HFS_RSRC, e->rsrc_size, &forks[1]);
        }
    }
    return true;
}

typedef int (*item_fn)(void *ctx, const struct hfs_vol *v, const uint8_t *key, const uint8_t *d, uint32_t dlen);

/* Every catalog record keyed under `folder`, in order: first the folder's
 * own thread, then its items. fn returns non-zero to stop. */
static int walk_folder(struct hfs_vol *v, uint32_t folder, item_fn fn, void *ctx)
{
    struct btree *t = &v->cat;
    uint8_t *node = kmalloc(t->node_size);
    if (!node)
        return E_NOMEM;
    uint32_t nn;
    int idx, r = bt_search(v, t, thread_le, &folder, node, &nn, &idx);
    if (r == E_NOENT) {
        kfree(node);
        return 0;
    }
    idx = idx < 0 ? -1 : idx - 1;           /* bt_next then lands on the thread (or the first record) */
    uint32_t steps = 0, last = nn;
    while (!r) {
        int s = bt_next(v, t, node, &nn, &idx);
        if (nn != last) {                   /* a damaged tree could link its leaves in a loop */
            last = nn;
            if (++steps > t->total_nodes) {
                r = E_BADFS;
                break;
            }
        }
        if (s <= 0) {
            r = s;
            break;
        }
        const uint8_t *k = rec_ptr(t, node, idx);
        uint32_t p = cat_parent(k);
        if (p < folder)
            continue;                       /* only when the search landed early */
        if (p > folder)
            break;
        uint32_t d = key_data(t, node, k, false);
        uint32_t end = be16(node + t->node_size - 2 * (idx + 2));    /* the next record (or free space) */
        if (d >= end || end > t->node_size) {
            r = E_BADFS;
            break;
        }
        r = fn(ctx, v, k, node + d, end - d);
    }
    kfree(node);
    return r;
}

/* The thread record of `id` itself is the record with key (id, ""): bt_search
 * lands on it. Returns the parent and name of `id`. */
struct thread_ctx { uint32_t parent; uint32_t cp[MAX_UNITS]; int n; bool found; };

static int thread_item(void *ctx, const struct hfs_vol *v, const uint8_t *key, const uint8_t *d, uint32_t dlen)
{
    struct thread_ctx *c = ctx;
    if (cat_name_len(v, key) != 0)
        return 1;                           /* past the thread: no thread record */
    int t = rec_type(v, d);
    if (t != CAT_FOLDER_THREAD && t != CAT_FILE_THREAD)
        return E_BADFS;
    if (v->plus) {
        if (dlen < 10)
            return E_BADFS;
        c->parent = be32(d + 4);
        /* the thread's name has the layout of a key's name: build a fake key */
        uint8_t fk[8 + 2 * MAX_UNITS];
        int len = MIN(be16(d + 8), MAX_UNITS);
        if (10u + 2u * (uint32_t)len > dlen)
            return E_BADFS;
        memcpy(fk + 6, d + 8, 2 + 2 * (size_t)len);
        fk[0] = (uint8_t)((6 + 2 * len) >> 8);
        fk[1] = (uint8_t)(6 + 2 * len);
        c->n = name_cps(v, fk, c->cp);
    } else {
        if (dlen < 15)
            return E_BADFS;
        c->parent = be32(d + 10);
        uint8_t fk[7 + 31];
        int len = MIN(d[14], 31);
        if (15u + (uint32_t)len > dlen)
            return E_BADFS;
        fk[0] = (uint8_t)(6 + len);
        fk[6] = (uint8_t)len;
        memcpy(fk + 7, d + 15, (size_t)len);
        c->n = name_cps(v, fk, c->cp);
    }
    c->found = true;
    return 1;
}

struct find_ctx {
    const uint32_t *cp;
    int n;
    struct hfs_dirent *e;
    struct fork *forks;
    bool found;
};

static int find_item(void *ctx, const struct hfs_vol *v, const uint8_t *key, const uint8_t *d, uint32_t dlen)
{
    struct find_ctx *c = ctx;
    if (cat_name_len(v, key) == 0)
        return 0;                           /* the folder's thread */
    uint32_t cp[MAX_UNITS];
    int n = name_cps(v, key, cp);
    if (!names_equal(v, cp, n, c->cp, c->n))
        return 0;
    if (parse_record(v, key, d, dlen, c->e, c->forks)) {
        c->found = true;
        return 1;
    }
    return 0;
}

/* Resolve a path to its catalog record. */
static int lookup(struct hfs_vol *v, const char *path, struct hfs_dirent *e, struct fork *forks)
{
    /* the root: found by name under its parent, via its thread */
    struct thread_ctx th = { 0 };
    int r = walk_folder(v, ID_ROOT, thread_item, &th);
    if (r < 0)
        return r;
    if (!th.found)
        return E_BADFS;
    struct find_ctx fc = { th.cp, th.n, e, forks, false };
    r = walk_folder(v, th.parent, find_item, &fc);
    if (r < 0)
        return r;
    if (!fc.found)
        return E_BADFS;
    const char *p = path;
    for (;;) {
        while (*p == '/')
            p++;
        if (!*p)
            return 0;
        if (!e->dir)
            return E_NOTDIR;
        int len = 0;
        while (p[len] && p[len] != '/')
            len++;
        uint32_t cp[MAX_UNITS];
        int n = utf8_cps(p, len, cp, MAX_UNITS);
        uint32_t folder = e->cnid;
        struct find_ctx c = { cp, n, e, forks, false };
        r = walk_folder(v, folder, find_item, &c);
        if (r < 0)
            return r;
        if (!c.found)
            return E_NOENT;
        p += len;
    }
}

/* ---- mounting ------------------------------------------------------------------------ */
static int open_btree(struct hfs_vol *v, struct btree *t)
{
    uint8_t hdr[BLOCK_SIZE];
    t->node_size = BLOCK_SIZE;                          /* enough to read the header record */
    int r = fork_read(v, &t->f, 0, hdr, sizeof hdr);
    if (r < 0)
        return r;
    if (r < 106 || node_kind(hdr) != ND_HEADER)
        return E_BADFS;
    const uint8_t *h = hdr + 14;
    t->root = be32(h + 2);
    t->total_nodes = be32(h + 22);
    t->node_size = be16(h + 18);
    t->max_key = be16(h + 20);
    t->attr = be32(h + 38);
    if (t->node_size < 512 || t->node_size > 32768 || (t->node_size & (t->node_size - 1)))
        return E_BADFS;
    if (!v->plus)
        t->attr = 0;                        /* HFS: reserved, fixed-size index keys */
    if (t == &v->cat && v->plus && h[37] == 0xbc)
        v->binary_names = true;             /* HFSX keyCompareType: binary */
    return 0;
}

int hfs_probe(const uint8_t s[512])
{
    uint16_t sig = be16(s);
    if (sig == SIG_HFS)
        return be16(s + 124) == SIG_PLUS ? 2 : 1;
    if (sig == SIG_PLUS || sig == SIG_HFSX)
        return 2;
    return 0;
}

int hfs_mount(struct blockdev *dev, struct hfs_vol **out)
{
    struct hfs_vol *v = kzalloc(sizeof *v);
    if (!v)
        return E_NOMEM;
    v->dev = dev;
    uint8_t s[BLOCK_SIZE];
    int r = read_bytes(v, 1024, s, sizeof s);
    if (r)
        goto fail;
    r = E_BADFS;
    uint16_t sig = be16(s);
    if (sig == SIG_HFS) {
        uint32_t albsz = be32(s + 20);
        uint16_t alst = be16(s + 28);
        if (!albsz || albsz % 512)
            goto fail;
        if (be16(s + 124) == SIG_PLUS) {    /* an HFS wrapper: the real volume is inside */
            v->base = (uint64_t)alst * 512 + (uint64_t)be16(s + 126) * albsz;
            r = read_bytes(v, v->base + 1024, s, sizeof s);
            if (r)
                goto fail;
            r = E_BADFS;
            sig = be16(s);
        } else {
            v->plus = false;
            v->next = 3;
            v->base = (uint64_t)alst * 512;
            v->bsize = albsz;
            v->total_blocks = be16(s + 18);
            v->free_blocks = be16(s + 34);
            uint8_t vn[40];
            int len = MIN(s[36], 27);
            vn[0] = (uint8_t)(6 + len);
            vn[6] = (uint8_t)len;
            memcpy(vn + 7, s + 37, (size_t)len);
            uint32_t cp[31];
            int n = name_cps(v, vn, cp);
            cps_to_utf8(cp, n, v->label, sizeof v->label);
            get_fork(v, s + 134, ID_EXTENTS, HFS_DATA, be32(s + 130), &v->ext.f);
            get_fork(v, s + 150, ID_CATALOG, HFS_DATA, be32(s + 146), &v->cat.f);
        }
    }
    if (sig == SIG_PLUS || sig == SIG_HFSX) {
        v->plus = true;
        v->next = 8;
        v->bsize = be32(s + 40);
        v->total_blocks = be32(s + 44);
        v->free_blocks = be32(s + 48);
        if (v->bsize < 512 || (v->bsize & (v->bsize - 1)))
            goto fail;
        get_fork(v, s + 192 + 16, ID_EXTENTS, HFS_DATA, be64(s + 192), &v->ext.f);
        get_fork(v, s + 272 + 16, ID_CATALOG, HFS_DATA, be64(s + 272), &v->cat.f);
    } else if (!v->next) {
        goto fail;
    }
    if ((r = open_btree(v, &v->ext)) || (r = open_btree(v, &v->cat)))
        goto fail;
    if (v->plus) {                          /* the volume name is the root folder's name */
        struct thread_ctx th = { 0 };
        r = walk_folder(v, ID_ROOT, thread_item, &th);
        if (r < 0)
            goto fail;
        if (!th.found) {
            r = E_BADFS;
            goto fail;
        }
        cps_to_utf8(th.cp, th.n, v->label, sizeof v->label);
    }
    kprintf("hfs: %s volume \"%s\", %u blocks of %u bytes, %u free\n", v->plus ? "HFS+" : "HFS",
            v->label, v->total_blocks, v->bsize, v->free_blocks);
    *out = v;
    return 0;
fail:
    kfree(v);
    return r;
}

void hfs_unmount(struct hfs_vol *v) { kfree(v); }
const char *hfs_label(struct hfs_vol *v) { return v->label; }
bool hfs_is_plus(struct hfs_vol *v) { return v->plus; }
uint64_t hfs_total_bytes(struct hfs_vol *v) { return (uint64_t)v->total_blocks * v->bsize; }
uint64_t hfs_free_bytes(struct hfs_vol *v) { return (uint64_t)v->free_blocks * v->bsize; }
uint32_t hfs_block_size(struct hfs_vol *v) { return v->bsize; }

/* ---- public calls --------------------------------------------------------------------- */
int hfs_stat(struct hfs_vol *v, const char *path, struct hfs_dirent *out)
{
    mutex_lock(&v->lock);
    int r = lookup(v, path, out, NULL);
    mutex_unlock(&v->lock);
    return r;
}

struct list_ctx { int (*cb)(void *, const struct hfs_dirent *); void *ctx; };

static int list_item(void *ctx, const struct hfs_vol *v, const uint8_t *key, const uint8_t *d, uint32_t dlen)
{
    struct list_ctx *c = ctx;
    struct hfs_dirent e;
    if (cat_name_len(v, key) == 0 || !parse_record(v, key, d, dlen, &e, NULL))
        return 0;
    return c->cb(c->ctx, &e);
}

int hfs_list(struct hfs_vol *v, const char *path, int (*cb)(void *ctx, const struct hfs_dirent *e), void *ctx)
{
    mutex_lock(&v->lock);
    struct hfs_dirent e;
    int r = lookup(v, path, &e, NULL);
    if (!r && !e.dir)
        r = E_NOTDIR;
    if (!r) {
        struct list_ctx c = { cb, ctx };
        r = walk_folder(v, e.cnid, list_item, &c);
    }
    mutex_unlock(&v->lock);
    return r;
}

struct hfs_file *hfs_open(struct hfs_vol *v, const char *path, enum hfs_fork fork, int *err)
{
    mutex_lock(&v->lock);
    struct hfs_dirent e;
    struct fork forks[2];
    int r = lookup(v, path, &e, forks);
    if (!r && e.dir)
        r = E_ISDIR;
    struct hfs_file *f = NULL;
    if (!r) {
        f = kzalloc(sizeof *f);
        if (!f) {
            r = E_NOMEM;
        } else {
            f->v = v;
            f->f = forks[fork == HFS_RSRC ? 1 : 0];
        }
    }
    mutex_unlock(&v->lock);
    if (err)
        *err = r;
    return f;
}

int hfs_read(struct hfs_file *f, void *buf, uint32_t n)
{
    mutex_lock(&f->v->lock);
    int r = fork_read(f->v, &f->f, f->pos, buf, n);
    if (r > 0)
        f->pos += (uint32_t)r;
    mutex_unlock(&f->v->lock);
    return r;
}

int hfs_seek(struct hfs_file *f, uint64_t pos)
{
    if (pos > f->f.size)
        return E_INVAL;
    f->pos = pos;
    return 0;
}

uint64_t hfs_size(struct hfs_file *f) { return f->f.size; }
void hfs_close(struct hfs_file *f) { kfree(f); }
