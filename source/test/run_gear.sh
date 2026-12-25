#!/bin/bash
# the host fires and hands over a loaded gun, 9 s
cd "$(dirname "$0")" && rm -rf runG && mkdir -p runG/h runG/j && cd runG
PORT=${1:-39701}
(cd h && ../../net_test host $PORT 9 1 gear > out.txt 2> err.txt &)
sleep 0.2
(cd j && ../../net_test join $PORT 8.8 2 gear > out.txt 2> err.txt)
sleep 0.6
for d in h j; do echo "== $d"; cat $d/out.txt; grep -iE "FAIL|runtime error|AddressSanitizer|ERROR" $d/err.txt | head -5; done
