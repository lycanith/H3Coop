"""Tries the cleaning-up in setup.py (clean_old) on made-up folders. Nothing real is touched.

    python installer/test/setup_test.py"""
import json, os, struct, subprocess, sys, tempfile, time, zipfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "kit"))
import setup

ROOT = setup.HERE

bad = []

def check(ok, what):
    print(f"  {what:<90} {'OK' if ok else 'FAIL'}")
    if not ok:
        bad.append(what)

def put(path, data=b"x"):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(data)
    return path

def get(path):
    with open(path, "rb") as f:
        return f.read()

# ==== the game or only Venture? ====
run = 'runs "C:\\x\\venture-runtime.exe" "--game" "C:\\x\\games\\%s\\1" "--package" "%s" "--account" "local"'
game, other = run % (setup.PKG, setup.PKG), run % ("com.other", "com.other")
check(setup.is_game(game), "the game is running")
check(not setup.is_game(game + ' "--prepare" "--log" "x"') and not setup.is_game(other), "Venture preparing the game, or another game: not H3VR2")
with tempfile.TemporaryDirectory() as t:
    new, old = put(os.path.join(t, "a.new"), b"new"), put(os.path.join(t, "a"), b"old")
    if os.name == "nt":
        with open(old, "rb"):
            try:
                setup.swap(new, old)
                said = ""
            except SystemExit as e:
                said = str(e.code)
        check("in use" in said and get(old) == b"old" and not os.path.exists(new), "a file in use: said, and nothing changed")
        put(new, b"new")
    setup.swap(new, old)
    check(get(old) == b"new" and not os.path.exists(new), "a free one is swapped")

with tempfile.TemporaryDirectory() as t:
    kit, local = os.path.join(t, "kit"), os.path.join(t, "local")
    setup.HERE, setup.MINE = kit, os.path.join(kit, "my-setup.json")
    os.environ["LOCALAPPDATA"] = local
    files = os.path.join(local, "Venture", "data", "users", "abc", setup.PKG, "external-data", "files")
    before = (b"# H3Coop settings. Edit, save, then restart the game.\r\n# mode: host (you wait), join, off\r\nmode=join\r\n"
              b"# host: the host's IP address\r\n host = 192.0.2.1 \r\n# port: UDP port\r\nport=27777\r\n")
    rest = b"# sync_seed: the host's run\r\nsync_seed=0\r\n# mine, host and mode\r\nshow_items=0\nghost_style=cyan"
    cfg = put(os.path.join(files, "h3coop.cfg"), before + rest)
    save = put(os.path.join(files, "SaveData", "save"), b"save")
    back = put(os.path.join(files, "h3coop-backup", "save"), b"backup")
    put(setup.MINE, json.dumps({"role": "join", "host": "192.0.2.1", "java": "C:\\java.exe"}).encode())
    game = put(os.path.join(local, "Venture", "game", "footlong.base.hdog"), b"game data")
    link = os.path.join(kit, "install", "friend", setup.PKG, "footlong.base.hdog")
    os.makedirs(os.path.dirname(link))
    os.link(game, link)
    old = [put(os.path.join(kit, *p)) for p in (["host.txt"], ["install", "h3coop-host.apk"], ["install", "h3coop-join.apk"],
                                                ["install", "friend", "h3coop-join.apk"])]
    keep = put(os.path.join(kit, "install", "h3coop-mine.apk"))
    zipped = os.path.join(kit, "H3Coop-friend.zip")
    with zipfile.ZipFile(zipped, "w") as z:
        z.writestr("H3Coop/host.txt", "192.0.2.1\n")
    setup.clean_old()
    check(get(cfg) == b"# H3Coop settings. Edit, save, then restart the game.\r\n" + rest, "h3coop.cfg: mode, host and port are gone, every other byte is as it was")
    check(json.loads(get(setup.MINE)) == {"java": "C:\\java.exe"}, "my-setup.json: role and address gone, Java stays")
    check(not any(map(os.path.exists, old + [zipped, os.path.join(kit, "install", "friend")])), "the old APKs, the friend's folder and the kit with an address are gone")
    check(get(save) == b"save" and get(back) == b"backup", "saves and their backups are untouched")
    check(get(game) == b"game data" and os.path.exists(keep), "the game's data and the new APK stay")
    with zipfile.ZipFile(zipped, "w") as z:
        z.writestr("H3Coop/setup.bat", "")
    own = put(os.path.join(kit, "install", "friend", setup.PKG, "footlong.base.hdog"), b"a copy of its own")
    was = os.stat(cfg).st_mtime_ns
    setup.clean_old()
    check(os.path.exists(zipped) and os.path.exists(own) and os.stat(cfg).st_mtime_ns == was, "a second time: nothing to do, the new kit and a real copy of the data stay")
    put(setup.MINE, b"not json")
    os.remove(cfg)
    put(zipped, b"broken")
    setup.clean_old()
    check(True, "broken or missing files: goes on")
    # ==== signing without Java (apk_sign.py), looked at by apksigner where there's a Java ====
    apk, out, keys = os.path.join(t, "a b é.apk"), os.path.join(t, "signed.apk"), os.path.join(t, "keys")
    os.makedirs(keys)
    long = "assets/" + "x" * 90 + "é.bin"
    with zipfile.ZipFile(apk, "w") as z:
        z.writestr("AndroidManifest.xml", b"\0" * 100)
        setup.patch_apk.aligned_write(z, zipfile.ZipInfo("lib/arm64-v8a/libx.so"), os.urandom(2500000), False)
        setup.patch_apk.aligned_write(z, zipfile.ZipInfo(long), b"long name", True)
    said = setup.patch_apk.with_java(apk, out, os.path.join(t, "java.exe"))
    check(bool(said) and not os.path.exists(out), "a Java that doesn't work is noticed")
    began = time.time()
    setup.patch_apk.apk_sign.sign(apk, out, keys)
    with zipfile.ZipFile(out) as z:
        info = z.getinfo("lib/arm64-v8a/libx.so")
        with open(out, "rb") as f:
            f.seek(info.header_offset + 26)
            at = info.header_offset + 30 + sum(struct.unpack("<HH", f.read(4)))
        check(z.testzip() is None and z.read(long) == b"long name" and at % 16384 == 0, f"signed without Java in {time.time() - began:.1f} s, libraries still at 16 KB")
    java = setup.patch_apk.venture_java() or os.environ.get("JAVA")
    if java:
        def verify(sdk, path=out):
            r = subprocess.run([java, "-jar", os.path.join(ROOT, "signing", "apksigner.jar"), "verify", "-v", "--min-sdk-version", str(sdk), "--max-sdk-version", str(sdk), path], capture_output=True, text=True, errors="replace")
            return r.returncode == 0, r.stdout + r.stderr
        new, old = verify(29), verify(21)
        check(new[0] and "v2 scheme (APK Signature Scheme v2): true" in new[1], "apksigner: the v2 signature is right")
        check(old[0] and "v1 scheme (JAR signing): true" in old[1], "apksigner: the v1 signature is right")
        if not (new[0] and old[0]):
            print(new[1][-600:], old[1][-600:])
        broken = bytearray(get(out))
        broken[1000000] ^= 1
        check(not verify(29, put(os.path.join(t, "broken.apk"), bytes(broken)))[0], "...and one changed byte is noticed")
    else:
        print("  (no Java here: apksigner didn't look at it)")
print("SOME FAILED" if bad else "ALL OK")
sys.exit(1 if bad else 0)
