// pvp.inc: players can hurt each other, once both have switched it on in the pause menu
// It counts everywhere, in runs too (friendly fire)
enum : uint8_t { kNmPvp = 78, PVK_SET = 0, PVK_SHOT = 1, PVK_BLOW = 2, PVK_TOUCH = 3, PVK_ARMOR = 4, PVK_PUNCH = 5, PVK_CUT = 6, PVK_MARK = 7 };
enum { kPvHead = 3, kPvLeft = 4, kPvRight = 5, kPvParts = 6 };  // 0 to 2: the body, lowest first (as the wounds count)
static const int kPvMaxHits = 32;
static const double kPvDue = 8.0;        // s after the friend hurt you in which dying is their doing (a blast, burning)
static const double kPvSafe = 3.0;       // s after coming back in which the friend can't hurt you
static const float kPvBlow = 2.0f, kPvStab = 1.2f, kPvThrown = 4.0f;  // m/s: slower than that is a touch
// An AK's side took 22 of 100 at 6 m/s, 42 at 9 and 95 at 30
static bool PvpFair() {
    static const bool off = TEST_SWITCH("PVPFAIR_OFF");
    return !off;
}
static const float kPvFairBlow = 3.5f, kPvArm = 15.f, kPvFly = 25.f;  // m/s: what's a blow; the most an arm does, and a throw
static const float kPvCutOn = 8.f, kPvCutAll = 16.f;                  // the most one cut after the stab is worth, and all of them
// A shot took 17 and 26 of 100 on average (75 and 82 at most), a blade 18 and 20, a blow 5: three or four hits and it was over
static float PvpLess(float by) { return PieceOn("PVPLESS_OFF") ? by : 1.f; }
static const float kPvLessShot = 0.55f, kPvLessEdge = 0.6f, kPvLessBlunt = 0.7f;
static bool PvpOff() {
    static const bool off = TEST_SWITCH("PVP_OFF");
    return off;
}
// How much a blow does: the weapon's own number at a good swing (5 m/s), a third of it for a tap, half as much again at most
static float PvpBlowAmount(float own, float speed) { return own * fmaxf(0.35f, fminf(1.5f, speed / 5.f)); }
// "stabs also don't do that much damage", "pistols felt weak in pvp"
static bool PvpStrong() {
    static const bool off = TEST_SWITCH("PVPWEAK_OFF");
    return !off;
}
static float PvpStabAmount(float own, float speed) {
    if (PvpFair()) return own * (0.75f + 0.35f * fmaxf(0, fminf(1.f, (speed - kPvStab) / 4.f)));
    return PvpStrong() ? fmaxf(0.9f * fmaxf(own, 45.f), PvpBlowAmount(own, speed)) : PvpBlowAmount(own, speed);
}
// Now only what your arm does counts
static bool PvpArmOnly() { return PvpFair() && PieceOn("PVPSWING_OFF"); }
static const float kPvSwing = 5.5f, kPvSwingWeapon = 3.5f, kPvFarEnd = 0.25f, kPvTossed = 6.f;
static float PvpThingAmount(float mass, float swing) {  // a gun, a magazine, a box: 6 at 8 m/s for a heavy one
    const float over = fmaxf(0, fminf(kPvArm, swing) - 4.f);
    return 70.f * (1.f - expf(-0.5f * (fmaxf(0, fminf(6.f, mass)) + 0.3f) * over * over / 200.f));
}
static float PvpEdgeTimes(float swing) { return fmaxf(0.12f, fminf(1.f, (swing - 0.8f) / 2.2f)); }
static float PvpSlashAmount(float own, float speed) { return own * 0.5f * fmaxf(0.15f, fminf(1.f, (speed - 1.5f) / 6.f)); }  // an edge along the skin
// A weak bullet still counts a third more
static float PvpShotTimes(float energy) {
    static const bool mild = !TEST_SWITCH("PVPMILD_OFF");
    const float weak = fmaxf(0, fminf(1.f, (900.f - energy) / 900.f));
    return (!PvpStrong() ? 1.f : mild ? 0.9f + 0.45f * weak : 1.3f + 0.6f * weak) * PvpLess(kPvLessShot);
}
// "not all melee blunt weapons work with pvp", "should also work with gun stocks" (0.59, 17)
static bool PvpBluntOn() { static const bool off = TEST_SWITCH("PVPBLUNT_OFF"); return !off; }
static float PvpBluntAmount(float mass, float times, float speed) {
    if (PvpFair()) {  // a rifle: 2 at 5 m/s, 11 at 9, 33 at the most; a sledge of 4 kg about 45 at 12
        const float over = fmaxf(0, fminf(kPvFly, speed) - 2.5f), e = 0.5f * (fmaxf(0, fminf(6.f, mass)) + 0.3f) * over * over;
        return 70.f * (1.f - expf(-e * fmaxf(1.f, fminf(2.f, times)) / 400.f));
    }
    const float e = 0.5f * (fmaxf(0, fminf(6.f, mass)) + 0.5f) * speed * speed;
    return 95.f * (1.f - expf(-e * fmaxf(1.f, fminf(2.f, times)) / 140.f));
}
// Knives cut players as they cut a Sosig
static bool PvpCuts() {
    static const bool off = TEST_SWITCH("PVPCUT_OFF");
    return !off;
}
static float PvpEdge(float own, int part) {
    if (PvpCuts() && PvpFair()) return PvpLess(kPvLessEdge) * fmaxf(30.f, fminf(45.f, own)) * (part == kPvHead ? 1.3f : 1.f);
    return PvpCuts() ? fmaxf(own, 30.f) * (part == kPvHead ? 1.5f : 1.f) : own;
}

enum { kPvPlaces = 5 };  // front, back, top of the head, back of it, face (pvparmor.inc)
struct PvArmor { float need = 0, less = 0, pass = 1; };  // what it stops, takes off, lets through
struct PvArr { char* p; int32_t n, alloc; };  // a NativeArray in the released game: 16 bytes
struct PvPast { Pose is; Vec3 bones[4]; float dt; Vec3 head; };  // where it and they were, dt before the next one
struct PvWeapon {
    uint32_t id = 0;
    Pose was = {};
    Vec3 bones[4] = {};
    bool have = false, in = false;       // in: it touches them, and has hit already
    double heldAt = -1e9, hitAt = -1e9, touchAt = -1e9;
    bool edge = false;                  // what's in them is a blade: drawn sideways it cuts on
    int part = 0;
    Vec3 local = {}, way = {};          // where on the weapon it went in, and which way
    float drawn = 0, own = 0;
    bool laid = false;                  // an edge resting on them: drawn along, it cuts too
    int solid = -1;                     // does it meet their body?
    double toldAt = -1e9;
    double inAt = -1e9;                 // for the log: when it went in, how fast, how often it cut on, told that it was stopped
    float inSpeed = 0;
    int cuts = 0;
    bool saidStop = false;
    float came = 0;                     // m/s it had just before it touched
    int hand = -1;                       // the last one that held it
    double waitAt = -1e9;                // an edge touches them and hasn't gone in: does it, in a moment?
    float waitSpeed = 0, waitOwn = 0;
    Vec3 waitWay = {}, waitLocal = {};   // which way it came, and where on the weapon it touched them
    int waitPart = 0;
    PvPast past[10] = {};                // the newest first
    int pasts = 0;
    Vec3 head = {};                      // your own, in the last frame (PvpSwing)
    bool waitStab = false, waitEdge = false;  // the way it came: point first, or along its edge
    Vec3 waitRoot = {}, waitTip = {};    // the blade that touched them, on the weapon, and how wide it is (0: none)
    float waitWide = 0;
    bool severs = false;                 // it takes limbs off a Sosig (corpse.inc)
    int helped = 0;                      // how often the game was asked to let it in (BladeHelp)
    float cutAll = 0;                    // what all the cuts after this stab were worth
    GoreBlade gore;                      // what it has drawn on them: pvpgore.inc
    struct { bool on = false, cut = false; double at = 0, last = 0; int part = 0; float speed = 0, slow = 0, deep = 0, moved = 0; Vec3 bone = {}; } met;  // for the log: PvpMetSay
};
static struct {
    bool tried = false, ok = false, blows = false, layer = false;
    // the switch
    bool mine = false;
    bool touch = true;
    // the game's names
    size_t box[4] = {}, col = 0, entity = 0, handling = 0, resetting = 0, mask = 0;  // box: torso, head, left, right
    size_t eSize = 0, eInst = 0, eVel = 0, eShell = 0, eAfter = 0, eMass = 0, eMassShell = 0, eMassAfter = 0, ePoint = 0, eNormal = 0, eDist = 0, eCol = 0, eType = 0;
    size_t hsAt = 0, hsNormal = 0, hsVel = 0, hsMass = 0, hsEnergy = 0, hsSet = 0, hsSize = 0;
    size_t weaponHold = 0, blades = 0, blunts = 0, bladeCols = 0, bluntCols = 0, bluntTimes = 0, holdDef = 0, defDamage = 0, severs = 0;
    Il2CppObject *boxType = nullptr, *meleeType = nullptr;
    FieldInfo* ballistics = nullptr;
    const MethodInfo *mSum = nullptr, *mSource = nullptr, *mOnHit = nullptr, *mMelee = nullptr, *mId = nullptr, *mRadius = nullptr, *mHeight = nullptr, *mGetHeight = nullptr,
                     *mCenter = nullptr, *mClosest = nullptr, *mSfx = nullptr, *mBuzz = nullptr;
    // being hurt
    bool taking = false, blade = false, wasDead = false;
    double safeTill = -1e9, hurtAt = -1e9;
    const void* fell = nullptr;          // the player put back here (only compared)
    int32_t wasHandling = 0;
    int shots = 0, blowsSent = 0;
} PV;
struct PvFriend {  // with each friend
    bool theirs = false, told = false, was = false;  // the switch: theirs; what they know of yours
    uint32_t theirsFrom = 0, toldTo = 0, toldEpoch = 0;
    // their hit boxes here
    Pin shape[kPvParts], tr[kPvParts];
    int32_t ids[kPvParts] = {};
    Pin madeFrom;
    bool made = false, bad = false, on = false;
    bool real = false;                               // ...on a body with weight (realbody.inc)
    Pin flesh[4];                                    // its VirtualRigidbodies, lowest first
    float scale = 0;
    double makeAt = 0;
    PvArmor armor[kPvPlaces], armorTold[kPvPlaces];  // theirs; what they know of yours (pvparmor.inc)
    uint32_t armorFrom = 0, armorTo = 0, armorEpoch = 0;
    // your blows at them
    std::vector<PvWeapon> weapons;
    double last = 0;
};
static PerFriend<PvFriend> g_pvOf;
#define PF g_pvOf[g_who]

typedef void (*DistributeFn)(PvArr, const MethodInfo*);
static DistributeFn orig_Distribute = nullptr;  // hooks.inc
static bool PvpThere() { return !PvpOff() && PV.ok && PV.layer && orig_Distribute; }  // is there anything to switch on?
static bool PvpTheirs() { return PF.theirs && PF.theirsFrom && PF.theirsFrom == M.inSession && PeerLive(); }
static bool PvpOn() { return  // you and g_who
        PV.mine && g_cfg.mode != Config::OFF && PvpThere() && PvpTheirs(); }
