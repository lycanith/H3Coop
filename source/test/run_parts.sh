#!/bin/bash
# a gun with a scope
cd "$(dirname "$0")" && rm -rf runP && mkdir -p runP/h runP/j runP/ah runP/aj runP/bh runP/bj && cd runP
PORT=${1:-39901}
(cd h && ../../net_test host $PORT 12.4 1 parts > out.txt 2> err.txt &)
(cd ah && ../../net_test host $((PORT+5)) 13.0 1 attach > out.txt 2> err.txt &)
(cd bh && ATTACH_SWAP=1 ../../net_test host $((PORT+9)) 13.0 1 attach > out.txt 2> err.txt &)
sleep 0.2
(cd aj && ../../net_test join $((PORT+5)) 12.6 2 attach > out.txt 2> err.txt &)
(cd bj && ATTACH_SWAP=1 ../../net_test join $((PORT+9)) 12.6 2 attach > out.txt 2> err.txt &)
(cd j && ../../net_test join $PORT 12 2 parts > out.txt 2> err.txt)
sleep 1.5
for d in h j ah aj bh bj; do echo "== $d"; cat $d/out.txt; grep -iE "FAIL|runtime error|AddressSanitizer|ERROR" $d/err.txt | head -5; done
