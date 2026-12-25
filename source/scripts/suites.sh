# suites.sh: which test programs some suites need, for the other scripts: . suites.sh; programs gear units meet
SUITES="grid eco gear rounds probe net items vendo level stores parts grabs nades loot bags sync host hotdog content crypto actions units meet stand held crowd crowdrun far"
SLOW_UNITS="rack state thread bolt more lids,world48,morelevel"  # (parts of units, each beside the rest: one.sh)
# Some checks look back a minute or two by the clock that starts with Linux: wait until it runs that long
long_enough() { while [ "$(cut -d. -f1 /proc/uptime)" -lt 150 ]; do sleep 2; done; }
programs() {
  local s; for s in "$@"; do case $s in
    gear|rounds|probe|net|vendo|level|stores|parts|grabs|nades|loot|bags|units|crowd) echo net_test;; crowdrun) echo sync_test;; far) echo net_test; echo sync_test;;
    crypto) echo net_crypto_test;; *) echo "${s}_test";; esac; done | sort -u
}
