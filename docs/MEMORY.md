# Memory management (milestone 1)

## Physical memory discovery
1. **Device tree** (`x0` from the firmware): `/memory` `reg` ranges and the
   `/memreserve/` block. On a 4 GB Pi 400 the firmware reports two ranges,
   roughly `0x00000000–(GPU base)` and `0x40000000–0xFBFFFFFF`.
2. **Fallback** when there is no valid DTB (e.g. QEMU without `-dtb`):
   ARM memory from the mailbox, plus 1 GiB–4 GiB derived from the board
   revision code on BCM2711.

## Address space
Identity map (VA = PA), 4 KiB granule, 39-bit VA, three levels. The first
4 GiB use 2 MiB blocks, everything above uses 1 GiB blocks.

| Range | Type | Notes |
|---|---|---|
| RAM regions | Normal, write-back, inner shareable | kernel, heap, back buffer |
| GPU memory (mailbox `GET_VC_MEMORY`) | Normal non-cacheable, XN | holds the framebuffer |
| `0xFC000000–0xFFFFFFFF` (BCM2711) | Device-nGnRnE, XN | SoC peripherals, ARM local, GIC-400 |
| `0x6_0000_0000` + 1 GiB (BCM2711) | Device-nGnRnE, XN | PCIe window (for xHCI, milestone 5) |
| `0x3F000000–0x401FFFFF` (BCM2837) | Device-nGnRnE, XN | QEMU raspi3b peripherals |
| everything else | unmapped | any access faults → error screen |

A user/kernel split (TTBR1 high kernel, per-process guest space) comes with
the compatibility layer; classic Mac apps share one address space anyway.

## Allocators
* **Page allocator** (`pmm.c`): one bit per 4 KiB page up to 8 GiB,
  first-fit with a hint, contiguous multi-page allocations,
  `pmm_alloc_below()` for DMA buffers that must sit below 1 GiB.
  Reserved: first 512 KiB (spin table/armstub), kernel image + BSS, DTB,
  `/memreserve/` ranges, GPU memory.
* **Kernel heap** (`heap.c`): `kmalloc/kzalloc/kfree`. Size classes
  32 B–2 KiB carved from pages; larger blocks get whole pages. Headers
  detect double frees and bad pointers (→ kernel panic).
* The **Mac Memory Manager** (zones, handles, master pointers) is a separate
  layer, milestone 6.

## Cache coherency rules
* Mailbox buffer: 64-byte aligned, cleaned before the GPU reads it,
  invalidated before the ARM reads the reply. It's passed through the
  `0xC0000000` (uncached) GPU bus alias.
* Framebuffer: mapped non-cacheable, so no maintenance needed. If the
  firmware ever places it outside GPU memory, the kernel remaps those
  blocks as non-cacheable at boot.
* Drawing goes to a cached back buffer; `gfx_present()` copies only the
  dirty rectangle to the framebuffer.

Not yet SMP-safe: locks arrive with milestone 2.
