// Prints Monocypher's answers for fixed inputs; crypto_check.sh compares them with h3crypto.py
#include <stdio.h>
#include <string.h>
#include "../third_party/monocypher/monocypher.h"
static void hex(const char* n, const uint8_t* p, size_t l) { printf("%s ", n); for (size_t i = 0; i < l; i++) printf("%02x", p[i]); printf("\n"); }
int main(void) {
    uint8_t sk[32], pk[32], peer[32], sh[32], key[32], nonce[24], mac[16], msg[300], ct[300], h[32];
    for (int i = 0; i < 32; i++) sk[i] = (uint8_t)(i * 7 + 1), peer[i] = (uint8_t)(i * 13 + 5), key[i] = (uint8_t)(255 - i);
    for (int i = 0; i < 24; i++) nonce[i] = (uint8_t)(i * 3);
    for (int i = 0; i < 300; i++) msg[i] = (uint8_t)(i * 31);
    crypto_x25519_public_key(pk, sk); hex("pub", pk, 32);
    crypto_x25519(sh, sk, peer); hex("shared", sh, 32);
    crypto_aead_lock(ct, mac, key, nonce, (const uint8_t*)"H3X1abcd", 8, msg, 300);
    hex("mac", mac, 16); hex("ct", ct, 300);
    crypto_blake2b_keyed(h, 32, key, 32, msg, 300); hex("b2k", h, 32);
    return 0;
}
