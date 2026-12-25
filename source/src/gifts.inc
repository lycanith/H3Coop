// ==== the presents in the Hub (game build 200609) ====
// The game puts presents into the Hub at Meatmas: boxes like the shop's, one of each for a save, ever

struct GiftApi {
    bool tried = false, ok = false;
    Il2CppObject* type = nullptr;
    size_t offGifts = 0, offOpened = 0, offId = 0, offBox = 0, offCall = 0, offMore = 0;
    Il2CppObject* wrapType = nullptr;
    size_t offWrapRends = 0, offWrapMats = 0, offWrap = 0;
    const MethodInfo* mSave = nullptr;
} GF;
struct GiftOne {
    std::string id;
    Pin gift, call;     // the game's own entry; what its box calls when it's opened
    uint32_t item = 0;  // the shared box, ours or a friend's
    double told = -1e9;
    Pin wrapBox, wrap;  // the box looked at last, and what picks its wrapping
};
static std::map<std::string, uint8_t> g_giftWrap;  // which wrapping each has, for as long as you're together
static double g_giftsSince = 0;
struct GiftSpot { Vec3 at; double t; };
static std::vector<GiftSpot> g_giftSpots;  // presents opened by us that have more in them than fits in the box
static std::vector<GiftOne> g_gifts;
static Pin g_giftMaker;
static std::map<std::string, uint32_t> g_giftHeard;  // said by a friend; perhaps the box isn't here yet
static bool g_giftLook = false;

static bool GiftsOn() { return GF.ok && !TEST_SWITCH("GIFTS_OFF"); }
typedef void (*GiftStartFn)(Il2CppObject*, const MethodInfo*);
static GiftStartFn orig_GiftStart = nullptr;
static void hk_GiftStart(Il2CppObject* self, const MethodInfo* mi) {
    orig_GiftStart(self, mi);
    g_giftLook = true;
}
static void ResolveGifts() {
    GF.tried = true;
    Il2CppClass *S = FindClass("Footlong", "MeatmasGiftSpawner"), *G = S ? NestedIn("Footlong", "MeatmasGiftSpawner", "Gift") : nullptr,
                *B = FindClass("Footlong", "StoreBox");
    if (S && G && B) {
        GF.type = TypeObj(S);
        GF.offGifts = FieldOff(S, "_gifts");
        GF.offOpened = FieldOff(S, "_openedGifts");
        GF.mSave = FindMethod(S, "SaveData", 0);
        GF.offId = FieldOff(G, "ID");
        GF.offBox = FieldOff(G, "_spawnedGift");
        GF.offCall = FieldOff(B, "OnOpened");
        GF.offMore = FieldOff(G, "AdditionalItems");
        if (Il2CppClass* Mr = FindClass("Footlong", "MaterialRandomizer")) {
            GF.offWrapRends = FieldOff(Mr, "renderers"), GF.offWrapMats = FieldOff(Mr, "mats"), GF.offWrap = FieldOff(Mr, "randomMatIndex");
            if (GF.offWrapRends && GF.offWrapMats && GF.offWrap && U.mSetSharedMaterial) GF.wrapType = TypeObj(Mr);
        }
        GF.ok = GF.offGifts && GF.offOpened && GF.mSave && GF.offId && GF.offBox && GF.offCall && SH.offStorable && SH.boxType;
        const MethodInfo* start = GF.ok ? FindMethod(S, "Start", 0) : nullptr;
        if (start) SwapMethodPtr(start, (void*)hk_GiftStart, (void**)&orig_GiftStart);
    }
    LOG("the Hub's presents are shared: %s; the same wrapping for everyone: %s", GF.ok ? "available" : "missing", GF.wrapType ? "available" : "missing");
}

