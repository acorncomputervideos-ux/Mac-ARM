# Ninefold — a Mac OS 9-style operating system for the Raspberry Pi 400

An open-source, **ARM-native, bare-metal** operating environment modelled on
Mac OS 9: Platinum desktop, Toolbox-compatible APIs and, eventually, classic
PowerPC and 68k applications through CPU translation. It boots straight from
the SD card. There is no Linux underneath, and it is not SheepShaver.

> **Status: milestone 2.** It boots on the Pi 400's Cortex-A72, turns on the
> MMU and caches, manages all RAM, takes interrupts (GIC-400), runs kernel
> threads on all four cores with preemptive scheduling, and draws a
> Platinum-style desktop at 1024×768 with pull-down menus, windows, a CPU
> Monitor and a parallel fractal demo. You drive the pointer over the serial
> console for now. It cannot run Mac applications yet.
> See [docs/ROADMAP.md](docs/ROADMAP.md).

**This is not Apple's Mac OS 9.** Apple has not released classic Mac OS
source code. Ninefold is a clean-room reimplementation based on public
documentation (*Inside Macintosh*, Apple Technical Notes). It contains no
Apple code, ROMs or artwork. See [docs/FEASIBILITY.md](docs/FEASIBILITY.md).

## Quick start (macOS)

```sh
brew install llvm lld qemu
make            # -> build/kernel8.img
make run        # boot in QEMU (raspi4b on QEMU >= 9.0, else raspi3b)
make test       # host unit tests (needs: brew install dtc)
```

Real hardware: [docs/HARDWARE-SETUP.md](docs/HARDWARE-SETUP.md).

![Milestone 0 in QEMU](docs/screenshot-m0.png)

## Layout

```
boot/config.txt            firmware configuration copied to the SD card
src/arch/aarch64/          start.S (boot + secondary cores), vectors.S (IRQ entry),
                           switch.S (thread switch), cache.S, link.ld
src/drivers/               board detection, PL011 UART, mailbox, framebuffer, timer,
                           interrupt controllers (GIC-400, BCM2836 local)
src/kernel/                kernel_main, MMU, memory map/DTB, page allocator, heap,
                           spinlocks, scheduler/threads, SMP bring-up, event queue,
                           self-tests, kprintf, exception/panic reporting
src/gfx/                   2D renderer (seed of QuickDraw), 7x13 bitmap font
src/ui/                    desktop shell, CPU Monitor, parallel demo, original artwork
tools/mkfont.py            PCF/BDF -> C font converter
third_party/fonts/         X11 misc-fixed 7x13B (public domain)
tests/                     host unit tests and test data
docs/                      feasibility, architecture, roadmap, memory, kernel, hardware setup
```

## Licence

Original code: MIT (see `LICENSE`). Third-party material is listed in
`third_party/`. Raspberry Pi firmware is downloaded separately and is
covered by Broadcom's licence. It is not part of this repository.
