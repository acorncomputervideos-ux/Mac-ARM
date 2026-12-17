# Architecture

Working name **Ninefold** ("Mac OS" is an Apple trademark; the project should
not use it as its product name).

```
 +------------------------------------------------------------------+
 |  Finder, control panels, desk accessories (native ARM, C)        |
 +------------------------------------------------------------------+
 |  Classic applications           |  (optional) Classic box:       |
 |  PPC (PEF/CFM)   68k (CODE)     |  full PowerPC Mac emulator     |
 |      |               |          |  running the user's own        |
 |  PPC engine      68k engine     |  Mac OS 9 + Mac OS ROM         |
 |  interp -> JIT   interp -> JIT  |                                |
 |      +--- Mixed Mode / ABI thunks (big-endian <-> native) ---+   |
 +------------------------------------------------------------------+
 |  Toolbox - clean-room, native ARM C                              |
 |  Memory Mgr  Resource Mgr  QuickDraw  Font Mgr  Event Mgr        |
 |  Window/Menu/Control/Dialog/List Mgr  TextEdit  Appearance       |
 |  File Mgr (HFS API)  Process Mgr  Sound Mgr  Net calls (own API) |
 +------------------------------------------------------------------+
 |  Ninefold kernel (AArch64, EL1)                                  |
 |  MMU & physical memory  GIC-400 IRQs  timers  SMP  tasks         |
 |  VFS: FAT32, HFS, HFS+     block cache     TCP/IP (own stack)    |
 +------------------------------------------------------------------+
 |  Drivers: UART  mailbox  framebuffer/DMA  EMMC2 (SD)             |
 |           PCIe + xHCI (VL805) + USB HID   GENET Ethernet  audio  |
 +------------------------------------------------------------------+
 |  Raspberry Pi firmware (start4.elf) -> kernel8.img @ 0x80000     |
 +------------------------------------------------------------------+
```

Code provenance, kept visible in every file header:

| Label | Meaning |
|---|---|
| **original** | Written for this project from public documentation |
| **third-party** | Imported open-source code, licence recorded in `third_party/` |
| **user-supplied** | Apple software the user owns (ROM, System Folder) – never in the repo |

## Components

### Bootloader
No custom bootloader is needed: the Pi 400's EEPROM bootloader starts the
VideoCore firmware, which reads `config.txt` and loads `kernel8.img`.
`src/arch/aarch64/start.S` drops EL2→EL1, sets up the stack, clears BSS and
installs exception vectors. Later: a second-stage serial loader (receive a
kernel over UART, so you don't swap SD cards for every build).

### Kernel
* **Memory:** 4 KiB-granule page tables, identity-mapped kernel, Normal WB
  for RAM, Device-nGnRnE for peripherals, Normal-NC for the framebuffer.
  Physical page allocator over all 4 GB (the firmware reports only the
  first ~1 GB as "ARM memory"; the rest comes from the device tree).
* **Interrupts:** GIC-400 (BCM2711), generic timer tick.
* **Tasks:** Mac OS 9 apps are cooperatively scheduled. The kernel provides
  preemptive kernel threads (drivers, audio, JIT compilation) and runs all
  classic-app "processes" on one core under a cooperative Process Manager,
  matching the original semantics. Other cores serve MP Services tasks,
  drivers and the JIT.
* **Address space:** one shared 32-bit guest address space for classic apps
  (they all assume it), mapped into a 64-bit kernel. Guest pointers are
  32-bit big-endian values.

### Drivers (order of need)
UART → mailbox → framebuffer (done) → GIC/timer → EMMC2 SD → PCIe → xHCI
(VL805) → USB HID → GENET Ethernet → HDMI audio → Wi-Fi (milestone 13, see [NETWORK.md](NETWORK.md#wi-fi)).

### Toolbox
Native C implementations of the documented APIs (*Inside Macintosh*),
operating on big-endian guest structures through accessor macros. The
Platinum look is an Appearance Manager theme drawn by QuickDraw – no Apple
artwork is copied; our pixmaps are drawn from scratch.

### Compatibility layer
* **PEF / CFM loader** – loads PowerPC code fragments; imports from
  `InterfaceLib` etc. are bound to native thunks.
* **PPC engine** – interpreter, then an AArch64 JIT (basic-block
  translation, register allocation of the 32 GPRs, lazy CR flags).
* **68k engine** – Ninefold's own interpreter, then an AArch64 translator
  (both written from Motorola's manuals; no Musashi code); A-line traps
  dispatch to the native Toolbox.
* **Mixed Mode** – routine descriptors switch between PPC, 68k and native.

## Language and toolchain

* **C11** (freestanding) for kernel, drivers, Toolbox. It matches the C/Pascal
  shape of the Mac APIs. (This plan once named Circle, Musashi and
  Executor as code to learn from. None of their code is in Ninefold;
  each subsystem's doc names the sources it was written from.) Rust is a
  reasonable alternative for drivers later, but one language keeps a
  small project manageable.
* **AArch64 assembly** for boot, vectors, context switch, JIT stubs.
* **LLVM toolchain**: clang + ld.lld + llvm-objcopy. One compiler,
  identical on macOS and Linux. (`brew install llvm lld`)
* **QEMU** (`brew install qemu`; QEMU ≥ 9.0 has `raspi4b`) for fast iteration.
* **Python 3** for host tools (font conversion, resource compilers).
* **Retro68** (later) to build classic test applications.
