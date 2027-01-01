// menus.inc: the Hub's menus, the same for both players
// Shared: the main menu, the Hub's two terminals with a list of scenes, and the panel inside a challenge or certification range

static const uint8_t kNmMenu = 41;
static_assert(kNmMenu > EC_GRID, "that number is one of the shared save's messages");
static void EcoChargeClass(int cost, const char* what);  // economy.inc
static bool ReadNumbers(int out[9]);                      // economy.inc
static bool HostLetsStorage();                            // hostset.inc
static bool ClassTooDear(int cost) {                      // 134: the host doesn't pay for you, and what you earned here isn't enough
    int v[9];
    if (cost <= 0 || g_cfg.mode != Config::JOIN || HostLetsStorage() || !ReadNumbers(v) || v[0] >= cost) return false;
    LOG("menus: your class costs %d and you have %d of your own here: you go in with your friend's (134)", cost, v[0]);
    return true;
}

static struct MenusApi {
    bool tried = false, ok = false, sandboxOk = false, leverOk = false, dayOk = false;
    Il2CppClass *Panel = nullptr, *Sandbox = nullptr, *GridItem = nullptr;
    Il2CppObject *panelType = nullptr, *sandboxType = nullptr, *gridItemType = nullptr;
    // FacilityPanel
    size_t offCamp = 0x40, offFree = 0x48, offDaily = 0x50, offGrinding = 0x70, offLever = 0x88, offCurrent = 0x90, offState = 0x98;
    // FacilityPanelScreen.GameMode; the campaign screen; the free-play screen
    size_t offScrMode = 0x40;
    size_t offCRepop = 0x138, offCWeather = 0x140, offCList = 0x148, offCOverlay = 0x150, offCLoadout = 0x170, offCHistory = 0x178, offCCampaign = 0x180;
    size_t offFVendo = 0x60, offFLock = 0x68, offFRepop = 0x70, offFSeed = 0x78, offFList = 0xf8, offFWeather = 0x108, offFOverlay = 0x118,
           offFLoadout = 0x130, offFLevel = 0x138, offFCampaign = 0x140;
    size_t offToggle = 0x20, offTextValue = 0x48, offDropdown = 0x20, offDropValue = 0x130, offLeverIn = 0x70;
    size_t offLoName = 0x38, offLoPaid = 0x78, offLoCost = 0x7c, offModePays = 0x43, offGridLoadout = 0x68, offListDefault = 0x58, offListNow = 0x78;
    size_t offSbLever = 0x98, offSbGrinding = 0xa0, offSbScene = 0xa8, offSbMode = 0x50;
    size_t offDayLoading = 0x90, offDay = 0x94;
    const MethodInfo *mToCampaign = nullptr, *mToFree = nullptr, *mToDaily = nullptr, *mToHome = nullptr, *mPanelUpdate = nullptr;
    const MethodInfo *mCSetCampaign = nullptr, *mCHistory = nullptr, *mFSetCampaign = nullptr, *mFSetLevel = nullptr;
    const MethodInfo *mSetChecked = nullptr, *mSetText = nullptr, *mSetWeather = nullptr, *mListSet = nullptr;
    const MethodInfo *mSbLoad = nullptr, *mSbGrid = nullptr, *mDayStep = nullptr;
    // no class at the start: the class button's look (FreeplayLoadoutButton), the list's highlights
    bool blankOk = false;
    size_t offCBtn = 0x158, offFBtn = 0x120, offBtnTitle = 0x20, offBtnPic = 0x28, offBtnNoPic = 0x48, offBtnCost = 0x58, offGridMark = 0x58, offGridList = 0x70;
    const MethodInfo *mTmpText = nullptr, *mSprite = nullptr;
    const MethodInfo* mVisible = nullptr;       // Behaviour.isActiveAndEnabled
    const MethodInfo* mTreeOn = nullptr;        // GameObject.activeInHierarchy
    size_t offCfgMode = 0, offCfgLoadout = 0;   // FacilityRun.Config
    size_t offGrinder = 0x68, offGrPlayer = 0;  // FacilityPanel.Grinder; SosigGrinder.playerState.active
} MN;

static bool MenusOn() {
    static const bool on = !TEST_SWITCH("MENUS_OFF");
    return on;
}
static bool MenuSwitch(const char* name) { return !TEST_SWITCH(name); }
static bool Menus96() {
    static const bool on = !TEST_SWITCH("MENUS96_OFF");
    return on;
}
static void ResolveRange();                // the panels in the ranges, below
static void RangeFrame(uint32_t scene);

typedef void (*PanelUpdateFn)(Il2CppObject*, const MethodInfo*);
static PanelUpdateFn orig_PanelUpdate = nullptr;
static void hk_PanelUpdate(Il2CppObject* self, const MethodInfo* mi);
static PanelUpdateFn orig_CampOff = nullptr, orig_FreeOff = nullptr;
static void hk_CampOff(Il2CppObject* self, const MethodInfo* mi);
static void hk_FreeOff(Il2CppObject* self, const MethodInfo* mi);

static void ResolveMenus() {
    MN.tried = true;
    if (!MenusOn()) return;
    if (!R.tried) ResolveRun();  // its own first turn comes later in this frame
    ResolveRange();
    MN.Panel = FindClass("Footlong", "FacilityPanel");
    Il2CppClass* Camp = FindClass("Footlong", "FacilityCampaignScreen");
    Il2CppClass* Free = FindClass("Footlong", "FacilityFreePlayScreen");
    Il2CppClass* Scr = FindClass("Footlong", "FacilityPanelScreen");
    Il2CppClass* Tog = FindClass("Footlong", "ToggleField");
    Il2CppClass* Txt = FindClass("Footlong", "TextField");
    Il2CppClass* Wd = FindClass("Footlong", "WeatherDropdown");
    Il2CppClass* Dd = FindClass("TMPro", "TMP_Dropdown");
    Il2CppClass* Lev = FindClass("Footlong", "RetractableLever");
    Il2CppClass* Lo = FindClass("Footlong", "FacilityLoadout");
    Il2CppClass* Mode = FindClass("Footlong", "FacilityGameMode");
    Il2CppClass* List = FindClass("Footlong", "LoadoutList");
    MN.GridItem = FindClass("Footlong", "LoadoutGridItem");
    MN.Sandbox = FindClass("Footlong", "SandboxPanel");
    if (!MN.Panel || !Camp || !Free || !Scr || !Tog || !Txt || !Wd || !Dd || !Lev || !Lo || !Mode || !List || !R.ok) {
        LOG("menus: the Hub's menu classes aren't all there: the menus aren't shared");
        return;
    }
    size_t* need[] = {&MN.offCamp, &MN.offFree, &MN.offDaily, &MN.offGrinding, &MN.offLever, &MN.offCurrent, &MN.offState,
                      &MN.offScrMode, &MN.offCRepop, &MN.offCWeather, &MN.offCList, &MN.offCOverlay, &MN.offCLoadout, &MN.offCHistory,
                      &MN.offCCampaign, &MN.offFVendo, &MN.offFLock, &MN.offFRepop, &MN.offFSeed, &MN.offFList, &MN.offFWeather,
                      &MN.offFOverlay, &MN.offFLoadout, &MN.offFLevel, &MN.offFCampaign, &MN.offToggle, &MN.offTextValue, &MN.offDropdown,
                      &MN.offDropValue, &MN.offLeverIn, &MN.offLoName, &MN.offLoPaid, &MN.offLoCost, &MN.offModePays, &MN.offGridLoadout,
                      &MN.offListDefault};
    MN.offCamp = FieldOff(MN.Panel, "_campaignScreen"), MN.offFree = FieldOff(MN.Panel, "_freePlayScreen");
    MN.offDaily = FieldOff(MN.Panel, "_dailyRunMenu"), MN.offGrinding = FieldOff(MN.Panel, "Grinding");
    MN.offLever = FieldOff(MN.Panel, "lever"), MN.offCurrent = FieldOff(MN.Panel, "_currentScreen"), MN.offState = FieldOff(MN.Panel, "_currentState");
    MN.offScrMode = FieldOff(Scr, "GameMode");
    MN.offCRepop = FieldOff(Camp, "_repopToggle"), MN.offCWeather = FieldOff(Camp, "_weatherToggle"), MN.offCList = FieldOff(Camp, "_loadoutList");
    MN.offCOverlay = FieldOff(Camp, "_loadoutOverlay"), MN.offCLoadout = FieldOff(Camp, "_loadout"), MN.offCHistory = FieldOff(Camp, "_inHistory");
    MN.offCCampaign = FieldOff(Camp, "_campaign");
    MN.offFVendo = FieldOff(Free, "_sandboxVendo"), MN.offFLock = FieldOff(Free, "_spawnLocking"), MN.offFRepop = FieldOff(Free, "_repopulation");
    MN.offFSeed = FieldOff(Free, "_seedEntry"), MN.offFList = FieldOff(Free, "_loadoutList"), MN.offFWeather = FieldOff(Free, "_weatherDropdown");
    MN.offFOverlay = FieldOff(Free, "_loadoutOverlay"), MN.offFLoadout = FieldOff(Free, "_loadout"), MN.offFLevel = FieldOff(Free, "_level");
    MN.offFCampaign = FieldOff(Free, "_campaign");
    MN.offToggle = FieldOff(Tog, "IsChecked"), MN.offTextValue = FieldOff(Txt, "_value"), MN.offDropdown = FieldOff(Wd, "dropdown");
    MN.offDropValue = FieldOff(Dd, "m_Value"), MN.offLeverIn = FieldOff(Lev, "retracted");
    MN.offLoName = FieldOff(Lo, "displayName"), MN.offLoPaid = FieldOff(Lo, "paid"), MN.offLoCost = FieldOff(Lo, "cost");
    MN.offModePays = FieldOff(Mode, "payForLoadouts"), MN.offListDefault = FieldOff(List, "_defaultLoadout");
    MN.offListNow = FieldOff(List, "<CurrentLoadout>k__BackingField");  // not found: closing the list counts as picking
    MN.offGridLoadout = MN.GridItem ? FieldOff(MN.GridItem, "_loadout") : 0;
    bool all = true;
    for (size_t* p : need)
        if (!*p && p != &MN.offGridLoadout) all = false;
    MN.mToCampaign = FindMethod(MN.Panel, "GoToCampaignScreen", 0), MN.mToFree = FindMethod(MN.Panel, "GoToFreePlayScreen", 0);
    MN.mToDaily = FindMethod(MN.Panel, "GoToDailyRunScreen", 0), MN.mToHome = FindMethod(MN.Panel, "GoToModeSelectionScreen", 0);
    MN.mPanelUpdate = FindMethod(MN.Panel, "Update", 0);
    MN.mCSetCampaign = FindMethod(Camp, "SetCampaign", 1), MN.mCHistory = FindMethod(Camp, "ToggleHistory", 0);
    MN.mFSetCampaign = FindMethod(Free, "SetCampaign", 1), MN.mFSetLevel = FindMethod(Free, "SetLevel", 1);
    MN.mSetChecked = FindMethod(Tog, "SetChecked", 1), MN.mSetText = FindMethod(Txt, "set_Value", 1);
    MN.mSetWeather = FindMethod(Wd, "SetValue", 1, "System.Int32"), MN.mListSet = FindMethod(List, "SetValue", 1);
    MN.ok = all && MN.mToCampaign && MN.mToFree && MN.mToDaily && MN.mToHome && MN.mCSetCampaign && MN.mFSetCampaign && MN.mFSetLevel &&
            MN.mSetChecked && MN.mSetText && MN.mSetWeather && MN.mListSet && MN.mCHistory;
    if (MN.ok) MN.panelType = TypeObj(MN.Panel), MN.gridItemType = MN.GridItem ? TypeObj(MN.GridItem) : nullptr;
    if (MN.ok && MN.mPanelUpdate && MethodPtr(MN.mPanelUpdate)) {
        SwapMethodPtr(MN.mPanelUpdate, (void*)hk_PanelUpdate, (void**)&orig_PanelUpdate);
        MN.leverOk = true;
    }
    Il2CppClass *Btn = FindClass("Footlong", "FreeplayLoadoutButton"), *Zoom = FindClass("Footlong", "BackgroundZoomButton"),
                *Tmp = FindClass("TMPro", "TMP_Text"), *Img = FindClass("UnityEngine.UI", "Image"), *Be = FindClass("UnityEngine", "Behaviour");
    if (Btn && Zoom && Tmp && Img) {
        MN.offCBtn = FieldOff(Camp, "_loadoutButton"), MN.offFBtn = FieldOff(Free, "_loadoutButton");
        MN.offBtnTitle = FieldOff(Zoom, "TitleText"), MN.offBtnPic = FieldOff(Zoom, "Background");
        MN.offBtnNoPic = FieldOff(Btn, "_defaultSprite"), MN.offBtnCost = FieldOff(Btn, "_costRoot");
        MN.offGridMark = MN.GridItem ? FieldOff(MN.GridItem, "_highlight") : 0, MN.offGridList = MN.GridItem ? FieldOff(MN.GridItem, "_list") : 0;
        MN.mTmpText = FindMethod(Tmp, "set_text", 1), MN.mSprite = FindMethod(Img, "set_sprite", 1);
        MN.blankOk = MN.ok && MN.leverOk && MN.offListNow && MN.offCBtn && MN.offFBtn && MN.offBtnTitle && MN.offBtnPic && MN.offBtnNoPic && MN.offBtnCost &&
                     MN.mTmpText && MN.mSprite;
    }
    MN.mVisible = Be ? FindMethod(Be, "get_isActiveAndEnabled", 0) : nullptr;
    MN.mTreeOn = U.GameObject ? FindMethod(U.GameObject, "get_activeInHierarchy", 0) : nullptr;
    MN.offCfgMode = R.Config ? FieldOff(R.Config, "mode") : 0, MN.offCfgLoadout = R.Config ? FieldOff(R.Config, "loadout") : 0;
    if (MN.blankOk && !TEST_SWITCH("CLASSNOTE_OFF")) {  // Unity's own calls: a swap catches them
        const MethodInfo *c = FindMethod(Camp, "OnDisable", 0), *f = FindMethod(Free, "OnDisable", 0);
        if (c && MethodPtr(c)) SwapMethodPtr(c, (void*)hk_CampOff, (void**)&orig_CampOff);
        if (f && MethodPtr(f)) SwapMethodPtr(f, (void*)hk_FreeOff, (void**)&orig_FreeOff);
    }
    if (Il2CppClass* Gr = FindClass("Footlong", "SosigGrinder")) {
        Il2CppClass* Gs = NestedIn("Footlong", "SosigGrinder", "PlayerGrindState");
        size_t gs = FieldOff(Gr, "playerState"), on = Gs ? FieldOff(Gs, "active") : 0;  // a struct's offsets count an object's header
        MN.offGrinder = FieldOff(MN.Panel, "Grinder");
        MN.offGrPlayer = MN.offGrinder && gs && on >= 0x10 ? gs + on - 0x10 : 0;
    }
    if (MN.Sandbox) {
        MN.offSbLever = FieldOff(MN.Sandbox, "_lever"), MN.offSbGrinding = FieldOff(MN.Sandbox, "_grinding");
        MN.offSbScene = FieldOff(MN.Sandbox, "_currentSceneDef"), MN.offSbMode = FieldOff(MN.Sandbox, "_sandboxGameMode");
        MN.mSbLoad = FindMethod(MN.Sandbox, "LoadSceneDefPage", 1), MN.mSbGrid = FindMethod(MN.Sandbox, "ReturnToGrid", 0);
        MN.sandboxOk = MN.offSbScene && MN.offSbGrinding && MN.mSbLoad && MN.mSbGrid;
        if (MN.sandboxOk) MN.sandboxType = TypeObj(MN.Sandbox);
    }
    if (Il2CppClass* Day = FindClass("Footlong", "FacilityDailyRunScreen")) {
        MN.offDayLoading = FieldOff(Day, "_loading"), MN.offDay = FieldOff(Day, "_viewingDayOffset");
        MN.mDayStep = FindMethod(Day, "IncrementDay", 1);
        MN.dayOk = MN.offDayLoading && MN.offDay && MN.mDayStep;
    }
    LOG("menus support: main menu %s, the lever waiting for both %s, sandbox menu %s, challenge menu %s, the daily run's day %s", MN.ok ? "available" : "missing",
        MN.leverOk ? "available" : "missing", MN.sandboxOk ? "available" : "missing",
        !Menus96() ? "off" : MN.sandboxOk && MN.offSbMode ? "available" : "missing", !Menus96() ? "off" : MN.dayOk ? "available" : "missing");
    LOG("menus support: no class at the start %s, a class paid only once %s, telling which panels are switched off %s", MN.blankOk ? "available" : "missing",
        MN.offGrPlayer ? "available" : "missing", MN.mVisible ? "available" : "missing");
}