static Il2CppObject* GiftBox(const GiftOne& g) {
    Il2CppObject* b = UAlive(g_giftMaker) ? RefAt(g.gift, GF.offBox) : nullptr;
    return UAlive(b) ? b : nullptr;
}
static void GiftsForget() {
    for (auto& g : g_gifts) g.gift = nullptr, g.call = nullptr, g.wrapBox = nullptr, g.wrap = nullptr;
    g_gifts.clear();
    g_giftMaker = nullptr;
}
// Only what the game itself has switched off on a present: it isn't stored, and not saved with the Hub
static void GiftBoxAsTheGames(Il2CppObject* box, bool saves) {
    Il2CppObject* go = CallObj0(H.mCompGameObject, box);
    for (Il2CppObject* t : {NA.serRootType, IT.storableType}) {
        Il2CppObject* c = t && UAlive(go) && H.mBehaviourEnabled && (!saves || t == NA.serRootType) ? GetComponent(go, t) : nullptr;
        if (UAlive(c)) ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(H.mBehaviourEnabled))(c, saves, H.mBehaviourEnabled);
    }
}
static Il2CppObject* GiftBoxOf(Il2CppObject* go) {
    if (!g_gifts.empty() && GiftsOn())
        for (auto& g : g_gifts)
            if (Il2CppObject* b = GiftBox(g))
                if (CallObj0(H.mCompGameObject, b) == go) return b;
    return nullptr;
}

static bool GiftOpened(const std::string& id) {
    Il2CppObject* l = RefAt(g_giftMaker, GF.offOpened);  // List<string>
    void* items = l ? *(void**)((char*)l + 0x10) : nullptr;
    for (int i = 0, n = l ? *(int*)((char*)l + 0x18) : 0; items && i < n && i < (int)il2cpp_array_length(items); i++) {
        Il2CppObject* s = (Il2CppObject*)ArrayAt(items, i);
        if (s && ManagedToUtf8((Il2CppString*)s) == id) return true;
    }
    return false;
}
static bool GiftShared(Il2CppObject* box) {
    Il2CppObject* st = RefAt(box, SH.offStorable);
    for (auto& n : g_net)
        if (!n.lookalike && UAlive(n.key) && KeyStorable(n.key) == st) return true;
    return false;
}
static void GiftOwnGoes(GiftOne& g, const char* why) {
    Il2CppObject* b = GiftBox(g);
    if (!b || GiftShared(b)) return;
    LOG("present %s: %s; ours goes", g.id.c_str(), why);
    // its body, not its Storable: until 0.57 that was taken for a body
    Il2CppObject *st = RefAt(b, SH.offStorable), *v = UAlive(st) ? StorableVrb(st) : nullptr;
    if (UAlive(v)) DestroyWhole(v);
    else DestroyLater(CallObj0(H.mCompGameObject, b));
    StoreRef(g.gift, (char*)(Il2CppObject*)g.gift + GF.offBox, nullptr);
}
// A friend opened it
static void GiftMark(GiftOne& g, bool save) {
    Il2CppObject* l = UAlive(g_giftMaker) ? RefAt(g_giftMaker, GF.offOpened) : nullptr;
    if (l && !GiftOpened(g.id)) {
        const MethodInfo* add = FindMethod(il2cpp_object_get_class(l), "Add", 1);
        void* a[1] = {il2cpp_string_new(g.id.c_str())};
        if (add) SafeInvoke(add, l, a, "a present is opened");
        if (add && save) SafeInvoke(GF.mSave, g_giftMaker, nullptr, "a present is opened");
        LOG("present %s: your friend opened it", g.id.c_str());
    }
    GiftOwnGoes(g, "it's opened");
}
static void GiftBurst(uint32_t item) {  // boxes.inc: the friend tore that box open
    for (auto& g : g_gifts)
        if (GiftsOn() && g.item == item) GiftMark(g, true);
}
static void ShowGifts(const J& is) {  // economy.inc: the host's save says which are opened
    const J* a = GiftsOn() ? is.get("OpenedGifts") : nullptr;
    for (auto& g : g_gifts)
        for (size_t i = 0; a && i < a->a.size(); i++)
            if (a->a[i].v == '"' + g.id + '"') GiftMark(g, false);
}

