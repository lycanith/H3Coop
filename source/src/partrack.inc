// ==== the friend's gun: break action pushed shut, slide racked ====
// Two pieces on partner.inc
// BREAK ACTION

struct RackApi {
    bool barrelOk = false, ok = false;
    size_t offMuzzle = 0;                                                    // Barrel
    Il2CppObject* handleType = nullptr;                                      // CyclicBoltHandle
    size_t hGun = 0, hBolt = 0, hRef = 0, hMax = 0, hDir = 0, hScale = 0, hType = 0, hPoints = 0, hAnim = 0, hPos = 0, hVel = 0, hHeld = 0, hAnimDir = 0;
    size_t gpHands = 0;                                                      // GrabPoint
    size_t gpGrab = 0, gBolts = 0, cOne = 0, cMany = 0;                      // BoltHandleGrabPoint; the gun; CyclicBoltCollection
    size_t bLen = 0, bPos = 0, bVel = 0, bAcc = 0, bMain = 0, bBuffer = 0, bAnim = 0;  // CyclicBolt
    size_t aTr = 0, aCustom = 0, aStart = 0;                                 // AnimationTransform
    // the feel of it (RackCfg): the bolt's weight and springs, how hard the hand pulls at this point
    size_t bKg = 0, bMainS = 0, bBufS = 0, bBufLen = 0, bRubs = 0, bFric = 0, bStic = 0, sFull = 0, sIdle = 0, sK = 0, gpForce = 0;
    bool feel = false;
    const MethodInfo *mMove = nullptr, *mDraw = nullptr, *mAnim = nullptr, *mUpdate = nullptr;
} RK;
typedef void (*SelfUpdateFn)(Il2CppObject*, const MethodInfo*);
static SelfUpdateFn orig_SelfUpdate = nullptr;
static void hk_SelfUpdate(Il2CppObject* gun, const MethodInfo* m);

// Not while your own hand is on the barrel's half, or a shell is on its way into it
static struct {
    bool on = false;
    Il2CppObject* pointType = nullptr;                                 // GrabPoint
    size_t offChamber = 0, offAnim = 0;                                // Barrel; Chamber.roundInsertAnimator (asked without one it throws)
    const MethodInfo *mHeld = nullptr, *mInserting = nullptr;  // GrabPoint.get_IsBeingHeld, Chamber.get_RoundInsertAnimatorPlaying
    const MethodInfo* mIsTrigger = nullptr;                    // Collider's
} BX;
static void ResolveBarrelBusy() {
    Il2CppClass *P = FindClass("Footlong", "GrabPoint"), *B = FindClass("Footlong.FirearmModules", "Barrel"), *C = FindClass("Footlong.FirearmModules", "Chamber");
    if (P) BX.pointType = TypeObj(P), BX.mHeld = FindMethod(P, "get_IsBeingHeld", 0);
    if (B) BX.offChamber = FieldOff(B, "chamber");
    if (C) BX.mInserting = FindMethod(C, "get_RoundInsertAnimatorPlaying", 0), BX.offAnim = FieldOff(C, "roundInsertAnimator");
    BX.on = !TEST_SWITCH("BARRELBUSY_OFF");
    if (Il2CppClass* K = FindClass("UnityEngine", "Collider")) BX.mIsTrigger = FindMethod(K, "get_isTrigger", 0);
    if (!BL.tried) ResolveBlades();
}

static void ResolveRack() {
    if (Il2CppClass* B = FindClass("Footlong.FirearmModules", "Barrel")) RK.offMuzzle = FieldOff(B, "muzzle");
    if (!AC.offBarrels) if (Il2CppClass* G = FindClass("Footlong", "BreachLoadingFirearm")) AC.offBarrels = FieldOff(G, "barrels");
    if (Il2CppClass* C = FindClass("Footlong.FirearmModules", "BarrelCollection")) {
        if (!AC.offOne) AC.offOne = FieldOff(C, "singleBarrel");
        if (!AC.offMany) AC.offMany = FieldOff(C, "multiBarrels");
    }
    RK.barrelOk = AC.hingeOk && AC.offBarrels && AC.offOne && AC.offMany && RK.offMuzzle && !TEST_SWITCH("BARRELSHUT_OFF");
    ResolveBarrelBusy();
    LOG("the friend's open break action: %s (120)", RK.barrelOk ? "you can push it shut" : "only they can shut it");

    Il2CppClass *H1 = FindClass("Footlong.FirearmModules", "CyclicBoltHandle"), *P = NestedIn("Footlong.FirearmModules", "CyclicBoltHandle", "BoltHandleGrabPoint"), *B = FindClass("Footlong.FirearmModules", "CyclicBolt"),
                *C = FindClass("Footlong.FirearmModules", "CyclicBoltCollection"), *A = NestedIn("Footlong.FirearmModules", "CyclicBolt", "AnimationTransform"), *G = FindClass("Footlong", "SelfLoadingFirearm");
    if (H1 && P && B && C && A && G) {
        RK.handleType = TypeObj(H1);
        RK.hGun = FieldOff(H1, "firearm"), RK.hBolt = FieldOff(H1, "boltIndex"), RK.hRef = FieldOff(H1, "referenceTransform"), RK.hMax = FieldOff(H1, "maxPullLength");
        RK.hDir = FieldOff(H1, "cycleDirection"), RK.hScale = FieldOff(H1, "movementScale"), RK.hType = FieldOff(H1, "handleType"), RK.hPoints = FieldOff(H1, "grabPoints");
        RK.hAnim = FieldOff(H1, "boltHandleTransform"), RK.hPos = FieldOff(H1, "posNrm"), RK.hVel = FieldOff(H1, "velNrm"), RK.hHeld = FieldOff(H1, "isHeld");
        RK.hAnimDir = FieldOff(H1, "animationDirection");
        RK.gpGrab = FieldOff(P, "grabPoint"), RK.gBolts = FieldOff(G, "bolts"), RK.cOne = FieldOff(C, "singleBolt"), RK.cMany = FieldOff(C, "multiBolts");
        RK.bLen = FieldOff(B, "cycleLength"), RK.bPos = FieldOff(B, "posNrm"), RK.bVel = FieldOff(B, "velNrm"), RK.bAcc = FieldOff(B, "accelNrm");
        RK.bMain = FieldOff(B, "hasMainSpring"), RK.bBuffer = FieldOff(B, "hasBufferSpring"), RK.bAnim = FieldOff(B, "animTransform");
        if (Il2CppClass* S = NestedIn("Footlong.FirearmModules", "CyclicBolt", "Spring")) {
            RK.bKg = FieldOff(B, "mass"), RK.bMainS = FieldOff(B, "mainSpring"), RK.bBufS = FieldOff(B, "bufferSpring"), RK.bBufLen = FieldOff(B, "bufferLength");
            RK.bRubs = FieldOff(B, "alwaysApplyFriction"), RK.bFric = FieldOff(B, "boltFriction"), RK.bStic = FieldOff(B, "boltStiction");
            RK.sFull = FieldOff(S, "fullLength"), RK.sIdle = FieldOff(S, "idleLength"), RK.sK = FieldOff(S, "springConstant"), RK.gpForce = FieldOff(P, "grabForceScale");
            RK.feel = RK.bKg && RK.bMainS && RK.bBufS && RK.bBufLen && RK.bRubs && RK.bFric && RK.bStic && RK.sFull && RK.sIdle && RK.sK && RK.gpForce && !TEST_SWITCH("RACKSPRING_OFF");
            if (TEST_SWITCH("RACKSPRING_OFF"))  // said here too: h3coop.cfg is read after kSlidePart was made
                for (auto& p : g_partnerParts) if (p.kind == PH_SLIDE) p.far = 0.25f;
        }
        RK.aTr = FieldOff(A, "transform"), RK.aCustom = FieldOff(A, "useCustomAnimation"), RK.aStart = FieldOff(A, "localStartPos");
        RK.mMove = FindMethod(B, "MoveBoltTo", 2), RK.mDraw = FindMethod(B, "UpdateTransforms", 0), RK.mAnim = FindMethod(A, "SetTransformFromAnimation", 1);
        RK.mUpdate = FindMethod(G, "Update", 0);
        if (Il2CppClass* GP = FindClass("Footlong", "GrabPoint")) RK.gpHands = FieldOff(GP, "holdingHands");
        RK.ok = RK.handleType && RK.hGun && RK.hBolt && RK.hRef && RK.hMax && RK.hDir && RK.hScale && RK.hType && RK.hPoints && RK.hAnim && RK.hPos && RK.hVel && RK.hHeld &&
                RK.hAnimDir && RK.gpGrab && RK.gBolts && RK.cOne && RK.cMany && RK.bLen && RK.bPos && RK.bVel && RK.bAcc && RK.bMain && RK.bBuffer && RK.bAnim &&
                RK.aTr && RK.aCustom && RK.aStart && RK.mMove && RK.mDraw && RK.mAnim && H.mGetLocalPos && H.mSetLocalPos && RK.mUpdate && MethodPtr(RK.mUpdate) && !TEST_SWITCH("RACK_OFF");
        if (RK.ok) SwapMethodPtr(RK.mUpdate, (void*)hk_SelfUpdate, (void**)&orig_SelfUpdate);
        RK.ok = RK.ok && orig_SelfUpdate;
    }
    LOG("the friend's slide, pump or charging handle: %s (120)", RK.ok ? "you can rack it" : "only they can rack it");
    if (RK.ok) LOG("...it pulls back at your hand as on your own gun: %s (120)", RK.feel ? "yes" : "no");
}

