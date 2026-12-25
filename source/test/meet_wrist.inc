// meet_wrist.inc: the code on your wrist (wristcode.inc), with a pretend wrist menu
static FakeObj *g_wm = nullptr, *g_wl = nullptr;  // the wrist menu, the object its version stands on
static int g_wmSearches = 0, g_wmWrites = 0, g_wmWrap = 1, g_wmOver = 3; static bool g_wmAuto = true; static float g_wmGrey = 0.6f; static std::string g_wmVersion; static bool g_wmBlank = false;
static void* f_wristFind(Il2CppObject* type, int, int, const MethodInfo*) {
    bool is = ((FakeObj*)type)->f[11] == K("WristMenuManager"); g_wmSearches += is; is = is && g_wm && g_wm->cached;
    auto* a = (char*)calloc(1, 0x30); *(uint32_t*)(a + 0x18) = is; ((void**)(a + 0x20))[0] = is ? g_wm : nullptr; return a; }
static void WristOpen(bool on) { *(bool*)&g_wm->f[1] = on; }
static void NewWrist(const char* version, float width) {
    FakeObj* go = Node("Wrist Menu", nullptr); g_wm = Comp(go, "WristMenuManager"); g_wl = Node("Version", go, 0, 0, width, 30); g_wl->b = version;
    g_wm->f[0] = Comp(g_wl, "TextMeshProUGUI"); g_wmWrap = 1, g_wmOver = 3, g_wmAuto = true, g_wmGrey = 0.6f; g_wmVersion = version; WristOpen(false);
    g_eachFrame = [] { if (g_wm && g_wm->cached && *(bool*)&g_wm->f[1]) ((FakeObj*)g_wm->f[0])->go->b = g_wmVersion; }; }
static void WristGame() {
    MenuGame();
    static auto add = [](const char* c, const char* n, int argc, std::function<void*(FakeObj*, void**)> f) { K(c)->m.insert(K(c)->m.begin(), new FM{(void*)1, n, argc, f, {"x"}}); };
    const char* T = "TextMeshProUGUI"; K("WristMenuManager"); g_fieldAt["_versionLabel"] = 0; g_fieldAt["open"] = 1;
    add(T, "get_text", 0, [](FakeObj* o, void**) { return (void*)MkStr(o->go->b.c_str()); });
    add(T, "set_text", 1, [](FakeObj* o, void** a) { o->go->b = Str(a[0]); g_wmWrites += o->go == g_wl; return nullptr; });
    add(T, "get_textWrappingMode", 0, [](FakeObj*, void**) { return Box(g_wmWrap); }); add(T, "set_textWrappingMode", 1, [](FakeObj*, void** a) { g_wmWrap = *(int*)a[0]; return nullptr; });
    add(T, "get_overflowMode", 0, [](FakeObj*, void**) { return Box(g_wmOver); }); add(T, "set_overflowMode", 1, [](FakeObj*, void** a) { g_wmOver = *(int*)a[0]; return nullptr; });
    add(T, "get_enableAutoSizing", 0, [](FakeObj*, void**) { return Box(g_wmAuto); }); add(T, "set_enableAutoSizing", 1, [](FakeObj*, void** a) { g_wmAuto = *(bool*)a[0]; return nullptr; });
    add(T, "get_fontSize", 0, [](FakeObj*, void**) { float f = 4; int i; memcpy(&i, &f, 4); return Box(i); });
    add(T, "get_color", 0, [](FakeObj*, void**) { auto* r = (float*)calloc(1, 0x20); r[4] = r[5] = r[6] = g_wmGrey, r[7] = 1; return (void*)r; });
    add(T, "set_color", 1, [](FakeObj*, void** a) { g_wmGrey = *(float*)a[0]; return nullptr; });
    g_fieldAt["characterCount"] = 0; g_fieldAt["lineCount"] = 1; K("TMP_TextInfo"); K("Graphic"); K("CanvasRenderer");
    add(T, "get_textInfo", 0, [](FakeObj* o, void**) { FakeObj* i = NewObj(); *(int*)&i->f[0] = g_wmBlank ? 0 : (int)o->go->b.size(); *(int*)&i->f[1] = 1; return (void*)i; });
    add(T, "get_textBounds", 0, [](FakeObj* o, void**) { auto* r = (float*)calloc(1, 0x30); r[7] = g_wmBlank ? 0 : o->go->b.size() * 1.1f, r[8] = 1.5f; return (void*)r; });
    add("GameObject", "get_activeInHierarchy", 0, [](FakeObj* o, void**) { return Box(Shown(o)); });
    add("Graphic", "get_canvasRenderer", 0, [](FakeObj* o, void**) { return (void*)o->go; }); add("CanvasRenderer", "get_cull", 0, [](FakeObj*, void**) { return Box(0); });
    H.mGetName = MI(+[](Il2CppObject* o, const MethodInfo*) { return MkStr(((FakeObj*)o)->a.c_str()); }); H.mFindByType = MI(f_wristFind); }
