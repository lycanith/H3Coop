// special.inc: a name of one's own, tied to a PC
// Everybody's name is their Meta account's
struct SpecialName { const char *name, *key; };              // key: the public half, 64 hex digits
static SpecialName g_special[8] = {
    {"Admin", "6c3005f23dc5718b76976ee90a0b92c63035689a83c335a78fa7059fd9019549"},
    {"MrPanda", "252965f907c992ad0c6bde583f816c75a2aef911bee157422ca475d33b03f481"},
};
static struct {
    bool looked = false;
    int at = -1;                                             // which of the list this PC is
    uint8_t secret[64];
} g_mySpecial;
static bool SpecialOff() {
    static const bool off = TEST_SWITCH("NAMEKEY_OFF");
    return off;
}
static bool SpecialHex(const std::string& s, uint8_t out[32]) {
    if (s.size() < 64) return false;
    for (int i = 0; i < 64; i++) {
        const char c = s[i];
        const int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (v < 0) return false;
        out[i / 2] = (uint8_t)(i & 1 ? out[i / 2] | v : v << 4);
    }
    return true;
}
static std::string SpecialBare(const std::string& s) {
    std::string r;
    for (unsigned char c : s)
        if (c < 128 && isalnum(c)) r += (char)tolower(c);
    return r;
}
static int SpecialOf(const std::string& name) {              // which name of the list that is, or -1
    if (SpecialOff() || name.empty()) return -1;
    const std::string bare = SpecialBare(name);
    for (int i = 0; i < 8; i++)
        if (g_special[i].name && SpecialBare(g_special[i].name) == bare) return i;
    return -1;
}
static int SpecialMine() {
    if (SpecialOff()) return -1;
    if (g_mySpecial.looked || !g_dataDir[0]) return g_mySpecial.at;
    g_mySpecial.looked = true;
    const std::string t = MeetFile("h3coop-name.key");
    if (t.empty()) return -1;
    uint8_t seed[32], pub[32], theirs[32];
    if (SpecialHex(t, seed)) {
        crypto_eddsa_key_pair(g_mySpecial.secret, pub, seed);
        for (int i = 0; i < 8; i++)
            if (g_special[i].name && SpecialHex(g_special[i].key, theirs) && !memcmp(pub, theirs, 32)) g_mySpecial.at = i;
    }
    crypto_wipe(seed, sizeof(seed));
    if (g_mySpecial.at < 0) crypto_wipe(g_mySpecial.secret, 64);
    LOG("a name of your own: %s (140)", g_mySpecial.at >= 0 ? "this PC has one" : "h3coop-name.key is here, but no name of this version belongs to it");
    return g_mySpecial.at;
}
// What's signed: whose name it is (host or not) and the two keys of the connection it goes over
static void SpecialBind(const NetRow& r, bool iAmHost, bool hostSigns, uint8_t out[32]) {
    static const char label[] = "H3Coop name 1";
    crypto_blake2b_ctx c;
    crypto_blake2b_init(&c, 32);
    crypto_blake2b_update(&c, (const uint8_t*)label, sizeof(label));
    const uint8_t who = hostSigns ? 1 : 2;
    crypto_blake2b_update(&c, &who, 1);
    crypto_blake2b_update(&c, iAmHost ? r.tx : r.rx, 32);
    crypto_blake2b_update(&c, iAmHost ? r.rx : r.tx, 32);
    crypto_blake2b_final(&c, out);
}
static const NetRow* SpecialRow(int seat) {                  // the newest way to that player
    const NetRow* best = nullptr;
    for (auto& r : g_link.rows)
        if (r.state == ROW_LIVE && (!IsHost() || r.player == seat) && (!best || r.born > best->born)) best = &r;
    return best;
}
static std::string SpecialSign(const uint8_t bind[32]) {
    uint8_t sig[64];
    crypto_eddsa_sign(sig, g_mySpecial.secret, bind, 32);
    return std::string((const char*)sig, 64);
}
static bool SpecialProven(int which, const std::string& sig, int seat) {
    uint8_t key[32], bind[32];
    if (sig.size() != 64 || !SpecialHex(g_special[which].key, key)) return false;
    for (auto& r : g_link.rows) {                            // just after a new connection the old one may still be there
        if (r.state != ROW_LIVE || (IsHost() && r.player != seat)) continue;
        SpecialBind(r, IsHost(), !IsHost(), bind);
        if (!crypto_eddsa_check((const uint8_t*)sig.data(), key, bind, 32)) return true;
    }
    return false;
}