// ==== 1. the break action ====

struct HingeWay { bool ok = false; Vec3 axis = {}, at = {}; float open = 0; };  // as the gun sees it; degrees from shut to open
static Vec3 VCross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
// The hinge, from the barrel's place shut and open: the one line that stays where it is
static HingeWay HingeBetween(const Pose& shut, const Pose& open) {
    HingeWay w;
    Quat q = QMul({open.qx, open.qy, open.qz, open.qw}, QInv({shut.qx, shut.qy, shut.qz, shut.qw}));
    if (q.w < 0) q = {-q.x, -q.y, -q.z, -q.w};
    float s = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z);
    if (s < 0.05f) return w;  // less than 6 degrees: as good as shut
    w.axis = {q.x / s, q.y / s, q.z / s}, w.open = 2 * atan2f(s, q.w) * 57.29578f;
    Vec3 d = VAdd(PosOf(open), PosOf(shut), -1.f);
    d = VAdd(d, w.axis, -VDot(d, w.axis));
    w.at = VAdd(PosOf(shut), VAdd(d, VCross(w.axis, d), q.w / s), 0.5f);
    w.ok = w.open < 170.f;
    return w;
}
static Pose HingeTurned(const Pose& shut, const HingeWay& w, float deg) {
    float a = deg * 0.0087266f, s = sinf(a);
    Quat q = {w.axis.x * s, w.axis.y * s, w.axis.z * s, cosf(a)}, r = QMul(q, {shut.qx, shut.qy, shut.qz, shut.qw});
    Vec3 p = VAdd(w.at, QRot(q, VAdd(PosOf(shut), w.at, -1.f)));
    return {p.x, p.y, p.z, r.x, r.y, r.z, r.w};
}
static float HingeAngleTo(const HingeWay& w, Vec3 from, Vec3 to) {
    Vec3 a = VAdd(from, w.at, -1.f), b = VAdd(to, w.at, -1.f);
    return TurnAbout(&w.axis.x, &a.x, &b.x);
}
static Vec3 InPose(const Pose& p, Vec3 v) { return PosOf(PoseRel(p, {v.x, v.y, v.z, 0, 0, 0, 1})); }
static Vec3 OutOfPose(const Pose& p, Vec3 v) { return PosOf(PoseMul(p, {v.x, v.y, v.z, 0, 0, 0, 1})); }

struct OpenBarrel { ActItem* a = nullptr; Il2CppObject *gun = nullptr, *tr = nullptr; HingeWay way; Vec3 spot = {}; float d = 1e9f, t = 0, along = 0; };  // spot: world; t: how far along, 1 = the muzzle; along: the hand itself, behind the hinge < 0
// The friend's open barrel
static bool OpenBarrelNear(NetItem& n, Vec3 hand, OpenBarrel& o, bool forend = false) {
    auto i = g_actItems.find(n.id);
    if (!RK.barrelOk || i == g_actItems.end() || !i->second.shown || i->second.want.locked) return false;
    ActItem& a = i->second;
    Il2CppObject *gun = a.gun ? il2cpp_gchandle_get_target(a.gun) : nullptr, *h = HingeOf(gun), *tr = BarrelTr(h), *all = h ? RefAt(gun, AC.offBarrels) : nullptr;
    if (!UAlive(tr) || !all) return false;
    Il2CppObject* one = RefAt(all, AC.offOne);
    void* many = RefAt(all, AC.offMany);
    if (many && il2cpp_array_length(many) && ArrayAt(many, 0)) one = (Il2CppObject*)ArrayAt(many, 0);
    Il2CppObject* muzzle = one ? RefAt(one, RK.offMuzzle) : nullptr;
    if (!UAlive(muzzle)) return false;
    o.way = HingeBetween(a.rest, a.barrel);
    if (!o.way.ok) return false;
    o.a = &a, o.gun = gun, o.tr = tr;
    Vec3 c = OutOfPose(GunPose(gun), o.way.at), m = VAdd(GetPos(muzzle), c, -1.f), v = VAdd(hand, c, -1.f);
    float l = VDot(m, m), t = l > 1e-6f ? VDot(v, m) / l : 1.f, low = 0.45f;
    if (forend && l > 1e-6f) low = fminf(low, 0.08f / sqrtf(l));
    o.t = t < low ? low : t > 1 ? 1.f : t, o.along = t;
    o.spot = VAdd(c, m, o.t);
    o.d = sqrtf(Dist2(o.spot, hand));
    return true;
}
static uint32_t g_shutAsked = 0, g_shutGun = 0;  // the request that's waited for
static double g_shutYes = 0;                     // ...they said yes to it, then
// It's pushed to `deg` of its way: shown there, and most of the way shut the owner is asked, once a push
static bool BarrelGo(int hand, NetItem& n, Vec3 on, Vec3 to, float shown, float theirs, float range, double now);  // partstate.inc
static bool BarrelPushOn();
static bool PuppetHere(int hand, uint32_t gun);
static void HandOut(int hand, double now);  // your hand is off it: said to the owner
// How far your hand may turn it
static float BarrelMost(float open, float end, bool holds) {
    end = fabsf(end);
    return holds && end > open && end < 170 ? end : open;
}
static void PushBarrel(OpenBarrel& o, NetItem& n, float deg, uint32_t& asked, double now, int hand, Vec3 on, bool holds = false) {
    Il2CppObject* h = holds && AC.offMost && PieceOn("BARRELWIDE_OFF") ? HingeOf(o.gun) : nullptr;
    const float most = BarrelMost(o.way.open, h ? *(float*)((char*)h + AC.offMost) : 0, holds);
    deg = deg < 0 ? 0 : deg > most ? most : deg;
    const bool go = BarrelPushOn(), puppet = PuppetHere(hand, n.id);
    if (!puppet && !asked && deg < (go ? fminf(4.f, 0.1f * o.way.open) : 0.3f * o.way.open) && (asked = PartnerAsk(3, n, ""))) g_shutAsked = asked, g_shutGun = n.id, g_shutYes = 0;
    const Pose to = HingeTurned(o.a->rest, o.way, deg);
    if (go && !BarrelGo(hand, n, on, OutOfPose(to, on), deg, HingeAngleTo(o.way, OutOfPose(o.a->rest, on), OutOfPose(o.a->barrel, on)), most, now) && !asked)
        return;  // theirs has been elsewhere for a while: it's shown as it is
    o.a->pushTo = asked ? o.a->rest : to;
    o.a->pushUntil = now + (asked ? 1.2 : 0.1);
}

// A hand shuts one's own by the forend
static bool BarrelForend() {
    static const bool off = TEST_SWITCH("BARRELFOREND_OFF");
    return !off;
}
// Your hand on the open barrel is shown closed around it, on the forend's own grab point
static bool GripOfBody(Il2CppObject* gp, Il2CppObject* body, Il2CppObject** in);  // partgrip.inc
static Il2CppObject* BarrelHandAt(Il2CppObject* gun, Vec3 hand) {
    static const bool off = TEST_SWITCH("BARRELHAND_OFF");
    Il2CppObject *h = off ? nullptr : HingeOf(gun), *body = h ? RefAt(h, AC.offBarrel) : nullptr, *go = UAlive(body) ? KeyGo(body) : nullptr, *best = nullptr;
    void* arr = UAlive(go) && BX.pointType && NA.offGpParents && NA.offInteractableVrb ? GetComponentsDeep(go, BX.pointType) : nullptr;
    float bd = 1e9f;
    for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && i < 32; i++) {
        Il2CppObject *gp = (Il2CppObject*)ArrayAt(arr, i), *in = nullptr;
        if (!UAlive(gp) || !GripOfBody(gp, body, &in)) continue;
        const float d = Dist2(GetPos(CallObj0(H.mCompTransform, gp)), hand);
        if (d < bd) bd = d, best = gp;
    }
    return best;
}
static bool BarrelReach(NetItem& gun, Vec3 hand, PartSpot& s) {
    OpenBarrel o;
    if (!OpenBarrelNear(gun, hand, o, BarrelForend())) return false;
    if (o.t < 0.45f && o.d > 0.08f) return false;  // a hand at the shells isn't one at the forend
    s.part = s.at = o.tr, s.where = o.spot, s.look = BarrelHandAt(o.gun, hand);
    if (BarrelForend()) s.behind = -0.08f;
    return true;
}
static void BarrelHeld(NetItem& gun, PartHold& p, int hand, double now) {
    Vec3 to, from;
    OpenBarrel o;
    if (!PartnerPull(p, hand, &to, &from) || !OpenBarrelNear(gun, to, o, BarrelForend())) return PartnerLetGo(hand);  // shut by now: done
    if (p.user && p.user != g_shutAsked) return PartnerLetGo(hand);                                  // they said no
    PushBarrel(o, gun, HingeAngleTo(o.way, OutOfPose(o.a->rest, p.onPart), InPose(GunPose(o.gun), to)), p.user, now, hand, p.onPart, true);
}
static void BarrelLeft(NetItem*, PartHold&, int hand, int, double now) { HandOut(hand, now); }
static const int kBarrelPart = PartnerAddPart({PH_BARREL, "open barrel", "BARRELSHUT_OFF", BarrelReach, nullptr, BarrelHeld, BarrelLeft, 0.12f, 0.4f});

