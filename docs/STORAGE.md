# Storage (milestone 3)

## SD host controller
`src/drivers/sdhci.c` drives SDHCI-compatible hosts, written from the public
*SD Physical Layer* and *SD Host Controller* simplified specifications.

| SoC | Controller | Address |
|---|---|---|
| BCM2711 (Pi 400) | EMMC2, wired to the SD slot | `0xFE340000` |
| BCM2837 (QEMU raspi3b) | Arasan EMMC, GPIO 48–53 → ALT3 | `0x3F300000` |

Card bring-up: host reset → 400 kHz → CMD0 → CMD8 (v2 check) → ACMD41
(HCS, wait until ready) → CMD2 (CID) → CMD3 (RCA) → CMD9 (CSD, capacity) →
CMD7 (select) → 25 MHz → ACMD6 (4-bit bus) → CMD16.

Data moves by **PIO with polling**: CMD17/18 read, CMD24/25 write, auto-CMD12,
at most 256 blocks (128 KiB) per command. Supported: SDSC (byte addressing,
CSD v1) and SDHC/SDXC (block addressing, CSD v2). Since 2.3 a card that says
it can (CMD6) is run at 50 MHz; if its first blocks don't read the same as
before, or a read fails later, it goes back to 25 MHz by itself. Still to come: ADMA2 DMA, interrupt-driven completion, and
UHS-I 1.8 V modes.

Only 32-bit register accesses are used, because BCM283x hosts don't handle
8- and 16-bit writes reliably.

## Block layer
* `struct blockdev` with a registry. Partitions are block devices that
  point at their disk.
* Each disk has a **mutex**, a sleeping lock, so other threads and cores
  keep running during slow I/O.
* **Block cache** (2.3): 2 MB in lines of eight blocks, four to a set,
  write-through. Single-block reads go through it and bring their seven
  neighbours along; larger reads go straight to the device.

## Partition maps
`src/kernel/partition.c` (host-tested by `make test`):

| Scheme | Where it comes from |
|---|---|
| MBR | PC-style; what `diskutil eraseDisk ... MBRFormat` writes |
| GPT | UEFI; type GUIDs for basic data, Apple HFS+, Linux, EFI |
| **Apple Partition Map** | classic Mac OS disks (*Inside Macintosh: Devices*) |

Volume names: FAT12/16/32 boot sector label, HFS Master Directory Block
`drVN`. HFS+ and HFS-wrapped HFS+ are detected, but their names live in the
catalog B-tree and wait for the HFS+ driver.

## A disk that fills its card (0.995)

The image that is given out is 560 MB, whatever the size of the card it is
written to. The first time Ninefold starts from it, `card_grow`
(`src/kernel/cardgrow.c`) makes its FAT32 volume take up the rest, before
anything is mounted:

- `tools/mksdimg.py --grows-to-gb 132` lays the card out for this: the volume
  comes last, its file allocation tables are already long enough for a 128 GB
  card, and its sector 8 says `NINEFOLD GROWS`. On a larger card the volume
  stops at about 132 GB.
- Nothing is moved. Four places are changed: the partition map, the copy of
  the boot sector, FSInfo and last the boot sector, which alone decides the
  size. If the power goes at any moment there is a good volume of the old
  size or the new, and the next start finishes the work.
- A volume without the mark, or with another partition after it, is never
  touched. **So a card made with 0.994 or before stays as it is** when only
  its files are replaced: write the new image to it to have all its room
  (which erases it: copy what you want to keep first).
- `tests/host/test_cardgrow.c` cuts the power after every write in turn, and
  `fsck.fat` looks at the result. In QEMU a 2 GB card grew from 0.5 to 1.9 GB.
  Not yet tried on a real Pi.

## Large files (0.995)

`fat_reserve` gives a file all its room at once and keeps a map of where it
lies, so that any place in it is found at once and writing changes no tables;
`vfs_open_random` and `vfs_write` are the way to it, and programs use
`NFStore...` ([NATIVE.md](NATIVE.md#large-files-piece-by-piece-0995)). While
such a file is open it can be moved but not deleted.

## Write safety
Partition devices are read-only by default. The storage self-test writes
only to an MBR partition of type `0xDA` ("non-FS data"), which only our test
images contain. From milestone 4, a FAT32 volume becomes writable only if
it contains `ninefold/allow-writes` (see [FILESYSTEM.md](FILESYSTEM.md)).
Without that file, **an ordinary SD card is never written.**

## Testing
```sh
make test                         # partition parser vs MBR/GPT/APM images
make run                          # QEMU with build/sd.img (MBR test image)
make sdimage SCHEME=apm && make run   # classic Mac partition map
python3 tools/mksdimg.py big.img --size-mb 4096   # SDHC path (sparse file)
```

What the QEMU runs check:
* SDSC (64 MB and 2 GB images) and SDHC (4 GB) identification and capacity.
* Partition tables, single-block, multi-block and cached reads agree.
* The scratch write lands on exactly the blocks requested. This was checked
  from the host side after QEMU exits.
