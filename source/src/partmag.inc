// ==== the magazine of the gun the other one holds ====
// 120: pull it out with your hand, or push yours in
// OUT (what 1)

// The friend's hand as a real hand of the game
static Il2CppObject* PuppetHandOn(Il2CppObject* grabPoint);  // owner: theirs, on this grab point
static bool MyPuppet(int hand, uint32_t* gun);               // friend: is this hand of mine one over there?
#if !__has_include("puppet.inc")
static Il2CppObject* g_noPuppet[2];
static uint32_t g_noMyPuppet[2];
static Il2CppObject* PuppetHandOn(Il2CppObject* gp) { return gp && (gp == g_noPuppet[0] || gp == g_noPuppet[1]) ? gp : nullptr; }
static bool MyPuppet(int hand, uint32_t* gun) { return g_noMyPuppet[hand] ? (gun ? (*gun = g_noMyPuppet[hand], true) : true) : false; }
#endif

enum { MW_NOT_IN = 16, MW_HAND, MW_FULL, MW_FIT, MW_COPY, MW_SEATED };  // why not

static struct {
    bool tried = false, ok = false;
    size_t offInternal = 0, offGps = 0, offGp = 0, offSides = 0;  // Magazine.isInternal, .grabPoints; MagazineGrabPoint.grabPoint; GrabPoint.allowHandedness
    const MethodInfo *mPose = nullptr, *mFits = nullptr, *mType = nullptr, *mCompound = nullptr, *mRoot = nullptr, *mGrab = nullptr, *mNearest = nullptr;
    const MethodInfo* mColl = nullptr;  // MagazineWell.SetCollisionBetweenSelfAndMagazine(magazine, touch, the other of a pair too)
    bool relOk = false;
    Il2CppObject *relType = nullptr, *trigType = nullptr, *inputType = nullptr;
    size_t offRelWell = 0, offRelGrab = 0, offRelSides = 0, offTrigWell = 0, offWellHeld = 0, offFirearm = 0, offMainGrip = 0;  // MagazineWell._firearm, FirearmBase.mainGrip
    const MethodInfo *mPressed = nullptr, *mButton = nullptr;  // MagazineWell.IsMagazineReleasePressed, Input.GetButton
    const MethodInfo* mKnocked = nullptr;  // MagazineReleaseTrigger.get_ReleasePressed
    size_t offTouch = 0;                   // ..._hoveringColliders, what presses it (List<Collider>)
    GcHandle input = 0;
    double inputLook = 0;
    // the game's own way in
    const MethodInfo *mTick = nullptr, *mUnaffix = nullptr;
    const MethodInfo* mStopAll = nullptr;  // MonoBehaviour.StopAllCoroutines
    size_t offInteg = 0, offLockAt = 0, offPos = 0, offSpeed = 0, offFree = 0;  // offFree: _delayedMagReleaseOverride
    size_t offHingeMove = 0, offExtract = 0, offWay = 0, offLen = 0;  // MagazineWell._hingeExtractionMovement, ._currentMagazineExtractThreshold, ._insertionType, ._linearInsertionDistance
    size_t offOwnHold = 0, offGive = 0, offInts = 0, offIntId = 0, offIntSides = 0, offPalm = 0, offCount = 0;
    size_t offIntGps = 0;  // ...its .grabPoints: which of the magazine's own (int[])
    // the thumb at it
    size_t offReachR = 0, offReachL = 0, offPressR = 0, offPressL = 0, offUseReach = 0, offReachAt = 0, offReachId = 0, offTouchId = 0, offPressId = 0;
    const MethodInfo* mBlend = nullptr;
    const MethodInfo* mHasInt = nullptr;  // MagazineWell.HasMagazineInteractionID(id, which one, the hands)
} MG;
// Your magazine in the well of the copy of their gun, per hand (see "by the game itself", below)
struct MagNat { uint32_t mag = 0, gun = 0; int well_i = 0, which = 0; GcHandle well = 0; float t = 0; Pose from = kNoPose; double since = 0, asked = 0; bool out = false; int noes = 0; double freeTill = 0; float deepest = 0; };
static MagNat g_magNat[2];
static uint32_t g_magNatNow = 0, g_magNatBad = 0;  // whose sounds they are this moment; a gun that can't
static struct { uint32_t mag = 0, gun = 0; double at = -1e9; } g_magNatWas[2];  // ...it was, a moment ago
struct Seat { uint32_t mag = 0, gun = 0; GcHandle well = 0, m = 0; float depth = -1; };
static std::vector<Seat> g_seats;  // a friend's magazine in the well of your copy of their gun (gamegrip.inc)
static bool MagWellSnaps(Il2CppObject* well);
static bool SeatIn(Il2CppObject* well, bool out);  // gamegrip.inc
static void SeatLeave(const NetItem& n);
static void MagTouch(Il2CppObject* well, Il2CppObject* mag, bool touch);
static void MagSoften(Il2CppObject* well, Il2CppObject* mag, double now);
static bool MagNatOut(int h, NetItem& c, uint32_t gunId);
static void WellRemove(Il2CppObject* w, void** a, const char* what) {  // out of the well of a COPY: without the game's "solid again" two steps later (magmeet.inc)
    SafeInvoke(NA.mWellRemove, w, a, what);
    if (MG.mStopAll && PieceOn("MAGSOLID_OFF")) SafeInvoke(MG.mStopAll, w, nullptr, "a magazine and its gun stay let through");
}
static bool MagNatOn() { return MG.mTick && MG.mUnaffix && MG.offInteg && MG.offPos && PieceOn("MAGNATIVE_OFF"); }
static bool LoosedHas(uint32_t id);  // magknock.inc
static bool LoosenMag(NetItem& gun, NetItem& c, Il2CppObject* well, int hand, const char* by, double now);
static void LoosedFrame(double now);
static void LoosedEnd(bool out, const char* why);
static void LoosedGiven(uint32_t id);
static bool MagKnockOn() { return PieceOn("MAGKNOCK_OFF"); }
static bool MagCatchOn() { return PieceOn("MAGCATCH_OFF"); }
static bool MagSlideOn() { return PieceOn("MAGSLIDE_OFF"); }
static void ResolvePalm();  // magpalm.inc
static void ResolveMag() {
    MG.tried = true;
    ResolvePalm();
    Il2CppClass *K = FindClass("Footlong", "Magazine"), *W = FindClass("Footlong", "MagazineWell"), *I = FindClass("Footlong", "InteractionHand"), *P = FindClass("Footlong", "GrabPoint");
    if (K) {
        MG.offInternal = FieldOff(K, "isInternal"), MG.offGps = FieldOff(K, "grabPoints");
        Il2CppClass *GE = ElementClass(FieldClass(K, "grabPoints")), *IE = FieldClass(K, "magReleaseInteractions") ? ElementClass(FieldClass(K, "magReleaseInteractions")) : nullptr;
        MG.offGp = FieldOff(GE, "grabPoint"), MG.offOwnHold = FieldOff(GE, "canHoldGunOnItsOwn"), MG.offGive = FieldOff(GE, "transferGrabToGun");
        MG.offPalm = FieldOff(K, "PalmingComponents");
        if (IE) MG.offInts = FieldOff(K, "magReleaseInteractions"), MG.offIntId = FieldOff(IE, "magazineReleaseID"), MG.offIntSides = FieldOff(IE, "handedness"), MG.offIntGps = FieldOff(IE, "grabPoints");
        if (IE) MG.offReachR = FieldOff(IE, "reachTimeRight"), MG.offReachL = FieldOff(IE, "reachTimeLeft"), MG.offPressR = FieldOff(IE, "pressTimeRight"), MG.offPressL = FieldOff(IE, "pressTimeLeft"),
                MG.offUseReach = FieldOff(IE, "useReachPose"), MG.offReachAt = FieldOff(IE, "reachPosePosition"), MG.offReachId = FieldOff(IE, "reachPoseID"), MG.offTouchId = FieldOff(IE, "touchPoseID"), MG.offPressId = FieldOff(IE, "pressPoseID");
        MG.mType = FindMethod(K, "get_ContainerType", 0), MG.mCompound = FindMethod(K, "get_IsCompound", 0), MG.mRoot = FindMethod(K, "get_RootInteractable", 0);
    }
    if (W) MG.mPose = FindMethod(W, "GetMagazinePose", 1), MG.mFits = FindMethod(W, "CompatibleType", 1), MG.mColl = FindMethod(W, "SetCollisionBetweenSelfAndMagazine", 3);
    if (W) MG.mHasInt = FindMethod(W, "HasMagazineInteractionID", 3);
    if (W) MG.mTick = FindMethod(W, "Update", 0), MG.offInteg = FieldOff(W, "_magazineIntegrator"), MG.offLockAt = FieldOff(W, "_lockThreshold"), MG.offFree = FieldOff(W, "_delayedMagReleaseOverride");
    if (W) MG.offHingeMove = FieldOff(W, "_hingeExtractionMovement"), MG.offExtract = FieldOff(W, "_currentMagazineExtractThreshold"), MG.offWay = FieldOff(W, "_insertionType"), MG.offLen = FieldOff(W, "_linearInsertionDistance");
    if (Il2CppClass* V = FindClass("Footlong", "VerletIntegrator")) MG.offPos = FieldOff(V, "position"), MG.offSpeed = FieldOff(V, "velocity");
    if (Il2CppClass* MB = FindClass("UnityEngine", "MonoBehaviour")) MG.mStopAll = FindMethod(MB, "StopAllCoroutines", 0);
    if (NA.Vrb) MG.mUnaffix = FindMethod(NA.Vrb, "Unaffix", 2);
    if (I) MG.mGrab = FindMethod(I, "ForceGrab", 3);
    if (P) MG.offSides = FieldOff(P, "allowHandedness"), MG.mNearest = FindMethod(P, "GetNearestPointOnShape", 1), MG.mBlend = FindMethod(P, "SetPoseBlending", 2);
    MG.ok = MG.offInternal && MG.offGps && MG.offGp && MG.mType && MG.mCompound && MG.mRoot && MG.mPose && MG.mFits && MG.mGrab && NA.wellType && NA.mWellInsert && NA.mWellLock &&
            NA.mWellUnlock && NA.mWellRemove && NA.offWellMag && NA.offMagWell && NA.offMagRecent;
    Il2CppClass *L = FindClass("Footlong", "MagazineRelease"), *T = FindClass("Footlong", "MagazineReleaseTrigger"), *N = FindClass("Footlong", "Input");
    if (L) MG.relType = TypeObj(L), MG.offRelWell = FieldOff(L, "magazineWell"), MG.offRelGrab = FieldOff(L, "grabType"), MG.offRelSides = FieldOff(L, "handedness");
    if (T) MG.trigType = TypeObj(T), MG.offTrigWell = FieldOff(T, "_magazineWell"), MG.mKnocked = FindMethod(T, "get_ReleasePressed", 0), MG.offTouch = FieldOff(T, "_hoveringColliders");
    if (W) MG.offWellHeld = FieldOff(W, "_magazineHeld"), MG.mPressed = FindMethod(W, "IsMagazineReleasePressed", 0);
    Il2CppClass* F = FindClass("Footlong", "FirearmBase");
    if (W && F) MG.offFirearm = FieldOff(W, "_firearm"), MG.offMainGrip = FieldOff(F, "mainGrip");
    if (N) MG.inputType = TypeObj(N), MG.mButton = FindMethod(N, "GetButton", 2);
    MG.relOk = MG.relType && MG.offRelWell && MG.offRelGrab && MG.offRelSides && MG.mPressed && NA.offWellLocked;
    LOG("the magazine release: %s; your own button on it: %s (120)", !MG.relOk ? "missing, pulling takes it out" : PieceOn("MAGBUTTON_OFF") ? "comes first" : "off, pulling takes it out", MG.inputType && MG.mButton ? "yes" : "missing");
    LOG("the magazine latch of your friend's gun, knocked by you: %s (5)", !MG.relOk || !MG.trigType || !MG.offTrigWell || !MG.mKnocked ? "missing" : MagKnockOn() ? "on" : "off");
    LOG("two magazines clipped together: %s; caught when a pistol drops it: %s; slid in by hand: %s (121)", NA.coupledType ? "known" : TEST_SWITCH("COUPLED_OFF") ? "switched off" : "missing", MagCatchOn() ? "on" : "off", !MagSlideOn() ? "off" : MG.mColl ? "on" : "on, but it bumps into the gun");
    LOG("your magazine in the well of your friend's gun: %s (121)", MagNatOn() ? "the game's own, friction, catch and all" : PieceOn("MAGNATIVE_OFF") ? "missing: slid by the mod" : "slid by the mod (switched off)");
    LOG("a magazine on its way into their gun isn't thrown out by a small shake: %s; two palmed ones go in together: %s (121)", !MG.offHingeMove || !MG.offExtract || !MG.offWay || !MG.offLen ? "missing" : PieceOn("MAGROOM_OFF") ? "on" : "off", PieceOn("PALMPAIR_OFF") ? "on" : "off");
    LOG("your hand stays on the magazine as it clicks into their gun: %s; a release on the magazine itself: %s, by a second magazine: %s (120)", !MG.offOwnHold || !MG.offGive ? "missing" : PieceOn("MAGGRAB_OFF") ? "yes" : "off",
        MG.offInts && MG.offIntId && MG.offIntSides && MG.mHasInt ? "known" : "missing", MG.offPalm ? "known" : "missing");
    LOG("the magazine of the gun your friend holds: %s; out: %s, in: %s (120)", MG.ok ? "available" : "missing", PieceOn("MAGOUT_OFF") ? "on" : "off", PieceOn("MAGIN_OFF") ? "on" : "off");
}
static bool MagBool(const MethodInfo* m, Il2CppObject* o) { return BoxedTrue(SafeInvoke(m, o, nullptr, "looking at a magazine")); }
static Il2CppObject* PlainMag(NetItem& n) {  // its Magazine, when it's one that can come out and go in by itself
    if (!MG.ok || n.lookalike || !UAlive(n.key)) return nullptr;
    Il2CppObject* m = MagOf(n.key);
    if (!m || *(bool*)((char*)m + MG.offInternal)) return nullptr;
    if (!MagBool(MG.mCompound, m)) return m;
    if (!CoupledMags(n.key)) return nullptr;
    Il2CppObject* stuck[2];
    return KeyVrb(n.key) != n.key || !StuckBodies(n.key, stuck, 2) ? m : nullptr;  // a pair; not with a third one palmed onto it
}
static Il2CppObject* MagPart(NetItem& n, uint32_t which) {  // one of a pair, by its number (0: the only one)
    std::vector<Il2CppObject*> all = MagScripts(n.key);
    return which < all.size() ? all[which] : nullptr;
}

// ==== the well: where a magazine is in it (1: seated, 0: at its mouth) ====

