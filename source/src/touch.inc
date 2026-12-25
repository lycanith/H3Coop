// ==== your hands on your friend ====
// The friend's body is solid for your own hands, whether PvP is on or not
struct TouchHold {
    bool on = false;
    int part = 0, who = 1;       // whom it holds on to
    Pose rel = {};
    Pin rb;
    int was = 0;                 // the hand body's own constraints
    bool grip = true;            // the button as last seen (true: a closed hand has to open first)
    double at = -1e9;
    float off = 0, sum = 0, real = 0;  // m, for the log: how far the game had drawn the hand away between two pictures; how far your real one went
    int n = 0;
    Vec3 last = {};
};
static TouchHold g_touch[2];
static struct {
    bool tried = false, ok = false;
    const MethodInfo *mFreeze = nullptr, *mGet = nullptr, *mWant = nullptr;
    PvWeapon still[2];           // what your hands hold, without PvP: stopped by their body
} TCH;
static const float kTouchReach = 0.07f, kTouchFar = 0.35f;  // m from the skin; how far your real hand may be from where it holds on
static const int kFreezeAll = 126;                          // RigidbodyConstraints.FreezeAll

static bool TouchOn() {
    static const bool off = TEST_SWITCH("TOUCHBODY_OFF");
    return !off && PV.touch && PV.ok && PV.layer && PeerLive() && g_cfg.mode != Config::OFF;
}
static bool TouchHolding(int h) { return g_touch[h].on; }
static Il2CppObject* TouchPart(int part) {
    return part <= kPvHead ? g_dog.skelBones[part] : part == kPvLeft ? g_dog.left : g_dog.right;
}
static void TouchResolve() {
    TCH.tried = true;
    if (H.Rigidbody) TCH.mFreeze = FindMethod(H.Rigidbody, "set_constraints", 1), TCH.mGet = FindMethod(H.Rigidbody, "get_constraints", 0);
    if (Il2CppClass* C = FindClass("Footlong", "HandCollider")) TCH.mWant = FindMethod(C, "get_globalTargetPosition", 0);
    TCH.ok = TCH.mFreeze && TCH.mGet && TCH.mWant && NU.offHandCol && NU.offHandBody && PT.mGrip;
    LOG("your hands stop at your friend's body: %s; hold on to it: %s", HB.meets ? "available" : "missing", TCH.ok ? "available" : "missing");
}
static void TouchTell(int part, bool on) {
    Wr w;
    w.u8(kNmPvp), w.u8(PVK_TOUCH), w.u8((uint8_t)part), w.u8(on);
    To to(g_who);
    MsgSend(w.s);
}
static void OnTouched(Rd& r) {
    const int part = r.u8();
    const bool on = r.u8() == 1;
    static double felt = -1e9;
    if (r.bad || part >= kPvParts || !PV.touch) return;
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("your friend %s your %s", on ? "holds on to" : "let go of", part == kPvHead ? "head" : part < kPvHead ? "body" : "hand");
    if (!on || NowSec() - felt < 0.2 || !PV.mBuzz || !UAlive(g_netPlayer)) return;
    felt = NowSec();
    float strong = 0.35f, secs = 0.08f;
    void* a[2] = {&strong, &secs};
    for (int h = 0; h < 2; h++)
        if (part <= kPvHead || part == kPvLeft + h)
            if (Il2CppObject* ih = HandOf(g_netPlayer, h); UAlive(ih)) SafeCall(PV.mBuzz, ih, a, "feeling your friend's hand");
}
static void TouchEnd(int h, const char* why) {
    TouchHold& t = g_touch[h];
    if (!t.on) return;
    Who who(t.who);
    t.on = false;
    void* a[1] = {&t.was};
    if (UAlive(t.rb)) SafeCall(TCH.mFreeze, t.rb, a, "letting your hand go");
    t.rb = nullptr;
    if (PeerLive()) TouchTell(t.part, false);
    static int logs = 0;
    if (LogMore(logs, 40)) LOG("your hand is off your friend: %s, after %.1f s; between pictures the game moved it %.1f mm on average, %.1f at most; your real hand was up to %.0f cm away (133)", why, NowSec() - t.at, t.n ? t.sum / t.n * 1000 : 0.f, t.off * 1000, t.real * 100);
}
static int TouchNear(Vec3 p, float* nearest) {  // which part of them is within reach of this place, or -1
    const float s = g_dog.scale > 0.01f ? g_dog.scale : 1.f;
    int best = -1;
    float d = kTouchReach;
    for (int i = 0; i < kPvParts; i++) {
        Il2CppObject* tr = TouchPart(i);
        if (!Alive(tr)) continue;
        const float far = i <= kPvHead ? sqrtf(Len2(Minus(p, PvpAxis(i, p)))) - kPwSkin * s : sqrtf(Len2(Minus(p, GetPos(tr)))) - 0.03f;
        if (far < d) d = far, best = i;
        *nearest = fminf(*nearest, far);
    }
    return best;
}
static void TouchHand(int h, double now, bool seen) {
    TouchHold& t = g_touch[h];
    Who holds(t.on ? t.who : 0);
    if (t.on) seen = TouchOn() && PvpSeen();
    Il2CppObject *ih = g_netPlayer ? HandOf(g_netPlayer, h) : nullptr, *hc = UAlive(ih) ? RefAt(ih, NU.offHandCol) : nullptr, *rb = UAlive(hc) ? RefAt(hc, NU.offHandBody) : nullptr;
    Il2CppObject* tr = UAlive(rb) ? CallObj0(H.mCompTransform, rb) : nullptr;
    if (!UAlive(tr) || !seen) return TouchEnd(h, "one of you is gone"), void(t.grip = true);
    const bool grip = BoxedBool(SafeInvoke(PT.mGrip, ih, nullptr, "reading the grip")), pressed = grip && !t.grip;
    t.grip = grip;
    const bool busy = InHand(h) || (IT.offHoldInteractable && UAlive(RefAt(ih, IT.offHoldInteractable))) || PartnerHolding(h);
    if (t.on) {
        Il2CppObject* on = TouchPart(t.part);
        if (!grip) return TouchEnd(h, "opened");
        if (busy) return TouchEnd(h, "it holds something");
        if (!(t.rb == rb) || !Alive(on)) return TouchEnd(h, "gone");
        const Pose at = PoseMul(Pose{GetPos(on).x, GetPos(on).y, GetPos(on).z, GetRot(on).x, GetRot(on).y, GetRot(on).z, GetRot(on).w}, t.rel);
        const Vec3 want = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(TCH.mWant))(hc, TCH.mWant);
        if (Len2(Minus(want, {at.px, at.py, at.pz})) > kTouchFar * kTouchFar) return TouchEnd(h, "pulled away");
        const float off = t.n ? sqrtf(Len2(Minus(GetPos(tr), t.last))) : 0;
        t.off = fmaxf(t.off, off), t.sum += off, t.n++, t.real = fmaxf(t.real, sqrtf(Len2(Minus(want, {at.px, at.py, at.pz})))), t.last = {at.px, at.py, at.pz};
        SetPosRot(tr, t.last, {at.qx, at.qy, at.qz, at.qw});
        return;
    }
    if (!pressed || busy || now - t.at < 0.1) return;
    const Pose is = ReadPose(tr);
    float nearest = 1e9f;
    int part = -1, whose = 0;
    EachFriend([&] {
        float d = 1e9f;
        if (!TouchOn() || !PvpSeen()) return;
        const int p = TouchNear({is.px, is.py, is.pz}, &d);
        if (d < nearest) nearest = d, part = p, whose = g_who;
    });
    Who who(whose);
    if (part < 0) {
        static int logs = 0;
        if (nearest < 0.35f && LogMore(logs, 30)) LOG("your hand closed %.0f cm from your friend: too far to hold on (133)", nearest * 100);
        return;
    }
    Il2CppObject* on = TouchPart(part);
    Il2CppObject* had = SafeInvoke(TCH.mGet, rb, nullptr, "how your hand is held");
    if (!had) return;
    t.was = *(int*)((char*)had + 0x10);
    int all = kFreezeAll;
    void* a[1] = {&all};
    if (!SafeCall(TCH.mFreeze, rb, a, "holding on to your friend")) return;
    t.off = t.sum = t.real = 0, t.n = 0;
    t.on = true, t.part = part, t.who = g_who, t.rb = rb, t.at = now;
    t.rel = PoseRel(Pose{GetPos(on).x, GetPos(on).y, GetPos(on).z, GetRot(on).x, GetRot(on).y, GetRot(on).z, GetRot(on).w}, is);
    TouchTell(part, true);
    float strong = 0.3f, secs = 0.05f;
    void* b[2] = {&strong, &secs};
    if (PV.mBuzz) SafeCall(PV.mBuzz, ih, b, "holding on to your friend");
    static int logs = 0;
    if (LogMore(logs, 40)) LOG("your hand holds on to your friend (part %d)", part);
}
static void TouchFrame(double now, bool pvp) {
    if (!TCH.tried && HB.tried && PT.ok) TouchResolve();
    const bool on = AnyFriend([] { return TouchOn() && PvpSeen(); });
    static const bool noGrab = TEST_SWITCH("BODYGRAB_OFF");
    if (TCH.ok && !noGrab) for (int h = 0; h < 2; h++) TouchHand(h, now, on);
    for (int h = 0; h < 2; h++) {  // what you swing, without PvP
        PvWeapon& w = TCH.still[h];
        NetItem* n = on && !pvp ? InHand(h) : nullptr;
        if (w.id && (!n || n->id != w.id)) {
            if (NetItem* o = NetById(w.id); o && UAlive(o->key)) PvpMeet(w, *o, false, now);
            w = PvWeapon();
        }
        if (!n || w.id) continue;
        w.id = n->id;
        void* arr = PV.meleeType && UAlive(n->key) ? GetComponentsDeep(KeyGo(n->key), PV.meleeType) : nullptr;
        if (arr && il2cpp_array_length(arr)) PvpMeet(w, *n, true, now);
    }
}
