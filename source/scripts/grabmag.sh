#!/bin/bash
# the grabs suite with a magazine in the pistol, N seeds; prints a line per run
cd "$(dirname "$0")/.." && for p in $(seq $1 $2); do GRABS_MAG=1 DROP=0 bash scripts/one.sh $p grabs 2>&1 | grep '#####'; grep -h 'FAIL' ~/h3coop-out/grabs/test/run*/*/out.txt | sort -u; done
