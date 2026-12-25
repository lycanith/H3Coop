#!/bin/bash
# host 58 s; friend A for 37.5 s; then a late friend (a restarted game), then one who only shares the seed
cd "$(dirname "$0")" && rm -rf runS && mkdir -p runS/h runS/j runS/j2 runS/j3 runS/dh runS/dj && cd runS
PORT=${1:-39111}
# beside it: dying, starting over and going back to the Hub together
(cd dh && DEADWAIT_OFF=1 ../../sync_test host $((PORT+5)) 47 5 death > out.txt 2> err.txt &)
(sleep 0.3; cd dj && DEADWAIT_OFF=1 ../../sync_test join $((PORT+5)) 46.5 6 death > out.txt 2> err.txt) &
# L1: whoever dies waits in the Hub and is fetched at the next level (as before they could choose)
mkdir -p lh lj
(cd lh && RUNCHOICE_OFF=1 ../../sync_test host $((PORT+11)) 46 21 wait > out.txt 2> err.txt &)
(sleep 0.3; cd lj && RUNCHOICE_OFF=1 ../../sync_test join $((PORT+11)) 45.5 22 wait > out.txt 2> err.txt) &
# ...they go back in when they choose to; and somebody who joins the lobby 5 s after the run started
mkdir -p ch cj ih ij rh rj rj2
(cd rh && ../../sync_test host $((PORT+17)) 16 27 return > out.txt 2> err.txt &)
(sleep 0.3; cd rj && ../../sync_test join $((PORT+17)) 6 28 return > out.txt 2> err.txt; sleep 3; cd ../rj2 && ../../sync_test join $((PORT+17)) 6.5 29 return2 > out.txt 2> err.txt) &
(cd ch && ../../sync_test host $((PORT+13)) 79 23 choice > out.txt 2> err.txt &)
(sleep 0.3; cd cj && ../../sync_test join $((PORT+13)) 78.5 24 choice > out.txt 2> err.txt &)
(cd ih && ../../sync_test host $((PORT+15)) 33.5 25 mid > out.txt 2> err.txt &)
(sleep 5; cd ij && ../../sync_test join $((PORT+15)) 28 26 mid > out.txt 2> err.txt &)
# both start a run from the Hub, the joiner 1 s later, and 3 s later (the host's level is up by then)
mkdir -p b1h b1j b3h b3j
(cd b1h && BOTH_DELAY=1 ../../sync_test host $((PORT+3)) 21.4 7 both > out.txt 2> err.txt &)
(sleep 0.3; cd b1j && BOTH_DELAY=1 ../../sync_test join $((PORT+3)) 20.9 8 both > out.txt 2> err.txt &)
(cd b3h && BOTH_DELAY=3 ../../sync_test host $((PORT+8)) 21.4 9 both > out.txt 2> err.txt &)
(sleep 0.3; cd b3j && BOTH_DELAY=3 ../../sync_test join $((PORT+8)) 20.9 10 both > out.txt 2> err.txt &)
# the Hub's menus (94-96): one menu for both, the host's weather, each their own class, the lever waits for both
mkdir -p mh mj
(cd mh && ../../sync_test host $((PORT+9)) 16 13 menus > out.txt 2> err.txt &)
(sleep 0.3; cd mj && ../../sync_test join $((PORT+9)) 15.5 14 menus > out.txt 2> err.txt) &
# wounds on enemies: the friend comes 5 s later
mkdir -p wh wj
(cd wh && RUNCHOICE_OFF=1 ../../sync_test host $((PORT+7)) 21.5 11 wounds > out.txt 2> err.txt &)
(sleep 5; cd wj && RUNCHOICE_OFF=1 ../../sync_test join $((PORT+7)) 16 12 wounds > out.txt 2> err.txt) &
(cd h && ../../sync_test host $PORT 60 1 > out.txt 2> err.txt &)
sleep 0.3
(cd j && ../../sync_test join $PORT 37.5 2 > out.txt 2> err.txt)
sleep 2.5
(cd j2 && RUNCHOICE_OFF=1 ../../sync_test join $PORT 9 3 late > out.txt 2> err.txt)
sleep 2.5
(cd j3 && ../../sync_test join $PORT 5.5 4 seed > out.txt 2> err.txt)
sleep 3.5
for i in $(seq 60); do grep -qE "SOME FAILED|ALL OK" ch/out.txt && grep -qE "SOME FAILED|ALL OK" cj/out.txt && break; sleep 0.5; done
for d in h j j2 j3 dh dj lh lj ch cj ih ij rh rj rj2 b1h b1j b3h b3j wh wj mh mj; do echo "== $d"; cat $d/out.txt; grep -iE "FAIL|AddressSanitizer|runtime error" $d/err.txt | head; done
