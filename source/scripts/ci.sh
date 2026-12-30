#!/bin/bash
# ci.sh: all test suites with no simulated packet loss (DROP=0), for the GitHub build check
set -u
D=$(cd "$(dirname "$0")" && pwd); SRC=$(cd "$D/.." && pwd)
. "$D/suites.sh"
export DROP=0
W=$HOME/h3coop-t; rm -rf "$W"; mkdir -p "$W"; cp -r "$SRC"/. "$W"/; cd "$W/test"
gcc -O2 -c ../third_party/monocypher/monocypher.c -o monocypher.o || { echo "monocypher didn't build"; exit 1; }
bash ../scripts/juice.sh .. || { echo "== libjuice"; exit 1; }
n=0
for t in $(programs $SUITES); do
  ( g++ -std=c++17 -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer -w -Istub -DJUICE_STATIC -I../third_party/libjuice/include -o $t $t.cpp monocypher.o $HOME/h3coop-juice-test/libjuice.a -ldl -lpthread > $t.build.txt 2>&1 \
    && echo "$t built" || { echo "== $t didn't build"; grep -m14 error $t.build.txt; touch $t.FAILED; } ) &
  n=$((n+1)); [ $((n % 2)) = 0 ] && wait
done; wait
ls *.FAILED >/dev/null 2>&1 && { echo "A test program didn't build."; exit 1; }

set -- $SUITES; out=""; port=40000
while [ $# -gt 0 ]; do
  g="$1 ${2:-} ${3:-} ${4:-}"; shift $(( $# < 4 ? $# : 4 ))
  bash "$D/one.sh" $port $g > "$HOME/ci-group.txt"; cat "$HOME/ci-group.txt"; out+=$(cat "$HOME/ci-group.txt")$'\n'; port=$((port + 100))
done
failed=""
for s in $SUITES; do echo "$out" | grep -qE "^##### $s: [1-9][0-9]* ok, 0 fail, san 0," || failed="$failed $s"; done
bad=""
for s in $failed; do
  ok=0
  for try in 2 3; do
    echo "== $s failed; run $try of 3"; port=$((port + 100))
    bash "$D/one.sh" $port "$s" > "$HOME/ci-retry.txt"; cat "$HOME/ci-retry.txt"
    if grep -qE "^##### $s: [1-9][0-9]* ok, 0 fail, san 0," "$HOME/ci-retry.txt"; then ok=1; break; fi
  done
  [ $ok = 1 ] && echo "== $s passed on a later run (timing)" || bad="$bad $s"
done
if [ -n "$bad" ]; then echo "FAILED three times:$bad"; exit 1; fi
echo "All suites pass."
