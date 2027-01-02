<p align="center"><img src="art/brand/Ninefold_OS_Logo_transparent_1024px.png" alt="Ninefold OS" width="420"></p>

# Ninefold, an operating system for the Raspberry Pi 400

A whole desktop computer in the spirit of Mac OS 9, written from nothing for the
Raspberry Pi 400. It starts straight from the SD card, in C and a little
assembler, with no Linux underneath; and it is not SheepShaver.

## What is new in 2.2

* **The Fleapit**, a little cinema: films from a USB stick, on the whole screen, with
  curtains, subtitles, and your place kept ([docs/FLEAPIT.md](docs/FLEAPIT.md)).
* **Widgets** on the desktop: your diary, what is playing, notes, and how hungry Edwin
  says he is ([docs/DESKTOP.md](docs/DESKTOP.md)).

## What was new in 2.1

* **Ninefold Navigator 4.0**, the web browser: a JavaScript engine of its own, pages
  that look right, older secure sites, a Reader for articles, private tabs, a list of
  downloads, and it picks up where you left off ([docs/BROWSER.md](docs/BROWSER.md)).
* **WebP and SVG pictures** in every program that shows pictures.

## What was new in 2.0

* **A new look**, Porcelain by day and Nocturne by night, changing over at sunset
  by itself. Every theme there was is still there ([docs/APPEARANCE.md](docs/APPEARANCE.md)).
* **Changing programs**: hold Command (the raspberry key) or Alt and tap Tab.
* **Find Anything**: press Command-Space and type a few letters, for a program, a
  file, a song, a setting or a letter ([docs/DESKTOP.md](docs/DESKTOP.md)).
* **Over the Fence**: the other Ninefolds on your network are houses in a street.
  Talk, hand files over, and play tennis, a fight, a race or chess, each on your own
  computer ([docs/FENCE.md](docs/FENCE.md)).
* **Pocket Post**: point your phone's camera at a square on the screen, and photos,
  files and words go both ways, with nothing to install on the phone
  ([docs/POCKETPOST.md](docs/POCKETPOST.md)).
* **The Games Room**: every game on one big shelf, worked with a controller, with
  trophies and best scores ([docs/GAMESROOM.md](docs/GAMESROOM.md)).
* **Rescue**: if Ninefold won't start properly, go back a version or to any day that
  Safety Net kept ([docs/RESCUE.md](docs/RESCUE.md)).

## What is in it

* **The desktop**: a Finder with icons, labels, drawers, Undo and a Bin; settings,
  themes, desktop pictures that follow the day, screen savers, a clock with the
  weather; a login, hourly backups and updates over the internet. And Edwin, a black
  cat, who has opinions.
* **Programs**: a web browser, mail, a word processor, a spreadsheet, paint, photographs,
  music, films, internet radio and podcasts, news, a calendar, chat, file sharing, printing on
  paper, and Tinker for making your own programs on the computer itself.
* **Games**: two dozen, from murder mysteries and a football manager to a 3D platform
  adventure. Most come from **Corner Shop**, the shelf on the desktop ([docs/SHOP.md](docs/SHOP.md)).
* **Old Mac programs**: 68k and PowerPC programs, translated as they run, if they keep to
  the parts of the Mac Ninefold has ([docs/COMPAT.md](docs/COMPAT.md) says which were tried).
* **Underneath**: its own kernel on four processors, file systems, USB, Wi-Fi, Ethernet,
  Bluetooth sound, TLS, a driver for the 3D chip, and a clean-room Mac Toolbox.

Each has a page in [docs](docs). [docs/HISTORY.md](docs/HISTORY.md) tells how it came
about, version by version, with what was tried on real hardware and what only in an
emulator.

**This is not Apple's Mac OS 9.** Apple has not released classic Mac OS
source code. Ninefold is a clean-room reimplementation based on public
documentation (*Inside Macintosh*, Apple Technical Notes). It contains no
Apple code, ROMs or artwork. See [docs/FEASIBILITY.md](docs/FEASIBILITY.md).

## Quick start (macOS)

```sh
brew install llvm lld qemu
make            # -> build/kernel8.img
make run        # boot in QEMU with a test SD image (raspi4b on QEMU >= 9.0, else raspi3b)
make test       # host unit tests (needs: brew install dtc; mtools, dosfstools, hfsutils, unar optional)
                # the 68k interpreter's reference check also wants Unicorn: see docs/M68K.md
                # Hello 68k is built only if your clang can target m68k
                # (clang --print-targets | grep m68k); otherwise it is skipped: see docs/MAC68K.md
make test-usb   # USB stack (xHCI, hub, keyboard, mouse, hot-plug) on QEMU virt
make send PORT=/dev/cu.usbserial-XXXX   # load a build onto a real Pi over serial
```

Real hardware: [docs/HARDWARE-SETUP.md](docs/HARDWARE-SETUP.md). Since 0.68.1
Ninefold saves its start-up log to `ninefold/log.txt` on the card, for
machines with no serial cable.

![Milestone 7c in QEMU: a Finder window with icons from application bundles](docs/media/ninefold-m7c-icons.png)

## Layout

