// ==== what the shopkeepers sell ====
// Each game stocks its stores at random

enum { SM_WANT = 0, SM_STOCK = 1, SM_HELD = 2, SM_AT = 3, SM_SOLD = 4, SM_GONE = 5, SM_NO = 6, SM_TAG = 7, SM_OPENED = 8, SM_ITEMTAG = 9, SM_ITEMOPEN = 10, SM_PULL = 11 };  // the last two: boxes.inc
enum { SB_SOLD = 1, SB_LEFT = 2, SB_RIGHT = 4 };
enum { AT_MOVES = 0, AT_LIES = 1, AT_PULLED = 2 };  // SM_AT: on its way, lies still, its tag is being pulled
enum { BT_SHOWN = 1, BT_PULLED = 2 };               // SM_TAG

struct ShopApi {
    bool tried = false, ok = false;
    Il2CppObject* storeType = nullptr;
    size_t offBoxes = 0, offContents = 0, offSold = 0, offSection = 0, offStorable = 0, offInter = 0, offSerial = 0, offShape = 0, offTag = 0,
           offHome = 0, offHomePose = 0, offShelfBoxes = 0, offMoney = 0;
    const MethodInfo *mShelves = nullptr, *mSpawn = nullptr, *mPrice = nullptr, *mPays = nullptr, *mThanks = nullptr,
                     *mLooksSold = nullptr, *mRefund = nullptr;
    // the tag
    bool tagOk = false;
    Il2CppObject* boxType = nullptr;
    size_t offTagGroup = 0, offTagInter = 0, offRip = 0, offTear = 0, offStrLerp = 0, offHoldPos = 0, offBoxSize = 0, offTearSnd = 0,
           offTearPlays = 0, offVfx = 0;
    const MethodInfo *mVfx = nullptr, *mHandOver = nullptr;
    Il2CppObject* fromRefType = nullptr;
} SH;
static struct { bool ok = false; size_t offSale = 0; const MethodInfo *mEnableTag = nullptr, *mOpen = nullptr; } IB;  // 105: the boxes in the level (boxes.inc)
static void ItemBoxesFrame(Il2CppObject* player, double now);
static void OnItemBoxMsg(uint8_t what, Rd& r);
static void GiftsFrame(uint32_t scene, double now);  // gifts.inc
static bool StoresAreBoxes() { return SH.ok; }

typedef void (*StoreStartFn)(Il2CppObject*, const MethodInfo*);
static StoreStartFn orig_StoreStart = nullptr;
static bool g_shopLook = false;  // a store just started: look for stores again
static void hk_StoreStart(Il2CppObject* self, const MethodInfo* mi) {
    g_shopLook = true;
    orig_StoreStart(self, mi);
}

static void InstallTill();
static void ResolveStores() {
    SH.tried = true;
    Il2CppClass *St = FindClass("Footlong", "Store"), *B = FindClass("Footlong", "StoreBox"), *Sf = FindClass("Footlong", "StoreShelf"),
                *Hm = FindClass("Footlong", "TeleportHomeIfLeaveVolume"), *Sp = NestedIn("Footlong", "StoreBox", "BoxShape"),
                *Ec = FindClass("Footlong", "EconomyManager"), *Cu = FindClass("Footlong.Content", "Currencies");
    const MethodInfo* start = nullptr;
    if (St && B && Sf) {
        SH.storeType = TypeObj(St);
        SH.offBoxes = FieldOff(St, "boxesForSale");
        SH.offContents = FieldOff(B, "contents");
        SH.offSold = FieldOff(B, "purchased");
        SH.offSection = FieldOff(B, "storeSectionID");
        SH.offStorable = FieldOff(B, "boxStorable");
        SH.offInter = FieldOff(B, "boxInteractable");
        SH.offSerial = FieldOff(B, "boxSerializable");
        SH.offShape = FieldOff(B, "activeShape");
        SH.offTag = FieldOff(B, "shouldShowTag");
        SH.offHome = FieldOff(B, "teleportHome");
        SH.offHomePose = Hm ? FieldOff(Hm, "home") : 0;
        SH.offShelfBoxes = FieldOff(Sf, "boxes");
        SH.mShelves = FindMethod(St, "GetShelvesWithID", 1);
        SH.mSpawn = FindMethod(St, "TrySpawnItemFixedPrice", 5);
        SH.mThanks = FindMethod(St, "Purchased", 1);
        SH.mPrice = FindMethod(B, "get_Price", 0);
        SH.mPays = FindMethod(B, "get_PriceWithDiscount", 0);
        SH.mLooksSold = Sp ? FindMethod(Sp, "SetPriceSold", 0) : nullptr;
        start = FindMethod(St, "Start", 0);
    }
    if (Ec && Cu) SH.mRefund = FindMethod(Ec, "AddCurrency", 1), SH.offMoney = StructOff(Cu, "Money");
    SH.ok = SH.offBoxes && SH.offContents && SH.offSold && SH.offSection && SH.offStorable && SH.offShelfBoxes && SH.mShelves &&
            SH.mSpawn && SH.mPrice && SH.mPays && H.rbType && H.mRbKinematic && NA.interactableType && NA.offGrabAllowed;
    if (SH.ok && start && MethodPtr(start)) SwapMethodPtr(start, (void*)hk_StoreStart, (void**)&orig_StoreStart);
    LOG("shops: %s", SH.ok ? "the host's boxes for both" : "each game its own (something wasn't found)");
    if (!SH.ok) return;
    SH.boxType = TypeObj(B);
    SH.offTagGroup = FieldOff(B, "tagGroup");
    SH.offTagInter = FieldOff(B, "tagInteractable");
    SH.offRip = FieldOff(B, "ripRenderer");
    SH.offTear = FieldOff(B, "tearProgress");
    SH.offStrLerp = FieldOff(B, "stringLerp");
    SH.offHoldPos = FieldOff(B, "tagHoldPos");
    SH.offBoxSize = FieldOff(B, "<BoxSize>k__BackingField");
    SH.offTearSnd = FieldOff(B, "tearSound");
    SH.offTearPlays = FieldOff(B, "playingTearSound");
    SH.offVfx = FieldOff(B, "openVFXPrefab");
    SH.mVfx = FindMethod(B, "InstantiateResizedVFX", 1);
    if (Il2CppClass* Sr = FindClass("Footlong", "SpawnedFromReference")) SH.fromRefType = TypeObj(Sr), SH.mHandOver = FindMethod(Sr, "TransferOwnership", 1);
    SH.tagOk = SH.offTagGroup && SH.offTagInter && SH.offRip && SH.offTear && SH.offStrLerp && SH.offHoldPos && SH.offBoxSize &&
               IT.offHoldInteractable && H.mGetLocalPos && H.mSetLocalPos && H.mGetLocalRot && H.mSetLocalRot && H.mGetLocalScale;
    IB.offSale = FieldOff(B, "purchasable");
    IB.mEnableTag = FindMethod(B, "EnablePullTag", 0);
    IB.ok = SH.tagOk && SH.offTag && IB.offSale && IB.mEnableTag;
    IB.mOpen = FindMethod(B, "Open", 0);
    InstallTill();
    LOG("shops: a friend can pull the tag of a box you hold: %s", SH.tagOk && IB.mOpen ? "available" : "missing");
    LOG("shops: the boxes' tags: %s, their opening: %s", SH.tagOk ? "the same for both" : "each game's own",
        SH.tagOk && SH.offVfx && SH.mVfx ? "shown to both" : "each game's own");
}
static bool BoxTags() {
    static const bool off = TEST_SWITCH("BOXTAG_OFF");
    return SH.tagOk && !off;
}

