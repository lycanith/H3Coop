# Building H3Coop from source

A new Windows PC: `setup-dev.bat` in the folder above installs everything below. After that, `make_coop.bat` there builds the mod and installs it.

**Just the mod** (Linux or WSL, Android NDK r27), in this folder:

    NDK=$HOME/ndk/android-ndk-r27 bash ./build.sh      # makes out/libh3coop.so and out/libmain.so

`PUBLIC=1`: the version for everybody, where only the menus in the game change settings. `PUBLIC=0`: `h3coop.cfg` counts too (it lists every setting) and single repairs can be switched off, for testing.

`setup.py` and `make_coop.py --no-compile` take them from `../libs`: copy both there.

**The tests** (Linux or WSL; g++, gcc, rsync, python3): the real mod code against a small imitation of the game, mostly two processes with a connection that can lose packets. One compile takes up to 2.7 GB of memory.

    WORK=me bash scripts/quick.sh items gear        # one or a few suites, only what changed is built
    bash scripts/allin.sh                           # everything, then the checks that never ran
    DROP=30 WORK=me bash scripts/quick.sh gear      # with 30 % of the packets lost
    bash scripts/ti.sh 40000 grid eco gear          # build and run, with the loss the suites have by themselves

With lost packets `gear`, `net`, `level`, `stores`, `parts` and `vendo` fail about 1 run in 5 to 10: run them again before looking for a bug. With `DROP=0` a failure is real. The suites are timed, so a busy PC makes checks fail.

| Script in `scripts/` | What it does |
|---|---|
| `suites.sh` | the list of suites, and which program each one needs |
| `tbuild.sh`, `one.sh` | build the test programs; run suites that are built |
| `quick.sh`, `allin.sh`, `ti.sh` | both together, see above |
| `rep.sh`, `offs.sh` | one suite many times; one suite with single repairs of the mod switched off |
| `ran.py` | which checks never ran: they would be green for nothing |
| `ci.sh` | everything on a small machine, for GitHub |
| `venture.sh` | the connection code for `tools/venture.py`, which tries it inside Venture |
