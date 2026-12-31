// ==== what hangs on a friend: the sling on the back, the bubbles of rig and belt ====
// The back. [R] The game has one pocket there for everybody, over the right shoulder
// The bubbles
enum : uint8_t { kNmBubbles = 63 };
static const int kBubMost = 32;  // pockets of one thing
struct Bubbles {
    uint8_t slot = 0;
    bool form = false;               // a form of its own is worn (WearableSlot.wearingPrefabInst)
    uint32_t hash = 0, shown = 0, locked = 0, strapped = 0;
    Pose at = kNoPose;
};
struct BubbleBag {                   // one thing of a friend's, here
    Bubbles is;
    GcHandle root = 0;
    struct One { int pocket; GcHandle go, rend, usual, lock, strap; int as; };
    std::vector<One> all;
    double retry = 0;
    bool on = false;
    int part = 1;                    // of the body it's on
    Pose put = kNoPose;              // where it was when they were made
};
static PerFriend<std::vector<BubbleBag>> g_bubblesOf;
struct BubTold { uint32_t session = 0, epoch = 0, n = 0; };
static PerFriend<BubTold> g_bubToldOf;
static struct {
    bool tried = false, ok = false, sling = false;
    size_t offTorso = 0, offRend = 0, offUsual = 0, offLock = 0, offForm = 0, offSling = 0, offPockets = 0, offStrap = 0, offSize = 0;
    const MethodInfo *mLocked = nullptr, *mStrapped = nullptr, *mActive = nullptr, *mSetMat = nullptr, *mNewGo = nullptr;
    std::string mine;                // what was told last
    uint32_t n = 1;                  // ...and how often it changed
    double at = 0;
} BU;
static void SlotsFrame(double now);  // slots.inc
static void HomeFrame(double now);   // home.inc
static bool BubblesOn() { return PieceOn("BUBBLES_OFF"); }
static void BubblesResolve() {
    BU.tried = true;
    Il2CppClass *P = FindClass("Footlong", "Player"), *Pk = FindClass("Footlong", "Pocket"), *W = FindClass("Footlong.Content", "ItemWearableDef"), *Rn = FindClass("UnityEngine", "Renderer");
    if (P) BU.offTorso = FieldOff(P, "_transTorso"), BU.offPockets = FieldOff(P, "pockets"), BU.offSling = FieldOff(FieldClass(P, "pockets"), "rifleSling");
    if (Pk) BU.offRend = FieldOff(Pk, "pocketRenderer"), BU.offUsual = FieldOff(Pk, "defaultPocketMat"), BU.offLock = FieldOff(Pk, "spawnLockedPocketMat"), BU.mLocked = FindMethod(Pk, "get_SpawnLocked", 0), BU.offStrap = FieldOff(Pk, "magnetPocketMat"), BU.offSize = FieldOff(Pk, "m_size"), BU.mStrapped = FindMethod(Pk, "get_IsHarnessing", 0);
    if (W) BU.offForm = FieldOff(W, "wornPrefab");
    if (Rn) BU.mSetMat = FindMethod(Rn, "set_sharedMaterial", 1);
    if (U.GameObject) BU.mActive = FindMethod(U.GameObject, "get_activeInHierarchy", 0), BU.mNewGo = FindMethod(U.GameObject, ".ctor", 0);
    BU.ok = BU.offTorso && BU.offRend && BU.offForm && BU.mLocked && BU.mSetMat && BU.mActive && BU.mNewGo && NA.pocketType && AV.dressOk && AV.offWornInst && H.mGetLossyScale && MethodPtr(H.mGetLossyScale);
    BU.sling = BU.offSling && BU.offPockets;
    LOG("the bubbles of your friends' rigs and belts: %s; what's slung on a back: %s (168)", !BU.ok ? "something missing" : BubblesOn() ? "seen" : "switched off", BU.sling && PieceOn("BACKSEEN_OFF") ? "seen" : "not seen");
}