// So there's one switch for the lobby, the host's; until 0.69 each had their own and it took two
static bool PvpHosted() { return PieceOn("PVPHOST_OFF"); }
static bool PvpMayChoose() { return !PvpHosted() || g_cfg.mode != Config::JOIN; }
static void PvpFromHost() {
    if (!PvpHosted() || g_cfg.mode != Config::JOIN) return;
    bool on = false;
    { Who host(SlotOf(0)); on = PvpTheirs(); }
    if (PV.mine != on) PV.mine = on, LOG("PvP: the host switched it %s for the lobby (17)", on ? "on" : "off");
}
static void PvpSet(bool on) {
    if (PV.mine == on || !PvpMayChoose()) return;
    PV.mine = on;
    LOG("PvP: you switched it %s (17)", on ? "on" : "off");
}
static std::string PvpWords(const std::string& friendName) {  // the button in the pause menu
    if (PvpHosted()) return PvpMayChoose() ? PV.mine ? TX("PvP: on") : TX("PvP: off") : PV.mine ? TX("PvP: on (the host decides)") : TX("PvP: off (the host decides)");
    if (const int in = FriendsIn(); in > 1) {
        int want = 0;
        EachFriend([&] { want += PvpTheirs(); });
        const std::string a = std::to_string(want), b = std::to_string(in);
        if (!PV.mine) return !want ? TX("PvP: off") : TF(want == 1 ? "PvP: off. {1} of {2} others wants to" : "PvP: off. {1} of {2} others want to", {a, b});
        return want ? TF("PvP: on with {1} of {2} others", {a, b}) : TX("PvP: on, when another has it on");
    }
    if (PvpOn()) return TX("PvP: on for everybody");
    if (PV.mine) return PeerLive() ? TF("PvP: on. {1} hasn't yet", {friendName}) : TX("PvP: on, when another has it on");
    return PvpTheirs() ? TF("PvP: off. {1} wants to", {friendName}) : TX("PvP: off");
}

static void PvpResolve() {
    PV.tried = true;
    if (!WD.tried) ResolveWounds();
    if (!PW.tried) ResolvePlayerWounds();
    Il2CppClass *P = FindClass("Footlong", "Player"), *B = FindClass("Footlong", "PlayerHitbox"), *E_ = FindClass("Footlong.Ballistics", "ProjectileEvent"),
                *HS = FindClass("Footlong.Ballistics", "HitSummary"), *RH = FindClass("UnityEngine", "RaycastHit"), *BM = FindClass("Footlong.Ballistics", "BallisticsEventManager"),
                *Cap = FindClass("UnityEngine", "CapsuleCollider");
    if (P) {
        const char* f[4] = {"_hitboxTorso", "_hitboxHead", "_hitboxHandLeft", "_hitboxHandRight"};
        for (int i = 0; i < 4; i++) PV.box[i] = FieldOff(P, f[i]);
        PV.entity = FieldOff(P, "<AIEntity>k__BackingField"), PV.handling = FieldOff(P, "_deathHandling");
        PV.resetting = FieldOff(P, "<IsResetting>k__BackingField");
    }
    if (B) {
        PV.boxType = TypeObj(B), PV.col = FieldOff(B, "_collider");
        PV.mOnHit = FindMethod(B, "OnHit", 1), PV.mMelee = FindMethod(B, "MeleeHit", 1);
    }
    auto in = [](Il2CppClass* k, const char* f) { const size_t o = k ? FieldOff(k, f) : 0; return o >= 0x10 ? o - 0x10 : SIZE_MAX; };  // structs: counted with a header they don't have
    PV.eInst = in(E_, "Instance"), PV.eVel = in(E_, "Velocity"), PV.eShell = in(E_, "VelocityAfterShell"), PV.eAfter = in(E_, "VelocityAfter");
    PV.eMass = in(E_, "Mass"), PV.eMassShell = in(E_, "MassAfterShell"), PV.eMassAfter = in(E_, "MassAfter"), PV.eType = in(E_, "Type");
    const size_t hit = in(E_, "Hit"), last = in(E_, "Depth");
    PV.ePoint = hit + in(RH, "m_Point"), PV.eNormal = hit + in(RH, "m_Normal"), PV.eDist = hit + in(RH, "m_Distance"), PV.eCol = hit + in(RH, "m_Collider");
    PV.eSize = (last + 4 + 7) & ~(size_t)7;
    PV.hsAt = in(HS, "AveragePoint"), PV.hsNormal = in(HS, "AverageNormal"), PV.hsVel = in(HS, "AverageVelocity"), PV.hsMass = in(HS, "TotalMass"), PV.hsEnergy = in(HS, "TotalEnergy");
    PV.hsSet = in(HS, "DamageSettings"), PV.hsSize = PV.hsSet + 12;
    if (HS) PV.mSum = FindMethod(HS, ".ctor", 1), PV.mSource = FindMethod(HS, "get_Source", 0);
    if (BM) PV.ballistics = il2cpp_class_get_field_from_name(BM, "Instance"), PV.mask = FieldOff(BM, "LayerMask");
    if (Cap) PV.mRadius = FindMethod(Cap, "set_radius", 1), PV.mHeight = FindMethod(Cap, "set_height", 1), PV.mGetHeight = FindMethod(Cap, "get_height", 0), PV.mCenter = FindMethod(Cap, "set_center", 1);
    if (U.Object) PV.mId = FindMethod(U.Object, "GetInstanceID", 0);
    bool ok = PW.ok && E_ && HS && RH && hit < 0x100 && last < 0x200 && PV.ePoint < 0x200 && PV.eNormal < 0x200 && PV.eDist < 0x200 && PV.eCol < 0x200 && PV.hsSize < 0x100 && WD.mFwd && WD.mInv &&
              H.mInstantiate && H.mDestroyImmediate && H.mSetLayer && U.mPlayerHead && PV.boxType && PV.ballistics;
    for (size_t o : {PV.box[0], PV.box[1], PV.box[2], PV.box[3], PV.col, PV.entity, PV.mask}) ok &= o != 0;
    for (size_t o : {PV.eInst, PV.eVel, PV.eShell, PV.eAfter, PV.eMass, PV.eMassShell, PV.eMassAfter, PV.eType}) ok &= o < PV.eSize;
    for (size_t o : {PV.hsAt, PV.hsNormal, PV.hsVel, PV.hsMass, PV.hsEnergy}) ok &= o < PV.hsSize;
    for (const MethodInfo* m : {PV.mOnHit, PV.mSum, PV.mSource, PV.mId, PV.mRadius, PV.mHeight, PV.mGetHeight, PV.mCenter}) ok &= m && MethodPtr(m);
    PV.ok = ok;
    Il2CppClass *MW = FindClass("Footlong", "MeleeWeapon"), *Bl = FindClass("Footlong", "MeleeBlade"), *Bn = FindClass("Footlong", "MeleeBlunt"), *SH = FindClass("Footlong", "SosigHoldable"),
                *Def = FindClass("Footlong.Content", "ItemSosigHoldableDef"), *IH = FindClass("Footlong", "InteractionHand");
    if (MW) PV.meleeType = TypeObj(MW), PV.weaponHold = FieldOff(MW, "sosigHoldable"), PV.blades = FieldOff(MW, "blades"), PV.blunts = FieldOff(MW, "blunts"), PV.bluntTimes = FieldOff(MW, "bluntDamageMultiplier");
    if (Bl) PV.bladeCols = FieldOff(Bl, "colliders"), PV.severs = FieldOff(Bl, "canSeverSosig");
    if (Bn) PV.bluntCols = FieldOff(Bn, "colliders");
    if (SH) PV.holdDef = FieldOff(SH, "<Def>k__BackingField"), PV.mSfx = FindMethod(SH, "PlayPlayerHitSFX", 0);
    if (Def) PV.defDamage = FieldOff(Def, "playerMeleeDamage");
    if (IH) PV.mBuzz = FindMethod(IH, "PlayHapticBuzz", 2);
    if (U.Collider) PV.mClosest = FindMethod(U.Collider, "ClosestPoint", 1);
    PV.blows = ok && PV.mMelee && PV.meleeType && PV.weaponHold && PV.blades && PV.blunts && PV.bladeCols && PV.bluntCols && PV.holdDef && PV.defDamage && PV.mClosest && MethodPtr(PV.mClosest);
    LOG("PvP: %s%s%s (17)", PV.ok ? "available, off until both switch it on" : "missing", PV.ok && !PV.blows ? ", without blows" : "",
        PV.ok && !(PV.handling && PV.resetting) ? ", dying as the place has it" : "");
}

// ==== the friend's hit boxes ====

static bool BodiesReal() {  // everybody who has hit boxes here has a body with weight
    return !AnyFriend([] { return PF.made && !PF.real; });
}
static int32_t PvId(Il2CppObject* o) { return ((int32_t (*)(Il2CppObject*, const MethodInfo*))MethodPtr(PV.mId))(o, PV.mId); }
static void PvpUnmake() {
    if (PF.real) FleshGone();
    PF.real = false;
    for (auto& f : PF.flesh) f = nullptr;
    for (int i = 0; i < kPvParts; i++) {
        if (UAlive(PF.shape[i])) ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mDestroyImmediate))(PF.shape[i], H.mDestroyImmediate);
        PF.shape[i] = nullptr, PF.tr[i] = nullptr, PF.ids[i] = 0;
    }
    PF.made = PF.on = false;
}
static void PvpCapsule(int i, Il2CppObject* col, float s) {
    // a part of the drawn body is 0.15 thick, round at its ends (kPwSkin); a hand's breadth into each other, so there's no gap
    const float h = (g_dog.halfUp > 0.01f ? g_dog.halfUp : 0.2f) * s, r = kPwSkin * s;
    const Vec3 mid = {0, i == kPvHead ? r - h / 2 : 0, 0};
    ((void (*)(Il2CppObject*, float, const MethodInfo*))MethodPtr(PV.mRadius))(col, r, PV.mRadius);
    ((void (*)(Il2CppObject*, float, const MethodInfo*))MethodPtr(PV.mHeight))(col, i == kPvHead ? h + 2 * r : 2 * h + 1.2f * r, PV.mHeight);
    ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(PV.mCenter))(col, mid, PV.mCenter);
}
static bool PvpMake() {  // copies of your own
    for (int i = 0; i < kPvParts; i++) {
        Il2CppObject* own = RefAt(g_netPlayer, PV.box[i <= kPvHead ? 0 : i - 2]);  // the four parts of the body: the torso's, a capsule
        Il2CppObject* go = UAlive(own) ? CallObj0(H.mCompGameObject, own) : nullptr;
        void* a[1] = {go};
        Il2CppObject* it = UAlive(go) ? SafeInvoke(H.mInstantiate, nullptr, a, "your friend's hit boxes") : nullptr;
        if (!UAlive(it)) return false;
        PF.shape[i] = it;
        // first of all: it's nobody's to hurt
        if (Il2CppObject* hb = GetComponent(it, PV.boxType); UAlive(hb)) ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mDestroyImmediate))(hb, H.mDestroyImmediate);
        if (UAlive(GetComponent(it, PV.boxType))) return false;
        SetActive(it, false);
        ((void (*)(Il2CppObject*, int, const MethodInfo*))MethodPtr(H.mSetLayer))(it, kHitLayer, H.mSetLayer);
        Il2CppObject* col = GetComponent(it, U.colliderType);
        if (!UAlive(col)) return false;
        PF.tr[i] = CallObj0(U.mGoGetTransform, it);
        PF.ids[i] = PvId(col);
        if (i > kPvHead) continue;
        PvpCapsule(i, col, g_dog.scale > 0.01f ? g_dog.scale : 1.f);
    }
    PF.real = FleshHang(PF.shape, PF.flesh);
    for (int i = 0; i <= kPvHead && PF.real; i++) PvpCapsule(i, GetComponent(PF.shape[i], U.colliderType), 1.f);  // its bone has the scale
    return true;
}
static uint32_t* PvpMask() {
    Il2CppObject* m = nullptr;
    il2cpp_field_static_get_value(PV.ballistics, &m);
    return UAlive(m) ? (uint32_t*)((char*)m + PV.mask) : nullptr;
}
static bool PvpSeen() {  // is the friend drawn here, whole?
    if (!Alive(g_dog.go) || !g_dog.visible || g_dogGrinds || BurstHides()) return false;
    for (Il2CppObject* b : g_dog.skelBones) if (!Alive(b)) return false;
    return true;
}
static bool g_pvBullets = false;  // this frame: is there anybody bullets may hit?
static void PvpShapes(bool want, bool bullets, double now) {  // bullets: do they see them?
    if (PF.made) {
        bool there = PF.madeFrom == g_netPlayer && fabsf(PF.scale - g_dog.scale) < 0.001f;
        for (auto& s : PF.shape) there &= UAlive(s);
        if (!there) PvpUnmake();
    }
    if (want && !PF.made && !PF.bad && now >= PF.makeAt && UAlive(g_netPlayer) && PvpSeen()) {
        PF.makeAt = now + 2.0, PF.madeFrom = g_netPlayer, PF.scale = g_dog.scale;
        PF.made = PvpMake();
        static int fails = 0;
        if (!PF.made) PvpUnmake(), PF.bad = ++fails >= 5;
        LOG("PvP: your friend %s%s (17)", PF.made ? "can be hit here: their body in four parts, and both hands" : "couldn't be given hit boxes", PF.real ? "; it has weight, as a Sosig's (133)" : "");
    }
    want = want && PF.made && PvpSeen();
    g_pvBullets |= want && bullets;
    if (want)
        for (int i = 0; i < kPvParts; i++) {
            if (i <= kPvHead && PF.real) continue;
            if (i <= kPvHead) SetPosRot(PF.tr[i], GetPos(g_dog.skelBones[i]), GetRot(g_dog.skelBones[i]));
            else if (Il2CppObject* h = i == kPvLeft ? g_dog.left : g_dog.right; Alive(h)) SetPosRot(PF.tr[i], GetPos(h), GetRot(h));
        }
    if (want != PF.on) {
        PF.on = want;
        if (!want && PF.real) FleshGone();
        for (auto& s : PF.shape) if (UAlive(s)) SetActive(s, want);
    }
}

