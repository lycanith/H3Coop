// ==== items ====
// Items are identified by their ItemDef's name (hashed) and, as a fallback, by the name of the object (= its prefab's name)

#pragma pack(push, 1)
struct ItemSlot {
    uint32_t defHash;  // Fnv(ItemDef name), 0 = unknown
    uint32_t objHash;  // Fnv(object name without "(Clone)"), 0 = empty hand
    uint32_t netId;    // the shared item it is (netitems.inc), 0 = not shared
    float lp[3];       // item root relative to the hand (wrist) pose
    float lq[4];
};
struct ItemPacket {
    char magic[4];
    uint32_t seq;
    uint32_t sceneHash;
    ItemSlot slot[2];
    uint32_t wear[9];  // what they wear, Fnv(ItemDef name) per slot (avatar.inc), 0 = nothing / unknown
};
enum { WF_HELD = 1, WF_STORED = 2, WF_GONE = 4 };
struct WorldEntry {
    uint32_t id;
    uint32_t defHash, objHash;
    uint8_t flags;
    uint8_t pad[3];
    float p[3];
    int16_t q[4];
};
struct WorldPacket {
    char magic[4];
    uint32_t session;  // sender's game session: new one = new item numbering
    uint32_t sceneHash;
    uint8_t count;
    uint8_t pad[3];
    WorldEntry e[32];  // with encryption it fits 1200 bytes: kNetMaxPlain
};
#pragma pack(pop)
static const int kWorldMax = 32;
static_assert(sizeof(WorldPacket) <= kNetMaxPlain, "too big to send");
static_assert(sizeof(ItemPacket) <= kNetMaxPlain, "too big to send");

struct ItemApi {
    bool tried = false, ok = false, gloveOk = false;
    Il2CppClass* ItemDef = nullptr;
    Il2CppObject *itemDefType = nullptr, *storableType = nullptr, *gloveDefType = nullptr, *springGloveType = nullptr, *compoundType = nullptr;
    size_t offCompRoot = 0, offVrbStorable = 0, offPropItem = 0, offBoxContents = 0;
    Il2CppObject* storeBoxType = nullptr;
    size_t offHover = 0, offHoverWas = 0;
    Il2CppObject* spawnerType = nullptr;
    Il2CppObject* pooperType = nullptr;  // the Recyclr's "withdraw" puts modules on the Vendo's tray (ResourcePooper)
    size_t offPooperTable = 0, offPooping = 0;
    size_t offHoldStorable = 0, offHoldInteractable = 0, offStorableDef = 0;
    const MethodInfo *mGetPrefab = nullptr, *mIsChildOf = nullptr, *mInStorage = nullptr, *mSetGlovePerHand = nullptr, *mRefGetHandle = nullptr, *mGetProperty = nullptr;
} IT;

static Il2CppObject* SafeInvoke(const MethodInfo* m, void* self, void** args, const char* what);  // netitems.inc

static bool ParamIs(const MethodInfo* m, uint32_t idx, const char* type) {
    if (!type) return true;  // any, or none: a method without parameters
    char* tn = il2cpp_type_get_name(il2cpp_method_get_param(m, idx));
    for (char* c = tn; c && *c; c++)
        if (*c == '+' || *c == '/') *c = '.';  // a class inside a class
    return tn && !strcmp(tn, type);
}
static const MethodInfo* FindMethodP(Il2CppClass* k, const char* name, int argc, uint32_t idx, const char* type) {
    if (!k) return nullptr;
    void* it = nullptr;
    while (const MethodInfo* m = il2cpp_class_get_methods(k, &it)) {
        if (strcmp(il2cpp_method_get_name(m), name) || (int)il2cpp_method_get_param_count(m) != argc) continue;
        if (ParamIs(m, idx, type)) return m;
    }
    LOG("method not found: %s(%d) with %s", name, argc, type);
    return nullptr;
}

static Il2CppObject* TypeObj(Il2CppClass* k) {
    if (!k) return nullptr;
    Il2CppObject* t = il2cpp_type_get_object(il2cpp_class_get_type(k));
    if (t) il2cpp_gchandle_new(t, false);
    return t;
}

static void ResolveItems() {
    IT.tried = true;
    if (!G.tried) ResolveGloves();
    Il2CppClass* IH = FindClass("Footlong", "InteractionHand");
    Il2CppClass* Storable = FindClass("Footlong", "Storable");
    IT.ItemDef = FindClass("Footlong.Content", "ItemDef");
    if (IH) {
        IT.offHoldStorable = FieldOff(IH, "<HoldingStorable>k__BackingField");
        IT.offHoldInteractable = FieldOff(IH, "<HoldingInteractable>k__BackingField");
        IT.offHover = FieldOff(IH, "<HoveringInteractable>k__BackingField"), IT.offHoverWas = FieldOff(IH, "oldHoveringInteractable");
    }
    if (Storable) {
        IT.offStorableDef = FieldOff(Storable, "<Def>k__BackingField");
        IT.storableType = TypeObj(Storable);
        IT.mInStorage = FindMethod(Storable, "get_IsInStorage", 0);
    }
    if (IT.ItemDef) {
        IT.mGetPrefab = FindMethod(IT.ItemDef, "get_Prefab", 0);
        IT.itemDefType = TypeObj(IT.ItemDef);
    }
    // ItemDef.Prefab is a content reference, not the model itself
    if (Il2CppClass* Comp = FindClass("Footlong", "CompoundRigidbody")) {
        IT.compoundType = TypeObj(Comp);
        IT.offCompRoot = FieldOff(Comp, "root");
    }
    if (Il2CppClass* Vrb = FindClass("Footlong", "VirtualRigidbody")) IT.offVrbStorable = FieldOff(Vrb, "_storable");
    // Storable.Def is the item's storage settings; its Item field is the ItemDef itself
    if (Il2CppClass* SB = FindClass("Footlong", "StoreBox")) {
        IT.storeBoxType = TypeObj(SB);
        IT.offBoxContents = FieldOff(SB, "contents");
    }
    if (Il2CppClass* Prop = FindClass("Footlong.Content", "ItemDefProperty"))
        IT.offPropItem = FieldOff(Prop, "<Item>k__BackingField");
    if (Il2CppClass* Ref = FindClass("Footlong.Content", "InternalReference"))
        IT.mRefGetHandle = FindMethod(Ref, "GetHandle", 3);
    IT.mIsChildOf = FindMethod(U.Transform, "IsChildOf", 1);
    IT.ok = G.ok && IT.offHoldStorable && IT.offStorableDef && IT.mGetPrefab && H.mFindAll && H.mInstantiate &&
            H.mDestroyImmediate && H.componentType && H.mCompGameObject && H.mCompTransform && U.mSetActive &&
            U.mGoGetTransform;
    if (Il2CppClass* Sp = FindClass("Footlong.VendOS.ItemSpawner", "ItemSpawner")) IT.spawnerType = TypeObj(Sp);
    if (Il2CppClass* Po = FindClass("Footlong", "ResourcePooper")) {
        IT.offPooperTable = FieldOff(Po, "_tableMeshRenderer");
        IT.offPooping = FieldOff(Po, "<IsPooping>k__BackingField");
        if (IT.offPooperTable && IT.offPooping) IT.pooperType = TypeObj(Po);
    }
    LOG("Recyclr withdrawals: %s", IT.pooperType ? "shared" : "not shared (ResourcePooper not found)");
    // gloves
    Il2CppClass* GS = FindClass("Footlong", "GloveSwitcher");
    if (GS) IT.mSetGlovePerHand = FindMethod(GS, "SetGlovePerHand", 2);
    if (IT.mSetGlovePerHand) {
        Il2CppClass* defK = il2cpp_class_from_type(il2cpp_method_get_param(IT.mSetGlovePerHand, 0));
        IT.gloveDefType = TypeObj(defK);
        LOG("glove switching takes %s, %s", il2cpp_type_get_name(il2cpp_method_get_param(IT.mSetGlovePerHand, 0)),
            il2cpp_type_get_name(il2cpp_method_get_param(IT.mSetGlovePerHand, 1)));
    }
    if (Il2CppClass* FF = FindClass("Footlong", "GlovesFloppyFingers")) IT.springGloveType = TypeObj(FF);
    IT.mGetProperty = IT.ItemDef ? FindMethodArg(IT.ItemDef, "GetProperty", 1, 0, "System.Type") : nullptr;
    IT.gloveOk = IT.ok && IT.offPropItem && IT.mGetProperty && IT.mSetGlovePerHand && IT.gloveDefType && H.gloveSwitcherType;
    LOG("held items: %s; world items: %s; gloves: %s", IT.ok ? "available" : "unavailable",
        IT.ok && IT.storableType ? "available" : "unavailable", IT.gloveOk ? "available" : "unavailable");
    LOG("jelly gloves on your friend: %s (54)", TEST_SWITCH("JELLYHAND_OFF") ? "switched off" : IT.springGloveType && H.mBehaviourEnabled ? "available" : "missing");
}

// Name of an object without Unity's "(Clone)" suffix, hashed
static uint32_t ObjNameHash(Il2CppObject* o, char* out = nullptr, size_t cap = 0) {
    char nm[96];
    ObjName(o, nm, sizeof(nm));
    char* c = strstr(nm, "(Clone)");
    if (c) *c = 0;
    size_t n = strlen(nm);
    while (n && nm[n - 1] == ' ') nm[--n] = 0;
    if (out) snprintf(out, cap, "%s", nm);
    return nm[0] ? Fnv(nm) : 0;
}

