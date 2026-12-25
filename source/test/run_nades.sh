#!/bin/bash
# grenades that change hands, lit and not, 10.5 s
cd "$(dirname "$0")" && rm -rf runN && mkdir -p runN/h runN/j && cd runN
PORT=${1:-39971}
(cd h && ../../net_test host $PORT 10.8 $PORT nades > out.txt 2> err.txt &)
sleep 0.2
(cd j && ../../net_test join $PORT 10.4 $((PORT+7)) nades > out.txt 2> err.txt)
sleep 0.6
for d in h j; do echo "== $d"; cat $d/out.txt; grep -iE "FAIL|runtime error|AddressSanitizer|ERROR" $d/err.txt | head -5; done
