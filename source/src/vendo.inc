// ==== the vending machines ====
// Included by world.inc
// A vendo is known by where it stands

enum { VS_NONE = 0, VS_ARMORY = 1, VS_VAULT = 2, VS_TEXT = 3 };  // the kinds of app state that are known

struct VendoApi {
    FieldInfo *fSels = nullptr, *fSelCount = nullptr;  // the engine's own list of the buttons that are on (SelectablesNow)
    bool tried = false, ok = false, timersOk = false, armoryOk = false, vaultOk = false;
    Il2CppObject* type = nullptr;
    Il2CppClass *Armory = nullptr, *Vault = nullptr, *Config = nullptr;
    size_t offOs = 0, offTray = 0, offChute = 0;                  // Vendo
    size_t offBoxOf[2] = {0, 0}, offBoxes = 0;                    // Vendo: what looks for things on the tray, in the chute; its boxes
    size_t offApps = 0, offState = 0, offReady = 0, offHome = 0;  // VendOS
    size_t offStApp = 0, offStState = 0, offAppName = 0;          // VendOS.AppState, App
    size_t offArDir = 0, offArItem = 0, offVaType = 0, offVaName = 0, offProvider = 0;
    size_t offDirFolder = 0, offDirKids = 0, offDirItems = 0, offDefName = 0;
    const MethodInfo *mNavigate = nullptr, *mArCtor = nullptr, *mVaCtor = nullptr, *mRoot = nullptr, *mTime = nullptr, *mUnscaled = nullptr;
    // the lists on its screen: UnityEngine.UI.ScrollRect and the item spawner's LoopScrollRect
    bool scrollOk = false;
    Il2CppObject* scrollType[2] = {nullptr, nullptr};
    const MethodInfo *mAxGet[2][2] = {}, *mAxSet[2][2] = {}, *mNeeded[2][2] = {};  // [which class][0 sideways, 1 up and down]
    size_t offAxOn[2][2] = {}, offDrag[2] = {}, offVel[2] = {};
    const MethodInfo *mScrStop[2] = {nullptr, nullptr}, *mActive = nullptr;
    // what turns the Hub's vendos' screens on: Footlong.SharedUI.UIProximitySensor on the Vendo itself
    bool menuOk = false;
    Il2CppObject* sensorType = nullptr;
    Il2CppObject* volumeType = nullptr;                         // UIVolume
    size_t offVolCanvas = 0;
    size_t offNearby = 0, offEnter = 0, offExit = 0, offSqrEnter = 0, offSqrExit = 0, offSqrAlways = 0, offSqrAlwaysExit = 0;
    const MethodInfo* mSetState = nullptr;
    // whether you'd be "at it" by the game's own rule while the friend holds it on: its RunProximityLogic
    bool askSensor = false;  // MENUOFF_OFF: by the distance alone
    size_t offUseAngle = 0;
    const MethodInfo* mRunSensor = nullptr;
    bool oneScrolls = true;  // SCROLLLOCK_OFF: everybody at once, unchecked
    bool grabStops = true;   // GRABSTOP_OFF: a list sliding after the friend's swipe can't be grabbed until it stops
    // the pages of the other apps: an app state that is one string (off 0: looked at, it isn't one)
    struct TextState { Il2CppClass* k; uint32_t hash; size_t off; const MethodInfo* ctor; };
    std::vector<TextState> texts;
    bool textOk = false;     // APPPAGES_OFF (or VBUTTONS_OFF): those apps open on their first page for the friend
    // the buttons on every app's screen: UnityEngine.UI.Selectable, and the game's Footlong.SharedUI.ReactiveButton
    bool buttonsOk = false;  // VBUTTONS_OFF: the friend's presses aren't shown
    Il2CppObject *selType = nullptr, *reactiveType = nullptr;
    size_t offDown = 0, offInside = 0, offClick = 0;
    const MethodInfo *mTransition = nullptr, *mEvaluate = nullptr;
    // a button in a list's row is known by what the row shows
    struct RowKind { Il2CppObject* type; size_t off; uint8_t how; };
    std::vector<RowKind> rows;  // VROWKEY_OFF: none, by name, parent and order
    const MethodInfo* mTmpText = nullptr;
    // what an app shows that isn't a page
    bool viewsOk = false;  // VVIEW_OFF: each sees their own
    bool viewOk[16] = {};
    Il2CppObject* viewType[16] = {};
    size_t offTypeFilter = 0, offDirMode = 0;  // the item spawner's filter and how its folders are sorted
    const MethodInfo *mSetFilter = nullptr, *mSetDirMode = nullptr, *mFillShow = nullptr, *mFillClose = nullptr;
    Il2CppObject *catType = nullptr, *upItemType = nullptr, *pageType = nullptr;
    size_t offCurCat = 0, offCatDef = 0, offUpItemDef = 0, offUpModalItem = 0, offSmItem = 0, offSmCount = 0;
    size_t offPageItem = 0, offPageSpawner = 0, offExtractSlider = 0, offSliderValue = 0;
    const MethodInfo *mLoadCat = nullptr, *mUpShow = nullptr, *mUpHide = nullptr, *mCheatShow = nullptr, *mCheatHide = nullptr;
    const MethodInfo *mSmSet = nullptr, *mSmCancel = nullptr, *mEmptyShow = nullptr, *mEmptyClose = nullptr, *mSliderSet = nullptr;
    size_t offFives = 0, offFiveText = 0, offFivr = 0, offSlap = 0;  // FivR's counter, and the slap's sound
    const MethodInfo* mFiveText = nullptr;
} VD;
// the kinds of view state (vview); sent as the key of an NM_VSCROLL with VSF_VIEW
enum { VV_CAT = 1, VV_UPMODAL = 2, VV_CHEAT = 3, VV_SPAWN = 4, VV_EMPTY = 5, VV_SLIDER = 6, VV_FILTER = 7, VV_DIRMODE = 8, VV_FILL = 9, VV_FIVE = 10, VV_KINDS = 11 };

static Il2CppClass* NestedIn(const char* ns, const char* outer, const char* name) {
    Il2CppClass* k = FindClass(ns, outer);
    void* it = nullptr;
    while (Il2CppClass* n = k && il2cpp_class_get_nested_types ? il2cpp_class_get_nested_types(k, &it) : nullptr)
        if (!strcmp(il2cpp_class_get_name(n), name)) return n;
    LOG("class not found: %s.%s/%s", ns, outer, name);
    return nullptr;
}

// An app state that is one piece of text: learned once per class, from its fields
static const VendoApi::TextState* TextStateOf(Il2CppClass* k, bool learn) {
    for (auto& t : VD.texts)
        if (t.k == k) return t.off ? &t : nullptr;
    if (!learn || !k || !il2cpp_class_get_fields || !il2cpp_field_get_flags || !il2cpp_field_get_type || !il2cpp_type_get_type ||
        VD.texts.size() >= 64)
        return nullptr;
    size_t off = 0;
    int n = 0;
    void* it = nullptr;
    while (FieldInfo* f = il2cpp_class_get_fields(k, &it)) {
        if (il2cpp_field_get_flags(f) & 0x10) continue;  // static
        n++;
        if (il2cpp_type_get_type(il2cpp_field_get_type(f)) == 0x0e) off = il2cpp_field_get_offset(f);  // a string
    }
    const char* name = il2cpp_class_get_name(k);
    VD.texts.push_back({k, Fnv(name ? name : ""), n == 1 ? off : 0, nullptr});
    if (n != 1 || !off) return nullptr;
    void* mi = nullptr;  // its constructor, if it takes just that string
    while (const MethodInfo* m = il2cpp_class_get_methods ? il2cpp_class_get_methods(k, &mi) : nullptr)
        if (!strcmp(il2cpp_method_get_name(m), ".ctor") && il2cpp_method_get_param_count(m) == 1) VD.texts.back().ctor = m;
    LOG("vending machines: an app's page is one piece of text (%s): shared", name ? name : "?");
    return &VD.texts.back();
}

// The page classes of the apps on a screen: those nested in each app's class (and the classes it comes from)
static void LearnAppPages(Il2CppObject* os) {
    static bool done = false;
    if (done || !VD.textOk || !il2cpp_class_get_nested_types) return;
    done = true;
    Il2CppObject* list = RefAt(os, VD.offApps);
    int n = 0;
    ListAt(list, 0, &n);
    for (int i = 0; i < n; i++) {
        Il2CppObject* a = ListAt(list, i, &n);
        for (Il2CppClass* c = a ? il2cpp_object_get_class(a) : nullptr; c; c = il2cpp_class_get_parent(c)) {
            void* it = nullptr;
            while (Il2CppClass* s = il2cpp_class_get_nested_types(c, &it)) TextStateOf(s, true);
        }
    }
}

