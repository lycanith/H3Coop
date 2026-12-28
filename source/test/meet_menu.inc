// A press does what Unity does with a button's settings
static std::map<std::string, int> g_fieldAt = {
    {"_quitButtonObj", 0}, {"_buttons", 1}, {"defaultScale", 6}, {"m_OnClick", 0}, {"m_PersistentCalls", 0}, {"m_Calls", 0}, {"_items", 0}, {"_size", 1}, {"m_Target", 0},
    {"m_TargetAssemblyTypeName", 1}, {"m_MethodName", 2}, {"m_Mode", 3}, {"m_Arguments", 4}, {"m_CallState", 5}, {"m_BoolArgument", 0},
    {"_startupOptionsObj", 8}, {"_quitPromptObj", 9}, {"_deleteEverythingConfirmPromptObj", 10}, {"_isNewGame", 0}, {"_rootFolder", 0}, {"_loadedSaveComponents", 1}, {"run", 2},
    {"_currentProfileIndex", 100}, {"_profileScopes", 101}};
static FakeObj *g_ctl = nullptr, *g_canvas = nullptr, *g_row = nullptr, *g_quit = nullptr, *g_ask = nullptr;
static int g_awakeEarly = 0, g_dirty = 0;
static FC* K(const char* n) { auto& c = g_classes[n]; if (!c) c = new FC{n, {}}; return c; }
static bool Shown(FakeObj* o) { for (; o; o = o->up) if (!o->active) return false; return true; }
static void Hang(FakeObj* o, FakeObj* on) {
    if (o->up) { auto& k = o->up->kids; k.erase(std::find(k.begin(), k.end(), o)); }
    o->up = on; if (on) on->kids.push_back(o); }
static FakeObj* Node(const char* name, FakeObj* on, float x = 0, float y = 0, float w = 0, float h = 0) {
    FakeObj* o = NewObj(K("GameObject")); o->a = name; o->g[0] = x, o->g[1] = y, o->g[2] = w, o->g[3] = h; o->scale = 1; o->go = o; if (on) Hang(o, on); return o; }
static FakeObj* Comp(FakeObj* go, const char* k) { FakeObj* c = NewObj(K(k)); c->go = go; go->comps.push_back(c); return c; }
static void* ListOf(std::vector<FakeObj*> v) {
    FakeObj* l = NewObj(K("List`1")); auto* a = (char*)calloc(1, 0x20 + 8 * (v.size() + 4)); *(uint32_t*)(a + 0x18) = (uint32_t)v.size() + (v.empty() ? 0 : 3);
    for (size_t i = 0; i < v.size(); i++) ((void**)(a + 0x20))[i] = v[i]; l->f[0] = a; *(int*)&l->f[1] = (int)v.size(); return l; }
static FakeObj* CallOf(void* target, const char* type, const char* method, int mode) {
    FakeObj* c = NewObj(K("PersistentCall")); c->f[0] = target; c->f[1] = MkStr(type); c->f[2] = MkStr(method); *(int*)&c->f[3] = mode; c->f[4] = NewObj(K("ArgumentCache")); *(int*)&c->f[5] = 2; return c; }
static FakeObj* ButtonOf(FakeObj* go, std::vector<FakeObj*> calls) {
    FakeObj *b = Comp(go, "Button"), *ev = NewObj(K("UnityEvent")), *gr = NewObj(K("PersistentCallGroup")); b->f[0] = ev; ev->f[0] = gr; gr->f[0] = ListOf(calls); return b; }
static FakeObj* CloneOf(FakeObj* o, FakeObj* on) {
    FakeObj* n = new FakeObj(*o); n->up = nullptr; n->kids.clear(); n->comps.clear(); n->go = n; n->a = o->a + "(Clone)"; if (on) Hang(n, on);
    if (Shown(n)) g_awakeEarly++;
    for (FakeObj* c : o->comps) {
        FakeObj* d = new FakeObj(*c); d->go = n; n->comps.push_back(d);
        if (!strcmp(((FC*)c->k)->name, "Button") || !strcmp(((FC*)c->k)->name, "ReactiveButton")) {  // its settings are its own, what they point at isn't
            FakeObj* call = (FakeObj*)((void**)((char*)((FakeObj*)((FakeObj*)((FakeObj*)c->f[0])->f[0])->f[0])->f[0] + 0x20))[0];
            if (!call) continue; FakeObj* c2 = new FakeObj(*call); c2->f[4] = new FakeObj(*(FakeObj*)call->f[4]);
            FakeObj t{}; std::swap(t, *d); std::vector<FakeObj*> keep = n->comps; n->comps.clear(); FakeObj* b = ButtonOf(n, {c2}); n->comps = keep; *d = *b; d->go = n; d->k = c->k;
        } }
    for (FakeObj* k : o->kids) CloneOf(k, n)->a = k->a;
    for (FakeObj* c : n->comps) if (c->k == K("PlayerHealthDisplay")) for (FakeObj* k : n->kids) if (k->a == "fill") c->f[1] = k->comps.front();  // it points into its own copy
    // only the copied thing itself is called "(Clone)", as in Unity
    return n; }
