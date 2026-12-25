#!/bin/bash
# libjuice for Android (arm64), as the mod's build.sh builds everything else, and for this PC's tests
set -e
SRC=$(realpath "$1")
HERE=$(realpath "$(dirname "$0")")
OUT=${2:-$HOME/h3coop-juice}
NDK=${NDK:-$HOME/ndk/android-ndk-r27}
B=$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin
FLAGS="-O2 -fPIC -fvisibility=hidden -pthread -DUSE_NETTLE=0 -DJUICE_STATIC -Wno-address-of-packed-member -I$SRC/include/juice -I$SRC/include"
mkdir -p "$OUT/android" "$OUT/linux"
build() { # folder, compiler, archiver, more flags
    local d=$1 cc=$2 ar=$3; shift 3
    rm -f "$d"/*.o "$d/libjuice.a"
    for f in "$SRC"/src/*.c; do $cc $FLAGS "$@" -c "$f" -o "$d/$(basename "$f" .c).o" & done
    wait
    # On Android libjuice makes its random numbers from the clock
    if [ "$cc" != gcc ]; then
        for f in random udp; do $cc $FLAGS "$@" -U__ANDROID__ -c "$SRC/src/$f.c" -o "$d/$f.o"; done
    fi
    $ar rcs "$d/libjuice.a" "$d"/*.o
}
build "$OUT/android" "$B/aarch64-linux-android29-clang" "$B/llvm-ar" -DNO_SERVER
build "$OUT/linux" gcc ar
# does it link as part of a library, with nothing missing?
"$B/aarch64-linux-android29-clang" -shared -Wl,--no-undefined -Wl,--whole-archive "$OUT/android/libjuice.a" -Wl,--no-whole-archive -o "$OUT/android/probe.so" -llog
"$B/llvm-strip" "$OUT/android/probe.so"
"$B/aarch64-linux-android29-clang" -O2 $FLAGS -DNO_TURN_SERVER "$HERE/peer.c" "$OUT/android/libjuice.a" -o "$OUT/android/peer"
gcc -O2 $FLAGS "$HERE/peer.c" "$OUT/linux/libjuice.a" -o "$OUT/linux/peer"
echo "android: libjuice.a $(stat -c %s "$OUT/android/libjuice.a") bytes; alone as a library, stripped: $(stat -c %s "$OUT/android/probe.so")"
file -b "$OUT/android/probe.so" 2>/dev/null | cut -c1-90 || true
for f in getrandom getifaddrs; do "$B/llvm-nm" -D --undefined-only "$OUT/android/probe.so" | grep -q " $f" || { echo "WRONG: doesn't use $f"; exit 1; }; done
echo "needs from the system: $("$B/llvm-nm" -D --undefined-only "$OUT/android/probe.so" | awk '{print $2}' | sed 's/@.*//' | sort | tr '\n' ' ')"
