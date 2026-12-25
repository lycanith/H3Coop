# Building

You need Linux or WSL and the Android NDK r27.

    NDK=$HOME/ndk/android-ndk-r27 bash build.sh

That makes `libh3coop.so` and `libmain.so` in `out/`. Copy them into `../installer/kit/libs`, then run `../installer/kit/setup.bat` to put them into your game. It needs Python.

With `PUBLIC=0` in front, `h3coop.cfg` works too. It has a lot more settings, for testing.

To make the .exe files, see [the installer](../installer/README.md).

## Tests

They run the real mod against a small fake game, and need g++, gcc, rsync and python3.

    bash scripts/allin.sh                         # everything
    WORK=me bash scripts/quick.sh items gear      # just these suites
    DROP=30 WORK=me bash scripts/quick.sh gear    # losing 30 % of the packets

The tests are timed, so leave the PC alone meanwhile. With lost packets, some fail now and then.

## The code

`src/h3coop.cpp` includes everything else in `src`. Each file starts with what it's for.
