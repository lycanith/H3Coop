#!/usr/bin/env python3
"""
H3-Linked one-click setup (run setup.bat). Makes the co-op version of YOUR OWN copy of
H3VR2 and puts it in Venture's game folder. The original is kept in clean\\.
"""
import filecmp
import glob
import hashlib
import http.client
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import urllib.request
import zipfile
from contextlib import suppress

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import patch_apk  # noqa: E402

PKG = "com.rustltd.h3vr2"
CLEAN = os.path.join(HERE, "clean", PKG + ".apk")
MINE = os.path.join(HERE, "my-setup.json")  # this PC's answers (where the games are); never shared
# Started by H3Linked-PC-Setup.exe: nobody can type here
WINDOW = os.environ.get("H3COOP_WINDOW") == "1"

def settings_object(data):
    settings = json.loads(data.decode("utf-8"))
    if not isinstance(settings, dict):
        raise ValueError("my-setup.json should contain a JSON object")
    return settings

def read_settings():
    try:
        with open(MINE, "rb") as f:
            return f.read()
    except FileNotFoundError:
        return None

def mine():
    try:
        data = read_settings()
        return settings_object(data) if data is not None else {}
    except (OSError, ValueError):
        return {}

def write_settings_file(directory, prefix, suffix, data):
    path = None
    try:
        with tempfile.NamedTemporaryFile(dir=directory, prefix=prefix, suffix=suffix, delete=False) as f:
            path = f.name
            f.write(data)
            f.flush()
            os.fsync(f.fileno())
    except BaseException:
        if path is not None:
            with suppress(OSError):
                os.remove(path)
        raise
    return path

def update_settings(answers, remove=()):
    directory = os.path.dirname(os.path.abspath(MINE))
    with open(MINE + ".lock", "a+b") as lock:
        if os.name == "nt":
            import msvcrt
            lock.seek(0)
            msvcrt.locking(lock.fileno(), msvcrt.LK_LOCK, 1)
        else:
            import fcntl
            fcntl.flock(lock.fileno(), fcntl.LOCK_EX)

        data = read_settings()
        try:
            old = settings_object(data) if data is not None else {}
        except ValueError:
            if not answers:
                return False
            write_settings_file(directory, "my-setup-invalid-", ".json", data)
            old = {}

        updated = {**{k: v for k, v in old.items() if k not in remove}, **answers}
        if updated == old:
            return False
        content = json.dumps(updated, indent=1).replace("\n", os.linesep).encode("utf-8")
        pending = write_settings_file(directory, "my-setup-", ".tmp", content)
        try:
            os.replace(pending, MINE)
        except OSError:
            with suppress(OSError):
                os.remove(pending)
            raise
        return True

def remember(**answers):
    update_settings(answers)

def _json_paths(v, out):
    """Every string in a JSON value that is an existing folder."""
    if isinstance(v, dict):
        for x in v.values():
            _json_paths(x, out)
    elif isinstance(v, list):
        for x in v:
            _json_paths(x, out)
    elif isinstance(v, str) and len(v) > 3 and (":" in v or v.startswith("\\\\")):
        try:
            if os.path.isdir(v):
                out.append(v)
        except (OSError, ValueError):
            pass

_SKIP = {"windows", "$recycle.bin", "system volume information", "programdata", "recovery", "$windows.~bt",
         "$windows.~ws", "msocache", "perflogs", "intel", "amd", "nvidia", "drivers", "node_modules", ".git"}

def _scan_drives(depth=4):
    """Folders named like the game anywhere near the top of every drive (Venture can keep games on
    any drive, in any folder). Bounded, so it takes seconds, not minutes."""
    found = []
    roots = [(os.environ.get(v, ""), depth + 1) for v in ("LOCALAPPDATA", "APPDATA", "USERPROFILE")]
    roots += [(letter + ":\\", depth) for letter in "CDEFGHIJKLMNOPQRSTUVWXYZ"]
    for root, deep in roots:
        if not root or not os.path.isdir(root):
            continue
        todo = [(root, 0)]
        while todo:
            d, lvl = todo.pop()
            try:
                with os.scandir(d) as it:
                    for e in it:
                        try:
                            if not e.is_dir(follow_symlinks=False):
                                continue
                        except OSError:
                            continue
                        if e.name == PKG:
                            found.append(os.path.dirname(e.path))
                        elif lvl + 1 < deep and e.name.lower() not in _SKIP and not e.name.startswith("."):
                            todo.append((e.path, lvl + 1))
            except (OSError, PermissionError):
                pass
    return found

