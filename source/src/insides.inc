// ==== what a friend's slide or bolt moves inside the gun, under your hand ====
// Your hand's slide or bolt is drawn at once (ShowRack, ShowBolt)
static struct {
    bool tried = false, hammer = false, lifter = false, striker = false;
    size_t bBarrel = 0, bCycles = 0, bType = 0, bRecoil = 0, bLifters = 0;                     // CyclicBolt
    size_t hSpring = 0, hPulled = 0;                                                           // CyclicBoltHandle
    size_t fHammer = 0, mTrs = 0, mRel = 0;                                                    // FireControlGroup, FCGHammer
    const MethodInfo *mHas = nullptr, *mMin = nullptr, *mSet = nullptr, *mLift = nullptr;
    size_t aTr = 0, aAt = 0;                                                                   // FireControlGroup.AnimationTransform
    size_t lTr = 0, lSplit = 0, lToF = 0, lToR = 0, lRear = 0, lFore = 0, lAnim = 0, lDone = 0; // MagazineCarrierLifter
    size_t sHammers = 0, sType = 0, sFrom = 0, sTo = 0, cOne = 0, cMany = 0, xTrs = 0, xCocked = 0;  // BoltAction, HammerCollection, Hammer
} INS;
struct PartLook { Vec3 lp = {}; Quat lq = {0, 0, 0, 1}; };
struct InsideArm {                   // a hammer or striker: all it moves
    std::vector<GcHandle> an;        // the AnimationTransforms
    std::vector<PartLook> theirs, mine;  // as last heard; as drawn from here
    PartLook rest;                   // the first one, all the way forward
    float at = 0;
    bool drawn = false;
};
struct Inside {
    GcHandle bolt = 0;
    double at = -1e9;
    std::vector<InsideArm> arms;
    std::vector<GcHandle> lifters;
    std::vector<float> fore;         // which curve each lifter is on: 0 the backwards one, 1 the forwards one
    float was = -1;
    GcHandle spring = 0;
    Vec3 full = {1, 1, 1};           // the spring's scale before
};
static std::vector<Inside> g_insides;
static bool InsidesOn() { return PieceOn("INSIDES_OFF"); }
static void InsidesResolve() {
    if (INS.tried || !il2cpp_class_from_name) return;
    INS.tried = true;
    auto mod = [](const char* n) { return FindClass("Footlong.FirearmModules", n); };
    Il2CppClass *B = mod("CyclicBolt"), *Hd = mod("CyclicBoltHandle"), *F = mod("FireControlGroup"), *Fh = mod("FireControlGroup/FCGHammer"), *A = mod("FireControlGroup/AnimationTransform");
    Il2CppClass *L = FindClass("Footlong", "MagazineCarrierLifter"), *S = mod("BoltAction"), *C = mod("HammerCollection"), *X = mod("Hammer");
    if (B) INS.bBarrel = FieldOff(B, "barrelPosNrm"), INS.bCycles = FieldOff(B, "cyclingBarrel"), INS.bType = FieldOff(B, "type"), INS.bRecoil = FieldOff(B, "recoilType"), INS.bLifters = FieldOff(B, "roundCarriers");
    if (Hd) INS.hSpring = FieldOff(Hd, "springAnimationTransform"), INS.hPulled = FieldOff(Hd, "springScalePulled");
    if (A) INS.aTr = FieldOff(A, "transform"), INS.aAt = FieldOff(A, "appliedPos"), INS.mSet = FindMethod(A, "SetPos", 1);
    const bool arm = INS.aTr && INS.aAt && INS.mSet && H.mGetLocalPos && H.mSetLocalPos && H.mGetLocalRot && H.mSetLocalRot;
    if (F) INS.fHammer = FieldOff(F, "hammer"), INS.mHas = FindMethod(F, "get_HasHammer", 0);
    if (Fh) INS.mTrs = FieldOff(Fh, "transforms"), INS.mRel = FieldOff(Fh, "boltRelativePositioning"), INS.mMin = FindMethod(Fh, "GetBoltRelativeMinHammerPos", 0);
    INS.hammer = arm && INS.fHammer && INS.mHas && INS.mTrs && INS.mRel && INS.mMin;
    if (L) {
        INS.lTr = FieldOff(L, "carrierTransform"), INS.lSplit = FieldOff(L, "hasSplitForwardRearAnimation"), INS.lToF = FieldOff(L, "transitionToForwards"), INS.lToR = FieldOff(L, "transitionToRearwards");
        INS.lRear = FieldOff(L, "_rearwardAnimation"), INS.lFore = FieldOff(L, "_forwardAnimation"), INS.lAnim = FieldOff(L, "animPosNrm"), INS.lDone = FieldOff(L, "animPosNrmApplied"), INS.mLift = FindMethod(L, "UpdateAnimation", 0);
        INS.lifter = INS.bLifters && INS.lTr && INS.lSplit && INS.lToF && INS.lToR && INS.lRear && INS.lFore && INS.lAnim && INS.lDone && INS.mLift;
    }
    if (S) INS.sHammers = FieldOff(S, "hammers"), INS.sType = FieldOff(S, "cockingType"), INS.sFrom = FieldOff(S, "cockOnUnlockPosStart"), INS.sTo = FieldOff(S, "cockOnUnlockPosEnd");
    if (C) INS.cOne = FieldOff(C, "_singleHammer"), INS.cMany = FieldOff(C, "_multiHammers");
    if (X) INS.xTrs = FieldOff(X, "_transforms"), INS.xCocked = FieldOff(X, "_cockedPos");
    INS.striker = arm && INS.sHammers && INS.sType && INS.sFrom && INS.sTo && INS.cOne && INS.cMany && INS.xTrs && INS.xCocked;
    LOG("inside a friend's gun, at once under your hand: barrel %s, spring %s, hammer %s, shell lifter %s, striker %s (120)", INS.bBarrel ? "yes" : "no", INS.hSpring && INS.hPulled ? "yes" : "no", INS.hammer ? "yes" : "no", INS.lifter ? "yes" : "no", INS.striker ? "yes" : "no");
}

