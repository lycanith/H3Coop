// ==== the friend's body, as real as a Sosig's ====
// What a weapon does to a Sosig is the game's own physics
// So now they hang on the bones of the drawn body
static struct {
    bool tried = false, ok = false;
    Il2CppObject* vrbType = nullptr;
    size_t offLocal = 0, offMass = 0;
    const MethodInfo* mMass = nullptr;
    int logs = 0;
} FL;
struct FleshMeet {  // a thing of yours that meets their bodies
    uint32_t id = 0;
    std::vector<GcHandle> shapes;
    GcHandle blades = 0;
    double at = -1e9, heldAt = -1e9;
    bool on = false;
};
static std::vector<FleshMeet> g_fleshMeets;

static bool FleshOn() {
    static const bool off = TEST_SWITCH("REALBODY_OFF");
    return !off;
}
static void FleshResolve() {
    FL.tried = true;
    if (!BL.tried) ResolveBlades();
    Il2CppClass* V = FindClass("Footlong", "VirtualRigidbody");
    if (V) FL.vrbType = TypeObj(V), FL.offLocal = FieldOff(V, "localRigidbody"), FL.offMass = FieldOff(V, "_mass");
    if (H.Rigidbody) FL.mMass = FindMethod(H.Rigidbody, "get_mass", 0);
    FL.ok = FL.vrbType && FL.offLocal && FL.offMass && BL.ok && BL.mEnd && HB.mAdd && HB.meets && HB.meetsAsk && g_mSetParent && U.mSetLocalScale && H.mSetLocalPos && H.mSetLocalRot && H.transformType;
    LOG("your friends' bodies are real ones, weapons meet them as they meet a Sosig: %s (133)", !FL.ok ? "something missing, as before" : FleshOn() ? "available" : "switched off");
}
static Il2CppObject* FleshBone(int part) { return part == 3 ? g_dog.rbHead : g_dog.boneRb[part]; }

// The hit boxes of the body onto its bones
static bool FleshHang(Pin* shape, Pin* flesh) {
    if (!FleshOn() || !g_dog.physics || !g_dog.shapes) return false;
    if (!FL.tried && HB.tried) FleshResolve();
    if (!FL.ok) return false;
    for (int i = 0; i < 4; i++) if (!UAlive(FleshBone(i)) || !Alive(g_dog.skelBones[i])) return false;
    for (int i = 0; i < 4; i++) {
        Il2CppObject *rb = FleshBone(i), *go = CallObj0(H.mCompGameObject, rb), *v = GetComponent(go, FL.vrbType);
        void* a[1] = {FL.vrbType};
        if (!UAlive(v)) v = SafeInvoke(HB.mAdd, go, a, "giving your friend's body its weight");
        if (!UAlive(v)) return false;
        StoreRef(v, (char*)v + FL.offLocal, rb);  // or the game would make a second one
        *(float*)((char*)v + FL.offMass) = FL.mMass && MethodPtr(FL.mMass) ? ((float (*)(Il2CppObject*, const MethodInfo*))MethodPtr(FL.mMass))(rb, FL.mMass) : 20.f;
        flesh[i] = v;
    }
    for (int i = 0; i < 4; i++) {
        if (Il2CppObject* own = GetComponent(shape[i], H.rbType); UAlive(own)) ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mDestroyImmediate))(own, H.mDestroyImmediate);
        HangOn(shape[i], g_dog.skelBones[i], kFleshLayer);
        ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(U.mSetLocalScale))(CallObj0(U.mGoGetTransform, shape[i]), {1, 1, 1}, U.mSetLocalScale);
    }
    // Their head hit nothing and nothing hit it
    static const bool ghostly = TEST_SWITCH("HEADHIT_OFF");
    if (Il2CppObject* head = FleshBone(3); !ghostly && H.mRbDetect && MethodPtr(H.mRbDetect))
        ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(H.mRbDetect))(head, true, H.mRbDetect), LOG("your friend's head can be hit like the rest of them (133)");
    return true;
}

// ==== blades in them ====
// f(blade, cut, the body it's in) for each cut of these blades; it may end the cut
template <class F> static void EachCut(void* blades, F f) {
    for (uint32_t i = 0, n = blades ? il2cpp_array_length(blades) : 0; i < n && i < 8; i++) {
        Il2CppObject *b = (Il2CppObject*)ArrayAt(blades, i), *list = UAlive(b) ? RefAt(b, BL.offCutting) : nullptr;
        int many = 0;
        ListAt(list, 0, &many);
        for (int k = (many < 8 ? many : 8) - 1; k >= 0; k--)
            if (Il2CppObject* cut = ListAt(list, k, &many)) f(b, cut, RefAt(cut, BL.offBody));
    }
}
static int FleshPart(const Pin* flesh, Il2CppObject* body) {
    for (int i = 0; body && i < 4; i++) if (flesh[i] == body) return i;
    return -1;
}
static void* FleshBlades(const FleshMeet& m) { return m.blades ? (void*)il2cpp_gchandle_get_target(m.blades) : nullptr; }
static int FleshLetGo(const Pin* flesh, const FleshMeet& m) {
    int n = 0;
    EachCut(FleshBlades(m), [&](Il2CppObject* blade, Il2CppObject* cut, Il2CppObject* body) {
        void* a[1] = {cut};
        if (FleshPart(flesh, body) >= 0) n += SafeCall(BL.mEnd, blade, a, "taking a blade out of your friend");
    });
    return n;
}