static void Deep(FakeObj* o, void* k, std::vector<void*>& out) { for (auto* c : o->comps) if (c->k == k) out.push_back(c); for (auto* x : o->kids) Deep(x, k, out); }
static void* f_deep(Il2CppObject* go, Il2CppObject* type, bool, bool, bool, bool, void*, const MethodInfo*) {
    std::vector<void*> v; Deep((FakeObj*)go, ((FakeObj*)type)->f[11], v); auto* a = (char*)calloc(1, 0x28 + 8 * v.size()); *(uint32_t*)(a + 0x18) = (uint32_t)v.size(); if (!v.empty()) memcpy(a + 0x20, v.data(), 8 * v.size()); return a; }
static Il2CppObject* f_menuComp(Il2CppObject* go, Il2CppObject* type, const MethodInfo*) {
    for (auto* c : ((FakeObj*)go)->comps) if (c->k == ((FakeObj*)type)->f[11]) return (Il2CppObject*)c; return (Il2CppObject*)(((FakeObj*)type)->f[11] ? nullptr : NewObj()); }
static Il2CppObject* f_go(Il2CppObject* c, const MethodInfo*) { return (Il2CppObject*)((FakeObj*)c)->go; }
static Il2CppObject* f_up(Il2CppObject* c, const MethodInfo*) { return (Il2CppObject*)((FakeObj*)c)->up; }
static bool f_isOn(Il2CppObject* c, const MethodInfo*) { return ((FakeObj*)c)->active; }
static void Gone(FakeObj* o) { o->cached = nullptr; for (auto* c : o->comps) c->cached = nullptr; for (auto* k : o->kids) Gone(k); }
static void f_away(Il2CppObject* c, const MethodInfo*) { FakeObj* o = (FakeObj*)c; Hang(o, nullptr); Gone(o); }
static void* f_menuFind(Il2CppObject* type, int, int, const MethodInfo*) {
    bool is = ((FakeObj*)type)->f[11] == K("MainMenuController") && g_menu && g_ctl && g_ctl->cached;
    auto* a = (char*)calloc(1, 0x30); *(uint32_t*)(a + 0x18) = is; ((void**)(a + 0x20))[0] = is ? g_ctl : nullptr; return a; }

// Three saves, and what the game does when one is picked (MainMenuController.LoadSlot, BackToMainMenu, StartupOptions.Continue)
static bool g_newGame[3] = {true, true, true}, g_loadFails = false; static int g_profile = 0, g_loads = 0; static double g_loading = 0;
static FakeObj *g_options = nullptr, *g_scopes[3] = {}, *g_runComp[3] = {};
static void* RawArray(std::vector<void*> v) { auto* a = (char*)calloc(1, 0x20 + 8 * v.size()); *(uint32_t*)(a + 0x18) = (uint32_t)v.size(); if (!v.empty()) memcpy(a + 0x20, v.data(), 8 * v.size()); return a; }
static void f_static(FieldInfo* f, void* out) {
    size_t i = ((size_t)f - offsetof(FakeObj, f)) / 8; if (i == 100) { *(int*)out = g_profile; return; }
    static void* list = nullptr; if (!list) { list = calloc(1, 0x20); *(void**)((char*)list + 0x10) = RawArray({g_scopes[0], g_scopes[1], g_scopes[2]}); *(int*)((char*)list + 0x18) = 3; } *(void**)out = list; }
static void SavesGame() {
    il2cpp_field_static_get_value = f_static; K("Facility"); K("SaveManager"); K("SaveDataScope"); K("InProgressRunSaveData"); K("SaveSlotButtonNew");
    for (int i = 0; i < 3; i++) {
        std::string d = std::string(g_dir) + "/SaveData"; mkdir(d.c_str(), 0755); d += "/Profile" + std::to_string(i); mkdir(d.c_str(), 0755); mkdir((d + "/base").c_str(), 0755);
        fclose(fopen((d + "/base/a.gz").c_str(), "wb")); struct timespec t[2] = {{1000 + i, 0}, {i == 1 ? 9000 : 1000 + i, 0}}; utimensat(AT_FDCWD, (d + "/base/a.gz").c_str(), t, 0);
        g_runComp[i] = NewObj(K("InProgressRunSaveData"));
        // Dictionary<string, component>: entries at 0x18, how many at 0x20; an entry: hash, next, key, component
        auto* e = (char*)calloc(1, 0x20 + 24 * 3); *(uint32_t*)(e + 0x18) = 3; *(void**)(e + 0x20 + 8) = (void*)1; *(void**)(e + 0x20 + 16) = g_runComp[i];
        auto* dict = (char*)calloc(1, 0x40); *(void**)(dict + 0x18) = e; *(int*)(dict + 0x20) = 1;
        g_scopes[i] = NewObj(K("SaveDataScope")); g_scopes[i]->f[0] = MkStr(d.c_str()); g_scopes[i]->f[1] = dict; }
    static auto add = [](const char* c, const char* n, int argc, std::function<void*(FakeObj*, void**)> f) { K(c)->m.push_back(new FM{(void*)1, n, argc, f, {"x"}}); };
    add("MainMenuController", "LoadSlot", 1, [](FakeObj*, void** a) { g_loads++; g_profile = *(int*)a[0]; if (!g_loadFails) g_loading = NowSec(); return nullptr; });
    add("Facility", "IsRunInProgress", 1, [](FakeObj*, void** a) { *(void**)a[0] = g_runComp[g_profile]->f[2]; return Box(g_runComp[g_profile]->f[2] != nullptr); });
    g_eachFrame = [] { if (!g_loading) return; double k = 1 - (NowSec() - g_loading) / 0.2; g_canvas->scale = 0.0021f * fmax(0, k); if (k <= 0) g_loading = 0, g_canvas->active = false, g_options->active = true; }; }
