#!/bin/sh
set -e
NDK=${NDK:?set NDK to your Android NDK r27 folder}
CXX=$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android29-clang++
mkdir -p out
# Monocypher (encryption, net.inc) is C and its own object: its names would clash with ours
${CXX%++} -c -fPIC -O2 -fvisibility=hidden -Wall third_party/monocypher/monocypher.c -o out/monocypher.o
# libjuice (finding the way to the friend, meet.inc) is C too, and MPL-2.0 (what we changed: its WHERE-FROM.txt)
JUICE="-include src/juice_venture.h -O2 -fPIC -fvisibility=hidden -pthread -DUSE_NETTLE=0 -DJUICE_STATIC -DNO_SERVER -Wno-address-of-packed-member -Ithird_party/libjuice/include/juice -Ithird_party/libjuice/include"
rm -rf out/juice; mkdir -p out/juice
for f in third_party/libjuice/src/*.c; do
  case $f in */random.c|*/udp.c) more=-U__ANDROID__;; *) more=;; esac
  ${CXX%++} -c $JUICE $more $f -o out/juice/$(basename $f .c).o &
done
wait
[ "$(ls out/juice/*.o | wc -l)" = "$(ls third_party/libjuice/src/*.c | wc -l)" ] || { echo "libjuice did not build"; exit 1; }
# PUBLIC=1: the version for everybody (settings only in the game). 0: ours, for testing
PUBLIC=${PUBLIC:-1}
[ "$PUBLIC" = 1 ] && KIND=-DH3COOP_PUBLIC || KIND=
$CXX -shared -fPIC -O2 -std=c++17 $KIND -fvisibility=hidden -fno-exceptions -fno-rtti -DJUICE_STATIC -Ithird_party/libjuice/include \
  -Wall -Wno-unused-function -static-libstdc++ \
  -Wl,-soname,libh3coop.so -Wl,--gc-sections -Wl,--exclude-libs,ALL -Wl,-z,max-page-size=16384 \
  src/h3coop.cpp third_party/And64InlineHook.cpp out/monocypher.o out/juice/*.o -llog -ldl -o out/libh3coop.so
$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip --strip-unneeded out/libh3coop.so
ls -la out/libh3coop.so
# the loader starts an update instead of the mod in the game's file, if it's newer than this: update_rules.h
OWN=-DOWN_VERSION=\"$(sed -n 's/^#define H3COOP_VERSION "\([0-9.]*\)".*/\1/p' src/h3coop.cpp)\"
$CXX -shared -fPIC -O2 -std=c++17 $OWN -fvisibility=hidden -fno-exceptions -fno-rtti -Wall \
  -Wl,-soname,libmain.so -Wl,-z,max-page-size=16384 src/libmain_shim.cpp out/monocypher.o -nostdlib++ -llog -ldl -o out/libmain.so
$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip --strip-unneeded out/libmain.so
ls -la out/libmain.so
# The one for a real Quest: takes the save over and waits for the mod (libmain_shim.cpp)
$CXX -shared -fPIC -O2 -std=c++17 $OWN -DHEADSET -fvisibility=hidden -fno-exceptions -fno-rtti -Wall \
  -Wl,-soname,libmain.so -Wl,-z,max-page-size=16384 src/libmain_shim.cpp out/monocypher.o -nostdlib++ -llog -ldl -landroid -o out/libmain-headset.so
$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip --strip-unneeded out/libmain-headset.so
ls -la out/libmain-headset.so