// ==== the back ====
static bool PackOnBack() {  // yours
    Il2CppObject* s = SlotOf(g_netPlayer, 4);
    return s && UAlive(*(Il2CppObject**)((char*)s + AV.offStorable));
}
// The middle of a thing, in its own space
static Vec3 SlingMiddle(Il2CppObject* go) {
    static Pin of;
    static Vec3 is = {};
    if (!UAlive(go)) return {};
    if (of == go) return is;
    void* arr = U.colliderType ? GetComponentsDeep(go, U.colliderType) : nullptr;
    const Pose at = GoPose(go);
    Vec3 lo = {}, hi = {};
    int n = 0;
    for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && i < 60; i++) {
        Il2CppObject* s = (Il2CppObject*)ArrayAt(arr, i);
        if (!UAlive(s)) continue;
        const Vec3 p = InPose(at, GetPos(CallObj0(H.mCompTransform, s)));
        if (Len2(p) > 4) continue;
        if (!n++) lo = hi = p;
        lo = {fminf(lo.x, p.x), fminf(lo.y, p.y), fminf(lo.z, p.z)}, hi = {fmaxf(hi.x, p.x), fmaxf(hi.y, p.y), fmaxf(hi.z, p.z)};
    }
    of = go;
    return is = {(lo.x + hi.x) / 2, (lo.y + hi.y) / 2, (lo.z + hi.z) / 2};
}
// : each thing was hung on the hips or the chest by its own height, and its bubble by the middle height of its whole rig
struct PocketAt { int part = 0, slot = 0, size = 0; };
static std::unordered_map<Il2CppObject*, PocketAt> g_pocketAt;  // only compared; made anew five times a second
static const PocketAt* PocketIs(Il2CppObject* storage) {
    auto v = g_pocketView.find(storage);
    auto it = g_pocketAt.find(v != g_pocketView.end() ? v->second : storage);
    if (it == g_pocketAt.end()) it = g_pocketAt.find(storage);
    return it == g_pocketAt.end() ? nullptr : &it->second;
}
static int PocketPart(Il2CppObject* storage) {
    const PocketAt* p = PieceOn("RIGPART_OFF") ? PocketIs(storage) : nullptr;
    return p ? p->part : 0;
}
// Hung by its middle: flat on the body, the front end down and a little outwards
static bool HangAcross(Il2CppObject* st, Vec3 at, float lean, Pose* out, bool edge = false) {
    const Quat down = {0.7071068f, 0, 0, 0.7071068f};                 // ahead becomes down
    Quat turn = QMul({0, 0, sinf(lean / 2), cosf(lean / 2)}, QMul(down, {0, 0, 0.7071068f, 0.7071068f}));  // its side to the body
    // : beside a pack it lay flat like the pack's back, sticking out to the side with grip and magazine
    if (edge && PieceOn("SLINGEDGE_OFF")) turn = QMul({0, 0.7071068f, 0, 0.7071068f}, turn);
    const Vec3 off = QRot(turn, SlingMiddle(CallObj0(H.mCompGameObject, st)));
    *out = PoseMul(BodyFrame(ReadPose(CallObj0(U.mPlayerHead, g_netPlayer))), {at.x - off.x, at.y - off.y, at.z - off.z, turn.x, turn.y, turn.z, turn.w});
    return SanePose(out);
}
// : the wearer sees it where the game shows it
static bool LargePose(Il2CppObject* storage, Il2CppObject* st, Pose* out) {
    const PocketAt* p = PocketIs(storage);
    if (!p || p->slot != 2 || p->size < 2 || !PieceOn("RIGSLING_OFF") || !UAlive(g_netPlayer) || !U.mPlayerHead || !UAlive(st)) return false;
    Il2CppObject *own = BU.sling ? RefAt(g_netPlayer, BU.offPockets) : nullptr, *sling = own ? RefAt(own, BU.offSling) : nullptr;
    const bool back = !PackOnBack() && !(UAlive(sling) && DA.mPocketMain && UAlive(SafeInvoke(DA.mPocketMain, sling, nullptr, "what's slung on your back")));
    return HangAcross(st, back ? Vec3{0.03f, -0.42f, -0.16f} : Vec3{0, -0.40f, 0.14f}, back ? 0.45f : -0.6f, out);
}
// Where what's slung is seen on your body (as PocketPose, in the world)
static bool SlingPose(Il2CppObject* storage, Il2CppObject* st, Pose* out) {
    if (!BU.sling || !PieceOn("BACKSEEN_OFF") || !UAlive(g_netPlayer) || !UAlive(storage) || !U.mPlayerHead) return false;
    Il2CppObject* own = RefAt(g_netPlayer, BU.offPockets);
    if (!own || RefAt(own, BU.offSling) != storage) return false;
    // It hangs by its middle: flat on the back, the front end down and a little outwards; with a pack on it's beside that
    const bool pack = PackOnBack();
    return HangAcross(st, {pack ? 0.25f : 0.03f, -0.42f, pack ? -0.13f : -0.16f}, pack ? 0.10f : 0.45f, out, pack);
}

