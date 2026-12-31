#!/bin/sh
# Safety Net on cards and sticks made for it, side by side; fsck.fat has the last word.
D=$1; shift
one() {
	set -e
	mkdir -p "$D/$1"; cd "$D/$1"
	rm -f card.img stick.img
	truncate -s 48M card.img; truncate -s 72M stick.img
	mkfs.vfat -F 32 -s 1 -n CARD card.img > /dev/null; mkfs.vfat -F 32 -s 1 -n STICK stick.img > /dev/null
	mmd -i card.img ::/ninefold; echo x | mcopy -i card.img - ::/ninefold/allow-writes
	../test_backup card.img stick.img "$1" > log 2>&1 || { grep -v "^backup:\|^vfs:" log; exit 1; }
	grep "checks" log
	fsck.fat -n card.img > fsck; fsck.fat -n stick.img >> fsck
	rm -f card.img stick.img
}
ids=
for i in "$@"; do (one "$i") & ids="$ids $!"; done
r=0
for p in $ids; do wait "$p" || r=1; done
exit $r
