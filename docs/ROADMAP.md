# Roadmap

Each milestone ends with something that boots on a real Pi 400.

| # | Milestone | Deliverable | Status |
|---|---|---|---|
| 0 | **Boot & display** | EL2→EL1, PL011 UART, mailbox, 1024×768×32 framebuffer, Platinum-style shell with menus/window/pointer (serial input), fatal exception screen | **done** |
| 1 | **Memory** | MMU + D-cache, page tables, physical page allocator (all 4 GB via DTB), kernel heap, cache-coherent mailbox buffers, double-buffered framebuffer | **done** (see [MEMORY.md](MEMORY.md)) |
| 2 | **Interrupts & SMP** | GIC-400, timer IRQ, UART IRQ, secondary cores via spin table, kernel threads, spinlocks | **done** (see [KERNEL.md](KERNEL.md)) |
| 3 | **Storage** | EMMC2 SD driver (polled, then DMA), block cache | **done**: polled PIO, cache, MBR/GPT/APM (see [STORAGE.md](STORAGE.md)) |
| 4 | **FAT32** | Read/write FAT32 boot partition; load fonts, pictures and settings from SD; serial kernel loader | **done**: FAT32 r/w with long names, settings + desktop picture, file browser, serial loader (see [FILESYSTEM.md](FILESYSTEM.md)); fonts moved to M6 |
| 5 | **USB input** | PCIe root complex, VL805 xHCI (incl. firmware-reset mailbox call), USB enumeration, HID boot-protocol keyboard + mouse → real Pi 400 keyboard | **done in QEMU**: xHCI, hubs, HID keyboard + mouse, hot-plug (`make test-usb`); PCIe/VL805 written but untested on hardware (see [USB.md](USB.md)) |
| 6 | **Toolbox core** | Memory Mgr (zones, handles), Resource Mgr, QuickDraw (GrafPort, regions, text), Font Mgr (fonts from SD), Event/Window/Menu/Control/Dialog Mgr; the current shell rebuilt on top | **done**: guest memory, Memory/Resource/Font Managers, fonts from SD, QuickDraw, Event/Window/Menu/Control/Dialog Managers, TextEdit, alerts; the shell is a Toolbox application drawing its windows with QuickDraw (see [TOOLBOX.md](TOOLBOX.md)) |
| 7 | **Finder 0.1** | Real Finder windows over FAT32; resource forks via AppleDouble/MacBinary; HFS/HFS+ read-only (disk images and partitions) | **7a done**: HFS, HFS Plus, HFSX and wrapped volumes read-only, both forks; SD partitions, raw, DiskCopy 4.2 and partitioned images; Volumes list. **7b done**: resource forks and Finder info on FAT32 from AppleDouble `._` files and MacBinary I/II/III ([FILESYSTEM.md](FILESYSTEM.md)). **7c done**: Finder windows with icons from `'BNDL'`/`'FREF'`, custom icons and generic icons; icon and list views. **7d done**: a desktop database built by scanning the volumes, so documents find their application's icon from any folder. **7e done**: icons keep their places (Finder info, or Ninefold's own `positions.txt`), dragging moves icons and, onto a folder, files; View ▸ Clean Up. **7f done**: copying between volumes by dragging onto the card's icon, resource forks and Finder info kept in `._` files. **7g done**: the Bin (Move to Bin, Empty Bin), File ▸ Duplicate, renaming in place, and a Replace alert for names already taken |
| 7h | **Native apps** | AArch64 applications written against Ninefold's Toolbox; cooperative Process Manager | **done**: ELF loader, call table and SDK, several applications at once with their own menu bars and window layers, crashes contained; Sketch and Notes samples (see [NATIVE.md](NATIVE.md)) |
| 8 | **68k apps** | 68k engine + A-trap dispatch; run small 68k apps built with Retro68 | **8a done**: a 68000/68020 integer interpreter (no FPU), checked opcode by opcode against a reference (see [M68K.md](M68K.md)). **8b done**: A-trap dispatch, the Segment Loader and the A5 world; small 68k applications run from the Finder as processes, and an SDK builds them from C with clang (see [MAC68K.md](MAC68K.md)). **8c done**: files for 68k applications: the File Manager on Ninefold's volumes, resource files by name, Standard File, documents from the Finder, and Jotter, a sample text editor. **8d done**: writing resources and QuickDraw pictures (PICT version 1 and 2, drawn and recorded; picture items in dialogs). **8e done**: applications built with Retro68 (on its open Multiversal Interfaces) run: its samples and Almanac, an original one; the List Manager, the missing QuickDraw calls, `Munger` and the date utilities. Next: 68k window, control and menu definitions (`'WDEF'`, `'CDEF'`, `'MDEF'`), black-and-white ports for `NewWindow`, and SANE floating point |
| 9 | **PPC apps** | PEF/CFM loader, PPC interpreter, InterfaceLib thunks; run Retro68 PPC test apps | |
| 10 | **Speed** | PowerPC→AArch64 JIT | |
| 11 | **Sound & network** | HDMI audio + Sound Mgr; GENET + lwIP + Open Transport subset | |
| 12 | **Polish** | Control panels, Appearance themes, wider app compatibility | |
| opt | **Classic box** | Bare-metal PowerPC Mac emulator for a user-supplied Mac OS 9 | |

Rough effort for one experienced developer part-time: milestones 1–5 in a few
months; 6–9 in about a year; broad third-party app compatibility is a
multi-year, multi-contributor effort.
