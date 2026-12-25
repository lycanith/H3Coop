#!/bin/bash
# quick.sh [-v VAR,VAR] SUITE...: the quick check while you work
S=$(cd "$(dirname "$0")" && pwd); vars=; [ "$1" = -v ] && { vars=$2; shift 2; }
export WORKDIR=$HOME/h3w/${WORK:-quick}; export OUT=$WORKDIR.out; mkdir -p "$WORKDIR"
. "$S/suites.sh"
t0=$(date +%s); flock "$HOME/.h3build.lock" bash "$S/tbuild.sh" $(programs "$@") > "$WORKDIR.build" 2>&1
if grep -qE 'error|^== ' "$WORKDIR.build"; then grep -E 'error|^== ' "$WORKDIR.build" | sort -u | head -20; exit 1; fi
t1=$(date +%s); port=$((23000 + $(echo "${WORK:-quick}" | cksum | cut -d' ' -f1) % 20 * 400))
( DROP=${DROP:-0} bash "$S/one.sh" $port "$@" > "$WORKDIR.txt" 2>&1 ) & n=0
for v in ${vars//,/ }; do n=$((n+1)); ( env "$v=1" DROP=${DROP:-0} OUT="$WORKDIR.$v" bash "$S/one.sh" $((port+n*20*($#+1))) "$@" > "$WORKDIR.$v.txt" 2>&1 ) & [ $((n%4)) = 0 ] && wait; done; wait
cat "$WORKDIR.txt"; for v in ${vars//,/ }; do echo "--- with $v=1:"; grep -aE '#####|FAIL' "$WORKDIR.$v.txt" | sort -u | head -20; done
echo "(building $((t1-t0)) s, running $(( $(date +%s)-t1 )) s)"