// ==== what you wear ====
static std::string BubblesMine() {
    Wr w;
    w.u8(kNmBubbles), w.u8(0);
    int count = 0;
    Il2CppObject* torso = RefAt(g_netPlayer, BU.offTorso);
    if (!UAlive(torso)) return w.s;
    const Pose body = ReadPose(torso);
    g_pocketAt.clear();
    for (int i : {0, 2, 3, 4, 8}) {
        Il2CppObject *s = SlotOf(g_netPlayer, i), *st = s ? *(Il2CppObject**)((char*)s + AV.offStorable) : nullptr, *def = UAlive(st) ? StorableItemDef(st) : nullptr;
        if (!UAlive(def)) continue;
        Il2CppObject* form = *(Il2CppObject**)((char*)s + AV.offWornInst);
        const bool worn = UAlive(form);
        Il2CppObject* go = worn ? form : CallObj0(H.mCompGameObject, st);
        if (!UAlive(go) || !BoxedTrue(SafeInvoke(BU.mActive, go, nullptr, "is it to be seen on you"))) continue;
        void* arr = GetComponentsDeep(go, NA.pocketType);
        uint32_t shown = 0, locked = 0, strapped = 0;
        float high = 0;
        int many = 0;
        for (uint32_t k = 0, n = arr ? il2cpp_array_length(arr) : 0; k < n && k < (uint32_t)kBubMost; k++)
            if (Il2CppObject *p = (Il2CppObject*)ArrayAt(arr, k), *r = UAlive(p) ? RefAt(p, BU.offRend) : nullptr; UAlive(r)) high += PoseRel(body, ReadPose(CallObj0(H.mCompTransform, r))).py, many++;
        for (uint32_t k = 0, n = arr ? il2cpp_array_length(arr) : 0; k < n && k < (uint32_t)kBubMost; k++)  // as BubbleMake reckons it over there
            if (Il2CppObject* p = (Il2CppObject*)ArrayAt(arr, k); UAlive(p)) g_pocketAt[p] = {many && high / (float)many >= kGearHips ? 2 : 1, i, BU.offSize ? *(int*)((char*)p + BU.offSize) : 0};
        for (uint32_t k = 0, n = arr ? il2cpp_array_length(arr) : 0; k < n && k < (uint32_t)kBubMost; k++) {
            Il2CppObject *p = (Il2CppObject*)ArrayAt(arr, k), *r = UAlive(p) ? RefAt(p, BU.offRend) : nullptr, *rg = UAlive(r) ? CallObj0(H.mCompGameObject, r) : nullptr;
            if (!UAlive(rg) || !BoxedTrue(SafeInvoke(BU.mActive, rg, nullptr, "is a bubble to be seen"))) continue;
            shown |= 1u << k;
            if (BoxedTrue(SafeInvoke(BU.mLocked, p, nullptr, "is a pocket spawnlocked"))) locked |= 1u << k;
            else if (BU.mStrapped && BoxedTrue(SafeInvoke(BU.mStrapped, p, nullptr, "is a pocket's thing strapped down"))) strapped |= 1u << k;
        }
        if (!shown) continue;
        Pose at = PoseRel(body, GoPose(go));
        if (!SanePose(&at)) continue;
        char nm[96];
        for (float* f : {&at.px, &at.py, &at.pz}) *f = roundf(*f * 250) / 250;    // 4 mm: standing still it's the same from one look to the next
        for (float* f : {&at.qx, &at.qy, &at.qz, &at.qw}) *f = roundf(*f * 100) / 100;
        w.u8((uint8_t)i), w.u32(ObjNameHash(def, nm, sizeof(nm))), w.u8(worn), w.f(at.px), w.f(at.py), w.f(at.pz), w.f(at.qx), w.f(at.qy), w.f(at.qz), w.f(at.qw), w.u32(shown), w.u32(locked), w.u32(strapped);
        count++;
    }
    w.s[1] = (char)count;
    return w.s;
}
static void BubblesTell(double now) {
    if (now - BU.at < 0.2 || !UAlive(g_netPlayer)) return;
    BU.at = now;
    std::string is = BubblesMine();
    if (is != BU.mine) BU.mine = is, BU.n++;
    EachFriend([&] {
        BubTold& t = g_bubToldOf[g_who];
        if (!PeerLive() || !E.peerSession) return;
        if (t.session != E.peerSession || t.epoch != M.epoch) t = {E.peerSession, M.epoch, 0};
        if (t.n == BU.n) return;
        t.n = BU.n;
        To to(g_who);
        MsgSend(BU.mine);
    });
}

