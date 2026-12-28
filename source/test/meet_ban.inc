// meet_ban.inc: who comes into a lobby (guests.inc) and the lines in view about it (notice.inc)
static int Heard(const std::string& s) { int n = 0; for (auto& t : g_noticeSaid) n += t == s; return n; }
static std::string OwnFile(const char* name) { return GuestRead(name); }
static void BanTest() {
    g_names.mine = g_host ? "Annabel" : "Bobby"; g_names.nick = false; g_wh.look = NowSec() + 1e6; g_wh.mine = "Hub";
    auto lobby = [](const char* name) { if (g_host) { MeetLeave(); Frames(1.5); MeetGo(MEET_HOST, "", false); Frames(10, [] { return Said(MS_WAITING); }); Tell(name, M_.code); return M_.code; } std::string c = Hear(name, 60); MeetGo(MEET_JOIN, c, false); return c; };
    auto wait = [](const char* mine, const char* theirs) { Tell(mine, "x"); Hear(theirs, 60); };
    auto together = [] { Frames(30, [] { return Said(MS_CONNECTED); }); ToHub(); Frames(10, [] { return PeerLive() && E.peerSession; }); return PeerLive() && E.peerSession; };
    auto away = [](bool banned) { Frames(40, [] { return Said(MS_AWAY) || g_out.why; });  // in the main menu it's over at once: only the words are left, 0.65
        return ((Said(MS_AWAY) && M_.stopped && M_.banned == banned) || (g_out.why == (banned ? OUT_BANNED : OUT_KICKED) && M_.role == MEET_NOBODY)) && !PeerLive() && !E.peerSession && !MeetCanReturn(); };
    g_vo.told = true;  // 157: the hint about the microphone isn't counted
    const std::string code = lobby("b1");
    bool ok = together(); Frames(5, [] { return Heard("Bobby joined") || !g_host; });
    if (g_host) {
        const uint8_t* id = LobbyLastingId(1); Check(ok && id && !LobbyLastingId(0) && !LobbyLastingId(2) && !LobbyLastingId(99), "2600: the host knows who came, and only of that seat");
        Check(Heard("Bobby joined") == 1 && g_noticeSaid.size() == 1, "2601: said once: they joined");
        g_whitelist.add(id, "Bobby"); Check(g_whitelist.has(id) && !g_banned.has(id), "2602: on one list isn't on the other");
        wait("h1", "j1"); std::array<uint8_t, 16> who; memcpy(who.data(), id, 16); LobbyBan(1);
        Check(M_.s[1].secret.empty() && !PeerLive() && !LobbyLastingId(1) && g_banned.has(who.data()) && !g_whitelist.has(who.data()) && LobbyBanned().size() == 1 && LobbyBanned()[0].name == "Bobby", "2603: banned: gone at once, on the list by name, and off the whitelist");
        Frames(1); Check(Heard("Bobby was banned") == 1 && !Heard("Bobby left") && !Heard("Bobby lost the connection"), "2604: said that they were banned, not that they left");
        g_banned.all.clear(), g_banned.loaded = false; Check(g_banned.has(who.data()) && OwnFile("h3coop-banned.txt").find(" Bobby\n") != std::string::npos, "2605: the ban is in the file, for the next start of the game");
        Hear("j2", 60); Frames(1); Check(M_.role == MEET_HOST && M_.s[1].secret.empty() && !PeerLive() && Heard("Bobby joined") == 1, "2606: they come again as somebody the meeting point doesn't know: out before they were in");
    } else {
        Check(ok && !Heard("Annabel joined") && g_noticeSaid.empty(), "2601: the joiner isn't told that the host joined");
        wait("j1", "h1"); Check(away(true), "2607: the joiner is told: banned"); Frames(5.5); Check(!Heard("Annabel left") && !Heard("Annabel lost the connection"), "2607: ...and not that the host left");
        g_menu = true; g_sceneName = "Menu"; Frames(1); g_meetMe = std::string(32, 'a'); MeetGo(MEET_JOIN, code, false); Check(away(true), "2608: another room file: the ban still counts"); Tell("j2", "x");
    }
    if (g_host) g_menu = true, g_sceneName = "Menu";
    lobby("b2");
    if (g_host) { Hear("j3", 60); Frames(1); Check(M_.s[1].secret.empty() && !E.peerSession && Said(MS_WAITING) && Heard("Bobby joined") == 1, "2609: another lobby: they still don't get in, and the host's code goes on"); LobbyUnban(5); Check(LobbyBanned().size() == 1, "2610: (a number that isn't there: nothing happens)"); LobbyUnban(0); Check(LobbyBanned().empty(), "2610: unbanned"); }
    else { Check(away(true), "2609: another lobby: still banned"); Tell("j3", "x"); }
    lobby("b3"); g_noticeSaid.clear(); ok = together(); Check(ok, "2611: in the next lobby they're let in again");
    if (g_host) { Frames(5, [] { return Heard("Bobby joined"); }); Check(Heard("Bobby joined") == 1, "2611: ...and it's said"); wait("h4", "j4"); LobbyKick(1); Check(Heard("Bobby was kicked") == 1 && LobbyBanned().empty(), "2612: sent away only: no ban"); }
    else { wait("j4", "h4"); Check(away(false), "2612: ...and told so"); g_menu = true, g_sceneName = "Menu"; }
    if (g_host) g_menu = true, g_sceneName = "Menu";
    const std::string small = lobby("b5");  // 149: for two, and somebody else is in already
    if (g_host) {
        g_most = 2; g_noticeSaid.clear(); NetRow& other = g_link.rows[5]; auto sit = [&] { other.state = ROW_LIVE, other.known = true, other.player = 2, other.lastRx = NowSec(); };
        bool came = false; Frames(40, [&] { if (MeetLinkUp(M_.s[1].link)) sit(); came |= !M_.s[1].secret.empty(); return came && M_.s[1].secret.empty(); });
        Check(came && M_.s[1].secret.empty() && !E.peerSession && !Heard("Bobby joined") && g_awayId.empty() && g_awayWho.empty(), "3051: one too many: out before they were in, and not for good"); NetWipeRow(other); Frames(1); Tell("h6", "x");
        ok = together(); Check(ok && LobbyMost() == 2, "3052: a place is free again: the same code lets them in"); Hear("j6", 60); MostNext(); Check(LobbyMost() == 3, "3053: more may come from now on"); Hear("j7", 60); g_most = 4; g_menu = true, g_sceneName = "Menu";
    } else {
        Frames(40, [] { return Said(MS_FULL); }); Check(Said(MS_FULL) && M_.stopped && !PeerLive() && CoopWordsNow().big == "Full", "3051: they're told that it's full"); Hear("h6", 60);
        g_menu = true; g_sceneName = "Menu"; Frames(1); MeetGo(MEET_JOIN, small, false); ok = together(); Frames(5, [] { return LobbyMost() == 2; }); Check(ok && LobbyMost() == 2, "3052: ...and later they get in, and know for how many it is"); Tell("j6", "x");
        Frames(8, [] { return LobbyMost() == 3; }); Check(LobbyMost() == 3, "3053: ...also when the host changes it"); Tell("j7", "x"); g_menu = true, g_sceneName = "Menu"; }
    lobby("b4");
    if (g_host) {
        bool never = true; double t = 0, came = 0; Frames(40, [] { return Said(MS_CONNECTED); }); ToHub(); came = NowSec();
        Frames(30, [&] { never &= !PeerLive() && !E.peerSession && !LobbyLastingId(1); return M_.s[1].secret.empty(); }); t = NowSec() - came; printf("  (sent away after %.1f s)\n", t);
        Check(never && M_.s[1].secret.empty() && t > 5 && t < 20, "2613: a game that doesn't say who it is: nothing of it ever counts, and it's sent away after ten seconds"); Hear("j5", 60); MeetLeave(); Frames(1); Tell("h5", "x");
    } else {
        static auto tx = g_link.tx; g_link.tx = [](const uint8_t* p, size_t n, const sockaddr_in& a) { if (n != 52) tx(p, n, a); };  // 52: the id, sealed
        Frames(30, [] { return Said(MS_CONNECTED); }); ToHub(); bool never = true; Frames(40, [&] { never &= !PeerLive() && !E.peerSession; return Said(MS_AWAY) || Said(MS_GONE); }); Check(never, "2613: ...and it hears nothing of the host's game"); Tell("j5", "x"); Hear("h5", 60);
    }
    lobby("b6"); g_noticeSaid.clear();  // a game that floods (fairplay.inc)
    if (g_host) {
        ok = together(); const double from = NowSec(); bool stayed = false, told = false;
        Frames(70, [&] { stayed |= NowSec() - from > 15 && !M_.s[1].secret.empty(); told |= Heard("Bobby's game sends far too much. You can kick or ban them in Co-op") == 1 && !M_.s[1].secret.empty(); return M_.s[1].secret.empty(); });
        printf("  (removed after %.0f s)\n", NowSec() - from);
        Check(ok && stayed && told, "3070: a guest's game that floods yours: the host is told first");
        Check(M_.s[1].secret.empty() && !PeerLive() && M_.role == MEET_HOST && LobbyBanned().empty() && Heard("Bobby's game was flooding yours, so they were removed") == 1, "3071: ...and if it doesn't stop, it's removed, with a word why; the lobby goes on, and nobody is banned for good"); Hear("j8", 60);
    } else {
        ok = together(); Frames(70, [] { for (int i = 0; i < 4 && E.outbox.size() < 200; i++) QueueEvent(EV_ASK_RUN, 0); return Said(MS_AWAY); }); Check(ok && Said(MS_AWAY) && M_.stopped && !MeetCanReturn(), "3072: ...and it's told that it was sent away"); Tell("j8", "x"); }
}

