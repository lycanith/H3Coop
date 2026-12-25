#!/bin/bash
# the shared economy between two games (22.5 s)
cd "$(dirname "$0")" && rm -rf runE && mkdir -p runE/h runE/j runE/h2 runE/j2 runE/h3 runE/j3 && cd runE
PORT=${1:-39301}
(cd h && ../../eco_test host $PORT 19 1 > out.txt 2> err.txt &)
(sleep 0.3; cd j && ../../eco_test join $PORT 18.5 2 > out.txt 2> err.txt &)
# at the same time: three games on one save
mkdir -p c0 c1 c2
for k in 0 1 2; do (sleep 0.$((k*2)); cd c$k && CROWD_ID=$k ../../eco_test $([ $k = 0 ] && echo host || echo join) $((PORT + 3)) 21.3 $((k+7)) crowd > out.txt 2> err.txt) & done
# at the same time: the joiner in the Hub before the host has picked a save
(cd h2 && ../../eco_test host $((PORT + 1)) 20 3 hub > out.txt 2> err.txt &)
# at the same time: a host who doesn't let others use their storage and money
(cd h3 && ../../eco_test host $((PORT + 2)) 22.3 5 guard > out.txt 2> err.txt &)
(sleep 0.2; cd j3 && ../../eco_test join $((PORT + 2)) 21.8 6 guard > out.txt 2> err.txt &)
(sleep 0.2; cd j2 && ../../eco_test join $((PORT + 1)) 19 4 hub > out.txt 2> err.txt)
sleep 3.5
for d in h j h2 j2 h3 j3 c0 c1 c2; do echo "== $d"; cat $d/out.txt; grep -iE "FAIL|AddressSanitizer|runtime error" $d/err.txt | head; done
a=$(grep -h "final page" h/out.txt); b=$(grep -h "final page" j/out.txt)
if [ -n "$a" ] && [ "$a" = "$b" ]; then echo "  both turned the storage at once: both end on the same page ($a)        OK"; else echo "  both turned the storage at once: both end on the same page ($a / $b)  FAIL"; fi