def games_dirs(scan=False):
    """Where Venture keeps games: the folder chosen in its settings, every folder its own files
    name, the one found last time, and (scan=True) folders found by looking on every drive."""
    home = os.path.join(os.environ.get("LOCALAPPDATA", ""), "Venture")
    cands = [mine().get("games_dir")]
    for name in ("settings.json", "library.json"):
        try:
            with open(os.path.join(home, name), encoding="utf-8-sig") as f:
                s = json.load(f)
        except (OSError, ValueError):
            continue
        if isinstance(s, dict):
            cands.append(s.get("gamesDirectory"))
            more = s.get("libraryFolders")
            cands += more if isinstance(more, list) else []
        _json_paths(s, cands)
    cands.append(os.path.join(home, "games"))
    if scan:
        cands += _scan_drives()
    out, seen = [], set()
    for d in cands:
        if not isinstance(d, str) or not d:
            continue
        if os.path.basename(os.path.normpath(d)).lower() == PKG:  # given the game's own folder
            d = os.path.dirname(os.path.normpath(d))
        key = os.path.normcase(os.path.normpath(d))
        if key in seen or not os.path.isdir(os.path.join(d, PKG)):
            continue
        seen.add(key)
        out.append(os.path.join(d, PKG))
    return out

def read_plan(folder):
    try:
        with open(os.path.join(folder, "plan.json"), encoding="utf-8") as f:
            return json.load(f)
    except (OSError, ValueError, RecursionError):
        return None

def plan_apk(files):
    name = f"{PKG}.apk"
    entry = next((f for f in files if f.get("name") == name), None)
    if entry is None or type(entry.get("size")) is not int or entry["size"] <= 0:
        return None
    digest = entry.get("sha256")
    return entry if digest is None or isinstance(digest, str) else None

def find_builds(scan=False):
    """All install folders: (versionCode, folder, plan, is_store, complete), the one to use last."""
    out = []
    for folder in [f for d in reversed(games_dirs(scan)) for f in sorted(glob.glob(os.path.join(glob.escape(d), "*")))]:
        if not os.path.isdir(folder):
            continue
        plan = read_plan(folder)
        if not isinstance(plan, dict) or not plan:
            continue
        files = plan.get("files", [])
        if not isinstance(files, list) or any(not isinstance(f, dict) for f in files):
            continue
        apk_entry = plan_apk(files)
        try:
            vc = int(plan.get("versionCode", 0))
            complete = (
                apk_entry is not None
                and all(
                    os.path.isfile(os.path.join(folder, f["name"]))
                    and os.path.getsize(os.path.join(folder, f["name"])) == f.get("size", -1)
                    for f in files if f is apk_entry or f.get("required")
                )
            )
        except (KeyError, OSError, OverflowError, TypeError, ValueError):
            continue
        is_store = plan.get("source") != "import" and bool(plan.get("binaryId"))
        out.append((vc, folder, plan, is_store, complete))
    return sorted(out, key=lambda b: b[0])  # the same build twice: the one in Venture's chosen folder stays last

def store_builds():
    """Complete store installs of the game. Looks on every drive if Venture's own files don't say
    where it is, and asks as the last resort; the place found is remembered (my-setup.json)."""
    if WINDOW and os.environ.get("H3COOP_GAMES"):
        remember(games_dir=os.environ["H3COOP_GAMES"])
    found = [b for b in find_builds() if b[3] and b[4]]
    if not found:
        print("Looking for H3VR2 on all drives (a few seconds)...")
        found = [b for b in find_builds(scan=True) if b[3] and b[4]]
    while not found and not WINDOW and sys.stdin and sys.stdin.isatty():
        print("I couldn't find H3VR2's game folder. In Venture: Settings, where games are installed.")
        print("Paste that folder (or the folder called " + PKG + " inside it), or press Enter to stop:")
        d = input("  Folder: ").strip().strip('"')
        if not d:
            break
        remember(games_dir=d)
        found = [b for b in find_builds() if b[3] and b[4]]
        if not found:
            print("  No complete Meta store install of H3VR2 in there.")
    if found:
        remember(games_dir=os.path.dirname(found[-1][1]))
    return found

