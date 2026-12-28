// meet_special.inc: a name of the mod's own list, by a key on the PC (special.inc, 140)
static const char kTestPub[] = "f65333fa6303b6a23defd7de2af8aa461cb047ccbf12d4edd29ef3b1eba6706b";  // of the seed 0, 1, 2 ... 31; tools/namekey.py test says the same
static std::string TestSeed() { std::string s; char b[3]; for (int i = 0; i < 32; i++) snprintf(b, 3, "%02x", i), s += b; return s; }
static void SpecialSetup() {  // before the first frame
    g_special[7] = {"Tester", kTestPub};
    if (g_host) { FILE* f = fopen((std::string(g_dir) + "/h3coop-name.key").c_str(), "wb"); fputs((TestSeed() + "\n").c_str(), f); fclose(f); } else g_names.mine = "T.ESTER"; }
static void SpecialPlayed(const char* when) { Check(g_host ? PlayerName(0) == "Tester" && PlayerName(1) == "Player 2" : PlayerName(0) == "Tester", when); }
static void SpecialTest() {
    const auto cfg = g_cfg.mode; const Net link = g_link; const auto names = g_names; const auto mine = g_mySpecial; const uint32_t peer = E.peerSession, in = M.inSession;
    uint8_t seed[32], pub[32], sk[64]; SpecialHex(TestSeed(), seed); crypto_eddsa_key_pair(sk, pub, seed); std::string hex; char b[3]; for (uint8_t c : pub) snprintf(b, 3, "%02x", c), hex += b;
    printf("  (key of the test: %s)\n", hex.c_str()); Check(hex == kTestPub, "2480: the public half is what tools/namekey.py works out");
    g_special[7] = {"Tester", kTestPub}; uint8_t admin[32]; Check(SpecialHex(g_special[0].key, admin) && !strcmp(g_special[0].name, "Admin") && SpecialHex(g_special[1].key, admin) && SpecialOf("mr panda") == 1, "2481: the list: Admin and MrPanda, each with a whole key");
    Check(SpecialOf("Admin") == 0 && SpecialOf("a.d M_in!") == 0 && SpecialOf("Adminette") < 0 && SpecialOf("") < 0 && SpecialOf("...") < 0, "2482: written another way it's the same name, a longer one isn't");
    // the host hears a name over one connection; row 1 is another one
    g_cfg.mode = Config::HOST; g_link.host = true; for (auto& r : g_link.rows) r.state = ROW_FREE; NetRow& r = g_link.rows[0]; r.state = ROW_LIVE; r.player = 1; r.born = 1; memset(r.tx, 3, 32), memset(r.rx, 4, 32);
    NetRow joiner = r; memcpy(joiner.tx, r.rx, 32), memcpy(joiner.rx, r.tx, 32); memcpy(g_mySpecial.secret, sk, 64); uint8_t bind[32];
    auto sign = [&](const NetRow& row, bool asHost) { SpecialBind(row, false, asHost, bind); return SpecialSign(bind); };
    auto hear = [&](const std::string& name, const std::string* sig, uint32_t session) { E.peerSession = M.inSession = session; Wr w; w.u8(kNmName), w.u32(0), w.u32(0), w.u32(0), w.str(name); if (sig) w.str(*sig); OnNameMsg(w.s); return PlayerName(1); };
    const std::string good = sign(joiner, false); std::string bent = good; bent[40] ^= 1; NetRow other = joiner; other.tx[5] ^= 1; const std::string elsewhere = sign(other, false), mirrored = sign(joiner, true), cut = good.substr(0, 63);
    Check(hear("tester", &good, 21) == "Tester", "2483: with the key: the name, as the list writes it");
    Check(hear("Tester", nullptr, 22) == "Player 2" && hear("Tester", &bent, 23) == "Player 2" && hear("T e s t e r", &cut, 24) == "Player 2" && hear("Admin", &good, 25) == "Player 2", "2484: without it, with a bent or cut signature, or another's name: Player 2");
    Check(hear("Tester", &elsewhere, 26) == "Player 2" && hear("Tester", &mirrored, 27) == "Player 2", "2485: signed for another connection, or by the other side: worth nothing");
    Check(hear("Tester", &good, 28) == "Tester" && hear("Tester", &elsewhere, 28) == "Tester" && hear("Casey", nullptr, 28) == "Casey", "2486: one that comes late, for an older connection, takes nothing away; everybody else's name is as it was");
    std::string half; { Wr w; w.u8(kNmName), w.u32(0), w.u32(0), w.u32(0), w.str("Tester"); half = w.s + "\xff\xff"; } E.peerSession = M.inSession = 29; OnNameMsg(half); Check(PlayerName(1) == "Player 2", "2487: half a signature: Player 2");
    // a PC whose key isn't in the list, and an account that is called so
    auto look = [&](const std::string& file) { FILE* f = fopen(MeetPath("h3coop-name.key").c_str(), "wb"); fputs(file.c_str(), f); fclose(f); g_mySpecial = {}; int at = SpecialMine(); remove(MeetPath("h3coop-name.key").c_str()); return at; };
    Check(look(TestSeed()) == 7 && look(std::string(64, 'a')) == -1 && look("nonsense") == -1 && look("") == -1, "2488: the file: only a key of the list counts");
    std::string log; { FILE* f = fopen((std::string(g_dir) + "/h3coop.log").c_str(), "rb"); char c[4096]; size_t n; while (f && (n = fread(c, 1, sizeof(c), f)) > 0) log.append(c, n); if (f) fclose(f); }
    Check(log.find("a name of your own") != log.npos && log.find(TestSeed()) == log.npos && log.find("Tester") == log.npos, "2489: the log has neither the key nor the name");
    g_special[7] = {}; g_cfg.mode = cfg; g_link = link; g_names = names; g_mySpecial = mine; E.peerSession = peer; M.inSession = in; }
