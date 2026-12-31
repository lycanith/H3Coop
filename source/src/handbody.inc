// ==== both players are solid ====
// The friend's hands, and the bodies of both players, as solid things of the game's physics in both games
// The hands

struct SolidBox { Pin go, rb, tr, col; GcHandle keep = 0; };
struct HandBody : SolidBox {
    SolidWay way;
    bool on = false;          // solid just now
    bool away = true;         // switched off altogether
    bool hop = false;         // it jumped there (HopStep): not solid for a moment
    double busyAt = -1e9;     // it held something then
    double leftAt = 0;        // it was on a part of what you hold: until it's out of there
    bool waited = false;      // for the log
    float glue = 0;
    Pose last = {};
};
static PerFriend<HandBody[2]> g_handBodyOf;
#define g_handBody g_handBodyOf[g_who]  // left, right
static PerFriend<double> g_handsSeenOf(-1e9);
#define g_handsSeen g_handsSeenOf[g_who]  // when they were drawn last
struct SolidBody {
    SolidBox box[kParts];     // lowest first
    SolidWay part[kParts];
    SolidState state;
    BodyWay way;
    Pose want[kParts];
    bool have = false;        // want is of the last step
    bool awake = false;       // its boxes are there
    bool on = false;
    float far = 0;            // m the furthest part is off
    Vec3 caughtAt = {};
    int touch = 0;
    double onAt = 0;
};
template <class T> struct TheirsAndMine {  // [0]: the friend's (g_who), [1]: your own
    PerFriend<T> theirs;
    T mine;
    T& operator[](int k) { return k ? mine : theirs[g_who]; }
};
static TheirsAndMine<SolidBody> g_solid;
static TheirsAndMine<HopSeen> g_hop;
// What the game looks at with a saved mask: none of the ones read has a layer above 19, but not all were read
static const struct { const char *space, *cls, *field[3]; } kMasks[] = {
    {"Footlong", "InteractionHand", {"hoverMask", "storageHoverMask", "distanceGrabBlockingMask"}}, {"Footlong", "HandCollider", {}},  // its own: HandMask
    {"Footlong", "Player", {"_lookAtLayers"}}, {"Footlong", "TeleportArc", {"teleportMask", "blockingMask", "hitMask"}},
    {"Footlong", "AIManager", {"environmentLayerMask", "friendlyFireLayerMask"}}, {"", "Audio", {"_occlusionLayerMask"}}};
