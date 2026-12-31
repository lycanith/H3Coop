// ==== clothes ====
// Everything the friend wears, on their ghost: hats, masks, vests, belts, backpacks, ear protection and outfits

enum { WEAR_SLOTS = 9 };
static const char* const kWearFields[WEAR_SLOTS] = {"head", "face", "chest", "belt", "backpack",
                                                    "ears", "gloveLeft", "gloveRight", "outfit"};
static int WearIndex(int slot) { return slot == 7 ? 8 : slot; }

struct AvatarApi {
    bool tried = false, readOk = false, dressOk = false;
    size_t offSlots = 0, offSlot[WEAR_SLOTS] = {}, offStorable = 0, offWornInst = 0;
    Il2CppObject *wearDefType = nullptr, *sosigWearType = nullptr, *skinnerType = nullptr, *skeletonType = nullptr,
                 *occludableType = nullptr;
    const MethodInfo *mGetProperty = nullptr, *mProxy = nullptr, *mAddRef = nullptr;
    size_t offSosigPrefab = 0, offSkinners = 0, offHard = 0, offAttach = 0, offLink = 0, offSkeleton = 0,
           offOccRenderer = 0, offOccSlot = 0;
} AV;

static void ResolveAvatar() {
    AV.tried = true;
    Il2CppClass* P = FindClass("Footlong", "Player");
    Il2CppClass* Slots = FieldClass(P, "wearableSlots");
    Il2CppClass* Slot = FindClass("Footlong", "WearableSlot");
    if (Slots && Slot) {
        AV.offSlots = FieldOff(P, "wearableSlots");
        AV.readOk = AV.offSlots != 0;
        for (int i = 0; i < WEAR_SLOTS; i++) {
            AV.offSlot[i] = FieldOff(Slots, kWearFields[i]);
            AV.readOk &= AV.offSlot[i] != 0;
        }
        size_t in = FieldOff(FieldClass(Slot, "storage"), "storable");  // a struct's field: counted with a header
        size_t at = FieldOff(Slot, "storage");
        if (in && at) AV.offStorable = at + in - 0x10;
        AV.offWornInst = FieldOff(Slot, "wearingPrefabInst");
        AV.readOk &= AV.offStorable != 0;
    }
    Il2CppClass* WDef = FindClass("Footlong.Content", "ItemWearableDef");
    Il2CppClass* IDef = FindClass("Footlong.Content", "ItemDef");
    Il2CppClass* SW = FindClass("Footlong", "SosigWearable");
    Il2CppClass* Skin = FindClass("Footlong", "SosigSkinner");
    Il2CppClass* Skel = FindClass("Footlong", "SosigSkeleton");
    Il2CppClass* Proxy = FindClass("Footlong", "ProxyRendererCreator");
    Il2CppClass* Occ = FindClass("Footlong", "PlayerWearableOccludable");
    if (WDef && IDef && SW && Skin && Skel && Proxy) {
        AV.wearDefType = TypeObj(WDef);
        AV.sosigWearType = TypeObj(SW);
        AV.skinnerType = TypeObj(Skin);
        AV.skeletonType = TypeObj(Skel);
        AV.mGetProperty = FindMethodP(IDef, "GetProperty", 1, 0, "System.Type");
        AV.mProxy = FindMethod(Proxy, "Create", 4);
        AV.offSosigPrefab = FieldOff(WDef, "sosigWornPrefab");
        AV.offSkinners = FieldOff(SW, "skinners");
        AV.offHard = FieldOff(SW, "hardAttaches");
        if (Il2CppClass* HA = ElementClass(FieldClass(SW, "hardAttaches"))) {
            AV.offAttach = FieldOff(HA, "attachObject");
            AV.offLink = FieldOff(HA, "link");
        }
        AV.offSkeleton = FieldOff(Skin, "skeleton");
        AV.dressOk = AV.wearDefType && AV.sosigWearType && AV.skinnerType && AV.skeletonType && AV.mGetProperty &&
                     AV.mProxy && AV.offSosigPrefab && AV.offSkinners && AV.offHard && AV.offAttach && AV.offLink &&
                     AV.offSkeleton && IT.mRefGetHandle;
    }
    if (Occ) {
        AV.occludableType = TypeObj(Occ);
        AV.offOccRenderer = FieldOff(Occ, "renderer");
        AV.offOccSlot = FieldOff(Occ, "occludingSlot");
    }
    if (Il2CppClass* SFR = FindClass("Footlong", "SpawnedFromReference")) AV.mAddRef = FindMethod(SFR, "Add", 2);
    LOG("clothes: yours %s, your friend's %s", AV.readOk ? "shared" : "can't be read", AV.dressOk ? "shown" : "can't be shown");
}