// A made-up name for whoever has none (nick.inc)
static void NickTest(const std::function<void(const char*)>& account) {
    const auto names = g_names; const auto me = g_meetMe; const auto mine = g_mySpecial; const uint32_t peer = E.peerSession, in = M.inSession; const auto cfg = g_cfg.mode; double t = NowSec() + 1000;
    auto fresh = [&](const char* id) { g_names = std::remove_reference<decltype(g_names)>::type(); g_meetMe = id; }; auto run = [&](double sec) { for (double e = t + sec; t < e;) t += 0.5, NameFrame(t); return g_names.mine; };
    E.peerSession = M.inSession = 0; g_cfg.mode = Config::HOST; g_mySpecial = {}; g_mySpecial.looked = true; const char *a = "00112233445566778899aabbccddeeff", *b = "10112233445566778899aabbccddeeff";
    account(""); fresh(a); const bool early = run(5).empty(); const std::string first = run(20); fresh(a); const std::string again = run(25); fresh(b); const std::string other = run(25);
    printf("  (made up: %s, %s)\n", first.c_str(), other.c_str());
    Check(early && !first.empty() && first == again && other != first && PlayerName(0) == other, "2490: no account's name: a moment later a made-up one, the same on this PC every time, another one elsewhere");
    fresh(""); Check(run(25).empty() && PlayerName(0) == "Player 1", "2491: nothing to make it from: Player 1, as before");
    fresh(a); run(25); account("Mia"); Check(run(5) == "Mia" && !g_names.nick, "2492: the account turns up later: its name");
    bool blank = true; for (const char* n : {"Player", "user", "Unknown", "Guest_123", "null", "\1\2\3"}) { account(n); fresh(a); blank &= run(25) == first; } Check(blank, "2493: a name that says nothing, or in letters that can't be shown: the made-up one");
    bool real = true; for (const char* n : {"PlayerOne", "Userina", "Guesty", "Noname99x"}) { account(n); fresh(a); real &= run(25) == n; } Check(real, "2494: a real one that only looks a little like that stays");
    account("Admin"); fresh(a); Check(run(25) == first, "2495: an account that's called like a name of the list, without its key: the made-up one");
    size_t longest = 0; bool fine = true; for (const char* h : kNickHow) for (const char* w : kNickWho) { const std::string n = std::string(h) + " " + w; longest = std::max(longest, n.size()); fine &= LobbyClean(n, 20) == n && SpecialOf(n) < 0 && !NickNeeded(n); }
    Check(fine && longest <= 20, "2496: every one of them fits, can be shown, and is nobody's own");
    std::string log; { FILE* f = fopen((std::string(g_dir) + "/h3coop.log").c_str(), "rb"); char c[4096]; size_t n; while (f && (n = fread(c, 1, sizeof(c), f)) > 0) log.append(c, n); if (f) fclose(f); }
    Check(log.find("you have a made-up one") != log.npos && log.find(first) == log.npos && log.find(a) == log.npos, "2497: the log says so, and not which");
    account(""); g_names = names; g_meetMe = me; g_mySpecial = mine; E.peerSession = peer; M.inSession = in; g_cfg.mode = cfg; }
