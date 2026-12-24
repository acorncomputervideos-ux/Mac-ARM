#!/bin/sh
# doom_check.sh BUILD PROGRAM: four parts at the same time, each in a folder of its own
root=$PWD
part() {
    mkdir -p "$root/$1/doom-check/$3"
    cd "$root/$1/doom-check/$3" || exit 1
    # The original reads past its table of tangents now and then, into its own next table: that one may stay.
    ASAN_OPTIONS=detect_leaks=0:halt_on_error=0 "$root/$2" "$root/ports/freedoom/$4" "$5" "$6" > log 2>&1 || return 1
    [ "$(grep -c 'ERROR: AddressSanitizer' log)" = "$(grep -c "after global variable 'finetangent'" log)" ]
}
(part "$1" "$2" 1 freedoom1.wad 0 17) & a=$!
(part "$1" "$2" 2 freedoom1.wad 18 35) & b=$!
(part "$1" "$2" 3 freedoom2.wad 0 15) & c=$!
(part "$1" "$2" 4 freedoom2.wad 16 31) & d=$!
bad=0
for p in $a $b $c $d; do
    wait $p || bad=1
done
tail -q -n 1 "$1"/doom-check/*/log
exit $bad
