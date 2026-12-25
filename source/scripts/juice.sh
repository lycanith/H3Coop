#!/bin/bash
# juice.sh <folder with third_party>: libjuice for this PC's tests (meet.inc), once: ~/h3coop-juice-test/libjuice.a
set -e
S=$(realpath "${1:-$(dirname "$0")/..}")/third_party/libjuice
O=$HOME/h3coop-juice-test; mkdir -p "$O"
sum=$(cat "$S"/../../src/juice_venture.h "$S"/src/*.[ch] "$S"/include/juice/*.h | md5sum)
[ -f "$O/libjuice.a" ] && [ "$(cat "$O/sum" 2>/dev/null)" = "$sum" ] && exit 0
rm -f "$O"/*.o "$O"/libjuice.a
for f in "$S"/src/*.c; do gcc -O2 -fPIC -pthread -DUSE_NETTLE=0 -DJUICE_STATIC -DNO_SERVER -w -include "$S/../../src/juice_venture.h" -I"$S/include/juice" -I"$S/include" -c "$f" -o "$O/$(basename "$f" .c).o" & done; wait
ar rcs "$O/libjuice.a" "$O"/*.o
echo "$sum" > "$O/sum"
