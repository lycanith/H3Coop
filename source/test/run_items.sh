#!/bin/bash
cd "$(dirname "$0")" && rm -rf runI && mkdir -p runI/s runI/r
PORT=${1:-39555}
(cd runI/s && ../../items_test host $PORT 9 1 > out.txt 2> err.txt &)
sleep 0.2
(cd runI/r && ../../items_test join $PORT 9 2 > out.txt 2> err.txt)
sleep 0.5
cat runI/r/out.txt; grep -iE "FAIL|runtime error|AddressSanitizer" runI/*/err.txt | head