static void ResolveVendo() {
    VD.tried = true;
    const char* is = "Footlong.VendOS.ItemSpawner";
    Il2CppClass *V = FindClass("Footlong", "Vendo"), *O = FindClass("Footlong.VendOS", "VendOS"), *A = FindClass("Footlong.VendOS", "App"),
                *S1 = NestedIn("Footlong.VendOS", "VendOS", "AppState");
    if (!V || !O || !A || !S1) return;
    VD.type = TypeObj(V);
    VD.offOs = FieldOff(V, "_vendOS");
    VD.offTray = FieldOff(V, "shouldSpawnShelfExtend");
    VD.offChute = FieldOff(V, "shouldRecycleChuteOpen");
    VD.offBoxOf[0] = FieldOff(V, "_spawnShelfSensor"), VD.offBoxOf[1] = FieldOff(V, "_recycleChuteSensor");
    if (Il2CppClass* B = FindClass("Footlong", "VendoObjectSensor")) VD.offBoxes = FieldOff(B, "_senseVolumes");
    LOG("134: the tray and the chute of the host's vendo %s", VD.offBoxOf[0] && VD.offBoxOf[1] && VD.offBoxes && H.mGetLocalScale ? "can be kept from guests" : "stay open for guests (something missing)");
    VD.offApps = FieldOff(O, "_allApps");
    VD.offState = FieldOff(O, "_currentState");
    VD.offHome = FieldOff(O, "_homeApp");
    VD.offReady = FieldOff(O, "_didInitialInitialization");
    VD.mNavigate = FindMethod(O, "NavigateAppState", 2);
    VD.offStApp = FieldOff(S1, "<App>k__BackingField");
    VD.offStState = FieldOff(S1, "<State>k__BackingField");
    VD.offAppName = FieldOff(A, "_appName");
    VD.ok = VD.offOs && VD.offApps && VD.offState && VD.offHome && VD.mNavigate && VD.offStApp && VD.offStState && VD.offAppName;
    if (Il2CppClass* T = FindClass("UnityEngine", "Time")) {
        VD.mTime = FindMethod(T, "get_time", 0);
        VD.mUnscaled = FindMethod(T, "get_unscaledTime", 0);
    }
    VD.timersOk = VD.offTray && VD.offChute && VD.mTime && VD.mUnscaled;
    const char* scr[2] = {"ScrollRect", "LoopScrollRectBase"};
    Il2CppClass* Be = FindClass("UnityEngine", "Behaviour");
    VD.mActive = Be ? FindMethod(Be, "get_isActiveAndEnabled", 0) : nullptr;
    VD.oneScrolls = !TEST_SWITCH("SCROLLLOCK_OFF");
    VD.scrollOk = H.mGetComponentsInternal && H.mCompGameObject && VD.mActive;
    for (int k = 0; k < 2; k++) {
        Il2CppClass* c = FindClass("UnityEngine.UI", scr[k]);
        VD.scrollType[k] = c ? TypeObj(c) : nullptr;
        if (!c) {
            VD.scrollOk = false;
            continue;
        }
        const char *get[2] = {"get_horizontalNormalizedPosition", "get_verticalNormalizedPosition"},
                   *set[2] = {"set_horizontalNormalizedPosition", "set_verticalNormalizedPosition"},
                   *need[2] = {"get_hScrollingNeeded", "get_vScrollingNeeded"}, *on[2] = {"m_Horizontal", "m_Vertical"};
        for (int a = 0; a < 2; a++) {
            VD.mAxGet[k][a] = FindMethod(c, get[a], 0);
            VD.mAxSet[k][a] = FindMethod(c, set[a], 1);
            VD.mNeeded[k][a] = FindMethod(c, need[a], 0);
            VD.offAxOn[k][a] = FieldOff(c, on[a]);
            VD.scrollOk = VD.scrollOk && VD.mAxGet[k][a] && VD.mAxSet[k][a] && VD.mNeeded[k][a] && VD.offAxOn[k][a];
        }
        VD.offDrag[k] = FieldOff(c, "m_Dragging");
        VD.offVel[k] = FieldOff(c, "m_Velocity");
        VD.mScrStop[k] = FindMethod(c, "StopMovement", 0);
        VD.scrollOk = VD.scrollOk && VD.scrollType[k] && VD.offDrag[k] && VD.offVel[k] && VD.mScrStop[k];
    }
    if (Il2CppClass* S = FindClass("Footlong.SharedUI", "UIProximitySensor")) {
        VD.sensorType = TypeObj(S);
        VD.offNearby = FieldOff(S, "<Nearby>k__BackingField");
        VD.offEnter = FieldOff(S, "_onEnterEvent");
        VD.offExit = FieldOff(S, "_onExitEvent");
        VD.offSqrEnter = FieldOff(S, "_sqrEnterDistance");
        VD.offSqrExit = FieldOff(S, "_sqrExitDistance");
        VD.offSqrAlways = FieldOff(S, "_sqrAlwaysOnDistance");
        VD.offSqrAlwaysExit = FieldOff(S, "_sqrAlwaysOnExitDistance");
        VD.mSetState = FindMethod(S, "SetState", 2);
        VD.offUseAngle = FieldOff(S, "_useViewAngle");
        VD.mRunSensor = FindMethod(S, "RunProximityLogic", 0);
        VD.menuOk = VD.sensorType && VD.offNearby && VD.offEnter && VD.offExit && VD.offSqrEnter && VD.offSqrExit && VD.mSetState && VD.mActive &&
                    H.mGetComponentsInternal && H.mCompGameObject && !TEST_SWITCH("MENUON_OFF");
        VD.askSensor = VD.menuOk && VD.offUseAngle && VD.mRunSensor && !TEST_SWITCH("MENUOFF_OFF");
    }
    if (Il2CppClass* S = FindClass("Footlong", "UIVolume")) VD.volumeType = TypeObj(S), VD.offVolCanvas = FieldOff(S, "canvas");
    VD.grabStops = VD.oneScrolls && !TEST_SWITCH("GRABSTOP_OFF");
    // 93: the other apps' pages; WienRpedia's and ConfiguR's are known, any other is learned from its app
    VD.textOk = !TEST_SWITCH("APPPAGES_OFF") && !TEST_SWITCH("VBUTTONS_OFF");
    if (VD.textOk) {
        if (Il2CppClass* k = NestedIn("Footlong.VendOS.WienRpedia", "WienRpedia", "WikiAppState")) TextStateOf(k, true);
        if (Il2CppClass* k = NestedIn("Footlong.VendOS.ConfiguR", "ConfiguR", "SettingsAppState")) TextStateOf(k, true);
    }
    VD.Config = TEST_SWITCH("VCONFIG_OFF") ? nullptr : FindClass("Footlong.VendOS.ConfiguR", "ConfiguR");
    LOG("vending machines: the settings (ConfiguR) are %s", VD.Config ? "each player's own" : "shared like the other apps");
    if (Il2CppClass* S = FindClass("UnityEngine.UI", "Selectable")) {
        VD.selType = TypeObj(S);
        VD.offDown = FieldOff(S, "<isPointerDown>k__BackingField");
        VD.fSels = il2cpp_class_get_field_from_name(S, "s_Selectables");
        VD.fSelCount = il2cpp_class_get_field_from_name(S, "s_SelectableCount");
        if (!VD.fSelCount) VD.fSels = nullptr;
        if (VD.fSels) il2cpp_runtime_class_init(S);
        VD.offInside = FieldOff(S, "<isPointerInside>k__BackingField");
        VD.mTransition = FindMethod(S, "DoStateTransition", 2);
        VD.mEvaluate = FindMethod(S, "EvaluateAndTransitionToSelectionState", 0);
    }
    if (Il2CppClass* R = FindClass("Footlong.SharedUI", "ReactiveButton")) {
        VD.offClick = FieldOff(R, "_clickEvent");
        VD.reactiveType = VD.offClick ? TypeObj(R) : nullptr;
    }
    VD.buttonsOk = VD.selType && VD.offDown && VD.offInside && VD.mTransition && VD.mEvaluate && VD.mActive && H.mGetComponentsInternal &&
                   H.mCompGameObject && !TEST_SWITCH("VBUTTONS_OFF");
    if (!TEST_SWITCH("VVIEW_OFF") && H.mActiveSelf && H.mGetComponentsInternal && H.mCompGameObject) {  // vview
        const char* up = "Footlong.VendOS.UpgradR";
        Il2CppClass *U = FindClass(up, "UpgradR"), *C = FindClass(up, "UpgradableCategory"), *Ui = FindClass(up, "UpgradableItem"),
                    *Um = FindClass(up, "UpgradeModal"), *Ch = FindClass(up, "CheatModal"), *Sm = FindClass(is, "SpawnModal"),
                    *Em = FindClass(is, "ItemSpawnerEmptyItemModal"), *Pg = FindClass(is, "ItemItemSpawnerPage"),
                    *Rx = FindClass("Footlong.VendOS.RecyclR", "ResourceExtractionSection"), *Sl = FindClass("UnityEngine.UI", "Slider");
        if (U && C) {
            VD.offCurCat = FieldOff(U, "_currentCategory");
            VD.mLoadCat = FindMethod(U, "LoadCategory", 1);
            VD.offCatDef = FieldOff(C, "<Category>k__BackingField");
            VD.catType = TypeObj(C);
            VD.viewOk[VV_CAT] = VD.offCurCat && VD.mLoadCat && VD.offCatDef && VD.catType;
            VD.viewType[VV_CAT] = TypeObj(U);
        }
        if (Um && Ui) {
            VD.offUpModalItem = FieldOff(Um, "_upgradable");
            VD.offUpItemDef = FieldOff(Ui, "UpgradeDefinition");
            VD.mUpShow = FindMethod(Um, "Show", 1);
            VD.mUpHide = FindMethod(Um, "Hide", 0);
            VD.upItemType = TypeObj(Ui);
            VD.viewOk[VV_UPMODAL] = VD.offUpModalItem && VD.offUpItemDef && VD.mUpShow && VD.mUpHide && VD.upItemType;
            VD.viewType[VV_UPMODAL] = TypeObj(Um);
        }
        if (Ch) {
            VD.mCheatShow = FindMethod(Ch, "Show", 0);
            VD.mCheatHide = FindMethod(Ch, "Hide", 0);
            VD.viewOk[VV_CHEAT] = VD.mCheatShow && VD.mCheatHide;
            VD.viewType[VV_CHEAT] = TypeObj(Ch);
        }
        if (Sm && Pg) {
            VD.offSmItem = FieldOff(Sm, "_itemDef");
            VD.offSmCount = FieldOff(Sm, "_count");
            VD.mSmSet = FindMethod(Sm, "SetItem", 3);
            VD.mSmCancel = FindMethod(Sm, "Cancel", 0);
            VD.offPageItem = FieldOff(Pg, "_item");
            VD.offPageSpawner = FieldOff(Pg, "_spawnerDef");
            VD.pageType = TypeObj(Pg);
            VD.viewOk[VV_SPAWN] = VD.offSmItem && VD.offSmCount && VD.mSmSet && VD.mSmCancel && VD.offPageItem && VD.offPageSpawner && VD.pageType;
            VD.viewType[VV_SPAWN] = TypeObj(Sm);
        }
        if (Em) {
            VD.mEmptyShow = FindMethod(Em, "Show", 0);
            VD.mEmptyClose = FindMethod(Em, "Close", 1);
            VD.viewOk[VV_EMPTY] = VD.mEmptyShow && VD.mEmptyClose;
            VD.viewType[VV_EMPTY] = TypeObj(Em);
        }
        if (Rx && Sl) {
            VD.offExtractSlider = FieldOff(Rx, "_amountSlider");
            VD.offSliderValue = FieldOff(Sl, "m_Value");
            VD.mSliderSet = FindMethod(Sl, "set_value", 1);
            VD.viewOk[VV_SLIDER] = VD.offExtractSlider && VD.offSliderValue && VD.mSliderSet;
            VD.viewType[VV_SLIDER] = TypeObj(Rx);
        }
        // the item spawner's filter buttons and view buttons
        if (Il2CppClass* I = FindClass(is, "ItemSpawner")) {
            VD.offTypeFilter = FieldOff(I, "_typeFilter");
            VD.mSetFilter = FindMethod(I, "set_TypeFilter", 1);
            VD.offDirMode = FieldOff(I, "_currentDirectoryMode");
            VD.mSetDirMode = FindMethod(I, "set_CurrentDirectoryMode", 1);
            VD.viewOk[VV_FILTER] = VD.offTypeFilter && VD.mSetFilter;
            VD.viewOk[VV_DIRMODE] = VD.offDirMode && VD.mSetDirMode;
            VD.viewType[VV_FILTER] = VD.viewType[VV_DIRMODE] = TypeObj(I);
        }
        if (Il2CppClass* Fw = FindClass(is, "ItemSpawnerFillWithModal")) {  // "fill with": its contents follow the item page
            VD.mFillShow = FindMethod(Fw, "Show", 0);
            VD.mFillClose = FindMethod(Fw, "Close", 1);
            VD.viewOk[VV_FILL] = VD.mFillShow && VD.mFillClose;
            VD.viewType[VV_FILL] = TypeObj(Fw);
        }
        Il2CppClass *Fv = FindClass("Footlong.VendOS.FivR", "FivR"), *Fc = FindClass("Footlong.VendOS.FivR", "HighFiveCounter"), *Tm = FindClass("TMPro", "TMP_Text");
        if (Fv && Fc && Tm && !TEST_SWITCH("HIFIVE_OFF")) {
            VD.offFives = FieldOff(Fc, "_counter"), VD.offFiveText = FieldOff(Fc, "_counterText"), VD.offFivr = FieldOff(Fc, "_hiFivR");
            VD.offSlap = FieldOff(Fv, "_highFiveFMODEvent");
            VD.mFiveText = FindMethod(Tm, "set_text", 1);
            VD.viewOk[VV_FIVE] = VD.offFives && VD.offFiveText && VD.offFivr && VD.offSlap && VD.mFiveText;
            VD.viewType[VV_FIVE] = TypeObj(Fc);
        }
        for (int k = 1; k < VV_KINDS; k++) VD.viewsOk |= VD.viewOk[k] = VD.viewOk[k] && VD.viewType[k];
    }
    LOG("vending machines (vview): UpgradR's category %s, its pop-ups %s/%s, the spawn pop-up %s, the empty pop-up %s, the Recyclr's amount %s",
        VD.viewOk[VV_CAT] ? "shared" : "not shared", VD.viewOk[VV_UPMODAL] ? "shared" : "not shared", VD.viewOk[VV_CHEAT] ? "shared" : "not shared",
        VD.viewOk[VV_SPAWN] ? "shared" : "not shared", VD.viewOk[VV_EMPTY] ? "shared" : "not shared", VD.viewOk[VV_SLIDER] ? "shared" : "not shared");
    LOG("vending machines (vview): FivR's high fives %s", VD.viewOk[VV_FIVE] ? "shared" : "not shared");
    LOG("vending machines (vview): the item spawner's filter %s, its sorting %s, the fill-with pop-up %s", VD.viewOk[VV_FILTER] ? "shared" : "not shared",
        VD.viewOk[VV_DIRMODE] ? "shared" : "not shared", VD.viewOk[VV_FILL] ? "shared" : "not shared");
    if (VD.buttonsOk && !TEST_SWITCH("VROWKEY_OFF")) {  // rowkey: the rows of the lists, and what tells them apart
        struct { const char *ns, *cls, *field; uint8_t how; } R[] = {
            {is, "ItemSpawnerItem", "_entryName", 1},             // the item spawner's folders and items
            {is, "VaultListItem", "_buttonText", 4},              // saved things (select, delete)
            {is, "VaultObjectButton", "_itemName", 1},
            {"Footlong.VendOS.UpgradR", "UpgradableItem", "UpgradeDefinition", 2},
            {"Footlong.VendOS.UpgradR", "UpgradableCategory", "<Category>k__BackingField", 2},
            {"Footlong.VendOS.Home", "AppLauncher", "_app", 3},  // the home screen's apps
            {"Footlong.VendOS.WienRpedia", "FeaturedTagButton", "_tag", 1},
            {"Footlong.VendOS.WienRpedia", "TagPagePageButton", "_page", 2},
        };
        if (Il2CppClass* T = FindClass("TMPro", "TMP_Text")) VD.mTmpText = FindMethod(T, "get_text", 0);
        for (auto& r : R) {
            Il2CppClass* k = FindClass(r.ns, r.cls);
            size_t off = k ? FieldOff(k, r.field) : 0;
            if (off && (r.how != 4 || VD.mTmpText)) VD.rows.push_back({TypeObj(k), off, r.how});
        }
    }
    LOG("vending machines: a button in a list is known by its row (%d of 8 kinds of row) (rowkey)", (int)VD.rows.size());
    VD.Armory = NestedIn(is, "ItemSpawner", "ArmoryAppState");
    VD.Vault = NestedIn(is, "ItemSpawner", "VaultAppState");
    Il2CppClass *I = FindClass(is, "ItemSpawner"), *P = FindClass(is, "ItemSpawnerFolderProvider"), *D = NestedIn(is, "ItemSpawnerFolderProvider", "Directory"),
                *F = FindClass("Footlong.Content", "ItemSpawnerDef");
    if (VD.Armory && I && P && D && F) {
        VD.offArDir = FieldOff(VD.Armory, "<Directory>k__BackingField");
        VD.offArItem = FieldOff(VD.Armory, "<Item>k__BackingField");
        VD.mArCtor = FindMethod(VD.Armory, ".ctor", 2);
        VD.offProvider = FieldOff(I, "_currentDirectoryProvider");
        VD.mRoot = FindMethod(P, "get_RootDirectory", 0);
        VD.offDirFolder = FieldOff(D, "_folder");
        VD.offDirKids = FieldOff(D, "<ChildDirectories>k__BackingField");
        VD.offDirItems = FieldOff(D, "<ChildItems>k__BackingField");
        VD.offDefName = FieldOff(F, "_itemName");
        VD.armoryOk = VD.offArDir && VD.offArItem && VD.mArCtor && VD.offProvider && VD.mRoot && VD.offDirFolder && VD.offDirKids && VD.offDirItems && VD.offDefName;
    }
    if (VD.Vault) {
        VD.offVaType = FieldOff(VD.Vault, "<FileType>k__BackingField");
        VD.offVaName = FieldOff(VD.Vault, "<FileName>k__BackingField");
        VD.mVaCtor = FindMethod(VD.Vault, ".ctor", 2);
        VD.vaultOk = VD.offVaType && VD.offVaName && VD.mVaCtor;
    }
    LOG("vending machines: screen %s, item pages %s, saved things %s, tray and chute %s, scrolling %s, screen on %s", VD.ok ? "shared" : "not shared",
        VD.armoryOk ? "shared" : "not shared", VD.vaultOk ? "shared" : "not shared", VD.timersOk ? "shared" : "not shared",
        VD.scrollOk ? "shared (one at a time)" : "not shared", VD.menuOk ? "for both" : "for each on their own");
    LOG("vending machines: screen off when nobody's at it %s, a sliding list %s", VD.askSensor ? "by the game's own rule" : "by the distance alone",
        VD.grabStops ? "stops for both when grabbed" : "can't be grabbed till it stops");
    LOG("vending machines: the other apps' pages %s, buttons pressed %s (93)", VD.textOk ? "shared" : "not shared",
        VD.buttonsOk ? (VD.reactiveType ? "shown at the friend's, with their sound" : "shown at the friend's, without sound") : "not shown");
}

struct VendoPage {  // what a screen shows
    std::string app;
    uint8_t kind = VS_NONE, file = 0;
    uint32_t dir = 0, item = 0;
    std::string name;
    bool operator==(const VendoPage& o) const {
        return app == o.app && kind == o.kind && file == o.file && dir == o.dir && item == o.item && name == o.name;
    }
};
// ==== who was here first ====
static struct {
    bool known = false, mine = false, asked = false;
    int player = 0;                             // the number of whoever it is
    uint32_t scene = 0, with = 0;
    double since = -1, askedAt = -1e9;
    struct { bool is = false; uint32_t scene = 0; double secs = 0, at = 0; } heard[kMaxPlayers];  // per friend: how long they've been there
} g_keeper;
static bool KeeperKnown() { return g_keeper.known; }
static bool KeepsPlace() { return g_keeper.known ? g_keeper.mine : LeadsHere(); }
static bool TheirsFirst(int player) {  // both say something else at once: is it player's?
    return !KeepsPlace() && (!g_keeper.known || player == g_keeper.player || player < MyNumber());
}
static void KeeperFrame(double now, bool together) {
    static const bool off = TEST_SWITCH("SHOPFIRST_OFF");
    EachFriend([&] { if (g_remote.sceneHash != g_keeper.heard[g_who].scene) g_keeper.heard[g_who].is = false; });  // they left: it counts anew
    if (!together) {
        if (PeerLive() && g_remote.sceneHash && GroupSession()) g_keeper.known = false;  // they're somewhere else: asked again when they come
        return;
    }
    const bool lead = LeadsHere();  // the lowest number there asks and decides: with two that's the host
    if (off) { g_keeper.known = true, g_keeper.mine = lead; return; }
    if (g_keeper.scene != g_remote.sceneHash || g_keeper.with != SessionsHere() || g_keeper.since != g_sceneSince) {
        g_keeper.known = false;
        g_keeper.scene = g_remote.sceneHash, g_keeper.with = SessionsHere(), g_keeper.since = g_sceneSince, g_keeper.askedAt = -1e9;
        g_keeper.asked = true;
    }
    bool all = true;
    EachFriend([&] { if (FriendHere()) all &= g_keeper.heard[g_who].is && g_keeper.heard[g_who].scene == g_keeper.scene; });
    Wr w;
    w.u8(56);
    if (lead && g_keeper.asked && all) {
        const double mine = now - g_sceneSince;
        double most = mine + 3.0;
        int who = MyNumber();
        EachFriend([&] {
            const auto& h = g_keeper.heard[g_who];
            if (FriendHere() && h.secs + (now - h.at) > most) most = h.secs + (now - h.at), who = TheirNumber();
        });
        g_keeper.asked = false;
        g_keeper.known = true, g_keeper.player = who, g_keeper.mine = who == MyNumber();
        w.u8(5), w.u32(g_keeper.scene), w.u8((uint8_t)who);
        MsgSend(w.s);
        static int logs = 0;
        if (LogMore(logs, 40)) LOG("place: %s first (you %.0f s ago, your friend %.0f s): its shops and screens stay as they are there", g_keeper.mine ? "you were here" : "your friend was here", mine, g_keeper.mine ? 0.0 : most);
    } else if (!g_keeper.known && now - g_keeper.askedAt > (lead && g_keeper.askedAt < 0 ? 0.0 : 1.0)) {
        const bool first = g_keeper.askedAt < 0;
        g_keeper.askedAt = now;
        if (lead && first) return;  // theirs is on its way
        if (lead) w.u8(6);
        else w.u8(4), w.u32(g_keeper.scene), w.f((float)(now - g_sceneSince));
        MsgSend(w.s);
    }
}

