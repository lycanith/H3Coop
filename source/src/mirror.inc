// mirror.inc: your friends in the Hub's mirror
// The game's mirror reflects nothing
struct Mirrored { GcHandle go = 0; std::vector<GcHandle> to; int bone[4] = {-1, -1, -1, -1}, hand[2] = {-1, -1}, root = -1; uint32_t of = 0; double at = 0; bool on = false; };
static PerFriend<Mirrored> g_mirroredOf;
static struct {
    bool tried = false, ok = false;
    Il2CppObject* type = nullptr;
    size_t offOn = 0, offPane = 0, offBody = 0;
    std::vector<GcHandle> all;
    uint32_t scene = 0;
    double scanAt = 0;
    int scans = 0;
    std::vector<Il2CppObject*> strip;
} MIR;
static void MirroredEnd(Mirrored& m) {
    if (Il2CppObject* go = m.go ? il2cpp_gchandle_get_target(m.go) : nullptr; Alive(go)) DestroyObj(go);
    FreeHandle(m.go);
    for (GcHandle& h : m.to) FreeHandle(h);
    m = {};
}
static void MirrorResolve() {
    MIR.tried = true;
    Il2CppClass* K0 = FindClass("Footlong", "PlayerMirror");
    if (K0) MIR.type = TypeObj(K0), MIR.offOn = FieldOff(K0, "active"), MIR.offPane = FieldOff(K0, "surfaceRenderer"), MIR.offBody = FieldOff(K0, "sosig");
    if (H.jointType) MIR.strip.push_back(H.jointType);
    for (const char* n : {"GloveSwitcher", "HandAnimator", "VirtualRigidbody", "PlayerWearableOccludable"}) if (Il2CppClass* K = FindClass("Footlong", n)) MIR.strip.push_back(TypeObj(K));
    if (H.rbType) MIR.strip.push_back(H.rbType);
    if (U.colliderType) MIR.strip.push_back(U.colliderType);
    MIR.ok = MIR.type && MIR.offOn && MIR.offPane && NurseryReady() && g_mInstantiateIn && g_mSetParent && H.transformType && U.mSetLocalScale && H.mGetLossyScale;
    LOG("your friends in the mirror: %s (178)", MIR.ok ? "available" : "missing");
}
static bool MirroredMake(Mirrored& m, double now) {
    MirroredEnd(m);
    m.at = now, m.of = (uint32_t)g_dog.handle;
    bool ws = false;
    void* a[3] = {g_dog.go, CallObj0(U.mGoGetTransform, g_nursery), &ws};  // under something switched off: nothing of it wakes up before it's bare
    Il2CppObject* go = SafeInvoke(g_mInstantiateIn, nullptr, a, "a friend for the mirror");
    if (!UAlive(go)) return false;
    m.go = il2cpp_gchandle_new(go, false);
    void *from = GetComponentsDeep(g_dog.go, H.transformType), *to = GetComponentsDeep(go, H.transformType);
    const uint32_t n = from ? il2cpp_array_length(from) : 0;
    if (!to || il2cpp_array_length(to) != n) return MirroredEnd(m), m.at = now, false;
    for (uint32_t i = 0; i < n; i++) {
        Il2CppObject* t = (Il2CppObject*)ArrayAt(from, i);
        for (int b = 0; b < 4; b++) if (t == g_dog.skelBones[b]) m.bone[b] = (int)i;
        if (t == g_dog.left) m.hand[0] = (int)i;
        if (t == g_dog.right) m.hand[1] = (int)i;
        if (t == g_dog.root) m.root = (int)i;
        m.to.push_back(il2cpp_gchandle_new((Il2CppObject*)ArrayAt(to, i), false));
    }
    for (Il2CppObject* type : MIR.strip) if (void* arr = GetComponentsDeep(go, type))
        for (uint32_t i = 0; i < il2cpp_array_length(arr); i++) if (Il2CppObject* c = (Il2CppObject*)ArrayAt(arr, i); UAlive(c)) ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mDestroyImmediate))(c, H.mDestroyImmediate);
    bool keep = false;
    void* p[2] = {nullptr, &keep};
    Il2CppObject* root = CallObj0(U.mGoGetTransform, go);
    SafeInvoke(g_mSetParent, root, p, "a friend for the mirror");
    ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(U.mSetLocalScale))(root, ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mGetLossyScale))(g_dog.root, H.mGetLossyScale), U.mSetLocalScale);
    SetActive(go, true);
    m.on = true;
    const bool ok = m.root >= 0 && m.bone[0] >= 0 && m.bone[3] >= 0 && m.hand[0] >= 0 && m.hand[1] >= 0;
    static int logs = 0;
    if (LogMore(logs, 10)) LOG("your friend is in the mirror: %u pieces%s (178)", n, ok ? "" : ", but its bones weren't found");
    if (!ok) MirroredEnd(m), m.at = now;
    return ok;
}
// Which mirror is on, its pane and which way it faces (n: to you)
static bool MirrorPane(double now, Vec3* at, Vec3* n) {
    if (MIR.scene != g_myScene) {
        for (GcHandle& h : MIR.all) FreeHandle(h);
        MIR.all.clear(), MIR.scene = g_myScene, MIR.scans = 0, MIR.scanAt = now + 2;
    }
    if (now >= MIR.scanAt && MIR.scans < 4 && SearchTurn()) {
        MIR.scans++, MIR.scanAt = now + 8;
        for (Il2CppObject* o : AllOf(MIR.type, true)) {
            bool have = false;
            for (GcHandle h : MIR.all) have |= il2cpp_gchandle_get_target(h) == o;
            if (!have && MIR.all.size() < 8) MIR.all.push_back(il2cpp_gchandle_new(o, false));
        }
    }
    for (GcHandle h : MIR.all) {
        Il2CppObject *o = il2cpp_gchandle_get_target(h), *r = UAlive(o) && *(bool*)((char*)o + MIR.offOn) ? RefAt(o, MIR.offPane) : nullptr, *t = UAlive(r) ? CallObj0(H.mCompTransform, r) : nullptr;
        if (!UAlive(t)) continue;
        // PlayerMirrorBody turns over the z of a place as its own transform sees it: the game mirrors at that transform, not at the glass
        if (Il2CppObject *own = MIR.offBody ? RefAt(o, MIR.offBody) : nullptr, *ot = UAlive(own) && PieceOn("MIRRORPLANE_OFF") ? CallObj0(H.mCompTransform, own) : nullptr; UAlive(ot)) {
            const Vec3 z = QRot(GetRot(ot), {0, 0, 1});
            *at = GetPos(ot);
            const float side = VDot(Minus(g_myHeadPos, *at), z);
            *n = side >= 0 ? z : Vec3{-z.x, -z.y, -z.z};
            static bool said = false;
            if (!said) said = true, LOG("the mirror turns things over %.1f cm in front of its glass, %.1f degrees off it (178)", 100 * VDot(Minus(*at, GetPos(t)), *n), 57.29578f * acosf(fminf(1, fmaxf(fabsf(VDot(QRot(GetRot(t), {0, 0, 1}), *n)), fmaxf(fabsf(VDot(QRot(GetRot(t), {0, 1, 0}), *n)), fabsf(VDot(QRot(GetRot(t), {1, 0, 0}), *n)))))));
            return true;
        }
        *at = GetPos(t);
        const Quat q = GetRot(t);
        const Vec3 to = Minus(g_myHeadPos, *at);
        // a pane may be modelled lying: its thin side is the one its own mirrored body stands behind
        Il2CppObject *body = MIR.offBody ? RefAt(o, MIR.offBody) : nullptr, *bt = UAlive(body) ? CallObj0(H.mCompTransform, body) : nullptr;
        const Vec3 behind = UAlive(bt) ? Minus(*at, GetPos(bt)) : to;
        const Vec3 way = {behind.x, 0, behind.z};
        float best = 0;
        for (Vec3 a : {Vec3{1, 0, 0}, Vec3{0, 1, 0}, Vec3{0, 0, 1}}) {
            const Vec3 w = QRot(q, a);
            const float d = VDot(w, Len2(way) > 1e-4f ? way : to);
            if (fabsf(d) > fabsf(best) && fabsf(w.y) < 0.3f) best = d, *n = d > 0 ? w : Vec3{-w.x, -w.y, -w.z};
        }
        if (best == 0) continue;
        if (VDot(to, *n) < 0) continue;
        return true;
    }
    return false;
}
static void MirrorLast(double now) {  // when the bodies have been drawn for this picture
    if (!MIR.tried) { if (H.ok && AV.tried) MirrorResolve(); return; }
    if (!MIR.ok || !PieceOn("MIRRORALL_OFF")) return;
    Vec3 at = {}, n = {};
    const bool pane = MirrorPane(now, &at, &n);
    EachFriend([&] {
        Mirrored& m = g_mirroredOf[g_who];
        Il2CppObject* go = m.go ? il2cpp_gchandle_get_target(m.go) : nullptr;
        const float far = pane && Alive(g_dog.go) && g_dog.visible && Alive(g_dog.head) ? VDot(Minus(GetPos(g_dog.head), at), n) : -1;
        const bool here = far > 0.05f && far < 4.f && FriendHere() && !g_friendHidden;
        if (!here) {
            if (m.on && UAlive(go)) SetActive(go, false);
            m.on = false;
            if (m.go && !UAlive(go)) MirroredEnd(m);
            return;
        }
        // their clothes, gloves, or the whole body are others now: made anew, at most every 2 s
        static PerFriend<uint32_t> worn;
        const uint32_t is = (uint32_t)g_dog.handle * 31 + PG.worn * 7 + g_glovePut[0] * 3 + g_glovePut[1];
        if (!UAlive(go) || worn[g_who] != is) {
            if (now - m.at < 2) { if (!UAlive(go)) return; }
            else { worn[g_who] = is; if (!MirroredMake(m, now)) return; go = il2cpp_gchandle_get_target(m.go); }
        }
        if (!m.on) SetActive(go, true), m.on = true;
        auto put = [&](Il2CppObject* from, int to) {
            Il2CppObject* t = to >= 0 && to < (int)m.to.size() ? il2cpp_gchandle_get_target(m.to[to]) : nullptr;
            if (!Alive(from) || !UAlive(t)) return;
            const Vec3 p = GetPos(from);
            const float d = 2 * VDot(Minus(p, at), n);
            SetPosRot(t, {p.x - n.x * d, p.y - n.y * d, p.z - n.z * d}, QMul(QMul({n.x, n.y, n.z, 0}, GetRot(from)), {1, 0, 0, 0}));
        };
        put(g_dog.root, m.root);
        for (int b = 0; b < 4; b++) put(g_dog.skelBones[b], m.bone[b]);
        put(g_dog.left, m.hand[1]), put(g_dog.right, m.hand[0]);
    });
}