// ==== theirs, here ====
static void BubbleGone(BubbleBag& b) {
    for (auto& o : b.all) for (GcHandle h : {o.go, o.rend, o.usual, o.lock, o.strap}) if (h) il2cpp_gchandle_free(h);
    b.all.clear();
    if (Il2CppObject* r = b.root ? il2cpp_gchandle_get_target(b.root) : nullptr; Alive(r)) DestroyObj(r);
    if (b.root) il2cpp_gchandle_free(b.root);
    b.root = 0, b.on = false;
}
static void OnBubbles(const std::string& msg) {
    Rd r(msg);
    r.u8();
    const int n = r.u8();
    std::vector<Bubbles> is;
    for (int i = 0; i < n && i < 9 && !r.bad; i++) {
        Bubbles b;
        b.slot = r.u8(), b.hash = r.u32(), b.form = r.u8() == 1;
        for (float* f : {&b.at.px, &b.at.py, &b.at.pz, &b.at.qx, &b.at.qy, &b.at.qz, &b.at.qw}) *f = r.f();
        b.shown = r.u32(), b.locked = r.u32(), b.strapped = r.u32();
        if (r.bad || b.slot > 8 || !SanePose(&b.at) || fabsf(b.at.px) > 3 || fabsf(b.at.py) > 3 || fabsf(b.at.pz) > 3) return;
        is.push_back(b);
    }
    if (r.bad || n > 9) return;
    auto& all = g_bubblesOf[g_who];
    for (size_t i = 0; i < all.size();) {  // what's gone or something else now
        const Bubbles* to = nullptr;
        for (auto& b : is) if (b.slot == all[i].is.slot && b.hash == all[i].is.hash && b.form == all[i].is.form) to = &b;
        if (to) {
            const Pose d = PoseRel(all[i].put, to->at);
            if (all[i].root && Len2(PosOf(d)) > 0.02f * 0.02f) BubbleGone(all[i]), all[i].retry = 0;  // it was still on its way there
            all[i].is = *to, i++;
        }
        else BubbleGone(all[i]), all.erase(all.begin() + (long)i);
    }
    for (auto& b : is) {
        bool have = false;
        for (auto& o : all) have |= o.is.slot == b.slot;
        if (!have) all.push_back({}), all.back().is = b;
    }
}
static Vec3 LossyScale(Il2CppObject* tr) { return ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mGetLossyScale))(tr, H.mGetLossyScale); }
static bool BubbleMake(BubbleBag& b) {
    Il2CppObject* def = FindItemDefQuiet(b.is.hash);
    if (!UAlive(def)) return false;
    void* a[1] = {AV.wearDefType};
    Il2CppObject *wd = SafeInvoke(AV.mGetProperty, def, a, "reading a friend's rig"), *handle = nullptr, *prefab = nullptr;
    if (!UAlive(wd)) return false;
    prefab = b.is.form ? LoadContent(*(Il2CppObject**)((char*)wd + BU.offForm), &handle) : ItemPrefab(def);
    void* arr = UAlive(prefab) ? GetComponentsDeep(prefab, NA.pocketType) : nullptr;
    if (!arr) return false;
    Il2CppObject* root = il2cpp_object_new(U.GameObject);
    if (!SafeCall(BU.mNewGo, root, nullptr, "a place for bubbles") || !UAlive(root)) return false;
    b.root = il2cpp_gchandle_new(root, false);
    Il2CppObject* rt = CallObj0(U.mGoGetTransform, root);
    const Pose from = GoPose(prefab);
    float high = 0;
    int count = 0;
    for (uint32_t k = 0; k < il2cpp_array_length(arr) && k < (uint32_t)kBubMost; k++)
        if (Il2CppObject *p = (Il2CppObject*)ArrayAt(arr, k), *r = UAlive(p) ? RefAt(p, BU.offRend) : nullptr; UAlive(r)) high += PoseMul(b.is.at, PoseRel(from, ReadPose(CallObj0(H.mCompTransform, r)))).py, count++;
    b.part = count && high / (float)count >= kGearHips ? 2 : 1, b.put = b.is.at;
    for (uint32_t k = 0; k < il2cpp_array_length(arr) && k < (uint32_t)kBubMost; k++) {
        Il2CppObject *p = (Il2CppObject*)ArrayAt(arr, k), *r = UAlive(p) ? RefAt(p, BU.offRend) : nullptr, *rg = UAlive(r) ? CallObj0(H.mCompGameObject, r) : nullptr;
        if (!UAlive(rg)) continue;
        void* ia[1] = {rg};
        Il2CppObject* go = SafeInvoke(H.mInstantiate, nullptr, ia, "a bubble on a friend");
        if (!UAlive(go)) continue;
        void* cols = GetComponentsDeep(go, U.colliderType);
        for (uint32_t c = 0; cols && c < il2cpp_array_length(cols); c++)
            if (Il2CppObject* x = (Il2CppObject*)ArrayAt(cols, c); UAlive(x)) ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mDestroyImmediate))(x, H.mDestroyImmediate);
        // as they're seen from the wearer's head, then on the part of the body they belong to: GearPlace, shareditems.inc
        Pose at = PoseMul(b.is.at, PoseRel(from, GoPose(rg)));
        if (GearOnBody()) at = GearRound(at), at.py -= GearRest(b.part);
        const Vec3 size = LossyScale(CallObj0(U.mGoGetTransform, rg));
        HangOn(go, rt, -1);
        Il2CppObject* t = CallObj0(U.mGoGetTransform, go);
        ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mSetLocalPos))(t, {at.px, at.py, at.pz}, H.mSetLocalPos);
        ((void (*)(Il2CppObject*, Quat, const MethodInfo*))MethodPtr(H.mSetLocalRot))(t, {at.qx, at.qy, at.qz, at.qw}, H.mSetLocalRot);
        ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(U.mSetLocalScale))(t, size, U.mSetLocalScale);
        Il2CppObject *rend = GetComponent(go, U.rendererType), *usual = BU.offUsual ? RefAt(p, BU.offUsual) : nullptr, *lock = BU.offLock ? RefAt(p, BU.offLock) : nullptr, *strap = BU.offStrap ? RefAt(p, BU.offStrap) : nullptr;
        if (!UAlive(rend)) continue;
        if (H.mSetRendEnabled) SetOn(H.mSetRendEnabled, rend, true);
        b.all.push_back({(int)k, il2cpp_gchandle_new(go, false), il2cpp_gchandle_new(rend, false), UAlive(usual) ? il2cpp_gchandle_new(usual, false) : 0, UAlive(lock) ? il2cpp_gchandle_new(lock, false) : 0, UAlive(strap) ? il2cpp_gchandle_new(strap, false) : 0, -1});
    }
    if (handle && AV.mAddRef) {
        void* ra[2] = {root, handle};
        SafeCall(AV.mAddRef, nullptr, ra, "keeping a rig loaded");
    }
    char nm[96] = "";
    ObjName(def, nm, sizeof(nm));
    static int logs = 0;
    if (LogMore(logs, 30)) LOG("your friend's %s has %d bubble(s), %d of them spawnlocked (168)", nm, (int)b.all.size(), __builtin_popcount(b.is.locked));
    return true;
}
static void BubblesShow(double now) {  // g_who's
    auto& all = g_bubblesOf[g_who];
    if (all.empty()) return;
    const bool here = BubblesOn() && PeerLive() && Alive(g_dog.go) && g_dog.visible && !g_friendHidden && g_remote.sceneHash == g_myScene && !Pressing(now);
    bool made = false;
    for (auto& b : all) {
        Il2CppObject* root = b.root ? il2cpp_gchandle_get_target(b.root) : nullptr;
        if (b.root && !UAlive(root)) BubbleGone(b), root = nullptr;  // it went with its place
        if (!root) {
            if (!here || made || now < b.retry) continue;
            made = true, b.retry = now + 5;
            if (!BubbleMake(b)) { BubbleGone(b); continue; }
            root = il2cpp_gchandle_get_target(b.root), b.on = true;
        }
        if (b.on != here) SetActive(root, here), b.on = here;
        if (!here) continue;
        const Pose at = GearOnBody() ? GearBase(b.part) : BodyFrame(g_smooth[0]);
        SetPosRot(CallObj0(U.mGoGetTransform, root), PosOf(at), {at.qx, at.qy, at.qz, at.qw});
        for (auto& o : b.all) {
            const int as = !(b.is.shown >> o.pocket & 1) ? 0 : b.is.locked >> o.pocket & 1 ? 2 : b.is.strapped >> o.pocket & 1 ? 3 : 1;
            if (as == o.as) continue;
            Il2CppObject *go = il2cpp_gchandle_get_target(o.go), *rend = il2cpp_gchandle_get_target(o.rend), *mat = as == 2 && o.lock ? il2cpp_gchandle_get_target(o.lock) : as == 3 && o.strap ? il2cpp_gchandle_get_target(o.strap) : o.usual ? il2cpp_gchandle_get_target(o.usual) : nullptr;
            if (!UAlive(go) || !UAlive(rend)) continue;
            SetActive(go, as != 0);
            void* a[1] = {mat};
            if (as && UAlive(mat)) SafeCall(BU.mSetMat, rend, a, "a bubble's look");
            o.as = as;
        }
    }
}
static void BubblesFrame(double now) {
    if (!BU.tried && AV.tried && NA.ok && AV.dressOk) BubblesResolve();
    if (!BU.ok) return;
    if (BubblesOn()) BubblesTell(now);
    EachFriend([&] { BubblesShow(now); });
    SlotsFrame(now);
    HomeFrame(now);
}
