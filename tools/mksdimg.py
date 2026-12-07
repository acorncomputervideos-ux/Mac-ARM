#!/usr/bin/env python3
"""Build SD card test images for Ninefold (pure Python, no root, no mtools).

    mksdimg.py out.img [--scheme mbr|gpt|apm] [--size-mb 64] [--label NINEBOOT]

mbr (default): 1 FAT32 "NINEBOOT" | 2 type 0xDA scratch (write-tested by the
               kernel) | 3 type 0xAF with an HFS header named "Macintosh HD"
gpt:           1 Basic data FAT32 | 2 Apple HFS+ (header only)
apm:           Apple Partition Map, as on a classic Mac OS disk:
               1 Apple_partition_map | 2 Apple_HFS "Macintosh HD" (MDB only)
               | 3 Apple_Free

The HFS/HFS+ partitions contain only the volume header needed to test
partition and name detection - they are not complete file systems yet.
QEMU's SD card emulation requires the image size to be a power of two.
"""
import argparse, struct, uuid, zlib

SECTOR = 512

class SparseImage:
    """Writes straight into a sparse file, so multi-GB images cost nothing."""
    def __init__(self, path, total_sectors):
        self.f = open(path, "wb")
        self.f.truncate(total_sectors * SECTOR)
    def write(self, offset, data):
        self.f.seek(offset)
        self.f.write(data)
    def close(self):
        self.f.close()

def put(img, lba, data):
    img.write(lba * SECTOR, bytes(data))