static Pose WellPose(Il2CppObject* well) { return ReadPose(CallObj0(H.mCompTransform, well)); }
static bool MagPoseAt(Il2CppObject* well, float t, Pose* out) {  // in the world
    if (!MG.mPose) return false;
    void* a[1] = {&t};
    Il2CppObject* b = SafeInvoke(MG.mPose, well, a, "looking at a magazine well");
    if (!b) return false;
    Pose p;
    memcpy(&p, (char*)b + 0x10, sizeof(float) * 7);
    if (!SanePose(&p)) return false;
    *out = PoseMul(WellPose(well), p);
    return true;
}
// A pistol: the magazine sits inside the grip the other one's hand is around, so there's nothing to take hold of
static bool MagInGrip(Il2CppObject* well) {
    Il2CppObject *f = MG.offFirearm && MG.offMainGrip && PieceOn("MAGBUTTON_OFF") && UAlive(well) ? RefAt(well, MG.offFirearm) : nullptr, *gp = UAlive(f) ? RefAt(f, MG.offMainGrip) : nullptr;
    Pose seat, mouth;
    if (!UAlive(gp) || !MagPoseAt(well, 1, &seat) || !MagPoseAt(well, 0, &mouth)) return false;
    Vec3 g = GetPos(CallObj0(H.mCompTransform, gp)), a = PosOf(seat), b = PosOf(mouth), w = {b.x - a.x, b.y - a.y, b.z - a.z}, d = {g.x - a.x, g.y - a.y, g.z - a.z};
    float l = sqrtf(w.x * w.x + w.y * w.y + w.z * w.z), t = l > 0.005f ? (d.x * w.x + d.y * w.y + d.z * w.z) / l : 0;
    t = t > 0.15f ? 0.15f : t < -0.15f ? -0.15f : t;
    Vec3 at = l > 0.005f ? Vec3{a.x + w.x / l * t, a.y + w.y / l * t, a.z + w.z / l * t} : a;
    return Dist2(g, at) < 0.05f * 0.05f;
}
static float PoseAngle(const Pose& a, const Pose& b) {  // degrees
    float d = fabsf(a.qx * b.qx + a.qy * b.qy + a.qz * b.qz + a.qw * b.qw);
    return 2.0f * acosf(d > 1 ? 1 : d) * 57.29578f;
}
static std::vector<Il2CppObject*> WellsOf(NetItem& gun) {
    std::vector<Il2CppObject*> out;
    if (gun.guarded) {  // a copy: known already
        for (GcHandle h : gun.wells) if (Il2CppObject* w = il2cpp_gchandle_get_target(h)) if (UAlive(w)) out.push_back(w);
        return out;
    }
    Il2CppObject* go = KeyGo(gun.key);
    void* arr = UAlive(go) ? GetComponentsDeep(go, NA.wellType) : nullptr;
    for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c; i++) {
        Il2CppObject* w = (Il2CppObject*)ArrayAt(arr, i);
        if (UAlive(w)) out.push_back(w);
    }
    return out;
}
enum { MR_NONE = 0, MR_ANY = 1, MR_LEFT = 2, MR_RIGHT = 4 };  // a release; one the left / right hand on the magazine can push
enum { MB_BUTTON = 1, MB_RIGHT = 2, MB_PULL = 4, MB_KNOCK = 8, MB_PALM = 16, MB_WAIT = 32, MB_LOOSE = 64 };
// The four kinds IsMagazineReleasePressed asks for
static bool MagLeverAt(Il2CppObject* mag, Il2CppObject* lever, Il2CppObject* gp) {
    Il2CppObject *list = MG.offIntGps ? RefAt(lever, MG.offIntGps) : nullptr, *gps = RefAt(mag, MG.offGps);
    if (!gp || !list || !gps) return true;
    for (uint32_t i = 0, c = il2cpp_array_length(list); i < c && i < 32; i++) {
        const int32_t k = ((int32_t*)((char*)list + 0x20))[i];
        Il2CppObject* e = k >= 0 && (uint32_t)k < il2cpp_array_length(gps) ? (Il2CppObject*)ArrayAt(gps, (uint32_t)k) : nullptr;
        if (e && RefAt(e, MG.offGp) == gp) return true;
    }
    return false;
}
// Does the well know this lever of the magazine, and which hands may push it there (`sides`: 1 left, 2 right, 3 both)?
static bool WellKnowsLever(Il2CppObject* well, Il2CppObject* lever, int* sides) {
    Il2CppObject* id = lever ? RefAt(lever, MG.offIntId) : nullptr;
    int which = -1;
    void* a[3] = {id, &which, sides};
    *sides = 0;
    return id && BoxedTrue(SafeInvoke(MG.mHasInt, well, a, "looking at a magazine's lever"));
}
static int MagReleases(Il2CppObject* well, Il2CppObject* mag, Il2CppObject* gp) {
    if (!UAlive(mag) || !PieceOn("MAGKINDS_OFF")) return MR_NONE;
    int r = MR_NONE;
    Il2CppObject* arr = MG.offInts && MG.offIntId && MG.offIntSides && MG.mHasInt ? RefAt(mag, MG.offInts) : nullptr;
    for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && i < 16; i++) {
        Il2CppObject* e = (Il2CppObject*)ArrayAt(arr, i);
        int sides = 0;
        if (WellKnowsLever(well, e, &sides)) r |= MR_ANY | (MagLeverAt(mag, e, gp) ? (*(int*)((char*)e + MG.offIntSides) & sides & 3) << 1 : 0);
    }
    Il2CppObject* set = MG.offPalm ? RefAt(mag, MG.offPalm) : nullptr;
    if (set && !MG.offCount) MG.offCount = FieldOff(il2cpp_object_get_class(set), "_count");  // a HashSet
    if (set && MG.offCount && *(int*)((char*)set + MG.offCount) > 0) r |= MR_ANY;
    return r;
}
static int WellReleases(NetItem& gun, Il2CppObject* well, Il2CppObject* mag, Il2CppObject* gp = nullptr) {
    Il2CppObject* go = MG.relOk && PieceOn("MAGBUTTON_OFF") ? KeyGo(gun.key) : nullptr;
    if (!UAlive(go) || !well) return MR_NONE;
    int r = MagReleases(well, mag, gp);
    void* arr = GetComponentsDeep(go, MG.relType);  // also ones switched off: the game does that while no magazine is in
    for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c; i++) {
        Il2CppObject* l = (Il2CppObject*)ArrayAt(arr, i);
        if (!UAlive(l) || RefAt(l, MG.offRelWell) != well) continue;
        r |= MR_ANY;
        if (*(int*)((char*)l + MG.offRelGrab) == 1) r |= (*(int*)((char*)l + MG.offRelSides) & 3) << 1;  // Handedness: 1 left, 2 right, 3 both
    }
    arr = MG.trigType && MG.offTrigWell ? GetComponentsDeep(go, MG.trigType) : nullptr;
    for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c; i++) {
        Il2CppObject* t = (Il2CppObject*)ArrayAt(arr, i);
        if (UAlive(t) && RefAt(t, MG.offTrigWell) == well) r |= MR_ANY;
    }
    return r;
}
// Which of the four a gun has: one line for each kind of gun you hold with a magazine in it
static std::string MagReleaseNames(NetItem& gun, Il2CppObject* well, Il2CppObject* mag) {
    std::string s;
    char b[160];
    auto add = [&]() { s += (s.empty() ? "" : "; ") + std::string(b); };
    Il2CppObject* go = KeyGo(gun.key);
    void* arr = MG.relOk && UAlive(go) ? GetComponentsDeep(go, MG.relType) : nullptr;
    for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c; i++) {
        Il2CppObject* l = (Il2CppObject*)ArrayAt(arr, i);
        if (!UAlive(l) || RefAt(l, MG.offRelWell) != well) continue;
        const int type = *(int*)((char*)l + MG.offRelGrab);
        snprintf(b, sizeof(b), "a button on the gun, %s (type %d, hands %d)", type == 1 ? "worked by the hand on the magazine" : "worked by a hand on the gun", type, *(int*)((char*)l + MG.offRelSides)), add();
    }
    arr = MG.trigType && MG.offTrigWell && UAlive(go) ? GetComponentsDeep(go, MG.trigType) : nullptr;
    for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c; i++) {
        Il2CppObject* t = (Il2CppObject*)ArrayAt(arr, i);
        if (UAlive(t) && RefAt(t, MG.offTrigWell) == well) snprintf(b, sizeof(b), "a release trigger"), add();
    }
    Il2CppObject* list = UAlive(mag) && MG.offInts && MG.offIntId && MG.offIntSides && MG.mHasInt ? RefAt(mag, MG.offInts) : nullptr;
    for (uint32_t i = 0, c = list ? il2cpp_array_length(list) : 0; i < c && i < 16; i++) {
        Il2CppObject *e = (Il2CppObject*)ArrayAt(list, i), *at = e && MG.offIntGps ? RefAt(e, MG.offIntGps) : nullptr;
        int sides = 0;
        if (!WellKnowsLever(well, e, &sides)) continue;
        snprintf(b, sizeof(b), "a lever for the hand on the magazine (%d of its grips, hands %d and %d)", at ? (int)il2cpp_array_length(at) : -1, *(int*)((char*)e + MG.offIntSides), sides), add();
    }
    return s.empty() ? "none, it's pulled out" : s;
}
static void MagKindsTell(double now) {
    static double next = 0;
    static std::unordered_set<uint32_t> told;
    if (now < next || told.size() >= 60 || !MG.ok) return;
    next = now + 1;
    for (auto& g : g_net) {
        if (!g.mine || !g.heldLocal || g.lookalike || !UAlive(g.key) || MagOf(g.key) || !g.defHash || told.count(g.defHash)) continue;
        for (Il2CppObject* w : WellsOf(g)) {
            Il2CppObject* m = RefAt(w, NA.offWellMag);
            if (!UAlive(m)) continue;
            told.insert(g.defHash);
            LOG("the magazine release of your %s: %s (120)", NN(g), MagReleaseNames(g, w, m).c_str());
        }
    }
}
static bool ReleasePushed(Il2CppObject* well) {  // owner: this moment, or it's loose already
    return !*(bool*)((char*)well + NA.offWellLocked) || BoxedTrue(SafeInvoke(MG.mPressed, well, nullptr, "looking at the magazine release"));
}
static bool HandButton(int h, int key, double now) {  // 0: A or X, as FirearmInteractionManager.Update reads it; 1: B or Y
    if (!MG.tried) ResolveMag();
    if (!MG.inputType || !MG.mButton) return false;
    Il2CppObject* in = MG.input ? il2cpp_gchandle_get_target(MG.input) : nullptr;
    if (!UAlive(in)) {
        if (now < MG.inputLook) return false;
        MG.inputLook = now + 5;
        if (MG.input) FreeHandle(MG.input);
        MG.input = 0, in = nullptr;
        for (Il2CppObject* o : AllOf(MG.inputType)) if (UAlive(o)) in = o;
        if (!in) return false;
        MG.input = il2cpp_gchandle_new(in, false);
    }
    void* a[2] = {&key, &h};
    return BoxedTrue(SafeInvoke(MG.mButton, in, a, "reading a button"));
}
static bool ReleaseButton(int h, double now) { return HandButton(h, 0, now); }
static bool WellTakes(Il2CppObject* well, Il2CppObject* mag) {
    void* a[1] = {SafeInvoke(MG.mType, mag, nullptr, "looking at a magazine")};
    return a[0] && BoxedTrue(SafeInvoke(MG.mFits, well, a, "does the magazine fit"));
}

// ==== its rounds ====

static Il2CppObject* MagHolderOf(Il2CppObject* mag) { return NA.offMagHolder && NA.chambersOk ? RefAt(mag, NA.offMagHolder) : nullptr; }
static int PutOneMag(Wr& w, Il2CppObject* mag) {
    Il2CppObject* h = MagHolderOf(mag);
    NetItem::RoundList l;
    if (h) l = ReadHolder(h);
    std::vector<std::pair<std::pair<uint32_t, bool>, uint16_t>> runs;
    for (auto& r : l) {
        if (!runs.empty() && runs.back().first == r) runs.back().second++;
        else runs.push_back({r, 1});
    }
    w.u8(h != nullptr), w.u16((uint16_t)runs.size());
    for (auto& r : runs) w.u32(r.first.first), w.u8(r.first.second), w.u16(r.second);
    return (int)l.size();
}
static int PutMagRounds(Wr& w, NetItem& n) {
    std::vector<Il2CppObject*> all = MagScripts(n.key);
    int sum = 0;
    w.u8((uint8_t)all.size());
    for (Il2CppObject* m : all) sum += PutOneMag(w, m);
    return sum;
}
static bool GetOneMag(Rd& r, NetItem::RoundList* l) {  // false: nonsense, or they don't know
    bool known = r.u8() != 0;
    uint16_t runs = r.u16();
    for (int i = 0; i < runs && !r.bad; i++) {
        uint32_t d = r.u32();
        bool fired = r.u8() != 0;
        int c = r.u16();
        if (l->size() + c > 1000) r.bad = true;
        else l->insert(l->end(), c, {d, fired});
    }
    return known && !r.bad;
}
static bool GetMagRounds(Rd& r, std::vector<NetItem::RoundList>* all) {
    int c = r.u8();
    bool known = c > 0 && c <= 8;
    for (int i = 0; i < c && i < 8 && !r.bad; i++) {
        NetItem::RoundList l;
        known &= GetOneMag(r, &l);
        all->push_back(l);
    }
    return known && !r.bad;
}
static int RoundSum(const std::vector<NetItem::RoundList>& all) {
    int n = 0;
    for (auto& l : all) n += (int)l.size();
    return n;
}

// ==== out: your hand on it ====

