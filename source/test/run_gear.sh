#!/bin/bash
# the host fires and hands over a loaded gun, 12 s (from 9 s on: things on belts may be taken, 134)
cd "$(dirname "$0")" && rm -rf runG && mkdir -p runG/h runG/j && cd runG
PORT=${1:-39701}
(cd h && ../../net_test host "$PORT" 12 1 gear > out.txt 2> err.txt) &
host=$!
sleep 0.2
failed=0
if ! (cd j && ../../net_test join "$PORT" 11.8 2 gear > out.txt 2> err.txt); then
    echo "FAIL: gear joiner exited unsuccessfully"
    failed=1
fi
if ! wait "$host"; then
    echo "FAIL: gear host exited unsuccessfully"
    failed=1
fi
for d in h j; do echo "== $d"; cat $d/out.txt; grep -iE "FAIL|runtime error|AddressSanitizer|ERROR" $d/err.txt | head -5; done
exit "$failed"
