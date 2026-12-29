// menu_pages.inc: public lobbies in the main menu, the settings in the pause menu, names above heads
static int g_live = 0, g_canvasMode = -1, g_rays = 0; static bool g_wall = false; static float g_tint = -1; static int g_tints = 0;
static void LobbyGame() {
    static auto add = [](const char* c, const char* n, int argc, std::function<void*(FakeObj*, void**)> f) { K(c)->m.insert(K(c)->m.begin(), new FM{(void*)1, n, argc, f, {"x"}}); };
    for (const char* n : {"Selectable", "Canvas", "CanvasRenderer", "Graphic"}) K(n);
    add("Selectable", "set_interactable", 1, [](FakeObj* o, void** a) { o->go->state = *(bool*)a[0] ? 1 : 2; g_live++; return nullptr; });
    add("Canvas", "set_renderMode", 1, [](FakeObj*, void** a) { g_canvasMode = *(int*)a[0]; return nullptr; });
    add("Canvas", "set_additionalShaderChannels", 1, [](FakeObj*, void**) { return nullptr; });
    add("GameObject", "Internal_AddComponentWithType", 1, [](FakeObj* o, void** a) { return (void*)Comp(o, ((FC*)((FakeObj*)a[0])->f[11])->name); });
    add("Graphic", "get_canvasRenderer", 0, [](FakeObj* o, void**) { return (void*)o->go; });
    add("CanvasRenderer", "SetColor", 1, [](FakeObj* o, void** a) { g_tint = ((float*)a[0])[3]; o->state = (int)(g_tint * 1000); g_tints++; return nullptr; });
    U.GameObject = (Il2CppClass*)K("GameObject"); g_fl.on = true; }
// every button that shows, and every writing: none over another, none outside
static bool Tidy(FakeObj* canvas, float left, float right, float bottom, float top, const char* page) {
    struct Box4 { std::string who; float x, y, w, h; }; std::vector<Box4> v;
    for (FakeObj* o : canvas->kids) {
        if (!o->active || o->a.compare(0, 7, "H3Coop ")) { if (!o->active || o->a != "Quit Button" || canvas != g_pmCanvas) continue; }
        bool text = !o->comps.empty() && !strcmp(((FC*)o->comps[0]->k)->name, "TextMeshProUGUI"); if (text && (o->b.empty() || o->b == " ")) continue;
        v.push_back({o->a + " " + o->b, o->g[0], o->g[1], o->g[2], o->g[3]}); }
    if (canvas == g_pmCanvas) v.push_back({"PAUSED", 0, 134, 1000, 123});
    bool ok = !v.empty();
    for (size_t i = 0; i < v.size(); i++) {
        auto& a = v[i]; if (a.x - a.w / 2 < left || a.x + a.w / 2 > right || a.y - a.h / 2 < bottom || (a.who != "PAUSED" && a.y + a.h / 2 > top)) ok = false, printf("  (%s: %s is outside)\n", page, a.who.c_str());
        for (size_t k = 0; k < i; k++) { auto& b = v[k]; if (fabsf(a.x - b.x) < (a.w + b.w) / 2 - 0.5f && fabsf(a.y - b.y) < (a.h + b.h) / 2 - 0.5f) ok = false, printf("  (%s: %s and %s lie over each other)\n", page, a.who.c_str(), b.who.c_str()); } }
    return ok; }
static bool TidyMenu(const char* page) { return Tidy(g_canvas, -745, 745, -608, 245, page); }
static bool TidyPause(const char* page) { return Tidy(g_pmCanvas, -500, 500, -500, 72.6f, page); }
static bool Read(FakeObj* o, const std::string& what) { if (!o->active) return false; if (o->b.find(what) != std::string::npos) return true; for (auto* k : o->kids) if (Read(k, what)) return true; return false; }  // can be read somewhere in there
static LobbyRow Row(const char* id, const char* name, const char* place, int in = 1, bool storage = false, bool fits = true, const char* version = "0.49.0") {
    LobbyRow r; r.id = id, r.name = name, r.place = place, r.in = in, r.storage = storage, r.fits = fits, r.version = version, r.most = 4; return r; }
static void Answer(std::vector<LobbyRow> rows, bool more = false, LobbySay say = LS_HERE) { Frames(0.15); g_lobbyRows = rows, g_lobbyMore = more, g_lobbySay = say; Frames(0.1); }
static void WaitingRoom() { Frames(8, [] { return Said(MS_WAITING); }); M_.nextAsk = NowSec() + 999; Frames(0.1); }

