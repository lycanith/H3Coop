// A power-up capsule crushed in the friend's hand bursts here too
// PowerupCapsule.Crush does all of it in the game of whoever crushes it
static struct {
    bool tried, ok, cloud;
    Il2CppObject *type, *rbType, *psType, *flyType;
    size_t crushed, vrb, shards, color, vfx;                             // PowerupCapsule
    size_t sPose, sVel, sSpin, sRndVel, sRndSpin, sVfx, sSize;           // its Shard, inside the array
    size_t fPs, fCurve, fStrength, fSpeed, fVary;                        // ParticlesFlyToHands
    size_t pPos, pVel, pSize, pStride, gradient;                         // a Particle; how big a MinMaxGradient is
    Il2CppClass* particle;
    const MethodInfo *mShow, *mMain, *mSpace, *mSetSpace, *mSetColor, *mGradient, *mMost, *mGet, *mSet, *mTime, *mLong, *mCurve, *mEnable;
} CAP;
struct CapCloud { GcHandle fly, buf; int buf_n; double at; uint8_t who, hand; };
static std::vector<CapCloud> g_capClouds;

typedef void (*CapUpdateFn)(Il2CppObject*, const MethodInfo*);
static CapUpdateFn orig_CapUpdate = nullptr;
static void hk_CapUpdate(Il2CppObject* self, const MethodInfo* m) {
    bool& crushed = *(bool*)((char*)self + CAP.crushed);
    const bool was = crushed;
    orig_CapUpdate(self, m);
    if (was || !crushed) return;
    NetItem* n = NetOn() ? NetItemAt(CallObj0(H.mCompTransform, self)) : nullptr;
    if (n && n->mine) n->crushed = (uint8_t)(1 + (n->heldHand == 1));
}
static void ResolveCapsules() {
    CAP.tried = true;
    Il2CppClass *C = FindClass("Footlong", "PowerupCapsule"), *D = C ? NestedIn("Footlong", "PowerupCapsule", "Shard") : nullptr, *V = FindClass("Footlong.Content", "VisualEffectDef"),
                *F = FindClass("Footlong", "ParticlesFlyToHands"), *P = FindClass("UnityEngine", "ParticleSystem"), *B = FindClass("UnityEngine", "Behaviour"), *Cu = FindClass("UnityEngine", "AnimationCurve");
    if (!C || !D || !V || TEST_SWITCH("CAPBURST_OFF")) { LOG("a friend's power-up capsule bursts here too: %s (152)", C && D && V ? "switched off" : "missing"); return; }
    auto in = [](Il2CppClass* k, const char* f) { const size_t o = FieldOff(k, f); return o >= 0x10 ? o - 0x10 : (size_t)0xffff; };  // a struct's fields count from after the object header
    CAP.type = TypeObj(C), CAP.rbType = TypeObj(H.Rigidbody), CAP.crushed = FieldOff(C, "crushed"), CAP.vrb = FieldOff(C, "virtualRigidbody"), CAP.shards = FieldOff(C, "shardsFromBreaking");
    CAP.color = FieldOff(C, "crushVFXColor"), CAP.vfx = FieldOff(C, "_crushVfxAsset");
    CAP.sPose = in(D, "transform"), CAP.sVel = in(D, "initialVelocity"), CAP.sSpin = in(D, "initialRotationalVelocity"), CAP.sRndVel = in(D, "randomVelocity");
    CAP.sRndSpin = in(D, "randomRotationalVelocity"), CAP.sVfx = in(D, "vfx"), CAP.sSize = CAP.sVfx + 8;  // vfx is its last field
    CAP.mShow = FindMethod(V, "Instantiate", 2);
    const MethodInfo* up = FindMethod(C, "Update", 0);
    CAP.ok = CAP.crushed && CAP.shards && CAP.vfx && CAP.mShow && CAP.sPose < 0x200 && CAP.sVel < 0x200 && CAP.sSpin < 0x200 && CAP.sRndVel < 0x200 && CAP.sRndSpin < 0x200 && CAP.sVfx < 0x200 && up && MethodPtr(up);
    if (CAP.ok && F && P && B && Cu) {
        Il2CppClass *Ma = NestedIn("UnityEngine", "ParticleSystem", "MainModule"), *G = NestedIn("UnityEngine", "ParticleSystem", "MinMaxGradient"), *Pa = NestedIn("UnityEngine", "ParticleSystem", "Particle");
        CAP.particle = Pa, CAP.psType = TypeObj(P), CAP.flyType = TypeObj(F);
        CAP.fPs = FieldOff(F, "particleSystem"), CAP.fCurve = FieldOff(F, "effectOverTime"), CAP.fStrength = FieldOff(F, "strength"), CAP.fSpeed = FieldOff(F, "speed"), CAP.fVary = FieldOff(F, "timeVariation");
        CAP.mMain = FindMethod(P, "get_main", 0), CAP.mGet = FindMethod(P, "GetParticles", 1), CAP.mSet = FindMethod(P, "SetParticles", 2), CAP.mTime = FindMethod(P, "get_time", 0);
        CAP.mEnable = FindMethod(B, "set_enabled", 1), CAP.mCurve = FindMethod(Cu, "Evaluate", 1);
        if (Ma && G && Pa) {
            CAP.mSpace = FindMethod(Ma, "get_simulationSpace", 0), CAP.mSetSpace = FindMethod(Ma, "set_simulationSpace", 1), CAP.mSetColor = FindMethod(Ma, "set_startColor", 1);
            CAP.mMost = FindMethod(Ma, "get_maxParticles", 0), CAP.mLong = FindMethod(Ma, "get_duration", 0), CAP.mGradient = FindMethodP(G, ".ctor", 1, 0, "UnityEngine.Color");
            CAP.pPos = in(Pa, "m_Position"), CAP.pVel = in(Pa, "m_Velocity"), CAP.pSize = in(Pa, "m_StartSize"), CAP.pStride = in(Pa, "m_Flags") + 4, CAP.gradient = in(G, "m_ColorMax") + 16;
        }
        CAP.cloud = CAP.fPs && CAP.fCurve && CAP.fStrength && CAP.fSpeed && CAP.fVary && CAP.color && CAP.mMain && CAP.mGet && CAP.mSet && CAP.mTime && CAP.mEnable && CAP.mCurve && CAP.mSpace && CAP.mSetSpace &&
                    CAP.mSetColor && CAP.mMost && CAP.mLong && CAP.mGradient && CAP.pPos < 0x200 && CAP.pVel < 0x200 && CAP.pSize < 0x200 && CAP.pStride < 0x200 && CAP.gradient <= 0x40;
    }
    if (CAP.ok) SwapMethodPtr(up, (void*)hk_CapUpdate, (void**)&orig_CapUpdate);
    LOG("a friend's power-up capsule bursts here too: %s (152)", !CAP.ok ? "missing" : CAP.cloud ? "available" : "its shards only");
}