// An open hand pushes it as well: it has to come from outside, where the barrel hangs to
struct Palm { uint32_t gun = 0, asked = 0; Vec3 spot = {}; float off = 0; double rest = -1e9; };
static Palm g_palm[2];
// The area by which a hand pushes it is small on purpose
static bool BarrelArea() { return PieceOn("BARRELAREA_OFF"); }
static bool PalmAt(const OpenBarrel& o, bool on) {  // on: it's pushing already
    if (!BarrelArea()) return o.d <= (on ? 0.12f : 0.07f);
    return o.d <= (on ? 0.09f : 0.045f) && o.along > (on ? 0.15f : 0.35f) && o.along < 1.15f;
}
static void BarrelStops();
// Their game said yes, and then a shell or their own hand came between (BarrelStops, there): it stays open, and nobody says so
static void BarrelNotShut(double now) {
    if (!g_shutAsked || !(g_shutYes > 0) || now - g_shutYes < 1.6 || !PieceOn("BARRELNOTSHUT_OFF")) return;
    auto i = g_actItems.find(g_shutGun);
    if (i != g_actItems.end() && !i->second.want.locked) {
        i->second.pushUntil = -1e9;
        NetItem* n = NetById(g_shutGun);
        NLOG("the barrel of your friend's %s didn't stay shut in their game: it's shown open again (120)", n ? NN(*n) : "gun");
    }
    g_shutAsked = 0, g_shutYes = 0;
}
static bool AnyBarrelOpen() {  // is one of the friend's shown open?
    for (auto& i : g_actItems) if (i.second.shown && !i.second.want.locked) return true;
    return false;
}
static void BarrelPalms(double now) {
    BarrelStops();
    BarrelNotShut(now);
    if (!RK.barrelOk || !PartnerOn() || !PartnerTogether() || !PT.ok) return;
    const bool any = AnyBarrelOpen();
    for (int h = 0; h < 2; h++) {
        Palm& p = g_palm[h];
        if (!any && !p.gun) continue;
        Il2CppObject *ih = g_netPlayer ? HandOf(g_netPlayer, h) : nullptr, *hp = UAlive(ih) ? RefAt(ih, PT.offHover) : nullptr;
        if (!UAlive(hp) || PartnerHolding(h) || g_workHand[h].id || UAlive(RefAt(ih, IT.offHoldInteractable)) || now < p.rest) {
            if (p.gun && !PartnerHolding(h)) HandOut(h, now);
            if (BarrelArea() && UAlive(hp) && UAlive(RefAt(ih, IT.offHoldInteractable))) p.rest = now + 0.6;
            p.gun = p.asked = 0;
            continue;
        }
        Vec3 at = GetPos(hp);
        OpenBarrel o;
        if (!p.gun) {
            for (auto& n : g_net) {
                if (!GunInTheirHand(n) || !OpenBarrelNear(n, at, o) || !PalmAt(o, false)) continue;
                Pose g = GunPose(o.gun);
                float off = HingeAngleTo(o.way, InPose(g, o.spot), InPose(g, at));
                if (off < 0 || (BarrelArea() && off > 60)) continue;  // on the other side, or behind it already
                p.gun = n.id, p.asked = 0, p.off = off, p.spot = InPose(ReadPose(o.tr), o.spot);
                break;
            }
            continue;
        }
        NetItem* n = NetById(p.gun);
        if (!n || !GunInTheirHand(*n) || !OpenBarrelNear(*n, at, o) || !PalmAt(o, true) || (p.asked && p.asked != g_shutAsked)) {
            HandOut(h, now);
            p.gun = p.asked = 0, p.rest = now + 0.5;
            continue;
        }
        PushBarrel(o, *n, HingeAngleTo(o.way, OutOfPose(o.a->rest, p.spot), InPose(GunPose(o.gun), at)) - p.off, p.asked, now, h, p.spot);
    }
}
// Your copy of their barrel is one stiff piece with the gun
struct BarrelPass { uint32_t gun = 0; GcHandle barrel = 0, item = 0; double at = -1e9; bool seen = false; };
static std::vector<BarrelPass> g_barrelPass;
static int g_barrelPairs = 0;
static void BarrelPassSet(Il2CppObject* barrel, Il2CppObject* item, bool pass) {
    Il2CppObject *ga = UAlive(barrel) ? KeyGo(barrel) : nullptr, *gb = UAlive(item) ? KeyGo(item) : nullptr;
    void *as = UAlive(ga) ? GetComponentsDeep(ga, U.colliderType) : nullptr, *bs = UAlive(gb) ? GetComponentsDeep(gb, U.colliderType) : nullptr;
    auto solid = [](Il2CppObject* c) { return UAlive(c) && !(BX.mIsTrigger && BoxedBool(SafeInvoke(BX.mIsTrigger, c, nullptr, "looking at a collider"))); };
    for (uint32_t i = 0, n = as ? il2cpp_array_length(as) : 0; i < n && i < 16; i++) {
        Il2CppObject* a = (Il2CppObject*)ArrayAt(as, i);
        if (!solid(a)) continue;
        for (uint32_t k = 0, m = bs ? il2cpp_array_length(bs) : 0; k < m && k < 32; k++) {
            Il2CppObject* b = (Il2CppObject*)ArrayAt(bs, k);
            if (!solid(b) || a == b) continue;
            void* v[3] = {a, b, &pass};
            SafeInvoke(BL.mIgnore, nullptr, v, "what goes through an open barrel");
            g_barrelPairs += pass ? 1 : -1;
        }
    }
}
static void BarrelItems(double now) {
    static double next = 0;
    if (g_barrelPass.empty() ? !g_held[0].vrb && !g_held[1].vrb : now < next) return;  // nothing goes through, and nothing is held that could
    if ((g_barrelPass.empty() && !AnyBarrelOpen()) || !BL.mIgnore || !BX.mIsTrigger || !U.colliderType || !PieceOn("BARRELITEM_OFF")) return;
    next = now + 0.05;
    for (auto& p : g_barrelPass) p.seen = false;
    auto want = [&](uint32_t gun, Il2CppObject* barrel, Il2CppObject* item) {
        if (!UAlive(barrel) || !UAlive(item) || barrel == item) return;
        for (auto& p : g_barrelPass) {
            if (il2cpp_gchandle_get_target(p.barrel) != barrel || il2cpp_gchandle_get_target(p.item) != item) continue;
            p.seen = true;
            if (now - p.at > 1.0) p.at = now, g_barrelPairs = 0, BarrelPassSet(barrel, item, true);  // Unity forgets a pair when one is switched off
            return;
        }
        BarrelPass p;
        p.gun = gun, p.barrel = il2cpp_gchandle_new(barrel, false), p.item = il2cpp_gchandle_new(item, false), p.at = now, p.seen = true;
        g_barrelPairs = 0;
        BarrelPassSet(barrel, item, true);
        g_barrelPass.push_back(p);
        NetItem* n = NetById(gun);
        static int logs = 0;
        if (n && LogMore(logs, 20)) NLOG("your friend's %s hangs open: what you hold goes through its barrel here, %d pairs (120)", NN(*n), g_barrelPairs);
    };
    for (auto& i : g_actItems) {
        NetItem* n = NetById(i.first);
        Il2CppObject* gun = n && i.second.gun ? il2cpp_gchandle_get_target(i.second.gun) : nullptr;
        if (!UAlive(gun)) continue;
        Il2CppObject* h = HingeOf(gun);
        if (!h || !UAlive(RefAt(h, AC.offBarrel))) continue;
        if (n->mine || !i.second.shown || i.second.want.locked) continue;
        for (auto& g : g_held) if (UAlive(g.vrb) && KeyVrb(g.vrb) != KeyVrb(n->key)) want(i.first, RefAt(h, AC.offBarrel), g.vrb);
    }
    for (size_t k = g_barrelPass.size(); k-- > 0;) {
        BarrelPass& p = g_barrelPass[k];
        if (p.seen) continue;
        BarrelPassSet(il2cpp_gchandle_get_target(p.barrel), il2cpp_gchandle_get_target(p.item), false);
        FreeHandle(p.barrel), FreeHandle(p.item);
        g_barrelPass.erase(g_barrelPass.begin() + (long)k);
    }
}
static const char* BarrelBusy(Il2CppObject* gun) {  // owner; null: it may be shut
    if (!BX.on || !UAlive(gun)) return nullptr;
    Il2CppObject *hinge = HingeOf(gun), *body = hinge ? RefAt(hinge, AC.offBarrel) : nullptr, *go = UAlive(body) ? CallObj0(H.mCompGameObject, body) : nullptr, *all = RefAt(gun, AC.offBarrels);
    void* points = BX.pointType && BX.mHeld && UAlive(go) ? GetComponentsDeep(go, BX.pointType) : nullptr;
    for (uint32_t i = 0, c = points ? il2cpp_array_length(points) : 0; i < c; i++) {
        Il2CppObject* p = (Il2CppObject*)ArrayAt(points, i);
        if (UAlive(p) && BoxedBool(SafeInvoke(BX.mHeld, p, nullptr, "looking at a barrel's grip"))) return "your own hand is on the barrel";
    }
    if (!all || !BX.offChamber || !BX.offAnim || !BX.mInserting) return nullptr;
    auto loading = [&](Il2CppObject* b) {
        Il2CppObject* ch = b ? RefAt(b, BX.offChamber) : nullptr;
        return ch && RefAt(ch, BX.offAnim) && BoxedBool(SafeInvoke(BX.mInserting, ch, nullptr, "looking for a shell halfway in"));
    };
    bool shell = loading(RefAt(all, AC.offOne));
    void* many = RefAt(all, AC.offMany);
    for (uint32_t i = 0, c = many ? il2cpp_array_length(many) : 0; i < c && i < 16 && !shell; i++) shell = loading((Il2CppObject*)ArrayAt(many, i));
    return shell ? "a shell is halfway in" : nullptr;
}
static void BarrelStops() {  // a hand or a shell came while it's being shut: it stays open
    for (auto& i : g_actItems) {
        if (i.second.closeAt < 0 || !i.second.gun) continue;
        const char* no = BarrelBusy(il2cpp_gchandle_get_target(i.second.gun));
        if (!no) continue;
        i.second.closeAt = -1e9;
        NLOG("your break action isn't shut for your friend after all: %s (120)", no);
    }
}
static bool BarrelDo(NetItem& gun, Rd&, int, Wr&, uint8_t& why) {  // owner
    ActItem* a = ActFor(gun.id);
    Il2CppObject *g = a ? ActGun(*a, gun) : nullptr, *h = HingeOf(g);
    if (!RK.barrelOk || !h) return why = PW_PIECE, false;
    if (const char* no = BarrelBusy(g)) {
        NLOG("%s: your friend can't push it shut now: %s (120)", NN(gun), no);
        return why = PW_PIECE + 1, false;
    }
    if (!BoxedBool(SafeInvoke(AC.mLocked, h, nullptr, "reading a break action")) && a->closeAt < 0) a->closeAt = NowSec();
    return true;
}
static void BarrelAnswer(uint32_t no, uint32_t gun, int result, uint8_t, Rd&) {
    auto i = g_actItems.find(gun);
    if (i != g_actItems.end() && result == PA_NO) i->second.pushUntil = -1e9;  // it hangs as theirs does
    if (no == g_shutAsked && result == PA_NO) g_shutAsked = 0;
    if (no == g_shutAsked && result != PA_NO) g_shutYes = NowSec();
}
static const int kBarrelShut = PartnerAddWhat({3, "break action shut", "BARRELSHUT_OFF", BarrelDo, BarrelAnswer});

