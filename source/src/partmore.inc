// ==== the cylinder of the friend's revolver, by your hand ====
// On partner.inc
// Revolver/RevolverCylinder (type 0: on a crane; 1 and up have none and stay as they are). cranePosNrm: 0 shut, 1 open

enum { kCylWhat = 7 };
enum { CW_HAND = 16, CW_KIND, CW_HAMMER, CW_WAY, CW_LATCH };  // why not
static struct {
    bool tried = false, ok = false;
    Il2CppObject* gunType = nullptr;  // Revolver
    size_t gCyl = 0, hammer = 0;      // Revolver
    size_t type = 0, tr = 0, crane = 0, axis = 0, rot = 0, open = 0, gp = 0, pos = 0, vel = 0, latchStop = 0, latchStopAt = 0, unlocked = 0, latch = 0, latchAt = 0;  // its cylinder (no Unity object)
    const MethodInfo *mHeld = nullptr, *mButton = nullptr;  // GrabPoint.get_IsBeingHeld, Input.GetButton
    Il2CppObject* input = nullptr;                          // Input (type)
    size_t xr = 0;                                          // InteractionHand.xrHand
    size_t start = 0;                                       // the crane's rotation when shut (craneStartRot)
    const MethodInfo *mBlend = nullptr, *mLate = nullptr;   // GrabPoint.SetPoseBlending, Revolver.LateUpdate
    void (*origLate)(Il2CppObject*, const MethodInfo*) = nullptr;
} CY;
static void hk_RevolverLate(Il2CppObject* self, const MethodInfo* mi);
static bool CylOn() {
    if (CY.tried) return CY.ok;
    CY.tried = true;
    Il2CppClass *G = FindClass("Footlong", "Revolver"), *C = G ? FieldClass(G, "cylinder") : nullptr, *P = FindClass("Footlong", "GrabPoint");
    if (Il2CppClass *I = FindClass("Footlong", "Input"), *IH = FindClass("Footlong", "InteractionHand"); I && IH)
        CY.input = TypeObj(I), CY.mButton = FindMethod(I, "GetButton", 2), CY.xr = FieldOff(IH, "xrHand");  // missing: only the button is off
    if (G && C && P) {
        CY.gunType = TypeObj(G), CY.gCyl = FieldOff(G, "cylinder"), CY.hammer = FieldOff(G, "hammerPosNrm");
        CY.type = FieldOff(C, "type"), CY.tr = FieldOff(C, "transform"), CY.crane = FieldOff(C, "craneTransform"), CY.axis = FieldOff(C, "craneAxis"), CY.rot = FieldOff(C, "craneRotation");
        CY.open = FieldOff(C, "craneOpenThreshold"), CY.gp = FieldOff(C, "craneGrabPoint"), CY.pos = FieldOff(C, "cranePosNrm"), CY.vel = FieldOff(C, "craneVelNrm");
        CY.latchStop = FieldOff(C, "releaseLatchBlockedByHammer"), CY.latchStopAt = FieldOff(C, "releaseLatchHammerBlockPosition");
        CY.unlocked = FieldOff(C, "craneUnlocked"), CY.latch = FieldOff(C, "releaseLatchPosNrm"), CY.latchAt = FieldOff(C, "releaseLatchUnlockThreshold");
        CY.mHeld = FindMethod(P, "get_IsBeingHeld", 0);
        CY.start = FieldOff(C, "craneStartRot"), CY.mBlend = FindMethod(P, "SetPoseBlending", 2), CY.mLate = FindMethod(G, "LateUpdate", 0);
        CY.ok = CY.gunType && CY.gCyl && CY.hammer && CY.type && CY.tr && CY.crane && CY.axis && CY.rot && CY.open && CY.gp && CY.pos && CY.vel && CY.latchStop && CY.latchStopAt && CY.unlocked && CY.latch && CY.latchAt && CY.mHeld && H.mGetParent;
    }
    if (CY.ok && CY.start && CY.mBlend && CY.mLate && MethodPtr(CY.mLate) && PieceOn("CYLINDER_OFF") && PieceOn("CYLPOSE_OFF")) SwapMethodPtr(CY.mLate, (void*)hk_RevolverLate, (void**)&CY.origLate);
    LOG("the cylinder of the friend's revolver: %s (120)", CY.ok ? "you can swing it" : "only they can swing it");
    return CY.ok;
}
static Il2CppObject* RevolverOf(NetItem& n) { return FirstIn(n, CY.gunType); }
static Il2CppObject* CylOf(Il2CppObject* gun) {  // one on a crane, or null
    Il2CppObject* c = UAlive(gun) ? RefAt(gun, CY.gCyl) : nullptr;
    return c && *(int*)((char*)c + CY.type) == 0 && UAlive(RefAt(c, CY.tr)) && UAlive(RefAt(c, CY.crane)) ? c : nullptr;
}
static bool CylHeld(Il2CppObject* c) {
    Il2CppObject* gp = RefAt(c, CY.gp);
    return UAlive(gp) && BoxedBool(SafeInvoke(CY.mHeld, gp, nullptr, "looking at a cylinder"));
}
static bool CylFree(Il2CppObject* c) { return BoolAt(c, CY.unlocked) || FloatAt(c, CY.latch) >= FloatAt(c, CY.latchAt); }  // as the game's own Update says it

// ==== owner ====

struct Swing { uint32_t id; GcHandle gun; float to; double at, until; bool wait; };  // wait: for the latch
static std::vector<Swing> g_swings;

static bool CylDo(NetItem& gun, Rd& in, int, Wr& out, uint8_t& why) {
    Vec3 d;
    d.x = in.f(), d.y = in.f(), d.z = in.f();
    const bool press = in.u8() != 0;  // the button: shut it, whichever way the hand goes
    Il2CppObject *g = CylOn() ? RevolverOf(gun) : nullptr, *c = CylOf(g);
    if (in.bad || !SaneF(d.x) || !SaneF(d.y) || !SaneF(d.z)) return why = CW_WAY, false;
    if (!c) return why = CW_KIND, false;
    if (CylHeld(c)) return why = CW_HAND, false;  // your own hand goes first
    Il2CppObject *tr = RefAt(c, CY.crane), *up = CallObj0(H.mGetParent, tr);
    if (!UAlive(up)) return why = CW_KIND, false;
    const Pose gp = ReadPose(KeyTransform(gun.key)), pp = ReadPose(up);
    const Vec3 axis = QRot({pp.qx, pp.qy, pp.qz, pp.qw}, *(Vec3*)((char*)c + CY.axis)), way = QRot({gp.qx, gp.qy, gp.qz, gp.qw}, d);
    const float rot = FloatAt(c, CY.rot);
    Vec3 t = VCross(axis, VAdd(GetPos(RefAt(c, CY.tr)), GetPos(tr), -1.f));  // where the cylinder goes when the crane turns
    const float lt = sqrtf(VDot(t, t)), lw = sqrtf(VDot(way, way)), along = lt > 1e-5f && lw > 1e-5f ? VDot(t, way) / (lt * lw) * (rot < 0 ? -1.f : 1.f) : 0.f;
    if (!press && fabsf(along) < 0.4f) return why = CW_WAY, false;
    const bool open = !press && along > 0;
    const float pos = FloatAt(c, CY.pos);
    if (open && pos < 0.02f && BoolAt(c, CY.latchStop) && FloatAt(g, CY.hammer) > FloatAt(c, CY.latchStopAt) + 0.01f) return why = CW_HAMMER, false;  // the game's latch doesn't move then either
    out.u8(open);
    for (size_t i = g_swings.size(); i-- > 0;)
        if (g_swings[i].id == gun.id) FreeHandle(g_swings[i].gun), g_swings.erase(g_swings.begin() + (long)i);
    if (open ? pos >= 1.f : pos <= 0.f) return true;  // it is already
    const double now = NowSec();
    const bool wait = open && !CylFree(c);
    g_swings.push_back({gun.id, il2cpp_gchandle_new(g, false), open ? 1.f : 0.f, now, now + (wait ? 0.4 : 1.0), wait});  // a short push between two askings counts
    return wait ? why = CW_LATCH, false : true;
}
static bool SwingStep(Swing& s, double now) {  // false: over
    NetItem* n = NetById(s.id);
    Il2CppObject *g = il2cpp_gchandle_get_target(s.gun), *c = n && n->mine && n->heldLocal ? CylOf(g) : nullptr;
    if (!c || CylHeld(c)) return false;
    if (s.wait) {
        s.at = now;
        if (!CylFree(c)) return now <= s.until;
        s.wait = false, s.until = now + 1.0;
    }
    if (s.to > 0 && !CylFree(c) && FloatAt(c, CY.pos) <= 0.01f) return false;  // it fell shut and locked
    const float dt = (float)fmin(fmax(now - s.at, 0.0), 0.03), cur = FloatAt(c, CY.pos), left = fabsf(s.to - cur), most = (left + 0.5f) * 10 * dt, stop = FloatAt(c, CY.open);
    s.at = now;
    if (now > s.until) {
        NLOG("%s: something holds its cylinder at %.2f, your friend can't %s it (120)", NN(*n), cur, s.to > 0 ? "open" : "shut");
        return false;
    }
    float x = left <= most ? s.to : cur + (s.to > cur ? most : -most);
    if (s.to <= 0 && cur >= stop && x < stop * 0.5f) x = stop * 0.5f;  // a round that sticks out: the game must see it on the way, and puts it back
    FloatAt(c, CY.pos) = x, FloatAt(c, CY.vel) = 0;
    if (x != s.to) return true;
    NLOG("%s: your friend swung its cylinder %s (120)", NN(*n), s.to > 0 ? "open" : "shut");
    return false;
}

