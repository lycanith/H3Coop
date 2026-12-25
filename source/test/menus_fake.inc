// Offsets are the game's (MN's defaults)
static void Check(bool ok, const char* what);
static char kPanelT[8], kSbT[8], kGridT[8];
static FObj *g_panel, *g_camp, *g_free, *g_lever, *g_cList, *g_fList, *g_cOver, *g_fOver, *g_sb, *g_sbLever, *g_drop;
static FObj *g_cRepop, *g_cWeather, *g_fVendo, *g_fLock, *g_fRepop, *g_fSeed, *g_fWeather, *g_modeAsset;
static FObj *g_lo[3], *g_grid[3], *g_camps[2], *g_levels[2], *g_sbScenes[2], *g_chal, *g_chalLever, *g_daily, *g_chalScene;
static std::vector<FObj*> g_assets;
static const char* kLoIds[3] = {"footlong.base:Loadouts/Naked.asset", "footlong.base:Loadouts/Soldier.asset", "footlong.base:Loadouts/Scout.asset"};
static const char* kLoNames[3] = {"Naked", "Soldier", "Scout"};
static const char* kModeId = "footlong.base:Modes/Campaign/FacilityMode_Standard.asset";
static FObj* Asset(const char* id, const char* name = "") { FObj* a = New(name); SetRef((char*)a + 0x20, id); g_assets.push_back(a); return a; }
static Il2CppObject* MenusAsset(const std::string& id) { for (auto* a : g_assets) if (Str(FLD(a, 0x20, Il2CppString*)) == id) return (Il2CppObject*)a; return nullptr; }
static bool InFakeHub() { return g_currentDef == g_sceneDefs[0]; }
static void* RangesFind(Il2CppObject* type);
static bool RangesInvoke(const MethodInfo* m, void* self, void** a);
// The Hub switches its panels off while nobody's near them: only a search for switched-off ones finds those
static FObj *g_old[2], *g_oldTree, *g_hubTree;
static std::map<void*, int> g_offPanels; static int g_offCalls = 0;
static void PanelOn(FObj* p) {  // it's switched on for the first time: its Awake shows the list and pulls the lever in
    g_offPanels.erase(p);
    if (p != g_panel) FLD(p, 0xa8, void*) = nullptr, FLD(FLD(p, 0x98, FObj*), 0x70, bool) = true;
}
static void* MenusFind(Il2CppObject* type, bool inactive) {
    if (void* r = RangesFind(type)) return r;
    if (!g_panel || !InFakeHub()) return nullptr;
    if (type == (Il2CppObject*)kPanelT) return inactive || !g_offPanels.count(g_panel) ? MkArray({g_panel}) : nullptr;
    if (type == (Il2CppObject*)kSbT) {  // in no particular order
        std::vector<void*> v; if (inactive) v = {g_old[0], g_old[1]};  // left over in the Hub's scene, never on; before the real one
        for (FObj* o : g_host ? std::vector<FObj*>{g_sb, g_chal} : std::vector<FObj*>{g_chal, g_sb}) if (inactive || !g_offPanels.count(o)) v.push_back(o);
        return v.empty() ? nullptr : MkArray(v);
    }
    if (type == (Il2CppObject*)kGridT) return MkArray({g_grid[0], g_grid[1], g_grid[2]});
    return nullptr;
}
static double g_dayDone = 0; static int g_daySteps = 0;
static void ToScreen(int st) { FLD(g_panel, 0x98, int) = st; FLD(g_panel, 0x90, FObj*) = st == 1 ? g_camp : st == 2 ? g_free : nullptr;
    if (st == 3) FLD(g_daily, 0x94, int) = 0, FLD(g_daily, 0x90, bool) = true, g_dayDone = NowSec() + 0.4; }  // its OnEnable loads today
