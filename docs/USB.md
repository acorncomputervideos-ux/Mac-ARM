# USB (milestone 5)

Ninefold drives the Pi 4 / Pi 400 USB ports itself: PCIe link, the VIA
VL805 xHCI controller, USB enumeration, hubs, and HID boot-protocol
keyboards and mice. The Pi 400's built-in keyboard is a USB keyboard behind
the VL805's internal USB 2.0 hub, so this is what makes it work.

> **Status.** The xHCI driver, USB core, hub driver and HID drivers
> pass an automated test in QEMU (`make test-usb`, below). The BCM2711 PCIe
> bring-up and the VL805 steps, which QEMU emulates neither of, **work on a
> real Pi 400 since 0.49.1**, with its built-in keyboard and a mouse. The
> first hardware run (0.49) stopped with a data abort: the VL805 was given
> its address before the firmware loaded its microcode, and that load
> resets the chip. 0.49.1 asks the firmware first, as Linux does, and the
> xHCI driver now rejects registers that read as nonsense instead of
> using them.

## What happens at boot

The kernel starts a `usb` thread on core 0:

1. **Pi 3 / QEMU raspi3b:** the board has a DWC2 controller, which has no
   driver. The thread logs that and exits; use the serial console.
2. **PCIe** (`src/drivers/pcie.c`): reset the bridge, power the SerDes, set up
   the inbound window (PCI 0–4 GB → ARM 0–4 GB, so DMA addresses are physical
   addresses), release PERST#, wait for the link, map ARM `0x6_0000_0000`
   → PCI `0xf800_0000` (64 MB), configure the root bridge for bus 1.
3. **VL805:** give BAR0 the window address, enable memory and bus mastering,
   then ask the firmware to reload the VL805's microcode (mailbox tag
   `0x00030058`, argument `0x100000` = PCI device 01:00.0).
4. **xHCI** (`src/drivers/xhci.c`): BIOS hand-off, reset, device context
   array, scratchpad, command ring, event ring, run.
5. **USB core** (`src/kernel/usb.c`): poll the root ports and hubs every
   250 ms; enumerate new devices (address, descriptors, configuration) and
   bind class drivers; tear down unplugged devices, recursively for hubs.
6. **HID** (`src/kernel/hid.c`): boot protocol or the device's own reports, eight
   interrupt transfers waiting per device, events into the kernel event queue.

Everything is polled (every 2 ms); no USB interrupts yet. The USB thread goes
before the others on its core.

**The pointer (0.996).** Until then the wait of "10 ms" came to 20, so the mouse
was read 50 times a second: against a display's 60, the pointer leapt and crept
ten times a second. Now each report moves it as it comes (the check for new
devices no longer holds it up), and the speed-up goes by the hand's speed
instead of the size of a report, without steps (`src/include/accel.h`,
`tests/host/test_accel.c`). Moves that the program in front has not read yet are
added together, so they can't crowd a click out of the event queue.

### Without a wire (1.7.1)

A 2.4 GHz mouse and keyboard speak to a receiver, which looks like any USB
mouse and keyboard; but the reports come in bunches, and some receivers have
one ready every millisecond. Four things were in their way:

- one transfer was in flight per device, and the next was only asked for when
  Ninefold looked again (2 ms). Now eight wait at once (`xhci_listen`). In QEMU
  400 waiting reports took 0.81 s, and take 0.45 s;
- reports read together each counted as a very quick move, and the pointer
  leapt. They are now added up and count as one (`hid_flush`);
- the pointer waited for the whole screen to be shown when much had been drawn.
  It is now shown between two lines (`boxes_out` in `src/gfx/gfx.c`). And a move
  that came at the very moment another core was reading the pointer's place
  could be lost until the next;
- one transfer error, and the device was not heard again until it was plugged
  in anew. Now it is reset and listened to at once.

After a while of moving, `log.txt` says how evenly the mouse is heard from:

```
mouse: moving, it is heard from every 8.0 ms; 0 of 2000 waits were over 30 ms, the longest 16 ms. Ninefold was away for 4 ms at most
```

Many waits over 30 ms while Ninefold was away for a few means the radio.
USB 3 sockets and what is plugged into them make noise at 2.4 GHz, and so does Wi-Fi
on that band: put the receiver in the socket that isn't blue, or on a short
extension lead. None of this has been measured on a real Pi.

Lines to look for on the serial console of a Pi 4 / Pi 400 (the values
in angle brackets depend on the board):

```
pcie: link up, gen <g> x1
pcie: 01:00.0 1106:3483 class 0c0330 (VIA VL805)
xhci: version <v>, <n> ports, <n> slots, <n>-byte contexts, <n> scratchpad pages
usb: <port>: <vendor>:<product> "<name>" <speed>, USB <ver>, <n> interface(s)
usb: <port>: hub with <n> ports
hid: <port>: keyboard ready (endpoint 0x81, every <n> ms)
```

If it stops after a `pcie:` line, the PCIe bring-up is at fault; after
`xhci:`, the controller or the VL805 firmware reset; at a `usb:` timeout
for a device behind the hub, the transaction-translator path.

## Input

