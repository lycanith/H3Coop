// Sixth scenario of net_test ("stores"): both games stocked a store at random
#include <map>
static FClass kStore{"Store"}, kSBox{"StoreBox"}, kShelf{"StoreShelf"}, kHome{"TeleportHomeIfLeaveVolume"};
enum { O_BX_DEF = 0x20, O_BX_SOLD = 0x28, O_BX_TAG = 0x29, O_BX_SALE = 0x2a, O_BX_SEC = 0x30, O_BX_ST = 0x38, O_BX_HOME = 0x40, O_BX_PRICE = 0x48, O_STORE_BOXES = 0x20, O_SHELF_BOXES = 0x20, O_HOME_POSE = 0x20 };
// the pull tag
enum { O_BX_VFX = 0x18, O_BX_TGROUP = 0x50, O_BX_TINTER = 0x58, O_BX_RIP = 0x60, O_BX_TEAR = 0x68, O_BX_STRING = 0x6c, O_BX_THOLD = 0x70, O_BX_SIZE = 0x7c, O_BX_TSND = 0x88, O_BX_TPLAYS = 0x98 };
static FClass kFromRef{"SpawnedFromReference"}, kAudioS{"Audio"}, kParamsS{"SoundParams"}, kPlayingS{"PlayingSound"}, kTupleS{"ValueTuple"};
static FakeMI g_stopS{(void*)32, "Stop", 0};
static FObj *g_audioS, *g_vfxPrefab, *g_tagVfx = nullptr;
static bool g_storesHost = false;
static int g_bursts = 0, g_handOvers = 0, g_tearSounds = 0, g_tearStops = 0, g_boxOpens = 0; static bool g_tearRight = false; static Vec3 g_burstAt;
static void* TupleArray(const char* name, float v) {
    char* a = (char*)calloc(1, 0x30); *(FClass**)a = &kArr; *(uint64_t*)(a + 0x18) = 1;
    *(Il2CppString**)(a + 0x20) = MkStr(name); *(float*)(a + 0x28) = v; return a;
}
static FObj *g_theStore, *g_shelf;
static int g_thanks = 0, g_refund = 0;
static FClass kBoxListC{"List`1"};
static char* BoxList(std::vector<FObj*> v) { char* l = MkList(v); *(FClass**)l = &kBoxListC; return l; }  // its RemoveAt: StoresInvoke
static std::vector<FObj*> StoreBoxes() {
    std::vector<FObj*> v; char* l = FLD(g_theStore, O_STORE_BOXES, char*);
    for (int i = 0; i < *(int*)(l + 0x18); i++) v.push_back(((FObj**)(*(char**)(l + 0x10) + 0x20))[i]);
    return v;
}
static FObj* BoxOn(FObj* st, FObj* def, int price, const char* section) {
    FObj *go = st->go, *b = New(&kSBox), *home = New(&kHome); FLD(b, O_BX_SALE, bool) = true;
    b->go = home->go = go; go->comps.push_back(b); go->comps.push_back(home);
    FLD(b, O_BX_DEF, FObj*) = def; FLD(b, O_BX_SEC, Il2CppString*) = MkStr(section); FLD(b, O_BX_ST, FObj*) = st; FLD(b, O_BX_HOME, FObj*) = home; FLD(b, O_BX_PRICE, int) = price;
    FObj *tg = New(&kGO, "Tag group"), *tag = New(&kInter), *rip = New(&kRend), *from = New(&kFromRef);  // places in tg, tag->go: local ones
    tag->go = New(&kGO, "Tag"); tag->go->comps = {tag}; rip->go = New(&kGO, "Rip"); rip->go->pos = {0, 1, 1}; from->go = go; tg->active = false;
    FLD(tag, O_IN_GRAB, bool) = true; go->comps.push_back(tag); go->comps.push_back(from);
    if (def->name == "Item_E") FLD(tag, O_IN_VRB, FObj*) = VrbOf(st);  // one whose tag says it's on the box's own body
    FLD(b, O_BX_TGROUP, FObj*) = tg; FLD(b, O_BX_TINTER, FObj*) = tag; FLD(b, O_BX_RIP, FObj*) = rip; FLD(b, O_BX_SIZE, Vec3) = {0.2f, 0.3f, 0.4f}; FLD(b, O_BX_VFX, FObj*) = g_vfxPrefab;
    for (int i = 0; i < 16; i++) FLD(b, O_BX_TSND + i, uint8_t) = 0x41 + i;
    return b;
}
static FObj* PutBox(FObj* def, int price, const char* section, Vec3 p) {
    FObj* b = BoxOn(MakeItem("StoreBox(Clone)", p, 0), def, price, section);
    auto v = StoreBoxes(); v.push_back(b); FLD(g_theStore, O_STORE_BOXES, char*) = BoxList(v);
    return b;
}
// one that lies in the level: not for sale, its tag only out while it's in a hand
static std::vector<FObj*> g_lootBoxes;
static void GiftWrapOn(FObj* st);  // gifts.inc
static void AddLootBox(FObj* st) { FObj* b = BoxOn(st, Def("Item_Prize"), 0, ""); FLD(b, O_BX_SALE, bool) = false; g_lootBoxes.push_back(b); GiftWrapOn(st); }
static void TagOpens(FObj* b); static bool g_gripped[2];
static FObj* LootBox() { for (FObj* b : g_lootBoxes) if (Live(b)) return b; return nullptr; }
static FObj* BoxWith(const char* def) { for (auto* b : StoreBoxes()) if (Live(b) && FLD(b, O_BX_DEF, FObj*)->name == def) return b; return nullptr; }
static int LiveBoxes() { int n = 0; for (auto* b : StoreBoxes()) n += Live(b); return n; }
// N1: Store.Update, when the discount has changed: a new price on every box that isn't sold, without asking whether it's there
static FakeMI g_removeAt = {nullptr, "RemoveAt", 1}; static int g_priceErrors = 0; static float g_discount = 1, g_oldDiscount = 1;
static void StoreUpdate() {
    if (g_discount == g_oldDiscount) return;
    for (auto* b : StoreBoxes()) if (!FLD(b, O_BX_SOLD, bool) && !Live(b)) { g_priceErrors++; return; }
    g_oldDiscount = g_discount;
}
static bool StoresInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** out) {
    *out = nullptr;
    if (!SH.ok || !m) return false;
    if (m == (const MethodInfo*)&g_removeAt) { char* l = (char*)self; int i = *(int*)a[0], &n = *(int*)(l + 0x18); FObj** v = (FObj**)(*(char**)(l + 0x10) + 0x20);
        for (; i + 1 < n; i++) v[i] = v[i + 1]; n--; return true; }
    if (m == SH.mShelves) { *out = (Il2CppObject*)MkList({g_shelf}); return true; }
    if (m == SH.mSpawn) {  // only where there's room on a shelf; anywhere on it
        char* l = FLD(g_shelf, O_SHELF_BOXES, char*); char sec[64]; Utf16ToUtf8((Il2CppString*)a[2], sec, sizeof(sec));
        if (*(int*)(l + 0x18) < 4) { *(int*)(l + 0x18) += 1; PutBox((FObj*)a[0], *(int*)a[1], sec, {rand() % 100 * 0.01f, 1, -5}); }
        return true;
    }
    if (m == SH.mVfx) { g_bursts += a[0] == g_vfxPrefab; g_burstAt = ((FObj*)self)->go->pos; g_tagVfx = New(&kGO, "Burst"); *out = (Il2CppObject*)g_tagVfx; return true; }
    if (m == IB.mOpen && IB.mOpen) { TagOpens((FObj*)self); return true; }
    if (m == PT.mGrip && PT.mGrip) { static char box[2][0x20]; const int h = self == (void*)g_hand[1]; *(bool*)(box[h] + 0x10) = g_gripped[h]; *out = (Il2CppObject*)box[h]; return true; }
    if (m == IB.mEnableTag) { FObj* b = (FObj*)self; FLD(b, O_BX_TGROUP, FObj*)->active = true; FLD(b, O_BX_TGROUP, FObj*)->pos = {9, 9, 9}; FLD(b, O_BX_TEAR, float) = 0; return true; }
    if (m == SH.mHandOver) { g_handOvers += a[0] == g_tagVfx; return true; }
    if (m == FX.mParamsCtor) return true;
    if (m == FX.mPlay) {
        void* ex = FLD((FObj*)a[1], 0x40, void*); char nm[32] = ""; if (ex) Utf16ToUtf8(*(Il2CppString**)((char*)ex + 0x20), nm, sizeof(nm));
        g_tearSounds++; g_tearRight = ((uint8_t*)a[0])[0] == 0x41 && ((uint8_t*)a[0])[15] == 0x50 && !strcmp(nm, "TearSpeed") && *(float*)((char*)ex + 0x28) == 0.7f;
        *out = (Il2CppObject*)New(&kPlayingS); return true;
    }
    if (m == (const MethodInfo*)&g_stopS) { g_tearStops++; return true; }
    if (m == SH.mThanks) { g_thanks++; return true; }
    if (m == SH.mRefund) { g_refund += ((int*)a[0])[3]; return true; }
    return false;
}
static void* StoresFind(Il2CppObject* type, int inactive, int sort, const MethodInfo* m) {
    if (type == (Il2CppObject*)&kStore) return MkArray({g_theStore});
    if (type == (Il2CppObject*)&kAudioS) return MkArray({g_audioS});
    return f_findByType(type, inactive, sort, m);
}

