#!/bin/sh
# Download the Raspberry Pi 4 / Pi 400 boot firmware into ./firmware.
# These are Broadcom binaries distributed by the Raspberry Pi Foundation
# (https://github.com/raspberrypi/firmware) under the terms in
# LICENCE.broadcom. They are NOT part of this repository.
set -e
BASE=https://raw.githubusercontent.com/raspberrypi/firmware/master/boot
mkdir -p firmware
for f in start4.elf fixup4.dat bcm2711-rpi-400.dtb LICENCE.broadcom; do
    echo "fetching $f"
    curl -fL --retry 3 -o "firmware/$f" "$BASE/$f"
done
echo "Firmware saved in ./firmware (see firmware/LICENCE.broadcom)"
