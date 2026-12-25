// Fourth scenario of net_test ("vendo"): both players at one vending machine
static FClass kVendoC{"Vendo"}, kOs{"VendOS"}, kApp{"App"}, kAppState{"AppState"}, kArmory{"ArmoryAppState"}, kVault{"VaultAppState"}, kDir{"Directory"}, kFolder{"ItemSpawnerFolder"}, kSpawnerDef{"ItemSpawnerDef"};
static FClass kConfigC{"ConfiguR"};  // the settings: each player's own
static FObj *g_os, *g_apps[5], *g_rootDir, *g_kidDir, *g_gunDef;
// 93: WienRpedia's page, and two buttons on the screen
static FClass kWikiC{"WikiAppState"}, kSelC{"Selectable"};
static FObj* g_btn[2];
static int g_pressShown[2] = {0, 0};
// vview: UpgradR, two categories, the spawn pop-up on a GameObject of its own, the item page, the Recyclr's part with its slider
static FClass kUpgradrC{"UpgradR"}, kCatC{"UpgradableCategory"}, kSpawnModalC{"SpawnModal"}, kPageC{"ItemItemSpawnerPage"}, kExtractC{"ResourceExtractionSection"}, kSliderC{"Slider"};
static FObj *g_upgradr, *g_cats[2], *g_spawnModal, *g_page, *g_slider, *g_smSpawner;
static int g_catLoads = 0;
// FivR: its counter (0x20 how many, 0x28 the text, 0x30 the app)
static FClass kFiveC{"HighFiveCounter"};
static FObj* g_five; static int g_fiveTexts = 0;
// And the item spawner itself (0x20 its filter)
static FClass kRowC{"ItemSpawnerItem"}, kSpawnerAppC{"ItemSpawner"};
static FObj *g_rowBtn[2], *g_spawnerApp;
static int g_rowShown[2] = {0, 0}, g_filterSets = 0;
static FClass kScrollC{"ScrollRect"}, kLoopC{"LoopScrollRect"};
// a list: 0x20, 0x24 where it's scrolled to; 0x28, 0x29 which of them it can; 0x2a a finger drags it; 0x2c, 0x30 its speed
static int g_puts = 0;
// The Hub's vendo has a sensor that switches its screen on within 10 m of this game's player
static FClass kSensorC{"UIProximitySensor"};
static FObj *g_sensor, *g_evOn, *g_evOff;
static bool g_menuOn = false, g_looking = true;
static int g_menuSwitched = 0;
static void SensorState(FObj* s, bool on, FObj* ev) { FLD(s, 0x20, bool) = on; if (ev) { g_menuOn = ev == g_evOn; g_menuSwitched++; } }
static void SensorCheck(FObj* s = g_sensor) {  // UIProximitySensor.RunProximityLogic, the view angle as "looked at or not"
    Vec3 p = s->go->pos, h = g_myHeadPos; bool near = FLD(s, 0x20, bool);
    float d = (p.x - h.x) * (p.x - h.x) + (p.y - h.y) * (p.y - h.y) + (p.z - h.z) * (p.z - h.z);
    if (d > FLD(s, 0x3c, float) || (FLD(s, 0x40, bool) && !g_looking)) { if (near) SensorState(s, false, FLD(s, 0x30, FObj*)); }
    else if (!near && d <= FLD(s, 0x38, float)) SensorState(s, true, FLD(s, 0x28, FObj*));
}
static int g_navs = 0;
static bool g_shelvesReady = true;
static void Go(FObj* app, FObj* state) {
    FObj* s = New(&kAppState); FLD(s, 0x20, FObj*) = app; FLD(s, 0x28, FObj*) = state; FLD(g_os, 0x28, FObj*) = s; g_navs++;
}
static bool VendoInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** out) {
    *out = nullptr;
    if (!m) return false;
    if (m == VD.mNavigate) { Go((FObj*)a[0], (FObj*)a[1]); return true; }
    if (m == VD.mArCtor) { FLD((FObj*)self, 0x20, FObj*) = (FObj*)a[0]; FLD((FObj*)self, 0x28, FObj*) = (FObj*)a[1]; return true; }
    if (m == VD.mVaCtor) { FLD((FObj*)self, 0x20, int) = *(int*)a[0]; FLD((FObj*)self, 0x28, void*) = a[1]; return true; }
    if (m == VD.mScrStop[0] || m == VD.mScrStop[1]) { FLD((FObj*)self, 0x2c, float) = FLD((FObj*)self, 0x30, float) = 0; return true; }
    if (m == VD.mSetState) { SensorState((FObj*)self, *(bool*)a[0], (FObj*)a[1]); return true; }
    if (m == VD.mRunSensor) { SensorCheck((FObj*)self); return true; }
    if (m == VD.mRoot) { *out = (Il2CppObject*)g_rootDir; return true; }
    if (!VD.texts.empty() && m == VD.texts[0].ctor) { FLD((FObj*)self, 0x20, void*) = a[0]; return true; }
    if (m == VD.mTransition) { FLD((FObj*)self, 0x24, int) = *(int*)a[0]; for (int i = 0; i < 2; i++) if (self == g_btn[i] && *(int*)a[0] == 2) g_pressShown[i]++; for (int i = 0; i < 2; i++) if (self == g_rowBtn[i] && *(int*)a[0] == 2) g_rowShown[i]++; return true; }
    if (m == VD.mSetFilter) { FLD((FObj*)self, 0x20, int) = *(int*)a[0] ? *(int*)a[0] : 1023; g_filterSets++; return true; }
    if (m == VD.mFiveText) { g_fiveTexts++; return true; }
    if (m == VD.mLoadCat) { FLD((FObj*)self, 0x20, FObj*) = (FObj*)a[0]; g_catLoads++; return true; }
    if (m == VD.mSmSet) { FLD((FObj*)self, 0x20, FObj*) = (FObj*)a[0]; g_smSpawner = (FObj*)a[1]; FLD((FObj*)self, 0x28, int) = *(int*)a[2]; ((FObj*)self)->go->active = true; return true; }
    if (m == VD.mSmCancel) { ((FObj*)self)->go->active = false; return true; }
    if (m == VD.mSliderSet) { float x = *(float*)a[0]; FLD((FObj*)self, 0x20, float) = x < 0 ? 0 : x > 100 ? 100 : x; return true; }
    if (m == VD.mEvaluate) { FLD((FObj*)self, 0x24, int) = FLD((FObj*)self, 0x20, bool) ? 2 : 0; return true; }
    return false;
}
static FObj* ArmoryPage(FObj* dir, FObj* item) { FObj* s = New(&kArmory); FLD(s, 0x20, FObj*) = dir; FLD(s, 0x28, FObj*) = item; return s; }

