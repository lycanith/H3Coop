#!/usr/bin/env python3
"""
H3-Linked patcher: makes a co-op copy of YOUR OWN H3VR2 APK. Your original is never changed.

Usage (Windows, from this folder):
    python patch_apk.py "C:\\path\\to\\com.rustltd.h3vr2.apk"

Options:
    --out FILE             where to write the patched APK
                           (default: next to the original, named com.rustltd.h3vr2-coop.apk)
    --java PATH            java.exe to use (default: Venture's bundled Java, then PATH)
    --version-code N       set the APK's versionCode to N (default: leave it as it is).
                           It must stay the game's own number: Venture names the game
                           folder after it and ties the platform identity to it.
    --no-sign              skip signing (for testing)

What it does:
    1. renames the game's lib/arm64-v8a/libmain.so to libmain_orig.so
    2. adds the H3-Linked loader as libmain.so and the mod itself as libh3coop.so
    3. writes your settings into libh3coop.so
    4. signs the new APK with this PC's own key: with apksigner (bundled) if there's a Java, else by itself (apk_sign.py)
Only standard Python is needed (3.8+).
"""
import argparse
import os
import shutil
import struct
import subprocess
import sys
import zipfile
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import apk_sign  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
LIB_DIR = "lib/arm64-v8a/"
CFG_MAGIC = b"H3COOPCFG1\n"
CFG_SIZE = 512

def bake_config(so_bytes):
    i = so_bytes.find(CFG_MAGIC)
    if i < 0:
        sys.exit("libh3coop.so has no config block - wrong file?")
    text = (CFG_MAGIC.decode() + "sync_seed=1\ncolor=0.2,0.8,1.0\n").encode()
    if len(text) >= CFG_SIZE:
        sys.exit("settings too long")
    block = text + b"\0" * (CFG_SIZE - len(text))
    return so_bytes[:i] + block + so_bytes[i + CFG_SIZE:]

