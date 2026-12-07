# Files, settings and the serial loader (milestone 4)

## FAT32 driver
`src/kernel/fat.c` is a clean-room FAT32 implementation written from the
published on-disk format: boot sector/BPB, FSInfo, the FAT, 32-byte
directory entries and VFAT long file names.

| | |
|---|---|
| Reads | files, folders, long names (UTF-16 → UTF-8), 8.3 aliases, NT lower-case flags, volume label |
| Writes | create, overwrite, append, truncate, new folder, delete (files and empty folders) |
| Names | case-insensitive lookup; new names get LFN entries plus a unique `NAME~N.EXT` alias |
| Metadata | both FAT copies updated; FSInfo free count and next-free hint kept current |
| Limits | 512-byte sectors only (every SD card); no FAT12/16 or exFAT yet; file timestamps are the kernel's build time until there is a clock |

Metadata goes through the write-through block cache. Whole sectors of file
data go straight to the card in multi-block transfers. Each call takes the
volume's mutex. Directory entries are written as each call finishes, so
pulling the card loses at most the call in progress.

**Tested on the host** (`make test`, `tests/host/test_fat.c`): the driver
reads an image made by `tools/mksdimg.py --sample`, then writes, appends,
truncates, creates long-named files and folders, fills a folder past one
cluster and deletes. `fsck.fat -n` and mtools then check the result. The
same test also passes on a volume made by `mkfs.fat` and filled by
`mcopy`, so both directions agree with other systems.

## Volumes and paths (`src/kernel/vfs.c`)
Every FAT32 partition on the card is mounted under its volume name:

```
/NINEBOOT/ninefold/settings.txt
/boot/ninefold/settings.txt          "/boot" = the first FAT32 volume
```

## Write safety
A volume is **read-only** unless its root contains the file
`ninefold/allow-writes` (any content). On a card you don't want this
experimental kernel to touch, just don't create that file. Ninefold will
read it and never write it. `mksdimg.py --sample` creates the file in test
images. On a real card:

```sh
mkdir -p /Volumes/NINEBOOT/ninefold
echo yes > /Volumes/NINEBOOT/ninefold/allow-writes
```

## System resources
`/boot/ninefold/System.rsrc` holds the fonts (and, later, menus, dialogs
and other system resources). `make install` copies it; see
[TOOLBOX.md](TOOLBOX.md). Without it the desktop keeps the built-in font.

## Settings and desktop picture
`/boot/ninefold/settings.txt` holds `key = value` lines; `#` starts a
comment. Comments and unknown keys are kept when Ninefold saves the file.

| Key | Value |
|---|---|
| `desktop.color` | `RRGGBB` hex, e.g. `6670b4` |
| `desktop.picture` | path relative to `/boot` (`ninefold/desktop.bmp`) or full (`/VOL/x.bmp`) |
| `desktop.picture.mode` | `tile`, `center` or `none` |

Pictures are uncompressed **BMP** files: 1, 4, 8, 24 or 32 bits per pixel,
up to 4096×4096. On a Mac, Preview's *Export...* won't write BMP, but
`sips -s format bmp in.png --out out.bmp` will.

## In the desktop
* **Click the SD card icon** to open the volume as a list: name, size,
  kind, date. Click a folder to open it, `..` to go back, a text file to
  read it (click the lower or upper half to page), a `.bmp` to view it.
  The picture viewer has a *Use as Desktop Picture* button.
* **File ▸ New Folder** creates "untitled folder" in the open folder.
  **File ▸ Get Info** shows the card and volume details.
* **System menu ▸ Desktop Settings...** has colour swatches and the
  picture mode, with a live preview. Changes save to `settings.txt` straight
  away; if the volume is read-only it says so in red.

![File browser](media/ninefold-m4-files.png)
![Picture viewer](media/ninefold-m4-viewer.png)
![Desktop Settings with a centred picture](media/ninefold-m4-settings.png)

## Serial kernel loader
Every boot prints `NINEFOLD-LOADER-READY` on the serial port and listens
for one second. `tools/sendkernel.py` answers with a new kernel, which
replaces the running one **for that boot only** (the SD card is not
touched). The tool then stays on as a serial console, and your keys drive
the desktop. Quit with Ctrl-].

```sh
make send PORT=/dev/cu.usbserial-XXXX          # then reset/power on the Pi
make send PORT=/dev/cu.usbserial-XXXX BAUD=921600   # faster, if your adapter can
```

At 115200 baud a 100 KB kernel takes about 9 s; at 921600, about 1 s.

Protocol (little-endian): host sends `"NFLD"` + size + CRC-32 + baud (0 =
keep 115200). The Pi replies `OK`, receives the image into RAM at 256 MB
and checks the CRC. It then replies `GO` and jumps to a small
position-independent stub (`src/arch/aarch64/chainload.S`). The stub
copies the image to 0x80000 and enters it with the original DTB pointer.
On any error the Pi replies `ERR ...` and boots normally.

`make LOADER_WAIT_MS=0` builds a kernel without the wait. Run `make clean`
first when changing it.

**Tested in QEMU** over a TCP serial port: a chainloaded kernel boots to
the desktop with all four cores; a corrupted transfer is refused with
`ERR crc` and the boot continues.

## Not yet
Fonts from the SD card are deferred to the Font Manager (milestone 6),
because a font format and the Toolbox text APIs belong together. HFS/HFS+,
exFAT, renaming, drag-and-drop and multiple windows are also still to come.