// ==== your hand on theirs ====

// The cylinder's grab point stays on the gun
static float CylShownOpen(Il2CppObject* c) {
    Il2CppObject* t = RefAt(c, CY.crane);
    const float all = fabsf(FloatAt(c, CY.rot));
    if (!UAlive(t) || !(all > 1)) return 0;
    const Quat s = *(const Quat*)((char*)c + CY.start), q = QMul(QInv(s), LocalRot(t));
    const float w = fabsf(q.w), deg = 2 * atan2f(sqrtf(q.x * q.x + q.y * q.y + q.z * q.z), w) * 57.29578f / all;
    return !SaneF(deg) || deg < 0 ? 0 : deg > 1 ? 1 : deg;
}
// AnimationTransform.SetPos does nothing for the number it was given last (appliedPos)
static size_t AppliedPos(Il2CppClass* anim) { return anim ? FieldOff(anim, "appliedPos") : 0; }  // 0: it has none, and draws each time
static void SetPosAgain(Il2CppObject* a, const MethodInfo* set, size_t applied, void** v, const char* what) {
    if (applied && PieceOn("DRAWAGAIN_OFF")) FloatAt(a, applied) = -9;
    SafeInvoke(set, a, v, what);
}
static bool CylPoseHeld(Il2CppObject* gun);
static int CylHandAt(Il2CppObject* gun, Il2CppObject* gp);
// A finger on the ejector or the latch is RevolverCylinder/ComponentGrabPoint.Update
static struct {
    bool tried = false, ok = false;
    size_t arr[2] = {}, tr[2] = {};                                                                                       // [0]: the ejector, [1]: the latch
    size_t gp = 0, keys = 0, all = 0, grips = 0, lock = 0, pressId = 0, pressTime = 0, reach = 0, reachId = 0, reachR = 0, reachL = 0, mid = 0, midId = 0, midAt = 0, applied = 0;  // ComponentGrabPoint
    const MethodInfo* mSet = nullptr;                                                                                     // AnimationTransform.SetPos
} CYR;
static bool CylPressOn() {
    if (CYR.tried) return CYR.ok && PieceOn("CYLPRESS_OFF");
    CYR.tried = true;
    Il2CppClass *G = FindClass("Footlong", "Revolver"), *C = G ? FieldClass(G, "cylinder") : nullptr;
    if (!C) return false;
    CYR.arr[0] = FieldOff(C, "ejectorGrabPoints"), CYR.arr[1] = FieldOff(C, "releaseLatchGrabPoints"), CYR.tr[0] = FieldOff(C, "ejectorTransforms"), CYR.tr[1] = FieldOff(C, "releaseLatchTransforms");
    if (Il2CppClass* K = CYR.arr[0] ? ElementClass(FieldClass(C, "ejectorGrabPoints")) : nullptr) {
        CYR.gp = FieldOff(K, "grabPoint"), CYR.keys = FieldOff(K, "inputKeys"), CYR.all = FieldOff(K, "requireAllInputs"), CYR.grips = FieldOff(K, "useBothGripsAsInput"), CYR.lock = FieldOff(K, "disableInputOnGrab");
        CYR.pressId = FieldOff(K, "pressPoseName"), CYR.pressTime = FieldOff(K, "pressTime"), CYR.reach = FieldOff(K, "useReachAnimation"), CYR.reachId = FieldOff(K, "reachPoseName"), CYR.reachR = FieldOff(K, "reachTimeRight"), CYR.reachL = FieldOff(K, "reachTimeLeft");
        CYR.mid = FieldOff(K, "useReachMiddlePose"), CYR.midId = FieldOff(K, "reachMiddlePoseName"), CYR.midAt = FieldOff(K, "reachMiddlePosePosition");
    }
    if (Il2CppClass* A = CYR.tr[0] ? ElementClass(FieldClass(C, "ejectorTransforms")) : nullptr) CYR.mSet = FindMethod(A, "SetPos", 1), CYR.applied = AppliedPos(A);
    CYR.ok = CYR.arr[1] && CYR.gp && CYR.keys && CYR.all && CYR.grips && CYR.lock && CYR.pressId && CYR.pressTime && CYR.reach && CYR.reachId && CYR.reachR && CYR.reachL && CYR.mid && CYR.midId && CYR.midAt;
    LOG("your finger on the ejector of a friend's revolver: %s (120)", CYR.ok ? CYR.mSet ? "seen at once, the rod too" : "seen at once" : "not found, it lies still");
    return CYR.ok && PieceOn("CYLPRESS_OFF");
}
struct CylFinger { Il2CppObject* of = nullptr; float reach = 0, press = 0; bool lock = false; double at = 0, rod = -1e9; };  // of: only compared
static CylFinger g_cylFinger[2];
static void CylPress(Il2CppObject* gun, Il2CppObject* c) {
    if (!CylPressOn()) return;
    const double now = NowSec();
    for (int a = 0; a < 2; a++) {
        Il2CppObject* arr = RefAt(c, CYR.arr[a]);
        for (uint32_t i = 0, n = arr ? il2cpp_array_length(arr) : 0; i < n && i < 8; i++) {
            Il2CppObject *o = (Il2CppObject*)ArrayAt(arr, i), *gp = o ? RefAt(o, CYR.gp) : nullptr;
            const int h = UAlive(gp) ? CylHandAt(gun, gp) : -1;
            if (h < 0) continue;
            CylFinger& f = g_cylFinger[h];
            if (f.of != o || now - f.at > 0.3) f = CylFinger(), f.of = o, f.at = now, f.lock = BoolAt(o, CYR.lock);
            Il2CppObject* keys = RefAt(o, CYR.keys);
            bool down;
            if (BoolAt(o, CYR.grips)) down = HandButton(h, 5, now) && HandButton(h, 4, now);
            else {
                const bool every = BoolAt(o, CYR.all);
                down = every;
                for (uint32_t k = 0, m = keys ? il2cpp_array_length(keys) : 0; k < m && k < 8; k++) {
                    const bool d = HandButton(h, ((int*)((char*)keys + 0x20))[k], now);
                    down = every ? down && d : down || d;
                }
            }
            if (!down) f.lock = false;  // what was held as the hand closed counts only when it's pressed anew
            else if (f.lock) down = false;
            const float dt = (float)fmin(now - f.at, 0.05), time = FloatAt(o, CYR.pressTime);
            f.at = now;
            const bool reach = BoolAt(o, CYR.reach);
            if (reach) {
                f.reach = Toward(f.reach, down || f.press > 0 ? 1.f : 0.f, FloatAt(o, h ? CYR.reachR : CYR.reachL), dt);
                float r = f.reach;
                if (BoolAt(o, CYR.mid)) {
                    const float mid = FloatAt(o, CYR.midAt);
                    float first = mid > 0 ? fminf(1.f, r / mid) : 0;
                    void* ma[2] = {RefAt(o, CYR.midId), &first};
                    if (ma[0]) SafeInvoke(CY.mBlend, gp, ma, "your finger on an ejector");
                    r = mid < 1 ? fmaxf(0.f, (r - mid) / (1 - mid)) : 0;
                }
                void* ra[2] = {RefAt(o, CYR.reachId), &r};
                if (ra[0]) SafeInvoke(CY.mBlend, gp, ra, "your finger on an ejector");
            }
            const float was = f.press;
            f.press = Toward(f.press, down && (!reach || f.reach >= 1) ? 1.f : 0.f, time, dt);
            void* pa[2] = {RefAt(o, CYR.pressId), &f.press};
            if (pa[0]) SafeInvoke(CY.mBlend, gp, pa, "your finger on an ejector");
            if (f.press > 0) f.rod = now;
            Il2CppObject* trs = CYR.mSet && now - f.rod < 0.4 ? RefAt(c, CYR.tr[a]) : nullptr;  // theirs is a moment behind: without the 0.4 s it would jump in once more after you let go
            for (uint32_t k = 0, m = trs ? il2cpp_array_length(trs) : 0; k < m && k < 8; k++) {
                void* sa[1] = {&f.press};
                if (Il2CppObject* t = (Il2CppObject*)ArrayAt(trs, k)) SetPosAgain(t, CYR.mSet, CYR.applied, sa, "an ejector under your finger");
            }
            static int logs = 0;
            if (was < 1 && f.press >= 1 && LogMore(logs, 20)) NLOG("your finger on the %s of your friend's revolver: seen pressed at once (120)", a ? "latch" : "ejector");
        }
    }
}
static void hk_RevolverLate(Il2CppObject* self, const MethodInfo* mi) {
    CY.origLate(self, mi);
    if (Il2CppObject* any = PartnerHolding(0) || PartnerHolding(1) ? RefAt(self, CY.gCyl) : nullptr) CylPress(self, any);
    if (!CylPoseHeld(self)) return;
    Il2CppObject *c = CylOf(self), *gp = c ? RefAt(c, CY.gp) : nullptr;
    if (!UAlive(gp)) return;
    static GcHandle id = 0;
    if (!id) id = il2cpp_gchandle_new((Il2CppObject*)il2cpp_string_new("CLOSED"), false);
    const float open = CylShownOpen(c);
    float shut = 1 - open;
    void* a[2] = {il2cpp_gchandle_get_target(id), &shut};
    SafeInvoke(CY.mBlend, gp, a, "your hand on a cylinder");
    static bool was = false;
    if ((open > 0.5f) == was) return;
    was = !was;
    NLOG("your hand on the cylinder of your friend's revolver: %s now, as the cylinder is (120)", was ? "out at the side" : "at the closed one");
}