static struct { uint32_t no = 0; bool refused = false, button = true, told = false; int rel = 0; double gone = 0; } g_magPull[2];
static struct { uint32_t mag = 0, gun = 0; double till = 0, next = 0; } g_magOff[2];  // "my hand is off it", until it could be said
static NetItem* MagInGun(uint32_t id, const NetItem& gun) {
    NetItem* c = NetById(id);
    return c && !c->mine && !c->lookalike && c->kind == NK_ITEM && c->parent == gun.id && UAlive(c->key) ? c : nullptr;
}
static Vec3 GripSpot(Il2CppObject* gp, Vec3 hand) {
    void* a[1] = {&hand};
    Il2CppObject* b = MG.mNearest ? SafeInvoke(MG.mNearest, gp, a, "looking at a grab point") : nullptr;
    return b ? *(Vec3*)((char*)b + 0x10) : GetPos(CallObj0(H.mCompTransform, gp));
}
static Il2CppObject* MagGrip(const NetItem& n, Vec3 hand, int h, Vec3* where) {  // the nearest grab point this hand may use
    Il2CppObject* best = nullptr;
    float bd = 1e9f;
    for (Il2CppObject* mag : MagScripts(n.key))
    for (uint32_t i = 0, c = RefAt(mag, MG.offGps) ? il2cpp_array_length(RefAt(mag, MG.offGps)) : 0; i < c; i++) {
        void* arr = RefAt(mag, MG.offGps);
        Il2CppObject *e = (Il2CppObject*)ArrayAt(arr, i), *gp = e ? RefAt(e, MG.offGp) : nullptr;
        if (!UAlive(gp) || ReachSkips(gp) || (MG.offSides && !(*(int*)((char*)gp + MG.offSides) & (h ? 2 : 1)))) continue;
        Vec3 at = GripSpot(gp, hand);
        float d = Dist2(at, hand);
        if (d < bd) bd = d, best = gp, *where = at;
    }
    return best;
}
static bool MagFoot(Il2CppObject* well, Vec3 hand) {  // is the hand under the grip, where the magazine comes out?
    Il2CppObject *f = RefAt(well, MG.offFirearm), *gp = UAlive(f) ? RefAt(f, MG.offMainGrip) : nullptr;
    Pose seat, mouth;
    if (!UAlive(gp) || !MagPoseAt(well, 1, &seat) || !MagPoseAt(well, 0, &mouth)) return false;
    Vec3 g = GetPos(CallObj0(H.mCompTransform, gp)), w = {mouth.px - seat.px, mouth.py - seat.py, mouth.pz - seat.pz};
    float l = sqrtf(w.x * w.x + w.y * w.y + w.z * w.z);
    return l > 0.005f && ((hand.x - g.x) * w.x + (hand.y - g.y) * w.y + (hand.z - g.z) * w.z) / l > 0.03f;
}
static bool MagReach(NetItem& gun, Vec3 hand, PartSpot& s) {
    if (!MG.ok) return false;
    int h = Dist2(PosOf(PartnerHandPose(1)), hand) < Dist2(PosOf(PartnerHandPose(0)), hand);
    float bd = 1e9f;
    for (auto& c : g_net) {
        if (c.kind != NK_ITEM || c.parent != gun.id || !MagInGun(c.id, gun)) continue;
        Il2CppObject* m = PlainMag(c);
        Vec3 at;
        Il2CppObject* gp = m ? MagGrip(c, hand, h, &at) : nullptr;
        if (!gp || Dist2(at, hand) >= bd) continue;
        bool inGrip = false;
        Pose seat;
        for (Il2CppObject* w : WellsOf(gun))
            inGrip |= !GameGripOn() && MagPoseAt(w, 1, &seat) && Dist2(PosOf(seat), PosOf(c.cur)) < 0.15f * 0.15f && MagInGrip(w) && !(MagCatchOn() && MagFoot(w, hand) && WellReleases(gun, w, m));
        if (inGrip) {
            static uint32_t told = 0;
            if (told != gun.id) {
                told = gun.id;
                NLOG("the magazine of your friend's %s is inside the grip they hold: it can't be taken hold of, their button drops it (120)", NN(gun));
            }
            continue;
        }
        bd = Dist2(at, hand);
        s.part = c.key, s.at = CallObj0(U.mGoGetTransform, KeyGo(c.key)), s.gp = gp, s.where = at, s.which = c.id;
    }
    return s.part != nullptr;
}
static void MagHeld(NetItem& gun, PartHold& p, int h, double now) {
    NetItem* c = MagInGun(p.which, gun);
    auto& pull = g_magPull[h];
    bool fresh = p.user == 0;
    if (fresh) pull = {}, p.user = 1, g_magOff[h] = {};  // a new hold
    if (pull.rel && pull.no) {         // the yes may come much later: keep the question open
        PartnerReq* q = nullptr;
        for (auto& r : g_partnerReqs) if (r.no == pull.no) q = &r;
        if (!q) g_partnerReqs.push_back({pull.no, gun.id, 1, now, true});
        else if (q->late) q->at = now;
    }
    if (!c) {  // they took or dropped it themselves; or the yes is on its way
        NetItem* x = NetById(p.which);
        if (!pull.gone) pull.gone = now;
        // With a release the first answer is always "it's seated": no reason to let go when it leaves the gun before the yes is here
        if (!pull.no || (pull.refused && !pull.rel) || !x || x->kind == NK_LEFT || x->kind == NK_RIGHT || (pull.rel && now - pull.gone > 1.0)) PartnerLetGo(h);
        return;
    }
    pull.gone = 0;
    Vec3 to, from;
    if (!PartnerPull(p, h, &to, &from)) return;
    Pose spot = PoseMul(c->cur, {p.onPart.x, p.onPart.y, p.onPart.z, 0, 0, 0, 1});  // not from its Transform: that's moved below
    Vec3 d = {to.x - spot.px, to.y - spot.py, to.z - spot.pz};
    // which way out: how the well moves the gripped spot (straight, or round a hinge)
    Pose in = c->cur, seat, mouth, bestIn = {}, bestOut = {};
    float bd = 0.15f * 0.15f, len = 0, along = 0;
    Il2CppObject* well = nullptr;
    for (Il2CppObject* w : WellsOf(gun))
        if (MagPoseAt(w, 1, &seat) && Dist2(PosOf(seat), PosOf(in)) < bd && MagPoseAt(w, 0, &mouth)) bd = Dist2(PosOf(seat), PosOf(in)), bestIn = seat, bestOut = mouth, len = -1, well = w;
    auto ask = [&](int how) {
        Wr w;
        w.u32(c->id), w.u8((uint8_t)(how | (h ? MB_RIGHT : 0))), w.u32(g_partnerNo + 1);
        uint32_t no = PartnerAsk(1, gun, w.s);
        if (no) pull.no = no, pull.refused = false;
    };
    if (fresh && (pull.rel = WellReleases(gun, well, MagOf(c->key), p.gp ? il2cpp_gchandle_get_target(p.gp) : nullptr))) ask(0);  // from now on their game knows of your hand
    if (len < 0) {
        Pose rel = PoseRel(bestIn, in), out = PoseMul(PoseMul(bestOut, rel), {p.onPart.x, p.onPart.y, p.onPart.z, 0, 0, 0, 1});
        Vec3 way = {out.px - spot.px, out.py - spot.py, out.pz - spot.pz};
        len = sqrtf(way.x * way.x + way.y * way.y + way.z * way.z);
        if (len > 0.01f) along = (d.x * way.x + d.y * way.y + d.z * way.z) / len;
        float most = pull.rel && len > 0.003f ? 0.003f : len;
        if (len > 0.01f && along > 0) {  // it slides along with your hand, as far as the mouth (a hair while it's locked)
            Pose seen = PoseMul(Lerp(bestIn, bestOut, (along > most ? most : along) / len), rel);
            SetPosRot(CallObj0(U.mGoGetTransform, KeyGo(c->key)), PosOf(seen), {seen.qx, seen.qy, seen.qz, seen.qw});
        }
    }
    if (len <= 0.01f) along = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);  // a well that only snaps: any way
    if (pull.rel) {
        bool b = ReleaseButton(h, now), down = b && !pull.button;
        pull.button = b;  // held down already as the hand closed: doesn't count
        if (down && (pull.rel & (h ? MR_RIGHT : MR_LEFT))) ask(MB_BUTTON);
        else if (!pull.no) ask(0);  // it couldn't be asked just now
        if (along >= 0.03f && !pull.told) {
            pull.told = true;
            NLOG("you pull at the magazine of your friend's %s: it stays in until its release is pushed, by them%s (120)", NN(gun), pull.rel & (h ? MR_RIGHT : MR_LEFT) ? " or with your A or X" : "");
        }
        return;
    }
    if (pull.no && pull.refused && along < 0.01f) pull.no = 0, pull.refused = false;  // pushed back: it can be pulled again
    if (pull.no || along < 0.03f) return;
    ask(MB_PULL);
}
static void MagOffSay(double now) {
    for (int h = 0; h < 2; h++) {
        auto& o = g_magOff[h];
        if (!o.mag || now < o.next) continue;
        NetItem* gun = NetById(o.gun);
        Wr w;
        w.u32(o.mag), w.u8((uint8_t)h);
        if (now > o.till || !gun || PartnerAsk(17, *gun, w.s)) o = {};  // it can't be asked just now: again a moment later
        else o.next = now + 0.1;
    }
}
static void MagLetGo(NetItem* gun, PartHold& p, int h, int why, double now) {
    if (gun && g_magPull[h].rel && g_magPull[h].no && why != PE_GONE) g_magOff[h].mag = p.which, g_magOff[h].gun = gun->id, g_magOff[h].till = now + 2, g_magOff[h].next = 0, MagOffSay(now);
    g_magPull[h] = {};
}
static const int kMagPart = PartnerAddPart({PH_MAG, "magazine", "MAGOUT_OFF", MagReach, nullptr, MagHeld, MagLetGo, 0.12f, 0.35f});

static struct MagOut { uint32_t id = 0; double until = 0; GcHandle well = 0; } g_magOut[2];  // owner: one that hangs at the mouth: no well takes it in again (two: out of two guns at once)
static void MagOutEnd(MagOut& o) {
    if (NetItem* c = NetById(o.id)) if (c->mine) {
        MagInsertable(c->key, true);
        if (o.well) SetVrbKinematic(c->key, false);  // nobody took it: it falls
    }
    FreeHandle(o.well), o = MagOut();
}
// owner: the friend's hands on magazines of guns in yours, per hand (one friend; a row per player when there are more)
struct MagTheir { uint32_t mag = 0, gun = 0, epoch = 0, no = 0; bool palm = false; };
static PerFriend<MagTheir[2]> g_magTheirOf;
#define g_magTheir g_magTheirOf[g_who]
// Not by heldLocal: that is set for all of a joined body, so also when only the gun is held
static bool MagInMyHand(NetItem& c, Il2CppObject* well) {
    return g_held[0].vrb == c.key || g_held[1].vrb == c.key || (MG.offWellHeld && UAlive(well) && *(bool*)((char*)well + MG.offWellHeld));
}
// The friend's hand is on it as a real hand of the game: that one takes it out, by the game's own code, and only that one
static bool MagInPuppet(NetItem& c) {
    if (UAlive(c.key))
        for (Il2CppObject* mag : MagScripts(c.key)) {
            Il2CppObject* arr = RefAt(mag, MG.offGps);
            for (uint32_t i = 0, k = arr ? il2cpp_array_length(arr) : 0; i < k && i < 32; i++) {
                Il2CppObject *e = (Il2CppObject*)ArrayAt(arr, i), *gp = e ? RefAt(e, MG.offGp) : nullptr;
                if (gp && PuppetHandOn(gp)) return true;
            }
        }
    return false;
}
static bool MagGive(NetItem* c, Il2CppObject* m, Il2CppObject* well, Wr& out, uint8_t& why);
static bool MagFalls(uint32_t id) {  // one that hangs at the mouth of its well for their hand: nobody takes it
    bool any = false;
    for (auto& o : g_magOut) if (id && o.id == id) {
        NetItem* c = NetById(id);
        Il2CppObject *w = o.well ? il2cpp_gchandle_get_target(o.well) : nullptr, *m = c && UAlive(c->key) ? MagOf(c->key) : nullptr;
        if (UAlive(w) && UAlive(m)) MagSoften(w, m, NowSec());  // it's still inside the gun: they let each other through until it's clear of it
        MagOutEnd(o);
        any = true;
    }
    return any;
}
// Knocked out by a swing: it flies on the way that swing went
static const float kMagFlyMin = 0.4f, kMagFlyMost = 6;
static void MagFlies(NetItem& gun, NetItem& c, Vec3 by) {
    const float v = sqrtf(VDot(by, by));
    Il2CppObject *rb = PieceOn("MAGFLY_OFF") ? VrbBody(c.key) : nullptr, *grb = VrbBody(KeyVrb(gun.key));
    if (!(v >= kMagFlyMin) || !(v < 100) || !UAlive(rb) || !H.mRbGetLin || !H.mRbLinVel) return;
    const float k = fminf(v, kMagFlyMost) / v;
    const Pose g = GoPose(KeyGo(gun.key));
    const Vec3 w = QRot({g.qx, g.qy, g.qz, g.qw}, {by.x * k, by.y * k, by.z * k}), own = UAlive(grb) ? SpeedOf(grb) : Vec3{0, 0, 0};
    ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbLinVel))(rb, {own.x + w.x, own.y + w.y, own.z + w.z}, H.mRbLinVel);
    // hit at its upper end, so it turns over
    if (H.mRbAngVel) ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbAngVel))(rb, {w.z * 4, 0, -w.x * 4}, H.mRbAngVel);
    NLOG("...knocked at %.1f m/s: it flies (5)", v);
}
static Il2CppObject* LatchOf(NetItem& gun, Il2CppObject* well) {  // its MagazineReleaseTrigger, of this well (null: of any)
    Il2CppObject* go = MG.trigType && MG.offTrigWell ? KeyGo(gun.key) : nullptr;
    void* arr = UAlive(go) ? GetComponentsDeep(go, MG.trigType) : nullptr;
    for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c; i++) {
        Il2CppObject* t = (Il2CppObject*)ArrayAt(arr, i);
        if (UAlive(t) && (!well || RefAt(t, MG.offTrigWell) == well)) return t;
    }
    return nullptr;
}
static void MagCame(uint32_t id);
static bool MagOutDo(NetItem& gun, Rd& in, int, Wr& out, uint8_t& why) {
    uint32_t id = in.u32();
    int how = in.u8();
    uint32_t no = in.u32();
    NetItem* c = NetById(id);
    Il2CppObject* m = !in.bad && c && c->mine ? PlainMag(*c) : nullptr;
    Il2CppObject* well = m ? RefAt(m, NA.offMagWell) : nullptr;
    if (!UAlive(well) || HostOf(*c) != &gun) {  // it fell or was taken out this moment: the owner's hand wins
        why = MW_NOT_IN;
        return false;
    }
    int h = how & MB_RIGHT ? 1 : 0, rel = WellReleases(gun, well, m);
    const bool inGrip = MagInGrip(well);
    const bool palm = (how & MB_PALM) && (!inGrip || PieceOn("PALMPISTOL_OFF")) && PieceOn("MAGPALM_OFF");  // their palming hand takes it, out of your grip too
    if (inGrip && !palm && !GameGripOn() && (!rel || !MagCatchOn())) {
        why = MW_HAND;
        return false;
    }
    if (inGrip) how &= ~MB_BUTTON;  // a pistol: only your own release lets it go
    const bool knock = (how & MB_KNOCK) && !inGrip && MagKnockOn() && LatchOf(gun, well);
    if (palm && (how & MB_WAIT) && !ReleasePushed(well)) {  // 0.70: palmed while it's locked: theirs when your release goes, magpalm.inc
        g_magTheir[h] = {id, gun.id, gun.epoch, no, true}, why = MW_SEATED;
        return false;
    }
    if (rel && !(how & (MB_KNOCK | MB_PALM))) g_magTheir[h] = {id, gun.id, gun.epoch, no};  // a knock is no hand on it
    if (MagInMyHand(*c, well) || MagInPuppet(*c)) {
        why = MW_HAND;
        return false;
    }
    if (rel && !knock && !palm && !((how & MB_BUTTON) && (rel & (h ? MR_RIGHT : MR_LEFT))) && !ReleasePushed(well)) {
        why = MW_SEATED;
        return false;
    }
    if (!MagGive(c, m, well, out, why)) return false;
    if ((how & MB_KNOCK) && (how & MB_LOOSE)) {  // 0.71: it's past the catch in the well of their copy, and goes on there: magknock.inc
        NLOG("your friend tapped the magazine latch of your %s: %s is past the catch, theirs from here on (121)", NN(gun), NN(*c));
        MagCame(id);
        return true;
    }
    if (how & MB_KNOCK) {
        NLOG("your friend knocked the magazine latch of your %s: %s falls out (5)", NN(gun), NN(*c));
        const Vec3 by = {in.f(), in.f(), in.f()};
        MagFalls(id);
        if (!in.bad) MagFlies(gun, *c, by);
        return true;
    }
    if (palm) NLOG("your friend palmed %s out of your %s: it's given to them (121)", NN(*c), NN(gun));
    else g_magTheir[h] = {};
    return true;
}
static bool MagOffDo(NetItem&, Rd& in, int, Wr&, uint8_t&) {
    uint32_t id = in.u32();
    auto& t = g_magTheir[in.u8() ? 1 : 0];
    if (t.mag == id) t = {};
    // It was given to that hand already, and hangs still at the well for it: nobody takes it now
    if (PieceOn("MAGHANG_OFF") && MagFalls(id)) {
        NetItem* c = NetById(id);
        NLOG("...your friend's hand is off %s: it falls at once (120)", c ? NN(*c) : "the magazine");
    }
    return true;
}
static const int kMagOffWhat = PartnerAddWhat({17, "hand off the magazine", "MAGOUT_OFF", MagOffDo, nullptr});
static void MagTheirFrame() {  // your release, while their hand is on the magazine: into their hand
    To to(g_who);
    for (auto& t : g_magTheir) {
        if (!t.no) continue;
        NetItem *gun = NetById(t.gun), *c = NetById(t.mag);
        Il2CppObject* m = gun && c && gun->mine && c->mine && gun->heldLocal && gun->epoch == t.epoch ? PlainMag(*c) : nullptr;
        Il2CppObject* well = m ? RefAt(m, NA.offMagWell) : nullptr;
        bool in = UAlive(well);
        if (!m || (in && HostOf(*c) != gun) || (!in && (KeyVrb(c->key) != c->key || MagInMyHand(*c, nullptr)))) {
            t = {};  // you took it out yourself, or the gun isn't in your hand any more
            continue;
        }
        if (MagInPuppet(*c)) continue;  // a real hand of theirs is on it: the game takes it out
        if (in && (MagInMyHand(*c, well) || !ReleasePushed(well))) continue;
        MagTheir was = t;
        t = {};
        std::string name = NN(*gun);
        Wr out;
        uint8_t why = 0;
        if (!MagGive(c, m, in ? well : nullptr, out, why)) continue;
        Wr a = PartnerMsg(NM_ANSWER, was.gun, was.epoch, 1, was.no);
        a.u8(1), a.u8(0);
        a.s += out.s;
        MsgSend(a.s);
        NLOG("you pushed the magazine release of your %s with your friend's hand on the magazine: it goes into their hand (120)", name.c_str());
    }
}
static NetItem* HeldGunWith(Il2CppObject* well) {
    Il2CppObject* go = UAlive(well) ? CallObj0(H.mCompGameObject, well) : nullptr;
    for (auto& g : g_net) if (go && g.mine && g.heldLocal && UAlive(g.key)) for (Il2CppObject* w : WellsOf(g)) if (w == well) return &g;
    return nullptr;
}
static bool MagGive(NetItem* c, Il2CppObject* m, Il2CppObject* well, Wr& out, uint8_t& why) {  // well null: it's out already
    Pose seat, mouth, whole = PoseRel(GoPose(CallObj0(H.mCompGameObject, m)), GoPose(KeyGo(c->key)));  // a pair: the item, as the one in the gun sees it
    bool placed = well && MagPoseAt(well, 1, &seat) && MagPoseAt(well, 0, &mouth);
    bool no = false, yes = true;
    void* a[3] = {&no, &no, &yes};  // no speed for it or the gun, with its sound
    if (well) SafeInvoke(NA.mWellUnlock, well, nullptr, "unlocking a magazine");
    if (well) SafeInvoke(NA.mWellRemove, well, a, "taking a magazine out");
    if (KeyVrb(c->key) != c->key) {  // it didn't come out: seated again
        void* b[1] = {&yes};
        if (well) SafeInvoke(NA.mWellLock, well, b, "seating a magazine");
        why = MW_NOT_IN;
        return false;
    }
    MagInsertable(c->key, false);
    c->heldLocal = false;  // so far it said the gun is held
    c->lastKind = 255;  // KeptHere goes by what was told last: still in the gun in your hand, so their claim got a no
    MagOut* o = &g_magOut[0];
    for (auto& x : g_magOut) if (x.id == c->id || (o->id != c->id && !x.id)) o = &x;
    if (o->id != c->id && o->id && g_magOut[1].until < o->until) o = &g_magOut[1];  // both taken: the older one
    if (o->id != c->id) MagOutEnd(*o);
    FreeHandle(o->well), o->well = 0;
    o->id = c->id, o->until = NowSec() + 1.5;
    Il2CppObject* tr = KeyTransform(c->key);
    if (placed && MagNatOn() && !(MagWellSnaps(well))) {
        // Their game goes on with it from here, in the well of its copy
        SetVrbKinematic(c->key, true);
        MagTouch(well, m, false);
        if (NetItem* own = HeldGunWith(well)) MagMeetAgain(c->id, own->id);  // the owner's side of it: held still in your own gun it would shove that
        o->well = il2cpp_gchandle_new(well, false);
    } else if (placed && UAlive(tr)) {  // inside the gun it would be thrown out by the physics
        Vec3 o = PosOf(mouth), w = {o.x - seat.px, o.y - seat.py, o.z - seat.pz};
        float l = sqrtf(w.x * w.x + w.y * w.y + w.z * w.z), k = l > 0.01f ? 0.02f / l : 0;
        Pose to = PoseMul({o.x + w.x * k, o.y + w.y * k, o.z + w.z * k, mouth.qx, mouth.qy, mouth.qz, mouth.qw}, whole);
        SetPosRot(tr, PosOf(to), {to.qx, to.qy, to.qz, to.qw});
    }
    out.u32(c->id), out.u32(c->epoch);
    PutMagRounds(out, *c);
    return true;
}
static bool MagKnockAnswer(uint32_t no, bool yes);  // below
static bool PalmSeatAnswer(uint32_t no, bool yes, bool known, const std::vector<NetItem::RoundList>& rounds);  // magpalm.inc
static uint32_t g_palmNo[4] = {};  // asked by a palming hand (magpalm.inc): that answer needs nothing done
static struct { uint32_t id = 0; double at = -1e9; } g_magCame[8];  // which magazines came out of a friend's gun, and when
static double MagCameAt(uint32_t id) {
    for (auto& c : g_magCame) if (c.id == id) return c.at;
    return -1e9;
}
static void MagCame(uint32_t id) {
    auto* to = &g_magCame[0];
    for (auto& c : g_magCame) if (c.id == id) { to = &c; break; } else if (c.at < to->at) to = &c;
    to->id = id, to->at = NowSec();
}
static void MagOutAnswer(uint32_t no, uint32_t gunNo, int result, uint8_t, Rd& in) {
    int h = g_magPull[0].no == no ? 0 : g_magPull[1].no == no ? 1 : -1;
    const bool knock = MagKnockAnswer(no, result != PA_NO);
    if (result == PA_NO) {
        PalmSeatAnswer(no, false, false, {});
        if (h >= 0) g_magPull[h].refused = true;
        return;
    }
    uint32_t id = in.u32(), epoch = in.u32();
    std::vector<NetItem::RoundList> rounds;
    bool known = GetMagRounds(in, &rounds);
    NetItem* c = NetById(id);
    if (in.bad || !c) return;
    if (PalmSeatAnswer(no, true, known, rounds)) return;
    auto nobody = [&](int hand) {  // said to their game, or it hangs still there
        if (!PieceOn("MAGHANG_OFF")) return;
        auto& o = g_magOff[hand];
        o.mag = id, o.gun = gunNo, o.till = NowSec() + 2, o.next = 0;
    };
    for (int i = 0; i < 2 && h < 0; i++) if (PartnerHolding(i) && g_partHold[i].entry == kMagPart && g_partHold[i].which == id) h = i;  // asked again meanwhile
    if (g_palmNo[no & 3] == no && no) return void(g_palmNo[no & 3] = 0);  // yours since you asked: magpalm.inc
    if (h < 0 || !PartnerHolding(h) || g_partHold[h].entry != kMagPart || g_partHold[h].which != id) {
        NLOG("%s is out of your friend's gun; %s, so it falls (120)", NN(*c), knock ? "you knocked its latch" : "your hand had let go");
        nobody(0);
        return;
    }
    g_magPull[h].no = 0;  // nothing to tell them: it's done
    const uint32_t gunId = g_partHold[h].gun;
    PartnerLetGo(h);
    Il2CppObject *m = !c->mine ? PlainMag(*c) : nullptr, *ih = HandOf(g_netPlayer, h);
    if (!m || !UAlive(ih) || c->kind == NK_LEFT || c->kind == NK_RIGHT || UAlive(RefAt(ih, IT.offHoldInteractable))) return nobody(h);  // they caught it
    if (HostOf(*c)) DetachBody(c->key);  // joined to the copy of the gun: out of the group first, or the hand would have the gun
    if (epoch > c->epoch) c->epoch = epoch;
    if (known) c->rounds = rounds;
    MakeMine(id);
    c = NetById(id);
    Vec3 where;
    Il2CppObject *in2 = c && UAlive(c->key) ? SafeInvoke(MG.mRoot, m, nullptr, "looking at a magazine") : nullptr, *gp = UAlive(in2) ? MagGrip(*c, GetPos(CallObj0(H.mCompTransform, ih)), h, &where) : nullptr;
    if (!c || !UAlive(in2)) return;
    const bool inWell = MagNatOut(h, *c, gunId);
    MagCame(id);
    int input = 0;  // InteractionHand.GrabInput.Generic, as the game's own release button does it
    void* a[3] = {in2, gp, &input};
    SafeInvoke(MG.mGrab, ih, a, "a magazine into your hand");
    NLOG("%s of your friend's gun is in your hand, with %d round(s): yours now%s (120)", NN(*c), known ? RoundSum(rounds) : -1, inWell ? ", still in its well: you pull it out" : "");
}
static const int kMagOutWhat = PartnerAddWhat({1, "magazine out", "MAGOUT_OFF", MagOutDo, MagOutAnswer, MW_SEATED});  // its first question only says: my hand is on it

