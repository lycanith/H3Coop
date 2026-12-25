// meet_wristlobby.inc: who's in your lobby and where, on the wrist menu's Kit page, with the menu's parts as the game names them
static int g_wlHits = 0;
static FakeObj* AtPath(FakeObj* o, std::string p) {
    while (o && !p.empty()) { size_t e = p.find('/'); std::string n = p.substr(0, e); p = e == p.npos ? "" : p.substr(e + 1); FakeObj* to = nullptr; for (auto* k : o->kids) if (k->a == n && !to) to = k; o = to; }
    return o; }
static FakeObj* Way(FakeObj* o, std::string p) {  // made as far as it isn't there
    while (!p.empty()) { size_t e = p.find('/'); std::string n = p.substr(0, e); p = e == p.npos ? "" : p.substr(e + 1); FakeObj* to = AtPath(o, n); o = to ? to : Node(n.c_str(), o); }
    return o; }
static void NewKit(bool odd = false) {  // odd: a game update moved the rifle's slot
    NewWrist("20261215C", 30); FakeObj* menu = g_wl->up;
    FakeObj* rim = Way(menu, odd ? "WearablesMenu/Canvas/body/sling/ui/empty" : "WearablesMenu/Canvas/body/slot sling/ui/empty"); Comp(rim, "Graphic"); Node("icon", rim);
    Comp(Way(menu, "SceneMenu/Canvas/Shadow"), "Graphic"); AtPath(menu, "SceneMenu")->active = false; Way(menu, "Notifications/Canvas/NotificationPanel")->active = false; }