struct BoxTag {
    bool known = false;
    uint8_t flags = 0;             // BT_
    Pose group = {};               // where it hangs on the box
    Pose tag = {};                 // the tag itself, from there
    float tear = 0, string = 0;    // how far it's torn (0 to 1); how long the string is
    std::vector<std::pair<std::string, float>> how;  // what the tear sounds like
};
struct ShopBox {
    uint16_t num = 0;
    uint32_t item = 0;       // no shop's: the shared item it is (boxes.inc)
    GcHandle h = 0;          // the StoreBox
    size_t store = 0;        // in g_shops
    char name[48] = "";
    bool sold = false;
    int paid = 0;            // joiner: what you paid for it
    int myHand = -1;         // the hand of yours it's in
    bool settling = false;   // you let go of it: until it lies still, you say where
    double moved = 0, toldAt = 0;
    Pose told = {};          // where the friend has it from you (in your hand: relative to that)
    bool follows = false;    // the friend moves it
    bool theirs = false;     // a friend was the last to carry it: they pay for it (TillUpdate)
    int who = 1;             // which friend
    int hand = -1;           // in which hand of theirs (-1: it's on its way to lying still)
    Pose target = {}, cur = {};
    Vec3 last = {};          // where it was when you last moved it
    struct Off { GcHandle h; bool was, isThrow; };
    std::vector<Off> off;    // what was switched off so that you can't grab it
    // its tag
    BoxTag tag;              // as last told, by you or by the friend
    bool tagNews = false;    // the friend's: still to be shown here
    bool tagTold = false;    // the friend has been told yours
    bool pulls = false;      // you're pulling it
    double tagAt = 0, pulledAt = -1e9, roseAt = -1e9;
    Pose tagCur = {};        // the friend pulls it: where it's shown, a little behind
    float tearCur = 0;
    bool tears = false, tagLogged = false;
    GcHandle tearSnd = 0;
    Pose lastPose = {};      // where the box was: that's where it bursts
    BoxTag their;            // you hold it, a friend pulls its tag (TagPull): as they have it, when they said so last, and once it's off
    double theirAt = -1e9;
    bool theirOpen = false;
};
struct StockEntry { uint16_t num; uint32_t def; std::string ref, section; int price; uint8_t flags; Pose at; bool have; BoxTag tag; int who = 1; };
struct Shop {
    GcHandle h = 0;
    Vec3 pos = {};
    char name[48] = "";
    float sum = -1;          // a fingerprint of the boxes without numbers: still changing?
    int count = -1;
    double still = 0;
    bool told = false;       // host: the friend has been told what it has
    std::vector<StockEntry> todo;
    bool filling = false, filled = false, matched = false;  // joiner: working on the host's stock; done with it
    int made = 0, missed = 0;
};
struct StockMsg { Vec3 pos; std::vector<StockEntry> e; };
static std::vector<Shop> g_shops;
static std::vector<ShopBox> g_shopBoxes;
static std::vector<StockMsg> g_stockMsgs;   // for a store not found (or still filling itself) yet
static uint16_t g_shopNext = 1;
static uint32_t g_shopLevel = 0;
static double g_shopSince = 0;

static Il2CppObject* BoxGo(const ShopBox& b) {
    Il2CppObject* o = il2cpp_gchandle_get_target(b.h);
    return UAlive(o) ? CallObj0(H.mCompGameObject, o) : nullptr;
}
static ShopBox* ShopBoxNo(uint16_t num) {
    for (auto& b : g_shopBoxes)
        if (b.num == num) return &b;
    return nullptr;
}
// The boxes you opened a moment ago: what was in one may lie next to it and not in your hand
struct OpenedBox { Vec3 at; double when; };
static std::vector<OpenedBox> g_opened;
static bool OutOfShopBox(Vec3 p) {
    for (auto& o : g_opened) {
        Vec3 d = VAdd(o.at, p, -1.f);
        if (NowSec() - o.when < 3.0 && VDot(d, d) < 1.f) return true;
    }
    return false;
}
// The box in that hand of yours, if it is one
static bool HoldsBox(int h, Il2CppObject* box) {
    // a hand on the tag may count as one on the box's body, but it doesn't carry the box
    if (BoxTags() && g_held[h].interactable && g_held[h].interactable == RefAt(box, SH.offTagInter)) return false;
    Il2CppObject *st = RefAt(box, SH.offStorable), *in = SH.offInter ? RefAt(box, SH.offInter) : nullptr;
    return (st && g_held[h].storable == st) || (in && g_held[h].interactable == in);
}
// The hand of yours that's on the box's tag, or -1
static int TagHand(Il2CppObject* player, Il2CppObject* box) {
    Il2CppObject* tag = RefAt(box, SH.offTagInter);
    for (int h = 1; h >= 0 && UAlive(tag); h--) {
        Il2CppObject* ih = HandOf(player, h);
        if (UAlive(ih) && RefAt(ih, IT.offHoldInteractable) == tag) return h;
    }
    return -1;
}
// The numbered box a Storable belongs to (both games have it: it's no shared item of its own)
static ShopBox* ShopBoxOf(Il2CppObject* storable) {
    if (!storable) return nullptr;
    for (auto& b : g_shopBoxes) {
        Il2CppObject* o = il2cpp_gchandle_get_target(b.h);
        if (UAlive(o) && RefAt(o, SH.offStorable) == storable) return &b;
    }
    return nullptr;
}
static bool IsShopBox(Il2CppObject* storable) { return !g_shopBoxes.empty() && ShopBoxOf(storable); }
static int BoxInt(const MethodInfo* m, Il2CppObject* box) { return ((int (*)(Il2CppObject*, const MethodInfo*))MethodPtr(m))(box, m); }

static bool IsTearSound(NetItem* n, uint64_t g0, uint64_t g1) {  // 105 (fx.inc)
    static const bool off = TEST_SWITCH("TEARSTOP_OFF");
    if (off || !n || !SH.boxType || !SH.offTearSnd || !UAlive(n->key)) return false;
    Il2CppObject* go = KeyGo(n->key);
    void* arr = UAlive(go) ? GetComponentsDeep(go, SH.boxType) : nullptr;
    Il2CppObject* box = arr && il2cpp_array_length(arr) ? (Il2CppObject*)ArrayAt(arr, 0) : nullptr;
    uint64_t g[2] = {g0, g1};
    return UAlive(box) && !memcmp((char*)box + SH.offTearSnd, g, 16);
}

static Wr ShopMsg(uint8_t what) {
    Wr w;
    w.u8(NM_SHOP);
    w.u32(0), w.u32(0), w.u32(g_netLevel);
    w.u8(what);
    return w;
}
static void TellBox(uint8_t what, uint16_t num) {
    Wr w = ShopMsg(what);
    w.u16(num);
    MsgSend(w.s);
}

static void SwitchBehaviour(Il2CppObject* c, bool on) {
    if (UAlive(c) && H.mBehaviourEnabled) ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(H.mBehaviourEnabled))(c, on, H.mBehaviourEnabled);
}
static void BoxKinematic(Il2CppObject* go, bool on) {
    Il2CppObject* v = NA.vrbType ? GetComponent(go, NA.vrbType) : nullptr;
    if (UAlive(v)) {
        SetVrbKinematic(v, on);
        return;
    }
    Il2CppObject* rb = GetComponent(go, H.rbType);
    if (UAlive(rb)) ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(H.mRbKinematic))(rb, on, H.mRbKinematic);
}
static void BoxGrabbable(ShopBox& b, bool on) {
    for (auto& f : b.off) {
        Il2CppObject* o = il2cpp_gchandle_get_target(f.h);
        if (UAlive(o)) *(bool*)((char*)o + (f.isThrow ? NA.offDistantGrabbable : NA.offGrabAllowed)) = f.was;
        il2cpp_gchandle_free(f.h);
    }
    b.off.clear();
    Il2CppObject* go = on ? nullptr : BoxGo(b);
    for (int k = 0; UAlive(go) && k < 2; k++) {
        size_t off = k ? NA.offDistantGrabbable : NA.offGrabAllowed;
        Il2CppObject* type = k ? NA.throwType : NA.interactableType;
        void* arr = type && off ? GetComponentsDeep(go, type) : nullptr;
        for (uint32_t i = 0, n = arr ? il2cpp_array_length(arr) : 0; i < n && i < 32; i++) {
            Il2CppObject* o = (Il2CppObject*)ArrayAt(arr, i);
            if (!UAlive(o)) continue;
            bool* f = (bool*)((char*)o + off);
            b.off.push_back({il2cpp_gchandle_new(o, false), *f, k == 1});
            *f = false;
        }
    }
}
static void FriendMoves(ShopBox& b, bool on) {  // the friend moves it from now on, or stopped
    if (b.follows == on) return;
    b.follows = on;
    BoxGrabbable(b, !on);
    if (on) b.settling = false, b.myHand = -1, b.pulls = false, b.theirs = true;
    Il2CppObject* go = BoxGo(b);
    if (!UAlive(go)) return;
    BoxKinematic(go, on);
    // left outside the shop, the game puts it back: the one who moves it does that
    SwitchBehaviour(RefAt(il2cpp_gchandle_get_target(b.h), SH.offHome), !on && !b.sold);
    if (on) b.cur = GoPose(go);
}
// "an item bought at the shop duped the money spent" (0.59, 74)
typedef void (*TillFn)(Il2CppObject*, const MethodInfo*);
static TillFn orig_TillUpdate = nullptr;
static size_t g_tillNear = 0, g_tillType = 0;
static void hk_TillUpdate(Il2CppObject* self, const MethodInfo* mi) {
    std::vector<bool*> held;
    if (PeerLive() && *(int32_t*)((char*)self + g_tillType) == 0) {
        Il2CppObject* list = RefAt(self, g_tillNear);
        int n = 0, m = 0;
        ListAt(list, 0, &m);
        for (int i = 0; i < m && i < 32; i++) {
            Il2CppObject* box = ListAt(list, i, &n);
            if (!UAlive(box)) continue;
            for (auto& b : g_shopBoxes) {
                bool* sale = (bool*)((char*)box + IB.offSale);
                if (il2cpp_gchandle_get_target(b.h) != box || !b.theirs || !SlotHere(b.who) || !*sale) continue;
                *sale = false, held.push_back(sale);
            }
        }
    }
    orig_TillUpdate(self, mi);
    for (bool* s : held) *s = true;  // nothing of the game's is freed in between
}
static void InstallTill() {
    Il2CppClass* C = FindClass("Footlong", "StoreCheckOut");
    const MethodInfo* u = C ? FindMethod(C, "Update", 0) : nullptr;
    if (C) g_tillNear = FieldOff(C, "nearbyBoxes"), g_tillType = FieldOff(C, "type");
    const bool ok = SH.ok && IB.offSale && g_tillNear && g_tillType && u && MethodPtr(u) && !TEST_SWITCH("TILLTWICE_OFF");
    if (ok) SwapMethodPtr(u, (void*)hk_TillUpdate, (void**)&orig_TillUpdate);
    LOG("shops: a box your friend carries is paid once, in their game: %s (74)", ok ? "available" : "missing");
}
static void PlaceBox(Il2CppObject* go, const Pose& p) {
    SetPosRot(CallObj0(U.mGoGetTransform, go), {p.px, p.py, p.pz}, {p.qx, p.qy, p.qz, p.qw});
}

