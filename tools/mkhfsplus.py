#!/usr/bin/env python3
"""Build an HFS Plus (or HFSX) volume image (original code).

    mkhfsplus.py OUT.img [--name NAME] [--size MB] [--hfsx] [DIR]

Copies DIR (data forks only) into a new, unjournaled volume. Written from
Apple Technical Note TN1150 ("HFS Plus Volume Format"); no Apple code.
The test suite also uses it as a module (build()) for images with
resource forks, fragmented files and large folders, and checks every
image with Apple's fsck.hfsplus.

Catalog order: HFS Plus compares names with a Unicode case-folding table
that this tool does not reproduce. On HFS Plus volumes it therefore only
accepts names made of ASCII characters and combining marks (names are
stored decomposed, so "Cafe\\u0301" is fine), where that folding is plain
ASCII lower-casing. HFSX volumes compare names as binary, so any name
works there.
"""
import os, struct, sys, unicodedata

SIG_PLUS, SIG_HFSX = 0x482B, 0x4858
EPOCH_DATE = 0xD5A1A3C0           # an arbitrary fixed date (2017), seconds since 1904
ROOT_PARENT, ROOT, EXTENTS_ID, CATALOG_ID, ALLOC_ID, STARTUP_ID, ATTR_ID = 1, 2, 3, 4, 6, 7, 8
FIRST_USER_ID = 16


class Entry:
    """A file or folder. path: '/'-separated, relative to the root."""
    def __init__(self, path, data=None, rsrc=b"", ftype=b"\0\0\0\0", creator=b"\0\0\0\0",
                 folder=False, fragments=1, loc=(0, 0)):
        self.path, self.data, self.rsrc, self.loc = path, data or b"", rsrc, loc
        self.ftype, self.creator, self.folder, self.fragments = ftype, creator, folder, fragments


def units(name):
    s = unicodedata.normalize("NFD", name).replace(":", "/")    # ':' shows a '/' in the name
    b = s.encode("utf-16-be")
    return [struct.unpack(">H", b[i:i + 2])[0] for i in range(0, len(b), 2)]


def fold_key(u, hfsx):
    if hfsx:
        return tuple(u)
    for c in u:
        if not (c < 0x80 or 0x300 <= c < 0x370):
            raise ValueError("HFS Plus names here must be ASCII (and combining marks); use --hfsx")
    return tuple(c + 32 if 0x41 <= c <= 0x5A else c for c in u)


def cat_key(parent, u):
    return struct.pack(">HIH", 6 + 2 * len(u), parent, len(u)) + b"".join(struct.pack(">H", c) for c in u)


def ext_key(file_id, fork, start):
    return struct.pack(">HBxII", 10, fork, file_id, start)


def fork_data(size, extents, bsize):
    total = sum(c for _, c in extents)
    first = list(extents[:8]) + [(0, 0)] * (8 - min(8, len(extents)))
    return struct.pack(">QII", size, bsize, total) + b"".join(struct.pack(">II", s, c) for s, c in first)


def pack_nodes(records, node_size, kind, height):
    """records: [(key+data bytes)] -> list of (node records)."""
    nodes, cur, used = [], [], 14 + 2
    for r in records:
        need = len(r) + 2
        if cur and used + need > node_size:
            nodes.append(cur)
            cur, used = [], 14 + 2
        if 14 + 2 + need > node_size:
            raise ValueError("record too large for the node size")
        cur.append(r)
        used += need
    if cur:
        nodes.append(cur)
    return nodes


def node_bytes(node_size, kind, height, recs, flink=0, blink=0):
    b = bytearray(node_size)
    struct.pack_into(">IIbBHH", b, 0, flink, blink, kind, height, len(recs), 0)
    off = 14
    offs = []
    for r in recs:
        offs.append(off)
        b[off:off + len(r)] = r
        off += len(r)
    offs.append(off)                                   # free space
    for i, o in enumerate(offs):
        struct.pack_into(">H", b, node_size - 2 * (i + 1), o)
    return bytes(b)


