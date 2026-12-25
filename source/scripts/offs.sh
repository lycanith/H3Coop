#!/bin/bash
# offs.sh PORT SUITE VAR...: runs SUITE once with each VAR=1 (the "as it was before" switches) and shows what fails
D=$(dirname "$0"); port=$1 suite=$2; shift 2; n=0
for v in "$@"; do
  n=$((n+1)); mkdir -p ~/h3coop-offs
  env "$v=1" DROP=0 OUT=$HOME/h3coop-offs/$v bash "$D/one.sh" $((port+n*100)) "$suite" > ~/h3coop-offs/$v.txt 2>&1 &
  [ $((n % 4)) = 0 ] && wait
done; wait
for v in "$@"; do
  grep '#####' ~/h3coop-offs/$v.txt | sed "s/^/$v: /"
  grep -h 'FAIL' ~/h3coop-offs/$v/"$suite"/test/run*/*/out.txt ~/h3coop-offs/$v/"$suite".log 2>/dev/null | sort -u | grep -v 'SOME FAILED'
done
exit 0
