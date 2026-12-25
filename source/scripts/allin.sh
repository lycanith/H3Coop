#!/bin/bash
# Shows only what isn't green, the checks that never ran (ran.py), then what each switch breaks
t0=$(date +%s); D=$(dirname "$0"); T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; . "$D/suites.sh"
bash $D/tbuild.sh $(programs $SUITES) > $T/build 2>&1
if grep -q 'error' $T/build; then grep 'error' $T/build | sort -u | head -20; exit 1; fi
t1=$(date +%s); p=22000  # (below 32768: above it Linux gives ports away, and a test found its own taken)
for g in "$@"; do bash $D/offs.sh $p ${g%%:*} $(echo ${g#*:} | tr , ' ') > $T/off$p 2>&1 & p=$((p+1000)); done
DROP=0 bash $D/one.sh 20000 $SUITES > $T/all 2>&1
wait
echo "suites run: $(grep -c '#####' $T/all)"; grep -a '#####' $T/all | grep -v ' 0 fail, san 0'; grep -a 'FAIL' $T/all | sort -u | head -20
python3 $D/ran.py ${OUT:-$HOME/h3coop-out} | cut -c1-200
cat $T/off* 2>/dev/null; echo "(building $((t1-t0)) s, running $(($(date +%s)-t1)) s)"; exit 0
