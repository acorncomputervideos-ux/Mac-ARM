#!/bin/sh
# test_cardgrow.sh DIR: cards that may grow and one that may not (test_cardgrow.c, built in DIR)
set -e
D=$1
python3 tools/mksdimg.py "$D/card.img" --size-mb 272 --grows-to-gb 1 --sample > /dev/null
"$D/test_cardgrow" "$D/card.img" 0
truncate -s 900M "$D/card.img"
"$D/test_cardgrow" "$D/card.img" 1
"$D/test_cardgrow" "$D/card.img" 0
python3 tools/mksdimg.py "$D/other.img" --sample > /dev/null
truncate -s 900M "$D/other.img"
"$D/test_cardgrow" "$D/other.img" 0
if command -v fsck.fat > /dev/null; then
    dd if="$D/card.img" of="$D/volume.img" bs=1M skip=9 conv=sparse 2> /dev/null
    fsck.fat -n "$D/volume.img" | tail -1
fi
rm -f "$D"/*.img