// What an item is: ItemDef name hash + object name hash
static Il2CppObject* StorableItemDef(Il2CppObject* st);
static void ItemIdentity(Il2CppObject* storable, uint32_t* defHash, uint32_t* objHash, char* name, size_t cap) {
    *defHash = 0;
    *objHash = 0;
    Il2CppObject* def = StorableItemDef(storable);
    char dn[96] = "";
    if (def) {
        ObjName(def, dn, sizeof(dn));
        if (dn[0]) *defHash = Fnv(dn);
    }
    char on[96] = "";
    *objHash = ObjNameHash(CallObj0(H.mCompGameObject, storable), on, sizeof(on));
    // no readable item type: the object's own name stands in for it, so the same item still matches up on both sides
    if (!*defHash && *objHash > 1 && strcmp(on, "Affixment Root")) *defHash = *objHash ^ 0x5bd1e995u;
    // a shop box: what's in it is part of what it is (its picture shows the product)
    char cn[96] = "";
    if (IT.storeBoxType && IT.offBoxContents) {
        Il2CppObject* go = CallObj0(H.mCompGameObject, storable);
        Il2CppObject* sb = UAlive(go) ? GetComponent(go, IT.storeBoxType) : nullptr;
        Il2CppObject* contents = UAlive(sb) ? *(Il2CppObject**)((char*)sb + IT.offBoxContents) : nullptr;
        if (UAlive(contents)) {
            ObjName(contents, cn, sizeof(cn));
            if (cn[0]) *objHash = (*objHash * 31u) ^ Fnv(cn);
        }
    }
    if (name) {
        if (cn[0]) snprintf(name, cap, "%s (%s)", dn[0] ? dn : on, cn);
        else snprintf(name, cap, "%s", dn[0] ? dn : on);
    }
}

// ==== local side -- ====

struct LocalHeld {
    Il2CppObject* storable = nullptr;
    Il2CppObject* vrb = nullptr;           // the body the hand is on (of several stuck together: that part)
    Il2CppObject* interactable = nullptr;  // what the game says the hand holds
    Il2CppObject* root = nullptr;  // the item's transform
    uint32_t defHash = 0, objHash = 0;
    char name[64] = "";
};
static LocalHeld g_held[2];
static GcHandle g_heldPin[2][2];  // keeps each hand's storable and root alive while it's in g_held
static void PinHeld(int h) {
    for (GcHandle& p : g_heldPin[h])
        if (p) il2cpp_gchandle_free(p), p = 0;
    if (g_held[h].storable) g_heldPin[h][0] = il2cpp_gchandle_new(g_held[h].storable, false);
    if (g_held[h].root) g_heldPin[h][1] = il2cpp_gchandle_new(g_held[h].root, false);
}
static Pin g_heldPart[2][2];  // ...and the body and the interactable: messages and hooks use them before the next look
static uint32_t g_itemSeq = 0;
static double g_lastItemSend = 0, g_lastWorldSend = 0;
static int g_heldDiag = 0;

static void ShareItem(Il2CppObject* storable, const char* why);  // world items, below
static bool IsWeenieThing(Il2CppObject* comp);  // weenies.inc: they're shared as enemies
static bool NetOn();                                              // netitems.inc
static uint32_t NetIdOfStorable(Il2CppObject* storable);
static bool NetHasRealCopy(uint32_t id);
static bool NetCameOutOfHeldItem(Il2CppObject* storable);
static Il2CppObject* HandOf(Il2CppObject* player, int h);
static Il2CppObject* HandPart(Il2CppObject* ih, int h, Il2CppObject** interactable);
static Il2CppObject* KeyStorable(Il2CppObject* key);
static void ResolveNetOnce();
static void InstallNetHooks();
static void WornHashes(Il2CppObject* player, uint32_t out[9]);  // avatar.inc
static void DressGhost();                                      // avatar.inc
static bool IsSpentRound(Il2CppObject* storable);                // fx.inc
static void NetMarkActive(Il2CppObject* storable);
static void NetFrame(Il2CppObject* player, uint32_t scene, float dt);
static void PollGrabs(Il2CppObject* player);
static bool PartnerHas(Il2CppObject* in);  // partner.inc
static Il2CppObject* KeyVrb(Il2CppObject* vrb);
static Il2CppObject* StorableVrb(Il2CppObject* storable);
static bool ReallyNew(Il2CppObject* storable);  // shareditems.inc
struct NetItem;
static NetItem* NetRegister(Il2CppObject* key, const Pose* origin, const char* why);
static bool IsShopBox(Il2CppObject* storable);  // stores.inc
static bool OutOfShopBox(Vec3 p);

// The ItemDef of a storable (null when it has none)
static Il2CppObject* StorableItemDef(Il2CppObject* st) {
    if (!UAlive(st) || !IT.offStorableDef) return nullptr;
    Il2CppObject* d = *(Il2CppObject**)((char*)st + IT.offStorableDef);
    if (!UAlive(d)) return nullptr;
    if (IT.offPropItem) {
        const char* cn = il2cpp_class_get_name(il2cpp_object_get_class(d));
        if (cn && strcmp(cn, "ItemDef")) {
            Il2CppObject* item = *(Il2CppObject**)((char*)d + IT.offPropItem);
            return UAlive(item) ? item : nullptr;
        }
    }
    return d;
}
static bool StorableHasDef(Il2CppObject* st) { return StorableItemDef(st) != nullptr; }

// The actual item behind a storable
static Il2CppObject* ItemStorableUncached(Il2CppObject* st);
static Il2CppObject* ItemStorable(Il2CppObject* st) {
    if (!Alive(st) || StorableHasDef(st)) return st;
    // each entry is kept alive by a GC handle
    static Il2CppObject* in[4] = {};
    static Il2CppObject* out[4] = {};
    static GcHandle pin[4][2] = {};
    static int next = 0;
    for (int i = 0; i < 4; i++)
        if (in[i] == st && (out[i] == st || StorableHasDef(out[i]))) return out[i];
    Il2CppObject* r = ItemStorableUncached(st);
    for (GcHandle& h : pin[next])
        if (h) il2cpp_gchandle_free(h), h = 0;
    in[next] = st;
    out[next] = r;
    pin[next][0] = il2cpp_gchandle_new(st, false);
    if (r && r != st) pin[next][1] = il2cpp_gchandle_new(r, false);
    next = (next + 1) & 3;
    return r;
}
static Il2CppObject* ItemStorableUncached(Il2CppObject* st) {
    Il2CppObject* go = CallObj0(H.mCompGameObject, st);
    if (!Alive(go)) return st;
    if (IT.compoundType && IT.offCompRoot && IT.offVrbStorable) {
        Il2CppObject* c = GetComponent(go, IT.compoundType);
        Il2CppObject* rv = Alive(c) ? *(Il2CppObject**)((char*)c + IT.offCompRoot) : nullptr;
        Il2CppObject* s2 = Alive(rv) ? *(Il2CppObject**)((char*)rv + IT.offVrbStorable) : nullptr;
        if (StorableHasDef(s2)) return s2;
    }
    void* arr = GetComponentsDeep(go, IT.storableType);
    uint32_t n = arr ? il2cpp_array_length(arr) : 0;
    for (uint32_t i = 0; i < n; i++) {
        Il2CppObject* s2 = (Il2CppObject*)ArrayAt(arr, i);
        if (s2 != st && StorableHasDef(s2)) return s2;
    }
    static int logs = 0;
    if (LogMore(logs, 6)) {
        char nm[64];
        ObjName(go, nm, sizeof(nm));
        std::string comps;
        if (void* ca = GetComponentsDeep(go, H.componentType)) {
            uint32_t cn = il2cpp_array_length(ca);
            for (uint32_t i = 0; i < cn && i < 12; i++) {
                Il2CppObject* c = (Il2CppObject*)ArrayAt(ca, i);
                const char* k = c ? il2cpp_class_get_name(il2cpp_object_get_class(c)) : nullptr;
                if (k) comps += std::string(comps.empty() ? "" : ", ") + k;
            }
        }
        LOG("note: %s has no item type (parts: %s)", nm, comps.c_str());
    }
    return st;
}

// The storable in a hand: InteractionHand.HoldingStorable, or the Storable on the held interactable's object when that isn't set
static Il2CppObject* HeldStorable(Il2CppObject* ih) {
    if (!Alive(ih)) return nullptr;
    Il2CppObject* st = *(Il2CppObject**)((char*)ih + IT.offHoldStorable);
    if (Alive(st)) return ItemStorable(st);
    if (!IT.offHoldInteractable || !IT.storableType) return nullptr;
    Il2CppObject* in = *(Il2CppObject**)((char*)ih + IT.offHoldInteractable);
    if (!Alive(in)) return nullptr;
    Il2CppObject* go = CallObj0(H.mCompGameObject, in);
    st = Alive(go) ? GetComponent(go, IT.storableType) : nullptr;
    return Alive(st) ? ItemStorable(st) : nullptr;
}

static void ReadHeld(Il2CppObject* player) {
    for (int h = 0; h < 2; h++) {
        Il2CppObject *ih = HandOf(player, h), *in = nullptr;
        // the very body the hand is on (a magazine in a gun, not the pair of them)
        Il2CppObject* v = HandPart(ih, h, &in);
        Il2CppObject* st = v ? KeyStorable(v) : nullptr;
        if (!UAlive(st) && !PartnerHas(in)) {
            st = HeldStorable(ih);
            if (st && !v) v = StorableVrb(st);
        }
        LocalHeld& held = g_held[h];
        g_heldPart[h][0] = st ? v : nullptr, g_heldPart[h][1] = st ? in : nullptr;
        if (!st) {
            if (held.storable && g_heldDiag < 40) {
                g_heldDiag++;
                LOG("you let go of %s (%s hand)", held.name, h ? "right" : "left");
            }
            if (held.storable) {
                held = LocalHeld();
                PinHeld(h);
            }
            static Pin lastNon[2];
            if (g_heldDiag < 6 && UAlive(in) && lastNon[h] != in) {
                g_heldDiag++;
                lastNon[h] = in;
                char nm[64];
                ObjName(in, nm, sizeof(nm));
                LOG("you're holding %s, which isn't an item (not shown)", nm);
            }
            continue;
        }
        held.vrb = v;
        held.interactable = in;
        if (st == held.storable && Alive(held.root)) continue;
        LocalHeld lh;
        lh.storable = st;
        lh.vrb = v;
        lh.interactable = in;
        lh.root = CallObj0(H.mCompTransform, st);
        ItemIdentity(st, &lh.defHash, &lh.objHash, lh.name, sizeof(lh.name));
        held = lh;
        PinHeld(h);
        if (g_heldDiag < 40) {
            g_heldDiag++;
            LOG("you picked up %s (%s hand; item type %08x, object %08x)", lh.name[0] ? lh.name : "?",
                h ? "right" : "left", lh.defHash, lh.objHash);
        }
        ShareItem(st, "held");
    }
}

