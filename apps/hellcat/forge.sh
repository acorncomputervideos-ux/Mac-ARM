#!/bin/sh
# Everything Hellcat is made of, on four processors:  forge.sh FORGE OUT
set -e
"$1" "$2" pic & a=$!
"$1" "$2" 0 & b=$!
wait $a; wait $b
for set in "1 5 9" "2 6 10" "3 7" "4 8"; do
    ( for i in $set; do "$1" "$2" "$i" || exit 1; done ) &
    pids="$pids $!"
done
for p in $pids; do wait "$p"; done