// A place on the friend, as their game can find it again: on a part of the body, in its own space, but turned as they face
static Vec3 PwInto(Il2CppObject* bone, Vec3 p) { return ((Vec3(*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(WD.mInv))(bone, p, WD.mInv); }
static Vec3 PvpLocal(int part, Vec3 at) {
    if (part > kPvHead) return {0, 0, 0};
    const float s = g_dog.scale > 0.01f ? g_dog.scale : 1.f;
    Il2CppObject* b = g_dog.skelBones[part];
    const Quat rot = {g_remote.head.qx, g_remote.head.qy, g_remote.head.qz, g_remote.head.qw};
    if (part == kPvHead) {
        const Vec3 v = QRot(QInv(rot), Minus(at, GetPos(b)));
        return {v.x / s, v.y / s, v.z / s};
    }
    const Vec3 up = PwInto(b, at), v = QRot(QInv(YawQuat(QYaw(rot))), Minus(at, GetPos(b)));
    return {v.x / s, up.y, v.z / s};
}
static void PvV(Wr& w, Vec3 v) { w.f(v.x), w.f(v.y), w.f(v.z); }
static Vec3 PvV(Rd& r) { Vec3 v; v.x = r.f(), v.y = r.f(), v.z = r.f(); return v; }
#include "pvparmor.inc"  // what they wear, and what it does

// ==== bullets, the shooter's side ====
static void CorpseHit(int part, Vec3 v);  // corpse.inc: what they fall by, if that was it
static void CorpseCut(int part, Vec3 at, bool severs);
static void HitMe(int part, Vec3 j, Vec3 l);  // corpse.inc: what hit you, for how your body falls

static bool PvpMine(char* event) {  // was it fired by you? a projectile's source is who holds the gun: Player.AIEntity
    alignas(16) char hs[0x100] = {};
    const PvArr one = {event, 1, 1};
    memcpy(hs, &one, sizeof(one));
    Il2CppObject* src = SafeInvoke(PV.mSource, hs, nullptr, "whose bullet it was");
    uint64_t who = 0, me = 0;
    if (src) memcpy(&who, (char*)src + 0x10, 8);
    memcpy(&me, (char*)(Il2CppObject*)g_netPlayer + PV.entity, 8);
    return who && who == me;
}
// CalculateBallisticSosigDamage counts for a hole what the bullet left in there, not all it had
static bool PvpGiven(const char* ev, int n, float* mass, float* speed, float* energy) {
    if (!PieceOn("PVPHOLESIZE_OFF")) return false;
    float p = 0, e = 0;
    for (int i = 0; i < n; i++) {
        Vec3 in, out;
        float mi, mo;
        memcpy(&in, ev + i * PV.eSize + PV.eShell, 12), memcpy(&out, ev + i * PV.eSize + PV.eAfter, 12), memcpy(&mi, ev + i * PV.eSize + PV.eMassShell, 4), memcpy(&mo, ev + i * PV.eSize + PV.eMassAfter, 4);
        p += fmaxf(0.f, mi * sqrtf(Len2(in)) - mo * sqrtf(Len2(out))), e += fmaxf(0.f, 0.5f * (mi * Len2(in) - mo * Len2(out)));
    }
    if (!SaneF(p) || !SaneF(e) || !(p > 0)) return false;
    *mass = p, *speed = 1, *energy = e;  // GoreOfShot only looks at mass times speed
    return true;
}
static bool PvpExits(const char* ev, int n) {  // CalculateBallisticSosigDamage: out again if every bit of it still flies on
    for (int i = 0; i < n; i++) {
        Vec3 v;
        float m;
        memcpy(&v, ev + i * PV.eSize + PV.eAfter, 12), memcpy(&m, ev + i * PV.eSize + PV.eMassAfter, 4);
        if (Len2(v) < 1 || !(m > 0)) return false;
    }
    return n > 0;
}
static void PvpTellShot(int part, std::vector<char>& ev) {
    const int n = (int)(ev.size() / PV.eSize);
    alignas(16) char hs[0x100] = {};
    PvArr all = {ev.data(), n, 1};
    void* a[1] = {&all};
    if (!SafeCall(PV.mSum, hs, a, "adding up a hit")) return;  // the game's own sums, and what kind of bullet it is
    Vec3 at, normal;
    memcpy(&at, hs + PV.hsAt, 12), memcpy(&normal, hs + PV.hsNormal, 12);
    Wr w;
    w.u8(kNmPvp), w.u8(PVK_SHOT), w.u8((uint8_t)part);
    PvV(w, PvpLocal(part, at)), PvV(w, normal);
    for (int i = 0; i < 3; i++) { float f; memcpy(&f, hs + PV.hsVel + 4 * i, 4); w.f(f); }
    for (size_t o : {PV.hsMass, PV.hsEnergy, PV.hsSet, PV.hsSet + 4, PV.hsSet + 8}) { float f; memcpy(&f, hs + o, 4); w.f(f); }
    w.u8((uint8_t)n);
    for (int i = 0; i < n; i++) {
        const char* e = ev.data() + i * PV.eSize;
        for (size_t o : {PV.eVel, PV.eShell, PV.eAfter}) { Vec3 v; memcpy(&v, e + o, 12); PvV(w, v); }
        for (size_t o : {PV.eMass, PV.eMassShell, PV.eMassAfter}) { float f; memcpy(&f, e + o, 4); w.f(f); }
        w.u8((uint8_t)e[PV.eType]);
    }
    To to(g_who);
    MsgSend(w.s);
    float mass, energy, damage, more;
    Vec3 way;
    memcpy(&mass, hs + PV.hsMass, 4), memcpy(&energy, hs + PV.hsEnergy, 4), memcpy(&damage, hs + PV.hsSet, 4), memcpy(&way, hs + PV.hsVel, 12);
    float gave = mass, fast = sqrtf(Len2(way)), work = energy;
    PvpGiven(ev.data(), n, &gave, &fast, &work);
    const Vec3 push = VNorm(way);
    const float kick = mass * sqrtf(Len2(way));  // kg m/s; a part of a Sosig weighs 10 to 31 kg [R]
    CorpseHit(part, HrMost({push.x * kick * 0.25f, push.y * kick * 0.25f, push.z * kick * 0.25f}, 4.f));
    DogHurt(part, way, fminf(0.6f, kick / 12.f));
    if (part == kPvHead) HeadKick(way, fminf(1.2f, mass * sqrtf(Len2(way)) / 4.5f));
    const PvArmor* worn = ArmorAt(part, at);
    if (worn && ArmorStopsShot(hs, n, PvpShotTimes(energy), *worn, &more)) ArmorDent(part, at, way, 0.2f + 0.1f * mass * sqrtf(Len2(way)));
    else PwSplashNow(at, normal, fminf(1.f, 0.25f + 0.1f * n)), GoreShot(part, at, way, GoreOnPlayer(GoreOfShot(gave, fast, work, damage, PvpExits(ev.data(), n))));
    static int logs = 0;
    if (LogMore(logs, 100)) LOG("PvP: you hit your friend, part %d, %d hit(s) (17)", part, n);
    PV.shots++;
}
static void PvpSeeHits(PvArr stream) {
    if (!stream.p || stream.n <= 0 || !UAlive(g_netPlayer)) return;
    static std::vector<char> got[4];  // their body as one, as the game's torso; the head; each hand
    static const int part[4] = {0, kPvHead, kPvLeft, kPvRight};
    int first[4] = {-1, -1, -1, -1};
    for (auto& g : got) g.clear();
    uint64_t last = 0;
    bool mine = false;
    for (int i = 0; i < stream.n; i++) {
        const PvArr& a = ((PvArr*)stream.p)[i];
        for (int j = 0; a.p && j < a.n; j++) {
            char* e = a.p + (size_t)j * PV.eSize;
            int32_t id;
            memcpy(&id, e + PV.eCol, 4);
            int k = -1;
            for (int q = 0; q < kPvParts && id; q++) if (PF.ids[q] == id) k = q;
            if (k < 0) continue;
            uint64_t who;
            memcpy(&who, e + PV.eInst, 8);
            if (who != last) last = who, mine = PvpMine(e);
            if (!mine) continue;
            const int g = k < kPvHead ? 0 : k - kPvHead + 1;
            if (got[g].size() >= kPvMaxHits * PV.eSize) continue;
            if (first[g] < 0) first[g] = k;
            got[g].insert(got[g].end(), e, e + PV.eSize);
        }
    }
    for (int g = 0; g < 4; g++) if (first[g] >= 0) PvpTellShot(g ? part[g] : first[g], got[g]);
}
static void hk_Distribute(PvArr stream, const MethodInfo* mi) {
    EachFriend([&] { if (PF.on && PvpOn()) PvpSeeHits(stream); });
    orig_Distribute(stream, mi);
}

// ==== blows, the attacker's side ====

static void BuzzHand(int h, float strong, float secs) {
    Il2CppObject* ih = PV.mBuzz && UAlive(g_netPlayer) ? HandOf(g_netPlayer, h) : nullptr;
    void* a[2] = {&strong, &secs};
    if (UAlive(ih)) SafeCall(PV.mBuzz, ih, a, "a buzz in your hand");
}
static Vec3 PvClosest(Il2CppObject* col, Vec3 p) { return ((Vec3(*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(PV.mClosest))(col, p, PV.mClosest); }
static Vec3 PvpAxis(int part, Vec3 p) {  // the nearest place on the middle line of that part
    const float s = g_dog.scale > 0.01f ? g_dog.scale : 1.f, h = (g_dog.halfUp > 0.01f ? g_dog.halfUp : 0.2f) * s;
    const Vec3 b = GetPos(g_dog.skelBones[part]), up = QRot(GetRot(g_dog.skelBones[part]), {0, 1, 0}), d = Minus(p, b);
    const float t = fmaxf(-h, fminf(part == kPvHead ? kPwSkin * s : h, d.x * up.x + d.y * up.y + d.z * up.z));
    return {b.x + up.x * t, b.y + up.y * t, b.z + up.z * t};
}
// A stab hurts once, going in
static bool PvpStabOnce() {
    static const bool off = TEST_SWITCH("PVPSTAB_OFF");
    return !off;
}
// Does this shape touch the friend's body
static bool PvpTouch(Il2CppObject* col, int* part, Vec3* at, bool* deep, float* gap) {
    const float s = g_dog.scale > 0.01f ? g_dog.scale : 1.f, reach = kPwSkin * s + (PF.real ? 0.025f : 0.01f);
    float best = 1e9f;
    const Vec3 near = PvClosest(col, GetPos(g_dog.skelBones[2]));
    int which = 0;
    for (int i = 0; i < 4; i++)
        if (float d = Len2(Minus(near, PvpAxis(i, near))); d < best) best = d, which = i;
    Vec3 q = PvpAxis(which, near), p = near;
    for (int k = 0; k < 2; k++) {
        p = PvClosest(col, q);
        for (int i = 0; i < 4; i++) if (const Vec3 o = PvpAxis(i, p); Len2(Minus(p, o)) < Len2(Minus(p, q))) q = o, which = i;
    }
    const float d2 = Len2(Minus(p, q));
    if (d2 < 1e-10f) *deep = true;  // a swing touches the skin first
    if (d2 < 1e-10f) return false;
    *part = which, *at = p, *gap = sqrtf(d2) - reach;
    return d2 <= reach * reach;
}
// ==== what you hold meets the real body (realbody.inc) ====

static void FleshMeetEnd(FleshMeet& m) {
    if (m.on) EachFriend([&] { if (PF.real) FleshLetGo(PF.flesh, m); });
    for (GcHandle g : m.shapes) MeetsBits(il2cpp_gchandle_get_target(g), 1u << kFleshLayer, false), il2cpp_gchandle_free(g);
    if (m.blades) il2cpp_gchandle_free(m.blades);
    m = FleshMeet();
}
static void FleshGone() {  // g_who's body jumps, is hidden or goes: nothing may hang on it
    if (g_fleshMeets.empty() || !PF.real) return;
    int n = 0;
    for (auto& m : g_fleshMeets) n += FleshLetGo(PF.flesh, m);
    if (n && LogMore(FL.logs, 20)) LOG("your friend jumped or went away with %d of your blades in them: let go of (133)", n);
}
static bool FleshStuck(const FleshMeet& m) {  // is it in any friend?
    bool in = false;
    EachFriend([&] { if (PF.real) EachCut(FleshBlades(m), [&](Il2CppObject*, Il2CppObject*, Il2CppObject* body) { in |= FleshPart(PF.flesh, body) >= 0; }); });
    return in;
}
static int StuckInWho(uint32_t id) {  // your thing, let go of, is in which friend?
    static const bool off = TEST_SWITCH("STUCKLAG_OFF");
    int in = 0;
    if (off) return 0;
    for (auto& m : g_fleshMeets)
        if (m.id == id && m.on) EachFriend([&] { if (PF.real) EachCut(FleshBlades(m), [&](Il2CppObject*, Il2CppObject*, Il2CppObject* body) { if (FleshPart(PF.flesh, body) >= 0) in = g_who; }); });
    return in;
}
static void FleshShapes(FleshMeet& m, NetItem& n) {
    std::vector<GcHandle> was;
    was.swap(m.shapes);
    Il2CppObject *group = CompoundOf(n.key), *go = KeyGo(group ? group : n.key);
    void* arr = UAlive(go) && U.colliderType ? GetComponentsDeep(go, U.colliderType) : nullptr;
    for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && m.shapes.size() < 60; i++) {
        Il2CppObject* s = (Il2CppObject*)ArrayAt(arr, i);
        if (UAlive(s) && !(MM.mTrigger && BoxedTrue(SafeInvoke(MM.mTrigger, s, nullptr, "looking at a collider")))) m.shapes.push_back(il2cpp_gchandle_new(s, false));
    }
    for (GcHandle g : was) {  // no longer a part of it: a magazine that dropped out
        Il2CppObject* s = il2cpp_gchandle_get_target(g);
        bool in = false;
        for (GcHandle x : m.shapes) in |= il2cpp_gchandle_get_target(x) == s;
        if (!in) MeetsBits(s, 1u << kFleshLayer, false);
        il2cpp_gchandle_free(g);
    }
    if (m.blades) il2cpp_gchandle_free(m.blades);
    void* blades = UAlive(go) ? GetComponentsDeep(go, BL.type) : nullptr;
    m.blades = blades ? il2cpp_gchandle_new((Il2CppObject*)blades, false) : 0;
}
static bool FleshClear(const FleshMeet& m) {  // taken out of their hands or off their chest it may be in them: it would be thrown out
    bool clear = true;
    EachFriend([&] {
        if (!PF.real || !PF.on || !PvpSeen()) return;
        for (GcHandle g : m.shapes) {
            Il2CppObject* s = il2cpp_gchandle_get_target(g);
            int part;
            Vec3 at;
            bool deep = false;
            float gap = 1.f;
            if (clear && UAlive(s)) clear = !PvpTouch(s, &part, &at, &deep, &gap) && !deep;
        }
    });
    return clear;
}
static void FleshMeetsFrame(double now) {
    static double at = 0;
    const bool any = FL.ok && AnyFriend([] { return PF.real && PF.on; });
    for (int h = 0; h < 2 && any; h++) {
        NetItem* n = InHand(h);
        if (!n) continue;
        FleshMeet* m = nullptr;
        for (auto& o : g_fleshMeets) if (o.id == n->id) m = &o;
        if (!m) g_fleshMeets.push_back({}), m = &g_fleshMeets.back(), m->id = n->id;
        m->heldAt = now;
    }
    if (fabs(now - at) < 0.05) return;
    at = now;
    for (size_t i = 0; i < g_fleshMeets.size();) {
        FleshMeet& m = g_fleshMeets[i];
        NetItem* n = NetById(m.id);
        if (m.on && FleshStuck(m)) m.heldAt = now;  // thrown, and in there
        if (!any || !n || !n->mine || n->lookalike || !UAlive(n->key) || now - m.heldAt > 3.0 || PuppetOnGun(m.id)) {
            FleshMeetEnd(m);
            g_fleshMeets.erase(g_fleshMeets.begin() + (long)i);
            continue;
        }
        i++;
        if (m.on && now - m.at < 0.5) continue;
        FleshShapes(m, *n), m.at = now;
        if (!m.on && !FleshClear(m)) continue;
        int told = 0;
        for (GcHandle g : m.shapes) told += MeetsBits(il2cpp_gchandle_get_target(g), 1u << kFleshLayer, true);
        static int logs = 0;
        if (!m.on && LogMore(logs, 20)) LOG("your friends' bodies stop your %s as a Sosig's would: %d shape(s), %d blade(s) (133)", NN(*n), told, FleshBlades(m) ? (int)il2cpp_array_length(FleshBlades(m)) : 0);
        m.on = true;
    }
}

// Without a real body
static bool PvpBodySolid() {
    static const bool off = TEST_SWITCH("PVPSOLID_OFF");
    return !off;
}
static void PvpMeet(PvWeapon& w, NetItem& n, bool solid, double now) {
    if (PF.real || !PvpBodySolid() || (w.solid == (int)solid && (!solid || now - w.toldAt < 1.0))) return;  // again now and then: parts come and go
    if (w.solid < 0 && !solid) return;
    w.solid = solid, w.toldAt = now;
    void* arr = GetComponentsDeep(KeyGo(n.key), U.colliderType);
    int told = 0;
    for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && i < 40; i++)
        if (Il2CppObject* col = (Il2CppObject*)ArrayAt(arr, i); UAlive(col)) told += MeetsBits(col, 1u << kHitLayer, solid);
    static int logs = 0;
    if (solid && LogMore(logs, 10)) LOG("PvP: your friend's body stops %s now: %d shape(s) (17)", NN(n), told);
}
// What's left of an edge's speed after dt inside them
static Vec3 PvpSlowed(Vec3 v, Vec3 body, Vec3 way, float dt) {
    const Vec3 rel = Minus(v, body);
    const float along = rel.x * way.x + rel.y * way.y + rel.z * way.z, a = expf(-4.f * dt), s = expf(-8.f * dt);
    const Vec3 side = VAdd(rel, way, -along);
    return {body.x + way.x * along * a + side.x * s, body.y + way.y * along * a + side.y * s, body.z + way.z * along * a + side.z * s};
}
static void PvpDrag(NetItem& n, Vec3 body, Vec3 way, float dt) {
    Il2CppObject* rb = PvpBodySolid() && !PF.real ? VrbBody(n.key) : nullptr;
    if (!UAlive(rb) || !H.mRbGetLin || !H.mRbLinVel) return;
    RbSetVec(H.mRbLinVel, rb, PvpSlowed(RbVec(H.mRbGetLin, rb), body, way, dt));
}
static void PvpSendBlow(int part, bool blade, Vec3 at, Vec3 v, float amount) {
    Wr m;
    m.u8(kNmPvp), m.u8(PVK_BLOW), m.u8((uint8_t)part), m.u8(blade);
    PvV(m, PvpLocal(part, at)), PvV(m, v), m.f(amount);
    To to(g_who);
    MsgSend(m.s);
    PV.blowsSent++;
}
static void PvpTellBlow(int part, bool blade, Vec3 at, Vec3 v, float amount) {
    PvpSendBlow(part, blade, at, v, amount);
    CorpseHit(part, {v.x * 0.3f, v.y * 0.3f, v.z * 0.3f});
    DogHurt(part, v, fminf(1.f, amount / 45.f) * (blade ? 0.15f : 1.f));  // led softly, a body would go along with the blade instead of being cut [R]
    const PvArmor* worn = blade ? nullptr : ArmorAt(part, at);
    if (worn && amount < worn->need) ArmorDent(part, at, v, amount / 60.f);
    else if (!blade) GoreBlow(part, at, v, amount);
    else if (!GoreOn() || !PF.real) PwSplashNow(at, VNorm({-v.x, -v.y, -v.z}), fminf(1.f, 0.2f + amount / 60.f));
}
static bool PvpArmOnly();
static float PvpEdgeTimes(float swing);
static float PvpSwing(const PvWeapon& w, const Pose& is, Vec3 p, Vec3 grip, float far);
static Vec3 PvpGrip(const PvWeapon& w, const Pose& is) {  // where your hand has it
    const Pose h = w.hand >= 0 ? PartnerHandPose(w.hand) : kNoPose;
    return w.hand >= 0 && Len2(Minus(PosOf(h), PosOf(is))) < 1.5f * 1.5f ? PosOf(h) : PosOf(is);
}
static void PvpDraw(PvWeapon& w, const Pose& is, const Pose& was, const Vec3* bones, const Vec3* wasBones, double now, float dt) {
    const Vec3 at = OutOfPose(is, w.local), move = Minus(at, OutOfPose(was, w.local)), body = Minus(bones[w.part], wasBones[w.part]), rel = Minus(move, body);
    const float along = rel.x * w.way.x + rel.y * w.way.y + rel.z * w.way.z;
    const Vec3 side = VAdd(rel, w.way, -along);
    const float far = sqrtf(Len2(side)), speed = far / dt;
    if (speed < 0.6f || speed > 60.f || (PvpFair() && speed > kPvArm)) return;  // faster than an arm: one of the two jumped
    w.drawn += far;
    if (w.drawn < 0.12f || now - w.hitAt < 0.12) return;
    w.drawn = 0, w.hitAt = now;
    float amount = fminf(150.f, 0.5f * PvpBlowAmount(w.own, speed));
    if (PvpArmOnly()) amount *= PvpEdgeTimes(PvpSwing(w, is, at, PvpGrip(w, is), 1.f));  // as you cut now, not as it came in
    if (PvpFair()) amount = fminf(fminf(kPvCutOn, amount * 0.5f), kPvCutAll - w.cutAll);
    if (!(amount > 0)) return;
    PvpTellBlow(w.part, true, at, {side.x / dt, side.y / dt, side.z / dt}, amount);
    CorpseCut(w.part, at, w.severs);
    w.cuts++, w.cutAll += amount;
    static int logs = 0;
    if (LogMore(logs, 60)) LOG("PvP: you cut on through your friend, part %d, %.1f m/s, worth %.0f (17)", w.part, speed, amount);
}
// Does it stop at them, as at a Sosig?
static struct { int n = 0; bool cut = false; float speed = 0; } g_metSaid;
static void PvpMetSay(PvWeapon& w, NetItem& n, bool on, bool cut, int part, float speed, float deep, const Vec3* bones, double now) {
    auto& m = w.met;
    if (on) {
        if (!m.on) m = {}, m.on = true, m.at = now, m.part = part, m.speed = fmaxf(w.came, speed), m.slow = 1e9f, m.bone = bones[part];
        if (now - m.at < 0.15) m.speed = now - m.at < 0.02 ? fmaxf(m.speed, speed) : m.speed, m.slow = fminf(m.slow, speed);
        m.last = now, m.cut |= cut, m.deep = fmaxf(m.deep, deep), m.moved = fmaxf(m.moved, sqrtf(Len2(Minus(bones[m.part], m.bone))));
    } else if (m.on && now - m.last > 0.1) {
        static int logs = 0;
        m.on = false, g_metSaid.n++, g_metSaid.cut = m.cut, g_metSaid.speed = m.speed;
        if (m.speed >= 1 && LogMore(logs, 60)) LOG("your %s met your friend, part %d, at %.1f m/s: %s, %.0f mm deep at most, slowed to %.1f m/s, the part moved %.0f mm, %.2f s in all; their body %s (133)", NN(n), m.part, m.speed,
            m.cut ? "it went in" : "it stayed out", m.deep * 1000, m.slow, m.moved * 1000, m.last - m.at, PF.real ? "has weight" : "has no weight");
    }
}
static struct { uint32_t id = 0; double at = -1e9; std::vector<GcHandle> cols; } g_pvAll[4];
static std::vector<GcHandle>& PvpAllOf(NetItem& n, double now) {  // everything solid of it, looked for once a second
    int to = 0;
    for (int i = 0; i < 4; i++) {
        if (g_pvAll[i].id == n.id) { to = i; break; }
        if (g_pvAll[i].at < g_pvAll[to].at) to = i;
    }
    auto& a = g_pvAll[to];
    if (a.id == n.id && now - a.at < 1.0) return a.cols;
    for (GcHandle& g : a.cols) FreeHandle(g);
    a.cols.clear(), a.id = n.id, a.at = now;
    for (Il2CppObject* s : SolidsOf(n.key, 24)) a.cols.push_back(il2cpp_gchandle_new(s, false));
    return a.cols;
}
// How fast this place of it goes against that part of them
static Vec3 PvpEven(const PvWeapon& w, const Pose& is, const Vec3* bones, int on, Vec3 p) {
    const Vec3 local = InPose(is, p);
    float quick[5], t = 0;
    int n = 0;
    Vec3 to = p, body = bones[on], go = {};
    for (int i = 0; i < w.pasts && i < 5 && (i < 2 || t < 0.06f); i++) {
        const PvPast& o = w.past[i];
        const Vec3 then = OutOfPose(o.is, local), m = Minus(to, then), b = Minus(body, o.bones[on]);
        const Vec3 rel = {(m.x - b.x) / o.dt, (m.y - b.y) / o.dt, (m.z - b.z) / o.dt};
        if (!i) go = rel;
        quick[n++] = sqrtf(Len2(rel)), t += o.dt, to = then, body = o.bones[on];
    }
    if (!n) return {};
    std::sort(quick, quick + n);
    const Vec3 far = {(p.x - to.x) - (bones[on].x - body.x), (p.y - to.y) - (bones[on].y - body.y), (p.z - to.z) - (bones[on].z - body.z)};
    const Vec3 way = VNorm(Len2(far) > 1e-6f ? far : go);
    const float v = quick[(n - 1) / 2];
    return {way.x * v, way.y * v, way.z * v};
}
// How fast your arm brought it there: against your own head, sideways, so walking isn't in it, and nothing of what they do
static Vec3 PvpHeadNow() {
    Il2CppObject* tr = UAlive(g_netPlayer) && U.mPlayerHead ? CallObj0(U.mPlayerHead, g_netPlayer) : nullptr;
    return UAlive(tr) ? GetPos(tr) : g_myHeadPos;
}
static float PvpSwing(const PvWeapon& w, const Pose& is, Vec3 p, Vec3 grip, float far) {
    const Vec3 lp = InPose(is, p), lg = InPose(is, grip);
    float quick[10], t = 0;
    int n = 0;
    Vec3 a = p, b = grip, head = w.head;
    for (int i = 0; i < w.pasts && i < 10 && t < 0.11f; i++) {
        const PvPast& o = w.past[i];
        const Vec3 a1 = OutOfPose(o.is, lp), b1 = OutOfPose(o.is, lg), walk = {head.x - o.head.x, 0, head.z - o.head.z};
        const Vec3 hand = Minus(Minus(b, b1), walk), end = Minus(Minus(a, a1), walk);
        const float vh = sqrtf(Len2(hand)) / o.dt, ve = sqrtf(Len2(end)) / o.dt;
        quick[n++] = far >= 1 || ve <= vh ? ve : vh + (ve - vh) * far, t += o.dt, a = a1, b = b1, head = o.head;
    }
    if (!n) return 0;
    std::sort(quick, quick + n);
    return quick[n > 4 ? n - 3 : (n - 1) / 2];
}
// A blade fixed to a gun hardly ever went in ( 0.60: 134 mm deep, "it stayed out", worth 3 to 15, and no wound)
static bool BladeHelp(PvWeapon& w, NetItem& n, Il2CppObject* blade, int part, Vec3 v) {
    if (!PieceOn("BAYONET_OFF") || !BL.mTry || !BL.offPoint || !BL.offLength || !UAlive(blade) || !PF.real || part < 0 || part > 3) return false;
    if (w.helped >= 3 || !*(bool*)((char*)blade + BL.offPoint) || Len2(v) < kPvStab * kPvStab) return false;
    Il2CppObject *tr = CallObj0(H.mCompTransform, blade), *shape = UAlive(PF.shape[part]) ? GetComponent(PF.shape[part], U.colliderType) : nullptr;
    if (!UAlive(tr) || !UAlive(shape)) return false;
    const Vec3 ahead = QRot(GetRot(tr), {0, 0, 1}), way = VNorm(v);
    if (VDot(ahead, way) < 0.7f) return false;
    w.helped++;
    const float cap = fminf(1.f, kPvArm / sqrtf(Len2(v)));
    const Vec3 b = {0, 0, 0};
    Vec3 tip = VAdd(GetPos(tr), ahead, *(float*)((char*)blade + BL.offLength)), out = {-way.x, -way.y, -way.z}, force = {ahead.x * 1e5f, ahead.y * 1e5f, ahead.z * 1e5f}, go = VAdd(b, v, cap);
    void* a[5] = {shape, &tip, &out, &force, &go};
    SafeInvoke(BL.mTry, blade, a, "a blade into your friend");
    int cuts = 0;
    ListAt(RefAt(blade, BL.offCutting), 0, &cuts);
    static int logs = 0;
    if (LogMore(logs, 30)) LOG("the blade of your %s came point first at %.1f m/s, part %d, and the game hadn't let it in: asked again, %s (17)", NN(n), sqrtf(Len2(v)), part, cuts > 0 ? "it's in" : "it isn't");
    return cuts > 0;
}
static void BladeLine(PvWeapon& w, const Pose& is, int part, Vec3 at, double now) {  // a wound of it, though the game has none
    if (w.waitWide > 0) GoreCut(w.gore, part, OutOfPose(is, w.waitRoot), OutOfPose(is, w.waitTip), w.waitWide, at, now);
}
static bool SeversSosigs(NetItem& n) {
    const size_t off = PV.severs;
    void* arr = off && BL.type ? MeleeOf(n.key, BL.type) : nullptr;
    for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && i < 8; i++)
        if (Il2CppObject* b = (Il2CppObject*)ArrayAt(arr, i); UAlive(b) && *(bool*)((char*)b + off)) return true;
    return false;
}
static void PvpWeaponFrame(PvWeapon& w, NetItem& n, double now, float dt) {
    Il2CppObject* tr = KeyTransform(n.key);
    if (!UAlive(tr)) return void(w.have = false);
    const Pose is = ReadPose(tr);
    Vec3 bones[4];
    for (int i = 0; i < 4; i++) bones[i] = GetPos(g_dog.skelBones[i]);
    const bool had = w.have && dt > 0.001f && dt < 0.06f;
    const Pose was = w.was;
    Vec3 wasBones[4];
    memcpy(wasBones, w.bones, sizeof(wasBones));
    if (!had) w.pasts = 0;
    else {
        memmove(w.past + 1, w.past, sizeof(w.past) - sizeof(w.past[0]));
        w.past[0].is = was, w.past[0].dt = dt, w.past[0].head = w.head, memcpy(w.past[0].bones, wasBones, sizeof(wasBones));
        if (w.pasts < 10) w.pasts++;
    }
    w.was = is, w.have = true, w.head = PvpHeadNow();
    memcpy(w.bones, bones, sizeof(bones));
    float far = 1e9f;
    for (auto& b : bones) far = fminf(far, Len2(Minus({is.px, is.py, is.pz}, b)));
    if (far > 2.2f * 2.2f) return void((PvpMetSay(w, n, false, false, 0, 0, 0, bones, now), w.in = w.laid = false, w.came = 0));
    if (!had) {  // a stutter: how fast it went can't be told, but it doesn't come out by that
        if (!PvpStabOnce()) w.in = false;
        else w.touchAt = now;
        return;
    }
    void* arr = MeleeOf(n.key, PV.meleeType);
    bool touches = false, blade = false, deep = false;
    int part = 0, looked = 0;
    Vec3 at = {}, v = {};
    float fastest = 0, own = 0, coming = 0, inside = 0, times = 1;
    bool sharp = false;                 // has it an edge at all?
    int cutIn = -1;                     // the part the game says a blade of it is in
    Vec3 cutAt = {};
    Il2CppObject *hold = nullptr, *any = nullptr, *met = nullptr;  // met: the blade that touches them
    for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && i < 8; i++) {
        Il2CppObject *mw = (Il2CppObject*)ArrayAt(arr, i), *sh = UAlive(mw) ? RefAt(mw, PV.weaponHold) : nullptr, *def = UAlive(sh) ? RefAt(sh, PV.holdDef) : nullptr;
        if (!UAlive(mw)) continue;
        if (!any) any = sh;
        if (PV.bluntTimes) times = fmaxf(times, *(float*)((char*)mw + PV.bluntTimes));
        for (int edge = 1; edge >= 0; edge--) {
            Il2CppObject* list = RefAt(mw, edge ? PV.blades : PV.blunts);
            const int32_t many = list ? *(int32_t*)((char*)list + 0x18) : 0;   // a List: _items 0x10, _size 0x18
            void* items = list ? *(void**)((char*)list + 0x10) : nullptr;
            for (int32_t k = 0; items && k < many && k < 8; k++) {
                Il2CppObject* one = (Il2CppObject*)ArrayAt(items, (uint32_t)k);
                if (edge && PF.real && UAlive(one)) {
                    int cuts = 0;
                    Il2CppObject* cl = RefAt(one, BL.offCutting);
                    ListAt(cl, 0, &cuts);
                    for (int j = 0; j < cuts && j < 8 && cutIn < 0; j++)
                        if (Il2CppObject* cut = ListAt(cl, j, &cuts); cut && (cutIn = FleshPart(PF.flesh, RefAt(cut, BL.offBody))) >= 0) {
                            const Vec3 from = GetPos(CallObj0(H.mCompTransform, one)), mid = PvpAxis(cutIn, from);
                            cutAt = VAdd(mid, VNorm(Minus(from, mid)), kPwSkin * (g_dog.scale > 0.01f ? g_dog.scale : 1.f));
                            hold = sh, own = UAlive(def) ? *(float*)((char*)def + PV.defDamage) : 10.f;
                            Il2CppObject* bt = CallObj0(H.mCompTransform, one);
                            GoreCut(w.gore, cutIn, from, VAdd(from, QRot(GetRot(bt), {0, 0, 1}), BL.offLength ? *(float*)((char*)one + BL.offLength) : 0.2f), BL.offWidth ? *(float*)((char*)one + BL.offWidth) : 0.02f, cutAt, now);
                        }
                }
                void* cols = UAlive(one) ? (void*)RefAt(one, edge ? PV.bladeCols : PV.bluntCols) : nullptr;
                for (uint32_t q = 0, m = cols ? il2cpp_array_length(cols) : 0; q < m && looked < 24; q++) {
                    Il2CppObject* col = (Il2CppObject*)ArrayAt(cols, q);
                    int on;
                    Vec3 p;
                    float gap = 1e9f;
                    if (!UAlive(col)) continue;
                    looked++, sharp |= edge != 0;
                    const bool hit = PvpTouch(col, &on, &p, &deep, &gap);
                    if (!hit && gap > 0.6f) continue;
                    touches |= hit;
                    if (hit) inside = fmaxf(inside, -gap);
                    const Vec3 then = OutOfPose(was, InPose(is, p)), move = Minus(p, then), body = Minus(bones[on], wasBones[on]);
                    const Vec3 rel = PvpFair() ? PvpEven(w, is, bones, on, p) : Vec3{(move.x - body.x) / dt, (move.y - body.y) / dt, (move.z - body.z) / dt};
                    const float speed = sqrtf(Len2(rel));
                    if (edge || !sharp) coming = fmaxf(coming, speed);
                    if (!hit || speed <= fastest) continue;
                    fastest = speed, v = rel, part = on, at = p, blade = edge != 0, hold = sh, met = blade ? one : nullptr;
                    own = UAlive(def) ? *(float*)((char*)def + PV.defDamage) : 10.f;
                }
            }
        }
    }
    bool thing = false;  // no weapon: what's solid of anything else
    if (PvpBluntOn() && MM.mTrigger && !touches && !deep && !w.in && cutIn < 0) {  // a gun's stock, a box, the back of a knife
        float quick = 0;
        for (GcHandle g : PvpAllOf(n, now)) {
            Il2CppObject* col = il2cpp_gchandle_get_target(g);
            int on;
            Vec3 p;
            float gap = 1e9f;
            bool through = false;
            if (!UAlive(col)) continue;
            const bool hit = PvpTouch(col, &on, &p, &through, &gap);
            if (!hit && gap > 0.6f) continue;
            const Vec3 then = OutOfPose(was, InPose(is, p)), move = Minus(p, then), body = Minus(bones[on], wasBones[on]);
            const Vec3 rel = PvpFair() ? PvpEven(w, is, bones, on, p) : Vec3{(move.x - body.x) / dt, (move.y - body.y) / dt, (move.z - body.z) / dt};
            const float speed = sqrtf(Len2(rel));
            if (!sharp) coming = fmaxf(coming, speed);
            if (!hit) continue;
            touches = thing = true, inside = fmaxf(inside, -gap);
            if (speed > quick) quick = speed, fastest = speed, v = rel, part = on, at = p, hold = any, own = 10.f;
        }
    }
    PvpMetSay(w, n, touches || deep, cutIn >= 0, part, fastest, deep ? kPwSkin : inside, bones, now);
    bool byHand = false;
    if (PF.real) {  // the game has decided: is it in, or only against them?
        const float before = fmaxf(w.came, fmaxf(coming, fastest));
        if (cutIn >= 0) {
            const Vec3 then = OutOfPose(was, InPose(is, cutAt)), m = Minus(cutAt, then), b = Minus(bones[cutIn], wasBones[cutIn]);
            const float speed = fmaxf(kPvStab, fmaxf(before, now - w.waitAt < 0.2 ? w.waitSpeed : 0));
            Vec3 way = {(m.x - b.x) / dt, (m.y - b.y) / dt, (m.z - b.z) / dt};
            if (Len2(way) < 0.01f) way = Minus(PvpAxis(cutIn, cutAt), cutAt);
            way = VNorm(way);
            touches = deep = blade = true, part = cutIn, at = cutAt, w.waitAt = -1e9;
            if (!w.in) fastest = speed, v = {way.x * speed, way.y * speed, way.z * speed};
        } else if (!w.in) {  // an edge that hasn't gone in: in a moment it has, or it was the flat of it (stopped by them, it hardly moves then)
            const double since = now - w.waitAt;
            bool as = false;  // a blade all the same, though the game doesn't have it in them
            if (touches && blade && since > 0.2)
                w.waitAt = now, w.waitSpeed = before, w.waitOwn = own, w.waitWay = VNorm(v), w.waitLocal = InPose(is, at), w.waitPart = part, w.helped = 0, w.waitStab = w.waitEdge = false, w.waitWide = 0;
            else if (since < 0.2) w.waitSpeed = fmaxf(w.waitSpeed, coming);
            if (met && PvpFair() && now - w.waitAt < 0.05) {
                Il2CppObject* bt = CallObj0(H.mCompTransform, met);
                const Vec3 f = QRot(GetRot(bt), {0, 0, 1}), r = QRot(GetRot(bt), {1, 0, 0});
                const int edges = BL.offEdges ? *(int*)((char*)met + BL.offEdges) : 2;  // 0 none, 1 one (its right), 2 both
                const float side = VDot(r, w.waitWay), wide = BL.offWidth ? *(float*)((char*)met + BL.offWidth) : 0.02f;
                const Vec3 root = GetPos(bt);
                w.waitRoot = InPose(is, root), w.waitTip = InPose(is, VAdd(root, f, BL.offLength ? *(float*)((char*)met + BL.offLength) : 0.2f)), w.waitWide = wide > 0.002f && wide < 0.3f ? wide : 0.02f;
                w.waitStab |= VDot(f, w.waitWay) > 0.7f && BL.offPoint && *(bool*)((char*)met + BL.offPoint);
                w.waitEdge |= edges && (edges == 2 ? fabsf(side) : side) > 0.5f;
                if (w.waitStab) BladeHelp(w, n, met, w.waitPart, {w.waitWay.x * w.waitSpeed, w.waitWay.y * w.waitSpeed, w.waitWay.z * w.waitSpeed});
            }
            if (now - w.waitAt < 0.05) return void((w.touchAt = now, w.came = before));
            if (since < 0.2) {
                as = PvpFair() && PieceOn("BAYONET_OFF") && (w.waitStab || w.waitEdge) && w.waitSpeed >= (n.heldLocal ? w.waitStab ? kPvStab : kPvBlow : kPvThrown);
                touches = true, blade = as, part = w.waitPart, at = OutOfPose(is, w.waitLocal), own = w.waitOwn, hold = any, fastest = w.waitSpeed;
                v = {w.waitWay.x * fastest, w.waitWay.y * fastest, w.waitWay.z * fastest}, w.waitAt = now - 0.2;
                if (as && !ArmorLetsByHand(part, at, w.waitStab, w.waitSpeed)) as = blade = false;  // it glances off what they wear
                byHand = as;
            }
        }
    }
    if (touches || deep) w.touchAt = now;
    const bool goes = sharp && (w.in || coming >= (n.heldLocal ? kPvStab : kPvThrown));
    if (goes || !(touches || deep) || (w.laid && !deep)) PvpMeet(w, n, !goes, now);  // never made solid while it's inside: it would be thrown out
    if (w.in && w.edge && (touches || deep)) PvpDrag(n, {(bones[w.part].x - wasBones[w.part].x) / dt, (bones[w.part].y - wasBones[w.part].y) / dt, (bones[w.part].z - wasBones[w.part].z) / dt}, w.way, dt);
    if (touches && !w.in && fastest < w.came && PvpBodySolid() && fastest > 0.01f) {  // stopped in this very frame: what it had before counts
        const float k = w.came / fastest;
        v = {v.x * k, v.y * k, v.z * k}, fastest = w.came;
    }
    w.came = touches ? 0 : coming;
    if (!touches) w.laid = false;
    else if (!w.in && !PF.real && blade && n.heldLocal && fastest < kPvStab && PvpCuts() && PvpBodySolid()) {
        if (!w.laid) {
            const Vec3 b = PvpAxis(part, at);
            w.cutAll = 0, w.laid = w.edge = true, w.part = part, w.local = InPose(is, at), w.way = VNorm(Minus(b, at)), w.drawn = 0, w.own = PvpEdge(fminf(own, 100.f), part);
        } else PvpDraw(w, is, was, bones, wasBones, now, dt);
    }
    if (w.in && w.edge && (touches || deep) && n.heldLocal && PvpCuts()) PvpDraw(w, is, was, bones, wasBones, now, dt);
    if (!touches) {
        w.saidStop = false;
        if (!PvpStabOnce() || now - w.touchAt > 0.15) {
            static int logs = 0;
            if (w.in && w.edge && LogMore(logs, 60)) LOG("PvP: %s is out of your friend: %.2f s in them, came at %.1f m/s, left at %.1f, cut on %d times (17)", NN(n), now - w.inAt, w.inSpeed, coming, w.cuts);
            w.in = false;
        }
        return;
    }
    if (blade && !w.in && cutIn < 0 && !byHand)
        if (const PvArmor* worn = ArmorAt(part, at); worn && ArmorHard(*worn)) blade = false;
    const float least = !n.heldLocal ? kPvThrown : blade ? kPvStab : PvpFair() ? kPvFairBlow : kPvBlow;
    if (!w.in && fastest < least && !w.saidStop) {
        static int logs = 0;
        w.saidStop = true;
        if (LogMore(logs, 60)) LOG("PvP: %s touched your friend at %.1f m/s, part %d: under %.1f, no blow; %s (17)", NN(n), fastest, part, least, PF.real || w.solid == 1 ? "their body stops it" : w.solid == 0 ? "it goes through" : "not made solid");
    }
    if (w.in || fastest < least || fastest > 60.f || now - w.hitAt < (PvpFair() && !blade ? 0.4 : 0.25) || !(own > 0)) return;
    float swing = 0, edge = 1;
    if (PvpArmOnly()) {
        thing |= !blade && NA.firearmType && UAlive(GetComponent(KeyGo(n.key), NA.firearmType));  // its front is no club, whatever the game calls it
        if (n.heldLocal) {
            swing = PvpSwing(w, is, at, PvpGrip(w, is), thing ? kPvFarEnd : 1.f);
            if (blade) edge = PvpEdgeTimes(swing);
        } else swing = fastest;
        if (!blade) {
            const float need = !n.heldLocal ? kPvTossed : thing ? kPvSwing : kPvSwingWeapon;
            if (swing < need) {
                static int logs = 0;
                if (!w.saidStop && LogMore(logs, 60)) LOG("PvP: %s met your friend at %.1f m/s, part %d, but your arm did only %.1f of it (from %.1f on it's a blow): a bump, it doesn't hurt (17)", NN(n), fastest, part, swing, need);
                w.saidStop = true;
                return;
            }
            fastest = fminf(fastest, swing);
        }
    }
    const float came = fastest;
    if (PvpFair()) fastest = fminf(fastest, n.heldLocal ? kPvArm : kPvFly);
    w.cutAll = 0;
    w.in = true, w.hitAt = w.inAt = now, w.inSpeed = fastest, w.cuts = 0;
    w.edge = blade, w.part = part, w.local = InPose(is, at), w.way = VNorm(v), w.drawn = 0, w.own = PvpEdge(fminf(own, 100.f), part);
    const float cuts = w.own * edge;
    float amount;
    if (blade && PvpFair()) amount = byHand && !w.waitStab ? PvpSlashAmount(cuts, fastest) : PvpStabAmount(cuts, fastest);
    else amount = fminf(150.f, cutIn >= 0 ? PvpStabAmount(cuts, fastest) : PvpBlowAmount(blade ? cuts : fminf(own, 100.f), fastest));
    if (!blade && PvpBluntOn() && HF.mMass && UAlive(VrbBody(n.key))) {
        const float mass = PvpBluntAmount(RbFloat(HF.mMass, VrbBody(n.key)), times, fastest);
        amount = PvpArmOnly() ? thing ? PvpThingAmount(RbFloat(HF.mMass, VrbBody(n.key)), fastest) : mass : PvpFair() ? fmaxf(1.f, mass) : fmaxf(PvpBlowAmount(fminf(own, 10.f), fastest) * 0.5f, mass);
    }
    if (!blade) amount *= PvpLess(kPvLessBlunt);
    if (PvpArmOnly() && !blade && amount < 1.f) return;  // it's felt, and hurts nobody
    w.severs = blade && SeversSosigs(n);
    if (byHand) BladeLine(w, is, part, at, now), w.edge = false;  // nothing of it is in them: it doesn't cut on
    PvpTellBlow(part, blade, at, v, amount);
    if (blade) CorpseCut(part, at, SeversSosigs(n));
    static int logs = 0;
    if (LogMore(logs, 100)) LOG("PvP: you hit your friend with %s, part %d, %.1f m/s, worth %.0f%s%s (17)", NN(n), part, came, amount, cutIn >= 0 ? ", it went in" : byHand ? w.waitStab ? ", a stab" : ", a slash" : "", n.heldLocal ? "" : ", thrown");
    if (UAlive(hold) && PV.mSfx) SafeCall(PV.mSfx, hold, nullptr, "the sound of a blow");
    Il2CppObject* ih = n.heldLocal && PV.mBuzz && w.hand >= 0 ? HandOf(g_netPlayer, w.hand) : nullptr;
    float strong = fminf(1.f, 0.3f + fastest / 12.f), secs = 0.06f;
    void* b[2] = {&strong, &secs};
    if (UAlive(ih)) SafeCall(PV.mBuzz, ih, b, "feeling a blow");
}
static void PvpBlowsFrame(double now) {
    const float dt = (float)(now - PF.last);
    PF.last = now;
    if (!PV.blows || !PvpSeen()) return void(PF.weapons.clear());
    for (int h = 0; h < 2; h++) {
        NetItem* n = InHand(h);
        if (!n) continue;
        PvWeapon* w = nullptr;
        for (auto& o : PF.weapons) if (o.id == n->id) w = &o;
        if (!w) {
            PF.weapons.push_back({}), w = &PF.weapons.back(), w->id = n->id;
            static const bool off = TEST_SWITCH("OLDSTAB_OFF");
            if (!off && StuckInWho(n->id) == g_who) {  // left in them a while ago: to take hold of it is no new stab
                w->in = w->edge = true, w->inAt = now;
                static int logs = 0;
                if (LogMore(logs, 20)) LOG("PvP: %s is still in your friend from before: taking hold of it doesn't hurt them again (17)", NN(*n));
            }
        }
        w->heldAt = now, w->hand = h;
    }
    for (size_t i = 0; i < PF.weapons.size();) {
        PvWeapon& w = PF.weapons[i];
        NetItem* n = NetById(w.id);
        if (!n || !n->mine || n->lookalike || !UAlive(n->key) || now - w.heldAt > 3.0) {
            if (n && UAlive(n->key)) PvpMeet(w, *n, false, now);
            PF.weapons.erase(PF.weapons.begin() + (long)i);
            continue;
        }
        PvpWeaponFrame(w, *n, now, dt);
        i++;
    }
}