static void PagesTest() {
    Frames(1.5); bool tidy = true;
    Press(CB_MAIN); Frames(0.1); Check(See(CB_HOST) && See(CB_JOIN) && See(CB_LIST) && Thing(CB_LIST)->g[0] == 414 && Says(CB_LIST) == "Public Lobbies", "2150: Co-op: Host, Join and Public lobbies side by side"); tidy &= TidyMenu("choose"); Dump("choose");
    { auto y = [](int i) { return CoopItemOf(i).textY; }; auto at = [](int i) { FakeObj* t = (FakeObj*)(Il2CppObject*)g_cm.t[i].title; return t ? t->go->g[1] : -999.f; };
      Check(y(CB_HOST) == y(CB_JOIN) && y(CB_JOIN) == y(CB_LIST) && y(CB_LIST) == y(CB_FRIEND) && at(CB_HOST) == at(CB_LIST) && at(CB_JOIN) == at(CB_LIST) && Thing(CB_HEAD)->g[0] == 0 && Thing(CB_FIND)->g[0] == 0, "3277: the titles of the four choices stand at one height; the list's title and Search are in the middle"); }
    Press(CB_HOST); Frames(0.1); bool two = See(CB_PRIVATE) && See(CB_PUBLIC) && !See(CB_HOST) && M_.role == MEET_NOBODY && !g_fl.publics; tidy &= TidyMenu("private or public"); Dump("private or public");
    Press(CB_MAIN); Check(two && g_cm.page == CP_CHOOSE, "2151: Host asks private or public first; nothing is open yet, and Back is the first page");
    { Press(CB_JOIN); bool grey = true; for (int k = 0; k < 4; k++) grey &= See(CB_MORE0 + k) && Thing(CB_MORE0 + k)->state == 2; for (int k = 0; k < 32; k++) grey &= Thing(CB_KEY0 + k)->state != 2; tidy &= TidyMenu("type");
      Check(grey && !See(CB_MORE0 + 5), "3054: the code's keyboard: I, L, O and U look greyed out, the others don't; no space bar"); Press(CB_MAIN); }
    Press(CB_HOST);
    { const bool four = See(CB_MOST) && Says(CB_MOST) == "Max Players: 4"; Press(CB_MOST); Frames(0.1); const bool less = Says(CB_MOST) == "Max Players: 2" && g_cm.page == CP_KIND && M_.role == MEET_NOBODY && LobbyMost() == 2; Press(CB_MOST); Frames(0.1); const bool more = Says(CB_MOST) == "Max Players: 3"; Press(CB_MOST); Frames(0.1);
      Check(four && less && more && Says(CB_MOST) == "Max Players: 4", "3050: how many can play is chosen there too, before the lobby is made"); }
    Press(CB_PRIVATE); WaitingRoom(); std::string code = CoopCode(M_.code);
    Check(IsHost() && Says(CB_BIG) == code && g_fl.publics == 1 && !g_fl.wants && See(CB_SWITCH) && Says(CB_SWITCH) == "Make It Public" && !See(CB_CODE), "2152: Private: the code, and it's told to be private"); tidy &= TidyMenu("private"); Dump("hosting, private");
    Press(CB_SWITCH); bool way = g_fl.wants && Says(CB_SAY).find("Making your lobby public") != std::string::npos && !Read(g_canvas, code); g_fl.pub = true, g_fl.wants = false; Frames(0.1);
    Check(way && Says(CB_BIG) == "Public Lobby" && !Read(g_canvas, code) && See(CB_CODE) && Says(CB_SWITCH) == "Make It Private", "2153: made public: the code can't be read any more, from the first moment on"); tidy &= TidyMenu("public"); Dump("hosting, public");
    Press(CB_CODE); bool shown = Says(CB_BIG) == code; Press(CB_MAIN); Press(CB_MAIN); Frames(0.1); Check(shown && See(CB_BIG) && !Read(g_canvas, code), "2154: a press shows it; the next time the page is opened it's hidden again");
    Check(WristWords().find("Public Lobby (1/4)") == 0 && WristWords().find(code) == std::string::npos, "2155: ...and it isn't on the wrist either");
    { uint8_t was = M_.say; bool ok = true; for (int s : {MS_CONNECTING, MS_HARD, MS_CONNECTED, MS_LOST}) { M_.say = s; CoopWords w = CoopWordsNow(); ok &= (w.say + w.big + w.why + w.brief).find(code) == std::string::npos && !w.say.empty(); } M_.say = was; Check(ok, "2156: ...whatever is going on meanwhile"); }
    Press(CB_SWITCH); Check(!g_fl.wants && Says(CB_BIG) == code && !See(CB_CODE), "2157: made private again: the code is back");
    Press(CB_STOP); Press(CB_HOST); Press(CB_PUBLIC); WaitingRoom(); bool wants = g_fl.wants; g_fl.wants = false; g_lobbySay = LS_NOTYET; Frames(0.1);
    Check(wants && Says(CB_WHY).find("aren't open yet") != std::string::npos && Says(CB_WHY).find("private") != std::string::npos && Says(CB_BIG) == CoopCode(M_.code), "2158: Public, but the meeting point has no list: said so, and the lobby is there with its code"); Dump("hosting, no list yet"); Press(CB_STOP);
    // the list
    Press(CB_LIST); Check(g_fl.asks == 1 && !g_fl.page && g_fl.find.empty() && See(CB_NONE) && Says(CB_NONE) == "Looking for lobbies..." && !See(CB_ROW0), "2159: Public lobbies: asked for the first page, and it says so"); Dump("list, asking");
    std::vector<LobbyRow> seven = {Row("id-a", "Mia", "In the Hub"), Row("id-b", "Tom", "The Facility", 4), Row("id-c", "Ada_L", "Hub", 1, false, false, "0.48.0"), Row("id-d", "<size=900>Zoe</size>", "Sandbox", 1, true), Row("id-e", "ABCDEFGHIJKLMNOPQRSTUVWXYZ", "A place with a very long name that never seems to end"), Row("id-f", "Kim", "Hub"), Row("id-g", "Lou", "Hub")};
    Answer(seven, true); shown = See(CB_ROW0) && See(CB_ROW0 + 4) && !See(CB_NONE);
    Check(shown && Says(CB_ROW0) == "Mia's lobby" && Under(CB_ROW0).find("In the Hub") == 0 && Under(CB_ROW0).find("1 of 4") != std::string::npos && Under(CB_ROW0).find("Resources kept") != std::string::npos && Under(CB_ROW0 + 3).find("Open resources") != std::string::npos, "2160: the rows: whose, what they play, 1 of 4, and about the storage"); tidy &= TidyMenu("list"); Dump("list");
    Check(Says(CB_ROW0 + 3).find('<') == std::string::npos && Says(CB_ROW0 + 4) == "ABCDEFGHIJKLMNOPQRSTUVWX's lobby", "2161: a name can't give orders to the menu, and isn't endless");
    Tap(Thing(CB_ROW0 + 1)); Frames(0.1); Tap(Thing(CB_ROW0 + 2)); Frames(0.1);
    Check(g_cm.page == CP_LIST && !g_cm.anim && M_.role == MEET_NOBODY && Under(CB_ROW0 + 1).find("Full") != std::string::npos && Under(CB_ROW0 + 2).find("Other version: 0.48.0") != std::string::npos && Thing(CB_ROW0 + 1)->state == 2 && Thing(CB_ROW0 + 2)->state == 2 && Thing(CB_ROW0)->state != 2, "2162: full, or another version: said, greyed out, and pressing does nothing");
    int asks = g_fl.asks; bool first = !See(CB_PREV) && See(CB_NEXT); Press(CB_NEXT);
    Check(first && g_fl.asks == asks && Says(CB_ROW0) == "Kim's lobby" && See(CB_ROW0 + 1) && !See(CB_ROW0 + 2) && Says(CB_PAGE) == "Page 2" && Thing(CB_ROW0 + 1)->state != 2, "2163: the first page: only forward; there: the rest of what came"); Press(CB_NEXT);
    bool asked = g_fl.asks == asks + 1 && g_fl.page == 1 && See(CB_NONE); Answer({Row("id-h", "Eva", "Hub")}); Check(asked && Says(CB_ROW0) == "Eva's lobby" && !See(CB_NEXT) && See(CB_PREV) && Says(CB_PAGE) == "Page 3", "2164: ...then the next page is asked for");
    Press(CB_PREV); asked = g_fl.page == 0; Answer(seven, true); asked = asked && Says(CB_ROW0) == "Kim's lobby" && Says(CB_PAGE) == "Page 2"; Press(CB_PREV); Check(asked && Says(CB_ROW0) == "Mia's lobby" && !See(CB_PREV) && Says(CB_PAGE) == "Page 1", "2165: back: the end of the page before, then its beginning");
    // searching
    Press(CB_FIND); int keys = 0; for (int i = CB_KEY0; i < CB_KEYEND; i++) keys += See(i); for (int i = CB_MORE0; i < CB_MOREEND; i++) keys += See(i); tidy &= TidyMenu("search"); Dump("search");
    for (int k = 0; k < 4; k++) keys -= Thing(CB_MORE0 + k)->state == 2; Press(CB_KEY0 + 10); Press(CB_MORE0); Press(CB_MORE0 + 4); Press(CB_KEY0 + 1); Press(CB_DELETE); Check(keys == 38 && g_lm.find == "AI_" && Says(CB_TYPED) == "AI__" && g_cm.typed.empty(), "2166: Search: the code's keys, and those a name can have besides");
    Press(CB_GO); asked = g_fl.find == "AI_" && !g_fl.page; Answer({}); asked = asked && g_cm.page == CP_LIST && Says(CB_NONE) == "No public lobby with this name." && Says(CB_FIND) == "Show All" && Says(CB_HEAD).find("AI_") != std::string::npos;
    Press(CB_FIND); Check(asked && g_fl.find.empty() && g_cm.page == CP_LIST, "2167: it's looked for, nothing there is said; Show all: the whole list again"); Answer({});
    std::map<std::string, int> said = {{Says(CB_NONE), 1}}; bool plain = !Says(CB_NONE).empty(); for (LobbySay s : {LS_NOTYET, LS_NONET, LS_WAIT, LS_FULLUP, LS_NONE}) { Press(CB_FRESH); Answer({Row("id-x", "Old", "Hub")}, false, s); plain &= See(CB_NONE) && !See(CB_ROW0) && Says(CB_NONE).size() > 10; said[Says(CB_NONE)] = 1; if (s == LS_NOTYET) Dump("list, not open yet"); }
    Check(plain && said.size() == 6, "2168: no list, for whatever reason: each said in its own words, and nothing to press");
    Press(CB_FRESH); Frames(0.2); g_lm.askedAt -= 21; Frames(0.1); Check(Says(CB_NONE).find("Can't reach the internet") == 0, "2169: no answer at all: said after 20 seconds");
    // joining
    Press(CB_FRESH); Answer({seven[0], seven[5]}); g_lobbyRows[0].id = "id-other"; Press(CB_ROW0); Frames(0.1); Check(g_fl.joined == "id-a" && g_cm.page == CP_STATUS && Says(CB_SAY) == "Joining Mia's lobby." && See(CB_STOP), "2170: a press joins the one that was read there"); tidy &= TidyMenu("joining"); Dump("joining from the list");
    M_.say = MS_LOST; Frames(0.05); CoopWords w = CoopWordsNow(); Check(w.say.find("Mia") != std::string::npos && w.say.find("friend") == std::string::npos, "2171: ...and it's called by its host's name, not \"your friend\"");
    MeetStop(MS_FULL); Frames(0.1); asks = g_fl.asks; shown = Says(CB_BIG) == "Full" && See(CB_AGAIN); Press(CB_AGAIN); Check(shown && g_cm.page == CP_LIST && g_fl.asks == asks + 1 && M_.role == MEET_NOBODY, "2172: somebody was quicker: said, and Try again is a fresh list");
    Answer({seven[0]}); Press(CB_ROW0); Press(CB_STOP); Check(g_cm.page == CP_LIST && M_.role == MEET_NOBODY && !g_lm.byList, "2173: Stop: the list again");
    g_newGame[1] = false; Answer({seven[0]}); int loads = g_loads; Press(CB_ROW0); Together(true); Frames(5, [] { return g_options->active; }); Frames(0.1); Check(g_options->active && g_loads == loads + 1, "2174: connected: on to standing or seated by itself, as after a code"); BackToMenu(); Frames(0.2); Press(CB_STOP); Together(false);
    if (g_cm.page == CP_LIST) Press(CB_MAIN); g_meetOld.role = MEET_JOIN, g_meetOld.code = "K7M4QP", g_meetOld.at = time(nullptr); Frames(0.1); shown = See(CB_FRIEND) && See(CB_LIST); tidy &= TidyMenu("choose, four"); Dump("choose, four"); g_meetOld.code = "";
    Check(shown && tidy, "2175: four to choose from; and on no page anything lies over anything else");
    if (g_cm.page != CP_CLOSED) Press(CB_MAIN);

    // ==== the pause menu: the host ====
    g_fl.names[0] = "Casey", g_fl.names[1] = "Mia"; g_fl.pub = g_fl.wants = false; g_lobbySay = LS_NONE; tidy = true;
    MeetGo(MEET_HOST, "", false); WaitingRoom(); code = CoopCode(M_.code); ToLevel(); Frames(2.4); PauseOpen(true); PPress(PB_MAIN);
    Check(PSee(PB_SET) && !PSee(PB_CODE) && PThing(PB_SET)->g[0] == 0 && PSays(PB_BIG) == code && PSays(PB_WHO) == "Players: 1 of 4: Casey (you)", "2176: pause menu, private lobby: the code, who's in by name, and Settings"); tidy &= TidyPause("host, alone");
    PPress(PB_SET); Check(PSee(PB_NAMES) && PSee(PB_PUBLIC) && PSee(PB_STORE) && !PSee(PB_KICK) && !PSee(PB_LEAVE) && Shown(g_pmUn) && !Shown(g_pmCol), "2177: Settings: names, public or private, the storage; nobody to send away yet");
    Together(true); Frames(0.2); Check(PSee(PB_KICK) && PSays(PB_KICK) == "Kick Mia", "2178: somebody comes in while the page is open: there at once"); tidy &= TidyPause("settings, host"); PDump("pause: settings, host");
    PPress(PB_PUBLIC); bool going = g_fl.wants && PSays(PB_PUBLIC).find("going public") != std::string::npos; g_fl.pub = true, g_fl.wants = false; Frames(0.05); Check(going && PSays(PB_PUBLIC) == "This lobby: public", "2179: public with one press");
    PPress(PB_MAIN); shown = PSays(PB_BIG) == "Public Lobby" && !Read(g_pmCanvas, code) && PSee(PB_CODE); tidy &= TidyPause("host, public"); PDump("pause: host, public"); PPress(PB_CODE); bool there = PSays(PB_BIG) == code; PauseOpen(false); PauseOpen(true); PPress(PB_MAIN);
    Check(shown && there && PSays(PB_BIG) == "Public Lobby" && !Read(g_pmCanvas, code), "2180: its code only after a press, and hidden again when the menu was shut");
    g_fl.pub = false; Frames(0.05); Check(PSays(PB_BIG) == code && !PSee(PB_CODE) && PThing(PB_SET)->g[0] == 0, "2181: it stops being public elsewhere: the page follows at once");
    PPress(PB_SET); PPress(PB_PUBLIC); g_fl.wants = false; g_lobbySay = LS_FULLUP; Frames(0.05); Check(PSays(PB_PUBLIC) == "This lobby: private" && PSays(PB_NOTE).find("closed for now") != std::string::npos, "2182: it can't be public now: said why"); tidy &= TidyPause("settings, with a note");
    PPress(PB_STORE); bool closed = !g_fl.storage && PSays(PB_STORE).find("off") != std::string::npos; PPress(PB_STORE); Check(closed && g_fl.storage && PSays(PB_STORE).find(": on") != std::string::npos, "2183: the storage and money: off and on again");
    // PvP, everybody's own switch
    { const auto was = PV; const bool layer = g_hitLayerOk; const auto hook = orig_Distribute; PV.tried = PV.ok = PV.layer = g_hitLayerOk = true; orig_Distribute = [](PvArr, const MethodInfo*) {}; PV.mine = PF.theirs = false; const bool haveWas = g_haveRemote; const double recvWas = g_lastRecv; g_haveRemote = true, g_lastRecv = NowSec() + 60; Frames(0.05);
      bool page = PSee(PB_PVP) && PSays(PB_PVP) == "PvP: off"; tidy &= TidyPause("settings, all five"); PDump("pause: settings, all five"); PPress(PB_PVP); page &= PV.mine && PSays(PB_PVP) == "PvP: on. Mia hasn't yet";
      PF.theirs = true, PF.theirsFrom = M.inSession = 5; Frames(0.05); page &= PSays(PB_PVP) == "PvP: on for everybody"; PPress(PB_PVP); page &= !PV.mine && PSays(PB_PVP) == "PvP: off. Mia wants to"; tidy &= TidyPause("settings, PvP wanted");
      Check(page && tidy, "2540: PvP in the settings: off, waiting for the other, on, and who wants to"); PV = was, g_hitLayerOk = layer, orig_Distribute = hook, g_haveRemote = haveWas, g_lastRecv = recvWas; Frames(0.05); }
    // sending away
    PPress(PB_KICK); PPress(PB_LEAVE); shown = PSays(PB_SAY) == "Kick Mia?" && !g_fl.kicked; tidy &= TidyPause("send away?"); PDump("pause: send away?"); Frames(0.6); PPress(PB_MAIN); Check(shown && g_pp.page == PP_SET && !g_fl.kicked, "2184: sending away asks first, twice isn't a yes, and Back is no");
    PPress(PB_KICK); Frames(0.6); g_fl.names[1] = "Tom"; Tap(PThing(PB_LEAVE)); Frames(0.05); Check(!g_fl.kicked && g_pp.page == PP_SET && PSays(PB_KICK) == "Kick Tom", "2185: somebody else sits there by then: nobody is sent away");
    PPress(PB_KICK); Frames(0.6); PPress(PB_LEAVE); Check(g_fl.kicked == 1 && g_pp.page == PP_SET && PSays(PB_NOTE) == "Tom was kicked" && M_.role == MEET_HOST, "2186: Yes: away, and the lobby stays open");
    { auto& k = g_pmCanvas->kids; auto at = [&](FakeObj* o) { return std::find(k.begin(), k.end(), o) - k.begin(); }; bool under = true; for (int i = 0; i < PB_COUNT; i++) under &= at(PThing(i)) < at(g_pmModal); Check(under && tidy, "2187: nothing over the game's own question, PAUSED or Unstuck, nor over each other"); }
    Together(false); PauseOpen(false); MeetLeave(); ToMenu();
    // ...and somebody who came by the list
    g_fl.names[1] = "Mia"; g_lm.byList = true, g_lm.host = "Casey"; FakeJoin("id-a"); M_.seat = 1; g_cm.went = g_meetSerial; Together(true); Frames(0.2); ToLevel(); Frames(2.4); PauseOpen(true); PPress(PB_MAIN);
    Check(PSays(PB_SAY) == "You're in Casey's lobby." && PSays(PB_BIG) == "Public Lobby" && PSays(PB_WHO).find("Players: 2 of 4: Casey, Mia (you)") == 0 && !PSee(PB_CODE), "2188: a guest: whose lobby, and who's in"); tidy = TidyPause("guest"); PDump("pause: guest");
    PPress(PB_SET); shown = PSee(PB_NAMES) && !PSee(PB_PUBLIC) && !PSee(PB_STORE) && !PSee(PB_KICK) && PSays(PB_NOTE).find("You may use") == 0; g_fl.storage = false; Frames(0.05); tidy &= TidyPause("settings, guest"); PDump("pause: settings, guest");
    Check(shown && PSays(PB_NOTE).find("isn't sharing") != std::string::npos && tidy, "2189: ...only what's theirs to set, and what the host allows, also when that changes"); g_fl.storage = true; Together(false); ToMenu();
    std::string log = WristLog(); Check(log.find("Mia") == log.npos && log.find("Casey") == log.npos && log.find("id-a") == log.npos, "2190: no name and no lobby's id in the log");
}

