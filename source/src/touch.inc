// ==== your hands on your friend ====
// The friend's body is solid for your own hands, whether PvP is on or not
struct TouchHold {
    bool on = false;
    int part = 0, who = 1;       // whom it holds on to
    Pose rel = {};
    Pin rb;
    int was = 0;                 // the hand body's own constraints
    bool step = false;           // led step by step
    bool grip = true;            // the button as last seen (true: a closed hand has to open first)
    double at = -1e9, closed = -1e9;  // closed: since when the hand is closed
    float off = 0, sum = 0, real = 0;  // m, for the log: how far the game had drawn the hand away between two pictures; how far your real one went
    int n = 0;
    Vec3 last = {};
};
static TouchHold g_touch[2];
static struct {
    bool tried = false, ok = false;
    const MethodInfo *mFreeze = nullptr, *mGet = nullptr, *mWant = nullptr;
    size_t offBack = 0, offWait = 0;  // HandCollider.teleportBackDistance, waitingForClear
    PvWeapon still[2];           // what your hands hold, without PvP: stopped by their body
} TCH;
static const float kTouchReach = 0.13f, kTouchFar = 0.35f, kTouchMore = 0.24f, kTouchLong = 0.8f, kTouchRest = 0.04f;  // m from the skin, the palm's middle; how far your real hand may be from where it holds on; where it then rests
// "you still can't grab the other sosig". 30 grips in half an hour were 14 to 32 cm beside them
static bool TouchMore() { static const bool off = TEST_SWITCH("TOUCHMORE_OFF"); return !off; }
// The hand was led, and still drawn up to 75 cm from its place, where the controller was
static bool TouchLed() { return PieceOn("GRABLED_OFF"); }
// 0.70: 30 cm was a guess on top of guesses
static bool TouchNearby() { return PieceOn("GRABNEAR_OFF"); }
static Vec3 TouchFrom(Il2CppObject* ih, Vec3 hand) {
    Il2CppObject* hp = TouchNearby() && PT.offHover && UAlive(ih) ? RefAt(ih, PT.offHover) : nullptr;
    return UAlive(hp) ? GetPos(hp) : hand;
}
static float TouchReach() { return TouchNearby() ? 0.08f : !TouchMore() ? kTouchReach : TouchLed() ? 0.3f : kTouchMore; }
static const float kTouchPull = 10.f, kTouchStrong = 35.f;                       // m/s2: 200 N at a part of 20 kg
static void (*orig_HandFixed)(Il2CppObject*, const MethodInfo*) = nullptr;
static const int kFreezeAll = 126;                          // RigidbodyConstraints.FreezeAll