// ==== yours ====

static Il2CppObject* SlotOf(Il2CppObject* player, int i) {
    if (!AV.tried) ResolveAvatar();
    if (!AV.readOk || !UAlive(player)) return nullptr;
    Il2CppObject* slots = *(Il2CppObject**)((char*)player + AV.offSlots);
    Il2CppObject* s = slots ? *(Il2CppObject**)((char*)slots + AV.offSlot[i]) : nullptr;
    return UAlive(s) ? s : nullptr;
}

static void WornHashes(Il2CppObject* player, uint32_t out[9]) {
    static uint32_t have[WEAR_SLOTS];
    static double last = -1e9;
    double now = NowSec();
    if (now - last > 0.25) {
        last = now;
        for (int i = 0; i < WEAR_SLOTS; i++) {
            uint32_t h = 0;
            char nm[96] = "nothing";
            if (Il2CppObject* s = SlotOf(player, i)) {
                Il2CppObject* st = *(Il2CppObject**)((char*)s + AV.offStorable);
                Il2CppObject* def = UAlive(st) ? StorableItemDef(st) : nullptr;
                if (UAlive(def)) h = ObjNameHash(def, nm, sizeof(nm));
            }
            if (h != have[i]) LOG("you now wear (%s): %s", kWearFields[i], nm);
            have[i] = h;
        }
    }
    memcpy(out, have, sizeof(have));
}

// The gloves on each hand, from your two glove slots, the way the game puts them on
static void GlovesFromSlots(uint32_t wear[9]) {
    if (!AV.readOk) {
        wear[6] = wear[7] = 0;
        return;
    }
    uint32_t l = wear[6], r = wear[7];
    if (!l && !r) l = r = kPlainGloves;
    else if (!l) l = r;
    else if (!r) r = l;
    wear[6] = l, wear[7] = r;
}

// The objects you wear, whose pockets may hold things
static void WornObjects(Il2CppObject* player, std::vector<Il2CppObject*>& out) {
    for (int i = 0; i < WEAR_SLOTS; i++) {
        Il2CppObject* s = SlotOf(player, i);
        if (!s) continue;
        Il2CppObject* st = *(Il2CppObject**)((char*)s + AV.offStorable);
        if (UAlive(st)) out.push_back(CallObj0(H.mCompGameObject, st));
        Il2CppObject* inst = AV.offWornInst ? *(Il2CppObject**)((char*)s + AV.offWornInst) : nullptr;
        if (UAlive(inst)) out.push_back(inst);
    }
}

// ==== theirs, on the ghost ====