struct MyCyl { Vec3 base = {}, before = {}; bool told = false, down = false, press = false; uint32_t no = 0; double askedAt = -1e9; };
static MyCyl g_myCyl[2];

static bool CylButton(int hand) {
    static GcHandle in = 0;
    if (!CY.mButton || !CY.input || !CY.xr) return false;
    Il2CppObject *o = in ? il2cpp_gchandle_get_target(in) : nullptr, *ih = HandOf(g_netPlayer, hand);
    if (!UAlive(o)) {
        static double next = 0;
        if (NowSec() < next) return false;
        next = NowSec() + 2;
        std::vector<Il2CppObject*> all = AllOf(CY.input);
        o = all.empty() ? nullptr : all[0];
        if (in) FreeHandle(in), in = 0;
        if (!UAlive(o)) return false;
        in = il2cpp_gchandle_new(o, false);
    }
    if (!UAlive(ih)) return false;
    int key = 1, xr = *(int*)((char*)ih + CY.xr);  // 1: XRKeyCode.Secondary
    void* a[2] = {&key, &xr};
    return BoxedBool(SafeInvoke(CY.mButton, o, a, "reading a button"));
}
static bool CylReach(NetItem& gun, Vec3, PartSpot& s) {
    Il2CppObject* c = CylOn() ? CylOf(RevolverOf(gun)) : nullptr;
    if (!c) return false;
    s.part = s.at = RefAt(c, CY.crane), s.where = GetPos(RefAt(c, CY.tr));  // the cylinder itself spins: not `at`
    Il2CppObject* gp = RefAt(c, CY.gp);
    if (UAlive(gp)) s.gp = gp;
    return true;
}
static void CylHeldBy(NetItem& gun, PartHold& p, int hand, double now) {
    MyCyl& m = g_myCyl[hand];
    Vec3 to, from;
    if (!PartnerPull(p, hand, &to, &from)) return PartnerLetGo(hand);
    if (PartnerHolding(!hand) && g_partHold[!hand].entry == p.entry && g_partHold[!hand].gun == p.gun && g_partHold[!hand].since < p.since) return PartnerLetGo(hand);  // one hand at a time
    const Vec3 at = InPose(ReadPose(KeyTransform(gun.key)), to);
    if (!p.user) return p.user = 1, m = MyCyl(), m.base = at, void(0);
    const Vec3 d = VAdd(at, m.base, -1.f);
    const bool down = CylButton(hand);
    if (down && !m.down) m.press = true;
    m.down = down;
    if (m.no || (!m.press && (down || now - m.askedAt < 0.15 || VDot(d, d) < 0.03f * 0.03f))) return;
    Wr w;
    w.f(d.x), w.f(d.y), w.f(d.z), w.u8(m.press), m.press = false;
    m.no = PartnerAsk(kCylWhat, gun, w.s), m.askedAt = now, m.before = m.base, m.base = at;
}
static void CylLetGo(NetItem*, PartHold&, int hand, int, double) { g_myCyl[hand] = MyCyl(); }
static const int kCylPart = PartnerAddPart({PH_TURN + 1, "cylinder", "CYLINDER_OFF", CylReach, nullptr, CylHeldBy, CylLetGo, 0.08f});
static bool CylPoseHeld(Il2CppObject* gun) {  // a copy of theirs, your hand on its cylinder
    for (int h = 0; h < 2; h++) {
        if (!PartnerHolding(h) || g_partHold[h].entry != kCylPart) continue;
        NetItem* n = NetById(g_partHold[h].gun);
        if (n && !n->mine && UAlive(n->key) && RevolverOf(*n) == gun) return true;
    }
    return false;
}
static int CylHandAt(Il2CppObject* gun, Il2CppObject* gp) {  // which hand of yours is on this place of a friend's revolver, or -1
    for (int h = 0; h < 2; h++) {
        if (!PartnerHolding(h) || !g_partHold[h].gp || il2cpp_gchandle_get_target(g_partHold[h].gp) != gp) continue;
        NetItem* n = NetById(g_partHold[h].gun);
        if (n && !n->mine && UAlive(n->key) && RevolverOf(*n) == gun) return h;
    }
    return -1;
}
static void CylAnswer(uint32_t no, uint32_t gun, int result, uint8_t why, Rd&) {
    for (auto& m : g_myCyl) {
        if (m.no != no) continue;
        m.no = 0;
        if (result != PA_NO || why != CW_LATCH) continue;
        m.base = m.before;  // your hand still pulls: asked again
        NetItem* n = NetById(gun);
        if (!m.told) NLOG("the cylinder of your friend's %s is locked: it opens when they push its latch (120)", n ? NN(*n) : "gun");
        m.told = true;
    }
}
static const int kCylDo = PartnerAddWhat({kCylWhat, "cylinder swung", "CYLINDER_OFF", CylDo, CylAnswer, CW_LATCH});

