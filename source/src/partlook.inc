// ==== your hand on their stock or folding sight, seen at once (120, point 11) ====
// Their game moves it

static struct {
    bool tried = false, stock = false, sight = false;
    size_t input = 0, ref = 0, gps = 0, tr = 0, axis = 0, length = 0, steps = 0, fixed = 0, snaps = 0, start = 0;  // AdjustableStock
    size_t point = 0, time = 0;                                                                                     // FoldingSight
    const MethodInfo* draw = nullptr;
    bool fold = false, worked[3] = {};
    size_t fGps = 0, fTr = 0, fTurn = 0, fLocks = 0, fStart = 0, lPos = 0, lMargin = 0, lManual = 0;                // FoldingStock, its LockingPosition
    const MethodInfo *fDraw = nullptr, *add = nullptr, *clear = nullptr;                                             // List<InteractionHand>
    size_t wGps[3] = {};                                                                                            // TangentSight, lever, ring
} PL;
static const int kWorked[3] = {SK_TANGENT, SK_PRISM, SK_WHEEL};
static void (*orig_Worked[3])(Il2CppObject*, const MethodInfo*) = {};
static bool PartLookOn() {
    static const bool off = TEST_SWITCH("PARTLOOK_OFF");
    return !off;
}
// ==== the three whose own script does it ====
struct Working { Pin o, gp, list; int hand = 0, kind = 0, index = 0; uint32_t gun = 0, frame = 0; bool holds = false, no = false; double left = -1; };  // no: their game has it elsewhere; not again with this hold
static Working g_working[2];
static bool PartWorked(int kind) {
    static const bool off = TEST_SWITCH("PARTWORK_OFF");
    for (int i = 0; i < 3; i++) if (kWorked[i] == kind) return !off && PartLookOn() && PL.worked[i];
    return false;
}
static bool WorkOn(Il2CppObject* list, Il2CppObject* ih) {
    if (!PL.add) PL.add = FindMethod(il2cpp_object_get_class(list), "Add", 1), PL.clear = FindMethod(il2cpp_object_get_class(list), "Clear", 0);
    void* a[1] = {ih};
    return PL.add && PL.clear && SafeCall(PL.add, list, a, "your hand on a part of their gun");
}
static void WorkOff(Pin& list) {
    if (Il2CppObject* l = list) SafeCall(PL.clear, l, nullptr, "your hand off a part of their gun");
    list = nullptr;
}
template <int I> static void hk_Worked(Il2CppObject* self, const MethodInfo* mi) {
    for (auto& w : g_working) {
        if (!w.holds || w.no || !(w.o == self) || LH.no - w.frame > 1 || !UAlive(w.gp) || !UAlive(g_netPlayer)) continue;
        Il2CppObject *list = RefAt(w.gp, PU.gpHands), *ih = HandOf(g_netPlayer, w.hand);
        int n = 0;
        ListAt(list, 0, &n);
        if (!list || n || !UAlive(ih)) break;
        w.list = list;
        if (!WorkOn(list, ih)) { w.list = nullptr; break; }
        orig_Worked[I](self, mi);
        WorkOff(w.list);
        return;
    }
    orig_Worked[I](self, mi);
}
static void PartLookResolve() {
    if (PL.tried) return;
    PL.tried = true;
    if (Il2CppClass* C = FindClass("Footlong", "AdjustableStock")) {
        PL.input = FieldOff(C, "_inputType"), PL.ref = FieldOff(C, "_referenceSpaceTransform"), PL.gps = FieldOff(C, "_grabPoints"), PL.tr = FieldOff(C, "_stockTransform");
        PL.axis = FieldOff(C, "_stockAxis"), PL.length = FieldOff(C, "_totalPullLength"), PL.steps = FieldOff(C, "_stockPositionSteps"), PL.fixed = FieldOff(C, "_useFixedSteps");
        PL.snaps = FieldOff(C, "_snapsToNearestStep"), PL.start = FieldOff(C, "_collapsibleStockStartPose");
        PL.stock = PL.input && PL.ref && PL.gps && PL.tr && PL.axis && PL.length && PL.steps && PL.fixed && PL.snaps && PL.start;
    }
    if (Il2CppClass* C = FindClass("Footlong", "FoldingSight")) {
        PL.point = FieldOff(C, "sightGrabPoint"), PL.time = FieldOff(C, "sightFoldingTime"), PL.draw = FindMethod(C, "UpdateTransforms", 0);
        PL.sight = PL.point && PL.time && PL.draw;
    }
    if (Il2CppClass* C = FindClass("Footlong", "FoldingStock")) {
        PL.fGps = FieldOff(C, "_grabPoints"), PL.fTr = FieldOff(C, "_stockTransform"), PL.fTurn = FieldOff(C, "_stockRotation"), PL.fLocks = FieldOff(C, "_lockingPositions"), PL.fStart = FieldOff(C, "_stockStartRot");
        if (Il2CppClass* L = FindClass("Footlong", "FoldingStock/LockingPosition")) PL.lPos = FieldOff(L, "Position"), PL.lMargin = FieldOff(L, "Margin"), PL.lManual = FieldOff(L, "RequiresManualUnlock");
        PL.fDraw = FindMethod(C, "UpdateState", 0);
        PL.fold = PST.k[SK_FOLD].ok && PL.fGps && PL.fTr && PL.fTurn && PL.fLocks && PL.fStart && PL.lPos && PL.lMargin && PL.lManual && PL.fDraw;
    }
    static const struct { const char *cls, *gp; } w[3] = {{"TangentSight", "zeroGrabPoint"}, {"ScopeRotatingPrismLever", "leverGrabPoints"}, {"ScopeMagnificationWheel", "grabPoints"}};
    static void (*const hooks[3])(Il2CppObject*, const MethodInfo*) = {hk_Worked<0>, hk_Worked<1>, hk_Worked<2>};
    for (int i = 0; i < 3; i++) {
        Il2CppClass* C = FindClass("Footlong", w[i].cls);
        const MethodInfo* m = C ? FindMethod(C, "Update", 0) : nullptr;
        PL.wGps[i] = C ? FieldOff(C, w[i].gp) : 0;
        if (PST.k[kWorked[i]].ok && PL.wGps[i] && m && MethodPtr(m)) SwapMethodPtr(m, (void*)hooks[i], (void**)&orig_Worked[i]), PL.worked[i] = orig_Worked[i] != nullptr;
    }
    LOG("your hand on their folding stock: %s; tangent sight, scope's lever, scope's ring: %d of 3 (120)", PL.fold ? "seen at once" : "missing", PL.worked[0] + PL.worked[1] + PL.worked[2]);
    LOG("your hand on their stock: %s, on their folding sight: %s (120)", !PL.stock ? "missing" : PartLookOn() ? "seen at once" : "switched off", !PL.sight ? "missing" : PartLookOn() ? "seen at once" : "switched off");
}
static bool PartLooked(int kind) { return PartLookOn() && ((kind == SK_STOCK && PL.stock) || (kind == SK_SIGHT && PL.sight) || (kind == SK_FOLD && PL.fold)); }
static void PartDraw(int kind, Il2CppObject* o, float v) {
    if (kind == SK_SIGHT) {  // both numbers the same: its Update leaves it alone
        FloatAt(o, PST.k[SK_SIGHT].off[0]) = FloatAt(o, PST.k[SK_SIGHT].off[1]) = v;
        SafeCall(PL.draw, o, nullptr, "showing a folding sight");
        return;
    }
    if (kind == SK_FOLD) {
        Il2CppObject* sim = RefAt(o, PST.k[SK_FOLD].via[0]);
        if (!sim) return;
        FloatAt(sim, PST.k[SK_FOLD].off[0]) = v;
        SafeCall(PL.fDraw, o, nullptr, "showing a folding stock");
        return;
    }
    Il2CppObject* t = RefAt(o, PL.tr);
    if (!UAlive(t)) return;
    const Vec3 at = *(Vec3*)((char*)o + PL.start), axis = *(Vec3*)((char*)o + PL.axis);
    ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mSetLocalPos))(t, {at.x + axis.x * v, at.y + axis.y * v, at.z + axis.z * v}, H.mSetLocalPos);
}

