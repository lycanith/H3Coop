#!/usr/bin/env python3
"""
H3Coop: builds the mod and puts it into your game (double-click make_coop.bat).

  1. builds the mod from source/ (in WSL; skipped with --no-compile)
  2. makes install/h3coop.apk from the untouched game in clean/. It's the same for everybody:
     who hosts and who joins is chosen in the game's main menu, under Co-op
  3. makes H3Coop-friend.zip: the mod and its setup without any game files, for a friend who
     only plays; they only have to double-click setup.bat
  4. with --install (or a yes to the question): puts it into Venture
"""
import argparse
import filecmp
import os
import re
import shutil
import subprocess
import sys
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import patch_apk  # noqa: E402
import setup  # noqa: E402

CLEAN = os.path.join(HERE, "clean", "com.rustltd.h3vr2.apk")
OUT = os.path.join(HERE, "install")
KIT_FILES = ["setup.bat", "setup.py", "patch_apk.py", "apk_sign.py", "FRIEND-README.txt"]
KIT_DIRS = ["libs", "signing", "python"]
# Of what is built into the mod, in source/third_party. libjuice's (MPL 2.0) also wants its changes offered: h3coop.patch
LICENSES = ["LICENSE", "monocypher/LICENCE.md", "libjuice/LICENSE", "libjuice/WHERE-FROM.txt", "libjuice/h3coop.patch"]

def run(cmd, **kw):
    return subprocess.run(cmd, capture_output=True, text=True, errors="replace", **kw)

def version():
    with open(os.path.join(HERE, "source", "src", "h3coop.cpp"), encoding="utf-8") as f:
        text = f.read()
    return (re.search(r'#define H3COOP_VERSION "([^"]+)"', text).group(1),
            re.search(r"kProtocol = (\d+)", text).group(1))

def compile_mod():
    """Builds in WSL's own disk (the Android tools are there) and brings the result to libs/."""
    script = r'''
set -e
src=$(wslpath -a "$1")/source; w=$HOME/h3coop-build
rm -rf "$w"; mkdir -p "$w"
cp -r "$src/src" "$src/third_party" "$src/build.sh" "$w/"
sed -i 's/\r$//' "$w/build.sh"
cd "$w"; NDK=${NDK:-$HOME/ndk/android-ndk-r27} bash ./build.sh
cp out/libh3coop.so out/libmain.so "$(wslpath -a "$1")/libs/"
'''
    try:
        r = subprocess.run(["wsl", "bash", "-s", "--", HERE.replace("\\", "/")], input=script.encode(), capture_output=True)
    except FileNotFoundError:
        sys.exit("Building needs Linux for Windows (WSL): double-click setup-dev.bat first. Or use the mod in libs\\ as it is: --no-compile")
    if r.returncode:
        sys.exit("The mod didn't compile:\n" + (r.stdout + r.stderr).decode("utf-8", "replace")[-3000:])

def patch(out, java, *args):
    os.makedirs(os.path.dirname(out), exist_ok=True)
    r = run([sys.executable, os.path.join(HERE, "patch_apk.py"), CLEAN, "--out", out, "--java", java, *args])
    if r.returncode:
        sys.exit(r.stdout + r.stderr)

def check(apk, java):
    """The finished APK: signed the way the game accepts, with this mod in it."""
    r = run([java, "-jar", os.path.join(HERE, "signing", "apksigner.jar"), "verify", "-v", "--min-sdk-version", "21", apk])
    for line in ("v1 scheme (JAR signing): true", "v2 scheme (APK Signature Scheme v2): true",
                 "v3 scheme (APK Signature Scheme v3): false"):
        if line not in r.stdout:
            sys.exit(f"{apk}: wrong signature\n{r.stdout}{r.stderr}")
    with zipfile.ZipFile(apk) as z, zipfile.ZipFile(CLEAN) as c:
        mod = z.read("lib/arm64-v8a/libh3coop.so")
        with open(os.path.join(HERE, "libs", "libh3coop.so"), "rb") as f:
            lib = f.read()
        i = lib.find(patch_apk.CFG_MAGIC)
        if mod[:i] != lib[:i] or mod[i + patch_apk.CFG_SIZE:] != lib[i + patch_apk.CFG_SIZE:]:
            sys.exit(f"{apk}: not this mod")
        if z.read("AndroidManifest.xml") != c.read("AndroidManifest.xml"):
            sys.exit(f"{apk}: the game's version number changed")
        if z.read("lib/arm64-v8a/libmain_orig.so") != c.read("lib/arm64-v8a/libmain.so"):
            sys.exit(f"{apk}: the game's loader isn't in it")

def make_kit():
    out = os.path.join(HERE, "H3Coop-friend.zip")
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
        for f in KIT_FILES:
            z.write(os.path.join(HERE, f), "H3Coop/" + f)
        for f in LICENSES:
            z.write(os.path.join(HERE, "source", "third_party", *f.split("/")), "H3Coop/licenses/" + (f if "/" in f else "And64InlineHook/" + f))
        for d in KIT_DIRS:
            for root, dirs, files in os.walk(os.path.join(HERE, d)):
                dirs[:] = [x for x in dirs if x != "__pycache__"]
                for f in files:
                    if not f.lower().endswith((".apk", ".hdog", ".idsig", ".jks")):
                        p = os.path.join(root, f)
                        z.write(p, "H3Coop/" + os.path.relpath(p, HERE).replace("\\", "/"))
    return out

def install_mine(builds, new):
    if setup.game_running():
        print("H3VR2 is running: quit it, then run this again with --install.")
        return False
    if not builds:
        print("No H3VR2 in Venture here; nothing installed.")
        return False
    _, folder, plan, _, _ = builds[-1]
    apk = os.path.join(folder, f"{setup.PKG}.apk")
    if os.path.getsize(apk) == os.path.getsize(new) and filecmp.cmp(apk, new, shallow=False):
        print("Venture already has this version.")
        setup.clean_old()
        return True
    back = os.path.join(HERE, "old", "installed-before-" + version()[0])
    if not os.path.isdir(back):
        os.makedirs(back)
        shutil.copy2(apk, back)
        shutil.copy2(os.path.join(folder, "plan.json"), back)
    setup.install(new, folder, plan)
    setup.clean_old()
    print(f"Installed in Venture. What was there before is in {back}")
    return True

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--no-compile", action="store_true", help="use the mod in libs/ as it is")
    ap.add_argument("--install", action="store_true", help="put your version into Venture without asking")
    ap.add_argument("--no-install", action="store_true")
    a = ap.parse_args()
    store = setup.store_builds()
    if store:
        setup.clean_apk(store[-1][1], store[-1][2])  # (after a game update, clean/ gets the new one)
    if not os.path.isfile(CLEAN):
        sys.exit("There's no untouched copy of the game in clean\\. Reinstall H3VR2 from the Meta store in Venture, then run this again.")
    ver, proto = version()
    print(f"H3Coop {ver} (protocol {proto})")
    java = setup.find_java()
    if not a.no_compile:
        print("building the mod...")
        compile_mod()
    print("putting it into a copy of the game...")
    new = os.path.join(OUT, "h3coop.apk")
    patch(new, java)
    check(new, java)
    print(f"\nYours:                {new}")
    print(f"For a friend's setup: {make_kit()}  (no game files in it)")
    finish(a, new, ver)

def finish(a, new, ver):
    if a.install or (not a.no_install and input("\nPut your version into Venture now? [y/n]: ").lower().startswith("y")):
        install_mine(setup.find_builds(), new)
    print(f"\nEverybody needs this version ({ver}): older ones can't talk to it.")

if __name__ == "__main__":
    main()