| Device | Becomes |
|---|---|
| Keyboard key | `EV_KEY_DOWN`: character (Mac-style codes, e.g. arrows 0x1C–0x1F) \| HID usage << 8 \| modifiers << 16 |
| Held key | repeats after 500 ms, every 40 ms |
| Caps Lock | toggled in software, LED set with SET_REPORT |
| Mouse motion | `EV_MOUSE_MOVED`, dx/dy summed per poll (signed 16 bits each) |
| Mouse buttons | `EV_MOUSE_DOWN` / `EV_MOUSE_UP`, message = button 1–3 |

### Wheels, power and volume (1.0)

The simple "boot" reports of a mouse and a keyboard have no wheel, and no power or
volume keys. Ninefold therefore reads each device's description of its own
reports (`src/kernel/hidreport.c`, `tests/host/test_hidreport.c`) and uses those.
A native program that knows wheels asks with `NFTakeWheel` ([NATIVE.md](NATIVE.md));
in every other program, 68k and PowerPC ones too, the wheel works the arrows of
the window's scroll bar. The power key asks whether to shut down, the sleep key
puts the screen to sleep, and the volume keys change the volume. On the Pi 400
the power key is Fn-F10. This was tested with made-up devices, not on every mouse.

Keyboard layout: the HID driver reports where a key is (its usage) and
which modifiers are down, including Caps Lock; the Event Manager turns that
into a Mac virtual key code and a character through the layout chosen in
the **Keyboard** control panel (`'KCHR'` resources, see
[TOOLBOX.md](TOOLBOX.md#keyboard-layouts-srctoolboxkchrc)). The ISO key left
of Z and the ISO `#` key have their own codes, so British and European
keyboards get every key. In the desktop, the mouse moves the pointer (with
acceleration) and the left button clicks; arrow keys still move the pointer.

## Mass storage (`src/kernel/msc.c`)

USB sticks, card readers and disks that speak the **Bulk-Only Transport**
(class 8, subclass 6, protocol 0x50; almost all of them):

- `xhci.c` opens the two bulk endpoints; a transfer that times out is
  stopped (Stop Endpoint, Set TR Dequeue Pointer) and a stalled one is
  cleared, so a misbehaving device cannot wedge the controller.
- Each command is a 31-byte CBW, the data, and a 13-byte CSW; on a phase
  error the driver does the reset recovery (Bulk-Only Mass Storage Reset,
  then Clear Feature on both endpoints).
- SCSI: INQUIRY, TEST UNIT READY (waiting up to 5 s for slow card
  readers), REQUEST SENSE, READ CAPACITY (10, then 16 above 2 TB),
  MODE SENSE(6) for the write-protect switch, READ/WRITE (10 or 16),
  SYNCHRONIZE CACHE before eject, START STOP UNIT to eject.
- Each disk is a block device `usbN`. A thread reads its partition map and
  mounts what it finds (FAT32 read-write, HFS/HFS+ read-only, as on the
  card); a volume appears on the desktop with a USB icon.
- **Eject** (Special menu, Command-E, or dragging the icon to the Bin)
  unmounts the disk's volumes — disk images on them first — and refuses
  while files are open. Pulling a stick out without ejecting unmounts it
  at once: windows showing it go back to the volume list, and open files
  return "disk removed".

Not done: the UAS protocol (USB 3 disks fall back to Bulk-Only), more than
one LUN per device, CBI floppy drives.

## Testing without a Pi

```sh
make test-usb
```

builds `tests/usb-virt/`, a small bare-metal program that runs the **same**
`xhci.c`, `usb.c` and `hid.c` on QEMU's `virt` machine with QEMU's own xHCI
controller, a hub, a keyboard behind the hub and a mouse. `run.py` types
keys, moves and clicks the mouse and unplugs and replugs both devices
through the QEMU monitor, then checks the events. It also plugs in a USB
stick (at SuperSpeed and at full speed behind the hub), reads, writes and
reads back, pulls it out mid-use, and plugs it in write-protected. Three
pretend game controllers ([CONTROLLERS.md](CONTROLLERS.md)) come and go through
QEMU's `usb-redir`.

What this does **not** cover:

- BCM2711 PCIe and the VL805 (QEMU has neither);
- low/full-speed devices behind a **high-speed** hub (QEMU's hub is
  full-speed), i.e. the transaction-translator fields — which is exactly how
  the Pi 400 keyboard is connected;
- VL805 quirks (Linux applies a few; none are implemented yet).

## Sources of facts

- xHCI: Intel *eXtensible Host Controller Interface for USB, rev. 1.2*.
- USB 2.0 specification, chapters 9 (devices) and 11 (hubs); HID 1.11.
- BCM2711 PCIe: Broadcom publishes no manual. Register offsets and the
  order of the bring-up steps were taken from **reading** the GPL Linux driver
  `drivers/pci/controller/pcie-brcmstb.c` and the GPL Circle library
  (`lib/bcmpciehostbridge.cpp`). No code was copied; `pcie.c` is written
  from those facts.
- VL805 firmware reset tag: Raspberry Pi firmware mailbox interface (also
  used by Linux's `rpi_firmware_init_vl805`).

## Not yet

USB interrupts (MSI), USB 3 hubs on real hardware, full HID report
descriptor parsing (only the boot protocol), UAS disks, audio and network
adapters. Mass storage and keyboard layouts are done (R4).
