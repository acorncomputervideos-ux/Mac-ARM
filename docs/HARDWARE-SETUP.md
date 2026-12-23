# Running on a Raspberry Pi 400

## 1. Build (macOS)

```sh
xcode-select --install            # once
brew install llvm lld qemu        # once
make
make run                          # optional: try it in QEMU first
```

## 2. Get the firmware

```sh
scripts/fetch-firmware.sh         # start4.elf, fixup4.dat, bcm2711-rpi-400.dtb, brcm/ (Wi-Fi)
```

The Wi-Fi files in `firmware/brcm/` are the chip's own firmware (Cypress and
Synaptics binaries, licences in `firmware/brcm/COPYRIGHT`). `make install`
copies them to `brcm/` on the card. Without them Ninefold runs as before,
with Wi-Fi off. See [NETWORK.md](NETWORK.md#wi-fi).

## 3. Prepare the SD card

Any SD card works; **everything on it will be erased**.

```sh
diskutil list                     # find the card, e.g. /dev/disk4 - CHECK the size!
diskutil eraseDisk FAT32 NINEBOOT MBRFormat /dev/disk4
make install SDCARD=/Volumes/NINEBOOT
diskutil eject /dev/disk4
```

The card then contains `start4.elf fixup4.dat bcm2711-rpi-400.dtb config.txt kernel8.img`,
`ninefold/` and, with the Wi-Fi firmware, `brcm/`.

The Pi 400 bootloader lives in its EEPROM, so no `bootcode.bin` is needed.

## 4. Boot

Insert the card, connect HDMI (use the HDMI port next to the SD slot,
HDMI0), power on. You should see the desktop within ~2 seconds after the
firmware's rainbow screen.

### The start-up log on the card (0.68.1)
With no serial cable, the log still reaches you: 25 seconds after start-up,
and again a minute later, Ninefold saves everything it has printed (the
last 64 KiB) to `ninefold/log.txt` on the card, if the card lets Ninefold
write (`ninefold/allow-writes`, below; the ready-made card image has it).
Put the card in another computer to read it. When Wi-Fi does not start,
the Network control panel also names the step it stopped at. Since
0.69.1 the log also says whether HDMI 0 is in HDMI or DVI mode (DVI
carries no sound) and, five seconds after sound starts, whether it is
still flowing to the screen.

Since 0.79 the log starts with a short **hardware summary**: the board,
then one line each for Wi-Fi, the network, sound and USB, saying what
works and, for what doesn't, why. If something doesn't work on your Pi,
`ninefold/log.txt` is the one file to send. Wi-Fi now also tries three
times to start, each time more gently (a longer power cycle, a slower
bus clock, last a one-bit bus), and the log names the step each attempt
stopped at.

## 5. Serial console (strongly recommended)

From milestone 5 the built-in keyboard and a USB mouse should work on a
Pi 400 / Pi 4, but that code has not yet been tested on real hardware (see
[USB.md](USB.md)). Keep a serial console attached: all diagnostics are
printed there, and it drives the pointer if USB does not come up.

Use a **3.3 V** USB-to-TTL adapter (never 5 V):

| Adapter | Pi 400 GPIO header (rear) |
|---|---|
| GND | pin 6 |
| RX  | pin 8 (GPIO14, TXD) |
| TX  | pin 10 (GPIO15, RXD) |

```sh
ls /dev/cu.usbserial*                 # find the adapter
screen /dev/cu.usbserial-XXXX 115200  # quit: Ctrl-A then K
```

Keys ("mouse keys"): arrows or `w a s d` move the pointer, `W A S D` move
faster, space/Enter clicks (twice quickly for a double-click), `h` presses
the button and the next `h` or space releases it (to drag a window),
`` ` `` switches between the pointer and typing (keys then go to the
application as key-down events), `?` prints help, `!` triggers a test
exception.

### Faster iteration: load builds over serial
Once the card has booted Ninefold once, you don't need to copy each new
build to it. Use this instead of `screen`:

```sh
make send PORT=/dev/cu.usbserial-XXXX     # then reset or power on the Pi
```

The Pi boots the kernel on the card, which waits a second for a new one,
receives it and starts it. The tool then works as the serial console
(Ctrl-] quits). Details: [FILESYSTEM.md](FILESYSTEM.md#serial-kernel-loader).

### Letting Ninefold write to the card
Ninefold only reads your card unless you create `ninefold/allow-writes` on
it. That file enables New Folder and saving Desktop Settings:

```sh
mkdir -p /Volumes/NINEBOOT/ninefold && echo yes > /Volumes/NINEBOOT/ninefold/allow-writes
```

## Updating without writing the card again

Since 0.997 Ninefold does this itself: see [Software Update](UPDATE.md). Below is
how to do it by hand, with another computer.

The system is one file, `kernel8.img`, at the top of the card. A release also
comes as `Ninefold-VERSION-Update.zip`, which has only that:

1. Shut Ninefold down, and put the card in another computer.
2. Keep a copy of the card's `kernel8.img`, to be able to go back.
3. Copy the new `kernel8.img` onto the card, `NINEBOOT`, replacing the old one.
4. Eject the card, and start from it.

Nothing else on the card is touched. The programs in Applications stay as they
were: new ones, and changes to them, come with the whole card image. Don't
replace the Applications folder as a whole, because programs keep things of
yours there (Jukebox its library).

## What a good boot looks like on serial

```
NINEFOLD-LOADER-READY                         <- 1 s pause: serial loader listening
Ninefold 0.5 (milestone 4) - bare-metal AArch64
board: Raspberry Pi 400 (rev 0xc03130), ARM Cortex-A72 @ 1800 MHz, 4096 MB RAM
memmap: from device tree, 2 RAM region(s):
  RAM 0000000000 - 003b3fffff  (948 MB)       <- exact numbers depend on gpu_mem
  RAM 0040000000 - 00fbffffff  (3008 MB)
mmu: on, 39-bit VA, PA range 2, D+I caches enabled
pmm: ... MB managed, ... MB free
memtest: PASSED in ... ms
irq: GIC-400, 500 Hz tick on core 0
fb: 1280x1024, pitch 5120, ...
smp: core 1 online
smp: core 2 online
smp: core 3 online
smp: 4 cores online
desktop: drawn in ... us, presented in ... us
Desktop ready (thread on core 0). ...
sd: EMMC2 (SDHCI), SDHC/SDXC card '.....' MID 0x.., NNNNN MB, 4-bit @ 25000 kHz ...
sd: partition map: MBR, 1 partition(s)
  sd0p1: 0x0c                 FAT32      NNNNN MB  "NINEBOOT"
vfs: /NINEBOOT on sd0p1: FAT32, NNNNN MB, NNNNN MB free, NNNNN-byte clusters, read-only
sd: self-test passed: read OK (card not written)
sd: sequential read NNNN KB/s
settings: /boot/ninefold/settings.txt: not found, using defaults
```

The SD Card icon on the desktop should then show `NINEBOOT`. Click it
to browse the card; File ▸ Get Info with Option held shows card and partition details.
The kernel only *reads* your card (see "Letting Ninefold write" above).

Then hold Option, press on the Special menu, and try CPU Monitor,
Parallel Demo and Memory Test.

**Before the SD card, try `make run` on your Mac.** Homebrew's QEMU (9.0 or
later) emulates the Pi 4 with its GIC-400, so it tests the Pi 400
interrupt path. The development container only had a Pi 3 model.

If you see `sd: init failed` or `sd: no card` on the Pi 400 while QEMU
works, the EMMC2-specific setup (clock source or card power) is the
suspect. Send the serial log.

If it stops right after `irq:` or the pointer never moves, the GIC-400
setup is the suspect. If a core reports `did not respond`, the spin-table
release is.

If it stops right after `mmu:`, or the screen shows garbage after the MMU
comes on, please send the full serial log: that points at a cache or
mapping problem specific to real hardware.

## Troubleshooting

| Symptom | Likely cause |
|---|---|
| Rainbow screen stays | `kernel8.img` missing, or `arm_64bit=1` missing from `config.txt` |
| Nothing on screen at all | Wrong HDMI port, or firmware files missing |
| Image stretched | Firmware scales 1024×768 to your monitor; uncomment `hdmi_group=2`/`hdmi_mode=16` in `config.txt` for a true 1024×768 signal |
| No serial output | TX/RX swapped, or adapter is 5 V / wrong baud rate |
| Desktop but "system error" alert | Copy the serial dump (ESR/ELR/registers) into an issue |
