#!/usr/bin/env python3
"""
H3Coop: gets a Windows 11 PC ready to change the mod (double-click setup-dev.bat).
Run it as often as you like: it only does what isn't done yet.

  1. Linux for Windows (WSL). Without one, it makes its own small Ubuntu, named H3Coop
  2. the build tools in it, and the Android NDK r27
  3. a copy of your own untouched game in clean/
  4. builds the mod and runs all its tests
"""
import ctypes
import hashlib
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import make_coop  # noqa: E402
import setup  # noqa: E402

DISTRO = "H3Coop"
UBUNTU = "https://cloud-images.ubuntu.com/wsl/releases/24.04/current/"
ROOTFS = "ubuntu-noble-wsl-amd64-wsl.rootfs.tar.gz"
PACKAGES = "g++ rsync python3 curl unzip ca-certificates"
SUITES = "grid eco gear rounds probe net items vendo level stores parts sync host hotdog content"
NDK = r'''
set -e
d=$HOME/ndk; mkdir -p "$d"; cd "$d"
[ -f android-ndk-r27/source.properties ] && exit 0
z=android-ndk-r27-linux.zip
curl -fL --retry 5 -C - -o $z https://dl.google.com/android/repository/$z || { rm -f $z; curl -fL --retry 5 -o $z https://dl.google.com/android/repository/$z; }
echo "5e5cd517bdb98d7e0faf2c494a3041291e71bdcc  $z" | sha1sum -c - || { rm -f $z; exit 1; }
echo "unpacking..."
rm -rf unpack; unzip -q $z -d unpack; mv unpack/android-ndk-r27 .; rm -rf unpack $z
'''

def step(n, text):
    print(f"\n[{n}/4] {text}", flush=True)

def quiet(*cmd):
    env = dict(os.environ, WSL_UTF8="1")
    return subprocess.run(cmd, capture_output=True, env=env, stdin=subprocess.DEVNULL)

def linux(script, *args, user=None):
    """Runs a bash script in WSL with its output on screen; True if it worked."""
    cmd = ["wsl"] + (["-u", user] if user else []) + ["bash", "-s", "--", *args]
    return subprocess.run(cmd, input=script.replace("\r\n", "\n").encode()).returncode == 0

def usable():
    """The Linux that plain `wsl` starts can install what we need."""
    return quiet("wsl", "bash", "-c", "command -v apt-get").returncode == 0

def distros():
    r = quiet("wsl", "--list", "--quiet")
    return [x.strip() for x in r.stdout.decode("utf-8", "replace").replace("\0", "").splitlines() if x.strip()] if r.returncode == 0 else []

def make_linux():
    if quiet("wsl", "--version").returncode:
        print("Windows needs its Linux part (WSL) first. Say yes when Windows asks for permission.")
        rc = ctypes.windll.shell32.ShellExecuteW(None, "runas", "wsl.exe", "--install --no-distribution", None, 1)
        if rc <= 32:
            sys.exit("Windows didn't allow it. Run setup-dev.bat again and choose Yes.")
        sys.exit("When the other window is finished: RESTART WINDOWS, then double-click setup-dev.bat again.")
    others = distros()
    if DISTRO not in others:
        base = os.path.join(os.environ["LOCALAPPDATA"], "H3Coop-wsl")
        os.makedirs(base, exist_ok=True)
        tar = os.path.join(base, ROOTFS)
        sums = subprocess.run(["curl.exe", "-fsSL", UBUNTU + "SHA256SUMS"], capture_output=True, text=True).stdout
        want = re.search(r"^([0-9a-f]{64}) [ *]" + re.escape(ROOTFS) + "$", sums, re.M)
        if not want:
            sys.exit("Couldn't reach ubuntu.com. Check your internet connection and run this again.")
        print("Downloading Ubuntu (about 340 MB)...")
        if subprocess.run(["curl.exe", "-fL", "--retry", "5", "-o", tar, UBUNTU + ROOTFS]).returncode:
            sys.exit("The download stopped. Run this again.")
        with open(tar, "rb") as f:
            if hashlib.file_digest(f, "sha256").hexdigest() != want.group(1):
                os.remove(tar)
                sys.exit("The download was damaged. Run this again.")
        r = quiet("wsl", "--import", DISTRO, os.path.join(base, "disk"), tar)
        if r.returncode:
            print((r.stdout + r.stderr).decode("utf-8", "replace").replace("\0", "").strip())
            sys.exit("Windows couldn't start Linux. Restart Windows and run this again. If it still fails,\n"
                     "turn on virtualization (Intel VT-x or AMD SVM) in your PC's BIOS.")
        os.remove(tar)
    if not usable():  # another Linux is the standard one, and can't be used (Docker's, for example)
        if others and not input(f"Make '{DISTRO}' the Linux that the 'wsl' command starts? [y/n]: ").lower().startswith("y"):
            sys.exit("The build needs that. To do it yourself later: wsl --set-default " + DISTRO)
        quiet("wsl", "--set-default", DISTRO)
        if not usable():
            sys.exit("Linux doesn't start. Restart Windows and run this again.")