// ==== being hurt ====

static bool PvpTaking() { return PV.taking; }
static bool PvpBlade() { return PV.taking && PV.blade; }  // playerwounds.inc: was it an edge?
static Il2CppObject* PvpBox(int part, Vec3 l, Vec3* at, Vec3* on = nullptr) {  // your own hit box for that part, and the place on it in the world
    Il2CppObject *hb = RefAt(g_netPlayer, PV.box[part < kPvHead ? 0 : part - 2]), *col = UAlive(hb) ? RefAt(hb, PV.col) : nullptr, *tr = UAlive(col) ? CallObj0(H.mCompTransform, col) : nullptr;
    if (!UAlive(tr)) return nullptr;
    if (part < kPvHead) {  // Player.Update_Hitboxes: the torso stands on the floor, turned as you face, up to under your head
        const float h = g_dog.halfUp > 0.01f ? g_dog.halfUp : 0.2f, high = ((float (*)(Il2CppObject*, const MethodInfo*))MethodPtr(PV.mGetHeight))(col, PV.mGetHeight);
        l.y = fmaxf(0, fminf(1, ((float)part + fmaxf(-h, fminf(h, l.y)) / (2 * h) + 0.5f) / 3.f)) * high;
    }
    *at = PwWorld(tr, l);
    if (on) *on = l;
    return hb;
}
static void PvpDied() {
    Il2CppObject* p = g_netPlayer;
    if (g_here.fac || !PV.handling || !PV.resetting) {
        LOG("PvP: your friend killed you (17)");
        return;
    }
    int32_t& how = *(int32_t*)((char*)p + PV.handling);
    // Player/DeathCoroutine asks half a second later
    if ((how != 0 && how != 1) || PV.fell == p) {
        LOG("PvP: your friend killed you; this place has its own way (17)");
        return;
    }
    PV.fell = p, PV.wasHandling = how;
    how = 1;
    LOG("PvP: your friend killed you; you're back at the dispenser in a moment (17)");
}
// Dying of anything else in the Hub or a sandbox: you keep what you carry
static struct { bool tried = false; Il2CppClass *challenge = nullptr, *lesson = nullptr; } g_ownWay;  // whose places start over
static void KeepThingsDying() {
    static const bool off = TEST_SWITCH("DIEKEEP_OFF");
    if (!g_ownWay.tried) g_ownWay.tried = true, g_ownWay.challenge = FindClass("", "Challenge_Manager"), g_ownWay.lesson = FindClass("", "SL_Manager");
    Il2CppObject* p = g_netPlayer;
    if (off || !GroupSession() || g_here.fac || Alive(g_here.board) || !PV.handling || !PV.resetting || PV.fell == p) return;
    int32_t& how = *(int32_t*)((char*)p + PV.handling);
    if (how != 0 || FirstObjectOf(g_ownWay.challenge) || FirstObjectOf(g_ownWay.lesson)) return;
    PV.fell = p, PV.wasHandling = how;
    how = 1;
    LOG("you died outside a run: you keep what you carry, and you're back at the dispenser in a moment (17)");
}
static void PvpBackFrame(double now) {  // on your feet again: the place's own way of dying comes back
    if (now < PV.safeTill && g_localPressed) PV.safeTill = now + kPvSafe;  // counted from when the dispenser lets go of you
    if (!PV.fell) return;
    Il2CppObject* p = g_netPlayer;
    if (!UAlive(p) || p != PV.fell) return void(PV.fell = nullptr);  // somewhere else meanwhile
    if (PlayerDead(p) || *((uint8_t*)p + PV.resetting)) return;
    PV.fell = nullptr;
    *(int32_t*)((char*)p + PV.handling) = PV.wasHandling;
    PV.safeTill = now + kPvSafe;
    LOG("you're back; until %.0f s after the dispenser your friend can't hurt you (17)", kPvSafe);
}
static bool PvpMayHurt() { return PvpOn() && UAlive(g_netPlayer) && !PlayerDead(g_netPlayer) && NowSec() >= PV.safeTill; }
static bool PvpSafe() { return AnyFriend(PvpOn) && NowSec() < PV.safeTill; }  // just back: their blasts don't reach you either, grenades.inc
static float PvpHealth() { return PW.ok && UAlive(g_netPlayer) ? *(float*)((char*)(Il2CppObject*)g_netPlayer + PW.offHealth) : 0; }
static void PvpBlast(float before) { if (PvpOn() && PvpHealth() < before) PV.hurtAt = NowSec(); }
static bool PvSane(Vec3 v, float most) { return SaneF(v.x) && SaneF(v.y) && SaneF(v.z) && Len2(v) <= most * most; }
static void PvpNo(const char* what, const char* why, int part, float value) {  // it came, and does nothing: never without a word
    static int logs = 0;
    if (LogMore(logs, 60)) LOG("PvP: your friend's %s did nothing: %s (%d, %.1f) (17)", what, why, part, value);
}
static void OnPvpShot(Rd& r) {
    const int part = r.u8();
    Vec3 l = PvV(r), normal = PvV(r), vel = PvV(r);
    float sum[5];
    for (float& f : sum) f = r.f();  // mass, energy, and the bullet's three settings
    const int n = r.u8();
    if (r.bad || part >= kPvParts || n < 1 || n > kPvMaxHits || !PvSane(l, 1.f) || !PvSane(normal, 1.1f) || !PvSane(vel, 5000.f)) return PvpNo("shot", "a place or a speed that can't be", part, 0);
    // sum[4], what it does to armour, is below 0 for the AK's and 51 other rounds: the game's own data, PlayerArmorPenetrationDamage
    static const bool strict = TEST_SWITCH("PVPNEG_OFF");
    for (int i = 0; i < 5; i++) if (!SaneF(sum[i]) || sum[i] < (i == 4 && !strict ? -1000.f : 0.f)) return PvpNo("shot", "a number of its bullet is out of bounds, which one:", i, sum[i]);
    if (sum[0] > 5.f || sum[2] > 100.f) return PvpNo("shot", "too heavy, or its damage too great", part, sum[2]);
    alignas(16) static char ev[kPvMaxHits * 0x100];
    if (PV.eSize > 0x100) return;
    memset(ev, 0, sizeof(ev));
    for (int i = 0; i < n; i++) {
        char* e = ev + (size_t)i * PV.eSize;
        for (size_t o : {PV.eVel, PV.eShell, PV.eAfter}) { const Vec3 v = PvV(r); if (r.bad || !PvSane(v, 5000.f)) return PvpNo("shot", "a hit of it can't be, which one:", i, sqrtf(Len2(v))); memcpy(e + o, &v, 12); }
        for (size_t o : {PV.eMass, PV.eMassShell, PV.eMassAfter}) { const float f = r.f(); if (r.bad || !(f >= 0 && f <= 5.f)) return PvpNo("shot", "a weight in a hit of it can't be, which one:", i, f); memcpy(e + o, &f, 4); }
        e[PV.eType] = (char)r.u8();
        if (r.bad || (uint8_t)e[PV.eType] > 4) return PvpNo("shot", "a kind of hit this game doesn't know, which one:", i, 0);
    }
    if (!PvpMayHurt()) return PvpNo("shot", "you can't be hurt just now (dead, or just out of the dispenser)", part, 0);
    Vec3 gives = {};  // ProjectileCbImpact.ApplyHitForce
    for (int i = 0; i < n; i++) {
        const char* e = ev + (size_t)i * PV.eSize;
        Vec3 in, out;
        float m;
        memcpy(&in, e + PV.eVel, 12), memcpy(&out, e + PV.eAfter, 12), memcpy(&m, e + PV.eMass, 4);
        gives = VAdd(gives, Minus(in, out), Len2(out) > 0.01f ? 0.25f * m : m);
    }
    HitMe(part, gives, l);
    Vec3 at;
    Il2CppObject* hb = PvpBox(part, l, &at);
    if (!hb) return PvpNo("shot", "you have no hit box there", part, 0);
    const int32_t id = PvId(RefAt(hb, PV.col));
    for (int i = 0; i < n; i++) {
        char* e = ev + (size_t)i * PV.eSize;
        const float dist = 1;
        memcpy(e + PV.ePoint, &at, 12), memcpy(e + PV.eNormal, &normal, 12), memcpy(e + PV.eDist, &dist, 4), memcpy(e + PV.eCol, &id, 4);
    }
    float gave = sum[0], fast = sqrtf(Len2(vel)), work = sum[1];
    PvpGiven(ev, n, &gave, &fast, &work);
    const GoreSize mark = GoreOnPlayer(GoreOfShot(gave, fast, work, sum[2], PvpExits(ev, n)));
    const float times = PvpShotTimes(sum[1]);
    alignas(16) char hs[0x100] = {};
    const PvArr all = {ev, n, 1};
    memcpy(hs, &all, sizeof(all)), memcpy(hs + PV.hsAt, &at, 12), memcpy(hs + PV.hsNormal, &normal, 12), memcpy(hs + PV.hsVel, &vel, 12);
    memcpy(hs + PV.hsMass, &sum[0], 4), memcpy(hs + PV.hsEnergy, &sum[1], 4), memcpy(hs + PV.hsSet, &sum[2], 12);
    PAR.stopped = false;
    if (PvpArmorOn() && PAR.sums) {
        ArmorMine(NowSec(), true);
        const int place = ArmorPlace(part, l);
        float more = 0;
        PAR.stopped = place >= 0 && ArmorStopsShot(hs, n, times, PAR.mine[place], &more);
        sum[4] += more;
    }
    sum[2] *= times;
    memcpy(hs + PV.hsSet, &sum[2], 12);
    void* a[1] = {hs};
    const float before = PvpHealth();
    g_goreTaking = mark;
    PV.taking = true, PV.blade = false, PV.hurtAt = NowSec();
    SafeCall(PV.mOnHit, hb, a, "your friend's bullet hitting you");
    PV.taking = false;
    static int logs = 0;
    if (LogMore(logs, 100)) LOG("PvP: your friend's shot hit you, part %d, %d hit(s): it took %.1f, %.0f left; the bullet: %.1f, armour %.1f%s (17)", part, n, before - PvpHealth(), PvpHealth(), sum[2], sum[4], PAR.stopped ? ", yours stopped it" : "");
}
static void OnPvpBlow(Rd& r) {
    const int part = r.u8();
    const bool blade = r.u8() != 0;
    const Vec3 l = PvV(r), v = PvV(r);
    float amount = r.f();
    if (r.bad || part > kPvHead || !PvSane(l, 1.f) || !PvSane(v, 61.f) || !(amount > 0 && amount <= 150.f)) return PvpNo("blow", "a number of it is out of bounds", part, amount);
    if (!PV.blows || !PvpMayHurt()) return PvpNo("blow", "you can't be hurt just now (dead, or just out of the dispenser)", part, amount);
    HitMe(part, HrMost({v.x * (blade ? 0.8f : 2.5f), v.y * (blade ? 0.8f : 2.5f), v.z * (blade ? 0.8f : 2.5f)}, 40.f), l);  // a club with the arm behind it: about 2.5 kg; an edge goes through and gives less
    Vec3 at, on;
    Il2CppObject *hb = PvpBox(part, l, &at, &on), *col = hb ? RefAt(hb, PV.col) : nullptr;
    if (!hb) return PvpNo("blow", "you have no hit box there", part, amount);
    alignas(16) char sum[0x200] = {};
    if (PW.direction + 12 > sizeof(sum)) return;
    const Vec3 n = {-v.x, -v.y, -v.z};  // as a Sosig's swing (SosigHands/Hand.EvaluateMeleeSwing)
    memcpy(sum + PW.amount, &amount, 4), memcpy(sum + PW.collider, &col, 8), memcpy(sum + PW.position, &at, 12), memcpy(sum + PW.normal, &n, 12), memcpy(sum + PW.direction, &v, 12);
    void* a[1] = {sum};
    const float before = PvpHealth();
    const PvArmor worn = [&] { if (PvpArmorOn()) ArmorMine(NowSec(), true); const int k = PvpArmorOn() ? ArmorPlace(part, l) : -1; return k < 0 ? PvArmor() : PAR.mine[k]; }();
    PAR.stopped = amount < worn.need;
    PV.taking = true, PV.blade = blade && !ArmorHard(worn), PV.hurtAt = NowSec();
    if (!ArmorBlow(hb, on, sum)) SafeCall(PV.mMelee, hb, a, "your friend's blow hitting you");
    PV.taking = false;
    static int logs = 0;
    if (LogMore(logs, 100)) LOG("PvP: your friend's %s hit you, part %d, worth %.0f: it took %.1f, %.0f left%s (17)", blade ? "blade" : "blow", part, amount, before - PvpHealth(), PvpHealth(), PAR.stopped ? ", your armour stopped it" : "");
}
static bool TouchOn();                          // touch.inc
static void HeadGiveFrame(double now);          // headgive.inc
static void TouchFrame(double now, bool pvp);
static void PalmPushFrame(double now);  // palmpush.inc
static void OnTouched(Rd& r);
static void OnPunched(Rd& r);  // punch.inc
static void OnCorpseCut(int whose, int joint);  // corpse.inc
static void OnGoreMark(Rd& r);                    // pvpgore.inc
static_assert(kNmPvp == 78 && PVK_MARK == 7, "pvpgore.inc sends these as numbers");
static void PunchFrame();
static void OnPvpMsg(const std::string& msg) {  // shareditems.inc: ReadMessage
    if (PvpOff()) return;
    Rd r(msg);
    r.u8();
    const uint8_t kind = r.u8();
    if (r.bad) return;
    if (kind == PVK_SET) {
        const bool on = r.u8() == 1;
        if (r.bad) return;
        if (on != (PF.theirs && PF.theirsFrom == M.inSession)) LOG("PvP: your friend switched it %s (17)", on ? "on" : "off");
        PF.theirs = on, PF.theirsFrom = M.inSession;
    } else if (PV.ok) {
        if (kind == PVK_SHOT) { if (FairOkOf(g_who, FAIR_SHOT, NowSec())) OnPvpShot(r); }  // the host's too: these are players
        else if (kind == PVK_BLOW) { if (FairOkOf(g_who, FAIR_BLOW, NowSec())) OnPvpBlow(r); }
        else if (kind == PVK_TOUCH) OnTouched(r);
        else if (kind == PVK_PUNCH) { if (FairOkOf(g_who, FAIR_BLOW, NowSec())) OnPunched(r); }
        else if (kind == PVK_ARMOR) OnArmor(r);
        else if (kind == PVK_MARK) OnGoreMark(r);
        else if (kind == PVK_CUT) { const int whose = r.u8(), joint = r.u8(); if (!r.bad) OnCorpseCut(whose, joint); }
    }
}