static void BackToMenu() { g_options->active = false; g_canvas->active = true; g_canvas->scale = 0.0021f; }

static void NewMenu(bool odd = false) {  // the scene is loaded. odd: a game update changed the Quit button
    g_canvas = Node("Canvas", nullptr, 0, 0, 1800, 1000); g_ctl = Comp(g_canvas, "MainMenuController");
    Node("Raycast Receiver", g_canvas); Node("Shadow", g_canvas, 0, -188, 1490, 840); Node("Logo", g_canvas, 0, 387, 500, 500); Node("Version Text", g_canvas, 0, -520, 500, 50);
    g_row = Node("Buttons", g_canvas); std::vector<FakeObj*> slots;
    for (int i = 0; i < 3; i++) slots.push_back(Comp(Node("Slot", g_row, -414 + 414 * i, -190.5f, 398.9f, 585.8f), "SaveSlotButtonNew"));
    Node("Delete Everything Button", g_canvas, 540, 436, 75, 75);
    g_quit = Node("Quit Button", g_canvas, -510, 436, 180.4f, 100); g_quit->scale = 0.748f; g_ask = Node("Quit Prompt", g_canvas, -510, 380, 500, 300); g_ask->active = false;
    ButtonOf(g_quit, odd ? std::vector<FakeObj*>{} : std::vector<FakeObj*>{CallOf(g_ctl, "Footlong.MainMenuController, Footlong", "OpenQuitPrompt", 1)});
    FakeObj* t = Node("title", g_quit, 0, 0, -10, -2); t->scale = 0.5676f; t->b = "Quit"; Comp(t, "TextMeshProUGUI");
    g_canvas->scale = 0.0021f; *(Vec3*)&g_ctl->f[6] = {0.0021f, 0.0021f, 0.0021f}; g_ctl->f[0] = g_quit; g_ctl->f[1] = ListOf(slots);
    for (int i = 0; i < 3; i++) *(bool*)&slots[i]->f[0] = g_newGame[i];
    g_options = Node("Startup Options", nullptr); g_options->active = false; g_ctl->f[8] = g_options; g_ctl->f[9] = g_ask; g_loading = 0; }