def clean_apk(folder, plan):
    """The game as the store installed it, kept in clean/. None if there's only a modded copy."""
    def same_build(apk):
        with zipfile.ZipFile(apk) as z:
            return str(plan.get("version", "")).encode("utf-16le") in z.read("AndroidManifest.xml")
    apk = os.path.join(folder, f"{PKG}.apk")
    if not is_patched(apk):
        if not (os.path.isfile(CLEAN) and filecmp.cmp(apk, CLEAN, shallow=False)):
            os.makedirs(os.path.dirname(CLEAN), exist_ok=True)
            shutil.copyfile(apk, CLEAN + ".tmp")
            os.replace(CLEAN + ".tmp", CLEAN)
        return CLEAN
    for kept in (CLEAN, os.path.join(HERE, "build", f"original-{plan.get('versionCode')}.apk")):
        if os.path.isfile(kept) and not is_patched(kept) and same_build(kept):
            return kept
    # Only a modded copy: the mod takes nothing away, so the original is made again from it, without the old signature
    os.makedirs(os.path.dirname(CLEAN), exist_ok=True)
    try:
        unpatch(apk, CLEAN + ".tmp")
    except Exception as e:
        print(f"Couldn't take the mod out of the installed game: {e}")
        return None
    if is_patched(CLEAN + ".tmp") or not same_build(CLEAN + ".tmp"):
        os.remove(CLEAN + ".tmp")
        return None
    os.replace(CLEAN + ".tmp", CLEAN)
    print("The installed game already had the mod in it: its original was made again from it, in clean\\.")
    return CLEAN

def unpatch(apk, out):
    """The game as it was before patch_apk: libmain_orig.so back as libmain.so, the mod, its
    loader and the signature left out. Everything else is copied unchanged."""
    lib = patch_apk.LIB_DIR
    with zipfile.ZipFile(apk) as zin, zipfile.ZipFile(out, "w") as zout:
        names = zin.namelist()
        if lib + "libmain_orig.so" not in names or lib + "libil2cpp.so" not in names:
            raise ValueError("not an H3VR2 APK patched by H3-Linked")
        for info in zin.infolist():
            n = info.filename
            if patch_apk.is_signature(n) or n in (lib + "libmain.so", lib + "libh3coop.so"):
                continue
            data = zin.read(info)
            compress = info.compress_type != zipfile.ZIP_STORED
            if n == lib + "libmain_orig.so":
                orig = zipfile.ZipInfo(lib + "libmain.so", date_time=info.date_time)
                orig.external_attr = info.external_attr
                patch_apk.aligned_write(zout, orig, data, compress)
                continue
            patch_apk.aligned_write(zout, info, data, compress)

def find_java():
    c = mine().get("java", "")
    if isinstance(c, str) and os.path.isfile(c):
        return c
    c = patch_apk.venture_java([os.path.join(d, "..", "..") for d in games_dirs()])
    if c:
        return c
    try:
        ps = subprocess.run(
            ["powershell", "-NoProfile", "-Command",
             "Get-Process venture,venture-runtime -ErrorAction SilentlyContinue | "
             "ForEach-Object { $_.Path }"],
            capture_output=True, text=True, timeout=20)
        for line in ps.stdout.splitlines():
            c = os.path.join(os.path.dirname(line.strip()), "java", "jdk", "bin", "java.exe")
            if line.strip() and os.path.isfile(c):
                return c
    except Exception:  # noqa: BLE001 - it's only a wish
        pass
    j = shutil.which("java")
    if j:
        return j
    return None  # (signed without it then: apk_sign.py)

def is_patched(apk):
    with zipfile.ZipFile(apk) as z:
        return "lib/arm64-v8a/libmain_orig.so" in z.namelist()

def is_game(line):
    """Venture starts venture-runtime.exe for the game, and with --prepare by itself while it's open: that isn't the game."""
    return PKG in line and "--prepare" not in line

