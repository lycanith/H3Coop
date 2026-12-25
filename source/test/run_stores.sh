#!/bin/bash
# the shopkeepers' boxes, 12 s; beside it, in a game of their own, the bought boxes' tags, 30 s
cd "$(dirname "$0")" && rm -rf runS && mkdir -p runS/h runS/j && cd runS
PORT=${1:-39701}
mkdir -p th tj gh gj ph pj
(cd ph && STORES_GIFTS=1 ../../net_test host $((PORT+7)) 13.4 7 stores > out.txt 2> err.txt &)  # (the presents in the Hub, GIFTS_OFF=1: as it was)
(sleep 0.2; cd pj && STORES_GIFTS=1 ../../net_test join $((PORT+7)) 13 8 stores > out.txt 2> err.txt) &
(cd gh && STORES_GUARD=1 ../../net_test host $((PORT+6)) 10.4 5 stores > out.txt 2> err.txt &)
(sleep 0.2; cd gj && STORES_GUARD=1 ../../net_test join $((PORT+6)) 10 6 stores > out.txt 2> err.txt) &
(cd th && STORES_TAGS=1 ../../net_test host $((PORT+5)) 29.9 3 stores > out.txt 2> err.txt &)
(sleep 0.2; cd tj && STORES_TAGS=1 ../../net_test join $((PORT+5)) 29.5 4 stores > out.txt 2> err.txt) &
(cd h && ../../net_test host $PORT 12 1 stores > out.txt 2> err.txt &)
sleep 0.2
(cd j && ../../net_test join $PORT 11.6 2 stores > out.txt 2> err.txt)
wait
sleep 0.6
for d in h j th tj gh gj ph pj; do echo "== $d"; cat $d/out.txt; grep -iE "FAIL|runtime error|AddressSanitizer|ERROR" $d/err.txt | head -5; done
