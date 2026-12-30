#!/bin/bash
# the host leaves four rounds; the friend scoops their copies up in one bundle and loads them, 6 s
cd "$(dirname "$0")" && rm -rf runR && mkdir -p runR/h runR/j && cd runR
PORT=${1:-39801}
(cd h && ../../net_test host "$PORT" 6 1 rounds > out.txt 2> err.txt) &
host=$!
sleep 0.2
failed=0
if ! (cd j && ../../net_test join "$PORT" 5.6 2 rounds > out.txt 2> err.txt); then
    echo "FAIL: rounds joiner exited unsuccessfully"
    failed=1
fi
if ! wait "$host"; then
    echo "FAIL: rounds host exited unsuccessfully"
    failed=1
fi
for d in h j; do echo "== $d"; cat $d/out.txt; grep -iE "FAIL|runtime error|AddressSanitizer|ERROR" $d/err.txt | head -5; done
exit "$failed"