static const uint32_t kPlainGloves = 1;  // ItemPacket::wear of a hand with the game's default gloves
static void GlovesFromSlots(uint32_t wear[9]);  // avatar.inc

static void SendItems(Il2CppObject* player, uint32_t scene) {
    if (!IT.ok || g_sock < 0 || !g_havePeer || !player) return;
    double now = NowSec();
    if (now - g_lastItemSend < 1.0 / 30.0) return;
    g_lastItemSend = now;
    ItemPacket p = {};
    memcpy(p.magic, kItemMagic, 4);
    p.seq = ++g_itemSeq;
    p.sceneHash = scene;
    for (int h = 0; h < 2; h++) {
        if (!g_held[h].storable || !Alive(g_held[h].root) || !g_cfg.showItems) continue;
        if (IsShopBox(g_held[h].storable)) continue;  // the box itself follows the hand
        if (h == 1 && g_held[1].storable == g_held[0].storable) continue;  // a two-handed grip shows on hand 0
        p.slot[h].defHash = g_held[h].defHash;
        p.slot[h].objHash = g_held[h].objHash ? g_held[h].objHash : 1;
        p.slot[h].netId = NetIdOfStorable(g_held[h].storable);
        const Pose in = DrawnInHand(h, g_held[h].root);
        const Vec3 lp = {in.px, in.py, in.pz};
        const Quat lq = {in.qx, in.qy, in.qz, in.qw};
        memcpy(p.slot[h].lp, &lp, sizeof(lp));
        memcpy(p.slot[h].lq, &lq, sizeof(lq));
    }
    WornHashes(player, p.wear);
    GlovesFromSlots(p.wear);
    NetSend(&p, sizeof(p));
}

// ==== world items (local): items you spawned or handled ====

struct SharedItem {
    uint32_t id;
    Il2CppObject* st;
    Pin tr;
    GcHandle handle;  // st's
    uint32_t defHash, objHash;
    Vec3 lastPos;
    Quat lastRot;
    double lastSent, lastChange;
    uint8_t lastFlags;
    char name[48];
};
struct GoneItem {
    uint32_t id;
    double until;
};
static std::vector<SharedItem> g_shared;
static std::vector<GoneItem> g_gone;
static uint32_t g_nextItemId = 1, g_sharedScene = 0;
static const size_t kMaxShared = 256;

static void ShareItem(Il2CppObject* storable, const char* why) {
    storable = ItemStorable(storable);  // several things stuck together: the main one
    if (IsShopBox(storable)) return;    // both games have it
    if (IsWeenieThing(storable)) return;  // shared as an enemy: weenies.inc
    if (NetOn()) {  // real shared items instead of look-alikes
        Il2CppObject* key = StorableVrb(storable);
        if (UAlive(key)) {
            NetRegister(key, nullptr, why);
            return;
        }
        // Can't be copied: your friend sees a look-alike of it instead, in your hand and wherever you put it
        static int logs = 0;
        if (LogMore(logs, 8)) {
            char nm[64];
            ObjName(CallObj0(H.mCompGameObject, storable), nm, sizeof(nm));
            LOG("%s can't be copied into your friend's game; they see a look-alike of it", nm);
        }
    }
    if (!IT.ok || !Alive(storable) || g_cfg.mode == Config::OFF || !g_cfg.showItems) return;
    for (auto& s : g_shared)
        if (s.st == storable) return;
    if (g_shared.size() >= kMaxShared) {  // forget the oldest
        if (g_shared[0].handle) il2cpp_gchandle_free(g_shared[0].handle);
        g_shared[0].tr = nullptr;
        g_gone.push_back({g_shared[0].id, NowSec() + 2});
        g_shared.erase(g_shared.begin());
    }
    SharedItem s = {};
    s.id = g_nextItemId++;
    s.st = storable;
    s.tr = CallObj0(H.mCompTransform, storable);
    s.handle = il2cpp_gchandle_new(storable, false);
    ItemIdentity(storable, &s.defHash, &s.objHash, s.name, sizeof(s.name));
    s.lastSent = s.lastChange = -1e9;
    g_shared.push_back(s);
    static int logs = 0;
    if (logs < 30) {
        logs++;
        LOG("sharing %s with your friend (%s)", s.name[0] ? s.name : "?", why);
    }
}

static bool IsHeldLocally(Il2CppObject* st) { return st && (st == g_held[0].storable || st == g_held[1].storable); }

static void SendWorld(uint32_t scene) {
    if (!IT.ok || g_sock < 0 || !g_havePeer || !g_cfg.showItems) return;  // with shared items on: only those that can't be shared
    double now = NowSec();
    if (now - g_lastWorldSend < 1.0 / 15.0) return;
    g_lastWorldSend = now;
    if (scene != g_sharedScene) {  // new scene: the old items are gone
        for (auto& s : g_shared)
            s.tr = nullptr, s.handle ? il2cpp_gchandle_free(s.handle) : (void)0;
        g_shared.clear();
        g_gone.clear();
        g_sharedScene = scene;
    }
    WorldPacket p = {};
    memcpy(p.magic, kWorldMagic, 4);
    p.session = g_mySession;
    p.sceneHash = scene;
    int packets = 0;
    auto flush = [&]() {
        if (!p.count) return;
        NetSend(&p, offsetof(WorldPacket, e) + p.count * sizeof(WorldEntry));
        p.count = 0;
        packets++;
    };
    auto add = [&](const WorldEntry& e) {
        p.e[p.count++] = e;
        if (p.count == kWorldMax) flush();
    };
    for (size_t i = 0; i < g_shared.size();) {
        SharedItem& s = g_shared[i];
        if (!Alive(s.st) || !Alive(s.tr) || IsShopBox(s.st)) {  // destroyed (used up, sold, despawned)
            if (s.handle) il2cpp_gchandle_free(s.handle);
            s.tr = nullptr;
            g_gone.push_back({s.id, now + 2});
            g_shared.erase(g_shared.begin() + i);
            continue;
        }
        i++;
        uint8_t flags = 0;
        if (IsHeldLocally(s.st)) flags |= WF_HELD;
        if (IT.mInStorage && ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(IT.mInStorage))(s.st, IT.mInStorage))
            flags |= WF_STORED;
        Vec3 pos = GetPos(s.tr);
        Quat rot = GetRot(s.tr);
        float dp = (pos.x - s.lastPos.x) * (pos.x - s.lastPos.x) + (pos.y - s.lastPos.y) * (pos.y - s.lastPos.y) +
                   (pos.z - s.lastPos.z) * (pos.z - s.lastPos.z);
        float dq = fabsf(rot.x * s.lastRot.x + rot.y * s.lastRot.y + rot.z * s.lastRot.z + rot.w * s.lastRot.w);
        bool moved = dp > 1e-6f || dq < 0.99999f;
        if (moved || flags != s.lastFlags) s.lastChange = now;
        // at rest: a few times more (one packet may be lost), then once a second
        if (now - s.lastChange > 0.3 && now - s.lastSent < 1.0) continue;
        if (packets >= 4) continue;  // keep it under ~5 KB per tick; the rest goes next tick
        WorldEntry e = {};
        e.id = s.id;
        e.defHash = s.defHash;
        e.objHash = s.objHash ? s.objHash : 1;
        e.flags = flags;
        e.p[0] = pos.x;
        e.p[1] = pos.y;
        e.p[2] = pos.z;
        e.q[0] = Q16(rot.x);
        e.q[1] = Q16(rot.y);
        e.q[2] = Q16(rot.z);
        e.q[3] = Q16(rot.w);
        add(e);
        s.lastPos = pos;
        s.lastRot = rot;
        s.lastSent = now;
        s.lastFlags = flags;
    }
    for (size_t i = 0; i < g_gone.size();) {
        if (now > g_gone[i].until) {
            g_gone.erase(g_gone.begin() + i);
            continue;
        }
        WorldEntry e = {};
        e.id = g_gone[i].id;
        e.flags = WF_GONE;
        add(e);
        i++;
    }
    flush();
}

// Storable.Start runs for every item that appears (Unity calls it, so it can be hooked)
typedef void (*StorableStartFn)(Il2CppObject*, const MethodInfo*);
static StorableStartFn orig_StorableStart = nullptr;
struct NewItem { GcHandle h; double at; bool pooping, early; std::vector<std::pair<double, Pose>> path; };  // path: where it went since, 79
static std::vector<std::pair<double, Pose>>* g_sharePath = nullptr;  // the path of the one being shared now
static std::vector<NewItem> g_newItems;
static double g_itemSceneSince = 0;
static bool NearAtm(Vec3 p);  // levers.inc
static bool TippyRound(Vec3 p, double now);
// Sandbox: what turned up but wasn't free yet is looked at again every half second until it is, for 30 s at most
struct NotYet { GcHandle h; double since; };
static std::vector<NotYet> g_notYet;
static double g_notYetLooked = 0;

