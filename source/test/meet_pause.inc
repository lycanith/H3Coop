// Numbers of these checks: 1020-1049
static FakeObj *g_pmGo = nullptr, *g_pmc = nullptr, *g_pmCanvas = nullptr, *g_pmCol = nullptr, *g_pmUn = nullptr, *g_pmModal = nullptr;
static int g_pmAct = -1, g_pmLoads = 0; static bool g_pmPaused = false, g_pmStuck = false;  // stuck: a load while the game is paused, black for ever
static bool PmIsPaused(const MethodInfo*) { return g_pmPaused; }
static std::string g_pmScene;
static void NewPause(int buttons = 3) {
    g_pmGo = Node("PauseMenu", nullptr); g_pmGo->active = false; g_pmc = Comp(g_pmGo, "PauseMenu"); g_pmCanvas = Node("Canvas", g_pmGo, 0, 0, 1000, 1000); g_pmCanvas->scale = 0.00066f;
    Node("shadow", g_pmCanvas, 4.4f, -97, 1116.6f, 1074.4f); FakeObj* t = Node("title", g_pmCanvas, 0, 134, 0, -877); t->b = "PAUSED"; t->g[7] = 141; t->g[6] = 514; Comp(t, "TextMeshProUGUI");
    auto button = [](FakeObj* on, const char* n, float x, float y, float w, float h, const char* text, const char* method) {
        FakeObj* b = Node(n, on, x, y, w, h); ButtonOf(b, {CallOf(g_pmc, "Footlong.PauseMenu, Footlong", method, 3)}); FakeObj* t = Node("title", b, 0, 0, -78.94f, w > 200 ? -54.58f : -34.42f); t->b = text; t->g[7] = 57; t->g[6] = 514; Comp(t, "TextMeshProUGUI"); return b; };
    g_pmCol = Node("buttons", g_pmCanvas, 0, -88, 398.9f, 566.6f); std::vector<void*> b; const char* words[] = {"Resume", "Return To Hub", ""};
    for (int i = 0; i < buttons; i++) b.push_back(button(g_pmCol, "Quit Button", 0, 22.f - 125 * i, 398.9f, 110, words[i], "ButtonAction")), ((FakeObj*)b.back())->active = i < 2;
    g_pmUn = button(g_pmCanvas, "Quit Button", 348.6f, -327.5f, 165, 77.8f, "Unstuck", "ButtonUnstuck"); g_pmModal = Node("modal", g_pmCanvas, 0, -88, 398.9f, 566.6f); g_pmModal->active = false;
    g_pmc->f[0] = RawArray(b); player->f[3] = g_pmc; }
static void PauseGame() {
    MenuGame(); K("PauseMenu"); player->k = K("Player"); g_fieldAt["buttons"] = 0; g_fieldAt["PauseMenu"] = 3;
    static FakeObj* def = NewObj(); R.startOk = true; R.fBoardTask = nullptr;
    R.mRefCreate = MI(+[](Il2CppString* s, void*, const MethodInfo*) { g_pmScene = Str(s); return true; });
    R.mRefGet = MI(+[](void*, Il2CppObject** out, const MethodInfo*) { *out = (Il2CppObject*)def; return true; });
    K("Pause")->m.push_back(new FM{(void*)PmIsPaused, "get_IsPaused", 0, [](FakeObj*, void**) { return nullptr; }, {}});
    K("Pause")->m.push_back(new FM{(void*)1, "ForceUnpauseGame", 0, [](FakeObj*, void**) { g_pmPaused = false; return nullptr; }, {}});
    R.mPaused = FindMethod((Il2CppClass*)K("Pause"), "get_IsPaused", 0), R.mUnpause = FindMethod((Il2CppClass*)K("Pause"), "ForceUnpauseGame", 0);
    R.mTransition = (const MethodInfo*)new FM{(void*)1, "SceneTransitionAsync", 3, [](FakeObj*, void**) { g_pmLoads++; g_pmStuck |= g_pmPaused; return (void*)NewObj(); }, {"x", "x", "x"}}; }
