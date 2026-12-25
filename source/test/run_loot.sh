#!/bin/bash
# both take the level's loot in the same moment (the port is the seed: another one, another game)
cd "$(dirname "$0")" && rm -rf runT && mkdir -p runT/h runT/j && cd runT
PORT=${1:-39961}
export LOOT_T0=$(($(cut -d. -f1 /proc/uptime)+3))  # (both play by the same clock, one that is never corrected meanwhile)
(cd h && ../../net_test host $PORT 18 $PORT loot > out.txt 2> err.txt &)
(cd j && ../../net_test join $PORT 18 $((PORT+7)) loot > out.txt 2> err.txt)
sleep 0.6
for d in h j; do echo "== $d"; cat $d/out.txt; grep -iE "FAIL|runtime error|AddressSanitizer|ERROR" $d/err.txt | head -5; done