// ==== in ====

static struct { uint32_t mag = 0, no = 0; bool away = false; double wait = 0; Pose grip = kNoPose; bool gripped = false; double gripAt = 0, clearAt = 0; } g_magIn[2];
struct MagGift { uint32_t no, mag; double at; };
static std::vector<MagGift> g_magGifts;  // asked to go into their gun: when their game claims it, your hand gives it

// How far off the way into the well it is: 0 not near, 1 near, 2 on it
static int MagAtWell(Il2CppObject* well, const Pose& mag) {
    if (Dist2(PosOf(WellPose(well)), PosOf(mag)) > 0.45f * 0.45f) return 0;
    int best = 0;
    for (int i = 0; i <= 8 && best < 2; i++) {
        Pose p;
        if (!MagPoseAt(well, i / 8.0f, &p)) return 0;
        float d = sqrtf(Dist2(PosOf(p), PosOf(mag))), a = PoseAngle(p, mag);
        if (d < 0.04f && a < 30) best = 2;
        else if (d < 0.07f && a < 45) best = 1;
    }
    return best;
}
// Along the way in: how deep, how far beside it, how far turned, how long the way is
struct MagWay { float t = 0, off = 1e9f, turn = 0, len = 0; };
static bool MagAlong(Il2CppObject* well, const Pose& mag, MagWay* out) {
    Pose a, b;
    if (Dist2(PosOf(WellPose(well)), PosOf(mag)) > 0.45f * 0.45f || !MagPoseAt(well, 0, &a)) return false;
    MagWay r;
    for (int i = 1; i <= 8; i++, a = b) {
        if (!MagPoseAt(well, i / 8.0f, &b)) return false;
        Vec3 w = {b.px - a.px, b.py - a.py, b.pz - a.pz}, d = {mag.px - a.px, mag.py - a.py, mag.pz - a.pz};
        float l2 = w.x * w.x + w.y * w.y + w.z * w.z, k = l2 > 1e-8f ? (d.x * w.x + d.y * w.y + d.z * w.z) / l2 : 0;
        r.len += sqrtf(l2);
        k = k > 1 ? 1 : k < 0 && i > 1 ? 0 : k;  // before the mouth it goes on straight
        Vec3 at = {a.px + w.x * k, a.py + w.y * k, a.pz + w.z * k};
        float off = sqrtf(Dist2(at, PosOf(mag)));
        if (off < r.off) r.off = off, r.t = (i - 1 + k) / 8.0f, r.turn = PoseAngle(k <= 0 ? a : Lerp(a, b, k), mag);
    }
    *out = r;
    return true;
}
static Pose MagWhole(Il2CppObject* m, const NetItem& n) { return PoseRel(GoPose(CallObj0(H.mCompGameObject, m)), GoPose(KeyGo(n.key))); }  // the item as its Magazine sees it (a pair)

// Magazine and well let each other through while it slides, and until it's clear of the gun again
struct MagSoft { GcHandle well, mag; double look; };
static std::vector<MagSoft> g_magSoft;
static void MagTouch(Il2CppObject* well, Il2CppObject* mag, bool touch) {
    if (!MG.mColl || !UAlive(well) || !UAlive(mag)) return;
    bool both = true;
    void* a[3] = {mag, &touch, &both};
    SafeInvoke(MG.mColl, well, a, "a magazine sliding into a gun");
}
static void MagSoften(Il2CppObject* well, Il2CppObject* mag, double now) {
    for (auto& s : g_magSoft)
        if (il2cpp_gchandle_get_target(s.well) == well && il2cpp_gchandle_get_target(s.mag) == mag) return void(s.look = now + 0.25);
    MagTouch(well, mag, false);
    g_magSoft.push_back({il2cpp_gchandle_new(well, false), il2cpp_gchandle_new(mag, false), now + 0.25});
}
static void MagSoftFrame(double now) {
    for (size_t i = 0; i < g_magSoft.size();) {
        MagSoft& s = g_magSoft[i];
        if (now < s.look) { i++; continue; }
        s.look = now + 0.25;
        Il2CppObject *w = il2cpp_gchandle_get_target(s.well), *m = il2cpp_gchandle_get_target(s.mag);
        const bool alive = UAlive(w) && UAlive(m), seated = alive && UAlive(RefAt(m, NA.offMagWell));  // in a well for real: the game sees to it
        if (alive && !seated && MagAtWell(w, GoPose(CallObj0(H.mCompGameObject, m)))) { i++; continue; }
        if (alive && !seated) MagTouch(w, m, true);
        FreeHandle(s.well), FreeHandle(s.mag);
        g_magSoft.erase(g_magSoft.begin() + (long)i);
    }
}

// yours, sliding into their gun
static struct MagSlide { uint32_t mag = 0, gun = 0; int well = 0, which = 0; float t = 0; bool armed = true; } g_magSlide[2];
static struct { HandEntry last = {}; double sentAt = -1e9; int ends = 0; } g_magSlideSaid[3];  // the third: one no hand has, magknock.inc
static void MagSlideEnd(int h, const char* why) {
    auto& s = g_magSlide[h];
    if (!s.mag) return;
    NLOG("...the magazine: %s, %.0f %% in (121)", why, s.t * 100);
    s = {};
    g_magSlideSaid[h].ends = 3;
}
static bool WellSeemsFull(NetItem& gun, Il2CppObject* well) {  // the copy's own well doesn't know: look at what they said is in the gun
    Pose seat;
    if (!MagPoseAt(well, 1, &seat)) return true;
    for (auto& c : g_net)
        if (MagInGun(c.id, gun) && MagOf(c.key))
            for (Il2CppObject* m : MagScripts(c.key))
                if (Dist2(PosOf(PoseMul(c.cur, PoseRel(GoPose(KeyGo(c.key)), GoPose(CallObj0(H.mCompGameObject, m))))), PosOf(seat)) < 0.08f * 0.08f) return true;
    return false;
}
static bool AskMagIn(int h, NetItem& n, NetItem& g, Il2CppObject* w, int which, double now) {
    auto& s = g_magIn[h];
    Pose rel = PoseRel(GoPose(KeyGo(g.key)), WellPose(w));
    Wr r;
    r.u32(n.id), r.u32(n.epoch), r.f(rel.px), r.f(rel.py), r.f(rel.pz), r.u8((uint8_t)which);
    PutMagRounds(r, n);
    r.u8(g_magNat[h].mag == n.id);  // it clicked in your game already, and that sound is on its way: theirs seats it without
    s.no = PartnerAsk(2, g, r.s);
    if (s.no) g_magGifts.push_back({s.no, n.id, now});
    return s.no != 0;
}
// How deep it is goes to their game, 30 times a second
static void MagSay(int h, NetItem& n, NetItem& g, int well, int which, float t, double now) {
    auto& said = g_magSlideSaid[h];
    if (now - said.sentAt < 1.0 / 30) return;
    said.sentAt = now, said.ends = 0;
    HandEntry e = {};
    e.id = g.id, e.epoch = g.epoch, e.kind = PK_MAG, e.which = (uint8_t)(well | which << 4);
    e.a[0] = t < 0 ? 0 : t > 1 ? 1 : t, e.a[1] = (float)(n.id & 0xffff), e.a[2] = (float)(n.id >> 16);
    if (h < 2) PartHand(e, GoTr(KeyGo(n.key)), h);
    else e.hand = 3, e.rot[3] = 32767;
    said.last = e;
    SendPart(e);
}