// What appears on a tray while that runs is theirs, and shared like a purchase
static std::vector<GcHandle> g_poopers;
static double g_poopersLooked = -1e9, g_lastPoop = -1e9;
static double g_vendoPressedAt = -1e9;  // when you last pressed a vending machine's button (vendo.inc)
static void FindPoopers(double now) {
    if (!IT.pooperType || !H.mFindByType || now - g_poopersLooked < 10.0) return;
    // a scene search, 2 to 4 ms: again only after a press on a vending machine, or every 2 minutes, as for the spawners below
    if (g_poopersLooked > 0 && g_vendoPressedAt < g_poopersLooked - 10.0 && now - g_poopersLooked < 120.0) return;
    g_poopersLooked = now;
    for (GcHandle h : g_poopers) il2cpp_gchandle_free(h);
    g_poopers.clear();
    void* arr = ((void* (*)(Il2CppObject*, int, int, const MethodInfo*))MethodPtr(H.mFindByType))(IT.pooperType, 0, 0, H.mFindByType);
    uint32_t n = arr ? il2cpp_array_length(arr) : 0;
    for (uint32_t i = 0; i < n && i < 16; i++) {
        Il2CppObject* p = (Il2CppObject*)ArrayAt(arr, i);
        if (UAlive(p)) g_poopers.push_back(il2cpp_gchandle_new(p, false));
    }
}
static bool AnyPooping() {
    for (GcHandle h : g_poopers) {
        Il2CppObject* p = il2cpp_gchandle_get_target(h);
        if (UAlive(p) && *(bool*)((char*)p + IT.offPooping)) return true;
    }
    return false;
}
// On a Recyclr's tray (within 1.5 m of the tray's middle)
static bool OnPooperTable(Vec3 at) {
    for (GcHandle h : g_poopers) {
        Il2CppObject* p = il2cpp_gchandle_get_target(h);
        Il2CppObject* r = UAlive(p) ? *(Il2CppObject**)((char*)p + IT.offPooperTable) : nullptr;
        if (!UAlive(r)) continue;
        Vec3 c = GetPos(CallObj0(H.mCompTransform, r));
        float dx = at.x - c.x, dy = at.y - c.y, dz = at.z - c.z;
        if (dx * dx + dy * dy + dz * dz < 1.5f * 1.5f) return true;
    }
    return false;
}
static void NetNoteStorableStart(Il2CppObject* storable);
static bool NetFreeStanding(Il2CppObject* storable);  // shareditems.inc
static bool ThrownOutByCopy(Il2CppObject* storable);   // shareditems.inc
static void DestroyLater(Il2CppObject* o);             // netitems.inc
static bool EnemysThing(Il2CppObject* storable);       // shareditems.inc
static bool NetSharedAlready(Il2CppObject* storable);

// A place that isn't a level, the scoreboard, the Hub or a menu
static bool InSandbox(uint32_t scene) {
    static uint32_t of = 0;
    static bool is = false;
    if (scene != of && NowSec() - g_itemSceneSince > 1.0) {
        of = scene;
        static Il2CppClass *Hub = FindClass("Footlong", "HubManager"), *Menu = FindClass("Footlong", "MainMenuController");
        is = Hub && !FirstObjectOf(Hub) && !(Menu && FirstObjectOf(Menu));
        if (is && !g_here.fac && !Alive(g_here.board)) LOG("a sandbox: everything that turns up here is shared");
    }
    return scene == of && is && !g_here.fac && !Alive(g_here.board);
}
static bool NetIsOurCopy(Il2CppObject* storable);
static bool InStorage(Il2CppObject* storable);
static void NoteFreshRound(Il2CppObject* storable);  // loading.inc
static void hk_StorableStart(Il2CppObject* self, const MethodInfo* mi) {
    orig_StorableStart(self, mi);
    if (IsWeenieThing(self)) return;
    NetNoteStorableStart(self);
    NoteFreshRound(self);  // loading.inc
    if (!IT.ok || g_cfg.mode == Config::OFF || g_itemSceneSince <= 0) return;
    if (IsSpentRound(self)) return;  // casings: fx.inc
    if (ThrownOutByCopy(self)) {  // 67: shareditems.inc
        DestroyLater(CallObj0(H.mCompGameObject, self));
        return;
    }
    if (NetCameOutOfHeldItem(self)) ShareItem(self, "came out of an item you hold");
    else if (NowSec() - g_itemSceneSince > 4.0 && g_newItems.size() < 400) {
        FindPoopers(NowSec());
        bool pooping = AnyPooping();
        if (pooping) g_lastPoop = NowSec();
        g_newItems.push_back({il2cpp_gchandle_new(self, false), NowSec(), pooping, NowSec() - g_itemSceneSince < 15.0});
    }
}

static void ShareSpawned(uint32_t scene) {
    static uint32_t lastScene = 0;
    // your own level, then the friend's: the same scene with other loot, which isn't newly spawned
    uint32_t place = scene * 31u + (uint32_t)g_levelSeedNow;
    static std::vector<Vec3> spawners;
    static double looked = -1e9;
    double now = NowSec();
    if (place != lastScene || g_itemSceneSince <= 0) {
        lastScene = place;
        g_itemSceneSince = now;
        looked = -1e9;
        for (auto& n : g_newItems) il2cpp_gchandle_free(n.h);
        g_newItems.clear();
        for (auto& n : g_notYet) il2cpp_gchandle_free(n.h);
        g_notYet.clear();
        for (GcHandle h : g_poopers) il2cpp_gchandle_free(h);
        g_poopers.clear();
        g_poopersLooked = g_lastPoop = -1e9;
    }
    if (!g_notYet.empty() && now - g_notYetLooked > 0.5) {
        g_notYetLooked = now;
        bool sandbox = NetOn() && InSandbox(scene);
        int many = 0;
        for (size_t i = 0; i < g_notYet.size();) {
            Il2CppObject* st = il2cpp_gchandle_get_target(g_notYet[i].h);
            // gone, a copy of the friend's, put away or shared by now (picked up): no more waiting
            bool over = !sandbox || !UAlive(st) || NetIsOurCopy(st) || InStorage(st) || NetSharedAlready(st) || now - g_notYet[i].since > 30.0;
            bool free = !over && NetFreeStanding(st);
            if (!over && !free) { i++; continue; }
            if (free) {
                if (many >= 3) { i++; continue; }  // saving one takes a moment
                ShareItem(st, "turned up in the sandbox, free now"), many++;
            }
            il2cpp_gchandle_free(g_notYet[i].h);
            g_notYet[i] = g_notYet.back();
            g_notYet.pop_back();
        }
    }
    if (g_newItems.empty()) return;
    // Where each new one goes is written down until it's shared, and your friend's copy goes the same way, a little later
    if (!TEST_SWITCH("SPAWNPATH_OFF")) {
        bool sandbox = NetOn() && InSandbox(scene);
        int looks = 0;  // a place starting up brings hundreds
        for (auto& ni : g_newItems) {
            if ((ni.early && !sandbox) || looks >= 40) continue;
            if (ni.path.size() >= 90 || (!ni.path.empty() && now - ni.path.back().first < 0.03)) continue;
            Il2CppObject* st = il2cpp_gchandle_get_target(ni.h);
            Il2CppObject* v = UAlive(st) ? StorableVrb(st) : nullptr;
            if (UAlive(v)) ni.path.push_back({now, ReadPose(CallObj0(H.mCompTransform, v))}), looks++;
        }
    }
    // 70: a round out of a tippy machine's side is shared right away (it's gone from there, or in a hand, before the wait below is over)
    for (size_t i = 0; NetOn() && i < g_newItems.size() && i < 40;) {
        auto& ni = g_newItems[i];
        Il2CppObject* st = now - ni.at > 0.05 && now - ni.at < 1.0 ? il2cpp_gchandle_get_target(ni.h) : nullptr;
        if (!UAlive(st) || !TippyRound(GetPos(CallObj0(H.mCompTransform, st)), now) || NetIsOurCopy(st) || InStorage(st) || EnemysThing(st)) { i++; continue; }
        if (!NetSharedAlready(st)) ShareItem(st, "came out of a tippy machine");
        il2cpp_gchandle_free(ni.h);
        g_newItems.erase(g_newItems.begin() + i);
    }
    if (g_newItems.empty()) return;
    if (AnyPooping()) g_lastPoop = now;  // the last module: the payout may be over by the time it's looked at
    bool sandbox = NetOn() && InSandbox(scene);
    double wait = sandbox ? 1.0 : 0.4;  // by then it's known what's an enemy's
    // What comes out of a machine right after you pressed its button is nobody else's: shared once it's whole
    static const bool slow = TEST_SWITCH("VENDOFAST_OFF");
    // In the Hub and in a level too, also in the first 15 s there: what turned up in those was never shared until somebody took it
    static const bool hubToo = !TEST_SWITCH("HUBFAST_OFF");
    const bool pressed = !slow && NetOn() && now - g_vendoPressedAt < 6.0;
    int since = 0;
    if (pressed && !sandbox && hubToo)
        for (auto& ni : g_newItems) since += ni.at >= g_vendoPressedAt - 0.1;
    const bool hub = pressed && !sandbox && hubToo && since > 0 && since <= 8;
    const bool fast = pressed && (sandbox || hub);
    const double soon = sandbox ? 0.12 : 0.2;
    const float near = sandbox ? 4.f : 2.f;
    if (now - g_newItems[0].at < (fast && !hub ? 0.12 : hub ? 0.0 : wait)) return;
    // Only looked for when something appeared: a search of the scene, 2 to 4 ms
    if (IT.spawnerType && H.mFindByType && (looked < 0 || (now - looked > 30.0 && (g_vendoPressedAt > looked - 30.0 || now - looked > 120.0)))) {
        TIMED_D("items: looking for spawners");
        looked = now;
        spawners.clear();
        void* arr = ((void* (*)(Il2CppObject*, int, int, const MethodInfo*))MethodPtr(H.mFindByType))(
            IT.spawnerType, 0, 0, H.mFindByType);
        uint32_t n = arr ? il2cpp_array_length(arr) : 0;
        for (uint32_t i = 0; i < n; i++) {
            Il2CppObject* s = (Il2CppObject*)ArrayAt(arr, i);
            if (UAlive(s)) spawners.push_back(GetPos(CallObj0(H.mCompTransform, s)));
        }
    }
    size_t k = 0;
    int many = 0;
    auto atSpawnerNow = [&](Il2CppObject* st, float r = 4.f) {
        Vec3 p = GetPos(CallObj0(H.mCompTransform, st));
        for (const Vec3& s : spawners) {
            float dx = p.x - s.x, dy = p.y - s.y, dz = p.z - s.z;
            if (dx * dx + dy * dy + dz * dz < r * r) return true;
        }
        return false;
    };
    for (size_t i = 0; fast && !TEST_SWITCH("TRAY_OFF") && i < g_newItems.size() && many < 3;) {
        NewItem& ni = g_newItems[i];
        const double age = now - ni.at;
        Il2CppObject* st = ni.at >= g_vendoPressedAt - 0.1 && age >= soon && (age < wait || hub) && (now - g_newItems.back().at >= 0.1 || age >= 0.35) ? il2cpp_gchandle_get_target(ni.h) : nullptr;
        if (!UAlive(st) || NetIsOurCopy(st) || InStorage(st) || EnemysThing(st) || !atSpawnerNow(st, near) || (hub && OutOfShopBox(GetPos(CallObj0(H.mCompTransform, st))))) { i++; continue; }
        if (!NetSharedAlready(st) && ReallyNew(st)) {
            g_sharePath = &ni.path;
            ShareItem(st, sandbox ? "spawned in the sandbox" : "spawned"), many++;
            g_sharePath = nullptr;
            static int logs = 0;
            if (LogMore(logs, 40)) LOG("vendo: what came out is with your friend %.2f s after it appeared (126)", age);
        }
        il2cpp_gchandle_free(ni.h);
        g_newItems.erase(g_newItems.begin() + i);
    }
    if (g_newItems.empty() || now - g_newItems[0].at < wait) return;
    for (; k < g_newItems.size() && now - g_newItems[k].at >= wait && many < 3; k++) {  // saving one takes a moment
        Il2CppObject* st = il2cpp_gchandle_get_target(g_newItems[k].h);
        if (!UAlive(st) || NetIsOurCopy(st) || InStorage(st)) {  // InStorage: came with a storage page or a pod
            il2cpp_gchandle_free(g_newItems[k].h);
            continue;
        }
        if (sandbox) {
            if (atSpawnerNow(st) && !EnemysThing(st) && !TEST_SWITCH("TRAY_OFF")) {
                g_sharePath = &g_newItems[k].path;
                if (!NetSharedAlready(st) && ReallyNew(st)) ShareItem(st, "spawned in the sandbox"), many++;
                g_sharePath = nullptr;
                il2cpp_gchandle_free(g_newItems[k].h);
            } else if (NetFreeStanding(st)) {
                ShareItem(st, "turned up in the sandbox"), many++;
                il2cpp_gchandle_free(g_newItems[k].h);
            } else if (g_notYet.size() < 200) {
                g_notYet.push_back({g_newItems[k].h, now});  // keeps the handle
            } else {
                il2cpp_gchandle_free(g_newItems[k].h);
            }
            continue;
        }
        il2cpp_gchandle_free(g_newItems[k].h);
        if (g_newItems[k].early) continue;
        Vec3 p = GetPos(CallObj0(H.mCompTransform, st));
        bool shared = false;
        g_sharePath = &g_newItems[k].path;  // taken by the first one shared below, if any
        for (const Vec3& s : spawners) {
            float dx = p.x - s.x, dy = p.y - s.y, dz = p.z - s.z;
            if (dx * dx + dy * dy + dz * dz > 4.f * 4.f) continue;
            ShareItem(st, "spawned");
            shared = true;
            break;
        }
        if (!shared && OutOfShopBox(p)) ShareItem(st, "came out of a box you opened"), shared = true;
        if (!shared && NearAtm(p)) ShareItem(st, "came out of an ATM"), shared = true;
        if (!shared && (g_newItems[k].pooping || g_lastPoop >= g_newItems[k].at - 2.0) && OnPooperTable(p))
            ShareItem(st, "came out of the Recyclr");
        g_sharePath = nullptr;
    }
    g_newItems.erase(g_newItems.begin(), g_newItems.begin() + k);
}