// StoreBox.OnUpdate, for the tag
static void GiftBoxOpens(FObj* box);  // gifts.inc
static float g_pull = 0;
static Vec3 PulledTo() { return {0.05f, -0.1f - 0.3f * g_pull, 0.02f}; }
static Vec3 Corner() { return g_storesHost ? Vec3{0.1f, 0.15f, 0.2f} : Vec3{-0.1f, 0.15f, -0.2f}; }
static bool PullsTag(FObj* b) { FObj* t = FLD(b, O_BX_TINTER, FObj*); return FLD(g_hand[0], O_HOLD_IN, FObj*) == t || FLD(g_hand[1], O_HOLD_IN, FObj*) == t; }
static void LetTagGo(FObj* b) { for (int h = 0; h < 2; h++) if (FLD(g_hand[h], O_HOLD_IN, FObj*) == FLD(b, O_BX_TINTER, FObj*)) FLD(g_hand[h], O_HOLD_IN, FObj*) = nullptr; }
static bool GrabTag(int h, FObj* b, bool force = false) {
    FObj* t = FLD(b, O_BX_TINTER, FObj*);
    if (!FLD(b, O_BX_TGROUP, FObj*)->active || (!force && !FLD(t, O_IN_GRAB, bool))) return false;
    FLD(g_hand[h], O_HOLD, FObj*) = nullptr; FLD(g_hand[h], O_HOLD_IN, FObj*) = t; return true;
}
static void TagOpens(FObj* b);
static void TagsUpdate() {
    static std::map<FObj*, int> timer;
    std::vector<FObj*> all = StoreBoxes(); all.insert(all.end(), g_lootBoxes.begin(), g_lootBoxes.end());
    for (FObj* b : all) {
        FObj *tg = FLD(b, O_BX_TGROUP, FObj*), *tag = FLD(b, O_BX_TINTER, FObj*), *rip = FLD(b, O_BX_RIP, FObj*);
        if (Live(b) && !FLD(b, O_BX_SALE, bool)) {
            FObj* st = FLD(b, O_BX_ST, FObj*); bool held = FLD(g_hand[0], O_HOLD, FObj*) == st || FLD(g_hand[1], O_HOLD, FObj*) == st;
            if (held) FLD(b, O_BX_TAG, bool) = true; else if (tg->active && !PullsTag(b)) FLD(b, O_BX_TAG, bool) = false;
        }
        if (Live(b) && !FLD(b, O_BX_TAG, bool)) tg->active = false;
        if (!Live(b) || !FLD(b, O_BX_TAG, bool)) continue;
        if (!tg->active) { if (++timer[b] >= 6) tg->active = true, tg->pos = Corner(), tg->rot = {0, 0, 0, 1}, FLD(b, O_BX_TEAR, float) = 0; continue; }
        float &tear = FLD(b, O_BX_TEAR, float), &str = FLD(b, O_BX_STRING, float); Vec3 &hold = FLD(b, O_BX_THOLD, Vec3);
        if (tag->forceDrops) tag->forceDrops = 0, LetTagGo(b);
        if (!PullsTag(b)) {
            FLD(b, O_BX_TPLAYS, FObj*) = nullptr;
            str = str > 0.05f ? str - 0.05f : 0; float root = -tear * 0.3f;
            tag->go->pos = {hold.x * str, root + (hold.y - root) * str, hold.z * str};
            continue;
        }
        str = 1; hold = tag->go->pos = PulledTo(); tag->go->rot = {0, 0.6f, 0, 0.8f};
        if (g_pull > tear) {
            tear = g_pull; rip->go->pos.x = 0.3f * tear;
            if (!FLD(b, O_BX_TPLAYS, FObj*)) { FObj *s = New(&kPlayingS), *p = New(&kParamsS); FLD(p, 0x40, void*) = TupleArray("TearSpeed", 0.7f); FLD(s, 0x20, FObj*) = p; FLD(b, O_BX_TPLAYS, FObj*) = s; }
        }
        if (tear < 1) continue;
        TagOpens(b);
    }
}
static void TagOpens(FObj* b) {  // StoreBox.Open
        g_boxOpens++;
        GiftBoxOpens(b);
        LetTagGo(b); Vec3 p = b->go->pos; FObj* o = MakeItem(FLD(b, O_BX_DEF, FObj*)->name.c_str(), {p.x, p.y + 0.1f, p.z}, 0);
        for (int h = 0; h < 2; h++) if (FLD(g_hand[h], O_HOLD, FObj*) == FLD(b, O_BX_ST, FObj*)) Drop(h);
        Kill(b->go); g_itemSceneSince = NowSec() - 30; hk_StorableStart((Il2CppObject*)o, nullptr);
}
static void TagsSetup(bool host) {
    g_storesHost = host; g_audioS = New(&kAudioS); g_vfxPrefab = New(&kGO, "OpenVFX");
    IB.ok = true; IB.offSale = O_BX_SALE; IB.mEnableTag = MI(209); IB.mOpen = MI(210); PT.mGrip = MI(211); SH.boxType = (Il2CppObject*)&kSBox;
    SH.tagOk = true; SH.offTagGroup = O_BX_TGROUP; SH.offTagInter = O_BX_TINTER; SH.offRip = O_BX_RIP; SH.offTear = O_BX_TEAR; SH.offStrLerp = O_BX_STRING; SH.offHoldPos = O_BX_THOLD;
    SH.offBoxSize = O_BX_SIZE; SH.offTearSnd = O_BX_TSND; SH.offTearPlays = O_BX_TPLAYS; SH.offVfx = O_BX_VFX; SH.mVfx = MI(205); SH.mHandOver = MI(206); SH.fromRefType = (Il2CppObject*)&kFromRef;
    H.mGetLocalScale = MI(f_getLP); U.mSetLocalScale = MI(f_setLP);  // the rip has nothing but a size
    FX.soundOk = true; FX.Audio = (Il2CppClass*)&kAudioS; FX.SoundParams = (Il2CppClass*)&kParamsS; FX.ParamTuple = (Il2CppClass*)&kTupleS; FX.mParamsCtor = MI(207); FX.mPlay = MI(208);
    FX.spTransform = 0x20; FX.spWorld = 0x28; FX.spExtra = 0x40;
    il2cpp_class_get_field_from_name = [](Il2CppClass* k, const char* n) { return k == (Il2CppClass*)&kPlayingS && !strcmp(n, "Params") ? (FieldInfo*)k : (FieldInfo*)nullptr; };
    il2cpp_field_get_offset = [](FieldInfo*) -> size_t { return 0x20; };
    il2cpp_class_get_type = [](Il2CppClass* k) { return (const Il2CppType*)k; };
    il2cpp_type_get_object = [](const Il2CppType* t) { return (Il2CppObject*)t; };
    il2cpp_class_get_methods = [](Il2CppClass* k, void** it) -> const MethodInfo* {
        if (*it) return nullptr; *it = (void*)1;
        return k == (Il2CppClass*)&kFirearm ? (const MethodInfo*)&g_getBarrels : k == (Il2CppClass*)&kPlayingS ? (const MethodInfo*)&g_stopS : k == (Il2CppClass*)&kBoxListC ? (const MethodInfo*)&g_removeAt : nullptr; };
    il2cpp_array_new = [](Il2CppClass* k, uintptr_t n) -> Il2CppObject* { return (Il2CppObject*)(k == (Il2CppClass*)&kTupleS ? TupleArray("", 0) : MkArray(std::vector<FObj*>(n))); };
}

