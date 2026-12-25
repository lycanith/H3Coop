#!/bin/bash
SRC=${SRC:-$(cd "$(dirname "$0")/.." && pwd)}
W=${WORKDIR:-$HOME/h3coop-t}; mkdir -p $W; rsync -a --delete --exclude .git --exclude "*_test" --exclude "*.build.txt" --exclude "*.o" --exclude "*.sum" "$SRC"/ $W/ 2>/dev/null || { rm -rf $W; mkdir -p $W; cp -r "$SRC"/. $W/; rm -rf $W/.git; }
cd $W/test; p=()
[ monocypher.o -nt ../third_party/monocypher/monocypher.c ] || gcc -O2 -c ../third_party/monocypher/monocypher.c -o monocypher.o || { echo "== monocypher"; exit 1; }
bash ../scripts/juice.sh .. || { echo "== libjuice"; exit 1; }
# one compile takes up to 2.7 GB (more at once are killed for lack of memory): only as many at once as fit (JOBS=n: that many)
J=${JOBS:-$(awk '/MemAvailable/{n=int($2/2500000); print n<1?1:n}' /proc/meminfo)}
# what a test program is made of hasn't changed since it was built: it stays (KEEP=0: build anyway)
sum=$(cat ../src/* *.inc stub/* ../scripts/tbuild.sh 2>/dev/null | cksum | tr -d " ")
# -O0: builds in half the time of -O1, and the checks for memory faults are the same
for t in "$@"; do k=$sum.$(cksum < $t.cpp | tr -d " "); [ "$KEEP" != 0 ] && [ -x $t ] && [ "$(cat $t.sum 2>/dev/null)" = "$k" ] && { echo "$t built (nothing changed)"; continue; }; rm -f $t $t.sum; while [ "$(jobs -rp | wc -l)" -ge "$J" ]; do wait -n; done; (g++ -std=c++17 -g1 ${OPT:--O0} -fsanitize=address,undefined -fno-omit-frame-pointer -w -Istub -DJUICE_STATIC -I../third_party/libjuice/include -o $t $t.cpp monocypher.o $HOME/h3coop-juice-test/libjuice.a -ldl -lpthread > $t.build.txt 2>&1 && { echo "$t built"; echo "$k" > $t.sum; } || { echo "== $t"; grep -m14 -E 'error' $t.build.txt; }) & done; wait
