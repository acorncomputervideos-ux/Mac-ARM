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
scripts/fetch-firmware.sh         # start4.elf, fixup4.dat, bcm2711-rpi-400.dtb
```

## 3. Prepare the SD card

Any SD card works; **everything on it will be erased**.

```sh
diskutil list                     # find the card, e.g. /dev/disk4 - CHECK the size!
diskutil eraseDisk FAT32 NINEBOOT MBRFormat /dev/disk4
make install SDCARD=/Volumes/NINEBOOT
diskutil eject /dev/disk4
```

The card then contains only: `start4.elf fixup4.dat bcm2711-rpi-400.dtb config.txt kernel8.img`.

The Pi 400 bootloader lives in its EEPROM, so no `bootcode.bin` is needed.

## 4. Boot

Insert the card, connect HDMI (use the HDMI port next to the SD slot,
HDMI0), power on. You should see the desktop within ~2 seconds after the
firmware's rainbow screen.

## 5. Serial console (strongly recommended)

USB keyboard support is milestone 5. Until then, the pointer is driven over
serial and all diagnostics are printed there.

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

Keys: arrows or `w a s d` move the pointer, `W A S D` move faster,
space/Enter clicks, `?` prints help, `!` triggers a test exception.

## What a good boot looks like on serial

```
Ninefold 0.4 (milestone 3) - bare-metal AArch64
board: Raspberry Pi 400 (rev 0xc03130), ARM Cortex-A72 @ 1800 MHz, 4096 MB RAM
memmap: from device tree, 2 RAM region(s):
  RAM 0000000000 - 003b3fffff  (948 MB)       <- exact numbers depend on gpu_mem
  RAM 0040000000 - 00fbffffff  (3008 MB)
mmu: on, 39-bit VA, PA range 2, D+I caches enabled
pmm: ... MB managed, ... MB free
memtest: PASSED in ... ms
irq: GIC-400, 100 Hz tick on core 0
fb: 1024x768, pitch 4096, ...
smp: core 1 online
smp: core 2 online
smp: core 3 online
smp: 4 cores online
desktop: drawn in ... us, presented in ... us
Desktop ready (thread on core 0). ...
sd: EMMC2 (SDHCI), SDHC/SDXC card '.....' MID 0x.., NNNNN MB, 4-bit @ 25000 kHz ...
sd: partition map: MBR, 1 partition(s)
  sd0p1: 0x0c                 FAT32      NNNNN MB  "NINEBOOT"
sd: self-test passed: read OK (card not written)
sd: sequential read NNNN KB/s
```

The SD Card icon on the desktop should then show `NINEBOOT`. Click it
for card and partition details. The kernel only *reads* your card.

Then try Special → CPU Monitor, Special → Parallel Demo and
Special → Memory Test.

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