static Vec3 f_scaleOf(Il2CppObject* c, const MethodInfo*) { float s = ((FakeObj*)c)->scale; return {s, s, s}; }
static void f_setScale(Il2CppObject* c, Vec3 v, const MethodInfo*) { ((FakeObj*)c)->scale = v.x; }
static void MenuGame() {
    static auto add = [](const char* c, const char* n, std::vector<const char*> types, std::function<void*(FakeObj*, void**)> f) { FM* m = new FM{(void*)1, n, (int)types.size(), f}; m->types = types; K(c)->m.push_back(m); return m; };
    for (const char* n : {"MainMenuController", "Button", "TextMeshProUGUI", "GameObject", "PersistentCallGroup", "PersistentCall", "ArgumentCache"}) K(n);
    g_classes["TMP_Text"] = K("TextMeshProUGUI");
    U.Object = (Il2CppClass*)K("Object"); U.Transform = (Il2CppClass*)K("Transform");
    il2cpp_class_get_parent = [](Il2CppClass* k) { return k == U.Object ? nullptr : U.Object; };
    il2cpp_class_get_field_from_name = [](Il2CppClass*, const char* n) { auto i = g_fieldAt.find(n); return i == g_fieldAt.end() ? nullptr : (FieldInfo*)(offsetof(FakeObj, f) + 8 * i->second); };
    il2cpp_field_get_offset = [](FieldInfo* f) { return (decltype(il2cpp_field_get_offset(nullptr)))(size_t)f; };
    il2cpp_type_get_object = [](const Il2CppType* t) { FakeObj* o = NewObj(); o->f[11] = (void*)t; return (Il2CppObject*)o; };
    il2cpp_method_get_param = [](const MethodInfo* m, uint32_t i) { return (const Il2CppType*)((FM*)m)->types[i]; };
    il2cpp_type_get_name = [](const Il2CppType* t) { return strdup((const char*)t); };
    add("Object", "Instantiate", {"UnityEngine.Object", "UnityEngine.Transform", "System.Boolean"}, [](FakeObj*, void** a) { return (void*)CloneOf((FakeObj*)a[0], (FakeObj*)a[1]); });
    add("Object", "set_name", {"System.String"}, [](FakeObj* o, void** a) { o->a = Str(a[0]); return nullptr; });
    add("Transform", "SetParent", {"UnityEngine.Transform", "System.Boolean"}, [](FakeObj* o, void** a) { Hang(o, (FakeObj*)a[0]); return nullptr; });
    add("Transform", "GetSiblingIndex", {}, [](FakeObj* o, void**) { auto& k = o->up->kids; return Box((int)(std::find(k.begin(), k.end(), o) - k.begin())); });
    add("Transform", "SetSiblingIndex", {"System.Int32"}, [](FakeObj* o, void** a) { auto& k = o->up->kids; k.erase(std::find(k.begin(), k.end(), o)); k.insert(k.begin() + *(int*)a[0], o); return nullptr; });
    add("Transform", "get_localScale", {}, [](FakeObj* o, void**) { static Vec3 b[2]; b[1] = {o->scale, o->scale, o->scale}; return (void*)b; })->fn = (void*)f_scaleOf;
    U.mSetLocalScale = (const MethodInfo*)add("Transform", "set_localScale", {"UnityEngine.Vector3"}, [](FakeObj* o, void** a) { o->scale = ((Vec3*)a[0])->x; o->g[7] = ((Vec3*)a[0])->y; return nullptr; }); ((FM*)U.mSetLocalScale)->fn = (void*)f_setScale;
    add("RectTransform", "set_anchorMin", {"UnityEngine.Vector2"}, [](FakeObj* o, void** a) { o->g[4] = ((Vec2*)a[0])->x; return nullptr; });
    add("RectTransform", "set_anchorMax", {"UnityEngine.Vector2"}, [](FakeObj* o, void** a) { o->g[5] = ((Vec2*)a[0])->x; return nullptr; });
    add("RectTransform", "set_anchoredPosition", {"UnityEngine.Vector2"}, [](FakeObj* o, void** a) { o->g[0] = ((Vec2*)a[0])->x, o->g[1] = ((Vec2*)a[0])->y; return nullptr; });
    add("RectTransform", "set_sizeDelta", {"UnityEngine.Vector2"}, [](FakeObj* o, void** a) { o->g[2] = ((Vec2*)a[0])->x, o->g[3] = ((Vec2*)a[0])->y; return nullptr; });
    add("TextMeshProUGUI", "set_text", {"System.String"}, [](FakeObj* o, void** a) { o->go->b = Str(a[0]); return nullptr; });
    add("TextMeshProUGUI", "set_alignment", {"x"}, [](FakeObj* o, void** a) { o->go->g[6] = *(int*)a[0]; return nullptr; });
    add("TextMeshProUGUI", "set_fontSizeMin", {"System.Single"}, [](FakeObj*, void**) { return nullptr; });
    add("TextMeshProUGUI", "set_fontSizeMax", {"System.Single"}, [](FakeObj* o, void** a) { o->go->g[10] = *(float*)a[0]; return nullptr; });
    add("GameObject", ".ctor", {"System.String"}, [](FakeObj* o, void** a) { o->a = Str(a[0]); o->go = o; o->scale = 1; return nullptr; });
    add("UnityEventBase", "DirtyPersistentCalls", {}, [](FakeObj*, void**) { g_dirty++; return nullptr; });
    U.mCreatePrimitive = MI(+[](int, const MethodInfo*) { return (Il2CppObject*)Node("holder", nullptr); });
    U.mGetComponent = MI(f_menuComp); H.mGetComponentsInternal = (const MethodInfo*)new FakeMI{(void*)f_deep}; H.mFindByType = MI(f_menuFind);
    H.mCompTransform = H.mCompGameObject = MI(f_go); H.mGetParent = MI(f_up); H.mActiveSelf = MI(f_isOn); H.mDestroyImmediate = MI(f_away);
    SavesGame(); NewMenu(); }