// ==== 2. racking ====

// ONE RACKS AT A TIME, over the whole gun (RACKONE_OFF: only the very handle was looked at)
static bool RackOne() {
    static const bool off = TEST_SWITCH("RACKONE_OFF");
    return !off;
}
struct OwnHandles { GcHandle key = 0; std::vector<GcHandle> all; double at = -1e9; };
static std::unordered_map<uint32_t, OwnHandles> g_ownHandles;  // the handles of the guns in your hands
struct OwnSaid { bool on = false; int ends = 0; uint32_t seq = 0; HandEntry last = {}; double sentAt = -1e9; };
static std::unordered_map<uint32_t, OwnSaid> g_ownSaid;        // owner: what the friend was told
struct TheirRack { uint32_t epoch = 0, seq = 0; bool on = false; double at = -1e9; };
static std::unordered_map<uint32_t, TheirRack> g_theirRack;    // the friend's own hand on their gun, as told

static void ForgetHandles(OwnHandles& o) {
    for (auto& h : o.all) FreeHandle(h);
    FreeHandle(o.key);
    o = OwnHandles();
}
static bool HandOnHandle(Il2CppObject* h) {
    const bool theirs = PuppetsHold();  // a friend's hand that's a real one here is in those lists too: not your own
    if (*(bool*)((char*)h + RK.hHeld) && (!theirs || !RK.gpHands)) return true;
    void* arr = RK.gpHands ? RefAt(h, RK.hPoints) : nullptr;  // isHeld is a frame old
    for (uint32_t k = 0, c = arr ? il2cpp_array_length(arr) : 0; k < c; k++) {
        Il2CppObject *p = (Il2CppObject*)ArrayAt(arr, k), *gp = p ? RefAt(p, RK.gpGrab) : nullptr, *list = UAlive(gp) ? RefAt(gp, RK.gpHands) : nullptr;
        int hands = 0;
        if (list) ListAt(list, 0, &hands);
        for (int i = 0, n = hands; i < n && i < 4; i++) if (!theirs || !PuppetIs(ListAt(list, i, &hands))) return true;
    }
    return false;
}
// Which of your gun's handles your own hand is on (-1: none)
static int OwnHandleHeld(NetItem& n, double now) {
    if (!RK.ok || !UAlive(n.key)) return -1;
    OwnHandles& o = g_ownHandles[n.id];
    if (now - o.at > 1.0 || !o.key || il2cpp_gchandle_get_target(o.key) != n.key) {
        ForgetHandles(o);
        o.at = now, o.key = il2cpp_gchandle_new(n.key, false);
        Il2CppObject* go = KeyGo(n.key);
        void* arr = UAlive(go) ? GetComponentsDeep(go, RK.handleType) : nullptr;
        for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && i < 16; i++) o.all.push_back(il2cpp_gchandle_new((Il2CppObject*)ArrayAt(arr, i), false));
    }
    for (size_t i = 0; i < o.all.size(); i++) {
        Il2CppObject* h = il2cpp_gchandle_get_target(o.all[i]);
        if (UAlive(h) && UAlive(RefAt(h, RK.hGun)) && IsKind(RefAt(h, RK.hGun), NA.SelfLoading) && HandOnHandle(h)) return (int)i;
    }
    return -1;
}
// Is the owner's own hand on a slide, pump or charging handle of it?
static bool OwnerRacking(NetItem& gun) {
    if (!RackOne()) return false;
    if (gun.mine) return OwnHandleHeld(gun, NowSec()) >= 0;
    auto t = g_theirRack.find(gun.id);
    return t != g_theirRack.end() && t->second.on && t->second.epoch == gun.epoch && NowSec() - t->second.at < 0.6;
}
static void OwnerSays(NetItem& n, const HandEntry& e, double now) {
    if (!RK.ok || !PartnerOn() || e.epoch < n.epoch || e.a[2] < 1) return;
    TheirRack& t = g_theirRack[n.id];
    uint32_t seq = (uint32_t)e.a[2];
    if (t.epoch == e.epoch && seq <= t.seq && t.seq - seq < 1000) return;  // overtaken by a newer one
    t.epoch = e.epoch, t.seq = seq, t.on = !(e.flags & PF_END), t.at = now;
}
static void TellOwnHands(double now) {
    if (!RK.ok || !RackOne() || !PartnerOn() || !PartnerTogether()) return;
    for (auto& n : g_net) {
        if (!n.mine || n.lookalike || !n.id) continue;
        int w = n.heldLocal ? OwnHandleHeld(n, now) : -1;
        auto f = g_ownSaid.find(n.id);
        if (w < 0 && f == g_ownSaid.end()) continue;
        OwnSaid& s = f == g_ownSaid.end() ? g_ownSaid[n.id] : f->second;
        bool changed = s.on != (w >= 0);
        s.on = w >= 0;
        if (changed) s.ends = s.on ? 0 : 3;
        if ((!s.on && s.ends <= 0) || (!changed && now - s.sentAt < (s.on ? 0.1 : 1.0 / 30))) continue;
        if (!s.on) s.ends--;
        s.sentAt = now, s.seq = s.seq >= 90000 ? 1 : s.seq + 1;
        HandEntry e = {};
        e.id = n.id, e.epoch = n.epoch, e.kind = PK_SLIDE, e.which = (uint8_t)(w < 0 ? 0 : w & 15), e.hand = 1, e.flags = s.on ? 0 : PF_END, e.rot[3] = 32767;
        e.a[2] = (float)s.seq;
        s.last = e;
        SendPart(e);
    }
}

struct Racked {  // owner: the friend's hand on one of your guns
    GcHandle gun = 0, handle = 0;
    int which = 0;
    PartSaid said;
    int who = 1;  // whose holds are counted
    uint32_t hold = 0, seq = 0, done = 0;
    uint32_t muted = 0;      // the hold your own hand has ended
    int due = 0;             // times to pull it all the way that are still to be done
    float pull = 0;
    bool engaged = false;    // it's off its place because of them
    bool back = false;       // the last of those is done, and it hasn't been forward since
    double last = -1e9;
};
static std::unordered_map<uint32_t, Racked> g_racked;
static int g_racks = 0;