// ==== the tag ====

static Pose LocalPoseOf(Il2CppObject* t) {
    Vec3 p = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mGetLocalPos))(t, H.mGetLocalPos);
    Quat q = ((Quat(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mGetLocalRot))(t, H.mGetLocalRot);
    return {p.x, p.y, p.z, q.x, q.y, q.z, q.w};
}
static void SetLocalRotOf(Il2CppObject* t, const Pose& p) {
    ((void (*)(Il2CppObject*, Quat, const MethodInfo*))MethodPtr(H.mSetLocalRot))(t, {p.qx, p.qy, p.qz, p.qw}, H.mSetLocalRot);
}

// The friend tears it: it sounds here too, until they stop
static void TearSound(ShopBox& b, bool on) {
    if (b.tears == on) return;
    b.tears = on;
    if (Il2CppObject* s = b.tearSnd ? il2cpp_gchandle_get_target(b.tearSnd) : nullptr) {
        const MethodInfo* stop = FindMethod(il2cpp_object_get_class(s), "Stop", 0);
        if (stop) SafeInvoke(stop, s, nullptr, "stopping a tag's sound");
    }
    FreeHandle(b.tearSnd);
    Il2CppObject* box = on && FX.soundOk && SH.offTearSnd && g_cfg.shareSounds ? il2cpp_gchandle_get_target(b.h) : nullptr;
    Il2CppObject* tr = UAlive(box) ? CompTransform(RefAt(box, SH.offTagInter)) : nullptr;
    static CachedSingleton audio;
    Il2CppObject* a = UAlive(tr) ? Single(audio, FX.Audio) : nullptr;
    Il2CppObject* p = a ? il2cpp_object_new(FX.SoundParams) : nullptr;
    if (!p || !SafeCall(FX.mParamsCtor, p, nullptr, "preparing a sound")) return;
    Vec3 at = GetPos(tr);
    StoreRef(p, (char*)p + FX.spTransform, tr);
    memcpy((char*)p + FX.spWorld, &at, 12);
    void* arr = !b.tag.how.empty() && FX.ParamTuple && FX.spExtra ? il2cpp_array_new(FX.ParamTuple, b.tag.how.size()) : nullptr;
    for (size_t i = 0; arr && i < b.tag.how.size(); i++) {
        char* e = (char*)arr + 0x20 + i * 16;
        StoreRef(arr, e, (Il2CppObject*)il2cpp_string_new(b.tag.how[i].first.c_str()));
        *(float*)(e + 8) = b.tag.how[i].second;
    }
    if (arr) StoreRef(p, (char*)p + FX.spExtra, (Il2CppObject*)arr);
    uint8_t guid[16];
    memcpy(guid, (char*)box + SH.offTearSnd, 16);
    void* args[2] = {guid, p};
    DullBy walls(DL_FRIEND);
    g_fxReplay = true;
    Il2CppObject* playing = SafeInvoke(FX.mPlay, a, args, "playing a tag's sound");
    g_fxReplay = false;
    if (playing) b.tearSnd = il2cpp_gchandle_new(playing, false), KeepSound(playing, SND_LOOP, 8.0, *(uint64_t*)guid, 0, "a shop box your friend tears open");
}
// What your game's own tear sounds like (its settings have names only the game knows)
static void HowItTears(Il2CppObject* box, BoxTag& t) {
    Il2CppObject* s = SH.offTearPlays ? RefAt(box, SH.offTearPlays) : nullptr;
    if (!s || !FX.spExtra || !FX.ParamTuple) return;
    static size_t offParams = 0;
    if (!offParams) offParams = FieldOff(il2cpp_object_get_class(s), "Params");
    Il2CppObject* p = RefAt(s, offParams);
    void* ex = p ? *(void**)((char*)p + FX.spExtra) : nullptr;
    for (uint32_t i = 0, n = ex ? il2cpp_array_length(ex) : 0; i < n && i < 4; i++) {
        char* e = (char*)ex + 0x20 + i * 16;
        std::string nm = ManagedToUtf8(*(Il2CppString**)e);
        if (!nm.empty() && nm.size() <= 60) t.how.push_back({nm, *(float*)(e + 8)});
    }
}

static void SendTag(ShopBox& b, double now) {
    const BoxTag& t = b.tag;
    Wr w = ShopMsg(b.item ? SM_ITEMTAG : SM_TAG);
    if (b.item) w.u32(b.item);
    else w.u16(b.num);
    w.u8(t.flags);
    w.pose(t.group);
    w.pose(t.tag);
    w.f(t.tear), w.f(t.string);
    w.u8((uint8_t)t.how.size());
    for (auto& h : t.how) w.str(h.first), w.f(h.second);
    MsgSend(w.s);
    b.tagTold = true;
    b.tagAt = now;
}
static bool ReadTag(Rd& r, BoxTag* t) {
    t->flags = r.u8();
    t->group = r.pose();
    t->tag = r.pose();
    t->tear = r.f(), t->string = r.f();
    for (int n = r.u8() & 7; n > 0 && !r.bad; n--) {
        std::string nm = r.str();
        float v = r.f();
        if (SaneF(v)) t->how.push_back({nm, v});
    }
    t->known = !r.bad && t->tear >= 0 && t->tear <= 1 && t->string >= 0 && t->string <= 1;
    return t->known;
}
static void TakeTag(ShopBox& b, const BoxTag& t) {
    if ((t.flags & BT_PULLED) && t.tear > b.tag.tear + 0.001f) b.roseAt = NowSec();
    if (!(b.tag.flags & BT_PULLED)) b.tagCur = t.tag, b.tearCur = b.tag.tear;
    b.tag = t;
    b.tagNews = b.tagTold = true;
}