struct VendoTimer { float sentEnd = 0, theirEnd = 0; double sent = -1e9; };  // ends in this game's time
struct VendoScroll {  // one list on its screen, known by its name (and order among the same names)
    GcHandle h;
    int kind;            // 0 ScrollRect, 1 LoopScrollRect
    uint32_t key;
    uint8_t axes;        // the ways it can be scrolled now: 1 sideways, 2 up and down
    double axesAt;       // since when
    float at[2];         // where it was last seen or put (0 sideways, 1 up and down)
    double movedAt, putAt;
    int owner;           // who scrolls it: a player's number, or -1
    double ownerAt;      // when they last said so
    uint16_t stroke;     // yours are counted
    float sent[2];
    double sentAt;
    bool follow, final;  // it moves to where the friend has it; final: they've stopped there
    bool theirCoast, sentCoast;  // the owner's finger is off it, it only slides on: theirs as last heard, yours as last sent
    double since;                // (for the log) your finger is on it since; words of the friend's that came meanwhile
    int heard;
    int clash;                   // host: their stroke that came while your own finger was on it, or -1
    int beatenBy;                // their stroke you grabbed out of the slide (what's still on its way of it is old), or -1
    uint16_t theirStroke;
    uint8_t toAxes;
    float to[2], cur[2], base[2];  // base: where it was before they began
    double toAt, holdTil;
};
// VSF_COAST (with VSF_HELD): the owner's finger is off it, it only slides on after their swipe; who grabs it now stops it for both
enum { VSF_HELD = 1, VSF_FINAL = 2, VSF_RELEASE = 4, VSF_NOPOS = 8, VSF_CATCHUP = 16, VSF_COAST = 32, VSF_PRESS = 64, VSF_VIEW = 128 };
struct VendoScrollMsg { Vec3 pos; uint32_t key; float p[2]; uint32_t rev; uint8_t player, axes, flags; uint16_t stroke; double at; };
struct VendoSeen { uint32_t key; uint8_t axes; float p[2]; };
static bool VendoAllOn() {
    static const bool off = TEST_SWITCH("VENDOALL_OFF");
    return !off;
}
struct VendoHere {
    GcHandle h;
    Vec3 pos;
    uint32_t rev;
    VendoPage page;       // as last seen, sent or received
    GcHandle state;       // the AppState object it was read from (a new page: a new object)
    bool known, waiting;  // `page` is the friend's, and can't be shown yet
    bool own;             // you're in the settings: this screen is only yours (`page`: what's shared meanwhile)
    double since, tried;
    VendoTimer timer[2];  // tray, chute
    std::vector<VendoScroll> scrolls;
    double scrollsAt;     // when they were last looked for
    double scrollTil, scrollFrame, turnedAt;  // lists looked at till then, also from afar; last frame; page turned
    std::vector<VendoSeen> seen;       // where its lists are, for a friend who comes later
    std::vector<VendoScrollMsg> want;  // where the friend's are, that can't be scrolled here yet
    bool scrollTold;
    GcHandle sensor;      // turns its screen on when you come near (only the Hub's have one)
    bool sensorLooked, atIt, held;  // atIt: you're near it; held: on because of the friend
    float exitWas;        // the sensor's own _sqrExitDistance, while held
    bool shut = false;    // the host doesn't let you use it
    GcHandle volume = 0;  // ...and the box before it that switches its screen on too (VendoVolume)
    float exitOpen = 0, openWas[3] = {};  // ...the sensor's own _sqrExitDistance, meanwhile, and its three others
    bool angleWas;        // and its _useViewAngle
    double askedAt;       // when the game's rule was last asked whether you're at it
    uint8_t atItTold, theirs[4];    // what the others last heard; who else is near, by player number
    struct Button { GcHandle h; uint32_t key; bool down, row; uint32_t name; bool inside = false; };  // a button on its screen, known by its name and its parent's (row: and its list row's)
    std::vector<Button> buttons;
    double buttonsAt;                                 // when they were last looked for
    double buttonsLook = -1e9;                        // when it was last asked whether that's needed (SelectablesNow)
    uint64_t buttonsNews = 0;
    std::vector<std::pair<GcHandle, double>> shown;   // the friend's presses shown here, back as they were then
    struct View { GcHandle h; uint8_t kind; bool seen, open, dirty; uint32_t val; float f; uint16_t seq; double appliedAt, sentAt; };
    std::vector<View> views;  // what its apps show that isn't a page (vview), one of each kind
    double viewsAt;
    int viewStep = 0;         // the kind looked for next (0: not looking)
    // the whole screen, compared now and then (VENDOALL_OFF)
    double osAt = 0, touchedAt = 0, checkAt = 0, repairedAt = -1e9;  // its screen started; you last changed it; last told how it is; last put right
    int diff = 0, repairs = 0;
    struct Press { GcHandle h; uint32_t key; };
    std::vector<Press> pressing;  // buttons that are down, and what they were as they went down
};
static std::vector<VendoHere> g_vendos;
struct VendoMsg { uint32_t rev; Vec3 pos; bool timers; float left[2]; uint8_t player, menu; VendoPage page; double at; bool no; };  // no: from a guest who may not use it
static std::vector<VendoMsg> g_vendoMsgs;  // received, not handled yet
static std::vector<VendoScrollMsg> g_vendoScrollMsgs;
static uint32_t g_vendoPeer = 0;           // the friend's session the numbers are about
static bool g_vendoTogether = false;

static Il2CppObject* VendoOs(const VendoHere& v) {  // its screen, once it has started
    Il2CppObject* o = il2cpp_gchandle_get_target(v.h);
    Il2CppObject* os = UAlive(o) ? RefAt(o, VD.offOs) : nullptr;
    if (!UAlive(os) || (VD.offReady && !*(bool*)((char*)os + VD.offReady))) return nullptr;
    return RefAt(os, VD.offState) ? os : nullptr;
}
static std::string AppName(Il2CppObject* app) { return UAlive(app) ? ManagedToUtf8((Il2CppString*)RefAt(app, VD.offAppName)) : std::string(); }
static uint32_t SpawnerDefHash(Il2CppObject* def) {
    return UAlive(def) ? Fnv(ManagedToUtf8((Il2CppString*)RefAt(def, VD.offDefName)).c_str()) ^ ObjNameHash(def) : 0;
}
static uint32_t FolderHash(Il2CppObject* dir) {
    Il2CppObject* f = RefAt(dir, VD.offDirFolder);
    return UAlive(f) ? ObjNameHash(f) : 0;
}

static VendoPage ReadPage(Il2CppObject* os) {
    VendoPage p;
    Il2CppObject* st = RefAt(os, VD.offState);
    p.app = AppName(RefAt(st, VD.offStApp));
    Il2CppObject* s = RefAt(st, VD.offStState);
    Il2CppClass* k = s ? il2cpp_object_get_class(s) : nullptr;
    if (k && k == VD.Armory && VD.armoryOk) {
        p.dir = RefAt(s, VD.offArDir) ? FolderHash(RefAt(s, VD.offArDir)) : 0;
        p.item = SpawnerDefHash(RefAt(s, VD.offArItem));
        if (p.dir || p.item) p.kind = VS_ARMORY;
    } else if (k && k == VD.Vault && VD.vaultOk) {
        p.kind = VS_VAULT;
        p.file = (uint8_t)*(int*)((char*)s + VD.offVaType);
        p.name = ManagedToUtf8((Il2CppString*)RefAt(s, VD.offVaName));
    } else if (k && VD.textOk) {
        if (const VendoApi::TextState* t = TextStateOf(k, true)) {  // which class in `dir`, its text in `name`
            p.kind = VS_TEXT;
            p.dir = t->hash;
            p.name = ManagedToUtf8((Il2CppString*)RefAt(s, t->off));
        }
    }
    return p;
}

// The folder and the item a page of the friend's is about, in this game's lists
static bool FindOnShelves(Il2CppObject* spawner, uint32_t dir, uint32_t item, Il2CppObject** dirOut, Il2CppObject** itemOut) {
    Il2CppObject* prov = RefAt(spawner, VD.offProvider);
    Il2CppObject* root = prov ? SafeInvoke(VD.mRoot, prov, nullptr, "reading the vendo's folders") : nullptr;
    if (!root) return false;
    std::vector<Il2CppObject*> todo = {root};  // nothing here makes objects: none moves or goes away meanwhile
    for (size_t i = 0; i < todo.size() && i < 2000; i++) {
        if (dir && !*dirOut && FolderHash(todo[i]) == dir) *dirOut = todo[i];
        int n = 0;
        Il2CppObject* list = RefAt(todo[i], VD.offDirItems);
        ListAt(list, 0, &n);
        for (int k = 0; item && !*itemOut && k < n; k++) {
            Il2CppObject* d = ListAt(list, k, &n);
            if (SpawnerDefHash(d) == item) *itemOut = d;
        }
        if ((!dir || *dirOut) && (!item || *itemOut)) return true;
        list = RefAt(todo[i], VD.offDirKids);
        ListAt(list, 0, &n);
        for (int k = 0; k < n; k++)
            if (Il2CppObject* c = ListAt(list, k, &n)) todo.push_back(c);
    }
    return false;
}

static bool InSettings(Il2CppObject* os) {
    Il2CppObject* app = os && VD.Config ? RefAt(RefAt(os, VD.offState), VD.offStApp) : nullptr;
    return UAlive(app) && il2cpp_object_get_class(app) == VD.Config;
}
static bool SettingsTogether() {
    static const bool on = !TEST_SWITCH("CONFIGGO_OFF");
    return on;
}
// The page as it's told: of the settings only that you're there, never which part of them
static VendoPage ToldPage(const VendoHere& v, Il2CppObject* os) {
    if (!v.own) return ReadPage(os);
    VendoPage p;
    p.app = AppName(SettingsTogether() ? RefAt(RefAt(os, VD.offState), VD.offStApp) : RefAt(os, VD.offHome));  // off: the page it began with
    return p;
}
static void RememberState(VendoHere& v, Il2CppObject* os) {
    FreeHandle(v.state);
    v.state = il2cpp_gchandle_new(RefAt(os, VD.offState), false);
}

// Show the friend's page here
static bool ShowPage(VendoHere& v, Il2CppObject* os, bool last) {
    const VendoPage& p = v.page;
    Il2CppObject *app = nullptr, *list = RefAt(os, VD.offApps);
    int n = 0;
    ListAt(list, 0, &n);
    for (int i = 0; i < n && !app; i++) {
        Il2CppObject* a = ListAt(list, i, &n);
        if (UAlive(a) && AppName(a) == p.app) app = a;
    }
    if (!app && AppName(RefAt(os, VD.offHome)) == p.app) app = RefAt(os, VD.offHome);
    if (!UAlive(app)) return false;
    Il2CppObject* state = nullptr;
    bool found = true;
    if (p.kind == VS_ARMORY && VD.armoryOk) {
        Il2CppObject *dir = nullptr, *item = nullptr;
        found = FindOnShelves(app, p.dir, p.item, &dir, &item);
        if (found && (state = il2cpp_object_new(VD.Armory))) {
            void* a[2] = {dir, item};
            if (!SafeCall(VD.mArCtor, state, a, "opening a vendo page")) state = nullptr;
        }
    } else if (p.kind == VS_VAULT && VD.vaultOk && (state = il2cpp_object_new(VD.Vault))) {
        int file = p.file;
        void* a[2] = {&file, p.name.empty() ? nullptr : (void*)il2cpp_string_new(p.name.c_str())};
        if (!SafeCall(VD.mVaCtor, state, a, "opening a vendo page")) state = nullptr;
    } else if (p.kind == VS_TEXT && VD.textOk) {
        const VendoApi::TextState* t = nullptr;
        for (auto& c : VD.texts)
            if (c.hash == p.dir && c.off) t = &c;
        if (t && (state = il2cpp_object_new(t->k))) {
            Il2CppString* text = p.name.empty() ? nullptr : il2cpp_string_new(p.name.c_str());
            void* a[1] = {text};
            if (t->ctor) {
                if (!SafeCall(t->ctor, state, a, "opening a vendo page")) state = nullptr;
            } else
                StoreRef(state, (char*)state + t->off, (Il2CppObject*)text);
        }
        static int logs = 0;
        if (LogMore(logs, 10)) NLOG("vendo: your friend's page in %s is \"%s\": %s (93)", p.app.c_str(), p.name.c_str(), state ? "open here too" : "not known here, its first page");
    }
    Il2CppObject* now = RefAt(RefAt(os, VD.offState), VD.offStApp);
    if (!found && now == app && !last) return false;  // the app is open; its page follows
    void* a[2] = {app, state};
    GcHandle keep = state ? il2cpp_gchandle_new(state, true) : 0;
    SafeCall(VD.mNavigate, os, a, "turning a vendo's page");
    FreeHandle(keep);
    RememberState(v, os);
    return found;
}

static void SendVendo(const VendoHere& v) {
    Wr w;
    w.u8(NM_VENDO);
    w.u32(0);
    w.u32(v.rev);
    w.u32(g_netLevel);
    w.f(v.pos.x), w.f(v.pos.y), w.f(v.pos.z);
    w.str(v.page.app);
    w.u8(v.page.kind);
    w.u8(v.page.file);
    w.u32(v.page.dir);
    w.u32(v.page.item);
    w.str(v.page.name);
    MsgSend(w.s);
}

// Host: the Hub's vendos are yours alone while the guest who sent this may not use your storage and money
static bool GuestMayStore();    // hostset.inc
static bool HostLetsStorage();  // hostset.inc
static bool VendoGuestOn() { static const bool off = TEST_SWITCH("VENDOGUEST_OFF"); return !off; }
static bool VendoBarred() { return VendoGuestOn() && g_cfg.mode == Config::HOST && R.Hub && InHub() && !GuestMayStore(); }  // g_who
static bool VendoRefused(const Vec3& at, const char* what) {
    if (!VendoBarred()) return false;
    static int logs = 0;
    if (LogMore(logs, 30)) LOG("134: player %d %s at your vendo (%.1f, %.1f, %.1f), which is yours alone now: nothing changes here", g_who + 1, what, at.x, at.y, at.z);
    return true;
}

static void OnVendoMsg(Rd& r, uint8_t type, uint32_t rev) {  // NetOnMessage: about the level we're in
    VendoMsg m = {};
    m.rev = rev;
    m.pos.x = r.f(), m.pos.y = r.f(), m.pos.z = r.f();
    m.timers = type == NM_VENDO_OPEN;
    if (m.timers) {
        m.left[0] = r.f(), m.left[1] = r.f();
        m.player = r.u8() & 3;
        m.menu = r.u8();
    } else {
        m.page.app = r.str();
        m.page.kind = r.u8();
        m.page.file = r.u8();
        m.page.dir = r.u32();
        m.page.item = r.u32();
        m.page.name = r.str();
    }
    m.player = (uint8_t)TheirNumber();  // who sent it, not who they say they are
    m.at = NowSec();
    if (r.bad || !SaneF(m.pos.x) || !SaneF(m.pos.y) || !SaneF(m.pos.z) || g_vendoMsgs.size() > 200) return;
    m.no = m.timers ? VendoBarred() : VendoRefused(m.pos, "turned a page");
    g_vendoMsgs.push_back(m);
}

