#!/bin/bash
# venture.sh OUT.so: test/venture_probe.c and libjuice as the mod builds it, for Venture
set -e
cd "$(dirname "$0")/.."
O=$(mktemp -d); trap 'rm -rf "$O"' EXIT
CC=${NDK:-$HOME/ndk/android-ndk-r27}/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android29-clang
F="-O2 -fPIC -pthread -DUSE_NETTLE=0 -DJUICE_STATIC -w -include src/juice_venture.h -Ithird_party/libjuice/include/juice -Ithird_party/libjuice/include"
[ -z "$PROBE_OLD" ] || F=${F/-include src\/juice_venture.h/}  # (as it was in 0.43.0: has to fail)
for f in third_party/libjuice/src/*.c; do
  case $f in */random.c|*/udp.c) more=-U__ANDROID__;; *) more=;; esac
  $CC $F $more -c "$f" -o "$O/$(basename "$f" .c).o" &
done
wait
$CC $F -shared -Wl,--no-undefined -Wl,--wrap=sendto test/venture_probe.c "$O"/*.o -llog -o "$O/probe.so"
cp "$O/probe.so" "$1"