static bool PoseFar(const Pose& a, const Pose& b, float m, float cosHalf);
// Show the friend's tag
static void ShowTag(ShopBox& b, Il2CppObject* box, Il2CppObject* group, double now, float dt) {
    BoxTag& t = b.tag;
    bool pulled = t.flags & BT_PULLED;
    TearSound(b, pulled && now - b.roseAt < 0.3);
    if (!b.tagNews && !pulled) return;
    Il2CppObject *gt = CallObj0(U.mGoGetTransform, group), *tt = CompTransform(RefAt(box, SH.offTagInter)), *rip = CompTransform(RefAt(box, SH.offRip));
    if (!UAlive(gt) || !UAlive(tt)) return;
    if (b.tagNews && PoseFar(LocalPoseOf(gt), t.group, 0.002f, 0.99996f)) {
        ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mSetLocalPos))(gt, {t.group.px, t.group.py, t.group.pz}, H.mSetLocalPos);
        SetLocalRotOf(gt, t.group);
        if (!b.tagLogged) NLOG("shop: the tag of the box with %s hangs where your friend has it", b.name);
        b.tagLogged = true;
    }
    b.tagNews = false;
    float k = pulled ? 1.f - expf(-dt * 20.f) : 1.f;
    b.tagCur = Lerp(b.tagCur, t.tag, k);
    b.tearCur += (t.tear - b.tearCur) * k;
    *(Vec3*)((char*)box + SH.offHoldPos) = {b.tagCur.px, b.tagCur.py, b.tagCur.pz};
    *(float*)((char*)box + SH.offTear) = b.tearCur;
    *(float*)((char*)box + SH.offStrLerp) = t.string;
    if (pulled) SetLocalRotOf(tt, b.tagCur);  // let go of, it dangles by itself
    if (!UAlive(rip)) return;
    Vec3 sc = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mGetLocalScale))(rip, H.mGetLocalScale);
    sc.x = ((Vec3*)((char*)box + SH.offBoxSize))->y * b.tearCur;
    ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(U.mSetLocalScale))(rip, sc, U.mSetLocalScale);
}
static bool TheirPull(ShopBox& b, Il2CppObject* box, Il2CppObject* group, double now, float dt);  // below
// Each frame for a bought box. mine: you say how its tag is
static void TagFrame(ShopBox& b, Il2CppObject* box, bool mine, bool pulled, double now, float dt) {
    if (pulled) b.pulledAt = now;
    if (!mine && !b.tagNews && !(b.tag.flags & BT_PULLED) && !b.tears) return;
    Il2CppObject* group = RefAt(box, SH.offTagGroup);
    if (!UAlive(group) || !GoActive(group)) return TearSound(b, false);  // the game hangs it up a few frames after the sale
    if (mine && !pulled && TheirPull(b, box, group, now, dt)) return;
    if (mine && b.tagNews) b.tag.flags &= ~BT_PULLED;  // they pulled it, now it's yours
    if (pulled) b.tagNews = false;                     // both pulled at once: what they said of theirs doesn't count, later either
    if (!mine || b.tagNews) ShowTag(b, box, group, now, dt);
    if (!mine) return;
    TearSound(b, false);
    BoxTag t;
    t.known = true;
    t.flags = BT_SHOWN | (pulled ? BT_PULLED : 0);
    Il2CppObject* tt = CompTransform(RefAt(box, SH.offTagInter));
    if (!UAlive(tt)) return;
    t.group = LocalPoseOf(CallObj0(U.mGoGetTransform, group));
    t.tag = LocalPoseOf(tt);
    t.tear = fminf(fmaxf(*(float*)((char*)box + SH.offTear), 0.f), 1.f);
    t.string = fminf(fmaxf(*(float*)((char*)box + SH.offStrLerp), 0.f), 1.f);
    if (!pulled) {  // it springs back and dangles by itself in both games: that's no news
        Vec3 held = *(Vec3*)((char*)box + SH.offHoldPos);
        t.tag.px = held.x, t.tag.py = held.y, t.tag.pz = held.z;
    }
    const BoxTag& o = b.tag;
    bool turned = !b.tagTold || t.flags != o.flags;
    if (!turned && now - b.tagAt < 0.1) return;
    if (!turned && !PoseFar(t.group, o.group, 0.002f, 0.99996f) && fabsf(t.tear - o.tear) < 0.01f &&
        !(pulled && PoseFar(t.tag, o.tag, 0.002f, 0.99996f))) return;
    if (pulled) HowItTears(box, t);
    b.tag = t;
    SendTag(b, now);
}
static void BuzzHand(int h, float strong, float secs);  // pvp.inc
// ==== one holds the box, the other opens it ====
static struct TagPull { bool on = false, item = false, off = false; uint32_t id = 0; Pose rel = {}; float tear = 0, felt = 0; double told = 0, since = 0; } g_tagPull[2];
static bool TagPullOn() { return BoxTags() && IB.mOpen && PT.mGrip && !TEST_SWITCH("TAGPULL_OFF"); }
static TagPull* TagPullOf(const ShopBox& b) {
    for (auto& p : g_tagPull) if (p.on && p.item == (b.item != 0) && p.id == (b.item ? b.item : b.num)) return &p;
    return nullptr;
}
// How far it's torn when the tag is at d, in the game's own measure. size: how long the tear can get
static float TagTear(float tear, Vec3 d, float size) {
    const float len = sqrtf(VDot(d, d)), up = len > 1e-5f ? d.y / len : 0;
    const float more = len * powf(fmaxf(0.5f - 0.5f * up, 0.f), 0.2f) - (size * tear + 0.01f);
    return more > 0 ? fminf(tear + more, 1.f) : tear;
}
static void SendPull(const TagPull& p, const Pose& tag, bool on, double now) {
    Wr w = ShopMsg(SM_PULL);
    w.u8(p.item), w.u32(p.id), w.u8(on), w.pose(tag), w.f(p.tear);
    MsgSend(w.s);
}
// Your hand is on the tag of a box a friend holds
static void TagPullBegin(ShopBox& b, Il2CppObject* box, int h, double now) {
    Il2CppObject *in = RefAt(box, SH.offTagInter), *tt = CompTransform(in);
    if (!UAlive(tt) || !NA.mForceDrop) return;
    const Pose at = ReadPose(tt);
    SafeInvoke(NA.mForceDrop, in, nullptr, "a box's tag goes with your hand");
    if (!TagPullOn() || TagPullOf(b)) return;
    TagPull& p = g_tagPull[h];
    p = TagPull();
    p.on = true, p.item = b.item != 0, p.id = b.item ? b.item : b.num, p.rel = PoseRel(PartnerHandPose(h), at), p.since = now;
    p.tear = p.felt = fminf(fmaxf(b.tag.tear, 0.f), 1.f);
    LOG("box: you pull the tag of the one with %s that your friend holds (105)", b.name);
}
// Every frame for a box a friend holds: their tag can be taken hold of, and goes with your hand
static void TagPullFrame(ShopBox& b, Il2CppObject* box, double now) {
    if (!TagPullOn()) return;
    Il2CppObject *in = RefAt(box, SH.offTagInter), *group = RefAt(box, SH.offTagGroup);
    const bool shown = UAlive(in) && UAlive(group) && GoActive(group);
    if (shown && NA.offGrabAllowed) *(bool*)((char*)in + NA.offGrabAllowed) = true;
    TagPull* p = TagPullOf(b);
    if (!p) return;
    const int h = (int)(p - g_tagPull);
    Il2CppObject* ih = g_netPlayer ? HandOf(g_netPlayer, h) : nullptr;
    const bool grip = UAlive(ih) && BoxedBool(SafeInvoke(PT.mGrip, ih, nullptr, "reading the grip"));
    if (!shown || (!grip && p->tear < 1) || (p->off && now - p->since > 2)) {
        SendPull(*p, b.tag.tag, false, now);
        NLOG("box: you let go of the tag of the one with %s, %.0f%% torn (105)", b.name, p->tear * 100);
        p->on = false;
        b.tag.flags &= ~BT_PULLED, b.tag.string = 0, b.tagNews = true;
        return;
    }
    const float size = ((Vec3*)((char*)box + SH.offBoxSize))->y;
    Pose t = PoseRel(ReadPose(CallObj0(U.mGoGetTransform, group)), PoseMul(PartnerHandPose(h), p->rel));
    Vec3 d = {t.px, t.py + p->tear * size, t.pz};
    if (!(size > 0.001f) || !SaneF(d.x + d.y + d.z)) return;
    const float len = sqrtf(VDot(d, d)), most = size * p->tear, k = len > most ? most / len : 1;
    t.px = d.x * k, t.py = d.y * k - p->tear * size, t.pz = d.z * k;
    p->tear = TagTear(p->tear, d, size);
    if (p->tear - p->felt > 0.05f) p->felt = p->tear, BuzzHand(h, 0.25f, 0.02f);
    BoxTag is = b.tag;
    is.known = true, is.flags = BT_SHOWN | BT_PULLED, is.tag = t, is.tear = p->tear, is.string = 1;
    TakeTag(b, is);
    b.tagCur = t, b.tearCur = p->tear;
    const bool torn = p->tear >= 1 && !p->off;
    if (torn) p->off = true, p->since = now;
    if (torn || now - p->told > 0.06) p->told = now, SendPull(*p, t, true, now);
}
// A box you have, a friend's hand on its tag
static bool TheirPull(ShopBox& b, Il2CppObject* box, Il2CppObject* group, double now, float dt) {
    if (now - b.theirAt > 0.6 || !TagPullOn()) return false;
    BoxTag t = b.their;
    t.known = true, t.flags = BT_SHOWN | BT_PULLED, t.string = 1, t.group = LocalPoseOf(CallObj0(U.mGoGetTransform, group));
    const bool news = !(b.tag.flags & BT_PULLED) || PoseFar(t.tag, b.tag.tag, 0.002f, 0.99996f) || fabsf(t.tear - b.tag.tear) > 0.01f;
    TakeTag(b, t);
    b.tagNews = false;
    ShowTag(b, box, group, now, dt);
    if (news && now - b.tagAt > 0.09) SendTag(b, now);  // for whoever else is here
    if (!b.theirOpen) return true;
    b.theirOpen = false;
    b.pulledAt = now;  // it bursts for the others: TellBurst, MoveBoxes
    b.theirAt = -1e9;
    LOG("box: your friend tore open the one with %s that you hold: your game opens it (105)", b.name);
    const Pose at = GoPose(CallObj0(H.mCompGameObject, box));
    if (g_opened.size() >= 8) g_opened.erase(g_opened.begin());
    g_opened.push_back({{at.px, at.py, at.pz}, now});  // before it opens: what comes out is new, and shared
    SafeInvoke(IB.mOpen, box, nullptr, "opening a box your friend tore open");
    return true;
}
static ShopBox* ItemBoxShop(uint32_t id, bool* mine);  // boxes.inc
static void OnPullMsg(Rd& r) {
    const bool item = r.u8();
    const uint32_t id = r.u32();
    const bool on = r.u8();
    BoxTag t;
    t.tag = r.pose(), t.tear = r.f();
    if (r.bad || !(t.tear >= 0 && t.tear <= 1) || !TagPullOn()) return;
    bool mine = false;
    ShopBox* b = item ? ItemBoxShop(id, &mine) : ShopBoxNo((uint16_t)id);
    if (b && !item) mine = b->sold && !b->follows;
    if (!b || !mine || TagPullOf(*b)) return;
    if (!on) { b->theirAt = -1e9; return; }
    static int logs = 0;
    if (NowSec() - b->theirAt > 0.6 && LogMore(logs, 20)) LOG("box: your friend pulls the tag of the one with %s that you hold (105)", b->name);
    b->their = t, b->theirAt = NowSec(), b->theirOpen |= t.tear >= 1;
}
// The friend tore it open: it bursts here too, where they had it
static void BurstBox(ShopBox& b, const Pose& at) {
    Il2CppObject *go = BoxGo(b), *box = il2cpp_gchandle_get_target(b.h);
    Il2CppObject* prefab = UAlive(go) && BoxTags() && SH.mVfx ? RefAt(box, SH.offVfx) : nullptr;
    if (!UAlive(prefab)) return;
    PlaceBox(go, at);
    void* a[1] = {prefab};
    DullBy walls(DL_FRIEND);
    g_fxReplay = true;
    Il2CppObject* vfx = SafeInvoke(SH.mVfx, box, a, "bursting a box");
    g_fxReplay = false;
    // as Open does: what the box was loaded from has to stay as long as the burst
    Il2CppObject* from = UAlive(vfx) && SH.fromRefType && SH.mHandOver ? GetComponent(go, SH.fromRefType) : nullptr;
    void* a2[1] = {vfx};
    if (UAlive(from)) SafeInvoke(SH.mHandOver, from, a2, "bursting a box");
}