// The mirror body the ghost is copied from wears your clothes: take them off the copy
static void UndressCopy(Il2CppObject* copyGo, Il2CppObject* srcGo, Il2CppObject* srcPmb) {
    Il2CppClass* k = il2cpp_object_get_class(srcPmb);
    size_t offWR = FieldOff(k, "wearableRenderers"), offDR = FieldOff(k, "damageRenderer");
    void* wr = offWR ? *(void**)((char*)srcPmb + offWR) : nullptr;
    void *st = GetComponentsDeep(srcGo, H.transformType), *ct = GetComponentsDeep(copyGo, H.transformType);
    uint32_t n = st ? il2cpp_array_length(st) : 0;
    std::vector<Il2CppObject*> off;
    if (wr && n && ct && il2cpp_array_length(ct) == n) {
        for (uint32_t i = 0; i < il2cpp_array_length(wr); i++) {
            Il2CppObject* w = (Il2CppObject*)ArrayAt(wr, i);
            size_t offG = w ? FieldOff(il2cpp_object_get_class(w), "gameObjects") : 0;
            char* list = offG ? *(char**)((char*)w + offG) : nullptr;
            void* items = list ? *(void**)(list + 0x10) : nullptr;
            int cnt = list ? *(int*)(list + 0x18) : 0;
            for (int j = 0; items && j < cnt && j < (int)il2cpp_array_length(items); j++) {
                Il2CppObject* g = (Il2CppObject*)ArrayAt(items, j);
                Il2CppObject* t = UAlive(g) ? CallObj0(U.mGoGetTransform, g) : nullptr;
                for (uint32_t q = 0; t && q < n; q++)  // the same place in the copy
                    if (ArrayAt(st, q) == t) off.push_back(CallObj0(H.mCompGameObject, (Il2CppObject*)ArrayAt(ct, q)));
            }
        }
    }
    int gone = 0;
    for (Il2CppObject* g : off)
        if (Alive(g)) DestroyObj(g), gone++;
    // its damage effect must not look for them
    Il2CppObject* pmb = GetComponent(copyGo, H.pmbType);
    Il2CppObject* dr = Alive(pmb) && offDR ? *(Il2CppObject**)((char*)pmb + offDR) : nullptr;
    size_t offX = Alive(dr) ? FieldOff(il2cpp_object_get_class(dr), "extraDamageRenderers") : 0;
    char* list = offX ? *(char**)((char*)dr + offX) : nullptr;
    if (list) {
        const MethodInfo* clear = FindMethod(il2cpp_object_get_class((Il2CppObject*)list), "Clear", 0);
        if (clear) SafeInvoke(clear, list, nullptr, "undressing the ghost");
    }
    LOG("took %d pieces of your own clothes off the ghost", gone);
}

struct Worn { uint32_t hash; std::vector<GcHandle> parts; double retry; };
static PerFriend<Worn[WEAR_SLOTS]> g_wornOf;
#define g_worn g_wornOf[g_who]
static PerFriend<Pin> g_wornOnOf;
#define g_wornOn g_wornOnOf[g_who]

static void TakeOff(Worn& w, bool destroy) {
    for (GcHandle h : w.parts) {
        Il2CppObject* o = il2cpp_gchandle_get_target(h);
        if (destroy && Alive(o)) DestroyObj(o);
        il2cpp_gchandle_free(h);
    }
    w.parts.clear();
    w.hash = 0;
    w.retry = 0;
}

static void HangOn(Il2CppObject* go, Il2CppObject* parent, int layer) {
    Il2CppObject* t = CallObj0(U.mGoGetTransform, go);
    ((void (*)(Il2CppObject*, Il2CppObject*, bool, const MethodInfo*))MethodPtr(g_mSetParent))(t, parent, false, g_mSetParent);
    ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mSetLocalPos))(t, {0, 0, 0}, H.mSetLocalPos);
    ((void (*)(Il2CppObject*, Quat, const MethodInfo*))MethodPtr(H.mSetLocalRot))(t, {0, 0, 0, 1}, H.mSetLocalRot);
    if (!H.mSetLayer || layer < 0) return;
    void* arr = GetComponentsDeep(go, H.transformType);
    for (uint32_t i = 0; arr && i < il2cpp_array_length(arr); i++) {
        Il2CppObject* g = CallObj0(H.mCompGameObject, (Il2CppObject*)ArrayAt(arr, i));
        if (Alive(g)) ((void (*)(Il2CppObject*, int, const MethodInfo*))MethodPtr(H.mSetLayer))(g, layer, H.mSetLayer);
    }
}