def fat32_format(img, first, count, label):
    rsvd, nfats = 32, 2
    spc = 1 if count < 532480 else 8 if count < 16777216 else 16 if count < 33554432 else 32
    fatsz = -(-(count - rsvd) // ((256 * spc + nfats) // 2))
    clusters = (count - rsvd - nfats * fatsz) // spc
    assert clusters >= 65525, "partition too small for FAT32"
    lab = label.upper().encode("ascii")[:11].ljust(11, b" ")
    bs = bytearray(SECTOR)
    bs[0:3] = b"\xEB\x58\x90"
    bs[3:11] = b"NINEFOLD"
    struct.pack_into("<HBHBHHBHHHII", bs, 11, SECTOR, spc, rsvd, nfats, 0, 0, 0xF8, 0, 63, 255, first, count)
    struct.pack_into("<IHHIHH", bs, 36, fatsz, 0, 0, 2, 1, 6)
    struct.pack_into("<BBBI", bs, 64, 0x80, 0, 0x29, 0x1234ABCD)
    bs[71:82] = lab
    bs[82:90] = b"FAT32   "
    bs[510:512] = b"\x55\xAA"
    fsinfo = bytearray(SECTOR)
    struct.pack_into("<I", fsinfo, 0, 0x41615252)
    struct.pack_into("<III", fsinfo, 484, 0x61417272, clusters - 1, 3)
    struct.pack_into("<I", fsinfo, 508, 0xAA550000)
    for base in (0, 6):                               # primary + backup
        put(img, first + base, bs)
        put(img, first + base + 1, fsinfo)
    fat = bytearray(SECTOR)
    struct.pack_into("<III", fat, 0, 0x0FFFFFF8, 0x0FFFFFFF, 0x0FFFFFFF)   # root = cluster 2
    for f in range(nfats):
        put(img, first + rsvd + f * fatsz, fat)
    root = bytearray(SECTOR)
    root[0:11] = lab
    root[11] = 0x08                                   # ATTR_VOLUME_ID
    put(img, first + rsvd + nfats * fatsz, root)

def hfs_header(img, first, name, plus=False):
    b = bytearray(SECTOR)
    if plus:
        struct.pack_into(">HH", b, 0, 0x482B, 4)      # 'H+' version 4
    else:
        struct.pack_into(">H", b, 0, 0x4244)          # 'BD'
        n = name.encode("mac_roman")[:27]
        b[36] = len(n)
        b[37:37 + len(n)] = n
    put(img, first + 2, b)                            # byte offset 1024

def mbr_entry(boot, ptype, first, count):
    return struct.pack("<B3sB3sII", boot, b"\xFE\xFF\xFF", ptype, b"\xFE\xFF\xFF", first, count)

def build_mbr(img, total, label):
    fat_first, fat_count = 2048, total * 3 // 4 - 2048
    scr_first, scr_count = fat_first + fat_count, 16384      # 8 MB scratch
    hfs_first = scr_first + scr_count
    hfs_count = total - hfs_first
    mbr = bytearray(SECTOR)
    mbr[446:446 + 48] = (mbr_entry(0x80, 0x0C, fat_first, fat_count) +
                         mbr_entry(0, 0xDA, scr_first, scr_count) +
                         mbr_entry(0, 0xAF, hfs_first, hfs_count))
    mbr[510:512] = b"\x55\xAA"
    put(img, 0, mbr)
    fat32_format(img, fat_first, fat_count, label)
    hfs_header(img, hfs_first, "Macintosh HD")

def gpt_entry(type_guid, first, last, name):
    n = name.encode("utf-16-le")[:72].ljust(72, b"\0")
    return type_guid.bytes_le + uuid.uuid4().bytes_le + struct.pack("<QQQ", first, last, 0) + n

def build_gpt(img, total, label):
    basic = uuid.UUID("EBD0A0A2-B9E5-4433-87C0-68B6B72699C7")
    hfsp = uuid.UUID("48465300-0000-11AA-AA11-00306543ECAC")
    fat_first, fat_last = 2048, total * 3 // 4
    hfs_first, hfs_last = fat_last + 1, total - 34
    entries = bytearray(128 * 128)
    entries[0:128] = gpt_entry(basic, fat_first, fat_last, "Ninefold boot")
    entries[128:256] = gpt_entry(hfsp, hfs_first, hfs_last, "Classic")
    ecrc = zlib.crc32(entries)
    def header(cur, backup, ent_lba):
        h = bytearray(92)
        struct.pack_into("<8sIIIIQQQQ16sQIII", h, 0, b"EFI PART", 0x00010000, 92, 0, 0,
                         cur, backup, 34, total - 34, uuid.uuid4().bytes_le, ent_lba, 128, 128, ecrc)
        struct.pack_into("<I", h, 16, zlib.crc32(h))
        return h
    pmbr = bytearray(SECTOR)
    pmbr[446:462] = mbr_entry(0, 0xEE, 1, min(total - 1, 0xFFFFFFFF))
    pmbr[510:512] = b"\x55\xAA"
    put(img, 0, pmbr)
    put(img, 1, header(1, total - 1, 2))
    put(img, 2, entries)
    put(img, total - 33, entries)
    put(img, total - 1, header(total - 1, 1, total - 33))
    fat32_format(img, fat_first, fat_last - fat_first + 1, label)
    hfs_header(img, hfs_first, "", plus=True)

def apm_entry(nmap, first, count, name, ptype):
    b = bytearray(SECTOR)
    struct.pack_into(">HHIII32s32s", b, 0, 0x504D, 0, nmap, first, count,
                     name.encode()[:32], ptype.encode()[:32])
    struct.pack_into(">II", b, 80, 0, count)          # pmLgDataStart, pmDataCnt
    struct.pack_into(">I", b, 88, 0x33)               # pmPartStatus: valid, allocated, R/W
    return b

def build_apm(img, total, label):
    ddr = bytearray(SECTOR)
    struct.pack_into(">HHI", ddr, 0, 0x4552, SECTOR, total)   # 'ER'
    put(img, 0, ddr)
    hfs_first, hfs_count = 64, total * 7 // 8 - 64
    free_first = hfs_first + hfs_count
    put(img, 1, apm_entry(3, 1, 63, "Apple", "Apple_partition_map"))
    put(img, 2, apm_entry(3, hfs_first, hfs_count, "Macintosh HD", "Apple_HFS"))
    put(img, 3, apm_entry(3, free_first, total - free_first, "Extra", "Apple_Free"))
    hfs_header(img, hfs_first, "Macintosh HD")

def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out")
    ap.add_argument("--scheme", choices=("mbr", "gpt", "apm"), default="mbr")
    ap.add_argument("--size-mb", type=int, default=64)
    ap.add_argument("--label", default="NINEBOOT")
    a = ap.parse_args()
    total = a.size_mb * 1024 * 1024 // SECTOR
    img = SparseImage(a.out, total)
    {"mbr": build_mbr, "gpt": build_gpt, "apm": build_apm}[a.scheme](img, total, a.label)
    img.close()
    print(f"{a.out}: {a.size_mb} MB, {a.scheme.upper()}")

if __name__ == "__main__":
    main()