// ==== what this game's menus show ====

struct MenuSnap {
    // shared: whoever changed it last (ver)
    int32_t state = -1;
    uint8_t history = 0, vendo = 0, spawnLock = 0;
    std::string campCampaign, freeCampaign, level, seed, sandbox, challenges;
    int32_t day = 0;  // the daily run shown: 0 today, -1 yesterday...
    // the host's
    uint8_t repopC = 0, weatherC = 0, repopF = 0;
    int32_t weatherF = 0;
    // each their own
    uint8_t picked = 0;
    int32_t classCost = 0;  // what their class costs (0: free, or a mode that doesn't charge)
    std::string className;
    bool sharedEq(const MenuSnap& o) const {
        return state == o.state && history == o.history && vendo == o.vendo && spawnLock == o.spawnLock && campCampaign == o.campCampaign &&
               freeCampaign == o.freeCampaign && level == o.level && seed == o.seed && day == o.day;
    }
    bool hostEq(const MenuSnap& o) const { return repopC == o.repopC && weatherC == o.weatherC && repopF == o.repopF && weatherF == o.weatherF; }
    bool ownEq(const MenuSnap& o) const { return picked == o.picked && classCost == o.classCost && className == o.className; }
};

static struct {
    Pin panel, sandbox, challenges;
    // Each terminal has a version of its own
    uint32_t sbVer[2] = {}, theirSbVer[2] = {};  // the sandboxes', the challenges'
    bool dayPending = false;  // the friend's day isn't shown yet: the screen is loading another
    int32_t dayWant = 0;
    double dayAt = -1e9;
    uint32_t scene = 0;
    double sceneAt = -1e9, lookedAt = -1e9, polledAt = 0, sentAt = -1e9;
    bool haveSeen = false, haveTheirs[kMaxPlayers] = {}, haveHost = false, loggedFound = false;
    MenuSnap seen;        // as last read here (or applied)
    MenuSnap theirs[kMaxPlayers];  // each friend's last
    uint32_t theirGame[kMaxPlayers] = {};
    uint32_t ver = 0, theirVer = 0, seq = 0;
    uint32_t peerSession = 0, msgEpoch = 0;
    // the class
    int32_t classState = -1;  // the screen the class was set to naked on
    Pin forced;               // the loadout set then
    bool overlayOpen = false, picked = false, dirty = false;
    double forcedAt = -1e9;
    int forcedAgain = 0;
    bool emptied = false;  // the class list is open, its own note of the class emptied (ClassFrame)
    int pendingCharge = 0;
    std::string pendingName;
    int logs = 0;
    // no class chosen: on the campaign's screen, on free play's; the class the game had there before
    bool blanked[2] = {};
    Pin before[2];
    Pin noteWas;             // what the list's own note was before the open list emptied it
    std::string campAt;      // the campaign as the class list was opened, or the class picked
    Pin pickedLo;            // the class picked
    bool pickedOpen = false; // ...and the list is open again
    int64_t notMineSeed = -1;  // the run you followed into with the friend's class: none of yours
    // the friend's, for a panel that's switched off here; `want`: the main menu's
    bool sbPend[2] = {}, mainPend = false;
    std::string sbWant[2];
    MenuSnap want;
    double openedAt = -1e9;  // the friend's screen was opened here
    bool oldTold = false;
    bool halfWay = false;    // the main menu was looked for in the last frame, the terminals are next
    bool lacks = false;      // a terminal can't be found in this Hub
    int found = 0;           // which were, for the log
} g_mn;

// Is a panel switched on?
static bool MenuVisible(Il2CppObject* o) { return UAlive(o) && (!MN.mVisible || CallBool0(MN.mVisible, o)); }
static void CopyShared(MenuSnap& to, const MenuSnap& from) {
    to.state = from.state, to.history = from.history, to.vendo = from.vendo, to.spawnLock = from.spawnLock;
    to.campCampaign = from.campCampaign, to.freeCampaign = from.freeCampaign, to.level = from.level, to.seed = from.seed, to.day = from.day;
}

static Il2CppObject* MRef(Il2CppObject* o, size_t off) {
    if (!o || !off) return nullptr;
    Il2CppObject* v = *(Il2CppObject**)((char*)o + off);
    return Alive(v) ? v : nullptr;
}
static std::string AssetId(Il2CppObject* a) { return a && R.offAssetRef ? RefText((char*)a + R.offAssetRef) : std::string(); }
static Il2CppObject* AssetById(const std::string& id) {
    if (id.empty() || !R.mRefGet) return nullptr;
    alignas(16) uint8_t ref[64] = {};
    Il2CppObject* a = nullptr;
    if (!MakeRef(id, ref) ||
        !((bool (*)(void*, Il2CppObject**, const MethodInfo*))MethodPtr(R.mRefGet))(ref, &a, R.mRefGet) || !Alive(a))
        return nullptr;
    return a;
}
static bool Toggle(Il2CppObject* scr, size_t off) {
    Il2CppObject* t = MRef(scr, off);
    return t && *(bool*)((char*)t + MN.offToggle);
}
static bool OverlayOpen(Il2CppObject* scr, size_t off) {
    Il2CppObject* go = MRef(scr, off);
    if (!go || !H.mActiveSelf) return false;
    return ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mActiveSelf))(go, H.mActiveSelf);
}
// Both in the same Hub: the class rule is only for playing together
static bool MenusTogether() { return PeerLive() && GroupSession() && g_remote.sceneHash == g_mn.scene; }
static int32_t PanelState(Il2CppObject* p) { return p ? *(int32_t*)((char*)p + MN.offState) : -1; }
enum { MS_HOME = 0, MS_CAMPAIGN = 1, MS_FREE = 2, MS_DAILY = 3 };
static Il2CppObject* ClassScreen(Il2CppObject* p, int32_t st) {
    return st == MS_CAMPAIGN ? MRef(p, MN.offCamp) : st == MS_FREE ? MRef(p, MN.offFree) : nullptr;
}
static Il2CppObject* ClassOf(Il2CppObject* p, int32_t st) {
    Il2CppObject* s = ClassScreen(p, st);
    return s ? MRef(s, st == MS_CAMPAIGN ? MN.offCLoadout : MN.offFLoadout) : nullptr;
}
// What a class costs on this screen: the campaign charges a paid class if its mode does; free play never does
static int32_t ClassCost(Il2CppObject* p, int32_t st, Il2CppObject* lo) {
    if (st != MS_CAMPAIGN || !lo || !*(bool*)((char*)lo + MN.offLoPaid)) return 0;
    Il2CppObject* scr = ClassScreen(p, st);
    if (!scr || !R.mRefGet) return 0;
    Il2CppObject* mode = nullptr;
    if (!((bool (*)(void*, Il2CppObject**, const MethodInfo*))MethodPtr(R.mRefGet))((char*)scr + MN.offScrMode, &mode, R.mRefGet) ||
        !Alive(mode) || !*(bool*)((char*)mode + MN.offModePays))
        return 0;
    return *(int32_t*)((char*)lo + MN.offLoCost);
}
static std::string ClassName(Il2CppObject* lo) {
    char b[128] = "";
    if (lo && MN.offLoName) Utf16ToUtf8(*(Il2CppString**)((char*)lo + MN.offLoName), b, sizeof b);
    return b;
}

