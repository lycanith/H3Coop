"""
Pure-Python X25519 and XChaCha20-Poly1305, the same as Monocypher's crypto_x25519 and
crypto_aead_lock / crypto_aead_unlock, for the pretend friend (h3coop_probe.py), which
has only Python's standard library. BLAKE2b comes from hashlib (the same as
crypto_blake2b / crypto_blake2b_keyed).

Slow (a few hundred packets a second), which is plenty for a test. Checked against
Monocypher by source/test/crypto_check.sh. Not for anything but testing.
"""
import hashlib
import hmac
import struct

# ==== X25519 (RFC 7748) ====
_P = 2**255 - 19
_A24 = 121665

def _clamp(k):
    k = bytearray(k)
    k[0] &= 248
    k[31] &= 127
    k[31] |= 64
    return int.from_bytes(k, "little")

def x25519(scalar, point):
    assert len(scalar) == 32 and len(point) == 32
    k = _clamp(scalar)
    u = int.from_bytes(point, "little") & ((1 << 255) - 1)
    x1, x2, z2, x3, z3, swap = u, 1, 0, u, 1, 0
    for t in reversed(range(255)):
        kt = (k >> t) & 1
        swap ^= kt
        if swap:
            x2, x3, z2, z3 = x3, x2, z3, z2
        swap = kt
        a = (x2 + z2) % _P
        aa = a * a % _P
        b = (x2 - z2) % _P
        bb = b * b % _P
        e = (aa - bb) % _P
        c = (x3 + z3) % _P
        d = (x3 - z3) % _P
        da = d * a % _P
        cb = c * b % _P
        x3 = (da + cb) ** 2 % _P
        z3 = x1 * (da - cb) ** 2 % _P
        x2 = aa * bb % _P
        z2 = e * (aa + _A24 * e) % _P
    if swap:
        x2, x3, z2, z3 = x3, x2, z3, z2
    return (x2 * pow(z2, _P - 2, _P) % _P).to_bytes(32, "little")

def x25519_public_key(secret):
    return x25519(secret, (9).to_bytes(32, "little"))

# ==== ChaCha20 ====
def _rotl(v, c):
    return ((v << c) & 0xFFFFFFFF) | (v >> (32 - c))

def _qr(s, a, b, c, d):
    s[a] = (s[a] + s[b]) & 0xFFFFFFFF; s[d] = _rotl(s[d] ^ s[a], 16)
    s[c] = (s[c] + s[d]) & 0xFFFFFFFF; s[b] = _rotl(s[b] ^ s[c], 12)
    s[a] = (s[a] + s[b]) & 0xFFFFFFFF; s[d] = _rotl(s[d] ^ s[a], 8)
    s[c] = (s[c] + s[d]) & 0xFFFFFFFF; s[b] = _rotl(s[b] ^ s[c], 7)

def _rounds(s):
    for _ in range(10):
        _qr(s, 0, 4, 8, 12); _qr(s, 1, 5, 9, 13); _qr(s, 2, 6, 10, 14); _qr(s, 3, 7, 11, 15)
        _qr(s, 0, 5, 10, 15); _qr(s, 1, 6, 11, 12); _qr(s, 2, 7, 8, 13); _qr(s, 3, 4, 9, 14)

_SIGMA = struct.unpack("<4I", b"expand 32-byte k")

def hchacha20(key, nonce16):
    s = list(_SIGMA) + list(struct.unpack("<8I", key)) + list(struct.unpack("<4I", nonce16))
    _rounds(s)
    return struct.pack("<8I", *(s[0:4] + s[12:16]))

def _chacha_block(key, counter, nonce12):
    init = list(_SIGMA) + list(struct.unpack("<8I", key)) + [counter & 0xFFFFFFFF] + list(struct.unpack("<3I", nonce12))
    s = init[:]
    _rounds(s)
    return struct.pack("<16I", *[(s[i] + init[i]) & 0xFFFFFFFF for i in range(16)])