static void OnVendoScroll(Rd& r) {
    VendoScrollMsg m = {};
    m.pos.x = r.f(), m.pos.y = r.f(), m.pos.z = r.f();
    m.key = r.u32();
    m.p[0] = r.f(), m.p[1] = r.f();
    m.rev = r.u32();
    m.player = r.u8();
    m.stroke = r.u16();
    m.axes = r.u8() & 3;
    m.flags = r.u8();
    m.at = NowSec();
    m.player = (uint8_t)TheirNumber();  // who sent it, not who they say they are
    if (r.bad || !SaneF(m.pos.x) || !SaneF(m.pos.y) || !SaneF(m.pos.z) || !SaneF(m.p[0]) || !SaneF(m.p[1])) return;
    if (VendoRefused(m.pos, (m.flags & VSF_PRESS) ? "pressed a button" : "moved a list or changed the screen")) return;
    if (g_vendoScrollMsgs.size() >= 128) g_vendoScrollMsgs.erase(g_vendoScrollMsgs.begin());
    g_vendoScrollMsgs.push_back(m);
}

static void ForgetScrolls(VendoHere& v) {
    for (auto& s : v.scrolls) FreeHandle(s.h);
    v.scrolls.clear();
}
static Il2CppObject* VendoGo(Il2CppObject* c) { return UAlive(c) ? CallObj0(H.mCompGameObject, c) : nullptr; }
static int VendoMe() { return MyNumber(); }
static float InList(float p) { return p < 0 ? 0 : p > 1 ? 1 : p; }

// One way of a list at a time
static uint8_t ListAxes(const VendoScroll& s, Il2CppObject* o) {
    if (!VD.oneScrolls) return 3;
    auto yes = [&](const MethodInfo* m) { return ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(m))(o, m); };
    if (!yes(VD.mActive)) return 0;
    uint8_t axes = 0;
    for (int a = 0; a < 2; a++)
        if (*(bool*)((char*)o + VD.offAxOn[s.kind][a]) && yes(VD.mNeeded[s.kind][a])) axes |= 1 << a;
    return axes;
}
static float ReadAxis(const VendoScroll& s, Il2CppObject* o, int a) {
    const MethodInfo* m = VD.mAxGet[s.kind][a];
    float p = ((float (*)(Il2CppObject*, const MethodInfo*))MethodPtr(m))(o, m);
    return SaneF(p) ? p : s.at[a];
}
static void PutAxis(VendoScroll& s, Il2CppObject* o, int a, float p, double now) {
    const MethodInfo* m = VD.mAxSet[s.kind][a];
    ((void (*)(Il2CppObject*, float, const MethodInfo*))MethodPtr(m))(o, VD.oneScrolls ? InList(p) : p, m);
    s.at[a] = ReadAxis(s, o, a);
    s.putAt = now;
}
static void StopScroll(VendoScroll& s, Il2CppObject* o) {  // the finger that's on it here counts no more
    if (VD.oneScrolls) *(bool*)((char*)o + VD.offDrag[s.kind]) = false;  // OnDrag does nothing then
    SafeInvoke(VD.mScrStop[s.kind], o, nullptr, "stopping a vendo's list");
}

// The lists on a vendo's screen, also those of apps that aren't open
static bool VendoLookTurn(double now) {
    static double last = -1e9;
    if (now >= last && now - last < 0.004) return false;
    last = now;
    return true;
}
static void FindScrolls(VendoHere& v) {
    std::vector<VendoScroll> old;
    old.swap(v.scrolls);
    Il2CppObject* go = VendoGo(il2cpp_gchandle_get_target(v.h));
    std::unordered_map<uint32_t, uint32_t> same;
    for (int k = 0; k < 2 && UAlive(go); k++) {
        void* arr = GetComponentsDeep(go, VD.scrollType[k]);
        uint32_t n = arr ? il2cpp_array_length(arr) : 0;
        for (uint32_t i = 0; i < n && v.scrolls.size() < 32; i++) {
            Il2CppObject* c = (Il2CppObject*)ArrayAt(arr, i);
            if (!UAlive(c)) continue;
            uint32_t h = ObjNameHash(VendoGo(c)) * 31u + (uint32_t)k;
            uint32_t key = h + same[h]++ * 0x9E3779B1u;
            VendoScroll s = {};
            for (auto& o : old)
                if (o.h && il2cpp_gchandle_get_target(o.h) == c) s = o, o.h = 0;
            if (!s.h) {
                s.h = il2cpp_gchandle_new(c, false);
                s.kind = k;
                s.axesAt = s.movedAt = s.putAt = s.sentAt = -1e9;
                s.owner = -1;
                s.beatenBy = s.clash = -1;
                if (!VD.oneScrolls)
                    for (int a = 0; a < 2; a++) s.at[a] = ReadAxis(s, c, a);
            }
            s.key = key;
            v.scrolls.push_back(s);
        }
    }
    for (auto& o : old) FreeHandle(o.h);
}

static void SendScroll(const VendoHere& v, uint32_t key, uint8_t axes, const float* p, uint16_t stroke, uint8_t flags) {
    Wr w;
    w.u8(NM_VSCROLL);
    w.u32(0);
    w.u32(0);
    w.u32(g_netLevel);
    w.f(v.pos.x), w.f(v.pos.y), w.f(v.pos.z);
    w.u32(key);
    w.f(VD.oneScrolls ? InList(p[0]) : p[0]), w.f(VD.oneScrolls ? InList(p[1]) : p[1]);
    w.u32(v.rev);
    w.u8((uint8_t)VendoMe());
    w.u16(stroke);
    w.u8(axes);
    w.u8(flags);
    MsgSend(w.s);
}

static void SeenAt(VendoHere& v, uint32_t key, uint8_t axes, const float* p) {
    for (auto& s : v.seen)
        if (s.key == key) {
            s = {key, axes, {InList(p[0]), InList(p[1])}};
            return;
        }
    if (v.seen.size() < 32) v.seen.push_back({key, axes, {InList(p[0]), InList(p[1])}});
}
static void DropWant(VendoHere& v, uint32_t key) {
    for (size_t i = v.want.size(); i-- > 0;)
        if (v.want[i].key == key) v.want.erase(v.want.begin() + i);
}
// Its page was turned: the game shows the lists of the new one from the top
static void ForgetPlaces(VendoHere& v, double now) {
    v.seen.clear();
    v.want.clear();
    for (auto& s : v.scrolls) s.owner = -1, s.follow = false;
    v.turnedAt = now;
}

static void ScrollTo(VendoScroll& s, const float* p, uint8_t axes, bool final, double now) {
    for (int a = 0; a < 2; a++) {
        s.to[a] = VD.oneScrolls ? InList(p[a]) : p[a];
        if (!s.follow) s.cur[a] = s.at[a];
    }
    s.toAxes = axes;
    s.follow = true;
    s.final = final;
    s.toAt = now;
}

// Your own finger always moves the list here, at once, also while the friend scrolls it
static bool ScrollFree() {
    static const bool off = TEST_SWITCH("SCROLLFREE_OFF");
    return !off && VD.grabStops;
}
// The friend scrolled a list, or stopped
static void TakeScroll(VendoHere& v, const VendoScrollMsg& m, double now) {
    if (m.rev < v.rev && VD.oneScrolls) return;  // about a page that's gone
    VendoScroll* s = nullptr;
    for (auto& c : v.scrolls) if (c.key == m.key) s = &c;
    Il2CppObject* o = s ? il2cpp_gchandle_get_target(s->h) : nullptr;
    if (!UAlive(o)) s = nullptr;
    if (m.flags & VSF_NOPOS) {  // they gave way to you: it's where it was before
        if (s && s->owner == m.player) {
            s->owner = -1;
            ScrollTo(*s, s->base, s->toAxes, true, now);
            SeenAt(v, m.key, s->toAxes, s->base);
        }
        return;
    }
    for (int a = 0; a < 2; a++) {
        static int logs = 0;
        if ((m.axes >> a & 1) && (m.p[a] < -0.05f || m.p[a] > 1.05f) && VD.oneScrolls && LogMore(logs, 5))
            LOG("vendo: a scroll position outside the list (%.2f) was put at its end", m.p[a]);
    }
    if (!s || (m.flags & VSF_CATCHUP) || v.waiting || !(s->axes & m.axes)) {  // it can't be scrolled here yet
        DropWant(v, m.key);
        if (v.want.size() < 32) v.want.push_back(m);
        return;
    }
    if (s->beatenBy >= 0 && m.stroke == (uint16_t)s->beatenBy && m.player != VendoMe()) return;  // sent before they heard you grabbed it
    bool held = (m.flags & VSF_HELD) && VD.oneScrolls;
    bool fingerHere = VD.oneScrolls && *(bool*)((char*)o + VD.offDrag[s->kind]);
    if (ScrollFree() && s->owner == VendoMe() && fingerHere) {
        if (VendoMe() < m.player) s->clash = m.stroke;
        s->heard++;
        return;
    }
    if (VD.grabStops && s->owner == VendoMe() && held) {
        if (m.flags & VSF_COAST) {  // theirs only slid on (sent before they heard you have it)
            if (fingerHere) return;
        } else if (!fingerHere) {   // yours slides on after your swipe, and their finger is on it: it stops
            s->owner = -1;
            StopScroll(*s, o);
            static int logs = 0;
            if (LogMore(logs, 10)) NLOG("vendo: your friend grabbed the list that slid on after your swipe: it stops for both (92)");
        }
    }
    if (s->owner == VendoMe()) {
        if (VendoMe() < m.player) return;
        s->owner = -1;
        if (VD.oneScrolls) {
            StopScroll(*s, o);
            SendScroll(v, s->key, s->axes, s->at, s->stroke, VSF_RELEASE | VSF_NOPOS);
            static int logs = 0;
            if (LogMore(logs, 10)) LOG("vendo: you and your friend scrolled a list at once: the host's counts");
        }
    }
    if (s->owner >= 0 && s->owner != m.player && s->owner < m.player && now - s->ownerAt < 1.0) return;
    if (held && s->owner < 0) {
        for (int a = 0; a < 2; a++) s->base[a] = s->follow ? s->to[a] : s->at[a];
        StopScroll(*s, o);
        static double told = -1e9;
        if (now - told > 10.0) {
            NLOG("vendo: your friend scrolls a list: yours follows, and can't be scrolled here meanwhile");
            told = now;
        }
    }
    s->owner = held ? m.player : -1;
    s->theirCoast = held && (m.flags & VSF_COAST);
    s->theirStroke = m.stroke;
    s->ownerAt = now;
    s->holdTil = 0;
    ScrollTo(*s, m.p, m.axes, !held, now);
    DropWant(v, m.key);
    if (!held) SeenAt(v, m.key, m.axes, m.p);
    if (!held && ScrollFree() && VendoMe() < m.player && s->clash == m.stroke) {  // two fingers, and theirs was off last: said back, or the two places could swap
        s->clash = -1;
        SendScroll(v, s->key, m.axes, m.p, s->stroke, VSF_FINAL);
    }
}

static void ScrollHere(VendoHere& v, VendoScroll& s, Il2CppObject* o, double now, bool together) {
    int me = VendoMe();
    bool drag = VD.oneScrolls && *(bool*)((char*)o + VD.offDrag[s.kind]);
    if (s.owner >= 0 && s.owner != me && drag && (s.theirCoast || ScrollFree()) && VD.grabStops) {
        // their finger is off it and it only slides on: yours stops it, for both, and it's yours
        SafeInvoke(VD.mScrStop[s.kind], o, nullptr, "stopping a vendo's list");
        for (int a = 0; a < 2; a++)
            if (s.axes >> a & 1) s.at[a] = ReadAxis(s, o, a);
        s.owner = me, s.since = now, s.heard = 0;
        if (s.theirCoast) s.beatenBy = s.theirStroke;  // their finger still on it: where it ends up counts again once yours is off
        s.theirCoast = false;
        s.stroke++;
        s.follow = false;
        s.sentAt = -1e9;
        s.movedAt = now;
        DropWant(v, s.key);
        static int logs = 0;
        if (LogMore(logs, 10)) NLOG("vendo: you grabbed a list that slid on after your friend's swipe: it stops for both (92)");
    }
    if (s.owner >= 0 && s.owner != me) {
        if (!drag) return;  // what moved it otherwise: FollowScroll puts it back
        StopScroll(s, o);
        static int logs = 0;
        static double told = -1e9;
        if (now - told > 1.0 && LogMore(logs, 10)) LOG("vendo: your friend scrolls this list: your scrolling is ignored until they stop");
        told = now;
        return;
    }
    float p[2] = {s.at[0], s.at[1]};
    bool moved = false;
    for (int a = 0; a < 2; a++)
        if (s.axes >> a & 1) {
            p[a] = ReadAxis(s, o, a);
            moved |= fabsf(p[a] - s.at[a]) > 0.002f;
        }
    bool mine = s.owner == me;
    if (moved && !mine && !drag) {
        if (s.follow) return;
        bool byItself = VD.oneScrolls ? v.waiting || now - v.turnedAt < 1.0 || now - s.axesAt < 1.0 || now - s.putAt < 0.2 : now - s.putAt < 0.15;
        if (byItself) {
            memcpy(s.at, p, sizeof(p));
            return;
        }
    }
    if (moved) memcpy(s.at, p, sizeof(p)), s.movedAt = now;
    if (!mine) {
        if (!moved && !drag) return;
        mine = true;
        s.owner = me, s.since = now, s.heard = 0;
        s.stroke++;
        s.follow = false;
        s.sentAt = -1e9;
        s.movedAt = now;
        DropWant(v, s.key);
        static double told = -1e9;
        if (now - told > 2.0) {
            NLOG("vendo: you scroll a list (%.2f)", p[s.axes & 2 ? 1 : 0]);
            told = now;
        }
    }
    const float* vel = (const float*)((char*)o + VD.offVel[s.kind]);
    bool coasts = (fabsf(vel[0]) > 1.f || fabsf(vel[1]) > 1.f) && now - s.movedAt < 1.0;
    if (drag || coasts || now - s.movedAt < 0.3) {
        bool coastNow = !drag && VD.grabStops;
        bool differs = fabsf(p[0] - s.sent[0]) > 0.001f || fabsf(p[1] - s.sent[1]) > 0.001f || coastNow != s.sentCoast;
        double wait = !VD.oneScrolls ? 0.1 : differs ? (ScrollFree() ? 0.033 : 0.05) : 0.3;
        if (!together || now - s.sentAt < wait) return;
        s.sentAt = now;
        s.sentCoast = coastNow;
        memcpy(s.sent, p, sizeof(p));
        SendScroll(v, s.key, s.axes, p, s.stroke, VSF_HELD | (coastNow ? VSF_COAST : 0));
        return;
    }
    s.owner = -1;
    memcpy(s.at, p, sizeof(p));
    if (GroupSession()) SendScroll(v, s.key, s.axes, p, s.stroke, VSF_FINAL);
    SeenAt(v, s.key, s.axes, p);
    NLOG("vendo: you stopped scrolling a list at (%.2f), after %.1f s; your friend's finger was on it too: %d word(s) (91)", p[s.axes & 2 ? 1 : 0], now - s.since, s.heard);
}

// A list glides to where the friend has it, and ends exactly there
static void FollowScroll(VendoScroll& s, Il2CppObject* o, double now, float dt) {
    uint8_t axes = s.toAxes & s.axes;
    bool there = true, end = !VD.oneScrolls || (s.final && now - s.toAt > 0.35);
    for (int a = 0; a < 2; a++) {
        if (!(axes >> a & 1)) continue;
        float d = s.to[a] - s.cur[a], was = s.cur[a];
        if (end || fabsf(d) < 0.002f) s.cur[a] = s.to[a];
        else s.cur[a] += d * fminf(1.f, dt * (ScrollFree() ? 22.f : 14.f)), there = false;
        if (s.cur[a] != was || fabsf(ReadAxis(s, o, a) - s.cur[a]) > 0.0005f) PutAxis(s, o, a, s.cur[a], now);
    }
    if (!there || !s.final || now < s.holdTil) return;
    s.follow = false;
    if (!VD.oneScrolls) StopScroll(s, o);
    static double told = -1e9;
    if (now - told > 10.0) {
        NLOG("vendo: your friend stopped scrolling a list at (%.2f): yours is there", s.to[axes & 2 ? 1 : 0]);
        told = now;
    }
}