static MenuSnap ReadMenus() {
    MenuSnap s;
    Il2CppObject* p = UAlive(g_mn.panel) ? (Il2CppObject*)g_mn.panel : nullptr;
    if (p) {
        s.state = PanelState(p);
        if (Il2CppObject* c = MRef(p, MN.offCamp)) {
            s.history = *(bool*)((char*)c + MN.offCHistory);
            s.campCampaign = AssetId(MRef(c, MN.offCCampaign));
            s.repopC = Toggle(c, MN.offCRepop), s.weatherC = Toggle(c, MN.offCWeather);
        }
        if (Il2CppObject* f = MRef(p, MN.offFree)) {
            s.vendo = Toggle(f, MN.offFVendo), s.spawnLock = Toggle(f, MN.offFLock), s.repopF = Toggle(f, MN.offFRepop);
            s.freeCampaign = AssetId(MRef(f, MN.offFCampaign));
            s.level = AssetId(MRef(f, MN.offFLevel));
            if (Il2CppObject* t = MRef(f, MN.offFSeed)) {
                char b[128] = "";
                Utf16ToUtf8(*(Il2CppString**)((char*)t + MN.offTextValue), b, sizeof b);
                s.seed = b;
            }
            if (Il2CppObject* w = MRef(f, MN.offFWeather))
                if (Il2CppObject* d = MRef(w, MN.offDropdown)) s.weatherF = *(int32_t*)((char*)d + MN.offDropValue);
        }
        if (g_mn.mainPend) s.state = g_mn.want.state;
        Il2CppObject* lo = ClassOf(p, s.state);
        s.picked = s.state == MS_DAILY || (g_mn.picked && g_mn.classState == s.state);  // the daily run brings its own class
        s.className = ClassName(lo);
        s.classCost = ClassCost(p, s.state, lo);
    }
    if (MN.sandboxOk && UAlive(g_mn.sandbox)) s.sandbox = AssetId(MRef(g_mn.sandbox, MN.offSbScene));
    if (MN.sandboxOk && UAlive(g_mn.challenges)) s.challenges = AssetId(MRef(g_mn.challenges, MN.offSbScene));
    // the day only counts on its own screen: opening that shows today again
    if (p && MN.dayOk && Menus96() && s.state == MS_DAILY)
        if (Il2CppObject* d = MRef(p, MN.offDaily)) s.day = g_mn.dayPending ? g_mn.dayWant : *(int32_t*)((char*)d + MN.offDay);
    // what the friend picked on a panel that's switched off here counts as shown
    if (p && g_mn.mainPend) CopyShared(s, g_mn.want);
    if (g_mn.sbPend[0]) s.sandbox = g_mn.sbWant[0];
    if (g_mn.sbPend[1]) s.challenges = g_mn.sbWant[1];
    return s;
}

// ==== sending ====

// What the panel in a range shows
struct RangeSnap {
    uint8_t place = 0;  // 1 the challenges' panel, 2 the certifications'
    int32_t state = 0;  // challenges: 0 the packs, 1 a pack
    std::string pack, challenge, lesson;
    int32_t ipsc = 0;
    uint8_t nCats = 0;  // certifications: the categories, in the order they stand, and which are unfolded
    uint64_t cats = 0;
    bool eq(const RangeSnap& o) const {
        return place == o.place && state == o.state && pack == o.pack && challenge == o.challenge && lesson == o.lesson && ipsc == o.ipsc &&
               nCats == o.nCats && cats == o.cats;
    }
};
static struct {
    Pin holo, cert;
    uint32_t scene = 0;
    double sceneAt = -1e9, lookAt = -1e9, lookGap = 2, foundAt = -1e9;  // lookAt: the next search
    bool certNext = false;  // the challenges' panel was looked for in the last frame, the certifications' is next
    bool haveSeen = false, dirty = false;
    RangeSnap seen;    // as last read (or applied) here
    RangeSnap theirs;  // the friend's last
    uint32_t ver = 0, theirVer = 0, gaveUpVer = 0;
    // the friend's, on its way onto our panel
    bool wanting = false, slipped = false;
    RangeSnap want;
    double wantAt = -1e9, triedAt = -1e9, rightSince = -1, wantedAt = -1e9;
    double packAt = -1e9;    // a pack was opened here
    bool sincePack = true;   // ...and a challenge chosen in it since
    int logs = 0;
} g_rg;
static void OnRangeState(const RangeSnap& t, uint32_t ver, bool fromHost);

static void SendMenus(const MenuSnap& s, bool hub) {
    if (!GroupSession()) return;
    Wr m;
    m.u8(kNmMenu), m.u32(0), m.u32(0), m.u32(0);  // the shape ReadMessage skips: type, id, epoch, level
    m.u8((uint8_t)MyNumber());                      // the sender's player number (the host fills it in for more players)
    m.u32(++g_mn.seq), m.u32(g_mn.ver);
    m.u32((uint32_t)s.state), m.u8(s.history), m.u8(s.vendo), m.u8(s.spawnLock);
    m.str(s.campCampaign), m.str(s.freeCampaign), m.str(s.level), m.str(s.seed), m.str(s.sandbox);
    m.u8(s.repopC), m.u8(s.weatherC), m.u8(s.repopF), m.u32((uint32_t)s.weatherF);
    m.u8(s.picked), m.u32((uint32_t)s.classCost), m.str(s.className);
    // 96: is the sender at the Hub's menus, do the next two count, which panels were found there; the panel in their range
    m.u8(hub ? (Menus96() ? 3 : 1) | (UAlive(g_mn.panel) ? 4 : 0) | (UAlive(g_mn.sandbox) ? 8 : 0) | (UAlive(g_mn.challenges) ? 16 : 0) : 0), m.str(s.challenges), m.u32((uint32_t)s.day), m.u32(g_mn.sbVer[0]), m.u32(g_mn.sbVer[1]);
    const RangeSnap& g = g_rg.seen;
    m.u8(g_rg.haveSeen && !g_rg.wanting ? g.place : 0), m.u32(g_rg.ver), m.u32((uint32_t)g.state), m.str(g.pack), m.str(g.challenge), m.u32((uint32_t)g.ipsc);
    m.str(g.lesson), m.u8(g.nCats), m.u32((uint32_t)g.cats), m.u32((uint32_t)(g.cats >> 32));
    MsgSend(m.s);
    g_mn.sentAt = NowSec();
}

// ==== applying the friend's ====

static void Invoke0(const MethodInfo* m, Il2CppObject* self, const char* what) {
    if (m && UAlive(self)) SafeInvoke(m, self, nullptr, what);
}
static void Invoke1(const MethodInfo* m, Il2CppObject* self, void* arg, const char* what) {
    if (!m || !UAlive(self)) return;
    void* a[1] = {arg};
    SafeInvoke(m, self, a, what);
}
static void SetToggle(Il2CppObject* scr, size_t off, uint8_t want) {
    Il2CppObject* t = MRef(scr, off);
    if (!t || *(bool*)((char*)t + MN.offToggle) == (want != 0)) return;
    bool v = want != 0;
    Invoke1(MN.mSetChecked, t, &v, "setting a menu's check box");
}
static void SetWeather(Il2CppObject* f, int32_t idx) {
    Il2CppObject* w = MRef(f, MN.offFWeather);
    Il2CppObject* d = w ? MRef(w, MN.offDropdown) : nullptr;
    if (!d || idx < 0 || idx > 100 || *(int32_t*)((char*)d + MN.offDropValue) == idx) return;  // nonsense from the other game: left alone
    Invoke1(MN.mSetWeather, w, &idx, "setting the menu's weather");
}
static const char* StateName(int32_t s) {
    return s == MS_CAMPAIGN ? "campaign" : s == MS_FREE ? "free play" : s == MS_DAILY ? "daily run" : "main";
}

static void ApplyHostOptions(Il2CppObject* p, const MenuSnap& h) {
    Il2CppObject *c = MRef(p, MN.offCamp), *f = MRef(p, MN.offFree);
    if (c) SetToggle(c, MN.offCRepop, h.repopC), SetToggle(c, MN.offCWeather, h.weatherC);
    if (f) SetToggle(f, MN.offFRepop, h.repopF), SetWeather(f, h.weatherF);
}

// One of the Hub's terminals with a list of scenes (SandboxPanel): the page the friend has open
static void ApplyTerminal(Il2CppObject* sb, const std::string& now, const std::string& want, const char* what) {
    if (!MN.sandboxOk || !UAlive(sb) || want == now || *(bool*)((char*)sb + MN.offSbGrinding)) return;
    if (want.empty()) {
        Invoke0(MN.mSbGrid, sb, "back to the terminal's list");
        LOG("menus: your friend went back to the %s list: the lever goes in", what);
    } else if (Il2CppObject* def = AssetById(want)) {
        Invoke1(MN.mSbLoad, sb, def, "opening the friend's page");
        LOG("menus: your friend picked the %s %s: the lever is out", what, want.c_str());
    } else {
        LOG("menus: your friend picked a %s your game doesn't have (%s)", what, want.c_str());
    }
}

static void ApplyShared(const MenuSnap& t) {
    Il2CppObject* p = UAlive(g_mn.panel) ? (Il2CppObject*)g_mn.panel : nullptr;
    g_mn.mainPend = false, g_mn.want = t;
    MenuSnap now = ReadMenus();
    if (p && !MenuVisible(p)) {
        g_mn.mainPend = !now.sharedEq(t), g_mn.dayPending = false;
        if (g_mn.mainPend && LogMore(g_mn.logs, 40)) LOG("menus: your friend changed the main menu (%s); yours is switched off (you aren't near it): set once it's on", StateName(t.state));
        return;
    }
    if (p && !*(bool*)((char*)p + MN.offGrinding)) {
        if (t.state != now.state && t.state >= MS_HOME && t.state <= MS_DAILY) {
            const MethodInfo* m = t.state == MS_CAMPAIGN ? MN.mToCampaign : t.state == MS_FREE ? MN.mToFree : t.state == MS_DAILY ? MN.mToDaily : MN.mToHome;
            Invoke0(m, p, "opening the friend's menu");
            g_mn.openedAt = NowSec();
            LOG("menus: your friend opened the %s menu", StateName(t.state));
        }
        Il2CppObject *c = MRef(p, MN.offCamp), *f = MRef(p, MN.offFree);
        if (c && t.campCampaign != now.campCampaign)
            if (Il2CppObject* a = AssetById(t.campCampaign)) Invoke1(MN.mCSetCampaign, c, a, "picking the friend's campaign"), LOG("menus: your friend picked the campaign %s", t.campCampaign.c_str());
        if (c && t.history != now.history) Invoke0(MN.mCHistory, c, "showing the run history");
        if (f && t.freeCampaign != now.freeCampaign)
            if (Il2CppObject* a = AssetById(t.freeCampaign)) Invoke1(MN.mFSetCampaign, f, a, "picking the friend's campaign");
        if (f && t.level != now.level) {
            Il2CppObject* a = AssetById(t.level);
            if (a || t.level.empty()) Invoke1(MN.mFSetLevel, f, a, "picking the friend's level"), LOG("menus: your friend picked the level %s", t.level.empty() ? "(random)" : t.level.c_str());
        }
        if (f) SetToggle(f, MN.offFVendo, t.vendo), SetToggle(f, MN.offFLock, t.spawnLock);
        if (f && t.seed != now.seed)
            if (Il2CppObject* tf = MRef(f, MN.offFSeed)) Invoke1(MN.mSetText, tf, il2cpp_string_new(t.seed.c_str()), "typing the friend's seed");
    }
    g_mn.dayPending = false;
    if (Menus96() && MN.dayOk && t.state == MS_DAILY && abs(t.day / 2) < 5000 && ReadMenus().day != t.day) {  // nonsense: left alone
        g_mn.dayPending = true, g_mn.dayWant = t.day, g_mn.dayAt = NowSec();  // DayFrame
        LOG("menus: your friend looks at another day's run (%d)", t.day);
    }
}

