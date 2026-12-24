#!/bin/sh
# Download the Raspberry Pi 4 / Pi 400 firmware into ./firmware.
#
# Boot firmware: Broadcom binaries distributed by the Raspberry Pi
# Foundation (https://github.com/raspberrypi/firmware) under the terms in
# LICENCE.broadcom.
#
# Wi-Fi firmware (firmware/brcm/): the chip's own firmware, NVRAM and
# regulatory (CLM) files, as Raspberry Pi OS ships them
# (https://github.com/RPi-Distro/firmware-nonfree, bookworm branch):
#   Pi 400  - CYW43456: brcmfmac43456-sdio.*   (Synaptics licence)
#   Pi 4 B  - CYW43455: brcmfmac43455-sdio.*   (Cypress licence; the .bin
#             and .clm_blob are cypress/cyfmac43455-sdio-standard.bin and
#             cypress/cyfmac43455-sdio.clm_blob, saved under the names the
#             driver asks for)
# Their licences are in firmware/brcm/COPYRIGHT (Debian's copyright file
# for the package). None of these files are part of this repository.
#
# Copy everything in ./firmware to the card's boot partition; the Wi-Fi
# files then sit in /brcm on the card.
set -e
BASE=https://raw.githubusercontent.com/raspberrypi/firmware/master/boot
mkdir -p firmware
for f in start4.elf fixup4.dat bcm2711-rpi-400.dtb LICENCE.broadcom; do
    echo "fetching $f"
    curl -fL --retry 3 -o "firmware/$f" "$BASE/$f"
done

NONFREE=https://raw.githubusercontent.com/RPi-Distro/firmware-nonfree/bookworm/debian
W=$NONFREE/config/brcm80211
mkdir -p firmware/brcm
fetch() {   # fetch <url> <name in firmware/brcm>
    echo "fetching brcm/$2"
    curl -fL --retry 3 -o "firmware/brcm/$2" "$1"
}
fetch "$W/brcm/brcmfmac43456-sdio.bin"            brcmfmac43456-sdio.bin
fetch "$W/brcm/brcmfmac43456-sdio.txt"            brcmfmac43456-sdio.txt
fetch "$W/brcm/brcmfmac43456-sdio.clm_blob"       brcmfmac43456-sdio.clm_blob
fetch "$W/cypress/cyfmac43455-sdio-standard.bin"  brcmfmac43455-sdio.bin
fetch "$W/brcm/brcmfmac43455-sdio.txt"            brcmfmac43455-sdio.txt
fetch "$W/cypress/cyfmac43455-sdio.clm_blob"      brcmfmac43455-sdio.clm_blob
# Bluetooth, the other half of the same chip (Cypress licence)
B=https://raw.githubusercontent.com/RPi-Distro/bluez-firmware/bookworm/debian
fetch "$B/firmware/broadcom/BCM4345C5.hcd"        BCM4345C5.hcd      # Pi 400
fetch "$B/firmware/broadcom/BCM4345C0.hcd"        BCM4345C0.hcd      # Pi 4 B
fetch "$NONFREE/copyright"                        COPYRIGHT
echo "Firmware saved in ./firmware (see firmware/LICENCE.broadcom and firmware/brcm/COPYRIGHT)"