// 126: what a vendo spawns, in a sandbox (no Hub here)
static FClass kVenSpawner{"ItemItemSpawner"}, kNoHub{"HubManager"};
static FObj *g_venSpawner, *g_spawnedGun, *g_spawnedFar;
static void* VendoFind(Il2CppObject* t, int a, int b, const MethodInfo* m) {
    if (t == (Il2CppObject*)&kVenSpawner) return MkArray({g_venSpawner});
    if (t == (Il2CppObject*)&kNoHub) return getenv("VENDO_HUB") ? MkArray({g_venSpawner}) : MkArray({});  // the Hub: checks 2110 to 2114
    return f_findByType(t, a, b, m);
}
static int Vendos(bool host, double secs) {
    if (getenv("VENDO_LATE")) {
        static const Il2CppAssembly* asms[1] = {nullptr};
        il2cpp_domain_get = []() -> Il2CppDomain* { return nullptr; };
        il2cpp_domain_get_assemblies = [](Il2CppDomain*, size_t* n) -> const Il2CppAssembly** { *n = 1; return asms; };
        il2cpp_assembly_get_image = [](const Il2CppAssembly*) -> const Il2CppImage* { return nullptr; };
        il2cpp_class_from_name = [](const Il2CppImage*, const char*, const char* n) { return !strcmp(n, "HubManager") ? (Il2CppClass*)&kNoHub : (Il2CppClass*)nullptr; };
        il2cpp_class_get_type = [](Il2CppClass* k) { return (const Il2CppType*)k; };
        il2cpp_type_get_object = [](const Il2CppType* t) { return (Il2CppObject*)t; };
        NA.offInStorage = 0x70; S.lootOk = true;  // as in level.inc: what lies free is known
        H.mFindByType = MI(VendoFind); IT.spawnerType = (Il2CppObject*)&kVenSpawner;
        g_venSpawner = New(&kVenSpawner); g_venSpawner->go = New(&kGO); g_venSpawner->go->pos = {60, 1, 60};
    }
    VD.tried = VD.ok = VD.timersOk = VD.armoryOk = VD.vaultOk = true; VD.type = (Il2CppObject*)&kVendoC;
    VD.Armory = (Il2CppClass*)&kArmory; VD.Vault = (Il2CppClass*)&kVault;
    VD.offOs = 0x20; VD.offTray = 0x28; VD.offChute = 0x30; VD.offApps = 0x20; VD.offState = 0x28; VD.offReady = 0x30; VD.offHome = 0x38;
    VD.offStApp = 0x20; VD.offStState = 0x28; VD.offAppName = 0x20; VD.offArDir = 0x20; VD.offArItem = 0x28; VD.offVaType = 0x20; VD.offVaName = 0x28;
    VD.offProvider = 0x28; VD.offDirFolder = 0x20; VD.offDirKids = 0x28; VD.offDirItems = 0x30; VD.offDefName = 0x20;
    VD.mNavigate = MI(90); VD.mArCtor = MI(91); VD.mVaCtor = MI(92); VD.mRoot = MI(93);
    VD.mTime = VD.mUnscaled = MI(+[](const MethodInfo*) { return (float)NowSec(); });
    VD.scrollOk = !getenv("SCROLL_OFF"); VD.scrollType[0] = (Il2CppObject*)&kScrollC; VD.scrollType[1] = (Il2CppObject*)&kLoopC;
    VD.oneScrolls = !getenv("SCROLLLOCK_OFF");
    VD.mActive = MI(+[](Il2CppObject* o, const MethodInfo*) { return ((FObj*)o)->active; });
    for (int k = 0; k < 2; k++) {
        VD.mAxGet[k][0] = MI(+[](Il2CppObject* o, const MethodInfo*) { return FLD((FObj*)o, 0x20, float); });
        VD.mAxGet[k][1] = MI(+[](Il2CppObject* o, const MethodInfo*) { return FLD((FObj*)o, 0x24, float); });
        VD.mAxSet[k][0] = MI(+[](Il2CppObject* o, float p, const MethodInfo*) { FLD((FObj*)o, 0x20, float) = p; g_puts++; });
        VD.mAxSet[k][1] = MI(+[](Il2CppObject* o, float p, const MethodInfo*) { FLD((FObj*)o, 0x24, float) = p; g_puts++; });
        VD.mNeeded[k][0] = VD.mNeeded[k][1] = MI(+[](Il2CppObject*, const MethodInfo*) { return true; });
        VD.offAxOn[k][0] = 0x28; VD.offAxOn[k][1] = 0x29; VD.offDrag[k] = 0x2a; VD.offVel[k] = 0x2c; VD.mScrStop[k] = MI(94);
    }
    g_myHeadPos = {5, 1, 4};
    VD.textOk = !getenv("APPPAGES_OFF") && !getenv("VBUTTONS_OFF");
    VD.texts.push_back({(Il2CppClass*)&kWikiC, Fnv("WikiAppState"), 0x20, MI(97)});
    VD.buttonsOk = !getenv("VBUTTONS_OFF"); VD.selType = (Il2CppObject*)&kSelC; VD.offDown = 0x20; VD.offInside = 0x21;
    VD.mTransition = MI(98); VD.mEvaluate = MI(99);
    {  // vview
        VD.viewsOk = !getenv("VVIEW_OFF");
        VD.viewOk[VV_CAT] = VD.viewOk[VV_SPAWN] = VD.viewOk[VV_SLIDER] = VD.viewsOk;
        VD.viewType[VV_CAT] = (Il2CppObject*)&kUpgradrC; VD.viewType[VV_SPAWN] = (Il2CppObject*)&kSpawnModalC; VD.viewType[VV_SLIDER] = (Il2CppObject*)&kExtractC;
        VD.catType = (Il2CppObject*)&kCatC; VD.pageType = (Il2CppObject*)&kPageC;
        VD.offCurCat = 0x20; VD.offCatDef = 0x20; VD.offSmItem = 0x20; VD.offSmCount = 0x28; VD.offPageItem = 0x20; VD.offPageSpawner = 0x28;
        VD.offExtractSlider = 0x20; VD.offSliderValue = 0x20;
        VD.viewOk[VV_FIVE] = VD.viewsOk && !getenv("HIFIVE_OFF"); VD.viewType[VV_FIVE] = (Il2CppObject*)&kFiveC;
        VD.offFives = 0x20; VD.offFiveText = 0x28; VD.offFivr = 0x30; VD.offSlap = 0x40; VD.mFiveText = MI(106);
        VD.mLoadCat = MI(101); VD.mSmSet = MI(102); VD.mSmCancel = MI(103); VD.mSliderSet = MI(104);
        VD.viewOk[VV_FILTER] = VD.viewsOk; VD.viewType[VV_FILTER] = (Il2CppObject*)&kSpawnerAppC; VD.offTypeFilter = 0x20; VD.mSetFilter = MI(105);
    }
    VD.rows.clear();
    if (!getenv("VROWKEY_OFF")) VD.rows.push_back({(Il2CppObject*)&kRowC, 0x20, 1});
    const char* names[5] = {"Home", "ItemSpawner", "Recyclr", "WienRpedia", "ConfiguR"};
    VD.Config = getenv("VCONFIG_OFF") ? nullptr : (Il2CppClass*)&kConfigC;
    for (int i = 0; i < 5; i++) { g_apps[i] = New(i == 4 ? &kConfigC : &kApp, names[i]); FLD(g_apps[i], 0x20, void*) = MkStr(names[i]); }
    g_gunDef = New(&kSpawnerDef, "SpawnerDef"); FLD(g_gunDef, 0x20, void*) = MkStr("Pistol");
    auto dir = [](const char* n, std::vector<FObj*> kids, std::vector<FObj*> items) {
        FObj* d = New(&kDir); FLD(d, 0x20, FObj*) = New(&kFolder, n); FLD(d, 0x28, char*) = MkList(kids); FLD(d, 0x30, char*) = MkList(items); return d; };
    g_kidDir = dir("Folder_Pistols", {}, {g_gunDef}); g_rootDir = dir("Folder_Root", {g_kidDir}, {});
    FObj* provider = New(&kObj, "provider");
    if (host) FLD(g_apps[1], 0x28, FObj*) = provider;  // the friend's lists are only made once the app is open
    g_os = New(&kOs); FLD(g_os, 0x20, char*) = MkList({g_apps[1], g_apps[2], g_apps[3], g_apps[4]}); FLD(g_os, 0x30, bool) = true; FLD(g_os, 0x38, FObj*) = g_apps[0];
    g_vendo = New(&kVendoC); g_vendo->go = New(&kGO); g_vendo->go->pos = {5, 0, 5}; FLD(g_vendo, 0x20, FObj*) = g_os;
    VD.menuOk = !getenv("MENUON_OFF"); VD.sensorType = (Il2CppObject*)&kSensorC; VD.mSetState = MI(95);
    VD.offNearby = 0x20; VD.offEnter = 0x28; VD.offExit = 0x30; VD.offSqrEnter = 0x38; VD.offSqrExit = 0x3c;
    VD.offUseAngle = 0x40; VD.mRunSensor = MI(96); VD.askSensor = VD.menuOk && !getenv("MENUOFF_OFF");
    VD.grabStops = VD.oneScrolls && !getenv("GRABSTOP_OFF");
    g_sensor = New(&kSensorC); g_sensor->go = g_vendo->go; g_vendo->go->comps.push_back(g_sensor); g_evOn = New(&kObj, "on"); g_evOff = New(&kObj, "off");
    FLD(g_sensor, 0x28, FObj*) = g_evOn; FLD(g_sensor, 0x30, FObj*) = g_evOff; FLD(g_sensor, 0x38, float) = 100; FLD(g_sensor, 0x3c, float) = 101;
    // two lists on its screen: the item spawner's, and a saved thing's; both at the top
    FObj* lists[2]; for (int i = 0; i < 2; i++) { lists[i] = New(i ? &kScrollC : &kLoopC); lists[i]->go = g_vendo->go; FLD(lists[i], 0x24, float) = 1; FLD(lists[i], 0x29, bool) = true; g_vendo->go->comps.push_back(lists[i]); }
    for (int i = 0; i < 2; i++) { g_btn[i] = New(&kSelC); g_btn[i]->go = g_vendo->go; g_vendo->go->comps.push_back(g_btn[i]); }
    {  // vview's parts, all on the vendo
        auto comp = [&](FClass* k, FObj* go) { FObj* c = New(k); c->go = go; g_vendo->go->comps.push_back(c); return c; };
        g_upgradr = comp(&kUpgradrC, g_vendo->go);
        g_five = comp(&kFiveC, g_vendo->go); FLD(g_five, 0x28, FObj*) = New(&kObj); FLD(g_five, 0x30, FObj*) = New(&kApp);
        const char* cn[2] = {"Cat_Guns", "Cat_Body"};
        for (int i = 0; i < 2; i++) { g_cats[i] = comp(&kCatC, g_vendo->go); FLD(g_cats[i], 0x20, FObj*) = New(&kObj, cn[i]); }
        FLD(g_upgradr, 0x20, FObj*) = FLD(g_cats[0], 0x20, FObj*);
        FObj* smGo = New(&kGO); smGo->active = false;
        g_spawnModal = comp(&kSpawnModalC, smGo);
        g_page = comp(&kPageC, g_vendo->go); FLD(g_page, 0x20, FObj*) = New(&kObj, "ItemDef_Pistol"); FLD(g_page, 0x28, FObj*) = g_gunDef;
        FObj* ex = comp(&kExtractC, g_vendo->go); g_slider = New(&kSliderC); FLD(g_slider, 0x20, float) = 10; FLD(ex, 0x20, FObj*) = g_slider;
        g_spawnerApp = comp(&kSpawnerAppC, g_vendo->go); FLD(g_spawnerApp, 0x20, int) = 1023;
    }
    {  // rowkey: the host's list shows AK, Glock; the friend's Glock, AK (a pooled list fills its rows in any order)
        const char* rn[2] = {"AK", "Glock"};
        for (int j = 0; j < 2; j++) {
            int i = host ? j : 1 - j;
            FObj* rg = New(&kGO, "ItemRow"); FObj* row = New(&kRowC); row->go = rg; FLD(row, 0x20, void*) = MkStr(rn[i]); rg->comps.push_back(row);
            g_rowBtn[i] = New(&kSelC); g_rowBtn[i]->go = rg; rg->comps.push_back(g_rowBtn[i]); g_vendo->go->kids.push_back(rg);
        }
    }
    auto poke = [&](int i, bool down, bool on) { FLD(g_btn[i], 0x20, bool) = down; FLD(g_btn[i], 0x21, bool) = on; };
    if (host) FLD(lists[1], 0x20, float) = -0.24f;  // what a list that only goes up and down says about sideways: anything
    // A finger on a list (LoopScrollRect.OnBeginDrag, OnDrag, OnEndDrag): it's where the finger is, unless the drag was called off
    auto press = [&](int i) { FLD(lists[i], 0x2a, bool) = true; };
    auto drag = [&](int i, float y) { if (FLD(lists[i], 0x2a, bool)) FLD(lists[i], 0x24, float) = y; };
    auto letGo = [&](int i) { FLD(lists[i], 0x2a, bool) = false; };
    double lift[2] = {0, 0};  // a short swipe: the finger is gone 0.12 s later
    auto scrollTo = [&](int i, float y) { press(i); drag(i, y); lift[i] = NowSec() + 0.12; };
    auto listAt = [&](int i) { return FLD(lists[i], 0x24, float); };
    Go(g_apps[0], nullptr); g_navs = 0;
    auto app = [&]() { return FLD(FLD(g_os, 0x28, FObj*), 0x20, FObj*); };
    auto state = [&]() { return FLD(FLD(g_os, 0x28, FObj*), 0x28, FObj*); };
    auto trayOut = [&]() { return FLD(g_vendo, 0x28, float) > (float)NowSec(); };
    auto chuteOut = [&]() { return FLD(g_vendo, 0x30, float) > (float)NowSec(); };
    int failures = 0;
    auto check = [&](bool ok, const char* what) { printf("  %-70s %s\n", what, ok ? "OK" : "FAIL"); if (!ok) failures++; };
    const bool late = getenv("VENDO_LATE");  // the friend comes 4 s later
    const double behind = host ? 0 : late ? 4.2 : 0.2;
    double start = NowSec(), opened = 0; std::vector<bool> done(160); int navsThen = 0;
    auto at = [&](int i, double t) { if (done[i] || NowSec() - start + behind < t) return false; done[i] = true; return true; };
    float was = 1, jump = 0, low = 9, high = -9;  // list 1 here, frame by frame
    bool scanned = false;
    double sensed = 0; int switched = 0;
    auto go = [&](bool near) { g_myHeadPos = {5, 1, near ? 4.f : 40.f}; };
    if (late && !host) go(false);
    while (NowSec() - start < secs) {
        double t = NowSec() - start + behind;  // the same clock for both
        if (!host && !g_havePeer) g_havePeer = ResolvePeer();
        if (host || late || !((t > 8.1 && t < 8.45) || (t > 14.2 && t < 14.95))) Receive();  // the friend hears it late now and then
        if (g_havePeer) {
            static uint32_t seq = 0; StatePacket sp = {}; memcpy(sp.magic, "H3C1", 4); sp.version = kProtocol; sp.seq = ++seq; sp.sceneHash = 7;
            SendNoLoss(&sp, sizeof(sp));
        }
        SendEvents(false);
        ItemsFrame((Il2CppObject*)g_player, 7, true, 0.011f);
        if (!scanned && t > (host ? 0.3 : behind + 0.8)) { scanned = true; ScanVendos(); }  // the friend's level is up later
        if (!host && app() == g_apps[1] && !opened) opened = t;
        if (!host && opened && t > opened + 0.5) FLD(g_apps[1], 0x28, FObj*) = provider;
        if (app() == g_apps[2]) FLD(g_vendo, 0x30, float) = fmaxf(FLD(g_vendo, 0x30, float), (float)NowSec() + 0.2f);  // the open Recyclr keeps the chute open
        if (NowSec() - sensed > 0.1) { sensed = NowSec(); SensorCheck(); }
        VendoFrame(NowSec(), PeerLive() && E.peerSession);
        MsgPump();
        for (int i = 0; i < 2; i++) if (lift[i] && NowSec() > lift[i]) letGo(i), lift[i] = 0;
        {  // a list let go with some speed slides on (ScrollRect.LateUpdate's inertia), till it's stopped or at an end
            static double lastFrame = NowSec(); double dtf = NowSec() - lastFrame; lastFrame = NowSec();
            for (int i = 0; i < 2; i++) {
                float& vel = FLD(lists[i], 0x30, float);
                if (FLD(lists[i], 0x2a, bool) || vel == 0) continue;
                float y = FLD(lists[i], 0x24, float) + vel * (float)dtf * 0.001f;
                if (y <= 0 || y >= 1) y = y <= 0 ? 0 : 1, vel = 0;
                FLD(lists[i], 0x24, float) = y;
            }
        }
        float y1 = listAt(1); jump = fmaxf(jump, fabsf(y1 - was)); was = y1; low = fminf(low, y1); high = fmaxf(high, y1);
        if (late) {
            if (host) {
                if (at(0, 0.6)) Go(g_apps[1], nullptr);
                if (at(74, 1.5)) FLD(g_spawnerApp, 0x20, int) = 4;  // a filter, before the other one comes
                if (at(1, 1.8)) scrollTo(0, 0.7f), scrollTo(1, 0.35f);
                if (at(2, 2.0)) scrollTo(0, 0.55f);
                if (at(3, 3.0)) FLD(g_vendo, 0x28, float) = (float)NowSec() + 6.0f;  // the tray is out for a while
                if (at(70, 6.4)) poke(0, true, true);
                if (at(71, 6.5)) {  // let go on the button: two things turn up, one at the vendo, one elsewhere (an enemy's, for all we know)
                    poke(0, false, true);
                    g_spawnedGun = MakeItem("Item_FromVendo", {60, 1, 60.5f}, 4); hk_StorableStart((Il2CppObject*)g_spawnedGun, nullptr);
                    g_spawnedFar = MakeItem("Item_FarOff", {90, 1, 60}, 4); hk_StorableStart((Il2CppObject*)g_spawnedFar, nullptr);
                }
                if (getenv("VENDO_HUB")) {
                    static FObj* put = nullptr;
                    if (at(75, 6.5)) { put = MakeItem("Item_InStorage", {60.3f, 1, 60}, 4); FLD(put, 0x70, void*) = put; hk_StorableStart((Il2CppObject*)put, nullptr); }
                    if (at(72, 7.0)) {
                        check(!InSandbox(7) && NetSharedAlready((Il2CppObject*)g_spawnedGun), "2110: in the Hub, in its first 15 s: what came out of the vendo is shared within half a second (126)");
                        check(!NetSharedAlready((Il2CppObject*)g_spawnedFar) && put && !NetSharedAlready((Il2CppObject*)put), "2111: ...what's in the storage, or turned up elsewhere, isn't");
                    }
                    if (at(73, 8.0)) check(!NetSharedAlready((Il2CppObject*)g_spawnedFar) && !NetSharedAlready((Il2CppObject*)put), "2112: ...later neither");
                }
                if (at(72, 7.0)) {
                    check(NetSharedAlready((Il2CppObject*)g_spawnedGun), "1400: spawned at the vendo you pressed: shared within half a second (126)");
                    check(!NetSharedAlready((Il2CppObject*)g_spawnedFar), "1401: ...what turned up elsewhere waits, as before");
                }
                if (at(73, 8.0)) check(NetSharedAlready((Il2CppObject*)g_spawnedFar), "1402: ...and is shared a second after");
            } else {
                if (at(9, 5.75)) { check(g_menuOn, "came late, and still far off: the screen is on, the host is at it (86)"); go(true); }
                if (at(0, 5.9)) FLD(lists[0], 0x24, float) = 1;  // its page is only just being filled: the game begins at the top again
                if (at(1, 7.6)) check(app() == g_apps[1], "came late: the app the host has open (58)");
                if (at(2, 7.6)) check(fabsf(listAt(0) - 0.55f) < 0.001f && fabsf(listAt(1) - 0.35f) < 0.001f, "...its lists where the host's are, exactly");
                if (at(3, 7.6)) check(trayOut(), "...and the tray that's out");
                if (at(74, 8.0)) check(FLD(g_spawnerApp, 0x20, int) == 4, "1820: ...and the filter that was picked before we came");
                if (at(4, 7.15)) check(Count("Item_FromVendo") == 1, "1403: what the host spawned at the vendo is here, 0.65 s after it came out (126)");
                if (at(6, 8.2)) check(Count("Item_FromVendo") == 1, "1404: ...once, a second later too");
            }
        } else if (host) {
            // both drag the same list at once: ours counts
            if (at(20, 8.2)) press(1);
            if (t > 8.2 && t < 9.2) drag(1, 0.2f + 0.6f * (float)(t - 8.2));
            if (at(21, 9.2)) drag(1, 0.8f), letGo(1);
            if (at(22, 9.9)) check(fabsf(listAt(1) - 0.8f) < 0.001f, "both scrolled the same list: ours counts, and stays where we stopped (89)");
            // the friend drags it; we try meanwhile
            if (at(23, 10.4)) press(1), low = high = listAt(1);
            if (t > 10.4 && t < 10.9) drag(1, 0.1f);
            if (at(24, 10.95)) { letGo(1); { static const bool one = getenv("SCROLLFREE_OFF"); printf("  (our finger: %.2f)\n", listAt(1)); check(one ? low > 0.3f && listAt(1) < 0.7f : fabsf(listAt(1) - 0.1f) < 0.02f, "the friend scrolls it too: our own finger moves our list at once (SCROLLFREE_OFF: theirs only) (89)"); } }
            if (at(25, 11.9)) check(fabsf(listAt(1) - 0.3f) < 0.001f, "...and it ends exactly where they stopped");
            // past its end, as far as the game stretches a list; then without a finger (its scrollbar)
            if (at(26, 12.2)) press(1), drag(1, 1.3f);
            if (at(27, 12.7)) letGo(1), FLD(lists[1], 0x24, float) = 1;
            if (at(28, 13.4)) FLD(lists[1], 0x24, float) = 0.5f;
            if (at(40, 17.2)) go(false);
            if (at(41, 17.9)) check(!g_menuOn, "we've both left: the screen is off (86)");
            if (at(42, 18.6)) { check(g_menuOn, "the friend is back at it, we aren't: on here too"); go(true); }
            if (at(43, 19.0)) switched = g_menuSwitched;
            if (at(44, 19.8)) check(g_menuOn && g_menuSwitched == switched, "we came too, and the friend left: it stays on, without a flicker");
            if (at(45, 19.9)) go(false);
            if (at(46, 20.6)) check(!g_menuOn && FLD(g_sensor, 0x3c, float) == 101, "both gone: off, and the sensor is as it was");
            // 91: this time the screen wants to be looked at; the friend stands near without looking
            if (at(47, 20.8)) FLD(g_sensor, 0x40, bool) = true, g_looking = true;
            if (at(48, 21.0)) go(true);
            if (at(49, 21.9)) { check(g_menuOn, "we're at the vendo and look at it: on"); g_looking = false; }
            if (at(50, 23.1)) check(!g_menuOn && FLD(g_sensor, 0x3c, float) == 101 && FLD(g_sensor, 0x40, bool), "we look away, the friend near doesn't look: nobody's at it, off for both (91)");
            // 92: we swipe a list and let it slide; the friend grabs it on the way
            if (at(51, 23.3)) g_looking = true, press(1), drag(1, 0.6f);
            if (t > 23.3 && t < 23.8) drag(1, 0.6f - 0.2f * (float)(t - 23.3));
            if (at(52, 23.8)) { drag(1, 0.5f); letGo(1); FLD(lists[1], 0x30, float) = -100; }  // 0.1 a second
            if (at(53, 25.6)) check(FLD(lists[1], 0x30, float) == 0 && listAt(1) > 0.38f, "our list slid on after our swipe; the friend grabbed it: it stopped here too (92)");
            if (at(54, 26.0)) high = listAt(1);
            if (at(55, 26.3)) check(fabsf(listAt(1) - high) < 0.001f, "...and stays where they let go");
            // 93: the friend's finger slides off a button before letting go (no press), then we press one
            if (at(61, 6.7)) check(g_pressShown[0] == 0 && g_pressShown[1] == 0, "the friend's finger slid off the button: no press shown (93)");
            if (at(62, 7.5)) poke(1, true, true);
            if (at(63, 7.6)) poke(1, false, true);
            if (at(64, 8.15)) check(g_pressShown[0] == 0 && g_pressShown[1] == 0, "...our own press isn't shown back to us, and nothing else (93)");
            if (at(66, 9.4)) check(g_pressShown[1] == 1 && g_pressShown[0] == 0, "the friend pressed a button that closes what it's on: shown pressed here too (93)");
            if (at(65, 16.9)) check(app() == g_apps[3] && state() && state()->k == &kWikiC && ManagedToUtf8(FLD(state(), 0x20, Il2CppString*)) == "Sosig",
                                    "the friend opened a WienRpedia page: the same page here (93)");
            // vview: we pick another UpgradR category; the friend opens the spawn pop-up; we move the Recyclr's slider
            if (at(70, 27.0)) FLD(g_upgradr, 0x20, FObj*) = FLD(g_cats[1], 0x20, FObj*);
            if (at(71, 29.2)) check(g_spawnModal->go->active && FLD(g_spawnModal, 0x20, FObj*) == FLD(g_page, 0x20, FObj*) && FLD(g_spawnModal, 0x28, int) == 8 && g_smSpawner == g_gunDef,
                                    "the friend opened the spawn pop-up for 8: open here, the same item and count (vview)");
            if (at(72, 29.4)) FLD(g_slider, 0x20, float) = 37;
            if (at(73, 31.6)) check(!g_spawnModal->go->active && fabsf(FLD(g_slider, 0x20, float) - 50) < 0.001f && FLD(g_upgradr, 0x20, FObj*) == FLD(g_cats[1], 0x20, FObj*) && g_catLoads == 0,
                                    "...they closed it: closed here; our category stays ours; the slider is where they moved it right after us (vview)");
            // rowkey: we press the AK row's button (first in our list, second in theirs); then they press Glock's
            if (at(74, 26.5)) FLD(g_rowBtn[0], 0x20, bool) = FLD(g_rowBtn[0], 0x21, bool) = true;
            if (at(75, 26.6)) FLD(g_rowBtn[0], 0x20, bool) = false;
            auto quietly = [&](int f) { FLD(g_spawnerApp, 0x20, int) = f; for (auto& v : g_vendos) for (auto& w : v.views) if (w.kind == VV_FILTER) w.val = (uint32_t)f; };  // nobody notices
            static int fine = 0; if (at(120, 9.8)) fine = FLD(g_spawnerApp, 0x20, int), quietly(2);
            if (at(121, 13.9)) { check(g_filterSets > 0 && FLD(g_spawnerApp, 0x20, int) != 2, "1821: the two screens differ, however that came: ours is put right by itself, as whoever turned its page last has it"); quietly(fine); g_filterSets = 0; }
            if (at(76, 28.4)) check(g_rowShown[1] == 1 && g_rowShown[0] == 0, "the friend pressed the Glock row's button: the Glock row is shown pressed here, not the one in its place (rowkey)");
            if (at(77, 30.0)) check(FLD(g_spawnerApp, 0x20, int) == 4 && g_filterSets == 1, "the friend picked a filter in the item spawner: the same filter here, set once (vview)");
            // the friend opens the settings, scrolls and presses in there; we go on, and open the settings ourselves
            static FObj* was = nullptr; static int presses = 0; static float list = 0;
            if (at(96, 30.2)) FLD(g_five, 0x20, int)++;  // a high five of ours; then both at the same moment
            if (at(97, 31.2)) FLD(g_five, 0x20, int)++;
            if (at(98, 32.15)) check(FLD(g_five, 0x20, int) == 3 && g_fiveTexts >= 1, "both gave FivR a high five at the same moment: both count here (93)");
            if (at(90, 32.2)) was = app(), presses = g_pressShown[0], list = listAt(1);
            if (at(91, 33.4)) check(was != g_apps[4] && app() == g_apps[4] && g_pressShown[0] == presses && fabsf(listAt(1) - list) < 0.001f, "the friend went to the settings: open here too, but no press or list of theirs from inside (93)");
            if (at(92, 33.5)) Go(g_apps[2], nullptr);
            if (at(89, 33.8)) FLD(g_upgradr, 0x20, FObj*) = FLD(g_cats[0], 0x20, FObj*);
            if (at(93, 35.2)) check(app() == g_apps[2], "...we left them for the Recyclr: it stays open");
            if (at(94, 35.3)) Go(g_apps[4], nullptr);
            if (at(99, 35.45)) { FObj* s = New(&kWikiC); FLD(s, 0x20, void*) = MkStr("Audio"); Go(g_apps[4], s); }  // a part of the settings
            if (at(95, 36.6)) check(app() == g_apps[3], "we're in the settings, the friend went on to another app: open here too (93)");
            if (at(29, 14.25)) scrollTo(1, 0.6f), high = -9;
            if (at(30, 15.8)) check(high > 0.7f && fabsf(listAt(1) - (getenv("SCROLLFREE_OFF") ? 0.6f : 0.9f)) < 0.001f, "crossed on the way: both are where the last finger left it (one at a time: where the host stopped) (89)");
        } else {
            if (at(96, 30.8)) check(FLD(g_five, 0x20, int) == 1 && g_fiveTexts == 1, "the host gave FivR a high five: counted here too, once (93)");
            if (at(97, 31.2)) FLD(g_five, 0x20, int)++;
            if (at(98, 32.15)) check(FLD(g_five, 0x20, int) == 3, "...both at the same moment: both count");
            if (at(90, 32.4)) Go(g_apps[4], nullptr);
            if (at(91, 32.7)) { poke(0, true, true); scrollTo(1, listAt(1) > 0.5f ? 0.1f : 0.9f); }
            if (at(92, 32.8)) poke(0, false, true);
            if (at(93, 34.2)) check(app() == g_apps[2], "in the settings: the host went to the Recyclr: open here too (93)");
            if (at(94, 35.0)) check(app() == g_apps[2] && FLD(g_upgradr, 0x20, FObj*) == FLD(g_cats[0], 0x20, FObj*), "...and what changed on it");
            if (at(95, 35.9)) { check(app() == g_apps[4] && state() == nullptr, "the host opened the settings and a part of them: the settings open here, not that part (93)"); Go(g_apps[3], nullptr); }
            if (at(20, 8.2)) low = 9;
            if (at(21, 8.3)) press(1), high = -9;  // we haven't heard yet that the host began
            if (t > 8.3 && t < 8.8) drag(1, 0.95f);
            if (at(22, 8.8)) letGo(1);
            if (at(23, 8.9)) jump = 0;
            if (at(33, 8.85)) check(high > 0.94f && (listAt(1) < 0.7f || !getenv("SCROLLFREE_OFF")), "we began just after the host, without knowing: ours stops counting as soon as it is off (89)");
            if (at(24, 9.3)) check(jump < 0.06f && listAt(1) > 0.6f, "the host's scrolling is smooth here: no jumps (58)");
            if (at(25, 9.9)) check(fabsf(listAt(1) - 0.8f) < 0.001f, "both scrolled the same list: the host's counts, exactly (89)");
            if (at(26, 10.1)) press(1);
            if (t > 10.1 && t < 11.1) drag(1, 0.8f - 0.5f * (float)(t - 10.1));
            if (at(27, 11.1)) drag(1, 0.3f), letGo(1), low = 9;
            if (at(28, 11.9)) check(fabsf(listAt(1) - 0.3f) < 0.001f && low > 0.299f, "the host tried to scroll the list we had: it stayed ours");
            if (at(29, 12.2)) high = -9;
            if (at(30, 13.2)) check(high <= 1.f && fabsf(listAt(1) - 1) < 0.001f, "the host pulled it past its end: ours stays at the end (58)");
            if (at(31, 14.1)) check(fabsf(listAt(1) - 0.5f) < 0.001f, "the host used the scrollbar: ours follows");
            if (at(34, 14.65)) press(1);  // the host scrolled once more and is done; we haven't heard
            if (t > 14.65 && t < 15.1) drag(1, 0.9f);
            if (at(35, 15.1)) letGo(1);
            if (at(36, 15.8)) check(fabsf(listAt(1) - (getenv("SCROLLFREE_OFF") ? 0.6f : 0.9f)) < 0.001f, "crossed on the way: the same place as in the host's game");
            if (at(40, 16.0)) go(false), switched = g_menuSwitched;
            if (at(41, 17.0)) check(g_menuOn && g_menuSwitched == switched, "we left, the host is still at the vendo: its screen stays on (86)");
            if (at(42, 17.9)) check(!g_menuOn, "the host left too: the screen goes off (86)");
            if (at(43, 18.0)) go(true);
            if (at(44, 19.2)) go(false);
            if (at(45, 19.8)) check(g_menuOn, "we left again, the host is at it: still on");
            if (at(46, 20.6)) check(!g_menuOn, "both gone: off");
            if (at(47, 20.8)) FLD(g_sensor, 0x40, bool) = true, g_looking = false;
            if (at(48, 21.0)) go(true);  // near, but not looking at it
            if (at(49, 21.9)) check(g_menuOn, "the host is at it, we're near and don't look: on here too (86)");
            if (at(50, 23.1)) check(!g_menuOn && FLD(g_sensor, 0x3c, float) == 101 && FLD(g_sensor, 0x40, bool), "the host looked away, we don't look: off, the sensor as it was (91)");
            if (at(52, 24.5)) { press(1); high = listAt(1); }  // the host's list slides by: we grab it and hold it still
            if (t > 24.5 && t < 25.0) drag(1, high);
            if (at(53, 25.0)) { check(fabsf(listAt(1) - high) < 0.001f && high > 0.38f && high < 0.5f, "we grabbed the list sliding after the host's swipe: it stops (92)"); letGo(1); }
            if (at(54, 26.0)) check(fabsf(listAt(1) - high) < 0.001f, "...and stays where we let go, for both");
            if (at(70, 28.2)) check(FLD(g_upgradr, 0x20, FObj*) == FLD(g_cats[1], 0x20, FObj*) && g_catLoads == 1, "the host picked another UpgradR category: the same here, once (vview)");
            if (at(71, 28.3)) { FLD(g_spawnModal, 0x20, FObj*) = FLD(g_page, 0x20, FObj*); FLD(g_spawnModal, 0x28, int) = 8; g_spawnModal->go->active = true; }
            if (at(72, 29.65)) {
                check(fabsf(FLD(g_slider, 0x20, float) - 37) < 0.001f && g_spawnModal->go->active, "the host moved the Recyclr's amount: ours shows the same (vview)");
                FLD(g_slider, 0x20, float) = 50;  // within the 0.8 s after theirs came: it was lost before
            }
            if (at(79, 30.5)) check(fabsf(FLD(g_slider, 0x20, float) - 50) < 0.001f, "...and moved on by us at once: it stays so (vview)");
            if (at(73, 30.6)) g_spawnModal->go->active = false;
            if (at(74, 27.3)) check(g_rowShown[0] == 1 && g_rowShown[1] == 0, "the host pressed the AK row's button: our AK row is shown pressed, though it's second here (rowkey)");
            if (at(75, 27.5)) FLD(g_rowBtn[1], 0x20, bool) = FLD(g_rowBtn[1], 0x21, bool) = true;
            if (at(76, 27.6)) FLD(g_rowBtn[1], 0x20, bool) = false;
            if (at(77, 28.6)) FLD(g_spawnerApp, 0x20, int) = 4;  // DirectoryFilterButton: rounds only
            if (at(78, 31.0)) check(FLD(g_spawnerApp, 0x20, int) == 4 && g_filterSets == 0, "...our filter stays ours, nothing came back (vview)");
            if (at(60, 5.9)) poke(0, true, true);
            if (at(61, 6.0)) poke(0, false, false);  // slid off it first
            if (at(62, 7.95)) check(g_pressShown[1] == 1 && g_pressShown[0] == 0, "the host pressed a button: that one is shown pressed here, once (93)");
            if (at(63, 8.15)) check(FLD(g_btn[1], 0x24, int) == 0 && !FLD(g_btn[1], 0x20, bool), "...and is back as it was, never pressed here (93)");
            if (at(66, 8.4)) poke(1, true, true);
            if (at(67, 8.6)) g_btn[1]->active = false, poke(1, false, false);  // it closes its pop-up: Selectable.OnDisable forgets the pointer
            if (at(68, 9.0)) g_btn[1]->active = true;
            if (at(64, 16.1)) { FObj* s = New(&kWikiC); FLD(s, 0x20, void*) = MkStr("Sosig"); Go(g_apps[3], s); }
            if (at(32, 14.1)) check(FLD(lists[1], 0x20, float) == 0, "nothing was ever scrolled a way it doesn't go: the menu stays on the screen (58)");
        }
        if (late) {
        } else if (host) {
            if (at(0, 0.5)) Go(g_apps[1], ArmoryPage(g_kidDir, g_gunDef));  // before the friend's is there
            if (at(1, 3.4)) check(app() == g_apps[2], "the friend opened the Recyclr: open here too");
            if (at(2, 3.45)) check(chuteOut(), "...and its chute is out");
            if (at(3, 3.8)) FLD(g_vendo, 0x28, float) = (float)NowSec() + 1.0f;  // something was bought: the tray comes out
            if (at(4, 4.2)) Go(g_apps[1], nullptr);                              // both at once
            if (at(5, 5.4)) check(app() == g_apps[1], "both pressed something at about the same time: the host's counts");
            if (at(6, 6.8)) check(state() && state()->k == &kVault && FLD(state(), 0x20, int) == 1 && ManagedToUtf8(FLD(state(), 0x28, Il2CppString*)) == "my gun", "the friend opened a saved thing: here too");
            if (at(7, 7.4)) check(!trayOut() && !chuteOut(), "in the end tray and chute are in (they don't hold each other open)");
            if (at(8, 2.5)) check(fabsf(listAt(0) - 0.4f) < 0.01f, "the friend scrolled the item list: ours is scrolled the same (58)");
            if (at(9, 3.0)) for (int k = 0; k < 10; k++) scrollTo(1, 1 - 0.07f * k);  // we scroll the other one
            if (at(10, 3.1)) scrollTo(1, 0.2f);
        } else {
            if (at(0, 2.6)) { check(app() == g_apps[1] && state() && state()->k == &kArmory && FLD(state(), 0x20, FObj*) == g_kidDir && FLD(state(), 0x28, FObj*) == g_gunDef,
                                    "the page the host had open before: open here, on the same item"); navsThen = g_navs; }
            if (at(1, 2.7)) Go(g_apps[2], nullptr);
            if (at(2, 4.5)) check(trayOut(), "the host's tray comes out: here too");
            if (at(3, 4.1)) Go(g_apps[0], nullptr);
            if (at(4, 5.4)) check(app() == g_apps[1] && g_navs == navsThen + 3, "both pressed something at about the same time: the host's counts here too, turned once");
            if (at(5, 5.6)) { FObj* s = New(&kVault); FLD(s, 0x20, int) = 1; FLD(s, 0x28, void*) = MkStr("my gun"); Go(g_apps[1], s); }
            if (at(6, 7.4)) check(!trayOut() && !chuteOut() && state() && state()->k == &kVault, "in the end tray and chute are in, the page stays");
            if (at(7, 1.6)) scrollTo(0, 0.8f);
            if (at(8, 1.7)) scrollTo(0, 0.6f);
            if (at(9, 1.8)) scrollTo(0, 0.4f);  // and stops there
            if (at(10, 3.6)) check(fabsf(listAt(1) - 0.2f) < 0.01f && fabsf(listAt(0) - 0.4f) < 0.01f, "the host scrolled the other list: ours too, and the first stays (58)");
        }
        usleep(11000);
    }
    fprintf(stderr, "lists were put %d times\n", g_puts);
    printf(failures ? "SOME FAILED\n" : "ALL OK\n");
    _exit(failures ? 1 : 0);
}