static FakeObj* Panel() { return (FakeObj*)(Il2CppObject*)g_wlo.go; }
static std::string PanelSays() { FakeObj* t = (FakeObj*)(Il2CppObject*)g_wlo.text; std::string b = t ? t->go->b : "", s; bool tag = false; for (char c : b) { if (c == '<') tag = true; if (!tag) s += c; if (c == '>') tag = false; } return s; }
static bool PanelUp() { return Panel() && Shown(Panel()); }
static void WristLobbyTest() {
    static auto add = [](const char* c, const char* n, int argc, std::function<void*(FakeObj*, void**)> f) { K(c)->m.push_back(new FM{(void*)1, n, argc, f, {"x"}}); };
    add("Transform", "Find", 1, [](FakeObj* o, void** a) { return (void*)AtPath(o, Str(a[0])); });
    add("Graphic", "set_raycastTarget", 1, [](FakeObj*, void** a) { g_wlHits += !*(bool*)a[0]; return nullptr; });
    auto fresh = [](bool odd) { g_wlo = {}; if (g_wm) Gone(g_wm->go); g_sceneName = odd ? "Level 5" : "Level 4"; NewKit(odd); M_.nextAsk = NowSec() + 60; };
    M_.role = MEET_JOIN; Together(true); M_.seat = 1; g_fl.on = true; g_fl.names[0] = "Casey"; g_fl.names[1] = "Admin"; g_wh.look = NowSec() + 1e6; g_wh.mine = "Hub"; g_wh.theirs[0] = "Facility - Cold Storage"; g_wh.session[0] = E.peerSession;
    fresh(false); Frames(2.5); Check(!Panel(), "2450: the wrist menu is closed: nothing is made yet");
    WristOpen(true); Frames(0.1); FakeObj *menu = g_wl->up, *kit = AtPath(menu, "WearablesMenu"), *mail = AtPath(menu, "Notifications/Canvas/NotificationPanel");
    Check(PanelUp() && Panel()->up == menu && Panel()->kids.size() == 2 && !AtPath(Panel()->kids[0], "icon")->active, "2451: opened on Kit: the panel is there, with the game's rim, without the rifle in it");
    Check(PanelSays().find("Lobby  2/4\n") == 0 && PanelSays().find("Casey\nFacility - Cold Storage\n") != std::string::npos && PanelSays().find("Admin (you)\nHub") != std::string::npos, "2452: both of you, and where each one is");
    Check(Panel()->g[0] - Panel()->g[2] / 2 > 44.5f && fabsf(Panel()->g[1] + Panel()->g[3] / 2 - 43) < 0.1f && g_wlHits == 2, "2453: right of the squares, level with the hat's; the pointer goes through it");
    if (const char* to = getenv("WRIST_DUMP")) { FILE* f = fopen(to, "w"); fprintf(f, "%g %g %g %g\n%s", Panel()->g[0], Panel()->g[1], Panel()->g[2], Panel()->g[3], ((FakeObj*)(Il2CppObject*)g_wlo.text)->go->b.c_str()); fclose(f); }
    kit->active = false; Frames(0.05); const bool work = PanelUp(); kit->active = true; Frames(0.05); const bool back = PanelUp(); mail->active = true; Frames(0.05); const bool under = PanelUp(); mail->active = false; Frames(0.05);
    Check(!work && back && !under && PanelUp(), "2454: not on Work and Game, and not under the messages");
    FakeObj* was = Panel(); g_wh.theirs[0] = "Hub"; Frames(0.6); Check(Panel() == was && PanelSays().find("Casey\nHub\n") != std::string::npos, "2455: they go somewhere else: that, in the same panel");
    g_wh.theirs[0].clear(); Frames(0.6); Check(PanelSays().find("Casey\nOn the way") != std::string::npos, "2456: just come in, nothing said yet: on the way");
    Together(false); Frames(0.6); const std::string alone = PanelSays(); Together(true); Check(alone.find("Casey") == alone.npos && alone.find("Lobby  1/4") == 0 && alone.find("Nobody else is here yet") != alone.npos, "2457: they're gone: only you");
    Gone(g_wm->go); Frames(0.05); Check(!Panel(), "2458: the level is over: the panel is forgotten with its menu"); g_sceneName = "Level 6"; NewKit(); WristOpen(true); M_.nextAsk = NowSec() + 60; Frames(2.6); Check(PanelUp() && Panel() != was, "2459: ...and made anew on the next one");
    WristOpen(false); Frames(0.05); const bool shut = PanelUp(); WristOpen(true); Frames(0.05); const bool open = PanelUp(); M_.role = MEET_NOBODY; Frames(0.05); Check(!shut && open && !PanelUp(), "2460: co-op off: no panel"); M_.role = MEET_JOIN;
    fresh(true); WristOpen(true); Frames(2.5); Check(!Panel() && g_wlo.bad && WristLog().find("isn't built as expected") != std::string::npos && AtPath(g_wl->up, "SceneMenu/Canvas")->kids.size() == 1 && Has("Lobby Code"), "2461: a game update changed the menu: no panel, the code beside the version is still there");
    std::vector<WristRow> many(8, WristRow{"Somebody with 20 abc", "Facility - Cold Storage", false}); Check(WristHigh(8) <= 97 && WristHigh(2) > 40 && WristSays(many).find("<size=3.4>") != std::string::npos, "2462: eight players: smaller, and still beside the squares");
    Check(WristCut("Admin", 4.6f, 6) == "Admin" && WristCut("Facility - Cold Storage", 3.4f) == "Facility - Cold Storage" && WristCut("WWWWWWWWWWWWWWWWWWWW", 4.6f, 6) == "WWWWWWWWWWWW...", "2466: a very wide name is cut before the rim, the usual ones aren't");
    std::string log = WristLog(); Check(log.find("Casey") == log.npos && log.find("Cold Storage") == log.npos, "2463: no name and no place in the log");
    {   // messages nobody should trust
        const uint32_t s = E.peerSession, in = M.inSession; E.peerSession = M.inSession = 9; Wr w; w.u8(kNmWhere), w.str("<size=99>Hub</size>\n" + std::string(200, 'x')); const auto cfg = g_cfg.mode; g_cfg.mode = Config::JOIN; OnWhereMsg(w.s); const std::string got = g_wh.theirs[0]; OnWhereMsg(std::string("\x4c", 1)); OnWhereMsg("\x4c\xff\xff");
        Check(got.size() <= 32 && got.find('<') == got.npos && got.find('\n') == got.npos && g_wh.theirs[0] == got, "2464: a place is cleaned: no orders to the writing, not endlessly long; half a message does nothing");
        {   // the game itself had an update, and only one of you has it
            auto hear = [](const std::string& v) { g_noticeSaid.clear(); Wr w; w.u8(61), w.str(v); OnBuildMsg(w.s); return g_noticeSaid.empty() ? std::string() : g_noticeSaid.back(); };
            const auto was = g_builds; g_builds = {}; g_builds.mine = "20261221A"; g_names.theirs[0] = "Eve";
            const bool same = hear("20261221A").empty() && hear("").empty(); const std::string older = hear("20261210B"), newer = hear("20270105A"); OnBuildMsg(std::string("\x3d\x09", 2));
            Check(same && older == "Eve's H3VR2 is older than yours" && newer == "Your H3VR2 is older than Eve's. Update it", "3040: two versions of the game itself: both are told, and who has the older one; the same one: nothing");
            g_builds = was; g_names.theirs[0].clear(); }
        // their words come before their game counts as known: kept, not taken for somebody else's
        E.peerSession = 0; M.inSession = 11; { Wr h; h.u8(kNmWhere), h.str("Hangar"); OnWhereMsg(h.s); Wr n; n.u8(kNmName), n.u32(0), n.u32(0), n.u32(0), n.str("Eve"); OnNameMsg(n.s); } WhereFrame(NowSec()); NameFrame(NowSec()); E.peerSession = 11; WhereFrame(NowSec()); NameFrame(NowSec());
        const bool kept = g_wh.theirs[0] == "Hangar" && g_names.theirs[0] == "Eve"; E.peerSession = 12; WhereFrame(NowSec()); NameFrame(NowSec());
        Check(kept && g_wh.theirs[0].empty() && g_names.theirs[0].empty(), "2467: place and name a moment before the friend counts as known: kept; another game of theirs: forgotten"); g_names = {}; g_cfg.mode = cfg; E.peerSession = s; M.inSession = in; }
    g_fl.on = false; g_wh = {}; Together(false); MeetLeave(); }