static bool Has(const std::string& s) { return g_wl->b.find(s) != std::string::npos; }
static std::string WristLog() {
    FILE* f = fopen((std::string(g_dir) + "/h3coop.log").c_str(), "rb"); std::string log; if (f) { char b[4096]; size_t n; while ((n = fread(b, 1, sizeof(b), f)) > 0) log.append(b, n); fclose(f); } return log; }
static void WristTest() {
    const std::string game = "20261215C";
    g_menu = false; g_sceneName = "Hub"; NewWrist(game.c_str(), 30); WristOpen(true); Frames(1.5);
    Check(g_wl->b == game && !g_wmSearches && !g_wmWrites, "1000: co-op off: the version as the game wrote it, nothing even looked for");
    WristOpen(false); g_menu = true; g_sceneName = "Menu"; Frames(0.1); MeetGo(MEET_HOST, "", false); Frames(8, [] { return Said(MS_WAITING); });
    std::string code = CoopCode(M_.code); FakeObj* label = (FakeObj*)g_wm->f[0];
    g_menu = false; g_sceneName = "Hub"; Frames(2.5);
    Check(!g_wmWrites && g_wmSearches == 1, "1001: with the menu closed nothing is written; found with one search");
    WristOpen(true); Frames(0.05);
    Check(g_wl->b == "Lobby Code: " + code + " (1/4)   " + game, "1002: opened: the code in front of the version, in the same text, after the game wrote it anew");
    Check(!g_wmWrap && !g_wmOver && !g_wmAuto && g_wmGrey == 1, "1003: ...and it can't be cut off, wrapped or made tiny, and is white");
    int w = g_wmWrites, gone = 0; double end = NowSec() + 1.2; while (NowSec() < end) Frames(0.001), gone += !Has(code);
    Check(g_wmWrites == w && !gone, "1004: nothing new: there in every single frame, and not written again");
    Check(WristLog().find("it's there, beside the game's version: " + std::to_string(g_wl->b.size()) + " of " + std::to_string(g_wl->b.size()) + " letters drawn on 1 line(s)") != std::string::npos, "1450: the log says what's really drawn");
    {
        std::string first = code, seen; bool gap = false, old = false, twice = false; double at = 0, shown = 0;
        Ctl("{\"life\":1}"); Ctl("{\"kill\":true}"); double end = NowSec() + 10;
        while (NowSec() < end && !shown) {
            Frames(0.02); if (M_.token.empty()) gap = true;
            if (CoopCode(M_.code) != first && Said(MS_WAITING) && !at) at = NowSec(), Ctl("{\"life\":600}"), code = CoopCode(M_.code);
            twice |= (g_wl->b.find("Lobby Code") != 0 && g_wl->b.find("Co-op") != 0) || g_wl->b.rfind("Lobby Code") + 1 > 1 || g_wl->b.rfind("Co-op") + 1 > 1 || g_wl->b.find(game) != g_wl->b.rfind(game) || !Has(game);
            if (at && Has(code)) shown = NowSec(), old = Has(first); }
        Check(at && gap && shown && shown - at < 1 && !old && !twice, "1015: the ten minutes are over: the new code within a second, the old one gone, nothing twice");
        Check(g_wl->b == "Lobby Code: " + CoopCode(M_.code) + " (1/4)   " + game, "1016: ...the same one the room has now");
    }
    M_.nextAsk = NowSec() + 99; Frames(1); M_.nextAsk = NowSec() + 99;  // made-up codes from here on: the meeting point would refuse them
    M_.code = "ZZ2345"; Frames(0.5); Check(Has("ZZ2 345") && !Has(code), "1005: a new code (nobody came in ten minutes): that one now");
    g_wmVersion = "MOD 20261215C"; Frames(0.5); Check(g_wl->b == "Lobby Code: ZZ2 345 (1/4)   MOD 20261215C", "1006: the game says something else there: that, with ours once in front");
    g_wmVersion = game; Frames(0.5);
    { std::string t = M_.token; M_.token.clear(); M_.stopped = true; Frames(0.5); Check(!Has("ZZ2 345") && Has("Co-op"), "1007: the room is gone: no code nobody can use"); M_.token = t; M_.stopped = false; }
    { uint8_t was = M_.say; M_.say = MS_CONNECTED; g_wrc.look = 0; WristCodeFrame(false, g_wrc.scene, NowSec()); Check(Has("Lobby Code: ZZ2 345 (2/4)   " + game), "1008: how many are in is said too"); M_.say = was; }
    g_wmBlank = true; Frames(1.5); g_wmBlank = false; Check(WristLog().find("CAN'T BE SEEN: 0 of ") != std::string::npos, "1451: nothing is drawn: the log says so, instead of believing it");
    MeetLeave(); Frames(0.5); Check(g_wl->b == game && g_wm->f[0] == label && g_wmWrap == 1 && g_wmOver == 3 && g_wmAuto && g_wmGrey == 0.6f, "1011: co-op off again: the text and its settings exactly as before, the game writes there itself");
    g_wmVersion = "x"; Frames(0.1); Check(g_wl->b == "x", "1452: ...and goes on doing so"); g_wmVersion = game; Frames(0.1);
    // the friend's side, after a level change: another wrist menu
    MeetGo(MEET_JOIN, "ZZZZZZ", false); M_.say = MS_CONNECTING; M_.stopped = true; M_.stopped = false; M_.seat = 0; M_.nextAsk = NowSec() + 60;
    Gone(g_wm->go); FakeObj* old = g_wl; g_sceneName = "Level"; NewWrist("1.0", 30); WristOpen(true); Frames(2.5);
    Check(g_wl->b == "Lobby Code: ZZZ ZZZ (1/4)   1.0" && old->b == game, "1012: the joiner sees the code they typed, on the next level's menu too");
    Gone(g_wm->go); g_wm = nullptr; g_sceneName = "Level 2"; int s = g_wmSearches; M_.nextAsk = NowSec() + 60; Frames(6); Check(g_wmSearches - s <= 3, "1013: no wrist menu there: looked for less and less often");
    g_sceneName = "Level 3"; NewWrist("2.0", 30); WristOpen(true); M_.nextAsk = NowSec() + 60; Frames(2.5); Check(g_wl->b == "Lobby Code: ZZZ ZZZ (1/4)   2.0", "1453: a third one: with what the game wrote there, not in the one before");
    std::string log = WristLog();
    Check(log.find("(Wrist Menu/Version)") != log.npos && log.find(code) == log.npos && log.find("ZZ2 345") == log.npos && log.find("ZZZ ZZZ") == log.npos, "1014: the log says where, and never the code");
}
