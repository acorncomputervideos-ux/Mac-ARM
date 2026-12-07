# Feasibility assessment

## 1. Can Mac OS 9 itself be ported to ARM?

**Not legally.** Apple has never released the source code of classic
Mac OS 7, 8 or 9. What *has* been published:

| Released | What | Useful here? |
|---|---|---|
| Darwin / XNU (APSL) | Mac OS X kernel and userland | Not classic Mac OS; different design |
| Computer History Museum: MacPaint & QuickDraw (1984, 68k) | Original Mac source, CHM non-commercial licence | Historical reference only; can't be shipped |
| Computer History Museum: Lisa OS (2023) | Lisa source | Not Mac OS |
| *Inside Macintosh*, Technical Notes (e.g. TN1150 HFS Plus) | Public API & format documentation | **Yes** – the basis of a clean-room design |

Leaked classic Mac OS source code exists online. **This project must never
use, read or reference it.** Contributors who have seen it should not work on
the corresponding components.

Even with source, a "port" would be huge: Mac OS 9 is a PowerPC nanokernel
plus a large body of *68k* Toolbox code run through a built-in 68LC040
emulator, all tied to New World Mac hardware and the Apple-owned "Mac OS ROM"
file.

## 2. What *is* feasible

Three distinct ways to get "Mac OS 9 on a Pi 400" without Linux. We must keep
them clearly separate:

| Approach | Apple code involved? | What it gives you |
|---|---|---|
| **A. Clean-room reimplementation** (like Haiku for BeOS, ReactOS for Windows) | None | An ARM-native OS with the Mac OS 9 API and Platinum look; runs classic apps through CPU translation + native Toolbox |
| **B. Bare-metal machine emulation** ("Classic box") | User supplies their own Mac OS 9 install + Mac OS ROM | Runs genuine Mac OS 9 unmodified – but it is emulation of a whole PowerPC Mac, not a port |
| **C. Wrapping an existing emulator** (SheepShaver, QEMU) under Linux | User-supplied | Already exists; explicitly out of scope |

**Recommendation: A as the core project, B as an optional later
compatibility mode** (conceptually like Mac OS X's "Classic" environment).

## 3. Prior art worth studying (verify each licence before reusing code)

| Project | What it is | Relevance |
|---|---|---|
| Executor (ARDI; later open-sourced, continued as "Executor 2000" by autc04) | Clean-room reimplementation of the 68k Mac Toolbox | Proof that approach A works; design reference |
| Advanced Mac Substitute (Josh Juran) | Reimplementation of the 68k Mac OS API | Design reference |
| Retro68 + Multiversal Interfaces (autc04) | GCC cross-compiler for 68k/PPC classic Mac, with open re-creations of the Mac headers | **Build our own test apps** – compatibility testing without copyright problems |
| Musashi | Portable MC68000-family CPU core in C | Candidate 68k engine |
| DingusPPC | PowerPC Mac emulator (interpreter) | Reference for approach B and PPC semantics |
| Dolphin (JitArm64) | GameCube/Wii emulator with a PowerPC→AArch64 JIT (Gekko ≈ PPC 750) | Strong reference for our PPC JIT. GPL-2.0+ |
| QEMU (mac99, TCG) | Can boot Mac OS 9 under emulation | Reference for approach B. GPL-2.0 |
| SheepShaver / Basilisk II | Mac OS 9 / 68k Mac emulators | Reference only (not a deliverable). GPL |
| Circle (rsta2) | Bare-metal C++ framework for Raspberry Pi incl. Pi 4/400: xHCI USB, GENET Ethernet, SD, HDMI sound | **Main reference for Pi 400 drivers.** GPL-3.0 |
| lwIP | Small TCP/IP stack | Networking. BSD |
| FatFs (ChaN) | FAT12/16/32/exFAT library | FAT32. BSD-style |

Licensing decision you will need to make: reusing code from Circle, Dolphin
or QEMU means the project becomes GPL. Writing drivers fresh while *reading*
those projects keeps the MIT licence. This can be decided component by
component, but should be decided before code is copied in.

## 4. Hardware realities on the Pi 400

| Feature | Reality | Difficulty |
|---|---|---|
| Boot | Firmware loads `kernel8.img` straight from FAT32 SD – no Linux needed | Easy (done) |
| Display | Firmware framebuffer through the mailbox, any mode the firmware accepts; CPU drawing. VideoCore VI 3D is not needed for a 2D Mac UI | Easy (done) |
| Keyboard & mouse | Pi 400's keyboard is a **USB device behind the VL805 xHCI controller on PCIe**. Needs PCIe + xHCI + VL805 firmware-load mailbox call + HID | **Hard** – largest early driver |
| Audio | Pi 400 has **no 3.5 mm jack**. Options: HDMI audio or USB audio | Medium–hard |
| Ethernet | On-chip GENET MAC + BCM54213PE PHY | Medium |
| Wi-Fi | Broadcom/Cypress chip over SDIO, needs its firmware blob | Hard – later |
| SD card | EMMC2 controller (SDHCI-like) | Medium |
| CPU | 4× Cortex-A72 @ 1.8 GHz; plenty for a PPC JIT targeting G3/G4-era software | – |

## 5. The hard problems (ranked)

1. **Toolbox breadth.** Mac OS 9 has thousands of API calls. Apps use many
   undocumented behaviours. Expect a long tail.
2. **PowerPC → AArch64 translation.** Interpreter first (correctness), JIT later
   (speed). AltiVec for G4 apps is a further step.
3. **Endianness.** Classic Mac data is big-endian; Pi runs little-endian. Guest
   memory stays big-endian; native Toolbox code uses byte-swapping accessors
   (as Executor did). The Cortex-A72 also supports big-endian data accesses at
   EL0, which a JIT could exploit – to be evaluated.
4. **USB on Pi 400.** Required for the built-in keyboard.
5. **68k code.** Many classic apps (and parts of apps) are still 68k; Mac OS 9
   ran them through an emulator, and so must we.

## 6. Verdict

* **A literal port of Mac OS 9: not possible** (no source, licence).
* **An ARM-native, bare-metal, Mac OS 9-compatible system: feasible**, but a
  multi-year effort. A Platinum desktop with native Toolbox and a Finder is
  realistic in months; running real third-party PPC apps reliably is years.
* **A bare-metal "Classic box" running a user's own Mac OS 9 copy** is a
  smaller, well-understood project and a useful fallback for compatibility.
