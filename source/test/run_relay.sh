#!/bin/bash
# run_relay.sh [OUT]: relay_test.c (OUT: only build it there), with libjuice as the mod builds it (plus its TURN server)
S=$(cd "$(dirname "$0")/.." && pwd); O=$(mktemp -d); trap 'rm -rf "$O"' EXIT
F="-O1 -g -pthread -DUSE_NETTLE=0 -DJUICE_STATIC -w -I$S/third_party/libjuice/include/juice -I$S/third_party/libjuice/include"
for f in "$S"/third_party/libjuice/src/*.c; do gcc $F -include "$S/src/juice_venture.h" -c "$f" -o "$O/$(basename "$f" .c).o" & done; wait
gcc $F "$S/test/relay_test.c" "$O"/*.o -lm -o "${1:-$O/relay_test}" && { [ -n "$1" ] || "$O/relay_test"; }