static void ForgetBox(size_t i) {
    TearSound(g_shopBoxes[i], false);
    BoxGrabbable(g_shopBoxes[i], true);
    il2cpp_gchandle_free(g_shopBoxes[i].h);
    g_shopBoxes.erase(g_shopBoxes.begin() + i);
}
static void ForgetShops() {
    while (!g_shopBoxes.empty()) ForgetBox(g_shopBoxes.size() - 1);
    for (auto& s : g_shops) il2cpp_gchandle_free(s.h);
    g_shops.clear();
    g_stockMsgs.clear();
    g_shopNext = 1;
}
static ShopBox& NumberBox(size_t shop, Il2CppObject* box, uint16_t num) {
    ShopBox b;
    b.num = num;
    b.h = il2cpp_gchandle_new(box, false);
    b.store = shop;
    b.sold = *(bool*)((char*)box + SH.offSold);
    b.told = GoPose(CallObj0(H.mCompGameObject, box));
    b.last = {b.told.px, b.told.py, b.told.pz};
    b.lastPose = b.told;
    Il2CppObject* c = RefAt(box, SH.offContents);
    if (UAlive(c)) ObjName(c, b.name, sizeof(b.name));
    g_shopBoxes.push_back(b);
    return g_shopBoxes.back();
}
static std::vector<Il2CppObject*> BoxesOf(Il2CppObject* store) {
    std::vector<Il2CppObject*> out;
    Il2CppObject* list = RefAt(store, SH.offBoxes);
    int n = 0, m = 0;
    ListAt(list, 0, &m);
    for (int i = 0; i < m; i++) {
        Il2CppObject* b = ListAt(list, i, &n);
        if (UAlive(b)) out.push_back(b);
    }
    return out;
}
// N1: a box that's gone must not stay on the store's list
static void OffTheList(Il2CppObject* store, Il2CppObject* box) {  // box: about to be destroyed; null: those that are gone
    static const bool off = TEST_SWITCH("SHOPLIST_OFF");
    static bool failed = false;  // no List.RemoveAt: they stay on it
    Il2CppObject* list = !off && !failed && UAlive(store) ? RefAt(store, SH.offBoxes) : nullptr;
    int n = 0, gone = 0;
    ListAt(list, 0, &n);
    for (int i = n; i-- > 0;) {
        Il2CppObject* b = ListAt(list, i, &n);
        if (box ? b != box : UAlive(b)) continue;
        if ((failed = !ListRemoveAt(list, i))) break;
        gone++;
    }
    static int logs = 0;
    if (gone && !box && LogMore(logs, 10)) LOG("shop: %d box(es) that are gone taken off the store's list: it would fail at them each frame (N1)", gone);
}
static void TakeBoxAway(Il2CppObject* store, Il2CppObject* box, Il2CppObject* go) {
    OffTheList(store, box);
    DestroyLater(go);
}
static Il2CppObject* StoreOf(const ShopBox& b) { return b.store < g_shops.size() ? il2cpp_gchandle_get_target(g_shops[b.store].h) : nullptr; }
static bool HasNumber(Il2CppObject* box) {
    for (auto& b : g_shopBoxes)
        if (il2cpp_gchandle_get_target(b.h) == box) return true;
    return false;
}

static void FindShops() {
    for (auto* o : AllOf(SH.storeType)) {
        bool have = false;
        for (auto& s : g_shops) have |= il2cpp_gchandle_get_target(s.h) == o;
        Il2CppObject* tr = have ? nullptr : CallObj0(H.mCompTransform, o);
        if (!UAlive(tr) || g_shops.size() >= 16) continue;
        Shop s;
        s.h = il2cpp_gchandle_new(o, false);
        s.pos = GetPos(tr);
        ObjName(CallObj0(H.mCompGameObject, o), s.name, sizeof(s.name));
        s.still = NowSec();
        g_shops.push_back(s);
    }
}

// It's bought, in the friend's game: it looks and behaves like that here too
static void MarkSold(ShopBox& b) {
    b.sold = true;
    Il2CppObject* box = il2cpp_gchandle_get_target(b.h);
    if (!UAlive(box)) return;
    *(bool*)((char*)box + SH.offSold) = true;
    if (SH.offTag) *(bool*)((char*)box + SH.offTag) = true;
    Il2CppObject* shape = RefAt(box, SH.offShape);
    if (shape && SH.mLooksSold) SafeInvoke(SH.mLooksSold, shape, nullptr, "marking a box as sold");
    SwitchBehaviour(RefAt(box, SH.offStorable), true);
    SwitchBehaviour(RefAt(box, SH.offSerial), true);
    SwitchBehaviour(RefAt(box, SH.offHome), false);
    Il2CppObject* store = b.store < g_shops.size() ? il2cpp_gchandle_get_target(g_shops[b.store].h) : nullptr;
    void* a[1] = {box};  // the shopkeeper says thanks, and the saved stock is written without it
    if (UAlive(store) && SH.mThanks) SafeInvoke(SH.mThanks, store, a, "selling a box");
}

// You bought it
static void NoticeSale(ShopBox& b) {
    Il2CppObject* box = il2cpp_gchandle_get_target(b.h);
    if (b.sold || !UAlive(box) || !*(bool*)((char*)box + SH.offSold)) return;
    b.sold = true;
    b.paid = BoxInt(SH.mPays, box);
    NLOG("shop: you bought the box with %s for %d", b.name, b.paid);
    TellBox(SM_SOLD, b.num);
}

// ==== the host's stock ====

static void SendStock(size_t i) {
    Shop& s = g_shops[i];
    int n = 0;
    for (auto& b : g_shopBoxes) n += b.store == i;
    Wr w = ShopMsg(SM_STOCK);
    w.f(s.pos.x), w.f(s.pos.y), w.f(s.pos.z);
    w.u16((uint16_t)n);
    for (auto& b : g_shopBoxes) {
        if (b.store != i) continue;
        Il2CppObject* box = il2cpp_gchandle_get_target(b.h);
        Il2CppObject* def = UAlive(box) ? RefAt(box, SH.offContents) : nullptr;
        if (!UAlive(def)) def = nullptr;
        Il2CppObject *sec = def ? RefAt(box, SH.offSection) : nullptr, *ref = def ? RefAt(def, NA.offAssetRef) : nullptr;
        bool held = b.myHand >= 0;
        w.u16(b.num);
        w.u32(def ? DefHashCached(def) : 0);
        w.str(ref ? ManagedToUtf8((Il2CppString*)ref) : std::string());
        w.str(sec ? ManagedToUtf8((Il2CppString*)sec) : std::string());
        w.u32(def ? (uint32_t)BoxInt(SH.mPrice, box) : 0);
        w.u8((uint8_t)((b.sold ? SB_SOLD : 0) | (held ? b.myHand ? SB_RIGHT : SB_LEFT : 0)));
        w.pose(held ? b.told : UAlive(box) ? GoPose(BoxGo(b)) : kNoPose);
    }
    MsgSend(w.s);
    for (auto& b : g_shopBoxes)
        if (b.store == i) b.tagTold = false;  // the tags right after it
    s.told = true;
    LOG("store %s: %d boxes for sale, your friend is shown the same", s.name, n);
}

// ==== the joiner's shelves ====