static FakeObj* Thing(int i) { return (FakeObj*)(Il2CppObject*)g_cm.t[i].go; }
static bool See(int i) { return Thing(i) && Shown(Thing(i)); }
static std::string Says(int i) { FakeObj* t = (FakeObj*)(Il2CppObject*)g_cm.t[i].title; return t ? t->go->b : ""; }
static std::string Under(int i) { FakeObj* t = (FakeObj*)(Il2CppObject*)g_cm.t[i].sub; return t ? t->go->b : ""; }
static void Tap(FakeObj* go) {  // the player's hand, then what Unity's UnityEvent does with the settings
    if (!go || !Shown(go)) { Check(false, "ran.py: a button that isn't there was pressed"); return; }
    for (auto* b : go->comps) if (!strcmp(((FC*)b->k)->name, "Button") || !strcmp(((FC*)b->k)->name, "ReactiveButton")) {
        FakeObj* l = (FakeObj*)((FakeObj*)((FakeObj*)b->f[0])->f[0])->f[0]; FakeObj* c = (FakeObj*)((void**)((char*)l->f[0] + 0x20))[0]; FakeObj* to = (FakeObj*)c->f[0];
        if (Str(c->f[2]) == "SetActive" && *(int*)&c->f[3] == 6 && *(int*)&c->f[5] == 2 && Str(c->f[1]) == "UnityEngine.GameObject, UnityEngine.CoreModule" && to->k == K("GameObject")) to->active = *(bool*)&((FakeObj*)c->f[4])->f[0];
        else if (Str(c->f[2]) == "OpenQuitPrompt" && to == g_ctl) g_ask->active = true; } }
static void Press(int i) { Tap(Thing(i)); Frames(0.05); if (g_cm.anim) Frames(3, [] { return !g_cm.anim; }); Frames(0.05); }
static void Dump(const char* page) {
    static const char* to = getenv("MENU_DUMP"); if (!to) return;
    FILE* f = fopen(to, "a"); fprintf(f, "PAGE\t%s\n", page);
    std::function<void(FakeObj*, float, float, float, float, float)> go = [&](FakeObj* o, float x, float y, float s, float w, float h) {
        if (!o->active) return; bool all = o->g[5] > o->g[4] || o->a == "title"; float W = all ? w + o->g[2] : o->g[2], H = all ? h + o->g[3] : o->g[3]; x += o->g[0] * s, y += o->g[1] * s; s *= o->scale;
        bool text = false; for (auto* c : o->comps) text |= !strcmp(((FC*)c->k)->name, "TextMeshProUGUI"); std::string b = o->b; for (size_t p; (p = b.find('\n')) != b.npos;) b.replace(p, 1, "\\n");
        fprintf(f, "%s\t%s\t%.1f\t%.1f\t%.1f\t%.1f\t%.0f\t%.0f\t%s\n", text ? "text" : "box", o->a.c_str(), x, y, W * s, H * s, (o->g[10] ? o->g[10] : 72) * s, o->g[6], text ? b.c_str() : "");
        for (auto* k : o->kids) go(k, x, y, s, W, H); };
    go(g_canvas, 0, 0, 1 / g_canvas->scale, 1800, 1000); fclose(f); }

static void HostPrivate() { Press(CB_HOST); if (CoopLobbies()) Press(CB_PRIVATE); }
static bool g_together = false;  // the friend's game is heard (net.inc)
static void TypeCode(const char* s) {  // Co-op, Join, the code, Join
    if (g_cm.page == CP_CLOSED) Press(CB_MAIN); Press(CB_JOIN); for (; *s; s++) Press(CB_KEY0 + (int)(strchr(kCodeLetters, *s) - kCodeLetters));
    Tap(Thing(CB_GO)); OnFrame((Il2CppObject*)player); M_.nextAsk = NowSec() + 999; Frames(3, [] { return !g_cm.anim && See(CB_STOP); }); }