// ==== friend's side -- ====

// A look-alike that couldn't be made used to be given up for good
static double g_lookAgainS = 10;  // tests: shorter
struct LookAgain {
    double at = 0;
    int tries = 0;
    void Failed() { at = NowSec() + g_lookAgainS * (1 << (tries < 5 ? tries : 5)), tries++; }
    bool Due() const {
        static const bool off = TEST_SWITCH("LOOKAGAIN_OFF");
        return !off && tries && NowSec() >= at;
    }
};
static void SayLookedAgain(const char* where, Il2CppObject* go, int tries) {
    static int logs = 0;
    if (!go || logs++ >= 20) return;
    char nm[96] = "";
    ObjName(go, nm, sizeof(nm));
    LOG("your friend's %s couldn't be shown at first; now it is (%s, try %d)", nm, where, tries + 1);
}

struct GhostItem {
    uint32_t defHash = 0, objHash = 0;
    GcHandle handle = 0;
    Il2CppObject* go = nullptr;
    Pin tr;
    bool shown = false, init = false;
    Pose local = {};  // smoothed
    LookAgain again;
};
static PerFriend<GhostItem[2]> g_gitemOf;
#define g_gitem g_gitemOf[g_who]
static PerFriend<ItemPacket> g_remoteItemsOf;
#define g_remoteItems g_remoteItemsOf[g_who]
static PerFriend<bool> g_haveRemoteItemsOf;
#define g_haveRemoteItems g_haveRemoteItemsOf[g_who]
static PerFriend<double> g_lastItemRecvOf(-1e9);
#define g_lastItemRecv g_lastItemRecvOf[g_who]

struct DefEntry {
    uint32_t defHash;
    GcHandle handle;
    Il2CppObject* def;
};
static std::vector<DefEntry> g_defs;
static double g_lastDefScan = -1e9;
static std::vector<uint32_t> g_missingLogged;

// All item types the game has loaded, by name
static void ScanItemDefs() {
    g_lastDefScan = NowSec();
    for (auto& d : g_defs) il2cpp_gchandle_free(d.handle);
    g_defs.clear();
    void* arr = ((void* (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mFindAll))(IT.itemDefType, H.mFindAll);
    uint32_t n = arr ? il2cpp_array_length(arr) : 0;
    for (uint32_t i = 0; i < n; i++) {
        Il2CppObject* d = (Il2CppObject*)ArrayAt(arr, i);
        char nm[96];
        ObjName(d, nm, sizeof(nm));
        if (!nm[0]) continue;
        g_defs.push_back({Fnv(nm), il2cpp_gchandle_new(d, false), d});
    }
    LOG("item list: %u item types loaded", (unsigned)g_defs.size());
}

// objHash is only used in the "not loaded" note: an item without a type can't be copied
static Il2CppObject* FindItemDef(uint32_t defHash, uint32_t objHash) {
    if (!defHash) return nullptr;
    for (int pass = 0; pass < 2; pass++) {
        for (auto& d : g_defs)
            if (d.defHash == defHash && Alive(d.def)) return d.def;
        if (pass == 0 && NowSec() - g_lastDefScan > 20.0) ScanItemDefs();
        else break;
    }
    uint32_t key = defHash ^ (objHash * 31u);
    bool logged = false;
    for (uint32_t m : g_missingLogged) logged |= m == key;
    if (!logged && g_missingLogged.size() < 200) {
        g_missingLogged.push_back(key);
        LOG("an item of your friend's (type %08x, object %08x) isn't loaded in your game; not shown", defHash,
            objHash);
    }
    return nullptr;
}

static Il2CppObject* FindItemDefQuiet(uint32_t defHash) {
    if (!defHash) return nullptr;
    if (g_defs.empty() && NowSec() - g_lastDefScan > 20.0) ScanItemDefs();
    for (auto& d : g_defs)
        if (d.defHash == defHash && Alive(d.def)) return d.def;
    return nullptr;
}

static bool g_keepSwing = false;  // 82, grenades.inc: this copy's loose parts go on swinging
static bool KeepComponent(const char* cls) {
    static const char* keep[] = {"Transform", "RectTransform", "MeshFilter", "MeshRenderer", "SkinnedMeshRenderer",
                                 "LODGroup", "DecalProjector", "SpriteRenderer"};
    for (const char* k : keep)
        if (!strcmp(cls, k)) return true;
    return g_keepSwing && !strcmp(cls, "WiggleJoint");
}

static void DestroyObj(Il2CppObject* o) {
    ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mDestroyImmediate))(o, H.mDestroyImmediate);
}

// An item type's model (its prefab GameObject), loaded through the game's content system
struct PrefabEntry {
    Il2CppObject* def;
    GcHandle defHandle, handle;
    Il2CppObject* go;
    GcHandle goHandle = 0;  // kept: what the content handle refers to can change, and go is asked again much later
    LookAgain again;
};
static std::vector<PrefabEntry> g_prefabs;

static Il2CppObject* ItemPrefab(Il2CppObject* def) {
    size_t again = g_prefabs.size();
    for (size_t i = 0; i < g_prefabs.size(); i++)
        if (g_prefabs[i].def == def) {
            if (Alive(g_prefabs[i].go)) return g_prefabs[i].go;
            if (!g_prefabs[i].again.Due()) return nullptr;
            again = i;
            break;
        }
    if (!IT.mRefGetHandle || !IT.mGetPrefab || !Alive(def) || again >= 96) return nullptr;
    PrefabEntry e = {def, il2cpp_gchandle_new(def, false), 0, nullptr};
    if (again < g_prefabs.size()) {  // a second try: in the old one's place
        PrefabEntry& old = g_prefabs[again];
        e.again = old.again;
        for (GcHandle h : {old.defHandle, old.handle, old.goHandle}) if (h) il2cpp_gchandle_free(h);
    }
    // the getter just returns a field (can't throw)
    Il2CppObject* ref = CallObj0(IT.mGetPrefab, def);
    Il2CppObject* h = nullptr;
    if (ref) {
        int line = 1;
        void* args[3] = {il2cpp_string_new("H3Coop"), il2cpp_string_new("h3coop"), &line};
        h = SafeInvoke(IT.mRefGetHandle, ref, args, "loading an item's model");
    }
    if (h) {
        e.handle = il2cpp_gchandle_new(h, false);
        Il2CppClass* hk = il2cpp_object_get_class(h);
        FieldInfo* f = il2cpp_class_get_field_from_name(hk, "<Object>k__BackingField");
        Il2CppObject* o = f ? *(Il2CppObject**)((char*)h + il2cpp_field_get_offset(f)) : nullptr;
        if (UAlive(o)) {
            const char* oc = il2cpp_class_get_name(il2cpp_object_get_class(o));
            e.go = (oc && !strcmp(oc, "GameObject")) ? o : CallObj0(H.mCompGameObject, o);
        }
        if (!UAlive(e.go)) {
            static int logs = 0;
            if (LogMore(logs, 5)) LOG("an item's model came back empty (%s)", hk ? il2cpp_class_get_name(hk) : "?");
            e.go = nullptr;
        }
    }
    if (e.go) e.goHandle = il2cpp_gchandle_new(e.go, false);
    e.again.Failed();  // when it may be tried again, should it be missing then
    if (again < g_prefabs.size()) g_prefabs[again] = e;
    else g_prefabs.push_back(e);  // remembered even when it failed, so it isn't retried every frame
    return e.go;
}