static Il2CppObject* DefOf(const StockEntry& e) {
    Il2CppObject* def = FindItemDefQuiet(e.def);
    if (def) return def;
    alignas(16) uint8_t ref[64] = {};  // not loaded yet: by what the save calls it
    if (R.mRefCreate && R.mRefGet && MakeRef(e.ref, ref) &&
        ((bool (*)(void*, Il2CppObject**, const MethodInfo*))MethodPtr(R.mRefGet))(ref, &def, R.mRefGet) && UAlive(def)) return def;
    return FindItemDef(e.def, 0);
}
static Il2CppObject* MakeBox(Il2CppObject* store, const StockEntry& e) {
    Il2CppObject* def = DefOf(e);
    if (!def) return nullptr;
    Il2CppString* section = il2cpp_string_new(e.section.c_str());
    void* a1[1] = {section};
    Il2CppObject* shelves = SafeInvoke(SH.mShelves, store, a1, "finding the shelves");
    int n = 0, m = 0;
    ListAt(shelves, 0, &m);
    if (!m) return nullptr;
    for (int i = 0; i < m; i++)  // the game only looks for room there; the host's place is what counts
        if (Il2CppObject* list = RefAt(ListAt(shelves, i, &n), SH.offShelfBoxes)) *(int*)((char*)list + 0x18) = 0;
    int before = 0, after = 0, price = e.price, seed = e.num;
    ListAt(RefAt(store, SH.offBoxes), 0, &before);
    void* a[5] = {def, &price, section, shelves, &seed};
    SafeInvoke(SH.mSpawn, store, a, "putting a box on the shelf");
    ListAt(RefAt(store, SH.offBoxes), 0, &after);
    Il2CppObject* box = after > before ? ListAt(RefAt(store, SH.offBoxes), after - 1, &n) : nullptr;
    return UAlive(box) ? box : nullptr;
}
static void StockHere(size_t shop, Il2CppObject* box, const StockEntry& e) {
    bool held = e.flags & (SB_LEFT | SB_RIGHT);
    if (!held) {
        PlaceBox(CallObj0(H.mCompGameObject, box), e.at);
        Il2CppObject* home = RefAt(box, SH.offHome);
        if (UAlive(home) && SH.offHomePose) memcpy((char*)home + SH.offHomePose, &e.at, sizeof(Pose));
    }
    ShopBox& b = NumberBox(shop, box, e.num);
    if ((e.flags & SB_SOLD) && !b.sold) MarkSold(b);
    if (e.tag.known) TakeTag(b, e.tag);
    if (held) FriendMoves(b, true), b.who = e.who, b.hand = e.flags & SB_LEFT ? 0 : 1, b.target = e.at;
}
static bool SameBox(Il2CppObject* box, const StockEntry& e) {
    Il2CppObject *def = RefAt(box, SH.offContents), *sec = RefAt(box, SH.offSection);
    return UAlive(def) && DefHashCached(def) == e.def && (sec ? ManagedToUtf8((Il2CppString*)sec) : std::string()) == e.section &&
           BoxInt(SH.mPrice, box) == e.price && !*(bool*)((char*)box + SH.offSold);
}
static void FillShop(size_t i) {
    Shop& s = g_shops[i];
    Il2CppObject* store = il2cpp_gchandle_get_target(s.h);
    if (!UAlive(store)) return;
    if (s.filling && !s.matched) {  // first: which of ours can stay
        s.matched = true;
        std::vector<Il2CppObject*> boxes = BoxesOf(store);
        for (size_t k = 0; k < s.todo.size();) {
            StockEntry e = s.todo[k];
            Il2CppObject* same = nullptr;
            for (size_t j = 0; j < boxes.size() && !same && !(e.flags & SB_SOLD); j++)
                if (!HasNumber(boxes[j]) && SameBox(boxes[j], e)) same = boxes[j];
            if (!same) {
                k++;
                continue;
            }
            s.todo.erase(s.todo.begin() + k);
            s.made++;
            StockHere(i, same, e);
        }
        return;
    }
    if (s.filling && !s.todo.empty()) {  // one per frame: making one takes a moment
        StockEntry e = s.todo.front();
        s.todo.erase(s.todo.begin());
        if (Il2CppObject* b = MakeBox(store, e)) {
            s.made++;
            StockHere(i, b, e);
        } else {
            s.missed++;
            NLOG("store %s: couldn't show one of the host's boxes (type %08x, section '%s')", s.name, e.def, e.section.c_str());
        }
        return;
    }
    if (s.filling) {
        s.filling = false;
        s.filled = true;
        LOG("store %s: %d boxes for sale, %s shown%s", s.name, s.made, IsHost() ? "your friend's (they were here first)" : "the host's", s.missed ? " (some couldn't be)" : "");
        if (IsHost()) {  // and so they're saved: the host's save has the shops
            static const MethodInfo* m = nullptr;
            if (!m) m = FindMethod(il2cpp_object_get_class(store), "SaveCurrentStock", 0);
            if (m) SafeInvoke(m, store, nullptr, "keeping a shop's stock");
        }
    }
    if (s.filled)  // what your game put there itself goes
        for (Il2CppObject* b : BoxesOf(store))
            if (!*(bool*)((char*)b + SH.offSold) && !HasNumber(b)) TakeBoxAway(store, b, CallObj0(H.mCompGameObject, b));
}
static void TakeStock(size_t i, StockMsg& m) {
    Shop& s = g_shops[i];
    for (size_t k = 0; k < g_shopBoxes.size();) {
        ShopBox& b = g_shopBoxes[k];
        StockEntry* e = nullptr;
        for (auto& x : m.e)
            if (x.num == b.num) e = &x;
        // the host started over and counts anew: that number is another box now
        Il2CppObject* box = il2cpp_gchandle_get_target(b.h);
        Il2CppObject* def = e && UAlive(box) ? RefAt(box, SH.offContents) : nullptr;
        if (UAlive(def) && DefHashCached(def) != e->def) e = nullptr;
        if (b.store == i && !e) {  // numbered before, and the host doesn't have it any more
            Il2CppObject *go = BoxGo(b), *store = StoreOf(b);
            ForgetBox(k);
            if (UAlive(go)) TakeBoxAway(store, box, go);
            continue;
        }
        if (b.store == i) {
            e->have = true;
            bool told = !b.sold;
            NoticeSale(b);  // bought while you were apart
            told &= b.sold;
            if (b.sold && !told && !(e->flags & SB_SOLD)) TellBox(SM_SOLD, b.num);
            if (!b.sold && (e->flags & SB_SOLD)) MarkSold(b);
            Il2CppObject* go = BoxGo(b);
            bool mine = UAlive(go) && (HoldsBox(0, box) || HoldsBox(1, box));
            if (UAlive(go) && !mine && !(e->flags & (SB_LEFT | SB_RIGHT))) PlaceBox(go, e->at);
        }
        k++;
    }
    s.todo.clear();
    s.made = s.missed = 0;
    for (auto& e : m.e)
        if (!e.have) s.todo.push_back(e);
        else s.made++;
    s.filling = true;
    s.matched = false;
}

// ==== messages ====