static const int kMaskKinds = sizeof(kMasks) / sizeof(kMasks[0]);
static struct {
    bool tried = false, ok = false, bodies = false, noHands = false;
    const MethodInfo *mAdd = nullptr, *mSize = nullptr, *mCenter = nullptr, *mSoft = nullptr, *mHard = nullptr, *mScale = nullptr, *mFreeze = nullptr, *mShapeOn = nullptr;
    void (*meets)(void*, uint32_t*) = nullptr, (*meetsAsk)(void*, uint32_t*) = nullptr;  // Collider.includeLayers, the engine's own (its C# side was left out of the game)
    bool meetsTried = false;
    Il2CppObject *rbType = nullptr, *laserType = nullptr;
    Il2CppClass* laser = nullptr;
    Il2CppClass* maskClass[kMaskKinds] = {};
    size_t offMask = 0, offPalm = 0, offFinger = 0, offHolding = 0, offClear = 0, offWrist = 0, offChar = 0, offMotor = 0, offMeets = 0, offLinkCol = 0;
    Pose rel[2] = {};         // the palm's middle, as the hand is drawn
    double tryAt = 0;
} HB;
static bool HandBodyOn() {
    static int off = -1;
    if (off < 0 || TEST_SWITCH("HELD_TEST")) off = TEST_SWITCH("HANDBODY_OFF");
    return !off && g_cfg.handBody && TrackOn() && g_solidLayers && HB.bodies && !HB.noHands;
}
static bool SolidBodyOn() {
    static int off = -1;
    if (off < 0 || TEST_SWITCH("HELD_TEST")) off = TEST_SWITCH("SOLIDBODY_OFF");
    return !off && g_cfg.ghostSolid && TrackOn() && g_solidLayers && HB.bodies;
}
static void ResolveHandBody() {
    if (HB.tried) return;
    HB.tried = true;
    if (Il2CppClass* C = FindClass("Footlong", "HandCollider")) {
        HB.offMask = FieldOff(C, "collisionMask"), HB.offPalm = FieldOff(C, "palmCol"), HB.offFinger = FieldOff(C, "fingerCol");
        HB.offHolding = FieldOff(C, "isHoldingObject"), HB.offClear = FieldOff(C, "waitingForClear"), HB.offWrist = FieldOff(C, "isUsingWristMenu");
    }
    if (Il2CppClass* B = FindClass("UnityEngine", "BoxCollider")) HB.mSize = FindMethod(B, "get_size", 0), HB.mCenter = FindMethod(B, "get_center", 0);
    if (Il2CppClass* C = FindClass("UnityEngine", "Collider")) HB.mShapeOn = FindMethod(C, "get_enabled", 0);
    if (U.GameObject) HB.mAdd = FindMethod(U.GameObject, "Internal_AddComponentWithType", 1);
    if (H.Rigidbody) {
        HB.rbType = TypeObj(H.Rigidbody), HB.mSoft = FindMethod(H.Rigidbody, "set_maxDepenetrationVelocity", 1), HB.mHard = FindMethod(H.Rigidbody, "set_collisionDetectionMode", 1);
        HB.mFreeze = FindMethod(H.Rigidbody, "set_freezeRotation", 1);
    }
    if (U.Transform) HB.mScale = FindMethod(U.Transform, "get_lossyScale", 0);
    if ((HB.laser = FindClass("Footlong", "LaserAttachment"))) HB.laserType = TypeObj(HB.laser);
    if (Il2CppClass* P = FindClass("Footlong", "Player")) HB.offChar = FieldOff(P, "_characterController");
    if (Il2CppClass* C = FindClass("Footlong", "RaycastCharacterController")) HB.offMotor = FieldOff(C, "_motor");
    if (Il2CppClass* Motor = FindClass("KinematicCharacterController", "KinematicCharacterMotor")) HB.offMeets = FieldOff(Motor, "CollidableLayers");
    if (Il2CppClass* L = FindClass("Footlong.AI", "SosigLink")) HB.offLinkCol = FieldOff(L, "collider");
    for (int k = 0; k < kMaskKinds; k++) HB.maskClass[k] = FindClass(kMasks[k].space, kMasks[k].cls);
    if (p_resolve_icall) {
        HB.meets = (void (*)(void*, uint32_t*))p_resolve_icall("UnityEngine.Collider::set_includeLayers_Injected");
        HB.meetsAsk = (void (*)(void*, uint32_t*))p_resolve_icall("UnityEngine.Collider::get_includeLayers_Injected");
        if (!HB.meetsAsk) HB.meets = nullptr;
    }
    const bool box = HF.ok && HB.mAdd && HB.rbType && U.mCreatePrimitive && U.mSetLocalScale && U.colliderType && H.mSetLayer && H.mRbDetect && U.mDontDestroyOnLoad && HB.mSoft && MethodPtr(HB.mSoft);
    HB.ok = box && HB.offPalm && NU.offHandCol && NU.offHandBody && HB.mSize && HB.mCenter && HB.mScale;
    if (HB.ok) for (const MethodInfo* m : {HB.mSize, HB.mCenter, HB.mScale, H.mSetLayer, H.mRbDetect, H.mSetRendEnabled}) HB.ok &= m && MethodPtr(m);
    HB.bodies = HB.ok;
    LOG("your friend's hands are real here: %s", !HB.ok ? "something missing, pictures as before" : HandBodyOn() ? "available" : "switched off, pictures as before");
    LOG("both players' bodies are solid: %s (0.46)", !HB.bodies ? "something missing, not solid" : SolidBodyOn() ? "available" : "switched off");
    LOG("bodies and empty hands push no items but what the other one holds; your own hands and enemies still meet them: %s (0.48)", HB.meets && HB.offPalm && HB.offFinger && HB.offLinkCol ? "yes" : "no, the engine's call is missing: they pass through too");
    if (!HB.offHolding || !HB.offClear || !HB.offWrist) LOG("whether your own hand is solid can't be read: your friend goes by what it holds");
}
static void MeetsTry(Il2CppObject* col) {  // on a box of the mod's own, once: does it do what it says?
    void* native = UAlive(col) ? *(void**)((char*)col + U.cachedPtrOffset) : nullptr;
    if (HB.meetsTried || !HB.meets || !native) return;
    HB.meetsTried = true;
    uint32_t to = 1u << kDogSolid, is = 0, none = 0;
    HB.meets(native, &to), HB.meetsAsk(native, &is), HB.meets(native, &none);
    if (is == to) return;
    HB.meets = nullptr;
    LOG("the engine doesn't take which layers a shape is to meet: your hands and enemies pass through both players' bodies (0.48)");
}
static bool MakeSolid(SolidBox& b, Vec3 size, float mass, int layer, float soft) {
    Il2CppObject* go = ((Il2CppObject * (*)(int, const MethodInfo*)) MethodPtr(U.mCreatePrimitive))(3, U.mCreatePrimitive);
    if (!UAlive(go)) return false;
    SetActive(go, false);
    void* a[1] = {HB.rbType};
    Il2CppObject *rb = SafeInvoke(HB.mAdd, go, a, "making a solid part of a player"), *tr = CallObj0(U.mGoGetTransform, go), *rend = GetComponent(go, U.rendererType), *col = GetComponent(go, U.colliderType);
    if (!UAlive(rb) || !UAlive(col)) return false;
    if (UAlive(rend)) SetOn(H.mSetRendEnabled, rend, false);
    ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(U.mSetLocalScale))(tr, size, U.mSetLocalScale);
    ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(U.mDontDestroyOnLoad))(go, U.mDontDestroyOnLoad);
    RbSetInt(H.mSetLayer, go, layer);
    RbSetFloat(HF.mSetMass, rb, mass);
    SetOn(HF.mSetGrav, rb, false), RbSetInt(HF.mSetInter, rb, 1), SetOn(H.mRbDetect, rb, false);
    RbSetFloat(HB.mSoft, rb, soft);               // eased out of what it's in, not thrown
    if (HB.mHard && MethodPtr(HB.mHard)) RbSetInt(HB.mHard, rb, 3);  // continuous, speculative: a quick one doesn't go through
    if (b.keep) il2cpp_gchandle_free(b.keep);
    MeetsTry(col);
    b.go = go, b.rb = rb, b.tr = tr, b.col = col, b.keep = il2cpp_gchandle_new(go, false);
    return true;
}
static bool MakeHandBodies() {  // after your own hands
    for (int h = 0; h < 2; h++) {
        HandBody& b = g_handBody[h];
        if (UAlive(b.rb)) continue;
        Il2CppObject *ih = HandOf(g_netPlayer, h), *hc = UAlive(ih) ? RefAt(ih, NU.offHandCol) : nullptr, *palm = UAlive(hc) ? RefAt(hc, HB.offPalm) : nullptr, *mine = UAlive(hc) ? RefAt(hc, NU.offHandBody) : nullptr;
        if (!UAlive(palm) || !UAlive(mine) || UAlive(g_held[h].vrb)) return false;
        Il2CppObject* pt = CallObj0(H.mCompTransform, palm);
        Pose at = ReadPose(pt), hand = ReadHandPose(g_netPlayer, h, h ? U.mPlayerRight : U.mPlayerLeft);
        if (HrLen({at.px - hand.px, at.py - hand.py, at.pz - hand.pz}) > 0.2f) return false;  // it's stopped by something just now
        Vec3 size = RbVec(HB.mSize, palm), mid = RbVec(HB.mCenter, palm), sc = RbVec(HB.mScale, pt);
        size = {fabsf(size.x * sc.x), fabsf(size.y * sc.y), fabsf(size.z * sc.z)}, mid = {mid.x * sc.x, mid.y * sc.y, mid.z * sc.z};
        if (!(size.x > 0.005f && size.y > 0.005f && size.z > 0.005f && HrLen(size) < 0.4f)) return HB.noHands = true, false;
        float mass = RbFloat(HF.mMass, mine);
        if (!(mass > 0.1f && mass < 4.f)) mass = 2.f;  // muscle meat makes yours heavier for a while
        const GcHandle had = b.keep;
        b = HandBody(), b.keep = had;
        if (!MakeSolid(b, size, mass, kDogHands, 2.f)) return HB.noHands = true, false;
        HB.rel[h] = PoseRel(hand, PoseMul(at, {mid.x, mid.y, mid.z, 0, 0, 0, 1}));
        LOG("your friend's %s hand is real here: %.0f x %.0f x %.0f mm, weighs %.2f, layer %d", h ? "right" : "left", size.x * 1000, size.y * 1000, size.z * 1000, mass, kDogHands);
    }
    return true;
}
static bool HandBusy(int h) {  // it holds something, or is on a part of something
    for (auto& n : g_net) if (Theirs(n) && n.kind == (h ? NK_RIGHT : NK_LEFT)) return true;
    for (auto& k : g_heldIn) if (k.id && (k.hands >> h & 1) && NowSec() - k.heard < 0.3) return true;
    return false;
}
static bool PartHandOn(int h);        // actions.inc
static bool PartnerHolding(int hand);  // partner.inc
static bool MyPuppet(int hand, uint32_t* gun);  // puppet.inc: this hand of yours is a real one on the friend's gun, in their game
#if !__has_include("puppet.inc")
static bool MyPuppet(int, uint32_t*) { return false; }
#endif
struct HandPass { uint32_t id = 0; double at = -1e9; bool finger = false; std::vector<GcHandle> mine, its; };
static HandPass g_handPass[2];  // yours (what for: HandPassFrame)
static PerFriend<HandPass[2]> g_theirPassOf;
#define g_theirPass g_theirPassOf[g_who]
// Yours, told to the friend: bit 0 the left one, bit 1 the right one
static int MyHandsSolid(Il2CppObject* player) {
    if (!HB.tried || !NU.offHandCol || !UAlive(player)) return 0;
    int bits = 0;
    for (int h = 0; h < 2; h++) {
        Il2CppObject *ih = HandOf(player, h), *hc = UAlive(ih) ? RefAt(ih, NU.offHandCol) : nullptr;
        if (!UAlive(hc) || PartnerHolding(h) || MyPuppet(h, nullptr) || UAlive(g_held[h].vrb)) continue;
        bool no = false;
        for (size_t off : {HB.offHolding, HB.offClear, HB.offWrist}) no |= off && *(bool*)((char*)hc + off);
        if (!no) bits |= (g_handPass[h].id ? 5 : 1) << h;
    }
    return bits;
}
static void HandStop(HandBody& b, bool away) {
    if (b.on && UAlive(b.go)) SetOn(H.mRbDetect, b.rb, false), RbSetVec(H.mRbLinVel, b.rb, {0, 0, 0}), RbSetVec(H.mRbAngVel, b.rb, {0, 0, 0});
    b.on = false;
    if (away && !b.away && UAlive(b.go)) SetActive(b.go, false), b.away = true;
}

