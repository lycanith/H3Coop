#!/bin/bash
# three games, the last one far away (300 ms there and back, uneven): do the two near ones feel it?
cd "$(dirname "$0")" && rm -rf runF && mkdir -p runF && cd runF
PORT=${1:-39951}
play() {  # folder, program, part, seconds, ms one way, port
  local d=$1 p=$6 k q; mkdir -p $d/0 $d/1 $d/2; cd $d
  python3 ../../lagproxy.py $((p+1)) $p $5 20 & local px=$!
  for k in 0 1 2; do q=$p; [ $k = 2 ] && q=$((p+1))
    ( cd $k; [ $k = 0 ] || sleep 0.$((k*3))
      DROP=0 CROWD_N=3 CROWD_ID=$k timeout 60 ../../../$2 $([ $k = 0 ] && echo host || echo join) $q $4 $((p+k*7)) $3 > out.txt 2> err.txt ) &
  done; wait $(jobs -p | grep -v "^$px$"); kill $px; }
( play gun0 net_test far 18 0 $PORT ) & ( play gun150 net_test far 18 150 $((PORT+2)) ) &
( play hit0 sync_test crowdfar 21.5 0 $((PORT+4)) ) & ( play hit150 sync_test crowdfar 21.5 150 $((PORT+6)) ) & wait
for d in */?; do echo "== $d"; cat $d/out.txt | grep -v "^saw\|^hit\|^did"; grep -q "ALL OK\|SOME FAILED" $d/out.txt || echo "FAIL: it never finished"; grep -iE "FAIL|runtime error|AddressSanitizer|ERROR" $d/err.txt | head -5; done
for c in hit0 hit150; do [ "$(grep -h "^same far:" $c/*/out.txt | sort -u | wc -l)" = 1 ] && echo "  $c: every game has the same enemies, hurt the same OK" || { echo "  $c: the games don't agree about the enemies FAIL"; grep -H "^same far:" $c/*/out.txt; }; done
python3 ../far_sum.py gun0 gun150; python3 ../far_sum.py hit0 hit150