// Loads content and returns {its GameObject, the handle that keeps it loaded}
static Il2CppObject* LoadContent(Il2CppObject* ref, Il2CppObject** handle) {
    *handle = nullptr;
    size_t offGuid = ref ? FieldOff(il2cpp_object_get_class(ref), "_assetGuid") : 0;
    if (!offGuid || ManagedToUtf8(*(Il2CppString**)((char*)ref + offGuid)).empty()) return nullptr;  // refers to nothing
    int line = 3;
    void* a[3] = {il2cpp_string_new("H3Coop"), il2cpp_string_new("clothes"), &line};
    Il2CppObject* h = SafeInvoke(IT.mRefGetHandle, ref, a, "loading clothes");
    FieldInfo* f = h ? il2cpp_class_get_field_from_name(il2cpp_object_get_class(h), "<Object>k__BackingField") : nullptr;
    Il2CppObject* o = f ? *(Il2CppObject**)((char*)h + il2cpp_field_get_offset(f)) : nullptr;
    if (!UAlive(o)) return nullptr;
    const char* oc = il2cpp_class_get_name(il2cpp_object_get_class(o));
    *handle = h;
    return oc && !strcmp(oc, "GameObject") ? o : CallObj0(H.mCompGameObject, o);
}

// ...on any body with a Sosig's skeleton (corpse.inc). bones: lowest first; one that's missing gets no hard pieces
static bool PutOnBody(Worn& w, int slot, uint32_t hash, Il2CppObject* skeleton, int layer, Il2CppObject* root, Il2CppObject* const bones[4]) {
    char nm[96] = "";
    Il2CppObject* def = FindItemDef(hash, 0);
    if (!def) return false;  // maybe not loaded yet
    ObjName(def, nm, sizeof(nm));
    void* a[1] = {AV.wearDefType};
    Il2CppObject* wd = SafeInvoke(AV.mGetProperty, def, a, "reading clothes");
    Il2CppObject *handle = nullptr, *prefab = nullptr;
    if (UAlive(wd)) prefab = LoadContent(*(Il2CppObject**)((char*)wd + AV.offSosigPrefab), &handle);
    // without a form of its own for bodies: the item itself, as the game does
    if (!UAlive(prefab) && UAlive(wd)) prefab = ItemPrefab(def), handle = nullptr;
    Il2CppObject* sw = UAlive(prefab) ? GetComponent(prefab, AV.sosigWearType) : nullptr;
    if (!UAlive(sw)) {
        LOG("your friend's %s '%s' has nothing to show on a body", kWearFields[slot], nm);
        return true;  // the game's mirror shows nothing for it either
    }
    auto keep = [&](Il2CppObject* go) { w.parts.push_back(il2cpp_gchandle_new(go, false)); };
    void* sk = *(void**)((char*)sw + AV.offSkinners);
    for (uint32_t i = 0; sk && i < il2cpp_array_length(sk); i++) {
        Il2CppObject* s = (Il2CppObject*)ArrayAt(sk, i);
        Il2CppObject* tmpl = UAlive(s) ? CallObj0(H.mCompGameObject, s) : nullptr;
        if (!UAlive(tmpl)) continue;
        void* ia[1] = {tmpl};
        Il2CppObject* go = SafeInvoke(H.mInstantiate, nullptr, ia, "dressing the ghost");
        if (!UAlive(go)) continue;
        keep(go);
        Il2CppObject* mine = GetComponent(go, AV.skinnerType);
        if (UAlive(mine)) StoreRef(mine, (char*)mine + AV.offSkeleton, skeleton);
        HangOn(go, root, layer);
        SetActive(go, true);
    }
    void* ha = *(void**)((char*)sw + AV.offHard);
    for (uint32_t i = 0; ha && i < il2cpp_array_length(ha); i++) {
        Il2CppObject* e = (Il2CppObject*)ArrayAt(ha, i);
        Il2CppObject* tmpl = e ? *(Il2CppObject**)((char*)e + AV.offAttach) : nullptr;
        int link = e ? *(int*)((char*)e + AV.offLink) : -1;
        if (!UAlive(tmpl) || link < 0 || link > 3 || !Alive(bones[link])) continue;
        bool yes = true, no = false;
        void* pa[4] = {tmpl, nullptr, &yes, &no};
        Il2CppObject* go = SafeInvoke(AV.mProxy, nullptr, pa, "dressing the ghost");
        if (!UAlive(go)) continue;
        keep(go);
        HangOn(go, bones[link], layer);
        Vec3 one = {1, 1, 1};
        ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(U.mSetLocalScale))(CallObj0(U.mGoGetTransform, go), one,
                                                                                        U.mSetLocalScale);
        SetActive(go, true);
    }
    if (handle && !w.parts.empty() && AV.mAddRef) {  // it lets go of the content when it's taken off
        void* ra[2] = {il2cpp_gchandle_get_target(w.parts[0]), handle};
        SafeCall(AV.mAddRef, nullptr, ra, "keeping clothes loaded");
    } else if (handle) {
        il2cpp_gchandle_new(handle, false);
    }
    LOG("your friend wears (%s): %s, %d pieces", kWearFields[slot], nm, (int)w.parts.size());
    return true;
}

