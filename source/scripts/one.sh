#!/bin/bash
# one.sh <port> <suite>...: runs suites already built by tbuild.sh, all at once (run_<suite>.sh, or else <suite>_test)
. "$(dirname "$0")/suites.sh"
cd ${WORKDIR:-$HOME/h3coop-t}/test; sed -i 's/\r$//' *.sh; P=$1; shift; O=${OUT:-$HOME/h3coop-out}; rm -rf $O; mkdir -p $O
long_enough; i=0  # (20 ports each: run_sync.sh takes 18)
check_program() {
    "$@" || echo "FAIL: $1 exited with status $?"
}
# everything is put in place before anything runs, the big test programs as links
for j in "$@"; do d=$O/$j; mkdir -p $d/test; cp *.sh *.py $d/test; cp -l *_test $d/test 2>/dev/null; done
for j in "$@"; do i=$((i+1)); p=$((P+i*20)); d=$O/$j
 ( ( cd $d/test; case $j in
   host) mkdir h j; check_program ./host_test host $p 0 5 "$PWD/h" 12345 & check_program ./host_test join $p 5 4.5 "$PWD/j" 999; wait;;
   units) # its slow parts wait for the clock most of the time: beside the rest, as programs of their own (ONLY=pvp: that part alone)
     if [ -n "$ONLY" ]; then check_program ./net_test host $p 1 1 units; else
     k=0; for x in $SLOW_UNITS; do k=$((k+1)); ONLY=$x check_program ./net_test host $((p+k)) 1 1 units > part$k.txt 2>&1 & done
     UNITS_SKIP=$(echo $SLOW_UNITS | tr ' ' ',') check_program ./net_test host $p 1 1 units; wait; cat part*.txt; fi;;
   hotdog) check_program ./hotdog_test; check_program ./hotdog_test phys;;
   *) if [ -f run_$j.sh ]; then check_program bash "run_$j.sh" "$p"; else check_program "./${j}_test"; fi;; esac ) > $O/$j.log 2>&1; echo $SECONDS > $O/$j.secs ) & done; wait
for j in "$@"; do
    log="$O/$j.log"
    passed=$(awk '/^[[:space:]]*ALL OK$/ { next }
        /^units[:,].* [0-9]+ checks, [0-9]+ bad OK$/ { next }
        / OK$/ { count++ }
        END { print count + 0 }' "$log")
    echo "##### $j: $passed ok, $(grep -c FAIL "$log") fail, san $(grep -ciE 'runtime error|AddressSanitizer' "$log"), $(cat "$O/$j.secs") s"
    grep -E 'FAIL|runtime error|AddressSanitizer' "$log" | head -30
done
