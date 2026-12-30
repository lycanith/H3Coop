# Building

You need Linux or WSL and the Android NDK r27.

    NDK=$HOME/ndk/android-ndk-r27 bash build.sh

That makes `libh3coop.so` and `libmain.so` in `out/`. Copy them into `../installer/kit/libs`, then run `../installer/kit/setup.bat` to put them into your game. It needs Python.

With `PUBLIC=0` in front, `h3coop.cfg` works too. It has a lot more settings.

To make the .exe files, see [the installer](../installer/README.md).

## The code

`src/h3coop.cpp` includes everything else in `src`. Each file starts with what it's for.