static FakeObj* PThing(int i) { return (FakeObj*)(Il2CppObject*)g_pp.t[i].go; }
static bool PSee(int i) { return PThing(i) && Shown(PThing(i)); }
static std::string PSays(int i) { FakeObj* t = (FakeObj*)(Il2CppObject*)g_pp.t[i].title; return t ? t->go->b : ""; }
static void PPress(int i) { Tap(PThing(i)); Frames(0.05); }
static void PauseOpen(bool on) { g_pmGo->active = on; Frames(0.05); }
static void ToLevel(int buttons = 3) { g_menu = false; g_sceneName = "Hub"; Gone(g_canvas); NewPause(buttons); }
static void ToMenu() { g_menu = true; g_sceneName = "Menu"; g_pmGo->active = false; Gone(g_pmGo); NewMenu(); Frames(1.2); }
static void PDump(const char* page) { FakeObj* was = g_canvas; g_canvas = g_pmCanvas; Dump(page); g_canvas = was; }
static void PauseTest() {
    ToLevel(); Frames(2.2); size_t own = g_pmCanvas->kids.size(); PauseOpen(true);
    Check(own == 5 && !g_pp.menu, "1020: co-op off: the pause menu is the game's own, nothing of ours in it"); ToMenu();
    MeetGo(MEET_HOST, "", false); Frames(8, [] { return Said(MS_WAITING); }); M_.nextAsk = NowSec() + 999; std::string code = CoopCode(M_.code);
    ToLevel(); Frames(1); bool early = g_pp.made > 0; Frames(1.2);
    Check(!early && g_pp.made == PB_COUNT && !PSee(PB_MAIN) && !g_awakeEarly, "1021: made while the menu is shut, not into the middle of the level's start");
    PauseOpen(true); FakeObj* m = PThing(PB_MAIN);
    Check(PSee(PB_MAIN) && PSays(PB_MAIN) == "Co-op" && m->g[0] == -g_pmUn->g[0] && m->g[1] == g_pmUn->g[1] && m->g[2] == g_pmUn->g[2] && m->g[3] == g_pmUn->g[3], "1022: opened: Co-op, across from Unstuck and as large");
    Check(Shown(g_pmCol) && !PSee(PB_BIG) && !PSee(PB_LEAVE), "1023: ...and the game's own buttons as ever"); PDump("pause: shut");
    { auto& k = g_pmCanvas->kids; auto at = [&](FakeObj* o) { return std::find(k.begin(), k.end(), o) - k.begin(); }; Check(at(m) < at(g_pmCol) && at(PThing(PB_WHY)) < at(g_pmModal), "1024: ...under the game's own question, not over it"); }
    PPress(PB_MAIN);
    Check(!Shown(g_pmCol) && Shown(g_pmUn) && PSays(PB_BIG) == code && PSays(PB_WHO).find("Players: 1 of 4") == 0 && PSays(PB_MAIN) == "Back" && PSee(PB_LEAVE), "1025: the page: the code, who's in, Leave and Back"); PDump("pause: host, waiting");
    { FakeObj* l = PThing(PB_LEAVE); bool apart = true; for (FakeObj* o : {m, g_pmUn}) apart &= fabsf(o->g[0] - l->g[0]) >= (o->g[2] + l->g[2]) / 2 || fabsf(o->g[1] - l->g[1]) >= (o->g[3] + l->g[3]) / 2; Check(apart, "1026: ...no button over another"); }
    PauseOpen(false); PauseOpen(true); Check(Shown(g_pmCol) && !PSee(PB_BIG) && PSays(PB_MAIN) == "Co-op", "1027: shut and opened again: as the game made it");
    Together(true); Frames(0.2); PPress(PB_MAIN); Check(PSays(PB_SAY).find("Player 2 is in") != std::string::npos && PSays(PB_WHO).find("Players: 2 of 4") == 0, "1028: a friend is in: said, and counted"); PDump("pause: host, connected");
    // the host closes the game
    Frames(0.6); PPress(PB_LEAVE); Tap(PThing(PB_LEAVE)); Frames(0.05);
    Check(g_pp.page == PP_ASK && M_.role == MEET_HOST && PSays(PB_SAY) == "Close your lobby?" && PSays(PB_LEAVE) == "Yes, close it" && !PSee(PB_BIG) && PThing(PB_WHY)->g[1] == -100, "1029: Close asks first, and pressing twice isn't a yes"); PDump("pause: host, closing?");
    PPress(PB_MAIN); Check(g_pp.page == PP_STATUS && M_.role == MEET_HOST && PThing(PB_WHY)->g[1] == -152, "1030: Back: nothing happened");
    Frames(0.6); PPress(PB_LEAVE); Frames(0.6); PPress(PB_LEAVE); Together(false);
    Check(M_.role == MEET_NOBODY && IsHost() && !g_pmLoads && g_meetOld.code.empty() && !g_haveRemote && PSays(PB_SAY) == "Your lobby is closed.", "1031: Yes: closed and forgotten, the host stays where they are"); PDump("pause: host, closed");
    PPress(PB_MAIN); Check(Shown(g_pmCol) && !PSee(PB_MAIN), "1032: Back: the game's own menu, no Co-op any more"); Frames(3); Check(M_.role == MEET_NOBODY && IsHost(), "1033: ...and it stays closed; the role doesn't change in a level");
    ToMenu(); Check(g_cfg.mode == Config::OFF && !g_pp.left && !g_pp.menu, "1034: in the main menu co-op is off");
    // the joiner leaves
    g_meetOld.role = MEET_JOIN, g_meetOld.code = "K7M4QP", g_meetOld.at = time(nullptr); g_cm.went = g_meetSerial + 1; MeetGo(MEET_JOIN, "", true); g_cm.went = g_meetSerial; M_.nextAsk = NowSec() + 999; Together(true); Frames(0.2);
    ToLevel(1); Frames(2.2); PauseOpen(true); PPress(PB_MAIN); Check(PSays(PB_SAY) == "You're in Player 1's lobby." && PSays(PB_BIG) == "K7M 4QP" && PSays(PB_LEAVE) == "Leave", "1035: the joiner's page (and a menu with one button only)"); PDump("pause: joiner");
    g_here.loading = false; EC.wantHub = true; Frames(0.6); PPress(PB_LEAVE); Frames(0.6); PDump("pause: joiner, leaving?"); g_pmPaused = true; PPress(PB_LEAVE); Together(false);
    Check(!g_pmStuck && !g_pmPaused, "2745: the pause ends before the main menu is loaded (else: black for ever)");
    Check(g_pmLoads == 1 && g_pmScene == "extref://footlong.base/SceneDef_StartScreen" && M_.role == MEET_NOBODY && !IsHost() && !EC.wantHub, "1036: Yes: apart at once, and on to the main menu, once"); PDump("pause: joiner, left");
    Frames(0.5); Check(g_cfg.mode == Config::JOIN && g_pmLoads == 1, "1037: ...still a joiner until it's there: the save is given back first");
    ToMenu(); Check(g_cfg.mode == Config::OFF && MeetCanReturn() == MEET_JOIN && g_meetOld.code == "K7M4QP", "1038: there: co-op off, and the way back to the friend is kept");
    // 3848-3853: THROWNOUT_OFF
    for (int ban = 0; ban < 2; ban++) {
        MeetGo(MEET_JOIN, "K7M4QP", false); g_cm.went = g_meetSerial; M_.nextAsk = NowSec() + 999; Together(true); Frames(0.2); g_names.theirs[0] = "Annabel"; ToLevel(); Frames(0.5); g_here.loading = true; const int loads = g_pmLoads; EC.wantHub = true;
        g_noticeSaid.clear(); g_guest.out = ban ? GS_BANNED : GS_AWAY; Together(false); Frames(0.3); const std::string line = ban ? "Annabel has banned you." : "Annabel has kicked you."; const bool waits = g_pmLoads == loads && M_.stopped && std::count(g_noticeSaid.begin(), g_noticeSaid.end(), line) == 1; g_here.loading = false; g_pmScene.clear(); g_pmPaused = true; Frames(0.3);
        Check(waits && g_pmLoads == loads + 1 && g_pmScene == "extref://footlong.base/SceneDef_StartScreen" && !EC.wantHub && !g_pmStuck, ban ? "3851: banned: the same" : "3848: kicked in a level, while it still loads: said in view by whom, and on to the main menu as soon as it can");
        ToMenu(); Frames(1); Check(M_.role == MEET_NOBODY && g_cfg.mode == Config::OFF && !g_haveRemote && MeetCanReturn() == MEET_NOBODY && !g_pp.menu, ban ? "3852: ...the same" : "3849: ...there nothing of co-op is left, without pressing anything");
        Check(g_cm.page == CP_STATUS && Says(CB_SAY) == line && Says(CB_BIG) == (ban ? "Banned" : "Kicked") && See(CB_STOP) && Says(CB_STOP) == "OK" && !See(CB_AGAIN), "3850: ...and it says so large, until OK is pressed"); Dump(ban ? "banned" : "kicked");
        if (ban) { const int was = g_pmLoads; ToLevel(); Frames(5); Check(g_pmLoads == was && !g_out.why && M_.role == MEET_NOBODY, "3856: OK never pressed, and on into a game of your own: you're left alone there"); ToMenu(); continue; }
        Press(CB_STOP); Frames(1); Check(g_cm.page == CP_CLOSED && !g_out.why, "3853: OK: the save slots, as ever"); g_noticeSaid.clear();
    }
    {   // 3857-3859: HOSTLOST_OFF
        g_meetOld.role = MEET_JOIN, g_meetOld.code = "K7M4QP", g_meetOld.at = time(nullptr); MeetGo(MEET_JOIN, "", true); g_cm.went = g_meetSerial; M_.nextAsk = NowSec() + 999; Together(true); Frames(0.2); g_names.theirs[0] = "Annabel"; ToLevel(); Frames(0.5); g_here.loading = false; g_noticeSaid.clear();
        const int loads = g_pmLoads; const bool goes = OutLost(); Together(false); Frames(0.5); Check(goes && OutLost() && g_pmLoads == loads + 1 && g_cfg.mode == Config::JOIN && g_noticeSaid.size() == 1, "3857: the host is gone for a minute, in a level: on to the main menu, once, and the save stays the host's until then");
        ToMenu(); Frames(1); Check(M_.role == MEET_NOBODY && g_cfg.mode == Config::OFF && Says(CB_BIG) == "Connection Lost" && Says(CB_SAY) == "The connection to Annabel is lost." && MeetCanReturn() == MEET_JOIN, "3858: ...there it's over, it says so, and the way back to them is kept"); Dump("host lost");
        Check(!OutLost(), "3859: ...in the main menu itself nobody is sent anywhere"); Press(CB_STOP); Frames(1); g_noticeSaid.clear(); g_meetOld = {};
    }
    // the main menu can't be loaded
    MeetGo(MEET_JOIN, "", true); g_cm.went = g_meetSerial; M_.nextAsk = NowSec() + 999; R.mRefGet = MI(+[](void*, Il2CppObject**, const MethodInfo*) { return false; });
    ToLevel(); Frames(2.2); PauseOpen(true); PPress(PB_MAIN); Frames(0.6); PPress(PB_LEAVE); Frames(0.6); PPress(PB_LEAVE);
    Check(M_.role == MEET_NOBODY && PSays(PB_WHY).find("Return To Title") != std::string::npos, "1039: the main menu doesn't come: out of the friend's game all the same, and it's said how to get there"); ToMenu();
    // quitting to the title with the game's own button
    const bool stays = getenv("TITLELEAVE_OFF") != nullptr;
    MeetGo(MEET_HOST, "", false); Frames(8, [] { return Said(MS_WAITING); }); M_.nextAsk = NowSec() + 999; code = M_.code; Together(true); Frames(0.2);
    ToLevel(); Frames(0.8); g_menu = true; g_sceneName = "Menu"; Frames(0.7); Check(M_.role == MEET_HOST, "1480: a moment that isn't the menu isn't leaving"); ToLevel(); Frames(2.4); int before = g_requests; Together(false); ToMenu();
    Check(stays ? M_.role == MEET_HOST : M_.role == MEET_NOBODY && g_cfg.mode == Config::OFF && !g_link.npsk && !g_haveRemote, "1481: the host quits to the title: co-op is off, nobody gets in");
    if (stays) MeetLeave();
    else {
        Frames(4); Check(g_requests == before && MeetCanReturn() == MEET_HOST && g_meetOld.code == code, "1482: ...nothing is asked or tried by itself, and the lobby is kept for \"Back to your friend\"");
        MeetGo(MEET_HOST, "", false); Frames(8, [] { return Said(MS_WAITING); }); Check(Said(MS_WAITING) && M_.code != code && Ctl("{\"stats\":1}").find("\"rooms\": 1") != std::string::npos, "1483: Host again: a new code, and the old lobby is gone"); MeetLeave(); Frames(1);
    }
    // it ended by itself, and the menu isn't as expected
    MeetGo(MEET_HOST, "", false); M_.nextAsk = NowSec() + 999; MeetStop(MS_OLDCODE); ToLevel(); Frames(2.2); PauseOpen(true); PPress(PB_MAIN); Check(PSays(PB_BIG) == "Code too old" && PSee(PB_LEAVE), "1040: ended by itself: it says why"); PDump("pause: too old"); ToMenu(); MeetLeave();
    MeetGo(MEET_HOST, "", false); M_.nextAsk = NowSec() + 999; ToLevel(0); own = g_pmCanvas->kids.size(); Frames(2.5); PauseOpen(true); Check(g_pp.bad && g_pmCanvas->kids.size() == own, "1041: a game update changed the menu: left as the game made it"); ToMenu(); MeetLeave();
}
