// ecohub.inc: "ENTIRELY the host's save"
static const char* const kHubParts[][2] = {  // class, file
    {"FlagsSaveData", "Flags"}, {"VendOsSaveData", "VendOS"}, {"SavedMeatmasTreeState", "Meatmas2026"}, {"SavedMeatmasGiftState", "MeatmasGifts2026"}, {"EconomySaveData", "Economy"},
    {"ExperienceSaveData", "Experience"}, {"LessonSaveData", "Lessons"}, {"ActivitySaveData", "Activities"}, {"RunHistorySaveData", "FacilityRunHistory"},
    {"PlayStatsSaveData", "PlayStats"}, {"SettingsSaveData", "Settings"}, {"PlayerCosmeticsSaveData", "Cosmetics"}, {"InProgressRunSaveData", "FacilityRunInProgress"}, {"SavedPlayerHubState", "PlayerHubState"}};
static void* g_hsBetween = nullptr; static std::vector<int> g_hsKeep;  // what the next scene's player starts with; how each load was asked for
static std::map<std::string, K*> g_hk;
static K* HK(const std::string& n) { K*& k = g_hk[n]; if (!k) k = new K{strdup(n.c_str())}; return k; }
static bool HNumber(void* c) { const char* n = (*(K**)c)->name; return !strcmp(n, "EconomySaveData") || !strcmp(n, "ExperienceSaveData"); }
static std::string HRead(const std::string& p) { std::string s; if (FILE* f = fopen(p.c_str(), "rb")) { char b[400]; size_t n = fread(b, 1, sizeof(b), f); s.assign(b, n); fclose(f); } return s; }
static void HWrite(const std::string& p, const std::string& s) { FILE* f = fopen(p.c_str(), "wb"); if (f) fwrite(s.data(), 1, s.size(), f), fclose(f); }
static std::vector<std::string> HSplit(const std::string& s) { std::vector<std::string> v; std::string w; for (char c : s + " ") if (c == ' ') { if (!w.empty()) v.push_back(w); w.clear(); } else w += c; return v; }
static std::string HText(void* c) { if (!c) return "(none)"; if (HNumber(c)) return std::to_string(FLD(c, 0x20, int)); std::string s; for (auto& w : Words(c)) s += (s.empty() ? "" : " ") + w; return s; }
static void HFill(void* c, const std::string& s) { if (HNumber(c)) FLD(c, 0x20, int) = atoi(s.c_str()); else FLD(c, 0x20, void*) = List(HSplit(s)); }
static std::string HPath(void* c) { return ManagedToUtf8(FLD(c, 0x18, Il2CppString*)); }
static void* HDict() { void* e = calloc(1, 0x20 + 24 * 40); FLD(e, 0x18, uint64_t) = 40; void* d = Obj(HK("Dict")); FLD(d, 0x18, void*) = e; FLD(d, 0x20, int) = 0; return d; }
static void HPut(void* d, void* key, void* c) { char* e = FLD(d, 0x18, char*) + 0x20 + 24 * FLD(d, 0x20, int)++; FLD(e, 0, int) = 1; FLD(e, 8, void*) = key; FLD(e, 16, void*) = c; }
static void* HPart(void* scope, const char* cls) {  // as the game's GetOrCreateComponent
    void* c = nullptr;
    EachComp((Il2CppObject*)scope, [&](Il2CppObject*, Il2CppObject* x) { if (!strcmp((*(K**)x)->name, cls)) c = x; });
    if (c) return c;
    std::string file; for (auto& p : kHubParts) if (!strcmp(p[0], cls)) file = p[1];
    c = Obj(HK(cls)); std::string p = ManagedToUtf8(FLD(scope, 0x10, Il2CppString*)) + "/footlong.base/" + file + ".json.gz";
    FLD(c, 0x18, void*) = Mk(p.c_str()); HFill(c, HRead(p)); HPut(FLD(scope, 0x18, void*), Mk(("footlong.base:" + file).c_str()), c); return c;
}
static void* HScope(const std::string& root) { void* s = Obj(&kScope); FLD(s, 0x10, void*) = Mk(root.c_str()); FLD(s, 0x18, void*) = HDict(); return s; }
static struct { uint64_t handle = 7; int loads = 0, stored = 0; double due = 0; void *vendo = nullptr, *tree = nullptr, *hub = nullptr; std::string who, hung; } g_hs;
static void* g_hsSlot = nullptr; static std::string g_hsSlotSays;  // a save slot's button in the main menu, 40
static float g_hsDark = 0; static int g_hsFades = 0;  // the view: 1 is dark
static void HTree() { g_hs.hung = HText(HPart(CurrentScope(), "SavedMeatmasTreeState")); }
static void HStart() {  // the Hub starts: it reads the save once
    for (void** o : {&g_hs.vendo, &g_hs.tree, &g_hs.hub}) FLD((*o = Obj(HK(o == &g_hs.vendo ? "VendOS" : o == &g_hs.tree ? "MeatmasTree" : "HubManager"))), 0x10, void*) = (void*)1;
    FLD(g_hs.vendo, 0x30, void*) = HPart(CurrentScope(), "VendOsSaveData");
    g_hs.who = HText(HPart(CurrentScope(), "FlagsSaveData")); HTree();
    for (const char* c : {"EconomySaveData", "ExperienceSaveData", "PlayStatsSaveData", "ActivitySaveData", "RunHistorySaveData", "SettingsSaveData", "PlayerCosmeticsSaveData", "SavedMeatmasGiftState"}) HPart(CurrentScope(), c);
}
static const MethodInfo *hmCtor, *hmPut, *hmKey, *hmFile;
static int HubTest(bool host, double secs) {
    std::string cwd = [] { char b[256]; return std::string(getcwd(b, sizeof(b))); }();
    auto make = [&](int slot, std::vector<std::pair<const char*, const char*>> v) {
        std::string r = cwd + "/SaveData"; mkdir(r.c_str(), 0775); r += "/Profile" + std::to_string(slot); mkdir(r.c_str(), 0775); mkdir((r + "/footlong.base").c_str(), 0775);
        for (auto& p : v) HWrite(r + "/footlong.base/" + p.first + ".json.gz", p.second); return HScope(r); };
    void *a, *b = nullptr;
    if (host) {
        a = make(0, {{"Flags", "hostmeat"}, {"VendOS", "hostup"}, {"Meatmas2026", "hoststar"}, {"Economy", "1000"}, {"Experience", "70"}, {"Lessons", "hostlesson"}, {"Activities", "hostact"},
                     {"FacilityRunHistory", "hostrun"}, {"PlayStats", "hoststats"}, {"Settings", "hostset"}, {"Cosmetics", "hosthat"}, {"MeatmasGifts2026", "hostgift"}, {"FacilityRunInProgress", "hostinrun"}});
        b = make(1, {{"Flags", "othermeat"}, {"VendOS", "otherup"}, {"Meatmas2026", "otherstar"}, {"Economy", "400"}, {"Experience", "9"}, {"Activities", "otheract"}, {"PlayStats", "otherstats"}});
    } else {
        a = make(0, {{"Flags", "minemeat"}, {"VendOS", "mineup"}, {"Meatmas2026", "minestar"}, {"Economy", "5"}, {"Experience", "1"}, {"Lessons", "minelesson"}, {"Activities", "mineact"},
                     {"FacilityRunHistory", "minerun"}, {"PlayStats", "minestats"}, {"Settings", "mineset"}, {"Cosmetics", "minehat"}, {"MeatmasGifts2026", "minegift"}, {"FacilityRunInProgress", "mineinrun"}, {"PlayerHubState", "minegear"}});
        b = make(1, {});
    }
    static std::map<std::string, std::string> before;
    auto files = [&]() { std::map<std::string, std::string> m; for (auto& p : kHubParts) m[p[1]] = HRead(cwd + "/SaveData/Profile0/footlong.base/" + p[1] + ".json.gz"); return m; };
    before = files();
    { void* sl = Obj(&kList); FLD(sl, 0x10, void*) = Arr({a, b}); FLD(sl, 0x18, int) = 2; g_scopes = sl; }
    il2cpp_class_from_name = [](auto, const char*, const char* n) { return (Il2CppClass*)HK(n); };
    il2cpp_class_get_field_from_name = [](Il2CppClass* k, const char* n) -> FieldInfo* {
        std::string s = n;
        size_t o = s.find("SaveData") != std::string::npos && !strcmp(((K*)k)->name, "VendOS") ? 0x30 : s.find("Meat>") != std::string::npos ? 0x24 : s.find("Metal") != std::string::npos ? 0x28 : s.find("Mustard") != std::string::npos ? 0x2c
                 : s.find("Playtime") != std::string::npos ? 0x40 : s.find("Shots") != std::string::npos ? 0x48 : s.find("Deaths") != std::string::npos ? 0x4c : s.find("DamageT") != std::string::npos ? 0x50 : s.find("TotalC") != std::string::npos ? 0x58
                 : s.find("k__Backing") != std::string::npos || s == "storeStates" ? 0x20 : 0;
        return (FieldInfo*)o; };
    hmCtor = MI(40), hmPut = MI(41), hmKey = MI(47), hmFile = MI(48);
    il2cpp_class_get_methods = [](Il2CppClass*, void** it) -> const MethodInfo* { size_t i = (size_t)*it; *it = (void*)(i + 1); const MethodInfo* all[] = {hmCtor, hmPut, hmKey, hmFile}; return i < 4 ? all[i] : nullptr; };
    il2cpp_class_get_nested_types = [](Il2CppClass*, void** it) -> Il2CppClass* { size_t i = (size_t)*it; *it = (void*)(i + 1); return i ? nullptr : (Il2CppClass*)HK("LessonSaveData"); };
    il2cpp_method_get_name = [](const MethodInfo* m) { return m == hmCtor ? ".ctor" : m == hmPut ? "set_Item" : m == hmKey ? "GetDictKey" : "GetFilePathInternal"; };
    il2cpp_method_get_param_count = [](const MethodInfo* m) { return (uint32_t)(m == hmCtor ? 0 : 2); };
    SFL.looked = true, SFL.offPath = 0x18, SFL.mInit = MI(42), SFL.mLoad = MI(43), SFL.mSave = MI(44);
    H.mFindByType = MI(+[](Il2CppObject* t, int, int, const MethodInfo*) -> void* {
        std::vector<void*> v; for (void* o : {g_hs.vendo, g_hs.tree, g_hs.hub, g_hsSlot}) if (o && *(void**)o == (void*)t) v.push_back(o); return Arr(v); });
    EA.treeType = (Il2CppObject*)HK("MeatmasTree"), EA.mLoadTree = MI(45);
    EA.slotType = (Il2CppObject*)HK("SaveSlotButtonNew"), EA.mSlotDraw = MI(50);
    R.ok = R.startOk = true, R.Hub = (Il2CppClass*)HK("HubManager"), R.offAssetRef = 0x20, R.fCurrent = (FieldInfo*)9, R.mTransition = MI(46);
    static void* def = Obj(HK("SceneDef")); FLD(def, 0x10, void*) = (void*)1; FLD(def, 0x20, void*) = Mk("extref://footlong.base/SceneDef_Hub");
    R.mRefCreate = MI(+[](Il2CppString*, void*, const MethodInfo*) { return true; });
    R.mRefGet = MI(+[](void*, Il2CppObject** out, const MethodInfo*) { *out = (Il2CppObject*)def; return true; });
    static auto stat0 = il2cpp_field_static_get_value;
    il2cpp_field_static_get_value = [](FieldInfo* f, void* out) { if (f == R.fCurrent) *(void**)out = def; else if (f == EA.fFadeTo) *(Color*)out = {0, 0, 0, g_hsDark}; else if (f == EA.fBetween) *(void**)out = g_hsBetween; else stat0(f, out); };
    EA.mFade = MI(49), EA.fFadeTo = (FieldInfo*)11;
    static auto set0 = il2cpp_field_static_set_value; il2cpp_field_static_set_value = [](FieldInfo* f, void* v) { if (f == EA.fBetween) g_hsBetween = v; else set0(f, v); };
    EA.offWorn = 0x18, EA.offPockets = 0x20, EA.offInHand[0] = 0x28, EA.offInHand[1] = 0x30, EA.mPlayerState = MI(51), EA.fBetween = (FieldInfo*)12;
    { void* p = Obj(HK("Player")); FLD(p, 0x10, void*) = (void*)1; g_netPlayer = (Il2CppObject*)p; }
    U.mGetActiveScene = MI(+[](const MethodInfo*) { return g_hs.handle; });
    static int wrote = 0;
    static auto inv0 = il2cpp_runtime_invoke;
    il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* {
        *exc = nullptr;
        if (m == EA.mScopeCtor) FLD(self, 0x10, void*) = a[0], FLD(self, 0x18, void*) = HDict();
        else if (m == EA.mScopeSave) { if (FLD(self, 0x28, bool)) return nullptr; EachComp((Il2CppObject*)self, [](Il2CppObject*, Il2CppObject* c) { HWrite(HPath(c), HText(c)); }); }
        else if (m == EA.mSetActive) { g_index = *(int*)a[0]; for (const char* c : {"FlagsSaveData", "EconomySaveData", "ExperienceSaveData", "PlayStatsSaveData", "ActivitySaveData"}) HPart(CurrentScope(), c); }  // those with a manager are read at once
        else if (m == NA.mSerialize) { if (HNumber(a[0])) return (Il2CppObject*)Mk("{}"); std::string s = "{\"L\":["; bool f = true; for (auto& w : Words(a[0])) s += (f ? "\"" : ",\"") + w + "\"", f = false; return (Il2CppObject*)Mk((s + "]}").c_str()); }
        else if (m == NA.mDeserialize) { J j; JParse(ManagedToUtf8((Il2CppString*)a[0]), &j); std::vector<std::string> v; if (j.get("L")) for (auto& x : j.get("L")->a) v.push_back(x.v.substr(1, x.v.size() - 2)); void* u = Obj((K*)a[1]); FLD(u, 0x20, void*) = List(v); return (Il2CppObject*)u; }
        else if (m == EA.mSlotDraw) g_hsSlotSays = HText(HPart(FLD(FLD(g_scopes, 0x10, char*), 0x20, Il2CppObject*), "FlagsSaveData"));  // as Redraw: what the slot's scope holds now
        else if (m == hmPut) HPut(self, a[0], a[1]);
        else if (m == hmKey) return (Il2CppObject*)Mk((ManagedToUtf8((Il2CppString*)a[0]) + ":" + ManagedToUtf8((Il2CppString*)a[1])).c_str());
        else if (m == hmFile) return (Il2CppObject*)Mk((ManagedToUtf8(FLD(self, 0x10, Il2CppString*)) + "/" + ManagedToUtf8((Il2CppString*)a[0]) + "/" + ManagedToUtf8((Il2CppString*)a[1]) + ".json.gz").c_str());
        else if (m == SFL.mInit) FLD(self, 0x18, void*) = a[1];
        else if (m == SFL.mLoad) HFill(self, HRead(HPath(self)));
        else if (m == SFL.mSave) { std::string p = HPath(self); if (p.find("h3coop-session") == std::string::npos) wrote++; HWrite(p, HText(self)); }
        else if (m == EA.mFade) g_hsDark = ((Color*)a[0])->a, g_hsFades++;
        else if (m == EA.mLoadTree) HTree();
        else if (m == R.mTransition) g_hs.due = NowSec() + 0.8, g_hsKeep.push_back(*(int*)a[1]);
        else if (m == EA.mPlayerState) { void* s = Obj(HK("State")); FLD(s, 0x18, void*) = Arr({s, s}), FLD(s, 0x20, void*) = Arr({s}), FLD(s, 0x28, void*) = s; return (Il2CppObject*)s; }
        else if (m == hmCtor) FLD(self, 0x20, void*) = HNumber(self) ? nullptr : List({});
        else if (m == EA.mDirtySave) return nullptr;
        else return inv0(m, self, a, exc);
        return nullptr;
    };
    orig_StoreLoose = [](Il2CppObject*, const MethodInfo*) { g_hs.stored++; };
    g_ventos = nullptr; EA.fInventos = nullptr;

    if (!host) HStart();
    StartSession();
    double start = NowSec(); std::vector<bool> done(30);
    auto at = [&](int i, double t) { if (done[i] || NowSec() - start < t) return false; done[i] = true; return true; };
    auto part = [&](const char* c) { return HText(HPart(CurrentScope(), c)); };
    auto addTo = [&](void* c, const char* w) { auto v = Words(c); v.push_back(w); FLD(c, 0x20, void*) = List(v); };
    auto machine = []() { return FLD(g_hs.vendo, 0x30, void*); };
    auto scope = [&](int i) { return FLD(FLD(g_scopes, 0x10, char*), 0x20 + 8 * i, void*); };
    const bool whole = WholeSave(), again = !getenv("HUBAGAIN_OFF"); (void)whole, (void)again;
    while (NowSec() - start < secs) {
        double t = NowSec() - start;
        if (!host && !g_havePeer) g_havePeer = ResolvePeer();
        Receive();
        // the host is in the main menu until 4 s: connected, but says nothing about itself
        const bool in = !host || t > 4;
        if (g_hs.due && NowSec() > g_hs.due) {  // the other scene is there
            g_hs.due = 0; if (EcoHubAgain()) hk_StoreLoose(nullptr, nullptr); else g_hs.stored++;
            g_hs.handle++; g_hs.loads++; HStart();
        }
        g_here.loading = g_hs.due != 0;
        if (g_havePeer && in) { static uint32_t q = 0; StatePacket sp = {}; memcpy(sp.magic, "H3C1", 4); sp.version = kProtocol; sp.seq = ++q; sp.sceneHash = ActiveSceneHash(); sp.head = sp.left = sp.right = {0, 1, 0, 0, 0, 0, 1}; SendNoLoss(&sp, sizeof(sp)); }
        if (host && at(0, 4)) HStart();
        if (in) { SendEvents(false); EconomyFrame(nullptr); MsgPump(); }
        else ActiveSceneHash();
        if (host) {
            if (at(1, 9)) {
                Check(part("FlagsSaveData") == "hostmeat" && part("VendOsSaveData") == "hostup" && part("SavedMeatmasTreeState") == "hoststar", "hub, host: what the friend did alone in the Hub isn't in the save");
                Check(Money() == 1000, "hub, host: nor what they spent there");
            }
            if (at(2, 10)) addTo(HPart(CurrentScope(), "ActivitySaveData"), "newact");
            if (at(3, 13)) {
                Check(part("VendOsSaveData") == "hostup joinup", "hub, host: what the friend uploads now is in it");
                Check(part("RunHistorySaveData") == "hostrun" && part("LessonSaveData") == "hostlesson joinlesson", "hub, host: a lesson the friend finishes counts, a run they wrote down themselves doesn't");
                Check(part("SavedMeatmasGiftState") == "hostgift joingift", "3038: hub, host: a present the friend opens is opened in the host's save");
                g_index = 1; HStart();  // another save, by way of the menu
            }
            if (at(4, 18)) {
                Check(part("VendOsSaveData") == "otherup" && Money() == 400, "hub, host: another save picked: nothing of the first goes into it");
                Check(HText(HPart(scope(0), "VendOsSaveData")) == "hostup joinup", "hub, host: the first save has kept what's its own");
            }
        } else {
            if (at(20, 0.9)) { Check(g_hsDark == 1, "hub, friend: connected, the Hub just loaded: the view is dark, the host's may come at once"); g_hsDark = 0; }
            if (at(21, 1.2)) Check(g_hsDark == 1, "hub, friend: ...the game clears it after its load: dark again");
            if (at(22, 2.8)) Check(g_hsDark == 0 && g_hsFades < 6, "hub, friend: ...the host is still in the menu: it opens by itself");
            if (at(1, 3)) {
                Check(EC.swapped && !EC.live && CurrentScope() != a, "hub, friend: alone in the Hub, connected: already on a copy of the save");
                addTo(machine(), "aloneup"); addTo(HPart(CurrentScope(), "SavedMeatmasTreeState"), "alonestar"); FLD(HPart(CurrentScope(), "EconomySaveData"), 0x20, int) -= 3; addTo(HPart(CurrentScope(), "SettingsSaveData"), "changed");
                Check(HText(HPart(a, "VendOsSaveData")) == "mineup", "hub, friend: what's uploaded there isn't in their own save either");
            }
            if (at(2, 9)) {
                Check(g_hs.loads == 1, "hub, friend: the host's save is here: the Hub was loaded once more, once");
                Check(g_hs.who == "hostmeat", "hub, friend: the host's shopkeepers stand there");
                Check(part("SavedMeatmasGiftState") == "hostgift", "3039: hub, friend: the presents the host opened are opened, not our own");
                Check(g_hs.hung == "hoststar", "hub, friend: the host's decorations hang on the tree, untouched by anyone");
                Check(machine() && HText(machine()) == "hostup" && machine() == HPart(CurrentScope(), "VendOsSaveData"), "hub, friend: Chipr knows the host's uploads");
                Check(Money() == 1000 && part("PlayStatsSaveData") == "hoststats" && part("ActivitySaveData") == "hostact" && part("LessonSaveData") == "hostlesson" && part("RunHistorySaveData") == "hostrun", "hub, friend: money, statistics, activities, lessons, past runs: the host's");
                Check(part("SettingsSaveData") == "mineset changed" && part("PlayerCosmeticsSaveData") == "minehat", "hub, friend: settings and clothes are their own, as changed since");
                Check(part("InProgressRunSaveData") == "", "hub, friend: no unfinished run of anybody's");
                { void* s = g_hsBetween; const bool empty = s && !il2cpp_array_length(FLD(s, 0x18, void*)) && !il2cpp_array_length(FLD(s, 0x20, void*)) && !FLD(s, 0x28, void*) && !FLD(s, 0x30, void*);
                  Check(empty && g_hsKeep.size() == 1 && g_hsKeep[0] == 2 && part("SavedPlayerHubState") == "", "3322: hub, friend: they come into the host's Hub without what they last carried in their own game (125)"); }
                Check(g_hs.stored == 0, "hub, friend: what lay around before isn't put into the storage");
                Check(g_sceneShift == 0 && !EC.hubAgain, "hub, friend: in the same place as the host again");
            }
            if (at(3, 10)) addTo(machine(), "joinup"), addTo(HPart(CurrentScope(), "LessonSaveData"), "joinlesson"), addTo(HPart(CurrentScope(), "SavedMeatmasGiftState"), "joingift"), addTo(HPart(CurrentScope(), "RunHistorySaveData"), "joinrun");
            static double came = 0;  // when: each game counts from its own start
            if (!came && t > 9.5 && part("ActivitySaveData") == "hostact newact") came = t;
            if ((came && at(4, 12.7)) || at(4, 14.5)) printf("  (it came at %.1f s, the host's change was at its 10.0)\n", came), Check(came > 0, "hub, friend: what's new in the host's activities comes");
            if (at(5, 18)) {
                Check(g_hs.loads == 2 && g_hs.who == "othermeat" && g_hs.hung == "otherstar" && HText(machine()) == "otherup" && Money() == 400, "hub, friend: the host picked another save: all of it, the Hub too");
                Check(g_hsKeep.size() == 2 && g_hsKeep[1] == 1, "3323: hub, friend: ...another save of the host's: what they carry by now stays with them");
                Check(part("LessonSaveData") == "", "hub, friend: nothing of the first one is left");
            }
            if (at(6, 18.5)) {
                g_hsSlot = Obj(HK("SaveSlotButtonNew")); void* none[1] = {}; SafeCall(EA.mSlotDraw, (Il2CppObject*)g_hsSlot, none, "the menu starts");  // before ours looks
                Check(g_hsSlotSays == "othermeat", "hub, friend: the main menu's slot was written with the host's save in it");
                EconomyMenu();
                Check(getenv("SLOTREDRAW_OFF") || g_hsSlotSays == "minemeat", "hub, friend: the main menu's slot shows their own save again (40)");
                g_hsSlotSays = "x"; EconomyMenu(); Check(g_hsSlotSays == "x", "hub, friend: ...written once, not every frame");
                Check(CurrentScope() == a && HText(machine()) == "mineup" && Money() == 5 && part("SavedMeatmasTreeState") == "minestar" && part("SettingsSaveData") == "mineset", "hub, friend: back on their own save, as it was");
                Check(files() == before && !wrote, "hub, friend: none of its files was changed");
            }
        }
        NetFlush();
        usleep(5000);
    }
    if (!host) {
        auto evening = [&](std::function<bool(double)> conn, std::function<bool(double)> hostHere, double saveAt, double loadAt, double sceneAt, double* dark) {
            HubDark d; int last = HD_NOTHING; *dark = 0;
            for (double t = 0; t < 20; t += 0.01) {
                const bool in = t >= saveAt, load = t >= loadAt;
                const int w = d.Step(100 + t, 100 + (t >= sceneAt ? sceneAt : 0), true, conn(t), hostHere(t), in, in && !load, load && t < sceneAt);
                if (w == HD_KEEP) *dark += 0.01;
                if (w != HD_NOTHING) last = w;
            }
            return last; };
        auto yes = [](double) { return true; }; double dark = 0; int end = evening(yes, yes, 1.0, 2.1, 2.7, &dark);
        Check(end == HD_LEAVE && fabs(dark - 2.1) < 0.05, "hub, dark: from the first Hub to the second load without a gap, then the game's own fade");
        end = evening(yes, yes, 1e9, 1e9, 1e9, &dark); Check(end == HD_CLEAR && dark < 12.1, "hub, dark: the save never comes: 12 s at most");
        end = evening([](double t) { return t < 3; }, yes, 1e9, 1e9, 1e9, &dark); Check(end == HD_CLEAR && dark < 3.1, "hub, dark: the host is gone: open at once");
        end = evening(yes, yes, 1.0, 1.0, 1e9, &dark); (void)end; Check(dark < 1.1, "hub, dark: the second load isn't needed or fails: open at once");
        end = evening([](double) { return false; }, yes, 1.0, 2.1, 2.7, &dark); Check(end == HD_NOTHING && dark == 0, "hub, dark: alone: never");
        Check(SaveFileNameOk("footlong.base/Flags.json.gz") && !SaveFileNameOk("../Flags.json.gz") && !SaveFileNameOk("/x/Flags.json.gz") && !SaveFileNameOk("a/../../b.json.gz") && !SaveFileNameOk("a\\b.json.gz") && !SaveFileNameOk("a/Flags.txt"), "hub: a file's name can't lead out of the copy's folder");
        Check(SaveFileKind("footlong.base/Settings.json.gz") == SK_OWN && SaveFileKind("footlong.base/FacilityRunInProgress.json.gz") == SK_NOBODY && SaveFileKind("footlong.base/Stores.json.gz") == SK_HOST, "hub: whose file is whose");
    }
    puts(fails ? "SOME FAILED" : "ALL OK");
    fflush(stdout); _exit(fails != 0);
}
