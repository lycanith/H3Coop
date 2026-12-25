#!/bin/bash
# three games at once, and beside them four, the last of whom comes 6 s later
cd "$(dirname "$0")" && rm -rf runC && mkdir -p runC && cd runC
PORT=${1:-39871}
crowd() {  # players, port
  local n=$1 p=$2; mkdir -p c$n; cd c$n; local k
  for k in $(seq 0 $((n-1))); do mkdir -p $k; done
  for k in $(seq 0 $((n-1))); do
    ( cd $k; [ $k = 0 ] || sleep 0.$((k*2)); [ $n = 4 ] && [ $k = 3 ] && sleep 5.4
      CROWD_N=$n CROWD_ID=$k timeout 60 ../../../net_test $([ $k = 0 ] && echo host || echo join) $p 23 $((p+k*7)) crowd > out.txt 2> err.txt ) &
  done; wait
}
( crowd 3 $PORT ) & ( crowd 4 $((PORT+3)) ) & wait
for c in c3 c4; do n=$(cat $c/*/out.txt | grep '^gun later' | sort -u | wc -l); [ "$n" = 1 ] && echo "  $c: the pistol has one owner, the same in every game OK" || echo "  $c: the games don't agree whose the pistol is FAIL"; done
for c in c3 c4; do n=$(cat $c/*/out.txt | grep '^cup' | sort -u | wc -l); [ "$n" = 2 ] && ! grep -q 'cup later \(1\|-1\)' $c/*/out.txt && echo "  $c: the cup has one owner, the same in every game OK" || echo "  $c: the games don't agree whose the cup is FAIL"; done
for d in c3/0 c3/1 c3/2 c4/0 c4/1 c4/2 c4/3; do echo "== $d"; cat $d/out.txt; grep -q "ALL OK\|SOME FAILED" $d/out.txt || echo "FAIL: it never finished"; grep -iE "FAIL|runtime error|AddressSanitizer|ERROR" $d/err.txt | head -5; done