static PartLook LookOf(Il2CppObject* t) {
    return {((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mGetLocalPos))(t, H.mGetLocalPos), ((Quat(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mGetLocalRot))(t, H.mGetLocalRot)};
}
static void PutLook(Il2CppObject* t, const PartLook& l) {
    ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mSetLocalPos))(t, l.lp, H.mSetLocalPos);
    ((void (*)(Il2CppObject*, Quat, const MethodInfo*))MethodPtr(H.mSetLocalRot))(t, l.lq, H.mSetLocalRot);
}
static float LooksApart(const PartLook& a, const PartLook& b) {  // a turn of a radian as much as 5 cm
    const float c = fminf(fabsf(a.lq.x * b.lq.x + a.lq.y * b.lq.y + a.lq.z * b.lq.z + a.lq.w * b.lq.w), 1.f);
    return sqrtf(Dist2(a.lp, b.lp)) + 0.1f * acosf(c);
}
static Il2CppObject* ArmTr(GcHandle an) { Il2CppObject *a = an ? il2cpp_gchandle_get_target(an) : nullptr, *t = a ? RefAt(a, INS.aTr) : nullptr; return UAlive(t) ? t : nullptr; }
static void ArmSet(InsideArm& m, float to) {  // drawn anew, and the copy's own scripts don't hear of it
    for (GcHandle g : m.an) {
        Il2CppObject* a = il2cpp_gchandle_get_target(g);
        if (!a || !ArmTr(g)) continue;
        const float was = FloatAt(a, INS.aAt);
        FloatAt(a, INS.aAt) = -9;
        void* v[1] = {&to};
        SafeCall(INS.mSet, a, v, "the hammer of a friend's gun");
        FloatAt(a, INS.aAt) = was;
    }
}
static void ArmAdd(Inside& in, void* trs) {
    InsideArm m;
    for (uint32_t i = 0, n = trs ? il2cpp_array_length(trs) : 0; i < n && i < 8; i++)
        if (Il2CppObject *a = (Il2CppObject*)ArrayAt(trs, i), *t = a ? RefAt(a, INS.aTr) : nullptr; UAlive(t)) m.an.push_back(il2cpp_gchandle_new(a, false)), m.theirs.push_back(LookOf(t));
    if (m.an.empty()) return;
    ArmSet(m, 0);
    m.rest = LookOf(ArmTr(m.an[0]));
    for (size_t i = 0; i < m.an.size(); i++) PutLook(ArmTr(m.an[i]), m.theirs[i]);
    m.mine = m.theirs;
    in.arms.push_back(std::move(m));
}
// It's shown where it's further back: as their game had it last, or as your bolt pushes it
static void ArmShow(InsideArm& m) {
    for (size_t i = 0; i < m.an.size(); i++) {
        Il2CppObject* t = ArmTr(m.an[i]);
        if (!t) return;
        const PartLook is = LookOf(t);
        if (!m.drawn || LooksApart(is, m.mine[i]) > 1e-4f) m.theirs[i] = is;  // their word has put it there since
    }
    ArmSet(m, m.at);
    m.drawn = true;
    const bool further = LooksApart(m.theirs[0], m.rest) > LooksApart(LookOf(ArmTr(m.an[0])), m.rest) + 1e-4f;
    for (size_t i = 0; i < m.an.size(); i++) {
        Il2CppObject* t = ArmTr(m.an[i]);
        if (further) PutLook(t, m.theirs[i]);
        m.mine[i] = LookOf(t);
    }
}
static void InsideEnd(Inside& in) {  // as their game has it
    for (auto& m : in.arms) {
        for (size_t i = 0; i < m.an.size(); i++) if (Il2CppObject* t = ArmTr(m.an[i]); t && m.drawn && LooksApart(LookOf(t), m.mine[i]) <= 1e-4f) PutLook(t, m.theirs[i]);
        for (GcHandle g : m.an) FreeHandle(g);
    }
    if (Il2CppObject* s = in.spring ? il2cpp_gchandle_get_target(in.spring) : nullptr; UAlive(s)) ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(U.mSetLocalScale))(s, in.full, U.mSetLocalScale);
    for (GcHandle g : in.lifters) FreeHandle(g);
    FreeHandle(in.bolt), FreeHandle(in.spring);
    in = Inside();
}
static Inside* InsideOf(Il2CppObject* bolt, double now, bool* fresh) {
    for (auto& i : g_insides) if (il2cpp_gchandle_get_target(i.bolt) == bolt) return i.at = now, &i;
    if (g_insides.size() >= 4) return nullptr;
    g_insides.emplace_back();
    Inside& in = g_insides.back();
    in.bolt = il2cpp_gchandle_new(bolt, false), in.at = now, *fresh = true;
    g_handSum.inside++;
    return &in;
}
static void InsidesFrame(double now) {  // after the slides and bolts were drawn: whatever wasn't is theirs again
    for (size_t i = 0; i < g_insides.size();) {
        if (now - g_insides[i].at < 0.05) { i++; continue; }
        InsideEnd(g_insides[i]);
        g_insides.erase(g_insides.begin() + i);
    }
}
static float KeysAt(void* arr, float x) {  // KnownComponentRelativePositioning.GetValue: pairs of a place and a value
    const int n = arr ? (int)il2cpp_array_length(arr) : 0;
    const float* k = n ? (const float*)((char*)arr + 0x20) : nullptr;
    if (n < 2) return n ? k[1] : 0;
    int at = 0;
    for (int i = 0; i < n - 1; i++) if (k[2 * i] < x) at = i;
    const float a = k[2 * at], b = k[2 * at + 2], t = a == b ? 0 : Unit01((x - a) / (b - a));
    return k[2 * at + 1] + (k[2 * at + 3] - k[2 * at + 1]) * t;
}
static float RangeAt(const float* r, float x, bool up) { return r[0] == r[1] ? (up ? x >= r[0] : x > r[0]) ? 1.f : 0.f : Unit01((x - r[0]) / (r[1] - r[0])); }