// Who scrolls a list here sends where it is; the friend's glides there
static void ScrollsFrame(VendoHere& v, bool ready, double now, bool together) {
    float dx = v.pos.x - g_myHeadPos.x, dy = v.pos.y - g_myHeadPos.y, dz = v.pos.z - g_myHeadPos.z;
    bool near = dx * dx + dy * dy + dz * dz < 8.f * 8.f;
    float dt = (float)fmin(now - v.scrollFrame, 0.1);
    v.scrollFrame = now;
    std::vector<VendoScrollMsg> msgs;
    for (size_t i = 0; i < g_vendoScrollMsgs.size();) {
        const VendoScrollMsg& m = g_vendoScrollMsgs[i];
        bool here = fabsf(m.pos.x - v.pos.x) + fabsf(m.pos.y - v.pos.y) + fabsf(m.pos.z - v.pos.z) < 1.0f;
        if (m.flags & VSF_VIEW) {  // ViewsFrame
            i++;
            continue;
        }
        if (here && !(m.flags & VSF_PRESS)) msgs.push_back(m);  // presses: ButtonsFrame
        if (here || now - m.at > 20.0) g_vendoScrollMsgs.erase(g_vendoScrollMsgs.begin() + i);
        else i++;
    }
    if (!msgs.empty()) v.scrollTil = now + 5.0;
    if (!ready || (!near && now > v.scrollTil)) {
        if (!v.scrolls.empty()) ForgetScrolls(v);
        v.scrollsAt = -1e9;
        for (auto& m : msgs) TakeScroll(v, m, now);  // kept for when its screen is there
        return;
    }
    if (now - v.scrollsAt > (v.want.empty() ? 3.0 : 0.5) && VendoLookTurn(now)) {  // pages come and go: looked for again now and then
        v.scrollsAt = now;
        if (!VD.oneScrolls) ForgetScrolls(v);
        FindScrolls(v);
    }
    for (auto& s : v.scrolls) {
        Il2CppObject* o = il2cpp_gchandle_get_target(s.h);
        uint8_t axes = UAlive(o) ? ListAxes(s, o) : 0;
        if (axes == s.axes) continue;
        if (VD.oneScrolls)
            for (int a = 0; a < 2; a++) s.at[a] = axes >> a & 1 ? ReadAxis(s, o, a) : 0;
        s.axes = axes;
        s.axesAt = now;
    }
    for (auto& m : msgs) TakeScroll(v, m, now);
    for (auto& s : v.scrolls) {
        if (s.owner >= 0 && s.owner != VendoMe() && (!together || now - s.ownerAt > 1.0)) {  // they're gone
            s.owner = -1;
            s.final = true;
            s.toAt = now;
            SeenAt(v, s.key, s.toAxes, s.to);
        }
        for (size_t i = 0; i < v.want.size() && s.owner < 0; i++) {
            const VendoScrollMsg m = v.want[i];
            if (m.key != s.key || !(m.axes & s.axes) || v.waiting || now - s.axesAt < 0.3 || now - v.turnedAt < 0.3) continue;
            ScrollTo(s, m.p, m.axes, true, now);
            memcpy(s.cur, s.to, sizeof(s.cur));
            s.holdTil = now + 1.5;  // the game may still be filling it, and start at the top once more
            SeenAt(v, m.key, m.axes, m.p);
            DropWant(v, m.key);
            NLOG("vendo: a list was put where your friend's is (%.2f) (it came in late)", s.to[s.axes & 2 ? 1 : 0]);
        }
        Il2CppObject* o = s.axes ? il2cpp_gchandle_get_target(s.h) : nullptr;
        if (!UAlive(o)) continue;
        if (near || s.owner == VendoMe()) ScrollHere(v, s, o, now, together);
        if (s.follow) FollowScroll(s, o, now, dt);
    }
}

// ==== buttons: every app's, by one rule ====
static bool VendoActive(Il2CppObject* c) { return UAlive(c) && ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(VD.mActive))(c, VD.mActive); }
// What a list's row shows (rowkey): the same in both games for the same row, wherever it is in the list. 0: not known
static uint32_t RowValue(const VendoApi::RowKind& r, Il2CppObject* row) {
    Il2CppObject* x = RefAt(row, r.off);
    std::string s;
    switch (r.how) {
        case 1: s = ManagedToUtf8((Il2CppString*)x); break;
        case 2: return UAlive(x) ? ObjNameHash(x) : 0;
        case 3: s = AppName(x); break;
        case 4: s = UAlive(x) ? ManagedToUtf8((Il2CppString*)CallObj0(VD.mTmpText, x)) : std::string(); break;
    }
    return s.empty() ? 0 : Fnv(s.c_str());
}
// Which buttons are on anywhere in the game, as one number: the engine keeps a list of them (Selectable.OnEnable and OnDisable)
static uint64_t SelectablesNow() {
    if (!VD.fSels) return 0;
    void* arr = nullptr;
    int n = 0;
    il2cpp_field_static_get_value(VD.fSels, &arr);
    il2cpp_field_static_get_value(VD.fSelCount, &n);
    if (!arr || n <= 0) return 0;
    n = std::min(n, (int)il2cpp_array_length(arr));
    uint64_t h = (uint64_t)n;
    for (int i = 0; i < n; i++) h = (h ^ (uint64_t)(uintptr_t)ArrayAt(arr, i)) * 0x9E3779B97F4A7C15ull, h ^= h >> 32;
    return h | 1;
}
static void FindButtons(VendoHere& v, double now) {
    v.buttonsAt = now;
    std::vector<VendoHere::Button> old;
    old.swap(v.buttons);
    Il2CppObject* go = VendoGo(il2cpp_gchandle_get_target(v.h));
    // rowkey: each shown row's buttons, by what the row shows (rows put away in the pool don't count: they can't be pressed)
    std::unordered_map<Il2CppObject*, uint32_t> rowOf;
    for (size_t k = 0; k < VD.rows.size() && UAlive(go); k++) {
        void* rows = GetComponentsDeep(go, VD.rows[k].type);
        uint32_t m = rows ? il2cpp_array_length(rows) : 0;
        for (uint32_t i = 0; i < m && i < 256; i++) {
            Il2CppObject* r = (Il2CppObject*)ArrayAt(rows, i);
            uint32_t val = VendoActive(r) ? RowValue(VD.rows[k], r) : 0;
            Il2CppObject* rg = val ? VendoGo(r) : nullptr;
            void* sels = UAlive(rg) ? GetComponentsDeep(rg, VD.selType) : nullptr;
            uint32_t ns = sels ? il2cpp_array_length(sels) : 0;
            for (uint32_t j = 0; j < ns && j < 16; j++) rowOf.emplace((Il2CppObject*)ArrayAt(sels, j), val * 0x01000193u + (uint32_t)k + 1);
        }
    }
    void* arr = UAlive(go) ? GetComponentsDeep(go, VD.selType) : nullptr;
    uint32_t n = arr ? il2cpp_array_length(arr) : 0;
    std::unordered_map<uint32_t, uint32_t> same;
    std::unordered_map<Il2CppObject*, size_t> was;  // known ones keep their handle and names: there can be hundreds, every second
    for (size_t i = 0; i < old.size(); i++)
        if (Il2CppObject* o = il2cpp_gchandle_get_target(old[i].h)) was[o] = i;
    for (uint32_t i = 0; i < n && v.buttons.size() < 512; i++) {
        Il2CppObject* c = (Il2CppObject*)ArrayAt(arr, i);
        if (!UAlive(c)) continue;
        VendoHere::Button k = {0, 0, *(bool*)((char*)c + VD.offDown), false, 0};
        auto known = was.find(c);
        if (known != was.end() && old[known->second].h) {
            VendoHere::Button& o = old[known->second];
            k.h = o.h, k.down = o.down, k.inside = o.inside, k.name = o.name, o.h = 0;
        } else {
            Il2CppObject* tr = H.mGetParent && H.mCompTransform ? CallObj0(H.mCompTransform, c) : nullptr;
            Il2CppObject* up = Alive(tr) ? CallObj0(H.mGetParent, tr) : nullptr;
            k.name = ObjNameHash(VendoGo(c)) * 31u + (Alive(up) ? ObjNameHash(VendoGo(up)) : 0);
            k.h = il2cpp_gchandle_new(c, false);
        }
        uint32_t h = k.name;
        auto row = rowOf.find(c);
        k.row = row != rowOf.end();
        if (k.row) h = (h ^ 0x5bd1e995u) * 0x01000193u + row->second;  // not by its place among the rows
        k.key = h + same[h]++ * 0x9E3779B1u;
        v.buttons.push_back(k);
    }
    for (auto& o : old) FreeHandle(o.h);
}
static void ForgetButtons(VendoHere& v) {
    for (auto& b : v.buttons) FreeHandle(b.h);
    v.buttons.clear();
    for (auto& s : v.shown) FreeHandle(s.first);
    v.shown.clear();
    v.buttonsAt = v.buttonsLook = -1e9;
}
static bool PlayEventAt(Il2CppObject* comp, const uint8_t* guid, const char* what);  // fx.inc

static void AskVendo(VendoHere& v, double now);  // below
static void ShowPress(VendoHere& v, uint32_t key, double now) {
    if (v.buttons.empty() || now - v.buttonsAt > 1.0) FindButtons(v, now);
    Il2CppObject* c = nullptr;
    for (int pass = 0; pass < 2 && !c; pass++) {
        if (pass && now - v.buttonsAt > 0.05) FindButtons(v, now);  // a list's rows may have been filled anew since
        for (auto& b : v.buttons) {
            Il2CppObject* x = b.key == key ? il2cpp_gchandle_get_target(b.h) : nullptr;
            if (VendoActive(x)) c = x;  // one that's on the screen
        }
    }
    static int logs = 0;
    if (!VendoActive(c)) {
        if (LogMore(logs, 60)) NLOG("vendo: your friend pressed a button that isn't on the screen here (93)");
        AskVendo(v, now);  // so the screens aren't the same
        return;
    }
    int pressed = 2;  // SelectionState.Pressed
    bool instant = false;
    void* a[2] = {&pressed, &instant};
    SafeInvoke(VD.mTransition, c, a, "showing a vendo button pressed");
    bool again = false;
    for (auto& s : v.shown)
        if (il2cpp_gchandle_get_target(s.first) == c) s.second = now + 0.18, again = true;
    if (!again) v.shown.push_back({il2cpp_gchandle_new(c, false), now + 0.18});
    bool sound = false;
    Il2CppObject* rb = VD.reactiveType && U.mGetComponent ? GetComponent(VendoGo(c), VD.reactiveType) : nullptr;
    if (UAlive(rb)) sound = PlayEventAt(rb, (const uint8_t*)rb + VD.offClick, "a vendo button's sound");
    if (LogMore(logs, 60)) NLOG("vendo: your friend pressed a button: shown pressed here%s, not pressed (93)", sound ? ", with its sound" : "");
}

static void ButtonsFrame(VendoHere& v, bool ready, double now, bool together) {
    if (!VD.buttonsOk) return;
    for (size_t i = v.shown.size(); i-- > 0;) {  // back to how it is by your own pointer
        if (now < v.shown[i].second && ready) continue;
        Il2CppObject* c = il2cpp_gchandle_get_target(v.shown[i].first);
        if (UAlive(c)) SafeInvoke(VD.mEvaluate, c, nullptr, "a vendo button back as it was");
        FreeHandle(v.shown[i].first);
        v.shown.erase(v.shown.begin() + i);
    }
    for (size_t i = 0; i < g_vendoScrollMsgs.size();) {
        const VendoScrollMsg m = g_vendoScrollMsgs[i];
        bool here = fabsf(m.pos.x - v.pos.x) + fabsf(m.pos.y - v.pos.y) + fabsf(m.pos.z - v.pos.z) < 1.0f;
        if (!(m.flags & VSF_PRESS) || !here) {
            i++;
            continue;
        }
        g_vendoScrollMsgs.erase(g_vendoScrollMsgs.begin() + i);
        if (ready && now - m.at < 1.0 && m.player != VendoMe()) ShowPress(v, m.key, now);
    }
    float dx = v.pos.x - g_myHeadPos.x, dy = v.pos.y - g_myHeadPos.y, dz = v.pos.z - g_myHeadPos.z;
    if (!ready || !together || dx * dx + dy * dy + dz * dz > 8.f * 8.f) {  // only a vendo you're at is watched
        if (!v.buttons.empty() && v.shown.empty()) ForgetButtons(v);
        return;
    }
    if (now - v.buttonsAt > 1.0 && now - v.buttonsLook > 1.0) {  // pages come and go
        const uint64_t news = SelectablesNow();
        if (news && news == v.buttonsNews && !v.buttons.empty() && now - v.buttonsAt < 5.0) v.buttonsLook = now;
        else if (VendoLookTurn(now)) FindButtons(v, now), v.buttonsLook = now, v.buttonsNews = news;
    }
    // A click counts as the button comes up
    static const bool freeze = !TEST_SWITCH("VENDOALL_OFF");
    if (freeze) {
        bool begins = false;
        for (auto& b : v.buttons) {
            Il2CppObject* c = il2cpp_gchandle_get_target(b.h);
            begins |= UAlive(c) && !b.down && *(bool*)((char*)c + VD.offDown);
        }
        if (begins && !VD.rows.empty() && now - v.buttonsAt > 0.05) FindButtons(v, now);
        if (begins) v.pressing.clear();
        for (auto& b : v.buttons) {
            Il2CppObject* c = begins ? il2cpp_gchandle_get_target(b.h) : nullptr;
            if (UAlive(c) && *(bool*)((char*)c + VD.offDown)) v.pressing.push_back({b.h, b.key}), b.down = true;
        }
    }
    std::vector<GcHandle> clicked;
    bool inRow = false;
    for (auto& b : v.buttons) {
        Il2CppObject* c = il2cpp_gchandle_get_target(b.h);
        if (!UAlive(c)) continue;
        bool down = *(bool*)((char*)c + VD.offDown);
        // a button that hides itself when it's pressed, as those that close a pop-up do, forgets the pointer in the same moment
        static const bool gone = !TEST_SWITCH("CHIPPRESS_OFF");
        const bool inside = *(bool*)((char*)c + VD.offInside), hid = gone && b.down && !down && !inside && b.inside && !VendoActive(c);
        b.inside = inside;
        if (b.down && !down && (inside || hid)) clicked.push_back(b.h), inRow = !VD.rows.empty();  // pressed and let go on it: a click
        b.down = down;
    }
    if (clicked.empty()) return;
    g_vendoPressedAt = now;  // 126, items.inc
    if (!freeze && inRow && now - v.buttonsAt > 0.05) FindButtons(v, now);  // rowkey: what its row shows now (a list's rows are filled anew as it scrolls)
    for (GcHandle h : clicked)
        for (auto& b : v.buttons) {
            if (b.h != h) continue;
            float none[2] = {0, 0};
            uint32_t key = b.key;
            for (auto& p : v.pressing)
                if (p.h == h) key = p.key;
            SendScroll(v, key, 0, none, 0, VSF_PRESS);
            static int logs = 0;
            if (LogMore(logs, 60)) NLOG("vendo: you pressed a button%s: your friend sees it pressed (93)", b.row ? " in a list (known by its row)" : "");
        }
}