// ==== who on layer 0 meets them after all ====

static const uint32_t kMeetsTheirs = 1u << kDogSolid, kMeetsMine = 1u << kMyBodyLayer;
static bool MeetsSet(Il2CppObject* col, uint32_t layers) {
    void* native = HB.meets && UAlive(col) ? *(void**)((char*)col + U.cachedPtrOffset) : nullptr;
    if (native) HB.meets(native, &layers);
    return native != nullptr;
}
// Some of a shape's layers, the others left as they are (a blade meets their body besides: PvpMeet)
static bool MeetsBits(Il2CppObject* col, uint32_t bits, bool on) {
    void* native = HB.meets && HB.meetsAsk && UAlive(col) ? *(void**)((char*)col + U.cachedPtrOffset) : nullptr;
    if (!native) return false;
    uint32_t is = 0;
    HB.meetsAsk(native, &is);
    uint32_t to = on ? is | bits : is & ~bits;
    if (to != is) HB.meets(native, &to);
    return true;
}
// The friend's empty hand pushes what you hold
static const float kPushedFrom = 0.15f;  // kg: a round weighs 0.10, a pistol's magazine 0.20
struct HeldMeet { uint32_t id = 0; std::vector<GcHandle> shapes; double at = 0; float most = 0; };
static HeldMeet g_heldMeets[2];  // as g_heldOut
static bool HandPushOn() {
    static const bool off = TEST_SWITCH("HANDPUSH_OFF");
    return !off && HandBodyOn();
}
static void HeldMeetsEnd(HeldMeet& m) {
    for (GcHandle g : m.shapes) MeetsBits(il2cpp_gchandle_get_target(g), 1u << kDogHands, false), il2cpp_gchandle_free(g);
    m = HeldMeet();
}
static bool InShapes(const std::vector<GcHandle>& shapes, Vec3 p, float by) {
    for (GcHandle g : shapes) {
        Il2CppObject* s = il2cpp_gchandle_get_target(g);
        if (!UAlive(s) || !BL.mClosest) continue;
        if (Vec3 at; ShapeNear(s, p, &at, "is their hand out of it") && Dist2(at, p) < by * by) return true;
    }
    return false;
}
static bool InWhatYouHold(Vec3 p, float by) { return InShapes(g_heldMeets[0].shapes, p, by) || InShapes(g_heldMeets[1].shapes, p, by); }