// ==== your magazine in the well of their gun, by the game itself ====
static bool MagWellSnaps(Il2CppObject* well) {  // a gun whose magazine has no way in: it's in or out
    Pose a, b;
    if (!MagPoseAt(well, 0, &a) || !MagPoseAt(well, 1, &b)) return true;
    return Dist2(PosOf(a), PosOf(b)) < 1e-6f && PoseAngle(a, b) < 1;
}
static float MagDepth(Il2CppObject* well) {
    Il2CppObject* i = RefAt(well, MG.offInteg);
    return i ? *(float*)((char*)i + MG.offPos) : 0;
}
static NetItem* MagNatSounds() { return g_magNatNow ? NetById(g_magNatNow) : nullptr; }
// Magazine.OnUpdate: a magazine that has clicked in gives the hand on it to the gun's main grip, as it does on your own gun
struct MagFlags { GcHandle e; bool own, give; };
static std::vector<MagFlags> g_magFlags[2];
static void MagHandBack(int h) {
    for (auto& f : g_magFlags[h]) {
        if (Il2CppObject* e = il2cpp_gchandle_get_target(f.e)) *(bool*)((char*)e + MG.offOwnHold) = f.own, *(bool*)((char*)e + MG.offGive) = f.give;
        FreeHandle(f.e);
    }
    g_magFlags[h].clear();
}
static void MagHandStays(int h, NetItem& n) {
    MagHandBack(h);
    if (!MG.offOwnHold || !MG.offGive || !PieceOn("MAGGRAB_OFF")) return;
    for (Il2CppObject* mag : MagScripts(n.key)) {
        Il2CppObject* arr = RefAt(mag, MG.offGps);
        for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && i < 32; i++) {
            Il2CppObject* e = (Il2CppObject*)ArrayAt(arr, i);
            if (!e) continue;
            bool &own = *(bool*)((char*)e + MG.offOwnHold), &give = *(bool*)((char*)e + MG.offGive);
            g_magFlags[h].push_back({il2cpp_gchandle_new(e, false), own, give});
            own = true, give = false;
        }
    }
}
// Your hand jumped from that magazine to that gun all the same: is it (or was it just now) going in there?
static bool MagJumped(int h, const NetItem& gun) {
    return PieceOn("MAGGRAB_OFF") && (g_magNat[h].mag ? g_magNat[h].gun == gun.id : g_magNatWas[h].gun == gun.id && NowSec() - g_magNatWas[h].at < 0.2);
}
static NetItem* PalmMateItem(NetItem& n);  // magpalm.inc: the one it's palmed with
static void PalmHandAgain(int h, NetItem& n);
static void MagHandAgain(int h) {  // ...then back onto the magazine
    NetItem* n = NetById(g_magNat[h].mag);
    if (n && n->mine && PalmMateItem(*n)) return PalmHandAgain(h, *n);
    Il2CppObject *ih = g_netPlayer ? HandOf(g_netPlayer, h) : nullptr, *m = n && n->mine ? PlainMag(*n) : nullptr, *in = m ? SafeInvoke(MG.mRoot, m, nullptr, "looking at a magazine") : nullptr;
    if (!UAlive(ih) || !UAlive(in) || KeyVrb(n->key) != n->key || UAlive(RefAt(ih, IT.offHoldInteractable))) return;
    Vec3 where;
    int input = 0;
    void* a[3] = {in, MagGrip(*n, GetPos(CallObj0(H.mCompTransform, ih)), h, &where), &input};
    SafeInvoke(MG.mGrab, ih, a, "your hand back onto the magazine");
}
// Why the well of a gun's copy can be full though nothing is seen in it
static bool MagWellFree(NetItem& gun, Il2CppObject* w, bool sure, bool clear) {
    Il2CppObject* in = RefAt(w, NA.offWellMag);
    if (!UAlive(in)) return true;
    if (SeatIn(w, false)) return sure && (!clear || SeatIn(w, true));  // theirs, as it is in their gun: gamegrip.inc
    if (!PieceOn("MAGWELLCLEAR_OFF")) return false;
    for (auto& s : g_magNat) if (s.mag && il2cpp_gchandle_get_target(s.well) == w) return false;  // yours, on its way in
    Il2CppObject *go = nullptr, *v = nullptr;
    size_t hid = gun.hidden.size();
    for (size_t i = 0; i < gun.hidden.size() && hid == gun.hidden.size(); i++) {
        Il2CppObject *g = il2cpp_gchandle_get_target(gun.hidden[i].go), *b = UAlive(g) ? GetComponent(g, NA.vrbType) : nullptr;
        if (!UAlive(b)) continue;
        for (Il2CppObject* m : MagScripts(b)) if (m == in) hid = i, go = g, v = b;
    }
    NetItem* c = nullptr;
    if (!go) {
        for (auto& x : g_net)
            if (!c && !x.lookalike && UAlive(x.key) && MagOf(x.key)) for (Il2CppObject* m : MagScripts(x.key)) if (m == in) c = &x;
        if (c && (c->mine || (!sure && MagInGun(c->id, gun)))) return false;  // really in it
        if (!c) {
            go = CallObj0(H.mCompGameObject, in), v = UAlive(go) ? GetComponent(go, NA.vrbType) : nullptr;
            if (!UAlive(v) || (GoActive(go) && !sure)) return false;  // one that nobody told us of, and it's seen: it's theirs
        } else v = c->key;
    }
    if (!clear) return true;
    if (*(bool*)((char*)w + NA.offWellLocked)) SafeInvoke(NA.mWellUnlock, w, nullptr, "unlocking a magazine");
    bool no = false;
    void* a[3] = {&no, &no, &no};
    WellRemove(w, a, "a leftover magazine out of the copy of a gun");
    if (g_copyWells.count(w)) WellTriggers(w, false);  // taking one out switches them on again
    const bool out = !UAlive(RefAt(w, NA.offWellMag)) && KeyVrb(v) == v;
    static int logs = 0;
    if (LogMore(logs, 40)) NLOG("the well of your friend's %s had %s in it here (%s): %s (120)", NN(gun), c ? NN(*c) : "a magazine", c ? "an item that isn't in there" : hid < gun.hidden.size() ? "it came with the copy, switched off" : "nobody's",
                          out ? "it's out, and free for the real one" : "it won't come out");
    if (!out) return false;
    if (go) SetActive(go, false), DestroyLater(go);
    if (hid < gun.hidden.size()) FreeHandle(gun.hidden[hid].go), gun.hidden.erase(gun.hidden.begin() + (long)hid);
    if (c) MakeFollower(*c), MagMeetAgain(c->id, gun.id);
    HeldSwap(gun);
    return true;
}
// It's out of the well, or has to be
static void MagNatEnd(int h, bool quiet, const char* why) {
    MagNat s = g_magNat[h];
    if (!s.mag) return;
    g_magNat[h] = {};
    g_magNatWas[h].mag = s.mag, g_magNatWas[h].gun = s.gun, g_magNatWas[h].at = NowSec();
    MagHandBack(h);
    Il2CppObject* w = il2cpp_gchandle_get_target(s.well);
    NetItem* n = NetById(s.mag);
    if (UAlive(w)) {
        if (quiet && UAlive(RefAt(w, NA.offWellMag))) {
            if (*(bool*)((char*)w + NA.offWellLocked)) SafeInvoke(NA.mWellUnlock, w, nullptr, "unlocking a magazine");
            bool no = false;
            void* a[3] = {&no, &no, &no};
            WellRemove(w, a, "a magazine out of the copy of a gun");
        }
        if (g_copyWells.count(w)) WellTriggers(w, false);  // taking one out switches them on again
    }
    FreeHandle(s.well);
    if (n && n->mine && UAlive(n->key)) SetVrbKinematic(n->key, false);
    if (NetItem* g = NetById(s.gun)) HeldSwap(*g);
    MagMeetAgain(s.mag, s.gun);
    g_magIn[h].mag = s.mag, g_magIn[h].away = true, g_magIn[h].gripped = false;
    g_magSlideSaid[h].ends = 3;
    if (n) NLOG("your %s: %s, it was %.0f %% in (121)", NN(*n), why, s.t * 100);
}
static void MagNatLeave(const NetItem& gun) {
    for (int h = 0; h < 2; h++) if (g_magNat[h].mag && g_magNat[h].gun == gun.id) MagNatEnd(h, true, "the gun it was going into is another now");
}
// 0.66: two palmed magazines go in as they are, as one body (PALMPAIR_OFF; magpalm.inc)
static bool MagFreeOf(const NetItem& n, const NetItem& g) {
    Il2CppObject* r = KeyVrb(n.key);
    return r == n.key || (PieceOn("PALMPAIR_OFF") && r != KeyVrb(g.key) && r != g.key && PalmMateItem(const_cast<NetItem&>(n)));
}
static void MagPut(NetItem& n, const Pose& p) {  // the magazine there, and what it's palmed with along
    Il2CppObject* tr = KeyTransform(n.key);
    const Pose to = KeyVrb(n.key) == n.key ? p : PoseMul(p, PoseRel(GoPose(KeyGo(n.key)), ReadPose(tr)));
    SetPosRot(tr, PosOf(to), {to.qx, to.qy, to.qz, to.qw});
}
// Both hands are yours on your own gun, so they hardly move against each other
static float MagRoom(Il2CppObject* w, double now) {  // how much of it, 0 to 1
    if (!PieceOn("MAGROOM2_OFF")) return 1;
    for (auto& s : g_magNat) if (s.mag && il2cpp_gchandle_get_target(s.well) == w) {
        const float d = MagDepth(w);
        if (d > s.deepest) s.deepest = d;
        return s.out ? 0.f : now - s.since < (PieceOn("MAGMOUTH_OFF") ? 0.8 : 0.3) && s.deepest < 0.35f ? 1.f : 0.33f;  // a real hand took five tries at an AK, out again at -27 % within the second
    }
    return 0;
}
static void MagTick(Il2CppObject* w) {
    const float some = MG.offHingeMove && MG.offExtract && MG.offWay && MG.offLen && PieceOn("MAGROOM_OFF") ? MagRoom(w, NowSec()) : 0;
    if (!(some > 0)) return void(SafeInvoke(MG.mTick, w, nullptr, "a magazine in the well of your friend's gun"));
    float &move = *(float*)((char*)w + MG.offHingeMove), &out = *(float*)((char*)w + MG.offExtract);
    const float len = *(float*)((char*)w + MG.offLen), was = move, had = out, room = some * (*(int*)((char*)w + MG.offWay) == 2 ? 0.15f : len > 0.01f ? 0.02f / len : 0);
    move = was + 0.03f * some, out = had - room;
    const float set = out;
    SafeInvoke(MG.mTick, w, nullptr, "a magazine in the well of your friend's gun");
    if (!UAlive(w)) return;
    move = was;
    if (out == set || (out < had && PieceOn("MAGROOM2_OFF"))) out = had;
}
// Into the well: from the mouth as the game does it (depth below 0), or at a depth
static bool MagNatPut(int h, NetItem& n, NetItem& g, Il2CppObject* w, int wi, Il2CppObject* m, int which, float depth, double now) {
    const Pose was = PoseRel(GoPose(KeyGo(g.key)), GoPose(KeyGo(n.key)));
    bool quiet = depth > 0;
    void* a[3] = {m, &depth, &quiet};
    g_magNatNow = n.id;
    const bool in = BoxedTrue(SafeInvoke(NA.mWellInsert, w, a, "your magazine into the copy of a gun")) && RefAt(w, NA.offWellMag) == m;
    g_magNatNow = 0;
    if (!in) return false;
    MagHandStays(h, n);
    if (!MagFreeOf(n, g)) {
        bool at_once = true;
        void* b[2] = {n.key, &at_once};
        SafeInvoke(MG.mUnaffix, g.key, b, "your magazine is a body of its own");
    }
    g_magNat[h] = {n.id, g.id, wi, which, il2cpp_gchandle_new(w, false), MagDepth(w), was, now, 0, depth > 0};
    if (!MagFreeOf(n, g)) {
        static int logs = 0;
        if (LogMore(logs, 10)) LOG("your %s and your friend's %s can't be told apart in the well: slid by the mod instead (121)", NN(n), NN(g));
        MagNatEnd(h, true, "it can't stay in it");
        g_magNatBad = g.id;
        return false;
    }
    SetVrbKinematic(n.key, true);
    HeldSwap(g);  // joined and taken apart again: their gun has another body by now, and goes on being pulled by their hand
    MagSlideEnd(h, "the game's own well has it");
    return true;
}
static bool MagNatOut(int h, NetItem& c, uint32_t gunId) {  // it's yours since just now, and sat in their gun
    NetItem* g = NetById(gunId);
    if (!MagNatOn() || !g || !GunInTheirHand(*g) || g_magNat[h].mag) return false;
    std::vector<Il2CppObject*> wells = WellsOf(*g);
    std::vector<Il2CppObject*> parts = MagScripts(c.key);
    const char* why = wells.empty() ? "it has no well here" : "it's too far from its well";
    // the second time round: it came out of this gun just now, so it was in one of its wells, wherever it's shown here
    for (int any = 0; any < (PieceOn("MAGWELLCLEAR_OFF") ? 2 : 1); any++)
    for (size_t i = 0; i < wells.size() && i < 16; i++)
        for (size_t k = 0; k < parts.size() && k < 16; k++) {
            Il2CppObject* w = wells[i];
            if (any ? !WellTakes(w, parts[k]) : !MagAtWell(w, GoPose(CallObj0(H.mCompGameObject, parts[k])))) continue;
            if (MagWellSnaps(w)) { why = "it has no way out, it snaps"; continue; }
            if (!MagWellFree(*g, w, true, true)) { why = "the well is full here"; continue; }
            const float lock = MG.offLockAt ? *(float*)((char*)w + MG.offLockAt) : 0.9f;
            MagInsertable(c.key, true);
            if (MagNatPut(h, c, *g, w, (int)i, parts[k], (int)k, lock > 0.1f && lock < 1 ? lock - 0.03f : 0.85f, NowSec())) return true;
            why = "the well didn't take it";
        }
    NLOG("%s of your friend's %s doesn't slide out of its well, it's in your hand at once: %s (120)", NN(c), NN(*g), why);
    return false;
}
static bool MagNatFrame(int h, double now) {  // true: this hand's magazine is in a well of theirs
    auto& s = g_magNat[h];
    if (!s.mag) return false;
    NetItem *n = NetById(s.mag), *g = NetById(s.gun);
    Il2CppObject *w = il2cpp_gchandle_get_target(s.well), *m = n && n->mine && UAlive(n->key) ? MagPart(*n, (uint32_t)s.which) : nullptr;
    if (!m || !g || !UAlive(w) || !GunInTheirHand(*g) || !MagFreeOf(*n, *g)) return MagNatEnd(h, true, !m ? "it isn't yours any more" : "their gun isn't in their hand any more"), false;
    if (RefAt(w, NA.offWellMag) != m) return MagNatEnd(h, false, "it's out of their gun"), false;
    // The release was theirs, in their game
    const bool freed = MG.offFree && now < s.freeTill && MagDepth(w) > (MG.offLockAt ? *(float*)((char*)w + MG.offLockAt) : 0.9f) - 0.02f;
    if (freed) *(bool*)((char*)w + MG.offFree) = true;
    g_wellRuns = w, g_magNatNow = n->id;
    MagTick(w);
    g_wellRuns = nullptr, g_magNatNow = 0;
    if (freed && UAlive(w)) *(bool*)((char*)w + MG.offFree) = false;
    n = NetById(s.mag);
    if (!n || !s.mag) return false;
    if (RefAt(w, NA.offWellMag) != m) return MagNatEnd(h, false, n->heldLocal ? "you pulled it out again, nothing was asked" : "it fell out again"), false;
    s.t = MagDepth(w);
    if (NetItem* mate = PieceOn("MAGSHOVE_OFF") ? PalmMateItem(*n) : nullptr) MagMeetWant(*mate, KeyVrb(g->key), false, now);
    if (PieceOn("MAGSHOVE_OFF")) MagMeetWant(*n, KeyVrb(g->key), true, now);  // it's put there, held still: it shoved the gun in their hand up and away
    const bool locked = *(bool*)((char*)w + NA.offWellLocked);
    Pose p;
    if (MagPoseAt(w, s.t < 0 ? 0 : s.t > 1 ? 1 : s.t, &p)) {
        p = PoseMul(p, MagWhole(m, *n));
        const float k = (float)((now - s.since) / 0.12);  // from where you had it into the well, not in one jump
        if (k < 1) p = Lerp(PoseMul(GoPose(KeyGo(g->key)), s.from), p, k < 0 ? 0 : k);
        MagPut(*n, p);
    }
    auto& in = g_magIn[h];
    if (in.mag != n->id) in = {}, in.mag = n->id;
    // After a no the well of the copy locks it again at once, and their game would be asked again and again, with a click each time
    const bool ends = PieceOn("MAGFULL_OFF");
    if (ends && locked && !s.asked && in.wait > 0 && (s.noes >= 4 || WellSeemsFull(*g, w))) {
        NLOG("...your %s comes out of your friend's %s again: %s (121)", NN(*n), NN(*g), s.noes >= 4 ? "their game won't have it" : "there's one in it already");
        MagNatEnd(h, true, "it isn't taken");
        g_magIn[h].away = false;  // not again before it was away from the well
        return false;
    }
    if (locked && !s.asked && !Unanswered(*n) && (!ends || now >= in.wait)) {
        if (AskMagIn(h, *n, *g, w, s.which, now)) {
            s.asked = now;
            NLOG("your %s clicks into your friend's %s: their game puts it in (121)", NN(*n), NN(*g));
        }
    } else if (locked && s.asked && !in.no) {
        bool waits = false;  // no answer yet is not a no: a late yes still gets it
        for (auto& q : g_magGifts) waits |= q.mag == n->id;
        if (!waits || now - s.asked > 3) {
            SafeInvoke(NA.mWellUnlock, w, nullptr, "their gun didn't take the magazine");
            NLOG("...their game didn't take it: it's loose in the well (121)");
            s.asked = 0;
            if (!waits) s.noes++;
        }
    }
    MagSay(h, *n, *g, s.well_i, s.which, s.t, now);
    return true;
}
static bool MagSlideFrame(int h, NetItem& n, double now) {  // false: it isn't sliding (any more)
    auto& s = g_magSlide[h];
    if (!s.mag) return false;
    NetItem* g = NetById(s.gun);
    if (n.id != s.mag || !g || !GunInTheirHand(*g)) return MagSlideEnd(h, "it isn't in their hand any more"), false;
    std::vector<Il2CppObject*> wells = WellsOf(*g);
    Il2CppObject *w = s.well < (int)wells.size() ? wells[s.well] : nullptr, *m = MagPart(n, s.which);
    if (!w || !m) return MagSlideEnd(h, "it's gone"), false;
    const Pose whole = MagWhole(m, n), free = PoseMul(PoseMul(PartnerHandPose(h), g_magIn[h].grip), PoseRel(whole, kNoPose));  // where your hand would have it
    MagWay at;
    if (!MagAlong(w, free, &at) || at.off > 0.08f || at.turn > 60 || at.t * at.len < -0.025f) {
        if (g_magIn[h].no) return true;  // they're putting it in this moment
        return MagSlideEnd(h, "you pulled it out again"), false;
    }
    if (!g_magIn[h].no && WellSeemsFull(*g, w)) return MagSlideEnd(h, "there's one in it"), g_magIn[h].away = false, false;
    s.t = at.t < 0 ? 0 : at.t > 1 ? 1 : at.t;
    if (s.t < 0.8f) s.armed = true;
    if (s.t >= 0.9f && s.armed && !g_magIn[h].no && now >= g_magIn[h].wait && !Unanswered(n) && AskMagIn(h, n, *g, w, s.which, now)) s.armed = false;
    Pose p;
    if (MagPoseAt(w, s.t, &p)) {
        p = PoseMul(p, whole);
        SetPosRot(KeyTransform(n.key), PosOf(p), {p.qx, p.qy, p.qz, p.qw});
    }
    MagSoften(w, m, now);
    MagSay(h, n, *g, s.well, s.which, s.t, now);
    return true;
}

