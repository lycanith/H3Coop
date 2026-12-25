#!/bin/bash
# both play with one backpack and what's in it, 18 s
cd "$(dirname "$0")" && rm -rf runG && mkdir -p runG/h runG/j && cd runG
PORT=${1:-39981}
export BAGS_T0=$(($(cut -d. -f1 /proc/uptime)+2))
(cd h && ../../net_test host $PORT 18 $PORT bags > out.txt 2> err.txt &)
[ -n "$BAGS_LATE" ] && sleep 5
(cd j && ../../net_test join $PORT 18 $((PORT+7)) bags > out.txt 2> err.txt)
sleep 0.6
for d in h j; do echo "== $d"; cat $d/out.txt; grep -iE "FAIL|runtime error|AddressSanitizer|ERROR" $d/err.txt | head -5; done
A=$(grep ^BAG h/out.txt); B=$(grep ^BAG j/out.txt)
[ -n "$A" ] && [ "$A" = "$B" ] && echo "  the same things in the same places of both bags                    OK" || echo "  the same things in the same places of both bags                    FAIL"