static bool PutOn(Worn& w, int slot, uint32_t hash, Il2CppObject* skeleton, int layer) { return PutOnBody(w, slot, hash, skeleton, layer, g_dog.root, g_dog.skelBones); }

// Dresses the ghost in what the friend wears now; at most one piece a frame (it may have to be loaded)
static void DressGhost() {
    if (!AV.tried) ResolveAvatar();
    if (!AV.dressOk || !g_haveRemoteItems || !Alive(g_dog.go) || !g_dog.visible || !NurseryReady() || !g_mSetParent) return;
    if (g_wornOn != g_dog.go) {  // a new ghost: the old one took its clothes along
        for (Worn& w : g_worn) TakeOff(w, false);
        g_wornOn = g_dog.go;
    }
    double now = NowSec();
    bool changed = false;
    for (int i = 0; i < WEAR_SLOTS && !changed; i++) {
        uint32_t want = g_remoteItems.wear[i];
        Worn& w = g_worn[i];
        if (i == 6 || i == 7 || w.hash == want || now < w.retry) continue;
        if (!w.parts.empty() || !want) {
            if (!want && w.hash) LOG("your friend took off what they wore (%s)", kWearFields[i]);
            TakeOff(w, true);
            changed = true;
        }
        if (!want) continue;
        void* sk = GetComponentsDeep(g_dog.go, AV.skeletonType);
        Il2CppObject* skeleton = sk && il2cpp_array_length(sk) ? (Il2CppObject*)ArrayAt(sk, 0) : nullptr;
        int layer = H.mGetLayer && g_dog.rendererCount && Alive(g_dog.renderers[0])
                        ? GetLayer(CallObj0(H.mCompGameObject, g_dog.renderers[0])) : -1;
        if (UAlive(skeleton) && PutOn(w, i, want, skeleton, layer)) w.hash = want;
        else w.retry = now + 10.0;
        changed = true;
    }
    if (!changed || !AV.occludableType || !AV.offOccRenderer || !AV.offOccSlot || !H.mSetRendEnabled) return;
    // what's hidden under something else (hair under a hat)
    void* oc = GetComponentsDeep(g_dog.go, AV.occludableType);
    for (uint32_t i = 0; oc && i < il2cpp_array_length(oc); i++) {
        Il2CppObject* o = (Il2CppObject*)ArrayAt(oc, i);
        Il2CppObject* r = UAlive(o) ? *(Il2CppObject**)((char*)o + AV.offOccRenderer) : nullptr;
        int s = WearIndex(UAlive(o) ? *(int*)((char*)o + AV.offOccSlot) : -1);
        if (UAlive(r) && s >= 0 && s < WEAR_SLOTS)
            ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(H.mSetRendEnabled))(r, g_remoteItems.wear[s] <= 1,
                                                                                             H.mSetRendEnabled);
    }
}