// ==== the safety of the friend's gun, by your hand ====
enum { kSafetyWhat = 11 };
static struct {
    bool tried = false, ok = false, simple = false;
    Il2CppObject *thumb = nullptr, *gun[2] = {};                        // FCGSelectorInteraction; BoltActionFirearm, BreachLoadingFirearm
    size_t tGun = 0, tIndex = 0, gFcg = 0, fSet = 0, setAll = 0;        // ...its gun and which selector; SelfLoadingFirearm, FireControlGroup, FCGSelectorSet
    size_t trs = 0, tr = 0, places = 0, target = 0, last = 0;           // FCGSelector
    Il2CppObject* lever = nullptr;                                      // FCGLeverSelectorInteraction (may be missing)
    size_t lGun = 0, lIndex = 0, lGp = 0, lTr = 0, lEnd = 0;
    size_t gHas[2] = {}, gSafety[2] = {}, anims = 0, aTr = 0, sTarget = 0;  // Safety
    const MethodInfo *mNext = nullptr, *mPeek = nullptr;  // mPeek: where it would go; may be missing
} SF;
static bool SafetyOn() {
    if (SF.tried) return SF.ok || SF.simple;
    SF.tried = true;
    Il2CppClass *T = FindClass("Footlong", "FCGSelectorInteraction"), *G = FindClass("Footlong", "SelfLoadingFirearm"), *F = G ? FieldClass(G, "fireControlGroup") : nullptr;
    Il2CppClass *A = F ? FieldClass(F, "selectors") : nullptr, *S = A ? ElementClass(FieldClass(A, "selectors")) : nullptr, *X = S ? ElementClass(FieldClass(S, "selectorTransforms")) : nullptr;
    if (T && X) {
        SF.thumb = TypeObj(T), SF.tGun = FieldOff(T, "_firearm"), SF.tIndex = FieldOff(T, "_selectorIndex"), SF.gFcg = FieldOff(G, "fireControlGroup"), SF.fSet = FieldOff(F, "selectors"), SF.setAll = FieldOff(A, "selectors");
        SF.trs = FieldOff(S, "selectorTransforms"), SF.tr = FieldOff(X, "transform"), SF.places = FieldOff(S, "selectorPositions"), SF.target = FieldOff(S, "targetPosNrm"), SF.last = FieldOff(S, "lastHand");
        SF.mNext = FindMethod(S, "IncrementPosition", 2), SF.mPeek = FindMethod(S, "NextValidPosition", 1);
        SF.ok = SF.thumb && SF.tGun && SF.tIndex && SF.gFcg && SF.fSet && SF.setAll && SF.trs && SF.tr && SF.places && SF.target && SF.last && SF.mNext;
    }
    if (Il2CppClass* L = SF.ok && PieceOn("SAFETYLEVER_OFF") ? FindClass("Footlong", "FCGLeverSelectorInteraction") : nullptr) {
        SF.lGun = FieldOff(L, "_firearm"), SF.lIndex = FieldOff(L, "_selectorIndex"), SF.lGp = FieldOff(L, "_grabPoint"), SF.lTr = FieldOff(L, "_selectorTransform"), SF.lEnd = FieldOff(L, "_selectorPoint");
        if (SF.lGun && SF.lIndex && SF.lGp) SF.lever = TypeObj(L);
    }
    static const char* const kinds[2] = {"BoltActionFirearm", "BreachLoadingFirearm"};
    for (int i = 0; i < 2; i++) {
        Il2CppClass *K = FindClass("Footlong", kinds[i]), *Y = K ? FieldClass(K, "safety") : nullptr, *N = Y ? ElementClass(FieldClass(Y, "_safetyDisabledAnimation")) : nullptr;
        if (!N) continue;
        SF.gHas[i] = FieldOff(K, "hasSafety"), SF.gSafety[i] = FieldOff(K, "safety"), SF.anims = FieldOff(Y, "_safetyDisabledAnimation"), SF.sTarget = FieldOff(Y, "_targetPos"), SF.aTr = FieldOff(N, "transform");
        if (SF.gHas[i] && SF.gSafety[i] && SF.anims && SF.sTarget && SF.aTr) SF.gun[i] = TypeObj(K), SF.simple = true;
    }
    LOG("the safety of the friend's gun: %s; of a bolt action or a gun that opens: %s (120)", SF.ok ? "you can move it" : "only they can", SF.simple ? "too" : "only they can");
    return SF.ok || SF.simple;
}
struct SafetyLever { Il2CppObject *own = nullptr, *moves = nullptr; bool simple = false; int index = 0; Vec3 at = {}; float d = 1e9f; Il2CppObject* gp = nullptr; };  // own: the selector or Safety (no Unity object); gp: a lever's own grab point
// The gun's safety lever nearest to a hand (`index` >= 0: that one)
static bool SafetyOf(NetItem& n, Vec3 hand, int index, SafetyLever& o) {
    Il2CppObject* go = SafetyOn() && UAlive(n.key) ? KeyGo(n.key) : nullptr;
    if (!UAlive(go)) return false;
    auto look = [&](Il2CppObject* own, void* arr, size_t tr, bool simple, int k) {
        if (!own || (index >= 0 && index != k)) return;
        for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && i < 8; i++) {
            Il2CppObject *a = (Il2CppObject*)ArrayAt(arr, i), *t = a ? RefAt(a, tr) : nullptr;
            if (!UAlive(t)) continue;
            const Vec3 p = GetPos(t);
            const float d = sqrtf(Dist2(p, hand));
            if (d < o.d) o.d = d, o.at = p, o.moves = t, o.own = own, o.simple = simple, o.index = k;
        }
    };
    for (int pass = 0; pass < 2; pass++) {
    const bool big = pass == 1;
    void* arr = SF.ok && (!big || SF.lever) ? GetComponentsDeep(go, big ? SF.lever : SF.thumb) : nullptr;
    for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && i < 8; i++) {
        Il2CppObject *t = (Il2CppObject*)ArrayAt(arr, i), *g = UAlive(t) ? RefAt(t, big ? SF.lGun : SF.tGun) : nullptr;
        const int k = g ? *(int*)((char*)t + (big ? SF.lIndex : SF.tIndex)) : -1;
        if (!UAlive(g) || k < 0 || k > 7) continue;
        Il2CppObject *f = RefAt(g, SF.gFcg), *set = f ? RefAt(f, SF.fSet) : nullptr;
        void* all = set ? RefAt(set, SF.setAll) : nullptr;
        Il2CppObject* s = all && k < (int)il2cpp_array_length(all) ? (Il2CppObject*)ArrayAt(all, k) : nullptr;
        void* places = s ? RefAt(s, SF.places) : nullptr;
        if (!places || il2cpp_array_length(places) < 2) continue;
        look(s, RefAt(s, SF.trs), SF.tr, false, k);
        if (!big || (index >= 0 && index != k)) continue;
        Il2CppObject *gp = RefAt(t, SF.lGp), *lt = SF.lTr ? RefAt(t, SF.lTr) : nullptr;
        if (!UAlive(lt)) lt = o.moves;
        if (!UAlive(lt)) continue;
        if (!o.own) o.own = s, o.moves = lt, o.index = k;
        auto nearer = [&](Vec3 p) {
            const float d = sqrtf(Dist2(p, hand));
            if (d < o.d || o.own == s) o.gp = UAlive(gp) ? gp : nullptr;
            if (d < o.d) o.d = d, o.at = p, o.moves = lt, o.own = s, o.simple = false, o.index = k;
        };
        if (UAlive(gp)) nearer(GetPos(CallObj0(H.mCompTransform, gp)));
        if (SF.lEnd) {
            const Pose w = ReadPose(lt);
            const Vec3 e = QRot({w.qx, w.qy, w.qz, w.qw}, *(Vec3*)((char*)t + SF.lEnd));
            if (VDot(e, e) < 0.2f * 0.2f) nearer({w.px + e.x, w.py + e.y, w.pz + e.z});
        }
    }
    }
    for (int i = 0; i < 2; i++) {
        void* gs = SF.gun[i] ? GetComponentsDeep(go, SF.gun[i]) : nullptr;
        Il2CppObject *g = gs && il2cpp_array_length(gs) ? (Il2CppObject*)ArrayAt(gs, 0) : nullptr, *s = UAlive(g) && BoolAt(g, SF.gHas[i]) ? RefAt(g, SF.gSafety[i]) : nullptr;
        if (s) look(s, RefAt(s, SF.anims), SF.aTr, true, 8);
    }
    return o.moves != nullptr;
}
// Asked for as it was seen (StateSeen in partstate.inc): one more byte, only when that's known
static int StateSeen(uint32_t gun, int kind, int index);
static int SafetySeen(uint32_t gun, int index);
static int DoorSeen(uint32_t gun);
static struct { uint32_t gun = 0; double at = -1e9; } g_movedOn;
static void PutSeen(Wr& w, uint32_t gun, int seen) {
    const double now = NowSec();
    if (seen >= 0 && !(g_movedOn.gun == gun && now - g_movedOn.at < 0.7)) w.u8((uint8_t)seen);
    g_movedOn.gun = gun, g_movedOn.at = now;
}
static int GetSeen(Rd& in) { return !in.bad && in.o < in.s.size() ? in.u8() : -1; }
static bool SafetyDo(NetItem& gun, Rd& in, int, Wr&, uint8_t& why) {  // owner
    const int k = in.u8(), seen = GetSeen(in);
    SafetyLever o;
    if (in.bad || !SafetyOf(gun, {}, k, o)) return why = PW_PIECE, false;
    float& to = FloatAt(o.own, o.simple ? SF.sTarget : SF.target);
    const float was = to;
    if (seen >= 0 && seen != (int)lroundf(was)) {
        NLOG("%s: your friend moved its safety away from %d, but you had moved it to %.0f just before: it stays there (120)", NN(gun), seen, was);
        return true;
    }
    if (o.simple) to = was > 0.5f ? 0.f : 1.f;
    else {
        int hand = *(int*)((char*)o.own + SF.last);
        bool force = false;
        void* a[2] = {&hand, &force};
        if (!BoxedBool(SafeInvoke(SF.mNext, o.own, a, "moving a safety"))) return why = PW_PIECE, false;  // the gun won't have it
    }
    NLOG("%s: your friend moved its safety, from %.0f to %.0f (120)", NN(gun), was, to);
    return true;
}
static void SafetyBack(uint32_t gun);
static void SafetyAnswer(uint32_t, uint32_t gun, int result, uint8_t, Rd&) {
    NetItem* n = NetById(gun);
    if (result != PA_YES) SafetyBack(gun);
    NLOG("the safety of your friend's %s: %s (120)", n ? NN(*n) : "gun", result == PA_YES ? "moved one on in their game" : "it doesn't move in their game");
}
static bool SafetyReach(NetItem& gun, Vec3 hand, PartSpot& s) {
    SafetyLever o;
    if (!SafetyOf(gun, hand, -1, o)) return false;
    const bool first = PieceOn("SAFETYLEVER_OFF");
    s.part = s.at = o.moves, s.where = o.at, s.which = (uint32_t)o.index, s.behind = first ? 0.f : 0.03f, s.gp = o.gp;
    // In 60 grabs nobody was nearer than 7 cm to a thumb's safety
    if (first && PieceOn("SAFETYNEAR_OFF")) {
        if (!o.gp && o.d > 0.04f) return false;
        // 0.65: a hand that took the gun got the lever from 9 cm off and turned it
        s.behind = o.gp ? (o.d < 0.05f || !PieceOn("SAFETYCLOSE_OFF") ? -0.03f : 0.f) : 0.04f;
    }
    if (first && o.d < 0.2f) NLOG("your hand closes %.0f cm from the safety of your friend's %s (%s) (120)", o.d * 100, NN(gun), o.gp ? "a lever for the hand" : "the thumb's");
    return true;
}
// A lever for the hand follows it, with the game's own rule for it (LeverLead, partstate.inc), here at once and in their game
static bool LeverGrab(int hand, NetItem& n, PartHold& p, Vec3 to);
static bool LeverLead(int hand, NetItem& n, PartHold& p, Vec3 to, double now);
// 0.57: the thumb's kind was only asked for
static struct { uint32_t gun = 0; int index = 0; float from = 0, to = 0; double at = 0; } g_thumbStep[2];
static bool SafetyShow(int hand, uint32_t gun, int index, float v, double now);  // partstate.inc
static void SafetyDrop(uint32_t gun, int index);
static bool SafetyClickHere(uint32_t gun, int index, bool back);
static void SafetyBack(uint32_t gun) {
    for (auto& s : g_thumbStep) if (s.gun == gun) SafetyDrop(gun, s.index), s.gun = 0;
}
static bool SafetyBegin(int hand, NetItem& gun, int index, double now) {
    SafetyLever o;
    if (!SF.mPeek || index > 7 || !PieceOn("SAFETYNOW_OFF") || !SafetyOf(gun, {}, index, o) || o.simple) return false;
    float from = roundf(FloatAt(o.own, SF.target));
    void* a[1] = {&from};
    const float to = BoxedFloat(SafeInvoke(SF.mPeek, o.own, a, "where a safety goes next"));
    void* places = RefAt(o.own, SF.places);
    if (!SaneF(to) || to == from || to < 0 || !places || to > (float)il2cpp_array_length(places) - 1) return false;
    g_thumbStep[hand] = {gun.id, index, from, to, now};
    SafetyClickHere(gun.id, index, to < from);
    return true;
}
static void SafetyStep(int hand, double now) {  // 0.08 s, as a thumb does it
    auto& s = g_thumbStep[hand];
    if (!s.gun || now - s.at > 0.12) return;
    SafetyShow(hand, s.gun, s.index, s.from + (s.to - s.from) * (float)fmin(1, (now - s.at) / 0.08), now);
}
static void SafetyHeld(NetItem& gun, PartHold& p, int hand, double now) {
    Vec3 to, from;
    if (!p.user && PartnerPull(p, hand, &to, &from) && LeverGrab(hand, gun, p, to)) p.user = 2;
    if (p.user == 2) {
        if (!PartnerPull(p, hand, &to, &from) || !LeverLead(hand, gun, p, to, now)) PartnerLetGo(hand);
        return;
    }
    if (p.user) return SafetyStep(hand, now);
    p.user = 1;
    if (PuppetHere(hand, gun.id)) return;  // that hand does it in their game
    Wr w;
    w.u8((uint8_t)p.which);
    PutSeen(w, gun.id, SafetySeen(gun.id, (int)p.which));
    if (SafetyBegin(hand, gun, (int)p.which, now)) SafetyStep(hand, now);
    if (!PartnerAsk(kSafetyWhat, gun, w.s)) PartnerLetGo(hand);
}
static void SafetyOff(NetItem*, PartHold& p, int hand, int, double now) {
    if (p.user == 2) return HandOut(hand, now);
    auto& s = g_thumbStep[hand];
    if (s.gun && now - s.at < 0.12) SafetyShow(hand, s.gun, s.index, s.to, now);  // let go before it was there
}
static const int kSafetyPart = PartnerAddPart({PH_TURN + 2, "safety", "SAFETYHAND_OFF", SafetyReach, nullptr, SafetyHeld, SafetyOff, 0.09f, 0.3f});
static const int kSafetyDo = PartnerAddWhat({kSafetyWhat, "safety", "SAFETYHAND_OFF", SafetyDo, SafetyAnswer});

