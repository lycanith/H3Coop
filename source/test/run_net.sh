#!/bin/bash
# host 15 s; friend from 0.3 to ~10.5 s; then the friend's game "restarts" (a new session) at ~11 s
cd "$(dirname "$0")" && rm -rf runN && mkdir -p runN/h runN/j runN/j2 && cd runN
PORT=${1:-39901}
(cd h && ../../net_test host $PORT ${HOST_SECS:-21} 1 > out.txt 2> err.txt &)
sleep 0.3
(cd j && ../../net_test join $PORT 15.5 2 > out.txt 2> err.txt)
sleep 0.5
(cd j2 && ../../net_test join $PORT ${LATE_SECS:-3.5} 3 late > out.txt 2> err.txt)
sleep 1.5
for d in h j j2; do echo "== $d"; cat $d/out.txt; grep -iE "FAIL|runtime error|AddressSanitizer|ERROR" $d/err.txt | head -5; done
