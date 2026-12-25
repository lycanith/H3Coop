#!/bin/bash
# both grab the same pistol at random, 11 s (the port is the seed: another one, another game)
cd "$(dirname "$0")" && rm -rf runR && mkdir -p runR/h runR/j && cd runR
PORT=${1:-39951}
(cd h && ../../net_test host $PORT 11.4 $PORT grabs > out.txt 2> err.txt &)
sleep 0.2
(cd j && ../../net_test join $PORT 11 $((PORT+7)) grabs > out.txt 2> err.txt)
sleep 0.6
for d in h j; do echo "== $d"; cat $d/out.txt; grep -iE "FAIL|runtime error|AddressSanitizer|ERROR" $d/err.txt | head -5; done