// ==== the bolt catch of the friend's gun, by your hand ====
static struct { bool tried = false, ok = false; Il2CppObject* gun = nullptr; size_t all = 0, anims = 0, tr = 0, pos = 0, rot = 0, done = 0; const MethodInfo* mFree = nullptr; } BC;
static bool CatchOn() {
    if (BC.tried) return BC.ok;
    BC.tried = true;
    Il2CppClass *G = FindClass("Footlong", "SelfLoadingFirearm"), *C = G ? ElementClass(FieldClass(G, "boltCatches")) : nullptr, *A = C ? ElementClass(FieldClass(C, "animationTransforms")) : nullptr;
    if (A) {
        BC.gun = TypeObj(G), BC.all = FieldOff(G, "boltCatches"), BC.anims = FieldOff(C, "animationTransforms"), BC.done = FieldOff(C, "disengagedByExternalEvent");
        BC.tr = FieldOff(A, "transform"), BC.pos = FieldOff(A, "startPos"), BC.rot = FieldOff(A, "startRot"), BC.mFree = FindMethod(C, "DisengageExternally", 0);
        BC.ok = BC.gun && BC.all && BC.anims && BC.done && BC.tr && BC.pos && BC.rot && BC.mFree && H.mGetLocalPos && H.mGetLocalRot;
    }
    LOG("the bolt catch of the friend's gun: %s (120)", BC.ok ? "you can press it" : "only they can");
    return BC.ok;
}
static Il2CppObject* CatchAt(NetItem& n, int k) {
    Il2CppObject* g = CatchOn() ? FirstIn(n, BC.gun) : nullptr;
    void* all = g ? RefAt(g, BC.all) : nullptr;
    return all && k >= 0 && k < (int)il2cpp_array_length(all) ? (Il2CppObject*)ArrayAt(all, k) : nullptr;
}
static bool CatchSlapOn();  // below
static bool CatchReach(NetItem& gun, Vec3 hand, PartSpot& s) {
    if (CatchSlapOn()) return false;  // nobody closes a hand on it in the game
    float best = 0.04f;
    for (int k = 0; k < 4; k++) {
        Il2CppObject* c = CatchAt(gun, k);
        if (!c) break;
        void* an = RefAt(c, BC.anims);
        for (uint32_t i = 0, m = an ? il2cpp_array_length(an) : 0; i < m && i < 8; i++) {
            Il2CppObject *a = (Il2CppObject*)ArrayAt(an, i), *t = a ? RefAt(a, BC.tr) : nullptr;
            if (!UAlive(t)) continue;
            const Quat q = LocalRot(t), r = *(Quat*)((char*)a + BC.rot);
            const bool up = Dist2(LocalPos(t), *(Vec3*)((char*)a + BC.pos)) > 0.0003f * 0.0003f || fabsf(q.x * r.x + q.y * r.y + q.z * r.z + q.w * r.w) < 0.9999f;
            const float d = sqrtf(Dist2(GetPos(t), hand));
            if (up && d < best) best = d, s.part = s.at = t, s.where = GetPos(t), s.which = (uint32_t)k, s.behind = 0.04f;  // a grip that's nearer goes first
        }
    }
    return s.part != nullptr;
}
enum { PH_CATCH = PH_TURN + 7, kCatchWhat = 24 };
static bool CatchDo(NetItem& gun, Rd& in, int, Wr&, uint8_t& why) {  // owner
    const int k = in.u8();
    Il2CppObject* c = in.bad ? nullptr : CatchAt(gun, k);
    if (!c) return why = PW_PIECE, false;
    SafeInvoke(BC.mFree, c, nullptr, "letting a bolt go");
    if (!BoolAt(c, BC.done)) return why = PW_PIECE, false;  // it holds nothing
    NLOG("%s: your friend pressed its bolt catch: the bolt goes (120)", NN(gun));
    return true;
}
static void CatchAnswer(uint32_t, uint32_t gun, int result, uint8_t, Rd&) {
    NetItem* n = NetById(gun);
    NLOG("the bolt catch of your friend's %s: %s (120)", n ? NN(*n) : "gun", result == PA_YES ? "pressed, the bolt goes" : "it holds nothing in their game");
}
static void CatchHeld(NetItem& gun, PartHold& p, int hand, double) {  // once for every grab
    if (p.user) return;
    p.user = 1;
    Wr w;
    w.u8((uint8_t)p.which);
    if (!PartnerAsk(kCatchWhat, gun, w.s)) PartnerLetGo(hand);
}
static const int kCatchPart = PartnerAddPart({PH_CATCH, "bolt catch", "CATCHHAND_OFF", CatchReach, nullptr, CatchHeld, nullptr, 0.05f, 0.3f});
static const int kCatchDo = PartnerAddWhat({kCatchWhat, "bolt catch", "CATCHHAND_OFF", CatchDo, CatchAnswer});