static Il2CppObject* GiftWrapOf(GiftOne& g) {
    Il2CppObject* box = GF.wrapType && !TEST_SWITCH("GIFTWRAP_OFF") ? GiftBox(g) : nullptr;
    if (!box) return nullptr;
    if (!(g.wrapBox == box)) {
        Il2CppObject* go = CallObj0(H.mCompGameObject, box);
        g.wrapBox = box, g.wrap = UAlive(go) ? GetComponent(go, GF.wrapType) : nullptr;
    }
    return UAlive(g.wrap) ? (Il2CppObject*)g.wrap : nullptr;
}
static void GiftWrapIn(GiftOne& g) {  // each frame: Start picks another one after we've set it
    auto w = g_giftWrap.find(g.id);
    Il2CppObject* m = w != g_giftWrap.end() ? GiftWrapOf(g) : nullptr;
    if (!m || *(int32_t*)((char*)m + GF.offWrap) == w->second) return;
    void *mats = RefAt(m, GF.offWrapMats), *rends = RefAt(m, GF.offWrapRends);
    Il2CppObject* mat = mats && w->second < il2cpp_array_length(mats) ? (Il2CppObject*)ArrayAt(mats, w->second) : nullptr;
    if (!UAlive(mat) || !rends) return;
    *(int32_t*)((char*)m + GF.offWrap) = w->second;
    for (uint32_t i = 0, n = il2cpp_array_length(rends); i < n && i < 16; i++) {
        Il2CppObject* r = (Il2CppObject*)ArrayAt(rends, i);
        if (UAlive(r)) ((void (*)(Il2CppObject*, Il2CppObject*, const MethodInfo*))MethodPtr(U.mSetSharedMaterial))(r, mat, U.mSetSharedMaterial);
    }
}
static void GiftWraps(double now) {
    if (!GroupSession() || !PeerLive()) { g_giftWrap.clear(); return; }
    static uint32_t told = 0;
    static double toldAt = -1e9;
    if (Leads() && now - g_giftsSince > 0.5) {  // by then the game has picked
        uint32_t is = SessionsHere() * 31u + 7;
        Wr w;
        w.u8(60), w.u32(0);
        uint8_t count = 0;
        for (auto& g : g_gifts) {
            Il2CppObject* m = g_giftWrap.count(g.id) ? nullptr : GiftWrapOf(g);
            if (m) g_giftWrap[g.id] = (uint8_t)*(int32_t*)((char*)m + GF.offWrap);
        }
        Wr l;
        for (auto& x : g_giftWrap) {
            if (count >= 64) break;
            l.str(x.first), l.u8(x.second), count++;
            is = is * 33u + x.second;
        }
        if (count && (is != told || now - toldAt > 20.0)) {
            if (is != told) LOG("presents: the wrapping of %d told to your friends", count);
            told = is, toldAt = now;
            w.u8(count);
            w.s += l.s;
            MsgSend(w.s);
        }
    }
    for (auto& g : g_gifts) GiftWrapIn(g);
}

// Ours was opened: what the game put beside it that no pocket takes is shared too
static void GiftOpenedHere(uint32_t item, const Pose& at) {  // boxes.inc: TellBurst
    for (auto& g : g_gifts) {
        void* more = g.item == item && GF.offMore ? RefAt(g.gift, GF.offMore) : nullptr;
        if (more && il2cpp_array_length(more) && g_giftSpots.size() < 8) g_giftSpots.push_back({{at.px, at.py, at.pz}, NowSec()});
    }
}
static void GiftPages(double now) {
    for (size_t i = 0; i < g_giftSpots.size();) {
        const GiftSpot s = g_giftSpots[i];
        if (now - s.t < 0.15) { i++; continue; }
        g_giftSpots.erase(g_giftSpots.begin() + i);
        if (TEST_SWITCH("GIFTPAGE_OFF") || !NetOn() || !NA.throwableType) continue;
        for (Il2CppObject* t : AllOf(NA.throwableType)) {
            Il2CppObject *go = UAlive(t) ? CallObj0(H.mCompGameObject, t) : nullptr, *v = UAlive(go) ? GetComponent(go, NA.vrbType) : nullptr;
            char nm[64] = "";
            if (!UAlive(v) || KeyVrb(v) != v || NetByKey(v) || UAlive(KeyStorable(v)) || !(Dist2(GetPos(CallObj0(H.mCompTransform, t)), s.at) < 1.5f * 1.5f)) continue;
            ObjName(go, nm, sizeof(nm));
            if (!strstr(nm, "(Clone)")) continue;  // a part of the Hub: both have it
            LOG("present: %s came out of it too: shared (146)", nm);
            NetRegister(v, nullptr, "came out of a present you opened");
        }
    }
}

