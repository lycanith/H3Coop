#!/bin/bash
# run_meet.sh PORT [online]: joining by code
cd "$(dirname "$0")"; P=$1; pids=()
one() {  # one NAME: both sides follow it, each in its own folder
  local n=$1 d=$PWD/meet-$1 port=$2 url; rm -rf "$d"; mkdir -p "$d/h" "$d/j"
  url=http://127.0.0.1:$port/v1/; [ "$n" = online ] && url=https://h3coop-meet.lycanitha.workers.dev/v1/
  local tp=; [ "$n" = public ] && { ./relay_test turn $((port+500)) & tp=$!; }
  [ "$n" = online ] || { python3 meetpoint.py $port $([ "$n" = public ] && echo $((port+500))) 2>/dev/null & local mp=$!; for i in $(seq 50); do curl -s -m 1 -d '{}' ${url}ctl >/dev/null && break; sleep 0.1; done; }
  case $n in
    wrong|rules|menu|wrist|wcoop|pause|lobby|pages|names) ./meet_test host "$d/h" $url $n > "$d/h.txt" 2>&1;;
    crash) ./meet_test host "$d/h" $url $n > "$d/h.txt" 2>&1 & local a=$!; ./meet_test join "$d/j" $url $n > "$d/j.txt" 2>&1 & local b=$!
           wait $a; ./meet_test host "$d/h" $url $n >> "$d/h.txt" 2>&1; wait $b;;
    crash2) ./meet_test host "$d/h" $url $n > "$d/h.txt" 2>&1 & local a=$!; ./meet_test join "$d/j" $url $n > "$d/j.txt" 2>&1; ./meet_test join "$d/j" $url $n >> "$d/j.txt" 2>&1; wait $a;;
    *) ./meet_test host "$d/h" $url $n > "$d/h.txt" 2>&1 & local a=$!; ./meet_test join "$d/j" $url $n > "$d/j.txt" 2>&1 & wait $! $a;;
  esac
  [ "$n" = online ] || kill $mp $tp 2>/dev/null
}
if [ "$2" = online ]; then list=online; else list=${ONLY:-play title quit crash crash2 crash3 load wrong rules menu wrist wcoop pause public lobby pages names ban}; fi
case " $list " in *" public "*) t=..; [ -d ../third_party/libjuice/src ] || t=${WORKDIR:-$HOME/h3coop-t}; bash $t/test/run_relay.sh "$PWD/relay_test" || echo "  2128: the TURN server for the test wasn't built FAIL";; esac  # (the TURN server for the detour, on this PC)
i=0; for n in $list; do one $n $((P+i)) & pids+=($!); i=$((i+1)); done; wait "${pids[@]}"
for n in $list; do for s in h j; do [ -s meet-$n/$s.txt ] && { echo "== $n, $([ $s = h ] && echo host || echo joiner)"; sed 's/\x1b\[[0-9]*[AK]//g' meet-$n/$s.txt; }; done; done
# nothing that's nobody else's business may be in a log
bad=0
for l in meet-*/*/h3coop.log meet-*/*/h3coop.prev.log; do [ -f "$l" ] || continue
  r=$(dirname "$l")/h3coop-room.txt; grep -qE "Annabel|Bobby" "$l" && bad=1; c=$(sed -n 's/^code=//p' "$r" 2>/dev/null); t=$(sed -n 's/^token=//p' "$r" 2>/dev/null); m=$(sed -n 's/^me=//p' "$r" 2>/dev/null)
  n=$(sed -n 's/^id=//p' "$(dirname "$l")/h3coop-id.txt" 2>/dev/null)
  for w in $c $t $m $n; do grep -qF -- "$w" "$l" && bad=1; done
  grep -qE '[0-9]{1,3}\.[0-9]{1,3}\.[0-9]{1,3}\.[0-9]{1,3}|[0-9a-f]{32}|candidate:|ice-pwd' "$l" && bad=1
done
printf "  %-86s %s\n" "960: no code, token, secret or address in any log" "$([ $bad = 0 ] && echo OK || echo FAIL)"