// A hand closing on it, as above, is nothing the game has
typedef void (*CatchSlapFn)(Il2CppObject*, Il2CppObject*, const MethodInfo*);
static CatchSlapFn orig_CatchSlap = nullptr;
static struct { bool ok = false; size_t gun = 0, index = 0, hold = 0, hangs = 0, least = 0; } CS;
// For the copy of their gun is pulled after their hand, and its speed counts in the game's rule
static bool CatchHandCame(NetItem& gun, Il2CppObject* trigger) {
    if (!CS.least || !PieceOn("SLAPHAND_OFF")) return true;
    const Vec3 least = *(Vec3*)((char*)trigger + CS.least);
    const float want = VDot(least, least);
    if (!(want > 1e-6f)) return true;
    const Pose t = ReadPose(CallObj0(H.mCompTransform, trigger));
    const Vec3 way = QRot({t.qx, t.qy, t.qz, t.qw}, least);
    Vec3 v;
    // An M4 wants 0.1 m/s, less than a friend's gun moves by itself against your hand: at least 0.2
    return HandCame(gun, way, &v) && VDot(v, way) / sqrtf(want) >= fmaxf(0.6f * sqrtf(want), 0.2f);
}
static bool CatchByMag(Il2CppObject* other) {  // a magazine of yours on its way into their well brushes past it: on your own gun the game lets the two through each other
    const NetItem* n = PieceOn("SLAPHAND_OFF") && UAlive(other) ? NetItemAt(CallObj0(H.mCompTransform, other)) : nullptr;
    if (!n) return false;
    for (int h = 0; h < 2; h++) if (g_magNat[h].mag == n->id || g_magSlide[h].mag == n->id || g_palmKeep[h].mag == n->id || LoosedHas(n->id)) return true;
    return false;
}
static bool CatchSlapOn() { return CS.ok && orig_CatchSlap && CatchOn() && PieceOn("CATCHSLAP_OFF"); }
static void hk_CatchSlap(Il2CppObject* self, Il2CppObject* other, const MethodInfo* m) {
    Il2CppObject* g = CatchSlapOn() ? RefAt(self, CS.gun) : nullptr;
    NetItem* n = nullptr;
    if (UAlive(g) && NetOn()) for (auto& i : g_net) if (!i.mine && !i.lookalike && UAlive(i.key) && GunInTheirHand(i) && FirstIn(i, BC.gun) == g) n = &i;
    const int k = g ? *(int*)((char*)self + CS.index) : -1;
    void* all = g ? RefAt(g, BC.all) : nullptr;
    Il2CppObject *c = all && k >= 0 && k < (int)il2cpp_array_length(all) ? (Il2CppObject*)ArrayAt(all, k) : nullptr, *h = c ? RefAt(c, CS.hold) : nullptr;
    if (!h) return orig_CatchSlap(self, other, m);
    bool &hangs = *(bool*)((char*)h + CS.hangs), &done = *(bool*)((char*)c + BC.done);
    if (!n) {
        if (hangs && TouchLeftOut(self, other, "bolt catch")) return;
        const bool was = done;
        orig_CatchSlap(self, other, m);
        static int logs = 0;
        if (hangs && LogMore(logs, 20)) NLOG("your own gun's bolt catch was touched, its bolt hanging on it: %s (120)", done && !was ? "slapped, the bolt goes" : "too slow or the wrong way");
        return;
    }
    const bool hung = hangs, was = done;
    hangs = true, done = false;
    orig_CatchSlap(self, other, m);
    const bool slap = done && CatchHandCame(*n, self) && !CatchByMag(other) && !(PieceOn("TOUCHTHEIRS_OFF") && TheirsTouches(other));
    hangs = hung, done = was;
    static int logs = 0;
    if (LogMore(logs, 40)) NLOG("the bolt catch of your friend's %s was touched by %s: %s (120)", NN(*n), UAlive(other) ? BeamName(CallObj0(H.mCompGameObject, other)).c_str() : "?", slap ? "slapped, their game is asked" : "too slow or the wrong way for the game");
    static double at = -1e9;
    if (!slap || NowSec() - at < 0.15) return;
    at = NowSec();
    Who who(n->who);
    Wr w;
    w.u8((uint8_t)k);
    if (!PartnerAsk(kCatchWhat, *n, w.s)) NLOG("...but their game cannot be asked now (120)");
}
static void InstallSlaps();  // slaps.inc
static void InstallCatchSlap() {
    InstallTouchRule();
    InstallSlaps();
    Il2CppClass *T = FindClass("Footlong", "BoltCatchReleaseTrigger"), *G = FindClass("Footlong", "SelfLoadingFirearm"), *C = G ? ElementClass(FieldClass(G, "boltCatches")) : nullptr, *O = C ? FieldClass(C, "boltHoldOpen") : nullptr;
    const MethodInfo* enter = T ? FindMethod(T, "OnTriggerEnter", 1) : nullptr;
    if (O && enter && MethodPtr(enter)) {
        CS.gun = FieldOff(T, "firearm"), CS.index = FieldOff(T, "boltCatchIndex"), CS.hold = FieldOff(C, "boltHoldOpen"), CS.hangs = FieldOff(O, "_isBlocking"), CS.least = FieldOff(T, "velocityThreshold");
        CS.ok = CS.gun && CS.index && CS.hold && CS.hangs;
        if (CS.ok) SwapMethodPtr(enter, (void*)hk_CatchSlap, (void**)&orig_CatchSlap);
    }
    LOG("slapping the bolt catch of your friend's gun, by the game's own rule: %s (120)", !CS.ok ? "missing" : PieceOn("CATCHSLAP_OFF") ? "on" : "switched off");
}

