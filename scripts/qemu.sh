#!/bin/sh
# Boot a Ninefold kernel image in QEMU. Uses the raspi4b machine when the
# installed QEMU has it (QEMU >= 9.0), otherwise raspi3b. The kernel detects
# the SoC at runtime (Cortex-A72 => BCM2711, Cortex-A53 => BCM2837).
set -e
IMG=${1:-build/kernel8.img}
shift || true
if qemu-system-aarch64 -M help | grep -q '^raspi4b'; then
    MACHINE=raspi4b
else
    MACHINE=raspi3b
    echo "note: this QEMU has no raspi4b model; using raspi3b" >&2
fi
SD=""
if [ -n "$SDIMG" ] && [ -f "$SDIMG" ]; then
    SD="-drive file=$SDIMG,if=sd,format=raw"
fi
exec qemu-system-aarch64 -M "$MACHINE" -kernel "$IMG" -serial stdio $SD "$@"