// ==== one hand on their gun, the other open beside it ====
static bool PieceOn(const char* off);     // partner.inc
static uint32_t PupPassGun(int h);        // puppet.inc: the gun your other hand is on
static uint32_t PuppetGunOf(int h);       // puppet.inc: what the friend's hand is a real one on
static bool ClipNatShape(uint32_t gun, Il2CppObject* shape);  // clipnat.inc
static bool HandPassOn() { return HB.ok && HB.offPalm && MM.mIgnore && MM.mTrigger && U.colliderType && BL.mClosest && PieceOn("HANDPASS_OFF"); }
static void HandPassSay(const std::vector<GcHandle>& a, const std::vector<GcHandle>& b, bool pass) {
    for (GcHandle x : a) for (GcHandle y : b) {
        Il2CppObject *p = il2cpp_gchandle_get_target(x), *q = il2cpp_gchandle_get_target(y);
        if (p == q || !UAlive(p) || !UAlive(q)) continue;
        void* v[3] = {p, q, &pass};
        SafeInvoke(MM.mIgnore, nullptr, v, "an open hand and the gun it goes through");
    }
}
static void HandPassEnd(HandPass& m) {
    if (!m.id) return;
    HandPassSay(m.mine, m.its, false);
    for (auto* l : {&m.mine, &m.its}) for (GcHandle& g : *l) FreeHandle(g);
    m = HandPass();
}
static bool ShapeIsOn(Il2CppObject* col) { return UAlive(col) && HB.mShapeOn && BoxedTrue(SafeInvoke(HB.mShapeOn, col, nullptr, "is the finger solid")); }
// id: what it's to go through now (0: nothing). a, b: the hand's shapes (b may be nullptr)
static void HandPassFrame(HandPass& m, uint32_t id, Il2CppObject* a, Il2CppObject* b, double now, const char* whose) {
    if (m.id && m.id != id) {
        NetItem* was = NetById(m.id);
        if (!id && was && UAlive(was->key) && UAlive(a) && InShapes(m.its, GetPos(CallObj0(H.mCompTransform, a)), 0.08f)) id = m.id;
        else HandPassEnd(m);
    }
    NetItem* n = id ? NetById(id) : nullptr;
    if (!n || !UAlive(n->key) || !UAlive(a)) return HandPassEnd(m);
    const bool fresh = !m.id, finger = ShapeIsOn(b);
    if (!fresh && now - m.at < 0.5 && !(finger && !m.finger)) return void(m.finger = finger);
    m.at = now, m.id = id, m.finger = finger;
    std::vector<GcHandle> mine, its, gone;  // made anew now and then: magazines and scopes come and go, and Unity forgets a pair when one of them was switched off
    for (Il2CppObject* c : {a, b}) if (UAlive(c)) mine.push_back(il2cpp_gchandle_new(c, false));
    for (Il2CppObject* s : SolidsOf(n->key, 60)) if (!n->mine && ClipNatShape(n->id, s)) continue; else its.push_back(il2cpp_gchandle_new(s, false));
    for (GcHandle g : m.its) {  // a magazine that dropped out of it is solid to the hand again
        bool in = false;
        for (GcHandle x : its) in |= il2cpp_gchandle_get_target(x) == il2cpp_gchandle_get_target(g);
        if (!in) gone.push_back(g);
    }
    HandPassSay(m.mine, gone, false);
    HandPassSay(mine, its, true);
    for (auto* l : {&m.mine, &m.its}) for (GcHandle& g : *l) FreeHandle(g);
    m.mine.swap(mine), m.its.swap(its);
    static int logs = 0;
    if (fresh && LogMore(logs, 30)) NLOG("%s open hand goes through %s, where the other hand is, and through nothing else: %d shape(s) (120)", whose, NN(*n), (int)m.its.size());
}
// In the game the gun, the magazine and the hand on it are one body and let each other through
static uint32_t MagHandGun(int hand);  // magpalm.inc
static uint32_t ReachesGun(int hand, double now);  // gamegrip.inc
static uint32_t g_liesOn[2] = {};  // slots.inc: laid on this hand of yours, which holds it up
static void MyHandPasses(double now) {
    for (int h = 0; h < 2; h++) {
        if (g_liesOn[h]) {
            const NetItem* n = NetById(g_liesOn[h]);
            if (n && n->mine && !n->heldLocal && n->kind == NK_WORLD) {
                if (g_handPass[h].id) HandPassEnd(g_handPass[h]);
                continue;
            }
            g_liesOn[h] = 0;
        }
        const uint32_t in = HandPassOn() && UAlive(g_netPlayer) ? MagHandGun(h) : 0, pup = in || !HandPassOn() || !UAlive(g_netPlayer) ? in : PupPassGun(h), id = pup || !HandPassOn() || !UAlive(g_netPlayer) ? pup : ReachesGun(h, now);
        if (!id && !g_handPass[h].id) continue;
        Il2CppObject *ih = UAlive(g_netPlayer) ? HandOf(g_netPlayer, h) : nullptr, *hc = UAlive(ih) && NU.offHandCol ? RefAt(ih, NU.offHandCol) : nullptr;
        HandPassFrame(g_handPass[h], id, UAlive(hc) ? RefAt(hc, HB.offPalm) : nullptr, UAlive(hc) && HB.offFinger ? RefAt(hc, HB.offFinger) : nullptr, now, "your");
    }
}
static void HandPassStep(int h) {  // the game has just switched the finger's shape on, in this step: the pair is forgotten
    HandPass& m = g_handPass[h];
    if (!m.id || m.finger || m.mine.size() < 2 || !ShapeIsOn(il2cpp_gchandle_get_target(m.mine[1]))) return;
    m.finger = true;
    HandPassSay(m.mine, m.its, true);
}
static void HeldMeets(double now) {
    static double at = 0;
    if (!HB.meets || !HB.meetsTried || now - at < 0.1) return;
    at = now;
    for (int h = 0; h < 2; h++) {
        HeldMeet& m = g_heldMeets[h];
        const HeldOut& o = g_heldOut[h];
        const uint32_t id = o.id && o.mass >= kPushedFrom && HandPushOn() && PeerLive() ? o.id : 0;
        if (m.id && m.id != id) HeldMeetsEnd(m);
        NetItem* n = id ? NetById(id) : nullptr;
        if (!n || !UAlive(n->key)) continue;
        if (AnyFriend([] { return g_handBody[0].on || g_handBody[1].on; })) {
            const bool touch = AnyFriend([] { return (g_handBody[0].on && g_handBody[0].way.touch) || (g_handBody[1].on && g_handBody[1].way.touch); });
            const float off = HrLen({o.last.is.px - o.last.want.px, o.last.is.py - o.last.want.py, o.last.is.pz - o.last.want.pz});
            static int logs = 0;
            if (touch && o.have && off > 0.03f && off > m.most * 1.5f && LogMore(logs, 40)) { m.most = off; NLOG("your friend's open hand is stopped by something while your %s is %.0f mm off where you hold it: pushed (133)", NN(*n), off * 1000); }
        }
        if (m.id && now - m.at < 0.5) continue;  // again now and then: magazines and scopes come and go
        m.at = now;
        std::vector<GcHandle> was;
        was.swap(m.shapes);
        Il2CppObject *group = CompoundOf(n->key), *go = KeyGo(group ? group : n->key);
        void* arr = UAlive(go) && U.colliderType ? GetComponentsDeep(go, U.colliderType) : nullptr;
        for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && m.shapes.size() < 60; i++) {
            Il2CppObject* s = (Il2CppObject*)ArrayAt(arr, i);
            if (!UAlive(s) || (MM.mTrigger && BoxedTrue(SafeInvoke(MM.mTrigger, s, nullptr, "looking at a collider")))) continue;
            if (MeetsBits(s, 1u << kDogHands, true)) m.shapes.push_back(il2cpp_gchandle_new(s, false));
        }
        for (GcHandle g : was) {  // no longer a part of it: a magazine that dropped out
            Il2CppObject* s = il2cpp_gchandle_get_target(g);
            bool in = false;
            for (GcHandle x : m.shapes) in |= il2cpp_gchandle_get_target(x) == s;
            if (!in) MeetsBits(s, 1u << kDogHands, false);
            il2cpp_gchandle_free(g);
        }
        static int logs = 0;
        if (!m.id && LogMore(logs, 10)) LOG("your friend's empty hand can push your %s: %d shape(s) (133)", NN(*n), (int)m.shapes.size());
        m.id = id;
    }
}
// "your hands just phase right through other players, while your gun does not"
static const uint32_t kHandStops = 1u << kDogSolid | 1u << kDogHands | 1u << kHitLayer | 1u << kFleshLayer;
// Your hand met those
static bool BodiesReal();  // pvp.inc
static uint32_t HandStopsNow() { return PieceOn("HANDSHAPE_OFF") && BodiesReal() ? kHandStops & ~(1u << kHitLayer) : kHandStops; }
static void HandMask(Il2CppObject* hc) {
    if (!HB.offMask || !UAlive(hc) || !PieceOn("HANDMASK_OFF")) return;
    uint32_t& mask = *(uint32_t*)((char*)hc + HB.offMask);
    const uint32_t to = (mask & ~(1u << kMyBodyLayer | 1u << kDogLayer | 1u << kHitLayer)) | HandStopsNow();
    if (mask == to) return;
    static int logs = 0;
    if (LogMore(logs, 10)) LOG("your hand looks for your friends' bodies now, as it does for Sosigs and walls (%08x, was %08x): they stop it (133)", to, mask);
    mask = to;
}
static void MeetsFrame(double now) {
    static Pin mine[4];  // your hands' shapes that were told
    static double at = 0;
    if (!HB.meets || !HB.meetsTried || now - at < 0.1) return;
    at = now;
    static uint32_t stopsWas = 0;
    const uint32_t stops = HandStopsNow();
    if (stops != stopsWas) for (auto& m : mine) m = nullptr;
    stopsWas = stops;
    for (int h = 0; h < 2 && g_netPlayer; h++) {
        Il2CppObject *ih = HandOf(g_netPlayer, h), *hc = UAlive(ih) ? RefAt(ih, NU.offHandCol) : nullptr;
        HandMask(hc);
        for (int f = 0; f < 2; f++) {
            Il2CppObject* c = UAlive(hc) ? RefAt(hc, f ? HB.offFinger : HB.offPalm) : nullptr;
            if (UAlive(c) && !(mine[h * 2 + f] == c) && MeetsSet(c, stops)) mine[h * 2 + f] = c;
        }
    }
    static const bool off = TEST_SWITCH("BODYSOSIG_OFF");
    const uint32_t both = IsHost() && !off && SolidBodyOn() ? kMeetsTheirs | kMeetsMine : 0;
    static int logs = 0;
    for (auto& e : g_enemies) {
        if (!HB.offLinkCol || !Alive(e.sosig)) continue;
        const uint32_t to = both & ~((now - e.gripMineAt < 0.5 ? kMeetsMine : 0) | (now - e.gripAt < 0.5 ? kMeetsTheirs : 0));
        if (e.bodyMeets == to) continue;
        Il2CppObject* body = SosigBodyOf(e.sosig);
        int parts = 0;
        for (uint32_t i = 0; Alive(body) && i < 8; i++)
            if (Il2CppObject* l = BodyLink(body, i)) if (UAlive(l)) parts += MeetsSet(RefAt(l, HB.offLinkCol), to);
        if (!parts) continue;
        if (LogMore(logs, 6)) LOG("an enemy's %d parts %s (0.48)", parts, to == both && to ? "are pushed by both players' bodies" : to ? "pass through the body of whoever holds it" : "pass through both players' bodies: the host's game leads it");
        e.bodyMeets = to;
    }
}