static FakeObj* Name() { return (FakeObj*)(Il2CppObject*)g_tag.go; }
static bool NameUp() { return Name() && Name()->cached && Name()->active; }
static double g_nt = 0;  // a clock of its own: these are the mod's frames alone
static void Look(double secs, bool body = true) { for (double end = g_nt + secs; g_nt < end;) g_nt += 0.011, g_ghostVisible = body, NamesFrame(g_nt); g_ghostVisible = false; }
static void NamesTest() {
    static bool (*ray)(Vec3, float, Vec3, void*, float, int, int, const MethodInfo*) = [](Vec3, float, Vec3, void*, float, int, int, const MethodInfo*) { g_rays++; return g_wall; };
    g_fl.names[1] = "Mia"; MeetGo(MEET_HOST, "", false); WaitingRoom(); ToLevel(); Frames(2.4); g_mSphereCast = MI(ray); g_bodyMask = 1; g_nt = NowSec() + 10;
    auto stand = [](float x, float y, float z) { g_myHeadPos = {0, 1.7f, 0}; g_smooth[0] = {}; g_smooth[0].px = x, g_smooth[0].py = y, g_smooth[0].pz = z; };
    stand(0, 1.7f, 5); size_t own = g_pmCanvas->kids.size(); Look(1.5); FakeObj* n = Name();
    Check(NameUp() && n->b == "Mia" && !n->up && g_canvasMode == 2 && g_pmCanvas->kids.size() == own && n->pos.y > 2.16f && n->pos.y < 2.25f && n->pos.z == 5 && g_tint == 1, "2191: the name is above their head, in the pause menu's writing, standing free in the world");
    bool faces = n != nullptr; for (Vec3 at : {Vec3{3, 1.7f, 4}, Vec3{-6, 1.2f, -2}, Vec3{0.1f, 5, -3}, Vec3{2, -3, 0}}) { stand(at.x, at.y, at.z); Look(0.1); if (!n) break; Vec3 f = QRot(n->rot, {0, 0, 1}), s = QRot(n->rot, {1, 0, 0}), to = VNorm(VAdd(n->pos, g_myHeadPos, -1)); faces &= VDot(f, to) > 0.9999f && fabsf(s.y) < 1e-3f; }
    Check(faces, "2192: turned to you from every side, and never tilted");
    auto tint = [&](float d) { stand(0, 1.38f, d); Look(0.5); return NameUp() ? g_tint : 0; }; float a = tint(0.4f), b = tint(1), c = tint(6), d = tint(30), e = tint(40); printf("  (at 0.4, 1, 6, 30, 40 m: %.2f %.2f %.2f %.2f %.2f)\n", a, b, c, d, e);
    Check(!a && b > 0.2f && b < 0.8f && c == 1 && d > 0.2f && d < 0.8f && !e, "2193: fading out very close and far away");
    stand(0, 1.7f, 6); Look(1); g_wall = true; Look(0.45); bool gone = !NameUp(); g_wall = false; Look(0.45); bool back = NameUp(); g_rays = 0; Look(2); int rays = g_rays; g_bodyMask = 0; Look(0.5); bool none = !NameUp(); g_bodyMask = 1; Look(0.5);
    Check(gone && back && rays >= 8 && rays <= 11 && none, "2194: not through walls, by five rays a second; where walls aren't known, no name");
    Look(0.02, false); gone = !NameUp(); g_nt += 0.011, g_ghostVisible = true, NamesFrame(g_nt); bool slow = !NameUp() || g_tint < 0.2f; Look(0.5); back = NameUp(); g_fl.names[1] = "<b>Tom"; Look(0.05); bool other = n && n->b == "bTom";
    Check(gone && slow && back && other, "2195: gone in the same frame as their body, and another name when somebody else is in");
    // the setting, in the player's own file
    std::string path = std::string(g_dir) + "/h3coop.cfg"; auto text = [&] { std::string t; FILE* f = fopen(path.c_str(), "rb"); char q[4096]; size_t k; while (f && (k = fread(q, 1, sizeof(q), f)) > 0) t.append(q, k); if (f) fclose(f); return t; };
    std::string before = text(); NamesShow(false); Look(0.05); gone = !NameUp(); std::string off = text(); NamesShow(true); NamesShow(false); NamesShow(true); std::string on = text(); NamesShow(false); g_nm.read = false, g_nm.shown = true; bool kept = !NamesShown(); NamesShow(true);
    Check(gone && kept && !before.empty() && off.compare(0, before.size(), before) == 0 && off.find("\nnames=0\n") != off.npos && on.find("\nnames=1\n") != on.npos && on.size() == off.size() && on.find("names=", on.find("\nnames=") + 7) == on.npos, "2196: switched off: gone, and remembered in h3coop.cfg; nothing else in there changes");
    FakeObj* old = Name(); Gone(g_pmGo); ToLevel(); Frames(2.4); g_nt = fmax(g_nt, NowSec()) + 5; Look(1.5); Check(old && !old->cached && NameUp() && Name() != old, "2197: another level: made anew from its own menu, the old one is gone");
    double t0 = NowSec(); for (int i = 0; i < 20000; i++) { g_smooth[0].px = sinf(i * 0.01f) * 8; g_nt += 0.011, g_ghostVisible = true, NamesFrame(g_nt); } double ms = (NowSec() - t0) / 20000 * 1000; g_ghostVisible = false; printf("  (%.4f ms a frame, with the checks for errors on)\n", ms); Check(ms < 0.2 && NameUp(), "2198: far below 0.2 ms a frame");
    { // ---- 5967-5973 (HEALTHBAR_OFF): how much health they have left, beside the head
      { const BarPlace a = HealthBarPlace(1), b = HealthBarPlace(3), c = HealthBarPlace(8), d = HealthBarPlace(30); Check(a.size >= 0.003f && a.size <= b.size && b.size <= c.size && c.size <= d.size && a.out >= 0.26f && a.up > 0.09f && c.up < 0.001f && d.up < 0.001f, "6029: close up the bar is no smaller than 27 cm, clear of the head and higher; far off as high as the head (158, BARPLACE_OFF)"); }
      static auto add = [](const char* c, const char* n, int argc, std::function<void*(FakeObj*, void**)> f) { K(c)->m.insert(K(c)->m.begin(), new FM{(void*)1, n, argc, f, {"x"}}); };
      add("Transform", "Find", 1, [](FakeObj* o, void** a) { std::string way = Str(a[0]) + "/"; for (size_t e; o && (e = way.find('/')) != std::string::npos; way.erase(0, e + 1)) { FakeObj* next = nullptr; for (FakeObj* k : o->kids) if (!next && k->a == way.substr(0, e)) next = k; o = next; } return (void*)o; });
      add("Image", "set_fillAmount", 1, [](FakeObj* o, void** a) { o->go->g[8] = *(float*)a[0]; return nullptr; }); K("PlayerHealthDisplay"); g_fieldAt["bar"] = 1; g_fieldAt["fillMinMax"] = 2;
      auto menu = [] { FakeObj *c = Node("WristMenuCanvas", nullptr), *h = Node("health bar", Node("BottomBar", c)), *d = Comp(h, "PlayerHealthDisplay"); for (const char* n : {"shadow", "bar", "fill"}) { FakeObj* o = Node(n, h); Comp(o, "Image"), Comp(o, "Graphic"); if (o->a == "fill") d->f[1] = o->comps[0]; } *(Vec2*)&d->f[2] = {0.1f, 0.9f}; g_wcp.canvas = (Il2CppObject*)c; return h; };
      auto pw = PW; PW.offHealth = 0x40, PW.offMax = 0x44; g_wlo.find = FindMethod(U.Transform, "Find", 1); FakeObj* wrist = menu(); auto Bar = [] { return (FakeObj*)(Il2CppObject*)g_barOf[g_who].go; }; auto up = [&] { return Bar() && Bar()->cached && Bar()->active; };
      auto left = [](int b) { g_remote.flags = (uint16_t)(b << 8 | 5); }; auto shows = [&] { for (FakeObj* k : Bar()->kids) if (k->a == "fill") return k->g[8]; return -1.f; }; const uint16_t flags = g_remote.flags; g_nt = fmax(g_nt, NowSec()) + 5;
      Check(HealthByte(100, 100) == 255 && HealthByte(0, 100) == 1 && HealthByte(-5, 100) == 1 && HealthByte(50, 100) == 128 && !HealthByte(NAN, 100) && !HealthByte(5, 0), "5967: what's told of your health: all of it, none, half, not known (158)");
      stand(0, 1.7f, 5); left(0); Look(1.5); bool none = !up() && NameUp(); left(255); Look(1.5); FakeObj* b = Bar();
      Check(none && up() && !b->up && b->pos.x > 0.2f && b->pos.x < 0.35f && fabsf(b->pos.y - 1.7f - HealthBarPlace(5).up) < 0.02f && fabsf(shows() - 0.9f) < 0.001f && NameUp(), "5968: a bar beside their head, on your right, full; none before it's known (158)");
      bool script = false; for (FakeObj* c : b ? b->comps : std::vector<FakeObj*>{}) script |= c->k == K("PlayerHealthDisplay") && c->cached; Check(b && !script && wrist->active && wrist->up && wrist->comps[0]->cached, "5969: ...a copy without the wrist's own script, and the wrist's is untouched (158)");
      left(128); Look(0.05); bool half = b && fabsf(shows() - 0.5f) < 0.005f; left(1); Look(0.05); Check(half && fabsf(shows() - 0.1f) < 0.001f, "5970: hurt: it goes down, as far as the wrist's own would (158)");
      left(200); g_wall = true; Look(0.45); bool wall = !up(); g_wall = false; Look(0.45); bool back = up(); Look(0.02, false); Check(wall && back && !up(), "5971: ...gone behind a wall and with their body, as the name (158)");
      Look(0.5); NamesShow(false); Look(0.05); bool off = !up() && !NameUp(); NamesShow(true); Look(0.5); Check(off && NameUp() && up(), "5972: one switch for the name and the bar (158)");
      b = Bar(); Gone((FakeObj*)(Il2CppObject*)g_wcp.canvas); menu(); Look(1.5); Check(b && !b->cached && up() && Bar() != b, "5973: another level's wrist menu: made anew, the old one is gone (158)");
      g_remote.flags = flags; g_wcp.canvas = nullptr; Look(0.05); HealthBarGone(); PW = pw; }
    Check(WristLog().find("Tom") == std::string::npos, "2199: no name in the log"); MeetLeave();
}