// ==== the trapdoor of the friend's rifle, by your hand ====
enum { kDoorWhat = 12 };
enum { DW_HAND = 16, DW_KIND, DW_HAMMER };
static struct {
    bool tried = false, ok = false;
    Il2CppObject* gun = nullptr;  // BreachLoadingFirearm
    size_t past = 0, latchAt = 0;  // may be missing: then it can't be shut
    size_t gDoor = 0, gHammers = 0, one = 0, inter = 0, grip = 0, tr = 0, end = 0, open = 0, lever = 0, spin = 0, range = 0, eject = 0, latch = 0, audio = 0, sndOpen = 0, pos = 0, vel = 0;
    const MethodInfo *mHalf = nullptr, *mCocked = nullptr, *mPlay = nullptr;
} TD;
static bool DoorOn() {
    if (TD.tried) return TD.ok;
    TD.tried = true;
    Il2CppClass *G = FindClass("Footlong", "BreachLoadingFirearm"), *D = FindClass("Footlong.FirearmModules", "Trapdoor"), *V = FindClass("Footlong", "VerletIntegrator"),
                *C = FindClass("Footlong.FirearmModules", "HammerCollection"), *H1 = FindClass("Footlong.FirearmModules", "Hammer"), *P = FindClass("Footlong.Content", "AudioProfileGunBreach");
    if (G && D && V && C && H1) {
        TD.gun = TypeObj(G), TD.gDoor = FieldOff(G, "trapdoor"), TD.gHammers = FieldOff(G, "hammers"), TD.one = FieldOff(C, "_singleHammer");
        TD.inter = FieldOff(D, "interactable"), TD.grip = FieldOff(D, "pullTrapdoorGrabPoint"), TD.tr = FieldOff(D, "trapdoorTransform"), TD.end = FieldOff(D, "trapdoorEndPos");
        TD.open = FieldOff(D, "trapdoorOpen"), TD.lever = FieldOff(D, "<leverPos>k__BackingField"), TD.spin = FieldOff(D, "trapdoorIntegrator"), TD.range = FieldOff(D, "trapdoorAngleRangeAbs");
        TD.eject = FieldOff(D, "ejectResistance"), TD.latch = FieldOff(D, "latchResistance"), TD.pos = FieldOff(V, "position"), TD.vel = FieldOff(V, "velocity");
        if (!TEST_SWITCH("DOORSHUT_OFF")) TD.past = FieldOff(D, "pastLatchPoint"), TD.latchAt = FieldOff(D, "trapdoorLeverReleasePosNrm");
        TD.audio = FieldOff(D, "audio"), TD.sndOpen = P ? FieldOff(P, "_open") : 0, TD.mPlay = nullptr;
        if (Il2CppClass* M1 = FindClass("Footlong.FirearmModules", "FirearmModule")) TD.mPlay = FindMethod(M1, "PlaySound", 2);  // what a Trapdoor is made from; missing: it opens without a sound
        TD.mHalf = FindMethod(H1, "get_IsHalfCocked", 0), TD.mCocked = FindMethod(H1, "get_IsCocked", 0);
        TD.ok = TD.gun && TD.gDoor && TD.gHammers && TD.one && TD.inter && TD.tr && TD.end && TD.open && TD.lever && TD.spin && TD.range && TD.eject && TD.latch && TD.pos && TD.vel && TD.mHalf && TD.mCocked && NA.mIsHeld;
    }
    LOG("the trapdoor of the friend's rifle: %s (120)", TD.ok ? "you can open and shut it" : "only they can");
    return TD.ok;
}
static Il2CppObject* DoorOf(NetItem& n, Il2CppObject** gun) {  // no Unity object
    Il2CppObject *g = DoorOn() ? FirstIn(n, TD.gun) : nullptr, *d = g ? RefAt(g, TD.gDoor) : nullptr;
    *gun = g;
    return d && UAlive(RefAt(d, TD.tr)) && RefAt(d, TD.spin) ? d : nullptr;  // another kind of rifle has an empty one, or none
}
static bool DoorHeld(Il2CppObject* d) {
    Il2CppObject* in = RefAt(d, TD.inter);
    return UAlive(in) && CallBool0(NA.mIsHeld, in);
}