// ==== the bodies ====

static void ForgetIn(Il2CppObject* o, Il2CppClass* C, const char* cls, const char* field) {
    const uint32_t ours = 1u << kMyBodyLayer | 1u << kDogHands | 1u << kDogSolid | 1u << kDogLayer | 1u << kHitLayer | 1u << kFleshLayer;
    const size_t off = C && field && UAlive(o) ? FieldOff(C, field) : 0;
    uint32_t* v = off ? (uint32_t*)((char*)o + off) : nullptr;
    if (!v || !(*v & ours)) return;
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("%s.%s looked for the layers of solid players (%08x): it doesn't any more (0.46)", cls, field, *v);
    *v &= ~ours;
}
// An explosion, before it goes off
static void BlastForget(Il2CppObject* blast, bool frag) {
    static Il2CppClass* C[2] = {};
    if (!g_solidLayers) return;
    const char* cls = frag ? "FragExplosion" : "ForceExplosion";
    if (!C[frag]) C[frag] = FindClass("Footlong", cls);
    ForgetIn(blast, C[frag], cls, frag ? "virtualFragmentLayerMask" : "forceLayerMask");
}
// The laser on a gun looks with a mask of its own
static void LaserForget(Il2CppObject* go) {
    void* arr = HB.laserType && UAlive(go) ? GetComponentsDeep(go, HB.laserType) : nullptr;
    for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && i < 4; i++) ForgetIn((Il2CppObject*)ArrayAt(arr, i), HB.laser, "LaserAttachment", "laserMask");
}
static void LasersFrame(double now) {
    static std::unordered_map<uint32_t, const void*> seen;  // which object it was: a copy may be made anew
    static double at = 0;
    if (!HB.laserType || now - at < 0.1) return;
    at = now;
    if (seen.size() > 1000) seen.clear();
    for (auto& n : g_net) {
        if (!UAlive(n.key) || n.lookalike || !(n.mine ? KeptHere(n) : KeptByPeer(n))) continue;
        const void*& was = seen[n.id];
        const void* is = (Il2CppObject*)n.key;
        if (was == is) continue;
        was = is;
        LaserForget(KeyGo(n.key));
        return;
    }
}
static bool SearchTurn();          // world.inc: one search of the scene a frame
static const int kMaskScene = 4;   // the ones before it hang on the player
static bool MasksForget(int kind) {  // one kind a frame; false: that was the last one
    auto& m = kMasks[kind];
    Il2CppClass* C = HB.maskClass[kind];
    static Il2CppObject* types[kMaskKinds] = {};
    if (C && !types[kind]) types[kind] = TypeObj(C);
    Il2CppObject* type = types[kind];
    std::vector<Il2CppObject*> all;
    if (C && kind < kMaskScene) {
        void* arr = GetComponentsDeep(CallObj0(H.mCompGameObject, g_netPlayer), type);
        for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c; i++) all.push_back((Il2CppObject*)ArrayAt(arr, i));
    } else if (C && H.mFindByType) {
        all = AllOf(type, false);
    }
    for (Il2CppObject* o : all)
        for (const char* f : m.field) ForgetIn(o, C, m.cls, f);
    return kind + 1 < kMaskKinds;
}
static void MoverPasses(double now) {  // a player that woke up before the layers were set would walk into the friend's body
    static Pin was;
    static double masksAt = 0;
    if (!g_solidLayers || !g_netPlayer) return;
    static int kind = 0;
    if (masksAt > 0 && now > masksAt && (kind < kMaskScene || SearchTurn()) && !MasksForget(kind++)) masksAt = 0;
    if (was == g_netPlayer) return;
    was = g_netPlayer, masksAt = now + 2.0, kind = 0;  // when all of the level is there
    Il2CppObject *who = RefAt(g_netPlayer, HB.offChar), *motor = UAlive(who) ? RefAt(who, HB.offMotor) : nullptr;
    if (!UAlive(motor) || !HB.offMeets) return;
    uint32_t& meets = *(uint32_t*)((char*)motor + HB.offMeets);
    const uint32_t ours = 1u << kMyBodyLayer | 1u << kDogHands | 1u << kDogSolid | 1u << kDogLayer | 1u << kHitLayer | 1u << kFleshLayer;
    if (meets & ours) LOG("your way of moving still met the layers of your friend's body: it doesn't any more (0.46)");
    meets &= ~ours;
}
static const char* SolidWhyNot(int k) {
    if (!SolidBodyOn()) return "switched off";
    if (!PeerLive() || g_track.pace < 0) return "nobody there";
    if (NowSec() - g_handsSeen > 0.2) return "your friend isn't shown";
    if (AtScoreboard()) return "the scoreboard";
    if (k ? g_localGrinding || g_localPressed : g_dogGrinds || (g_remote.flags & 12)) return "in a tube";
    if (!(k ? g_myFloor == g_myFloor : g_dogFloor == g_dogFloor)) return "no floor known";
    return nullptr;
}
// Only the transform had been put there, and the physics put an interpolated body back where it had it
static void SolidPut(Il2CppObject* rb, Il2CppObject* tr, Vec3 p, Quat q) {
    SetPosRot(tr, p, q);
    if (!H.mRbSetPos || !H.mRbSetRot || !MethodPtr(H.mRbSetPos) || !MethodPtr(H.mRbSetRot) || !PieceOn("BODYPUT_OFF")) return;
    ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbSetPos))(rb, p, H.mRbSetPos), ((void (*)(Il2CppObject*, Quat, const MethodInfo*))MethodPtr(H.mRbSetRot))(rb, q, H.mRbSetRot);
}
static void SolidDetect(SolidBody& b, bool on) {
    for (int i = 0; i < kParts; i++) {
        SolidBox& x = b.box[i];
        if (!UAlive(x.rb) || !UAlive(x.tr)) continue;
        if (on) SolidPut(x.rb, x.tr, HeldPos(b.want[i]), {0, 0, 0, 1});
        RbSetVec(H.mRbLinVel, x.rb, {0, 0, 0}), RbSetVec(H.mRbAngVel, x.rb, {0, 0, 0});
        SetOn(H.mRbDetect, x.rb, on);
        b.part[i] = SolidWay();
    }
    b.on = on, b.touch = 0, b.far = 0;
}
static void SolidSleep(SolidBody& b) {
    if (!b.awake) return;
    if (b.on) SolidDetect(b, false);
    for (auto& x : b.box) if (UAlive(x.go)) SetActive(x.go, false);
    b.awake = false, b.have = false, b.way = BodyWay(), b.state = SolidState();
}
static void SolidTell(int k, bool on, const char* why) {
    static int logs = 0;
    if (LogMore(logs, 60)) LOG("%s body is %s: %s (0.46)", k ? "your own" : "your friend's", on ? "solid" : "quiet", why);
}
static void SolidOne(int k, float dt, double now) {
    SolidBody& b = g_solid[k];
    if (b.awake) for (auto& x : b.box) if (!UAlive(x.rb)) { SolidSleep(b); break; }  // the game destroyed one: made anew
    {
        if (const char* why = SolidWhyNot(k)) {
            if (b.on) SolidTell(k, false, why);
            return SolidSleep(b);
        }
        if (!b.awake) {
            for (auto& x : b.box)
                if (!UAlive(x.rb)) {
                    const GcHandle had = x.keep;
                    x = SolidBox(), x.keep = had;
                    if (!MakeSolid(x, {kPartWide, kPartHigh, kPartWide}, kPartMass, k ? kMyBodyLayer : kDogSolid, 1.f)) { HB.bodies = false; return; }
                    if (HB.mFreeze && MethodPtr(HB.mFreeze)) SetOn(HB.mFreeze, x.rb, true);
                }
            for (auto& x : b.box) SetActive(x.go, true), SetOn(H.mRbDetect, x.rb, false);
            b.awake = true;
        }
        const Vec3 at = HeldPos(b.want[0]), went = HrAdd(at, b.caughtAt, -1.f);
        const bool was = b.on, caught = SolidStep(b.state, b.have, b.on ? b.far : 0, dt, HrLen({went.x, 0, went.z}));
        if (caught) b.caughtAt = at;
        if (b.state.on == was) return;
        SolidDetect(b, b.state.on);
        if (b.on) b.onAt = now;
        SolidTell(k, b.on, b.on ? "it stands free" : caught ? "caught on something, let go for a while" : "no room for it (lying down), or just placed");
    }
}
static void SolidGives(float dt) {  // the drawn body goes along
    for (int i = 0; i < kParts; i++) {
        Vec3 to = {0, 0, 0};
        SolidBody& b = g_solid[0];
        if (b.on && b.have && UAlive(b.box[i].tr)) to = HrMost(HrAdd(GetPos(b.box[i].tr), HeldPos(b.want[i]), -1.f), 0.3f), to.y = 0;
        if (HrLen(to) < 0.01f) to = {0, 0, 0};
        g_dogGive[i] = HrAdd(g_dogGive[i], HrAdd(to, g_dogGive[i], -1.f), 1 - expf(-25.f * dt));
    }
}
static void SolidFrame(double now, float dt) {
    SolidOne(1, dt, now);
    EachFriend([&] { SolidOne(0, dt, now), SolidGives(dt); });
    MeetsFrame(now), LasersFrame(now);
}
// ==== in every frame, and in every step ====

