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

## Troubleshooting

| Symptom | Likely cause |
|---|---|
| Rainbow screen stays | `kernel8.img` missing, or `arm_64bit=1` missing from `config.txt` |
| Nothing on screen at all | Wrong HDMI port, or firmware files missing |
| Image stretched | Firmware scales 1024×768 to your monitor; uncomment `hdmi_group=2`/`hdmi_mode=16` in `config.txt` for a true 1024×768 signal |
| No serial output | TX/RX swapped, or adapter is 5 V / wrong baud rate |
| Desktop but "system error" alert | Copy the serial dump (ESR/ELR/registers) into an issue |