template <class T> static T CapGet(const MethodInfo* m, void* self, void** a, T none, const char* what) {  // a number out of the box the engine puts it in
    Il2CppObject* o = SafeInvoke(m, self, a, what);
    return o ? *(T*)((char*)o + 0x10) : none;
}
static void CapsuleCloud(Il2CppObject* cap, Vec3 at, Quat rot, int hand) {
    Il2CppObject* def = RefAt(cap, CAP.vfx);
    void* a[2] = {&at, &rot};
    Il2CppObject* go = CAP.cloud && UAlive(def) ? SafeInvoke(CAP.mShow, def, a, "a capsule's cloud") : nullptr;
    if (!UAlive(go)) return;
    char look[0x40] = {};
    void* c[1] = {(char*)cap + CAP.color};
    SafeInvoke(CAP.mGradient, look, c, "a capsule's colour");
    if (char* l = (char*)GetComponentsDeep(go, CAP.psType))
        for (int i = 0, n = *(int*)(l + 0x18); i < n && i < 32; i++) {
            Il2CppObject* ps = ((Il2CppObject**)(l + 0x20))[i];
            Il2CppObject* main = UAlive(ps) ? SafeInvoke(CAP.mMain, ps, nullptr, "a cloud's settings") : nullptr;
            if (!main) continue;
            void *self = (char*)main + 0x10, *g[1] = {look};
            SafeInvoke(CAP.mSetColor, self, g, "colouring a cloud");
            int world = 1;  // it goes along with this game's player when they move: not the friend's
            void* s[1] = {&world};
            if (CapGet<int>(CAP.mSpace, self, nullptr, 1, "where a cloud moves") == 2) SafeInvoke(CAP.mSetSpace, self, s, "where a cloud moves");
        }
    if (char* l = (char*)GetComponentsDeep(go, CAP.flyType))
        for (int i = 0, n = *(int*)(l + 0x18); i < n && i < 4 && g_capClouds.size() < 16; i++) {
            Il2CppObject* fly = ((Il2CppObject**)(l + 0x20))[i];
            Il2CppObject* ps = UAlive(fly) ? RefAt(fly, CAP.fPs) : nullptr;
            if (!UAlive(fly)) continue;
            bool on = false;
            void* e[1] = {&on};
            SafeInvoke(CAP.mEnable, fly, e, "a cloud that flies to a hand");  // it would fly to yours
            Il2CppObject* main = UAlive(ps) ? SafeInvoke(CAP.mMain, ps, nullptr, "a cloud's settings") : nullptr;
            const int most = main ? std::min(CapGet<int>(CAP.mMost, (char*)main + 0x10, nullptr, 0, "a cloud's size"), 1000) : 0;
            void* buf = most > 0 ? il2cpp_array_new(CAP.particle, most) : nullptr;
            if (buf) g_capClouds.push_back({il2cpp_gchandle_new(fly, false), il2cpp_gchandle_new((Il2CppObject*)buf, false), most, NowSec(), (uint8_t)g_who, (uint8_t)hand});
        }
}
// The friend's item went because they crushed it: before the copy goes
static void CapsuleGone(const NetItem& n, int hand) {
    if (!CAP.ok || hand < 1 || hand > 2 || n.lookalike || n.stored || !CopyAlive(n) || g_friendHidden) return;
    Il2CppObject* cap = GetComponent(KeyGo(n.key), CAP.type);
    Il2CppObject* t = UAlive(cap) ? CallObj0(H.mCompTransform, cap) : nullptr;
    if (!UAlive(t)) return;
    const Pose p = ReadPose(t);
    const Quat rot = {p.qx, p.qy, p.qz, p.qw};
    int shown = 0;
    char* l = (char*)RefAt(cap, CAP.shards);
    for (int i = 0, k = l ? *(int*)(l + 0x18) : 0; i < k && i < 32; i++) {
        const char* s = l + 0x20 + i * CAP.sSize;
        Il2CppObject* def = *(Il2CppObject**)(s + CAP.sVfx);
        if (!UAlive(def)) continue;
        Pose own;
        memcpy(&own, s + CAP.sPose, sizeof(own));
        const Pose w = PoseMul(p, own);
        Vec3 at = {w.px, w.py, w.pz};
        Quat turn = {w.qx, w.qy, w.qz, w.qw};
        void* a[2] = {&at, &turn};
        Il2CppObject* go = SafeInvoke(CAP.mShow, def, a, "a capsule's shard");
        Il2CppObject* rb = UAlive(go) ? GetComponent(go, CAP.rbType) : nullptr;
        if (UAlive(go)) shown++;
        if (!UAlive(rb)) continue;
        auto thrown = [&](size_t base, size_t rnd) {
            Vec3 v, r;
            memcpy(&v, s + base, 12), memcpy(&r, s + rnd, 12);
            auto some = [] { return (float)rand() / (float)RAND_MAX * 2 - 1; };
            return QRot(rot, {v.x + r.x * some(), v.y + r.y * some(), v.z + r.z * some()});
        };
        Vec3 v = thrown(CAP.sVel, CAP.sRndVel), spin = thrown(CAP.sSpin, CAP.sRndSpin);
        void *b[1] = {&v}, *c[1] = {&spin};
        if (H.mRbLinVel) SafeInvoke(H.mRbLinVel, rb, b, "a shard flies");
        if (H.mRbAngVel) SafeInvoke(H.mRbAngVel, rb, c, "a shard turns");
    }
    const size_t clouds = g_capClouds.size();
    CapsuleCloud(cap, {p.px, p.py, p.pz}, rot, hand);
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("your friend crushed %s: it bursts here too, %d shard(s), %s (152)", NN(n), shown, g_capClouds.size() > clouds ? "its cloud flies to their hand" : "no cloud that flies");
}
// The pull to the hand, as ParticlesFlyToHands.LateUpdate has it
static void CapsulesFrame(double now) {
    if (!CAP.tried && NA.ok) ResolveCapsules();
    static double last = 0;
    const float dt = fminf((float)(now - last), 0.05f);
    last = now;
    for (size_t i = 0; i < g_capClouds.size();) {
        CapCloud& c = g_capClouds[i];
        Il2CppObject *fly = il2cpp_gchandle_get_target(c.fly), *buf = il2cpp_gchandle_get_target(c.buf);
        Il2CppObject *ps = UAlive(fly) ? RefAt(fly, CAP.fPs) : nullptr, *curve = UAlive(fly) ? RefAt(fly, CAP.fCurve) : nullptr;
        if (!UAlive(ps) || !curve || !buf || now - c.at > 10) {
            il2cpp_gchandle_free(c.fly), il2cpp_gchandle_free(c.buf);
            g_capClouds.erase(g_capClouds.begin() + i);
            continue;
        }
        i++;
        Il2CppObject* main = SafeInvoke(CAP.mMain, ps, nullptr, "a cloud's settings");
        const float lasts = main ? CapGet<float>(CAP.mLong, (char*)main + 0x10, nullptr, 0, "how long a cloud lasts") : 0, t = lasts > 0 ? CapGet<float>(CAP.mTime, ps, nullptr, 0, "how old a cloud is") / lasts : 1;
        void* g[1] = {buf};
        int n = std::min(CapGet<int>(CAP.mGet, ps, g, 0, "a cloud's bits"), c.buf_n);
        if (n <= 0) continue;
        Who who(c.who);
        const Pose& h = g_smooth[c.hand];
        const float strength = FloatAt(fly, CAP.fStrength), speed = FloatAt(fly, CAP.fSpeed), vary = FloatAt(fly, CAP.fVary);
        float pull[8];  // each bit starts a little later than the last; the game draws a number for each
        for (int k = 0; k < 8; k++) {
            const float late = vary > 0 ? vary * k / 8.1f : 0;
            float x = late < 1 ? fminf(fmaxf((t - late) / (1 - late), 0), 1) : 0;
            void* a[1] = {&x};
            pull[k] = fminf(fmaxf(CapGet<float>(CAP.mCurve, curve, a, 0, "how strongly a cloud is pulled") * dt * strength, 0), 1);
        }
        for (int k = 0; k < n; k++) {
            char* q = (char*)buf + 0x20 + k * CAP.pStride;
            Vec3 &at = *(Vec3*)(q + CAP.pPos), &v = *(Vec3*)(q + CAP.pVel), &size = *(Vec3*)(q + CAP.pSize);
            const Vec3 d = {h.px - at.x, h.py - at.y, h.pz - at.z};
            const float far = sqrtf(Len2(d)), f = pull[k % 8];
            if (far < 0.05f) { size = {0, 0, 0}; continue; }  // there: gone
            v.x += (d.x / far * speed - v.x) * f, v.y += (d.y / far * speed - v.y) * f, v.z += (d.z / far * speed - v.z) * f;
        }
        void* s[2] = {buf, &n};
        SafeInvoke(CAP.mSet, ps, s, "a cloud's bits");
    }
}
