#!/bin/bash
# ti.sh <port> <job>...: build and run
D=$(dirname "$0"); P=$1; shift; . "$D/suites.sh"
bash $D/tbuild.sh $(programs "$@") && bash $D/one.sh $P "$@"; [ -n "${SHOW:-}" ] && bash -c "$SHOW"; exit 0