static void TheirHandsFrame(double now);

static void HandBodyFrame(double now) {  // after HeldFrame
    static double last = 0;
    const float dt = (float)fmin(0.1, fmax(0.0, now - last));
    last = now;
    ResolveHandBody();
    if (!HB.ok) return;
    MoverPasses(now);
    HeldMeets(now);
    MyHandPasses(now);
    SolidFrame(now, dt);
    EachFriend([&] { TheirHandsFrame(now); });
}
static void TheirHandsFrame(double now) {
    if (!HandBodyOn() || now - g_handsSeen > 0.2 || g_track.pace < 0 || !PeerLive()) {
        for (auto& b : g_handBody) HandStop(b, true);
        for (auto& m : g_theirPass) HandPassEnd(m);
        return;
    }
    if (!UAlive(g_handBody[0].rb) || !UAlive(g_handBody[1].rb)) {
        if (now < HB.tryAt || !g_netPlayer) return;
        HB.tryAt = now + 0.5;
        if (!MakeHandBodies()) return;
    }
    for (int h = 0; h < 2; h++) {
        HandBody& b = g_handBody[h];
        const bool goes = HandPassOn() && g_remote.flags >> (6 + h) & 1;  // through what you hold, where their other hand is
        if (goes || g_theirPass[h].id) {
            uint32_t id = 0;
            const uint32_t on = goes ? PuppetGunOf(1 - h) : 0;
            for (auto& m : g_heldMeets) if (goes && m.id && (!id || m.id == on)) id = m.id;
            HandPassFrame(g_theirPass[h], id, b.col, nullptr, now, "your friend's");
        }
        if (HandBusy(h) || PartHandOn(h) || b.hop || !(g_remote.flags >> (4 + h) & 1)) b.busyAt = now, b.hop = false;
        // Solid again while it's still in the gun it let go of, it would throw the gun out of your grip (4 of 0.56)
        if (PartHandOn(h) || HandBusy(h)) b.leftAt = now;  // or on a magazine it just let go of there
        else if (b.leftAt > 0 && now - b.busyAt <= 0.3 && now - b.leftAt < 4 && !g_theirPass[h].id && !TEST_SWITCH("HANDCLEAR_OFF")) {
            const Pose hp = PoseMul(g_smooth[1 + h], HB.rel[h]);
            static int logs = 0;
            if (now - b.busyAt > 0.2 && InWhatYouHold({hp.px, hp.py + GhostLift(), hp.pz}, 0.06f)) b.busyAt = now - 0.1, b.waited = true;
            else if (b.waited && now - b.busyAt > 0.2 && LogMore(logs, 20)) b.waited = false, LOG("your friend's %s hand was still in what you hold after letting go: solid again only now, %.2f s later (133)", h ? "right" : "left", now - b.leftAt);
        } else b.leftAt = 0;
        const bool on = now - b.busyAt > 0.3;
        if (on == b.on) continue;
        if (!on) { HandStop(b, false); continue; }
        Pose at = PoseMul(g_smooth[1 + h], HB.rel[h]);
        at.py += GhostLift();
        b.on = true, b.way = SolidWay();
        if (b.away) SetActive(b.go, true), b.away = false;
        SolidPut(b.rb, b.tr, {at.px, at.py, at.pz}, {at.qx, at.qy, at.qz, at.qw});
        RbSetVec(H.mRbLinVel, b.rb, {0, 0, 0}), RbSetVec(H.mRbAngVel, b.rb, {0, 0, 0});
        if (g_theirPass[h].id) HandPassSay(g_theirPass[h].mine, g_theirPass[h].its, true);  // its shape was away
        SetOn(H.mRbDetect, b.rb, true);
    }
}
static void SolidPart(Il2CppObject* rb, Il2CppObject* tr, SolidWay& way, const Pose& want, float touch, float top, float step, bool turns) {
    const HeldPull f = SolidPull(way, ReadPose(tr), RbVec(H.mRbGetLin, rb), want, touch, top, step);
    if (f.put) SolidPut(rb, tr, {f.at.px, f.at.py, f.at.pz}, {f.at.qx, f.at.qy, f.at.qz, f.at.qw});
    RbSetVec(H.mRbLinVel, rb, f.v), RbSetVec(H.mRbAngVel, rb, turns ? f.w : Vec3{0, 0, 0});
}
static void BodiesStep(double at, float step, bool own);
static void HandBodyStep(double at, float step) {
    if (!HB.ok || !(step > 0)) return;
    const int main = g_who;
    EachFriend([&] { BodiesStep(at, step, g_who == main); });
}
static void BodiesStep(double at, float step, bool own) {  // own: yours too
    if (g_track.pace < 0 || !g_track.n) return;
    if (!g_handBody[0].on && !g_handBody[1].on && !g_solid[0].awake && !(own && g_solid[1].awake)) {
        g_hop[0].have = false;
        if (own) g_hop[1].have = false;
        return;
    }
    Pose p[3];
    TrackEven(g_track, g_track.play + (FrameClock(at) - g_time.frames) + step, p);
    const int hop = HopStep(g_hop[0], p[0], p + 1, step);
    for (int h = 0; h < 2; h++) {
        HandBody& b = g_handBody[h];
        if (!b.on || !UAlive(b.rb) || !UAlive(b.tr)) continue;
        if (hop >> (1 + h) & 1) { HandStop(b, false), b.hop = true; continue; }
        Pose want = PoseMul(p[1 + h], HB.rel[h]);
        want.py += GhostLift();
        SolidPart(b.rb, b.tr, b.way, want, kSolidTouch, kHeldTop, step, true);
    }
    Il2CppObject* head = own && g_solid[1].awake && U.mPlayerHead && g_netPlayer ? CallObj0(U.mPlayerHead, g_netPlayer) : nullptr;
    for (int k = 0; k < (own ? 2 : 1); k++) {
        SolidBody& b = g_solid[k];
        if (!b.awake || (k && !UAlive(head))) continue;
        const Pose h = k ? ReadPose(head) : p[0];
        const bool hopped = k ? HopStep(g_hop[1], h, nullptr, step) : hop & 1;
        const bool have = BodyParts(b.way, HeldPos(h), QRot({h.qx, h.qy, h.qz, h.qw}, {0, 0, 1}), k ? g_myFloor : g_dogFloor, step, b.want);
        b.have = have;
        if (!b.on) continue;
        if (!have) { SolidDetect(b, false), b.state.on = false, b.state.wait = kQuietFirst; continue; }
        b.far = 0, b.touch = 0;
        const Vec3 off = UAlive(b.box[0].tr) ? HrAdd(GetPos(b.box[0].tr), HeldPos(b.want[0]), -1.f) : Vec3{0, 0, 0};
        if (hopped || HrLen(off) > 0.8f) {  // not dragged through what lies on the way
            static int logs = 0;
            if (LogMore(logs, 20)) LOG("%s body goes quiet for a moment: %s, %.2f m from its place, %.2f s after it was solid (0.46)", k ? "your own" : "your friend's", hopped ? "they jumped" : "left behind", HrLen(off), NowSec() - b.onAt);
            SolidDetect(b, false), b.state.on = false, b.state.wait = kQuietFirst;
            continue;
        }
        Vec3 lag = {0, 0, 0};
        for (int i = 0; i < kParts; i++) {
            SolidBox& x = b.box[i];
            if (!UAlive(x.rb) || !UAlive(x.tr)) continue;
            const Vec3 is = GetPos(x.tr);
            const Pose want = LeanWith(b.want[i], lag);
            b.far = fmaxf(b.far, HrLen(HrAdd(is, HeldPos(b.want[i]), -1.f)));
            lag = HrAdd(is, HeldPos(b.want[i]), -1.f);
            SolidPart(x.rb, x.tr, b.part[i], want, kPartTouch, kPartTop, step, false);
            b.touch |= b.part[i].touch;
        }
    }
}
static void HandBodyShow(Pose* shown, float dt) {  // UpdateGhost: the drawn hand is where the box is
    g_handsSeen = NowSec();
    for (int h = 0; h < 2; h++) {
        HandBody& b = g_handBody[h];
        Pose& s = shown[1 + h];
        bool on = b.on && UAlive(b.tr);
        if (on) {
            Pose p = PoseMul(ReadPose(b.tr), PoseRel(HB.rel[h], kNoPose));
            on = HrLen({p.px - s.px, p.py - s.py, p.pz - s.pz}) < 0.6f;
            if (on) b.last = PoseRel(s, p);
        }
        b.glue = on ? fminf(1.f, b.glue + dt / 0.06f) : fmaxf(0.f, b.glue - dt / 0.1f);
        if (b.glue > 0) s = Lerp(s, PoseMul(s, b.last), b.glue);
    }
}

