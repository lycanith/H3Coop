#!/bin/bash
# loot tubes, slowed time, a gravity storm, a sandbox, 16 s
cd "$(dirname "$0")" && rm -rf runL && mkdir -p runL/h runL/j && cd runL
PORT=${1:-39601}
(cd h && ../../net_test host $PORT 16 1 level > out.txt 2> err.txt &)
sleep 0.2
(cd j && ../../net_test join $PORT 15.6 2 level > out.txt 2> err.txt)
sleep 0.6
for d in h j; do echo "== $d"; cat $d/out.txt; grep -iE "FAIL|runtime error|AddressSanitizer|ERROR" $d/err.txt | head -5; done