// ==== what an app shows that isn't a page (vview): UpgradR's category, its upgrade and cheat pop-ups, the ====
static uint32_t VHash(Il2CppObject* o) { return UAlive(o) ? ObjNameHash(o) : 0; }
static bool VGoActive(Il2CppObject* c) {
    Il2CppObject* g = VendoGo(c);
    return UAlive(g) && ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mActiveSelf))(g, H.mActiveSelf);
}
// All kinds at once, or only that one
static void FindViews(VendoHere& v, double now, int only = 0) {
    if (!only) v.viewsAt = now, v.viewStep = 0;
    Il2CppObject* go = VendoGo(il2cpp_gchandle_get_target(v.h));
    for (int k = 1; k < VV_KINDS; k++) {
        if (!VD.viewOk[k] || (only && k != only)) continue;
        void* arr = UAlive(go) ? GetComponentsDeep(go, VD.viewType[k]) : nullptr;
        Il2CppObject* c = arr && il2cpp_array_length(arr) ? (Il2CppObject*)ArrayAt(arr, 0) : nullptr;
        VendoHere::View* w = nullptr;
        for (auto& x : v.views)
            if (x.kind == k) w = &x;
        if (w && il2cpp_gchandle_get_target(w->h) == c) continue;
        if (!w) {
            if (!UAlive(c)) continue;
            v.views.push_back({});
            w = &v.views.back();
            w->kind = (uint8_t)k;
            w->appliedAt = w->sentAt = -1e9;
        }
        FreeHandle(w->h);
        w->h = UAlive(c) ? il2cpp_gchandle_new(c, false) : 0;
        w->seen = false;
    }
}
static void ForgetViews(VendoHere& v) {
    for (auto& w : v.views) FreeHandle(w.h);
    v.views.clear();
    v.viewsAt = -1e9;
    v.viewStep = 0;
}
static bool ReadView(const VendoHere::View& w, Il2CppObject* c, bool* open, uint32_t* val, float* f) {
    *open = true, *val = 0, *f = 0;
    switch (w.kind) {
        case VV_CAT: *val = VHash(RefAt(c, VD.offCurCat)); return true;
        case VV_UPMODAL:
            *open = VGoActive(c);
            if (*open) *val = VHash(RefAt(RefAt(c, VD.offUpModalItem), VD.offUpItemDef));
            return true;
        case VV_CHEAT:
        case VV_FILL:
        case VV_EMPTY: *open = VGoActive(c); return true;
        case VV_FILTER: *val = (uint32_t)*(int*)((char*)c + VD.offTypeFilter); return true;
        case VV_DIRMODE: *val = (uint32_t)*(int*)((char*)c + VD.offDirMode); return true;
        case VV_FIVE: *val = (uint32_t)*(int*)((char*)c + VD.offFives); return true;
        case VV_SPAWN:
            *open = VGoActive(c);
            if (*open) *val = VHash(RefAt(c, VD.offSmItem)), *f = (float)*(int*)((char*)c + VD.offSmCount);
            return true;
        case VV_SLIDER: {
            Il2CppObject* s = RefAt(c, VD.offExtractSlider);
            if (!UAlive(s)) return false;
            *f = *(float*)((char*)s + VD.offSliderValue);
            return SaneF(*f);
        }
    }
    return false;
}
// The first component of that type on the vendo whose name at `off` hashes to `val`
static Il2CppObject* ViewFind(VendoHere& v, Il2CppObject* type, size_t off, uint32_t val) {
    Il2CppObject* go = VendoGo(il2cpp_gchandle_get_target(v.h));
    void* arr = UAlive(go) && val ? GetComponentsDeep(go, type) : nullptr;
    uint32_t n = arr ? il2cpp_array_length(arr) : 0;
    for (uint32_t i = 0; i < n; i++) {
        Il2CppObject* c = (Il2CppObject*)ArrayAt(arr, i);
        if (UAlive(c) && VHash(RefAt(c, off)) == val) return c;
    }
    return nullptr;
}
static const char* kViewName[VV_KINDS] = {"", "UpgradR's category", "UpgradR's upgrade pop-up", "UpgradR's cheat pop-up",
                                          "the spawn pop-up", "the empty pop-up", "the Recyclr's amount", "the item spawner's filter",
                                          "how the item spawner sorts its folders", "the fill-with pop-up", "FivR's high fives"};
static bool ViewIsSet(int kind) { return kind == VV_SLIDER || kind == VV_CAT || kind == VV_FILTER || kind == VV_DIRMODE || kind == VV_FIVE; }
static bool PlayEventAt(Il2CppObject* comp, const uint8_t* guid, const char* what);  // fx.inc
// The friend gave the hand a high five: one more here, or as many as they have if that's more (both at the same moment: both count)
static void ApplyFive(VendoHere::View& w, Il2CppObject* c, uint32_t theirs) {
    if (theirs > 1000000) return;
    int& n = *(int*)((char*)c + VD.offFives);
    bool untold = w.seen && (w.dirty || (uint32_t)n != w.val);
    n = n + 1 > (int)theirs ? n + 1 : (int)theirs;
    void* a[1] = {il2cpp_string_new(std::to_string(n).c_str())};
    Il2CppObject *text = RefAt(c, VD.offFiveText), *fivr = RefAt(c, VD.offFivr);
    if (UAlive(text)) SafeInvoke(VD.mFiveText, text, a, "FivR's counter");
    bool sound = UAlive(fivr) && PlayEventAt(fivr, (const uint8_t*)fivr + VD.offSlap, "a high five");
    w.seen = true, w.dirty = untold, w.open = true, w.val = (uint32_t)n, w.f = 0;
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("vendo: your friend gave FivR a high five: %d now%s", n, sound ? ", with its sound" : "");
}
static void ApplyView(VendoHere& v, VendoHere::View& w, Il2CppObject* c, bool open, uint32_t val, float f, double now) {
    bool o;
    uint32_t h;
    float x;
    if (w.kind == VV_FIVE) return ApplyFive(w, c, val);
    if (!ReadView(w, c, &o, &h, &x)) return;
    if (o == open && h == val && fabsf(x - f) < 1e-4f) return;
    bool done = true;
    switch (w.kind) {
        case VV_CAT: {
            Il2CppObject* cat = ViewFind(v, VD.catType, VD.offCatDef, val);
            void* a[1] = {cat ? RefAt(cat, VD.offCatDef) : nullptr};
            if ((done = cat != nullptr)) SafeInvoke(VD.mLoadCat, c, a, "a vendo's category");
            break;
        }
        case VV_UPMODAL:
            if (open) {
                Il2CppObject* it = ViewFind(v, VD.upItemType, VD.offUpItemDef, val);
                void* a[1] = {it};
                if ((done = it != nullptr)) SafeInvoke(VD.mUpShow, c, a, "a vendo's pop-up");
            } else
                SafeInvoke(VD.mUpHide, c, nullptr, "a vendo's pop-up");
            break;
        case VV_CHEAT: SafeInvoke(open ? VD.mCheatShow : VD.mCheatHide, c, nullptr, "a vendo's pop-up"); break;
        case VV_FILL: {
            bool now0 = false;
            void* a[1] = {&now0};
            SafeInvoke(open ? VD.mFillShow : VD.mFillClose, c, open ? nullptr : a, "a vendo's pop-up");
            break;
        }
        case VV_FILTER:
        case VV_DIRMODE: {
            int x = (int)val;
            void* a[1] = {&x};
            SafeInvoke(w.kind == VV_FILTER ? VD.mSetFilter : VD.mSetDirMode, c, a, "a vendo's filter");
            break;
        }
        case VV_EMPTY: {
            bool now0 = false;
            void* a[1] = {&now0};
            SafeInvoke(open ? VD.mEmptyShow : VD.mEmptyClose, c, open ? nullptr : a, "a vendo's pop-up");
            break;
        }
        case VV_SPAWN:
            if (open) {
                Il2CppObject* pg = ViewFind(v, VD.pageType, VD.offPageItem, val);
                int count = (int)f;
                void* a[3] = {pg ? RefAt(pg, VD.offPageItem) : nullptr, pg ? RefAt(pg, VD.offPageSpawner) : nullptr, &count};
                if ((done = pg != nullptr)) SafeInvoke(VD.mSmSet, c, a, "a vendo's pop-up");
            } else
                SafeInvoke(VD.mSmCancel, c, nullptr, "a vendo's pop-up");
            break;
        case VV_SLIDER: {
            Il2CppObject* s = RefAt(c, VD.offExtractSlider);
            void* a[1] = {&f};
            SafeInvoke(VD.mSliderSet, s, a, "a vendo's slider");
            break;
        }
    }
    w.appliedAt = now;
    // what's here now is the friend's doing (a pop-up may still fade out): only what differs from it later is yours
    if (ReadView(w, c, &o, &h, &x)) {
        if (!open && !ViewIsSet(w.kind)) o = false, h = 0, x = 0;
        w.seen = true, w.dirty = false, w.open = o, w.val = h, w.f = x;
    }
    static int logs = 0;
    if (LogMore(logs, 20))
        NLOG("vendo: your friend changed %s (%s): %s (vview)", kViewName[w.kind], ViewIsSet(w.kind) ? "set" : open ? "opened" : "closed",
             done ? "the same here" : "not found here");
}

static void ViewsFrame(VendoHere& v, bool ready, double now, bool together) {
    if (!VD.viewsOk) return;
    for (size_t i = 0; i < g_vendoScrollMsgs.size();) {
        const VendoScrollMsg m = g_vendoScrollMsgs[i];
        bool here = fabsf(m.pos.x - v.pos.x) + fabsf(m.pos.y - v.pos.y) + fabsf(m.pos.z - v.pos.z) < 1.0f;
        bool keep = here && (v.own || v.waiting);  // you're in the settings, or their page isn't open yet: the newest of each kind waits
        for (size_t k = i + 1; keep && k < g_vendoScrollMsgs.size(); k++) {
            const VendoScrollMsg& l = g_vendoScrollMsgs[k];
            if ((l.flags & VSF_VIEW) && l.key == m.key && l.player == m.player && l.pos.x == m.pos.x && l.pos.y == m.pos.y && l.pos.z == m.pos.z) keep = false;
        }
        bool old = here && !keep && (v.own || v.waiting) && (m.flags & VSF_VIEW);
        if (!old && (!(m.flags & VSF_VIEW) || keep || (!here && now - m.at < 20.0) || (here && !ready && now - m.at < (VendoAllOn() ? 120.0 : 5.0)))) {
            i++;
            continue;
        }
        g_vendoScrollMsgs.erase(g_vendoScrollMsgs.begin() + i);
        if (old || !here || !ready || m.player == VendoMe() || m.key >= VV_KINDS || !VD.viewOk[m.key]) continue;
        if (v.views.empty() || now - v.viewsAt > 1.0) FindViews(v, now);
        for (auto& w : v.views) {
            Il2CppObject* c = w.kind == m.key ? il2cpp_gchandle_get_target(w.h) : nullptr;
            if (UAlive(c)) ApplyView(v, w, c, m.axes & 1, m.rev, m.p[0], now);
        }
    }
    float dx = v.pos.x - g_myHeadPos.x, dy = v.pos.y - g_myHeadPos.y, dz = v.pos.z - g_myHeadPos.z;
    if (!ready || !together || dx * dx + dy * dy + dz * dz > 8.f * 8.f) {  // only a vendo you're at is watched
        if (!v.views.empty()) ForgetViews(v);
        return;
    }
    if (now - v.viewsAt > 2.0) {  // an app's parts are made when it first opens; one kind a frame
        if (!v.viewStep) v.viewStep = 1;
        while (v.viewStep < VV_KINDS && !VD.viewOk[v.viewStep]) v.viewStep++;
        if (v.viewStep < VV_KINDS && VendoLookTurn(now)) FindViews(v, now, v.viewStep++);
        if (v.viewStep >= VV_KINDS) v.viewsAt = now, v.viewStep = 0;
    }
    for (auto& w : v.views) {
        Il2CppObject* c = il2cpp_gchandle_get_target(w.h);
        bool open;
        uint32_t val;
        float f;
        if (!UAlive(c) || !ReadView(w, c, &open, &val, &f)) continue;
        // what our own applying did, a pop-up fading out after it: not sent back
        if (now - w.appliedAt < 0.8) continue;
        bool changed = w.seen && (open != w.open || val != w.val || fabsf(f - w.f) > 1e-4f);
        w.seen = true, w.open = open, w.val = val, w.f = f;
        if (changed) w.dirty = true;
        if (!w.dirty || now - w.sentAt < (w.kind == VV_SLIDER ? 0.1 : 0.0)) continue;
        w.dirty = false;
        w.sentAt = v.touchedAt = now;
        w.seq++;
        Wr m;
        m.u8(NM_VSCROLL);
        m.u32(0);
        m.u32(0);
        m.u32(g_netLevel);
        m.f(v.pos.x), m.f(v.pos.y), m.f(v.pos.z);
        m.u32(w.kind);
        m.f(f), m.f(0);
        m.u32(val);
        m.u8((uint8_t)VendoMe());
        m.u16(w.seq);
        m.u8(open ? 1 : 0);
        m.u8(VSF_VIEW);
        MsgSend(m.s);
        static int logs = 0;
        if (LogMore(logs, 20))
            NLOG("vendo: you changed %s (%s): your friend sees the same (vview)", kViewName[w.kind],
                 ViewIsSet(w.kind) ? "set" : open ? "opened" : "closed");
    }
}