// 134: you couldn't buy it: the box goes, and the same one is put on the shelf anew, not sold
static void BoxBackOnShelf(ShopBox& b) {
    Il2CppObject *box = il2cpp_gchandle_get_target(b.h), *go = BoxGo(b), *store = StoreOf(b);
    if (!UAlive(box) || !UAlive(go) || !UAlive(store)) return;
    Il2CppObject* def = RefAt(box, SH.offContents);
    if (!UAlive(def)) return;
    Il2CppObject *sec = RefAt(box, SH.offSection), *ref = RefAt(def, NA.offAssetRef), *home = RefAt(box, SH.offHome);
    StockEntry e = {};
    e.num = b.num, e.def = DefHashCached(def), e.price = BoxInt(SH.mPrice, box);
    e.ref = ref ? ManagedToUtf8((Il2CppString*)ref) : std::string();
    e.section = sec ? ManagedToUtf8((Il2CppString*)sec) : std::string();
    e.at = GoPose(go);
    if (UAlive(home) && SH.offHomePose) memcpy(&e.at, (char*)home + SH.offHomePose, sizeof(Pose));
    Shop& s = g_shops[b.store];
    ForgetBox((size_t)(&b - g_shopBoxes.data()));
    TakeBoxAway(store, box, go);
    s.todo.push_back(e);
    s.filling = s.matched = true;
}
static bool g_shopAsked = false;  // host: the friend wants to know what there is
static void OnShopMsg(Rd& r) {
    uint8_t what = r.u8();
    if (!SH.ok) return;
    if (what == SM_ITEMTAG || what == SM_ITEMOPEN) return OnItemBoxMsg(what, r);
    if (what == SM_PULL) return OnPullMsg(r);
    if (what == SM_WANT) {
        g_shopAsked |= KeepsPlace();
        return;
    }
    if (what == SM_STOCK) {
        StockMsg m;
        m.pos.x = r.f(), m.pos.y = r.f(), m.pos.z = r.f();
        for (int n = r.u16(); n > 0 && !r.bad; n--) {
            StockEntry e = {};
            e.num = r.u16();
            e.def = r.u32();
            e.ref = r.str();
            e.section = r.str();
            e.price = (int)r.u32();
            e.flags = r.u8();
            e.at = r.pose();
            if (!WireOff() && (e.price < 0 || e.price > 100000000 || m.e.size() >= 1000)) return;  // 134: no shop is like that
            e.who = g_who;
            if (!r.bad) m.e.push_back(e);
        }
        if (r.bad || KeepsPlace()) return;
        for (size_t i = 0; i < g_stockMsgs.size(); i++) {  // a newer one for the same store
            Vec3 d = VAdd(g_stockMsgs[i].pos, m.pos, -1.f);
            if (VDot(d, d) < 0.25f) g_stockMsgs.erase(g_stockMsgs.begin() + i--);
        }
        if (g_stockMsgs.size() < 32) g_stockMsgs.push_back(m);
        return;
    }
    uint16_t num = r.u16();
    bool place = what == SM_HELD || what == SM_AT;
    uint8_t flag = place ? r.u8() : 0;
    Pose p = place || what == SM_OPENED ? r.pose() : kNoPose;
    BoxTag tag;
    if (what == SM_TAG && !ReadTag(r, &tag)) return;
    if (r.bad) return;
    if (what == SM_NO && IsHost()) return;  // only the host says that: else a guest could give the host money
    if (IsHost() && !GuestMayStore() && (what == SM_SOLD || what == SM_GONE || what == SM_OPENED)) {  // 134: they can't buy here
        ShopBox* b = ShopBoxNo(num);
        if (b) NoticeSale(*b);  // you may have paid for it in this very frame
        if (!b || !b->sold) {
            static int logs = 0;
            if (LogMore(logs, 20)) LOG("shop: your friend wanted a box; you don't let others use your save: it stays here (134)");
            if (what == SM_SOLD) {
                To to(g_who);
                Wr w = ShopMsg(SM_NO);
                w.u16(num), w.u8(1);
                MsgSend(w.s);
            } else if (b && b->store < g_shops.size()) {
                g_shops[b->store].told = false;  // it's gone there: they get the list again
            }
            return;
        }
    }
    // one that's still to be made here, or a newer list that's waiting: it changes there
    auto change = [&](std::vector<StockEntry>& v) {
        for (size_t i = 0; i < v.size(); i++) {
            if (v[i].num != num) continue;
            if (what == SM_GONE || what == SM_OPENED) v.erase(v.begin() + i);
            else if (what == SM_SOLD) v[i].flags |= SB_SOLD;
            else if (what == SM_TAG) v[i].tag = tag;
            else if (place) v[i].at = p, v[i].flags = (uint8_t)((v[i].flags & SB_SOLD) | (what == SM_AT ? 0 : flag ? SB_RIGHT : SB_LEFT)), v[i].who = g_who;
            return;
        }
    };
    for (auto& m : g_stockMsgs) change(m.e);
    for (auto& s : g_shops) change(s.todo);
    ShopBox* b = ShopBoxNo(num);
    if (!b) return;
    if (place) {
        if (b->follows && b->who != g_who && SlotHere(b->who) && !TheirsBefore(b->who)) return;  // two friends reached for it
        if (!((b->myHand >= 0 || b->pulls) && (MineCounts() || (what == SM_AT && flag != AT_PULLED)))) b->who = g_who;
    }
    if (what == SM_HELD) {
        if ((b->myHand >= 0 || b->pulls) && MineCounts()) return;  // both reached for it: the host keeps it (MoveBoxes)
        FriendMoves(*b, true);
        b->hand = flag ? 1 : 0;
        b->target = p;
    } else if (what == SM_AT) {
        if ((b->myHand >= 0 || b->pulls) && (MineCounts() || flag != AT_PULLED)) return;
        FriendMoves(*b, true);
        b->hand = -1;
        b->target = p;
        if (flag != AT_LIES) return;
        if (Il2CppObject* go = BoxGo(*b)) PlaceBox(go, p);  // it lies still
        b->told = p;
        b->last = {p.px, p.py, p.pz};
        FriendMoves(*b, false);
    } else if (what == SM_SOLD) {
        NoticeSale(*b);  // you may have paid for it in this very frame
        if (LeadsHere() && b->sold) {
            To to(g_who);
            NLOG("shop: your friend paid for the box with %s too; they get the money back", b->name);
            TellBox(SM_NO, num);
        } else if (!b->sold) {
            NLOG("shop: your friend bought the box with %s", b->name);
            MarkSold(*b);
        }
    } else if (what == SM_NO) {
        int money[4] = {};
        const bool denied = r.o < r.s.size() && r.u8() == 1;
        if (denied && b->paid <= 0) return BoxBackOnShelf(*b);
        if (b->paid <= 0 || !SH.mRefund || SH.offMoney > 12) return;
        money[SH.offMoney / 4] = b->paid;
        void* a[1] = {money};
        SafeInvoke(SH.mRefund, nullptr, a, "giving money back");
        NLOG(denied ? "shop: the host doesn't let others buy here: the box with %s goes back, you got %d back (134)" : "shop: the box with %s was sold already; you got %d back", b->name, b->paid);
        b->paid = 0;
        if (denied) BoxBackOnShelf(*b);
    } else if (what == SM_TAG) {
        if (b->myHand < 0 && !b->pulls && BoxTags() && !TagPullOf(*b)) TakeTag(*b, tag);
    } else if (what == SM_OPENED) {
        NLOG("shop: your friend opened the box with %s: it bursts here too", b->name);
        BurstBox(*b, p);
        Il2CppObject *go = BoxGo(*b), *store = StoreOf(*b), *box = il2cpp_gchandle_get_target(b->h);
        ForgetBox((size_t)(b - g_shopBoxes.data()));
        if (UAlive(go)) TakeBoxAway(store, box, go);
    } else if (what == SM_GONE) {
        NLOG("shop: your friend %s the box with %s", b->sold ? "opened" : "took away", b->name);
        Il2CppObject *go = BoxGo(*b), *store = StoreOf(*b), *box = il2cpp_gchandle_get_target(b->h);
        ForgetBox((size_t)(b - g_shopBoxes.data()));
        if (UAlive(go)) TakeBoxAway(store, box, go);
    }
}

// ==== per frame ====

static void SendBoxPlace(ShopBox& b, uint8_t what, uint8_t flag, const Pose& p, double now) {
    Wr w = ShopMsg(what);
    w.u16(b.num);
    w.u8(flag);
    w.pose(p);
    MsgSend(w.s);
    b.told = p;
    b.toldAt = now;
}
static bool PoseFar(const Pose& a, const Pose& b, float m, float cosHalf) {
    Vec3 d = {a.px - b.px, a.py - b.py, a.pz - b.pz};
    return VDot(d, d) > m * m || fabsf(a.qx * b.qx + a.qy * b.qy + a.qz * b.qz + a.qw * b.qw) < cosHalf;
}