static void ListsTest() {
    auto put = [](const std::string& t) { FILE* f = fopen(MeetPath("h3coop-banned.txt").c_str(), "wb"); fwrite(t.data(), 1, t.size(), f); fclose(f); g_banned.all.clear(); g_banned.loaded = false; };
    uint8_t a[16], b[16]; memset(a, 0xab, 16); memset(b, 0x1c, 16); const std::string A(32, 'x'), hexA = GuestHex(std::string((char*)a, 16)), hexB = GuestHex(std::string((char*)b, 16));
    put("# x\r\n" + hexA + " Mia\r\n\r\n" + hexB + "\n" + hexA.substr(0, 30) + " Tom\n" + A + " Eve\n" + std::string(32, '0') + " Nobody\n" + hexA + "Glued\n<b>\n" + hexB + " <size=9>Zoe\n" + hexA.substr(0, 9));
    Check(g_banned.has(a) && g_banned.has(b) && LobbyBanned().size() == 2 && LobbyBanned()[0].name == "Mia" && LobbyBanned()[1].name == "size9Zoe", "2614: a damaged file: every good line counts, once, the rest is left out, and names are cleaned");
    put(std::string(300000, 'a')); Check(LobbyBanned().empty(), "2614: ...a file of nonsense: nobody"); put(std::string(500, '\0')); Check(LobbyBanned().empty(), "2614: ...and one of nothing");
    remove(MeetPath("h3coop-banned.txt").c_str()); g_banned.loaded = false; Check(LobbyBanned().empty() && !g_banned.has(a) && !g_banned.has(nullptr), "2615: no file: nobody");
    for (int i = 0; i < 230; i++) { a[0] = (uint8_t)i; g_banned.add(a, "P" + std::to_string(i)); } g_banned.all.clear(); g_banned.loaded = false;
    a[0] = 29; bool old = g_banned.has(a); a[0] = 30; bool kept = g_banned.has(a); Check(LobbyBanned().size() == 200 && !old && kept && LobbyBanned()[199].name == "P229", "2616: 200 at most: the oldest go; all of them are read again");
    g_banned.add(a, "New name"); Check(LobbyBanned().size() == 200 && LobbyBanned()[199].name == "New name", "2617: the same one again: once, with the newer name");
    while (!LobbyBanned().empty()) LobbyUnban(0); g_banned.loaded = false; Check(LobbyBanned().empty(), "2617: ...all of them off again");
    const std::string mine = GuestMine(); Check(mine.size() == 16 && OwnFile("h3coop-id.txt").find("id=" + GuestHex(mine)) != std::string::npos && GuestUnhex(MeetLine(OwnFile("h3coop-id.txt"), "id")) == mine, "2618: this game's own number: made once and kept");
}