static void PickClass(FObj* list, FObj* lo) {  // LoadoutList.SetValue -> OnLoadoutChanged -> the screen's SetLoadout (closes the list)
    FLD(list, 0x78, FObj*) = lo; FObj* scr = FLD(list, 0x40, FObj*);
    if (scr == g_camp) FLD(g_camp, 0x170, FObj*) = lo, FLD(g_cOver, 0x28, bool) = false;
    else FLD(g_free, 0x130, FObj*) = lo, FLD(g_fOver, 0x28, bool) = false;
}
static void FakePanelUpdate(Il2CppObject* self, const MethodInfo*) {  // FacilityPanel.Update: lever in unless the screen is ready
    FObj* scr = FLD(self, 0x90, FObj*); bool ready = scr == g_free || (scr == g_camp && FLD(g_camp, 0x170, FObj*));
    FLD(g_lever, 0x70, bool) = !ready;
}
static int g_menuOpens = 0; static double g_prefsAt = 0;
static FObj* g_savedClass = nullptr;
static Il2CppObject* MenusInvoke(const MethodInfo* m, void* self, void** a, bool* handled) {
    *handled = true;
    if (!m) { *handled = false; return nullptr; }
    if (g_offPanels.count(self)) g_offCalls++;
    if (m == MN.mToCampaign) ToScreen(1), g_menuOpens++;
    else if (m == MN.mToFree) { ToScreen(2), g_menuOpens++; if (g_host && !g_prefsAt) g_prefsAt = NowSec() + 0.1; }  // its first opening: DelayedLoadPrefs
    else if (m == MN.mToDaily) ToScreen(3), g_menuOpens++;
    else if (m == MN.mToHome) ToScreen(0), g_menuOpens++;
    else if (m == MN.mCSetCampaign) FLD(self, 0x180, void*) = a[0];
    else if (m == MN.mFSetCampaign) FLD(self, 0x140, void*) = a[0];
    else if (m == MN.mFSetLevel) FLD(self, 0x138, void*) = a[0];
    else if (m == MN.mCHistory) FLD(self, 0x178, bool) = !FLD(self, 0x178, bool);
    else if (m == MN.mSetChecked) FLD(self, 0x20, bool) = *(bool*)a[0];
    else if (m == MN.mSetText) FLD(self, 0x48, void*) = a[0];
    else if (m == MN.mSetWeather) FLD(FLD(self, 0x20, FObj*), 0x130, int) = *(int*)a[0];
    else if (m == MN.mListSet) PickClass((FObj*)self, (FObj*)a[0]);
    else if (m == MN.mSbLoad) FLD(self, 0xa8, void*) = a[0], FLD(FLD(self, 0x98, FObj*), 0x70, bool) = false;
    else if (m == MN.mSbGrid) FLD(self, 0xa8, void*) = nullptr, FLD(FLD(self, 0x98, FObj*), 0x70, bool) = true;
    else if (m == MN.mDayStep) { if (!FLD(self, 0x90, bool)) FLD(self, 0x94, int) += *(int*)a[0], FLD(self, 0x90, bool) = true, g_dayDone = NowSec() + 0.4, g_daySteps++; }
    else if (m == MN.mTmpText) FLD(self, 0x20, void*) = a[0];
    else if (m == MN.mSprite) FLD(self, 0x20, void*) = a[0];
    else if (RangesInvoke(m, self, a)) {}
    else *handled = false;
    return nullptr;
}
static FObj *g_cBtn, *g_grinderM;
static FObj* ClassButton() {
    FObj* b = New("button"); FLD(b, 0x20, FObj*) = New("title"); FLD(b, 0x28, FObj*) = New("picture"); FLD(b, 0x48, FObj*) = New("empty picture"); FLD(b, 0x58, FObj*) = New("cost");
    FLD(FLD(b, 0x20, FObj*), 0x20, Il2CppString*) = MkStr("Scout"); FLD(FLD(b, 0x58, FObj*), 0x28, bool) = true;
    return b;
}
static FObj* Toggle0() { return New("toggle"); }
static void MenusSetup() {
    MN.tried = MN.ok = MN.leverOk = MN.sandboxOk = true;
    MN.panelType = (Il2CppObject*)kPanelT; MN.sandboxType = (Il2CppObject*)kSbT; MN.gridItemType = (Il2CppObject*)kGridT;
    MN.mToCampaign = MI(70); MN.mToFree = MI(71); MN.mToDaily = MI(72); MN.mToHome = MI(73); MN.mCSetCampaign = MI(74); MN.mCHistory = MI(75);
    MN.mFSetCampaign = MI(76); MN.mFSetLevel = MI(77); MN.mSetChecked = MI(78); MN.mSetText = MI(79); MN.mSetWeather = MI(80); MN.mListSet = MI(81);
    MN.mSbLoad = MI(82); MN.mSbGrid = MI(83);
    MN.mDayStep = MI(84); MN.dayOk = true;
    MN.mPanelUpdate = MI(FakePanelUpdate);
    SwapMethodPtr(MN.mPanelUpdate, (void*)hk_PanelUpdate, (void**)&orig_PanelUpdate);
    H.mActiveSelf = MI(+[](Il2CppObject* go, const MethodInfo*) { return FLD(go, 0x28, bool); });
    g_modeAsset = Asset(kModeId, "mode"); FLD(g_modeAsset, 0x43, bool) = true;  // payForLoadouts
    for (int i = 0; i < 3; i++) {
        g_lo[i] = Asset(kLoIds[i]); FLD(g_lo[i], 0x38, Il2CppString*) = MkStr(kLoNames[i]);
        FLD(g_lo[i], 0x78, bool) = i == 1; FLD(g_lo[i], 0x7c, int) = i == 1 ? 100 : 0;
        g_grid[i] = New("griditem"); FLD(g_grid[i], 0x68, FObj*) = g_lo[(i + 1) % 3];  // Naked isn't first in the list
    }
    g_camps[0] = Asset("footlong.base:Campaigns/Campaign_Main_v2.asset"); g_camps[1] = Asset("footlong.base:Campaigns/Campaign_Two.asset");
    g_levels[0] = Asset("footlong.base:Levels/L1.asset"); g_levels[1] = Asset("footlong.base:Levels/L2.asset");
    g_sbScenes[0] = Asset("footlong.base:Scenes/Sandbox_Range.asset"); g_sbScenes[1] = Asset("footlong.base:Scenes/Sandbox_Arena.asset");
    g_panel = New("FacilityPanel"); g_camp = New("campaign screen"); g_free = New("free play screen"); g_lever = New("lever");
    g_cList = New("list"); g_fList = New("list"); g_cOver = New("overlay"); g_fOver = New("overlay");
    FLD(g_cList, 0x40, FObj*) = g_camp; FLD(g_fList, 0x40, FObj*) = g_free;
    FLD(g_panel, 0x40, FObj*) = g_camp; FLD(g_panel, 0x48, FObj*) = g_free; FLD(g_panel, 0x88, FObj*) = g_lever; FLD(g_lever, 0x70, bool) = true;
    SetRef((char*)g_camp + 0x40, kModeId); SetRef((char*)g_free + 0x40, "footlong.base:Modes/FreePlay.asset");
    g_cRepop = Toggle0(); g_cWeather = Toggle0(); g_fVendo = Toggle0(); g_fLock = Toggle0(); g_fRepop = Toggle0(); g_fSeed = New("seed"); g_fWeather = New("weather"); g_drop = New("dropdown");
    FLD(g_fSeed, 0x48, Il2CppString*) = MkStr(""); FLD(g_fWeather, 0x20, FObj*) = g_drop;
    FLD(g_camp, 0x138, FObj*) = g_cRepop; FLD(g_camp, 0x140, FObj*) = g_cWeather; FLD(g_camp, 0x148, FObj*) = g_cList; FLD(g_camp, 0x150, FObj*) = g_cOver;
    FLD(g_camp, 0x180, FObj*) = g_camps[0]; FLD(g_camp, 0x170, FObj*) = g_lo[2];  // the remembered class: Scout
    FLD(g_free, 0x60, FObj*) = g_fVendo; FLD(g_free, 0x68, FObj*) = g_fLock; FLD(g_free, 0x70, FObj*) = g_fRepop; FLD(g_free, 0x78, FObj*) = g_fSeed;
    FLD(g_free, 0xf8, FObj*) = g_fList; FLD(g_free, 0x108, FObj*) = g_fWeather; FLD(g_free, 0x118, FObj*) = g_fOver; FLD(g_free, 0x140, FObj*) = g_camps[0];
    FLD(g_free, 0x130, FObj*) = g_lo[2];
    g_sb = New("SandboxPanel"); g_sbLever = New("lever"); FLD(g_sb, 0x98, FObj*) = g_sbLever; FLD(g_sbLever, 0x70, bool) = true;
    g_chal = New("SandboxPanel"); g_chalLever = New("lever"); FLD(g_chal, 0x98, FObj*) = g_chalLever; FLD(g_chalLever, 0x70, bool) = true;  // the Hub's Challenges terminal
    SetRef((char*)g_sb + 0x50, "extref://footlong.base/GameMode/Sandbox"); SetRef((char*)g_chal + 0x50, "extref://footlong.base/GameMode/Challenges");
    g_chalScene = Asset("footlong.base:Scenes/ChallengesRange.asset");
    g_daily = New("daily"); FLD(g_panel, 0x50, FObj*) = g_daily;
    // 94: no class at the start
    U.mSetActive = MI(+[](Il2CppObject* go, bool on, const MethodInfo*) { FLD(go, 0x28, bool) = on; }); MN.blankOk = true; MN.mTmpText = MI(85); MN.mSprite = MI(86);
    g_cBtn = ClassButton(); FLD(g_camp, 0x158, FObj*) = g_cBtn; FLD(g_free, 0x120, FObj*) = ClassButton();
    FLD(g_cList, 0x78, FObj*) = FLD(g_fList, 0x78, FObj*) = g_lo[2];
    // a second pull: the panel's own grinder
    g_grinderM = New("the panel's grinder"); FLD(g_panel, 0x68, FObj*) = g_grinderM; MN.offGrPlayer = 0x118;
    // 96: the terminal the other one uses first is switched off here
    MN.mVisible = MI(+[](Il2CppObject* o, const MethodInfo*) { return !g_offPanels.count((void*)o); });
    g_offPanels[g_host ? g_sb : g_chal] = 1;
    g_oldTree = New("old"); FLD(g_oldTree, 0x28, bool) = false; g_hubTree = New("terminal"); FLD(g_hubTree, 0x28, bool) = true;
    for (auto*& o : g_old) { o = New("SandboxPanel"); SetRef((char*)o + 0x50, "extref://footlong.base/GameMode/Challenges"); g_offPanels[o] = 1; }
    MN.mTreeOn = MI(+[](Il2CppObject* go, const MethodInfo*) { return FLD(go, 0x28, bool); });
    H.mGetParent = MI(+[](Il2CppObject* t, const MethodInfo*) -> Il2CppObject* { return (Il2CppObject*)((FObj*)t == g_old[0] || (FObj*)t == g_old[1] ? g_oldTree : g_hubTree); });
    // the campaign's screen, switched off, saves the class in its list's note
    MN.offCfgMode = 0x10; MN.offCfgLoadout = 0x88; if (getenv("CLASSNOTE_OFF")) return;
    orig_CampOff = +[](Il2CppObject*, const MethodInfo*) { g_savedClass = FLD(g_cList, 0x78, FObj*); };
}
static bool PanelLeverOut() { return !FLD(g_lever, 0x70, bool); }
static std::string RunClass() { return g_run ? Str(FLD(FLD(g_run, 0x10, char*), 0x88, Il2CppString*)) : std::string(); }
// The class, step by step in one moment (the joiner at the campaign's screen, Naked picked)
static void ClassSteps() {
    auto frame = [] { ClassFrame((Il2CppObject*)g_panel); };
    auto none = [] { return !g_mn.picked && !FLD(g_camp, 0x170, FObj*); };
    FObj* camp = FLD(g_camp, 0x180, FObj*);
    frame();
    FLD(g_camp, 0x180, FObj*) = g_camps[camp == g_camps[0]]; PickClass(g_cList, g_lo[2]); frame();  // LoadoutList.Refresh
    Check(none(), "menus: another campaign put its first class in place of the picked one: none is chosen now (94)");
    FLD(g_cOver, 0x28, bool) = true; frame();
    FLD(g_camp, 0x180, FObj*) = camp; PickClass(g_cList, g_lo[2]); frame();
    Check(none(), "menus: another campaign while the class list was open closed it: no pick (94)");
    g_savedClass = nullptr; FLD(g_cList, 0x78, FObj*) = g_lo[2];
    FLD(g_cOver, 0x28, bool) = true; frame();
    if (getenv("CLASSNOTE_OFF")) g_savedClass = FLD(g_cList, 0x78, FObj*); else hk_CampOff((Il2CppObject*)g_camp, nullptr);
    Check(g_savedClass == g_lo[2], "menus: walking off with the class list open: the remembered class is saved, not none (94)");
    FLD(g_cOver, 0x28, bool) = false; frame();
    Check(none(), "menus: ...and that's no pick");
    uint32_t there = g_remote.sceneHash; g_remote.sceneHash = there + 1;  // the friend goes to a level
    frame(); FLD(g_cOver, 0x28, bool) = true; frame(); PickClass(g_cList, g_lo[1]); frame();
    g_remote.sceneHash = there; frame(); frame();                         // ...and comes back
    Check(g_mn.picked && FLD(g_camp, 0x170, FObj*) == g_lo[1], "menus: a class picked while alone still counts when the friend comes (94)");
    FLD(g_cOver, 0x28, bool) = true; frame(); PickClass(g_cList, g_lo[0]); frame();
    if (!g_mn.picked) FLD(g_cOver, 0x28, bool) = true, frame(), PickClass(g_cList, g_lo[0]), frame();  // with a switch
    Check(g_mn.picked && FLD(g_camp, 0x170, FObj*) == g_lo[0], "menus: another class picked afterwards: that one");
}
// the steps (host 16 s, joiner 15.5 s)
static void MenusStep(bool host, double t, std::vector<bool>& done) {
    auto at = [&](int i, double w) { if (done[100 + i] || t < w) return false; done[100 + i] = true; return true; };
    if (FLD(g_daily, 0x90, bool) && NowSec() > g_dayDone) FLD(g_daily, 0x90, bool) = false;
    if (host && at(37, 3.0)) PanelOn(g_sb);
    if (g_prefsAt > 0 && NowSec() > g_prefsAt) g_prefsAt = -1, FLD(g_free, 0x138, FObj*) = g_levels[0], FLD(g_fSeed, 0x48, Il2CppString*) = MkStr("99");
    if (!host && at(37, 3.2)) PanelOn(g_chal);
    if (!host && at(38, 6.9)) g_offPanels[g_panel] = 1;  // the joiner walks off while the host opens the campaign's menu
    if (!host && at(39, 7.75)) { Check(FLD(g_panel, 0x98, int) != 1, "menus: a panel that's switched off is left alone"); PanelOn(g_panel); }
    MenusFrame(g_scene, nullptr);
    if (InFakeHub() && !g_offPanels.count(g_panel)) ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(MN.mPanelUpdate))((Il2CppObject*)g_panel, MN.mPanelUpdate);
    // 1. the joiner opens free play: the host's menu follows; the host picks a level and a campaign: the joiner's are the same
    if (!host && at(0, 1.5)) ToScreen(2);
    if (host && at(1, 3.0)) {
        Check(FLD(g_panel, 0x98, int) == 2, "menus: the friend opened free play: it opened here too (94)");
        Check(g_prefsAt == -1 && !FLD(g_free, 0x138, FObj*) && Str(FLD(g_fSeed, 0x48, Il2CppString*)).empty(), "menus: what this game remembered came in after the friend's choice: theirs stays (94)");
        FLD(g_free, 0x138, FObj*) = g_levels[1]; FLD(g_free, 0x140, FObj*) = g_camps[1]; FLD(g_fRepop, 0x20, bool) = true;
        FLD(g_fSeed, 0x48, Il2CppString*) = MkStr("4711"); FLD(g_drop, 0x130, int) = 3;
    }
    if (!host && at(2, 4.5)) {
        Check(FLD(g_free, 0x138, FObj*) == g_levels[1] && FLD(g_free, 0x140, FObj*) == g_camps[1], "menus: the host picked a level and a campaign: the same here (94)");
        Check(Str(FLD(g_fSeed, 0x48, Il2CppString*)) == "4711", "menus: ...and the seed they typed");
        Check(FLD(g_fRepop, 0x20, bool) && FLD(g_drop, 0x130, int) == 3, "menus: the host's repopulation and weather are here too (95)");
        FLD(g_fRepop, 0x20, bool) = false; FLD(g_drop, 0x130, int) = 1;  // 2. the joiner tries to change them
    }
    if (at(3, 6.0)) {
        Check(FLD(g_fRepop, 0x20, bool) && FLD(g_drop, 0x130, int) == 3, host ? "menus: the joiner's change of repopulation and weather didn't count here (95)"
                                                                               : "menus: the joiner changed repopulation and weather: put back to the host's (95)");
    }
    // 5. sandbox: the joiner picks a scene: the host's page and lever follow; back to the list: the lever goes in
    if (!host && at(4, 2.0)) FLD(g_sb, 0xa8, FObj*) = g_sbScenes[1], FLD(g_sbLever, 0x70, bool) = false;
    if (host && at(5, 3.5)) Check(FLD(g_sb, 0xa8, FObj*) == g_sbScenes[1] && !FLD(g_sbLever, 0x70, bool), "menus: the friend picked a sandbox: the same page here and the lever is out (96)");
    if (!host && at(6, 4.0)) FLD(g_sb, 0xa8, FObj*) = nullptr, FLD(g_sbLever, 0x70, bool) = true;
    if (host && at(7, 5.5)) Check(!FLD(g_sb, 0xa8, FObj*) && FLD(g_sbLever, 0x70, bool), "menus: the friend went back to the sandbox list: the lever went in here (96)");
    // 96: the Challenges terminal is a second panel of the same kind: the host picks a range, goes back
    if (host && at(30, 2.6)) FLD(g_chal, 0xa8, FObj*) = g_chalScene, FLD(g_chalLever, 0x70, bool) = false;
    if (!host && at(31, 3.6)) {
        Check(FLD(g_chal, 0xa8, FObj*) == g_chalScene && !FLD(g_chalLever, 0x70, bool), "menus: the friend picked a challenge range: the same page here and its lever is out (96)");
        Check(FLD(g_sb, 0xa8, FObj*) == g_sbScenes[1], "menus: ...and the sandbox terminal still shows what it did");
    }
    if (host && at(32, 4.0)) FLD(g_chal, 0xa8, FObj*) = nullptr, FLD(g_chalLever, 0x70, bool) = true;
    // in the same moment as the friend at the sandbox terminal, step 6: neither undoes the other
    if (!host && at(33, 5.6)) Check(!FLD(g_chal, 0xa8, FObj*) && FLD(g_chalLever, 0x70, bool), "menus: the friend went back to the challenge ranges: the lever went in here (96)");
    // the daily run: the joiner opens it and looks at the day before yesterday
    if (!host && at(34, 6.1)) ToScreen(3);
    if (!host && at(35, 6.2)) FLD(g_daily, 0x94, int) = -2;
    if (host && at(36, 7.3)) Check(FLD(g_panel, 0x98, int) == 3 && FLD(g_daily, 0x94, int) == -2 && g_daySteps == 1, "menus: the friend looks at another day's run: the same day here, loaded once (96)");
    // 3. the campaign: the class starts naked, the lever waits until both have picked
    if (host && at(8, 7.4)) ToScreen(1);
    if (at(9, 8.0)) {
        Check(FLD(g_panel, 0x98, int) == 1, "menus: both are on the campaign menu");
        Check(!FLD(g_camp, 0x170, FObj*), "menus: no class is chosen at the start, not the one remembered (94)");
        Check(Str(FLD(FLD(g_cBtn, 0x20, FObj*), 0x20, Il2CppString*)).empty() && FLD(FLD(g_cBtn, 0x28, FObj*), 0x20, FObj*) == FLD(g_cBtn, 0x48, FObj*), "menus: ...and its button shows none");
        Check(FLD(g_cList, 0x78, FObj*) == g_lo[2], "menus: ...the class the game remembers is still remembered");
        Check(!g_offCalls, "menus: nothing was set on a panel that's switched off");
        Check(!PanelLeverOut(), "menus: nobody picked a class: the lever stays in");
    }
    if (at(40, 8.05)) PickClass(g_cList, g_lo[2]);  // the game loads the remembered class late (DelayedLoadPrefs)
    if (at(41, 8.18)) Check(!FLD(g_camp, 0x170, FObj*) && !g_mn.picked, "menus: the remembered class came in late: blank again, and no pick (94)");
    if (!host && at(42, 8.6)) { UnblankClasses((Il2CppObject*)g_panel); Check(FLD(g_camp, 0x170, FObj*) == g_lo[2], "menus: alone, the class from before is back"); }
    if (host && at(10, 8.2)) FLD(g_cOver, 0x28, bool) = true;  // the host opens the class list...
    if (host && at(11, 8.5)) PickClass(g_cList, g_lo[1]);       // ...and picks Soldier
    if (at(12, 9.5)) Check(!PanelLeverOut(), host ? "menus: you picked, your friend not yet: the lever stays in" : "menus: your friend picked, you not yet: the lever stays in");
    if (!host && at(19, 8.9)) FLD(g_cOver, 0x28, bool) = true;   // the joiner opens the list and closes it again without choosing
    if (!host && at(20, 9.2)) FLD(g_cOver, 0x28, bool) = false;  // that's no pick (checked at 9.5)
    if (!host && at(21, 9.5)) Check(!g_mn.picked && !FLD(g_camp, 0x170, FObj*), "menus: the class list closed without choosing: no pick, still none");
    if (!host && at(13, 9.7)) FLD(g_cOver, 0x28, bool) = true;  // the joiner opens it and picks Naked on purpose
    if (!host && at(14, 10.0)) PickClass(g_cList, g_lo[0]);
    if (at(15, 11.0)) Check(PanelLeverOut(), "menus: both picked a class (one Naked on purpose): the lever is out (94)");
    if (host && at(18, 11.1)) {  // the friend starts the run with the class we picked, a paid one: it costs for us too; not picked: nothing
        auto fields = [&](const char* lo) { std::vector<RunField> f(2); f[0].nameHash = Fnv("loadout"), f[0].kind = RF_REF, f[0].ref = lo; f[1].nameHash = Fnv("mode"), f[1].kind = RF_REF, f[1].ref = kModeId; return f; };
        auto same = fields(kLoIds[1]), other = fields(kLoIds[2]), late = fields(kLoIds[2]);
        MenusOwnClass(same); bool paid = g_mn.pendingCharge == 100;
        MenusOwnClass(other); paid &= g_mn.pendingCharge == 100 && other[0].ref == kLoIds[1];
        Check(paid, "menus: your own paid class costs once, also when you both picked the same one (94)");
        g_mn.picked = false; MenusOwnClass(late); g_mn.picked = true;
        Check(g_mn.pendingCharge == 0 && late[0].ref == kLoIds[2], "menus: a class nobody picked isn't taken along or paid for");
        // pulled our own lever, and then went into the friend's run instead: paid already
        g_ranOwnAt = NowSec(); MenusOwnClass(same); Check(g_mn.pendingCharge == 0 && same[0].ref == kLoIds[1], "menus: your own lever paid for the class, then you joined your friend: not paid again (94)"); g_ranOwnAt = -1e9;
        // the friend starts over from the scoreboard
        auto here = g_here; auto panel = (Il2CppObject*)g_mn.panel; g_mn.panel = nullptr;
        char* cfg = (char*)New("config"); SetRef(cfg + 0x10, kModeId); SetRef(cfg + 0x88, kLoIds[1]); char* run = (char*)New("run"); memcpy(run + R.offConfig, &cfg, 8);
        g_here.board = (Il2CppObject*)New("board"); g_here.run = (Il2CppObject*)run; g_here.seed = 77; g_mn.notMineSeed = -1;
        auto over = fields(kLoIds[2]), theirs = fields(kLoIds[2]);
        MenusOwnClass(over); Check(over[0].ref == kLoIds[1] && g_mn.pendingCharge == 100, "menus: the friend starts over: you keep your own class, and it's paid (94)");
        g_mn.notMineSeed = 77; MenusOwnClass(theirs); Check(theirs[0].ref == kLoIds[2] && !g_mn.pendingCharge, "menus: ...if you never picked one, it's the friend's again");
        g_here = here; g_mn.panel = panel; g_mn.notMineSeed = -1;
        g_mn.pendingCharge = 0;
    }
    if (!host && at(46, 11.1)) ClassSteps();
    // the grinder has the player: a second pull does nothing (GoToFacility looks at the panel's Grinding), afterwards it does again
    if (host && at(43, 11.15)) FLD(g_grinderM, 0x118, bool) = true;
    if (host && at(44, 11.25)) { Check(FLD(g_panel, 0x70, bool), "menus: the grinder has you: another pull can't pay for the class again"); FLD(g_grinderM, 0x118, bool) = false; }
    if (host && at(45, 11.35)) Check(!FLD(g_panel, 0x70, bool), "menus: ...out of it: the lever works again");
    // 4. the host pulls the lever: the joiner follows into the run with its own class
    if (host && at(16, 11.5)) { g_ownClassId = kLoIds[1]; StartRun(OwnConfig()); Load(g_sceneDefs[1], 1, true); }
    if (at(17, 15.0)) {
        Check(g_fac != nullptr, "menus: both are in the run");
        Check(RunClass() == (host ? kLoIds[1] : kLoIds[0]), host ? "menus: the host's run has the host's class" : "menus: the joiner followed with its own class (Naked), not the host's (94)");
    }
}