static void* HandlesOf(NetItem& n) {  // searches the whole gun: once per grab, not per handle
    Il2CppObject* go = UAlive(n.key) ? KeyGo(n.key) : nullptr;
    return UAlive(go) ? GetComponentsDeep(go, RK.handleType) : nullptr;
}
static Il2CppObject* HandleAt(void* arr, int which) {
    Il2CppObject* h = arr && which < (int)il2cpp_array_length(arr) ? (Il2CppObject*)ArrayAt(arr, which) : nullptr;
    return UAlive(h) && UAlive(RefAt(h, RK.hGun)) && IsKind(RefAt(h, RK.hGun), NA.SelfLoading) ? h : nullptr;
}
static Il2CppObject* HandleOf(NetItem& n, int which) { return HandleAt(HandlesOf(n), which); }
static Il2CppObject* HandlePoint(Il2CppObject* h, int k) {  // the GrabPoint
    void* arr = RefAt(h, RK.hPoints);
    Il2CppObject* p = arr && k < (int)il2cpp_array_length(arr) ? (Il2CppObject*)ArrayAt(arr, k) : nullptr;
    p = p ? RefAt(p, RK.gpGrab) : nullptr;
    return UAlive(p) ? p : nullptr;
}
static Il2CppObject* BoltOfHandle(Il2CppObject* h) {
    Il2CppObject *g = RefAt(h, RK.hGun), *c = UAlive(g) ? RefAt(g, RK.gBolts) : nullptr;
    if (!c) return nullptr;
    int i = *(int*)((char*)h + RK.hBolt);
    void* many = RefAt(c, RK.cMany);
    if (many && i >= 0 && i < (int)il2cpp_array_length(many)) return (Il2CppObject*)ArrayAt(many, i);
    return RefAt(c, RK.cOne);
}
static float& FloatAt(Il2CppObject* o, size_t off) { return *(float*)((char*)o + off); }
static bool& BoolAt(Il2CppObject* o, size_t off) { return *(bool*)((char*)o + off); }
static bool IsCharging(Il2CppObject* h) { return *(int*)((char*)h + RK.hType) == 1; }  // HandleType: Direct 0, Charging 1
static float HandleEnd(Il2CppObject* h, Il2CppObject* b) {  // how far the handle takes the bolt
    float mm = FloatAt(h, RK.hMax), len = FloatAt(b, RK.bLen) * 1000;
    return !IsCharging(h) || !(mm > 0) || !(len > 0) || mm > len ? 1.f : mm / len;
}

static void MoveRacked(Il2CppObject* b, float to, float dt) {
    float v = (to - FloatAt(b, RK.bPos)) / dt;
    FloatAt(b, RK.bVel) = v < -25 ? -25 : v > 25 ? 25 : v;  // what a round flies out with, and the knock at the end
    FloatAt(b, RK.bAcc) = 0;
    void* a[2] = {&to, &dt};
    SafeCall(RK.mMove, b, a, "racking your gun for your friend");
    FloatAt(b, RK.bVel) = 0;
}
static void MuteRack(uint32_t id, Racked& r) {
    if (!r.hold || r.muted == r.hold) return;
    r.muted = r.hold, r.due = 0, r.engaged = r.back = false;
    NetItem* n = NetById(id);
    NLOG("%s: your own hand is on its slide, pump or handle: your friend's does nothing (120)", n ? NN(*n) : "gun");
}
// Before the gun's own Update
static bool RackBolt(uint32_t id, Racked& r, Il2CppObject* h, Il2CppObject* b, double now) {
    float dt = (float)fmin(fmax(now - r.last, 0.002), 0.03), end = HandleEnd(h, b);
    r.last = now;
    NetItem* own = NetById(id);
    if (BoolAt(h, RK.hHeld) || (own && OwnerRacking(*own))) {  // your own hand goes first
        if (RackOne()) MuteRack(id, r);
        r.due = 0, r.engaged = r.back = false;
        return false;
    }
    if (r.muted && r.muted == r.hold) return r.due = 0, false;
    bool on = r.said.hand && now - r.said.at < 0.3;
    float pos = FloatAt(b, RK.bPos);
    if (r.due > 0) {
        bool again = r.back && pos > 0.5f * end;  // it hasn't come forward since the last one: that first
        MoveRacked(b, again ? 0.f : end, dt);
        r.engaged = true, r.back = !again;
        if (!again) {
            r.due--;
            bool went = FloatAt(b, RK.bPos) > 0.5f * end;  // a locked pump, a safety: it stays
            if (went) g_racks++;
            else r.back = false;
            NLOG(went ? "%s: your friend pulled its slide all the way back (120)" : "%s: your friend pulled at its slide, something locks it (120)", own ? NN(*own) : "gun");
        }
    } else if (on) {
        float to = r.pull < end ? r.pull : end;
        if (IsCharging(h) && to < pos && !r.engaged) return false;  // a charging handle takes the bolt back only
        if (to > 0.02f) r.engaged = true;
        if (!r.engaged) return false;                               // only resting on it: the gun works as ever
        float want = pos + (to - pos) * (1 - expf(-dt * 60));
        MoveRacked(b, fabsf(want - to) < 0.01f ? to : want, dt);
        float got = FloatAt(b, RK.bPos);
        if (to <= 0.02f && (got <= 0.02f || fabsf(got - pos) < 1e-4f)) r.engaged = false;  // forward, or caught
        if (got < 0.5f * end) r.back = false;
    } else {
        r.engaged = r.back = false;
        return false;
    }
    if (IsCharging(h)) FloatAt(h, RK.hPos) = on ? fminf(r.pull, end) : FloatAt(b, RK.bPos), FloatAt(h, RK.hVel) = 0;
    return true;
}
static void hk_SelfUpdate(Il2CppObject* gun, const MethodInfo* m) {
    for (auto& i : g_racked) {
        Racked& r = i.second;
        if (!r.gun || il2cpp_gchandle_get_target(r.gun) != gun) continue;
        Il2CppObject *h = il2cpp_gchandle_get_target(r.handle), *b = UAlive(h) && UAlive(gun) ? BoltOfHandle(h) : nullptr;
        if (!b || !RackBolt(i.first, r, h, b, NowSec())) break;
        bool &s1 = BoolAt(b, RK.bMain), &s2 = BoolAt(b, RK.bBuffer), was1 = s1, was2 = s2;
        s1 = s2 = false;
        orig_SelfUpdate(gun, m);
        s1 = was1, s2 = was2;
        return;
    }
    orig_SelfUpdate(gun, m);
}
static void ForgetRacked(Racked& r) { FreeHandle(r.gun), FreeHandle(r.handle), r.gun = r.handle = 0; }
// So many times all the way back in this hold: those not done yet are due
static bool RackDue(NetItem& n, uint32_t hold, uint32_t times, int which) {
    Racked& r = g_racked[n.id];
    if (r.who != g_who) {
        if (r.said.hand && NowSec() - r.said.at < 0.3) return false;  // another friend's hand is on it
        r.who = g_who, r.hold = r.seq = r.done = r.muted = 0, r.said = {};
    }
    if (hold < r.hold) return false;
    if (hold > r.hold) r.hold = hold, r.done = r.seq = 0, r.pull = 0;
    if (r.muted != hold && OwnerRacking(n)) MuteRack(n.id, r);
    if (r.muted == hold) return r.said = {}, false;
    if (!r.gun || r.which != which || !UAlive(il2cpp_gchandle_get_target(r.handle))) {
        ForgetRacked(r);
        Il2CppObject* h = HandleOf(n, which);
        if (!h) return false;
        r.which = which, r.handle = il2cpp_gchandle_new(h, false), r.gun = il2cpp_gchandle_new(RefAt(h, RK.hGun), false);
        r.engaged = r.back = false, r.last = NowSec();
    }
    if (times > r.done) r.due += (int)fmin(times - r.done, 4), r.done = times;
    return true;
}
static Il2CppObject* SlideHand(NetItem& n, const HandEntry& e, double now) {  // owner; the part their hand is shown on
    if (!RK.ok || !PartnerOn() || !n.heldLocal || e.a[0] < 0 || e.a[1] < 1 || e.a[2] < 1) return nullptr;
    uint32_t hold = (uint32_t)e.a[1], seq = (uint32_t)e.a[2], times = (uint32_t)(e.a[0] / 2);
    if (!RackDue(n, hold, times, e.which & 15)) return nullptr;
    Racked& r = g_racked[n.id];
    Il2CppObject *h = il2cpp_gchandle_get_target(r.handle), *gp = HandlePoint(h, e.which >> 4), *tr = gp ? CallObj0(H.mCompTransform, gp) : nullptr;
    if (seq <= r.seq || !PartHandTakes(r.said, HandNo(e.hand), now)) return tr;  // overtaken by a newer one
    r.seq = seq;
    if (e.flags & PF_END) r.said = {};
    else r.said.hand = HandNo(e.hand), r.said.at = now, r.pull = fminf(e.a[0] - 2 * times, 1.f);
    return tr;
}
static void OnRackEvent(const Ev& e) {
    NetItem* n = NetById(e.a);
    uint32_t epoch;
    memcpy(&epoch, &e.f[0], 4);
    if (!RK.ok || !PartnerOn() || !n || !n->mine || n->lookalike || !n->heldLocal || n->epoch != epoch) return;
    RackDue(*n, e.b >> 8, e.b & 255, e.pad[0] & 15);
}