// The friend's day, as soon as the daily screen isn't loading (IncrementDay does nothing while it is)
static void DayFrame(Il2CppObject* p) {
    if (!g_mn.dayPending) return;
    Il2CppObject* d = PanelState(p) == MS_DAILY ? MRef(p, MN.offDaily) : nullptr;
    if (!d || NowSec() - g_mn.dayAt > 10) { g_mn.dayPending = false; return; }
    if (*(bool*)((char*)d + MN.offDayLoading)) return;
    int32_t step = g_mn.dayWant - *(int32_t*)((char*)d + MN.offDay);
    g_mn.dayPending = false;
    if (step) Invoke1(MN.mDayStep, d, &step, "showing the friend's day");
}

// NM 41 (after the 13 bytes ReadMessage skipped)
static void OnMenuMsg(Rd& r) {
    r.u8();   // who: the packet says it
    r.u32();  // its running number: the channel is reliable and in order, so nothing older comes after
    uint32_t ver = r.u32();
    MenuSnap t;
    t.state = (int32_t)r.u32(), t.history = r.u8(), t.vendo = r.u8(), t.spawnLock = r.u8();
    t.campCampaign = r.str(), t.freeCampaign = r.str(), t.level = r.str(), t.seed = r.str(), t.sandbox = r.str();
    t.repopC = r.u8(), t.weatherC = r.u8(), t.repopF = r.u8(), t.weatherF = (int32_t)r.u32();
    t.picked = r.u8(), t.classCost = (int32_t)r.u32(), t.className = r.str();
    uint8_t hub = r.u8();
    t.challenges = r.str(), t.day = (int32_t)r.u32();
    uint32_t sbVer[2];
    sbVer[0] = r.u32(), sbVer[1] = r.u32();
    RangeSnap g;
    g.place = r.u8();
    uint32_t rver = r.u32();
    g.state = (int32_t)r.u32(), g.pack = r.str(), g.challenge = r.str(), g.ipsc = (int32_t)r.u32(), g.lesson = r.str(), g.nCats = r.u8();
    g.cats = r.u32(), g.cats |= (uint64_t)r.u32() << 32;
    if (r.bad || !MenusOn()) return;
    const bool first = !MineCounts();  // both at once: the lower number's
    if (g.place) OnRangeState(g, rver, first);
    if (!MN.ok || !(hub & 1)) return;  // they aren't at the Hub's menus
    bool main = hub & 4;               // their main menu was found: otherwise there's nothing of it in here
    if (!main) t.picked = 0, t.state = -1;
    if (!(hub & 2)) t.day = ReadMenus().day;  // theirs doesn't share it: ours stays
    if (ver > g_mn.theirVer) g_mn.theirVer = ver;
    bool fromHost = FromHost();
    if (t.picked != g_mn.theirs[g_who].picked || !g_mn.haveTheirs[g_who]) {
        if (t.picked && LogMore(g_mn.logs, 40)) LOG("menus: your friend picked their class (%s)", t.className.c_str());
    }
    g_mn.theirs[g_who] = t, g_mn.haveTheirs[g_who] = true;
    if (fromHost) g_mn.haveHost = main;
    // the shared part: the newer version wins, the host's on a tie
    MenuSnap here = ReadMenus();
    bool fresh = g_mn.haveSeen && !here.sharedEq(g_mn.seen);
    bool freshSb[2] = {g_mn.haveSeen && here.sandbox != g_mn.seen.sandbox, g_mn.haveSeen && here.challenges != g_mn.seen.challenges};
    if (main && UAlive(g_mn.panel) && (ver > g_mn.ver || (ver == g_mn.ver && first && !fresh))) {
        fresh = false;
        g_mn.ver = ver;
        ApplyShared(t);
    }
    for (int i = 0; i < 2; i++) {
        if (i == 1 && (!(hub & 2) || !Menus96())) break;
        if (sbVer[i] > g_mn.theirSbVer[i]) g_mn.theirSbVer[i] = sbVer[i];
        // one that isn't found yet, theirs or yours: it's said again in 3 s
        Il2CppObject* term = i ? g_mn.challenges : g_mn.sandbox;
        if (!(hub & (i ? 16 : 8)) || !UAlive(term)) continue;
        if (sbVer[i] < g_mn.sbVer[i] || (sbVer[i] == g_mn.sbVer[i] && (!first || freshSb[i]))) continue;
        freshSb[i] = false;
        g_mn.sbVer[i] = sbVer[i];
        g_mn.sbPend[i] = false;
        MenuSnap now = ReadMenus();
        if (!MenuVisible(term)) {
            const std::string& w = i ? t.challenges : t.sandbox;
            g_mn.sbPend[i] = w != (i ? now.challenges : now.sandbox), g_mn.sbWant[i] = w;
            if (g_mn.sbPend[i] && LogMore(g_mn.logs, 40))
                LOG("menus: your friend picked the %s %s; your terminal is switched off (you aren't near it): set once it's on", i ? "challenge range" : "sandbox", w.empty() ? "(back to the list)" : w.c_str());
            continue;
        }
        if (i == 0) ApplyTerminal(g_mn.sandbox, now.sandbox, t.sandbox, "sandbox");
        else ApplyTerminal(g_mn.challenges, now.challenges, t.challenges, "challenge range");
    }
    if (fromHost && main && MenuSwitch("MENUS_HOSTOPTS_OFF") && MenuVisible(g_mn.panel)) ApplyHostOptions(g_mn.panel, t);
    // what's shown now is no news to send back (a fresh click of yours is: MenusFrame sees it next)
    MenuSnap s = ReadMenus();
    if (!fresh) CopyShared(g_mn.seen, s);
    if (!freshSb[0]) g_mn.seen.sandbox = s.sandbox;
    if (!freshSb[1]) g_mn.seen.challenges = s.challenges;
    if (fromHost) g_mn.seen.repopC = s.repopC, g_mn.seen.weatherC = s.weatherC, g_mn.seen.repopF = s.repopF, g_mn.seen.weatherF = s.weatherF;
}

// ==== the class ====

// The naked class: a class list entry named so; otherwise the list's own default
static Il2CppObject* NakedClass(Il2CppObject* list) {
    static int logs = 0;
    if (MN.gridItemType && MN.offGridLoadout)
        for (Il2CppObject* gi : AllOf(MN.gridItemType, true)) {
            Il2CppObject* lo = MRef(gi, MN.offGridLoadout);
            std::string n = ClassName(lo);
            for (auto& ch : n) ch = (char)tolower((unsigned char)ch);
            if (lo && n.find("naked") != std::string::npos) return lo;
        }
    Il2CppObject* def = nullptr;
    if (list && MN.offListDefault && R.mRefGet &&
        ((bool (*)(void*, Il2CppObject**, const MethodInfo*))MethodPtr(R.mRefGet))((char*)list + MN.offListDefault, &def, R.mRefGet) && Alive(def)) {
        if (LogMore(logs, 3)) LOG("menus: no class named Naked in the list; the list's default (%s) is set instead", ClassName(def).c_str());
        return def;
    }
    return nullptr;
}

// No class chosen
static bool BlankOn() {
    static const bool on = !TEST_SWITCH("CLASSBLANK_OFF");
    return on && MN.blankOk;
}
// What you pick while alone counts as well
static bool KeepPicks() {
    static const bool on = !TEST_SWITCH("CLASSKEEP_OFF");
    return on;
}
static void BlankClass(int32_t st, Il2CppObject* scr, Il2CppObject* list) {
    int i = st == MS_FREE;
    size_t off = i ? MN.offFLoadout : MN.offCLoadout;
    if (Il2CppObject* lo = MRef(scr, off)) g_mn.before[i] = lo;
    StoreRef(scr, (char*)scr + off, nullptr);
    g_mn.blanked[i] = true;
    if (Il2CppObject* b = MRef(scr, i ? MN.offFBtn : MN.offCBtn)) {
        if (Il2CppObject* t = MRef(b, MN.offBtnTitle)) Invoke1(MN.mTmpText, t, il2cpp_string_new(""), "emptying the class button");
        Il2CppObject *pic = MRef(b, MN.offBtnPic), *none = MRef(b, MN.offBtnNoPic);
        if (pic) Invoke1(MN.mSprite, pic, none, "emptying the class button's picture");
        Il2CppObject* cost = MRef(b, MN.offBtnCost);
        if (UAlive(cost)) SetActive(cost, false);
    }
    if (MN.gridItemType && MN.offGridMark && MN.offGridList)  // its entry in the list isn't marked as chosen
        for (Il2CppObject* gi : AllOf(MN.gridItemType, true)) {
            Il2CppObject* mark = MRef(gi, MN.offGridList) == list ? MRef(gi, MN.offGridMark) : nullptr;
            if (UAlive(mark)) SetActive(mark, false);
        }
}
// Alone at the menus: the class the game had there is back, so you can play as without the mod
static void UnblankClasses(Il2CppObject* p) {
    for (int i = 0; i < 2; i++) {
        if (!g_mn.blanked[i] || (KeepPicks() && g_mn.emptied)) continue;  // the list is open: you're choosing
        int32_t st = i ? MS_FREE : MS_CAMPAIGN;
        Il2CppObject *scr = ClassScreen(p, st), *list = scr ? MRef(scr, i ? MN.offFList : MN.offCList) : nullptr, *was = g_mn.before[i];
        if (ClassOf(p, st)) { g_mn.blanked[i] = false; continue; }
        if (!UAlive(was)) was = NakedClass(list);  // the list's default
        if (!list || !was) continue;               // still none: the lever stays in
        g_mn.blanked[i] = false;
        Invoke1(MN.mListSet, list, was, "giving the class back");
        if (LogMore(g_mn.logs, 40)) LOG("menus: you're alone at the menus: the %s menu has the class %s again", StateName(st), ClassName(was).c_str());
    }
}
static std::string CampaignOn(int32_t st, Il2CppObject* scr) { return AssetId(MRef(scr, st == MS_FREE ? MN.offFCampaign : MN.offCCampaign)); }
static double g_classOpenAt = -1e9;  // when the class list was opened
static bool PieceOn(const char* off);
static void BlankFrame(int32_t st, Il2CppObject* scr, Il2CppObject* list, bool together) {
    // Another campaign makes the class list fill itself again: it takes its first class and closes, as if that had been clicked
    static const bool refill = !TEST_SWITCH("CLASSREFILL_OFF");
    if (!scr || !list) return;
    if (st != g_mn.classState) {  // the screen was opened: nobody has picked
        g_mn.classState = st, g_mn.picked = false, g_mn.overlayOpen = false, g_mn.emptied = false;
        g_mn.forcedAt = NowSec(), g_mn.forcedAgain = 0;
        g_mn.noteWas = nullptr, g_mn.pickedLo = nullptr, g_mn.pickedOpen = false;
        if (!together) return;
        BlankClass(st, scr, list);
        if (LogMore(g_mn.logs, 40)) LOG("menus: the %s menu starts with no class chosen; the lever waits until both of you pick one", StateName(st));
        return;
    }
    if (g_mn.picked) {
        Il2CppObject* lo = MRef(scr, st == MS_CAMPAIGN ? MN.offCLoadout : MN.offFLoadout);
        bool open = OverlayOpen(scr, st == MS_CAMPAIGN ? MN.offCOverlay : MN.offFOverlay);
        if (!refill || !lo || open) { g_mn.pickedOpen = open; return; }
        std::string camp = CampaignOn(st, scr);
        bool other = lo != (Il2CppObject*)g_mn.pickedLo;
        if (other && camp != g_mn.campAt) {
            g_mn.picked = g_mn.pickedOpen = false, g_mn.pickedLo = nullptr;
            if (LogMore(g_mn.logs, 40)) LOG("menus: another campaign: the game put the class %s in place of the one you picked; pick again", ClassName(lo).c_str());
            if (together) BlankClass(st, scr, list);
            return;
        }
        if (other) g_mn.pickedLo = lo;  // you picked another one
        g_mn.pickedOpen = false, g_mn.campAt = camp;
        return;
    }
    // A pick is a class that's there once the open list has closed
    Il2CppObject** note = (Il2CppObject**)((char*)list + MN.offListNow);
    if (OverlayOpen(scr, st == MS_CAMPAIGN ? MN.offCOverlay : MN.offFOverlay)) {
        if (!g_mn.emptied) g_mn.campAt = CampaignOn(st, scr), g_classOpenAt = NowSec();
        if (*note) g_mn.noteWas = *note, StoreRef(list, note, nullptr);
        g_mn.emptied = true;
        return;
    }
    Il2CppObject* lo = MRef(scr, st == MS_CAMPAIGN ? MN.offCLoadout : MN.offFLoadout);
    bool wasOpen = g_mn.emptied;
    g_mn.emptied = false;
    if (refill && wasOpen && lo && *note && CampaignOn(st, scr) != g_mn.campAt) {
        if (LogMore(g_mn.logs, 40)) LOG("menus: another campaign closed the class list: %s wasn't your pick", ClassName(lo).c_str());
        if (together) BlankClass(st, scr, list);
        return;
    }
    //  All three of them had "picked" Hunter, the first in the list, a moment after the list opened
    static int fast = 0;
    static double fastAt = -1e9;
    if (wasOpen && lo && *note && NowSec() - g_classOpenAt < 0.5 && PieceOn("CLASSFAST_OFF")) {
        if (NowSec() - fastAt > 10) fast = 0;
        fastAt = NowSec();
        if (++fast <= 2) {
            LOG("menus: the class list opened and shut by itself with %s: that's no pick, blank again", ClassName(lo).c_str());
            if (together) BlankClass(st, scr, list);
            return;
        }
    }
    if (wasOpen && lo && *note) {
        g_mn.pickedLo = lo, g_mn.pickedOpen = false, g_mn.campAt = CampaignOn(st, scr);
        g_mn.picked = true, g_mn.blanked[st == MS_FREE] = false;
        LOG("menus: you picked your class (%s)", ClassName(lo).c_str());
        return;
    }
    if (wasOpen) {
        Il2CppObject* was = g_mn.noteWas ? (Il2CppObject*)g_mn.noteWas : (Il2CppObject*)g_mn.before[st == MS_FREE];
        if (was && !*note) StoreRef(list, note, was);
        if (LogMore(g_mn.logs, 40)) LOG("menus: you closed the class list without picking: the lever still waits");
    }
    if (!together) return;
    if (lo && !g_mn.blanked[st == MS_FREE]) {  // your friend is here now, and you hadn't picked
        if (LogMore(g_mn.logs, 40)) LOG("menus: your friend is here: the %s menu has no class chosen; the lever waits until both of you pick one", StateName(st));
        BlankClass(st, scr, list);
        return;
    }
    // The game chose one by itself: the remembered one, loaded a moment after a screen first opens, or the list filling itself again
    if (lo && g_mn.forcedAgain < 200) {
        if (LogMore(g_mn.forcedAgain, 5)) LOG("menus: the game chose the class %s by itself: blank again, nobody picked", ClassName(lo).c_str());
        BlankClass(st, scr, list);
    }
}