struct MyLook {
    uint32_t gun = 0;
    int kind = 0, index = 0;
    bool pulls = false, key = true, goes = false, free = false;
    Vec3 at = {};                         // a folding stock: the hand, a frame ago
    float hand = 0, was = 0;              // where hand and stock were when the button went down
    float from = 0, to = 0, secs = 0;     // on its way by itself (goes)
    float scale = 1;
    double since = -1e9;
    bool springs = false;                 // a folding stock on its way back to the catch it's near (to), let go of
    float margin = 1, whole = 1;
    double step = 0;
};
static MyLook g_myLook[2];
static bool PartIsOn(int kind, Il2CppObject* o, Il2CppObject* gp) {  // is that grab point the one that works it
    if (kind == SK_SIGHT) return RefAt(o, PL.point) == gp;
    if (kind == SK_TANGENT) return RefAt(o, PL.wGps[0]) == gp;
    void* all = RefAt(o, kind == SK_FOLD ? PL.fGps : kind == SK_PRISM ? PL.wGps[1] : kind == SK_WHEEL ? PL.wGps[2] : PL.gps);
    const size_t step = kind == SK_FOLD ? 0x18 : kind == SK_PRISM ? 0x10 : 8;  // structs that begin with their grab point
    for (uint32_t i = 0, c = all ? il2cpp_array_length(all) : 0; i < c && i < 8; i++) if (*(Il2CppObject**)((char*)all + 0x20 + i * step) == gp) return true;
    return false;
}
static float LeadOr(uint32_t gun, int kind, int index, float theirs) {  // as it's shown just now
    for (auto& l : g_myLead) if (l.gun == gun && l.kind == kind && l.index == index && !l.gave) return l.v;
    return theirs;
}
static float StockStep(Il2CppObject* o, float v) {  // where it goes when it's let go
    void* all = *(bool*)((char*)o + PL.fixed) && *(bool*)((char*)o + PL.snaps) ? RefAt(o, PL.steps) : nullptr;
    float best = v, d = 1e9f;
    for (uint32_t i = 0, c = all ? il2cpp_array_length(all) : 0; i < c && i < 32; i++)
        if (const float s = ((float*)((char*)all + 0x20))[i]; fabsf(s - v) < d) best = s, d = fabsf(s - v);
    return best;
}
// A stock on its hinge
static Vec3 FoldFrom(Il2CppObject* o, int h) {
    Il2CppObject *ih = PST.mTip && g_netPlayer && PieceOn("FOLDREF_OFF") ? HandOf(g_netPlayer, h) : nullptr, *gp = g_partHold[h].gp ? il2cpp_gchandle_get_target(g_partHold[h].gp) : nullptr;
    void* all = UAlive(ih) && gp ? RefAt(o, PL.fGps) : nullptr;
    for (uint32_t i = 0, c = all ? il2cpp_array_length(all) : 0; i < c && i < 8; i++) {
        char* e = (char*)all + 0x20 + i * 0x18;
        if (*(Il2CppObject**)e != gp) continue;
        void* a[1] = {e + 8};
        if (Il2CppObject* t = SafeInvoke(PST.mTip, ih, a, "a hand's reference point"); UAlive(t)) return GetPos(t);
    }
    return PosOf(PartnerHandPose(h));
}
static bool FoldHand(Il2CppObject* o, int h, Vec3* at, Vec3* axis, float* whole) {
    Il2CppObject *t = RefAt(o, PL.fTr), *up = UAlive(t) && H.mGetParent ? CallObj0(H.mGetParent, t) : nullptr;
    const Vec3 turn = *(Vec3*)((char*)o + PL.fTurn);
    *whole = VLen(turn);
    if (!UAlive(up) || !(*whole > 1 && *whole < 720)) return false;
    const Pose hinge = {GetPos(t).x, GetPos(t).y, GetPos(t).z, GetRot(up).x, GetRot(up).y, GetRot(up).z, GetRot(up).w};
    *axis = QRot(*(Quat*)((char*)o + PL.fStart), {turn.x / *whole, turn.y / *whole, turn.z / *whole});
    *at = InPose(hinge, FoldFrom(o, h));
    return true;
}
static float TurnAbout(Vec3 a, Vec3 b, Vec3 axis) {  // degrees from a to b
    const float da = VDot(a, axis), db = VDot(b, axis);
    a = {a.x - axis.x * da, a.y - axis.y * da, a.z - axis.z * da}, b = {b.x - axis.x * db, b.y - axis.y * db, b.z - axis.z * db};
    const Vec3 x = {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
    return VDot(a, a) < 1e-5f || VDot(b, b) < 1e-5f ? 0.f : atan2f(VDot(x, axis), VDot(a, b)) * 57.29578f;
}
static bool FoldLocked(Il2CppObject* o, float v, float whole, float* nearest) {  // does it sit in a place that has to be unlocked?
    void* all = RefAt(o, PL.fLocks);
    float d = 1e9f;
    bool locked = false;
    for (uint32_t i = 0, c = all ? il2cpp_array_length(all) : 0; i < c && i < 8; i++) {
        Il2CppObject* l = (Il2CppObject*)ArrayAt(all, i);
        if (!l || !(fabsf(FloatAt(l, PL.lPos) - v) < d)) continue;
        d = fabsf(FloatAt(l, PL.lPos) - v), *nearest = FloatAt(l, PL.lPos);
        locked = d * whole <= fmaxf(FloatAt(l, PL.lMargin), 0.5f) && *(bool*)((char*)l + PL.lManual);
    }
    return locked;
}
// Let go of near one of its places a folding stock goes there by itself
static float FoldSpring(float from, float to, float whole, float margin, float dt) {
    const float d = fabsf(to - from), by = 180.f / whole * (1.f - 0.5f * fminf(1.f, margin > 0.01f ? d * whole / margin : 1.f)) * dt;
    return d <= by ? to : from + (to > from ? by : -by);
}
static bool FoldCatch(Il2CppObject* o, float v, float whole, float* to, float* margin) {  // the place it goes to from here, if any
    void* all = RefAt(o, PL.fLocks);
    float d = 1e9f;
    for (uint32_t i = 0, c = all ? il2cpp_array_length(all) : 0; i < c && i < 8; i++) {
        Il2CppObject* l = (Il2CppObject*)ArrayAt(all, i);
        const float off = l ? fabsf(FloatAt(l, PL.lPos) - v) : 1e9f;
        if (l && off < d && off * whole <= FloatAt(l, PL.lMargin)) d = off, *to = FloatAt(l, PL.lPos), *margin = FloatAt(l, PL.lMargin);
    }
    return d < 1e8f;
}
static void FoldLetGo(int h, MyLook& l, double now) {  // every picture
    if (l.kind != SK_FOLD || !PieceOn("FOLDBACK_OFF")) return;
    if (l.pulls && now - l.since > 0.03) {  // your hand was on it a moment ago
        l.pulls = l.free = false;
        auto f = g_state.find(l.gun);
        Il2CppObject* o = nullptr;
        if (f != g_state.end()) for (auto& s : f->second.parts) if (s.kind == SK_FOLD && s.index == l.index) o = StateObj(s);
        l.whole = o ? VLen(*(Vec3*)((char*)o + PL.fTurn)) : 0;
        l.springs = l.whole > 1 && l.whole < 720 && FoldCatch(o, l.from, l.whole, &l.to, &l.margin) && fabsf(l.to - l.from) > 1e-4f, l.step = now;
    }
    if (!l.springs) return;
    NetItem* n = NetById(l.gun);
    if (!n || n->mine) return void(l = MyLook());
    l.from = FoldSpring(l.from, l.to, l.whole, l.margin, (float)fmin(now - l.step, 0.05)), l.step = now;
    LeadSet(h, l.gun, SK_FOLD, l.index, l.from, StateTheirs(l.gun, SK_FOLD, l.index), 1, now);
    if (l.from == l.to) l.springs = false;
}
static void PartGoes(MyLook& l, float from, float to, float secs, double now) { l.goes = true, l.from = from, l.to = to, l.secs = secs, l.since = now; }
static void PartLookHeld(NetItem& gun, PartHold& p, int h, double now) {  // every frame your hand is a real one on their gun
    auto f = PartLookOn() ? g_state.find(gun.id) : g_state.end();
    Il2CppObject* gp = p.gp ? il2cpp_gchandle_get_target(p.gp) : nullptr;
    if (f == g_state.end() || !UAlive(gp)) return;
    for (auto& s : f->second.parts) {
        Il2CppObject* o = PartLooked(s.kind) || PartWorked(s.kind) ? StateObj(s) : nullptr;
        if (!o || !PartIsOn(s.kind, o, gp)) continue;
        if (PartWorked(s.kind)) {
            Working& w = g_working[h];
            if (!w.holds || !(w.o == o)) {
                w.no = false;
                static int logs = 0;
                if (LogMore(logs, 20)) NLOG("your hand works the %s of your friend's %s: seen here at once, by its own script (120)", PST.k[s.kind].name, NN(gun));
            }
            w.o = o, w.gp = gp, w.hand = h, w.kind = s.kind, w.index = s.index, w.gun = gun.id, w.frame = LH.no, w.holds = true, w.left = -1;
            return;
        }
        MyLook& l = g_myLook[h];
        if (l.gun != gun.id || l.kind != s.kind || l.index != s.index) l = MyLook(), l.gun = gun.id, l.kind = s.kind, l.index = s.index;
        const float theirs = StateTheirs(gun.id, s.kind, s.index);
        if (s.kind == SK_SIGHT) {
            const bool key = HandButton(h, 1, now), pushed = key && !l.key;
            l.key = key;
            if (!pushed) return;
            const float is = LeadOr(gun.id, s.kind, s.index, theirs), secs = FloatAt(o, PL.time), to = (l.goes ? l.to : is) > 0.5f ? 0.f : 1.f;
            l.scale = 1;
            return PartGoes(l, is, to, std::isfinite(secs) && secs > 0 && secs < 3 ? secs * fabsf(to - is) : 0, now);
        }
        if (s.kind == SK_FOLD) {
            Vec3 at, axis;
            float whole, rest = 0;
            if (!FoldHand(o, h, &at, &axis, &whole)) return;
            if (now - l.since > 0.1 || l.springs) l.pulls = l.free = l.springs = false;  // a new hold
            l.since = now;
            const float is = l.pulls ? l.from : LeadOr(gun.id, s.kind, s.index, theirs);
            const bool shut = FoldLocked(o, is, whole, &rest) && !HandButton(h, 0, now) && !HandButton(h, 1, now) && !l.free;
            const float by = l.pulls ? TurnAbout(l.at, at, axis) / whole : 0;
            l.free = !shut && (l.free || fabsf(is - rest) * whole < 3);  // once unlocked it goes on, also when the button is let go
            if (l.free && fabsf(is - rest) * whole >= 3) l.free = false;
            l.at = at, l.pulls = true, l.scale = 1;
            LeadSet(h, gun.id, s.kind, s.index, l.from = shut ? is : fmaxf(0.f, fminf(1.f, is + by)), theirs, 1, now);
            return;
        }
        const int how = *(int*)((char*)o + PL.input);
        const bool pulls = how == 0 ? HandButton(h, 0, now) || HandButton(h, 1, now) : how == 1 && HandButton(h, 4, now) && HandButton(h, 5, now);
        Il2CppObject* ref = RefAt(o, PL.ref);
        const float most = FloatAt(o, PL.length);
        if (!UAlive(ref) || !(most > 0.001f && most < 2)) return;
        l.scale = most;
        const float x = VDot(InPose(ReadPose(ref), PosOf(PartnerHandPose(h))), *(Vec3*)((char*)o + PL.axis));
        if (pulls) {
            if (!l.pulls) l.hand = x, l.was = LeadOr(gun.id, s.kind, s.index, theirs), l.goes = false;
            const float v = fmaxf(0.f, fminf(most, l.was + x - l.hand));
            LeadSet(h, gun.id, s.kind, s.index, l.from = v, theirs, most, now);
        } else if (l.pulls) {
            const float to = StockStep(o, l.from);
            if (to != l.from) PartGoes(l, l.from, to, 0.1f, now);
        }
        l.pulls = pulls;
        return;
    }
}
static void PartLookFrame(double now) {  // what goes on by itself, also when the hand has let go
    for (int h = 0; h < 2; h++) {
        Working& w = g_working[h];
        WorkOff(w.list);  // its Update threw
        if (!w.gun) continue;
        NetItem* n = NetById(w.gun);
        if (!n || n->mine || !UAlive(w.o)) { w = Working(); continue; }
        if (w.holds && LH.no - w.frame > 2) w.holds = false, w.left = now;
        if (!w.holds && now - w.left > 0.4) { w = Working(); continue; }  // a scope's lever goes on to its nearest place by itself
        if (!w.no) LeadSet(h, w.gun, w.kind, w.index, FloatAt(w.o, PST.k[w.kind].off[0]), StateTheirs(w.gun, w.kind, w.index), 1, now), w.no = g_myLead[h].gave;
    }
    for (int h = 0; h < 2; h++) {
        MyLook& l = g_myLook[h];
        FoldLetGo(h, l, now);
        if (!l.goes) continue;
        NetItem* n = NetById(l.gun);
        if (!n || n->mine) { l = MyLook(); continue; }
        const float f = l.secs > 0.001f ? fminf(1.f, (float)(now - l.since) / l.secs) : 1.f;
        LeadSet(h, l.gun, l.kind, l.index, l.from + (l.to - l.from) * f, StateTheirs(l.gun, l.kind, l.index), l.scale, now);
        if (f >= 1) l.goes = false;
    }
}
static void PartLookForget() {
    for (auto& l : g_myLook) l = MyLook();
    for (auto& w : g_working) w = Working();
}