static void PvpFrame(double now) {
    if (PvpOff() || !R.tried) return;
    if (!PV.tried) PvpResolve();
    PV.layer = g_hitLayerOk;
    if (!PV.ok) return;
    if (g_cfg.mode == Config::OFF) PV.mine = false;  // a choice is for one lobby
    PvpFromHost();
    bool any = false;
    g_pvBullets = false;
    EachFriend([&] {
    To to(g_who);
    if (g_cfg.mode == Config::OFF) PF.theirs = false;
    if (!PeerLive() || !E.peerSession) PF.toldTo = 0;
    else if (PF.toldTo != E.peerSession || PF.toldEpoch != M.epoch || PF.told != PV.mine) {
        PF.toldTo = E.peerSession, PF.toldEpoch = M.epoch, PF.told = PV.mine;
        Wr w;
        w.u8(kNmPvp), w.u8(PVK_SET), w.u8(PV.mine);
        MsgSend(w.s);
    }
    ArmorTell(now);
    const bool on = PvpOn();
    if (on != PF.was) PF.was = on, LOG("PvP: %s (17)", on ? "on for both: you can hurt each other now" : "off: nobody hurts the other");
    PvpShapes(on || TouchOn(), on, now);
    any |= on;
    });
    if (uint32_t* m = PvpMask()) {
        const uint32_t both = 1u << kHitLayer | 1u << kFleshLayer, to = g_pvBullets ? *m | both : *m & ~both;
        if (to != *m) *m = to;
    }
    FleshMeetsFrame(now);
    TouchFrame(now, any);
    PalmPushFrame(now);
    HeadGiveFrame(now);
    PunchFrame();
    EachFriend([&] {
        if (PvpOn()) PvpBlowsFrame(now);
        else PF.weapons.clear();
    });
    const bool dead = UAlive(g_netPlayer) && PlayerDead(g_netPlayer);
    if (dead && !PV.wasDead) now - PV.hurtAt < kPvDue ? PvpDied() : KeepThingsDying();  // in this very frame: the game asks how in half a second
    PV.wasDead = dead;
    PvpBackFrame(now);
}
