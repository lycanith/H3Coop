#!/bin/bash
# three games in one run, and beside them four
cd "$(dirname "$0")" && rm -rf runK && mkdir -p runK && cd runK
PORT=${1:-39891}
crowd() {  # players, port, part, seconds, folder
  local n=$1 p=$2 part=${3:-crowd} secs=${4:-43.5} k; mkdir -p ${5:-k$n}; cd ${5:-k$n}; for k in $(seq 0 $((n-1))); do mkdir -p $k; done
  for k in $(seq 0 $((n-1))); do
    ( cd $k; [ $k = 0 ] || sleep 0.$((k*2))
      CROWD_N=$n CROWD_ID=$k timeout 90 ../../../sync_test $([ $k = 0 ] && echo host || echo join) $p $secs $((p+k*7)) $part > out.txt 2> err.txt ) &
  done; wait
}
( crowd 3 $PORT ) & ( crowd 4 $((PORT+3)) ) & ( crowd 3 $((PORT+6)) crowdquit 27.5 q3 ) & wait
k=0; for l in 0.05 0.15 0.4; do ( SEEN_LATE=$l crowd 4 $((PORT+k)) crowdlate $([ "${DROP:-0}" = 0 ] && echo 9 || echo 13) l$l ) & k=$((k+1)); done; wait
for d in k3/0 k3/1 k3/2 k4/0 k4/1 k4/2 k4/3 q3/0 q3/1 q3/2 l*/?; do echo "== $d"; cat $d/out.txt; grep -q "ALL OK\|SOME FAILED" $d/out.txt || echo "FAIL: it never finished"; grep -iE "FAIL|runtime error|AddressSanitizer|ERROR" $d/err.txt | head -5; done
for c in k3 k4; do for w in "first level" "hurt" "host gone" "between joiners" "second level" "host back" "hurt again"; do
  m=$(grep -h "^same $w:" $c/*/out.txt | sort -u | wc -l); [ "$m" = 1 ] && echo "  $c, $w: every game has the same enemies, hurt the same OK" || { echo "  $c, $w: the games don't agree about the enemies FAIL"; grep -H "^same $w:" $c/*/out.txt; }; done; done
for w in three two; do m=$(grep -h "^same $w:" q3/*/out.txt | sort -u | wc -l); [ "$m" = 1 ] && echo "  somebody quits, $w: the same enemies in every game OK" || { echo "  somebody quits, $w: the games don't agree FAIL"; grep -H "^same $w:" q3/*/out.txt; }; done
for l in l*; do m=$(grep -h "^same late:" $l/*/out.txt | sort -u | wc -l); [ "$m" = 1 ] && echo "  3105: the host is seen ${l#l} s late: every game has the same enemies, hurt the same OK" || { echo "  3105: the host is seen ${l#l} s late: the games don't agree about the enemies FAIL"; grep -H "^same late:" $l/*/out.txt; }; done