// A look-alike of the item: the prefab copied while switched off, then everything except meshes/renderers removed
static Il2CppObject* MakeVisualCopyOf(Il2CppObject* prefab);
static Il2CppObject* MakeVisualCopy(Il2CppObject* def) {
    Il2CppObject* prefab = ItemPrefab(def);
    if (!UAlive(prefab)) return nullptr;
    return MakeVisualCopyOf(prefab);
}
// Copies are made inside a switched-off holder object: nothing in a copy starts up there, and the original is never touched
static Il2CppObject* g_nursery = nullptr;
static const MethodInfo *g_mInstantiateIn = nullptr, *g_mSetParent = nullptr;
static bool NurseryReady() {
    static bool tried = false;
    if (!tried) {
        tried = true;
        void* it = nullptr;
        while (const MethodInfo* m = il2cpp_class_get_methods(U.Object, &it)) {
            // Instantiate(Object original, Transform parent, bool instantiateInWorldSpace)
            if (strcmp(il2cpp_method_get_name(m), "Instantiate") || il2cpp_method_get_param_count(m) != 3) continue;
            char* t0 = il2cpp_type_get_name(il2cpp_method_get_param(m, 0));
            char* t1 = il2cpp_type_get_name(il2cpp_method_get_param(m, 1));
            char* t2 = il2cpp_type_get_name(il2cpp_method_get_param(m, 2));
            if (t0 && t1 && t2 && !strcmp(t0, "UnityEngine.Object") && !strcmp(t1, "UnityEngine.Transform") &&
                !strcmp(t2, "System.Boolean"))
                g_mInstantiateIn = m;
        }
        g_mSetParent = FindMethodP(U.Transform, "SetParent", 2, 1, "System.Boolean");
        if (g_mInstantiateIn && g_mSetParent && U.mCreatePrimitive) {
            g_nursery = ((Il2CppObject * (*)(int, const MethodInfo*)) MethodPtr(U.mCreatePrimitive))(3, U.mCreatePrimitive);
            if (UAlive(g_nursery)) {
                il2cpp_gchandle_new(g_nursery, false);
                SetActive(g_nursery, false);
                if (U.mDontDestroyOnLoad)
                    ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(U.mDontDestroyOnLoad))(g_nursery, U.mDontDestroyOnLoad);
            } else g_nursery = nullptr;
        }
        LOG("item copies: %s (instantiate %s, set parent %s)",
            g_nursery ? "made in a switched-off holder" : "made by switching the original off briefly",
            g_mInstantiateIn ? "found" : "missing", g_mSetParent ? "found" : "missing");
    }
    return UAlive(g_nursery);
}

static void StripCopy(Il2CppObject* go);
static Il2CppObject* MakeVisualCopyOf(Il2CppObject* prefab) {
    if (NurseryReady()) {
        Il2CppObject* holder = CallObj0(U.mGoGetTransform, g_nursery);
        Il2CppObject* go = ((Il2CppObject * (*)(Il2CppObject*, Il2CppObject*, bool, const MethodInfo*))MethodPtr(
            g_mInstantiateIn))(prefab, holder, false, g_mInstantiateIn);
        if (!UAlive(go)) return nullptr;
        const char* gc = il2cpp_class_get_name(il2cpp_object_get_class(go));
        if (gc && strcmp(gc, "GameObject")) go = CallObj0(H.mCompGameObject, go);
        StripCopy(go);
        SetActive(go, false);  // shown by the caller when it's wanted
        ((void (*)(Il2CppObject*, Il2CppObject*, bool, const MethodInfo*))MethodPtr(g_mSetParent))(
            CallObj0(U.mGoGetTransform, go), nullptr, true, g_mSetParent);
        return go;
    }
    bool wasActive = H.mActiveSelf && ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mActiveSelf))(
                                          prefab, H.mActiveSelf);
    if (wasActive) {
        SetActive(prefab, false);
        static bool warned = false;
        if (!warned && ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mActiveSelf))(prefab, H.mActiveSelf)) {
            warned = true;
            LOG("note: an item prefab couldn't be switched off for copying; its copy briefly starts up");
        }
    }
    Il2CppObject* go =
        ((Il2CppObject * (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mInstantiate))(prefab, H.mInstantiate);
    if (wasActive) SetActive(prefab, true);
    if (!Alive(go)) return nullptr;
    StripCopy(go);
    return go;
}

static void StripCopy(Il2CppObject* go) {
    // Several passes: a component can't go while another one requires it
    int left = 0;
    for (int pass = 0; pass < 4; pass++) {
        void* arr = GetComponentsDeep(go, H.componentType);
        uint32_t n = arr ? il2cpp_array_length(arr) : 0;
        left = 0;
        for (uint32_t i = 0; i < n; i++) {
            Il2CppObject* c = (Il2CppObject*)ArrayAt(arr, i);
            if (!Alive(c)) continue;
            const char* cn = il2cpp_class_get_name(il2cpp_object_get_class(c));
            if (!cn || KeepComponent(cn)) continue;
            DestroyObj(c);
            if (Alive(c)) left++;
        }
        if (!left) break;
    }
    if (left) LOG("item copy: %d parts could not be removed", left);
}

// A look-alike made from the same item lying in YOUR game where your friend picked theirs up
struct TwinRec { uint32_t defHash, objHash; GcHandle h; double until; };
static std::vector<TwinRec> g_recentTwins;
static std::vector<GcHandle> g_hiddenTwins;

static Il2CppObject* TwinVisualCopy(uint32_t defHash, uint32_t objHash, Vec3 near, float maxDist) {
    if (!defHash || !IT.storableType || !H.mFindByType) return nullptr;
    double now = NowSec();
    Il2CppObject* src = nullptr;
    for (auto& t : g_recentTwins)  // just shown in their hand: the same one again (now dropped)
        if (t.defHash == defHash && t.objHash == objHash && t.until > now) {
            Il2CppObject* g = il2cpp_gchandle_get_target(t.h);
            if (UAlive(g)) src = g;
        }
    bool hide = src != nullptr;  // a recent one was hidden already
    if (!src) {
        // the one lying where they took theirs; failing that, any of yours that looks the same
        void* arr = ((void* (*)(Il2CppObject*, int, int, const MethodInfo*))MethodPtr(H.mFindByType))(
            IT.storableType, 0, 0, H.mFindByType);
        uint32_t n = arr ? il2cpp_array_length(arr) : 0;
        float bestNear = maxDist * maxDist, bestAny = 1e30f;
        Il2CppObject *nearSrc = nullptr, *anySrc = nullptr;
        bool heldOk = NurseryReady();  // copying never touches the original then
        for (uint32_t i = 0; i < n && i < 4000; i++) {
            Il2CppObject* st = (Il2CppObject*)ArrayAt(arr, i);
            if (!UAlive(st) || NetIdOfStorable(st) || (!heldOk && IsHeldLocally(st))) continue;
            uint32_t d = 0, o = 0;
            ItemIdentity(st, &d, &o, nullptr, 0);
            if (d != defHash || o != objHash) continue;
            Vec3 p = GetPos(CallObj0(H.mCompTransform, st));
            float dx = p.x - near.x, dy = p.y - near.y, dz = p.z - near.z, d2 = dx * dx + dy * dy + dz * dz;
            if (!IsHeldLocally(st) && d2 < bestNear) {
                bestNear = d2;
                nearSrc = CallObj0(H.mCompGameObject, st);
            }
            if (d2 < bestAny) {
                bestAny = d2;
                anySrc = CallObj0(H.mCompGameObject, st);
            }
        }
        src = nearSrc ? nearSrc : anySrc;
        hide = nearSrc != nullptr;
    }
    if (!UAlive(src)) return nullptr;
    bool wasOn = H.mActiveSelf && ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mActiveSelf))(src, H.mActiveSelf);
    Il2CppObject* copy = MakeVisualCopyOf(src);  // switches src off while copying, then back
    if (wasOn && hide) {
        SetActive(src, false);  // in their game it's not there any more
        g_hiddenTwins.push_back(il2cpp_gchandle_new(src, false));
    }
    bool known = false;
    for (auto& t : g_recentTwins)
        if (t.defHash == defHash && t.objHash == objHash) {
            known = true;
            t.until = now + 6.0;
        }
    if (!known && hide) {
        if (g_recentTwins.size() >= 16) {
            il2cpp_gchandle_free(g_recentTwins[0].h);
            g_recentTwins.erase(g_recentTwins.begin());
        }
        g_recentTwins.push_back({defHash, objHash, il2cpp_gchandle_new(src, false), now + 6.0});
    }
    static int logs = 0;
    if (LogMore(logs, 20)) {
        char nm[64];
        ObjName(src, nm, sizeof(nm));
        LOG(hide ? "look-alike of your friend's %s made from yours (yours is hidden: they took it)"
                 : "look-alike of your friend's %s made from one of yours that looks the same", nm);
    }
    return copy;
}