// theirs, sliding into your gun
struct MagSlideTheirT { uint32_t mag = 0, gun = 0; int well = 0, which = 0; float t = 0, want = 0; double at = -1e9; };
static PerFriend<MagSlideTheirT[3]> g_magSlideTheirOf;
#define g_magSlideTheir g_magSlideTheirOf[g_who]
static Il2CppObject* MagSlideHand(NetItem& gun, const HandEntry& e, double now) {  // what their hand is shown on
    if (e.hand < 1 || e.hand > 3) return nullptr;
    MagSlideTheirT& s = g_magSlideTheir[e.hand - 1];
    if (!PieceOn("MAGIN_OFF") || !(e.a[0] >= 0 && e.a[0] <= 1) || e.a[1] < 0 || e.a[1] > 65535 || e.a[2] < 0 || e.a[2] > 65535) return nullptr;
    const uint32_t id = (uint32_t)e.a[1] | (uint32_t)e.a[2] << 16;
    if (e.flags & PF_END) {
        s = {};
        return nullptr;
    }
    NetItem* c = NetById(id);
    if (!c || c->mine || !gun.heldLocal || !PlainMag(*c)) return nullptr;
    if (s.mag != id || s.gun != gun.id) {
        s = {}, s.t = e.a[0];
        if (e.hand < 3) NLOG("your friend slides %s into your %s by hand (121)", NN(*c), NN(gun));
    }
    s.mag = id, s.gun = gun.id, s.well = e.which & 15, s.which = e.which >> 4, s.want = e.a[0], s.at = now;
    return CallObj0(U.mGoGetTransform, KeyGo(c->key));
}
// It's shown in the well, so nothing pulls it to their hand meanwhile, and from there it goes back to the hand
static bool MagAtWellHere(uint32_t id) {
    if (!PieceOn("MAGONEPULL_OFF")) return false;
    return AnyFriend([&] {
        for (auto& s : g_magSlideTheir) if (s.mag == id && NowSec() - s.at < 0.3) return true;
        return false;
    });
}
static void MagSlideTheirFrame(double now) {
    static double before = 0;
    const float dt = (float)fmin(now - before, 0.1), k = PieceOn("MAGNATIVE_OFF") ? 1 - expf(-dt / 0.035f) : 0.4f;  // 30 numbers a second: evened out alike at any frame rate
    before = now;
    EachFriend([&] { for (auto& s : g_magSlideTheir) {
        if (!s.mag) continue;
        NetItem *c = NetById(s.mag), *g = NetById(s.gun);
        if (now - s.at > 0.3 || !c || !g || c->mine || !g->mine || !UAlive(c->key) || !UAlive(g->key) || KeyVrb(c->key) != c->key) {
            s = {};
            continue;
        }
        std::vector<Il2CppObject*> wells = WellsOf(*g);
        Il2CppObject *w = s.well < (int)wells.size() ? wells[s.well] : nullptr, *m = MagPart(*c, s.which);
        Pose p;
        s.t += (s.want - s.t) * k;
        if (!w || !m || UAlive(RefAt(w, NA.offWellMag)) || !MagPoseAt(w, s.t, &p)) continue;
        p = PoseMul(p, MagWhole(m, *c));
        SetPosRot(KeyTransform(c->key), PosOf(p), {p.qx, p.qy, p.qz, p.qw});
        Pose base;
        bool shown;
        if (MagAtWellHere(s.mag)) {
            c->cur = p;
            if (BaseOf(*c, &base, &shown)) c->rel = PoseRel(base, p), c->curKind = c->kind, c->curParent = c->parent, c->gliding = false;
        }
        MagSoften(w, m, now);
    } });
}
static void MagSlideEnds(double now) {
    for (auto& r : g_magSlideSaid) {
        if (r.ends <= 0 || now - r.sentAt < 1.0 / 30) continue;
        r.ends--, r.sentAt = now, r.last.flags = PF_END;
        SendPart(r.last);
    }
}
static void PalmAtWell(int h);  // magpalm.inc
static bool PalmKeepFrame(int h, double now);
static void PalmLeftovers(int h, double now);
static void PalmWhyNot(int h, double now);
static void PalmTheirsFrame(int h);
static void MagInFrame(int h, double now) {
    PalmLeftovers(h, now), PalmKeepFrame(h, now), PalmWhyNot(h, now), PalmTheirsFrame(h);
    if (!g_magNat[h].mag) PalmAtWell(h);
    if (MagNatFrame(h, now)) return;
    auto& s = g_magIn[h];
    NetItem* n = nullptr;
    for (auto& x : g_net) if (x.mine && x.heldLocal && x.heldHand == h && UAlive(x.key) && KeyVrb(x.key) == x.key && MagOf(x.key)) n = &x;
    if (!n) {
        NetItem* x = NetById(g_magSlide[h].mag);
        MagSlideEnd(h, x && !x->mine ? "it's in, theirs now" : "your hand let go of it");
        s = {};
        return;
    }
    if (s.mag != n->id) MagSlideEnd(h, "another one in your hand"), s = {}, s.mag = n->id;  // just pulled out of there: it has to be away from it once
    if (MagSlideFrame(h, *n, now)) return;
    Il2CppObject* m = nullptr;
    Pose at = GoPose(KeyGo(n->key));
    {   // how it sits in your hand (evened out: while you move it lags a little behind)
        Pose grip = PoseRel(PartnerHandPose(h), at);
        // by time: a tenth at 90 pictures a second
        const float k = PieceOn("MAGGRIPEVEN_OFF") ? 1 - expf(-(float)fmin(fmax(now - s.gripAt, 0.0), 0.1) / 0.105f) : 0.1f;
        s.grip = s.gripped && Dist2(PosOf(s.grip), PosOf(grip)) < 0.05f * 0.05f ? Lerp(s.grip, grip, k) : grip, s.gripped = true, s.gripAt = now;
    }
    std::vector<Pose> parts;  // a pair: where each of the two is
    int near = 0;
    for (auto& g : g_net) {
        if (!GunInTheirHand(g) || Dist2(GetPos(KeyTransform(g.key)), PosOf(at)) > 0.8f * 0.8f) continue;
        if (parts.empty()) for (Il2CppObject* x : MagScripts(n->key)) parts.push_back(GoPose(CallObj0(H.mCompGameObject, x)));
        std::vector<Il2CppObject*> wells = WellsOf(g);
        // 0.64 On its way to the well yours was solid to their gun until it was in: it knocked against it with all the force of your hand
        if (MagMeetOn() && PieceOn("MAGNEAR_OFF"))
            for (Il2CppObject* w : wells) if (Dist2(PosOf(WellPose(w)), PosOf(at)) < 0.35f * 0.35f) { MagMeetWant(*n, KeyVrb(g.key), false, now); break; }
        for (size_t wi = 0; wi < wells.size() && wi < 16; wi++)
        for (size_t pi = 0; pi < parts.size() && pi < 16; pi++) {
            Il2CppObject* w = wells[wi];
            if (MagNatOn() && g_magNatBad != g.id && MagWellFree(g, w, false, false)) {  // the game's own way in: it says itself when
                const int k = MagAtWell(w, parts[pi]);
                if (k > near) near = k;
                if (!k || !s.away || now < s.wait || Unanswered(*n) || g_magNat[1 - h].gun == g.id) continue;
                if (!m) m = PlainMag(*n);
                Il2CppObject* it = m ? MagPart(*n, (uint32_t)pi) : nullptr;
                if (!it || !WellTakes(w, it) || WellSeemsFull(g, w) || !MagWellFree(g, w, false, true) || !MagNatPut(h, *n, g, w, (int)wi, it, (int)pi, -1, now)) continue;
                NLOG("your %s goes into the well of your friend's %s, as it would into yours (121)", NN(*n), NN(g));
                MagNatFrame(h, now);
                return;
            }
            MagWay way;
            int k = 0;
            bool slide = MagSlideOn();
            if (slide) {
                if (!MagAlong(w, parts[pi], &way)) continue;
                slide = way.len > 0.01f;
                if (slide) k = way.off > 0.07f || way.turn > 45 || way.t * way.len < -0.07f ? 0 : way.off < 0.05f && way.turn < 30 && way.t * way.len > -0.02f && way.t <= 0.35f ? 2 : 1;
            }
            if (!slide) k = MagAtWell(w, parts[pi]);
            if (k > near) near = k;
            if (k < 2 || !s.away || s.no || now < s.wait || Unanswered(*n)) continue;
            if (!m) m = PlainMag(*n);
            Il2CppObject* it = m ? MagPart(*n, (uint32_t)pi) : nullptr;
            if (!it || !WellTakes(w, it) || WellSeemsFull(g, w)) continue;
            if (slide) {
                auto& sl = g_magSlide[h];
                sl = {}, sl.mag = n->id, sl.gun = g.id, sl.well = (int)wi, sl.which = (int)pi;
                NLOG("your %s is at the mouth of your friend's %s: it slides in as far as you push it (121)", NN(*n), NN(g));
                MagSlideFrame(h, *n, now);
                return;
            }
            AskMagIn(h, *n, g, w, (int)pi, now);
            s.away = false;
            return;
        }
    }
    // Just pulled out, it's still beside the well: one moment out of its reach and it went back in, out of your hand
    static int kept = 0;
    const bool fresh = now - MagCameAt(n->id) <= 20 && PieceOn("MAGCLEAR_OFF");
    if (near && fresh && s.clearAt > 0 && !s.away && LogMore(kept, 20)) NLOG("your %s, just out of your friend's gun, was off its well for %.0f ms and is at it again: kept out (121)", NN(*n), (now - s.clearAt) * 1000);
    if (near) s.clearAt = 0;
    else if (s.clearAt <= 0) s.clearAt = now;
    if (!near && (!fresh || now - s.clearAt >= 0.2)) s.away = true;
}
static struct { uint32_t gun = 0; double freeAt = 0; } g_latchRest;  // LatchRests
static struct { uint32_t mag = 0, gun = 0; double at = -1e9; } g_magSeat;  // given a moment ago, and it was all the way in
static uint32_t MagSeatedIn(uint32_t mag) { return g_magSeat.mag == mag && NowSec() - g_magSeat.at < 0.05 && PieceOn("MAGSEAT_OFF") ? g_magSeat.gun : 0; }
static bool PalmStays(NetItem& n);  // magpalm.inc
// 0.70. [R] In the game the hand stays on a magazine that has clicked in
static struct { uint32_t mag = 0, gun = 0; GcHandle gp = 0; double at = -1e9; } g_magOn[2];
static void MagStaysInHand(int h, uint32_t mag, uint32_t gun) {
    Il2CppObject *ih = g_netPlayer && PieceOn("MAGGOESON_OFF") ? HandOf(g_netPlayer, h) : nullptr, *gp = UAlive(ih) && NA.offGrabPoint ? RefAt(ih, NA.offGrabPoint) : nullptr;
    FreeHandle(g_magOn[h].gp);
    g_magOn[h].gp = 0, g_magOn[h].mag = 0;
    if (UAlive(gp)) g_magOn[h].mag = mag, g_magOn[h].gun = gun, g_magOn[h].gp = il2cpp_gchandle_new(gp, false), g_magOn[h].at = NowSec();
}
static bool MagGoesOn(int h, double now, uint32_t* gun, int* entry, PartSpot* s) {
    auto& o = g_magOn[h];
    if (!o.mag) return false;
    NetItem *g = NetById(o.gun), *c = g ? MagInGun(o.mag, *g) : nullptr;
    Il2CppObject* gp = il2cpp_gchandle_get_target(o.gp);
    const bool waits = now - o.at < 0.6 && g && GunInTheirHand(*g) && UAlive(gp);
    if (waits && !c) return false;  // that it's in the gun comes in a moment
    if (waits) {
        Il2CppObject* tr = CallObj0(H.mCompTransform, gp);
        *s = PartSpot(), s->part = c->key, s->at = CallObj0(U.mGoGetTransform, KeyGo(c->key)), s->gp = gp, s->where = GetPos(tr), s->which = c->id, s->reached = true;
        *gun = o.gun, *entry = kMagPart;
        static int logs = 0;
        if (LogMore(logs, 20)) NLOG("your hand stays on %s in your friend's %s (121)", NN(*c), NN(*g));
    }
    FreeHandle(o.gp), o.gp = 0, o.mag = 0;
    return waits;
}
static bool MagGiven(NetItem& n) {  // their game claims a magazine you have: it's in their gun, as you asked
    for (size_t i = 0; i < g_magGifts.size(); i++) {
        if (g_magGifts[i].mag != n.id) continue;
        g_magGifts.erase(g_magGifts.begin() + (long)i);
        for (int h = 0; h < 2; h++) if (g_magNat[h].mag == n.id) {
            g_magSeat.mag = n.id, g_magSeat.gun = g_magNat[h].gun, g_magSeat.at = NowSec();
            g_latchRest.gun = g_magNat[h].gun, g_latchRest.freeAt = 0;
            if (PalmStays(n)) continue;  // two in your hand, and still one: magpalm.inc
            MagStaysInHand(h, n.id, g_magNat[h].gun);
            MagNatEnd(h, true, "it's in, theirs now");
        }
        LoosedGiven(n.id);
        if (HostOf(n) && !PalmStays(n)) DetachBody(n.key);  // in a gun of yours by now: out first, so that the gun stays in your hand
        LOG("your %s goes into your friend's gun: your hand gives it (120)", NN(n));
        return true;
    }
    return false;
}
static bool MagInDo(NetItem& gun, Rd& in, int, Wr& out, uint8_t& why) {
    uint32_t id = in.u32(), epoch = in.u32();
    Vec3 spot;
    spot.x = in.f(), spot.y = in.f(), spot.z = in.f();
    const int which = in.u8();
    std::vector<NetItem::RoundList> rounds;
    bool known = GetMagRounds(in, &rounds);
    bool quiet = in.u8() != 0;  // it clicked in their game: that sound comes from them
    NetItem* c = NetById(id);
    Il2CppObject* m = !in.bad && c && !c->mine ? PlainMag(*c) : nullptr;
    why = MW_HAND;
    if (m && MagInMyHand(*c, nullptr)) return false;
    why = MW_COPY;
    if (!m || KeyVrb(c->key) != c->key || !(m = MagPart(*c, (uint32_t)which))) return false;  // no real one here
    Pose g = GoPose(KeyGo(gun.key)), at = PoseMul(g, {spot.x, spot.y, spot.z, 0, 0, 0, 1});
    Il2CppObject* well = nullptr;
    float bd = 1e9f;
    bool fits = false;
    for (Il2CppObject* w : WellsOf(gun)) {
        if (!WellTakes(w, m)) continue;
        fits = true;
        float d = Dist2(PosOf(WellPose(w)), PosOf(at));
        if (!UAlive(RefAt(w, NA.offWellMag)) && d < bd) bd = d, well = w;
    }
    why = fits ? MW_FULL : MW_FIT;
    if (!well) return false;
    // What it holds first, and not held still: joined to the gun it would hold the gun still too
    if (known) c->rounds = rounds, ApplyRounds(*c);
    SetCopyShown(*c, true);
    SetVrbKinematic(c->key, false);
    c->following = false;
    MagInsertable(c->key, true);
    float pos = 1.0f;
    void *a[3] = {m, &pos, &quiet}, *a2[1] = {&quiet};
    if (!BoxedTrue(SafeInvoke(NA.mWellInsert, well, a, "your friend's magazine into your gun"))) {
        MagInsertable(c->key, false);
        MakeFollower(*c);  // as it was
        why = MW_FIT;
        return false;
    }
    SafeInvoke(NA.mWellLock, well, a2, "seating a magazine");  // says no when the well did that itself
    if (epoch > c->epoch) c->epoch = epoch;
    MakeMine(id);  // their hand gives it when it hears that: MagGiven
    UnfreezeGroup(KeyVrb(gun.key));
    out.u32(id);
    return true;
}
static void MagInAnswer(uint32_t no, uint32_t, int result, uint8_t why, Rd&) {
    for (auto& s : g_magIn) if (s.no == no) s.no = 0, s.wait = NowSec() + 0.5;
    if (result == PA_NO && why == PW_TIMEOUT) return;  // no answer yet: a late yes still gets it
    for (size_t i = g_magGifts.size(); i-- > 0;) if (g_magGifts[i].no == no) g_magGifts.erase(g_magGifts.begin() + (long)i);
}
static const int kMagInWhat = PartnerAddWhat({2, "magazine in", "MAGIN_OFF", MagInDo, MagInAnswer});