static FakeObj* Root() { return (FakeObj*)(Il2CppObject*)g_no.go; }
static bool NoticeUpNow() { return Root() && Root()->cached && Root()->active; }
static std::string Lines() { std::vector<std::pair<float, std::string>> v; if (NoticeUpNow()) for (auto& u : g_no.up) if (u.alpha > 0.5f) v.push_back({-g_no.slot[u.slot].y, ((FakeObj*)(Il2CppObject*)g_no.slot[u.slot].tr)->b}); std::sort(v.begin(), v.end()); std::string s; for (auto& l : v) s += (s.empty() ? "" : "|") + l.second; return s; }
static void Watch(double secs, bool menu = false) { for (double end = g_nt + secs; g_nt < end;) g_nt += 0.011, NoticeFrame((Il2CppObject*)player, 5, menu, g_nt); }
static void Clock() { g_nt = NowSec() + 1; g_no.scene = 5, g_no.sceneAt = g_nt - 9; }  // the lines' own clock runs ahead of the real one
static void Anew() { for (auto& l : g_no.last) l.clear(); }
static int g_askedCanvas = 0, g_askedComp = 0;
static Il2CppObject* StrictTr(Il2CppObject* o, const MethodInfo*) { g_askedCanvas += o == (Il2CppObject*)g_pp.canvas; g_askedComp += *(void**)o != (void*)U.GameObject; return o; }
static void NoticeTest() {
    // The real game crashes when a Transform is asked as a GameObject; here both are one thing, so it's counted
    static FM strict{(void*)StrictTr, "get_transform", 0, nullptr, {}}; U.mGoGetTransform = (const MethodInfo*)&strict;
    { g_mCompGo = H.mCompGameObject; static FM tr{(void*)f_go, "get_transform", 0, nullptr, {}}; g_mCompTr = (const MethodInfo*)&tr; static FM go{(void*)f_go, "get_gameObject", 0, nullptr, {}}; g_mCompGo = (const MethodInfo*)&go;
      FakeObj *n = Node("thing", nullptr), *c = Comp(n, "Image"); g_askedComp = 0;
      Check(CallObj0(U.mGoGetTransform, (Il2CppObject*)c) == (Il2CppObject*)n && !g_askedComp, "3110: a component asked as if it were a GameObject: asked the right way, the engine never sees it");
      Check(CallObj0(g_mCompGo, (Il2CppObject*)n) == (Il2CppObject*)n && CallObj0(U.mGoGetTransform, (Il2CppObject*)n) == (Il2CppObject*)n, "3111: ...the other way round too, and a right question stays as it is");
      g_mCompGo = g_mCompTr = nullptr; g_askedCanvas = 0; }
    static auto add = [](const char* c, const char* n, int argc, std::function<void*(FakeObj*, void**)> f) { K(c)->m.push_back(new FM{(void*)1, n, argc, f, {"x"}}); };
    add("Transform", "Find", 1, [](FakeObj* o, void** a) { return (void*)AtPath(o, Str(a[0])); });
    g_fl.on = false; ListsTest(); g_noticeSaid.clear(); g_no.wait.clear(), g_no.up.clear();
    MeetGo(MEET_HOST, "", false); WaitingRoom(); ToLevel(); for (auto* k : g_pmCanvas->kids) if (k->a == "shadow") Comp(k, "Graphic");
    NoticeSay("One", 4); g_nt = NowSec(); Watch(0.5); Check(!Root(), "2619: before the pause menu's writing is known there's nothing"); g_no.wait.clear(); Anew(); Frames(2.4); Clock(); pHead->pos = {1, 1.7f, 2}; pHead->rot = {0, 0, 0, 1};
    const size_t own = g_pmCanvas->kids.size(); Watch(0.5); Check(!Root(), "2619: ...and nothing is made while nothing is said");
    NoticeSay("Mia joined", 4); Watch(1); FakeObj* r = Root(); Vec3 to = r ? VAdd(r->pos, pHead->pos, -1) : Vec3{}; printf("  (%.2f %.2f %.2f)\n", to.x, to.y, to.z);
    Check(Lines() == "Mia joined" && !r->up && g_pmCanvas->kids.size() == own && fabsf(sqrtf(VDot(to, to)) - 1.2f) < 0.01f && to.z > 1 && fabsf(to.y + 0.41f) < 0.02f && fabsf(to.x) < 0.01f, "2620: a line 1.2 m ahead, 20 degrees down");
    FakeObj* plate = (FakeObj*)(Il2CppObject*)g_no.plate; Check(plate && plate->up == r && r->kids[0] == plate && r->kids.size() == 4 && plate->g[2] > 150 && plate->g[2] < 500 && plate->state > 500, "2621: the pause menu's dark piece behind it, as wide as the words"); Check(!g_askedCanvas, "3112: the pause menu's canvas, a Transform, is never asked as a GameObject (it crashed everybody who met)");
    pHead->rot = YawQuat(1.2f); Watch(0.05); Vec3 f = VNorm(VAdd(r->pos, pHead->pos, -1)); float soon = atan2f(f.x, f.z); Watch(1.5); f = VNorm(VAdd(r->pos, pHead->pos, -1)); float later = atan2f(f.x, f.z); Vec3 face = QRot(r->rot, {0, 0, 1}), side = QRot(r->rot, {1, 0, 0});
    printf("  (turned 1.2: %.2f after 0.05 s, %.2f after 1.5 s)\n", soon, later); Check(soon > 0.05f && soon < 0.5f && fabsf(later - 1.2f) < 0.03f && VDot(face, f) > 0.999f && fabsf(side.y) < 1e-3f, "2622: it follows the head softly, upright, turned to you");
    Watch(2); Check(!NoticeUpNow() && g_no.up.empty(), "2623: gone after its time");
    Anew(); NoticeSay("A", 5); NoticeSay("A", 5); NoticeSay("B", 5); NoticeSay("C", 5); NoticeSay("D", 5); Watch(1); bool three = Lines() == "A|B|C" && g_no.up.size() == 3; Watch(5); bool next = Lines() == "D"; Watch(6); Check(three && next && g_no.up.empty(), "2624: the same twice is said once; three at a time, the newest at the bottom, the next one after them");
    Anew(); NoticeSay("E", 9); Watch(0.5); NoticeSay("F", 9); g_localPaused = true; Watch(0.1); bool hid = !NoticeUpNow(); Watch(20); g_localPaused = false; Watch(0.5); bool there = Lines() == "E|F"; Watch(12); Check(hid && there, "2625: hidden in the pause menu, and there again after it");
    Anew(); Clock(); NoticeSay("G", 3); Watch(5, true); hid = !NoticeUpNow(); g_no.scene = 6; Watch(1); hid &= !NoticeUpNow(); Watch(2.5); there = Lines() == "G"; Watch(5); Check(hid && there, "2626: said while a scene loads: shown once you can see");
    Anew(); Clock(); for (int i = 0; i < 9; i++) NoticeSay("L" + std::to_string(i), 6); Watch(12); Check(g_no.wait.empty() && g_no.up.size() == 3 && Lines() == "L3|L4|L5", "2627: what couldn't be shown within ten seconds isn't shown any more"); Watch(9);
    std::string path = std::string(g_dir) + "/h3coop.cfg"; auto cfg = [&] { return GuestRead("h3coop.cfg"); }; Anew(); Clock(); const std::string before = cfg(); NoticeSay("H", 9); NoticeSay("P", 9, true); Watch(0.5); NoticesShow(false); Watch(0.5); bool only = Lines() == "P"; NoticeSay("I", 9); NoticeSay("Q", 9, true); Watch(0.5); only &= Lines() == "P|Q"; const std::string off = cfg(); g_no.read = false, g_no.shown = true; only &= !NoticesShown(); NoticesShow(true);
    if (!only || off.compare(0, before.size(), before)) printf("  (%d, now \"%s\", before:\n%s\n---\n%s)\n", only, Lines().c_str(), before.c_str(), off.c_str());
    Check(only && off.find("\nnotices=0\n") != off.npos && off.compare(0, before.size(), before) == 0 && cfg().find("\nnotices=1\n") != std::string::npos && NoticesShown(), "2628: switched off: gone, and kept in h3coop.cfg; prompts come all the same"); Watch(10);
    FakeObj* was = Root(); Gone(g_pmGo); ToLevel(); for (auto* k : g_pmCanvas->kids) if (k->a == "shadow") Comp(k, "Graphic"); Frames(2.4); Anew(); Clock(); NoticeSay("J", 3); Watch(1.5); Check(Lines() == "J" && Root() != was && !was->cached && g_no.plate, "2629: another level: made anew from its own menu"); Watch(4);
    Anew(); Clock(); NoticeSay("Speed", 30); double t0 = NowSec(); for (int i = 0; i < 2000; i++) { pHead->rot = YawQuat(sinf(i * 0.01f)); Watch(0.011); } double ms = (NowSec() - t0) / 2000 * 1000; t0 = NowSec(); g_no.wait.clear(), g_no.up.clear(); for (int i = 0; i < 20000; i++) Watch(0.001); double idle = (NowSec() - t0) / 20000 * 1000; printf("  (%.4f ms a frame with a line, %.5f without)\n", ms, idle); Check(ms < 0.2 && idle < 0.02, "2630: far below 0.2 ms, and next to nothing while nothing is shown"); NoticeOn(false);
}
static void WhoTest() {  // who came, left, went elsewhere: a clock of its own, two seats
    const double base = NowSec() + 10; double t = base; const auto mode = g_cfg.mode; g_cfg.mode = Config::HOST; g_link.host = true; g_link.ids = true; M_.role = MEET_HOST; const auto rx = g_lastRecv; const bool haveWas = g_haveRemote;
    auto& r = g_link.rows[0]; static MeetLink way; way.ready = 1;
    auto up = [&](bool on) { way.state = on ? JUICE_STATE_CONNECTED : JUICE_STATE_FAILED; };
    auto in = [&](uint8_t who, uint32_t session) { NetWipeRow(r); r.state = ROW_LIVE, r.player = 1, r.known = true; M_.s[1].secret = "s" + std::to_string(who); M_.s[1].id = std::string(16, (char)who); M_.s[1].link = &way; up(true); E.peerSession = session; g_haveRemote = true; };
    auto go = [&](double secs, bool live = true) { for (double end = t + secs; t < end; t += 0.05) { if (live) r.lastRx = t; g_lastRecv = NowSec() + (live ? 5 : -50); NoticeWhoFrame(t); } };
    auto named = [&](const char* n) { g_names.theirs[1] = n, g_names.session[1] = E.peerSession; };
    auto at = [&](const char* p) { g_wh.theirs[1] = p, g_wh.session[1] = E.peerSession; };
    auto said = [&](const char* what) { std::string s; for (auto& x : g_noticeSaid) s += (s.empty() ? "" : "|") + x; g_noticeSaid.clear(); Anew(); const bool ok = s == what; if (!ok) printf("  (said: %s)\n", s.c_str()); return ok; };
    g_nw.lobby = g_meetSerial, g_nw.mode = Config::HOST; for (auto& w : g_nw.w) w = NoticeWho(); g_wh.mine = "Hub"; said("");
    in(1, 21); go(1); bool ok = said(""); named("Mia"); at("Hub"); go(1); Check(ok && said("Mia joined"), "2631: said when the name is known");
    in(2, 22); g_names.theirs[1].clear(); g_nw.w[1] = NoticeWho(); go(2.5); ok = said(""); go(1); Check(ok && said("Player 2 joined"), "2631: ...or after three seconds without one");
    named("Tom"); at("Hub"); go(20); at("Proving Grounds"); go(3); ok = said(""); go(2); ok &= said("Tom went to Proving Grounds"); at("Hub"); go(1); Check(ok && said("Tom came to the Hub"), "2632: they go somewhere else, and come back to where you are");
    at("Facility - Cold Storage"); go(9); ok = said(""); g_wh.mine = "Facility - Cold Storage"; go(20); ok &= said(""); at("Between two levels"); go(2); g_wh.mine = "Between two levels"; go(20); ok &= said(""); g_wh.mine = "Facility - Two"; go(6); at("Facility - Two"); go(20); Check(ok && said(""), "2633: together, whoever arrives first: nothing is said");
    at("Hub - until the next level"); go(5); ok = said("Tom went to the Hub"); at("Hub"); go(5); ok &= said(""); at("Facility - Three"); go(14); ok &= said(""); go(3); Check(ok && said("Tom went to Facility - Three"), "2634: they died and wait in the Hub; then a level without you");
    go(40, false); ok = said(""); go(40); ok &= said(""); up(false); go(6, false); ok &= said(""); go(5, false); Check(ok && said("Tom lost the connection"), "2635: a long load isn't a lost connection; a way that's gone is, after a few seconds"); go(30, false); ok = said(""); in(2, 22); named("Tom"); go(5); Check(ok && said("Tom is back"), "2635: ...and they're back");
    NoticeLeft(0); E.peerSession = 0; g_haveRemote = false; NetWipeRow(r); go(20, false); Check(said("Tom left"), "2636: they quit: said once, and not that the connection was lost");
    in(3, 23); named("Eve"); go(4); ok = said("Eve joined"); M_.s[1].secret.clear(); go(0.2, false); Check(ok && said("Eve left"), "2636: ...also when only the meeting point knows");
    in(4, 24); r.known = false; named("Bob"); go(12); ok = said(""); Check(ok && !LobbyLastingId(1), "2637: somebody who hasn't said who they are: nothing is said, and they have no id"); NetWipeRow(r);
    // a joiner: the host
    g_cfg.mode = Config::JOIN; g_link.host = g_link.ids = false; M_.role = MEET_JOIN; M_.say = MS_CONNECTED; M_.seat = 1; in(5, 25); g_names.theirs[0] = "Casey", g_names.session[0] = 25; g_wh.theirs[0] = "Hub", g_wh.session[0] = 25; g_wh.mine = "Hub"; go(4); ok = said(""); g_wh.theirs[0] = "Sandbox"; go(5); ok &= said("Casey went to Sandbox");
    NoticeLeft(0); E.peerSession = 0; go(5, false); ok &= said("Casey left"); in(5, 26); g_names.theirs[0] = "Casey", g_names.session[0] = 26; go(4); ok &= said("Casey is back"); M_.say = MS_AWAY; NetWipeRow(r); go(9, false); Check(ok && said(""), "2638: a joiner hears of the host: gone elsewhere, left, back; nothing when sent away");
    M_.s[1] = MeetSeat(); NetWipeRow(r); E.peerSession = 0; g_cfg.mode = mode; g_lastRecv = rx, g_haveRemote = haveWas; g_wh = {}; MeetLeave();
    std::string log = WristLog(); Check(log.find("Mia") == log.npos && log.find("Casey") == log.npos && log.find("Cold Storage") == log.npos && log.find(GuestHex(GuestMine())) == log.npos && log.find(std::string(16, 'a')) == log.npos, "2639: no name, place or id in the log");
}