// Friend gone: everything hidden for them comes back
static void UnhideTwins() {
    for (GcHandle h : g_hiddenTwins) {
        Il2CppObject* g = il2cpp_gchandle_get_target(h);
        if (UAlive(g)) SetActive(g, true);
        il2cpp_gchandle_free(h);
    }
    if (!g_hiddenTwins.empty()) LOG("friend gone: %d hidden items of yours are back", (int)g_hiddenTwins.size());
    g_hiddenTwins.clear();
}

static void DropGhostItem(GhostItem& gi) {
    if (Alive(gi.go)) DestroyObj(gi.go);
    if (gi.handle) il2cpp_gchandle_free(gi.handle);
    gi.tr = nullptr;
    gi = GhostItem();
}

static void OnItemPacket(const char* buf, size_t n) {
    if (n != sizeof(ItemPacket)) {
        static bool warned = false;
        if (!warned) {
            warned = true;
            LOG("ignoring item packets from a different H3Coop version (%d bytes); update both sides", (int)n);
        }
        return;
    }
    ItemPacket p;
    memcpy(&p, buf, sizeof(p));
    for (auto& s : p.slot) {
        Pose l = {s.lp[0], s.lp[1], s.lp[2], s.lq[0], s.lq[1], s.lq[2], s.lq[3]};
        if (!s.objHash) continue;
        if (!SanePose(&l)) return;
        s.lq[0] = l.qx, s.lq[1] = l.qy, s.lq[2] = l.qz, s.lq[3] = l.qw;
    }
    if (g_haveRemoteItems) {
        int32_t d = (int32_t)(p.seq - g_remoteItems.seq);
        if (d <= 0) {
            if (d > -1000 && NowSec() - g_lastItemRecv < 2.0) return;  // stale
        }
    }
    g_remoteItems = p;
    g_haveRemoteItems = true;
    g_lastItemRecv = NowSec();
}

static const char* DefName(Il2CppObject* def, char* buf, size_t cap) {
    ObjName(def, buf, cap);
    return buf[0] ? buf : "?";
}

static void UpdateGhostItems(bool ghostVisible, uint32_t scene, float dt) {
    if (!IT.ok || !g_cfg.showItems) return;
    bool fresh = g_haveRemoteItems && NowSec() - g_lastItemRecv < 3.0 && g_remoteItems.sceneHash == scene;
    bool visible = ghostVisible && fresh;
    if (!visible) {  // keep the copies, just hide them until the ghost is back
        for (auto& gi : g_gitem)
            if (Alive(gi.go) && gi.shown) {
                SetActive(gi.go, false);
                gi.shown = false;
                gi.init = false;
            }
        return;
    }
    for (int h = 0; h < 2; h++) {
        ItemSlot want = g_remoteItems.slot[h];
        if (want.netId && NetOn()) want.defHash = want.objHash = 0;  // a shared item: its own copy follows the hand
        GhostItem& gi = g_gitem[h];
        if (gi.go && !Alive(gi.go)) {  // gone with the scene
            if (gi.handle) il2cpp_gchandle_free(gi.handle);
            gi.tr = nullptr;
            gi = GhostItem();
        }
        bool same = gi.defHash == want.defHash && gi.objHash == want.objHash;
        if (!same) {
            // moved to the other hand? keep the copy instead of making a new one
            GhostItem& other = g_gitem[1 - h];
            ItemSlot wantOther = g_remoteItems.slot[1 - h];
            if (wantOther.netId && NetOn()) wantOther.defHash = wantOther.objHash = 0;
            if (want.objHash && Alive(other.go) && other.defHash == want.defHash && other.objHash == want.objHash &&
                !(wantOther.defHash == other.defHash && wantOther.objHash == other.objHash)) {
                if (gi.go) DropGhostItem(gi);
                gi = other;
                other = GhostItem();
                gi.init = false;
            } else {
                if (gi.go || gi.objHash) DropGhostItem(gi);
                gi.defHash = want.defHash;
                gi.objHash = want.objHash;
                if (want.objHash) {
                    const Pose& hp = g_smooth[1 + h];
                    Il2CppObject* twinCopy = TwinVisualCopy(want.defHash, want.objHash, {hp.px, hp.py, hp.pz}, 0.6f);
                    Il2CppObject* def = twinCopy ? nullptr : FindItemDef(want.defHash, want.objHash);
                    if (twinCopy || def) {
                        gi.go = twinCopy ? twinCopy : MakeVisualCopy(def);
                        if (gi.go) {
                            gi.handle = il2cpp_gchandle_new(gi.go, false);
                            gi.tr = CallObj0(U.mGoGetTransform, gi.go);
                            char nm[96] = "";
                            if (def) DefName(def, nm, sizeof(nm));
                            else ObjName(gi.go, nm, sizeof(nm));
                            LOG("your friend is holding %s", nm);
                        }
                    }
                    if (!gi.go) gi.again.Failed();
                }
            }
        } else if (!gi.go && want.objHash && gi.again.Due()) {
            Il2CppObject* def = FindItemDef(want.defHash, want.objHash);
            gi.go = def ? MakeVisualCopy(def) : nullptr;
            if (gi.go) {
                gi.handle = il2cpp_gchandle_new(gi.go, false);
                gi.tr = CallObj0(U.mGoGetTransform, gi.go);
                SayLookedAgain("in their hand", gi.go, gi.again.tries);
            } else {
                gi.again.Failed();
            }
        }
        if (!Alive(gi.go)) continue;
        if (!gi.shown) {
            SetActive(gi.go, true);
            gi.shown = true;
        }
        Pose target = {want.lp[0], want.lp[1], want.lp[2], want.lq[0], want.lq[1], want.lq[2], want.lq[3]};
        float t = 1.0f - expf(-dt * 20.0f);
        gi.local = gi.init ? Lerp(gi.local, target, t) : target;
        gi.init = true;
        const Pose& hp = g_smooth[1 + h];
        Quat hq = {hp.qx, hp.qy, hp.qz, hp.qw};
        Vec3 off = QRot(hq, {gi.local.px, gi.local.py, gi.local.pz});
        Quat q = QMul(hq, {gi.local.qx, gi.local.qy, gi.local.qz, gi.local.qw});
        SetPosRot(gi.tr, {hp.px + off.x, hp.py + off.y, hp.pz + off.z}, q);
    }
}

// ==== the friend's gloves on the ghost ====

static PerFriend<uint32_t[2]> g_loggedGloveOf;
#define g_loggedGlove g_loggedGloveOf[g_who]
static PerFriend<Pin> g_glovesOnOf;
#define g_glovesOn g_glovesOnOf[g_who]               // the ghost the gloves below were put on
static PerFriend<uint32_t[2]> g_glovePutOf;
#define g_glovePut g_glovePutOf[g_who]  // what was put on each of its hands (the game can't tell us)

// The ghost's animators are stopped, so nobody says anything, all of it stays zero, and the whole hand crumpled into the wrist
static PerFriend<Pin> g_springsOnOf;                  // the ghost they were looked for on
static PerFriend<int> g_springGlovesOf;               // how many it wears
static PerFriend<double> g_handLookOf;                // when to see how the hands turned out

static void StopGloveSprings() {
    g_springGlovesOf[g_who] = 0, g_handLookOf[g_who] = NowSec() + 1;
    if (!IT.springGloveType || !H.mBehaviourEnabled) return;
    void* arr = GetComponentsDeep(g_dog.go, IT.springGloveType);
    const bool off = TEST_SWITCH("JELLYHAND_OFF");
    int n = 0;
    for (uint32_t i = 0, all = arr ? il2cpp_array_length(arr) : 0; i < all; i++) {
        Il2CppObject* c = (Il2CppObject*)ArrayAt(arr, i);
        if (!UAlive(c)) continue;
        if (!off) ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(H.mBehaviourEnabled))(c, false, H.mBehaviourEnabled);
        n++;
    }
    g_springGlovesOf[g_who] = n;
}

// Once, a second after a change: from the wrist to the middle finger's knuckle it's 96 mm, however the fingers are bent
static void LookAtGhostHands() {
    double& at = g_handLookOf[g_who];
    if (at == 0 || NowSec() < at) return;
    at = 0;
    for (int h = 0; h < 2; h++) {
        if (!g_dog.bones[h] || g_dog.boneCount[h] < 13) continue;
        Il2CppObject *wrist = (Il2CppObject*)ArrayAt(g_dog.bones[h], 1), *knuckle = (Il2CppObject*)ArrayAt(g_dog.bones[h], 12);
        if (!UAlive(wrist) || !UAlive(knuckle)) continue;
        const Pose a = ReadPose(wrist), b = ReadPose(knuckle);
        const float x = b.px - a.px, y = b.py - a.py, z = b.pz - a.pz, mm = sqrtf(x * x + y * y + z * z) * 1000;
        if (mm < 50) LOG("your friend's %s hand is crumpled: %.0f mm from the wrist to the knuckles (54)", h ? "right" : "left", mm);
        else if (g_springGlovesOf[g_who]) LOG("your friend's %s hand in gloves with springs has its shape: %.0f mm from the wrist to the knuckles (54)", h ? "right" : "left", mm);
    }
}

