#!/bin/bash
# the two turn the pages of the same vending machine and scroll its lists, one after the other and at once
cd "$(dirname "$0")" && rm -rf runV && mkdir -p runV/h runV/j runV/lh runV/lj runV/bh runV/bj && cd runV
PORT=${1:-39701}
(cd h && ../../net_test host $PORT 37 1 vendo > out.txt 2> err.txt &)
(cd lh && VENDO_LATE=1 ../../net_test host $((PORT+1)) 9 3 vendo > out.txt 2> err.txt &)
(sleep 4.2; cd lj && VENDO_LATE=1 ../../net_test join $((PORT+1)) 4.2 4 vendo > out.txt 2> err.txt) &
(cd bh && VENDO_LATE=1 VENDO_HUB=1 ../../net_test host $((PORT+2)) 9 5 vendo > out.txt 2> err.txt &)
(sleep 4.2; cd bj && VENDO_LATE=1 VENDO_HUB=1 ../../net_test join $((PORT+2)) 4.2 6 vendo > out.txt 2> err.txt) &
sleep 0.2
(cd j && ../../net_test join $PORT 36.9 2 vendo > out.txt 2> err.txt)
sleep 0.6
for d in h j lh lj bh bj; do echo "== $d"; cat $d/out.txt; grep -iE "FAIL|runtime error|AddressSanitizer|ERROR" $d/err.txt | head -5; done