def _chacha20_xor(key, nonce12, counter, data):
    out = bytearray(len(data))
    for i in range(0, len(data), 64):
        ks = _chacha_block(key, counter + i // 64, nonce12)
        chunk = data[i:i + 64]
        for j in range(len(chunk)):
            out[i + j] = chunk[j] ^ ks[j]
    return bytes(out)

# ==== Poly1305 ====
def _poly1305(key, msg):
    r = int.from_bytes(key[:16], "little") & 0x0FFFFFFC0FFFFFFC0FFFFFFC0FFFFFFF
    s = int.from_bytes(key[16:], "little")
    p = (1 << 130) - 5
    acc = 0
    for i in range(0, len(msg), 16):
        n = int.from_bytes(msg[i:i + 16] + b"\x01", "little")
        acc = (acc + n) * r % p
    return ((acc + s) & ((1 << 128) - 1)).to_bytes(16, "little")

def _pad16(n):
    return b"\x00" * ((16 - n % 16) % 16)

# ==== XChaCha20-Poly1305 ====
def _subkey(key, nonce24):
    return hchacha20(key, nonce24[:16]), b"\x00" * 4 + nonce24[16:24]

def aead_lock(key, nonce24, ad, plain):
    """Monocypher crypto_aead_lock: returns (mac16, cipher)."""
    k, n = _subkey(key, nonce24)
    auth_key = _chacha_block(k, 0, n)[:32]
    cipher = _chacha20_xor(k, n, 1, plain)
    mac = _poly1305(auth_key, ad + _pad16(len(ad)) + cipher + _pad16(len(cipher)) +
                    struct.pack("<QQ", len(ad), len(cipher)))
    return mac, cipher

def aead_unlock(key, nonce24, ad, mac, cipher):
    """Monocypher crypto_aead_unlock: the plain text, or None if it doesn't verify."""
    k, n = _subkey(key, nonce24)
    auth_key = _chacha_block(k, 0, n)[:32]
    want = _poly1305(auth_key, ad + _pad16(len(ad)) + cipher + _pad16(len(cipher)) +
                     struct.pack("<QQ", len(ad), len(cipher)))
    if not hmac.compare_digest(want, mac):
        return None
    return _chacha20_xor(k, n, 1, cipher)

def blake2b(data, key=b"", size=32):
    return hashlib.blake2b(data, key=key, digest_size=size).digest()

# ==== the mod's connection (net.inc) ====
import os
import time

PROTO = 64
NT_INIT, NT_REPLY, NT_DATA = 0xC1, 0xC2, 0xC3
INIT_LEN, REPLY_LEN, HDR, OVER = 88, 76, 16, 32
ZERO24 = bytes(24)

def test_psk():
    return hashlib.blake2b(b"H3Coop test friend on this PC", digest_size=32).digest()

def kdf(psk, label, *parts, size=32):
    return blake2b(label + b"".join(parts), key=psk, size=size)

def build_init(psk, e, cid, who, proto=PROTO):
    head = bytes([NT_INIT, proto, 0, 0]) + struct.pack("<I", cid) + x25519_public_key(e)
    mac, c = aead_lock(kdf(psk, b"H3Coop init 1", head), ZERO24, head, who + bytes(16))
    return head + c + mac

def open_init(psk, init):
    return aead_unlock(kdf(psk, b"H3Coop init 1", init[:40]), ZERO24, init[:40], init[72:88], init[40:72])

def derive(psk, mine, their_e, init, reply44):
    ss = x25519(mine, their_e)
    if ss == bytes(32):
        return None
    th = hashlib.blake2b(init + reply44, digest_size=32).digest()
    return kdf(psk, b"H3Coop data 1", ss, th, size=64), kdf(psk, b"H3Coop reply 1", ss, th)

def build_reply(psk, e, init, cid, player, who):
    head = bytes([NT_REPLY, PROTO, 0, player]) + init[4:8] + struct.pack("<I", cid) + x25519_public_key(e)
    d = derive(psk, e, init[8:40], init, head)
    if not d:
        return None, None
    K, kr = d
    mac, c = aead_lock(kr, ZERO24, head, who)
    return head + c + mac, K

def seal(key, rcid, ctr, sender, plain):
    head = bytes([NT_DATA, PROTO, sender, 0]) + struct.pack("<IQ", rcid, ctr)
    mac, c = aead_lock(key, struct.pack("<Q", ctr) + bytes(16), head, plain)
    return head + c + mac

class SecureSock:
    """The probe's socket, speaking the mod's encrypted protocol: sendto() seals, recvfrom()
    gives only packets that verified (the handshake is done inside). connect=(ip, port): the
    probe joins; None: it hosts."""

    def __init__(self, sock, connect=None, psk=None):
        self.sock, self.target, self.psk = sock, connect, psk or test_psk()
        self.host = connect is None
        self.who = os.urandom(16)
        self.e = os.urandom(32)
        self.cid = struct.unpack("<I", os.urandom(4))[0] or 1
        self.init = None if self.host else build_init(self.psk, self.e, self.cid, self.who)
        self.next_knock = 0.0
        self.live = False
        self.pending = None  # host: (init, reply, keys, their cid, my cid) of a knock not confirmed yet
        self.peer = None
        self.reset_row()

    def reset_row(self):
        self.tx = self.rx = None
        self.txctr, self.rxmax, self.seen, self.last_rx, self.their_e = 1, 0, set(), 0.0, None

    def tick(self):
        if self.host:
            return
        now = time.time()
        quiet = self.live and now - self.last_rx >= 2.0
        if (not self.live or quiet) and now >= self.next_knock:
            self.next_knock = now + (1.0 if self.live else 0.25)
            try:
                self.sock.sendto(self.init, self.peer if self.live else self.target)
            except OSError:
                pass

    def sendto(self, plain, addr=None):
        self.tick()
        if not self.live or len(plain) > 1168:
            return len(plain)
        pkt = seal(self.tx, self.their_cid, self.txctr, 0 if self.host else 1, plain)
        self.txctr += 1
        return self.sock.sendto(pkt, self.peer)

    def recvfrom(self, n):
        self.tick()
        if getattr(self, "inbox", None):  # (the rest of a bundle)
            return self.inbox.pop(0)
        while True:
            data, addr = self.sock.recvfrom(n)  # (raises BlockingIOError when empty)
            if not data:
                continue
            t = data[0]
            if t == NT_INIT and self.host and len(data) == INIT_LEN and data[1] == PROTO:
                self.on_init(data, addr)
            elif t == NT_REPLY and not self.host and len(data) == REPLY_LEN and data[1] == PROTO:
                self.on_reply(data, addr)
            elif t == NT_DATA and len(data) >= OVER and data[1] == PROTO:
                plain = self.on_data(data, addr)
                if plain and plain[:4] == b"H3X1":  # several packets in one (0.34.0)
                    self.inbox, at = [], 4
                    while at + 2 <= len(plain):
                        l = struct.unpack_from("<H", plain, at)[0]
                        at += 2
                        if l < 8 or at + l > len(plain):
                            break
                        self.inbox.append((plain[at:at + l], addr))
                        at += l
                    if self.inbox:
                        return self.inbox.pop(0)
                    continue
                if plain:
                    return plain, addr
            elif data[:4] == b"H3C1":  # an older mod, unencrypted: let the probe say so
                return data, addr

    def on_init(self, data, addr):
        if self.pending and self.pending[0] == data:
            self.sock.sendto(self.pending[1], addr)
            return
        who = open_init(self.psk, data)
        if who is None:
            return
        e = os.urandom(32)
        cid = struct.unpack("<I", os.urandom(4))[0] or 1
        reply, K = build_reply(self.psk, e, data, cid, 1, self.who)
        if reply:
            self.pending = (data, reply, K, struct.unpack_from("<I", data, 4)[0], cid)
            self.sock.sendto(reply, addr)

    def on_reply(self, data, addr):
        if struct.unpack_from("<I", data, 4)[0] != self.cid or data[2] != 0:
            return
        if self.live and (data[12:44] == self.their_e or time.time() - self.last_rx < 1.5):
            return
        d = derive(self.psk, self.e, data[12:44], self.init, data[:44])
        if not d or aead_unlock(d[1], ZERO24, data[:44], data[60:76], data[44:60]) is None:
            return
        K = d[0]
        self.reset_row()
        self.tx, self.rx, self.their_cid, self.my_cid = K[:32], K[32:], struct.unpack_from("<I", data, 8)[0], self.cid
        self.their_e, self.peer, self.live, self.last_rx = data[12:44], addr, True, time.time()
        print("probe: connected to the host; the connection is encrypted")
        self.sendto(b"")

    def on_data(self, data, addr):
        rcid, ctr = struct.unpack_from("<IQ", data, 4)
        keys = None
        if self.live and rcid == self.my_cid:
            keys = self.rx
        elif self.host and self.pending and rcid == self.pending[4]:
            keys = self.pending[2][:32]
        if keys is None or ctr == 0 or ctr in self.seen or (self.live and ctr + 960 <= self.rxmax and rcid == self.my_cid):
            return None
        plain = aead_unlock(keys, struct.pack("<Q", ctr) + bytes(16), data[:HDR], data[-16:], data[HDR:-16])
        if plain is None:
            return None
        if not (self.live and rcid == self.my_cid):  # the host: this joiner's keys work
            _, _, K, their, mine = self.pending
            self.reset_row()
            self.tx, self.rx, self.their_cid, self.my_cid = K[32:], K[:32], their, mine
            self.live, self.peer, self.pending = True, addr, None
            print("probe: the game joined; the connection is encrypted")
        self.seen.add(ctr)
        if ctr > self.rxmax:
            self.rxmax = ctr
            self.seen = {c for c in self.seen if c + 960 > ctr}
            self.peer = addr
        self.last_rx = time.time()
        return plain or None

def kat():
    """The same fixed secrets as net_crypto_test --kat: the same bytes."""
    psk = test_psk()
    ei = bytes(range(1, 33))
    er = bytes(range(100, 132))
    who = bytes(range(200, 216))
    who_h = bytes(range(50, 66))
    init = build_init(psk, ei, 0x11223344, who)
    reply, K = build_reply(psk, er, init, 0x55667788, 1, who_h)
    for name, v in (("psk", psk), ("init", init), ("reply", reply), ("K", K),
                    ("data", seal(K[:32], 0x55667788, 1, 1, b"H3C1 hello"))):
        print(name, v.hex())

if __name__ == "__main__" and len(__import__("sys").argv) > 1 and __import__("sys").argv[1] == "--kat":
    kat()
elif __name__ == "__main__":  # known answers: RFC 7748 6.1, and a round trip
    a = bytes.fromhex("77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a")
    b = bytes.fromhex("5dab087e624a8a4b79e17f8b83800ee66f3bb1292618b6fd1c2f8b27ff88e0eb")
    shared = bytes.fromhex("4a5d9d5ba4ce2de1728e3bf480350f25e07e21c947d19e3376f09b3c1e161742")
    assert x25519(a, x25519_public_key(b)) == shared == x25519(b, x25519_public_key(a))
    key, nonce = bytes(range(32)), bytes(range(24))
    mac, c = aead_lock(key, nonce, b"ad", b"hello world" * 20)
    assert aead_unlock(key, nonce, b"ad", mac, c) == b"hello world" * 20
    assert aead_unlock(key, nonce, b"ae", mac, c) is None
    print("h3crypto: ok")
