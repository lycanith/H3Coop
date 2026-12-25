#!/bin/bash
# the fake friend echoing the host of the gear scenario
cd "$(dirname "$0")" && rm -rf runP && mkdir -p runP && cd runP
PORT=${1:-39901}
(timeout 9 python3 -u ../h3coop_probe.py --connect 127.0.0.1 --port $PORT --echo --delay 1 > probe.txt 2>&1 &)
../net_test host $PORT 9 1 echo > out.txt 2> err.txt
head -1 out.txt; tail -2 probe.txt; grep -iE "runtime error|AddressSanitizer" err.txt | head -5
ck() { printf "  %-70s %s\n" "$1" "$([ "$2" = 1 ] && echo OK || echo FAIL)"; }
ck "probe: speaks this version of the protocol" $(grep -q "game: role" probe.txt && ! grep -qE "protocol v|older mod|Traceback" probe.txt && echo 1)
ck "probe: the host's gun comes back as a copy" $(grep -qE "is here \(real\)" err.txt && echo 1)
ck "probe: so do its shots and sounds" $(grep -qE "^host \(gear\): projectiles ([1-9][0-9]*), flashes [0-9]+, sounds ([5-9]|[1-9][0-9])" out.txt && echo 1)
ck "probe: no shared save, said once" $([ $(grep -c "can't share your economy" err.txt) -le 1 ] && echo 1)