// A screen that's switched off saves the class in its list's note: walking off with the list open would have saved none
static void NoteBack(Il2CppObject* scr, bool free) {
    Il2CppObject* list = MenusOn() && UAlive(scr) ? MRef(scr, free ? MN.offFList : MN.offCList) : nullptr;
    if (!list || !g_mn.emptied || g_mn.classState != (free ? MS_FREE : MS_CAMPAIGN)) return;
    g_mn.emptied = false;  // and coming back finds the list closed: no pick
    Il2CppObject** note = (Il2CppObject**)((char*)list + MN.offListNow);
    Il2CppObject* was = g_mn.noteWas ? (Il2CppObject*)g_mn.noteWas : (Il2CppObject*)g_mn.before[free];
    if (*note || !was) return;
    StoreRef(list, note, was);
    if (LogMore(g_mn.logs, 40)) LOG("menus: you left with the class list open: the class remembered stays %s", ClassName(was).c_str());
}
static void hk_CampOff(Il2CppObject* self, const MethodInfo* mi) { NoteBack(self, false); if (orig_CampOff) orig_CampOff(self, mi); }
static void hk_FreeOff(Il2CppObject* self, const MethodInfo* mi) { NoteBack(self, true); if (orig_FreeOff) orig_FreeOff(self, mi); }

static void ClassFrame(Il2CppObject* p) {
    int32_t st = PanelState(p);
    if ((g_mn.blanked[0] || g_mn.blanked[1]) && !MenusTogether()) UnblankClasses(p);
    bool classScreen = st == MS_CAMPAIGN || st == MS_FREE;
    bool together = MenusTogether();
    if (!classScreen || (!together && !(BlankOn() && KeepPicks()))) {
        if (st != g_mn.classState) g_mn.classState = -1, g_mn.picked = false, g_mn.forced = nullptr;
        return;
    }
    Il2CppObject* scr = ClassScreen(p, st);
    Il2CppObject* list = scr ? MRef(scr, st == MS_CAMPAIGN ? MN.offCList : MN.offFList) : nullptr;
    if (BlankOn()) return BlankFrame(st, scr, list, together);
    if (st != g_mn.classState) {  // the screen was opened: the class starts as the naked one, nobody has picked
        g_mn.classState = st, g_mn.picked = false, g_mn.overlayOpen = false, g_mn.emptied = false;
        Il2CppObject* naked = NakedClass(list);
        if (naked && list) {
            Invoke1(MN.mListSet, list, naked, "setting the naked class");
            if (LogMore(g_mn.logs, 40)) LOG("menus: the %s menu starts with the class %s; the lever waits until both of you pick one", StateName(st), ClassName(naked).c_str());
        }
        g_mn.forced = naked ? naked : ClassOf(p, st);
        g_mn.forcedAt = NowSec(), g_mn.forcedAgain = 0;
        return;
    }
    Il2CppObject* lo = ClassOf(p, st);
    bool open = OverlayOpen(scr, st == MS_CAMPAIGN ? MN.offCOverlay : MN.offFOverlay);
    bool wasOpen = g_mn.overlayOpen;
    g_mn.overlayOpen = open;
    if (g_mn.picked || !lo) return;
    // Picked: only through the class list (it closes when a class is clicked: SetLoadout,)
    Il2CppObject** note = MN.offListNow && list ? (Il2CppObject**)((char*)list + MN.offListNow) : nullptr;
    if (note && open) {
        if (*note) StoreRef(list, note, nullptr);
        g_mn.emptied = true;
        return;
    }
    bool clicked = note ? g_mn.emptied && *note : wasOpen && !open;
    bool leftIt = g_mn.emptied && !clicked;
    g_mn.emptied = false;
    if (leftIt) {
        if (LogMore(g_mn.logs, 40)) LOG("menus: you closed the class list without picking: the lever still waits");
        if (Il2CppObject* naked = (Il2CppObject*)g_mn.forced) Invoke1(MN.mListSet, list, naked, "setting the naked class");
        return;
    }
    if (clicked) {
        g_mn.picked = true;
        LOG("menus: you picked your class (%s)", ClassName(lo).c_str());
        return;
    }
    // Another class without the list: the remembered one, loaded a moment after a screen first opens (DelayedLoadPrefs)
    Il2CppObject* naked = (Il2CppObject*)g_mn.forced;
    if (!open && naked && list && lo != naked && g_mn.forcedAgain < 20 && NowSec() - g_mn.forcedAt > 0.1) {
        g_mn.forcedAt = NowSec(), g_mn.forcedAgain++;
        Invoke1(MN.mListSet, list, naked, "setting the naked class");
    }
}

static bool DeadHoldsLever();  // deadwait.inc (L1)
// 0.70 The host's game never took note of its own class list
static void CopyShared(MenuSnap& to, const MenuSnap& from);
static MenuSnap ReadMenus();
static void PanelRuns(Il2CppObject* self) {
    if (self == (Il2CppObject*)g_mn.panel || !MenuVisible(self) || !PieceOn("MENUPANEL_OFF")) return;
    if (UAlive(g_mn.panel) && MenuVisible(g_mn.panel)) return;
    const bool other = UAlive(g_mn.panel);
    g_mn.panel = self;
    for (int i = 0; i < 2; i++) g_mn.blanked[i] = false, g_mn.before[i] = nullptr;
    g_mn.classState = -1, g_mn.picked = false, g_mn.forced = nullptr;
    if (g_mn.haveSeen) CopyShared(g_mn.seen, ReadMenus());  // how it's found is no click of yours
    if (LogMore(g_mn.logs, 40)) LOG("menus: the Facility's menu that you're at is %s: followed from now on", other ? "another one than the one found before" : "found now");
}
// After FacilityPanel.Update has put the lever out or in by its own rule: in again until all have picked
static void hk_PanelUpdate(Il2CppObject* self, const MethodInfo* mi) {
    if (orig_PanelUpdate) orig_PanelUpdate(self, mi);
    if (!MenusOn() || !MN.ok || !UAlive(self)) return;
    PanelRuns(self);
    Il2CppObject* lever = MRef(self, MN.offLever);
    int32_t st = PanelState(self);
    // GoToFacility does nothing while the panel's Grinding is set
    static const bool once = !TEST_SWITCH("GRINDONCE_OFF"), both = !TEST_SWITCH("BOTHCLASS_OFF");
    Il2CppObject* gr = once && MN.offGrPlayer ? MRef(self, MN.offGrinder) : nullptr;
    if (gr) {
        bool on = *(bool*)((char*)gr + MN.offGrPlayer), *flag = (bool*)((char*)self + MN.offGrinding);
        if (on && !*flag && LogMore(g_mn.logs, 40)) LOG("menus: the grinder has you: another pull does nothing, a class is paid once");
        *flag = on;
    }
    // no class chosen: never a run from there, alone neither: the game would fail while charging for it
    if (lever && (st == MS_CAMPAIGN || st == MS_FREE) && g_mn.blanked[st == MS_FREE] && !ClassOf(self, st)) *(bool*)((char*)lever + MN.offLeverIn) = true;
    if (lever && (st == MS_CAMPAIGN || st == MS_FREE || st == MS_DAILY) && !*(bool*)((char*)self + MN.offGrinding) && DeadHoldsLever()) {
        *(bool*)((char*)lever + MN.offLeverIn) = true;
        return;
    }
    if (!both || !MenusTogether()) return;
    if (!lever || (st != MS_CAMPAIGN && st != MS_FREE) || *(bool*)((char*)self + MN.offGrinding)) return;
    bool mine = g_mn.picked && g_mn.classState == st;
    long long theirCost = 0;
    bool theirs = true;  // everybody who's here has picked
    EachFriend([&] {
        if (!FriendHere()) return;
        const MenuSnap& t = g_mn.theirs[g_who];
        theirs &= g_mn.haveTheirs[g_who] && t.picked && t.state == st;
        if (t.classCost > 0) theirCost += t.classCost;
    });
    bool money = true;
    if (mine && theirs && st == MS_CAMPAIGN) {
        int32_t my = ClassCost(self, st, ClassOf(self, st)), v[9];
        if (theirCost > 0 && EA.ok && HostLetsStorage() && ReadNumbers(v))  // yours alone: the game looks itself
             money = (long long)v[0] >= (long long)my + theirCost;
    }
    static bool held = false;
    bool hold = !mine || !theirs || !money;
    if (hold) *(bool*)((char*)lever + MN.offLeverIn) = true;
    static int why = -1;
    const int is = !hold ? 0 : !mine ? 1 : !theirs ? 2 : 3;
    if (is != why && LogMore(g_mn.logs, 40)) LOG("menus: the lever waits for: %s", is == 1 ? "your class" : is == 2 ? "somebody else's class" : is == 3 ? "money for all of your classes" : "nothing");
    why = is;
    if (hold != held && LogMore(g_mn.logs, 40))
        LOG(hold ? (!money ? "menus: the lever stays in: the money doesn't pay for both of your classes" : "menus: the lever stays in until both of you have picked a class")
                 : "menus: both of you picked a class: the lever may come out");
    held = hold;
}

