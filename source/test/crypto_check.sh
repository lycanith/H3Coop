#!/bin/bash
# h3crypto.py (the pretend friend's crypto) against Monocypher: the same bytes for the same inputs
cd "$(dirname "$0")" && gcc -O1 -o /tmp/crypto_check crypto_check.c ../third_party/monocypher/monocypher.c && /tmp/crypto_check > /tmp/cc_c.txt && python3 - <<'PY' > /tmp/cc_py.txt
import h3crypto as c
sk=bytes((i*7+1)&255 for i in range(32)); peer=bytes((i*13+5)&255 for i in range(32))
key=bytes(255-i for i in range(32)); nonce=bytes((i*3)&255 for i in range(24)); msg=bytes((i*31)&255 for i in range(300))
print("pub", c.x25519_public_key(sk).hex()); print("shared", c.x25519(sk, peer).hex())
mac, ct = c.aead_lock(key, nonce, b"H3X1abcd", msg); print("mac", mac.hex()); print("ct", ct.hex())
print("b2k", c.blake2b(msg, key=key).hex())
PY
python3 h3crypto.py && diff /tmp/cc_c.txt /tmp/cc_py.txt && echo "crypto: h3crypto.py matches Monocypher OK"
