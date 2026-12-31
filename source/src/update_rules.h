// The mod's own update: what the loader (libmain_shim.cpp) and the mod (update.inc) must agree on
// An update is the mod's library as it is, with 96 bytes behind it
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../third_party/monocypher/monocypher.h"

static const uint8_t kUpdateKey[32] = {
#include "update_key.h"
};
static const size_t kUpdateTail = 96, kUpdateLeast = 200 * 1024, kUpdateMost = 24 * 1024 * 1024;
static const int kUpdateTries = 3;  // so often in a row it may start without getting to the main menu: then the version that came with the game's file runs again

static bool UpdateVersion(const char* s, int v[3]) {
    for (int i = 0; i < 3; i++) {
        if (*s < '0' || *s > '9') return false;
        v[i] = 0;
        while (*s >= '0' && *s <= '9') if ((v[i] = v[i] * 10 + (*s++ - '0')) > 9999) return false;
        if (*s++ != (i < 2 ? '.' : 0)) return false;
    }
    return true;
}
static bool UpdateNewer(const char* a, const char* than) {
    int x[3], y[3];
    if (!UpdateVersion(a, x) || !UpdateVersion(than, y)) return false;
    for (int i = 0; i < 3; i++) if (x[i] != y[i]) return x[i] > y[i];
    return false;
}
static void UpdateSum(const uint8_t* lib, size_t n, const uint8_t version[16], uint8_t out[64]) {
    uint8_t sum[64];
    crypto_blake2b(sum, 64, lib, n);
    crypto_blake2b_ctx c;
    crypto_blake2b_init(&c, 64);
    crypto_blake2b_update(&c, (const uint8_t*)"H3-Linked update 1", 18);
    crypto_blake2b_update(&c, version, 16);
    crypto_blake2b_update(&c, sum, 64);
    crypto_blake2b_final(&c, out);
}
// A whole file: signed by us, and which version it says it is
static bool UpdateGood(const uint8_t* f, size_t n, char version[17], const uint8_t key[32] = kUpdateKey) {
    if (n < kUpdateLeast + kUpdateTail || n > kUpdateMost || memcmp(f, "\177ELF", 4)) return false;
    const uint8_t* t = f + n - kUpdateTail;
    int v[3];
    if (memcmp(t + 16, "H3LUPDT1", 8)) return false;
    memcpy(version, t, 16), version[16] = 0;
    if (!UpdateVersion(version, v)) return false;
    uint8_t sum[64];
    UpdateSum(f, n - kUpdateTail, t, sum);
    return crypto_eddsa_check(t + 32, key, sum, 64) == 0;
}
// Its files are in the game's own inner folder, where no other app can write
static bool UpdatePath(char* out, size_t n, const char* home, const char* name) { return home && *home && (size_t)snprintf(out, n, "%s/h3linked-%s", home, name) < n; }
static uint8_t* UpdateRead(const char* path, size_t* n) {  // freed by whoever asks
    FILE* f = fopen(path, "rb");
    if (!f) return nullptr;
    uint8_t* b = nullptr;
    long size = fseek(f, 0, SEEK_END) ? -1 : ftell(f);
    if (size > 0 && (size_t)size <= kUpdateMost && !fseek(f, 0, SEEK_SET) && (b = (uint8_t*)malloc((size_t)size)) && fread(b, 1, (size_t)size, f) != (size_t)size) free(b), b = nullptr;
    fclose(f);
    *n = b ? (size_t)size : 0;
    return b;
}
static bool UpdateWrite(const char* path, const void* b, size_t n) {  // whole or not at all
    char tmp[1200];
    if ((size_t)snprintf(tmp, sizeof(tmp), "%s.new", path) >= sizeof(tmp)) return false;
    FILE* f = fopen(tmp, "wb");
    if (!f) return false;
    const bool ok = fwrite(b, 1, n, f) == n;
    if (fclose(f) || !ok || rename(tmp, path)) return remove(tmp), false;
    return true;
}
static int UpdateNumber(const char* path) { size_t n; uint8_t* b = UpdateRead(path, &n); const int v = b && n >= 1 && b[0] >= '0' && b[0] <= '9' ? b[0] - '0' : 0; free(b); return v; }
static bool UpdateIsBad(const char* home, const char* version) {  // it didn't get to the main menu
    char p[1100];
    size_t n = 0;
    uint8_t* b = UpdatePath(p, sizeof(p), home, "bad") ? UpdateRead(p, &n) : nullptr;
    const bool bad = b && n == strlen(version) && !memcmp(b, version, n);
    free(b);
    return bad;
}
// The loader: which library to start
static bool UpdatePick(const char* home, const char* own, char* path, size_t n, char version[17], const uint8_t key[32] = kUpdateKey) {
    char tries[1100], bad[1100];
    if (!UpdatePath(path, n, home, "update.so") || !UpdatePath(tries, sizeof(tries), home, "tries") || !UpdatePath(bad, sizeof(bad), home, "bad")) return false;
    size_t size = 0;
    uint8_t* b = UpdateRead(path, &size);
    if (!b) return false;
    const bool good = UpdateGood(b, size, version, key);
    free(b);
    if (!good || !UpdateNewer(version, own)) return remove(path), remove(tries), false;
    const int had = UpdateNumber(tries);
    if (had >= kUpdateTries) return UpdateWrite(bad, version, strlen(version)), remove(path), remove(tries), false;
    const char now = (char)('1' + had);
    return UpdateWrite(tries, &now, 1);  // it can't be counted: it isn't tried
}