// Paid by this game already: you pulled your own lever just now, also when that run was given up again for your friend's
static bool PaidMyself() {
    double now = NowSec();
    return now - g_lastOwnRun <= 30 || (now - g_ranOwnAt < 60 && MenuSwitch("PAIDONCE_OFF"));
}
// Your friend started over from the scoreboard: you go again with the class you had, not theirs
static void OwnClassAgain(std::vector<RunField>& fields) {
    Il2CppObject* cfg = g_here.run && R.offConfig ? *(Il2CppObject**)((char*)g_here.run + R.offConfig) : nullptr;
    if (!Alive(cfg) || !MN.offCfgMode || !MN.offCfgLoadout) return;
    if (g_mn.notMineSeed == g_here.seed) { g_mn.notMineSeed = g_follow.seed; return; }  // never picked one: the friend's again
    std::string mode = RefText((char*)cfg + MN.offCfgMode), mine = RefText((char*)cfg + MN.offCfgLoadout);
    RunField* lf = nullptr;
    bool sameMode = false;
    for (auto& rf : fields) {
        if (rf.nameHash == Fnv("loadout") && rf.kind == RF_REF) lf = &rf;
        if (rf.nameHash == Fnv("mode") && rf.kind == RF_REF) sameMode = rf.ref == mode;
    }
    if (!lf || !sameMode || mine.empty()) return;
    Il2CppObject *m = AssetById(mode), *lo = AssetById(mine);
    if (!lo) return;
    int32_t cost = m && *(bool*)((char*)m + MN.offModePays) && *(bool*)((char*)lo + MN.offLoPaid) ? *(int32_t*)((char*)lo + MN.offLoCost) : 0;
    if (cost > 0 && !MenuSwitch("HOSTPAYS_OFF")) return;
    if (!PaidMyself() && ClassTooDear(cost)) return;
    if (lf->ref != mine) LOG("menus: starting over with your own class (%s), not your friend's (%s)", ClassName(lo).c_str(), lf->ref.c_str());
    lf->ref = mine;
    if (cost > 0 && !PaidMyself()) g_mn.pendingCharge = cost, g_mn.pendingName = ClassName(lo);
}
// run.inc, FollowRunStart, before the friend's run is built: go in with your own class, not theirs
static void MenusOwnClass(std::vector<RunField>& fields) {
    g_mn.pendingCharge = 0;
    if (!MenusOn() || !MN.ok || !MenuSwitch("OWNCLASS_OFF")) return;
    if (Alive(g_here.board) && MenuSwitch("OVERCLASS_OFF")) return OwnClassAgain(fields);
    if (!UAlive(g_mn.panel)) return;
    g_mn.notMineSeed = g_follow.seed;  // until one of yours goes in, below
    Il2CppObject* p = g_mn.panel;
    int32_t st = PanelState(p);
    Il2CppObject* scr = ClassScreen(p, st);
    Il2CppObject* lo = ClassOf(p, st);
    if (!scr || !lo) return;
    std::string mode = RefText((char*)scr + MN.offScrMode), mine = AssetId(lo);
    RunField* lf = nullptr;
    bool sameMode = false;
    for (auto& rf : fields) {
        if (rf.nameHash == Fnv("loadout") && rf.kind == RF_REF) lf = &rf;
        if (rf.nameHash == Fnv("mode") && rf.kind == RF_REF) sameMode = rf.ref == mode;
    }
    if (!lf || !sameMode || mine.empty()) return;
    // only a class picked this time, for this screen: following from a menu nobody touched, it's the friend's
    if (!g_mn.picked || g_mn.classState != st) return;
    g_mn.notMineSeed = -1;
    int32_t cost = ClassCost(p, st, lo);
    if (!PaidMyself() && ClassTooDear(cost)) return;
    bool same = lf->ref == mine;  // you both picked it: nothing to change, but yours costs too
    if (same && (cost <= 0 || !MenuSwitch("HOSTPAYS_OFF"))) return;
    if (cost > 0 && !MenuSwitch("HOSTPAYS_OFF")) {
        LOG("menus: your class (%s) costs money; you go in with your friend's (HOSTPAYS_OFF)", ClassName(lo).c_str());
        return;
    }
    if (!same) LOG("you go in with your own class (%s), not your friend's (%s)", ClassName(lo).c_str(), lf->ref.c_str());
    lf->ref = mine;
    // paid: charged once the run is made; not if this game paid already by pulling its own lever just now
    if (cost > 0 && !PaidMyself()) g_mn.pendingCharge = cost, g_mn.pendingName = ClassName(lo);
    else if (cost > 0) LOG("menus: your class was paid when you pulled your own lever");
}
// run.inc: the friend's run was made here with the fields above
static size_t LoadoutOff() { return MN.offCfgLoadout; }
static void MenusFollowStarted() {
    if (g_mn.pendingCharge > 0) EcoChargeClass(g_mn.pendingCharge, g_mn.pendingName.c_str());
    g_mn.pendingCharge = 0;
}

// ==== the panels in the ranges ====

static struct RangeApi {
    bool challengeOk = false, certOk = false;
    Il2CppObject *holoType = nullptr, *packBtnType = nullptr, *btnType = nullptr, *certType = nullptr, *catType = nullptr;
    size_t offSel = 0, offState = 0, offMgr = 0;                                      // ChallengeHoloPanel
    size_t offPack = 0, offPackList = 0, offFirst = 0, offChallenge = 0, offIpsc = 0;  // ChallengeSelectionPanel (offPackList: its _pack.Challenges)
    size_t offBtnPack = 0, offBtnChallenge = 0, offDefId = 0;
    size_t offRunner = 0, offSceneRunner = 0, offRunning1 = 0, offRunning2 = 0;       // is a challenge going on
    size_t offLesson = 0, offLessonId = 0, offSlMgr = 0, offDefs = 0, offLessons = 0;  // certifications
    size_t offCatActive = 0;
    const MethodInfo *mSelectPack = nullptr, *mGoHome = nullptr, *mClick = nullptr, *mIpsc = nullptr;
    const MethodInfo *mLoadLesson = nullptr, *mCatActive = nullptr, *mVisible = nullptr;
} RG;

static void ResolveRange() {
    if (!Menus96()) return;
    const char* C = "Footlong.Challenge.ChallengeSelection";
    const char* L = "Footlong.StructuredLearning.CategoryPanel";
    Il2CppClass *Holo = FindClass(C, "ChallengeHoloPanel"), *Sel = FindClass(C, "ChallengeSelectionPanel"), *PackBtn = FindClass(C, "ChallengePackButton"),
                *Btn = FindClass(C, "ChallengeSelectionButton"), *Def = FindClass("Footlong", "ChallengeDefinition"), *Mgr = FindClass("", "Challenge_Manager"),
                *Run1 = FindClass("", "Challenge"), *Run2 = FindClass("Footlong", "ChallengeScene");
    if (Holo && Sel && PackBtn && Btn && Def && Mgr && Run1 && Run2) {
        RG.offSel = FieldOff(Holo, "_challengeSelectionPanel"), RG.offState = FieldOff(Holo, "_state"), RG.offMgr = FieldOff(Holo, "<Manager>k__BackingField");
        RG.offPack = FieldOff(Sel, "_pack"), RG.offFirst = FieldOff(Sel, "_firstChallenge"), RG.offChallenge = FieldOff(Sel, "_challenge");
        FieldInfo* pf = il2cpp_class_get_field_from_name(Sel, "_pack");  // ChallengePack is a struct inside ChallengePackSO
        size_t in = FieldOff(pf ? il2cpp_class_from_type(il2cpp_field_get_type(pf)) : nullptr, "Challenges");
        RG.offPackList = in >= 0x10 && RG.offPack ? RG.offPack + in - 0x10 : 0;  // a struct's offsets count an object's header
        RG.offIpsc = FieldOff(Sel, "ipsecMode"), RG.offBtnPack = FieldOff(PackBtn, "_challengePack");
        RG.offBtnChallenge = FieldOff(Btn, "<Challenge>k__BackingField"), RG.offDefId = FieldOff(Def, "id");
        RG.offRunner = FieldOff(Mgr, "challengeRunner"), RG.offSceneRunner = FieldOff(Mgr, "challengeSceneRunner");
        RG.offRunning1 = FieldOff(Run1, "IsRunning"), RG.offRunning2 = FieldOff(Run2, "IsRunning");
        RG.mSelectPack = FindMethod(Holo, "SelectPack", 1), RG.mGoHome = FindMethod(Holo, "GoHome", 0);
        RG.mClick = FindMethod(Btn, "DoPreClick", 0), RG.mIpsc = FindMethod(Sel, "SetIpsecMode", 1);
        RG.challengeOk = RG.offSel && RG.offState && RG.offMgr && RG.offPack && RG.offPackList && RG.offFirst && RG.offChallenge && RG.offIpsc && RG.offBtnPack &&
                         RG.offBtnChallenge && RG.offDefId && RG.offRunner && RG.offSceneRunner && RG.offRunning1 && RG.offRunning2 && RG.mSelectPack &&
                         RG.mGoHome && RG.mClick && RG.mIpsc;
        if (RG.challengeOk) RG.holoType = TypeObj(Holo), RG.packBtnType = TypeObj(PackBtn), RG.btnType = TypeObj(Btn);
    }
    Il2CppClass *Cert = FindClass(L, "CertificationCategoryPanel"), *Cat = FindClass(L, "CertificationCategoryPanelCategory"), *Sl = FindClass("", "SL_Manager"),
                *So = FindClass("Footlong", "LessonSO"), *Be = FindClass("UnityEngine", "Behaviour");
    if (Cert && Cat && Sl && So && Be) {
        RG.offLesson = FieldOff(Cert, "_currentLesson"), RG.offSlMgr = FieldOff(Cert, "_manager"), RG.offDefs = FieldOff(Sl, "lessonDefinitions");
        RG.offLessons = FieldOff(So, "Lessons"), RG.offCatActive = FieldOff(Cat, "_active");
        FieldInfo* lf = il2cpp_class_get_field_from_name(Cert, "_currentLesson");  // LessonDefinition is a class inside LessonSO
        Il2CppClass* Lesson = lf ? il2cpp_class_from_type(il2cpp_field_get_type(lf)) : nullptr;
        RG.offLessonId = Lesson ? FieldOff(Lesson, "id") : 0;
        RG.mLoadLesson = FindMethod(Cert, "LoadLesson", 1), RG.mCatActive = FindMethod(Cat, "set_Active", 1), RG.mVisible = FindMethod(Be, "get_isActiveAndEnabled", 0);
        RG.certOk = RG.offLesson && RG.offSlMgr && RG.offDefs && RG.offLessons && RG.offCatActive && RG.offLessonId && RG.mLoadLesson && RG.mCatActive &&
                    RG.mVisible && H.mGetComponentsInternal && H.mCompGameObject;
        if (RG.certOk) RG.certType = TypeObj(Cert), RG.catType = TypeObj(Cat);
    }
    LOG("menus support: the challenge ranges' panel %s, the certification range's panel %s", RG.challengeOk ? "available" : "missing", RG.certOk ? "available" : "missing");
}

// The term a LocalizedString starts with: the same in every language
static std::string TermAt(Il2CppObject* o, size_t off) {
    char b[160] = "";
    if (o && off) Utf16ToUtf8(*(Il2CppString**)((char*)o + off), b, sizeof b);
    return b;
}
static Il2CppObject* SelPanel() { return UAlive(g_rg.holo) ? MRef(g_rg.holo, RG.offSel) : nullptr; }
static std::vector<Il2CppObject*> Categories() {
    std::vector<Il2CppObject*> v;
    Il2CppObject* go = UAlive(g_rg.cert) ? CallObj0(H.mCompGameObject, g_rg.cert) : nullptr;
    void* arr = go ? GetComponentsDeep(go, RG.catType) : nullptr;
    for (uint32_t i = 0, n = arr ? il2cpp_array_length(arr) : 0; i < n && v.size() < 64; i++)
        if (Il2CppObject* c = (Il2CppObject*)ArrayAt(arr, i))
            if (UAlive(c)) v.push_back(c);
    return v;
}
static bool ChallengeRunning() {
    Il2CppObject* m = UAlive(g_rg.holo) ? MRef(g_rg.holo, RG.offMgr) : nullptr;
    Il2CppObject *a = m ? MRef(m, RG.offRunner) : nullptr, *b = m ? MRef(m, RG.offSceneRunner) : nullptr;
    return (a && *(bool*)((char*)a + RG.offRunning1)) || (b && *(bool*)((char*)b + RG.offRunning2));
}