static int StoresTags(bool host, double secs);
static int StoresGifts(bool host, double secs);
static int StoresGuard(bool host, double secs);
static int Stores(bool host, double secs) {
    TagsSetup(host);
    g_theStore = New(&kStore); g_theStore->go = New(&kGO, "GunStore"); g_theStore->go->pos = {0, 0, -5};
    FLD(g_theStore, O_STORE_BOXES, char*) = BoxList({});
    g_shelf = New(&kShelf); FLD(g_shelf, O_SHELF_BOXES, char*) = MkList({g_theStore, g_theStore, g_theStore, g_theStore});  // full
    H.mFindByType = MI(StoresFind);
    H.mFindAll = MI(+[](Il2CppObject*, const MethodInfo*) -> void* { return MkArray({g_roundDef, Def("Item_A"), Def("Item_B"), Def("Item_C"), Def("Item_D"), Def("Item_E"), Def("Item_F")}); });
    H.mBehaviourEnabled = MI(+[](Il2CppObject* c, bool on, const MethodInfo*) { ((FObj*)c)->active = on; });
    il2cpp_domain_get = []() -> Il2CppDomain* { return nullptr; };  // no class is found by name: this is no sandbox
    il2cpp_domain_get_assemblies = [](Il2CppDomain*, size_t* n) -> const Il2CppAssembly** { *n = 0; return nullptr; };
    NA.offInStorage = 0x70;
    SH.tried = SH.ok = true; SH.storeType = (Il2CppObject*)&kStore;
    SH.offBoxes = O_STORE_BOXES; SH.offContents = O_BX_DEF; SH.offSold = O_BX_SOLD; SH.offTag = O_BX_TAG; SH.offSection = O_BX_SEC; SH.offStorable = O_BX_ST;
    SH.offHome = O_BX_HOME; SH.offHomePose = O_HOME_POSE; SH.offShelfBoxes = O_SHELF_BOXES; SH.offMoney = 12;
    SH.mShelves = MI(201); SH.mSpawn = MI(202); SH.mThanks = MI(203); SH.mRefund = MI(204);
    SH.mPrice = SH.mPays = MI(+[](Il2CppObject* b, const MethodInfo*) { return FLD((FObj*)b, O_BX_PRICE, int); });
    if (host) {
        PutBox(Def("Item_A"), 100, "guns", {0.1f, 1, -5}); PutBox(Def("Item_B"), 200, "guns", {0.3f, 1, -5}); PutBox(Def("Item_C"), 50, "ammo", {0.5f, 1, -5});
        PutBox(Def("Item_D"), 70, "ammo", {0.7f, 1, -5}); PutBox(Def("Item_E"), 60, "ammo", {0.9f, 1, -5});
    } else {
        PutBox(Def("Item_F"), 300, "guns", {0.2f, 1, -5}); PutBox(Def("Item_A"), 100, "guns", {0.8f, 1, -5}); PutBox(Def("Item_B"), 999, "guns", {0.6f, 1, -5});
    }
    if (getenv("STORES_GIFTS")) return StoresGifts(host, secs);
    if (getenv("STORES_TAGS")) return StoresTags(host, secs);
    if (getenv("STORES_GUARD")) return StoresGuard(host, secs);
    int failures = 0;
    auto check = [&](bool ok, const char* what) { printf("  %-84s %s\n", what, ok ? "OK" : "FAIL"); if (!ok) failures++; };
    auto near = [](FObj* b, Vec3 p) { if (!b) return false; Vec3 q = b->go->pos; return fabsf(q.x - p.x) + fabsf(q.y - p.y) + fabsf(q.z - p.z) < 0.06f; };
    auto item = [](FObj* b) { return FLD(b, O_BX_ST, FObj*); };
    auto sold = [](const char* n) { FObj* b = BoxWith(n); return b && FLD(b, O_BX_SOLD, bool); };
    auto buy = [](const char* n) { if (FObj* b = BoxWith(n)) FLD(b, O_BX_SOLD, bool) = true; };  // what StoreBox.Purchase leaves behind
    const Vec3 inHand = {0.3f, 1.2f, 0.5f};
    double start = NowSec(); std::vector<bool> done(40);
    auto at = [&](int i, double t) { if (done[i] || NowSec() - start + (host ? 0 : 0.2) < t) return false; done[i] = true; return true; };
    FObj *wasB = nullptr, *opened = nullptr;
    while (NowSec() - start < secs) {
        if (!host && !g_havePeer) g_havePeer = ResolvePeer();
        // the friend hears nothing for a moment, so that both really pay for the same box
        double t = NowSec() - start + (host ? 0 : 0.2);
        if (host || t < 8.9 || t > 9.2) Receive();
        for (int h = 0; h < 2; h++) if (FObj* st = FLD(g_hand[h], O_HOLD, FObj*)) st->go->pos = {g_handT[h]->pos.x, g_handT[h]->pos.y, g_handT[h]->pos.z + 0.1f};
        if (g_havePeer) {
            static uint32_t seq = 0; StatePacket sp = {}; memcpy(sp.magic, "H3C1", 4); sp.version = kProtocol; sp.seq = ++seq; sp.sceneHash = 7;
            SendNoLoss(&sp, sizeof(sp));
        }
        for (int h = 0; h < 2; h++) g_smooth[1 + h] = {g_handT[h]->pos.x, g_handT[h]->pos.y, g_handT[h]->pos.z, 0, 0, 0, 1};  // both hold their hands the same
        SendEvents(false);
        ItemsFrame((Il2CppObject*)g_player, 7, true, 0.011f);
        g_searchTurn = true; StoresFrame((Il2CppObject*)g_player, 7);
        MsgPump();
        StoreUpdate();
        if (at(21, 4.3)) g_discount = 0.8f;
        if (at(22, 4.5)) check(g_priceErrors == 0 && g_oldDiscount == g_discount, "the discount changes: every box gets its new price, none that was taken away here is asked (N1)");
        if (at(23, 11.3)) g_discount = 0.7f;  // the joiner's Item_A was just taken away once more
        if (at(24, 11.5)) check(g_priceErrors == 0 && g_oldDiscount == g_discount, "...and again, after one was opened and the host's stock came anew");
        if (host) {
            if (at(31, 4.8)) {  // 3456: TILLTWICE_OFF: the till on the counter, both boxes at it
                static FClass kTill{"StoreCheckOut"}; FObj* till = New(&kTill); static int scans; scans = 0; FLD(till, 0x20, char*) = BoxList({BoxWith("Item_B"), BoxWith("Item_C")}); g_tillNear = 0x20, g_tillType = 0x30;
                const auto was = orig_TillUpdate; orig_TillUpdate = [](Il2CppObject* t, const MethodInfo*) { char* l = FLD((FObj*)t, 0x20, char*); for (int i = 0; i < 2; i++) scans += (FLD(((FObj**)(*(char**)(l + 0x10) + 0x20))[i], O_BX_SALE, bool) && !FLD(((FObj**)(*(char**)(l + 0x10) + 0x20))[i], O_BX_SOLD, bool)) << i; };
                if (TEST_SWITCH("TILLTWICE_OFF")) orig_TillUpdate((Il2CppObject*)till, nullptr); else hk_TillUpdate((Il2CppObject*)till, nullptr);
                const int first = scans; FLD(till, 0x30, int) = 1; scans = 0; hk_TillUpdate((Il2CppObject*)till, nullptr); orig_TillUpdate = was;
                check(first == 2 && scans == 3 && FLD(BoxWith("Item_B"), O_BX_SALE, bool), "3456: the box your friend carries past the till isn't sold here too (their game takes the money, once); others are, and a scanner in your hand scans any (74)");
            }
            if (at(1, 4.9)) check(near(BoxWith("Item_B"), inHand) && !GrabAllowed(item(BoxWith("Item_B"))), "the box the friend took is in their hand here too, and can't be grabbed");
            if (at(2, 5.3)) buy("Item_C");
            if (at(3, 5.9)) check(sold("Item_B") && g_thanks == 1 && g_refund == 0, "the friend bought a box: sold here too, nobody here paid for it");
            if (at(4, 7.0)) check(near(BoxWith("Item_B"), {2, 1, -3}) && GrabAllowed(item(BoxWith("Item_B"))) && !item(BoxWith("Item_B"))->kin, "put down: it lies there, and can be grabbed again");
            if (at(5, 7.2)) Grab(1, item(BoxWith("Item_E")), true);
            if (at(6, 8.0)) { check(FLD(g_hand[1], O_HOLD, FObj*) == item(BoxWith("Item_E")), "both reached for the same box: the host keeps it"); Drop(1); BoxWith("Item_E")->go->pos = {1, 1, -3}; }
            if (at(7, 9.0)) buy("Item_D");
            if (at(8, 9.9)) check(g_refund == 0 && sold("Item_D"), "both paid for the same box: the host's purchase counts");
            if (at(9, 11.0)) { check(!BoxWith("Item_B") && Count("Item_B") == 1, "the friend opened a box: it's gone, what was in it is here once"); check(LiveBoxes() == 4, "all other boxes are still there"); }
        } else {
            if (at(1, 4.2)) {
                check(LiveBoxes() == 5 && !BoxWith("Item_F"), "the host's boxes, and only those");
                check(near(BoxWith("Item_A"), {0.1f, 1, -5}) && near(BoxWith("Item_B"), {0.3f, 1, -5}) && near(BoxWith("Item_E"), {0.9f, 1, -5}), "each where the host has it");
                check(BoxWith("Item_B") && FLD(BoxWith("Item_B"), O_BX_PRICE, int) == 200, "at the host's price");
                wasB = BoxWith("Item_B"); if (wasB) Grab(1, item(wasB));
            }
            if (at(2, 5.0)) buy("Item_B");
            if (at(3, 5.9)) {
                check(sold("Item_C") && g_refund == 0, "the host bought a box: sold here too");
                check(Live(wasB) && FLD(g_hand[1], O_HOLD, FObj*) == item(wasB) && near(wasB, inHand), "and the box in our hand is still there");
                check(LiveBoxes() == 5, "and so are all the others");
                Drop(1); wasB->go->pos = {2, 1, -3};
            }
            if (at(4, 7.2)) Grab(1, item(BoxWith("Item_E")), true);
            if (at(5, 7.9)) check(!FLD(g_hand[1], O_HOLD, FObj*) && near(BoxWith("Item_E"), inHand), "both reached for the same box: it's in the host's hand");
            if (at(6, 8.8)) check(near(BoxWith("Item_E"), {1, 1, -3}), "and lies where the host put it");
            if (at(7, 9.1)) buy("Item_D");
            if (at(8, 9.9)) check(g_refund == 70, "both paid for the same box: ours is paid back, once");
            if (at(9, 10.0)) {  // StoreBox.Open: what's in it appears, the box goes
                opened = MakeItem("Item_B", {2, 1.1f, -3}, 0); Kill(wasB->go); g_itemSceneSince = NowSec() - 30; hk_StorableStart((Il2CppObject*)opened, nullptr);
            }
            if (at(10, 11.0)) {
                check(Count("Item_B") == 1 && LiveBoxes() == 4, "opening a box leaves one of what was in it");
                std::vector<Il2CppObject*> off; HideShopBoxes(off);
                check(off.size() == 2, "leaving: the paid boxes are stored by the host's game only");
            }
        }
        if (!host && at(11, 11.15)) {  // what a host who started over would say: its first box is another one
            uint16_t numA = 0, numE = 0;
            for (auto& b : g_shopBoxes) { if (!strcmp(b.name, "Item_A")) numA = b.num; if (!strcmp(b.name, "Item_E")) numE = b.num; }
            StockMsg m; m.pos = {0, 0, -5};
            m.e.push_back({numA, Fnv("Item_F"), "", "guns", 300, 0, {0.4f, 1, -5, 0, 0, 0, 1}, false});
            m.e.push_back({numE, Fnv("Item_E"), "", "ammo", 60, 0, {0.6f, 1, -5, 0, 0, 0, 1}, false});
            g_stockMsgs.push_back(m);
        }
        if (!host && at(12, 11.7)) check(near(BoxWith("Item_F"), {0.4f, 1, -5}) && !BoxWith("Item_A") && near(BoxWith("Item_E"), {0.6f, 1, -5}), "the host started over and counts anew: its boxes again, none mixed up");
        if (at(20, 10.9)) { int n = 0; for (auto& i : g_net) n += UAlive(i.key) && ((FObj*)i.key)->go->name == "StoreBox(Clone)"; check(n == 0, "no box is a shared item of its own as well"); }
        usleep(11000);
    }
    printf(failures ? "SOME FAILED\n" : "ALL OK\n");
    _exit(failures ? 1 : 0);
}