// ==== the whole screen, for somebody who comes later or missed something ====
struct VendoWhole { uint32_t level; uint8_t what, player; uint32_t rev; bool force; Vec3 pos; float touched; VendoPage page; std::vector<VendoScrollMsg> views, lists; double at; };
static std::vector<VendoWhole> g_vendoWhole;
static void VHeadOf(Wr& w, uint8_t what, const VendoHere& v) {
    w.u8(56), w.u8(what), w.u32(g_netLevel);
    w.f(v.pos.x), w.f(v.pos.y), w.f(v.pos.z);
}
static void SendWhole(VendoHere& v, Il2CppObject* os, uint8_t what, bool force, double now) {
    Wr w;
    VHeadOf(w, what, v);
    const VendoPage p = os && !v.waiting ? ToldPage(v, os) : v.page;
    w.u8((uint8_t)VendoMe()), w.u8(force), w.u32(v.rev), w.f((float)fmin(9999.0, now - v.touchedAt));
    w.str(p.app), w.u8(p.kind), w.u8(p.file), w.u32(p.dir), w.u32(p.item), w.str(p.name);
    Wr list;
    uint8_t n = 0;
    if (os && !v.own && VD.viewsOk && v.views.empty()) FindViews(v, now);
    for (auto& k : v.views) {
        Il2CppObject* c = v.own || k.kind == VV_FIVE ? nullptr : il2cpp_gchandle_get_target(k.h);  // high fives add up: told one by one
        bool open;
        uint32_t val;
        float f;
        if (!UAlive(c) || !ReadView(k, c, &open, &val, &f)) continue;
        list.u8(k.kind), list.u8(open), list.u32(val), list.f(f), n++;
    }
    w.u8(n), w.s += list.s;
    Wr where;
    n = 0;
    if (what == 1)
        for (auto& s : v.seen) where.u32(s.key), where.u8(s.axes), where.f(s.p[0]), where.f(s.p[1]), n++;
    w.u8(n), w.s += where.s;
    MsgSend(w.s);
}
static void AskVendo(VendoHere& v, double now) {
    if (!VendoAllOn() || now - v.repairedAt < 2.0) return;
    v.repairedAt = now;
    Wr w;
    VHeadOf(w, 3, v);
    MsgSend(w.s);
}
static void OnPlaceMsg(const std::string& msg) {
    Rd r(msg);
    r.u8();
    const uint8_t what = r.u8();
    if (what >= 4) {
        const uint32_t scene = what == 6 ? 0 : r.u32();
        if (what == 4) {
            const float secs = r.f();
            if (!r.bad && secs >= 0 && secs < 1e7f) g_keeper.heard[g_who] = {true, scene, secs, NowSec()}, g_keeper.asked = true;
        } else if (what == 5 && LeadIsHere()) {
            const int player = r.u8();
            const bool mine = player == MyNumber();
            if (r.bad || scene != g_keeper.scene || player >= kMaxPlayers) return;
            g_keeper.known = true, g_keeper.mine = mine, g_keeper.player = player;
            static int logs = 0;
            if (LogMore(logs, 40)) LOG("place: %s first: its shops and screens stay as they are there", mine ? "you were here" : "your friend was here");
        } else if (what == 6 && LeadIsHere()) g_keeper.known = false, g_keeper.askedAt = -1e9;
        return;
    }
    const uint32_t level = r.u32();
    if (!VendoAllOn()) return;
    VendoWhole m = {};
    m.level = level;
    m.what = what;
    m.pos.x = r.f(), m.pos.y = r.f(), m.pos.z = r.f();
    m.at = NowSec();
    if (what != 3) {
        m.player = r.u8() & 3, m.force = r.u8() == 1, m.rev = r.u32(), m.touched = r.f();
        m.player = (uint8_t)TheirNumber();
        m.page.app = r.str(), m.page.kind = r.u8(), m.page.file = r.u8(), m.page.dir = r.u32(), m.page.item = r.u32(), m.page.name = r.str();
        for (int k = 0; k < 2 && !r.bad; k++)
            for (int n = r.u8(); n > 0 && !r.bad; n--) {
                VendoScrollMsg s = {};
                s.pos = m.pos, s.player = m.player, s.at = m.at;
                if (!k) s.key = r.u8(), s.axes = r.u8() & 1, s.rev = r.u32(), s.p[0] = r.f(), s.flags = VSF_VIEW;
                else s.key = r.u32(), s.axes = r.u8() & 3, s.p[0] = r.f(), s.p[1] = r.f(), s.rev = m.rev, s.flags = VSF_CATCHUP;
                if (!SaneF(s.p[0]) || !SaneF(s.p[1])) return;
                (k ? m.lists : m.views).push_back(s);
            }
    }
    if (r.bad || !SaneF(m.pos.x) || !SaneF(m.pos.y) || !SaneF(m.pos.z) || !SaneF(m.touched) || g_vendoWhole.size() > 100) return;
    if (what != 3 && VendoRefused(m.pos, "sent a whole screen")) return;
    for (size_t i = 0; i < g_vendoWhole.size(); i++)  // an older check of the same one
        if (what == 2 && g_vendoWhole[i].what == 2 && g_vendoWhole[i].pos.x == m.pos.x && g_vendoWhole[i].pos.z == m.pos.z) g_vendoWhole.erase(g_vendoWhole.begin() + (long)i--);
    g_vendoWhole.push_back(m);
}
// What differs between the friend's screen and ours (null: nothing, or it can't be said yet)
static const char* VendoDiffers(VendoHere& v, Il2CppObject* os, const VendoWhole& m, double now) {
    if (!os || v.own || v.waiting || !v.state || now - v.turnedAt < 1.0 || m.page.app.empty()) return nullptr;
    if (!(ToldPage(v, os) == m.page)) return "the page";
    for (auto& t : m.views)
        for (auto& w : v.views) {
            Il2CppObject* c = w.kind == t.key && w.kind != VV_FIVE ? il2cpp_gchandle_get_target(w.h) : nullptr;
            bool open;
            uint32_t val;
            float f;
            if (!UAlive(c) || now - w.appliedAt < 1.0 || !ReadView(w, c, &open, &val, &f)) continue;
            if (open != (bool)(t.axes & 1) || val != t.rev || (w.kind == VV_SLIDER && fabsf(f - t.p[0]) > 0.03f)) return kViewName[w.kind];
        }
    return nullptr;
}
static void WholeFrame(double now, bool together) {
    for (size_t i = 0; i < g_vendoWhole.size();) {
        VendoWhole& q = g_vendoWhole[i];
        VendoHere* v = nullptr;
        for (auto& x : g_vendos)
            if (fabsf(x.pos.x - q.pos.x) + fabsf(x.pos.y - q.pos.y) + fabsf(x.pos.z - q.pos.z) < 0.5f) v = &x;
        const bool here = q.level == g_netLevel && together;
        if ((!v || !here) && q.what == 1 && now - q.at < 20.0) { i++; continue; }  // not looked for yet, or we're still arriving
        const VendoWhole m = q;
        g_vendoWhole.erase(g_vendoWhole.begin() + (long)i);
        if (!v || !here) continue;
        Il2CppObject* os = VendoOs(*v);
        if (m.what == 3) {
            if (!v->waiting && now - v->repairedAt > 0.5) v->repairedAt = now, SendWhole(*v, os, 1, false, now);  // both noticed: once is enough
            continue;
        }
        if (m.what == 2) {
            const char* why = VendoDiffers(*v, os, m, now);
            if (!why) {
                if (os && !v->waiting && !v->own) v->diff = 0, v->repairs = v->repairs && now - v->repairedAt < 5.0 ? v->repairs : 0;
                continue;
            }
            if (++v->diff < 2 || now - v->repairedAt < (v->repairs >= 3 ? 30.0 : 2.0)) continue;
            const double mine = fmin(9999.0, now - v->touchedAt);
            const bool theirs = m.rev != v->rev ? m.rev > v->rev : fabs(mine - m.touched) > 0.5 ? m.touched < mine : TheirsFirst(m.player);
            v->diff = 0, v->repairs++;
            static int logs = 0;
            if (LogMore(logs, 40)) LOG("vendo: the two screens differed (%s) for over a second: %s", why, theirs ? "your friend's is asked for, whole" : "yours is sent, whole");
            if (theirs) AskVendo(*v, now);
            else v->repairedAt = now, SendWhole(*v, os, 1, false, now);
            continue;
        }
        if (!m.force && m.rev < v->rev) continue;  // you turned a page meanwhile
        v->rev = m.rev, v->known = v->scrollTold = true;
        const bool same = v->state && !v->waiting && os && !v->own && ToldPage(*v, os) == m.page;
        if (!same) ForgetPlaces(*v, now), v->waiting = true, v->since = now, v->tried = -1e9;
        v->page = m.page;
        for (auto& s : m.views) g_vendoScrollMsgs.push_back(s), g_vendoScrollMsgs.back().at = now;
        for (auto& s : m.lists) g_vendoScrollMsgs.push_back(s), g_vendoScrollMsgs.back().at = now;
        static int logs = 0;
        if (LogMore(logs, 40)) LOG("vendo: your friend's whole screen came: %s, %d thing(s) set in it, %d list(s)%s", m.page.app.c_str(), (int)m.views.size(), (int)m.lists.size(), same ? "; the page was open already" : "");
    }
}

// How long the tray and the chute are out, and whether you're near
static void SendVendoOpen(VendoHere& v, const float* left) {
    v.atItTold = 0x80 | (v.atIt ? 1 : 0);
    Wr w;
    w.u8(NM_VENDO_OPEN);
    w.u32(0);
    w.u32(0);
    w.u32(g_netLevel);
    w.f(v.pos.x), w.f(v.pos.y), w.f(v.pos.z);
    w.f(left[0]), w.f(left[1]);
    w.u8((uint8_t)VendoMe());
    w.u8(v.atItTold);
    MsgSend(w.s);
}

// The Hub's vendos switch their screen on when you come within 10 m, and off when you go: each game by its own player
static void SensorEvent(Il2CppObject* s, bool on) {
    void* a[2] = {&on, RefAt(s, on ? VD.offEnter : VD.offExit)};
    SafeInvoke(VD.mSetState, s, a, "switching a vendo's screen");
}
// While the friend holds it on, the sensor here can't tell whether you're at it
static bool AtVendoByTheGame(VendoHere& v, Il2CppObject* s) {
    bool* nearby = (bool*)((char*)s + VD.offNearby);
    bool* angle = (bool*)((char*)s + VD.offUseAngle);
    float* exit = (float*)((char*)s + VD.offSqrExit);
    void **onSlot = (void**)((char*)s + VD.offEnter), **offSlot = (void**)((char*)s + VD.offExit);
    Il2CppObject *on = (Il2CppObject*)*onSlot, *off = (Il2CppObject*)*offSlot;
    GcHandle keepOn = on ? il2cpp_gchandle_new(on, false) : 0, keepOff = off ? il2cpp_gchandle_new(off, false) : 0;
    bool nearWas = *nearby, angleNow = *angle;
    float exitNow = *exit;
    StoreRef(s, onSlot, nullptr);
    StoreRef(s, offSlot, nullptr);
    *exit = v.exitWas, *angle = v.angleWas, *nearby = v.atIt;
    SafeInvoke(VD.mRunSensor, s, nullptr, "asking a vendo's sensor");
    bool at = *nearby;
    StoreRef(s, onSlot, on);
    StoreRef(s, offSlot, off);
    *exit = exitNow, *angle = angleNow, *nearby = nearWas;
    FreeHandle(keepOn);
    FreeHandle(keepOff);
    return at;
}

// 134: a guest who may not use the host's storage and money can't use the Hub's vendos either
static bool VendoShutForYou() {
    static const bool off = TEST_SWITCH("VENDOLOCK_OFF");
    return !off && g_cfg.mode == Config::JOIN && !HostLetsStorage() && R.Hub && InHub();
}

// ...nor what lies on its tray or in its chute
static bool VendoTrayOn() {
    static const bool off = TEST_SWITCH("VENDOTRAY_OFF");
    return !off && VendoGuestOn() && VD.offBoxOf[0] && VD.offBoxOf[1] && VD.offBoxes && H.mGetLocalScale;
}
struct VendoBox { Pose at; Vec3 half; };
static int VendoBoxes(const VendoHere& v, int k, VendoBox (&b)[4]) {  // k: 0 the tray's, 1 the chute's
    Il2CppObject* m = il2cpp_gchandle_get_target(v.h);
    Il2CppObject* s = UAlive(m) ? RefAt(m, VD.offBoxOf[k]) : nullptr;
    Il2CppObject* a = UAlive(s) ? RefAt(s, VD.offBoxes) : nullptr;
    int n = 0;
    for (size_t i = 0; a && i < il2cpp_array_length(a) && n < 4; i++) {
        Il2CppObject* tr = (Il2CppObject*)ArrayAt(a, i);
        if (!UAlive(tr)) continue;
        const Vec3 z = ((Vec3 (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mGetLocalScale))(tr, H.mGetLocalScale);
        const float more = k ? 0 : 0.05f;  // what's half over the edge of the tray
        b[n++] = {ReadPose(tr), {fabsf(z.x) / 2 + more, fabsf(z.y) / 2 + more, fabsf(z.z) / 2 + more}};
    }
    return n;
}
static const VendoHere* VendoHolds(Vec3 p, int* which) {  // the vendo with `p` on its tray or in its chute
    for (const auto& v : g_vendos) {
        const float x = v.pos.x - p.x, y = v.pos.y - p.y, z = v.pos.z - p.z;
        if (!(x * x + y * y + z * z < 9.f)) continue;
        for (int k = 1; k >= 0; k--) {
            VendoBox b[4];
            for (int i = 0, n = VendoBoxes(v, k, b); i < n; i++) {
                const Pose in = PoseRel(b[i].at, {p.x, p.y, p.z, 0, 0, 0, 1});
                if (fabsf(in.px) < b[i].half.x && fabsf(in.py) < b[i].half.y && fabsf(in.pz) < b[i].half.z) return *which = k, &v;
            }
        }
    }
    return nullptr;
}
static bool VendoKeeps(const NetItem& n) {  // guest: this copy of the host's lies in a vendo that isn't yours to use
    int k;
    if (n.mine || n.who != SlotOf(0) || !VendoShutForYou() || !VendoTrayOn() || !VendoHolds(HeldPos(n.cur), &k)) return false;
    static uint32_t said = 0;
    static int logs = 0;
    if (said != n.id && LogMore(logs, 20)) LOG("134: %s lies %s of the host's vendo: not yours to take", NN(n), k ? "in the chute" : "on the tray");
    said = n.id;
    return true;
}
static bool VendoKeepsMine(const NetItem& n) {  // host: g_who asks for it
    int k;
    if (!n.mine || !VendoBarred() || !VendoTrayOn()) return false;
    Il2CppObject* tr = UAlive(n.key) ? KeyTransform(n.key) : nullptr;
    return UAlive(tr) && VendoHolds(GetPos(tr), &k);
}
static void VendoSpitsOut() {  // guest: yours, let go of in the chute
    if (g_vendos.empty() || !VendoShutForYou() || !VendoTrayOn()) return;
    for (auto& n : g_net) {
        int k = 0;
        if (!n.mine || n.heldLocal || n.lastKind != NK_WORLD || !UAlive(n.key)) continue;
        Il2CppObject* tr = KeyTransform(n.key);
        const VendoHere* v = UAlive(tr) ? VendoHolds(GetPos(tr), &k) : nullptr;
        if (!v || !k) continue;
        // out: from the box behind the door to the one on it; toward you if there's only one
        VendoBox b[4];
        const int c = VendoBoxes(*v, 1, b);
        const Vec3 mid = c > 1 ? Vec3{(b[0].at.px + b[1].at.px) / 2, 0, (b[0].at.pz + b[1].at.pz) / 2} : HeldPos(b[0].at);
        Vec3 out = {mid.x - v->pos.x, 0, mid.z - v->pos.z};
        const Vec3 me = {g_myHeadPos.x - mid.x, 0, g_myHeadPos.z - mid.z};
        if (c > 1) out = {b[0].at.px - b[1].at.px, 0, b[0].at.pz - b[1].at.pz};
        if (c > 1 && out.x * me.x + out.z * me.z < 0) out = {-out.x, 0, -out.z};  // whichever of the two is in front: you are
        if (HrLen(out) < 0.05f || c < 2) out = me;
        const float l = HrLen(out);
        if (!(l > 0.01f)) continue;
        Pose at = ReadPose(tr);
        at.px = mid.x + out.x / l * 0.75f, at.pz = mid.z + out.z / l * 0.75f, at.py += 0.1f;
        SetPosRot(tr, HeldPos(at), {at.qx, at.qy, at.qz, at.qw});
        Il2CppObject* rb = VrbBody(n.key);
        if (Alive(rb) && H.mRbLinVel && H.mRbAngVel && !(NA.mRbGetKin && CallBool0(NA.mRbGetKin, rb))) {
            const Vec3 none = {0, 0, 0};
            ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbLinVel))(rb, none, H.mRbLinVel);
            ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbAngVel))(rb, none, H.mRbAngVel);
        }
        static int logs = 0;
        if (LogMore(logs, 20)) LOG("134: your %s came out of the chute of the host's vendo again", NN(n));
    }
}