// ==== how deep the magazine is in the gun of the one who holds it, shown on the friend's copy ====
struct MagTell { uint32_t mag = 0, gun = 0; float t = -1; double sent = -1e9; int more = 0; bool locked = true, seen = false; HandEntry last = {}; };
static std::vector<MagTell> g_magTell;
static float MagClock() { return (float)fmod(NowSec(), 1000.0); }
static bool MagDepthOn() { return MG.offInteg && MG.offPos && PieceOn("MAGDEPTH_OFF"); }
static void MagTellFrame(double now) {
    for (auto& s : g_magTell) s.seen = false;
    for (auto& c : g_net) {
        if (!c.mine || c.lookalike || !UAlive(c.key) || KeyVrb(c.key) == c.key) continue;
        NetItem* g = HostOf(c);
        if (!g || !g->mine || !g->heldLocal || !MagOf(c.key)) continue;
        for (Il2CppObject* m : MagScripts(c.key)) {
            Il2CppObject* w = RefAt(m, NA.offMagWell);
            if (!UAlive(w) || RefAt(w, NA.offWellMag) != m) continue;
            MagTell* s = nullptr;
            for (auto& x : g_magTell) if (x.mag == c.id) s = &x;
            const bool locked = *(bool*)((char*)w + NA.offWellLocked);
            if (!s) {
                if (g_magTell.size() >= 8) break;
                g_magTell.push_back({}), s = &g_magTell.back(), s->mag = c.id;
            }
            s->seen = true, s->gun = g->id;
            const float d = MagDepth(w), t = locked ? 1 : !(d > 0) ? 0 : d > 1 ? 1 : d;
            if (!locked || locked != s->locked) s->more = 3;
            s->locked = locked;
            if (s->more <= 0 || now - s->sent < 1.0 / 31) break;
            const float was = s->t, ago = (float)(now - s->sent);
            s->more--, s->sent = now, s->t = t;
            std::vector<Il2CppObject*> wells = WellsOf(*g);
            HandEntry e = {};
            for (size_t i = 0; i < wells.size() && i < 16; i++) if (wells[i] == w) e.which = (uint8_t)i;
            e.id = g->id, e.epoch = g->epoch, e.kind = PK_DEPTH, e.hand = 1, e.flags = locked ? PF_SEATED : 0;
            e.a[0] = t, e.a[1] = (float)(c.id & 0xffff), e.a[2] = (float)(c.id >> 16), e.at[0] = MagClock(), e.rot[3] = 32767;
            if (ago < 0.1f) e.at[1] = was, e.at[2] = ago;  // the one before too: a lost packet is made up for by the next
            s->last = e;
            SendPart(e);
            break;
        }
    }
    for (size_t i = 0; i < g_magTell.size();) {
        MagTell& s = g_magTell[i];
        if (s.seen) { i++; continue; }
        if (!(s.last.flags & PF_END)) s.last.flags = PF_END, s.more = 3;
        if (s.last.kind != PK_DEPTH || s.more <= 0) { g_magTell.erase(g_magTell.begin() + (long)i); continue; }
        if (now - s.sent >= 1.0 / 31) s.more--, s.sent = now, s.last.at[0] = MagClock(), SendPart(s.last);
        i++;
    }
}
struct MagShow {
    uint32_t mag = 0, gun = 0;
    int well = 0, n = 0;
    struct { double t; float d; } s[6];  // the sender's clock, how deep; newest last
    double off = 0, at = -1e9, since = 0;  // our clock minus theirs, as little as it ever was; last heard
    bool seated = false, end = false;
    float shown = -1, least = 1, jump = 0;
    float out = 0;  // past the mouth, in your own hand: how far it's at the hand by now (0 to 1), and how it's turned in it
    Quat turn = {0, 0, 0, 1};
    int frames = 0;
};
static MagShow g_magShow[4];
static struct { uint32_t mag = 0; double t = 0; } g_magShown;  // the last one that was over, and their clock then
static void MagShowEnd(MagShow& r, const char* why) {
    static int logs = 0;
    NetItem* c = NetById(r.mag);
    if (c && r.frames > 2 && LogMore(logs, 60)) NLOG("%s slid in your friend's own gun: shown for %.1f s, %.0f %% out at most, largest step %.0f %%, then %s (120)", NN(*c), NowSec() - r.since, 100 - r.least * 100, r.jump * 100, why);
    if (r.n) g_magShown.mag = r.mag, g_magShown.t = r.s[r.n - 1].t;
    if (!strcmp(why, "it was out")) MagCame(r.mag);
    r = MagShow();
}
static void MagDepthHear(NetItem& gun, const HandEntry& e, double now) {
    if (gun.mine || e.epoch < gun.epoch || !MagDepthOn() || !(e.a[0] >= 0 && e.a[0] <= 1) || !(e.at[0] >= 0 && e.at[0] <= 1000)) return;
    if (!(e.a[1] >= 0 && e.a[1] <= 65535) || !(e.a[2] >= 0 && e.a[2] <= 65535)) return;
    const uint32_t id = (uint32_t)e.a[1] | (uint32_t)e.a[2] << 16;
    NetItem* c = NetById(id);
    if (!c || c->mine || c->lookalike) return;
    MagShow* r = nullptr;
    for (auto& x : g_magShow) if (x.mag == id) r = &x;
    if (!r) {
        if (e.flags & (PF_SEATED | PF_END)) return;  // only seated or out: nothing slides
        const double since = fmod(e.at[0] - g_magShown.t + 2000.0, 1000.0);
        if (g_magShown.mag == id && (since > 500 || since == 0)) return;  // one that was on its way for long: it's locked by now
        for (auto& x : g_magShow) if (!x.mag) r = &x;
        if (!r) return;
        *r = MagShow(), r->mag = id, r->since = now;
    }
    double t = e.at[0];
    if (r->n) {
        t += 1000.0 * floor((r->s[r->n - 1].t - t) / 1000.0 + 0.5);  // their clock begins again every 1000 s
        if (t <= r->s[r->n - 1].t) return;                           // an older one
    }
    r->off = r->n ? fmin(r->off + 0.0005, now - t) : now - t;
    r->gun = gun.id, r->well = e.which, r->at = now, r->seated = e.flags & PF_SEATED, r->end = e.flags & PF_END;
    if (r->end) return;
    auto add = [&](double when, float d) {
        if (r->n == 6) memmove(&r->s[0], &r->s[1], sizeof(r->s[0]) * 5), r->n--;
        r->s[r->n].t = when, r->s[r->n++].d = d;
    };
    if (e.at[1] >= 0 && e.at[1] <= 1 && e.at[2] > 0.001f && e.at[2] < 0.1f) {
        if (!r->n || t - e.at[2] > r->s[r->n - 1].t + 0.005) add(t - e.at[2], e.at[1]);
    } else if (!r->n && e.a[0] > 0.5f) add(t - 0.033, 1);  // it was seated until now
    add(t, r->seated ? 1 : e.a[0]);
}
// Your own hand pulls it out there: it follows your hand at once, not when their number has come back
struct MagPull { int hand = -1; Vec3 to = {}, spot = {}; };  // past the mouth: whose hand, where it has the spot, and the spot on the magazine
static struct { uint32_t mag = 0; double at = -1e9; } g_magPast[2];  // your hand had it past the mouth: when last
// Their word that it's yours is on its way: the hold isn't over meanwhile, whatever its copy does in that moment
static bool MagAwaits(const PartHold& p, int h) { return g_magPast[h].mag == p.which && p.entry == kMagPart && NowSec() - g_magPast[h].at < 0.7 && PieceOn("MAGWAIT_OFF"); }
static bool MagComing(const PartHold& p) {  // it's on its way out, or just out: your hand may be ahead of it (PartnerHand)
    if (p.entry != kMagPart || !p.puppet || !PieceOn("MAGHAND_OFF")) return false;
    const double now = NowSec();
    for (auto& r : g_magShow) if (r.mag == p.which && r.n && !r.seated && now - r.at < 0.6) return true;
    return now - MagCameAt(p.which) < 0.6;
}
static float MagOwnPull(const NetItem& c, Il2CppObject* w, Il2CppObject* m, float d, float newest, float was, float dt, bool loose, MagPull* past) {
    for (int h = 0; h < 2; h++) {
        PartHold& p = g_partHold[h];
        Vec3 to, from;
        Pose seat, mouth;
        if (!PartnerHolding(h) || p.entry != kMagPart || p.which != c.id || !MyPuppet(h, nullptr) || !PartnerPull(p, h, &to, &from) || !MagPoseAt(w, 1, &seat) || !MagPoseAt(w, 0, &mouth)) continue;
        const Pose spot = {p.onPart.x, p.onPart.y, p.onPart.z, 0, 0, 0, 1}, whole = MagWhole(m, c);
        const Vec3 a = PosOf(PoseMul(PoseMul(seat, whole), spot)), b = PosOf(PoseMul(PoseMul(mouth, whole), spot)), way = {b.x - a.x, b.y - a.y, b.z - a.z};
        const float l2 = VDot(way, way);
        if (l2 < 1e-4f) continue;
        float at = 1 - ((to.x - a.x) * way.x + (to.y - a.y) * way.y + (to.z - a.z) * way.z) / l2;
        if (loose && at < 0) past->hand = h, past->to = to, past->spot = p.onPart;
        if (!loose) at = fminf(fmaxf(at, newest - 0.5f), newest + 0.5f);
        at = fminf(fmaxf(at, 0.f), 1.f);
        return was >= 0 ? was + (at - was) * (1 - expf(-dt / 0.02f)) : at;
    }
    return d;
}
static void MagShowFrame(double now) {  // after the copies were placed
    static double before = 0;
    const float dt = (float)fmin(fmax(now - before, 0.0), 0.1);
    before = now;
    for (auto& r : g_magShow) {
        if (!r.mag) continue;
        NetItem *c = NetById(r.mag), *g = NetById(r.gun);
        if (!c || !g || c->mine || g->mine || !UAlive(c->key) || !UAlive(g->key) || !r.n || now - r.at > (r.out > 0 ? 0.6 : 0.4)) { MagShowEnd(r, r.end ? "it was out" : "nothing more was heard"); continue; }
        const double t = now - r.off - 0.07;
        const bool past = t >= r.s[r.n - 1].t;
        bool mine = false;  // your hand has it: until their game's word that it's yours
        for (int h = 0; h < 2 && r.out > 0; h++) mine |= PartnerHolding(h) && MagComing(g_partHold[h]) && g_partHold[h].which == c->id;
        if (past && r.end && !mine) { MagShowEnd(r, "it was out"); continue; }
        if ((c->kind != NK_ITEM || c->parent != g->id) && !(mine && c->kind == NK_WORLD && !HeldIsFree(*c))) continue;  // not in it yet, or not any more
        float d = r.s[0].d;
        for (int i = 1; i < r.n; i++)
            if (t >= r.s[i].t) d = r.s[i].d;
            else if (t > r.s[i - 1].t) { d = r.s[i - 1].d + (r.s[i].d - r.s[i - 1].d) * (float)((t - r.s[i - 1].t) / (r.s[i].t - r.s[i - 1].t)); break; }
        if (r.shown >= 0) d = r.shown + (d - r.shown) * (1 - expf(-dt / 0.02f));  // what's still missing isn't caught up in one jump
        std::vector<Il2CppObject*> wells = WellsOf(*g);
        Il2CppObject *w = r.well < (int)wells.size() ? wells[r.well] : nullptr, *m = MagOf(c->key);
        Pose p, base;
        bool shown;
        if (!w || !m) continue;
        MagPull out;
        d = MagOwnPull(*c, w, m, d, r.s[r.n - 1].d, r.shown, dt, !r.seated && r.s[r.n - 1].d < 0.9f && PieceOn("MAGHAND_OFF"), &out);
        if (!MagPoseAt(w, d, &p)) continue;
        if (HostOf(*c)) { DetachBody(c->key); MakeFollower(*c); HeldSwap(*g); }
        p = PoseMul(p, MagWhole(m, *c));
        if (out.hand >= 0 && r.shown >= 0 && r.shown < 0.1f) {  // out at the mouth: with the hand, the spot where it was taken stays under it
            if (r.out <= 0) {
                const Pose t = PoseRel(PartnerHandPose(out.hand), p);
                r.turn = {t.qx, t.qy, t.qz, t.qw};
                static int logs = 0;
                if (LogMore(logs, 40)) NLOG("%s is out of your friend's gun in your hand here, their game had it %.0f %% out: it stays in your hand (120)", NN(*c), 100 - r.s[r.n - 1].d * 100);
            }
            r.out = fminf(1, r.out + dt / 0.06f);
            MagMeetWant(*c, KeyVrb(g->key), true, now);  // it mustn't shove the gun on its way past
        } else r.out = fmaxf(0, r.out - dt / 0.06f);
        if (out.hand >= 0 && r.out > 0) {
            g_magPast[out.hand].mag = c->id, g_magPast[out.hand].at = now;
            const Pose hand = PartnerHandPose(out.hand);
            const Quat q = QMul({hand.qx, hand.qy, hand.qz, hand.qw}, r.turn);
            const Vec3 arm = QRot(q, out.spot);
            p = Lerp(p, {out.to.x - arm.x, out.to.y - arm.y, out.to.z - arm.z, q.x, q.y, q.z, q.w}, r.out);
        }
        SetPosRot(KeyTransform(c->key), PosOf(p), {p.qx, p.qy, p.qz, p.qw});
        c->cur = p;  // and from here it goes on, when this is over: PlaceCopy
        if (BaseOf(*c, &base, &shown)) c->rel = PoseRel(base, p), c->curKind = c->kind, c->curParent = c->parent, c->gliding = false;
        if (r.shown >= 0) r.jump = fmaxf(r.jump, fabsf(d - r.shown));
        r.shown = d, r.least = fminf(r.least, d), r.frames++;
        if (past && r.seated && d > 0.995f) MagShowEnd(r, "it was in");
    }
}

