#!/bin/bash
S=$(cd "$(dirname "$0")" && pwd); export WORKDIR=$HOME/h3w/${WORK:-part}; mkdir -p "$WORKDIR"; . "$S/suites.sh"
flock "$HOME/.h3build.lock" bash "$S/tbuild.sh" $(programs units) > "$WORKDIR.build" 2>&1
grep -E 'error|^== ' "$WORKDIR.build" | sort -u | head -20 | grep . && exit 1
long_enough; p=26000; O=$WORKDIR.parts; rm -rf "$O"; mkdir -p "$O"
for a in "$@"; do p=$((p+20)); d=$O/${a/:/_}; mkdir -p "$d/test"; cp "$WORKDIR"/test/*.sh "$WORKDIR"/test/*.py "$d/test"; cp -l "$WORKDIR"/test/net_test "$d/test"
  ( cd "$d/test"; v=; [[ $a = *:* ]] && v=${a#*:}; env ${v:+$v=1} ONLY=${a%%:*} timeout 100 ./net_test host $p 1 1 units > ../log 2>&1 ) & done; wait
for a in "$@"; do l=$O/${a/:/_}/log; echo "##### $a: $(grep -c ' OK$' $l) ok, $(grep -c FAIL $l) fail, san $(grep -ciE 'runtime error|AddressSanitizer' $l)"; grep -E 'FAIL|runtime error|AddressSanitizer' $l | head -12; done