struct SlideHeard { bool begun = false, back = false, fore = false; };  // which clicks it's ready to make
static void SlideClicks(NetItem& gun, Il2CppObject* b, SlideHeard& s, float pull);  // partsound.inc
struct MyRack {  // your hand on theirs
    SlideHeard heard;
    uint32_t gun = 0;
    GcHandle handle = 0;
    int partAt = 0;                    // which of the item's moving parts shows where it is
    Vec3 spot = {};                    // where it was taken hold of, as referenceTransform sees it
    float base = 0, pull = 0;          // where the slide was then; where your hand has it
    bool known = false, back = false;  // `base` could be read; it's all the way back
    double slowSince = 0;
    bool stuck = false;                // it doesn't come along in their game
    SlideCfg cfg;                      // the feel of it: `pull` runs after the hand, by the gun's springs (SlideStep)
    SlideMove mv;
    bool feel = false;
    double stepped = 0;
    float ahead = 0;                   // how far the hand was ahead of it at most, m
    uint32_t hold = 0, seq = 0, times = 0;
    HandEntry last = {};
    double sentAt = -1e9;
    int ends = 0;
    float most = 0, theirMost = 0;     // how far your hand had it back in this hold; how far theirs was seen to come
    uint32_t leftGun = 0;              // your hand is off it, and theirs hasn't caught up yet: it's still shown as you left it
    double left = 0, fades = -1;       // since when; since when it goes over to theirs
    bool runs = false;                 // let go, it runs forward by its own springs
};
static MyRack g_myRack[2];
static uint32_t g_holdNo = 0;
static void KickSlide(MyRack& r, int hand, NetItem& n, Il2CppObject* h, Il2CppObject* b, const SlideHits& s);  // rackkick.inc
static bool KickOn();
static void LeadAt(int hand, NetItem& n, Il2CppObject* bolt, Il2CppObject* firearm, bool action, float p, Vec3 axis, bool stuck, double now, float theirs);  // rackrounds.inc
static void RackRounds(int hand, NetItem& n, Il2CppObject* h, Il2CppObject* b, float p, bool stuck, double now, float theirs) {  // the rounds on it go along
    Il2CppObject* f = RefAt(h, RK.hGun);
    if (UAlive(f)) LeadAt(hand, n, b, f, false, p, QRot(GetRot(CallObj0(H.mCompTransform, f)), {0, 0, -FloatAt(b, RK.bLen)}), stuck, now, theirs);
}
static Pose LeverRef(NetItem& n, Il2CppObject* ref);  // partstate.inc

// Where an AnimationTransform is on its way, from its place `lp`
static bool AnimPos(Il2CppObject* an, Vec3 dir, float len, Vec3 lp, float* pos) {
    if (!an || BoolAt(an, RK.aCustom) || !UAlive(RefAt(an, RK.aTr)) || !(len > 0)) return false;
    *pos = VDot(VAdd(lp, *(Vec3*)((char*)an + RK.aStart), -1.f), dir) / len;
    return SaneF(*pos);
}
struct RackView { Il2CppObject *anim = nullptr, *tr = nullptr; Vec3 dir = {0, 0, -1}; };  // CyclicBolt.UpdateTransforms: backwards is -z
static RackView ViewOf(Il2CppObject* h, Il2CppObject* b) {
    RackView v;
    v.anim = IsCharging(h) ? nullptr : RefAt(b, RK.bAnim);
    if (!v.anim || !UAlive(RefAt(v.anim, RK.aTr))) v.anim = RefAt(h, RK.hAnim), v.dir = *(Vec3*)((char*)h + RK.hAnimDir);
    v.tr = v.anim ? RefAt(v.anim, RK.aTr) : nullptr;
    if (!UAlive(v.tr)) v.tr = v.anim = nullptr;
    return v;
}
static Vec3 LocalPos(Il2CppObject* t) { return ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mGetLocalPos))(t, H.mGetLocalPos); }
static float TheirPull(NetItem& n, MyRack& r, Il2CppObject* h, Il2CppObject* b, double now) {  // where it is in their game, as last heard
    float p = r.base;
    if (r.partAt > 0 && r.partAt < (int)n.parts.size() && n.parts[r.partAt].have && now - n.parts[r.partAt].changed < 30.0) {
        RackView v = ViewOf(h, b);
        AnimPos(v.anim, v.dir, FloatAt(b, RK.bLen), n.parts[r.partAt].lp, &p);
    }
    return p;
}
static void InsidesBySlide(Il2CppObject* h, Il2CppObject* b, float pull, double now);  // insides.inc: what it moves inside
static bool BarrelRides(Il2CppObject* b);
static size_t BarrelPosAt();
static void ShowRack(Il2CppObject* h, Il2CppObject* b, float pull, bool off) {  // off: your hand is
    float &pos = FloatAt(b, RK.bPos), was = pos, at = 0;
    if (IsCharging(h) && !off)  // a charging handle takes the bolt back only: a bolt that's caught stays
        if (Il2CppObject* an = RefAt(b, RK.bAnim)) if (UAlive(RefAt(an, RK.aTr))) AnimPos(an, {0, 0, -1}, FloatAt(b, RK.bLen), LocalPos(RefAt(an, RK.aTr)), &at);
    if (pull >= at) {
        const bool rides = BarrelRides(b);
        const float barrel = rides ? FloatAt(b, BarrelPosAt()) : 0;
        pos = pull;
        if (rides) FloatAt(b, BarrelPosAt()) = pull;
        SafeCall(RK.mDraw, b, nullptr, "showing a slide");
        InsidesBySlide(h, b, pull, NowSec());
        if (rides) FloatAt(b, BarrelPosAt()) = barrel;
        pos = was;
    }
    Il2CppObject *an = RefAt(h, RK.hAnim), *t = an ? RefAt(an, RK.aTr) : nullptr;
    if (!UAlive(t)) return;
    if (BoolAt(an, RK.aCustom)) {
        void* a[1] = {&pull};
        SafeCall(RK.mAnim, an, a, "showing a charging handle");
    } else {
        Vec3 p = VAdd(*(Vec3*)((char*)an + RK.aStart), *(Vec3*)((char*)h + RK.hAnimDir), pull * FloatAt(b, RK.bLen));
        ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mSetLocalPos))(t, p, H.mSetLocalPos);
    }
}

// What the gun's bolt weighs and what holds it, read from the copy
static bool RackCfg(Il2CppObject* h, Il2CppObject* b, int point, SlideCfg& c) {
    if (!RK.feel) return false;
    auto spring = [&](size_t off, SlideSpring& s) {
        Il2CppObject* o = RefAt(b, off);
        if (o) s.full = FloatAt(o, RK.sFull), s.idle = FloatAt(o, RK.sIdle), s.k = FloatAt(o, RK.sK);
        return o != nullptr;
    };
    c.len = FloatAt(b, RK.bLen), c.kg = FloatAt(b, RK.bKg) * 0.001f, c.end = HandleEnd(h, b), c.pullsOnly = IsCharging(h);
    c.main = BoolAt(b, RK.bMain) && spring(RK.bMainS, c.mainSpring), c.buffer = BoolAt(b, RK.bBuffer) && spring(RK.bBufS, c.bufferSpring);
    c.bufferLen = FloatAt(b, RK.bBufLen), c.rubs = !c.main || BoolAt(b, RK.bRubs), c.friction = FloatAt(b, RK.bFric), c.stiction = FloatAt(b, RK.bStic);
    void* arr = RefAt(h, RK.hPoints);
    Il2CppObject* p = arr && point < (int)il2cpp_array_length(arr) ? (Il2CppObject*)ArrayAt(arr, point) : nullptr;
    if (p) c.scale = FloatAt(p, RK.gpForce);
    return SlideCfgOk(c);
}