def game_running():
    """Is H3VR2 running? Venture may be open (Admin, 24 Dec 2026)."""
    try:
        r = subprocess.run(["tasklist"], capture_output=True, text=True, errors="replace")
    except OSError:
        return False
    if "venture-runtime" not in r.stdout.lower():
        return False
    ask = "Get-CimInstance Win32_Process -Filter \"Name='venture-runtime.exe'\" | ForEach-Object { 'runs ' + $_.CommandLine }"
    try:
        r = subprocess.run(["powershell", "-NoProfile", "-NonInteractive", "-Command", ask], capture_output=True, text=True, errors="replace",
                           stdin=subprocess.DEVNULL, timeout=30)
    except (OSError, subprocess.TimeoutExpired):
        return False  # (Windows doesn't say: a running game holds its files, and swap() notices that)
    return any(is_game(x) for x in r.stdout.splitlines() if x.startswith("runs "))

def swap(new, old):
    """Puts the new file in the old one's place, or leaves everything as it was."""
    try:
        os.replace(new, old)
    except OSError:
        os.remove(new)
        sys.exit("H3VR2's files are in use. Close the game and Venture, then try again.")

def install(new_apk, folder, plan):
    """Swaps the APK in the game folder and writes its new size into plan.json."""
    apk = os.path.join(folder, f"{PKG}.apk")
    plan_path = os.path.join(folder, "plan.json")
    with open(plan_path, "rb") as f:
        original = f.read()
    if json.loads(original.decode("utf-8")) != plan:
        sys.exit("Venture changed plan.json during setup. Run H3-Linked setup again.")
    entry = plan_apk(plan.get("files", []))
    old = str(entry["size"]).encode() if entry is not None else None
    if old is None or original.count(old) != 1:
        sys.exit("plan.json doesn't look as expected; nothing was installed.")

    stage = tempfile.mkdtemp(prefix=".h3coop-install-", dir=folder)
    pending_apk = os.path.join(stage, "new.apk")
    pending_plan = os.path.join(stage, "plan.json")
    backup = os.path.join(stage, "previous.apk")
    keep_stage = False
    try:
        shutil.copyfile(new_apk, pending_apk)
        size = os.path.getsize(pending_apk)
        updated = {**entry, "size": size}
        text = original.replace(old, str(size).encode())
        digest = entry.get("sha256")
        if digest:
            with open(pending_apk, "rb") as f:
                updated["sha256"] = hashlib.sha256(f.read()).hexdigest()
            text = text.replace(digest.encode("utf-8"), updated["sha256"].encode())
        expected = {**plan, "files": [updated if f is entry else f for f in plan["files"]]}
        if json.loads(text.decode("utf-8")) != expected:
            sys.exit("plan.json doesn't look as expected; nothing was installed.")
        with open(pending_plan, "wb") as f:
            f.write(text)
            f.flush()
            os.fsync(f.fileno())
        try:
            os.link(apk, backup)
        except OSError:
            shutil.copyfile(apk, backup)
        with open(plan_path, "rb") as f:
            if f.read() != original:
                sys.exit("Venture changed plan.json during setup. Run H3-Linked setup again.")
        keep_stage = True
        try:
            swap(pending_apk, apk)
        except SystemExit:
            keep_stage = False
            raise
        try:
            os.replace(pending_plan, plan_path)
        except OSError:
            try:
                os.replace(backup, apk)
            except OSError as e:
                raise OSError(f"Could not update plan.json or restore the previous APK. The previous APK is at {backup}.") from e
            keep_stage = False
            raise
        keep_stage = False
    finally:
        if not keep_stage:
            shutil.rmtree(stage, ignore_errors=True)

# ==== the newest mod ====
# An installer from last month would put last month's mod in
SITE = os.environ.get("H3LINKED_SITE") or "https://h3linked.pages.dev/mod/"
UPDATE_KEY = bytes.fromhex("5f156b363905e078559c864ef07f286f926220373f389634a3765eab1f7ac501")  # (source/src/update_key.h: it only checks)
_P = 2**255 - 19
_L = 2**252 + 27742317777372353535851937790883648493
_D = -121665 * pow(121666, _P - 2, _P) % _P