```
boot/config.txt            firmware configuration copied to the SD card
src/arch/aarch64/          start.S (boot + secondary cores), vectors.S (IRQ entry),
                           switch.S (thread switch), cache.S, link.ld
src/drivers/               board detection, PL011 UART, mailbox, framebuffer, timer,
                           interrupt controllers (GIC-400, BCM2836 local), SD host (SDHCI),
                           BCM2711 PCIe, xHCI USB host controller
src/kernel/                kernel_main, MMU, memory map/DTB, page allocator, heap,
                           spinlocks, mutexes, scheduler/threads, SMP bring-up, event queue,
                           block devices + cache, partition maps, storage thread,
                           FAT32 driver, HFS/HFS Plus reader, volumes and disk images (vfs),
                           AppleDouble/MacBinary (macfile), native application loader (elfload),
                           Mac Roman text, settings, serial kernel loader,
                           DMA pool, USB core + hubs, HID keyboard/mouse, USB thread,
                           self-tests, kprintf, exception/panic reporting
src/gfx/                   2D renderer (seed of QuickDraw), 7x13 bitmap font, BMP and JPEG decoders
src/toolbox/               Toolbox (clean-room Mac APIs): guest memory, Memory Manager,
                           Resource Manager, Font Manager, QuickDraw, Event Manager,
                           Window Manager, Menu Manager, Control Manager, TextEdit,
                           Dialog Manager and alerts, icons and bundles, desktop database,
                           File Manager, Standard File, Process Manager, built-in ROM resources
src/ui/                    desktop shell, file browser + viewers, Desktop Settings,
                           CPU Monitor, parallel demo, QuickDraw demo, original artwork;
                           uidraw: the shell's drawing kit on QuickDraw;
                           iconpos: where the user put icons (ninefold/positions.txt)
sdk/                       building native applications: headers, start-up, call stubs, app.mk
apps/                      sample native applications: Sketch, Notes (original)
src/m68k/                  68000/68020/68040 interpreter, with a 68881/68882 FPU (fpu.inc), and its translator (jit.c)
src/mac68k/                68k applications: A-trap dispatcher, Segment Loader, low memory
src/ppc/                   the PowerPC interpreter, translator (JIT) and PEF loader (original code, see docs/PPC.md)
src/sane/                  SANE: floating point for 68k applications (clean-room, see docs/SANE.md)
sdk68k/                    building 68k applications with clang: Mac.h, crt0, libc, app68k.mk
apps68k/                   sample 68k applications: Hello 68k, Jotter; retro68/: Almanac,
                           Swatches, Interest, Plotter (original, built with Retro68)
tools/traps68k.py          the A-trap table: dispatcher tables (traps_gen.inc), SDK Traps.h + glue
tools/mksaneconsts.py      SANE's constants (bits of pi/2, ln 2, 2/pi), computed exactly
tools/link68k.py           links 68k objects into 'CODE' resources and a ._ resource fork
tools/pefinfo.py           lists a PEF fragment's sections and imports, and what Ninefold lacks
tools/ppc_oracle.py        reference results for the PowerPC interpreter, with Unicorn (see docs/PPC.md)
tools/m68kfix.py           works around a clang m68k code generation bug (see docs/MAC68K.md)
tools/m68kspill.py         works around two more, in clang's m68k assembly
tools/mkapp.py             packages a native application (program + ._ resource fork)
tools/nfapi.py             the native application call list (src/toolbox/nfapi.h)
tools/mkfont.py            PCF/BDF -> C font converter (built-in fallback font)
tools/makebdf.py           outline/PCF fonts -> BDF bitmaps (run once, needs Pillow)
tools/mkrom.py             builds the built-in resources ('MENU', 'MBAR', 'WIND', icons) linked into the kernel
tools/icons.py             Ninefold's icons (original artwork) and icon family encoding
tools/bootart.py           the start-up screen's artwork and icon row, and the menu bar/About icon
tools/browserart.py        the browser's pictures (art/browser)
tools/busyart.py           the hourglass pointer (src/ui/busy_art.h)
tools/logo.py              the earlier folded-strip logo (no longer used)
tools/mksystem.py          builds System.rsrc ('FOND'/'NFNT' fonts) for the SD card
tools/rsrc.py              resource fork reader/writer
tools/mkupdate.py          files for Software Update
tools/mksdimg.py           test SD images (MBR/GPT/Apple Partition Map, FAT32 with files)
tools/mkhfsplus.py         HFS Plus / HFSX volume images from a folder (for tests)
tools/macfile.py           AppleDouble, MacBinary and DiskCopy 4.2 writers
tools/sendkernel.py        serial kernel loader client + console (no pyserial needed)
third_party/fonts/         X11 misc-fixed (public domain), bitmaps from Inter (OFL 1.1)
tests/                     host unit tests and test data; usb-virt/ runs the USB stack
                           on QEMU virt
docs/                      feasibility, architecture, roadmap, memory, kernel, storage,
                           file system, USB, Toolbox, native applications, hardware setup
```

## Licence

Original code: MIT (see `LICENSE`). Third-party material is listed in
`third_party/`. Raspberry Pi firmware is downloaded separately and is
covered by Broadcom's licence. It is not part of this repository.
