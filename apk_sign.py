"""Signs an APK (v1 and v2, RSA with SHA-256) with nothing but Python, for PCs where no Java for apksigner is found.

Each PC makes its own key once: signing/my-key.pk8 and signing/my-key.x509.pem."""
import base64
import hashlib
import os
import secrets
import struct
import zipfile

SHA256_INFO = bytes.fromhex("3031300d060960864801650304020105000420")

# ==== DER ====
def der(tag, *parts):
    b = b"".join(parts)
    n = len(b)
    size = bytes([n]) if n < 128 else (lambda s: bytes([0x80 | len(s)]) + s)(n.to_bytes((n.bit_length() + 7) // 8, "big"))
    return bytes([tag]) + size + b

def num(n):
    return der(2, n.to_bytes(n.bit_length() // 8 + 1, "big"))

def oid(text):
    a = [int(x) for x in text.split(".")]
    out = bytes([a[0] * 40 + a[1]])
    for v in a[2:]:
        s = [v & 127]
        while v > 127:
            v >>= 7
            s.append(v & 127 | 128)
        out += bytes(reversed(s))
    return der(6, out)

def read(b, at=0):
    """(tag, content, where the next one begins)"""
    tag, n, at = b[at], b[at + 1], at + 2
    if n > 127:
        k = n & 127
        n, at = int.from_bytes(b[at:at + k], "big"), at + k
    return tag, b[at:at + n], at + n

def items(b):
    at, out = 0, []
    while at < len(b):
        tag, c, end = read(b, at)
        out.append((tag, c, b[at:end]))
        at = end
    return out

NULL, SHA256 = der(5), der(0x30, oid("2.16.840.1.101.3.4.2.1"), der(5))
RSA, SHA256_RSA = der(0x30, oid("1.2.840.113549.1.1.1"), NULL), der(0x30, oid("1.2.840.113549.1.1.11"), NULL)

# ==== the key ====
def prime(bits):
    small = [p for p in range(3, 2000, 2) if all(p % q for q in range(3, int(p ** .5) + 1, 2))]
    while True:
        n = secrets.randbits(bits) | 3 << bits - 2 | 1
        if any(n % p == 0 for p in small):
            continue
        d, s = n - 1, 0
        while d % 2 == 0:
            d, s = d // 2, s + 1
        for _ in range(24):  # Miller-Rabin
            x = pow(secrets.randbelow(n - 3) + 2, d, n)
            if x in (1, n - 1):
                continue
            for _ in range(s - 1):
                x = x * x % n
                if x == n - 1:
                    break
            else:
                break
        else:
            return n

def raw_sign(key, data):
    n, _, d = key
    size = (n.bit_length() + 7) // 8
    t = SHA256_INFO + hashlib.sha256(data).digest()
    return pow(int.from_bytes(b"\0\1" + b"\xff" * (size - len(t) - 3) + b"\0" + t, "big"), d, n).to_bytes(size, "big")

def public(key):
    return der(0x30, RSA, der(3, b"\0", der(0x30, num(key[0]), num(key[1]))))

def make_key(pk8, pem):
    e = 65537
    while True:
        p, q = prime(1024), prime(1024)
        if p != q and (p - 1) % e and (q - 1) % e:
            break
    n, d = p * q, pow(e, -1, (p - 1) * (q - 1))
    key = (n, e, d)
    rsa = der(0x30, num(0), num(n), num(e), num(d), num(p), num(q), num(d % (p - 1)), num(d % (q - 1)), num(pow(q, -1, p)))
    name = der(0x30, der(0x31, der(0x30, der(6, b"\x55\x04\x03"), der(12, b"H3Coop"))))
    body = der(0x30, der(0xA0, num(2)), num(secrets.randbits(63) | 1), SHA256_RSA, name,
               der(0x30, der(23, b"260101000000Z"), der(24, b"20800101000000Z")), name, public(key))
    cert = der(0x30, body, SHA256_RSA, der(3, b"\0", raw_sign(key, body)))
    for path, data in ((pem, b"-----BEGIN CERTIFICATE-----\n" + base64.encodebytes(cert) + b"-----END CERTIFICATE-----\n"),
                       (pk8, der(0x30, num(0), RSA, der(4, rsa)))):
        with open(path + ".new", "wb") as f:
            f.write(data)
        os.replace(path + ".new", path)

def load_key(pk8, pem):
    with open(pk8, "rb") as f:
        rsa = items(read(items(read(f.read())[1])[2][1])[1])
    n, e, d = (int.from_bytes(x[1], "big") for x in rsa[1:4])
    with open(pem, encoding="ascii") as f:
        cert = base64.b64decode("".join(line for line in f.read().splitlines() if "-----" not in line))
    return (n, e, d), cert

# ==== v1: a list of every file's checksum, signed ====
def v1(path, key, cert):
    def b64(b):
        return base64.b64encode(hashlib.sha256(b).digest())

    def line(k, v):  # (72 bytes a line at most, the rest goes on in the next one after a space)
        s, out = k + b": " + v, []
        while s:
            n = 70 if not out else 69
            out.append((b" " if out else b"") + s[:n])
            s = s[n:]
        return b"\r\n".join(out) + b"\r\n"
    head = line(b"Manifest-Version", b"1.0") + line(b"Created-By", b"H3Coop") + b"\r\n"
    mf, sf = head, b""
    with zipfile.ZipFile(path) as z:
        for i in z.infolist():
            if i.filename.endswith("/"):
                continue
            name = line(b"Name", i.filename.encode())
            part = name + line(b"SHA-256-Digest", b64(z.read(i))) + b"\r\n"
            mf += part
            sf += name + line(b"SHA-256-Digest", b64(part)) + b"\r\n"
    sf = (line(b"Signature-Version", b"1.0") + line(b"Created-By", b"H3Coop") + line(b"SHA-256-Digest-Manifest", b64(mf)) +
          line(b"X-Android-APK-Signed", b"2") + b"\r\n" + sf)
    body = items(read(items(read(cert)[1])[0][2])[1])  # version, serial, algorithm, issuer...
    signer = der(0x30, num(1), der(0x30, body[3][2], body[1][2]), SHA256, RSA, der(4, raw_sign(key, sf)))
    p7 = der(0x30, oid("1.2.840.113549.1.7.2"), der(0xA0, der(0x30, num(1), der(0x31, SHA256), der(0x30, oid("1.2.840.113549.1.7.1")),
                                                           der(0xA0, cert), der(0x31, signer))))
    with zipfile.ZipFile(path, "a", zipfile.ZIP_DEFLATED) as z:
        for name, data in (("META-INF/CERT.SF", sf), ("META-INF/CERT.RSA", p7), ("META-INF/MANIFEST.MF", mf)):
            z.writestr(zipfile.ZipInfo(name, (2009, 1, 1, 0, 0, 0)), data, zipfile.ZIP_DEFLATED)

def v2(apk, key, cert):
    def lp(b):
        return struct.pack("<I", len(b)) + b

    def seq(*a):
        return lp(b"".join(lp(x) for x in a))
    end = apk.rindex(b"PK\5\6")
    count, size, cd = struct.unpack_from("<HII", apk, end + 10)
    if cd + size != end:
        raise ValueError("this APK has something between its parts")
    chunks = []
    view = memoryview(apk)
    for part in (view[:cd], view[cd:end], view[end:]):
        for at in range(0, len(part), 1 << 20):
            c = part[at:at + (1 << 20)]
            h = hashlib.sha256(b"\xa5" + struct.pack("<I", len(c)))
            h.update(c)
            chunks.append(h.digest())
    digest = hashlib.sha256(b"\x5a" + struct.pack("<I", len(chunks)) + b"".join(chunks)).digest()
    algo = struct.pack("<I", 0x0103)
    signed = seq(algo + lp(digest)) + seq(cert) + seq()
    value = seq(lp(signed) + seq(algo + lp(raw_sign(key, signed))) + lp(public(key)))
    pair = struct.pack("<QI", 4 + len(value), 0x7109871A) + value
    total = struct.pack("<Q", len(pair) + 24)
    block = total + pair + total + b"APK Sig Block 42"
    return apk[:cd] + block + apk[cd:end + 16] + struct.pack("<I", cd + len(block)) + apk[end + 20:]

def sign(apk_in, apk_out, folder):
    """Signs apk_in into apk_out with this PC's own key, kept in folder. apk_in gets the v1 files."""
    pk8, pem = os.path.join(folder, "my-key.pk8"), os.path.join(folder, "my-key.x509.pem")
    if not (os.path.isfile(pk8) and os.path.isfile(pem)):
        make_key(pk8, pem)
    key, cert = load_key(pk8, pem)
    v1(apk_in, key, cert)
    with open(apk_in, "rb") as f:
        out = v2(f.read(), key, cert)
    with open(apk_out, "wb") as f:
        f.write(out)