def build_btree(sorted_recs, node_size, max_key, variable_index, attributes, compare_type):
    """sorted_recs: [(key_bytes, data_bytes)] -> (tree bytes, nodes in use)."""
    leaves = pack_nodes([k + d for k, d in sorted_recs], node_size, -1, 1)
    levels = []                                   # [[(first key, node number)]]
    nodes = {}                                    # number -> bytes
    next_no = 1
    # leaves
    firsts = []
    i = 0
    leaf_nos = list(range(next_no, next_no + len(leaves)))
    next_no += len(leaves)
    for n, recs in enumerate(leaves):
        no = leaf_nos[n]
        nodes[no] = node_bytes(node_size, -1, 1, recs,
                               flink=leaf_nos[n + 1] if n + 1 < len(leaves) else 0,
                               blink=leaf_nos[n - 1] if n else 0)
    # first key of each leaf
    pos = 0
    for recs in leaves:
        firsts.append(sorted_recs[pos][0])
        pos += len(recs)
    children = list(zip(firsts, leaf_nos))
    height = 1
    depth = 1 if leaves else 0
    while len(children) > 1:
        height += 1
        recs = []
        for key, no in children:
            if not variable_index:
                kl = struct.unpack(">H", key[:2])[0]
                key = struct.pack(">H", max_key) + key[2:] + bytes(max_key - kl)
            recs.append(key + struct.pack(">I", no))
        packed = pack_nodes(recs, node_size, 0, height)
        nos = list(range(next_no, next_no + len(packed)))
        next_no += len(packed)
        new_children = []
        for n, rs in enumerate(packed):
            nodes[nos[n]] = node_bytes(node_size, 0, height, rs,
                                       flink=nos[n + 1] if n + 1 < len(packed) else 0,
                                       blink=nos[n - 1] if n else 0)
            new_children.append((children[sum(len(p) for p in packed[:n])][0], nos[n]))
        children = new_children
        depth = height
    root = children[0][1] if children else 0
    total = next_no
    # header node: header record, user data record, map record
    hdr = struct.pack(">HIIIIHHII", depth, root, len(sorted_recs),
                      leaf_nos[0] if leaves else 0, leaf_nos[-1] if leaves else 0,
                      node_size, max_key, total, 0)
    hdr += struct.pack(">HIBBI", 0, node_size, 0, compare_type, attributes) + bytes(64)
    assert len(hdr) == 106
    mapbits = bytearray(node_size - 256)
    for n in range(total):
        mapbits[n // 8] |= 0x80 >> (n % 8)
    nodes[0] = node_bytes(node_size, 1, 0, [hdr, bytes(128), bytes(mapbits)])
    return b"".join(nodes[n] for n in range(total)), total


def build(out, name, entries, size_mb=8, hfsx=False, bsize=4096, cat_node=4096, ext_node=4096):
    total_blocks = size_mb * 1024 * 1024 // bsize
    used = bytearray(total_blocks)                # 1 = allocated
    img = bytearray(total_blocks * bsize)
    used[0] = 1                                   # boot blocks + volume header
    used[total_blocks - 1] = 1                    # alternate volume header
    nxt = [1]

    def alloc(nblocks, pieces=1):
        """-> list of (start, count) extents; pieces > 1 leaves a free gap between them."""
        if nblocks == 0:
            return []
        exts = []
        sizes = [nblocks // pieces + (1 if i < nblocks % pieces else 0) for i in range(pieces)]
        for s in sizes:
            if not s:
                continue
            start = nxt[0]
            if start + s >= total_blocks - 1:
                raise ValueError("volume full")
            for b in range(start, start + s):
                used[b] = 1
            exts.append((start, s))
            nxt[0] = start + s + (1 if pieces > 1 else 0)
        return exts

    def write(exts, data):
        pos = 0
        for s, c in exts:
            chunk = data[pos:pos + c * bsize]
            img[s * bsize:s * bsize + len(chunk)] = chunk
            pos += c * bsize

    # ---- catalog contents ----
    folders = {"": ROOT}
    ids = FIRST_USER_ID
    cat, ext_recs = [], []
    valence = {ROOT: 0}
    nfiles = nfolders = 0
    allfolders = sorted({e.path for e in entries if e.folder} |
                        {"/".join(e.path.split("/")[:i]) for e in entries for i in range(1, e.path.count("/") + 1)})
    plan = [(p, None) for p in allfolders] + [(e.path, e) for e in entries if not e.folder]
    finfo_all = {}
    for path, e in plan:
        parent_path, _, leaf = path.rpartition("/")
        parent = folders[parent_path]
        u = units(leaf)
        cid = ids
        ids += 1
        valence[parent] += 1
        key = cat_key(parent, u)
        if e is None:
            folders[path] = cid
            valence[cid] = 0
            nfolders += 1
            cat.append([(parent, fold_key(u, hfsx)), key, ("folder", cid)])
            cat.append([(cid, ()), cat_key(cid, []), struct.pack(">hHIH", 3, 0, parent, len(u)) +
                        b"".join(struct.pack(">H", c) for c in u)])
        else:
            nfiles += 1
            forks = []
            for fork_type, data in ((0, e.data), (0xFF, e.rsrc)):
                nb = (len(data) + bsize - 1) // bsize
                exts = alloc(nb, e.fragments if nb >= e.fragments else 1)
                write(exts, data)
                forks.append(fork_data(len(data), exts, bsize))
                start = sum(c for _, c in exts[:8])
                for i in range(8, len(exts), 8):
                    group = exts[i:i + 8]
                    ext_recs.append(((cid, fork_type, start), ext_key(cid, fork_type, start),
                                     b"".join(struct.pack(">II", s, c) for s, c in group) +
                                     bytes(8 * (8 - len(group)))))
                    start += sum(c for _, c in group)
            finfo = e.ftype + e.creator + struct.pack(">Hhh", 0, *e.loc) + bytes(2)
            rec = struct.pack(">hHII5I", 2, 0x0002, 0, cid, EPOCH_DATE, EPOCH_DATE, EPOCH_DATE, EPOCH_DATE, 0)
            rec += bytes(16) + finfo + bytes(16) + struct.pack(">II", 0, 0) + forks[0] + forks[1]
            assert len(rec) == 248
            cat.append([(parent, fold_key(u, hfsx)), key, rec])
            cat.append([(cid, ()), cat_key(cid, []), struct.pack(">hHIH", 4, 0, parent, len(u)) +
                        b"".join(struct.pack(">H", c) for c in u)])
    # root folder and its thread
    vu = units(name)
    cat.append([(ROOT_PARENT, fold_key(vu, hfsx)), cat_key(ROOT_PARENT, vu), ("folder", ROOT)])
    cat.append([(ROOT, ()), cat_key(ROOT, []), struct.pack(">hHIH", 3, 0, ROOT_PARENT, len(vu)) +
                b"".join(struct.pack(">H", c) for c in vu)])

    def folder_rec(cid):
        return struct.pack(">hHII5I", 1, 0, valence[cid], cid, EPOCH_DATE, EPOCH_DATE, EPOCH_DATE,
                           EPOCH_DATE, 0) + bytes(48) + struct.pack(">II", 0, 0)

    recs = []
    for sortkey, key, data in sorted(cat, key=lambda r: r[0]):
        if isinstance(data, tuple):
            data = folder_rec(data[1])
        recs.append((key, data))
    ext_sorted = [(k, d) for _, k, d in sorted(ext_recs, key=lambda r: r[0])]

    # ---- B-trees, allocation file ----
    cat_tree, cat_nodes = build_btree(recs, cat_node, 516, True, 2 | 4, 0xBC if hfsx else 0)
    ext_tree, ext_nodes = build_btree(ext_sorted, ext_node, 10, False, 2, 0)
    ext_ext = alloc((len(ext_tree) + bsize - 1) // bsize)
    write(ext_ext, ext_tree)
    cat_ext = alloc((len(cat_tree) + bsize - 1) // bsize)
    write(cat_ext, cat_tree)
    bitmap_bytes = (total_blocks + 7) // 8
    alloc_blocks = (bitmap_bytes + bsize - 1) // bsize
    alloc_ext = alloc(alloc_blocks)
    bitmap = bytearray(alloc_blocks * bsize)
    for b in range(total_blocks):
        if used[b]:
            bitmap[b // 8] |= 0x80 >> (b % 8)
    write(alloc_ext, bytes(bitmap))
    free = total_blocks - sum(used)

    # ---- volume header ----
    vh = struct.pack(">HH17IQ", SIG_HFSX if hfsx else SIG_PLUS, 5 if hfsx else 4,
                     0x100, 0x31302E30, 0, EPOCH_DATE, EPOCH_DATE, 0, EPOCH_DATE, nfiles, nfolders,
                     bsize, total_blocks, free, nxt[0], bsize, bsize, ids, 1, 1)
    vh += bytes(32)                                       # Finder info
    vh += fork_data(alloc_blocks * bsize, alloc_ext, bsize)
    vh += fork_data(len(ext_tree), ext_ext, bsize)
    vh += fork_data(len(cat_tree), cat_ext, bsize)
    vh += bytes(80) + bytes(80)                           # attributes file, startup file
    assert len(vh) == 512
    img[1024:1024 + 512] = vh
    img[len(img) - 1024:len(img) - 512] = vh
    with open(out, "wb") as f:
        f.write(img)
    return {"files": nfiles, "folders": nfolders, "catalog_nodes": cat_nodes, "extents_nodes": ext_nodes}


def main(argv):
    import argparse
    ap = argparse.ArgumentParser(description="Build an HFS Plus volume image.")
    ap.add_argument("out")
    ap.add_argument("dir", nargs="?")
    ap.add_argument("--name", default="Untitled")
    ap.add_argument("--size", type=int, default=16, help="MB")
    ap.add_argument("--hfsx", action="store_true")
    a = ap.parse_args(argv)
    entries = []
    if a.dir:
        for root, dirs, files in os.walk(a.dir):
            rel = os.path.relpath(root, a.dir)
            rel = "" if rel == "." else rel.replace(os.sep, "/")
            for d in dirs:
                entries.append(Entry((rel + "/" if rel else "") + d, folder=True))
            for f in files:
                with open(os.path.join(root, f), "rb") as fh:
                    entries.append(Entry((rel + "/" if rel else "") + f, fh.read()))
    print(build(a.out, a.name, entries, a.size, a.hfsx))


if __name__ == "__main__":
    main(sys.argv[1:])