def set_version_code(manifest, new=None):
    """Set android:versionCode (None: just read it) in the binary AndroidManifest.xml.
    The attribute value is a Res_value: size=8, res0=0, type=0x10 (int), data."""
    # versionCode is attribute resource id 0x0101021b; find its index in the resource map
    chunk = 8
    res_map_idx = None
    while chunk < len(manifest):
        ctype, hsize, csize = struct.unpack_from("<HHI", manifest, chunk)
        if ctype == 0x0180:  # RES_XML_RESOURCE_MAP_TYPE
            ids = struct.unpack_from("<%dI" % ((csize - hsize) // 4), manifest, chunk + hsize)
            if 0x0101021B in ids:
                res_map_idx = ids.index(0x0101021B)
        if ctype == 0x0102 and res_map_idx is not None:  # START_ELEMENT
            ext = chunk + hsize
            attr_start, attr_size, attr_count = struct.unpack_from("<HHH", manifest, ext + 8)
            for k in range(attr_count):
                a = ext + attr_start + k * attr_size
                name_idx = struct.unpack_from("<I", manifest, a + 4)[0]
                if name_idx == res_map_idx:
                    size, res0, dtype, old = struct.unpack_from("<HBBI", manifest, a + 12)
                    if dtype not in (0x10, 0x11):
                        sys.exit("unexpected versionCode format")
                    new = old if new is None else new
                    out = bytearray(manifest)
                    struct.pack_into("<I", out, a + 16, new)
                    return bytes(out), old, new
        chunk += csize
    sys.exit("could not find versionCode in AndroidManifest.xml")

MICROPHONE = "android.permission.RECORD_AUDIO"

def with_microphone(manifest):
    """The binary AndroidManifest.xml with the permission for the microphone (voice chat): the game itself has none, and
    without it Android doesn't even ask. A copy of the element for INTERNET, naming one more string."""
    out, chunk, new, pool = bytearray(manifest[:8]), 8, None, []
    while chunk < len(manifest):
        ctype, hsize, csize = struct.unpack_from("<HHI", manifest, chunk)
        piece = bytes(manifest[chunk:chunk + csize])
        if ctype == 0x0001:  # RES_STRING_POOL_TYPE, UTF-16
            n, styles, flags, start, _ = struct.unpack_from("<5I", piece, 8)
            if styles or flags & 0x100:
                sys.exit("unexpected strings in AndroidManifest.xml")
            at = struct.unpack_from("<%dI" % n, piece, hsize)
            pool = [piece[start + o + 2:start + o + 2 + 2 * struct.unpack_from("<H", piece, start + o)[0]].decode("utf-16le") for o in at]
            if MICROPHONE in pool:
                return bytes(manifest)
            data, new = piece[start:], n
            word = struct.pack("<H", len(MICROPHONE)) + MICROPHONE.encode("utf-16le") + b"\0\0"
            offsets = struct.pack("<%dI" % (n + 1), *at, len(data))
            data += word + b"\0" * (-len(word) % 4)
            piece = struct.pack("<HHIIIIII", 1, hsize, hsize + len(offsets) + len(data), n + 1, 0, flags, hsize + len(offsets), 0) + offsets + data
        out += piece
        if ctype == 0x0103 and new and pool[struct.unpack_from("<I", piece, hsize + 4)[0]] == "uses-permission":  # its end
            size = struct.unpack_from("<I", manifest, last + 4)[0]
            copy = bytearray(manifest[last:last + size])
            a = 16 + 20  # its one attribute: namespace, name, text; then size, 0, type, the text again
            if size != 56 or pool[struct.unpack_from("<I", copy, a + 8)[0]] != "android.permission.INTERNET":
                sys.exit("unexpected permission in AndroidManifest.xml")
            struct.pack_into("<I", copy, a + 8, new)
            struct.pack_into("<I", copy, a + 16, new)
            out += copy + piece
            new = None
        last = chunk
        chunk += csize
    if new is not None or not pool:
        sys.exit("could not add the microphone to AndroidManifest.xml")
    struct.pack_into("<I", out, 4, len(out))
    return bytes(out)

def aligned_write(zout, info, data, compress):
    """Write one entry. Uncompressed entries get their data 4-byte aligned
    (16 KB for .so files), like Android's zipalign."""
    zi = zipfile.ZipInfo(info.filename, date_time=info.date_time)
    zi.external_attr = info.external_attr
    zi.compress_type = zipfile.ZIP_DEFLATED if compress else zipfile.ZIP_STORED
    zi.extra = b""
    if not compress:
        align = 16384 if info.filename.endswith(".so") else 4
        offset = zout.fp.tell() + 30 + len(zi.filename.encode("utf-8"))
        pad = (-offset) % align
        if pad and pad < 4:
            pad += align  # an extra field needs at least 4 bytes (id + size)
        if pad:
            # 0xd935 is the ID Android's zipalign uses for alignment padding
            zi.extra = struct.pack("<HH", 0xD935, pad - 4) + b"\0" * (pad - 4)
    zout.writestr(zi, data, compress_type=zi.compress_type, compresslevel=6)

def is_signature(name):
    """A file of the APK's old signature: left out, it's signed anew."""
    return name.startswith("META-INF/") and name.upper().endswith((".SF", ".RSA", ".DSA", ".EC", ".MF"))

def venture_java(more=()):
    """The java.exe that comes with Venture, in the usual places and in `more` (Venture folders), or None."""
    home = os.path.expanduser("~")
    folders = [os.path.join(os.environ.get("LOCALAPPDATA", ""), "Programs", "Venture"),
               os.path.join(home, "Downloads", "Venture"), os.path.join(home, "Desktop", "Venture"), os.path.join(home, "Venture"),
               os.path.join(os.environ.get("ProgramFiles", r"C:\Program Files"), "Venture"), os.path.join(HERE, ".."), *more]
    for d in folders:
        c = os.path.join(d, "java", "jdk", "bin", "java.exe")
        if os.path.isfile(c):
            return c
    return None

def read_file(*path):
    try:
        with open(os.path.join(HERE, *path), "rb") as f:
            return f.read()
    except OSError:
        sys.exit(f"{os.path.join(*path)} isn't there. Unpack the whole folder again, or build the mod first (make_coop.bat).")

def sign(apk_in, apk_out, java):
    """With apksigner where there's a Java for it, else with apk_sign.py: nobody has to install anything."""
    print("signing...")
    why = with_java(apk_in, apk_out, java) if java else "no Java"
    if why:
        print(f"signing without Java ({why.strip().splitlines()[0][:200]})")
        apk_sign.sign(apk_in, apk_out, os.path.join(HERE, "signing"))

def with_java(apk_in, apk_out, java):
    """What went wrong, or None."""
    jar = os.path.join(HERE, "signing", "apksigner.jar")
    key = os.path.join(HERE, "signing", "h3coop.pk8")
    cert = os.path.join(HERE, "signing", "h3coop.x509.pem")
    who = ["--key", key, "--cert", cert]
    try:
        if not os.path.isfile(key):  # no key here: this PC makes its own once (any key will do)
            own, secret = os.path.join(HERE, "signing", "my-key.jks"), "h3coop-local"
            if not os.path.isfile(own):
                r = subprocess.run([os.path.join(os.path.dirname(java), "keytool"), "-genkeypair", "-keystore", own,
                                    "-storepass", secret, "-keypass", secret, "-alias", "h3coop", "-keyalg", "RSA",
                                    "-keysize", "2048", "-validity", "20000", "-dname", "CN=H3Coop"], capture_output=True, text=True, errors="replace")
                if r.returncode:
                    return "no key: " + (r.stdout + r.stderr or "keytool failed")
            who = ["--ks", own, "--ks-pass", "pass:" + secret, "--ks-key-alias", "h3coop"]
        r = subprocess.run([java, "-jar", jar, "sign", *who,
                            "--v1-signing-enabled", "true", "--v2-signing-enabled", "true",
                            "--v3-signing-enabled", "false", "--v4-signing-enabled", "false",
                            "--out", apk_out, apk_in], capture_output=True, text=True, errors="replace")
    except OSError as e:
        return str(e)
    if r.returncode or not os.path.isfile(apk_out):
        return r.stdout + r.stderr or "apksigner failed"
    return None

def main():
    ap = argparse.ArgumentParser(description="Make a co-op copy of your H3VR2 APK.")
    ap.add_argument("apk")
    ap.add_argument("--out")
    ap.add_argument("--java")
    ap.add_argument("--no-sign", action="store_true")
    ap.add_argument("--version-code", type=int)
    a = ap.parse_args()

    src = os.path.abspath(a.apk)
    out = a.out or os.path.join(os.path.dirname(src), "com.rustltd.h3vr2-coop.apk")
    if os.path.abspath(out) == src:
        sys.exit("--out must not be the original APK")

    mod = bake_config(read_file("libs", "libh3coop.so"))
    shim = read_file("libs", "libmain.so")

    with zipfile.ZipFile(src) as zin:
        names = zin.namelist()
        if LIB_DIR + "libmain_orig.so" in names:
            sys.exit("This APK is already patched. Use the original APK.")
        if LIB_DIR + "libil2cpp.so" not in names or LIB_DIR + "libmain.so" not in names:
            sys.exit("This does not look like the H3VR2 Quest APK.")
        tmp = out + ".unsigned"
        print(f"reading {src}")
        with zipfile.ZipFile(tmp, "w") as zout:
            for info in zin.infolist():
                n = info.filename
                if is_signature(n):
                    continue
                data = zin.read(info)
                compress = info.compress_type != zipfile.ZIP_STORED
                if n == "AndroidManifest.xml":
                    data, old_vc, new_vc = set_version_code(with_microphone(data), a.version_code)
                    print(f"versionCode {new_vc}" + (f" (was {old_vc})" if old_vc != new_vc else ""))
                if n == LIB_DIR + "libmain.so":
                    orig = zipfile.ZipInfo(LIB_DIR + "libmain_orig.so", date_time=info.date_time)
                    orig.external_attr = info.external_attr
                    aligned_write(zout, orig, data, compress)
                    aligned_write(zout, info, shim, compress)
                    newmod = zipfile.ZipInfo(LIB_DIR + "libh3coop.so", date_time=info.date_time)
                    newmod.external_attr = info.external_attr
                    aligned_write(zout, newmod, mod, compress)
                    continue
                aligned_write(zout, info, data, compress)
    if a.no_sign:
        os.replace(tmp, out)
    else:
        if os.path.isfile(out):  # (an old one must never pass for the new one)
            os.remove(out)
        sign(tmp, out, a.java or venture_java() or shutil.which("java"))
        os.remove(tmp)
    print(f"done: {out}")

if __name__ == "__main__":
    main()