// The tags of bought boxes
static bool CopyIsMine(FObj* b) { NetItem* n = b ? NetByKey((Il2CppObject*)VrbOf(FLD(b, O_BX_ST, FObj*))) : nullptr; return !n || n->mine; }
static int StoresTags(bool host, double secs) {
    int failures = 0;
    auto check = [&](bool ok, const char* what) { printf("  %-84s %s\n", what, ok ? "OK" : "FAIL"); if (!ok) failures++; };
    auto near = [](Vec3 q, Vec3 p, float by = 0.02f) { return fabsf(q.x - p.x) + fabsf(q.y - p.y) + fabsf(q.z - p.z) < by; };
    auto item = [](FObj* b) { return FLD(b, O_BX_ST, FObj*); };
    auto buy = [](const char* n) { if (FObj* b = BoxWith(n)) FLD(b, O_BX_SOLD, bool) = FLD(b, O_BX_TAG, bool) = true; };
    auto hangs = [&](const char* n, Vec3 p) { FObj* b = BoxWith(n); return b && FLD(b, O_BX_TGROUP, FObj*)->active && near(FLD(b, O_BX_TGROUP, FObj*)->pos, p); };
    auto tear = [](const char* n) { FObj* b = BoxWith(n); return b ? FLD(b, O_BX_TEAR, float) : -1.f; };
    const Vec3 hostCorner = {0.1f, 0.15f, 0.2f}, joinCorner = {-0.1f, 0.15f, -0.2f};
    if (host) buy("Item_C");  // long before the friend comes
    MakeItem("Item_LootBox", {5, 0, 5}, 0);  // 105: the level's, in both games
    double start = NowSec(); std::vector<bool> done(60);
    auto at = [&](int i, double t) { if (done[i] || NowSec() - start + (host ? 0 : 0.2) < t) return false; done[i] = true; return true; };
    bool grabbed = false; int opensWas = 0, burstsWas = 0; double tugAt = 0; auto tug = [&](int h, FObj* b) { grabbed = b && GrabTag(h, b); g_gripped[h] = grabbed; tugAt = NowSec(); };
    double pullSince = 0; float pullFrom = 0; bool pulling = false;
    auto pull = [&](float from) { pulling = true; pullSince = NowSec(); pullFrom = from; };
    while (NowSec() - start < secs) {
        if (!host && !g_havePeer) g_havePeer = ResolvePeer();
        Receive();
        g_pull = pulling ? fminf(1.f, pullFrom + (float)(NowSec() - pullSince) / 1.2f) : 0;
        for (int h = 0; h < 2; h++) if (FObj* st = FLD(g_hand[h], O_HOLD, FObj*)) st->go->pos = {g_handT[h]->pos.x, g_handT[h]->pos.y, g_handT[h]->pos.z + 0.1f};
        if (tugAt > 0) { const float down = fminf((float)(NowSec() - tugAt - 0.2) / 2.6f, 1.f); g_handT[1]->pos.y = 1.2f - 0.9f * fmaxf(down, 0.f); if (down >= 1) tugAt = 0, g_gripped[1] = false; } else if (NowSec() - start > 18.7) g_handT[1]->pos.y = 1.2f;
        for (int h = 0; h < 2; h++) g_hand[h]->pos = g_handT[h]->pos;
        TagsUpdate();
        if (g_havePeer) {
            static uint32_t seq = 0; StatePacket sp = {}; memcpy(sp.magic, "H3C1", 4); sp.version = kProtocol; sp.seq = ++seq; sp.sceneHash = 7;
            SendNoLoss(&sp, sizeof(sp));
        }
        for (int h = 0; h < 2; h++) g_smooth[1 + h] = {g_handT[h]->pos.x, g_handT[h]->pos.y, g_handT[h]->pos.z, 0, 0, 0, 1};
        SendEvents(false);
        ItemsFrame((Il2CppObject*)g_player, 7, true, 0.011f);
        g_searchTurn = true; StoresFrame((Il2CppObject*)g_player, 7);
        MsgPump();
        if (host) {
            if (at(1, 4.4)) buy("Item_B"), buy("Item_E");
            if (at(2, 5.8)) check(hangs("Item_A", joinCorner), "the friend bought the box in their hand: its tag hangs on their corner here too");
            if (at(3, 6.7)) check(hangs("Item_A", joinCorner) && hangs("Item_B", hostCorner) && hangs("Item_C", hostCorner), "put down: every tag stays where it was");
            if (at(4, 7.6)) {
                FObj* b = BoxWith("Item_B"); float f = tear("Item_B");
                check(b && f > 0.25f && f < 0.75f && FLD(b, O_BX_STRING, float) > 0.8f && fabsf(FLD(b, O_BX_RIP, FObj*)->go->pos.x - 0.3f * f) < 0.02f, "the friend pulls a tag: torn as far here, the string as long");
                FObj* t = b ? FLD(b, O_BX_TINTER, FObj*) : nullptr;
                check(t && fabsf(t->go->pos.y + 0.1f + 0.3f * f) < 0.05f && fabsf(t->go->pos.x - 0.05f) < 0.02f && fabsf(t->go->rot.y - 0.6f) < 0.05f, "...and the tag is where they have it");
                check(b && !GrabAllowed(item(b)) && !FLD(t, O_IN_GRAB, bool), "...and neither box nor tag can be grabbed meanwhile");
                check(g_tearSounds == 1 && g_tearRight && !g_tearStops, "...and tearing sounds here, the way it does there");
            }
            if (at(5, 9.0)) {
                check(!BoxWith("Item_B") && g_bursts == 1 && g_handOvers == 1 && near(g_burstAt, {0.3f, 1, -5}, 0.05f), "the friend tore it open: it bursts here once, where it lay");
                check(Count("Item_B") == 1 && !g_boxOpens, "...what was in it is here once, and our game opened nothing");
                check(g_tearSounds == 1 && g_tearStops == 1, "...and the tearing stops");
            }
            if (at(6, 9.3)) { GrabTag(1, BoxWith("Item_E"), true); pull(0); }
            if (at(7, 9.8)) check(PullsTag(BoxWith("Item_E")), "both pull the same tag at once: the host keeps it");
            if (at(8, 9.9)) LetTagGo(BoxWith("Item_E")), pulling = false;
            if (at(9, 10.9)) check(GrabAllowed(item(BoxWith("Item_E"))) && tear("Item_E") > 0.3f && tear("Item_E") < 0.75f, "let go of half torn: it stays like that");
            if (at(10, 12.0)) {
                FObj* b = BoxWith("Item_E");
                check(b && near(b->go->pos, {-0.3f, 1.2f, 0.5f}, 0.06f) && tear("Item_E") > 0.6f && FLD(b, O_BX_STRING, float) > 0.8f, "the friend holds a box and tears it with the other hand: seen here, in their hand");
            }
            if (at(11, 13.2)) check(!BoxWith("Item_E") && g_bursts == 2 && near(g_burstAt, {-0.3f, 1.2f, 0.5f}, 0.06f) && Count("Item_E") == 1, "...and it bursts there, once");
            FObj *lb = LootBox(), *lg = lb ? FLD(lb, O_BX_TGROUP, FObj*) : nullptr;
            static int flicker = 0; if (NowSec() - start > 14.0 && NowSec() - start < 14.5) flicker += !lg || !lg->active;
            static int sounds0 = 0; if (at(17, 13.35)) sounds0 = g_tearSounds;
            if (at(12, 13.4)) check(lb && !lg->active && Count("Item_LootBox") == 1, "a box lying in the level: its tag is in (105)");
            if (at(13, 14.5)) check(lb && Count("Item_LootBox") == 1 && lg->active && near(lg->pos, joinCorner) && !flicker, "the friend holds it: its tag hangs out here too, where they have it, and stays (105)");
            if (at(14, 15.3)) {
                float f = lb ? FLD(lb, O_BX_TEAR, float) : 0;
                check(f > 0.2f && f < 0.75f && FLD(lb, O_BX_STRING, float) > 0.8f && fabsf(FLD(lb, O_BX_RIP, FObj*)->go->pos.x - 0.3f * f) < 0.02f, "...they pull it: torn as far here (105)");
                check(g_tearSounds == sounds0 + 1 && g_tearRight, "...and it sounds here (105)");
            }
            if (at(15, 15.75)) check(lb && !lg->active && !FLD(lb, O_BX_SALE, bool) && !FLD(lb, O_BX_SOLD, bool), "put down half torn: its tag is in again (105)");
            if (at(16, 18.6)) printf("  (box %d, bursts %d at %.2f %.2f %.2f, prizes %d, opened %d)\n", lb != nullptr, g_bursts, g_burstAt.x, g_burstAt.y, g_burstAt.z, Count("Item_Prize"), g_boxOpens), check(!lb && g_bursts == 3 && near(g_burstAt, {-0.3f, 1.2f, 0.5f}, 0.06f) && Count("Item_Prize") == 1 && !g_boxOpens, "torn open: it bursts here too, and what was in it is here once (105)");
            // ==== one holds it, the other pulls its tag ====
            if (at(20, 19.0)) Grab(0, item(BoxWith("Item_C"))), opensWas = g_boxOpens, burstsWas = g_bursts;
            if (at(21, 20.5)) { FObj* b = BoxWith("Item_C"); const float f = tear("Item_C"); printf("  (torn %.2f)\n", f); check(b && FLD(g_hand[0], O_HOLD, FObj*) == item(b) && f > 0.1f && f < 0.95f && FLD(b, O_BX_STRING, float) > 0.8f, "we hold a box, the friend pulls its tag: it tears in our hand (3121)"); }
            if (at(22, 22.9)) printf("  (box %d, opened %d, bursts %d, Item_C %d)\n", BoxWith("Item_C") != nullptr, g_boxOpens - opensWas, g_bursts - burstsWas, Count("Item_C")), check(!BoxWith("Item_C") && g_boxOpens == opensWas + 1 && g_bursts == burstsWas && Count("Item_C") == 1, "...all the way: our game opens it, once, and what's in it is here once (3122)"), Drop(0);
            if (at(23, 25.4)) { FObj* b = LootBox(); tug(1, b); check(grabbed && !CopyIsMine(b), "the friend holds a box out of the level: we can take hold of its tag (3123)"); burstsWas = g_bursts, opensWas = g_boxOpens; }
            if (at(24, 28.6)) printf("  (box %d, opened %d, bursts %d, prizes %d)\n", LootBox() != nullptr, g_boxOpens - opensWas, g_bursts - burstsWas, Count("Item_Prize")), check(!LootBox() && g_boxOpens == opensWas && g_bursts == burstsWas + 1 && Count("Item_Prize") == 2, "...and tear it open in their hand: it bursts here, once, and our game made nothing (3124)");
        } else {
            if (at(1, 4.2)) check(hangs("Item_C", hostCorner), "bought before we came: its tag hangs where the host has it");
            if (at(2, 5.0)) { check(hangs("Item_B", hostCorner), "the host bought a box: its tag hangs on the host's corner here too"); Grab(0, item(BoxWith("Item_A"))); }
            if (at(3, 5.2)) buy("Item_A");
            if (at(4, 5.9)) { check(hangs("Item_A", joinCorner), "ours stays on ours"); Drop(0); BoxWith("Item_A")->go->pos = {2, 1, -3}; }
            if (at(5, 6.7)) check(hangs("Item_A", joinCorner) && hangs("Item_B", hostCorner) && hangs("Item_C", hostCorner), "put down: every tag stays where it was");
            if (at(6, 7.0)) { GrabTag(1, BoxWith("Item_B")); pull(0); }
            if (at(7, 9.0)) { pulling = false; check(!BoxWith("Item_B") && g_boxOpens == 1 && !g_bursts && Count("Item_B") == 1, "we tore it open: opened once, by our game alone"); }
            if (at(8, 9.25)) { grabbed = GrabTag(1, BoxWith("Item_E"), true); pull(0); }
            // a little before the host: what we say of it gets there first, and mustn't count later
            if (at(9, 9.8)) { check(grabbed && !PullsTag(BoxWith("Item_E")), "both pull the same tag at once: it's the host's"); pulling = false; }
            if (at(10, 11.2)) {
                float f = tear("Item_E"); FObj* b = BoxWith("Item_E");
                check(f > 0.3f && f < 0.75f && fabsf(FLD(b, O_BX_RIP, FObj*)->go->pos.x - 0.3f * f) < 0.02f && FLD(b, O_BX_STRING, float) < 0.01f, "the host let go of it half torn: so it is here, the tag sprung back");
                check(g_tearSounds == 1 && g_tearStops == 1, "...it sounded while they tore, and stopped");
                check(GrabAllowed(item(b)), "...and the box can be grabbed again");
                Grab(0, item(b));
            }
            if (at(11, 11.6)) { GrabTag(1, BoxWith("Item_E")); pull(tear("Item_E")); }
            if (at(12, 13.2)) check(!BoxWith("Item_E") && g_boxOpens == 2 && !g_bursts && Count("Item_E") == 1 && LiveBoxes() == 3, "torn open in our hand: opened once, all other boxes still there");
            if (at(19, 13.45)) pulling = false, Hover(0, FLD(LootBox(), O_BX_ST, FObj*));
            if (at(13, 13.6)) pulling = false, Grab(0, FLD(LootBox(), O_BX_ST, FObj*));
            if (at(14, 14.7)) { GrabTag(1, LootBox()); pull(0); }
            if (at(15, 15.35)) { LetTagGo(LootBox()); pulling = false; Drop(0); LootBox()->go->pos = {2, 0, 2}; }
            if (at(16, 15.9)) Grab(0, FLD(LootBox(), O_BX_ST, FObj*));
            if (at(17, 16.1)) { GrabTag(1, LootBox()); pull(0); }
            if (at(18, 18.6)) pulling = false, check(!LootBox() && g_boxOpens == 3 && !g_bursts && Count("Item_Prize") == 1, "a box out of the level, torn open: once, what was in it is here once (105)");
            if (at(20, 19.7)) { FObj* b = BoxWith("Item_C"); tug(1, b); check(grabbed && !GrabAllowed(item(b)), "the host holds a box: only its tag can be taken hold of (3125)"); opensWas = g_boxOpens, burstsWas = g_bursts; }
            if (at(21, 20.4)) check(BoxWith("Item_C") && !PullsTag(BoxWith("Item_C")) && tear("Item_C") > 0.1f && tear("Item_C") < 0.95f && g_boxOpens == opensWas, "...it goes with our hand and tears here, though our game's own hand lets go (3126)");
            if (at(22, 23.35)) printf("  (box %d, opened %d, bursts %d, Item_C %d)\n", BoxWith("Item_C") != nullptr, g_boxOpens - opensWas, g_bursts - burstsWas, Count("Item_C")), check(!BoxWith("Item_C") && g_boxOpens == opensWas && g_bursts == burstsWas + 1 && Count("Item_C") == 1, "...open: it bursts here, and what's in it comes from the host, once (3127)");
            if (at(23, 23.4)) { MakeItem("Item_LootBox", {2, 0, 2}, 0); Hover(0, FLD(LootBox(), O_BX_ST, FObj*)); }
            if (at(24, 23.7)) Grab(0, FLD(LootBox(), O_BX_ST, FObj*)), opensWas = g_boxOpens;
            if (at(25, 28.4)) printf("  (box %d, opened %d, prizes %d)\n", LootBox() != nullptr, g_boxOpens - opensWas, Count("Item_Prize")), check(!LootBox() && g_boxOpens == opensWas + 1 && Count("Item_Prize") == 2, "we hold a box out of the level, the host tears it open: our game opens it, once (3128)");
        }
        usleep(11000);
    }
    printf(failures ? "SOME FAILED\n" : "ALL OK\n");
    _exit(failures ? 1 : 0);
}
// STORES_GUARD=1
static int StoresGuard(bool host, double secs) {
    int failures = 0;
    auto check = [&](bool ok, const char* what) { printf("  %-84s %s\n", what, ok ? "OK" : "FAIL"); if (!ok) failures++; };
    auto sold = [](const char* n) { FObj* b = BoxWith(n); return b && FLD(b, O_BX_SOLD, bool); };
    auto buy = [](const char* n) { if (FObj* b = BoxWith(n)) FLD(b, O_BX_SOLD, bool) = true; };
    auto num = [](const char* n) { for (auto& b : g_shopBoxes) if (!strcmp(b.name, n)) return b.num; return (uint16_t)0; };
    auto near = [](FObj* b, Vec3 p) { if (!b) return false; Vec3 q = b->go->pos; return fabsf(q.x - p.x) + fabsf(q.y - p.y) + fabsf(q.z - p.z) < 0.06f; };
    double start = NowSec(); std::vector<bool> done(20);
    auto at = [&](int i, double t) { if (done[i] || NowSec() - start + (host ? 0 : 0.2) < t) return false; done[i] = true; return true; };
    if (host) HostSetStorage(false);
    while (NowSec() - start < secs) {
        if (!host && !g_havePeer) g_havePeer = ResolvePeer();
        HostSetFrame(NowSec());
        Receive();
        if (g_havePeer) {
            static uint32_t seq = 0; StatePacket sp = {}; memcpy(sp.magic, "H3C1", 4); sp.version = kProtocol; sp.seq = ++seq; sp.sceneHash = 7;
            SendNoLoss(&sp, sizeof(sp));
        }
        SendEvents(false);
        ItemsFrame((Il2CppObject*)g_player, 7, true, 0.011f);
        g_searchTurn = true; StoresFrame((Il2CppObject*)g_player, 7);
        MsgPump();
        StoreUpdate();
        if (host) {
            if (at(1, 5.2)) buy("Item_C");
            if (at(2, 6.8)) check(!sold("Item_B") && sold("Item_C") && LiveBoxes() == 5 && !g_refund, "not allowed: the guest bought a box: it isn't sold here; the host's own purchase is (134)");
            if (at(3, 9.5)) check(LiveBoxes() == 5 && !sold("Item_A") && g_refund == 0, "not allowed: a guest's game says it opened one, and that the host gets money: neither happens (134)");
        } else {
            if (at(1, 4.6)) buy("Item_B");
            if (at(2, 6.6)) check(BoxWith("Item_B") && !sold("Item_B") && Count("Item_B") == 0 && g_refund == 200 && near(BoxWith("Item_B"), {0.3f, 1, -5}) && num("Item_B") && LiveBoxes() == 5,
                                  "not allowed: the box we bought is on its shelf again, not sold, and the money is back, once (134)");
            if (at(3, 7.0)) {
                TellBox(SM_GONE, num("Item_A")); TellBox(SM_NO, num("Item_C"));
                Wr w = ShopMsg(SM_OPENED); w.u16(num("Item_D")); w.pose({0, 1, 0, 0, 0, 0, 1}); MsgSend(w.s);
            }
            if (at(4, 9.5)) check(LiveBoxes() == 5 && sold("Item_C") && g_refund == 200, "...and all of the host's boxes are still here (134)");
        }
        NetFlush();
        usleep(11000);
    }
    printf(failures ? "SOME FAILED\n" : "ALL OK\n");
    _exit(failures ? 1 : 0);
}