static void Together(bool on) { g_link.rows[0].state = on ? ROW_LIVE : ROW_FREE; g_link.rows[0].lastRx = NowSec() + (on ? 999 : 0); }
static void EnterTest() {  // the joiner goes straight on to standing or seated
    auto fresh = [] { g_menu = false; g_sceneName = "Hub"; Gone(g_canvas); Frames(0.6); g_menu = true; g_sceneName = "Menu"; NewMenu(); Frames(1.5); };
    g_newGame[0] = g_newGame[1] = false; g_profile = 0; g_loads = 0; fresh();
    TypeCode("K7M4QP"); Check(g_cm.page == CP_STATUS && Says(CB_WHY).find("a few seconds") != std::string::npos, "1460: joining: the page says that it takes a moment"); Frames(1.5);
    Check(!g_loads && See(CB_STOP), "1461: not before it's connected, and Stop is there"); Dump("joining");
    FakeObj* run = NewObj(); g_runComp[1]->f[2] = run; Together(true); double t0 = NowSec(); Frames(0.5);
    Check(!g_loads && Says(CB_BIG) == "Connected" && See(CB_STOP) && !See(CB_AGAIN) && See(CB_MAIN), "1462: connected: said first, Back and Stop still there"); Dump("connected, going on");
    Frames(5, [] { return g_options->active; }); double took = NowSec() - t0; printf("  (standing or seated after %.1f s)\n", took); Frames(0.1);
    Check(g_options->active && g_loads == 1 && took < 2, "1463: then standing or seated, without a save to pick");
    Check(g_profile == 1, "1464: the save played last lies underneath, not simply the first");
    Check(!g_runComp[1]->f[2], "1465: a run you left unfinished in your own save isn't taken up now");
    g_menu = false; g_sceneName = "Hub"; Gone(g_canvas); Frames(0.1); Check(g_runComp[1]->f[2] == run, "1466: ...and is in it again as soon as the menu is left");
    g_menu = true; g_sceneName = "Menu"; NewMenu(); Frames(2.5); Check(g_loads == 1 && g_cm.page == CP_CLOSED && Shown(g_row), "1467: back in the main menu later: nothing goes on by itself, the saves are there");
    Press(CB_MAIN); Frames(2); Check(g_loads == 1 && See(CB_AGAIN) && Says(CB_AGAIN) == "Go On" && See(CB_STOP), "1468: ...a button does it"); Dump("connected, back again");
    Press(CB_AGAIN); Frames(3, [] { return g_options->active; }); Frames(0.1); Check(g_loads == 2 && g_options->active && !g_runComp[1]->f[2], "1469: ...and it works");
    BackToMenu(); Frames(2); Check(g_loads == 2 && See(CB_AGAIN) && g_runComp[1]->f[2] == run, "1470: Back on the next screen: the menu stays, the run is in your save again");
    Press(CB_STOP); Check(M_.role == MEET_NOBODY && See(CB_HOST), "1471: Stop: out of it"); Together(false);
    // Back before it goes on: the player picks a save themselves
    TypeCode("K7M4QP"); Together(true); Frames(0.4); Press(CB_MAIN); Frames(2); Check(g_loads == 2 && g_cm.page == CP_CLOSED && Shown(g_row), "1472: Back in that second: the saves, to pick one yourself");
    Press(CB_MAIN); g_ask->active = true; Frames(1.8); bool waits = g_loads == 2; g_ask->active = false; Frames(3, [] { return g_options->active; }); Frames(0.1); Check(waits && g_loads == 3, "1473: the page again: on, but not over the game's own question"); BackToMenu(); Frames(0.1);
    Press(CB_STOP); Together(false); TypeCode("K7M4QP"); Together(true); Frames(0.4); Press(CB_STOP); Frames(2); Check(g_loads == 3 && M_.role == MEET_NOBODY, "1474: Stop in that second: nothing goes on"); Together(false);
    TypeCode("K7M4QP"); MeetStop(MS_BADCODE); Frames(2); Check(g_loads == 3 && Says(CB_BIG) == "Wrong code" && Says(CB_AGAIN) == "Try Again", "1475: a failed try stays in the menu"); Press(CB_STOP);
    HostPrivate(); M_.nextAsk = NowSec() + 999; Together(true); Frames(2); Check(g_loads == 3 && Says(CB_BIG) == "Connected" && !See(CB_AGAIN), "1476: the host picks a save as ever"); Press(CB_STOP); Together(false);
    // no save at all
    g_newGame[0] = g_newGame[1] = true; g_profile = 0; fresh(); TypeCode("K7M4QP"); Together(true); Frames(5, [] { return g_options->active; }); Check(g_loads == 4 && g_options->active && !g_profile, "1477: no save yet: the first one, with what the game asks in a new one"); BackToMenu(); Frames(0.1); Press(CB_STOP); Together(false);
    g_loadFails = true; TypeCode("K7M4QP"); Together(true); Frames(5.5); Check(g_loads == 5 && Says(CB_WHY).find("pick any of yours") != std::string::npos && !See(CB_AGAIN), "1478: the next screen doesn't come: the page says to pick a save, as before"); g_loadFails = false; Press(CB_STOP); Together(false);
    fresh(); }