// That's a thing of the game's own: BoltHandleGrabPoint.UpdatePressCheck
static struct {
    bool tried = false, ok = false;
    size_t can = 0, mm = 0, reach = 0, press = 0, hasMid = 0, midAt = 0, midId = 0, touchId = 0, pressId = 0;  // BoltHandleGrabPoint
    const MethodInfo* mBlend = nullptr;                                                                        // GrabPoint.SetPoseBlending
} PC2;
struct PressCheck { bool shown = false; float reach = 0, press = 0, back = 0; double at = 0; };  // back: how far the finger has the slide, 0 to 1 of its way
static PressCheck g_pressCheck[2];
static bool PressCheckOn() {
    if (!PC2.tried) {
        PC2.tried = true;
        Il2CppClass *P = FindClass("Footlong.FirearmModules", "CyclicBoltHandle/BoltHandleGrabPoint"), *G = FindClass("Footlong", "GrabPoint");
        if (P && G) {
            PC2.can = FieldOff(P, "canPressCheck"), PC2.mm = FieldOff(P, "pressCheckBoltPos"), PC2.reach = FieldOff(P, "pressCheckReachTime"), PC2.press = FieldOff(P, "pressCheckPressTime"), PC2.hasMid = FieldOff(P, "pressCheckHasReachPose");
            PC2.midAt = FieldOff(P, "pressCheckReachPosePosition"), PC2.midId = FieldOff(P, "pressCheckReachPoseName"), PC2.touchId = FieldOff(P, "pressCheckTouchPoseName"), PC2.pressId = FieldOff(P, "pressCheckPressPoseName"), PC2.mBlend = FindMethod(G, "SetPoseBlending", 2);
            PC2.ok = PC2.can && PC2.mm && PC2.reach && PC2.press && PC2.hasMid && PC2.midAt && PC2.midId && PC2.touchId && PC2.pressId && PC2.mBlend;
        }
        LOG("looking into the chamber of a friend's pistol (B or Y behind the slide): %s (120)", PC2.ok ? "seen by both" : "not found, only they see it");
    }
    return PC2.ok && PieceOn("PRESSCHECK_OFF");
}
static float Toward(float v, float to, float time, float dt) { return time <= 0 ? to : v < to ? fminf(to, v + dt / time) : fmaxf(to, v - dt / time); }
static float Unit01(float v) { return v > 0 ? v < 1 ? v : 1 : 0; }  // nothing sane: 0
static void PressPose(Il2CppObject* gp, Il2CppObject* id, float v) {
    void* a[2] = {id, &v};
    if (id && UAlive(gp)) SafeInvoke(PC2.mBlend, gp, a, "your finger behind a slide");
}
static float PressCheckStep(Il2CppObject* h, Il2CppObject* b, int point, int hand, float at, double now, bool over) {  // at: where the slide is drawn
    PressCheck& c = g_pressCheck[hand];
    void* arr = RefAt(h, RK.hPoints);
    Il2CppObject *p = PressCheckOn() && arr && point < (int)il2cpp_array_length(arr) ? (Il2CppObject*)ArrayAt(arr, point) : nullptr, *gp = p && BoolAt(p, PC2.can) ? RefAt(p, RK.gpGrab) : nullptr;
    if (!UAlive(gp)) return c = PressCheck(), 0.f;
    const float len = FloatAt(b, RK.bLen), full = FloatAt(p, PC2.mm) * 0.001f;
    const bool down = !over && HandButton(hand, 1, now);
    if (over) c.reach = c.press = 0;
    else {
        const float dt = c.at ? (float)fmin(fmax(now - c.at, 0.0), 0.05) : 0.f;
        c.at = now;
        c.reach = Toward(c.reach, down || c.press > 0 ? 1.f : 0.f, FloatAt(p, PC2.reach), dt);
        c.press = Toward(c.press, down && c.reach >= 1 ? 1.f : 0.f, FloatAt(p, PC2.press), dt);
    }
    const float even = c.press * c.press * (3 - 2 * c.press);
    c.back = len > 0.001f && SaneF(full) ? Unit01(full / len) * even : 0;
    if (c.reach > 0 || c.shown) {
        const float mid = FloatAt(p, PC2.midAt), gone = full > 0 ? Unit01(fmaxf(at, c.back) * len / full) : 0;
        PressPose(gp, RefAt(p, PC2.pressId), gone * even);
        if (BoolAt(p, PC2.hasMid)) {
            PressPose(gp, RefAt(p, PC2.midId), mid > 0 ? Unit01(c.reach / mid) : 0);
            PressPose(gp, RefAt(p, PC2.touchId), mid < 1 ? Unit01((c.reach - mid) / (1 - mid)) : 0);
        } else PressPose(gp, RefAt(p, PC2.touchId), c.reach);
        static int logs = 0;
        if (!c.shown && LogMore(logs, 20)) NLOG("your finger behind the slide of a friend's gun: it goes %.0f mm back here too (120)", full * 1000);
        c.shown = c.reach > 0;
    }
    return c.back;
}