// When the friend's gloves change, or the ghost is new: put them on
static void UpdateGhostGloves() {
    if (Alive(g_dog.go) && g_springsOnOf[g_who] != g_dog.go) g_springsOnOf[g_who] = g_dog.go, StopGloveSprings();  // it may be a copy of you in jelly gloves
    if (!IT.gloveOk || !g_haveRemoteItems || !Alive(g_dog.go) || !g_dog.visible || !H.handAnimType) return;
    double now = NowSec();
    PER_FRIEND_N(double, 2, retry);
    if (g_glovesOn != g_dog.go) {  // a new ghost starts in the default ones
        g_glovesOn = g_dog.go;
        g_glovePut[0] = g_glovePut[1] = 0;
        retry[0] = retry[1] = 0;
    }
    LookAtGhostHands();
    bool changed = false;
    for (int h = 0; h < 2; h++) {
        uint32_t want = g_remoteItems.wear[6 + h];
        if (!want || want == g_glovePut[h] || now < retry[h]) continue;
        Il2CppObject* def = nullptr;  // none: the default ones
        char nm[96] = "default";
        if (want != kPlainGloves) {
            if (Il2CppObject* item = FindItemDef(want, 0)) {
                ObjName(item, nm, sizeof(nm));
                void* a[1] = {IT.gloveDefType};
                def = SafeInvoke(IT.mGetProperty, item, a, "reading gloves");
            }
        }
        if (!def && want != kPlainGloves) {
            if (g_loggedGlove[h] != want) {
                g_loggedGlove[h] = want;
                LOG("your friend's %s glove (%08x) isn't loaded in your game", h ? "right" : "left", want);
            }
            retry[h] = now + 15.0;  // looking through everything loaded isn't free
            continue;
        }
        void* sw = GetComponentsDeep(g_dog.go, H.gloveSwitcherType);
        Il2CppObject* gs = sw && il2cpp_array_length(sw) ? (Il2CppObject*)ArrayAt(sw, 0) : nullptr;
        if (!Alive(gs)) return;
        void* a[2] = {def, &h};  // it complains loudly about gloves it can't use
        SafeInvoke(IT.mSetGlovePerHand, gs, a, "putting gloves on the ghost");
        g_glovePut[h] = want;
        retry[h] = 0;
        if (g_loggedGlove[h] != want) {
            g_loggedGlove[h] = want;
            LOG("ghost's %s glove: %s", h ? "right" : "left", nm);
        }
        changed = true;
    }
    if (changed) StopGloveSprings(), RefreshGhostGloves(g_dog.go);
}

// ==== the friend's world items ====

struct RemoteItem {
    uint32_t id = 0, defHash = 0, objHash = 0;
    uint8_t flags = 0;
    Pose target = {}, cur = {};
    double lastSeen = 0;
    bool built = false, failed = false, shown = false, init = false;
    LookAgain again;
    GcHandle handle = 0;
    Il2CppObject* go = nullptr;
    Pin tr;
};
static PerFriend<std::vector<RemoteItem>> g_ritemsOf;
#define g_ritems g_ritemsOf[g_who]
static PerFriend<uint32_t> g_ritemSessionOf;
#define g_ritemSession g_ritemSessionOf[g_who]
static PerFriend<uint32_t> g_ritemSceneOf;
#define g_ritemScene g_ritemSceneOf[g_who]

static void DropRemoteItem(RemoteItem& r) {
    if (Alive(r.go)) DestroyObj(r.go);
    if (r.handle) il2cpp_gchandle_free(r.handle);
    r.go = r.tr = nullptr;
    r.handle = 0;
}

static void ClearRemoteItems() {
    for (auto& r : g_ritems) DropRemoteItem(r);
    g_ritems.clear();
}

static void OnWorldPacket(const char* buf, size_t n) {
    if (n < offsetof(WorldPacket, e)) return;
    WorldPacket p;
    memcpy(&p, buf, n < sizeof(p) ? n : sizeof(p));
    if (p.count > kWorldMax || offsetof(WorldPacket, e) + p.count * sizeof(WorldEntry) > n) return;
    if (p.session != g_ritemSession || p.sceneHash != g_ritemScene) {
        ClearRemoteItems();  // friend restarted, or is somewhere else now
        g_ritemSession = p.session;
        g_ritemScene = p.sceneHash;
    }
    double now = NowSec();
    for (int i = 0; i < p.count; i++) {
        const WorldEntry& e = p.e[i];
        if (!SaneF(e.p[0]) || !SaneF(e.p[1]) || !SaneF(e.p[2])) continue;
        RemoteItem* r = nullptr;
        for (auto& x : g_ritems)
            if (x.id == e.id) r = &x;
        if (e.flags & WF_GONE) {
            if (r) {
                DropRemoteItem(*r);
                r->id = 0;  // removed below
            }
            continue;
        }
        if (!r) {
            if (g_ritems.size() >= 300) continue;
            g_ritems.push_back(RemoteItem());
            r = &g_ritems.back();
            r->id = e.id;
            r->defHash = e.defHash;
            r->objHash = e.objHash;
        }
        r->flags = e.flags;
        Quat q = {FromQ16(e.q[0]), FromQ16(e.q[1]), FromQ16(e.q[2]), FromQ16(e.q[3])};
        float len = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
        if (len > 0.5f) q = {q.x / len, q.y / len, q.z / len, q.w / len};
        else q = {0, 0, 0, 1};
        r->target = {e.p[0], e.p[1], e.p[2], q.x, q.y, q.z, q.w};
        r->lastSeen = now;
    }
    for (size_t i = 0; i < g_ritems.size();)
        if (!g_ritems[i].id) g_ritems.erase(g_ritems.begin() + i);
        else i++;
}

static void UpdateRemoteItems(uint32_t scene, float dt) {
    if (!IT.ok || !g_cfg.showItems) return;
    double now = NowSec();
    if (!g_hiddenTwins.empty() && now - g_lastItemRecv > 10.0) UnhideTwins();
    bool here = g_ritemScene == scene;
    int builds = 0;
    for (size_t i = 0; i < g_ritems.size();) {
        RemoteItem& r = g_ritems[i];
        if (now - r.lastSeen > 6.0) {  // friend stopped sending it (left, or lost)
            DropRemoteItem(r);
            g_ritems.erase(g_ritems.begin() + i);
            continue;
        }
        i++;
        if (r.go && !Alive(r.go)) {  // gone with our scene
            r.go = r.tr = nullptr;
            if (r.handle) il2cpp_gchandle_free(r.handle);
            r.handle = 0;
            r.built = false;
            r.shown = false;
        }
        bool show = here && !(r.flags & (WF_HELD | WF_STORED));
        bool retry = show && r.failed && r.again.Due();
        if (((show && !r.built && !r.failed) || retry) && builds < 1) {  // one new copy a frame: each may search the whole scene
            builds++;
            r.built = true;
            if (!retry) r.go = TwinVisualCopy(r.defHash, r.objHash, {r.target.px, r.target.py, r.target.pz}, 0.6f);
            Il2CppObject* def = r.go ? nullptr : FindItemDef(r.defHash, r.objHash);
            if (r.go || def) {
                if (!r.go) r.go = MakeVisualCopy(def);
                if (r.go) {
                    r.handle = il2cpp_gchandle_new(r.go, false);
                    r.tr = CallObj0(U.mGoGetTransform, r.go);
                    r.init = false;
                }
            }
            if (retry) SayLookedAgain("lying there", r.go, r.again.tries);
            r.failed = !r.go;
            if (!r.go) r.again.Failed();
        }
        if (!Alive(r.go)) continue;
        if (show != r.shown) {
            SetActive(r.go, show);
            r.shown = show;
            if (!show) r.init = false;
        }
        if (!show) continue;
        float dx = r.target.px - r.cur.px, dy = r.target.py - r.cur.py, dz = r.target.pz - r.cur.pz;
        if (!r.init || dx * dx + dy * dy + dz * dz > 4.f) r.cur = r.target;  // first time, or jumped 2 m
        else r.cur = Lerp(r.cur, r.target, 1.0f - expf(-dt * 15.0f));
        r.init = true;
        SetPosRot(r.tr, {r.cur.px, r.cur.py, r.cur.pz}, {r.cur.qx, r.cur.qy, r.cur.qz, r.cur.qw});
    }
}

// ==== per frame -- ====

static double g_lastItemStatus = 0;

static void ItemsFrame(Il2CppObject* player, uint32_t scene, int shown, float dt) {  // shown: their bodies; -1: asked for each
    if (!IT.tried) ResolveItems();
    if (!IT.ok || g_cfg.mode == Config::OFF) return;
    g_myScene = scene;
    ResolveNetOnce();
    // grabs first: what you take from the friend is yours before it's sent anywhere
    PollGrabs(player);
    ReadHeld(player);
    ShareSpawned(scene);
    SendItems(player, scene);
    {   // alone, the shared items only need a look now and then
        static double last = -1e9;
        static float since = 0;
        since += dt;
        if (PeerLive() || NowSec() - last > 0.1) {
            last = NowSec();
            NetFrame(player, scene, since > 0.25f ? 0.25f : since);
            since = 0;
        }
    }
    SendWorld(scene);
    EachFriend([&] {
        UpdateGhostItems(shown < 0 ? BodyShown() : shown, scene, dt);
        UpdateGhostGloves();
        DressGhost();
        UpdateRemoteItems(scene, dt);
    });
    double now = NowSec();
    if (now - g_lastItemStatus > 15) {
        g_lastItemStatus = now;
        int shown = 0;
        for (auto& r : g_ritems) shown += r.shown;
        LOG("items: holding [%s] [%s]; sharing %d; friend's items here %d (%d shown); friend holding %s %s",
            g_held[0].storable ? (g_held[0].name[0] ? g_held[0].name : "?") : "-",
            g_held[1].storable ? (g_held[1].name[0] ? g_held[1].name : "?") : "-", (int)g_shared.size(),
            (int)g_ritems.size(), shown,
            g_remoteItems.slot[0].objHash ? (NetHasRealCopy(g_remoteItems.slot[0].netId) ? "L:real" : Alive(g_gitem[0].go) ? "L:shown" : "L:missing") : "L:-",
            g_remoteItems.slot[1].objHash ? (NetHasRealCopy(g_remoteItems.slot[1].netId) ? "R:real" : Alive(g_gitem[1].go) ? "R:shown" : "R:missing") : "R:-");
    }
}

static void InstallItemHooks() {
    InstallNetHooks();
    Il2CppClass* Storable = FindClass("Footlong", "Storable");
    const MethodInfo* m = Storable ? FindMethod(Storable, "Start", 0) : nullptr;
    if (!m || !MethodPtr(m)) {
        LOG("Storable.Start not found: spawned items are shared when you pick them up");
        return;
    }
    SwapMethodPtr(m, (void*)hk_StorableStart, (void**)&orig_StorableStart);
    LOG("hooked Footlong.Storable.Start (pointer swap)");
}