def _point(b):
    """A point of the curve from its 32 bytes, or None."""
    y = int.from_bytes(b, "little") & (1 << 255) - 1
    if y >= _P:
        return None
    x2 = (y * y - 1) * pow(_D * y * y + 1, _P - 2, _P) % _P
    x = pow(x2, (_P + 3) // 8, _P)
    if (x * x - x2) % _P:
        x = x * pow(2, (_P - 1) // 4, _P) % _P
    if (x * x - x2) % _P:
        return None
    if x & 1 != b[31] >> 7:
        x = _P - x
    return x, y, 1, x * y % _P

def _add(a, b):
    p, q = (a[1] - a[0]) * (b[1] - b[0]) % _P, (a[1] + a[0]) * (b[1] + b[0]) % _P
    r, s = 2 * a[3] * b[3] * _D % _P, 2 * a[2] * b[2] % _P
    e, f, g, h = q - p, s - r, s + r, q + p
    return e * f % _P, g * h % _P, f * g % _P, e * h % _P

def _times(n, a):
    out = (0, 1, 1, 0)
    while n:
        if n & 1:
            out = _add(out, a)
        a, n = _add(a, a), n >> 1
    return out

def signed_by_us(sig, message, key=UPDATE_KEY):
    """Monocypher's crypto_eddsa_check: Ed25519 with BLAKE2b."""
    a, r, s = _point(key), _point(sig[:32]), int.from_bytes(sig[32:], "little")
    if len(sig) != 64 or a is None or r is None or s >= _L:
        return False
    h = int.from_bytes(hashlib.blake2b(sig[:32] + key + message).digest(), "little") % _L
    base = _point((4 * pow(5, _P - 2, _P) % _P).to_bytes(32, "little"))
    x, y = _times(s, base), _add(r, _times(h, a))
    return (x[0] * y[2] - y[0] * x[2]) % _P == 0 and (x[1] * y[2] - y[1] * x[2]) % _P == 0

def numbers(version):
    m = re.fullmatch(r"(\d{1,4})\.(\d{1,4})\.(\d{1,4})", version)
    return tuple(map(int, m.groups())) if m else None

def opened(update):
    """The library in an update.so and its version, or None: not whole, or not signed by us."""
    lib, tail = update[:-96], update[-96:]
    if len(lib) < 200 * 1024 or not lib.startswith(b"\x7fELF") or tail[16:24] != b"H3LUPDT1":
        return None
    version = tail[:16].rstrip(b"\0").decode("ascii", "replace")
    said = hashlib.blake2b(b"H3-Linked update 1" + tail[:16] + hashlib.blake2b(lib).digest()).digest()
    return (lib, version) if numbers(version) and signed_by_us(tail[32:], said) else None

def fetch(name, most):
    """Windows' own curl (there since 2018) knows Windows' certificates; this Python's own check fails on some PCs ("certificate has expired")."""
    curl = os.path.join(os.environ.get("SystemRoot", r"C:\Windows"), "System32", "curl.exe")
    if os.path.isfile(curl):
        r = subprocess.run([curl, "-fsSL", "--connect-timeout", "8", "--max-time", "120", "--max-filesize", str(most), "-A", "H3-Linked setup", SITE + name], capture_output=True, stdin=subprocess.DEVNULL,
                           creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        if r.returncode:
            raise ValueError("curl " + str(r.returncode))
        data = r.stdout
    else:
        with urllib.request.urlopen(urllib.request.Request(SITE + name, headers={"User-Agent": "H3-Linked setup"}), timeout=15) as r:
            data = r.read(most + 1)
    if len(data) > most:
        raise ValueError("too big")
    return data

def newest_mod():
    """The newest public mod into libs\\, if this kit has an older one. True: it did."""
    path = os.path.join(HERE, "libs", "libh3coop.so")
    try:
        with open(path, "rb") as f:
            have = f.read()
        mine_is = re.search(rb"H3Coop/(\d+\.\d+\.\d+)", have)
        if b"public version: only" not in have or not mine_is:
            return False  # (the players' own testing version stays what it is)
        there = json.loads(fetch("update.json", 4096))
        if numbers(there["version"]) <= numbers(mine_is.group(1).decode()):
            return False
        print(f"Getting H3-Linked {there['version']}...")
        got = opened(fetch("update.so?v=" + there["version"], 24 << 20))
        if not got or got[1] != there["version"]:
            print("The newest version didn't arrive whole. The one in this installer goes in; it updates itself later.")
            return False
        with open(path + ".new", "wb") as f:
            f.write(got[0])
        os.replace(path + ".new", path)
        return True
    except (OSError, ValueError, KeyError, TypeError, http.client.HTTPException):
        return False  # (no internet: the mod updates itself later)

# ==== after an update of the game (presence/after.cs) ====
def note_build(folder, build):
    """Where the mod went in, for the small program that notices when Venture has a newer H3VR2."""
    base = os.environ.get("LOCALAPPDATA")
    if not base:
        return
    try:
        os.makedirs(os.path.join(base, "H3-Linked"), exist_ok=True)
        path = os.path.join(base, "H3-Linked", "game.txt")
        with open(path + ".new", "w", encoding="utf-8", newline="\n") as f:
            f.write(f"kit={HERE}\ngames={os.path.dirname(os.path.abspath(folder))}\nbuild={build}\n")
        os.replace(path + ".new", path)
    except OSError:
        pass  # (then nobody asks after the next update)

def look():
    """setup.py --look: the newest whole H3VR2 from the store, and whether the mod is in it."""
    found = [b for b in find_builds() if b[3] and b[4]]
    if not found:
        return 1
    print(f"@build {found[-1][0]} {int(is_patched(os.path.join(found[-1][1], PKG + '.apk')))}")
    return 0

PRESENCE = "H3Linked-Presence.exe"

def presence():
    """What you play, on Discord (presence/presence.cs): one small program that starts with Windows. It's a nicety: whatever goes wrong here, the mod is installed all the same."""
    here = os.path.join(HERE, "presence", PRESENCE)
    base = os.environ.get("LOCALAPPDATA")
    if sys.platform != "win32" or not base or not os.path.isfile(here):
        return False
    import winreg
    there = os.path.join(base, "H3-Linked", PRESENCE)
    quiet = dict(stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, close_fds=True)
    try:
        if not (os.path.isfile(there) and filecmp.cmp(here, there, shallow=False)):
            os.makedirs(os.path.dirname(there), exist_ok=True)
            subprocess.run([here, "--quit"], timeout=20, **quiet)  # (the one that's running, if any: its file is in use)
            shutil.copyfile(here, there + ".new")
            os.replace(there + ".new", there)
        with winreg.CreateKey(winreg.HKEY_CURRENT_USER, r"Software\Microsoft\Windows\CurrentVersion\Run") as k:
            winreg.SetValueEx(k, "H3-Linked Presence", 0, winreg.REG_SZ, f'"{there}"')
        subprocess.Popen([there], cwd=os.path.dirname(there), creationflags=subprocess.DETACHED_PROCESS | subprocess.CREATE_NEW_PROCESS_GROUP, **quiet)  # (it ends at once if it runs already)
    except (OSError, subprocess.SubprocessError) as e:
        print(f"Discord won't show what you play ({e.__class__.__name__}). The mod itself is fine.")
        return False
    print("Discord shows what you play from now on, and how many are in your lobby.")
    return True

def clean_cfg(path):
    """Takes the mode, host and port lines (and the mod's own comments on them) out of a settings file; the rest stays."""
    with open(path, "rb") as f:
        text = f.read()
    left = b"".join(l for l in text.splitlines(True)
                    if not re.match(rb"\s*(#\s*(mode|host|port)\s*:|(mode|host|port)\s*=)", l))
    if left == text:
        return False
    with open(path + ".new", "wb") as f:  # (beside it first: never half a file)
        f.write(left)
    os.replace(path + ".new", path)
    return True

def clean_old():
    """Removes what versions up to 0.42 left behind for joining by a Tailscale address: only files our own tools
    made, only after the new version is in. Never saves, their backups, other settings or Tailscale itself."""
    done = []
    try:
        for c in glob.glob(os.path.join(os.environ.get("LOCALAPPDATA", ""), "Venture", "data", "users", "*", PKG,
                                        "external-data", "files", "h3coop.cfg")):
            if clean_cfg(c):
                done.append("the address in h3coop.cfg")
        old = mine()
        if ("role" in old or "host" in old) and update_settings({}, remove=("role", "host")):
            done.append("the address in my-setup.json")
        friend = os.path.join(HERE, "install", "friend")
        for p in (os.path.join(HERE, "host.txt"), os.path.join(HERE, "install", "h3coop-host.apk"),
                  os.path.join(HERE, "install", "h3coop-join.apk"), os.path.join(friend, "h3coop-join.apk")):
            if os.path.isfile(p):
                os.remove(p)
                done.append(os.path.relpath(p, HERE))
        kit = os.path.join(HERE, "H3Coop-friend.zip")
        if os.path.isfile(kit):
            with zipfile.ZipFile(kit) as z:
                has = "H3Coop/host.txt" in z.namelist()
            if has:
                os.remove(kit)
                done.append("H3Coop-friend.zip")
        data = os.path.join(friend, PKG, "footlong.base.hdog")
        if os.path.isfile(data) and os.stat(data).st_nlink > 1:  # (a second name for Venture's own file, which stays)
            os.remove(data)
        for d in (os.path.join(friend, PKG), friend):
            if os.path.isdir(d) and not os.listdir(d):
                os.rmdir(d)
    except (OSError, zipfile.BadZipFile) as e:
        print(f" (Something old couldn't be removed; that does no harm: {e.__class__.__name__})")
    if done:
        print(" Removed from older versions: " + ", ".join(done) + ".")

def main():
    print("=" * 60)
    print(" H3-Linked setup")
    print("=" * 60)
    store = store_builds()
    if not store:
        if WINDOW:
            print("@need games")
        print()
        print("I couldn't find a complete Meta store install of H3VR2 in Venture.")
        print("Install (or reinstall) the game from the Meta store in Venture, then run this again.")
        return 1
    vc, folder, plan, _, _ = store[-1]  # newest complete store build
    print(f"\nYour game: build {plan.get('version')} (version {vc})")
    print("  Everybody who plays together needs the same build.\n")

    java = find_java()
    print(f"\nUsing Java: {java or 'none, not needed'}")
    if game_running():
        print("\nH3VR2 is running. Quit the game, then try again.")
        return 1

    # The mod goes into the game's own folder, with the game's own version number
    original = clean_apk(folder, plan)
    if not original:
        print("\nThis copy of the game already has a mod in it, and the original isn't here.")
        print("Reinstall H3VR2 from the Meta store in Venture, then run setup again.")
        return 1
    newest_mod()
    build_dir = os.path.join(HERE, "install")
    os.makedirs(build_dir, exist_ok=True)
    out_apk = os.path.join(build_dir, "h3coop-mine.apk")
    args = [original, "--out", out_apk, "--version-code", str(vc)] + (["--java", java] if java else [])
    print("\nPatching (about 10-30 seconds)...")
    sys.argv = ["patch_apk.py"] + args
    patch_apk.main()
    install(out_apk, folder, plan)
    note_build(folder, vc)
    clean_old()
    presence()

    print()
    print("=" * 60)
    print(" Done!")
    print("=" * 60)
    print(" The mod is installed. Start H3VR2 in Venture as usual.")
    print(" To play together: in the main menu, before you pick a save, press Linked.")
    print(" One of you presses Host and shares the code. Everybody else presses Join and types it in.")
    print(" If Windows asks whether Venture may use the network, click Allow.")
    print(" The mod doesn't use Tailscale any more. If nothing else of yours does, you can uninstall it.")
    print(" To go back to the normal game: reinstall it from the Meta store in Venture.")
    return 0

if __name__ == "__main__":
    try:
        rc = look() if sys.argv[1:] == ["--look"] else main()
    except SystemExit as e:
        rc = e.code if isinstance(e.code, int) else 1
        if e.code not in (0, None) and not isinstance(e.code, int):
            print(e.code)
    except Exception as e:
        print("\nSomething went wrong:", e)
        rc = 1
    if not WINDOW and sys.argv[1:] != ["--look"]:
        input("\nPress Enter to close...")
    sys.exit(rc or 0)
