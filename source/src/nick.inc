// nick.inc: a name for whoever has none
// Names are the Meta accounts' (lobby.inc)
static const char* const kNickHow[] = {"Crispy", "Smoky", "Spicy", "Toasty", "Salty", "Peppered", "Sizzling", "Golden", "Rusty", "Sleepy", "Lucky", "Sneaky",
                                       "Dizzy", "Grumpy", "Jolly", "Speedy", "Fancy", "Cosmic", "Mighty", "Brave", "Clumsy", "Wobbly", "Frosty", "Mellow"};
static const char* const kNickWho[] = {"Pretzel", "Mustard", "Ketchup", "Pickle", "Onion", "Relish", "Bratwurst", "Salami", "Pepperoni", "Chorizo", "Burger", "Nacho",
                                       "Waffle", "Biscuit", "Taco", "Dumpling", "Meatball", "Noodle", "Cheddar", "Popcorn", "Bagel", "Muffin", "Radish", "Turnip"};
static const int kNickHows = sizeof(kNickHow) / sizeof(*kNickHow), kNickWhos = sizeof(kNickWho) / sizeof(*kNickWho);
static bool NickOff() {
    static const bool off = TEST_SWITCH("NICK_OFF");
    return off;
}
static std::string NickOf(const std::string& me) {           // "" without a number to make it from
    if (NickOff() || me.empty()) return "";
    static const char label[] = "H3Coop nick 1";
    uint8_t h[32];
    crypto_blake2b_ctx c;
    crypto_blake2b_init(&c, 32);
    crypto_blake2b_update(&c, (const uint8_t*)label, sizeof(label));
    crypto_blake2b_update(&c, (const uint8_t*)me.data(), me.size());
    crypto_blake2b_final(&c, h);
    return std::string(kNickHow[(h[0] | h[1] << 8) % kNickHows]) + " " + kNickWho[(h[2] | h[3] << 8) % kNickWhos];
}
// An account's name that says nothing: what a shop or a game without one puts there for everybody
static bool NickNeeded(const std::string& account) {
    if (NickOff()) return account.empty();
    std::string bare;
    for (unsigned char c : account)
        if (c < 128 && isalpha(c)) bare += (char)tolower(c);
    for (const char* n : {"player", "user", "username", "unknown", "unnamed", "noname", "guest", "anonymous", "null", "none", "default", "name", "oculususer", "metauser", "questuser"})
        if (bare == n) return true;
    return account.empty();
}