// ==== owner ====
struct DoorSwing { uint32_t id; float to; double until; };
static bool HammerBack(Il2CppObject* g) {
    Il2CppObject *all = RefAt(g, TD.gHammers), *h = all ? RefAt(all, TD.one) : nullptr;
    return h && (BoxedBool(SafeInvoke(TD.mHalf, h, nullptr, "looking at a hammer")) || BoxedBool(SafeInvoke(TD.mCocked, h, nullptr, "looking at a hammer")));
}
static std::vector<DoorSwing> g_doors;
static void BreechSound(Il2CppObject* d, size_t audio, Il2CppObject* t) {  // a trapdoor or a rolling block opens
    Il2CppObject* a = nullptr;
    if (!TD.mPlay || !audio || !TD.sndOpen || !R.mRefGet || !((bool (*)(void*, Il2CppObject**, const MethodInfo*))MethodPtr(R.mRefGet))((char*)d + audio, &a, R.mRefGet) || !UAlive(a)) return;
    void* args[2] = {(char*)a + TD.sndOpen, t};
    SafeCall(TD.mPlay, d, args, "the sound of a breech");
}
static bool DoorDo(NetItem& gun, Rd& in, int, Wr& out, uint8_t& why) {
    Il2CppObject *g = nullptr, *d = DoorOf(gun, &g);
    if (!d) return why = DW_KIND, false;
    if (DoorHeld(d)) return why = DW_HAND, false;  // your own hand goes first
    const int seen = GetSeen(in), is = BoolAt(d, TD.open) ? 1 : 0;
    if (seen >= 0 && seen != is) {
        NLOG("%s: your friend %s its trapdoor, but you did just before: it stays (120)", NN(gun), is ? "opened" : "shut");
        out.u8((uint8_t)is);
        return true;
    }
    if (!HammerBack(g) && !(TD.past && TD.latchAt && BoolAt(d, TD.open))) return why = DW_HAMMER, false;
    for (size_t i = g_doors.size(); i-- > 0;)
        if (g_doors[i].id == gun.id) return why = DW_HAND, false;  // it's on its way
    const bool open = !BoolAt(d, TD.open);
    if (open) {
        BoolAt(d, TD.open) = true, FloatAt(d, TD.lever) = 1;
        BreechSound(d, TD.audio, RefAt(d, TD.tr));
    }
    g_doors.push_back({gun.id, open ? 1.f : 0.f, NowSec() + 1.0});
    out.u8(open);
    return true;
}
static bool DoorStep(DoorSwing& s, double now) {  // false: over
    NetItem* n = NetById(s.id);
    Il2CppObject *g = nullptr, *d = n && n->mine && n->heldLocal ? DoorOf(*n, &g) : nullptr;
    if (!d || DoorHeld(d)) return false;
    Il2CppObject* v = RefAt(d, TD.spin);
    const bool open = BoolAt(d, TD.open), fix = TD.past && TD.latchAt, atLatch = fix && s.to <= 0 && open && FloatAt(v, TD.pos) <= FloatAt(d, TD.latchAt) + 0.02f;
    if (atLatch && !HammerBack(g)) {
        NLOG("%s: your friend swung its trapdoor to: the hammer is down, it doesn't latch (120)", NN(*n));
        return false;
    }
    if (atLatch) BoolAt(d, TD.past) = false, FloatAt(v, TD.pos) = -0.001f;
    const bool there = s.to > 0 ? FloatAt(v, TD.pos) >= 0.97f : !open;
    if (there || now > s.until || (s.to > 0 && !open)) {
        NLOG("%s: your friend %s its trapdoor%s (120)", NN(*n), s.to > 0 ? "opened" : "shut", there ? "" : ", but something holds it");
        return false;
    }
    const float range = FloatAt(d, TD.range), need = fmaxf(FloatAt(d, TD.eject), FloatAt(d, TD.latch));
    const float speed = fminf(30.f, fmaxf(6.f, range > 1 ? 1.5f * need / range : 0.f));  // a second; over the ejector and the latch
    FloatAt(v, TD.vel) = s.to > 0 ? speed : -speed;
    return true;
}

// ==== your hand on theirs ====
static Vec3 g_doorFrom[2];
static void DoorLead(int hand, NetItem& n, Vec3 to, bool first, double now);  // partstate.inc: shown here at once
static bool DoorReach(NetItem& gun, Vec3 hand, PartSpot& s) {
    Il2CppObject *g = nullptr, *d = DoorOf(gun, &g);
    if (!d) return false;
    Il2CppObject *t = RefAt(d, TD.tr), *e = RefAt(d, TD.end), *gp = TD.grip ? RefAt(d, TD.grip) : nullptr;
    s.part = s.at = t, s.where = GetPos(t);
    if (UAlive(e) && Dist2(GetPos(e), hand) < Dist2(s.where, hand)) s.where = GetPos(e);
    if (UAlive(gp)) s.gp = gp;
    return true;
}
static void DoorHeldBy(NetItem& gun, PartHold& p, int hand, double now) {
    Vec3 to, from;
    if (!PartnerPull(p, hand, &to, &from)) return PartnerLetGo(hand);
    DoorLead(hand, gun, to, !p.user, now);
    const Vec3 at = InPose(ReadPose(KeyTransform(gun.key)), to);
    if (!p.user) return p.user = 1, g_doorFrom[hand] = at, void(0);
    if (PuppetHere(hand, gun.id)) return;  // that hand does it in their game
    if (p.user == 2 || Dist2(at, g_doorFrom[hand]) < 0.02f * 0.02f) return;  // once a hold
    p.user = 2;
    Wr w;
    PutSeen(w, gun.id, DoorSeen(gun.id));
    if (!PartnerAsk(kDoorWhat, gun, w.s)) PartnerLetGo(hand);
}
static void DoorAnswer(uint32_t, uint32_t gun, int result, uint8_t why, Rd& in) {
    NetItem* n = NetById(gun);
    const bool open = result == PA_YES && in.u8();
    NLOG("the trapdoor of your friend's %s: %s (120)", n ? NN(*n) : "rifle", result == PA_YES ? open ? "it opens" : "it shuts" : why == DW_HAMMER ? "its hammer has to be back first, as on your own" : "not now");
}
static void DoorLeft(NetItem*, PartHold&, int hand, int, double now) { HandOut(hand, now); }
static const int kDoorPart = PartnerAddPart({PH_TURN + 3, "trapdoor", "TRAPDOORHAND_OFF", DoorReach, nullptr, DoorHeldBy, DoorLeft, 0.08f, 0.5f});
static const int kDoorDo = PartnerAddWhat({kDoorWhat, "trapdoor", "TRAPDOORHAND_OFF", DoorDo, DoorAnswer});

static void StateFrame(double now);  // partstate.inc
static void PartMoreFrame(double now) {  // after PartnerFrame
    static uint32_t level = 0;
    const bool moved = level != g_netLevel;
    level = g_netLevel;
    for (size_t i = g_swings.size(); i-- > 0;)
        if (moved || !SwingStep(g_swings[i], now)) FreeHandle(g_swings[i].gun), g_swings.erase(g_swings.begin() + (long)i);
    for (size_t i = g_doors.size(); i-- > 0;)
        if (moved || !DoorStep(g_doors[i], now)) g_doors.erase(g_doors.begin() + (long)i);
    StateFrame(now);
}