def main():
    print("H3Coop: setting up for changing the mod.")
    print("The first time needs about 1.1 GB of downloads and 6 GB of disk space.")
    step(1, "Linux for Windows (WSL)")
    if not usable():
        make_linux()
    print("ready")

    step(2, "build tools and Android NDK r27")
    have = ("command -v g++ && command -v rsync && command -v python3 && "
            "{ [ -f ~/ndk/android-ndk-r27/source.properties ] || { command -v curl && command -v unzip; }; }")
    if quiet("wsl", "bash", "-c", have).returncode:
        if not linux(f"export DEBIAN_FRONTEND=noninteractive; apt-get update -q && apt-get install -yq {PACKAGES} </dev/null", user="root"):
            sys.exit("The build tools couldn't be installed. Check your internet connection and run this again.")
    if not linux(NDK):
        sys.exit("The Android NDK couldn't be installed. Run this again.")
    print("ready")

    step(3, "your game")
    builds = setup.store_builds()
    if not builds:
        print("No complete H3VR2 in Venture yet. Install it from the Meta store in Venture before you play.")
    elif setup.clean_apk(builds[-1][1], builds[-1][2]):
        print(f"ready: build {builds[-1][2].get('version')}")
    else:
        print("Your game already has a mod in it. Reinstall H3VR2 from the Meta store in Venture,")
        print("then run this again.")

    step(4, "building the mod and testing it (about 2 minutes)")
    make_coop.compile_mod()
    print("the mod is built")
    r = quiet("wsl", "bash", "-c", f'cd "$(wslpath -a "$1")/source" && bash scripts/ti.sh 40000 {SUITES}', "-", HERE.replace("\\", "/"))
    out = r.stdout.decode("utf-8", "replace")
    print(out)
    ran = re.findall(r"^##### \w+: (\d+) ok, (\d+) fail, san (\d+)", out, re.M)
    if len(ran) != len(SUITES.split()) or any(ok == "0" for ok, _, _ in ran):
        print(r.stderr.decode("utf-8", "replace")[-2000:])
        sys.exit("Not every test ran. What went wrong is above.")
    if any(f != "0" or s != "0" for _, f, s in ran):
        print("Some checks failed. 'gear' and 'net' do that about 1 time in 10: run this again first.")
    else:
        print("All tests pass.")
    print("\nDone. To play: setup.bat. To change the mod: source\\BUILD.md, and make_coop.bat to build it.")

if __name__ == "__main__":
    rc = 0
    try:
        main()
    except SystemExit as e:
        rc = e.code if isinstance(e.code, int) else 1
        if e.code and not isinstance(e.code, int):
            print("\n" + e.code)
    except Exception as e:
        print("\nSomething went wrong:", e)
        rc = 1
    if "--no-wait" not in sys.argv:
        input("\nPress Enter to close...")
    sys.exit(rc)
