#!/bin/bash
# rep.sh <suite> <script> <port> <copies>: one suite several times side by side (already built)
s=$1; r=$2; p=$3; n=$4; B=$HOME/hc; rm -rf $B; mkdir -p $B
# everything in place first, the big programs as links: copying them slowed the running ones down
for k in $(seq $n); do d=$B/k$k; mkdir -p $d; cp $HOME/h3coop-t/test/{$r,*.py} $d/ 2>/dev/null; cp -l $HOME/h3coop-t/test/*_test $d/; sed -i 's/\r$//' $d/*.sh; done
for k in $(seq $n); do d=$B/k$k; (cd $d; bash $r $((p+k*20)) > log 2>&1) & done; wait
for k in $(seq $n); do echo "run $k: $(grep -c ' OK$' $B/k$k/log) ok $(grep -c FAIL $B/k$k/log) fail"; done