static void MenuTest() {
    Frames(1.5);
    Check(g_cm.made == CB_COUNT && See(CB_MAIN) && Says(CB_MAIN) == "Co-op" && Under(CB_MAIN).empty() && ((FakeObj*)(Il2CppObject*)g_cm.t[CB_MAIN].title)->go->g[1] == 0 && Shown(g_row), "970: the Co-op button is there, its word in the middle and nothing under it, and the save slots with it");
    auto& k = g_canvas->kids; auto at = [&](FakeObj* o) { return std::find(k.begin(), k.end(), o) - k.begin(); };
    Check(at(Thing(CB_MAIN)) < at(g_row) && at(g_row) < at(g_ask), "971: ...under the game's own questions, not over them");
    Check(!g_awakeEarly && g_dirty >= 40, "972: nothing starts before it's ready, and every button's click is made anew");
    int shown = 0; for (int i = 1; i < CB_COUNT; i++) shown += See(i); Check(!shown, "973: nothing else shows until it's pressed"); Dump("closed");
    Tap(g_quit); Check(g_ask->active, "974: the game's own Quit button still does its own"); g_ask->active = false;
    Press(CB_MAIN); Frames(0.2);
    Check(See(CB_HOST) && See(CB_JOIN) && See(CB_LIST) == CoopLobbies() && Thing(CB_HOST)->g[0] == (CoopLobbies() ? -414 : -215) && Thing(CB_JOIN)->g[0] == (CoopLobbies() ? 0 : 215) && !See(CB_FRIEND) && !Shown(g_row) && Says(CB_MAIN) == "Back" && !g_meetNet && M_.role == MEET_NOBODY, "975: Host and Join, in the middle, instead of the slots; nothing chosen by that"); Dump("choose");
    Press(CB_JOIN); Frames(0.2);
    shown = 0; std::string keys; for (int i = CB_KEY0; i < CB_KEYEND; i++) shown += See(i), keys += Says(i); Check(shown == 32 && keys == "0123456789ABCDEFGHJKMNPQRSTVWXYZ", "976: the keypad: every letter a code can have");
    {   // the rows as on a keyboard, and room between any two keys
        auto keyOf = [](char c) { const char* at = strchr(kCodeLetters, c); return at ? CB_KEY0 + (int)(at - kCodeLetters) : CB_MORE0 + (int)(strchr(kMoreLetters, c) - kMoreLetters); };
        bool rows = true, room = true; float y = 1e9f;
        for (const char* r : {"1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"}) {
            const float* first = Thing(keyOf(*r))->g; rows &= first[1] < y; y = first[1];
            for (const char* c = r; *c; c++) { const int k = keyOf(*c); rows &= See(k) && Says(k) == std::string(1, *c) && Thing(k)->g[1] == y && (c == r || Thing(k)->g[0] > Thing(keyOf(c[-1]))->g[0]); }
        }
        for (int a = CB_KEY0; a < CB_COUNT; a++) for (int b = CB_KEY0; b < a; b++) {
            auto isKey = [](int k) { return (k <= CB_GO || (k >= CB_MORE0 && k < CB_MOREEND)) && See(k); };
            if (isKey(a) && isKey(b)) { const CoopItem p = CoopItemOf(a), q = CoopItemOf(b); room &= fabsf(p.x - q.x) >= (p.w + q.w) / 2 + 19 || fabsf(p.y - q.y) >= (p.h + q.h) / 2 + 19; }
        }
        Check(rows && room, "3098: the numbers in a row of their own, QWERTY below, and room between all keys");
        bool grey = true; for (char c : std::string("OILU")) { Tap(Thing(keyOf(c))); Frames(0.1); grey &= g_cm.t[keyOf(c)].dead; }
        Check(grey && g_cm.typed.empty() && !g_cm.t[keyOf('A')].dead, "3099: I, L, O and U are greyed out and type nothing: no code has them");
    }
    auto type = [](const char* s) { for (; *s; s++) Press(CB_KEY0 + (int)(strchr(kCodeLetters, *s) - kCodeLetters)); };
    type("K7M4Q"); Press(CB_GO); Check(g_cm.page == CP_TYPE && !g_requests && Says(CB_TYPED) == "K 7 M  4 Q _", "977: five of six: nothing is asked yet"); Dump("type");
    type("PX"); Press(CB_DELETE); type("Z"); Check(g_cm.typed == "K7M4QZ", "978: a seventh letter is left out, Delete takes the last one");
    Press(CB_GO); Frames(8, [] { return See(CB_AGAIN); }); Frames(0.1);
    Check(Says(CB_BIG) == "Wrong code" && See(CB_AGAIN) && See(CB_STOP) && Says(CB_STOP) == "OK", "979: a wrong code is said in plain words"); Dump("wrong code");
    Press(CB_AGAIN); Frames(0.1); Check(g_cm.page == CP_TYPE && g_cm.typed.empty() && M_.role == MEET_NOBODY && Says(CB_MAIN) == "Back", "980: Try again: the keypad, empty, and the wrong code forgotten");
    Press(CB_MAIN); Press(CB_MAIN); Frames(0.1); Check(g_cm.page == CP_CLOSED && Shown(g_row) && !See(CB_HOST), "981: Back, Back: the save slots again");
    Press(CB_MAIN); HostPrivate(); Frames(8, [] { return Said(MS_WAITING); }); Frames(0.1);
    std::string big = CoopCode(M_.code); Check(M_.code.size() == 6 && Says(CB_BIG) == big && !See(CB_AGAIN) && IsHost(), "982: Host: the code, large"); Dump("host");
    Press(CB_MAIN); Check(Shown(g_row) && Says(CB_MAIN) == "Co-op" && Under(CB_MAIN).empty(), "983: back at the slots: one word, nothing under it"); Dump("hosting");
    Press(CB_MAIN); Check(g_cm.page == CP_STATUS, "984: pressed again: how it stands");
    g_menu = false; g_sceneName = "Hub"; Gone(g_canvas); Frames(0.6);
    Check(!(Il2CppObject*)g_cm.ctl && !Thing(CB_MAIN) && M_.say == MS_WAITING, "985: in the game the menu is let go of, the room stays open");
    g_menu = true; g_sceneName = "Menu"; NewMenu(); Frames(1.5);
    Check(See(CB_MAIN) && Shown(g_row), "986: back in the main menu it's there again");
    Press(CB_MAIN); Press(CB_STOP); Frames(0.1); Check(g_cfg.mode == Config::OFF && !g_link.npsk && See(CB_HOST) && M_.role == MEET_NOBODY, "987: Stop: Host and Join to choose from again");
    Press(CB_MAIN); Check(g_cfg.mode == Config::OFF && Shown(g_row) && Says(CB_MAIN) == "Co-op", "990: ...and Back: the slots"); Dump("after Stop");
    {   // the way from one page to another
        const float full = 0.0021f; float least = 1; bool slotsWhileLarge = true, pressed = false, down = true; float was = full; double t0 = NowSec(), small = 0;
        Tap(Thing(CB_MAIN)); Frames(3, [&] { float s = g_canvas->scale; if (!small && s > was + 1e-9f) down = false; if (s <= full * 0.0101f && !small) small = NowSec() - t0; was = s; least = fminf(least, s);
            if (g_cm.anim == CA_SMALLER) { slotsWhileLarge &= Shown(g_row) && !See(CB_HOST); if (!pressed && NowSec() - t0 > 0.05) pressed = true, Tap(Thing(CB_MAIN)); }
            return small && !g_cm.anim; });
        double all = NowSec() - t0;
        printf("  (small after %.2f s, there after %.2f s, smallest %.4f of it)\n", small, all, least / full);
        Check(least > 0 && least < full * 0.011f && down && slotsWhileLarge, "991: another page: the old one gets very small first, unchanged");
        Check(small > 0.15 && small < 0.35 && all > 0.35 && all < 0.8 && g_canvas->scale == full, "992: ...then the new one grows, to exactly the size it was");
        Check(pressed && g_cm.page == CP_CHOOSE && See(CB_HOST) && !Shown(g_row), "993: ...a press on the old one meanwhile does nothing");
        // a save slot is pressed while ours still grows: the game makes the menu small itself
        Tap(Thing(CB_MAIN)); Frames(3, [] { return g_cm.anim == CA_LARGER && g_cm.shown > 0.3f; }); bool larger = g_cm.anim == CA_LARGER && Shown(g_row);
        for (int i = 10; i-- > 0;) { g_canvas->scale = full * 0.03f * i; Frames(0.01); } bool let = !g_cm.anim && g_canvas->scale == 0; Frames(0.3);
        Check(larger && let && g_canvas->scale == 0 && g_cm.page == CP_CLOSED, "994: the game makes the menu small itself: ours lets go"); g_canvas->scale = full;
        // back and forth before it has grown
        Tap(Thing(CB_MAIN)); Frames(3, [] { return g_cm.anim == CA_LARGER && g_cm.shown > 0.3f; }); float at = g_cm.shown; Tap(Thing(CB_MAIN)); Frames(0.012); float next = g_cm.shown;
        Frames(3, [] { return !g_cm.anim; }); Check(at < 1 && next <= at + 0.12f && g_cm.page == CP_CLOSED && g_canvas->scale == full, "995: back before it has grown: from where it is, no jump, the right size at the end");
        // the menu goes away in the middle
        Tap(Thing(CB_MAIN)); Frames(3, [] { return g_cm.anim == CA_SMALLER && g_cm.shown < 0.7f; }); g_menu = false; g_sceneName = "Hub"; Frames(0.6);
        Check(g_canvas->scale == full && !g_cm.anim, "996: the menu is left in the middle of it: never left small"); Gone(g_canvas); Frames(0.1);
        g_menu = true; g_sceneName = "Menu"; NewMenu(); Frames(1.5);
        *(Vec3*)&g_ctl->f[6] = {0, 0, 0}; Tap(Thing(CB_MAIN)); Frames(0.05); Check(g_cm.page == CP_CHOOSE && !g_cm.anim && g_canvas->scale == full, "997: the menu's right size isn't known: the page simply changes");
        *(Vec3*)&g_ctl->f[6] = {full, full, full};
    }
    if (g_cm.page != CP_CLOSED) Press(CB_MAIN); EnterTest(); Press(CB_MAIN);
    g_meetOld.role = MEET_JOIN, g_meetOld.code = "K7M4QP", g_meetOld.at = time(nullptr); Frames(0.1); Check(See(CB_FRIEND) && Thing(CB_HOST)->g[0] == (CoopLobbies() ? -547.5f : -414) && Thing(CB_JOIN)->g[0] == (CoopLobbies() ? -182.5f : 0), "988: with a friend from before there's the way back to them, beside the other two"); Dump("choose, friend from before");
    g_meetOld.code = ""; M_.role = MEET_JOIN; M_.stopped = false; M_.seat = 1; M_.say = MS_CONNECTED; g_cm.page = CP_STATUS; for (int i = 0; i < 4; i++) CoopMenuFrame(true, NowSec()); Dump("connected"); MeetLeave();
    g_menu = false; g_sceneName = "Hub"; Gone(g_canvas); Frames(0.6); g_menu = true; g_sceneName = "Menu"; NewMenu(true); size_t had = g_canvas->kids.size(); Frames(1.5);
    Check(g_cm.bad && Shown(g_row) && g_canvas->kids.size() == had, "989: a game update changed the button: the menu stays as the game made it, nothing of ours is left");
}
