#!/bin/bash
# the encrypted connection on its own, and the pretend friend's crypto against the mod's: the same bytes for the same secrets
cd "$(dirname "$0")"
./net_crypto_test
./net_crypto_test --kat > kat_c.txt 2>/dev/null
python3 h3crypto.py --kat > kat_py.txt 2>&1
ck() { printf "  %-72s %s\n" "$1" "$([ "$2" = 1 ] && echo OK || echo FAIL)"; }
ck "the pretend friend's handshake and packets: the same bytes as the mod's" $(diff -q kat_c.txt kat_py.txt >/dev/null && [ -s kat_c.txt ] && echo 1)