static RangeSnap ReadRange() {
    RangeSnap s;
    if (Il2CppObject* sel = SelPanel()) {
        s.place = 1;
        s.state = *(int32_t*)((char*)(Il2CppObject*)g_rg.holo + RG.offState);
        if (s.state == 1) {  // among the packs nothing else shows
            s.pack = TermAt(sel, RG.offPack);
            Il2CppObject* def = MRef(sel, RG.offChallenge);
            // a pack just opened still has the last pack's challenge there until its own first one shows
            void* arr = *(void**)((char*)sel + RG.offPackList);
            bool of = false;
            for (uint32_t i = 0, n = arr && def ? il2cpp_array_length(arr) : 0; i < n && !of; i++) of = ArrayAt(arr, i) == def;
            if (of) s.challenge = TermAt(def, RG.offDefId);
            s.ipsc = *(int32_t*)((char*)sel + RG.offIpsc);
        }
    } else if (UAlive(g_rg.cert)) {
        s.place = 2;
        s.lesson = TermAt(MRef(g_rg.cert, RG.offLesson), RG.offLessonId);
        std::vector<Il2CppObject*> c = Categories();
        s.nCats = (uint8_t)c.size();
        for (size_t i = 0; i < c.size(); i++)
            if (*(bool*)((char*)c[i] + RG.offCatActive)) s.cats |= 1ull << i;
    }
    return s;
}
// Is that what the friend sees?
static bool RangeRight(const RangeSnap& s, const RangeSnap& w) {
    if (s.place != w.place) return false;
    if (s.place == 2) return (w.lesson.empty() || s.lesson == w.lesson) && (s.nCats != w.nCats || s.cats == w.cats);
    if (s.state != w.state) return false;
    return s.state != 1 || (s.pack == w.pack && (w.challenge.empty() || (s.challenge == w.challenge && s.ipsc == w.ipsc)));
}

// One step towards the friend's panel, the way their click did it
static void RangeStep(const RangeSnap& s, const RangeSnap& w) {
    double now = NowSec();
    if (w.place == 2) {
        if (!w.lesson.empty() && s.lesson != w.lesson) {
            Il2CppObject* m = MRef(g_rg.cert, RG.offSlMgr);
            Il2CppObject* so = m ? MRef(m, RG.offDefs) : nullptr;
            void* arr = so ? *(void**)((char*)so + RG.offLessons) : nullptr;
            for (uint32_t i = 0, n = arr ? il2cpp_array_length(arr) : 0; i < n; i++) {
                Il2CppObject* l = (Il2CppObject*)ArrayAt(arr, i);
                if (!l || TermAt(l, RG.offLessonId) != w.lesson) continue;
                Invoke1(RG.mLoadLesson, g_rg.cert, l, "showing the friend's lesson");
                break;
            }
        }
        if (s.nCats != w.nCats) return;
        std::vector<Il2CppObject*> c = Categories();
        for (size_t i = 0; i < c.size(); i++) {
            bool v = w.cats >> i & 1;
            // one inside a category that's still folded up can't unfold yet: next time
            if (*(bool*)((char*)c[i] + RG.offCatActive) == v || !CallBool0(RG.mVisible, c[i])) continue;
            Invoke1(RG.mCatActive, c[i], &v, "unfolding the friend's category");
        }
        return;
    }
    if (w.state == 0) {
        if (s.state != 0) Invoke0(RG.mGoHome, g_rg.holo, "back to the challenge packs");
        return;
    }
    if (s.state != 1 || s.pack != w.pack) {
        for (Il2CppObject* b : AllOf(RG.packBtnType, true)) {
            if (TermAt(b, RG.offBtnPack) != w.pack) continue;
            Invoke1(RG.mSelectPack, g_rg.holo, (char*)b + RG.offBtnPack, "opening the friend's challenge pack");
            g_rg.packAt = now, g_rg.sincePack = false;  // its first challenge shows by itself in a moment
            break;
        }
        return;
    }
    if (now - g_rg.packAt < 0.4 || w.challenge.empty()) return;  // the old pack's buttons go at the end of the frame, the new ones find their places
    if (s.challenge != w.challenge) {
        for (Il2CppObject* b : AllOf(RG.btnType, true)) {
            if (TermAt(MRef(b, RG.offBtnChallenge), RG.offDefId) != w.challenge) continue;
            Invoke0(RG.mClick, b, "picking the friend's challenge");  // scrolls there too
            g_rg.sincePack = true;
            break;
        }
        return;
    }
    int32_t mode = w.ipsc;
    if (s.ipsc != mode) Invoke1(RG.mIpsc, SelPanel(), &mode, "setting the friend's IPSC mode");
}

static void SayRange(const char* who, const RangeSnap& was, const RangeSnap& s) {
    if (g_rg.logs++ >= 200) return;
    if (s.place == 2) {
        if (s.lesson != was.lesson) LOG("menus: %s picked the lesson %s", who, s.lesson.c_str());
        else LOG("menus: %s folded or unfolded a category of lessons (%d of %d open)", who, __builtin_popcountll(s.cats), s.nCats);
    } else if (s.state != 1) LOG("menus: %s went back to the challenge packs", who);
    else if (was.state != 1 || s.pack != was.pack) LOG("menus: %s opened the challenge pack %s", who, s.pack.c_str());
    else if (s.challenge != was.challenge) LOG("menus: %s picked the challenge %s", who, s.challenge.c_str());
    else LOG("menus: %s set the IPSC mode %d", who, s.ipsc);
}

static void OnRangeState(const RangeSnap& t, uint32_t ver, bool fromHost) {
    if (ver > g_rg.theirVer) g_rg.theirVer = ver;
    g_rg.theirs = t;
    if (!Menus96() || !g_rg.haveSeen || t.place != g_rg.seen.place || g_remote.sceneHash != g_rg.scene) return;  // another range; ours not up yet: said again in 3 s
    if (ver < g_rg.ver || (ver == g_rg.ver && !fromHost)) return;
    if (ver == g_rg.ver && (ver == g_rg.gaveUpVer || (g_rg.wanting && g_rg.want.eq(t)))) return;
    RangeSnap s = ReadRange();
    if (ver == g_rg.ver && !s.eq(g_rg.seen)) return;  // a click here that RangeFrame hasn't read yet is newer
    g_rg.ver = ver;
    g_rg.dirty = false;  // ours was older
    if (RangeRight(s, t)) {
        g_rg.wanting = false, g_rg.seen = s;
        return;
    }
    SayRange("your friend", s, t);
    g_rg.want = t, g_rg.wanting = true, g_rg.slipped = false;
    g_rg.wantAt = NowSec(), g_rg.triedAt = -1e9, g_rg.rightSince = -1;
    g_rg.seen = s;
}

// The panel of a kind in the scene: one that's switched on first, then one that isn't (MENUFIND_OFF: only those that are)
static Il2CppObject* OnePanel(Il2CppObject* type) {
    static const bool off = TEST_SWITCH("MENUFIND_OFF");
    Il2CppObject* any = nullptr;
    for (Il2CppObject* o : AllOf(type, !off)) {
        if (MenuVisible(o)) return o;
        if (!any) any = o;
    }
    return any;
}
static void FindRange(uint32_t scene) {
    double now = NowSec();
    if (scene != g_rg.scene) {
        g_rg.scene = scene, g_rg.sceneAt = now, g_rg.lookAt = now + 0.6, g_rg.lookGap = 2, g_rg.certNext = false;
        g_rg.holo = nullptr, g_rg.cert = nullptr;
        g_rg.haveSeen = g_rg.wanting = g_rg.dirty = false;
        g_rg.seen = RangeSnap();
        g_rg.ver = 0, g_rg.gaveUpVer = 0;  // nothing chosen here yet: whoever is there already keeps theirs
        g_rg.packAt = g_rg.wantedAt = -1e9, g_rg.sincePack = true;
    }
    if (UAlive(g_rg.holo) || UAlive(g_rg.cert)) return;
    g_rg.haveSeen = false;
    // A search costs 2 to 4 ms: one a frame, and with longer and longer pauses
    if (now < g_rg.lookAt || now - g_rg.sceneAt > 20) return;
    if (g_here.fac || Alive(g_here.board) || InHub()) return;  // they're in none of these
    if (!g_rg.certNext) {
        if (RG.challengeOk) g_rg.holo = OnePanel(RG.holoType);
        g_rg.certNext = RG.certOk && !UAlive(g_rg.holo);
        if (g_rg.certNext && RG.challengeOk) return;
    }
    if (g_rg.certNext) g_rg.cert = OnePanel(RG.certType);
    g_rg.certNext = false;
    g_rg.lookAt = now + g_rg.lookGap, g_rg.lookGap *= 2;
    if (!UAlive(g_rg.holo) && !UAlive(g_rg.cert)) return;
    g_rg.foundAt = now;
    LOG("menus: found this range's panel (%s)", UAlive(g_rg.holo) ? "timed challenges" : "certifications");
}

static void RangeFrame(uint32_t scene) {
    if (!RG.challengeOk && !RG.certOk) return;
    FindRange(scene);
    if (!UAlive(g_rg.holo) && !UAlive(g_rg.cert)) return;
    static double polled = 0;
    double now = NowSec();
    if (now - polled < 0.1) return;
    polled = now;
    if (!MenuVisible(UAlive(g_rg.holo) ? g_rg.holo : g_rg.cert)) {  // switched off: you aren't near it; the friend's comes again once it's on
        g_rg.haveSeen = false, g_rg.foundAt = now, g_rg.wantAt = now;
        return;
    }
    RangeSnap s = ReadRange();
    if (!s.place) return;
    if (!g_rg.haveSeen) g_rg.seen = s, g_rg.haveSeen = g_rg.dirty = true;
    RangeSnap was = g_rg.seen;
    bool changed = !s.eq(was);
    g_rg.seen = s;
    if (changed && s.state == 1 && (was.state != 1 || s.pack != was.pack)) g_rg.packAt = now, g_rg.sincePack = false;
    // the game's own doing: the panel starting up; the first challenge of a pack just opened
    std::string first = s.place == 1 && s.state == 1 ? TermAt(MRef(SelPanel(), RG.offFirst), RG.offDefId) : std::string();
    bool onlyChallenge = s.place == 1 && s.state == 1 && was.state == 1 && s.pack == was.pack && s.challenge != was.challenge && s.ipsc == was.ipsc;
    bool toFirst = onlyChallenge && (s.challenge.empty() || s.challenge == first);
    bool byItself = now - g_rg.foundAt < 1.5 || (toFirst && !g_rg.sincePack && now - g_rg.packAt < 4);
    if (onlyChallenge && !s.challenge.empty()) g_rg.sincePack = true;
    // ...and that once more, late, right after the friend's choice was set here
    if (changed && !g_rg.wanting && toFirst && !g_rg.slipped && now - g_rg.wantedAt < 4 && !RangeRight(s, g_rg.want)) {
        g_rg.slipped = g_rg.wanting = byItself = true;
        g_rg.wantAt = now, g_rg.rightSince = -1;
    }
    if (g_rg.wanting) {
        if (changed && !byItself && !toFirst && !RangeRight(s, g_rg.want)) {
            g_rg.wanting = false;  // you clicked something else meanwhile: that's the newest
        } else {
            if (ChallengeRunning()) { g_rg.wantAt = now; return; }  // never under a challenge you're in
            if (RangeRight(s, g_rg.want)) {
                if (g_rg.rightSince < 0) g_rg.rightSince = now;
                if (now - g_rg.rightSince > 0.5) g_rg.wanting = false, g_rg.wantedAt = now;
                return;
            }
            g_rg.rightSince = -1;
            if (now - g_rg.wantAt > 6) {
                g_rg.wanting = false, g_rg.gaveUpVer = g_rg.ver;
                LOG("menus: this range's panel can't show all your friend's does (%s%s)", g_rg.want.lesson.c_str(), g_rg.want.challenge.c_str());
                return;
            }
            if (now - g_rg.triedAt < 0.3) return;
            g_rg.triedAt = now;
            RangeStep(s, g_rg.want);
            g_rg.seen = ReadRange();  // that was us
            return;
        }
    }
    if (!changed || byItself) return;
    g_rg.ver = (g_rg.ver > g_rg.theirVer ? g_rg.ver : g_rg.theirVer) + 1;
    g_rg.dirty = true;
    SayRange("you", was, s);
}