// ==== 96: the panels in the ranges (a scene that's neither the Hub nor a level): the challenges' one with ====
// two packs, or (later) the certifications' with nested categories
static char kHoloT[8], kPackBtnT[8], kChBtnT[8], kCertT[8], kCatT[8];
static FObj *g_holo, *g_sel, *g_chMgr, *g_chRun, *g_cert, *g_packBtn[2], *g_chBtn[4], *g_chDef[4], *g_cat[3], *g_lesson[2];
static bool g_inRange = false, g_certRange = false; static double g_autoFirst = 0; static int g_clicks = 0, g_packOpens = 0, g_catSets = 0;
static void* RangesFind(Il2CppObject* type) {
    if (!g_inRange) return nullptr;
    if (type == (Il2CppObject*)kHoloT) return g_certRange ? nullptr : MkArray({g_holo});
    if (type == (Il2CppObject*)kCertT) return g_certRange ? MkArray({g_cert}) : nullptr;
    if (type == (Il2CppObject*)kPackBtnT) return MkArray({g_packBtn[0], g_packBtn[1]});
    if (type == (Il2CppObject*)kChBtnT) { int p = FLD(g_sel, 0x40, void*) == FLD(g_packBtn[1], 0x20, void*) ? 2 : 0; return MkArray({g_chBtn[p], g_chBtn[p + 1]}); }
    return nullptr;
}
static void OpenPack(int p) {  // SelectPack: the pack's list; its first challenge shows by itself once the list rests
    FLD(g_sel, 0x40, void*) = FLD(g_packBtn[p], 0x20, void*); FLD(g_sel, 0x60, void*) = FLD(g_packBtn[p], 0x40, void*);
    FLD(g_sel, 0x70, FObj*) = g_chDef[p * 2]; FLD(g_holo, 0x38, int) = 1; g_autoFirst = NowSec() + 0.7;
}
static void ClickChallenge(int i) { FLD(g_sel, 0x78, FObj*) = g_chDef[i]; g_autoFirst = 0; }  // scrolls there: the first one doesn't come
static void FoldCat(FObj* c, bool on) {  // the inner one is only there while its outer one is unfolded
    FLD(c, 0x70, bool) = on; if (c == g_cat[1]) FLD(g_cat[2], 0x28, bool) = on;
}
static bool RangesInvoke(const MethodInfo* m, void* self, void** a) {
    if (!g_inRange) return false;
    if (m == RG.mSelectPack) { for (int p = 0; p < 2; p++) if (a[0] == (char*)g_packBtn[p] + 0x20) OpenPack(p), g_packOpens++; }
    else if (m == RG.mGoHome) FLD(self, 0x38, int) = 0;
    else if (m == RG.mClick) { for (int i = 0; i < 4; i++) if (self == g_chBtn[i]) ClickChallenge(i), g_clicks++; }
    else if (m == RG.mIpsc) FLD(self, 0x90, int) = *(int*)a[0];
    else if (m == RG.mLoadLesson) FLD(self, 0x28, void*) = a[0];
    else if (m == RG.mCatActive) { Check(FLD(self, 0x28, bool), "ranges: only a category that's there is unfolded"); FoldCat((FObj*)self, *(bool*)a[0]), g_catSets++; }
    else return false;
    return true;
}
static void RangesSetup() {
    RG.challengeOk = RG.certOk = true;
    RG.holoType = (Il2CppObject*)kHoloT; RG.packBtnType = (Il2CppObject*)kPackBtnT; RG.btnType = (Il2CppObject*)kChBtnT; RG.certType = (Il2CppObject*)kCertT; RG.catType = (Il2CppObject*)kCatT;
    RG.offSel = 0x30; RG.offState = 0x38; RG.offMgr = 0x78; RG.offPack = 0x40; RG.offPackList = 0x60; RG.offFirst = 0x70; RG.offChallenge = 0x78; RG.offIpsc = 0x90;
    RG.offBtnPack = 0x20; RG.offBtnChallenge = 0x68; RG.offDefId = 0x18; RG.offRunner = 0xe8; RG.offSceneRunner = 0xf0; RG.offRunning1 = RG.offRunning2 = 0x28;
    RG.offLesson = 0x28; RG.offLessonId = 0x18; RG.offSlMgr = 0xc8; RG.offDefs = 0x20; RG.offLessons = 0x20; RG.offCatActive = 0x70;
    RG.mSelectPack = MI(90); RG.mGoHome = MI(91); RG.mClick = MI(92); RG.mIpsc = MI(93); RG.mLoadLesson = MI(94); RG.mCatActive = MI(95);
    RG.mVisible = MI(+[](Il2CppObject* c, const MethodInfo*) { return FLD(c, 0x28, bool); });
    H.mGetComponentsInternal = MI(f_compsDeepS);
    g_holo = New("holo"); g_sel = New("sel"); g_chMgr = New("mgr"); g_chRun = New("challenge");
    FLD(g_holo, 0x30, FObj*) = g_sel; FLD(g_holo, 0x78, FObj*) = g_chMgr; FLD(g_chMgr, 0xe8, FObj*) = g_chRun;
    const char* ids[4] = {"Challenges/Duel", "Challenges/Rack", "Challenges/House", "Challenges/Jungle"}; const char* packs[2] = {"Packs/Basics", "Packs/Large"};
    for (int i = 0; i < 4; i++) { g_chDef[i] = New("def"); FLD(g_chDef[i], 0x18, Il2CppString*) = MkStr(ids[i]); g_chBtn[i] = New("btn"); FLD(g_chBtn[i], 0x68, FObj*) = g_chDef[i]; }
    for (int p = 0; p < 2; p++) { g_packBtn[p] = New("pack"); FLD(g_packBtn[p], 0x20, Il2CppString*) = MkStr(packs[p]); FLD(g_packBtn[p], 0x40, void*) = MkArray({g_chDef[p * 2], g_chDef[p * 2 + 1]}); }
    g_cert = New("cert"); FObj *m = New("sl"), *so = New("lessons"); FLD(g_cert, 0xc8, FObj*) = m; FLD(m, 0x20, FObj*) = so;
    for (int i = 0; i < 2; i++) { g_lesson[i] = New("lesson"); FLD(g_lesson[i], 0x18, Il2CppString*) = MkStr(i ? "Lessons/Reload" : "Lessons/Teleport"); }
    FLD(so, 0x20, void*) = MkArray({g_lesson[0], g_lesson[1]});
    for (int i = 0; i < 3; i++) g_cat[i] = New("category"), FLD(g_cat[i], 0x28, bool) = i < 2;
    g_fakeComps[{f_compT((Il2CppObject*)g_cert, nullptr), kCatT}] = {g_cat[0], g_cat[1], g_cat[2]};
}
static int g_rgVerAt = 0;
// 28 s, right after the steps above: both leave the run they were in
static void RangesStep(bool host, double t, std::vector<bool>& done) {
    auto at = [&](int i, double w) { if (done[150 + i] || t < w) return false; done[150 + i] = true; return true; };
    auto ch = [&]() { return FLD(g_sel, 0x78, FObj*); }; auto st = [&]() { return FLD(g_holo, 0x38, int); };
    if (at(0, host ? 0.3 : 3.0)) { g_scene = 5; g_hubMgr = nullptr; g_currentDef = g_chalScene; g_inRange = true; g_cfg.followLevels = false; if (g_fac) g_fac->cached = nullptr; g_fac = g_run = nullptr; }  // the joiner comes 2.7 s later
    if (g_autoFirst && NowSec() > g_autoFirst) g_autoFirst = 0, ClickChallenge(FLD(g_sel, 0x40, void*) == FLD(g_packBtn[1], 0x20, void*) ? 2 : 0);
    MenusFrame(g_scene, nullptr);
    if (host && at(1, 2.6)) OpenPack(1);
    if (host && at(2, 2.8)) ClickChallenge(3);
    if (!host && at(3, 8.0)) {
        Check(st() == 1 && ch() == g_chDef[3], "ranges: coming in later: the pack and the challenge the friend has open (96)");
        Check(g_packOpens == 1, "ranges: ...the pack opened once");
    }
    if (!host && at(4, 8.2)) FLD(g_sel, 0x90, int) = 2;
    if (host && at(5, 9.0)) Check(FLD(g_sel, 0x90, int) == 2 && ch() == g_chDef[3], "ranges: the friend's IPSC mode is set here too (96)");
    if (!host && at(6, 9.2)) FLD(g_holo, 0x38, int) = 0;
    if (host && at(7, 10.3)) Check(st() == 0, "ranges: the friend went back to the packs: so did this panel (96)");
    // the friend's pick in a pack isn't lost to the first challenge the game shows by itself
    if (!host && at(8, 10.4)) OpenPack(0);
    if (!host && at(9, 10.7)) ClickChallenge(1);
    if (at(10, 12.2)) { Check(st() == 1 && ch() == g_chDef[1], host ? "ranges: the pack and the second challenge the friend picked are here (96)" : "ranges: ...and stayed with whoever picked them"); g_rgVerAt = g_rg.ver; }
    // while you're in a challenge your panel waits
    if (host && at(11, 12.3)) FLD(g_chRun, 0x28, bool) = true;
    if (!host && at(12, 12.6)) ClickChallenge(0);
    if (host && at(13, 13.6)) { Check(ch() == g_chDef[1], "ranges: a challenge is running here: the panel is left alone"); FLD(g_chRun, 0x28, bool) = false; }
    if (host && at(14, 14.6)) Check(ch() == g_chDef[0], "ranges: ...it catches up afterwards");
    // both click at nearly the same time: the same in the end, and nothing goes back and forth
    if (at(15, host ? 15.3 : 15.0)) OpenPack(host ? 1 : 0), ClickChallenge(host ? 3 : 1);
    if (at(16, 18.0)) g_rgVerAt = g_rg.ver;
    if (at(17, 20.0)) {
        Check(st() == 1 && g_rg.theirs.eq(g_rg.seen) && (ch() == g_chDef[3] || ch() == g_chDef[1]), "ranges: both clicked at once: both show the same");
        Check((int)g_rg.ver == g_rgVerAt, "ranges: ...and nothing goes back and forth");
        // exactly at once (the same version): the host's stays, the joiner's gives way
        RangeSnap o = g_rg.seen; o.challenge = o.challenge == "Challenges/Rack" ? "Challenges/Duel" : o.challenge == "Challenges/House" ? "Challenges/Jungle" : "Challenges/House";
        if (o.pack == "Packs/Basics") o.challenge = "Challenges/Duel";
        OnRangeState(o, g_rg.ver, !host); printf("  (tie: v%u, gave up v%u, remote scene %d, seen %d, here %s/%s, theirs %s/%s, want %d)\n", g_rg.ver, g_rg.gaveUpVer, g_remote.sceneHash == g_rg.scene, ReadRange().eq(g_rg.seen), g_rg.seen.pack.c_str(), g_rg.seen.challenge.c_str(), o.pack.c_str(), o.challenge.c_str(), (int)g_rg.wanting);
        Check(g_rg.wanting == !host, host ? "ranges: a tie: the host's stays" : "ranges: a tie: the host's counts here");
        g_rg.wanting = false;
    }
    // the certification range
    if (at(18, 20.3)) { g_scene = 6; g_certRange = true; }
    if (!host && at(19, 23.0)) FoldCat(g_cat[1], true);
    if (!host && at(20, 23.1)) FoldCat(g_cat[2], true), FLD(g_cert, 0x28, FObj*) = g_lesson[1];
    if (host && at(21, 24.5)) {
        Check(FLD(g_cert, 0x28, FObj*) == g_lesson[1], "ranges: the friend's lesson shows here (96)");
        Check(FLD(g_cat[1], 0x70, bool) && FLD(g_cat[2], 0x70, bool) && !FLD(g_cat[0], 0x70, bool), "ranges: the categories they unfolded are unfolded here, the inner one too");
        FoldCat(g_cat[1], false);
    }
    if (!host && at(22, 25.8)) Check(!FLD(g_cat[1], 0x70, bool), "ranges: the friend folded one up: so did this panel");
}
