# Ninefold — a Mac OS 9-style operating system for the Raspberry Pi 400

An open-source, **ARM-native, bare-metal** operating environment modelled on
Mac OS 9: Platinum desktop, Toolbox-compatible APIs and, eventually, classic
PowerPC and 68k applications through CPU translation. It boots straight from
the SD card. There is no Linux underneath, and it is not SheepShaver.

> **Status: milestone 5.** It boots on the Pi 400's Cortex-A72, turns on the
> MMU and caches, manages all RAM, takes interrupts (GIC-400), runs kernel
> threads on all four cores with preemptive scheduling, reads the SD card
> (including Apple Partition Map disks), and reads and writes FAT32 with
> long file names. It draws a Platinum-style desktop at 1024×768 with
> pull-down menus, a file browser with text and picture viewers, a Desktop
> Settings panel that saves to the card, a CPU Monitor and a parallel
> fractal demo. New builds can be sent over serial, with no SD card swapping.
> Milestone 5 adds a USB stack (xHCI, hubs, HID keyboard and mouse) that
> passes automated tests in QEMU; the Pi 4 / Pi 400 PCIe and VL805 bring-up
> is written but not yet tested on real hardware ([docs/USB.md](docs/USB.md)).
> The serial console still works as an input. It cannot run Mac applications yet.
> See [docs/ROADMAP.md](docs/ROADMAP.md).

**This is not Apple's Mac OS 9.** Apple has not released classic Mac OS
source code. Ninefold is a clean-room reimplementation based on public
documentation (*Inside Macintosh*, Apple Technical Notes). It contains no
Apple code, ROMs or artwork. See [docs/FEASIBILITY.md](docs/FEASIBILITY.md).

## Quick start (macOS)

```sh
brew install llvm lld qemu
make            # -> build/kernel8.img
make run        # boot in QEMU with a test SD image (raspi4b on QEMU >= 9.0, else raspi3b)
make test       # host unit tests (needs: brew install dtc; mtools + dosfstools optional)
make test-usb   # USB stack (xHCI, hub, keyboard, mouse, hot-plug) on QEMU virt
make send PORT=/dev/cu.usbserial-XXXX   # load a build onto a real Pi over serial
```

Real hardware: [docs/HARDWARE-SETUP.md](docs/HARDWARE-SETUP.md).

![Milestone 4 in QEMU: the SD card in the file browser](docs/media/ninefold-m4-files.png)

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
                           FAT32 driver, volumes (vfs), settings, serial kernel loader,
                           DMA pool, USB core + hubs, HID keyboard/mouse, USB thread,
                           self-tests, kprintf, exception/panic reporting
src/gfx/                   2D renderer (seed of QuickDraw), 7x13 bitmap font, BMP decoder
src/ui/                    desktop shell, file browser + viewers, Desktop Settings,
                           CPU Monitor, parallel demo, original artwork
tools/mkfont.py            PCF/BDF -> C font converter
tools/mksdimg.py           test SD images (MBR/GPT/Apple Partition Map, FAT32 with files)
tools/sendkernel.py        serial kernel loader client + console (no pyserial needed)
third_party/fonts/         X11 misc-fixed 7x13B (public domain)
tests/                     host unit tests and test data; usb-virt/ runs the USB stack
                           on QEMU virt
docs/                      feasibility, architecture, roadmap, memory, kernel, storage,
                           file system, USB, hardware setup
```

## Licence

Original code: MIT (see `LICENSE`). Third-party material is listed in
`third_party/`. Raspberry Pi firmware is downloaded separately and is
covered by Broadcom's licence. It is not part of this repository.
