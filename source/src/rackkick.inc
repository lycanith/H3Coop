// ==== the shove of a racked slide, seen at once ====
// Here: what the copy says of its bolt, and the friend's gun moved in every step of the physics; their hands are drawn on it

static struct {
    bool tried = false, ok = false;
    size_t com = 0, spring = 0, lpPos = 0, lpRot = 0, stocked = 0, asleep = 0, parent = 0, axis = 0, last = 0;  // CyclicBolt; LocalPoint; Recoil
    Il2CppObject* recoilType = nullptr;
    const MethodInfo* mTensor = nullptr;
} KK;
struct GunKick { uint32_t gun = 0; RackKick k; KickGun g; };
static GunKick g_gunKick[2];
static void ResolveKick() {
    if (KK.tried) return;
    KK.tried = true;
    if (Il2CppClass* B = FindClass("Footlong.FirearmModules", "CyclicBolt")) KK.com = FieldOff(B, "boltCenterOfMass"), KK.spring = FieldOff(B, "springRecoilPoint");
    if (Il2CppClass* L = FindClass("Footlong", "LocalPoint")) KK.lpPos = FieldOff(L, "localPosition"), KK.lpRot = FieldOff(L, "localRotation");
    if (Il2CppClass* R = FindClass("Footlong", "Recoil")) KK.recoilType = TypeObj(R), KK.stocked = FieldOff(R, "_isStocked"), KK.asleep = FieldOff(R, "_recoilAsleep"), KK.parent = FieldOff(R, "_parent"), KK.axis = FieldOff(R, "_recoilAxis"), KK.last = FieldOff(R, "_lastAppliedRecoilPose");
    if (H.Rigidbody) KK.mTensor = FindMethod(H.Rigidbody, "get_inertiaTensor", 0);
    KK.ok = KK.com && KK.spring && KK.lpPos && KK.lpRot && KK.recoilType && KK.stocked && KK.asleep && KK.parent && KK.axis && KK.last;
    LOG("a friend's gun jerks at once when you rack it: %s (120)", KK.ok ? PieceOn("RACKKICK_OFF") ? "yes" : "switched off" : "something missing");
}
static bool KickOn() { return ResolveKick(), KK.ok && RK.ok && PieceOn("RACKKICK_OFF"); }
// Owner: how much of where your gun is wanted is the game's recoil, and whether it's at your shoulder
static void KickTold(HeldOut& o, HeldAt& a) {
    a.kick = a.kickTurn = {0, 0, 0}, o.stock = false;
    if (ResolveKick(), !KK.ok) return;
    Il2CppObject* r = o.recoil;
    if (!UAlive(r)) return;
    const char* c = (const char*)r;
    o.stock = *(const bool*)(c + KK.stocked);
    if (*(const bool*)(c + KK.asleep) || RefAt(r, KK.parent)) return;
    Pose did = *(const Pose*)(c + KK.last);
    const Vec3 axis = *(const Vec3*)(c + KK.axis);
    if (!SanePose(&did) || !KickOk(axis)) return;
    const Vec3 round = QRot({did.qx, did.qy, did.qz, did.qw}, axis);
    did.px += axis.x - round.x, did.py += axis.y - round.y, did.pz += axis.z - round.z;
    const Pose on = PoseRel(PoseMul(ReadPose(o.tr), o.rel), ReadPose(CallObj0(H.mCompTransform, r))), none = {0, 0, 0, 0, 0, 0, 1};
    const Pose item = PoseMul(PoseMul(on, did), PoseRel(on, none));
    a.kick = HeldPos(item), a.kickTurn = HrTurn(none, item);
    if (HrLen(a.kick) > 1.f || !KickOk(a.kickTurn)) a.kick = a.kickTurn = {0, 0, 0};
}
static void KickFind(HeldOut& o, Il2CppObject* go) {
    ResolveKick();
    o.recoil = KK.ok && UAlive(go) ? GetComponent(go, KK.recoilType) : nullptr;
}
// Before the copy is pulled by its grip: where its own middle is, and how hard it is to turn (the game reads both off the body too)
static void KickWeigh(HeldIn& k, Il2CppObject* rb) {
    ResolveKick();
    const Vec3 c = RbVec(HF.mCom, rb), t = KK.mTensor && MethodPtr(KK.mTensor) ? RbVec(KK.mTensor, rb) : Vec3{0, 0, 0};
    const float kg = RbFloat(HF.mMass, rb), most = fmaxf(t.x, fmaxf(t.y, t.z));
    k.middle = KickOk(c) && HrLen(c) < 3 ? c : Vec3{0, 0, 0};
    k.turns = kg > 0.01f && std::isfinite(most) && most > 0 ? fminf(0.5f, fmaxf(0.0005f, most / kg)) : 0.005f;
}
static KickGun KickOf(const HeldIn& k) {
    KickGun g;
    int mine = 0;
    for (int h = 0; h < 2; h++) mine += k.steers >> h & 1;
    g.own = fminf(30.f, fmaxf(0.2f, k.hadMass)), g.hands = std::min(2, (k.hands & 1) + (k.hands >> 1 & 1) + mine), g.stock = k.stock, g.turns = k.turns;
    if (g.hands < 1) g.hands = 1;
    Vec3 at = HeldPos(PoseMul(k.rel, {k.middle.x, k.middle.y, k.middle.z, 0, 0, 0, 1})), hand = {0, 0, 0};
    int n = 0;
    for (int h = 0; h < 2; h++) if (k.hands >> h & 1) hand = HrAdd(hand, HeldPos(k.hand[h])), n++;
    if (n) at = HrAdd(at, HrAdd(HrAdd({0, 0, 0}, hand, 1.f / n), at, -1.f), n * kKickHandKg / (g.own + n * kKickHandKg));  // Recoil.UpdateAxisAndRecoilProfile
    g.pivot = at;
    return g;
}
static Pose KickPoint(Il2CppObject* gun, Il2CppObject* b, size_t off, const Pose& firearm) {  // a place on the firearm, as the gun's item sees it
    Il2CppObject* p = RefAt(b, off);
    Pose l = {0, 0, 0, 0, 0, 0, 1};
    if (p) {
        const Vec3 v = *(Vec3*)((char*)p + KK.lpPos);
        const Quat q = *(Quat*)((char*)p + KK.lpRot);
        l = {v.x, v.y, v.z, q.x, q.y, q.z, q.w};
        if (!SanePose(&l)) l = {0, 0, 0, 0, 0, 0, 1};
    }
    return PoseRel(GoPose(KeyGo(gun)), PoseMul(firearm, l));
}
// A picture of the slide under your hand (or running forward after it): what it gave the gun
static void KickSlide(MyRack& r, int hand, NetItem& n, Il2CppObject* h, Il2CppObject* b, const SlideHits& s) {
    HeldIn* k = KickOn() ? HeldOf(n.id) : nullptr;
    if (!k || !k->free || r.stuck) return;
    GunKick& g = g_gunKick[hand];
    if (g.gun != n.id) g = GunKick(), g.gun = n.id;
    g.g = KickOf(*k);
    Il2CppObject* f = RefAt(h, RK.hGun);
    if (!UAlive(f)) return;
    const Pose at = ReadPose(CallObj0(H.mCompTransform, f)), bolt = KickPoint(n.key, b, KK.com, at), spring = KickPoint(n.key, b, KK.spring, at);
    const Vec3 ahead = QRot({bolt.qx, bolt.qy, bolt.qz, bolt.qw}, {0, 0, 1});
    const float by = r.cfg.kg * r.cfg.len;
    if (r.cfg.main && s.run) KickAdd(g.k, g.g, g_time.frames, HeldPos(spring), HrAdd({0, 0, 0}, ahead, by * s.run));
    if (s.hit) KickAdd(g.k, g.g, g_time.frames, HrAdd(HeldPos(bolt), ahead, -r.cfg.len * r.mv.pos), HrAdd({0, 0, 0}, ahead, by * s.hit));
}
// (HeldInStep) `want`: where their hand wants it at the end of this step; `then`: at its beginning
static void KickHeld(HeldIn& k, HeldAt& want, HeldAt& then, double at, float step) {
    for (int h = 0; h < 2; h++) {
        GunKick& g = g_gunKick[h];
        if (!g.gun || g.gun != k.id) continue;
        then.want = KickSwap(then.want, then.kick, then.kickTurn, g.k, g.g), then.is = KickSwap(then.is, then.kick, then.kickTurn, g.k, g.g);
        KickRun(g.k, g.g, at, step);
        want.want = KickSwap(want.want, want.kick, want.kickTurn, g.k, g.g);
        if (!KickOver(g.k)) continue;
        static int logs = 0;
        NetItem* n = NetById(g.gun);
        if (n && g.k.count && LogMore(logs, 40)) NLOG("your friend's %s jerked at your racking: %.1f mm and %.1f degrees at most, at once here (%.2f kg, %d hands%s) (120)",
            NN(*n), g.k.most * 1000, g.k.turned * 57.3f, g.g.own, g.g.hands, g.g.stock ? ", at the shoulder" : "");
        g = GunKick();
    }
}