// ==== once a frame (h3coop.cpp: after Receive, before SyncFrame) ====

// [V, the Hub's scene] The Hub has four SandboxPanels
static bool LeftOverPanel(Il2CppObject* sb) {
    static const bool off = TEST_SWITCH("MENUOLD_OFF");
    if (off || !MN.mTreeOn || !H.mGetParent) return false;
    Il2CppObject *go = CallObj0(H.mCompGameObject, sb), *tr = UAlive(go) ? CallObj0(H.mCompTransform, sb) : nullptr;
    Il2CppObject *up = UAlive(tr) ? CallObj0(H.mGetParent, tr) : nullptr, *upGo = UAlive(up) ? CallObj0(H.mCompGameObject, up) : nullptr;
    return UAlive(upGo) && !CallBool0(MN.mTreeOn, upGo);
}

// true: half of a search is done, the rest comes in the next frame
static bool FindPanels(uint32_t scene) {
    double now = NowSec();
    if (scene != g_mn.scene) {
        g_mn.scene = scene, g_mn.sceneAt = now, g_mn.lookedAt = -1e9;
        g_mn.panel = nullptr, g_mn.sandbox = nullptr, g_mn.challenges = nullptr, g_mn.loggedFound = false;
        g_mn.dayPending = g_mn.mainPend = g_mn.sbPend[0] = g_mn.sbPend[1] = g_mn.lacks = g_mn.halfWay = false, g_mn.found = 0, g_mn.openedAt = -1e9;
        for (int i = 0; i < 2; i++) g_mn.blanked[i] = false, g_mn.before[i] = nullptr;
        g_mn.ver = g_mn.sbVer[0] = g_mn.sbVer[1] = 0;  // nothing chosen here yet: whoever is at the menus already keeps theirs
        g_mn.classState = -1, g_mn.picked = false, g_mn.forced = nullptr, g_mn.haveSeen = false;
    }
    static const bool asBefore = TEST_SWITCH("MENUFIND_OFF");
    // Each is looked for until it's found: every 2 s at first, every 15 s after 20 s, for 3 minutes
    double age = now - g_mn.sceneAt;
    bool needSb = MN.sandboxOk && (!UAlive(g_mn.sandbox) || (MN.offSbMode && Menus96() && !UAlive(g_mn.challenges)));
    if (asBefore) {
        if (UAlive(g_mn.panel) || age > 20 || now - g_mn.lookedAt < 2) return false;
    } else {
        if (UAlive(g_mn.panel) && !needSb) { g_mn.lacks = g_mn.halfWay = false; return false; }
        if (!g_mn.halfWay && (age > 180 || now - g_mn.lookedAt < (age < 20 ? 2 : 15))) return false;
    }
    if (!InHub()) return false;  // the menus are only there; looking for them in a level costs time
    g_mn.lookedAt = now;
    if (!asBefore) {
        // a search costs 2 to 4 ms: the main menu in one frame, the terminals in the next
        bool hadMain = !g_mn.halfWay && UAlive(g_mn.panel);
        if (!g_mn.halfWay && !hadMain) {
            g_mn.panel = OnePanel(MN.panelType);
            g_mn.halfWay = needSb;
            if (needSb) return true;
        }
        g_mn.halfWay = false;
        if (needSb)
            for (Il2CppObject* sb : AllOf(MN.sandboxType, true)) {
                bool ch = MN.offSbMode && RefText((char*)sb + MN.offSbMode).find("Challenges") != std::string::npos;
                if (ch && !Menus96()) continue;
                if (LeftOverPanel(sb)) {
                    if (!g_mn.oldTold) g_mn.oldTold = true, LOG("menus: a left-over %s panel that's never switched on: not the terminal (96)", ch ? "challenges" : "sandboxes");
                    continue;
                }
                Pin& slot = ch ? g_mn.challenges : g_mn.sandbox;
                if (!UAlive(slot) || (!MenuVisible(slot) && MenuVisible(sb))) {
                    slot = sb;
                    std::string page = AssetId(MRef(sb, MN.offSbScene));
                    if (g_mn.haveSeen) (ch ? g_mn.seen.challenges : g_mn.seen.sandbox) = page;  // how it was found is no click of yours
                }
            }
        if (!hadMain && UAlive(g_mn.panel) && g_mn.haveSeen) {  // found later than a terminal: no news to tell
            MenuSnap s = ReadMenus();
            CopyShared(g_mn.seen, s);
            g_mn.seen.repopC = s.repopC, g_mn.seen.weatherC = s.weatherC, g_mn.seen.repopF = s.repopF, g_mn.seen.weatherF = s.weatherF;
        }
        int found = (UAlive(g_mn.panel) ? 1 : 0) | (UAlive(g_mn.sandbox) ? 2 : 0) | (UAlive(g_mn.challenges) ? 4 : 0);
        if (found != g_mn.found) {
            g_mn.found = found, g_mn.dirty = true;
            auto say = [](Il2CppObject* o) { return !UAlive(o) ? "not found" : MenuVisible(o) ? "found" : "found, switched off now"; };
            LOG("menus: the Hub's menus: main menu %s, sandboxes %s, challenges %s", say(g_mn.panel), say(g_mn.sandbox), say(g_mn.challenges));
        }
        g_mn.lacks = age > 20 && UAlive(g_mn.panel) && MN.sandboxOk && (!UAlive(g_mn.sandbox) || (MN.offSbMode && Menus96() && !UAlive(g_mn.challenges)));
        return false;
    }
    std::vector<Il2CppObject*> ps = AllOf(MN.panelType);
    std::vector<Il2CppObject*> ss = MN.sandboxOk ? AllOf(MN.sandboxType) : std::vector<Il2CppObject*>();
    if (!ps.empty()) g_mn.panel = ps[0];
    // Two terminals are SandboxPanels: the sandboxes' and the challenges'
    for (Il2CppObject* sb : ss) {
        bool ch = MN.offSbMode && RefText((char*)sb + MN.offSbMode).find("Challenges") != std::string::npos;
        if (!ch) g_mn.sandbox = sb;
        else if (Menus96()) g_mn.challenges = sb;
    }
    if ((!ps.empty() || !ss.empty()) && !g_mn.loggedFound) {
        g_mn.loggedFound = true;
        LOG("menus: found the Hub's menus (main menu %d, sandbox %d, challenges %d)", (int)ps.size(), (int)UAlive(g_mn.sandbox), (int)UAlive(g_mn.challenges));
    }
    return false;
}

// The Hub's menus; false: not at them
static bool HubFrame(uint32_t scene, MenuSnap* out) {
    if (!MN.ok) return false;
    if (FindPanels(scene)) return false;
    if (!UAlive(g_mn.panel) && !UAlive(g_mn.sandbox) && !UAlive(g_mn.challenges)) return false;
    if (MenuVisible(g_mn.panel)) ClassFrame(g_mn.panel), DayFrame(g_mn.panel);
    double now = NowSec();
    if (now - g_mn.polledAt < 0.1) return false;
    g_mn.polledAt = now;
    // what the friend picked while a panel was switched off here: it's on now
    if (g_mn.mainPend && MenuVisible(g_mn.panel)) {
        MenuSnap w = g_mn.want;
        ApplyShared(w);
        CopyShared(g_mn.seen, ReadMenus());
    }
    for (int i = 0; i < 2; i++) {
        Il2CppObject* term = i ? g_mn.challenges : g_mn.sandbox;
        if (!g_mn.sbPend[i] || !MenuVisible(term)) continue;
        g_mn.sbPend[i] = false;
        MenuSnap n = ReadMenus();
        ApplyTerminal(term, i ? n.challenges : n.sandbox, g_mn.sbWant[i], i ? "challenge range" : "sandbox");
        n = ReadMenus();
        (i ? g_mn.seen.challenges : g_mn.seen.sandbox) = i ? n.challenges : n.sandbox;
    }
    MenuSnap s = ReadMenus();
    // a screen opened for the first time loads what this game remembers a moment later
    static const bool prefs = !TEST_SWITCH("MENUPREFS_OFF");
    if (prefs && g_mn.haveSeen && now - g_mn.openedAt < 0.6 && !g_mn.mainPend && MenuVisible(g_mn.panel) && !s.sharedEq(g_mn.seen)) {
        double at = g_mn.openedAt;
        MenuSnap w = g_mn.want;
        ApplyShared(w);
        g_mn.openedAt = at;  // not for ever
        s = ReadMenus();
        CopyShared(g_mn.seen, s);
        if (LogMore(g_mn.logs, 40)) LOG("menus: what your game remembered came in after your friend's choice: theirs stays");
    }
    if (!g_mn.haveSeen) {
        g_mn.seen = s, g_mn.haveSeen = true;
        g_mn.sentAt = -1e9;  // say how it stands
    }
    const uint32_t with = GroupSession() ? GroupSession() + SessionsHere() : 0;
    bool newPeer = with != g_mn.peerSession || MsgEpochs() != g_mn.msgEpoch;
    g_mn.peerSession = with, g_mn.msgEpoch = MsgEpochs();
    EachFriend([&] {
        if (g_mn.theirGame[g_who] != E.peerSession || (newPeer && FriendsIn() < 2)) g_mn.haveTheirs[g_who] = false;
        g_mn.theirGame[g_who] = E.peerSession;
    });
    const MenuSnap& hosts = g_mn.theirs[SlotOf(0)];
    // 95: the joiner's weather and repopulation are the host's
    if (!IsHost() && g_mn.haveHost && MenuSwitch("MENUS_HOSTOPTS_OFF") && !s.hostEq(hosts) && MenuVisible(g_mn.panel)) {
        if (!s.hostEq(g_mn.seen) && LogMore(g_mn.logs, 40)) LOG("menus: the host decides the weather and repopulation: put back");
        ApplyHostOptions(g_mn.panel, hosts);
        MenuSnap a = ReadMenus();
        s.repopC = a.repopC, s.weatherC = a.weatherC, s.repopF = a.repopF, s.weatherF = a.weatherF;
    }
    bool shared = !s.sharedEq(g_mn.seen), host = !s.hostEq(g_mn.seen), own = !s.ownEq(g_mn.seen);
    if (shared) {
        g_mn.ver = (g_mn.ver > g_mn.theirVer ? g_mn.ver : g_mn.theirVer) + 1;
        if (LogMore(g_mn.logs, 40)) LOG("menus: you changed a menu (the main menu shows %s): told your friend", StateName(s.state));
    }
    for (int i = 0; i < 2; i++) {
        const std::string &is = i ? s.challenges : s.sandbox, &was = i ? g_mn.seen.challenges : g_mn.seen.sandbox;
        if (is == was) continue;
        g_mn.sbVer[i] = (g_mn.sbVer[i] > g_mn.theirSbVer[i] ? g_mn.sbVer[i] : g_mn.theirSbVer[i]) + 1;
        g_mn.dirty = true;
        const char* what = i ? "challenge range" : "sandbox";
        if (is.empty()) LOG("menus: you went back to the %s list: the lever goes in; told your friend", what);
        else LOG("menus: you picked the %s %s: the lever is out; told your friend", what, is.c_str());
    }
    g_mn.seen = s;
    g_mn.dirty |= shared || host || own || newPeer;
    *out = s;
    return true;
}

static void MenusFrame(uint32_t scene, Il2CppObject* player) {
    (void)player;
    if (!MN.tried) ResolveMenus();
    if (!MenusOn()) return;
    RangeFrame(scene);
    MenuSnap s;
    bool hub = HubFrame(scene, &s);
    if (!hub && !g_rg.haveSeen) return;
    double now = NowSec();
    if (!GroupSession() || now - g_mn.sentAt < 0.2) return;  // at most 5 a second
    bool dirty = (hub && g_mn.dirty) || g_rg.dirty;
    // and every 3 s: a friend arriving finds it as it is
    if (dirty || now - g_mn.sentAt > 3.0) SendMenus(s, hub), g_mn.dirty = g_rg.dirty = false;
}