// The bolt stands at `pull` just now (its posNrm says so, while this runs)
static void InsidesBySlide(Il2CppObject* h, Il2CppObject* b, float pull, double now) {
    InsidesResolve();
    if (!InsidesOn()) return;
    bool fresh = false;
    Inside* in = InsideOf(b, now, &fresh);
    if (!in) return;
    if (fresh) {
        Il2CppObject *f = RefAt(h, RK.hGun), *g = INS.hammer && SF.gFcg && UAlive(f) ? RefAt(f, SF.gFcg) : nullptr, *m = g && BoxedBool(SafeInvoke(INS.mHas, g, nullptr, "has it a hammer")) ? RefAt(g, INS.fHammer) : nullptr;
        if (m && RefAt(m, INS.mRel)) ArmAdd(*in, RefAt(m, INS.mTrs));
        void* list = INS.lifter ? RefAt(b, INS.bLifters) : nullptr;
        int n = 0;
        if (list) ListAt((Il2CppObject*)list, 0, &n);
        for (int i = 0; i < n && i < 4; i++) {
            Il2CppObject* l = ListAt((Il2CppObject*)list, i, &n);
            if (UAlive(l) && UAlive(RefAt(l, INS.lTr))) in->lifters.push_back(il2cpp_gchandle_new(l, false)), in->fore.push_back(pull > 0.5f ? 1.f : 0.f);
        }
        Il2CppObject* s = INS.hSpring && INS.hPulled && H.mGetLocalScale && U.mSetLocalScale ? RefAt(h, INS.hSpring) : nullptr;
        if (UAlive(s)) in->spring = il2cpp_gchandle_new(s, false), in->full = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mGetLocalScale))(s, H.mGetLocalScale);
        in->was = pull;
    }
    if (!in->arms.empty()) {
        Il2CppObject *f = RefAt(h, RK.hGun), *g = UAlive(f) ? RefAt(f, SF.gFcg) : nullptr, *m = g ? RefAt(g, INS.fHammer) : nullptr;
        const float least = m ? BoxedFloat(SafeInvoke(INS.mMin, m, nullptr, "where the bolt has the hammer")) : 0;
        InsideArm& a = in->arms[0];
        if (SaneF(least)) a.at = fmaxf(a.at, Unit01(least));  // its sear keeps it back
        if (a.at > 0) ArmShow(a);
    }
    for (size_t i = 0; i < in->lifters.size(); i++) {
        Il2CppObject* l = il2cpp_gchandle_get_target(in->lifters[i]);
        if (!UAlive(l) || !UAlive(RefAt(l, INS.lTr))) continue;
        float to = KeysAt(RefAt(l, INS.lRear), pull), &fore = in->fore[i];
        if (BoolAt(l, INS.lSplit)) {
            if (pull >= in->was && fore != 1) fore = RangeAt((float*)((char*)l + INS.lToF), pull, true);
            if (pull <= in->was && fore != 0) fore = RangeAt((float*)((char*)l + INS.lToR), pull, false);
            to += (KeysAt(RefAt(l, INS.lFore), pull) - to) * Unit01(fore);
        }
        if (!SaneF(to)) continue;
        float &at = FloatAt(l, INS.lAnim), &done = FloatAt(l, INS.lDone);
        const float at0 = at, done0 = done;
        at = to, done = -9;
        SafeCall(INS.mLift, l, nullptr, "the shell lifter of a friend's gun");
        at = at0, done = done0;
    }
    in->was = pull;
    if (Il2CppObject* s = in->spring ? il2cpp_gchandle_get_target(in->spring) : nullptr; UAlive(s)) {
        const float most = FloatAt(h, RK.hMax), t = most > 0 ? Unit01(pull * FloatAt(b, RK.bLen) * 1000 / most) : 0;
        const Vec3 p = *(Vec3*)((char*)h + INS.hPulled);
        ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(U.mSetLocalScale))(s, {1 + (p.x - 1) * t, 1 + (p.y - 1) * t, 1 + (p.z - 1) * t}, U.mSetLocalScale);
    }
}
// Does the barrel stand where the bolt does?
static bool BarrelRides(Il2CppObject* b) {
    InsidesResolve();
    if (!INS.bBarrel || !INS.bCycles || !INS.bType || !INS.bRecoil || !InsidesOn()) return false;
    return !BoolAt(b, INS.bCycles) || !(*(uint32_t*)((char*)b + INS.bType) & 0x10000000u) || *(uint32_t*)((char*)b + INS.bRecoil) >> 1 != 0x30000001u;
}
static size_t BarrelPosAt() { return INS.bBarrel; }
static void InsidesByBolt(Il2CppObject* b, float lift, double now) {
    InsidesResolve();
    if (!INS.striker || !InsidesOn() || *(int*)((char*)b + INS.sType) != 0) return;
    bool fresh = false;
    Inside* in = InsideOf(b, now, &fresh);
    Il2CppObject* c = in ? RefAt(b, INS.sHammers) : nullptr;
    if (!c) return;
    void* many = RefAt(c, INS.cMany);
    const uint32_t n = many ? il2cpp_array_length(many) : 0;
    auto one = [&](uint32_t i) { return n ? (Il2CppObject*)ArrayAt(many, i) : RefAt(c, INS.cOne); };
    if (fresh) for (uint32_t i = 0; i < (n ? n : 1) && i < 2; i++) if (Il2CppObject* x = one(i)) ArmAdd(*in, RefAt(x, INS.xTrs));
    const float from = FloatAt(b, INS.sFrom), to = FloatAt(b, INS.sTo), at = from == to ? 0 : Unit01((lift - from) / (to - from));
    for (size_t i = 0; i < in->arms.size() && i < (n ? n : 1); i++) {
        Il2CppObject* x = one((uint32_t)i);
        const float cocked = x ? FloatAt(x, INS.xCocked) : 1;
        InsideArm& a = in->arms[i];
        a.at = fmaxf(at, a.at >= cocked ? cocked : 0);
        if (a.at > 0 || a.drawn) ArmShow(a);
    }
}
// ==== your hand on a bolt action's cocking knob (0.71) ====
static struct { size_t gp = 0, vec = 0, has[2] = {}, at[3] = {}; bool tried = false; } g_knobAt;
static struct { GcHandle gp = 0, bolt = 0; uint32_t gun = 0; int which = -1; Vec3 spot = {}; float x = 0; double until = 0; bool held = false; } g_knobHand[2];
static Il2CppObject* KnobOf(Il2CppObject* b, int i) {
    Il2CppObject* c = b ? RefAt(b, INS.sHammers) : nullptr;
    void* many = c ? RefAt(c, INS.cMany) : nullptr;
    const int n = many ? (int)il2cpp_array_length(many) : 0;
    return !c || i >= (n ? n : 1) ? nullptr : n ? (Il2CppObject*)ArrayAt(many, (uint32_t)i) : RefAt(c, INS.cOne);
}
static void KnobShow(Il2CppObject* b, int which, float x, double now) {
    bool fresh = false;
    Inside* in = InsideOf(b, now, &fresh);
    if (!in) return;
    if (fresh) for (int i = 0; i < 2; i++) if (Il2CppObject* h = KnobOf(b, i)) ArmAdd(*in, RefAt(h, INS.xTrs));
    if (which >= (int)in->arms.size()) return;
    in->arms[which].at = x;
    ArmShow(in->arms[which]);  // it's shown where it's further back: cocked already, it stays
}
// A hammer in a hand goes by notches, not evenly
static float HammerStep(float x, float from, float to) {
    if (to == from) return to;
    const float t = Unit01((Unit01((x - from) / (to - from)) - 0.3f) / 0.7f);
    return from + (to - from) * t * t;
}
static float HammerFeel(Il2CppObject* h, float x, const size_t has[2], const size_t at[3]) {  // has: a safe place, half cock; at: those two, and cocked
    if (!h || !has[0] || !has[1] || !at[0] || !at[1] || !at[2] || !PieceOn("HAMMERFEEL_OFF")) return x;
    float from = 0;
    for (int i = 0; i < 3; i++) {
        if (i < 2 && !BoolAt(h, has[i])) continue;
        const float to = FloatAt(h, at[i]);
        if (x < to) return HammerStep(x, from, to);
        from = to;
    }
    return x;
}
static void KnobHeld(NetItem& gun, Il2CppObject* gp, int hand, double now) {  // every picture your hand is on a grab point of theirs
    auto& k = g_knobHand[hand];
    Il2CppObject* g = BoltGunOf(gun);
    if (!UAlive(g) || !UAlive(gp) || !PieceOn("KNOBHAND_OFF")) return;
    InsidesResolve();
    if (!g_knobAt.tried) {
        g_knobAt.tried = true;
        if (Il2CppClass* X = FindClass("Footlong.FirearmModules", "Hammer")) g_knobAt.gp = FieldOff(X, "_grabPoint"), g_knobAt.vec = FieldOff(X, "_cockVector"),
            g_knobAt.has[0] = FieldOff(X, "_hasSafePos"), g_knobAt.has[1] = FieldOff(X, "_hasHalfCock"), g_knobAt.at[0] = FieldOff(X, "_safePos"), g_knobAt.at[1] = FieldOff(X, "_halfCockPos"), g_knobAt.at[2] = FieldOff(X, "_cockedPos");
        LOG("the cocking knob of a friend's rifle goes with your hand at once: %s (120)", INS.striker && g_knobAt.gp && g_knobAt.vec ? "yes" : "no, something wasn't found");
    }
    if (!INS.striker || !g_knobAt.gp || !g_knobAt.vec) return;
    const Pose at = ReadPose(KeyTransform(gun.key));
    const Vec3 is = InPose(at, HeldPos(PartnerHandPose(hand)));
    if (!k.gp || il2cpp_gchandle_get_target(k.gp) != gp || k.gun != gun.id || !k.held) {
        Il2CppObject* b = BoltOfGun(g);
        FreeHandle(k.gp), FreeHandle(k.bolt);
        k = {}, k.gun = gun.id, k.gp = il2cpp_gchandle_new(gp, false), k.held = true, k.spot = is, k.until = now + 0.1;
        for (int i = 0; i < 2; i++) if (Il2CppObject* h = KnobOf(b, i)) if (RefAt(h, g_knobAt.gp) == gp) k.which = i, k.bolt = il2cpp_gchandle_new(b, false);
    }
    Il2CppObject *b = k.bolt ? il2cpp_gchandle_get_target(k.bolt) : nullptr, *h = k.which >= 0 ? KnobOf(b, k.which) : nullptr;
    if (!h) return void(k.until = now + 0.1);
    const Vec3 way = *(Vec3*)((char*)h + g_knobAt.vec);
    const float l = VDot(way, way);
    if (!(l > 1e-8f)) return;
    const float cocked = FloatAt(h, INS.xCocked), x = HammerFeel(h, Unit01(VDot(VAdd(is, k.spot, -1.f), way) / l), g_knobAt.has, g_knobAt.at);
    k.x = k.x >= cocked ? fmaxf(x, cocked) : x, k.until = now + 0.1;  // its sear has it
    KnobShow(b, k.which, k.x, now);
}
static void KnobFrame(double now) {  // after the holds: let go of
    for (auto& k : g_knobHand) {
        if (!k.gp || now < k.until - 0.08) continue;
        Il2CppObject *b = k.bolt ? il2cpp_gchandle_get_target(k.bolt) : nullptr, *h = k.which >= 0 ? KnobOf(b, k.which) : nullptr;
        if (k.held) k.held = false, k.until = now + (h && k.x >= FloatAt(h, INS.xCocked) ? LeadWait() : 0);
        if (h && now < k.until) { KnobShow(b, k.which, FloatAt(h, INS.xCocked), now); continue; }
        FreeHandle(k.gp), FreeHandle(k.bolt), k = {};
    }
}
// ==== the recoil spring while they work the gun themselves ====
// Their word tells where parts are and how they're turned, never a scale
struct TheirSpring { uint32_t id = 0; GcHandle h = 0, b = 0, s = 0; Vec3 full = {1, 1, 1}; double look = 0; bool off = false; };
static TheirSpring g_theirSprings[6];
static void SpringFree(TheirSpring& t) {
    if (Il2CppObject* s = t.off && t.s ? il2cpp_gchandle_get_target(t.s) : nullptr; UAlive(s)) ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(U.mSetLocalScale))(s, t.full, U.mSetLocalScale);
    FreeHandle(t.h), FreeHandle(t.b), FreeHandle(t.s);
    t = {};
}
static void TheirSprings(double now) {
    if (!INS.hSpring || !INS.hPulled || !H.mGetLocalScale || !U.mSetLocalScale || !InsidesOn() || !PieceOn("INSIDESPRING_OFF")) return;
    for (auto& t : g_theirSprings) {
        if (!t.id) continue;
        NetItem* n = NetById(t.id);
        Il2CppObject *h = il2cpp_gchandle_get_target(t.h), *b = il2cpp_gchandle_get_target(t.b), *s = il2cpp_gchandle_get_target(t.s);
        if (!n || !GunInTheirHand(*n) || !UAlive(h) || !b || !UAlive(s) || Dist2(GetPos(KeyTransform(n->key)), g_myHeadPos) > 4.f * 4.f) { SpringFree(t); continue; }
        bool mine = false;
        for (auto& i : g_insides) mine |= il2cpp_gchandle_get_target(i.bolt) == b;
        if (mine) { t.off = false; continue; }
        const RackView v = ViewOf(h, b);
        float pull = 0;
        if (!v.tr || !AnimPos(v.anim, v.dir, FloatAt(b, RK.bLen), LocalPos(v.tr), &pull)) continue;
        const float most = FloatAt(h, RK.hMax), k = most > 0 ? Unit01(pull * FloatAt(b, RK.bLen) * 1000 / most) : 0;
        if (k < 0.01f && !t.off) continue;
        const Vec3 p = *(Vec3*)((char*)h + INS.hPulled);
        ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(U.mSetLocalScale))(s, {t.full.x * (1 + (p.x - 1) * k), t.full.y * (1 + (p.y - 1) * k), t.full.z * (1 + (p.z - 1) * k)}, U.mSetLocalScale);
        t.off = k >= 0.01f;
    }
    static double next = 0;
    if (now < next) return;
    next = now + 0.3;
    for (auto& n : g_net) {  // one gun is looked through at a time
        if (!GunInTheirHand(n) || Dist2(GetPos(KeyTransform(n.key)), g_myHeadPos) > 3.f * 3.f) continue;
        static std::unordered_map<uint32_t, double> none;  // it has no such spring
        TheirSpring* free = nullptr;
        bool had = none.count(n.id) && now < none[n.id];
        for (auto& t : g_theirSprings) had |= t.id == n.id, free = !t.id ? &t : free;
        if (had || !free) continue;
        void* arr = HandlesOf(n);
        for (int i = 0; arr && i < 4; i++) {
            Il2CppObject *h = HandleAt(arr, i), *b = h ? BoltOfHandle(h) : nullptr, *s = b ? RefAt(h, INS.hSpring) : nullptr;
            if (!UAlive(s)) continue;
            free->id = n.id, free->h = il2cpp_gchandle_new(h, false), free->b = il2cpp_gchandle_new(b, false), free->s = il2cpp_gchandle_new(s, false);
            free->full = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mGetLocalScale))(s, H.mGetLocalScale);
            break;
        }
        if (!free->id) { if (none.size() > 200) none.clear(); none[n.id] = now + 20; }
        break;
    }
}