static bool SlideReach(NetItem& gun, Vec3 hand, PartSpot& s) {
    if (!RK.ok) return false;
    if (RackOne()) {  // your other hand has it, or theirs
        for (auto& r : g_myRack) if (r.gun == gun.id) return false;
        if (OwnerRacking(gun)) return false;
    }
    float best = 1e9f;
    void* all = HandlesOf(gun);
    for (int i = 0; i < 4; i++) {
        Il2CppObject* h = HandleAt(all, i);
        if (!h || !BoltOfHandle(h)) continue;
        for (int k = 0; k < 8; k++) {
            Il2CppObject *gp = HandlePoint(h, k), *t = gp ? CallObj0(H.mCompTransform, gp) : nullptr;
            if (!UAlive(t) || ReachSkips(gp) || !GoActive(CallObj0(H.mCompGameObject, gp))) continue;
            Vec3 p = GetPos(t);
            float d = Dist2(p, hand);
            if (d < best) best = d, s.part = s.gp = gp, s.at = t, s.where = p, s.which = (uint32_t)(i | k << 4);
        }
    }
    return best < 1e8f;
}
static float BoltBlocked(NetItem& gun, Il2CppObject* firearm, float from, float end);  // partstate.inc
static void SlideHeld(NetItem& gun, PartHold& p, int hand, double now) {
    MyRack& r = g_myRack[hand];
    if (OwnerRacking(gun)) {
        NLOG("your friend's own hand is on the slide, pump or handle of their %s: yours lets go (120)", NN(gun));
        return PartnerLetGo(hand);
    }
    if (!p.user) {  // the first frame
        FreeHandle(r.handle);
        r = MyRack();
        Il2CppObject* h = HandleOf(gun, p.which & 15);
        if (!h) return PartnerLetGo(hand);
        p.user = 1, r.gun = gun.id, r.handle = il2cpp_gchandle_new(h, false), r.hold = ++g_holdNo;
    }
    Il2CppObject *h = il2cpp_gchandle_get_target(r.handle), *b = UAlive(h) ? BoltOfHandle(h) : nullptr, *at = p.at ? il2cpp_gchandle_get_target(p.at) : nullptr;
    Vec3 to, from;
    if (!b || !UAlive(at) || !PartnerPull(p, hand, &to, &from) || !(FloatAt(b, RK.bLen) > 0.001f)) return PartnerLetGo(hand);
    if (g_myRack[!hand].gun == gun.id && PartnerHolding(!hand)) return PartnerLetGo(hand);  // one hand at a time
    Il2CppObject* ref = RefAt(h, RK.hRef);
    if (!UAlive(ref)) ref = CallObj0(H.mCompTransform, RefAt(h, RK.hGun));
    Vec3 in = InPose(KickOn() ? LeverRef(gun, ref) : ReadPose(ref), to);  // what the gun jerks by isn't your hand's pull
    const float end = HandleEnd(h, b);
    if (p.user == 1) {
        p.user = 2, r.spot = in;
        RackView v = ViewOf(h, b);
        r.known = v.tr && AnimPos(v.anim, v.dir, FloatAt(b, RK.bLen), LocalPos(v.tr), &r.base);
        r.base = r.known ? fminf(fmaxf(r.base, 0.f), 1.f) : 0.f;
        r.back = r.base > 0.5f * end;  // it's locked back: laying a hand on it isn't racking it
        r.feel = RackCfg(h, b, (int)(p.which >> 4), r.cfg), r.mv.pos = r.base, r.stepped = now;
        void* arr = v.tr ? PartsOf(gun) : nullptr;
        for (uint32_t i = 1; arr && i < gun.partCount; i++) if ((Il2CppObject*)ArrayAt(arr, i) == v.tr) r.partAt = (int)i;
    }
    float scale = FloatAt(h, RK.hScale);  // as CyclicBoltHandle.BoltTargetPos works it out from the hand
    float pull = r.base + VDot(VAdd(in, r.spot, -1.f), *(Vec3*)((char*)h + RK.hDir)) * (scale > 0 ? scale : 1.f) / FloatAt(b, RK.bLen);
    const float theirs = TheirPull(gun, r, h, b, now);
    if (r.feel && SaneF(pull)) {  // it runs after the hand, held back by its springs; the hand may go on past the end
        if (r.stuck) r.mv.pos = theirs, r.mv.vel = 0;
        SlideHits hits;
        SlideStep(r.mv, pull, (float)(now - r.stepped), r.cfg, &hits);
        KickSlide(r, hand, gun, h, b, hits);
        r.stepped = now, r.ahead = fmaxf(r.ahead, (pull - r.mv.pos) * r.cfg.len);
        pull = r.cfg.pullsOnly && pull < r.mv.pos ? pull : r.mv.pos;  // a charging handle comes back with the hand, the bolt by itself
    }
    r.pull = !SaneF(pull) || pull < 0 ? 0 : pull > end ? end : pull;
    if (const float most = BoltBlocked(gun, RefAt(h, RK.hGun), fmaxf(r.base, theirs), end); r.pull > most) r.pull = most, r.mv.pos = fminf(r.mv.pos, most), r.mv.vel = fminf(r.mv.vel, 0.f);
    r.pull = fmaxf(r.pull, fminf(PressCheckStep(h, b, (int)(p.which >> 4), hand, r.pull, now, false), end));  // looking into the chamber
    r.most = fmaxf(r.most, r.pull), r.theirMost = fmaxf(r.theirMost, theirs);
    bool reached = !r.back && r.pull > 0.95f * end;
    if (reached) {
        r.back = true;
        if (r.times < 255) r.times++;
        Ev e = {};
        e.type = EV_RACK, e.a = gun.id, e.b = r.hold << 8 | r.times, e.pad[0] = (uint8_t)(p.which & 15);
        memcpy(&e.f[0], &gun.epoch, 4);
        if (!p.puppet) PushEvent(e);  // puppet.inc: the game there does it
        NLOG("you pulled the slide of your friend's %s all the way back (120)", NN(gun));
    } else if (r.pull < 0.5f * end) r.back = false;
    if (r.known && (r.pull - theirs > 0.5f || (r.pull > 0.15f && theirs < 0.04f && PieceOn("STUCKSOON_OFF")) || (r.feel && !r.cfg.pullsOnly && theirs - r.pull > 0.5f))) {
        if (!r.slowSince) r.slowSince = now;
        if (!r.stuck && now - r.slowSince > 0.45) {
            r.stuck = true;
            NLOG("the slide of your friend's %s doesn't come along in their game (120)", NN(gun));
        }
    } else r.slowSince = 0, r.stuck = false;
    ShowRack(h, b, r.stuck ? theirs : r.pull, false);
    if (!r.stuck) SlideClicks(gun, b, r.heard, r.pull);
    RackRounds(hand, gun, h, b, r.pull, r.stuck, now, theirs);
    if (now - r.sentAt < 1.0 / 30 && !reached) return;
    r.sentAt = now;
    HandEntry s = {};
    s.id = gun.id, s.epoch = gun.epoch, s.kind = PK_SLIDE, s.which = (uint8_t)p.which;
    s.a[0] = r.pull * 0.999f + 2.f * r.times, s.a[1] = (float)r.hold, s.a[2] = (float)++r.seq;
    PartHand(s, at, hand);
    r.last = s;
    SendPart(s);
}
// Off it, theirs is what counts
static bool SlideLeftOn() {
    static const bool off = TEST_SWITCH("SLIDELEFT_OFF");
    return !off;
}
static void SlideLeftEnd(MyRack& r) { FreeHandle(r.handle), r.handle = 0, r.leftGun = 0, r.fades = -1; }
static void SlideLeft(MyRack& r, int hand, double now) {  // a frame
    NetItem* n = NetById(r.leftGun);
    Il2CppObject *h = r.handle ? il2cpp_gchandle_get_target(r.handle) : nullptr, *b = UAlive(h) ? BoltOfHandle(h) : nullptr;
    if (!n || n->mine || !b || OwnerRacking(*n)) return SlideLeftEnd(r);
    const float dt = (float)fmin(fmax(now - r.stepped, 0.0), 0.03), theirs = TheirPull(*n, r, h, b, now);
    r.stepped = now, r.theirMost = fmaxf(r.theirMost, theirs);
    if (r.runs && now - r.left < 0.25) {  // by the gun's own springs: RACKKICK_OFF as below
        SlideHits hits;
        r.mv.pos = r.pull;
        SlideFree(r.mv, dt, r.cfg, &hits);
        r.pull = r.mv.pos;
        KickSlide(r, hand, *n, h, b, hits);
    } else {
        r.mv.vel -= 100.f / fmaxf(FloatAt(b, RK.bLen), 0.01f) * dt;  // a pistol's spring: 30 N at 300 g
        r.pull = fmaxf(0.f, r.pull + r.mv.vel * dt);
    }
    RackView v = ViewOf(h, b);
    float is = theirs;
    if (v.tr) AnimPos(v.anim, v.dir, FloatAt(b, RK.bLen), LocalPos(v.tr), &is);  // as ApplyParts has just put it: a moment behind the word
    // on its way there theirs passes yours going forward: only once yours rests in front, and theirs came back from behind
    const bool came = r.theirMost > 0.6f * r.most && r.pull <= 0 && theirs < 0.02f && is < 0.02f;
    if (r.fades < 0 && (came || now - r.left > 0.5)) {
        r.fades = now;
        static int logs = 0;
        if (LogMore(logs, 20)) NLOG("the slide of your friend's %s, let go: theirs came after %.0f ms, %.2f from yours (120)", NN(*n), (now - r.left) * 1000, fabsf(theirs - r.pull));
    }
    float shown = r.pull;
    if (r.fades >= 0) {
        const float f = (float)((now - r.fades) / 0.08);
        if (f >= 1) return SlideLeftEnd(r);
        shown += (is - shown) * f;
    }
    ShowRack(h, b, fminf(fmaxf(shown, 0.f), 1.f), true);
    if (r.fades < 0) SlideClicks(*n, b, r.heard, r.pull);
    if (r.fades < 0) RackRounds(hand, *n, h, b, fminf(r.pull, 1.f), false, now, theirs);
}
static void SlideLetGo(NetItem* gun, PartHold& p, int hand, int, double now) {
    MyRack& r = g_myRack[hand];
    Il2CppObject *h = r.handle ? il2cpp_gchandle_get_target(r.handle) : nullptr, *b = UAlive(h) ? BoltOfHandle(h) : nullptr;
    const bool leads = SlideLeftOn() && gun && !gun->mine && b && r.known && r.partAt > 0 && !r.stuck && r.most > 0.1f && !OwnerRacking(*gun);
    if (b) PressCheckStep(h, b, (int)(p.which >> 4), hand, 0, now, true);  // your finger is off it
    g_pressCheck[hand] = PressCheck();
    if (gun && !gun->mine && b) ShowRack(h, b, leads ? r.pull : TheirPull(*gun, r, h, b, now), true);  // this picture too
    if (r.seq) r.ends = 3;
    if (r.feel && r.times) NLOG("the slide pulled back at your hand: the hand was %.0f mm ahead of it at most; it weighs %.0f g (120)", r.ahead * 1000, r.cfg.kg * 1000);
    r.runs = r.feel && KickOn() && SlideRuns(r.cfg);
    r.feel = false;
    if (leads) return void((r.leftGun = r.gun, r.gun = 0, r.left = r.stepped = now, r.mv.vel = 0, r.fades = -1));
    FreeHandle(r.handle);
    r.handle = 0, r.gun = 0;
}
static const int kSlidePart = PartnerAddPart({PH_SLIDE, "slide", "RACK_OFF", SlideReach, nullptr, SlideHeld, SlideLetGo, 0.12f, TEST_SWITCH("RACKSPRING_OFF") ? 0.25f : 0.8f});  // the hand goes ahead of it; the game never lets go for that

static void RackFrame(double now) {  // from ActionsFrame, before PartnerFrame; ResolveRack beside ResolveActions
    static uint32_t level = 0, peer = 0;
    if (level != g_netLevel || peer != GroupSession()) {  // their holds are numbered anew when their game starts again
        for (auto& i : g_racked) ForgetRacked(i.second);
        g_racked.clear();
        for (auto& i : g_ownHandles) ForgetHandles(i.second);
        g_ownHandles.clear(), g_ownSaid.clear(), g_theirRack.clear();
        g_palm[0] = g_palm[1] = Palm();
        for (auto& r : g_myRack) if (r.leftGun) SlideLeftEnd(r);
        g_shutAsked = g_shutGun = 0, g_shutYes = 0;  // items are numbered anew: that number is another gun now
        level = g_netLevel, peer = GroupSession();
    }
    for (auto& i : g_actItems) if (i.second.want.locked) i.second.pushUntil = -1e9;  // it is shut: opened again, it's seen open at once
    BarrelPalms(now);
    BarrelItems(now);
    TellOwnHands(now);
    for (auto i = g_ownHandles.begin(); i != g_ownHandles.end();) {  // not looked at for a while: put down
        if (now - i->second.at > 5.0) ForgetHandles(i->second), i = g_ownHandles.erase(i);
        else ++i;
    }
    for (int h = 0; h < 2; h++) if (g_myRack[h].leftGun) SlideLeft(g_myRack[h], h, now);
    for (auto& r : g_myRack) {
        if (r.ends <= 0 || now - r.sentAt < 1.0 / 30) continue;
        r.ends--, r.sentAt = now;
        r.last.flags = PF_END, r.last.a[2] = (float)++r.seq;
        SendPart(r.last);
    }
    for (auto& i : g_racked) {  // nobody's hand on it any more: the numbers are kept, the gun isn't
        Racked& r = i.second;
        NetItem* n = r.gun ? NetById(i.first) : nullptr;
        if (r.gun && (!n || !n->mine || (!r.due && now - r.said.at > 1.0) || !UAlive(il2cpp_gchandle_get_target(r.gun)))) ForgetRacked(r), r.due = 0;
    }
}