// 134: a vendo's screen has a second switch: a box before the machine (UIVolume, "UI volume" in both prefabs)
static void VendoVolume(VendoHere& v, bool rests) {
    static const bool off = TEST_SWITCH("VENDOVOLUME_OFF");
    if (off || !VD.volumeType || !VD.offVolCanvas || !VD.offOs || !H.mBehaviourEnabled || !rests == !v.volume) return;
    auto enable = [](Il2CppObject* c, bool on) { ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(H.mBehaviourEnabled))(c, on, H.mBehaviourEnabled); };
    if (!rests) {
        Il2CppObject* c = il2cpp_gchandle_get_target(v.volume);
        if (UAlive(c)) enable(c, true);
        FreeHandle(v.volume);
        v.volume = 0;
        return;
    }
    Il2CppObject* m = il2cpp_gchandle_get_target(v.h);
    Il2CppObject* screen = UAlive(m) ? VendoGo(RefAt(m, VD.offOs)) : nullptr;
    void* arr = UAlive(screen) ? GetComponentsDeep(VendoGo(m), VD.volumeType) : nullptr;
    for (size_t i = 0; arr && i < il2cpp_array_length(arr) && !v.volume; i++) {
        Il2CppObject* c = (Il2CppObject*)ArrayAt(arr, i);
        if (!UAlive(c) || VendoGo(RefAt(c, VD.offVolCanvas)) != screen) continue;
        v.volume = il2cpp_gchandle_new(c, false);
        enable(c, false);
        static int logs = 0;
        if (LogMore(logs, 20)) LOG("134: the box before the vendo at (%.1f, %.1f, %.1f) that switches its screen on rests too", v.pos.x, v.pos.y, v.pos.z);
    }
}

static void MenuFrame(VendoHere& v, bool together) {
    if (!VD.menuOk) return;
    if (!v.sensorLooked) {
        v.sensorLooked = true;
        Il2CppObject* go = VendoGo(il2cpp_gchandle_get_target(v.h));
        void* arr = UAlive(go) ? GetComponentsDeep(go, VD.sensorType) : nullptr;
        if (arr && il2cpp_array_length(arr)) v.sensor = il2cpp_gchandle_new((Il2CppObject*)ArrayAt(arr, 0), false);
        NLOG("vendo at (%.1f, %.1f, %.1f): %s", v.pos.x, v.pos.y, v.pos.z,
             v.sensor ? "its screen goes on when somebody comes near: for both of you" : "its screen is always on");
    }
    Il2CppObject* s = v.sensor ? il2cpp_gchandle_get_target(v.sensor) : nullptr;
    if (!UAlive(s)) return;
    bool* nearby = (bool*)((char*)s + VD.offNearby);
    float *exit = (float*)((char*)s + VD.offSqrExit), enter = *(float*)((char*)s + VD.offSqrEnter);
    float dx = v.pos.x - g_myHeadPos.x, dy = v.pos.y - g_myHeadPos.y, dz = v.pos.z - g_myHeadPos.z;
    double now = NowSec();
    if (!v.held) v.atIt = *nearby;
    else if (!VD.askSensor) v.atIt = dx * dx + dy * dy + dz * dz <= (v.atIt ? v.exitWas : enter);
    else if (now - v.askedAt > 0.1) {  // the game itself looks every 0.1 s or so
        v.askedAt = now;
        bool was = v.atIt;
        v.atIt = AtVendoByTheGame(v, s);
        static int logs = 0;
        if (v.atIt != was && LogMore(logs, 20))
            NLOG("vendo: by the game's own rule you're %s the vendo at (%.1f, %.1f, %.1f) (91)", v.atIt ? "at" : "no longer at", v.pos.x, v.pos.y, v.pos.z);
    }
    const bool shut = VendoShutForYou();
    auto shutLog = [&](const char* how) { LOG("134: the vendo at (%.1f, %.1f, %.1f) is %s for you", v.pos.x, v.pos.y, v.pos.z, how); };
    float* const reach[3] = {(float*)((char*)s + VD.offSqrEnter), VD.offSqrAlways ? (float*)((char*)s + VD.offSqrAlways) : nullptr,
                             VD.offSqrAlwaysExit ? (float*)((char*)s + VD.offSqrAlwaysExit) : nullptr};
    if (!shut && v.shut) {  // before the friend's being there may change it
        v.shut = false, *exit = v.exitOpen;
        for (int k = 0; k < 3; k++)
            if (reach[k] && *reach[k] < 0) *reach[k] = v.openWas[k];
        VendoVolume(v, false);
        shutLog("on again");
    }
    bool want = false;
    for (int p = 0; p < 4 && !shut; p++) want |= together && p != VendoMe() && v.theirs[p];
    if (want && !v.held) {
        v.held = true;
        v.exitWas = *exit;
        *exit = 3.4e38f;
        if (VD.askSensor) {  // so that looking away doesn't switch it off here meanwhile
            bool* angle = (bool*)((char*)s + VD.offUseAngle);
            v.angleWas = *angle;
            *angle = false;
        }
        v.askedAt = -1e9;
        if (!*nearby) NLOG("vendo: your friend is at the vendo at (%.1f, %.1f, %.1f): its screen is on here too", v.pos.x, v.pos.y, v.pos.z);
    } else if (!want && v.held) {
        v.held = false;
        *exit = v.exitWas;
        if (VD.askSensor) *(bool*)((char*)s + VD.offUseAngle) = v.angleWas;
        if (!v.atIt && *nearby) {
            SensorEvent(s, false);
            NLOG("vendo: nobody is at the vendo at (%.1f, %.1f, %.1f) any more: its screen goes off", v.pos.x, v.pos.y, v.pos.z);
        }
    }
    if (shut && !v.shut) {
        v.shut = true, v.exitOpen = *exit;
        for (int k = 0; k < 3; k++) v.openWas[k] = reach[k] ? *reach[k] : 0;
        shutLog("off: the host keeps storage and money to themselves");
        VendoVolume(v, true);
    }
    if (shut) {  // every time: the game works the distances out again when the machine wakes up
        *exit = -1;
        for (float* r : reach)  // nor coming near: else the game put it on again ten times a second, long enough to press something
            if (r && !TEST_SWITCH("VENDOSHUT_OFF")) *r = -1;
        v.atIt = false;
        if (*nearby) SensorEvent(s, false);
        Il2CppObject* m = VendoGuestOn() ? il2cpp_gchandle_get_target(v.h) : nullptr;
        Il2CppObject* go = UAlive(m) && VD.offOs ? VendoGo(RefAt(m, VD.offOs)) : nullptr;
        if (UAlive(go) && H.mActiveSelf && ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mActiveSelf))(go, H.mActiveSelf)) {
            static int logs = 0;
            if (LogMore(logs, 20)) shutLog("on although it's off: its screen goes off");
            SensorEvent(s, false);
            if (((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mActiveSelf))(go, H.mActiveSelf)) SetActive(go, false);
        }
    }
    if (v.held && !*nearby && ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(VD.mActive))(s, VD.mActive)) SensorEvent(s, true);
    if (together && v.atItTold != (0x80 | (v.atIt ? 1 : 0))) {
        float none[2] = {0, 0};
        SendVendoOpen(v, none);
    }
}

static void ScanVendos() {
    if (!VD.ok) return;
    for (auto* o : AllOf(VD.type, true)) {  // also those switched off because they're out of sight
        bool have = false;
        for (auto& v : g_vendos) have |= il2cpp_gchandle_get_target(v.h) == o;
        Il2CppObject* tr = have ? nullptr : CallObj0(H.mCompTransform, o);
        if (!Alive(tr) || g_vendos.size() >= 64) continue;
        VendoHere v = {};
        v.scrollsAt = v.scrollTil = v.turnedAt = v.viewsAt = -1e9;
        v.h = il2cpp_gchandle_new(o, false);
        v.pos = GetPos(tr);
        g_vendos.push_back(v);
        LOG("a vending machine at (%.1f, %.1f, %.1f)", v.pos.x, v.pos.y, v.pos.z);
    }
}
static void ForgetVendos() {
    for (auto& v : g_vendos) {
        il2cpp_gchandle_free(v.h);
        FreeHandle(v.state);
        FreeHandle(v.sensor);
        FreeHandle(v.volume);
        ForgetScrolls(v);
        ForgetButtons(v);
        ForgetViews(v);
    }
    g_vendos.clear();
    g_vendoScrollMsgs.clear();
}

static float* VendoTimerEnd(Il2CppObject* vendo, int k, float* now) {  // a BoolTimer: when it ends, and whether in unscaled time
    char* t = (char*)vendo + (k ? VD.offChute : VD.offTray);
    const MethodInfo* m = *(bool*)(t + 4) ? VD.mUnscaled : VD.mTime;
    *now = ((float (*)(const MethodInfo*))MethodPtr(m))(m);
    return (float*)t;
}

static void VendoFrame(double now, bool together) {
    if (!VD.ok) return;
    KeeperFrame(now, together);
    VendoSpitsOut();
    if (GroupSession() != g_vendoPeer) {  // another game of theirs: the numbers start again
        g_vendoPeer = GroupSession();
        for (auto& v : g_vendos) {
            v.known = false;
            if (FriendsIn() < 2) v.rev = 0, memset(v.theirs, 0, sizeof(v.theirs));
        }
    }
    static uint32_t with = 0;
    const uint32_t here = together ? SessionsHere() : 0;
    for (int s = 1; s < kMaxPlayers && here != with; s++)
        if (!SlotHere(s))
            for (auto& v : g_vendos) v.theirs[NumberOf(s)] = 0;
    if (together && (!g_vendoTogether || here != with))  // they've just come here: they hear how everything is
        for (auto& v : g_vendos) {
            v.atItTold = 0;
            if (!VD.oneScrolls) continue;
            v.known = v.scrollTold = false;
            for (auto& m : v.timer) m = VendoTimer();  // a tray that's still out
        }
    g_vendoTogether = together, with = here;
    WholeFrame(now, together);  // before the single news: those are newer
    for (size_t i = 0; i < g_vendoMsgs.size();) {
        VendoMsg& m = g_vendoMsgs[i];
        VendoHere* best = nullptr;
        for (auto& v : g_vendos) {
            float x = v.pos.x - m.pos.x, y = v.pos.y - m.pos.y, z = v.pos.z - m.pos.z;
            if (x * x + y * y + z * z < 0.5f * 0.5f) best = &v;
        }
        if (!best && now - m.at < 20.0) {  // not looked for yet
            i++;
            continue;
        }
        Il2CppObject* o = best ? il2cpp_gchandle_get_target(best->h) : nullptr;
        if (best && m.timers && (m.menu & 0x80)) best->theirs[m.player] = m.menu & 1;
        if (m.timers && UAlive(o) && VD.timersOk) {
            for (int k = 0; k < 2 && !m.no; k++) {
                float t, *end = VendoTimerEnd(o, k, &t);
                if (!(m.left[k] > 0) || m.left[k] > 30.f) continue;
                if (*end < t + m.left[k]) *end = t + m.left[k];
                best->timer[k].theirEnd = t + m.left[k];
            }
        } else if (best && m.no) {  // 134: theirs goes back to yours, with a number above the one they gave it
            best->rev = std::max(best->rev, m.rev) + 1;
            if (GroupSession()) SendVendo(*best);
        } else if (best && !m.timers && (m.rev > best->rev || (m.rev == best->rev && TheirsFirst(m.player)))) {
            best->rev = m.rev;
            best->known = true;
            if (!(m.page == best->page)) ForgetPlaces(*best, now);
            best->waiting = !(best->state && m.page == best->page && !best->waiting);
            best->page = m.page;
            best->since = now;
            best->tried = -1e9;
        }
        g_vendoMsgs.erase(g_vendoMsgs.begin() + i);
    }
    for (auto& v : g_vendos) {
        Il2CppObject* o = il2cpp_gchandle_get_target(v.h);
        Il2CppObject* os = VendoOs(v);
        if (!os) v.osAt = 0;
        else if (!v.osAt) v.osAt = now;
        MenuFrame(v, together);
        bool wasOwn = v.own;
        if (os) v.own = InSettings(os);
        if (wasOwn != v.own) {
            NLOG("vendo: you %s the settings: %s", v.own ? "opened" : "left", v.own ? "what's in them is only on your screen" : "your screen is shared again");
            v.since = now, v.tried = -1e9;
        }
        bool ready = os && !v.own && !v.shut;  // 134: on one that's off for you nothing is pressed or told
        ButtonsFrame(v, ready, now, together);  // before ScrollsFrame: the presses are in the same messages
        ViewsFrame(v, ready, now, together);    // vview; the same
        if (VD.scrollOk) ScrollsFrame(v, ready, now, together);
        if (!os) continue;
        Il2CppObject* st = RefAt(os, VD.offState);
        if (!v.state) {  // first look
            LearnAppPages(os);
            RememberState(v, os);
            VendoPage p = ToldPage(v, os);
            if (!v.waiting) v.page = p;
            else if (p == v.page) v.waiting = false;
        } else if (il2cpp_gchandle_get_target(v.state) != st) {  // somebody here turned a page
            RememberState(v, os);
            VendoPage p = ToldPage(v, os);
            if (v.own && !SettingsTogether()) {  // nothing to tell
            } else if (wasOwn && v.waiting && !SettingsTogether()) {  // out of the settings: the page they opened meanwhile comes now
                if (p == v.page) v.waiting = false;
            } else if (!(p == v.page) || v.waiting) {
                v.page = p;
                ForgetPlaces(v, now);
                v.touchedAt = now;
                v.rev++;
                v.waiting = false;
                v.known = true;
                if (GroupSession()) SendVendo(v);
                NLOG("vendo: you opened %s", p.app.c_str());
            }
        }
        if (v.waiting && (!v.own || SettingsTogether()) && now - v.tried > 0.25) {
            v.tried = now;
            bool last = now - (VendoAllOn() ? fmax(v.since, v.osAt) : v.since) > 6.0;  // from when its screen started
            if (ShowPage(v, os, last) || last) {
                v.waiting = false;
                v.turnedAt = now;
                NLOG("vendo: your friend opened %s%s", v.page.app.c_str(), last ? " (its page isn't here)" : "");
            }
        }
        if (VendoAllOn() && together && KeeperKnown() && KeepsPlace() && !v.known && v.state) {  // a friend who just came: this is how it is
            v.known = v.scrollTold = true;
            v.rev++;
            SendWhole(v, os, 1, true, now);
        }
        const float ax = v.pos.x - g_myHeadPos.x, ay = v.pos.y - g_myHeadPos.y, az = v.pos.z - g_myHeadPos.z;
        if (VendoAllOn() && together && KeeperKnown() && v.known && !v.own && !v.shut && !v.waiting && now - v.checkAt > 1.0 && now - v.turnedAt > 1.0 && ax * ax + ay * ay + az * az < 8.f * 8.f) {
            v.checkAt = now;
            SendWhole(v, os, 2, false, now);
        }
        if (!VendoAllOn() && together && LeadsHere() && !v.known) {  // a friend who just came: ours is how it is
            v.known = true;
            v.rev++;
            SendVendo(v);
        }
        if (together && (VendoAllOn() ? KeeperKnown() && KeepsPlace() : LeadsHere()) && !v.scrollTold && VD.oneScrolls) {
            v.scrollTold = true;
            for (auto& s : v.seen) SendScroll(v, s.key, s.axes, s.p, 0, VSF_CATCHUP);
            if (!v.seen.empty()) NLOG("vendo: told your friend where %d list(s) are scrolled", (int)v.seen.size());
        }
        if (!together || !VD.timersOk || !UAlive(o)) continue;
        float left[2] = {0, 0};
        bool send = false;
        for (int k = 0; k < 2; k++) {
            VendoTimer& m = v.timer[k];
            float t, end = *VendoTimerEnd(o, k, &t);
            // set here, not by the friend; (an open app sets it every frame: a little more each time)
            if (end <= t || end <= m.theirEnd + 0.05f || end <= m.sentEnd + 0.05f) continue;
            left[k] = end - t + 0.6f;
            send |= now - m.sent > 0.4;
        }
        if (!send) continue;
        for (int k = 0; k < 2; k++)
            if (left[k] > 0) {
                float t;
                v.timer[k].sentEnd = *VendoTimerEnd(o, k, &t);
                v.timer[k].sent = now;
            }
        SendVendoOpen(v, left);
    }
}