// L1, "dropped items from players on death can fling around"
struct Settling { GcHandle rb; double till; bool still; };
static std::vector<Settling> g_settling;
static void SettleSoft(Il2CppObject* key, bool still) {
    static const bool off = TEST_SWITCH("FALLSOFT_OFF");
    Il2CppObject* rb = !off && HB.mSoft && MethodPtr(HB.mSoft) && UAlive(key) ? VrbBody(key) : nullptr;
    if (!UAlive(rb) || g_settling.size() >= 200) return;
    for (auto& s : g_settling)
        if (il2cpp_gchandle_get_target(s.rb) == rb) { s.till = NowSec() + 3; return; }
    RbSetFloat(HB.mSoft, rb, 0.3f);
    if (still) RbSetVec(H.mRbLinVel, rb, {0, 0, 0}), RbSetVec(H.mRbAngVel, rb, {0, 0, 0});
    g_settling.push_back({il2cpp_gchandle_new(rb, false), NowSec() + 3, still});
}
static void SettleFrame(double now) {
    for (size_t i = g_settling.size(); i-- > 0;) {
        Settling& s = g_settling[i];
        Il2CppObject* rb = il2cpp_gchandle_get_target(s.rb);
        if (UAlive(rb) && s.still) RbSetVec(H.mRbLinVel, rb, {0, 0, 0}), RbSetVec(H.mRbAngVel, rb, {0, 0, 0});  // what the pocket gave it as it let go
        s.still = false;
        if (UAlive(rb) && now < s.till) continue;
        if (UAlive(rb)) RbSetFloat(HB.mSoft, rb, 10.f);
        il2cpp_gchandle_free(s.rb);
        g_settling.erase(g_settling.begin() + (long)i);
    }
}