static void OnGiftMsg(const std::string& msg) {
    Rd r(msg);
    r.u8();
    const uint32_t item = r.u32();
    if (!item) {
        const int n = r.u8();
        std::map<std::string, uint8_t> got;
        for (int i = 0; i < n && i < 64 && !r.bad; i++) {
            const std::string id = r.str();
            const uint8_t which = r.u8();
            if (!r.bad && !id.empty() && id.size() <= 64) got[id] = which;
        }
        if (r.bad || !FromLead()) return;
        if (got != g_giftWrap) LOG("presents: %d wrapped as your friend's", (int)got.size());
        g_giftWrap = got;
        return;
    }
    const std::string id = r.str();
    if (r.bad || id.empty() || id.size() > 64 || (g_giftHeard.size() >= 64 && !g_giftHeard.count(id))) return;
    g_giftHeard[id] = item;
}

static void GiftsFind() {
    GiftsForget();
    for (Il2CppObject* s : AllOf(GF.type)) {
        void* arr = RefAt(s, GF.offGifts);
        if (!arr || g_giftMaker) continue;
        g_giftMaker = s;
        for (uint32_t i = 0, n = il2cpp_array_length(arr); i < n && i < 64; i++) {
            Il2CppObject *e = (Il2CppObject*)ArrayAt(arr, i), *b = e ? RefAt(e, GF.offBox) : nullptr;
            Il2CppString* id = e ? (Il2CppString*)RefAt(e, GF.offId) : nullptr;
            if (!id || !UAlive(b)) continue;  // opened long ago
            g_gifts.emplace_back();
            g_gifts.back().id = ManagedToUtf8(id);
            g_gifts.back().gift = e;
            g_gifts.back().call = RefAt(b, GF.offCall);
        }
    }
    g_giftsSince = NowSec();
    if (g_giftMaker) LOG("presents in the Hub: %d not opened yet", (int)g_gifts.size());
}

static void GiftsFrame(uint32_t scene, double now) {  // behind ItemBoxesFrame: g_itemBoxes is this frame's
    if (!NA.ok || !SH.tried) return;
    if (!GF.tried) ResolveGifts();
    if (!GiftsOn()) return;
    static uint32_t at = 0;
    static double since = 0;
    static int looks = 0;
    if (at != scene) at = scene, since = now, looks = 0, g_giftHeard.clear();
    if (g_giftMaker && !UAlive(g_giftMaker)) GiftsForget(), g_giftHeard.clear();
    // the hook says when; twice more in each place outside a level, in case the first Hub began before it was there
    const bool look = looks < 2 && !g_here.fac && !g_giftMaker && now - since > (looks ? 6.0 : 1.5);
    if (g_giftLook || look) looks += !g_giftLook, g_giftLook = false, GiftsFind();
    for (auto& g : g_gifts) {
        Il2CppObject* box = GiftBox(g);
        uint32_t mine = 0;
        for (auto& x : g_itemBoxes)
            if (box && x.isBox && x.mine && il2cpp_gchandle_get_target(x.b.h) == box) mine = x.item;
        if (mine) {  // in our hands, or put down by us: say which present it is (again now and then: somebody may have come)
            const bool same = g.item == mine;
            g.item = mine;
            if (!PeerLive() || !GroupSession() || (same && now - g.told < 3.0)) continue;
            g.told = now;
            Wr w;
            w.u8(60), w.u32(mine), w.str(g.id);
            MsgSend(w.s);
            continue;
        }
        auto h = g_giftHeard.find(g.id);
        if (h == g_giftHeard.end() || !NetById(h->second)) continue;
        g.item = h->second;
        ItemBox* x = ItemBoxById(g.item);
        Il2CppObject* theirs = x ? il2cpp_gchandle_get_target(x->b.h) : nullptr;
        if (box && box != theirs) GiftOwnGoes(g, "your friend has it");
        if (!UAlive(theirs) || theirs == box) continue;
        StoreRef(g.gift, (char*)(Il2CppObject*)g.gift + GF.offBox, theirs);
        StoreRef(theirs, (char*)theirs + GF.offCall, g.call);
        GiftBoxAsTheGames(theirs, false);
        LOG("present %s: your friend's box is it here too", g.id.c_str());
    }
    GiftWraps(now);
    GiftPages(now);
}