static bool TouchOn() {
    static const bool off = TEST_SWITCH("TOUCHBODY_OFF");
    return !off && PV.touch && PV.ok && PV.layer && PeerLive() && g_cfg.mode != Config::OFF;
}
static bool TouchHolding(int h) { return g_touch[h].on; }
static Il2CppObject* TouchPart(int part) {
    return part <= kPvHead ? g_dog.skelBones[part] : part == kPvLeft ? g_dog.left : g_dog.right;
}
// In every step, after the game has pulled the hand after the controller: p, q, where it was before that
static void TouchStep(TouchHold& t, Il2CppObject* hc, Vec3 p, Quat q, float step) {
    Who who(t.who);
    Il2CppObject *rb = t.rb, *bone = t.part <= kPvHead && PF.real ? FleshBone(t.part) : nullptr, *on = TouchPart(t.part);
    if (!UAlive(rb) || !Alive(on) || !(step > 0)) return;
    Pose at = ReadPose(on);
    Vec3 v = {};
    if (UAlive(bone)) {
        const Vec3 c = RbVec(H.mRbGetPos, bone);
        const Quat r = ((Quat(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mRbGetRot))(bone, H.mRbGetRot);
        at = {c.x, c.y, c.z, r.x, r.y, r.z, r.w}, v = RbVec(H.mRbGetLin, bone);
    }
    const Pose want = PoseMul(at, t.rel);
    const Vec3 w = {want.px, want.py, want.pz};
    if (Len2(Minus(RbVec(H.mRbGetPos, rb), p)) > 1e-6f) {  // the game put it at the controller
        // 0.66: ...and there's a third case besides the two of GRABLED_OFF: nothing of its mask within 20 cm (HandMask)
        if (Il2CppObject* tr = PieceOn("GRABPUT_OFF") ? CallObj0(H.mCompTransform, rb) : nullptr; UAlive(tr)) SetPosRot(tr, p, q);
        ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbSetPos))(rb, p, H.mRbSetPos), ((void (*)(Il2CppObject*, Quat, const MethodInfo*))MethodPtr(H.mRbSetRot))(rb, q, H.mRbSetRot);
    }
    const Vec3 far = Minus(VAdd(w, v, step), p), turn = HrTurn({p.x, p.y, p.z, q.x, q.y, q.z, q.w}, want);
    RbSetVec(H.mRbLinVel, rb, HrMost({far.x / step, far.y / step, far.z / step}, 12.f));
    RbSetVec(H.mRbAngVel, rb, HrMost({turn.x / step, turn.y / step, turn.z / step}, 25.f));
    if (!UAlive(bone) || t.part >= kPvHead) return;  // the head goes where the friend's own is
    const Vec3 pull = Minus(((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(TCH.mWant))(hc, TCH.mWant), w);
    // : their body stands on their own feet
    float most = TouchMore() ? kTouchStrong : kTouchPull;
    if (PieceOn("BODYFIRM_OFF")) {
        const float off = sqrtf(Len2(g_dogOff[t.part]));
        most = 16.f * fmaxf(0.f, 1.f - off / 0.12f);
    }
    RbSetVec(H.mRbLinVel, bone, VAdd(v, HrMost({pull.x * 100.f, pull.y * 100.f, pull.z * 100.f}, most), step));
}
static int g_palmLate = 0;  // steps in which the palm would have pushed what the hand is on
static void PalmThrough(Il2CppObject* self) {  // PupPalms, puppet.inc; and a hand that holds on to a friend doesn't push them either
    static const bool off = TEST_SWITCH("PALMSTEP_OFF");
    for (int k = 0; k < 2 && !off && HB.offWrist && UAlive(g_netPlayer); k++) {
        if (HandOf(g_netPlayer, k) != self || !(PupPalmOff(k) || (g_touch[k].on && g_touch[k].step))) continue;
        Il2CppObject* hc = RefAt(self, NU.offHandCol);
        bool* through = UAlive(hc) ? (bool*)((char*)hc + HB.offWrist) : nullptr;
        if (!through || *through) return;
        *through = true;
        static int logs = 0;
        if (++g_palmLate % 90 == 1 && LogMore(logs, 20)) LOG("your palm would have pushed what your hand is on: let through, %d steps so far (120)", g_palmLate);
    }
}
static void hk_HandFixed(Il2CppObject* self, const MethodInfo* mi) {
    int h = -1;
    Vec3 p = {};
    Quat q = {};
    for (int k = 0; k < 2; k++) if (g_touch[k].on && g_touch[k].step && UAlive(g_touch[k].rb) && UAlive(g_netPlayer) && HandOf(g_netPlayer, k) == self) h = k;
    PalmThrough(self);
    if (h >= 0) p = RbVec(H.mRbGetPos, g_touch[h].rb), q = ((Quat(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mRbGetRot))(g_touch[h].rb, H.mRbGetRot);
    char* led = h >= 0 && TouchLed() && TCH.offBack && TCH.offWait ? (char*)RefAt(self, NU.offHandCol) : nullptr;
    float back = 0;
    bool waits = false;
    if (led) {
        back = *(float*)(led + TCH.offBack), waits = *(bool*)(led + TCH.offWait);
        *(float*)(led + TCH.offBack) = 1000, *(bool*)(led + TCH.offWait) = false;
    }
    if (orig_HandFixed) orig_HandFixed(self, mi);
    if (led) *(float*)(led + TCH.offBack) = back, *(bool*)(led + TCH.offWait) |= waits;
    for (int k = 0; k < 2; k++) if (g_handPass[k].id && UAlive(g_netPlayer) && HandOf(g_netPlayer, k) == self) HandPassStep(k);
    if (h < 0) return;
    Il2CppObject* hc = RefAt(self, NU.offHandCol);
    if (UAlive(hc)) TouchStep(g_touch[h], hc, p, q, CallF(g_time.mFixed));
}
static bool TouchStepped() {
    static const bool off = TEST_SWITCH("HANDSTEP_OFF");
    return !off && orig_HandFixed;
}
static void TouchResolve() {
    TCH.tried = true;
    if (H.Rigidbody) TCH.mFreeze = FindMethod(H.Rigidbody, "set_constraints", 1), TCH.mGet = FindMethod(H.Rigidbody, "get_constraints", 0);
    if (Il2CppClass* C = FindClass("Footlong", "HandCollider")) TCH.mWant = FindMethod(C, "get_globalTargetPosition", 0), TCH.offBack = FieldOff(C, "teleportBackDistance"), TCH.offWait = FieldOff(C, "waitingForClear");
    if (Il2CppClass* C = FindClass("Footlong", "InteractionHand")) {
        const MethodInfo* m = FindMethod(C, "FixedUpdate", 0);
        if (m && MethodPtr(m) && g_time.mFixed && MethodPtr(g_time.mFixed) && H.mRbGetPos && H.mRbGetRot && H.mRbSetPos && H.mRbSetRot && H.mRbGetLin && H.mRbLinVel && H.mRbAngVel && TCH.mWant && NU.offHandCol)
            SwapMethodPtr(m, (void*)hk_HandFixed, (void**)&orig_HandFixed);
    }
    TCH.ok = TCH.mFreeze && TCH.mGet && TCH.mWant && NU.offHandCol && NU.offHandBody && PT.mGrip;
    LOG("your hands stop at your friend's body: %s; hold on to it: %s", HB.meets ? "available" : "missing", !TCH.ok ? "missing" : TouchStepped() ? "available, step by step" : "available");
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
    if (UAlive(t.rb) && !t.step) SafeCall(TCH.mFreeze, t.rb, a, "letting your hand go");
    SosigGripEnd(h, g_netPlayer ? HandOf(g_netPlayer, h) : nullptr);
    t.rb = nullptr;
    if (PeerLive()) TouchTell(t.part, false);
    static int logs = 0;
    if (LogMore(logs, 40)) LOG("your hand is off your friend: %s, after %.1f s; it was drawn %.1f mm beside its place on average, %.1f at most; your real hand was up to %.0f cm away (133)", why, NowSec() - t.at, t.n ? t.sum / t.n * 1000 : 0.f, t.off * 1000, t.real * 100);
}
// THEIRHAND_OFF: hand in hand, as before
static bool TheirHandFree() { return PieceOn("THEIRHAND_OFF"); }
static int TouchNear(Vec3 p, float* nearest) {  // which part of them is within reach of this place, or -1
    const float s = g_dog.scale > 0.01f ? g_dog.scale : 1.f;
    int best = -1;
    float d = TouchReach();
    for (int i = 0; i < kPvParts; i++) {
        Il2CppObject* tr = TouchPart(i);
        if (!Alive(tr)) continue;
        const float far = i <= kPvHead ? sqrtf(Len2(Minus(p, PvpAxis(i, p)))) - kPwSkin * s : sqrtf(Len2(Minus(p, GetPos(tr)))) - 0.03f;
        if (i > kPvHead && TheirHandFree()) {
            if (far < (TouchNearby() ? 0.05f : 0.1f) && far < d) return -1;
            continue;
        }
        if (far < d) d = far, best = i;
        *nearest = fminf(*nearest, far);
    }
    return best;
}
// A Sosig is taken hold of with the grip or the trigger ( InteractionHand.Update asks for both); a friend only with the grip
static bool TouchClosed(Il2CppObject* ih) {
    if (BoxedBool(SafeInvoke(PT.mGrip, ih, nullptr, "reading the grip"))) return true;
    return PT.mTrigger && PieceOn("TOUCHTRIG_OFF") && BoxedBool(SafeInvoke(PT.mTrigger, ih, nullptr, "reading the trigger"));
}
// Held before their chest, a gun is nearer to your hand than they are
static bool (*g_testTouchesGun)(Vec3) = nullptr;
static bool TouchesTheirGun(Vec3 at) {
    if (g_testTouchesGun) return g_testTouchesGun(at);
    bool yes = false;
    for (auto& n : g_net) if (!yes && GunInTheirHand(n) && Dist2(GetPos(KeyTransform(n.key)), at) < 1.f) yes = HandTouches(BodiesOf(n.key), at);
    return yes;
}
static void TouchHand(int h, double now, bool seen) {
    TouchHold& t = g_touch[h];
    Who holds(t.on ? t.who : 0);
    if (t.on) seen = TouchOn() && PvpSeen();
    Il2CppObject *ih = g_netPlayer ? HandOf(g_netPlayer, h) : nullptr, *hc = UAlive(ih) ? RefAt(ih, NU.offHandCol) : nullptr, *rb = UAlive(hc) ? RefAt(hc, NU.offHandBody) : nullptr;
    Il2CppObject* tr = UAlive(rb) ? CallObj0(H.mCompTransform, rb) : nullptr;
    if (!UAlive(tr) || !seen) return TouchEnd(h, "one of you is gone"), void(t.grip = true);
    const bool grip = TouchClosed(ih), fresh = grip && !t.grip;
    t.grip = grip;
    if (fresh) t.closed = now;
    const bool pressed = fresh || (TouchMore() && grip && now - t.closed < 0.4);
    const bool busy = InHand(h) || (IT.offHoldInteractable && UAlive(RefAt(ih, IT.offHoldInteractable))) || PartnerHolding(h);
    if (t.on) {
        Il2CppObject* on = TouchPart(t.part);
        if (!grip) return TouchEnd(h, "opened");
        if (busy) return TouchEnd(h, "it holds something");
        if (!(t.rb == rb) || !Alive(on)) return TouchEnd(h, "gone");
        const Pose at = PoseMul(Pose{GetPos(on).x, GetPos(on).y, GetPos(on).z, GetRot(on).x, GetRot(on).y, GetRot(on).z, GetRot(on).w}, t.rel);
        const Vec3 want = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(TCH.mWant))(hc, TCH.mWant);
        if (Len2(Minus(want, {at.px, at.py, at.pz})) > (TouchMore() ? kTouchLong * kTouchLong : kTouchFar * kTouchFar)) return TouchEnd(h, "pulled away");
        SosigGripHold(h, ih, on);
        if (t.step) t.last = {at.px, at.py, at.pz};  // how far the hand is from its place, as drawn
        const float off = t.n ? sqrtf(Len2(Minus(GetPos(tr), t.last))) : 0;
        t.off = fmaxf(t.off, off), t.sum += off, t.n++, t.real = fmaxf(t.real, sqrtf(Len2(Minus(want, {at.px, at.py, at.pz})))), t.last = {at.px, at.py, at.pz};
        if (!t.step) SetPosRot(tr, t.last, {at.qx, at.qy, at.qz, at.qw});
        return;
    }
    if (!pressed || busy || now - t.at < 0.1) return;
    Pose is = ReadPose(tr);
    float nearest = 1e9f;
    int part = -1, whose = 0;
    EachFriend([&] {
        float d = 1e9f;
        if (!TouchOn() || !PvpSeen()) return;
        const int p = TouchNear(TouchFrom(ih, {is.px, is.py, is.pz}), &d);
        if (d < nearest) nearest = d, part = p, whose = g_who;
    });
    Who who(whose);
    if (part < 0) {
        static int logs = 0;
        if (fresh && nearest < 0.35f && LogMore(logs, 30)) LOG("your hand closed %.0f cm from your friend: too far to hold on (133)", nearest * 100);
        return;
    }
    if (nearest > kTouchReach && now - t.closed < 0.05) return;  // on a gun's grip instead?
    if (nearest > 0.02f && PieceOn("GUNFIRST_OFF") && TouchesTheirGun({is.px, is.py, is.pz})) return;
    Il2CppObject* on = TouchPart(part);
    Il2CppObject* had = SafeInvoke(TCH.mGet, rb, nullptr, "how your hand is held");
    if (!had) return;
    t.was = *(int*)((char*)had + 0x10), t.step = TouchStepped();
    if (TouchNearby()) nearest = part <= kPvHead ? sqrtf(Len2(Minus({is.px, is.py, is.pz}, PvpAxis(part, {is.px, is.py, is.pz})))) - kPwSkin * (g_dog.scale > 0.01f ? g_dog.scale : 1.f) : nearest;  // from here on: from the palm
    if (t.step && part <= kPvHead && nearest > kTouchRest) {  // closed in the air beside them: onto them
        const Vec3 p = {is.px, is.py, is.pz}, in = VAdd(p, VNorm(Minus(PvpAxis(part, p), p)), nearest - kTouchRest);
        is.px = in.x, is.py = in.y, is.pz = in.z;
    }
    int all = kFreezeAll;
    void* a[1] = {&all};
    if (!t.step && !SafeCall(TCH.mFreeze, rb, a, "holding on to your friend")) return;
    t.off = t.sum = t.real = 0, t.n = 0;
    t.on = true, t.part = part, t.who = g_who, t.rb = rb, t.at = now;
    t.rel = PoseRel(Pose{GetPos(on).x, GetPos(on).y, GetPos(on).z, GetRot(on).x, GetRot(on).y, GetRot(on).z, GetRot(on).w}, is);
    const bool posed = SosigGripHold(h, ih, on);
    TouchTell(part, true);
    float strong = 0.3f, secs = 0.05f;
    void* b[2] = {&strong, &secs};
    if (PV.mBuzz) SafeCall(PV.mBuzz, ih, b, "holding on to your friend");
    static int logs = 0;
    if (LogMore(logs, 40)) LOG("your hand holds on to your friend (part %d%s)", part, posed ? ", as on a Sosig" : "");
}
static void TouchFrame(double now, bool pvp) {
    if (!TCH.tried && HB.tried && PT.ok) TouchResolve();
    const bool on = AnyFriend([] { return TouchOn() && PvpSeen(); });
    static const bool noGrab = TEST_SWITCH("BODYGRAB_OFF");
    if (TCH.ok && !noGrab && on) SosigGripFind(now);
    if (TCH.ok && !noGrab) for (int h = 0; h < 2; h++) TouchHand(h, now, on);
    for (int h = 0; h < 2; h++) {  // what you swing, without PvP
        PvWeapon& w = TCH.still[h];
        NetItem* n = on && !pvp && !AnyFriend([] { return PF.real; }) ? InHand(h) : nullptr;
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