static void MoveBoxes(Il2CppObject* player, double now, float dt) {
    static size_t turn = 0;
    turn++;
    const bool lead = LeadsHere();
    for (size_t i = 0; i < g_shopBoxes.size(); i++) {
        ShopBox& b = g_shopBoxes[i];
        Il2CppObject* box = il2cpp_gchandle_get_target(b.h);
        Il2CppObject* st = UAlive(box) ? RefAt(box, SH.offStorable) : nullptr;
        bool stored = b.sold && UAlive(st) && InStorage(st);
        if (!UAlive(box) || stored) {  // a level that ends takes the shop along: that's nobody's doing
            if (b.store < g_shops.size() && UAlive(il2cpp_gchandle_get_target(g_shops[b.store].h))) {
                NLOG("shop: the box with %s is %s", b.name, stored ? "in the storage" : b.sold ? "open" : "gone");
                if (b.sold && !stored && BoxTags() && now - b.pulledAt < 0.5) {  // you tore its tag off
                    Wr w = ShopMsg(SM_OPENED);
                    w.u16(b.num);
                    w.pose(b.lastPose);
                    MsgSend(w.s);
                } else TellBox(SM_GONE, b.num);
                if (b.sold && !stored) {
                    if (g_opened.size() >= 8) g_opened.erase(g_opened.begin());
                    g_opened.push_back({b.last, now});
                }
            }
            ForgetBox(i--);
            continue;
        }
        NoticeSale(b);
        int hand = -1;
        for (int h = 1; h >= 0; h--)
            if (HoldsBox(h, box)) hand = h;
        int tagHand = b.sold && BoxTags() ? TagHand(player, box) : -1;
        if (hand >= 0 && !b.follows) b.theirs = false;
        if (b.follows && b.hand >= 0 && b.sold && BoxTags() && TagPullOn()) {  // in their hand: you can pull its tag
            if (tagHand >= 0) TagPullBegin(b, box, tagHand, now), tagHand = -1;
            TagPullFrame(b, box, now);
        }
        if (b.follows && (hand >= 0 || tagHand >= 0)) {  // both reached for it at once, whoever noticed first: the host keeps it
            if (MineBefore(b.who)) FriendMoves(b, false);
            else if (NA.mForceDrop) {
                Il2CppObject *in = hand >= 0 ? g_held[hand].interactable : nullptr, *tag = tagHand >= 0 ? RefAt(box, SH.offTagInter) : nullptr;
                if (UAlive(in) || UAlive(tag)) NLOG("shop: you both reached for the box with %s; the host has it", b.name);
                if (UAlive(in)) SafeInvoke(NA.mForceDrop, in, nullptr, "letting go of a box");
                if (UAlive(tag)) SafeInvoke(NA.mForceDrop, tag, nullptr, "letting go of a box's tag");
            }
        }
        if (b.sold && BoxTags()) {  // one nobody touches: a look now and then is enough
            bool mine = !b.follows && (hand >= 0 || tagHand >= 0 || b.settling || lead);
            if (!mine || hand >= 0 || tagHand >= 0 || now - b.theirAt < 0.7 || b.settling || b.tagNews || b.pulls || !b.tagTold || (turn + i) % 15 == 0)
                TagFrame(b, box, mine, mine && tagHand >= 0, now, dt);
        }
        if (b.follows && !SlotHere(b.who)) FriendMoves(b, false);
        if (b.follows) {
            Who who(b.who);
            if (b.hand >= 0) b.cur = PoseMul(g_smooth[1 + b.hand], b.target);
            else b.cur = Lerp(b.cur, b.target, 1.f - expf(-dt * 20.f));
            Il2CppObject* go = CallObj0(H.mCompGameObject, box);
            PlaceBox(go, b.cur);
            b.lastPose = b.cur;
            if ((turn + i) % 30 == 0 && SI.type) KeepInSight(GetComponent(go, SI.type));
            continue;
        }
        // now and then: something pushed it
        if (hand < 0 && tagHand < 0 && b.myHand < 0 && !b.settling && !(lead && (turn + i) % 45 == 0)) continue;
        Pose at = GoPose(CallObj0(H.mCompGameObject, box));
        b.last = {at.px, at.py, at.pz};
        b.lastPose = at;
        bool first = tagHand >= 0 && !b.pulls;
        b.pulls = tagHand >= 0;
        if (first) NLOG("shop: you pull the tag of the box with %s", b.name);
        if (hand >= 0) {
            Pose rel = DrawnInHand(hand, GoTr(CallObj0(H.mCompGameObject, box)));
            if (b.myHand < 0) NLOG("shop: you took the box with %s", b.name);
            if (hand != b.myHand || (now - b.toldAt > 0.1 && PoseFar(rel, b.told, 0.01f, 0.9995f))) SendBoxPlace(b, SM_HELD, (uint8_t)hand, rel, now);
            b.myHand = hand;
            b.settling = false;
            continue;
        }
        if (b.pulls) {  // only its tag is in your hand: the box is yours all the same, wherever it lies
            if (first || now - b.toldAt > 1.0 || (now - b.toldAt > 0.07 && PoseFar(at, b.told, 0.005f, 0.9999f)))
                SendBoxPlace(b, SM_AT, AT_PULLED, at, now);
            b.myHand = -1;
            b.settling = true;
            b.moved = now;
            continue;
        }
        if (b.myHand >= 0 || (!b.settling && PoseFar(at, b.told, 0.03f, 0.996f))) {
            b.myHand = -1;
            b.settling = true;
            b.moved = now;
            SendBoxPlace(b, SM_AT, 0, at, now);
        }
        if (!b.settling) continue;
        if (PoseFar(at, b.told, 0.005f, 0.9999f)) {
            b.moved = now;
            if (now - b.toldAt > 0.07) SendBoxPlace(b, SM_AT, 0, at, now);
        } else if (now - b.moved > 0.4) {
            b.settling = false;
            SendBoxPlace(b, SM_AT, 1, at, now);
        }
    }
}

static void StoresFrame(Il2CppObject* player, uint32_t scene) {
    TIMED_D("save: shops");
    SlowStep slow("the shops", "stores");
    ItemBoxesFrame(player, NowSec());
    GiftsFrame(scene, NowSec());
    if (!g_cfg.shareEconomy || !NA.ok || g_cfg.mode == Config::OFF) return;
    if (!SH.tried) ResolveStores();
    if (!SH.ok) return;
    double now = NowSec();
    static double last = now;
    float dt = (float)(now - last);
    last = now;
    if (g_shopLevel != g_netLevel) {
        ForgetShops();
        g_shopLevel = g_netLevel;
        g_shopSince = now;
    }
    if (R.ok && g_here.loading) return;
    static double looked = -1e9;
    bool due = g_shopLook;
    for (double at : {1.0, 6.0})  // the second only where a store can't say itself that it started
        if (at < 2 || !orig_StoreStart) due |= now - g_shopSince > at && looked < g_shopSince + at;
    if (due && now - looked > 1.0 && SearchTurn()) {
        looked = now;
        g_shopLook = false;
        FindShops();
    }
    static double swept = 0;
    if (now - swept > 0.25) {  // one you opened or stored, or that the game took away
        swept = now;
        for (auto& s : g_shops) OffTheList(il2cpp_gchandle_get_target(s.h), nullptr);
    }
    static uint32_t withSession = 0, withEpoch = 0;
    if (!PeerLive() || !GroupSession() || g_remote.sceneHash != scene) {
        withSession = 0;
        for (auto& b : g_shopBoxes) {
            FriendMoves(b, false);
            TearSound(b, false);
            b.tag.flags &= ~BT_PULLED;
        }
        return;  // whoever comes is told everything
    }
    KeeperFrame(now, true);
    if (!KeeperKnown()) return;  // a moment: whose shops are they? vendo.inc
    static bool kept = false;
    if (kept != KeepsPlace()) {  // the numbers go on from the highest the other one gave
        kept = KeepsPlace();
        withSession = 0;
        for (auto& b : g_shopBoxes)
            if (b.num >= g_shopNext) g_shopNext = (uint16_t)(b.num + 1);
        if (kept) g_stockMsgs.clear();
        for (auto& s : g_shops)
            if (kept) s.filling = s.filled = false, s.todo.clear();
    }
    if (withSession != SessionsHere() || withEpoch != MsgEpochs()) {
        withSession = SessionsHere();
        withEpoch = MsgEpochs();
        for (auto& s : g_shops) s.told = false;
        for (auto& b : g_shopBoxes) b.tagTold = b.pulls = false;
        if (!KeepsPlace()) MsgSend(ShopMsg(SM_WANT).s);
    }
    if (g_shopAsked) {
        g_shopAsked = false;
        for (auto& s : g_shops) s.told = false;
    }
    static double step = 0;
    bool look = now - step > 0.25;
    if (look) step = now;
    for (size_t i = 0; i < g_shops.size(); i++) {
        Shop& s = g_shops[i];
        Il2CppObject* store = il2cpp_gchandle_get_target(s.h);
        if (!UAlive(store)) continue;
        if (s.filling) {
            FillShop(i);
            continue;
        }
        if (!look) continue;
        // the boxes without numbers: the game may still be putting them up and shuffling them
        float sum = 0;
        std::vector<Il2CppObject*> fresh;
        for (Il2CppObject* b : BoxesOf(store)) {
            if (HasNumber(b)) continue;
            Vec3 p = GetPos(CallObj0(H.mCompTransform, b));
            sum += p.x + p.y * 3 + p.z * 7;
            fresh.push_back(b);
        }
        if ((int)fresh.size() != s.count || fabsf(sum - s.sum) > 0.01f) s.count = (int)fresh.size(), s.sum = sum, s.still = now;
        bool still = now - s.still > 1.5;
        if (KeepsPlace()) {
            if (!still || (fresh.empty() && s.told)) continue;
            for (Il2CppObject* b : fresh) NumberBox(i, b, g_shopNext++);
            SendStock(i);
            continue;
        }
        if (!still && !s.filled) continue;
        for (size_t k = 0; k < g_stockMsgs.size(); k++) {
            Vec3 d = VAdd(g_stockMsgs[k].pos, s.pos, -1.f);
            if (VDot(d, d) > 0.25f) continue;
            TakeStock(i, g_stockMsgs[k]);
            g_stockMsgs.erase(g_stockMsgs.begin() + k);
            break;
        }
        if (s.filled && !s.filling) FillShop(i);
    }
    MoveBoxes(player, now, dt);
}

// Joiner: the paid boxes lie in the host's game too, and are stored there
static void HideShopBoxes(std::vector<Il2CppObject*>& off) {
    if (IsHost()) return;
    for (auto& b : g_shopBoxes) {
        Il2CppObject* go = b.sold ? BoxGo(b) : nullptr;
        if (!UAlive(go) || !GoActive(go)) continue;
        SetActive(go, false);
        off.push_back(go);
    }
}
