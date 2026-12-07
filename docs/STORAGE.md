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
at most 64 blocks (32 KiB) per command. Supported: SDSC (byte addressing,
CSD v1) and SDHC/SDXC (block addressing, CSD v2). Still to come:
high-speed 50 MHz (CMD6), ADMA2 DMA, interrupt-driven completion, and
UHS-I 1.8 V modes.

Only 32-bit register accesses are used, because BCM283x hosts don't handle
8- and 16-bit writes reliably.

## Block layer
* `struct blockdev` with a registry. Partitions are block devices that
  point at their disk.
* Each disk has a **mutex**, a sleeping lock, so other threads and cores
  keep running during slow I/O.
* **Block cache**: 256 × 512-byte LRU, write-through. Single-block reads
  go through it; larger reads go straight to the device.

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