// Your thumb at the lever on the magazine, as on your own gun: it reaches for it and pushes while A or X is held
static struct { GcHandle gp = 0, lever = 0; float reach = 0, press = 0; } g_magThumb[2];
static void MagThumbSet(Il2CppObject* gp, Il2CppObject* lever, float reach, float press) {
    auto set = [&](size_t off, float v) {
        Il2CppObject* id = off ? RefAt(lever, off) : nullptr;
        void* a[2] = {id, &v};
        if (id) SafeInvoke(MG.mBlend, gp, a, "your thumb at a magazine's lever");
    };
    auto in01 = [](float v) { return v < 0 ? 0.f : v > 1 ? 1.f : v; };
    if (*(bool*)((char*)lever + MG.offUseReach)) {
        const float at = *(float*)((char*)lever + MG.offReachAt);
        set(MG.offReachId, at != 0 ? in01(reach / at) : 0), set(MG.offTouchId, at != 1 ? in01((reach - at) / (1 - at)) : 0);
    } else set(MG.offTouchId, reach);
    set(MG.offPressId, press);
}
static void MagPressFrame(double now) {
    static double before = 0;
    const float dt = (float)fmin(fmax(now - before, 0.0), 0.1);
    before = now;
    if (!MG.mBlend || !MG.offReachR || !MG.offReachL || !MG.offPressR || !MG.offPressL || !MG.offUseReach || !MG.offReachAt || !MG.offInts || !MG.offIntId || !MG.offIntSides || !MG.mHasInt) return;
    for (int h = 0; h < 2; h++) {
        auto& t = g_magThumb[h];
        const bool on = PartnerHolding(h) && g_partHold[h].entry == kMagPart && g_partHold[h].gp && PieceOn("MAGKINDS_OFF");
        Il2CppObject *gp = on ? il2cpp_gchandle_get_target(g_partHold[h].gp) : nullptr, *was = t.gp ? il2cpp_gchandle_get_target(t.gp) : nullptr, *lever = t.lever ? il2cpp_gchandle_get_target(t.lever) : nullptr;
        if (t.gp && gp != was) {  // off it: as it was
            if (UAlive(was) && lever && (t.reach > 0 || t.press > 0)) MagThumbSet(was, lever, 0, 0);
            FreeHandle(t.gp), FreeHandle(t.lever), t = {};
        }
        if (!UAlive(gp)) continue;
        if (!t.gp) {  // a new hold: is there a lever for this hand at this place?
            t.gp = il2cpp_gchandle_new(gp, false), lever = nullptr;
            NetItem *c = NetById(g_partHold[h].which), *gun = NetById(g_partHold[h].gun);
            Il2CppObject *m = c && gun && UAlive(c->key) ? MagOf(c->key) : nullptr, *arr = m ? RefAt(m, MG.offInts) : nullptr;
            for (Il2CppObject* w : arr ? WellsOf(*gun) : std::vector<Il2CppObject*>())
                for (uint32_t i = 0, k = il2cpp_array_length(arr); i < k && i < 16 && !lever; i++) {
                    Il2CppObject* e = (Il2CppObject*)ArrayAt(arr, i);
                    int sides = 0;
                    if (e && MagLeverAt(m, e, gp) && WellKnowsLever(w, e, &sides) && (*(int*)((char*)e + MG.offIntSides) & sides & (h ? 2 : 1))) lever = e;
                }
            if (lever) t.lever = il2cpp_gchandle_new(lever, false);
        }
        if (!lever) continue;
        const bool b = ReleaseButton(h, now);
        auto go = [&](float v, float to, size_t off) {
            const float secs = *(float*)((char*)lever + off), step = secs > 0.001f ? dt / secs : 1;
            return v < to ? fminf(to, v + step) : fmaxf(to, v - step);
        };
        const float r = go(t.reach, b ? 1.f : 0.f, h ? MG.offReachR : MG.offReachL), q = go(t.press, b && r >= 1 ? 1.f : 0.f, h ? MG.offPressR : MG.offPressL);
        if (r != t.reach || q != t.press) MagThumbSet(gp, lever, t.reach = r, t.press = q);
    }
}

// The latch of an AK (0.52, point 5)
static struct { uint32_t gun = 0, mag = 0, no = 0; double at = 0; float d = 1; bool refused = false; Vec3 by = {}; float out = -1; } g_magKnock;
static bool MagFlingOn() { return PieceOn("MAGFLING_OFF") && PieceOn("MAGFLY_OFF"); }
static struct { uint32_t gun = 0; GcHandle latch = 0; double look = 0, found = 0; bool was = false; } g_magLatch;
static bool MagKnockAnswer(uint32_t no, bool yes) {
    auto& k = g_magKnock;
    if (!no || k.no != no) return false;
    if (!yes) {
        k.refused = true;
        NLOG("...their game says no: it goes back in (5)");
    }
    return true;
}
static NetItem* MagOfWell(NetItem& gun, Il2CppObject* well) {
    Pose seat;
    if (!UAlive(well) || !MagPoseAt(well, 1, &seat)) return nullptr;
    for (auto& c : g_net)
        if (MagInGun(c.id, gun) && Dist2(PosOf(seat), PosOf(c.cur)) < 0.15f * 0.15f && PlainMag(c)) return &c;
    return nullptr;
}
// The magazine that sits in the copy has a body of its own there
static bool LatchRests(uint32_t gun, bool touched, double now) {
    auto& r = g_latchRest;
    if (!r.gun || r.gun != gun || !PieceOn("LATCHREST_OFF")) return false;
    if (touched || !r.freeAt) r.freeAt = now;
    if (now - r.freeAt > 0.4) r.gun = 0;
    return r.gun != 0;
}
static bool MagKnockedByOwn(Il2CppObject* latch, NetItem* mag, char* by, size_t room) {
    by[0] = 0;
    Il2CppObject* l = MG.offTouch ? RefAt(latch, MG.offTouch) : nullptr;
    void* own = mag && UAlive(mag->key) && U.colliderType ? GetComponentsDeep(KeyGo(mag->key), U.colliderType) : nullptr;
    int n = 0;
    bool any = false;
    for (int i = 0; l && (i == 0 || i < n) && i < 16; i++) {
        Il2CppObject* c = ListAt(l, i, &n);
        if (!UAlive(c)) continue;
        any = true;
        bool its = false;
        for (uint32_t k = 0, m = own ? il2cpp_array_length(own) : 0; k < m && !its; k++) its = (Il2CppObject*)ArrayAt(own, k) == c;
        if (!its && PieceOn("TOUCHTHEIRS_OFF")) its = TheirsTouches(c);  // nor did the friend's other hand, or what it holds: their game knows about that
        if (!its) return ObjNameHash(CallObj0(H.mCompGameObject, c), by, room), false;
    }
    return any;  // the list can't be read or is empty: as the latch says
}
static struct LatchWay { uint32_t gun = 0; double at = 0, bestAt = -1e9; Vec3 was = {}, v = {}, best = {}; } g_latchWay[4];  // your hands, and what they hold: where and how fast, as their gun sees it
static void MagKnockLook(double now) {
    auto& l = g_magLatch;
    if (now >= l.look) {  // which gun of theirs is at your hands
        l.look = now + 0.25;
        NetItem* best = nullptr;
        float bd = 0.8f * 0.8f;
        for (auto& g : g_net) {
            if (!GunInTheirHand(g) || MagOf(g.key)) continue;
            for (int h = 0; h < 2; h++) {
                const float d = Dist2(GetPos(KeyTransform(g.key)), PosOf(PartnerHandPose(h)));
                if (d < bd) bd = d, best = &g;
            }
        }
        Il2CppObject* had = l.latch ? il2cpp_gchandle_get_target(l.latch) : nullptr;
        if (!best) FreeHandle(l.latch), l.latch = 0, l.gun = 0, l.was = false;
        else if (best->id != l.gun || (l.latch && !UAlive(had)) || now - l.found > 5) {
            Il2CppObject* t = LatchOf(*best, nullptr);
            if (t != had) l.was = false;
            FreeHandle(l.latch), l.latch = UAlive(t) ? il2cpp_gchandle_new(t, false) : 0;
            l.gun = best->id, l.found = now;
        }
    }
    Il2CppObject* t = l.latch ? il2cpp_gchandle_get_target(l.latch) : nullptr;
    NetItem* gun = UAlive(t) ? NetById(l.gun) : nullptr;
    if (!gun || !GunInTheirHand(*gun)) return;
    auto& way = g_latchWay;
    const Pose gp = GoPose(KeyGo(gun->key));
    for (int h = 0; h < 4; h++) {
        if (h > 1 && !UAlive(g_held[h - 2].vrb)) { way[h] = {}; continue; }
        const Vec3 p = PosOf(PoseRel(gp, h > 1 ? ReadPose(KeyTransform(g_held[h - 2].vrb)) : PartnerHandPose(h)));
        const double dt = now - way[h].at;
        if (way[h].gun == gun->id && dt > 0.0005 && dt < 0.1) {
            const float a = 1 - expf(-(float)dt / 0.03f), s = 1 / (float)dt;
            way[h].v = {way[h].v.x + ((p.x - way[h].was.x) * s - way[h].v.x) * a, way[h].v.y + ((p.y - way[h].was.y) * s - way[h].v.y) * a, way[h].v.z + ((p.z - way[h].was.z) * s - way[h].v.z) * a};
        } else way[h].v = {};
        way[h].gun = gun->id, way[h].at = now, way[h].was = p;
        if (now - way[h].bestAt > 0.12 || VDot(way[h].v, way[h].v) > VDot(way[h].best, way[h].best)) way[h].best = way[h].v, way[h].bestAt = now;
    }
    bool down = BoxedTrue(SafeInvoke(MG.mKnocked, t, nullptr, "looking at a magazine latch"));
    char by[64] = "";
    if (down && MagKnockedByOwn(t, MagOfWell(*gun, RefAt(t, MG.offTrigWell)), by, sizeof(by))) down = false;
    if (LatchRests(gun->id, down, now)) {
        if (down && !l.was) NLOG("the magazine that stays in your hand touches the latch of your friend's %s, where the other one just went in: that's no knock (121)", NN(*gun));
        return void(l.was = down);
    }
    if (!down || l.was) return void(l.was = down);
    l.was = true;
    const Vec3 at = GetPos(CallObj0(H.mCompTransform, t));
    int hand = -1;
    for (int h = 0; h < 2; h++) {  // by something of yours, not by what the friend holds
        const float reach = UAlive(g_held[h].vrb) ? 0.35f : 0.15f;
        if (Dist2(PosOf(PartnerHandPose(h)), at) < reach * reach) hand = h;
    }
    Il2CppObject* well = RefAt(t, MG.offTrigWell);
    NetItem* c = hand >= 0 ? MagOfWell(*gun, well) : nullptr;
    if (!c || MagInGrip(well) || LoosenMag(*gun, *c, well, hand, by, now)) return;
    Wr w;
    w.u32(c->id), w.u8((uint8_t)(MB_BUTTON | MB_KNOCK | (hand ? MB_RIGHT : 0))), w.u32(g_partnerNo + 1);
    Vec3 v = way[hand].v;
    if (MagFlingOn()) {
        for (int i : {hand, hand + 2}) if (VDot(way[i].best, way[i].best) > VDot(v, v)) v = way[i].best;
        v = {v.x * 1.25f, v.y * 1.25f, v.z * 1.25f};
    }
    w.f(v.x), w.f(v.y), w.f(v.z);
    const uint32_t no = PartnerAsk(1, *gun, w.s);
    if (!no || no == 0xFFFFFFFFu) return;
    g_magKnock = {gun->id, c->id, no, now, 1, false, v, -1};
    NLOG("you knocked the magazine latch of your friend's %s: it comes loose here at once, their game is asked (5) (by %s)", NN(*gun), by[0] ? by : "?");
}
static void MagKnockShow(double now) {
    static double before = 0;
    const float dt = (float)fmin(fmax(now - before, 0.0), 0.1);
    before = now;
    auto& k = g_magKnock;
    if (!k.mag) return;
    NetItem *g = NetById(k.gun), *c = g && !g->mine && UAlive(g->key) ? MagInGun(k.mag, *g) : nullptr;
    bool told = false;  // their magazine is seen sliding in its well already: MagShowFrame
    for (auto& r : g_magShow) told |= r.mag == k.mag;
    Il2CppObject *latch = g_magLatch.latch ? il2cpp_gchandle_get_target(g_magLatch.latch) : nullptr, *m = c ? MagOf(c->key) : nullptr;
    Il2CppObject* well = c && UAlive(latch) && g_magLatch.gun == k.gun ? RefAt(latch, MG.offTrigWell) : nullptr;
    Pose seat, mouth, p, base;
    bool shown;
    if (!c || told || !m || !UAlive(well) || !MagPoseAt(well, 1, &seat) || !MagPoseAt(well, 0, &mouth)) { k = {}; return; }
    const float age = (float)(now - k.at), len = fmaxf(sqrtf(Dist2(PosOf(seat), PosOf(mouth))), 0.02f);
    if (age > 1.2f) k.refused = true;  // nothing was heard
    if (k.refused) k.d += dt / 0.15f * 0.4f;
    else {
        const float v = fminf(sqrtf(VDot(k.by, k.by)), kMagFlyMost);
        const bool flies = v >= kMagFlyMin && MagFlingOn();
        k.d = fmaxf(flies ? 0 : 0.6f, fminf(k.d, 1 - ((flies ? v * age : 0) + 4.9f * age * age) / len));
        if (flies && k.d <= 0 && k.out < 0) k.out = age;  // out of the gun: on through the air, till their game says where it is
    }
    const bool over = k.refused && k.d >= 1;
    if (k.d > 1) k.d = 1;
    if (!MagPoseAt(well, k.d, &p)) { k = {}; return; }
    if (HostOf(*c)) { DetachBody(c->key); MakeFollower(*c); HeldSwap(*g); }
    p = PoseMul(p, MagWhole(m, *c));
    if (k.out >= 0 && !k.refused) {
        const Pose gp = GoPose(KeyGo(g->key));
        const float t = fminf(0.4f, age - k.out), s = fminf(1.f, kMagFlyMost / fmaxf(0.01f, sqrtf(VDot(k.by, k.by))));
        const Vec3 w = QRot({gp.qx, gp.qy, gp.qz, gp.qw}, {k.by.x * s, k.by.y * s, k.by.z * s});
        p.px += w.x * t, p.py += w.y * t - 4.9f * t * t, p.pz += w.z * t;
    }
    SetPosRot(KeyTransform(c->key), PosOf(p), {p.qx, p.qy, p.qz, p.qw});
    c->cur = p;
    if (BaseOf(*c, &base, &shown)) c->rel = PoseRel(base, p), c->curKind = c->kind, c->curParent = c->parent, c->gliding = false;
    if (over) k = {};
}
static void MagFrame(double now) {  // after PartnerFrame
    if (!PartnerOn() || !NetOn()) return;
    if (!MG.tried) ResolveMag();
    if (!MG.ok) return;
    for (auto& o : g_magOut) {
        if (!o.id) continue;
        NetItem* c = NetById(o.id);
        if (!c || !c->mine || c->heldLocal || now > o.until) MagOutEnd(o);
        else if (o.well) MagTouch(il2cpp_gchandle_get_target(o.well), MagOf(c->key), false);  // the game lets them touch again a moment after it's out
    }
    static uint32_t level = 0, peer = 0;
    if (level != g_netLevel || peer != GroupSession()) {
        level = g_netLevel, peer = GroupSession(), g_magGifts.clear();
        for (int h = 0; h < 2; h++) MagNatEnd(h, true, "you're somewhere else"), g_magIn[h] = {}, g_magSlide[h] = {}, g_magOff[h] = {};
        EachFriend([] { for (int h = 0; h < 2; h++) g_magTheir[h] = {}, g_magSlideTheir[h] = {}; g_magSlideTheir[2] = {}; });
        LoosedEnd(true, "you're somewhere else");
        g_magNatBad = 0, g_magTell.clear();
        for (auto& r : g_magShow) r = MagShow();
    }
    while (!g_magGifts.empty() && now - g_magGifts.front().at > 15.0) g_magGifts.erase(g_magGifts.begin());
    EachFriend([&] {
        if (!PartnerTogether()) g_magTheir[0] = {}, g_magTheir[1] = {};
        else MagTheirFrame();
    });
    if (!PartnerTogether()) {
        // Yours may be held still in the well of their gun
        if (PieceOn("MAGGONE_OFF")) for (int h = 0; h < 2; h++) MagNatEnd(h, true, "nothing is heard of your friend, it's loose in your hand"), MagSlideEnd(h, "nothing is heard of your friend");
        LoosedEnd(true, "nothing is heard of your friend");
    }
    else MagOffSay(now);
    TouchWayFrame(now);
    MagPressFrame(now);
    MagKindsTell(now);
    if (PieceOn("MAGIN_OFF") && PartnerTogether())
        for (int h = 0; h < 2; h++) MagInFrame(h, now);
    if (MagDepthOn() && PartnerTogether()) MagTellFrame(now), MagShowFrame(now);
    if (PartnerTogether() && MagKnockOn() && MG.relOk && MG.trigType && MG.offTrigWell && MG.mKnocked) MagKnockLook(now), MagKnockShow(now);
    if (PartnerTogether()) LoosedFrame(now);
    MagSlideTheirFrame(now);
    MagSlideEnds(now);
    MagSoftFrame(now);
}
